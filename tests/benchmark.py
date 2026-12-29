"""Windows-only. Run against an idle machine. Only the tested editor needs no Python."""
import ctypes as c
import json
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path
from gui import windows, send, u

class Counters(c.Structure):
    _fields_ = [('cb', c.c_ulong), ('faults', c.c_ulong)] + [
        (name, c.c_size_t) for name in
        'peak_ws ws peak_paged paged peak_nonpaged nonpaged pf peak_pf private'.split()]

def memory(proc):
    info = Counters()
    info.cb = c.sizeof(info)
    assert c.windll.psapi.GetProcessMemoryInfo(int(proc._handle), c.byref(info), info.cb)
    return dict(working_set=info.ws, private_bytes=info.private,
                gdi=u.GetGuiResources(int(proc._handle), 0),
                user=u.GetGuiResources(int(proc._handle), 1))

def cpu(proc):
    times = (c.c_longlong*4)()
    assert c.windll.kernel32.GetProcessTimes(int(proc._handle),
        *(c.byref(times, 8*i) for i in range(4)))
    return (times[2]+times[3])*1e-7

def run(exe, idle=False):
    si = subprocess.STARTUPINFO()
    si.dwFlags = subprocess.STARTF_USESHOWWINDOW
    si.wShowWindow = 4   # Show normally without stealing keyboard focus
    start = time.perf_counter()
    p = subprocess.Popen([exe], startupinfo=si)
    try:
        assert u.WaitForInputIdle(int(p._handle), 10000) == 0
        ms = (time.perf_counter()-start)*1000
        h = windows(p, 'JITNotepad.Main')[0]
        assert u.IsWindowVisible(h) and u.GetDlgItem(h, 1)
        send(h, 0)
        result = {'start_ms':round(ms,3)}
        if idle:
            time.sleep(1)
            t0 = time.perf_counter()
            before = cpu(p)
            samples = []
            for i in range(10):
                time.sleep(1)
                samples.append(memory(p))
            seconds = cpu(p)-before
            elapsed = time.perf_counter()-t0
            result.update(idle=samples, wall_s=elapsed, cpu_s=seconds,
                          percent_one_core=seconds/elapsed*100)
            for n in range(5):
                for j in range(40):
                    send(h, 273, 200)  # blank document, new native control
                time.sleep(.1)
                result[f'after_{(n+1)*40}'] = memory(p)
        u.PostMessageW(h, 16, 0, 0)
        assert p.wait(5)==0
        return result
    finally:
        if p.poll() is None:
            p.kill()
            p.wait()

def measure(exe):
    initial = run(exe)
    warm = [run(exe)['start_ms'] for i in range(30)]
    return dict(exe_bytes=exe.stat().st_size, first_run_ms=initial['start_ms'],
                warm_median_ms=statistics.median(warm), warm_p95_ms=sorted(warm)[28],
                warm_ms=warm, profile=run(exe,True))
if __name__ == '__main__':
    with tempfile.TemporaryDirectory() as folder:
        exe = Path(folder)/'JITNotepad.exe'
        shutil.copyfile(sys.argv[1],exe)
        print(json.dumps(measure(exe),indent=2))
