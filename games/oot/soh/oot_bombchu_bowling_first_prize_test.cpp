/**
 * @file oot_bombchu_bowling_first_prize_test.cpp
 * ROM-free, display-free lock for the #1925 backport (slice of #1753; SoH
 * ca0a17cfe, upstream PR 7070). CTest label "redship", row
 * OoTBombchuBowlingFirstPrize in CMake/SingleExecutable.cmake, dispatch
 * "oot-bombchu-bowling-first-prize" in src/common/test_runner.cpp.
 *
 * WHY. Bombchu Bowling's First Prize option sets EnBomBowlMan::prizeSelect
 * before the vanilla roll on non-randomizer files, and the randomizer's
 * prize-select and prize-order logic moves out of z_en_bom_bowl_man.c into
 * RandomizerOnVanillaBehaviorHandler under VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT
 * and VB_SET_BOMBCHU_BOWLING_PRIZE.
 *
 * WHAT IT DRIVES. BombchuBowling.cpp's ShipInit registrars under "*",
 * CustomizeBombchuBowling, BombchuBowlingFirstPrize and "IS_RANDO", then
 * the REAL GameInteractor_Should dispatch and RandomizerOnVanillaBehaviorHandler.
 * State saved and restored on pass or fail: the two CVars (cleared when unset),
 * OoT_gPlayState, gSaveContext.ship.quest.id, gSaveContext.itemGetInf, the
 * BombchuBowling.cpp hooks and the current game. The row does not reach the
 * three actor call sites in z_en_bom_bowl_man.c.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under
// C++ (see oot_minigame_hookify_test.cpp).
#include <z64.h>

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/enhancementTypes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

#include <climits>
#include <cstdio>
#include <cstring>
#include <string>

extern "C" {
#include "src/overlays/actors/ovl_En_Bom_Bowl_Man/z_en_bom_bowl_man.h"
extern SaveContext gSaveContext;
extern PlayState* OoT_gPlayState;
}

void RandomizerOnVanillaBehaviorHandler(GIVanillaBehavior id, bool* should, va_list originalArgs);

namespace {

#define BFP_ASSERT(cond, msg)                                                                        \
    do {                                                                                             \
        if (!(cond)) {                                                                               \
            printf("[TEST] oot-bombchu-bowling-first-prize: FAIL: %s (%s:%d)\n", msg, __FILE__,      \
                   __LINE__);                                                                        \
            return 1;                                                                                \
        }                                                                                            \
    } while (0)

const char* const kBfpCustomize = CVAR_ENHANCEMENT("CustomizeBombchuBowling");
const char* const kBfpFirstPrize = CVAR_ENHANCEMENT("BombchuBowlingFirstPrize");
constexpr int kBfpUnset = INT_MIN;

PlayState sBfpPlay;
EnBomBowlMan sBfpBowlMan;

struct BfpSiteExpect {
    const char* key;
    int count;
};

struct BfpHookGuard {
    HOOK_ID id = 0;
    ~BfpHookGuard() {
        if (id != 0) {
            GameInteractor::Instance->UnregisterGameHook<GameInteractor::OnVanillaBehavior>(id);
        }
    }
    void Release() {
        if (id != 0) {
            GameInteractor::Instance->UnregisterGameHook<GameInteractor::OnVanillaBehavior>(id);
            id = 0;
        }
    }
};

bool BfpEndsWith(const std::string& s, const char* suffix) {
    const size_t n = strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

bool BfpIsSiteOf(const ShipInitEntry& entry, const char* file) {
    return BfpEndsWith(entry.registeredAt.file_name(), file);
}

int BfpCountSites(const char* file, const char* key) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (BfpIsSiteOf(entry, file)) {
            found++;
        }
    }
    return found;
}

void BfpRunSitesUnder(const char* key) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (BfpIsSiteOf(entry, "BombchuBowling.cpp")) {
            entry.initFunc();
        }
    }
}

void BfpSetItemGetInf(s32 flag, bool value) {
    const u16 mask = static_cast<u16>(1u << (flag & 0xF));
    if (value) {
        gSaveContext.itemGetInf[flag >> 4] |= mask;
    } else {
        gSaveContext.itemGetInf[flag >> 4] &= static_cast<u16>(~mask);
    }
}

void BfpResetFixtures() {
    memset(&sBfpPlay, 0, sizeof(sBfpPlay));
    memset(&sBfpBowlMan, 0, sizeof(sBfpBowlMan));
    // Any scene but the bowling alley: the cucco registrars kill cuccos only there.
    sBfpPlay.sceneNum = SCENE_HYRULE_FIELD;
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    memset(gSaveContext.itemGetInf, 0, sizeof(gSaveContext.itemGetInf));
}

void BfpBeginLeg() {
    CVarClear(kBfpCustomize);
    CVarClear(kBfpFirstPrize);
    BfpResetFixtures();
    BfpRunSitesUnder("*");
}

int BfpRunLegs() {
    // (R) Registrars.
    const BfpSiteExpect expectedSites[] = {
        { "*", 4 },
        { kBfpCustomize, 4 },
        { kBfpFirstPrize, 1 },
        { "IS_RANDO", 1 },
    };
    for (const auto& site : expectedSites) {
        char msg[160];
        snprintf(msg, sizeof(msg), "(R) BombchuBowling.cpp: %d registrar(s) expected under key \"%s\"", site.count,
                 site.key);
        BFP_ASSERT(BfpCountSites("BombchuBowling.cpp", site.key) == site.count, msg);
    }

    // (0) Precondition.
    BfpBeginLeg();
    sBfpBowlMan.prizeSelect = 77;
    BFP_ASSERT(GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT, true, &sBfpBowlMan),
               "(0): a randomizer VB handler is already registered");
    BFP_ASSERT(sBfpBowlMan.prizeSelect == 77, "(0): prizeSelect changed with options off");

    // (A) Master off.
    BfpBeginLeg();
    CVarSetInteger(kBfpFirstPrize, static_cast<int>(BOWLING_FIRST_PRIZE_HEART_PIECE));
    BfpRunSitesUnder(kBfpFirstPrize);
    sBfpBowlMan.prizeSelect = 77;
    BFP_ASSERT(GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT, true, &sBfpBowlMan),
               "(A): First Prize armed with CustomizeBombchuBowling off");
    BFP_ASSERT(sBfpBowlMan.prizeSelect == 77, "(A): prizeSelect changed with CustomizeBombchuBowling off");

    // (B) Random.
    BfpBeginLeg();
    CVarSetInteger(kBfpCustomize, 1);
    CVarSetInteger(kBfpFirstPrize, static_cast<int>(BOWLING_FIRST_PRIZE_RANDOM));
    BfpRunSitesUnder(kBfpFirstPrize);
    sBfpBowlMan.prizeSelect = 77;
    BFP_ASSERT(GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT, true, &sBfpBowlMan),
               "(B): Random option overrode vanilla prizeSelect");
    BFP_ASSERT(sBfpBowlMan.prizeSelect == 77, "(B): prizeSelect changed when First Prize is Random");

    // (C) Each prize.
    BfpBeginLeg();
    CVarSetInteger(kBfpCustomize, 1);
    struct PrizePair {
        int option;
        s16 expectedSelect;
    };
    const PrizePair prizePairs[] = {
        { static_cast<int>(BOWLING_FIRST_PRIZE_BOMB_BAG), 0 },
        { static_cast<int>(BOWLING_FIRST_PRIZE_PURPLE_RUPEE), 1 },
        { static_cast<int>(BOWLING_FIRST_PRIZE_BOMBCHUS), 2 },
        { static_cast<int>(BOWLING_FIRST_PRIZE_HEART_PIECE), 3 },
        { static_cast<int>(BOWLING_FIRST_PRIZE_BOMBS), 4 },
    };
    for (const auto& pair : prizePairs) {
        CVarSetInteger(kBfpFirstPrize, pair.option);
        BfpRunSitesUnder(kBfpFirstPrize);
        sBfpBowlMan.prizeSelect = 77;
        BFP_ASSERT(!GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT, true, &sBfpBowlMan),
                   "(C): First Prize hook did not override vanilla roll");
        BFP_ASSERT(sBfpBowlMan.prizeSelect == pair.expectedSelect,
                   "(C): prizeSelect did not match the selected First Prize");
    }

    // (D) Randomizer files.
    BfpBeginLeg();
    CVarSetInteger(kBfpCustomize, 1);
    CVarSetInteger(kBfpFirstPrize, static_cast<int>(BOWLING_FIRST_PRIZE_HEART_PIECE));
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    BfpRunSitesUnder("IS_RANDO");
    sBfpBowlMan.prizeSelect = 77;
    BFP_ASSERT(GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT, true, &sBfpBowlMan),
               "(D): First Prize stayed armed on QUEST_RANDOMIZER");
    BFP_ASSERT(sBfpBowlMan.prizeSelect == 77, "(D): prizeSelect changed on QUEST_RANDOMIZER");

    gSaveContext.ship.quest.id = QUEST_NORMAL;
    BfpRunSitesUnder("IS_RANDO");
    sBfpBowlMan.prizeSelect = 77;
    BFP_ASSERT(!GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT, true, &sBfpBowlMan),
               "(D): First Prize did not re-arm on QUEST_NORMAL");
    BFP_ASSERT(sBfpBowlMan.prizeSelect == 3, "(D): prizeSelect did not become 3 on QUEST_NORMAL");

    // (E) The randomizer's prize order.
    BfpBeginLeg();
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    BfpHookGuard randoHook;
    randoHook.id = GameInteractor::Instance->RegisterGameHook<GameInteractor::OnVanillaBehavior>(
        RandomizerOnVanillaBehaviorHandler);

    // (E1) Prize select forced to 0.
    sBfpBowlMan.prizeSelect = 77;
    BFP_ASSERT(!GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT, true, &sBfpBowlMan),
               "(E1): rando VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT did not override");
    BFP_ASSERT(sBfpBowlMan.prizeSelect == 0, "(E1): rando prizeSelect is not 0");

    // (E2) Unclaimed flags: selects 0..4 yield the randomizer prize order.
    BfpSetItemGetInf(ITEMGETINF_11, false);
    BfpSetItemGetInf(ITEMGETINF_12, false);
    const s16 expectedUnclaimed[5] = {
        EXITEM_BOMB_BAG_BOWLING, EXITEM_HEART_PIECE_BOWLING, EXITEM_BOMBCHUS_BOWLING,
        EXITEM_PURPLE_RUPEE_BOWLING, EXITEM_BOMBS_BOWLING,
    };
    for (s16 select = 0; select < 5; select++) {
        sBfpBowlMan.prizeSelect = select;
        s16 prize = -1;
        BFP_ASSERT(!GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE, true, &sBfpBowlMan, &prize),
                   "(E2): rando VB_SET_BOMBCHU_BOWLING_PRIZE did not override");
        BFP_ASSERT(prize == expectedUnclaimed[select], "(E2): rando prize mismatch");
    }

    // (E3) Claimed flags: selects 0 and 1 both fall back to Purple Rupee.
    BfpSetItemGetInf(ITEMGETINF_11, true);
    BfpSetItemGetInf(ITEMGETINF_12, true);
    for (s16 select = 0; select < 2; select++) {
        sBfpBowlMan.prizeSelect = select;
        s16 prize = -1;
        BFP_ASSERT(!GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE, true, &sBfpBowlMan, &prize),
                   "(E3): rando VB_SET_BOMBCHU_BOWLING_PRIZE did not override");
        BFP_ASSERT(prize == EXITEM_PURPLE_RUPEE_BOWLING, "(E3): claimed prize did not fall back to Purple Rupee");
    }

    randoHook.Release();

    // (F) Off again (flushes the deferred unregistration).
    BfpBeginLeg();
    sBfpBowlMan.prizeSelect = 77;
    BFP_ASSERT(GameInteractor_Should(VB_SET_BOMBCHU_BOWLING_PRIZE_SELECT, true, &sBfpBowlMan),
               "(F): hook stayed active after options off and unregistration");
    BFP_ASSERT(sBfpBowlMan.prizeSelect == 77, "(F): prizeSelect changed after options off");

    return 0;
}

} // namespace

extern "C" int OoT_BombchuBowlingFirstPrize_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    // The GameInteractor dispatch is gated off only under GAME_MM.
    Context_SetCurrentGame(GAME_OOT);

    const int savedCustomize = CVarGetInteger(kBfpCustomize, kBfpUnset);
    const int savedFirstPrize = CVarGetInteger(kBfpFirstPrize, kBfpUnset);
    PlayState* const savedPlayState = OoT_gPlayState;
    const u8 savedQuestId = gSaveContext.ship.quest.id;
    u16 savedItemGetInf[4];
    memcpy(savedItemGetInf, gSaveContext.itemGetInf, sizeof(savedItemGetInf));

    OoT_gPlayState = &sBfpPlay;
    const int rc = BfpRunLegs();

    if (savedCustomize == kBfpUnset) {
        CVarClear(kBfpCustomize);
    } else {
        CVarSetInteger(kBfpCustomize, savedCustomize);
    }
    if (savedFirstPrize == kBfpUnset) {
        CVarClear(kBfpFirstPrize);
    } else {
        CVarSetInteger(kBfpFirstPrize, savedFirstPrize);
    }
    OoT_gPlayState = savedPlayState;
    gSaveContext.ship.quest.id = savedQuestId;
    memcpy(gSaveContext.itemGetInf, savedItemGetInf, sizeof(gSaveContext.itemGetInf));
    BfpRunSitesUnder("*");
    Context_SetCurrentGame(prevGame);

    if (rc == 0) {
        printf("[TEST] oot-bombchu-bowling-first-prize: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
