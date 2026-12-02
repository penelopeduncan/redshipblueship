/**
 * @file oot_ivan_coop_test.cpp
 * ROM-free, display-free lock for #1847 (slice of #1751): Ivan the Fairy
 * ShipInit hook registration, immediate despawn when toggled off (SoH
 * 1c58bcc3e, upstream PR 6707), and far pot/crate distance patching and clamp
 * in ShouldActorUpdate (SoH 65ffd5445, upstream PR 6768).
 *
 * Default-tier row `oot-ivan-coop` (CTest OoTIvanCoop), dispatch in
 * src/common/test_runner.cpp.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++.
#include <z64.h>

#include "context.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"

#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

extern "C" {
extern PlayState* OoT_gPlayState;
extern s16 gEnPartnerId;
}

namespace {

#define IC_ASSERT(cond, msg)                                              \
    do {                                                                  \
        if (!(cond)) {                                                    \
            printf("[TEST] FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); \
            return 1;                                                     \
        }                                                                 \
    } while (0)

const char* const kIvanKey = CVAR_ENHANCEMENT("IvanCoopModeEnabled");
constexpr int kUnset = INT_MIN;

PlayState sPlay;
Player sPlayer;
Actor sIvan;
Actor sTarget;

void IvanCoopNoopUpdate(Actor* actor, PlayState* play) {
    (void)actor;
    (void)play;
}

bool EndsWith(const std::string& s, const char* suffix) {
    const size_t n = strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}

bool IsIvanSite(const ShipInitEntry& entry) {
    return EndsWith(entry.registeredAt.file_name(), "IvanCoop.cpp");
}

int CountIvanSites(const char* key) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (IsIvanSite(entry)) {
            found++;
        }
    }
    return found;
}

void RunIvanSites(const char* key) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (IsIvanSite(entry)) {
            entry.initFunc();
        }
    }
}

void ResetFixtures() {
    memset(&sPlay, 0, sizeof(sPlay));
    memset(&sPlayer, 0, sizeof(sPlayer));
    memset(&sIvan, 0, sizeof(sIvan));
    memset(&sTarget, 0, sizeof(sTarget));

    sPlayer.actor.id = ACTOR_PLAYER;
    sPlayer.actor.category = ACTORCAT_PLAYER;
    sPlay.actorCtx.actorLists[ACTORCAT_PLAYER].head = &sPlayer.actor;
    sPlay.actorCtx.actorLists[ACTORCAT_PLAYER].length = 1;

    sIvan.id = gEnPartnerId;
    sIvan.category = ACTORCAT_ITEMACTION;
    sIvan.update = IvanCoopNoopUpdate;
    sPlay.actorCtx.actorLists[ACTORCAT_ITEMACTION].head = &sIvan;
    sPlay.actorCtx.actorLists[ACTORCAT_ITEMACTION].length = 1;
}

bool Near(float a, float b) {
    return fabsf(a - b) <= 0.01f;
}

int RunLegs(void) {
    // (0) IvanCoop.cpp has exactly one registrar under "*" and one under the key.
    IC_ASSERT(CountIvanSites("*") == 1, "(0): expected 1 IvanCoop.cpp registrar under \"*\"");
    IC_ASSERT(CountIvanSites(kIvanKey) == 1, "(0): expected 1 IvanCoop.cpp registrar under IvanCoopModeEnabled");
    printf("[TEST] (0) registrars present under \"*\" and key\n");

    // (1) Off removes Ivan at once (1c58bcc3e).
    ResetFixtures();
    CVarSetInteger(kIvanKey, 1);
    RunIvanSites(kIvanKey);
    IC_ASSERT(sIvan.update == IvanCoopNoopUpdate, "(1): Ivan was killed while key was on");
    CVarClear(kIvanKey);
    RunIvanSites(kIvanKey);
    IC_ASSERT(sIvan.update == nullptr, "(1): Ivan was not killed immediately when key cleared");
    printf("[TEST] (1) off kills Ivan immediately\n");

    // (2) On keeps existing Ivan without re-spawning.
    ResetFixtures();
    CVarSetInteger(kIvanKey, 1);
    RunIvanSites(kIvanKey);
    IC_ASSERT(sIvan.update == IvanCoopNoopUpdate, "(2): Ivan update changed when key is on");
    printf("[TEST] (2) on keeps Ivan\n");

    // (3) Distance patch (65ffd5445): ACTOR_OBJ_HANA at x=300, Link at xzDist=1000 -> 300.
    sTarget = {};
    sTarget.id = ACTOR_OBJ_HANA;
    sTarget.world.pos.x = 300.0f;
    sTarget.xzDistToPlayer = 1000.0f;
    IC_ASSERT(GameInteractor_ShouldActorUpdate(&sTarget), "(3): ShouldActorUpdate returned false");
    IC_ASSERT(Near(sTarget.xzDistToPlayer, 300.0f), "(3): ACTOR_OBJ_HANA xzDistToPlayer not patched to 300");
    printf("[TEST] (3) distance patch: 1000 -> %.1f\n", sTarget.xzDistToPlayer);

    // (4) Clamp: ACTOR_OBJ_TSUBO at x=10, xzDist=1000 -> clamped to 100.
    sTarget = {};
    sTarget.id = ACTOR_OBJ_TSUBO;
    sTarget.world.pos.x = 10.0f;
    sTarget.xzDistToPlayer = 1000.0f;
    IC_ASSERT(GameInteractor_ShouldActorUpdate(&sTarget), "(4): ShouldActorUpdate returned false");
    IC_ASSERT(Near(sTarget.xzDistToPlayer, 100.0f), "(4): ACTOR_OBJ_TSUBO xzDistToPlayer not clamped to 100");
    printf("[TEST] (4) clamp: 1000 -> %.1f\n", sTarget.xzDistToPlayer);

    // (5) A nearer Link wins: ACTOR_OBJ_HANA at x=300, Link at xzDist=50 -> stays 50.
    sTarget = {};
    sTarget.id = ACTOR_OBJ_HANA;
    sTarget.world.pos.x = 300.0f;
    sTarget.xzDistToPlayer = 50.0f;
    IC_ASSERT(GameInteractor_ShouldActorUpdate(&sTarget), "(5): ShouldActorUpdate returned false");
    IC_ASSERT(Near(sTarget.xzDistToPlayer, 50.0f), "(5): nearer Link distance 50 was overwritten");
    printf("[TEST] (5) nearer Link kept: %.1f\n", sTarget.xzDistToPlayer);

    // (6) Unlisted actor: ACTOR_EN_ITEM00 at x=10, xzDist=1000 -> stays 1000.
    sTarget = {};
    sTarget.id = ACTOR_EN_ITEM00;
    sTarget.world.pos.x = 10.0f;
    sTarget.xzDistToPlayer = 1000.0f;
    IC_ASSERT(GameInteractor_ShouldActorUpdate(&sTarget), "(6): ShouldActorUpdate returned false");
    IC_ASSERT(Near(sTarget.xzDistToPlayer, 1000.0f), "(6): unlisted ACTOR_EN_ITEM00 distance changed");
    printf("[TEST] (6) unlisted actor untouched: %.1f\n", sTarget.xzDistToPlayer);

    // (7) Key off disarms distance patch and kills Ivan (leaving it in the list).
    CVarClear(kIvanKey);
    RunIvanSites(kIvanKey);
    IC_ASSERT(sIvan.update == nullptr, "(7): Ivan was not killed when key cleared");
    IC_ASSERT(sPlay.actorCtx.actorLists[ACTORCAT_ITEMACTION].head == &sIvan, "(7): Ivan removed from list");
    sTarget = {};
    sTarget.id = ACTOR_OBJ_HANA;
    sTarget.world.pos.x = 300.0f;
    sTarget.xzDistToPlayer = 1000.0f;
    IC_ASSERT(GameInteractor_ShouldActorUpdate(&sTarget), "(7): ShouldActorUpdate returned false");
    IC_ASSERT(Near(sTarget.xzDistToPlayer, 1000.0f), "(7): distance patched while key is off");
    printf("[TEST] (7) key off disarms patch: %.1f\n", sTarget.xzDistToPlayer);

    // (8) No play state (Majora's Mask-running state): no crash and sIvan untouched.
    ResetFixtures();
    OoT_gPlayState = nullptr;
    CVarSetInteger(kIvanKey, 1);
    RunIvanSites(kIvanKey);
    CVarSetInteger(kIvanKey, 0);
    RunIvanSites(kIvanKey);
    IC_ASSERT(sIvan.update == IvanCoopNoopUpdate, "(8): sIvan touched while OoT_gPlayState is null");
    printf("[TEST] (8) null OoT_gPlayState safe\n");

    return 0;
}

} // namespace

extern "C" int OoT_IvanCoop_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    Context_SetCurrentGame(GAME_OOT);

    const int savedKey = CVarGetInteger(kIvanKey, kUnset);
    PlayState* const savedPlayState = OoT_gPlayState;

    OoT_gPlayState = &sPlay;
    const int rc = RunLegs();

    if (savedKey == kUnset) {
        CVarClear(kIvanKey);
    } else {
        CVarSetInteger(kIvanKey, savedKey);
    }
    OoT_gPlayState = nullptr;
    RunIvanSites(kIvanKey);
    OoT_gPlayState = savedPlayState;
    Context_SetCurrentGame(prevGame);

    if (rc == 0) {
        printf("[TEST] PASS: oot-ivan-coop\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
