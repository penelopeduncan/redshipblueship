/**
 * @file oot_host_contract_sweep_test.cpp
 * #1600 step 4 (Ocarina of Time): the host contract, swept over every check of
 * the static location table. CTest row OoTHostContractSweep (label rando: the
 * flag handlers ask OTRGlobals' randomizer context which dungeons are Master
 * Quest), dispatch "oot-host-contract-sweep" in src/common/test_runner.cpp.
 *
 * WHAT IT IS FOR. The plan for #1600 widens which Ocarina of Time checks may
 * host a Majora's Mask item. A check is fit when (1) the port's randomizer
 * already delivers it through the RC queue, (2) nothing names, prices or draws
 * the item before the give, and (3) nothing runs only on the native receive.
 * This row only PREPARES that widening: it proves condition (1) for every check
 * the table can arm, and lists, as literals with their reasons, the checks that
 * break it. No predicate changes its answer, no world moves, no golden changes.
 * A check that breaks the contract is a FINDING: it is listed in a literal,
 * commented list below, and the row fails when the list and the code disagree
 * in either direction.
 *
 * LEG A, THE FLAG TABLES.
 *   - Every check whose collection is a RandomizerInf flag: rcToRandomizerInf
 *     (randomizer.cpp, through Randomizer::GetRandomizerInfFromCheck) gives
 *     exactly that flag, and no two checks share one, or it gives nothing and
 *     the check is in kNotInRandomizerInfMap (a finding, with its cause).
 *   - No other check is in that map.
 *   - Every check with a collection flag is found back from that flag (and its
 *     scene) by the arming handler's own resolver (GetRandomizerCheckFromFlag,
 *     GetRandomizerCheckFromSceneFlag, hook_handlers.cpp), as itself, in every
 *     quest configuration it exists in (all dungeons vanilla, all Master Quest).
 *
 * LEG B, THE DRAIN. With a live pairing and Majora's Mask's Lens of Truth (not
 * a counted item: it writes one outbox row) placed on the check through the
 * crossing store, every check with a flag is armed through the REAL handler its
 * flag's set hook runs (RandomizerOnFlagSetHandler or
 * RandomizerOnSceneFlagSetHandler), which must queue exactly that check and mark
 * it pending; the REAL RC-queue drain (RandomizerOnPlayerUpdateForRCQueueHandler,
 * its foreign branch) then runs once. Exactly one crossing row must hold the
 * Lens, the check must read obtained, its pending bit clear, and OoT's get-item
 * cutscene must hold the show-only slot; arming it again must queue nothing, and
 * no second row may appear. Before each check the 8-slot placement table, the
 * crossing store and the outbox are cleared. With every dungeon vanilla the
 * sweep takes the checks of both quests and of vanilla; with every dungeon
 * Master Quest, the Master Quest checks. kDrainFindings lists the checks that
 * break it (none today). Every global is put back afterwards, the world's
 * placements and check statuses included.
 *
 * Red before: the row did not exist. Every leg reads the real tables and the
 * real resolvers, so a table edit that breaks the contract turns it red.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block (see oot_shared_kokiri_sword_test.cpp).
#include <z64.h>

#include "context.h"
#include "crossing_store.h"
#include "foreign_items.h"
#include "game.h"
#include "shared_items.h"
#include "tests/test_named_items.h"

#include "soh/OTRGlobals.h"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/enhancementTypes.h"
#include "soh/Enhancements/randomizer/randomizer.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/item_location.h"
#include "soh/Enhancements/randomizer/dungeon.h"
#include "soh/Enhancements/randomizer/randomizer_check_tracker.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"

#include <libultraship/bridge/consolevariablebridge.h>
#include <spdlog/spdlog.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

// Enhancements/randomizer/hook_handlers.cpp: the arming handlers, their
// resolvers, and the RC-queue drain (an OnPlayerUpdate hook in play).
RandomizerCheck GetRandomizerCheckFromFlag(int16_t flagType, int16_t flag);
RandomizerCheck GetRandomizerCheckFromSceneFlag(int16_t sceneNum, int16_t flagType, int16_t flag);
void RandomizerOnFlagSetHandler(int16_t flagType, int16_t flag);
void RandomizerOnSceneFlagSetHandler(int16_t sceneNum, int16_t flagType, int16_t flag);
void RandomizerOnPlayerUpdateForRCQueueHandler();

extern "C" {
extern SaveContext gSaveContext;
extern PlayState* OoT_gPlayState;
// hook_handlers.cpp's test bridges: the give slot, the queue the flag hooks
// feed, and the Silver Gauntlets chest's Colossus transition.
void OoT_Rando_TestQueueGive(uint16_t rc, const GetItemEntry* entry);
int OoT_Rando_Foreign_TestQueuedCheck(void);
int OoT_Rando_Foreign_PlaytestQueueCheck(uint16_t rc);
int OoT_Rando_TestTakeQueuedChecks(uint16_t* out, int cap);
int OoT_Rando_TestColossusWarpArmed(int disarm);
// ForeignModelHostOoT.cpp: the show-only entry's build and its give point's take.
int OoT_Rando_Foreign_BuildShowOnlyGetItem(uint16_t rc, GetItemEntry* out);
int OoT_Rando_Foreign_TakeShowOnlyGetItem(const GetItemEntry* entry);
}

namespace {

int sFailures = 0;

#define HCS_CHECK(cond, ...)                                            \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("[TEST] FAIL (oot-host-contract-sweep): ");     \
            std::printf(__VA_ARGS__);                                   \
            std::printf("  [%s] (%s:%d)\n", #cond, __FILE__, __LINE__); \
            sFailures++;                                                \
        }                                                               \
    } while (0)

// ---- the checks, classed by their collection flag --------------------------

enum FlagClass {
    FC_CHEST,
    FC_COLLECTABLE,
    FC_EVENT_CHK_INF,
    FC_GOLD_SKULLTULA,
    FC_INF_TABLE,
    FC_ITEM_GET_INF,
    FC_RANDOMIZER_INF,
    FC_NONE,
    FC_OTHER, // any other SpoilerCollectionCheckType (none today)
    FC_COUNT,
};

const char* const kClassNames[FC_COUNT] = {
    "chest", "collectible", "EventChkInf", "Gold Skulltula", "InfTable", "ItemGetInf", "RandomizerInf", "none", "other",
};

FlagClass ClassOf(const Rando::Location& loc) {
    switch (loc.GetCollectionCheck().type) {
        case SPOILER_CHK_CHEST:
            return FC_CHEST;
        case SPOILER_CHK_COLLECTABLE:
            return FC_COLLECTABLE;
        case SPOILER_CHK_EVENT_CHK_INF:
            return FC_EVENT_CHK_INF;
        case SPOILER_CHK_GOLD_SKULLTULA:
            return FC_GOLD_SKULLTULA;
        case SPOILER_CHK_INF_TABLE:
            return FC_INF_TABLE;
        case SPOILER_CHK_ITEM_GET_INF:
            return FC_ITEM_GET_INF;
        case SPOILER_CHK_RANDOMIZER_INF:
            return FC_RANDOMIZER_INF;
        case SPOILER_CHK_NONE:
            return FC_NONE;
        default:
            return FC_OTHER;
    }
}

/** The location table's entry for `rc`, or nullptr when `rc` defines none. */
const Rando::Location* RealLocation(int rc) {
    if (rc <= (int)RC_UNKNOWN_CHECK || rc >= (int)RC_MAX) {
        return nullptr;
    }
    const Rando::Location* loc = Rando::StaticData::GetLocation((RandomizerCheck)rc);
    return loc != nullptr && loc->GetRandomizerCheck() == (RandomizerCheck)rc ? loc : nullptr;
}

