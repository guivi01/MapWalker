"""Run with Python, passing MapWalker.exe and a 24-frame Flux.mwc export."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

exe, sample = map(Path, sys.argv[1:])
data = sample.read_bytes()
n, faces, frames = struct.unpack_from('<III', data, 4)
assert frames == 24
tri = 16 + n*7
motion = tri + faces*9


def change(offset, fmt, value):
    modified = bytearray(data)
    struct.pack_into('<'+fmt, modified, offset, value)
    return modified


with tempfile.TemporaryDirectory() as folder:
    path = Path(folder)/'sample.mwc'

    def check(label, content, accepted=False):
        path.write_bytes(content)
        result = subprocess.run([exe, '--check-character', path], capture_output=True)
        if result.returncode != (0 if accepted else 1) or (accepted and b'Character accepted' not in result.stdout):
            raise AssertionError((label, result.returncode, result.stdout, result.stderr))
        print(label, 'OK')

    check('walk', data, True)
    check('walk and run', change(12, 'I', 48) + data[motion:], True)
    subprocess.run([exe, '--test-character-save', path, Path(folder)/'profile'], check=True)
    print('saved custom character, roster and fallback OK')
    check('truncated', data[:-1])
    check('extra bytes', data+b'x')
    check('bad vertex count', change(4, 'I', 0xffffffff))
    check('unknown joint', change(22, 'B', 14))
    check('invalid index', change(tri, 'H', n))
    check('wide', change(16, 'h', 2000))
    check('tall', change(18, 'h', 3000))
    tiny = bytearray(data)
    for i in range(n):
        struct.pack_into('<h', tiny, 18+7*i, 0)
    check('tiny', tiny)
    check('last frame too deep', change(len(data)-2, 'h', 3000))
    check('oversize file', bytes(5000001))
