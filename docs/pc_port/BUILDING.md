# Construire le portage PC de Diamant / Perle

## Prérequis (Windows)

- CMake ≥ 3.20, Ninja, Python 3 (`winget install Kitware.CMake Ninja-build.Ninja Python.Python.3.12`) ;
- **llvm-mingw** (`winget install MartinStorsjo.LLVM-MinGW.UCRT`) : le jeu est
  un programme **32 bits** (`i686-w64-mingw32-clang`), voir `PORTING_ROADMAP.md` §2 ;
- les sources de SDL2 (téléchargées par CMake, ou un dossier local donné par
  `FETCHCONTENT_SOURCE_DIR_SDL2`) ;
- votre ROM de Diamant ou de Perle (pour jouer et tester, jamais pour compiler).

Le compilateur Metrowerks et le Nitro SDK ne servent pas : ils ne sont ni
nécessaires ni à télécharger.

## Configurer et compiler

Le plus simple (dossier de build neuf configuré automatiquement) :

```
sh tools/pc_port/build.sh build-pc          # Diamant -> build-pc/pokediamond.exe
sh tools/pc_port/build.sh build-pc-pearl    # Perle   -> build-pc-pearl/pokepearl.exe
```

`build.sh` cherche llvm-mingw dans l'installation winget de l'utilisateur
(`$PDP_LLVM_BIN` pour un autre dossier) et les sources de SDL2 du port
HeartGold de la machine (`$PDP_SDL2_SRC`) ; la compilation passe par le
sémaphore `tools/heavy.sh` (`$HEAVY_SH`). À la main :

```
cmake -S platform_pc -B build-pc -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo ^
  -DCMAKE_C_COMPILER=<llvm-mingw>/bin/i686-w64-mingw32-clang.exe ^
  -DCMAKE_ASM_COMPILER=<llvm-mingw>/bin/i686-w64-mingw32-clang.exe ^
  -DPDP_GAME_VERSION=DIAMOND          (ou PEARL)
cmake --build build-pc
```

La configuration génère tout ce que le build DS produirait avec ses outils
(index NARC, identifiants de messages et d'overlays, copies du SDK sans
fonctions `asm`, prototypes, traduction de l'assembleur en C, adaptateurs) :
voir `PORTING_ROADMAP.md` §3. Elle est longue la première fois (tests de
SDL2), surtout si un antivirus analyse chaque programme de test.

**Ne jamais réutiliser** un dossier de build venant d'un autre emplacement
du dépôt ou d'un autre PC : `CMakeCache.txt` garde les chemins absolus.
Supprimer le dossier et reconfigurer.

## Données du jeu

Au premier lancement le jeu extrait la ROM (posée à côté de l'exe, donnée
par `--rom`/`PDP_ROM`, ou trouvée dans `rom_dir` de `config.ini`) dans
`pc_data/<langue>` (`pc_data_pearl/` pour Perle). La couche anglaise
(`pc_data/en`, textes du dépôt) est construite par la cible `pdp_lang_en`
(`tools/pc_port/build_lang_en.py`). Rien de cela n'est jamais commité ni
mis dans le paquet.

## Paquet

```
python tools/pc_port/package.py --build build-pc --game pokediamond
python tools/pc_port/package.py --build build-pc-pearl --game pokepearl
```

Dossier et zip dans `dist/` (exe allégé, README bilingue, dossier `mods/`
vide) ; l'exe complet reste dans `dist/symbols/` pour lire les plantages.

## Linux

Prévu en 32 bits (`-m32`, paquets multilib) sous WSL, un seul build Linux à
la fois (`HEAVY_POOL=wsl`). WSL n'est pas encore installé sur la machine de
développement (`wsl --install -d Ubuntu`, en administrateur).

## Problèmes fréquents

- **L'exe reste figé à 0 % de CPU** : l'antivirus (AVG) bloque un
  exécutable fraîchement compilé hors de son dossier de build ; ajouter une
  exception pour le dossier.
- **`Python was not found`** : après une installation par winget, le
  `PATH` du shell n'est pas à jour ; rouvrir le terminal.
