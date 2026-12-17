#!/usr/bin/env python3
# mkdata.py ESPEAK-NG: makes data/ again from the sources in ../espeak-ng, with
# an espeak-ng command built from them (its own CMake build). Only needed when
# the submodule moves on or an accent is added to TABLES.
import os, re, shutil, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
tool = os.path.abspath(sys.argv[1])
source = os.path.join(here, '..', 'espeak-ng')
work = os.path.join(here, '..', 'build', 'mkdata')

# The sounds of English, and of each accent in accents.txt; the other hundred
# languages' tables are what makes eSpeak's data big.
TABLES = {'base', 'base1', 'consonants', 'base2', 'en', 'en-us', 'en-n', 'en-rp', 'en-sc', 'en-us-nyc',
          'en-wi', 'en-wm'}

shutil.rmtree(work, ignore_errors=True)
for d in ('phsource', 'dictsource', 'espeak-ng-data'):
    shutil.copytree(os.path.join(source, d), os.path.join(work, d))
p = os.path.join(work, 'phsource', 'phonemes')
lines = open(p, encoding='utf-8').read().split('\n')
kept, keep = [], True
for line in lines:
    m = re.match(r'phonemetable\s+(\S+)', line)
    if m:
        keep = m.group(1) in TABLES
    if keep:
        kept.append(line)
open(p, 'w', encoding='utf-8').write('\n'.join(kept) + '\n')

env = dict(os.environ, ESPEAK_DATA_PATH=work)
subprocess.check_call([tool, '--compile-phonemes=' + os.path.join(work, 'phsource')], cwd=work, env=env)
subprocess.check_call([tool, '--compile-intonations'], cwd=work, env=env)
subprocess.check_call([tool, '--compile=en'], cwd=os.path.join(work, 'dictsource'), env=env)

made, data = os.path.join(work, 'espeak-ng-data'), os.path.join(here, 'data')
for f in ('phondata', 'phonindex', 'phontab', 'intonations', 'en_dict'):
    shutil.copy(os.path.join(made, f), os.path.join(data, f))
for f in os.listdir(os.path.join(data, 'lang', 'gmw')):
    shutil.copy(os.path.join(made, 'lang', 'gmw', f), os.path.join(data, 'lang', 'gmw', f))
shutil.rmtree(os.path.join(data, 'voices', '!v'))
shutil.copytree(os.path.join(made, 'voices', '!v'), os.path.join(data, 'voices', '!v'))
