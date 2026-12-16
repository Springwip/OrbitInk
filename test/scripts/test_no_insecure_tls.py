#!/usr/bin/env python3
"""beta.3 n° 2: the device never skips server certificate verification.

Every https request of the device goes through SecureNet, which verifies the server
against the default trust set at boot (src/network/ServerTrust.cpp), or through
esp_http_client with ESP-IDF's root bundle (the OTA). This check fails on:
- in src/ and lib/, outside a `#ifdef SIMULATOR` branch: a setInsecure( call, a VERIFY_NONE
  (wolfSSL or OpenSSL), skip_cert_common_name_check, or a file that fills an
  esp_http_client_config_t without crt_bundle_attach;
- in the SDK libraries platformio.ini links (lib_deps symlink://freeink-sdk/...), at the
  pinned commit, and in the lines our SDK patches add: a setInsecure( call or a VERIFY_NONE
  that is not inside an `if (_insecure)` (the explicit opt-out the app never calls),
  and any skip_cert_common_name_check.
It first checks itself on samples.
"""
import configparser
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CALL = re.compile(r"\bsetInsecure\s*\(|VERIFY_NONE\b|\bskip_cert_common_name_check\b")
SDK_DECLARATION = re.compile(r"\bvoid\s+(\w+::)?setInsecure\s*\(\s*\)")


def device_calls(text):
    """Line numbers of setInsecure( calls that the device build compiles."""
    stack = []  # per open #if: True while inside a simulator-only branch
    found = []
    for number, line in enumerate(text.splitlines(), 1):
        directive = line.strip()
        if directive.startswith("#if"):
            simulator = bool(re.match(r"#\s*ifdef\s+SIMULATOR\b|#\s*if\s+defined\s*\(\s*SIMULATOR\s*\)\s*$",
                                      directive))
            stack.append(simulator)
            continue
        if directive.startswith("#else") or directive.startswith("#elif"):
            if stack:
                stack[-1] = False  # the other branch of a simulator test is the device's
            continue
        if directive.startswith("#endif"):
            if stack:
                stack.pop()
            continue
        code = line.split("//", 1)[0]
        if CALL.search(code) and not any(stack):
            found.append(number)
    return found


def esp_http_without_bundle(text):
    """True when the file fills an esp_http_client_config_t but never sets crt_bundle_attach."""
    code = "\n".join(line.split("//", 1)[0] for line in text.splitlines())
    return "esp_http_client_config_t" in code and not re.search(r"\bcrt_bundle_attach\s*=", code)


def sdk_unguarded(lines):
    """Indexes (0-based) of SDK lines that skip verification outside `if (_insecure)`."""
    found = []
    for index, line in enumerate(lines):
        code = line.split("//", 1)[0]
        if not CALL.search(code) or SDK_DECLARATION.search(code):
            continue
        previous = lines[index - 1].split("//", 1)[0] if index else ""
        if "skip_cert_common_name_check" in code or not ("if (_insecure)" in code or "if (_insecure)" in previous):
            found.append(index)
    return found


def sdk_linked_libraries():
    config = configparser.ConfigParser(interpolation=None, strict=False)
    config.read(ROOT / "platformio.ini")
    deps = config.get("base", "lib_deps", fallback="")
    return sorted(set(re.findall(r"symlink://freeink-sdk/(libs/[\w/]+)", deps)))


def sdk_failures():
    failures = []
    libraries = sdk_linked_libraries()
    assert "libs/network/SecureNet" in libraries, "platformio.ini [base] lib_deps no longer links SecureNet"
    listing = subprocess.run(["git", "-C", str(ROOT / "freeink-sdk"), "ls-tree", "-r", "--name-only", "HEAD", "--",
                              *libraries], check=True, capture_output=True, text=True).stdout.split()
    for name in listing:
        if "/test/" in name or not name.endswith((".cpp", ".h", ".hpp", ".c")):
            continue
        text = subprocess.run(["git", "-C", str(ROOT / "freeink-sdk"), "show", f"HEAD:{name}"], check=True,
                              capture_output=True, text=True, errors="replace").stdout
        lines = text.splitlines()
        failures += [f"freeink-sdk/{name}:{i + 1}" for i in sdk_unguarded(lines)]
    for patch in sorted((ROOT / "patches/freeink-sdk").glob("*.patch")):
        lines = patch.read_text(errors="replace").splitlines()
        for index in sdk_unguarded([line[1:] if line[:1] in "+- " else line for line in lines]):
            if lines[index].startswith("+") and not lines[index].startswith("+++"):
                failures.append(f"{patch.relative_to(ROOT)}:{index + 1}")
    return failures


def self_test():
    assert device_calls("http.setInsecure();\n") == [1]
    assert device_calls("#ifdef SIMULATOR\nc->setInsecure();\n#else\nh.setInsecure();\n#endif\n") == [4]
    assert device_calls("#if defined(SIMULATOR)\nc->setInsecure();\n#endif\n") == []
    assert device_calls("#ifndef SIMULATOR\nh.setInsecure();\n#endif\n") == [2]
    assert device_calls("// never call setInsecure() here\n") == []
    assert device_calls("#ifdef SIMULATOR\n#if A\nc.setInsecure();\n#endif\n#endif\n") == []
    assert device_calls("wolfSSL_CTX_set_verify(ctx, WOLFSSL_VERIFY_NONE, nullptr);\n") == [1]
    assert device_calls("SSL_CTX_set_verify(ctx, SSL_VERIFY_NONE, nullptr);\n") == [1]
    assert device_calls("config.skip_cert_common_name_check = true;\n") == [1]
    assert esp_http_without_bundle("esp_http_client_config_t c = {.url = u};\n")
    assert not esp_http_without_bundle("esp_http_client_config_t c = {.crt_bundle_attach = a};\n")
    assert not esp_http_without_bundle("esp_http_client_config_t c;\nc.crt_bundle_attach = esp_crt_bundle_attach;\n")
    assert esp_http_without_bundle("extern int esp_crt_bundle_attach(void*);\nesp_http_client_config_t c = {};\n")
    assert not esp_http_without_bundle("int x;\n")
    assert sdk_unguarded(["  if (_insecure) {", "    set_verify(ctx, WOLFSSL_VERIFY_NONE, nullptr);"]) == []
    assert sdk_unguarded(["  } else {", "    set_verify(ctx, WOLFSSL_VERIFY_NONE, nullptr);"]) == [1]
    assert sdk_unguarded(["  if (_insecure) _secure.setInsecure();"]) == []
    assert sdk_unguarded(["  http.setInsecure();"]) == [0]
    assert sdk_unguarded(["  void setInsecure() { _insecure = true; }", "void SecureClient::setInsecure() {}"]) == []
    assert sdk_unguarded(["  if (_insecure) cfg.skip_cert_common_name_check = true;"]) == [0]


def main():
    self_test()
    failures = []
    for folder in ("src", "lib"):
        for path in sorted((ROOT / folder).rglob("*")):
            if path.suffix not in (".cpp", ".h", ".hpp", ".c") or not path.is_file():
                continue
            text = path.read_text(errors="replace")
            for number in device_calls(text):
                failures.append(f"{path.relative_to(ROOT)}:{number}")
            if esp_http_without_bundle(text):
                failures.append(f"{path.relative_to(ROOT)}: esp_http_client_config_t without crt_bundle_attach")
    failures += sdk_failures()
    if failures:
        print("Server certificate verification skipped in device code:")
        print("\n".join(f"  {f}" for f in failures))
        return 1
    print("PASS: device code and the linked SDK libraries keep server certificates verified")
    return 0


if __name__ == "__main__":
    sys.exit(main())
