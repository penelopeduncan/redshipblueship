/**
 * @file oot_upstream_small_fixes_test.cpp
 * ROM-free, display-free locks for the small Ship of Harkinian fixes ported for #1742, #1747, #1748, #1749 and #1750.
 * Each row is one `extern "C" int OoT_<Row>_RunHeadless(void)` (0 on pass), dispatched from src/common/test_runner.cpp
 * and registered in CMake/SingleExecutable.cmake (label "redship"). The older rows drive the pure decision helper the
 * fix put in the game code. The #1749 rows (OoTMarketSneakScene, OoTSkulltulaTokenCount, OoTArrowCycleMagic,
 * OoTLakeHyliaWaterSpeed) drive the REAL hooks and actor functions with a file-static fake play state whose only
 * fields are the ones each row sets, and set the touched hook registries aside (UsfHooksAside). None needs OTRGlobals
 * or a ROM.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++.
#include <z64.h>

#include <libultraship/bridge.h>
#include "context.h"
#include "soh/ActorDB.h"
#include "soh/ShipInit.hpp"
#include "soh/ShipUtils.h"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/cosmetics/cosmeticsTypes.h"
#include "soh/Enhancements/enhancementTypes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/Enhancements/custom-message/CustomMessageManager.h"
#include "soh/Enhancements/custom-message/CustomMessageTypes.h"
#include "src/overlays/actors/ovl_Fishing/z_fishing.h"
#include "src/overlays/actors/ovl_Bg_Spot06_Objects/z_bg_spot06_objects.h"
#include "src/overlays/actors/ovl_En_Arrow/z_en_arrow.h"

#include <imgui.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>

extern "C" {
#include "macros.h"
#include "variables.h"
extern PlayState* OoT_gPlayState;
}

#define USF_ASSERT(cond, msg)                                             \
    do {                                                                  \
        if (!(cond)) {                                                    \
            printf("[TEST] FAIL: %s (%s:%d)\n", msg, __FILE__, __LINE__); \
            return 1;                                                     \
        }                                                                 \
    } while (0)

namespace {

bool UsfIsSite(const ShipInitEntry& entry, const char* fileName) {
    const std::string file = entry.registeredAt.file_name();
    const std::string want = fileName;
    return file.size() >= want.size() && file.compare(file.size() - want.size(), want.size(), want) == 0 &&
           (file.size() == want.size() || file[file.size() - want.size() - 1] == '/' ||
            file[file.size() - want.size() - 1] == '\\');
}

// How many registrars @p fileName put in ShipInit's map under @p key.
int UsfCountRegistrars(const char* key, const char* fileName) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (UsfIsSite(entry, fileName)) {
            found++;
        }
    }
    return found;
}

// Re-runs @p fileName's registrars under @p key, the way a change of that key does.
void UsfRunRegistrars(const char* key, const char* fileName) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (UsfIsSite(entry, fileName)) {
            entry.initFunc();
        }
    }
}

// Restores an integer CVar the row changed: cleared, never stored, when it read 0 before (gate-config
// contamination); the same rule as OoTDarkLinkFixes.
void UsfRestoreInt(const char* key, int value) {
    if (value != 0) {
        CVarSetInteger(key, value);
    } else {
        CVarClear(key);
    }
}

} // namespace

// ---- OoTSwimVoidRespawnRoom (SoH c93b6188c, #1748) ----

// hook_handlers.cpp, beside swimSpecialRespawnInfo.
u8 Randomizer_SwimVoidRespawnRoom(s16 sceneNum, s32 entranceIndex, const EntranceEntry* setupEntranceList,
                                  u8 currentRoom);

extern "C" int OoT_SwimVoidRespawnRoom_RunHeadless(void) {
    // ENTR_ZORAS_RIVER_3 is a swimSpecialRespawnInfo key (Hyrule Field to Zora's River, in the water).
    const u8 spawn = (u8)gEntranceTable[ENTR_ZORAS_RIVER_3].spawn;
    USF_ASSERT(gEntranceTable[ENTR_ZORAS_RIVER_3].scene == SCENE_ZORAS_RIVER,
               "ENTR_ZORAS_RIVER_3 is not in Zora's River: the row's premise is gone");
    USF_ASSERT(spawn < 8, "ENTR_ZORAS_RIVER_3's spawn does not fit the row's fake entrance list");
    EntranceEntry list[8];
    for (int i = 0; i < 8; i++) {
        list[i].spawn = (u8)i;
        list[i].room = 1;
    }
    list[spawn].room = 0;

    // (a) the entrance's own scene: the respawn takes the entrance's room, not the room Link swam into.
    const u8 sameScene = Randomizer_SwimVoidRespawnRoom(SCENE_ZORAS_RIVER, ENTR_ZORAS_RIVER_3, list, 1);
    printf("[TEST] (a) Zora's River, swam into room 1: respawn room %d\n", sameScene);
    USF_ASSERT(sameScene == 0, "(a): the swim-void respawn kept the current room instead of the entrance's room");

    // (b) another scene: the list belongs to that scene, so the current room stands.
    const u8 otherScene = Randomizer_SwimVoidRespawnRoom(SCENE_HYRULE_FIELD, ENTR_ZORAS_RIVER_3, list, 1);
    USF_ASSERT(otherScene == 1, "(b): a room index was read from another scene's entrance list");

    // (c) no entrance list, or an index out of the table: the current room stands.
    USF_ASSERT(Randomizer_SwimVoidRespawnRoom(SCENE_ZORAS_RIVER, ENTR_ZORAS_RIVER_3, nullptr, 1) == 1,
               "(c): a null entrance list did not keep the current room");
    USF_ASSERT(Randomizer_SwimVoidRespawnRoom(SCENE_ZORAS_RIVER, ENTR_MAX, list, 1) == 1,
               "(c): an out-of-range entrance index did not keep the current room");

    printf("[TEST] oot-swim-void-respawn-room: PASS\n");
    return 0;
}

// ---- OoTItemUnequipBow (SoH 16ee01404, #1747) ----

// games/oot/soh/Enhancements/Items/ItemUnequip.cpp.
bool OoT_ItemUnequip_ShouldUnequip(u16 cursorItem, u16 cursorSlot, u8 equippedItem, u8 equippedSlot);

extern "C" int OoT_ItemUnequipBow_RunHeadless(void) {
    const u16 slot = SLOT_BOW;
    // (a) the fix: the bow under the cursor unequips the bow-with-a-magic-arrow on the pressed button.
    USF_ASSERT(OoT_ItemUnequip_ShouldUnequip(ITEM_BOW, slot, ITEM_BOW_ARROW_FIRE, slot),
               "(a): the bow does not unequip the fire-arrow bow");
    USF_ASSERT(OoT_ItemUnequip_ShouldUnequip(ITEM_BOW, slot, ITEM_BOW_ARROW_ICE, slot),
               "(a): the bow does not unequip the ice-arrow bow");
    USF_ASSERT(OoT_ItemUnequip_ShouldUnequip(ITEM_BOW, slot, ITEM_BOW_ARROW_LIGHT, slot),
               "(a): the bow does not unequip the light-arrow bow");
    // (b) unchanged: the same item, an arrow over its own bow, and a different item.
    USF_ASSERT(OoT_ItemUnequip_ShouldUnequip(ITEM_BOW, slot, ITEM_BOW, slot), "(b): the bow does not unequip itself");
    USF_ASSERT(OoT_ItemUnequip_ShouldUnequip(ITEM_ARROW_FIRE, SLOT_ARROW_FIRE, ITEM_BOW_ARROW_FIRE, slot),
               "(b): fire arrows no longer unequip the fire-arrow bow");
    USF_ASSERT(!OoT_ItemUnequip_ShouldUnequip(ITEM_BOW, slot, ITEM_SLINGSHOT, SLOT_SLINGSHOT),
               "(b): the bow unequips the slingshot");
    USF_ASSERT(!OoT_ItemUnequip_ShouldUnequip(ITEM_ARROW_FIRE, SLOT_ARROW_FIRE, ITEM_BOW_ARROW_ICE, slot),
               "(b): fire arrows unequip the ice-arrow bow");
    // (c) bottles still need the same slot.
    USF_ASSERT(!OoT_ItemUnequip_ShouldUnequip(ITEM_BOTTLE, SLOT_BOTTLE_1, ITEM_BOTTLE, SLOT_BOTTLE_2),
               "(c): a bottle unequips another slot's bottle");

    printf("[TEST] oot-item-unequip-bow: PASS\n");
    return 0;
}

// ---- OoTFishingPrizeThreshold (SoH 172b373fb, #1747) ----

namespace {

const char* const kUsfCustomizeFishingKey = CVAR_ENHANCEMENT("CustomizeFishing");
const char* const kUsfMinWeightAdultKey = CVAR_ENHANCEMENT("MinimumFishWeightAdult");

bool UsfFishingPrize(f32 fishWeight, bool vanilla) {
    VBFishingData fishData = {};
    fishData.fishWeight = fishWeight;
    return GameInteractor_Should(VB_SHOULD_GIVE_VANILLA_FISHING_PRIZE, vanilla, &fishData);
}

int UsfFishingPrizeLegs(void) {
    USF_ASSERT(UsfCountRegistrars(kUsfCustomizeFishingKey, "Fishing.cpp") == 1,
               "Fishing.cpp's prize registrar does not re-run on the CustomizeFishing CVar");
    USF_ASSERT(UsfCountRegistrars("IS_RANDO", "Fishing.cpp") == 2,
               "Fishing.cpp's prize registrar does not re-run when a file loads (IS_RANDO)");

    // A vanilla adult file; the adult minimum set to 7 lbs, a score of sqrt(6.5 / 0.0036), about 42.5.
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    gSaveContext.linkAge = LINK_AGE_ADULT;
    gSaveContext.highScores[HS_FISHING] &= ~HS_FISH_PRIZE_ADULT;
    CVarSetInteger(kUsfMinWeightAdultKey, 7);
    CVarSetInteger(kUsfCustomizeFishingKey, 1);
    UsfRunRegistrars(kUsfCustomizeFishingKey, "Fishing.cpp");

    // (a) a fish over the customised minimum wins, although the vanilla 13 lb threshold said no.
    const bool won = UsfFishingPrize(45.0f, false);
    printf("[TEST] (a) Customize Fishing, adult minimum 7 lbs, fish length 45: prize %d\n", won);
    USF_ASSERT(won, "(a): the customised minimum weight does not give the vanilla prize");
    // (b) a fish under it does not, whatever vanilla said.
    USF_ASSERT(!UsfFishingPrize(40.0f, true), "(b): a fish under the customised minimum won the prize");
    // (c) the prize already won: no second Golden Scale.
    gSaveContext.highScores[HS_FISHING] |= HS_FISH_PRIZE_ADULT;
    USF_ASSERT(!UsfFishingPrize(45.0f, true), "(c): the Golden Scale was given twice");
    gSaveContext.highScores[HS_FISHING] &= ~HS_FISH_PRIZE_ADULT;

    // (d) Customize Fishing off: the hook is gone and the vanilla result passes through.
    CVarClear(kUsfCustomizeFishingKey);
    UsfRunRegistrars(kUsfCustomizeFishingKey, "Fishing.cpp");
    USF_ASSERT(!UsfFishingPrize(45.0f, false) && UsfFishingPrize(40.0f, true),
               "(d): the prize hook stayed armed with Customize Fishing off");

    // (e) a randomizer file: the hook stays off (the randomizer gives its own prize).
    CVarSetInteger(kUsfCustomizeFishingKey, 1);
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    UsfRunRegistrars("IS_RANDO", "Fishing.cpp");
    USF_ASSERT(!UsfFishingPrize(45.0f, false), "(e): the vanilla prize hook armed in a randomizer file");
    return 0;
}

} // namespace

extern "C" int OoT_FishingPrizeThreshold_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    // The GameInteractor dispatch is gated off only under GAME_MM.
    Context_SetCurrentGame(GAME_OOT);
    const int savedCustomize = CVarGetInteger(kUsfCustomizeFishingKey, 0);
    const int savedMinAdult = CVarGetInteger(kUsfMinWeightAdultKey, 0);
    const u8 savedQuest = gSaveContext.ship.quest.id;
    const s32 savedAge = gSaveContext.linkAge;
    const s32 savedFishing = gSaveContext.highScores[HS_FISHING];

    const int rc = UsfFishingPrizeLegs();

    gSaveContext.ship.quest.id = savedQuest;
    gSaveContext.linkAge = savedAge;
    gSaveContext.highScores[HS_FISHING] = savedFishing;
    UsfRestoreInt(kUsfCustomizeFishingKey, savedCustomize);
    UsfRestoreInt(kUsfMinWeightAdultKey, savedMinAdult);
    UsfRunRegistrars("IS_RANDO", "Fishing.cpp");
    Context_SetCurrentGame(prevGame);

    if (rc == 0) {
        printf("[TEST] oot-fishing-prize-threshold: PASS\n");
    }
    return rc;
}

// ---- OoTSaveEditorSwordRange (SoH 490e13616, #1746) ----

// games/oot/soh/Enhancements/debugger/debugSaveEditor.cpp.
bool OoT_SaveEditor_IsSwordItem(u32 id);

extern "C" int OoT_SaveEditorSwordRange_RunHeadless(void) {
    // (a) the four swords the B-button selector offers (including the broken Giant's Knife, ITEM_SWORD_KNIFE, #1986)
    // plus 490e13616's trade-quest broken Goron's Sword (ITEM_SWORD_BROKEN); the old range matched none of them.
    USF_ASSERT(OoT_SaveEditor_IsSwordItem(ITEM_SWORD_KOKIRI), "(a): the Kokiri Sword is not a sword");
    USF_ASSERT(OoT_SaveEditor_IsSwordItem(ITEM_SWORD_MASTER), "(a): the Master Sword is not a sword");
    USF_ASSERT(OoT_SaveEditor_IsSwordItem(ITEM_SWORD_BGS), "(a): Biggoron's Sword is not a sword");
    USF_ASSERT(OoT_SaveEditor_IsSwordItem(ITEM_SWORD_BROKEN), "(a): the broken Goron's Sword is not a sword");
    USF_ASSERT(OoT_SaveEditor_IsSwordItem(ITEM_SWORD_KNIFE), "(a): the broken Giant's Knife is not a sword");
    // (b) neighbours that are not.
    USF_ASSERT(!OoT_SaveEditor_IsSwordItem(ITEM_SHIELD_DEKU), "(b): the Deku Shield is a sword");
    USF_ASSERT(!OoT_SaveEditor_IsSwordItem(ITEM_SCALE_GOLDEN), "(b): the Golden Scale is a sword");
    USF_ASSERT(!OoT_SaveEditor_IsSwordItem(ITEM_WALLET_ADULT), "(b): the Adult's Wallet is a sword");
    USF_ASSERT(!OoT_SaveEditor_IsSwordItem(ITEM_PRESCRIPTION), "(b): the Prescription is a sword");
    USF_ASSERT(!OoT_SaveEditor_IsSwordItem(ITEM_NONE), "(b): ITEM_NONE is a sword");

    printf("[TEST] oot-save-editor-sword-range: PASS\n");
    return 0;
}

// ---- OoTTitleCardCvars (SoH 8b3d91506, #1750) ----

extern "C" void OoT_TitleCard_ResolvePos(TitleCardContext* titleCtx, s16* posX, s16* posY); // z_actor.c
void OoT_CosmeticsEditor_ApplyMarginAll(bool SetActivated);                                 // CosmeticsEditor.cpp

namespace {

// CosmeticsEditor.cpp's MarginCvarList: every element the All margins buttons write.
const char* const kUsfMarginElements[] = {
    CVAR_COSMETIC("HUD.Hearts"),        CVAR_COSMETIC("HUD.HeartsCount"),    CVAR_COSMETIC("HUD.MagicBar"),
    CVAR_COSMETIC("HUD.VisualSoA"),     CVAR_COSMETIC("HUD.BButton"),        CVAR_COSMETIC("HUD.AButton"),
    CVAR_COSMETIC("HUD.StartButton"),   CVAR_COSMETIC("HUD.CUpButton"),      CVAR_COSMETIC("HUD.CDownButton"),
    CVAR_COSMETIC("HUD.CLeftButton"),   CVAR_COSMETIC("HUD.CRightButton"),   CVAR_COSMETIC("HUD.Dpad"),
    CVAR_COSMETIC("HUD.Minimap"),       CVAR_COSMETIC("HUD.SmallKey"),       CVAR_COSMETIC("HUD.Rupees"),
    CVAR_COSMETIC("HUD.Carrots"),       CVAR_COSMETIC("HUD.Timers"),         CVAR_COSMETIC("HUD.ArcheryScore"),
    CVAR_COSMETIC("HUD.TitleCard.Map"), CVAR_COSMETIC("HUD.TitleCard.Boss"), CVAR_COSMETIC("HUD.IGT"),
};
constexpr int kUsfMarginElementCount = sizeof(kUsfMarginElements) / sizeof(kUsfMarginElements[0]);
const char* const kUsfTitleCardSuffixes[] = { ".PosType", ".PosX", ".PosY", ".UseMargins" };

std::string UsfKey(const char* element, const char* suffix) {
    return std::string(element).append(suffix);
}

int UsfGet(const char* element, const char* suffix) {
    return CVarGetInteger(UsfKey(element, suffix).c_str(), 0);
}

void UsfSet(const char* element, const char* suffix, int value) {
    CVarSetInteger(UsfKey(element, suffix).c_str(), value);
}

int UsfTitleCardLegs(void) {
    const char* const map = CVAR_COSMETIC("HUD.TitleCard.Map");
    const char* const boss = CVAR_COSMETIC("HUD.TitleCard.Boss");
    for (int i = 0; i < kUsfMarginElementCount; i++) {
        CVarClear(UsfKey(kUsfMarginElements[i], ".PosType").c_str());
        CVarClear(UsfKey(kUsfMarginElements[i], ".UseMargins").c_str());
    }

    TitleCardContext titleCtx = {};
    titleCtx.x = 160;
    titleCtx.y = 40;
    s16 x = 0;
    s16 y = 0;

    // (a) original location: the card's own position.
    OoT_TitleCard_ResolvePos(&titleCtx, &x, &y);
    USF_ASSERT(x == 160 && y == 40, "(a): the original-location title card moved");

    // (b) the map card, not anchored, at (77, 33) in the editor's HUD.TitleCard.Map names.
    UsfSet(map, ".PosType", ANCHOR_NONE);
    UsfSet(map, ".PosX", 77);
    UsfSet(map, ".PosY", 33);
    OoT_TitleCard_ResolvePos(&titleCtx, &x, &y);
    printf("[TEST] (b) map card, HUD.TitleCard.Map not anchored at (77, 33): drawn at (%d, %d)\n", x, y);
    USF_ASSERT(x == 77 && y == 33, "(b): the map title card ignores the HUD.TitleCard.Map position settings");

    // (c) the boss card reads the boss names, not the map ones.
    titleCtx.isBossCard = 1;
    OoT_TitleCard_ResolvePos(&titleCtx, &x, &y);
    USF_ASSERT(x == 160 && y == 40, "(c): the boss title card read the map card's settings");
    UsfSet(boss, ".PosType", ANCHOR_NONE);
    UsfSet(boss, ".PosX", 12);
    UsfSet(boss, ".PosY", 21);
    OoT_TitleCard_ResolvePos(&titleCtx, &x, &y);
    USF_ASSERT(x == 12 && y == 21, "(c): the boss title card ignores the HUD.TitleCard.Boss position settings");

    // (d) hidden.
    titleCtx.isBossCard = 0;
    UsfSet(map, ".PosType", HIDDEN);
    OoT_TitleCard_ResolvePos(&titleCtx, &x, &y);
    USF_ASSERT(x == -9999 && y == 33, "(d): the hidden map title card is not moved off screen");

    // (e) All margins on, every element at its original location, Hearts hidden.
    for (int i = 0; i < kUsfMarginElementCount; i++) {
        CVarClear(UsfKey(kUsfMarginElements[i], ".PosType").c_str());
    }
    UsfSet(CVAR_COSMETIC("HUD.Hearts"), ".PosType", HIDDEN);
    OoT_CosmeticsEditor_ApplyMarginAll(true);
    printf("[TEST] (e) All margins on: map card %d, boss card %d, rupees %d, hidden hearts %d\n",
           UsfGet(map, ".UseMargins"), UsfGet(boss, ".UseMargins"), UsfGet(CVAR_COSMETIC("HUD.Rupees"), ".UseMargins"),
           UsfGet(CVAR_COSMETIC("HUD.Hearts"), ".UseMargins"));
    USF_ASSERT(UsfGet(map, ".UseMargins") == 0,
               "(e): All margins on gave margins to the map title card at its unanchored original location");
    USF_ASSERT(UsfGet(boss, ".UseMargins") == 0,
               "(e): All margins on gave margins to the boss title card at its unanchored original location");
    USF_ASSERT(UsfGet(CVAR_COSMETIC("HUD.Rupees"), ".UseMargins") == 1,
               "(e): All margins on did not give margins to the rupee counter");
    USF_ASSERT(UsfGet(CVAR_COSMETIC("HUD.Hearts"), ".UseMargins") == 0,
               "(e): All margins on gave margins to a hidden element");
    // (f) the map card anchored left: margins apply.
    UsfSet(map, ".PosType", ANCHOR_LEFT);
    OoT_CosmeticsEditor_ApplyMarginAll(true);
    USF_ASSERT(UsfGet(map, ".UseMargins") == 1, "(f): All margins on skipped the anchored map title card");
    // (g) All margins off.
    OoT_CosmeticsEditor_ApplyMarginAll(false);
    USF_ASSERT(UsfGet(map, ".UseMargins") == 0 && UsfGet(CVAR_COSMETIC("HUD.Rupees"), ".UseMargins") == 0,
               "(g): All margins off left a margin on");
    return 0;
}

} // namespace

extern "C" int OoT_TitleCardCvars_RunHeadless(void) {
    // Every CVar the row writes: the four title-card settings of both cards, and PosType / UseMargins of every
    // margin element (the title cards' are among them).
    std::string keys[kUsfMarginElementCount * 2 + 4];
    int count = 0;
    for (int i = 0; i < kUsfMarginElementCount; i++) {
        keys[count++] = UsfKey(kUsfMarginElements[i], ".PosType");
        keys[count++] = UsfKey(kUsfMarginElements[i], ".UseMargins");
    }
    const char* const cards[] = { CVAR_COSMETIC("HUD.TitleCard.Map"), CVAR_COSMETIC("HUD.TitleCard.Boss") };
    for (int c = 0; c < 2; c++) {
        for (int s = 1; s <= 2; s++) { // PosX and PosY; PosType and UseMargins are in the element list
            keys[count++] = UsfKey(cards[c], kUsfTitleCardSuffixes[s]);
        }
    }
    int saved[kUsfMarginElementCount * 2 + 4];
    for (int i = 0; i < count; i++) {
        saved[i] = CVarGetInteger(keys[i].c_str(), 0);
    }

    const int rc = UsfTitleCardLegs();

    for (int i = 0; i < count; i++) {
        UsfRestoreInt(keys[i].c_str(), saved[i]);
    }
    if (rc == 0) {
        printf("[TEST] oot-title-card-cvars: PASS\n");
    }
    return rc;
}

// ---- OoTBowBodyCosmetic (SoH 11fd0e0e7, #1750) ----

void OoT_CosmeticsEditor_ApplySideEffectsById(const char* id);            // CosmeticsEditor.cpp
void OoT_CosmeticsEditor_RandomizeColorById(const char* id, bool manual); // CosmeticsEditor.cpp
ImVec4 GetRandomValue(uint64_t* state);                                   // SohGui/UIWidgets.cpp
extern "C" {
extern MtxF* OoT_sCurrentMatrix; // sys_matrix.c; no header declares it
s32 OoT_Player_OverrideLimbDrawGameplayCommon(PlayState* play, s32 limbIndex, Gfx** dList, Vec3f* pos, Vec3s* rot,
                                              void* data); // z_player_lib.c
}

namespace {

// One CVar's state, to put back exactly: cleared when it did not exist, never stored.
struct UsfSavedCvar {
    std::string key;
    bool existed;
    bool isColor;
    Color_RGBA8 color;
    int value;
};

UsfSavedCvar UsfSaveCvar(const std::string& key, bool isColor) {
    UsfSavedCvar saved = {};
    saved.key = key;
    saved.existed = CVarGet(key.c_str()) != nullptr;
    saved.isColor = isColor;
    if (saved.existed) {
        if (isColor) {
            saved.color = CVarGetColor(key.c_str(), Color_RGBA8{ 0, 0, 0, 0 });
        } else {
            saved.value = CVarGetInteger(key.c_str(), 0);
        }
    }
    return saved;
}

void UsfRestoreCvar(const UsfSavedCvar& saved) {
    if (!saved.existed) {
        CVarClear(saved.key.c_str());
    } else if (saved.isColor) {
        CVarSetColor(saved.key.c_str(), saved.color);
    } else {
        CVarSetInteger(saved.key.c_str(), saved.value);
    }
}

bool UsfColorIs(const char* key, u8 r, u8 g, u8 b) {
    const Color_RGBA8 c = CVarGetColor(key, Color_RGBA8{ 0, 0, 0, 0 });
    return c.r == r && c.g == g && c.b == b;
}

void UsfPrintColor(const char* label, const char* key) {
    const Color_RGBA8 c = CVarGetColor(key, Color_RGBA8{ 0, 0, 0, 0 });
    printf("[TEST] %s = (%d, %d, %d)\n", label, c.r, c.g, c.b);
}

int UsfBowBodyLegs(void) {
    const char* const bodyValue = CVAR_COSMETIC("Equipment.BowBody.Value");
    const char* const tipsValue = CVAR_COSMETIC("Equipment.BowTips.Value");
    const char* const handleValue = CVAR_COSMETIC("Equipment.BowHandle.Value");
    CVarClear(CVAR_COSMETIC("AdvancedMode"));
    // The colour picker writes only the option's .Value (UIWidgets' colour edit), so do the same.
    CVarSetColor(bodyValue, Color_RGBA8{ 40, 80, 120, 255 });
    OoT_CosmeticsEditor_ApplySideEffectsById("Equipment.BowBody");
    UsfPrintColor("(a) Bow Body", bodyValue);
    UsfPrintColor("(b) Bow Tips", tipsValue);
    UsfPrintColor("(b) Bow Handle", handleValue);
    // (a) the picked colour stays as picked (the removed line multiplied it by four, saturating it).
    USF_ASSERT(UsfColorIs(bodyValue, 40, 80, 120), "(a): the Bow Body colour is not the colour the player picked");
    // (b) the derived parts follow the picked colour, not a cached copy of the default (140, 90, 10).
    USF_ASSERT(UsfColorIs(tipsValue, 20, 40, 60), "(b): Bow Tips is not half the picked Bow Body colour");
    USF_ASSERT(UsfColorIs(handleValue, 40, 80, 120), "(b): Bow Handle is not the picked Bow Body colour");
    // (c) a copy over 255 saturates, and also reads the picked colour (Level 1 Secondary copies at x2).
    CVarSetColor(CVAR_COSMETIC("SpinAttack.Level1Secondary.Value"), Color_RGBA8{ 200, 100, 10, 255 });
    OoT_CosmeticsEditor_ApplySideEffectsById("SpinAttack.Level1Secondary");
    USF_ASSERT(UsfColorIs(CVAR_COSMETIC("SpinAttack.Level1Primary.Value"), 255, 200, 20),
               "(c): a doubled colour did not saturate at 255, or read a cached colour");
    return 0;
}

// ---- Link Sword Scale (SoH d09cd4ffc, #1749) ----

// A zeroed Player: the left-hand branch of the limb draw reads none of its fields.
Player sUsfLimbPlayer;

// The sword-scale matrix of one left-hand limb draw, from the identity, for an age and a slider value.
bool UsfSwordScaleMatrix(s32 age, f32 scale, MtxF* out) {
    MtxF storage[2] = {};
    MtxF* const prevCurrent = OoT_sCurrentMatrix;
    storage[0].xx = storage[0].yy = storage[0].zz = storage[0].ww = 1.0f;
    OoT_sCurrentMatrix = &storage[0];
    gSaveContext.linkAge = age;
    CVarSetInteger(CVAR_COSMETIC("Link.SwordScale.Changed"), 1);
    CVarSetFloat(CVAR_COSMETIC("Link.SwordScale.Value"), scale);
    Gfx* dList = nullptr;
    Vec3f pos = {};
    Vec3s rot = {};
    const s32 rc =
        OoT_Player_OverrideLimbDrawGameplayCommon(nullptr, PLAYER_LIMB_L_HAND, &dList, &pos, &rot, &sUsfLimbPlayer);
    *out = storage[0];
    OoT_sCurrentMatrix = prevCurrent;
    return rc == 0;
}

bool UsfIsIdentity(const MtxF& m) {
    return m.xx == 1.0f && m.yy == 1.0f && m.zz == 1.0f && m.ww == 1.0f && m.xw == 0.0f && m.yw == 0.0f && m.zw == 0.0f;
}

int UsfSwordScaleLegs(void) {
    CVarClear(CVAR_ENHANCEMENT("EquipmentAlwaysVisible"));
    CVarClear(CVAR_ENHANCEMENT("ScaleAdultEquipmentAsChild"));
    MtxF m;
    // (d) a slider left at 1.0x, adult and child: the sword is not moved (the old code shifted it 320 / 200 units).
    USF_ASSERT(UsfSwordScaleMatrix(LINK_AGE_ADULT, 1.0f, &m), "(d): the limb draw stopped the limb");
    printf("[TEST] (d) adult sword at 1.0x: xw = %.1f\n", m.xw);
    USF_ASSERT(UsfIsIdentity(m), "(d): an adult sword at 1.0x is moved or scaled");
    USF_ASSERT(UsfSwordScaleMatrix(LINK_AGE_CHILD, 1.0f, &m), "(d): the limb draw stopped the limb");
    printf("[TEST] (d) child sword at 1.0x: xw = %.1f\n", m.xw);
    USF_ASSERT(UsfIsIdentity(m), "(d): a child sword at 1.0x is moved or scaled");
    // (e) at 2.0x the sword is scaled and shifted by (scale - 1) units of 320 / 200, not by scale units.
    USF_ASSERT(UsfSwordScaleMatrix(LINK_AGE_ADULT, 2.0f, &m), "(e): the limb draw stopped the limb");
    printf("[TEST] (e) adult sword at 2.0x: xx = %.1f, xw = %.1f\n", m.xx, m.xw);
    USF_ASSERT(m.xx == 2.0f && m.xw == -640.0f, "(e): an adult sword at 2.0x is not scaled 2 and shifted -320 * 2");
    USF_ASSERT(UsfSwordScaleMatrix(LINK_AGE_CHILD, 2.0f, &m), "(e): the limb draw stopped the limb");
    printf("[TEST] (e) child sword at 2.0x: xx = %.1f, xw = %.1f\n", m.xx, m.xw);
    USF_ASSERT(m.xx == 2.0f && m.xw == -400.0f, "(e): a child sword at 2.0x is not scaled 2 and shifted -200 * 2");
    return 0;
}

// ---- Seeded random colours (SoH 8513fd880, #1749) ----

// The colour the seeded mode gives the Kokiri Tunic: its default (30, 105, 27, 255) plus the file's creation time
// seeds a fresh state, and three draws make red, green and blue, as RandomizeColor converts them.
Color_RGBA8 UsfSeededTunicColour(void) {
    uint64_t state = 0;
    ShipUtils::RandInit(30 + 105 + 27 + 255 + static_cast<uint32_t>(gSaveContext.ship.stats.fileCreatedAt), &state);
    Color_RGBA8 c = {};
    c.r = static_cast<uint8_t>((float)ShipUtils::RandomDouble(&state) * 255.0f);
    c.g = static_cast<uint8_t>((float)ShipUtils::RandomDouble(&state) * 255.0f);
    c.b = static_cast<uint8_t>((float)ShipUtils::RandomDouble(&state) * 255.0f);
    return c;
}

int UsfSeededColourLegs(void) {
    const char* const tunic = CVAR_COSMETIC("Link.KokiriTunic.Value");
    CVarClear(CVAR_COSMETIC("AdvancedMode"));
    CVarSetInteger(CVAR_COSMETIC("RandomizeCosmeticsGenModes"), RANDOMIZE_ON_FILE_LOAD_SEEDED);
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    gSaveContext.ship.stats.fileCreatedAt = 1765843200;
    const Color_RGBA8 want = UsfSeededTunicColour();
    // (f) the seeded mode gives the colour the file's seed gives.
    OoT_CosmeticsEditor_RandomizeColorById("Link.KokiriTunic", false);
    UsfPrintColor("(f) seeded Kokiri Tunic", tunic);
    USF_ASSERT(UsfColorIs(tunic, want.r, want.g, want.b), "(f): the seeded Kokiri Tunic is not the file seed's colour");
    // (g) unseeded draws in between (the manual button and a picker's Random) do not move the seeded colour.
    OoT_CosmeticsEditor_RandomizeColorById("Link.KokiriTunic", true);
    (void)GetRandomValue(nullptr);
    OoT_CosmeticsEditor_RandomizeColorById("Link.KokiriTunic", false);
    UsfPrintColor("(g) seeded Kokiri Tunic again", tunic);
    USF_ASSERT(UsfColorIs(tunic, want.r, want.g, want.b), "(g): an unseeded draw moved the seeded colour");
    // (h) the state a caller passes is the only state a seeded draw reads and advances.
    // The unseeded draws above and below advance ShipUtils' device-seeded default state and are not undone: nothing
    // reads that state deterministically, and its init flag is file static, so restoring the state alone could not
    // put it back.
    uint64_t state = 0;
    ShipUtils::RandInit(7, &state);
    const ImVec4 first = GetRandomValue(&state);
    ShipUtils::RandInit(7, &state);
    (void)GetRandomValue(nullptr);
    const ImVec4 again = GetRandomValue(&state);
    USF_ASSERT(first.x == again.x && first.y == again.y && first.z == again.z,
               "(h): the same seed gave two colours with an unseeded draw in between");
    return 0;
}

} // namespace

extern "C" int OoT_BowBodyCosmetic_RunHeadless(void) {
    const char* const options[] = { "Equipment.BowBody", "Equipment.BowTips", "Equipment.BowHandle",
                                    "SpinAttack.Level1Secondary", "SpinAttack.Level1Primary" };
    const std::string prefix = CVAR_COSMETIC("");
    UsfSavedCvar saved[5 * 3 + 1];
    int count = 0;
    for (const char* option : options) {
        saved[count++] = UsfSaveCvar(prefix + option + ".Value", true);
        saved[count++] = UsfSaveCvar(prefix + option + ".Changed", false);
        saved[count++] = UsfSaveCvar(prefix + option + ".Rainbow", false);
    }
    saved[count++] = UsfSaveCvar(CVAR_COSMETIC("AdvancedMode"), false);

    // The sword-scale and seeded-colour legs (#1749) share the row: their keys and save fields go back too.
    const char* const tunicKeys[] = { CVAR_COSMETIC("Link.KokiriTunic.Value"),
                                      CVAR_COSMETIC("Link.KokiriTunic.Changed"),
                                      CVAR_COSMETIC("Link.KokiriTunic.Rainbow") };
    UsfSavedCvar extra[] = {
        UsfSaveCvar(tunicKeys[0], true),
        UsfSaveCvar(tunicKeys[1], false),
        UsfSaveCvar(tunicKeys[2], false),
        UsfSaveCvar(CVAR_COSMETIC("RandomizeCosmeticsGenModes"), false),
        UsfSaveCvar(CVAR_COSMETIC("Link.SwordScale.Changed"), false),
        UsfSaveCvar(CVAR_ENHANCEMENT("EquipmentAlwaysVisible"), false),
        UsfSaveCvar(CVAR_ENHANCEMENT("ScaleAdultEquipmentAsChild"), false),
    };
    const char* const swordValue = CVAR_COSMETIC("Link.SwordScale.Value");
    const bool hadSwordValue = CVarGet(swordValue) != nullptr;
    const float swordValueWas = CVarGetFloat(swordValue, 1.0f);
    const s32 savedAge = gSaveContext.linkAge;
    const u8 savedQuest = gSaveContext.ship.quest.id;
    const auto savedCreatedAt = gSaveContext.ship.stats.fileCreatedAt;

    int rc = UsfBowBodyLegs();
    if (rc == 0) {
        rc = UsfSwordScaleLegs();
    }
    if (rc == 0) {
        rc = UsfSeededColourLegs();
    }

    for (int i = 0; i < count; i++) {
        UsfRestoreCvar(saved[i]);
    }
    for (const UsfSavedCvar& cvar : extra) {
        UsfRestoreCvar(cvar);
    }
    if (hadSwordValue) {
        CVarSetFloat(swordValue, swordValueWas);
    } else {
        CVarClear(swordValue);
    }
    gSaveContext.linkAge = savedAge;
    gSaveContext.ship.quest.id = savedQuest;
    gSaveContext.ship.stats.fileCreatedAt = savedCreatedAt;
    if (rc == 0) {
        printf("[TEST] oot-bow-body-cosmetic: PASS\n");
    }
    return rc;
}

// ---- OoTLakeHyliaMinimap (SoH 847e3cd32, the z_map_exp.c hunk, #1747) ----

extern "C" s32 OoT_Map_LakeHyliaShowsLoweredMap(void); // z_map_exp.c

namespace {

void UsfSetEventChkInf(s32 flag, bool on) {
    if (on) {
        gSaveContext.eventChkInf[flag >> 4] |= (u16)(1 << (flag & 0xF));
    } else {
        gSaveContext.eventChkInf[flag >> 4] &= (u16) ~(1 << (flag & 0xF));
    }
}

int UsfLakeHyliaLegs(void) {
    const u32 waterMedallion = 1u << QUEST_MEDALLION_WATER;
    gSaveContext.linkAge = LINK_AGE_ADULT;
    gSaveContext.inventory.questItems &= ~waterMedallion;

    // A randomizer file: the map follows the raised-water flag, not the blue warp.
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    // (a) blue warp taken, the floor switch lowered the water: the lowered map (the old key gave the raised one).
    UsfSetEventChkInf(EVENTCHKINF_USED_WATER_TEMPLE_BLUE_WARP, true);
    UsfSetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER, false);
    USF_ASSERT(OoT_Map_LakeHyliaShowsLoweredMap(), "(a): the minimap shows raised water after the water was lowered");
    // (b) the water raised without the blue warp flag: the raised map (the old key gave the lowered one).
    UsfSetEventChkInf(EVENTCHKINF_USED_WATER_TEMPLE_BLUE_WARP, false);
    UsfSetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER, true);
    USF_ASSERT(!OoT_Map_LakeHyliaShowsLoweredMap(), "(b): the minimap shows lowered water while the water is raised");

    // A vanilla file: unchanged, the Water Medallion decides.
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    UsfSetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER, false);
    USF_ASSERT(OoT_Map_LakeHyliaShowsLoweredMap(),
               "(c): vanilla adult without the Water Medallion lost the lowered map");
    gSaveContext.inventory.questItems |= waterMedallion;
    USF_ASSERT(!OoT_Map_LakeHyliaShowsLoweredMap(),
               "(c): vanilla adult with the Water Medallion shows the lowered map");

    // (d) child: always the raised map.
    gSaveContext.linkAge = LINK_AGE_CHILD;
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    USF_ASSERT(!OoT_Map_LakeHyliaShowsLoweredMap(), "(d): child Link sees the lowered map");
    return 0;
}

} // namespace

extern "C" int OoT_LakeHyliaMinimap_RunHeadless(void) {
    const u8 savedQuest = gSaveContext.ship.quest.id;
    const s32 savedAge = gSaveContext.linkAge;
    const u32 savedQuestItems = gSaveContext.inventory.questItems;
    u16 savedEventChkInf[14];
    static_assert(sizeof(savedEventChkInf) == sizeof(gSaveContext.eventChkInf), "eventChkInf changed size");
    memcpy(savedEventChkInf, gSaveContext.eventChkInf, sizeof(savedEventChkInf));

    const int rc = UsfLakeHyliaLegs();

    gSaveContext.ship.quest.id = savedQuest;
    gSaveContext.linkAge = savedAge;
    gSaveContext.inventory.questItems = savedQuestItems;
    memcpy(gSaveContext.eventChkInf, savedEventChkInf, sizeof(savedEventChkInf));
    if (rc == 0) {
        printf("[TEST] oot-lake-hylia-minimap: PASS\n");
    }
    return rc;
}

// ---- OoTHoverFishing (SoH a089fa60b, #1747) ----

namespace {

const char* const kUsfHoverFishingKey = CVAR_ENHANCEMENT("HoverFishing");

int UsfHoverFishingLegs(void) {
    USF_ASSERT(UsfCountRegistrars(kUsfHoverFishingKey, "Fishing.cpp") == 1,
               "Fishing.cpp's Hover Fishing registrar does not re-run on the HoverFishing CVar");

    // (a) option off: both behaviours are vanilla (every cast check runs, Link stops).
    CVarClear(kUsfHoverFishingKey);
    UsfRunRegistrars(kUsfHoverFishingKey, "Fishing.cpp");
    Vec3f rodCheckPos = { 0.0f, 50.0f, 0.0f };
    USF_ASSERT(GameInteractor_Should(VB_NOT_CAST_FISHING, true, &rodCheckPos),
               "(a): a refused cast was allowed with Hover Fishing off");
    USF_ASSERT(!GameInteractor_Should(VB_NOT_CAST_FISHING, false, &rodCheckPos),
               "(a): an allowed cast was refused with Hover Fishing off");
    USF_ASSERT(GameInteractor_Should(VB_FISHING_ZERO_XZ, true),
               "(a): the cast kept Link's speed with Hover Fishing off");

    // (b) option on: the cast keeps Link's momentum, as on NTSC 1.0. The cast check itself is not driven here: it
    // reads OoT_gPlayState->colCtx, which a ROM-free process does not have.
    CVarSetInteger(kUsfHoverFishingKey, 1);
    UsfRunRegistrars(kUsfHoverFishingKey, "Fishing.cpp");
    USF_ASSERT(!GameInteractor_Should(VB_FISHING_ZERO_XZ, true), "(b): the Hover Fishing cast still stops Link");

    // (c) option off again: the hooks are gone.
    CVarClear(kUsfHoverFishingKey);
    UsfRunRegistrars(kUsfHoverFishingKey, "Fishing.cpp");
    USF_ASSERT(GameInteractor_Should(VB_FISHING_ZERO_XZ, true), "(c): a Hover Fishing hook stayed registered");
    return 0;
}

} // namespace

extern "C" int OoT_HoverFishing_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    // The GameInteractor dispatch is gated off only under GAME_MM.
    Context_SetCurrentGame(GAME_OOT);
    const int saved = CVarGetInteger(kUsfHoverFishingKey, 0);

    const int rc = UsfHoverFishingLegs();

    UsfRestoreInt(kUsfHoverFishingKey, saved);
    UsfRunRegistrars(kUsfHoverFishingKey, "Fishing.cpp");
    Context_SetCurrentGame(prevGame);
    if (rc == 0) {
        printf("[TEST] oot-hover-fishing: PASS\n");
    }
    return rc;
}

// ---- OoTGuMtxIdent (SoH c642e8c4d, the gu_pc.c hunks, #1732) ----

namespace {

int UsfGuMtxIdentLegs(void) {
    // (a) guMtxIdent writes a fixed-point identity matrix (without GBI_FLOATS, Mtx is MtxS with int[4][4] words;
    // main's guMtxIdentF(m->m) wrote 0x3F800000 float bits into m.m[0][0]).
    Mtx m;
    memset(&m, 0xCD, sizeof(m));
    guMtxIdent(&m);
    static const uint32_t kWantIdent[4][4] = {
        { 0x00010000u, 0x00000000u, 0x00000001u, 0x00000000u },
        { 0x00000000u, 0x00010000u, 0x00000000u, 0x00000001u },
        { 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u },
        { 0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u },
    };
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            USF_ASSERT(static_cast<uint32_t>(m.m[r][c]) == kWantIdent[r][c],
                       "(a): guMtxIdent did not produce the fixed-point identity matrix");
        }
    }

    // (b) guMtxL2F of that matrix gives exactly 1.0f on the diagonal and 0.0f everywhere else.
    float out[4][4];
    memset(out, 0xCD, sizeof(out));
    guMtxL2F(out, &m);
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            const float want = (r == c) ? 1.0f : 0.0f;
            USF_ASSERT(out[r][c] == want, "(b): guMtxL2F of guMtxIdent matrix was not the float identity");
        }
    }

    // (c) Lock on guMtxF2L / guMtxL2F conversion (the cast hunk's loop): negative and fractional values round-trip
    // with exact S15.16 bit layout.
    float in[4][4];
    memset(in, 0, sizeof(in));
    in[0][0] = -1.5f;
    in[0][1] = 0.25f;
    memset(&m, 0xCD, sizeof(m));
    guMtxF2L(in, &m);
    USF_ASSERT(static_cast<uint32_t>(m.m[0][0]) == 0xFFFE0000u,
               "(c): guMtxF2L integer word m.m[0][0] mismatch for -1.5f / 0.25f");
    USF_ASSERT(static_cast<uint32_t>(m.m[2][0]) == 0x80004000u,
               "(c): guMtxF2L fractional word m.m[2][0] mismatch for -1.5f / 0.25f");
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if ((r == 0 || r == 2) && c == 0) {
                continue;
            }
            USF_ASSERT(static_cast<uint32_t>(m.m[r][c]) == 0u,
                       "(c): guMtxF2L left non-zero words outside the populated pair");
        }
    }
    memset(out, 0xCD, sizeof(out));
    guMtxL2F(out, &m);
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            float want = 0.0f;
            if (r == 0 && c == 0) {
                want = -1.5f;
            } else if (r == 0 && c == 1) {
                want = 0.25f;
            }
            USF_ASSERT(out[r][c] == want, "(c): guMtxL2F did not round-trip -1.5f / 0.25f");
        }
    }
    return 0;
}

} // namespace

extern "C" int OoT_GuMtxIdent_RunHeadless(void) {
    const int rc = UsfGuMtxIdentLegs();
    if (rc == 0) {
        printf("[TEST] oot-gu-mtx-ident: PASS\n");
    }
    return rc;
}

// ---- #1749 rows: a hook registry set aside, and the fake play state they share ----

namespace {

/**
 * A hook type's registry and unregister queues set aside for a scope. On exit the hooks the scope registered join the
 * set-aside registry and the ids it queued for removal join the set-aside queues: the state an in-place re-run of the
 * same registrars leaves, so the COND_* statics name live hooks afterwards and the replaced ones go at their next
 * dispatch. The scope's registrars use only the general and ID buckets; the pointer and filter buckets are put back
 * as they were. All four unregister queues are set aside too: a dispatch inside the scope drains every queue it
 * reaches (ExecuteHooksForFilter clears hooksForFilter), so a live queue would lose its pending removals against the
 * empty set-aside buckets and the hooks they name would come back live.
 */
