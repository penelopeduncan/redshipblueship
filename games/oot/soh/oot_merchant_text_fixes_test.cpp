/**
 * @file oot_merchant_text_fixes_test.cpp
 * @brief #1749 / #1917: Ship of Harkinian's merchant and Skulltula house text fixes in
 *        Ocarina of Time's randomizer. Row OoTMerchantTextFixes (CTest label `rando`),
 *        dispatch `oot-merchant-text-fixes` in src/common/test_runner.cpp; the bring-up
 *        is scrub-text-hint-setting's (OTRGlobals' randomizer context), and one
 *        generation gives the row a context to place items in (H9 makes a second).
 *
 * Every builder below is the REAL OnOpenText builder (Messages/MerchantMessages.cpp,
 * Messages/StaticHints.cpp), called as its hook calls it, over a stub play state; the
 * text is read back from the font it loaded, every line break (0x01) read as a space,
 * so no search depends on where AutoFormat broke a line.
 *
 *  B  THE LAST MAGIC BEAN (SoH 14b464bab, upstream PR 6444). Merchants unshuffled,
 *     Skip Planting Beans off, the randomizer's real vanilla-behaviour handler
 *     registered as a randomizer load registers it.
 *       B1 the tenth bean (BEANS_BOUGHT 9) with 99 rupees: the eligibility hook says
 *          yes. Red without the BEANS_BOUGHT == 9 arm (99 >= 100 is false).
 *       B2 control: with 98 rupees it says no.
 *       B3 the real OoT_EnMs_Sell, Link holding the bean, charges 99. Red without the
 *          VB_MAGIC_BEAN_SALESMAN_TAKE_MONEY hook or its guard in z_en_ms.c (100, or
 *          199 with the guard gone and the hook kept).
 *       B4 control: the fourth bean (BEANS_BOUGHT 3) charges its own 40.
 *  T  THE LAST BEAN'S TEXT, same commit, in each language.
 *       T-EN the first box wraps: a line break before the first box break. Red with
 *            Format(), which wraps nothing.
 *       T-DE the choice opens green on "Ja", then "Nein". Red with the stray '&'
 *            (a line break between the choice code and its colour).
 *       T-FR " pour" is white, and the choices are "Acheter" then "Ne pas acheter".
 *            Red with "%g pour" and the fused "AcheterNe pas acheter".
 *  C  THE CARPET SALESMAN (SoH b728e671b, upstream PR 6605). Merchants all shuffled.
 *       C1 his item bought: the builder leaves the ROM's text (it loads nothing). Red:
 *          an empty message was loaded.
 *       C2 control, not bought: the builder loads his offer, so the #800 early
 *          return is not what C1 sees.
 *  M  A MERCHANT'S DISGUISED ICE TRAP (SoH 6c47bb970, upstream PR 7545). Medigoron
 *     holds an ice trap with a pinned one-word trick name; Merchant Hint Text on.
 *       M1 it looks like the Water Temple Boss Key: the name is blue (0x43). Red:
 *          green, the old fixed colour.
 *       M2 it looks like a Progressive Hookshot: the name is green, the disguise's own
 *          colour, so M1's blue comes from the disguise.
 *  K  A SKULLTULA HOUSE REWARD'S ICE TRAP (same commit). The 10 Skulltula reward and
 *     the 100 reward hold an ice trap that looks like the Fire Temple Boss Key.
 *       K1 the 10 reward, in English, German and French: the trick name in red (0x41),
 *          and no "Ice Trap" / "Eisfalle" / "Glace". Red: "Ice Trap" in green.
 *       K2 the 100 reward, in English: the same.
 *       K3 the 100 reward's override removed: "Ice Trap" in green, as before, and the
 *          builder created no override (find, not operator[]).
 *  H  HINT CLARITY FOR ITEM HINTS (#1746, SoH ca38dba19, upstream PR 6477, and f35f134c9).
 *     The generated world reads as this build's generator (H0). A Progressive Hookshot
 *     at Medigoron, the 10 Skulltula reward and a Lost Woods scrub:
 *       H1 a gossip stone's item hint at Clear is the hookshot's hint text ("a Hookshot"),
 *          not article + item-table name. H2 at Ambiguous: its first ambiguous name.
 *       H3 an ice trap disguised as the Water Temple Boss Key, named "Zorbkey" (in no
 *          table, no stored article): the bare trick name at Clear, never after the boss
 *          key's "the" (SoH 404ec05fc); the boss key's ambiguous name at Ambiguous, never
 *          "Ice".
 *       H4 Medigoron offers the hint text. H5 his mysterious offer has "a ".
 *       H6 the 10 reward names the hint text without "my" (English and German).
 *       H7 the scrub's offer has no "a " of its own before the hint text.
 *       H10-H14 ARTICLES OF TRICK NAMES (SoH 404ec05fc, upstream PR 7044): a trap
 *          disguised as a Deku Shield under the table's "Ordon Shield".
 *       H10 its stored article: the item hint at Clear reads "an Ordon Shield" (red:
 *           "a Ordon Shield", the disguise's article), "einen Ordon-Schild", "un
 *           Bouclier de Toal".
 *       H11 Medigoron (a sentence merchant) offers "an Ordon Shield" in English, and the
 *           German and French names with their articles.
 *       H12 loaded without a stored article: (a) an override with the name only, (b) a
 *           spoiler document without "trickArticle", both read "an Ordon Shield" (the
 *           table's article for the stored name; red: the bare name); (c) the same
 *           document with "trickArticle": "the " reads "the Ordon Shield" (the key is
 *           read and beats the lookup); (d) a French document's name, stored in all three
 *           slots, reads "un Bouclier de Toal" (the article found in the table's French slot).
 *       H13 a Green Rupee disguise named "One Ruby" reads "One Ruby", not "a One Ruby".
 *       H14 GetIceTrapName keeps an empty article slot empty: "Gilded Sword" (Master
 *           Sword) has no French article (red: the English "the " filled in).
 *       H15 A SHOP SHELF'S BARE NAME (SoH 072838613, upstream PR 6522): a Progressive Hookshot on a
 *           Kokiri Shop shelf and on a Kakariko Bazaar shelf, at Clear and at Ambiguous: both offers
 *           name "Progressive Hookshot". Red without SCENE_TEST01 in Location::IsShop: the bazaar's
 *           shelves are tabled under that scene, so the bazaar shelf read the hint text.
 *       H8 the same world stamped by generator 7: every text as before (item-table
 *          name, no clarity, "my", the scrub's "a "); a trap with a stored article
 *          still reads its bare trick name in the item hint and at Medigoron.
 *       H9 then, with that generator 7 stamp resident, a new world is generated: it
 *          reads as this generator (the hideout its own area, the hint text).
 *  G  THE GET-ITEM SKIP'S CATEGORY (SoH 77f288351, upstream PR 6466), a source anchor:
 *     inside RandomizerOnPlayerUpdateForRCQueueHandler (hook_handlers.cpp) the junk-only
 *     animation skip reads Randomizer_AdjustItemCategory once and the raw
 *     getItemEntry.getItemCategory nowhere. Red with upstream's pre-image.
 *
 * Everything a leg changes (save, options, placements, overrides, the Mysterious
 * Shuffle key, the play state pointer, the current game) is put back.
 */
#ifdef RSBS_SINGLE_EXECUTABLE

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

#include <libultraship/bridge.h>

#include "soh/OTRGlobals.h"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/item_location.h"
#include "soh/Enhancements/randomizer/item_override.h"
#include "soh/Enhancements/randomizer/3drando/shops.hpp" // the trick name table (SoH 404ec05fc, H10-H14)
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/Enhancements/custom-message/CustomMessageTypes.h"

#include "context.h"       // src/common: Context_GetCurrentGame, Context_SetCurrentGame, gComboCtx (#1746)
#include "foreign_items.h" // src/common: the resident world's generator stamp (#1746)
#include "combo_area.h"    // src/common: COMBO_AREA_OOT_THIEVES_HIDEOUT (#1749, H9)
#include "game.h"

