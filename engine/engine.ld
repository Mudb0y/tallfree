/* The engine image: one block at ENGINE_BASE, ENGINE_SIZE long, defined by
   whichever script includes this. Code, constants and initialised data come
   first and are what the loader copies; zeroes, the heap and the engine's
   own stack follow and are only address space. */

ENTRY(engine_start)

STACK_SIZE = 128K;

SECTIONS
{
  . = ENGINE_BASE;
  __image_start = .;

  /* What the loader checks before it jumps: magic "EVV4", the image's
     length, the entry point, and a CRC that mkimage.py fills in. */
  .header : {
    /* "EVV4": linked at image 34's 0x83E40000. Every other image's engines
       were linked lower, where the looper's sound is now, and must never be
       run here: "EVV1" image 29's, "EVV2" 30 to 32's, "EVV3" 33's. */
    LONG(0x34565645)
    LONG(__image_end - __image_start)
    LONG(engine_start | 1)
    LONG(0)
  }

  .text : {
    KEEP(*(.entry))
    *(.text .text.*)
    *(.rodata .rodata.*)
    . = ALIGN(8);
  }

  .ARM.exidx : {
    __exidx_start = .;
    *(.ARM.exidx* .gnu.linkonce.armexidx.*)
    __exidx_end = .;
  }

  .init_array : {
    . = ALIGN(4);
    __init_array_start = .;
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array))
    __init_array_end = .;
  }

  .data : {
    . = ALIGN(8);
    *(.data .data.*)
    . = ALIGN(8);
  }

  .tdata : {
    __tdata_start = .;
    *(.tdata .tdata.*)
    __tdata_end = .;
  }

  .tbss : { *(.tbss .tbss.*) }
  __tbss_size = SIZEOF(.tbss);
  __tls_align = MAX(ALIGNOF(.tdata), ALIGNOF(.tbss));

  __image_end = .;

  .bss (NOLOAD) : {
    . = ALIGN(8);
    __bss_start = .;
    *(.bss .bss.*)
    *(COMMON)
    . = ALIGN(8);
    __bss_end = .;
  }

  /* The heap the instrument is sure of having. Under QEMU it is all there
     is, so a build that needs more fails make check and the simulator
     rather than the unit, which QEMU's 16 MB would otherwise hide; on the
     instrument the heap is everything up to the stack, and must be at least
     this much. */
  HEAP_FLOOR = 128K;
  __heap_start = ALIGN(8);
  __stack_top = ENGINE_BASE + ENGINE_SIZE;
  __heap_end = DEFINED(HEAP_FLOOR_ONLY) ? __heap_start + HEAP_FLOOR : __stack_top - STACK_SIZE;

  ASSERT(__heap_end >= __heap_start + HEAP_FLOOR && __heap_end <= __stack_top - STACK_SIZE,
         "engine image leaves under 128 KB of heap, what QEMU tests it with")

  /DISCARD/ : { *(.ARM.attributes) *(.comment) }
}
