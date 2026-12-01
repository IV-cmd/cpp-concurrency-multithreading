#!/usr/bin/env bash
# Builds and runs the thread creation and lifetime examples.
ulimit -c 0

for example in first_thread join_does_not_start passing_arguments detach_dangling detach_main_exits; do
    echo "=== $example"
    g++ -std=c++20 -Wall -Wextra -pthread "$example.cpp" -o "$example" && "./$example"
    rm -f "$example"
done

echo "=== multiple_threads orderings (1000 runs)"
g++ -std=c++20 -Wall -Wextra -pthread multiple_threads.cpp -o multiple_threads
for run in {1..1000}; do
    ./multiple_threads | paste -sd'|'
done | sort | uniq -c | sort -rn
rm -f multiple_threads

echo "=== forgot_join"
g++ -std=c++20 -Wall -Wextra -pthread forgot_join.cpp -o forgot_join
./forgot_join 2>&1
echo "exit status: $?"
rm -f forgot_join

echo "=== passing_arguments with -DSHOW_ERROR"
g++ -std=c++20 -Wall -Wextra -pthread -DSHOW_ERROR -fsyntax-only passing_arguments.cpp 2>&1 |
    grep -E 'static assertion failed|no type named' | head -3

echo "=== detach_dangling with AddressSanitizer"
g++ -std=c++20 -g -fsanitize=address -pthread detach_dangling.cpp -o detach_dangling
ASAN_OPTIONS=detect_stack_use_after_return=1 ./detach_dangling 2>&1 |
    grep -m5 -E 'ERROR: AddressSanitizer|READ of size|#[0-9]+|SUMMARY: AddressSanitizer' |
    sed -E 's/0x[0-9a-f]+ in //g; s/0x[0-9a-f]+/<address>/g; s#/[^ ]*/##g'
rm -f detach_dangling

echo "=== detach_dangling with -DFIXED and AddressSanitizer"
g++ -std=c++20 -g -DFIXED -fsanitize=address -pthread detach_dangling.cpp -o detach_dangling &&
    ASAN_OPTIONS=detect_stack_use_after_return=1 ./detach_dangling
rm -f detach_dangling
