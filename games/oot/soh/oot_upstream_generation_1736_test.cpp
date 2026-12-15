/**
 * @file oot_upstream_generation_1736_test.cpp
 * #1736: three Ship of Harkinian generation commits, one lock each.
 *
 * - OoT_PlaythroughParingTest_Run, the rando row `oot-playthrough-paring`
 *   (SoH 31c0d8554, upstream PR 7275): real generations with fill.cpp's test-only
 *   probe armed. After PareDownPlaythrough the probe hides the advancement items the
 *   pared playthrough does not list (except spare copies of a listed buy item and
 *   spare Skulltula tokens, see the probe) and asks CheckBeatable: the playthrough a
 *   player reads must beat the seed. Before upstream PR 7275 an item
 *   reached only after the win condition could stand in for a pared one.
 * - OoT_JunkChuRefillsTest_Run, a second half of the rando row `bombchu-drop-rule`
 *   (SoH 44909ab23, upstream PR 6949): the junk list, the junk predicate, the give
 *   before the bag, and the source sites that keep a pack out of the single bag,
 *   out of Link's Pocket and open to a leftover song check.
 * - OoT_SwordlessEponaItemsTest_Run, the rando row `oot-swordless-epona-items`
 *   (SoH 360f4882d, upstream PR 6727): the option, its menu place, the settings
 *   fold that never reads it, the four temporary-B hooks through the real handler
 *   with the option off and on, and the callers z_parameter.c and four others use.
 *
 * Every row puts back what it changes: options, CVars, the junk list and the save.
 */

#include <z64.h>
#include "variables.h"
#include "macros.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/settings.h"
#include "soh/Enhancements/randomizer/3drando/item_pool.hpp"
#include "soh/OTRGlobals.h"
#include "soh/cvar_prefixes.h"
#include "shared_resources.h" // src/common: Combo_SharedBagGateClosed, the give's first gate

#include <libultraship/bridge.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

extern "C" int Rando_HeadlessSeedTest(const char* seedStr);
extern "C" int OoT_ComboLogic_TestSetNativeGeneralPass(int native);
extern "C" int OoT_Fill_TestArmParingProbe(int armed);
extern "C" int OoT_Fill_TestParingProbeResult(int* runs, int* hidden, int* hiddenUnpared, int* kept);
extern "C" int OoT_ForeignItem_Give(uint16_t rgId);
extern "C" int OoT_ComboLogic_SongCheckJunkRow(uint16_t id);
extern "C" int OoT_Rando_TestTempB(int which, int should);
extern "C" int OoT_Rando_TestFoldLines(void);
extern "C" int OoT_Rando_TestFoldDigest(uint32_t* outDigest);

namespace {

int sUg1736Failures = 0;

void Ug1736Check(bool ok, const char* row, const char* what) {
    printf("[TEST] %s: %s: %s\n", row, ok ? "ok" : "FAIL", what);
    if (!ok) {
        sUg1736Failures++;
    }
}

std::string Ug1736ReadSource(const char* sourceDir, const char* relative) {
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

/** The body of the function whose definition starts with @p signature, up to the
 *  first closing brace at column 0; empty when the signature is missing. */
std::string Ug1736Body(const std::string& text, const char* signature) {
    const size_t at = text.find(signature);
    if (at == std::string::npos) {
        return std::string();
    }
    const size_t end = text.find("\n}", at);
    return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
}

int Ug1736Count(const std::string& text, const char* needle) {
    int n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1)) {
        n++;
    }
    return n;
}

bool Ug1736Holds(const std::vector<RandomizerGet>& list, RandomizerGet rg) {
    return std::find(list.begin(), list.end(), rg) != list.end();
}

} // namespace

// ============================================================================
// SoH 31c0d8554 (upstream PR 7275): the pared playthrough beats the seed alone.
// ============================================================================

