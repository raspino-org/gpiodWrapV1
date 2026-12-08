/**
 * @file  multi_threads.cpp
 * @brief thread benchmark
/**
 * @file pulse_queue.cpp
 * @brief api tests queue & databases
 *
 * @author Kay Donau
 * @date 12.2026
 *
 * @github https://github.com/raspino-org/gpiodWrapV1
 *
 * gpiodWrapV1 is a part of the Raspino-Project <https://raspino.org>
 * @copyright Copyright (c) 2025-2026 Raspino-Projekt <dev@raspino.org>
 * @license GNU General Public License v3.0 (GPL-3.0-or-later)
 */


#include <chrono>
#include <thread>

#include "gpiodWrapV1.hpp"

gpiodWrapV1 gpio;

constexpr int interval = 500;

int main() {

    using namespace gpiodwrapv1;

    PinFlags flags;
        flags.setUnitMode(PinFlags::MICROS);
        flags.setSpinMode(PinFlags::BUSY);
     
    for(int i=14; i<19; i++) {
        gpio.configurePin(i, OUTPUT);
        gpio.pulsePin(i, flags);
        gpio.pulsePin(i, interval, interval);
    }
    for(int i=23; i<28; i++) {
        gpio.configurePin(i, OUTPUT);
        gpio.pulsePin(i, flags);
        gpio.pulsePin(i, interval, interval);
    }


    while(true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
}