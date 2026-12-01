# Module 3: Race conditions

At the end of Module 1 I asked what happens if two threads update `totalRequests` at the same time. This module answers it. The short version is that `totalRequests++` isn't one step, and when two threads interleave those steps, increments disappear. I measured how many, looked at the machine code GCC produces, and ran ThreadSanitizer on it.

All the code is in [`examples/`](examples/). `./run.sh` builds and runs every example. The output is from GCC 11 on an x86-64 Linux machine with 8 hardware threads. The numbers change on every run, and that's the point of this module.

| File | What it shows | Run it |
|---|---|---|
| [`lost_updates.cpp`](examples/lost_updates.cpp) | Two threads incrementing one `int` lose updates | [Compiler Explorer](https://godbolt.org/z/xq4fzGEox) |
| [`increment.cpp`](examples/increment.cpp) | The instructions behind `totalRequests++` | [Compiler Explorer](https://godbolt.org/z/MMshWKaeq) |
| [`active_transfers.cpp`](examples/active_transfers.cpp) | A counter that should end at 0 but doesn't | [Compiler Explorer](https://godbolt.org/z/187TYMhPo) |
| [`read_only_shared.cpp`](examples/read_only_shared.cpp) | Sharing a variable that nobody writes is fine | [Compiler Explorer](https://godbolt.org/z/qb5a6e1xe) |

---

## 1. The problem

My server counts requests in a global:

```cpp
int totalRequests = 0;

void handleRequest() {
    totalRequests++;
}
```

Two threads each handle one request:

```cpp
std::thread t1(handleRequest);
std::thread t2(handleRequest);
t1.join();
t2.join();
```

Each thread adds 1, so I expect `totalRequests` to be 2.

![Two threads, each running totalRequests++ on one shared int](images/01-the-setup.png)

## 2. Why `totalRequests++` can fail

It looks like one operation, but the CPU does it in three steps: read the value from memory, add 1, write it back.

![totalRequests++ as read, add, write](images/02-three-steps.png)

I didn't want to just take that on trust either, so I asked GCC for the assembly of `increment.cpp`. At `-O0`:

```text
mov	eax, DWORD PTR totalRequests[rip]
add	eax, 1
mov	DWORD PTR totalRequests[rip], eax
```

There are the three steps: load into `eax`, add 1, store it back. At `-O2` it becomes one instruction:

```text
add	DWORD PTR totalRequests[rip], 1
```

One instruction still isn't one step, though. Without a `lock` prefix, the CPU reads the memory and writes it back as two separate accesses, and another core can get in between.

![The instructions GCC generated at -O0 and -O2](images/10-assembly.png)

If one thread finishes all three steps before the other starts, everything is fine:

![The lucky order: thread 1 finishes before thread 2 reads](images/03-good-interleaving.png)

But nothing makes that happen. If both threads read before either one writes:

![The unlucky order: both read 0, both write 1](images/04-lost-update.png)

Both threads did their increment, and the counter says 1. One update was simply overwritten. This is called a **lost update**.

## 3. Measuring it

`lost_updates.cpp` does this two ways. First, the exact example above, two threads with one increment each, repeated 10,000 times. Then two threads with 1,000,000 increments each, five times:

```text
=== lost_updates -O0
one-increment trials ending at 1: 0 / 10000
trial 1: total 1185509, expected 2000000, updates lost 814491
trial 2: total 965441, expected 2000000, updates lost 1034559
trial 3: total 996917, expected 2000000, updates lost 1003083
trial 4: total 1000659, expected 2000000, updates lost 999341
trial 5: total 1010580, expected 2000000, updates lost 989420
```

The one-increment version never failed on my machine in 10,000 tries. Creating a thread takes far longer than one increment, so the first thread has probably finished before the second one even starts. The window is tiny. (On Compiler Explorer it did fail once: `1 / 10000`.) This is why race conditions survive testing: the small case almost always works.

With a million increments each, the threads overlap the whole time, and about half the updates vanished. Every trial gave a different wrong answer.

Then I built the same program with `-O2`:

```text
=== lost_updates -O2
one-increment trials ending at 1: 0 / 10000
trial 1: total 2000000, expected 2000000, updates lost 0
trial 2: total 2000000, expected 2000000, updates lost 0
...
trial 5: total 2000000, expected 2000000, updates lost 0
```

![Lost updates at -O0 and -O2](images/09-o0-vs-o2.png)

This surprised me, so I looked at the assembly for the loop:

```text
_Z13handleRequesti:
	test	edi, edi
	jle	.L1
	add	DWORD PTR totalRequests[rip], edi
	ret
```

GCC turned the whole loop into one `add` of `times`. Each thread now does a single read-add-write, and the second thread starts long after the first one has finished. The code isn't any safer. The compiler is allowed to do this because a data race is undefined behaviour: it can assume no other thread touches `totalRequests` in the middle of the loop. A different compiler, a different flag or a bit more work inside the loop, and the lost updates come back.

## 4. What a race condition is

A **race condition** is when the result depends on the timing or order of threads. My counter is one: the answer depends on how the reads and writes interleave.

C++ also has a stricter rule. If two threads access the same memory location, at least one of them writes, and nothing synchronises them, that's a **data race**, and a data race is undefined behaviour. The standard doesn't say "you might lose an update". It says nothing about what the program does at all, which is exactly what let GCC rewrite my loop.

![The three conditions for a data race](images/05-three-conditions.png)

![Race condition vs data race](images/06-race-vs-data-race.png)

### ThreadSanitizer sees it either way

The `-O2` result looked correct, so I wanted a tool that doesn't depend on luck. ThreadSanitizer instruments every memory access and reports conflicting ones, even when the final number happens to be right:

```text
WARNING: ThreadSanitizer: data race (pid=294076)
  Read of size 4 at 0x000000406214 by thread T2:
    #0 handleRequest(int) .../lost_updates.cpp:9 (lost_updates_tsan+0x401409)
  ...
  Previous write of size 4 at 0x000000406214 by thread T1:
SUMMARY: ThreadSanitizer: data race .../lost_updates.cpp:9 in handleRequest(int)
```

Line 9 is `totalRequests++`. One note for anyone running this: on my VM, GCC's TSan refused to start ("unexpected memory mapping") until I built with `-no-pie` and ran the program under `setarch "$(uname -m)" -R`, which turns off address randomisation. `run.sh` does both. On Compiler Explorer TSan fails with the same error, so the links can't show the report.

## 5. A counter that matters

Counting requests is just statistics. Here's one where a wrong number changes behaviour:

```cpp
int activeTransfers = 0;

void startTransfer()  { ++activeTransfers; }
void finishTransfer() { --activeTransfers; }
```

![startTransfer and finishTransfer, and what a wrong count breaks](images/07-transfers.png)

Four threads each run start-then-finish 1,000,000 times. Every start has a matching finish, so it has to end at 0:

```text
trial 1: activeTransfers = 955
trial 2: activeTransfers = 406
trial 3: activeTransfers = 665
trial 4: activeTransfers = 39392
trial 5: activeTransfers = 65837
```

![activeTransfers after each trial](images/11-active-transfers.png)

None of them reached 0. If the server used this counter to decide "too many transfers, reject new clients", after trial 5 it would think 65,837 transfers were still running and turn people away while doing nothing.

And counters are the easy case. An unsynchronised insert into a shared `std::map`, queue or cache can corrupt the data structure itself.

## 6. Is every shared variable dangerous?

No. All three conditions have to be true. If nobody writes, there's no race:

```cpp
int clientId = 101;

// in each of 4 threads:
copies[i] = clientId;
```

```text
worker 0 copied clientId = 101
worker 1 copied clientId = 101
worker 2 copied clientId = 101
worker 3 copied clientId = 101
ThreadSanitizer: no data race report
```

Each thread writes only to its own slot in `copies`, and they all only read `clientId`. TSan, which complained straight away about the counter, has nothing to say here.

![Which data in a request handler is shared, and which can race](images/08-what-is-shared.png)

So the thing I have to control is shared data that at least one thread writes. Removing the "nothing synchronises them" condition is the job of a mutex, in [Module 4](../04-mutexes-and-locks/).
