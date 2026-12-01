#include <iostream>
#include <mutex>

struct LoggedMutex {
    std::mutex m;

    void lock() {
        std::cout << "  lock()\n";
        m.lock();
    }

    void unlock() {
        m.unlock();
        std::cout << "  unlock()\n";
    }
};

void handleRequest(LoggedMutex& mutex) {
    std::cout << "enter function\n";
    std::lock_guard<LoggedMutex> lock(mutex);
    std::cout << "increment\n";
    std::cout << "leave function\n";
}

void nestedScope(LoggedMutex& mutex) {
    std::cout << "enter nested scope\n";
    {
        std::lock_guard<LoggedMutex> lock(mutex);
        std::cout << "increment in nested scope\n";
    }
    std::cout << "nested scope ended\n";
}

void earlyReturn(LoggedMutex& mutex) {
    std::lock_guard<LoggedMutex> lock(mutex);
    std::cout << "early return\n";
    return;
}

int main() {
    LoggedMutex mutex;
    handleRequest(mutex);
    nestedScope(mutex);
    std::cout << "enter early-return function\n";
    earlyReturn(mutex);
    std::cout << "early-return function ended\n";
}
