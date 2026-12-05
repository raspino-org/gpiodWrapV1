/**
 * @class-file gpiodWrap.hpp
 * @brief Lightweight C++ wrapper for libgpiod GPIO access.
 *
 * Simplifies GPIO input/output handling on Linux systems using libgpiod.
 * Supports basic operations such as set/get, toggling, and automatic cleanup.
 *
 * Requires:
 *  - libgpiod (version 2.x recommended)
 *
 * @author Kay Donau
 * @version 1.2.3
 * @date 09.10.2026
 *
 * @github https://github.com/raspino-org/gpiodWrap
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


#pragma once
#include <iostream>

#include <gpiod.h>

#include <map>
#include <queue>
#include <mutex>
#include <atomic>
#include <chrono>
#include <bitset>
#include <thread>
#include <memory>
#include <variant>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <optional>
#include <unistd.h>
#include <algorithm>
#include <filesystem>
#include <functional>
#include <condition_variable>

#ifndef GPIODWRAP_NO_SIGNALS
   #include <csignal>
#endif

#include "wp_logbook.hpp"


template<typename>
inline constexpr bool always_false = false;


class gpiodWrap {
public:

    enum class PinDirection {
        INPUT,
        OUTPUT,
        PULLUP,
        PULLDOWN
    };

    enum class PinValue {
        LOW = 0,
        HIGH = 1
    };

    enum class PinEdge {
        NONE,
        RISING,
        FALLING,
        BOTH
    };

    enum class PinEvent {
        NO_EVENT,
        IS_RISING,
        IS_FALLING
    };

    enum class InterruptDebounceMode {
        NONE,
        KERNEL,
        API
    };

    enum class ErrorRegister : uint16_t {
        NO_ERRORS = 0,
        PERMISSION_DENIED,
        SYSTEM_OUT_OF_MEMORY,
        KERNEL_BUFFER_OVERFLOW,
        HARDWARE_LOST,
        INVALID_ARGUMENT,
        CHIP_NOT_FOUND,
        CHIP_NOT_OPEN,
        NO_CHIP_OPEN,
        PIN_ALREADY_LOCKED,
        PIN_INVALID,
        PIN_READ_FAILED,
        PIN_WRITE_FAILED,
        REQUEST_FAILED
    };


    explicit gpiodWrap(WPLOGBOOK& logger, int chipNum = -1) : m_logger(logger) {

#ifndef GPIODWRAP_NO_SIGNALS
        setupSignalHandling();
#endif
        openChip(chipNum);
    }


    ~gpiodWrap() { closeChip(); }



/**************************************************************
*
*       Basic methods
*
**************************************************************/

    bool openChip(int num = -1) {
        if (chip) closeChip();

        std::string path = (num == -1) ? findChip() : "/dev/gpiochip" + std::to_string(num);
        chip = gpiod_chip_open(path.c_str());

        if (!chip) {
            setGlobalError(ErrorRegister::CHIP_NOT_OPEN);
            return false;
        }

        chip_closing.store(false);
        return true;
    }


