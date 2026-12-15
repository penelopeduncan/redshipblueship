/**
 * @file mm_transformation_mask_hints_test.cpp
 * ROM-free, display-free lock for the Transformation Mask Hints option
 * (2Ship 3091256aa, upstream PR 1699) ported for #1754 / #1853.
 * CTest label "redship", row MMTransformationMaskHints in
 * CMake/SingleExecutable.cmake (beside MMHintOptions1754), dispatch
 * "mm-transformation-mask-hints" in src/common/test_runner.cpp.
 *
 * LEGS:
 *   1. Descriptor: RO_HINTS_TRANSFORMATIONS is a LIVE checkbox under Hints,
 *      default 0, labelled "Transformation Mask Hints".
 *   2. Rando::HintSources::Listed over an authored rando image: false for all
 *      three sources (RSBS_MM_HINT_SRC_TRANSFORM_DEKU/GORON/ZORA) with the
 *      option at 0, true at 1.
 *   3. One placement (Deku): after clearing RI_MASK_DEKU across the check
 *      table, placing it on one MM check with an area resolves to FIXED with
 *      that check and its Combo_Area_OfCheck, text starting "%g Butler's Son%w:\n%y"
 *      and naming that area.
 *   4. Two placements (Goron): after clearing RI_MASK_GORON, placing it on two
 *      MM checks resolves to FIXED with targetCount == 2 and text holding both
 *      area names joined by " %w&%y\n"; marking the second check obtained makes
 *      the text hold "%gLink's pocket%w" and neither area name, collapses the
 *      resolution to one {GAME_MM, COMBO_AREA_POCKET} target/area with no check,
 *      and leaves kGoronCheck1 unseen across Rando::HintSources::MarkRead.
 *   5. No placement (Zora): after clearing RI_MASK_ZORA with no MM check and no
 *      crossing or shared host row, text holds "%gLink's pocket%w".
 *   5b. (#1839 / #1860) Shared Zora Mask hosted in Ocarina of Time: with the
 *      frozen Shared Zora Mask rule on and a shared-pair host row in OoT's
 *      Kakariko Village, the page resolves to FIXED naming that OoT host and
 *      "%yKakariko Village%w." rather than "Link's pocket"; a STARTED shared
 *      row reads "%gLink's pocket%w".
 *   6. MM_HintSources_TestLegacyFixedText equals MM_HintSources_TestTextboxText
 *      for all three sources (parity check of the live form against the table
 *      form, not byte parity with upstream).
 *   7. ComboHintMMFixedNamesArea is true for all three sources.
 *   8. EnTalk.cpp OnOpenText[0x1C18] hook through MM_GameHooks_ExecuteOnOpenText
 *      over a calloc'd PlayState with a two-row messageTableNES (0x1C18, 0xFFFF):
 *      (a) armed with SAVETYPE_RANDO and option at 1, four dispatches of 0x1C18
 *          each clear loadFromMessageTable and across the four mark all three
 *          source bits read (regardless of static page index at entry);
 *      (b) option at 0 and InitEnTalkBehavior() re-run: 0x1C18 leaves load true
 *          and sets no read bit;
 *      (c) option at 1 and MM_gPlayState NULL: 0x1C18 leaves load true and sets
 *          no read bit.
 *
 * ENTRY. Asserts foreign placements, both crossing stores, any shared-pair host
 * row, and the shared Goron/Zora Mask rules are empty/off at entry.
 *
 * CLEANUP. Restores SaveContext, gComboCtx, MM_gPlayState, the option CVar, and
 * the three read bits, then re-runs InitEnTalkBehavior() under the restored save.
 */

#include "global.h"

