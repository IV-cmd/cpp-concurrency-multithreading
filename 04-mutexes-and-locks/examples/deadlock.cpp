#include <chrono>
#include <iostream>
#include <mutex>
#include <thread>

std::mutex mutexA;
std::mutex mutexB;

void threadOne() {
#ifdef FIXED
    std::scoped_lock lock(mutexA, mutexB);
    std::cout << "thread 1 acquired both mutexes" << std::endl;
#else
    mutexA.lock();
    std::cout << "thread 1 locked mutex A" << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::cout << "thread 1 waiting for mutex B" << std::endl;
    mutexB.lock();
    std::cout << "thread 1 acquired mutex B" << std::endl;
    mutexB.unlock();
    mutexA.unlock();
#endif
}

void threadTwo() {
#ifdef FIXED
    std::scoped_lock lock(mutexA, mutexB);
    std::cout << "thread 2 acquired both mutexes" << std::endl;
#else
    mutexB.lock();
    std::cout << "thread 2 locked mutex B" << std::endl;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    std::cout << "thread 2 waiting for mutex A" << std::endl;
    mutexA.lock();
    std::cout << "thread 2 acquired mutex A" << std::endl;
    mutexA.unlock();
    mutexB.unlock();
#endif
}

int main() {
    std::thread first(threadOne);
    std::thread second(threadTwo);
    first.join();
    second.join();
}