void closeChip() {
    bool expected = false;
    if (!chip_closing.compare_exchange_strong(expected, true)) return;

    // 1. Erst alle Threads sauber stoppen und einsammeln (keine doppelten Flags nötig!)
    stopAllThreads();
    stopInterruptWorker();

    // 2. Jetzt aufgeräumt die Hardware-Ressourcen und Queues freigeben
    {
        std::scoped_lock lock(pin_mtx, interrupt_queue_mtx);

        while (!interrupt_queue.empty()) 
            interrupt_queue.pop();

        for (auto& [pin, variant] : pins) {
            std::visit([pin, this](auto& arg) {
                using T = std::decay_t<decltype(arg)>;
                if constexpr (!std::is_same_v<T, std::monostate>) {
                    Pin* linePtr = nullptr;
                    if constexpr (std::is_same_v<T, Pin>) linePtr = &arg;
                    else if constexpr (std::is_same_v<T, InputPin>) linePtr = &arg.line;
                    else if constexpr (std::is_same_v<T, EventPin>) linePtr = &arg.line;
                    else if constexpr (std::is_same_v<T, InterruptPin>) linePtr = &arg.line;

                    if (linePtr && linePtr->request) {
                        if (linePtr->direction == PinDirection::OUTPUT) 
                            safeStatePin(linePtr->request, pin);
                        gpiod_line_request_release(linePtr->request);
                        linePtr->request = nullptr;
                    }
                }
            }, variant);
        }

        pins.clear();
    }

    // 3. Chip-Handle endgültig schließen
    if (chip) {
        gpiod_chip_close(chip);
        chip = nullptr;
        chip_data.reset();
    }
}


    void configurePin(uint8_t pin, PinDirection dir) {
        registerPin(pin, dir, PinEdge::NONE);
    }


    void setPin(uint8_t pin, PinValue value) {
        std::scoped_lock lock(pin_mtx);

        if (pinInvailedLocked(pin)) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
            return;
        }

        const int ret = gpiod_line_request_set_value(line->request, pin, static_cast<gpiod_line_value>(value));

        if (ret < 0) setPinError(pin, ErrorRegister::PIN_WRITE_FAILED);
    }


    std::optional<PinValue> getPin(uint8_t pin, unsigned long debounce_ms = 0) {
        std::scoped_lock lock(pin_mtx);

        const auto rawValue = readPinLocked(pin);
        if (!rawValue.has_value()) {
            return std::nullopt;
        }

        const bool val = rawValue.value();

        if (debounce_ms == 0) {

            auto it = pins.find(pin);
            if (it != pins.end()) {
                std::visit([](auto& arg) {
                    using T = std::decay_t<decltype(arg)>;
                    if constexpr (std::is_same_v<T, InputPin> || 
                                 std::is_same_v<T, EventPin> || 
                                 std::is_same_v<T, InterruptPin>) {
                        arg.pinDebounceState.initialized = true;
                    }
                }, it->second);
            }
            return val ? PinValue::HIGH : PinValue::LOW;
        }

        return getDebouncedPinLocked(pin, val, debounce_ms) ? PinValue::HIGH : PinValue::LOW;
    }



    std::optional<PinEvent> getPinEvent(uint8_t pin, unsigned long debounce_ms = 0) {
        std::scoped_lock lock(pin_mtx);

        if (pinInvailedLocked(pin)) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
            return std::nullopt;
        }

        gpiod_line_request* request = nullptr;
        DebounceState* debouncePtr = nullptr;

        std::visit([&request, &debouncePtr](auto& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, EventPin>) {
                request = arg.line.request;
                debouncePtr = &arg.eventDebounceState; 
            }
        }, it->second);

        if (!request || !debouncePtr) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
            return std::nullopt;
        }

        const int value = gpiod_line_request_get_value(request, pin);
        if (value < 0) {
            setPinError(pin, ErrorRegister::PIN_READ_FAILED);
            return std::nullopt;
        }

        const bool rawValue = (value != 0);
        const bool oldValue = debouncePtr->stableValue;
        const bool wasInitialized = debouncePtr->initialized;
        const bool newValue = updateDebounceStateLocked(*debouncePtr, rawValue, debounce_ms);

        if (!wasInitialized) return PinEvent::NO_EVENT;
        if (oldValue == newValue) return PinEvent::NO_EVENT;

        return newValue ? PinEvent::IS_RISING : PinEvent::IS_FALLING;
    }


    void resetPin(uint8_t pin, PinValue default_value = PinValue::LOW) {
        std::scoped_lock lock(pin_mtx);
        
        if (pinInvailedLocked(pin)) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
            return;
        }

        clearPinErrors(pin);

        std::visit([pin, default_value](auto& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, Pin>) {
                if (arg.request && arg.direction == PinDirection::OUTPUT) {
                    gpiod_line_request_set_value(arg.request, pin, static_cast<gpiod_line_value>(default_value));
                }
            } else if constexpr (std::is_same_v<T, InputPin>) {
                arg.pinDebounceState = DebounceState{};
            } else if constexpr (std::is_same_v<T, EventPin> || std::is_same_v<T, InterruptPin>) {
                arg.eventDebounceState = DebounceState{};
            }
        }, it->second);
    }


    void bindInterrupt(uint8_t pin, PinDirection dir, PinEdge edge = PinEdge::BOTH, InterruptDebounce debounce_ms = InterruptDebounceMode::NONE()) {
        if (dir == PinDirection::OUTPUT && edge != PinEdge::NONE) {
            setGlobalError(ErrorRegister::INVALID_ARGUMENT);
            return;
        }
        
        registerPin(pin, dir, edge, debounce_ms);
    }


    template <typename Func>
    void watchInterrupt(uint8_t pin, Func userCallback) {
        if (!chip) {
            setGlobalError(ErrorRegister::CHIP_NOT_OPEN);
            return;
        }

        stopPinThread(pin);

        gpiod_line_request* req = nullptr;
        PinEdge requestedEdge = PinEdge::NONE;

        {
            std::scoped_lock lock(pin_mtx);
        if (pinInvailedLocked(pin)) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
            return;
        }
            req = it->second.request;
            requestedEdge = it->second.edge;
        }

        if (!req) {
            setPinError(pin, ErrorRegister::REQUEST_FAILED);
            return;
        }

        std::function<void(int, PinEdge, uint64_t)> callback;
        if constexpr (std::is_invocable_v<Func, int, PinEdge, uint64_t>) {
            callback = userCallback;
        }
        else if constexpr (std::is_invocable_v<Func, int, PinEdge>) {
            callback = [userCallback](int pin, PinEdge edge, uint64_t) { userCallback(pin, edge); };
        }
        else if constexpr (std::is_invocable_v<Func, int>) {
            callback = [userCallback](int pin, PinEdge, uint64_t) { userCallback(pin); };
        }
        else if constexpr (std::is_invocable_v<Func>) {
            callback = [userCallback](int, PinEdge, uint64_t) { userCallback(); };
        }
        else {
            static_assert(always_false<Func>, "Callback must be void(), void(int), void(int, PinEdge), or void(int, PinEdge, uint64_t).");
        }

        startInterruptWorker();

        auto runFlag = std::make_shared<std::atomic_bool>(true);

        {
            std::scoped_lock lock(pin_mtx);
            auto it = pins.find(pin);
            if (it == pins.end()) {
                setPinError(pin, ErrorRegister::PIN_INVALID);
                return;
            }
            it->second.running = runFlag;
        }

        std::thread t([this, pin, req, requestedEdge, callback, runFlag]() mutable {
            gpiod_edge_event_buffer* buffer = gpiod_edge_event_buffer_new(16);
            if (!buffer) {
                setGlobalError(ErrorRegister::SYSTEM_OUT_OF_MEMORY);
                return;
            }

            while (runFlag->load() && !chip_closing.load()) {
                const int waitRes = gpiod_line_request_wait_edge_events(req, 50000);

                if (waitRes < 0) break;
                if (waitRes == 0) continue;

                const int eventCount = gpiod_line_request_read_edge_events(req, buffer, 16);
                if (eventCount < 0) {
                    if (!runFlag->load() || chip_closing.load()) break;
                    setPinError(pin, ErrorRegister::PIN_READ_FAILED);
                    continue;
                }

                for (size_t i = 0; i < eventCount; ++i) {
                    if (!runFlag->load() || chip_closing.load()) break;

                    gpiod_edge_event* event = gpiod_edge_event_buffer_get_event(buffer, i);
                    if (!event) continue;

                    const auto eventType = gpiod_edge_event_get_event_type(event);
                    const bool isRising  = (eventType == GPIOD_EDGE_EVENT_RISING_EDGE);
                    const bool isFalling = (eventType == GPIOD_EDGE_EVENT_FALLING_EDGE);

                    bool match = false;
                    if (requestedEdge == PinEdge::BOTH) match = true;
                    else if (requestedEdge == PinEdge::RISING && isRising) match = true;
                    else if (requestedEdge == PinEdge::FALLING && isFalling) match = true;

                    if (!match) continue;

                    PinEdge currentEdge = PinEdge::NONE;
                    if (isRising) currentEdge = PinEdge::RISING;
                    else if (isFalling) currentEdge = PinEdge::FALLING;
                    else currentEdge = PinEdge::BOTH;

                    const uint64_t event_ns = gpiod_edge_event_get_timestamp_ns(event);

                    {
                        std::scoped_lock lock(interrupt_queue_mtx);
                        interrupt_queue.push(InterruptEvent{ pin, currentEdge, event_ns, callback });
                    }

                    interrupt_cv.notify_one();
                }
            }
            gpiod_edge_event_buffer_free(buffer);
        });

        {
            std::scoped_lock lock(pin_mtx);

            auto it = pins.find(pin);
            if (it == pins.end()) {
                setPinError(pin, ErrorRegister::PIN_INVALID);
                runFlag->store(false);
                if (t.joinable()) t.detach();
                return;
            }
            it->second.thread = std::move(t);
        }
    }


    void releasePin(int pin) {


        if (pinInvailedLocked(pin)) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
            return std::nullopt;
        }

        Pin* linePtr = nullptr;
        std::visit([&linePtr](auto& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, Pin>) {
                linePtr = &arg;
            } else if constexpr (std::is_same_v<T, InputPin> || 
                                 std::is_same_v<T, EventPin> || 
                                 std::is_same_v<T, InterruptPin>) {
                linePtr = &arg.line;
            }
        }, it->second);

        if (linePtr && linePtr->request) {
            if (linePtr->direction == PinDirection::OUTPUT) {
                safeStatePin(linePtr->request, pin);
            }
            gpiod_line_request_release(linePtr->request);
            linePtr->request = nullptr;
        }

        pins.erase(pin); 
        clearPinErrors(pin);
    }




