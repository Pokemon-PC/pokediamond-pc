#ifndef POKEDIAMOND_CONFIG_H
#define POKEDIAMOND_CONFIG_H

#define VERSION_SAPPHIRE   1
#define VERSION_RUBY       2
#define VERSION_EMERALD    3
#define VERSION_FIRE_RED   4
#define VERSION_LEAF_GREEN 5
#define VERSION_DIAMOND    10
#define VERSION_PEARL      11

#define LANGUAGE_JAPANESE 1
#define LANGUAGE_ENGLISH  2
#define LANGUAGE_FRENCH   3
#define LANGUAGE_ITALIAN  4
#define LANGUAGE_GERMAN   5
#define LANGUAGE_SPANISH  7
#define LANGUAGE_KOREAN   8
#define LANGUAGE_COUNT    LANGUAGE_KOREAN

#ifdef DIAMOND
#define GAME_VERSION VERSION_DIAMOND
#else
#define GAME_VERSION VERSION_PEARL
#endif

#ifdef PLATFORM_PC
// PC port: one executable plays the French or the English ROM; the language
// comes from the player's ROM (or --lang), see platform_pc/nitro/nitro_pc.c
extern unsigned char gPcGameLanguage;
#define GAME_LANGUAGE gPcGameLanguage
#else
#define GAME_LANGUAGE LANGUAGE_ENGLISH
#endif

#endif // POKEDIAMOND_CONFIG_H
