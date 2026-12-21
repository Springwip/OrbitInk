"""
Firmware size check, after the build and on the published file.

An image must fit the smallest application slot of the partition table, and a release
image must also leave the OTA reserve the project keeps for later growth
(docs/project/ARCHITECTURE.md: 300,000 bytes on the EEGO A4). The reserve is set per
target in platformio.ini:

  custom_firmware_min_ota_reserve = 300000   ; bytes left free in the slot
  custom_firmware_ota_reserve_policy = fail  ; fail (release builds) or warn (others)

PlatformIO runs this file after linking firmware.bin. The release workflow runs it again
on the very file it publishes:

  python3 scripts/check_firmware_size.py --pio-env eego_a4 out/orbitink-eego_a4-vX.bin
"""

import argparse
import csv
import os
import re
import sys

POLICIES = ('fail', 'warn')


def _parse_size(value):
    value = value.strip()
    match = re.fullmatch(r'(\d+)([KkMm])?', value)
    if match:
        size = int(match.group(1), 10)
        suffix = match.group(2)
        if suffix in ('K', 'k'):
            return size * 1024
        if suffix in ('M', 'm'):
            return size * 1024 * 1024
        return size
    return int(value, 0)


def _get_project_option(env, name):
    try:
        value = env.GetProjectOption(name)
    except Exception:
        return None
    if isinstance(value, str):
        value = value.strip()
    return value or None


def _get_partition_file(project_dir, env):
    partition_file = _get_project_option(env, 'board_build.partitions')
    if not partition_file:
        return None
    if os.path.isabs(partition_file):
        return partition_file
    return os.path.join(project_dir, partition_file)


def _get_app_partition_limit(partition_file, target_label=None):
    app_sizes = []
    app_labels = []

    with open(partition_file, newline='', encoding='utf-8') as fp:
        for row in csv.reader(fp):
            if not row:
                continue

            row = [cell.strip() for cell in row]
            if not row[0] or row[0].startswith('#') or len(row) < 5:
                continue

            name, partition_type, _subtype, _offset, size = row[:5]
            if partition_type != 'app' or (target_label and name != target_label):
                continue

            app_labels.append(name)
            app_sizes.append(_parse_size(size))

    if not app_sizes:
        return None, None

    return min(app_sizes), ', '.join(app_labels)


def evaluate(firmware_size, limit, min_reserve=0, policy='fail'):
    """Return (accepted, lines). An image over the slot is always refused; an image that
    fits but leaves less than min_reserve is refused under 'fail' and reported under 'warn'."""
    if policy not in POLICIES:
        raise ValueError(f'unknown OTA reserve policy {policy!r} (expected fail or warn)')
    margin = limit - firmware_size
    lines = [
        f'Slot limit   {limit} bytes',
        f'Image size   {firmware_size} bytes',
        f'Margin       {margin} bytes',
    ]
    if margin < 0:
        lines.append(f'Refused: the image is {-margin} bytes over the slot')
        return False, lines
    if min_reserve <= 0:
        lines.append('Accepted: fits the slot (no OTA reserve set for this target)')
        return True, lines
    gap = margin - min_reserve
    lines.append(f'OTA reserve  {min_reserve} bytes, gap {gap:+d} bytes')
    if gap >= 0:
        lines.append('Accepted: fits the slot and keeps the OTA reserve')
        return True, lines
    if policy == 'warn':
        lines.append(f'Warning: {-gap} bytes inside the OTA reserve (allowed for this build only)')
        return True, lines
    lines.append(f'Refused: {-gap} bytes inside the OTA reserve')
    return False, lines


def _report(accepted, lines, where):
    stream = sys.stdout if accepted else sys.stderr
    print(f'Firmware size check ({where}):', file=stream)
    for line in lines:
        print(f'  {line}', file=stream)


def check_firmware_size(source, target, env):
    del source

    firmware_path = str(target[0])
    firmware_size = os.path.getsize(firmware_path)
    project_dir = env['PROJECT_DIR']
    partition_file = _get_partition_file(project_dir, env)

    if not partition_file or not os.path.exists(partition_file):
        print('Unable to find partition table for firmware size check', file=sys.stderr)
        env.Exit(1)
        return

    target_label = _get_project_option(env, 'custom_firmware_app_partition')
    limit, labels = _get_app_partition_limit(partition_file, target_label)
    if not limit:
        print(f'No app partition found in {partition_file}', file=sys.stderr)
        env.Exit(1)
        return

    reserve_option = _get_project_option(env, 'custom_firmware_min_ota_reserve')
    policy = _get_project_option(env, 'custom_firmware_ota_reserve_policy') or 'fail'
    try:
        min_reserve = _parse_size(reserve_option) if reserve_option else 0
        accepted, lines = evaluate(firmware_size, limit, min_reserve, policy)
    except ValueError as error:
        print(f'Firmware size check: {error}', file=sys.stderr)
        env.Exit(1)
        return

    rel_partition_file = os.path.relpath(partition_file, project_dir)
    _report(accepted, lines, f'{rel_partition_file}: {labels}, policy {policy}')
    if not accepted:
        env.Exit(1)


def _settings_from_platformio(project_dir, environment):
    from platformio.project.config import ProjectConfig  # only when run from the command line

    config = ProjectConfig(os.path.join(project_dir, 'platformio.ini'), parse_extra=False)
    section = 'env:' + environment

    def option(name):
        value = config.get(section, name, None)
        return value.strip() if isinstance(value, str) and value.strip() else None

    partitions = option('board_build.partitions')
    if partitions and not os.path.isabs(partitions):
        partitions = os.path.join(project_dir, partitions)
    return partitions, option('custom_firmware_app_partition'), option('custom_firmware_min_ota_reserve'), \
        option('custom_firmware_ota_reserve_policy')


def main(argv=None):
    parser = argparse.ArgumentParser(description='Check a firmware image against its OTA slot and reserve.')
    parser.add_argument('image', help='firmware image as published (.bin)')
    parser.add_argument('--pio-env', help='read the table, reserve and policy of this platformio.ini environment')
    parser.add_argument('--partitions', help='partition table (.csv)')
    parser.add_argument('--label', help='app partition label (default: smallest app slot)')
    parser.add_argument('--min-reserve', help='bytes the image must leave free in the slot')
    parser.add_argument('--policy', choices=POLICIES)
    args = parser.parse_args(argv)

    partitions, label, reserve, policy = None, None, None, None
    if args.pio_env:
        project_dir = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        partitions, label, reserve, policy = _settings_from_platformio(project_dir, args.pio_env)
    partitions = args.partitions or partitions
    label = args.label or label
    reserve = args.min_reserve or reserve or '0'
    policy = args.policy or policy or 'fail'
    if not partitions:
        parser.error('give --partitions or --pio-env')

    limit, labels = _get_app_partition_limit(partitions, label)
    if not limit:
        print(f'No app partition found in {partitions}', file=sys.stderr)
        return 1
    accepted, lines = evaluate(os.path.getsize(args.image), limit, _parse_size(reserve), policy)
    _report(accepted, lines, f'{os.path.basename(args.image)}, {os.path.basename(partitions)}: {labels}, policy {policy}')
    return 0 if accepted else 1


try:
    Import('env')                                           # noqa: F821  # type: ignore[name-defined]
except NameError:
    # Not under PlatformIO: command line (release workflow) or a test importing it.
    if __name__ == '__main__':
        sys.exit(main())
else:
    env.AddPostAction(                                      # noqa: F821  # type: ignore[name-defined]
        '$BUILD_DIR/${PROGNAME}.bin',
        check_firmware_size,
    )
