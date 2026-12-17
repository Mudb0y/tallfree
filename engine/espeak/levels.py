#!/usr/bin/env python3
# levels.py DESKTOP: has every voice say the same few things, and writes
# levels.txt: the percent that brings each to one loudness, OpenEVV's, after the
# compressor and limiter in level.c.
import array, math, os, re, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
desktop = os.path.abspath(sys.argv[1])
work = os.path.join(os.path.dirname(desktop), 'levels')
LOUD = 4100
TEXT = 'Pad 12, kick, volume 80. Do you want to save this pattern? IMPORT from SD-CARD'

def loudness(voice, level):
    open(work + '/in.txt', 'w').write('#voice %d\n#level %d\n%s' % (voice, level, TEXT))
    subprocess.run([desktop], cwd=work, check=True, stdout=subprocess.DEVNULL)
    x = array.array('h', open(work + '/out.raw', 'rb').read())
    top = max(abs(v) for v in x)
    said = [v for v in x if abs(v) > top / 50]
    return math.sqrt(sum(v * v for v in said) / len(said))

os.makedirs(work, exist_ok=True)
lists = open(os.path.join(os.path.dirname(desktop), 'lists.c')).read().split('say_accents')[0]
rows = re.findall(r'\{ "(.*?)", "(.*?)", (\d+) \}', lists)
out = ['# Written by levels.py: each voice, and its level in percent.']
for i, (key, name, now) in enumerate(rows):
    # The compressor turns down what is turned up, so it is found by steps.
    level = 400
    for _ in range(6):
        level = max(20, min(3000, round(level * (LOUD / loudness(i, level)) ** 1.6)))
    out.append('%s: %d' % (key, level))
open(os.path.join(here, 'levels.txt'), 'w').write('\n'.join(out) + '\n')
print('%d voices' % len(rows))
