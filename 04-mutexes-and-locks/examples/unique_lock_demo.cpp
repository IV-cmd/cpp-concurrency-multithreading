#include <iostream>
#include <mutex>

int main() {
    std::mutex requestMutex;
    std::unique_lock<std::mutex> lock(requestMutex);
    std::cout << std::boolalpha << "owns_lock after construction: " << lock.owns_lock() << '\n';
    lock.unlock();
    std::cout << "owns_lock after unlock: " << lock.owns_lock() << '\n';
    lock.lock();
    std::cout << "owns_lock after relock: " << lock.owns_lock() << '\n';
    lock.unlock();

    std::unique_lock<std::mutex> deferred(requestMutex, std::defer_lock);
    std::cout << "owns_lock with defer_lock: " << deferred.owns_lock() << '\n';
    deferred.lock();
    std::cout << "owns_lock after deferred lock(): " << deferred.owns_lock() << '\n';

    std::cout << "sizeof(std::mutex): " << sizeof(std::mutex) << '\n';
    std::cout << "sizeof(std::lock_guard<std::mutex>): "
              << sizeof(std::lock_guard<std::mutex>) << '\n';
    std::cout << "sizeof(std::unique_lock<std::mutex>): "
              << sizeof(std::unique_lock<std::mutex>) << '\n';
}
