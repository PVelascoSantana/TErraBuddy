// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file SensorManager.h
 * @brief Hardware abstraction and concurrent sensor acquisition.
 *
 * Provides thread-safe access to environmental measurements
 * acquired by independent FreeRTOS tasks.
 */

#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_SHT31.h>
#include <BH1750.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>

#include "Types.h"
#include "Config.h"

/** @brief Manages sensor acquisition, calibration and synchronisation. */
class SensorManager {
public:

    /**
     * @brief Initialises hardware, mutexes and acquisition tasks.
     * @return True if both mutexes and all tasks are successfully created.
     */
    bool begin();

    /** @brief Returns a thread-safe copy of the latest sensor readings. */
    SensorSnapshot getSnapshot();

    /** @brief Provides access to the shared I2C bus mutex. */
    SemaphoreHandle_t getI2CMutex();

private:
    // Sensor drivers
    Adafruit_SHT31 sht;
    BH1750 lightMeter;

    // Sensor initialisation status
    bool shtOK = false;
    bool lightOK = false;

    // Latest readings shared between acquisition tasks
    SensorSnapshot snapshot{};

    // Synchronisation resources
    SemaphoreHandle_t i2cMutex = nullptr;
    SemaphoreHandle_t snapshotMutex = nullptr;

    // Periodic FreeRTOS task entry points
    static void shtTask(void* parameter);
    static void lightTask(void* parameter);
    static void soilTask(void* parameter);

    // Sensor acquisition and snapshot updates
    void readSHT();
    void readLight();
    void readSoil();
};
