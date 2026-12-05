/**
 * @file  configure_pin.cpp
 * @brief configurePin example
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


int main() {

    using namespace gpiodwrapv1;

    std::cout << "Check configuration:\n"
              << " using gpiod v2 'gpioinfo -c 0'  chip number\n"
              << " using gpiod v1 'gpioinfo gpiochip0'  chip number\n"
              << "Exit CTRL + C\n";

    gpio.configurePin(17, OUTPUT);        // PinOutputMode:: OUTPUT, PUSH_PULL, OUTPUT_PULLUP, OPEN_DRAIN, OPEN_SOURCE 

    gpio.configurePin(18, INPUT);         // PinInputMode:: PULLUP, PULLDOWN, BIAS_DISABLE

    gpio.configurePin(27, INPUT, 40);     // uint16_t Integer debounce time 

                                          // Event line example
    gpio.configurePin(22, INPUT, FALLING, 40, ACTIVE_LOW, "myGPIO");


    PinConfig conf;
        conf.dir      = INPUT;             // INPUT, OUTPUT
        conf.bias     = PULLUP;            // PULLUP, PULLDOWN, BIAS_DISABLE
        conf.edge     = RISING;            // RISING, FALLING, BOTH
        conf.unit     = MILLIS;            // MILLIS, MICROS
        conf.consumer = "myGPIO";          // Name of consumer
        conf.debounce = 40;                // Kernel debounce

    gpio.configurePin(23, conf);


    PinConfig cfg;
        cfg.dir      = OUTPUT;            // INPUT, OUTPUT
        cfg.drive    = OPEN_DRAIN;        // PUSH_PULL, OPEN_DRAIN, OPEN_SOURCE
        cfg.consumer = "myGPIO";          // Name of consumer

    gpio.configurePin(17, cfg);


    while (true) { std::this_thread::sleep_for(std::chrono::milliseconds(400)); }
}