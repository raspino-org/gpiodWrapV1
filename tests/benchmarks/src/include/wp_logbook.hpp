/**
* WebPi for your Raspberry project
*
* @file  wp_logbook.hpp
* @brief Advanced thread-safe logging system with file rotation and benchmarking
* @category extension
* @type module
* 
* WebPi for beginners and those who prefer it!
* 
* @author Kay Donau
* @license GNU GENERAL PUBLIC LICENSE Version 3, 29 June 2007
* @copyright Copyright (C) 2026 Raspino-Projekt dev@raspino.org
*
* This file is part of the Raspino-Project.
* GitHub: https://github.com/raspino-org
*/


#pragma once

#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
#include <iomanip>
#include <map>
#include <mutex>

enum class LogLevel { DEBUG, INFO, ACTION, WARNING, ERROR, BENCH };

class WPLOGBOOK {
private:
    std::string _filePath;
    size_t _maxSizeBytes;
    bool _echoMode;
    bool _frozen = false;
    std::mutex _logMutex;
    std::map<std::string, std::chrono::high_resolution_clock::time_point> _timers;

    void rotateLog() {
        std::string backupPath = _filePath + ".old";
        std::remove(backupPath.c_str());
        std::rename(_filePath.c_str(), backupPath.c_str());
    }

    bool checkSize() {
        std::ifstream in(_filePath, std::ios::binary | std::ios::ate);
        if (!in.is_open()) return false;
        return (in.tellg() >= (std::streamsize)_maxSizeBytes);
    }

public:

    WPLOGBOOK(const std::string& path, size_t maxSize = 1048576, bool echo = false) 
        : _filePath(path), _maxSizeBytes(maxSize), _echoMode(echo) {}

    void setEcho(bool active) { _echoMode = active; }
    void freeze() { _frozen = true; }
    void unfreeze() { _frozen = false; }

    void clear() {
        std::lock_guard<std::mutex> lock(_logMutex);
        std::ofstream file(_filePath, std::ios::trunc);
    }

    void write(LogLevel level, const std::string& app, const std::string& msg) {
        if (_frozen) return;

        std::lock_guard<std::mutex> lock(_logMutex);
        if (checkSize()) rotateLog();

        std::ofstream file(_filePath, std::ios::app);
        if (file.is_open()) {
            auto now = std::chrono::system_clock::now();
            auto time_t = std::chrono::system_clock::to_time_t(now);
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

            std::string lvlStr;
            switch(level) {
                case LogLevel::DEBUG:   lvlStr = "DEBUG"; break;
                case LogLevel::BENCH:   lvlStr = "BENCH"; break;
                case LogLevel::ERROR:   lvlStr = "ERROR"; break;
                case LogLevel::WARNING: lvlStr = "WARNING"; break;
                case LogLevel::ACTION:  lvlStr = "ACTION";break;
                default:                lvlStr = "INFO "; break;
            }

            std::stringstream ss;
            ss << std::put_time(std::localtime(&time_t), "%H:%M:%S") 
               << "." << std::setfill('0') << std::setw(3) << ms.count()
               << " [" << lvlStr << "] (" << app << ") " << msg;

            file << ss.str() << std::endl;
            if (_echoMode) std::cout << ss.str() << std::endl;
        }
    }

    void startTimer(std::string name) {
        _timers[name] = std::chrono::high_resolution_clock::now();
    }

    void stopTimer(std::string name, std::string app) {
        auto end = std::chrono::high_resolution_clock::now();
        if (_timers.find(name) != _timers.end()) {
            auto diff = std::chrono::duration_cast<std::chrono::microseconds>(end - _timers[name]).count();
            write(LogLevel::BENCH, app, "Timer [" + name + "]: " + std::to_string(diff) + " us");
            _timers.erase(name);
        }
    }
};