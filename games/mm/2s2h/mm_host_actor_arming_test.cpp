/**
 * @file mm_host_actor_arming_test.cpp
 * Majora's Mask's actor arming hooks, and "delivered means spent" (#1600 step 5).
 *
 *   mm-host-actor-arming (CTest MmHostActorArming, redship tier, ROM-free,
 *   generates nothing). The C half (src/common/tests/test_mm_host_contract.c)
 *   first reads every respawn gate from source; this half then drives the REAL
 *   hooks, registered the way a rando load registers them
 *   (Rando::ActorBehavior::OnFileLoad), on actor structs on the side and a
 *   zeroed stand-in play state placed in the actor's scene and room.
 *
 *   THE RULE. A check that held a foreign (OoT) item and delivered its crossing
 *   is spent for the file: Rando::ActorBehavior::IsSpentForeignHost answers it,
 *   and every respawn gate asks it next to `cycleObtained`. Before #1600 step 5
 *   the three-day reset (cycleObtained cleared, obtained kept) let a pot, crate,
 *   barrel, snowball, grass, tree, hive, butterfly or freestanding item carry the
 *   check again: it showed an item, and touching it gave nothing (CheckQueue's
 *   silent consume, #1605). Now the actor stays vanilla, except a flagged
 *   heart piece, heart container or stray fairy, which spawns nothing (see (i)).
 *
 *   (h) THE HELPER, its truth table: false for RC_UNKNOWN and RC_MAX, for a
 *       native check in every state (unshuffled, fresh, obtained this cycle,
 *       obtained on an earlier cycle), and for a foreign host not yet delivered;
 *       true only for a foreign host that delivered, this cycle or an earlier one.
 *   (g) THE IDENTIFICATION GATES, each driven in six states:
 *         U   unshuffled                               -> no check (as before)
 *         N1  native, fresh                            -> identified (as before)
 *         N2  native, obtained this cycle              -> no check (as before)
 *         N3  native, obtained on an earlier cycle     -> identified (as before:
 *             2Ship re-offers a native check every cycle)
 *         F1  foreign, not delivered                   -> identified
 *         F2  foreign, delivered on an earlier cycle   -> NO CHECK (red before:
 *             the gate read only cycleObtained)
 *       N3 and F2 are reached through the real three-day reset
 *       (Rando::MiscBehavior::BeforeEndOfCycleSave / AfterEndOfCycleSave, the
 *       pair Sram_SaveEndOfCycle runs), F2 after the real give
 *       (Rando::Foreign::GiveForeignCheck) recorded its crossing.
 *       Gates: ObjTsubo (IdentifyPot), ObjKibako and ObjKibako2 (IdentifyCrate),
 *       ObjTaru, ObjSnowball and ObjSnowball2 (IdentifySnowball), EnKusa (grass),
 *       the Keaton bush (VB_KEATON_GRASS_ATTACH_CHILD), ObjMure2's grass
 *       (VB_OBJ_MURE2_SET_CHILD_ROOM), ObjComb (hive init), ObjMure's
 *       butterflies (its update, culled then active), and EnGamelupy (the Deku
 *       Playground's rupees).
 *   (s) THE SPAWN GATES, where passing the gate spawns a custom item, which needs
 *       the actor heap and gameplay_keep a ROM-free row has not got: driven only
 *       in the states that must NOT spawn (U, N2, F2), and only when the C half
 *       found every gate in source (else a reverted gate would spawn into a
 *       stand-in play state; the C half has already failed the row):
 *       ObjMure3's ring (VB_OBJ_MURE3_DROP_COLLECTIBLE), ObjTree (a tree and
 *       the Termina Field man in the tree's second rupee), the Keaton ring's
 *       wonder item drop, the Guay's rupee (VB_GUAY_DROP_RUPEE) and the Termina
 *       Field pillar wonder item (EnScopecoin, WonderItemInit). The hive's
 *       VB_BEEHIVE_ALREADY_BROKEN gate is read from source only: its hook never
 *       writes `*should`, so nothing a stand-in can observe tells its answers apart.
 *   (i) ENITEM00'S SHOULDACTORINIT, for a flagged freestanding rupee and a
 *       Piece of Heart: in U and N2 the vanilla item spawns (its flag, set in N2,
 *       removes it); in F2 the rupee is vanilla's again (red before: the custom
 *       item took its place and gave nothing), and the Piece of Heart does not
 *       spawn at all: the reset cleared its flag, so it would be given in every
 *       cycle.
 *   (o) ONCE PER FILE (#1600 step 7): the world actors vanilla gives once per
 *       file, whose flags the three-day reset clears, driven through their real
 *       OnActorInit hook on a side block whose update and draw are set first, so
 *       a kill (both NULL) shows: fresh (N1) each keeps its custom draw; spent
 *       (F2) it spawns nothing, as EnItem00 already does for a heart piece (red
 *       before: the hook dressed it again, and touching it gave nothing).
 *       ItemBHeart (a boss's heart container), EnSi (a Gold Skulltula's token),
 *       EnElforg's boxed (COLLECTIBLE) and free-floating stray fairies. And the
 *       fairies that stay: one an enemy or a bubble holds, spent, is a plain
 *       vanilla fairy (no check, not the custom draw, not killed: whether a kill
 *       is safe there is not established), and when its holder is beaten
 *       VB_SET_DRAW_FOR_SAVED_STRAY_FAIRY lets vanilla set its draw (red before:
 *       the custom draw, and no draw at all once freed); the Clock Town fairy,
 *       spent, is killed at init (VB_KILL_CLOCK_TOWN_STRAY_FAIRY answers true;
 *       red before: false, as its flag is cycle-reset) and no longer arms (a).
 *   (c) AS IF TAKEN THIS CYCLE (#1600 step 7): a spent frog stays away
 *       (VB_DESPAWN_FROG), as one taken this cycle does (red before: it came
 *       back each cycle and said "Take this", giving nothing); a spent owl
 *       statue shows active (VB_OWL_STATUE_BE_ACTIVE; red before: inactive
 *       until hit, then hit for nothing). Fresh (N1) each answers as before.
 *   (a) THE ARMING HOOKS that arm a check without an identification gate of
 *       this list, each driven once: EnCow (identify, then
 *       VB_GIVE_ITEM_FROM_COW), ObjWarpstone (VB_OWL_STATUE_ACTIVATE),
 *       EnElforg (VB_GIVE_ITEM_FROM_ELFORG, the Clock Town fairy), EnKnight,
 *       EnMnk and EnMa4 (their song gives). Fresh (N1 and F1) each arms its
 *       check. kArmsSpentHost is the literal list of these that still arm a
 *       spent host (F2), each with its cause: CheckQueue then consumes it with
 *       nothing queued and nothing recorded, which this row also asserts.
 *
 *   (k) KNOWN GAPS: kSpentHostGaps is the literal list of check types whose
 *       respawn sites still read only `cycleObtained`, each with its sites; the
 *       row asserts that no check of a listed type can host a foreign item yet
 *       (Rando::Foreign::IsForeignHostClass), so opening one fails here until it
 *       is gated and taken off the list.
 *
 *   (n) THE ACTOR TABLE FULL (255 actors, where MM_Actor_Spawn returns NULL):
 *       the real CustomItem::Spawn answers nullptr and writes nothing; the
 *       ObjMure3 ring (i 0) and centre (i 6), fresh (N1), leave vanilla its
 *       own rupee (vanilla NULL-checks its drop), and the Guay answers false,
 *       skipping that one drop (vanilla's Guay spawn writes through NULL)
 *       (red before: Spawn wrote the action and draw through NULL, and the
 *       callers wrote through its answer). Older than #1600: a native host
 *       spawns the same actor.
 *
 *   NOT DRIVEN, and why: EnMinifrog (MiniFrog_TalkAndVanish arms inside the
 *   frog's talk action, which kills the actor and plays a sound); EnTakaraya
 *   (its gate, on the swap to the rando's action, finds the chest through the
 *   player and the actor list; a spent host keeps the vanilla game; the gate is
 *   read from source);
 *   ObjGrass's grass units (the gate walks the static grass manager the overlay
 *   fills); the pickups' own arming (the CustomItem a pot, crate, barrel,
 *   snowball, grass, tree, hive or freestanding item spawns arms on touch; a
 *   spawn needs the actor heap); and the dialogue and cutscene hooks of the
 *   step 3 table (EnGo, EnAl, DmStk, EnFsn, EnTab, EnIn, EnBal, ... read actor
 *   state a side struct does not have).
 *
 *   Every piece of state touched (the whole MM SaveContext, the cycle scratch
 *   copy, the combo record and its overflow segment, the crossing store, the
 *   outbox, the event queue, CheckQueue's latch, the play state, the rando
 *   registrars, every object extension) is restored before the row returns.
 */

