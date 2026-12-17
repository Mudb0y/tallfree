#!/usr/bin/env python3
# check.py QEMU.ELF DESKTOP: speaks each case on the ARM build under QEMU and
# on this computer, and holds the two against each other. The two do their
# sums with different maths libraries, so a sample may differ in its last bits;
# a different length, or more than that, is a fault.
import array, os, subprocess, sys

elf, desktop = (os.path.abspath(p) for p in sys.argv[1:3])
CLOSE = 16                                   # of 32768

cases = [
    'Hello, I am the SP four oh four, and I can talk now.',
    'top screen', 'Pad 12, kick, volume 80', 'SKIP BACK, 8.4 seconds',
    'IMPORT from SD-CARD', 'CUTOFF 14035 hertz', 'Do you want to save this pattern?',
    '#speed 250\nDo you want to save this pattern?', '#speed 0\nBUS FX',
    '#pitch 90\nResonance 64',
    ''.join('Pattern %d, bank %s. ' % (n, 'ABCDEFGHIJ'[n % 10]) for n in range(1, 25)),
] + ['#voice %d\n#accent %d\nPad 12, kick. Skip back, 8.4 seconds.' % (v, v % 8)
     for v in (1, 2, 5, 9, 15, 19, 40, 63, 86, 93, 104)]

def run(where, cmd):
    os.makedirs(where, exist_ok=True)
    open(where + '/in.txt', 'w').write(case)
    raw = where + '/out.raw'
    if os.path.exists(raw):
        os.remove(raw)
    log = subprocess.run(cmd, cwd=where, capture_output=True, text=True, timeout=600)
    got = array.array('h')
    if os.path.exists(raw):
        got.frombytes(open(raw, 'rb').read())
    return got, (log.stdout + log.stderr).strip().split('\n')[-1]

bad = 0
for case in cases:
    a, said = run('build/check/arm', ['qemu-system-arm', '-M', 'mps2-an500', '-nographic',
                  '-monitor', 'none', '-serial', 'none', '-semihosting-config',
                  'enable=on,target=native', '-kernel', elf])
    b, _ = run('build/check/desktop', [desktop])
    worst = max((abs(x - y) for x, y in zip(a, b)), default=0)
    ok = len(a) == len(b) > 0 and worst <= CLOSE
    bad += not ok
    print('%s  %6d samples, desktop %6d, apart by %d at most  |%s|' % (
        'PASS' if ok else 'FAIL', len(a), len(b), worst, case.replace('\n', ' ')[:50]))
    if not ok:
        print('      ' + said)
print('%d of %d cases' % (len(cases) - bad, len(cases)))
sys.exit(bad != 0)
