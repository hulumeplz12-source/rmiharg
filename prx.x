/* PS4 PRX linker script — matches segment layout of working reference PRX:
   PT[0] PT_LOAD R-X  (text)
   PT[1] PT_SCE_RELRO R-- (data.rel.ro)
   PT[2] PT_LOAD RW-  (data)
   PT[3] PT_SCE_MODULE_PARAM R-- (sce_module_param)
   PT[4] PT_DYNAMIC RW-
   PT[5] PT_TLS R--
   PT[6] PT_GNU_EH_FRAME R--
   PT[7] PT_SCE_DYNLIBDATA R-- (dynlib data)
*/

PHDRS
{
    text          PT_LOAD          FLAGS(5);        /* R-X */
    sce_relro     0x61000010       FLAGS(4);        /* PT_SCE_RELRO R-- */
    data          PT_LOAD          FLAGS(6);        /* RW- */
    sce_modparam  0x61000002       FLAGS(4);        /* PT_SCE_MODULE_PARAM */
    dynamic       PT_DYNAMIC       FLAGS(6);
    tls           PT_TLS           FLAGS(4);
    gnu_eh_frame  PT_GNU_EH_FRAME  FLAGS(4);
    sce_dynlib    0x61000000       FLAGS(4);        /* PT_SCE_DYNLIBDATA */
}

SECTIONS
{
    . = 0x4000;

    .text : ALIGN(0x4000) {
        __text_start = .;
        *(.text .text.*)
        *(.rodata .rodata.*)
        *(.eh_frame_hdr)
        *(.eh_frame)
    } :text :gnu_eh_frame

    . = ALIGN(0x4000);

    .data.rel.ro : ALIGN(0x4000) {
        __data_relro_start = .;
        KEEP(*(.data.rel.ro .data.rel.ro.*))
        __data_relro_end = .;
    } :sce_relro

    . = ALIGN(0x4000);

    .data.sce_module_param : ALIGN(0x4000) {
        KEEP(*(.data.sce_module_param))
    } :data :sce_modparam

    .data.sce_process_param : ALIGN(8) {
        KEEP(*(.data.sce_process_param))
    } :data

    .init_array : ALIGN(8) {
        KEEP(*(.init_array))
    } :data

    .fini_array : ALIGN(8) {
        KEEP(*(.fini_array))
    } :data

    .dynamic : ALIGN(8) {
        *(.dynamic)
    } :data :dynamic

    .got : ALIGN(8) {
        *(.got)
    } :data

    .got.plt : ALIGN(8) {
        *(.got.plt)
    } :data

    .data : ALIGN(8) {
        *(.data .data.*)
    } :data

    .tls : ALIGN(8) {
        *(.tdata .tdata.*)
        *(.tbss .tbss.*)
    } :data :tls

    .bss : ALIGN(8) {
        *(.bss .bss.*)
        *(COMMON)
    } :data

    /* SCE dynlib data section — NID/import tables go here */
    .sce_special : ALIGN(0x4000) {
        *(.sce_special)
    } :sce_dynlib

    /DISCARD/ : {
        *(.comment)
        *(.note*)
    }
}
