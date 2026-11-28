#!/usr/bin/env python3
"""Scripted run through the main story of Diamond/Pearl on PC: the 8 gyms,
the Elite Four, the Champion and the Hall of Fame, one game process per step,
each step starting from the previous step's save (same method as the
Platinum port's story_run.py).

Each step warps the player in front of the trainer (tile read from the map's
event data, files/fielddata/eventdata), faces them and talks (PDP_TEST_TALK),
then presses A whenever the field is busy (PDP_TEST_MASH): the leader's real
script runs (dialogue, battle, badge, TM), then the game is saved
(PDP_TEST_SAVE_AT, the start-menu save). Trainers that cannot be reached by a
warp (Byron's elevator, the Elite Four rooms that put the player back at the
door) are fought directly (PDP_TEST_TRAINER), with the badge set by hand.
A step passes when its check holds (a new badge, the trainer beaten, the Hall
of Fame reached) and the game did not crash; screenshots are kept.

    python tools/pc_port/story_run.py --save START.bin --out DIR [--exe EXE]
           [--rom ROM] [--lang fr|en] [--only NAME,...] [--from NAME]
    python tools/pc_port/story_run.py --places --save START.bin --out DIR
           (warps through key locations, a screenshot of each)

START.bin: a save in the field. The first step gives a test team
(PDP_TEST_GIVE_MON, default 3 x Garchomp level 100) unless --no-team;
every step makes the lead a Garchomp (--lead) with Dragon Claw and Earthquake
(--move), at level 100, healed.
"""
import argparse
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "pc_port"))
import map_events  # noqa: E402

# name, map constant, leader's sprite id, check, frames[, extra environment]
# Extra variables put the gym in the state its entry script expects when the
# player has solved it (e.g. Eterna: VAR 0x40AE = trainers of the clock
# beaten; below 4 the entry script hides Gardenia, flags 418-421).
STEPS = [
    ("gym1_roark", "MAP_OREBURGH_GYM", 126, "badge", 20000),
    ("gym2_gardenia", "MAP_ETERNA_GYM", 127, "badge", 20000, {"PDP_TEST_VARS": "0x40AE:4"}),
    ("gym3_maylene", "MAP_VEILSTONE_GYM", 129, "badge", 20000),
    ("gym4_wake", "MAP_PASTORIA_GYM", 128, "badge", 20000),
    ("gym5_fantina", "MAP_HEARTHOME_GYM_LEADER_ROOM", 130, "badge", 20000),
    ("gym6_byron", "MAP_CANALAVE_GYM", 132, "trainer:TRAINER_LEADER_BYRON_BYRON", 20000,
     {"PDP_TEST_MOVES": "0:53,1:337"}),   # Flamethrower: Bronzor (Levitate) is immune to Earthquake
    ("gym7_candice", "MAP_SNOWPOINT_GYM", 131, "badge", 20000),
    ("gym8_volkner", "MAP_SUNYSHORE_GYM_ROOM_3", 133, "badge", 20000),
    ("e4_aaron", "MAP_POKEMON_LEAGUE_AARON_ROOM", 134, "trainer:TRAINER_ELITE_FOUR_AARON_AARON", 24000),
    ("e4_bertha", "MAP_POKEMON_LEAGUE_BERTHA_ROOM", 135, "trainer:TRAINER_ELITE_FOUR_BERTHA_BERTHA", 24000),
    ("e4_flint", "MAP_POKEMON_LEAGUE_FLINT_ROOM", 136, "trainer:TRAINER_ELITE_FOUR_FLINT_FLINT", 24000),
    ("e4_lucian", "MAP_POKEMON_LEAGUE_LUCIAN_ROOM", 137, "trainer:TRAINER_ELITE_FOUR_LUCIEN_LUCIAN", 24000),
    ("champion_cynthia", "MAP_POKEMON_LEAGUE_CYNTHIA_ROOM", 138, "hall_of_fame", 40000),
]

