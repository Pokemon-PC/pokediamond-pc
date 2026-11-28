/*
 * pd_test_hooks_pc.c - Diamond/Pearl side of the scripted-test hooks of the
 * PC layer (platform_pc/nitro/nitro_pc.c, weak references there):
 *   PDP_TEST_POS=N            log map and player tile every N frames
 *   PDP_TEST_WARP=MAP:X:Z[:N] warp there once the field is idle
 * Test helpers only: nothing here runs unless a PDP_TEST_* variable is set.
 */
#include "global.h"
#include "field_system.h"
#include "heap.h"
#include "main.h"
#include "overlay_manager.h"
#include "map_object.h"
#include "player_avatar.h"
#include "task.h"
#include "PAD_pad.h"

/* the field's main overlay templates (arm9/asm/unk_02035068.s): new game and
 * continue */
extern struct OverlayManagerTemplate UNK_020F2B7C;
extern struct OverlayManagerTemplate UNK_020F2B8C;
/* the warp task of the WARP script command (arm9/asm/unk_02048904.s) */
extern BOOL sub_020491C4(TaskManager *taskManager);

FieldSystem *pc_test_field_system(void) {
    struct OverlayManager *m = UNK_02016FA8.overlayManager;
    if (m == NULL) {
        return NULL;
    }
    if (m->template.initFunc != UNK_020F2B7C.initFunc && m->template.initFunc != UNK_020F2B8C.initFunc) {
        return NULL;
    }
    return (FieldSystem *)OverlayManager_GetData(m);
}

BOOL pc_test_player_pos(int *mapId, int *x, int *z) {
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL || fs->location == NULL || fs->playerAvatar == NULL) {
        return FALSE;
    }
    *mapId = (int)fs->location->mapId;
    *x = (int)PlayerAvatar_GetXCoord(fs->playerAvatar);
    *z = (int)PlayerAvatar_GetZCoord(fs->playerAvatar);
    return TRUE;
}

BOOL pc_test_field_idle(void) {
    FieldSystem *fs = pc_test_field_system();
    return fs != NULL && fs->playerAvatar != NULL && fs->taskManager == NULL;
}

/* Same task as the WARP script command (CallTask_ScriptWarp), started on
 * the idle field. Environment: state, map, warp id (-1: coordinates), x, z,
 * facing direction. */
void pc_test_warp(u32 mapId, u32 x, u32 z) {
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL || fs->taskManager != NULL) {
        return;
    }
    u32 *env = Heap_AllocAtEnd(HEAP_ID_FIELD, 0x18);
    env[0] = 0;
    env[1] = mapId;
    env[2] = (u32)-1;
    env[3] = x;
    env[4] = z;
    env[5] = 1;   /* facing down */
    FieldSystem_CreateTask(fs, (TaskFunc)sub_020491C4, env);
}

/* PDP_TEST_MAP=N: ASCII map of the field around the player: '@' player,
 * '#' blocked tile, '.' free, 'g' tall grass-like behaviors (0x02/0x03),
 * '~' water (0x10-0x17), '=' other behavior. */
extern BOOL sub_0204A6B4(FieldSystem *fieldSystem, s32 x, s32 z);   /* tile blocked */
extern u8 GetMetatileBehavior(FieldSystem *fieldSystem, s32 x, s32 z);
extern int printf(const char *, ...);

