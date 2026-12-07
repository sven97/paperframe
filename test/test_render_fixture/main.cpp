#include <unity.h>
#include "logic/render_fixture.h"

void setUp() {}
void tearDown() {}

void test_screen_names() {
    FixtureScreen s;
    TEST_ASSERT_TRUE(parseFixtureScreen("photo", s));      TEST_ASSERT_TRUE(s == FixtureScreen::Photo);
    TEST_ASSERT_TRUE(parseFixtureScreen("status", s));     TEST_ASSERT_TRUE(s == FixtureScreen::Status);
    TEST_ASSERT_TRUE(parseFixtureScreen("onboarding", s)); TEST_ASSERT_TRUE(s == FixtureScreen::Onboarding);
    TEST_ASSERT_TRUE(parseFixtureScreen("error-wifi", s)); TEST_ASSERT_TRUE(s == FixtureScreen::ErrorWifi);
    TEST_ASSERT_TRUE(parseFixtureScreen("error-image", s));TEST_ASSERT_TRUE(s == FixtureScreen::ErrorImage);
    TEST_ASSERT_FALSE(parseFixtureScreen("error", s));
    TEST_ASSERT_FALSE(parseFixtureScreen("", s));
}

void test_screen_name_round_trip() {
    TEST_ASSERT_EQUAL_STRING("error-wifi", fixtureScreenName(FixtureScreen::ErrorWifi));
    TEST_ASSERT_EQUAL_STRING("photo", fixtureScreenName(FixtureScreen::Photo));
}

void test_battery_override_and_range() {
    ScreenContent c{};
    FixtureOptions o{};
    const char *err = nullptr;
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "battery", "5", err));
    TEST_ASSERT_EQUAL(5, c.batteryPct);
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "battery", "100", err));
    TEST_ASSERT_EQUAL(100, c.batteryPct);
    TEST_ASSERT_FALSE(applyFixtureParam(c, o, "battery", "101", err));
    TEST_ASSERT_NOT_NULL(err);
    TEST_ASSERT_FALSE(applyFixtureParam(c, o, "battery", "x", err));
    TEST_ASSERT_FALSE(applyFixtureParam(c, o, "battery", "", err));
}

void test_wifi_override_values() {
    ScreenContent c{};
    FixtureOptions o{};
    const char *err = nullptr;
    const char *ok[] = {"strong", "fair", "weak", "--", "failed"};
    for (const char *v : ok) {
        TEST_ASSERT_TRUE(applyFixtureParam(c, o, "wifi", v, err));
        TEST_ASSERT_EQUAL_STRING(v, c.wifiBase);
    }
    TEST_ASSERT_FALSE(applyFixtureParam(c, o, "wifi", "great", err));
}

void test_text_overrides_truncate_to_field() {
    ScreenContent c{};
    FixtureOptions o{};
    const char *err = nullptr;
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "ssid", "FUIYOH-IoT", err));
    TEST_ASSERT_EQUAL_STRING("FUIYOH-IoT", c.wifiSsid);
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "msg", "HTTP 404", err));
    TEST_ASSERT_EQUAL_STRING("HTTP 404", c.errorMsg);
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "next", "in 3h 5m", err));
    TEST_ASSERT_EQUAL_STRING("in 3h 5m", c.nextBase);
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "url", "http://x.local", err));
    TEST_ASSERT_EQUAL_STRING("http://x.local", c.settingsUrl);
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "ip", "10.0.0.2", err));
    TEST_ASSERT_EQUAL_STRING("10.0.0.2", c.lastIp);
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "id", "PF-BEEF", err));
    TEST_ASSERT_EQUAL_STRING("PF-BEEF", c.deviceId);

    char longSsid[80];
    memset(longSsid, 'A', sizeof(longSsid) - 1);
    longSsid[sizeof(longSsid) - 1] = '\0';
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "ssid", longSsid, err));
    TEST_ASSERT_EQUAL(sizeof(c.wifiSsid) - 1, strlen(c.wifiSsid));
}

void test_bg_and_panel_options() {
    ScreenContent c{};
    FixtureOptions o{};
    const char *err = nullptr;
    TEST_ASSERT_TRUE(o.bgPhoto);
    TEST_ASSERT_TRUE(o.toPanel);
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "bg", "white", err));
    TEST_ASSERT_FALSE(o.bgPhoto);
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "bg", "photo", err));
    TEST_ASSERT_TRUE(o.bgPhoto);
    TEST_ASSERT_FALSE(applyFixtureParam(c, o, "bg", "black", err));
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "panel", "0", err));
    TEST_ASSERT_FALSE(o.toPanel);
    TEST_ASSERT_TRUE(applyFixtureParam(c, o, "panel", "1", err));
    TEST_ASSERT_TRUE(o.toPanel);
    TEST_ASSERT_FALSE(applyFixtureParam(c, o, "panel", "yes", err));
}

void test_unknown_key_rejected() {
    ScreenContent c{};
    FixtureOptions o{};
    const char *err = nullptr;
    TEST_ASSERT_FALSE(applyFixtureParam(c, o, "colour", "red", err));
    TEST_ASSERT_NOT_NULL(err);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_screen_names);
    RUN_TEST(test_screen_name_round_trip);
    RUN_TEST(test_battery_override_and_range);
    RUN_TEST(test_wifi_override_values);
    RUN_TEST(test_text_overrides_truncate_to_field);
    RUN_TEST(test_bg_and_panel_options);
    RUN_TEST(test_unknown_key_rejected);
    return UNITY_END();
}
