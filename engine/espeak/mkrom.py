#!/usr/bin/env python3
# mkrom.py DIR OUT.S OUT.c: eSpeak's data as an assembler file that takes each
# file in whole, and a table naming them for romfs.c. Beside them, lists.c: the
# menu's voices and accents, from voices.txt and accents.txt.
import os, re, sys

here, out_s, out_c = sys.argv[1:4]
data = os.path.join(here, 'data')

def listed(name):
    rows = []
    for line in open(os.path.join(here, name), encoding='utf-8'):
        if line.strip() and not line.startswith('#'):
            key, label = line.split(':', 1)
            rows.append((key.strip(), label.strip()))
    return rows

def label(key):
    s = re.sub(r'(?<=[a-z])(?=[A-Z])', ' ', key)
    s = re.sub(r'(?<=[A-Za-z])(?=[0-9])', ' ', s)
    return s[0].upper() + s[1:]

files = []
for top, dirs, names in os.walk(data):
    dirs.sort()
    for n in sorted(names):
        if not n.startswith('.'):
            p = os.path.join(top, n)
            files.append((os.path.relpath(p, data).replace(os.sep, '/'), os.path.abspath(p)))
files.sort()

folder = os.path.join(data, 'voices', '!v')
have = [n for n in os.listdir(folder) if not n.startswith('.')]
voices = listed('voices.txt')
for key, _ in voices:
    assert key == '' or key in have, 'voices.txt names %s, which is not in data' % key
named = {k for k, _ in voices}
rest = sorted((n for n in have if n not in named), key=str.lower)
klatt = [n for n in rest
         if re.search(r'^\s*klatt\s', open(os.path.join(folder, n), errors='replace').read(), re.M)]
voices += [(n, label(n)) for n in rest if n not in klatt] + [(n, label(n)) for n in klatt]
accents = listed('accents.txt')
for key, _ in accents:
    assert os.path.exists(os.path.join(data, 'lang', 'gmw', key)), 'no accent ' + key

with open(out_s, 'w') as f:
    f.write('/* Written by mkrom.py. */\n    .section .rodata.espeak_rom,"a"\n')
    for i, (_, path) in enumerate(files):
        f.write('    .balign 8\n    .globl rom_%d\nrom_%d:\n    .incbin "%s"\n' % (i, i, path))

# levels.py's measurements; a voice it has not heard yet is left as it is.
levels = dict(listed('levels.txt'))

def table(name, rows):
    return 'const struct say_choice %s[] = {\n%s};\nconst int %s_count = %d;\n' % (
        name, ''.join('    { "%s", "%s", %s },\n' % (k, n, levels.get(k, '100')) for k, n in rows), name, len(rows))

with open(out_c, 'w') as f:
    f.write('/* Written by mkrom.py. */\n#include "romfs.h"\n\n')
    for i in range(len(files)):
        f.write('extern const unsigned char rom_%d[];\n' % i)
    f.write('\nconst struct rom_file rom_files[] = {\n')
    for i, (name, path) in enumerate(files):
        f.write('    { "%s", rom_%d, %d },\n' % (name, i, os.path.getsize(path)))
    f.write('};\nconst int rom_files_count = %d;\n\n' % len(files))

# The menu's lists on their own, so that the desktop build can have them
# without the data.
with open(os.path.join(os.path.dirname(out_c), 'lists.c'), 'w') as f:
    f.write('/* Written by mkrom.py. */\n#include "say.h"\n\n')
    f.write(table('say_voices', voices) + '\n' + table('say_accents', accents))