/**************************************************************
*
*       Error handling
*
**************************************************************/

    bool hasGlobalError(ErrorRegister err) const {
        std::scoped_lock lock(error_mtx);
        return globalErrors.test(static_cast<size_t>(err));
    }


    bool anyGlobalError() const {
        std::scoped_lock lock(error_mtx);
        return globalErrors.any();
    }


    bool hasPinError(uint8_t pin, ErrorRegister err) const {
        std::scoped_lock lock(error_mtx);

        auto it = pinErrors.find(pin);
        if (it == pinErrors.end()) return false;

        return it->second.test(static_cast<size_t>(err));
    }


    bool anyPinError(uint8_t pin) const {
        std::scoped_lock lock(error_mtx);

        auto it = pinErrors.find(pin);
        if (it == pinErrors.end()) return false;

        return it->second.any();
    }


    int getGlobalErrorNum() {
        std::scoped_lock lock(error_mtx);

        if (globalErrors.any()) {
            for (int i=1; i<=8; i++)
                if (globalErrors.test(i)) return i;
        }
        return 0;
    }


    int getPinErrorNum(uint8_t pin) {
        std::scoped_lock lock(error_mtx);

        auto it = pinErrors.find(pin);
        if (it == pinErrors.end()) return 0;

        if (it->second.any()) {
            for (int i=9; i<=13; i++)
                if (it->second.test(i)) return i;
        }
        return 0;
    }


    void clearGlobalError(ErrorRegister err) {
        std::scoped_lock lock(error_mtx);
        globalErrors.reset(static_cast<size_t>(err));
    }


    void clearGlobalErrors() {
        std::scoped_lock lock(error_mtx);
        globalErrors.reset();
    }


    void clearPinError(uint8_t pin, ErrorRegister err) {
        std::scoped_lock lock(error_mtx);

        auto it = pinErrors.find(pin);
        if (it == pinErrors.end()) return;
        it->second.reset(static_cast<size_t>(err));
        if (it->second.none()) pinErrors.erase(it);
    }


    void clearPinErrors(uint8_t pin) {
        std::scoped_lock lock(error_mtx);

        auto it = pinErrors.find(pin);
        if (it == pinErrors.end()) return;
        it->second.reset();
        if (it->second.none()) pinErrors.erase(it);   
    }