template <typename H> struct UsfHooksAside {
    using Hooks = GameInteractor::RegisteredGameHooks<H>;
    using Queue = GameInteractor::HooksToUnregister<H>;
    decltype(Hooks::functions) functions;
    decltype(Hooks::functionsForID) forId;
    decltype(Hooks::functionsForPtr) forPtr;
    decltype(Hooks::functionsForFilter) filters;
    decltype(Queue::hooks) queue;
    decltype(Queue::hooksForID) queueForId;
    decltype(Queue::hooksForPtr) queueForPtr;
    decltype(Queue::hooksForFilter) queueForFilter;
    UsfHooksAside() {
        Swap();
    }
    ~UsfHooksAside() {
        for (auto& hook : Hooks::functions) {
            functions[hook.first] = std::move(hook.second);
        }
        for (auto& bucket : Hooks::functionsForID) {
            for (auto& hook : bucket.second) {
                forId[bucket.first][hook.first] = std::move(hook.second);
            }
        }
        for (const HOOK_ID id : Queue::hooks) {
            queue.push_back(id);
        }
        for (const HOOK_ID id : Queue::hooksForID) {
            queueForId.push_back(id);
        }
        for (const HOOK_ID id : Queue::hooksForPtr) {
            queueForPtr.push_back(id);
        }
        for (const HOOK_ID id : Queue::hooksForFilter) {
            queueForFilter.push_back(id);
        }
        Swap();
    }
    void Swap() {
        functions.swap(Hooks::functions);
        forId.swap(Hooks::functionsForID);
        forPtr.swap(Hooks::functionsForPtr);
        filters.swap(Hooks::functionsForFilter);
        queue.swap(Queue::hooks);
        queueForId.swap(Queue::hooksForID);
        queueForPtr.swap(Queue::hooksForPtr);
        queueForFilter.swap(Queue::hooksForFilter);
    }
};

