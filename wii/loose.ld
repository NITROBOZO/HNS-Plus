SECTIONS {
 .text 0 : { *(.entry) *(.text*) *(.rodata*) . = ALIGN(4); }
 .got2 : { *(.got2) }
 /DISCARD/ : { *(.comment*) *(.eh_frame*) *(.note*) }
}
