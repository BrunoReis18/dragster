#!/usr/bin/env python3
"""
Dragster 2026 — OTA Firmware Upload Tool

Sends a firmware .bin file to the Pico 2 W over Wi-Fi. The RP2350
bootrom validates the image's embedded SHA-256 when it reboots into
the new partition, so no CRC32 is sent in the protocol.

Usage:
    python3 ota_upload.py <pico_ip> <firmware.bin>

Example:
    python3 ota_upload.py 192.168.1.42 build/DRAGSTER25.bin

Protocol:
    [4 bytes] magic    = "OTA\n" (0x4F54410A)
    [4 bytes] fw_size  = firmware size (network byte order)
    [N bytes] firmware = raw partition image

Server responds with "OK\n" on success or "ERR <reason>\n" on failure.
"""

import socket
import struct
import sys
import os
import time

OTA_PORT = 4243
OTA_MAGIC = b"OTA\n"
CHUNK_SIZE = 4096
TIMEOUT = 30  # seconds
MAX_FW_SIZE = 2040 * 1024  # must match APP_PARTITION_MAX_SIZE in ota_server.c


def upload_firmware(host: str, bin_path: str) -> bool:
    """Upload a firmware binary to the Pico via TCP."""

    with open(bin_path, "rb") as f:
        firmware = f.read()

    if firmware[:4] == b"UF2\n":
        print("ERROR: input is a .uf2 file. OTA expects the raw .bin "
              "(same directory, DRAGSTER25.bin).")
        return False

    fw_size = len(firmware)

    print(f"Firmware: {bin_path}")
    print(f"Size:     {fw_size} bytes ({fw_size / 1024:.1f} KB)")
    print(f"Target:   {host}:{OTA_PORT}")
    print()

    if fw_size > MAX_FW_SIZE:
        print(f"ERROR: Firmware too large ({fw_size} > {MAX_FW_SIZE} bytes)")
        return False

    if fw_size == 0:
        print("ERROR: Firmware file is empty")
        return False

    print("Connecting...", end=" ", flush=True)
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    sock.settimeout(TIMEOUT)
    try:
        sock.connect((host, OTA_PORT))
    except (ConnectionRefusedError, TimeoutError, OSError) as e:
        print(f"FAILED: {e}")
        return False
    print("OK")

    header = OTA_MAGIC + struct.pack("!I", fw_size)
    sock.sendall(header)
    print("Header sent")

    sent = 0
    start_time = time.time()
    while sent < fw_size:
        end = min(sent + CHUNK_SIZE, fw_size)
        sock.sendall(firmware[sent:end])
        sent = end

        pct = (sent * 100) // fw_size
        bar_len = 40
        filled = (sent * bar_len) // fw_size
        bar = "=" * filled + "-" * (bar_len - filled)
        elapsed = time.time() - start_time
        rate = sent / elapsed if elapsed > 0 else 0
        print(f"\rUploading: [{bar}] {pct}% ({sent}/{fw_size}) "
              f"{rate / 1024:.0f} KB/s", end="", flush=True)

    elapsed = time.time() - start_time
    print(f"\nUpload complete in {elapsed:.1f}s")

    print("Waiting for verification...", end=" ", flush=True)
    try:
        response = sock.recv(64).decode("utf-8", errors="replace").strip()
    except socket.timeout:
        print("TIMEOUT (device may have rebooted before responding)")
        sock.close()
        return True
    sock.close()

    if response == "OK":
        print("OK")
        print("\nFirmware accepted. Device is rebooting into new firmware.")
        print("The bootrom will run it as TBYB; it must call ota_confirm_boot()")
        print("within one boot cycle or the bootrom will revert to the previous image.")
        return True
    else:
        print(f"FAILED: server responded '{response}'")
        return False


def main():
    if len(sys.argv) != 3:
        print(f"Usage: {sys.argv[0]} <pico_ip> <firmware.bin>")
        print(f"Example: {sys.argv[0]} 192.168.1.42 build/DRAGSTER25.bin")
        sys.exit(1)

    host = sys.argv[1]
    bin_path = sys.argv[2]

    if not os.path.isfile(bin_path):
        print(f"ERROR: File not found: {bin_path}")
        sys.exit(1)

    success = upload_firmware(host, bin_path)
    sys.exit(0 if success else 1)


if __name__ == "__main__":
    main()
