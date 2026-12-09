#pragma once
#include <cstdint>

enum class KeyEventType { None, Tap, HoldStart, Assign };

struct KeyEvent {
    KeyEventType type = KeyEventType::None;
    int key = 0;  // 1..9
};

// Wertet eine entprellte Tastenmaske (Bit i = Taste i+1) aus und liefert
// Tap, HoldStart und Assign. Nur die zuerst gedrueckte Taste zaehlt, bis alle
// Tasten los sind. Rechnet nur mit unsigned Zeitdifferenzen
// (millis()-Ueberlauf-sicher).
class PressTracker {
public:
    static constexpr uint32_t kHoldStartMs = 300;
    static constexpr uint32_t kAssignMs = 1000;

    KeyEvent update(uint16_t stableMask, uint32_t nowMs);  // max. 1 Ereignis
    void reset();                                          // alles vergessen
    int activeKey() const { return active; }               // 0 = keine
    uint32_t heldMs(uint32_t nowMs) const { return active ? nowMs - startMs : 0; }

private:
    int active = 0;
    uint32_t startMs = 0;
    bool holdSent = false;
    bool assignSent = false;
    bool locked = false;
};
