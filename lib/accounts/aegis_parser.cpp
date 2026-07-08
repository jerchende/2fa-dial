#include "aegis_parser.h"
#include "base32.h"
#include <ArduinoJson.h>

int parseAegisExport(const std::string& json, std::vector<Account>& out) {
    JsonDocument doc;
    if (deserializeJson(doc, json)) return -1;
    JsonArray entries = doc["db"]["entries"].as<JsonArray>();
    if (entries.isNull()) return -1;  // verschluesselter Export: "db" ist ein String
    int n = 0;
    for (JsonObject e : entries) {
        if (std::string(e["type"] | "") != "totp") continue;
        if (std::string(e["info"]["algo"] | "SHA1") != "SHA1") continue;
        Account a;
        a.issuer = e["issuer"] | "";
        a.label  = e["name"] | "";
        a.secret = e["info"]["secret"] | "";
        a.period = e["info"]["period"] | 30;
        a.digits = e["info"]["digits"] | 6;
        std::vector<uint8_t> tmp;
        if (a.secret.empty() || !base32Decode(a.secret, tmp) || tmp.empty()) continue;
        if (a.period == 0) a.period = 30;
        if (a.digits < 6 || a.digits > 8) a.digits = 6;
        out.push_back(a);
        n++;
    }
    return n;
}
