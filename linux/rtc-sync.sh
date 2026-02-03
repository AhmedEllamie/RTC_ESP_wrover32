#!/bin/bash
# Sync system time from external RTC (ESP32 + DS3231) over serial.
# Run at boot; NTP keeps time accurate afterward.
# Usage: RTC_SERIAL_DEV=/dev/ttyUSB0 ./rtc-sync.sh   (or leave default)
#
# Author: Ahmed Ellamie <ahmed.ellamiee@gmail.com>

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
#
# Note: some firmware streams time continuously; others require a request.
printf 'T\n' >&3

TIMEOUT="${RTC_TIMEOUT:-5}"
deadline=$((SECONDS + TIMEOUT))

LINE=""
LAST_LINE=""
while (( SECONDS < deadline )); do
  if IFS= read -r -t 1 line <&3 2>/dev/null; then
    # Handle CRLF line endings coming from the serial device
    line="${line%$'\r'}"
    LAST_LINE="$line"

    if [[ "$line" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}\ [0-9]{2}:[0-9]{2}:[0-9]{2}$ ]]; then
      LINE="$line"
      break
    fi

    if [[ "${RTC_DEBUG:-0}" == "1" ]]; then
      echo "rtc-sync: ignoring line: $line" >&2
    fi
  fi
done
exec 3>&-

if [[ -z "$LINE" ]]; then
  echo "rtc-sync: no time response from RTC within ${TIMEOUT}s (last line: ${LAST_LINE:-<empty>})" >&2
  exit 1
fi

TIMESTR="$LINE"

if command -v timedatectl &>/dev/null; then
  # If NTP/auto-sync is enabled, timedatectl will refuse to set the time.
  # Work around by temporarily disabling it, then restore previous state.
  ntp_before="$(timedatectl show -p NTP --value 2>/dev/null || true)"
  if ! timedatectl set-time "$TIMESTR" 2>/dev/null; then
    if [[ "${ntp_before,,}" == "yes" ]]; then
      timedatectl set-ntp false 2>/dev/null || true
      timedatectl set-time "$TIMESTR"
      timedatectl set-ntp true 2>/dev/null || true
    else
      # Fall back to date(1) if timedatectl fails for any other reason.
      date -s "$TIMESTR"
    fi
  fi
else
  date -s "$TIMESTR"
fi
echo "rtc-sync: set time to $TIMESTR"
