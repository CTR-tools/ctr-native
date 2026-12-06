"""Function-level report of a sampler.py profile.

usage: python scripts/perf/analyze.py <profile.json> <exe> [top=35]
The exe must be the very binary that was sampled. Needs mingw32 nm (MSYS2).
"""
import json, subprocess, sys, bisect, collections
js = json.load(open(sys.argv[1])); exe = sys.argv[2]
nm = subprocess.run(['C:/msys64/mingw32/bin/nm.exe', '-n', '--defined-only', exe], capture_output=True, text=True).stdout
syms = []
for l in nm.splitlines():
    p = l.split()
    if len(p) == 3 and p[1] in 'tTwW':
        syms.append((int(p[0], 16) - 0x400000, p[2].lstrip('_')))
addrs = [a for a, _ in syms]
def name(rva):
    if rva == -1: return '<outside exe: GL driver / SDL / system>'
    i = bisect.bisect_right(addrs, rva) - 1
    return syms[i][1] if i >= 0 else hex(rva)
tot = {int(t): sum(c.values()) for t, c in js['leaf'].items()}
inexe = {int(t): sum(n for a, n in c.items() if a != '-1') for t, c in js['leaf'].items()}
main = max(inexe, key=inexe.get)
print('threads in-exe samples:', {t: n for t, n in inexe.items() if n}, '-> main', main)
leaf = js['leaf'][str(main)]
N = sum(leaf.values())
byfn = collections.Counter()
for a, n in leaf.items(): byfn[name(int(a))] += n
print(f'\nself time, main thread ({N} samples)')
for f, n in byfn.most_common(int(sys.argv[3]) if len(sys.argv) > 3 else 35):
    print(f'{100*n/N:5.1f}%  {f}')
