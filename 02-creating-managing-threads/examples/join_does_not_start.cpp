#include <chrono>
#include <iostream>
#include <syncstream>
#include <thread>

using Clock = std::chrono::steady_clock;

long long elapsedMs(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
}

int main() {
    const auto start = Clock::now();
    std::thread worker([start] {
        std::osyncstream(std::cout) << "worker: started at " << elapsedMs(start) << " ms\n";
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        std::osyncstream(std::cout) << "worker: done at " << elapsedMs(start) << " ms\n";
    });

    std::osyncstream(std::cout) << std::boolalpha
                                << "worker.joinable(): " << worker.joinable() << '\n';
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::osyncstream(std::cout) << "main: calling join() at " << elapsedMs(start) << " ms\n";
    worker.join();
    std::osyncstream(std::cout) << "main: join() returned at " << elapsedMs(start) << " ms\n";
    std::osyncstream(std::cout) << std::boolalpha
                                << "worker.joinable(): " << worker.joinable() << '\n';
}
