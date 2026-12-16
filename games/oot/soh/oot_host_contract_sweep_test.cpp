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
 * placements and check statuses included, except five that are RESET to their
 * shipping state rather than restored (no reader exists to save them; the row
 * runs in its own process and is skipped by --test all): the staged RAM outbox
 * (Combo_ClearSharedItemOutbox), Notification's record-for-test switch (left
 * off) and its notification list (cleared), StartingItemGive's log count
 * (Randomizer_TestResetStartingGiveLog), the drain's ice-trap scale, and the
 * crossing store's write generation.
 *
 * LEG C, THE KNOWN EXCEPTIONS. Each is a literal below with its reason, and the
 * reason is proved where a ROM-free row can:
 *   - the four checks whose native give needs the get-item textbox closed: with
 *     every get-item animation skipped, the drain still queues OoT's show-only
 *     cutscene for each (no toast), where a control chest gets the toast; the
 *     cutscene's give point takes the entry once;
 *   - the five creation-time gives: StartingItemGive (savefile.cpp) marks the
 *     check given with no crossing, and the drain never records an obtained
 *     host, so an MM item there would be lost (and StartingItemGive's body has
 *     no crossing branch, read from source);
 *   - the chest-game room and shopkeeper: the host predicate refuses all eleven
 *     (the room chests drain once in leg B, so their refusal is the predicate's
 *     choice, pinned by OoTChestSilverPaired, not a broken contract), and the
 *     shopkeeper's give marks his check collected before it sets his flag, so
 *     the flag handler queues nothing (live, and read from source);
 *   - the unshuffled bean salesman: his give is native and sets no RandomizerInf
 *     (the real VB hook, and read from source), so nothing ever arms his check;
 *   - the pond fish: the host predicate refuses all of them, and the pond only
 *     advances on a native receive (fishsanity.cpp's OnItemReceive hook), which
 *     a show-only give never dispatches (live, with a probe hook, and read from
 *     source).
 *
 * LEG D, THE COUNTS. Literal counts per flag class: the table's checks with
 * every dungeon vanilla and with every dungeon Master Quest, the checks leg B
 * drove through the drain in each, the table's total, and the checks no flag
 * arms (by type), so a check added, removed or reclassed upstream turns the
 * row red until someone looks at it.
 *
 * TIMING (E). Leg B times every check; the row prints one summary line per
 * flag class (checks, failures, milliseconds) and the whole row's time. Its
 * run time is UNMEASURED until the first gate run: the budget is well under
 * 60 s (TIMEOUT 300 is only a ceiling); replace this with the measured Release
 * and Debug times once the row has run.
 *
 * Red before: the row did not exist. Every leg reads the real tables and the
 * real resolvers, so a table edit that breaks the contract turns it red.
 *
 * ROW OoTHostReasons (#1600 step 6, dispatch "oot-host-reasons", same bring-up)
 * lives at the end of this file: the host predicate's reason table, checked
 * against the predicate as it was before step 6 and against this row's
 * exception lists.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block (see oot_shared_kokiri_sword_test.cpp).
#include <z64.h>

#include "combo_song_pool.h"
#include "context.h"
#include "crossing_store.h"
#include "foreign_items.h"
#include "game.h"
#include "notification_bridge.h"
#include "shared_items.h"
#include "tests/test_named_items.h"

#include "SaveManager.h"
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
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

// Enhancements/randomizer/hook_handlers.cpp: the arming handlers, their
// resolvers, and the RC-queue drain (an OnPlayerUpdate hook in play).
RandomizerCheck GetRandomizerCheckFromFlag(int16_t flagType, int16_t flag);
RandomizerCheck GetRandomizerCheckFromSceneFlag(int16_t sceneNum, int16_t flagType, int16_t flag);
void RandomizerOnFlagSetHandler(int16_t flagType, int16_t flag);
void RandomizerOnSceneFlagSetHandler(int16_t sceneNum, int16_t flagType, int16_t flag);
void RandomizerOnPlayerUpdateForRCQueueHandler();

// savefile.cpp: a creation-time give.
void StartingItemGive(GetItemEntry getItemEntry, RandomizerCheck randomizerCheck);

extern "C" {
extern SaveContext gSaveContext;
extern PlayState* OoT_gPlayState;
// The host predicate (ComboLogicEngineOoT.cpp), the merchants' sale gates
// (hook_handlers.cpp) and the creation gives' log (savefile.cpp).
int OoT_ComboLogic_TestHostAcceptsForeign(uint16_t rc);
int OoT_Rando_Foreign_TestMerchantSells(uint16_t rc);
void Randomizer_TestResetStartingGiveLog(void);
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
void HcsArm(const Rando::Location& loc) {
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
int HcsRowsHolding(const SharedItem& item, int* occupied) {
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

/**
 * Will the drain take its foreign branch for `rc`? Only then may it run here:
 * its native fall-through can drop a collectible into the play state, whose
 * actor buffers this row does not build. The branch records whenever the check
 * hosts an MM item, the pairing is live and the outbox has a row
 * (OoT_Rando_Foreign_HoldPickup, Combo_RecordSharedItemCrossing's one refusal).
 */
bool ForeignBranchCertain(RandomizerCheck rc) {
    return Combo_GetForeignPlacementForOoTCheck((uint16_t)rc) != nullptr && Combo_ForeignPairingActive() &&
           Combo_SharedItemCrossingHasRoom();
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
    HcsArm(loc);
    uint16_t queued[4] = {};
    const int armed = OoT_Rando_TestTakeQueuedChecks(queued, 4);
    const bool pendingArmed = Combo_CrossingPendingOoT_Test((uint16_t)rc);
    if (armed != 1 || queued[0] != (uint16_t)rc || !pendingArmed) {
        std::snprintf(why, whyCap, "armed: %d queued (first %u), pending %d", armed, (unsigned)queued[0],
                      pendingArmed ? 1 : 0);
        return false;
    }

    // The drain, once.
    if (!ForeignBranchCertain(rc)) {
        std::snprintf(why, whyCap, "the drain would not take its foreign branch");
        return false;
    }
    (void)OoT_Rando_Foreign_PlaytestQueueCheck((uint16_t)rc);
    RandomizerOnPlayerUpdateForRCQueueHandler();
    int occupied = 0;
    const int rows = HcsRowsHolding(item, &occupied);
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
    HcsArm(loc);
    const int again = OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    const int rowsAgain = HcsRowsHolding(item, &occupied);
    if (again != 0 || rowsAgain != 1 || occupied != 1) {
        std::snprintf(why, whyCap, "armed again: %d queued, %d rows hold the item (%d occupied)", again, rowsAgain,
                      occupied);
        return false;
    }
    return true;
}

struct SweepResult {
    int checks[2][FC_COUNT] = {}; // [0] every dungeon vanilla, [1] every dungeon Master Quest
    int failures[FC_COUNT] = {};
    double ms[FC_COUNT] = {};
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
            const auto start = std::chrono::steady_clock::now();
            const bool ok = SweepOne(ctx, *loc, item, paired, why, sizeof(why));
            out->ms[fc] += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            out->checks[pass][fc]++;
            if (!ok) {
                out->failures[fc]++;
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
    double ms = 0.0;
    for (int fc = 0; fc < FC_COUNT; fc++) {
        const int n = out->checks[0][fc] + out->checks[1][fc];
        swept += n;
        ms += out->ms[fc];
        if (n > 0) {
            std::printf("[TEST] E: %-14s %4d checks (vanilla %4d, Master Quest %4d), %d failures, %8.1f ms (%.1f us "
                        "each)\n",
                        kClassNames[fc], n, out->checks[0][fc], out->checks[1][fc], out->failures[fc], out->ms[fc],
                        1000.0 * out->ms[fc] / n);
        }
    }
    std::printf("[TEST] E: the drain sweep: %d checks in %.1f ms\n", swept, ms);
    std::printf("[TEST] B: %d checks through the drain, %zu break the contract (%zu listed findings)\n", swept,
                out->failed.size(), expected.size());
    HCS_CHECK(swept > 0, "B: the sweep reached no check\n");
    HCS_CHECK(out->failed == expected,
              "B: the checks that break the drain contract (%zu) are not exactly kDrainFindings (%zu)\n",
              out->failed.size(), expected.size());
}

// ---- leg D: the counts ----------------------------------------------------------

// The table's checks per flag class (FlagClass order: chest, collectible,
// EventChkInf, Gold Skulltula, InfTable, ItemGetInf, RandomizerInf, none,
// other), [0] every dungeon vanilla, [1] every dungeon Master Quest.
const int kPerConfig[2][FC_COUNT] = {
    { 169, 35, 37, 100, 4, 19, 1965, 60, 0 }, // 2389 checks
    { 159, 38, 37, 100, 4, 19, 2266, 60, 0 }, // 2683 checks
};
// Leg B's drive: [0] the checks of both quests and of vanilla, every dungeon
// vanilla; [1] the Master Quest checks, every dungeon Master Quest. 3310 in all.
const int kSwept[2][FC_COUNT] = {
    { 169, 35, 37, 100, 4, 19, 1965, 0, 0 }, // 2329
    { 126, 7, 0, 44, 0, 0, 804, 0, 0 },      // 981
};
constexpr int kTableChecks = 3371; // every quest
constexpr int kSweptChecks = 3310;
// The checks no flag arms (SPOILER_CHK_NONE), by type: 61.
const TypeCount kUnarmed[] = {
    { RCTYPE_GOSSIP_STONE, 40 },  // hints, not items
    { RCTYPE_STATIC_HINT, 19 },   // the same (two are one Master Quest and one vanilla Sheik hint)
    { RCTYPE_DUNGEON_REWARD, 1 }, // RC_GANON: the end of the game
    { RCTYPE_STANDARD, 1 },       // RC_TRIFORCE_COMPLETED: the triforce hunt's goal
};

void LegCounts(const SweepResult& sweep) {
    int perConfig[2][FC_COUNT] = {};
    int total = 0;
    int unarmed[sizeof(kUnarmed) / sizeof(kUnarmed[0])] = {};
    int unarmedOther = 0;
    int none = 0;
    for (int rc = 0; rc < (int)RC_MAX; rc++) {
        const Rando::Location* loc = RealLocation(rc);
        if (loc == nullptr) {
            continue;
        }
        total++;
        const FlagClass fc = ClassOf(*loc);
        for (int pass = 0; pass < 2; pass++) {
            if (InConfig(*loc, pass == 1)) {
                perConfig[pass][fc]++;
            }
        }
        if (fc == FC_NONE) {
            none++;
            bool listed = false;
            for (size_t t = 0; t < sizeof(kUnarmed) / sizeof(kUnarmed[0]); t++) {
                if (kUnarmed[t].type == loc->GetRCType()) {
                    unarmed[t]++;
                    listed = true;
                }
            }
            unarmedOther += listed ? 0 : 1;
        }
    }
    int swept = 0;
    for (int fc = 0; fc < FC_COUNT; fc++) {
        std::printf("[TEST] D: %-14s vanilla %4d (swept %4d), Master Quest %4d (swept %4d)\n", kClassNames[fc],
                    perConfig[0][fc], sweep.checks[0][fc], perConfig[1][fc], sweep.checks[1][fc]);
        for (int pass = 0; pass < 2; pass++) {
            swept += sweep.checks[pass][fc];
            HCS_CHECK(perConfig[pass][fc] == kPerConfig[pass][fc], "D: %s dungeons, %s: %d checks, expected %d\n",
                      pass == 1 ? "MQ" : "vanilla", kClassNames[fc], perConfig[pass][fc], kPerConfig[pass][fc]);
            HCS_CHECK(sweep.checks[pass][fc] == kSwept[pass][fc], "D: %s pass, %s: %d swept, expected %d\n",
                      pass == 1 ? "MQ" : "vanilla", kClassNames[fc], sweep.checks[pass][fc], kSwept[pass][fc]);
        }
    }
    std::printf("[TEST] D: %d checks in the table, %d driven through the drain, %d armed by no flag\n", total, swept,
                none);
    HCS_CHECK(total == kTableChecks, "D: %d checks in the table, expected %d\n", total, kTableChecks);
    HCS_CHECK(swept == kSweptChecks, "D: %d checks swept, expected %d\n", swept, kSweptChecks);
    for (size_t t = 0; t < sizeof(kUnarmed) / sizeof(kUnarmed[0]); t++) {
        HCS_CHECK(unarmed[t] == kUnarmed[t].count, "D: type %d: %d checks armed by no flag, expected %d\n",
                  (int)kUnarmed[t].type, unarmed[t], kUnarmed[t].count);
    }
    HCS_CHECK(unarmedOther == 0, "D: %d checks of another type are armed by no flag\n", unarmedOther);
}

// ---- leg C: the known exceptions ----------------------------------------------

/*
 * EXCEPTION 1. Their native give never skips its get-item animation (the drain,
 * hook_handlers.cpp: each needs its textbox closed to finish), so an MM item
 * there is always shown through OoT's get-item cutscene, never the skip's toast
 * (RandomizerCheckNeedsGetItemTextbox).
 */
const RandomizerCheck kTextboxChecks[] = {
    RC_HF_OCARINA_OF_TIME_ITEM,
    RC_SPIRIT_TEMPLE_SILVER_GAUNTLETS_CHEST,
    RC_MARKET_BOMBCHU_BOWLING_FIRST_PRIZE,
    RC_MARKET_BOMBCHU_BOWLING_SECOND_PRIZE,
};

/*
 * EXCEPTION 2. Given at file creation (Randomizer_InitSaveFile) through
 * StartingItemGive (savefile.cpp), which has no crossing branch: the check is
 * given before any flag hook can arm it, so an MM item there would be lost.
 */
const RandomizerCheck kCreationGives[] = {
    RC_LINKS_POCKET, RC_SONG_FROM_IMPA, RC_HC_ZELDAS_LETTER, RC_HC_MALON_EGG, RC_TOT_MASTER_SWORD,
};

/*
 * EXCEPTION 3. The treasure chest game's room chests and shopkeeper
 * (ShuffleTreasureChestGame.cpp). What the code shows: the host predicate
 * refuses the whole room but its reward (ComboLogicEngineOoT.cpp, the
 * SCENE_TREASURE_BOX_SHOP test), so a paired world places only Ocarina of Time
 * items there; Shuffle Chest Minigame is a paired-world option (off by default,
 * not forced off), and row OoTChestSilverPaired pins that its paired worlds
 * with it on cross nothing on these eleven and the predicate accepts none.
 * The ten room chests are NOT shown unfit: each sets its own RandomizerInf
 * and leg B drives each through the real drain to exactly one crossing. The
 * shopkeeper is unfit: he marks his check collected before he sets his flag,
 * so the flag handler queues nothing and his direct give is the only one.
 */
const RandomizerCheck kChestGameChecks[] = {
    RC_MARKET_TREASURE_CHEST_GAME_ITEM_1,     RC_MARKET_TREASURE_CHEST_GAME_ITEM_2,
    RC_MARKET_TREASURE_CHEST_GAME_ITEM_3,     RC_MARKET_TREASURE_CHEST_GAME_ITEM_4,
    RC_MARKET_TREASURE_CHEST_GAME_ITEM_5,     RC_MARKET_TREASURE_CHEST_GAME_KEY_1,
    RC_MARKET_TREASURE_CHEST_GAME_KEY_2,      RC_MARKET_TREASURE_CHEST_GAME_KEY_3,
    RC_MARKET_TREASURE_CHEST_GAME_KEY_4,      RC_MARKET_TREASURE_CHEST_GAME_KEY_5,
    RC_MARKET_TREASURE_CHEST_GAME_SHOPKEEPER,
};

/*
 * EXCEPTION 4. The bean salesman under Shuffle Merchants off: his give
 * (VB_GIVE_ITEM_FROM_MAGIC_BEAN_SALESMAN) is the native one and sets no
 * RandomizerInf, so his check is never armed (the item pool places his vanilla
 * item before the fill, so the predicate's yes never reaches him).
 */
constexpr RandomizerCheck kBeanSalesman = RC_ZR_MAGIC_BEAN_SALESMAN;

/*
 * EXCEPTION 5. The pond fish: every RCTYPE_FISH check in the fishing pond and
 * the Hyrule Loach. The pond advances (Fishsanity::AdvancePond) only on a
 * native receive (fishsanity.cpp's OnItemReceive hook), which a show-only MM
 * give never dispatches; the host predicate refuses them all.
 */
constexpr int kPondFishChecks = 34; // 33 RCTYPE_FISH in SCENE_FISHING_POND, and RC_LH_HYRULE_LOACH

int sProbeItemReceive = 0;
void ProbeItemReceive(GetItemEntry) {
    sProbeItemReceive++;
}

std::string ReadSource(const char* sourceDir, const char* rel) {
    std::ifstream file(std::string(sourceDir) + "/" + rel, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

/** Host `rc`, arm it through its handler, and run the drain once. */
void ArmAndDrain(Rando::Context& ctx, RandomizerCheck rc, const SharedItem& item, const ComboContext& paired,
                 int* queuedOut) {
    (void)Host(rc, item, paired);
    ctx.GetItemLocation(rc)->SetCheckStatus(RCSHOW_UNCHECKED);
    HcsArm(*Rando::StaticData::GetLocation(rc));
    uint16_t queued[4] = {};
    const int n = OoT_Rando_TestTakeQueuedChecks(queued, 4);
    *queuedOut = n == 1 && queued[0] == (uint16_t)rc ? 1 : -n;
    if (!ForeignBranchCertain(rc) || ctx.GetItemLocation(rc)->HasObtained()) {
        *queuedOut = -100; // not drained: see ForeignBranchCertain
        return;
    }
    (void)OoT_Rando_Foreign_PlaytestQueueCheck((uint16_t)rc);
    RandomizerOnPlayerUpdateForRCQueueHandler();
}

/** The show-only entry's give point (z_player.c): 1 when it took the entry. */
int TakeShowOnly(RandomizerCheck rc) {
    GetItemEntry entry;
    if (OoT_Rando_Foreign_BuildShowOnlyGetItem((uint16_t)rc, &entry) != 1) {
        return 0;
    }
    return OoT_Rando_Foreign_TakeShowOnlyGetItem(&entry);
}

void LegTextbox(Rando::Context& ctx, const SharedItem& item, const ComboContext& paired) {
    CVarAside skipGetItem(CVAR_RANDOMIZER_ENHANCEMENT("TimeSavers.SkipGetItemAnimation"));
    CVarAside skipStory(CVAR_ENHANCEMENT("TimeSavers.SkipCutscene.Story"));
    CVarAside mute(CVAR_SETTING("Notifications.Mute"));
    CVarSetInteger(skipGetItem.key, SGIA_ALL);
    CVarSetInteger(skipStory.key, 1); // the Silver Gauntlets chest's give sets a flag, arms no transition
    CVarSetInteger(mute.key, 1);
    OoT_Notification_RecordForTest(1);
    for (int i = 0; i <= 4; i++) {
        const bool control = i == 4;
        const RandomizerCheck rc = control ? RC_KF_KOKIRI_SWORD_CHEST : kTextboxChecks[i];
        const int toastsBefore = OoT_Notification_EmittedCountForTest();
        int queued = 0;
        ArmAndDrain(ctx, rc, item, paired, &queued);
        const int toasts = OoT_Notification_EmittedCountForTest() - toastsBefore;
        const int slot = OoT_Rando_Foreign_TestQueuedCheck();
        const int rows = HcsRowsHolding(item, nullptr);
        // The give point (z_player.c) takes the entry the drain queued (built
        // again here: the same entry for the same check) once.
        GetItemEntry entry;
        const int built = control ? 0 : OoT_Rando_Foreign_BuildShowOnlyGetItem((uint16_t)rc, &entry);
        const int take = built == 1 ? OoT_Rando_Foreign_TakeShowOnlyGetItem(&entry) : 0;
        const int slotAfter = OoT_Rando_Foreign_TestQueuedCheck();
        const int takeAgain = built == 1 ? OoT_Rando_Foreign_TakeShowOnlyGetItem(&entry) : 0;
        std::printf("[TEST] C: skip every get-item animation, %s %d (%s): queued %d, rows %d, toasts %d, slot %d, "
                    "take %d then %d, slot after %d; host predicate %d\n",
                    control ? "control" : "textbox check", (int)rc,
                    Rando::StaticData::GetLocation(rc)->GetName().c_str(), queued, rows, toasts, slot, take, takeAgain,
                    slotAfter, OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)rc));
        HCS_CHECK(queued == 1 && rows == 1, "C: %d is armed and recorded once\n", (int)rc);
        if (control) {
            HCS_CHECK(slot == (int)RC_UNKNOWN_CHECK && toasts == 1,
                      "C: control: with every animation skipped an MM item is a toast, no cutscene\n");
        } else {
            HCS_CHECK(slot == (int)rc && toasts == 0,
                      "C: textbox check %d: its MM item is shown in OoT's get-item cutscene, never the toast\n",
                      (int)rc);
            HCS_CHECK(take == 1 && takeAgain == 0 && slotAfter == (int)RC_UNKNOWN_CHECK,
                      "C: textbox check %d: the give point takes the show-only entry once and frees the slot\n",
                      (int)rc);
        }
        OoT_Rando_TestQueueGive(0, nullptr);
    }
    OoT_Notification_RecordForTest(0);
    OoT_Notification_ClearForTest();
}

void LegCreationGives(Rando::Context& ctx, const SharedItem& item, const ComboContext& paired, const char* sourceDir) {
    // An ice trap: StartingItemGive only counts it, so no inventory code runs.
    GetItemEntry trap;
    std::memset(&trap, 0, sizeof(trap));
    trap.modIndex = MOD_RANDOMIZER;
    trap.itemId = RG_ICE_TRAP;
    trap.getItemId = RG_ICE_TRAP;
    for (RandomizerCheck rc : kCreationGives) {
        (void)Host(rc, item, paired);
        Rando::ItemLocation* il = ctx.GetItemLocation(rc);
        il->SetCheckStatus(RCSHOW_UNCHECKED);
        StartingItemGive(trap, rc);
        const RandomizerCheckStatus status = il->GetCheckStatus();
        const int rowsGiven = HcsRowsHolding(item, nullptr);
        const bool pending = Combo_CrossingPendingOoT_Test((uint16_t)rc);
        // The flag the creation set, set again in play: nothing queues.
        HcsArm(*Rando::StaticData::GetLocation(rc));
        const int queued = OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
        // Even a drain handed the check records nothing for an obtained host.
        (void)OoT_Rando_Foreign_PlaytestQueueCheck((uint16_t)rc);
        RandomizerOnPlayerUpdateForRCQueueHandler();
        const int rows = HcsRowsHolding(item, nullptr);
        const int slot = OoT_Rando_Foreign_TestQueuedCheck();
        std::printf("[TEST] C: creation give %d (%s): status %d, rows %d, pending %d, queued again %d, rows after a "
                    "drain %d, slot %d; host predicate %d\n",
                    (int)rc, Rando::StaticData::GetLocation(rc)->GetName().c_str(), (int)status, rowsGiven,
                    pending ? 1 : 0, queued, rows, slot, OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)rc));
        HCS_CHECK(status == RCSHOW_SAVED && rowsGiven == 0 && !pending,
                  "C: creation give %d: StartingItemGive marks it given and records no crossing\n", (int)rc);
        HCS_CHECK(queued == 0 && rows == 0 && slot == (int)RC_UNKNOWN_CHECK,
                  "C: creation give %d: its flag queues nothing and the drain records nothing for it\n", (int)rc);
        OoT_Rando_TestQueueGive(0, nullptr);
    }
    Randomizer_TestResetStartingGiveLog();

    const std::string savefile = ReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/savefile.cpp");
    const size_t start = savefile.find("void StartingItemGive(GetItemEntry getItemEntry, RandomizerCheck");
    const size_t end = start == std::string::npos ? std::string::npos : savefile.find("\n}\n", start);
    const std::string body = end == std::string::npos ? std::string() : savefile.substr(start, end - start);
    std::printf("[TEST] C: savefile.cpp's StartingItemGive: %zu bytes, marks SAVED %d, names a crossing %d\n",
                body.size(), body.find("SetCheckStatus(RCSHOW_SAVED)") != std::string::npos ? 1 : 0,
                body.find("Foreign") != std::string::npos || body.find("Crossing") != std::string::npos ? 1 : 0);
    HCS_CHECK(!body.empty() && body.find("SetCheckStatus(RCSHOW_SAVED)") != std::string::npos &&
                  body.find("Foreign") == std::string::npos && body.find("Crossing") == std::string::npos,
              "C: StartingItemGive marks its check given and has no crossing branch (source)\n");
}

void LegChestGame(Rando::Context& ctx, const SharedItem& item, const ComboContext& paired, const char* sourceDir) {
    int accepted = 0;
    for (RandomizerCheck rc : kChestGameChecks) {
        accepted += OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)rc) != 0 ? 1 : 0;
    }
    std::printf("[TEST] C: chest game: the host predicate accepts %d of %zu\n", accepted,
                sizeof(kChestGameChecks) / sizeof(kChestGameChecks[0]));
    HCS_CHECK(accepted == 0, "C: chest game: the host predicate refuses every room chest and the shopkeeper\n");

    // The shopkeeper's order (VB_TAKARA_MAN_OFFER_GET_ITEM): collected, then flagged.
    const RandomizerCheck keeper = RC_MARKET_TREASURE_CHEST_GAME_SHOPKEEPER;
    (void)Host(keeper, item, paired);
    ctx.GetItemLocation(keeper)->SetCheckStatus(RCSHOW_UNCHECKED);
    ctx.GetItemLocation(keeper)->SetCheckStatus(RCSHOW_COLLECTED);
    RandomizerOnFlagSetHandler(FLAG_RANDOMIZER_INF, RAND_INF_MARKET_TREASURE_CHEST_GAME_SHOPKEEPER);
    const int queuedInOrder = OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    // Control: the flag alone, on an unchecked shopkeeper, would queue him.
    (void)Host(keeper, item, paired);
    ctx.GetItemLocation(keeper)->SetCheckStatus(RCSHOW_UNCHECKED);
    RandomizerOnFlagSetHandler(FLAG_RANDOMIZER_INF, RAND_INF_MARKET_TREASURE_CHEST_GAME_SHOPKEEPER);
    uint16_t queued[4] = {};
    const int queuedFlagOnly = OoT_Rando_TestTakeQueuedChecks(queued, 4);
    std::printf("[TEST] C: chest game shopkeeper: collected then flagged queues %d; flagged alone queues %d (%u)\n",
                queuedInOrder, queuedFlagOnly, (unsigned)queued[0]);
    HCS_CHECK(queuedInOrder == 0, "C: the shopkeeper's flag, set after his check is collected, queues nothing\n");
    HCS_CHECK(queuedFlagOnly == 1 && queued[0] == (uint16_t)keeper,
              "C: control: his flag on an unchecked shopkeeper queues him\n");

    const std::string game =
        ReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/ShuffleTreasureChestGame.cpp");
    const size_t block = game.find("COND_VB_SHOULD(VB_TAKARA_MAN_OFFER_GET_ITEM");
    const size_t blockEnd = block == std::string::npos ? std::string::npos : game.find("COND_VB_SHOULD(", block + 1);
    const std::string offer = blockEnd == std::string::npos ? std::string() : game.substr(block, blockEnd - block);
    const size_t collected = offer.find("->SetCheckStatus(RCSHOW_COLLECTED)");
    const size_t flagged = offer.find("Flags_SetRandomizerInf(RAND_INF_MARKET_TREASURE_CHEST_GAME_SHOPKEEPER)");
    const size_t given = offer.find("GiveItemEntryFromActor(");
    std::printf("[TEST] C: ShuffleTreasureChestGame.cpp's shopkeeper offer: collected at %lld, flagged at %lld, "
                "given at %lld\n",
                collected == std::string::npos ? -1LL : (long long)collected,
                flagged == std::string::npos ? -1LL : (long long)flagged,
                given == std::string::npos ? -1LL : (long long)given);
    HCS_CHECK(collected != std::string::npos && flagged != std::string::npos && given != std::string::npos &&
                  collected < flagged && flagged < given,
              "C: the shopkeeper's offer marks his check collected, then sets his flag, then gives (source)\n");
}

void LegBeanSalesman(Rando::Context& ctx, const ComboContext& paired, const char* sourceDir) {
    std::memcpy(&gComboCtx, &paired, sizeof(ComboContext));
    Combo_Crossings_Clear();
    ctx.GetOption(RSK_SKIP_PLANTING_BEANS).Set(RO_GENERIC_OFF);
    ctx.GetOption(RSK_SHUFFLE_MERCHANTS).Set(RO_SHUFFLE_MERCHANTS_OFF);
    const int off = OoT_Rando_Foreign_TestMerchantSells((uint16_t)kBeanSalesman);
    ctx.GetOption(RSK_SHUFFLE_MERCHANTS).Set(RO_SHUFFLE_MERCHANTS_BEANS_ONLY);
    const int beansOnly = OoT_Rando_Foreign_TestMerchantSells((uint16_t)kBeanSalesman);
    std::printf("[TEST] C: bean salesman: his sale through the real hooks answers %d unshuffled, %d under Bean "
                "Merchant Only (1: charged and flagged; -3: the native give, no charge, no flag); host predicate %d\n",
                off, beansOnly, OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)kBeanSalesman));
    HCS_CHECK(off == -3, "C: unshuffled, the bean salesman's give is native and sets no RandomizerInf (%d)\n", off);
    HCS_CHECK(beansOnly == 1, "C: control: shuffled, his sale charges and sets his flag (%d)\n", beansOnly);

    // His give's one flag write sits in the shuffled branch, before the native
    // fall-through's Skip Planting Beans branch.
    const std::string handlers = ReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/hook_handlers.cpp");
    const size_t block = handlers.find("case VB_GIVE_ITEM_FROM_MAGIC_BEAN_SALESMAN: {");
    const size_t blockEnd = block == std::string::npos ? std::string::npos : handlers.find("case VB_", block + 1);
    const std::string give = blockEnd == std::string::npos ? std::string() : handlers.substr(block, blockEnd - block);
    const char* const flagWrite = "Flags_SetRandomizerInf(RAND_INF_MERCHANTS_MAGIC_BEAN_SALESMAN)";
    const size_t shuffled = give.find("RO_SHUFFLE_MERCHANTS_BEANS_ONLY");
    const size_t flag = give.find(flagWrite);
    const size_t secondFlag = flag == std::string::npos ? std::string::npos : give.find(flagWrite, flag + 1);
    const size_t native = give.find("} else if (RAND_GET_OPTION(RSK_SKIP_PLANTING_BEANS))");
    const bool onlyShuffled = shuffled != std::string::npos && flag != std::string::npos &&
                              native != std::string::npos && shuffled < flag && flag < native &&
                              secondFlag == std::string::npos;
    std::printf("[TEST] C: hook_handlers.cpp's bean salesman give sets his flag only when he is shuffled %d\n",
                onlyShuffled ? 1 : 0);
    HCS_CHECK(onlyShuffled, "C: the bean salesman's give sets his RandomizerInf once, in the shuffled branch "
                            "(source)\n");
}

