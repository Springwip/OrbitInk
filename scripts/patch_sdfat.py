"""
PlatformIO post: script: apply CrossPoint's SdFat patches via `git apply`.

The patches in `scripts/sdfat_patches/` make USE_SEPARATE_FAT_CACHE
overridable, invalidate the sector cache after a failed read, write the
FAT cache before the data cache on sync, and add removeEntryOnly() and
removeEntryFirst() to the FAT, exFAT and Fs file classes, and empty a file's
entry before freeing its clusters on truncate, and end the exFAT search for free
space on a full card (see the file headers). They target SdFat 2.3.1 only.

Unlike JPEGDEC, SdFat is a registry dependency of the SDK, so the script
patches only the copy that the current environment actually builds:
  * the target must live under this project's `.pio/libdeps/<env>/`
  * `library.properties` must say version 2.3.1
  * each target file must hash to the reviewed upstream or patched bytes
Any mismatch fails the build instead of compiling an unreviewed cache.
Upgrading SdFat therefore requires re-reviewing the patches and hashes.

All patches are checked before any file is changed, and already-patched
files are left untouched so incremental builds do not recompile SdFat.
"""

import hashlib
import os
from pathlib import Path
import subprocess


# Reviewed upstream and patched bytes. A dependency upgrade requires re-review.
PATCHES = (
    ("0001-invalidate-failed-cache-fill.patch", "src/common/FsCache.cpp",
     "ba4f99dd660c7c6a747b20abcf11354379aa689115d1ee1ad1cf9577706a67bb",
     "f46a551f97c674ab00c9c25385af7c370a776725f17e14502fcc357858f583da"),
    ("0002-allow-separate-fat-cache-override.patch", "src/SdFatConfig.h",
     "7889975cad262158e1623c873730210c41c55c2198830d668952b82e588ff7cc",
     "32104db82acc857b70c7fe20740afbffa9f7dee0a7c685c106febfa989fdbe77"),
    ("0003-sync-fat-before-data-cache.patch", "src/FatLib/FatPartition.h",
     "fb91c81beac2779a0d4b08e886a5fefdf8062b8ad422ccec4e178ae4e88b72e5",
     "10d66a5d2424ed9c6919a9dc65305ebd5854170bdeea29f4b7c70f57bee929af"),
    # 0004-0008 (OrbitInk /.orbitink/ migration): removeEntryOnly() erases the stale entry
    # an interrupted directory rename leaves without freeing shared clusters, and
    # removeEntryFirst() deletes the entry before freeing, so a cut can only leak clusters;
    # 0005 also finds a name created right after an orphaned long-name part.
    ("0004-fatfile-remove-entry-declarations.patch", "src/FatLib/FatFile.h",
     "42355cd5bf5dc6e37b13931922e029a7c2a64bc409e7b3e56b632021ee925644",
     "ae5d83417cc465f1e0fc8d6e816eae7327a1ab68b5e12d212d7858ef47d916cc"),
    ("0005-fatfile-remove-entry.patch", "src/FatLib/FatFileLFN.cpp",
     "e7a13328625505c5f2c18279087a36d90b308bc7c97513371a6ce14884026be2",
     "528f467197e441ad4315179990c43b713dd77e4832556b106983249225a4695d"),
    ("0006-exfatfile-remove-entry-declarations.patch", "src/ExFatLib/ExFatFile.h",
     "a0863afa1035a8dd799e8d17899a62369f9b50b3916a197ce99504ba3cb8ab13",
     "f8bd21e10bec558cd7856e38d83bbef523df80bbcf82decdbdc56e084072a995"),
    ("0007-exfatfile-remove-entry.patch", "src/ExFatLib/ExFatFileWrite.cpp",
     "439e1fe566bc04c8e53962eeb8bdd91c89d5358cfff20bcf8be90c742e683ea4",
     "7f54cd19a2c9b56699b5c23f0a846084d5db33e187dc4f94d5ebf56524cc52d9"),
    ("0008-fsfile-remove-entry.patch", "src/FsLib/FsFile.h",
     "4c77e48772c707876f56c48ab71dbfb0b66f4de12375ead237c8d929d7755126",
     "f280e596d2202eb31f9e985528792be09549d853a0b229a5b5ab981d423fd3af"),
    # 0009: exFAT lists an entry set only once its name entries are there (a cut set write
    # left a nameless entry sharing a real folder's clusters), and every file entry starts
    # a new set (the set after a broken one was skipped, so its name could not be found).
    # A new set across two sectors is put in use only once its names are on the card (n° 38).
    ("0009-exfatfile-list-complete-sets.patch", "src/ExFatLib/ExFatFile.cpp",
     "ebcdb4c15e9200caf15a93095a37428d987e96da0f85733104550373ce6f0aa0",
     "7a9bb1348f68320d8fe479f03a28b8827e0b1e515a79a81ce213cc5e365ef6fc"),
    # 0010 (beta.3 n° 19, safe writes; 0007 does the same for exFAT): open() with O_TRUNC
    # and truncate() to 0 write the emptied entry before freeing the chain, so a cut
    # can only leak clusters. 0005 also varies the ~HHHH alias per try (ALIAS-1).
    ("0010-fatfile-truncate-entry-first.patch", "src/FatLib/FatFile.cpp",
     "c1757a57ea134df2aab650d2db109b7d731f66cf309e5a070a9b50667c258948",
     "d76f06f55a783985155551be748d3efa4700be7c0f2f5713e615d22d45e594af"),
    # 0011: on a full exFAT card, a search for free space that began at the first cluster
    # never ended, so the write never returned.
    ("0011-exfatpartition-end-search-on-a-full-card.patch", "src/ExFatLib/ExFatPartition.cpp",
     "50f5d03be0f0f6c282bbbecd5b1d20c76c1ee095850c057394e977689f77aa3b",
     "02a683799da7a113fbdbddc587232bffdde1f7327304518535f193de357b937d"),
)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def is_within(path, root):
    # Path.is_relative_to() needs Python 3.9; the documented minimum is 3.8.
    try:
        path.relative_to(root)
        return True
    except ValueError:
        return False