// File-static: PlayState and Player are large. Only the fields a row sets are read.
PlayState sUsfPlay;
Player sUsfPlayer;

/** Opens @p textId through the REAL OnOpenText dispatch; true when the vanilla text table is still to be used. */
bool UsfOpenText(u16 textId) {
    uint16_t id = textId;
    bool loadFromMessageTable = true;
    GameInteractor_ExecuteOnOpenText(&id, &loadFromMessageTable);
    return loadFromMessageTable;
}

std::string UsfMessageText() {
    return std::string(sUsfPlay.msgCtx.font.msgBuf, static_cast<size_t>(sUsfPlay.msgCtx.msgLength));
}

} // namespace

// ---- OoTMarketSneakScene (SoH 5494a81eb, upstream PR 6440, #1749) ----

namespace {

const char* const kUsfMarketSneakKey = CVAR_ENHANCEMENT("MarketSneak");

int UsfMarketSneakLegs(void) {
    USF_ASSERT(UsfCountRegistrars(kUsfMarketSneakKey, "MarketSneak.cpp") == 1,
               "MarketSneak.cpp's registrar does not re-run on the MarketSneak CVar");
    gSaveContext.language = LANGUAGE_ENG;
    CVarSetInteger(kUsfMarketSneakKey, 1);
    UsfRunRegistrars(kUsfMarketSneakKey, "MarketSneak.cpp");
    OoT_gPlayState = &sUsfPlay;

    // (a) Kakariko's entrance guard at night opens 0x7003 too (z_en_heishi4.c): his own text stays.
    sUsfPlay.sceneNum = SCENE_KAKARIKO_VILLAGE;
    sUsfPlay.msgCtx.msgLength = 0;
    const bool kakariko = UsfOpenText(TEXT_MARKET_GUARD_NIGHT);
    printf("[TEST] (a) Market Sneak on, 0x7003 in Kakariko Village: vanilla text %d, custom length %d\n", kakariko,
           (int)sUsfPlay.msgCtx.msgLength);
    USF_ASSERT(kakariko && sUsfPlay.msgCtx.msgLength == 0,
               "(a): Market Sneak replaced a night guard's text outside Market Entrance");

    // (b) Market Entrance at night: the walk offer.
    sUsfPlay.sceneNum = SCENE_MARKET_ENTRANCE_NIGHT;
    USF_ASSERT(!UsfOpenText(TEXT_MARKET_GUARD_NIGHT), "(b): Market Sneak no longer offers the walk at Market Entrance");
    USF_ASSERT(UsfMessageText().find("walk") != std::string::npos,
               "(b): the Market Entrance guard's text is not the walk offer");

    // (c) no play state: the text is left alone (and nothing dereferences the null play state).
    OoT_gPlayState = nullptr;
    USF_ASSERT(UsfOpenText(TEXT_MARKET_GUARD_NIGHT), "(c): Market Sneak replaced a text with no play state");
    OoT_gPlayState = &sUsfPlay;

    // (d) the option off: the hook is gone, Market Entrance included.
    CVarClear(kUsfMarketSneakKey);
    UsfRunRegistrars(kUsfMarketSneakKey, "MarketSneak.cpp");
    USF_ASSERT(UsfOpenText(TEXT_MARKET_GUARD_NIGHT),
               "(d): the Market Sneak text hook stayed armed with the option off");
    return 0;
}

} // namespace

