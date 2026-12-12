/** @file MonitoringPublisher.h
 *  @brief Fixed-size, coherent publication of an already evaluated backend cycle.
 */
#pragma once

#include "StateManager.h"
#include "AlertManager.h"
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

struct MonitoringDevice {
    bool wifiConnected = false, filesystemReady = false, storageReady = false;
    bool loggerReady = false, loggerEnabled = false, loggerBlocked = false;
    bool logWriteKnown = false, logWriteOK = false, oledReady = false;

    char ip[16]{};
    int32_t rssi = 0;

    uint32_t freeHeap = 0, minimumHeap = 0, largestBlock = 0;

    uint32_t flashBytes = 0, appBytes = 0, appCapacity = 0;

    uint32_t filesystemBytes = 0, filesystemUsed = 0;
};

struct MonitoringSnapshot {
    uint32_t bootId = 0, sequence = 0, nowMs = 0, profileHash = 0;
    uint64_t utcMs = 0;

    SensorSnapshot raw{}, evaluated{};
    uint8_t seenMask = 0;
    bool soilReady = false;

    char slug[48]{}, name[48]{}, scientificName[64]{};
    bool provisional = true;

    uint32_t generation = 1, configRevision = 0;
    bool userDefined = false, checkpointAllowed = true;
    uint8_t awaitingSamples = 0;

    char plantName[48]{}, animationPack[8] = "kawaii";

    CombinedAssessment combined{};
    PriorityAssessment priority{};
    StateAssessment state{};
    AlertStatus alerts[7]{};

    bool dailyAvailable = false;
    DailyLightResult daily{};
    TemporalAssessment dailyAssessment{};

    uint32_t currentDay = 0, coveredSeconds = 0;
    double partialLuxHours = 0;

    MonitoringDevice device{};
};

class MonitoringPublisher {
public:
    // Called only by the backend owner, after one complete evaluation cycle.
    void publish(const MonitoringSnapshot& next);

    // Copies only. Neither filesystem work, JSON nor network I/O runs under this lock.
    bool read(MonitoringSnapshot& out) const;

    static constexpr uint32_t MAX_PUBLICATION_AGE_MS = 5000;

private:
    mutable portMUX_TYPE mutex = portMUX_INITIALIZER_UNLOCKED;
    MonitoringSnapshot latest{};
    bool ready = false;
};
