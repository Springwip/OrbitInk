#pragma once
// ESP-IDF 6 (mbedTLS 4) moved this legacy module header under mbedtls/private/ and
// declares its functions only on request. They are still built into the framework.
// Only the S31 env puts compat/idf6 on its include path.
#ifndef MBEDTLS_DECLARE_PRIVATE_IDENTIFIERS
#define MBEDTLS_DECLARE_PRIVATE_IDENTIFIERS
#endif
#include <mbedtls/private/sha256.h>