#include "global.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_HostActorArming_Run(uint8_t, uint16_t, int) {
    return 1;
}
#else

#include "2s2h/CustomItem/CustomItem.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ObjectExtension/ActorListIndex.h"
#include "2s2h/ObjectExtension/ObjectExtension.h"
#include "2s2h/Rando/ActorBehavior/ActorBehavior.h"
#include "2s2h/Rando/Foreign.h"
#include "2s2h/Rando/MiscBehavior/MiscBehavior.h"
#include "2s2h/Rando/Rando.h"
#include "2s2h/Rando/StaticData/StaticData.h"
#include "mm_game_hooks.h"
#include "context.h"
#include "crossing_store.h"
#include "foreign_items.h"
#include "shared_items.h"

extern "C" {
#include "variables.h"
#include "overlays/actors/ovl_En_Cow/z_en_cow.h"
#include "overlays/actors/ovl_En_Kusa2/z_en_kusa2.h"
#include "overlays/actors/ovl_Obj_Mure/z_obj_mure.h"
#include "overlays/actors/ovl_Obj_Mure2/z_obj_mure2.h"
#include "overlays/actors/ovl_Obj_Mure3/z_obj_mure3.h"
#include "overlays/actors/ovl_En_Ruppecrow/z_en_ruppecrow.h"
#include "overlays/actors/ovl_Item_B_Heart/z_item_b_heart.h"
#include "overlays/actors/ovl_En_Si/z_en_si.h"
#include "overlays/actors/ovl_En_Elforg/z_en_elforg.h"
#include "overlays/actors/ovl_En_Minifrog/z_en_minifrog.h"
void MM_ObjMure_CulledState(ObjMure*, PlayState*);
void MM_ObjMure_ActiveState(ObjMure*, PlayState*);
}

// The custom draws the once-per-file hooks set (Rando/ActorBehavior).
void ItemBHeart_DrawCustom(Actor* thisx, PlayState* play);
void EnSi_DrawCustom(Actor* thisx, PlayState* play);
void EnElforg_DrawCustom(Actor* thisx, PlayState* play);

// Rando/MiscBehavior/OnCycleSave.cpp: the three-day reset's scratch copy, which
// BeforeEndOfCycleSave overwrites; restored on the way out.
extern SaveContext saveContextCopy;

namespace {

const char* const kArmRow = "mm-host-actor-arming";

// Arming hooks that still arm a spent foreign host on a later cycle. None of
// them is a respawn gate of #1600 step 5's list, so each is left as it is: the
// arm reaches CheckQueue, which consumes it with nothing queued, shown or
// recorded (#1605), and this row asserts that consume.
const char* const kArmsSpentHost[] = {
    "EnKnight", // Igos du Ikana's song arms on every defeat
    "EnMnk",    // the Deku King's monkey arms on every lesson
    "EnMa4",    // Romani's song arms on every lesson
};

// Check types whose respawn sites still read only cycleObtained, so a spent
// foreign host there would be offered again on a later cycle. None can host a
// foreign item yet; (k) fails when one is opened before it is gated.
struct SpentHostGap {
    RandoCheckType type;
    const char* name;
    const char* sites;
};
const SpentHostGap kSpentHostGaps[] = {
    { RCTYPE_ENEMY_DROP, "RCTYPE_ENEMY_DROP",
      "EnemyDrops.cpp: ProcessDropProfile, the Boe drop enable (EnMkk init) and the Chuchu draw read only "
      "cycleObtained; the Captain Keeta, Igos du Ikana and Gomess drops read nothing" },
};

// Every side actor is a block this large, zeroed; each cast type fits.
constexpr size_t kActorBlock = 0x1000;
static_assert(sizeof(EnCow) <= kActorBlock && sizeof(EnKusa2) <= kActorBlock && sizeof(ObjMure) <= kActorBlock &&
                  sizeof(ObjMure2) <= kActorBlock && sizeof(ObjMure3) <= kActorBlock &&
                  sizeof(EnItem00) <= kActorBlock && sizeof(EnRuppecrow) <= kActorBlock &&
                  sizeof(ItemBHeart) <= kActorBlock && sizeof(EnSi) <= kActorBlock && sizeof(EnElforg) <= kActorBlock &&
                  sizeof(EnMinifrog) <= kActorBlock,
              "a side actor block is too small");

#define MHAA_ASSERT(cond, ...)                                     \
    do {                                                           \
        if (!(cond)) {                                             \
            printf("[TEST] FAIL (%s): ", kArmRow);                 \
            printf(__VA_ARGS__);                                   \
            printf("  [%s] (%s:%d)\n", #cond, __FILE__, __LINE__); \
            return 1;                                              \
        }                                                          \
    } while (0)

/** Zeroed actor blocks, freed with every object extension on them. */
struct Blocks {
    std::vector<void*> all;
    Actor* Make(s16 id, s16 params) {
        void* block = calloc(1, kActorBlock);
        if (block == nullptr) {
            return nullptr;
        }
        all.push_back(block);
        Actor* actor = static_cast<Actor*>(block);
        actor->id = id;
        actor->params = params;
        return actor;
    }
    ~Blocks() {
        for (void* block : all) {
            ObjectExtension::GetInstance().Free(block);
            free(block);
        }
    }
};

/** Everything the row touches, put back on every exit. */
struct ArmRestore {
    std::unique_ptr<SaveContext> save;
    std::unique_ptr<SaveContext> cycleCopy;
    std::unique_ptr<ComboContext> combo;
    std::vector<SharedItem> overflow;
    std::vector<GIEvent> queue;
    PlayState* play;
    ArmRestore()
        : save(std::make_unique<SaveContext>()), cycleCopy(std::make_unique<SaveContext>()),
          combo(std::make_unique<ComboContext>()),
          overflow(gComboSharedItemOverflow, gComboSharedItemOverflow + RSBS_SHARED_ITEM_OVERFLOW_CAP),
          queue(MM_GameEvents_Queue()), play(MM_gPlayState) {
        memcpy(save.get(), &gSaveContext, sizeof(SaveContext));
        memcpy(cycleCopy.get(), &saveContextCopy, sizeof(SaveContext));
        memcpy(combo.get(), &gComboCtx, sizeof(ComboContext));
    }
    ~ArmRestore() {
        Rando::MiscBehavior::CheckQueueReset();
        MM_gPlayState = play;
        memcpy(&gSaveContext, save.get(), sizeof(SaveContext));
        Rando::ActorBehavior::OnFileLoad(); // re-arm the registrars under the restored save's own type and options
        memcpy(&saveContextCopy, cycleCopy.get(), sizeof(SaveContext));
        Combo_ClearForeignPlacements();
        Combo_Crossings_Clear();
        Combo_ClearSharedItemOutbox();
        memcpy(&gComboCtx, combo.get(), sizeof(ComboContext));
        memcpy(gComboSharedItemOverflow, overflow.data(), sizeof(SharedItem) * overflow.size());
        MM_GameEvents_Queue() = queue;
    }
};

/** A live rando save with butterflies, cows, tree drops, wonder items and
 *  frogs shuffled, the actor registrars armed as a rando load arms them, a live
 *  pairing, and no record. */
void ArmSave() {
    memset(&gSaveContext, 0, sizeof(SaveContext));
    memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.inventory.items));
    gSaveContext.fileNum = 0xFF;
    gSaveContext.flashSaveAvailable = true;
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_BUTTERFLIES] = RO_GENERIC_ON;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_COWS] = RO_GENERIC_ON;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_TREE_DROPS] = RO_GENERIC_ON;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_WONDER_ITEMS] = RO_GENERIC_ON;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_FROGS] = RO_GENERIC_ON;
    Rando::ActorBehavior::OnFileLoad();
    Rando::MiscBehavior::CheckQueueReset();
    MM_GameEvents_Queue().clear();
    ComboContext_Init();
    Combo_ClearForeignPlacements();
    Combo_Crossings_Clear();
    Combo_ClearSharedItemOutbox();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSettingsHash = 0x16000005u; // a live pairing (#610)
}

