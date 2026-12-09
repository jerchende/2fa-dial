#pragma once
#include <string>
#include <vector>
#include "account.h"

// Belegung einer Taste. Verweist nie per Index auf einen Account, sondern
// ueber Secret-Hash und Name, damit sie Re-Import, Umsortieren und Umbenennen
// uebersteht. Im Zweifel bleibt die Taste frei ("lieber frei als falsch").
struct KeyBinding {
    std::string secretHash;  // hex, erste 8 Bytes SHA1 der dekodierten Secret-Bytes; "" wenn nicht dekodierbar
    std::string issuer;
    std::string label;
    bool empty() const { return secretHash.empty() && issuer.empty() && label.empty(); }
};

KeyBinding makeBinding(const Account& a);

// 1. erster Account mit gleichem, nicht-leerem secretHash; 2. erster mit
// exakt gleichem Issuer UND Label (nicht wenn beide leer); sonst -1.
int resolveBinding(const KeyBinding& b, const std::vector<Account>& accounts);

std::string serializeBinding(const KeyBinding& b);         // Felder mit '\x1f' getrennt
bool parseBinding(const std::string& s, KeyBinding& out);  // false bei falscher Feldzahl

// Issuer, sonst Label, sonst "?"; max. 4 Bytes (ASCII-Annahme wie restliche UI).
std::string gridLabel(const Account& a);