/** Does `loc` exist in the configuration with every dungeon `mq` (LocMatchesQuest)? */
bool InConfig(const Rando::Location& loc, bool mq) {
    return loc.GetQuest() == RCQUEST_BOTH || (loc.GetQuest() == RCQUEST_MQ) == mq;
}

/** Every dungeon vanilla (`mq` false) or Master Quest; GetDungeonFromScene reads it. */
void SetAllDungeons(Rando::Context& ctx, bool mq) {
    for (Rando::DungeonInfo* dungeon : ctx.GetDungeons()->GetDungeonList()) {
        if (dungeon == nullptr) {
            continue;
        }
        if (mq) {
            dungeon->SetMQ();
        } else {
            dungeon->ClearMQ();
        }
    }
}

/** The check the arming handler for `loc`'s flag resolves that flag to. */
RandomizerCheck FindBack(const Rando::Location& loc) {
    const Rando::SpoilerCollectionCheck cc = loc.GetCollectionCheck();
    switch (ClassOf(loc)) {
        case FC_CHEST:
            return GetRandomizerCheckFromSceneFlag(cc.scene, FLAG_SCENE_TREASURE, (int16_t)cc.flag);
        case FC_COLLECTABLE:
            return GetRandomizerCheckFromSceneFlag(cc.scene, FLAG_SCENE_COLLECTIBLE, (int16_t)cc.flag);
        case FC_GOLD_SKULLTULA:
            // En_Si fires FLAG_GS_TOKEN with its whole params (z_en_si.c).
            return GetRandomizerCheckFromFlag(FLAG_GS_TOKEN, (int16_t)loc.GetActorParams());
        case FC_EVENT_CHK_INF:
            return GetRandomizerCheckFromFlag(FLAG_EVENT_CHECK_INF, (int16_t)cc.flag);
        case FC_INF_TABLE:
            return GetRandomizerCheckFromFlag(FLAG_INF_TABLE, (int16_t)cc.flag);
        case FC_ITEM_GET_INF:
            return GetRandomizerCheckFromFlag(FLAG_ITEM_GET_INF, (int16_t)cc.flag);
        case FC_RANDOMIZER_INF:
            return GetRandomizerCheckFromFlag(FLAG_RANDOMIZER_INF, (int16_t)cc.flag);
        default:
            return RC_UNKNOWN_CHECK;
    }
}

// ---- leg A: the flag tables ---------------------------------------------------