void LegPondFish(Rando::Context& ctx, const SharedItem& item, const ComboContext& paired, const char* sourceDir) {
    std::vector<RandomizerCheck> fish;
    for (int rc = 0; rc < (int)RC_MAX; rc++) {
        const Rando::Location* loc = RealLocation(rc);
        if (loc != nullptr && loc->GetScene() == SCENE_FISHING_POND &&
            (loc->GetRCType() == RCTYPE_FISH || rc == (int)RC_LH_HYRULE_LOACH)) {
            fish.push_back((RandomizerCheck)rc);
        }
    }
    int accepted = 0;
    int recorded = 0;
    int taken = 0;
    sProbeItemReceive = 0;
    const auto probe = GameInteractor::Instance->RegisterGameHook<GameInteractor::OnItemReceive>(ProbeItemReceive);
    for (RandomizerCheck rc : fish) {
        accepted += OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)rc) != 0 ? 1 : 0;
        int queued = 0;
        ArmAndDrain(ctx, rc, item, paired, &queued);
        recorded += queued == 1 && HcsRowsHolding(item, nullptr) == 1 ? 1 : 0;
        taken += TakeShowOnly(rc);
        OoT_Rando_TestQueueGive(0, nullptr);
    }
    GameInteractor::Instance->UnregisterGameHook<GameInteractor::OnItemReceive>(probe);
    std::printf("[TEST] C: pond fish: %zu checks, the host predicate accepts %d; %d recorded through the drain, %d "
                "show-only entries taken, OnItemReceive dispatched %d times\n",
                fish.size(), accepted, recorded, taken, sProbeItemReceive);
    HCS_CHECK((int)fish.size() == kPondFishChecks, "C: %zu pond fish checks, expected %d\n", fish.size(),
              kPondFishChecks);
    HCS_CHECK(accepted == 0, "C: the host predicate refuses every pond fish\n");
    HCS_CHECK(recorded == kPondFishChecks && taken == kPondFishChecks && sProbeItemReceive == 0,
              "C: a pond fish's MM item is recorded and shown, and no item receive is dispatched for it\n");

    const std::string fishsanity = ReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/fishsanity.cpp");
    const size_t hook = fishsanity.find("COND_HOOK(OnItemReceive");
    const size_t call = fishsanity.find("->AdvancePond()");
    const size_t secondCall =
        call == std::string::npos ? std::string::npos : fishsanity.find("->AdvancePond()", call + 1);
    const size_t nextHook = hook == std::string::npos ? std::string::npos : fishsanity.find("COND_HOOK(", hook + 1);
    const bool insideReceive = hook != std::string::npos && call != std::string::npos && call > hook &&
                               (nextHook == std::string::npos || call < nextHook) && secondCall == std::string::npos;
    const std::string player = ReadSource(sourceDir, "games/oot/src/overlays/actors/ovl_player_actor/z_player.c");
    const size_t take = player.find("OoT_Rando_Foreign_TakeShowOnlyGetItem(&giEntry)");
    const size_t skip = take == std::string::npos ? std::string::npos : player.find("if (showOnly) {", take);
    // The show-only branch is the text from "if (showOnly) {" to its "} else if": it must call no give at all
    // (OoT_Item_Give, Randomizer_Item_Give, ...), and the native give must follow it.
    const size_t branchEnd = skip == std::string::npos ? std::string::npos : player.find("} else if", skip);
    const std::string showOnlyBranch =
        branchEnd == std::string::npos ? std::string() : player.substr(skip, branchEnd - skip);
    const size_t give =
        branchEnd == std::string::npos ? std::string::npos : player.find("OoT_Item_Give(play", branchEnd);
    const bool showOnlyGivesNothing = branchEnd != std::string::npos && give != std::string::npos &&
                                      showOnlyBranch.find("Item_Give") == std::string::npos &&
                                      showOnlyBranch.find("GiveItem") == std::string::npos;
    std::printf("[TEST] C: fishsanity.cpp advances the pond only in its OnItemReceive hook %d; z_player.c's give "
                "point gives a show-only entry nothing %d\n",
                insideReceive ? 1 : 0, showOnlyGivesNothing ? 1 : 0);
    HCS_CHECK(insideReceive, "C: Fishsanity::AdvancePond is called once, from the OnItemReceive hook (source)\n");
    HCS_CHECK(showOnlyGivesNothing, "C: the get-item give point gives a show-only entry nothing (source)\n");
}

