# Dragster 2026 — Host Unit Tests

Host-side unit tests for the firmware. No Pico hardware, no pico-sdk build, no network required — just your laptop's C compiler.

## Running

```bash
cd tests
mkdir -p build && cd build
cmake ..
make
ctest --output-on-failure
```

Or run any one binary directly to see each test case:

```bash
./test_tune_params
./test_crc32
./test_ota_protocol
```

## How it works

The production C files in `lib/ota/` include pico-sdk headers like `hardware/flash.h` and `hardware/sync.h`. To compile them on the host, `tests/shims/` provides lookalike headers that implement those APIs against an in-RAM buffer (`g_fake_flash`) and no-op interrupt stubs. The CMake puts `tests/shims/` ahead of the SDK on the include path, so the production code gets the test shims without modification.

Assertions use a minimal harness in `test_harness.h` — no third-party framework. Each test function is registered via the `TEST(name)` macro; `TEST_RUN_ALL()` walks the list and reports per-case pass/fail.

## Current coverage

| File | What it tests |
|------|---------------|
| `test_tune_params.c` | `tune_params_init` defaults, `PARAM_TABLE` consistency (unique names, valid offsets, type tags match struct fields), `tune_params_save` writes a valid magic + CRC block through the fake-flash shim |
| `test_crc32.c` | CRC32 against known zlib vectors, streaming == one-shot, perturbation differs |
| `test_ota_protocol.c` | OTA header matches server's `OTA_MAGIC` constant under `ntohl`, regression for the old byte-order bug, UF2 magic literals |

## Adding a new test

1. Create `tests/test_<thing>.c` with one or more `TEST(name) { … }` blocks and a `main` that calls `TEST_RUN_ALL()` + `test_summary()`.
2. Register it in `tests/CMakeLists.txt` with `dragster_test(test_<thing> test_<thing>.c <production_sources…>)`.
3. Rebuild (`make`) and run (`ctest`).

Keep tests pure — if a production function needs lwIP or a real ROM API, extract the pure logic first or test that path via integration tests rather than forcing a shim for it.

## What this does *not* cover

- lwIP-coupled code (`ota_server.c`, `tune_server.c`, `telemetry_stream.c`) — too much shim surface. Tested via integration.
- ROM-coupled code (`ota_confirm_boot`, `find_target_partition`) — same reason.
- Hardware drivers (`PicoHM01B0`, `PicoBNO055`) — no substitute for a real sensor on the bench.

Those belong in the integration phase — a Python harness that drives the running device over the three TCP servers.
