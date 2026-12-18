# Tallfree — custom firmware for the Roland SP-404MKII

Making the SP-404MKII speak. The instrument has no accessibility of any kind,
so to a blind musician every menu, parameter and sample name on it is
unreachable. Tallfree is a modified firmware that says what is on the screen,
with [eSpeak NG](https://github.com/espeak-ng/espeak-ng) synthesising on the
device rather than playing pre-rendered clips.

The name comes from the first patched image, which renamed the USB product
string to `Roland SP-404TALL` to prove a three-byte change would run.

This file holds what is always true. The code's own comments are the detailed
record: `engine/screen.c` says what each hook is for and how the screen is
read, `image/boot.c` how the engine is loaded, `image/make_image.py` every
byte the image changes and why.

## Status, 19 November 2026

**It is a working screen reader.** Image 34 starts the engine at boot, from the
card or the eMMC, and it reads the screen as a screen reader should: on
entering a screen its title and the focused item, then only what changes;
settings rows with their values, tabs, dialogs on their own and, as they
close, where they leave you, the main screen as "top screen", the manual's
name, a bank change by its letter, never a pad played, nor chromatic mode's
grid, pads in the modes that pick them. SHIFT + EXIT opens a spoken speech
settings menu, saved on the eMMC, with Speech to and the knob wait among its
settings; held a second it turns screen reading off or on, saving nothing,
and tapped twice it reads the whole screen.

What the screen never shows is read from the firmware's own stores: with
REMAIN held, a pad's, a bank's and EXT SOURCE's bus, BUS FX's swap and an
effect's frozen edit screen (a tap of REMAIN reads its page, a hold says
only "REMAIN"); CUE MIX; DJ mode's levels, cross-fader and pattern
playback, with its per-channel fields named by channel; and the rename
editor on page 74. PAD COLOR and BUS COLOR numbers come with a colour name.

Speech mixes into the main and headphone outputs, words 14 and 15, or, with
Speech to set to headphones, into words 8 and 9, which only PHONES carries.
With compiled rules the median time from a change on the screen to its sound
is under 50 ms, with no stalls at speed 135.

How the screen is read: hooks, all data writes, on the seven surface
vtables' DrawString, clear, fill and rectangle outline; the 76 icon menus'
icon draw; the SYSTEM page's row draw; the tab strip's draw, which names
the current tab; and the 94 page handlers, which also carry every key and
knob. Read the kernel's and the firmware's own code
before trusting any record layout or vtable slot.

## The hardware, in one paragraph

NXP i.MX RT1060, Cortex-M7, running T-Kernel. No Linux, no filesystem in the
application flash. 4 MB QSPI NOR at 0x60000000, 64 MB SDRAM at 0x80000000. The
application is copied to SDRAM at 0x80000000 and runs from there, so any byte of
the running program is at `file offset - 0x21AC0 + 0x80000000`. A companion
microcontroller — Roland calls it the BMC — hosts the USB audio and MIDI
interface, holds the i.MX boot mode lines, survives its reset, and is spoken to
in four-byte packets over LPUART3 at 0x4018C000.

## The build and test cycle

Everything happens through the SD card. Nothing needs the SP on USB.

Every command here runs inside `nix develop` at the top of the repo: the ARM
compiler, QEMU, make, and a python3 with capstone and numpy, from the nixpkgs
revision in `flake.lock`. `nix develop -c CMD` runs one. The shell is defined
for x86_64-linux and aarch64-darwin. Each run
after an edit copies the tree into the Nix store, which is why the Ghidra
scripts fetch Ghidra by revision instead of through the flake.

Roland's firmware is not in the repo. Building the image or the Ghidra project
needs Roland's SP-404MKII system program 5.52, from Roland's download page,
unpacked into `firmware/`: `SP404MKII_APP1.bin`, sha256
`4a3d67711e14dcc97d50249a4eee7dd6df0251a2f37757cbbe2556c233730d80`.

**An engine change is a file copy and a restart.** Build `engine/`, run
`make sims` and `make check`, copy `engine/build/TALLFREE.BIN` to the card as
`A:/TALLFREE/TALLFREE.BIN`, power the unit off and on. The engine then copies
itself to the eMMC as `B:/TALLFREE.BIN` five seconds in, so it also starts
with no card.

**A flash** is for the boot loader or the image itself:

