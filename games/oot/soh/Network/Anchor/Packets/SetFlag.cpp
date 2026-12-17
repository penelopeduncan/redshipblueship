#include "soh/Network/Anchor/Anchor.h"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/OTRGlobals.h"

extern "C" {
#include "functions.h"
#include "macros.h"

extern PlayState* OoT_gPlayState;
}

/**
 * SET_FLAG
 *
 * Fired when a flag is set in the save context
 */

void Anchor::SendPacket_SetFlag(s16 sceneNum, s16 flagType, s16 flag) {
    if (!IsSaveLoaded() || !roomState.syncItemsAndFlags) {
        return;
    }

    nlohmann::json payload;
    payload["type"] = SET_FLAG;
    payload["targetTeamId"] = CVarGetString(CVAR_REMOTE_ANCHOR("TeamId"), "default");
    payload["addToQueue"] = true;
    payload["sceneNum"] = sceneNum;
    payload["flagType"] = flagType;
    payload["flag"] = flag;

    SendJsonToRemote(payload);
}

bool Anchor::IsGlobalFlagInSave(s16 flagType, s16 flag) {
    if (flag < 0) {
        return false;
    }
    switch (flagType) {
        case FLAG_EVENT_CHECK_INF:
            return (flag >> 4) < ARRAY_COUNT(gSaveContext.eventChkInf);
        case FLAG_ITEM_GET_INF:
            return (flag >> 4) < ARRAY_COUNT(gSaveContext.itemGetInf);
        case FLAG_INF_TABLE:
            return (flag >> 4) < ARRAY_COUNT(gSaveContext.infTable);
        case FLAG_EVENT_INF:
            return (flag >> 4) < ARRAY_COUNT(gSaveContext.eventInf);
        case FLAG_RANDOMIZER_INF:
            // The array holds RSBS_OOT_RAND_INF_CAP flags; the accessors ignore every one at or past RAND_INF_MAX.
            return flag < RAND_INF_MAX;
        case FLAG_GS_TOKEN:
            // SET_GS_FLAGS((flag & 0x1F00) >> 8, ...) writes gsFlags[index >> 2].
            return (((flag & 0x1F00) >> 8) >> 2) < ARRAY_COUNT(gSaveContext.gsFlags);
        default:
            // GameInteractor::RawAction ignores every other type.
            return true;
    }
}

void Anchor::HandlePacket_SetFlag(nlohmann::json payload) {
    if (!IsSaveLoaded() || !roomState.syncItemsAndFlags) {
        return;
    }

    s16 sceneNum = payload.at("sceneNum").get<s16>();
    s16 flagType = payload.at("flagType").get<s16>();
    s16 flag = payload.at("flag").get<s16>();

    // sceneNum == SCENE_ID_MAX is a sentinel meaning "global flag" (handled below); only larger
    // values would index gSaveContext.sceneFlags out of bounds.
    if (sceneNum < 0 || sceneNum > SCENE_ID_MAX) {
        SPDLOG_ERROR("[Anchor] SET_FLAG: sceneNum {} out of range", sceneNum);
        return;
    }

    if (sceneNum == SCENE_ID_MAX) {
        // RSBS: the flag number indexes a gSaveContext array unchecked (GameInteractor::RawAction).
        if (!IsGlobalFlagInSave(flagType, flag)) {
            SPDLOG_ERROR("[Anchor] SET_FLAG: flag {} of type {} out of range", flag, flagType);
            return;
        }
        auto effect = new GameInteractionEffect::SetFlag();
        effect->parameters[0] = flagType;
        effect->parameters[1] = flag;
        effect->Apply();

        // Special case: If King Zora moved, and the player has Ruto's Letter, convert it to an empty bottle
        if (flagType == FLAG_EVENT_CHECK_INF && flag == EVENTCHKINF_KING_ZORA_MOVED &&
            Inventory_HasSpecificBottle(ITEM_LETTER_RUTO)) {
            OoT_Inventory_ReplaceItem(OoT_gPlayState, ITEM_LETTER_RUTO, ITEM_BOTTLE);
        }
    } else {
        // Special case: Ignore water temple water level flags, stored at 0x1C, 0x1D, 0x1E.
        if (sceneNum == SCENE_WATER_TEMPLE && flagType == FLAG_SCENE_SWITCH &&
            (flag == 0x1C || flag == 0x1D || flag == 0x1E)) {
            return;
        }

        // Special case: Ignore forest temple elevator flag, stored at 0x1B.
        if (sceneNum == SCENE_FOREST_TEMPLE && flagType == FLAG_SCENE_SWITCH && flag == 0x1B) {
            return;
        }

        auto effect = new GameInteractionEffect::SetSceneFlag();
        effect->parameters[0] = sceneNum;
        effect->parameters[1] = flagType;
        effect->parameters[2] = flag;
        effect->Apply();
    }
}
