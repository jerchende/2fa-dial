#include <unity.h>
#include "key_leds.h"

void setUp() {}
void tearDown() {}

static void assertRgb(Rgb e, Rgb a) {
    TEST_ASSERT_EQUAL_UINT8(e.r, a.r);
    TEST_ASSERT_EQUAL_UINT8(e.g, a.g);
    TEST_ASSERT_EQUAL_UINT8(e.b, a.b);
}

void test_palette_white_and_wrap() {
    assertRgb({255, 255, 255}, paletteColor(0));
    assertRgb({255, 255, 255}, paletteColor(13));
    assertRgb({255, 0, 0}, paletteColor(1));
    assertRgb({0, 255, 0}, paletteColor(5));
    assertRgb({0, 0, 255}, paletteColor(9));
}

void test_state_levels() {
    Rgb base{200, 100, 0};
    assertRgb({0, 0, 0}, ledColor(LedState::Off, base, 0));
    assertRgb({50, 25, 0}, ledColor(LedState::Dim, base, 0));
    assertRgb(base, ledColor(LedState::Bright, base, 0));
}

void test_pulse_range_and_period() {
    Rgb base{255, 255, 255};
    int mn = 999, mx = -1;
    for (uint32_t t = 0; t < 600; t++) {
        int v = ledColor(LedState::Pulse, base, t).r;
        if (v < mn) mn = v;
        if (v > mx) mx = v;
        TEST_ASSERT_EQUAL_UINT8(v, ledColor(LedState::Pulse, base, t + 600).r);
    }
    TEST_ASSERT_EQUAL_INT(51, mn);    // 20 %
    TEST_ASSERT_EQUAL_INT(255, mx);   // 100 %
    // across the millis() wrap
    for (uint32_t t = 0xFFFFFF00u; t < 0xFFFFFF00u + 700u; t += 7) {
        assertRgb(ledColor(LedState::Pulse, base, t),
                  ledColor(LedState::Pulse, base, t + 600u));
    }
}

void test_limit_scales_only_when_needed() {
    Rgb k[9];
    for (auto& c : k) c = {255, 255, 255};
    limitCurrent(k, 120);
    uint32_t sum = 0;
    for (auto& c : k) sum += c.r + c.g + c.b;
    TEST_ASSERT_TRUE(sum * 12 / 255 <= 120);
    TEST_ASSERT_TRUE(k[0].r > 0);
    for (int i = 1; i < 9; i++) {
        TEST_ASSERT_EQUAL_UINT8(k[0].r, k[i].r);
        TEST_ASSERT_EQUAL_UINT8(k[0].g, k[i].g);
        TEST_ASSERT_EQUAL_UINT8(k[0].b, k[i].b);
    }
    Rgb one[9] = {};
    one[0] = {255, 0, 0};
    limitCurrent(one, 120);
    assertRgb({255, 0, 0}, one[0]);
}

void test_chain_order() {
    Rgb k[9] = {};
    k[5] = {1, 2, 3};
    Rgb chain[9];
    toChain(k, chain);
    assertRgb({1, 2, 3}, chain[3]);
}

void test_color_from_name() {
    const char* names[] = {"GitHub", "Google", "Amazon", "PayPal"};
    uint8_t c[4];
    for (int i = 0; i < 4; i++) {
        c[i] = colorFromName(names[i], "x");
        TEST_ASSERT_TRUE(c[i] >= 1 && c[i] <= 12);
    }
    TEST_ASSERT_EQUAL_UINT8(colorFromName("GitHub", ""), colorFromName("github", ""));
    TEST_ASSERT_EQUAL_UINT8(colorFromName("Zed", ""), colorFromName("", "zed"));
    TEST_ASSERT_EQUAL_UINT8(1, colorFromName("", ""));
    bool differ = false;
    for (int i = 1; i < 4; i++) differ = differ || c[i] != c[0];
    TEST_ASSERT_TRUE(differ);
}

void test_effective_color() {
    Account a;
    a.issuer = "GitHub";
    a.color = 3;
    TEST_ASSERT_EQUAL_UINT8(0, effectiveColor(0, a));
    TEST_ASSERT_EQUAL_UINT8(7, effectiveColor(7, a));
    TEST_ASSERT_EQUAL_UINT8(3, effectiveColor(kColorAuto, a));
    TEST_ASSERT_EQUAL_UINT8(3, effectiveColor(13, a));
    a.color = 0;
    TEST_ASSERT_EQUAL_UINT8(colorFromName("GitHub", ""), effectiveColor(kColorAuto, a));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_palette_white_and_wrap);
    RUN_TEST(test_state_levels);
    RUN_TEST(test_pulse_range_and_period);
    RUN_TEST(test_limit_scales_only_when_needed);
    RUN_TEST(test_chain_order);
    RUN_TEST(test_color_from_name);
    RUN_TEST(test_effective_color);
    return UNITY_END();
}
