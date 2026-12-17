# The voice

Tallfree speaks with [eSpeak NG](https://github.com/espeak-ng/espeak-ng). Its
source is the submodule `../espeak-ng`, pinned and unchanged; only its data is
cut down to English, and that is in `data/`.

- `voices.txt` and `accents.txt` are the speech menu's lists, in order. The
  first in each is what a new card starts on. Move a line to change that.
- `levels.txt` evens out how loud the voices are. `make levels`, in the folder
  above, writes it again after a voice is added or changed.
- `mkrom.py` packs `data/` into the engine, as part of every build.
- `mkdata.py` makes `data/` again from the submodule's sources. It wants an
  `espeak-ng` command built from them, and is only needed if the submodule
  moves on or an accent is added.

To add a voice, put its file in `data/voices/!v`, run `make levels` and build.

eSpeak NG is under the GNU General Public License, version 3 or later. Its
licence is in `../espeak-ng/COPYING`.