extern "C" int OoT_MarketSneakScene_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    // The GameInteractor dispatch is gated off only under GAME_MM.
    Context_SetCurrentGame(GAME_OOT);
    const int savedOption = CVarGetInteger(kUsfMarketSneakKey, 0);
    const u8 savedLanguage = gSaveContext.language;
    PlayState* const prevPlay = OoT_gPlayState;
    int rc = 0;
    {
        UsfHooksAside<GameInteractor::OnOpenText> aside;
        rc = UsfMarketSneakLegs();
        UsfRestoreInt(kUsfMarketSneakKey, savedOption);
        UsfRunRegistrars(kUsfMarketSneakKey, "MarketSneak.cpp");
    }
    OoT_gPlayState = prevPlay;
    gSaveContext.language = savedLanguage;
    Context_SetCurrentGame(prevGame);
    if (rc == 0) {
        printf("[TEST] oot-market-sneak-scene: PASS\n");
    }
    return rc;
}

// ---- OoTSkulltulaTokenCount (SoH 37db03481, upstream PR 6567, #1749) ----

namespace {

const char* const kUsfGsCountKey = CVAR_ENHANCEMENT("InjectItemCounts.GoldSkulltula");
const char* const kUsfGsFreezeKey = CVAR_ENHANCEMENT("SkulltulaFreeze");

/**
 * The word after the count in the injected Gold Skulltula text: the count digit, the colour reset ReplaceColors
 * writes for "%w" (CustomMessage::COLOR of white), one separator (a space, or a line break if AutoFormat wrapped
 * there), then the letters of the word. "" when the count is not found.
 */
std::string UsfWordAfterCount(const std::string& text, char digit) {
    const std::string white = CustomMessage::COLOR(std::string(1, '\0'));
    const size_t at = text.find(std::string(1, digit) + white);
    if (at == std::string::npos) {
        return std::string();
    }
    size_t w = at + 1 + white.size() + 1;
    std::string word;
    while (w < text.size() && ((text[w] >= 'a' && text[w] <= 'z') || (text[w] >= 'A' && text[w] <= 'Z'))) {
        word.push_back(text[w]);
        w++;
    }
    return word;
}

std::string UsfTokenWord(s16 tokens, u8 language, char digit) {
    gSaveContext.inventory.gsTokens = tokens;
    gSaveContext.language = language;
    sUsfPlay.msgCtx.msgLength = 0;
    if (UsfOpenText(TEXT_GS_NO_FREEZE)) {
        return "<not replaced>";
    }
    return UsfWordAfterCount(UsfMessageText(), digit);
}

int UsfTokenCountLegs(void) {
    USF_ASSERT(UsfCountRegistrars(kUsfGsCountKey, "InjectItemCounts.cpp") == 1,
               "InjectItemCounts.cpp's Gold Skulltula registrar does not re-run on its CVar");
    // A vanilla file: IS_RANDO is false, so the count reads no randomizer context.
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    CVarClear(kUsfGsFreezeKey);
    CVarSetInteger(kUsfGsCountKey, 1);
    UsfRunRegistrars(kUsfGsCountKey, "InjectItemCounts.cpp");
    OoT_gPlayState = &sUsfPlay;

    // (a) one token: singular.
    const std::string one = UsfTokenWord(1, LANGUAGE_ENG, '1');
    printf("[TEST] (a) one Gold Skulltula token: \"1 %s\"\n", one.c_str());
    USF_ASSERT(one == "token", "(a): one Gold Skulltula token does not read \"1 token\"");
    // (b) two tokens: plural.
    const std::string two = UsfTokenWord(2, LANGUAGE_ENG, '2');
    printf("[TEST] (b) two Gold Skulltula tokens: \"2 %s\"\n", two.c_str());
    USF_ASSERT(two == "tokens", "(b): two Gold Skulltula tokens do not read \"2 tokens\"");
    // (c) French: the same pair.
    USF_ASSERT(UsfTokenWord(1, LANGUAGE_FRA, '1') == "symbole", "(c): one token does not read \"1 symbole\" in French");
    USF_ASSERT(UsfTokenWord(2, LANGUAGE_FRA, '2') == "symboles",
               "(c): two tokens do not read \"2 symboles\" in French");
    // (d) the option off: the vanilla text.
    CVarClear(kUsfGsCountKey);
    UsfRunRegistrars(kUsfGsCountKey, "InjectItemCounts.cpp");
    USF_ASSERT(UsfOpenText(TEXT_GS_NO_FREEZE), "(d): the Gold Skulltula count hook stayed armed with the option off");
    return 0;
}

} // namespace

