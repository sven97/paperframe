#pragma once
// Render fixtures: draw any screen state on demand with made-up content
// (see docs/superpowers/specs/2026-12-07-dev-api-v2-design.md). This file
// is the pure part -- screen-name parsing and applying one k=v override
// to a ScreenContent. Host-testable.
#include <cstdlib>
#include <cstring>
#include "status_content.h"

enum class FixtureScreen : uint8_t { Photo, Status, Onboarding, ErrorWifi, ErrorImage };

struct FixtureOptions {
    bool bgPhoto = true; // card over the cached photo (false: plain white)
    bool toPanel = true; // false: sprite only, skip the ~30 s panel refresh
};

inline const char *fixtureScreenName(FixtureScreen s) {
    switch (s) {
        case FixtureScreen::Photo:      return "photo";
        case FixtureScreen::Status:     return "status";
        case FixtureScreen::Onboarding: return "onboarding";
        case FixtureScreen::ErrorWifi:  return "error-wifi";
        default:                        return "error-image";
    }
}

inline bool parseFixtureScreen(const char *name, FixtureScreen &out) {
    static const FixtureScreen all[] = {FixtureScreen::Photo, FixtureScreen::Status,
                                        FixtureScreen::Onboarding, FixtureScreen::ErrorWifi,
                                        FixtureScreen::ErrorImage};
    if (!name) return false;
    for (FixtureScreen s : all)
        if (strcmp(name, fixtureScreenName(s)) == 0) { out = s; return true; }
    return false;
}

template <size_t N>
inline void fixtureCopy(char (&dst)[N], const char *src) {
    strncpy(dst, src, N - 1);
    dst[N - 1] = '\0';
}

// Apply one override. On failure sets `err` to a short static message
// and leaves `c`/`o` unchanged.
inline bool applyFixtureParam(ScreenContent &c, FixtureOptions &o, const char *key,
                              const char *value, const char *&err) {
    err = nullptr;
    if (strcmp(key, "battery") == 0) {
        char *end = nullptr;
        long v = strtol(value, &end, 10);
        if (!value[0] || *end || v < 0 || v > 100) { err = "battery must be 0..100"; return false; }
        c.batteryPct = (int)v;
        return true;
    }
    if (strcmp(key, "wifi") == 0) {
        static const char *ok[] = {"strong", "fair", "weak", "--", "failed"};
        for (const char *v : ok)
            if (strcmp(value, v) == 0) { fixtureCopy(c.wifiBase, value); return true; }
        err = "wifi must be strong|fair|weak|--|failed";
        return false;
    }
    if (strcmp(key, "bg") == 0) {
        if (strcmp(value, "photo") == 0) { o.bgPhoto = true; return true; }
        if (strcmp(value, "white") == 0) { o.bgPhoto = false; return true; }
        err = "bg must be photo|white";
        return false;
    }
    if (strcmp(key, "panel") == 0) {
        if (strcmp(value, "1") == 0) { o.toPanel = true; return true; }
        if (strcmp(value, "0") == 0) { o.toPanel = false; return true; }
        err = "panel must be 0|1";
        return false;
    }
    if (strcmp(key, "ssid") == 0) { fixtureCopy(c.wifiSsid, value);    return true; }
    if (strcmp(key, "next") == 0) { fixtureCopy(c.nextBase, value);    return true; }
    if (strcmp(key, "url") == 0)  { fixtureCopy(c.settingsUrl, value); return true; }
    if (strcmp(key, "ip") == 0)   { fixtureCopy(c.lastIp, value);      return true; }
    if (strcmp(key, "id") == 0)   { fixtureCopy(c.deviceId, value);    return true; }
    if (strcmp(key, "msg") == 0)  { fixtureCopy(c.errorMsg, value);    return true; }
    err = "unknown key (battery wifi ssid next url ip id msg bg panel)";
    return false;
}
