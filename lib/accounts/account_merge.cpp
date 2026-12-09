#include "account_merge.h"
#include "base32.h"

namespace {

bool sameSecret(const Account& a, const Account& b) {
    std::vector<uint8_t> da, db;
    if (!base32Decode(a.secret, da) || !base32Decode(b.secret, db)) return false;
    return !da.empty() && da == db;
}

bool sameName(const Account& inc, const Account& ex) {
    if (inc.issuer.empty() && inc.label.empty()) return false;
    return inc.issuer == ex.issuer && inc.label == ex.label;
}

bool sameFields(const Account& a, const Account& b) {
    return a.issuer == b.issuer && a.label == b.label &&
           a.secret == b.secret && a.period == b.period && a.digits == b.digits;
}

// Farbe 0 im Import bedeutet "unbekannt" und zaehlt nicht.
bool sameColor(const Account& inc, const Account& ex) {
    return inc.color == 0 || inc.color == ex.color;
}

}  // namespace

MergeStats mergeAccounts(std::vector<Account>& existing,
                         const std::vector<Account>& incoming) {
    MergeStats s;
    for (const auto& inc : incoming) {
        Account* hit = nullptr;
        for (auto& ex : existing)
            if (sameSecret(inc, ex)) { hit = &ex; break; }
        if (!hit)
            for (auto& ex : existing)
                if (sameName(inc, ex)) { hit = &ex; break; }
        if (!hit) {
            existing.push_back(inc);
            s.added++;
        } else if (sameFields(*hit, inc) && sameColor(inc, *hit)) {
            s.unchanged++;
        } else {
            const uint8_t keep = (inc.color == 0) ? hit->color : inc.color;
            *hit = inc;
            hit->color = keep;
            s.updated++;
        }
    }
    return s;
}
