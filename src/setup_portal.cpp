#include "setup_portal.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include "otpauth_parser.h"
#include "aegis_parser.h"
#include "account_store.h"
#include "portal_html.h"

namespace {

WebServer server(80);
std::vector<Account>* accs = nullptr;
const char* AP_PASS = "dial-setup";

String accountListHtml() {
    String h = "<ul>";
    for (size_t i = 0; i < accs->size(); i++) {
        h += "<li>" + String((*accs)[i].issuer.c_str()) + " (" +
             String((*accs)[i].label.c_str()) + ") <a href='/delete?i=" +
             String((int)i) + "'>loeschen</a></li>";
    }
    h += "</ul>";
    return h;
}

void sendRoot(const String& msg = "") {
    String page(PORTAL_HTML);
    String list = (msg.length() ? "<p><b>" + msg + "</b></p>" : String("")) + accountListHtml();
    page.replace("%LIST%", list);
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
    for (const auto& a : parsed) accs->push_back(a);
    storeSave(*accs);
    sendRoot(String((int)parsed.size()) + " Account(s) importiert");
}

void handleAegis() {
    std::vector<Account> parsed;
    int n = parseAegisExport(server.arg("json").c_str(), parsed);
    if (n < 0) {
        sendRoot("Keine gueltige unverschluesselte Aegis-Datei");
        return;
    }
    for (const auto& a : parsed) accs->push_back(a);
    storeSave(*accs);
    sendRoot(String(n) + " Account(s) aus Aegis importiert");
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
    WiFi.softAP("2fa-dial", AP_PASS);
    server.on("/", HTTP_GET, []() { sendRoot(); });
    server.on("/add", HTTP_POST, handleAdd);
    server.on("/aegis", HTTP_POST, handleAegis);
    server.on("/wifi", HTTP_POST, handleWifi);
    server.on("/delete", HTTP_GET, handleDelete);
    server.begin();
}

void portalLoop() { server.handleClient(); }

void portalStop() {
    server.stop();
    WiFi.softAPdisconnect(true);
}

const char* portalApPassword() { return AP_PASS; }
