#include <iostream>
#include <chrono>
#include <vector>
#include <thread>
#include <atomic>
#include <mutex>
#include <algorithm>
#include <pthread.h>

#include "../../include/gpiodWrap-1.2.3_benchmark.hpp"
#include "../../include/wp_logbook.hpp"

struct EventData {
    int pin;
    uint64_t timestamp_ns;
};

std::vector<EventData> global_log;
std::mutex log_mtx;

std::atomic<int> count_pin17{0};
std::atomic<int> count_pin27{0};
std::atomic<int> count_pin22{0};

constexpr int TARGET_EVENTS_PER_PIN = 500;

void handleStressEvent(int pin, uint64_t timestamp_ns) {
    {
        std::lock_guard<std::mutex> lock(log_mtx);
        global_log.push_back({pin, timestamp_ns});
    }

    if (pin == 17) count_pin17++;
    else if (pin == 27) count_pin27++;
    else if (pin == 22) count_pin22++;
}

int main() {
    WPLOGBOOK logger("multipin_stress.log", 1024 * 1024, true);

    struct sched_param param;
    param.sched_priority = 80;
    if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) != 0) {
        logger.write(LogLevel::WARN, "STRESS", "Konnte SCHED_FIFO nicht setzen (sudo empfohlen).");
    }

    using namespace gpiodwrap;
    gpiodWrap gpio(logger);

    std::vector<uint8_t> pins = {17, 27, 22};

    logger.write(LogLevel::INFO, "STRESS", "--- Multi-Pin Concurrent Stress-Test startet ---");
    logger.write(LogLevel::INFO, "STRESS", "Konfiguriere Pins 17, 27 und 22 als Interrupt-Eingänge...");

    global_log.reserve(TARGET_EVENTS_PER_PIN * pins.size() + 50);

    for (uint8_t p : pins) {
        gpio.bindInterrupt(p, PULLUP, RISING);
        if (gpio.anyPinError(p)) {
            logger.write(LogLevel::ERROR, "STRESS", "Fehler bei der Initialisierung von Pin " + std::to_string(p));
            return -1;
        }
        gpio.watchInterrupt(p, handleStressEvent);
    }

    logger.write(LogLevel::INFO, "STRESS", "Lausche auf Events vom ESP (Ziel: je " + std::to_string(TARGET_EVENTS_PER_PIN) + " Events)...");

    auto start_time = std::chrono::steady_clock::now();

    while (true) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        int p17 = count_pin17.load();
        int p27 = count_pin27.load();
        int p22 = count_pin22.load();

        if (p17 >= TARGET_EVENTS_PER_PIN && p27 >= TARGET_EVENTS_PER_PIN && p22 >= TARGET_EVENTS_PER_PIN) {
            break;
        }

        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - start_time
        ).count();

        if (elapsed > 30) {
            std::string timeout_msg = "Timeout! Aktueller Stand - Pin 17: " + std::to_string(p17) + 
                                      ", Pin 27: " + std::to_string(p27) + 
                                      ", Pin 22: " + std::to_string(p22);
            logger.write(LogLevel::WARNING, "STRESS", timeout_msg);
            break;
        }
    }

    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - start_time
    ).count();

    std::sort(global_log.begin(), global_log.end(), [](const EventData& a, const EventData& b) {
        return a.timestamp_ns < b.timestamp_ns;
    });

    logger.write(LogLevel::INFO, "STRESS", "--- TIMING-KORRELATION ---");

    for (size_t i = 1; i < 10 && i < global_log.size(); ++i) {
        uint64_t diff_ns = global_log[i].timestamp_ns - global_log[i-1].timestamp_ns;
        std::string corr_line = "Event " + std::to_string(i) + " -> Pin " + 
                                std::to_string(static_cast<int>(global_log[i].pin)) + 
                                " Diff: " + std::to_string(diff_ns) + " ns";
        logger.write(LogLevel::INFO, "STRESS", corr_line);
    }

    std::string results_msg = "--- STRESS TEST ERGEBNISSE ---\n"
                              "Benötigte Zeit: " + std::to_string(duration) + " ms\n"
                              "Pin 17 Events: " + std::to_string(count_pin17.load()) + "\n"
                              "Pin 27 Events: " + std::to_string(count_pin27.load()) + "\n"
                              "Pin 22 Events: " + std::to_string(count_pin22.load()) + "\n"
                              "Gesamt geloggte Events: " + std::to_string(global_log.size());
    logger.write(LogLevel::INFO, "STRESS", results_msg);

    gpio.closeChip();
    logger.write(LogLevel::INFO, "STRESS", "Test erfolgreich beendet.");

    return 0;
}