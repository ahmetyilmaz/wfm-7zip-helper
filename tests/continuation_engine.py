#!/usr/bin/env python3
"""Exercise continuation through the public engine API using a real solid 7z."""
import os
from pathlib import Path
import subprocess
import shutil
import zipfile
import sys
import tempfile

fixture = Path(__file__).with_name("solid.7z").resolve()
assert fixture.read_bytes().startswith(bytes.fromhex("377abcaf271c"))
root = Path(tempfile.mkdtemp(prefix="wfm-engine-"))
for threads in (1, 4):
    dest = root / str(threads)
    dest.mkdir()
    subprocess.run([os.path.abspath(sys.argv[1]), str(fixture), str(dest), str(threads)], check=True, env=os.environ.copy())
for mode in ("mutate", "swap"):
    source = root / (mode + ".7z")
    shutil.copyfile(fixture, source)
    dest = root / (mode + "-dest")
    dest.mkdir()
    replacement = root / "replacement.7z"
    with zipfile.ZipFile(replacement, 'w') as z:
        z.writestr('second.txt', 'unrelated')
    subprocess.run([os.path.abspath(sys.argv[1]), str(source), str(dest), '1', mode if mode == 'mutate' else str(replacement)], check=True, env=os.environ.copy())
    assert (dest / 'first.txt').read_text() == 'first content' * 1000
    second = dest / 'second.txt'
    assert not second.exists() or second.read_text() == 'second content' * 1000
print("solid engine tests passed; artifacts:", root)
