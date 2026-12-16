/**
 * @file mm_hint_options_1754_test.cpp
 * ROM-free, display-free lock for the Song of Soaring (2Ship e3bfae008 + 74e519def)
 * and Bank Reward (2Ship 2056ebc7a) hint options ported for #1754.
 * CTest label "redship", row MMHintOptions1754 in CMake/SingleExecutable.cmake
 * (beside MMUpstreamFixes1754), dispatch "mm-hint-options-1754" in
 * src/common/test_runner.cpp.
 *
 * LEGS:
 *   1. Descriptors: both rows are LIVE checkboxes under Hints, default 0, labelled
 *      "Song of Soaring Hint" and "Bank Reward Hint". The labels and tooltips follow
 *      the hosted Hints page's "<X> Hint" pattern, not upstream's ("Song of Soaring",
 *      "Bank Reward"), which 2Ship's own Rando/Menu.cpp keeps.
 *   2. Rando::HintSources::Listed over an authored rando image: false at 0, true at 1.
 *   3. Soaring resolver: RI_SONG_SOARING on a chosen MM check resolves to FIXED with
 *      that check and its Combo_Area_OfCheck, text starting "A note is carved into the stone..."
 *      and naming that area (Combo_Area_Name, the name ReplaceItemLocation inserts).
 *   3b. (#1839) Shared Song of Soaring hosted in Ocarina of Time: with the frozen
 *      Shared Song of Soaring rule on, no MM check holding RI_SONG_SOARING and no
 *      crossing row, an authored shared-pair host row {OoT check, RI_SONG_SOARING,
 *      MM, Kakariko Village} makes the engraving read "lies in %yKakariko Village%w"
 *      with the tracker target {OoT, that check, MM, RI_SONG_SOARING, {OoT,
 *      Kakariko}}; a STARTED row reads "lies inside %yLink's Pocket%w" with no
 *      check and {MM, Link's Pocket}. Controls that keep "nowhere" and no check:
 *      the rule off with a row present, an empty record (an older file), an area
 *      byte outside OoT's half, a hosted row with no area; and a row authored for
 *      the Hookshot (no shared family) is never answered.
 *   4. Bank resolver: bank check shuffled holding RI_HOOKSHOT; text contains
 *      "Deposit %r5000 Rupees" with LowerBankRewardThresholds at 0 and
 *      "Deposit %r1000 Rupees" at 1,
 *      targeting that check and item; TestLegacyFixedText equals TestTextboxText for both.
 *   5. Hooks through MM_GameHooks_ExecuteOnOpenText over a calloc'd PlayState with a
 *      three-row messageTableNES (0x1C14, 0x0C02, 0xFFFF):
 *      (a) 0x0C02 with Soaring option off: check eligible, load stays true.
 *      (b) 0x0C02 with Soaring option on: load false, source marked read.
 *      (c) 0x0C02 with Soaring option on and MM_gPlayState NULL: still eligible, load true.
 *      (d) 0x1C14 with bank check shuffled and unobtained: load false, source marked read.
 *      (e) 0x1C14 with bank check obtained: load true, bit stays clear.
 *      (f) Bank option set to 0 and BankSignHint() re-run: 0x1C14 leaves load true.
 *   6. (Moon Gossip Stones, 2Ship 966bff624, upstream PR 1903) Descriptor: a LIVE
 *      checkbox under Hints, default 0, labelled "Moon Gossip Stone Hints".
 *   7. The stone table: exactly the 20 stones of the Moon's trials carry a mask,
 *      each the one z_en_gs.c's unk_195 names at its (scene, x, z) (kHo1754MoonStones,
 *      read off the scene actor lists), and no other row does.
 *   8. Listed: a Moon stone is listed with Moon Gossip Stones on (and gossip hints
 *      off), not with both off; a stone outside the Moon never by this option.
 *   9. Resolve, all 20 Moon stones: each mask on its own MM check (20 areas) is
 *      named by its own stone (ITEM, that check, that mask, that area, text naming
 *      the mask and "%y<area>%w"); with the option off and gossip hints on the stone
 *      gives its free hint (ResolveStone) instead. The Mask of Truth hosted in
 *      Ocarina of Time (a crossing row) names the OoT check, never "nowhere"; as a
 *      shared family (Shared Mask of Truth frozen) hosted in Kakariko Village it
 *      names Kakariko, started it names Link's Pocket; held by no check it reads
 *      the plain "nowhere in this world" line with no check and no area.
 *  10. The hooks over the calloc'd PlayState, a stand-in Player talking to a
 *      stand-in EnGs (the Mask of Truth's stone, SCENE_LAST_LINK (0, -1120)), with
 *      msgCtx.textboxSegment and the B-button do-action flag supplied so
 *      MM_Message_ContinueTextbox writes only into the test's buffers:
 *      (a) option on: VB_GS_CONSIDER_MASK_OF_TRUTH_EQUIPPED is forced true for it
 *          and left alone for an ENGS_3 stone;
 *      (b) VB_GS_CONTINUE_TEXTBOX returns false and continues with text 0x20D4,
 *          whose hook loads "They say ..." and marks the stone's source read;
 *      (c) gossip hints on as well: 0x20D1 keeps its table text (load stays true)
 *          and the stone still continues with 0x20D4;
 *      (d) option off: both VB keep the vanilla verdicts and 0x20D4 is not hooked.
 *
 * ENTRY. The tables legs 3 and 4 read must be empty: the pinned foreign
 * placements (Combo_CountForeignPlacements; the bank text reaches them through
 * Combo_GetForeignPlacementForCheck) and both halves of the crossing store
 * (Combo_Crossings_Count: GAME_MM is that lookup's fallback, GAME_OOT is where the
 * Soaring location looks for an MM item hosted in OoT). Neither read is gated on
 * the pairing flags, so the assert checks the tables, not
 * Combo_ForeignPairingActive.
 *
 * CLEANUP. Restores the whole combo context (leg 3b freezes a record and authors
 * shared-pair host rows; restored right after it and again at the end; leg 9
 * the same, and the crossing store to its entry state: empty, frozen or not),
 * SaveContext, MM_gPlayState, the bank threshold key, both option
 * CVars, and both read bits, then re-runs InitEnTimeTagBehavior(), BankSignHint() and
 * InitEnGsBehavior() under the restored save.
 */

#include "global.h"

