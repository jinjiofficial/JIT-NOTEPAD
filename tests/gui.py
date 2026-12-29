"""Windows integration tests. Operates exclusively on a private copy in a temp directory."""
import ctypes as c
from ctypes import wintypes as t
import subprocess as sp
import sys, time, shutil, tempfile
from pathlib import Path

u = c.WinDLL("user32")
u.SendMessageW.argtypes = [t.HWND, t.UINT, t.WPARAM, t.LPARAM]
u.SendMessageW.restype = t.LPARAM
def send(h, m, w=0, l=0):
    if isinstance(l, str):
        buf = c.create_unicode_buffer(l)
        l = c.addressof(buf)
    return u.SendMessageW(h, m, w, l)
def title(h):
    b = c.create_unicode_buffer(8192)
    send(h, 13, len(b), c.addressof(b))
    return b.value
def windows(p, cls):
    result = []
    @c.WINFUNCTYPE(t.BOOL, t.HWND, t.LPARAM)
    def collect(h, l):
        pid = t.DWORD()
        u.GetWindowThreadProcessId(h, c.byref(pid))
        if pid.value == p.pid:
            name = c.create_unicode_buffer(128)
            u.GetClassNameW(h, name, 128)
            if name.value == cls:
                result.append(h)
        return True
    u.EnumWindows(collect, 0)
    return result
def wait_for(f):
    end = time.monotonic() + 6
    while time.monotonic() < end:
        result = f()
        if result:
            return result
        time.sleep(.015)
    raise AssertionError('Timed out')
get = u.GetDlgItem
post = u.PostMessageW

def launch(exe, *files):
    si = sp.STARTUPINFO()
    si.dwFlags = sp.STARTF_USESHOWWINDOW
    si.wShowWindow = 4
    p = sp.Popen([exe, *files], startupinfo=si)
    assert u.WaitForInputIdle(int(p._handle), 6000) == 0
    return p
def test(exe, f):
    p = launch(exe, f)
    try:
        h = windows(p,'JITNotepad.Main')[0]
        e = get(h,1)
        def cmd(i): return send(h,273,i)
        def dlg(i):
            post(h,273,i,0)
            d = wait_for(lambda: [x for x in windows(p,'#32770') if u.IsWindowVisible(x)])[0]
            send(d,0)
            return d
        def close(d, command=2):
            wait_for(lambda: u.IsWindowVisible(d))
            if command==1 and not get(d,1): post(d,16,0,0)
            elif get(d,command): post(get(d,command),245,0,0)
            else: post(d,273,command,0)
            wait_for(lambda: not u.IsWindow(d))
        assert f.name in title(h)
        assert title(e) == '한글 😀\r\n日本語\r\nhello hello'
        for i in [230,229,232,222,225]: cmd(i)
        assert not title(h).startswith('*')
        send(e,177,-1,-1)
        assert title(get(h,2)) == 'Ln 3 Col 12   UTF-8   LF   110%', title(get(h,2))
        d = dlg(220)
        send(get(d,101),12,0,'2')
        close(d,1)
        assert 'Ln 2 Col 1 ' in title(get(h,2)),title(get(h,2))
        send(e,194,1,'漢')
        assert title(h).startswith('*') and '漢日本語' in title(e),title(e)
        cmd(209)
        assert '漢日本語' not in title(e)
        cmd(210)
        assert '漢日本語' in title(e)
        d = dlg(219)
        send(get(d,101),12,0,'hello')
        send(get(d,103),12,0,'世界')
        post(d,273,107,0)
        box = wait_for(lambda:[x for x in windows(p,'#32770') if x!=d])[0]
        close(box,1)
        close(d)
        assert title(e).endswith('世界 世界'),title(e)
        cmd(209)
        assert title(e).endswith('hello hello'),title(e)
        cmd(210)
        post(h,273,204,0)
        wait_for(lambda: not title(h).startswith('*'))
        assert f.read_bytes() == '한글 😀\n漢日本語\n世界 世界'.encode(), f.read_bytes()
        send(e,194,1,'Z')
        f.write_bytes(b'external')
        d = dlg(204)
        close(d,7)
        assert f.read_bytes() == b'external'
        post(h,16,0,0)
        d = wait_for(lambda: windows(p,'#32770'))[0]
        close(d,2)
        assert u.IsWindow(h)
        post(h,16,0,0)
        d = wait_for(lambda: windows(p,'#32770'))[0]
        close(d,7)
        assert p.wait(4)==0
    finally:
        if p.poll() is None: p.kill()
        p.wait()

def roundtrip(exe, f, data):
    f.write_bytes(data)
    p = launch(exe, f)
    try:
        h = windows(p,'JITNotepad.Main')[0]
        assert f.name in title(h), (title(h),data[:16])
        post(h,273,204,0)
        post(h,16,0,0)
        assert p.wait(5)==0
        assert f.read_bytes()==data
    finally:
        if p.poll() is None: p.kill()
        p.wait()
def multi(exe, f):
    import uuid
    other = f.with_name('다른 문서 ' + uuid.uuid4().hex + '.cmd')
    other.write_bytes(b'@echo off\\r\\nrem Plain text only')
    p = launch(exe, f, other)
    second = None
    try:
        first = windows(p, 'JITNotepad.Main')[0]
        second = wait_for(lambda: u.FindWindowW('JITNotepad.Main', other.name+' - JIT NOTEPAD'))
        child = t.DWORD()
        u.GetWindowThreadProcessId(second, c.byref(child))
        assert child.value != p.pid
        assert title(get(second,1)) == other.read_bytes().decode()
        post(second,16,0,0)
        wait_for(lambda: not u.IsWindow(second))
        assert f.name in title(first)
        post(first,16,0,0)
        assert p.wait(5)==0
    finally:
        if second and u.IsWindow(second): post(second,16,0,0)
        if p.poll() is None: p.kill()
        p.wait()

def legacy(exe,f):
    sample = '한글 문서\\r\\n한자'
    f.write_bytes(sample.encode('cp949'))
    p = launch(exe,f)
    try:
        h = windows(p,'JITNotepad.Main')[0]
        def visible():
            return [x for x in windows(p,'#32770') if u.IsWindowVisible(x)]
        box = wait_for(visible)[0]
        post(get(box,6),245,0,0)
        d = wait_for(lambda:[x for x in visible() if x!=box])[0]
        assert send(get(d,101),327)==4  # CB_GETCURSEL, CP949
        post(get(d,1),245,0,0)
        wait_for(lambda:f.name in title(h))
        assert title(get(h,1))==sample
        post(h,273,204,0)
        post(h,16,0,0)
        assert p.wait(5)==0 and f.read_bytes()==sample.encode('cp949')
    finally:
        if p.poll() is None: p.kill()
        p.wait()

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp)/'JITNotepad.exe'
        shutil.copyfile(sys.argv[1],exe)
        f = Path(tmp)/'한글 경로 📝.txt'
        f.write_bytes('한글 😀\n日本語\nhello hello'.encode())
        test(exe,f)
        for data in (b'',b'x\r\nb\nc\r', b'{\\rtf1 hello}', b'\xef\xbb\xbfhello\r\n',
                     '한글\r🌿\r'.encode('utf-16'), b'\xfe\xff'+'你好\r\n'.encode('utf-16-be'),
                     ('A'*8191+'🌿').encode()):
            roundtrip(exe,f,data)
        multi(exe,f)
        legacy(exe,f)
        print('GUI checks passed')