#include <cstdio>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_TransformationMaskHints_RunHeadless(void) {
    printf("[TEST] mm-transformation-mask-hints: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>

#include "2s2h/CustomMessage/CustomMessage.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/Rando/ActorBehavior/ActorBehavior.h"
#include "2s2h/Rando/HintSources.h"
#include "2s2h/Rando/Rando.h"

#include "ComboHintTrackerWindow.h"
#include "combo_area.h"
#include "combo_hint_view.h"
#include "combo_mm_options_view.h"
#include "context.h"
#include "crossing_store.h"
#include "foreign_items.h"
#include "game.h"
#include "shared_resources.h"

extern "C" {
#include "variables.h"
#include "message_data_static.h"
int MM_HintSources_TestLegacyFixedText(uint16_t source, char* out, int cap);
int MM_HintSources_TestTextboxText(uint16_t source, char* out, int cap);
int MM_HintSources_TestSeen(const void* save, uint16_t check);
}

namespace {

#define TMH_ASSERT(cond, code, msg)                                                                                   \
    do {                                                                                                              \
        if (!(cond)) {                                                                                                \
            printf("[TEST] FAIL(%d): mm-transformation-mask-hints: %s (%s:%d)\n", (code), (msg), __FILE__, __LINE__); \
            return (code);                                                                                            \
        }                                                                                                             \
    } while (0)

constexpr uint16_t kTmhSources[3] = {
    RSBS_MM_HINT_SRC_TRANSFORM_DEKU,
    RSBS_MM_HINT_SRC_TRANSFORM_GORON,
    RSBS_MM_HINT_SRC_TRANSFORM_ZORA,
};

struct TmhSavedKey {
    const char* key;
    bool existed;
    int32_t value;

    explicit TmhSavedKey(const char* k) : key(k), existed(Combo_CVarIsExplicitInt(k)), value(CVarGetInteger(k, 0)) {
    }
    void Restore() const {
        if (existed) {
            CVarSetInteger(key, value);
        } else {
            CVarClear(key);
        }
    }
};

bool TmhGetReadBit(uint16_t source) {
    return ((gComboCtx.mmHintsRead[source >> 3] >> (source & 7u)) & 1u) != 0;
}

void TmhSetReadBit(uint16_t source, bool on) {
    const uint8_t mask = (uint8_t)(1u << (source & 7u));
    if (on) {
        gComboCtx.mmHintsRead[source >> 3] |= mask;
    } else {
        gComboCtx.mmHintsRead[source >> 3] &= (uint8_t)~mask;
    }
}

void TmhInitAuthoredSave(SaveContext* save) {
    std::memset(save, 0, sizeof(SaveContext));
    static const char kNewf[6] = { 'Z', 'E', 'L', 'D', 'A', '3' };
    std::memcpy(save->save.saveInfo.playerData.newf, kNewf, sizeof(kNewf));
    save->save.shipSaveInfo.saveType = SAVETYPE_RANDO;
}

void TmhClearMask(SaveContext* save, RandoItemId mask) {
    for (const auto& [checkId, check] : Rando::StaticData::Checks) {
        (void)check;
        RandoSaveCheck& row = save->save.shipSaveInfo.rando.randoSaveChecks[checkId];
        if (row.randoItemId == mask) {
            row.randoItemId = RI_RUPEE_BLUE;
            row.obtained = false;
        }
    }
}

// MESSAGE_HEADER_SIZE (11, 2s2h/CustomMessage/CustomMessage.h) header bytes + 0xBF terminator.
const char kEmptyVanillaMsg[MESSAGE_HEADER_SIZE + 1] = {
    0,          0,          (char)0xFE, (char)0xFF, (char)0xFF, (char)0xFF,
    (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF, (char)0xBF,
};

MessageTableEntry kTestMessageTable[2] = {
    { 0x1C18, 0, kEmptyVanillaMsg, (u32)sizeof(kEmptyVanillaMsg) },
    { 0xFFFF, 0, nullptr, 0 },
};

int TmhRunDescriptorLeg() {
    if (Combo_MMOptionCount() == 0) {
        MM_RandoOptionsUi_Register();
    }
    const ComboMMOptionDesc* desc = Combo_MMOptionById((uint16_t)RO_HINTS_TRANSFORMATIONS);
    TMH_ASSERT(desc != nullptr, 10, "RO_HINTS_TRANSFORMATIONS has no UI descriptor");
    TMH_ASSERT(desc->group == COMBO_MM_GROUP_HINTS, 11, "RO_HINTS_TRANSFORMATIONS is not under Hints");
    TMH_ASSERT(desc->widget == COMBO_MM_WIDGET_CHECKBOX, 12, "RO_HINTS_TRANSFORMATIONS is not a checkbox");
    TMH_ASSERT(desc->liveness == COMBO_MM_LIVENESS_LIVE, 13, "RO_HINTS_TRANSFORMATIONS is not LIVE");
    TMH_ASSERT(desc->defaultValue == 0, 14, "RO_HINTS_TRANSFORMATIONS default is not 0");
    TMH_ASSERT(desc->label != nullptr && std::strcmp(desc->label, "Transformation Mask Hints") == 0, 15,
               "RO_HINTS_TRANSFORMATIONS label is not 'Transformation Mask Hints'");
    return 0;
}

constexpr uint16_t kTmhOoTHost = 0x00C5u;

void TmhAuthorSharedHostRow(uint16_t hostCheck, uint16_t farId, uint8_t farGame, uint8_t area) {
    std::memset(&gComboCtx.comboSharedHosts, 0, sizeof(gComboCtx.comboSharedHosts));
    gComboCtx.comboSharedHosts.rows[0].hostCheck = hostCheck;
    gComboCtx.comboSharedHosts.rows[0].farId = farId;
    gComboCtx.comboSharedHosts.rows[0].farGame = farGame;
    gComboCtx.comboSharedHosts.rows[0].area = area;
}

void TmhFreezeRules1(uint32_t rules1) {
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x18530001u;
    gComboCtx.sharedRandoSettingsHash = 0x18530002u;
    gComboCtx.mmProfileDigest = 0x18530003u;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    ComboItemRulesRecord rules;
    std::memset(&rules, 0, sizeof(rules));
    rules.crossItemFlags = rules1;
    (void)Combo_FreezeComboSettingsEx2(&rec, &rules, 0u);
}

int TmhRunResolverLegs(const ComboContext* savedCombo) {
    auto save = std::make_unique<SaveContext>();
    TmhInitAuthoredSave(save.get());

    // Leg 2: Listed follows RO_HINTS_TRANSFORMATIONS for all three sources.
    save->save.shipSaveInfo.rando.randoSaveOptions[RO_HINTS_TRANSFORMATIONS] = 0;
    for (const uint16_t src : kTmhSources) {
        TMH_ASSERT(!Rando::HintSources::Listed(save.get(), src), 20,
                   "Transformation Mask hint source is listed with option at 0");
    }
    save->save.shipSaveInfo.rando.randoSaveOptions[RO_HINTS_TRANSFORMATIONS] = 1;
    for (const uint16_t src : kTmhSources) {
        TMH_ASSERT(Rando::HintSources::Listed(save.get(), src), 21,
                   "Transformation Mask hint source is not listed with option at 1");
    }

    // Leg 3: One placement (Deku).
    TmhClearMask(save.get(), RI_MASK_DEKU);
    const RandoCheckId kDekuCheck = RC_WOODFALL_GREAT_FAIRY;
    save->save.shipSaveInfo.rando.randoSaveChecks[kDekuCheck].randoItemId = RI_MASK_DEKU;
    save->save.shipSaveInfo.rando.randoSaveChecks[kDekuCheck].shuffled = true;
    save->save.shipSaveInfo.rando.randoSaveChecks[kDekuCheck].obtained = false;

    const ComboArea dekuArea = Combo_Area_OfCheck((uint8_t)GAME_MM, (uint16_t)kDekuCheck);
    const char* const dekuAreaName = Combo_Area_Name(dekuArea);
    TMH_ASSERT(dekuArea.area != COMBO_AREA_NONE && dekuAreaName != nullptr && dekuAreaName[0] != '\0', 30,
               "chosen Deku check has no area");

    ComboHintResolution dekuRes{};
    TMH_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_TRANSFORM_DEKU, &dekuRes), 31,
               "Deku Mask hint source did not resolve");
    TMH_ASSERT(dekuRes.type == (uint8_t)COMBO_HINT_TYPE_FIXED, 32, "Deku Mask hint type is not FIXED");
    TMH_ASSERT(dekuRes.targetCount == 1 && dekuRes.targets[0].checkGame == (uint8_t)GAME_MM &&
                   dekuRes.targets[0].check == (uint16_t)kDekuCheck &&
                   dekuRes.targets[0].itemGame == (uint8_t)GAME_MM && dekuRes.targets[0].item == (uint16_t)RI_MASK_DEKU,
               33, "Deku Mask hint target does not match placed MM check");
    TMH_ASSERT(dekuRes.targets[0].area.game == dekuArea.game && dekuRes.targets[0].area.area == dekuArea.area &&
                   dekuRes.areaCount == 1 && dekuRes.areas[0].game == dekuArea.game &&
                   dekuRes.areas[0].area == dekuArea.area,
               34, "Deku Mask hint target area does not match Combo_Area_OfCheck");
    static const char kDekuPrefix[] = "%g Butler's Son%w:\n%y";
    TMH_ASSERT(std::strncmp(dekuRes.text, kDekuPrefix, sizeof(kDekuPrefix) - 1) == 0, 35,
               "Deku Mask hint text does not start with expected template");
    TMH_ASSERT(std::strstr(dekuRes.text, dekuAreaName) != nullptr, 36,
               "Deku Mask hint text does not contain the check's area name");

    // Leg 4: Two placements (Goron, Plentiful) + obtained override.
    TmhClearMask(save.get(), RI_MASK_GORON);
    const RandoCheckId kGoronCheck1 = RC_WOODFALL_GREAT_FAIRY;
    const RandoCheckId kGoronCheck2 = RC_SNOWHEAD_GREAT_FAIRY;
    save->save.shipSaveInfo.rando.randoSaveChecks[kGoronCheck1].randoItemId = RI_MASK_GORON;
    save->save.shipSaveInfo.rando.randoSaveChecks[kGoronCheck1].shuffled = true;
    save->save.shipSaveInfo.rando.randoSaveChecks[kGoronCheck1].obtained = false;
    save->save.shipSaveInfo.rando.randoSaveChecks[kGoronCheck2].randoItemId = RI_MASK_GORON;
    save->save.shipSaveInfo.rando.randoSaveChecks[kGoronCheck2].shuffled = true;
    save->save.shipSaveInfo.rando.randoSaveChecks[kGoronCheck2].obtained = false;

    const ComboArea goronArea1 = Combo_Area_OfCheck((uint8_t)GAME_MM, (uint16_t)kGoronCheck1);
    const ComboArea goronArea2 = Combo_Area_OfCheck((uint8_t)GAME_MM, (uint16_t)kGoronCheck2);
    const char* const goronName1 = Combo_Area_Name(goronArea1);
    const char* const goronName2 = Combo_Area_Name(goronArea2);
    TMH_ASSERT(goronArea1.area != COMBO_AREA_NONE && goronArea2.area != COMBO_AREA_NONE &&
                   goronArea1.area != goronArea2.area && goronName1 != nullptr && goronName2 != nullptr,
               40, "chosen Goron checks do not have distinct valid areas");

    ComboHintResolution goronRes{};
    TMH_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_TRANSFORM_GORON, &goronRes), 41,
               "Goron Mask hint source did not resolve for two placements");
    TMH_ASSERT(goronRes.type == (uint8_t)COMBO_HINT_TYPE_FIXED && goronRes.targetCount == 2, 42,
               "Goron Mask hint does not have 2 targets for two placements");
    const bool order12 =
        goronRes.targets[0].check == (uint16_t)kGoronCheck1 && goronRes.targets[1].check == (uint16_t)kGoronCheck2;
    const bool order21 =
        goronRes.targets[0].check == (uint16_t)kGoronCheck2 && goronRes.targets[1].check == (uint16_t)kGoronCheck1;
    TMH_ASSERT(order12 || order21, 43, "Goron Mask targets do not match the two placed checks");
    const char* const firstName = order12 ? goronName1 : goronName2;
    const char* const secondName = order12 ? goronName2 : goronName1;
    const std::string wantJoined = std::string(firstName) + " %w&%y\n" + secondName;
    TMH_ASSERT(std::strstr(goronRes.text, wantJoined.c_str()) != nullptr, 44,
               "Goron Mask two-placement text does not join both areas with ' %w&%y\\n'");

    // Mark the second check obtained -> Link's pocket, single pocket target/area, no Seen mark on kGoronCheck1.
    save->save.shipSaveInfo.rando.randoSaveChecks[kGoronCheck2].obtained = true;
    ComboHintResolution goronObtained{};
    TMH_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_TRANSFORM_GORON, &goronObtained), 45,
               "Goron Mask hint source did not resolve when second placement obtained");
    TMH_ASSERT(std::strstr(goronObtained.text, "%gLink's pocket%w") != nullptr &&
                   std::strstr(goronObtained.text, goronName1) == nullptr &&
                   std::strstr(goronObtained.text, goronName2) == nullptr,
               46, "Goron Mask hint did not switch to Link's pocket when one placement obtained");
    TMH_ASSERT(goronObtained.targetCount == 1 && goronObtained.targets[0].checkGame == (uint8_t)GAME_NONE &&
                   goronObtained.targets[0].check == 0u && goronObtained.targets[0].area.game == (uint8_t)GAME_MM &&
                   goronObtained.targets[0].area.area == (uint8_t)COMBO_AREA_POCKET && goronObtained.areaCount == 1 &&
                   goronObtained.areas[0].game == (uint8_t)GAME_MM &&
                   goronObtained.areas[0].area == (uint8_t)COMBO_AREA_POCKET,
               47, "Goron Mask obtained hint target/area is not one Link's pocket entry");
    std::memcpy(&gSaveContext, save.get(), sizeof(SaveContext));
    TMH_ASSERT(MM_HintSources_TestSeen(nullptr, (uint16_t)kGoronCheck1) == 0, 48,
               "precondition: kGoronCheck1 is already Seen before MarkRead");
    Rando::HintSources::MarkRead(RSBS_MM_HINT_SRC_TRANSFORM_GORON);
    TMH_ASSERT(MM_HintSources_TestSeen(nullptr, (uint16_t)kGoronCheck1) == 0, 49,
               "MarkRead marked uncollected Goron check Seen when hint named Link's pocket");
    TmhSetReadBit(RSBS_MM_HINT_SRC_TRANSFORM_GORON, false);
    save->save.shipSaveInfo.rando.randoSaveChecks[kGoronCheck2].obtained = false;

    // Leg 5: No placement (Zora).
    TmhClearMask(save.get(), RI_MASK_ZORA);
    ComboHintResolution zoraRes{};
    TMH_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_TRANSFORM_ZORA, &zoraRes), 50,
               "Zora Mask hint source did not resolve with no placement");
    TMH_ASSERT(std::strstr(zoraRes.text, "%gLink's pocket%w") != nullptr, 51,
               "Zora Mask hint text does not hold Link's pocket with no placement");

    // Leg 5b (#1839 / #1860): Shared Zora Mask hosted in OoT, and started.
    TmhFreezeRules1(RSBS_XITEM_SHARED_ZORA);
    TMH_ASSERT(Combo_SharedFamilyArmedBitOf(GAME_MM, (uint16_t)RI_MASK_ZORA) == RSBS_XITEM_SHARED_ZORA, 52,
               "(5b) precondition: frozen Shared Zora Mask rule did not arm RI_MASK_ZORA");
    TmhAuthorSharedHostRow(kTmhOoTHost, (uint16_t)RI_MASK_ZORA, (uint8_t)GAME_MM,
                           (uint8_t)COMBO_AREA_OOT_KAKARIKO_VILLAGE);
    ComboHintResolution zoraShared{};
    TMH_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_TRANSFORM_ZORA, &zoraShared), 53,
               "(5b) Zora Mask hint did not resolve with shared copy hosted in OoT");
    TMH_ASSERT(zoraShared.targetCount == 1 && zoraShared.targets[0].checkGame == (uint8_t)GAME_OOT &&
                   zoraShared.targets[0].check == kTmhOoTHost && zoraShared.targets[0].area.game == (uint8_t)GAME_OOT &&
                   zoraShared.targets[0].area.area == (uint8_t)COMBO_AREA_OOT_KAKARIKO_VILLAGE,
               54, "(5b) Zora Mask target/area did not match {OoT, kTmhOoTHost, Kakariko Village}");
    TMH_ASSERT(std::strstr(zoraShared.text, "%yKakariko Village%w.") != nullptr &&
                   std::strstr(zoraShared.text, "Link's pocket") == nullptr,
               55, "(5b) OoT-hosted shared Zora Mask did not name Kakariko Village");

    TmhAuthorSharedHostRow(0u, (uint16_t)RI_MASK_ZORA, (uint8_t)GAME_MM, (uint8_t)COMBO_AREA_POCKET);
    ComboHintResolution zoraStarted{};
    TMH_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_TRANSFORM_ZORA, &zoraStarted), 56,
               "(5b) started shared Zora Mask did not resolve");
    TMH_ASSERT(zoraStarted.targetCount == 1 && zoraStarted.targets[0].checkGame == (uint8_t)GAME_NONE &&
                   zoraStarted.targets[0].check == 0u &&
                   zoraStarted.targets[0].area.area == (uint8_t)COMBO_AREA_POCKET &&
                   std::strstr(zoraStarted.text, "%gLink's pocket%w") != nullptr,
               57, "(5b) started shared Zora Mask did not read Link's pocket");
    std::memcpy(&gComboCtx, savedCombo, sizeof(ComboContext));

    // Leg 6: TestLegacyFixedText equals TestTextboxText over live gSaveContext.
    // Note: parity check of the live form against the table form, not byte
    // parity with upstream's scene-name text (both call the same helpers).
    // Put RI_MASK_DEKU on RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART (leg 4 overwrote Deku's only placement).
    save->save.shipSaveInfo.rando.randoSaveChecks[RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART].randoItemId = RI_MASK_DEKU;
    save->save.shipSaveInfo.rando.randoSaveChecks[RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART].shuffled = true;
    save->save.shipSaveInfo.rando.randoSaveChecks[RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART].obtained = false;
    std::memcpy(&gSaveContext, save.get(), sizeof(SaveContext));

    char legacy[RSBS_HINT_TEXT_CAP];
    char textbox[RSBS_HINT_TEXT_CAP];
    for (const uint16_t src : kTmhSources) {
        std::memset(legacy, 0, sizeof(legacy));
        std::memset(textbox, 0, sizeof(textbox));
        const int legLen = MM_HintSources_TestLegacyFixedText(src, legacy, (int)sizeof(legacy));
        const int boxLen = MM_HintSources_TestTextboxText(src, textbox, (int)sizeof(textbox));
        TMH_ASSERT(legLen > 0 && boxLen > 0 && std::strcmp(legacy, textbox) == 0, 60,
                   "MM_HintSources_TestLegacyFixedText differs from MM_HintSources_TestTextboxText");
    }

    // Leg 7: ComboGui::ComboHintMMFixedNamesArea is true for all three sources.
    for (const uint16_t src : kTmhSources) {
        TMH_ASSERT(ComboGui::ComboHintMMFixedNamesArea(src), 65,
                   "ComboGui::ComboHintMMFixedNamesArea is false for Transformation Mask source");
    }
    return 0;
}

