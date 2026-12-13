/* What a firmware image needs for sb::logger's binary logs. INCLUDE this inside SECTIONS, after naming the region
 * that holds constants: REGION_ALIAS("SB_LOGGER_FLASH", FLASH);
 * The metadata and strings stay in the ELF file for the decoder, and take no memory on the device. */

/* The build ID, which the device sends so that the decoder can check it. Link with -Wl,--build-id. */
.note.gnu.build-id :
{
  . = ALIGN(4);
  sb_build_id_note = .;
  KEEP(*(.note.gnu.build-id))
} > SB_LOGGER_FLASH

sb_defmt 0 (INFO) :
{
  __start_sb_defmt = .;
  KEEP(*(sb_defmt))
  __stop_sb_defmt = .;
}

sb_defmt_str 0 (INFO) :
{
  __start_sb_defmt_str = .;
  KEEP(*(sb_defmt_str))
  __stop_sb_defmt_str = .;
}
