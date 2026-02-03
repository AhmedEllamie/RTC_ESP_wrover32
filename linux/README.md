# Ubuntu: sync time from RTC at boot, then NTP

**Author:** Ahmed Ellamie <ahmed.ellamiee@gmail.com>

This uses your external RTC (ESP32-C3 + DS3231 over serial) to set the system time **once at boot**. After that, NTP (e.g. `systemd-timesyncd`) keeps time accurate.

## Flow

1. **Boot** → `rtc-sync.service` runs early.
2. **Script** opens serial, sends `T`, reads `TIME=YYYY-MM-DDTHH:MM:SS`, sets system time.
3. **NTP** runs as usual and keeps time in sync.

## Setup on Ubuntu

### 1. Install script and service

```bash
sudo cp rtc-sync.sh /usr/bin/
sudo chmod +x /usr/bin/rtc-sync.sh
sudo cp rtc-sync.service /etc/systemd/system/
```

### 2. Set the serial device

Find your device (ESP32-C3 usually shows as `ttyUSB0` or `ttyACM0`):

```bash
ls /dev/ttyUSB* /dev/ttyACM* 2>/dev/null
# Or stable by-id (recommended):
ls /dev/serial/by-id/
```

Edit the service to use your device:

```bash
sudo systemctl edit --full rtc-sync.service
```

Set (for example):

```ini
Environment="RTC_SERIAL_DEV=/dev/serial/by-id/usb-Your_Device_ID_here"
```

Or keep the default `/dev/ttyUSB0` if that’s correct on your machine.

### 3. Enable and test

```bash
sudo systemctl daemon-reload
sudo systemctl enable rtc-sync.service
# Test once (RTC must be connected over USB/serial):
sudo /usr/bin/rtc-sync.sh
```

### 4. NTP

Keep NTP enabled so time stays accurate after boot:

```bash
sudo timedatectl set-ntp true
```

### 5. Verify it works

**Manual run (one-shot check):**

```bash
# 1. Note current system time
date

# 2. See what the RTC is sending (optional; Ctrl+C to stop)
timeout 2 cat /dev/ttyTHS4   # or your RTC_SERIAL_DEV

# 3. Run the sync script (must have access to serial and set-time)
sudo /usr/local/bin/rtc-sync.sh   # or /usr/bin/rtc-sync.sh if you installed there

# 4. Check that time was set
date
```

- **Success:** You see `rtc-sync: set time to YYYY-MM-DD HH:MM:SS` and `date` shows that time (or close, if NTP adjusts it).
- **Failure:** You see `rtc-sync: no time response from RTC` (serial/device issue) or `Failed to set time` (NTP was enabled; the script should work around this).

**If you use the systemd service (boot):**

```bash
# Service status
sudo systemctl status rtc-sync.service

# Last run and output
sudo journalctl -u rtc-sync.service -n 20 --no-pager
```

- **Success:** Status is `active (exited)` and logs show `rtc-sync: set time to ...`.
- **Failure:** Logs show the error (e.g. no serial device, no response, or set-time failure).

**Quick sanity check:** After a reboot, run `date` — if it’s close to real time (not 1970 or 2000), RTC sync at boot worked (and NTP may have refined it).

## Setting RTC when battery has run out (web UI)

If the RTC backup battery is dead, the ESP32 starts a **WiFi AP** and a **web server** so you can set the date/time manually:

1. Power the ESP32 and wait for it to boot.
2. On your phone or laptop, connect to Wi‑Fi **SSID: `RTC-Setup`**, password: **`settime123`**.
3. Open a browser and go to **http://192.168.4.1** (or the IP shown in the Serial Monitor).
4. Use the form to set the correct date and time, then click **Set RTC**.

After that, the RTC keeps time until the next power loss. You can change the AP name/password in `src/main.cpp` (`AP_SSID`, `AP_PASSWORD`).

## Firmware side

The ESP32 firmware must be built with the **query mode** in `main.cpp`: when it receives any character on serial (e.g. `T`), it replies with exactly one line in the format Linux expects:

```text
2026-02-02 12:34:56
```

That’s already implemented in this repo.

## Troubleshooting

- **No `/dev/ttyUSB0`**: Plug the RTC USB; check `dmesg` and `ls /dev/serial/by-id/`. Use that path in `RTC_SERIAL_DEV`.
- **Permission denied**: Add your user to `dialout` for manual runs: `sudo usermod -aG dialout $USER` (log out/in). The service runs as root.
- **No TIME= response**: Ensure the device is running the updated firmware and that baud rate is 115200 (`RTC_BAUD=115200` in the service).
