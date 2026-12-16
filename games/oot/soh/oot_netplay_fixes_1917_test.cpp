/**
 * @file oot_netplay_fixes_1917_test.cpp
 * ROM-free, display-free lock for backport packet #1929 (slice of #1917:
 * upstream PR 6650 commit b61db7702 partial, upstream PR 7493 commit 4017a605d,
 * upstream PR 7550 commit a38b133f0 partial).
 * CTest label "redship", row OoTNetplayFixes1917 in CMake/SingleExecutable.cmake,
 * dispatch "oot-netplay-fixes-1917" in src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. ShipInit registrars (under "*" and CVAR_REMOTE_CROWD_CONTROL("Enabled"))
 * for CrowdControl.cpp, queued Crowd Control payload execution on GameInteractor_ExecuteOnGameFrameUpdate,
 * AddOrTakeAmmo floor clamping, timed-effect removal retry on Disable, Return_Item Giant's Knife
 * reporting, and Crowd Control version responses. NF8-NF13: Anchor packets from another player's game carrying a
 * number one past what it indexes, -1, and the last valid value, sent through Anchor::OnIncomingJson and
 * ProcessIncomingPacketQueue (SET_FLAG, UNSET_FLAG, TELEPORT_TO, UPDATE_DUNGEON_ITEMS, SET_CHECK_STATUS, GIVE_ITEM,
 * PLAYER_SFX, and UPDATE_TEAM_STATE's scene flags and queue), most with a compare of the whole save. NF14: UNSET_FLAG
 * of a randomizer flag on a save that is not a randomizer save. NF15: a client state's sceneNum outside the scene
 * names. NF16: TELEPORT_TO's room past the destination's rooms, through OoT_Room_GetFrontRoom (z_room.c).
 *
 * WHAT ONLY A PERSON IN-GAME CAN CHECK. A live Crowd Control socket session across both games
 * and crossings, disabling Crowd Control with an active timed effect during a textbox or MM,
 * and Anchor / Sail partners receiving a Giant's Knife.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++.
#include <z64.h>
#include "variables.h"
#include "macros.h"

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Network/CrowdControl/CrowdControl.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/Enhancements/item-tables/ItemTableManager.h"
#include "soh/Network/Anchor/Anchor.h"
#include "soh/Network/Anchor/JsonConversions.hpp"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/logic.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

extern "C" {
extern PlayState* OoT_gPlayState;
// code_800F7260.c: the sound request ring's write cursor (oot_runtime_fixes_1749_test.cpp reads it the same way).
extern u8 sSoundRequestWriteIndex;
u8 Return_Item(u8 itemID, ModIndex modId, ItemID returnItem);
// z_room.c: the room a scene loads first.
s32 OoT_Room_GetFrontRoom(PlayState* play);
}

namespace {

#define NF1917_ASSERT(cond, msg)                                                                   \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            printf("[TEST] FAIL (oot-netplay-fixes-1917): %s (%s:%d)\n", msg, __FILE__, __LINE__); \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

const char* const kCrowdControlKey = CVAR_REMOTE_CROWD_CONTROL("Enabled");

// Zero-initialized scratch structs (static to avoid large stack frames).
PlayState sPlayState;
Player sPlayer;
Player sNf1917Dummy;
uint16_t sReceivedGetItemId = 0;

bool Nf1917MatchesSite(const ShipInitEntry& entry, const char* filename) {
    const std::string file = entry.registeredAt.file_name();
    const std::string want = filename;
    return file.size() >= want.size() && file.compare(file.size() - want.size(), want.size(), want) == 0;
}

int Nf1917CountRegistrars(const char* key, const char* filename) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (Nf1917MatchesSite(entry, filename)) {
            found++;
        }
    }
    return found;
}

void Nf1917RunRegistrars(const char* key, const char* filename) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (Nf1917MatchesSite(entry, filename)) {
            entry.initFunc();
        }
    }
}

// Sets aside every registry and pending-unregister list of hook type H, so test registrations, deferred
// unregistrations and hook-debugger entries never reach the process's real hooks.
template <typename H> struct Nf1917HooksAside {
    using Reg = GameInteractor::RegisteredGameHooks<H>;
    using Pending = GameInteractor::HooksToUnregister<H>;
    decltype(Reg::functions) functions;
    decltype(Reg::functionsForID) forId;
    decltype(Reg::functionsForPtr) forPtr;
    decltype(Reg::functionsForFilter) filters;
    decltype(Reg::hookData) hookData;
    decltype(Pending::hooks) pendingHooks;
    decltype(Pending::hooksForID) pendingForId;
    decltype(Pending::hooksForPtr) pendingForPtr;
    decltype(Pending::hooksForFilter) pendingForFilter;

    void Swap() {
        functions.swap(Reg::functions);
        forId.swap(Reg::functionsForID);
        forPtr.swap(Reg::functionsForPtr);
        filters.swap(Reg::functionsForFilter);
        hookData.swap(Reg::hookData);
        pendingHooks.swap(Pending::hooks);
        pendingForId.swap(Pending::hooksForID);
        pendingForPtr.swap(Pending::hooksForPtr);
        pendingForFilter.swap(Pending::hooksForFilter);
    }

    Nf1917HooksAside() {
        Swap();
    }

    ~Nf1917HooksAside() {
        Swap();
    }
};

struct Nf1917RuntimeStateGuard {
    GameId prevGame;
    std::unique_ptr<SaveContext> savedSave;
    PlayState* prevPlayState;
    CrowdControl* prevCrowdControl;
    ItemTableManager* prevItemTables;
    bool prevOneHitKO;

    Nf1917RuntimeStateGuard()
        : prevGame(Context_GetCurrentGame()), savedSave(new SaveContext), prevPlayState(OoT_gPlayState),
          prevCrowdControl(CrowdControl::Instance), prevItemTables(ItemTableManager::Instance),
          prevOneHitKO(GameInteractor::State::OneHitKOActive) {
        *savedSave = gSaveContext;
    }

    ~Nf1917RuntimeStateGuard() {
        GameInteractor::State::OneHitKOActive = prevOneHitKO;
        ItemTableManager::Instance = prevItemTables;
        CrowdControl::Instance = prevCrowdControl;
        Nf1917RunRegistrars("*", "CrowdControl.cpp");
        gSaveContext = *savedSave;
        OoT_gPlayState = prevPlayState;
        Context_SetCurrentGame(prevGame);
    }
};

void Nf1917SetupFakeSaveLoaded() {
    std::memset(&gSaveContext, 0, sizeof(gSaveContext));
    std::memset(&sPlayState, 0, sizeof(sPlayState));
    std::memset(&sPlayer, 0, sizeof(sPlayer));
    sPlayState.actorCtx.actorLists[ACTORCAT_PLAYER].head = &sPlayer.actor;
    OoT_gPlayState = &sPlayState;
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.fileNum = 0;
    for (u8& slotItem : gSaveContext.inventory.items) {
        slotItem = static_cast<u8>(ITEM_NONE);
    }
    INV_CONTENT(ITEM_BOMBCHU) = static_cast<u8>(ITEM_BOMBCHU);
    INV_CONTENT(ITEM_BEAN) = static_cast<u8>(ITEM_BEAN);
}

class Nf1917Capture : public CrowdControl {
  public:
    std::vector<nlohmann::json> sent;
    void SendJsonToRemote(nlohmann::json packet) override {
        sent.push_back(packet);
    }
};

// ---- Anchor packets from another player's game (b61db7702 remainder and #1917's own sweep) ----

// The whole save as bytes, padding included, so a stray write anywhere in it shows.
std::vector<unsigned char> sNf1917SaveBytes;
int sNf1917CheckStatusCalls = 0;

void Nf1917SnapshotSave() {
    sNf1917SaveBytes.resize(sizeof(SaveContext));
    std::memcpy(sNf1917SaveBytes.data(), &gSaveContext, sizeof(SaveContext));
}

bool Nf1917SaveUnchanged() {
    return std::memcmp(sNf1917SaveBytes.data(), &gSaveContext, sizeof(SaveContext)) == 0;
}

// Every save byte set, so a stray clear shows as well as a stray set.
void Nf1917SetupFakeSaveAllOnes() {
    Nf1917SetupFakeSaveLoaded();
    std::memset(&gSaveContext, 0xFF, sizeof(gSaveContext));
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.fileNum = 0;
}

// The way a packet arrives: the network thread queues it, the game thread handles it.
void Nf1917Deliver(Anchor& anchor, nlohmann::json payload) {
    anchor.OnIncomingJson(std::move(payload));
    anchor.ProcessIncomingPacketQueue();
}

nlohmann::json Nf1917FlagPacket(const std::string& type, int sceneNum, int flagType, int flag) {
    return nlohmann::json{ { "type", type }, { "sceneNum", sceneNum }, { "flagType", flagType }, { "flag", flag } };
}

nlohmann::json Nf1917DungeonItemsPacket(int mapIndex) {
    return nlohmann::json{
        { "type", Anchor::UPDATE_DUNGEON_ITEMS }, { "mapIndex", mapIndex }, { "dungeonItems", 7 }, { "dungeonKeys", 3 }
    };
}

nlohmann::json Nf1917TeleportPacket(int entranceIndex, int roomIndex) {
    return nlohmann::json{ { "type", Anchor::TELEPORT_TO },
                           { "entranceIndex", entranceIndex },
                           { "roomIndex", roomIndex },
                           { "posRot",
                             { { "pos", { { "x", 1.0f }, { "y", 2.0f }, { "z", 3.0f } } },
                               { "rot", { { "x", 0 }, { "y", 0x4000 }, { "z", 0 } } } } } };
}

nlohmann::json Nf1917CheckStatusPacket(int rc) {
    return nlohmann::json{
        { "type", Anchor::SET_CHECK_STATUS }, { "rc", rc }, { "status", RCSHOW_SAVED }, { "skipped", true }
    };
}

int RunAnchorGlobalFlagLegs(Anchor& anchor);

int RunAnchorUpstreamBoundsLegs() {
    auto anchor = std::make_unique<Anchor>();
    anchor->roomState.syncItemsAndFlags = 1;

    // NF8(a): UPDATE_DUNGEON_ITEMS refuses a mapIndex past dungeonKeys (19 rows, one fewer than dungeonItems).
    Nf1917SetupFakeSaveLoaded();
    const int keyRows = ARRAY_COUNT(gSaveContext.inventory.dungeonKeys);
    Nf1917SnapshotSave();
    Nf1917Deliver(*anchor, Nf1917DungeonItemsPacket(keyRows));
    NF1917_ASSERT(Nf1917SaveUnchanged(),
                  "NF8(a): UPDATE_DUNGEON_ITEMS with mapIndex one past dungeonKeys changed the save");
    Nf1917Deliver(*anchor, Nf1917DungeonItemsPacket(-1));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF8(a): UPDATE_DUNGEON_ITEMS with mapIndex -1 changed the save");
    Nf1917Deliver(*anchor, Nf1917DungeonItemsPacket(keyRows - 1));
    NF1917_ASSERT(gSaveContext.inventory.dungeonItems[keyRows - 1] == 7 &&
                      gSaveContext.inventory.dungeonKeys[keyRows - 1] == 3,
                  "NF8(a): UPDATE_DUNGEON_ITEMS with the last valid mapIndex was not applied");

    // NF8(b): SET_FLAG refuses a sceneNum past SCENE_ID_MAX or below 0, and keeps the SCENE_ID_MAX sentinel.
    Nf1917SetupFakeSaveLoaded();
    Nf1917SnapshotSave();
    Nf1917Deliver(*anchor, Nf1917FlagPacket(Anchor::SET_FLAG, SCENE_ID_MAX + 1, FLAG_SCENE_SWITCH, 1));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF8(b): SET_FLAG with sceneNum SCENE_ID_MAX + 1 changed the save");
    Nf1917Deliver(*anchor, Nf1917FlagPacket(Anchor::SET_FLAG, -1, FLAG_SCENE_SWITCH, 1));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF8(b): SET_FLAG with sceneNum -1 changed the save");
    Nf1917Deliver(*anchor, Nf1917FlagPacket(Anchor::SET_FLAG, SCENE_ID_MAX - 1, FLAG_SCENE_SWITCH, 1));
    NF1917_ASSERT(gSaveContext.sceneFlags[SCENE_ID_MAX - 1].swch == 2u,
                  "NF8(b): SET_FLAG with the last real scene was not applied");
    Nf1917Deliver(*anchor, Nf1917FlagPacket(Anchor::SET_FLAG, SCENE_ID_MAX, FLAG_EVENT_CHECK_INF, 0));
    NF1917_ASSERT((gSaveContext.eventChkInf[0] & 1) != 0,
                  "NF8(b): SET_FLAG with the SCENE_ID_MAX global-flag sentinel was not applied");

    // NF8(c): UNSET_FLAG, the same bounds, on a save with every bit set.
    Nf1917SetupFakeSaveAllOnes();
    Nf1917SnapshotSave();
    Nf1917Deliver(*anchor, Nf1917FlagPacket(Anchor::UNSET_FLAG, SCENE_ID_MAX + 1, FLAG_SCENE_SWITCH, 1));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF8(c): UNSET_FLAG with sceneNum SCENE_ID_MAX + 1 changed the save");
    Nf1917Deliver(*anchor, Nf1917FlagPacket(Anchor::UNSET_FLAG, -1, FLAG_SCENE_SWITCH, 1));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF8(c): UNSET_FLAG with sceneNum -1 changed the save");
    Nf1917Deliver(*anchor, Nf1917FlagPacket(Anchor::UNSET_FLAG, SCENE_ID_MAX - 1, FLAG_SCENE_SWITCH, 1));
    NF1917_ASSERT((gSaveContext.sceneFlags[SCENE_ID_MAX - 1].swch & 2u) == 0,
                  "NF8(c): UNSET_FLAG with the last real scene was not applied");
    Nf1917Deliver(*anchor, Nf1917FlagPacket(Anchor::UNSET_FLAG, SCENE_ID_MAX, FLAG_EVENT_CHECK_INF, 0));
    NF1917_ASSERT((gSaveContext.eventChkInf[0] & 1) == 0,
                  "NF8(c): UNSET_FLAG with the SCENE_ID_MAX global-flag sentinel was not applied");

    // NF8(d): TELEPORT_TO refuses a negative entrance or room and changes nothing.
    Nf1917SetupFakeSaveLoaded();
    sPlayState.nextEntranceIndex = 0x0123;
    Nf1917SnapshotSave();
    Nf1917Deliver(*anchor, Nf1917TeleportPacket(-1, 0));
    NF1917_ASSERT(Nf1917SaveUnchanged() && sPlayState.nextEntranceIndex == 0x0123 &&
                      sPlayState.transitionTrigger == TRANS_TRIGGER_OFF,
                  "NF8(d): TELEPORT_TO with entranceIndex -1 changed the save or started a transition");
    Nf1917Deliver(*anchor, Nf1917TeleportPacket(0, -1));
    NF1917_ASSERT(Nf1917SaveUnchanged() && sPlayState.nextEntranceIndex == 0x0123 &&
                      sPlayState.transitionTrigger == TRANS_TRIGGER_OFF,
                  "NF8(d): TELEPORT_TO with roomIndex -1 changed the save or started a transition");
    // NF10: TELEPORT_TO refuses an entrance whose scene-layer rows run past gEntranceTable (each entrance has
    // four, one per layer, so the last one a peer can name is ENTR_MAX - 4).
    Nf1917Deliver(*anchor, Nf1917TeleportPacket(ENTR_MAX - 3, 0));
    NF1917_ASSERT(Nf1917SaveUnchanged() && sPlayState.nextEntranceIndex == 0x0123 &&
                      sPlayState.transitionTrigger == TRANS_TRIGGER_OFF,
                  "NF10: TELEPORT_TO with entranceIndex ENTR_MAX - 3 changed the save or started a transition");
    Nf1917Deliver(*anchor, Nf1917TeleportPacket(ENTR_MAX, 0));
    NF1917_ASSERT(Nf1917SaveUnchanged() && sPlayState.nextEntranceIndex == 0x0123 &&
                      sPlayState.transitionTrigger == TRANS_TRIGGER_OFF,
                  "NF10: TELEPORT_TO with entranceIndex ENTR_MAX changed the save or started a transition");
    Nf1917Deliver(*anchor, Nf1917TeleportPacket(ENTR_MAX - 4, 0));
    NF1917_ASSERT(gSaveContext.respawn[RESPAWN_MODE_DOWN].entranceIndex == ENTR_MAX - 4 &&
                      sPlayState.nextEntranceIndex == ENTR_MAX - 4,
                  "NF8(d)/NF10: TELEPORT_TO with the last entrance in the table was not applied");

    // NF8(e): SET_CHECK_STATUS refuses an rc at or past RC_MAX, or below 0, before touching the location table.
    {
        std::shared_ptr<Rando::Context> ctx = Rando::Context::GetInstance();
        std::shared_ptr<Rando::Context> created;
        if (ctx == nullptr) {
            created = Rando::Context::CreateInstance();
            ctx = created;
        }
        NF1917_ASSERT(ctx != nullptr, "NF8(e): could not get a Rando::Context");
        Rando::ItemLocation* lastLoc = ctx->GetItemLocation(static_cast<RandomizerCheck>(RC_MAX - 1));
        const RandomizerCheckStatus prevStatus = lastLoc->GetCheckStatus();
        const bool prevSkipped = lastLoc->GetIsSkipped();
        lastLoc->SetCheckStatus(RCSHOW_UNCHECKED);
        lastLoc->SetIsSkipped(false);

        Nf1917SetupFakeSaveLoaded();
        sNf1917CheckStatusCalls = 0;
        const HOOK_ID probeHookId = GameInteractor::Instance->RegisterGameHook<GameInteractor::OnRandoSetCheckStatus>(
            [](RandomizerCheck, RandomizerCheckStatus) { sNf1917CheckStatusCalls++; });
        Nf1917Deliver(*anchor, Nf1917CheckStatusPacket(RC_MAX));
        const int callsPastEnd = sNf1917CheckStatusCalls;
        Nf1917Deliver(*anchor, Nf1917CheckStatusPacket(-1));
        const int callsNegative = sNf1917CheckStatusCalls - callsPastEnd;
        Nf1917Deliver(*anchor, Nf1917CheckStatusPacket(RC_MAX - 1));
        const bool lastApplied = lastLoc->GetCheckStatus() == RCSHOW_SAVED && lastLoc->GetIsSkipped();
        GameInteractor::Instance->UnregisterGameHook<GameInteractor::OnRandoSetCheckStatus>(probeHookId);

        lastLoc->SetCheckStatus(prevStatus);
        lastLoc->SetIsSkipped(prevSkipped);
        if (created != nullptr) {
            created->GetLogic()->SetContext(nullptr);
        }

        NF1917_ASSERT(callsPastEnd == 0, "NF8(e): SET_CHECK_STATUS with rc RC_MAX set a check status");
        NF1917_ASSERT(callsNegative == 0, "NF8(e): SET_CHECK_STATUS with rc -1 set a check status");
        NF1917_ASSERT(lastApplied, "NF8(e): SET_CHECK_STATUS with rc RC_MAX - 1 was not applied");
    }

    // NF8(f): UPDATE_TEAM_STATE pads a short sceneFlags list with zeros instead of reading past it (the old code
    // indexed an empty vector here).
    Nf1917SetupFakeSaveLoaded();
    gSaveContext.sceneFlags[5].chest = 0x1234;
    {
        nlohmann::json state = gSaveContext;
        state["sceneFlags"] = nlohmann::json::array();
        Nf1917Deliver(*anchor, nlohmann::json{ { "type", Anchor::UPDATE_TEAM_STATE }, { "state", state } });
    }
    NF1917_ASSERT(gSaveContext.sceneFlags[5].chest == 0,
                  "NF8(f): UPDATE_TEAM_STATE with an empty sceneFlags list did not apply zero-padded scene flags");

    if (RunAnchorGlobalFlagLegs(*anchor) != 0) {
        return 1;
    }

    // NF11: GIVE_ITEM with a randomizer item id past Rando::StaticData's item table is dropped before anything is
    // written, and before clients[clientId] adds an entry for its sender. (The last valid id, RG_MAX - 1, is a
    // silver rupee, whose grant needs a generated seed, so that side is not driven here.)
    {
        constexpr uint32_t kGiverId = 0x4E31;
        for (int getItemId : { static_cast<int>(RG_MAX), -1 }) {
            Nf1917SetupFakeSaveLoaded();
            Nf1917SnapshotSave();
            Nf1917Deliver(*anchor, nlohmann::json{ { "type", Anchor::GIVE_ITEM },
                                                   { "clientId", kGiverId },
                                                   { "modId", MOD_RANDOMIZER },
                                                   { "getItemId", getItemId } });
            NF1917_ASSERT(Nf1917SaveUnchanged() && !anchor->clients.contains(kGiverId),
                          "NF11: GIVE_ITEM with a randomizer getItemId past RG_MAX changed the save or added a client");
        }
    }

    // NF12: PLAYER_SFX with an id outside the seven sound banks queues no sound request; the last bank's does.
    {
        constexpr uint32_t kSfxClientId = 0x4E32;
        Nf1917SetupFakeSaveLoaded();
        std::memset(&sNf1917Dummy, 0, sizeof(sNf1917Dummy));
        sNf1917Dummy.actor.id = ACTOR_EN_OE2;
        AnchorClient& sfxClient = anchor->clients[kSfxClientId];
        sfxClient.clientId = kSfxClientId;
        sfxClient.clientVersion = Anchor::clientVersion;
        sfxClient.player = &sNf1917Dummy;
        const int banks = ARRAY_COUNT(gSoundBanks);
        const u8 prevMuted = gSoundBankMuted[banks - 1];
        gSoundBankMuted[banks - 1] = 0;
        int queued[3] = {};
        const int sfxIds[3] = { banks << 12, -1, ((banks - 1) << 12) | 0x0800 };
        for (int i = 0; i < 3; i++) {
            const u8 before = sSoundRequestWriteIndex;
            Nf1917Deliver(
                *anchor,
                nlohmann::json{ { "type", Anchor::PLAYER_SFX }, { "clientId", kSfxClientId }, { "sfxId", sfxIds[i] } });
            queued[i] = (u8)(sSoundRequestWriteIndex - before);
        }
        gSoundBankMuted[banks - 1] = prevMuted;
        anchor->clients.erase(kSfxClientId);
        NF1917_ASSERT(queued[0] == 0, "NF12: PLAYER_SFX with an id in bank 7 (one past the banks) queued a sound");
        NF1917_ASSERT(queued[1] == 0, "NF12: PLAYER_SFX with id 0xFFFF queued a sound");
        NF1917_ASSERT(queued[2] == 1, "NF12: PLAYER_SFX with an id in the last sound bank queued no sound");
        // The two legs above pass on unfixed code when the byte after gSoundBankMuted happens to be non-zero, so the
        // bound the handler applies is also checked on its own.
        NF1917_ASSERT(!Anchor::IsSfxInSoundBanks(static_cast<u16>(banks << 12)),
                      "NF12: a sound id in bank 7 (one past the banks) counts as in a sound bank");
        NF1917_ASSERT(!Anchor::IsSfxInSoundBanks(0xFFFF), "NF12: sound id 0xFFFF counts as in a sound bank");
        NF1917_ASSERT(Anchor::IsSfxInSoundBanks(static_cast<u16>(((banks - 1) << 12) | 0x0FFF)),
                      "NF12: a sound id in the last sound bank does not count as in a sound bank");
    }

    // NF13: a team queue's packets without a string "type" are dropped where they are queued, so the next
    // ProcessIncomingPacketQueue does not throw out of the game-frame hook; a valid one after them still applies.
    {
        Nf1917SetupFakeSaveLoaded();
        Nf1917Deliver(
            *anchor,
            nlohmann::json{ { "type", Anchor::UPDATE_TEAM_STATE },
                            { "queue", nlohmann::json::array({ "{\"noType\":1}", "5", "{\"type\":7}",
                                                               "{\"type\":\"UPDATE_DUNGEON_ITEMS\",\"mapIndex\":0,"
                                                               "\"dungeonItems\":5,\"dungeonKeys\":2}" }) } });
        bool threw = false;
        try {
            anchor->ProcessIncomingPacketQueue();
        } catch (...) { threw = true; }
        NF1917_ASSERT(!threw,
                      "NF13: a queued team packet without a string type threw out of ProcessIncomingPacketQueue");
        NF1917_ASSERT(gSaveContext.inventory.dungeonItems[0] == 5 && gSaveContext.inventory.dungeonKeys[0] == 2,
                      "NF13: the valid packet after the dropped ones in a team queue was not applied");
    }

    // NF15: a sceneNum outside the scene names (0..SCENE_ID_MAX, SohUtils::GetSceneName) in a client state, as
    // UPDATE_CLIENT_STATE and ALL_CLIENT_STATE decode it, becomes SCENE_ID_MAX; SCENE_ID_MAX and the last real scene
    // are kept.
    {
        constexpr uint32_t kStateClientId = 0x4E33;
        Nf1917SetupFakeSaveLoaded();
        anchor->clients[kStateClientId].clientId = kStateClientId;
        const int sceneNums[4] = { SCENE_ID_MAX + 1, -1, SCENE_ID_MAX, SCENE_ID_MAX - 1 };
        const int wantScenes[4] = { SCENE_ID_MAX, SCENE_ID_MAX, SCENE_ID_MAX, SCENE_ID_MAX - 1 };
        int gotScenes[4] = {};
        int decodedScenes[4] = {};
        for (int i = 0; i < 4; i++) {
            const nlohmann::json state = { { "isSaveLoaded", true }, { "sceneNum", sceneNums[i] } };
            anchor->clients[kStateClientId].sceneNum = 0x12;
            Nf1917Deliver(*anchor, nlohmann::json{ { "type", Anchor::UPDATE_CLIENT_STATE },
                                                   { "clientId", kStateClientId },
                                                   { "state", state } });
            gotScenes[i] = anchor->clients[kStateClientId].sceneNum;
            decodedScenes[i] = state.get<AnchorClient>().sceneNum;
        }
        anchor->clients.erase(kStateClientId);
        for (int i = 0; i < 4; i++) {
            char msg[160];
            snprintf(msg, sizeof(msg), "NF15: UPDATE_CLIENT_STATE with sceneNum %d stored %d (want %d)", sceneNums[i],
                     gotScenes[i], wantScenes[i]);
            NF1917_ASSERT(gotScenes[i] == wantScenes[i], msg);
            snprintf(msg, sizeof(msg), "NF15: a client state with sceneNum %d decoded as %d (want %d)", sceneNums[i],
                     decodedScenes[i], wantScenes[i]);
            NF1917_ASSERT(decodedScenes[i] == wantScenes[i], msg);
        }
    }

    // NF16: TELEPORT_TO's room number past the destination's rooms falls back to the entrance's room where the
    // scene picks its first room (OoT_Room_GetFrontRoom), instead of reaching func_8009728C, which loads nothing.
    {
        Nf1917SetupFakeSaveLoaded();
        EntranceEntry entrances[1] = { { 0, 2 } };
        sPlayState.setupEntranceList = entrances;
        sPlayState.curSpawn = 0;
        sPlayState.numRooms = 5;
        Nf1917Deliver(*anchor, Nf1917TeleportPacket(0, 5));
        const s32 pastEndRoom = OoT_Room_GetFrontRoom(&sPlayState);
        Nf1917Deliver(*anchor, Nf1917TeleportPacket(0, 4));
        const s32 lastRoom = OoT_Room_GetFrontRoom(&sPlayState);
        gSaveContext.respawnFlag = 0;
        const s32 noRespawnRoom = OoT_Room_GetFrontRoom(&sPlayState);
        sPlayState.setupEntranceList = nullptr;
        NF1917_ASSERT(pastEndRoom == 2, "NF16: TELEPORT_TO with a room one past the scene's rooms loads that room");
        NF1917_ASSERT(lastRoom == 4, "NF16: TELEPORT_TO with the scene's last room does not load it");
        NF1917_ASSERT(noRespawnRoom == 2, "NF16: with no respawn the scene does not load the entrance's room");
    }

    return 0;
}

struct Nf1917GlobalFlagRow {
    int flagType;
    u16* words;
    int flags; // how many flag numbers a peer may name
    const char* name;
};

int RunAnchorGlobalFlagLegs(Anchor& anchor) {
    // NF9(a): SET_FLAG with the SCENE_ID_MAX sentinel refuses a flag number past its save array, or below 0.
    // randomizerInf's array holds RSBS_OOT_RAND_INF_CAP flags, but only those below RAND_INF_MAX are read.
    const Nf1917GlobalFlagRow globalRows[] = {
        { FLAG_EVENT_CHECK_INF, gSaveContext.eventChkInf, ARRAY_COUNT(gSaveContext.eventChkInf) * 16, "eventChkInf" },
        { FLAG_ITEM_GET_INF, gSaveContext.itemGetInf, ARRAY_COUNT(gSaveContext.itemGetInf) * 16, "itemGetInf" },
        { FLAG_INF_TABLE, gSaveContext.infTable, ARRAY_COUNT(gSaveContext.infTable) * 16, "infTable" },
        { FLAG_EVENT_INF, gSaveContext.eventInf, ARRAY_COUNT(gSaveContext.eventInf) * 16, "eventInf" },
        { FLAG_RANDOMIZER_INF, gSaveContext.ship.randomizerInf, RAND_INF_MAX, "randomizerInf" },
    };
    for (const Nf1917GlobalFlagRow& row : globalRows) {
        char msg[160];
        Nf1917SetupFakeSaveLoaded();
        Nf1917SnapshotSave();
        Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::SET_FLAG, SCENE_ID_MAX, row.flagType, row.flags));
        snprintf(msg, sizeof(msg), "NF9(a): SET_FLAG %s flag one past the last changed the save", row.name);
        NF1917_ASSERT(Nf1917SaveUnchanged(), msg);
        Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::SET_FLAG, SCENE_ID_MAX, row.flagType, -1));
        snprintf(msg, sizeof(msg), "NF9(a): SET_FLAG %s flag -1 changed the save", row.name);
        NF1917_ASSERT(Nf1917SaveUnchanged(), msg);
        const int last = row.flags - 1;
        Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::SET_FLAG, SCENE_ID_MAX, row.flagType, last));
        snprintf(msg, sizeof(msg), "NF9(a): SET_FLAG %s last flag was not applied", row.name);
        NF1917_ASSERT((row.words[last >> 4] & (1 << (last & 0xF))) != 0, msg);
    }

    // NF9(b): a Gold Skulltula flag's index (bits 8-12) selects gsFlags[index >> 2].
    Nf1917SetupFakeSaveLoaded();
    const int gsWords = ARRAY_COUNT(gSaveContext.gsFlags);
    Nf1917SnapshotSave();
    Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::SET_FLAG, SCENE_ID_MAX, FLAG_GS_TOKEN, ((gsWords * 4) << 8) | 1));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF9(b): SET_FLAG Gold Skulltula index one past gsFlags changed the save");
    Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::SET_FLAG, SCENE_ID_MAX, FLAG_GS_TOKEN, -1));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF9(b): SET_FLAG Gold Skulltula flag -1 changed the save");
    Nf1917Deliver(anchor,
                  Nf1917FlagPacket(Anchor::SET_FLAG, SCENE_ID_MAX, FLAG_GS_TOKEN, ((gsWords * 4 - 1) << 8) | 1));
    NF1917_ASSERT(gSaveContext.gsFlags[gsWords - 1] != 0, "NF9(b): SET_FLAG last Gold Skulltula index was not applied");

    // NF9(c): UNSET_FLAG with the sentinel, the same bound, on a save with every bit set.
    const int eventRows = ARRAY_COUNT(gSaveContext.eventChkInf);
    Nf1917SetupFakeSaveAllOnes();
    Nf1917SnapshotSave();
    Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::UNSET_FLAG, SCENE_ID_MAX, FLAG_EVENT_CHECK_INF, eventRows * 16));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF9(c): UNSET_FLAG eventChkInf flag one past the array changed the save");
    Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::UNSET_FLAG, SCENE_ID_MAX, FLAG_EVENT_CHECK_INF, -1));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF9(c): UNSET_FLAG eventChkInf flag -1 changed the save");
    Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::UNSET_FLAG, SCENE_ID_MAX, FLAG_EVENT_CHECK_INF, eventRows * 16 - 1));
    NF1917_ASSERT((gSaveContext.eventChkInf[eventRows - 1] & 0x8000) == 0,
                  "NF9(c): UNSET_FLAG eventChkInf last flag was not applied");

    // NF14: UNSET_FLAG of a randomizer flag on a save that is not a randomizer save is refused before
    // GameInteractor::RawAction::UnsetFlag, which asserts there, and before the adult trade item swap after it.
    Nf1917SetupFakeSaveLoaded();
    INV_CONTENT(ITEM_TRADE_ADULT) = static_cast<u8>(ITEM_POCKET_EGG);
    Nf1917SnapshotSave();
    Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::UNSET_FLAG, SCENE_ID_MAX, FLAG_RANDOMIZER_INF,
                                           RAND_INF_ADULT_TRADES_HAS_POCKET_EGG));
    NF1917_ASSERT(Nf1917SaveUnchanged(), "NF14: UNSET_FLAG of a randomizer flag on a vanilla save changed the save");
    const int eggFlag = RAND_INF_ADULT_TRADES_HAS_POCKET_EGG;
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    gSaveContext.ship.randomizerInf[eggFlag >> 4] |= static_cast<u16>(1 << (eggFlag & 0xF));
    Nf1917Deliver(anchor, Nf1917FlagPacket(Anchor::UNSET_FLAG, SCENE_ID_MAX, FLAG_RANDOMIZER_INF,
                                           RAND_INF_ADULT_TRADES_HAS_POCKET_EGG));
    NF1917_ASSERT((gSaveContext.ship.randomizerInf[eggFlag >> 4] & (1 << (eggFlag & 0xF))) == 0,
                  "NF14: UNSET_FLAG of a randomizer flag on a randomizer save was not applied");
    return 0;
}

int RunLegs() {
    // NF0: CrowdControl.cpp boot ("*") and key registrars are each linked once.
    NF1917_ASSERT(Nf1917CountRegistrars("*", "CrowdControl.cpp") == 1,
                  "NF0: CrowdControl.cpp boot registrar is not in ShipInit's '*' map once");
    NF1917_ASSERT(Nf1917CountRegistrars(kCrowdControlKey, "CrowdControl.cpp") == 1,
                  "NF0: CrowdControl.cpp CVar registrar is not in ShipInit's key map once");

    Nf1917SetupFakeSaveLoaded();

    // NF1: An incoming effect payload is queued, not executed, on the calling thread.
    NF1917_ASSERT(GameInteractor_Should(VB_CHECK_BOMBCHU_CAPACITY, true),
                  "NF1: VB_CHECK_BOMBCHU_CAPACITY answered false (cannot test bombchu clamp)");
    AMMO(ITEM_BOMBCHU) = 3;
    {
        auto instanceA = std::make_unique<CrowdControl>();
        instanceA->isEnabled = true;
        CrowdControl::Instance = instanceA.get();
        Nf1917RunRegistrars(kCrowdControlKey, "CrowdControl.cpp");

        nlohmann::json takeChuPayload;
        takeChuPayload["id"] = 1;
        takeChuPayload["type"] = 0;
        takeChuPayload["code"] = "take_bombchus";
        takeChuPayload["viewer"] = "rsbs";
        takeChuPayload["parameters"] = nlohmann::json::array({ 10 });
        instanceA->OnIncomingJson(takeChuPayload);
        NF1917_ASSERT(static_cast<int>(AMMO(ITEM_BOMBCHU)) == 3,
                      "NF1: OnIncomingJson ran effect on the calling thread instead of queueing");

        // NF2: Game frame update executes the queued effect, clamped at 0.
        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(static_cast<int>(AMMO(ITEM_BOMBCHU)) == 0,
                      "NF2: queued take_bombchus did not execute or was not clamped to 0");

        CrowdControl::Instance = nullptr;
        Nf1917RunRegistrars(kCrowdControlKey, "CrowdControl.cpp");
    }

    // NF3: AddOrTakeAmmo clamps negative delta at -AMMO(item) and preserves positive delta.
    AMMO(ITEM_BEAN) = 2;
    GameInteractor::RawAction::AddOrTakeAmmo(-5, ITEM_BEAN);
    NF1917_ASSERT(static_cast<int>(AMMO(ITEM_BEAN)) == 0, "NF3: AddOrTakeAmmo(-5, ITEM_BEAN) drove count negative");
    GameInteractor::RawAction::AddOrTakeAmmo(4, ITEM_BEAN);
    NF1917_ASSERT(static_cast<int>(AMMO(ITEM_BEAN)) == 4, "NF3: AddOrTakeAmmo(4, ITEM_BEAN) did not add full gain");

    // NF4: Disable moves timed effects to pending removal and retries on frame updates until removed.
    {
        auto instanceB = std::make_unique<CrowdControl>();
        instanceB->isEnabled = true;
        CrowdControl::Instance = instanceB.get();
        Nf1917RunRegistrars(kCrowdControlKey, "CrowdControl.cpp");

        nlohmann::json oneHitKoPayload;
        oneHitKoPayload["id"] = 2;
        oneHitKoPayload["type"] = 0;
        oneHitKoPayload["code"] = "one_hit_ko";
        oneHitKoPayload["viewer"] = "rsbs";
        instanceB->OnIncomingJson(oneHitKoPayload);
        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(GameInteractor::State::OneHitKOActive, "NF4: OneHitKO timed effect was not applied");

        sPlayState.pauseCtx.state = 1;
        // Clear isEnabled before Disable() so Network::Disable() does not join an unstarted thread.
        instanceB->isEnabled = false;
        instanceB->Disable();
        NF1917_ASSERT(GameInteractor::State::OneHitKOActive, "NF4: OneHitKO was removed while gameplay was paused");
        NF1917_ASSERT(instanceB->NeedsFrameUpdate(), "NF4: NeedsFrameUpdate returned false while removal was pending");

        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(GameInteractor::State::OneHitKOActive, "NF4: OneHitKO did not stay active during paused retry");
        NF1917_ASSERT(instanceB->NeedsFrameUpdate(), "NF4: NeedsFrameUpdate returned false after a paused retry");

        sPlayState.pauseCtx.state = 0;
        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(!GameInteractor::State::OneHitKOActive,
                      "NF4: pending OneHitKO removal did not succeed once unpaused");
        NF1917_ASSERT(!instanceB->NeedsFrameUpdate(),
                      "NF4: NeedsFrameUpdate remained true after all pending removals finished");

        CrowdControl::Instance = nullptr;
        Nf1917RunRegistrars(kCrowdControlKey, "CrowdControl.cpp");
    }

    // NF5: Return_Item reports Giant's Knife as GI_SWORD_KNIFE when bgsFlag is clear.
    {
        auto tables = std::make_unique<ItemTableManager>();
        tables->AddItemTable(MOD_NONE);
        tables->AddItemEntry(MOD_NONE, GI_SWORD_KNIFE,
                             GET_ITEM(ITEM_SWORD_BGS, OBJECT_GI_LONGSWORD, GID_SWORD_BGS, 0x4B, 0x80, CHEST_ANIM_LONG,
                                      ITEM_CATEGORY_MAJOR, MOD_NONE, GI_SWORD_KNIFE));
        tables->AddItemEntry(MOD_NONE, GI_SWORD_BGS,
                             GET_ITEM(ITEM_SWORD_BGS, OBJECT_GI_LONGSWORD, GID_SWORD_BGS, 0x0C, 0x80, CHEST_ANIM_LONG,
                                      ITEM_CATEGORY_MAJOR, MOD_NONE, GI_SWORD_BGS));
        ItemTableManager::Instance = tables.get();

        sReceivedGetItemId = 0;
        const HOOK_ID probeHookId = GameInteractor::Instance->RegisterGameHook<GameInteractor::OnItemReceive>(
            [](GetItemEntry itemEntry) { sReceivedGetItemId = static_cast<uint16_t>(itemEntry.getItemId); });

        gSaveContext.bgsFlag = 0;
        Return_Item(ITEM_SWORD_BGS, MOD_NONE, ITEM_NONE);
        NF1917_ASSERT(sReceivedGetItemId == static_cast<uint16_t>(GI_SWORD_KNIFE),
                      "NF5: ITEM_SWORD_BGS with bgsFlag==0 did not report GI_SWORD_KNIFE");

        sReceivedGetItemId = 0;
        gSaveContext.bgsFlag = 1;
        Return_Item(ITEM_SWORD_BGS, MOD_NONE, ITEM_NONE);
        NF1917_ASSERT(sReceivedGetItemId == static_cast<uint16_t>(GI_SWORD_BGS),
                      "NF5: ITEM_SWORD_BGS with bgsFlag==1 did not report GI_SWORD_BGS");

        GameInteractor::Instance->UnregisterGameHook<GameInteractor::OnItemReceive>(probeHookId);
        ItemTableManager::Instance = nullptr;
    }

    // NF6: Version requests and OnConnected enqueue a ResponseType::Version packet immediately.
    {
        auto cap = std::make_unique<Nf1917Capture>();
        nlohmann::json versionReq;
        versionReq["id"] = 7;
        versionReq["type"] = 252;
        cap->OnIncomingJson(versionReq);
        cap->ProcessOutgoingPackets();
        NF1917_ASSERT(cap->sent.size() == 1, "NF6(i): Version request did not enqueue one outgoing packet");
        NF1917_ASSERT(cap->sent[0].at("id").get<int>() == 7, "NF6(i): Version response id mismatch");
        NF1917_ASSERT(cap->sent[0].at("type").get<int>() == 252, "NF6(i): Version response type mismatch");
        std::string expectedVersion = std::to_string(OoT_gBuildVersionMajor);
        expectedVersion += "." + std::to_string(OoT_gBuildVersionMinor);
        expectedVersion += "." + std::to_string(OoT_gBuildVersionPatch);
        const std::string expectedTeam(reinterpret_cast<const char*>(OoT_gBuildTeam));
        NF1917_ASSERT(cap->sent[0].at("version").get<std::string>() == expectedVersion,
                      "NF6(i): Version string mismatch");
        NF1917_ASSERT(cap->sent[0].at("team").get<std::string>() == expectedTeam, "NF6(i): Team string mismatch");
        NF1917_ASSERT(cap->sent[0].at("commit").get<std::string>() == std::string(OoT_gGitCommitHash),
                      "NF6(i): Commit string mismatch");

        cap->sent.clear();
        cap->OnConnected();
        cap->ProcessOutgoingPackets();
        NF1917_ASSERT(cap->sent.size() == 1, "NF6(ii): OnConnected did not enqueue one outgoing packet");
        NF1917_ASSERT(cap->sent[0].at("id").get<int>() == 0, "NF6(ii): OnConnected version id is not 0");
        NF1917_ASSERT(cap->sent[0].at("type").get<int>() == 252, "NF6(ii): OnConnected version type is not 252");
    }

    // NF7: while Majora's Mask is the active game a queued payload waits and runs after the return, and Disable()
    // with no OoT play state (as after OoT_Graph_ResetRunFrameContext on suspend) keeps the removal pending.
    {
        auto instanceC = std::make_unique<CrowdControl>();
        instanceC->isEnabled = true;
        CrowdControl::Instance = instanceC.get();
        Nf1917RunRegistrars(kCrowdControlKey, "CrowdControl.cpp");

        AMMO(ITEM_BOMBCHU) = 3;
        Context_SetCurrentGame(GAME_MM);
        nlohmann::json takeChuPayload;
        takeChuPayload["id"] = 3;
        takeChuPayload["type"] = 0;
        takeChuPayload["code"] = "take_bombchus";
        takeChuPayload["viewer"] = "rsbs";
        takeChuPayload["parameters"] = nlohmann::json::array({ 2 });
        instanceC->OnIncomingJson(takeChuPayload);
        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(static_cast<int>(AMMO(ITEM_BOMBCHU)) == 3,
                      "NF7(a): queued take_bombchus ran while Majora's Mask was the active game");
        Context_SetCurrentGame(GAME_OOT);
        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(static_cast<int>(AMMO(ITEM_BOMBCHU)) == 1,
                      "NF7(a): queued take_bombchus did not run on the first OoT frame after the return");

        CrowdControl::Instance = nullptr;
        Nf1917RunRegistrars(kCrowdControlKey, "CrowdControl.cpp");
    }
    {
        // A fresh instance: timed effects tick at most once a second, and NF7(a)'s last frame was instanceC's tick.
        auto instanceD = std::make_unique<CrowdControl>();
        instanceD->isEnabled = true;
        CrowdControl::Instance = instanceD.get();
        Nf1917RunRegistrars(kCrowdControlKey, "CrowdControl.cpp");

        nlohmann::json oneHitKoPayload;
        oneHitKoPayload["id"] = 4;
        oneHitKoPayload["type"] = 0;
        oneHitKoPayload["code"] = "one_hit_ko";
        oneHitKoPayload["viewer"] = "rsbs";
        instanceD->OnIncomingJson(oneHitKoPayload);
        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(GameInteractor::State::OneHitKOActive, "NF7(b): OneHitKO timed effect was not applied");

        OoT_gPlayState = nullptr;
        Context_SetCurrentGame(GAME_MM);
        instanceD->isEnabled = false;
        instanceD->Disable();
        NF1917_ASSERT(GameInteractor::State::OneHitKOActive, "NF7(b): OneHitKO was removed with no OoT play state");
        NF1917_ASSERT(instanceD->NeedsFrameUpdate(), "NF7(b): NeedsFrameUpdate returned false with removal pending");
        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(GameInteractor::State::OneHitKOActive, "NF7(b): OneHitKO was removed while MM was active");
        NF1917_ASSERT(instanceD->NeedsFrameUpdate(), "NF7(b): pending removal was dropped while MM was active");

        Context_SetCurrentGame(GAME_OOT);
        OoT_gPlayState = &sPlayState;
        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(!GameInteractor::State::OneHitKOActive,
                      "NF7(b): pending OneHitKO removal did not run on the first OoT frame after the return");
        NF1917_ASSERT(!instanceD->NeedsFrameUpdate(), "NF7(b): NeedsFrameUpdate stayed true after the removal");

        CrowdControl::Instance = nullptr;
        Nf1917RunRegistrars(kCrowdControlKey, "CrowdControl.cpp");
    }

    return RunAnchorUpstreamBoundsLegs();
}

} // namespace

extern "C" int OoT_NetplayFixes1917_RunHeadless(void) {
    // Disable() runs every registrar under the Crowd Control key, DarkLinkFixes.cpp's too, so its other keys must be
    // off as well: a registrar re-run while the hooks are set aside would orphan a live registration.
    if (CVarGetInteger(kCrowdControlKey, 0) != 0 || CVarGetInteger(CVAR_CHEAT("InfiniteAmmo"), 0) != 0 ||
        CVarGetInteger(CVAR_ENHANCEMENT("RandomizedEnemies"), 0) != 0 ||
        CVarGetInteger(CVAR_REMOTE_SAIL("Enabled"), 0) != 0 ||
        (CrowdControl::Instance != nullptr && CrowdControl::Instance->NeedsFrameUpdate())) {
        printf("[TEST] FAIL (oot-netplay-fixes-1917): CrowdControl, InfiniteAmmo, RandomizedEnemies or Sail is set, "
               "or Crowd Control still needs frame updates, at entry\n");
        return 1;
    }

    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    // Bring the key's registrars in line with the cleared CVars in the real registry, so each static hook id
    // is 0 before the hooks are set aside; nothing the test registers can then outlive it.
    ShipInit::Init(kCrowdControlKey);
    // Declared before the guard so the guard's registrar re-run also lands in the set-aside maps.
    Nf1917HooksAside<GameInteractor::OnGameFrameUpdate> frameUpdateAside;
    Nf1917HooksAside<GameInteractor::OnItemReceive> itemReceiveAside;
    Nf1917HooksAside<GameInteractor::OnVanillaBehavior> vanillaBehaviorAside;
    Nf1917HooksAside<GameInteractor::OnRandoSetCheckStatus> checkStatusAside;
    Nf1917HooksAside<GameInteractor::OnRandoSetIsSkipped> isSkippedAside;
    Nf1917RuntimeStateGuard guard;
    Context_SetCurrentGame(GAME_OOT);

    const int rc = RunLegs();
    if (rc == 0) {
        printf("[TEST] oot-netplay-fixes-1917: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
