#!/usr/bin/env python3
"""Runs the real image in Unicorn with models of what is around the CPU: keys, power latch, display, PGA + DAC + ADC with DMA,
battery ADC and a USB host that enumerates the serial port and talks to it.  emulate.py image.bin image.elf OUTDIR [cases]
Never touches a device.  Limits: one instruction counts as two clock cycles, peripherals answer at once, analog is ideal."""
import math, os, struct, subprocess, sys, time
from unicorn import *
from unicorn.arm_const import *
from PIL import Image

image, elf, outdir = sys.argv[1:4]
img = open(image, 'rb').read()
nm = os.environ.get('NM', 'arm-none-eabi-nm')
SYM = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.run([nm, elf], capture_output=True, text=True, check=True).stdout.splitlines() if len(l.split()) == 3}
MAGIC, CPI, SLICE = 0x1FFF0000, 2, 1200
REGS = [UC_ARM_REG_R0 + i for i in range(13)] + [UC_ARM_REG_SP, UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_CPSR, UC_ARM_REG_FPSCR] + [UC_ARM_REG_S0 + i for i in range(32)]
GA, GB, GD, DMA2, USB, PMA = 0x40010800, 0x40010C00, 0x40011400, 0x40020400, 0x40005C00, 0x40006000


class Reset(Exception):
    pass


class PowerCut(Exception):
    pass

FACTORY = bytes((i * 7 + 3) & 255 for i in range(2048))                           # stands for the settings page of the factory firmware