#include <cstdio>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_HintOptions1754_RunHeadless(void) {
    printf("[TEST] mm-hint-options-1754: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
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
#include "2s2h/Rando/MiscBehavior/MiscBehavior.h"
#include "2s2h/Rando/Rando.h"

#include "combo_area.h"
#include "combo_hint_view.h"
#include "combo_mm_options_view.h"
#include "context.h"
#include "crossing_store.h"
#include "foreign_items.h"
#include "game.h"
#include "shared_resources.h" // Combo_SharedFamily2ArmedBitOf (#1839, leg 3b)

extern "C" {
#include "variables.h"
#include "message_data_static.h"
#include "overlays/actors/ovl_En_Gs/z_en_gs.h"
int MM_HintSources_TestLegacyFixedText(uint16_t source, char* out, int cap);
int MM_HintSources_TestTextboxText(uint16_t source, char* out, int cap);
}

namespace {

#define HO1754_ASSERT(cond, code, msg)                                                                        \
    do {                                                                                                      \
        if (!(cond)) {                                                                                        \
            printf("[TEST] FAIL(%d): mm-hint-options-1754: %s (%s:%d)\n", (code), (msg), __FILE__, __LINE__); \
            return (code);                                                                                    \
        }                                                                                                     \
    } while (0)

constexpr const char* kBankThresholdCVar = "gEnhancements.DifficultyOptions.LowerBankRewardThresholds";

struct Ho1754SavedKey {
    const char* key;
    bool existed;
    int32_t value;

    explicit Ho1754SavedKey(const char* k) : key(k), existed(Combo_CVarIsExplicitInt(k)), value(CVarGetInteger(k, 0)) {
    }
    void Restore() const {
        if (existed) {
            CVarSetInteger(key, value);
        } else {
            CVarClear(key);
        }
    }
};

bool Ho1754GetReadBit(uint16_t source) {
    return ((gComboCtx.mmHintsRead[source >> 3] >> (source & 7u)) & 1u) != 0;
}

void Ho1754SetReadBit(uint16_t source, bool on) {
    const uint8_t mask = (uint8_t)(1u << (source & 7u));
    if (on) {
        gComboCtx.mmHintsRead[source >> 3] |= mask;
    } else {
        gComboCtx.mmHintsRead[source >> 3] &= (uint8_t)~mask;
    }
}

void Ho1754InitAuthoredSave(SaveContext* save) {
    std::memset(save, 0, sizeof(SaveContext));
    static const char kNewf[6] = { 'Z', 'E', 'L', 'D', 'A', '3' };
    std::memcpy(save->save.saveInfo.playerData.newf, kNewf, sizeof(kNewf));
    save->save.shipSaveInfo.saveType = SAVETYPE_RANDO;
}

// MESSAGE_HEADER_SIZE (11, 2s2h/CustomMessage/CustomMessage.h) header bytes + 0xBF terminator.
const char kEmptyVanillaMsg[MESSAGE_HEADER_SIZE + 1] = {
    0,          0,          (char)0xFE, (char)0xFF, (char)0xFF, (char)0xFF,
    (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF, (char)0xFF, (char)0xBF,
};

MessageTableEntry kTestMessageTable[3] = {
    { 0x1C14, 0, kEmptyVanillaMsg, (u32)sizeof(kEmptyVanillaMsg) },
    { 0x0C02, 0, kEmptyVanillaMsg, (u32)sizeof(kEmptyVanillaMsg) },
    { 0xFFFF, 0, nullptr, 0 },
};

int Ho1754RunDescriptorLeg() {
    if (Combo_MMOptionCount() == 0) {
        MM_RandoOptionsUi_Register();
    }

    const ComboMMOptionDesc* soaring = Combo_MMOptionById((uint16_t)RO_HINTS_SONG_OF_SOARING);
    HO1754_ASSERT(soaring != nullptr, 10, "RO_HINTS_SONG_OF_SOARING has no UI descriptor");
    HO1754_ASSERT(soaring->group == COMBO_MM_GROUP_HINTS, 11, "RO_HINTS_SONG_OF_SOARING is not under Hints");
    HO1754_ASSERT(soaring->widget == COMBO_MM_WIDGET_CHECKBOX, 12, "RO_HINTS_SONG_OF_SOARING is not a checkbox");
    HO1754_ASSERT(soaring->liveness == COMBO_MM_LIVENESS_LIVE, 13, "RO_HINTS_SONG_OF_SOARING is not LIVE");
    HO1754_ASSERT(soaring->defaultValue == 0, 14, "RO_HINTS_SONG_OF_SOARING default is not 0");
    // The hosted page's "<X> Hint" pattern, not upstream's label (LEGS, 1).
    HO1754_ASSERT(soaring->label != nullptr && std::strcmp(soaring->label, "Song of Soaring Hint") == 0, 15,
                  "RO_HINTS_SONG_OF_SOARING label is not 'Song of Soaring Hint'");

    const ComboMMOptionDesc* bank = Combo_MMOptionById((uint16_t)RO_HINTS_BANK_SIGN);
    HO1754_ASSERT(bank != nullptr, 16, "RO_HINTS_BANK_SIGN has no UI descriptor");
    HO1754_ASSERT(bank->group == COMBO_MM_GROUP_HINTS, 17, "RO_HINTS_BANK_SIGN is not under Hints");
    HO1754_ASSERT(bank->widget == COMBO_MM_WIDGET_CHECKBOX, 18, "RO_HINTS_BANK_SIGN is not a checkbox");
    HO1754_ASSERT(bank->liveness == COMBO_MM_LIVENESS_LIVE, 19, "RO_HINTS_BANK_SIGN is not LIVE");
    HO1754_ASSERT(bank->defaultValue == 0, 20, "RO_HINTS_BANK_SIGN default is not 0");
    HO1754_ASSERT(bank->label != nullptr && std::strcmp(bank->label, "Bank Reward Hint") == 0, 21,
                  "RO_HINTS_BANK_SIGN label is not 'Bank Reward Hint'");

    // Leg 6: Moon Gossip Stones.
    const ComboMMOptionDesc* moon = Combo_MMOptionById((uint16_t)RO_HINTS_MOON_GOSSIP_STONES);
    HO1754_ASSERT(moon != nullptr, 90, "RO_HINTS_MOON_GOSSIP_STONES has no UI descriptor");
    HO1754_ASSERT(moon->group == COMBO_MM_GROUP_HINTS, 91, "RO_HINTS_MOON_GOSSIP_STONES is not under Hints");
    HO1754_ASSERT(moon->widget == COMBO_MM_WIDGET_CHECKBOX, 92, "RO_HINTS_MOON_GOSSIP_STONES is not a checkbox");
    HO1754_ASSERT(moon->liveness == COMBO_MM_LIVENESS_LIVE, 93, "RO_HINTS_MOON_GOSSIP_STONES is not LIVE");
    HO1754_ASSERT(moon->defaultValue == 0, 94, "RO_HINTS_MOON_GOSSIP_STONES default is not 0");
    HO1754_ASSERT(moon->label != nullptr && std::strcmp(moon->label, "Moon Gossip Stone Hints") == 0, 95,
                  "RO_HINTS_MOON_GOSSIP_STONES label is not 'Moon Gossip Stone Hints'");
    HO1754_ASSERT(Rando::StaticData::Options[RO_HINTS_MOON_GOSSIP_STONES].defaultValue == 0, 96,
                  "RO_HINTS_MOON_GOSSIP_STONES' StaticData default is not 0 (off)");
    return 0;
}

int Ho1754RunListedAndResolverLegs() {
    auto save = std::make_unique<SaveContext>();
    Ho1754InitAuthoredSave(save.get());

    // Leg 2: Listed follows each option (0 -> false, 1 -> true).
    save->save.shipSaveInfo.rando.randoSaveOptions[RO_HINTS_SONG_OF_SOARING] = 0;
    HO1754_ASSERT(!Rando::HintSources::Listed(save.get(), RSBS_MM_HINT_SRC_SONG_OF_SOARING), 25,
                  "Song of Soaring hint source is listed with option at 0");
    save->save.shipSaveInfo.rando.randoSaveOptions[RO_HINTS_SONG_OF_SOARING] = 1;
    HO1754_ASSERT(Rando::HintSources::Listed(save.get(), RSBS_MM_HINT_SRC_SONG_OF_SOARING), 26,
                  "Song of Soaring hint source is not listed with option at 1");

    save->save.shipSaveInfo.rando.randoSaveOptions[RO_HINTS_BANK_SIGN] = 0;
    HO1754_ASSERT(!Rando::HintSources::Listed(save.get(), RSBS_MM_HINT_SRC_BANK_REWARD), 27,
                  "Bank Reward hint source is listed with option at 0");
    save->save.shipSaveInfo.rando.randoSaveOptions[RO_HINTS_BANK_SIGN] = 1;
    HO1754_ASSERT(Rando::HintSources::Listed(save.get(), RSBS_MM_HINT_SRC_BANK_REWARD), 28,
                  "Bank Reward hint source is not listed with option at 1");

    // Leg 3: Soaring resolver.
    const RandoCheckId kSoaringCheck = RC_WOODFALL_GREAT_FAIRY;
    save->save.shipSaveInfo.rando.randoSaveChecks[kSoaringCheck].randoItemId = RI_SONG_SOARING;
    save->save.shipSaveInfo.rando.randoSaveChecks[kSoaringCheck].shuffled = true;

    ComboHintResolution soaringRes{};
    HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_SONG_OF_SOARING, &soaringRes), 30,
                  "Soaring hint source did not resolve");
    HO1754_ASSERT(soaringRes.type == (uint8_t)COMBO_HINT_TYPE_FIXED, 31, "Soaring hint type is not FIXED");
    HO1754_ASSERT(soaringRes.targetCount == 1, 32, "Soaring hint does not have exactly 1 target");
    HO1754_ASSERT(soaringRes.targets[0].checkGame == (uint8_t)GAME_MM &&
                      soaringRes.targets[0].check == (uint16_t)kSoaringCheck,
                  33, "Soaring hint target does not name the placed MM check");
    const ComboArea wantArea = Combo_Area_OfCheck((uint8_t)GAME_MM, (uint16_t)kSoaringCheck);
    HO1754_ASSERT(wantArea.area != COMBO_AREA_NONE && soaringRes.targets[0].area.game == wantArea.game &&
                      soaringRes.targets[0].area.area == wantArea.area,
                  34, "Soaring hint target area does not match Combo_Area_OfCheck");
    static const char kSoaringPrefix[] = "A note is carved into the stone...";
    HO1754_ASSERT(std::strncmp(soaringRes.text, kSoaringPrefix, sizeof(kSoaringPrefix) - 1) == 0, 35,
                  "Soaring hint text does not start with upstream engraving text");
    // ReplaceItemLocation fills "%y{{location}}%w" with Combo_Area_Name of the holding check's area
    // (HintAreaSingleExe.cpp ReplaceAreaText; an MM area's name is inserted unchanged).
    const char* const wantAreaName = Combo_Area_Name(wantArea);
    HO1754_ASSERT(wantAreaName != nullptr && wantAreaName[0] != '\0', 36, "the Soaring check's area has no name");
    const std::string wantAreaText = std::string("%y") + wantAreaName + "%w";
    HO1754_ASSERT(std::strstr(soaringRes.text, wantAreaText.c_str()) != nullptr, 36,
                  "Soaring hint text does not name the area of the check holding the Song of Soaring");

    // Leg 4: Bank resolver and Legacy/Textbox parity.
    const RandoCheckId kBankCheck = RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART;
    save->save.shipSaveInfo.rando.randoSaveChecks[kBankCheck].shuffled = true;
    save->save.shipSaveInfo.rando.randoSaveChecks[kBankCheck].obtained = false;
    save->save.shipSaveInfo.rando.randoSaveChecks[kBankCheck].randoItemId = RI_HOOKSHOT;

    CVarSetInteger(kBankThresholdCVar, 0);
    ComboHintResolution bankRes5000{};
    HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_BANK_REWARD, &bankRes5000), 40,
                  "Bank Reward hint source did not resolve with threshold key at 0");
    HO1754_ASSERT(bankRes5000.type == (uint8_t)COMBO_HINT_TYPE_FIXED, 41, "Bank Reward hint type is not FIXED");
    HO1754_ASSERT(bankRes5000.targetCount == 1 && bankRes5000.targets[0].checkGame == (uint8_t)GAME_MM &&
                      bankRes5000.targets[0].check == (uint16_t)kBankCheck &&
                      bankRes5000.targets[0].itemGame == (uint8_t)GAME_MM &&
                      bankRes5000.targets[0].item == (uint16_t)RI_HOOKSHOT,
                  42, "Bank Reward hint target does not name the bank check holding RI_HOOKSHOT");
    HO1754_ASSERT(std::strstr(bankRes5000.text, "Deposit %r5000 Rupees") != nullptr, 43,
                  "Bank Reward hint text does not say 'Deposit %r5000 Rupees' with LowerBankRewardThresholds at 0");

    CVarSetInteger(kBankThresholdCVar, 1);
    ComboHintResolution bankRes1000{};
    HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_BANK_REWARD, &bankRes1000), 44,
                  "Bank Reward hint source did not resolve with threshold key at 1");
    HO1754_ASSERT(std::strstr(bankRes1000.text, "Deposit %r1000 Rupees") != nullptr, 45,
                  "Bank Reward hint text does not say 'Deposit %r1000 Rupees' with LowerBankRewardThresholds at 1");

    // Legacy vs Textbox parity on live gSaveContext.
    std::memcpy(&gSaveContext, save.get(), sizeof(SaveContext));
    char legacy[RSBS_HINT_TEXT_CAP];
    char textbox[RSBS_HINT_TEXT_CAP];
    const uint16_t kSources[2] = { RSBS_MM_HINT_SRC_SONG_OF_SOARING, RSBS_MM_HINT_SRC_BANK_REWARD };
    for (const uint16_t src : kSources) {
        std::memset(legacy, 0, sizeof(legacy));
        std::memset(textbox, 0, sizeof(textbox));
        const int legLen = MM_HintSources_TestLegacyFixedText(src, legacy, (int)sizeof(legacy));
        const int boxLen = MM_HintSources_TestTextboxText(src, textbox, (int)sizeof(textbox));
        HO1754_ASSERT(legLen > 0 && boxLen > 0 && std::strcmp(legacy, textbox) == 0, 46,
                      "MM_HintSources_TestLegacyFixedText differs from MM_HintSources_TestTextboxText");
    }
    return 0;
}