1. `image/make_image.py` builds the image into `image/build/` from
   `firmware/SP404MKII_APP1.bin`, compiling `image/boot.c` itself. It appends
   the payload at flash 0x308000 and checks every word it changes. A new image
   is an edit to this script and a commit, with the number in its first line
   moved on.
2. Format the SD card FAT32 and copy the image as `SP404MKII_APP1.bin`. Format
   rather than overwrite: a deleted directory entry ahead of the file makes the
   updater say NO UPDATER.
3. Hold SHIFT, power on, press the VALUE knob, wait about 90 seconds.
4. **Confirm the screen says UPDATE COMPLETE! before doing anything else.**
   This is not optional — see the hazards.

**A release** is the patcher, one web page: `python3 release/make_patcher.py
[yyyy.mm.dd]` rebuilds the image and the engine and writes
`release/build/tallfree-patcher.html` from `release/patcher.html`. It holds only
what is ours: the changed bytes' places and new values, the boot loader and the
engine. People give it the 5.52 they downloaded from Roland and it makes the
card's zip. The unit's updater checks nothing, so the page checks Roland's two
files going in and the image coming out by SHA-256. **Never publish Roland's
files, or an image made from them.** `release/make_zip.py` packs the same card
here, with Roland's files in it, so its zip is for your own card only. The
version is the date of publishing; the release title adds "(SP-404MKII System
Program Ver.5.52)". The updater rewrites the companion chip whenever APP0 is on
the card, so users are told to delete both firmware files once the update is
done.

**If an engine stops the unit starting**, a card holding a file
`A:/TALLFREE/NOENGINE` makes the boot loader load nothing; flashing Roland's
original is the fallback behind that.

## Rules that were learned the hard way

**Confirm every flash before touching anything.** An unverified flash that had
not completed looked exactly like a bricked unit and cost an evening. While the
SP was on USB the product string confirmed this automatically; off USB nothing
does, so it needs a deliberate check.

**Keep the SP off a Linux host's USB.** PipeWire and ALSA probe any USB audio
device that appears; this one stops answering, and the host's whole audio
graph stalls, even with nothing linked or recording. Measure by recording its
analogue output instead.

**Measure, do not reason.** Four wrong answers in one evening came from
deriving numbers through stacked assumptions. Every one fell out immediately
once something was recorded. **The Cortex cycle counter is untrustworthy here**
— it was out by roughly ninefold — so time things by recording the instrument's
analogue output, not on the device.

**Peripheral windows are sparse.** Reading the eDMA control block linearly
bus-faulted the processor and took the power switch with it, because everything
between offset 0x48 and the descriptor array at 0x1000 is unimplemented. Read
named registers, never ranges. RAM is safe to sweep; registers are not.

**Recovery is real and has been used.** The SHIFT-plus-power updater erases only
flash 0x80000 to 0x3FF000 and programs from 0x80000, so the FlexSPI config
block, IVT, DCD and boot code below 0x80000 cannot be touched by anything we
flash. A bad application is always recoverable by flashing Roland's original
`SP404MKII_APP1.bin` the same way.

**The card can hang the unit.** A card whose FAT is inconsistent (a wrong free
count, orphaned clusters) hangs the unit's file system on the first write.
Image 30's boot loader wrote at start-up and locked the unit that way; image
31's writes nothing. Check the card with `fsck.fat -n` after any session that
logged to it.

## Audio: the working recipe

```
hook the eDMA channel-3 vector at 0x0000004C   (VTOR is 0, ITCM is writable)
read EDMA_INT bit 3 FIRST, then call the original handler (it clears the bit)
re-read the four descriptors at 0x400E9000 + n*32 EVERY interrupt
write 64 samples per interrupt; to mix, ADD each to line 3 words 14 and 15 only
keep |sample| below 2^19 — a 16-bit source shifted left by 3
restore the vector when finished
```

750.01 interrupts per second, one every 1.3333 ms, exactly 64 samples at 48 kHz.
A frame is 16 words. The buffers ping-pong between two sets — eight in all, at
0x20000000/0x20001000 through 0x20006000/0x20007000 — so a cached address writes
into the set that is not playing half the time. **The field wraps at 2^20**,
which is a symmetric nonlinearity and destroys a sine while leaving a square wave
untouched.

## Measuring by recording

Record the SP's analogue outputs into any audio interface at 48 kHz; the
python3 in `nix develop` has numpy for the analysis.

Design probes so the answer does not depend on unknowns. The measurement that
finally worked was a square wave at exactly half the interrupt rate: it gave the
rate independent of the core clock, the frame width and the samples per buffer,
all three of which were wrong at the time.