enum HostState { HostU, HostN1, HostN2, HostN3, HostF1, HostF2, kStateCount };
const char* const kStateNames[kStateCount] = { "U (unshuffled)",
                                               "N1 (native, fresh)",
                                               "N2 (native, obtained this cycle)",
                                               "N3 (native, obtained on an earlier cycle)",
                                               "F1 (foreign, not delivered)",
                                               "F2 (foreign, delivered on an earlier cycle)" };
// What every gate answers: identified (a check attached, the custom item
// offered) or not. U, N1, N2 and N3 are what the gates answered before #1600.
const bool kIdentified[kStateCount] = { false, true, false, true, true, false };

SharedItem sItem;

/** The real three-day reset of the rando's check bits. */
void ThreeDayReset() {
    Rando::MiscBehavior::BeforeEndOfCycleSave();
    Rando::MiscBehavior::AfterEndOfCycleSave();
}

void ClearRecords() {
    memset(gComboCtx.sharedItemsTagged, 0, sizeof(gComboCtx.sharedItemsTagged));
    Combo_ClearForeignPlacements();
    Combo_Crossings_Clear();
    Combo_ClearSharedItemOutbox();
    Rando::MiscBehavior::CheckQueueReset();
    MM_GameEvents_Queue().clear();
}

/** Puts check `id` (and nothing else of the record) in `state`; false when a
 *  state could not be built. */
bool SetState(RandoCheckId id, HostState state) {
    ClearRecords();
    memset(&RANDO_SAVE_CHECKS[id], 0, sizeof(RandoSaveCheck));
    RandoSaveCheck& check = RANDO_SAVE_CHECKS[id];
    if (state == HostU) {
        return true;
    }
    check.shuffled = true;
    switch (state) {
        case HostN1:
            return true;
        case HostN2:
            check.cycleObtained = true;
            check.obtained = true;
            return true;
        case HostN3:
            check.cycleObtained = true;
            check.obtained = true;
            ThreeDayReset();
            return check.obtained && !check.cycleObtained && !Rando::Foreign::IsForeignCheck(id);
        case HostF1:
        case HostF2:
            check.randoItemId = RI_JUNK; // the cover a crossing host holds
            if (Combo_SetForeignPlacement((uint16_t)id, sItem) < 0 || !Rando::Foreign::IsForeignCheck(id)) {
                return false;
            }
            if (state == HostF1) {
                return true;
            }
            if (!Rando::Foreign::GiveForeignCheck(id) || Combo_CountSharedItems(GAME_OOT, true) != 1) {
                return false;
            }
            ThreeDayReset();
            return check.obtained && !check.cycleObtained && !check.eligible;
        default:
            return false;
    }
}

void Place(PlayState* play, Actor* actor, s16 sceneId, s8 room, s16 listIndex) {
    play->sceneId = sceneId;
    play->roomCtx.curRoom.num = room;
    actor->room = room;
    SetActorListIndex(actor, listIndex);
}

void RunInit(Actor* actor) {
    S2H::GameHooks::ExecuteForID<GameInteractor::OnActorInit>(actor->id, actor);
}

bool RunShouldInit(Actor* actor) {
    bool should = true;
    S2H::GameHooks::ExecuteForID<GameInteractor::ShouldActorInit>(actor->id, actor, &should);
    return should;
}

/** One gate: the check it identifies, and a drive answering "identified". */
struct GateCase {
    const char* name;
    RandoCheckId check;
    std::function<bool()> drive;
};

// ---- (h) -------------------------------------------------------------------

int HelperLegs(RandoCheckId native) {
    MHAA_ASSERT(!Rando::ActorBehavior::IsSpentForeignHost(RC_UNKNOWN), "(h) RC_UNKNOWN answered spent\n");
    MHAA_ASSERT(!Rando::ActorBehavior::IsSpentForeignHost(RC_MAX), "(h) RC_MAX answered spent\n");
    for (int s = 0; s < kStateCount; s++) {
        MHAA_ASSERT(SetState(native, (HostState)s), "(h) could not build state %s\n", kStateNames[s]);
        const bool spent = Rando::ActorBehavior::IsSpentForeignHost(native);
        MHAA_ASSERT(spent == (s == HostF2), "(h) %s answered spent=%d\n", kStateNames[s], spent ? 1 : 0);
    }
    // Delivered this cycle (before any reset): spent as well.
    MHAA_ASSERT(SetState(native, HostF1) && Rando::Foreign::GiveForeignCheck(native) &&
                    Rando::ActorBehavior::IsSpentForeignHost(native),
                "(h) a foreign host delivered this cycle did not answer spent\n");
    // The placement gone (a vanilla world on the same save bits): native again.
    Combo_ClearForeignPlacements();
    Combo_Crossings_Clear();
    MHAA_ASSERT(!Rando::ActorBehavior::IsSpentForeignHost(native),
                "(h) an obtained check with no foreign placement answered spent\n");
    memset(&RANDO_SAVE_CHECKS[native], 0, sizeof(RandoSaveCheck));
    ClearRecords();
    printf("[TEST] %s: (h) the helper is false for every native state and an undelivered host, true once delivered\n",
           kArmRow);
    return 0;
}

// ---- (g) and (s) -----------------------------------------------------------

int RunGate(const GateCase& gate, bool spawnGate) {
    MHAA_ASSERT(gate.check > RC_UNKNOWN && gate.check < RC_MAX, "%s: its check is not in the table\n", gate.name);
    for (int s = 0; s < kStateCount; s++) {
        if (spawnGate && kIdentified[s]) {
            continue; // passing a spawn gate spawns a custom item
        }
        MHAA_ASSERT(SetState(gate.check, (HostState)s), "%s: could not build state %s\n", gate.name, kStateNames[s]);
        const bool identified = gate.drive();
        MHAA_ASSERT(identified == kIdentified[s], "%s: in state %s the gate answered identified=%d, expected %d%s\n",
                    gate.name, kStateNames[s], identified ? 1 : 0, kIdentified[s] ? 1 : 0,
                    s == HostF2 ? " (delivered means spent: the gate must ask IsSpentForeignHost)" : "");
        memset(&RANDO_SAVE_CHECKS[gate.check], 0, sizeof(RandoSaveCheck));
    }
    ClearRecords();
    printf("[TEST] %s: %s gate %s holds in %s\n", kArmRow, spawnGate ? "(s)" : "(g)", gate.name,
           spawnGate ? "U, N2 and F2" : "all six states");
    return 0;
}