extern "C" int OoT_SkulltulaTokenCount_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    // The GameInteractor dispatch is gated off only under GAME_MM.
    Context_SetCurrentGame(GAME_OOT);
    const int savedCount = CVarGetInteger(kUsfGsCountKey, 0);
    const int savedFreeze = CVarGetInteger(kUsfGsFreezeKey, 0);
    const u8 savedLanguage = gSaveContext.language;
    const u8 savedQuest = gSaveContext.ship.quest.id;
    const s16 savedTokens = gSaveContext.inventory.gsTokens;
    PlayState* const prevPlay = OoT_gPlayState;
    int rc = 0;
    {
        UsfHooksAside<GameInteractor::OnOpenText> aside;
        rc = UsfTokenCountLegs();
        UsfRestoreInt(kUsfGsCountKey, savedCount);
        UsfRestoreInt(kUsfGsFreezeKey, savedFreeze);
        UsfRunRegistrars(kUsfGsCountKey, "InjectItemCounts.cpp");
    }
    OoT_gPlayState = prevPlay;
    gSaveContext.language = savedLanguage;
    gSaveContext.ship.quest.id = savedQuest;
    gSaveContext.inventory.gsTokens = savedTokens;
    Context_SetCurrentGame(prevGame);
    if (rc == 0) {
        printf("[TEST] oot-skulltula-token-count: PASS\n");
    }
    return rc;
}

// ---- OoTArrowCycleMagic (SoH 25eb09180, 3be7eff02, 38e12a33c; upstream PRs 6490, 6532, 6686; #1749) ----

// games/oot/soh/Enhancements/Items/ArrowCycle.cpp, RSBS test seams over the file's own decisions.
extern "C" int OoT_ArrowCycle_TestCanCycle(void);
extern "C" int OoT_ArrowCycle_TestNextArrowType(int currentItemAction);

namespace {

const char* const kUsfArrowCycleKey = CVAR_ENHANCEMENT("BowArrowCycle");
const char* const kUsfTimelessKey = CVAR_CHEAT("TimelessEquipment");

/** VB_PLAYER_ARROW_MAGIC_CONSUMPTION for a fire arrow; @p arrowType comes back as the arrow the player will nock. */
bool UsfArrowMagicShould(int32_t* arrowType) {
    *arrowType = ARROW_FIRE;
    return GameInteractor_Should(VB_PLAYER_ARROW_MAGIC_CONSUMPTION, true, &sUsfPlayer, (int32_t)0, arrowType);
}

int UsfArrowCycleLegs(void) {
    USF_ASSERT(UsfCountRegistrars(kUsfArrowCycleKey, "ArrowCycle.cpp") == 1,
               "ArrowCycle.cpp's registrar does not re-run on the BowArrowCycle CVar");
    // Adult Link on foot in Hyrule Field with the bow and all three magic arrows.
    OoT_gPlayState = &sUsfPlay;
    sUsfPlay.actorCtx.actorLists[ACTORCAT_PLAYER].head = &sUsfPlayer.actor;
    sUsfPlay.sceneNum = SCENE_HYRULE_FIELD;
    gSaveContext.linkAge = LINK_AGE_ADULT;
    gSaveContext.minigameState = 0;
    INV_CONTENT(ITEM_BOW) = ITEM_BOW;
    INV_CONTENT(ITEM_ARROW_FIRE) = ITEM_ARROW_FIRE;
    INV_CONTENT(ITEM_ARROW_ICE) = ITEM_ARROW_ICE;
    INV_CONTENT(ITEM_ARROW_LIGHT) = ITEM_ARROW_LIGHT;
    CVarClear(kUsfTimelessKey);

    // (a) who may cycle (25eb09180, 38e12a33c).
    USF_ASSERT(OoT_ArrowCycle_TestCanCycle() == 1, "(a): adult Link with magic arrows cannot cycle in Hyrule Field");
    gSaveContext.linkAge = LINK_AGE_CHILD;
    USF_ASSERT(OoT_ArrowCycle_TestCanCycle() == 0, "(a): child Link can cycle arrows");
    CVarSetInteger(kUsfTimelessKey, 1);
    USF_ASSERT(OoT_ArrowCycle_TestCanCycle() == 1, "(a): child Link with Timeless Equipment cannot cycle arrows");
    CVarClear(kUsfTimelessKey);
    gSaveContext.linkAge = LINK_AGE_ADULT;
    sUsfPlay.sceneNum = SCENE_SHOOTING_GALLERY;
    USF_ASSERT(OoT_ArrowCycle_TestCanCycle() == 0, "(a): arrows cycle in the Shooting Gallery");
    sUsfPlay.sceneNum = SCENE_HYRULE_FIELD;
    gSaveContext.minigameState = 1;
    USF_ASSERT(OoT_ArrowCycle_TestCanCycle() == 0, "(a): arrows cycle during a minigame");
    gSaveContext.minigameState = 0;

    // (b) the next arrow skips magic arrows the magic cannot pay for (3be7eff02): fire and ice cost 4, light 8.
    gSaveContext.magic = 0;
    const int fromBowNoMagic = OoT_ArrowCycle_TestNextArrowType(PLAYER_IA_BOW);
    printf("[TEST] (b) magic 0, bow: next item action %d (bow %d, fire %d)\n", fromBowNoMagic, PLAYER_IA_BOW,
           PLAYER_IA_BOW_FIRE);
    USF_ASSERT(fromBowNoMagic == PLAYER_IA_BOW, "(b): with no magic the cycle offers fire arrows");
    gSaveContext.magic = 4;
    USF_ASSERT(OoT_ArrowCycle_TestNextArrowType(PLAYER_IA_BOW) == PLAYER_IA_BOW_FIRE,
               "(b): with 4 magic the cycle skips fire arrows");
    USF_ASSERT(OoT_ArrowCycle_TestNextArrowType(PLAYER_IA_BOW_ICE) == PLAYER_IA_BOW,
               "(b): with 4 magic the cycle offers light arrows (cost 8)");
    gSaveContext.magic = 8;
    USF_ASSERT(OoT_ArrowCycle_TestNextArrowType(PLAYER_IA_BOW_ICE) == PLAYER_IA_BOW_LIGHT,
               "(b): with 8 magic the cycle skips light arrows");

    // (c) the draw with Arrow Cycle on (25eb09180): short of magic the vanilla consumption stays on, so the shot falls
    // back to a normal arrow; with enough magic nothing is spent at the draw.
    CVarSetInteger(kUsfArrowCycleKey, 1);
    UsfRunRegistrars(kUsfArrowCycleKey, "ArrowCycle.cpp");
    int32_t arrowType = ARROW_FIRE;
    gSaveContext.magic = 0;
    const bool shortShould = UsfArrowMagicShould(&arrowType);
    printf("[TEST] (c) Arrow Cycle on, magic 0, fire arrow: consume %d, arrow type %d (normal %d)\n", shortShould,
           (int)arrowType, ARROW_NORMAL);
    USF_ASSERT(shortShould && arrowType == ARROW_NORMAL,
               "(c): short of magic, the draw skipped the vanilla consumption check");
    gSaveContext.magic = 4;
    USF_ASSERT(!UsfArrowMagicShould(&arrowType) && arrowType == ARROW_FIRE,
               "(c): with enough magic, the draw spent magic or dropped the fire arrow");

    // (d) the option off: vanilla consumption.
    CVarClear(kUsfArrowCycleKey);
    UsfRunRegistrars(kUsfArrowCycleKey, "ArrowCycle.cpp");
    USF_ASSERT(UsfArrowMagicShould(&arrowType), "(d): the Arrow Cycle draw hook stayed armed with the option off");
    return 0;
}

} // namespace

