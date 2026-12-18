# Tallfree

Tallfree is a screen reader for the Roland SP-404MKII. It's modified firmware
that reads the screen aloud, so a blind musician can get at the menus,
settings and sample names that are otherwise locked behind the display.

The voice is [eSpeak NG](https://github.com/espeak-ng/espeak-ng), running on
the SP itself, with over a hundred voices and eight English accents to pick
from.

Tallfree isn't made or supported by Roland. You install it at your own risk,
but you can always go back to Roland's firmware; see below.

## What it reads

- When you open a screen you hear its title and what's selected, and after
  that only what changes.
- Moving through a menu reads the item you land on. Turning a value reads the
  new value, and a setting is read with its name.
- Tabbed pages announce the tab. A dialog is read on its own, then its
  selected button, and when it closes you hear where it left you.
- On the main screen, which Roland calls the top screen, you hear "top screen"
  when you get there. A bank change usually says the bank letter. Pads are
  silent wherever they play a sound, and named on screens where you pick
  one, such as sampling, export or delete. In chromatic mode the grid of
  semitone offsets isn't read.
- Holding SHIFT and pressing a pad opens what's printed above it, such as
  INIT PARAM on pad 6, and that's read like any other screen.
- GATE, LOOP, REVERSE, BPM SYNC and EXT SOURCE say whether they're on or off,
  and turning an effect on says its name.
- REMAIN tapped reads its page. Held for more than half a second it just says
  "REMAIN" and keeps quiet, so it doesn't get in the way while you assign
  buses. With REMAIN held, the things the screen never shows are read: a pad
  you press says its bus, such as "A 13 BUS 1" or "A 13 DRY", a bank key says
  the bus of all sixteen pads, such as "BANK B BUS 1", and EXT SOURCE says its
  input's bus. Swapping BUS FX says which effects went where and whether each
  is on, and an effect button that holds its edit screen says "held".
- PAD COLOR and BUS COLOR say the colour's number with a name for it, so you
  know what colour you're getting.
- RENAME PROJECT and RENAME SAMPLE read the name editor: the name, where the
  cursor is and the character under it, and each character as you turn
  through them, with marks said by name.
- SHIFT and a bank key's BANK VOLUME pop-up says its heading before the
  value.
- In the file lists, a sample's name is read once you've stayed on it for two
  seconds, so you can scroll through a folder hearing the previews. Folders
  are read straight away, and the entry that goes back up is "parent folder".
- In TR-REC, each pad you press says the step it sets, such as "step 5 on".
- The looper reads its state and settings. Hold SHIFT to hear the other
  settings. SKIP BACK says how many seconds it captured.
- CUE MIX, the headphones' balance that CTRL 3 sets in CUE mode (SHIFT and
  pad 3) and DJ mode, is read like a pan knob: "cue" all the way to C,
  "main" all the way to M, "centre" in the middle, and in between how far
  towards a side, such as "main 30". CUE mode says it when it opens.
- DJ mode (bank D/I and E/J together) says "DJ mode" as it opens, with both
  channel levels, the cross-fader and CUE MIX. Turning CTRL 1 or CTRL 2 reads
  that channel's level as a percent, "channel 1 level 80", and the
  cross-fader reads like CUE MIX, "fade channel 2 30". Each channel's BPM,
  sync and speed are said with the channel, such as "channel 1 BPM 80.0",
  "channel 1 sync on" or "channel 1 speed +1%", and PLAY, PAUSE, STOP and
  REVERSE are said when they change. The time counting down is only read
  when you read the whole screen, and bends stay quiet while the BPM glides
  back. PATTERN EDIT says "pattern on" or "pattern off", and while a pattern
  plays, CTRL 1 reads "pattern level".

Speech plays through the main outputs over whatever the SP is playing, or
through the headphones only if you choose that in the speech settings, and it
isn't recorded when you sample or resample.

## Speech settings

Hold SHIFT and press EXIT on any screen. Turn VALUE to choose Speed, Pitch,
Voice, Accent, Volume, Speech to, Screen reading or Knob wait, press VALUE to
edit it, turn to change it, and press again when you're done. EXIT saves and
closes. The settings are kept on the SP.

Any voice can speak in any accent, and each one says its own name as you turn
to it. The accents are American, British, Received Pronunciation, Scottish,
Lancaster, West Midlands, Caribbean and New York.

Speech to is mains plus headphones or headphones. On mains plus headphones,
speech comes out of LINE OUT and PHONES with everything else. On headphones,
it only comes out of PHONES, so whoever's listening to the line outs doesn't
hear it. Headphones only works with something plugged into PHONES, so plug in
before you switch to it.

