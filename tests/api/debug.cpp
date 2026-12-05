/**
 * @file  debug.cpp
 * @brief api tests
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

gpiodWrapV1 gpio(30);


int main() {

    using namespace gpiodwrapv1;

    auto state = gpio.configurePin(17, INPUT);
    if (state != 0) {
        gpio.getDebugMsg(state);
        std::cout << "Open vaild chip /dev/gpiochip0\n";
        if (state == -1) gpio.openChip(0);
    }

    auto status = gpio.configurePin(48, OUTPUT);
    if (status != 0) {
        gpio.getDebugMsg(status);
        std::cout << "Configure vaild line GPIO17\n";
        if (state == -7) gpio.configurePin(17, INPUT);
    }

    std::cout << "gpiodWrap ready to use!\n";

}