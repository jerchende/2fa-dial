#include <unity.h>
#include "press_tracker.h"

void setUp() {}
void tearDown() {}

void test_tap_on_release() {
    PressTracker p;
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x1, 0).type);
    KeyEvent e = p.update(0x0, 100);
    TEST_ASSERT_EQUAL(KeyEventType::Tap, e.type);
    TEST_ASSERT_EQUAL_INT(1, e.key);
}

void test_holdstart_then_tap_if_released_before_1s() {
    PressTracker p;
    p.update(0x10, 0);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x10, 299).type);
    KeyEvent e = p.update(0x10, 300);
    TEST_ASSERT_EQUAL(KeyEventType::HoldStart, e.type);
    TEST_ASSERT_EQUAL_INT(5, e.key);
    e = p.update(0x0, 600);
    TEST_ASSERT_EQUAL(KeyEventType::Tap, e.type);
    TEST_ASSERT_EQUAL_INT(5, e.key);
}

void test_assign_once_and_no_tap_after() {
    PressTracker p;
    p.update(0x100, 0);
    TEST_ASSERT_EQUAL(KeyEventType::HoldStart, p.update(0x100, 300).type);
    KeyEvent e = p.update(0x100, 1000);
    TEST_ASSERT_EQUAL(KeyEventType::Assign, e.type);
    TEST_ASSERT_EQUAL_INT(9, e.key);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x100, 1500).type);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x0, 2000).type);
}

void test_both_due_in_one_call_holdstart_first() {
    PressTracker p;
    p.update(0x1, 0);
    TEST_ASSERT_EQUAL(KeyEventType::HoldStart, p.update(0x1, 1200).type);
    TEST_ASSERT_EQUAL(KeyEventType::Assign, p.update(0x1, 1230).type);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x1, 1260).type);
}

void test_second_key_ignored_until_all_released() {
    PressTracker p;
    p.update(0x1, 0);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x3, 50).type);
    KeyEvent e = p.update(0x2, 100);
    TEST_ASSERT_EQUAL(KeyEventType::Tap, e.type);
    TEST_ASSERT_EQUAL_INT(1, e.key);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x2, 150).type);
    TEST_ASSERT_EQUAL_INT(0, p.activeKey());
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x0, 200).type);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x2, 250).type);
    TEST_ASSERT_EQUAL_INT(2, p.activeKey());
}

void test_simultaneous_press_lowest_wins() {
    PressTracker p;
    p.update(0x6, 0);
    KeyEvent e = p.update(0x0, 80);
    TEST_ASSERT_EQUAL(KeyEventType::Tap, e.type);
    TEST_ASSERT_EQUAL_INT(2, e.key);
}

void test_reset_during_hold_no_assign() {
    PressTracker p;
    p.update(0x1, 0);
    TEST_ASSERT_EQUAL(KeyEventType::HoldStart, p.update(0x1, 500).type);
    p.reset();
    TEST_ASSERT_EQUAL_INT(0, p.activeKey());
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x1, 1200).type);
    TEST_ASSERT_EQUAL(KeyEventType::HoldStart, p.update(0x1, 1500).type);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x1, 2199).type);
    TEST_ASSERT_EQUAL(KeyEventType::Assign, p.update(0x1, 2200).type);
}

void test_hold_across_millis_wrap() {
    PressTracker p;
    const uint32_t t0 = 0xFFFFFF00u;
    p.update(0x1, t0);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x1, t0 + 299).type);
    TEST_ASSERT_EQUAL(KeyEventType::HoldStart, p.update(0x1, t0 + 300).type);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x1, t0 + 999).type);
    KeyEvent e = p.update(0x1, t0 + 1000);
    TEST_ASSERT_EQUAL(KeyEventType::Assign, e.type);
    TEST_ASSERT_EQUAL_INT(1, e.key);
}

void test_bits_above_8_ignored() {
    PressTracker p;
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0xFE00, 0).type);
    TEST_ASSERT_EQUAL_INT(0, p.activeKey());
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0xFE00, 500).type);
    TEST_ASSERT_EQUAL(KeyEventType::None, p.update(0x0, 600).type);
}

void test_heldMs_and_activeKey() {
    PressTracker p;
    TEST_ASSERT_EQUAL_UINT32(0, p.heldMs(50));
    p.update(0x4, 100);
    TEST_ASSERT_EQUAL_INT(3, p.activeKey());
    TEST_ASSERT_EQUAL_UINT32(300, p.heldMs(400));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_tap_on_release);
    RUN_TEST(test_holdstart_then_tap_if_released_before_1s);
    RUN_TEST(test_assign_once_and_no_tap_after);
    RUN_TEST(test_both_due_in_one_call_holdstart_first);
    RUN_TEST(test_second_key_ignored_until_all_released);
    RUN_TEST(test_simultaneous_press_lowest_wins);
    RUN_TEST(test_reset_during_hold_no_assign);
    RUN_TEST(test_hold_across_millis_wrap);
    RUN_TEST(test_bits_above_8_ignored);
    RUN_TEST(test_heldMs_and_activeKey);
    return UNITY_END();
}