PLACES = [
    "MAP_TWINLEAF", "MAP_SANDGEM", "MAP_JUBLIFE", "MAP_OREBURGH", "MAP_FLOAROMA",
    "MAP_ETERNA_FOREST_EXTERIOR", "MAP_ETERNA_FOREST_INTERIOR", "MAP_ETERNA", "MAP_HEARTHOME",
    "MAP_AMITY_SQUARE", "MAP_SOLACEON", "MAP_SOLACEON_RUINS_1F_MAIN_ROOM", "MAP_VEILSTONE",
    "MAP_PASTORIA", "MAP_GREAT_MARSH_AREA_1", "MAP_CELESTIC", "MAP_CANALAVE", "MAP_IRON_ISLAND_EXTERIOR",
    "MAP_IRON_ISLAND_1F", "MAP_SNOWPOINT", "MAP_SUNYSHORE", "MAP_POKEMON_LEAGUE",
    "MAP_VICTORY_ROAD_1F", "MAP_MOUNT_CORONET_SOUTH_1F", "MAP_MOUNT_CORONET_SPEAR_PILLAR",
    "MAP_LAKE_VERITY", "MAP_LAKE_VALOR", "MAP_LAKE_ACUITY", "MAP_OLD_CHATEAU_ENTRANCE",
    "MAP_FUEGO_IRONWORKS_EXTERIOR", "MAP_VALLEY_WINDWORKS_EXTERIOR", "MAP_ROUTE_201", "MAP_ROUTE_210_SOUTH",
    "MAP_ROUTE_216", "MAP_ROUTE_217", "MAP_BATTLE_TOWER_LOBBY", "MAP_JUBLIFE_POKECENTER_1F",
    "MAP_JUBLIFE_TV_1F", "MAP_VEILSTONE_DEPARTMENT_STORE_1F", "MAP_HEARTHOME_SUPER_CONTEST_HALL_LOBBY",
    "MAP_SOLACEON_DAYCARE", "MAP_RESORT_AREA", "MAP_SURVIVAL_AREA", "MAP_FIGHT_AREA",
    "MAP_STARK_MOUNTAIN_EXTERIOR", "MAP_TURNBACK_CAVE_ENTRANCE", "MAP_HALL_OF_ORIGIN",
]

TITLE_KEYS = "1500:START,1800:START,2100:A,2300:A"   # title -> CONTINUE
WARP_AT = 2700


def constants(header, prefix):
    vals = {}
    for m in re.finditer(r"#define\s+(%s\w*)\s+(\d+)" % prefix, (ROOT / "include" / "constants" / header).read_text(encoding="utf-8")):
        vals[m.group(1)] = int(m.group(2))
    return vals


def objects(map_id):
    """Object events of a map: (sprite, flag, x, z)."""
    _, path = map_events.events_file(map_id)
    d = open(path, "rb").read()
    n = struct.unpack_from("<I", d, 0)[0]
    o = 4 + n * 20
    n = struct.unpack_from("<I", d, o)[0]
    o += 4
    out = []
    for i in range(n):
        f = struct.unpack_from("<10H2h2H", d, o + 32 * i)
        out.append((f[1], f[4], f[12], f[13]))
    return out


def warps(map_id):
    _, path = map_events.events_file(map_id)
    d = open(path, "rb").read()
    o = 0
    n = struct.unpack_from("<I", d, o)[0]
    o += 4 + n * 20
    n = struct.unpack_from("<I", d, o)[0]
    o += 4 + n * 32
    n = struct.unpack_from("<I", d, o)[0]
    o += 4
    return [struct.unpack_from("<HH", d, o + 12 * i) for i in range(n)]


def trainer_tile(map_id, sprite):
    for spr, flag, x, z in objects(map_id):
        if spr == sprite:
            return x, z, flag
    raise SystemExit(f"sprite {sprite} not found in map {map_id}")


