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
 * Red before: the row did not exist. Every leg reads the real tables and the
 * real resolvers, so a table edit that breaks the contract turns it red.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block (see oot_shared_kokiri_sword_test.cpp).
#include <z64.h>

#include "context.h"
#include "game.h"

#include "soh/OTRGlobals.h"
#include "soh/Enhancements/randomizer/randomizer.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/item_location.h"
#include "soh/Enhancements/randomizer/dungeon.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

// Enhancements/randomizer/hook_handlers.cpp: the arming handlers' resolvers.
RandomizerCheck GetRandomizerCheckFromFlag(int16_t flagType, int16_t flag);
RandomizerCheck GetRandomizerCheckFromSceneFlag(int16_t sceneNum, int16_t flagType, int16_t flag);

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

// ---- the world, set aside and put back ---------------------------------------

struct WorldAside {
    std::vector<bool> mq;
    explicit WorldAside(Rando::Context& ctx) {
        for (Rando::DungeonInfo* dungeon : ctx.GetDungeons()->GetDungeonList()) {
            mq.push_back(dungeon != nullptr && dungeon->IsMQ());
        }
    }
    void Restore(Rando::Context& ctx) const {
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

    world.Restore(ctx);
    if (sFailures != 0) {
        std::printf("[TEST] FAIL (oot-host-contract-sweep): %d failure(s)\n", sFailures);
        return 1;
    }
    std::printf("[TEST] PASS: oot-host-contract-sweep\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
