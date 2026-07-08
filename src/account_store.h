#pragma once
#include <vector>
#include "account.h"

bool storeLoad(std::vector<Account>& out);
bool storeSave(const std::vector<Account>& list);
