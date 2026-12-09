#include "account_store.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

static const char* ACCOUNTS_PATH = "/accounts.json";

bool storeLoad(std::vector<Account>& out) {
    out.clear();
    if (!LittleFS.begin(true)) return false;  // true: beim ersten Mal formatieren
    File f = LittleFS.open(ACCOUNTS_PATH, "r");
    if (!f) return false;
    JsonDocument doc;
    auto err = deserializeJson(doc, f);
    f.close();
    if (err) return false;
    for (JsonObject o : doc["accounts"].as<JsonArray>()) {
        Account a;
        a.issuer = o["issuer"] | "";
        a.label  = o["label"] | "";
        a.secret = o["secret"] | "";
        a.period = o["period"] | 30;
        a.digits = o["digits"] | 6;
        int c = o["color"] | 0;
        a.color = (c >= 1 && c <= 12) ? (uint8_t)c : 0;
        if (!a.secret.empty()) out.push_back(a);
    }
    return true;
}

bool storeSave(const std::vector<Account>& list) {
    JsonDocument doc;
    JsonArray arr = doc["accounts"].to<JsonArray>();
    for (const auto& a : list) {
        JsonObject o = arr.add<JsonObject>();
        o["issuer"] = a.issuer;
        o["label"]  = a.label;
        o["secret"] = a.secret;
        o["period"] = a.period;
        o["digits"] = a.digits;
        o["color"] = a.color;
    }
    File f = LittleFS.open(ACCOUNTS_PATH, "w");
    if (!f) return false;
    serializeJson(doc, f);
    f.close();
    return true;
}
