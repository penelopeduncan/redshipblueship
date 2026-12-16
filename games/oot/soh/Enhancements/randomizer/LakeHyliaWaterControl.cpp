#include <libultraship/bridge/resourcebridge.h>

#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/ShipInit.hpp"
#include "soh/Enhancements/custom-message/CustomMessageTypes.h"

extern "C" {
#include "macros.h"
#include "functions.h"
#include "src/overlays/actors/ovl_Bg_Spot06_Objects/z_bg_spot06_objects.h"
#include "textures/map_grand_static/map_grand_static.h"
extern PlayState* OoT_gPlayState;
extern void BgSpot06Objects_LockFloat(BgSpot06Objects*, PlayState*);
extern void BgSpot06Objects_WaterControl_Lower(BgSpot06Objects*, PlayState*);
extern void BgSpot06Objects_WaterControl_Raise(BgSpot06Objects*, PlayState*);
}

#define WATER_LEVEL_RAISED (-1313)

static Actor* sSwitchMain = nullptr;   // Main water control switch
static Actor* sSwitchIsland = nullptr; // Alternate control switch on fishing island
static Actor* sLock = nullptr;         // Water Temple hookshot lock
static u8 sPrevFlagState = 0;

#ifdef RSBS_SINGLE_EXECUTABLE
// [RSBS #1747] OoT_Actor_Spawn runs the switch's Init, and the OnActorInit dispatch with it, before it returns, so the
// OnActorInit hook below never finds the new switch in sSwitchMain or sSwitchIsland. SpawnSwitches calls this after the
// spawns to strip the ice-block bit, after Init froze the switch in ice, as the inline code this replaces did a frame
// later: with the bit kept, melting the ice presses the frozen switch. Extern so the OoTLakeHyliaWaterControl row can
// drive it on seeded switches (its spawns return NULL).
extern "C" void OoT_LakeHyliaWaterControl_StripSpawnedIceBits(void) {
    if (sSwitchMain != nullptr) {
        sSwitchMain->params &= ~0x80;
    }
    if (sSwitchIsland != nullptr) {
        sSwitchIsland->params &= ~0x80;
    }
}
#endif

static void SpawnSwitches(PlayState* play) {
    s16 switchParams;

    // If Water Temple cleared, spawn normal switches and sync current water level with switch status.
    // Else, spawn frozen rusty switch that is glitched and can't be pressed + spawn Navi check spots
    if (OoT_Flags_GetEventChkInf(EVENTCHKINF_USED_WATER_TEMPLE_BLUE_WARP)) {
        // This eventchkinf flag is set and unset on switch press - the permanent flag of water level
        if (!OoT_Flags_GetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER)) {
            OoT_Flags_SetSwitch(play, 0x3E); // Temp switch flag set = lowered water level
        }
        switchParams = 0x3E10; // Toggle-able floor switch
    } else {
        switchParams = 0x3E81;
        OoT_Actor_Spawn(&play->actorCtx, play, ACTOR_ELF_MSG2, -896.0f, -1243.0f, 6953.0f, 0, 0, 0,
                        0x3D00 | (TEXT_LAKE_HYLIA_WATER_SWITCH_NAVI & 0xFF)); // Navi check main
        OoT_Actor_Spawn(&play->actorCtx, play, ACTOR_ELF_MSG2, 1320.0f, -1218.7f, 4025.0f, 0, 0, 0,
                        0x3D00 | (TEXT_LAKE_HYLIA_WATER_SWITCH_NAVI & 0xFF)); // Navi check fishing
    }

    // Spawn floor switch and sign on main island and fishing pond island
    sSwitchMain =
        OoT_Actor_Spawn(&play->actorCtx, play, ACTOR_OBJ_SWITCH, -896.0f, -1243.0f, 6953.0f, 0, 0, 0, switchParams);
    OoT_Actor_Spawn(&play->actorCtx, play, ACTOR_EN_KANBAN, -970.0f, -1242.0f, 6954.0f, 0, 0, 0,
                    0x0000 | (TEXT_LAKE_HYLIA_WATER_SWITCH_SIGN & 0xFF));
    sSwitchIsland =
        OoT_Actor_Spawn(&play->actorCtx, play, ACTOR_OBJ_SWITCH, 1320.0f, -1218.7f, 4025.0f, 0, 0, 0, switchParams);
    OoT_Actor_Spawn(&play->actorCtx, play, ACTOR_EN_KANBAN, 1320.0f, -1217.7f, 3951.0f, 0, -0x4000, 0,
                    0x0000 | (TEXT_LAKE_HYLIA_WATER_SWITCH_SIGN & 0xFF));

#ifdef RSBS_SINGLE_EXECUTABLE
    OoT_LakeHyliaWaterControl_StripSpawnedIceBits(); // [RSBS #1747]
#endif

    sPrevFlagState = (OoT_Flags_GetSwitch(play, 0x3E) != 0); // For checking if switch has been pressed
}

