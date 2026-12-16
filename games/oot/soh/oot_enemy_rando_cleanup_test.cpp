/**
 * @file oot_enemy_rando_cleanup_test.cpp
 * @brief ROM-free, display-free headless lock for #1852 (SoH b35883e1f / upstream PR 6327 and ccdd8e63f /
 * upstream PR 6395), #1908 (SoH 4e82ea192, upstream PR 6365), and #1922 (SoH e93ea5b91, upstream PR 6518 and
 * 3a8c68be6, upstream PR 7005).
 *
 * Exercises the real ShipInit registrar in games/oot/soh/Enhancements/ExtraModes/EnemyRandomizer.cpp and the real
 * GameInteractor_Should / OoT_Actor_SpawnEntry paths with BetterDebugWarpScreenMQMode set to
 * WARP_MODE_OVERRIDE_VANILLA_AS_MQ so IsSceneMasterQuest returns false without touching OTRGlobals:
 * - Legs (c) and (d) test the Lost Woods Octorok discard path inside GetRandomizedEnemy, where the hook clears
 *   *should and returns without entering OoT_Actor_Spawn.
 * - Leg (e) tests the Spirit Temple Deku Shield pot rewrite (`ACTOR_OBJ_TSUBO`, params `24597` -> `24067`), which
 *   modifies a local copy of `params` and enters `OoT_Actor_Spawn` (with `ActorDB::Instance`, `OoT_gPlayState = &play`,
 *   and an empty `OoT_ZeldaArena_Init(nullptr, 0)` so allocation returns `NULL` cleanly without loading assets),
 *   locking `ccdd8e63f`'s guarantee that `ActorEntry` is never mutated.
 * - Leg (h) checks the folded EnemyEntry spawn table (`OoT_EnemyRandomizer_TestListSize` == 60, Anubis / live
 *   Flare Dancer / Withered Deku Baba labels, and commented-out Leever returning nullptr; SoH 4e82ea192,
 *   upstream PR 6365).
 * - Leg (i) runs the real UpdateSelectedEnemies through OoT_EnemyRandomizer_TestSelectedCount and checks that turning
 *   one RandomizedEnemyList key off drops exactly one row (the per-enemy key read; the menu rows that set these keys
 *   are not exercised headless).
 * - Legs (j)-(p) call OoT_EnemyRandomizer_TestAllowedToSpawn and OoT_EnemyRandomizer_TestFoundToRandomize to lock the
 *   clear/timed room refactor, Bari-from-Bari refusal, Baby Dodongo room 1 exclusion, MQ Fire ceiling height check,
 *   Stalfos in child Spirit room 1, Fire Temple rooms 3/24, and preserved later rules (Withered Deku Baba, Spirit
 *   room 2 Lizalfos).
 * - Leg (p2) locks the MQ Jabu-Jabu room 13 and MQ Fire Temple room 24 clear rooms, leg (r) the refactored timed rooms
 *   (GTG room 1 both modes, non-MQ Jabu-Jabu room 12), leg (s) the narrowed Gohma-room refusals.
 * - Leg (q) drives the real OoT_Actor_UpdateBgCheckInfo -> VB_AFTER_ACTOR_UPDATE_BGCHECKINFO out-of-bounds enemy kill.
 *   It also checks the 1500-unit kill height of non-MQ Fire Temple room 24 against room 3's 1000.
 * - Leg (t) locks #1974: an enemy released by a Peahat (or a Forest Temple Stalfos of the pair) counts down on its
 *   releaser only while the releaser is still linked in an actor list with the expected id, and (Peahat) only while
 *   it is the same Peahat that released it, not a new one allocated at the deleted one's address.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++.
#include <z64.h>
#include "variables.h"

#include <cstdio>
#include <cstring>
#include <string>

#include <libultraship/bridge.h>
#include <libultraship/bridge/consolevariablebridge.h>

#include "context.h"
#include "soh/ActorDB.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/enhancementTypes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/ObjectExtension/ObjectExtension.h"

extern "C" {
#include "functions.h"
#include "src/overlays/actors/ovl_Bg_Haka/z_bg_haka.h"
#include "src/overlays/actors/ovl_Bg_Haka_Huta/z_bg_haka_huta.h"
#include "src/overlays/actors/ovl_Bg_Haka_Tubo/z_bg_haka_tubo.h"
#include "src/overlays/actors/ovl_Bg_Mori_Bigst/z_bg_mori_bigst.h"
#include "src/overlays/actors/ovl_En_Blkobj/z_en_blkobj.h"
#include "src/overlays/actors/ovl_En_Encount1/z_en_encount1.h"
#include "src/overlays/actors/ovl_En_Peehat/z_en_peehat.h"
#include "src/overlays/actors/ovl_En_Vali/z_en_vali.h"
extern PlayState* OoT_gPlayState;
extern int gMapLoading;
}

// Test hooks in games/oot/soh/Enhancements/ExtraModes/EnemyRandomizer.cpp (SoH 4e82ea192, upstream PR 6365, and
// #1922).
const char* OoT_EnemyRandomizer_TestListLabel(const char* listCVar);
int OoT_EnemyRandomizer_TestListSize();
int OoT_EnemyRandomizer_TestSelectedCount();
int OoT_EnemyRandomizer_TestAllowedToSpawn(int sceneNum, int roomNum, int enemyId, int enemyParams, int posY,
                                           int fromBari);
int OoT_EnemyRandomizer_TestFoundToRandomize(int sceneNum, int roomNum, int actorId, int params, float posX);
// #1974: the countdowns a released enemy's destroy function runs on its releaser.
u32 OoT_EnemyRandomizer_PeahatReleaseTag(EnPeehat* peehat);
void OoT_EnemyRandomizer_PeahatReleaseCountdown(PlayState* play, EnPeehat* peehat, u32 generation);
void OoT_EnemyRandomizer_StalfosPairCountdown(PlayState* play, BgMoriBigst* moriBigst);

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
constexpr const char* kErcEnemyListAllKey = CVAR_ENHANCEMENT("RandomizedEnemyList.All");
constexpr const char* kErcEnemyListFlareDancerKey = CVAR_ENHANCEMENT("RandomizedEnemyList.FlareDancer");
constexpr const char* kErcEnemyListWitheredBabaKey = CVAR_ENHANCEMENT("RandomizedEnemyList.WitheredBaba");
constexpr const char* kErcAirWalkVoidoutsKey = CVAR_ENHANCEMENT("EnemyRandomizerAirWalkVoidouts");

void ErcNoopActorFunc(Actor* actor, PlayState* play) {
    (void)actor;
    (void)play;
}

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
    ErcSavedCvar airWalk;
    PlayState* prevPlayState;
    GameInfo* prevGameInfo;
    bool ownsActorDB = false;
    bool ownsArena = false;

    ErcStateGuard()
        : prevGame(Context_GetCurrentGame()), enemyRando(ErcSaveCvar(kErcEnemyRandoKey)),
          mqWarpMode(ErcSaveCvar(kErcMqWarpModeKey)), airWalk(ErcSaveCvar(kErcAirWalkVoidoutsKey)),
          prevPlayState(OoT_gPlayState), prevGameInfo(gGameInfo) {
        if (ActorDB::Instance == nullptr) {
            ActorDB::Instance = new ActorDB();
            ownsActorDB = true;
        }
        if (!ZeldaArena_IsInitalized()) {
            OoT_ZeldaArena_Init(nullptr, 0);
            ownsArena = true;
        }
    }

    ~ErcStateGuard() {
        gGameInfo = prevGameInfo;
        OoT_gPlayState = prevPlayState;
        if (ownsArena) {
            OoT_ZeldaArena_Cleanup();
        }
        if (ownsActorDB) {
            delete ActorDB::Instance;
            ActorDB::Instance = nullptr;
        }
        // Also runs when a leg returns early, so every CVar a leg clears or sets is put back.
        ErcRestoreCvar(airWalk);
        ErcRestoreCvar(mqWarpMode);
        ErcRestoreCvar(enemyRando);
        ErcRunRegistrar(kErcEnemyRandoKey, "EnemyRandomizer.cpp");
        Context_SetCurrentGame(prevGame);
    }

    ErcStateGuard(const ErcStateGuard&) = delete;
    ErcStateGuard& operator=(const ErcStateGuard&) = delete;
};

int ErcCheckOtherVBsOff(PlayState* play, EnBlkobj* blkobj, BgHaka* haka) {
    static BgHakaTubo hakaTubo;
    static EnVali vali;
    static EnEncount1 encount1;
    static BgMoriBigst moriBigst;
    static BgHakaHuta hakaHuta;

    std::memset(&hakaTubo, 0, sizeof(hakaTubo));
    std::memset(&vali, 0, sizeof(vali));
    std::memset(&encount1, 0, sizeof(encount1));
    std::memset(&moriBigst, 0, sizeof(moriBigst));
    std::memset(&hakaHuta, 0, sizeof(hakaHuta));

    hakaTubo.dyna.actor.world.pos.y = -100.0f;
    vali.actor.world.pos.y = -100.0f;
    hakaHuta.dyna.actor.world.pos.y = -100.0f;
    hakaHuta.dyna.actor.home.pos.y = -100.0f;

    Vec3f playerPos{};
    Vec3f encountPos{};
    encountPos.y = -100.0f;

    ERC_ASSERT(
        GameInteractor_Should(VB_ADULT_ZELDA_SPAWN_STALFOS_IN_COLLAPSE, true, play, &playerPos, 0.0, -100.0, 0.0),
        "VB_ADULT_ZELDA_SPAWN_STALFOS_IN_COLLAPSE should return true when enemy rando is off");
    ERC_ASSERT(GameInteractor_Should(VB_BLKOBJ_SPAWN_DARK_LINK, true, blkobj, play),
               "VB_BLKOBJ_SPAWN_DARK_LINK should return true when enemy rando is off");
    ERC_ASSERT(GameInteractor_Should(VB_HAKA_TUBO_SPAWN_KEESE, true, &hakaTubo, play),
               "VB_HAKA_TUBO_SPAWN_KEESE should return true when enemy rando is off");
    ERC_ASSERT(GameInteractor_Should(VB_HAKA_SPAWN_POE, true, haka, play),
               "VB_HAKA_SPAWN_POE should return true when enemy rando is off");
    ERC_ASSERT(GameInteractor_Should(VB_BIRI_SPAWN_JELLYFISH_UPON_DEATH, true, &vali, play),
               "VB_BIRI_SPAWN_JELLYFISH_UPON_DEATH should return true when enemy rando is off");
    ERC_ASSERT(GameInteractor_Should(VB_ENCOUNT1_SPAWN_STALCHILD_OR_WOLFOS, true, &encount1, play,
                                     static_cast<int>(ACTOR_EN_SKB), encountPos, 0),
               "VB_ENCOUNT1_SPAWN_STALCHILD_OR_WOLFOS should return true when enemy rando is off");
    ERC_ASSERT(GameInteractor_Should(VB_MORI_BIGST_SUMMON_STALFOS_PAIR, true, &moriBigst, play),
               "VB_MORI_BIGST_SUMMON_STALFOS_PAIR should return true when enemy rando is off");
    ERC_ASSERT(GameInteractor_Should(VB_HAKA_HUTA_SPAWN_KEESE, true, &hakaHuta, play),
               "VB_HAKA_HUTA_SPAWN_KEESE should return true when enemy rando is off");
    ERC_ASSERT(GameInteractor_Should(VB_HAKA_HUTA_SPAWN_REDEAD, true, &hakaHuta, play),
               "VB_HAKA_HUTA_SPAWN_REDEAD should return true when enemy rando is off");

    return 0;
}

int ErcRunTests() {
    Context_SetCurrentGame(GAME_OOT);

    // Avoid OTRGlobals lookups inside IsSceneMasterQuest during headless dispatch.
    CVarSetInteger(kErcMqWarpModeKey, WARP_MODE_OVERRIDE_VANILLA_AS_MQ);

    // (a) EnemyRandomizer.cpp must register exactly one ShipInit callback under RandomizedEnemies.
    ERC_ASSERT(ErcCountRegistrars(kErcEnemyRandoKey, "EnemyRandomizer.cpp") == 1,
               "EnemyRandomizer.cpp must register once under RandomizedEnemies");

    static PlayState play;
    std::memset(&play, 0, sizeof(play));
    play.sceneNum = SCENE_LOST_WOODS;
    OoT_gPlayState = &play;

    static GameInfo gameInfo;
    std::memset(&gameInfo, 0, sizeof(gameInfo));
    gGameInfo = &gameInfo;

    static EnBlkobj blkobj;
    std::memset(&blkobj, 0, sizeof(blkobj));
    blkobj.dyna.actor.world.pos.y = -100.0f;

    static BgHaka haka;
    std::memset(&haka, 0, sizeof(haka));
    haka.dyna.actor.world.pos.y = -100.0f;

    ActorEntry octorokEntry{};
    octorokEntry.id = ACTOR_EN_OKUTA;
    octorokEntry.pos.x = 100;
    octorokEntry.pos.y = 0;
    octorokEntry.pos.z = -200;
    octorokEntry.rot.x = 0;
    octorokEntry.rot.y = 0;
    octorokEntry.rot.z = 0;
    octorokEntry.params = 0;

    ActorEntry octorokBefore{};
    std::memcpy(&octorokBefore, &octorokEntry, sizeof(octorokEntry));

    // (b) When RandomizedEnemies is off, VB_SPAWN_ACTOR_ENTRY and the 9 other new VB IDs pass through untouched.
    CVarSetInteger(kErcEnemyRandoKey, ENEMY_RANDOMIZER_OFF);
    ErcRunRegistrar(kErcEnemyRandoKey, "EnemyRandomizer.cpp");

    Actor* ret = nullptr;
    ERC_ASSERT(GameInteractor_Should(VB_SPAWN_ACTOR_ENTRY, true, &play.actorCtx, &octorokEntry, &play, &ret),
               "VB_SPAWN_ACTOR_ENTRY should stay true when enemy randomizer is off");
    ERC_ASSERT(ret == nullptr, "VB_SPAWN_ACTOR_ENTRY should leave ret nullptr when enemy randomizer is off");
    if (ErcCheckOtherVBsOff(&play, &blkobj, &haka) != 0) {
        return 1;
    }

    // (c) When RandomizedEnemies is on, Lost Woods Octorok hits the GetRandomizedEnemy discard path (no spawn).
    CVarSetInteger(kErcEnemyRandoKey, ENEMY_RANDOMIZER_RANDOM);
    ErcRunRegistrar(kErcEnemyRandoKey, "EnemyRandomizer.cpp");

    ret = nullptr;
    ERC_ASSERT(!GameInteractor_Should(VB_SPAWN_ACTOR_ENTRY, true, &play.actorCtx, &octorokEntry, &play, &ret),
               "VB_SPAWN_ACTOR_ENTRY should return false when discarding a Lost Woods Octorok entry");
    ERC_ASSERT(ret == nullptr, "VB_SPAWN_ACTOR_ENTRY should leave ret nullptr when GetRandomizedEnemy returns 0");
    ERC_ASSERT(std::memcmp(&octorokEntry, &octorokBefore, sizeof(octorokEntry)) == 0,
               "Lost Woods Octorok discard path must leave ActorEntry untouched");

    // (d) OoT_Actor_SpawnEntry discards the Lost Woods Octorok without calling OoT_Actor_Spawn and resets gMapLoading.
    gMapLoading = 0;
    Actor* spawned = OoT_Actor_SpawnEntry(&play.actorCtx, &octorokEntry, &play);
    ERC_ASSERT(spawned == nullptr,
               "OoT_Actor_SpawnEntry should return NULL when VB_SPAWN_ACTOR_ENTRY discards Lost Woods Octorok");
    ERC_ASSERT(gMapLoading == 0, "OoT_Actor_SpawnEntry must reset gMapLoading to 0");
    ERC_ASSERT(std::memcmp(&octorokEntry, &octorokBefore, sizeof(octorokEntry)) == 0,
               "OoT_Actor_SpawnEntry discard path must leave ActorEntry untouched");

    // (e) Spirit Temple Deku Shield pot (ACTOR_OBJ_TSUBO, params 24597) rewrites local params -> 24067 and enters
    // OoT_Actor_Spawn without mutating ActorEntry (locking ccdd8e63f). Empty ZeldaArena makes allocation return NULL.
    play.sceneNum = SCENE_SPIRIT_TEMPLE;
    ActorEntry potEntry{};
    potEntry.id = ACTOR_OBJ_TSUBO;
    potEntry.pos.x = 100;
    potEntry.pos.y = 0;
    potEntry.pos.z = -200;
    potEntry.params = 24597;

    ret = nullptr;
    ERC_ASSERT(!GameInteractor_Should(VB_SPAWN_ACTOR_ENTRY, true, &play.actorCtx, &potEntry, &play, &ret),
               "VB_SPAWN_ACTOR_ENTRY should return false for ACTOR_OBJ_TSUBO pot rewrite");
    ERC_ASSERT(ret == nullptr, "VB_SPAWN_ACTOR_ENTRY should leave ret nullptr when ZeldaArena cannot allocate");
    ERC_ASSERT(potEntry.params == 24597, "VB_SPAWN_ACTOR_ENTRY must not mutate pot ActorEntry.params");

    gMapLoading = 0;
    Actor* spawnedPot = OoT_Actor_SpawnEntry(&play.actorCtx, &potEntry, &play);
    ERC_ASSERT(spawnedPot == nullptr, "OoT_Actor_SpawnEntry should return NULL when ZeldaArena cannot allocate");
    ERC_ASSERT(gMapLoading == 0, "OoT_Actor_SpawnEntry must reset gMapLoading to 0 after pot spawn");
    ERC_ASSERT(potEntry.params == 24597, "OoT_Actor_SpawnEntry must not mutate pot ActorEntry.params");

    // (f) Returning-false guard when original vanilla condition is already false.
    ERC_ASSERT(!GameInteractor_Should(VB_BLKOBJ_SPAWN_DARK_LINK, false, &blkobj, &play),
               "VB_BLKOBJ_SPAWN_DARK_LINK must preserve false vanilla condition");
    ERC_ASSERT(!GameInteractor_Should(VB_HAKA_SPAWN_POE, false, &haka, &play),
               "VB_HAKA_SPAWN_POE must preserve false vanilla condition");

    // (g) Turning RandomizedEnemies back off unregisters the hook so VB_SPAWN_ACTOR_ENTRY returns true again.
    CVarSetInteger(kErcEnemyRandoKey, ENEMY_RANDOMIZER_OFF);
    ErcRunRegistrar(kErcEnemyRandoKey, "EnemyRandomizer.cpp");

    ret = nullptr;
    ERC_ASSERT(GameInteractor_Should(VB_SPAWN_ACTOR_ENTRY, true, &play.actorCtx, &octorokEntry, &play, &ret),
               "VB_SPAWN_ACTOR_ENTRY must return true again after disabling RandomizedEnemies");
    ERC_ASSERT(ret == nullptr, "VB_SPAWN_ACTOR_ENTRY must leave ret nullptr after disabling RandomizedEnemies");

    // (h) Enemy list table (SoH 4e82ea192, upstream PR 6365): 60 live entries, Anubis / live Flare Dancer / Withered
    // Deku Baba labels, and commented-out Leever returns nullptr (Gerudo Thief is OoTDarkLinkFixes leg (f)).
    ERC_ASSERT(OoT_EnemyRandomizer_TestListSize() == 60, "(h): expected 60 live entries in randomizedEnemySpawnTable");
    const char* anubisLabel = OoT_EnemyRandomizer_TestListLabel(CVAR_ENHANCEMENT("RandomizedEnemyList.Anubis"));
    ERC_ASSERT(anubisLabel != nullptr && std::strcmp(anubisLabel, "Anubis") == 0,
               "(h): RandomizedEnemyList.Anubis label must be Anubis");
    const char* flareDancerLabel =
        OoT_EnemyRandomizer_TestListLabel(CVAR_ENHANCEMENT("RandomizedEnemyList.FlareDancer"));
    ERC_ASSERT(flareDancerLabel != nullptr && std::strcmp(flareDancerLabel, "Flare Dancer") == 0,
               "(h): RandomizedEnemyList.FlareDancer label must be Flare Dancer");
    const char* witheredBabaLabel =
        OoT_EnemyRandomizer_TestListLabel(CVAR_ENHANCEMENT("RandomizedEnemyList.WitheredBaba"));
    ERC_ASSERT(witheredBabaLabel != nullptr && std::strcmp(witheredBabaLabel, "Withered Deku Baba") == 0,
               "(h): RandomizedEnemyList.WitheredBaba label must be Withered Deku Baba");
    ERC_ASSERT(OoT_EnemyRandomizer_TestListLabel(CVAR_ENHANCEMENT("RandomizedEnemyList.Leever")) == nullptr,
               "(h): commented-out RandomizedEnemyList.Leever must return nullptr");

    // (i) UpdateSelectedEnemies reads each row's per-enemy key (EnemyEntry.cvar): with All off and two rows forced on,
    // turning one of them off drops the selected count by exactly one. Every CVar touched is put back as it was.
    {
        const ErcSavedCvar allSaved = ErcSaveCvar(kErcEnemyListAllKey);
        const ErcSavedCvar flareSaved = ErcSaveCvar(kErcEnemyListFlareDancerKey);
        const ErcSavedCvar babaSaved = ErcSaveCvar(kErcEnemyListWitheredBabaKey);
        CVarClear(kErcEnemyListAllKey);
        CVarSetInteger(kErcEnemyListFlareDancerKey, 1);
        CVarSetInteger(kErcEnemyListWitheredBabaKey, 1);
        const int baseline = OoT_EnemyRandomizer_TestSelectedCount();
        CVarSetInteger(kErcEnemyListFlareDancerKey, 0);
        const int withoutFlareDancer = OoT_EnemyRandomizer_TestSelectedCount();
        ErcRestoreCvar(babaSaved);
        ErcRestoreCvar(flareSaved);
        ErcRestoreCvar(allSaved);
        if (withoutFlareDancer != baseline - 1) {
            printf("[TEST] (i): baseline %d, with RandomizedEnemyList.FlareDancer off %d\n", baseline,
                   withoutFlareDancer);
        }
        ERC_ASSERT(withoutFlareDancer == baseline - 1,
                   "(i): UpdateSelectedEnemies must drop exactly the row whose RandomizedEnemyList key is 0");
    }

    // (j) Bari cannot spawn another Bari (fromBari = 1 -> 0; control fromBari = 0 -> 1).
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_LOST_WOODS, 0, ACTOR_EN_VALI, -1, 0, 1) == 0,
               "(j): Bari must not spawn another Bari when fromBari is 1");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_LOST_WOODS, 0, ACTOR_EN_VALI, -1, 0, 0) == 1,
               "(j): Bari must be allowed in Lost Woods when fromBari is 0");

    // (k) Non-MQ Spirit Temple room 27 is a clear room.
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_SPIRIT_TEMPLE, 27, ACTOR_EN_FZ, 0, 0, 0) == 0,
               "(k): Freezard must be excluded from non-MQ Spirit Temple room 27 clear room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_SPIRIT_TEMPLE, 5, ACTOR_EN_FZ, 0, 0, 0) == 1,
               "(k): Freezard must be allowed in non-MQ Spirit Temple room 5");

    // (l) Stalfos is refused in the child Spirit Temple clear room (room 1).
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_SPIRIT_TEMPLE, 1, ACTOR_EN_TEST, 2, 0, 0) == 0,
               "(l): Stalfos must be excluded from non-MQ Spirit Temple room 1");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_SPIRIT_TEMPLE, 5, ACTOR_EN_TEST, 2, 0, 0) == 1,
               "(l): Stalfos must be allowed in non-MQ Spirit Temple room 5");

    // (m) MQ rules: Fire Temple room 15 ceiling height (posY == 64) and Dodongo's Cavern room 6 clear room.
    CVarSetInteger(kErcMqWarpModeKey, WARP_MODE_OVERRIDE_MQ_AS_VANILLA);
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_FIRE_TEMPLE, 15, ACTOR_EN_ZF, -1, 64, 0) == 0,
               "(m): Lizalfos must be refused in MQ Fire Temple room 15 at posY 64");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_FIRE_TEMPLE, 15, ACTOR_EN_ZF, -1, 65, 0) == 1,
               "(m): Lizalfos must be allowed in MQ Fire Temple room 15 at posY 65");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_DODONGOS_CAVERN, 6, ACTOR_EN_FZ, 0, 0, 0) == 0,
               "(m): Freezard must be excluded from MQ Dodongo's Cavern room 6 clear room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_DODONGOS_CAVERN, 7, ACTOR_EN_FZ, 0, 0, 0) == 1,
               "(m): Freezard must be allowed in MQ Dodongo's Cavern room 7");
    // (p2) MQ clear rooms added by SoH e93ea5b91 / 3a8c68be6: Jabu-Jabu room 13 and Fire Temple room 24.
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_JABU_JABU, 13, ACTOR_EN_FZ, 0, 0, 0) == 0,
               "(p2): Freezard must be excluded from MQ Jabu-Jabu room 13 clear room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_JABU_JABU, 12, ACTOR_EN_FZ, 0, 0, 0) == 1,
               "(p2): Freezard must be allowed in MQ Jabu-Jabu room 12");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_FIRE_TEMPLE, 24, ACTOR_EN_FZ, 0, 0, 0) == 0,
               "(p2): Freezard must be excluded from MQ Fire Temple room 24 clear room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_FIRE_TEMPLE, 23, ACTOR_EN_FZ, 0, 0, 0) == 1,
               "(p2): Freezard must be allowed in MQ Fire Temple room 23");
    // (r) MQ Gerudo Training Ground room 1 is a timed room (refactored IsTimedRoom): no Bari.
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_GERUDO_TRAINING_GROUND, 1, ACTOR_EN_VALI, -1, 0, 0) == 0,
               "(r): Bari must be refused in MQ Gerudo Training Ground timed room 1");
    CVarSetInteger(kErcMqWarpModeKey, WARP_MODE_OVERRIDE_VANILLA_AS_MQ);

    // (r) Non-MQ timed rooms: Gerudo Training Ground room 1 and Jabu-Jabu room 12 refuse a Bari; GTG room 2 does not.
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_GERUDO_TRAINING_GROUND, 1, ACTOR_EN_VALI, -1, 0, 0) == 0,
               "(r): Bari must be refused in non-MQ Gerudo Training Ground timed room 1");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_GERUDO_TRAINING_GROUND, 2, ACTOR_EN_VALI, -1, 0, 0) == 1,
               "(r): Bari must be allowed in non-MQ Gerudo Training Ground room 2");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_JABU_JABU, 12, ACTOR_EN_VALI, -1, 0, 0) == 0,
               "(r): Bari must be refused in non-MQ Jabu-Jabu timed room 12");

    // (s) Gohma's room refuses only big Stalchildren, big Peahats and Baris (no clear/timed-room exclusions).
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_DEKU_TREE_BOSS, 0, ACTOR_EN_FZ, 0, 0, 0) == 1,
               "(s): Freezard must be allowed in Gohma's room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_DEKU_TREE_BOSS, 0, ACTOR_EN_VALI, -1, 0, 0) == 0,
               "(s): Bari must be refused in Gohma's room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_DEKU_TREE_BOSS, 0, ACTOR_EN_SKB, 20, 0, 0) == 0,
               "(s): big Stalchild must be refused in Gohma's room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_DEKU_TREE_BOSS, 0, ACTOR_EN_PEEHAT, -1, 0, 0) == 0,
               "(s): big Peahat must be refused in Gohma's room");

    // (n) Right Baby Dodongo in Dodongo's Cavern room 1 (posX == 1972.0f) is kept unrandomized.
    ERC_ASSERT(OoT_EnemyRandomizer_TestFoundToRandomize(SCENE_DODONGOS_CAVERN, 1, ACTOR_EN_DODOJR, 0, 1972.0f) == 0,
               "(n): Baby Dodongo at posX 1972.0f in Dodongo's Cavern room 1 must not randomize");
    ERC_ASSERT(OoT_EnemyRandomizer_TestFoundToRandomize(SCENE_DODONGOS_CAVERN, 1, ACTOR_EN_DODOJR, 0, 1971.0f) == 1,
               "(n): Baby Dodongo at posX 1971.0f in Dodongo's Cavern room 1 must randomize");

    // (o) Preserved later rules after the merge: Withered Deku Baba in clear rooms and Spirit room 2 Lizalfos.
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_SPIRIT_TEMPLE, 1, ACTOR_EN_KAREBABA, 0, 0, 0) == 0,
               "(o): Withered Deku Baba must be excluded from Spirit Temple room 1 clear room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_LOST_WOODS, 0, ACTOR_EN_KAREBABA, 0, 0, 0) == 1,
               "(o): Withered Deku Baba must be allowed in Lost Woods room 0");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_SPIRIT_TEMPLE, 2, ACTOR_EN_ZF, -1, 0, 0) == 0,
               "(o): Lizalfos must be excluded from Spirit Temple room 2");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_SPIRIT_TEMPLE, 5, ACTOR_EN_ZF, -1, 0, 0) == 1,
               "(o): Lizalfos must be allowed in Spirit Temple room 5");

    // (p) Non-MQ Fire Temple rooms 3 and 24 are clear rooms (SoH 3a8c68be6, upstream PR 7005).
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_FIRE_TEMPLE, 3, ACTOR_EN_FZ, 0, 0, 0) == 0,
               "(p): Freezard must be excluded from non-MQ Fire Temple room 3 clear room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_FIRE_TEMPLE, 24, ACTOR_EN_FZ, 0, 0, 0) == 0,
               "(p): Freezard must be excluded from non-MQ Fire Temple room 24 clear room");
    ERC_ASSERT(OoT_EnemyRandomizer_TestAllowedToSpawn(SCENE_FIRE_TEMPLE, 4, ACTOR_EN_FZ, 0, 0, 0) == 1,
               "(p): Freezard must be allowed in non-MQ Fire Temple room 4");

    // (q) Out-of-bounds enemy kill through OoT_Actor_UpdateBgCheckInfo -> VB_AFTER_ACTOR_UPDATE_BGCHECKINFO. The kill
    // does not depend on EnemyRandomizerAirWalkVoidouts, so the option is cleared here (ErcStateGuard restores it).
    {
        CVarClear(kErcAirWalkVoidoutsKey);

        CVarSetInteger(kErcEnemyRandoKey, ENEMY_RANDOMIZER_RANDOM);
        ErcRunRegistrar(kErcEnemyRandoKey, "EnemyRandomizer.cpp");

        static Player player;
        std::memset(&player, 0, sizeof(player));
        player.actor.world.pos.y = 0.0f;

        play.sceneNum = SCENE_SPIRIT_TEMPLE;
        play.roomCtx.curRoom.num = 1;
        play.actorCtx.actorLists[ACTORCAT_PLAYER].head = &player.actor;

        static Actor enemy;
        std::memset(&enemy, 0, sizeof(enemy));
        enemy.category = ACTORCAT_ENEMY;
        enemy.id = ACTOR_EN_TITE;
        enemy.floorBgId = BGCHECK_SCENE;
        enemy.floorPoly = nullptr;

        // Kill when > 1000 units below player in a clear room.
        enemy.world.pos.y = -2000.0f;
        enemy.update = ErcNoopActorFunc;
        enemy.draw = ErcNoopActorFunc;
        OoT_Actor_UpdateBgCheckInfo(&play, &enemy, 0.0f, 0.0f, 0.0f, 0);
        ERC_ASSERT(enemy.update == nullptr, "(q): OoT_Actor_UpdateBgCheckInfo must kill out-of-bounds ground enemy");

        // Do not kill at -500 (within 1000 units of player).
        enemy.world.pos.y = -500.0f;
        enemy.update = ErcNoopActorFunc;
        enemy.draw = ErcNoopActorFunc;
        OoT_Actor_UpdateBgCheckInfo(&play, &enemy, 0.0f, 0.0f, 0.0f, 0);
        ERC_ASSERT(enemy.update != nullptr, "(q): enemy within 1000 units below player must not be killed");

        // Non-MQ Fire Temple room 24 kills only past 1500 units; room 3 (also a clear room) at 1000.
        play.sceneNum = SCENE_FIRE_TEMPLE;
        play.roomCtx.curRoom.num = 24;
        enemy.world.pos.y = -1200.0f;
        enemy.update = ErcNoopActorFunc;
        enemy.draw = ErcNoopActorFunc;
        OoT_Actor_UpdateBgCheckInfo(&play, &enemy, 0.0f, 0.0f, 0.0f, 0);
        ERC_ASSERT(enemy.update != nullptr, "(q): Fire Temple room 24 enemy 1200 below player must not be killed");
        enemy.world.pos.y = -1600.0f;
        enemy.update = ErcNoopActorFunc;
        enemy.draw = ErcNoopActorFunc;
        OoT_Actor_UpdateBgCheckInfo(&play, &enemy, 0.0f, 0.0f, 0.0f, 0);
        ERC_ASSERT(enemy.update == nullptr, "(q): Fire Temple room 24 enemy 1600 below player must be killed");
        play.roomCtx.curRoom.num = 3;
        enemy.world.pos.y = -1200.0f;
        enemy.update = ErcNoopActorFunc;
        enemy.draw = ErcNoopActorFunc;
        OoT_Actor_UpdateBgCheckInfo(&play, &enemy, 0.0f, 0.0f, 0.0f, 0);
        ERC_ASSERT(enemy.update == nullptr, "(q): Fire Temple room 3 enemy 1200 below player must be killed");
        play.sceneNum = SCENE_SPIRIT_TEMPLE;
        play.roomCtx.curRoom.num = 1;

        // Do not kill non-enemy categories.
        enemy.world.pos.y = -2000.0f;
        enemy.category = ACTORCAT_PROP;
        enemy.update = ErcNoopActorFunc;
        enemy.draw = ErcNoopActorFunc;
        OoT_Actor_UpdateBgCheckInfo(&play, &enemy, 0.0f, 0.0f, 0.0f, 0);
        ERC_ASSERT(enemy.update != nullptr, "(q): ACTORCAT_PROP must not be killed");

        // Do not kill Keese (ACTOR_EN_FIREFLY).
        enemy.category = ACTORCAT_ENEMY;
        enemy.id = ACTOR_EN_FIREFLY;
        enemy.update = ErcNoopActorFunc;
        enemy.draw = ErcNoopActorFunc;
        OoT_Actor_UpdateBgCheckInfo(&play, &enemy, 0.0f, 0.0f, 0.0f, 0);
        ERC_ASSERT(enemy.update != nullptr, "(q): ACTOR_EN_FIREFLY must not be killed");

        // Do not kill outside clear/timed rooms.
        enemy.id = ACTOR_EN_TITE;
        play.sceneNum = SCENE_LOST_WOODS;
        enemy.update = ErcNoopActorFunc;
        enemy.draw = ErcNoopActorFunc;
        OoT_Actor_UpdateBgCheckInfo(&play, &enemy, 0.0f, 0.0f, 0.0f, 0);
        ERC_ASSERT(enemy.update != nullptr, "(q): enemy outside clear/timed rooms must not be killed");

        // Do not kill when RandomizedEnemies is off.
        play.sceneNum = SCENE_SPIRIT_TEMPLE;
        CVarSetInteger(kErcEnemyRandoKey, ENEMY_RANDOMIZER_OFF);
        ErcRunRegistrar(kErcEnemyRandoKey, "EnemyRandomizer.cpp");
        enemy.update = ErcNoopActorFunc;
        enemy.draw = ErcNoopActorFunc;
        OoT_Actor_UpdateBgCheckInfo(&play, &enemy, 0.0f, 0.0f, 0.0f, 0);
        ERC_ASSERT(enemy.update != nullptr, "(q): enemy must not be killed when RandomizedEnemies is off");

        play.roomCtx.curRoom.num = 0;
        play.actorCtx.actorLists[ACTORCAT_PLAYER].head = nullptr;
    }

    // (t) #1974: a released enemy counts down on its Peahat (or Stalfos-pair platform) only while that actor is still
    // linked in an actor list with the expected id; a freed or reused address keeps its value.
    {
        static EnPeehat peahat;
        std::memset(&peahat, 0, sizeof(peahat));
        peahat.actor.id = ACTOR_EN_PEEHAT;
        peahat.actor.category = ACTORCAT_ENEMY;
        ObjectExtension::GetInstance().Free(&peahat);
        const u32 generationA = OoT_EnemyRandomizer_PeahatReleaseTag(&peahat);
        ERC_ASSERT(OoT_EnemyRandomizer_PeahatReleaseTag(&peahat) == generationA,
                   "(t): a Peahat releasing again must keep its generation");

        static Actor otherEnemy;
        std::memset(&otherEnemy, 0, sizeof(otherEnemy));
        otherEnemy.id = ACTOR_EN_TITE;
        otherEnemy.category = ACTORCAT_ENEMY;

        // Peahat in the enemy list behind another enemy: the count goes down by one.
        otherEnemy.next = &peahat.actor;
        peahat.actor.prev = &otherEnemy;
        play.actorCtx.actorLists[ACTORCAT_ENEMY].head = &otherEnemy;
        peahat.unk_2FA = 2;
        OoT_EnemyRandomizer_PeahatReleaseCountdown(&play, &peahat, generationA);
        ERC_ASSERT(peahat.unk_2FA == 1, "(t): a listed Peahat's count must go down by one");

        // Peahat in no list (deleted): its old memory keeps its value.
        otherEnemy.next = nullptr;
        peahat.actor.prev = nullptr;
        peahat.unk_2FA = 2;
        OoT_EnemyRandomizer_PeahatReleaseCountdown(&play, &peahat, generationA);
        ERC_ASSERT(peahat.unk_2FA == 2, "(t): a Peahat in no actor list must keep its count");

        // An actor of another id now stands at the Peahat's address: it keeps its value.
        peahat.actor.id = ACTOR_EN_TITE;
        play.actorCtx.actorLists[ACTORCAT_ENEMY].head = &peahat.actor;
        OoT_EnemyRandomizer_PeahatReleaseCountdown(&play, &peahat, generationA);
        ERC_ASSERT(peahat.unk_2FA == 2, "(t): an actor of another id at the Peahat's address must keep its value");
        peahat.actor.id = ACTOR_EN_PEEHAT;

        // Peahat A is deleted (OoT_Actor_Delete frees its extensions) and a listed Peahat B now stands at its address:
        // A's released enemies must not count down on B, whether B has released nothing yet or has its own tag.
        ObjectExtension::GetInstance().Free(&peahat);
        OoT_EnemyRandomizer_PeahatReleaseCountdown(&play, &peahat, generationA);
        ERC_ASSERT(peahat.unk_2FA == 2, "(t): an untagged Peahat at a deleted Peahat's address must keep its count");
        const u32 generationB = OoT_EnemyRandomizer_PeahatReleaseTag(&peahat);
        ERC_ASSERT(generationB != generationA,
                   "(t): a new Peahat at a deleted Peahat's address needs a new generation");
        OoT_EnemyRandomizer_PeahatReleaseCountdown(&play, &peahat, generationA);
        ERC_ASSERT(peahat.unk_2FA == 2, "(t): a new Peahat must not count down for its predecessor's enemies");
        OoT_EnemyRandomizer_PeahatReleaseCountdown(&play, &peahat, generationB);
        ERC_ASSERT(peahat.unk_2FA == 1, "(t): a new Peahat must count down for its own enemies");
        ObjectExtension::GetInstance().Free(&peahat);

        // The Stalfos pair's platform: counted down while in the BG list, untouched once it is gone.
        static BgMoriBigst moriBigst;
        std::memset(&moriBigst, 0, sizeof(moriBigst));
        moriBigst.dyna.actor.id = ACTOR_BG_MORI_BIGST;
        moriBigst.dyna.actor.category = ACTORCAT_BG;
        moriBigst.dyna.actor.home.rot.z = 2;
        play.actorCtx.actorLists[ACTORCAT_BG].head = &moriBigst.dyna.actor;
        OoT_EnemyRandomizer_StalfosPairCountdown(&play, &moriBigst);
        ERC_ASSERT(moriBigst.dyna.actor.home.rot.z == 1, "(t): a listed Stalfos platform's count must go down by one");
        play.actorCtx.actorLists[ACTORCAT_BG].head = nullptr;
        OoT_EnemyRandomizer_StalfosPairCountdown(&play, &moriBigst);
        ERC_ASSERT(moriBigst.dyna.actor.home.rot.z == 1,
                   "(t): a Stalfos platform in no actor list must keep its count");

        play.actorCtx.actorLists[ACTORCAT_ENEMY].head = nullptr;
    }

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