class Device:
    def __init__(self, keys=0, pages=(b'\xff' * 2048,) * 2):
        u = self.u = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
        u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M4)
        u.mem_map(0x08000000, 0x100000, UC_PROT_READ | UC_PROT_EXEC)            # a write to flash stops the run
        u.mem_write(0x08000000, b'\xff' * 0x100000); u.mem_write(0x08006000, img)
        u.mem_map(MAGIC, 0x1000); u.mem_write(MAGIC, b'\x00\xbf' * 8)
        u.mem_map(0x20000000, 0x38000); u.mem_write(0x20000000, b'\xa5' * 0x38000)
        u.mem_map(0x40000000, 0x5000); u.mem_map(0x40006000, 0x1C000)
        u.mem_map(0x40022000, 0x1000); self.fl = {'keys': [], 'open': False, 'erased': [], 'words': 0, 'cut': None, 'sts': 0, 'fail': None}
        for q in range(2): u.mem_write(0x080FC000 + 2048 * q, pages[q])
        u.mem_write(0x080FF800, FACTORY); u.mem_protect(0x080FC000, 0x1000, UC_PROT_READ | UC_PROT_WRITE)
        u.hook_add(UC_HOOK_MEM_WRITE, self.flash_reg, begin=0x40022000, end=0x40022FFF); u.hook_add(UC_HOOK_MEM_READ, self.flash_reg, begin=0x40022000, end=0x40022FFF)
        u.hook_add(UC_HOOK_MEM_WRITE, self.flash_word, begin=0x080FC000, end=0x080FCFFF)
        u.mmio_map(0x40005000, 0x1000, self.usb_read, None, self.usb_write, None)
        u.mem_map(0xE0000000, 0x100000)
        w = self.w32
        w(0x40021000, 0x83); w(0x40021014, 0x14); w(0x40003C08, 2); w(0x40021024, 0x08000000)
        for p in (GA, GB, GD): w(p, 0x44444444); w(p + 4, 0x44444444)
        self.cycles, self.keys, self.odr = 0, keys, {GA: 0, GB: 0, GD: 0}
        self.irq_on, self.tick_at, self.pending, self.depth = set(), None, [], 0
        self.feeds, self.last_feed, self.max_gap, self.latch_at = 0, None, 0, None
        self.pga, self.sh, self.sh_n, self.pga_log = None, 0, 0, []
        self.lcd, self.win, self.cmd, self.args, self.lcd_on, self.madctl, self.lcd_px = {}, [0, 0, 0, 0], 0, [], False, None, 0
        self.adc_t0 = None; self.half = 0; self.isr_max = 0
        self.ep = [0] * 8; self.ucr = {0x40: 3, 0x44: 0, 0x48: 0, 0x4C: 0, 0x50: 0, 0x60: 2}
        for a, b, f in ((0x40000000, 0x40004FFF, self.on_write), (0x40006800, 0x40021FFF, self.on_write), (0xE000E000, 0xE000EFFF, self.on_write)):
            u.hook_add(UC_HOOK_MEM_WRITE, f, begin=a, end=b)
        u.hook_add(UC_HOOK_MEM_READ, self.on_read, begin=0x40010800, end=0x40021FFF)
        sp, self.reset_pc = struct.unpack_from('<II', img)
        self.gpio_in()
        u.reg_write(UC_ARM_REG_SP, sp); u.reg_write(UC_ARM_REG_LR, 0xFFFFFFFF)
        self.pc = self.reset_pc

    def r32(self, a): return struct.unpack('<I', self.u.mem_read(a, 4))[0]
    def w32(self, a, v): self.u.mem_write(a, struct.pack('<I', v & 0xFFFFFFFF))
    def ms(self): return self.cycles / 48000

    # ---- flash bank 2: anything but the exact procedure on the two pages of the record stops the run
    def flash_ok(self): assert self.u.reg_read(UC_ARM_REG_PRIMASK) & 1 and self.u.reg_read(UC_ARM_REG_PC) >> 24 == 0x20, 'flash routine must run in RAM with interrupts off'
    def flash_reg(self, u, access, a, size, v, _):
        assert a in (0x40022044, 0x4002204C, 0x40022050, 0x40022054) and size == 4, 'flash register %#x' % a
        self.flash_ok(); f = self.fl
        if access != UC_MEM_WRITE:
            if a == 0x4002204C: self.w32(a, f['sts'])
            return
        v &= 0xFFFFFFFF
        if a == 0x4002204C: f['sts'] &= ~v                                      # flags are cleared by writing 1
        if a == 0x40022044: f['keys'].append(v); f['open'] = f['keys'][-2:] == [0x45670123, 0xCDEF89AB]
        elif a == 0x40022054: assert f['open'] and v in (0x080FC000, 0x080FC800), 'erase address %#x' % v; f['addr'] = v
        elif a == 0x40022050:
            assert v in (0, 1, 2, 0x42, 0x80), 'flash control %#x' % v; assert f['open'] or v == 0x80
            f['prog'] = v == 1
            if v == 0x42: u.mem_write(f['addr'], b'\xff' * 2048); f['erased'].append(f['addr']); self.cycles += 50 * 48000; f['sts'] |= 0x20
            if v == 0x80: f['open'] = False
    def flash_word(self, u, access, a, size, v, _):
        self.flash_ok(); f = self.fl
        assert f['open'] and f.get('prog') and size == 4 and a & 3 == 0 and self.r32(a) == 0xFFFFFFFF, 'flash word at %#x' % a
        f['words'] += 1; f['sts'] |= 4 if f['fail'] == f['words'] else 0x20
        if f['cut'] == f['words']: u.emu_stop(); raise PowerCut
    def page(self, q): return bytes(self.u.mem_read(0x080FC000 + 2048 * q, 2048))

    # ---- pins
    def gpio_in(self):
        k = self.keys
        self.w32(GD + 8, 0 if k & 1 else 1)
        self.w32(GB + 8, (0x80 if k & 2 else 0) | (0 if k & 4 else 1 << 13) | (0 if k & 8 else 1 << 14) | (0 if k & 16 else 1 << 15))
    def pin(self, port, set_, clr):
        old = self.odr[port]; new = self.odr[port] = (old | set_) & ~clr
        if port == GA:
            if old & 32 and not new & 32: self.sh = self.sh_n = 0
            if not new & 32 and new & 64 and not old & 64: self.sh = self.sh << 1 | new >> 7 & 1; self.sh_n += 1
            if new & 32 and not old & 32 and self.sh_n:
                assert self.sh_n == 16 and self.sh & 0xFF0E == 0x2A00, 'PGA word %04x, %d bits' % (self.sh, self.sh_n)
                self.pga = (self.sh & 1, self.sh >> 4 & 15); self.pga_log.append((self.cycles, self.pga))
        if port == GB and self.latch_at is None and new & 64: self.latch_at = self.cycles

    # ---- register side effects
    def on_write(self, u, access, a, size, v, _):
        v &= 0xFFFFFFFF
        base, off = a & ~0x3FF, a & 0x3FF
        if base in self.odr:
            if off == 0x10: self.pin(base, v & 0xFFFF, v >> 16)
            if off == 0x14: self.pin(base, 0, v & 0xFFFF)
        elif a == 0x40003000 and v == 0xAAAA:
            if self.last_feed is not None: self.max_gap = max(self.max_gap, self.cycles - self.last_feed)
            self.feeds += 1; self.last_feed = self.cycles
        elif a == 0x40003C0C: self.lcd_byte(v)
        elif a == DMA2 + 4: self.w32(DMA2, self.r32(DMA2) & ~v)
        elif a == DMA2 + 8 + 20 and v & 1: self.lcd_dma()
        elif a == 0x40013400: self.adc_t0 = self.cycles if v & 1 else None; self.half = 0
        elif 0xE000E100 <= a < 0xE000E10C: self.irq_on |= {(a - 0xE000E100) * 8 + i for i in range(32) if v >> i & 1}
        elif 0xE000E180 <= a < 0xE000E18C: self.irq_on -= {(a - 0xE000E180) * 8 + i for i in range(32) if v >> i & 1}
        elif a == 0xE000E010 and v & 1: self.tick_at = self.cycles + 48000
        elif a == 0xE000ED0C and v == 0x05FA0004: raise Reset
    def on_read(self, u, access, a, size, v, _):
        if a == 0x40021004: self.w32(a, self.r32(a) & ~0xC)
        elif a in (0x40012408, 0x40013C08): self.w32(a, self.r32(a) & ~0xC)      # calibration ends at once
        elif a == 0x40012400: self.w32(a, 2)
        elif a == 0x4001244C: self.w32(a, {17: 1489, 1: 2460}[self.r32(0x40012434)])      # 3.300 V supply, 3.965 V battery

    # ---- display
    def lcd_byte(self, v):
        assert not self.odr[GA] & 0x8000, 'SPI write without chip select'
        if not self.odr[GB] & 4: self.cmd, self.args = v & 0xFF, []; self.lcd_on |= v == 0x29
        else:
            self.args.append(v & 0xFF)
            if self.cmd == 0x2A and len(self.args) == 4: self.win[0:2] = struct.unpack('>HH', bytes(self.args))
            if self.cmd == 0x2B and len(self.args) == 4: self.win[2:4] = struct.unpack('>HH', bytes(self.args))
            if self.cmd == 0x36: self.madctl = v & 0xFF
    def lcd_dma(self):
        n, src = self.r32(DMA2 + 0xC + 20), self.r32(DMA2 + 0x14 + 20)
        x0, x1, y0, y1 = self.win
        assert self.cmd == 0x2C and n == (x1 - x0 + 1) * (y1 - y0 + 1) and self.r32(0x40003C00) == 0xCB44 and self.odr[GB] & 4
        px = struct.unpack('<%dH' % n, self.u.mem_read(src, 2 * n))
        w = x1 - x0 + 1
        for i, p in enumerate(px): self.lcd[x0 + i % w, y0 + i // w] = p
        self.lcd_px += n; self.w32(DMA2, self.r32(DMA2) | 0x30); self.w32(DMA2 + 0xC + 20, 0)
    def shot(self, name):
        row = 53 if self.madctl == 0x60 else 52
        im = Image.new('RGB', (240, 135))
        im.putdata([(lambda v: ((v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31))(self.lcd[x + 40, y + row]) for y in range(135) for x in range(240)])
        im.save(os.path.join(outdir, 'emu_%s.ppm' % name)); return im

    # ---- generator and sampler
    def sample_period(self):
        pr8, pr5 = self.r32(0x4001342C) + 1, self.r32(0x40000C2C) + 1
        assert self.r32(0x40000C08) == 0x36 and self.r32(0x40007400) == 0x101D and self.r32(0x40013C08) == 0x180101 & ~0xC | 0x100
        assert self.r32(DMA2 + 8 + 80) == 0x35A7 and self.r32(DMA2 + 8 + 40) == 0x25B1
        n = self.dac_n; tab = struct.unpack('<%dH' % n, self.u.mem_read(self.r32(DMA2 + 0x14 + 40), 2 * n))
        g = (1.0 if self.pga[0] else 0.25) * 0.8 * 2 ** self.pga[1]
        return [min(4095, max(0, int(2000.5 + (tab[i * pr8 // pr5 % n] - 2048) * g))) for i in range(3840)]
    def sampler(self):
        if self.adc_t0 is None: return
        done = (self.cycles - self.adc_t0) // (self.r32(0x4001342C) + 1)
        if done == 0 or self.half == 0: self.dac_n = self.r32(DMA2 + 0xC + 40)
        if done // 1920 > self.half:
            which = self.half & 1; self.half += 1
            p = self.sample_period()
            self.u.mem_write(self.r32(DMA2 + 0x14 + 80) + which * 3840, struct.pack('<1920H', *p[which * 1920:(which + 1) * 1920]))
            self.w32(DMA2, self.r32(DMA2) | (0x20000 if which else 0x40000)); self.irq(59)

    # ---- execution
    def irq(self, n): self.pending.append(n)
    def handler(self, vec):
        u = self.u; save = [u.reg_read(r) for r in REGS]; pc = self.pc
        u.reg_write(UC_ARM_REG_LR, MAGIC | 1); u.reg_write(UC_ARM_REG_SP, (save[13] - 0x80) & ~7)
        self.pc = struct.unpack_from('<I', img, 4 * vec)[0]; self.depth += 1
        while self.pc & ~1 != MAGIC: self.slice(SLICE)
        self.depth -= 1
        for r, v in zip(REGS, save): u.reg_write(r, v)
        self.pc = pc
    def slice(self, n):
        self.u.emu_start(self.pc | 1, MAGIC, count=n)
        self.pc = self.u.reg_read(UC_ARM_REG_PC)
        self.cycles += n * CPI; self.w32(0xE0001004, self.cycles)
        f = int(self.ms()); self.ucr[0x48] = f & 0x7FF
        if self.adc_t0 is not None: self.w32(DMA2 + 0xC + 80, 3840 - (self.cycles - self.adc_t0) // (self.r32(0x4001342C) + 1) % 3840)
    def step(self):
        self.interrupts()                                                       # what the host just did interrupts before the next instruction
        self.slice(SLICE)
        self.sampler()
        self.interrupts()
    def interrupts(self):
        if self.u.reg_read(UC_ARM_REG_PRIMASK) & 1: return
        if self.ucr[0x44] & self.ucr[0x40] & 0xBF00 or (self.ucr[0x40] & 0x8000 and any(e & 0x8080 for e in self.ep)): self.irq(20)
        while self.pending:
            n = self.pending.pop(0)
            if n in self.irq_on: self.handler(16 + n)
        if self.tick_at is not None and self.cycles >= self.tick_at: self.tick_at += 48000; self.handler(15)
    def run(self, ms, until=None):
        end = self.cycles + ms * 48000
        while self.cycles < end:
            self.step()
            if until and until(): return True
        return until is None

    # ---- USB full speed device block (the same as in STM32F103): register rules
    def usb_read(self, u, off, size, _):
        o = off - 0xC00
        if 0 <= o < 0x20: return self.ep[o >> 2]
        if o == 0x44:
            v = self.ucr[0x44]
            for i, e in enumerate(self.ep):
                if e & 0x8080: return v | 0x8000 | i | (0x10 if e & 0x8000 else 0)
            return v
        return self.ucr.get(o, 0)
    def usb_write(self, u, off, size, v, _):
        o = off - 0xC00
        if 0 <= o < 0x20:
            e = self.ep[o >> 2]
            self.ep[o >> 2] = (e & v & 0x8080) | ((e ^ v) & 0x7070) | (e & 0x0800) | (v & 0x070F)
        elif o == 0x44: self.ucr[0x44] &= v
        else: self.ucr[o] = v
    def pma(self, a, n): return b''.join(bytes(self.u.mem_read(PMA + 2 * (a + i), 2)) for i in range(0, n + 1 & ~1, 2))[:n]
    def bt(self, i, k): return struct.unpack('<H', self.u.mem_read(PMA + 2 * (8 * i + 2 * k), 2))[0]
    def find(self, n, tx):
        for i, e in enumerate(self.ep):
            if e & 15 == n and (e >> (4 if tx else 12) & 3) == 3: return i
    def host_reset(self):
        assert not self.ucr[0x60] & 2, 'pull-up is off'
        self.ucr[0x44] |= 0x400; self.run(5)
        assert self.ucr[0x4C] == 0x80
    def host_out(self, n, data, setup=False):
        if not setup: assert self.run(400, lambda: self.find(n, False) is not None), 'endpoint %d does not take data' % n
        i = 0 if setup else self.find(n, False)
        a = self.bt(i, 2)
        for k in range(0, len(data), 2): self.u.mem_write(PMA + 2 * (a + k), (data[k:k + 2] + b'\0')[:2])
        self.u.mem_write(PMA + 2 * (8 * i + 6), struct.pack('<H', self.bt(i, 3) & 0xFC00 | len(data)))
        e = self.ep[i]
        if setup: e = e & ~0x7870 | 0x0800 | 0x4040 | 0x2020                    # both directions NAK, both toggles 1
        else: e = (e & ~0x3800 | 0x2000) ^ 0x4000
        self.ep[i] = e | 0x8000
    def host_in(self, n, ms=400):
        if not self.run(ms, lambda: self.find(n, True) is not None): return None
        i = self.find(n, True); d = self.pma(self.bt(i, 0), self.bt(i, 1) & 0x3FF)
        self.ep[i] = (self.ep[i] & ~0x30 | 0x20) ^ 0x40 | 0x80; self.run(0.2)
        return d
    def control(self, rt, req, val, idx, length=0, data=None):
        self.host_out(0, struct.pack('<BBHHH', rt, req, val, idx, len(data) if data else length), True)
        if rt & 0x80:
            got = b''
            while len(got) < length:
                p = self.host_in(0); assert p is not None, 'no answer to request %d %#x' % (req, val)
                got += p
                if len(p) < 64: break
            self.host_out(0, b''); self.run(0.5); return got
        if data: self.host_out(0, data)
        assert self.host_in(0) == b'', 'no status stage'
    def enumerate(self):
        assert self.run(50, lambda: not self.ucr[0x60] & 2), 'USB never started'
        self.host_reset()
        d = self.control(0x80, 6, 0x100, 0, 18); assert len(d) == 18 and d[8:12] == struct.pack('<HH', 0x2E3C, 0x5740)
        self.control(0, 5, 7, 0); self.run(1); assert self.ucr[0x4C] == 0x87, 'address'
        c = self.control(0x80, 6, 0x200, 0, 9); c = self.control(0x80, 6, 0x200, 0, struct.unpack('<H', c[2:4])[0]); assert len(c) == c[2] + c[3] * 256
        self.name = self.control(0x80, 6, 0x302, 0x409, 255)[2:].decode('utf-16le')
        self.control(0, 9, 1, 0); self.control(0x21, 0x20, 0, 0, data=struct.pack('<IBBB', 115200, 0, 0, 8)); self.control(0x21, 0x22, 3, 0)
        self.rx = b''
    def ask(self, line, ms=300):
        self.rx = b''; self.host_out(2, line.encode() + b'\n')
        t = self.ms() + ms
        while self.ms() < t:                                                    # blocks may still arrive before the answer
            self.rx += self.host_in(2, 20) or b''
            for l in self.rx.decode().split('\r\n')[:-1]:
                if l.startswith(('OK', 'ERR')): return l + '\r\n'
        raise AssertionError('no answer to %r: %r' % (line, self.rx[-80:]))
    def collect(self, ms):
        t = self.ms() + ms; self.rx = b''
        while self.ms() < t: self.rx += self.host_in(2, 5) or b''
        return self.rx.decode().split('\r\n')


def boot(keys=1, pages=(b'\xff' * 2048,) * 2):
    d = Device(keys, pages)
    assert d.run(1500, lambda: d.lcd_on and d.irq_on >= {19, 20, 59}), 'the image did not come up'
    return d

def check_common(d):
    assert d.r32(GB) & 15 == 1 and not d.odr[GB] & 1, 'buzzer pin must be driven low'
    assert d.latch_at is not None and d.latch_at <= SLICE * CPI, 'power latch late'
    assert bytes(d.u.mem_read(0x080FF800, 2048)) == FACTORY and bytes(d.u.mem_read(0x080FD000, 0x2800)) == b'\xff' * 0x2800, 'foreign flash changed'
    assert d.max_gap < 0.5 * 48e6, 'watchdog gap %.0f ms' % (d.max_gap / 48000)

def tap(d, k, after=120): d.keys = k; d.gpio_in(); d.run(60); d.keys = 0; d.gpio_in(); d.run(60 + after)

def case_boot():
    d = boot(); t = d.ms()
    assert len(d.lcd) == 240 * 135 and min(d.lcd) == (40, 52) and max(d.lcd) == (279, 186) and d.madctl == 0xA0
    d.run(1500); assert d.odr[GB] & 64, 'the key that switched it on must not switch it off'
    d.keys = 0; d.gpio_in(); d.run(300); d.shot('main')                         # the model feeds 400 ohm
    d.keys = 2; d.gpio_in(); d.run(900); d.keys = 0; d.gpio_in(); d.run(150); d.shot('menu')
    for i in range(3): tap(d, 4)
    d.shot('menu3'); assert not d.fl['erased'] and not d.fl['keys'], 'flash touched without a change'
    check_common(d)
    return 'first picture after %.0f ms, the start key is ignored, main screen and menu by the keys' % t

def case_shot():
    """pc/screen.py reads the picture that the display has, without disturbing the measurement"""
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'pc')); import screen
    d = boot(0); d.enumerate(); d.run(1300); d.host_out(2, b'shot\n'); t = d.ms(); r = b''
    while b'E sum=' not in r[-40:] and d.ms() < t + 4000: r += d.host_in(2, 5) or b''
    px = screen.decode(r.decode().split('\r\n')); row = 53 if d.madctl == 0x60 else 52; ms = d.ms() - t
    bad = sum(px[y * 240 + x] != d.lcd[x + 40, y + row] for y in range(135) for x in range(240)); d.shot('shot')
    assert not bad, '%d pixels differ' % bad; assert 'remote=0' in d.ask('st'); check_common(d)
    return 'the same 32400 pixels as on the display, %d bytes in %.0f ms' % (len(r), ms)

def case_settings():
    """a changed setting is written on leaving the menu, once, and is there after the next start"""
    d = boot(0); d.run(100); d.keys = 2; d.gpio_in(); d.run(900); d.keys = 0; d.gpio_in(); d.run(100)
    tap(d, 8); tap(d, 4); tap(d, 8); assert not d.fl['erased']; tap(d, 2, 400); assert d.fl['erased'] == [0x080FC000], d.fl; d.shot('stored')
    a = d.page(0); check_common(d); e = boot(0, (a, d.page(1))); e.run(300); e.shot('level03'); assert not e.fl['erased']; check_common(e)
    i = 16 + 508; assert a[i] == 0 and a[i + 2] == 30, a[i:i + 8]
    return 'test level changed by the keys, one page written, read at the next start'

def case_rotate_off():
    d = boot(0); d.run(20); d.enumerate(); d.ask('key menu')
    for i in range(11): d.ask('key out')
    d.lcd.clear(); d.ask('key press'); d.run(200)
    assert d.madctl == 0x60 and min(d.lcd) == (40, 53) and len(d.lcd) == 240 * 135; d.shot('menu180')
    check_common(d)
    d.keys = 1; d.gpio_in(); d.run(1000, lambda: not d.odr[GB] & 64); assert not d.odr[GB] & 64, 'long press must switch off'
    return 'picture turned by 180 degrees fills the panel, long press switches off; longest watchdog gap %.0f ms' % (d.max_gap / 48000)

def case_forced_off():
    d = boot(); hang = SYM['app_step'] & ~1
    d.keys = 0; d.gpio_in(); d.run(50); d.u.mem_protect(0x08000000, 0x100000, UC_PROT_ALL); d.u.mem_write(hang, b'\xfe\xe7')     # the main loop hangs
    d.u.ctl_flush_tb()
    d.keys = 1; d.gpio_in(); t = d.ms(); step = d.handler
    ok = None
    class Off(Exception): pass
    real = d.pin
    def pin(port, s, c):
        real(port, s, c)
        if port == GB and c & 64: raise Off
    d.pin = pin
    try: d.run(7000)
    except (Off, UcError): ok = d.ms() - t
    assert ok and 5900 < ok < 6200, ok
    return 'a hung main loop is switched off by the key after %.1f s' % (ok / 1000)

def usb_freq(f):
    d = boot(0); d.enumerate(); ph = []
    assert 'OK' in d.ask('set %d 1200 0' % f); assert not d.odr[GA] & 8
    d.ask('blk 2 1 V0 I2 V0'); L = [x.split() for x in d.collect(130) if x.startswith('B ')]
    L = [x for x in L if len(x) == 11]                                          # the last line may be cut by the end of the time
    s = d.ask('stop'); assert 'lost=0 dropped=0' in s, s
    assert len(L) >= 5 and [x[2] for x in L[:4]] == ['V0', 'I2', 'V0', 'V0'], L
    for x in L[1:]:
        re, im = int(x[5]), int(x[6]); a = math.hypot(re, im) / 32767 * 2 / 3840
        assert abs(a - 960) < 2, (f, x, a); ph.append(math.degrees(math.atan2(im, re)))
    assert max(ph) - min(ph) < 0.02, ph; check_common(d)
    return '%d blocks, level and phase as fed in, none lost' % len(L)
def case_usb_100(): return usb_freq(0)
def case_usb_1k(): return usb_freq(1)
def case_usb_10k(): return usb_freq(2)

def case_usb():
    d = boot(0); d.enumerate()
    assert d.name == 'LCR-ST1 open firmware'
    assert 'OK LCR-ST1 open firmware 0.1.0 ' in d.ask('id'), d.rx
    d.ask('stop'); s = d.ask('st'); assert 'freq=1000 amp=1000 range=1 path=V0' in s and 'bat=3965' in s, s
    assert d.ask('AT') == 'ERR\r\n'
    assert d.odr[GA] & 8; d.ask('path V0'); d.ask('raw 2 I1 1'); r = d.rx.decode(); t = d.ms()
    while 'E sum=' not in r[:-8] and d.ms() < t + 500: r += (d.host_in(2, 5) or b'').decode()
    data = ''.join(x for x in r.split('\r\n') if len(x) == 192)
    v = [int(data[i:i + 3], 16) for i in range(0, len(data), 3)]
    assert len(v) == 3840 and 'E sum=%d' % sum(v) in r, (len(v), r[-60:])
    s = d.ask('clk 100'); assert 'frames=100 ticks=48' in s or 'ticks=47' in s, s
    return 'enumerated as "%s"; commands, raw capture, clock measurement' % d.name

def case_core():
    """the measuring core on the real image: an ideal analog part gives V : I = 4, so Z = 400 ohm on the 100 ohm range"""
    d = boot(0); d.enumerate(); assert 'level=0' in d.ask('cal reset')
    for f in range(3):
        d.ask('m %d 1 4 0' % f); L = [x.split() for x in d.collect(700) if x.startswith('M ')]; L = [x for x in L if len(x) == 16]
        assert L, 'no reading'; x = L[-1]
        assert x[2:4] == [str(f), '0'] and abs(float(x[11]) - 400) < 0.8 and abs(float(x[12])) < 0.8 and float(x[13]) < 1e-3, x
    assert d.ask('cal solve 100 0') == 'ERR\r\n'
    for q, f, n in (('adc 7 0', 1, 4), ('adc 7 0', 2, 2), ('adc 0 0', 1, 0), ('adc 7 1', 1, 2), ('adc 7 1', 2, 0), ('adc 7 0', 0, 4)):
        d.ask(q); d.ask('set %d 500 0' % f); assert d.r32(0x40013C10) == n and d.r32(0x40021004) >> 14 & 3 == (q[-1] == '1'), (q, f, d.r32(0x40013C10))
    d.ask('cal short'); t = d.collect(900); assert any('C wrong part' in l or 'C done' in l for l in t) or 'steps' in d.ask('cal reset')
    d.ask('dio'); L = [x.split() for x in d.collect(900) if x.startswith('D ')]; assert L and all(x[1] == '2' for x in L), L     # the model is a resistor
    d.ask('cont 100'); L = d.collect(150); assert not any(x.startswith('T on') for x in L), L; d.ask('stop')
    s = d.ask('clk 100'); assert abs(int(s.split('ticks=')[1].split()[0]) - 4800000) < 50000, s
    check_common(d); return 'readings at 3 frequencies, Z = %.2f ohm; clock measured' % float(x[11])

def case_store():
    """saves on the real image: order of the copies, exact flash procedure, the next start loads the newest record"""
    d = boot(0); d.enumerate(); assert 'level=0 steps=0 record=0' in d.ask('cal reset'); assert d.ask('cal load') == 'ERR empty\r\n'; assert not d.fl['erased']
    assert 'record=1' in d.ask('cal save', 900); assert d.fl['erased'] == [0x080FC000] and not d.fl['open']
    a = d.page(0); assert 'record=2' in d.ask('cal save', 900); assert d.fl['erased'][1:] == [0x080FC800] and d.page(0) == a
    assert 'record=3' in d.ask('cal save', 900); assert d.fl['erased'][2:] == [0x080FC000]; assert 'OK LCR' in d.ask('id')
    d.ask('blk 2 1 V0 I2'); assert sum(x.startswith('B ') for x in d.collect(200)) > 5, 'sampling after a save'; d.ask('stop'); check_common(d)
    p = (d.page(0), d.page(1)); e = boot(0, p); e.enumerate(); assert 'record=3' in e.ask('cal load'); assert not e.fl['erased']; check_common(e)
    bad = bytearray(p[0]); bad[300] ^= 4; e = boot(0, (bytes(bad), p[1])); e.enumerate(); assert 'record=2' in e.ask('cal load'); check_common(e)
    n = d.fl['words'] // 3; assert 100 < n < 200, n
    for at in (1, n // 2, n - 1, n):                                            # power cut after that word of the 4th save: record 3 until the CRC is in
        e = boot(0, p); e.enumerate(); e.fl['cut'] = at
        try: e.ask('cal save', 900); raise AssertionError('no power cut')
        except PowerCut: pass
        q = (e.page(0), e.page(1)); assert q[0] == p[0] and q[1] != p[1]
        g = boot(0, q); g.enumerate(); assert 'record=%d' % (4 if at == n else 3) in g.ask('cal load'), at; check_common(g)
    e = boot(0, p); e.enumerate(); e.fl['fail'] = 5; assert e.ask('cal save', 900) == 'ERR write\r\n'; assert e.fl['words'] == 5 and not e.fl['open']
    assert 'record=3' in e.ask('cal load'); e.fl['fail'] = None; assert 'record=4' in e.ask('cal save', 900); check_common(e)
    return '3 saves in turns, factory page untouched, a damaged copy, a power cut and a write error leave the other record'

def case_lcr():
    """pc/lcr.py, the library behind the MCP server, against the image: 400 ohm at the jaws"""
    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'pc')); import lcr
    d = boot(0); d.enumerate()
    class Port:
        buf = b''
        def send(self, s): d.host_out(2, s.encode() + b'\n')
        def close(self): pass
        def line(self, timeout):
            t = d.ms() + 1000 * timeout
            while b'\n' not in self.buf:
                if d.ms() > t: return None
                d.run(2); self.buf += d.host_in(2) or b''
            l, self.buf = self.buf.split(b'\n', 1); return l.decode().strip()
    with lcr.Lcr(Port()) as x:
        s = x.status(); m = x.measure(1000, 0.5, 2); assert s['firmware'] == '0.1.0' and not m['open'] and m['name'] == 'Rs' and abs(m['value'] - 400) < 0.5, (s, m)
        assert x.diode(1)['kind'] and len(x.screenshot()) == 32400
        try: x.measure(500); assert 0
        except lcr.LcrError: pass
    d.run(300); d.host_in(2); d.host_in(2); a = d.ask('st'); a += '' if 'remote' in a else d.ask('st'); assert 'remote=0' in a, a; check_common(d)
    return 'status, a reading of %s, the diode answer and a picture; the instrument measures by itself afterwards' % m['text']

def case_usb_replug():
    d = boot(0); d.enumerate(); d.ask('blk 2 1 V0 I2'); d.run(60)
    d.control(0x21, 0x22, 0, 0); d.run(60); d.enumerate(); assert 'OK LCR' in d.ask('id'); d.ask('stop')        # the PC unplugs and comes back
    for k in range(8): d.control(0x21, 0x22, 0, 0); d.run(20 + 0.15 * k); d.enumerate()     # at other moments of the main loop
    assert 'OK LCR' in d.ask('id')
    d.ask('lcd 2'); n = d.lcd_px; d.run(300); assert d.lcd_px > n + 32400; d.ask('lcd 0'); check_common(d)
    d.ask('set 2 1000 1'); d.ask('blk 64 0 V0'); n = [0]; isr = 0
    d.u.hook_add(UC_HOOK_CODE, lambda *a: n.__setitem__(0, n[0] + 1)); d.u.ctl_flush_tb(); d.adc_t0 = None
    for k in range(6):                                                          # by hand: half, full, half ... in the right order
        d.pending.clear(); n[0] = 0; w = (d.half + k) & 1
        d.w32(DMA2 + 0xC + 80, 3800 if w else 1900); d.w32(DMA2, 0x20000 if w else 0x40000); d.handler(16 + 59); isr = max(isr, n[0])
    assert 5000 < isr < 60000, isr
    return 'unplugged and enumerated again; full frames during sampling; sampling interrupt %d instructions; longest watchdog gap %.0f ms' % (isr, d.max_gap / 48000)


if __name__ == '__main__':
    todo = sys.argv[4:] or [n[5:] for n in list(globals()) if n.startswith('case_')]
    for c in todo:
        t = time.time(); print('%-10s ok: %s  [%.0f s]' % (c, globals()['case_' + c](), time.time() - t), flush=True)
