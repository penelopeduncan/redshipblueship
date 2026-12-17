/**
 * @file mm_host_contract_sweep_test.cpp
 * Majora's Mask's host contract, swept over every check id (#1600 step 3).
 *
 *   mm-host-contract-sweep (CTest MmHostContractSweep, redship tier, ROM-free,
 *   generates nothing). #1600 lets a check of one game hold an item of the
 *   other. A check can only do that if something arms it and CheckQueue's
 *   foreign branch then delivers its crossing once. This row PREPARES that
 *   opening: it changes no predicate and opens no type.
 *
 *   (a) THE CLASSES. Every row of Rando::StaticData::Checks is one of:
 *         FLAG        a flag type the hooks dispatch (OnFlagSet: week event,
 *                     horse race, event inf, rando inf; OnSceneFlagSet: the
 *                     four cycle scene flags) and a flag that
 *                     Rando::StaticData::GetCheckFromFlag maps back to exactly
 *                     this check;
 *         POT         a flagged pot: OnSceneFlagSet skips pots, and
 *                     ObjTsubo.cpp's IdentifyPot resolves the pot by its
 *                     collectible flag and arms it on the pickup's touch;
 *         ACTOR       no flag: armed inside an actor hook (table (b));
 *         GIVE_DIRECT given without CheckQueue: the shelf rows EnGirlA's
 *                     purchase gives (EnGirlA_RandoBuyFunc, already foreign
 *                     aware through Rando::Foreign::GiveForeignCheck);
 *       RC_UNKNOWN is skipped and counted. A flagged row that is neither FLAG
 *       nor POT is FLAG_ELSEWHERE (expected: none) and fails the row.
 *   (b) THE ARMING TABLE. kArmingSites names, for each ACTOR type (and, where
 *       one type is armed by several actors, each actor), the file and the hook
 *       that arm it. An ACTOR check whose type is in no row fails, and so does a
 *       row whose type has no ACTOR check left (a stale row). The C half
 *       (src/common/tests/test_mm_host_contract.c) reads each file from source:
 *       it must hold its hook, and where the row says the file names its checks,
 *       every ACTOR check of that type must be named in one of its type's files.
 *   (c) DELIVERY, per FLAG and POT check, with a live pairing and an OoT item
 *       placed on the check through the real placement store
 *       (Combo_SetForeignPlacement):
 *         FLAG: the real flag hook (Rando::MiscBehavior::OnFlagSet or
 *               OnSceneFlagSet) arms it;
 *         POT:  OnSceneFlagSet does NOT arm it, the real ShouldActorInit hook
 *               of ACTOR_OBJ_TSUBO (IdentifyPot) on a pot struct on the side,
 *               carrying the pot's collectible flag in its params, identifies
 *               exactly this check, and the pickup's touch arms it (the
 *               CustomItem action VB_POT_DROP_COLLECTIBLE spawns writes
 *               `eligible = true`; a spawned item needs the actor heap, which a
 *               ROM-free row has not got, so the row writes it);
 *       then one CheckQueue frame queues exactly one event, the foreign
 *       branch's (param the check, get-item cutscene on), the give it runs
 *       (Rando::Foreign::GiveForeignCheck) records exactly one crossing and
 *       marks the host delivered, and, on a later cycle (cycleObtained cleared
 *       as OnCycleSave clears it), arming it again queues nothing and shows
 *       nothing and records nothing (the silent consume of #1605). The
 *       placement table, the crossing store and the outbox are cleared and the
 *       check's row zeroed after each check.
 *   (d) THE COUNTS per class are literals (kExpected*): a new upstream row
 *       turns the row red until it is classified here.
 *
 *   kKnownExceptions is the literal, commented list of checks that break the
 *   contract today; it is empty. A check that breaks it and is not listed
 *   turns the row red.
 *
 *   Every piece of state touched (the whole MM SaveContext, the combo record,
 *   the placement table, the crossing store and the outbox, the event queue,
 *   CheckQueue's latch, the play state, the rando registrars) is restored or
 *   cleared before the row returns, on every return path.
 */

#include "global.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#if !defined(RSBS_SINGLE_EXECUTABLE)
// The combo surfaces are single-exe only; test_runner.cpp declares these
// unconditionally, so a standalone 2ship build links.
extern "C" int MM_HostContractSweep_Run(uint8_t, uint16_t) {
    return 1;
}
extern "C" int MM_HostContractSweep_ArmingSiteCount(void) {
    return 0;
}
extern "C" int MM_HostContractSweep_ArmingSite(int, const char**, const char**, const char**, const char**, int*) {
    return 0;
}
extern "C" int MM_HostContractSweep_ActorCheckCount(void) {
    return 0;
}
extern "C" int MM_HostContractSweep_ActorCheck(int, const char**, const char**) {
    return 0;
}
#else

#include "2s2h/GameInteractor/GameInteractor.h"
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
#include "overlays/actors/ovl_Obj_Tsubo/z_obj_tsubo.h"
}

