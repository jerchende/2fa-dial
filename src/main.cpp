#include <M5Dial.h>
#include <vector>
#include "account.h"
#include "account_store.h"
#include "time_service.h"
#include "ui.h"

std::vector<Account> g_accounts;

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
    uiTick(g_accounts, timeValid());
}
