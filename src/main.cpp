#include <M5Dial.h>
#include <vector>
#include "account.h"
#include "ui.h"

std::vector<Account> g_accounts;

void setup() {
    auto cfg = M5.config();
    M5Dial.begin(cfg, true, false);
    // Dummy-Accounts nur fuer die UI-Entwicklung; fliegen in Task 9 raus.
    g_accounts.push_back({"GitHub", "johannes@example.org",
                          "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ", 30, 6});
    g_accounts.push_back({"Amazon", "jerchen", "JBSWY3DPEHPK3PXP", 30, 6});
    uiInit();
}

void loop() {
    M5Dial.update();
    uiTick(g_accounts, true);  // true: echte Zeitpruefung kommt in Task 10
}
