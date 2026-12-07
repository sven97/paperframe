#include <unity.h>
#include "logic/wifi_reason.h"

void setUp() {}
void tearDown() {}

void test_auth_expire() { TEST_ASSERT_EQUAL_STRING("auth expired", wifiReasonLabel(2)); }
void test_4way_timeout() { TEST_ASSERT_EQUAL_STRING("4-way handshake timeout", wifiReasonLabel(15)); }
void test_beacon_timeout() { TEST_ASSERT_EQUAL_STRING("beacon timeout", wifiReasonLabel(200)); }
void test_no_ap() { TEST_ASSERT_EQUAL_STRING("network not found", wifiReasonLabel(201)); }
void test_auth_fail() { TEST_ASSERT_EQUAL_STRING("auth failed (password?)", wifiReasonLabel(202)); }
void test_assoc_fail() { TEST_ASSERT_EQUAL_STRING("association refused", wifiReasonLabel(203)); }
void test_handshake_timeout() { TEST_ASSERT_EQUAL_STRING("handshake timeout (password?)", wifiReasonLabel(204)); }
void test_connection_fail() { TEST_ASSERT_EQUAL_STRING("connection failed", wifiReasonLabel(205)); }
void test_sa_query_timeout() { TEST_ASSERT_EQUAL_STRING("SA query timeout (PMF)", wifiReasonLabel(209)); }
void test_unknown() {
    TEST_ASSERT_EQUAL_STRING("unknown", wifiReasonLabel(0));
    TEST_ASSERT_EQUAL_STRING("unknown", wifiReasonLabel(99));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_auth_expire);
    RUN_TEST(test_4way_timeout);
    RUN_TEST(test_beacon_timeout);
    RUN_TEST(test_no_ap);
    RUN_TEST(test_auth_fail);
    RUN_TEST(test_assoc_fail);
    RUN_TEST(test_handshake_timeout);
    RUN_TEST(test_connection_fail);
    RUN_TEST(test_sa_query_timeout);
    RUN_TEST(test_unknown);
    return UNITY_END();
}