// #1839: an arbitrary nonzero Ocarina of Time check id. The row stores its area,
// so the leg needs no OoT heap and no real OoT check behind the id.
constexpr uint16_t kHo1754OoTHost = 0x00C5u;

/** Author gComboCtx.comboSharedHosts' first row (the rest left empty). */
void Ho1754AuthorSharedHostRow(uint16_t hostCheck, uint16_t farId, uint8_t farGame, uint8_t area) {
    std::memset(&gComboCtx.comboSharedHosts, 0, sizeof(gComboCtx.comboSharedHosts));
    gComboCtx.comboSharedHosts.rows[0].hostCheck = hostCheck;
    gComboCtx.comboSharedHosts.rows[0].farId = farId;
    gComboCtx.comboSharedHosts.rows[0].farGame = farGame;
    gComboCtx.comboSharedHosts.rows[0].area = area;
}

/** Freeze a combo record whose second rules word is @p rules2 (every first-word
 *  rule off), the way test_shared_sun_saria.c's SsrFreezeWorld stamps a world. */
void Ho1754FreezeRules2(uint32_t rules2) {
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x18390001u;
    gComboCtx.sharedRandoSettingsHash = 0x18390002u;
    gComboCtx.mmProfileDigest = 0x18390003u;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    (void)Combo_FreezeComboSettingsEx2(&rec, nullptr, rules2);
}

/**
 * Leg 3b (#1839): the Song of Soaring engraving when the one shared copy is OoT's
 * own half on an OoT check (no MM check holds RI_SONG_SOARING, no crossing row
 * names it): the shared-pair host record names that check and its frozen area,
 * and the tracker target carries them. The caller saved gComboCtx and restores it.
 */
