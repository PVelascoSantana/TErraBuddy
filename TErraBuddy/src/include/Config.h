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
 
     // Planned sampling periods (ms)
     //constexpr uint32_t SHT_PERIOD = 30000;
     //constexpr uint32_t LIGHT_PERIOD = 30000;
     //constexpr uint32_t SOIL_PERIOD = 300000;
 
     // Active sampling periods for testing (ms)
     constexpr uint32_t SHT_PERIOD = 3000;
     constexpr uint32_t LIGHT_PERIOD = 3000;
     constexpr uint32_t SOIL_PERIOD = 10000;
 
     // Soil moisture calibration (raw ADC values)
     constexpr uint16_t SOIL_DRY = 1023;  ///< 0% moisture.
     constexpr uint16_t SOIL_WET = 365;   ///< 100% moisture.
     constexpr uint8_t ADC_RESOLUTION = 10;
 
     // FreeRTOS acquisition task settings
     constexpr uint32_t TASK_STACK_SIZE = 4096;
     constexpr uint8_t TASK_PRIORITY = 1;
 }