#pragma once
#include <vector>
#include "account.h"

enum class UiAction { None, EnterSetup, LeaveSetup };

void uiInit();
UiAction uiTick(const std::vector<Account>& accounts, bool timeValid);
void uiShowSetupScreen(const char* ssid, const char* pass, const char* ip);
