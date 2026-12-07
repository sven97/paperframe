# Plan: Wi-Fi connect retries + disconnect-reason logging

Spec: `docs/superpowers/specs/2026-12-07-wifi-connect-retries-design.md`

## Task 1 — reason labels (TDD)
- Add `test/test_wifi_reason/main.cpp`: known codes (2, 15, 200, 201,
  202, 203, 204, 205, 209) map to their labels; unmapped code → "unknown".
- Run `pio test -e native -f test_wifi_reason` → fails (no header).
- Add `src/logic/wifi_reason.h` with `inline const char *wifiReasonLabel(uint8_t)`.
- Re-run → passes.

## Task 2 — config constants
- `src/config.h`: `WIFI_CONNECT_ATTEMPTS = 3`, `WIFI_CONNECT_TIMEOUT_S = 10`.

## Task 3 — connectWifi()
- `src/net.cpp`: once-registered `WiFi.onEvent` for STA_DISCONNECTED
  storing reason codes in a volatile 8-slot buffer.
- Before `autoConnect()`: clear buffer, `setConnectRetries`,
  `setConnectTimeout`.
- After: if any reasons, log one line with code + label.
- Update the `connectWifi()` comment in `src/net.h`.

## Task 4 — verify
- `pio test -e native` (all suites), `pio run -e ee02`.
- Flash the EE02, press KEY1, read serial: confirm 3-attempt config and
  reason line; confirm a normal join still succeeds.

## Task 5 — PR
- Commit, push branch, open PR. Do not merge without an explicit "merge it".
