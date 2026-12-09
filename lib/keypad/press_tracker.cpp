#include "press_tracker.h"

namespace {
constexpr uint16_t kKeyBits = 0x01FF;  // Tasten 1..9
}

KeyEvent PressTracker::update(uint16_t stableMask, uint32_t nowMs) {
    const uint16_t mask = stableMask & kKeyBits;
    KeyEvent ev;

    if (active == 0) {
        if (mask == 0) {
            locked = false;
        } else if (!locked) {
            int bit = 0;
            while (!(mask & (1u << bit))) ++bit;
            active = bit + 1;
            startMs = nowMs;
            holdSent = false;
            assignSent = false;
        }
        return ev;
    }

    if (!(mask & (1u << (active - 1)))) {
        if (!assignSent) {
            ev.type = KeyEventType::Tap;
            ev.key = active;
        }
        active = 0;
        locked = true;
        return ev;
    }

    const uint32_t held = nowMs - startMs;
    if (!holdSent && held >= kHoldStartMs) {
        holdSent = true;
        ev.type = KeyEventType::HoldStart;
        ev.key = active;
    } else if (holdSent && !assignSent && held >= kAssignMs) {
        assignSent = true;
        ev.type = KeyEventType::Assign;
        ev.key = active;
    }
    return ev;
}

void PressTracker::reset() {
    active = 0;
    startMs = 0;
    holdSent = false;
    assignSent = false;
    locked = false;
}
