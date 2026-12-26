/*
 * OpenBOR core: RAM_EMU + ITCM hot + flash cold sidecar.
 *
 * Adapted from sylverb's Neo Geo core, ld/neogeo_core.ld in
 * https://github.com/sylverb/gngeo-retro-go-sd (see THIRD-PARTY-NOTICES.txt).
 *
 * RAM_EMU: the entry, the SDK bridge, the platform layer (gnw_main, the
 * heap, the libc glue, the sprite image lookup), the flash loader,
 * libgcc/libm, all .data and .bss. Then the heap (ob_heap.c).
 *
 * ITCM: the 8-bit sprite blitter (spritef.o), the pixel copies it calls
 * (pixelformat.o, gnw_fastcopy.o: memcpy too) and the background copy
 * (putscreen, copyscreen_o), run every frame. The firmware copies ITCM before the
 * loader runs, so the loader rebases the sentinel words there too (the
 * veneers to the 16/32-bit blitters, which an 8-bit mod never calls).
 *
 * Flash: every other engine object's code and constants, linked at the
 * sentinel 0xDE000000 and shipped as /cores/openbor.ro. At start
 * gnw_flash_ro.c caches it in the QSPI flash, rebasing each word in the
 * sentinel range in it as it is written, then each one in RAM_EMU (.data,
 * the veneers). It tells a pointer from code by its value alone, so no
 * instruction may look like one: 0xDE00-0xDE0F is UDF #0-#15 as a 16-bit
 * Thumb instruction, which the compiler never emits (a trap is UDF #254),
 * and no 32-bit instruction it emits has such a second halfword (it would
 * name SP or both PC and LR). With 0xCAFE0000, an LDM halfword (0xCAxx,
 * 0xCBxx) did: a word of blit() was rebased and the core faulted on its
 * first frame. The build checks it (tools/check_cafe.py); the length
 * keeps the range within 0xDE0F.
 * Nothing in flash may run while the firmware writes the flash. Its cache
 * calls map it again before they return, so they may be called from there;
 * and no interrupt runs code of the core.
 */

INCLUDE gnw_ram_emu.ld
INCLUDE gnw_itcm_core.ld

MEMORY
{
  RAM_EMU    (xrw) : ORIGIN = __RAM_EMU_START__, LENGTH = __RAM_EMU_LENGTH__
  ITCM       (xrw) : ORIGIN = __ITCM_CORE_START__, LENGTH = __ITCM_CORE_LENGTH__
  FLASH_COLD (rx)  : ORIGIN = 0xDE000000,         LENGTH = 0x00100000
}

PHDRS
{
  text  PT_LOAD FLAGS(5);
  data  PT_LOAD FLAGS(6);
  itcm  PT_LOAD FLAGS(5);
  flash PT_LOAD FLAGS(5);
}

SECTIONS
{
  .core_entry __RAM_EMU_START__ :
  {
    KEEP(*(.core_entry))
    KEEP(*(.gw_core_bridge_probe))

    . = ALIGN(4);
    _OB_FLASH_RO_CODE_START = .;
    *gnw_flash_ro.o (.text* .rodata*)
    . = ALIGN(4);
    _OB_FLASH_RO_CODE_END = .;

    *gw_core_entry.o (.text* .rodata*)
    *gw_core_bridge.o (.text* .rodata*)
    *gw_core_i18n.o (.text* .rodata*)
    *gnw_main.o (.text* .rodata*)
    *ob_heap.o (.text* .rodata*)
    *gnw_libc.o (.text* .rodata*)
    *sd_onecmd.o (.text* .rodata*)
    *gnw_dirent.o (.text* .rodata*)
    *gnw_image.o (.text* .rodata*)
    *libgcc.a:* (.text* .rodata*)
    *libm.a:* (.text* .rodata*)
    *libc_nano.a:* (.text* .rodata*)
    *libc.a:* (.text* .rodata*)

    *(.glue_7)
    *(.glue_7t)

    . = ALIGN(4);
    __CORE_INIT_ARRAY_START__ = .;
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array*))
    __CORE_INIT_ARRAY_END__ = .;
  } >RAM_EMU :text

  .data :
  {
    . = ALIGN(4);
    __CORE_DATA_START__ = .;
    *(.data*)
    . = ALIGN(4);
  } >RAM_EMU :data

  __CORE_CODE_END__ = .;

  .bss (NOLOAD) :
  {
    . = ALIGN(8);
    *(.bss*)
    *(COMMON)
    . = ALIGN(8);
  } >RAM_EMU :data

  __CORE_BSS_END__ = .;

  ASSERT(__CORE_BSS_END__ <= __RAM_EMU_END__,
         "Error: OpenBOR core RAM_EMU segment overflows RAM_EMU")

  .core_itcm __ITCM_CORE_START__ :
  {
    __CORE_ITCM_CODE_START__ = .;
    *spritef.o (.text*)
    *pixelformat.o (.text*)
    *gnw_fastcopy.o (.text*)
    *screen.o (.text.putscreen .text.putscreen_ .text.copyscreen_o)
    . = ALIGN(4);
    __CORE_ITCM_CODE_END__ = .;
  } >ITCM AT>RAM_EMU :itcm

  __CORE_ITCM_BSS_END__ = __CORE_ITCM_CODE_END__;

  ASSERT(__CORE_ITCM_BSS_END__ <= __ITCM_CORE_START__ + __ITCM_CORE_LENGTH__,
         "Error: OpenBOR core ITCM segment overflows the 64K ITCM region")

  .ob_flash :
  {
    . = ALIGN(4);
    __ob_flash_start__ = .;
    *(.text*)
    *(.rodata*)
    . = ALIGN(4);
    __ob_flash_end__ = .;
  } >FLASH_COLD :flash

  __exidx_start = .;
  __exidx_end = .;

  /DISCARD/ :
  {
    *(.fini_array*)
    *(.preinit_array*)
    *(.ARM.exidx*)
    *(.ARM.extab*)
    *(.comment)
    *(.ARM.attributes)
  }
}
