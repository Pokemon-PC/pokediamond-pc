# Portage PC natif de Pokémon Diamant et Perle — feuille de route

Objectif : exécuter Pokémon Diamant et Pokémon Perle (pret/pokediamond)
nativement sur PC (Windows `.exe` d'abord, puis Linux), sans émulateur, au
même niveau de finition que les ports HeartGold et Platine : titre →
nouvelle partie → monde → combat → sauvegarde/rechargement, son, manette,
paquet, choix de la langue (français/anglais), clé `rom_dir`.

Le build DS (`make`, ROM « matching ») reste intact : tout le code PC est dans
`platform_pc/`, `tools/pc_port/`, ou sous `#ifdef PLATFORM_PC` avec le code
d'origine dans `#else`. La ROM du joueur fournit les données au premier
lancement ; ni ROM, ni données extraites, ni sauvegardes ne vont dans git ni
dans le paquet.

## Jalons

| Jalon | Contenu | Critère de sortie | État |
|---|---|---|---|
| **M0** Audit | Part de C et d'assembleur, choix de la méthode | §1 | ✅ |
| **R1** Traducteur | Asm ARM/Thumb → C symbolique | 0 instruction non traduite | ✅ 911 225 / 911 225 |
| **R2** Compilation | C traduit + C du jeu + SDK + couche Nitro, en 32 bits | `.exe` lié | ✅ |
| **M3** Démarrage | `NitroMain()` tourne | intro → titre sans plantage | ✅ |
| **M4/M5** Image | Moteurs 2D/3D (repris de HGSS) | titre, monde 3D, combats | ✅ titre, monde 3D, combats (2D + menus tactiles) |
| **M6** Son | Pilote son ARM7 (repris de HGSS) | musique du titre | |
| **M7** Jeu | Nouvelle partie → monde → combat → sauvegarde → rechargement ; langue ; manette | parcours scripté | |
| **M8** Finitions | Paquet Windows, Linux, docs joueur | paquet + test Linux | |

## 1. Audit (M0, 2026-11-25)

Dépôt : pret/pokediamond (`b623abef1`). Le dépôt reconstruit à l'identique
Diamant US rév. 5 (`pokediamond.us.sha1`) et Perle US rév. 5
(`pokepearl.us.sha1`), les deux ROM du joueur.

| Partie | C | Assembleur |
|---|---|---|
| `arm9/src` (jeu, programme principal) | 151 fichiers | — |
| `arm9/asm` (jeu, NitroSystem, MSL, runtime, Wi-Fi) | — | 349 fichiers, 6 083 fonctions |
| `arm9/overlays` (86 overlays) | 41 fichiers | 198 fichiers, 15 873 fonctions |
| `arm9/lib` (NitroSDK, FND, MSL) | 105 fichiers | 2 (syscall) |
| `arm7` | 30 fichiers | 858 fonctions |

Diamant est donc encore **majoritairement en assembleur** (environ 22 000
fonctions contre environ 4 000 en C). NitroSystem (G2D, G3D, GFD, SND) est
presque entièrement en assembleur.

## 2. Décisions

| Décision | Choix | Raison |
|---|---|---|
| Méthode | **Port hybride** : le C est compilé nativement, l'assembleur est traduit en C par `tools/pc_port/recomp/dprecomp.py` (dérivé du traducteur de Noire 2) | trop d'assembleur pour un portage à la main ; pas de décomp sœur à la même version de NitroSystem |
| Cible | **Programme 32 bits** (Windows : `i686-w64-mingw32-clang` de llvm-mingw ; Linux : `-m32`) | les structures partagées entre le C et le code traduit gardent la disposition DS (pointeurs de 4 octets) sans rien réécrire |
| Traduction | **Symbolique** : `ldr r0, =gSystem` → adresse hôte de `gSystem` ; `bl Heap_Alloc` → appel de la fonction C par un adaptateur ; `.word sub_x` → adresse hôte | le code ne dépend pas des adresses DS : il marche avec les données de la ROM française comme de l'anglaise ; les mods de code C restent possibles |
| Adaptateurs | `tools/pc_port/recomp/gen_glue.py` d'après les prototypes extraits par Clang (`protos.py`) : `ad_<f>` (registres ARM → appel C) pour chaque fonction C, y compris `static` ; point d'entrée natif typé pour chaque fonction traduite ; table d'appels indirects par adresse hôte | une seule convention à chaque frontière, générée |
| ARM7 | Remplacé par la couche Nitro PC (OS, FS, CARD, PAD/TP, RTC, son, radio vide) reprise de HeartGold | comme HGSS et Platine |
| Couche PC | `platform_pc/` : HAL de Platine (préfixe `PDP_`), couche Nitro de HeartGold adaptée aux en-têtes SDK de pokediamond (`nitro_compat/pdp_sdk_all.h`) | ces en-têtes sont « à plat » (`CARD_common.h`…), proches de ceux qu'utilise HGSS |
| Versions jumelles | `PDP_GAME_VERSION=DIAMOND` ou `PEARL` : deux exécutables (`pokediamond`, `pokepearl`), chacun n'accepte que sa ROM (code `ADA`/`APA` lu dans l'en-tête), avec ses données et sa sauvegarde | comme HeartGold/SoulSilver |