// At file scope, not inside an extern "C" block (see oot_shared_kokiri_sword_test.cpp).
#include <z64.h>
extern "C" {
#include <macros.h>
#include <functions.h>
#include <variables.h>
#include "src/overlays/actors/ovl_En_Ms/z_en_ms.h"
extern SaveContext gSaveContext;
extern PlayState* OoT_gPlayState;
// z_en_ms.c: the bean salesman's sale action (external linkage there).
void OoT_EnMs_Sell(EnMs* thisx, PlayState* play);
}

// 3drando/menu.cpp: the headless generation bridge every rando row uses.
extern "C" int Rando_HeadlessSeedTest(const char* seedStr);
// HintAreaOoT.cpp (#1169 XW7): RandomizerArea `ra` in the OoT half of the shared vocabulary, behind the
// vintage gate (#1749, H9).
extern "C" uint8_t OoT_HintArea_ComboAreaOfRandomizerArea(int ra);
// Messages/MerchantMessages.cpp: the scrub offer's English text under the live settings (#1746 H7).
extern "C" int OoT_Rando_ScrubOfferText(uint16_t rc, char* out, size_t cap);
// Messages/MerchantMessages.cpp: a shop shelf's offer, as BuildShopMessage builds it (#1749 H15).
extern "C" int OoT_Rando_ShopOfferText(uint16_t rc, int bought, int confirm, int mysterious, char* out, size_t cap);
// hook_handlers.cpp: the handler RandomizerRegisterHooks registers on a randomizer load.
void RandomizerOnVanillaBehaviorHandler(GIVanillaBehavior id, bool* should, va_list originalArgs);
// Messages/MerchantMessages.cpp and Messages/StaticHints.cpp: the OnOpenText builders.
void BuildBeanGuyMessage(uint16_t* textId, bool* loadFromMessageTable);
void BuildMedigoronMessage(uint16_t* textId, bool* loadFromMessageTable);
void BuildCarpetGuyMessage(uint16_t* textId, bool* loadFromMessageTable);
void BuildSkulltulaPeopleMessage(uint16_t* textId, bool* loadFromMessageTable);
void Build100SkullsHintMessage(uint16_t* textId, bool* loadFromMessageTable);