/** A row's id by name, RC_UNKNOWN when absent. */
RandoCheckId Id(const char* name) {
    return Rando::StaticData::GetCheckIdFromName(name);
}

/** The first check of `type` with a collectible flag that the flag lookup in its
 *  own scene maps back to it. */
RandoCheckId FirstCollectibleRow(RandoCheckType type) {
    for (const auto& [id, row] : Rando::StaticData::Checks) {
        if (row.randoCheckType == type && row.flagType == FLAG_CYCL_SCENE_COLLECTIBLE && row.flag >= 0 &&
            row.flag <= 0x7F &&
            Rando::StaticData::GetCheckFromFlag(FLAG_CYCL_SCENE_COLLECTIBLE, row.flag, (s16)row.sceneId).randoCheckId ==
                id) {
            return id;
        }
    }
    return RC_UNKNOWN;
}

int GateLegs(Blocks& blocks, PlayState* play, bool spawnGatesSafe) {
    std::vector<GateCase> gates;

    const RandoCheckId pot = FirstCollectibleRow(RCTYPE_POT);
    gates.push_back({ "ObjTsubo (IdentifyPot, a flagged pot)", pot, [&blocks, play, pot]() {
                         const auto& row = Rando::StaticData::Checks.at(pot);
                         Actor* a = blocks.Make(ACTOR_OBJ_TSUBO, (s16)((row.flag & 0x7F) << 9));
                         Place(play, a, (s16)row.sceneId, 0, 0);
                         RunShouldInit(a);
                         return Rando::ActorBehavior::GetObjectRandoCheckId(a) == pot;
                     } });
    const RandoCheckId crate = Id("RC_SWAMP_SPIDER_HOUSE_GOLD_ROOM_UPPER_LARGE_CRATE_02");
    for (const s16 crateId : { (s16)ACTOR_OBJ_KIBAKO, (s16)ACTOR_OBJ_KIBAKO2 }) {
        gates.push_back({ crateId == ACTOR_OBJ_KIBAKO ? "ObjKibako (IdentifyCrate)" : "ObjKibako2 (IdentifyCrate)",
                          crate, [&blocks, play, crate, crateId]() {
                              Actor* a = blocks.Make(crateId, 0);
                              Place(play, a, SCENE_KINSTA1, 2, 8);
                              RunInit(a);
                              return Rando::ActorBehavior::GetObjectRandoCheckId(a) == crate;
                          } });
    }
    const RandoCheckId barrel = Id("RC_GREAT_BAY_TEMPLE_ENTRANCE_BARREL_01");
    gates.push_back({ "ObjTaru (barrel init)", barrel, [&blocks, play, barrel]() {
                         Actor* a = blocks.Make(ACTOR_OBJ_TARU, 0);
                         Place(play, a, SCENE_SEA, 13, 0);
                         RunInit(a);
                         return Rando::ActorBehavior::GetObjectRandoCheckId(a) == barrel;
                     } });
    const RandoCheckId snowball = Id("RC_TWIN_ISLANDS_LARGE_SNOWBALL_12");
    for (const s16 snowId : { (s16)ACTOR_OBJ_SNOWBALL, (s16)ACTOR_OBJ_SNOWBALL2 }) {
        gates.push_back(
            { snowId == ACTOR_OBJ_SNOWBALL ? "ObjSnowball (IdentifySnowball)" : "ObjSnowball2 (IdentifySnowball)",
              snowball, [&blocks, play, snowball, snowId]() {
                  Actor* a = blocks.Make(snowId, 0);
                  Place(play, a, SCENE_17SETUGEN, 0, 15);
                  RunShouldInit(a);
                  return Rando::ActorBehavior::GetObjectRandoCheckId(a) == snowball;
              } });
    }
    const RandoCheckId courtyard = Id("RC_ANCIENT_CASTLE_OF_IKANA_COURTYARD_GRASS_01");
    gates.push_back({ "EnKusa (grass init)", courtyard, [&blocks, play, courtyard]() {
                         Actor* a = blocks.Make(ACTOR_EN_KUSA, 0);
                         Place(play, a, SCENE_CASTLE, 0, 32);
                         RunInit(a);
                         return Rando::ActorBehavior::GetObjectRandoCheckId(a) == courtyard;
                     } });
    const RandoCheckId keatonBush = Id("RC_CLOCK_TOWN_NORTH_KEATON_GRASS_01");
    gates.push_back({ "EnKusa2 (VB_KEATON_GRASS_ATTACH_CHILD)", keatonBush, [&blocks, play, keatonBush]() {
                         EnKusa2* ring = (EnKusa2*)blocks.Make(ACTOR_EN_KUSA2, 0);
                         EnKusa2* bush = (EnKusa2*)blocks.Make(ACTOR_EN_KUSA2, 1);
                         Place(play, &ring->actor, SCENE_BACKTOWN, 0, 16);
                         RunInit(&ring->actor);
                         bush->unk_1C0 = ring;
                         GameInteractor_Should(VB_KEATON_GRASS_ATTACH_CHILD, true, bush, (s32)0);
                         return Rando::ActorBehavior::GetObjectRandoCheckId(&bush->actor) == keatonBush;
                     } });
    const RandoCheckId springGrass = Id("RC_MOUNTAIN_VILLAGE_SPRING_GRASS_04");
    gates.push_back({ "ObjMure2 (VB_OBJ_MURE2_SET_CHILD_ROOM)", springGrass, [&blocks, play, springGrass]() {
                         ObjMure2* spawner = (ObjMure2*)blocks.Make(ACTOR_OBJ_MURE2, 0);
                         Actor* child = blocks.Make(ACTOR_EN_KUSA, 0);
                         Place(play, &spawner->actor, SCENE_10YUKIYAMANOMURA2, 0, 29);
                         spawner->actors[0] = child;
                         GameInteractor_Should(VB_OBJ_MURE2_SET_CHILD_ROOM, true, &spawner->actor, (s32)0);
                         return Rando::ActorBehavior::GetObjectRandoCheckId(child) == springGrass;
                     } });
    const RandoCheckId hive = Id("RC_SWAMP_SPIDER_HOUSE_GOLD_ROOM_BEEHIVE_01");
    gates.push_back({ "ObjComb (hive init)", hive, [&blocks, play, hive]() {
                         Actor* a = blocks.Make(ACTOR_OBJ_COMB, 0);
                         Place(play, a, SCENE_KINSTA1, 2, 9);
                         RunInit(a);
                         return Rando::ActorBehavior::GetObjectRandoCheckId(a) == hive;
                     } });
    const RandoCheckId butterfly = Id("RC_TERMINA_FIELD_BUTTERFLY_01");
    gates.push_back({ "ObjMure (butterfly group update)", butterfly, [&blocks, play, butterfly]() {
                         ObjMure* group = (ObjMure*)blocks.Make(ACTOR_OBJ_MURE, 0);
                         Actor* b = blocks.Make(ACTOR_EN_BUTTE, 1);
                         Place(play, &group->actor, SCENE_00KEIKOKU, 0, 171);
                         group->children[0] = b; // its second butterfly is absent, so skipped
                         group->actionFunc = MM_ObjMure_CulledState;
                         S2H::GameHooks::ExecuteForID<GameInteractor::OnActorUpdate>(ACTOR_OBJ_MURE, &group->actor);
                         group->actionFunc = MM_ObjMure_ActiveState;
                         S2H::GameHooks::ExecuteForID<GameInteractor::OnActorUpdate>(ACTOR_OBJ_MURE, &group->actor);
                         return Rando::ActorBehavior::GetObjectRandoCheckId(b) == butterfly;
                     } });

    const RandoCheckId playground = Id("RC_DEKU_PLAYGROUND_DAY_1_RUPEE_01");
    gates.push_back({ "EnGamelupy (the Deku Playground's rupee)", playground, [&blocks, play, playground]() {
                         Actor* a = blocks.Make(ACTOR_EN_GAMELUPY, 0);
                         Place(play, a, SCENE_DEKUTES, 0, 0);
                         gSaveContext.save.day = 1;
                         a->home.pos.x = -100.0f; // its day 1 spot
                         a->home.pos.z = 150.0f;
                         RunInit(a);
                         return a->home.rot.x == (s16)playground;
                     } });

    for (const GateCase& gate : gates) {
        if (RunGate(gate, false) != 0) {
            return 1;
        }
    }

    // (s): only in the states that must not spawn, and only with every gate in source.
    if (!spawnGatesSafe) {
        printf("[TEST] FAIL (%s): (s) skipped: the C half did not find every respawn gate in source, so a spawn gate "
               "could spawn into the stand-in play state\n",
               kArmRow);
        return 1;
    }
    std::vector<GateCase> spawns;
    const RandoCheckId ringRupee = Id("RC_DEKU_PALACE_FREESTANDING_RUPEE_12");
    spawns.push_back({ "ObjMure3 (VB_OBJ_MURE3_DROP_COLLECTIBLE)", ringRupee, [&blocks, play]() {
                          Actor* a = blocks.Make(ACTOR_OBJ_MURE3, 0);
                          Place(play, a, SCENE_22DEKUCITY, 1, 17);
                          return !GameInteractor_Should(VB_OBJ_MURE3_DROP_COLLECTIBLE, true, a, (s32)0);
                      } });
    const RandoCheckId tree = Id("RC_BENEATH_THE_WELL_TREE");
    spawns.push_back({ "ObjTree (IdentifyTreeAndSpawnItem)", tree, [&blocks, play, tree]() {
                          Actor* a = blocks.Make(ACTOR_OBJ_TREE, 0);
                          Place(play, a, SCENE_REDEAD, 9, 3);
                          RunInit(a);
                          return Rando::ActorBehavior::GetObjectRandoCheckId(a) == tree;
                      } });
    const RandoCheckId manInTree = Id("RC_TERMINA_FIELD_MAN_IN_THE_TREE_RUPEE_02");
    spawns.push_back({ "ObjTree (the man in the tree's second rupee)", manInTree, [&blocks, play]() {
                          Actor* a = blocks.Make(ACTOR_OBJ_TREE, 0);
                          Place(play, a, SCENE_00KEIKOKU, 0, 167); // its first rupee stays unshuffled
                          RunInit(a);
                          return Rando::ActorBehavior::GetObjectRandoCheckId(a) != RC_UNKNOWN;
                      } });
    const RandoCheckId ringWonder = Id("RC_CLOCK_TOWN_NORTH_KEATON_GRASS_WONDER_ITEM");
    spawns.push_back({ "EnKusa2 (the Keaton ring's wonder item drop)", ringWonder, [&blocks, play]() {
                          EnKusa2* ring = (EnKusa2*)blocks.Make(ACTOR_EN_KUSA2, 0);
                          EnKusa2* bush = (EnKusa2*)blocks.Make(ACTOR_EN_KUSA2, 1);
                          Place(play, &ring->actor, SCENE_BACKTOWN, 0, 16);
                          RunInit(&ring->actor);
                          ring->unk_1BC = 8; // the bush vanilla drops the ring's red rupee from
                          bush->unk_1C0 = ring;
                          return !GameInteractor_Should(VB_GRASS_DROP_COLLECTIBLE, true, (int32_t)ACTOR_EN_KUSA2, bush);
                      } });
    const RandoCheckId guay = Id("RC_TERMINA_FIELD_GUAY_RUPEE_DROP_01");
    spawns.push_back({ "EnRuppecrow (VB_GUAY_DROP_RUPEE)", guay, [&blocks, play]() {
                          EnRuppecrow* crow = (EnRuppecrow*)blocks.Make(ACTOR_EN_RUPPECROW, 0);
                          Place(play, &crow->actor, SCENE_00KEIKOKU, 0, 0);
                          crow->rupeeIndex = 0; // its first rupee
                          return !GameInteractor_Should(VB_GUAY_DROP_RUPEE, true, crow);
                      } });
    const RandoCheckId pillar = Id("RC_TERMINA_FIELD_WONDER_ITEM_21");
    spawns.push_back({ "EnScopecoin (WonderItemInit, the pillar rupee)", pillar, [&blocks, play]() {
                          Actor* a = blocks.Make(ACTOR_EN_SCOPECOIN, 0);
                          Place(play, a, SCENE_00KEIKOKU, 0, 207);
                          return !RunShouldInit(a); // the vanilla coin pre-empted
                      } });
    for (const GateCase& gate : spawns) {
        if (RunGate(gate, true) != 0) {
            return 1;
        }
    }
    return 0;
}