void LegExceptions(Rando::Context& ctx, const SharedItem& item, const ComboContext& paired, const char* sourceDir) {
    LegTextbox(ctx, item, paired);
    LegCreationGives(ctx, item, paired, sourceDir);
    LegChestGame(ctx, item, paired, sourceDir);
    LegBeanSalesman(ctx, paired, sourceDir);
    LegPondFish(ctx, item, paired, sourceDir);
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

/**
 * @param sourceDir The source tree (RSBS_SOURCE_DIR), for the source legs.
 * @return 0 when every leg holds, 1 otherwise.
 */
extern "C" int OoT_HostContractSweep_Run(const char* sourceDir) {
    std::printf("[TEST] oot-host-contract-sweep: every Ocarina of Time check is armed by its own flag and delivered "
                "through the RC queue once, or is a listed exception (#1600 step 4)\n");
    sFailures = 0;
    const auto rowStart = std::chrono::steady_clock::now();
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
    // The drain's foreign branch persists the tracker through SaveManager
    // (SaveSection returns at once for the sentinel slot 0xFF).
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    if (SaveManager::Instance == nullptr) {
        SaveManager::Instance = new SaveManager(); // kept alive, like every other *::Instance singleton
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
        LegExceptions(ctx, lens, *paired, sourceDir);
        LegCounts(sweep);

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
    std::printf("[TEST] E: the whole row: %.1f ms\n",
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - rowStart).count());
    if (sFailures != 0) {
        std::printf("[TEST] FAIL (oot-host-contract-sweep): %d failure(s)\n", sFailures);
        return 1;
    }
    std::printf("[TEST] PASS: oot-host-contract-sweep\n");
    return 0;
}

// ============================================================================
// ROW OoTHostReasons (#1600 step 6): the host predicate's reason table
// ============================================================================
//
// The predicate became "accepted unless a reason denies it" (ComboLogicEngineOoT.cpp,
// OoTHostReason). This row proves no verdict moved but step 7's, and pins the table:
//   (a) the predicate BEFORE step 6, restated here from its code at 1d2d6e9c1
//       (HrOldAnswer: no engine function, no reason, the song rule from the
//       context's options and the override), plus step 7's world pickups from a
//       list of this row's own (HrWorldShape), answers as the real predicate for
//       every id, with every dungeon vanilla and every dungeon Master Quest, in
//       every state of the five things it read (Shuffle Songs, the song-host
//       override, Skip Child Zelda, Start with Zelda's Letter, Shuffle Zelda's
//       Letter); and in each of those states the cached reason of every id is
//       the one its live row classifies to afresh (OoTHostReasonClassify reads
//       no option, no override, no dungeon quest);
//   (b) the number of ids per reason, as literals;
//   (c) the accepted ids by type, with counts and an order-independent digest;
//   (d) a type, an actor, a scene or a merchant nobody named is
//       DENY_UNCLASSIFIED, and so denied; so is a new row of an accepted shape
//       (a chest on an id the engine's kOoTHostTracedRows does not list); a
//       world pickup is OK on any id (#1600 step 7: the traced list holds no
//       world row, and (c)'s counts and digest catch a new one);
//   (e) no accepted row is one of step 4's contract exceptions (the creation
//       gives, the chest game, the pond fish); the two exceptions the predicate
//       accepts today are named with why.
// What it cannot see: the predicate's "no Rando context" answer for a song check
// (0, unchanged), because the row runs on OTRGlobals' context.
//
// Red before step 6: OoT_ComboLogic_TestHostReason and this row did not exist.

extern "C" {
int OoT_ComboLogic_TestHostReason(uint16_t rc);
int OoT_ComboLogic_TestHostReasonUncached(uint16_t rc);
const char* OoT_ComboLogic_TestHostReasonName(int reason);
int OoT_ComboLogic_TestHostReasonForShape(uint16_t rc, int type, int actor, int scene);
int OoT_ComboLogic_TestEnsureLocationTable(void);
int OoT_ComboLogic_HostIsWorldPickup(uint16_t rc);
}

namespace {

int sHrFailures = 0;

#define HR_CHECK(cond, ...)                                             \
    do {                                                                \
        if (!(cond)) {                                                  \
            std::printf("[TEST] FAIL (oot-host-reasons): ");            \
            std::printf(__VA_ARGS__);                                   \
            std::printf("  [%s] (%s:%d)\n", #cond, __FILE__, __LINE__); \
            sHrFailures++;                                              \
        }                                                               \
    } while (0)

// The twelve song checks (ShuffleSongs.cpp), restated: the old predicate asked
// OoT_SongCheckIndex, which the new one still asks, so (a) does not.
const RandomizerCheck kHrSongChecks[] = {
    RC_SONG_FROM_SARIA,           RC_SHEIK_IN_FOREST,   RC_SONG_FROM_MALON,
    RC_SONG_FROM_OCARINA_OF_TIME, RC_SONG_FROM_IMPA,    RC_SONG_FROM_ROYAL_FAMILYS_TOMB,
    RC_SONG_FROM_WINDMILL,        RC_SHEIK_IN_KAKARIKO, RC_SHEIK_IN_CRATER,
    RC_SHEIK_IN_ICE_CAVERN,       RC_SHEIK_AT_COLOSSUS, RC_SHEIK_AT_TEMPLE,
};

// #1600 step 7's world pickups, restated from the plan, not read from the engine:
// twenty-three types, the fish outside the fishing pond, and a key, map, compass,
// heart piece or boss heart lying in the world (ACTOR_EN_ITEM00 or
// ACTOR_ITEM_B_HEART), but not Dampé's paid tour (a paid minigame until step 8).
const RandomizerCheckType kHrWorldTypes[] = {
    RCTYPE_SKULL_TOKEN,    RCTYPE_COW,
    RCTYPE_GF_KEY,         RCTYPE_POT,
    RCTYPE_CRATE,          RCTYPE_NLCRATE,
    RCTYPE_SMALL_CRATE,    RCTYPE_TREE,
    RCTYPE_NLTREE,         RCTYPE_BUSH,
    RCTYPE_BEEHIVE,        RCTYPE_FREESTANDING,
    RCTYPE_FOUNTAIN_FAIRY, RCTYPE_STONE_FAIRY,
    RCTYPE_BEAN_FAIRY,     RCTYPE_SONG_FAIRY,
    RCTYPE_GRASS,          RCTYPE_BUTTERFLY_FAIRY,
    RCTYPE_WONDER_ITEM,    RCTYPE_ICICLE,
    RCTYPE_RED_ICE,        RCTYPE_ROCK,
    RCTYPE_BOULDER,
};
const RandomizerCheckType kHrCollectibleTypes[] = {
    RCTYPE_STANDARD,
    RCTYPE_MAP,
    RCTYPE_COMPASS,
    RCTYPE_SMALL_KEY,
    RCTYPE_BOSS_KEY,
    RCTYPE_GANON_BOSS_KEY,
    RCTYPE_BOSS_HEART_OR_OTHER_REWARD,
};

bool HrWorldShape(RandomizerCheck rc, const Rando::Location& loc) {
    if (rc == RC_GRAVEYARD_DAMPE_GRAVEDIGGING_TOUR || rc == RC_LH_HYRULE_LOACH || rc == RC_LINKS_POCKET ||
        rc == RC_HC_ZELDAS_LETTER || rc == RC_HC_MALON_EGG || rc == RC_TOT_MASTER_SWORD || rc == RC_GANON ||
        rc == RC_TRIFORCE_COMPLETED) {
        return false;
    }
    const RandomizerCheckType type = loc.GetRCType();
    for (RandomizerCheckType world : kHrWorldTypes) {
        if (type == world) {
            return true;
        }
    }
    if (type == RCTYPE_FISH) {
        return loc.GetScene() != SCENE_FISHING_POND;
    }
    for (RandomizerCheckType collectible : kHrCollectibleTypes) {
        if (type == collectible) {
            return loc.GetActorID() == ACTOR_EN_ITEM00 || loc.GetActorID() == ACTOR_ITEM_B_HEART;
        }
    }
    return false;
}

/**
 * OoT_ComboLogic_HostAcceptsForeign as it was at 1d2d6e9c1, restated. The song
 * branch's Combo_SongCheckAcceptsForeign is restated too: armed by the override
 * when one is set, else by Shuffle Songs: Song Locations; every song check
 * accepted when armed, Impa only while Child Zelda is not skipped.
 */
int HrOldAnswer(Rando::Context& ctx, int id) {
    const Rando::Location* loc = RealLocation(id);
    if (loc == nullptr) {
        return 0;
    }
    const RandomizerCheck rc = (RandomizerCheck)id;
    for (RandomizerCheck song : kHrSongChecks) {
        if (rc != song) {
            continue;
        }
        const int forced = Combo_SongHostsTestOverride();
        const bool armed =
            forced >= 0 ? forced != 0 : ctx.GetOption(RSK_SHUFFLE_SONGS).Get() == RO_SONG_SHUFFLE_SONG_LOCATIONS;
        const bool skipChildZelda =
            ctx.GetOption(RSK_SKIP_CHILD_ZELDA).Get() != 0 || (ctx.GetOption(RSK_STARTING_ZELDAS_LETTER).Get() != 0 &&
                                                               ctx.GetOption(RSK_SHUFFLE_ZELDAS_LETTER).Get() == 0);
        return armed && !(rc == RC_SONG_FROM_IMPA && skipChildZelda) ? 1 : 0;
    }
    const RandomizerCheckType checkType = loc->GetRCType();
    if (checkType == RCTYPE_SHOP && loc->GetActorID() == ACTOR_EN_GIRLA) {
        return 1;
    }
    if (checkType == RCTYPE_SCRUB && loc->GetActorID() == ACTOR_EN_DNS) {
        return 1;
    }
    if (checkType == RCTYPE_MERCHANT && (rc == RC_ZR_MAGIC_BEAN_SALESMAN || rc == RC_GC_MEDIGORON ||
                                         rc == RC_KAK_GRANNYS_SHOP || rc == RC_WASTELAND_BOMBCHU_SALESMAN)) {
        return 1;
    }
    // #1600 step 7 (Flip W), from this row's own list.
    if (HrWorldShape(rc, *loc)) {
        return 1;
    }
    if (loc->GetActorID() != ACTOR_EN_BOX) {
        return 0;
    }
    if (checkType == RCTYPE_SHOP || checkType == RCTYPE_SCRUB || checkType == RCTYPE_MERCHANT ||
        checkType == RCTYPE_CHEST_GAME || loc->IsShop()) {
        return 0;
    }
    if (loc->GetScene() == SCENE_TREASURE_BOX_SHOP && rc != RC_MARKET_TREASURE_CHEST_GAME_REWARD) {
        return 0;
    }
    return 1;
}

// The options the old predicate read, set aside and put back.
const RandomizerSettingKey kHrOptions[] = {
    RSK_SHUFFLE_SONGS,
    RSK_SKIP_CHILD_ZELDA,
    RSK_STARTING_ZELDAS_LETTER,
    RSK_SHUFFLE_ZELDAS_LETTER,
};
constexpr int kHrOptionCount = (int)(sizeof(kHrOptions) / sizeof(kHrOptions[0]));

/** Every id the predicate can be asked about past the table, too: a few past RC_MAX. */
constexpr int kHrIdEnd = (int)RC_MAX + 16;

void HrSetOptions(Rando::Context& ctx, int songs, int skip, int letter, int shuffleLetter) {
    ctx.GetOption(RSK_SHUFFLE_SONGS).Set((uint8_t)songs);
    ctx.GetOption(RSK_SKIP_CHILD_ZELDA).Set((uint8_t)skip);
    ctx.GetOption(RSK_STARTING_ZELDAS_LETTER).Set((uint8_t)letter);
    ctx.GetOption(RSK_SHUFFLE_ZELDAS_LETTER).Set((uint8_t)shuffleLetter);
}

int HrAccepted(void) {
    int accepted = 0;
    for (int id = 0; id < kHrIdEnd; id++) {
        accepted += OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)id) != 0 ? 1 : 0;
    }
    return accepted;
}

// ---- (a) ----------------------------------------------------------------------
void HrLegOldPredicate(Rando::Context& ctx, const std::vector<int>& reasons) {
    int states = 0;
    int mismatches = 0;
    int reasonMoved = 0;
    for (int mq = 0; mq < 2; mq++) {
        SetAllDungeons(ctx, mq == 1);
        for (int songs = RO_SONG_SHUFFLE_OFF; songs <= RO_SONG_SHUFFLE_ANYWHERE; songs++) {
            for (int forced = -1; forced <= 1; forced++) {
                for (int bits = 0; bits < 8; bits++) {
                    Combo_SongHostsForceForTest(forced);
                    HrSetOptions(ctx, songs, bits & 1, (bits >> 1) & 1, (bits >> 2) & 1);
                    states++;
                    for (int id = 0; id < kHrIdEnd; id++) {
                        const int got = OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)id) != 0 ? 1 : 0;
                        const int want = HrOldAnswer(ctx, id);
                        if (got != want) {
                            mismatches++;
                            if (mismatches <= 20) {
                                const Rando::Location* loc = RealLocation(id);
                                std::printf("[TEST]   a: %s dungeons, songs %d, override %d, skip %d, letter %d, "
                                            "shuffled letter %d: %d (%s) answers %d, the predicate before step 6, "
                                            "plus step 7's world list, %d\n",
                                            mq ? "MQ" : "vanilla", songs, forced, bits & 1, (bits >> 1) & 1,
                                            (bits >> 2) & 1, id, loc != nullptr ? loc->GetName().c_str() : "no row",
                                            got, want);
                            }
                        }
                        if (id < (int)RC_MAX &&
                            OoT_ComboLogic_TestHostReasonUncached((uint16_t)id) != reasons[(size_t)id]) {
                            reasonMoved++;
                        }
                    }
                }
            }
        }
    }
    Combo_SongHostsForceForTest(-1);
    std::printf("[TEST] a: %d states x %d ids: %d answers differ from the predicate before step 6, plus step 7's "
                "world list; %d reasons moved\n",
                states, kHrIdEnd, mismatches, reasonMoved);
    HR_CHECK(states == 2 * 4 * 3 * 8, "a: %d states, expected 192\n", states);
    HR_CHECK(mismatches == 0,
             "a: the predicate answers as before step 6, plus step 7's world list, for every id in every state (%d "
             "differ)\n",
             mismatches);
    HR_CHECK(reasonMoved == 0,
             "a: the cached reasons are the live rows' afresh: none depends on an option, the override or the "
             "dungeons (%d moved)\n",
             reasonMoved);

    // Not vacuous: the states reach both answers of the song branch.
    SetAllDungeons(ctx, false);
    HrSetOptions(ctx, RO_SONG_SHUFFLE_OFF, 0, 0, 0);
    const int off = HrAccepted();
    HrSetOptions(ctx, RO_SONG_SHUFFLE_SONG_LOCATIONS, 0, 0, 0);
    const int songLocations = HrAccepted();
    HrSetOptions(ctx, RO_SONG_SHUFFLE_SONG_LOCATIONS, 1, 0, 0);
    const int skipped = HrAccepted();
    HrSetOptions(ctx, RO_SONG_SHUFFLE_SONG_LOCATIONS, 0, 1, 0);
    const int letterStarted = HrAccepted();
    std::printf("[TEST] a: accepted: %d under Shuffle Songs Off, %d under Song Locations, %d with Child Zelda "
                "skipped, %d with the letter started and unshuffled\n",
                off, songLocations, skipped, letterStarted);
    HR_CHECK(off == 3025 && songLocations == 3037 && skipped == 3036 && letterStarted == 3036,
             "a: accepted %d / %d / %d / %d, expected 3025 / 3037 / 3036 / 3036\n", off, songLocations, skipped,
             letterStarted);
}