namespace {

int sMtfFailures = 0;

void MtfFail(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    printf("[TEST] oot-merchant-text-fixes: FAIL: ");
    vprintf(fmt, args);
    printf("\n");
    va_end(args);
    sMtfFailures++;
}

#define MTF_CHECK(cond, ...)      \
    do {                          \
        if (!(cond)) {            \
            MtfFail(__VA_ARGS__); \
        }                         \
    } while (0)

/** A hook type's registry set aside for a scope (oot_time_travel_sword_test.cpp). */
template <typename H> struct MtfHooksAside {
    decltype(GameInteractor::RegisteredGameHooks<H>::functions) functions;
    decltype(GameInteractor::RegisteredGameHooks<H>::functionsForFilter) filters;
    MtfHooksAside() {
        functions.swap(GameInteractor::RegisteredGameHooks<H>::functions);
        filters.swap(GameInteractor::RegisteredGameHooks<H>::functionsForFilter);
    }
    ~MtfHooksAside() {
        functions.swap(GameInteractor::RegisteredGameHooks<H>::functions);
        filters.swap(GameInteractor::RegisteredGameHooks<H>::functionsForFilter);
    }
};

const char* const kMtfTrickName = "Zorbkey"; // one short word: no line break can fall inside it
const uint32_t kMtfUnloaded = 0xA5A5A5A5u;   // the font's length before a builder runs

/** A colour control code as AutoFormat writes it (CustomMessageManager.h's QM_ codes). */
std::string MtfColour(char code) {
    return std::string{ '\x05', code };
}

/** Whether `word` is inside a run of `text` coloured `code` (up to the next colour code). #1746: in a world this
 *  generator made a merchant's and the Skulltula house's name brings its article ("the Zorbkey"), and a line break
 *  may fall after the article, so the name is looked for in the coloured run, not right after the code. */
bool MtfColoured(const std::string& text, char code, const std::string& word) {
    const std::string colour = MtfColour(code);
    for (size_t at = text.find(colour); at != std::string::npos; at = text.find(colour, at + 1)) {
        const size_t start = at + colour.size();
        const size_t end = text.find('\x05', start);
        if (text.substr(start, end == std::string::npos ? std::string::npos : end - start).find(word) !=
            std::string::npos) {
            return true;
        }
    }
    return false;
}

bool MtfHas(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

/** @p raw with every line break ('\x01') the message box put in read as a space. */
std::string MtfSpaced(const char* raw) {
    std::string text = raw;
    for (char& c : text) {
        if (c == '\x01') {
            c = ' ';
        }
    }
    return text;
}

struct MtfLoad {
    bool fromTable;   // the builder left the ROM's text
    uint32_t length;  // the font's length afterwards
    std::string raw;  // the loaded bytes
    std::string text; // the same, every line break a space
};

/** Runs @p builder as its OnOpenText hook would for @p textId in @p language. */
MtfLoad MtfRun(void (*builder)(uint16_t*, bool*), uint16_t textId, PlayState* play, u8 language) {
    Font& font = play->msgCtx.font;
    std::memset(font.msgBuf, 0, sizeof(font.msgBuf));
    font.msgLength = kMtfUnloaded;
    gSaveContext.language = language;
    bool load = true;
    builder(&textId, &load);
    MtfLoad out;
    out.fromTable = load;
    out.length = font.msgLength;
    if (!load && font.msgLength <= sizeof(font.msgBuf)) {
        out.raw.assign(font.msgBuf, font.msgLength);
    }
    out.text = out.raw;
    for (char& c : out.text) {
        if (c == '\x01') {
            c = ' ';
        }
    }
    return out;
}

/** An item location's placement and override, put back on scope exit. */
struct MtfSavedCheck {
    Rando::Context& world;
    RandomizerCheck rc;
    RandomizerGet placed;
    bool hadOverride;
    Rando::ItemOverride priorOverride;
    MtfSavedCheck(Rando::Context& w, RandomizerCheck check)
        : world(w), rc(check), placed(w.GetItemLocation(check)->GetPlacedRandomizerGet()),
          hadOverride(w.overrides.count(check) != 0) {
        if (hadOverride) {
            priorOverride = w.overrides[check];
        }
    }
    ~MtfSavedCheck() {
        world.GetItemLocation(rc)->SetPlacedItem(placed);
        if (hadOverride) {
            world.overrides[rc] = priorOverride;
        } else {
            world.overrides.erase(rc);
        }
    }
};

/** Places an ice trap at @p rc that looks like @p looksLike, named kMtfTrickName. */
void MtfPlaceTrap(Rando::Context& world, RandomizerCheck rc, RandomizerGet looksLike) {
    world.GetItemLocation(rc)->SetPlacedItem(RG_ICE_TRAP);
    world.overrides[rc] = Rando::ItemOverride(rc, looksLike);
    world.overrides[rc].SetTrickName(Text{ kMtfTrickName, kMtfTrickName, kMtfTrickName });
}

// ---- B: the last bean's price ------------------------------------------------------------------

void MtfCheckBeanPrice(EnMs* enMs, PlayState* play) {
    MtfHooksAside<GameInteractor::OnVanillaBehavior> asideVb;
    const HOOK_ID vbHook = GameInteractor::Instance->RegisterGameHook<GameInteractor::OnVanillaBehavior>(
        RandomizerOnVanillaBehaviorHandler);

    // B1 / B2: his "Yes" on the tenth bean, OoT_EnMs_Talk's own default (rupees >= 100).
    BEANS_BOUGHT = 9;
    gSaveContext.rupees = 99;
    const bool eligible99 =
        GameInteractor_Should(VB_BE_ELIGIBLE_FOR_MAGIC_BEANS_PURCHASE, gSaveContext.rupees >= 100, enMs);
    gSaveContext.rupees = 98;
    const bool eligible98 =
        GameInteractor_Should(VB_BE_ELIGIBLE_FOR_MAGIC_BEANS_PURCHASE, gSaveContext.rupees >= 100, enMs);
    printf("[TEST] B1/B2: the tenth bean is offered for 99 rupees: %d, for 98: %d\n", eligible99 ? 1 : 0,
           eligible98 ? 1 : 0);
    MTF_CHECK(eligible99, "B1: with 99 rupees the salesman refuses the last bean his text sells for 99");
    MTF_CHECK(!eligible98, "B2: with 98 rupees the salesman sells the last bean");

    // B3 / B4: the sale, Link holding the bean (his parent set). No play state, so
    // OoT_Rupees_ChangeBy charges gSaveContext.rupees directly.
    OoT_gPlayState = nullptr;
    BEANS_BOUGHT = 9;
    gSaveContext.rupees = 99;
    gSaveContext.ship.stats.count[COUNT_RUPEES_SPENT] = 0;
    enMs->actor.parent = &enMs->actor;
    OoT_EnMs_Sell(enMs, play);
    const uint32_t charged9 = gSaveContext.ship.stats.count[COUNT_RUPEES_SPENT];
    const s16 left9 = gSaveContext.rupees;

    BEANS_BOUGHT = 3;
    gSaveContext.rupees = 40;
    gSaveContext.ship.stats.count[COUNT_RUPEES_SPENT] = 0;
    enMs->actor.parent = &enMs->actor;
    OoT_EnMs_Sell(enMs, play);
    const uint32_t charged3 = gSaveContext.ship.stats.count[COUNT_RUPEES_SPENT];
    OoT_gPlayState = play;
    printf("[TEST] B3/B4: the tenth bean charged %u (left %d), the fourth %u\n", (unsigned)charged9, (int)left9,
           (unsigned)charged3);
    MTF_CHECK(charged9 == 99 && left9 == 0, "B3: the last bean charged %u rupees (left %d), want 99 (left 0)",
              (unsigned)charged9, (int)left9);
    MTF_CHECK(charged3 == 40, "B4: the fourth bean charged %u rupees, want its own 40", (unsigned)charged3);

    GameInteractor::Instance->UnregisterGameHook<GameInteractor::OnVanillaBehavior>(vbHook);
}

// ---- T: the last bean's text -------------------------------------------------------------------

void MtfCheckBeanText(PlayState* play) {
    const MtfLoad en = MtfRun(BuildBeanGuyMessage, TEXT_BEAN_SALESMAN_BUY_FOR_100, play, LANGUAGE_ENG);
    const size_t firstBox = en.raw.find('\x04');
    const size_t firstBreak = en.raw.find('\x01');
    printf("[TEST] T-EN: %u byte(s), first line break at %d, first box break at %d\n", (unsigned)en.raw.size(),
           firstBreak == std::string::npos ? -1 : (int)firstBreak, firstBox == std::string::npos ? -1 : (int)firstBox);
    MTF_CHECK(!en.fromTable && firstBox != std::string::npos && firstBreak < firstBox,
              "T-EN: the last bean's first box is not wrapped (it overflows its line)");
    MTF_CHECK(MtfHas(en.text, "99 Rupees"), "T-EN: the last bean's text does not name 99 Rupees");

    const MtfLoad de = MtfRun(BuildBeanGuyMessage, TEXT_BEAN_SALESMAN_BUY_FOR_100, play, LANGUAGE_GER);
    MTF_CHECK(MtfHas(de.text, "\x1B" + MtfColour('\x42') + "Ja Nein"),
              "T-DE: the choice does not open green on \"Ja\" then \"Nein\" (a stray line break after the choice "
              "code?)");

    const MtfLoad fr = MtfRun(BuildBeanGuyMessage, TEXT_BEAN_SALESMAN_BUY_FOR_100, play, LANGUAGE_FRA);
    MTF_CHECK(MtfHas(fr.text, "magique" + MtfColour('\0') + " pour"),
              "T-FR: \" pour\" after the bean's name is not white");
    MTF_CHECK(MtfHas(fr.text, "\x1B" + MtfColour('\x42') + "Acheter Ne pas acheter"),
              "T-FR: the choices are not \"Acheter\" then \"Ne pas acheter\", green");
}

// ---- C: the carpet salesman --------------------------------------------------------------------

void MtfCheckCarpet(PlayState* play) {
    Flags_SetRandomizerInf(RAND_INF_MERCHANTS_CARPET_SALESMAN);
    const MtfLoad bought = MtfRun(BuildCarpetGuyMessage, TEXT_CARPET_SALESMAN_1, play, LANGUAGE_ENG);
    Flags_UnsetRandomizerInf(RAND_INF_MERCHANTS_CARPET_SALESMAN);
    const MtfLoad offer = MtfRun(BuildCarpetGuyMessage, TEXT_CARPET_SALESMAN_1, play, LANGUAGE_ENG);
    printf("[TEST] C1/C2: bought: from the table %d (length 0x%X); not bought: from the table %d, %u byte(s)\n",
           bought.fromTable ? 1 : 0, (unsigned)bought.length, offer.fromTable ? 1 : 0, (unsigned)offer.raw.size());
    MTF_CHECK(bought.fromTable && bought.length == kMtfUnloaded,
              "C1: with his item bought the carpet salesman's builder loaded a message of length %u (blank text) "
              "instead of leaving the ROM's",
              (unsigned)bought.length);
    MTF_CHECK(!offer.fromTable && MtfHas(offer.text, "Rupees"),
              "C2: with his item not bought the carpet salesman's builder did not load his offer");
}

// ---- M: a merchant's disguised ice trap ----------------------------------------------------------

void MtfCheckMerchantTrap(Rando::Context& world, PlayState* play) {
    MtfSavedCheck saved(world, RC_GC_MEDIGORON);

    MtfPlaceTrap(world, RC_GC_MEDIGORON, RG_WATER_TEMPLE_BOSS_KEY);
    const MtfLoad blue = MtfRun(BuildMedigoronMessage, TEXT_MEDIGORON, play, LANGUAGE_ENG);
    MTF_CHECK(!blue.fromTable && MtfHas(blue.text, kMtfTrickName),
              "M1: Medigoron's offer does not name the trap's trick name");
    MTF_CHECK(MtfColoured(blue.text, '\x43', kMtfTrickName),
              "M1: a trap disguised as the Water Temple Boss Key is not named in blue (the old fixed green?)");
    MTF_CHECK(!MtfHas(blue.text, "Ice Trap"), "M1: Medigoron's offer names the trap as an Ice Trap");

    MtfPlaceTrap(world, RC_GC_MEDIGORON, RG_PROGRESSIVE_HOOKSHOT);
    const MtfLoad green = MtfRun(BuildMedigoronMessage, TEXT_MEDIGORON, play, LANGUAGE_ENG);
    MTF_CHECK(MtfColoured(green.text, '\x42', kMtfTrickName),
              "M2: a trap disguised as a Progressive Hookshot is not named in the hookshot's green");
}

// ---- K: a Skulltula house reward's ice trap --------------------------------------------------------

void MtfCheckSkulltulaTrap(Rando::Context& world, PlayState* play, Actor* talkActor) {
    MtfSavedCheck saved10(world, RC_KAK_10_GOLD_SKULLTULA_REWARD);
    MtfSavedCheck saved100(world, RC_KAK_100_GOLD_SKULLTULA_REWARD);
    MtfPlaceTrap(world, RC_KAK_10_GOLD_SKULLTULA_REWARD, RG_FIRE_TEMPLE_BOSS_KEY);
    MtfPlaceTrap(world, RC_KAK_100_GOLD_SKULLTULA_REWARD, RG_FIRE_TEMPLE_BOSS_KEY);

    talkActor->params = 1; // the cursed man of the 10 reward
    const struct {
        u8 language;
        const char* name;
        const char* trapWord; // the Ice Trap's own name in that language (item_list.cpp)
    } kLanguages[] = {
        { LANGUAGE_ENG, "English", "Ice Trap" },
        { LANGUAGE_GER, "German", "Eisfalle" },
        { LANGUAGE_FRA, "French", "Glace" },
    };
    for (const auto& l : kLanguages) {
        const MtfLoad ten = MtfRun(BuildSkulltulaPeopleMessage, TEXT_SKULLTULA_PEOPLE_IM_CURSED, play, l.language);
        MTF_CHECK(!ten.fromTable && MtfHas(ten.text, kMtfTrickName),
                  "K1 (%s): the 10 reward's text does not name the trap's trick name", l.name);
        // Red only from the item: the text's own colours are yellow and white. Searched apart from the
        // name, because the French text puts the name in brackets after the colour.
        MTF_CHECK(MtfHas(ten.text, MtfColour('\x41')),
                  "K1 (%s): the trap disguised as the Fire Temple Boss Key is not coloured red", l.name);
        MTF_CHECK(!MtfHas(ten.text, l.trapWord), "K1 (%s): the 10 reward's text gives the trap away as \"%s\"", l.name,
                  l.trapWord);
    }

    const MtfLoad hundred =
        MtfRun(Build100SkullsHintMessage, TEXT_SKULLTULA_PEOPLE_MAKE_YOU_VERY_RICH, play, LANGUAGE_ENG);
    MTF_CHECK(!hundred.fromTable && MtfColoured(hundred.text, '\x41', kMtfTrickName) &&
                  !MtfHas(hundred.text, "Ice Trap"),
              "K2: the 100 reward's text does not name the trap by its trick name in red");

    world.overrides.erase(RC_KAK_100_GOLD_SKULLTULA_REWARD);
    const MtfLoad bare =
        MtfRun(Build100SkullsHintMessage, TEXT_SKULLTULA_PEOPLE_MAKE_YOU_VERY_RICH, play, LANGUAGE_ENG);
    const size_t created = world.overrides.count(RC_KAK_100_GOLD_SKULLTULA_REWARD);
    MTF_CHECK(MtfColoured(bare.text, '\x42', "Ice"),
              "K3: a trap with no override is not named \"Ice Trap\" in green as before");
    MTF_CHECK(created == 0, "K3: reading the 100 reward's text created an override for it");
}

// ---- G: the get-item skip's category (source anchor) -----------------------------------------------

std::string MtfReadSource(const char* sourceDir, const char* relative) {
    if (sourceDir == nullptr) {
        return std::string();
    }
    std::ifstream in(std::string(sourceDir) + "/" + relative, std::ios::binary);
    if (!in) {
        return std::string();
    }
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

/** The body of the function whose definition starts with @p signature, up to the first
 *  closing brace at column 0; empty when the signature is missing. */
std::string MtfFunctionBody(const std::string& text, const char* signature) {
    const size_t at = text.find(signature);
    if (at == std::string::npos) {
        return std::string();
    }
    const size_t end = text.find("\n}", at);
    return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

int MtfCount(const std::string& text, const char* needle) {
    int n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) {
        n++;
    }
    return n;
}

void MtfCheckGetItemCategory(const char* sourceDir) {
    const std::string hooks = MtfReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/hook_handlers.cpp");
    const std::string drain = MtfFunctionBody(hooks, "void RandomizerOnPlayerUpdateForRCQueueHandler() {");
    MTF_CHECK(!drain.empty(), "G: RandomizerOnPlayerUpdateForRCQueueHandler is not readable under RSBS_SOURCE_DIR");
    MTF_CHECK(MtfCount(drain, "GetItemCategory getItemCategory = Randomizer_AdjustItemCategory(getItemEntry);") == 1,
              "G: the queue drain does not read the adjusted item category once");
    MTF_CHECK(MtfCount(drain, "getItemEntry.getItemCategory") == 0,
              "G: the queue drain still judges the get-item skip by the raw item category");
    MTF_CHECK(MtfCount(drain, "getItemCategory == ITEM_CATEGORY_LESSER") == 1,
              "G: the junk-only skip does not test the adjusted category for lesser items");
}

/** The options the legs set, put back on scope exit. */
struct MtfSavedOption {
    Rando::Context& world;
    RandomizerSettingKey key;
    uint8_t value;
    MtfSavedOption(Rando::Context& w, RandomizerSettingKey k) : world(w), key(k), value(w.GetOption(k).Get()) {
    }
    ~MtfSavedOption() {
        world.GetOption(key).Set(value);
    }
};

// ---- H: Hint Clarity for item hints (#1746, SoH ca38dba19, upstream PR 6477) ------------------------

/** The run of `text` coloured `code` that holds `word`, or "" (MtfColoured's search, returning the run). */
std::string MtfColouredRun(const std::string& text, char code, const std::string& word) {
    const std::string colour = MtfColour(code);
    for (size_t at = text.find(colour); at != std::string::npos; at = text.find(colour, at + 1)) {
        const size_t start = at + colour.size();
        const size_t end = text.find('\x05', start);
        const std::string run = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (run.find(word) != std::string::npos) {
            return run;
        }
    }
    return std::string();
}

/** An OoT item hint's name for check `rc` under Hint Clarity `clarity`, in `language`, through Hint::GetItemName
 *  (GetItemHintText's gate). The hint is made at Clear, so its name draw takes the first entry of each list. */
std::string MtfItemHintName(Rando::Context& world, RandomizerCheck rc, uint8_t clarity,
                            uint8_t language = LANGUAGE_ENG) {
    Rando::ItemLocation* loc = world.GetItemLocation(rc);
    const Rando::ItemLocation savedLoc = *loc; // the hint marks the check hinted; put that back
    world.GetOption(RSK_HINT_CLARITY).Set(RO_HINT_CLARITY_CLEAR);
    const Rando::Hint hint(RH_NONE, HINT_TYPE_ITEM, std::vector<RandomizerHintTextKey>{},
                           std::vector<RandomizerCheck>{ rc }, std::vector<RandomizerArea>{ RA_GORON_CITY });
    world.GetOption(RSK_HINT_CLARITY).Set(clarity);
    const std::string name = hint.GetItemName(0).GetForLanguage(language, MF_CLEAN);
    world.GetOption(RSK_HINT_CLARITY).Set(RO_HINT_CLARITY_CLEAR);
    *loc = savedLoc;
    return name;
}

/** The trick name table's entry named `english` for a trap that looks like `looksLike` (3drando/shops.cpp), its name
 *  filled as GetIceTrapName stores it; an empty name when the table has none (the caller fails on that). */
Rando::Traps::TrickName MtfTableTrickName(RandomizerGet looksLike, const char* english) {
    for (const Rando::Traps::TrickName& entry : GetIceTrapNames(static_cast<uint16_t>(looksLike))) {
        if (entry.name.english == english) {
            Rando::Traps::TrickName found = entry;
            found.name.FillMissingTranslations();
            return found;
        }
    }
    return Rando::Traps::TrickName{};
}

/** Places an ice trap at `rc` that looks like `looksLike`, named `trick`; its article stored only if `withArticle`. */
void MtfPlaceNamedTrap(Rando::Context& world, RandomizerCheck rc, RandomizerGet looksLike,
                       const Rando::Traps::TrickName& trick, bool withArticle) {
    world.GetItemLocation(rc)->SetPlacedItem(RG_ICE_TRAP);
    world.overrides[rc] = Rando::ItemOverride(rc, looksLike);
    world.overrides[rc].SetTrickName(trick.name);
    if (withArticle) {
        world.overrides[rc].SetTrickArticle(trick.article);
    }
}

/** Medigoron's offer in `language`, every line break a space. */
std::string MtfMedigoronText(PlayState* play, u8 language) {
    return MtfRun(BuildMedigoronMessage, TEXT_MEDIGORON, play, language).text;
}

/** `text` without spaces, line and box breaks, and colour codes: AutoFormat may break a line after the hyphen of
 *  "Ordon-Schild" (inserting a break, not replacing a space), and a box break re-opens the colour. */
std::string MtfSqueezed(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '\x05') {
            i++; // and its colour byte
        } else if (text[i] != ' ' && text[i] != '\x01' && text[i] != '\x04') {
            out += text[i];
        }
    }
    return out;
}

/** Whether `want` is in `text`, both squeezed (MtfSqueezed). */
bool MtfHasSqueezed(const std::string& text, const std::string& want) {
    return MtfHas(MtfSqueezed(text), MtfSqueezed(want));
}

/** H10-H14: a trap's trick name reads with its own article (SoH 404ec05fc, upstream PR 7044). Generator 8 world,
 *  Hint Clarity Clear, Merchant Hint Text on (MtfCheckHintClarity sets both); Medigoron's check is put back. */
void MtfCheckTrickArticles(Rando::Context& world, PlayState* play) {
    MtfSavedCheck saved(world, RC_GC_MEDIGORON);
    const Rando::Traps::TrickName ordon = MtfTableTrickName(RG_DEKU_SHIELD, "Ordon Shield");
    MTF_CHECK(ordon.name.english == "Ordon Shield" && ordon.name.german == "Ordon-Schild" &&
                  ordon.name.french == "Bouclier de Toal",
              "H10: the trick name table has no \"Ordon Shield\" / \"Ordon-Schild\" / \"Bouclier de Toal\" for the "
              "Deku Shield");
    const struct {
        u8 language;
        const char* name;
        const char* want; // the trap at Clear: the trick name's own article and the name
    } kOrdon[] = {
        { LANGUAGE_ENG, "English", "an Ordon Shield" },
        { LANGUAGE_GER, "German", "einen Ordon-Schild" },
        { LANGUAGE_FRA, "French", "un Bouclier de Toal" },
    };

    // H10 / H11: the article stored with the name, as a new world stores it.
    MtfPlaceNamedTrap(world, RC_GC_MEDIGORON, RG_DEKU_SHIELD, ordon, true);
    for (const auto& l : kOrdon) {
        const std::string hint = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR, l.language);
        MTF_CHECK(hint == l.want, "H10 (%s): the trap's item hint at Clear is \"%s\", not \"%s\"", l.name, hint.c_str(),
                  l.want);
        const std::string offer = MtfMedigoronText(play, l.language);
        MTF_CHECK(MtfHasSqueezed(offer, l.want), "H11 (%s): Medigoron does not offer \"%s\" (\"%s\")", l.name, l.want,
                  offer.c_str());
    }
    MTF_CHECK(!MtfHasSqueezed(MtfMedigoronText(play, LANGUAGE_ENG), "a Ordon"),
              "H11: Medigoron offers \"a Ordon Shield\" (the disguise's article)");