// ---- (i) -------------------------------------------------------------------

/** EnItem00's ShouldActorInit on a flagged `item00` at check `id`, in U, N2 and
 *  F2: the vanilla item spawns in U and N2. In F2 it spawns again if it is one
 *  vanilla gives every cycle (`renewable`, operator ruling 2026-11-14 on #1600),
 *  else nothing does. */
int Item00Leg(Blocks& blocks, PlayState* play, const char* name, RandoCheckId id, s16 item00, bool renewable) {
    MHAA_ASSERT(id > RC_UNKNOWN && id < RC_MAX, "(i) %s: its check is not in the table\n", name);
    const auto& row = Rando::StaticData::Checks.at(id);
    MHAA_ASSERT(
        row.flagType == FLAG_CYCL_SCENE_COLLECTIBLE && row.flag >= 0 && row.flag <= 0x7F &&
            Rando::StaticData::GetCheckFromFlag(FLAG_CYCL_SCENE_COLLECTIBLE, row.flag, (s16)row.sceneId).randoCheckId ==
                id,
        "(i) %s: its collectible flag does not map back to it\n", name);
    for (const HostState s : { HostU, HostN2, HostF2 }) {
        MHAA_ASSERT(SetState(id, s), "(i) %s: could not build state %s\n", name, kStateNames[s]);
        Actor* a = blocks.Make(ACTOR_EN_ITEM00, (s16)(((row.flag & 0x7F) << 8) | item00));
        MHAA_ASSERT(a != nullptr, "(i) %s: no actor block\n", name);
        Place(play, a, (s16)row.sceneId, 0, 0);
        const bool vanilla = RunShouldInit(a);
        const bool expected = s != HostF2 || renewable;
        MHAA_ASSERT(vanilla == expected, "(i) %s: in state %s the vanilla item spawned=%d, expected %d%s\n", name,
                    kStateNames[s], vanilla ? 1 : 0, expected ? 1 : 0,
                    s != HostF2 ? ""
                    : renewable ? " (a spent host goes back to its vanilla item)"
                                : " (vanilla gives it once per file, and the reset cleared its flag)");
        memset(&RANDO_SAVE_CHECKS[id], 0, sizeof(RandoSaveCheck));
    }
    ClearRecords();
    printf("[TEST] %s: (i) %s spawns the vanilla item in U and N2 and %s in F2\n", kArmRow, name,
           renewable ? "again" : "nothing");
    return 0;
}