/**
 * Real generations through OoT's own general pass, with fill.cpp's probe armed.
 * Two profiles: the shipped defaults, and an early win condition (bridge always
 * open, trials skipped, Ganon's Boss Key on start), where items past the win
 * condition are most common. On PARE4 and PARE23 the early-win world fails the
 * probe when PareDownPlaythrough does not hide the late locations (of 32 seeds
 * swept on 2026-12-15, four did: PARE4, PARE5, PARE6, PARE23); with the hiding no
 * seed fails. If a world move makes both pass without it, sweep again:
 * RSBS_PARING_SEEDS (comma-separated) replaces the fixed seeds. Every CVar it sets
 * is cleared afterwards.
 *
 * @return 0 when every probe beat the seed, 1 otherwise.
 */
extern "C" int OoT_PlaythroughParingTest_Run(void) {
    const char* row = "oot-playthrough-paring";
    printf("[TEST] %s: the pared playthrough beats each seed by itself (#1736, SoH 31c0d8554, upstream PR 7275)\n",
           row);
    sUg1736Failures = 0;

    std::vector<std::string> seeds = { "1736", "7275", "PARE4", "PARE23" };
    if (const char* env = std::getenv("RSBS_PARING_SEEDS")) {
        seeds.clear();
        std::stringstream ss(env);
        std::string seed;
        while (std::getline(ss, seed, ',')) {
            if (!seed.empty()) {
                seeds.push_back(seed);
            }
        }
    }

    static const char* const kEarlyWinCvars[] = {
        CVAR_RANDOMIZER_SETTING("RainbowBridge"),
        CVAR_RANDOMIZER_SETTING("GanonTrial"),
        CVAR_RANDOMIZER_SETTING("ShuffleGanonBossKey"),
    };
    const int priorNative = OoT_ComboLogic_TestSetNativeGeneralPass(1);
    int generations = 0;
    int pared = 0;
    for (int profile = 0; profile < 2; profile++) {
        if (profile == 1) {
            CVarSetInteger(kEarlyWinCvars[0], RO_BRIDGE_ALWAYS_OPEN);
            CVarSetInteger(kEarlyWinCvars[1], RO_GANONS_TRIALS_SKIP);
            CVarSetInteger(kEarlyWinCvars[2], RO_GANON_BOSS_KEY_STARTWITH);
        }
        for (const std::string& seed : seeds) {
            (void)OoT_Fill_TestArmParingProbe(1);
            const int rc = Rando_HeadlessSeedTest(seed.c_str());
            int runs = 0;
            int hidden = 0;
            int hiddenUnpared = 0;
            int kept = 0;
            const int beatable = OoT_Fill_TestParingProbeResult(&runs, &hidden, &hiddenUnpared, &kept);
            (void)OoT_Fill_TestArmParingProbe(0);
            printf("[TEST] %s: profile %s, seed %s: rc %d, probes %d, playthrough keeps %d location(s), %d hidden "
                   "(%d of them pared), beatable %d\n",
                   row, profile == 0 ? "defaults" : "early win", seed.c_str(), rc, runs, kept, hidden, hiddenUnpared,
                   beatable);
            Ug1736Check(rc == 0, row, "the generation succeeds");
            // The last attempt is the world that shipped; an earlier one that failed
            // placement never reached the probe. At least one must have run.
            Ug1736Check(runs >= 1, row, "the probe ran after PareDownPlaythrough (non-vacuity)");
            Ug1736Check(kept > 0 && hidden > 0, row,
                        "the probe hid something and kept something (it read a real playthrough)");
            Ug1736Check(beatable == 1, row,
                        "with the advancement items outside the pared playthrough hidden, the seed is still beatable");
            generations++;
            pared += hiddenUnpared;
        }
    }
    for (const char* cvar : kEarlyWinCvars) {
        CVarClear(cvar);
    }
    (void)OoT_ComboLogic_TestSetNativeGeneralPass(priorNative);
    printf("[TEST] %s: %d generation(s), %d pared item(s) in all\n", row, generations, pared);
    Ug1736Check(pared > 0, row, "some generation pared an item (the paring ran, so the probe proves something)");

    if (sUg1736Failures != 0) {
        printf("[TEST] FAIL (%s): %d failure(s)\n", row, sUg1736Failures);
        return 1;
    }
    printf("[TEST] PASS: %s\n", row);
    return 0;
}

