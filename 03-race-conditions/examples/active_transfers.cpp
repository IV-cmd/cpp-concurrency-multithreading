#include <iostream>
#include <thread>
#include <vector>

int activeTransfers = 0;

void startTransfer() {
    ++activeTransfers;
}

void finishTransfer() {
    --activeTransfers;
}

int main() {
    for (int trial = 1; trial <= 5; ++trial) {
        activeTransfers = 0;
        std::vector<std::thread> workers;
        for (int worker = 0; worker < 4; ++worker) {
            workers.emplace_back([] {
                for (int transfer = 0; transfer < 1000000; ++transfer) {
                    startTransfer();
                    finishTransfer();
                }
            });
        }
        for (auto& worker : workers) {
            worker.join();
        }
        std::cout << "trial " << trial << ": activeTransfers = "
                  << activeTransfers << '\n';
    }
}
