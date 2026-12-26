#!/usr/bin/env python3
"""The screens that work_test drew (work_*.ppm) as PNG files, 2 x 2 pixels each.  shots.py BUILD_DIR OUT_DIR"""
import glob, os, struct, sys, zlib
SCALE = 2


def png(path, rgb, w, h):
    rows = b''.join((b'\0' + b''.join(rgb[(y * w + x) * 3:(y * w + x) * 3 + 3] * SCALE for x in range(w))) * SCALE for y in range(h))
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    with open(path, 'wb') as f: f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w * SCALE, h * SCALE, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


src, out = sys.argv[1:3]
os.makedirs(out, exist_ok=True)
files = sorted(glob.glob(os.path.join(src, 'work_*.ppm')))
for p in files:
    d = open(p, 'rb').read(); head = b'P6\n240 135\n255\n'
    assert d.startswith(head) and len(d) == len(head) + 240 * 135 * 3, p
    png(os.path.join(out, os.path.basename(p)[5:-4].replace('_', '-') + '.png'), d[len(head):], 240, 135)
print('%d screens in %s' % (len(files), out))
