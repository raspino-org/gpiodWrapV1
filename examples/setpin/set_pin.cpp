/**
 * @file set_pin.cpp
 * @brief setPin example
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


#include <iostream>
#include <chrono>
#include <thread>

#include "gpiodWrapV1.hpp"

gpiodWrapV1 gpio(0);

constexpr int led = 17;

int main() {
    using namespace gpiodwrapv1;

    std::cout << "Set a one-time interval for the LED.\n\nExit example Ctrl+C\n";

    int res = gpio.configurePin(led, OUTPUT);
    if (res != 0) gpio.getDebugMsg(res);

    while(true) {

        int val = gpio.setPin(led, HIGH);
        if (val != 0) gpio.getDebugMsg(res);
        std::this_thread::sleep_for(std::chrono::milliseconds{1000});

        gpio.setPin(led, LOW);
        std::this_thread::sleep_for(std::chrono::milliseconds{1000});

    }
}