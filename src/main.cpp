/*
 * Author: Ahmed Ellamie <ahmed.ellamiee@gmail.com>
 */

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include "RTClib.h"
#include "webpage_template.h"

RTC_DS3231 rtc;
WebServer server(80);

// ESP32-WROVER default I2C pins (change if your wiring differs)
#define I2C_SDA 21
#define I2C_SCL 22

// WiFi AP for manual date/time set (when RTC battery is dead)
#define AP_SSID     "RTC-Setup"
#define AP_PASSWORD "P@ssw0rd"

// Last received data (shown on webpage)
#define RECV_BUF_SIZE 256
String lastSerialReceived;
String lastWebSetReceived;
unsigned long lastTimeSendMs = 0;

// Reply with single line for Linux: "YYYY-MM-DD HH:MM:SS"
void sendTimeQueryResponse(const DateTime& dt);
void handleRoot();
void handleSetTime();
void replaceToken(String& source, const char* token, const String& value);

void setup() {
  Serial.begin(115200);
  Wire.begin(I2C_SDA, I2C_SCL);

  if (!rtc.begin()) {
    while (1)
      delay(10);
  }

  if (rtc.lostPower()) {
    // Fallback to compile time; user can set via web UI
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  // Start WiFi AP for web config
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  IPAddress ip = WiFi.softAPIP();
  Serial.print("AP IP: ");
  Serial.println(ip);

  server.on("/", handleRoot);
  server.on("/set", HTTP_POST, handleSetTime);
  server.begin();
  Serial.print("Web server started. Connect to " AP_SSID " and open http://");
  Serial.println(ip);
}

void handleRoot() {
  DateTime now = rtc.now();
  char dtInputBuf[32];
  snprintf(dtInputBuf, sizeof(dtInputBuf), "%04d-%02d-%02dT%02d:%02d",
           now.year(), now.month(), now.day(),
           now.hour(), now.minute());
  char currentTimeBuf[24];
  snprintf(currentTimeBuf, sizeof(currentTimeBuf), "%04d-%02d-%02d %02d:%02d:%02d",
           now.year(), now.month(), now.day(),
           now.hour(), now.minute(), now.second());

  String serialEsc = "(none yet)";
  if (lastSerialReceived.length()) {
    serialEsc = "";
    serialEsc.reserve(lastSerialReceived.length() + 16);
    for (unsigned i = 0; i < lastSerialReceived.length(); i++) {
      char c = lastSerialReceived[i];
      if (c >= 32 && c < 127) serialEsc += c;
      else if (c == '\r') serialEsc += "\\r";
      else if (c == '\n') serialEsc += "\\n";
      else { serialEsc += "\\x"; uint8_t u = (uint8_t)c; if (u < 16) serialEsc += "0"; serialEsc += String(u, HEX); }
    }
  }

  String html = WEBPAGE_TEMPLATE;
  replaceToken(html, "{{CURRENT_TIME}}", String(currentTimeBuf));
  replaceToken(html, "{{INPUT_DATETIME}}", String(dtInputBuf));
  replaceToken(html, "{{STATUS_MSG}}", server.hasArg("ok") ? "Time updated." : "");
  replaceToken(html, "{{LAST_SERIAL}}", serialEsc);
  replaceToken(html, "{{LAST_WEB_SET}}", lastWebSetReceived.length() ? lastWebSetReceived : "(none yet)");
  server.send(200, "text/html", html);
}

void replaceToken(String& source, const char* token, const String& value) {
  int pos = source.indexOf(token);
  while (pos >= 0) {
    source.replace(token, value);
    pos = source.indexOf(token);
  }
}

void handleSetTime() {
  if (!server.hasArg("dt")) {
    server.send(400, "text/plain", "Missing dt");
    return;
  }
  String dtStr = server.arg("dt");
  if (!dtStr.length()) {
    server.sendHeader("Location", "/?ok=0");
    server.send(302, "text/plain", "");
    return;
  }
  // Format: YYYY-MM-DDTHH:MM or YYYY-MM-DDTHH:MM:SS
  int y = 0, m = 0, d = 0, h = 0, min = 0, s = 0;
  int parsed = sscanf(dtStr.c_str(), "%d-%d-%dT%d:%d:%d", &y, &m, &d, &h, &min, &s);
  if (parsed < 5) {
    parsed = sscanf(dtStr.c_str(), "%d-%d-%dT%d:%d", &y, &m, &d, &h, &min);
    s = 0;
  }
  lastWebSetReceived = dtStr;
  if (parsed >= 5 &&
      y >= 2000 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 && d <= 31 &&
      h >= 0 && h <= 23 && min >= 0 && min <= 59 && s >= 0 && s <= 59) {
    rtc.adjust(DateTime(y, m, d, h, min, s));
    Serial.println("RTC set via web: " + dtStr);
  }
  server.sendHeader("Location", "/?ok=1");
  server.send(302, "text/plain", "");
}

void loop() {
  server.handleClient();

  // Consume any serial input (for display on web UI) but don't wait for it to send time
  if (Serial.available()) {
    while (Serial.available()) {
      char c = (char)Serial.read();
      lastSerialReceived += c;
      if (lastSerialReceived.length() > RECV_BUF_SIZE)
        lastSerialReceived = lastSerialReceived.substring(lastSerialReceived.length() - RECV_BUF_SIZE);
    }
  }

  // Send once per second without blocking web server handling.
  unsigned long nowMs = millis();
  if (nowMs - lastTimeSendMs >= 1000) {
    lastTimeSendMs = nowMs;
    sendTimeQueryResponse(rtc.now());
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