/*
 * FINDING (leg A): RandomizerInf checks rcToRandomizerInf does not list.
 * CAUSE: rcToRandomizerInf is not the arming table. It is the actor-identity
 * table the shuffles' actor hooks read (Randomizer::GetRandomizerInfFromCheck:
 * an actor finds its check, then the flag to set). The checks below set their
 * flag without it: freestanding items and fairies from their own location's
 * collection check, the rest from their own hook (the great fairies' rewards,
 * the boss warps, the chest game, Link's Pocket at creation). Their flag still
 * arms them: the flag handler finds every one back from its flag (this leg's
 * find-back half, and leg B's sweep, prove it). So this breaks the contract's
 * letter (the map does not give the flag), not its delivery.
 * Named one by one where a type has few; counted by type where a whole type
 * is absent (kNotInRandomizerInfMapByType).
 */
const RandomizerCheck kNotInRandomizerInfMap[] = {
    RC_LINKS_POCKET,                          // the creation give (StartingItemGive) sets it
    RC_BONGO_BONGO,                           // the blue warp's dungeon-done flag
    RC_TWINROVA,                              // the blue warp's dungeon-done flag
    RC_SONG_FROM_MALON,                       // Malon's song hook
    RC_MARKET_TREASURE_CHEST_GAME_ITEM_1,     // ShuffleTreasureChestGame.cpp, VB_CHEST_SET_TREASURE_FLAG
    RC_MARKET_TREASURE_CHEST_GAME_ITEM_2,     // the same
    RC_MARKET_TREASURE_CHEST_GAME_ITEM_3,     // the same
    RC_MARKET_TREASURE_CHEST_GAME_ITEM_4,     // the same
    RC_MARKET_TREASURE_CHEST_GAME_ITEM_5,     // the same
    RC_MARKET_TREASURE_CHEST_GAME_KEY_1,      // the same
    RC_MARKET_TREASURE_CHEST_GAME_KEY_2,      // the same
    RC_MARKET_TREASURE_CHEST_GAME_KEY_3,      // the same
    RC_MARKET_TREASURE_CHEST_GAME_KEY_4,      // the same
    RC_MARKET_TREASURE_CHEST_GAME_KEY_5,      // the same
    RC_HC_GREAT_FAIRY_REWARD,                 // the great fairy's reward hook
    RC_DMT_TRADE_CLAIM_CHECK,                 // Biggoron's trade hook
    RC_DMT_GREAT_FAIRY_REWARD,                // the great fairy's reward hook
    RC_GC_DARUNIAS_JOY,                       // Darunia's dance hook
    RC_DMC_GREAT_FAIRY_REWARD,                // the great fairy's reward hook
    RC_ZD_KING_ZORA_THAWED,                   // King Zora's thaw hook
    RC_ZD_TRADE_PRESCRIPTION,                 // King Zora's trade hook
    RC_ZF_GREAT_FAIRY_REWARD,                 // the great fairy's reward hook
    RC_LH_HYRULE_LOACH,                       // the fishing pond's loach hook
    RC_TH_FREED_CARPENTERS,                   // the fortress leader's hook
    RC_COLOSSUS_GREAT_FAIRY_REWARD,           // the great fairy's reward hook
    RC_OGC_GREAT_FAIRY_REWARD,                // the great fairy's reward hook
    RC_MARKET_TREASURE_CHEST_GAME_SHOPKEEPER, // ShuffleTreasureChestGame.cpp, VB_TAKARA_MAN_OFFER_GET_ITEM
};
constexpr int kNotInRandomizerInfMapNamed = 27;

struct TypeCount {
    RandomizerCheckType type;
    int count;
};

// The same finding for whole types: every check of these types is absent.
const TypeCount kNotInRandomizerInfMapByType[] = {
    { RCTYPE_FREESTANDING, 201 },   // ShuffleFreestanding.cpp: the item's own collection flag
    { RCTYPE_BEAN_FAIRY, 30 },      // ShuffleFairies.cpp: the same
    { RCTYPE_BUTTERFLY_FAIRY, 20 }, // the same
    { RCTYPE_FOUNTAIN_FAIRY, 72 },  // the same
    { RCTYPE_SONG_FAIRY, 29 },      // the same
    { RCTYPE_STONE_FAIRY, 82 },     // the same
};

// What the map does list: every other RandomizerInf check, with its own flag.
constexpr int kRandomizerInfChecks = 2769;
constexpr int kRandomizerInfInMap = 2308;
constexpr int kRandomizerInfNotInMap = 461; // 27 named + 434 by type

bool Named(const RandomizerCheck* list, size_t n, RandomizerCheck rc) {
    for (size_t i = 0; i < n; i++) {
        if (list[i] == rc) {
            return true;
        }
    }
    return false;
}