    // H12 (a): a file made before the article was stored: the name only.
    MtfPlaceNamedTrap(world, RC_GC_MEDIGORON, RG_DEKU_SHIELD, ordon, false);
    for (const auto& l : kOrdon) {
        const std::string hint = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR, l.language);
        MTF_CHECK(hint == l.want, "H12a (%s): with no stored article the item hint is \"%s\", not \"%s\"", l.name,
                  hint.c_str(), l.want);
    }
    MTF_CHECK(MtfHasSqueezed(MtfMedigoronText(play, LANGUAGE_ENG), "an Ordon Shield"),
              "H12a: with no stored article Medigoron does not offer \"an Ordon Shield\"");

    // H12 (b) / (c): a spoiler log, seed package or Plandomizer document, without and with "trickArticle".
    const std::string location = Rando::StaticData::GetLocation(RC_GC_MEDIGORON)->GetName();
    nlohmann::json doc;
    doc["locations"][location]["item"] = Rando::StaticData::RetrieveItem(RG_ICE_TRAP).GetName().GetEnglish();
    doc["locations"][location]["model"] = Rando::StaticData::RetrieveItem(RG_DEKU_SHIELD).GetName().GetEnglish();
    doc["locations"][location]["trickName"] = "Ordon Shield";
    world.ParseItemLocationsJson(doc);
    const bool parsedArticle = world.overrides[RC_GC_MEDIGORON].HasTrickArticle();
    const std::string h12b = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR);
    MTF_CHECK(!parsedArticle && h12b == "an Ordon Shield",
              "H12b: a document without \"trickArticle\" reads \"%s\" (stored article: %d), not \"an Ordon Shield\"",
              h12b.c_str(), parsedArticle ? 1 : 0);
    doc["locations"][location]["trickArticle"] = "the ";
    world.ParseItemLocationsJson(doc);
    const std::string h12c = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR);
    MTF_CHECK(world.overrides[RC_GC_MEDIGORON].HasTrickArticle() && h12c == "the Ordon Shield",
              "H12c: a document with \"trickArticle\": \"the \" reads \"%s\", not \"the Ordon Shield\"", h12c.c_str());
    // H12 (d): a French spoiler log stores the French name in all three slots: its article is found in the French
    // slot of the table (GetIceTrapArticle's second pass), so even the English text reads "un Bouclier de Toal".
    doc["locations"][location].erase("trickArticle");
    doc["locations"][location]["trickName"] = "Bouclier de Toal";
    world.ParseItemLocationsJson(doc);
    const std::string h12d = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR);
    MTF_CHECK(h12d == "un Bouclier de Toal", "H12d: a French document's trap reads \"%s\", not \"un Bouclier de Toal\"",
              h12d.c_str());

    // H13: a name that takes no article stands bare, never after the disguise's "a".
    const Rando::Traps::TrickName ruby = MtfTableTrickName(RG_GREEN_RUPEE, "One Ruby");
    MTF_CHECK(ruby.name.english == "One Ruby", "H13: the trick name table has no \"One Ruby\" for the Green Rupee");
    MtfPlaceNamedTrap(world, RC_GC_MEDIGORON, RG_GREEN_RUPEE, ruby, true);
    const std::string h13 = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR);
    MTF_CHECK(h13 == "One Ruby", "H13: the trap's item hint at Clear is \"%s\", not \"One Ruby\"", h13.c_str());

    // H14: GetIceTrapName fills the name's missing slots, never the article's: "Gilded Sword" has no French
    // article ("Excalibur"). Up to 64 draws (each picks one of the Master Sword's three names); generation is over,
    // and H9 seeds its own.
    bool drawn = false;
    for (int i = 0; i < 64 && !drawn; i++) {
        const Rando::Traps::TrickName trick = GetIceTrapName(static_cast<uint16_t>(RG_MASTER_SWORD));
        if (trick.name.english == "Gilded Sword") {
            drawn = true;
            MTF_CHECK(trick.article.french.empty() && trick.article.english == "the ",
                      "H14: GetIceTrapName gives \"Gilded Sword\" the articles {\"%s\", \"%s\"}, not {\"the \", \"\"}",
                      trick.article.english.c_str(), trick.article.french.c_str());
        }
    }
    MTF_CHECK(drawn, "H14: 64 draws never gave the Master Sword's \"Gilded Sword\"");
}

