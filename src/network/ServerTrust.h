#pragma once

// Server certificate verification for every https request of the device (beta.3 n° 2).
//
// begin() sets SecureClient's default trust: the public roots ESP-IDF links into the
// firmware (lib/TlsTrust), the roots that past connections needed (kept across deep sleep),
// and the extra roots found at boot in ORBITINK_CERTS_DIR on the SD card, for a server with
// a private certificate authority (a self-hosted BookOrbit). There is no way to turn
// verification off.

#include <I18n.h>
#include <StoragePaths.h>

#include <string>

namespace server_trust {

// Once at boot, after the SD card is mounted and the data folder migrated.
void begin();

// Number of certificates read from ORBITINK_CERTS_DIR at boot.
int extraRootCount();

// Why the latest https connection failed, when its server certificate was refused.
enum class Refusal { None, UnknownAuthority, OtherHost, Expired, ClockNotSet, Other };
Refusal latestRefusal();

// The message for a refused certificate, empty for Refusal::None.
std::string refusalMessage(Refusal refusal);

}  // namespace server_trust
