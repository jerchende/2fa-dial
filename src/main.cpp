#include <M5Dial.h>
#include <WiFi.h>
#include <vector>
#include "account.h"
#include "account_store.h"
#include "time_service.h"
#include "setup_portal.h"
#include "ui.h"

std::vector<Account> g_accounts;
bool g_inSetup = false;

void setup() {
    auto cfg = M5.config();
    M5Dial.begin(cfg, true, false);
    storeLoad(g_accounts);  // leer/fehlend ist ok -> "Keine Accounts"-Schirm
    timeInit();
    uiInit();
}

void loop() {
    M5Dial.update();
    timeLoop();
    if (g_inSetup) portalLoop();
    UiAction act = uiTick(g_accounts, timeValid());
    if (act == UiAction::EnterSetup) {
        portalStart(g_accounts);
        g_inSetup = true;
        uiShowSetupScreen("2fa-dial", portalApPassword(),
                          WiFi.softAPIP().toString().c_str());
    } else if (act == UiAction::LeaveSetup) {
        portalStop();
        g_inSetup = false;
        timeInit();  // uebernimmt ggf. neue WLAN-Zugangsdaten
    }
}