// ---- (b) ----------------------------------------------------------------------

struct HrReasonCount {
    const char* name;
    int count;
};

// Every id of the table, 0 to RC_MAX - 1 (3379 ids: 3371 rows and 8 that are none).
const HrReasonCount kHrReasonCounts[] = {
    { "OK", 3025 },                   // chests 295, shelves 64, scrubs 46, merchants 4, world pickups 2616
    { "SONG", 12 },                   // the twelve song checks
    { "DENY_UNKNOWN_ROW", 8 },        // RC_UNKNOWN_CHECK, the five jail rows, RC_PIERRE, RC_DELIVER_RUTOS_LETTER
    { "DENY_WORLD_PICKUP", 0 },       // lifted by step 7 (Dampé's tour moved to NAMED)
    { "DENY_SILVER_RUPEE", 154 },     // stays denied
    { "DENY_CHEST_GAME", 11 },        // stays denied
    { "DENY_POND_FISH", 34 },         // 33 pond fish and the Hyrule Loach
    { "DENY_CREATION_GIVE", 4 },      // Link's Pocket, the letter, the egg, the Master Sword
    { "DENY_NAMED_BEFORE_GIVE", 61 }, // step 8; Dampé's paid tour since step 7
    { "DENY_REWARD", 9 },             // step 9
    { "DENY_NO_FLAG", 61 },           // 40 gossip stones, 19 static hints, Ganon, the triforce goal
    { "DENY_UNCLASSIFIED", 0 },       // nothing today
};
constexpr int kHrReasons = (int)(sizeof(kHrReasonCounts) / sizeof(kHrReasonCounts[0]));

