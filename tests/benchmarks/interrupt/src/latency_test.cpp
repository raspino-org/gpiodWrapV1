#include <iostream>
#include <chrono>
#include <vector>
#include <thread>
#include <atomic>
#include <numeric>
#include <mutex>
#include <pthread.h>

#include "../../include/gpiodWrap-1.2.3_benchmark.hpp"
#include "../../include/wp_logbook.hpp"

// Thread-sichere Erfassung der Event-Zeitstempel
struct EventRecord {
    int pin;
    std::chrono::steady_clock::time_point timestamp;
};

std::vector<EventRecord> event_logs;
std::mutex log_mutex;
std::atomic<int> event_counter{0};

constexpr int TARGET_EVENTS = 100;

void handleInterrupt(int pin) {
    auto now = std::chrono::steady_clock::now();
    {
        std::lock_guard<std::mutex> lock(log_mutex);
        if (event_counter < TARGET_EVENTS) {
            event_logs.push_back({pin, now});
            event_counter++;
        }
    }
}

int main() {


// Im main() direkt zu Beginn aufrufen:
struct sched_param param;
param.sched_priority = 80;
if (pthread_setschedparam(pthread_self(), SCHED_FIFO, &param) != 0) {
    std::cerr << "Konnte SCHED_FIFO nicht setzen (sudo erforderlich!)\n";
}

    using namespace gpiodwrap;

    WPLOGBOOK logger("esp_latency_test.log", 1024 * 1024, true);
    gpiodWrap gpio(logger);

    constexpr uint8_t IN_PIN = 17;

    logger.write(LogLevel::INFO, "ESP_TEST", "--- ESP Hardware-Input Timing-Test startet ---");

    event_logs.reserve(TARGET_EVENTS + 10);

    // Pin 17 als Input mit RISING Flanke konfigurieren (minimales Debounce: 1ms)
    gpio.bindInterrupt(IN_PIN, PULLUP, RISING);
    if (gpio.anyPinError(IN_PIN)) {
        std::cerr << "Fehler bei der Pin-Initialisierung von Pin " << (int)IN_PIN << "!\n";
        return -1;
    }

    gpio.watchInterrupt(IN_PIN, handleInterrupt);
    
    std::cout << "Warte auf Impulse vom ESP (Ziel: " << TARGET_EVENTS << " Events)...\n";

    // Warten, bis alle Events erfasst wurden oder Timeout nach 30 Sekunden
    auto start_wait = std::chrono::steady_clock::now();
    while (event_counter < TARGET_EVENTS) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - start_wait
        ).count();

        if (elapsed > 30) {
            std::cout << "Timeout! Es wurden nur " << event_counter.load() << " von " << TARGET_EVENTS << " Events empfangen.\n";
            break;
        }
    }

    // Statistische Auswertung der Delta-Zeiten (Abstände zwischen aufeinanderfolgenden Pulsen)
    std::vector<double> deltas;
    {
        std::lock_guard<std::mutex> lock(log_mutex);
        if (event_logs.size() > 1) {
            for (size_t i = 1; i < event_logs.size(); ++i) {
                auto diff = std::chrono::duration_cast<std::chrono::microseconds>(
                    event_logs[i].timestamp - event_logs[i-1].timestamp
                ).count();
                deltas.push_back(diff);
            }
        }
    }

    if (!deltas.empty()) {
        double sum = 0;
        double min_delta = deltas[0];
        double max_delta = deltas[0];
        for (double d : deltas) {
            sum += d;
            if (d < min_delta) min_delta = d;
            if (d > max_delta) max_delta = d;
        }
        double avg = sum / deltas.size();

        std::cout << "\n--- ESP INPUT BENCHMARK RESULTS ---\n";
        std::cout << "Erfasste Events: " << event_logs.size() << "\n";
        std::cout << "Min Delta:   " << min_delta << " us\n";
        std::cout << "Max Delta:   " << max_delta << " us\n";
        std::cout << "Ø Delta:     " << avg << " us\n";
        std::cout << "Jitter (Max-Min): " << (max_delta - min_delta) << " us\n";
    } else {
        std::cout << "Keine ausreichenden Delta-Daten erfasst.\n";
    }

    gpio.closeChip();
    return 0;
}