int Ho1754RunSharedHostLeg() {
    auto save = std::make_unique<SaveContext>();
    Ho1754InitAuthoredSave(save.get());
    save->save.shipSaveInfo.rando.randoSaveOptions[RO_HINTS_SONG_OF_SOARING] = 1;

    const uint32_t kSharedSoaring = RSBS_XITEM2_SONG_SOARING_OOT | RSBS_XITEM2_SHARED_SONG_SOARING;
    Ho1754FreezeRules2(kSharedSoaring);
    HO1754_ASSERT(Combo_SharedFamily2ArmedBitOf(GAME_MM, (uint16_t)RI_SONG_SOARING) == RSBS_XITEM2_SHARED_SONG_SOARING,
                  70, "(3b) precondition: the frozen Shared Song of Soaring rule does not arm RI_SONG_SOARING");

    // Hosted on an OoT check in Kakariko Village.
    Ho1754AuthorSharedHostRow(kHo1754OoTHost, (uint16_t)RI_SONG_SOARING, (uint8_t)GAME_MM,
                              (uint8_t)COMBO_AREA_OOT_KAKARIKO_VILLAGE);
    ComboHintResolution res{};
    HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_SONG_OF_SOARING, &res), 71,
                  "(3b) the Soaring hint did not resolve with the shared copy hosted in OoT");
    const ComboArea kakariko = { (uint8_t)GAME_OOT, (uint8_t)COMBO_AREA_OOT_KAKARIKO_VILLAGE };
    printf("[TEST] mm-hint-options-1754: (3b) OoT-hosted shared Soaring reads \"%s\"\n", res.text);
    // Catches the host check not being taken from the record (target check 0 or MM).
    HO1754_ASSERT(res.targetCount == 1 && res.targets[0].checkGame == (uint8_t)GAME_OOT &&
                      res.targets[0].check == kHo1754OoTHost && res.targets[0].itemGame == (uint8_t)GAME_MM &&
                      res.targets[0].item == (uint16_t)RI_SONG_SOARING,
                  72, "(3b) the tracker target does not name the OoT host of the shared Song of Soaring");
    // Catches the frozen area not reaching the target and the area list.
    HO1754_ASSERT(res.targets[0].area.game == kakariko.game && res.targets[0].area.area == kakariko.area &&
                      res.areaCount == 1 && res.areas[0].game == kakariko.game && res.areas[0].area == kakariko.area,
                  73, "(3b) the tracker target / area is not {OoT, Kakariko Village}");
    const std::string wantPlace = std::string("lies in %y") + Combo_Area_Name(kakariko) + "%w";
    // Catches the text still saying "nowhere" (the #1839 defect).
    HO1754_ASSERT(std::strstr(res.text, wantPlace.c_str()) != nullptr && std::strstr(res.text, "nowhere") == nullptr,
                  74, "(3b) the engraving does not say the shared Song of Soaring lies in Kakariko Village");

    // STARTED: no check holds it; the asking game's pocket (OoTMM's findItem).
    Ho1754AuthorSharedHostRow(0u, (uint16_t)RI_SONG_SOARING, (uint8_t)GAME_MM, (uint8_t)COMBO_AREA_POCKET);
    ComboHintResolution pocket{};
    HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_SONG_OF_SOARING, &pocket), 75,
                  "(3b) the Soaring hint did not resolve for a started shared family");
    printf("[TEST] mm-hint-options-1754: (3b) started shared Soaring reads \"%s\"\n", pocket.text);
    // Catches a STARTED answer that names a check, or tags the pocket with OoT.
    HO1754_ASSERT(pocket.targetCount == 1 && pocket.targets[0].checkGame == (uint8_t)GAME_NONE &&
                      pocket.targets[0].check == 0u && pocket.targets[0].area.game == (uint8_t)GAME_MM &&
                      pocket.targets[0].area.area == (uint8_t)COMBO_AREA_POCKET && pocket.areaCount == 1 &&
                      pocket.areas[0].game == (uint8_t)GAME_MM && pocket.areas[0].area == (uint8_t)COMBO_AREA_POCKET,
                  76, "(3b) a started shared Song of Soaring is not {no check, {MM, Link's Pocket}}");
    HO1754_ASSERT(std::strstr(pocket.text, "lies inside %yLink's Pocket%w") != nullptr, 77,
                  "(3b) a started shared Song of Soaring does not read \"inside Link's Pocket\"");

    // Controls: every one keeps today's "nowhere" and names no check.
    struct Ho1754Control {
        const char* what;
        uint16_t hostCheck;
        uint8_t area;
        uint32_t rules2;
        bool authored;
    };
    const Ho1754Control controls[] = {
        // The rule off (only the extension): a row the frozen rule does not arm.
        { "the rule off with a row present", kHo1754OoTHost, (uint8_t)COMBO_AREA_OOT_KAKARIKO_VILLAGE,
          RSBS_XITEM2_SONG_SOARING_OOT, true },
        // A file from before the record: no row.
        { "an empty record (an older file)", 0u, 0u, kSharedSoaring, false },
        // A damaged row: an area outside OoT's half.
        { "an out-of-range area byte", kHo1754OoTHost, (uint8_t)(Combo_Area_Count((uint8_t)GAME_OOT) + 1),
          kSharedSoaring, true },
        // A host whose area the capture could not read.
        { "a hosted row with no area", kHo1754OoTHost, (uint8_t)COMBO_AREA_NONE, kSharedSoaring, true },
    };
    int code = 78;
    for (const Ho1754Control& c : controls) {
        Ho1754FreezeRules2(c.rules2);
        if (c.authored) {
            Ho1754AuthorSharedHostRow(c.hostCheck, (uint16_t)RI_SONG_SOARING, (uint8_t)GAME_MM, c.area);
        } else {
            std::memset(&gComboCtx.comboSharedHosts, 0, sizeof(gComboCtx.comboSharedHosts));
        }
        ComboHintResolution ctl{};
        const bool resolved = Rando::HintSources::Resolve(save.get(), RSBS_MM_HINT_SRC_SONG_OF_SOARING, &ctl);
        printf("[TEST] mm-hint-options-1754: (3b) control, %s: \"%s\"\n", c.what, ctl.text);
        HO1754_ASSERT(resolved && ctl.targetCount == 1 && ctl.targets[0].check == 0u &&
                          std::strstr(ctl.text, "lies %ynowhere%w") != nullptr,
                      code, c.what);
        code++;
    }

    // The Hookshot is in no shared family: a row authored for it is never read.
    Ho1754FreezeRules2(kSharedSoaring);
    Ho1754AuthorSharedHostRow(kHo1754OoTHost, (uint16_t)RI_HOOKSHOT, (uint8_t)GAME_MM,
                              (uint8_t)COMBO_AREA_OOT_KAKARIKO_VILLAGE);
    ComboSharedHost hookshot = {};
    HO1754_ASSERT(!Combo_SharedHosts_Find((uint8_t)GAME_MM, (uint16_t)RI_HOOKSHOT, &hookshot) &&
                      hookshot.hostCheck == 0u && hookshot.area.area == (uint8_t)COMBO_AREA_NONE,
                  82, "(3b) a row authored for the Hookshot (no shared family) was answered");
    return 0;
}

