/* IRAM below the esptool stub (0x4010c500 and up) and above the panel
 * application's IRAM (it ends near 0x40107000). */
ENTRY(mfdig_ram_reset)
MEMORY { iram : ORIGIN = 0x4010b000, LENGTH = 0x1000 }
SECTIONS {
    .text : { *(.literal .literal.* .text .text.*) } > iram
    /DISCARD/ : { *(.data .data.* .rodata .rodata.* .bss .bss.* .comment .xt.* .xtensa.info) }
}
