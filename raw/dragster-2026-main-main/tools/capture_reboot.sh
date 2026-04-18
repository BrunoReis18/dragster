#!/bin/bash
# Capture USB-CDC serial across a reboot. The old /dev/cu.usbmodem* disappears
# when the device resets, then reappears — we reopen it.
OUT=${1:-/tmp/reboot.log}
SECS=${2:-25}
rm -f "$OUT"
END=$(( $(date +%s) + SECS ))
while [ "$(date +%s)" -lt "$END" ]; do
    PORT=$(ls /dev/cu.usbmodem* 2>/dev/null | head -n1)
    if [ -n "$PORT" ]; then
        cat "$PORT" >> "$OUT" 2>/dev/null
    fi
    sleep 0.2
done
