/**
 * @file oot_enemy_rando_cleanup_test.cpp
 * @brief ROM-free, display-free headless lock for #1852 (SoH b35883e1f / upstream PR 6327 and ccdd8e63f /
 * upstream PR 6395).
 *
 * Exercises the real ShipInit registrar in games/oot/soh/Enhancements/enemyrandomizer.cpp and the real
 * GameInteractor_Should / OoT_Actor_SpawnEntry paths with BetterDebugWarpScreenMQMode set to
 * WARP_MODE_OVERRIDE_VANILLA_AS_MQ so IsSceneMasterQuest returns false without touching OTRGlobals, and a zeroed
 * PlayState so OoT_Actor_Spawn stops cleanly at Object_GetIndex without loading assets.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++.
#include <z64.h>

#include <cstdio>
#include <cstring>
#include <string>

#include <libultraship/bridge.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/enhancementTypes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"

extern "C" {
#include "functions.h"
extern int gMapLoading;
}

#define ERC_ASSERT(cond, msg)                                             \
    do {                                                                  \
        if (!(cond)) {                                                    \
            printf("[TEST] FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); \
            return 1;                                                     \
        }                                                                 \
    } while (0)

namespace {

constexpr const char* kErcEnemyRandoKey = CVAR_ENHANCEMENT("RandomizedEnemies");
constexpr const char* kErcMqWarpModeKey = CVAR_GENERAL("BetterDebugWarpScreenMQMode");

struct ErcSavedCvar {
    const char* key;
    bool existed;
    int value;
};

ErcSavedCvar ErcSaveCvar(const char* key) {
    ErcSavedCvar saved{};
    saved.key = key;
    saved.existed = CVarGet(key) != nullptr;
    if (saved.existed) {
        saved.value = CVarGetInteger(key, 0);
    }
    return saved;
}

void ErcRestoreCvar(const ErcSavedCvar& saved) {
    if (!saved.existed) {
        CVarClear(saved.key);
    } else {
        CVarSetInteger(saved.key, saved.value);
    }
}

bool ErcIsSite(const ShipInitEntry& entry, const char* fileName) {
    const std::string file = entry.registeredAt.file_name();
    const std::string want = fileName;
    if (file.size() < want.size()) {
        return false;
    }
    const size_t pos = file.size() - want.size();
    if (file.compare(pos, want.size(), want) != 0) {
        return false;
    }
    return pos == 0 || file[pos - 1] == '/' || file[pos - 1] == '\\';
}

int ErcCountRegistrars(const char* key, const char* fileName) {
    int count = 0;
    const auto& all = ShipInit::GetAll();
    const auto it = all.find(key);
    if (it == all.end()) {
        return 0;
    }
    for (const auto& entry : it->second) {
        if (ErcIsSite(entry, fileName)) {
            ++count;
        }
    }
    return count;
}

void ErcRunRegistrar(const char* key, const char* fileName) {
    auto& all = ShipInit::GetAll();
    const auto it = all.find(key);
    if (it == all.end()) {
        return;
    }
    for (const auto& entry : it->second) {
        if (ErcIsSite(entry, fileName)) {
            entry.initFunc();
        }
    }
}

struct ErcStateGuard {
    GameId prevGame;
    ErcSavedCvar enemyRando;
    ErcSavedCvar mqWarpMode;

    ErcStateGuard()
        : prevGame(Context_GetCurrentGame()), enemyRando(ErcSaveCvar(kErcEnemyRandoKey)),
          mqWarpMode(ErcSaveCvar(kErcMqWarpModeKey)) {
    }

    ~ErcStateGuard() {
        ErcRestoreCvar(mqWarpMode);
        ErcRestoreCvar(enemyRando);
        ErcRunRegistrar(kErcEnemyRandoKey, "enemyrandomizer.cpp");
        Context_SetCurrentGame(prevGame);
    }

    ErcStateGuard(const ErcStateGuard&) = delete;
    ErcStateGuard& operator=(const ErcStateGuard&) = delete;
};

int ErcRunTests() {
    Context_SetCurrentGame(GAME_OOT);

    // Avoid OTRGlobals lookups inside IsSceneMasterQuest during headless dispatch.
    CVarSetInteger(kErcMqWarpModeKey, WARP_MODE_OVERRIDE_VANILLA_AS_MQ);

    // (a) enemyrandomizer.cpp must register exactly one ShipInit callback under RandomizedEnemies.
    ERC_ASSERT(ErcCountRegistrars(kErcEnemyRandoKey, "enemyrandomizer.cpp") == 1,
               "enemyrandomizer.cpp must register once under RandomizedEnemies");

    static PlayState play;
    std::memset(&play, 0, sizeof(play));
    play.sceneNum = SCENE_LOST_WOODS;

    ActorEntry entry{};
    entry.id = ACTOR_EN_OKUTA;
    entry.pos.x = 100;
    entry.pos.y = 0;
    entry.pos.z = -200;
    entry.rot.x = 0;
    entry.rot.y = 0;
    entry.rot.z = 0;
    entry.params = 0;

    ActorEntry entryBefore{};
    std::memcpy(&entryBefore, &entry, sizeof(entry));

    // (b) When RandomizedEnemies is off, VB_SPAWN_ACTOR_ENTRY and the 9 other new VB IDs pass through untouched.
    CVarSetInteger(kErcEnemyRandoKey, ENEMY_RANDOMIZER_OFF);
    ErcRunRegistrar(kErcEnemyRandoKey, "enemyrandomizer.cpp");

    Actor* ret = nullptr;
    ERC_ASSERT(GameInteractor_Should(VB_SPAWN_ACTOR_ENTRY, true, &play.actorCtx, &entry, &play, &ret),
               "VB_SPAWN_ACTOR_ENTRY should stay true when enemy randomizer is off");
    ERC_ASSERT(ret == nullptr, "VB_SPAWN_ACTOR_ENTRY should leave ret nullptr when enemy randomizer is off");

    static const GIVanillaBehavior kOtherNewVBs[] = {
        VB_ADULT_ZELDA_SPAWN_STALFOS_IN_COLLAPSE,
        VB_BLKOBJ_SPAWN_DARK_LINK,
        VB_HAKA_TUBO_SPAWN_KEESE,
        VB_HAKA_SPAWN_POE,
        VB_BIRI_SPAWN_JELLYFISH_UPON_DEATH,
        VB_ENCOUNT1_SPAWN_STALCHILD_OR_WOLFOS,
        VB_MORI_BIGST_SUMMON_STALFOS_PAIR,
        VB_HAKA_HUTA_SPAWN_KEESE,
        VB_HAKA_HUTA_SPAWN_REDEAD,
    };
    for (const GIVanillaBehavior vb : kOtherNewVBs) {
        ERC_ASSERT(GameInteractor_Should(vb, true, nullptr, nullptr),
                   "New enemy rando VB hook should return true when enemy randomizer is off");
    }

    // (c) When RandomizedEnemies is on, VB_SPAWN_ACTOR_ENTRY replaces the spawn without mutating ActorEntry.
    CVarSetInteger(kErcEnemyRandoKey, ENEMY_RANDOMIZER_RANDOM);
    ErcRunRegistrar(kErcEnemyRandoKey, "enemyrandomizer.cpp");

    ret = nullptr;
    ERC_ASSERT(!GameInteractor_Should(VB_SPAWN_ACTOR_ENTRY, true, &play.actorCtx, &entry, &play, &ret),
               "VB_SPAWN_ACTOR_ENTRY should return false when randomizing an enemy entry");
    ERC_ASSERT(ret == nullptr,
               "VB_SPAWN_ACTOR_ENTRY should leave ret nullptr on zeroed PlayState without loaded object bank");
    ERC_ASSERT(std::memcmp(&entry, &entryBefore, sizeof(entry)) == 0,
               "VB_SPAWN_ACTOR_ENTRY must not mutate ActorEntry");

    // (d) OoT_Actor_SpawnEntry returns NULL on the headless PlayState and clears gMapLoading.
    gMapLoading = 0;
    Actor* spawned = OoT_Actor_SpawnEntry(&play.actorCtx, &entry, &play);
    ERC_ASSERT(spawned == nullptr, "OoT_Actor_SpawnEntry should return NULL on zeroed PlayState");
    ERC_ASSERT(gMapLoading == 0, "OoT_Actor_SpawnEntry must reset gMapLoading to 0");
    ERC_ASSERT(std::memcmp(&entry, &entryBefore, sizeof(entry)) == 0,
               "OoT_Actor_SpawnEntry must not mutate ActorEntry");

    // (e) Returning-false guard when original vanilla condition is already false.
    ERC_ASSERT(!GameInteractor_Should(VB_BLKOBJ_SPAWN_DARK_LINK, false, nullptr, nullptr),
               "VB_BLKOBJ_SPAWN_DARK_LINK must preserve false vanilla condition");
    ERC_ASSERT(!GameInteractor_Should(VB_HAKA_SPAWN_POE, false, nullptr, nullptr),
               "VB_HAKA_SPAWN_POE must preserve false vanilla condition");

    // (f) Turning RandomizedEnemies back off unregisters the hook so VB_SPAWN_ACTOR_ENTRY returns true again.
    CVarSetInteger(kErcEnemyRandoKey, ENEMY_RANDOMIZER_OFF);
    ErcRunRegistrar(kErcEnemyRandoKey, "enemyrandomizer.cpp");

    ret = nullptr;
    ERC_ASSERT(GameInteractor_Should(VB_SPAWN_ACTOR_ENTRY, true, &play.actorCtx, &entry, &play, &ret),
               "VB_SPAWN_ACTOR_ENTRY must return true again after disabling RandomizedEnemies");
    ERC_ASSERT(ret == nullptr, "VB_SPAWN_ACTOR_ENTRY must leave ret nullptr after disabling RandomizedEnemies");

    return 0;
}

} // namespace

extern "C" int OoT_EnemyRandoCleanup_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    ErcStateGuard guard;
    return ErcRunTests();
}

#endif // RSBS_SINGLE_EXECUTABLE
