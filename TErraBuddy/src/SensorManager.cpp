/**
 * @file SensorManager.cpp
 * @brief Implementation of concurrent periodic sensor acquisition.
 *
 * Uses FreeRTOS tasks and mutexes to acquire, validate and publish
 * environmental measurements safely.
 */

 #include "include/SensorManager.h"
 #include <math.h>
 
 bool SensorManager::begin() {
 
     // Create synchronisation resources
     i2cMutex = xSemaphoreCreateMutex();
     snapshotMutex = xSemaphoreCreateMutex();
 
     if (!i2cMutex || !snapshotMutex)
         return false;
 
     // Initialise readings as unavailable
     snapshot.temperature = {
         SensorType::TEMPERATURE, NAN, 0, false
     };
 
     snapshot.airHumidity = {
         SensorType::AIR_HUMIDITY, NAN, 0, false
     };
 
     snapshot.soilMoisture = {
         SensorType::SOIL_MOISTURE, NAN, 0, false
     };
 
     snapshot.light = {
         SensorType::LIGHT, NAN, 0, false
     };
 
     // Configure the shared I2C bus at 100 kHz
     Wire.begin(Config::SDA_PIN, Config::SCL_PIN);
     Wire.setClock(100000);
 
     // Configure analog soil moisture acquisition
     pinMode(Config::SOIL_PIN, INPUT);
     analogReadResolution(Config::ADC_RESOLUTION);
 
     // Initialise I2C sensors and store their availability
     shtOK = sht.begin(Config::SHT_ADDRESS);
 
     lightOK = lightMeter.begin(
         BH1750::CONTINUOUS_HIGH_RES_MODE,
         Config::LIGHT_ADDRESS,
         &Wire
     );
 
     // Allow the BH1750 to complete its first measurement
     delay(200);
 
     // Launch independent periodic acquisition tasks
     BaseType_t shtResult = xTaskCreate(
         shtTask, "SHTTask",
         Config::TASK_STACK_SIZE,
         this, Config::TASK_PRIORITY, nullptr
     );
 
     BaseType_t lightResult = xTaskCreate(
         lightTask, "LightTask",
         Config::TASK_STACK_SIZE,
         this, Config::TASK_PRIORITY, nullptr
     );
 
     BaseType_t soilResult = xTaskCreate(
         soilTask, "SoilTask",
         Config::TASK_STACK_SIZE,
         this, Config::TASK_PRIORITY, nullptr
     );
 
     // Report whether all acquisition tasks were created
     return shtResult == pdPASS &&
            lightResult == pdPASS &&
            soilResult == pdPASS;
 }
 
 /**
  * @brief Acquires temperature (°C) and relative air humidity (%)
  * within the same measurement cycle.
  */
 void SensorManager::readSHT() {
 
     float temperature = NAN;
     float humidity = NAN;
     bool success = false;
 
     // Acquire exclusive access to the I2C bus
     xSemaphoreTake(i2cMutex, portMAX_DELAY);
 
     if (shtOK)
         success = sht.readBoth(&temperature, &humidity);
 
     xSemaphoreGive(i2cMutex);
 
     // Both measurements share the same timestamp
     uint32_t now = millis();
 
     // Validate sensor response and humidity range
     bool tempValid = success && isfinite(temperature);
 
     bool humValid = success && isfinite(humidity)
                     && humidity >= 0
                     && humidity <= 100;
 
     // Publish both readings atomically with respect to snapshot access
     xSemaphoreTake(snapshotMutex, portMAX_DELAY);
 
     snapshot.temperature = {
         SensorType::TEMPERATURE,
         temperature, now, tempValid
     };
 
     snapshot.airHumidity = {
         SensorType::AIR_HUMIDITY,
         humidity, now, humValid
     };
 
     xSemaphoreGive(snapshotMutex);
 }
 
 /** @brief Acquires and validates ambient illuminance in lux. */
 void SensorManager::readLight() {
 
     float lux = NAN;
 
     xSemaphoreTake(i2cMutex, portMAX_DELAY);
 
     if (lightOK)
         lux = lightMeter.readLightLevel();
 
     xSemaphoreGive(i2cMutex);
 
     // Reject non-finite and negative measurements
     bool valid = isfinite(lux) && lux >= 0;
 
     xSemaphoreTake(snapshotMutex, portMAX_DELAY);
 
     snapshot.light = {
         SensorType::LIGHT,
         lux, millis(), valid
     };
 
     xSemaphoreGive(snapshotMutex);
 }
 
 /** @brief Acquires and normalises relative soil moisture (0-100%). */
 void SensorManager::readSoil() {
 
     // Average 16 ADC samples to reduce noise
     uint32_t sum = 0;
 
     for (int i = 0; i < 16; ++i)
         sum += analogRead(Config::SOIL_PIN);
 
     float raw = sum / 16.0f;
 
     // Map ADC readings to the calibrated moisture range
     float moisture =
         100.0f * (Config::SOIL_DRY - raw) /
         (Config::SOIL_DRY - Config::SOIL_WET);
 
     // Clamp the result to the supported percentage range
     moisture = constrain(moisture, 0.0f, 100.0f);
 
     xSemaphoreTake(snapshotMutex, portMAX_DELAY);
 
     // Soil sensor fault detection is not implemented yet
     snapshot.soilMoisture = {
         SensorType::SOIL_MOISTURE,
         moisture, millis(), true
     };
 
     xSemaphoreGive(snapshotMutex);
 }
 
 // Periodic acquisition tasks.
 // vTaskDelayUntil() maintains a fixed sampling schedule,
 // reducing drift caused by acquisition execution time.
 
 /** @brief Periodic temperature and air humidity acquisition task. */
 void SensorManager::shtTask(void* parameter) {
 
     auto* manager = static_cast<SensorManager*>(parameter);
 
     TickType_t lastWake = xTaskGetTickCount();
 
     for (;;) {
         manager->readSHT();
 
         vTaskDelayUntil(
             &lastWake,
             pdMS_TO_TICKS(Config::SHT_PERIOD)
         );
     }
 }
 
 /** @brief Periodic illuminance acquisition task. */
 void SensorManager::lightTask(void* parameter) {
 
     auto* manager = static_cast<SensorManager*>(parameter);
 
     TickType_t lastWake = xTaskGetTickCount();
 
     for (;;) {
         manager->readLight();
 
         vTaskDelayUntil(
             &lastWake,
             pdMS_TO_TICKS(Config::LIGHT_PERIOD)
         );
     }
 }
 
 /** @brief Periodic soil moisture acquisition task. */
 void SensorManager::soilTask(void* parameter) {
 
     auto* manager = static_cast<SensorManager*>(parameter);
 
     TickType_t lastWake = xTaskGetTickCount();
 
     for (;;) {
         manager->readSoil();
 
         vTaskDelayUntil(
             &lastWake,
             pdMS_TO_TICKS(Config::SOIL_PERIOD)
         );
     }
 }
 
 SensorSnapshot SensorManager::getSnapshot() {
 
     // Copy the shared snapshot under mutual exclusion
     xSemaphoreTake(snapshotMutex, portMAX_DELAY);
 
     SensorSnapshot copy = snapshot;
 
     xSemaphoreGive(snapshotMutex);
 
     return copy;
 }
 
 SemaphoreHandle_t SensorManager::getI2CMutex() {
     return i2cMutex;
 }