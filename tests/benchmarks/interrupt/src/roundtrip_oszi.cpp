#include <iostream>
#include <chrono>
#include <thread>
#include <atomic>


#include "../../include/gpiodWrap-1.2.3_benchmark.hpp"


gpiodWrap gpio;
using namespace gpiodwrap;

std::atomic<bool> pin_state{false};

int main() {


    gpio.configurePin(23, OUTPUT);
    gpio.bindInterrupt(17, PULLUP, BOTH);

    gpio.watchInterrupt(17, [&]{
        bool newState = !pin_state.load(std::memory_order_relaxed);
        pin_state.store(newState, std::memory_order_relaxed);
        gpio.setPin(23, newState ? HIGH : LOW);
    });

    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }

    gpio.closeChip();

    return 0;
}