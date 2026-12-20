#pragma once
#include <string>
struct BookOrbitCredentialStore {
  std::string serverUrl = "https://bookorbit.example";
  std::string downloadFolder = "/BookOrbit";
  bool credentials = true;
  bool hasCredentials() const { return credentials; }
  const std::string& getServerUrl() const { return serverUrl; }
  const std::string& getDownloadFolder() const { return downloadFolder; }
};
inline BookOrbitCredentialStore bookOrbitStore;
#define BOOKORBIT_STORE bookOrbitStore