int TmhRunHookLegs(PlayState* play) {
    play->msgCtx.messageTableNES = kTestMessageTable;
    MM_gPlayState = play;

    TmhInitAuthoredSave(&gSaveContext);
    TmhClearMask(&gSaveContext, RI_MASK_DEKU);
    RANDO_SAVE_CHECKS[RC_WOODFALL_GREAT_FAIRY].randoItemId = RI_MASK_DEKU;
    RANDO_SAVE_CHECKS[RC_WOODFALL_GREAT_FAIRY].shuffled = true;
    RANDO_SAVE_OPTIONS[RO_HINTS_TRANSFORMATIONS] = 1;

    Rando::ActorBehavior::InitEnTalkBehavior();
    for (const uint16_t src : kTmhSources) {
        TmhSetReadBit(src, false);
    }

    // (a) Dispatch 0x1C18 four times: every dispatch clears load, and across
    // the four all three source bits become read (no assumption on entry page).
    for (int i = 0; i < 4; i++) {
        u16 textId = 0x1C18;
        bool load = true;
        MM_GameHooks_ExecuteOnOpenText(&textId, &load);
        TMH_ASSERT(!load, 70, "(a) 0x1C18 with Transformations option on did not clear loadFromMessageTable");
    }
    for (const uint16_t src : kTmhSources) {
        TMH_ASSERT(Combo_HintIsRead((uint8_t)GAME_MM, src), 71,
                   "(a) four 0x1C18 dispatches did not mark all three Transformation Mask sources read");
    }

    // (b) Option at 0, re-run InitEnTalkBehavior(): 0x1C18 leaves load true.
    RANDO_SAVE_OPTIONS[RO_HINTS_TRANSFORMATIONS] = 0;
    Rando::ActorBehavior::InitEnTalkBehavior();
    for (const uint16_t src : kTmhSources) {
        TmhSetReadBit(src, false);
    }
    {
        u16 textId = 0x1C18;
        bool load = true;
        MM_GameHooks_ExecuteOnOpenText(&textId, &load);
        TMH_ASSERT(load, 72, "(b) 0x1C18 with Transformations option off cleared loadFromMessageTable");
        for (const uint16_t src : kTmhSources) {
            TMH_ASSERT(!Combo_HintIsRead((uint8_t)GAME_MM, src), 73,
                       "(b) 0x1C18 with Transformations option off marked a hint read");
        }
    }

    // (c) Option at 1 with MM_gPlayState NULL: load stays true and no bit set.
    RANDO_SAVE_OPTIONS[RO_HINTS_TRANSFORMATIONS] = 1;
    Rando::ActorBehavior::InitEnTalkBehavior();
    for (const uint16_t src : kTmhSources) {
        TmhSetReadBit(src, false);
    }
    MM_gPlayState = nullptr;
    {
        u16 textId = 0x1C18;
        bool load = true;
        MM_GameHooks_ExecuteOnOpenText(&textId, &load);
        MM_gPlayState = play;
        TMH_ASSERT(load, 74, "(c) 0x1C18 with MM_gPlayState NULL cleared loadFromMessageTable");
        for (const uint16_t src : kTmhSources) {
            TMH_ASSERT(!Combo_HintIsRead((uint8_t)GAME_MM, src), 75,
                       "(c) 0x1C18 with MM_gPlayState NULL marked a hint read");
        }
    }
    return 0;
}

} // namespace

