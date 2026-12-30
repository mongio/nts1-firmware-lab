ENTRY(preset_panel_create)
SECTIONS {
 . = 0x08058000;
 .text : { *(.text*) *(.rodata*) }
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) }
}
