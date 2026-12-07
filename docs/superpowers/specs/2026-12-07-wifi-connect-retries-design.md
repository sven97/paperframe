# Wi-Fi connect retries + disconnect-reason logging

## Context

Observed on hardware 2026-12-07: the EE02 frame showed "Wi-Fi connection
failed" on most wakes. Serial after a KEY1 press:

```
*wm:Connecting to SAVED AP: FUIYOH
*wm:connectTimeout not set, ESP waitForConnectResult...
*wm:AutoConnect: FAILED for  1456 ms
*wm:StartAP with SSID:  Paperframe-Setup
```

The UDR7 router log showed the board (`esp32s3-CF7848`) joining `FUIYOH`
at -42..-45 dBm on 2.4 GHz ch 11 without trouble on Nov 30, then no
successful join for 7 days, then a clean join at 2:27 PM the same day. So
signal, band and credentials are all fine; the network is WPA2/WPA3
transitional with PMF optional across 2.4/5/6 GHz, which UniFi itself
warns "legacy or IoT clients may experience connectivity issues with".

Firmware side: `connectWifi()` (src/net.cpp) calls `wm.autoConnect()` with
WiFiManager's defaults: **1 attempt, no connect timeout**. With no
timeout WiFiManager falls through to `WiFi.waitForConnectResult()`, which
returns as soon as the status leaves `WL_DISCONNECTED` — so a single
transient rejection (auth/handshake hiccup) ends the attempt in ~1.5 s and
is reported as a full Wi-Fi failure. On KEY1 it also drops straight into
the setup portal. And the log only says `FAILED` — not *why*.

Router-side mitigation (separate, done by hand): a hidden 2.4 GHz-only,
WPA2, PMF-disabled SSID `FUIYOH-IoT` for the frame.

## Design

1. **Retries + timeout.** In `connectWifi()`, before `autoConnect()`:
   `wm.setConnectRetries(WIFI_CONNECT_ATTEMPTS)` (3) and
   `wm.setConnectTimeout(WIFI_CONNECT_TIMEOUT_S)` (10). Constants live in
   `config.h`. WiFiManager re-issues `WiFi.begin()` per attempt and, with
   a timeout set, waits up to 10 s per attempt (returning early on
   `WL_CONNECTED` / `WL_CONNECT_FAILED`). Worst case ~30 s radio-on per
   failed wake; a successful join is unchanged.
   - Applies to both unattended wakes and KEY1: `autoConnect()` runs the
     same retry loop before it would open the portal, so KEY1 now only
     shows the setup page after all 3 attempts fail.
   - The existing between-wake radio power-cycle (`forceRadioReset`) and
     stuck-error escalation are unchanged.

2. **Disconnect-reason logging.** Register (once) a `WiFi.onEvent`
   handler for `ARDUINO_EVENT_WIFI_STA_DISCONNECTED` that records the
   IDF reason code into a small fixed buffer (volatile, max 8 entries —
   the event fires on the Wi-Fi task, so no logging/allocation there).
   `connectWifi()` clears it before `autoConnect()` and, afterwards, logs
   one line listing the reasons seen, e.g.
   `wifi: disconnects during connect: 15 handshake timeout, 202 auth failed`.
   Logged on success too (a join that needed a retry is worth knowing).

3. **Reason labels** are a pure function in `src/logic/wifi_reason.h`
   (`wifiReasonLabel(uint8_t)` → short string, `"unknown"` fallback),
   unit-tested in `test/test_wifi_reason` on the native env.

## Out of scope

- Changing the saved SSID (user re-provisions to `FUIYOH-IoT` via the
  setup portal).
- Persisting the reason log across deep sleep (devLog stays RAM-only).
- Any change to the error card wording.

## Verification

- `pio test -e native` (new reason-label test + existing suites).
- `pio run -e ee02`, flash the EE02, KEY1: serial/`/log` shows
  `Connect Wifi, ATTEMPT #1 of 3` and the connect result; when a
  disconnect occurs, the reason line appears.