BOOL pc_test_map_dump(int rx, int rz) {
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL || fs->playerAvatar == NULL || fs->taskManager != NULL) {
        return FALSE;
    }
    int px = (int)PlayerAvatar_GetXCoord(fs->playerAvatar);
    int pz = (int)PlayerAvatar_GetZCoord(fs->playerAvatar);
    printf("[map] map=%u player=(%d,%d), x %d..%d, z %d..%d\n", (unsigned)fs->location->mapId,
           px, pz, px - rx / 2, px + rx / 2, pz - rz / 2, pz + rz / 2);
    for (int z = pz - rz / 2; z <= pz + rz / 2; z++) {
        char line[256];
        int n = 0;
        for (int x = px - rx / 2; x <= px + rx / 2 && n < 250; x++) {
            char c;
            if (x == px && z == pz) {
                c = '@';
            } else if (sub_0204A6B4(fs, x, z)) {
                c = '#';
            } else {
                u8 b = GetMetatileBehavior(fs, x, z);
                c = b == 0 ? '.' : (b == 2 || b == 3) ? 'g' : (b >= 0x10 && b <= 0x17) ? '~' : '=';
            }
            line[n++] = c;
        }
        line[n] = '\0';
        printf("[map] %4d %s\n", z, line);
    }
    /* the active map objects: id, sprite, tile */
    LocalMapObject *obj;
    s32 idx = 0;
    while (MapObjectManager_GetNextObjectWithFlagFromIndex(fs->mapObjectManager, &obj, &idx, MAPOBJECTFLAG_ACTIVE)) {
        printf("[map] object id %u sprite %u at (%u,%u)\n", (unsigned)MapObject_GetID(obj), (unsigned)MapObject_GetSpriteID(obj),
               (unsigned)MapObject_GetXCoord(obj), (unsigned)MapObject_GetZCoord(obj));
    }
    return TRUE;
}

/* PDP_TEST_GOTO="X,Z[@MAP];X,Z;..." walks the player to each tile in turn
 * (x first, then z), from frame PDP_TEST_GOTO_FROM (default 0). While the
 * field is busy (dialogs, scripts) it presses A every 30 frames
 * (PDP_TEST_GOTO_A=0 disables that). PDP_TEST_GOTO_STOP=F ends the walk
 * at frame F. A step naming a map waits for it (doors
 * and stairs: the walk into the warp tile is the next step's job). */
#include <stdlib.h>
#define GOTO_MAX 64
static struct { int x, z, map; } s_goto[GOTO_MAX];
static int s_goto_n = -1, s_goto_i;
static u32 s_goto_from, s_goto_stop = 0xFFFFFFFF;
static int s_goto_press_a = 1;

static void goto_read(void) {
    s_goto_n = 0;
    const char *e = getenv("PDP_TEST_GOTO");
    const char *f = getenv("PDP_TEST_GOTO_FROM");
    const char *a = getenv("PDP_TEST_GOTO_A");
    s_goto_from = f ? (u32)strtoul(f, NULL, 10) : 0;
    const char *st = getenv("PDP_TEST_GOTO_STOP");
    s_goto_press_a = !(a && a[0] == '0');
    if (st) s_goto_stop = (u32)strtoul(st, NULL, 10);
    while (e && *e && s_goto_n < GOTO_MAX) {
        char *n;
        s_goto[s_goto_n].x = (int)strtol(e, &n, 10);
        if (*n != ',') break;
        s_goto[s_goto_n].z = (int)strtol(n + 1, &n, 10);
        s_goto[s_goto_n].map = -1;
        if (*n == '@') s_goto[s_goto_n].map = (int)strtol(n + 1, &n, 10);
        s_goto_n++;
        e = *n == ';' ? n + 1 : NULL;
    }
}

static u16 goto_buttons(u32 frame);
u16 pc_test_idle_keys(u32 frame);
static u16 story_frame(u32 frame);
u16 pc_test_auto_buttons(u32 frame) {
    return goto_buttons(frame) | pc_test_idle_keys(frame) | story_frame(frame);
}