void LegFlagTables(Rando::Context& ctx, Randomizer& randomizer) {
    std::vector<RandomizerCheck> owner((size_t)RAND_INF_MAX, RC_UNKNOWN_CHECK);
    int riChecks = 0;
    int inMap = 0;
    int notInMap = 0;
    int namedSeen = 0;
    int byType[sizeof(kNotInRandomizerInfMapByType) / sizeof(kNotInRandomizerInfMapByType[0])] = {};
    int shared = 0;
    int unexpectedAbsent = 0;
    int wrongFlag = 0;
    int nonRandoInfInMap = 0;

    for (int rc = 0; rc < (int)RC_MAX; rc++) {
        const Rando::Location* loc = RealLocation(rc);
        if (loc == nullptr) {
            continue;
        }
        const RandomizerInf mapped = randomizer.GetRandomizerInfFromCheck((RandomizerCheck)rc);
        if (ClassOf(*loc) != FC_RANDOMIZER_INF) {
            if (mapped != RAND_INF_MAX) {
                nonRandoInfInMap++;
                std::printf("[TEST]   A: %d (%s) has no RandomizerInf collection, yet the map gives it flag %d\n", rc,
                            loc->GetName().c_str(), (int)mapped);
            }
            continue;
        }
        riChecks++;
        const uint16_t flag = loc->GetCollectionCheck().flag;
        if (flag >= (uint16_t)RAND_INF_MAX) {
            wrongFlag++;
            std::printf("[TEST]   A: %d (%s) collects RandomizerInf %u, past RAND_INF_MAX\n", rc,
                        loc->GetName().c_str(), (unsigned)flag);
            continue;
        }
        if (owner[flag] != RC_UNKNOWN_CHECK) {
            shared++;
            std::printf("[TEST]   A: RandomizerInf %u is collected by both %d and %d\n", (unsigned)flag,
                        (int)owner[flag], rc);
        }
        owner[flag] = (RandomizerCheck)rc;

        if (mapped == (RandomizerInf)flag) {
            inMap++;
            // The map's reverse lookup is first-key-wins: it names this check
            // only when no lower check maps to the same flag.
            const RandomizerCheck back = randomizer.GetCheckFromRandomizerInf((RandomizerInf)flag);
            if (back != (RandomizerCheck)rc) {
                shared++;
                std::printf("[TEST]   A: the map gives %d flag %u, but that flag maps back to %d\n", rc, (unsigned)flag,
                            (int)back);
            }
        } else if (mapped == RAND_INF_MAX) {
            notInMap++;
            bool listed = false;
            if (Named(kNotInRandomizerInfMap, sizeof(kNotInRandomizerInfMap) / sizeof(kNotInRandomizerInfMap[0]),
                      (RandomizerCheck)rc)) {
                namedSeen++;
                listed = true;
            } else {
                for (size_t t = 0; t < sizeof(byType) / sizeof(byType[0]); t++) {
                    if (kNotInRandomizerInfMapByType[t].type == loc->GetRCType()) {
                        byType[t]++;
                        listed = true;
                    }
                }
            }
            if (!listed) {
                unexpectedAbsent++;
                std::printf("[TEST]   A: %d (%s, type %d) is not in rcToRandomizerInf and not a known finding\n", rc,
                            loc->GetName().c_str(), (int)loc->GetRCType());
            }
            // Its flag is no other check's in the map either.
            const RandomizerCheck back = randomizer.GetCheckFromRandomizerInf((RandomizerInf)flag);
            if (back != RC_UNKNOWN_CHECK) {
                shared++;
                std::printf("[TEST]   A: %d's flag %u is mapped to another check, %d\n", rc, (unsigned)flag, (int)back);
            }
        } else {
            wrongFlag++;
            std::printf("[TEST]   A: the map gives %d (%s) flag %d, not its collection flag %u\n", rc,
                        loc->GetName().c_str(), (int)mapped, (unsigned)flag);
        }
    }

    std::printf("[TEST] A: %d RandomizerInf checks: %d in rcToRandomizerInf with their own flag, %d not in it "
                "(%d named, the rest by type); %d shared, %d wrong, %d unlisted, %d other checks in the map\n",
                riChecks, inMap, notInMap, namedSeen, shared, wrongFlag, unexpectedAbsent, nonRandoInfInMap);
    HCS_CHECK(riChecks == kRandomizerInfChecks, "A: %d RandomizerInf checks, expected %d\n", riChecks,
              kRandomizerInfChecks);
    HCS_CHECK(inMap == kRandomizerInfInMap, "A: %d in the map with their own flag, expected %d\n", inMap,
              kRandomizerInfInMap);
    HCS_CHECK(notInMap == kRandomizerInfNotInMap, "A: %d not in the map, expected %d\n", notInMap,
              kRandomizerInfNotInMap);
    HCS_CHECK(namedSeen == kNotInRandomizerInfMapNamed, "A: %d of the named findings are absent, expected %d\n",
              namedSeen, kNotInRandomizerInfMapNamed);
    for (size_t t = 0; t < sizeof(byType) / sizeof(byType[0]); t++) {
        HCS_CHECK(byType[t] == kNotInRandomizerInfMapByType[t].count, "A: type %d: %d absent, expected %d\n",
                  (int)kNotInRandomizerInfMapByType[t].type, byType[t], kNotInRandomizerInfMapByType[t].count);
    }
    HCS_CHECK(shared == 0, "A: no two checks may share a RandomizerInf flag (%d)\n", shared);
    HCS_CHECK(wrongFlag == 0, "A: the map gives %d checks another flag\n", wrongFlag);
    HCS_CHECK(unexpectedAbsent == 0, "A: %d checks are absent from the map and from the findings\n", unexpectedAbsent);
    HCS_CHECK(nonRandoInfInMap == 0, "A: %d checks without a RandomizerInf collection are in the map\n",
              nonRandoInfInMap);

    // The find-back half: every flag kind, both quest configurations.
    for (int pass = 0; pass < 2; pass++) {
        const bool mq = pass == 1;
        SetAllDungeons(ctx, mq);
        int checked = 0;
        int lost = 0;
        for (int rc = 0; rc < (int)RC_MAX; rc++) {
            const Rando::Location* loc = RealLocation(rc);
            if (loc == nullptr || !InConfig(*loc, mq)) {
                continue;
            }
            const FlagClass fc = ClassOf(*loc);
            if (fc == FC_NONE || fc == FC_OTHER) {
                continue;
            }
            checked++;
            const RandomizerCheck back = FindBack(*loc);
            if (back != (RandomizerCheck)rc) {
                lost++;
                std::printf("[TEST]   A: %s dungeons: %d (%s, %s) is found back as %d\n", mq ? "MQ" : "vanilla", rc,
                            loc->GetName().c_str(), kClassNames[fc], (int)back);
            }
        }
        std::printf("[TEST] A: %s dungeons: %d checks with a flag, %d found back as another check\n",
                    mq ? "Master Quest" : "vanilla", checked, lost);
        HCS_CHECK(lost == 0, "A: %s dungeons: every check is found back from its flag as itself (%d are not)\n",
                  mq ? "MQ" : "vanilla", lost);
    }
}

