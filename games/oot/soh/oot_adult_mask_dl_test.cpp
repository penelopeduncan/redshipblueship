/**
 * @file oot_adult_mask_dl_test.cpp
 * ROM-free, display-free lock for #1923 (SoH 228f9fece, upstream PR 6642). CTest label "redship", row OoTAdultMaskDl
 * in CMake/SingleExecutable.cmake, dispatch "oot-adult-mask-dl" in src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. AgeDependentMasks.cpp's ShipInit registrar under "*" and "gSettings.AltAssets", the real
 * GameInteractor_Should(VB_DRAW_PLAYER_MASK, ...) dispatch over a zeroed PlayState with no mod archives loaded, the
 * eight gLinkAdult* display list asset strings in object_link_boy.h, VB_DRAW_PLAYER_MASK enum placement, and a
 * source-text check on z_player.c's OoT_Player_DrawGameplay dispatch site.
 *
 * THE LEGS.
 *   (R) Registrar present under "*" and "gSettings.AltAssets".
 *   (1) Hook count tracks gSettings.AltAssets (cleared default on -> 1, 0 -> 0, 1 -> 1).
 *   (3) Adult, no mod, key 1: masks 1..8 stay true (vanilla fallback). This leg asks the ResourceManager, which
 *       deadlocks with no archive mounted, so Test_OoTAdultMaskDl SKIPs the row when soh.o2r is not resolvable.
 *   (H) Eight gLinkAdult* arrays match their __OTR__objects/object_link_boy/ paths.
 *   (V) VB_DRAW_PLAYER_MASK is appended after VB_TAKARA_MAN_SET_FINAL_ROOM_TEXT (the enum's tail on this base).
 *   (S) Source text of z_player.c OoT_Player_DrawGameplay keeps Invisible Link + VB_DRAW_PLAYER_MASK + HideBunnyHood.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++.
#include <z64.h>

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

#include <climits>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

extern "C" {
#include "objects/object_link_boy/object_link_boy.h"
extern SaveContext gSaveContext;
}

namespace {

#define ADM_ASSERT(cond, ...)                            \
    do {                                                 \
        if (!(cond)) {                                   \
            printf("[TEST] FAIL (oot-adult-mask-dl): "); \
            printf(__VA_ARGS__);                         \
            printf(" (%s:%d)\n", __FILE__, __LINE__);    \
            return 1;                                    \
        }                                                \
    } while (0)

const char* const kAdmAltAssetsKey = CVAR_SETTING("AltAssets");
const char* const kAdmFile = "AgeDependentMasks.cpp";
constexpr int kAdmUnset = INT_MIN;

PlayState sAdmPlay;

bool AdmIsSite(const ShipInitEntry& entry, const char* want) {
    const std::string file = entry.registeredAt.file_name();
    const size_t n = std::strlen(want);
    if (file.size() < n || file.compare(file.size() - n, n, want) != 0) {
        return false;
    }
    return file.size() == n || file[file.size() - n - 1] == '/' || file[file.size() - n - 1] == '\\';
}

int AdmCountSites(const char* file, const char* key) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (AdmIsSite(entry, file)) {
            found++;
        }
    }
    return found;
}

void AdmRunSitesUnder(const char* key) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (AdmIsSite(entry, kAdmFile)) {
            entry.initFunc();
        }
    }
}

size_t AdmHookCount() {
    GameInteractor_Should(VB_DRAW_PLAYER_MASK, true, static_cast<int>(PLAYER_MASK_NONE), &sAdmPlay);
    const auto& hooks = GameInteractor::RegisteredGameHooks<GameInteractor::OnVanillaBehavior>::functionsForID;
    const auto it = hooks.find(VB_DRAW_PLAYER_MASK);
    return it == hooks.end() ? 0 : it->second.size();
}

std::string AdmReadSource(const char* sourceDir, const char* relPath) {
    if (sourceDir == nullptr || sourceDir[0] == '\0') {
        return std::string();
    }
    std::ifstream in(std::string(sourceDir) + "/" + relPath, std::ios::binary);
    if (!in) {
        return std::string();
    }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::string normalized;
    normalized.reserve(text.size());
    for (const char c : text) {
        if (c != '\r') {
            normalized += c;
        }
    }
    return normalized;
}

std::string AdmCollapseWhitespace(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool inSpace = false;
    for (const char c : text) {
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            if (!inSpace) {
                out += ' ';
                inSpace = true;
            }
        } else {
            out += c;
            inSpace = false;
        }
    }
    return out;
}

int AdmRunLegs(const char* sourceDir) {
    // (R) Registrar under "*" and "gSettings.AltAssets".
    const int starCount = AdmCountSites(kAdmFile, "*");
    const int keyCount = AdmCountSites(kAdmFile, kAdmAltAssetsKey);
    ADM_ASSERT(starCount == 1, "(R): expected 1 registrar under \"*\", got %d", starCount);
    ADM_ASSERT(keyCount == 1, "(R): expected 1 registrar under \"%s\", got %d", kAdmAltAssetsKey, keyCount);

    // (1) Hook follows the AltAssets key (cleared -> default 1, 0 -> 0, 1 -> 1).
    std::memset(&sAdmPlay, 0, sizeof(sAdmPlay));
    CVarClear(kAdmAltAssetsKey);
    AdmRunSitesUnder(kAdmAltAssetsKey);
    ADM_ASSERT(AdmHookCount() == 1, "(1): cleared AltAssets must arm 1 hook (default on)");

    CVarSetInteger(kAdmAltAssetsKey, 0);
    AdmRunSitesUnder(kAdmAltAssetsKey);
    ADM_ASSERT(AdmHookCount() == 0, "(1): AltAssets=0 must unregister hook");

    CVarSetInteger(kAdmAltAssetsKey, 1);
    AdmRunSitesUnder(kAdmAltAssetsKey);
    ADM_ASSERT(AdmHookCount() == 1, "(1): AltAssets=1 must arm 1 hook");

    // (3) Adult, no mod, AltAssets=1: masks 1..8 stay true (vanilla fallback).
    gSaveContext.linkAge = LINK_AGE_ADULT;
    for (int mask = static_cast<int>(PLAYER_MASK_KEATON); mask <= static_cast<int>(PLAYER_MASK_TRUTH); mask++) {
        ADM_ASSERT(GameInteractor_Should(VB_DRAW_PLAYER_MASK, true, mask, &sAdmPlay),
                   "(3): mask %d must stay true without a mod model", mask);
    }

    // (H) Eight adult mask asset names in object_link_boy.h.
    struct MaskAssetExpect {
        const char* actual;
        const char* expected;
    };
    const MaskAssetExpect kMaskAssets[] = {
        { gLinkAdultKeatonMaskDL, "__OTR__objects/object_link_boy/gLinkAdultKeatonMaskDL" },
        { gLinkAdultSkullMaskDL, "__OTR__objects/object_link_boy/gLinkAdultSkullMaskDL" },
        { gLinkAdultSpookyMaskDL, "__OTR__objects/object_link_boy/gLinkAdultSpookyMaskDL" },
        { gLinkAdultBunnyHoodDL, "__OTR__objects/object_link_boy/gLinkAdultBunnyHoodDL" },
        { gLinkAdultGoronMaskDL, "__OTR__objects/object_link_boy/gLinkAdultGoronMaskDL" },
        { gLinkAdultZoraMaskDL, "__OTR__objects/object_link_boy/gLinkAdultZoraMaskDL" },
        { gLinkAdultGerudoMaskDL, "__OTR__objects/object_link_boy/gLinkAdultGerudoMaskDL" },
        { gLinkAdultMaskOfTruthDL, "__OTR__objects/object_link_boy/gLinkAdultMaskOfTruthDL" },
    };
    for (const auto& asset : kMaskAssets) {
        ADM_ASSERT(std::strcmp(asset.actual, asset.expected) == 0, "(H): expected \"%s\", got \"%s\"", asset.expected,
                   asset.actual);
    }

    // (V) VB_DRAW_PLAYER_MASK is appended after the enum's tail on this base. '>' rather than "is last": other
    // backports append after the same id.
    ADM_ASSERT(static_cast<int>(VB_DRAW_PLAYER_MASK) > static_cast<int>(VB_TAKARA_MAN_SET_FINAL_ROOM_TEXT),
               "(V): VB_DRAW_PLAYER_MASK must follow VB_TAKARA_MAN_SET_FINAL_ROOM_TEXT");

    // (S) Source check: locks the text of OoT_Player_DrawGameplay's dispatch site in z_player.c.
    const std::string src = AdmReadSource(sourceDir, "games/oot/src/overlays/actors/ovl_player_actor/z_player.c");
    ADM_ASSERT(!src.empty(), "(S): failed to read z_player.c from sourceDir");

    const size_t firstVb = src.find("VB_DRAW_PLAYER_MASK");
    ADM_ASSERT(firstVb != std::string::npos, "(S): VB_DRAW_PLAYER_MASK missing from z_player.c");
    ADM_ASSERT(src.find("VB_DRAW_PLAYER_MASK", firstVb + 1) == std::string::npos,
               "(S): VB_DRAW_PLAYER_MASK must occur exactly once in z_player.c");

    const size_t fnStart = src.find("\nvoid OoT_Player_DrawGameplay(");
    ADM_ASSERT(fnStart != std::string::npos, "(S): OoT_Player_DrawGameplay missing from z_player.c");
    const size_t fnEnd = src.find("\n}\n", fnStart);
    ADM_ASSERT(fnEnd != std::string::npos, "(S): end of OoT_Player_DrawGameplay missing from z_player.c");

    const std::string body = AdmCollapseWhitespace(src.substr(fnStart, fnEnd - fnStart));
    const char* const kSiteNeedle =
        "if (!GameInteractor_InvisibleLinkActive() && GameInteractor_Should(VB_DRAW_PLAYER_MASK, true, "
        "this->currentMask, play)) {";
    const char* const kBunnyNeedle =
        "if (this->currentMask != PLAYER_MASK_BUNNY || !CVarGetInteger(CVAR_ENHANCEMENT(\"HideBunnyHood\"), 0)) {";
    const char* const kDrawNeedle = "gSPDisplayList(POLY_OPA_DISP++, sMaskDlists[this->currentMask - 1]);";

    const size_t pSite = body.find(kSiteNeedle);
    ADM_ASSERT(pSite != std::string::npos, "(S): dispatch site needle missing in OoT_Player_DrawGameplay");
    const size_t pBunny = body.find(kBunnyNeedle, pSite);
    ADM_ASSERT(pBunny != std::string::npos, "(S): HideBunnyHood guard missing after dispatch site");
    const size_t pDraw = body.find(kDrawNeedle, pBunny);
    ADM_ASSERT(pDraw != std::string::npos, "(S): sMaskDlists draw missing after HideBunnyHood guard");

    return 0;
}

} // namespace

extern "C" int OoT_AdultMaskDl_RunHeadless(const char* sourceDir) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    Context_SetCurrentGame(GAME_OOT);

    const int savedAltAssets = CVarGetInteger(kAdmAltAssetsKey, kAdmUnset);
    const s32 savedLinkAge = gSaveContext.linkAge;
    const size_t savedHookCount = AdmHookCount();

    const int rc = AdmRunLegs(sourceDir);

    gSaveContext.linkAge = savedLinkAge;
    // Re-run the site with the key off when no hook was armed before the row (a `--test all` process where
    // ShipInit::InitAll never ran), so the row leaves the hook as it found it.
    if (savedHookCount == 0) {
        CVarSetInteger(kAdmAltAssetsKey, 0);
    } else if (savedAltAssets == kAdmUnset) {
        CVarClear(kAdmAltAssetsKey);
    } else {
        CVarSetInteger(kAdmAltAssetsKey, savedAltAssets);
    }
    AdmRunSitesUnder(kAdmAltAssetsKey);
    if (savedAltAssets == kAdmUnset) {
        CVarClear(kAdmAltAssetsKey);
    } else {
        CVarSetInteger(kAdmAltAssetsKey, savedAltAssets);
    }
    Context_SetCurrentGame(prevGame);

    if (rc == 0) {
        printf("[TEST] oot-adult-mask-dl: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
