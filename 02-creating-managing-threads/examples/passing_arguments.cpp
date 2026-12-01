#include <functional>
#include <iostream>
#include <syncstream>
#include <thread>

void handleRequest(int clientId) {
    std::osyncstream(std::cout) << "Handling request for client " << clientId << '\n';
}

void addBytes(long& total, long bytes) {
    total += bytes;
}

int main() {
    std::thread t1(handleRequest, 101);
    std::thread t2(handleRequest, 102);
    t1.join();
    t2.join();

    long total = 0;
    std::thread t(addBytes, std::ref(total), 4096);
    t.join();
    std::cout << "total bytes: " << total << '\n';

    const int clientId = 103;
    std::thread lambda([clientId] {
        std::osyncstream(std::cout) << "Lambda handling request for client " << clientId << '\n';
    });
    lambda.join();

#ifdef SHOW_ERROR
    std::thread bad(addBytes, total, 4096);
    bad.join();
#endif
}
