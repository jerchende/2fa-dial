#pragma once
#include <vector>
#include "account.h"

struct MergeStats {
    int added = 0;
    int updated = 0;
    int unchanged = 0;
};

// Mergt Import-Eintraege in die bestehende Liste statt sie anzuhaengen.
// Match je Eintrag: 1. dekodierte Secret-Bytes, 2. exakter Issuer+Label-
// Vergleich (entfaellt, wenn beide leer). Treffer ersetzen den Bestands-
// eintrag an Ort und Stelle ("Aegis ist Master"), sonst wird angehaengt.
// Bestands-Duplikate werden nicht bereinigt (erster Treffer gewinnt).
MergeStats mergeAccounts(std::vector<Account>& existing,
                         const std::vector<Account>& incoming);
