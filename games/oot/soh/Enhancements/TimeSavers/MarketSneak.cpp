#include <soh/OTRGlobals.h>
#include "soh/Enhancements/randomizer/randomizer.h"

extern "C" {
#include <variables.h>
extern PlayState* OoT_gPlayState;
}

// RANDOTODO: Port the rest of the behavior for this enhancement here.

void BuildNightGuardMessage(uint16_t* textId, bool* loadFromMessageTable) {
    // Other guards should not have their text overridden
    // RSBS: the null test is ours; with no play state there is no guard to talk to.
    if (OoT_gPlayState == nullptr || OoT_gPlayState->sceneNum != SCENE_MARKET_ENTRANCE_NIGHT) {
        return;
    }

    CustomMessage msg = CustomMessage("You look bored. Wanna go out for a walk?\x1B%gYes&No%w",
                                      "Du siehst gelangweilt aus. Willst Du einen Spaziergang machen?\x1B%gJa&Nein%w",
                                      "Tu as l'air de t'ennuyer. Tu veux aller faire un tour?\x1B%gOui&Non%w");
    msg.AutoFormat();
    msg.LoadIntoFont();
    *loadFromMessageTable = false;
}

void MarketSneak_Register() {
    COND_ID_HOOK(OnOpenText, TEXT_MARKET_GUARD_NIGHT, CVarGetInteger(CVAR_ENHANCEMENT("MarketSneak"), 0),
                 BuildNightGuardMessage);
}

static RegisterShipInitFunc initFunc(MarketSneak_Register, { CVAR_ENHANCEMENT("MarketSneak") });