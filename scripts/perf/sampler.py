"""Sampling profiler for a 32-bit Windows exe, run from 64-bit Python.

usage: python scripts/perf/sampler.py <exe> <out.json> [args...]
Samples every thread's EIP (and a short frame-pointer call chain) until the process exits.
"""
import ctypes, ctypes.wintypes as wt, json, subprocess, sys, time, struct, collections

k32 = ctypes.WinDLL('kernel32', use_last_error=True)
TH32CS_SNAPTHREAD, TH32CS_SNAPMODULE, TH32CS_SNAPMODULE32 = 4, 8, 0x10
THREAD_ALL = 0x1FFFFF
WOW64_CONTEXT_CONTROL = 0x00010001
WOW64_CONTEXT_FULL = 0x00010007

class THREADENTRY32(ctypes.Structure):
    _fields_ = [('dwSize', wt.DWORD), ('cntUsage', wt.DWORD), ('th32ThreadID', wt.DWORD),
                ('th32OwnerProcessID', wt.DWORD), ('tpBasePri', wt.LONG), ('tpDeltaPri', wt.LONG), ('dwFlags', wt.DWORD)]

class MODULEENTRY32(ctypes.Structure):
    _fields_ = [('dwSize', wt.DWORD), ('th32ModuleID', wt.DWORD), ('th32ProcessID', wt.DWORD), ('GlblcntUsage', wt.DWORD),
                ('ProccntUsage', wt.DWORD), ('modBaseAddr', ctypes.c_void_p), ('modBaseSize', wt.DWORD), ('hModule', ctypes.c_void_p),
                ('szModule', ctypes.c_char * 256), ('szExePath', ctypes.c_char * 260)]

class WOW64_CONTEXT(ctypes.Structure):
    _fields_ = [('ContextFlags', wt.DWORD), ('Dr0', wt.DWORD), ('Dr1', wt.DWORD), ('Dr2', wt.DWORD), ('Dr3', wt.DWORD),
                ('Dr6', wt.DWORD), ('Dr7', wt.DWORD), ('ControlWord', wt.DWORD), ('StatusWord', wt.DWORD), ('TagWord', wt.DWORD),
                ('ErrorOffset', wt.DWORD), ('ErrorSelector', wt.DWORD), ('DataOffset', wt.DWORD), ('DataSelector', wt.DWORD),
                ('RegisterArea', ctypes.c_ubyte * 80), ('Cr0NpxState', wt.DWORD),
                ('SegGs', wt.DWORD), ('SegFs', wt.DWORD), ('SegEs', wt.DWORD), ('SegDs', wt.DWORD),
                ('Edi', wt.DWORD), ('Esi', wt.DWORD), ('Ebx', wt.DWORD), ('Edx', wt.DWORD), ('Ecx', wt.DWORD), ('Eax', wt.DWORD),
                ('Ebp', wt.DWORD), ('Eip', wt.DWORD), ('SegCs', wt.DWORD), ('EFlags', wt.DWORD), ('Esp', wt.DWORD), ('SegSs', wt.DWORD),
                ('ExtendedRegisters', ctypes.c_ubyte * 512)]

INVALID = ctypes.c_void_p(-1).value
for fn in ('Module32First', 'Module32Next', 'Thread32First', 'Thread32Next'):
    getattr(k32, fn).argtypes = [ctypes.c_void_p, ctypes.c_void_p]
k32.CloseHandle.argtypes = [ctypes.c_void_p]
k32.CreateToolhelp32Snapshot.argtypes = [wt.DWORD, wt.DWORD]
k32.CreateToolhelp32Snapshot.restype = ctypes.c_void_p
k32.OpenThread.restype = wt.HANDLE
k32.OpenProcess.restype = wt.HANDLE
k32.SuspendThread.restype = wt.DWORD
k32.Wow64GetThreadContext.argtypes = [wt.HANDLE, ctypes.POINTER(WOW64_CONTEXT)]
k32.ReadProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.POINTER(ctypes.c_size_t)]

