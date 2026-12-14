/* vita-elf-create appends its import tables to the executable segment.
   Leave room before the SDK linker script aligns the writable segment. */
SECTIONS { . = . + 0x2000; }
INSERT AFTER .eh_frame;
