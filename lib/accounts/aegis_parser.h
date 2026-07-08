#pragma once
#include <string>
#include <vector>
#include "account.h"

// Unverschluesselter Aegis-Export (db.entries[]). Liefert die Anzahl
// uebernommener totp/SHA1-Eintraege; andere Typen werden uebersprungen.
// -1 wenn das JSON kein unverschluesselter Aegis-Export ist.
int parseAegisExport(const std::string& json, std::vector<Account>& out);