void HrLegCounts(const std::vector<int>& reasons) {
    int names = 0;
    while (OoT_ComboLogic_TestHostReasonName(names) != nullptr) {
        names++;
    }
    HR_CHECK(names == kHrReasons, "b: the engine names %d reasons, this row %d\n", names, kHrReasons);
    std::vector<int> seen((size_t)names, 0);
    int outside = 0;
    for (int id = 0; id < (int)RC_MAX; id++) {
        const int r = reasons[(size_t)id];
        if (r < 0 || r >= names) {
            outside++;
            continue;
        }
        seen[(size_t)r]++;
    }
    HR_CHECK(outside == 0, "b: %d ids carry no named reason\n", outside);
    for (int r = 0; r < names; r++) {
        const char* name = OoT_ComboLogic_TestHostReasonName(r);
        int want = -1;
        for (const HrReasonCount& row : kHrReasonCounts) {
            if (std::strcmp(row.name, name) == 0) {
                want = row.count;
            }
        }
        std::printf("[TEST] b: %-24s %4d\n", name, seen[(size_t)r]);
        HR_CHECK(seen[(size_t)r] == want, "b: %s: %d ids, expected %d\n", name, seen[(size_t)r], want);
    }
    HR_CHECK((int)RC_MAX == 3379, "b: RC_MAX is %d, expected 3379\n", (int)RC_MAX);
}

