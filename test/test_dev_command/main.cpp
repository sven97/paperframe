#include <unity.h>
#include "logic/dev_command.h"

void setUp() {}
void tearDown() {}

void test_non_command_line_is_ignored() {
    DevCommand c;
    TEST_ASSERT_FALSE(parseDevCommand("status", c));
    TEST_ASSERT_FALSE(parseDevCommand("", c));
    TEST_ASSERT_FALSE(parseDevCommand("!", c));
    TEST_ASSERT_FALSE(parseDevCommand("!   ", c));
}

void test_bare_command() {
    DevCommand c;
    TEST_ASSERT_TRUE(parseDevCommand("!status", c));
    TEST_ASSERT_EQUAL_STRING("status", c.name.c_str());
    TEST_ASSERT_EQUAL(0, (int)c.positional.size());
    TEST_ASSERT_EQUAL(0, (int)c.params.size());
}

void test_trailing_cr_and_spaces_trimmed() {
    DevCommand c;
    TEST_ASSERT_TRUE(parseDevCommand("  !key   2 \r", c));
    TEST_ASSERT_EQUAL_STRING("key", c.name.c_str());
    TEST_ASSERT_EQUAL(1, (int)c.positional.size());
    TEST_ASSERT_EQUAL_STRING("2", c.positional[0].c_str());
}

void test_positional_and_params() {
    DevCommand c;
    TEST_ASSERT_TRUE(parseDevCommand("!render error-wifi battery=5 panel=0", c));
    TEST_ASSERT_EQUAL_STRING("render", c.name.c_str());
    TEST_ASSERT_EQUAL(1, (int)c.positional.size());
    TEST_ASSERT_EQUAL_STRING("error-wifi", c.positional[0].c_str());
    TEST_ASSERT_EQUAL(2, (int)c.params.size());
    TEST_ASSERT_EQUAL_STRING("battery", c.params[0].first.c_str());
    TEST_ASSERT_EQUAL_STRING("5", c.params[0].second.c_str());
    TEST_ASSERT_EQUAL_STRING("panel", c.params[1].first.c_str());
    TEST_ASSERT_EQUAL_STRING("0", c.params[1].second.c_str());
}

void test_quoted_value_keeps_spaces() {
    DevCommand c;
    TEST_ASSERT_TRUE(parseDevCommand("!render error-image msg=\"HTTP 404 from NAS\" ssid=My Net", c));
    TEST_ASSERT_EQUAL(2, (int)c.params.size());
    TEST_ASSERT_EQUAL_STRING("msg", c.params[0].first.c_str());
    TEST_ASSERT_EQUAL_STRING("HTTP 404 from NAS", c.params[0].second.c_str());
    // unquoted: value ends at the space, the rest is positional
    TEST_ASSERT_EQUAL_STRING("ssid", c.params[1].first.c_str());
    TEST_ASSERT_EQUAL_STRING("My", c.params[1].second.c_str());
    TEST_ASSERT_EQUAL(2, (int)c.positional.size());
    TEST_ASSERT_EQUAL_STRING("Net", c.positional[1].c_str());
}

void test_empty_value() {
    DevCommand c;
    TEST_ASSERT_TRUE(parseDevCommand("!render status ssid=", c));
    TEST_ASSERT_EQUAL(1, (int)c.params.size());
    TEST_ASSERT_EQUAL_STRING("ssid", c.params[0].first.c_str());
    TEST_ASSERT_EQUAL_STRING("", c.params[0].second.c_str());
}

void test_name_is_lowercased() {
    DevCommand c;
    TEST_ASSERT_TRUE(parseDevCommand("!STATUS", c));
    TEST_ASSERT_EQUAL_STRING("status", c.name.c_str());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_non_command_line_is_ignored);
    RUN_TEST(test_bare_command);
    RUN_TEST(test_trailing_cr_and_spaces_trimmed);
    RUN_TEST(test_positional_and_params);
    RUN_TEST(test_quoted_value_keeps_spaces);
    RUN_TEST(test_empty_value);
    RUN_TEST(test_name_is_lowercased);
    return UNITY_END();
}
