#include <chrono>
#include <iostream>
#include <thread>

void startWorker() {
    int requestId = 42;
#ifdef FIXED
    std::thread worker([requestId] {
#else
    std::thread worker([&] {
#endif
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::cout << "detached request " << requestId << '\n';
    });
    worker.detach();
}

void otherWork() {
    volatile int scratch[64];
    int checksum = 0;
    for (int i = 0; i < 64; ++i) {
        scratch[i] = 999;
        checksum += scratch[i];
    }
    if (checksum == 0) {
        std::cout << checksum << '\n';
    }
}

int main() {
    startWorker();
    otherWork();
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
}