/**************************************************************
*
*       Comfort features
*
**************************************************************/

    std::string getChipInfo() {
        if (!chip || !readChipInfo()) return "No chip found";

        std::stringstream ss;
        ss << "Chip fd = " << chip_data.fd    << "\n";
        ss << "Lines = "   << chip_data.lines << "\n";
        ss << "Name = "    << chip_data.name  << "\n";
        ss << "Label = "   << chip_data.label << "\n";
        ss << "Path = "    << chip_data.path  << "\n";
        chip_data.reset();

        return ss.str();
    }


    std::string getStrErr() const {
        std::scoped_lock lock(error_mtx);

        bool hasGlobalErr = globalErrors.any();
        bool hasPinErr = false;
        for (const auto& [pin, errBitset] : globalErrors) {
            if (errBitset.any()) {
                hasPinErr = true;
                break;
            }
        }

        if (!hasGlobalErr && !hasPinErr) return strError(static_cast<uint8_t>(ErrorRegister::NO_ERRORS));

        std::string result;

        if (hasGlobalErr) {
            result += "[GLOBAL ERRORS]:\n";
            for (size_t i = 0; i < globalErrors.size(); ++i) {
                if (globalErrors.test(i)) {
                    result += "  - " + strError(static_cast<uint8_t>(i)) + "\n";
                }
            }
        }

        if (hasPinErr) {
            if (!result.empty()) result += "\n";
            result += "[PIN ERRORS]:\n";
        
            for (const auto& [pin, errBitset] : globalErrors) {
                if (errBitset.none()) continue;

                for (size_t i = 0; i < errBitset.size(); ++i) {
                    if (errBitset.test(i)) result += "  - " + strError(static_cast<uint8_t>(i), pin) + "\n";
                }
            }
        }
        return result;
    }


    std::string getStrErrPin(uint8_t pin) const {
        std::scoped_lock lock(error_mtx);

        std::string result;

        for (size_t i = 0; i < globalErrors_.size(); ++i) {
            if (globalErrors.test(i)) result += "[Global] " + strError(static_cast<uint8_t>(i)) + "\n";
        }

        auto it = globalErrors.find(pin);
        if (it != globalErrors.end()) {
            for (size_t i = 0; i < it->second.size(); ++i) {
                if (it->second.test(i)) {
                    result += "[Pin " + std::to_string(pin) + "] " + strError(static_cast<uint8_t>(i), pin) + "\n";
                }
            }
        }

        if (result.empty()) return strError(static_cast<uint8_t>(ErrorRegister::NO_ERRORS));

        return result;
    }


    void blinkPin(uint8_t pin, unsigned int interval_ms, int times = -1) {
        stopPinThread(pin);

        auto runFlag = std::make_shared<std::atomic_bool>(true);

        {
            std::scoped_lock lock(pin_mtx);
            auto it = pins.find(pin);
            if (it == pins.end()) {
                setPinError(pin, ErrorRegister::PIN_INVALID);
                return;
            }
            it->second.running = runFlag;
        }

        std::thread t([this, pin, interval_ms, times, runFlag]() {
            int count = 0;
            while (runFlag->load() && (times < 0 || count < times)) {
                setPin(pin, PinValue::HIGH);
                std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
                setPin(pin, PinValue::LOW);
                std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
                count++;
            }
        });

        {
            std::scoped_lock lock(pin_mtx);
            auto it = pins.find(pin);
            if (it == pins.end()) {
                setPinError(pin, ErrorRegister::PIN_INVALID);
                return;
            }
            it->second.thread = std::move(t);
        }
    }


    void softPwm(uint8_t pin, int percent, int frequency) {

        frequency = std::clamp(frequency, 1, 100);
        percent = std::clamp(percent, 0, 100);

        {
            std::scoped_lock lock(pin_mtx);
            auto it = pins.find(pin);
            if (it == pins.end()) {
                setPinError(pin, ErrorRegister::PIN_INVALID);
                return;
            }
            auto& pwm = it->second.pwm;
            const auto period_us = 1000000 / frequency;
            pwm.high_us = period_us * percent / 100;
            pwm.low_us = period_us - pwm.high_us;
            if (pwm.initialized) return;
            pwm.initialized = true;
        }

        stopPinThread(pin);

        auto runFlag = std::make_shared<std::atomic_bool>(true);

        {
            std::scoped_lock lock(pin_mtx);
            auto it = pins.find(pin);
            if (it == pins.end()) {
                setPinError(pin, ErrorRegister::PIN_INVALID);
                return;
            }
            it->second.running = runFlag;
        }

        std::thread t([this, pin, runFlag]() {
            while (runFlag->load()) {
                pwmConfig config;

                {
                    std::scoped_lock lock(pin_mtx);
                    auto it = pins.find(pin);
                    if (it == pins.end()) break;
                    config = it->second.pwm;
                }

                if (config.high_us > 0) {
                    setPin(pin, PinValue::HIGH);
                    std::this_thread::sleep_for(std::chrono::microseconds{config.high_us});
                }

                if (config.low_us > 0) {
                    setPin(pin, PinValue::LOW);
                    std::this_thread::sleep_for(std::chrono::microseconds{config.low_us});
                }
            }

            setPin(pin, PinValue::LOW);
        });

        {
            std::scoped_lock lock(pin_mtx);
            auto it = pins.find(pin);
            if (it == pins.end()) {
                setPinError(pin, ErrorRegister::PIN_INVALID);
                return;
            }
            it->second.thread = std::move(t);
        }
    }


    void detachPin(uint8_t pin, PinValue value1, PinValue value2, unsigned int interval_ms) {
        stopPinThread(pin);

        auto runFlag = std::make_shared<std::atomic_bool>(true);

        {
            std::scoped_lock lock(pin_mtx);
            auto it = pins.find(pin);
            if (it == pins.end()) {
                setPinError(pin, ErrorRegister::PIN_INVALID);
                return;
            }
            it->second.running = runFlag;
        }

        std::thread t([this, pin, value1, value2, interval_ms, runFlag]() {
            while (runFlag->load()) {
                setPin(pin, value1);
                std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
                setPin(pin, value2);
                std::this_thread::sleep_for(std::chrono::milliseconds(interval_ms));
            }
        });

        {
            std::scoped_lock lock(pin_mtx);
            auto it = pins.find(pin);
            if (it == pins.end()) {
                setPinError(pin, ErrorRegister::PIN_INVALID);
                return;
            }
            it->second.thread = std::move(t);
        }
    }



