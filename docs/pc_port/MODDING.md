# Modder le portage PC / Modding the PC port

## 1. Mods de données (sans recompiler)

Le jeu lit chaque fichier du système de fichiers de la cartouche (NitroFS)
en cherchant d'abord dans les couches de mods, puis dans les données
extraites de la ROM :

1. `mods/<langue>/<chemin>` (Perle : `mods_pearl/<langue>/…`)
2. `mods/<chemin>`
3. `pc_data/<langue>/<chemin>` (couche anglaise éventuelle, puis ROM)

`<chemin>` est le chemin du fichier dans la ROM, par exemple
`poketool/personal/personal.narc` (statistiques des espèces),
`fielddata/script/scr_seq_release.narc` (scripts),
`fielddata/eventdata/zone_event_release.narc` (personnages et portes),
`msgdata/msg.narc` (textes), `battle/trdata/…` (dresseurs). Un fichier posé
dans `mods/` remplace celui de la ROM sans y toucher ; supprimer le fichier
annule le mod. Les outils du dépôt (`knarc`, `msgenc`, `nitrogfx`…)
fabriquent ces fichiers depuis les sources de `files/`.

## 2. Mods de code (recompiler)

Le C du jeu (`arm9/src`, overlays) se modifie et se recompile comme le
reste (`docs/pc_port/BUILDING.md`). Les fonctions encore en assembleur
(`arm9/asm`, `arm9/overlays/*/asm`) sont traduites en C à chaque
configuration (`tools/pc_port/recomp/dprecomp.py`) : on peut modifier
l'assembleur, ou décompiler une fonction en C — le traducteur prend alors
la version C, et les appels depuis l'assembleur passent par un adaptateur
généré. Pour garder la ROM DS « matching », tout changement propre au PC va
sous `#ifdef PLATFORM_PC`.

## English summary

Data mods: put a file at its ROM path under `mods/` (or `mods/<lang>/`;
`mods_pearl/` for Pearl): it overrides the ROM's file. Code mods: edit the C
(or the assembly, translated to C at configure time) and rebuild; keep
PC-only changes under `#ifdef PLATFORM_PC`.
