#pragma once

#include <string>

namespace copyprotection {

// True for a book this firmware cannot read: its META-INF/encryption.xml lists AES content
// (ADEPT, LCP), or cannot be read at all. A manifest that only obfuscates fonts does not count.
bool refuses(const std::string& epubPath);

}  // namespace copyprotection
