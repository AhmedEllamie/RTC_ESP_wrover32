# RTC Bridge System (ESP32 + DS3231)

Complete documentation for firmware, interfaces, and Linux time-sync integration.

This project runs on ESP32-WROVER, reads/writes a DS3231 RTC over I2C, and exposes RTC time through:

- `Web Interface` over device AP
- `Serial (USB)`
- `UART2 (RS232)`

It is designed for both manual setup and system integration (for example, Linux boot-time clock sync).

## 1) System overview

The firmware provides these core functions:

- Initializes DS3231 via I2C.
- Starts a Wi-Fi Access Point and web server for RTC management.
- Streams RTC time every second to:
  - `Serial (USB)`
  - `UART2 (RS232)`
- Accepts strict datetime set commands from:
  - `Serial (USB)`
  - `UART2 (RS232)`
- Provides HTTP endpoints for current time and set-time actions.

If RTC power was lost, firmware sets RTC to compile-time as fallback until user sets the correct time.

## 2) Repository structure

- `src/main.cpp`: main firmware logic, tasks, RTC and interface handling.
- `src/webpage_template.h`: embedded web UI template.
- `platformio.ini`: build target and dependency configuration.
- `linux/rtc-sync.sh`: Linux script to set system time from serial RTC output.
- `linux/rtc-sync.service`: systemd service for boot-time RTC sync.
- `linux/README.md`: focused Linux setup instructions.
- `USER_MANUAL.md`: end-user usage manual.

## 3) Hardware and default configuration

### 3.1 Target platform

- Board: `esp-wrover-kit`
- Framework: Arduino (PlatformIO)
- Dependency: `adafruit/RTClib@^2.1.2`

### 3.2 Pin mapping (default)

- I2C:
  - `SDA = GPIO21`
  - `SCL = GPIO22`
- `UART2 (RS232)`:
  - `RX = GPIO17`
  - `TX = GPIO16`
  - `115200`, `8N1`
- `Serial (USB)`:
  - `115200`

If needed, edit constants in `src/main.cpp`.

### 3.3 Wi-Fi AP defaults

- SSID pattern: `RTC-XXXXXX` (generated from chip MAC suffix)
- Password: `P@ssw0rd`
- Device IP: `192.168.4.1`
- Web server port: `80`

## 4) Firmware runtime behavior

On startup:

1. Serial ports and I2C are initialized.
2. Mutexes and RTOS tasks are created.
3. RTC is probed.
4. If RTC lost power, fallback time is applied.
5. AP mode and HTTP server are started.
6. Background tasks continuously:
   - Handle web requests
   - Read command input
   - Transmit RTC time every second

## 5) Interfaces and protocols

## 5.1 Web Interface

Connect to AP and open:

- `http://192.168.4.1`

Features:

- Live current RTC time
- Manual datetime set form
- "Use This Device Current Time" button
- Basic status and last received/set diagnostics

HTTP endpoints:

- `GET /` -> Web UI page
- `GET /now` -> JSON current RTC time
- `POST /set` -> Set RTC time
  - body `dt` accepted as:
    - `YYYY-MM-DDTHH:MM`
    - `YYYY-MM-DDTHH:MM:SS`

## 5.2 Serial output format

Both `Serial (USB)` and `UART2 (RS232)` output one line every second:

`YYYY-MM-DD HH:MM:SS`

Example:

`2026-04-17 22:15:30`

## 5.3 Set command format (Serial + UART2)

Strict command contract:

`SET YYYY-MM-DD HH:MM:SS<CR><LF>`

Rules:

- Prefix must be exactly `SET `.
- Full date and time with seconds is required.
- End-of-line must be strict `CRLF` (`\r\n`).
- Invalid formatting, values, or framing are rejected.

Example payload:

`SET 2026-04-17 22:20:10\r\n`

## 6) Build, flash, and monitor

From project root:

- Build: `pio run`
- Upload: `pio run -t upload`
- Open monitor: `pio device monitor -b 115200`

`platformio.ini` config:

- env: `esp-wrover-kit`
- platform: `espressif32`
- framework: `arduino`
- monitor speed: `115200`

## 7) Linux boot-time system clock sync

Use scripts in `linux/` to set Linux system time from this RTC at boot.

### 7.1 How it works

- Service runs early during boot.
- Script opens serial device and reads RTC timestamp line.
- It sets system clock.
- NTP continues normal synchronization after boot.

### 7.2 Files

- Script: `linux/rtc-sync.sh`
- Service: `linux/rtc-sync.service`

### 7.3 Service configuration variables

Defined in service environment:

- `RTC_SERIAL_DEV` (default in service file: `/dev/ttyTHS4`)
- `RTC_BAUD` (default: `115200`)

Optional script variable:

- `RTC_TIMEOUT` (seconds, default `5`)

### 7.4 Install (Linux)

Typical setup:

1. Copy script and make executable.
2. Copy service file.
3. Adjust `RTC_SERIAL_DEV` to your hardware path (prefer `/dev/serial/by-id/...`).
4. Reload daemon and enable service.
5. Keep NTP enabled (`timedatectl set-ntp true`).

See detailed steps in `linux/README.md`.

## 8) Important notes

- Name mapping used in docs:
  - `Serial (USB)` == Arduino `Serial`
  - `UART2 (RS232)` == `HardwareSerial(2)`
- If your external interface is true RS232 voltage-level, use a proper transceiver/level converter.
- Always share common GND between ESP32 and external UART host.

## 9) Troubleshooting

- No AP visible:
  - Reboot board and check power.
  - Look for `RTC-XXXXXX` SSID.
- Cannot open web page:
  - Connect to AP first.
  - Browse to `http://192.168.4.1`.
- No serial timestamps:
  - Confirm `115200` baud.
  - Check cable/COM port.
- No `UART2 (RS232)` data:
  - Verify GPIO16/17 wiring direction.
  - Confirm baud/framing (`115200 8N1`).
  - Validate electrical level compatibility.
- Set command ignored:
  - Ensure exact command syntax and `CRLF`.
  - Ensure valid date/time ranges.

## 10) Quick links

- User guide: `USER_MANUAL.md`
- Linux integration: `linux/README.md`