namespace {

const char* const kSweepRow = "mm-host-contract-sweep";

// (d) The counts per class over main's check table (2,642 rows with RC_UNKNOWN).
constexpr int kExpectedUnknown = 1;
constexpr int kExpectedFlag = 471;
constexpr int kExpectedPot = 239;
constexpr int kExpectedActor = 1910;
constexpr int kExpectedGiveDirect = 21;
constexpr int kExpectedFlagElsewhere = 0;

// Checks that break the host contract today, each with its cause. Empty: every
// FLAG and POT check arms, delivers once and consumes a re-arm. The sentinel
// keeps the array non-empty.
const char* const kKnownExceptions[] = {
    nullptr,
};

// GIVE_DIRECT: the shelf rows EnGirlA_RandoBuyFunc gives on purchase, without
// CheckQueue (EnGirlA.cpp, IdentifyShopItem's table). RC_HAGS_POTION_SHOP_ITEM_01
// is not here: the Hags' mushroom line (text 0x884, HagsMushroomLineArms) arms
// it for CheckQueue's give, so it is an ACTOR row of EnGirlA.
const RandoCheckId kGiveDirect[] = {
    RC_TRADING_POST_SHOP_ITEM_01, RC_TRADING_POST_SHOP_ITEM_02, RC_TRADING_POST_SHOP_ITEM_03,
    RC_TRADING_POST_SHOP_ITEM_04, RC_TRADING_POST_SHOP_ITEM_05, RC_TRADING_POST_SHOP_ITEM_06,
    RC_TRADING_POST_SHOP_ITEM_07, RC_TRADING_POST_SHOP_ITEM_08, RC_BOMB_SHOP_ITEM_01,
    RC_BOMB_SHOP_ITEM_02,         RC_BOMB_SHOP_ITEM_03,         RC_BOMB_SHOP_ITEM_04_OR_CURIOSITY_SHOP_ITEM,
    RC_HAGS_POTION_SHOP_ITEM_02,  RC_HAGS_POTION_SHOP_ITEM_03,  RC_GORON_SHOP_ITEM_01,
    RC_GORON_SHOP_ITEM_02,        RC_GORON_SHOP_ITEM_03,        RC_ZORA_SHOP_ITEM_01,
    RC_ZORA_SHOP_ITEM_02,         RC_ZORA_SHOP_ITEM_03,         RC_CURIOSITY_SHOP_SPECIAL_ITEM,
};

// (b) The arming table: each ACTOR type, and where several actors arm one type
// each actor, to the file and the hook that arm it. `namesEachCheck`: the file
// names each check it arms (a map, a switch or a direct write), so every ACTOR
// check of the type must be named in one of the type's files; a type armed by
// base + offset (grass, butterflies, Guay and playground rupees, ring and
// wonder items) names only its bases.
struct ArmingSite {
    RandoCheckType type;
    const char* typeName;
    const char* actor;
    const char* file;
    const char* hook;
    bool namesEachCheck;
};

#define MHCS_AB "games/mm/2s2h/Rando/ActorBehavior/"
#define MHCS_MB "games/mm/2s2h/Rando/MiscBehavior/"
#define MHCS_SC "games/mm/2s2h/Enhancements/Cutscenes/StoryCutscenes/"
const ArmingSite kArmingSites[] = {
    { RCTYPE_BARREL, "RCTYPE_BARREL", "ObjTaru", MHCS_AB "ObjTaru.cpp", "VB_BARREL_OR_CRATE_DROP_COLLECTIBLE", true },
    { RCTYPE_BEEHIVE, "RCTYPE_BEEHIVE", "ObjComb", MHCS_AB "ObjComb.cpp", "VB_BEEHIVE_SPAWN_ACTOR", true },
    { RCTYPE_BUTTERFLY, "RCTYPE_BUTTERFLY", "EnButte", MHCS_AB "EnButte.cpp", "EnButte_UpdateRandoCheck", false },
    { RCTYPE_COW, "RCTYPE_COW", "EnCow", MHCS_AB "EnCow.cpp", "VB_GIVE_ITEM_FROM_COW", true },
    { RCTYPE_CRATE, "RCTYPE_CRATE", "ObjKibako", MHCS_AB "ObjKibako.cpp", "VB_BARREL_OR_CRATE_DROP_COLLECTIBLE", true },
    { RCTYPE_ENEMY_DROP, "RCTYPE_ENEMY_DROP", "EnemyDrops", MHCS_AB "EnemyDrops.cpp", "SpawnDropItem", true },
    { RCTYPE_FREESTANDING, "RCTYPE_FREESTANDING", "EnItem00", MHCS_AB "EnItem00.cpp", "VB_OBJ_MURE3_DROP_COLLECTIBLE",
      false },
    { RCTYPE_FREESTANDING, "RCTYPE_FREESTANDING", "EnGamelupy", MHCS_AB "EnGamelupy.cpp", "VB_COLLECT_PLAYGROUND_RUPEE",
      false },
    { RCTYPE_FREESTANDING, "RCTYPE_FREESTANDING", "EnRuppecrow", MHCS_AB "EnRuppecrow.cpp", "VB_GUAY_DROP_RUPEE",
      false },
    { RCTYPE_FROG, "RCTYPE_FROG", "EnMinifrog", MHCS_AB "EnMinifrog.cpp", "MiniFrog_TalkAndVanish", true },
    { RCTYPE_GRASS, "RCTYPE_GRASS", "ObjGrass", MHCS_AB "ObjGrass.cpp", "VB_GRASS_DROP_COLLECTIBLE", false },
    { RCTYPE_MINIGAME, "RCTYPE_MINIGAME", "EnFu", MHCS_AB "EnFu.cpp", "VB_GIVE_ITEM_FROM_OFFER", true },
    { RCTYPE_MINIGAME, "RCTYPE_MINIGAME", "EnLiftNuts", MHCS_AB "EnLiftNuts.cpp", "VB_GIVE_ITEM_FROM_OFFER", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "DmStk", MHCS_AB "DmStk.cpp", "DmChar02_UpdateCustom", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnElfgrp", MHCS_AB "EnElfgrp.cpp", "VB_GIVE_ITEM_FROM_STRAY_FAIRY_MANAGER", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnBaba", MHCS_AB "EnBaba.cpp", "VB_GIVE_ITEM_FROM_OFFER", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnKujiya", MHCS_AB "EnKujiya.cpp", "VB_GIVE_LOTTERY_WINNINGS", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnIn", MHCS_AB "EnIn.cpp", "VB_GIVE_ITEM_FROM_OFFER", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "DmChar05", MHCS_AB "DmChar05.cpp", "VB_GIVE_ITEM_FROM_DMCHAR05", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnGo", MHCS_AB "EnGo.cpp", "VB_EXEC_MSG_EVENT", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnFish2", MHCS_AB "EnFish2.cpp", "VB_FISH2_SPAWN_HEART_PIECE", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnFsn", MHCS_AB "EnFsn.cpp", "VB_GIVE_KEATON_MASK", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnFsn", MHCS_AB "EnFsn.cpp", "VB_GIVE_LETTER_TO_MAMA", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnAl", MHCS_AB "EnAl.cpp", "VB_EXEC_MSG_EVENT", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnToto", MHCS_AB "EnToto.cpp", "VB_GIVE_ITEM_FROM_OFFER", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnKgy", MHCS_AB "EnKgy.cpp", "VB_SMITHY_START_UPGRADING_SWORD", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "EnZot", MHCS_AB "EnZot.cpp", "VB_GIVE_ITEM_FROM_OFFER", true },
    { RCTYPE_NPC, "RCTYPE_NPC", "OnFileCreate", MHCS_MB "OnFileCreate.cpp", "void Rando::MiscBehavior::OnFileCreate(",
      true },
    { RCTYPE_OWL, "RCTYPE_OWL", "ObjWarpstone", MHCS_AB "ObjWarpstone.cpp", "VB_OWL_STATUE_ACTIVATE", true },
    { RCTYPE_POT, "RCTYPE_POT", "ObjTsubo", MHCS_AB "ObjTsubo.cpp", "VB_POT_DROP_COLLECTIBLE", true },
    { RCTYPE_REMAINS, "RCTYPE_REMAINS", "DoorWarp1", MHCS_AB "DoorWarp1.cpp", "VB_GIVE_ITEM_FROM_OFFER", true },
    { RCTYPE_SHOP, "RCTYPE_SHOP", "EnGirlA", MHCS_AB "EnGirlA.cpp", "HagsMushroomLineArms", true },
    { RCTYPE_SHOP, "RCTYPE_SHOP", "EnIn", MHCS_AB "EnIn.cpp", "VB_BUY_GORMAN_MILK", true },
    { RCTYPE_SHOP, "RCTYPE_SHOP", "EnTab", MHCS_AB "EnTab.cpp", "VB_GIVE_ITEM_FROM_OFFER", true },
    { RCTYPE_SNOWBALL, "RCTYPE_SNOWBALL", "ObjSnowball", MHCS_AB "ObjSnowball.cpp", "VB_SNOWBALL_DROP_COLLECTIBLE",
      true },
    { RCTYPE_SONG, "RCTYPE_SONG", "EnKnight", MHCS_AB "EnKnight.cpp", "VB_GIVE_ITEM_FROM_KNIGHT", true },
    { RCTYPE_SONG, "RCTYPE_SONG", "SkipLearningSongOfStorms", MHCS_SC "SkipLearningSongOfStorms.cpp",
      "VB_START_CUTSCENE", true },
    { RCTYPE_SONG, "RCTYPE_SONG", "DmStk", MHCS_AB "DmStk.cpp", "DmChar02_UpdateCustom", true },
    { RCTYPE_SONG, "RCTYPE_SONG", "EnMnk", MHCS_AB "EnMnk.cpp", "VB_GIVE_ITEM_FROM_MNK", true },
    { RCTYPE_SONG, "RCTYPE_SONG", "SkipGiantsChamber", MHCS_SC "SkipGiantsChamber.cpp", "handleGiantsCheck", true },
    { RCTYPE_SONG, "RCTYPE_SONG", "EnJg", MHCS_AB "EnJg.cpp", "VB_JG_THINK_YOU_KNOW_LULLABY", true },
    { RCTYPE_SONG, "RCTYPE_SONG", "EnMa4", MHCS_AB "EnMa4.cpp", "VB_GIVE_ITEM_FROM_ROMANI", true },
    { RCTYPE_SONG, "RCTYPE_SONG", "EnTimeTag", MHCS_AB "EnTimeTag.cpp", "ENGRAVING_TEXT_ID", true },
    { RCTYPE_SONG, "RCTYPE_SONG", "OnFileCreate", MHCS_MB "OnFileCreate.cpp", "void Rando::MiscBehavior::OnFileCreate(",
      true },
    { RCTYPE_STRAY_FAIRY, "RCTYPE_STRAY_FAIRY", "EnElforg", MHCS_AB "EnElforg.cpp", "VB_GIVE_ITEM_FROM_ELFORG", true },
    { RCTYPE_TINGLE_SHOP, "RCTYPE_TINGLE_SHOP", "EnBal", MHCS_AB "EnBal.cpp", "VB_TINGLE_GIVE_MAP_UNLOCK", true },
    { RCTYPE_TREE, "RCTYPE_TREE", "ObjTree", MHCS_AB "ObjTree.cpp", "IdentifyTreeAndSpawnItem", true },
    { RCTYPE_WONDER_ITEM, "RCTYPE_WONDER_ITEM", "WonderItems", MHCS_AB "WonderItems.cpp", "spawnReplacementItem",
      false },
    { RCTYPE_WONDER_ITEM, "RCTYPE_WONDER_ITEM", "ObjGrass", MHCS_AB "ObjGrass.cpp", "wonderItemCheckId", false },
};
#undef MHCS_AB
#undef MHCS_MB
#undef MHCS_SC

enum class HostClass { Unknown, Flag, Pot, Actor, GiveDirect, FlagElsewhere };

bool IsGiveDirect(RandoCheckId id) {
    for (const RandoCheckId direct : kGiveDirect) {
        if (direct == id) {
            return true;
        }
    }
    return false;
}

bool IsKnownException(const char* name) {
    for (const char* known : kKnownExceptions) {
        if (known != nullptr && strcmp(known, name) == 0) {
            return true;
        }
    }
    return false;
}

/** True when the flag type is one Rando::MiscBehavior::OnSceneFlagSet is
 *  dispatched with (z_actor.c's four cycle scene flag writers). */
bool IsSceneFlagType(FlagType flagType) {
    return flagType == FLAG_CYCL_SCENE_SWITCH || flagType == FLAG_CYCL_SCENE_CHEST ||
           flagType == FLAG_CYCL_SCENE_CLEARED_ROOM || flagType == FLAG_CYCL_SCENE_COLLECTIBLE;
}

/** True when the flag type is one Rando::MiscBehavior::OnFlagSet is dispatched
 *  with (z_actor.c's week event, horse race, event inf and rando inf writers). */
bool IsPlainFlagType(FlagType flagType) {
    return flagType == FLAG_WEEK_EVENT_REG || flagType == FLAG_WEEK_EVENT_REG_HORSE_RACE ||
           flagType == FLAG_EVENT_INF || flagType == FLAG_RANDO_INF;
}

HostClass Classify(const Rando::StaticData::RandoStaticCheck& row) {
    if (row.randoCheckId == RC_UNKNOWN) {
        return HostClass::Unknown;
    }
    if (row.flagType == FLAG_NONE) {
        return IsGiveDirect(row.randoCheckId) ? HostClass::GiveDirect : HostClass::Actor;
    }
    if (row.randoCheckType == RCTYPE_POT) {
        // IdentifyPot's own lookup: the collectible flag in the pot's scene.
        const bool resolves =
            row.flagType == FLAG_CYCL_SCENE_COLLECTIBLE &&
            Rando::StaticData::GetCheckFromFlag(FLAG_CYCL_SCENE_COLLECTIBLE, row.flag, (s16)row.sceneId).randoCheckId ==
                row.randoCheckId;
        return resolves ? HostClass::Pot : HostClass::FlagElsewhere;
    }
    if (IsSceneFlagType(row.flagType)) {
        return Rando::StaticData::GetCheckFromFlag(row.flagType, row.flag, (s16)row.sceneId).randoCheckId ==
                       row.randoCheckId
                   ? HostClass::Flag
                   : HostClass::FlagElsewhere;
    }
    if (IsPlainFlagType(row.flagType)) {
        return Rando::StaticData::GetCheckFromFlag(row.flagType, row.flag).randoCheckId == row.randoCheckId
                   ? HostClass::Flag
                   : HostClass::FlagElsewhere;
    }
    return HostClass::FlagElsewhere; // a flag type no hook is dispatched with
}

const char* TypeName(RandoCheckType type) {
    switch (type) {
        case RCTYPE_UNKNOWN:
            return "RCTYPE_UNKNOWN";
        case RCTYPE_BARREL:
            return "RCTYPE_BARREL";
        case RCTYPE_CHEST:
            return "RCTYPE_CHEST";
        case RCTYPE_COW:
            return "RCTYPE_COW";
        case RCTYPE_CRATE:
            return "RCTYPE_CRATE";
        case RCTYPE_ENEMY_DROP:
            return "RCTYPE_ENEMY_DROP";
        case RCTYPE_FREESTANDING:
            return "RCTYPE_FREESTANDING";
        case RCTYPE_FROG:
            return "RCTYPE_FROG";
        case RCTYPE_GRASS:
            return "RCTYPE_GRASS";
        case RCTYPE_HEART:
            return "RCTYPE_HEART";
        case RCTYPE_MINIGAME:
            return "RCTYPE_MINIGAME";
        case RCTYPE_NPC:
            return "RCTYPE_NPC";
        case RCTYPE_OWL:
            return "RCTYPE_OWL";
        case RCTYPE_POT:
            return "RCTYPE_POT";
        case RCTYPE_REMAINS:
            return "RCTYPE_REMAINS";
        case RCTYPE_SHOP:
            return "RCTYPE_SHOP";
        case RCTYPE_SKULL_TOKEN:
            return "RCTYPE_SKULL_TOKEN";
        case RCTYPE_SNOWBALL:
            return "RCTYPE_SNOWBALL";
        case RCTYPE_SONG:
            return "RCTYPE_SONG";
        case RCTYPE_STRAY_FAIRY:
            return "RCTYPE_STRAY_FAIRY";
        case RCTYPE_TINGLE_SHOP:
            return "RCTYPE_TINGLE_SHOP";
        case RCTYPE_TREE:
            return "RCTYPE_TREE";
        case RCTYPE_WONDER_ITEM:
            return "RCTYPE_WONDER_ITEM";
        case RCTYPE_BEEHIVE:
            return "RCTYPE_BEEHIVE";
        case RCTYPE_BUTTERFLY:
            return "RCTYPE_BUTTERFLY";
        default:
            return "RCTYPE_?";
    }
}

/** The ACTOR checks, in the table's order. */
const std::vector<RandoCheckId>& ActorChecks() {
    static std::vector<RandoCheckId> sActor;
    if (sActor.empty()) {
        for (const auto& [id, row] : Rando::StaticData::Checks) {
            if (Classify(row) == HostClass::Actor) {
                sActor.push_back(id);
            }
        }
    }
    return sActor;
}

/** Everything the row touches, put back on every exit. */
struct SweepRestore {
    std::unique_ptr<SaveContext> save;
    std::unique_ptr<ComboContext> combo;
    std::vector<GIEvent> queue;
    PlayState* play;
    std::vector<SharedItem> overflow; // ComboContext_Init zeroes the record's overflow segment
    SweepRestore()
        : save(std::make_unique<SaveContext>()), combo(std::make_unique<ComboContext>()), queue(MM_GameEvents_Queue()),
          play(MM_gPlayState),
          overflow(gComboSharedItemOverflow, gComboSharedItemOverflow + RSBS_SHARED_ITEM_OVERFLOW_CAP) {
        memcpy(save.get(), &gSaveContext, sizeof(SaveContext));
        memcpy(combo.get(), &gComboCtx, sizeof(ComboContext));
    }
    ~SweepRestore() {
        Rando::MiscBehavior::CheckQueueReset();
        MM_gPlayState = play;
        // Re-arm the rando registrars under the restored save's own type.
        memcpy(&gSaveContext, save.get(), sizeof(SaveContext));
        Rando::ActorBehavior::OnFileLoad();
        Combo_ClearForeignPlacements();
        Combo_Crossings_Clear();
        Combo_ClearSharedItemOutbox();
        memcpy(&gComboCtx, combo.get(), sizeof(ComboContext));
        memcpy(gComboSharedItemOverflow, overflow.data(), sizeof(SharedItem) * overflow.size());
        MM_GameEvents_Queue() = queue;
    }
};

#define MHCS_ASSERT(cond, msg)                                                                         \
    do {                                                                                               \
        if (!(cond)) {                                                                                 \
            printf("[TEST] FAIL (%s): %s  [%s] (%s:%d)\n", kSweepRow, msg, #cond, __FILE__, __LINE__); \
            return 1;                                                                                  \
        }                                                                                              \
    } while (0)

/** A live rando save (no flash slot, GAMEMODE_NORMAL, human form, every item
 *  slot empty) with no check armed, the actor registrars armed as a rando load
 *  arms them, a live pairing, CheckQueue's latch clear, and no placement,
 *  crossing or outbox record anywhere. */
void SweepArmSave() {
    memset(&gSaveContext, 0, sizeof(SaveContext));
    memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.inventory.items));
    gSaveContext.fileNum = 0xFF;
    gSaveContext.flashSaveAvailable = true;
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    Rando::ActorBehavior::OnFileLoad();
    Rando::MiscBehavior::CheckQueueReset();
    MM_GameEvents_Queue().clear();
    ComboContext_Init();
    Combo_ClearForeignPlacements();
    Combo_Crossings_Clear();
    Combo_ClearSharedItemOutbox();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSettingsHash = 0x16000003u; // a live pairing, so the record is authored (#610)
}

/** After each check: its row zeroed, no placement, crossing, outbox record,
 *  shared record or queued event left (the record is cleared so 710 crossings
 *  never fill the fixed slots and open the overflow segment). */
void SweepClearCheck(RandoCheckId id) {
    memset(&RANDO_SAVE_CHECKS[id], 0, sizeof(RandoSaveCheck));
    memset(gComboCtx.sharedItemsTagged, 0, sizeof(gComboCtx.sharedItemsTagged));
    Combo_ClearForeignPlacements();
    Combo_Crossings_Clear();
    Combo_ClearSharedItemOutbox();
    Rando::MiscBehavior::CheckQueueReset();
    MM_GameEvents_Queue().clear();
}

/** One CheckQueue frame from a clear latch; the events it queued. */
size_t SweepTick() {
    Rando::MiscBehavior::CheckQueueReset();
    MM_GameEvents_Queue().clear();
    Rando::MiscBehavior::CheckQueue();
    return MM_GameEvents_Queue().size();
}

/** The one queued event is the foreign branch's give for `id`: param the check,
 *  the get-item cutscene on, a draw. */
bool SweepQueuedForeignGiveFor(RandoCheckId id) {
    if (MM_GameEvents_Queue().size() != 1) {
        return false;
    }
    const GIEventGiveItem* give = std::get_if<GIEventGiveItem>(&MM_GameEvents_Queue().back());
    return give != nullptr && give->param == (s16)id && give->showGetItemCutscene && give->drawItem != nullptr;
}

/** The real flag hook for a FLAG row, as z_actor.c dispatches it. */
void SweepArmFlag(const Rando::StaticData::RandoStaticCheck& row) {
    if (IsSceneFlagType(row.flagType)) {
        Rando::MiscBehavior::OnSceneFlagSet((s16)row.sceneId, row.flagType, (u32)row.flag);
    } else {
        Rando::MiscBehavior::OnFlagSet(row.flagType, (u32)row.flag);
    }
}

/** The real ShouldActorInit hook of ACTOR_OBJ_TSUBO (IdentifyPot) on `pot`,
 *  placed in the row's scene with its collectible flag in its params; the check
 *  it identified. */
RandoCheckId SweepIdentifyPot(const Rando::StaticData::RandoStaticCheck& row, PlayState* play, ObjTsubo* pot) {
    memset(pot, 0, sizeof(ObjTsubo));
    pot->actor.id = ACTOR_OBJ_TSUBO;
    pot->actor.params = (s16)(((u32)row.flag & 0x7F) << 9); // OBJ_TSUBO_PFE00
    play->sceneId = (s16)row.sceneId;
    play->roomCtx.curRoom.num = 0;
    bool should = true;
    S2H::GameHooks::ExecuteForID<GameInteractor::ShouldActorInit>(ACTOR_OBJ_TSUBO, &pot->actor, &should);
    const RandoCheckId got = Rando::ActorBehavior::GetObjectRandoCheckId(&pot->actor);
    ObjectExtension::GetInstance().Free(&pot->actor);
    return got;
}

/** (c) for one FLAG or POT check; an empty string when it holds the contract,
 *  else what broke. */
std::string SweepDeliverOnce(const Rando::StaticData::RandoStaticCheck& row, HostClass cls, SharedItem item,
                             PlayState* play, ObjTsubo* pot) {
    const RandoCheckId id = row.randoCheckId;
    RandoSaveCheck& check = RANDO_SAVE_CHECKS[id];
    check.randoItemId = RI_JUNK; // the cover a crossing host holds
    check.shuffled = true;
    if (Combo_SetForeignPlacement((uint16_t)id, item) < 0 || !Rando::Foreign::IsForeignCheck(id)) {
        return "the placement store refused the foreign item";
    }

    // The first arm.
    if (cls == HostClass::Pot) {
        Rando::MiscBehavior::OnSceneFlagSet((s16)row.sceneId, FLAG_CYCL_SCENE_COLLECTIBLE, (u32)row.flag);
        if (check.eligible) {
            return "OnSceneFlagSet armed a pot (pots arm themselves in ObjTsubo.cpp)";
        }
        const RandoCheckId identified = SweepIdentifyPot(row, play, pot);
        if (identified != id) {
            return "IdentifyPot identified check " + std::to_string((int)identified) + ", not this pot";
        }
        check.eligible = true; // the pickup's touch (VB_POT_DROP_COLLECTIBLE's CustomItem action)
    } else {
        SweepArmFlag(row);
        if (!check.eligible) {
            return "the flag hook did not arm it";
        }
    }

    // The foreign branch's one event and its give.
    const int before = Combo_CountSharedItems(GAME_OOT, true);
    const size_t first = SweepTick();
    if (first != 1 || !SweepQueuedForeignGiveFor(id)) {
        return "the first arm queued " + std::to_string(first) + " event(s), not the foreign branch's one";
    }
    const bool crossed = Rando::Foreign::GiveForeignCheck(id);
    const int afterGive = Combo_CountSharedItems(GAME_OOT, true);
    if (!crossed || afterGive != before + 1) {
        return "the give recorded " + std::to_string(afterGive - before) + " crossing(s), not one";
    }
    if (!check.obtained || check.eligible) {
        return "the give did not mark the host delivered";
    }

    // A later cycle: OnCycleSave clears cycleObtained, the host is armed again.
    check.cycleObtained = false;
    if (cls == HostClass::Pot) {
        check.eligible = true; // the pickup's touch again
    } else {
        SweepArmFlag(row);
        if (!check.eligible) {
            return "the flag hook did not arm it on a later cycle";
        }
    }
    const size_t again = SweepTick();
    if (again != 0) {
        return "the re-arm of a delivered host queued " + std::to_string(again) + " event(s) (#1605's consume)";
    }
    if (check.eligible) {
        return "the re-arm of a delivered host was left armed";
    }
    if (Combo_CountSharedItems(GAME_OOT, true) != afterGive) {
        return "the re-arm of a delivered host recorded a crossing";
    }
    return std::string();
}

int SweepLegs(SharedItem item, PlayState* play, ObjTsubo* pot) {
    // (a) and (d): the classes and their counts.
    int counts[6] = {};
    std::vector<std::string> elsewhere;
    for (const auto& [id, row] : Rando::StaticData::Checks) {
        const HostClass cls = Classify(row);
        counts[(int)cls]++;
        if (cls == HostClass::FlagElsewhere) {
            elsewhere.push_back(row.name);
        }
    }
    printf("[TEST] %s: %zu rows: RC_UNKNOWN %d (skipped), FLAG %d, POT %d, ACTOR %d, GIVE_DIRECT %d, FLAG_ELSEWHERE "
           "%d\n",
           kSweepRow, Rando::StaticData::Checks.size(), counts[(int)HostClass::Unknown], counts[(int)HostClass::Flag],
           counts[(int)HostClass::Pot], counts[(int)HostClass::Actor], counts[(int)HostClass::GiveDirect],
           counts[(int)HostClass::FlagElsewhere]);
    for (const std::string& name : elsewhere) {
        printf("[TEST] %s: FLAG_ELSEWHERE: %s (its flag maps to another check, or to none, or is never dispatched)\n",
               kSweepRow, name.c_str());
    }
    MHCS_ASSERT(counts[(int)HostClass::Unknown] == kExpectedUnknown, "(d) the RC_UNKNOWN count moved");
    MHCS_ASSERT(counts[(int)HostClass::Flag] == kExpectedFlag,
                "(d) the FLAG count moved: classify the new or changed row, then update the literal");
    MHCS_ASSERT(counts[(int)HostClass::Pot] == kExpectedPot,
                "(d) the POT count moved: classify the new or changed row, then update the literal");
    MHCS_ASSERT(counts[(int)HostClass::Actor] == kExpectedActor,
                "(d) the ACTOR count moved: name its arming site in kArmingSites, then update the literal");
    MHCS_ASSERT(counts[(int)HostClass::GiveDirect] == kExpectedGiveDirect, "(d) the GIVE_DIRECT count moved");
    MHCS_ASSERT(counts[(int)HostClass::FlagElsewhere] == kExpectedFlagElsewhere,
                "(a) a flagged row does not map back to itself through the flag hooks (FLAG_ELSEWHERE)");
    for (const RandoCheckId direct : kGiveDirect) {
        MHCS_ASSERT(Rando::StaticData::Checks.at(direct).randoCheckType == RCTYPE_SHOP &&
                        Rando::StaticData::Checks.at(direct).flagType == FLAG_NONE,
                    "(a) a GIVE_DIRECT row is not a flagless shop row");
    }

    // (b) every ACTOR check's type has a row, and every row's type has a check.
    int unarmed = 0;
    for (const RandoCheckId id : ActorChecks()) {
        const RandoCheckType type = Rando::StaticData::Checks.at(id).randoCheckType;
        bool found = false;
        for (const ArmingSite& site : kArmingSites) {
            found = found || site.type == type;
        }
        if (!found) {
            printf("[TEST] %s: (b) flagless %s (%s) has no arming site in kArmingSites\n", kSweepRow,
                   Rando::StaticData::Checks.at(id).name, TypeName(type));
            unarmed++;
        }
    }
    MHCS_ASSERT(unarmed == 0, "(b) a flagless check's type is in no row of the arming table");
    for (const ArmingSite& site : kArmingSites) {
        bool used = false;
        for (const RandoCheckId id : ActorChecks()) {
            used = used || Rando::StaticData::Checks.at(id).randoCheckType == site.type;
        }
        if (!used) {
            printf("[TEST] %s: (b) stale arming row %s / %s: no ACTOR check has that type\n", kSweepRow, site.typeName,
                   site.actor);
        }
        MHCS_ASSERT(used, "(b) an arming row names a type no ACTOR check has");
        MHCS_ASSERT(strcmp(site.typeName, TypeName(site.type)) == 0, "(b) an arming row's type name is not its type");
    }

    // (c) every FLAG and POT check delivers once and consumes a re-arm.
    int delivered = 0;
    int broken = 0;
    int excepted = 0;
    MM_gPlayState = play;
    for (const auto& [id, row] : Rando::StaticData::Checks) {
        const HostClass cls = Classify(row);
        if (cls != HostClass::Flag && cls != HostClass::Pot) {
            continue;
        }
        const std::string why = SweepDeliverOnce(row, cls, item, play, pot);
        SweepClearCheck(id);
        if (why.empty()) {
            delivered++;
            continue;
        }
        if (IsKnownException(row.name)) {
            excepted++;
            printf("[TEST] %s: (c) known exception %s: %s\n", kSweepRow, row.name, why.c_str());
            continue;
        }
        if (broken < 25) {
            printf("[TEST] %s: (c) %s (%s, %s) breaks the host contract: %s\n", kSweepRow, row.name,
                   cls == HostClass::Pot ? "POT" : "FLAG", TypeName(row.randoCheckType), why.c_str());
        }
        broken++;
    }
    printf("[TEST] %s: (c) %d FLAG and POT checks armed, delivered one crossing and consumed a re-arm silently; %d "
           "broke the contract, %d known exception(s)\n",
           kSweepRow, delivered, broken, excepted);
    MHCS_ASSERT(broken == 0, "(c) a FLAG or POT check broke the host contract (see above)");
    MHCS_ASSERT(delivered + excepted == kExpectedFlag + kExpectedPot, "(c) the sweep skipped a FLAG or POT check");
    for (const char* known : kKnownExceptions) {
        MHCS_ASSERT(known == nullptr || Rando::StaticData::GetCheckIdFromName(known) != RC_UNKNOWN,
                    "a known exception names no check");
    }
    return 0;
}

} // namespace

