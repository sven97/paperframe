#include <unity.h>
#include "logic/ring_log.h"

void setUp() {}
void tearDown() {}

static void put(RingLog &log, const char *s) {
    log.append((const uint8_t *)s, strlen(s));
}

void test_total_counts_every_byte_ever_appended() {
    RingLog log(4);
    TEST_ASSERT_EQUAL_UINT64(0, log.total());
    put(log, "abc");
    put(log, "defgh");
    TEST_ASSERT_EQUAL_UINT64(8, log.total());
}

void test_since_zero_before_wrap_is_everything() {
    RingLog log(8);
    put(log, "abc");
    bool truncated = true;
    TEST_ASSERT_EQUAL_STRING("abc", log.since(0, truncated).c_str());
    TEST_ASSERT_FALSE(truncated);
}

void test_since_returns_only_new_bytes() {
    RingLog log(8);
    put(log, "abc");
    uint64_t mark = log.total();
    put(log, "de");
    bool truncated = true;
    TEST_ASSERT_EQUAL_STRING("de", log.since(mark, truncated).c_str());
    TEST_ASSERT_FALSE(truncated);
}

void test_since_across_wrap() {
    RingLog log(4);
    put(log, "abc");   // total 3
    put(log, "defg");  // total 7, buffer holds "defg"
    bool truncated = true;
    TEST_ASSERT_EQUAL_STRING("efg", log.since(4, truncated).c_str());
    TEST_ASSERT_FALSE(truncated);
}

void test_since_older_than_buffer_is_truncated() {
    RingLog log(4);
    put(log, "abcdefgh"); // buffer holds "efgh", oldest retained offset 4
    bool truncated = false;
    TEST_ASSERT_EQUAL_STRING("efgh", log.since(1, truncated).c_str());
    TEST_ASSERT_TRUE(truncated);
}

void test_since_at_or_past_end_is_empty() {
    RingLog log(4);
    put(log, "ab");
    bool truncated = true;
    TEST_ASSERT_EQUAL_STRING("", log.since(2, truncated).c_str());
    TEST_ASSERT_FALSE(truncated);
    TEST_ASSERT_EQUAL_STRING("", log.since(99, truncated).c_str());
    TEST_ASSERT_FALSE(truncated);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_total_counts_every_byte_ever_appended);
    RUN_TEST(test_since_zero_before_wrap_is_everything);
    RUN_TEST(test_since_returns_only_new_bytes);
    RUN_TEST(test_since_across_wrap);
    RUN_TEST(test_since_older_than_buffer_is_truncated);
    RUN_TEST(test_since_at_or_past_end_is_empty);
    return UNITY_END();
}
