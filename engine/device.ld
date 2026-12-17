/* The instrument: the top of SDRAM that the looper and skip-back buffer gave
   up in the patched firmware, from 0x83E40000 to the firmware's own data at
   0x83FF0000. image/make_image.py moves the buffer's end to 0x83E3A424, which
   leaves it 6 MB of Roland's 7.25. */

ENGINE_BASE = 0x83E40000;
ENGINE_SIZE = 0x001B0000;

INCLUDE engine.ld