## Tools

Ghidra headless needs an **absolute** project path, and its script output only
carries the `INFO  <Script>.java>` prefix on the first line, so multi-line
decompiler output has to be extracted with `awk` from a marker onwards.

```
nix shell github:NixOS/nixpkgs/REV#ghidra --command ghidra-analyzeHeadless \
    "$PWD/ghidra/project" sp404 -process sdram_code.bin \
    -noanalysis -scriptPath "$PWD/ghidra/scripts" -postScript Foo.java
```

REV is the nixpkgs revision in `flake.lock`, which `ghidra/gdec` reads the
same way, so the project is only opened by the Ghidra the lock names.

`ghidra/gdec ADDR...` decompiles the functions containing those addresses. The
project is not in git; `ghidra/import.sh` builds it from `firmware/` in
about seven minutes, function-coverage repair included, to 8,366 functions.

Capstone needs `CS_ARCH_ARM` with `CS_MODE_THUMB | CS_MODE_MCLASS`; without the
M-class flag it stops at the first `msr basepri`. Do not name a script `dis.py`.

A vtable address found by scanning code for movw/movt is the start of the
table's header; constructors store it **plus 8**, past offset-to-top and RTTI,
so count slots from there. Reading from the loaded address gives the wrong
function two slots over. `ghidra/regions/itcm_code.bin` starts at runtime 0x400.

## How the engine runs

**The engine, as it runs now.** eSpeak NG and the screen reader are one image,
`engine/build/TALLFREE.BIN`, linked to run at 0x83E40000, header "EVV4", a
name from when the voice was OpenEVV. Images 30 to 34 point the main
screen's status-line draw, vtable word 0x80226E98, at `image/boot.c` in
flash; on its first call that puts the word back and loads the engine from
the card, else the eMMC, checking its header and CRC, or plays a clip saying
there is no engine. Image 34's refuses every earlier image's engines, "EVV1"
to "EVV3", which were linked lower; images before it refuse "EVV4", so the two
are always released together. Since image 31 the boot loader writes nothing to
the card and passes the engine where it found it instead; since image 32 it
looks in `A:/TALLFREE/`. The room is the top 1.25 MB of the 7.25 MB buffer the
looper and skip-back share: the looper still has 16.4 s, skip-back its 27.3,
and SBS Long 32.8 of 39.6. (Images 30 to 32 left that buffer 2.5 MB.) `engine/` builds it:
eSpeak NG is the submodule `engine/espeak-ng`, pinned to the commit the
engine was tested against (`git submodule update --init`) and never edited.
Its data, cut to English, is in `engine/espeak/data`, built into the image and
read through `romfs.c` as files; `borrow.h` has eSpeak use them where they
lie, rather than copy them to the heap. `say.c` is the only file that talks to it;
`quick.c` takes speech past eSpeak's 450 words a minute. `level.c`
is a compressor and limiter after it; eSpeak is asked for a fifth of its
volume, since near full scale it ducks itself and croaks. `make check` runs the
engine under QEMU's Cortex-M7 against the same code built for this computer. QEMU starts the
engine on junk memory, because the instrument does, and gives it no more
heap than the instrument is sure of, 128 KB, which the device link asserts;
the harnesses stream their output rather than store it there.

**The engine is resident from boot.** It says "ready", speaks any script
in `A:/TALLFREE/TALLFREE.DEBUG` (its settings, `#vol`, `#mode`, `#settle`,
`#frame`, `#log`, `#out`, `#wait`, `#slots`, `#rxprobe`, are listed
at the top of `engine/service.c`), then hooks the drawing vtables and reads
the screen until switched off. It runs in a kernel task at priority 30;
a phrase is made in one go, with the screen looked at between its buffers, so
it can be cut off. **`make
sims` runs the service and the hook under QEMU** against scenarios in
`engine/sim/*/`, written by `sim/scenarios.py` from what the unit's logs
recorded, each with the batches it must say; run it before every card test.
With `#log on` in `TALLFREE.DEBUG`, each run logs into a folder of its own,
`A:/TALLFREE/LOG001` on: `LOG000.TXT` on (where the engine was loaded from,
phrase timings, kernel-code checksum), `DRAWS000.TXT` on (every change the
hook saw), and `A:/TALLFREE/FAULT.TXT` if the fault catcher fired; without
it nothing is written. The logs are added to, never rewritten, before the
hook goes in and every ten seconds after, in numbered parts of 32 and 48
KB, and only between phrases, so what comes during a minute or more of
unbroken speech is dropped and counted. While the log's card is out, or
another is in, the same files go to the internal storage,
`B:/TALLFREE/LOG001` on, and are moved onto the card's when it is back, or
at the next start; the engine says each of these steps aloud.

