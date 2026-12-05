/**
* WebPi for your Raspberry project
*
* @file  wp_benchmark.hpp
* @brief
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

#include <fstream>
#include <string>
#include <algorithm>

class WPBENCHMARK {
private:
    long long lastTotalUser, lastTotalUserLow, lastTotalSys, lastTotalIdle;
    double maxLoad = 0.0;

    void readStats(long long &u, long long &ul, long long &s, long long &i) {
        std::ifstream file("/proc/stat");
        std::string name;
        if (file >> name >> u >> ul >> s >> i) {
            // Erfolgreich gelesen
        }
    }

public:
    WPBENCHMARK() {
        reset();
    }

    void reset() {
        readStats(lastTotalUser, lastTotalUserLow, lastTotalSys, lastTotalIdle);
        maxLoad = 0.0;
    }

    double captureLoad() {
        long long u, ul, s, i;
        readStats(u, ul, s, i);

        long long totalDiff = (u - lastTotalUser) + (ul - lastTotalUserLow) + (s - lastTotalSys);
        long long idleDiff = (i - lastTotalIdle);
        long long totalPeriod = totalDiff + idleDiff;

        double currentLoad = (totalPeriod > 0) ? (static_cast<double>(totalDiff) / totalPeriod) * 100.0 : 0.0;
        
        maxLoad = std::max(maxLoad, currentLoad);

        lastTotalUser = u;
        lastTotalUserLow = ul;
        lastTotalSys = s;
        lastTotalIdle = i;

        return currentLoad;
    }

    double getMaxLoad() const { return maxLoad; }
};