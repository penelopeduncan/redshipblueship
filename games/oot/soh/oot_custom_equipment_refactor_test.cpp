/**
 * @file oot_custom_equipment_refactor_test.cpp
 * ROM-free, display-free lock for #1924 (Custom equipment rewrite with tunic hands
 * and bottle contents: SoH bf37645d7 / upstream PR 6542, 0e5083931 / upstream PR 6708,
 * e9bdda9c8 / upstream PR 6779, 6a5172019 / upstream PR 6754, cb215ede8 / upstream PR 6780).
 * CTest label "redship", row OoTCustomEquipmentRefactor in CMake/SingleExecutable.cmake,
 * dispatch "oot-custom-equipment-refactor" in src/common/test_runner.cpp.
 *
 * THE LEGS.
 *   (0) Registration: customequipment.cpp appears once under "*" and once under
 *       CVAR_SETTING("AltAssets") in ShipInit::GetAll().
 *   (1) Milk handler on (AltAssets=1): PLAYER_IA_BOTTLE_MILK_FULL overrides should
 *       to false and sets PLAYER_IA_BOTTLE_MILK_HALF; PLAYER_IA_BOTTLE_FISH stays true.
 *   (2) Milk handler off (AltAssets=0): PLAYER_IA_BOTTLE_MILK_FULL stays true and
 *       keeps PLAYER_IA_BOTTLE_MILK_FULL.
 *   (3) Pause dispatch: Player_OverrideLimbDrawPause dispatches
 *       VB_PLAYER_OVERRIDE_LIMB_DRAW_PAUSE with PLAYER_LIMB_L_HAND and &play.
 *   (4) Gameplay dispatch: OoT_Player_OverrideLimbDrawGameplayFirstPerson and
 *       OoT_Player_OverrideLimbDrawGameplayDefault dispatch
 *       VB_PLAYER_OVERRIDE_LIMB_DRAW with PLAYER_LIMB_TORSO, &player, and &play.
 *   (5) Cosmetics Editor hook (bf37645d7): OnAssetAltChange executes
 *       ApplyOrResetCustomGfxPatches(true).
 *   (6) Compile-time: all six new VB ids sit after VB_HAKA_HUTA_SPAWN_REDEAD.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++.
#include <z64.h>
#include "global.h"
#include "variables.h"
#include "macros.h"
#include "functions.h"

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
extern PlayState* OoT_gPlayState;
s32 Player_OverrideLimbDrawPause(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot, void* arg);
int CosmeticsEditor_CustomGfxPatchPasses(void);
void CosmeticsEditor_SetCustomGfxPatchBodySkipped(int skip);
}

namespace {

int sCeqrFailures = 0;

#define CEQR_CHECK(cond, ...)                                        \
    do {                                                             \
        if (!(cond)) {                                               \
            printf("[TEST] FAIL (oot-custom-equipment-refactor): "); \
            printf(__VA_ARGS__);                                     \
            printf(" (%s:%d)\n", __FILE__, __LINE__);                \
            sCeqrFailures++;                                         \
        }                                                            \
    } while (0)

const char* const kCeqrAltAssetsKey = CVAR_SETTING("AltAssets");
const char* const kCeqrAlwaysVisibleKey = CVAR_ENHANCEMENT("EquipmentAlwaysVisible");
const char* const kCeqrScaleAdultKey = CVAR_ENHANCEMENT("ScaleAdultEquipmentAsChild");
const char* const kCeqrCustomEquipFile = "customequipment.cpp";
const char* const kCeqrCosmeticsFile = "CosmeticsEditor.cpp";

PlayState sCeqrPlay;
Player sCeqrPlayer;
Gfx sCeqrSentinelDl[1] = {};

s32 sCeqrSeenLimb = -1;
void* sCeqrSeenPlayer = nullptr;
PlayState* sCeqrSeenPlay = nullptr;
int sCeqrProbeCalls = 0;

bool CeqrIsSite(const ShipInitEntry& entry, const char* want) {
    const std::string file = entry.registeredAt.file_name();
    const size_t n = strlen(want);
    if (file.size() < n || file.compare(file.size() - n, n, want) != 0) {
        return false;
    }
    return file.size() == n || file[file.size() - n - 1] == '/' || file[file.size() - n - 1] == '\\';
}

int CeqrCountRegistrars(const char* key, const char* file) {
    const auto& all = ShipInit::GetAll();
    const auto it = all.find(key);
    if (it == all.end()) {
        return 0;
    }
    int found = 0;
    for (const auto& entry : it->second) {
        if (CeqrIsSite(entry, file)) {
            found++;
        }
    }
    return found;
}

void CeqrRunRegistrar(const char* key, const char* file) {
    const auto& all = ShipInit::GetAll();
    const auto it = all.find(key);
    if (it == all.end()) {
        return;
    }
    for (const auto& entry : it->second) {
        if (CeqrIsSite(entry, file)) {
            entry.initFunc();
        }
    }
}

void CeqrSetAltAssets(int value) {
    CVarSetInteger(kCeqrAltAssetsKey, value);
    CeqrRunRegistrar(kCeqrAltAssetsKey, kCeqrCustomEquipFile);
}

void CeqrRestoreIntCvar(const char* key, int saved) {
    if (saved == INT_MIN) {
        CVarClear(key);
    } else {
        CVarSetInteger(key, saved);
    }
}

void CeqrResetProbe(void) {
    sCeqrSeenLimb = -1;
    sCeqrSeenPlayer = nullptr;
    sCeqrSeenPlay = nullptr;
    sCeqrProbeCalls = 0;
}

void CeqrResetFixtures(void) {
    memset(&sCeqrPlay, 0, sizeof(sCeqrPlay));
    memset(&sCeqrPlayer, 0, sizeof(sCeqrPlayer));
}

void CeqrLegRegistration(void) {
    CEQR_CHECK(CeqrCountRegistrars("*", kCeqrCustomEquipFile) == 1,
               "(0) %s is not in ShipInit under \"*\" exactly once", kCeqrCustomEquipFile);
    CEQR_CHECK(CeqrCountRegistrars(kCeqrAltAssetsKey, kCeqrCustomEquipFile) == 1,
               "(0) %s is not in ShipInit under %s exactly once", kCeqrCustomEquipFile, kCeqrAltAssetsKey);
}

void CeqrLegMilkOn(void) {
    CeqrSetAltAssets(1);

    CeqrResetFixtures();
    sCeqrPlayer.itemAction = PLAYER_IA_BOTTLE_MILK_FULL;
    const bool milkShould = GameInteractor_Should(VB_PLAYER_UPDATE_BOTTLE_HELD, true, &sCeqrPlayer);
    CEQR_CHECK(!milkShould, "(1) AltAssets=1: full milk did not override VB_PLAYER_UPDATE_BOTTLE_HELD to false");
    CEQR_CHECK(sCeqrPlayer.itemAction == PLAYER_IA_BOTTLE_MILK_HALF,
               "(1) AltAssets=1: full milk itemAction=%d (expected %d)", (int)sCeqrPlayer.itemAction,
               (int)PLAYER_IA_BOTTLE_MILK_HALF);

    CeqrResetFixtures();
    sCeqrPlayer.itemAction = PLAYER_IA_BOTTLE_FISH;
    const bool fishShould = GameInteractor_Should(VB_PLAYER_UPDATE_BOTTLE_HELD, true, &sCeqrPlayer);
    CEQR_CHECK(fishShould, "(1) AltAssets=1: fish bottle did not keep VB_PLAYER_UPDATE_BOTTLE_HELD true");
    CEQR_CHECK(sCeqrPlayer.itemAction == PLAYER_IA_BOTTLE_FISH, "(1) AltAssets=1: fish itemAction=%d (expected %d)",
               (int)sCeqrPlayer.itemAction, (int)PLAYER_IA_BOTTLE_FISH);
}

void CeqrLegMilkOff(void) {
    CeqrSetAltAssets(0);

    CeqrResetFixtures();
    sCeqrPlayer.itemAction = PLAYER_IA_BOTTLE_MILK_FULL;
    const bool milkShould = GameInteractor_Should(VB_PLAYER_UPDATE_BOTTLE_HELD, true, &sCeqrPlayer);
    CEQR_CHECK(milkShould, "(2) AltAssets=0: full milk did not keep VB_PLAYER_UPDATE_BOTTLE_HELD true");
    CEQR_CHECK(sCeqrPlayer.itemAction == PLAYER_IA_BOTTLE_MILK_FULL,
               "(2) AltAssets=0: full milk itemAction=%d (expected %d)", (int)sCeqrPlayer.itemAction,
               (int)PLAYER_IA_BOTTLE_MILK_FULL);
}

void CeqrLegPauseDispatch(void) {
    CeqrSetAltAssets(0);
    CeqrResetFixtures();
    CeqrResetProbe();

    const HOOK_ID hookId = REGISTER_VB_SHOULD(VB_PLAYER_OVERRIDE_LIMB_DRAW_PAUSE, {
        sCeqrSeenLimb = va_arg(args, s32);
        Gfx** dList = va_arg(args, Gfx**);
        sCeqrSeenPlayer = va_arg(args, void*);
        sCeqrSeenPlay = va_arg(args, PlayState*);
        *dList = sCeqrSentinelDl;
        sCeqrProbeCalls++;
    });

    Gfx* dl = nullptr;
    Vec3f pos = {};
    Vec3s rot = {};
    u8 swordShield[2] = { (u8)PLAYER_SWORD_KOKIRI, (u8)PLAYER_SHIELD_DEKU };
    Player_OverrideLimbDrawPause(&sCeqrPlay, PLAYER_LIMB_L_HAND, &dl, &pos, &rot, swordShield);

    CEQR_CHECK(sCeqrProbeCalls == 1, "(3) pause probe fired %d time(s) (expected 1)", sCeqrProbeCalls);
    CEQR_CHECK(dl == sCeqrSentinelDl, "(3) pause dispatch did not write sentinel dList");
    CEQR_CHECK(sCeqrSeenLimb == PLAYER_LIMB_L_HAND, "(3) pause probe saw limb %d (expected %d)", sCeqrSeenLimb,
               (int)PLAYER_LIMB_L_HAND);
    CEQR_CHECK(sCeqrSeenPlay == &sCeqrPlay, "(3) pause probe saw unexpected PlayState*");

    GameInteractor::Instance->UnregisterGameHookForID<GameInteractor::OnVanillaBehavior>(hookId);
    GameInteractor_Should(VB_PLAYER_OVERRIDE_LIMB_DRAW_PAUSE, true, (s32)PLAYER_LIMB_NONE, &dl, nullptr, &sCeqrPlay);
}

void CeqrLegGameplayDispatch(void) {
    CeqrSetAltAssets(0);
    CVarClear(kCeqrAlwaysVisibleKey);
    CVarClear(kCeqrScaleAdultKey);
    GameInteractor::State::InvisibleLinkActive = false;

    const HOOK_ID hookId = REGISTER_VB_SHOULD(VB_PLAYER_OVERRIDE_LIMB_DRAW, {
        sCeqrSeenLimb = va_arg(args, s32);
        Gfx** dList = va_arg(args, Gfx**);
        sCeqrSeenPlayer = va_arg(args, void*);
        sCeqrSeenPlay = va_arg(args, PlayState*);
        *dList = sCeqrSentinelDl;
        sCeqrProbeCalls++;
    });

    Gfx* dl = nullptr;
    Vec3f pos = {};
    Vec3s rot = {};

    CeqrResetFixtures();
    CeqrResetProbe();
    OoT_Player_OverrideLimbDrawGameplayFirstPerson(&sCeqrPlay, PLAYER_LIMB_TORSO, &dl, &pos, &rot, &sCeqrPlayer);
    CEQR_CHECK(sCeqrProbeCalls == 1, "(4) FPS probe fired %d time(s) (expected 1)", sCeqrProbeCalls);
    CEQR_CHECK(dl == sCeqrSentinelDl, "(4) FPS dispatch did not write sentinel dList");
    CEQR_CHECK(sCeqrSeenLimb == PLAYER_LIMB_TORSO, "(4) FPS probe saw limb %d (expected %d)", sCeqrSeenLimb,
               (int)PLAYER_LIMB_TORSO);
    CEQR_CHECK(sCeqrSeenPlayer == &sCeqrPlayer, "(4) FPS probe saw unexpected player*");
    CEQR_CHECK(sCeqrSeenPlay == &sCeqrPlay, "(4) FPS probe saw unexpected PlayState*");

    CeqrResetFixtures();
    CeqrResetProbe();
    dl = nullptr;
    OoT_Player_OverrideLimbDrawGameplayDefault(&sCeqrPlay, PLAYER_LIMB_TORSO, &dl, &pos, &rot, &sCeqrPlayer);
    CEQR_CHECK(sCeqrProbeCalls == 1, "(4) default probe fired %d time(s) (expected 1)", sCeqrProbeCalls);
    CEQR_CHECK(dl == sCeqrSentinelDl, "(4) default dispatch did not write sentinel dList");
    CEQR_CHECK(sCeqrSeenLimb == PLAYER_LIMB_TORSO, "(4) default probe saw limb %d (expected %d)", sCeqrSeenLimb,
               (int)PLAYER_LIMB_TORSO);
    CEQR_CHECK(sCeqrSeenPlayer == &sCeqrPlayer, "(4) default probe saw unexpected player*");
    CEQR_CHECK(sCeqrSeenPlay == &sCeqrPlay, "(4) default probe saw unexpected PlayState*");

    GameInteractor::Instance->UnregisterGameHookForID<GameInteractor::OnVanillaBehavior>(hookId);
    GameInteractor_Should(VB_PLAYER_OVERRIDE_LIMB_DRAW, true, (s32)PLAYER_LIMB_NONE, &dl, &sCeqrPlayer, &sCeqrPlay);
}

void CeqrLegCosmeticsAltAssetHook(void) {
    OoT_gPlayState = nullptr;
    CeqrRunRegistrar("*", kCeqrCosmeticsFile);
    CosmeticsEditor_SetCustomGfxPatchBodySkipped(1);
    const int p0 = CosmeticsEditor_CustomGfxPatchPasses();
    GameInteractor::Instance->ExecuteHooks<GameInteractor::OnAssetAltChange>();
    const int p1 = CosmeticsEditor_CustomGfxPatchPasses();
    CEQR_CHECK(p1 == p0 + 1, "(5) OnAssetAltChange did not invoke ApplyOrResetCustomGfxPatches (p0=%d, p1=%d)", p0, p1);
    CosmeticsEditor_SetCustomGfxPatchBodySkipped(0);
}

// (6) Compile-time tail-insertion locks for the six new VB ids.
static_assert(VB_DRAW_HOOKSHOT_CHAIN > VB_HAKA_HUTA_SPAWN_REDEAD, "VB_DRAW_HOOKSHOT_CHAIN must follow tail");
static_assert(VB_DRAW_HOOKSHOT_TIP > VB_HAKA_HUTA_SPAWN_REDEAD, "VB_DRAW_HOOKSHOT_TIP must follow tail");
static_assert(VB_PLAYER_OVERRIDE_LIMB_DRAW > VB_HAKA_HUTA_SPAWN_REDEAD,
              "VB_PLAYER_OVERRIDE_LIMB_DRAW must follow tail");
static_assert(VB_PLAYER_OVERRIDE_LIMB_DRAW_PAUSE > VB_HAKA_HUTA_SPAWN_REDEAD,
              "VB_PLAYER_OVERRIDE_LIMB_DRAW_PAUSE must follow tail");
static_assert(VB_PLAYER_DRAW_BOTTLE > VB_HAKA_HUTA_SPAWN_REDEAD, "VB_PLAYER_DRAW_BOTTLE must follow tail");
static_assert(VB_PLAYER_UPDATE_BOTTLE_HELD > VB_HAKA_HUTA_SPAWN_REDEAD,
              "VB_PLAYER_UPDATE_BOTTLE_HELD must follow tail");

void CeqrRunLegs(void) {
    CeqrLegRegistration();
    if (sCeqrFailures != 0) {
        return;
    }
    CeqrLegMilkOn();
    CeqrLegMilkOff();
    CeqrLegPauseDispatch();
    CeqrLegGameplayDispatch();
    CeqrLegCosmeticsAltAssetHook();
}

} // namespace

extern "C" int OoT_CustomEquipmentRefactor_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    PlayState* const prevPlay = OoT_gPlayState;
    const s32 prevLinkAge = gSaveContext.linkAge;
    const bool prevInvisibleLink = GameInteractor::State::InvisibleLinkActive;
    const int savedAltAssets = CVarGetInteger(kCeqrAltAssetsKey, INT_MIN);
    const int savedAlwaysVisible = CVarGetInteger(kCeqrAlwaysVisibleKey, INT_MIN);
    const int savedScaleAdult = CVarGetInteger(kCeqrScaleAdultKey, INT_MIN);

    Context_SetCurrentGame(GAME_OOT);
    gSaveContext.linkAge = LINK_AGE_ADULT;
    sCeqrFailures = 0;

    CeqrRunLegs();

    CosmeticsEditor_SetCustomGfxPatchBodySkipped(0);
    CeqrRestoreIntCvar(kCeqrAltAssetsKey, savedAltAssets);
    CeqrRestoreIntCvar(kCeqrAlwaysVisibleKey, savedAlwaysVisible);
    CeqrRestoreIntCvar(kCeqrScaleAdultKey, savedScaleAdult);
    CeqrRunRegistrar("*", kCeqrCustomEquipFile);
    CeqrRunRegistrar("*", kCeqrCosmeticsFile);
    GameInteractor::State::InvisibleLinkActive = prevInvisibleLink;
    gSaveContext.linkAge = prevLinkAge;
    OoT_gPlayState = prevPlay;
    Context_SetCurrentGame(prevGame);

    if (sCeqrFailures != 0) {
        printf("[TEST] FAIL (oot-custom-equipment-refactor): %d failure(s)\n", sCeqrFailures);
        return 1;
    }
    printf("[TEST] oot-custom-equipment-refactor: PASS\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