private:



    struct ChipData {
        int fd = -1;
        std::string path;
        std::string name;
        std::string label;
        uint32_t lines = 0;

        void reset() {
            *this = ChipData{};
        }
    };


    struct PinState {
        std::thread thread;
        std::shared_ptr<std::atomic_bool> running;
    };


    struct DebounceState {
        uint64_t lastEvent = 0;
        bool initialized = false;
        bool stableValue = false;
        bool currentValue = false;
    };


    struct Pin {
       gpiod_line_request* request = nullptr;
       int line_fd = -1;
       const char* consumer = "gpiodWrap";
       PinDirection direction = PinDirection::INPUT;
    };


    struct InputPin {
       Pin line;
       DebounceState debounce;
    };


    struct EventPin {
        Pin line;
        PinState state;
        DebounceState debounce;
    };


    struct InterruptPin {
        Pin line;
        PinState state;
        DebounceState debounce;

        struct debounce {
            InterruptDebounceMode mode;
            uint32_t ms;
            static debounce None() { return {InterruptDebounceMode::NONE, 0 }; }
            static debounce Kernel(uint32_t ms) { return {InterruptDebounceMode::KERNEL, ms}; }
            static debounce Api(uint32_t ms) { return {InterruptDebounceMode::API, ms}; }
        } config;
    };


    struct InterruptEvent {
        uint8_t pin;
        PinEdge edge;
        uint64_t timestamp_ns;
        std::function<void(int, PinEdge, uint64_t)> callback;
    };


    struct PwmConfig {
        Pin line;
        uint32_t low_us = 0;
        uint32_t high_us = 0;
        bool initialized = false;
    };


    ChipData chip_data;
    gpiod_chip* chip = nullptr;
    std::atomic_bool chip_closing{false};

    mutable std::mutex pin_mtx;
    using PinVariant = std::variant<std::monostate, Pin, InputPin, EventPin, InterruptPin>;
    std::map<uint8_t pin, PinVariant> pins;

    std::mutex interrupt_queue_mtx;
    std::condition_variable interrupt_cv;
    std::queue<InterruptEvent> interrupt_queue;

    std::atomic_bool interrupt_worker_running{false};
    std::thread interrupt_worker_thread;

    mutable std::mutex error_mtx;
    std::bitset<16> globalErrors;
    std::map<uint8_t pin, std::bitset<16> pinErrors;

    WPLOGBOOK& m_logger;


    std::string findChip() {
        const char* targets[] = {
            "pinctrl-rp1",
            "rp1-gpio",
            "pinctrl-bcm2712",
            "pinctrl-bcm2835"
        };

        for (const auto& entry : std::filesystem::directory_iterator("/dev")) {
            auto name = entry.path().filename().string();

            if (name.rfind("gpiochip", 0) != 0) continue;

            struct gpiod_chip* chip = gpiod_chip_open(entry.path().c_str());
            if (!chip) continue;

            struct gpiod_chip_info* info = gpiod_chip_get_info(chip);
            if (info) {
                const char* label = gpiod_chip_info_get_label(info);
                bool matched = false;

                if (label) {
                    for (const char* t : targets) {
                        if (strstr(label, t)) {
                            matched = true;
                            break;
                        }
                    }
                }
                gpiod_chip_info_free(info);

                if (matched) {
                    gpiod_chip_close(chip);
                    return "/dev/" + name;
                }
            }
            gpiod_chip_close(chip);
        }

        setGlobalError(ErrorRegister::CHIP_NOT_FOUND);
        return "";
    }


    bool readChipInfo() {
        if (!chip) {
            setGlobalError(ErrorRegister::CHIP_NOT_OPEN);
            return false;
        }

        struct gpiod_chip_info* info = gpiod_chip_get_info(chip);
        if (!info) return false;

        chip_data.fd    = gpiod_chip_get_fd(chip);
        chip_data.label = gpiod_chip_info_get_label(info);
        chip_data.name  = gpiod_chip_info_get_name(info);
        chip_data.lines = static_cast<uint32_t>(gpiod_chip_info_get_num_lines(info));
        chip_data.path  = "/dev/" + chip_data.name;

        return true;
    }




    void registerPin(uint8_t pin, PinDirection dir, PinEdge edge, InterruptDebounce debounce = InterruptDebounceMode::NONE()) {
        std::scoped_lock lock(pin_mtx);

        if (pins.count(pin)) {
            setPinError(pin, ErrorRegister::PIN_ALREADY_LOCKED);
            return;
        }

        if (!chip) {
            setGlobalError(ErrorRegister::CHIP_NOT_OPEN);
            return;
        }

        gpiod_line_settings* settings = gpiod_line_settings_new();
        gpiod_line_config* lcfg = gpiod_line_config_new();
        unsigned int offset = pin;

        switch (dir) {
            case PinDirection::OUTPUT:
                gpiod_line_settings_set_direction(settings, GPIOD_LINE_DIRECTION_OUTPUT);
                break;

            case PinDirection::INPUT:
                gpiod_line_settings_set_direction(settings, GPIOD_LINE_DIRECTION_INPUT);
                gpiod_line_settings_set_bias(settings, GPIOD_LINE_BIAS_DISABLED);
                gpiod_line_settings_set_edge_detection(settings, GPIOD_LINE_EDGE_NONE);
                break;

            case PinDirection::PULLUP:
                gpiod_line_settings_set_direction(settings, GPIOD_LINE_DIRECTION_INPUT);
                gpiod_line_settings_set_bias(settings, GPIOD_LINE_BIAS_PULL_UP);
                gpiod_line_settings_set_edge_detection(settings, GPIOD_LINE_EDGE_NONE);
                break;

            case PinDirection::PULLDOWN:
                gpiod_line_settings_set_direction(settings, GPIOD_LINE_DIRECTION_INPUT);
                gpiod_line_settings_set_bias(settings, GPIOD_LINE_BIAS_PULL_DOWN);
                gpiod_line_settings_set_edge_detection(settings, GPIOD_LINE_EDGE_NONE);
                break;
        }

        if (dir != PinDirection::OUTPUT && edge != PinEdge::NONE) {
            gpiod_line_settings_set_edge_detection(settings, GPIOD_LINE_EDGE_BOTH);

            if (debounce.mode == InterruptDebounceMode::KERNEL)
                gpiod_line_settings_set_debounce_period_us(settings, debounce.ms * 1000);
            else if (debounce.mode == InterruptDebounceMode::API)
                debounce.us = debounce.ms * 1000;
            else
                debounce.us = 0;
        }

        gpiod_line_config_add_line_settings(lcfg, &offset, 1, settings);

        gpiod_request_config* rcfg = gpiod_request_config_new();
        gpiod_request_config_set_consumer(rcfg, consumer);

        gpiod_line_request* req = gpiod_chip_request_lines(chip, rcfg, lcfg);

        gpiod_line_config_free(lcfg);
        gpiod_line_settings_free(settings);
        gpiod_request_config_free(rcfg);

        if (!req) {
            setPinError(pin, ErrorRegister::REQUEST_FAILED);
            return;
        }


        if (dir == PinDirection::OUTPUT) {
            Pin basicPin;
            basicPin.request = req;
            basicPin.direction = dir;
            basicPin.edge = edge;
            pins[pin] = basicPin;
        } 
        else if (edge == PinEdge::NONE) {
            InputPin inPin;
            inPin.line.request = req;
            inPin.line.direction = dir;
            inPin.line.edge = edge;
            pins[pin] = inPin;
        } 
        else {
            // Event- / Interrupt-Pin mit Event-Debounce & Worker-Thread
            EventPin evPin;
            evPin.line.request = req;
            evPin.line.direction = dir;
            evPin.line.edge = edge;
            // evPin.debounce = debounce; // Falls du das in der Struktur speicherst
            
            pins[pin] = std::move(evPin);

            // Falls du hier direkt den Worker-Thread für den Pin startest:
            // startPinThread(pin); 
        }
    }


    bool invailedPinLocked(uint8_t pin) {

        if (auto it = pins.find(pin); it == pins.end())
            return true;

        return false;
    }


    Pin* getPinLineLocked(uint8_t pin) {
 
        if (invailedPinLocked(pin)) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
            return std::nullptr;
        }

        Pin* linePtr = std::nullptr;
        std::visit([&linePtr](auto& arg) {
            using T = std::decay_t<decltype(arg)>;
            if constexpr (std::is_same_v<T, Pin>) {
                linePtr = &arg;
            } else if constexpr (std::is_same_v<T, InputPin> || 
                                 std::is_same_v<T, EventPin> || 
                                 std::is_same_v<T, InterruptPin>) {
                linePtr = &arg.line;
            }
        }, it->second);

        if (!linePtr) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
        }
        return linePtr;
    }



    std::optional<bool> readPinLocked(uint8_t pin) {

        if (invailedPinLocked(pin)) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
            return std::nullopt;
        }

        const int value = gpiod_line_request_get_value(line->request, pin);
        if (value < 0) {
            setPinError(pin, ErrorRegister::PIN_READ_FAILED);
            return std::nullopt;
        }

        return value != 0;
    }



    bool safeStatePin(gpiod_line_request* request, uint8_t pin) {

        if (invailedPinLocked(pin)) {
            setPinError(pin, ErrorRegister::PIN_INVALID);
            return false;
        }

        gpiod_line_settings* settings = gpiod_line_settings_new();
        if (!settings) return false;

        gpiod_line_settings_set_direction(settings, GPIOD_LINE_DIRECTION_INPUT);

        gpiod_line_config* config = gpiod_line_config_new();
        if (!config) {
            gpiod_line_settings_free(settings);
            return false;
        }

        int ret = gpiod_line_config_add_line_settings(config, &pin, 1, settings);
        if (ret == 0) ret = gpiod_line_request_reconfigure_lines(request, config);

        gpiod_line_config_free(config);
        gpiod_line_settings_free(settings);

        return true;
    }


    uint64_t now_ms() {
        using namespace std::chrono;
        static const auto start = steady_clock::now();
        return duration_cast<milliseconds>(steady_clock::now() - start).count();
    }


    bool updateDebounceStateLocked(DebounceState& state, bool rawValue, unsigned long debounce_ms) {
        const auto now = now_ms();

        if (!state.initialized) {
            state.initialized = true;
            state.stableValue = rawValue;
            state.currentValue = rawValue;
            state.lastEvent = now;
            return state.stableValue;
        }

        if (rawValue != state.currentValue) {
            state.currentValue = rawValue;
            state.lastEvent = now;
        }

        if (state.currentValue == state.stableValue) return state.stableValue;
        if (debounce_ms == 0 || (now - state.lastEvent >= debounce_ms)) state.stableValue = state.currentValue;

        return state.stableValue;
    }


    bool getDebouncedPinLocked(uint8_t pin, bool rawValue, unsigned long debounce_ms) {
        auto& state = pins.at(pin).pinDebounceState;
        return updateDebounceStateLocked(state, rawValue, debounce_ms);
    }


    void stopPinThread(uint8_t pin) {
        std::thread threadToJoin;

        {
            std::scoped_lock lock(pin_mtx);
            auto it = pins.find(pin);
            if (it == pins.end())  return;
            if (it->second.running) it->second.running->store(false);
            if (it->second.thread.joinable()) threadToJoin = std::move(it->second.thread);
            if (it->second.pwm.initialized) it->second.pwm.initialized = false;
        }

        if (threadToJoin.joinable()) threadToJoin.join();
    }


    void stopAllThreads() {
        std::vector<std::thread> threadsToJoin;

        {
            std::scoped_lock lock(pin_mtx);
            for (auto& [pin, variant] : pins) {
                std::visit([&threadsToJoin](auto& arg) {
                    using T = std::decay_t<decltype(arg)>;
                    if constexpr (std::is_same_v<T, EventPin> || std::is_same_v<T, InterruptPin>) {
                        if (arg.state.running) 
                            arg.state.running->store(false);
                        if (arg.thread.joinable()) 
                            threadsToJoin.push_back(std::move(arg.thread));
                    }
                }, variant);
            }
        }

        for (auto& t : threadsToJoin) {
            if (t.joinable()) t.join();
        }
    }


    void startInterruptWorker() {
        if (interrupt_worker_running.exchange(true)) return;

        interrupt_worker_thread = std::thread([this]() {
            while (true) {
                InterruptEvent ev;

                {
                    std::unique_lock<std::mutex> lock(interrupt_queue_mtx);
                    interrupt_cv.wait(lock, [this] { 
                        return !interrupt_queue.empty() || !interrupt_worker_running.load(); 
                    });
                    if (!interrupt_worker_running.load() && interrupt_queue.empty()) break;
                    if (interrupt_queue.empty()) continue;
                    ev = std::move(interrupt_queue.front());
                    interrupt_queue.pop();
                }

                if (ev.callback) ev.callback(static_cast<int>(ev.pin), ev.edge, ev.timestamp_ns);
            }
        });
    }


    void stopInterruptWorker() {

        {
            std::scoped_lock lock(interrupt_queue_mtx);
            interrupt_worker_running.store(false);
        }

        interrupt_cv.notify_all();
        if (interrupt_worker_thread.joinable()) interrupt_worker_thread.join();
    }


    void setGlobalError(ErrorRegister err) {
        std::scoped_lock lock(error_mtx);
        globalErrors.set(static_cast<size_t>(err));
    }


    void setPinError(uint8_t pin, ErrorRegister err) {
        std::scoped_lock lock(error_mtx);
        pinErrors[pin].set(static_cast<size_t>(err));
    }


    std::string strError(uint8_t num, int pin = -1) const {
        std::string output_str = "";
        std::string pin_num = "";

        if (pin >= 0) pin_num = std::to_string(pin) + " ";

        switch (static_cast<ErrorRegister>(num)) {
            case ErrorRegister::NO_ERRORS:              output_str = "No errors"; break;
            case ErrorRegister::PERMISSION_DENIED:      output_str = "Access to resources denied"; break;
            case ErrorRegister::SYSTEM_OUT_OF_MEMORY:   output_str = "No memory reserved for event buffer or threads"; break;
            case ErrorRegister::KERNEL_BUFFER_OVERFLOW: output_str = "Event buffer overflow"; break;
            case ErrorRegister::HARDWARE_LOST:          output_str = "Hardware has occurred"; break;
            case ErrorRegister::INVALID_ARGUMENT:       output_str = "Incorrect arguments"; break;
            case ErrorRegister::CHIP_NOT_FOUND:         output_str = "Chip not found"; break;
            case ErrorRegister::CHIP_NOT_OPEN:          output_str = "Chip not open"; break;
            case ErrorRegister::NO_CHIP_OPEN:           output_str = "No chip open"; break;
            case ErrorRegister::PIN_ALREADY_LOCKED:     output_str = "Pin " + pin_num + "is already configured"; break;
            case ErrorRegister::PIN_INVALID:            output_str = "Pin " + pin_num + "is not configured"; break;
            case ErrorRegister::PIN_READ_FAILED:        output_str = "Read pin " + pin_num + "failed"; break;
            case ErrorRegister::PIN_WRITE_FAILED:       output_str = "Write pin " + pin_num + "failed"; break;
            case ErrorRegister::REQUEST_FAILED:         output_str = "Line request for pin " + pin_num + "failed"; break;
            default: output_str = "Unknown error"; break;

        }

        return output_str;
    }


