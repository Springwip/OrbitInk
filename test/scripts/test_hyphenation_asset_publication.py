#!/usr/bin/env python3
"""Hyphenation pack publication: the static export, its signatures and the release workflow."""
import copy
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import textwrap
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import export_pages_language_assets as pages_export  # noqa: E402
import hyphenation_assets as publisher  # noqa: E402


def bundle(revision='c', text=b'German pack', channel='stable', code='de'):
    prefix = f'snapshots/{revision * 40}/'
    notice = b'Pattern source and notices'
    ref = {'path': prefix + 'source/notice.txt', 'bytes': len(notice), 'sha256': publisher.sha(notice)}
    entry = {'code': code, 'bytes': len(text), 'sha256': publisher.sha(text)}
    catalog = {'schema': 1, 'kind': 'hyphenation', 'channel': channel, 'revision': revision * 40,
               'format': 1, 'requires': 0, 'notices': 'notices.json', 'sources': 'sources.json', 'entries': [entry]}
    files = {ref['path']: notice, prefix + 'hyphenation/' + entry['sha256'] + '.cphyph': text}
    for name in ('notices.json', 'sources.json'):
        files[prefix + name] = publisher.encode({'hyphenation': {code: {'files': [ref]}}})
    return catalog, files


class PagesExportTest(unittest.TestCase):
    """The exported tree uses the device catalog paths."""

    def export(self, output, bundles):
        files, catalogs = pages_export.plan(output, bundles)
        pages_export.write(output, files)
        pages_export.write(output, catalogs)
        return catalogs

    def test_writes_snapshots_and_device_catalog_paths(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp)
            bundles = [bundle(), bundle(revision='e', text=b'Finnish pack', code='fi')]
            catalogs = self.export(output, copy.deepcopy(bundles))
            self.assertEqual(set(catalogs), {'catalogs/stable/hyphenation.json',
                                             'catalogs/stable/hyphenation/fi.json'})
            for _, files in bundles:
                for name, data in files.items():
                    self.assertEqual((output / name).read_bytes(), data)

    def test_channels_are_independent(self):
        self.assertEqual(publisher.catalog_key(bundle(channel='rc')[0]), 'catalogs/rc/hyphenation.json')
        self.assertEqual(publisher.catalog_key(bundle(channel='rc', code='fi')[0]),
                         'catalogs/rc/hyphenation/fi.json')

    def test_translation_and_unknown_catalogs_are_refused(self):
        # Interface languages are built into the firmware: no translation catalog is published.
        catalog = bundle()[0]
        for change in ({'kind': 'translation'}, {'channel': 'beta'}, {'revision': 'x' * 40}):
            with self.subTest(change=change):
                with self.assertRaisesRegex(RuntimeError, 'invalid catalog identity'):
                    publisher.catalog_key(dict(catalog, **change))
        unknown = bundle(code='zz')[0]
        with self.assertRaisesRegex(RuntimeError, 'codes'):
            publisher.catalog_key(unknown)

    def test_republication_keeps_old_snapshot_and_previous_checksum(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp)
            self.export(output, [bundle()])
            old_files = bundle()[1]
            key = self.export(output, [bundle(text=b'German pack v2', revision='d')]).popitem()[0]
            entry = json.loads((output / key).read_bytes())['entries'][0]
            self.assertEqual(entry['sha256'], publisher.sha(b'German pack v2'))
            self.assertEqual(entry['previous'], publisher.sha(b'German pack'))
            for name, data in old_files.items():
                self.assertEqual((output / name).read_bytes(), data)

    def test_collision_aborts_before_writing(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp)
            key = self.export(output, [bundle()]).popitem()[0]
            before = (output / key).read_bytes()
            # Same snapshot path, different bytes: an earlier release's notices were rewritten.
            catalog, files = bundle()
            notice_path = next(name for name in files if name.endswith('source/notice.txt'))
            notice = b'Rewritten notices'
            ref = {'path': notice_path, 'bytes': len(notice), 'sha256': publisher.sha(notice)}
            files[notice_path] = notice
            for name in ('notices.json', 'sources.json'):
                files[f"snapshots/{catalog['revision']}/{name}"] = publisher.encode({'hyphenation': {'de': {'files': [ref]}}})
            with self.assertRaisesRegex(RuntimeError, 'immutable snapshot collision'):
                pages_export.plan(output, [(catalog, files)])
            self.assertEqual((output / key).read_bytes(), before)

    def test_signatures_vouch_for_each_catalog_and_its_indexes(self):
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            key = tmp / 'key.pem'
            subprocess.run(['openssl', 'ecparam', '-name', 'prime256v1', '-genkey', '-noout', '-out', str(key)],
                           check=True, capture_output=True)
            public = tmp / 'public.pem'
            subprocess.run(['openssl', 'ec', '-in', str(key), '-pubout', '-out', str(public)],
                           check=True, capture_output=True)
            bundles = [bundle(), bundle(revision='e', text=b'Finnish pack', code='fi')]
            files, catalogs = pages_export.plan(tmp / 'out', copy.deepcopy(bundles))
            envelopes = pages_export.signatures(bundles, catalogs, key)
            self.assertEqual(set(envelopes), {name + '.sig' for name in catalogs})
            for catalog, payloads in bundles:
                name = publisher.catalog_key(catalog)
                message, _, signature = envelopes[name + '.sig'].rpartition(b'signature=')
                prefix = f"snapshots/{catalog['revision']}/"
                self.assertEqual(message.decode().splitlines(), [
                    'CrossInk signed asset catalog 1',
                    'kind=hyphenation',
                    'catalog=' + publisher.sha(catalogs[name]),
                    'notices=' + publisher.sha(payloads[prefix + 'notices.json']),
                    'sources=' + publisher.sha(payloads[prefix + 'sources.json']),
                ])
                self.assertTrue(signature.endswith(b'\n'))
                (tmp / 'message').write_bytes(message)
                (tmp / 'signature').write_bytes(bytes.fromhex(signature.decode()))
                verified = subprocess.run(['openssl', 'dgst', '-sha256', '-verify', str(public), '-signature',
                                           str(tmp / 'signature'), str(tmp / 'message')], capture_output=True)
                self.assertEqual(verified.returncode, 0, verified.stderr)
            self.assertNotEqual(pages_export.public_key_hex(key), pages_export.firmware_public_key())

    def test_firmware_key_is_the_built_in_one_unless_a_build_overrides_it(self):
        with patch.dict('os.environ', {}, clear=True):
            built_in = pages_export.firmware_public_key()
        self.assertRegex(built_in, r'^04[0-9a-f]{128}$')
        with patch.dict('os.environ', {'ORBITINK_ASSET_CATALOG_KEY': '04' + 'ab' * 64}):
            self.assertEqual(pages_export.firmware_public_key(), '04' + 'ab' * 64)


