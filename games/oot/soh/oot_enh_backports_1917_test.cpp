/**
 * @file oot_enh_backports_1917_test.cpp
 * ROM-free, display-free lock for backport packet #1930 (slice of #1917:
 * upstream PR 7126 / 94c4e19f5 StreamedMusic, upstream PR 7542 / 4c45cffdc
 * and upstream PR 7555 / ecf3aaf02 Disable2DBackgrounds + z_scene_otr,
 * upstream PR 7554 / 04e266b8f DisableFixedCamera, upstream PR 7528 /
 * c8b06956a OneHitGoldSkulltulas).
 * CTest label "redship", row OoTEnhBackports1917 in CMake/SingleExecutable.cmake,
 * dispatch "oot-enh-backports-1917" in src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. ShipInit registrars for OneHitGoldSkulltulas.cpp,
 * Disable2DBackgrounds.cpp, and DisableFixedCamera.cpp; StreamedMusic set/query;
 * Scene_CommandLightSettingsList numLightSettings; AfterSceneCommands and
 * OnPlayDrawBegin hooks; OnCameraState shop camera save/restore/clear, the market balcony camera (C1/C2,
 * 978a21921) and the
 * [RSBS #1930] OnSceneInit clear; and OnActorInit One-Hit Gold Skulltulas +
 * CVarClear unregistration. Every hook type a leg registers or dispatches is set
 * aside (maps, pending unregisters and hook data) and the registrars are re-run
 * with the CVars cleared before the live maps come back.
 *
 * WHAT ONLY A PERSON IN-GAME CAN CHECK. AudioLoad_Init / OoT_Audio_SplitBgmChannels
 * call sites and live streamed music across enemy crossfade; 2D scene skybox/fog/
 * weather on screen; shop cameras in game (including Happy Mask Shop crossing);
 * the One-Hit Gold Skulltulas menu row; and a Gold Skulltula dying in one hit.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under
// C++.
#include <z64.h>

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/audio/StreamedMusic.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/resource/type/scenecommand/SetLightingSettings.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

bool Scene_CommandLightSettingsList(PlayState* play, SOH::ISceneCommand* cmd);

extern "C" {
#include "macros.h"
#include "variables.h"
#include "src/overlays/actors/ovl_En_Sw/z_en_sw.h"
extern PlayState* OoT_gPlayState;
void DisableFixedCamera_CheckCameraState(PlayState* play);
}

namespace {

#define EB1917_ASSERT(cond, msg)                                                                   \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            printf("[TEST] FAIL (oot-enh-backports-1917): %s (%s:%d)\n", msg, __FILE__, __LINE__); \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

const char* const kEb1917OneHitGsKey = CVAR_ENHANCEMENT("OneHitGoldSkulltulas");
const char* const kEb1917Disable2dKey = CVAR_ENHANCEMENT("3DSceneRender");
const char* const kEb1917DisableFixedCamKey = CVAR_ENHANCEMENT("DisableFixedCamera");

// Zero-initialized scratch structs (static to avoid large stack frames).
PlayState sEb1917PlayState;
EnSw sEb1917EnSw;
GameInfo sEb1917GameInfo;

bool Eb1917MatchesSite(const ShipInitEntry& entry, const char* filename) {
    const std::string file = entry.registeredAt.file_name();
    const std::string want = filename;
    return file.size() >= want.size() && file.compare(file.size() - want.size(), want.size(), want) == 0;
}

int Eb1917CountRegistrars(const char* key, const char* filename) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (Eb1917MatchesSite(entry, filename)) {
            found++;
        }
    }
    return found;
}

void Eb1917RunRegistrars(const char* key, const char* filename) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (Eb1917MatchesSite(entry, filename)) {
            entry.initFunc();
        }
    }
}

template <typename H> struct Eb1917HooksAside {
    using Registered = GameInteractor::RegisteredGameHooks<H>;
    using Pending = GameInteractor::HooksToUnregister<H>;
    decltype(Registered::functions) functions;
    decltype(Registered::functionsForID) functionsForID;
    decltype(Registered::functionsForPtr) functionsForPtr;
    decltype(Registered::functionsForFilter) functionsForFilter;
    decltype(Registered::hookData) hookData;
    decltype(Pending::hooks) pending;
    decltype(Pending::hooksForID) pendingForID;
    decltype(Pending::hooksForPtr) pendingForPtr;
    decltype(Pending::hooksForFilter) pendingForFilter;

    void Swap() {
        functions.swap(Registered::functions);
        functionsForID.swap(Registered::functionsForID);
        functionsForPtr.swap(Registered::functionsForPtr);
        functionsForFilter.swap(Registered::functionsForFilter);
        hookData.swap(Registered::hookData);
        // A dispatch clears the general pending list, so live pending unregisters are set aside too.
        pending.swap(Pending::hooks);
        pendingForID.swap(Pending::hooksForID);
        pendingForPtr.swap(Pending::hooksForPtr);
        pendingForFilter.swap(Pending::hooksForFilter);
    }

    Eb1917HooksAside() {
        Swap();
    }

    ~Eb1917HooksAside() {
        Swap();
    }
};

void Eb1917ClearPacketCvarsAndRerun() {
    CVarClear(kEb1917OneHitGsKey);
    CVarClear(kEb1917Disable2dKey);
    CVarClear(kEb1917DisableFixedCamKey);
    Eb1917RunRegistrars("*", "OneHitGoldSkulltulas.cpp");
    Eb1917RunRegistrars("*", "Disable2DBackgrounds.cpp");
    Eb1917RunRegistrars("*", "DisableFixedCamera.cpp");
}

// Declared after the Eb1917HooksAside guards, so it runs first: the registrars unregister into the set-aside maps,
// which are then dropped, and no hook id registered by a leg reaches the live maps or their pending lists.
struct Eb1917LegHookCleanup {
    ~Eb1917LegHookCleanup() {
        Eb1917ClearPacketCvarsAndRerun();
    }
};

struct Eb1917RuntimeStateGuard {
    GameId prevGame;
    std::unique_ptr<SaveContext> savedSave;
    PlayState* prevPlayState;
    GameInfo* prevGameInfo;
    std::unique_ptr<GameInfo> savedGameInfoCopy;
    u16 prevTimeIncrement;
    u8 prevWeatherMode;
    SequencePlayer savedSubSeqPlayer;

    Eb1917RuntimeStateGuard()
        : prevGame(Context_GetCurrentGame()), savedSave(new SaveContext), prevPlayState(OoT_gPlayState),
          prevGameInfo(gGameInfo), prevTimeIncrement(gTimeIncrement), prevWeatherMode(OoT_gWeatherMode),
          savedSubSeqPlayer(gAudioContext.seqPlayers[SEQ_PLAYER_BGM_SUB]) {
        *savedSave = gSaveContext;
        if (prevGameInfo != nullptr) {
            savedGameInfoCopy.reset(new GameInfo);
            *savedGameInfoCopy = *prevGameInfo;
        }
    }

    ~Eb1917RuntimeStateGuard() {
        SOH_StreamedMusic_SetStreamed(0xFEFE, false);
        Eb1917ClearPacketCvarsAndRerun();
        DisableFixedCamera_CheckCameraState(&sEb1917PlayState);
        gSaveContext = *savedSave;
        OoT_gPlayState = prevPlayState;
        gGameInfo = prevGameInfo;
        if (prevGameInfo != nullptr && savedGameInfoCopy != nullptr) {
            *prevGameInfo = *savedGameInfoCopy;
        }
        gTimeIncrement = prevTimeIncrement;
        OoT_gWeatherMode = prevWeatherMode;
        gAudioContext.seqPlayers[SEQ_PLAYER_BGM_SUB] = savedSubSeqPlayer;
        Context_SetCurrentGame(prevGame);
    }
};

void Eb1917InitShopCamScratch(SceneID sceneNum) {
    sEb1917PlayState.sceneNum = static_cast<s16>(sceneNum);
    sEb1917PlayState.mainCamera.play = &sEb1917PlayState;
    sEb1917PlayState.mainCamera.setting = static_cast<s16>(CAM_SET_NORMAL0);
    sEb1917PlayState.mainCamera.unk_14C = 0x20;
}

int Eb1917RunLegs() {
    Eb1917HooksAside<GameInteractor::OnActorInit> actorInitGuard;
    Eb1917HooksAside<GameInteractor::AfterSceneCommands> afterSceneGuard;
    Eb1917HooksAside<GameInteractor::OnPlayDrawBegin> playDrawBeginGuard;
    Eb1917HooksAside<GameInteractor::OnPlayDrawAfterSkyboxFilters> afterSkyboxGuard;
    Eb1917HooksAside<GameInteractor::OnCameraState> cameraStateGuard;
    Eb1917HooksAside<GameInteractor::OnSceneInit> sceneInitGuard;
    Eb1917HooksAside<GameInteractor::OnVanillaBehavior> vanillaBehaviorGuard;
    Eb1917LegHookCleanup legHookCleanup;

    // (r) Registrars for OneHitGoldSkulltulas.cpp, Disable2DBackgrounds.cpp, and DisableFixedCamera.cpp.
    EB1917_ASSERT(Eb1917CountRegistrars(kEb1917OneHitGsKey, "OneHitGoldSkulltulas.cpp") == 1,
                  "(r): OneHitGoldSkulltulas.cpp CVar registrar is not in ShipInit's key map once");
    EB1917_ASSERT(Eb1917CountRegistrars(kEb1917Disable2dKey, "Disable2DBackgrounds.cpp") == 1,
                  "(r): Disable2DBackgrounds.cpp CVar registrar is not in ShipInit's key map once");
    EB1917_ASSERT(Eb1917CountRegistrars(kEb1917DisableFixedCamKey, "DisableFixedCamera.cpp") == 1,
                  "(r): DisableFixedCamera.cpp CVar registrar is not in ShipInit's key map once");

    std::memset(&gSaveContext, 0, sizeof(gSaveContext));
    std::memset(&sEb1917PlayState, 0, sizeof(sEb1917PlayState));
    std::memset(&sEb1917EnSw, 0, sizeof(sEb1917EnSw));
    std::memset(&sEb1917GameInfo, 0, sizeof(sEb1917GameInfo));
    OoT_gPlayState = &sEb1917PlayState;
    gGameInfo = &sEb1917GameInfo;

    // M: StreamedMusic.cpp
    SequencePlayer& p = gAudioContext.seqPlayers[SEQ_PLAYER_BGM_SUB];
    p.enabled = 1;
    p.seqId = 0xFEFE;
    EB1917_ASSERT(SOH_StreamedMusic_ShouldSplitChannels(static_cast<uint8_t>(SEQ_PLAYER_BGM_SUB)),
                  "M1: unmarked enabled seqPlayer should split channels");
    SOH_StreamedMusic_SetStreamed(0xFEFE, true);
    EB1917_ASSERT(!SOH_StreamedMusic_ShouldSplitChannels(static_cast<uint8_t>(SEQ_PLAYER_BGM_SUB)),
                  "M2: streamed enabled seqPlayer should not split channels");
    SOH_StreamedMusic_SetStreamed(0xFEFE, false);
    EB1917_ASSERT(SOH_StreamedMusic_ShouldSplitChannels(static_cast<uint8_t>(SEQ_PLAYER_BGM_SUB)),
                  "M3: unmarked seqPlayer should split channels again");
    p.enabled = 0;
    EB1917_ASSERT(!SOH_StreamedMusic_ShouldSplitChannels(static_cast<uint8_t>(SEQ_PLAYER_BGM_SUB)),
                  "M4: disabled seqPlayer should not split channels");

    // L1: Scene_CommandLightSettingsList records numLightSettings.
    SOH::SetLightingSettings cmd;
    cmd.settings.resize(3);
    sEb1917PlayState.envCtx.numLightSettings = 0xAA;
    Scene_CommandLightSettingsList(&sEb1917PlayState, &cmd);
    EB1917_ASSERT(sEb1917PlayState.envCtx.numLightSettings == 3, "L1: numLightSettings was not set to 3");
    EB1917_ASSERT(static_cast<void*>(sEb1917PlayState.envCtx.lightSettingsList) ==
                      static_cast<void*>(cmd.settings.data()),
                  "L1: lightSettingsList did not point to settings.data()");

    // B: Disable 2D Pre-Rendered Scenes (4c45cffdc, ecf3aaf02).
    CVarSetInteger(kEb1917Disable2dKey, 1);
    Eb1917RunRegistrars(kEb1917Disable2dKey, "Disable2DBackgrounds.cpp");
    std::memset(&gSaveContext, 0, sizeof(gSaveContext));
    gSaveContext.dayTime = 0x3000;
    sEb1917PlayState.envCtx.timeIncrement = 0;

    // B1: every child market / Temple of Time exterior scene forces clear weather (mode 0); Back Alley (also in
    // skyboxSceneControlList) is the control and keeps its weather.
    static const SceneID kEb1917ClearWeatherScenes[] = {
        SCENE_TEMPLE_OF_TIME_EXTERIOR_DAY,   SCENE_MARKET_DAY,   SCENE_MARKET_ENTRANCE_DAY,
        SCENE_TEMPLE_OF_TIME_EXTERIOR_NIGHT, SCENE_MARKET_NIGHT, SCENE_MARKET_ENTRANCE_NIGHT,
    };
    for (const SceneID scene : kEb1917ClearWeatherScenes) {
        OoT_gWeatherMode = 4;
        gSaveContext.retainWeatherMode = 0;
        GameInteractor_ExecuteAfterSceneCommands(static_cast<int16_t>(scene));
        if (OoT_gWeatherMode != 0 || gSaveContext.retainWeatherMode != 1) {
            printf("[TEST] (oot-enh-backports-1917) B1: scene 0x%X weather %d retain %d\n", static_cast<int>(scene),
                   static_cast<int>(OoT_gWeatherMode), static_cast<int>(gSaveContext.retainWeatherMode));
        }
        EB1917_ASSERT(OoT_gWeatherMode == 0 && gSaveContext.retainWeatherMode == 1,
                      "B1: a listed child market / Temple of Time scene did not force weather mode 0");
    }
    OoT_gWeatherMode = 4;
    GameInteractor_ExecuteAfterSceneCommands(static_cast<int16_t>(SCENE_BACK_ALLEY_DAY));
    EB1917_ASSERT(OoT_gWeatherMode == 4, "B1: SCENE_BACK_ALLEY_DAY changed the weather mode");

    // B1 & B2: AfterSceneCommands in SCENE_MARKET_DAY.
    gSaveContext.retainWeatherMode = 0;
    OoT_gWeatherMode = 4;
    sEb1917PlayState.skyboxId = static_cast<u8>(SKYBOX_NONE);
    GameInteractor_ExecuteAfterSceneCommands(static_cast<int16_t>(SCENE_MARKET_DAY));
    EB1917_ASSERT(OoT_gWeatherMode == 0, "B1: OoT_gWeatherMode was not set to 0 in SCENE_MARKET_DAY");
    EB1917_ASSERT(gSaveContext.retainWeatherMode == 1, "B1: retainWeatherMode was not set to 1 in SCENE_MARKET_DAY");
    EB1917_ASSERT(gSaveContext.skyboxTime == 0x3000, "B2: skyboxTime was not set to dayTime 0x3000");
    EB1917_ASSERT(sEb1917PlayState.skyboxId == static_cast<u8>(SKYBOX_NORMAL_SKY),
                  "B2: skyboxId was not set to SKYBOX_NORMAL_SKY");

    // B3: SKYBOX_BOMBCHU_SHOP is replaced even when SCENE_BOMBCHU_SHOP is not in the scene list.
    sEb1917PlayState.skyboxId = static_cast<u8>(SKYBOX_BOMBCHU_SHOP);
    sEb1917PlayState.envCtx.skyboxDisabled = 1;
    GameInteractor_ExecuteAfterSceneCommands(static_cast<int16_t>(SCENE_BOMBCHU_SHOP));
    EB1917_ASSERT(sEb1917PlayState.skyboxId == static_cast<u8>(SKYBOX_NORMAL_SKY),
                  "B3: SKYBOX_BOMBCHU_SHOP was not replaced with SKYBOX_NORMAL_SKY");
    EB1917_ASSERT(sEb1917PlayState.envCtx.skyboxDisabled == 0, "B3: skyboxDisabled was not cleared for Bombchu Shop");

    // B4: OnPlayDrawBegin in a fog-list scene (SCENE_MARKET_DAY).
    sEb1917PlayState.sceneNum = static_cast<s16>(SCENE_MARKET_DAY);
    sEb1917PlayState.envCtx.indoors = 0;
    sEb1917PlayState.envCtx.sunMoonDisabled = 1;
    sEb1917PlayState.view.zFar = 5.0f;
    gSaveContext.skyboxTime = 0x1234;
    GameInteractor_ExecuteOnPlayDrawBegin();
    EB1917_ASSERT(sEb1917PlayState.view.zFar == 5.0f, "B4: zFar changed when indoors == 0");
    EB1917_ASSERT(sEb1917PlayState.envCtx.sunMoonDisabled == 0, "B4: sunMoonDisabled was not cleared");
    EB1917_ASSERT(gSaveContext.skyboxTime == 0x3000, "B4: skyboxTime was not synced to dayTime");

    sEb1917PlayState.envCtx.indoors = 1;
    GameInteractor_ExecuteOnPlayDrawBegin();
    EB1917_ASSERT(sEb1917PlayState.view.zFar == 12800.0f, "B4: zFar was not set to 12800.0f when indoors == 1");
    EB1917_ASSERT(sEb1917PlayState.lightCtx.fogNear == 1000, "B4: fogNear was not set to 1000 when indoors == 1");
    EB1917_ASSERT(sEb1917PlayState.lightCtx.fogFar == 12800, "B4: fogFar was not set to 12800 when indoors == 1");

    // B5: OnPlayDrawBegin in ruins (SCENE_MARKET_RUINS).
    sEb1917PlayState.sceneNum = static_cast<s16>(SCENE_MARKET_RUINS);
    sEb1917PlayState.envCtx.indoors = 0;
    sEb1917PlayState.view.zFar = 5.0f;
    GameInteractor_ExecuteOnPlayDrawBegin();
    EB1917_ASSERT(sEb1917PlayState.view.zFar == 5.0f, "B5: ruins zFar changed when indoors == 0");

    sEb1917PlayState.envCtx.indoors = 1;
    GameInteractor_ExecuteOnPlayDrawBegin();
    EB1917_ASSERT(sEb1917PlayState.view.zFar == 8800.0f, "B5: ruins zFar was not set to 8800.0f when indoors == 1");
    EB1917_ASSERT(sEb1917PlayState.lightCtx.fogColor[0] == 24 && sEb1917PlayState.lightCtx.fogColor[1] == 9 &&
                      sEb1917PlayState.lightCtx.fogColor[2] == 24,
                  "B5: ruins fogColor did not match {24, 9, 24}");

    // F: Disable Fixed Camera (04e266b8f).
    CVarClear(kEb1917DisableFixedCamKey);
    DisableFixedCamera_CheckCameraState(&sEb1917PlayState);
    CVarSetInteger(kEb1917DisableFixedCamKey, 1);
    Eb1917RunRegistrars(kEb1917DisableFixedCamKey, "DisableFixedCamera.cpp");

    // Step 1: non-listed scene latches first-enable.
    Eb1917InitShopCamScratch(SCENE_KOKIRI_FOREST);
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);

    // F1: each new shop scene gets the free camera (unk_1242B cleared), with a non-listed frame before each.
    static const SceneID kEb1917Shops[] = {
        SCENE_GORON_SHOP,
        SCENE_ZORA_SHOP,
        SCENE_POTION_SHOP_KAKARIKO,
        SCENE_POTION_SHOP_MARKET,
        SCENE_BOMBCHU_SHOP,
        SCENE_HAPPY_MASK_SHOP,
        SCENE_BAZAAR,
    };
    for (const SceneID shop : kEb1917Shops) {
        Eb1917InitShopCamScratch(SCENE_KOKIRI_FOREST);
        GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
        Eb1917InitShopCamScratch(shop);
        sEb1917PlayState.mainCamera.prevSetting = static_cast<s16>(CAM_SET_NORMAL0);
        sEb1917PlayState.unk_1242B = 7;
        GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
        if (sEb1917PlayState.unk_1242B != 0) {
            printf("[TEST] (oot-enh-backports-1917) F1: shop scene 0x%X\n", static_cast<int>(shop));
        }
        EB1917_ASSERT(sEb1917PlayState.unk_1242B == 0, "F1: unk_1242B was not cleared in a listed shop scene");
    }

    // F1 (Step 2): listed shop scene saves sShopCamera and clears unk_1242B.
    Eb1917InitShopCamScratch(SCENE_KOKIRI_SHOP);
    sEb1917PlayState.mainCamera.prevSetting = static_cast<s16>(CAM_SET_NORMAL0);
    sEb1917PlayState.mainCamera.fov = 60.0f;
    sEb1917PlayState.unk_1242B = 7;
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
    EB1917_ASSERT(sEb1917PlayState.unk_1242B == 0, "F1: unk_1242B was not cleared in SCENE_KOKIRI_SHOP");

    // F2 (Step 3): leaving shelf browsing restores sShopCamera.
    Eb1917InitShopCamScratch(SCENE_KOKIRI_SHOP);
    sEb1917PlayState.mainCamera.prevSetting = static_cast<s16>(CAM_SET_PIVOT_SHOP_BROWSING);
    sEb1917PlayState.mainCamera.fov = 30.0f;
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
    EB1917_ASSERT(sEb1917PlayState.mainCamera.fov == 60.0f, "F2: saved shop camera fov was not restored");
    EB1917_ASSERT(sEb1917PlayState.mainCamera.prevSetting == static_cast<s16>(CAM_SET_NORMAL0),
                  "F2: saved shop camera prevSetting was not restored");

    // F4 [RSBS #1930]: a scene spawn (new PlayState, save load, return from Majora's Mask) forgets the saved camera,
    // so a later shelf-browsing exit never copies another PlayState's play/player pointers back.
    Eb1917InitShopCamScratch(SCENE_KOKIRI_SHOP);
    sEb1917PlayState.mainCamera.prevSetting = static_cast<s16>(CAM_SET_NORMAL0);
    sEb1917PlayState.mainCamera.fov = 60.0f;
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
    GameInteractor_ExecuteOnSceneInit(static_cast<int16_t>(SCENE_KOKIRI_SHOP));
    Eb1917InitShopCamScratch(SCENE_KOKIRI_SHOP);
    sEb1917PlayState.mainCamera.prevSetting = static_cast<s16>(CAM_SET_PIVOT_SHOP_BROWSING);
    sEb1917PlayState.mainCamera.fov = 50.0f;
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
    EB1917_ASSERT(sEb1917PlayState.mainCamera.fov == 50.0f,
                  "F4: a camera saved before OnSceneInit was restored after it");

    // F3 (Steps 4 and 5): leaving the list clears sShopCamera.
    Eb1917InitShopCamScratch(SCENE_KOKIRI_FOREST);
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
    Eb1917InitShopCamScratch(SCENE_KOKIRI_SHOP);
    sEb1917PlayState.mainCamera.prevSetting = static_cast<s16>(CAM_SET_PIVOT_SHOP_BROWSING);
    sEb1917PlayState.mainCamera.fov = 45.0f;
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
    EB1917_ASSERT(sEb1917PlayState.mainCamera.fov == 45.0f,
                  "F3: sShopCamera was not cleared after leaving fixedCameraSceneList");

    // C1 (978a21921, upstream PR 6464): the day market's balcony camera (CAM_SET_MARKET_BALCONY) is a fixed camera
    // too. SetNormalCamera never writes the scene's own CamData: it points the header at a copy and rewrites the
    // copy, so the header's live list is read, and the original is checked untouched.
    static CamData sEb1917BalconyCams[2];
    static CollisionHeader sEb1917BalconyHeader;
    std::memset(sEb1917BalconyCams, 0, sizeof(sEb1917BalconyCams));
    std::memset(&sEb1917BalconyHeader, 0, sizeof(sEb1917BalconyHeader));
    sEb1917BalconyCams[0].cameraSType = static_cast<u16>(CAM_SET_MARKET_BALCONY);
    sEb1917BalconyCams[1].cameraSType = static_cast<u16>(CAM_SET_NORMAL0);
    sEb1917BalconyHeader.cameraDataList = sEb1917BalconyCams;
    sEb1917BalconyHeader.cameraDataListLen = 2;
    Eb1917InitShopCamScratch(SCENE_KOKIRI_FOREST);
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
    sEb1917PlayState.colCtx.colHeader = &sEb1917BalconyHeader;
    Eb1917InitShopCamScratch(SCENE_MARKET_DAY);
    sEb1917PlayState.mainCamera.prevSetting = static_cast<s16>(CAM_SET_NORMAL0);
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
    printf("[TEST] (oot-enh-backports-1917) C1: market header list %s, entry 0 type %d (balcony %d, normal %d)\n",
           sEb1917BalconyHeader.cameraDataList == sEb1917BalconyCams ? "original" : "copy",
           static_cast<int>(sEb1917BalconyHeader.cameraDataList[0].cameraSType),
           static_cast<int>(CAM_SET_MARKET_BALCONY), static_cast<int>(CAM_SET_NORMAL0));
    EB1917_ASSERT(sEb1917BalconyHeader.cameraDataList != sEb1917BalconyCams,
                  "C1: the day market's camera list was not swapped for the free-camera copy");
    EB1917_ASSERT(sEb1917BalconyHeader.cameraDataList[0].cameraSType == static_cast<u16>(CAM_SET_NORMAL0),
                  "C1: CAM_SET_MARKET_BALCONY stayed a fixed camera under Disable Fixed Camera (978a21921)");
    EB1917_ASSERT(sEb1917BalconyCams[0].cameraSType == static_cast<u16>(CAM_SET_MARKET_BALCONY),
                  "C1: the scene's own camera data was written");

    // C2: leaving the list puts the scene's own list back.
    Eb1917InitShopCamScratch(SCENE_KOKIRI_FOREST);
    GameInteractor_ExecuteOnCameraState(&sEb1917PlayState);
    EB1917_ASSERT(sEb1917BalconyHeader.cameraDataList == sEb1917BalconyCams &&
                      sEb1917BalconyHeader.cameraDataList[0].cameraSType == static_cast<u16>(CAM_SET_MARKET_BALCONY),
                  "C2: leaving the fixed-camera scenes did not restore the market's own camera list");
    sEb1917PlayState.colCtx.colHeader = nullptr;

    // G: One-Hit Gold Skulltulas (c8b06956a).
    CVarSetInteger(kEb1917OneHitGsKey, 1);
    Eb1917RunRegistrars(kEb1917OneHitGsKey, "OneHitGoldSkulltulas.cpp");
    std::memset(&sEb1917EnSw, 0, sizeof(sEb1917EnSw));
    sEb1917EnSw.actor.id = static_cast<s16>(ACTOR_EN_SW);

    // G1: type 1 Gold Skulltula has health set to 1.
    sEb1917EnSw.actor.params = 0x2000;
    sEb1917EnSw.actor.colChkInfo.health = 6;
    GameInteractor_ExecuteOnActorInit(&sEb1917EnSw.actor);
    EB1917_ASSERT(sEb1917EnSw.actor.colChkInfo.health == 1, "G1: Gold Skulltula health was not set to 1");

    // G2: type 0 plain Skullwalltula keeps health 6.
    sEb1917EnSw.actor.params = 0x0000;
    sEb1917EnSw.actor.colChkInfo.health = 6;
    GameInteractor_ExecuteOnActorInit(&sEb1917EnSw.actor);
    EB1917_ASSERT(sEb1917EnSw.actor.colChkInfo.health == 6, "G2: plain Skullwalltula health was modified");

    // G3: CVarClear unregisters the hook on the next dispatch.
    CVarClear(kEb1917OneHitGsKey);
    Eb1917RunRegistrars(kEb1917OneHitGsKey, "OneHitGoldSkulltulas.cpp");
    sEb1917EnSw.actor.params = 0x0000;
    sEb1917EnSw.actor.colChkInfo.health = 6;
    GameInteractor_ExecuteOnActorInit(&sEb1917EnSw.actor);

    sEb1917EnSw.actor.params = 0x2000;
    sEb1917EnSw.actor.colChkInfo.health = 6;
    GameInteractor_ExecuteOnActorInit(&sEb1917EnSw.actor);
    EB1917_ASSERT(sEb1917EnSw.actor.colChkInfo.health == 6, "G3: OneHitGoldSkulltulas hook outlived CVarClear");

    return 0;
}

} // namespace

extern "C" int OoT_EnhBackports1917_RunHeadless(void) {
    if (CVarGetInteger(kEb1917OneHitGsKey, 0) != 0 || CVarGetInteger(kEb1917Disable2dKey, 0) != 0 ||
        CVarGetInteger(kEb1917DisableFixedCamKey, 0) != 0) {
        printf("[TEST] FAIL (oot-enh-backports-1917): packet CVars are non-zero at entry (staged config?)\n");
        return 1;
    }

    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    Eb1917RuntimeStateGuard guard;
    Context_SetCurrentGame(GAME_OOT);

    const int rc = Eb1917RunLegs();
    if (rc == 0) {
        printf("[TEST] oot-enh-backports-1917: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
