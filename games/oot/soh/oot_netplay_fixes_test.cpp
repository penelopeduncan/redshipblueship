/**
 * @file oot_netplay_fixes_test.cpp
 * @brief ROM-free, display-free, connection-free checks for OoT netplay,
 *        Anchor, DummyPlayer, and GameInteractor fixes (#1751, #1750).
 *
 * Legs:
 *   (a) Anchor::HandlePacket_PlayerUpdate: a PLAYER_UPDATE payload missing keys
 *       (e.g. sceneNum, linkAge, jointTable) is handled without throwing and
 *       applies defaults, while a complete payload populates client fields.
 *   (a2) A PLAYER_UPDATE whose linkAge, boots, shield, tunic or model group
 *       lies outside the player tables (one past the end, or -1) is dropped
 *       whole; the last valid value of each is applied (#1917). So is one
 *       whose sceneNum lies outside 0..SCENE_ID_MAX, the scene names the
 *       Anchor room window reads; SCENE_ID_MAX itself is applied.
 *   (b) DummyPlayer_Update: a client.unk_862 (draw id + 1) past this tree's
 *       draw table row count (GID_MAXIMUM, GID_MAXIMUM + 1) clamps to
 *       GID_STONE_OF_AGONY instead of indexing past OoT_sDrawItemTable; the
 *       last in-table value (GID_FISHING_POLE) and GID_OCARINA_TIME are kept;
 *       a negative unk_862 is bounded by its magnitude, as the draw takes ABS;
 *       and client.buttonItem0 populates player->heldItemId.
 *   (c) GameInteractor::IsGameplayPaused (and IsPlayerInControl): a null
 *       OoT_gPlayState (and a PlayState with null GET_PLAYER) returns safely
 *       without dereferencing NULL.
 *   (d) VB_BE_ELIGIBLE_FOR_GREAT_FAIRY_REWARD in a randomizer file (magic and
 *       spell fountains): the TimeSavers handler sets the fountain's
 *       RandomizerInf flag and answers false, so the vanilla reward is not
 *       granted on top of the randomized check.
 *   (e) Anchor::OnIncomingJson: PLAYER_UPDATEs from one sender coalesce into
 *       one pending update (not the unbounded queue), and
 *       ProcessIncomingPacketQueue applies the newest one.
 *   (f) OoT_Actor_Delete looks the ActorDB entry up AFTER the actor's destroy
 *       ran (Ship of Harkinian 178471bf2, #1749): a DummyPlayer deleted as
 *       ACTOR_EN_OE2, with no OnActorDestroy hook registered, is debited from
 *       ACTOR_PLAYER's numLoaded by DummyPlayer_Destroy's own id restore, and
 *       ACTOR_EN_OE2's count is left alone.
 *   (g) GameInteractionEffect::SetSceneFlag / UnsetSceneFlag bounds (#1986):
 *       out-of-range scene indices (124, -1, 0x10000) and flag numbers (switch
 *       or collectible 0x40, treasure or clear 0x20, -1, 0x10000) return
 *       NotPossible and leave gSaveContext.sceneFlags untouched; the last valid
 *       scene and flag numbers are written.
 *   (h) Anchor::HandlePacket_DamagePlayer (#1986): with a known client and no
 *       loaded save or play state, DAMAGE_PLAYER returns before reading the
 *       payload or player state.
 *   (i) DummyPlayer_Destroy (#1986): clears the client's player pointer when it
 *       still points to the destroyed actor, and leaves it untouched when
 *       RefreshClientActors has already pointed it to a new actor.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include "soh/Network/Anchor/Anchor.h"
#include <libultraship/libultraship.h>
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ObjectExtension/ObjectExtension.h"
#include "soh/ActorDB.h"
#include <nlohmann/json.hpp>

extern "C" {
#include "macros.h"
#include "variables.h"
#include "functions.h"
#include "src/overlays/actors/ovl_Bg_Dy_Yoseizo/z_bg_dy_yoseizo.h"
extern PlayState* OoT_gPlayState;
// z_draw.c: OoT_sDrawItemTable's row count.
s32 OoT_GetItem_DrawTableCount(void);
}

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <memory>
#include <mutex>
#include <vector>

struct AnchorNetplayFixesTestAccess {
    static void HandlePlayerUpdate(Anchor& anchor, nlohmann::json payload) {
        anchor.HandlePacket_PlayerUpdate(std::move(payload));
    }

    static void HandleDamagePlayer(Anchor& anchor, nlohmann::json payload) {
        anchor.HandlePacket_DamagePlayer(std::move(payload));
    }

    static void SetDummyPlayerClientId(Anchor& anchor, const Actor* actor, uint32_t clientId) {
        anchor.SetDummyPlayerClientId(actor, clientId);
    }

    static bool ShouldRefreshActors(const Anchor& anchor) {
        return anchor.shouldRefreshActors;
    }

    static void ResetShouldRefreshActors(Anchor& anchor) {
        anchor.shouldRefreshActors = false;
    }

    static size_t PendingPlayerUpdateCount(Anchor& anchor) {
        std::lock_guard<std::mutex> lock(anchor.incomingPacketQueueMutex);
        return anchor.pendingPlayerUpdates.size();
    }

    static size_t QueuedPacketCount(Anchor& anchor) {
        std::lock_guard<std::mutex> lock(anchor.incomingPacketQueueMutex);
        return anchor.incomingPacketQueue.size();
    }
};

// timesaver_hook_handlers.cpp: registered by the TimeSavers ShipInit registrar (on boot, and again when IS_RANDO or
// one of its TimeSavers keys changes).
void TimeSaverOnVanillaBehaviorHandler(GIVanillaBehavior id, bool* should, va_list originalArgs);

namespace {

struct NetplayTestGuard {
    Anchor* prevAnchor = Anchor::Instance;
    PlayState* prevPlayState = OoT_gPlayState;
    const Actor* trackedActor = nullptr;

    ~NetplayTestGuard() {
        if (trackedActor != nullptr) {
            ObjectExtension::GetInstance().Free(trackedActor);
        }
        Anchor::Instance = prevAnchor;
        OoT_gPlayState = prevPlayState;
    }
};

} // namespace

#define NETPLAY_ASSERT(cond, msg)                                 \
    do {                                                          \
        if (!(cond)) {                                            \
            printf("[TEST] FAIL (oot-netplay-fixes): %s\n", msg); \
            return 1;                                             \
        }                                                         \
    } while (0)

namespace {

// Calls the TimeSavers vanilla-behaviour handler the way GameInteractor_Should's dispatch does.
bool NetplayTimeSaverShould(GIVanillaBehavior id, bool* should, ...) {
    va_list args;
    va_start(args, should);
    TimeSaverOnVanillaBehaviorHandler(id, should, args);
    va_end(args);
    return *should;
}

// One fountain in a randomizer file: the handler must set the fountain's RandomizerInf flag (which queues the
// randomized check) and answer false, so BgDyYoseizo_CheckMagicAcquired kills the fairy before
// BgDyYoseizo_ChooseType can grant the vanilla magic, double magic, double defence or spell.
int NetplayCheckRandoFountain(PlayState* play, s16 sceneNum, RandomizerInf flag, const char* label) {
    play->sceneNum = sceneNum;
    std::unique_ptr<BgDyYoseizo> fairy = std::make_unique<BgDyYoseizo>();
    fairy->fountainType = 0;
    bool should = true;
    NetplayTimeSaverShould(VB_BE_ELIGIBLE_FOR_GREAT_FAIRY_REWARD, &should, fairy.get());
    if (!Flags_GetRandomizerInf(flag)) {
        printf("[TEST] FAIL (oot-netplay-fixes): %s: rando Great Fairy did not set its RandomizerInf flag\n", label);
        return 1;
    }
    if (should) {
        printf("[TEST] FAIL (oot-netplay-fixes): %s: rando Great Fairy VB stayed true, so the vanilla reward is "
               "granted on top of the randomized check\n",
               label);
        return 1;
    }
    return 0;
}

int NetplayRunGreatFairyLeg(PlayState* play) {
    // Flags_SetRandomizerInf dispatches OnFlagSet through the instance (no hook is registered here).
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    SaveContext* savedSave = static_cast<SaveContext*>(malloc(sizeof(SaveContext)));
    if (savedSave == nullptr) {
        printf("[TEST] FAIL (oot-netplay-fixes): could not allocate SaveContext snapshot\n");
        return 1;
    }
    memcpy(savedSave, &gSaveContext, sizeof(SaveContext));
    memset(&gSaveContext, 0, sizeof(SaveContext));
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    PlayState* prevPlayState = OoT_gPlayState;
    OoT_gPlayState = play;

    int failed = NetplayCheckRandoFountain(play, SCENE_GREAT_FAIRYS_FOUNTAIN_MAGIC, RAND_INF_DMT_GREAT_FAIRY_REWARD,
                                           "magic fountain (DMT)");
    if (failed == 0) {
        failed = NetplayCheckRandoFountain(play, SCENE_GREAT_FAIRYS_FOUNTAIN_SPELLS, RAND_INF_ZF_GREAT_FAIRY_REWARD,
                                           "spell fountain (ZF)");
    }

    OoT_gPlayState = prevPlayState;
    memcpy(&gSaveContext, savedSave, sizeof(SaveContext));
    free(savedSave);
    return failed;
}

// Sets one GameInteractor hook table aside for a leg and puts it back afterwards.
template <typename H> struct NetplayHooksAside {
    decltype(GameInteractor::RegisteredGameHooks<H>::functions) functions;
    decltype(GameInteractor::RegisteredGameHooks<H>::functionsForID) forId;
    decltype(GameInteractor::RegisteredGameHooks<H>::functionsForPtr) forPtr;
    decltype(GameInteractor::RegisteredGameHooks<H>::functionsForFilter) filters;
    NetplayHooksAside() {
        Swap();
    }
    ~NetplayHooksAside() {
        Swap();
    }
    void Swap() {
        functions.swap(GameInteractor::RegisteredGameHooks<H>::functions);
        forId.swap(GameInteractor::RegisteredGameHooks<H>::functionsForID);
        forPtr.swap(GameInteractor::RegisteredGameHooks<H>::functionsForPtr);
        filters.swap(GameInteractor::RegisteredGameHooks<H>::functionsForFilter);
    }
};

// (f): one DummyPlayer through the real OoT_Actor_Delete. Before 178471bf2 the entry was looked up before
// OoT_Actor_Destroy, so without Anchor's OnActorDestroy id restore the ACTOR_EN_OE2 entry was debited and
// ACTOR_PLAYER's leaked, which is what DummyPlayer_Destroy's own restore exists to prevent.
int NetplayRunActorDeleteLeg() {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    bool ownsActorDB = false;
    if (ActorDB::Instance == nullptr) {
        ActorDB::Instance = new ActorDB();
        ownsActorDB = true;
    }
    bool ownsArena = false;
    std::vector<uint8_t> arenaBuf;
    if (!ZeldaArena_IsInitalized()) {
        arenaBuf.assign(64 * 1024, 0);
        OoT_ZeldaArena_Init(arenaBuf.data(), arenaBuf.size());
        ownsArena = true;
    }
    GameInfo* const prevGameInfo = gGameInfo;
    std::unique_ptr<GameInfo> gameInfo = std::make_unique<GameInfo>();
    gGameInfo = gameInfo.get();
    std::unique_ptr<PlayState> play = std::make_unique<PlayState>();
    PlayState* const prevPlayState = OoT_gPlayState;
    OoT_gPlayState = play.get();
    Audio_ResetSounds();

    ActorDBEntry* const playerEntry = &ActorDB::Instance->RetrieveEntry(ACTOR_PLAYER).entry;
    ActorDBEntry* const oe2Entry = &ActorDB::Instance->RetrieveEntry(ACTOR_EN_OE2).entry;
    const s32 playerLoaded = playerEntry->numLoaded;
    const s32 oe2Loaded = oe2Entry->numLoaded;
    // Two clients each, so neither count reaches zero and no overlay reset runs.
    playerEntry->numLoaded = playerLoaded + 2;
    oe2Entry->numLoaded = oe2Loaded + 2;

    Actor* actor = static_cast<Actor*>(ZELDA_ARENA_MALLOC_DEBUG(sizeof(Actor)));
    int failed = 0;
    if (actor == nullptr) {
        printf("[TEST] FAIL (oot-netplay-fixes): could not allocate the DummyPlayer actor in the Zelda arena\n");
        failed = 1;
    } else {
        memset(actor, 0, sizeof(Actor));
        actor->id = ACTOR_EN_OE2;
        actor->category = ACTORCAT_NPC;
        actor->room = -1;
        actor->destroy = DummyPlayer_Destroy;
        play->actorCtx.actorLists[ACTORCAT_NPC].head = actor;
        play->actorCtx.actorLists[ACTORCAT_NPC].length = 1;
        play->actorCtx.total = 1;
        {
            NetplayHooksAside<GameInteractor::OnActorDestroy> destroyAside;
            OoT_Actor_Delete(&play->actorCtx, actor, play.get());
        }
        if (play->actorCtx.actorLists[ACTORCAT_NPC].head != nullptr) {
            printf("[TEST] FAIL (oot-netplay-fixes): OoT_Actor_Delete left the DummyPlayer in its category\n");
            failed = 1;
        } else if (playerEntry->numLoaded != playerLoaded + 1 || oe2Entry->numLoaded != oe2Loaded + 2) {
            printf("[TEST] FAIL (oot-netplay-fixes): deleting a DummyPlayer debited ACTOR_PLAYER %d -> %d and "
                   "ACTOR_EN_OE2 %d -> %d; want ACTOR_PLAYER only, as DummyPlayer_Destroy restores the id before the "
                   "ActorDB lookup\n",
                   (int)(playerLoaded + 2), (int)playerEntry->numLoaded, (int)(oe2Loaded + 2),
                   (int)oe2Entry->numLoaded);
            failed = 1;
        }
    }

    playerEntry->numLoaded = playerLoaded;
    oe2Entry->numLoaded = oe2Loaded;
    OoT_gPlayState = prevPlayState;
    gGameInfo = prevGameInfo;
    if (ownsArena) {
        OoT_ZeldaArena_Cleanup();
    }
    if (ownsActorDB) {
        delete ActorDB::Instance;
        ActorDB::Instance = nullptr;
    }
    return failed;
}

struct NetplaySaveAndPlayGuard {
    std::vector<uint8_t> savedSave;
    PlayState* prevPlayState;

    NetplaySaveAndPlayGuard() : savedSave(sizeof(SaveContext)), prevPlayState(OoT_gPlayState) {
        memcpy(savedSave.data(), &gSaveContext, sizeof(SaveContext));
    }

    ~NetplaySaveAndPlayGuard() {
        memcpy(&gSaveContext, savedSave.data(), sizeof(SaveContext));
        OoT_gPlayState = prevPlayState;
    }
};

GameInteractionEffectQueryResult NetplayApplySetSceneFlag(int32_t sceneNum, int32_t flagType, int32_t flag) {
    GameInteractionEffect::SetSceneFlag effect;
    effect.parameters[0] = sceneNum;
    effect.parameters[1] = flagType;
    effect.parameters[2] = flag;
    return effect.Apply();
}

GameInteractionEffectQueryResult NetplayApplyUnsetSceneFlag(int32_t sceneNum, int32_t flagType, int32_t flag) {
    GameInteractionEffect::UnsetSceneFlag effect;
    effect.parameters[0] = sceneNum;
    effect.parameters[1] = flagType;
    effect.parameters[2] = flag;
    return effect.Apply();
}

int NetplayRunSceneFlagBoundsLeg() {
    NetplaySaveAndPlayGuard stateGuard;
    std::unique_ptr<PlayState> localPlay = std::make_unique<PlayState>();
    std::unique_ptr<Player> selfPlayer = std::make_unique<Player>();

    const auto kPossible = GameInteractionEffectQueryResult::Possible;
    const auto kNotPossible = GameInteractionEffectQueryResult::NotPossible;
    const auto kTempNotPossible = GameInteractionEffectQueryResult::TemporarilyNotPossible;

    memset(&gSaveContext, 0, sizeof(SaveContext));
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.fileNum = 0;

    // Without a loaded play state, CanBeApplied stays TemporarilyNotPossible before the bounds check.
    OoT_gPlayState = nullptr;
    NETPLAY_ASSERT(NetplayApplySetSceneFlag(124, FLAG_SCENE_SWITCH, 0) == kTempNotPossible,
                   "SetSceneFlag with no play state did not return TemporarilyNotPossible");
    NETPLAY_ASSERT(NetplayApplyUnsetSceneFlag(124, FLAG_SCENE_SWITCH, 0) == kTempNotPossible,
                   "UnsetSceneFlag with no play state did not return TemporarilyNotPossible");

    localPlay->actorCtx.actorLists[ACTORCAT_PLAYER].head = &selfPlayer->actor;
    OoT_gPlayState = localPlay.get();

    const int32_t sceneCount = static_cast<int32_t>(ARRAY_COUNT(gSaveContext.sceneFlags));
    NETPLAY_ASSERT(sceneCount == 124, "premise: gSaveContext.sceneFlags count is no longer 124");

    struct BadSceneFlagCase {
        int32_t sceneNum;
        int32_t flagType;
        int32_t flag;
        const char* label;
    };
    const BadSceneFlagCase badCases[] = {
        { sceneCount, FLAG_SCENE_SWITCH, 0, "scene 124 (one past sceneFlags)" },
        { -1, FLAG_SCENE_SWITCH, 0, "scene -1 (negative scene index)" },
        { 0x10000, FLAG_SCENE_SWITCH, 0, "scene 0x10000 (narrows to 0 as int16_t)" },
        { 0, FLAG_SCENE_SWITCH, 0x40, "switch flag 0x40 (one past temporary switches)" },
        { 0, FLAG_SCENE_SWITCH, -1, "switch flag -1 (negative flag number)" },
        { 0, FLAG_SCENE_SWITCH, 0x10000, "switch flag 0x10000 (narrows to 0 as int16_t)" },
        { 0, FLAG_SCENE_COLLECTIBLE, 0x40, "collectible flag 0x40 (one past temporary collectibles)" },
        { 0, FLAG_SCENE_COLLECTIBLE, -1, "collectible flag -1 (negative flag number)" },
        { 0, FLAG_SCENE_TREASURE, 0x20, "treasure flag 0x20 (one past chest word)" },
        { 0, FLAG_SCENE_TREASURE, -1, "treasure flag -1 (negative flag number)" },
        { 0, FLAG_SCENE_CLEAR, 0x20, "clear flag 0x20 (one past clear word)" },
        { 0, FLAG_SCENE_CLEAR, -1, "clear flag -1 (negative flag number)" },
        { 0, 0x10000 + FLAG_SCENE_SWITCH, 0x40, "flag type 0x10001 (narrows to FLAG_SCENE_SWITCH as int16_t)" },
    };

    std::vector<uint8_t> expectedFlags(sizeof(gSaveContext.sceneFlags), 0);
    for (const BadSceneFlagCase& bad : badCases) {
        if (NetplayApplySetSceneFlag(bad.sceneNum, bad.flagType, bad.flag) != kNotPossible) {
            printf("[TEST] FAIL (oot-netplay-fixes): SetSceneFlag(%s) did not return NotPossible\n", bad.label);
            return 1;
        }
        if (memcmp(gSaveContext.sceneFlags, expectedFlags.data(), sizeof(gSaveContext.sceneFlags)) != 0) {
            printf("[TEST] FAIL (oot-netplay-fixes): SetSceneFlag(%s) modified gSaveContext.sceneFlags\n", bad.label);
            return 1;
        }
    }

    const int32_t lastScene = sceneCount - 1;
    localPlay->sceneNum = static_cast<s16>(lastScene);
    NETPLAY_ASSERT(NetplayApplySetSceneFlag(lastScene, FLAG_SCENE_SWITCH, 0x1F) == kPossible,
                   "SetSceneFlag rejected last valid persistent switch flag");
    NETPLAY_ASSERT(gSaveContext.sceneFlags[lastScene].swch == 0x80000000u,
                   "SetSceneFlag did not write last valid scene persistent switch flag");
    NETPLAY_ASSERT(NetplayApplySetSceneFlag(lastScene, FLAG_SCENE_SWITCH, 0x3F) == kPossible,
                   "SetSceneFlag rejected last valid temporary switch flag (0x3F)");
    NETPLAY_ASSERT(localPlay->actorCtx.flags.tempSwch == 0x80000000u,
                   "SetSceneFlag did not write last valid temporary switch flag (0x3F)");
    NETPLAY_ASSERT(NetplayApplySetSceneFlag(lastScene, FLAG_SCENE_COLLECTIBLE, 0x3F) == kPossible,
                   "SetSceneFlag rejected last valid collectible flag (0x3F)");
    NETPLAY_ASSERT(localPlay->actorCtx.flags.tempCollect == 0x80000000u,
                   "SetSceneFlag did not write last valid temporary collectible flag (0x3F)");
    NETPLAY_ASSERT(NetplayApplySetSceneFlag(lastScene, FLAG_SCENE_TREASURE, 0x1F) == kPossible,
                   "SetSceneFlag rejected last valid treasure flag (0x1F)");
    NETPLAY_ASSERT(gSaveContext.sceneFlags[lastScene].chest == 0x80000000u,
                   "SetSceneFlag did not write last valid scene treasure flag (0x1F)");
    NETPLAY_ASSERT(NetplayApplySetSceneFlag(lastScene, FLAG_SCENE_CLEAR, 0x1F) == kPossible,
                   "SetSceneFlag rejected last valid clear flag (0x1F)");
    NETPLAY_ASSERT(gSaveContext.sceneFlags[lastScene].clear == 0x80000000u,
                   "SetSceneFlag did not write last valid scene clear flag (0x1F)");
    NETPLAY_ASSERT(NetplayApplySetSceneFlag(0, FLAG_NONE, 0x40) == kPossible,
                   "SetSceneFlag rejected an ignored non-scene flagType");

    memset(gSaveContext.sceneFlags, 0xFF, sizeof(gSaveContext.sceneFlags));
    memset(&localPlay->actorCtx.flags, 0xFF, sizeof(localPlay->actorCtx.flags));
    expectedFlags.assign(sizeof(gSaveContext.sceneFlags), 0xFF);
    for (const BadSceneFlagCase& bad : badCases) {
        if (NetplayApplyUnsetSceneFlag(bad.sceneNum, bad.flagType, bad.flag) != kNotPossible) {
            printf("[TEST] FAIL (oot-netplay-fixes): UnsetSceneFlag(%s) did not return NotPossible\n", bad.label);
            return 1;
        }
        if (memcmp(gSaveContext.sceneFlags, expectedFlags.data(), sizeof(gSaveContext.sceneFlags)) != 0) {
            printf("[TEST] FAIL (oot-netplay-fixes): UnsetSceneFlag(%s) modified gSaveContext.sceneFlags\n", bad.label);
            return 1;
        }
    }

    NETPLAY_ASSERT(NetplayApplyUnsetSceneFlag(lastScene, FLAG_SCENE_SWITCH, 0x1F) == kPossible,
                   "UnsetSceneFlag rejected last valid persistent switch flag");
    NETPLAY_ASSERT(gSaveContext.sceneFlags[lastScene].swch == 0x7FFFFFFFu,
                   "UnsetSceneFlag did not clear last valid scene persistent switch flag");
    NETPLAY_ASSERT(NetplayApplyUnsetSceneFlag(lastScene, FLAG_SCENE_SWITCH, 0x3F) == kPossible,
                   "UnsetSceneFlag rejected last valid temporary switch flag (0x3F)");
    NETPLAY_ASSERT(localPlay->actorCtx.flags.tempSwch == 0x7FFFFFFFu,
                   "UnsetSceneFlag did not clear last valid temporary switch flag (0x3F)");
    NETPLAY_ASSERT(NetplayApplyUnsetSceneFlag(lastScene, FLAG_SCENE_TREASURE, 0x1F) == kPossible,
                   "UnsetSceneFlag rejected last valid treasure flag (0x1F)");
    NETPLAY_ASSERT(gSaveContext.sceneFlags[lastScene].chest == 0x7FFFFFFFu,
                   "UnsetSceneFlag did not clear last valid scene treasure flag (0x1F)");

    return 0;
}

int NetplayRunDamagePlayerLeg(Anchor& anchor, uint32_t clientId, Player* dummyPlayer) {
    NetplaySaveAndPlayGuard stateGuard;
    std::unique_ptr<PlayState> localPlay = std::make_unique<PlayState>();
    std::unique_ptr<Player> selfPlayer = std::make_unique<Player>();

    AnchorClient& client = anchor.clients[clientId];
    const std::string prevVersion = client.clientVersion;
    Player* const prevClientPlayer = client.player;
    client.clientVersion = Anchor::clientVersion;
    client.player = dummyPlayer;

    memset(&gSaveContext, 0, sizeof(SaveContext));
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.fileNum = 0;

    // With a known client and no play state, HandlePacket_DamagePlayer returns before reading the payload or play.
    OoT_gPlayState = nullptr;
    nlohmann::json incompletePayload;
    incompletePayload["type"] = Anchor::DAMAGE_PLAYER;
    try {
        AnchorNetplayFixesTestAccess::HandleDamagePlayer(anchor, std::move(incompletePayload));
    } catch (const std::exception& e) {
        printf("[TEST] FAIL (oot-netplay-fixes): HandlePacket_DamagePlayer read the payload with no save loaded: %s\n",
               e.what());
        return 1;
    }

    nlohmann::json stunPayload;
    stunPayload["type"] = Anchor::DAMAGE_PLAYER;
    stunPayload["clientId"] = clientId;
    stunPayload["damageEffect"] = DUMMY_PLAYER_HIT_RESPONSE_STUN;
    stunPayload["damage"] = 2;
    stunPayload["quiet"] = true;

    anchor.OnIncomingJson(stunPayload);
    anchor.ProcessIncomingPacketQueue();

    // With a play state and player present, an unloaded save still returns without applying damage.
    localPlay->actorCtx.actorLists[ACTORCAT_PLAYER].head = &selfPlayer->actor;
    OoT_gPlayState = localPlay.get();
    gSaveContext.gameMode = GAMEMODE_TITLE_SCREEN;
    anchor.OnIncomingJson(stunPayload);
    anchor.ProcessIncomingPacketQueue();

    int failed = 0;
    if (selfPlayer->actor.colChkInfo.damage != 0 || selfPlayer->actor.freezeTimer != 0) {
        printf("[TEST] FAIL (oot-netplay-fixes): DAMAGE_PLAYER applied damage while save was not loaded\n");
        failed = 1;
    } else {
        // Anti-vacuity: once a save is loaded, the same packet reaches HandlePacket_DamagePlayer and stuns self.
        gSaveContext.gameMode = GAMEMODE_NORMAL;
        anchor.OnIncomingJson(stunPayload);
        anchor.ProcessIncomingPacketQueue();
        if (selfPlayer->actor.colChkInfo.damage != 16 || selfPlayer->actor.freezeTimer != 20) {
            printf("[TEST] FAIL (oot-netplay-fixes): DAMAGE_PLAYER did not apply stun when save was loaded\n");
            failed = 1;
        }
    }

    client.clientVersion = prevVersion;
    client.player = prevClientPlayer;
    return failed;
}

} // namespace

extern "C" int OoT_NetplayFixes_RunHeadless(void) {
    constexpr uint32_t kClientId = 42u;

    std::unique_ptr<Anchor> anchor = std::make_unique<Anchor>();
    std::unique_ptr<PlayState> play = std::make_unique<PlayState>();
    std::unique_ptr<Player> player = std::make_unique<Player>();
    NetplayTestGuard guard;

    Anchor::Instance = anchor.get();
    AnchorNetplayFixesTestAccess::SetDummyPlayerClientId(*anchor, &player->actor, kClientId);
    guard.trackedActor = &player->actor;

    // ---- (a) HandlePacket_PlayerUpdate missing key vs complete payload ----
    AnchorClient& client = anchor->clients[kClientId];
    client.clientId = kClientId;
    client.linkAge = LINK_AGE_CHILD;
    client.sceneNum = 0x12;
    client.unk_862 = 99;
    AnchorNetplayFixesTestAccess::ResetShouldRefreshActors(*anchor);

    try {
        AnchorNetplayFixesTestAccess::HandlePlayerUpdate(*anchor, nlohmann::json{ { "clientId", kClientId } });
    } catch (const std::exception& e) {
        printf("[TEST] FAIL (oot-netplay-fixes): HandlePacket_PlayerUpdate threw on partial payload: %s\n", e.what());
        return 1;
    }

    NETPLAY_ASSERT(client.sceneNum == (s16)SCENE_ID_MAX,
                   "partial PLAYER_UPDATE did not default missing sceneNum to SCENE_ID_MAX");
    NETPLAY_ASSERT(client.linkAge == (s32)LINK_AGE_ADULT,
                   "partial PLAYER_UPDATE did not default missing linkAge to LINK_AGE_ADULT");
    NETPLAY_ASSERT(client.unk_862 == 0, "partial PLAYER_UPDATE did not default missing unk_862 to 0");
    NETPLAY_ASSERT(AnchorNetplayFixesTestAccess::ShouldRefreshActors(*anchor),
                   "linkAge change in HandlePacket_PlayerUpdate did not flag shouldRefreshActors");

    std::vector<int> jointArray;
    jointArray.reserve(24 * 3);
    for (int i = 0; i < 24 * 3; i++) {
        jointArray.push_back(i + 1);
    }

    AnchorNetplayFixesTestAccess::ResetShouldRefreshActors(*anchor);
    nlohmann::json fullPayload = {
        { "clientId", kClientId },
        { "sceneNum", 0x55 },
        { "entranceIndex", 0x0123 },
        { "linkAge", LINK_AGE_CHILD },
        { "posRot",
          {
              { "pos", { { "x", 12.5f }, { "y", -3.0f }, { "z", 44.25f } } },
              { "rot", { { "x", 100 }, { "y", 200 }, { "z", 300 } } },
          } },
        { "jointTable", jointArray },
        { "prevTransl", { { "x", 7 }, { "y", 8 }, { "z", 9 } } },
        { "movementFlags", 5 },
        { "upperLimbRot", { { "x", 11 }, { "y", 22 }, { "z", 33 } } },
        { "currentBoots", 1 },
        { "currentShield", 2 },
        { "currentTunic", PLAYER_TUNIC_ZORA },
        { "stateFlags1", 0x12345678u },
        { "stateFlags2", 0x00ABCDEFu },
        { "buttonItem0", 4 },
        { "itemAction", 6 },
        { "heldItemAction", 7 },
        { "modelGroup", 8 },
        { "invincibilityTimer", 9 },
        { "unk_862", (s16)GID_OCARINA_TIME },
        { "unk_85C", 2.5f },
        { "actionVar1", -3 },
    };

    try {
        AnchorNetplayFixesTestAccess::HandlePlayerUpdate(*anchor, std::move(fullPayload));
    } catch (const std::exception& e) {
        printf("[TEST] FAIL (oot-netplay-fixes): HandlePacket_PlayerUpdate threw on complete payload: %s\n", e.what());
        return 1;
    }

    NETPLAY_ASSERT(client.sceneNum == 0x55, "complete PLAYER_UPDATE did not update sceneNum");
    NETPLAY_ASSERT(client.entranceIndex == 0x0123, "complete PLAYER_UPDATE did not update entranceIndex");
    NETPLAY_ASSERT(client.linkAge == LINK_AGE_CHILD, "complete PLAYER_UPDATE did not update linkAge");
    NETPLAY_ASSERT(client.posRot.pos.x == 12.5f && client.posRot.pos.y == -3.0f && client.posRot.pos.z == 44.25f,
                   "complete PLAYER_UPDATE did not update posRot.pos");
    NETPLAY_ASSERT(client.posRot.rot.x == 100 && client.posRot.rot.y == 200 && client.posRot.rot.z == 300,
                   "complete PLAYER_UPDATE did not update posRot.rot");
    NETPLAY_ASSERT(client.jointTable[0].x == 1 && client.jointTable[0].y == 2 && client.jointTable[0].z == 3,
                   "complete PLAYER_UPDATE did not update jointTable[0]");
    NETPLAY_ASSERT(client.jointTable[23].x == 70 && client.jointTable[23].y == 71 && client.jointTable[23].z == 72,
                   "complete PLAYER_UPDATE did not update jointTable[23]");
    NETPLAY_ASSERT(client.movementFlags == 5, "complete PLAYER_UPDATE did not update movementFlags");
    NETPLAY_ASSERT(client.prevTransl.x == 7 && client.prevTransl.y == 8 && client.prevTransl.z == 9,
                   "complete PLAYER_UPDATE did not update prevTransl");
    NETPLAY_ASSERT(client.upperLimbRot.x == 11 && client.upperLimbRot.y == 22 && client.upperLimbRot.z == 33,
                   "complete PLAYER_UPDATE did not update upperLimbRot");
    NETPLAY_ASSERT(client.currentBoots == 1 && client.currentShield == 2 && client.currentTunic == PLAYER_TUNIC_ZORA,
                   "complete PLAYER_UPDATE did not update equips");
    NETPLAY_ASSERT(client.stateFlags1 == 0x12345678u && client.stateFlags2 == 0x00ABCDEFu,
                   "complete PLAYER_UPDATE did not update stateFlags");
    NETPLAY_ASSERT(client.buttonItem0 == 4 && client.itemAction == 6 && client.heldItemAction == 7 &&
                       client.modelGroup == 8 && client.invincibilityTimer == 9,
                   "complete PLAYER_UPDATE did not update action/model/timer fields");
    NETPLAY_ASSERT(client.unk_862 == (s16)GID_OCARINA_TIME && client.unk_85C == 2.5f && client.actionVar1 == -3,
                   "complete PLAYER_UPDATE did not update draw-id/actionVar1 fields");

    // ---- (a2) PLAYER_UPDATE values that index the dummy player's tables ----
    // One past the table and -1 drop the whole update (sceneNum stays put); the last valid value is applied.
    struct PlayerTableKey {
        const char* key;
        int pastEnd;
        int lastValid;
    };
    const PlayerTableKey tableKeys[] = {
        { "linkAge", LINK_AGE_CHILD + 1, LINK_AGE_CHILD },
        { "currentBoots", PLAYER_BOOTS_MAX, PLAYER_BOOTS_MAX - 1 },
        { "currentShield", PLAYER_SHIELD_MAX, PLAYER_SHIELD_MAX - 1 },
        { "currentTunic", PLAYER_TUNIC_MAX, PLAYER_TUNIC_MAX - 1 },
        { "modelGroup", PLAYER_MODELGROUP_MAX, PLAYER_MODELGROUP_MAX - 1 },
    };
    for (const PlayerTableKey& tableKey : tableKeys) {
        for (int badValue : { tableKey.pastEnd, -1 }) {
            client.sceneNum = 0x55;
            AnchorNetplayFixesTestAccess::HandlePlayerUpdate(
                *anchor, nlohmann::json{ { "clientId", kClientId }, { "sceneNum", 0x66 }, { tableKey.key, badValue } });
            if (client.sceneNum != 0x55) {
                printf("[TEST] FAIL (oot-netplay-fixes): PLAYER_UPDATE with %s %d past the player tables was applied\n",
                       tableKey.key, badValue);
                return 1;
            }
        }
        AnchorNetplayFixesTestAccess::HandlePlayerUpdate(
            *anchor,
            nlohmann::json{ { "clientId", kClientId }, { "sceneNum", 0x66 }, { tableKey.key, tableKey.lastValid } });
        if (client.sceneNum != 0x66) {
            printf("[TEST] FAIL (oot-netplay-fixes): PLAYER_UPDATE with the last valid %s (%d) was dropped\n",
                   tableKey.key, tableKey.lastValid);
            return 1;
        }
    }
    // A sceneNum outside the scene names (SohUtils::GetSceneName, 0..SCENE_ID_MAX) drops the update too
    // (entranceIndex stays put); SCENE_ID_MAX, the "no scene" value, is applied.
    for (int badScene : { (int)SCENE_ID_MAX + 1, -1 }) {
        client.sceneNum = 0x55;
        client.entranceIndex = 0x11;
        AnchorNetplayFixesTestAccess::HandlePlayerUpdate(
            *anchor, nlohmann::json{ { "clientId", kClientId }, { "sceneNum", badScene }, { "entranceIndex", 0x22 } });
        if (client.sceneNum != 0x55 || client.entranceIndex != 0x11) {
            printf("[TEST] FAIL (oot-netplay-fixes): PLAYER_UPDATE with sceneNum %d outside the scene table was "
                   "applied\n",
                   badScene);
            return 1;
        }
    }
    AnchorNetplayFixesTestAccess::HandlePlayerUpdate(
        *anchor,
        nlohmann::json{ { "clientId", kClientId }, { "sceneNum", (int)SCENE_ID_MAX }, { "entranceIndex", 0x22 } });
    NETPLAY_ASSERT(client.sceneNum == (s16)SCENE_ID_MAX && client.entranceIndex == 0x22,
                   "PLAYER_UPDATE with sceneNum SCENE_ID_MAX was dropped");
    client.sceneNum = 0x55;

    // ---- (b) DummyPlayer_Update unk_862 clamp ----
    play->sceneNum = 0x55;
    OoT_gPlayState = play.get();
    anchor->roomState.pvpMode = 0;

    client.online = true;
    client.isSaveLoaded = true;
    client.movementFlags = 0;
    client.modelGroup = 0;
    player->modelGroup = 0;

    // unk_862 is draw id + 1. This tree's draw table has no GID_FISHING_POLE row, so its row count is
    // GID_MAXIMUM - 1 and unk_862 == GID_MAXIMUM (a peer holding the randomizer Fishing Pole) is out of range.
    NETPLAY_ASSERT(OoT_GetItem_DrawTableCount() == (s32)GID_FISHING_POLE,
                   "premise: OoT_sDrawItemTable row count is no longer GID_FISHING_POLE; re-derive the clamp legs");

    client.unk_862 = (s16)(GID_MAXIMUM + 1);
    DummyPlayer_Update(&player->actor, play.get());
    NETPLAY_ASSERT(player->unk_862 == (s16)GID_STONE_OF_AGONY,
                   "DummyPlayer_Update did not clamp out-of-range unk_862 to GID_STONE_OF_AGONY");

    client.unk_862 = (s16)GID_MAXIMUM;
    DummyPlayer_Update(&player->actor, play.get());
    NETPLAY_ASSERT(player->unk_862 == (s16)GID_STONE_OF_AGONY,
                   "DummyPlayer_Update kept unk_862 == GID_MAXIMUM, one row past OoT_sDrawItemTable");

    client.unk_862 = (s16)GID_FISHING_POLE;
    DummyPlayer_Update(&player->actor, play.get());
    NETPLAY_ASSERT(player->unk_862 == (s16)GID_FISHING_POLE,
                   "DummyPlayer_Update clamped the last in-table unk_862 (GID_FISHING_POLE, draws row 0x7D)");

    // A negative unk_862 is a get-item not drawn yet; the draw takes ABS(unk_862), so the magnitude is bounded too.
    client.unk_862 = (s16)(-GID_MAXIMUM);
    DummyPlayer_Update(&player->actor, play.get());
    NETPLAY_ASSERT(player->unk_862 == (s16)GID_STONE_OF_AGONY,
                   "DummyPlayer_Update kept unk_862 == -GID_MAXIMUM, whose ABS draws one row past OoT_sDrawItemTable");

    client.unk_862 = (s16)(-GID_FISHING_POLE);
    DummyPlayer_Update(&player->actor, play.get());
    NETPLAY_ASSERT(player->unk_862 == (s16)(-GID_FISHING_POLE),
                   "DummyPlayer_Update clamped unk_862 == -GID_FISHING_POLE, whose ABS is the last in-table row");

    client.unk_862 = (s16)GID_OCARINA_TIME;
    DummyPlayer_Update(&player->actor, play.get());
    NETPLAY_ASSERT(player->unk_862 == (s16)GID_OCARINA_TIME, "DummyPlayer_Update altered valid unk_862 draw id");

    player->heldItemId = ITEM_NONE;
    client.buttonItem0 = ITEM_SWORD_MASTER;
    DummyPlayer_Update(&player->actor, play.get());
    NETPLAY_ASSERT(player->heldItemId == ITEM_SWORD_MASTER,
                   "DummyPlayer_Update did not copy client.buttonItem0 into player->heldItemId");

    // ---- (c) GameInteractor::IsGameplayPaused / IsPlayerInControl null PlayState ----
    OoT_gPlayState = NULL;
    NETPLAY_ASSERT(GameInteractor::IsGameplayPaused(),
                   "GameInteractor::IsGameplayPaused returned false on null OoT_gPlayState");
    NETPLAY_ASSERT(!GameInteractor::IsPlayerInControl(),
                   "GameInteractor::IsPlayerInControl returned true on null OoT_gPlayState");

    OoT_gPlayState = play.get();
    NETPLAY_ASSERT(GameInteractor::IsGameplayPaused(),
                   "GameInteractor::IsGameplayPaused returned false when GET_PLAYER(OoT_gPlayState) is NULL");
    NETPLAY_ASSERT(!GameInteractor::IsPlayerInControl(),
                   "GameInteractor::IsPlayerInControl returned true when GET_PLAYER(OoT_gPlayState) is NULL");

    // ---- (d) Great Fairy VB in a randomizer file (942134669 port) ----
    if (NetplayRunGreatFairyLeg(play.get()) != 0) {
        return 1;
    }

    // ---- (e) PLAYER_UPDATE coalescing on the receive side ----
    client.sceneNum = 0x12;
    AnchorNetplayFixesTestAccess::ResetShouldRefreshActors(*anchor);
    anchor->OnIncomingJson(nlohmann::json{ { "type", Anchor::PLAYER_UPDATE },
                                           { "clientId", kClientId },
                                           { "sceneNum", 0x10 },
                                           { "linkAge", LINK_AGE_CHILD },
                                           { "quiet", true } });
    anchor->OnIncomingJson(nlohmann::json{ { "type", Anchor::PLAYER_UPDATE },
                                           { "clientId", kClientId },
                                           { "sceneNum", 0x11 },
                                           { "linkAge", LINK_AGE_CHILD },
                                           { "quiet", true } });
    NETPLAY_ASSERT(AnchorNetplayFixesTestAccess::PendingPlayerUpdateCount(*anchor) == 1,
                   "two PLAYER_UPDATEs from one sender were not coalesced into one pending update");
    NETPLAY_ASSERT(AnchorNetplayFixesTestAccess::QueuedPacketCount(*anchor) == 0,
                   "a PLAYER_UPDATE was pushed onto the unbounded incoming packet queue");
    NETPLAY_ASSERT(client.sceneNum == 0x12, "PLAYER_UPDATE was applied on the receive side instead of being queued");
    anchor->ProcessIncomingPacketQueue();
    NETPLAY_ASSERT(client.sceneNum == 0x11, "ProcessIncomingPacketQueue did not apply the newest PLAYER_UPDATE");
    NETPLAY_ASSERT(AnchorNetplayFixesTestAccess::PendingPlayerUpdateCount(*anchor) == 0,
                   "ProcessIncomingPacketQueue left a pending PLAYER_UPDATE behind");

    // ---- (f) OoT_Actor_Delete debits the id DummyPlayer_Destroy restores ----
    if (NetplayRunActorDeleteLeg() != 0) {
        return 1;
    }

    // ---- (g) SetSceneFlag / UnsetSceneFlag bounds in CanBeApplied (#1986) ----
    if (NetplayRunSceneFlagBoundsLeg() != 0) {
        return 1;
    }

    // ---- (h) DAMAGE_PLAYER returns when !IsSaveLoaded() (#1986) ----
    if (NetplayRunDamagePlayerLeg(*anchor, kClientId, player.get()) != 0) {
        return 1;
    }

    // ---- (i) DummyPlayer_Destroy clears client.player only when it points to this actor (#1986) ----
    client.player = player.get();
    player->actor.id = ACTOR_EN_OE2;
    DummyPlayer_Destroy(&player->actor, play.get());
    NETPLAY_ASSERT(client.player == nullptr, "DummyPlayer_Destroy did not clear client.player for its own actor");
    NETPLAY_ASSERT(player->actor.id == ACTOR_PLAYER, "DummyPlayer_Destroy did not restore actor->id to ACTOR_PLAYER");

    std::unique_ptr<Player> replacementDummy = std::make_unique<Player>();
    client.player = replacementDummy.get();
    player->actor.id = ACTOR_EN_OE2;
    DummyPlayer_Destroy(&player->actor, play.get());
    NETPLAY_ASSERT(client.player == replacementDummy.get(),
                   "DummyPlayer_Destroy cleared client.player when it already pointed to another actor");
    NETPLAY_ASSERT(player->actor.id == ACTOR_PLAYER, "DummyPlayer_Destroy did not restore actor->id on old dummy");
    client.player = nullptr;

    printf("[TEST] PASS: oot-netplay-fixes - PlayerUpdate partial/full payload, DummyPlayer unk_862 clamp, null "
           "PlayState paused check, rando Great Fairy VB, PLAYER_UPDATE coalescing, DummyPlayer delete "
           "ActorDB debit, scene flag bounds, DAMAGE_PLAYER IsSaveLoaded guard, and DummyPlayer_Destroy client "
           "pointer cleanup\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
