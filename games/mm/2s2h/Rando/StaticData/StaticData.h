#ifndef RANDO_STATIC_DATA_H
#define RANDO_STATIC_DATA_H

#include <map>
#include <array>
#include "Rando/Types.h"
// The per-trick table and MM_TRICK() (#578 part 1). Aggregated here, alongside
// Checks/Items/Options/Regions, so every logic TU that already includes
// StaticData.h sees the predicate with no further include: MM_TRICK expands
// inside Logic.h's own inline CanKillEnemy as well as in Regions/*.cpp.
#include "Tricks.h"
#include "2s2h/GameInteractor/GameInteractor.h"

extern "C" {
#include "z64item.h"
#include "z64scene.h"
}

#define DEFAULT_TRIFORCE_PIECES_MAX 15

namespace Rando {

namespace StaticData {

struct RandoStaticCheck {
    RandoCheckId randoCheckId;
    const char* name;
    RandoCheckType randoCheckType;
    SceneId sceneId;
    FlagType flagType;
    s32 flag;
    RandoItemId randoItemId;
};

extern std::map<RandoCheckId, RandoStaticCheck> Checks;
extern std::array<std::string, RC_MAX> CheckNames;

RandoStaticCheck GetCheckFromFlag(FlagType flagType, s32 flag, s16 sceneId = SCENE_MAX);
RandoCheckId GetCheckIdFromName(const char* name);
void PopulateCheckNames();
#ifdef RSBS_SINGLE_EXECUTABLE
// #1754: a name a check had before 2Ship renamed it (835a61a60, upstream PR 1613:
// DINALFOS -> DINOLFOS), so a file written before the rename (a spoiler) loads.
// GetCheckIdFromName also answers these.
struct LegacyCheckName {
    const char* name;
    RandoCheckId randoCheckId;
};
extern const std::array<LegacyCheckName, 1> LegacyCheckNames;
#endif

struct RandoStaticItem {
    RandoItemId randoItemId;
    const char* spoilerName;
    const char* article;
    const char* name;
    RandoItemType randoItemType;
    ItemId itemId;
    GetItemId getItemId;
    GetItemDrawId drawId;
};

extern std::map<RandoItemId, RandoStaticItem> Items;
extern std::map<StartingItemCategory, std::vector<RandoItemId>> StartingItemsMap;
extern std::map<RandoItemId, u8> MaxStartingItemsMap;

RandoItemId GetItemIdFromName(const char* name);
RandoItemId GetItemIdFromVanillaItemId(u32 itemId);
u8 GetIconForZMessage(RandoItemId itemId);
const char* GetIconTexturePath(RandoItemId itemId);
bool ShouldShowGetItemCutscene(RandoItemId itemId);
// #1060: the get-item presentation tier every MM reader consumes (0 never skip,
// 1 junk only, 2 everything but major, 3 always). In the single exe it comes from
// SoH's "Skip Get Item Animations" (SkipGetItemCutsceneTierFromSoh); standalone it
// is MM's own key.
int SkipGetItemCutsceneTier();
#ifdef RSBS_SINGLE_EXECUTABLE
int SkipGetItemCutsceneTierFromSoh(int sohSkipGetItemAnimation);
#endif
// #1060: does a story-cutscene give (SkipGiantsChamber.cpp and the
// StoryCutscenes gives, which queue only outside rando) hold the item overhead?
bool StoryGiveShowsGetItemCutscene();
std::string GetItemName(RandoItemId randoItemId, bool includeArticle = true);
// #1688: Items[randoItemId].name as a player reads it, with no article and no
// " (<junk>)" after RI_JUNK: under its frozen shared rule an added warp song or
// OoT mask ("Minuet of Forest (MM)", "Gerudo Mask (MM)") is named without its tag
// (Combo_SharedItemDisplayName). Never a lookup key: those keep Items[].name.
const char* GetItemDisplayName(RandoItemId randoItemId);
std::string GetTrapMessage();

struct RandoStaticOption {
    RandoOptionId randoOptionId;
    const char* name;
    const char* cvar;
    u32 defaultValue;
};

extern std::map<RandoOptionId, RandoStaticOption> Options;

RandoOptionId GetOptionIdFromName(const char* name);

} // namespace StaticData

} // namespace Rando

#endif // RANDO_STATIC_DATA_H
