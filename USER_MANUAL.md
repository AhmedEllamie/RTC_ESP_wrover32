# RTC Firmware User Manual

This manual explains how to use the firmware in this project through:

- `Web Interface`
- `Serial (USB)`
- `UART2 (RS232)`

## 1) What this firmware does

The firmware runs on ESP32-WROVER with a DS3231 RTC over I2C and provides:

- Local Wi-Fi Access Point (AP) + web page to view and set RTC time
- Continuous time output once per second on:
  - `Serial (USB)`
  - `UART2 (RS232)`
- Time set command support from:
  - `Serial (USB)`
  - `UART2 (RS232)`

---

## 2) Hardware and default interfaces

- Board: `esp-wrover-kit`
- RTC: `DS3231` via I2C
- I2C pins:
  - `SDA = GPIO21`
  - `SCL = GPIO22`
- `UART2 (RS232)` pins:
  - `RX = GPIO17`
  - `TX = GPIO16`
  - Baud: `115200`, `8N1`
- `Serial (USB)` baud: `115200`

If your wiring is different, update pin defines in `src/main.cpp`.

---

## 3) Power-up behavior

On boot, firmware:

1. Starts the RTC driver.
2. If RTC lost power, it initializes RTC with compile date/time.
3. Starts Wi-Fi AP.
4. Starts web server on port `80`.
5. Starts background tasks for web handling and serial/UART processing.
6. Outputs current RTC time every second on both `Serial (USB)` and `UART2 (RS232)`.

---

## 4) Web Interface

### 4.1 Connect to AP

- SSID format: `RTC-XXXXXX` (suffix comes from ESP MAC)
- Password: `P@ssw0rd`
- Open browser to: `http://192.168.4.1`

### 4.2 Web page features

- Shows current RTC time (auto-refresh every second)
- Manual datetime input
- "Use This Device Current Time" quick button
- Status message for set operation
- Displays recent received serial text and last set value

### 4.3 Time format used by web set

Accepted values:

- `YYYY-MM-DDTHH:MM`
- `YYYY-MM-DDTHH:MM:SS`

Examples:

- `2026-04-17T22:10`
- `2026-04-17T22:10:45`

---

## 5) Serial protocols

## 5.1 Output format (both ports)

Both `Serial (USB)` and `UART2 (RS232)` transmit one line every second:

`YYYY-MM-DD HH:MM:SS`

Example:

`2026-04-17 22:15:30`

## 5.2 Set command (both ports)

You can set RTC by sending this exact command format:

`SET YYYY-MM-DD HH:MM:SS<CR><LF>`

Notes:

- Must start with `SET ` (uppercase + trailing space)
- Must include full date and time with seconds
- Must end with strict `CRLF` (`\r\n`)
- Invalid format/value is rejected

Example command payload:

`SET 2026-04-17 22:20:10\r\n`

When accepted:

- RTC is updated
- A status line is printed on `Serial (USB)`

---

## 6) Serial (USB) quick usage

1. Connect board by USB.
2. Open serial monitor at `115200`.
3. You should see one timestamp per second.
4. To set time, send:

`SET 2026-04-17 22:20:10` and ensure line ending is `CRLF`.

---

## 7) UART2 (RS232) quick usage

1. Connect external controller/host to `UART2 (RS232)` pins:
   - Host TX -> ESP RX (`GPIO17`)
   - Host RX -> ESP TX (`GPIO16`)
   - Common GND required
2. Configure host serial: `115200 8N1`.
3. Read one timestamp per second.
4. To set time, send:

`SET 2026-04-17 22:20:10\r\n`

Important: Use proper RS232 level conversion/transceiver if your external side is true RS232 voltage-level hardware.

---

## 8) Build and flash

From project root:

- Build: `pio run`
- Upload: `pio run -t upload`
- Monitor USB: `pio device monitor -b 115200`

---

## 9) Troubleshooting

- No web page:
  - Verify device AP appears as `RTC-XXXXXX`
  - Confirm password `P@ssw0rd`
  - Open `http://192.168.4.1`
- No timestamps on `Serial (USB)`:
  - Verify monitor baud is `115200`
- No timestamps on `UART2 (RS232)`:
  - Verify GPIO16/17 wiring and common GND
  - Verify baud and framing `115200 8N1`
  - Verify level compatibility (TTL UART vs RS232)
- Set command not working:
  - Check exact prefix `SET `
  - Check exact datetime format
  - Ensure line ending is `CRLF` only

---

## 10) Naming used in this manual

To avoid confusion, this manual uses:

- `Serial (USB)` for the native USB serial interface (`Serial`)
- `UART2 (RS232)` for hardware serial port 2 (`HardwareSerial(2)`)