int Item00Legs(Blocks& blocks, PlayState* play) {
    if (Item00Leg(blocks, play, "EnItem00 (a flagged freestanding rupee)", FirstCollectibleRow(RCTYPE_FREESTANDING),
                  ITEM00_RUPEE_GREEN, true) != 0) {
        return 1;
    }
    return Item00Leg(blocks, play, "EnItem00 (Deku Palace's Piece of Heart)", Id("RC_DEKU_PALACE_PIECE_OF_HEART"),
                     ITEM00_HEART_PIECE, false);
}

// ---- (k) -------------------------------------------------------------------

int GapLegs() {
    for (const SpentHostGap& gap : kSpentHostGaps) {
        int checks = 0;
        for (const auto& [id, row] : Rando::StaticData::Checks) {
            if (row.randoCheckType != gap.type) {
                continue;
            }
            checks++;
            MHAA_ASSERT(!Rando::Foreign::IsForeignHostClass(id),
                        "(k) %s can now host a foreign item, but its respawn sites are not gated (%s): gate them with "
                        "IsSpentForeignHost and take the type off kSpentHostGaps\n",
                        gap.name, gap.sites);
        }
        MHAA_ASSERT(checks > 0, "(k) %s has no check: take it off kSpentHostGaps\n", gap.name);
        printf("[TEST] %s: (k) %s (%d checks) cannot host a foreign item yet; its respawn sites are a known gap\n",
               kArmRow, gap.name, checks);
    }
    return 0;
}

// ---- (a) -------------------------------------------------------------------

bool ArmsSpentHostListed(const char* actor) {
    for (const char* listed : kArmsSpentHost) {
        if (strcmp(listed, actor) == 0) {
            return true;
        }
    }
    return false;
}

struct ArmCase {
    const char* actor;
    RandoCheckId check;
    std::function<void()> drive;
};

int ArmLegs(Blocks& blocks, PlayState* play) {
    std::vector<ArmCase> arms;
    const RandoCheckId cow = Id("RC_BENEATH_THE_WELL_COW");
    arms.push_back({ "EnCow", cow, [&blocks, play]() {
                        Actor* a = blocks.Make(ACTOR_EN_COW, 0);
                        Place(play, a, SCENE_REDEAD, 9, 0);
                        RunShouldInit(a);
                        a->xzDistToPlayer = 0.0f; // in range, facing the player
                        GameInteractor_Should(VB_GIVE_ITEM_FROM_COW, true, a);
                    } });
    arms.push_back({ "ObjWarpstone", Id("RC_CLOCK_TOWN_SOUTH_OWL_STATUE"),
                     []() { GameInteractor_Should(VB_OWL_STATUE_ACTIVATE, true, (u32)4); } });
    arms.push_back({ "EnElforg", Id("RC_CLOCK_TOWN_STRAY_FAIRY"), [&blocks]() {
                        Actor* a = blocks.Make(ACTOR_EN_ELFORG, 3); // STRAY_FAIRY_TYPE_CLOCK_TOWN
                        GameInteractor_Should(VB_GIVE_ITEM_FROM_ELFORG, true, a);
                    } });
    arms.push_back({ "EnKnight", Id("RC_ANCIENT_CASTLE_OF_IKANA_BOSS"),
                     []() { GameInteractor_Should(VB_GIVE_ITEM_FROM_KNIGHT, true); } });
    arms.push_back(
        { "EnMnk", Id("RC_DEKU_KINGS_CHAMBER_MONKEY"), []() { GameInteractor_Should(VB_GIVE_ITEM_FROM_MNK, true); } });
    arms.push_back({ "EnMa4", Id("RC_ROMANI_RANCH_EPONAS_SONG"),
                     []() { GameInteractor_Should(VB_GIVE_ITEM_FROM_ROMANI, true); } });

    for (const ArmCase& arm : arms) {
        MHAA_ASSERT(arm.check > RC_UNKNOWN && arm.check < RC_MAX, "(a) %s: its check is not in the table\n", arm.actor);
        for (const HostState s : { HostN1, HostF1 }) {
            MHAA_ASSERT(SetState(arm.check, s), "(a) %s: could not build state %s\n", arm.actor, kStateNames[s]);
            arm.drive();
            MHAA_ASSERT(RANDO_SAVE_CHECKS[arm.check].eligible, "(a) %s did not arm its check in state %s\n", arm.actor,
                        kStateNames[s]);
        }
        MHAA_ASSERT(SetState(arm.check, HostF2), "(a) %s: could not build state F2\n", arm.actor);
        arm.drive();
        const bool armed = RANDO_SAVE_CHECKS[arm.check].eligible;
        MHAA_ASSERT(armed == ArmsSpentHostListed(arm.actor),
                    "(a) %s %s a spent host: update kArmsSpentHost (and its cause)\n", arm.actor,
                    armed ? "arms" : "no longer arms");
        if (armed) {
            Rando::MiscBehavior::CheckQueueReset();
            MM_GameEvents_Queue().clear();
            Rando::MiscBehavior::CheckQueue();
            MHAA_ASSERT(MM_GameEvents_Queue().empty() && !RANDO_SAVE_CHECKS[arm.check].eligible &&
                            Combo_CountSharedItems(GAME_OOT, true) == 1,
                        "(a) %s's arm of a spent host was not consumed silently by CheckQueue\n", arm.actor);
        }
        memset(&RANDO_SAVE_CHECKS[arm.check], 0, sizeof(RandoSaveCheck));
        ClearRecords();
        printf("[TEST] %s: (a) %s arms its check fresh%s\n", kArmRow, arm.actor,
               armed ? "; a spent host's arm is consumed silently (listed)" : " and not when spent");
    }
    return 0;
}

// ---- (n) -------------------------------------------------------------------

void NeverCalled(Actor*, PlayState*) {
}

