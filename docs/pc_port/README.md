# Portage PC natif de Pokémon Diamant / Perle — documentation

| Document | Pour qui | Contenu |
|---|---|---|
| [README_PC.md](README_PC.md) | joueurs | installation, ROM (`rom_dir`), langue, commandes, options, limites (FR/EN) ; copié dans le paquet sous le nom `README.txt` |
| [LAUNCHER.md](LAUNCHER.md) | auteur du launcher | ce que le jeu accepte (arguments, variables, `config.ini`), où sont les données |
| [MODDING.md](MODDING.md) | moddeurs | mods de données (couches de fichiers), mods de code |
| [BUILDING.md](BUILDING.md) | développeurs | compiler (Windows, Linux prévu), paquet, problèmes fréquents |
| [TESTING.md](TESTING.md) | développeurs | matching DS, parties scriptées, parcours de l'histoire, toutes les variables `PDP_*` |

Architecture, décisions (port hybride 32 bits, traducteur asm → C), état
détaillé et journal : [`PORTING_ROADMAP.md`](../../PORTING_ROADMAP.md) à la
racine du dépôt.

Règle absolue : ni ROM, ni données extraites (`pc_data/`, `pc_data_pearl/`),
ni sauvegarde ne doivent être commitées ou distribuées. Le joueur fournit la
ROM de sa propre cartouche.
