/*
 * Author: Ahmed Ellamie <ahmed.ellamiee@gmail.com>
 */

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>
#include "RTClib.h"
#include "webpage_template.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

RTC_DS3231 rtc;
WebServer server(80);
HardwareSerial rtcUart(2);

// ESP32-WROVER default I2C pins (change if your wiring differs)
#define I2C_SDA 21
#define I2C_SCL 22
// UART2 pins for time forwarding (change to match your wiring)
#define RTC_UART2_RX 17
#define RTC_UART2_TX 16
#define RTC_UART_BAUD 115200

// WiFi AP for manual date/time set (when RTC battery is dead)
#define AP_SSID_PREFIX "RTC-"
#define AP_PASSWORD "P@ssw0rd"

// Last received data (shown on webpage)
#define RECV_BUF_SIZE 256
String lastSerialReceived;
String lastWebSetReceived;
String uart2CommandFeed;
SemaphoreHandle_t rtcMutex = nullptr;
SemaphoreHandle_t stateMutex = nullptr;
SemaphoreHandle_t usbSerialMutex = nullptr;
SemaphoreHandle_t uart2Mutex = nullptr;

// Reply with single line for Linux: "YYYY-MM-DD HH:MM:SS"
void sendTimeQueryResponse(const DateTime& dt);
void handleRoot();
void handleNow();
void handleSetTime();
void replaceToken(String& source, const char* token, const String& value);
void taskWebServer(void* pv);
void taskSerialRx(void* pv);
void taskUart2Tx(void* pv);
void taskUsbTx(void* pv);
void taskUart2SetRx(void* pv);
void taskUsbSetRx(void* pv);
void sendTimeToPort(Print& port, const DateTime& dt);
bool parseStrictSetDatetime(const String& cmd, int& y, int& m, int& d, int& h, int& min, int& s);
bool applySetCommand(const String& cmd, const char* source);
void processSetChar(char c, String& frameBuffer, bool& pendingCr, const char* source);
void logSetStatus(const String& message);

