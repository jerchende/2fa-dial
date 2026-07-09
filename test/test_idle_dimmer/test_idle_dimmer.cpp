#include <unity.h>
#include "idle_dimmer.h"

void setUp() {}
void tearDown() {}

void test_bright_dim_off_progression() {
    IdleDimmer d;
    d.configure(30000, 1800000);  // 30 s dimmen, 30 min aus
    d.onActivity(1000);
    TEST_ASSERT(d.state(1000) == DimState::Bright);
    TEST_ASSERT(d.state(30999) == DimState::Bright);   // 29 999 ms idle
    TEST_ASSERT(d.state(31000) == DimState::Dim);      // exakt 30 s idle
    TEST_ASSERT(d.state(1800999) == DimState::Dim);    // 1 799 999 ms idle
    TEST_ASSERT(d.state(1801000) == DimState::Off);    // exakt 30 min idle
}

void test_activity_resets_timer() {
    IdleDimmer d;
    d.configure(30000, 60000);
    d.onActivity(0);
    TEST_ASSERT(d.state(40000) == DimState::Dim);
    d.onActivity(40000);                               // Reset aus Dim
    TEST_ASSERT(d.state(41000) == DimState::Bright);
    TEST_ASSERT(d.state(100000) == DimState::Off);
    d.onActivity(100000);                              // Reset aus Off
    TEST_ASSERT(d.state(100001) == DimState::Bright);
}

void test_nie_werte() {
    IdleDimmer d;
    d.configure(0, 60000);                             // nie dimmen, aus nach 60 s
    d.onActivity(0);
    TEST_ASSERT(d.state(59999) == DimState::Bright);
    TEST_ASSERT(d.state(60000) == DimState::Off);
    d.configure(30000, 0);                             // dimmen, nie aus
    d.onActivity(0);
    TEST_ASSERT(d.state(30000) == DimState::Dim);
    TEST_ASSERT(d.state(4000000000u) == DimState::Dim);
    d.configure(0, 0);                                 // beides nie -> immer Bright
    d.onActivity(0);
    TEST_ASSERT(d.state(4000000000u) == DimState::Bright);
}

void test_aus_kleinergleich_dim() {
    IdleDimmer d;
    d.configure(300000, 300000);                       // gleich: Off gewinnt
    d.onActivity(0);
    TEST_ASSERT(d.state(299999) == DimState::Bright);
    TEST_ASSERT(d.state(300000) == DimState::Off);
    d.configure(600000, 300000);                       // Aus < Dim: direkt Bright->Off
    d.onActivity(0);
    TEST_ASSERT(d.state(299999) == DimState::Bright);
    TEST_ASSERT(d.state(300000) == DimState::Off);
}

void test_millis_ueberlauf() {
    IdleDimmer d;
    d.configure(30000, 60000);
    d.onActivity(0xFFFFF000u);                         // 4096 ms vor dem Wrap
    TEST_ASSERT(d.state(1000) == DimState::Bright);    // idle = 5 096 ms ueber den Wrap
    TEST_ASSERT(d.state(30000) == DimState::Dim);      // idle = 34 096 ms
    TEST_ASSERT(d.state(60000) == DimState::Off);      // idle = 64 096 ms
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_bright_dim_off_progression);
    RUN_TEST(test_activity_resets_timer);
    RUN_TEST(test_nie_werte);
    RUN_TEST(test_aus_kleinergleich_dim);
    RUN_TEST(test_millis_ueberlauf);
    return UNITY_END();
}
