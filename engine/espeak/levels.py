#!/usr/bin/env python3
# levels.py DESKTOP: has every voice say the same few things, and writes
# levels.txt: the percent that brings each to one loudness, OpenEVV's, or as
# near as it can come without its peaks clipping.
import array, math, os, re, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
desktop = os.path.abspath(sys.argv[1])
work = os.path.join(os.path.dirname(desktop), 'levels')
LOUD, PEAK = 4100, 30000
TEXT = 'Pad 12, kick, volume 80. Do you want to save this pattern? IMPORT from SD-CARD'

os.makedirs(work, exist_ok=True)
lists = open(os.path.join(os.path.dirname(desktop), 'lists.c')).read().split('say_accents')[0]
rows = re.findall(r'\{ "(.*?)", "(.*?)", (\d+) \}', lists)
out = ['# Written by levels.py: each voice, and its level in percent.']
for i, (key, name, now) in enumerate(rows):
    open(work + '/in.txt', 'w').write('#voice %d\n%s' % (i, TEXT))
    subprocess.run([desktop], cwd=work, check=True, stdout=subprocess.DEVNULL)
    x = array.array('h', open(work + '/out.raw', 'rb').read())
    top = max(abs(v) for v in x)
    said = [v for v in x if abs(v) > top / 50]
    rms = math.sqrt(sum(v * v for v in said) / len(said)) * 100 / int(now)
    out.append('%s: %d' % (key, min(LOUD / rms, PEAK * int(now) / 100 / top) * 100))
open(os.path.join(here, 'levels.txt'), 'w').write('\n'.join(out) + '\n')
print('%d voices' % len(rows))
