"""
PlatformIO pre-build script: inject git info into version defines.

Device builds (eego_a4, metalio_eink4plus) follow CrossPoint's scheme:
  development:   2.1.0-beta.3-dev-<branch>-<short sha>-<device>
  release:       2.1.0-beta.3-<device>  (when $ORBITINK_RELEASE_VERSION is set)
  legacy RC:     2.1.0-<hash>-RC         (when $ORBITINK_RC_HASH is set; OrbitInk
                                          candidates are released as X.Y.Z-rc.N)
  default:       1.1.0-dev+<branch>  (local development builds)
  test & debug:  1.2.6-<branch>+<5-char-hash>

Simulator environments set ORBITINK_VERSION directly in platformio.ini.
"""

import configparser
import os
import re
import shutil
import subprocess
import sys
import tempfile


def warn(msg):
    print(f'WARNING [git_branch.py]: {msg}', file=sys.stderr)


def get_git_short_hash(project_dir, length=5):
    try:
        return subprocess.check_output(
            ['git', 'rev-parse', '--short', 'HEAD'],
            text=True, stderr=subprocess.PIPE, cwd=project_dir
        ).strip()[:length]
    except Exception as e:
        warn(f'Could not read git hash: {e}; hash will be "00000"')
        return '00000'


def run_git_value(project_dir, args, label):
    try:
        value = subprocess.check_output(
            ['git', *args],
            text=True, stderr=subprocess.PIPE, cwd=project_dir
        ).strip()
        # Strip characters that would break a C string literal
        return ''.join(c for c in value if c not in '"\\')
    except FileNotFoundError:
        warn(f'git not found on PATH; {label} suffix will be "unknown"')
        return 'unknown'
    except subprocess.CalledProcessError as e:
        warn(
            f'git command failed (exit {e.returncode}): '
            f'{e.stderr.strip()}; {label} suffix will be "unknown"'
        )
        return 'unknown'
    except OSError as e:
        warn(
            f'OS error reading git {label}: {e}; '
            f'{label} suffix will be "unknown"'
        )
        return 'unknown'
    except Exception as e:  # pylint: disable=broad-exception-caught
        warn(
            f'Unexpected error reading git {label}: {e}; '
            f'{label} suffix will be "unknown"'
        )
        return 'unknown'


def get_git_branch(project_dir):
    branch = run_git_value(
        project_dir, ['rev-parse', '--abbrev-ref', 'HEAD'], 'branch'
    )
    # Detached HEAD has no branch name.
    if branch == 'HEAD':
        return 'detached'
    return sanitize_version_component(branch)


def sanitize_version_component(value):
    value = value.strip()
    value = re.sub(r'[^A-Za-z0-9._-]+', '-', value)
    value = re.sub(r'-{2,}', '-', value)
    value = value.strip('-.')
    return value or 'unknown'


def get_git_short_sha(project_dir):
    return run_git_value(
        project_dir, ['rev-parse', '--short', 'HEAD'], 'short SHA'
    )


def get_git_dirty(project_dir):
    try:
        status = subprocess.check_output(
            ['git', 'status', '--porcelain', '--untracked-files=no', '--ignore-submodules=dirty'],
            text=True, stderr=subprocess.PIPE, cwd=project_dir
        )
        return '1' if status.strip() else '0'
    except Exception as e:  # pylint: disable=broad-exception-caught
        warn(f'Could not read git working-tree state: {e}; state will be "unknown"')
        return 'unknown'


def get_source_tree(project_dir):
    """The Git tree of the files being built, committed or not: two builds of the same sources
    show the same one, and `git rev-parse <commit>^{tree}` gives that of a commit."""
    try:
        with tempfile.TemporaryDirectory() as tmp:
            # A copy of the index, so that the caller's staged changes stay as they are.
            index = run_git_value(project_dir, ['rev-parse', '--path-format=absolute', '--git-path', 'index'], 'index path')
            copy = os.path.join(tmp, 'index')
            shutil.copyfile(index, copy)
            env = {**os.environ, 'GIT_INDEX_FILE': copy}
            subprocess.run(['git', 'add', '-A'], check=True, stderr=subprocess.PIPE, cwd=project_dir, env=env)
            tree = subprocess.check_output(['git', 'write-tree'], text=True, stderr=subprocess.PIPE, cwd=project_dir,
                                           env=env).strip()
        return tree[:12] if re.fullmatch(r'[0-9a-f]{40,64}', tree) else 'unknown'
    except Exception as e:  # pylint: disable=broad-exception-caught
        warn(f'Could not identify the source tree: {e}; it will be "unknown"')
        return 'unknown'


