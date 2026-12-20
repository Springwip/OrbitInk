"""Choose the short CI path only for a known docs-only push on a green base."""
import json
import os
from pathlib import Path
import re
import subprocess
import urllib.error
import urllib.request
from urllib.parse import unquote, urlsplit


def docs_only(before):
    # A shallow checkout contains HEAD and its parents. Unknown ranges, including
    # multi-commit pushes, get the full suite. Never infer scope from the last commit.
    if not re.fullmatch('[0-9a-f]{40}', before):
        return False
    parents = subprocess.check_output(['git', 'show', '-s', '--format=%P', 'HEAD'], text=True)
    if parents.strip() != before:
        return False
    diff = subprocess.check_output(['git', 'diff', '--name-only', '--no-renames', '-z', before, 'HEAD'])
    paths = [os.fsdecode(x) for x in diff.split(b'\0') if x]
    return bool(paths) and all(document(path) for path in paths)


def document(path):
    # languages.md is shipped inside the SD hyphenation package.
    allowed = path in ('README.md', 'README.fr.md', 'CHANGELOG.md', 'SCOPE.md') or (
        path.startswith('docs/') and path.endswith('.md') and path != 'docs/languages.md')
    p = Path(path)
    return allowed and p.is_file() and not p.is_symlink()


def green_base(sha):
    # Never hide an earlier failed or unfinished run behind a documentation push.
    url = f"{os.environ['GITHUB_API_URL']}/repos/{os.environ['GITHUB_REPOSITORY']}/actions/runs"
    request = urllib.request.Request(
        f'{url}?branch=develop&event=push&head_sha={sha}',
        headers={'Authorization': 'Bearer ' + os.environ['GH_TOKEN']})
    try:
        with urllib.request.urlopen(request, timeout=10) as response:
            runs = json.load(response)['workflow_runs']
        required = {'.github/workflows/ci.yml', '.github/workflows/metalio.yml'}
        results = [r for r in runs if r['path'] in required and r['head_sha'] == sha]
        return {r['path'] for r in results} == required and all(r['conclusion'] == 'success' for r in results)
    except (OSError, ValueError, KeyError, TypeError):
        print('Unable to confirm previous checks. Running all jobs.')
        return False


def check_links(path):
    # Check local Markdown links and HTML images outside fenced examples.
    text = re.sub(r'(?ms)^```.*?^```[^\n]*', '', path.read_text(encoding='utf-8'))
    for link in re.findall(r'(?:\]\(|<img\b[^>]*?src=")([^\s)"]+)', text):
        url = urlsplit(link)
        if url.scheme or url.netloc or not url.path:
            continue
        target = unquote(url.path)
        dest = Path(target.lstrip('/')) if target.startswith('/') else path.parent / target
        if not dest.exists():
            raise SystemExit(f'{path}: missing local target {link}')


def main():
    before = os.environ.get('BEFORE', '')
    short = os.environ['GITHUB_EVENT_NAME'] == 'push' and docs_only(before) and green_base(before)
    if short:
        changed = subprocess.check_output(['git', 'diff', '--name-only', '-z', before, 'HEAD'])
        for name in changed.split(b'\0'):
            if name:
                check_links(Path(os.fsdecode(name)))
    print('Documentation only' if short else 'Full validation')
    with open(os.environ['GITHUB_OUTPUT'], 'a') as output:
        print(f'docs={str(short).lower()}', file=output)


if __name__ == '__main__':
    main()
