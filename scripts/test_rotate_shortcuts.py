#!/usr/bin/env python3
"""Check Rotate Page 180 through the simulator's production settings API.

By default the script starts the simulator itself, with
ORBITINK_SIMULATOR_SMOKE_ROTATE_SHORTCUTS=1 and ORBITINK_SIMULATOR_SMOKE_ROTATE_WEB=1,
on an isolated SD card. Pass --base-url to check a simulator that is already running.
Pass --home on a Home-key profile (the EEGO A4 simulator has one).
The check restores the original shortcut selections after testing save/reload.
"""
import argparse
import json
import os
import socket
import subprocess
import tempfile
import time
from pathlib import Path
from urllib.request import Request, urlopen

ROOT = Path(__file__).resolve().parents[1]


def check(base_url, home):
    url = base_url.rstrip('/') + '/api/settings'

    def read():
        with urlopen(url, timeout=10) as response:
            return {setting['key']: setting for setting in json.load(response)}

    def save(values):
        request = Request(url, json.dumps(values).encode(), {'Content-Type': 'application/json'})
        with urlopen(request, timeout=10) as response:
            assert response.status == 200

    settings = read()
    keys = ['shortPwrBtn', 'longPwrBtn', 'powerChordAction', 'longPressMenuAction',
            'longPressBackAction', 'frontButtonLeftLong', 'frontButtonRightLong', 'sideButtonUpShort',
            'sideButtonUpLong', 'sideButtonDownShort', 'sideButtonDownLong']
    if 'sideButtonChordAction' in settings:
        keys.append('sideButtonChordAction')
    if home:
        keys += ['homeButtonTapAction', 'homeButtonDoubleTapAction', 'homeButtonLongPressAction']
    selected = {}
    original = {}
    for key in keys:
        assert key in settings, f'Missing web shortcut: {key}'
        options = settings[key]['options']
        assert options.count('Rotate Page 180°') == 1, f'Missing or duplicate rotation: {key}'
        selected[key] = options.index('Rotate Page 180°')
        original[key] = settings[key]['value']
    # These large rows used to be silently discarded by the 512-byte serializer.
    assert any(len(json.dumps(settings[key]).encode()) > 512 for key in keys)
    try:
        save(selected)
        reloaded = read()
        for key in keys:
            setting = reloaded[key]
            assert setting['value'] == selected[key], f'Save/reload failed: {key}'
            assert setting['options'][setting['value']] == 'Rotate Page 180°'
        print(f'PASS: {len(keys)} web shortcut catalogs and save/reload; oversized rows preserved')
    finally:
        save(original)


def free_port():
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        return probe.getsockname()[1]


def run_simulator(program, *checks):
    """Serve the web portal from an isolated SD card and pass its address to each check."""
    port = free_port()
    with tempfile.TemporaryDirectory(prefix='orbitink-rotate-') as directory:
        work = Path(directory)
        (work / 'fs_').mkdir()
        env = {key: value for key, value in os.environ.items()
               if not key.startswith(('CROSSPOINT_SIM_', 'ORBITINK_SIMULATOR_SMOKE'))}
        env.update(SDL_VIDEODRIVER='dummy', ORBITINK_SIMULATOR_SMOKE_TEST='1',
                   ORBITINK_SIMULATOR_SMOKE_ROTATE_SHORTCUTS='1', ORBITINK_SIMULATOR_SMOKE_ROTATE_WEB='1',
                   CROSSPOINT_SIM_HTTP_PORT=str(port))
        with open(work / 'simulator.log', 'wb') as log:
            process = subprocess.Popen([str(program)], cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT)
            try:
                deadline = time.monotonic() + 60
                while True:
                    try:
                        with socket.create_connection(('127.0.0.1', port), timeout=0.5):
                            break
                    except OSError:
                        if process.poll() is not None or time.monotonic() >= deadline:
                            raise RuntimeError('Simulator shortcut web server failed to start\n' +
                                               (work / 'simulator.log').read_text(errors='replace')[-4000:])
                        time.sleep(0.2)
                for run in checks:
                    run(f'http://127.0.0.1:{port}')
            finally:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base-url')
    parser.add_argument('--env', default='eego-a4-simulator')
    parser.add_argument('--home', action='store_true')
    args = parser.parse_args()
    if args.base_url:
        check(args.base_url, args.home)
    else:
        run_simulator(ROOT / '.pio/build' / args.env / 'program', lambda url: check(url, args.home))


if __name__ == '__main__':
    main()
