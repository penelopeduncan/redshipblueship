/**
 * @file oot_links_pocket_reward_test.cpp
 * @brief #1749 lane w8-names: Link's Pocket Reward Type (Ship of Harkinian 92a1d260d, upstream PR 6213) and the
 *        load aliases the lane's renames keep. Row OoTLinksPocketReward (CTest label `rando`), dispatch
 *        `oot-links-pocket-reward` in src/common/test_runner.cpp; the bring-up is oot-swordless-epona-items'
 *        (OTRGlobals' randomizer context). No ROM: the generations run in whatever archive set the build directory
 *        holds, as oot-chest-game-shuffle's.
 *
 *  O  THE OPTION. RSK_LINKS_POCKET_REWARD is appended (288, after RSK_SWORDLESS_EPONA_ITEMS: randoSettings is
 *     saved by index), named and keyed as upstream names it, with upstream's three values, and sits in Shuffle
 *     Items right after Link's Pocket (the group the settings fold reads it from). O5: Settings::
 *     LinksPocketRewardActs, the rule the menu and the settings fold share, holds exactly where
 *     RandomizeDungeonRewards reads the option.
 *  M  THE MENU STATE. One helper decides it from both callbacks: shown under End of Dungeons, or when Link's
 *     Pocket is Dungeon Reward; hidden otherwise; hidden and disabled under Vanilla. M5 is the case upstream's
 *     Shuffle Dungeon Rewards callback gets wrong (it unhid the row with Link's Pocket on Advancement).
 *  A  THE ALIASES. Old names still load: the option name "Sleeping Waterfall" (SoH d923dd3a4), the value text
 *     "All Grass/Bushes" (63859efa4), the nine grotto gossip stone and stone fairy spoiler names (06802049b) and
 *     the six French item names (52a08daf0), through the lookup tables and through Settings::ParseJson itself.
 *     The current names are the new ones, and no alias shadows a current name.
 *  H  THE HELL MODE PRESET (SoH a57cdc6f7, upstream PR 6570): Progressive Bombchu Bags, the twelve keys upstream
 *     added, no Skip Epona Race, and every key it sets names a real randomizer option.
 *  G  GENERATIONS. Nine real generations: the default Reward Type folds nothing new (G1); Stone and Medallion
 *     under End of Dungeons put a stone or a medallion in Link's Pocket on each of three seeds and fold exactly
 *     one more settings line (G2, G3: with the typed draw gone, the fill would put a random reward there, which
 *     is a stone about one time in three and a medallion about two in three, so one seed alone could pass by
 *     chance); Stone under Any Dungeon with Link's Pocket on Dungeon Reward puts a stone there (G4); Stone where
 *     the draw never reads it (Any Dungeon, Link's Pocket on Advancement) folds nothing (G5).
 *     The dungeon-reward draw runs before the paired general pass is deferred (fill.cpp), so the option reaches a
 *     paired world.
 *
 * Every leg puts back what it changes: CVars, the options' menu state and the context's options.
 */

#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/settings.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/item_location.h"
#include "soh/OTRGlobals.h"

#include <libultraship/bridge.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

// 3drando/menu.cpp: the headless generation bridge every rando row uses.
extern "C" int Rando_HeadlessSeedTest(const char* seedStr);
// 3drando/playthrough.cpp: what the last settings fold folded.
extern "C" int OoT_Rando_LastSettingsFold(uint32_t* outTotalLines, uint32_t* outExcludeLines, int groupCap);