static u16 goto_buttons(u32 frame) {
    if (s_goto_n < 0) goto_read();
    if (s_goto_i >= s_goto_n || frame < s_goto_from || frame >= s_goto_stop) return 0;
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL || fs->playerAvatar == NULL) return 0;
    if (getenv("PDP_TEST_GOTO_DEBUG") && frame % 100 == 0) {
        printf("[goto] f=%u step %d/%d task=%p\n", (unsigned)frame, s_goto_i, s_goto_n, (void *)fs->taskManager);
    }
    if (fs->taskManager != NULL) {     /* busy: talk on */
        return (s_goto_press_a && frame % 30 == 0) ? PAD_BUTTON_A : 0;
    }
    int map = (int)fs->location->mapId;
    int x = (int)PlayerAvatar_GetXCoord(fs->playerAvatar);
    int z = (int)PlayerAvatar_GetZCoord(fs->playerAvatar);
    static u16 last_dir;
    if (s_goto[s_goto_i].map >= 0 && s_goto[s_goto_i].map != map) {
        return last_dir;   /* not on the step's map yet: keep pushing (door, stairs) */
    } else if (x == s_goto[s_goto_i].x && z == s_goto[s_goto_i].z) {
        printf("[goto] f=%u reached %d,%d map %d\n", (unsigned)frame, x, z, map);
        s_goto_i++;
        return 0;
    }
    int tx = s_goto[s_goto_i].x, tz = s_goto[s_goto_i].z;
    /* blocked (no progress for 40 frames): try the other axis first for a while */
    static int px = -1, pz = -1, still, z_first;
    if (x == px && z == pz) {
        if (++still == 40) {
            z_first = !z_first;
            still = 0;
        }
    } else {
        still = 0;
        px = x;
        pz = z;
    }
    u16 hx = x < tx ? PAD_KEY_RIGHT : x > tx ? PAD_KEY_LEFT : 0;
    u16 hz = z < tz ? PAD_KEY_DOWN : z > tz ? PAD_KEY_UP : 0;
    /* blocked on the only axis left: step aside (alternately) to go round */
    if (z_first && hz == 0) {
        hz = (frame / 160) % 2 ? PAD_KEY_UP : PAD_KEY_DOWN;
    } else if (z_first == 0 && hx == 0 && still > 30) {
        hx = (frame / 160) % 2 ? PAD_KEY_LEFT : PAD_KEY_RIGHT;
    }
    u16 d = z_first ? (hz ? hz : hx) : (hx ? hx : hz);
    if (d != 0) {
        last_dir = d;
    }
    return last_dir;
}

/* PDP_TEST_IDLE_KEYS="X,DOWN,A,..." from frame PDP_TEST_IDLE_FROM: once the
 * field has been idle for 90 frames (pressing A on scenes until then, see
 * PDP_TEST_GOTO_A), press those keys one by one, 45 frames apart (held 4
 * frames); the PDP_TEST_GOTO walk ends at PDP_TEST_IDLE_FROM. For menus after scenes whose length varies (an
 * in-game save after a cutscene). Names: A B X Y L R START SELECT UP DOWN
 * LEFT RIGHT. */
#include <string.h>
static u16 s_idle_keys[64];
static int s_idle_n = -1, s_idle_i;
static u32 s_idle_from, s_idle_start;

static u16 key_bit(const char *k, size_t n) {
    static const struct { const char *name; u16 bit; } names[] = {
        { "A", PAD_BUTTON_A }, { "B", PAD_BUTTON_B }, { "X", PAD_BUTTON_X }, { "Y", PAD_BUTTON_Y },
        { "L", PAD_BUTTON_L }, { "R", PAD_BUTTON_R }, { "START", PAD_BUTTON_START },
        { "SELECT", PAD_BUTTON_SELECT }, { "UP", PAD_KEY_UP }, { "DOWN", PAD_KEY_DOWN },
        { "LEFT", PAD_KEY_LEFT }, { "RIGHT", PAD_KEY_RIGHT },
    };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strlen(names[i].name) == n && !strncmp(names[i].name, k, n)) return names[i].bit;
    }
    return 0;
}