/** Re-stamp the resident world as generator `version` made it (the stamp every vintage gate reads). */
void MtfStampGenerator(uint32_t version) {
    gComboCtx.comboSettingsHash = Combo_ComputeComboSettingsHashForGeneratorEx2(
        &gComboCtx.comboSettings, &gComboCtx.comboItemRules, Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2),
        gComboCtx.sharedRandoSettingsHash, gComboCtx.mmProfileDigest, version);
}

/** H15 (#1749, SoH 072838613, upstream PR 6522): a shelf's offer at Clear and at Ambiguous names `item` by its
 *  item-table name, in the Kokiri Shop (the control) and in the Kakariko Bazaar, whose shelves are tabled under
 *  SCENE_TEST01, outside Location::IsShop's scene range before the fix: red then, the bazaar shelf reads the hint text
 *  ("a Hookshot" at Clear, the vague name at Ambiguous). Generator 8 world (MtfCheckHintClarity); both shelves and
 *  the clarity are put back. */
void MtfCheckShelfNames(Rando::Context& world, const Rando::Item& item) {
    const std::string bare = CustomMessage(item.GetName()).GetEnglish(MF_CLEAN); // "Progressive Hookshot"
    const struct {
        RandomizerCheck rc;
        const char* name;
    } kShelves[] = { { RC_KF_SHOP_ITEM_1, "Kokiri Shop" }, { RC_KAK_BAZAAR_ITEM_1, "Kakariko Bazaar" } };
    MTF_CHECK(Rando::StaticData::GetLocation(RC_KAK_BAZAAR_ITEM_1)->IsShop(),
              "H15: the Kakariko Bazaar's shelf is no shop to Location::IsShop");
    for (const auto& shelf : kShelves) {
        Rando::ItemLocation* loc = world.GetItemLocation(shelf.rc);
        const Rando::ItemLocation savedLoc = *loc;
        const bool hadOverride = world.overrides.count(shelf.rc) != 0;
        const Rando::ItemOverride priorOverride = hadOverride ? world.overrides[shelf.rc] : Rando::ItemOverride();
        world.overrides.erase(shelf.rc);
        loc->SetPlacedItem(item.GetRandomizerGet());
        loc->SetPrice(30);
        const uint8_t clarities[] = { RO_HINT_CLARITY_CLEAR, RO_HINT_CLARITY_AMBIGUOUS };
        for (const uint8_t clarity : clarities) {
            world.GetOption(RSK_HINT_CLARITY).Set(clarity);
            char buf[512] = {};
            const int got = OoT_Rando_ShopOfferText(static_cast<uint16_t>(shelf.rc), 0, 0, 0, buf, sizeof(buf));
            std::string text = got > 0 ? std::string(buf) : std::string();
            for (char& c : text) {
                if (c == '\n') {
                    c = ' ';
                }
            }
            printf("[TEST] H15: the %s shelf at clarity %u offers \"%s\"\n", shelf.name, (unsigned)clarity,
                   text.c_str());
            MTF_CHECK(MtfHas(text, bare), "H15: the %s shelf at clarity %u offers \"%s\", not the bare \"%s\"",
                      shelf.name, (unsigned)clarity, text.c_str(), bare.c_str());
        }
        world.GetOption(RSK_HINT_CLARITY).Set(RO_HINT_CLARITY_CLEAR);
        *loc = savedLoc;
        if (hadOverride) {
            world.overrides[shelf.rc] = priorOverride;
        }
    }
}