// ============================================================================
// SoH 44909ab23 (upstream PR 6949): Bombchus refills as junk under a bag.
// ============================================================================

/**
 * The second half of `bombchu-drop-rule`. Needs OTRGlobals' randomizer context
 * (Rando::Context::GetInstance is the same object). Puts back both options, the
 * junk list and the whole save.
 *
 * @return 0 when every leg holds, 1 otherwise.
 */
extern "C" int OoT_JunkChuRefillsTest_Run(const char* sourceDir) {
    const char* row = "bombchu-drop-rule (#1736)";
    printf("[TEST] %s: Bombchus packs are junk under a Bombchu Bag, and join the junk list with drops on "
           "(SoH 44909ab23, upstream PR 6949)\n",
           row);
    if (OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext == nullptr ||
        Rando::Context::GetInstance() == nullptr) {
        printf("[TEST] FAIL: %s needs OTRGlobals' randomizer context\n", row);
        return 1;
    }
    sUg1736Failures = 0;
    const std::shared_ptr<Rando::Context> ctx = Rando::Context::GetInstance();
    const uint8_t priorDrops = ctx->GetOption(RSK_ENABLE_BOMBCHU_DROPS).Get();
    const uint8_t priorBag = ctx->GetOption(RSK_BOMBCHU_BAG).Get();
    const std::vector<RandomizerGet> priorJunk = JunkPoolItems;
    std::unique_ptr<SaveContext> priorSave = std::make_unique<SaveContext>();
    std::memcpy(priorSave.get(), &gSaveContext, sizeof(SaveContext));

    // J1: no bag, drops on: today's list, and a pack is no junk.
    ctx->GetOption(RSK_ENABLE_BOMBCHU_DROPS).Set(RO_GENERIC_ON);
    ctx->GetOption(RSK_BOMBCHU_BAG).Set(RO_BOMBCHU_BAG_NONE);
    BuildJunkPoolItems();
    Ug1736Check(JunkPoolItems.size() == 13 && !Ug1736Holds(JunkPoolItems, RG_BOMBCHU_5) &&
                    !Ug1736Holds(JunkPoolItems, RG_BOMBCHU_10),
                row, "J1: Bombchu Bag None: the junk list is upstream's 13 items, no Bombchus");
    Ug1736Check(!BombchuRefillIsJunk(RG_BOMBCHU_10) && OoT_ComboLogic_SongCheckJunkRow(RG_BOMBCHU_10) == 0, row,
                "J1: Bombchu Bag None: a pack is no junk (it opens the Bombchu slot in logic)");

    // J2: a bag, drops off: today's list, but every pack is junk.
    ctx->GetOption(RSK_ENABLE_BOMBCHU_DROPS).Set(RO_GENERIC_OFF);
    ctx->GetOption(RSK_BOMBCHU_BAG).Set(RO_BOMBCHU_BAG_SINGLE);
    BuildJunkPoolItems();
    Ug1736Check(JunkPoolItems.size() == 13 && !Ug1736Holds(JunkPoolItems, RG_BOMBCHU_5), row,
                "J2: Bombchu Bag Single, drops off: the junk list stays at 13 items");
    Ug1736Check(BombchuRefillIsJunk(RG_BOMBCHU_5) && BombchuRefillIsJunk(RG_BOMBCHU_10) &&
                    BombchuRefillIsJunk(RG_BOMBCHU_20) && !BombchuRefillIsJunk(RG_PROGRESSIVE_BOMBCHU_BAG) &&
                    !BombchuRefillIsJunk(RG_BOMBS_5),
                row, "J2: under a bag every pack is junk; the bag itself and other refills are not");
    Ug1736Check(OoT_ComboLogic_SongCheckJunkRow(RG_BOMBCHU_10) == 1, row,
                "J2: a leftover song check may take a pack under a bag");

    // J3: a bag and drops: the two packs join the list, the 20-pack does not.
    ctx->GetOption(RSK_ENABLE_BOMBCHU_DROPS).Set(RO_GENERIC_ON);
    BuildJunkPoolItems();
    Ug1736Check(JunkPoolItems.size() == 15 && Ug1736Holds(JunkPoolItems, RG_BOMBCHU_5) &&
                    Ug1736Holds(JunkPoolItems, RG_BOMBCHU_10) && !Ug1736Holds(JunkPoolItems, RG_BOMBCHU_20),
                row, "J3: Bombchu Bag Single, drops on: Bombchus (5) and (10) join the junk list");

    // J4: a pack given before OoT's bag is a blue rupee (OoT's own chest rule).
    Ug1736Check(!Combo_SharedBagGateClosed(RSBS_SHARED_RES_BOMBCHU_BAG_TIER, 0u), row,
                "J4 precondition: no paired bag gate is frozen, so the give reaches the #1736 rule");
    std::memset(&gSaveContext, 0, sizeof(SaveContext));
    std::memset(gSaveContext.inventory.items, ITEM_NONE, sizeof(gSaveContext.inventory.items));
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    gSaveContext.linkAge = LINK_AGE_CHILD;
    gSaveContext.rupees = 0;
    const int given = OoT_ForeignItem_Give((uint16_t)RG_BOMBCHU_10);
    printf("[TEST] %s: J4: give of Bombchus (10) with no bag returned %d, rupees %d, Bombchu slot 0x%02X\n", row, given,
           (int)gSaveContext.rupees, (unsigned)INV_CONTENT(ITEM_BOMBCHU));
    Ug1736Check(given == 2 && gSaveContext.rupees == 5 && INV_CONTENT(ITEM_BOMBCHU) == ITEM_NONE &&
                    AMMO(ITEM_BOMBCHU) == 0,
                row, "J4: a pack before the bag gives 5 rupees and no Bombchu slot");

    // J5: the sites that read the predicate, from source.
    const std::string fill = Ug1736ReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/3drando/fill.cpp");
    const std::string engine =
        Ug1736ReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/ComboLogicEngineOoT.cpp");
    const std::string pool = Ug1736ReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/3drando/item_pool.cpp");
    const std::string items = Ug1736ReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/item_list.cpp");
    const std::string draw = Ug1736ReadSource(sourceDir, "games/oot/soh/Enhancements/randomizer/draw.cpp");
    Ug1736Check(!fill.empty() && !engine.empty() && !pool.empty() && !items.empty() && !draw.empty(), row,
                "J5: the sources are readable under RSBS_SOURCE_DIR");
    Ug1736Check(Ug1736Body(fill, "static void RandomizeLinksPocket()").find("!BombchuRefillIsJunk(i)") !=
                    std::string::npos,
                row, "J5: Link's Pocket (advancement) never draws a pack that is junk");
    const std::string exportBody = Ug1736Body(engine, "extern \"C\" int OoT_ComboLogic_ExportPool(");
    Ug1736Check(exportBody.find("BombchuRefillIsJunk") != std::string::npos &&
                    exportBody.find("RSBS_COMBO_POOL_FILLER") != std::string::npos,
                row, "J5: the paired export marks a junk pack FILLER, so it never enters the single bag");
    Ug1736Check(Ug1736Body(pool, "void GenerateItemPool()").find("BuildJunkPoolItems();") != std::string::npos, row,
                "J5: every item pool rebuilds the junk list from the world's settings");
    Ug1736Check(items.find("Randomizer_DrawBombchuBagInLogic") == std::string::npos &&
                    draw.find("Randomizer_DrawBombchuBagInLogic") == std::string::npos,
                row, "J5: Bombchus (20) has no bag model of its own any more (upstream PR 6949)");

    ctx->GetOption(RSK_ENABLE_BOMBCHU_DROPS).Set(priorDrops);
    ctx->GetOption(RSK_BOMBCHU_BAG).Set(priorBag);
    JunkPoolItems = priorJunk;
    std::memcpy(&gSaveContext, priorSave.get(), sizeof(SaveContext));
    if (sUg1736Failures != 0) {
        printf("[TEST] FAIL (%s): %d failure(s)\n", row, sUg1736Failures);
        return 1;
    }
    printf("[TEST] PASS: %s\n", row);
    return 0;
}

