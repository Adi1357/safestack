// Two producers, one slower consumer, and two threads that report on a fixed schedule.

#include "safe_stack.h"

#include <random>
#include <thread>

using namespace std::chrono_literals;

std::string random_text(std::mt19937& gen) {
    std::uniform_int_distribution<> dist_len(4, 12);
    std::uniform_int_distribution<> dist_char('a', 'z');

    std::string text(dist_len(gen), ' ');
    for (char& c : text) c = static_cast<char>(dist_char(gen));
    return text;
}

void producer(SafeStack& stack, const std::string& name) {
    std::mt19937 gen(std::random_device{}());  // one per thread, mt19937 is not thread safe
    std::uniform_int_distribution<> dist_val(0, 255);

    auto next_run = Clock::now();
    while (stack.wait_until_time(next_run)) {
        stack.push({random_text(gen), name, dist_val(gen)});
        next_run += 50ms;
    }
}

void consumer(SafeStack& stack, int& popped) {
    Item item;
    while (stack.pop(item)) {
        ++popped;
        std::this_thread::sleep_for(40ms);  // pretend to work
    }
}

void stats_printer(SafeStack& stack) {
    auto next_run = Clock::now() + 200ms;
    while (stack.wait_until_time(next_run)) {
        const Stats s = stack.stats();
        {
            std::lock_guard<std::mutex> io_lock(io_mutex);
            std::cout << "size " << s.size << " | sum " << s.sum
                      << " | min " << s.min << " | max " << s.max << "\n";
        }
        next_run += 200ms;
    }
}

void dump_printer(SafeStack& stack) {
    auto next_run = Clock::now() + 500ms;
    while (stack.wait_until_time(next_run)) {
        stack.print_all_items();
        next_run += 500ms;
    }
}

int main() {
    SafeStack stack;
    int popped = 0;

    std::thread a(producer, std::ref(stack), "alpha");
    std::thread b(producer, std::ref(stack), "beta");
    std::thread c(consumer, std::ref(stack), std::ref(popped));
    std::thread s(stats_printer, std::ref(stack));
    std::thread d(dump_printer, std::ref(stack));

    std::this_thread::sleep_for(1100ms);
    stack.finish();

    for (std::thread* t : {&a, &b, &c, &s, &d}) t->join();
    std::cout << "finished, consumer took " << popped << " items\n";
}