void MtfCheckHintClarity(Rando::Context& world, PlayState* play, Actor* talkActor) {
    MtfSavedCheck savedMedigoron(world, RC_GC_MEDIGORON);
    MtfSavedCheck saved10(world, RC_KAK_10_GOLD_SKULLTULA_REWARD);
    MtfSavedCheck savedScrub(world, RC_LW_DEKU_SCRUB_NEAR_BRIDGE);
    MtfSavedOption clarity(world, RSK_HINT_CLARITY);
    MtfSavedOption merchantText(world, RSK_MERCHANT_TEXT_HINT);
    MtfSavedOption scrubText(world, RSK_SCRUB_TEXT_HINT);
    // The whole combo context, put back at the end: H8 may freeze a record to stamp (a headless world may not
    // keep its frozen record resident) and re-stamps it.
    std::unique_ptr<ComboContext> savedCombo = std::make_unique<ComboContext>(gComboCtx);
    const int version = Combo_ResidentGeneratorVersion();
    MTF_CHECK(version == (int)RSBS_GENERATOR_W8_DEFAULT_TEXT && Combo_ResidentWorldIsW8DefaultText(),
              "H0: the generated world reads as generator %d, not %u: every H leg below would read the old text",
              version, (unsigned)RSBS_GENERATOR_W8_DEFAULT_TEXT);
    const Rando::Item& hookshot = Rando::StaticData::RetrieveItem(RG_PROGRESSIVE_HOOKSHOT);
    const std::string legacyHookshot =
        (CustomMessage(hookshot.GetArticle()) + CustomMessage(hookshot.GetName())).GetEnglish(MF_CLEAN);
    const std::string clearHookshot = hookshot.GetHint().GetClear().GetEnglish(MF_CLEAN);      // "a Hookshot"
    const std::string vagueHookshot = hookshot.GetHint().GetAmbiguous(0).GetEnglish(MF_CLEAN); // "something ..."

    world.GetOption(RSK_HINT_CLARITY).Set(RO_HINT_CLARITY_CLEAR);
    world.GetOption(RSK_MERCHANT_TEXT_HINT).Set(RO_GENERIC_ON);
    world.GetOption(RSK_SCRUB_TEXT_HINT).Set(RO_GENERIC_ON);
    world.GetItemLocation(RC_GC_MEDIGORON)->SetPlacedItem(RG_PROGRESSIVE_HOOKSHOT);
    world.overrides.erase(RC_GC_MEDIGORON);
    world.GetItemLocation(RC_KAK_10_GOLD_SKULLTULA_REWARD)->SetPlacedItem(RG_PROGRESSIVE_HOOKSHOT);
    world.overrides.erase(RC_KAK_10_GOLD_SKULLTULA_REWARD);
    world.GetItemLocation(RC_LW_DEKU_SCRUB_NEAR_BRIDGE)->SetPlacedItem(RG_PROGRESSIVE_HOOKSHOT);
    world.GetItemLocation(RC_LW_DEKU_SCRUB_NEAR_BRIDGE)->SetPrice(10);

    // H1: a gossip stone's item hint at Clear reads the item's hint text, not its article and item-table name.
    const std::string h1 = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR);
    MTF_CHECK(h1 == clearHookshot && h1 != legacyHookshot,
              "H1: the item hint names the hookshot \"%s\", not its hint text \"%s\"", h1.c_str(),
              clearHookshot.c_str());
    // H2: at Ambiguous it reads the item's first ambiguous name (Hint Clarity governs items, upstream PR 6477).
    const std::string h2 = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_AMBIGUOUS);
    MTF_CHECK(h2 == vagueHookshot && h2 != clearHookshot, "H2: at Ambiguous the item hint says \"%s\", not \"%s\"",
              h2.c_str(), vagueHookshot.c_str());
    world.GetOption(RSK_HINT_CLARITY).Set(RO_HINT_CLARITY_CLEAR);

    // H3: an ice trap's item hint is its disguise (#1950): at Clear its trick name after the trick name's OWN article
    // (SoH 404ec05fc). "Zorbkey" is in no table and stores no article, so it stands bare, never after the boss key's
    // "the" (red: "the Zorbkey"). At Ambiguous the disguise's own ambiguous name, never "Ice Trap".
    MtfPlaceTrap(world, RC_GC_MEDIGORON, RG_WATER_TEMPLE_BOSS_KEY);
    const Rando::Item& bossKey = Rando::StaticData::RetrieveItem(RG_WATER_TEMPLE_BOSS_KEY);
    const std::string h3 = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR);
    MTF_CHECK(h3 == kMtfTrickName, "H3: the trap's item hint at Clear is \"%s\", not the bare \"%s\"", h3.c_str(),
              kMtfTrickName);
    const std::string h3b = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_AMBIGUOUS);
    const std::string trapVague = bossKey.GetHint().GetAmbiguous(0).GetEnglish(MF_CLEAN);
    MTF_CHECK(h3b == trapVague && h3b.find("Ice") == std::string::npos,
              "H3: the trap's item hint at Ambiguous is \"%s\", not its disguise's \"%s\"", h3b.c_str(),
              trapVague.c_str());
    world.GetOption(RSK_HINT_CLARITY).Set(RO_HINT_CLARITY_CLEAR);
    world.GetItemLocation(RC_GC_MEDIGORON)->SetPlacedItem(RG_PROGRESSIVE_HOOKSHOT);
    world.overrides.erase(RC_GC_MEDIGORON);

    // H10-H14: the trick name's own article (SoH 404ec05fc). Medigoron's check is put back after them.
    MtfCheckTrickArticles(world, play);

    // H4: Medigoron speaks in sentences: the hint text, article included, in the item's green.
    const MtfLoad h4 = MtfRun(BuildMedigoronMessage, TEXT_MEDIGORON, play, LANGUAGE_ENG);
    const std::string h4Run = MtfColouredRun(h4.text, '\x42', "Hookshot");
    MTF_CHECK(h4Run == clearHookshot, "H4: Medigoron offers \"%s\", not the hint text \"%s\"", h4Run.c_str(),
              clearHookshot.c_str());
    // H5: a mysterious offer outside a shop gets its article.
    world.GetOption(RSK_MERCHANT_TEXT_HINT).Set(RO_GENERIC_OFF);
    const MtfLoad h5 = MtfRun(BuildMedigoronMessage, TEXT_MEDIGORON, play, LANGUAGE_ENG);
    const std::string h5Run = MtfColouredRun(h5.text, '\x42', "Mysterious");
    MTF_CHECK(h5Run.rfind("a ", 0) == 0, "H5: Medigoron's mysterious offer is \"%s\", with no \"a \"", h5Run.c_str());
    world.GetOption(RSK_MERCHANT_TEXT_HINT).Set(RO_GENERIC_ON);

    // H6: the Skulltula house reward: the hint text, without "my" (f35f134c9), in English and German.
    talkActor->params = 1;
    const MtfLoad h6 = MtfRun(BuildSkulltulaPeopleMessage, TEXT_SKULLTULA_PEOPLE_IM_CURSED, play, LANGUAGE_ENG);
    MTF_CHECK(!h6.fromTable && !MtfHas(h6.text, "my ") && MtfColouredRun(h6.text, '\x42', "Hookshot") == clearHookshot,
              "H6: the 10 reward's English text is not \"... give you %s\" (\"%s\")", clearHookshot.c_str(),
              h6.text.c_str());
    const MtfLoad h6de = MtfRun(BuildSkulltulaPeopleMessage, TEXT_SKULLTULA_PEOPLE_IM_CURSED, play, LANGUAGE_GER);
    const std::string germanHookshot = hookshot.GetHint().GetClear().GetGerman(MF_CLEAN);
    MTF_CHECK(MtfColouredRun(h6de.text, '\x42', "Fanghaken") == germanHookshot,
              "H6: the 10 reward's German text does not name \"%s\"", germanHookshot.c_str());

    // H7: the scrub's name brings its article, so its offer has none of its own.
    char scrub[1024] = {};
    OoT_Rando_ScrubOfferText(static_cast<uint16_t>(RC_LW_DEKU_SCRUB_NEAR_BRIDGE), scrub, sizeof(scrub));
    const std::string h7 = MtfSpaced(scrub);
    MTF_CHECK(!MtfHas(h7, "sell you a ") && MtfColouredRun(h7, '\x42', "Hookshot") == clearHookshot,
              "H7: the scrub's offer is \"%s\"", h7.c_str());

    // H15: a shop shelf names its item bare, never by hint text, at every Hint Clarity; the Kakariko Bazaar's
    // shelves too, though they are tabled under SCENE_TEST01 (SoH 072838613, upstream PR 6522).
    MtfCheckShelfNames(world, hookshot);

    // H8: THE VINTAGE GATE. The same world stamped by a released generator (7) keeps every text it had.
    if (!Combo_ComboSettingsFrozen()) {
        ComboSettingsRecord rec;
        Combo_ComboSettingsDefaults(&rec);
        (void)Combo_FreezeComboSettingsEx2(&rec, NULL, 0u);
    }
    MtfStampGenerator(7u);
    MTF_CHECK(Combo_ResidentGeneratorVersion() == 7 && !Combo_ResidentWorldIsW8DefaultText(),
              "H8: a world stamped by generator 7 reads as generator %d", Combo_ResidentGeneratorVersion());
    const std::string h8 = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR);
    MTF_CHECK(h8 == legacyHookshot, "H8: a released world's item hint is \"%s\", not \"%s\"", h8.c_str(),
              legacyHookshot.c_str());
    const std::string h8b = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_AMBIGUOUS);
    MTF_CHECK(h8b == legacyHookshot, "H8: a released world's item hint follows Hint Clarity (\"%s\")", h8b.c_str());
    world.GetOption(RSK_HINT_CLARITY).Set(RO_HINT_CLARITY_CLEAR);
    const MtfLoad h8m = MtfRun(BuildMedigoronMessage, TEXT_MEDIGORON, play, LANGUAGE_ENG);
    MTF_CHECK(MtfColouredRun(h8m.text, '\x42', "Hookshot").find("Progressive") != std::string::npos,
              "H8: a released world's Medigoron does not offer the item-table name");
    const MtfLoad h8s = MtfRun(BuildSkulltulaPeopleMessage, TEXT_SKULLTULA_PEOPLE_IM_CURSED, play, LANGUAGE_ENG);
    MTF_CHECK(MtfHas(h8s.text, "my "), "H8: a released world's 10 reward lost its \"my\"");
    OoT_Rando_ScrubOfferText(static_cast<uint16_t>(RC_LW_DEKU_SCRUB_NEAR_BRIDGE), scrub, sizeof(scrub));
    // The box may break the line right after "a" (it does for "Progressive Hookshot"), so read it as H7 does.
    const std::string h8scrub = MtfSpaced(scrub);
    MTF_CHECK(MtfHas(h8scrub, "sell you a "), "H8: a released world's scrub lost its \"a \" (\"%s\")", h8scrub.c_str());
    // H8, the trick name's article (SoH 404ec05fc): a released world keeps the bare trick name in its item hint (the
    // Ice Trap's own article is empty) and at Medigoron, even with an article stored.
    {
        MtfSavedCheck savedTrap(world, RC_GC_MEDIGORON);
        const Rando::Traps::TrickName ordon = MtfTableTrickName(RG_DEKU_SHIELD, "Ordon Shield");
        MtfPlaceNamedTrap(world, RC_GC_MEDIGORON, RG_DEKU_SHIELD, ordon, true);
        const std::string legacyTrap =
            CustomMessage(Rando::StaticData::RetrieveItem(RG_ICE_TRAP).GetArticle()).GetEnglish(MF_CLEAN) +
            "Ordon Shield";
        const std::string h8t = MtfItemHintName(world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR);
        MTF_CHECK(h8t == legacyTrap && h8t == "Ordon Shield",
                  "H8: a released world's trap item hint is \"%s\", not \"%s\" as before", h8t.c_str(),
                  legacyTrap.c_str());
        const std::string h8o = MtfMedigoronText(play, LANGUAGE_ENG);
        MTF_CHECK(MtfHasSqueezed(h8o, "Ordon Shield") && !MtfHasSqueezed(h8o, "an Ordon"),
                  "H8: a released world's Medigoron names the trap with its article (\"%s\")", h8o.c_str());
    }
    gComboCtx = *savedCombo;
}

