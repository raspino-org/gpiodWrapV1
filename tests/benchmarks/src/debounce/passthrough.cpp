/**
 * @file  debounce.cpp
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



#include <array>
#include <chrono>
#include <thread>

#include "gpiodWrapV1.hpp"

gpiodWrapV1 gpio;


constexpr int passthrough_1 = 17;

constexpr int button_1 = 23;



std::array<std::string, 120> look_passthrough{};
uint8_t circles = 0;

int main() {

    using namespace gpiodwrapv1;
    using clock = std::chrono::steady_clock;

    std::cout << "Exit getPin buttondebouncing Ctrl+C\n\n";

    gpio.configurePin(passthrough_1, OUTPUT);
    gpio.configurePin(button_1, PULLUP, BOTH, 20);

    int count_1 = 0;

    auto last_activity = clock::now();

    gpio.interruptPin(button_1, [&](int pin, auto val) { 
            gpio.setPin(passthrough_1, LOW);
            last_activity = clock::now();
            look_passthrough[circles] = "button_1";
            circles++;
            ++count_1;
    });


    while (circles < 40) {
        auto now = clock::now();

        // Reset counters automatically after 200 ms of silence (when button is released)
        if ((count_1 > 0) && std::chrono::duration_cast<std::chrono::milliseconds>(now - last_activity).count() > 200) {
            count_1 = 0;
            look_passthrough[circles] = "--- Counters reset ---";
            circles++;
        }

        gpio.setPin(passthrough_1, HIGH);

        std::this_thread::yield();
    }
std::cout << static_cast<int>(circles) << "\n";

   for (int i=0; i<40; i++) std::cout << look_passthrough[i] << "\n";

    return 0;
}