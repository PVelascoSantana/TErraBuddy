#include <Wire.h>
#include <U8g2lib.h>
#include <Adafruit_SHT31.h>
#include <BH1750.h>

#define SDA_PIN 21
#define SCL_PIN 22
#define SOIL_PIN 34

// Calibracion provisional del sensor de sustrato
#define SOIL_DRY 1023
#define SOIL_WET 365

U8G2_SH1107_SEEED_128X128_F_HW_I2C oled(
    U8G2_R0, U8X8_PIN_NONE
);

Adafruit_SHT31 sht31;
BH1750 lightMeter;

bool shtOK;
bool lightOK;

void setup() {
    Serial.begin(115200);

    Wire.begin(SDA_PIN, SCL_PIN);
    analogReadResolution(10);

    oled.setI2CAddress(0x3C << 1);
    oled.begin();
    oled.setFont(u8g2_font_6x12_tf);

    shtOK = sht31.begin(0x44);

    lightOK = lightMeter.begin(
        BH1750::CONTINUOUS_HIGH_RES_MODE,
        0x23,
        &Wire
    );

    if (!shtOK)
        Serial.println("Error: SHT3X");

    if (!lightOK)
        Serial.println("Error: BH1750");
}

void loop() {
    // Lectura de sensores
    float temp = shtOK ? sht31.readTemperature() : NAN;
    float hum = shtOK ? sht31.readHumidity() : NAN;
    float lux = lightOK ? lightMeter.readLightLevel() : NAN;

    int soilRaw = analogRead(SOIL_PIN);

    int soil = constrain(
        map(soilRaw, SOIL_DRY, SOIL_WET, 0, 100),
        0, 100
    );

    // Monitor serie
    Serial.println("----- TErrabuddy -----");

    Serial.printf("Temperatura: %.1f C\n", temp);
    Serial.printf("Humedad ambiental: %.1f %%\n", hum);
    Serial.printf("Luminosidad: %.1f lux\n", lux);
    Serial.printf("Humedad sustrato: %d %%\n", soil);
    Serial.printf("ADC sustrato: %d\n\n", soilRaw);

    // Pantalla OLED
    oled.clearBuffer();

    oled.drawStr(31, 12, "TErrabuddy");
    oled.drawHLine(0, 17, 128);

    oled.setCursor(0, 34);
    oled.print("Temp: ");
    oled.print(temp, 1);
    oled.print(" C");

    oled.setCursor(0, 54);
    oled.print("Hum. aire: ");
    oled.print(hum, 1);
    oled.print("%");

    oled.setCursor(0, 74);
    oled.print("Luz: ");
    oled.print(lux, 1);
    oled.print(" lx");

    oled.setCursor(0, 94);
    oled.print("Suelo: ");
    oled.print(soil);
    oled.print("%");

    oled.setCursor(0, 114);
    oled.print("ADC: ");
    oled.print(soilRaw);

    oled.sendBuffer();

    delay(2000);
}
