# Intégration avec le launcher

Comme pour les autres ports (HeartGold/SoulSilver, Platine), le choix de la
langue et de la version se fait **dans le launcher de l'utilisateur**, pas
dans un menu du jeu : le jeu expose seulement des réglages simples.

## Ce que le jeu offre au launcher

| Quoi | Comment | Remarques |
|---|---|---|
| Jeu | `pokediamond(.exe)` ou `pokepearl(.exe)` | deux jeux séparés, comme sur DS |
| Langue | argument `--lang fr\|en` | priorité la plus haute |
| | variable `PDP_LANG=fr\|en` | |
| | `config.ini` → `[options] language = auto\|fr\|en` | `auto` = langue de la ROM donnée par `--rom` (extraite au besoin), sinon la première langue déjà extraite |
| ROM | `--rom FICHIER\|DOSSIER` (variable `PDP_ROM`) | priorité la plus haute |
| | dossier de l'exe | |
| | `config.ini` → `[options] rom_dir = DOSSIER` | vide par défaut |
| | | ROM choisie par son en-tête (`ADA*` Diamant, `APA*` Perle), jamais par son nom ; extraite une seule fois |
| Sauvegarde | `--save FICHIER` | défaut : `save.bin` (Diamant), `save_pearl.bin` (Perle) à côté de l'exe |
| Taille de fenêtre | `--scale N` | sinon `[display] window_scale` |
| Données | `--data DOSSIER` (développement) | sinon détection automatique |

Codes de sortie : 0 normal ; 1 = données introuvables (une boîte de dialogue
a déjà expliqué au joueur quoi faire) ; 2 = argument inconnu.

## Où sont les données (dossier de l'exe)

```
pokediamond.exe   pokepearl.exe
config.ini                       créé au premier lancement (partagé)
<ROM>.nds                        ROM du joueur, ou dans rom_dir
pc_data/<langue>/                Diamant : ROM extraite (langue de la ROM)
pc_data_pearl/<langue>/          Perle
pc_data/en/, pc_data_pearl/en/   couche anglaise construite depuis le dépôt
mods/, mods/<langue>/            mods de Diamant (mods_pearl/ pour Perle)
save.bin, save_pearl.bin
```

- La couche anglaise ne contient que les textes (`msgdata/msg.narc`,
  construits par `tools/pc_port/build_lang_en.py`, cible `pdp_lang_en`) ;
  le reste vient de la ROM, quelle que soit sa langue. Avec une ROM
  anglaise, elle est inutile.
- **À trancher avec le launcher** : `tools/pc_port/package.py` ne met pas
  la couche anglaise dans le paquet (même statut que le dépôt pret public,
  mais construite à partir de la table de noms de l'archive de la ROM).
- Limites de l'anglais avec une ROM française : logo du titre et images
  contenant du texte restent en français.

## Ce qui ne doit jamais passer par le launcher

La ROM du joueur et les fichiers extraits : le joueur fournit sa propre ROM.