int Ho1754RunHookLegs(PlayState* play) {
    play->msgCtx.messageTableNES = kTestMessageTable;
    MM_gPlayState = play;

    Ho1754InitAuthoredSave(&gSaveContext);
    RANDO_SAVE_CHECKS[RC_WOODFALL_GREAT_FAIRY].randoItemId = RI_SONG_SOARING;
    RANDO_SAVE_CHECKS[RC_WOODFALL_GREAT_FAIRY].shuffled = true;
    RANDO_SAVE_CHECKS[RC_SOUTHERN_SWAMP_SONG_OF_SOARING].cycleObtained = false;
    RANDO_SAVE_CHECKS[RC_SOUTHERN_SWAMP_SONG_OF_SOARING].eligible = false;
    RANDO_SAVE_CHECKS[RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART].shuffled = true;
    RANDO_SAVE_CHECKS[RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART].obtained = false;
    RANDO_SAVE_CHECKS[RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART].randoItemId = RI_HOOKSHOT;
    RANDO_SAVE_OPTIONS[RO_HINTS_SONG_OF_SOARING] = 0;
    RANDO_SAVE_OPTIONS[RO_HINTS_BANK_SIGN] = 1;

    Rando::ActorBehavior::InitEnTimeTagBehavior();
    Rando::MiscBehavior::BankSignHint();

    // (a) 0x0C02 with Soaring option off: check becomes eligible, load stays true.
    Ho1754SetReadBit(RSBS_MM_HINT_SRC_SONG_OF_SOARING, false);
    u16 textId = 0x0C02;
    bool load = true;
    MM_GameHooks_ExecuteOnOpenText(&textId, &load);
    HO1754_ASSERT(RANDO_SAVE_CHECKS[RC_SOUTHERN_SWAMP_SONG_OF_SOARING].eligible, 50,
                  "(a) 0x0C02 with Soaring option off did not mark RC_SOUTHERN_SWAMP_SONG_OF_SOARING eligible");
    HO1754_ASSERT(load, 51, "(a) 0x0C02 with Soaring option off cleared loadFromMessageTable");
    HO1754_ASSERT(!Combo_HintIsRead((uint8_t)GAME_MM, RSBS_MM_HINT_SRC_SONG_OF_SOARING), 52,
                  "(a) 0x0C02 with Soaring option off marked the hint read");

    // (b) 0x0C02 with Soaring option on: load is false and hint is marked read.
    RANDO_SAVE_OPTIONS[RO_HINTS_SONG_OF_SOARING] = 1;
    Ho1754SetReadBit(RSBS_MM_HINT_SRC_SONG_OF_SOARING, false);
    textId = 0x0C02;
    load = true;
    MM_GameHooks_ExecuteOnOpenText(&textId, &load);
    HO1754_ASSERT(!load, 53, "(b) 0x0C02 with Soaring option on did not clear loadFromMessageTable");
    HO1754_ASSERT(Combo_HintIsRead((uint8_t)GAME_MM, RSBS_MM_HINT_SRC_SONG_OF_SOARING), 54,
                  "(b) 0x0C02 with Soaring option on did not mark RSBS_MM_HINT_SRC_SONG_OF_SOARING read");

    // (c) Option on with MM_gPlayState NULL: still eligible, load stays true.
    RANDO_SAVE_CHECKS[RC_SOUTHERN_SWAMP_SONG_OF_SOARING].eligible = false;
    MM_gPlayState = nullptr;
    textId = 0x0C02;
    load = true;
    MM_GameHooks_ExecuteOnOpenText(&textId, &load);
    MM_gPlayState = play;
    HO1754_ASSERT(RANDO_SAVE_CHECKS[RC_SOUTHERN_SWAMP_SONG_OF_SOARING].eligible, 55,
                  "(c) 0x0C02 with MM_gPlayState NULL did not mark RC_SOUTHERN_SWAMP_SONG_OF_SOARING eligible");
    HO1754_ASSERT(load, 56, "(c) 0x0C02 with MM_gPlayState NULL cleared loadFromMessageTable");

    // (d) 0x1C14 with bank check shuffled and not obtained: load false and bit read.
    Ho1754SetReadBit(RSBS_MM_HINT_SRC_BANK_REWARD, false);
    textId = 0x1C14;
    load = true;
    MM_GameHooks_ExecuteOnOpenText(&textId, &load);
    HO1754_ASSERT(!load, 57, "(d) 0x1C14 with bank check shuffled and unobtained did not clear loadFromMessageTable");
    HO1754_ASSERT(Combo_HintIsRead((uint8_t)GAME_MM, RSBS_MM_HINT_SRC_BANK_REWARD), 58,
                  "(d) 0x1C14 did not mark RSBS_MM_HINT_SRC_BANK_REWARD read");

    // (e) Bank check obtained: load stays true and bit is not set.
    RANDO_SAVE_CHECKS[RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART].obtained = true;
    Ho1754SetReadBit(RSBS_MM_HINT_SRC_BANK_REWARD, false);
    textId = 0x1C14;
    load = true;
    MM_GameHooks_ExecuteOnOpenText(&textId, &load);
    HO1754_ASSERT(load, 59, "(e) 0x1C14 with bank check obtained cleared loadFromMessageTable");
    HO1754_ASSERT(!Combo_HintIsRead((uint8_t)GAME_MM, RSBS_MM_HINT_SRC_BANK_REWARD), 60,
                  "(e) 0x1C14 with bank check obtained marked the hint read");

    // (f) Bank option off: re-run BankSignHint() so registration reflects option 0; 0x1C14 leaves load true.
    RANDO_SAVE_CHECKS[RC_CLOCK_TOWN_WEST_BANK_PIECE_OF_HEART].obtained = false;
    RANDO_SAVE_OPTIONS[RO_HINTS_BANK_SIGN] = 0;
    Rando::MiscBehavior::BankSignHint();
    Ho1754SetReadBit(RSBS_MM_HINT_SRC_BANK_REWARD, false);
    textId = 0x1C14;
    load = true;
    MM_GameHooks_ExecuteOnOpenText(&textId, &load);
    HO1754_ASSERT(load, 61, "(f) 0x1C14 with bank option off cleared loadFromMessageTable");
    HO1754_ASSERT(!Combo_HintIsRead((uint8_t)GAME_MM, RSBS_MM_HINT_SRC_BANK_REWARD), 62,
                  "(f) 0x1C14 with bank option off marked the hint read");
    return 0;
}

// ---- Legs 7-10: Moon Gossip Stones ------------------------------------------

// The 20 stones of the Moon's trials and the mask each describes: z_en_gs.c's
// unk_195 for the ENGS_0 stone placed at (scene, x, z), read off the scene actor
// lists (actor 0xEF), and the mask ITEM_MASK_TRUTH + unk_195 - 1 names.
struct Ho1754MoonStone {
    int16_t sceneId;
    int16_t x;
    int16_t z;
    RandoItemId mask;
};

const Ho1754MoonStone kHo1754MoonStones[20] = {
    { SCENE_LAST_LINK, 0, -1120, RI_MASK_TRUTH },            // unk_195 1
    { SCENE_LAST_LINK, 0, -2280, RI_MASK_KAFEIS_MASK },      // 2
    { SCENE_LAST_LINK, -210, -3180, RI_MASK_ALL_NIGHT },     // 3
    { SCENE_LAST_LINK, 210, -3180, RI_MASK_BUNNY },          // 4
    { SCENE_LAST_LINK, 0, -3720, RI_MASK_KEATON },           // 5
    { SCENE_LAST_DEKU, 761, -1144, RI_MASK_GARO },           // 6
    { SCENE_LAST_DEKU, 780, 0, RI_MASK_ROMANI },             // 7
    { SCENE_LAST_DEKU, 1710, -1140, RI_MASK_CIRCUS_LEADER }, // 8
    { SCENE_LAST_DEKU, 1800, 120, RI_MASK_POSTMAN },         // 9
    { SCENE_LAST_DEKU, 3048, 284, RI_MASK_COUPLE },          // 10
    { SCENE_LAST_GORON, -6780, -1560, RI_MASK_GREAT_FAIRY }, // 11
    { SCENE_LAST_GORON, -3195, -2490, RI_MASK_GIBDO },       // 12
    { SCENE_LAST_GORON, -2985, -2490, RI_MASK_DON_GERO },    // 13
    { SCENE_LAST_GORON, -4995, -2280, RI_MASK_KAMARO },      // 14
    { SCENE_LAST_GORON, -4785, -2280, RI_MASK_CAPTAIN },     // 15
    { SCENE_LAST_ZORA, 9377, -3555, RI_MASK_STONE },         // 16
    { SCENE_LAST_ZORA, 9377, -2901, RI_MASK_BREMEN },        // 17
    { SCENE_LAST_ZORA, 9377, -1788, RI_MASK_BLAST },         // 18
    { SCENE_LAST_ZORA, 9377, -1221, RI_MASK_SCENTS },        // 19
    { SCENE_LAST_ZORA, 9377, -666, RI_MASK_GIANT },          // 20
};

/** The kMmGossipStones row placed at (scene, x, z), or -1. */
int Ho1754StoneRow(int16_t sceneId, int16_t x, int16_t z) {
    for (int i = 0; i < Rando::HintSources::StoneCount(); i++) {
        int16_t rowScene = 0;
        int16_t rowX = 0;
        int16_t rowZ = 0;
        if (Rando::HintSources::StoneAt(i, &rowScene, &rowX, &rowZ) && rowScene == sceneId && rowX == x && rowZ == z) {
            return i;
        }
    }
    return -1;
}

uint16_t Ho1754StoneSource(int row) {
    return (uint16_t)(RSBS_MM_HINT_SRC_STONE_FIRST + row);
}

/** Twenty MM checks with an area each, every area different, in check order. */
bool Ho1754PickMaskChecks(RandoCheckId out[20]) {
    int found = 0;
    for (auto& [id, check] : Rando::StaticData::Checks) {
        if (found == 20) {
            break;
        }
        if (id == RC_UNKNOWN) {
            continue;
        }
        const ComboArea area = Combo_Area_OfCheck((uint8_t)GAME_MM, (uint16_t)id);
        if (area.area == COMBO_AREA_NONE || area.area == COMBO_AREA_POCKET) {
            continue;
        }
        bool seen = false;
        for (int i = 0; i < found; i++) {
            const ComboArea other = Combo_Area_OfCheck((uint8_t)GAME_MM, (uint16_t)out[i]);
            seen = seen || other.area == area.area;
        }
        if (!seen) {
            out[found++] = id;
        }
    }
    return found == 20;
}

