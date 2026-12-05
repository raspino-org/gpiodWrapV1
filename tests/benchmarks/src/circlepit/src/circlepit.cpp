
#include <iostream>
#include <vector>

#include "../../include/gpiodWrap-1.2.3_benchmark.hpp"
#include "../../include/wp_logbook.hpp"
#include "../../include/wp_benchmark.hpp"

WPLOGBOOK logger("circlepit.log", 1024 * 1024, true); 
WPBENCHMARK bench;
gpiodWrap gpiod(logger);

void spin_radiopulse_us(uint32_t us, uint8_t overhead_offset = 20, uint16_t wakeup_offset = 200) {

    uint32_t total_us = us + overhead_offset;
    auto now = std::chrono::steady_clock::now();
    auto end = now + std::chrono::microseconds(total_us);
    // Sleeping is worthwhile from 600 upwards.
    if (total_us > 600) {
         uint32_t margin_us = std::min((uint32_t)(us / 5), (uint32_t)wakeup_offset);
         std::this_thread::sleep_until(end - std::chrono::microseconds(margin_us));
    }
    
    while (std::chrono::steady_clock::now() < end) {
        #if defined(__x86_64__) || defined(_M_X64)
            asm volatile("pause" ::: "memory");
        #elif defined(__arm__) || defined(__aarch64__)
            asm volatile("yield" ::: "memory");
        #else
            asm volatile("nop" ::: "memory");
        #endif
    }
}

int main() {
 
    using namespace gpiodwrap;

    constexpr uint8_t OSZI_PIN = 17;
    constexpr uint8_t BURST_COUNT = 10;
    
    logger.write(LogLevel::INFO, "BENCHMARK", "--- GPIO Hardware-Oszilloskop-Test startet ---");

    gpiod.configurePin(OSZI_PIN, OUTPUT);
    if (gpiod.anyPinError(OSZI_PIN)) {
        logger.write(LogLevel::ERROR, "TEST", "Pin konnte nicht initialisiert werden!");
        return -1;
    }

    gpiod.setPin(OSZI_PIN, LOW);

    logger.write(LogLevel::INFO, "TEST 1", "WarmUp Sende 500us Rechteck-Signal für 5 Sekunden");
    auto startTime = std::chrono::steady_clock::now();
    
    while (std::chrono::steady_clock::now() - startTime < std::chrono::seconds(5)) {
        gpiod.setPin(OSZI_PIN, HIGH);
        spin_radiopulse_us(500, 0);
        gpiod.setPin(OSZI_PIN, LOW);
        spin_radiopulse_us(500, 0);
    }

    double stressLoad1 = bench.captureLoad();
    logger.write(LogLevel::INFO, "RESULT 1", "Belastungstest CPU: " + std::to_string(stressLoad1) + "%"); 
    bench.reset();

    std::this_thread::sleep_for(std::chrono::milliseconds(1000));




    logger.write(LogLevel::INFO, "TEST 2", "HellRide Sende 1000 frames a 40 flags Abstand 60ms");   
    for (int i = 0; i < 1000; ++i) {

        for(int pulse = 0; pulse < 40; ++pulse) {
            gpiod.setPin(OSZI_PIN, HIGH);
            spin_radiopulse_us(400, 0, 200);
            gpiod.setPin(OSZI_PIN, LOW);
            spin_radiopulse_us(800, 0, 200);
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(60));

        if (i % 100 == 0) {
            std::cout << "Frame " << i << " gesendet..." << std::endl;
        }
    }

    double stressLoad2 = bench.captureLoad();
    logger.write(LogLevel::INFO, "RESULT 2", "Belastungstest CPU: " + std::to_string(stressLoad2) + "%");
    bench.reset();

    std::this_thread::sleep_for(std::chrono::milliseconds(1000));




    logger.write(LogLevel::INFO, "TEST 3", "DutyCycle Sende 1000 frames a 40 flags");    
    for (int i = 0; i < 1000; ++i) {

        for(int pulse = 0; pulse < 40; ++pulse) {
            gpiod.setPin(OSZI_PIN, HIGH);
            spin_radiopulse_us(400, 0, 200);
            gpiod.setPin(OSZI_PIN, LOW);
            spin_radiopulse_us(800, 0, 200);
        }

        if (i % 100 == 0) {
            std::cout << "Frame " << i << " gesendet..." << std::endl;
        }
    }

    double stressLoad3 = bench.captureLoad();
    logger.write(LogLevel::INFO, "RESULT 3", "Belastungstest CPU: " + std::to_string(stressLoad3) + "%");
    

    logger.write(LogLevel::INFO, "TEST", "Test beendet. Schalte Pin aus.");
    gpiod.setPin(OSZI_PIN, LOW);

    return 0;
}