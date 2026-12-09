#include <unity.h>
#include <vector>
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
    // across the millis() wrap (counter loop: 0xFFFFFF00u + 700u would wrap)
    for (uint32_t i = 0; i < 700; i += 7) {
        uint32_t t = 0xFFFFFF00u + i;
        assertRgb(ledColor(LedState::Pulse, base, t),
                  ledColor(LedState::Pulse, base, t + 600u));
    }
    // continuity at the wrap: neighbouring milliseconds differ by one step
    int a = ledColor(LedState::Pulse, base, 0xFFFFFFFFu).r;
    int b = ledColor(LedState::Pulse, base, 0u).r;
    TEST_ASSERT_TRUE(a - b <= 4 && b - a <= 4);  // percent steps floor to <= 3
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

static Account acct(const char* issuer, uint8_t color) {
    Account a;
    a.issuer = issuer;
    a.color = color;
    return a;
}

struct Frame {
    std::vector<Account> accts;
    int keyAcct[9];
    uint8_t keyColor[9];
    Rgb out[9];
    Frame() {
        accts = {acct("A", 1), acct("B", 5), acct("C", 9)};  // red, green, blue
        for (int i = 0; i < 9; i++) { keyAcct[i] = -1; keyColor[i] = kColorAuto; }
    }
    void run(int cur, int held, int ring, bool dimmed, uint32_t now = 0) {
        keyLedFrame(keyAcct, accts, cur, held, ring, keyColor, dimmed, now, out);
    }
};

void test_frame_free_dim_bright() {
    Frame f;
    f.keyAcct[0] = 0;  // key 1 -> A (shown)
    f.keyAcct[1] = 1;  // key 2 -> B
    f.run(0, 0, 0, false);
    assertRgb({255, 0, 0}, f.out[0]);   // bright
    assertRgb({0, 63, 0}, f.out[1]);    // dim: 25 % of green
    assertRgb({0, 0, 0}, f.out[2]);     // free
}

void test_frame_key_setting_overrides_account_colour() {
    Frame f;
    f.keyAcct[1] = 1;
    f.keyColor[1] = 9;  // blue
    f.run(1, 0, 0, false);
    assertRgb({0, 0, 255}, f.out[1]);
}

void test_frame_held_pulses() {
    Frame f;
    f.keyAcct[1] = 1;
    f.run(0, 2, 0, false, 0);
    // pulse value is the ledColor pulse of the key's own colour
    assertRgb(ledColor(LedState::Pulse, {0, 255, 0}, 0), f.out[1]);
    // free held key pulses in the colour of the shown account
    Frame g;
    g.run(2, 4, 0, false, 150);
    assertRgb(ledColor(LedState::Pulse, {0, 0, 255}, 150), g.out[3]);
}

void test_frame_ring_key_bright_in_effective_colour() {
    Frame f;
    f.keyAcct[4] = 1;
    f.keyColor[4] = 1;  // red overrides account green
    f.run(0, 0, 5, false);
    assertRgb({255, 0, 0}, f.out[4]);
    f.keyColor[4] = kColorAuto;
    f.run(0, 0, 5, false);
    assertRgb({0, 255, 0}, f.out[4]);
}

void test_frame_dimmed_halves() {
    Frame f;
    f.keyAcct[0] = 0;
    f.keyAcct[1] = 1;
    f.run(0, 0, 0, true);
    assertRgb({127, 0, 0}, f.out[0]);
    assertRgb({0, 31, 0}, f.out[1]);
}

void test_frame_out_of_range_index_is_free() {
    Frame f;
    f.keyAcct[0] = 7;    // account deleted meanwhile
    f.keyAcct[1] = -3;
    f.run(99, 0, 0, false);  // cur out of range too
    assertRgb({0, 0, 0}, f.out[0]);
    assertRgb({0, 0, 0}, f.out[1]);
    f.run(0, 1, 1, false, 0);  // held / ring on a key without account
    assertRgb(ledColor(LedState::Pulse, {255, 0, 0}, 0), f.out[0]);
    Frame e;
    e.accts.clear();
    e.keyAcct[0] = 0;
    e.run(0, 1, 0, false);
    for (int i = 0; i < 9; i++) assertRgb({0, 0, 0}, e.out[i]);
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
    RUN_TEST(test_frame_free_dim_bright);
    RUN_TEST(test_frame_key_setting_overrides_account_colour);
    RUN_TEST(test_frame_held_pulses);
    RUN_TEST(test_frame_ring_key_bright_in_effective_colour);
    RUN_TEST(test_frame_dimmed_halves);
    RUN_TEST(test_frame_out_of_range_index_is_free);
    return UNITY_END();
}