### Choix par module encore en assembleur

| Module | Choix |
|---|---|
| Code du jeu (`unk_*.s`, `scrcmd_*.s`, overlays) | (c) recompilation statique |
| NitroSystem G2D/G3D/GFD/SND/FND (`NNS_*.s`) | (c) recompilation statique (même version que le jeu, disposition DS garantie) |
| DGT, SOC/SSL/CPS/DWC/WCM/VCT (Wi-Fi) | (c) recompilation statique (code mort hors ligne) |
| MSL (bibliothèque C), runtime Metrowerks (division, flottants logiciels, 64 bits) | (b) à la main : `platform_pc/recomp/rt_native.c` (libc de l'hôte) |
| SPI (tactile, micro, alimentation), RTC externe, WM, CTRDG | (b) couche Nitro PC et `nitro/pd_sdk_extra_pc.c` |
| Fonctions `asm` dans des `.c` du SDK (matrices, FIFO) | (b) `nitro/sdk_asm_pc.c` ; `tools/pc_port/strip_funcs.py` les retire des copies du SDK |
| Fonctions `asm` du jeu avec variante `NONMATCHING` | C de la variante `NONMATCHING` |

## 3. Construire (Windows)

```
cmake -S platform_pc -B build-pc -G Ninja -DCMAKE_C_COMPILER=<llvm-mingw>/bin/i686-w64-mingw32-clang.exe -DCMAKE_ASM_COMPILER=<idem>
cmake --build build-pc
```

`-DPDP_GAME_VERSION=PEARL` dans un autre dossier de build pour Perle.

La configuration génère : index NARC (`gen_naix.py`), identifiants de
messages (`gen_msg_headers.py`), identifiants d'overlays (`gen_overlay_ids.py`),
copies du SDK sans fonctions `asm` (`strip_funcs.py`), prototypes
(`protos.py`), traduction (`dprecomp.py`), adaptateurs (`gen_glue.py`).

## 4. Journal

- 2026-11-25 : audit ; choix du port hybride 32 bits.
- 2026-11-26 : traducteur symbolique : 466 fichiers, 21 633 fonctions,
  911 225 instructions, 100 % traduites ; tout le C généré compile ; données
  de l'asm assemblées pour i686. Couche PC copiée et adaptée ; prototypes de
  249 fichiers C ; adaptateurs générés ; il ne restait que 56 fonctions de
  bibliothèque, écrites à la main (`rt_native.c`).
- 2026-11-26 : premier `.exe` lié (`build-pc/pokediamond.exe`). Corrigés en
  chemin : fonctions déclarées `.global` par les macros `*_func_start`,
  adresses de fonctions de la libc prises par le code traduit, NVRAM du
  firmware (réglages Wi-Fi) remplacée par une image en mémoire
  (`hle.txt`), registres 3D et diviseur écrits par le C natif
  (`registers.h`, bloc `PLATFORM_PC`), changements de banques VRAM
  (`GX_vramcnt.c`, `GX_state.c`, sous `PLATFORM_PC`). Vérifié en images :
  copyrights, intro (logo, héros), écran titre (logo Diamant, Dialga 3D),
  début de la nouvelle partie (texte du professeur Sorbier).
- Piège d'environnement : les `clang.exe` de llvm-mingw ont disparu un
  moment (restaurés) ; `clang-23.exe` avec `CMAKE_C_COMPILER_TARGET=i686-w64-mingw32`
  fait le même travail.
- 2026-11-26 (suite) : nouvelle partie jouée par script jusqu'à la chambre du
  héros (monde 3D, émission de télé). Corrigés : fuite de l'imprimante de
  texte (fonction déclarée `(void)` en C alors que l'asm lit `r0` : `text.c`,
  `unk_020061E8.c` ; `gen_glue.py` retient désormais la déclaration la plus
  large) ; traducteur : `bl` vers une étiquette (de la même fonction ou d'une
  autre) à portée d'une branche = appel d'un sous-programme, plus un saut
  long (registres et SP perdus sinon) ; données de l'asm alignées sur 4 en
  début de section ; variables d'overlay remises à leur état initial à chaque
  chargement (`gen_overlay_sections.py`). Outils : `tools/pc_port/newgame_test.sh`
  (partie scriptée + planche de captures), `contact_sheet.py`, trace des
  fonctions traduites avec r0, r1 et SP (`PDP_FNTRACE=N`).
- 2026-11-26 (soir) : histoire jouée par script jusqu'au starter, au premier
  combat, aux scènes qui suivent et aux combats sauvages de la Route 201, sans
  nouveau correctif du jeu. Outils de test (`pd_test_hooks_pc.c`) :
  `PDP_TEST_GOTO="X,Z[@CARTE];…"` (le joueur marche de case en case, appuie
  sur A pendant les scènes), `PDP_TEST_GOTO_STOP`, `PDP_TEST_IDLE_KEYS`
  (touches jouées quand le terrain est libre : sauvegarde après une scène de
  durée variable), `PDP_TEST_MAP` (plan ASCII autour du joueur),
  `tools/pc_port/map_events.py` (portes d'une carte), `tools/pc_port/play.sh`.
  Sauvegardes jalons locales (jamais publiées) : `build-pc/save_route201.bin`,
  `save_starter.bin`, `save_shoes.bin`.
- 2026-11-26 (soir) : deux bugs vus dans la fenêtre de sauvegarde, corrigés :
  - temps de jeu bloqué à 0:00 : il est compté sur le timer matériel 3
    (`arm9/src/timer3.c`), que la couche PC n'animait pas. Les timers 2 et 3
    avancent maintenant à chaque VBlank des cycles ARM9 d'une image, avec
    l'IRQ de débordement (`nitro_pc.c`, `timers_vblank`) ;
  - nom du joueur absent : `ov05_021E8310.s` lit sa table un mot *avant* le
    symbole (`[ov05_021F78C4 - 4]`), mot qui appartient sur DS à la donnée
    précédente d'un autre fichier. Le traducteur recopie désormais, devant le
    premier symbole en lecture seule de chaque fichier, les 16 derniers octets
    de la donnée qui le précède à l'adresse DS (`RODATA_TAILS`,
    `dprecomp.py` ; 65 fichiers concernés). Classe de bug à garder en tête :
    tables lues hors de leurs bornes, qui dépendent de l'ordre de l'éditeur
    de liens DS.
- Coordination : compilations complètes et longues parties de test par
  `D:/LUC/pokemonall/tools/heavy.sh` (`tools/pc_port/build.sh`).

## 5. Où en est le port (2026-11-26, soir)

**Vérifié par parties scriptées et captures :**

| Quoi | Diamant | Perle |
|---|---|---|
| Intro, écran titre (logo + légendaire en 3D) | ✅ US, ✅ FR | ✅ US, ✅ FR |
| Nouvelle partie complète (tactile, noms) → chambre en 3D | ✅ US | — |
| Monde : déplacements, escalier, dialogues, sortie dans Bourg Geon | ✅ US | — |
| Sauvegarde en jeu (menu) + rechargement « CONTINUER » | ✅ US | — |
| Route 201 → lac Vérité → choix du starter (Tortipouss) → combat contre Étourmi | ✅ US | — |
| Scènes suivantes (Prof. Sorbier, Maman, Chaussures de course), sauvegardes jalons | ✅ US | — |
| Combats sauvages (hautes herbes) : menu tactile, attaques, XP, niveau supérieur | ✅ US | — |
| Son (musique intro/titre produite ; WAV à écouter) | ✅ produit | — |
| Français (ROM FR `ADAF`/`APAF`) : textes, logo, « Game Freak présente » | ✅ | ✅ |
| Anglais avec une ROM française (`language = en`, couche `pdp_lang_en`) | ✅ (« My name is Rowan. ») | — |
| `rom_dir` + choix de la ROM par l'en-tête parmi plusieurs ROM | ✅ (Perle a pris `APAE` dans `roms/`) | ✅ |
| Paquet (`tools/pc_port/package.py`, exe allégé + README bilingue, 7,9 Mio) | ✅ construit | ✅ construit |
| Build DS « matching » (`check_ds_sources.py`) | ✅ 0 différence | |

**Correctifs du jour (classes) :** déclarations C plus étroites que l'asm
(paramètres manquants, retour `u16` d'un pointeur) ; `bl` vers une étiquette
= appel ; données de l'asm alignées ; variables d'overlay réinitialisées au
chargement ; archives localisées `resource/fra/…` cherchées couche par couche ;
membres d'archive absents de la ROM française (écran ESRB américain) ignorés
(`filesystem.c`, sous `PLATFORM_PC`) ; langue du jeu (`GAME_LANGUAGE`,
`gGameLanguage`) prise de la ROM ; prototypes extraits avec la bonne cible
(`--target`, 32 bits) quand le compilateur est `clang-NN.exe`.

**Bloquant de l'environnement :** un exécutable copié hors de son dossier de
build reste figé au démarrage (AVG). Le test du paquet en conditions réelles
(dossier vierge) demande une exception antivirus.

**Prochaines étapes :**
1. Continuer l'histoire (Littorella, Bonaugure) ; capture d'un Pokémon.
2. Perle : nouvelle partie + sauvegarde ; vérifier le français de Perle.
3. Écoute du son par l'utilisateur ; manette physique.
4. Paquet testé dans un dossier vierge (après l'exception antivirus) ;
   décider si la couche anglaise (textes du dépôt) est livrée dans le paquet.
5. Linux (32 bits, `-m32`, `HEAVY_POOL=wsl`).
6. Classes de bugs à chercher systématiquement : déclarations C de fonctions
   asm avec moins de paramètres ou un retour plus étroit que l'asm.