extern "C" int OoT_ArrowCycleMagic_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    // The GameInteractor dispatch is gated off only under GAME_MM.
    Context_SetCurrentGame(GAME_OOT);
    const int savedOption = CVarGetInteger(kUsfArrowCycleKey, 0);
    const int savedTimeless = CVarGetInteger(kUsfTimelessKey, 0);
    const s32 savedAge = gSaveContext.linkAge;
    const u16 savedMinigame = gSaveContext.minigameState;
    const s8 savedMagic = gSaveContext.magic;
    u8 savedItems[sizeof(gSaveContext.inventory.items)];
    memcpy(savedItems, gSaveContext.inventory.items, sizeof(savedItems));
    PlayState* const prevPlay = OoT_gPlayState;
    int rc = 0;
    {
        UsfHooksAside<GameInteractor::OnVanillaBehavior> aside;
        rc = UsfArrowCycleLegs();
        UsfRestoreInt(kUsfArrowCycleKey, savedOption);
        UsfRunRegistrars(kUsfArrowCycleKey, "ArrowCycle.cpp");
    }
    UsfRestoreInt(kUsfTimelessKey, savedTimeless);
    OoT_gPlayState = prevPlay;
    sUsfPlay.actorCtx.actorLists[ACTORCAT_PLAYER].head = nullptr;
    gSaveContext.linkAge = savedAge;
    gSaveContext.minigameState = savedMinigame;
    gSaveContext.magic = savedMagic;
    memcpy(gSaveContext.inventory.items, savedItems, sizeof(savedItems));
    Context_SetCurrentGame(prevGame);
    if (rc == 0) {
        printf("[TEST] oot-arrow-cycle-magic: PASS\n");
    }
    return rc;
}

// ---- OoTLakeHyliaWaterSpeed (SoH 7b7b799fa, upstream PR 6492, #1749) ----

// z_bg_spot06_objects.c: the water plane's rise and lower action functions. Since SoH 847e3cd32 (upstream PR 6884,
// #1747) the water switch has its own pair, WaterControl_Lower and _Raise; the cutscene keeps CutsceneRise.
extern "C" void BgSpot06Objects_WaterPlaneCutsceneRise(BgSpot06Objects* thisx, PlayState* play);
extern "C" void BgSpot06Objects_WaterControl_Lower(BgSpot06Objects* thisx, PlayState* play);
extern "C" void BgSpot06Objects_WaterControl_Raise(BgSpot06Objects* thisx, PlayState* play);

namespace {

BgSpot06Objects sUsfWaterPlane;
CollisionHeader sUsfLakeColHeader;
WaterBox sUsfLakeWaterBoxes[4];

/** Frames @p func runs from @p startLevel until it hands the plane to another action (5000 at most). */
int UsfWaterFrames(BgSpot06ObjectsActionFunc func, f32 startLevel) {
    memset(&sUsfWaterPlane, 0, sizeof(sUsfWaterPlane));
    memset(sUsfLakeWaterBoxes, 0, sizeof(sUsfLakeWaterBoxes));
    sUsfLakeColHeader.waterBoxes = sUsfLakeWaterBoxes;
    sUsfPlay.colCtx.colHeader = &sUsfLakeColHeader;
    sUsfWaterPlane.lakeHyliaWaterLevel = startLevel;
    sUsfWaterPlane.actionFunc = func;
    int frames = 0;
    while (sUsfWaterPlane.actionFunc == func && frames < 5000) {
        func(&sUsfWaterPlane, &sUsfPlay);
        frames++;
    }
    return frames;
}

int UsfWaterSpeedLegs(void) {
    // A randomizer file: the adult water switch's lower and rise (z_bg_spot06_objects.c, the WaterControl pair that
    // LakeHyliaWaterControl.cpp assigns; the switch hook sets and clears the raised flag itself).
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    const int lower = UsfWaterFrames(BgSpot06Objects_WaterControl_Lower, 0.0f);
    const f32 lowered = sUsfWaterPlane.lakeHyliaWaterLevel;
    const int rise = UsfWaterFrames(BgSpot06Objects_WaterControl_Raise, -681.0f);
    const bool raisedAfter = sUsfWaterPlane.lakeHyliaWaterLevel == 0.0f;
    // The cutscene after the Water Temple, in the same randomizer file, sets the flag before the water moves
    // (z_demo.c; BgSpot06Objects_WaterPlaneCutsceneWait starts the rise on it).
    UsfSetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER, true);
    const int cutsceneRise = UsfWaterFrames(BgSpot06Objects_WaterPlaneCutsceneRise, -681.0f);
    // A vanilla file: only that cutscene raises the water.
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    const int vanillaRise = UsfWaterFrames(BgSpot06Objects_WaterPlaneCutsceneRise, -681.0f);
    printf("[TEST] Lake Hylia water plane frames: randomizer lower %d (level %.1f), randomizer rise %d, randomizer "
           "cutscene rise %d, vanilla rise %d (about 690 each before SoH 7b7b799fa)\n",
           lower, (double)lowered, rise, cutsceneRise, vanillaRise);
    // (a) and (b): about 100 frames now (a 10-unit step until the last 100 units, then the smoothing tail).
    USF_ASSERT(lower >= 50 && lower <= 200, "(a): the randomizer switch does not lower the water about 10x faster");
    USF_ASSERT(lowered <= -681.0f, "(a): the lowered water stopped short of -681");
    USF_ASSERT(rise >= 50 && rise <= 200, "(b): the randomizer switch does not raise the water about 10x faster");
    USF_ASSERT(raisedAfter, "(b): the raised water did not settle at the raised level");
    // (c) vanilla: unchanged, about 690 frames.
    USF_ASSERT(vanillaRise >= 500 && vanillaRise < 5000, "(c): the vanilla Lake Hylia water rise changed pace");
    // (d) the cutscene in a randomizer file: the vanilla pace too (SoH 847e3cd32).
    USF_ASSERT(cutsceneRise == vanillaRise, "(d): the randomizer sped up the cutscene after the Water Temple");
    return 0;
}

} // namespace

extern "C" int OoT_LakeHyliaWaterSpeed_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    Context_SetCurrentGame(GAME_OOT);
    const u8 savedQuest = gSaveContext.ship.quest.id;
    u16 savedEventChkInf[14];
    static_assert(sizeof(savedEventChkInf) == sizeof(gSaveContext.eventChkInf), "eventChkInf changed size");
    memcpy(savedEventChkInf, gSaveContext.eventChkInf, sizeof(savedEventChkInf));
    int rc = 0;
    {
        // The legs set and clear EVENTCHKINF_RAISED_LAKE_HYLIA_WATER, which dispatches the flag hooks: set the
        // production ones aside, they may read a live play state this row does not have.
        UsfHooksAside<GameInteractor::OnFlagSet> flagSet;
        UsfHooksAside<GameInteractor::OnFlagUnset> flagUnset;
        rc = UsfWaterSpeedLegs();
    }
    sUsfPlay.colCtx.colHeader = nullptr;
    gSaveContext.ship.quest.id = savedQuest;
    memcpy(gSaveContext.eventChkInf, savedEventChkInf, sizeof(savedEventChkInf));
    Context_SetCurrentGame(prevGame);
    if (rc == 0) {
        printf("[TEST] oot-lake-hylia-water-speed: PASS\n");
    }
    return rc;
}

// ---- OoTLakeHyliaWaterControl (SoH 8bc72638c, upstream PR 6568, and 847e3cd32, upstream PR 6884, #1747) ----
//
// LakeHyliaWaterControl.cpp, registered under IS_RANDO, replaces the inline switch of z_bg_spot06_objects.c. The legs
// drive its REAL hooks through the GameInteractor dispatch on file-static fake actors and sUsfPlay:
//   (a) the file registers one registrar under IS_RANDO;
//   (b) both switches drive the same flag: standing on either presses both, and switch flag 0x3E sets the water
//       plane lowering or rising once per change, clears or sets EVENTCHKINF_RAISED_LAKE_HYLIA_WATER with it, and
//       swaps the minimap to the drained or the full lake (847e3cd32);
//   (c) the key item (the Water Temple lock) follows the water while it floats, and only then; child Link moves
//       nothing;
//   (d) no switch works before the blue warp: the visit's spawn leaves switch flag 0x3E clear whatever the raised
//       flag says, and the frozen rusty switch loses its ice-block bit; after the blue warp the spawn rebuilds the
//       switch flag from the raised flag; child Link and other scenes spawn nothing; the strip that runs in play is
//       the one SpawnSwitches calls after its spawns (OoT_LakeHyliaWaterControl_StripSpawnedIceBits), because the
//       upstream OnActorInit strip runs inside OoT_Actor_Spawn, before the switch pointers are stored: the leg drives
//       both on seeded switches;
//   (e) a vanilla file: no hook, nothing moves;
//   (f) a departure (OoT_RetireAbandonedSession, which a cross-game switch runs instead of Play_Destroy) forgets the
//       switches and the lock as OnPlayDestroy does, so the next session never writes through them, and the lake the
//       restored save says is lowered comes back lowered with its switch down, with no water moving.
// The spawn legs run the REAL OoT_Actor_Spawn calls of SpawnSwitches, which return NULL before allocating anything:
// sUsfPlay has no object bank and gMapLoading is set (with Randomized Enemies off), the path an actor whose object is
// missing takes during a map load. The switch flag, the last switch state and the save are what the legs read.
// Leg (f) runs the REAL OoT_RetireAbandonedSession, as oot-remote-bombchu's (d) does, so that the call to this file's
// retire is locked: it also resets ActorDB entries with clients, drops ObjectExtension entries and retires Remote
// Bombchu's control (none of which exist in a plain --test run), and those are not restored.

// LakeHyliaWaterControl.cpp: seed and read the switches, the lock and the last switch state.
extern "C" void OoT_LakeHyliaWaterControl_SetStateForTest(Actor* switchMain, Actor* switchIsland, Actor* lock,
                                                          u8 prevFlagState);
extern "C" u8 OoT_LakeHyliaWaterControl_StateForTest(Actor** switchMain, Actor** switchIsland, Actor** lock);
extern "C" void OoT_LakeHyliaWaterControl_StripSpawnedIceBits(void);
// GameExports_SingleExe.cpp: what OoT_Game_Suspend runs for the Play a departure abandons.
extern "C" void OoT_RetireAbandonedSession(void);
// z_actor.c: set while the scene's own actors spawn; with it, an actor whose object is not loaded is not spawned.
extern "C" int gMapLoading;
// z_bg_spot06_objects.c: the lock's action functions.
extern "C" void BgSpot06Objects_LockFloat(BgSpot06Objects* thisx, PlayState* play);
extern "C" void BgSpot06Objects_LockWait(BgSpot06Objects* thisx, PlayState* play);

