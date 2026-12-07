#include <unity.h>
#include "logic/crc32.h"
#include <cstring>

void setUp() {}
void tearDown() {}

void test_check_value() {
    const char *s = "123456789";
    TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, crc32Update(0, (const uint8_t *)s, strlen(s)));
}

void test_empty_is_zero() {
    TEST_ASSERT_EQUAL_HEX32(0u, crc32Update(0, nullptr, 0));
}

void test_incremental_equals_one_shot() {
    const char *s = "123456789";
    uint32_t c = crc32Update(0, (const uint8_t *)s, 4);
    c = crc32Update(c, (const uint8_t *)s + 4, 5);
    TEST_ASSERT_EQUAL_HEX32(0xCBF43926u, c);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_check_value);
    RUN_TEST(test_empty_is_zero);
    RUN_TEST(test_incremental_equals_one_shot);
    return UNITY_END();
}
