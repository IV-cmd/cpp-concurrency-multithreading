#include <chrono>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <thread>

std::mutex manualMutex;
std::mutex guardMutex;

bool handleRequest(bool someError) {
    manualMutex.lock();
    if (someError) {
        return false;
    }
    manualMutex.unlock();
    return true;
}

bool handleRequestWithGuard(bool someError) {
    std::lock_guard<std::mutex> lock(guardMutex);
    if (someError) {
        return false;
    }
    return true;
}

void probeFor(std::mutex& mutex, bool& acquired, std::chrono::milliseconds duration) {
    const auto deadline = std::chrono::steady_clock::now() + duration;
    while (std::chrono::steady_clock::now() < deadline) {
        if (mutex.try_lock()) {
            acquired = true;
            mutex.unlock();
            return;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

void throwInsideGuard() {
    std::lock_guard<std::mutex> lock(guardMutex);
    throw std::runtime_error("request failed");
}

int main() {
    std::thread first([] { handleRequest(true); });
    first.join();

    bool manualAcquired = false;
    std::thread second([&] {
        probeFor(manualMutex, manualAcquired, std::chrono::milliseconds(500));
    });
    second.join();
    std::cout << "thread 2 could not get the mutex for 500 ms: "
              << std::boolalpha << !manualAcquired << '\n';

    std::thread guarded([] { handleRequestWithGuard(true); });
    guarded.join();
    bool guardAcquired = false;
    std::thread third([&] {
        probeFor(guardMutex, guardAcquired, std::chrono::milliseconds(500));
    });
    third.join();
    std::cout << "thread 2 got the lock immediately: " << guardAcquired << '\n';

    try {
        throwInsideGuard();
    } catch (const std::runtime_error& error) {
        std::cout << "caught exception: " << error.what() << '\n';
    }
    const bool exceptionReleased = guardMutex.try_lock();
    if (exceptionReleased) {
        guardMutex.unlock();
    }
    std::cout << "lock_guard released after exception: " << exceptionReleased << '\n';
}