def arrival_tile(map_id):
    w = warps(map_id)
    if w:
        return w[0]
    o = objects(map_id)
    if o:
        return o[0][2], o[0][3] + 1
    return 8, 8


def default_exe():
    return str(ROOT / "build-pc" / ("pokediamond.exe" if os.name == "nt" else "pokediamond"))


def run_step(a, workdir, save_in, env_extra, frames, dumps):
    workdir.mkdir(parents=True, exist_ok=True)
    for f in workdir.glob("frame_*.png"):
        f.unlink()
    shutil.copyfile(save_in, workdir / "save.bin")
    exe = pathlib.Path(a.exe).resolve()
    # pc_data/ and config.ini are found next to the exe; the save is given
    # with --save
    env = dict(os.environ)
    env.update({"PDP_TURBO": "1", "PDP_MUTE": "1", "PDP_HIDDEN": "1", "PDP_EXIT_AFTER": str(frames),
                "PDP_DUMP_FRAMES": ",".join(str(d) for d in dumps),
                "PDP_AUDIO_DUMP": ""})
    if a.rom:
        env["PDP_ROM"] = a.rom
    if a.lang:
        env["PDP_LANG"] = a.lang
    env.update(env_extra)
    t0 = time.time()
    with open(workdir / "log.txt", "w", encoding="utf-8", errors="replace") as log:
        r = subprocess.run([str(exe), "--save", str(workdir / "save.bin")], cwd=workdir, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=3600)
    return r.returncode, time.time() - t0, (workdir / "log.txt").read_text(encoding="utf-8", errors="replace")


def progress(log):
    first = last = None
    maps = []
    for m in re.finditer(r"progress: frame (\d+) badges (\d+) money (\d+)", log):
        b, mo = int(m.group(2)), int(m.group(3))
        if first is None:
            first = (b, mo)
        last = (b, mo)
    for m in re.finditer(r"progress: frame \d+ map (\d+)", log):
        maps.append(int(m.group(1)))
    return first, last, maps