/** Freeze a combo record whose first rules word is @p rules1 (the second off). */
void Ho1754FreezeRules1(uint32_t rules1) {
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x17540001u;
    gComboCtx.sharedRandoSettingsHash = 0x17540002u;
    gComboCtx.mmProfileDigest = 0x17540003u;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    ComboItemRulesRecord rules;
    std::memset(&rules, 0, sizeof(rules));
    rules.crossItemFlags = rules1;
    (void)Combo_FreezeComboSettingsEx2(&rec, &rules, 0u);
}

/** Legs 7-9. The caller saved gComboCtx and the crossing store and restores them. */
int Ho1754RunMoonStoneLegs() {
    // Leg 7: the table.
    int rows[20];
    for (int i = 0; i < 20; i++) {
        const Ho1754MoonStone& stone = kHo1754MoonStones[i];
        rows[i] = Ho1754StoneRow(stone.sceneId, stone.x, stone.z);
        HO1754_ASSERT(rows[i] >= 0, 100, "a stone of the Moon's trials is not a row of kMmGossipStones");
        // Catches a row given another stone's mask number (the mask the Resolve leg checks by item).
        HO1754_ASSERT(Rando::HintSources::StoneMoonMask(rows[i]) == (uint8_t)(i + 1), 101,
                      "a Moon stone's mask number is not the unk_195 its placement carries");
    }
    int moonRows = 0;
    for (int i = 0; i < Rando::HintSources::StoneCount(); i++) {
        moonRows += Rando::HintSources::StoneMoonMask(i) != 0 ? 1 : 0;
    }
    HO1754_ASSERT(moonRows == 20, 102, "kMmGossipStones does not carry a mask on exactly 20 rows");
    HO1754_ASSERT(Rando::HintSources::StoneMoonMask(-1) == 0 &&
                      Rando::HintSources::StoneMoonMask(Rando::HintSources::StoneCount()) == 0,
                  103, "StoneMoonMask answers out of range");
    const int notMoon = Ho1754StoneRow(SCENE_ROMANYMAE, -4467, 1198); // Milk Road's stone
    HO1754_ASSERT(notMoon >= 0 && Rando::HintSources::StoneMoonMask(notMoon) == 0, 104,
                  "the Milk Road stone carries a Moon mask");

    // Leg 8: Listed.
    auto save = std::make_unique<SaveContext>();
    Ho1754InitAuthoredSave(save.get());
    u32* const options = save->save.shipSaveInfo.rando.randoSaveOptions;
    HO1754_ASSERT(!Rando::HintSources::Listed(save.get(), Ho1754StoneSource(rows[0])), 105,
                  "a Moon stone is listed with gossip hints and Moon Gossip Stones off");
    options[RO_HINTS_MOON_GOSSIP_STONES] = 1;
    for (int i = 0; i < 20; i++) {
        HO1754_ASSERT(Rando::HintSources::Listed(save.get(), Ho1754StoneSource(rows[i])), 106,
                      "a Moon stone is not listed with Moon Gossip Stones on");
    }
    HO1754_ASSERT(!Rando::HintSources::Listed(save.get(), Ho1754StoneSource(notMoon)), 107,
                  "a stone outside the Moon is listed by Moon Gossip Stones alone");

    // Leg 9: every Moon stone names its own mask's place.
    RandoCheckId checks[20];
    HO1754_ASSERT(Ho1754PickMaskChecks(checks), 108, "fewer than 20 MM checks with 20 different areas");
    RandoSaveCheck* const table = save->save.shipSaveInfo.rando.randoSaveChecks;
    for (int i = 0; i < 20; i++) {
        table[checks[i]].randoItemId = kHo1754MoonStones[i].mask;
        table[checks[i]].shuffled = true;
    }
    for (int i = 0; i < 20; i++) {
        const RandoItemId mask = kHo1754MoonStones[i].mask;
        ComboHintResolution res{};
        HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), Ho1754StoneSource(rows[i]), &res), 110,
                      "a Moon stone did not resolve with Moon Gossip Stones on");
        const ComboArea area = Combo_Area_OfCheck((uint8_t)GAME_MM, (uint16_t)checks[i]);
        if (i == 0) {
            printf("[TEST] mm-hint-options-1754: (9) the Mask of Truth's stone reads \"%s\"\n", res.text);
        }
        // Catches a stone that names another mask, the wrong check, or no area.
        HO1754_ASSERT(res.type == (uint8_t)COMBO_HINT_TYPE_ITEM && res.targetCount == 1 &&
                          res.targets[0].checkGame == (uint8_t)GAME_MM && res.targets[0].check == (uint16_t)checks[i] &&
                          res.targets[0].itemGame == (uint8_t)GAME_MM && res.targets[0].item == (uint16_t)mask &&
                          res.targets[0].area.game == area.game && res.targets[0].area.area == area.area &&
                          res.areaCount == 1 && res.areas[0].area == area.area,
                      111, "a Moon stone's resolution does not name its own mask on its own check and area");
        const std::string wantPlace = std::string("%y") + Combo_Area_Name(area) + "%w...";
        const std::string wantItem = std::string("They say %g") + Rando::StaticData::GetItemName(mask) + "%w";
        HO1754_ASSERT(std::strstr(res.text, wantPlace.c_str()) != nullptr &&
                          std::strncmp(res.text, wantItem.c_str(), wantItem.size()) == 0,
                      112, "a Moon stone's text does not name its own mask and that mask's area");
    }

    // Off, with gossip hints on: the stone gives its free hint, as before the option.
    options[RO_HINTS_MOON_GOSSIP_STONES] = 0;
    options[RO_HINTS_GOSSIP_STONES] = 1;
    {
        ComboHintResolution viaResolve{};
        ComboHintResolution freeStone{};
        const bool a = Rando::HintSources::Resolve(save.get(), Ho1754StoneSource(rows[0]), &viaResolve);
        const bool b =
            Rando::HintSources::ResolveStone(table, save->save.shipSaveInfo.rando.finalSeed, rows[0], &freeStone);
        HO1754_ASSERT(a == b && std::strcmp(viaResolve.text, freeStone.text) == 0, 113,
                      "with Moon Gossip Stones off a Moon stone does not give its free hint");
    }
    options[RO_HINTS_GOSSIP_STONES] = 0;
    options[RO_HINTS_MOON_GOSSIP_STONES] = 1;

    // The Mask of Truth hosted in Ocarina of Time (a crossing row): no MM check holds it.
    table[checks[0]].randoItemId = RI_UNKNOWN;
    Combo_Crossings_Clear();
    ComboCrossing crossing;
    std::memset(&crossing, 0, sizeof(crossing));
    crossing.hostCheck = kHo1754OoTHost;
    crossing.itemClass = (uint16_t)RSBS_ITEMCLASS_PROGRESSION;
    crossing.item.originGame = (uint8_t)GAME_MM;
    crossing.item.id = (uint16_t)RI_MASK_TRUTH;
    const int replaced = Combo_Crossings_Replace(&crossing, 1, nullptr, 0);
    HO1754_ASSERT(replaced == 1, 114, "(9) could not author the OoT-hosted Mask of Truth crossing");
    {
        ComboHintResolution res{};
        HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), Ho1754StoneSource(rows[0]), &res), 115,
                      "(9) the Mask of Truth's stone did not resolve with the mask in Ocarina of Time");
        printf("[TEST] mm-hint-options-1754: (9) Mask of Truth hosted in OoT reads \"%s\"\n", res.text);
        // Catches the crossing host not being taken (no check, or an MM check).
        HO1754_ASSERT(res.targetCount == 1 && res.targets[0].checkGame == (uint8_t)GAME_OOT &&
                          res.targets[0].check == kHo1754OoTHost && res.targets[0].item == (uint16_t)RI_MASK_TRUTH,
                      116, "(9) the Mask of Truth's stone does not name its OoT host");
        HO1754_ASSERT(std::strstr(res.text, "nowhere") == nullptr, 117,
                      "(9) the Mask of Truth hosted in Ocarina of Time is said to be nowhere");
        if (res.targets[0].area.area != COMBO_AREA_NONE) {
            const std::string wantPlace = std::string("%y") + Combo_Area_Name(res.targets[0].area) + "%w";
            HO1754_ASSERT(std::strstr(res.text, wantPlace.c_str()) != nullptr, 118,
                          "(9) the Mask of Truth's stone does not name its OoT host's area");
        }
    }
    Combo_Crossings_Clear();

    // As a shared family (Shared Mask of Truth frozen): hosted in Kakariko Village, then started.
    Ho1754FreezeRules1(RSBS_XITEM_SHARED_TRUTH);
    HO1754_ASSERT(Combo_SharedFamilyArmedBitOf(GAME_MM, (uint16_t)RI_MASK_TRUTH) == RSBS_XITEM_SHARED_TRUTH, 119,
                  "(9) precondition: the frozen Shared Mask of Truth rule does not arm RI_MASK_TRUTH");
    Ho1754AuthorSharedHostRow(kHo1754OoTHost, (uint16_t)RI_MASK_TRUTH, (uint8_t)GAME_MM,
                              (uint8_t)COMBO_AREA_OOT_KAKARIKO_VILLAGE);
    {
        ComboHintResolution res{};
        HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), Ho1754StoneSource(rows[0]), &res), 120,
                      "(9) the Mask of Truth's stone did not resolve with the shared copy in Kakariko Village");
        printf("[TEST] mm-hint-options-1754: (9) shared Mask of Truth in Kakariko reads \"%s\"\n", res.text);
        const ComboArea kakariko = { (uint8_t)GAME_OOT, (uint8_t)COMBO_AREA_OOT_KAKARIKO_VILLAGE };
        const std::string wantPlace = std::string("%y") + Combo_Area_Name(kakariko) + "%w";
        HO1754_ASSERT(res.targetCount == 1 && res.targets[0].checkGame == (uint8_t)GAME_OOT &&
                          res.targets[0].check == kHo1754OoTHost && res.targets[0].area.area == kakariko.area &&
                          std::strstr(res.text, wantPlace.c_str()) != nullptr,
                      121, "(9) the shared Mask of Truth's stone does not name Kakariko Village");
    }
    Ho1754AuthorSharedHostRow(0u, (uint16_t)RI_MASK_TRUTH, (uint8_t)GAME_MM, (uint8_t)COMBO_AREA_POCKET);
    {
        ComboHintResolution res{};
        HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), Ho1754StoneSource(rows[0]), &res), 122,
                      "(9) the Mask of Truth's stone did not resolve for a started shared family");
        printf("[TEST] mm-hint-options-1754: (9) started shared Mask of Truth reads \"%s\"\n", res.text);
        HO1754_ASSERT(res.targetCount == 1 && res.targets[0].checkGame == (uint8_t)GAME_NONE &&
                          res.targets[0].check == 0u && res.targets[0].area.area == (uint8_t)COMBO_AREA_POCKET &&
                          std::strstr(res.text, "inside %yLink's Pocket%w") != nullptr,
                      123, "(9) a started shared Mask of Truth is not in Link's Pocket");
    }
    std::memset(&gComboCtx.comboSharedHosts, 0, sizeof(gComboCtx.comboSharedHosts));

    // Held by no check, in neither game: the plain line, never a place.
    {
        ComboHintResolution res{};
        HO1754_ASSERT(Rando::HintSources::Resolve(save.get(), Ho1754StoneSource(rows[0]), &res), 124,
                      "(9) the Mask of Truth's stone did not resolve with the mask held nowhere");
        printf("[TEST] mm-hint-options-1754: (9) unplaced Mask of Truth reads \"%s\"\n", res.text);
        HO1754_ASSERT(res.targetCount == 1 && res.targets[0].check == 0u && res.areaCount == 0 &&
                          std::strstr(res.text, "is hidden nowhere in this world") != nullptr &&
                          std::strstr(res.text, "%y") == nullptr,
                      125, "(9) a mask no check holds is not given the plain line");
    }
    return 0;
}