// ============================================================================
// SoH 360f4882d (upstream PR 6727): Swordless Epona Items.
// ============================================================================

namespace {

/** A child randomizer save, swordless (B empty, INFTABLE_SWORDLESS set), B enabled. */
void Ug1736SwordlessSave(bool adult, bool swordlessFlag) {
    std::memset(&gSaveContext, 0, sizeof(SaveContext));
    std::memset(gSaveContext.inventory.items, ITEM_NONE, sizeof(gSaveContext.inventory.items));
    gSaveContext.ship.quest.id = QUEST_RANDOMIZER;
    gSaveContext.linkAge = adult ? LINK_AGE_ADULT : LINK_AGE_CHILD;
    gSaveContext.equips.buttonItems[0] = ITEM_NONE;
    gSaveContext.buttonStatus[0] = BTN_ENABLED;
    if (swordlessFlag) {
        gSaveContext.infTable[INFTABLE_SWORDLESS >> 4] |= (u16)(1 << (INFTABLE_SWORDLESS & 0xF));
    }
}

} // namespace

/**
 * @return 0 when every leg holds, 1 otherwise.
 */
extern "C" int OoT_SwordlessEponaItemsTest_Run(const char* sourceDir) {
    const char* row = "oot-swordless-epona-items";
    printf("[TEST] %s: Swordless Epona Items, the temporary-B hooks and their callers (#1736, SoH 360f4882d, "
           "upstream PR 6727)\n",
           row);
    if (OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext == nullptr ||
        Rando::Context::GetInstance() == nullptr) {
        printf("[TEST] FAIL: %s needs OTRGlobals' randomizer context\n", row);
        return 1;
    }
    sUg1736Failures = 0;
    auto settings = Rando::Settings::GetInstance();
    settings->CreateOptions(); // idempotent; names, groups and the fold walk need it
    const std::shared_ptr<Rando::Context> ctx = Rando::Context::GetInstance();
    const uint8_t priorOption = ctx->GetOption(RSK_SWORDLESS_EPONA_ITEMS).Get();
    const uint8_t priorMasterSword = ctx->GetOption(RSK_SHUFFLE_MASTER_SWORD).Get();
    std::unique_ptr<SaveContext> priorSave = std::make_unique<SaveContext>();
    std::memcpy(priorSave.get(), &gSaveContext, sizeof(SaveContext));

    // S1: the option, as upstream names it, on upstream's menu page.
    Rando::Option& option = settings->GetOption(RSK_SWORDLESS_EPONA_ITEMS);
    Ug1736Check(option.GetName() == "Swordless Epona Items" &&
                    option.GetCVarName() == CVAR_RANDOMIZER_SETTING("SwordlessEponaItems") &&
                    option.GetOptionCount() == 2,
                row, "S1: the option is upstream's \"Swordless Epona Items\" toggle on its CVar");
    const auto& logicPage = settings->GetOptionGroup(RSG_MENU_SECTION_LOGIC).GetOptions();
    const auto at = std::find(logicPage.begin(), logicPage.end(), &option);
    Ug1736Check(at != logicPage.end() && at != logicPage.begin() &&
                    *(at - 1) == &settings->GetOption(RSK_SLINGBOW_BREAK_BEEHIVES),
                row, "S1: it sits on the Logic section, after Slingshot/Bow Can Break Beehives, as upstream has it");

    // S2: the fold never reads it, whichever way it is set (every world keeps its seed).
    // The folded TEXT is compared, not only its line count: with the skip removed the
    // option folds one line at both values, so the counts still match, but the text
    // ends in "Off" against "On" and its length and digest differ.
    ctx->GetOption(RSK_SWORDLESS_EPONA_ITEMS).Set(RO_GENERIC_OFF);
    const int linesOff = OoT_Rando_TestFoldLines();
    uint32_t digestOff = 0u;
    const int lengthOff = OoT_Rando_TestFoldDigest(&digestOff);
    ctx->GetOption(RSK_SWORDLESS_EPONA_ITEMS).Set(RO_GENERIC_ON);
    const int linesOn = OoT_Rando_TestFoldLines();
    uint32_t digestOn = 0u;
    const int lengthOn = OoT_Rando_TestFoldDigest(&digestOn);
    int foldedGroupsHolding = 0;
    for (size_t g = 0; g < RSG_MAX; g++) {
        const auto& group = settings->GetOptionGroup((RandomizerSettingGroupKey)g);
        if (group.GetContainsType() == Rando::OptionGroupType::SUBGROUP) {
            continue;
        }
        for (const Rando::Option* held : group.GetOptions()) {
            foldedGroupsHolding += held == &option ? 1 : 0;
        }
    }
    printf("[TEST] %s: S2: fold lines %d (off) and %d (on); text %d bytes %08x (off) and %d bytes %08x (on); the "
           "option is in %d folded group(s)\n",
           row, linesOff, linesOn, lengthOff, (unsigned)digestOff, lengthOn, (unsigned)digestOn, foldedGroupsHolding);
    Ug1736Check(foldedGroupsHolding >= 1, row,
                "S2: the fold's loop reaches the option (so its skip is what keeps it out)");
    Ug1736Check(linesOff > 0 && linesOff == linesOn, row,
                "S2: the settings fold reads the same lines with the option off and on");
    Ug1736Check(lengthOff > 0 && lengthOff == lengthOn && digestOff == digestOn, row,
                "S2: the folded text is the same with the option off and on (the fold never reads it)");

    // S3: option off, a swordless child: the hooks block the glitch as before.
    ctx->GetOption(RSK_SWORDLESS_EPONA_ITEMS).Set(RO_GENERIC_OFF);
    ctx->GetOption(RSK_SHUFFLE_MASTER_SWORD).Set(RO_GENERIC_OFF);
    Ug1736SwordlessSave(false, true);
    Ug1736Check(OoT_Rando_TestTempB(0, 0) == 1, row, "S3: off: a swordless child's empty B counts as occupied");
    gSaveContext.buttonStatus[0] = gSaveContext.equips.buttonItems[0]; // z_parameter.c's own stash
    Ug1736Check(OoT_Rando_TestTempB(1, 1) == 1 && gSaveContext.buttonStatus[0] == ITEM_NONE_FE, row,
                "S3: off: the stash becomes the swordless sentinel");
    Ug1736Check(OoT_Rando_TestTempB(2, 0) == 1, row, "S3: off: a stashed sentinel asks for the restore");
    Ug1736Check(OoT_Rando_TestTempB(0, 0) == 0, row, "S3: off: once stashed, the empty B is not tracked twice");
    gSaveContext.equips.buttonItems[0] = gSaveContext.buttonStatus[0]; // z_parameter.c's own restore
    Ug1736Check(OoT_Rando_TestTempB(3, 1) == 1 && gSaveContext.equips.buttonItems[0] == ITEM_NONE &&
                    gSaveContext.buttonStatus[0] == BTN_ENABLED,
                row, "S3: off: the restore turns the sentinel back into an empty, enabled B");

    // S4: the #1327 sword guard: a sword on B survives the restore.
    gSaveContext.buttonStatus[0] = ITEM_NONE_FE;
    gSaveContext.equips.buttonItems[0] = ITEM_SWORD_KOKIRI;
    Ug1736Check(OoT_Rando_TestTempB(3, 1) == 1 && gSaveContext.equips.buttonItems[0] == ITEM_SWORD_KOKIRI &&
                    gSaveContext.buttonStatus[0] == BTN_ENABLED,
                row, "S4: a sword already on B stays there when the sentinel is cleared (#1327)");

    // S5: who counts as swordless.
    Ug1736SwordlessSave(true, true);
    Ug1736Check(OoT_Rando_TestTempB(0, 0) == 0, row, "S5: an adult without Master Sword shuffle is not swordless");
    ctx->GetOption(RSK_SHUFFLE_MASTER_SWORD).Set(RO_GENERIC_ON);
    Ug1736Check(OoT_Rando_TestTempB(0, 0) == 1, row, "S5: an adult under Master Sword shuffle is");
    Ug1736SwordlessSave(false, false);
    Ug1736Check(OoT_Rando_TestTempB(0, 0) == 0, row, "S5: a child without the swordless flag is not");
    Ug1736SwordlessSave(false, true);
    gSaveContext.equips.buttonItems[0] = ITEM_SWORD_KOKIRI;
    Ug1736Check(OoT_Rando_TestTempB(0, 1) == 1, row, "S5: a sword on B is occupied (the vanilla answer stands)");

    // S6: option on: the glitch is the player's.
    ctx->GetOption(RSK_SWORDLESS_EPONA_ITEMS).Set(RO_GENERIC_ON);
    Ug1736SwordlessSave(false, true);
    Ug1736Check(OoT_Rando_TestTempB(0, 0) == 0, row, "S6: on: a swordless child's empty B stays empty");
    gSaveContext.buttonStatus[0] = gSaveContext.equips.buttonItems[0];
    Ug1736Check(OoT_Rando_TestTempB(1, 1) == 1 && gSaveContext.buttonStatus[0] == ITEM_NONE, row,
                "S6: on: no sentinel is stashed");
    Ug1736Check(OoT_Rando_TestTempB(2, 0) == 0, row, "S6: on: no restore is asked for");

    // S7: the callers, from source.
    const std::string param = Ug1736ReadSource(sourceDir, "games/oot/src/code/z_parameter.c");
    Ug1736Check(!param.empty(), row, "S7: z_parameter.c is readable under RSBS_SOURCE_DIR");
    const std::string body = Ug1736Body(param, "void func_80083108(PlayState* play) {");
    Ug1736Check(param.find("Interface_RandoRestoreSwordless") == std::string::npos &&
                    param.find("randoCanTrackSwordless") == std::string::npos,
                row, "S7: z_parameter.c keeps no swordless logic of its own");
    Ug1736Check(Ug1736Count(body, "GameInteractor_Should(VB_TEMP_B_TREAT_AS_OCCUPIED") == 2 &&
                    Ug1736Count(body, "GameInteractor_Should(VB_TEMP_B_STASH_SWORDLESS, true, play);") == 2 &&
                    Ug1736Count(body, "GameInteractor_Should(VB_TEMP_B_SHOULD_RESTORE") == 2,
                row, "S7: func_80083108 asks the three entry hooks where upstream does");
    Ug1736Check(Ug1736Count(param, "GameInteractor_Should(VB_TEMP_B_RESTORE_SWORDLESS, true);") == 7, row,
                "S7: z_parameter.c restores through the hook at its seven sites");
    static const char* const kRestoreCallers[] = {
        "games/oot/src/code/z_game_over.c",
        "games/oot/src/code/z_play.c",
        "games/oot/src/overlays/misc/ovl_kaleido_scope/z_kaleido_scope_PAL.c",
        "games/oot/soh/Enhancements/randomizer/randomizer_entrance.c",
    };
    for (const char* caller : kRestoreCallers) {
        const std::string text = Ug1736ReadSource(sourceDir, caller);
        const bool ok = Ug1736Count(text, "GameInteractor_Should(VB_TEMP_B_RESTORE_SWORDLESS, true);") == 1;
        printf("[TEST] %s: S7: %s restores through the hook: %d\n", row, caller, ok ? 1 : 0);
        Ug1736Check(ok, row, "S7: each other caller restores through the hook once");
    }

    ctx->GetOption(RSK_SWORDLESS_EPONA_ITEMS).Set(priorOption);
    ctx->GetOption(RSK_SHUFFLE_MASTER_SWORD).Set(priorMasterSword);
    std::memcpy(&gSaveContext, priorSave.get(), sizeof(SaveContext));
    if (sUg1736Failures != 0) {
        printf("[TEST] FAIL (%s): %d failure(s)\n", row, sUg1736Failures);
        return 1;
    }
    printf("[TEST] PASS: %s\n", row);
    return 0;
}
