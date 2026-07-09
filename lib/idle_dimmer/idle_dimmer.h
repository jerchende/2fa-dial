#pragma once
#include <cstdint>

enum class DimState { Bright, Dim, Off };

// Inaktivitaets-State-Machine fuers Display-Backlight. Rechnet nur mit
// unsigned Zeitdifferenzen, damit der millis()-Ueberlauf nach ~49 Tagen
// keine Fehlzustaende erzeugt. Timeout 0 bedeutet "nie".
class IdleDimmer {
public:
    void configure(uint32_t dimAfterMs, uint32_t offAfterMs) {
        dimMs = dimAfterMs;
        offMs = offAfterMs;
    }
    void onActivity(uint32_t nowMs) { lastActivity = nowMs; }
    DimState state(uint32_t nowMs) const {
        uint32_t idle = nowMs - lastActivity;  // wrap-sicher (unsigned)
        if (offMs != 0 && idle >= offMs) return DimState::Off;
        if (dimMs != 0 && idle >= dimMs) return DimState::Dim;
        return DimState::Bright;
    }

private:
    uint32_t dimMs = 30000;
    uint32_t offMs = 1800000;
    uint32_t lastActivity = 0;
};