// ---- (c) ----------------------------------------------------------------------

// The accepted rows (reason OK) by type: 3025 (409 before step 7). Counted from
// location_list.cpp and its includes by a script.
const TypeCount kHrAcceptedByType[] = {
    { RCTYPE_STANDARD, 192 },                  // chests, the chest game's reward, 20 heart pieces lying about
    { RCTYPE_MAP, 20 },                        // chests
    { RCTYPE_COMPASS, 20 },                    // chests
    { RCTYPE_SMALL_KEY, 77 },                  // chests, and 9 collectible keys
    { RCTYPE_BOSS_KEY, 10 },                   // chests
    { RCTYPE_GANON_BOSS_KEY, 1 },              // a chest
    { RCTYPE_BOSS_HEART_OR_OTHER_REWARD, 12 }, // chests, and the 8 boss hearts
    { RCTYPE_SHOP, 64 },                       // plain shelves (ACTOR_EN_GIRLA)
    { RCTYPE_SCRUB, 46 },                      // Business Scrubs (ACTOR_EN_DNS)
    { RCTYPE_MERCHANT, 4 },                    // the four traced merchants
    // #1600 step 7's world pickups.
    { RCTYPE_BEAN_FAIRY, 30 },
    { RCTYPE_BEEHIVE, 32 },
    { RCTYPE_BOULDER, 164 },
    { RCTYPE_BUSH, 64 },
    { RCTYPE_BUTTERFLY_FAIRY, 20 },
    { RCTYPE_COW, 10 },
    { RCTYPE_CRATE, 213 },
    { RCTYPE_FISH, 14 }, // the overworld fish: 9 grotto fish and 5 in Zora's Domain
    { RCTYPE_FOUNTAIN_FAIRY, 72 },
    { RCTYPE_FREESTANDING, 201 },
    { RCTYPE_GF_KEY, 4 },
    { RCTYPE_GRASS, 344 },
    { RCTYPE_ICICLE, 149 },
    { RCTYPE_NLCRATE, 5 },
    { RCTYPE_NLTREE, 2 },
    { RCTYPE_POT, 540 },
    { RCTYPE_RED_ICE, 42 },
    { RCTYPE_ROCK, 121 },
    { RCTYPE_SKULL_TOKEN, 144 },
    { RCTYPE_SMALL_CRATE, 35 },
    { RCTYPE_SONG_FAIRY, 29 },
    { RCTYPE_STONE_FAIRY, 82 },
    { RCTYPE_TREE, 61 },
    { RCTYPE_WONDER_ITEM, 201 },
};
constexpr int kHrAccepted = 3025;
// Over the accepted ids: the sum and the xor of HrMix(id), mod 2^32.
constexpr uint32_t kHrDigestSum = 0x1BEE33C8u;
constexpr uint32_t kHrDigestXor = 0x7A1DB86Au;

