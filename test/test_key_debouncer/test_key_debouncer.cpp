#include <unity.h>
#include "key_debouncer.h"

void setUp() {}
void tearDown() {}

void test_press_needs_20ms_stability() {
    KeyDebouncer d;
    TEST_ASSERT_EQUAL_UINT16(0x0, d.update(0x1, 0));
    TEST_ASSERT_EQUAL_UINT16(0x0, d.update(0x1, 19));
    TEST_ASSERT_EQUAL_UINT16(0x1, d.update(0x1, 20));
    TEST_ASSERT_EQUAL_UINT16(0x1, d.stable());
}

void test_bounce_restarts_window() {
    KeyDebouncer d;
    d.update(1, 0);
    d.update(0, 5);
    d.update(1, 10);
    TEST_ASSERT_EQUAL_UINT16(0, d.update(1, 29));
    TEST_ASSERT_EQUAL_UINT16(1, d.update(1, 30));
}

void test_release_also_debounced() {
    KeyDebouncer d;
    d.update(1, 0);
    TEST_ASSERT_EQUAL_UINT16(1, d.update(1, 20));
    TEST_ASSERT_EQUAL_UINT16(1, d.update(0, 100));
    TEST_ASSERT_EQUAL_UINT16(0, d.update(0, 120));
}

void test_short_tap_sampled_every_30ms() {
    KeyDebouncer d;
    // Taste von t=0 bis t=49 gedrueckt, Abtastung alle 30 ms
    d.update(1, 0);
    TEST_ASSERT_EQUAL_UINT16(1, d.update(1, 30));
    d.update(0, 60);
    TEST_ASSERT_EQUAL_UINT16(0, d.update(0, 90));
}

void test_debounce_across_wrap() {
    KeyDebouncer d;
    d.update(1, 0xFFFFFFF0u);
    TEST_ASSERT_EQUAL_UINT16(1, d.update(1, 0x4));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_press_needs_20ms_stability);
    RUN_TEST(test_bounce_restarts_window);
    RUN_TEST(test_release_also_debounced);
    RUN_TEST(test_short_tap_sampled_every_30ms);
    RUN_TEST(test_debounce_across_wrap);
    return UNITY_END();
}