def module_base(pid, name):
    snap = k32.CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid)
    if snap is None or snap == INVALID:
        return None, 0
    me = MODULEENTRY32(); me.dwSize = ctypes.sizeof(me)
    ok = k32.Module32First(snap, ctypes.byref(me))
    while ok:
        if me.szModule.decode().lower() == name.lower():
            k32.CloseHandle(snap); return me.modBaseAddr, me.modBaseSize
        ok = k32.Module32Next(snap, ctypes.byref(me))
    k32.CloseHandle(snap); return None, 0

def thread_ids(pid):
    snap = k32.CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0)
    if snap is None or snap == INVALID:
        return []
    te = THREADENTRY32(); te.dwSize = ctypes.sizeof(te)
    ids = []
    ok = k32.Thread32First(snap, ctypes.byref(te))
    while ok:
        if te.th32OwnerProcessID == pid: ids.append(te.th32ThreadID)
        ok = k32.Thread32Next(snap, ctypes.byref(te))
    k32.CloseHandle(snap); return ids

def save(out, base, samples, leaf, chains):
    json.dump({'base': base, 'samples': samples,
               'leaf': {t: dict(c) for t, c in leaf.items()},
               'chains': {t: [[list(k), v] for k, v in c.items()] for t, c in chains.items()}}, open(out, 'w'))

def main():
    exe, out = sys.argv[1], sys.argv[2]
    proc = subprocess.Popen([exe] + sys.argv[3:])
    pid = proc.pid
    hproc = k32.OpenProcess(0x1F0FFF, False, pid)
    name = exe.replace('\\', '/').split('/')[-1]
    base = None
    while base is None and proc.poll() is None:
        base, size = module_base(pid, name); time.sleep(0.05)
    print('module base', hex(base or 0), 'size', hex(size)); sys.stdout.flush()
    handles = {}
    leaf = collections.defaultdict(collections.Counter)      # tid -> addr -> n
    chains = collections.defaultdict(collections.Counter)    # tid -> (addr, caller1, caller2, caller3) -> n
    samples = collections.Counter()
    last_scan = 0
    last_save = time.time()
    ctx = WOW64_CONTEXT(); buf = (ctypes.c_ubyte * 8)()
    while proc.poll() is None:
        now = time.time()
        if now - last_scan > 1.0:
            for tid in thread_ids(pid):
                if tid not in handles:
                    h = k32.OpenThread(THREAD_ALL, False, tid)
                    if h: handles[tid] = h
            last_scan = now
        for tid, h in list(handles.items()):
            if k32.SuspendThread(h) == 0xFFFFFFFF: continue
            ctx.ContextFlags = WOW64_CONTEXT_CONTROL | 0x00010002  # control + integer
            ok = k32.Wow64GetThreadContext(h, ctypes.byref(ctx))
            eip, ebp, esp = ctx.Eip, ctx.Ebp, ctx.Esp
            chain = []
            if ok and base <= eip < base + size:
                fp = ebp
                for _ in range(4):
                    n = ctypes.c_size_t()
                    if not fp or not k32.ReadProcessMemory(hproc, fp, buf, 8, ctypes.byref(n)) or n.value != 8: break
                    nxt, ret = struct.unpack('<II', bytes(buf))
                    chain.append(ret - base if base <= ret < base + size else 0)
                    if nxt <= fp: break
                    fp = nxt
            k32.ResumeThread(h)
            if ok:
                samples[tid] += 1
                if base <= eip < base + size:
                    leaf[tid][eip - base] += 1
                    chains[tid][tuple([eip - base] + chain)] += 1
                else:
                    leaf[tid][-1] += 1
        time.sleep(0.001)
        if now - last_save > 15:
            save(out, base, samples, leaf, chains); last_save = now
    save(out, base, samples, leaf, chains)
    print('done', dict(samples), '->', out)

main()