/** (b) for the C half: arming row `i` (0 when out of range, else 1). */
extern "C" int MM_HostContractSweep_ArmingSiteCount(void) {
    return (int)(sizeof(kArmingSites) / sizeof(kArmingSites[0]));
}

extern "C" int MM_HostContractSweep_ArmingSite(int i, const char** typeName, const char** actor, const char** file,
                                               const char** hook, int* namesEachCheck) {
    if (i < 0 || i >= MM_HostContractSweep_ArmingSiteCount()) {
        return 0;
    }
    *typeName = kArmingSites[i].typeName;
    *actor = kArmingSites[i].actor;
    *file = kArmingSites[i].file;
    *hook = kArmingSites[i].hook;
    *namesEachCheck = kArmingSites[i].namesEachCheck ? 1 : 0;
    return 1;
}

/** (b) for the C half: ACTOR check `i`, its type's name and its own name. */
extern "C" int MM_HostContractSweep_ActorCheckCount(void) {
    return (int)ActorChecks().size();
}

extern "C" int MM_HostContractSweep_ActorCheck(int i, const char** typeName, const char** checkName) {
    if (i < 0 || i >= MM_HostContractSweep_ActorCheckCount()) {
        return 0;
    }
    const Rando::StaticData::RandoStaticCheck& row = Rando::StaticData::Checks.at(ActorChecks()[(size_t)i]);
    *typeName = TypeName(row.randoCheckType);
    *checkName = row.name;
    return 1;
}

