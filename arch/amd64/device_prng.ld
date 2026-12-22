/* A position-independent blob embedded at a page boundary in ussr_rt. */
ENTRY(device_prng)
SECTIONS
{
    . = 0;
    .text : { KEEP(*(.text.entry)) *(.text .text.*) }
    .rodata : { *(.rodata .rodata.*) }
    .data : { *(.data .data.*) }
    .bss : { *(.bss .bss.*) }
    /* Materialize the zero-initialized DMA buffers in the flat image. */
    .end : { BYTE(0) }
    /DISCARD/ : { *(.comment .note.* .eh_frame*) }
}
ASSERT(device_prng == 0, "device_prng entry must be first")