u16 pc_test_idle_keys(u32 frame) {
    if (s_idle_n < 0) {
        s_idle_n = 0;
        const char *e = getenv("PDP_TEST_IDLE_KEYS");
        const char *f = getenv("PDP_TEST_IDLE_FROM");
        s_idle_from = f ? (u32)strtoul(f, NULL, 10) : 0;
        if (s_goto_n < 0) goto_read();
        if (e && s_idle_from < s_goto_stop) s_goto_stop = s_idle_from;   /* the walk ends there */
        while (e && *e && s_idle_n < 64) {
            size_t n = strcspn(e, ",");
            s_idle_keys[s_idle_n++] = key_bit(e, n);
            e = e[n] ? e + n + 1 : NULL;
        }
    }
    if (s_idle_i >= s_idle_n || frame < s_idle_from) return 0;
    if (s_idle_start == 0) {
        static u32 idle;
        idle = pc_test_field_idle() ? idle + 1 : 0;
        if (idle < 90) {   /* scenes and battles until then: talk on */
            return (s_goto_press_a && !pc_test_field_idle() && frame % 30 == 0) ? PAD_BUTTON_A : 0;
        }
        s_idle_start = frame;
        printf("[idle] f=%u field idle: keys start\n", (unsigned)frame);
    }
    u32 k = frame - s_idle_start;
    int i = (int)(k / 45);
    if (i >= s_idle_n) {
        s_idle_i = s_idle_n;
        return 0;
    }
    return k % 45 < 4 ? s_idle_keys[i] : 0;
}

/* ------------------------------------------------------------------------
 * Story-run hooks (same names and meaning as the Platinum port's PPL_TEST_*):
 *   PDP_TEST_GIVE_MON=SPECIES:LEVEL[,...]  Pokemon added to the party (the
 *                            player as original trainer, so they obey)
 *   PDP_TEST_PARTY_LEVEL=N[+], PDP_TEST_GIVE_ITEMS, PDP_TEST_BADGES=N,
 *   PDP_TEST_MOVES=SLOT:MOVE,... (also battle style "Set" and fast text)
 *                            parsed by nitro_pc.c, done here
 *   PDP_TEST_SPECIES=N       the first party Pokemon becomes species N
 *   PDP_TEST_FLAGS=F[,!F]    set (or clear) event flags; PDP_TEST_VARS=V:N,...
 *   PDP_TEST_TRAINER=ID[:F]  (nitro_pc.c) trainer battle started from the field
 *   PDP_TEST_WILD=SPECIES:LEVEL:FRAME  wild battle at that frame
 *   PDP_TEST_TALK=F          from frame F, once the field has been idle 30
 *                            frames: UP (face north), then A, once
 *   PDP_TEST_MASH=P[:FROM]   A for 2 frames every P frames while the field
 *                            is busy (scripts, battles), from frame FROM
 *   PDP_TEST_HEAL=1          party healed once the field is idle
 *   PDP_TEST_SAVE_AT=N       (nitro_pc.c) in-game save, like the menu
 * Log lines "progress: frame F badges B money M" and "progress: frame F map M"
 * follow the story (tools/pc_port/story_run.py).
 */
#include "bag.h"
#include "encounter.h"
#include "options.h"
#include "party.h"
#include "player_data.h"
#include "pokemon.h"
#include "save_vars_flags.h"
#include "script_pokemon_util.h"
#include "constants/items.h"
#include "constants/pokemon.h"

extern void pc_log(const char *fmt, ...);
extern void HealParty(struct Party *party);
extern u32 MapHeader_GetMapSec(u32 mapId);
extern u16 Field_SaveGame(FieldSystem *fieldSystem);   /* overlay 05, start-menu save */

BOOL Field_SaveGameNormal(FieldSystem *fs) {
    return Field_SaveGame(fs);
}

