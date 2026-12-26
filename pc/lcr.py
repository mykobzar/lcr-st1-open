"""Measuring with the LCR-ST1 with this firmware from Python.  Opens the port for one job and closes it, so the instrument measures by itself again.

    with Lcr() as d: print(d.measure(1000))
"""
import cmath
import math
import statistics
import time

import screen
import port as T

FREQS = (100, 1000, 10000)
LEVELS = (0.3, 0.5)                                                             # V RMS, open jaws
OVERLOAD, LOST = 'overload', 'lost samples'
QUALITY = ('not calibrated', OVERLOAD, 'noisy', 'dropped groups', 'open', LOST)


class LcrError(Exception): pass


def derive(z, hz):
    """series and parallel values of an impedance; L or C, whichever the sign of X says"""
    w, r = 2 * math.pi * hz, dict(z_ohm=abs(z), theta_deg=math.degrees(cmath.phase(z)), rs_ohm=z.real, x_ohm=z.imag)
    y = 1 / z if abs(z) else 0
    if y and abs(y.real) > 0: r['rp_ohm'] = 1 / y.real
    if z.imag < 0: r.update(cs_f=-1 / (w * z.imag), cp_f=y.imag / w)
    if z.imag > 0: r.update(ls_h=z.imag / w, lp_h=-1 / (w * y.imag))
    if z.imag: r.update(d=z.real / abs(z.imag), q=abs(z.imag) / z.real if z.real > 0 else None)
    return r


def primary(z, hz):
    """(name, value, unit) as the instrument's automatic mode chooses: 45 degrees, parallel from 1 kohm"""
    v = derive(z, hz); p = 'p' if abs(z) > 1000 else 's'
    if abs(v['theta_deg']) <= 45 or abs(z) < 0.005: return 'R' + p, v.get('rp_ohm', z.real) if p == 'p' else z.real, 'ohm'
    k = 'C' if z.imag < 0 else 'L'
    return k + p, v[k.lower() + p + ('_f' if k == 'C' else '_h')], 'F' if k == 'C' else 'H'


def fmt_si(v, unit, digits=4):
    if v is None: return 'none'
    if not v: return '0 ' + unit
    e = max(-15, min(9, 3 * math.floor(math.log10(abs(v)) / 3)))
    return '%.*g %s%s' % (digits, v / 10 ** e, {-15: 'f', -12: 'p', -9: 'n', -6: 'u', -3: 'm', 0: '', 3: 'k', 6: 'M', 9: 'G'}[e], unit)


def parse_si(s):
    s = s.strip().replace(',', '.').replace('\u00b5', 'u').replace('\u03bc', 'u')
    for u in ('ohm', '\u03a9', '\u2126', 'F', 'H'): s = s.removesuffix(u).strip()
    m = {'p': 1e-12, 'n': 1e-9, 'u': 1e-6, 'm': 1e-3, 'k': 1e3, 'K': 1e3, 'M': 1e6, 'G': 1e9}.get(s[-1:], None)
    return float(s[:-1]) * m if m else float(s)


class Lcr:
    def __init__(self, io=None): self.io = io
    def __enter__(self):
        if self.io is None:
            try: self.io = T.Serial(T.find_port(), stop=False)
            except (T.Lost, OSError, SystemExit) as e: raise LcrError('the tweezers are not connected (%s)' % e) from None
        return self
    def __exit__(self, *a):
        try: self.io.send('run')
        except OSError: pass
        self.io.close()
    def ask(self, s, timeout=3.0, end=('OK', 'ERR')):
        lines = []
        try:
            self.io.send(s); t = time.monotonic() + timeout
            while time.monotonic() < t:
                l = self.io.line(max(0.01, t - time.monotonic()))
                if l is None: continue
                lines.append(l)
                if l.startswith(end):
                    if l.startswith('ERR'): raise LcrError('%s: %s' % (s, l))
                    return lines
        except (T.Lost, OSError) as e: raise LcrError('connection lost (%s)' % e) from None
        raise LcrError('no answer to "%s"' % s)
    def status(self):
        i = self.ask('id')[-1].split(); st = dict(w.split('=') for w in self.ask('st')[-1].split() if '=' in w)
        return dict(firmware=[w for w in i if '=' not in w][-1], battery_v=int(st['bat']) / 1000, clock_ppm=int(st.get('clk', 0)), free_clock_ppm=int(st.get('free', 0)))
    def readings(self, hz=1000, level=0.5, n=3, groups=8, timeout=None):
        """n readings: dicts with z (complex), uncertainty_ohm (from the noise, not the accuracy), flags"""
        if hz not in FREQS or level not in LEVELS: raise LcrError('frequency %s Hz or level %s V does not exist' % (hz, level))
        self.clock = 1 + self.status()['clock_ppm'] * 1e-6
        self.ask('m %d %d %d' % (FREQS.index(hz), LEVELS.index(level), groups)); out = []; end = time.monotonic() + (timeout or 8 + 2.5 * n)
        try:
            while len(out) < n and time.monotonic() < end:
                l = self.io.line(0.5)
                if not l or not l.startswith('M '): continue
                x = [float(i) for i in l.split()[1:]]; q = [s for i, s in enumerate(QUALITY) if int(x[7]) >> i & 1]
                if LOST in q or OVERLOAD in q and len(out) == 0 and time.monotonic() < end - 4: continue
                out.append(dict(z=complex(x[10], x[11]), uncertainty_ohm=x[14], flags=q, t=time.monotonic()))
        except (T.Lost, OSError) as e: raise LcrError('connection lost (%s)' % e) from None
        self.ask('stop')
        if not out: raise LcrError('no reading')
        return out
    def measure(self, hz=1000, level=0.5, n=3):
        r = self.readings(hz, level, n); true = hz * self.clock; flags = sorted({f for i in r for f in i['flags']})
        if any('open' in i['flags'] or abs(i['z']) > 3e7 for i in r): return dict(open=True, frequency_hz=hz, level_v=level, flags=flags)
        z = sum(i['z'] for i in r) / len(r); name, v, unit = primary(z, true); idx = [primary(i['z'], true) for i in r]
        same = all(i[0][0] == name[0] for i in idx); vals = [i[1] for i in idx]
        return dict(open=False, frequency_hz=hz, true_frequency_hz=round(true, 3), level_v=level, name=name, value=v, unit=unit, text=fmt_si(v, unit), readings=len(r),
                    spread_pct=round(100 * (max(vals) - min(vals)) / abs(v), 4) if same and v else None, noise_ohm=statistics.fmean(i['uncertainty_ohm'] for i in r), flags=flags, **derive(z, true))
    def diode(self, n=3):
        self.ask('dio'); out = []; end = time.monotonic() + 8
        while len(out) < n + 1 and time.monotonic() < end:
            l = self.io.line(0.5)
            if l and l.startswith('D '): out.append(l.split())
        self.ask('stop')
        if len(out) < 2: raise LcrError('no reading')
        w = out[-1]; x = [None if math.isnan(float(i)) else float(i) for i in w[3:8]]
        return dict(kind=('no current', 'diode', 'conducts both ways')[int(w[1])], polarity={'1': '+', '-1': '-'}.get(w[2]), vf_mv_at_0_3_ma=x[0], vf_mv_at_1_ma=x[1], vf_mv_at_3_ma=x[2], peak_ma=x[3], peak_mv=x[4])
    def screenshot(self): return screen.decode(self.ask('shot', 5, ('E sum=', 'ERR')))
