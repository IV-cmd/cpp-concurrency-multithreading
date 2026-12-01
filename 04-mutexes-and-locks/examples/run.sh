#!/usr/bin/env bash
# Builds and runs the mutex and lock examples.
ulimit -c 0

echo "=== mutex_counter"
g++ -std=c++20 -Wall -Wextra -pthread -O2 mutex_counter.cpp -o mutex_counter && ./mutex_counter
rm -f mutex_counter

for example in early_return lock_guard_trace unique_lock_demo forgot_the_mutex; do
    echo "=== $example"
    g++ -std=c++20 -Wall -Wextra -pthread "$example.cpp" -o "$example" && "./$example"
    rm -f "$example"
done

echo "=== forgot_the_mutex ThreadSanitizer"
g++ -std=c++20 -Wall -Wextra -pthread -fsanitize=thread -g -no-pie forgot_the_mutex.cpp -o forgot_the_mutex_tsan
# Disable ASLR for GCC ThreadSanitizer's shadow-memory mapping on this VM.
tsan_output=$(TSAN_OPTIONS=halt_on_error=1 setarch "$(uname -m)" -R ./forgot_the_mutex_tsan 2>&1)
printf '%s\n' "$tsan_output" | sed -n '1,12p'
printf '%s\n' "$tsan_output" | grep -m1 'SUMMARY: ThreadSanitizer' || true
rm -f forgot_the_mutex_tsan

echo "=== deadlock (expected to time out)"
g++ -std=c++20 -Wall -Wextra -pthread deadlock.cpp -o deadlock
timeout 3 ./deadlock 2>&1
status=$?
echo "exit status: $status"
if [[ $status -eq 124 ]]; then
    echo "still stuck after 3 s"
fi
rm -f deadlock

echo "=== deadlock with -DFIXED"
g++ -std=c++20 -Wall -Wextra -pthread -DFIXED deadlock.cpp -o deadlock_fixed &&
    ./deadlock_fixed
rm -f deadlock_fixed
