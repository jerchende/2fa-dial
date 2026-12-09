#include <unity.h>
#include "expander_config.h"

void setUp() {}
void tearDown() {}

void test_intakte_konfiguration() {
    TEST_ASSERT_FALSE(expanderConfigLost(kExpanderInputs, kExpanderInputs));
}

void test_nach_reset_ist_gppu_null() {
    TEST_ASSERT_TRUE(expanderConfigLost(0x00, 0x00));
}

void test_ein_port_verloren_genuegt() {
    TEST_ASSERT_TRUE(expanderConfigLost(0x00, kExpanderInputs));
    TEST_ASSERT_TRUE(expanderConfigLost(kExpanderInputs, 0x00));
}

void test_abweichung_in_einem_bit_zaehlt() {
    TEST_ASSERT_TRUE(expanderConfigLost(0x7E, kExpanderInputs));
    TEST_ASSERT_TRUE(expanderConfigLost(kExpanderInputs, 0xFF));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_intakte_konfiguration);
    RUN_TEST(test_nach_reset_ist_gppu_null);
    RUN_TEST(test_ein_port_verloren_genuegt);
    RUN_TEST(test_abweichung_in_einem_bit_zaehlt);
    return UNITY_END();
}
