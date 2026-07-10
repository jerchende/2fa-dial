#pragma once
#include <string>
#include "account.h"

// otpauth://totp/... -- false bei anderem Typ, fehlendem/ungueltigem Secret
// oder algorithm != SHA1.
bool parseOtpauthUri(const std::string& uri, Account& out);
