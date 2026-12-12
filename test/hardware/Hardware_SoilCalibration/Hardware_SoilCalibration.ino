void setup() {
    Serial.begin(115200);
    analogReadResolution(10);
    pinMode(34, INPUT);
}

void loop() {
    Serial.println(analogRead(34));
    delay(1000);
}
