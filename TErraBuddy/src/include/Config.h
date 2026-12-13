// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 TErraBuddy contributors

/**
 * @file Config.h
 * @brief Centralised hardware and acquisition configuration.
 *
 * Defines GPIO assignments, I2C addresses, sampling periods,
 * soil moisture calibration and FreeRTOS task settings.
 */

#pragma once

#include <stdint.h>

namespace Config {

    // GPIO assignments
    constexpr uint8_t SDA_PIN = 21;
    constexpr uint8_t SCL_PIN = 22;
    constexpr uint8_t SOIL_PIN = 34;

    // I2C device addresses
    constexpr uint8_t SHT_ADDRESS = 0x44;
    constexpr uint8_t LIGHT_ADDRESS = 0x23;
    constexpr uint8_t OLED_ADDRESS = 0x3C;

    // OLED refresh runs on its own task; transfers share the sensor I2C bus.
    constexpr uint32_t I2C_CLOCK_HZ = 400000;
    constexpr uint32_t OLED_FRAME_PERIOD_MS = 50;
    constexpr uint32_t OLED_TASK_STACK_SIZE = 4096;
    constexpr uint8_t OLED_TASK_PRIORITY = 1;

    // Active sampling periods (ms)
    constexpr uint32_t SHT_PERIOD = 30000;
    constexpr uint32_t LIGHT_PERIOD = 30000;
    constexpr uint32_t SOIL_PERIOD = 300000;

    // Soil moisture calibration (raw ADC values) (Relative values. MUST be calibrated for the soil used for it to be EXACT)
    constexpr uint16_t SOIL_DRY = 1023;  ///< 0% moisture.
    constexpr uint16_t SOIL_WET = 300;   ///< 100% moisture.
    constexpr uint8_t ADC_RESOLUTION = 10;

    // Default night-detection timezone; an explicit device setting can override it.
    constexpr char LOCAL_TIMEZONE[] = "CET-1CEST,M3.5.0/2,M10.5.0/3";
    constexpr uint8_t NIGHT_START_HOUR = 22;
    constexpr uint8_t NIGHT_END_HOUR = 7;
    constexpr float NIGHT_ENTER_LUX = 10.0f;
    constexpr float NIGHT_EXIT_LUX = 30.0f;
    constexpr uint32_t NIGHT_ENTER_MS = 10UL * 60 * 1000;
    constexpr uint32_t NIGHT_EXIT_MS = 5UL * 60 * 1000;
    constexpr uint32_t NIGHT_MAX_GAP_MS = LIGHT_PERIOD * 3 / 2;

    // FreeRTOS acquisition task settings
    constexpr uint32_t TASK_STACK_SIZE = 4096;
    constexpr uint8_t TASK_PRIORITY = 1;
}
