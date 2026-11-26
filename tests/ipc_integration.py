#!/usr/bin/env python3
"""Exercise the real helper over its local socket. Test artifacts stay in TMPDIR."""
import fcntl
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time
import zipfile

SOCKET = str(Path(tempfile.gettempdir()) / ('wfm-ipc-%d.sock' % os.getpid()))
LOCK = str(Path(tempfile.gettempdir()) / ('wfm-ipc-%d.lock' % os.getpid()))
U32 = lambda n: struct.pack('>I', n)

def tlv(kind, value):
    return U32(kind) + U32(len(value)) + value

def payload(src, dst, fields=b''):
    a, b = os.fsencode(src), os.fsencode(dst)
    return struct.pack('>IIIIII', 0, 0, 1, 0, len(a), len(b)) + a + b + fields

def send(sock, kind, ident, data=b''):
    sock.sendall(struct.pack('>4sHHIQ', b'W7HP', kind, 0, len(data), ident) + data)

def readn(sock, size):
    data = b''
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk: raise RuntimeError('helper closed connection')
        data += chunk
    return data

def recv(sock):
    magic, kind, flags, size, ident = struct.unpack('>4sHHIQ', readn(sock, 20))
    assert magic == b'W7HP' and flags == 0
    return kind, ident, readn(sock, size)

def run(sock, ident, data, expected):
    send(sock, 10, ident, data)
    events = []
    while True:
        kind, rid, body = recv(sock)
        assert rid == ident
        events.append(kind)
        if kind in (24, 25):
            if kind == 25:
                n, m = struct.unpack('>II', body[:8])
                code, message = body[8:8+n].decode(), body[8+n:8+n+m].decode()
            else: code, message = 'done', ''
            assert code == expected, (ident, events, code, message)
            return events

