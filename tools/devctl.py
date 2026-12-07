#!/usr/bin/env python3
"""Drive a Paperframe board in dev mode: over USB serial (default) or HTTP.

See docs/superpowers/specs/2026-12-07-dev-api-v2-design.md.

  devctl.py status
  devctl.py key 2 --wait                  # press KEY2, wait for the panel refresh
  devctl.py render error-wifi ssid=Home --wait
  devctl.py render status battery=5 panel=0 && devctl.py capture out.png
  devctl.py capture out.png               # exact sprite pixels -> palette PNG
  devctl.py log -f                        # follow the device log
  devctl.py --http ee02.local status      # same commands over Wi-Fi

Serial needs pyserial (it ships with PlatformIO's Python environment).
"""
import argparse
import glob
import json
import struct
import sys
import time
import urllib.parse
import urllib.request
import zlib

PALETTE_RGB = {
    "white": (255, 255, 255), "black": (0, 0, 0), "red": (255, 0, 0),
    "yellow": (255, 255, 0), "green": (0, 255, 0), "blue": (0, 0, 255),
}
DEFAULT_PALETTE = "white,black,red,yellow,green,blue"
BUSY_TIMEOUT = 120  # a panel refresh blocks the board for ~30 s


class DevError(Exception):
    pass


# ---- transports -------------------------------------------------------------

class SerialLink:
    def __init__(self, port, verbose=False):
        try:
            import serial  # pyserial
        except ImportError:
            sys.exit("pyserial is required for serial mode (pip install pyserial), or use --http HOST")
        if not port:
            ports = sorted(glob.glob("/dev/cu.usbmodem*") + glob.glob("/dev/ttyACM*"))
            if not ports:
                sys.exit("no USB serial port found; plug the board in and press a button to wake it")
            port = ports[0]
        self.verbose = verbose
        self.ser = serial.Serial(port, 115200, timeout=0.2)
        self.buf = b""

    def _fill(self, deadline):
        chunk = self.ser.read(65536)
        if chunk:
            self.buf += chunk
        elif time.time() > deadline:
            raise DevError("timed out waiting for the board (asleep, or busy refreshing?)")

    def _read_until(self, marker, deadline):
        while marker not in self.buf:
            self._fill(deadline)
        i = self.buf.index(marker)
        before, self.buf = self.buf[:i], self.buf[i + len(marker):]
        if self.verbose and before.strip():
            sys.stderr.write(before.decode("utf-8", "replace"))
        return before

    def _read_line(self, deadline):
        return self._read_until(b"\n", deadline).decode("utf-8", "replace")

    def _read_exact(self, n, deadline):
        while len(self.buf) < n:
            self._fill(deadline)
        data, self.buf = self.buf[:n], self.buf[n:]
        return data

    def command(self, line, timeout=BUSY_TIMEOUT):
        """Send '!cmd ...' and return (ok, payload_text, extras_dict)."""
        name = line.split()[0].lstrip("!").lower()
        self.ser.reset_input_buffer()
        self.buf = b""
        self.ser.write((line + "\n").encode())
        deadline = time.time() + timeout
        self._read_until(b"@@BEGIN " + name.encode() + b"\n", deadline)
        payload = self._read_until(b"\n@@END " + name.encode() + b" ", deadline)
        tail = self._read_line(deadline).split()
        extras = dict(t.split("=", 1) for t in tail[1:] if "=" in t)
        return tail[0] == "ok", payload.decode("utf-8", "replace"), extras

    def capture(self, timeout=BUSY_TIMEOUT):
        self.ser.reset_input_buffer()
        self.buf = b""
        self.ser.write(b"!capture\n")
        deadline = time.time() + timeout
        self._read_until(b"@@BIN capture ", deadline)
        hdr = self._read_line(deadline).split()
        w, h, bpp, n = (int(x) for x in hdr[:4])
        palette = hdr[4] if len(hdr) > 4 else DEFAULT_PALETTE
        data = self._read_exact(n, deadline + 60)
        self._read_until(b"@@END capture ", deadline + 60)
        tail = self._read_line(deadline).split()
        extras = dict(t.split("=", 1) for t in tail[1:] if "=" in t)
        if tail[0] != "ok":
            raise DevError("capture failed on the board")
        crc = zlib.crc32(data) & 0xFFFFFFFF
        if "crc" in extras and int(extras["crc"], 16) != crc:
            raise DevError("capture CRC mismatch (log output interleaved?)")
        return w, h, bpp, palette, data

    def status(self):
        ok, payload, _ = self.command("!status")
        return json.loads(payload)

    def key(self, n):
        ok, payload, _ = self.command(f"!key {n}")
        if not ok:
            raise DevError(payload)

    def render(self, screen, params):
        args = " ".join(f'{k}="{v}"' if " " in v else f"{k}={v}" for k, v in params)
        ok, payload, _ = self.command(f"!render {screen} {args}".strip())
        if not ok:
            raise DevError(payload)

    def log(self, since=None):
        ok, payload, extras = self.command("!log" + (f" {since}" if since is not None else ""))
        return payload, int(extras.get("next", 0)), extras.get("truncated") == "1"


