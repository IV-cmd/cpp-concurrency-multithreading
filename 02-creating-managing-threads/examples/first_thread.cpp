#include <iostream>
#include <thread>

void handleRequest() {
    std::cout << "Handling request on thread " << std::this_thread::get_id() << '\n';
}

int main() {
    std::cout << "main thread " << std::this_thread::get_id() << '\n';
    std::thread worker(handleRequest);
    worker.join();
    std::cout << "main continues\n";
}
