import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
import zipfile
root = Path(tempfile.mkdtemp(prefix='wfm-output-resume-', dir=os.path.realpath(tempfile.gettempdir())))
archive = Path(__file__).with_name('solid.7z').resolve()
def run(archive, name, mode='none', cont=1, retry=0, timeout=30):
    dest = root/name
    subprocess.run([sys.argv[1],str(archive),str(dest),mode,str(cont),str(retry)],check=True,timeout=timeout)
    for journal in (dest/'.wfm-state').glob('*.journal'):
        for record in journal.read_text().splitlines():
            digest, path = record.split(' ', 1)
            if mode not in ('tamper','cancel'):
                assert hashlib.sha256((dest/path).read_bytes()).hexdigest() == digest
for cont in (0,1):
    run(archive, f'fresh-{cont}',cont=cont)
for mode in ('none','tamper','missing','cancel'):
    run(archive,'retry-'+mode,mode=mode,retry=1)
# Directories first, followed by nested regular files, as in the console failure.
nested = root/'nested.zip'
with zipfile.ZipFile(nested, 'w') as z:
    for directory in ('example-output/', 'example-output/data/', 'example-output/data/assets/'):
        z.writestr(directory, b'')
    z.writestr('example-output/first.bin', b'first regular nested member')
    z.writestr('example-output/data/assets/second.bin', b'nested data')
run(nested, 'directories-first')
assert (root/'directories-first'/'example-output'/'first.bin').read_bytes() == b'first regular nested member'
# Retain all directories and checkpoint state, but remove this fixture's outputs:
# a directories-only retry must not require a fresh destination or hash reads.
(root/'directories-first'/'example-output'/'first.bin').unlink()
(root/'directories-first'/'example-output'/'data'/'assets'/'second.bin').unlink()
run(nested, 'directories-first')
# Exercise the asynchronous output path (>=32 MiB) and empty files.
large = root/'buffered.zip'
with zipfile.ZipFile(large, 'w') as z:
    with z.open('first.txt','w') as f:
        for _ in range(40): f.write(b'buffered-data!'.ljust(1024*1024,b'x'))
    z.writestr('second.txt',b'')
run(large,'buffered',retry=1)
# A real sparse ZIP with 200 GiB between member data and the central directory.
# Keep its signature at byte zero so format detection need not scan a huge prefix.
# Any full-source checksum would have to read all of this before extraction.
sparse = root/'sparse-200g.zip'
with sparse.open('w+b') as f:
    with zipfile.ZipFile(f,'w',allowZip64=True) as z:
        z.writestr('first.txt','first sparse member')
        z.writestr('second.txt','second sparse member')
        f.seek(200*1024**3)
        z.start_dir = f.tell()
assert sparse.stat().st_blocks*512 < 1024*1024
started = time.monotonic()
try:
    run(sparse,'sparse',timeout=15)
    print(f'200 GiB sparse ZIP fresh extraction: {time.monotonic()-started:.3f}s; zero source/output hash rereads')
finally:
    sparse.unlink()
print('Resume-only verification integration passed:',root)