class HttpLink:
    def __init__(self, host):
        self.base = host if host.startswith("http") else f"http://{host}"

    def _req(self, path, method="GET", timeout=BUSY_TIMEOUT):
        req = urllib.request.Request(self.base + path, method=method,
                                     data=b"" if method == "POST" else None)
        try:
            return urllib.request.urlopen(req, timeout=timeout)
        except urllib.error.HTTPError as e:
            raise DevError(f"HTTP {e.code}: {e.read().decode(errors='replace')}")
        except OSError as e:
            raise DevError(f"{self.base} unreachable: {e}")

    def status(self):
        return json.loads(self._req("/status").read())

    def key(self, n):
        self._req(f"/debug/key?n={n}", "POST")

    def render(self, screen, params):
        q = urllib.parse.urlencode([("screen", screen)] + list(params))
        self._req(f"/debug/render?{q}", "POST")

    def log(self, since=None):
        r = self._req("/log" + (f"?since={since}" if since is not None else ""))
        return (r.read().decode("utf-8", "replace"), int(r.headers.get("X-Log-Next", 0)),
                r.headers.get("X-Log-Truncated") == "1")

    def capture(self):
        r = self._req("/capture.bin")
        w, h = int(r.headers["X-Width"]), int(r.headers["X-Height"])
        return w, h, int(r.headers.get("X-Bpp", 4)), r.headers.get("X-Palette", DEFAULT_PALETTE), r.read()


# ---- helpers ----------------------------------------------------------------

def write_png(path, w, h, bpp, palette, data):
    """Packed 4bpp palette indices are already PNG's 4-bit palette row format."""
    if bpp != 4:
        raise DevError(f"unsupported bpp {bpp}")
    row = (w + 1) // 2
    if len(data) != row * h:
        raise DevError(f"capture is {len(data)} bytes, expected {row * h}")
    raw = b"".join(b"\x00" + data[y * row:(y + 1) * row] for y in range(h))
    plte = b"".join(bytes(PALETTE_RGB[name]) for name in palette.split(","))

    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body) & 0xFFFFFFFF)

    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 4, 3, 0, 0, 0))
           + chunk(b"PLTE", plte)
           + chunk(b"IDAT", zlib.compress(raw, 6))
           + chunk(b"IEND", b""))
    with open(path, "wb") as f:
        f.write(png)


def wait_for(link, before, need_panel, timeout):
    """Poll status until queued work ran and the frame (or panel) advanced."""
    deadline = time.time() + timeout
    while True:
        s = link.status()  # blocks while the board is busy refreshing
        advanced = (s["panelSeq"] > before["panelSeq"]) if need_panel else (s["frameSeq"] > before["frameSeq"])
        if not s["pending"] and advanced:
            return s
        if time.time() > deadline:
            raise DevError("timed out waiting for the frame to change")
        time.sleep(1)


def parse_params(items):
    out = []
    for it in items:
        if "=" not in it:
            raise DevError(f"expected k=v, got {it!r}")
        k, v = it.split("=", 1)
        out.append((k, v))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="serial port (default: first /dev/cu.usbmodem*)")
    ap.add_argument("--http", metavar="HOST", help="use HTTP to HOST instead of USB serial")
    ap.add_argument("-v", "--verbose", action="store_true", help="echo interleaved device log (serial)")
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("status")
    k = sub.add_parser("key"); k.add_argument("n", type=int, choices=[1, 2, 3])
    k.add_argument("--wait", action="store_true", help="wait until the resulting panel refresh is done")
    r = sub.add_parser("render"); r.add_argument("screen"); r.add_argument("params", nargs="*")
    r.add_argument("--wait", action="store_true", help="wait until the frame is drawn (and pushed, unless panel=0)")
    lg = sub.add_parser("log"); lg.add_argument("-f", "--follow", action="store_true")
    c = sub.add_parser("capture"); c.add_argument("out", help="output .png (or .bin for raw indices)")
    raw = sub.add_parser("raw", help="send a raw !command (serial only)"); raw.add_argument("line", nargs="+")
    a = ap.parse_args()

    link = HttpLink(a.http) if a.http else SerialLink(a.port, a.verbose)
    try:
        if a.cmd == "status":
            print(json.dumps(link.status(), indent=2))
        elif a.cmd == "key":
            before = link.status() if a.wait else None
            link.key(a.n)
            if a.wait:
                if a.n == 3:  # pin toggle: no redraw, just wait for it to be consumed
                    time.sleep(0.3)
                    s = link.status()
                    while s["pending"]:
                        time.sleep(0.5)
                        s = link.status()
                else:
                    s = wait_for(link, before, need_panel=True, timeout=BUSY_TIMEOUT * 2)
                print(json.dumps(s, indent=2))
        elif a.cmd == "render":
            params = parse_params(a.params)
            before = link.status() if a.wait else None
            link.render(a.screen, params)
            if a.wait:
                need_panel = ("panel", "0") not in params
                print(json.dumps(wait_for(link, before, need_panel, BUSY_TIMEOUT * 2), indent=2))
        elif a.cmd == "log":
            text, nxt, _ = link.log()
            sys.stdout.write(text)
            while a.follow:
                time.sleep(1)
                text, nxt2, trunc = link.log(nxt)
                if trunc:
                    sys.stdout.write("\n[... log truncated ...]\n")
                sys.stdout.write(text); sys.stdout.flush()
                nxt = nxt2
        elif a.cmd == "capture":
            for attempt in range(3):
                try:
                    w, h, bpp, palette, data = link.capture()
                    break
                except DevError as e:
                    if attempt == 2 or "CRC" not in str(e):
                        raise
                    print(f"{e}; retrying", file=sys.stderr)
            if a.out.endswith(".bin"):
                open(a.out, "wb").write(data)
            else:
                write_png(a.out, w, h, bpp, palette, data)
            print(f"{a.out}: {w}x{h}, {bpp}bpp, palette {palette}")
        elif a.cmd == "raw":
            if a.http:
                sys.exit("raw is serial-only")
            ok, payload, extras = link.command(" ".join(a.line))
            print(payload)
            if extras:
                print(extras, file=sys.stderr)
            sys.exit(0 if ok else 1)
    except DevError as e:
        sys.exit(f"error: {e}")


if __name__ == "__main__":
    main()
