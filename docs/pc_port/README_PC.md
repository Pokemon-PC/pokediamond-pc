Pokémon Version Diamant / Perle — portage PC natif / native PC port
==================================================================

(English below)

FRANÇAIS
--------

Ce programme fait tourner Pokémon Version Diamant (`pokediamond.exe`) et
Pokémon Version Perle (`pokepearl.exe`) nativement sur PC, à partir du code
source décompilé du jeu (projet pret/pokediamond). Il ne contient AUCUNE
donnée du jeu : vous devez fournir la ROM de VOTRE PROPRE cartouche.

**État** : l'aventure principale a été jouée de bout en bout par des
parties automatiques, en français et en anglais (nouvelle partie, monde,
combats, 8 arènes, Conseil 4, Maître, Panthéon, générique, sauvegarde et
rechargement). Pas encore testés : une vraie manette, Linux, et l'écoute du
son par un humain (le signal a été vérifié). Détails : `PORTING_ROADMAP.md`
dans le dépôt.

### Installation

1. Décompressez ce dossier où vous voulez.
2. Copiez la ROM de votre cartouche dans ce dossier, à côté de l'exécutable :
   Diamant (code de jeu `ADA…`) pour `pokediamond.exe`, Perle (`APA…`) pour
   `pokepearl.exe`.
3. Lancez l'exécutable. Au premier lancement, les fichiers du jeu sont
   extraits dans `pc_data/<langue>` (Diamant) ou `pc_data_pearl/<langue>`
   (Perle), en quelques secondes. Vous pouvez ensuite retirer la ROM.

Les deux versions sont deux jeux séparés, comme sur la console : chacune
n'accepte que sa propre ROM et garde ses propres données, mods et sauvegarde
(`save.bin` pour Diamant, `save_pearl.bin` pour Perle). Elles peuvent donc
être installées dans le même dossier.

La ROM peut aussi rester dans un autre dossier : indiquez-le dans
`config.ini`, section `[options]`, clé `rom_dir` (par ex.
`rom_dir = D:\Jeux\roms`). Le jeu cherche dans cet ordre : le chemin donné
par `--rom` (fichier ou dossier), le dossier du jeu, puis `rom_dir`. La bonne
ROM est reconnue par son **en-tête** (code de jeu), jamais par son nom : le
dossier peut contenir les ROM d'autres jeux.

### Langue

Réglage `language` dans `config.ini` (section `[options]`) : `auto` (langue
de la ROM, par défaut), `fr` ou `en` ; ou option `--lang fr|en` au lancement.
En `auto`, une ROM donnée par `--rom` impose sa langue ; sinon le jeu reprend
la langue déjà extraite.

### Commandes par défaut

| DS | Clavier | Manette |
|---|---|---|
| Croix | Flèches | Croix / stick gauche |
| A / B / X / Y | X / Z / S / A | positions Nintendo (droite = A, bas = B) |
| L / R | Q / W | gâchettes hautes |
| Start / Select | Entrée / Maj droite ou Retour arrière | Start / Back |
| Écran tactile | souris (clic gauche) | — |

Raccourcis : **Tab** avance rapide (maintenue), **F8** avance rapide on/off,
**M** couper le son, **F12** capture d'écran, **F9** disposition des écrans,
**F10** couvercle (veille), **F11** plein écran, **Échap** quitter.
Réinitialisation : L+R+Start+Select, comme sur la console.

Tout se change dans `config.ini` (touches, manette, raccourcis, avance
rapide, plein écran, disposition `large_top` / `stacked` / `side_by_side`,
étirement, taille de fenêtre, filtre d'image) ; supprimez le fichier pour
revenir aux réglages par défaut.

### Options de lancement

`pokediamond.exe [--lang fr|en] [--rom FICHIER|DOSSIER] [--save FICHIER] [--scale N] [--data DOSSIER]`
(idem pour `pokepearl.exe`).

### Sauvegardes

512 Kio, au format de la mémoire de la cartouche : la même sauvegarde
fonctionne sous Windows et sous Linux. Pour la protéger, copiez le fichier.

### Problèmes fréquents

- **« Game data not found »** : la ROM n'est ni à côté du jeu ni dans
  `rom_dir`, ou ce n'est pas la bonne version (une ROM de Perle est refusée
  par `pokediamond.exe` et inversement).
- **L'antivirus bloque l'exécutable** : faux positif fréquent avec les
  programmes non signés ; ajoutez une exception pour le dossier du jeu.
- **Fenêtre noire / « OpenGL 3.3 required »** : mettez à jour le pilote de la
  carte graphique.
- **Changer de ROM** : supprimez `pc_data/` (ou `pc_data_pearl/`).
- **Plantage** : la console affiche une ligne `[pdp:crash]`, utile pour un
  rapport de bug.

### Limites

Pas de fonctions sans fil ni en ligne (échanges, combats sans fil, Wi-Fi,
GTS, Souterrain à plusieurs), ni de transfert depuis une cartouche GBA
(Parc des Amis).


ENGLISH
-------

This program runs Pokémon Diamond (`pokediamond.exe`) and Pokémon Pearl
(`pokepearl.exe`) natively on PC, built from the game's decompiled source
code (pret/pokediamond). It contains NO game data: you must provide the ROM
dumped from YOUR OWN cartridge.

**Status**: the main adventure was played from start to end by automated
runs, in French and in English (new game, overworld, battles, 8 gyms, Elite
Four, Champion, Hall of Fame, credits, saving and loading). Not tested yet:
a real gamepad, Linux, and listening to the sound (the signal was checked).
Details: `PORTING_ROADMAP.md` in the repository.

### Setup

1. Unzip this folder anywhere.
2. Copy your cartridge ROM next to the executable: Diamond (game code
   `ADA…`) for `pokediamond.exe`, Pearl (`APA…`) for `pokepearl.exe`.
3. Run it. On first run the game files are extracted to `pc_data/<language>`
   (Diamond) or `pc_data_pearl/<language>` (Pearl). You can remove the ROM
   afterwards.

The two versions are separate games, as on the console: each accepts only
its own ROM and keeps its own data, mods and save (`save.bin` for Diamond,
`save_pearl.bin` for Pearl), so both can live in one folder.

The ROM can also stay in another folder: set `rom_dir` in `config.ini`
(`[options]`). Search order: `--rom` (file or folder), the game's folder,
then `rom_dir`. The right ROM is recognized by its **header** (game code),
never by its name.

### Language

`language` in `config.ini` (`[options]`): `auto` (the ROM's language,
default), `fr` or `en`; or start with `--lang fr|en`.

### Default controls

Arrows = D-pad, X/Z/S/A = A/B/X/Y, Q/W = L/R, Enter = Start, Right Shift or
Backspace = Select, mouse = touch screen. Gamepads use Nintendo positions
(east = A, south = B). Hotkeys: Tab fast-forward (hold), F8 fast-forward
toggle, M mute, F12 screenshot, F9 screen layout, F10 lid, F11 fullscreen,
Esc quit. Soft reset: L+R+Start+Select. Everything is configurable in
`config.ini`.

### Limitations

No wireless or online features (trades, wireless battles, Wi-Fi, GTS,
multiplayer Underground) and no GBA cartridge migration (Pal Park).