/**
 * @param ootOrigin GAME_OOT, as the caller's SharedItem carries it.
 * @param ootItemId an OoT item that CROSSES (not a counted pack or a capacity
 *        tier, which the record credits to the pool instead: #1061, #1120).
 * @return 0 when every leg holds.
 */
extern "C" int MM_HostContractSweep_Run(uint8_t ootOrigin, uint16_t ootItemId) {
    printf("[TEST] %s: every MM check is FLAG, POT, ACTOR or GIVE_DIRECT; every flagless type has an arming site; "
           "every FLAG and POT check holding an OoT item arms, delivers one crossing and consumes a re-arm silently "
           "(#1600 step 3)\n",
           kSweepRow);
    SharedItem item;
    memset(&item, 0, sizeof(item));
    item.originGame = ootOrigin;
    item.id = ootItemId;
    PlayState* play = static_cast<PlayState*>(calloc(1, sizeof(PlayState)));
    ObjTsubo* pot = static_cast<ObjTsubo*>(calloc(1, sizeof(ObjTsubo)));
    int rc = 1;
    if (play == nullptr || pot == nullptr) {
        printf("[TEST] FAIL (%s): could not allocate the play state or the pot\n", kSweepRow);
    } else {
        SweepRestore restore;
        MM_gPlayState = play;
        SweepArmSave();
        rc = SweepLegs(item, play, pot);
        ObjectExtension::GetInstance().Free(&pot->actor);
    }
    free(pot);
    free(play);
    if (rc != 0) {
        return rc;
    }
    printf("[TEST] PASS: %s\n", kSweepRow);
    return 0;
}

#endif
