/**
 * @file  frequency.cpp
 * @brief pulsePin example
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
#include <iostream>

#include "gpiodWrapV1.hpp"

gpiodWrapV1 gpio;

#include <iostream>
#include <thread>
#include <chrono>

constexpr int led = 17;
double interval_ms = 1000.0;

int main() {
    using namespace gpiodwrapv1;

    std::cout << "Exit pulsePin frequency sweep Ctrl+C\n";

    gpio.configurePin(led, OUTPUT);

    for (int i = 0; i < 6; i++) {
        gpio.pulsePin(led, static_cast<int>(interval_ms), static_cast<int>(interval_ms));

        double frequency = 1000.0 / (interval_ms * 2.0);
        std::cout << "Interval: " << interval_ms << " ms | " << frequency << " Hz\n";
        
        interval_ms /= 2.0;

        std::this_thread::sleep_for(std::chrono::seconds(4));
    }
}

