/*
 * rcdata.h - macros of the data files written by dprecomp.py (rcd_*.S):
 * the .data/.rodata/.bss of the asm half of pret/pokediamond, assembled for
 * the host. Included by the C preprocessor (the files are .S).
 */
#ifndef PD_RCDATA_H
#define PD_RCDATA_H

/* assembler name of a C symbol (i686 Windows prefixes an underscore) */
#if defined(_WIN32)
#define SYM(x) _##x
#else
#define SYM(x) x
#endif

/* Variables: a section per program module, so that the PC layer can restore
 * an overlay's variables when the game loads it again (as the DS does by
 * copying .data from the ROM and zeroing .bss), see gen_overlay_sections.py.
 * COFF sorts the grouped sections ".data$<module>$1" by name. */
#if defined(_WIN32)
#define DATA_SECTION(module) .section .data$##module##$1,"dw"
#else
#define DATA_SECTION(module) .section .data.pc_##module,"aw"
#endif

/* .incbin of a file of the repository (made by the graphics rules) */
#define INCBIN_PATH(p) PD_REPO_DIR "/" p

#endif
