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
 * reporting, and Crowd Control version responses.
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

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

extern "C" {
extern PlayState* OoT_gPlayState;
u8 Return_Item(u8 itemID, ModIndex modId, ItemID returnItem);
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

template <typename H> struct Nf1917HooksAside {
    decltype(GameInteractor::RegisteredGameHooks<H>::functions) functions;
    decltype(GameInteractor::RegisteredGameHooks<H>::functionsForFilter) filters;

    Nf1917HooksAside() {
        functions.swap(GameInteractor::RegisteredGameHooks<H>::functions);
        filters.swap(GameInteractor::RegisteredGameHooks<H>::functionsForFilter);
    }

    ~Nf1917HooksAside() {
        functions.swap(GameInteractor::RegisteredGameHooks<H>::functions);
        filters.swap(GameInteractor::RegisteredGameHooks<H>::functionsForFilter);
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

int RunLegs() {
    Nf1917HooksAside<GameInteractor::OnGameFrameUpdate> frameUpdateGuard;
    Nf1917HooksAside<GameInteractor::OnItemReceive> itemReceiveGuard;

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

        const nlohmann::json takeChuPayload = { { "id", 1 },
                                                { "type", 0 },
                                                { "code", "take_bombchus" },
                                                { "viewer", "rsbs" },
                                                { "parameters", nlohmann::json::array({ 10 }) } };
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

        const nlohmann::json oneHitKoPayload = {
            { "id", 2 }, { "type", 0 }, { "code", "one_hit_ko" }, { "viewer", "rsbs" }
        };
        instanceB->OnIncomingJson(oneHitKoPayload);
        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(GameInteractor::State::OneHitKOActive, "NF4: OneHitKO timed effect was not applied");

        sPlayState.pauseCtx.state = 1;
        // Clear isEnabled before Disable() so Network::Disable() does not join an unstarted thread.
        instanceB->isEnabled = false;
        instanceB->Disable();
        NF1917_ASSERT(GameInteractor::State::OneHitKOActive,
                      "NF4: OneHitKO was removed while gameplay was paused");
        NF1917_ASSERT(instanceB->NeedsFrameUpdate(),
                      "NF4: NeedsFrameUpdate returned false while removal was pending");

        GameInteractor_ExecuteOnGameFrameUpdate();
        NF1917_ASSERT(GameInteractor::State::OneHitKOActive,
                      "NF4: OneHitKO did not stay active during paused retry");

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
        const nlohmann::json versionReq = { { "id", 7 }, { "type", 252 } };
        cap->OnIncomingJson(versionReq);
        cap->ProcessOutgoingPackets();
        NF1917_ASSERT(cap->sent.size() == 1, "NF6(i): Version request did not enqueue one outgoing packet");
        NF1917_ASSERT(cap->sent[0].at("id").get<int>() == 7, "NF6(i): Version response id mismatch");
        NF1917_ASSERT(cap->sent[0].at("type").get<int>() == 252, "NF6(i): Version response type mismatch");
        const std::string expectedVersion = std::to_string(OoT_gBuildVersionMajor) + "." +
                                            std::to_string(OoT_gBuildVersionMinor) + "." +
                                            std::to_string(OoT_gBuildVersionPatch);
        NF1917_ASSERT(cap->sent[0].at("version").get<std::string>() == expectedVersion,
                      "NF6(i): Version string mismatch");
        NF1917_ASSERT(cap->sent[0].at("team").get<std::string>() ==
                          std::string(reinterpret_cast<const char*>(OoT_gBuildTeam)),
                      "NF6(i): Team string mismatch");
        NF1917_ASSERT(cap->sent[0].at("commit").get<std::string>() == std::string(OoT_gGitCommitHash),
                      "NF6(i): Commit string mismatch");

        cap->sent.clear();
        cap->OnConnected();
        cap->ProcessOutgoingPackets();
        NF1917_ASSERT(cap->sent.size() == 1, "NF6(ii): OnConnected did not enqueue one outgoing packet");
        NF1917_ASSERT(cap->sent[0].at("id").get<int>() == 0, "NF6(ii): OnConnected version id is not 0");
        NF1917_ASSERT(cap->sent[0].at("type").get<int>() == 252, "NF6(ii): OnConnected version type is not 252");
    }

    return 0;
}

} // namespace

extern "C" int OoT_NetplayFixes1917_RunHeadless(void) {
    if (CVarGetInteger(kCrowdControlKey, 0) != 0 || CVarGetInteger(CVAR_CHEAT("InfiniteAmmo"), 0) != 0) {
        printf("[TEST] FAIL (oot-netplay-fixes-1917): CrowdControl or InfiniteAmmo is set at entry\n");
        return 1;
    }

    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    Nf1917RuntimeStateGuard guard;
    Context_SetCurrentGame(GAME_OOT);

    const int rc = RunLegs();
    if (rc == 0) {
        printf("[TEST] oot-netplay-fixes-1917: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