// ---- leg B: the drain ---------------------------------------------------------

constexpr uint32_t kMasterSeed = 0x1600C0DEu;
constexpr uint32_t kSettingsHash = 0x16000004u;

/** A hook type's registry set aside for a scope (oot_check_receive_effects_test.cpp). */
template <typename H> struct HooksAside {
    decltype(GameInteractor::RegisteredGameHooks<H>::functions) functions;
    decltype(GameInteractor::RegisteredGameHooks<H>::functionsForFilter) filters;
    HooksAside() {
        functions.swap(GameInteractor::RegisteredGameHooks<H>::functions);
        filters.swap(GameInteractor::RegisteredGameHooks<H>::functionsForFilter);
    }
    ~HooksAside() {
        functions.swap(GameInteractor::RegisteredGameHooks<H>::functions);
        filters.swap(GameInteractor::RegisteredGameHooks<H>::functionsForFilter);
    }
};

/** An integer CVar set aside for a scope: put back as it was, or cleared. */
struct CVarAside {
    const char* key;
    bool existed;
    int32_t value;
    explicit CVarAside(const char* key_) : key(key_), existed(CVarExists(key_)), value(CVarGetInteger(key_, 0)) {
    }
    ~CVarAside() {
        if (existed) {
            CVarSetInteger(key, value);
        } else {
            CVarClear(key);
        }
    }
};

/** Set `loc`'s collection flag as play does: the flag's set hook runs its handler. */
void Arm(const Rando::Location& loc) {
    const Rando::SpoilerCollectionCheck cc = loc.GetCollectionCheck();
    switch (ClassOf(loc)) {
        case FC_CHEST:
            RandomizerOnSceneFlagSetHandler(cc.scene, FLAG_SCENE_TREASURE, (int16_t)cc.flag);
            break;
        case FC_COLLECTABLE:
            RandomizerOnSceneFlagSetHandler(cc.scene, FLAG_SCENE_COLLECTIBLE, (int16_t)cc.flag);
            break;
        case FC_GOLD_SKULLTULA:
            RandomizerOnFlagSetHandler(FLAG_GS_TOKEN, (int16_t)loc.GetActorParams());
            break;
        case FC_EVENT_CHK_INF:
            RandomizerOnFlagSetHandler(FLAG_EVENT_CHECK_INF, (int16_t)cc.flag);
            break;
        case FC_INF_TABLE:
            RandomizerOnFlagSetHandler(FLAG_INF_TABLE, (int16_t)cc.flag);
            break;
        case FC_ITEM_GET_INF:
            RandomizerOnFlagSetHandler(FLAG_ITEM_GET_INF, (int16_t)cc.flag);
            break;
        case FC_RANDOMIZER_INF:
            RandomizerOnFlagSetHandler(FLAG_RANDOMIZER_INF, (int16_t)cc.flag);
            break;
        default:
            break;
    }
}

/** Outbox rows holding `item`; *occupied: every occupied row. */
int RowsHolding(const SharedItem& item, int* occupied) {
    int n = 0;
    int used = 0;
    for (int i = 0; i < (int)RSBS_SHARED_ITEM_LOGICAL_CAP; i++) {
        const SharedItem* row = Combo_SharedItemSlot(i);
        if (row == nullptr || row->originGame == (uint8_t)GAME_NONE) {
            continue;
        }
        used++;
        if (row->originGame == item.originGame && row->id == item.id) {
            n++;
        }
    }
    if (occupied != nullptr) {
        *occupied = used;
    }
    return n;
}

/** The paired file with nothing recorded, and `rc` hosting `item` (crossing row 0). */
bool Host(RandomizerCheck rc, const SharedItem& item, const ComboContext& paired) {
    std::memcpy(&gComboCtx, &paired, sizeof(ComboContext));
    std::memset(gComboSharedItemOverflow, 0, sizeof(gComboSharedItemOverflow));
    Combo_ClearSharedItemOutbox();
    Combo_ClearForeignPlacementsOoT();
    Combo_Crossings_Clear();
    ComboCrossing row;
    row.hostCheck = (uint16_t)rc;
    row.itemClass = 0;
    row.item = item;
    return Combo_Crossings_Replace(&row, 1, nullptr, 0) == 1;
}

