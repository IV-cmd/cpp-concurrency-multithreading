#include <array>
#include <iostream>
#include <thread>

int clientId = 101;

int main() {
    std::array<int, 4> copies{};
    std::array<std::thread, 4> workers;
    for (std::size_t i = 0; i < workers.size(); ++i) {
        workers[i] = std::thread([&, i] {
            copies[i] = clientId;
        });
    }
    for (auto& worker : workers) {
        worker.join();
    }
    for (std::size_t i = 0; i < copies.size(); ++i) {
        std::cout << "worker " << i << " copied clientId = " << copies[i] << '\n';
    }
}
