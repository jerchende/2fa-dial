#include <unity.h>
#include "easing.h"

void setUp() {}
void tearDown() {}

void test_randwerte() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, easeOutCubic(0.0f));
    TEST_ASSERT_EQUAL_FLOAT(1.0f, easeOutCubic(1.0f));
}

void test_klemmen_ausserhalb_0_1() {
    TEST_ASSERT_EQUAL_FLOAT(0.0f, easeOutCubic(-0.5f));
    TEST_ASSERT_EQUAL_FLOAT(1.0f, easeOutCubic(1.5f));
}

void test_monoton_und_ease_out() {
    float prev = 0.0f;
    for (int i = 1; i <= 10; i++) {
        float p = easeOutCubic(i / 10.0f);
        TEST_ASSERT(p > prev);
        prev = p;
    }
    // Ease-Out: bei halber Zeit ist schon mehr als der halbe Weg geschafft
    TEST_ASSERT(easeOutCubic(0.5f) > 0.5f);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_randwerte);
    RUN_TEST(test_klemmen_ausserhalb_0_1);
    RUN_TEST(test_monoton_und_ease_out);
    return UNITY_END();
}
