/**
 * @file pwm_queue.cpp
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


#include <iostream>
#include <chrono>
#include <thread>

#include "gpiodWrapV1.hpp"

gpiodWrapV1 gpio;

constexpr int pin = 17;
bool change = true;
int counter = 1;

int main() {

    using namespace gpiodwrapv1;

    gpio.configurePin(pin, OUTPUT);

    PinFlags flags;

    while (true) {

        if (counter <=12){

            std::cout << counter << ": MAIN WRITE FLAGS\n";

            if (change) {

                flags.setWorker(PinFlags::RUN);
                flags.setRunMode(PinFlags::SEQUENCE);
                flags.setInvertMode(PinFlags::DIRECT);
                flags.setSpinMode(PinFlags::OFF);
                flags.setSpinPriority(PinFlags::NONE);
                flags.setIdleDuration(10);

                gpio.pulsePin(pin, flags);
            }
            else {

                flags.setWorker(PinFlags::PAUSE);
                flags.setRunMode(PinFlags::SEQUENCE);
                flags.setInvertMode(PinFlags::INVERT);
                flags.setSpinMode(PinFlags::NOP);
                flags.setSpinPriority(PinFlags::LOW);
                flags.setIdleDuration(1000);

                gpio.pulsePin(pin, flags);

            }

            gpio.pwmPin(pin, 60, 400);

            change = !change;
            counter++;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
    }
}