def _read_ini(project_dir):
    ini_path = os.path.join(project_dir, 'platformio.ini')
    local_ini_path = os.path.join(project_dir, 'platformio.local.ini')
    config = configparser.ConfigParser()
    if os.path.isfile(ini_path):
        config_paths = [ini_path]
        if os.path.isfile(local_ini_path):
            # Match PlatformIO's local override convention: values from the
            # optional local file take precedence over the tracked config.
            config_paths.append(local_ini_path)
        config.read(config_paths)
    else:
        warn(f'platformio.ini not found at {ini_path}')
    return config


def get_orbitink_version(project_dir):
    config = _read_ini(project_dir)
    if config.has_section('crossink'):
        warn(
            'platformio.local.ini still has a [crossink] section, which nothing reads any more: '
            'rename it [orbitink]'
        )
    if not config.has_option('orbitink', 'version'):
        warn(
            'No [orbitink] version in platformio.ini or platformio.local.ini; '
            'build version will be "0.0.0"'
        )
        return '0.0.0'
    return config.get('orbitink', 'version')


def get_release_candidate_version(project_dir):
    short_hash = os.environ.get('ORBITINK_RC_HASH') or get_git_short_hash(project_dir)
    base_version = re.sub(r'-RC$', '', get_orbitink_version(project_dir), flags=re.IGNORECASE)
    return f'{base_version}-{sanitize_version_component(short_hash)}-RC'


def get_production_version(project_dir):
    release_version = os.environ.get('ORBITINK_RELEASE_VERSION')
    if release_version:
        return sanitize_version_component(release_version.lstrip('v'))
    return get_orbitink_version(project_dir)


DEVICE_SUFFIXES = {'eego_a4': '-eego_a4', 'metalio_eink4plus': '-metalio_eink4plus'}


def get_hardware_version(project_dir, pioenv):
    if os.environ.get('ORBITINK_RC_HASH'):
        return get_release_candidate_version(project_dir)

    if pioenv == 'default':
        if os.environ.get('ORBITINK_RELEASE_VERSION'):
            return get_production_version(project_dir)
        base_version = get_orbitink_version(project_dir)
        branch = get_git_branch(project_dir)
        return f'{base_version}-dev+{branch}'

    device_suffix = DEVICE_SUFFIXES[pioenv]
    if os.environ.get('ORBITINK_RELEASE_VERSION'):
        return f'{get_production_version(project_dir)}{device_suffix}'
    # Like CrossPoint's development builds: the branch and short commit say what was built.
    # '-' separators only: FirmwareVersion reads digits after a '+' as a build counter.
    base_version = get_orbitink_version(project_dir)
    branch = get_git_branch(project_dir)
    short_sha = sanitize_version_component(get_git_short_sha(project_dir))
    return f'{base_version}-dev-{branch}-{short_sha}{device_suffix}'


def inject_download_endpoints(env):
    # Explicit build configuration only; never read an endpoint from SD/catalogs.
    for variable, define, scheme in (
        ('ORBITINK_ASSET_BASE_URL', 'ASSET_DOWNLOAD_BASE_URL', 'https'),
        ('ORBITINK_FONT_BASE_URL', 'FONT_DOWNLOAD_BASE_URL', 'https?'),
    ):
        base = os.environ.get(variable, '')
        if not base:
            continue
        if not re.fullmatch(scheme + r'://[A-Za-z0-9.-]+(?::[0-9]+)?/(?:[A-Za-z0-9_-]+/)*', base):
            protocols = 'HTTP(S)' if scheme == 'https?' else 'HTTPS'
            raise ValueError(f'{variable} must be an {protocols} prefix ending in /')
        env.Append(CPPDEFINES=[(define, '\\\"' + base + '\\\"')])
    # Another asset host signs its catalogs with its own key (AssetCatalogSignature.cpp).
    key = os.environ.get('ORBITINK_ASSET_CATALOG_KEY', '')
    if key:
        if not re.fullmatch(r'04[0-9a-f]{128}', key):
            raise ValueError('ORBITINK_ASSET_CATALOG_KEY must be an uncompressed P-256 point in lowercase hex')
        env.Append(CPPDEFINES=[('ASSET_CATALOG_PUBLIC_KEY', '\\\"' + key + '\\\"')])


