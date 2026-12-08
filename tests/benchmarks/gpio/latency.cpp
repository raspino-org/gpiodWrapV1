/**
 * @file latency.cpp
 * @brief api benchmarks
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

constexpr int oszi_pin = 17;
constexpr int interval = 500;
constexpr int latency  =  60;

int main() {
    using namespace gpiodwrapv1;

    gpio.configurePin(oszi_pin, OUTPUT);

    while (true) {

        gpio.setPin(oszi_pin, HIGH);
        std::this_thread::sleep_for(std::chrono::microseconds(interval-latency));

        gpio.setPin(oszi_pin, LOW);
        std::this_thread::sleep_for(std::chrono::microseconds(interval-latency));
    }
}