uint32_t HrMix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

void HrLegAccepted(const std::vector<int>& reasons) {
    int byType[sizeof(kHrAcceptedByType) / sizeof(kHrAcceptedByType[0])] = {};
    int other = 0;
    int accepted = 0;
    int notChest = 0;
    int world = 0;
    int worldExported = 0;
    uint32_t sum = 0u;
    uint32_t xr = 0u;
    for (int id = 0; id < (int)RC_MAX; id++) {
        if (reasons[(size_t)id] != 0) { // 0: OK
            continue;
        }
        const Rando::Location* loc = RealLocation(id);
        if (loc == nullptr) {
            other++;
            continue;
        }
        accepted++;
        sum += HrMix((uint32_t)id);
        xr ^= HrMix((uint32_t)id);
        bool listed = false;
        for (size_t t = 0; t < sizeof(byType) / sizeof(byType[0]); t++) {
            if (kHrAcceptedByType[t].type == loc->GetRCType()) {
                byType[t]++;
                listed = true;
            }
        }
        other += listed ? 0 : 1;
        const RandomizerCheckType type = loc->GetRCType();
        const bool worldRow = HrWorldShape((RandomizerCheck)id, *loc);
        world += worldRow ? 1 : 0;
        worldExported += OoT_ComboLogic_HostIsWorldPickup((uint16_t)id) == (worldRow ? 1 : 0) ? 0 : 1;
        if (type != RCTYPE_SHOP && type != RCTYPE_SCRUB && type != RCTYPE_MERCHANT &&
            loc->GetActorID() != ACTOR_EN_BOX && !worldRow) {
            notChest++;
        }
    }
    std::printf("[TEST] c: %d accepted rows, digest sum 0x%08X xor 0x%08X\n", accepted, (unsigned)sum, (unsigned)xr);
    HR_CHECK(std::strcmp(OoT_ComboLogic_TestHostReasonName(0), "OK") == 0, "c: reason 0 is not OK\n");
    HR_CHECK(accepted == kHrAccepted, "c: %d accepted rows, expected %d\n", accepted, kHrAccepted);
    for (size_t t = 0; t < sizeof(byType) / sizeof(byType[0]); t++) {
        HR_CHECK(byType[t] == kHrAcceptedByType[t].count, "c: type %d: %d accepted, expected %d\n",
                 (int)kHrAcceptedByType[t].type, byType[t], kHrAcceptedByType[t].count);
    }
    HR_CHECK(other == 0, "c: %d accepted rows of another type, or no row at all\n", other);
    HR_CHECK(notChest == 0,
             "c: %d accepted rows are neither a chest, a shelf, a scrub, a merchant nor a world pickup\n", notChest);
    // The golden digests count world-pickup crossings through the engine's export:
    // it names exactly the accepted rows of this row's world list (2616).
    std::printf("[TEST] c: %d accepted world pickups; the engine's export disagrees on %d\n", world, worldExported);
    HR_CHECK(world == 2616 && worldExported == 0, "c: %d accepted world pickups (expected 2616), %d disagree\n", world,
             worldExported);
    HR_CHECK(sum == kHrDigestSum && xr == kHrDigestXor,
             "c: the accepted ids' digest is 0x%08X / 0x%08X, expected 0x%08X / 0x%08X\n", (unsigned)sum, (unsigned)xr,
             (unsigned)kHrDigestSum, (unsigned)kHrDigestXor);
}

