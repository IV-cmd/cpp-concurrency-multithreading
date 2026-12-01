#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>

std::mutex requestMutex;
int totalRequests = 0;

void handleRequest(int times) {
    for (int i = 0; i < times; ++i) {
        requestMutex.lock();
        ++totalRequests;
        requestMutex.unlock();
    }
}

void handleRequestWithoutMutex(int times) {
    for (int i = 0; i < times; ++i) {
        ++totalRequests;
    }
}

void runTrial(void (*workerFunction)(int), int increments, const char* label) {
    totalRequests = 0;
    const auto start = std::chrono::steady_clock::now();
    std::thread first(workerFunction, increments);
    std::thread second(workerFunction, increments);
    first.join();
    second.join();
    const auto elapsed = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start);
    std::cout << label << ": total " << totalRequests << " in "
              << elapsed.count() << " ms\n";
}

int main() {
    constexpr int increments = 1000000;
    for (int trial = 1; trial <= 5; ++trial) {
        totalRequests = 0;
        std::thread first(handleRequest, increments);
        std::thread second(handleRequest, increments);
        first.join();
        second.join();
        std::cout << "trial " << trial << ": " << totalRequests
                  << " / 2000000\n";
    }

    runTrial(handleRequest, increments, "mutex-protected");
    runTrial(handleRequestWithoutMutex, increments, "unsynchronized");
}