void RegisterLakeHyliaWaterControl() {
    COND_HOOK(OnSceneSpawnActors, IS_RANDO, []() {
        // Bail early for water control system for child, non-rando, or wrong scene
        if (LINK_IS_ADULT && OoT_gPlayState->sceneNum == SCENE_LAKE_HYLIA) {
            SpawnSwitches(OoT_gPlayState);
        }
    });

    // Strip the ice-block bit so melting it doesn't toggle flag 0x3E.
    COND_ID_HOOK(OnActorInit, ACTOR_OBJ_SWITCH, IS_RANDO, [](void* actorRef) {
        Actor* actor = static_cast<Actor*>(actorRef);
        if (actor == sSwitchMain || actor == sSwitchIsland) {
            actor->params &= ~0x80;
        }
    });

    // Keep track of the floating lock
    COND_ID_HOOK(OnActorInit, ACTOR_BG_SPOT06_OBJECTS, IS_RANDO, [](void* actorRef) {
        Actor* actor = static_cast<Actor*>(actorRef);
        if (actor->params == 1 /* LHO_WATER_TEMPLE_ENTRANCE_LOCK */) {
            sLock = actor;
        }
    });

    COND_ID_HOOK(OnActorUpdate, ACTOR_BG_SPOT06_OBJECTS, IS_RANDO, [](void* actorRef) {
        Actor* actor = static_cast<Actor*>(actorRef);
        if (actor->params != 2 /* LHO_WATER_PLANE */ || !LINK_IS_ADULT) {
            return;
        }
        BgSpot06Objects* waterPlane = reinterpret_cast<BgSpot06Objects*>(actor);

        if (sLock != nullptr) {
            BgSpot06Objects* lockObj = reinterpret_cast<BgSpot06Objects*>(sLock);
            if (lockObj->actionFunc == BgSpot06Objects_LockFloat) {
                // If we're in LockFloat, change the Y position to track the water surface
                sLock->home.pos.y = waterPlane->lakeHyliaWaterLevel + WATER_LEVEL_RAISED;
            }
        }

        // Check if switch has been pressed
        u8 flagState = (OoT_Flags_GetSwitch(OoT_gPlayState, 0x3E) != 0);
        if (sPrevFlagState != flagState) {
            sPrevFlagState = flagState;
            if (flagState) {
                waterPlane->actionFunc = BgSpot06Objects_WaterControl_Lower;
                Flags_UnsetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER);
                OoT_gPlayState->interfaceCtx.mapSegment[0] = (char*)ResourceGetDataByName(gDrainedLakeHyliaMinimapTex);
                OoT_gPlayState->interfaceCtx.mapSegmentName[0] = (char*)gDrainedLakeHyliaMinimapTex;
            } else {
                waterPlane->actionFunc = BgSpot06Objects_WaterControl_Raise;
                OoT_Flags_SetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER);
                OoT_gPlayState->interfaceCtx.mapSegment[0] = (char*)ResourceGetDataByName(gLakeHyliaMinimapTex);
                OoT_gPlayState->interfaceCtx.mapSegmentName[0] = (char*)gLakeHyliaMinimapTex;
            }
        }
    });

    // Synchronize pressed states of both main and island switches
    COND_HOOK(OnPlayerUpdate, IS_RANDO, []() {
        if (OoT_gPlayState->sceneNum != SCENE_LAKE_HYLIA) {
            return;
        }
        if (sSwitchMain == nullptr || sSwitchIsland == nullptr) {
            return;
        }
        DynaPolyActor* mainSwitch = reinterpret_cast<DynaPolyActor*>(sSwitchMain);
        DynaPolyActor* islandSwitch = reinterpret_cast<DynaPolyActor*>(sSwitchIsland);
        u32 merged = (mainSwitch->interactFlags | islandSwitch->interactFlags) & DYNA_INTERACT_PLAYER_ON_TOP;
        if (merged == 0) {
            return;
        }
        mainSwitch->interactFlags |= merged;
        islandSwitch->interactFlags |= merged;
    });

    COND_HOOK(OnPlayDestroy, IS_RANDO, []() {
        sSwitchMain = nullptr;
        sSwitchIsland = nullptr;
        sLock = nullptr;
        sPrevFlagState = 0;
    });
}

static RegisterShipInitFunc registerLakeHyliaWaterControl(RegisterLakeHyliaWaterControl, { "IS_RANDO" });

#ifdef RSBS_SINGLE_EXECUTABLE
// [RSBS #1747] Called by OoT_RetireAbandonedSession: a departure to Majora's Mask (or F10) retires the Play without
// Play_Destroy, so OnPlayDestroy never forgets the switches and the lock, and the next session's arena hands their
// addresses to other actors. A child visit to Lake Hylia spawns no switches to overwrite them, and the switch-sync
// hook would then write into whatever lives there. What the water level is lives in the save
// (EVENTCHKINF_RAISED_LAKE_HYLIA_WATER), not here.
extern "C" void OoT_LakeHyliaWaterControl_RetireAbandonedSession(void) {
    sSwitchMain = nullptr;
    sSwitchIsland = nullptr;
    sLock = nullptr;
    sPrevFlagState = 0;
}

// [RSBS #1747] OoTLakeHyliaWaterControl row: seed and read this file's state.
extern "C" void OoT_LakeHyliaWaterControl_SetStateForTest(Actor* switchMain, Actor* switchIsland, Actor* lock,
                                                          u8 prevFlagState) {
    sSwitchMain = switchMain;
    sSwitchIsland = switchIsland;
    sLock = lock;
    sPrevFlagState = prevFlagState;
}

extern "C" u8 OoT_LakeHyliaWaterControl_StateForTest(Actor** switchMain, Actor** switchIsland, Actor** lock) {
    *switchMain = sSwitchMain;
    *switchIsland = sSwitchIsland;
    *lock = sLock;
    return sPrevFlagState;
}
#endif
