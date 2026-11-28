# Tester le portage PC de Diamant / Perle

Tous les tests automatiques sont **sans fenêtre visible** (`PDP_HIDDEN=1` :
fenêtre cachée, ni affichée ni prise de focus ; les captures marchent),
**muets** (`PDP_MUTE=1`), en avance rapide
(`PDP_TURBO=1`) et s'arrêtent seuls (`PDP_EXIT_AFTER=N` images). Les longues
séries passent par le sémaphore de la machine
(`D:/data/LUC/pokemonall/tools/heavy.sh`, voir `COORDINATION.md`).

Aucune variable `PDP_TEST_*` n'a d'effet si elle n'est pas définie : le jeu
d'un joueur ne passe jamais par ces crochets.

## 1. Vérifier que le build DS reste « matching »

```
git archive b623abef1 arm9 arm7 include include-mw | tar -x -C /tmp/orig
python tools/pc_port/check_ds_sources.py /tmp/orig
```

`b623abef1` est le dernier commit de pret/pokediamond repris. Le script
compare chaque source C/asm et chaque en-tête, code `PLATFORM_PC` retiré :
il doit afficher `0 files differ from the original on the DS`.

## 2. Parties scriptées

| Outil | Rôle |
|---|---|
| `tools/pc_port/newgame_test.sh LAST "DUMPS" ["KEYS"] ["TOUCH"]` | nouvelle partie depuis l'allumage (sauvegarde vierge) |
| `tools/pc_port/play.sh SAVE LAST "KEYS" "DUMPS" [ROM]` | courte partie depuis une sauvegarde de `build-pc` |
| `tools/pc_port/story_run.py --save S --out D` | histoire principale : 8 arènes, Conseil 4, Maître, Panthéon |
| `tools/pc_port/story_run.py --places --save S --out D` | tournée des lieux principaux par téléportation |
| `tools/pc_port/contact_sheet.py frame_*.png sheet.png` | planche contact des captures |
| `tools/pc_port/map_events.py MAP` | portes (warps) d'une carte |

Séquence « écran titre → CONTINUER » utilisée partout :
`PDP_TEST_KEYS=1500:START,1800:START,2100:A,2300:A` (le joueur a la main
vers l'image 2600).

### Parcours de l'histoire : `story_run.py`

Une étape par dresseur majeur, un processus du jeu par étape, chaque étape
partant de la sauvegarde de la précédente. Le joueur est téléporté devant
le dresseur (case lue dans `files/fielddata/eventdata`, objet repéré par son
sprite), se tourne vers lui et parle (`PDP_TEST_TALK`), puis A est pressé
tant que le terrain est occupé (`PDP_TEST_MASH`) : le vrai script tourne
(dialogue, combat, badge, CT), puis la partie est sauvegardée comme par le
menu (`PDP_TEST_SAVE_AT`). Byron (plateforme d'ascenseur) et le Conseil 4
(les salles replacent le joueur à l'entrée) sont combattus directement
(`PDP_TEST_TRAINER`), le badge de Byron posé à la main. L'équipe de test
(3 Carchacrok N.100, Draco-Griffe) est donnée à la première étape.

Options : `--exe`, `--rom`, `--lang fr|en`, `--only a,b`, `--from nom`,
`--no-team`, `--team`, `--move`. Rapport : `DIR/report.txt`, captures et
journal dans `DIR/<étape>/`.

### Variables d'environnement

| Variable | Effet |
|---|---|
| `PDP_ROM`, `PDP_LANG`, `--save`, `--data` | ROM, langue, sauvegarde, données |
| `PDP_MUTE=1`, `PDP_TURBO=1`, `PDP_EXIT_AFTER=N` | muet, avance rapide, arrêt après N images |
| `PDP_DUMP_FRAMES=N,M` | captures PNG des deux écrans à ces images |
| `PDP_TEST_KEYS=N:KEYS[*D],...` | touches tenues D images (6 par défaut) à partir de l'image N |
| `PDP_TEST_TOUCH=N:X:Y[>X2:Y2]` | toucher (ou glisser) l'écran tactile |
| `PDP_TEST_RESET_AT=N` | L+R+Start+Select (réinitialisation) |
| `PDP_TEST_POS=N` / `PDP_TEST_MAP=N` | position du joueur / plan ASCII autour de lui |
| `PDP_TEST_GOTO="X,Z[@CARTE];..."` | marche case par case (A pendant les scènes) ; `_FROM`, `_STOP`, `_A=0`, `_DEBUG` |
| `PDP_TEST_IDLE_KEYS=K,...` / `PDP_TEST_IDLE_FROM=N` | touches jouées une fois le terrain libre |
| `PDP_TEST_WARP=CARTE:X:Z[:N],...` | téléportation (8 au plus), terrain libre, pas avant l'image N |
| `PDP_TEST_TALK=N` | à partir de l'image N, terrain libre 30 images : HAUT puis A |
| `PDP_TEST_MASH=P[:N]` | A toutes les P images quand le terrain est occupé |
| `PDP_TEST_GIVE_MON=ESPÈCE:NIV,...` | Pokémon ajoutés à l'équipe (le joueur en est le dresseur d'origine) |
| `PDP_TEST_PARTY_LEVEL=N[+]` | équipe au niveau N (« + » : 1 point avant N+1) et soignée |
| `PDP_TEST_MOVES=EMPL:ATTAQUE,...` | attaques du 1er Pokémon ; style « Défini », texte rapide |
| `PDP_TEST_SPECIES=N` | le 1er Pokémon devient l'espèce N |
| `PDP_TEST_GIVE_ITEMS=OBJET[:Q],...` | objets ajoutés au Sac |
| `PDP_TEST_BADGES=N` | les N premiers badges |
| `PDP_TEST_FLAGS=F,!F` / `PDP_TEST_VARS=V:N` | drapeaux et variables d'évènement |
| `PDP_TEST_HEAL=1` | équipe soignée |
| `PDP_TEST_TRAINER=ID[:N]` | combat contre le dresseur ID |
| `PDP_TEST_WILD=ESPÈCE:NIV:N` | combat sauvage à l'image N |
| `PDP_TEST_SAVE_AT=N` | sauvegarde en jeu (celle du menu) à l'image N |
| `PDP_TEST_HOUR=H` | heure de l'horloge |
| `PDP_FNTRACE=N`, `PDP_BACKTRACE_AT=N`, `PDP_HEAPCHECK=1`, `PDP_WATCH` | débogage |

Lignes du journal utiles : `progress: frame F badges B money M`,
`progress: frame F map M`, `test: trainer ID battle over (result R)`
(1 = victoire), `test: Field_SaveGameNormal -> 1`, `[pdp:crash]`.

### Plantages

Détecteurs de classes de bugs :
`tools/pc_port/find_raw_code_ptrs.py` (adresses de fonctions cachées dans
des octets bruts de l'assembleur, appelées par leur adresse DS).


Une ligne `[pdp:crash]` donne l'exception, l'adresse et une pile ; pour le
code traduit de l'assembleur, `PDP_FNTRACE=N` journalise les N dernières
fonctions traduites appelées (avec r0, r1, SP).
