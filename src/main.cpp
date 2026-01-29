#include <Arduino.h>
#include <Wire.h>
#include "RTClib.h"

#if ARDUINO_USB_CDC_ON_BOOT
#include "HWCDC.h"
HWCDC Serial;
#endif

RTC_DS3231 rtc;

// ESP32-C3 Mini I2C pins (no dedicated I2C - use any GPIO)
// Default: SDA=8, SCL=9. If boot issues, try SDA=6, SCL=7 or SDA=12, SCL=13
#define I2C_SDA 8
#define I2C_SCL 9

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("\n--- Boot ---");

  Wire.begin(I2C_SDA, I2C_SCL);

  if (!rtc.begin()) {
    Serial.println("RTC not found!");
    while (1)
      delay(10);
  }

  if (rtc.lostPower()) {
    Serial.println("RTC lost power, setting time...");
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    // OR set manually:
    // rtc.adjust(DateTime(2026, 1, 29, 12, 0, 0));
  }
}

void loop() {
  DateTime now = rtc.now();

  Serial.print("Date: ");
  Serial.print(now.year());
  Serial.print("-");
  Serial.print(now.month());
  Serial.print("-");
  Serial.print(now.day());

  Serial.print("  Time: ");
  Serial.print(now.hour());
  Serial.print(":");
  Serial.print(now.minute());
  Serial.print(":");
  Serial.println(now.second());

  delay(1000);
}