// The Moon hook leg's message table: the stone's opening line, its mask line
// (the Mask of Truth's, and the moon hint's id), the purchase line.
MessageTableEntry kHo1754MoonMessageTable[4] = {
    { 0x20D1, 0, kEmptyVanillaMsg, (u32)sizeof(kEmptyVanillaMsg) },
    { 0x20D4, 0, kEmptyVanillaMsg, (u32)sizeof(kEmptyVanillaMsg) },
    { 0x20C0, 0, kEmptyVanillaMsg, (u32)sizeof(kEmptyVanillaMsg) },
    { 0xFFFF, 0, nullptr, 0 },
};

/** Leg 10. `play` is the calloc'd stand-in; the caller restores the save, the
 *  options and MM_gPlayState, and re-runs InitEnGsBehavior. */
int Ho1754RunMoonHookLegs(PlayState* play) {
    static char* textboxSegment[TEXTBOX_SEG_MAX] = {};
    play->msgCtx.messageTableNES = kHo1754MoonMessageTable;
    play->msgCtx.textboxSegment = textboxSegment;
    play->interfaceCtx.bButtonInterfaceDoActionActive = true; // no A-button do-action segment to write
    play->sceneId = SCENE_LAST_LINK;
    MM_gPlayState = play;

    auto player = std::unique_ptr<Player, decltype(&free)>(static_cast<Player*>(calloc(1, sizeof(Player))), &free);
    auto stone = std::unique_ptr<EnGs, decltype(&free)>(static_cast<EnGs*>(calloc(1, sizeof(EnGs))), &free);
    auto other = std::unique_ptr<EnGs, decltype(&free)>(static_cast<EnGs*>(calloc(1, sizeof(EnGs))), &free);
    HO1754_ASSERT(player && stone && other, 130, "could not allocate the stand-in Player and stones");
    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = &player->actor;
    // The Mask of Truth's stone (unk_195 1) where kMmGossipStones has it.
    stone->actor.id = ACTOR_EN_GS;
    stone->actor.params = ENGS_0;
    stone->unk_195 = 1;
    stone->actor.home.pos.x = 0.0f;
    stone->actor.home.pos.z = -1120.0f;
    other->actor.id = ACTOR_EN_GS;
    other->actor.params = ENGS_3;
    other->unk_195 = 1;
    player->talkActor = &stone->actor;
    const int row = Ho1754StoneRow(SCENE_LAST_LINK, 0, -1120);
    HO1754_ASSERT(row >= 0, 131, "the Mask of Truth's stone is not a row of kMmGossipStones");
    const uint16_t source = Ho1754StoneSource(row);

    RandoCheckId checks[20];
    HO1754_ASSERT(Ho1754PickMaskChecks(checks), 132, "fewer than 20 MM checks with 20 different areas");
    Ho1754InitAuthoredSave(&gSaveContext);
    RANDO_SAVE_CHECKS[checks[0]].randoItemId = RI_MASK_TRUTH;
    RANDO_SAVE_CHECKS[checks[0]].shuffled = true;
    RANDO_SAVE_OPTIONS[RO_HINTS_GOSSIP_STONES] = 0;
    RANDO_SAVE_OPTIONS[RO_HINTS_PURCHASEABLE] = 0;
    RANDO_SAVE_OPTIONS[RO_HINTS_MOON_GOSSIP_STONES] = 1;
    Rando::ActorBehavior::InitEnGsBehavior();

    // (a) The Mask of Truth is not needed for a Moon stone; an ENGS_3 stone is left alone.
    HO1754_ASSERT(GameInteractor_Should(VB_GS_CONSIDER_MASK_OF_TRUTH_EQUIPPED, false, stone.get()), 133,
                  "(a) a Moon stone still asks for the Mask of Truth with Moon Gossip Stones on");
    HO1754_ASSERT(!GameInteractor_Should(VB_GS_CONSIDER_MASK_OF_TRUTH_EQUIPPED, false, other.get()), 134,
                  "(a) an ENGS_3 stone was let through by Moon Gossip Stones");

    // (b) The stone continues with the mask hint, which marks its source read.
    Ho1754SetReadBit(source, false);
    HO1754_ASSERT(!GameInteractor_Should(VB_GS_CONTINUE_TEXTBOX, true, stone.get()), 135,
                  "(b) VB_GS_CONTINUE_TEXTBOX kept the vanilla continuation for a Moon stone");
    HO1754_ASSERT(play->msgCtx.currentTextId == 0x20D4, 136, "(b) the Moon stone did not continue with text 0x20D4");
    static const char kSays[] = "They say ";
    HO1754_ASSERT(std::memcmp(&play->msgCtx.font.msgBuf.schar[MESSAGE_HEADER_SIZE], kSays, sizeof(kSays) - 1) == 0, 137,
                  "(b) text 0x20D4 was not loaded with the mask hint");
    HO1754_ASSERT(Combo_HintIsRead((uint8_t)GAME_MM, source), 138, "(b) the Moon stone's source was not marked read");
    HO1754_ASSERT(GameInteractor_Should(VB_GS_CONTINUE_TEXTBOX, true, other.get()), 139,
                  "(b) an ENGS_3 stone's continuation was taken by Moon Gossip Stones");

    // (c) Gossip hints on as well: the opening line stays the table's, the mask hint still follows.
    RANDO_SAVE_OPTIONS[RO_HINTS_GOSSIP_STONES] = 1;
    Rando::ActorBehavior::InitEnGsBehavior();
    u16 textId = 0x20D1;
    bool load = true;
    MM_GameHooks_ExecuteOnOpenText(&textId, &load);
    HO1754_ASSERT(load, 140, "(c) a Moon stone's opening line was replaced by the free hint");
    play->msgCtx.currentTextId = 0;
    HO1754_ASSERT(!GameInteractor_Should(VB_GS_CONTINUE_TEXTBOX, true, stone.get()) &&
                      play->msgCtx.currentTextId == 0x20D4,
                  141, "(c) with gossip hints on a Moon stone did not continue with text 0x20D4");

    // (d) Off: the vanilla verdicts, and 0x20D4 is the table's.
    RANDO_SAVE_OPTIONS[RO_HINTS_GOSSIP_STONES] = 0;
    RANDO_SAVE_OPTIONS[RO_HINTS_MOON_GOSSIP_STONES] = 0;
    Rando::ActorBehavior::InitEnGsBehavior();
    HO1754_ASSERT(!GameInteractor_Should(VB_GS_CONSIDER_MASK_OF_TRUTH_EQUIPPED, false, stone.get()), 142,
                  "(d) with the option off a Moon stone no longer asks for the Mask of Truth");
    HO1754_ASSERT(GameInteractor_Should(VB_GS_CONTINUE_TEXTBOX, true, stone.get()), 143,
                  "(d) with the option off a Moon stone's continuation was taken");
    Ho1754SetReadBit(source, false);
    textId = 0x20D4;
    load = true;
    MM_GameHooks_ExecuteOnOpenText(&textId, &load);
    HO1754_ASSERT(load && !Combo_HintIsRead((uint8_t)GAME_MM, source), 144,
                  "(d) with the option off text 0x20D4 was hooked");

    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = nullptr;
    play->msgCtx.textboxSegment = nullptr;
    return 0;
}

} // namespace

