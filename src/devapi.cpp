#include "devapi.h"
#include "config.h"
#include "display.h"
#include "devlog.h"
#include "photocache.h"
#include "portal.h"
#include "power.h"
#include "screencapture.h"
#include "state.h"
#include "ui.h"
#include "logic/crc32.h"
#include "logic/dev_status_json.h"
#include "logic/render_fixture.h"
#include <WiFi.h>

// ---- Status ---------------------------------------------------------------

String devStatusJson() {
    FrameInfo f = frameInfo();
    String ssid = WiFi.SSID();
    String ip = WiFi.localIP().toString();
    const bool connected = WiFi.status() == WL_CONNECTED;

    DevStatus s;
    s.board = BOARD_MODEL;
    s.build = (uint32_t)FW_BUILD_NUMBER;
    s.hash = FW_GIT_HASH;
    s.uptimeMs = millis();
    s.bootCount = bootCount;
    s.wake = wakeReason();
    s.mode = portalSessionActive() ? "status-portal" : "dev";
    s.usbHost = usbHostPresent();
    s.held = held;
    s.screen = f.screen;
    s.fixture = f.fixture;
    s.frameSeq = f.frameSeq;
    s.panelSeq = f.panelSeq;
    s.panelInSync = f.panelInSync;
    s.pending = devWorkPending();
    s.batteryMv = lastVbatMv;
    s.batteryPct = lastVbatMv >= 0 ? batteryPercent(lastVbatMv) : 0;
    s.wifiConnected = connected;
    s.ssid = connected ? ssid.c_str() : "";
    s.rssi = connected ? WiFi.RSSI() : 0;
    s.ip = connected ? ip.c_str() : "";
    s.heapFree = ESP.getFreeHeap();
    s.psramFree = ESP.getFreePsram();
    std::string j = devStatusToJson(s);
    return String(j.c_str());
}

// ---- Keys -------------------------------------------------------------------

bool devPressKey(int n) {
    static const uint8_t pins[3] = {BTN_INFO, BTN_NEW_PIC, BTN_PIN};
    if (n < 1 || n > 3) return false;
    simulateButtonPress(pins[n - 1]);
    devLog.printf("dev: key%d pressed (simulated)\n", n);
    return true;
}

// ---- Render fixtures --------------------------------------------------------

static bool renderQueued = false;
static FixtureScreen queuedScreen;
static ScreenContent queuedContent;
static FixtureOptions queuedOpts;

bool devQueueRender(const String &screen, const DevParam *params, size_t count,
                    String &err) {
    FixtureScreen s;
    if (!parseFixtureScreen(screen.c_str(), s)) {
        err = "screen must be photo|status|onboarding|error-wifi|error-image";
        return false;
    }
    // Start from what the real screen would show right now, then the
    // state's own defaults, then the caller's overrides.
    ScreenContent c = gatherLiveContent(lastVbatMv >= 0 ? lastVbatMv : 0, 0, false);
    if (s == FixtureScreen::ErrorWifi) {
        c.errorKind = ErrorKind::Wifi;
        strncpy(c.wifiBase, "failed", sizeof(c.wifiBase) - 1);
        strncpy(c.errorMsg, "Wi-Fi connection failed", sizeof(c.errorMsg) - 1);
    } else if (s == FixtureScreen::ErrorImage) {
        c.errorKind = ErrorKind::Image;
        strncpy(c.errorMsg, "HTTP 404", sizeof(c.errorMsg) - 1);
    }
    FixtureOptions o;
    for (size_t i = 0; i < count; i++) {
        const char *e = nullptr;
        if (!applyFixtureParam(c, o, params[i].key.c_str(), params[i].value.c_str(), e)) {
            err = params[i].key + ": " + e;
            return false;
        }
    }
    queuedScreen = s;
    queuedContent = c;
    queuedOpts = o;
    renderQueued = true;
    devLog.printf("dev: render %s queued (panel=%d bg=%s)\n", fixtureScreenName(s),
                  o.toPanel ? 1 : 0, o.bgPhoto ? "photo" : "white");
    return true;
}

bool devWorkPending() { return renderQueued || simulatedPressPending(); }

void serviceDevApi() {
    if (!renderQueued) return;
    renderQueued = false;
    const FixtureScreen s = queuedScreen;
    const char *name = fixtureScreenName(s);
    setLed(LedMode::Heartbeat);
    devLog.printf("dev: rendering %s%s...\n", name,
                  queuedOpts.toPanel ? " (panel ~20-30 s)" : " (sprite only)");
    switch (s) {
        case FixtureScreen::Photo:
            snapshotPrevious();
            if (!queuedOpts.bgPhoto || !renderCachedPhoto()) epaper.fillScreen(TFT_WHITE);
            break;
        case FixtureScreen::Status:
            drawCard(ScreenState::Normal, queuedContent, queuedOpts.bgPhoto);
            break;
        case FixtureScreen::Onboarding:
            drawCard(ScreenState::Onboarding, queuedContent, queuedOpts.bgPhoto);
            break;
        case FixtureScreen::ErrorWifi:
        case FixtureScreen::ErrorImage:
            drawCard(ScreenState::Error, queuedContent, queuedOpts.bgPhoto);
            break;
    }
    commitFrame(name, queuedOpts.toPanel, /*fixture=*/true);
    setLed(LedMode::Solid);
    FrameInfo f = frameInfo();
    devLog.printf("dev: rendered %s (frameSeq %u, panelSeq %u)\n", name,
                  (unsigned)f.frameSeq, (unsigned)f.panelSeq);
}

// ---- Capture ----------------------------------------------------------------

int devCaptureWidth() { return epaper.width(); }
int devCaptureHeight() { return epaper.height(); }
size_t devCaptureBytes() {
    return (size_t)((devCaptureWidth() + 1) / 2) * (size_t)devCaptureHeight();
}

bool devStreamCapture(CaptureSink sink, void *ctx, uint32_t &crc) {
    const int w = devCaptureWidth(), h = devCaptureHeight();
    crc = 0;
    if (w <= 0 || h <= 0) return false;
    const size_t rowBytes = (size_t)(w + 1) / 2;
    uint8_t *row = (uint8_t *)malloc(rowBytes);
    if (!row) return false;
    bool ok = true;
    for (int y = 0; y < h && ok; y++) {
        for (int x = 0; x < w; x += 2) {
            uint8_t hi = panelPaletteIndex(x, y);
            uint8_t lo = (x + 1 < w) ? panelPaletteIndex(x + 1, y) : 0;
            row[x / 2] = (uint8_t)((hi << 4) | lo);
        }
        crc = crc32Update(crc, row, rowBytes);
        ok = sink(row, rowBytes, ctx);
    }
    free(row);
    return ok;
}
