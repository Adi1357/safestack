#pragma once

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

using Clock = std::chrono::steady_clock;  // never goes backwards, unlike the system clock

// Shared by everything that prints, so lines from different threads don't get mixed up.
// Never held at the same time as SafeStack's own mutex.
inline std::mutex io_mutex;

struct Item {
    std::string text;
    std::string owner;
    int value;
};

struct Stats {
    size_t size = 0;
    long long sum = 0;
    int min = 0;
    int max = 0;
};

class SafeStack {
private:
    std::vector<Item> data;  // a vector rather than std::stack, so it can be iterated and copied
    mutable std::mutex mtx;
    std::condition_variable cv;
    bool finished = false;

public:
    // Returns false if the stack has already been finished.
    bool push(Item new_item) {
        std::lock_guard<std::mutex> lock(mtx);
        if (finished) return false;
        data.push_back(std::move(new_item));
        // Not notify_one: threads in wait_until_time() sleep on the same cv, and one of
        // them could swallow the only wakeup while a thread in pop() stays asleep.
        cv.notify_all();
        return true;
    }

    // Sleeps until there is an item. Returns false once finished and empty.
    bool pop(Item& out) {
        std::unique_lock<std::mutex> lock(mtx);
        cv.wait(lock, [this] { return finished || !data.empty(); });
        if (data.empty()) return false;
        out = std::move(data.back());
        data.pop_back();
        return true;
    }

    // No more pushes. Wakes every sleeping thread; items already pushed can still be popped.
    void finish() {
        std::lock_guard<std::mutex> lock(mtx);
        finished = true;
        cv.notify_all();
    }

    // Sleeps until absolute_time, or until finish(). Returns false when it is time to stop.
    bool wait_until_time(Clock::time_point absolute_time) {
        std::unique_lock<std::mutex> lock(mtx);
        return !cv.wait_until(lock, absolute_time, [this] { return finished; });
    }

    Stats stats() const {
        std::lock_guard<std::mutex> lock(mtx);
        if (data.empty()) return {};

        Stats s{data.size(), 0, data[0].value, data[0].value};
        for (const auto& item : data) {
            s.sum += item.value;
            s.min = std::min(s.min, item.value);
            s.max = std::max(s.max, item.value);
        }
        return s;
    }

    std::vector<Item> snapshot() const {
        std::lock_guard<std::mutex> lock(mtx);
        return data;
    }

    // Prints from a copy, so slow console output never blocks push() or pop().
    void print_all_items() const {
        const std::vector<Item> items = snapshot();

        std::lock_guard<std::mutex> io_lock(io_mutex);
        std::cout << "--- " << items.size() << " items ---\n";
        for (const auto& item : items) {
            std::cout << "  " << item.owner << " | " << item.text << " | " << item.value << "\n";
        }
    }
};
