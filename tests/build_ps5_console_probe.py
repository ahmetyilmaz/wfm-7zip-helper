#!/usr/bin/env python3
"""Build the opt-in one-shot PS5 console probe; never upload or launch it."""
import glob
import os
from pathlib import Path
import subprocess
import sys
import tempfile
root = Path(__file__).resolve().parent.parent
sdk = Path(os.environ['PS5_PAYLOAD_SDK'])
output = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory(prefix='wfm-console-probe-', dir=os.environ['TMPDIR']) as temp:
    data = (root/'tests/solid.7z').read_bytes()
    (Path(temp)/'ps5_probe_fixture.h').write_text('static const unsigned char fixture[] = {'+','.join(str(x) for x in data)+'};\n')
    bundle = root/'CPP/7zip/Bundles/WfmHelper/_o_ps5/release'
    objects = sorted(glob.glob(str(bundle/'engine/*.o')))+sorted(glob.glob(str(bundle/'unrar/*.o')))
    if not objects:
        raise SystemExit('Build the helper with make ps5 first')
    subprocess.run([str(sdk/'bin/prospero-clang++'),'-I'+temp,'-DWFM_PLATFORM_PS5=1','-Oz','-Wall','-Wextra','-Werror','-fno-exceptions','-fno-rtti',str(root/'tests/ps5_console_probe.cpp'),*objects,'-Wl,--gc-sections','-lpthread','-o',str(output)],check=True)
print(output)