void pc_test_set_party_level(int level, BOOL almostNext) {
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL || level < 1 || level > 100) {
        return;
    }
    struct Party *party = SaveArray_Party_Get(fs->saveData);
    for (int i = 0; i < Party_GetCount(party); i++) {
        struct Pokemon *mon = Party_GetMonByIndex(party, i);
        if (GetMonData(mon, MON_DATA_IS_EGG, NULL)) {
            continue;
        }
        int species = (int)GetMonData(mon, MON_DATA_SPECIES, NULL);
        u32 exp = almostNext && level < 100 ? GetMonExpBySpeciesAndLevel(species, level + 1) - 1
                                            : GetMonExpBySpeciesAndLevel(species, level);
        SetMonData(mon, MON_DATA_EXPERIENCE, &exp);
        CalcMonLevelAndStats(mon);
        pc_log("test: party slot %d (species %d) set to level %d", i, species, level);
    }
    HealParty(party);
}

void pc_test_give_item(u16 item, u16 qty) {
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL) {
        return;
    }
    BOOL ok = Bag_AddItem(Save_Bag_Get(fs->saveData), item, qty, HEAP_ID_FIELD);
    pc_log("test: give item %u x%u: %s", (unsigned)item, (unsigned)qty, ok ? "added" : "bag full");
}

void pc_test_set_badges(int n) {
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL) {
        return;
    }
    PlayerProfile *p = Save_PlayerData_GetProfile(fs->saveData);
    for (int i = 0; i < n && i < 8; i++) {
        PlayerProfile_SetBadgeFlag(p, (u32)i);
    }
    pc_log("test: %d badges", n);
}

void pc_test_set_move(int slot, u16 move) {
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL || slot < 0 || slot > 3) {
        return;
    }
    struct Party *party = SaveArray_Party_Get(fs->saveData);
    if (Party_GetCount(party) == 0) {
        return;
    }
    struct Pokemon *mon = Party_GetMonByIndex(party, 0);
    MonSetMoveInSlot(mon, move, (u8)slot);
    struct Options *o = Save_PlayerData_GetOptionsAddr(fs->saveData);
    Options_SetBattleStyle(o, 1);   /* Set */
    Options_SetTextSpeed(o, 2);     /* fast */
    pc_log("test: party slot 0 move %d = %u (battle style Set, fast text); moves %u %u %u %u", slot, (unsigned)move,
           (unsigned)GetMonData(mon, MON_DATA_MOVE1, NULL), (unsigned)GetMonData(mon, MON_DATA_MOVE1 + 1, NULL),
           (unsigned)GetMonData(mon, MON_DATA_MOVE1 + 2, NULL), (unsigned)GetMonData(mon, MON_DATA_MOVE1 + 3, NULL));
}

static void give_mons(const char *spec) {
    FieldSystem *fs = pc_test_field_system();
    u32 mapSec = MapHeader_GetMapSec(fs->location->mapId);
    while (spec != NULL && *spec != '\0') {
        char *next;
        int species = (int)strtol(spec, &next, 10);
        int level = 5;
        if (*next == ':') {
            level = (int)strtol(next + 1, &next, 10);
        }
        BOOL ok = GiveMon(HEAP_ID_FIELD, fs->saveData, (u16)species, (u8)level, 0, mapSec, 12);
        pc_log("test: give species %d level %d: %s", species, level, ok ? "added" : "party full");
        spec = *next == ',' ? next + 1 : NULL;
    }
    const char *m = getenv("PDP_TEST_MOVES");   /* again, now that the party has its Pokemon */
    while (m != NULL && *m != '\0') {
        char *n;
        int slot = (int)strtol(m, &n, 10);
        if (*n != ':') {
            break;
        }
        u16 move = (u16)strtoul(n + 1, &n, 10);
        pc_test_set_move(slot, move);
        m = *n == ',' ? n + 1 : NULL;
    }
}

