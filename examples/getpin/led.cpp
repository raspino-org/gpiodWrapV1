/**
 * @file getPin example led.cpp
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

gpiodWrapV1 gpio;

constexpr int led = 17;
constexpr int button = 27;

int main() {
    using namespace gpiodwrapv1;

    std::cout << "Press button on line " << button << " or exit example Ctrl+C\n";

    gpio.configurePin(button, PULLUP, 30);
    gpio.configurePin(led, OUTPUT);

    while(true) {

        auto line_event = gpio.getPin(button);

        if (line_event == ERROR) {
            std::cerr << "Line read failed!\n";
        }
        else if (line_event == HIGH) {
            gpio.setPin(led, LOW);
        }
        else if (line_event == LOW) {
            gpio.setPin(led, HIGH);
        }


        std::this_thread::sleep_for(std::chrono::milliseconds{200});

    }
}
