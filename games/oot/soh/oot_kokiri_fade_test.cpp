/**
 * @file oot_kokiri_fade_test.cpp
 * ROM-free, display-free lock for #1909 (Kokiri fade hookify, upstream PR 6305;
 * the clang-cl attribute guard, upstream PR 7186, is not exercised here: no CI
 * compiler can tell the two guards apart). CTest label "redship", row
 * OoTKokiriFade in CMake/SingleExecutable.cmake, dispatch "oot-kokiri-fade" in
 * src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. Verifies DisableKokiriDrawDistance.cpp's ShipInit registrar
 * appears once under "*" and once under gEnhancements.DisableKokiriDrawDistance,
 * re-runs it as the option toggles, then exercises VB_FADE_KOKIRI directly and
 * via func_80A98DB4 (EnKo) and func_80AAB5A4 (EnMd) on zeroed static PlayState,
 * Player, EnKo and EnMd fixtures. Saria's call site (EnSa_Update) needs a
 * skeleton and is verified in-game only.
 *
 * THE LEGS.
 *   (0) Registration: DisableKokiriDrawDistance.cpp in ShipInit under "*" and key.
 *   (1) VB_FADE_KOKIRI id: off keeps true/false; on overrides both to false.
 *   (2) Kokiri, key off, table radius (240.0f at xzDist 200.0f): modelAlpha stays
 *       255.0f and ACTOR_FLAG_ATTENTION_ENABLED is set.
 *   (3) Kokiri, key off, vanilla fade (180.0f at xzDist 200.0f): modelAlpha < 255.0f.
 *   (4) Kokiri, key on (180.0f at xzDist 200.0f): modelAlpha stays 255.0f.
 *   (5) Mido, key off, outside his house (SCENE_LOST_WOODS, 1000 units away):
 *       alpha < 255 and shadowAlpha == alpha.
 *   (6) Mido, key on, outside his house: alpha == 255 and shadowAlpha == 255.
 *   (7) Mido, key off, inside his house (SCENE_MIDOS_HOUSE, alpha 100): alpha == 255.
 *
 * Restores DisableKokiriDrawDistance (cleared, never stored, when unset),
 * re-runs the registrar under "*", and restores OoT_gPlayState, gDbgCamEnabled
 * and the current game. Touches no save memory.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory>
// under C++, and global.h defines GLOBAL_H before z_en_md.h is included.
#include <z64.h>
#include "global.h"
#include "variables.h"
#include "macros.h"

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

#include <cstdio>
#include <cstring>
#include <string>

extern "C" {
#include "src/overlays/actors/ovl_En_Ko/z_en_ko.h"
#include "src/overlays/actors/ovl_En_Md/z_en_md.h"
extern PlayState* OoT_gPlayState;
// Defined with external linkage in z_en_ko.c and z_en_md.c (no header decl).
void func_80A98DB4(EnKo* thisx, PlayState* play);
void func_80AAB5A4(EnMd* thisx, PlayState* play);
}

namespace {

int sKfFailures = 0;

#define KF_CHECK(cond, ...)                            \
    do {                                               \
        if (!(cond)) {                                 \
            printf("[TEST] FAIL (oot-kokiri-fade): "); \
            printf(__VA_ARGS__);                       \
            printf(" (%s:%d)\n", __FILE__, __LINE__);  \
            sKfFailures++;                             \
        }                                              \
    } while (0)

const char* const kKfKey = CVAR_ENHANCEMENT("DisableKokiriDrawDistance");
const char* const kKfFile = "DisableKokiriDrawDistance.cpp";

PlayState sKfPlay;
Player sKfPlayer;
EnKo sKfKo;
EnMd sKfMd;

bool KfIsSite(const ShipInitEntry& entry, const char* want) {
    const std::string file = entry.registeredAt.file_name();
    const size_t n = strlen(want);
    if (file.size() < n || file.compare(file.size() - n, n, want) != 0) {
        return false;
    }
    return file.size() == n || file[file.size() - n - 1] == '/' || file[file.size() - n - 1] == '\\';
}

int KfCountRegistrars(const char* key, const char* file) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (KfIsSite(entry, file)) {
            found++;
        }
    }
    return found;
}

void KfRunRegistrar(const char* key, const char* file) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (KfIsSite(entry, file)) {
            entry.initFunc();
        }
    }
}

void KfSetKey(bool on) {
    if (on) {
        CVarSetInteger(kKfKey, 1);
    } else {
        CVarClear(kKfKey);
    }
    KfRunRegistrar(kKfKey, kKfFile);
}

void KfResetState(void) {
    memset(&sKfPlay, 0, sizeof(sKfPlay));
    memset(&sKfPlayer, 0, sizeof(sKfPlayer));
    memset(&sKfKo, 0, sizeof(sKfKo));
    memset(&sKfMd, 0, sizeof(sKfMd));
    sKfPlay.actorCtx.actorLists[ACTORCAT_PLAYER].head = &sKfPlayer.actor;
}

void KfLegId(void) {
    KfResetState();
    KfSetKey(false);
    KF_CHECK(GameInteractor_Should(VB_FADE_KOKIRI, true, &sKfKo), "(1) off: true input did not stay true");
    KF_CHECK(!GameInteractor_Should(VB_FADE_KOKIRI, false, &sKfKo), "(1) off: false input did not stay false");

    KfSetKey(true);
    KF_CHECK(!GameInteractor_Should(VB_FADE_KOKIRI, true, &sKfKo), "(1) on: true input was not overridden to false");
    KF_CHECK(!GameInteractor_Should(VB_FADE_KOKIRI, false, &sKfKo), "(1) on: false input did not stay false");
}

void KfLegKokiri(void) {
    // (2) Key off, table radius respected (240.0f at xzDist 200.0f).
    KfResetState();
    KfSetKey(false);
    sKfPlay.sceneNum = SCENE_KOKIRI_FOREST;
    sKfKo.actor.xzDistToPlayer = 200.0f;
    sKfKo.appearDist = 240.0f;
    sKfKo.modelAlpha = 255.0f;
    func_80A98DB4(&sKfKo, &sKfPlay);
    KF_CHECK(sKfKo.modelAlpha == 255.0f, "(2) off: table appearDist 240 faded at xzDist 200 (alpha=%f)",
             sKfKo.modelAlpha);
    KF_CHECK((sKfKo.actor.flags & ACTOR_FLAG_ATTENTION_ENABLED) != 0,
             "(2) off: ACTOR_FLAG_ATTENTION_ENABLED was cleared at alpha 255");

    // (3) Key off, vanilla fade (180.0f at xzDist 200.0f).
    KfResetState();
    KfSetKey(false);
    sKfPlay.sceneNum = SCENE_KOKIRI_FOREST;
    sKfKo.actor.xzDistToPlayer = 200.0f;
    sKfKo.appearDist = 180.0f;
    sKfKo.modelAlpha = 255.0f;
    func_80A98DB4(&sKfKo, &sKfPlay);
    KF_CHECK(sKfKo.modelAlpha < 255.0f, "(3) off: appearDist 180 at xzDist 200 did not fade (alpha=%f)",
             sKfKo.modelAlpha);

    // (4) Key on (180.0f at xzDist 200.0f): fade disabled.
    KfResetState();
    KfSetKey(true);
    sKfPlay.sceneNum = SCENE_KOKIRI_FOREST;
    sKfKo.actor.xzDistToPlayer = 200.0f;
    sKfKo.appearDist = 180.0f;
    sKfKo.modelAlpha = 255.0f;
    func_80A98DB4(&sKfKo, &sKfPlay);
    KF_CHECK(sKfKo.modelAlpha == 255.0f, "(4) on: Kokiri faded despite DisableKokiriDrawDistance (alpha=%f)",
             sKfKo.modelAlpha);
}

void KfLegMido(void) {
    // (5) Key off, outside Mido's house (SCENE_LOST_WOODS, 1000 units from player).
    KfResetState();
    KfSetKey(false);
    sKfPlay.sceneNum = SCENE_LOST_WOODS;
    sKfMd.actor.world.pos.x = 1000.0f;
    sKfMd.alpha = 255;
    func_80AAB5A4(&sKfMd, &sKfPlay);
    KF_CHECK(sKfMd.alpha < 255, "(5) off: Mido in Lost Woods at 1000 units did not fade (alpha=%d)", sKfMd.alpha);
    KF_CHECK(sKfMd.actor.shape.shadowAlpha == sKfMd.alpha, "(5) off: shadowAlpha (%d) did not match alpha (%d)",
             sKfMd.actor.shape.shadowAlpha, sKfMd.alpha);

    // (6) Key on, outside Mido's house: fade disabled.
    KfResetState();
    KfSetKey(true);
    sKfPlay.sceneNum = SCENE_LOST_WOODS;
    sKfMd.actor.world.pos.x = 1000.0f;
    sKfMd.alpha = 255;
    func_80AAB5A4(&sKfMd, &sKfPlay);
    KF_CHECK(sKfMd.alpha == 255, "(6) on: Mido faded despite DisableKokiriDrawDistance (alpha=%d)", sKfMd.alpha);
    KF_CHECK(sKfMd.actor.shape.shadowAlpha == 255, "(6) on: Mido shadowAlpha (%d) != 255",
             sKfMd.actor.shape.shadowAlpha);

    // (7) Key off, inside Mido's house: vanilla branch forces alpha = 255.
    KfResetState();
    KfSetKey(false);
    sKfPlay.sceneNum = SCENE_MIDOS_HOUSE;
    sKfMd.alpha = 100;
    func_80AAB5A4(&sKfMd, &sKfPlay);
    KF_CHECK(sKfMd.alpha == 255, "(7) off: Mido inside his house stayed at alpha=%d", sKfMd.alpha);
}

void KfRunLegs(void) {
    // (0) Registration check.
    KF_CHECK(KfCountRegistrars("*", kKfFile) == 1, "%s's boot registrar is not in ShipInit under \"*\" once", kKfFile);
    KF_CHECK(KfCountRegistrars(kKfKey, kKfFile) == 1, "%s's registrar is not in ShipInit under %s once", kKfFile,
             kKfKey);
    if (sKfFailures != 0) {
        return;
    }

    KfLegId();
    KfLegKokiri();
    KfLegMido();
}

} // namespace

extern "C" int OoT_KokiriFade_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    PlayState* const prevPlay = OoT_gPlayState;
    const s32 prevDbgCam = gDbgCamEnabled;
    const int saved = CVarGetInteger(kKfKey, 0);

    Context_SetCurrentGame(GAME_OOT);
    OoT_gPlayState = &sKfPlay;
    gDbgCamEnabled = 0;
    sKfFailures = 0;

    KfRunLegs();

    if (saved != 0) {
        CVarSetInteger(kKfKey, saved);
    } else {
        CVarClear(kKfKey);
    }
    KfRunRegistrar("*", kKfFile);
    OoT_gPlayState = prevPlay;
    gDbgCamEnabled = prevDbgCam;
    Context_SetCurrentGame(prevGame);

    if (sKfFailures != 0) {
        printf("[TEST] FAIL (oot-kokiri-fade): %d failure(s)\n", sKfFailures);
        return 1;
    }
    printf("[TEST] oot-kokiri-fade: PASS\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
