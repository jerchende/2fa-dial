#include "key_binding.h"
#include "base32.h"
#include "sha1.h"

namespace {

constexpr char kSep = '\x1f';

std::string hashSecret(const std::string& secret) {
    std::vector<uint8_t> bytes;
    if (!base32Decode(secret, bytes) || bytes.empty()) return "";
    uint8_t digest[20];
    sha1(bytes.data(), bytes.size(), digest);
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (int i = 0; i < 8; i++) {
        out += hex[digest[i] >> 4];
        out += hex[digest[i] & 0x0F];
    }
    return out;
}

}  // namespace

KeyBinding makeBinding(const Account& a) {
    KeyBinding b;
    b.secretHash = hashSecret(a.secret);
    b.issuer = a.issuer;
    b.label = a.label;
    return b;
}

int resolveBinding(const KeyBinding& b, const std::vector<Account>& accounts) {
    if (b.empty()) return -1;
    if (!b.secretHash.empty()) {
        for (size_t i = 0; i < accounts.size(); i++)
            if (hashSecret(accounts[i].secret) == b.secretHash) return (int)i;
    }
    if (b.issuer.empty() && b.label.empty()) return -1;
    for (size_t i = 0; i < accounts.size(); i++)
        if (accounts[i].issuer == b.issuer && accounts[i].label == b.label) return (int)i;
    return -1;
}

std::string serializeBinding(const KeyBinding& b) {
    return b.secretHash + kSep + b.issuer + kSep + b.label;
}

bool parseBinding(const std::string& s, KeyBinding& out) {
    size_t p1 = s.find(kSep);
    if (p1 == std::string::npos) return false;
    size_t p2 = s.find(kSep, p1 + 1);
    if (p2 == std::string::npos) return false;
    if (s.find(kSep, p2 + 1) != std::string::npos) return false;
    out.secretHash = s.substr(0, p1);
    out.issuer = s.substr(p1 + 1, p2 - p1 - 1);
    out.label = s.substr(p2 + 1);
    return true;
}

std::string gridLabel(const Account& a) {
    const std::string& src = !a.issuer.empty() ? a.issuer : a.label;
    if (src.empty()) return "?";
    return src.substr(0, 4);
}
