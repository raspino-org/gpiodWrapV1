/**
 * @file  frequency_stress.cpp
 * @brief pulsePin benchmark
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
int interval = 1000;


int main() {

    using namespace gpiodwrapv1;

    gpio.configurePin(oszi_pin, OUTPUT);

    PinFlags flags;
    flags.setUnitMode(PinFlags::MICROS);
    flags.setSpinMode(PinFlags::BUSY);
    flags.setSpinPriority(PinFlags::HIGH);

    gpio.pulsePin(oszi_pin, flags);

    for (int i = 0; i < 7; i++) {

        gpio.pulsePin(oszi_pin, interval, interval);

        float frequency = 1000.0 / (interval * 2); 

        std::cout << "Interval: " << interval << " us | " << frequency << " kHz\n";
        interval /= 2;

        std::this_thread::sleep_for(std::chrono::seconds(4));
    }
}