namespace {

int sLprFailures = 0;

void LprCheck(bool ok, const char* leg, const char* what) {
    printf("[TEST] oot-links-pocket-reward: %s: %s: %s\n", leg, ok ? "ok" : "FAIL", what);
    if (!ok) {
        sLprFailures++;
    }
}

/** A key's stored state, put back by Restore. */
struct LprSavedKey {
    const char* key = nullptr;
    bool existed = false;
    int32_t value = 0;
    void Save(const char* k) {
        key = k;
        existed = CVarExists(k);
        value = CVarGetInteger(k, 0);
    }
    void Restore() const {
        if (existed) {
            CVarSetInteger(key, value);
        } else {
            CVarClear(key);
        }
    }
};

const char* const kLprDungeonRewardsKey = CVAR_RANDOMIZER_SETTING("ShuffleDungeonReward");
const char* const kLprLinksPocketKey = CVAR_RANDOMIZER_SETTING("LinksPocket");
const char* const kLprRewardTypeKey = CVAR_RANDOMIZER_SETTING("LinksPocketReward");

bool LprIsStone(RandomizerGet rg) {
    return rg >= RG_KOKIRI_EMERALD && rg <= RG_ZORA_SAPPHIRE;
}

bool LprIsMedallion(RandomizerGet rg) {
    return rg >= RG_FOREST_MEDALLION && rg <= RG_LIGHT_MEDALLION;
}

// ---- O: the option ---------------------------------------------------------------------------------------------

void LprCheckOption() {
    auto settings = Rando::Settings::GetInstance();
    Rando::Option& option = settings->GetOption(RSK_LINKS_POCKET_REWARD);
    LprCheck(RSK_LINKS_POCKET_REWARD == 288 && RSK_LINKS_POCKET_REWARD == RSK_SWORDLESS_EPONA_ITEMS + 1, "O1",
             "the key is appended right after RSK_SWORDLESS_EPONA_ITEMS (288): saved settings keep their indices");
    LprCheck(option.GetName() == "Link's Pocket Reward Type" && option.GetCVarName() == kLprRewardTypeKey, "O2",
             "the option is upstream's \"Link's Pocket Reward Type\" on gRandoSettings.LinksPocketReward");
    LprCheck(option.GetOptionCount() == 3 && option.GetOptionText(RO_LINKS_POCKET_REWARD) == "Dungeon Reward" &&
                 option.GetOptionText(RO_LINKS_POCKET_STONE) == "Stone" &&
                 option.GetOptionText(RO_LINKS_POCKET_MEDALLION) == "Medallion",
             "O3", "the three values are upstream's, in its order");
    const auto& shuffle = settings->GetOptionGroup(RSG_SHUFFLE).GetOptions();
    const auto at = std::find(shuffle.begin(), shuffle.end(), &option);
    LprCheck(at != shuffle.end() && at != shuffle.begin() && *(at - 1) == &settings->GetOption(RSK_LINKS_POCKET), "O4",
             "the option sits in Shuffle Items right after Link's Pocket");
    // O5: every Shuffle Dungeon Rewards value against every Link's Pocket value. The draw reads the option under
    // End of Dungeons, and with Link's Pocket on Dungeon Reward outside Vanilla; nowhere else.
    int rulesOk = 0;
    int rulesTotal = 0;
    for (uint8_t rewards = RO_DUNGEON_REWARDS_VANILLA; rewards <= RO_DUNGEON_REWARDS_ANYWHERE; rewards++) {
        for (uint8_t pocket = RO_LINKS_POCKET_DUNGEON_REWARD; pocket <= RO_LINKS_POCKET_NOTHING; pocket++) {
            const bool reads = rewards == RO_DUNGEON_REWARDS_END_OF_DUNGEON ||
                               (rewards != RO_DUNGEON_REWARDS_VANILLA && pocket == RO_LINKS_POCKET_DUNGEON_REWARD);
            rulesTotal++;
            rulesOk += Rando::Settings::LinksPocketRewardActs(rewards, pocket) == reads ? 1 : 0;
        }
    }
    LprCheck(rulesTotal == 20 && rulesOk == rulesTotal, "O5",
             "LinksPocketRewardActs holds exactly under End of Dungeons, or Dungeon Reward outside Vanilla");
}

// ---- M: the menu state -----------------------------------------------------------------------------------------

void LprMenuCase(const char* leg, int dungeonRewards, int linksPocket, RandomizerSettingKey callbackOf, bool hidden,
                 bool disabled, const char* what) {
    auto settings = Rando::Settings::GetInstance();
    CVarSetInteger(kLprDungeonRewardsKey, dungeonRewards);
    CVarSetInteger(kLprLinksPocketKey, linksPocket);
    settings->GetOption(callbackOf).RunCallback();
    const Rando::Option& option = settings->GetOption(RSK_LINKS_POCKET_REWARD);
    LprCheck(option.IsHidden() == hidden && option.IsDisabled() == disabled, leg, what);
}

void LprCheckMenu() {
    auto settings = Rando::Settings::GetInstance();
    LprSavedKey rewards;
    LprSavedKey pocket;
    rewards.Save(kLprDungeonRewardsKey);
    pocket.Save(kLprLinksPocketKey);

    LprMenuCase("M1", RO_DUNGEON_REWARDS_END_OF_DUNGEON, RO_LINKS_POCKET_ADVANCEMENT, RSK_SHUFFLE_DUNGEON_REWARDS,
                false, false, "End of Dungeons shows the Reward Type, whatever Link's Pocket holds");
    LprMenuCase("M2", RO_DUNGEON_REWARDS_ANY_DUNGEON, RO_LINKS_POCKET_ADVANCEMENT, RSK_LINKS_POCKET, true, false,
                "Any Dungeon with Link's Pocket on Advancement hides it");
    LprMenuCase("M3", RO_DUNGEON_REWARDS_ANY_DUNGEON, RO_LINKS_POCKET_DUNGEON_REWARD, RSK_LINKS_POCKET, false, false,
                "Any Dungeon with Link's Pocket on Dungeon Reward shows it");
    LprMenuCase("M4", RO_DUNGEON_REWARDS_VANILLA, RO_LINKS_POCKET_DUNGEON_REWARD, RSK_SHUFFLE_DUNGEON_REWARDS, true,
                true, "Vanilla hides and disables it");
    LprCheck(settings->GetOption(RSK_LINKS_POCKET_REWARD).GetDisabledText().find("Vanilla") != std::string::npos, "M4b",
             "the disabled text names Vanilla");
    LprMenuCase("M5", RO_DUNGEON_REWARDS_ANY_DUNGEON, RO_LINKS_POCKET_ADVANCEMENT, RSK_SHUFFLE_DUNGEON_REWARDS, true,
                false,
                "leaving Vanilla for Any Dungeon with Link's Pocket on Advancement keeps it hidden (the Shuffle "
                "Dungeon Rewards callback follows the Link's Pocket rule) and enables it again");

    rewards.Restore();
    pocket.Restore();
    settings->GetOption(RSK_SHUFFLE_DUNGEON_REWARDS).RunCallback();
    settings->GetOption(RSK_LINKS_POCKET).RunCallback();
}

// ---- A: the aliases --------------------------------------------------------------------------------------------

struct LprRenamedLocation {
    RandomizerCheck rc;
    const char* newShortName;
};

const LprRenamedLocation kLprRenamedLocations[] = {
    { RC_KF_STORMS_GROTTO_GOSSIP_STONE, "Storms Grotto Gossip Stone" },
    { RC_HF_NEAR_MARKET_GROTTO_GOSSIP_STONE, "Near Market Grotto Gossip Stone" },
    { RC_HF_SOUTHEAST_GROTTO_GOSSIP_STONE, "Southeast Grotto Gossip Stone" },
    { RC_KF_STORMS_GROTTO_GOSSIP_STONE_FAIRY, "Storms Grotto Gossip Stone Fairy" },
    { RC_KF_STORMS_GROTTO_GOSSIP_STONE_FAIRY_BIG, "Storms Grotto Gossip Stone Big Fairy" },
    { RC_HF_NEAR_MARKET_GROTTO_GOSSIP_STONE_FAIRY, "Near Market Grotto Gossip Stone Fairy" },
    { RC_HF_NEAR_MARKET_GROTTO_GOSSIP_STONE_FAIRY_BIG, "Near Market Grotto Gossip Stone Big Fairy" },
    { RC_HF_SOUTHEAST_GROTTO_GOSSIP_STONE_FAIRY, "Southeast Grotto Gossip Stone Fairy" },
    { RC_HF_SOUTHEAST_GROTTO_GOSSIP_STONE_FAIRY_BIG, "Southeast Grotto Gossip Stone Big Fairy" },
};

struct LprRenamedItem {
    RandomizerGet rg;
    const char* oldFrench;
    const char* newFrench;
};

const LprRenamedItem kLprRenamedItems[] = {
    { RG_FIRE_ARROWS, "Flèches de Feu", "Flèche de Feu" },
    { RG_ICE_ARROWS, "Flèches de Glace", "Flèche de Glace" },
    { RG_LIGHT_ARROWS, "Flèches de Lumière", "Flèche de Lumière" },
    { RG_MAGIC_BEAN, "Haricots Magiques", "Haricot Magique" },
    { RG_DOUBLE_DEFENSE, "Double Défence", "Double Défense" },
    { RG_GREG_RUPEE, "Rubis Greg", "Greg le Rubis Vert" },
};

/** The old spoiler name: the current one without its first "Grotto " (the area prefix is unchanged). */
std::string LprOldLocationName(const std::string& current) {
    std::string old = current;
    const size_t at = old.find("Grotto ");
    if (at != std::string::npos) {
        old.erase(at, 7);
    }
    return old;
}

void LprCheckAliases() {
    auto settings = Rando::Settings::GetInstance();
    // A run without game archives may hold only the hand-written location names; the guard keeps InitHashMaps
    // from emplacing the actor multimap twice (oot-logic-gates' SN legs do the same).
    if (Rando::StaticData::CheckFromActorMultimap.empty()) {
        Rando::StaticData::InitHashMaps();
    }

    // A1-A2: Sleeping Waterfall's option name (d923dd3a4).
    RandomizerSettingKey key = RSK_MAX;
    LprCheck(settings->GetOption(RSK_SLEEPLESS_WATERFALL).GetName() == "Sleepless Waterfall" &&
                 Rando::StaticData::FindName(Rando::StaticData::optionNameToEnum, "Sleepless Waterfall", &key) &&
                 key == RSK_SLEEPLESS_WATERFALL,
             "A1", "the option is \"Sleepless Waterfall\" and its name loads it");
    key = RSK_MAX;
    LprCheck(Rando::StaticData::FindName(Rando::StaticData::optionNameToEnum, "Sleeping Waterfall", &key) &&
                 key == RSK_SLEEPLESS_WATERFALL,
             "A2", "the old name \"Sleeping Waterfall\" still loads the option");

    // A3-A4: Shuffle Grass's value text (63859efa4).
    Rando::Option& grass = settings->GetOption(RSK_SHUFFLE_GRASS);
    LprCheck(grass.GetOptionCount() == 4 && grass.GetOptionText(RO_SHUFFLE_GRASS_ALL) == "All Grass" &&
                 grass.GetValueFromText("All Grass") == RO_SHUFFLE_GRASS_ALL,
             "A3", "Shuffle Grass's last value is \"All Grass\" and loads as All Grass");
    LprCheck(grass.GetValueFromText("All Grass/Bushes") == RO_SHUFFLE_GRASS_ALL &&
                 grass.GetValueFromText("Overworld") == RO_SHUFFLE_GRASS_OVERWORLD,
             "A4", "the old text \"All Grass/Bushes\" loads as All Grass, and the other values keep theirs");

    // A5-A7: the nine grotto gossip stone and stone fairy names (06802049b).
    std::set<std::string> currentNames;
    for (const auto& location : Rando::StaticData::GetLocationTable()) {
        currentNames.insert(location.GetName());
    }
    int renamedOk = 0;
    int oldOk = 0;
    int oldUnshadowed = 0;
    for (const LprRenamedLocation& renamed : kLprRenamedLocations) {
        const std::string& name = Rando::StaticData::GetLocation(renamed.rc)->GetName();
        const std::string shortName = renamed.newShortName;
        RandomizerCheck rc = RC_UNKNOWN_CHECK;
        if (name.size() > shortName.size() &&
            name.compare(name.size() - shortName.size(), shortName.size(), shortName) == 0 &&
            Rando::StaticData::FindName(Rando::StaticData::locationNameToEnum, name, &rc) && rc == renamed.rc) {
            renamedOk++;
        }
        const std::string old = LprOldLocationName(name);
        rc = RC_UNKNOWN_CHECK;
        if (old != name && Rando::StaticData::FindName(Rando::StaticData::locationNameToEnum, old, &rc) &&
            rc == renamed.rc) {
            oldOk++;
        }
        if (currentNames.count(old) == 0) {
            oldUnshadowed++;
        }
        printf("[TEST] oot-links-pocket-reward: A: %s (old \"%s\") -> check %d\n", name.c_str(), old.c_str(), (int)rc);
    }
    LprCheck(renamedOk == 9, "A5", "the nine locations carry \"Grotto\" and their new names load them");
    LprCheck(oldOk == 9, "A6", "the nine old spoiler names still load the same checks");
    LprCheck(oldUnshadowed == 9, "A7", "no old name is another location's current name");

    // A8-A9: the six French item names (52a08daf0).
    int frenchOk = 0;
    int oldFrenchOk = 0;
    for (const LprRenamedItem& renamed : kLprRenamedItems) {
        RandomizerGet rg = RG_NONE;
        if (Rando::StaticData::RetrieveItem(renamed.rg).GetName().GetFrench() == renamed.newFrench &&
            Rando::StaticData::FindName(Rando::StaticData::itemNameToEnum, renamed.newFrench, &rg) &&
            rg == renamed.rg) {
            frenchOk++;
        }
        rg = RG_NONE;
        if (Rando::StaticData::FindName(Rando::StaticData::itemNameToEnum, renamed.oldFrench, &rg) &&
            rg == renamed.rg) {
            oldFrenchOk++;
        }
    }
    LprCheck(frenchOk == 6, "A8", "the six items carry their new French names, which load them");
    LprCheck(oldFrenchOk == 6, "A9", "the six old French names still load the same items");

    // A10: one spoiler log's settings and excluded locations, written before the renames, through ParseJson.
    auto world = Rando::Context::GetInstance();
    if (world == nullptr) {
        LprCheck(false, "A10", "no randomizer context to load a spoiler log into");
        return;
    }
    const std::string savedSeedString = world->GetSeedString();
    const uint32_t savedSeed = world->GetSeed();
    const uint8_t savedWaterfall = world->GetOption(RSK_SLEEPLESS_WATERFALL).Get();
    const uint8_t savedGrass = world->GetOption(RSK_SHUFFLE_GRASS).Get();
    const uint8_t savedExcluded =
        world->GetItemLocation(RC_KF_STORMS_GROTTO_GOSSIP_STONE_FAIRY)->GetExcludedOption().Get();
    world->GetOption(RSK_SLEEPLESS_WATERFALL).Set(RO_WATERFALL_CLOSED);
    world->GetOption(RSK_SHUFFLE_GRASS).Set(RO_SHUFFLE_GRASS_OFF);
    world->GetItemLocation(RC_KF_STORMS_GROTTO_GOSSIP_STONE_FAIRY)->SetExcludedOption(RO_GENERIC_OFF);
    settings->AssignContext(world);
    nlohmann::json doc;
    doc["seed"] = "x";
    doc["finalSeed"] = 0;
    doc["settings"]["Sleeping Waterfall"] = "Open";
    doc["settings"]["Shuffle Grass"] = "All Grass/Bushes";
    doc["excludedLocations"] = nlohmann::json::array(
        { LprOldLocationName(Rando::StaticData::GetLocation(RC_KF_STORMS_GROTTO_GOSSIP_STONE_FAIRY)->GetName()) });
    bool threw = false;
    try {
        settings->ParseJson(doc);
    } catch (...) { threw = true; }
    LprCheck(!threw && world->GetOption(RSK_SLEEPLESS_WATERFALL).Is(RO_WATERFALL_OPEN) &&
                 world->GetOption(RSK_SHUFFLE_GRASS).Is(RO_SHUFFLE_GRASS_ALL) &&
                 world->GetItemLocation(RC_KF_STORMS_GROTTO_GOSSIP_STONE_FAIRY)->IsExcluded(),
             "A10",
             "an old log's \"Sleeping Waterfall\": \"Open\", \"All Grass/Bushes\" and old fairy name load as "
             "written");
    world->GetOption(RSK_SLEEPLESS_WATERFALL).Set(savedWaterfall);
    world->GetOption(RSK_SHUFFLE_GRASS).Set(savedGrass);
    world->GetItemLocation(RC_KF_STORMS_GROTTO_GOSSIP_STONE_FAIRY)->SetExcludedOption(savedExcluded);
    world->SetSeedString(savedSeedString);
    world->SetSeed(savedSeed);
}

// ---- H: the Hell Mode preset -----------------------------------------------------------------------------------

/** gRandoSettings keys the preset holds that no option reads; oot_preset_world_test.cpp's kInertKeys says why. */
const char* const kLprInertPresetKeys[] = {
    "CuccosToReturn", // Ship of Harkinian's own preset key: an Enhancements row here (gEnhancements.CuccosToReturn)
};

void LprCheckHellMode(const char* sourceDir) {
    const std::string path = std::string(sourceDir == nullptr ? "" : sourceDir) +
                             "/games/oot/assets/custom/presets/Rando Seed Settings - "
                             "Hell Mode.json";
    std::ifstream in(path, std::ios::binary);
    nlohmann::json doc;
    bool parsed = false;
    if (in) {
        try {
            in >> doc;
            parsed = doc.contains("blocks") && doc["blocks"].contains("rando") &&
                     doc["blocks"]["rando"].contains("gRandoSettings") &&
                     doc["blocks"]["rando"]["gRandoSettings"].is_object();
        } catch (...) { parsed = false; }
    }
    LprCheck(parsed, "H1", "the Hell Mode preset reads as JSON with a gRandoSettings block");
    if (!parsed) {
        return;
    }
    const nlohmann::json& rando = doc["blocks"]["rando"]["gRandoSettings"];
    LprCheck(rando.value("BombchuBag", -1) == RO_BOMBCHU_BAG_PROGRESSIVE, "H2",
             "Bombchu Bag is Progressive Bags (2), as upstream a57cdc6f7 sets it");
    static const char* const kAdded[] = {
        "MedallionLockedTrials",
        "MixThievesHideout",
        "ShuffleBeanSouls",
        "ShuffleBushes",
        "ShuffleClimb",
        "ShuffleCrawl",
        "ShuffleGanonTowerEntrance",
        "ShuffleGrab",
        "ShuffleOpenChest",
        "ShuffleSpeak",
        "ShuffleThievesHideoutEntrances",
        "ShuffleTrees",
    };
    int added = 0;
    for (const char* name : kAdded) {
        added += rando.value(name, 0) == 1 ? 1 : 0;
    }
    LprCheck(added == 12, "H3", "the twelve keys upstream added are on");
    LprCheck(!rando.contains("SkipEponaRace"), "H4", "Skip Epona Race is gone, as upstream removed it");
    std::set<std::string> cvars;
    auto settings = Rando::Settings::GetInstance();
    for (int k = 0; k < RSK_MAX; k++) {
        cvars.insert(settings->GetOption((RandomizerSettingKey)k).GetCVarName());
    }
    for (const char* inert : kLprInertPresetKeys) {
        cvars.insert(std::string(CVAR_RANDOMIZER_SETTING("")) + inert);
    }
    int unknown = 0;
    for (auto it = rando.begin(); it != rando.end(); ++it) {
        if (cvars.count(std::string(CVAR_RANDOMIZER_SETTING("")) + it.key()) == 0) {
            printf("[TEST] oot-links-pocket-reward: H5: gRandoSettings.%s names no randomizer option\n",
                   it.key().c_str());
            unknown++;
        }
    }
    LprCheck(unknown == 0, "H5", "every key the preset sets names a randomizer option, or a known inert key");
    LprCheck(doc.value("ConfigVersion", 0) == 11, "H6", "the preset keeps ConfigVersion 11, as every shipped one");
}

// ---- G: generations --------------------------------------------------------------------------------------------

struct LprWorld {
    bool generated = false;
    RandomizerGet pocket = RG_NONE;
    uint8_t rewardType = 0xFF;
    uint32_t foldLines = 0;
    int foldRuns = 0;
};

// G2 and G3 run on all three; the other legs on the first.
const char* const kLprSeedStrings[] = { "LPR1749", "LPR1749B", "LPR1749C" };

LprWorld LprGenerate(const char* leg, const char* seedStr) {
    LprWorld w;
    w.generated = Rando_HeadlessSeedTest(seedStr) == 0;
    w.foldRuns = OoT_Rando_LastSettingsFold(&w.foldLines, nullptr, 0);
    auto world = Rando::Context::GetInstance();
    if (world != nullptr) {
        Rando::ItemLocation* il = world->GetItemLocation(RC_LINKS_POCKET);
        w.pocket = il == nullptr ? RG_NONE : il->GetPlacedRandomizerGet();
        w.rewardType = world->GetOption(RSK_LINKS_POCKET_REWARD).Get();
    }
    printf("[TEST] oot-links-pocket-reward: %s (seed %s): generated %d, Link's Pocket holds %d, Reward Type %d, "
           "fold %u line(s) over %d run(s)\n",
           leg, seedStr, w.generated ? 1 : 0, (int)w.pocket, (int)w.rewardType, w.foldLines, w.foldRuns);
    return w;
}

void LprCheckGenerations() {
    LprSavedKey rewards;
    LprSavedKey pocket;
    LprSavedKey type;
    rewards.Save(kLprDungeonRewardsKey);
    pocket.Save(kLprLinksPocketKey);
    type.Save(kLprRewardTypeKey);

    CVarSetInteger(kLprDungeonRewardsKey, RO_DUNGEON_REWARDS_END_OF_DUNGEON);
    CVarClear(kLprLinksPocketKey);
    CVarClear(kLprRewardTypeKey);
    const LprWorld g1 = LprGenerate("G1 End of Dungeons, Reward Type cleared", kLprSeedStrings[0]);
    LprCheck(g1.generated && g1.foldRuns >= 1 && g1.rewardType == RO_LINKS_POCKET_REWARD &&
                 (LprIsStone(g1.pocket) || LprIsMedallion(g1.pocket)),
             "G1", "the default world generates with Reward Type Dungeon Reward and a dungeon reward in Link's Pocket");

    // G2/G3: three seeds each. Without the typed draw (fill.cpp) Link's Pocket gets a random reward from the
    // fill, which passes G2 on one seed about one time in three and G3 about two in three; all six pass by chance
    // about one time in ninety. The seeds are fixed, so a run is deterministic either way.
    CVarSetInteger(kLprRewardTypeKey, RO_LINKS_POCKET_STONE);
    int stones = 0;
    bool g2Folds = true;
    for (size_t seed = 0; seed < sizeof(kLprSeedStrings) / sizeof(kLprSeedStrings[0]); seed++) {
        const LprWorld g2 = LprGenerate("G2 End of Dungeons, Stone", kLprSeedStrings[seed]);
        stones += g2.generated && g2.rewardType == RO_LINKS_POCKET_STONE && LprIsStone(g2.pocket) ? 1 : 0;
        if (seed == 0) {
            g2Folds = g2.foldLines == g1.foldLines + 1;
        }
    }
    LprCheck(stones == 3, "G2",
             "End of Dungeons with Stone puts a spiritual stone in Link's Pocket on all three seeds");
    LprCheck(g2Folds, "G2b", "a non-default Reward Type folds exactly one more settings line; the default folds none");

    CVarSetInteger(kLprRewardTypeKey, RO_LINKS_POCKET_MEDALLION);
    int medallions = 0;
    bool g3Folds = true;
    for (size_t seed = 0; seed < sizeof(kLprSeedStrings) / sizeof(kLprSeedStrings[0]); seed++) {
        const LprWorld g3 = LprGenerate("G3 End of Dungeons, Medallion", kLprSeedStrings[seed]);
        medallions += g3.generated && g3.rewardType == RO_LINKS_POCKET_MEDALLION && LprIsMedallion(g3.pocket) ? 1 : 0;
        if (seed == 0) {
            g3Folds = g3.foldLines == g1.foldLines + 1;
        }
    }
    LprCheck(medallions == 3, "G3",
             "End of Dungeons with Medallion puts a medallion in Link's Pocket on all three seeds");
    LprCheck(g3Folds, "G3b", "Medallion folds as many lines as Stone");

    CVarSetInteger(kLprDungeonRewardsKey, RO_DUNGEON_REWARDS_ANY_DUNGEON);
    CVarSetInteger(kLprLinksPocketKey, RO_LINKS_POCKET_DUNGEON_REWARD);
    CVarSetInteger(kLprRewardTypeKey, RO_LINKS_POCKET_STONE);
    const LprWorld g4 = LprGenerate("G4 Any Dungeon, Link's Pocket Dungeon Reward, Stone", kLprSeedStrings[0]);
    LprCheck(g4.generated && LprIsStone(g4.pocket), "G4",
             "Any Dungeon with Link's Pocket on Dungeon Reward and Stone puts a spiritual stone there");
    LprCheck(g4.foldLines == g1.foldLines + 1, "G4b", "where the draw reads it, Stone folds one more line");

    // G5: the menu hides the row here but keeps its value; the draw never reads it, so it must not fold (the
    // world and its settings hash stay those of the same visible settings). With the fold's
    // LinksPocketRewardActs term gone, G5 folds one line more than G1.
    CVarSetInteger(kLprLinksPocketKey, RO_LINKS_POCKET_ADVANCEMENT);
    const LprWorld g5 = LprGenerate("G5 Any Dungeon, Link's Pocket Advancement, Stone", kLprSeedStrings[0]);
    LprCheck(g5.generated && g5.rewardType == RO_LINKS_POCKET_STONE && g5.foldLines == g1.foldLines, "G5",
             "a Reward Type the draw never reads folds nothing");

    rewards.Restore();
    pocket.Restore();
    type.Restore();
}

} // namespace

/**
 * @param sourceDir The source tree (RSBS_SOURCE_DIR), for the Hell Mode preset.
 * @return 0 when every leg holds, 1 otherwise.
 */
extern "C" int OoT_LinksPocketRewardTest_Run(const char* sourceDir) {
    printf("[TEST] oot-links-pocket-reward: Link's Pocket Reward Type puts a stone or a medallion in Link's Pocket, "
           "and the lane's renamed names still load (#1749)\n");
    if (OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext == nullptr) {
        printf("[TEST] FAIL: oot-links-pocket-reward needs OTRGlobals' randomizer context\n");
        return 1;
    }
    sLprFailures = 0;
    Rando::Settings::GetInstance()->CreateOptions(); // idempotent; what Rando_HeadlessSeedTest calls first

    LprCheckOption();
    LprCheckMenu();
    LprCheckAliases();
    LprCheckHellMode(sourceDir);
    LprCheckGenerations();

    if (sLprFailures != 0) {
        printf("[TEST] FAIL (oot-links-pocket-reward): %d failure(s)\n", sLprFailures);
        return 1;
    }
    printf("[TEST] PASS: oot-links-pocket-reward\n");
    return 0;
}
