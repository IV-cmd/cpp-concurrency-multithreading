#include <chrono>
#include <iostream>
#include <thread>

int main() {
    std::thread worker([] {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::cout << "worker finished\n";
    });
    std::cout << "main returning without join()" << std::endl;
}
