#include <M5Dial.h>
#include <vector>
#include "account.h"
#include "account_store.h"
#include "ui.h"

std::vector<Account> g_accounts;

void setup() {
    auto cfg = M5.config();
    M5Dial.begin(cfg, true, false);
    storeLoad(g_accounts);  // leer/fehlend ist ok -> "Keine Accounts"-Schirm
    uiInit();
}

void loop() {
    M5Dial.update();
    uiTick(g_accounts, true);  // true: echte Zeitpruefung kommt in Task 10
}
