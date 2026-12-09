#pragma once
#include <cstdint>

// Entprellt eine 16-Bit-Tastenmaske. Die stabile Maske uebernimmt den
// Rohwert erst, wenn dieser seit kDebounceMs unveraendert ist. Rechnet nur
// mit unsigned Zeitdifferenzen (millis()-Ueberlauf-sicher).
class KeyDebouncer {
public:
    static constexpr uint32_t kDebounceMs = 20;

    uint16_t update(uint16_t raw, uint32_t nowMs) {
        if (raw != lastRaw) {
            lastRaw = raw;
            lastChangeMs = nowMs;
        } else if (nowMs - lastChangeMs >= kDebounceMs) {
            stableMask = raw;
        }
        return stableMask;
    }
    uint16_t stable() const { return stableMask; }

private:
    uint16_t lastRaw = 0;
    uint32_t lastChangeMs = 0;
    uint16_t stableMask = 0;
};