namespace {

const char* const kUsfLakeFile = "LakeHyliaWaterControl.cpp";
const char* const kUsfRandomizedEnemiesKey = CVAR_ENHANCEMENT("RandomizedEnemies");
// map_grand_static.h's names of the full and the drained Lake Hylia minimap.
const char* const kUsfLakeMapFull = "__OTR__textures/map_grand_static/gLakeHyliaMinimapTex";
const char* const kUsfLakeMapDrained = "__OTR__textures/map_grand_static/gDrainedLakeHyliaMinimapTex";
// What SpawnSwitches never writes to the last switch state: "the spawn did not run".
const u8 kUsfLakeNoSpawn = 7;
// Map_Init's minimap segment: the switch hook writes the texture through it.
char* sUsfLakeMapSegment[2];
const u32 kUsfLakeSwitchBit = 1u << (0x3E - 0x20); // switch flag 0x3E lives in the temporary switch word

DynaPolyActor sUsfLakeSwitchMain;
DynaPolyActor sUsfLakeSwitchIsland;
BgSpot06Objects sUsfLakePlane;
BgSpot06Objects sUsfLakeLock;

/** A water-plane action the hooks never assign: what "untouched" looks like. */
void UsfLakePlaneIdle(BgSpot06Objects* thisx, PlayState* play) {
    (void)thisx;
    (void)play;
}

/** An adult randomizer visit to Lake Hylia with nothing pressed and the file's state forgotten. */
void UsfLakeReset(void) {
    memset(&sUsfLakeSwitchMain, 0, sizeof(sUsfLakeSwitchMain));
    memset(&sUsfLakeSwitchIsland, 0, sizeof(sUsfLakeSwitchIsland));
    memset(&sUsfLakePlane, 0, sizeof(sUsfLakePlane));
    memset(&sUsfLakeLock, 0, sizeof(sUsfLakeLock));
    sUsfLakeSwitchMain.actor.id = ACTOR_OBJ_SWITCH;
    sUsfLakeSwitchIsland.actor.id = ACTOR_OBJ_SWITCH;
    sUsfLakePlane.dyna.actor.id = ACTOR_BG_SPOT06_OBJECTS;
    sUsfLakePlane.dyna.actor.params = 2; // LHO_WATER_PLANE
    sUsfLakePlane.actionFunc = UsfLakePlaneIdle;
    sUsfLakeLock.dyna.actor.id = ACTOR_BG_SPOT06_OBJECTS;
    sUsfLakeLock.dyna.actor.params = 1; // LHO_WATER_TEMPLE_ENTRANCE_LOCK
    sUsfLakeLock.actionFunc = BgSpot06Objects_LockWait;
    sUsfPlay.sceneNum = SCENE_LAKE_HYLIA;
    sUsfPlay.actorCtx.flags.tempSwch = 0;
    sUsfPlay.interfaceCtx.mapSegment = sUsfLakeMapSegment;
    sUsfPlay.interfaceCtx.mapSegmentName[0] = nullptr;
    gSaveContext.linkAge = LINK_AGE_ADULT;
    OoT_LakeHyliaWaterControl_SetStateForTest(nullptr, nullptr, nullptr, 0);
}

bool UsfLakeRaised(void) {
    return OoT_Flags_GetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER) != 0;
}

bool UsfLakeMapIs(const char* name) {
    const char* shown = sUsfPlay.interfaceCtx.mapSegmentName[0];
    return shown != nullptr && strcmp(shown, name) == 0;
}

/**
 * One visit's spawn (the OnSceneSpawnActors dispatch) in @p scene as @p age, with the blue warp and the raised flag
 * as given and nothing pressed. Returns the last switch state SpawnSwitches left (kUsfLakeNoSpawn if it did not run).
 */
u8 UsfLakeSpawn(s16 scene, s32 age, bool blueWarp, bool raised) {
    UsfLakeReset();
    sUsfPlay.sceneNum = scene;
    gSaveContext.linkAge = age;
    UsfSetEventChkInf(EVENTCHKINF_USED_WATER_TEMPLE_BLUE_WARP, blueWarp);
    UsfSetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER, raised);
    OoT_LakeHyliaWaterControl_SetStateForTest(nullptr, nullptr, nullptr, kUsfLakeNoSpawn);
    const int prevMapLoading = gMapLoading;
    gMapLoading = 1;
    GameInteractor_ExecuteOnSceneSpawnActors();
    gMapLoading = prevMapLoading;
    Actor* switchMain = nullptr;
    Actor* switchIsland = nullptr;
    Actor* lock = nullptr;
    return OoT_LakeHyliaWaterControl_StateForTest(&switchMain, &switchIsland, &lock);
}

bool UsfLakeSwitchOn(void) {
    return (sUsfPlay.actorCtx.flags.tempSwch & kUsfLakeSwitchBit) != 0;
}

void UsfLakeSetSwitch(bool on) {
    if (on) {
        sUsfPlay.actorCtx.flags.tempSwch |= kUsfLakeSwitchBit;
    } else {
        sUsfPlay.actorCtx.flags.tempSwch &= ~kUsfLakeSwitchBit;
    }
}

/** One frame of the water plane: its OnActorUpdate dispatch. */
void UsfLakePlaneFrame(void) {
    GameInteractor_ExecuteOnActorUpdate(&sUsfLakePlane);
}

/** The switch-sync hook with the player on top of @p pressed (the other switch untouched). */
bool UsfLakeSyncPresses(DynaPolyActor* pressed, DynaPolyActor* other) {
    UsfLakeReset();
    OoT_LakeHyliaWaterControl_SetStateForTest(&sUsfLakeSwitchMain.actor, &sUsfLakeSwitchIsland.actor, nullptr, 0);
    pressed->interactFlags = DYNA_INTERACT_PLAYER_ON_TOP;
    GameInteractor_ExecuteOnPlayerUpdate();
    return (other->interactFlags & DYNA_INTERACT_PLAYER_ON_TOP) != 0;
}

int UsfLakeVanillaLegs(void) {
    // (e) a vanilla file: the registrar leaves every hook off.
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    UsfRunRegistrars("IS_RANDO", kUsfLakeFile);
    USF_ASSERT(!UsfLakeSyncPresses(&sUsfLakeSwitchIsland, &sUsfLakeSwitchMain),
               "(e): a vanilla file synchronises the switches");
    OoT_LakeHyliaWaterControl_SetStateForTest(nullptr, nullptr, &sUsfLakeLock.dyna.actor, 0);
    sUsfLakeLock.actionFunc = BgSpot06Objects_LockFloat;
    sUsfLakePlane.lakeHyliaWaterLevel = -340.0f;
    UsfLakeSetSwitch(true);
    UsfLakePlaneFrame();
    USF_ASSERT(sUsfLakePlane.actionFunc == UsfLakePlaneIdle && sUsfLakeLock.dyna.actor.home.pos.y == 0.0f,
               "(e): a vanilla file's water plane follows the switch or moves the lock");
    sUsfLakeSwitchMain.actor.params = 0x3E81;
    OoT_LakeHyliaWaterControl_SetStateForTest(&sUsfLakeSwitchMain.actor, nullptr, nullptr, 0);
    GameInteractor_ExecuteOnActorInit(&sUsfLakeSwitchMain);
    USF_ASSERT(sUsfLakeSwitchMain.actor.params == 0x3E81, "(e): a vanilla file changes an Obj_Switch's params");
    return 0;
}

