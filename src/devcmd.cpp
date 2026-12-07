#include "devcmd.h"
#include "devapi.h"
#include "devlog.h"
#include "display.h"
#include "logic/dev_command.h"
#include <Arduino.h>
#include <vector>

namespace {
constexpr size_t MAX_LINE = 160;
std::string lineBuf;
bool overflow = false;

// Replies go straight to Serial, not devLog: they're protocol, not log,
// and must not be echoed into /log.
void begin(const std::string &cmd) {
    Serial.printf("\n@@BEGIN %s\n", cmd.c_str());
}
void end(const std::string &cmd, bool ok, const String &extra = "") {
    Serial.printf("\n@@END %s %s%s%s\n", cmd.c_str(), ok ? "ok" : "err",
                  extra.length() ? " " : "", extra.c_str());
}
void reply(const std::string &cmd, bool ok, const String &payload,
           const String &extra = "") {
    begin(cmd);
    Serial.print(payload);
    end(cmd, ok, extra);
}

const char *HELP =
    "!help                      this list\n"
    "!status                    JSON device state\n"
    "!key <1|2|3>               simulate KEY1 status / KEY2 refresh / KEY3 pin\n"
    "!render <screen> [k=v ..]  screen: photo status onboarding error-wifi error-image\n"
    "                           k: battery wifi ssid next url ip id msg bg=photo|white panel=0|1\n"
    "!log [since]               log text (since = absolute offset from a previous next=)\n"
    "!capture                   sprite as packed 4bpp palette indices (binary, see devctl.py)";

bool serialSink(const uint8_t *data, size_t len, void *) {
    return Serial.write(data, len) == len;
}

void runCapture() {
    const int w = devCaptureWidth(), h = devCaptureHeight();
    const size_t n = devCaptureBytes();
    Serial.printf("\n@@BIN capture %d %d 4 %u %s\n", w, h, (unsigned)n, PANEL_PALETTE_NAMES);
    uint32_t crc = 0;
    bool ok = devStreamCapture(serialSink, nullptr, crc);
    Serial.flush();
    char extra[24];
    snprintf(extra, sizeof(extra), "crc=%08x", (unsigned)crc);
    end("capture", ok, extra);
}

void dispatch(const DevCommand &c) {
    const std::string &n = c.name;
    if (n == "help") {
        reply(n, true, HELP);
    } else if (n == "status") {
        reply(n, true, devStatusJson());
    } else if (n == "key") {
        int k = c.positional.empty() ? 0 : atoi(c.positional[0].c_str());
        bool ok = devPressKey(k);
        reply(n, ok, ok ? "queued" : "usage: !key <1|2|3>");
    } else if (n == "render") {
        if (c.positional.empty()) {
            reply(n, false, "usage: !render <screen> [k=v ..]");
            return;
        }
        std::vector<DevParam> params;
        for (auto &p : c.params)
            params.push_back(DevParam{String(p.first.c_str()), String(p.second.c_str())});
        String err;
        bool ok = devQueueRender(String(c.positional[0].c_str()), params.data(),
                                 params.size(), err);
        reply(n, ok, ok ? "queued" : err);
    } else if (n == "log") {
        bool truncated = false;
        String text;
        if (c.positional.empty()) {
            text = devLog.snapshot();
        } else {
            uint64_t since = strtoull(c.positional[0].c_str(), nullptr, 10);
            text = devLog.since(since, truncated);
        }
        char extra[64];
        snprintf(extra, sizeof(extra), "next=%llu truncated=%d",
                 (unsigned long long)devLog.totalBytes(), truncated ? 1 : 0);
        // next= is the offset to pass as `since` next time. The reply goes
        // to Serial only, so printing it doesn't advance the log.
        reply(n, true, text, extra);
    } else if (n == "capture") {
        runCapture();
    } else {
        reply(n, false, "unknown command, try !help");
    }
}
} // namespace

void serviceDevCommands() {
    while (Serial.available() > 0) {
        int ch = Serial.read();
        if (ch < 0) break;
        if (ch == '\n') {
            if (!overflow) {
                DevCommand c;
                if (parseDevCommand(lineBuf, c)) dispatch(c);
            }
            lineBuf.clear();
            overflow = false;
        } else if (lineBuf.size() < MAX_LINE) {
            lineBuf += (char)ch;
        } else {
            overflow = true; // drop the whole over-long line
        }
    }
}
