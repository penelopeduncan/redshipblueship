#include "soh/Network/Anchor/Anchor.h"
#include "soh/Network/Anchor/JsonConversions.hpp"
#include <nlohmann/json.hpp>
#include <libultraship/libultraship.h>

extern "C" {
#include "macros.h"
#include "functions.h"
#include "variables.h"
extern PlayState* OoT_gPlayState;
}

/**
 * PLAYER_SFX
 *
 * Sound effects, only sent to other clients in the same scene as the player
 */

void Anchor::SendPacket_PlayerSfx(u16 sfxId) {
    if (!IsSaveLoaded()) {
        return;
    }

    nlohmann::json payload;

    payload["type"] = PLAYER_SFX;
    payload["sfxId"] = sfxId;
    payload["quiet"] = true;

    for (auto& [clientId, client] : clients) {
        if (client.sceneNum == OoT_gPlayState->sceneNum && client.online && client.isSaveLoaded && !client.self) {
            payload["targetClientId"] = clientId;
            SendJsonToRemote(payload);
        }
    }
}

bool Anchor::IsSfxInSoundBanks(u16 sfxId) {
    return SFX_BANK_SHIFT(sfxId) < ARRAY_COUNT(gSoundBanks);
}

void Anchor::HandlePacket_PlayerSfx(nlohmann::json payload) {
    uint32_t clientId = payload.at("clientId").get<uint32_t>();
    u16 sfxId = payload.at("sfxId").get<u16>();
    // RSBS: the sound engine indexes gSoundBankMuted and gSoundBanks by the id's bank nibble unchecked.
    if (!IsSfxInSoundBanks(sfxId)) {
        SPDLOG_ERROR("[Anchor] PLAYER_SFX: sfxId {:#06x} is in no sound bank", sfxId);
        return;
    }

    if (!clients.contains(clientId) || !clients[clientId].player) {
        return;
    }

    OoT_Player_PlaySfx((Actor*)clients[clientId].player, sfxId);
}
