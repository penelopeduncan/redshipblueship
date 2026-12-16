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
 *   (6) Compile-time: the six new VB ids are contiguous, in upstream's order, and
 *       come after VB_TAKARA_MAN_SET_FINAL_ROOM_TEXT, main's last id when the block
 *       was appended. Adjacency to that id is not asserted: other branches also
 *       append at the tail, and a merge may put their ids first.
 *   (7) Alternate Assets off (P0 of the #1924 review): a loose-folder archive mounted
 *       on the shared ArchiveManager holds three display-list paths under alt/
 *       only. CustomGfxExists, the test LoadCustomGfx and ResolveCustomChain use,
 *       counts such a path while the resource manager has alt on and not while it
 *       is off, and ResolveCustomChain picks it only while alt is on; a path no
 *       archive holds never counts; after the archive is removed it does not count.
 *   (8) Tunic redirect (ResourceMgr_ResolveLinkTunicDListPath) with Goron tunic:
 *       (a) alt on: redirected to object_link_boy_goron; (b) alt off: the original
 *       pointer comes back, although (a) was a hit; (c) alt on again: the same
 *       redirected pointer as (a); (d) a path first looked up with alt off is
 *       redirected once alt is on; (e) GAME_MM: never redirected; (f) archive
 *       removed (ExtensionCache still holds the key): not redirected.
 *   The files' bytes are never read: every check answers from ExtensionCache and
 *   ArchiveManager::HasFile before anything is loaded.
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

#include "soh/OTRGlobals.h"

#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/archive/Archive.h>
#include <ship/resource/archive/ArchiveManager.h>

#include <climits>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#ifdef _WIN32
#include <process.h>
#define CEQR_GETPID _getpid
#else
#include <unistd.h>
#define CEQR_GETPID getpid
#endif

extern "C" {
extern PlayState* OoT_gPlayState;
s32 Player_OverrideLimbDrawPause(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot, void* arg);
int CosmeticsEditor_CustomGfxPatchPasses(void);
void CosmeticsEditor_SetCustomGfxPatchBodySkipped(int skip);
int OoT_CustomEquipment_CustomGfxExists(const char* path);
const char* OoT_CustomEquipment_ResolveChain(const char* first, const char* fallback);
const char* OoT_ResolveLinkTunicDListPath(const char* path);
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

// (6) The new block: after main's last id, contiguous, in upstream's order.
static_assert(VB_DRAW_HOOKSHOT_CHAIN > VB_TAKARA_MAN_SET_FINAL_ROOM_TEXT,
              "the #1924 VB ids must come after main's last id");
static_assert(VB_DRAW_HOOKSHOT_TIP == VB_DRAW_HOOKSHOT_CHAIN + 1, "VB_DRAW_HOOKSHOT_TIP must follow the chain id");
static_assert(VB_PLAYER_OVERRIDE_LIMB_DRAW == VB_DRAW_HOOKSHOT_TIP + 1,
              "VB_PLAYER_OVERRIDE_LIMB_DRAW must follow VB_DRAW_HOOKSHOT_TIP");
static_assert(VB_PLAYER_OVERRIDE_LIMB_DRAW_PAUSE == VB_PLAYER_OVERRIDE_LIMB_DRAW + 1,
              "VB_PLAYER_OVERRIDE_LIMB_DRAW_PAUSE must follow VB_PLAYER_OVERRIDE_LIMB_DRAW");
static_assert(VB_PLAYER_DRAW_BOTTLE == VB_PLAYER_OVERRIDE_LIMB_DRAW_PAUSE + 1,
              "VB_PLAYER_DRAW_BOTTLE must follow VB_PLAYER_OVERRIDE_LIMB_DRAW_PAUSE");
static_assert(VB_PLAYER_UPDATE_BOTTLE_HELD == VB_PLAYER_DRAW_BOTTLE + 1,
              "VB_PLAYER_UPDATE_BOTTLE_HELD must follow VB_PLAYER_DRAW_BOTTLE");

// (7) and (8): display-list paths that exist only under alt/ in a staged loose folder.
const char* const kCeqrAltCustomRel = "objects/object_custom_equip/gRsbsCeqrAltOnlyDL";
const char* const kCeqrAltCustomPath = "__OTR__objects/object_custom_equip/gRsbsCeqrAltOnlyDL";
const char* const kCeqrMissingCustomPath = "__OTR__objects/object_custom_equip/gRsbsCeqrMissingDL";
const char* const kCeqrTunicRel = "objects/object_link_boy_goron/gRsbsCeqrTunicDL";
const char* const kCeqrTunicLateRel = "objects/object_link_boy_goron/gRsbsCeqrTunicLateDL";
const char* const kCeqrTunicSrc = "__OTR__objects/object_link_boy/gRsbsCeqrTunicDL";
const char* const kCeqrTunicLateSrc = "__OTR__objects/object_link_boy/gRsbsCeqrTunicLateDL";
const char* const kCeqrTunicWant = "__OTR__objects/object_link_boy_goron/gRsbsCeqrTunicDL";
const char* const kCeqrTunicLateWant = "__OTR__objects/object_link_boy_goron/gRsbsCeqrTunicLateDL";

bool CeqrSameText(const char* got, const char* want) {
    return got != nullptr && strcmp(got, want) == 0;
}

void CeqrLegAltOff(void) {
    auto ctx = Ship::Context::GetInstance();
    auto rm = ctx != nullptr ? ctx->GetResourceManager() : nullptr;
    auto archiveMgr = rm != nullptr ? rm->GetArchiveManager() : nullptr;
    if (archiveMgr == nullptr) {
        CEQR_CHECK(false, "(7) no shared ResourceManager/ArchiveManager");
        return;
    }

    const std::vector<std::string> rels = { kCeqrAltCustomRel, kCeqrTunicRel, kCeqrTunicLateRel };
    std::error_code ec;
    const std::filesystem::path root =
        (std::filesystem::temp_directory_path(ec) / ("rsbs1924_ceqr_" + std::to_string(CEQR_GETPID())))
            .lexically_normal();
    std::filesystem::remove_all(root, ec);
    bool staged = true;
    for (const auto& rel : rels) {
        const std::filesystem::path file = root / "alt" / rel;
        std::filesystem::create_directories(file.parent_path(), ec);
        FILE* f = fopen(file.string().c_str(), "wb");
        staged = staged && f != nullptr && fputs("rsbs1924", f) >= 0;
        staged = (f != nullptr && fclose(f) == 0) && staged;
    }
    auto archive = staged ? archiveMgr->AddArchive(root.generic_string()) : nullptr;
    if (archive == nullptr) {
        CEQR_CHECK(false, "(7) could not stage and mount %s", root.generic_string().c_str());
        std::filesystem::remove_all(root, ec);
        return;
    }
    // OTRExtScanner's key for an extension-less file is its whole path; insert only ours.
    std::vector<std::string> insertedKeys;
    for (const auto& rel : rels) {
        const std::string key = "alt/" + rel;
        if (!ExtensionCache.contains(key)) {
            ExtensionCache[key] = { key, key };
            insertedKeys.push_back(key);
        }
    }

    const bool prevAlt = rm->IsAltAssetsEnabled();
    const u16 prevEquipment = gSaveContext.equips.equipment;
    gSaveContext.equips.equipment = (u16)((prevEquipment & ~OoT_gEquipMasks[EQUIP_TYPE_TUNIC]) |
                                          (EQUIP_VALUE_TUNIC_GORON << OoT_gEquipShifts[EQUIP_TYPE_TUNIC]));
    Context_SetCurrentGame(GAME_OOT);

    // (7)
    rm->SetAltAssetsEnabled(true);
    CEQR_CHECK(OoT_CustomEquipment_CustomGfxExists(kCeqrAltCustomPath) == 1, "(7) alt on: alt/-only %s does not count",
               kCeqrAltCustomPath);
    CEQR_CHECK(OoT_CustomEquipment_CustomGfxExists(kCeqrMissingCustomPath) == 0, "(7) alt on: absent %s counts",
               kCeqrMissingCustomPath);
    const char* chainOn = OoT_CustomEquipment_ResolveChain(kCeqrAltCustomPath, kCeqrMissingCustomPath);
    CEQR_CHECK(chainOn == kCeqrAltCustomPath, "(7) alt on: the chain did not pick the alt/-only path");
    rm->SetAltAssetsEnabled(false);
    CEQR_CHECK(OoT_CustomEquipment_CustomGfxExists(kCeqrAltCustomPath) == 0,
               "(7) alt off: alt/-only %s still counts, so LoadCustomGfx would load a null display list",
               kCeqrAltCustomPath);
    const char* chainOff = OoT_CustomEquipment_ResolveChain(kCeqrAltCustomPath, kCeqrMissingCustomPath);
    CEQR_CHECK(chainOff == kCeqrMissingCustomPath, "(7) alt off: the chain still picked the alt/-only path");

    // (8)
    rm->SetAltAssetsEnabled(true);
    const char* hit = OoT_ResolveLinkTunicDListPath(kCeqrTunicSrc);
    CEQR_CHECK(CeqrSameText(hit, kCeqrTunicWant), "(8a) alt on: %s resolved to %s (expected %s)", kCeqrTunicSrc,
               hit != nullptr ? hit : "(null)", kCeqrTunicWant);
    rm->SetAltAssetsEnabled(false);
    const char* off = OoT_ResolveLinkTunicDListPath(kCeqrTunicSrc);
    CEQR_CHECK(off == kCeqrTunicSrc, "(8b) alt off: a cached alt/-only hit came back as %s (expected the original)",
               off != nullptr ? off : "(null)");
    const char* lateOff = OoT_ResolveLinkTunicDListPath(kCeqrTunicLateSrc);
    CEQR_CHECK(lateOff == kCeqrTunicLateSrc, "(8d) alt off: %s resolved to %s (expected the original)",
               kCeqrTunicLateSrc, lateOff != nullptr ? lateOff : "(null)");
    rm->SetAltAssetsEnabled(true);
    const char* again = OoT_ResolveLinkTunicDListPath(kCeqrTunicSrc);
    CEQR_CHECK(again == hit && CeqrSameText(again, kCeqrTunicWant),
               "(8c) alt on again: did not return the pointer from (8a) to %s", kCeqrTunicWant);
    const char* lateOn = OoT_ResolveLinkTunicDListPath(kCeqrTunicLateSrc);
    CEQR_CHECK(CeqrSameText(lateOn, kCeqrTunicLateWant),
               "(8d) alt on: %s first looked up with alt off resolved to %s (expected %s)", kCeqrTunicLateSrc,
               lateOn != nullptr ? lateOn : "(null)", kCeqrTunicLateWant);
    Context_SetCurrentGame(GAME_MM);
    const char* mm = OoT_ResolveLinkTunicDListPath(kCeqrTunicSrc);
    Context_SetCurrentGame(GAME_OOT);
    CEQR_CHECK(mm == kCeqrTunicSrc, "(8e) GAME_MM: %s was redirected", kCeqrTunicSrc);

    archiveMgr->RemoveArchive(archive);
    archive.reset();
    const char* gone = OoT_ResolveLinkTunicDListPath(kCeqrTunicSrc);
    CEQR_CHECK(gone == kCeqrTunicSrc, "(8f) archive removed: %s still resolved to %s", kCeqrTunicSrc,
               gone != nullptr ? gone : "(null)");
    CEQR_CHECK(OoT_CustomEquipment_CustomGfxExists(kCeqrAltCustomPath) == 0, "(7) archive removed: %s still counts",
               kCeqrAltCustomPath);

    rm->SetAltAssetsEnabled(prevAlt);
    gSaveContext.equips.equipment = prevEquipment;
    for (const auto& key : insertedKeys) {
        ExtensionCache.erase(key);
    }
    std::filesystem::remove_all(root, ec);
}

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
    CeqrLegAltOff();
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
