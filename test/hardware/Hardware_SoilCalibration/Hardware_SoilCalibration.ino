/** @file Hardware_SoilCalibration.ino
 *  @brief Prints raw ADC values for checking soil-probe calibration endpoints.
 *  @details It does not update calibration or NVS settings.
 */

void setup() {
    Serial.begin(115200);
    analogReadResolution(10);
    pinMode(34, INPUT);
}

void loop() {
    Serial.println(analogRead(34));
    delay(1000);
}