Knob wait is how long a value you're turning, such as an effect's CUTOFF on
CTRL 1, has to stay still before it's read. It goes from 0 to 2000
milliseconds in steps of 100, and starts at 1200. At 0, every step is read as
you turn.

Two more things work with SHIFT and EXIT from any screen:

- Hold SHIFT and EXIT together for a second, then release EXIT to turn
  speech off or on. This lasts until you restart the SP. To change how
  the SP starts up, edit Screen reading in the menu.
- Hold SHIFT and tap EXIT twice within half a second to read the whole screen.

## What's different

The firmware is Roland's SP-404MKII System Program Ver.5.52 with 13 bytes
changed and a small boot loader added. To make room for the speech engine,
the buffer the looper and skip-back share is cut from 7.25 MB to 6. The looper
still gives its full 16 seconds, and skip-back's usual setting is exactly as
long as Roland's. **Only SBS Long is shorter, about 33 seconds instead of
40.** Nothing else changes.

## Installing

You need an SD card of up to 32 GB, a computer, and Roland's own firmware,
which you download from Roland. Tallfree comes as a patcher, a web page called
`tallfree-patcher.html`. It takes Roland's System Program Ver.5.52 and makes a
zip laid out the way the card should be: Tallfree's firmware,
`SP404MKII_APP1.bin`; Roland's `SP404MKII_APP0.bin`, unchanged, so the update
brings the whole SP to 5.52 as Roland's update would; and the speech engine,
`TALLFREE.BIN`, in a folder called `TALLFREE`. It works on your computer and
uploads nothing.

1. Open `tallfree-patcher.html` in a browser, choose Roland's
   `sp404mk2_sys_v552.zip`, and save `tallfree-card.zip`.
2. Format the card as FAT32, then unzip everything onto the top of it, keeping
   the `TALLFREE` folder. Use a freshly formatted card: old deleted files can
   stop the SP finding the update.
3. With the SP off, put the card in, hold SHIFT, switch on and press the VALUE
   knob. The update makes no sound. When it has worked, the screen shows
   `APP0 UPDATER OK` and `APP1 UPDATER OK`; check that with a phone app that
   reads text if you can, and otherwise wait at least three minutes. Don't
   switch off in the middle.
4. Switch off and on again. You'll hear "ready".
5. Delete `SP404MKII_APP0.bin` and `SP404MKII_APP1.bin` from the card. They
   are only needed for the update, and while they're there, starting with
   SHIFT held runs it again, which rewrites the SP's USB and control chip for
   nothing.

A few seconds after it starts, the engine copies itself into the SP's
internal memory, so from then on it works without the card. To update the
engine, put the new `TALLFREE.BIN` in the `TALLFREE` folder and restart.

If you hear "No speech engine found", the firmware is installed but there's
no engine on the card or in internal memory. Put `TALLFREE.BIN` in the
`TALLFREE` folder and restart.

## If something goes wrong

If the SP won't start after an engine update, put an empty file called
`NOENGINE` in the `TALLFREE` folder, and it will start without the engine.

To go back to Roland's firmware, download the system program from Roland's
website, put its two `.bin` files on the top of a freshly formatted card, and
follow step 3 above. The updater can't touch the part of the SP that runs it, so this always works.

## Building

eSpeak NG is a git submodule, pinned to the version the engine was tested
with. The rest builds in a Nix shell:

    git submodule update --init
    cd engine
    nix develop .. -c make device sims check

`make device` writes `engine/build/TALLFREE.BIN`, `make sims` runs the screen
reader against recorded screens under QEMU, and `make check` makes sure the
engine's speech matches the same code built for your computer, with no more
memory than the SP has.

To build the firmware, put `SP404MKII_APP1.bin` from Roland's 5.52 system
program in `firmware/` and run `python3 image/make_image.py`. With
`SP404MKII_APP0.bin` there too, `python3 release/make_patcher.py` builds the
patcher. `CLAUDE.md` explains how it all fits together.

## Who makes it

[Mudb0y](https://github.com/Mudb0y) created Tallfree and worked out how to make
the SP-404MKII talk. [Izzie](https://github.com/izzieg-byte) has maintained it
since December 2026. If something doesn't read right, please
[open an issue](https://github.com/izzieg-byte/tallfree/issues).

## Licence

Tallfree's code is under the MIT licence in `LICENSE`. The patcher
contains none of Roland's system program, which belongs to Roland.
`TALLFREE.BIN` includes eSpeak NG, which is under the GNU General Public
License, version 3 or later, so that file as a whole is under the GPL too; its
source is this repository and the eSpeak NG submodule. Roland and SP-404
are trademarks of Roland Corporation.
