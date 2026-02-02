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
  Wire.begin(I2C_SDA, I2C_SCL);

  if (!rtc.begin()) {
    while (1)
      delay(10);
  }

  if (rtc.lostPower()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }
}

// Reply with single line for Linux: "YYYY-MM-DD HH:MM:SS" (ready for date -s / timedatectl)
void sendTimeQueryResponse(const DateTime& dt) {
  Serial.print(dt.year());
  Serial.print('-');
  if (dt.month() < 10) Serial.print('0');
  Serial.print(dt.month());
  Serial.print('-');
  if (dt.day() < 10) Serial.print('0');
  Serial.print(dt.day());
  Serial.print(' ');
  if (dt.hour() < 10) Serial.print('0');
  Serial.print(dt.hour());
  Serial.print(':');
  if (dt.minute() < 10) Serial.print('0');
  Serial.print(dt.minute());
  Serial.print(':');
  if (dt.second() < 10) Serial.print('0');
  Serial.println(dt.second());
}

void loop() {
  if (!Serial.available()) {
    delay(10);
    return;
  }
  (void)Serial.read();
  sendTimeQueryResponse(rtc.now());
}
