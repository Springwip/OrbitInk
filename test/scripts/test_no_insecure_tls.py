#!/usr/bin/env python3
"""beta.3 n° 2: the device never skips server certificate verification.

Every https request of the device goes through SecureNet, which verifies the server
against the default trust set at boot (src/network/ServerTrust.cpp). A setInsecure() call
in device code would turn that off for one path, silently. This check fails on any
setInsecure( in src/ or lib/ outside a `#ifdef SIMULATOR` branch (the simulator's https
stack is covered by lot S1-c). It first checks itself on samples.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CALL = re.compile(r"\bsetInsecure\s*\(")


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


def self_test():
    assert device_calls("http.setInsecure();\n") == [1]
    assert device_calls("#ifdef SIMULATOR\nc->setInsecure();\n#else\nh.setInsecure();\n#endif\n") == [4]
    assert device_calls("#if defined(SIMULATOR)\nc->setInsecure();\n#endif\n") == []
    assert device_calls("#ifndef SIMULATOR\nh.setInsecure();\n#endif\n") == [2]
    assert device_calls("// never call setInsecure() here\n") == []
    assert device_calls("#ifdef SIMULATOR\n#if A\nc.setInsecure();\n#endif\n#endif\n") == []


def main():
    self_test()
    failures = []
    for folder in ("src", "lib"):
        for path in sorted((ROOT / folder).rglob("*")):
            if path.suffix not in (".cpp", ".h", ".hpp", ".c") or not path.is_file():
                continue
            for number in device_calls(path.read_text(errors="replace")):
                failures.append(f"{path.relative_to(ROOT)}:{number}")
    if failures:
        print("setInsecure() in device code (server certificates must stay verified):")
        print("\n".join(f"  {f}" for f in failures))
        return 1
    print("PASS: no setInsecure() in device code")
    return 0


if __name__ == "__main__":
    sys.exit(main())