#ifndef GPIODWRAP_NO_SIGNALS

    static_assert(std::atomic<bool>::is_always_lock_free, "Error: std::atomic<bool> is not lock-free on this platform!");

    std::thread watchdog;
    struct sigaction oldSigInt_{};
    struct sigaction oldSigTerm_{};

    static inline std::atomic<uint32_t> shutdown_requested_ {0};
    static inline std::atomic<uint32_t> caught_signal_{0};


    static void signalHandler(int signum) {
        caught_signal_.store(static_cast<std::uint32_t>(signum), std::memory_order_relaxed);   
        shutdown_requested_.store(1, std::memory_order_relaxed);
    }


    void setupSignalHandling() {
    
        struct sigaction sa {};
        sa.sa_handler = &gpiodWrap::signalHandler;
        sigemptyset(&sa.sa_mask);
        sa.sa_flags = 0;

        ::sigaction(SIGINT, &sa, &oldSigInt_);
        ::sigaction(SIGTERM, &sa, &oldSigTerm_);

        watchdog = std::thread([this]() {
            while (!shutdown_requested_.load(std::memory_order_relaxed)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }

            closeChip();

            uint32_t sig = caught_signal_.load(std::memory_order_relaxed);
            if (sig != 0) {

                ::sigaction(SIGINT, &oldSigInt_, nullptr);
                ::sigaction(SIGTERM, &oldSigTerm_, nullptr);

                struct sigaction sa_dfl{};
                sa_dfl.sa_handler = SIG_DFL;
                ::sigemptyset(&sa_dfl.sa_mask);
                ::sigaction(sig, &sa_dfl, nullptr);
                ::raise(sig);
            }
        });

        watchdog.detach();
    }
