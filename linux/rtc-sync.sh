#!/bin/bash
# Sync system time from external RTC (ESP32 + DS3231) over serial.
# Run at boot; NTP keeps time accurate afterward.
# Usage: RTC_SERIAL_DEV=/dev/ttyUSB0 ./rtc-sync.sh   (or leave default)

set -e
SERIAL_DEV="${RTC_SERIAL_DEV:-/dev/ttyTHS4}"
BAUD="${RTC_BAUD:-115200}"

if [[ ! -e "$SERIAL_DEV" ]]; then
  echo "rtc-sync: $SERIAL_DEV not found" >&2
  exit 1
fi

stty -F "$SERIAL_DEV" "$BAUD" raw -echo 2>/dev/null || true
exec 3<>"$SERIAL_DEV"

# Request time: device replies with one line "YYYY-MM-DD HH:MM:SS"
echo -n 'T' >&3

LINE=""
while read -t 1 -r line <&3 2>/dev/null; do
  if [[ "$line" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}\ [0-9]{2}:[0-9]{2}:[0-9]{2}$ ]]; then
    LINE="$line"
    break
  fi
done
exec 3>&-

if [[ ! "$LINE" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}\ [0-9]{2}:[0-9]{2}:[0-9]{2}$ ]]; then
  echo "rtc-sync: no time response from RTC (got: ${LINE:-<empty>})" >&2
  exit 1
fi

TIMESTR="$LINE"

if command -v timedatectl &>/dev/null; then
  timedatectl set-time "$TIMESTR"
else
  date -s "$TIMESTR"
fi
echo "rtc-sync: set time to $TIMESTR"