/*
 * FINDINGS (leg B): checks with a flag that the drain does not deliver as the
 * contract says. None today: every one is queued by its own flag, recorded
 * once by the foreign branch, and never again. RC_UNKNOWN_CHECK ends the list.
 */
const RandomizerCheck kDrainFindings[] = { RC_UNKNOWN_CHECK };

/** One check through the contract; false and `why` when it breaks it. */
bool SweepOne(Rando::Context& ctx, const Rando::Location& loc, const SharedItem& item, const ComboContext& paired,
              char* why, size_t whyCap) {
    const RandomizerCheck rc = loc.GetRandomizerCheck();
    if (!Host(rc, item, paired)) {
        std::snprintf(why, whyCap, "the crossing store refused the row");
        return false;
    }
    Rando::ItemLocation* il = ctx.GetItemLocation(rc);
    il->SetCheckStatus(RCSHOW_UNCHECKED);

    // Armed: its own flag queues exactly it, and it is pending.
    Arm(loc);
    uint16_t queued[4] = {};
    const int armed = OoT_Rando_TestTakeQueuedChecks(queued, 4);
    const bool pendingArmed = Combo_CrossingPendingOoT_Test((uint16_t)rc);
    if (armed != 1 || queued[0] != (uint16_t)rc || !pendingArmed) {
        std::snprintf(why, whyCap, "armed: %d queued (first %u), pending %d", armed, (unsigned)queued[0],
                      pendingArmed ? 1 : 0);
        return false;
    }

    // The drain, once.
    (void)OoT_Rando_Foreign_PlaytestQueueCheck((uint16_t)rc);
    RandomizerOnPlayerUpdateForRCQueueHandler();
    int occupied = 0;
    const int rows = RowsHolding(item, &occupied);
    const bool obtained = il->HasObtained();
    const bool pendingAfter = Combo_CrossingPendingOoT_Test((uint16_t)rc);
    const int slot = OoT_Rando_Foreign_TestQueuedCheck();
    const int left = OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    OoT_Rando_TestQueueGive(0, nullptr); // the give point frees the slot in play
    if (rows != 1 || occupied != 1 || !obtained || pendingAfter || slot != (int)rc || left != 0) {
        std::snprintf(why, whyCap,
                      "drained: %d rows hold the item (%d occupied), obtained %d, pending %d, slot %d, %d "
                      "left queued",
                      rows, occupied, obtained ? 1 : 0, pendingAfter ? 1 : 0, slot, left);
        return false;
    }

    // Armed again: nothing is queued, and no second row appears.
    Arm(loc);
    const int again = OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    const int rowsAgain = RowsHolding(item, &occupied);
    if (again != 0 || rowsAgain != 1 || occupied != 1) {
        std::snprintf(why, whyCap, "armed again: %d queued, %d rows hold the item (%d occupied)", again, rowsAgain,
                      occupied);
        return false;
    }
    return true;
}

struct SweepResult {
    int checks[2][FC_COUNT] = {}; // [0] every dungeon vanilla, [1] every dungeon Master Quest
    std::vector<RandomizerCheck> failed;
};

void LegDrain(Rando::Context& ctx, const SharedItem& item, const ComboContext& paired, SweepResult* out) {
    int printed = 0;
    for (int pass = 0; pass < 2; pass++) {
        const bool mq = pass == 1;
        SetAllDungeons(ctx, mq);
        for (int rc = 0; rc < (int)RC_MAX; rc++) {
            const Rando::Location* loc = RealLocation(rc);
            if (loc == nullptr || (mq ? loc->GetQuest() != RCQUEST_MQ : loc->GetQuest() == RCQUEST_MQ)) {
                continue;
            }
            const FlagClass fc = ClassOf(*loc);
            if (fc == FC_NONE || fc == FC_OTHER) {
                continue;
            }
            char why[256] = {};
            const bool ok = SweepOne(ctx, *loc, item, paired, why, sizeof(why));
            out->checks[pass][fc]++;
            if (!ok) {
                out->failed.push_back((RandomizerCheck)rc);
                if (printed++ < 25) {
                    std::printf("[TEST]   B: %s dungeons: %d (%s, %s): %s\n", mq ? "MQ" : "vanilla", rc,
                                loc->GetName().c_str(), kClassNames[fc], why);
                }
            }
        }
    }
    std::vector<RandomizerCheck> expected;
    for (RandomizerCheck rc : kDrainFindings) {
        if (rc != RC_UNKNOWN_CHECK) {
            expected.push_back(rc);
        }
    }
    std::sort(expected.begin(), expected.end());
    std::sort(out->failed.begin(), out->failed.end());
    int swept = 0;
    for (int pass = 0; pass < 2; pass++) {
        for (int fc = 0; fc < FC_COUNT; fc++) {
            swept += out->checks[pass][fc];
        }
    }
    std::printf("[TEST] B: %d checks through the drain, %zu break the contract (%zu listed findings)\n", swept,
                out->failed.size(), expected.size());
    HCS_CHECK(swept > 0, "B: the sweep reached no check\n");
    HCS_CHECK(out->failed == expected,
              "B: the checks that break the drain contract (%zu) are not exactly kDrainFindings (%zu)\n",
              out->failed.size(), expected.size());
}

// ---- the world, set aside and put back ---------------------------------------