/** The actor table full: CustomItem::Spawn and two callers that use its answer. */
int FullTableLegs(Blocks& blocks, PlayState* play) {
    struct TableFull {
        PlayState* play;
        explicit TableFull(PlayState* p) : play(p) {
            play->actorCtx.totalLoadedActors = 255; // MM_Actor_Spawn's first test answers NULL
        }
        ~TableFull() {
            play->actorCtx.totalLoadedActors = 0;
        }
    } full(play);

    EnItem00* spawned = CustomItem::Spawn(0.0f, 0.0f, 0.0f, 0, 0, 0, NeverCalled, NeverCalled);
    MHAA_ASSERT(spawned == nullptr, "(n) CustomItem::Spawn answered an actor with the actor table full\n");

    const RandoCheckId ringRupee = Id("RC_DEKU_PALACE_FREESTANDING_RUPEE_12");
    MHAA_ASSERT(ringRupee != RC_UNKNOWN && SetState(ringRupee, HostN1), "(n) could not build the ring rupee's N1\n");
    Actor* ring = blocks.Make(ACTOR_OBJ_MURE3, 0);
    MHAA_ASSERT(ring != nullptr, "(n) no actor block\n");
    Place(play, ring, SCENE_22DEKUCITY, 1, 17);
    const bool ringVanilla = GameInteractor_Should(VB_OBJ_MURE3_DROP_COLLECTIBLE, true, ring, (s32)0);
    memset(&RANDO_SAVE_CHECKS[ringRupee], 0, sizeof(RandoSaveCheck));
    MHAA_ASSERT(ringVanilla, "(n) ObjMure3's ring, the table full, did not leave vanilla its own rupee\n");
    // i == 6 is the centre rupee, at the ring's base check plus 6.
    const RandoCheckId centreRupee = Id("RC_DEKU_PALACE_FREESTANDING_RUPEE_18");
    MHAA_ASSERT(centreRupee == (RandoCheckId)(ringRupee + 6) && SetState(centreRupee, HostN1),
                "(n) could not build the centre rupee's N1\n");
    const bool centreVanilla = GameInteractor_Should(VB_OBJ_MURE3_DROP_COLLECTIBLE, true, ring, (s32)6);
    memset(&RANDO_SAVE_CHECKS[centreRupee], 0, sizeof(RandoSaveCheck));
    MHAA_ASSERT(centreVanilla, "(n) ObjMure3's centre, the table full, did not leave vanilla its own rupee\n");

    const RandoCheckId guay = Id("RC_TERMINA_FIELD_GUAY_RUPEE_DROP_01");
    MHAA_ASSERT(guay != RC_UNKNOWN && SetState(guay, HostN1), "(n) could not build the Guay rupee's N1\n");
    EnRuppecrow* crow = (EnRuppecrow*)blocks.Make(ACTOR_EN_RUPPECROW, 0);
    MHAA_ASSERT(crow != nullptr, "(n) no actor block\n");
    Place(play, &crow->actor, SCENE_00KEIKOKU, 0, 0);
    crow->rupeeIndex = 0; // its first rupee
    // Vanilla's own Guay spawn writes through its NULL answer, so the hook skips this drop (false).
    const bool guayShould = GameInteractor_Should(VB_GUAY_DROP_RUPEE, true, crow);
    memset(&RANDO_SAVE_CHECKS[guay], 0, sizeof(RandoSaveCheck));
    MHAA_ASSERT(!guayShould, "(n) the Guay, the table full, handed vanilla a spawn that writes through NULL\n");
    ClearRecords();
    printf("[TEST] %s: (n) with the actor table full, CustomItem::Spawn answers nullptr, the ObjMure3 ring and centre "
           "leave vanilla its own rupee and the Guay skips the drop\n",
           kArmRow);
    return 0;
}

// ---- (o) -------------------------------------------------------------------

/** A side block of `id` placed in `sceneId`, its update and draw set (so a kill
 *  shows), through its real OnActorInit hook. */
Actor* InitSide(Blocks& blocks, PlayState* play, s16 id, s16 params, s16 sceneId) {
    Actor* a = blocks.Make(id, params);
    if (a == nullptr) {
        return nullptr;
    }
    Place(play, a, sceneId, 0, 0);
    a->update = NeverCalled;
    a->draw = NeverCalled;
    RunInit(a);
    return a;
}

bool Killed(const Actor* a) {
    return a->update == nullptr && a->draw == nullptr;
}

/** The first check of `type` with a `flagType` flag below `flagLimit` that the
 *  flag lookup in its own scene maps back to it, or RC_UNKNOWN. */
RandoCheckId FirstFlaggedRow(RandoCheckType type, FlagType flagType, s16 flagLimit) {
    for (const auto& [id, row] : Rando::StaticData::Checks) {
        if (row.randoCheckType == type && row.flagType == flagType && row.flag >= 0 && row.flag < flagLimit &&
            Rando::StaticData::GetCheckFromFlag(flagType, row.flag, (s16)row.sceneId).randoCheckId == id) {
            return id;
        }
    }
    return RC_UNKNOWN;
}

/** One once-per-file actor: fresh (N1) it keeps `customDraw`; spent (F2) it is killed. */
int OnceLeg(Blocks& blocks, PlayState* play, const char* name, RandoCheckId id, s16 actorId, s16 params, s16 sceneId,
            ActorFunc customDraw) {
    MHAA_ASSERT(id > RC_UNKNOWN && id < RC_MAX, "(o) %s: its check is not in the table\n", name);
    for (const HostState s : { HostN1, HostF2 }) {
        MHAA_ASSERT(SetState(id, s), "(o) %s: could not build state %s\n", name, kStateNames[s]);
        Actor* a = InitSide(blocks, play, actorId, params, sceneId);
        MHAA_ASSERT(a != nullptr, "(o) %s: no actor block\n", name);
        const bool killed = Killed(a);
        const bool custom = a->draw == customDraw;
        memset(&RANDO_SAVE_CHECKS[id], 0, sizeof(RandoSaveCheck));
        MHAA_ASSERT(killed == (s == HostF2), "(o) %s: in state %s killed=%d%s\n", name, kStateNames[s], killed ? 1 : 0,
                    s == HostF2 ? " (a spent host must spawn nothing: the check gives it once per file)" : "");
        MHAA_ASSERT(killed || custom, "(o) %s: in state %s the custom draw is not set\n", name, kStateNames[s]);
    }
    ClearRecords();
    printf("[TEST] %s: (o) %s keeps its custom draw fresh and spawns nothing when spent\n", kArmRow, name);
    return 0;
}