/**
 * H9 (the amendment's G2): a new world never reads as a released one. The resident record is stamped by generator 7 (as
 * a released file's load leaves it), then a new world is generated: the creation's freeze must stamp this generator
 * before any hint or text reads the stamp, so the hideout is its own area and an item hint reads its hint text. Red if
 * the freeze stops re-stamping a record that is already frozen, or moves after the hint pass.
 */
void MtfCheckNewWorldAfterLegacy() {
    if (!Combo_ComboSettingsFrozen()) {
        ComboSettingsRecord rec;
        Combo_ComboSettingsDefaults(&rec);
        (void)Combo_FreezeComboSettingsEx2(&rec, NULL, 0u);
    }
    MtfStampGenerator(7u);
    MTF_CHECK(Combo_ResidentGeneratorVersion() == 7, "H9: the legacy stamp did not take (generator %d)",
              Combo_ResidentGeneratorVersion());
    if (Rando_HeadlessSeedTest("RSBSMERCH1749G2") != 0) {
        MtfFail("H9: the second generation failed");
        return;
    }
    const int version = Combo_ResidentGeneratorVersion();
    MTF_CHECK(version == (int)RSBS_GENERATOR_VERSION && Combo_ResidentWorldIsW8DefaultText(),
              "H9: a world generated after a generator 7 record reads as generator %d, not %u", version,
              (unsigned)RSBS_GENERATOR_VERSION);
    const uint8_t hideout = OoT_HintArea_ComboAreaOfRandomizerArea((int)RA_THIEVES_HIDEOUT);
    MTF_CHECK(hideout == (uint8_t)COMBO_AREA_OOT_THIEVES_HIDEOUT,
              "H9: the new world maps the Thieves' Hideout to area %u, not %u", (unsigned)hideout,
              (unsigned)COMBO_AREA_OOT_THIEVES_HIDEOUT);
    auto world = Rando::Context::GetInstance();
    if (world == nullptr) {
        MtfFail("H9: no randomizer context after the second generation");
        return;
    }
    const auto& areas = world->GetItemLocation(RC_TH_1_TORCH_CARPENTER)->GetAreas();
    for (const RandomizerArea ra : areas) {
        MTF_CHECK(OoT_HintArea_ComboAreaOfRandomizerArea((int)ra) == (uint8_t)COMBO_AREA_OOT_THIEVES_HIDEOUT,
                  "H9: a hideout carpenter's area %d is not the hideout in the shared vocabulary", (int)ra);
    }
    const std::string clearHookshot =
        Rando::StaticData::RetrieveItem(RG_PROGRESSIVE_HOOKSHOT).GetHint().GetClear().GetEnglish(MF_CLEAN);
    const GameId prevGame = Context_GetCurrentGame();
    Context_SetCurrentGame(GAME_OOT);
    {
        MtfSavedCheck saved(*world, RC_GC_MEDIGORON);
        MtfSavedOption clarity(*world, RSK_HINT_CLARITY);
        world->GetItemLocation(RC_GC_MEDIGORON)->SetPlacedItem(RG_PROGRESSIVE_HOOKSHOT);
        world->overrides.erase(RC_GC_MEDIGORON);
        const std::string h9 = MtfItemHintName(*world, RC_GC_MEDIGORON, RO_HINT_CLARITY_CLEAR);
        MTF_CHECK(h9 == clearHookshot, "H9: the new world's item hint names \"%s\", not the hint text \"%s\"",
                  h9.c_str(), clearHookshot.c_str());
    }
    Context_SetCurrentGame(prevGame);
}

