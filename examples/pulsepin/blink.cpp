/**
 * @file  blink.cpp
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

constexpr int led = 17;


void blink(unsigned int interval_ms) {
    gpio.pulsePin(led, interval_ms, interval_ms);
}


int main() {

    std::cout << "Configure line " << led << " as output and start pulsePin with a 1-second interval.\n\n Exit example Ctrl+C\n";

    gpio.configurePin(led, gpiodWrapV1::OutputMode::OUTPUT);

    blink(1000);

    std::this_thread::sleep_for(std::chrono::seconds(10));
}