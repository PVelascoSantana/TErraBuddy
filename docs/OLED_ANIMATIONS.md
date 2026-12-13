# OLED animations

[Software architecture](ARCHITECTURE.md) · [Hardware validation](VALIDATION.md)

The 128 × 128 SH1107 OLED displays nine animated expressions corresponding to the consolidated GPSAM states. Startup and WiFi screens take precedence over animations.

## Implementation

- [`src/faces/`](../TErraBuddy/src/faces/): expression classes and `PlantFaceController`.
- [`DiagnosticDisplay`](../TErraBuddy/src/DiagnosticDisplay.cpp): state mapping, display requests and independent FreeRTOS rendering task.
- [`Config.h`](../TErraBuddy/src/include/Config.h): 50 ms target frame period and 400 kHz shared I2C bus.

The animations use U8g2 and do not perform independent risk assessment. The I2C mutex protects transfers; busy-bus frames are skipped.

## Testing

[`Hardware_Animation_Check`](../test/hardware/Hardware_Animation_Check/) cycles through all nine expressions on physical hardware. The integrated firmware uses GPSAM to select the expression automatically.
