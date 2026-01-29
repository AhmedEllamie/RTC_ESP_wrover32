#include <Arduino.h>
#include <Wire.h>
#include "RTClib.h"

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
  static DateTime lastRtc((uint32_t)0);
  static uint32_t lastRtcMillis = 0;
  static bool first = true;

  if (first || (millis() - lastRtcMillis >= 1000)) {
    lastRtc = rtc.now();
    lastRtcMillis = millis();
    first = false;
  }

  uint32_t elapsedMs = millis() - lastRtcMillis;
  uint32_t extraSec = elapsedMs / 1000;
  uint32_t hundredths = (elapsedMs % 1000) / 10;
  DateTime displayTime(lastRtc.unixtime() + extraSec);

  Serial.print("Date: ");
  Serial.print(displayTime.year());
  Serial.print("-");
  Serial.print(displayTime.month());
  Serial.print("-");
  Serial.print(displayTime.day());

  Serial.print("  Time: ");
  if (displayTime.hour() < 10) Serial.print("0");
  Serial.print(displayTime.hour());
  Serial.print(":");
  if (displayTime.minute() < 10) Serial.print("0");
  Serial.print(displayTime.minute());
  Serial.print(":");
  if (displayTime.second() < 10) Serial.print("0");
  Serial.print(displayTime.second());
  Serial.print(".");
  if (hundredths < 10) Serial.print("0");
  Serial.println(hundredths);

  delay(100);  // 100 ms update = 10 Hz
}
