#include <iostream>
#include <mutex>
#include <thread>

std::mutex requestMutex;
int totalRequests = 0;

void threadA(int times) {
    for (int i = 0; i < times; ++i) {
        std::lock_guard<std::mutex> lock(requestMutex);
        ++totalRequests;
    }
}

void threadB(int times) {
    for (int i = 0; i < times; ++i) {
        ++totalRequests;
    }
}

int main() {
    constexpr int increments = 1000000;
    for (int trial = 1; trial <= 5; ++trial) {
        totalRequests = 0;
        std::thread first(threadA, increments);
        std::thread second(threadB, increments);
        first.join();
        second.join();
        std::cout << "trial " << trial << ": " << totalRequests
                  << " / 2000000\n";
    }
}
