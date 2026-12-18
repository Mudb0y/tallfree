# The patcher: one web page that turns Roland's 5.52, which people download
# from Roland themselves, into Tallfree's card. None of Roland's firmware is in
# it, only what Tallfree changes:
#
#   the edits    where each changed byte is and its new value, not the old one
#   the loader   boot.c, which goes after Roland's image
#   the engine   TALLFREE.BIN
#
# The edits are the difference between firmware/SP404MKII_APP1.bin and the image
# make_image.py builds from it, so an image that changes needs nothing done here.
# The page checks Roland's files going in and the image coming out by SHA-256.
#
#   python3 release/make_patcher.py [--built] [yyyy.mm.dd]
#
# Builds the image and the engine first, or with --built takes them as they are.
# Run inside nix develop. Writes release/build/tallfree-patcher.html.
import base64, datetime, hashlib, json, os, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
TOP = os.path.join(HERE, '..')
ROLAND = {'sp404mkii_app0.bin': '3e35ff30137f741a715566e205384f9b434ca7ac3847e247bad3f0c9c8a2bd23',
          'sp404mkii_app1.bin': '4a3d67711e14dcc97d50249a4eee7dd6df0251a2f37757cbbe2556c233730d80'}
MOST_EDITS = 64                         # far more than there are; a check, not a limit

def read(*path):
    return open(os.path.join(TOP, *path), 'rb').read()

def sha(b):
    return hashlib.sha256(b).hexdigest()

args = sys.argv[1:]
if '--built' in args:
    args.remove('--built')
else:
    subprocess.check_call([sys.executable, 'make_image.py'], cwd=os.path.join(TOP, 'image'),
                          stdout=subprocess.DEVNULL)
    subprocess.check_call(['make', '-s', 'device'], cwd=os.path.join(TOP, 'engine'),
                          stdout=subprocess.DEVNULL)
version = args[0] if args else datetime.date.today().strftime('%Y.%m.%d')
y, m, day = (int(x) for x in version.split('.')[:3])

roland = read('firmware', 'SP404MKII_APP1.bin')
image = read('image', 'build', 'SP404MKII_APP1.bin')
engine = read('engine', 'build', 'TALLFREE.BIN')
if sha(roland) != ROLAND['sp404mkii_app1.bin']:
    sys.exit('firmware/SP404MKII_APP1.bin is not Roland\'s 5.52')

edits = [[i, image[i]] for i in range(len(roland)) if image[i] != roland[i]]
if not 0 < len(edits) <= MOST_EDITS:
    sys.exit('%d bytes changed inside Roland\'s image, which can\'t be right' % len(edits))
at = len(roland)
while image[at] == 0xFF:                # blank flash, up to the loader
    at += 1

data = {'roland': ROLAND, 'edits': edits, 'loaderAt': at,
        'loader': base64.b64encode(image[at:]).decode(), 'app1Sha': sha(image),
        'engine': base64.b64encode(engine).decode(), 'engineSha': sha(engine),
        'date': (y - 1980) << 9 | m << 5 | day}
page = open(os.path.join(HERE, 'patcher.html'), encoding='utf-8').read()
mark = 'const DATA = null; /* DATA */'
assert page.count(mark) == 1
page = page.replace(mark, 'const DATA = ' + json.dumps(data) + ';')

os.makedirs(os.path.join(HERE, 'build'), exist_ok=True)
out = os.path.join(HERE, 'build', 'tallfree-patcher.html')
open(out, 'w', encoding='utf-8').write(page)
print('%d edits, loader %d bytes at 0x%x, engine %d bytes' % (len(edits), len(image) - at, at, len(engine)))
print('%s  %d bytes' % (os.path.relpath(out, TOP), len(page.encode())))