def inject_version(env):
    inject_download_endpoints(env)
    project_dir = env['PROJECT_DIR']
    pioenv = env['PIOENV']
    # Keep build provenance separate from ORBITINK_VERSION: production versions
    # intentionally omit the source revision, while diagnostics need the base
    # commit and whether the compiled tree had tracked modifications.
    # Support exports exclude branch-bearing version labels and identify the actual SDK checkout.
    canonical_version = (
        get_production_version(project_dir)
        if os.environ.get('ORBITINK_RELEASE_VERSION') and not os.environ.get('ORBITINK_RC_HASH')
        else get_orbitink_version(project_dir)
    )
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", canonical_version):
        canonical_version = "unknown"
    sdk_sha = run_git_value(os.path.join(project_dir, "freeink-sdk"), ["rev-parse", "HEAD"], "SDK SHA")
    if not re.fullmatch(r"[0-9a-f]{40}", sdk_sha):
        sdk_sha = "unknown"
    scoped = [
        ('ORBITINK_SUPPORT_VERSION', f'\\"{canonical_version}\\"'),
        ('ORBITINK_SDK_SHA', f'\\"{sdk_sha}\\"'),
        ('ORBITINK_GIT_SHA', f'\\"{get_git_short_sha(project_dir)}\\"'),
        ('ORBITINK_GIT_DIRTY', f'\\"{get_git_dirty(project_dir)}\\"'),
        ('ORBITINK_SOURCE_TREE', f'\\"{get_source_tree(project_dir)}\\"'),
        ('ORBITINK_PIOENV', f'\\"{pioenv}\\"'),
    ]

    if pioenv == 'default' or pioenv in DEVICE_SUFFIXES:
        version_string = get_hardware_version(project_dir, pioenv)
        if os.environ.get('ORBITINK_RC_HASH'):
            print(f'OrbitInk RC build version: {version_string}')
        elif os.environ.get('ORBITINK_RELEASE_VERSION'):
            print(f'OrbitInk production build version: {version_string}')
        else:
            print(f'OrbitInk build version: {version_string}')
        scoped.append(('ORBITINK_VERSION', f'\\"{version_string}\\"'))

    elif pioenv == 'debug':
        branch = get_git_branch(project_dir)
        short_hash = get_git_short_hash(project_dir)
        ci_version = get_orbitink_version(project_dir)
        suffix = f'-{branch}+{short_hash}'
        scoped.append(('ORBITINK_VERSION', f'\\"{ci_version}{suffix}\\"'))
        env.Append(CPPDEFINES=[
            ('ORBITINK_BUILD_ENV', '\\"debug\\"'),
            'ORBITINK_SHOW_SLEEP_BUILD_INFO',
        ])
        print(f'OrbitInk test build version: {ci_version}{suffix}')

    elif pioenv in ('eego_a4-debug', 'metalio_eink4plus-diag', 'metalio_eink4plus-bw'):
        branch = get_git_branch(project_dir)
        short_hash = get_git_short_hash(project_dir)
        ci_version = get_orbitink_version(project_dir)
        suffix = f'-{branch}+{short_hash}'
        scoped.append(('ORBITINK_VERSION', f'\\"{ci_version}{suffix}\\"'))
        env.Append(CPPDEFINES=[
            ('ORBITINK_BUILD_ENV', '\\"debug\\"'),
            'ORBITINK_SHOW_SLEEP_BUILD_INFO',
        ])
        print(f'OrbitInk test build version: {ci_version}{suffix}')

    elif pioenv == 'test':
        branch = get_git_branch(project_dir)
        short_hash = get_git_short_hash(project_dir)
        ci_version = get_orbitink_version(project_dir)
        suffix = f'-{branch}+{short_hash}'
        scoped.append(('ORBITINK_VERSION', f'\\"{ci_version}{suffix}\\"'))
        print(f'OrbitInk test build version: {ci_version}{suffix}')

    elif pioenv == 'gh_release_rc':
        # CI passes ORBITINK_RC_HASH as an env var; locally we derive it from git.
        version_string = get_release_candidate_version(project_dir)
        scoped.append(('ORBITINK_VERSION', f'\\"{version_string}\\"'))
        print(f'OrbitInk RC build version: {version_string}')

    # Keep changing source identity out of unrelated compile commands.
    if hasattr(env, 'AddBuildMiddleware'):
        def add_build_info_defines(node_env, node):
            build_env = node_env.Clone()
            build_env.Append(CPPDEFINES=scoped)
            return build_env.Object(node)
        env.AddBuildMiddleware(add_build_info_defines, '*src/util/BuildInfo.cpp')
    else:
        env.Append(CPPDEFINES=scoped)


# PlatformIO/SCons entry point — Import and env are SCons builtins injected at runtime.
# When run directly with Python (e.g. for validation), a lightweight fake env is used
# so the git/version logic can be exercised without a full build.
try:
    Import('env')  # noqa: F821  # type: ignore[name-defined]
except NameError:
    class _Env(dict):
        def Append(self, **_): pass

    if '__file__' in globals():
        _project_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    else:
        _project_dir = os.getcwd()
    inject_version(_Env({'PIOENV': 'default', 'PROJECT_DIR': _project_dir}))
else:
    inject_version(env)  # noqa: F821  # type: ignore[name-defined]
