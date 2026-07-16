/*
 * ld/ember.ld — Ember linker script for the ESP32-C3 (M0: RAM-resident image).
 *
 * The linker script IS our memory manager: with no MMU, it decides exactly
 * where every byte of code and data physically lives.
 *
 * ESP32-C3 internal SRAM (the 384 KB block "SRAM1") is visible on TWO buses at
 * once:
 *     instruction bus (IRAM):  0x40380000 .. 0x403E0000
 *     data bus        (DRAM):  0x3FC80000 .. 0x3FCE0000
 * These are two windows onto the SAME physical memory:
 *     IRAM 0x40380000 + k   IS THE SAME BYTE AS   DRAM 0x3FC80000 + k.
 * Code is fetched through IRAM; data is read/written through DRAM. So if code
 * and data used the same offset k, they would silently overwrite each other.
 * We therefore split SRAM1 into two DISJOINT halves:
 *     code -> low  half, addressed via IRAM  (k = 0x00000 .. 0x20000)
 *     data -> high half, addressed via DRAM  (k = 0x20000 .. 0x40000)
 * i.e. the data window starts at 0x3FC80000 + 0x20000 = 0x3FCA0000.
 *
 * (Load address note: this assumes the ROM loader will place our segments at
 * these RAM addresses and not clobber them. That is the #1 thing to verify on
 * the first real boot; if it misbehaves we adjust ORIGIN here.)
 */

ENTRY(_start)

MEMORY
{
  iram (rx) : ORIGIN = 0x40380000, LENGTH = 0x20000  /* 128 KB: code      */
  dram (rw) : ORIGIN = 0x3FCA0000, LENGTH = 0x20000  /* 128 KB: data+stack */
}

SECTIONS
{
  /* Executable code. .text.boot (our _start) is forced first. */
  .text :
  {
    KEEP(*(.text.boot))
    *(.text .text.*)
  } > iram

  /* Read-only data lives on the data bus so it can be loaded as data. */
  .rodata :
  {
    *(.rodata .rodata.*)
    *(.srodata .srodata.*)
  } > dram

  /* Initialized data. LOADADDR == address boot.S copies from. */
  .data :
  {
    . = ALIGN(4);
    _data_start = .;
    *(.sdata .sdata.*)
    *(.data .data.*)
    . = ALIGN(4);
    _data_end = .;
  } > dram
  _data_lma = LOADADDR(.data);

  /* Zero-initialized data. NOLOAD: occupies RAM but isn't in the image;
   * boot.S clears it. */
  .bss (NOLOAD) :
  {
    . = ALIGN(4);
    _bss_start = .;
    *(.sbss .sbss.*)
    *(.bss .bss.*)
    *(COMMON)
    . = ALIGN(4);
    _bss_end = .;
  } > dram

  /* The stack occupies the top of the data region and grows downward. */
  . = ALIGN(16);
  _stack_top = ORIGIN(dram) + LENGTH(dram);

  /* gp anchors gp-relative addressing of small globals (see boot.S). */
  PROVIDE(__global_pointer$ = _data_start + 0x800);
}