int UsfLakeWaterControlLegs(void) {
    // (a) one registrar, re-run whenever a file loads.
    USF_ASSERT(UsfCountRegistrars("IS_RANDO", kUsfLakeFile) == 1,
               "(a): LakeHyliaWaterControl.cpp registers no registrar under IS_RANDO");
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    UsfRunRegistrars("IS_RANDO", kUsfLakeFile);
    OoT_gPlayState = &sUsfPlay;

    // (b) standing on either switch presses both.
    USF_ASSERT(UsfLakeSyncPresses(&sUsfLakeSwitchIsland, &sUsfLakeSwitchMain),
               "(b): standing on the fishing-island switch does not press the main switch");
    USF_ASSERT(UsfLakeSyncPresses(&sUsfLakeSwitchMain, &sUsfLakeSwitchIsland),
               "(b): standing on the main switch does not press the fishing-island switch");
    UsfLakeReset();
    OoT_LakeHyliaWaterControl_SetStateForTest(&sUsfLakeSwitchMain.actor, &sUsfLakeSwitchIsland.actor, nullptr, 0);
    sUsfLakeSwitchIsland.interactFlags = DYNA_INTERACT_ACTOR_ON_TOP;
    GameInteractor_ExecuteOnPlayerUpdate();
    USF_ASSERT(sUsfLakeSwitchMain.interactFlags == 0, "(b): an actor on one switch pressed the other");
    sUsfLakeSwitchIsland.interactFlags = DYNA_INTERACT_PLAYER_ON_TOP;
    sUsfPlay.sceneNum = SCENE_ZORAS_DOMAIN;
    GameInteractor_ExecuteOnPlayerUpdate();
    USF_ASSERT(sUsfLakeSwitchMain.interactFlags == 0, "(b): the switches are synchronised outside Lake Hylia");

    // (b) switch flag 0x3E, which both switches carry, lowers and raises the water, once per change.
    UsfLakeReset();
    UsfSetEventChkInf(EVENTCHKINF_USED_WATER_TEMPLE_BLUE_WARP, true);
    UsfSetEventChkInf(EVENTCHKINF_RAISED_LAKE_HYLIA_WATER, true);
    UsfLakeSetSwitch(true);
    UsfLakePlaneFrame();
    const bool lowering = sUsfLakePlane.actionFunc == BgSpot06Objects_WaterControl_Lower;
    const bool loweredFlag = !UsfLakeRaised();
    const bool drainedMap = UsfLakeMapIs(kUsfLakeMapDrained);
    sUsfLakePlane.actionFunc = UsfLakePlaneIdle;
    UsfLakePlaneFrame();
    const bool lowerOnce = sUsfLakePlane.actionFunc == UsfLakePlaneIdle;
    UsfLakeSetSwitch(false);
    UsfLakePlaneFrame();
    const bool rising = sUsfLakePlane.actionFunc == BgSpot06Objects_WaterControl_Raise;
    const bool raisedFlag = UsfLakeRaised();
    const bool fullMap = UsfLakeMapIs(kUsfLakeMapFull);
    printf("[TEST] (b) switch flag 0x3E on: lowering %d (once %d), raised flag clear %d, drained map %d; off: rising "
           "%d, raised flag set %d, full map %d\n",
           lowering, lowerOnce, loweredFlag, drainedMap, rising, raisedFlag, fullMap);
    USF_ASSERT(lowering && lowerOnce, "(b): pressing a switch does not lower the water, or restarts it every frame");
    USF_ASSERT(loweredFlag, "(b): lowering the water keeps EVENTCHKINF_RAISED_LAKE_HYLIA_WATER set");
    USF_ASSERT(drainedMap, "(b): lowering the water keeps the full lake's minimap");
    USF_ASSERT(rising, "(b): releasing the switch flag does not raise the water");
    USF_ASSERT(raisedFlag, "(b): raising the water leaves EVENTCHKINF_RAISED_LAKE_HYLIA_WATER clear");
    USF_ASSERT(fullMap, "(b): raising the water keeps the drained lake's minimap");

    // (c) the lock: tracked on its Init, it follows the water while it floats.
    UsfLakeReset();
    GameInteractor_ExecuteOnActorInit(&sUsfLakeLock);
    Actor* switchMain = nullptr;
    Actor* switchIsland = nullptr;
    Actor* lock = nullptr;
    (void)OoT_LakeHyliaWaterControl_StateForTest(&switchMain, &switchIsland, &lock);
    USF_ASSERT(lock == &sUsfLakeLock.dyna.actor, "(c): the Water Temple lock's Init does not track the lock");
    sUsfLakeLock.actionFunc = BgSpot06Objects_LockFloat;
    sUsfLakePlane.lakeHyliaWaterLevel = -340.0f;
    UsfLakePlaneFrame();
    printf("[TEST] (c) water level -340: floating lock home y %.1f\n", (double)sUsfLakeLock.dyna.actor.home.pos.y);
    USF_ASSERT(sUsfLakeLock.dyna.actor.home.pos.y == -1653.0f, "(c): the floating lock does not follow the water");
    sUsfLakeLock.actionFunc = BgSpot06Objects_LockWait;
    sUsfLakeLock.dyna.actor.home.pos.y = 5.0f;
    UsfLakePlaneFrame();
    USF_ASSERT(sUsfLakeLock.dyna.actor.home.pos.y == 5.0f, "(c): a lock still under water was moved");
    // Child Link: the hook leaves the plane and the lock alone, a changed switch flag included.
    sUsfLakeLock.actionFunc = BgSpot06Objects_LockFloat;
    gSaveContext.linkAge = LINK_AGE_CHILD;
    UsfLakeSetSwitch(true);
    UsfLakePlaneFrame();
    USF_ASSERT(sUsfLakeLock.dyna.actor.home.pos.y == 5.0f && sUsfLakePlane.actionFunc == UsfLakePlaneIdle,
               "(c): child Link's Lake Hylia water follows the switch");

    // (d) before the blue warp the switches are frozen rusty ones (0x3E81): the ice-block bit goes, so melting the ice
    // does not press them; an Obj_Switch that is not one of the two keeps its params.
    UsfLakeReset();
    sUsfLakeSwitchMain.actor.params = 0x3E81;
    sUsfLakeSwitchIsland.actor.params = 0x3E81;
    OoT_LakeHyliaWaterControl_SetStateForTest(&sUsfLakeSwitchMain.actor, nullptr, nullptr, 0);
    GameInteractor_ExecuteOnActorInit(&sUsfLakeSwitchMain);
    GameInteractor_ExecuteOnActorInit(&sUsfLakeSwitchIsland);
    USF_ASSERT(sUsfLakeSwitchMain.actor.params == 0x3E01, "(d): the frozen rusty switch keeps its ice-block bit");
    USF_ASSERT(sUsfLakeSwitchIsland.actor.params == 0x3E81, "(d): another Obj_Switch lost its ice-block bit");
    // The strip SpawnSwitches runs after its spawns, the one that acts in play: both switches lose the bit, and a
    // switch that did not spawn is skipped.
    sUsfLakeSwitchMain.actor.params = 0x3E81;
    sUsfLakeSwitchIsland.actor.params = 0x3E81;
    OoT_LakeHyliaWaterControl_SetStateForTest(&sUsfLakeSwitchMain.actor, &sUsfLakeSwitchIsland.actor, nullptr, 0);
    OoT_LakeHyliaWaterControl_StripSpawnedIceBits();
    printf("[TEST] (d) after the spawn strip: main params 0x%04X, island params 0x%04X\n",
           (unsigned)(u16)sUsfLakeSwitchMain.actor.params, (unsigned)(u16)sUsfLakeSwitchIsland.actor.params);
    USF_ASSERT(sUsfLakeSwitchMain.actor.params == 0x3E01,
               "(d): the spawn strip leaves the main frozen rusty switch its ice-block bit");
    USF_ASSERT(sUsfLakeSwitchIsland.actor.params == 0x3E01,
               "(d): the spawn strip leaves the fishing-island frozen rusty switch its ice-block bit");
    sUsfLakeSwitchMain.actor.params = 0x3E81;
    OoT_LakeHyliaWaterControl_SetStateForTest(&sUsfLakeSwitchMain.actor, nullptr, nullptr, 0);
    OoT_LakeHyliaWaterControl_StripSpawnedIceBits();
    USF_ASSERT(sUsfLakeSwitchMain.actor.params == 0x3E01, "(d): the spawn strip stops at a switch that did not spawn");
    // Before the blue warp the water is low and the raised flag clear, yet the spawn presses nothing.
    u8 spawned = UsfLakeSpawn(SCENE_LAKE_HYLIA, LINK_AGE_ADULT, false, false);
    const bool beforeWarpPressed = UsfLakeSwitchOn();
    UsfLakePlaneFrame();
    printf("[TEST] (d) before the blue warp: last switch state %d, switch flag %d, plane moved %d\n", (int)spawned,
           beforeWarpPressed, sUsfLakePlane.actionFunc != UsfLakePlaneIdle);
    USF_ASSERT(spawned == 0 && !beforeWarpPressed, "(d): a switch is down in Lake Hylia before the blue warp");
    USF_ASSERT(sUsfLakePlane.actionFunc == UsfLakePlaneIdle && !UsfLakeRaised(),
               "(d): the water moved before the blue warp");
    // After it, the spawn rebuilds switch flag 0x3E (pressed) from the raised flag: lowered -> pressed, raised -> not.
    spawned = UsfLakeSpawn(SCENE_LAKE_HYLIA, LINK_AGE_ADULT, true, false);
    USF_ASSERT(spawned == 1 && UsfLakeSwitchOn(),
               "(d): a lake lowered after the blue warp spawns its switch unpressed");
    spawned = UsfLakeSpawn(SCENE_LAKE_HYLIA, LINK_AGE_ADULT, true, true);
    USF_ASSERT(spawned == 0 && !UsfLakeSwitchOn(), "(d): a raised lake spawns its switch pressed");
    // Child Link and other scenes: no spawn.
    spawned = UsfLakeSpawn(SCENE_LAKE_HYLIA, LINK_AGE_CHILD, true, false);
    USF_ASSERT(spawned == kUsfLakeNoSpawn && !UsfLakeSwitchOn(), "(d): child Link's Lake Hylia spawns the switches");
    spawned = UsfLakeSpawn(SCENE_ZORAS_DOMAIN, LINK_AGE_ADULT, true, false);
    USF_ASSERT(spawned == kUsfLakeNoSpawn && !UsfLakeSwitchOn(), "(d): the switches spawn outside Lake Hylia");

    // (f) a departure forgets the switches and the lock, as OnPlayDestroy does on a scene change.
    UsfLakeReset();
    OoT_LakeHyliaWaterControl_SetStateForTest(&sUsfLakeSwitchMain.actor, &sUsfLakeSwitchIsland.actor,
                                              &sUsfLakeLock.dyna.actor, 1);
    GameInteractor_ExecuteOnPlayDestroy();
    u8 prev = OoT_LakeHyliaWaterControl_StateForTest(&switchMain, &switchIsland, &lock);
    USF_ASSERT(switchMain == nullptr && switchIsland == nullptr && lock == nullptr && prev == 0,
               "(f): OnPlayDestroy does not forget the switches and the lock");
    OoT_LakeHyliaWaterControl_SetStateForTest(&sUsfLakeSwitchMain.actor, &sUsfLakeSwitchIsland.actor,
                                              &sUsfLakeLock.dyna.actor, 1);
    OoT_gPlayState = nullptr;
    OoT_RetireAbandonedSession();
    OoT_gPlayState = &sUsfPlay;
    prev = OoT_LakeHyliaWaterControl_StateForTest(&switchMain, &switchIsland, &lock);
    printf("[TEST] (f) after the departure's retire: main %p island %p lock %p last switch state %d\n",
           (void*)switchMain, (void*)switchIsland, (void*)lock, (int)prev);
    USF_ASSERT(switchMain == nullptr && switchIsland == nullptr && lock == nullptr && prev == 0,
               "(f): a departure keeps the abandoned session's switches and lock");
    // The next session's child visit to Lake Hylia writes through nothing.
    gSaveContext.linkAge = LINK_AGE_CHILD;
    sUsfLakeSwitchIsland.interactFlags = DYNA_INTERACT_PLAYER_ON_TOP;
    GameInteractor_ExecuteOnPlayerUpdate();
    USF_ASSERT(sUsfLakeSwitchMain.interactFlags == 0, "(f): the next session wrote through an abandoned switch");
    // The restored save says lowered (the switch's write, which the departure froze as it was): the next adult visit
    // spawns the switch pressed again and moves no water.
    spawned = UsfLakeSpawn(SCENE_LAKE_HYLIA, LINK_AGE_ADULT, true, false);
    UsfLakePlaneFrame();
    printf("[TEST] (f) restored lowered lake: last switch state %d, switch flag %d, plane moved %d, raised flag %d\n",
           (int)spawned, UsfLakeSwitchOn(), sUsfLakePlane.actionFunc != UsfLakePlaneIdle, UsfLakeRaised());
    USF_ASSERT(spawned == 1 && UsfLakeSwitchOn(), "(f): the restored lowered lake spawns its switch unpressed");
    USF_ASSERT(sUsfLakePlane.actionFunc == UsfLakePlaneIdle && !UsfLakeRaised() &&
                   sUsfPlay.interfaceCtx.mapSegmentName[0] == nullptr,
               "(f): the restored lowered lake moved its water or its minimap on the first frame");

    return UsfLakeVanillaLegs();
}

} // namespace

extern "C" int OoT_LakeHyliaWaterControl_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    // The GameInteractor dispatch is gated off only under GAME_MM.
    Context_SetCurrentGame(GAME_OOT);
    const u8 savedQuest = gSaveContext.ship.quest.id;
    const s32 savedAge = gSaveContext.linkAge;
    u16 savedEventChkInf[14];
    static_assert(sizeof(savedEventChkInf) == sizeof(gSaveContext.eventChkInf), "eventChkInf changed size");
    memcpy(savedEventChkInf, gSaveContext.eventChkInf, sizeof(savedEventChkInf));
    PlayState* const prevPlay = OoT_gPlayState;
    const s16 savedScene = sUsfPlay.sceneNum;
    const u32 savedTempSwch = sUsfPlay.actorCtx.flags.tempSwch;
    char** const savedMapSegment = sUsfPlay.interfaceCtx.mapSegment;
    char* const savedMapName = sUsfPlay.interfaceCtx.mapSegmentName[0];
    const int savedRandomizedEnemies = CVarGetInteger(kUsfRandomizedEnemiesKey, 0);
    GameInfo* const savedGameInfo = gGameInfo;
    static GameInfo sUsfLakeGameInfo;
    // OoT_Actor_Spawn reads HREG(20) through gGameInfo and looks the actor up in the ActorDB (pure data).
    memset(&sUsfLakeGameInfo, 0, sizeof(sUsfLakeGameInfo));
    gGameInfo = &sUsfLakeGameInfo;
    const bool ownsActorDB = ActorDB::Instance == nullptr;
    if (ownsActorDB) {
        ActorDB::Instance = new ActorDB();
    }
    // With Randomized Enemies on, a missing object no longer stops a spawn during a map load.
    CVarClear(kUsfRandomizedEnemiesKey);
    Actor* savedMain = nullptr;
    Actor* savedIsland = nullptr;
    Actor* savedLock = nullptr;
    const u8 savedPrev = OoT_LakeHyliaWaterControl_StateForTest(&savedMain, &savedIsland, &savedLock);
    int rc = 0;
    {
        // Only this file's hooks run: the dispatches below would reach any other registrar's hook of the same kind.
        UsfHooksAside<GameInteractor::OnSceneSpawnActors> spawnAside;
        UsfHooksAside<GameInteractor::OnActorInit> initAside;
        UsfHooksAside<GameInteractor::OnActorUpdate> updateAside;
        UsfHooksAside<GameInteractor::OnPlayerUpdate> playerAside;
        UsfHooksAside<GameInteractor::OnPlayDestroy> destroyAside;
        UsfHooksAside<GameInteractor::OnSceneFlagSet> sceneFlagSetAside;
        UsfHooksAside<GameInteractor::OnSceneFlagUnset> sceneFlagUnsetAside;
        UsfHooksAside<GameInteractor::OnFlagSet> flagSetAside;
        UsfHooksAside<GameInteractor::OnFlagUnset> flagUnsetAside;
        rc = UsfLakeWaterControlLegs();
        gSaveContext.ship.quest.id = savedQuest;
        UsfRunRegistrars("IS_RANDO", kUsfLakeFile);
    }
    OoT_LakeHyliaWaterControl_SetStateForTest(savedMain, savedIsland, savedLock, savedPrev);
    sUsfPlay.sceneNum = savedScene;
    sUsfPlay.actorCtx.flags.tempSwch = savedTempSwch;
    sUsfPlay.interfaceCtx.mapSegment = savedMapSegment;
    sUsfPlay.interfaceCtx.mapSegmentName[0] = savedMapName;
    UsfRestoreInt(kUsfRandomizedEnemiesKey, savedRandomizedEnemies);
    if (ownsActorDB) {
        delete ActorDB::Instance;
        ActorDB::Instance = nullptr;
    }
    gGameInfo = savedGameInfo;
    OoT_gPlayState = prevPlay;
    gSaveContext.linkAge = savedAge;
    memcpy(gSaveContext.eventChkInf, savedEventChkInf, sizeof(savedEventChkInf));
    Context_SetCurrentGame(prevGame);
    if (rc == 0) {
        printf("[TEST] oot-lake-hylia-water-control: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
