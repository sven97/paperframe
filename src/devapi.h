#pragma once
#include <Arduino.h>

// Dev API shared by the HTTP debug routes (portal.cpp) and the USB-serial
// commands (devcmd.cpp). See
// docs/superpowers/specs/2026-12-07-dev-api-v2-design.md.

// GET /status, !status: one JSON object (logic/dev_status_json.h).
String devStatusJson();

// Simulated KEY1..KEY3 press, consumed by the main/portal loop. False if
// n is out of range.
bool devPressKey(int n);

// Validate + queue a render fixture: screen = photo | status |
// onboarding | error-wifi | error-image, params = k=v overrides (see
// logic/render_fixture.h). Runs later from serviceDevApi() -- never
// inside a request handler, since a panel push takes ~30 s. On error
// returns false with a message in `err` and queues nothing.
struct DevParam { String key, value; };
bool devQueueRender(const String &screen, const DevParam *params, size_t count,
                    String &err);

// Runs a queued render, if any. Call from every idle loop that should
// stay scriptable: the dev-mode loop() and runPortal()'s loop.
void serviceDevApi();

// True while a render or simulated key press is queued but not yet run.
bool devWorkPending();

// Sprite capture as packed 4bpp palette indices (display.h
// PANEL_PALETTE_NAMES order), two pixels per byte, high nibble = left
// pixel, rows top to bottom. sink() is called once per row; returning
// false aborts. Returns false if aborted / degenerate. `crc` = CRC-32
// (zlib-compatible) of every byte sent.
using CaptureSink = bool (*)(const uint8_t *data, size_t len, void *ctx);
int devCaptureWidth();
int devCaptureHeight();
size_t devCaptureBytes();
bool devStreamCapture(CaptureSink sink, void *ctx, uint32_t &crc);
