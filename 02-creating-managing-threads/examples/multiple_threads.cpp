#include <iostream>
#include <thread>

void readFile() {
    std::cout << "Reading file\n";
}

void writeFile() {
    std::cout << "Writing file\n";
}

void checkMetadata() {
    std::cout << "Checking metadata\n";
}

int main() {
    std::thread t1(readFile);
    std::thread t2(writeFile);
    std::thread t3(checkMetadata);

    t1.join();
    t2.join();
    t3.join();
}
