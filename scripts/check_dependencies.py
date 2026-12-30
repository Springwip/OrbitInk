#!/usr/bin/env python3
"""Keep scripts/dependencies.json true, and look up published security advisories with it.

Without option (CI): every third-party component of the build is in the inventory, at the
version the repository really uses. No network, and nothing about advisories: CI logs are public.

--advisories (maintainer only, refused in GitHub Actions): asks OSV and the NVD about each
component, reads the changelog of those whose advisories do not name them, and lists the new commits
of small libraries that fix defects without publishing an advisory. Automatic GitHub alerts cover
neither copied sources nor PlatformIO libraries.

    python3 scripts/check_dependencies.py --advisories --state <file outside the repository>

The state file holds the verdict of every advisory already read. With --save, new advisories are
added to it as "new" and new commits under "commits"; both are printed again on every run until
someone gives the advisory another status, or removes the commits.
Exit code: 0 nothing to read, 1 something to read or a wrong inventory, 2 a source did not answer.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import time
import urllib.parse
import urllib.request
from concurrent.futures import ThreadPoolExecutor
from datetime import date
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
INVENTORY = "scripts/dependencies.json"
OSV = "https://api.osv.dev/v1/query"
NVD = "https://services.nvd.nist.gov/rest/json/cves/2.0?"
# The NVD accepts 5 requests in 30 seconds without a key.
NVD_PAUSE_S = 6.5
# Written for OrbitInk or the projects it derives from, though they carry a library.json or a license.
OWN_LIBRARIES = {"lib/HalClockSim", "lib/OpdsParser"}


def git(*args: str, cwd: Path) -> str:
    return subprocess.run(["git", *args], cwd=cwd, check=True, capture_output=True, text=True).stdout


def external_dependencies(platformio: str) -> list[str]:
    """Every platform, and every lib_deps line that is not a folder of the SDK."""
    found = []
    in_deps = False
    for raw in platformio.splitlines():
        line = raw.strip()
        if line.startswith((";", "#")):
            continue
        if raw[:1] not in ("", " ", "\t"):
            key, _, value = line.partition("=")
            in_deps = key.strip() == "lib_deps"
            line = value.strip()
            if key.strip() == "platform" and "://" in line:
                found.append(line)
                continue
        if in_deps and line and "symlink://" not in line and not line.startswith("${"):
            found.append(line)
    return found


def gitlinks(root: Path, prefix: str = "") -> dict[str, str]:
    links = {}
    for line in git("ls-files", "-s", cwd=root).splitlines():
        mode, sha, rest = line.split(" ", 2)
        if mode == "160000":
            links[prefix + rest.split("\t", 1)[1]] = sha
    return links


def problems(root: Path, inventory: list[dict]) -> list[str]:
    found = []
    # "@ ^1.0.0" and "@ 1.0.0" are the same entry of the inventory.
    platformio = (root / "platformio.ini").read_text(encoding="utf-8").replace("@ ^", "@ ")
    paths = {c["path"] for c in inventory if "path" in c}

    links = gitlinks(root)
    sdk = root / "freeink-sdk"
    sdk_present = (sdk / ".git").exists()
    if sdk_present:
        links |= gitlinks(sdk, "freeink-sdk/")

    for component in inventory:
        for file, text in component.get("pin", {}).items():
            if file.startswith("freeink-sdk/") and not sdk_present:
                continue
            path = root / file
            content = platformio if file == "platformio.ini" else \
                path.read_text(encoding="utf-8", errors="replace") if path.is_file() else ""
            if text not in content:
                found.append(f"{component['name']}: {file} no longer holds {text.strip()!r}")
        linked = links.get(component.get("path", ""))
        if linked and "version" in component and linked != component["version"]:
            found.append(f"{component['name']}: the submodule is at {linked}, not {component['version']}")

    pins = [text for c in inventory for file, text in c.get("pin", {}).items() if file == "platformio.ini"]
    for dependency in external_dependencies(platformio):
        if not any(pin in dependency for pin in pins):
            found.append(f"platformio.ini: {dependency} is not in the inventory at this version")

    copied = {p.parent.relative_to(root).as_posix()
              for pattern in ("lib/*/library.json", "lib/*/LICEN*", "lib/*/COPYING*") for p in root.glob(pattern)}
    copied |= {p.relative_to(root).as_posix() for top in ("src", "web", "lib") for p in (root / top).rglob("*.min.js")}
    copied |= set(links)
    copied |= {p.relative_to(root).as_posix() for p in root.glob("freeink-sdk/libs/*/*/third_party/*") if p.is_dir()}
    for path in sorted(copied - OWN_LIBRARIES):
        if not any(path == known or path.startswith(known + "/third_party/") or
                   (known.endswith("/third_party") and path.startswith(known + "/")) for known in paths):
            found.append(f"{path} is not in the inventory")
    return found


def fetch(url: str, body: dict | None = None) -> dict:
    data = json.dumps(body).encode() if body else None
    for attempt in range(3):
        try:
            request = urllib.request.Request(url, data, {"Content-Type": "application/json"})
            with urllib.request.urlopen(request, timeout=40) as response:
                return json.load(response)
        except OSError:
            if attempt == 2:
                raise
            time.sleep(NVD_PAUSE_S * (attempt + 1))
    raise AssertionError


def osv_query(component: dict) -> dict:
    osv = component["osv"]
    if "commit" in osv:
        return {"commit": osv["commit"]}
    if "tag" in osv:
        refs = git("ls-remote", osv["git"], f"refs/tags/{osv['tag']}", f"refs/tags/{osv['tag']}^{{}}", cwd=ROOT)
        if not refs:
            raise OSError(f"no tag {osv['tag']}")
        return {"commit": refs.splitlines()[-1].split()[0]}
    query: dict = {"package": {"ecosystem": osv["ecosystem"], "name": osv["name"]}}
    if component.get("version"):
        query["version"] = component["version"]
    return query


def osv_advisories(component: dict) -> list[dict]:
    query = osv_query(component)
    found = []
    while True:
        answer = fetch(OSV, query)
        for v in answer.get("vulns", []):
            if not v.get("withdrawn"):
                found.append({"id": v["id"], "component": component["name"], "aliases": v.get("aliases", []),
                              "text": v.get("summary") or v.get("details", "")})
        if not answer.get("next_page_token"):
            return found
        query["page_token"] = answer["next_page_token"]


def nvd_advisories(component: str, keyword: str) -> list[dict]:
    answer = fetch(f"{NVD}{urllib.parse.urlencode({'keywordSearch': keyword})}&noRejected")
    if answer["totalResults"] > len(answer["vulnerabilities"]):
        raise OSError(f"{answer['totalResults']} results for {keyword!r}, more than one page")
    return [{"id": v["cve"]["id"], "component": component, "aliases": [],
             "text": next((d["value"] for d in v["cve"]["descriptions"] if d["lang"] == "en"), "")}
            for v in answer["vulnerabilities"]]


def changelog_advisories(component: dict) -> list[dict]:
    """The CVEs fixed after our version: the NVD text of some does not even name the library."""
    with urllib.request.urlopen(component["changelog"], timeout=40) as response:
        text = response.read().decode()
    newer, found, _ = text.partition(f"{component['version']} branch released")
    if not found:
        raise ValueError(f"no version {component['version']} in {component['changelog']}")
    entries = re.split(r"\n(?=\s*\n| *\* )", newer)
    return [{"id": cve, "component": component["name"], "aliases": [], "text": entry}
            for entry in entries for cve in sorted(set(re.findall(r"CVE-\d{4}-\d+", entry)))]


def new_commits(component: dict, since: str) -> tuple[str, list[str]]:
    """The upstream head, and the title of every commit after `since`."""
    head = git("ls-remote", component["git"], "HEAD", cwd=ROOT).split()[0]
    if head == since:
        return head, []
    with tempfile.TemporaryDirectory() as folder:
        git("clone", "-q", "--bare", "--filter=tree:0", component["git"], folder, cwd=ROOT)
        log = git("log", "--no-merges", "--format=%h %as %s", f"{since}..HEAD", cwd=Path(folder))
    return head, log.splitlines()


def tools(root: Path) -> list[dict]:
    """Python packages pinned to one version, and GitHub Actions (all their advisories: tags such as v6 move)."""
    found = {}
    for path in [*root.glob("**/requirements*.txt"), *root.glob(".github/**/*.yml")]:
        if "freeink-sdk" in path.parts or ".pio" in path.parts:
            continue
        text = path.read_text(encoding="utf-8")
        for name, version in re.findall(r"\b([A-Za-z][\w.-]*)==(\d[\w.]*)", text):
            found[name, version] = {"name": name, "version": version, "osv": {"ecosystem": "PyPI", "name": name}}
        for name in re.findall(r"uses:\s*([\w.-]+/[\w.-]+)[\w./-]*@", text):
            found[name, ""] = {"name": name, "osv": {"ecosystem": "GitHub Actions", "name": name}}
    return [found[key] for key in sorted(found)]


def unread(advisories: list[dict], known: dict) -> list[dict]:
    """Each advisory that has no verdict yet, once. A verdict on an alias counts."""
    result, seen = [], set()
    for advisory in advisories:
        names = {advisory["id"], *advisory["aliases"]}
        if not names & seen and all(known.get(name, {}).get("status", "new") == "new" for name in names):
            result.append(advisory)
        seen |= names
    return result


def report_advisories(inventory: list[dict], state_path: Path, save: bool) -> int:
    state = json.loads(state_path.read_text(encoding="utf-8")) if state_path.exists() else {}
    known, heads = state.setdefault("advisories", {}), state.setdefault("heads", {})
    commits = state.setdefault("commits", {})
    failures, advisories = [], []

    def attempt(label: str, action):
        try:
            return action()
        except (OSError, KeyError, ValueError, subprocess.CalledProcessError) as error:
            failures.append(f"{label}: {error}")
            return None

    with ThreadPoolExecutor(8) as pool:
        by_osv = [pool.submit(attempt, f"OSV, {c['name']}", lambda c=c: osv_advisories(c))
                  for c in [*(c for c in inventory if "osv" in c), *tools(ROOT)]]
        by_osv += [pool.submit(attempt, f"changelog of {c['name']}", lambda c=c: changelog_advisories(c))
                   for c in inventory if "changelog" in c]
        by_git = {c["name"]: pool.submit(attempt, f"commits of {c['name']}",
                                         lambda c=c: new_commits(c, heads.get(c["name"], c["since"])))
                  for c in inventory if "git" in c}
        for component, keyword in [(c["name"], k) for c in inventory for k in c.get("nvd", [])]:
            advisories += attempt(f"NVD, {keyword}", lambda: nvd_advisories(component, keyword)) or []
            time.sleep(NVD_PAUSE_S)
        for job in by_osv:
            advisories += job.result() or []
        for name, job in by_git.items():
            if job.result():
                head, titles = job.result()
                heads[name] = head
                if titles:
                    commits[name] = titles + commits.get(name, [])

    fresh = unread(advisories, known)
    print(f"{len(advisories)} advisories found, {len(fresh)} without a verdict")
    for a in fresh:
        print(f"\n{a['id']} [{a['component']}] {' '.join(a['text'].split())[:600]}")
        known.setdefault(a["id"], {"component": a["component"], "status": "new", "seen": date.today().isoformat()})
    for name, titles in commits.items():
        print(f"\n{name}: {len(titles)} upstream commits to read")
        print("\n".join(f"  {title}" for title in titles))
    for failure in failures:
        print(f"\nNOT CHECKED: {failure}")
    if save:
        state["checked"] = date.today().isoformat()
        partial = state_path.with_suffix(".tmp")
        partial.write_text(json.dumps(state, indent=1, ensure_ascii=False, sort_keys=True) + "\n", encoding="utf-8")
        partial.replace(state_path)
    return 2 if failures else 1 if fresh or commits else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--advisories", action="store_true", help="look up published advisories")
    parser.add_argument("--state", type=Path, help="verdicts already given, kept outside the repository")
    parser.add_argument("--save", action="store_true", help="add what is new to the state file")
    args = parser.parse_args()

    inventory = json.loads((ROOT / INVENTORY).read_text(encoding="utf-8"))
    wrong = problems(ROOT, inventory)
    for problem in wrong:
        print(f"{INVENTORY}: {problem}", file=sys.stderr)
    if not args.advisories:
        if not wrong:
            print(f"{INVENTORY}: {len(inventory)} entries match the repository")
        return 1 if wrong else 0

    if os.environ.get("GITHUB_ACTIONS"):
        parser.error("--advisories would publish unfixed defects in a public log")
    if args.state is None or args.state.resolve().is_relative_to(ROOT):
        parser.error("--advisories needs --state, a file outside the repository")
    return max(report_advisories(inventory, args.state, args.save), 1 if wrong else 0)


if __name__ == "__main__":
    sys.exit(main())
