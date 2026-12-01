# Module 2: Creating and managing threads

In Module 1 I used `std::thread` without really looking at it, just to start a function and wait for it. This module is about the class itself: what happens on the line that creates a thread, what `join()` really waits for, how to give a thread arguments, and why `detach()` is so easy to get wrong.

All the code is in [`examples/`](examples/). `./run.sh` builds and runs every example. The output is from GCC 11 on x86-64 Linux. Thread ids, orderings and timings change from run to run.

| File | What it shows | Run it |
|---|---|---|
| [`first_thread.cpp`](examples/first_thread.cpp) | One worker thread, created and joined | [Compiler Explorer](https://godbolt.org/z/ve9GnMx16) |
| [`join_does_not_start.cpp`](examples/join_does_not_start.cpp) | The thread starts at construction; `join()` only waits | [Compiler Explorer](https://godbolt.org/z/eGYc7frj1) |
| [`multiple_threads.cpp`](examples/multiple_threads.cpp) | Three threads finishing in different orders | [Compiler Explorer](https://godbolt.org/z/fxKavvbnz) |
| [`forgot_join.cpp`](examples/forgot_join.cpp) | What happens if I neither join nor detach | [Compiler Explorer](https://godbolt.org/z/WedbdPxzz) |
| [`passing_arguments.cpp`](examples/passing_arguments.cpp) | Arguments by value, `std::ref` and lambda captures | [Compiler Explorer](https://godbolt.org/z/WzYrxGeov) |
| [`detach_dangling.cpp`](examples/detach_dangling.cpp) | A detached thread reading a local that's already gone | [Compiler Explorer](https://godbolt.org/z/37YjeaKoT) |
| [`detach_main_exits.cpp`](examples/detach_main_exits.cpp) | A detached thread killed when `main` returns | [Compiler Explorer](https://godbolt.org/z/cr8vE8xPs) |

---

## 1. The problem

My storage server has three requests waiting:

```text
Client A → read file
Client B → write file
Client C → check file metadata
```

I want each one on its own path through the code. Writing three functions doesn't give me that. A function is just code; nothing runs it in parallel until I create a thread and hand it the function.

![Three requests mapped to three std::thread objects](images/01-three-requests.png)

## 2. My first thread

```cpp
#include <iostream>
#include <thread>

void handleRequest() {
    std::cout << "Handling request on thread " << std::this_thread::get_id() << '\n';
}

int main() {
    std::cout << "main thread " << std::this_thread::get_id() << '\n';
    std::thread worker(handleRequest);
    worker.join();
    std::cout << "main continues\n";
}
```

```text
main thread 130468750717888
Handling request on thread 130468743738944
main continues
```

Two different ids, so `handleRequest` really ran on a different thread from `main`. Everything happens on one line:

![Breaking down std::thread worker(handleRequest)](images/02-anatomy.png)

This is the picture I keep in my head for that line:

![main() creates the worker thread, which runs handleRequest() while main continues](images/02b-main-creates-worker.png)

The detail that's easy to miss is that I pass `handleRequest`, not `handleRequest()`. I checked what GCC does with the parentheses:

![With and without the parentheses](images/03-parentheses.png)

## 3. What `join()` actually does

`worker.join()` makes the calling thread wait until `worker` has finished. That's all. It doesn't start anything: the thread started the moment the `std::thread` object was constructed.

I didn't want to just take that on trust, so `join_does_not_start.cpp` prints a timestamp at every step. The worker sleeps for 200 ms, and `main` waits 100 ms before calling `join()`:

```text
worker.joinable(): true
worker: started at 0 ms
main: calling join() at 100 ms
worker: done at 200 ms
main: join() returned at 200 ms
worker.joinable(): false
```

![The worker running from 0 to 200 ms while main sleeps and then waits in join()](images/12-join-measured.png)

The worker was already running before `main` got anywhere near `join()`. And `join()` returned at 200 ms, exactly when the worker finished.

![What join() does on a timeline](images/04-join-timeline.png)

### What if I forget?

The output above also shows `joinable()` going from `true` to `false`. That flag matters, because a `std::thread` that is still joinable when it's destroyed calls `std::terminate()`. `forgot_join.cpp` returns from `main` without joining:

```text
main returning without join()
terminate called without an active exception
exit status: 134
```

134 is 128 + 6, which is `SIGABRT`. The worker never got to print anything.

![Which std::thread states are safe to destroy](images/05-joinable.png)

## 4. More than one thread

```cpp
void readFile()      { std::cout << "Reading file\n"; }
void writeFile()     { std::cout << "Writing file\n"; }
void checkMetadata() { std::cout << "Checking metadata\n"; }

int main() {
    std::thread t1(readFile);
    std::thread t2(writeFile);
    std::thread t3(checkMetadata);

    t1.join();
    t2.join();
    t3.join();
}
```

![One process with the main thread and three workers: t1 readFile(), t2 writeFile(), t3 checkMetadata()](images/06b-one-process-four-threads.png)

The OS decides when each thread runs, so I can't know which line prints first. Running it once didn't tell me much, so `run.sh` runs it 1,000 times and counts the orders:

```text
    955 Reading file|Writing file|Checking metadata
     32 Reading file|Checking metadata|Writing file
     10 Writing file|Checking metadata|Reading file
      2 Writing file|Reading file|Checking metadata
      1 Checking metadata|Reading file|Writing file
```

![Bar chart of how often each order appeared](images/11-orderings.png)

Most runs come out in creation order, probably because `t1` gets a head start while `main` is still creating `t2`. But five of the six orders showed up, and the counts change on every run of the script. If my code needs a particular order, I have to enforce it myself.

The `join()` calls don't change any of this. They decide the order `main` *waits* in, not the order the threads run in.

![Creation order, run order and join order](images/06-three-orders.png)

## 5. Passing arguments

Real handlers need input. `std::thread` takes the function first and its arguments after it:

```cpp
void handleRequest(int clientId) {
    std::osyncstream(std::cout) << "Handling request for client " << clientId << '\n';
}

std::thread t1(handleRequest, 101);
std::thread t2(handleRequest, 102);
```

(`std::osyncstream` from C++20 just stops two threads' output from getting mixed up in the middle of a line.)

The constructor *copies* every argument into the new thread. That's usually what I want, but not when the thread is supposed to update one of my variables:

```cpp
void addBytes(long& total, long bytes) { total += bytes; }

long total = 0;
std::thread t(addBytes, std::ref(total), 4096);
t.join();
```

```text
Handling request for client 101
Handling request for client 102
total bytes: 4096
Lambda handling request for client 103
```

`std::ref(total)` says "pass the variable itself". Without it, `std::thread bad(addBytes, total, 4096);` doesn't compile. Building with `-DSHOW_ERROR` gives:

```text
error: static assertion failed: std::thread arguments must be invocable after conversion to rvalues
```

The thread would be holding its own copy of `total`, and a copy can't bind to `long&`. I'm glad that's a compile error and not a silent bug where my `total` stays 0.

![The four ways of getting data into a thread](images/07-arguments.png)

## 6. `detach()`

The other thing I can do with a thread is let it go:

```cpp
std::thread worker(handleRequest);
worker.detach();
```

After `detach()`, the thread runs on its own and the `std::thread` object no longer represents it. I can't join it, and nothing tells me when it's finished.

![join() vs detach()](images/08-join-vs-detach.png)

### The dangling reference

Here's the mistake:

```cpp
void startWorker() {
    int requestId = 42;
    std::thread worker([&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::cout << "detached request " << requestId << '\n';
    });
    worker.detach();
}
```

`[&]` captures `requestId` by reference, so the worker holds a reference to a local in `startWorker()`'s stack frame. Then `startWorker()` returns and that frame is gone. In my example `main` then calls another function that writes over the same stack area:

```text
detached request 0
```

Not 42, and no error. That's the dangerous part: the program carried on as if nothing was wrong.

![requestId's lifetime ends before the detached worker reads it](images/09-dangling.png)

AddressSanitizer does catch it, once I turn on `detect_stack_use_after_return`:

```text
==243523==ERROR: AddressSanitizer: stack-use-after-return on address <address> at pc <address> bp <address> sp <address>
READ of size 4 at <address> thread T1
    #0 operator() detach_dangling.cpp:13
```

The fix is to capture by value, `[requestId]`, so the thread has its own copy. Built with `-DFIXED`, it prints `detached request 42` and ASan is quiet.

The Compiler Explorer link prints `detached request 0` as well. There's no way to set `ASAN_OPTIONS` there, so the sanitizer report only shows up when I run `run.sh` myself.

### Detached threads die with the process

There's a second catch. `detach_main_exits.cpp` starts a detached thread that prints five ticks, 100 ms apart, while `main` waits only 250 ms:

```text
tick 1
tick 2
```

When `main` returns, the whole process exits, and every thread in it goes with it, detached or not. Ticks 3 to 5 never happened, and the worker didn't get to clean anything up.

## 7. The rules I'm following for now

![The rules I follow when starting threads](images/10-rules.png)

Later in this phase I'll use thread pools, which keep a fixed set of threads alive and hand them work. For now, every thread I start gets joined.

A thread that can see the same variables as other threads leads to the next question: what happens when two of them change the same one at the same time? That's [Module 3](../03-race-conditions/).