def main():
    # Never start a second daemon over a live instance.
    lock = open(LOCK, 'a+')
    try: fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError: raise RuntimeError('helper is already running; refusing to replace it')
    fcntl.flock(lock, fcntl.LOCK_UN)
    root = Path(tempfile.mkdtemp(prefix='wfm-ipc-test-', dir=os.path.realpath(tempfile.gettempdir())))
    logs = root / 'logs'; logs.mkdir(mode=0o700)
    archive = root / 'input.zip'
    with zipfile.ZipFile(archive, 'w') as z: z.writestr('hello.txt', 'original contents')
    env = dict(os.environ, WFM_LOG_DIR=str(logs), WFM_HELPER_SOCKET_PATH=SOCKET, WFM_HELPER_LOCK_PATH=LOCK); env.pop('WFM_CONTINUE', None); env.pop('WFM_THREADS', None)
    proc = subprocess.Popen([os.path.abspath(sys.argv[1])], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    try:
        for _ in range(100):
            if proc.poll() is not None: raise RuntimeError(proc.stderr.read().decode())
            try:
                sock = socket.socket(socket.AF_UNIX); sock.connect(SOCKET); break
            except OSError: sock.close(); time.sleep(.05)
        else: raise RuntimeError('helper did not start')
        sock.settimeout(20)
        send(sock, 1, 1); assert recv(sock) == (2, 1, b'')
        run(sock, 2, payload(archive, root/'legacy'), 'done')
        assert (root/'legacy'/'hello.txt').read_text() == 'original contents'
        run(sock, 7, payload(archive, root/'legacy'), 'done')
        assert (root/'legacy'/'.wfm-state').is_dir()
        opts = tlv(2, b'\x01') + tlv(3, U32(2)) + tlv(999, b'future')
        dest = root/'continue'
        run(sock, 3, payload(archive, dest, opts), 'done')
        run(sock, 4, payload(archive, dest, opts), 'done')
        run(sock, 5, payload(archive, dest, opts), 'done')
        (dest/'hello.txt').write_text('tampered')
        run(sock, 6, payload(archive, dest, opts), 'archive_overwrite_required')
        assert (dest/'hello.txt').read_text() == 'tampered'
        for i, malformed in enumerate((b'\x00', tlv(2, b'\x02'), tlv(3, U32(33)), U32(99)+U32(4)+b'x'), 10):
            run(sock, i, payload(archive, root/'bad', malformed), 'invalid_request')
        for i, names in enumerate((('same.txt', 'same.txt'), ('dir/file', 'dir\\file'), ('node/', 'node')), 60):
            duplicate = root / ('duplicate-%d.zip' % i)
            import warnings
            with warnings.catch_warnings(), zipfile.ZipFile(duplicate, 'w') as z:
                warnings.simplefilter('ignore', UserWarning)
                z.writestr('leading.txt', 'valid')
                z.writestr(names[0], 'first'); z.writestr(names[1], 'second')
            for cont in (0, 1):
                target = root / ('duplicate-%d-%d' % (i, cont))
                run(sock, i * 2 + cont, payload(duplicate, target, tlv(2, bytes([cont]))), 'archive_unsafe_path')
                assert not [p for p in target.iterdir() if p.name != '.wfm-state']
        # Unsupported continuation names keep ordinary extraction, with explicit logging.
        import tarfile, io
        compound = root/'fallback.tar.gz'
        with tarfile.open(compound, 'w:gz') as t:
            info = tarfile.TarInfo('inside.txt'); info.size = 7
            t.addfile(info, io.BytesIO(b'content'))
        run(sock, 75, payload(compound, root/'compound'), 'done')
        assert (root/'compound'/'inside.txt').read_bytes() == b'content'
        assert not (root/'compound'/'.wfm-state').exists()
        solid = Path(__file__).with_name('solid.7z').resolve()
        assert solid.read_bytes().startswith(bytes.fromhex('377abcaf271c'))
        for threads in (1, 4):
            solid_dest = root / ('solid-%d' % threads)
            solid_opts = tlv(2, b'\x01') + tlv(3, U32(threads))
            run(sock, 30 + threads, payload(solid, solid_dest, solid_opts), 'done')
            journal_path = next((solid_dest / '.wfm-state').glob('*.journal'))
            journal_inode = journal_path.stat().st_ino
            run(sock, 40 + threads, payload(solid, solid_dest, solid_opts), 'done')
            assert journal_path.stat().st_ino == journal_inode
            assert (solid_dest / 'first.txt').read_text() == 'first content' * 1000
        # A damaged private tail must fail closed without modifying completed output.
        solid_dest = root / 'solid-1'
        journal = next((solid_dest / '.wfm-state').glob('*.journal'))
        with journal.open('ab') as f: f.write(b'partial')
        before = (solid_dest / 'first.txt').read_bytes()
        run(sock, 50, payload(solid, solid_dest, tlv(2, b'\x01')), 'archive_io_error')
        assert (solid_dest / 'first.txt').read_bytes() == before
        # A different source cannot bless files from another journal.
        other = root / 'other.zip'
        with zipfile.ZipFile(other, 'w') as z: z.writestr('first.txt', 'unrelated')
        run(sock, 51, payload(other, root / 'solid-4', tlv(2, b'\x01')), 'archive_overwrite_required')
        assert (root / 'solid-4' / 'first.txt').read_text() == 'first content' * 1000
        # Real encrypted archive over public IPC; synthetic password never in argv.
        import shutil
        secret = '  synthetic-sidecar-secret  '
        encrypted = root/'encrypted.part.7z'
        fixture_dir = root/'encrypted-input'; fixture_dir.mkdir()
        (fixture_dir/'hello.txt').write_text('encrypted IPC contents')
        created = subprocess.run([shutil.which('7zz') or '7zz', 'a', '-p', '-mhe=on', str(encrypted), 'hello.txt'], cwd=fixture_dir, input=(secret+'\n'+secret+'\n').encode(), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        assert created.returncode == 0, 'encrypted fixture creation failed'
        sidecar = encrypted.with_suffix('.txt')
        sidecar.write_text(secret+'\r\nignored\n')
        run(sock, 80, payload(encrypted, root/'sidecar-ipc'), 'done')
        assert (root/'sidecar-ipc'/'hello.txt').read_text() == 'encrypted IPC contents'
        sidecar.write_text('wrong synthetic password\n')
        # Explicit password is embedded in the protocol, never command arguments.
        a, b, p = os.fsencode(encrypted), os.fsencode(root/'explicit-ipc'), secret.encode()
        explicit = struct.pack('>IIII', 0, len(p), 1, 0)+p+U32(len(a))+U32(len(b))+a+b
        run(sock, 81, explicit, 'done')
        run(sock, 82, payload(encrypted, root/'wrong-ipc'), 'archive_bad_password')
        sidecar.unlink()
        run(sock, 83, payload(encrypted, root/'missing-ipc'), 'archive_password_required')
        assert proc.poll() is None
        files = list(logs.iterdir()); assert files
        assert all(secret not in p.read_text() and 'wrong synthetic password' not in p.read_text() for p in files)
        assert all(p.stat().st_mode & 0o777 == 0o600 for p in files)
        assert all(p.suffix == '.txt' for p in files)
        lines = [line for p in files for line in p.read_text().splitlines()]
        assert all(not line.startswith('{') for line in lines)
        for label in ('discovered', 'started', 'completed', 'verify_started', 'verified', 'continue_fallback'):
            assert any('Event: ' + label + ', Path: ' in line for line in lines), label
        # Fresh extraction does no verification reread; retry verifies the remnant.
        fresh_log = next(logs.glob('task-*-2-*.txt')).read_text()
        retry_log = next(logs.glob('task-*-7-*.txt')).read_text()
        assert 'Event: verify_started,' not in fresh_log
        assert retry_log.count('Event: verified,') == 1
        assert retry_log.count('Event: skipped,') == 1
        os.chmod(logs, 0o755)
        run(sock, 20, payload(archive, root/'denied'), 'archive_io_error')
        os.chmod(logs, 0o700)
        for i in range(128 - len(list(logs.iterdir()))): (logs / ('user-%03d' % i)).write_text('keep')
        run(sock, 21, payload(archive, root/'full'), 'archive_io_error')
        assert (logs/'user-000').read_text() == 'keep'
        sock.close()
        print('IPC integration passed; artifacts:', root)
    finally:
        proc.terminate()
        try: proc.wait(timeout=5)
        except subprocess.TimeoutExpired: proc.kill(); proc.wait()
        lock.close()

if __name__ == '__main__': main()
