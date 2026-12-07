# Dev API v2: USB serial commands, machine-readable status, render fixtures

## Context

The existing debug toolkit (`2026-08-13-*` specs) is HTTP-only: `/log`,
`/current`, `/previous`, `/last.jpg`, `/debug`, `POST /debug/key1..3`.
Audit on 2026-12-07 against four goals:

1. **Stays awake on a real USB host** -- already true (dev mode,
   `usbHostPresent()`); the only gap is hardware (a board already asleep
   when plugged in stays asleep until a timer/button wake -- no free
   RTC GPIO to sense VBUS). Not addressed here.
2. **Remote button presses** -- only over Wi-Fi. When Wi-Fi itself is
   the problem (exactly the 2026-12-07 debugging session), or the host
   isn't on the same LAN, nothing can be pressed even though the USB
   cable is right there.
3. **A clean API for scripted debugging** -- no machine-readable state;
   key presses are fire-and-forget with no way to know when the
   resulting ~30 s refresh finished; `/log` is a whole-buffer dump.
4. **Pixel-level view of the render** -- `/current` is a full-res BMP of
   the sprite (exact), but the only way to see a given screen state
   (error card, low battery, long SSID...) is to cause it for real.

## Design

### Frame tracking (display.cpp)

Every draw path ends in one helper instead of a bare `epaper.update()`:

```cpp
void commitFrame(const char *screen, bool toPanel = true, bool fixture = false);
```

It records the screen name (`photo`, `status`, `onboarding`,
`error-wifi`, `error-image`), bumps `frameSeq` (sprite holds a finished
frame), and when `toPanel` calls `epaper.update()` then bumps
`panelSeq`. Accessors expose seq numbers, the screen name, whether the
frame is a fixture, and whether the panel matches the sprite
(`panelSeq` frame == `frameSeq` frame). Replaces all 6 call sites.

`panelPaletteIndex(x, y)` returns the 0..5 palette index of a sprite
pixel (white, black, red, yellow, green, blue -- `PALETTE` order);
`truePixelColor()` is rebuilt on it.

### `devapi` module (src/devapi.*) -- shared by HTTP and serial

- `String devStatusJson()` -- one JSON object:
  `board, build, hash, uptimeMs, bootCount, wake, mode` (`dev` /
  `status-portal`), `usbHost, held, screen, fixture, frameSeq, panelSeq,
  panelInSync, pending` (a queued render/key not yet run), `battery{mv,pct}`,
  `wifi{connected, ssid, rssi, ip}`, `heap{free, psramFree}`.
  The serialisation is a pure function (`logic/dev_status_json.h`) over a
  plain struct, unit-tested incl. string escaping.
- `bool devPressKey(int n)` -- 1..3 -> `simulateButtonPress()`.
- `bool devQueueRender(const char *screen, params, String &err)` --
  validates now (so HTTP/serial can return 400/err synchronously),
  executes later from `serviceDevApi()` on the main loop, never inside a
  request handler (a panel refresh is ~30 s and would block the reply).
- `void serviceDevApi()` -- runs a queued render. Called from the
  dev-mode `loop()` and from `runPortal()`'s loop.
- `bool devStreamCapture(Print &out)` -- the sprite as packed 4 bpp
  palette indices (two pixels per byte, high nibble first, row-major,
  `width*height/2` bytes) -- 960 000 bytes for 1200x1600.

### Render fixtures

`screen` = `photo | status | onboarding | error-wifi | error-image`.
Starts from the live `gatherLiveContent()` values, then overrides:

| key | effect |
|---|---|
| `battery=0..100` | battery % |
| `wifi=strong\|fair\|weak\|--\|failed` | signal icon selector |
| `ssid=`, `next=`, `url=`, `ip=`, `id=`, `msg=` | the matching text fields |
| `bg=photo\|white` | card over the cached photo (default) or plain white |
| `panel=0` | sprite only -- skip the ~30 s panel refresh; inspect via capture |

Unknown key / bad value / unknown screen -> error, nothing queued.
Parsing + override application is pure logic
(`logic/render_fixture.h`), unit-tested. Over-long text is truncated to
the field's buffer, same as live content.

A fixture frame is reported `fixture: true` until the next real draw.

### HTTP routes (portal.cpp)

| Route | |
|---|---|
| `GET /status` | `devStatusJson()` |
| `POST /debug/key?n=1..3` | press (202); old `/debug/key1..3` kept as aliases |
| `POST /debug/render?screen=..&k=v..` | queue a fixture (202 / 400 + message) |
| `GET /log?since=N` | log bytes after absolute offset N; header `X-Log-Next: <offset>` for the next call (no `since` = whole buffer, as today) |
| `GET /capture.bin` | packed 4bpp indices; headers `X-Width`, `X-Height`, `X-Bpp`, `X-Palette` |

`RingLog` gains a running `total()` byte count and `since(offset)`
(pure, unit-tested); an offset older than the buffer returns what's
left, flagged by `X-Log-Truncated: 1`.

### USB serial commands (src/devcmd.*)

Line-based, 115200, read from the main loop (dev mode + status portal
loop), max 160 chars/line. A line starting with `!` is a command
(so stray keystrokes or tools probing the port can't trigger
anything):

```
!help | !status | !key <1-3> | !render <screen> [k=v ...] | !log [since] | !capture
```

Replies are framed so a host can pick them out of interleaved log
output:

```
@@BEGIN <cmd>
<payload text>
@@END <cmd> ok|err
```

`!capture` sends `@@BIN capture <width> <height> 4 <nbytes> <palette>\n`,
then exactly `nbytes` raw bytes, then `\n@@END capture ok crc=<crc32hex>`
(CRC in the trailer so the capture is a single pass over the sprite). The
CRC lets the host reject a capture corrupted by an interleaved log line
and retry.
Command parsing is pure (`logic/dev_command.h`, unit-tested), as is the
CRC-32 (`logic/crc32.h`).

### Host tool (tools/devctl.py)

stdlib + pyserial. `status`, `key N [--wait]` (polls status until
`panelSeq` advances), `render SCREEN [k=v..] [--wait]`, `log [-f]`,
`capture out.png` (decodes indices -> PNG with stdlib zlib, retries on
CRC mismatch). Port auto-detected (`/dev/cu.usbmodem*`) or `--port`.

## Out of scope

- Waking an already-sleeping board on plug-in (hardware limit, see README).
- Commands during WiFiManager's blocking captive portal / a ~30 s panel
  refresh: they queue in the USB RX buffer and run afterwards.
- Auth on the debug routes (same LAN threat model as the rest of the portal).

## Verification

- `pio test -e native` (new: ring-log since, dev command parse, render
  fixture overrides, status JSON, crc32).
- On the EE02 over USB only: `devctl.py status`, `key 3`, `render
  error-wifi ssid=... panel=0` + `capture` and inspect the PNG,
  `render status battery=5 --wait` on the real panel, `log -f`.
- Over HTTP: `/status`, `/debug/render`, `/log?since=`, `/capture.bin`.
