// Hammers one SafeStack from many threads. Meant to be run under ThreadSanitizer.

#include "safe_stack.h"

#include <atomic>
#include <cstdlib>
#include <thread>

using namespace std::chrono_literals;

void check(bool ok, const char* what) {
    if (ok) return;
    std::cerr << "FAILED: " << what << "\n";
    std::exit(1);
}

// Every item pushed must be popped exactly once, while other threads read and wait.
void every_item_once() {
    const int producers = 4, consumers = 4, per_producer = 5000;
    SafeStack stack;
    std::vector<std::atomic<int>> seen(producers * per_producer);

    std::vector<std::thread> pushing, others;
    for (int p = 0; p < producers; ++p) {
        pushing.emplace_back([&, p] {
            for (int i = 0; i < per_producer; ++i) stack.push({"item", "p", p * per_producer + i});
        });
    }
    for (int c = 0; c < consumers; ++c) {
        others.emplace_back([&] {
            Item item;
            while (stack.pop(item)) ++seen[item.value];
        });
    }
    others.emplace_back([&] {
        auto next_run = Clock::now();
        while (stack.wait_until_time(next_run)) {
            const Stats s = stack.stats();
            check(s.min <= s.max, "stats are consistent");
            for (const Item& item : stack.snapshot()) check(item.text == "item", "snapshot is intact");
            next_run += 1ms;
        }
    });

    for (auto& t : pushing) t.join();
    stack.finish();
    for (auto& t : others) t.join();
    for (const auto& n : seen) check(n == 1, "each item popped exactly once");
}

// finish() must wake threads that are asleep in pop() and in a long wait_until_time().
void finish_wakes_everyone() {
    for (int round = 0; round < 200; ++round) {
        SafeStack stack;
        const auto start = Clock::now();
        std::thread popper([&] {
            Item item;
            check(!stack.pop(item), "pop returns false after finish");
        });
        std::thread waiter([&] {
            check(!stack.wait_until_time(start + 1h), "wait returns false after finish");
        });
        if (round % 2) std::this_thread::sleep_for(1ms);
        stack.finish();
        popper.join();
        waiter.join();
        check(!stack.push({"late", "p", 0}), "push is refused after finish");
    }
}

// A push must reach a sleeping pop() even when timed waiters share the condition variable.
void push_reaches_pop() {
    for (int round = 0; round < 200; ++round) {
        SafeStack stack;
        std::atomic<bool> got{false};
        std::vector<std::thread> waiters;
        for (int i = 0; i < 4; ++i) {
            waiters.emplace_back([&] { stack.wait_until_time(Clock::now() + 1h); });
        }
        std::this_thread::sleep_for(500us);
        std::thread popper([&] {
            Item item;
            got = stack.pop(item);
        });
        std::this_thread::sleep_for(500us);
        stack.push({"wake", "p", 1});

        const auto give_up = Clock::now() + 5s;
        while (!got && Clock::now() < give_up) std::this_thread::sleep_for(100us);
        check(got, "push wakes a sleeping pop");
        stack.finish();
        popper.join();
        for (auto& t : waiters) t.join();
    }
}

// Waking at absolute times means a tick can be late, but never early.
void ticks_do_not_come_early() {
    SafeStack stack;
    const auto start = Clock::now();
    auto next_run = start;
    for (int i = 0; i < 50; ++i) {
        next_run += 2ms;
        check(stack.wait_until_time(next_run), "still running");
        check(Clock::now() >= next_run, "tick is not early");
    }
}

int main() {
    every_item_once();
    finish_wakes_everyone();
    push_reaches_pop();
    ticks_do_not_come_early();
    std::cout << "all passed\n";
}
