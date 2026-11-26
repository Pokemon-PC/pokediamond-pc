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
| **M4/M5** Image | Moteurs 2D/3D (repris de HGSS) | titre, monde 3D, combats | ⏳ titre ✅, chambre 3D ✅, combats à voir |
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
- Coordination : compilations complètes et longues parties de test par
  `D:/LUC/pokemonall/tools/heavy.sh` (`tools/pc_port/build.sh`).

## 5. Où en est le port (2026-11-26, version de travail publiée)

**Fonctionne (Diamant US, vérifié par parties scriptées et captures) :**
copyrights, intro, écran titre (logo + Dialga 3D), nouvelle partie complète
(Prof. Sorbier, écrans tactiles OUI/NON et Poké Ball, choix du garçon, noms
du joueur et du rival), arrivée dans la chambre du héros en 3D (émission de
télé). Le build DS reste « matching » (`tools/pc_port/check_ds_sources.py` :
0 fichier différent une fois le code `PLATFORM_PC` retiré).

**Dernier correctif en cours de test :** déclaration `u16` de
`ov05_021E7184` (rend un pointeur de tâche) dans `scrcmd.c`, qui faisait
planter la commande de script 0x259 au moment de l'ouverture du menu.

**Prochaines étapes, dans l'ordre :**
1. Menu de terrain + sauvegarde en jeu, puis rechargement (« CONTINUER »).
2. Sortir de la maison, Bourg Geon, Route 201, choix du starter, premier combat.
3. Son (musique du titre) — écoute par l'utilisateur.
4. Langues : couche anglaise depuis le dépôt et données françaises de la ROM
   du joueur (ROM Diamant/Perle FR à fournir), `language = auto|fr|en`.
5. `rom_dir` (déjà dans la couche PC reprise de Platine), vérifier la
   sélection par en-tête `ADA`/`APA` ; build Perle (`-DPDP_GAME_VERSION=PEARL`).
6. Paquet (exe + README, données extraites au premier lancement), docs joueur.
7. Linux (32 bits, `-m32`, via `HEAVY_POOL=wsl`).

**Classes de bugs propres au port hybride (à chercher ailleurs aussi) :**
- fonction déclarée en C avec moins de paramètres que l'asm n'en lit
  (l'appelant DS laissait la valeur dans un registre) ;
- retour déclaré plus étroit (`u8`/`u16`) que ce que l'asm rend vraiment
  (sur DS l'appelant ne tronque pas) ;
- `bl` vers une étiquette : appel ou saut long selon la portée (traducteur).
