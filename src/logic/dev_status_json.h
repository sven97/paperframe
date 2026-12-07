#pragma once
// GET /status and !status payload (see
// docs/superpowers/specs/2026-12-07-dev-api-v2-design.md). The firmware
// fills a plain struct; this serialises it. Pure logic: host-testable.
#include <cstdint>
#include <cstdio>
#include <string>

struct DevStatus {
    const char *board = nullptr;
    uint32_t    build = 0;
    const char *hash = nullptr;
    uint32_t    uptimeMs = 0;
    uint32_t    bootCount = 0;
    const char *wake = nullptr;
    const char *mode = nullptr;   // "dev" | "status-portal"
    bool        usbHost = false;
    bool        held = false;
    const char *screen = nullptr; // last committed frame
    bool        fixture = false;
    uint32_t    frameSeq = 0;
    uint32_t    panelSeq = 0;
    bool        panelInSync = false;
    bool        pending = false;  // queued key/render not yet run
    int32_t     batteryMv = 0;
    int         batteryPct = 0;
    bool        wifiConnected = false;
    const char *ssid = nullptr;
    int         rssi = 0;
    const char *ip = nullptr;
    uint32_t    heapFree = 0;
    uint32_t    psramFree = 0;
};

inline std::string jsonEscape(const char *s) {
    std::string out;
    if (!s) return out;
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += (char)c;
                }
        }
    }
    return out;
}

inline std::string devStatusToJson(const DevStatus &s) {
    auto str = [](const char *k, const char *v) {
        return std::string("\"") + k + "\":\"" + jsonEscape(v) + "\"";
    };
    auto num = [](const char *k, long long v) {
        return std::string("\"") + k + "\":" + std::to_string(v);
    };
    auto boo = [](const char *k, bool v) {
        return std::string("\"") + k + "\":" + (v ? "true" : "false");
    };
    std::string j = "{";
    j += str("board", s.board) + ",";
    j += num("build", s.build) + ",";
    j += str("hash", s.hash) + ",";
    j += num("uptimeMs", s.uptimeMs) + ",";
    j += num("bootCount", s.bootCount) + ",";
    j += str("wake", s.wake) + ",";
    j += str("mode", s.mode) + ",";
    j += boo("usbHost", s.usbHost) + ",";
    j += boo("held", s.held) + ",";
    j += str("screen", s.screen) + ",";
    j += boo("fixture", s.fixture) + ",";
    j += num("frameSeq", s.frameSeq) + ",";
    j += num("panelSeq", s.panelSeq) + ",";
    j += boo("panelInSync", s.panelInSync) + ",";
    j += boo("pending", s.pending) + ",";
    j += "\"battery\":{" + num("mv", s.batteryMv) + "," + num("pct", s.batteryPct) + "},";
    j += "\"wifi\":{" + boo("connected", s.wifiConnected) + "," + str("ssid", s.ssid) + "," +
         num("rssi", s.rssi) + "," + str("ip", s.ip) + "},";
    j += "\"heap\":{" + num("free", s.heapFree) + "," + num("psramFree", s.psramFree) + "}";
    j += "}";
    return j;
}