extern "C" int MM_HintOptions1754_RunHeadless(void) {
    printf("[TEST] mm-hint-options-1754: Song of Soaring, Bank Reward and Moon Gossip Stones hint options "
           "(#1754)\n");

    auto ctx = Ship::Context::GetInstance();
    HO1754_ASSERT(ctx != nullptr, 1, "Ship::Context singleton missing - run the shared bring-up first");
    HO1754_ASSERT(ctx->GetConsoleVariables() != nullptr, 1, "ConsoleVariables missing - the legs read CVars");
    HO1754_ASSERT(Combo_CountForeignPlacements() == 0 && Combo_Crossings_Count(GAME_MM) == 0 &&
                      Combo_Crossings_Count(GAME_OOT) == 0,
                  2,
                  "foreign placements or crossings are present at entry - an earlier row left them, and the bank "
                  "and Soaring legs would read them");
    // #1839: nor a shared-pair host row, which leg 3b authors and the Soaring
    // location reads after the crossing store.
    HO1754_ASSERT(gComboCtx.comboSharedHosts.rows[0].farGame == (uint8_t)GAME_NONE, 2,
                  "a shared-pair host row is present at entry - an earlier row left it, and the Soaring legs would "
                  "read it");

    auto saved = std::make_unique<uint8_t[]>(sizeof(gSaveContext));
    std::memcpy(saved.get(), &gSaveContext, sizeof(gSaveContext));
    // Leg 3b freezes a combo record and authors shared-pair host rows: the whole
    // combo context goes back afterwards.
    auto savedCombo = std::make_unique<ComboContext>();
    std::memcpy(savedCombo.get(), &gComboCtx, sizeof(ComboContext));
    PlayState* const savedPlay = MM_gPlayState;
    const bool savedSoaringRead = Ho1754GetReadBit(RSBS_MM_HINT_SRC_SONG_OF_SOARING);
    const bool savedBankRead = Ho1754GetReadBit(RSBS_MM_HINT_SRC_BANK_REWARD);
    const Ho1754SavedKey savedKeys[] = {
        Ho1754SavedKey(kBankThresholdCVar),
        Ho1754SavedKey(Rando::StaticData::Options[RO_HINTS_SONG_OF_SOARING].cvar),
        Ho1754SavedKey(Rando::StaticData::Options[RO_HINTS_BANK_SIGN].cvar),
        Ho1754SavedKey(Rando::StaticData::Options[RO_HINTS_MOON_GOSSIP_STONES].cvar),
    };
    // Leg 9 authors crossing rows: the store goes back to empty, frozen as it was.
    const bool savedCrossingsFrozen = Combo_Crossings_IsFrozen();

    PlayState* play = static_cast<PlayState*>(calloc(1, sizeof(PlayState)));
    int rc = 1;
    if (play != nullptr) {
        rc = Ho1754RunDescriptorLeg();
        if (rc == 0) {
            rc = Ho1754RunListedAndResolverLegs();
        }
        if (rc == 0) {
            rc = Ho1754RunSharedHostLeg();
            std::memcpy(&gComboCtx, savedCombo.get(), sizeof(ComboContext));
        }
        if (rc == 0) {
            rc = Ho1754RunHookLegs(play);
        }
        if (rc == 0) {
            rc = Ho1754RunMoonStoneLegs();
            std::memcpy(&gComboCtx, savedCombo.get(), sizeof(ComboContext));
        }
        if (rc == 0) {
            rc = Ho1754RunMoonHookLegs(play);
        }
    } else {
        printf("[TEST] FAIL(1): mm-hint-options-1754: could not allocate stand-in PlayState\n");
    }

    // ---- Cleanup (runs on pass and on fail) --------------------------------
    std::memcpy(&gSaveContext, saved.get(), sizeof(gSaveContext));
    MM_gPlayState = savedPlay;
    for (const Ho1754SavedKey& key : savedKeys) {
        key.Restore();
    }
    std::memcpy(&gComboCtx, savedCombo.get(), sizeof(ComboContext));
    Ho1754SetReadBit(RSBS_MM_HINT_SRC_SONG_OF_SOARING, savedSoaringRead);
    Ho1754SetReadBit(RSBS_MM_HINT_SRC_BANK_REWARD, savedBankRead);
    Combo_Crossings_Clear();
    if (savedCrossingsFrozen) {
        (void)Combo_Crossings_Replace(nullptr, 0, nullptr, 0);
    }
    Rando::ActorBehavior::InitEnTimeTagBehavior();
    Rando::MiscBehavior::BankSignHint();
    Rando::ActorBehavior::InitEnGsBehavior();
    free(play);

    if (rc != 0) {
        return rc;
    }
    printf("[TEST] mm-hint-options-1754: PASS (descriptors LIVE under Hints, Listed/Resolve/Legacy parity hold, "
           "the OoT-hosted and started shared Song of Soaring are named, EnTimeTag and BankSignHint OnOpenText hooks "
           "pass all six legs, each of the 20 Moon stones names its own mask's place in either game and its hooks "
           "follow the option)\n");
    return 0;
}

#endif /* RSBS_SINGLE_EXECUTABLE */
