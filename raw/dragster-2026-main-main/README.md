# Dragster 2026 — Firmware

Autonomous RC dragster firmware for the Raspberry Pi Pico 2 W (RP2350). 10 m straight sprint, self-stopping, Wi-Fi OTA updates, Wi-Fi live tuning, camera telemetry streaming.

This README is the hands-on guide: how to build, first-flash, iterate over OTA, and recover when things go wrong.

---

## Prerequisites

You need these on the host once:

| Tool | Purpose | Install |
|------|---------|---------|
| `arm-none-eabi-gcc` | RP2350 toolchain | Homebrew: `brew install --cask gcc-arm-embedded` |
| `cmake` ≥ 3.13 | Build system | `brew install cmake` |
| `picotool` ≥ 2.1 | Flashing + partition tables | [github.com/raspberrypi/picotool](https://github.com/raspberrypi/picotool) |
| `pico-sdk` 2.1.1 | RP2350 SDK | `git clone --branch 2.1.1 --recursive https://github.com/raspberrypi/pico-sdk ~/pico-sdk` |
| Python 3 | `ota_upload.py`, `tune.py` | Usually preinstalled |

Export the SDK path in your shell:

```bash
export PICO_SDK_PATH=~/pico-sdk
```

Configure your Wi-Fi in `src/dragster.h` (or wherever `WIFI_SSID` / `WIFI_PASSWORD` are defined) before the first flash.

---

## Repo layout

```
├── src/                   # Application firmware (what gets OTA'd)
│   ├── main.c             # Boot flow: stdio → wifi → servers → ota_confirm_boot
│   ├── CMakeLists.txt     # Version + TBYB flag live here
│   └── dragster_bno055.*  # IMU glue
├── lib/
│   ├── ota/               # OTA server (:4243) + tuning server (:4244) + params
│   └── wifi_stream/       # Camera telemetry (:4242), lwIP config, core1 server
├── tools/
│   ├── ota_upload.py      # Push firmware over Wi-Fi
│   └── tune.py            # Live-edit parameters
├── partitions.json        # PT source (params 8K + A 2040K + B 2040K)
└── partitions.uf2         # PT compiled — flash once via BOOTSEL
```

More detail in the wiki (`wiki/ota-system.md`, `wiki/tuning-server.md`, `wiki/software-architecture.md`).

---

## First-time setup

You only do this once per Pico — after that, every update is Wi-Fi OTA.

### 1. Configure the build

```bash
mkdir build
cd build
cmake -DPICO_BOARD=pico2_w ..
```

### 2. Build the app

```bash
cmake --build . --target DRAGSTER25
```

Output lands in:
- `build/src/DRAGSTER25.uf2` — for BOOTSEL flashing
- `build/DRAGSTER25.bin`     — for OTA (raw partition image)

### 3. Flash the partition table

The PT only needs to be written once per Pico. Put the device in BOOTSEL mode (hold BOOTSEL, then power it / tap RESET), then:

```bash
picotool load ../partitions.uf2
```

If you change `partitions.json` later, regenerate:

```bash
picotool partition create ../partitions.json ../partitions.uf2 --force
```

### 4. Flash the base image

The **first** image must be built without the TBYB flag, because the bootrom refuses a TBYB image with no known-good fallback. Check `src/CMakeLists.txt` — the `TBYB` line must be commented out for this flash:

```cmake
pico_set_binary_version(${NAME} MAJOR 1 MINOR 0)
# target_compile_definitions(${NAME} PRIVATE PICO_CRT0_IMAGE_TYPE_TBYB=1)
```

Rebuild, then flash:

```bash
cmake --build . --target DRAGSTER25
picotool load -x src/DRAGSTER25.uf2       # -x reboots into the new image
```

Watch the serial monitor (`screen /dev/cu.usbmodem* 115200` or similar). You should see the boot banner, Wi-Fi connect, and `[OTA] server listening on port 4243`. Note the IP address printed — you need it for OTA.

After the base image is confirmed working, **turn TBYB back on** for subsequent builds:

```cmake
target_compile_definitions(${NAME} PRIVATE PICO_CRT0_IMAGE_TYPE_TBYB=1)
```

All OTA images from here on should be TBYB so they auto-rollback if broken.

---

## Development workflow

This is the loop you'll be in day-to-day.

### 1. Edit code

Usual places:
- Control/race logic → `src/main.c`
- Tuneable parameters → `lib/ota/tune_params.c` (add field, default, table entry)
- OTA / tune server behaviour → `lib/ota/`
- Camera streaming → `lib/wifi_stream/`

### 2. **Bump the version**

The bootrom picks the partition with the highest `version` field. If you don't bump, the new image is rejected and the old one keeps running — silently.

Edit `src/CMakeLists.txt`:

```cmake
pico_set_binary_version(${NAME} MAJOR 1 MINOR 5)   # bump MINOR every upload
```

### 3. Build

```bash
cd build
cmake --build . --target DRAGSTER25
```

Confirm the version + TBYB flag landed:

```bash
picotool info DRAGSTER25.bin | grep -E "version|tbyb"
# version:  1.5
# tbyb:     not bought
```

### 4. Upload over Wi-Fi

```bash
python3 ../tools/ota_upload.py <pico_ip> DRAGSTER25.bin
```

**Use `.bin`, not `.uf2`.** UF2 is the USB wrapper; feeding it to the OTA server corrupts the target partition. The uploader refuses UF2 files, but double-check you're pointing at `build/DRAGSTER25.bin`, not `build/src/DRAGSTER25.uf2`.

Successful upload log on the device (via serial):

```
[OTA] running in partition 1, target partition 2 @ offset 0x00202000
[OTA] receiving 365788 bytes into partition 2
[OTA] write complete; rebooting into partition 2
==== DRAGSTER25 boot ====
...
[OTA] confirming TBYB image in partition 2
[OTA] image bought — rollback armed
```

The last two lines are the critical proof:
- **confirming TBYB** = new image booted probationally
- **image bought** = `rom_explicit_buy` succeeded → new image is now the default

If you see `rom_explicit_buy failed: -4`, core1 isn't registered as a lockout victim — see troubleshooting.

### 5. Live-tune parameters (no reflash needed)

```bash
python3 ../tools/tune.py <pico_ip>
```

Opens an interactive TCP session on port 4244 — `GET`, `SET`, `SAVE`, `LIST`. Values apply immediately; `SAVE` persists to the params flash partition so they survive reboot.

---

## Version bumping cheat sheet

| Situation | Where | What |
|-----------|-------|------|
| New OTA build | `src/CMakeLists.txt` | `pico_set_binary_version(… MAJOR 1 MINOR 5)` — increment MINOR |
| Flag change (TBYB / SKIP_CONFIRM) | `src/CMakeLists.txt` | Toggle `target_compile_definitions` lines |
| PT change | `partitions.json` | Edit, then `picotool partition create --force` + reflash via BOOTSEL |

---

## Recovery: physical re-flash

If an OTA image got bought but has a critical bug (the car boots, confirms itself, but is misbehaving), OTA-push a fixed version and bump the MINOR number. The bootrom will pick the fix.

If both partitions are corrupt or the Pico can't join Wi-Fi anymore, go back to BOOTSEL:

```bash
picotool reboot -f -u                         # force into BOOTSEL
picotool load -x src/DRAGSTER25.uf2           # flash via USB
```

Partition table and params partition are preserved — you only overwrite the app partition.

---

## Testing the rollback mechanism

Proves the safety net actually works. Do this once after any OTA-related code change.

1. Toggle `OTA_SKIP_CONFIRM=1` in `src/CMakeLists.txt`:
   ```cmake
   target_compile_definitions(OTA_SERVER PRIVATE OTA_SKIP_CONFIRM=1)
   ```
2. Bump the version, build, OTA-upload. Serial should show:
   ```
   [OTA] SKIP_CONFIRM set — NOT calling rom_explicit_buy; next reboot reverts
   ```
3. Force a reboot:
   ```bash
   picotool reboot -f
   ```
4. Watch serial — **no** `confirming TBYB` line on this boot. The bootrom reverted to the previous bought image.
5. Comment `OTA_SKIP_CONFIRM` back out, bump version, OTA the real fix.

---

## Troubleshooting

| Symptom | Likely cause | Fix |
|---------|--------------|-----|
| `picotool info` shows `tbyb: not bought` after OTA | `ota_confirm_boot()` never called or `rom_explicit_buy` failed | Check the init sequence in `main.c`; check serial for `rom_explicit_buy failed` |
| `rom_explicit_buy failed: -4` | Core1 not registered as lockout victim | Ensure `multicore_lockout_victim_init()` is at the top of any core1 entry point (telemetry_stream does this) |
| `rom_get_b_partition(N) returned -17` | Running from B side; A→B lookup doesn't work in reverse | Handled by `find_target_partition` reverse scan — make sure your build has it |
| OTA upload succeeds but device reboots to old version | New version ≤ existing version, or image hash invalid | Bump MINOR; verify with `picotool info DRAGSTER25.bin` |
| `Block loop is not valid` in `picotool info` | Uploaded a `.uf2` instead of `.bin` | Use `build/DRAGSTER25.bin`; BOOTSEL-flash a recovery image |
| Device won't reconnect to Wi-Fi after OTA | SSID/password changed, or firmware broken | BOOTSEL + re-flash the last known-good image |
| `ConnectionResetError` during upload | Normal — device rebooted before responding | Check serial for the new image's boot banner |

---

## Useful commands

```bash
# What's on the device right now?
picotool info -f                               # reboots to BOOTSEL, shows both partitions

# What's in a build artifact?
picotool info build/DRAGSTER25.bin

# Watch serial output
screen /dev/cu.usbmodem* 115200                # Ctrl-A k to exit

# Resilient capture across a reboot (USB re-enumerates)
bash tools/capture_reboot.sh /tmp/out.log 30   # 30-second capture

# Live-tune parameters
python3 tools/tune.py 192.168.88.91

# Push new firmware
python3 tools/ota_upload.py 192.168.88.91 build/DRAGSTER25.bin
```

---

## Running tests

Host-side unit tests live in `tests/` — no hardware required. See `tests/README.md` for details.

```bash
cd tests && mkdir -p build && cd build && cmake .. && make && ctest --output-on-failure
```

## Deeper reading

- **OTA internals** — `wiki/ota-system.md` (flash layout, TBYB, bootrom APIs, safety model)
- **OTA design rationale** — `wiki/ota-partition-design.md` (why bootrom-managed instead of custom bootloader; implementation gotchas)
- **Live tuning** — `wiki/tuning-server.md` (parameter table, TCP protocol, adding new parameters)
- **System architecture** — `wiki/software-architecture.md`