class HyphenationBundleTest(unittest.TestCase):
    def test_payloads_match_the_release_zip_and_ignore_the_channel(self):
        from package_hyphenation import artifacts
        expected = artifacts(ROOT)
        rc, rc_files = publisher.build_hyphenation('rc')
        stable, stable_files = publisher.build_hyphenation('stable')
        self.assertEqual(rc['revision'], stable['revision'])
        self.assertEqual(rc_files, stable_files)
        for entry in rc['entries']:
            key = f"snapshots/{rc['revision']}/hyphenation/{entry['sha256']}.cphyph"
            self.assertEqual(rc_files[key], expected[f".orbitink/hyphenation/hyph-{entry['code']}.cphyph"])
        publisher.validate_companions(rc, rc_files)


class ReleaseWorkflowTest(unittest.TestCase):
    def jobs(self, filename='release.yml'):
        text = (ROOT / '.github/workflows' / filename).read_text().split('\njobs:\n', 1)[1]
        parts = re.split(r'^  ([a-z0-9-]+):\n', text, flags=re.M)
        return dict(zip(parts[1::2], parts[2::2]))

    def needs(self, job):
        match = re.search(r'^    needs:([^\n]*)\n((?:      - [^\n]*\n)*)', job, re.M)
        self.assertIsNotNone(match)
        return ([match[1].strip()] if match[1].strip() else
                re.findall(r'^      - ([a-z0-9-]+)$', match[2], re.M))

    def test_draft_requires_the_hyphenation_packs_online(self):
        jobs = self.jobs()
        draft, gate = jobs['publish-release'], jobs['check-hyphenation-assets']
        self.assertIn('check-hyphenation-assets', self.needs(draft))
        self.assertIn('build-release', self.needs(gate))
        self.assertIn('scripts/export_pages_language_assets.py', gate)
        self.assertIn('--channel stable', gate)
        self.assertNotIn('contents: write', gate)
        self.assertNotIn('git push', gate)
        self.assertIn('scripts/package_hyphenation_release.py', draft)
        self.assertNotIn('continue-on-error:', draft + gate)
        self.assertNotIn('always()', draft + gate)

    def test_release_stops_unless_only_signature_values_differ(self):
        job = self.jobs()['check-hyphenation-assets']
        step = job.split('      - name: Compare with the packs online\n', 1)[1].split('\n      - name:', 1)[0]
        script = textwrap.dedent(step.split('        run: |\n', 1)[1])
        sig = 'CrossInk signed asset catalog 1\ncatalog={}\nsignature={}\n'
        cases = (('same', {}, True),
                 ('signed again', {'fr.json.sig': sig.format('aa', '02')}, True),
                 ('signature of another catalog', {'fr.json.sig': sig.format('bb', '02')}, False),
                 ('changed catalog', {'fr.json': '{"new": 1}'}, False),
                 ('new pack', {'snapshots/fi.cphyph': 'pack'}, False))
        for name, changes, accepted in cases:
            with self.subTest(case=name), tempfile.TemporaryDirectory() as tmp:
                folder = Path(tmp) / 'hyphenation'
                (folder / 'snapshots').mkdir(parents=True)
                (folder / 'fr.json').write_text('{}')
                (folder / 'fr.json.sig').write_text(sig.format('aa', '01'))
                git = ['git', '-C', tmp, '-c', 'user.name=Test', '-c', 'user.email=test@example.invalid',
                       '-c', 'commit.gpgsign=false']
                for args in (['init', '-q'], ['add', '.'], ['commit', '-qm', 'online']):
                    subprocess.run(git + args, check=True, capture_output=True)
                for path, text in changes.items():
                    (folder / path).write_text(text)
                result = subprocess.run(['bash', '-e', '-c', script], env=dict(os.environ, ASSETS_DIR=tmp),
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode == 0, accepted, result.stdout + result.stderr)

    def test_release_publishes_no_language_pack_or_editor_template(self):
        text = (ROOT / '.github/workflows/release.yml').read_text()
        for gone in ('orbitink-languages-', 'language-template', 'english_template', 'package_languages'):
            self.assertNotIn(gone, text)
        self.assertIn('release-firmware/orbitink-hyphenation-${{ env.ASSET_VERSION }}.zip', text)
        self.assertFalse((ROOT / '.github/workflows/publish-language-assets.yml').exists())

    def test_release_needs_a_green_ci_run_on_its_commit(self):
        # The step's own script, with a fake gh that answers with the given runs.
        job = self.jobs()['prepare-release']
        step = job.split('      - name: Check that CI passed on this commit\n', 1)[1].split('\n      - name:', 1)[0]
        script = textwrap.dedent(step.split('        run: |\n', 1)[1])

        def run(number, conclusion, event='push', branch='develop'):
            return {'run_number': number, 'status': 'completed' if conclusion else 'in_progress',
                    'conclusion': conclusion, 'event': event, 'head_branch': branch}

        cases = (
            ('green', [run(7, 'success')], True),
            ('green after a failed run', [run(7, 'failure'), run(8, 'success')], True),
            ('failed', [run(7, 'failure')], False),
            ('failed after a green run', [run(8, 'failure'), run(7, 'success')], False),
            ('cancelled', [run(7, 'cancelled')], False),
            ('still running', [run(7, None)], False),
            ('never run', [], False),
            ('pull request only', [run(7, 'success', event='pull_request')], False),
            ('other branch only', [run(7, 'success', branch='hotfix/2.1.1')], False),
        )
        with tempfile.TemporaryDirectory() as tmp:
            gh = Path(tmp) / 'gh'
            gh.write_text('#!/bin/sh\ncase "$2" in *"head_sha=abc123"*) cat "$RUNS" ;; *) exit 1 ;; esac\n')
            gh.chmod(0o755)
            answer = Path(tmp) / 'runs.json'
            env = dict(os.environ, PATH=f"{tmp}:{os.environ['PATH']}", RUNS=str(answer), GITHUB_SHA='abc123',
                       GITHUB_REPOSITORY='owner/repo', GITHUB_REF_NAME='develop')
            for name, runs, accepted in cases:
                with self.subTest(ci=name):
                    answer.write_text(json.dumps({'workflow_runs': runs}))
                    result = subprocess.run(['bash', '-c', script], env=env, capture_output=True, text=True)
                    self.assertEqual(result.returncode == 0, accepted, result.stdout + result.stderr)

    def test_release_builds_and_drafts_from_the_run_commit_only(self):
        # release.yml has no source-commit input: every job checks out the commit the run
        # was started on, and the draft and its tag point at that same commit.
        text = (ROOT / '.github/workflows/release.yml').read_text()
        self.assertNotIn('source_commit', text)
        jobs = self.jobs()
        for name, job in jobs.items():
            with self.subTest(job=name):
                self.assertIn('uses: actions/checkout@', job)
                self.assertNotRegex(job, r'(?m)^\s+ref:', 'a checkout must not leave the run commit')
        draft = jobs['publish-release']
        self.assertIn('target_commitish: ${{ github.sha }}', draft)
        self.assertIn('at commit ${{ github.sha }}', draft)
        self.assertIn('draft: true', draft)
        for name in ('build-release', 'check-hyphenation-assets', 'publish-release'):
            self.assertIn('prepare-release', self.needs(jobs[name]))

    def test_release_check_executes_version_branch_and_tag_rules(self):
        # Run the real check step against a local "origin": no network, no release.
        step = self.jobs()['prepare-release'].split(
            '      - name: Check the version, the branch and the tag\n', 1)[1]
        script = textwrap.dedent(step.split('        run: |\n', 1)[1].split('\n      - ', 1)[0])
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            origin, work = root / 'origin.git', root / 'work'
            git = ['git', '-c', 'user.name=Release test', '-c',
                   'user.email=release-test@example.invalid', '-c', 'commit.gpgsign=false']

            def run(*args):
                subprocess.run(git + ['-C', str(work), *args], check=True, capture_output=True)

            def commit(name, message):
                (work / name).write_text(message)
                run('add', name)
                run('commit', '-qm', message)

            subprocess.run(['git', 'init', '-q', '--bare', str(origin)], check=True)
            subprocess.run(['git', 'init', '-q', str(work)], check=True)
            run('remote', 'add', 'origin', str(origin))
            commit('src.cpp', 'source')
            run('tag', 'v0.1.0-beta.1')
            # 2.1.0-rc.1 published (annotated tag), then a later code change: 2.1.0 is no
            # longer the candidate's code. 2.2.0-rc.1 (lightweight tag) is followed only by
            # Markdown: 2.2.0 still ships the candidate's code.
            run('tag', '-a', '-m', 'rc', 'v2.1.0-rc.1')
            commit('src.cpp', 'fix after the candidate')
            run('tag', 'v2.2.0-rc.1')
            commit('CHANGELOG.md', 'notes')
            commit('README.md', 'readme')
            run('push', '-q', 'origin', '--tags')
            cases = (
                ('0.1.0-alpha.2', 'develop', True, ''),
                ('v0.1.0-beta.2', 'develop', True, ''),
                ('0.1.0-rc.1', 'develop', True, ''),
                # Numbering decided by the maintainer on 17/12/2026 (CrossPoint's numbers):
                # betas 2.1.0-beta.N and candidates 2.1.0-rc.N. Since 20/12/2026 develop is
                # the only branch: the stable is built from develop too, on the code of a
                # published candidate.
                ('2.1.0-beta.3', 'develop', True, ''),
                ('2.1.0-rc.2', 'develop', True, ''),
                ('2.2.0', 'develop', True, 'ships the code of release candidate v2.2.0-rc.1'),
                ('v2.2.0', 'develop', True, 'ships the code of release candidate v2.2.0-rc.1'),
                ('2.1.0', 'develop', False, 'needs a published release candidate'),
                ('2.3.0', 'develop', False, 'needs a published release candidate'),
                ('2.1.0-beta.3', 'main', False, 'built from develop'),
                ('2.2.0', 'main', False, 'built from develop'),
                ('0.3.0', 'develop', True, ''),
                ('v0.3.1', 'develop', True, ''),
                ('1.0.0-rc.1', 'develop', True, ''),
                ('1.0.0', 'develop', False, 'needs a published release candidate'),
                ('0.1.0-beta.2', 'main', False, 'built from develop'),
                # Urgent fix of a stable version: only from its own hotfix/X.Y.Z branch.
                ('2.1.1-rc.1', 'hotfix/2.1.1', True, ''),
                ('2.2.0', 'hotfix/2.2.0', True, 'ships the code of release candidate v2.2.0-rc.1'),
                ('2.1.1-rc.1', 'hotfix/2.1.2', False, 'built from develop'),
                ('2.1.1-rc.1', 'feature/x', False, 'built from develop'),
                ('0.1.0-beta.1', 'develop', False, 'already exists'),
                ('2.1.0-rc.1', 'develop', False, 'already exists'),
                ('0.1.0-rc1', 'develop', False, 'is not X.Y.Z'),
                ('0.1.0+bookorbit.1', 'develop', False, 'is not X.Y.Z'),
                ('0.1', 'develop', False, 'is not X.Y.Z'),
            )
            for version, branch, ok, message in cases:
                with self.subTest(version=version, branch=branch):
                    env = dict(os.environ, VERSION_INPUT=version, GITHUB_REF_NAME=branch)
                    result = subprocess.run(['bash', '-e', '-c', script], cwd=work, env=env,
                                            capture_output=True, text=True)
                    self.assertEqual(result.returncode == 0, ok, result.stdout + result.stderr)
                    self.assertIn(message, result.stdout)

            # A rename to Markdown also removes a source file from the candidate.
            run('mv', 'src.cpp', 'archived.md')
            run('commit', '-qm', 'move a source file to Markdown')
            env = dict(os.environ, VERSION_INPUT='2.2.0', GITHUB_REF_NAME='develop')
            result = subprocess.run(['bash', '-e', '-c', script], cwd=work, env=env,
                                    capture_output=True, text=True)
            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertIn('needs a published release candidate', result.stdout)

    def test_zero_versions_are_prereleases_never_latest(self):
        # A 0.Y.Z beta must never become the latest (stable) release: stable OTA reads
        # /releases/latest.
        draft = self.jobs()['publish-release']
        prerelease = re.search(r'^\s+prerelease: \$\{\{ (.*) \}\}$', draft, re.M)
        latest = re.search(r'^\s+make_latest: \$\{\{ !\((.*)\) \}\}$', draft, re.M)
        self.assertIsNotNone(prerelease)
        self.assertIsNotNone(latest)
        self.assertEqual(prerelease[1], latest[1])
        for marker in ("startsWith(env.RELEASE_VERSION, '0.')", "'-alpha'", "'-beta'", "'-rc'"):
            self.assertIn(marker, prerelease[1])


if __name__ == '__main__':
    unittest.main()
