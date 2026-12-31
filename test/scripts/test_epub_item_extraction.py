#!/usr/bin/env python3
"""Run the production extraction of a book file to the card against card faults."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
source = (ROOT / 'lib/Epub/Epub.cpp').read_text()
start = source.index('bool Epub::extractItemToFile(')
end = source.index('namespace {', start)
with tempfile.TemporaryDirectory(prefix='orbitink-item-extraction-') as tmp:
    build = Path(tmp)
    (build / 'ItemExtraction.inc').write_text(source[start:end])
    executable = build / 'test'
    compiler = shlex.split(os.environ.get('CXX', 'c++'))
    sanitizers = ['-fsanitize=address,undefined'] if os.environ.get('ORBITINK_TEST_SANITIZERS') == '1' else []
    subprocess.run([*compiler, '-std=c++20', '-Wall', '-Wextra', *sanitizers, '-I' + str(build),
                    '-I' + str(ROOT / 'test/support/fault_storage'),
                    str(ROOT / 'test/epub_item_extraction/ItemExtractionTest.cpp'), '-o', str(executable)], check=True)
    subprocess.run([str(executable)], check=True)

print('PASS: a book file reaches the card whole or not at all')
