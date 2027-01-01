#pragma once

struct WifiCredentialStore {
  static const char* getFilePath() { return "/.orbitink/wifi.json"; }
};
