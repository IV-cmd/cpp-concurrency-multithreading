#include <chrono>
#include <iostream>
#include <thread>

int main() {
    std::thread worker([] {
        for (int tick = 1; tick <= 5; ++tick) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::cout << "tick " << tick << std::endl;
        }
    });
    worker.detach();
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
}