def run_places(a, ids, out, save):
    results = []
    names = [p for p in PLACES if p in ids]
    missing = [p for p in PLACES if p not in ids]
    if missing:
        print("unknown maps skipped:", missing)
    every = 700
    for b in range(0, len(names), 8):   # nitro_pc.c holds 8 warps
        batch = names[b:b + 8]
        ws, dumps = [], []
        for i, p in enumerate(batch):
            x, z = arrival_tile(ids[p])
            at = WARP_AT + i * every
            ws.append(f"{ids[p]}:{x}:{z}:{at}")
            dumps.append(at + every - 50)
        frames = WARP_AT + len(batch) * every + 1500
        env = {"PDP_TEST_KEYS": TITLE_KEYS, "PDP_TEST_WARP": ",".join(ws), "PDP_TEST_MASH": f"20:{WARP_AT}"}
        wd = out / f"places_{b // 8}"
        rc, secs, log = run_step(a, wd, save, env, frames, dumps)
        _, _, maps = progress(log)
        crashed = "crash]" in log
        for i, p in enumerate(batch):
            ok = ids[p] in maps and not crashed
            shot = wd / ("frame_%06d.png" % dumps[i])
            if shot.exists():
                shutil.copyfile(shot, out / f"place_{p.lower()}.png")
            results.append((p, ok, f"map {ids[p]}{' reached' if ok else ' NOT reached'}"))
            print(f"{'PASS' if ok else 'FAIL'} {p}", flush=True)
    return results


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--save", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--exe", default=default_exe())
    ap.add_argument("--rom")
    ap.add_argument("--lang")
    ap.add_argument("--only")
    ap.add_argument("--from", dest="start")
    ap.add_argument("--no-team", action="store_true")
    ap.add_argument("--places", action="store_true")
    ap.add_argument("--team", default="445:100,445:100,445:100")
    ap.add_argument("--move", default="0:337,1:89", help="PDP_TEST_MOVES (default Dragon Claw, Earthquake)")
    ap.add_argument("--lead", default="445", help="PDP_TEST_SPECIES: species of the first party Pokemon (default Garchomp)")
    a = ap.parse_args()

    ids = constants("maps.h", "MAP_")
    trainers = constants("trainers.h", "TRAINER_")
    out = pathlib.Path(a.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    save = pathlib.Path(a.save).resolve()
    if a.places:
        results = run_places(a, ids, out, save)
    else:
        results = []
        steps = STEPS
        if a.start:
            steps = steps[[s[0] for s in steps].index(a.start):]
        if a.only:
            steps = [s for s in steps if s[0] in a.only.split(",")]
        first = True
        hof = ids["MAP_POKEMON_LEAGUE_HALL_OF_FAME"]
        for name, map_const, sprite, check, frames, *extra in steps:
            mid = ids[map_const]
            x, z, flag = trainer_tile(mid, sprite)
            env = {
                "PDP_TEST_KEYS": TITLE_KEYS,
                "PDP_TEST_WARP": f"{mid}:{x}:{z + 1}:{WARP_AT}",
                "PDP_TEST_TALK": str(WARP_AT + 100),
                "PDP_TEST_MASH": f"10:{WARP_AT}",
                "PDP_TEST_SAVE_AT": str(frames - 900),
                "PDP_TEST_MOVES": a.move,
                "PDP_TEST_PARTY_LEVEL": "100",
                "PDP_TEST_SPECIES": a.lead,
                "PDP_TEST_HEAL": "1",
            }
            if check.startswith("trainer:"):
                env.pop("PDP_TEST_TALK")
                env["PDP_TEST_TRAINER"] = f"{trainers[check[8:]]}:{WARP_AT + 300}"
                if name.startswith("gym"):
                    env["PDP_TEST_BADGES"] = str(int(name[3]))
            if flag:
                env["PDP_TEST_FLAGS"] = f"!{flag}"
            if extra:
                env.update(extra[0])
            if first and not a.no_team:
                env["PDP_TEST_GIVE_MON"] = a.team
            talk = WARP_AT + 400
            dumps = [talk + 200, talk + 1500, frames // 2, frames - 1000, frames - 10]
            wd = out / name
            rc, secs, log = run_step(a, wd, save, env, frames, dumps)
            p0, p1, maps = progress(log)
            crashed = "crash]" in log
            saved = re.search(r"test: Field_SaveGameNormal -> [1-9]", log) is not None
            if check == "badge":
                ok = p0 is not None and p1[0] > p0[0]
            elif check.startswith("trainer:"):
                m = re.search(r"test: trainer \d+ battle over \(result (\d+)\)", log)
                ok = m is not None and int(m.group(1)) == 1
            else:
                ok = hof in maps
            ok = ok and not crashed and rc == 0
            lang = re.search(r"nitro: language (\w+)", log)
            detail = (f"lang {lang.group(1) if lang else '?'}, badges/money {p0}->{p1}, maps {maps[-3:]}, "
                      f"saved {saved}, rc {rc}, {secs:.0f} s")
            print(f"{'PASS' if ok else 'FAIL'} {name}: {detail}", flush=True)
            results.append((name, ok, detail))
            if saved:
                save = wd / "save.bin"
            first = False
            if not ok and not saved:
                print("stopping: no save to continue from")
                break
    with open(out / "report.txt", "w", encoding="utf-8") as f:
        for name, ok, detail in results:
            f.write(f"{'PASS' if ok else 'FAIL'} {name}: {detail}\n")
    print(f"{sum(1 for r in results if r[1])}/{len(results)} passed; report: {out / 'report.txt'}")
    return 0 if results and all(r[1] for r in results) else 1


if __name__ == "__main__":
    sys.exit(main())
