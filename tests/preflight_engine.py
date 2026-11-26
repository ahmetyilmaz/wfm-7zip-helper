#!/usr/bin/env python3
"""Public engine regressions for duplicate paths and continuation space checks."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import warnings
import zipfile

runner = os.path.abspath(sys.argv[1])
root = Path(tempfile.mkdtemp(prefix='wfm-preflight-'))
mode = sys.argv[2] if len(sys.argv) > 2 else 'all'
if mode in ('duplicate', 'all'):
    for name, entries in {
        'exact': [('same.txt', b'first'), ('same.txt', b'second')],
        'slashes': [('folder/file.txt', b'first'), ('folder\\file.txt', b'second')],
        'directory-file': [('node/', b''), ('node', b'file')],
    }.items():
        archive = root / (name + '.zip')
        with warnings.catch_warnings(), zipfile.ZipFile(archive, 'w') as z:
            warnings.simplefilter('ignore', UserWarning)
            z.writestr('leading.txt', b'valid')
            for path, data in entries: z.writestr(path, data)
        for option_mode in range(4):
            dest = root / ('%s-%d' % (name, option_mode)); dest.mkdir()
            subprocess.run([runner, 'duplicate', str(archive), str(dest), str(option_mode)], check=True)
            assert not [p for p in dest.iterdir() if p.name != '.wfm-state'], list(dest.iterdir())
if mode in ('space', 'all'):
    archive = root / 'space.zip'
    with zipfile.ZipFile(archive, 'w') as z:
        z.writestr('first.txt', b'A' * 100); z.writestr('second.txt', b'B' * 100)
    for space in (150, 99):
        dest = root / ('space-%d' % space); dest.mkdir()
        subprocess.run([runner, 'space', str(archive), str(dest), str(space)], check=True)
        assert (dest / 'first.txt').read_bytes() == b'A' * 100
        assert ((dest / 'second.txt').read_bytes() == b'B' * 100) if space == 150 else not (dest / 'second.txt').exists()
        assert not list(dest.glob('.wfm-part-*'))
print('preflight engine tests passed; artifacts:', root)
