#pragma once

#include <string>

// A finer explanation of a failed network request than the transport's own error (the
// device's https client reports a bare -1), for the error messages of the sync libraries.
// The application installs it once at boot (src/network/ServerTrust.cpp explains a refused
// server certificate); without one, or when it has nothing to say, callers keep their message.
namespace network_error_hint {

using Explain = std::string (*)();

inline Explain& explainer() {
  static Explain installed = nullptr;
  return installed;
}

inline void install(Explain function) { explainer() = function; }

// Empty when there is nothing finer to say.
inline std::string explain() {
  const Explain function = explainer();
  return function ? function() : std::string();
}

}  // namespace network_error_hint
