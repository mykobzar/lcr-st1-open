"""The serial port of the instrument (Linux).  No other packages needed."""
import errno, glob, os, select, sys, termios, time
PRODUCT = 'LCR-ST1'                                                             # the USB product name begins with this

class Lost(Exception):
    """the connection broke"""

def find_port():
    hit = []
    for t in glob.glob('/sys/class/tty/ttyACM*'):
        try: name = open(os.path.join(os.path.realpath(t + '/device'), '..', 'product')).read().strip()
        except OSError: continue
        if name.startswith(PRODUCT): hit.append('/dev/' + os.path.basename(t))
    if len(hit) > 1: sys.exit('more than one instrument: %s' % hit)
    if not hit: raise Lost('no USB port named "%s"' % PRODUCT)
    return hit[0]


class Serial:
    def __init__(self, port, stop=True):                                        # stop: takes the measuring part from the screens
        for k in range(40):                                                     # ModemManager may hold a new port for some seconds
            try: self.fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK); break
            except OSError as e:
                if e.errno != errno.EBUSY or k == 39: raise
                time.sleep(0.5)
        a = termios.tcgetattr(self.fd); a[0] = a[1] = a[3] = 0; a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL | termios.HUPCL     # HUPCL: closing tells the instrument (DTR)
        a[6][termios.VMIN] = a[6][termios.VTIME] = 0; self.port = port
        termios.tcsetattr(self.fd, termios.TCSANOW, a); self.buf = b''
        time.sleep(0.3); os.write(self.fd, b'\nstop\n' if stop else b'\n'); time.sleep(0.3)
        while self.line(0.2) is not None: pass
    def close(self): os.close(self.fd)
    def send(self, s): os.write(self.fd, s.encode() + b'\n')
    def line(self, timeout):
        end = time.monotonic() + timeout
        while b'\n' not in self.buf:
            left = end - time.monotonic()
            if left <= 0 or not select.select([self.fd], [], [], left)[0]: return None
            d = os.read(self.fd, 65536)
            if not d:                                                           # an empty read is normal with VMIN = 0; a missing port is not
                if not os.path.exists(self.port): raise Lost('the port is gone')
                time.sleep(0.01)
            self.buf += d
        l, self.buf = self.buf.split(b'\n', 1)
        return l.decode('ascii', 'replace').strip()
