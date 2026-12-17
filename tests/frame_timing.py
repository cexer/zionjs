"""Two real ZionJS run loops, depending on mode. A JS frame ID is read from a GDI pixel."""
import argparse
import ctypes as c
import ctypes.wintypes as wt
import json
import math
import statistics as s
import tempfile
import threading
import time
from pathlib import Path
parser = argparse.ArgumentParser(description='Count distinct WKE client-area frames, not monitor presents.')
parser.add_argument('--bin', type=Path, default=Path(__file__).resolve().parents[1] / 'bin')
parser.add_argument('--interval', type=int, default=16, choices=range(1, 101), metavar='1..100')
parser.add_argument('--loop', choices=['shared', 'window'], default='shared')
parser.add_argument('--output', type=Path)
args = parser.parse_args()
home = args.bin.resolve()
mode = args.loop
interval = args.interval
tmp = tempfile.TemporaryDirectory()
xml = Path(tmp.name) / 'motion.xml'
u = c.windll.user32
u.SetProcessDPIAware()
cc = c.windll.comctl32
g = c.windll.gdi32
P = c.c_void_p
U = c.c_uint
S = c.c_char_p
L = c.c_ssize_t
z = c.CDLL(str(home / 'zionjs.dll'))

def fn(d, name, r, *args):
    f = getattr(d, name)
    f.restype = r
    f.argtypes = args
    return f
getdc = fn(u, 'GetDC', P, P)
release = fn(u, 'ReleaseDC', c.c_int, P, P)
px = fn(g, 'GetPixel', wt.DWORD, P, c.c_int, c.c_int)
default = fn(cc, 'DefSubclassProc', L, P, U, wt.WPARAM, wt.LPARAM)
if not __debug__:
    raise RuntimeError('Run without -O to enable checks')
clock = time.perf_counter_ns
times = []
paints = []
timers = []
handler = c.CFUNCTYPE(P, P, S, S, P)
wndproc = c.WINFUNCTYPE(L, P, U, wt.WPARAM, wt.LPARAM, P, P)
response = c.create_string_buffer(b'{}')

@handler
def mark(win, name, args, ctx):
    if name == b'frame':
        times.append(clock())
    return c.addressof(response)

class Options(c.Structure):
    _fields_ = [('size', U), ('entry', S), ('cb', handler), ('ctx', P), ('console', P), ('preview', c.c_int)]

@wndproc
def observe(h, msg, wp, lp, sub, ctx):
    if msg == 0x0082 and mode == 'shared':
        z.zionjsQuitLoop()
    if msg == 0x0113 and wp == 1:
        timers.append(clock())
    if msg != 0x000F:
        return default(h, msg, wp, lp)
    t = clock()
    r = default(h, msg, wp, lp)
    now = clock()
    dc = getdc(h)
    rgb = px(dc, 60, 90)
    release(h, dc)
    if rgb >> 8 == 26146:
        paints.append((t, now, rgb & 255))
    return r

# Encode the JS frame number in the red channel and move an independent bar.
xml.write_text('''<zui-window buttons="close" title="WKE motion" size="880x660">
<style>#bar{width:80px;height:32px;background:#069;position:absolute;top:140px;left:20px}#tag{position:absolute;left:20px;top:24px;width:100px;height:80px;}</style>
<zui-panel><zui-panel id="tag"/><zui-panel id="bar"/></zui-panel>
<script><![CDATA[
ZionJS.ready(function(){
 var tag=document.getElementById('tag'), bar=document.getElementById('bar'),n=0;
 setTimeout(function(){
   var begin=Date.now();
   var id=setInterval(function(){
    var elapsed=Date.now()-begin;
    bar.style.left=(350+320*Math.sin(elapsed/400))+'px';
    tag.style.backgroundColor="rgb("+(++n%%256)+",34,102)";
    ZionJS.call('frame',n);
    if(elapsed>3000)clearInterval(id);
   },%s);
 },300);
});
]]></script></zui-window>'''%int(interval))

opts = Options(c.sizeof(Options), str(xml).encode('utf8'), mark, None, None, 1)
win = fn(z, 'zionjsCreateWindow', P, P)(c.byref(opts))
assert win
hw = fn(z, 'zionjsGetHwnd', P, P)(win)
assert fn(cc, 'SetWindowSubclass', c.c_int, P, wndproc, P, P)(hw, observe, 3, None)
if mode == 'shared':
    assert fn(z, 'zionjsShowWindow', c.c_int, P)(win)
stop = fn(u, 'PostMessageW', c.c_int, P, U, wt.WPARAM, wt.LPARAM)

def finish():
    if not done.wait(3.9):
        stop(hw, 0x0010, 0, 0)
done = threading.Event()
t = threading.Thread(target=finish)
t.start()
cpu = time.process_time()
if mode == 'shared':
    assert z.zionjsRunLoop() == 0
else:
    assert fn(z, 'zionjsRunWindow', c.c_int, P)(win) == 0
cpu = time.process_time() - cpu
done.set()
t.join()
assert len(times)>=2 and len(paints)>=2, (len(times), len(paints))
frames = []
for rec in paints:
    if not frames or frames[-1][2] != rec[2]:
        frames.append(rec)
gaps = [(b[1] - a[1]) / 1000000.0 for a, b in zip(frames, frames[1:])]

def stats(a):
    return [round(s.median(a), 2), round(sorted(a)[math.ceil(len(a) * 0.95) - 1], 2)]
secs = (times[-1] - times[0]) / 1000000000.0
out = dict(js=len(times), frames=len(frames), jsHz=round((len(times) - 1) / secs, 1), fps=round((len(frames) - 1) / secs, 1), gap=stats(gaps), paint=stats([(b - a) / 1000000.0 for a, b, _ in frames]), cpu=round(cpu, 3), ticks=len(timers), maxgap=round(max(gaps), 2))
print(home, interval, mode, out)
if args.output:
    args.output.write_text(json.dumps(dict(out=out, paints=paints, times=times, timers=timers)))
tmp.cleanup()
