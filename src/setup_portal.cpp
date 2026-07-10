#include "setup_portal.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <esp_random.h>
#include "otpauth_parser.h"
#include "account_merge.h"
#include "account_store.h"
#include "ap_password.h"
#include "portal_html.h"
#include "portal_hint.h"

namespace {

WebServer server(80);
DNSServer dnsServer;
std::vector<Account>* accs = nullptr;
std::string apPass;  // je Setup-Sitzung neu erzeugt

String accountListHtml() {
    if (accs->empty())
        return "<div class=empty>Noch keine Konten &ndash; unten otpauth-URIs "
               "einf&uuml;gen oder einen Aegis-Export importieren.</div>";
    String h;
    for (size_t i = 0; i < accs->size(); i++) {
        String issuer = String((*accs)[i].issuer.c_str());
        String initial = issuer.length() ? issuer.substring(0, 1) : String("?");
        initial.toUpperCase();
        h += "<div class=row><div class=av>" + initial +
             "</div><div class=meta><div class=iss>" + issuer +
             "</div><div class=acc>" + String((*accs)[i].label.c_str()) +
             "</div></div><a class=del href='/delete?i=" + String((int)i) +
             "'>L&ouml;schen</a></div>";
    }
    return h;
}

void sendRoot(const String& msg = "") {
    String page(PORTAL_HTML);
    page.replace("%MSG%", msg.length() ? "<div class=flash>" + msg + "</div>" : String(""));
    page.replace("%COUNT%", String((int)accs->size()) + " auf dem Ger&auml;t");
    page.replace("%LIST%", accountListHtml());
    server.send(200, "text/html", page);
}

void handleAdd() {
    String uris = server.arg("uris");
    std::vector<Account> parsed;
    int lineNo = 0;
    int start = 0;
    while (start < (int)uris.length()) {
        int nl = uris.indexOf('\n', start);
        String u = (nl < 0) ? uris.substring(start) : uris.substring(start, nl);
        start = (nl < 0) ? uris.length() : nl + 1;
        u.trim();
        lineNo++;
        if (!u.length()) continue;
        Account a;
        if (!parseOtpauthUri(u.c_str(), a)) {
            sendRoot("Zeile " + String(lineNo) + " ungueltig - nichts importiert");
            return;  // atomar: bei Fehler wird gar nichts uebernommen
        }
        parsed.push_back(a);
    }
    MergeStats st = mergeAccounts(*accs, parsed);
    if (st.added + st.updated > 0) storeSave(*accs);  // unveraendert: Flash schonen
    sendRoot(String(st.added) + " neu, " + String(st.updated) +
             " aktualisiert, " + String(st.unchanged) + " unveraendert");
}

void handleWifi() {
    Preferences p;
    p.begin("2fadial", false);
    p.putString("ssid", server.arg("ssid"));
    p.putString("pass", server.arg("pass"));
    p.end();
    sendRoot("WLAN gespeichert - wird beim Verlassen des Setups uebernommen");
}

void handleDelete() {
    int i = server.arg("i").toInt();
    if (i >= 0 && i < (int)accs->size()) {
        accs->erase(accs->begin() + i);
        storeSave(*accs);
    }
    server.sendHeader("Location", "/");
    server.send(303);
}

}  // namespace

void portalStart(std::vector<Account>& accounts) {
    accs = &accounts;
    WiFi.mode(WIFI_AP);
    uint8_t rnd[8];  // 8 Bytes -> 8 Zeichen: WPA2-PSK-Minimum, nicht kleiner waehlen
    esp_fill_random(rnd, sizeof(rnd));
    apPass = apPasswordFromBytes(rnd, sizeof(rnd));
    WiFi.softAP("2fa-dial", apPass.c_str());
    // Captive Portal: alle DNS-Anfragen auf die AP-IP biegen, damit die
    // Captive-Erkennung des Handys (laeuft immer ueber HTTP) beim Beitritt greift.
    dnsServer.start(53, "*", WiFi.softAPIP());
    server.on("/", HTTP_GET, []() { sendRoot(); });
    server.on("/add", HTTP_POST, handleAdd);
    server.on("/wifi", HTTP_POST, handleWifi);
    server.on("/delete", HTTP_GET, handleDelete);
    // Unbekannte Pfade (Captive-Checks wie /generate_204, /hotspot-detect.html):
    // schlanke Hinweisseite ausliefern -> im Captive-Sheet erscheint der Hinweis,
    // die IP im richtigen Browser zu oeffnen (das Sheet kann z. B. keine
    // Datei-Uploads). Das volle Setup-Formular liegt an "/".
    server.onNotFound([]() { server.send(200, "text/html", SETUP_HINT_HTML); });
    server.begin();
}

void portalLoop() {
    dnsServer.processNextRequest();
    server.handleClient();
}

void portalStop() {
    dnsServer.stop();
    server.stop();
    WiFi.softAPdisconnect(true);
}

const char* portalApPassword() { return apPass.c_str(); }