int OncePerFileLegs(Blocks& blocks, PlayState* play) {
    const RandoCheckId heart = Id("RC_WOODFALL_TEMPLE_BOSS_CONTAINER");
    MHAA_ASSERT(Rando::StaticData::GetCheckFromFlag(FLAG_CYCL_SCENE_COLLECTIBLE, 0x1F, SCENE_MITURIN_BS).randoCheckId ==
                        heart &&
                    heart != RC_UNKNOWN,
                "(o) Odolwa's heart container is not collectible flag 0x1F of his lair\n");
    if (OnceLeg(blocks, play, "ItemBHeart (Odolwa's heart container)", heart, ACTOR_ITEM_B_HEART, 0, SCENE_MITURIN_BS,
                ItemBHeart_DrawCustom) != 0) {
        return 1;
    }
    const RandoCheckId token = FirstFlaggedRow(RCTYPE_SKULL_TOKEN, FLAG_CYCL_SCENE_CHEST, 0x40);
    MHAA_ASSERT(token != RC_UNKNOWN, "(o) no Gold Skulltula token has a chest flag its scene maps back to it\n");
    const auto& tokenRow = Rando::StaticData::Checks.at(token);
    if (OnceLeg(blocks, play, "EnSi (a Gold Skulltula's token)", token, ACTOR_EN_SI, (s16)(tokenRow.flag << 2),
                (s16)tokenRow.sceneId, EnSi_DrawCustom) != 0) {
        return 1;
    }

    // Stray fairies: params are the flag (bits 9-15) and the fairy type (bits 0-3).
    const RandoCheckId boxed = FirstFlaggedRow(RCTYPE_STRAY_FAIRY, FLAG_CYCL_SCENE_COLLECTIBLE, 0x80);
    const RandoCheckId floating = FirstFlaggedRow(RCTYPE_STRAY_FAIRY, FLAG_CYCL_SCENE_SWITCH, 0x80);
    MHAA_ASSERT(boxed != RC_UNKNOWN && floating != RC_UNKNOWN,
                "(o) no stray fairy has a collectible (or a switch) flag its scene maps back to it\n");
    const auto& boxedRow = Rando::StaticData::Checks.at(boxed);
    const auto& floatingRow = Rando::StaticData::Checks.at(floating);
    const s16 boxedParams = (s16)((boxedRow.flag << 9) | STRAY_FAIRY_TYPE_COLLECTIBLE);
    const s16 floatingFlag = (s16)(floatingRow.flag << 9);
    if (OnceLeg(blocks, play, "EnElforg (a boxed stray fairy)", boxed, ACTOR_EN_ELFORG, boxedParams,
                (s16)boxedRow.sceneId, EnElforg_DrawCustom) != 0 ||
        OnceLeg(blocks, play, "EnElforg (a free-floating stray fairy)", floating, ACTOR_EN_ELFORG,
                (s16)(floatingFlag | STRAY_FAIRY_TYPE_FREE_FLOATING), (s16)floatingRow.sceneId,
                EnElforg_DrawCustom) != 0) {
        return 1;
    }

    for (const s16 type : { (s16)STRAY_FAIRY_TYPE_ENEMY, (s16)STRAY_FAIRY_TYPE_BUBBLE }) {
        const char* name =
            type == STRAY_FAIRY_TYPE_ENEMY ? "EnElforg (a fairy an enemy holds)" : "EnElforg (a fairy in a bubble)";
        for (const HostState s : { HostN1, HostF2 }) {
            MHAA_ASSERT(SetState(floating, s), "(o) %s: could not build state %s\n", name, kStateNames[s]);
            Actor* a = InitSide(blocks, play, ACTOR_EN_ELFORG, (s16)(floatingFlag | type), (s16)floatingRow.sceneId);
            MHAA_ASSERT(a != nullptr, "(o) %s: no actor block\n", name);
            const bool killed = Killed(a);
            const bool custom = a->draw == EnElforg_DrawCustom;
            const s16 param = a->home.rot.x;
            // Freed from its holder: the draw vanilla sets only through this VB.
            const bool vanillaDraw = GameInteractor_Should(VB_SET_DRAW_FOR_SAVED_STRAY_FAIRY, true, a);
            memset(&RANDO_SAVE_CHECKS[floating], 0, sizeof(RandoSaveCheck));
            MHAA_ASSERT(!killed, "(o) %s: killed in state %s\n", name, kStateNames[s]);
            if (s == HostN1) {
                MHAA_ASSERT(custom && param == (s16)floating && !vanillaDraw,
                            "(o) %s: fresh, custom draw=%d check=%d vanilla draw when freed=%d\n", name, custom ? 1 : 0,
                            (int)param, vanillaDraw ? 1 : 0);
            } else {
                MHAA_ASSERT(!custom && param == (s16)RC_UNKNOWN && vanillaDraw,
                            "(o) %s: spent, custom draw=%d check=%d vanilla draw when freed=%d (a spent host's fairy "
                            "must be vanilla: no check, vanilla's draw)\n",
                            name, custom ? 1 : 0, (int)param, vanillaDraw ? 1 : 0);
            }
        }
        ClearRecords();
        printf("[TEST] %s: (o) %s carries its check fresh and is a plain vanilla fairy when spent\n", kArmRow, name);
    }

    const RandoCheckId clockTown = Id("RC_CLOCK_TOWN_STRAY_FAIRY");
    MHAA_ASSERT(clockTown != RC_UNKNOWN, "(o) RC_CLOCK_TOWN_STRAY_FAIRY is not in the table\n");
    for (const HostState s : { HostN1, HostN2, HostF2 }) {
        MHAA_ASSERT(SetState(clockTown, s), "(o) the Clock Town fairy: could not build state %s\n", kStateNames[s]);
        Actor* a = blocks.Make(ACTOR_EN_ELFORG, STRAY_FAIRY_TYPE_CLOCK_TOWN);
        MHAA_ASSERT(a != nullptr, "(o) the Clock Town fairy: no actor block\n");
        const bool kill = GameInteractor_Should(VB_KILL_CLOCK_TOWN_STRAY_FAIRY, false, (EnElforg*)a);
        memset(&RANDO_SAVE_CHECKS[clockTown], 0, sizeof(RandoSaveCheck));
        MHAA_ASSERT(kill == (s != HostN1), "(o) the Clock Town fairy: in state %s killed at init=%d%s\n",
                    kStateNames[s], kill ? 1 : 0, s == HostF2 ? " (a spent host must stay gone)" : "");
    }
    ClearRecords();
    printf("[TEST] %s: (o) the Clock Town fairy is killed at init once taken this cycle, or spent\n", kArmRow);
    return 0;
}

// ---- (c) -------------------------------------------------------------------

/** One VB answered for check `id` in N1, N2 and F2: `false` fresh, `true` taken this cycle or spent. */
int TakenLeg(const char* name, RandoCheckId id, const std::function<bool()>& drive) {
    MHAA_ASSERT(id > RC_UNKNOWN && id < RC_MAX, "(c) %s: its check is not in the table\n", name);
    for (const HostState s : { HostN1, HostN2, HostF2 }) {
        MHAA_ASSERT(SetState(id, s), "(c) %s: could not build state %s\n", name, kStateNames[s]);
        const bool taken = drive();
        memset(&RANDO_SAVE_CHECKS[id], 0, sizeof(RandoSaveCheck));
        MHAA_ASSERT(taken == (s != HostN1), "(c) %s: in state %s answered taken=%d%s\n", name, kStateNames[s],
                    taken ? 1 : 0, s == HostF2 ? " (a spent host behaves as one taken this cycle)" : "");
    }
    ClearRecords();
    printf("[TEST] %s: (c) %s behaves as taken this cycle once spent\n", kArmRow, name);
    return 0;
}

int TakenLegs(Blocks& blocks) {
    if (TakenLeg("EnMinifrog (VB_DESPAWN_FROG, the Laundry Pool frog)", Id("RC_CLOCK_TOWN_LAUNDRY_FROG"), [&blocks]() {
            EnMinifrog* frog = (EnMinifrog*)blocks.Make(ACTOR_EN_MINIFROG, 0);
            frog->frogIndex = 4; // GetFrogCheck(4): the Laundry Pool frog
            return GameInteractor_Should(VB_DESPAWN_FROG, false, frog);
        }) != 0) {
        return 1;
    }
    return TakenLeg("ObjWarpstone (VB_OWL_STATUE_BE_ACTIVE, Clock Town's statue)", Id("RC_CLOCK_TOWN_SOUTH_OWL_STATUE"),
                    []() { return GameInteractor_Should(VB_OWL_STATUE_BE_ACTIVE, false, (u32)4); });
}

} // namespace

/**
 * @param ootOrigin, ootItemId an OoT item that crosses (Megaton Hammer).
 * @param gatesInSource 1 when the C half found every respawn gate in source.
 * @return 0 when every leg holds.
 */
extern "C" int MM_HostActorArming_Run(uint8_t ootOrigin, uint16_t ootItemId, int gatesInSource) {
    printf("[TEST] %s: a foreign host that delivered its crossing is spent: no respawn gate offers it again, and "
           "every native check behaves as before (#1600 step 5)\n",
           kArmRow);
    memset(&sItem, 0, sizeof(sItem));
    sItem.originGame = ootOrigin;
    sItem.id = ootItemId;
    PlayState* play = static_cast<PlayState*>(calloc(1, sizeof(PlayState)));
    if (play == nullptr) {
        printf("[TEST] FAIL (%s): could not allocate the play state\n", kArmRow);
        return 1;
    }
    int rc = 1;
    {
        ArmRestore restore;
        MM_gPlayState = play;
        ArmSave();
        {
            Blocks blocks;
            rc = HelperLegs(Id("RC_CLOCK_TOWN_SOUTH_OWL_STATUE"));
            if (rc == 0) {
                rc = GateLegs(blocks, play, gatesInSource != 0);
            }
            if (rc == 0) {
                rc = Item00Legs(blocks, play);
            }
            if (rc == 0) {
                rc = OncePerFileLegs(blocks, play);
            }
            if (rc == 0) {
                rc = TakenLegs(blocks);
            }
            if (rc == 0) {
                rc = ArmLegs(blocks, play);
            }
            if (rc == 0) {
                rc = GapLegs();
            }
            if (rc == 0) {
                rc = FullTableLegs(blocks, play);
            }
        }
    }
    free(play);
    if (rc != 0) {
        return rc;
    }
    printf("[TEST] PASS: %s\n", kArmRow);
    return 0;
}

#endif
