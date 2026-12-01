#!/usr/bin/env bash
# Builds and runs the data-race examples.
ulimit -c 0

echo "=== lost_updates -O0"
g++ -std=c++20 -Wall -Wextra -pthread -O0 lost_updates.cpp -o lost_updates_O0 && ./lost_updates_O0
rm -f lost_updates_O0

echo "=== lost_updates -O2"
g++ -std=c++20 -Wall -Wextra -pthread -O2 lost_updates.cpp -o lost_updates_O2 && ./lost_updates_O2
rm -f lost_updates_O2

for optimization in O0 O2; do
    echo "=== increment assembly -$optimization"
    g++ -std=c++20 -S -o - -fno-asynchronous-unwind-tables -masm=intel "-$optimization" increment.cpp |
        sed -n '/^_Z13handleRequestv:/,/^[[:space:]]*\.size[[:space:]]*_Z13handleRequestv/p' |
        sed -E '/^_Z13handleRequestv:|^[[:space:]]*\.|^[[:space:]]*#/d; s/[[:space:]]+#.*//; s/^[[:space:]]+//; /^$/d'
done

echo "=== active_transfers"
g++ -std=c++20 -Wall -Wextra -pthread active_transfers.cpp -o active_transfers && ./active_transfers
rm -f active_transfers

echo "=== read_only_shared"
g++ -std=c++20 -Wall -Wextra -pthread read_only_shared.cpp -o read_only_shared && ./read_only_shared
rm -f read_only_shared

echo "=== lost_updates ThreadSanitizer"
g++ -std=c++20 -Wall -Wextra -pthread -fsanitize=thread -g -no-pie lost_updates.cpp -o lost_updates_tsan
# Disable ASLR for GCC ThreadSanitizer's shadow-memory mapping on this VM.
tsan_output=$(TSAN_OPTIONS=halt_on_error=1 setarch "$(uname -m)" -R ./lost_updates_tsan 100 1000 1 2>&1)
printf '%s\n' "$tsan_output" | sed -n '1,12p'
printf '%s\n' "$tsan_output" | grep -m1 'SUMMARY: ThreadSanitizer' || true
rm -f lost_updates_tsan

echo "=== read_only_shared ThreadSanitizer"
g++ -std=c++20 -Wall -Wextra -pthread -fsanitize=thread -g -no-pie read_only_shared.cpp -o read_only_shared_tsan
tsan_output=$(setarch "$(uname -m)" -R ./read_only_shared_tsan 2>&1)
printf '%s\n' "$tsan_output"
if ! printf '%s\n' "$tsan_output" | grep -q 'ThreadSanitizer: data race'; then
    echo "ThreadSanitizer: no data race report"
fi
rm -f read_only_shared_tsan