static void set_species(int species) {
    FieldSystem *fs = pc_test_field_system();
    struct Party *party = SaveArray_Party_Get(fs->saveData);
    if (Party_GetCount(party) == 0) {
        return;
    }
    struct Pokemon *mon = Party_GetMonByIndex(party, 0);
    u32 sp = (u32)species;
    int level = (int)GetMonData(mon, MON_DATA_LEVEL, NULL);
    SetMonData(mon, MON_DATA_SPECIES, &sp);
    u32 exp = GetMonExpBySpeciesAndLevel(species, level);   /* same level as before */
    SetMonData(mon, MON_DATA_EXPERIENCE, &exp);
    CalcMonLevelAndStats(mon);
    u32 hp = GetMonData(mon, MON_DATA_MAX_HP, NULL);
    SetMonData(mon, MON_DATA_HP, &hp);
    pc_log("test: party slot 0 is now species %d", species);
}

static void set_flags_vars(const char *flags, const char *vars) {
    FieldSystem *fs = pc_test_field_system();
    SaveVarsFlags *vf = Save_VarsFlags_Get(fs->saveData);
    while (flags != NULL && *flags != '\0') {
        char *n;
        BOOL clear = *flags == '!';
        u16 f = (u16)strtoul(flags + (clear ? 1 : 0), &n, 0);
        if (clear) {
            Save_VarsFlags_ClearFlagInArray(vf, f);
        } else {
            Save_VarsFlags_SetFlagInArray(vf, f);
        }
        pc_log("test: flag %u %s", (unsigned)f, clear ? "cleared" : "set");
        flags = *n == ',' ? n + 1 : NULL;
    }
    while (vars != NULL && *vars != '\0') {
        char *n;
        u16 v = (u16)strtoul(vars, &n, 0);
        u16 val = *n == ':' ? (u16)strtoul(n + 1, &n, 0) : 0;
        u16 *addr = Save_VarsFlags_GetVarAddr(vf, v);
        if (addr != NULL) {
            *addr = val;
        }
        pc_log("test: var %u = %u", (unsigned)v, (unsigned)val);
        vars = *n == ',' ? n + 1 : NULL;
    }
}

/* battles started from the field, in a field task like the script commands */
static u32 sPcBattleResult, sPcTrainerId;
static u16 sPcWildSpecies;
static u8 sPcWildLevel;

static BOOL PcTestTask_Trainer(TaskManager *tm) {
    u32 *state = TaskManager_GetStatePtr(tm);
    if (*state == 0) {
        *state = 1;
        SetupAndStartTrainerBattle(tm, sPcTrainerId, 0, 0, HEAP_ID_FIELD, &sPcBattleResult);
        return FALSE;
    }
    pc_log("test: trainer %u battle over (result %u)", (unsigned)sPcTrainerId, (unsigned)sPcBattleResult);
    return TRUE;
}

static BOOL PcTestTask_Wild(TaskManager *tm) {
    u32 *state = TaskManager_GetStatePtr(tm);
    if (*state == 0) {
        *state = 1;
        SetupAndStartWildBattle(tm, sPcWildSpecies, sPcWildLevel, &sPcBattleResult, TRUE);
        return FALSE;
    }
    pc_log("test: wild battle over (result %u)", (unsigned)sPcBattleResult);
    return TRUE;
}

void pc_test_trainer_battle(u32 trainerId) {
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL || fs->taskManager != NULL) {
        return;
    }
    sPcTrainerId = trainerId;
    pc_log("test: trainer battle %u", (unsigned)trainerId);
    FieldSystem_CreateTask(fs, PcTestTask_Trainer, NULL);
}

/* once a frame (through pc_test_auto_buttons): one-shot changes once the
 * field is idle, progress journal, talk and mash keys */
