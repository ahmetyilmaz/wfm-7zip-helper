#!/usr/bin/env python3
"""Real encrypted archive coverage at the public engine API; secrets use stdin."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

SECRET = '  synthetic-sidecar-secret  '
root = Path(tempfile.mkdtemp(prefix='wfm-password-', dir=os.path.realpath(tempfile.gettempdir())))
(root/'content').mkdir()
(root/'content'/'hello.txt').write_bytes(b'encrypted fixture contents')
archive = root/'name.part.7z'
created = subprocess.run([shutil.which('7zz') or '7zz', 'a', '-p', '-mhe=on', str(archive), 'hello.txt'], cwd=root/'content', input=(SECRET+'\n'+SECRET+'\n').encode(), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
assert created.returncode == 0, 'encrypted fixture creation failed'
sidecar = archive.with_suffix('.txt')
sidecar.write_bytes((SECRET+'\r\nignored second line\n').encode())
for cont in (0, 1, 2):
    dest = root/('output-%d' % cont)
    run = subprocess.run([os.path.abspath(sys.argv[1]), str(archive), str(dest), str(cont)], input=b'\n', stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert run.returncode == 0, 'engine crashed'
    assert run.stdout.splitlines()[0] == b'0', run.stdout
    assert (dest/'hello.txt').read_bytes() == b'encrypted fixture contents'
    assert SECRET.encode() not in run.stdout+run.stderr
def check(label, expected, explicit=''):
    dest = root/label
    run = subprocess.run([os.path.abspath(sys.argv[1]), str(archive), str(dest), '1'], input=(explicit+'\n').encode(), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert run.returncode == 0, label+' crashed'
    assert run.stdout.splitlines()[0] == str(expected).encode(), (label, run.stdout)
    assert SECRET.encode() not in run.stdout+run.stderr
    if expected == 0: assert (dest/'hello.txt').read_bytes() == b'encrypted fixture contents'
    else: assert not (dest/'hello.txt').exists()
# Explicit nonempty passwords must bypass even invalid sidecars.
sidecar.unlink(); sidecar.mkdir()
check('explicit-precedence', 0, SECRET)
check('invalid-directory', 9)
sidecar.rmdir(); sidecar.symlink_to(root/'missing-target')
check('invalid-symlink', 9)
sidecar.unlink(); os.mkfifo(sidecar)
check('invalid-fifo', 9)
sidecar.unlink()
check('missing', 2)
sidecar.write_bytes(b'wrong synthetic password\n')
check('wrong', 3)
sidecar.write_bytes(b'')
check('empty', 2)
sidecar.write_bytes(b'\xff\n')
check('invalid-utf8', 9)
sidecar.write_bytes(b'embedded\0nul\n')
check('invalid-nul', 9)
sidecar.write_bytes(b'x'*4097)
check('oversized', 9)
sidecar.write_bytes((SECRET+'\n').encode()+b'x'*(4096-len(SECRET)-1))
check('maximum-size', 0)
print('Encrypted sidecar engine tests passed; artifacts:', root)