extern "C" int MM_TransformationMaskHints_RunHeadless(void) {
    printf("[TEST] mm-transformation-mask-hints: Transformation Mask Hints option (#1754, #1853)\n");

    auto ctx = Ship::Context::GetInstance();
    TMH_ASSERT(ctx != nullptr, 1, "Ship::Context singleton missing - run the shared bring-up first");
    TMH_ASSERT(ctx->GetConsoleVariables() != nullptr, 1, "ConsoleVariables missing - descriptor leg reads CVars");
    TMH_ASSERT(Combo_CountForeignPlacements() == 0 && Combo_Crossings_Count(GAME_MM) == 0 &&
                   Combo_Crossings_Count(GAME_OOT) == 0,
               2, "foreign placements or crossings are present at entry");
    TMH_ASSERT(gComboCtx.comboSharedHosts.rows[0].farGame == (uint8_t)GAME_NONE, 2,
               "a shared-pair host row is present at entry");
    TMH_ASSERT(Combo_SharedFamilyArmedBitOf(GAME_MM, (uint16_t)RI_MASK_GORON) == 0u &&
                   Combo_SharedFamilyArmedBitOf(GAME_MM, (uint16_t)RI_MASK_ZORA) == 0u,
               2, "shared Goron or Zora Mask rule is armed at entry");

    auto saved = std::make_unique<uint8_t[]>(sizeof(gSaveContext));
    std::memcpy(saved.get(), &gSaveContext, sizeof(gSaveContext));
    auto savedCombo = std::make_unique<ComboContext>();
    std::memcpy(savedCombo.get(), &gComboCtx, sizeof(ComboContext));
    PlayState* const savedPlay = MM_gPlayState;
    bool savedReadBits[3] = {
        TmhGetReadBit(kTmhSources[0]),
        TmhGetReadBit(kTmhSources[1]),
        TmhGetReadBit(kTmhSources[2]),
    };
    const TmhSavedKey savedOptionKey(Rando::StaticData::Options[RO_HINTS_TRANSFORMATIONS].cvar);

    PlayState* play = static_cast<PlayState*>(calloc(1, sizeof(PlayState)));
    int rc = 1;
    if (play != nullptr) {
        rc = TmhRunDescriptorLeg();
        if (rc == 0) {
            rc = TmhRunResolverLegs(savedCombo.get());
        }
        if (rc == 0) {
            rc = TmhRunHookLegs(play);
        }
    } else {
        printf("[TEST] FAIL(1): mm-transformation-mask-hints: could not allocate stand-in PlayState\n");
    }

    // ---- Cleanup (runs on pass and on fail) --------------------------------
    std::memcpy(&gSaveContext, saved.get(), sizeof(gSaveContext));
    std::memcpy(&gComboCtx, savedCombo.get(), sizeof(ComboContext));
    MM_gPlayState = savedPlay;
    savedOptionKey.Restore();
    for (int i = 0; i < 3; i++) {
        TmhSetReadBit(kTmhSources[i], savedReadBits[i]);
    }
    Rando::ActorBehavior::InitEnTalkBehavior();
    free(play);

    if (rc != 0) {
        return rc;
    }
    printf("[TEST] mm-transformation-mask-hints: PASS (descriptor LIVE under Hints, Listed/Resolve/Legacy parity "
           "hold across 1/2/0/shared placements, ComboHintMMFixedNamesArea true, EnTalk 0x1C18 hook passes)\n");
    return 0;
}

#endif /* RSBS_SINGLE_EXECUTABLE */
