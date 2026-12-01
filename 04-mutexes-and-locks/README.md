# Module 4: Mutexes and locks

Module 3 ended with a counter losing about half its updates. This module fixes it with a mutex, then goes through the ways I can still get it wrong: forgetting to unlock, forgetting to lock, and locking two mutexes in the wrong order. Along the way, `std::lock_guard` turns out to be the same RAII idea as `unique_ptr` from Phase 2.

All the code is in [`examples/`](examples/). `./run.sh` builds and runs every example. The output is from GCC 11 on x86-64 Linux. Timings change from run to run.

| File | What it shows | Run it |
|---|---|---|
| [`mutex_counter.cpp`](examples/mutex_counter.cpp) | `lock()`/`unlock()` fixes the counter, and what it costs | [Compiler Explorer](https://godbolt.org/z/rc55nYKcj) |
| [`early_return.cpp`](examples/early_return.cpp) | An early `return` leaves a manual lock held; `lock_guard` doesn't | [Compiler Explorer](https://godbolt.org/z/6Gbfeo7T7) |
| [`lock_guard_trace.cpp`](examples/lock_guard_trace.cpp) | Exactly when `lock_guard` locks and unlocks | [Compiler Explorer](https://godbolt.org/z/n5shWMjd4) |
| [`unique_lock_demo.cpp`](examples/unique_lock_demo.cpp) | Unlocking, relocking and deferred locking | [Compiler Explorer](https://godbolt.org/z/PMqKGe9GM) |
| [`forgot_the_mutex.cpp`](examples/forgot_the_mutex.cpp) | One thread that doesn't lock is enough to race | [Compiler Explorer](https://godbolt.org/z/doK9MnMz6) |
| [`deadlock.cpp`](examples/deadlock.cpp) | Two mutexes locked in opposite orders, and `std::scoped_lock` | [Compiler Explorer](https://godbolt.org/z/1E7fcEfsj) |

---

## 1. The problem

I need a way to say: only one thread at a time may run `totalRequests++`. That's what a **mutex** does. The name is short for *mutual exclusion*.

The picture that works for me is a room with one key. Whoever holds the key goes in and updates the counter. Everyone else waits at the door until the key comes back.

![A mutex as one key to one room](images/01-one-key.png)

Here's the same thing as a sequence: thread 2 asks for the lock while thread 1 holds it, and is blocked until thread 1 releases it.

![Sequence diagram: thread 1 acquires the lock, thread 2 is blocked, thread 1 reads 5 and writes 6, releases, then thread 2 reads 6 and writes 7](images/02b-mutex-sequence.png)

## 2. Using `std::mutex`

```cpp
#include <mutex>

std::mutex requestMutex;
int totalRequests = 0;

void handleRequest(int times) {
    for (int i = 0; i < times; ++i) {
        requestMutex.lock();
        ++totalRequests;
        requestMutex.unlock();
    }
}
```

Both threads use the same `requestMutex`. `lock()` either takes it or waits until it's free, and `unlock()` hands it back.

![What lock(), try_lock() and unlock() do](images/02-lock-unlock.png)

The code between `lock()` and `unlock()` is a **critical section**: code that touches shared data and must not run in two threads at once. With it, the two increments can't interleave any more:

![Corrected execution: thread 1 takes the lock and goes 0 to 1, releases, thread 2 takes it and goes 1 to 2](images/02c-corrected-execution.png)

Same test as Module 3, two threads with 1,000,000 increments each:

```text
trial 1: 2000000 / 2000000
trial 2: 2000000 / 2000000
trial 3: 2000000 / 2000000
trial 4: 2000000 / 2000000
trial 5: 2000000 / 2000000
mutex-protected: total 2000000 in 199.781 ms
unsynchronized: total 2000000 in 0.149382 ms
```

Correct every time. The last two lines are the cost, and they need a warning. This file is built with `-O2`, and as I found in Module 3, at `-O2` GCC collapses the unsynchronised loop into one `add`. So the unsynchronised version got the right answer by luck and did almost no work. The mutex version really did lock and unlock two million times.

![Time for the mutex version vs the unsynchronised version](images/11-mutex-cost.png)

The lesson I take from this isn't "mutexes are 1,000 times slower". It's to keep the critical section short, and to not lock once per increment when I could do the work locally and lock once at the end.

## 3. The problem with manual locking

```cpp
bool handleRequest(bool someError) {
    manualMutex.lock();
    if (someError) {
        return false;      // unlock() never runs
    }
    manualMutex.unlock();
    return true;
}
```

![lock(), then an early return that skips unlock()](images/03-early-return.png)

`early_return.cpp` calls this with `someError = true` on one thread, then has a second thread try to take the mutex with `try_lock()` for 500 ms:

```text
thread 2 could not get the mutex for 500 ms: true
```

The mutex stays locked forever, so every thread that needs it waits forever. An exception between `lock()` and `unlock()` does the same thing.

## 4. `std::lock_guard`

Phase 2's answer to "I forgot to `delete`" was RAII: tie the resource to an object, and let the destructor release it. `std::lock_guard` does exactly that for a mutex:

```cpp
void handleRequest() {
    std::lock_guard<std::mutex> lock(requestMutex);
    totalRequests++;
}
```

![Breaking down std::lock_guard<std::mutex> lock(requestMutex)](images/05-anatomy.png)

Its constructor calls `lock()` and its destructor calls `unlock()`. There's no `unlock()` in my code at all.

![The four stages in a lock_guard's life](images/04-lock-guard-life.png)

To see exactly when that happens, `lock_guard_trace.cpp` uses a tiny mutex wrapper that prints from `lock()` and `unlock()`:

```text
enter function
  lock()
increment
leave function
  unlock()
enter nested scope
  lock()
increment in nested scope
  unlock()
nested scope ended
enter early-return function
  lock()
early return
  unlock()
early-return function ended
```

![When lock() and unlock() printed in each function](images/13-trace.png)

`unlock()` always comes at the closing brace of the scope the guard lives in. In the middle case, I put the guard in its own `{ }` block, so the lock is released before the function ends. That's how I keep a critical section short.

Back to the early-return bug, with `lock_guard` this time:

```text
thread 2 got the lock immediately: true
caught exception: request failed
lock_guard released after exception: true
```

Both the early `return` and a thrown exception released the mutex, because both run the destructor.

![lock_guard next to unique_ptr from Phase 2](images/06-raii-mapping.png)

## 5. `std::unique_lock`

`std::unique_lock` also locks in its constructor and unlocks in its destructor, but it lets me unlock and lock again in between:

```cpp
std::unique_lock<std::mutex> lock(requestMutex);
// owns_lock() == true
lock.unlock();
// other work, without the lock
lock.lock();
```

```text
owns_lock after construction: true
owns_lock after unlock: false
owns_lock after relock: true
owns_lock with defer_lock: false
owns_lock after deferred lock(): true
sizeof(std::mutex): 40
sizeof(std::lock_guard<std::mutex>): 8
sizeof(std::unique_lock<std::mutex>): 16
```

`std::defer_lock` creates the `unique_lock` without locking, so I can lock it later. Its destructor only unlocks if it owns the lock at that moment, which is why it has to keep track with `owns_lock()`.

That extra flag is visible in the sizes. A `lock_guard` is just a reference to the mutex: 8 bytes. A `unique_lock` is the pointer plus a bool, padded to 16.

![Sizes of std::mutex, unique_lock and lock_guard](images/14-sizes.png)

`unique_lock` is what condition variables need, which come later in this phase. For a normal critical section, `lock_guard` is simpler and says exactly what I mean.

![lock_guard vs unique_lock vs scoped_lock](images/07-guards.png)

## 6. A mutex doesn't protect anything by itself

```cpp
void threadA(int times) {
    for (int i = 0; i < times; ++i) {
        std::lock_guard<std::mutex> lock(requestMutex);
        ++totalRequests;
    }
}

void threadB(int times) {
    for (int i = 0; i < times; ++i) {
        ++totalRequests;      // no lock
    }
}
```

```text
trial 1: 1943071 / 2000000
trial 2: 1942625 / 2000000
trial 3: 1954326 / 2000000
trial 4: 1951155 / 2000000
trial 5: 1953295 / 2000000
```

![Updates lost in each trial when only one thread locks](images/12-forgot-mutex.png)

ThreadSanitizer points straight at the thread that skipped the lock, and even mentions that the other one held a mutex:

```text
WARNING: ThreadSanitizer: data race (pid=374921)
  Read of size 4 at 0x000000406248 by thread T2:
    #0 threadB(int) .../forgot_the_mutex.cpp:17
  ...
  Previous write of size 4 at 0x000000406248 by thread T1 (mutexes: write M11):
SUMMARY: ThreadSanitizer: data race .../forgot_the_mutex.cpp:17 in threadB(int)
```

![One thread locks, one doesn't: still a data race](images/08-not-magic.png)

A mutex isn't attached to the variable. It's an agreement between threads, and it only works if every one of them keeps it.

## 7. Deadlock

With two mutexes, a new problem appears. Thread 1 locks `mutexA` then `mutexB`, and thread 2 locks them the other way round:

```cpp
// thread 1                 // thread 2
mutexA.lock();              mutexB.lock();
mutexB.lock();              mutexA.lock();
```

![Step by step: each thread holds one mutex and waits for the other](images/09-deadlock.png)

`deadlock.cpp` sleeps 100 ms after the first lock to make sure both threads get there. `run.sh` runs it under `timeout 3`:

```text
thread 1 locked mutex A
thread 2 locked mutex B
thread 1 waiting for mutex B
thread 2 waiting for mutex A
exit status: 124
still stuck after 3 s
```

Exit status 124 means `timeout` had to kill it. No crash, no error message: the program just stopped making progress. On Compiler Explorer the same thing happens, and the sandbox kills it with `Killed - processing time exceeded`.

![The deadlock cycle: each thread owns one resource and waits for the one the other owns](images/09b-deadlock-cycle.png)

There are two simple ways out. Every thread can lock the mutexes in the same order, so no cycle can form. Or I can use `std::scoped_lock` (C++17), which takes several mutexes at once using a deadlock-avoidance algorithm and releases them all in its destructor:

```cpp
std::scoped_lock lock(mutexA, mutexB);
```

```text
thread 1 acquired both mutexes
thread 2 acquired both mutexes
```

![The deadlock run and the scoped_lock run](images/15-deadlock-measured.png)

![Two ways to avoid this deadlock](images/10-deadlock-fixes.png)

## 8. Putting Modules 1 to 4 together

![One storage server process with three request threads, a shared mutex, and the shared totalRequests counter](images/16-putting-it-together.png)

This is where the first four modules leave my storage server:

1. The server is one process with several threads (Module 1).
2. Each request runs on a `std::thread`, and every thread gets joined (Module 2).
3. The threads share memory, so unsynchronised writes to `totalRequests` lose updates (Module 3).
4. A mutex makes the update one thread at a time, and `lock_guard` makes sure it always gets unlocked (this module).

A mutex makes a thread *wait* for its turn. Sometimes a thread needs to wait for something else entirely, like "there's a new request in the queue". That's the job of condition variables, which come later in this phase.
