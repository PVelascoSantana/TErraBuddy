/** @file Hardware_I2CScanner.ino
 *  @brief Lists I2C device addresses to diagnose sensor and OLED wiring.
 */

#include <Wire.h>

void setup() {
    Serial.begin(115200);
    Wire.begin(21, 22);
    Wire.setClock(100000);
}

void loop() {
    int devices = 0;
    Serial.println("Escaneando bus I2C...");

    for (uint8_t addr = 1; addr < 127; addr++) {
        Wire.beginTransmission(addr);

        if (Wire.endTransmission() == 0) {
            Serial.printf("Dispositivo: 0x%02X\n", addr);
            devices++;
        }
    }

    Serial.printf("Dispositivos encontrados: %d\n", devices);
    delay(5000);
}