def apply_patches(project_dir, dependency_dir):
    project = Path(project_dir).resolve()
    dependency = Path(dependency_dir).resolve()
    local_root = project / ".pio" / "libdeps"
    if not is_within(dependency, local_root):
        raise RuntimeError("SdFat must be inside this project's .pio/libdeps")
    properties = dependency / "library.properties"
    targets = [properties] + [dependency / patch[1] for patch in PATCHES]
    for target in targets:
        if not is_within(target.resolve(), dependency) or not target.is_file():
            raise RuntimeError("Missing or escaping SdFat patch target: " + target.name)
    if "version=2.3.1" not in properties.read_text().splitlines():
        raise RuntimeError("SdFat patches require version 2.3.1")

    # Archive dependencies must not discover the enclosing application Git repo.
    process_env = {key: os.environ[key] for key in ("HOME", "PATH", "TMPDIR", "LANG") if key in os.environ}
    process_env.update(GIT_CEILING_DIRECTORIES=str(dependency.parent),
                       GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1")
    pending = []
    for name, relative, upstream, patched in PATCHES:
        target = dependency / relative
        current = digest(target)
        if current not in (upstream, patched):
            raise RuntimeError("Unrecognized SdFat source: " + relative)
        patch = project / "scripts" / "sdfat_patches" / name
        # Validate the entire set before changing any dependency files.
        command = ["git", "apply", "--check"]
        if current == patched:
            command.append("--reverse")
        result = subprocess.run(command + [str(patch)], cwd=dependency,
                                env=process_env, capture_output=True, text=True)
        if result.returncode:
            raise RuntimeError("SdFat patch does not apply: " + name + "\n" + result.stderr)
        if current == upstream:
            pending.append((patch, target, patched))
    for patch, target, expected in pending:
        subprocess.run(["git", "apply", str(patch)], cwd=dependency, env=process_env, check=True)
        if digest(target) != expected:
            raise RuntimeError("Unexpected patched SdFat source: " + target.name)
        print("Applied SdFat patch: " + patch.name)


def patch_selected_dependency(env):
    # PioArduino's SDK-only pass clears lib_deps; the later app pass resolves them.
    if env.get("ARDUINO_LIB_COMPILE_FLAG") == "Build":
        return
    # A post: script sees the resolved library builders on the first build too.
    selected = [builder for builder in env.GetLibBuilders()
                if builder.name == "SdFat" and builder.is_dependent]
    if len(selected) != 1:
        raise RuntimeError("Expected exactly one selected SdFat dependency")
    dependency = Path(selected[0].path).resolve()
    environment_root = Path(env.subst("$PROJECT_LIBDEPS_DIR")) / env["PIOENV"]
    if not is_within(dependency, environment_root.resolve()):
        raise RuntimeError("SdFat is outside the selected environment's dependencies")
    apply_patches(env["PROJECT_DIR"], dependency)


if "Import" in globals():
    Import("env")  # noqa: F821 -- supplied by SCons
    patch_selected_dependency(env)  # noqa: F821
