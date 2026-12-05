/**
* @file benchmark gpodwrap.cpp
*
*
* @author Kay Donau
* @date 09.10.2026
*
* @github https://github.com/raspino-org/gpiov2
*
* gpiodWrap is a part of the Raspino-Project <https://raspino.org>
* @copyright Copyright (c) 2025-2026 Raspino-Projekt <dev@raspino.org>
* @license GNU General Public License v3.0 (GPL-3.0-or-later)
*
*
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program. If not, see <https://gnu.org>.
*
* Raspino (TM) is a trademark of the Raspino-Project.
* https://github.com/raspino-org
*/


#include <iostream>
#include <string>
#include <chrono>
#include <vector>
#include <mutex>

#include "../../include/gpiodWrap-1.2.3_benchmark.hpp"
#include "../../include/wp_filetools.hpp"
#include "../../include/wp_logbook.hpp"
#include "../../include/wp_benchmark.hpp"

WPFILETOOLS ft;
WPLOGBOOK logger("test.log", 1024 * 1024, true);
gpiodWrap gpiod(logger);


struct LogEntry {
    int pin;
    unsigned long timestamp;
};

std::vector<LogEntry> logs;
std::mutex log_mutex;
unsigned long start_time = 0;
unsigned long last_time = 0;


unsigned long now_ms() {
    using namespace std::chrono;
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start
    ).count();
}


bool timer_ms(unsigned long interval) {
    unsigned long now = now_ms();

    if (last_time == 0) last_time = now;

    if (now - last_time >= interval) {
        last_time = now;
        return true;
    }

    return false;
}


void handleInterrupt(int pin) {
    unsigned long now = now_ms();
    std::lock_guard<std::mutex> lock(log_mutex);
    logs.push_back({pin, now - start_time});
}

int main() {

    using namespace gpiodwrap;
    logs.reserve(2000);

    std::string flag_path = "/dev/shm/wp_gpio_bench";
    start_time = now_ms();

    if (! ft.exists(flag_path)) {
        std::cout << "The stress test cannot be performed without a GPIO interrupt.\n"
                  << "The `benchmark.sh` script was designed for this purpose; run it with root privileges.\n"
                  << "It simulates interrupts using `gpio-mockup` to execute the test.\n";

        return 0;
    }

    std::string chip_num = ft.readText(flag_path);
    chip_num.erase(chip_num.find_last_not_of("\n\r\t") + 1);

    if (chip_num.empty()) {
        std::cout << "GPIO-Mockup benchmark flag not found or empty!\n"
                  << "Please run the benchmark script first:\n"
                  << "sudo modprobe gpio-mockup gpio_mockup_ranges=-1,30\n";

        return 0;
    }

    if (!gpiod.openChip(std::stoi(chip_num))) {
        std::cout << "Could not open gpiochip" << chip_num << "!\n";

        return 0;
    }

    std::cout << "Successfully opened gpiochip" + chip_num + " for Stress-Test.\n\n"
              << "Raspberry GPIO Stress-Test begin!\n";

    gpiod.bindInterrupt(17, PULLUP, RISING, 4);
    gpiod.bindInterrupt(27, PULLUP, RISING, 8);
    gpiod.bindInterrupt(2, PULLUP, RISING, 16);
    gpiod.bindInterrupt(18, PULLUP, RISING, 32);
    gpiod.bindInterrupt(25, PULLUP, RISING, 64);

    gpiod.watchInterrupt(17, handleInterrupt);
    gpiod.watchInterrupt(27, handleInterrupt);
    gpiod.watchInterrupt(2, handleInterrupt);
    gpiod.watchInterrupt(18, handleInterrupt);
    gpiod.watchInterrupt(25, handleInterrupt);

    while (true) {
        if (timer_ms(2000)) {
            std::cout << "Quit benchmark!\n";
            break;
        }
    }

    std::cout << "Test complete. Analyzing data....\n";

    std::map<int, unsigned long> last_time_per_pin;

    std::cout << "\n--- RESULTS ---\n"
              << "Pin\tTime(ms)\tDelta(ms)\n";

    for (const auto& entry : logs) {
        unsigned long delta = 0;
        if (last_time_per_pin.count(entry.pin)) {
            delta = entry.timestamp - last_time_per_pin[entry.pin];
        }

        std::cout << entry.pin << "\t"
                  << entry.timestamp << "\t\t"
                  << (delta > 0 ? std::to_string(delta) : "-") << "\n";

        last_time_per_pin[entry.pin] = entry.timestamp;
    }
    std::cout << "Total events recorded: " << logs.size() << std::endl;

    gpiod.closeChip();

    return 0;
}