#endif

};


namespace gpiodwrap {

    constexpr auto INPUT    = gpiodWrap::PinDirection::INPUT;
    constexpr auto OUTPUT   = gpiodWrap::PinDirection::OUTPUT;
    constexpr auto PULLUP   = gpiodWrap::PinDirection::PULLUP;
    constexpr auto PULLDOWN = gpiodWrap::PinDirection::PULLDOWN;

    constexpr auto HIGH     = gpiodWrap::PinValue::HIGH;
    constexpr auto LOW      = gpiodWrap::PinValue::LOW;

    constexpr auto RISING   = gpiodWrap::PinEdge::RISING;
    constexpr auto FALLING  = gpiodWrap::PinEdge::FALLING;
    constexpr auto BOTH     = gpiodWrap::PinEdge::BOTH;

    constexpr auto NO_EVENT   = gpiodWrap::PinEvent::NO_EVENT;
    constexpr auto IS_RISING  = gpiodWrap::PinEvent::IS_RISING;
    constexpr auto IS_FALLING = gpiodWrap::PinEvent::IS_FALLING;

    constexpr auto NO_ERRORS              = gpiodWrap::ErrorRegister::NO_ERRORS;
    constexpr auto CHIP_NOT_FOUND         = gpiodWrap::ErrorRegister::CHIP_NOT_FOUND;
    constexpr auto CHIP_NOT_OPEN          = gpiodWrap::ErrorRegister::CHIP_NOT_OPEN;
    constexpr auto PIN_ALREADY_LOCKED     = gpiodWrap::ErrorRegister::PIN_ALREADY_LOCKED;
    constexpr auto PIN_INVALID            = gpiodWrap::ErrorRegister::PIN_INVALID;
    constexpr auto PIN_READ_FAILED        = gpiodWrap::ErrorRegister::PIN_READ_FAILED;
    constexpr auto PIN_WRITE_FAILED       = gpiodWrap::ErrorRegister::PIN_WRITE_FAILED;
    constexpr auto REQUEST_FAILED         = gpiodWrap::ErrorRegister::REQUEST_FAILED;
    constexpr auto PERMISSION_DENIED      = gpiodWrap::ErrorRegister::PERMISSION_DENIED;
    constexpr auto SYSTEM_OUT_OF_MEMORY   = gpiodWrap::ErrorRegister::SYSTEM_OUT_OF_MEMORY;
    constexpr auto KERNEL_BUFFER_OVERFLOW = gpiodWrap::ErrorRegister::KERNEL_BUFFER_OVERFLOW;
    constexpr auto HARDWARE_LOST          = gpiodWrap::ErrorRegister::HARDWARE_LOST;
    constexpr auto INVALID_ARGUMENT       = gpiodWrap::ErrorRegister::INVALID_ARGUMENT;

} //namespace gpiodwrap