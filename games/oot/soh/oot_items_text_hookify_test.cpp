/**
 * @file oot_items_text_hookify_test.cpp
 * ROM-free, display-free lock for the #1753 items/text hookify backport (SoH
 * e628cf057, upstream PR 7209; d9ebce9f9, upstream PR 6278; 412b60a02,
 * upstream PR 6520; b81d47d79, upstream PR 6881). CTest label "redship", row
 * OoTItemsTextHookify in CMake/SingleExecutable.cmake, dispatch
 * "oot-items-text-hookify" in src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. Each of the four hook files' ShipInit registrars
 * (Items/BlueFireArrows.cpp, Items/AdditionalReticles.cpp, Text/TextSpeed.cpp,
 * Text/BetterOwl.cpp), found in ShipInit::GetAll() by registration site, then
 * the REAL GameInteractor_Should dispatch over zeroed static game structs.
 *
 * THE LEGS.
 *   (R) Registrars present under "*" and each expected key.
 *   (off) All six keys cleared (first and last): every answer is the default
 *         passed in and no stand-in field changes.
 *   (1) Blue Fire Arrows: dmgFlags & DMG_ARROW_ICE on cylinder1/cylinder2 ->
 *       true; old CheckAC pointer with null acHitInfo -> false; DMG_ARROW_FIRE
 *       -> false.
 *   (2) Reticles: VB_DRAW_ADDITIONAL_RETICLES hook count tracks BowReticle and
 *       BoomerangReticle; Hookshot held (true), Bow with null heldActor (false),
 *       and Boomerang with BoomerangReticle off (false) confirm the hook never
 *       overrides the result.
 *   (3) Text Speed 3: fast crawl (normal & clamped), slow crawl, quicktext,
 *       softlock fix.
 *   (4) Text Speed 6: instant crawl sets textDrawPos = decodedTextLen + 1.
 *   (5) Text Speed 1, Slow Text Speed 3: slow crawl timer steps, quicktext
 *       returns default.
 *   (6) Better Owl on: textId 0x2066 sets choiceIndex 1; 0x1234 leaves 0.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++.
#include <z64.h>
#include "overlays/actors/ovl_Bg_Ice_Shelter/z_bg_ice_shelter.h"

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

#include <climits>
#include <cstdio>
#include <cstring>
#include <string>

extern "C" {
extern SaveContext gSaveContext;
extern PlayState* OoT_gPlayState;
}

namespace {

#define ITH_ASSERT(cond, ...)                                 \
    do {                                                      \
        if (!(cond)) {                                        \
            printf("[TEST] FAIL (oot-items-text-hookify): "); \
            printf(__VA_ARGS__);                              \
            printf(" (%s:%d)\n", __FILE__, __LINE__);         \
            return 1;                                         \
        }                                                     \
    } while (0)

const char* const kBlueFireKey = CVAR_ENHANCEMENT("BlueFireArrows");
const char* const kBowReticleKey = CVAR_ENHANCEMENT("BowReticle");
const char* const kBoomerangReticleKey = CVAR_ENHANCEMENT("BoomerangReticle");
const char* const kTextSpeedKey = CVAR_ENHANCEMENT("TextSpeed");
const char* const kSlowTextSpeedKey = CVAR_ENHANCEMENT("SlowTextSpeed");
const char* const kBetterOwlKey = CVAR_ENHANCEMENT("BetterOwl");

const char* const kAllKeys[] = {
    kBlueFireKey, kBowReticleKey, kBoomerangReticleKey, kTextSpeedKey, kSlowTextSpeedKey, kBetterOwlKey,
};
constexpr int kAllKeyCount = 6;
constexpr int kUnset = INT_MIN;

const char* const kBlueFireFile = "BlueFireArrows.cpp";
const char* const kReticlesFile = "AdditionalReticles.cpp";
const char* const kTextSpeedFile = "TextSpeed.cpp";
const char* const kBetterOwlFile = "BetterOwl.cpp";

struct SiteExpect {
    const char* file;
    const char* key;
    int count;
};

const SiteExpect kSites[] = {
    { kBlueFireFile, "*", 1 },  { kBlueFireFile, "IS_RANDO", 1 },     { kBlueFireFile, kBlueFireKey, 1 },
    { kReticlesFile, "*", 1 },  { kReticlesFile, kBowReticleKey, 1 }, { kReticlesFile, kBoomerangReticleKey, 1 },
    { kTextSpeedFile, "*", 1 }, { kTextSpeedFile, kTextSpeedKey, 1 }, { kTextSpeedFile, kSlowTextSpeedKey, 1 },
    { kBetterOwlFile, "*", 1 }, { kBetterOwlFile, kBetterOwlKey, 1 },
};

PlayState sPlay;
Player sPlayer;
BgIceShelter sShelter;
ColliderInfo sHitInfo;
Actor sArrow;
Actor sArrowIce;

bool IsSiteOf(const ShipInitEntry& entry, const char* want) {
    const std::string file = entry.registeredAt.file_name();
    const size_t n = strlen(want);
    if (file.size() < n || file.compare(file.size() - n, n, want) != 0) {
        return false;
    }
    return file.size() == n || file[file.size() - n - 1] == '/' || file[file.size() - n - 1] == '\\';
}

bool IsRowSite(const ShipInitEntry& entry) {
    return IsSiteOf(entry, kBlueFireFile) || IsSiteOf(entry, kReticlesFile) || IsSiteOf(entry, kTextSpeedFile) ||
           IsSiteOf(entry, kBetterOwlFile);
}

int CountSites(const char* file, const char* key) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (IsSiteOf(entry, file)) {
            found++;
        }
    }
    return found;
}

void RunSitesUnder(const char* key) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (IsRowSite(entry)) {
            entry.initFunc();
        }
    }
}

void ClearAllKeys() {
    for (int i = 0; i < kAllKeyCount; i++) {
        CVarClear(kAllKeys[i]);
    }
}

void ResetFixtures() {
    memset(&sPlay, 0, sizeof(sPlay));
    memset(&sPlayer, 0, sizeof(sPlayer));
    memset(&sShelter, 0, sizeof(sShelter));
    memset(&sHitInfo, 0, sizeof(sHitInfo));
    memset(&sArrow, 0, sizeof(sArrow));
    memset(&sArrowIce, 0, sizeof(sArrowIce));
}

void BeginLeg() {
    ClearAllKeys();
    RunSitesUnder("*");
    ResetFixtures();
}

size_t ReticleHookCount() {
    GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, false, &sPlayer);
    return GameInteractor::RegisteredGameHooks<
               GameInteractor::OnVanillaBehavior>::functionsForID[VB_DRAW_ADDITIONAL_RETICLES]
        .size();
}

int CheckOffLeg(const char* label) {
    BeginLeg();
    sPlay.msgCtx.textDrawPos = 12;
    sPlay.msgCtx.textDelay = 2;
    sPlay.msgCtx.textDelayTimer = 5;
    sPlay.msgCtx.decodedTextLen = 40;
    sPlay.msgCtx.msgMode = MSGMODE_TEXT_DISPLAYING;
    sPlay.msgCtx.textId = 0x2066;
    sPlay.msgCtx.choiceIndex = 0;

    ITH_ASSERT(!GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter), "%s: VB_BG_ICE_SHELTER_MELT changed",
               label);
    ITH_ASSERT(GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, true, &sPlayer),
               "%s: VB_DRAW_ADDITIONAL_RETICLES(true) changed", label);
    ITH_ASSERT(!GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, false, &sPlayer),
               "%s: VB_DRAW_ADDITIONAL_RETICLES(false) changed", label);
    ITH_ASSERT(!GameInteractor_Should(VB_ENABLE_QUICKTEXT, false, 10), "%s: VB_ENABLE_QUICKTEXT(false) changed", label);
    ITH_ASSERT(GameInteractor_Should(VB_ENABLE_QUICKTEXT, true, 10), "%s: VB_ENABLE_QUICKTEXT(true) changed", label);
    ITH_ASSERT(!GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, false, 9),
               "%s: VB_FIX_TEXT_SPEED_SOFTLOCK(false) changed", label);
    ITH_ASSERT(GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, true, 15),
               "%s: VB_FIX_TEXT_SPEED_SOFTLOCK(true) changed", label);
    ITH_ASSERT(!GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10), "%s: VB_TEXT_CRAWL_FASTER(false) changed",
               label);
    ITH_ASSERT(!GameInteractor_Should(VB_OWL_CHOOSE_BETTER, false), "%s: VB_OWL_CHOOSE_BETTER(false) changed", label);

    ITH_ASSERT(sPlay.msgCtx.textDrawPos == 12 && sPlay.msgCtx.textDelay == 2 && sPlay.msgCtx.textDelayTimer == 5 &&
                   sPlay.msgCtx.decodedTextLen == 40 && sPlay.msgCtx.msgMode == MSGMODE_TEXT_DISPLAYING &&
                   sPlay.msgCtx.textId == 0x2066 && sPlay.msgCtx.choiceIndex == 0,
               "%s: stand-in msgCtx field mutated with options off", label);
    return 0;
}

int RunLegs() {
    // (R) Registrars
    for (const auto& site : kSites) {
        const int count = CountSites(site.file, site.key);
        ITH_ASSERT(count == site.count, "%s: expected %d registrar(s) under \"%s\", got %d", site.file, site.count,
                   site.key, count);
    }

    // (off) before
    if (CheckOffLeg("(off, before)") != 0) {
        return 1;
    }

    // (1) Blue Fire Arrows, key on
    BeginLeg();
    CVarSetInteger(kBlueFireKey, 1);
    RunSitesUnder(kBlueFireKey);

    sHitInfo.toucher.dmgFlags = DMG_ARROW_ICE;
    sShelter.cylinder1.info.acHitInfo = &sHitInfo;
    sShelter.cylinder1.base.ac = NULL;
    ITH_ASSERT(GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter),
               "(1a): cylinder1 ice arrow hit did not melt");

    ResetFixtures();
    sHitInfo.toucher.dmgFlags = DMG_ARROW_ICE;
    sShelter.cylinder2.info.acHitInfo = &sHitInfo;
    ITH_ASSERT(GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter),
               "(1b): cylinder2 ice arrow hit did not melt");

    ResetFixtures();
    sArrow.id = ACTOR_EN_ARROW;
    sArrowIce.id = ACTOR_ARROW_ICE;
    sArrow.child = &sArrowIce;
    sShelter.cylinder1.base.ac = &sArrow;
    ITH_ASSERT(!GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter),
               "(1c): legacy CheckAC pointer melted without acHitInfo");

    ResetFixtures();
    sHitInfo.toucher.dmgFlags = DMG_ARROW_FIRE;
    sShelter.cylinder1.info.acHitInfo = &sHitInfo;
    ITH_ASSERT(!GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter), "(1d): DMG_ARROW_FIRE melted red ice");

    // (2) Reticles
    BeginLeg();
    const size_t baseReticleHooks = ReticleHookCount();

    CVarSetInteger(kBowReticleKey, 1);
    RunSitesUnder(kBowReticleKey);
    ITH_ASSERT(ReticleHookCount() == baseReticleHooks + 1, "(2): BowReticle did not register 1 hook");

    CVarClear(kBowReticleKey);
    CVarSetInteger(kBoomerangReticleKey, 1);
    RunSitesUnder(kBoomerangReticleKey);
    ITH_ASSERT(ReticleHookCount() == baseReticleHooks + 1, "(2): BoomerangReticle did not register 1 hook");

    CVarClear(kBoomerangReticleKey);
    RunSitesUnder(kBoomerangReticleKey);
    ITH_ASSERT(ReticleHookCount() == baseReticleHooks, "(2): cleared reticle keys did not unregister hook");

    CVarSetInteger(kBowReticleKey, 1);
    RunSitesUnder(kBowReticleKey);
    ResetFixtures();
    sPlayer.heldActor = NULL;

    // The hook never overrides the result (*should stays unchanged).
    sPlayer.heldItemAction = PLAYER_IA_HOOKSHOT;
    ITH_ASSERT(GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, true, &sPlayer),
               "(2): Hookshot held did not keep true");

    // The hook never overrides the result (*should stays unchanged).
    sPlayer.heldItemAction = PLAYER_IA_BOW;
    ITH_ASSERT(!GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, false, &sPlayer),
               "(2): Bow with null heldActor changed false");

    // The hook never overrides the result (*should stays unchanged).
    sPlayer.heldItemAction = PLAYER_IA_BOOMERANG;
    ITH_ASSERT(!GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, false, &sPlayer),
               "(2): Boomerang with BoomerangReticle off changed false");

    // (3) Text Speed 3 (Slow Text Speed unset -> follows 3)
    BeginLeg();
    CVarSetInteger(kTextSpeedKey, 3);
    RunSitesUnder(kTextSpeedKey);

    sPlay.msgCtx.textDelay = 0;
    sPlay.msgCtx.decodedTextLen = 40;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10) && sPlay.msgCtx.textDrawPos == 13,
               "(3): fast crawl expected true and textDrawPos 13");

    sPlay.msgCtx.decodedTextLen = 11;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10) && sPlay.msgCtx.textDrawPos == 12,
               "(3): clamped fast crawl expected true and textDrawPos 12");

    sPlay.msgCtx.textDelay = 2;
    sPlay.msgCtx.textDelayTimer = 5;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10) && sPlay.msgCtx.textDelayTimer == 2,
               "(3): slow crawl timer 5 expected true and 2");

    sPlay.msgCtx.textDelayTimer = 0;
    ITH_ASSERT(!GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10), "(3): slow crawl timer 0 expected false");

    sPlay.msgCtx.msgMode = MSGMODE_TEXT_DISPLAYING;
    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(GameInteractor_Should(VB_ENABLE_QUICKTEXT, false, 10), "(3): quicktext i=10 expected true");
    ITH_ASSERT(!GameInteractor_Should(VB_ENABLE_QUICKTEXT, false, 5), "(3): quicktext i=5 expected false");

    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, false, 9) && sPlay.msgCtx.textDrawPos == 9,
               "(3): softlock default false next 9 expected true and 9");
    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(!GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, true, 12),
               "(3): softlock default true next 12 expected false");
    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, true, 15) && sPlay.msgCtx.textDrawPos == 15,
               "(3): softlock default true next 15 expected true and 15");

    // (4) Text Speed 6
    BeginLeg();
    CVarSetInteger(kTextSpeedKey, 6);
    RunSitesUnder(kTextSpeedKey);
    sPlay.msgCtx.decodedTextLen = 25;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 0) && sPlay.msgCtx.textDrawPos == 26,
               "(4): instant crawl expected true and decodedTextLen + 1");

    // (5) Text Speed 1, Slow Text Speed 3
    BeginLeg();
    CVarSetInteger(kTextSpeedKey, 1);
    CVarSetInteger(kSlowTextSpeedKey, 3);
    RunSitesUnder(kSlowTextSpeedKey);

    sPlay.msgCtx.textDelayTimer = 5;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 0) && sPlay.msgCtx.textDelayTimer == 2,
               "(5): timer 5 expected true and 2");
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 0) && sPlay.msgCtx.textDelayTimer == 0,
               "(5): timer 2 expected true and 0");
    ITH_ASSERT(!GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 0), "(5): timer 0 expected false");

    sPlay.msgCtx.msgMode = MSGMODE_TEXT_DISPLAYING;
    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(!GameInteractor_Should(VB_ENABLE_QUICKTEXT, false, 10), "(5): quicktext false changed");
    ITH_ASSERT(GameInteractor_Should(VB_ENABLE_QUICKTEXT, true, 10), "(5): quicktext true changed");

    // (6) Better Owl on
    BeginLeg();
    CVarSetInteger(kBetterOwlKey, 1);
    RunSitesUnder(kBetterOwlKey);

    sPlay.msgCtx.textId = 0x2066;
    sPlay.msgCtx.choiceIndex = 0;
    GameInteractor_Should(VB_OWL_CHOOSE_BETTER, false);
    ITH_ASSERT(sPlay.msgCtx.choiceIndex == 1, "(6): textId 0x2066 did not set choiceIndex 1");

    sPlay.msgCtx.textId = 0x1234;
    sPlay.msgCtx.choiceIndex = 0;
    GameInteractor_Should(VB_OWL_CHOOSE_BETTER, false);
    ITH_ASSERT(sPlay.msgCtx.choiceIndex == 0, "(6): textId 0x1234 changed choiceIndex");

    // (off) after
    if (CheckOffLeg("(off, after)") != 0) {
        return 1;
    }

    return 0;
}

} // namespace

extern "C" int OoT_ItemsTextHookify_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    Context_SetCurrentGame(GAME_OOT);

    int saved[kAllKeyCount];
    for (int i = 0; i < kAllKeyCount; i++) {
        saved[i] = CVarGetInteger(kAllKeys[i], kUnset);
    }
    PlayState* const savedPlayState = OoT_gPlayState;
    const u8 savedQuestId = gSaveContext.ship.quest.id;

    OoT_gPlayState = &sPlay;
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    const int rc = RunLegs();

    for (int i = 0; i < kAllKeyCount; i++) {
        if (saved[i] == kUnset) {
            CVarClear(kAllKeys[i]);
        } else {
            CVarSetInteger(kAllKeys[i], saved[i]);
        }
    }
    OoT_gPlayState = savedPlayState;
    gSaveContext.ship.quest.id = savedQuestId;
    RunSitesUnder("*");
    Context_SetCurrentGame(prevGame);

    if (rc == 0) {
        printf("[TEST] oot-items-text-hookify: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
