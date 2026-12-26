#!/usr/bin/env python3
"""Picture of the instrument's screen.  screen.py out.png [SCALE]
Only reads: the measurement goes on.  Exit code 3 = the instrument is not connected."""
import os, struct, sys, time, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

def decode(lines):
    """lines of the command "shot" -> 240 * 135 RGB565 numbers"""
    px, piece, at, total = [None] * 32400, None, 0, 0
    for l in lines:
        if l.startswith('S '): piece, at = [int(i) for i in l.split()[1:]], 0
        elif l.startswith('E sum='):
            if int(l[6:]) != total & 0xFFFFFFFF or None in px: raise ValueError('damaged picture')
            return px
        elif piece and l and len(l) % 6 == 0 and all(c in '0123456789abcdefABCDEF' for c in l):
            x, y, w, h = piece
            for i in range(0, len(l), 6):
                c, n = int(l[i:i + 4], 16), int(l[i + 4:i + 6], 16); total += c * n
                for k in range(at, at + n): px[(y + k // w) * 240 + x + k % w] = c
                at += n
    raise ValueError('incomplete picture')

def png(path, px, scale):
    rows = b''
    for y in range(135):
        r = b''.join(bytes(((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31)) * scale for v in px[y * 240:y * 240 + 240]); rows += (b'\0' + r) * scale
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    with open(path, 'wb') as f: f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 240 * scale, 135 * scale, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))

def main():
    import port as T
    io = None
    try:
        io = T.Serial(T.find_port(), stop=False); io.send('shot'); l, end = [], time.time() + 5
        while time.time() < end and not (l and l[-1].startswith(('E sum=', 'ERR'))):
            x = io.line(1)
            if x: l.append(x.strip())
        png(sys.argv[1], decode(l), int(sys.argv[2]) if len(sys.argv) > 2 else 3); return 0
    except (T.Lost, OSError) as e: print('connection lost:', e); return 3
    except ValueError as e: print(e, l[-1:]); return 1
    finally:
        if io:
            try: io.close()
            except OSError: pass
if __name__ == '__main__': sys.exit(main())