**Hook text by vtable swap.** Every string on the normal screens ends in
`FUN_800EE530(this, x, y, str, len)`, the surface's DrawString at vtable slot
0x12C, which has no direct callers: only seven vtable words reference it,
0x8021D2D0, 0x8021D46C, 0x8021D608, 0x8021D7A4, 0x8021E3D0, 0x8021E564 and
0x8021E700. Repointing those is a data write, so the I-cache problem does not
arise. Patching instructions in SDRAM would need the D-cache cleaned to the
point of unification and the I-cache invalidated; `dsb`/`isb` alone is not
enough on an M7. Menu icons carry baked-in words and bypass the text path.

**Slots, measured.** Only SAI line 3 reaches the main outputs: left from
words 0, 2, 4, 6, 12 and 14, right from 1, 3, 5, 7, 12 and 15, each at unity.
Writing all sixteen summed six copies per side, which is why early speech was
so loud. The firmware's mixer (ITCM 0x1C2D0) fills words 0 to 11, 14 and 15
with its fourteen bus channels, word 12 with a mono stream of its own, the
metronome, and word 13 with a bitmask of the buses in use, not audio.
Words 8 to 11 and 13 do not reach the main outputs. PHONES carries
everything the main outputs do plus words 8 to 11 (8 and 10 left, 9 and 11
right; the slot probe recorded from PHONES), so words 8 and 9 are a
headphones-only pair. CUE MIX, the phones' C to M balance, is the halfword
at 0x82DFEF2C (store 0x82DFEED0, setting 0x57), 0 to 255, and does not touch
words 8 to 11: speech there stays at both ends.
DJ mode's CH1 LEVEL, CH2 LEVEL and X-FADE are words at 0x82E00A38,
0x82E00A3C and 0x82E01018 (store 0x82E009D0, settings 0xE3, 0xE4, 0xFF),
the knob's 0 to 127, as FUN_80139EC0 hands them to the DJ page's pick-up
knobs. Setting 0xD6, the word at 0x82E00A1C (+0x4C), is DJ mode playing
a pattern: choosing one from DJ mode's PATTERN SELECT turns it on
(FUN_801350B8), and PATTERN EDIT on the DJ page, key 0x15, flips it
(FUN_8013B4F0, its key switch's case 5) and builds the page again, as
START/END, key 0x17, does. While it is on, CTRL 1 sets 0xE5, the
pattern's level, the word at 0x82E00A50 (+0x80), 0 to 127
(FUN_8013A4D0), and CTRL 3 sets CUE MIX whatever START/END chose
(FUN_80139EC0). LOG009 has PATTERN EDIT pressed with a pattern chosen,
each press flipping it. The DJ page's per-channel fields come from the
text widget at site 0x80156ABD, CH1 left of x 64: BPM and SYNC's S (x 39
and 85 to 86, with CH2's BPM at 103) at y 10, the speed at y 18, the time left at
y 26, the bus at y 45; the sample names from 0x8013FA65 and 0x8013FA81 at
y 48; PLAY, PAUSE,
STOP and REVERS below from sites 0x80161619, 0x8016141D and 0x801614B3.
Pad 10 and pad 12 put the S on and off (LOG010). Tallfree names each with
its channel, says the state when it changes, and the time only on a
read of the whole screen.

**What the recorder hears.** Sampling and resampling both take audio only
from the receive side (eDMA channel 4, 0x20008000), and the hardware sends
back on receive words 0 and 1, digitally, the sum of line 3 words 0 to 7,
and never words 12, 14 or 15 (`#rxprobe` measures it). So speech is added to
**words 14 and 15**, clamped to +/-2^19, where recordings cannot catch it;
in words 0 and 1 it was sampled. Word 12 is no better: the click's Output
Assign silences it. `#out 8` puts speech in words 8 and 9 instead, heard on
headphones only. `#out` chooses among them, `#vol N` sets the level, 50
by default. `TALLFREE.DEBUG` beginning `#slots` runs the 64-tone probe, and
`engine/slotmap.py` reads a recording of it, taking the two loudest channels
as the SP's outputs unless told which.
