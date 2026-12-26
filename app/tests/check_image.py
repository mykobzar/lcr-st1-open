#!/usr/bin/env python3
"""Refuse an image that the bootloader could mishandle or that could write flash.  check_image.py image.bin image.elf TOOLCHAIN_PREFIX"""
import re, struct, subprocess, sys
img = open(sys.argv[1], 'rb').read()
BASE = 0x08006000
sp, reset = struct.unpack_from('<II', img)
bad = []
def need(ok, text):
    if not ok: bad.append(text)
need((sp & 0xFFFFF) < 0x38000 and sp >> 20 == 0x200, 'stack pointer %#x: the bootloader would stay in update mode' % sp)
need(reset & 1 and BASE <= reset < BASE + len(img), 'reset vector %#x' % reset)
need(len(img) <= 0x5A000, 'the image reaches the FAT disk')
for i in range(1, 96):
    v = struct.unpack_from('<I', img, 4 * i)[0]
    need(v == 0 or (v & 1 and BASE <= v < BASE + len(img)), 'vector %d = %#x' % (i, v))
# Flash is written by one routine in RAM (hw/flash.c); the emulator checks which registers it touches and what it writes.
# Here: every 32-bit constant the compiler placed (.word) and every movw/movt pair.
#   flash controller: only in the RAM routine;  last 16 KB of flash: only the two pages of the stored record.
# The settings page of the factory firmware must not even appear by chance in the raw image.
PAGES = {0x080FC000, 0x080FC800}
for off in range(0, len(img) - 3, 2):
    v = struct.unpack_from('<I', img, off)[0]
    need(not 0x080FF800 <= v < 0x08100000, 'factory settings address %#x at image offset %#x' % (v, off))
dis = subprocess.run([sys.argv[3] + 'objdump', '-d', sys.argv[2]], capture_output=True, text=True, check=True).stdout
need(not re.search(r'movt\s+\w+, #16386\b', dis), 'an address 0x4002xxxx is made with movt: look at it by hand')
need(len(dis) > 100000, 'no disassembly')
sym = subprocess.run([sys.argv[3] + 'nm', sys.argv[2]], capture_output=True, text=True, check=True).stdout
w = re.findall(r'^([0-9a-f]+) \w write_page$', sym, re.M)
need(len(w) == 1 and int(w[0], 16) >> 24 == 0x20, 'the flash routine is not in RAM')
words = [(int(a, 16), int(v, 16)) for a, v in re.findall(r'^\s*([0-9a-f]{7,8}):.*?\.word\s+0x([0-9a-f]{8})', dis, re.M)]
need(len(words) > 500 and any(a >> 24 == 0x08 for a, _ in words) and any(a >> 24 == 0x20 for a, _ in words), 'constants not found: the checks below would be blind')
for a, v in words:
    need(not 0x40022000 <= v < 0x40022400 or a >> 24 == 0x20, 'flash controller %#x used outside RAM at %#x' % (v, a))
    need(not 0x080FC000 <= v < 0x08100000 or v in PAGES, 'protected flash address %#x at %#x' % (v, a))
need(not re.search(r'movt\s+\w+, #2063\b', dis), 'an address 0x080Fxxxx is made with movt: look at it by hand')
if bad: sys.exit('IMAGE REFUSED:\n  ' + '\n  '.join(bad[:20]))
print('image %d bytes, SP %#x, reset %#x: flash writing only in RAM code, own two pages; vectors and size good' % (len(img), sp, reset))