// ---- (d) ----------------------------------------------------------------------
void HrLegUnclassified() {
    int unclassified = -1;
    int ok = -1;
    for (int r = 0; OoT_ComboLogic_TestHostReasonName(r) != nullptr; r++) {
        unclassified = std::strcmp(OoT_ComboLogic_TestHostReasonName(r), "DENY_UNCLASSIFIED") == 0 ? r : unclassified;
        ok = std::strcmp(OoT_ComboLogic_TestHostReasonName(r), "OK") == 0 ? r : ok;
    }
    HR_CHECK(unclassified >= 0 && ok >= 0, "d: the engine names no DENY_UNCLASSIFIED or no OK\n");
    // The probe row: the Kokiri Sword chest's id (not named by any by-name case).
    const uint16_t probe = (uint16_t)RC_KF_KOKIRI_SWORD_CHEST;
    struct Shape {
        const char* what;
        int type;
        int actor;
        int scene;
        bool accepted;
    };
    const Shape shapes[] = {
        // The control: the probe as it is, a chest in Kokiri Forest.
        { "a chest (control)", RCTYPE_STANDARD, ACTOR_EN_BOX, SCENE_KOKIRI_FOREST, true },
        { "a type past RCTYPE_BOULDER", (int)RCTYPE_BOULDER + 1, ACTOR_EN_BOX, SCENE_KOKIRI_FOREST, false },
        { "a shelf on another actor", RCTYPE_SHOP, ACTOR_EN_BOX, SCENE_KOKIRI_SHOP, false },
        { "a scrub on another actor", RCTYPE_SCRUB, ACTOR_EN_BOX, SCENE_KOKIRI_FOREST, false },
        { "a merchant nobody named", RCTYPE_MERCHANT, ACTOR_ID_MAX, SCENE_KOKIRI_FOREST, false },
        { "a chest in a shop scene", RCTYPE_STANDARD, ACTOR_EN_BOX, SCENE_KOKIRI_SHOP, false },
        { "a STANDARD row on an actor nobody named", RCTYPE_STANDARD, ACTOR_EN_COW, SCENE_KOKIRI_FOREST, false },
        { "a map on an actor nobody named", RCTYPE_MAP, ACTOR_ID_MAX, SCENE_KOKIRI_FOREST, false },
    };
    for (const Shape& s : shapes) {
        const int r = OoT_ComboLogic_TestHostReasonForShape(probe, s.type, s.actor, s.scene);
        const int want = s.accepted ? ok : unclassified;
        std::printf("[TEST] d: %s: %s\n", s.what,
                    OoT_ComboLogic_TestHostReasonName(r) != nullptr ? OoT_ComboLogic_TestHostReasonName(r) : "?");
        HR_CHECK(r == want, "d: %s is reason %d, expected %d (%s)\n", s.what, r, want,
                 s.accepted ? "OK" : "DENY_UNCLASSIFIED, so denied");
    }
    // A new upstream row of an accepted shape: the control's chest, on an id the
    // engine's traced list does not hold (a skulltula's).
    const int untraced = OoT_ComboLogic_TestHostReasonForShape((uint16_t)RC_KF_GS_BEAN_PATCH, RCTYPE_STANDARD,
                                                               ACTOR_EN_BOX, SCENE_KOKIRI_FOREST);
    std::printf("[TEST] d: a chest on an id nobody traced: %s\n", OoT_ComboLogic_TestHostReasonName(untraced) != nullptr
                                                                      ? OoT_ComboLogic_TestHostReasonName(untraced)
                                                                      : "?");
    HR_CHECK(untraced == unclassified,
             "d: a chest on an id nobody traced is reason %d, expected %d "
             "(DENY_UNCLASSIFIED, so a new upstream row is denied by default)\n",
             untraced, unclassified);
    // #1600 step 7: a world pickup on the same untraced id is OK, because the
    // traced list holds no world row (a new world row is caught by (c)).
    const int pot = OoT_ComboLogic_TestHostReasonForShape((uint16_t)RC_KF_GS_BEAN_PATCH, RCTYPE_POT, ACTOR_OBJ_TSUBO,
                                                          SCENE_KOKIRI_FOREST);
    std::printf("[TEST] d: a pot on an id nobody traced: %s\n",
                OoT_ComboLogic_TestHostReasonName(pot) != nullptr ? OoT_ComboLogic_TestHostReasonName(pot) : "?");
    HR_CHECK(pot == ok, "d: a pot on an id nobody traced is reason %d, expected %d (OK: a world pickup, step 7)\n", pot,
             ok);
}

// ---- (e) ----------------------------------------------------------------------
void HrLegExceptions(Rando::Context& ctx) {
    std::vector<RandomizerCheck> fish;
    for (int rc = 0; rc < (int)RC_MAX; rc++) {
        const Rando::Location* loc = RealLocation(rc);
        if (loc != nullptr && loc->GetScene() == SCENE_FISHING_POND &&
            (loc->GetRCType() == RCTYPE_FISH || rc == (int)RC_LH_HYRULE_LOACH)) {
            fish.push_back((RandomizerCheck)rc);
        }
    }
    HR_CHECK((int)fish.size() == kPondFishChecks, "e: %zu pond fish, expected %d\n", fish.size(), kPondFishChecks);
    SetAllDungeons(ctx, false);
    int acceptedExceptions = 0;
    // Every song host armed and Child Zelda skipped: Impa's song is then a creation give.
    for (int forced = -1; forced <= 1; forced++) {
        for (int songs = RO_SONG_SHUFFLE_OFF; songs <= RO_SONG_SHUFFLE_ANYWHERE; songs++) {
            Combo_SongHostsForceForTest(forced);
            HrSetOptions(ctx, songs, 1, 0, 0);
            std::vector<RandomizerCheck> listed(std::begin(kCreationGives), std::end(kCreationGives));
            listed.insert(listed.end(), std::begin(kChestGameChecks), std::end(kChestGameChecks));
            listed.insert(listed.end(), fish.begin(), fish.end());
            for (RandomizerCheck rc : listed) {
                if (OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)rc) != 0) {
                    acceptedExceptions++;
                    std::printf("[TEST]   e: override %d, songs %d: step 4's exception %d (%s) is accepted\n", forced,
                                songs, (int)rc,
                                RealLocation(rc) != nullptr ? RealLocation(rc)->GetName().c_str() : "?");
                }
            }
        }
    }
    HR_CHECK(acceptedExceptions == 0, "e: %d accepted rows are step 4's creation gives, chest game or pond fish\n",
             acceptedExceptions);

    // Impa's song is a creation give only while Child Zelda is skipped: armed
    // and not skipped, the song branch accepts it, as before step 6.
    Combo_SongHostsForceForTest(1);
    HrSetOptions(ctx, RO_SONG_SHUFFLE_SONG_LOCATIONS, 0, 0, 0);
    HR_CHECK(OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)RC_SONG_FROM_IMPA) == 1,
             "e: Impa's song, not given at creation, is refused\n");
    Combo_SongHostsForceForTest(-1);

    // The step 4 exceptions the predicate accepts today, each with why:
    //  - the Silver Gauntlets chest (exception 1, a textbox check): a chest, and
    //    its check-keyed receive runs for a foreign host since #1602;
    //  - the bean salesman (exception 4): unshuffled, his vanilla item is placed
    //    before the fill, so the coordinator never offers him; shuffled, his
    //    sale sets his flag (#800 pass 2).
    // The other three textbox checks are NPC and minigame rows, denied.
    HR_CHECK(OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)RC_SPIRIT_TEMPLE_SILVER_GAUNTLETS_CHEST) == 1 &&
                 OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)kBeanSalesman) == 1,
             "e: the Silver Gauntlets chest and the bean salesman are accepted today\n");
    int deniedTextbox = 0;
    for (RandomizerCheck rc : kTextboxChecks) {
        deniedTextbox +=
            rc != RC_SPIRIT_TEMPLE_SILVER_GAUNTLETS_CHEST && OoT_ComboLogic_TestHostAcceptsForeign((uint16_t)rc) == 0
                ? 1
                : 0;
    }
    HR_CHECK(deniedTextbox == 3, "e: %d of the three NPC and minigame textbox checks are denied\n", deniedTextbox);
}

} // namespace

/** @return 0 when every leg holds, 1 otherwise. */
extern "C" int OoT_HostReasons_Run(void) {
    std::printf("[TEST] oot-host-reasons: the Ocarina of Time host predicate is \"accepted unless a reason denies "
                "it\" and answers as before, plus step 7's world pickups (#1600 steps 6 and 7)\n");
    sHrFailures = 0;
    if (OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext == nullptr) {
        std::printf("[TEST] FAIL (oot-host-reasons): needs OTRGlobals' randomizer context\n");
        return 1;
    }
    Rando::Context& ctx = *OTRGlobals::Instance->gRandoContext;
    if (Rando::Context::GetInstance().get() != &ctx) {
        std::printf("[TEST] FAIL (oot-host-reasons): Rando::Context::GetInstance() is not OTRGlobals' context, so "
                    "the predicate and this row would read different options\n");
        return 1;
    }
    if (OoT_ComboLogic_TestEnsureLocationTable() != 0) {
        std::printf("[TEST] FAIL (oot-host-reasons): the location table could not be filled\n");
        return 1;
    }

    // Set aside: the options, the override and the dungeons.
    uint8_t options[kHrOptionCount] = {};
    for (int i = 0; i < kHrOptionCount; i++) {
        options[i] = ctx.GetOption(kHrOptions[i]).Get();
    }
    const int overrideBefore = Combo_SongHostsTestOverride();
    std::vector<bool> mq;
    for (Rando::DungeonInfo* dungeon : ctx.GetDungeons()->GetDungeonList()) {
        mq.push_back(dungeon != nullptr && dungeon->IsMQ());
    }

    std::vector<int> reasons((size_t)RC_MAX, -1);
    for (int id = 0; id < (int)RC_MAX; id++) {
        reasons[(size_t)id] = OoT_ComboLogic_TestHostReason((uint16_t)id);
    }

    HrLegOldPredicate(ctx, reasons);
    HrLegCounts(reasons);
    HrLegAccepted(reasons);
    HrLegUnclassified();
    HrLegExceptions(ctx);

    // Everything back.
    for (int i = 0; i < kHrOptionCount; i++) {
        ctx.GetOption(kHrOptions[i]).Set(options[i]);
    }
    Combo_SongHostsForceForTest(overrideBefore);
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

    if (sHrFailures != 0) {
        std::printf("[TEST] FAIL (oot-host-reasons): %d failure(s)\n", sHrFailures);
        return 1;
    }
    std::printf("[TEST] PASS: oot-host-reasons\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
