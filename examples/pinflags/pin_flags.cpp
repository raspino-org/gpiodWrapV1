/**
 * @file  pin_flags.cpp
 * @brief PinFlags example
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

constexpr int oszi_pin = 17;

int main () {

    using namespace gpiodwrapv1;

    std::cout << "Configure line " << oszi_pin << " as output & set PinFlags & starts pulse generator\n\n Exit example Ctrl+C\n";

    gpio.configurePin(oszi_pin, OUTPUT);


    PinFlags flags;
        flags.setWorker(PinFlags::RUN);
        flags.setRunMode(PinFlags::LOOP);
        flags.setInvertMode(PinFlags::DIRECT);
        flags.setUnitMode(PinFlags::MILLIS);
        flags.setSpinMode(PinFlags::NOP);
        flags.setSpinLatency(PinFlags::BALANCED);
        flags.setSpinPriority(PinFlags::NONE);
        flags.setJitterOffset(PinFlags::OFFSET_120);
        flags.setIdleDuration(200);

    gpio.pulsePin(oszi_pin, flags);

    gpio.pulsePin(oszi_pin, 800, 1200);

    while (true) { std::this_thread::sleep_for(std::chrono::milliseconds{100}); }
}