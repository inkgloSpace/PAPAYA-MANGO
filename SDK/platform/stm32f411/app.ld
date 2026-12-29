ENTRY(Reset_Handler)
MEMORY
{
  FLASH (rx) : ORIGIN = 0x08010000, LENGTH = 0x4FF00
  RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 128K
}
_estack = ORIGIN(RAM) + LENGTH(RAM);
SECTIONS
{
  .isr_vector : { KEEP(*(.isr_vector)) } > FLASH
  .text : { *(.text*) *(.rodata*) . = ALIGN(4); } > FLASH
  .ARM.extab : { *(.ARM.extab*) } > FLASH
  .ARM.exidx : { *(.ARM.exidx*) } > FLASH
  .preinit_array (READONLY) : {
    . = ALIGN(4); __preinit_array_start = .;
    KEEP(*(.preinit_array)) KEEP(*(SORT_BY_INIT_PRIORITY(.preinit_array.*)))
    __preinit_array_end = .;
  } > FLASH
  .init_array (READONLY) : {
    . = ALIGN(4); __init_array_start = .;
    KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*))) KEEP(*(.init_array))
    __init_array_end = .;
  } > FLASH
  .fini_array (READONLY) : {
    . = ALIGN(4); __fini_array_start = .;
    KEEP(*(SORT_BY_INIT_PRIORITY(.fini_array.*))) KEEP(*(.fini_array))
    __fini_array_end = .;
  } > FLASH
  .data : { . = ALIGN(4); _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT> FLASH
  _sidata = LOADADDR(.data);
  .bss (NOLOAD) : { . = ALIGN(4); _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
  .noinit (NOLOAD) : { . = ALIGN(8); *(.noinit*) . = ALIGN(8); _ram_end = .; } > RAM
  /DISCARD/ : { *(.comment) *(.note*) }
}
ASSERT(ADDR(.isr_vector) == ORIGIN(FLASH), "Wrong vector location")
ASSERT(SIZEOF(.isr_vector) == (16 + 86) * 4, "Wrong vector table size")
ASSERT(LOADADDR(.data) + SIZEOF(.data) <= ORIGIN(FLASH) + LENGTH(FLASH), "Payload overlaps manifest")
ASSERT(_ram_end <= _estack - 4096, "Less than 4 KiB stack reserve")