static u16 story_frame(u32 frame) {
    static int init;
    static const char *giveMons, *flags, *vars;
    static int species, heal;
    static u32 wildFrame, talkFrom, mashEvery, mashFrom;
    if (!init) {
        init = 1;
        giveMons = getenv("PDP_TEST_GIVE_MON");
        flags = getenv("PDP_TEST_FLAGS");
        vars = getenv("PDP_TEST_VARS");
        const char *e = getenv("PDP_TEST_SPECIES");
        species = e != NULL ? atoi(e) : 0;
        e = getenv("PDP_TEST_HEAL");
        heal = e != NULL && atoi(e) != 0;
        e = getenv("PDP_TEST_WILD");
        if (e != NULL) {
            char *n;
            sPcWildSpecies = (u16)strtoul(e, &n, 10);
            sPcWildLevel = *n == ':' ? (u8)strtoul(n + 1, &n, 10) : 5;
            wildFrame = *n == ':' ? (u32)strtoul(n + 1, &n, 10) : 1;
        }
        e = getenv("PDP_TEST_TALK");
        talkFrom = e != NULL ? (u32)strtoul(e, NULL, 10) : 0;
        e = getenv("PDP_TEST_MASH");
        if (e != NULL) {
            char *n;
            mashEvery = (u32)strtoul(e, &n, 10);
            mashFrom = *n == ':' ? (u32)strtoul(n + 1, NULL, 10) : 0;
        }
    }
    FieldSystem *fs = pc_test_field_system();
    if (fs == NULL || fs->saveData == NULL) {
        return 0;
    }
    static int lastBadges = -1, lastMap = -1;
    static u32 lastMoney;
    if (frame % 30 == 0) {
        PlayerProfile *p = Save_PlayerData_GetProfile(fs->saveData);
        int badges = (int)PlayerProfile_CountBadges(p);
        u32 money = PlayerProfile_GetMoney(p);
        if (badges != lastBadges || money != lastMoney) {
            pc_log("progress: frame %u badges %d money %u", (unsigned)frame, badges, (unsigned)money);
            lastBadges = badges;
            lastMoney = money;
        }
        if (fs->location != NULL && fs->playerAvatar != NULL && (int)fs->location->mapId != lastMap) {
            lastMap = (int)fs->location->mapId;
            pc_log("progress: frame %u map %d", (unsigned)frame, lastMap);
        }
    }
    BOOL idle = pc_test_field_idle();
    if (idle && giveMons != NULL) {
        give_mons(giveMons);
        giveMons = NULL;
    }
    if (idle && species > 0 && giveMons == NULL) {
        set_species(species);
        species = 0;
    }
    if (idle && (flags != NULL || vars != NULL)) {
        set_flags_vars(flags, vars);
        flags = vars = NULL;
    }
    if (idle && heal) {
        HealParty(SaveArray_Party_Get(fs->saveData));
        pc_log("test: party healed");
        heal = 0;
    }
    if (idle && wildFrame != 0 && frame >= wildFrame) {
        wildFrame = 0;
        pc_log("test: wild battle species %u level %u", (unsigned)sPcWildSpecies, (unsigned)sPcWildLevel);
        FieldSystem_CreateTask(fs, PcTestTask_Wild, NULL);
        return 0;
    }
    u16 keys = 0;
    if (talkFrom != 0 && frame >= talkFrom) {
        static u32 idleFor, talkStart;
        if (talkStart == 0) {
            idleFor = idle ? idleFor + 1 : 0;
            if (idleFor >= 30) {
                talkStart = frame;
                pc_log("test: talk at frame %u", (unsigned)frame);
            }
        }
        if (talkStart != 0) {
            u32 k = frame - talkStart;
            if (k < 4) {
                keys |= PAD_KEY_UP;
            } else if (k >= 20 && k < 24) {
                keys |= PAD_BUTTON_A;
            } else if (k >= 24) {
                talkFrom = 0;
            }
        }
    }
    if (mashEvery != 0 && frame >= mashFrom && !idle && keys == 0 && frame % mashEvery < 2) {
        keys |= PAD_BUTTON_A;
    }
    return keys;
}
