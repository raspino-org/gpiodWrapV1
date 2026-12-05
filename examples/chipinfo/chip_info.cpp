/**
 * @file  chip_info.cpp
 * @brief chipinfo example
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
#include "gpiodWrapV1.hpp"

gpiodWrapV1 gpio;

int main() {

    std::cout << gpio.getChipInfo() << "\n";

}