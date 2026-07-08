#pragma once
#include <vector>
#include "account.h"

void portalStart(std::vector<Account>& accounts);
void portalLoop();
void portalStop();
const char* portalApPassword();
