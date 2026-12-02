/**
 * @file mm_fierce_deity_sheaths_test.cpp
 *
 * ROM-free, display-free lock for #1843, 2Ship2Harkinian's Fierce Deity sheaths modding hook
 * (upstream PR 1606 / 5436bfe6a and upstream PR 1623 / 4243fd92f):
 *   - GfxPatcher/FierceDeitySheaths.cpp has no CVar: it registers through a file-scope RegisterShipInitFunc on "*"
 *     only and lives in 2ship_enh_registrars, so it is attributed here by registry content, never by a symbol it
 *     defines.
 *
 * CTest name: MMFierceDeitySheaths (`redship --test mm-fierce-deity-sheaths`), label "redship".
 *
 * Legs:
 *   (1) After MM_Rando_Init (S2H::ShipInit::InitAll), OnActorUpdate[ACTOR_PLAYER] holds exactly one registrant whose
 *       fn.target_type().name() contains "RegisterCustomFDSheath".
 *   (2) No-crash, no-write smoke check: on a zeroed stand-in Player with transformation == PLAYER_FORM_HUMAN and
 *       sheathDLists pointing at a sentinel, calling the registrant leaves sheathDLists equal to the sentinel.
 *   (3) ResourceMgr_FileExists returns 0 for both custom display list paths in a ROM-free bring-up. With
 *       transformation == PLAYER_FORM_FIERCE_DEITY, calling the registrant with modelGroup ==
 *       PLAYER_MODELGROUP_TWO_HAND_SWORD and with modelGroup == 0 leaves sheathDLists equal to the sentinel and does
 *       not crash.
 * Note: the transformation gate, the TWO_HAND_SWORD choice, and the alt-asset recheck are NOT locked while no mod pack
 * is loaded. Restores the stand-in's fields on exit.
 */

#ifndef RSBS_SINGLE_EXECUTABLE
#include <cstdio>
extern "C" int MM_FierceDeitySheaths_RunHeadless(void) {
    printf("[TEST] mm-fierce-deity-sheaths: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include "global.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <typeinfo>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>

#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"
#include "mm_game_hooks.h"

extern "C" {
#include "variables.h"
uint8_t ResourceMgr_FileExists(const char* resName);
void MM_Rando_Init(void);
}

namespace {

#define FDS_ASSERT(cond, code, msg)                                                                              \
    do {                                                                                                         \
        if (!(cond)) {                                                                                           \
            printf("[TEST] mm-fierce-deity-sheaths: FAIL(%d): %s (%s:%d)\n", (code), (msg), __FILE__, __LINE__); \
            return (code);                                                                                       \
        }                                                                                                        \
    } while (0)

template <typename H> std::map<uint32_t, typename H::fn> SettledForId(int32_t forId) {
    S2H::GameHooks::FlushPendingUnregistrations<H>();
    auto& buckets = S2H::GameHooks::Registry<H>::functionsForID;
    auto it = buckets.find(forId);
    return it == buckets.end() ? std::map<uint32_t, typename H::fn>{} : it->second;
}

struct ZeroOnExit {
    Player* target;
    ~ZeroOnExit() {
        memset(target, 0, sizeof(*target));
    }
};

int Run() {
    // ---- Leg 1: attributed by registry content -----------------------------------------------------------------
    MM_Rando_Init(); // S2H::ShipInit::InitAll (irreversible; idempotent within a process)
    const auto actorUpdate = SettledForId<GameInteractor::OnActorUpdate>(ACTOR_PLAYER);

    std::vector<GameInteractor::OnActorUpdate::fn> matches;
    for (const auto& [id, fn] : actorUpdate) {
        if (fn && std::string(fn.target_type().name()).find("RegisterCustomFDSheath") != std::string::npos) {
            matches.push_back(fn);
        }
    }
    if (matches.size() != 1) {
        printf("[TEST] mm-fierce-deity-sheaths: OnActorUpdate[ACTOR_PLAYER] holds %zu registrants (%zu matching):\n",
               actorUpdate.size(), matches.size());
        for (const auto& [id, fn] : actorUpdate) {
            printf("[TEST] mm-fierce-deity-sheaths:   id=%u type=%s\n", id, fn ? fn.target_type().name() : "<empty>");
        }
    }
    FDS_ASSERT(matches.size() == 1, 1,
               "OnActorUpdate[ACTOR_PLAYER] must hold exactly one registrant from RegisterCustomFDSheath "
               "(GfxPatcher/FierceDeitySheaths.cpp linked through 2ship_enh_registrars)");
    const auto& sheathHook = matches.front();
    printf("[TEST] mm-fierce-deity-sheaths: leg 1: one RegisterCustomFDSheath registrant\n");

    // ---- Leg 2: no-crash, no-write smoke check (other forms) ----------------------------------------------------
    static Player player;
    static Gfx* sentinel[2] = { nullptr, nullptr };
    memset(&player, 0, sizeof(player));
    ZeroOnExit playerGuard{ &player };
    player.actor.id = ACTOR_PLAYER;
    player.transformation = PLAYER_FORM_HUMAN;
    player.sheathDLists = sentinel;

    sheathHook(&player.actor);
    FDS_ASSERT(player.sheathDLists == sentinel, 2, "human form sheathDLists must remain unchanged");
    printf("[TEST] mm-fierce-deity-sheaths: leg 2: smoke check (no-crash, no-write)\n");

    // ---- Leg 3: no mod, no change -------------------------------------------------------------------------------
    FDS_ASSERT(ResourceMgr_FileExists("__OTR__objects/object_link_boy/gLinkFierceDeitySwordInSheathDL") == 0, 3,
               "gLinkFierceDeitySwordInSheathDL must not exist in ROM-free bring-up");
    FDS_ASSERT(ResourceMgr_FileExists("__OTR__objects/object_link_boy/gLinkFierceDeitySwordSheathDL") == 0, 4,
               "gLinkFierceDeitySwordSheathDL must not exist in ROM-free bring-up");

    player.transformation = PLAYER_FORM_FIERCE_DEITY;
    player.modelGroup = PLAYER_MODELGROUP_TWO_HAND_SWORD;
    player.sheathDLists = sentinel;
    sheathHook(&player.actor);
    FDS_ASSERT(player.sheathDLists == sentinel, 5,
               "Fierce Deity with TWO_HAND_SWORD and no mod must keep sentinel sheathDLists");

    player.modelGroup = 0;
    player.sheathDLists = sentinel;
    sheathHook(&player.actor);
    FDS_ASSERT(player.sheathDLists == sentinel, 6,
               "Fierce Deity with modelGroup 0 and no mod must keep sentinel sheathDLists");
    printf("[TEST] mm-fierce-deity-sheaths: leg 3: no mod leaves sheathDLists unchanged\n");

    return 0;
}

} // namespace

extern "C" int MM_FierceDeitySheaths_RunHeadless(void) {
    const int rc = Run();
    if (rc == 0) {
        printf("[TEST] mm-fierce-deity-sheaths: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
