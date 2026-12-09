#include "otpauth_parser.h"
#include "base32.h"
#include <cstdlib>
#include <vector>

namespace {

std::string percentDecode(const std::string& s) {
    std::string r;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '%' && i + 2 < s.size()) {
            r += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
            i += 2;
        } else if (s[i] == '+') {
            r += ' ';
        } else {
            r += s[i];
        }
    }
    return r;
}

}  // namespace

bool parseOtpauthUri(const std::string& uri, Account& out) {
    const std::string prefix = "otpauth://totp/";
    if (uri.rfind(prefix, 0) != 0) return false;
    std::string rest = uri.substr(prefix.size());
    std::string labelPart = rest, query;
    auto q = rest.find('?');
    if (q != std::string::npos) {
        labelPart = rest.substr(0, q);
        query = rest.substr(q + 1);
    }
    labelPart = percentDecode(labelPart);
    Account a;
    auto colon = labelPart.find(':');
    if (colon != std::string::npos) {
        a.issuer = labelPart.substr(0, colon);
        a.label = labelPart.substr(colon + 1);
    } else {
        a.label = labelPart;
    }
    size_t pos = 0;
    while (pos < query.size()) {
        auto amp = query.find('&', pos);
        std::string kv = (amp == std::string::npos) ? query.substr(pos)
                                                    : query.substr(pos, amp - pos);
        pos = (amp == std::string::npos) ? query.size() : amp + 1;
        auto eq = kv.find('=');
        if (eq == std::string::npos) continue;
        std::string k = kv.substr(0, eq);
        std::string v = percentDecode(kv.substr(eq + 1));
        if (k == "secret") a.secret = v;
        else if (k == "issuer") a.issuer = v;
        else if (k == "period") a.period = atoi(v.c_str());
        else if (k == "digits") a.digits = atoi(v.c_str());
        else if (k == "color") {
            char* end = nullptr;
            long c = strtol(v.c_str(), &end, 10);
            a.color = (!v.empty() && *end == '\0' && c >= 1 && c <= 12) ? (uint8_t)c : 0;
        }
        else if (k == "algorithm" && v != "SHA1") return false;
    }
    std::vector<uint8_t> tmp;
    if (a.secret.empty() || !base32Decode(a.secret, tmp) || tmp.empty()) return false;
    if (a.period == 0) a.period = 30;
    if (a.digits < 6 || a.digits > 8) a.digits = 6;
    out = a;
    return true;
}
