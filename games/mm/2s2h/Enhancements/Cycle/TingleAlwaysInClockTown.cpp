#include <libultraship/bridge/consolevariablebridge.h>
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"

extern "C" {
Actor* MM_Actor_SpawnEntry(ActorContext* actorCtx, ActorEntry* actorEntry, PlayState* play);
}

#define CVAR_NAME "gEnhancements.Cycle.TingleAlwaysInClockTown"
#define CVAR CVarGetInteger(CVAR_NAME, 0)

static void RegisterTingleAlwaysInClockTown() {
    COND_ID_HOOK(OnActorEntryHalfDaysBits, ACTOR_EN_BAL, CVAR, [](ActorEntry* entry, s32* halfDaysBits) {
        // RSBS: the scene check below reads MM_gPlayState with no upstream check (the #516 class); expands to nothing
        // outside the single exe.
        RSBS_SINGLE_EXE_REQUIRE(MM_gPlayState != NULL);
        if (MM_gPlayState->sceneId == SCENE_BACKTOWN) {
            *halfDaysBits = HALFDAYBIT_ALL;
        }
    });

    if (MM_gPlayState == NULL || MM_gPlayState->sceneId != SCENE_BACKTOWN ||
        !(HALFDAYBIT_NIGHTS & MM_gPlayState->actorCtx.halfDaysBit)) {
        return;
    }

    // At this point we toggled while already standing in North Clock Town at night.

    Actor* tingle = SubS_FindActor(MM_gPlayState, NULL, ACTORCAT_NPC, ACTOR_EN_BAL);
    if (CVAR && tingle == NULL) {
        // numSetupActors is negated once the setup actors have been spawned
        ActorEntry* entry = MM_gPlayState->setupActorList;

        // Looking for the og tingle entry so we don't have to hardcode his position
        for (s32 i = 0; i < ABS(MM_gPlayState->numSetupActors); i++, entry++) {
            if ((entry->id & 0x1FFF) == ACTOR_EN_BAL) {
                MM_Actor_SpawnEntry(&MM_gPlayState->actorCtx, entry, MM_gPlayState);
                break;
            }
        }
    } else if (!CVAR && tingle != NULL) {
        MM_Actor_Kill(tingle);
    }
}

static RegisterShipInitFunc initFunc(RegisterTingleAlwaysInClockTown, { CVAR_NAME });
