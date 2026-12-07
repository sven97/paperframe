#include <unity.h>
#include "logic/dev_status_json.h"

void setUp() {}
void tearDown() {}

void test_escape() {
    TEST_ASSERT_EQUAL_STRING("plain", jsonEscape("plain").c_str());
    TEST_ASSERT_EQUAL_STRING("a\\\"b\\\\c", jsonEscape("a\"b\\c").c_str());
    TEST_ASSERT_EQUAL_STRING("x\\ny\\t\\u0001", jsonEscape("x\ny\t\x01").c_str());
    TEST_ASSERT_EQUAL_STRING("", jsonEscape(nullptr).c_str());
}

void test_full_object() {
    DevStatus s{};
    s.board = "EE02";
    s.build = 42;
    s.hash = "abc1234";
    s.uptimeMs = 1234;
    s.bootCount = 3;
    s.wake = "power-on";
    s.mode = "dev";
    s.usbHost = true;
    s.held = false;
    s.screen = "error-wifi";
    s.fixture = true;
    s.frameSeq = 7;
    s.panelSeq = 6;
    s.panelInSync = false;
    s.pending = true;
    s.batteryMv = 4012;
    s.batteryPct = 88;
    s.wifiConnected = true;
    s.ssid = "FUIYOH \"IoT\"";
    s.rssi = -46;
    s.ip = "192.168.1.166";
    s.heapFree = 100000;
    s.psramFree = 7000000;
    std::string j = devStatusToJson(s);
    TEST_ASSERT_EQUAL_STRING(
        "{\"board\":\"EE02\",\"build\":42,\"hash\":\"abc1234\",\"uptimeMs\":1234,"
        "\"bootCount\":3,\"wake\":\"power-on\",\"mode\":\"dev\",\"usbHost\":true,"
        "\"held\":false,\"screen\":\"error-wifi\",\"fixture\":true,\"frameSeq\":7,"
        "\"panelSeq\":6,\"panelInSync\":false,\"pending\":true,"
        "\"battery\":{\"mv\":4012,\"pct\":88},"
        "\"wifi\":{\"connected\":true,\"ssid\":\"FUIYOH \\\"IoT\\\"\",\"rssi\":-46,\"ip\":\"192.168.1.166\"},"
        "\"heap\":{\"free\":100000,\"psramFree\":7000000}}",
        j.c_str());
}

void test_null_strings_become_empty() {
    DevStatus s{};
    std::string j = devStatusToJson(s);
    TEST_ASSERT_TRUE(j.find("\"board\":\"\"") != std::string::npos);
    TEST_ASSERT_TRUE(j.find("\"screen\":\"\"") != std::string::npos);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_escape);
    RUN_TEST(test_full_object);
    RUN_TEST(test_null_strings_become_empty);
    return UNITY_END();
}
