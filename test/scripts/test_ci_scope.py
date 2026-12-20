import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts'))
import ci_scope


class ScopeTest(unittest.TestCase):
    def git(self, *args):
        return subprocess.check_output(['git', '-c', 'user.name=CI', '-c', 'user.email=ci@example.invalid',
                                        '-c', 'commit.gpgsign=false', *args], text=True).strip()

    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        os.chdir(directory.name)
        self.git('init', '-q')
        self.commit('main.cpp')
        self.base = self.git('rev-parse', 'HEAD')

    def commit(self, *files):
        for name in files:
            path = Path(name)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('test')
        self.git('add', '-A')
        self.git('commit', '-qm', 'check')

    def test_docs(self):
        self.commit('README.md', 'README.fr.md', 'docs/project/plan.md')
        self.assertTrue(ci_scope.docs_only(self.base))
        self.assertFalse(ci_scope.docs_only('0' * 40))
        self.commit('CHANGELOG.md')
        self.assertFalse(ci_scope.docs_only(self.base))

    def test_rename_from_code(self):
        Path('main.cpp').rename('README.md')
        self.commit()
        self.assertFalse(ci_scope.docs_only(self.base))

    def test_mixed_and_release_inputs(self):
        self.commit('docs/languages.md', 'README.md')
        self.assertFalse(ci_scope.docs_only(self.base))
        parent = self.git('rev-parse', 'HEAD')
        self.commit('README.fr.md', 'src/new.cpp')
        self.assertFalse(ci_scope.docs_only(parent))

    def test_links(self):
        path = Path('README.md')
        path.write_text('[code](main.cpp#section)\n```\n[x](example)\n```')
        ci_scope.check_links(path)
        path.write_text('<img src="gone.png">')
        with self.assertRaises(SystemExit):
            ci_scope.check_links(path)

    @patch.dict(os.environ, GITHUB_API_URL='https://example.invalid', GITHUB_REPOSITORY='o/r', GH_TOKEN='test')
    @patch('ci_scope.urllib.request.urlopen')
    def test_previous_runs(self, fetch):
        for states, expect in [(['success', 'success'], True), (['success'], False),
                               (['failure', 'success'], False), (['success', None], False)]:
            jobs = [{'path': f'.github/workflows/{name}.yml', 'head_sha': self.base, 'conclusion': state}
                    for name, state in zip(('ci', 'metalio'), states)]
            fetch.return_value = io.StringIO(json.dumps({'workflow_runs': jobs}))
            self.assertEqual(ci_scope.green_base(self.base), expect)
        fetch.side_effect = TimeoutError()
        self.assertFalse(ci_scope.green_base(self.base))


if __name__ == '__main__':
    unittest.main()
