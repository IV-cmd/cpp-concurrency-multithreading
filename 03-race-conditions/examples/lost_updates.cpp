#include <cstdlib>
#include <iostream>
#include <thread>

int totalRequests = 0;

void handleRequest(int times) {
    for (int i = 0; i < times; ++i) {
        totalRequests++;
    }
}

int main(int argc, char* argv[]) {
    const int smallTrials = argc > 1 ? std::atoi(argv[1]) : 10000;
    const int increments = argc > 2 ? std::atoi(argv[2]) : 1000000;
    const int largeTrials = argc > 3 ? std::atoi(argv[3]) : 5;

    int endedAtOne = 0;
    for (int trial = 0; trial < smallTrials; ++trial) {
        totalRequests = 0;
        std::thread first(handleRequest, 1);
        std::thread second(handleRequest, 1);
        first.join();
        second.join();
        if (totalRequests == 1) {
            ++endedAtOne;
        }
    }
    std::cout << "one-increment trials ending at 1: " << endedAtOne
              << " / " << smallTrials << '\n';

    const int expected = increments * 2;
    for (int trial = 1; trial <= largeTrials; ++trial) {
        totalRequests = 0;
        std::thread first(handleRequest, increments);
        std::thread second(handleRequest, increments);
        first.join();
        second.join();
        std::cout << "trial " << trial << ": total " << totalRequests
                  << ", expected " << expected
                  << ", updates lost " << expected - totalRequests << '\n';
    }
}