int MtfRunLegs(Rando::Context& world) {
    PlayState* play = (PlayState*)calloc(1, sizeof(PlayState));
    Player* player = (Player*)calloc(1, sizeof(Player));
    Actor* talkActor = (Actor*)calloc(1, sizeof(Actor));
    EnMs* enMs = (EnMs*)calloc(1, sizeof(EnMs));
    if (play == nullptr || player == nullptr || talkActor == nullptr || enMs == nullptr) {
        MtfFail("could not allocate the stub play state");
        free(play);
        free(player);
        free(talkActor);
        free(enMs);
        return 1;
    }
    play->actorCtx.actorLists[ACTORCAT_PLAYER].head = &player->actor;
    player->actor.id = ACTOR_PLAYER;
    player->talkActor = talkActor;
    enMs->actor.id = ACTOR_EN_MS;

    PlayState* const priorPlay = OoT_gPlayState;
    const char* const mysteriousKey = CVAR_RANDOMIZER_ENHANCEMENT("MysteriousShuffle");
    const bool mysteriousExisted = CVarExists(mysteriousKey);
    const int32_t mysteriousValue = CVarGetInteger(mysteriousKey, 0);
    CVarClear(mysteriousKey); // Mysterious Shuffle would hide every merchant's item
    OoT_gPlayState = play;
    {
        MtfSavedOption merchants(world, RSK_SHUFFLE_MERCHANTS);
        MtfSavedOption merchantText(world, RSK_MERCHANT_TEXT_HINT);
        MtfSavedOption skipBeans(world, RSK_SKIP_PLANTING_BEANS);
        MtfSavedOption kak10(world, RSK_KAK_10_SKULLS_HINT);
        MtfHooksAside<GameInteractor::OnFlagSet> asideSet;
        MtfHooksAside<GameInteractor::OnFlagUnset> asideUnset;

        world.GetOption(RSK_SHUFFLE_MERCHANTS).Set(RO_SHUFFLE_MERCHANTS_OFF);
        world.GetOption(RSK_SKIP_PLANTING_BEANS).Set(RO_GENERIC_OFF);
        MtfCheckBeanPrice(enMs, play);
        MtfCheckBeanText(play);

        world.GetOption(RSK_SHUFFLE_MERCHANTS).Set(RO_SHUFFLE_MERCHANTS_ALL);
        world.GetOption(RSK_MERCHANT_TEXT_HINT).Set(RO_GENERIC_ON);
        MtfCheckCarpet(play);
        MtfCheckMerchantTrap(world, play);

        world.GetOption(RSK_KAK_10_SKULLS_HINT).Set(RO_GENERIC_ON);
        MtfCheckSkulltulaTrap(world, play, talkActor);
        MtfCheckHintClarity(world, play, talkActor);
    }
    OoT_gPlayState = priorPlay;
    if (mysteriousExisted) {
        CVarSetInteger(mysteriousKey, mysteriousValue);
    } else {
        CVarClear(mysteriousKey);
    }
    free(play);
    free(player);
    free(talkActor);
    free(enMs);
    return 0;
}

} // namespace

/**
 * @return 0 when every leg holds, 1 otherwise.
 */
extern "C" int RandoTest_OoTMerchantTextFixes(const char* sourceDir) {
    printf("[TEST] oot-merchant-text-fixes: the last bean costs 99, its text is fixed, the bought carpet salesman "
           "keeps the ROM's text, and a disguised ice trap is named and coloured as its disguise (#1749, #1917)\n");
    if (Rando_HeadlessSeedTest("RSBSMERCH1749") != 0) {
        printf("[TEST] FAIL: headless generation failed, so there is no context to place items in\n");
        return 1;
    }
    auto world = Rando::Context::GetInstance();
    if (world == nullptr || OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext != world) {
        printf("[TEST] FAIL: oot-merchant-text-fixes needs OTRGlobals' randomizer context to be the generated one "
               "(the builders read OTRGlobals::Instance->gRandoContext)\n");
        return 1;
    }
    sMtfFailures = 0;
    const GameId prevGame = Context_GetCurrentGame();
    // The GameInteractor dispatch is gated off only under GAME_MM.
    Context_SetCurrentGame(GAME_OOT);
    std::unique_ptr<SaveContext> priorSave = std::make_unique<SaveContext>();
    std::memcpy(priorSave.get(), &gSaveContext, sizeof(SaveContext));
    std::memset(&gSaveContext, 0, sizeof(SaveContext));
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER; // IS_RANDO, as a randomizer load leaves it

    const int setup = MtfRunLegs(*world);
    MtfCheckGetItemCategory(sourceDir);

    std::memcpy(&gSaveContext, priorSave.get(), sizeof(SaveContext));
    Context_SetCurrentGame(prevGame);
    // After every leg that reads the first world: H9 generates a second one.
    MtfCheckNewWorldAfterLegacy();
    if (setup != 0 || sMtfFailures != 0) {
        printf("[TEST] FAIL (oot-merchant-text-fixes): %d failure(s)\n", sMtfFailures);
        return 1;
    }
    printf("[TEST] PASS: oot-merchant-text-fixes\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