// The options the legs set, and the world's placements and statuses.
const RandomizerSettingKey kTouched[] = {
    RSK_SHUFFLE_TOKENS,      // tokens off marks a token collected and queues nothing
    RSK_SHUFFLE_ADULT_TRADE, // on, two trade flags consume an item through the play state
    RSK_SHUFFLE_MERCHANTS,   // the bean salesman's leg
    RSK_SKIP_PLANTING_BEANS, // on, his native give calls OoT_Item_Give
};
constexpr int kTouchedCount = (int)(sizeof(kTouched) / sizeof(kTouched[0]));

struct WorldAside {
    std::vector<bool> mq;
    uint8_t options[kTouchedCount] = {};
    std::vector<Rando::ItemLocation> locations;
    explicit WorldAside(Rando::Context& ctx) {
        for (Rando::DungeonInfo* dungeon : ctx.GetDungeons()->GetDungeonList()) {
            mq.push_back(dungeon != nullptr && dungeon->IsMQ());
        }
        for (int i = 0; i < kTouchedCount; i++) {
            options[i] = ctx.GetOption(kTouched[i]).Get();
        }
        locations.reserve((size_t)RC_MAX);
        for (size_t rc = 0; rc < (size_t)RC_MAX; rc++) {
            locations.push_back(*ctx.GetItemLocation(rc));
        }
    }
    void Restore(Rando::Context& ctx) const {
        for (int i = 0; i < kTouchedCount; i++) {
            ctx.GetOption(kTouched[i]).Set(options[i]);
        }
        // Copied back whole: SetCheckStatus would dispatch a hook, SetPlacedItem
        // would reprice.
        for (size_t rc = 0; rc < (size_t)RC_MAX; rc++) {
            *ctx.GetItemLocation(rc) = locations[rc];
        }
        size_t i = 0;
        for (Rando::DungeonInfo* dungeon : ctx.GetDungeons()->GetDungeonList()) {
            if (dungeon != nullptr) {
                if (mq[i]) {
                    dungeon->SetMQ();
                } else {
                    dungeon->ClearMQ();
                }
            }
            i++;
        }
    }
};

} // namespace

