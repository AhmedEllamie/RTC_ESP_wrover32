/*
 * Author: Ahmed Ellamie <ahmed.ellamiee@gmail.com>
 */

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include "RTClib.h"

RTC_DS3231 rtc;
WebServer server(80);

// ESP32-C3 Mini I2C pins (no dedicated I2C - use any GPIO)
#define I2C_SDA 8
#define I2C_SCL 9

// WiFi AP for manual date/time set (when RTC battery is dead)
#define AP_SSID     "RTC-Setup"
#define AP_PASSWORD "P@ssw0rd"

// Last received data (shown on webpage)
#define RECV_BUF_SIZE 256
String lastSerialReceived;
String lastWebSetReceived;

// Reply with single line for Linux: "YYYY-MM-DD HH:MM:SS"
void sendTimeQueryResponse(const DateTime& dt);
void handleRoot();
void handleSetTime();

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
  char buf[32];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d",
           now.year(), now.month(), now.day(),
           now.hour(), now.minute());

  String html = R"rawliteral(
<!DOCTYPE html>
<html><head><meta name="viewport" content="width=device-width,initial-scale=1">
<title>RTC Set Time</title>
<style>
body{font-family:sans-serif;max-width:360px;margin:2em auto;padding:1em;background:#1a1a2e;color:#eee;}
h1{color:#0f3460;font-size:1.3em;}
.box{background:#16213e;padding:1em;border-radius:8px;margin:1em 0;}
.current{color:#e94560;font-size:1.2em;}
input[type=datetime-local]{width:100%;padding:0.5em;margin:0.5em 0;box-sizing:border-box;font-size:1em;}
button{background:#e94560;color:#fff;border:none;padding:0.6em 1.2em;font-size:1em;border-radius:6px;cursor:pointer;}
button:hover{background:#c73e54;}
.msg{color:#4ecca3;margin-top:0.5em;}
</style></head><body>
<h1>RTC Date/Time</h1>
<div class="box"><span class="current">Current: )rawliteral";
  html += String(now.year()) + "-" + (now.month() < 10 ? "0" : "") + now.month() + "-"
        + (now.day() < 10 ? "0" : "") + now.day() + " "
        + (now.hour() < 10 ? "0" : "") + now.hour() + ":"
        + (now.minute() < 10 ? "0" : "") + now.minute() + ":"
        + (now.second() < 10 ? "0" : "") + now.second();
  html += R"rawliteral(</span></div>
<form method="post" action="/set">
<label>Set date & time:</label>
<input type="datetime-local" name="dt" value=")rawliteral";
  html += String(buf);
  html += R"rawliteral(" step="1">
<button type="submit">Set RTC</button>
</form>
<div class="msg">)rawliteral";
  if (server.hasArg("ok")) html += "Time updated.";
  html += R"rawliteral(
</div>
<div class="box"><strong>Last received</strong><br>
<small>Serial: )rawliteral";
  if (lastSerialReceived.length()) {
    String esc;
    esc.reserve(lastSerialReceived.length() + 16);
    for (unsigned i = 0; i < lastSerialReceived.length(); i++) {
      char c = lastSerialReceived[i];
      if (c >= 32 && c < 127) esc += c;
      else if (c == '\r') esc += "\\r";
      else if (c == '\n') esc += "\\n";
      else { esc += "\\x"; uint8_t u = (uint8_t)c; if (u < 16) esc += "0"; esc += String(u, HEX); }
    }
    html += esc;
  } else html += "(none yet)";
  html += R"rawliteral(</small><br>
<small>Web set: )rawliteral";
  html += lastWebSetReceived.length() ? lastWebSetReceived : "(none yet)";
  html += R"rawliteral(</small></div></body></html>)rawliteral";

  server.send(200, "text/html", html);
}

void handleSetTime() {
  if (!server.hasArg("dt")) {
    server.send(400, "text/plain", "Missing dt");
    return;
  }
  String dtStr = server.arg("dt");
  // Format: YYYY-MM-DDTHH:MM or YYYY-MM-DDTHH:MM:SS
  int y, m, d, h, min, s = 0;
  if (sscanf(dtStr.c_str(), "%d-%d-%dT%d:%d:%d", &y, &m, &d, &h, &min, &s) < 5)
    sscanf(dtStr.c_str(), "%d-%d-%dT%d:%d", &y, &m, &d, &h, &min);
  lastWebSetReceived = dtStr;
  if (y >= 2000 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 && d <= 31 &&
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

  // Always send time (YYYY-MM-DD HH:MM:SS) without waiting for "T" or any trigger
  sendTimeQueryResponse(rtc.now());
  delay(1000);  // Send once per second to avoid flooding serial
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