void setup() {
  Serial.begin(115200);  // USB debug log
  rtcUart.begin(RTC_UART_BAUD, SERIAL_8N1, RTC_UART2_RX, RTC_UART2_TX);
  Wire.begin(I2C_SDA, I2C_SCL);
  rtcMutex = xSemaphoreCreateMutex();
  stateMutex = xSemaphoreCreateMutex();
  usbSerialMutex = xSemaphoreCreateMutex();
  uart2Mutex = xSemaphoreCreateMutex();

  if (rtcMutex == nullptr || stateMutex == nullptr || usbSerialMutex == nullptr || uart2Mutex == nullptr) {
    while (1)
      delay(10);
  }

  if (!rtc.begin()) {
    while (1)
      delay(10);
  }

  if (xSemaphoreTake(rtcMutex, portMAX_DELAY) == pdTRUE) {
    if (rtc.lostPower()) {
    // Fallback to compile time; user can set via web UI
      rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
    }
    xSemaphoreGive(rtcMutex);
  }

  // Start WiFi AP for web config
  char apSsid[24];
  const uint64_t chipMac = ESP.getEfuseMac();
  const uint8_t macLsb0 = (uint8_t)(chipMac & 0xFF);
  const uint8_t macLsb1 = (uint8_t)((chipMac >> 8) & 0xFF);
  const uint8_t macLsb2 = (uint8_t)((chipMac >> 16) & 0xFF);
  snprintf(apSsid, sizeof(apSsid), "%s%02X%02X%02X", AP_SSID_PREFIX, macLsb0, macLsb1, macLsb2);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(apSsid, AP_PASSWORD);
  IPAddress ip = WiFi.softAPIP();
  Serial.print("AP IP: ");
  Serial.println(ip);

  server.on("/", handleRoot);
  server.on("/now", HTTP_GET, handleNow);
  server.on("/set", HTTP_POST, handleSetTime);
  server.begin();
  Serial.print("Web server started. Connect to ");
  Serial.print(apSsid);
  Serial.print(" and open http://");
  Serial.println(ip);

  xTaskCreatePinnedToCore(taskWebServer, "web-server", 6144, nullptr, 2, nullptr, 1);
  xTaskCreatePinnedToCore(taskSerialRx, "serial-rx", 4096, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(taskUart2SetRx, "uart2-set-rx", 4096, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(taskUart2Tx, "uart2-tx", 4096, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(taskUsbSetRx, "usb-set-rx", 4096, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(taskUsbTx, "usb-tx", 4096, nullptr, 1, nullptr, 0);
}

void handleRoot() {
  DateTime now(2000, 1, 1, 0, 0, 0);
  if (xSemaphoreTake(rtcMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    now = rtc.now();
    xSemaphoreGive(rtcMutex);
  }

  char dtInputBuf[32];
  snprintf(dtInputBuf, sizeof(dtInputBuf), "%04d-%02d-%02dT%02d:%02d",
           now.year(), now.month(), now.day(),
           now.hour(), now.minute());
  char currentTimeBuf[24];
  snprintf(currentTimeBuf, sizeof(currentTimeBuf), "%04d-%02d-%02d %02d:%02d:%02d",
           now.year(), now.month(), now.day(),
           now.hour(), now.minute(), now.second());

  String serialSnapshot;
  String webSetSnapshot;
  if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    serialSnapshot = lastSerialReceived;
    webSetSnapshot = lastWebSetReceived;
    xSemaphoreGive(stateMutex);
  }

  String serialEsc = "(none yet)";
  if (serialSnapshot.length()) {
    serialEsc = "";
    serialEsc.reserve(serialSnapshot.length() + 16);
    for (unsigned i = 0; i < serialSnapshot.length(); i++) {
      char c = serialSnapshot[i];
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
  replaceToken(html, "{{LAST_WEB_SET}}", webSetSnapshot.length() ? webSetSnapshot : "(none yet)");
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
  bool ajax = server.hasArg("ajax") && server.arg("ajax") == "1";
  if (!server.hasArg("dt")) {
    if (ajax) {
      server.send(400, "application/json", "{\"ok\":false,\"error\":\"Missing dt\"}");
    } else {
      server.send(400, "text/plain", "Missing dt");
    }
    return;
  }
  String dtStr = server.arg("dt");
  if (!dtStr.length()) {
    if (ajax) {
      server.send(400, "application/json", "{\"ok\":false,\"error\":\"Empty dt\"}");
    } else {
      server.sendHeader("Location", "/?ok=0");
      server.send(302, "text/plain", "");
    }
    return;
  }
  // Format: YYYY-MM-DDTHH:MM or YYYY-MM-DDTHH:MM:SS
  int y = 0, m = 0, d = 0, h = 0, min = 0, s = 0;
  int parsed = sscanf(dtStr.c_str(), "%d-%d-%dT%d:%d:%d", &y, &m, &d, &h, &min, &s);
  if (parsed < 5) {
    parsed = sscanf(dtStr.c_str(), "%d-%d-%dT%d:%d", &y, &m, &d, &h, &min);
    s = 0;
  }
  if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    lastWebSetReceived = dtStr;
    xSemaphoreGive(stateMutex);
  }
  bool isValid = parsed >= 5 &&
      y >= 2000 && y <= 2100 && m >= 1 && m <= 12 && d >= 1 && d <= 31 &&
      h >= 0 && h <= 23 && min >= 0 && min <= 59 && s >= 0 && s <= 59;
  bool rtcUpdated = false;
  if (isValid && xSemaphoreTake(rtcMutex, pdMS_TO_TICKS(300)) == pdTRUE) {
    rtc.adjust(DateTime(y, m, d, h, min, s));
    xSemaphoreGive(rtcMutex);
    rtcUpdated = true;
    logSetStatus("RTC set via web: " + dtStr);
  }
  if (ajax) {
    if (!isValid) {
      server.send(400, "application/json", "{\"ok\":false,\"error\":\"Invalid datetime\"}");
    } else if (!rtcUpdated) {
      server.send(503, "application/json", "{\"ok\":false,\"error\":\"RTC busy, retry\"}");
    } else {
      server.send(200, "application/json", "{\"ok\":true}");
    }
  } else {
    server.sendHeader("Location", (isValid && rtcUpdated) ? "/?ok=1" : "/?ok=0");
    server.send(302, "text/plain", "");
  }
}

void handleNow() {
  DateTime now(2000, 1, 1, 0, 0, 0);
  if (xSemaphoreTake(rtcMutex, pdMS_TO_TICKS(150)) != pdTRUE) {
    server.send(503, "application/json", "{\"ok\":false,\"error\":\"RTC busy\"}");
    return;
  }
  now = rtc.now();
  xSemaphoreGive(rtcMutex);

  char currentTimeBuf[24];
  snprintf(currentTimeBuf, sizeof(currentTimeBuf), "%04d-%02d-%02d %02d:%02d:%02d",
           now.year(), now.month(), now.day(),
           now.hour(), now.minute(), now.second());
  String body = String("{\"ok\":true,\"now\":\"") + currentTimeBuf + "\"}";
  server.send(200, "application/json", body);
}

void loop() {
  vTaskDelay(portMAX_DELAY);
}

// Reply with single line for Linux: "YYYY-MM-DD HH:MM:SS" (ready for date -s / timedatectl)
void sendTimeQueryResponse(const DateTime& dt) {
  sendTimeToPort(rtcUart, dt);
}

void taskWebServer(void* pv) {
  (void)pv;
  for (;;) {
    server.handleClient();
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

void taskSerialRx(void* pv) {
  (void)pv;
  for (;;) {
    String chunk;
    if (xSemaphoreTake(uart2Mutex, pdMS_TO_TICKS(20)) == pdTRUE) {
      if (rtcUart.available()) {
        // Bound per-iteration work so this task never hogs runtime.
        size_t budget = 96;
        while (rtcUart.available() && budget--) {
          chunk += (char)rtcUart.read();
        }
      }
      xSemaphoreGive(uart2Mutex);
    }
    if (chunk.length()) {
      if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        lastSerialReceived += chunk;
        if (lastSerialReceived.length() > RECV_BUF_SIZE) {
          lastSerialReceived = lastSerialReceived.substring(lastSerialReceived.length() - RECV_BUF_SIZE);
        }
        uart2CommandFeed += chunk;
        if (uart2CommandFeed.length() > (RECV_BUF_SIZE * 2)) {
          uart2CommandFeed = uart2CommandFeed.substring(uart2CommandFeed.length() - (RECV_BUF_SIZE * 2));
        }
        xSemaphoreGive(stateMutex);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

bool parseStrictSetDatetime(const String& cmd, int& y, int& m, int& d, int& h, int& min, int& s) {
  // Strict payload: "SET YYYY-MM-DD HH:MM:SS"
  if (cmd.length() != 23 || !cmd.startsWith("SET ")) {
    return false;
  }
  char tail = 0;
  const int parsed = sscanf(cmd.c_str() + 4, "%d-%d-%d %d:%d:%d%c", &y, &m, &d, &h, &min, &s, &tail);
  if (parsed != 6) {
    return false;
  }
  return y >= 2000 && y <= 2100 &&
         m >= 1 && m <= 12 &&
         d >= 1 && d <= 31 &&
         h >= 0 && h <= 23 &&
         min >= 0 && min <= 59 &&
         s >= 0 && s <= 59;
}

bool applySetCommand(const String& cmd, const char* source) {
  int y = 0, m = 0, d = 0, h = 0, min = 0, s = 0;
  if (!parseStrictSetDatetime(cmd, y, m, d, h, min, s)) {
    logSetStatus(String("SET rejected from ") + source + ": invalid format/value");
    return false;
  }

  bool adjusted = false;
  if (xSemaphoreTake(rtcMutex, pdMS_TO_TICKS(200)) == pdTRUE) {
    rtc.adjust(DateTime(y, m, d, h, min, s));
    xSemaphoreGive(rtcMutex);
    adjusted = true;
  }

  if (adjusted) {
    if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      lastWebSetReceived = cmd.substring(4);
      xSemaphoreGive(stateMutex);
    }
    logSetStatus(String("RTC set via ") + source + ": " + cmd.substring(4));
  } else {
    logSetStatus(String("SET failed from ") + source + ": RTC mutex timeout");
  }
  return adjusted;
}

void processSetChar(char c, String& frameBuffer, bool& pendingCr, const char* source) {
  if (c == '\r') {
    pendingCr = true;
    return;
  }
  if (c == '\n') {
    if (pendingCr) {
      applySetCommand(frameBuffer, source);
      frameBuffer = "";
      pendingCr = false;
      return;
    }
    // LF without CR is explicitly rejected by contract.
    logSetStatus(String("SET rejected from ") + source + ": expected CRLF");
    frameBuffer = "";
    pendingCr = false;
    return;
  }

  if (pendingCr) {
    // CR not followed by LF breaks strict framing.
    frameBuffer = "";
    pendingCr = false;
  }

  if (frameBuffer.length() < 64) {
    frameBuffer += c;
  } else {
    // Drop overlong frames to keep parsing bounded.
    frameBuffer = "";
    logSetStatus(String("SET rejected from ") + source + ": frame too long");
  }
}

void logSetStatus(const String& message) {
  if (xSemaphoreTake(usbSerialMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    if (Serial.availableForWrite() > (int)message.length() + 2) {
      Serial.println(message);
    }
    xSemaphoreGive(usbSerialMutex);
  }
}

void taskUart2SetRx(void* pv) {
  (void)pv;
  String localFeed;
  String frameBuffer;
  bool pendingCr = false;
  for (;;) {
    localFeed = "";
    if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
      if (uart2CommandFeed.length()) {
        localFeed = uart2CommandFeed;
        uart2CommandFeed = "";
      }
      xSemaphoreGive(stateMutex);
    }

    if (localFeed.length()) {
      for (unsigned i = 0; i < localFeed.length(); i++) {
        processSetChar(localFeed[i], frameBuffer, pendingCr, "UART2");
      }
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void taskUsbSetRx(void* pv) {
  (void)pv;
  String frameBuffer;
  bool pendingCr = false;
  for (;;) {
    String chunk;
    if (xSemaphoreTake(usbSerialMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
      // Read a bounded chunk quickly, then parse outside lock.
      size_t budget = 96;
      while (Serial.available() && budget--) {
        chunk += (char)Serial.read();
      }
      xSemaphoreGive(usbSerialMutex);
    }
    if (chunk.length()) {
      for (unsigned i = 0; i < chunk.length(); i++) {
        processSetChar(chunk[i], frameBuffer, pendingCr, "USB");
      }
    }
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

void taskUart2Tx(void* pv) {
  (void)pv;
  for (;;) {
    DateTime now(2000, 1, 1, 0, 0, 0);
    if (xSemaphoreTake(rtcMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      now = rtc.now();
      xSemaphoreGive(rtcMutex);
      if (xSemaphoreTake(uart2Mutex, pdMS_TO_TICKS(30)) == pdTRUE) {
        sendTimeQueryResponse(now);
        xSemaphoreGive(uart2Mutex);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

void taskUsbTx(void* pv) {
  (void)pv;
  for (;;) {
    DateTime now(2000, 1, 1, 0, 0, 0);
    if (xSemaphoreTake(rtcMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      now = rtc.now();
      xSemaphoreGive(rtcMutex);
      if (xSemaphoreTake(usbSerialMutex, pdMS_TO_TICKS(30)) == pdTRUE) {
        sendTimeToPort(Serial, now);
        xSemaphoreGive(usbSerialMutex);
      }
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

void sendTimeToPort(Print& port, const DateTime& dt) {
  port.print(dt.year());
  port.print('-');
  if (dt.month() < 10) port.print('0');
  port.print(dt.month());
  port.print('-');
  if (dt.day() < 10) port.print('0');
  port.print(dt.day());
  port.print(' ');
  if (dt.hour() < 10) port.print('0');
  port.print(dt.hour());
  port.print(':');
  if (dt.minute() < 10) port.print('0');
  port.print(dt.minute());
  port.print(':');
  if (dt.second() < 10) port.print('0');
  port.println(dt.second());
}