extern "C" int OoT_HostContractSweep_Run(void) {
    std::printf("[TEST] oot-host-contract-sweep: every Ocarina of Time check is armed by its own flag and delivered "
                "through the RC queue once, or is a listed exception (#1600 step 4)\n");
    sFailures = 0;
    if (OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext == nullptr ||
        OTRGlobals::Instance->gRandomizer == nullptr) {
        std::printf("[TEST] FAIL (oot-host-contract-sweep): needs OTRGlobals' randomizer and its context\n");
        return 1;
    }
    Rando::Context& ctx = *OTRGlobals::Instance->gRandoContext;
    if (Rando::Context::GetInstance().get() != &ctx) {
        std::printf("[TEST] FAIL (oot-host-contract-sweep): Rando::Context::GetInstance() is not OTRGlobals' context, "
                    "so the handlers and this row would read different worlds\n");
        return 1;
    }
    const WorldAside world(ctx);

    LegFlagTables(ctx, *OTRGlobals::Instance->gRandomizer);

    SharedItem lens = {};
    if (!TestNamedItem((uint8_t)GAME_MM, "Lens of Truth", &lens)) {
        std::printf("[TEST] FAIL (oot-host-contract-sweep): MM's Lens of Truth has no id\n");
        world.Restore(ctx);
        return 1;
    }

    // Everything the drain legs write, set aside.
    auto saveBefore = std::make_unique<SaveContext>();
    std::memcpy(saveBefore.get(), &gSaveContext, sizeof(SaveContext));
    auto comboBefore = std::make_unique<ComboContext>();
    std::memcpy(comboBefore.get(), &gComboCtx, sizeof(ComboContext));
    std::vector<SharedItem> overflowBefore(gComboSharedItemOverflow,
                                           gComboSharedItemOverflow + RSBS_SHARED_ITEM_OVERFLOW_CAP);
    const bool crossingsFrozen = Combo_Crossings_IsFrozen();
    std::vector<ComboCrossing> ootRows((size_t)Combo_Crossings_Count(GAME_OOT));
    std::vector<ComboCrossing> mmRows((size_t)Combo_Crossings_Count(GAME_MM));
    for (size_t i = 0; i < ootRows.size(); i++) {
        (void)Combo_Crossings_At(GAME_OOT, (int)i, &ootRows[i]);
    }
    for (size_t i = 0; i < mmRows.size(); i++) {
        (void)Combo_Crossings_At(GAME_MM, (int)i, &mmRows[i]);
    }
    PlayState* const playBefore = OoT_gPlayState;
    const GameId gameBefore = Context_GetCurrentGame();
    const spdlog::level::level_enum logBefore = spdlog::default_logger()->level();
    (void)OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    const int slotBefore = OoT_Rando_Foreign_TestQueuedCheck();

    {
        // The drain logs every queued check at info level: thousands of lines.
        spdlog::default_logger()->set_level(spdlog::level::warn);
        Context_SetCurrentGame(GAME_OOT);
        HooksAside<GameInteractor::OnFlagSet> flagSet;
        HooksAside<GameInteractor::OnFlagUnset> flagUnset;
        HooksAside<GameInteractor::OnSceneFlagSet> sceneFlagSet;
        HooksAside<GameInteractor::OnSceneFlagUnset> sceneFlagUnset;
        HooksAside<GameInteractor::OnRandoSetCheckStatus> checkStatus;
        HooksAside<GameInteractor::OnPlayerUpdate> playerUpdate;
        HooksAside<GameInteractor::OnItemReceive> itemReceive;
        // An MM item is a major item: "skip junk" keeps its cutscene, so the drain
        // queues the show-only entry (the shipped default).
        CVarAside skipGetItem(CVAR_RANDOMIZER_ENHANCEMENT("TimeSavers.SkipGetItemAnimation"));
        CVarSetInteger(skipGetItem.key, SGIA_JUNK);

        // A live PlayState whose only actor is a Player standing still
        // (oot_log_noise_test.cpp): the drain reads GET_PLAYER and its state flags.
        std::unique_ptr<uint8_t[]> playBytes(new uint8_t[sizeof(PlayState)]());
        std::unique_ptr<uint8_t[]> playerBytes(new uint8_t[sizeof(Player)]());
        PlayState* play = reinterpret_cast<PlayState*>(playBytes.get());
        Player* player = reinterpret_cast<Player*>(playerBytes.get());
        player->actor.id = ACTOR_PLAYER;
        player->actor.category = ACTORCAT_PLAYER;
        play->actorCtx.actorLists[ACTORCAT_PLAYER].head = &player->actor;
        play->actorCtx.actorLists[ACTORCAT_PLAYER].length = 1;
        OoT_gPlayState = play;

        // A randomizer file in the cross-game session's sentinel slot (0xFF:
        // SaveManager::SaveSection writes nothing for it).
        std::memset(&gSaveContext, 0, sizeof(SaveContext));
        gSaveContext.fileNum = 0xFF;
        gSaveContext.gameMode = GAMEMODE_NORMAL;
        gSaveContext.ship.quest.id = QUEST_RANDOMIZER;

        // The options the handlers read, and every check holding OoT's junk cover
        // (a crossing host does, ComboLogicEngineOoT.cpp; RG_NONE queues nothing).
        ctx.GetOption(RSK_SHUFFLE_TOKENS).Set(RO_TOKENSANITY_ALL);
        ctx.GetOption(RSK_SHUFFLE_ADULT_TRADE).Set(RO_GENERIC_OFF);
        ctx.GetOption(RSK_SKIP_PLANTING_BEANS).Set(RO_GENERIC_OFF);
        for (int rc = 0; rc < (int)RC_MAX; rc++) {
            if (RealLocation(rc) != nullptr) {
                ctx.GetItemLocation((RandomizerCheck)rc)->SetPlacedItem(RG_BLUE_RUPEE);
                ctx.GetItemLocation((RandomizerCheck)rc)->SetCheckStatus(RCSHOW_UNCHECKED);
            }
        }

        // The paired file, nothing recorded yet.
        ComboContext_Init();
        gComboCtx.sourceIsRando = true;
        gComboCtx.sharedRandoSeed = kMasterSeed;
        gComboCtx.sharedRandoSettingsHash = kSettingsHash;
        auto paired = std::make_unique<ComboContext>();
        std::memcpy(paired.get(), &gComboCtx, sizeof(ComboContext));

        SweepResult sweep;
        LegDrain(ctx, lens, *paired, &sweep);

        // The show-only entry the last check armed is spent, as its give point
        // would spend it, so no armed entry outlives the row (the slot is free,
        // so the take releases nothing).
        GetItemEntry spent;
        if (Host(RC_KF_KOKIRI_SWORD_CHEST, lens, *paired) &&
            OoT_Rando_Foreign_BuildShowOnlyGetItem((uint16_t)RC_KF_KOKIRI_SWORD_CHEST, &spent) == 1) {
            (void)OoT_Rando_Foreign_TakeShowOnlyGetItem(&spent);
        }

        (void)OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
        OoT_Rando_TestQueueGive(0, nullptr);
        (void)OoT_Rando_TestColossusWarpArmed(1);
        OoT_Rando_Foreign_ClearHolds();
        OoT_gPlayState = playBefore;
    }

    // Everything back.
    Combo_Crossings_Clear();
    if (crossingsFrozen) {
        (void)Combo_Crossings_Replace(ootRows.data(), (int)ootRows.size(), mmRows.data(), (int)mmRows.size());
    }
    std::memcpy(&gComboCtx, comboBefore.get(), sizeof(ComboContext));
    std::copy(overflowBefore.begin(), overflowBefore.end(), gComboSharedItemOverflow);
    Combo_ClearSharedItemOutbox();
    std::memcpy(&gSaveContext, saveBefore.get(), sizeof(SaveContext));
    Context_SetCurrentGame(gameBefore);
    spdlog::default_logger()->set_level(logBefore);
    world.Restore(ctx);
    CheckTracker::RecalculateAllAreaTotals();
    HCS_CHECK(slotBefore == (int)RC_UNKNOWN_CHECK, "the give slot was occupied before the row (%d)\n", slotBefore);
    if (sFailures != 0) {
        std::printf("[TEST] FAIL (oot-host-contract-sweep): %d failure(s)\n", sFailures);
        return 1;
    }
    std::printf("[TEST] PASS: oot-host-contract-sweep\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
