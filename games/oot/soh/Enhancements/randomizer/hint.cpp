#include "hint.h"
#include "map"
#include "string"
#include "SeedContext.h"
#include <spdlog/spdlog.h>
#include "static_data.h"
#include "3drando/random.hpp"
#include "3drando/shops.hpp"
#ifdef RSBS_SINGLE_EXECUTABLE
#include "combo_area.h"       // src/common: the MM area a Termina slot names (#575 H3a)
#include "combo_goal.h"       // src/common: Combo_GoalAltarLine, the altar's win-condition line (SoH #7341)
#include "game.h"             // src/common: GAME_MM
#include "foreign_items.h"    // src/common: the crossed item's name and article (#575 H3b)
#include "shared_resources.h" // src/common: Combo_SharedSongOffGiveBecomesJunk (#1561)
#include "warp_song_items.h"  // src/common: Combo_ForeignGameTag, one tag after the name (#1169 XW11);
                              // Combo_SharedItemDisplayName, a shared item's plain name (#1560)
// ForeignItemsSingleExe.cpp (#575 H3b): the MM item OoT check `rc` yields, when the
// crossing store describes the world whose hint is rendered; else NULL.
extern "C" const SharedItem* OoT_Combo_HintTextCrossingAt(int rc);
#endif

namespace Rando {
#ifdef RSBS_SINGLE_EXECUTABLE
/** RedShipBlueShip (#575 H3a): the name of MM area `area` of the shared vocabulary,
 *  or NULL for 0 or anything outside the MM half. */
static const char* ForeignAreaName(uint8_t area) {
    if (area == COMBO_AREA_NONE || area > Combo_Area_Count((uint8_t)GAME_MM)) {
        return nullptr;
    }
    return Combo_Area_Name(ComboArea{ (uint8_t)GAME_MM, area });
}

/** RedShipBlueShip (#575 H3b): what an OoT hint calls the MM item crossing host
 *  `check` yields: its name and " (MM)", after its article when `withArticle`, as
 *  the check trackers mark it and as MM's stones mark an OoT item " (OoT)". "" when
 *  the check yields no MM item for the hint being rendered (see
 *  OoT_Combo_HintTextCrossingAt), so the check names what it holds. */
static std::string CrossedItemHintName(RandomizerCheck check, bool withArticle) {
    const SharedItem* item = OoT_Combo_HintTextCrossingAt((int)check);
    const char* name = item != nullptr ? Combo_DescribeItemName(*item) : nullptr;
    if (name == nullptr) {
        return "";
    }
    const char* article = withArticle ? Combo_DescribeItemArticle(*item) : nullptr;
    // #1560: a shared song or mask whose own name carries its game's tag is named without it.
    const char* shown = Combo_SharedItemDisplayName(item->originGame, item->id);
    return std::string(article != nullptr ? article : "") + (shown != nullptr ? shown : name) +
           Combo_ForeignItemTag(item->originGame, item->id, name);
}

/** The spoiler's name for hinted item `c`: the crossed item at a crossing host
 *  (#575 H3b), else the item table's English name, as upstream writes it, but for
 *  a shared item under its frozen rule, named without its tag (#1688). The hint's
 *  "item" is read by people only: no reader parses it back. */
static std::string SpoilerItemName(const std::vector<RandomizerCheck>& locations,
                                   const std::vector<RandomizerGet>& items, size_t c) {
    if (c < locations.size()) {
        const std::string crossed = CrossedItemHintName(locations[c], false);
        if (!crossed.empty()) {
            return crossed;
        }
    }
    if (const char* shared = Combo_SharedItemDisplayName((uint8_t)GAME_OOT, (uint16_t)items[c])) {
        return shared;
    }
    return StaticData::GetItemTable()[items[c]].GetName().GetEnglish();
}
#endif

Hint::Hint() {
}

Hint::Hint(RandomizerHint ownKey_, HintType hintType_, std::string distribution_,
           std::vector<RandomizerHintTextKey> hintKeys_, std::vector<RandomizerCheck> locations_,
           std::vector<RandomizerArea> areas_, std::vector<TrialKey> trials_)
    : ownKey(ownKey_), hintType(hintType_), distribution(std::move(distribution_)), hintKeys(hintKeys_),
      locations(locations_), areas(areas_), trials(trials_) {
    FillGapsInData();
    SetLocationsAsHinted();
    NamesChosen();
    enabled = true;
}

Hint::Hint(RandomizerHint ownKey_, HintType hintType_, std::vector<RandomizerHintTextKey> hintKeys_,
           std::vector<RandomizerCheck> locations_, std::vector<RandomizerArea> areas_, std::vector<TrialKey> trials_,
           bool yourPocket_, int num_)
    : ownKey(ownKey_), hintType(hintType_), hintKeys(hintKeys_), locations(locations_), areas(areas_), trials(trials_),
      yourPocket(yourPocket_), num(num_) {
    FillGapsInData();
    SetLocationsAsHinted();
    NamesChosen();
    enabled = true;
}

Hint::Hint(RandomizerHint ownKey_, std::vector<CustomMessage> messages_) : ownKey(ownKey_), messages(messages_) {
    hintType = HINT_TYPE_MESSAGE;
    enabled = true;
}

// RSBS (#1731): a name a hint document gives, looked up without adding it; a value that is not a string is unknown.
template <typename T>
static bool HintFindJsonName(const std::unordered_map<std::string, T>& table, const nlohmann::json& name, T* out) {
    return name.is_string() && StaticData::FindName(table, name.get<std::string>(), out);
}

void Hint::MarkUnknownName(const char* field, const nlohmann::json& name) {
    SPDLOG_WARN("Hint {}: unknown {} {}; the hint is loaded disabled", (int)ownKey, field, name.dump());
    // Reset whole, as an "enabled": false hint is left: a type the earlier fields set (Trial, Item, ...) must not
    // survive with its lists emptied, since GetHintText reads trials[0] for a Trial hint and a stone reads its text
    // without asking IsEnabled.
    const RandomizerHint key = ownKey;
    ResetVariables();
    ownKey = key;
    unknownName = true;
}

bool Hint::HasUnknownName() const {
    return unknownName;
}

Hint::Hint(RandomizerHint ownKey_, nlohmann::json json_) {
    ownKey = ownKey_;
    if (json_.contains("enabled") && !json_["enabled"].get<bool>()) {
        return;
    }
    enabled = true;

    // RSBS (#1731): every name below is looked up without adding it to its table (HintFindJsonName). A name this
    // build does not know used to become entry 0 of the table (the "Message" type, RC_UNKNOWN_CHECK, RA_NONE, the
    // Light Trial); the hint now loads disabled instead (MarkUnknownName), before FillGapsInData and
    // SetLocationsAsHinted, as an "enabled": false hint does. A spoiler load then fails
    // (Context::ParseHintSectionJson); a save load keeps the hint disabled rather than set the save aside.
    if (json_.contains("type")) {
        uint32_t type = HINT_TYPE_HINT_KEY;
        if (!HintFindJsonName(StaticData::hintTypeNameToEnum, json_["type"], &type)) {
            MarkUnknownName("type", json_["type"]);
            return;
        }
        hintType = (HintType)type;
    }

    if (hintType == HINT_TYPE_MESSAGE) {
        if (json_.contains("messages")) {
            for (auto message : json_["messages"]) {
                messages.push_back(CustomMessage(message.get<std::string>()));
            }
        } else if (json_.contains("message")) {
            messages.push_back(CustomMessage(json_["message"].get<std::string>()));
        }
    }

    if (json_.contains("distribution")) {
        distribution = json_["distribution"].get<std::string>();
    }

    if (json_.contains("locations")) {
        for (auto loc : json_["locations"]) {
            RandomizerCheck rc = RC_UNKNOWN_CHECK;
            if (!HintFindJsonName(StaticData::locationNameToEnum, loc, &rc)) {
                MarkUnknownName("locations", loc);
                return;
            }
            locations.push_back(rc);
        }
    } else if (json_.contains("location")) {
        RandomizerCheck rc = RC_UNKNOWN_CHECK;
        if (!HintFindJsonName(StaticData::locationNameToEnum, json_["location"], &rc)) {
            MarkUnknownName("location", json_["location"]);
            return;
        }
        locations.push_back(rc);
    }

    if (json_.contains("itemNamesChosen")) {
        for (auto name : json_["itemNamesChosen"]) {
            itemNamesChosen.push_back(name.get<uint8_t>());
        }
    } else if (json_.contains("itemNameChosen")) {
        itemNamesChosen.push_back(json_["itemNameChosen"].get<uint8_t>());
    }

    if (json_.contains("areas")) {
        for (auto area : json_["areas"]) {
            uint32_t ra = RA_NONE;
            if (!HintFindJsonName(Rando::StaticData::areaNameToEnum, area, &ra)) {
                MarkUnknownName("areas", area);
                return;
            }
            areas.push_back((RandomizerArea)ra);
        }
    } else if (json_.contains("area")) {
        uint32_t ra = RA_NONE;
        if (!HintFindJsonName(Rando::StaticData::areaNameToEnum, json_["area"], &ra)) {
            MarkUnknownName("area", json_["area"]);
            return;
        }
        areas.push_back((RandomizerArea)ra);
    }

#ifdef RSBS_SINGLE_EXECUTABLE
    // RedShipBlueShip (#575 H3a): the MM area each Termina slot names, by name. A
    // document without the field (an older save or spoiler) keeps "Termina".
    if (json_.contains("foreignAreas")) {
        for (auto name : json_["foreignAreas"]) {
            ComboArea area = { (uint8_t)GAME_MM, (uint8_t)COMBO_AREA_NONE };
            if (!name.is_string() || !Combo_Area_FromName((uint8_t)GAME_MM, name.get<std::string>().c_str(), &area) ||
                ForeignAreaName(area.area) == nullptr) {
                area.area = COMBO_AREA_NONE;
            }
            foreignAreas.push_back(area.area);
        }
    }
#endif

    if (json_.contains("areaNamesChosen")) {
        for (auto name : json_["areaNamesChosen"]) {
            areaNamesChosen.push_back(name.get<uint8_t>());
        }
    } else if (json_.contains("areaNameChosen")) {
        areaNamesChosen.push_back(json_["areaNameChosen"].get<uint8_t>());
    }

    if (json_.contains("trials")) {
        for (auto trial : json_["trials"]) {
            uint32_t tk = TK_LIGHT_TRIAL;
            if (!HintFindJsonName(Rando::StaticData::trialNameToEnum, trial, &tk)) {
                MarkUnknownName("trials", trial);
                return;
            }
            trials.push_back((TrialKey)tk);
        }
    } else if (json_.contains("trial")) {
        uint32_t tk = TK_LIGHT_TRIAL;
        if (!HintFindJsonName(Rando::StaticData::trialNameToEnum, json_["trial"], &tk)) {
            MarkUnknownName("trial", json_["trial"]);
            return;
        }
        trials.push_back((TrialKey)tk);
    }

    if (json_.contains("hintKeys")) {
        for (auto hintKey : json_["hintKeys"]) {
            hintKeys.push_back((RandomizerHintTextKey)hintKey.get<uint32_t>());
        }
    } else if (json_.contains("hintKey")) {
        hintKeys.push_back((RandomizerHintTextKey)json_["hintKey"].get<uint32_t>());
    }

    if (json_.contains("hintTextsChosen")) {
        for (auto name : json_["hintTextsChosen"]) {
            hintTextsChosen.push_back(name.get<uint8_t>());
        }
    } else if (json_.contains("hintTextChosen")) {
        hintTextsChosen.push_back(json_["hintTextChosen"].get<uint8_t>());
    }

    if (json_.contains("num")) {
        num = json_["num"].get<int>();
    }

#ifdef RSBS_SINGLE_EXECUTABLE
    // RedShipBlueShip (#1435): whether RA_LINKS_POCKET reads "your pocket" is the
    // static hint's own (staticHintInfoMap, which CreateStaticHintFromData builds it
    // from), not the document's, which never carried it. Without this a save or a
    // spoiler read back here says "Link's Pocket" where the live hint said "your
    // pocket" (a boss door's key that Link starts with).
    if (StaticData::staticHintInfoMap.contains(ownKey)) {
        yourPocket = StaticData::staticHintInfoMap[ownKey].yourPocket;
    }
#endif

    FillGapsInData();
    SetLocationsAsHinted();
}

void Hint::FillGapsInData() {
    auto ctx = Rando::Context::GetInstance();
    if (locations.size() == 0 && StaticData::staticHintInfoMap.contains(ownKey)) {
        locations = StaticData::staticHintInfoMap[ownKey].targetChecks;
    }
    bool fillAreas = areas.size() == 0;
    bool fillItems = items.size() == 0;
    for (uint8_t c = 0; c < locations.size(); c++) {
        // if area matters for the hint, it should be specified and not left to this
        if (fillAreas) {
            areas.push_back(ctx->GetItemLocation(locations[c])->GetFirstArea());
        }
        if (fillItems) {
            items.push_back(ctx->GetItemLocation(locations[c])->GetPlacedRandomizerGet());
        }
    }
}

void Hint::SetLocationsAsHinted() const {
    auto ctx = Rando::Context::GetInstance();
    for (uint8_t count = 0; count < locations.size(); count++) {
        ctx->GetItemLocation(locations[count])->AddHintedBy(ownKey);
    }
}

uint8_t GetRandomHintTextEntry(const HintText hintText) {
    auto ctx = Rando::Context::GetInstance();
    uint8_t size = 0;
    if (ctx->GetOption(RSK_HINT_CLARITY).Is(RO_HINT_CLARITY_AMBIGUOUS)) {
        size = hintText.GetAmbiguousSize();
    } else if (ctx->GetOption(RSK_HINT_CLARITY).Is(RO_HINT_CLARITY_OBSCURE)) {
        size = hintText.GetObscureSize();
    }
    if (size > 0) {
        return Random(0, size);
    }
    return 0;
}

void Hint::NamesChosen() {
    auto ctx = Rando::Context::GetInstance();
    std::vector<uint8_t> namesTemp = {};
    bool saveNames = false;
    size_t numMessages = GetNumberOfMessages();
    for (size_t c = 0; c < numMessages; c++) {
        uint8_t selection = GetRandomHintTextEntry(GetHintText(c));
        if (selection > 0) {
            saveNames = true;
        }
        namesTemp.push_back(selection);
    }
    if (saveNames) {
        hintTextsChosen = namesTemp;
    }

    if (hintType == HINT_TYPE_ITEM || hintType == HINT_TYPE_ITEM_AREA) {
        namesTemp.clear();
        saveNames = false;

        for (size_t c = 0; c < locations.size(); c++) {
            uint8_t selection = GetRandomHintTextEntry(GetItemHintText(c));
            if (selection > 0) {
                saveNames = true;
            }
            namesTemp.push_back(selection);
        }
        if (saveNames) {
            itemNamesChosen = namesTemp;
        }
    }

    if (hintType == HINT_TYPE_FOOLISH || hintType == HINT_TYPE_ITEM_AREA || hintType == HINT_TYPE_WOTH ||
        hintType == HINT_TYPE_ALTAR_CHILD || hintType == HINT_TYPE_ALTAR_ADULT) {
        namesTemp.clear();
        saveNames = false;

        for (uint8_t c = 0; c < areas.size(); c++) {
            uint8_t selection = GetRandomHintTextEntry(GetAreaHintText(c));
            if (selection > 0) {
                saveNames = true;
            }
            namesTemp.push_back(selection);
        }
        if (saveNames) {
            areaNamesChosen = namesTemp;
        }
    }
}

size_t Hint::GetNumberOfMessages() const {
    size_t numMessages = std::max(messages.size(), hintKeys.size());
    if (StaticData::staticHintInfoMap.contains(ownKey)) {
        numMessages = std::max(StaticData::staticHintInfoMap[ownKey].hintKeys.size(), numMessages);
    }
    return std::max(numMessages, (size_t)1);
}

const std::vector<std::string> Hint::GetAllMessageStrings(MessageFormat format) const {
    std::vector<std::string> hintMessages = {};
    size_t numMessages = GetNumberOfMessages();
    for (size_t c = 0; c < numMessages; c++) {
        hintMessages.push_back(GetHintMessage(format, c).GetForCurrentLanguage(format));
    }
    return hintMessages;
}

const HintText Hint::GetHintText(size_t id) const {
    auto ctx = Rando::Context::GetInstance();
    if (hintKeys.size() > id) {
        return StaticData::hintTextTable[hintKeys[id]];
    }
    // If a static hint, load default from staticHintInfoMap
    if (StaticData::staticHintInfoMap.contains(ownKey) && StaticData::staticHintInfoMap[ownKey].hintKeys.size() > id) {
        return StaticData::hintTextTable[StaticData::staticHintInfoMap[ownKey].hintKeys[id]];
    }

    switch (hintType) {
        case HINT_TYPE_HINT_KEY:
            return StaticData::hintTextTable[0];
        case HINT_TYPE_TRIAL:
            if (ctx->GetTrial(trials[0])->IsRequired()) {
                return StaticData::hintTextTable[RHT_TRIAL_ON];
            } else {
                return StaticData::hintTextTable[RHT_TRIAL_OFF];
            }
        case HINT_TYPE_WOTH:
            return StaticData::hintTextTable[RHT_WAY_OF_THE_HERO];
        case HINT_TYPE_FOOLISH:
            return StaticData::hintTextTable[RHT_FOOLISH];
        case HINT_TYPE_ITEM:
            if (locations.size() > 0) {
                return *StaticData::GetLocation(locations[0])->GetHint();
            } else {
                return CustomMessage("ERROR: ITEM HINT WITH NO LOCATIONS OR HINT KEY");
            }
        case HINT_TYPE_ITEM_AREA:
            if (locations.size() > 0) {
                if (StaticData::GetLocation(locations[0])->IsDungeon()) {
                    return StaticData::hintTextTable[RHT_HOARDS];
                } else {
                    return StaticData::hintTextTable[RHT_CAN_BE_FOUND_AT];
                }
            } else {
                return CustomMessage("ERROR: ITEM AREA HINT WITH NO LOCATION"); // RANDOTODO get isDungeon from area?
            }
        default:
            return CustomMessage("ERROR: NO HINTKEY PROVIDED AND HINT TYPE HAS NO DEFAULT");
    }
}

const CustomMessage Hint::GetHintMessage(MessageFormat format, size_t id) const {
    auto ctx = Rando::Context::GetInstance();
    CustomMessage hintText = CustomMessage("");

    size_t chosenMessage = 0;
    if (hintTextsChosen.size() > id) {
        chosenMessage = id;
    }

    if (hintType == HINT_TYPE_MESSAGE) {
        if (id < messages.size()) {
            hintText = messages[id];
        }
    } else if (hintType == HINT_TYPE_ALTAR_CHILD) {
        if (ctx->GetOption(RSK_TOT_ALTAR_HINT)) {
            hintText = StaticData::hintTextTable[RHT_CHILD_ALTAR_STONES].GetHintMessage();
        } else {
            hintText.SetTextBoxType(TEXTBOX_TYPE_BLUE);
        }
        if (ctx->GetOption(RSK_DOOR_OF_TIME).Is(RO_DOOROFTIME_OPEN)) {
            hintText += CustomMessage(StaticData::hintTextTable[RHT_CHILD_ALTAR_TEXT_END_DOTOPEN].GetHintMessage());
        } else if (ctx->GetOption(RSK_DOOR_OF_TIME).Is(RO_DOOROFTIME_SONGONLY)) {
            hintText += CustomMessage(StaticData::hintTextTable[RHT_CHILD_ALTAR_TEXT_END_DOTSONGONLY].GetHintMessage());
        } else {
            hintText += CustomMessage(StaticData::hintTextTable[RHT_CHILD_ALTAR_TEXT_END_DOTCLOSED].GetHintMessage());
        }
    } else if (hintType == HINT_TYPE_ALTAR_ADULT) {
        if (ctx->GetOption(RSK_TOT_ALTAR_HINT)) {
            hintText = StaticData::hintTextTable[RHT_ADULT_ALTAR_MEDALLIONS].GetHintMessage();
        } else {
            hintText.SetTextBoxType(TEXTBOX_TYPE_BLUE);
        }
        hintText += GetBridgeReqsText() + GetGanonBossKeyText() + GetWinconText() +
                    StaticData::hintTextTable[RHT_ADULT_ALTAR_TEXT_END].GetHintMessage();
    } else {
        hintText = GetHintText(id).GetHintMessage(chosenMessage);
    }

    std::vector<CustomMessage> toInsert = {};

    switch (hintType) {
        case HINT_TYPE_ITEM: {
            // if we write items
            for (uint8_t b = 0; b < locations.size(); b++) {
                toInsert.push_back(GetItemName(b));
            }
            break;
        }
        case HINT_TYPE_TRIAL: {
            // If we write trials
            for (uint8_t b = 0; b < trials.size(); b++) {
                toInsert.push_back(ctx->GetTrial(trials[b])->GetName());
            }
            break;
        }
        case HINT_TYPE_ITEM_AREA: {
            // If we write items and areas
            for (uint8_t b = 0; b < items.size(); b++) {
                toInsert.push_back(GetItemName(b));
                toInsert.push_back(GetAreaName(b));
            }
            break;
        }
        case HINT_TYPE_ALTAR_CHILD:
        case HINT_TYPE_ALTAR_ADULT:
        case HINT_TYPE_AREA:
        case HINT_TYPE_WOTH:
        case HINT_TYPE_FOOLISH: {
            // If we write areas
            for (uint8_t b = 0; b < areas.size(); b++) {
                toInsert.push_back(GetAreaName(b));
            }
            break;
        }
        default:
            break;
    }

    hintText.InsertNames(toInsert);
    hintText.SetSingularPlural();

    if (num != 0) {
        hintText.InsertNumber(num);
    }

    if (format == MF_FORMATTED) {
        hintText.Format();
    } else if (format == MF_AUTO_FORMAT) {
        hintText.AutoFormat();
    } else if (format == MF_CLEAN) {
        hintText.Clean();
    }

    return hintText;
}

oJson Hint::toJSON() {
    auto ctx = Rando::Context::GetInstance();
    nlohmann::ordered_json log = {};
    if (enabled) {
        log["type"] = StaticData::hintTypeNames[hintType].GetForCurrentLanguage(MF_CLEAN);

        std::vector<std::string> hintMessages = GetAllMessageStrings(MF_CLEAN);
        if (hintMessages.size() == 1) {
            log["message"] = hintMessages[0];
        } else if (hintMessages.size() > 1) {
            log["messages"] = hintMessages;
        }

        if (distribution != "") {
            log["distribution"] = distribution;
        }

        if (hintType != HINT_TYPE_FOOLISH) {
            if (!(StaticData::staticHintInfoMap.contains(ownKey) &&
                  StaticData::staticHintInfoMap[ownKey].targetChecks.size() > 0)) {
                if (locations.size() == 1) {
                    log["location"] = StaticData::GetLocation(locations[0])
                                          ->GetName(); // RANDOTODO change to CustomMessage when VB is done;
                } else if (locations.size() > 1) {
                    // If we have defaults, no need to write more
                    std::vector<std::string> locStrings = {};
                    for (size_t c = 0; c < locations.size(); c++) {
                        locStrings.push_back(StaticData::GetLocation(locations[c])
                                                 ->GetName()); // RANDOTODO change to CustomMessage when VB is done
                    }
                    log["locations"] = locStrings;
                }
            }

            if (!(StaticData::staticHintInfoMap.contains(ownKey) &&
                  StaticData::staticHintInfoMap[ownKey].targetItems.size() > 0)) {
                if (items.size() == 1) {
#ifdef RSBS_SINGLE_EXECUTABLE
                    log["item"] = SpoilerItemName(locations, items, 0);
#else
                    log["item"] = StaticData::GetItemTable()[items[0]]
                                      .GetName()
                                      .GetEnglish(); // RANDOTODO change to CustomMessage;
#endif
                } else if (items.size() > 1) {
                    std::vector<std::string> itemStrings = {};
                    for (size_t c = 0; c < items.size(); c++) {
#ifdef RSBS_SINGLE_EXECUTABLE
                        itemStrings.push_back(SpoilerItemName(locations, items, c));
#else
                        itemStrings.push_back(StaticData::GetItemTable()[items[c]]
                                                  .GetName()
                                                  .GetEnglish()); // RANDOTODO change to CustomMessage
#endif
                    }
                    log["items"] = itemStrings;
                }
            }

            if (itemNamesChosen.size() == 1) {
                log["itemNameChosen"] = itemNamesChosen[0];
            } else if (itemNamesChosen.size() > 1) {
                std::vector<uint8_t> nameNums = {};
                for (size_t c = 0; c < itemNamesChosen.size(); c++) {
                    nameNums.push_back(itemNamesChosen[c]);
                }
                log["itemNamesChosen"] = nameNums;
            }
        }
        if (areas.size() == 1) {
#ifdef RSBS_SINGLE_EXECUTABLE
            // #1749 (SoH 5a8c6d036): area names are written in English in every language, so a French
            // spoiler never writes the hideout under Gerudo's Fortress's old French name (Context::InitStaticData).
            log["area"] = StaticData::hintTextTable[StaticData::areaNames[areas[0]]].GetClear().GetEnglish(MF_CLEAN);
#else
            log["area"] =
                StaticData::hintTextTable[StaticData::areaNames[areas[0]]].GetClear().GetForCurrentLanguage(MF_CLEAN);
#endif
        } else if (areas.size() > 0 && !(StaticData::staticHintInfoMap.contains(ownKey) &&
                                         StaticData::staticHintInfoMap[ownKey].targetChecks.size() > 0)) {
            // If we got locations from defaults, areas are derived from them and don't need logging
            std::vector<std::string> areaStrings = {};
            for (size_t c = 0; c < areas.size(); c++) {
#ifdef RSBS_SINGLE_EXECUTABLE
                // #1749: in English, as "area" above.
                areaStrings.push_back(
                    StaticData::hintTextTable[StaticData::areaNames[areas[c]]].GetClear().GetEnglish(MF_CLEAN));
#else
                areaStrings.push_back(
                    StaticData::hintTextTable[StaticData::areaNames[areas[c]]].GetClear().GetForCurrentLanguage(
                        MF_CLEAN));
#endif
            }
            log["areas"] = areaStrings;
        }

#ifdef RSBS_SINGLE_EXECUTABLE
        // RedShipBlueShip (#575 H3a): parallel to "areas", by name.
        const std::vector<std::string> foreignAreaNames = GetForeignAreaNames();
        if (!foreignAreaNames.empty()) {
            log["foreignAreas"] = foreignAreaNames;
        }
#endif

        if (areaNamesChosen.size() == 1) {
            log["areaNameChosen"] = areaNamesChosen[0];
        } else if (areaNamesChosen.size() > 1) {
            std::vector<uint8_t> nameNums = {};
            for (size_t c = 0; c < areaNamesChosen.size(); c++) {
                nameNums.push_back(areaNamesChosen[c]);
            }
            log["areaNamesChosen"] = nameNums;
        }

        if (trials.size() == 1) {
            log["trial"] = ctx->GetTrial(trials[0])->GetName().GetForCurrentLanguage(MF_CLEAN);
        } else if (trials.size() > 0) {
            std::vector<std::string> trialStrings = {};
            for (size_t c = 0; c < trials.size(); c++) {
                trialStrings.push_back(ctx->GetTrial(trials[c])->GetName().GetForCurrentLanguage(MF_CLEAN));
            }
            log["trials"] = trialStrings;
        }

        if (hintKeys.size() == 1) {
            log["hintKey"] = hintKeys[0];
        } else if (hintKeys.size() > 1) {
            std::vector<uint32_t> hintKeyNums = {};
            for (size_t c = 0; c < hintKeys.size(); c++) {
                hintKeyNums.push_back(hintKeys[c]);
            }
            log["hintKeys"] = hintKeyNums;
        }

        if (hintTextsChosen.size() == 1) {
            log["hintTextChosen"] = hintTextsChosen[0];
        } else if (hintTextsChosen.size() > 1) {
            std::vector<uint8_t> nameNums = {};
            for (size_t c = 0; c < hintTextsChosen.size(); c++) {
                nameNums.push_back(hintTextsChosen[c]);
            }
            log["hintTextsChosen"] = nameNums;
        }

        if (num != 0) {
            log["num"] = num;
        }
    }
    return log;
}

void Hint::logHint(oJson& jsonData) {
    auto ctx = Rando::Context::GetInstance();
    std::string logMap = "Static Hints";
    bool staticHint = true;
    if (ownKey < RH_GANONDORF_HINT) {
        logMap = "Gossip Stone Hints";
        staticHint = false;
    }
    if (enabled &&
        (!(staticHint && (hintType == HINT_TYPE_ITEM) && ctx->GetOption(RSK_HINT_CLARITY).Is(RO_HINT_CLARITY_CLEAR)))) {
        // skip if not enabled or if a static hint with no possible variance
        jsonData[logMap][Rando::StaticData::hintNames[ownKey].GetForCurrentLanguage(MF_CLEAN)] = toJSON();
    }
}

#ifdef RSBS_SINGLE_EXECUTABLE
Text TrickNameInSentence(ItemOverride& trap) {
    // SoH 404ec05fc (upstream PR 7044): the trap's own article before its trick name. A file made before the article
    // was stored looks it up from the name; a name not in the table (a Plandomizer name typed by hand) stands bare.
    Text article{ "", "", "" };
    if (trap.HasTrickArticle()) {
        article = trap.GetTrickArticle();
    } else {
        GetIceTrapArticle(trap.LooksLike(), trap.GetTrickName(), &article);
    }
    // Raw article slots: an empty one means the name takes none there (GetFrench() would answer the English one).
    const Text& name = trap.GetTrickName();
    return Text{ article.english + name.GetEnglish(), article.french + name.GetFrench(),
                 article.german + name.GetGerman() };
}

HintText PlacedItemHintText(RandomizerCheck rc, RandomizerGet shown) {
    auto ctx = Rando::Context::GetInstance();
    if (shown == RG_ICE_TRAP) {
        // #1950: the disguise, never "Ice Trap". find, not operator[]: a trap with no override names itself.
        const auto trap = ctx->overrides.find(rc);
        if (trap != ctx->overrides.end()) {
            const Item& looks = StaticData::RetrieveItem(trap->second.LooksLike());
            // SoH 404ec05fc: the trick name's own article, not the disguise's ("an Ordon Shield", "One Ruby").
            const CustomMessage clear = CustomMessage(TrickNameInSentence(trap->second));
            const HintText base = looks.GetHintKey() != RHT_NONE ? looks.GetHint() : HintText();
            return base.WithClear(clear);
        }
    }
    const Item& item = StaticData::RetrieveItem(shown);
    // #1560: under its frozen shared rule the Song of Soaring (OoT) is one item of both games, named without its tag
    // at Clear (OoTMM's isItemAmbiguous); its vaguer names are its own.
    if (const char* shared = Combo_SharedItemDisplayName((uint8_t)GAME_OOT, (uint16_t)shown)) {
        const std::string plain(shared);
        const HintText base = item.GetHintKey() != RHT_NONE ? item.GetHint() : HintText();
        return base.WithClear(CustomMessage(item.GetArticle()) + CustomMessage(plain, plain, plain));
    }
    if (item.GetHintKey() == RHT_NONE) {
        // No hint text of its own: its article and name, as every item hint read before #1746.
        return HintText(CustomMessage(item.GetArticle()) + CustomMessage(item.GetName()));
    }
    return item.GetHint();
}
#endif

const HintText Hint::GetItemHintText(uint8_t slot, bool mysterious) const {
    // RANDOTODO make unreliant on locations, or make Hint accept ItemLocation
    auto ctx = Rando::Context::GetInstance();
    RandomizerCheck hintedCheck = locations[slot];
    RandomizerGet targetRG = ctx->GetItemLocation(hintedCheck)->GetPlacedRandomizerGet();
#ifdef RSBS_SINGLE_EXECUTABLE
    // RedShipBlueShip (#575 H3b): a crossing host physically holds a junk cover; the
    // hint names the MM item it yields, in English for every language, as an MM area
    // is named (epic #575, decision 3).
    if (!mysterious) {
        const std::string crossed = CrossedItemHintName(hintedCheck, true);
        if (!crossed.empty()) {
            return HintText(CustomMessage(crossed, crossed, crossed));
        }
    }
#endif
    const Item* shownItem = &ctx->GetItemLocation(hintedCheck)->GetPlacedItem();
#ifdef RSBS_SINGLE_EXECUTABLE
    // #1561: when an uncollected Off vanilla shared song check will now give junk
    // because the player already learned the song (e.g. RH_OOT_HINT targeting
    // RC_SONG_FROM_OCARINA_OF_TIME after learning Song of Time in MM), name the Blue
    // Rupee it will actually give rather than promising the song.
    if (!mysterious && !ctx->GetItemLocation(hintedCheck)->HasObtained() &&
        Combo_SharedSongOffGiveBecomesJunk(GAME_OOT, (uint16_t)targetRG,
                                           (uint32_t)ctx->GetOption(RSK_SHUFFLE_SONGS).Get(), false)) {
        shownItem = &StaticData::RetrieveItem(RG_BLUE_RUPEE);
    }
    // #1746 (SoH ca38dba19, upstream PR 6477): in a world this generator made, an item hint reads the item's hint
    // text, so Hint Clarity governs it as it governs areas. A world a released generator (7 or earlier) made keeps
    // the text below, the one its stones were written with.
    if (Combo_ResidentWorldIsW8DefaultText()) {
        if (mysterious) {
            return StaticData::hintTextTable[RHT_MYSTERIOUS_ITEM];
        }
        return PlacedItemHintText(hintedCheck, shownItem->GetRandomizerGet());
    }
#endif
    CustomMessage msg;
    if (mysterious) {
        return StaticData::hintTextTable[RHT_MYSTERIOUS_ITEM];
    } else if (!ctx->GetOption(RSK_HINT_CLARITY).Is(RO_HINT_CLARITY_AMBIGUOUS) &&
               targetRG == RG_ICE_TRAP) { // RANDOTODO store in item hint instead of item
        msg = CustomMessage({ ctx->overrides[hintedCheck].GetTrickName() });
    } else {
        msg = shownItem->GetName();
#ifdef RSBS_SINGLE_EXECUTABLE
        // #1560: under its frozen shared rule the Song of Soaring (OoT) is one item of
        // both games, named without its tag (OoTMM's isItemAmbiguous); OoT's own items
        // keep their localized names (the helper answers NULL for them).
        const uint16_t shownId = (uint16_t)shownItem->GetRandomizerGet();
        if (const char* shared = Combo_SharedItemDisplayName((uint8_t)GAME_OOT, shownId)) {
            const std::string plain(shared);
            msg = CustomMessage(plain, plain, plain);
        }
#endif
    }
    msg = CustomMessage(shownItem->GetArticle()) + msg;
    return HintText(msg);
}

const HintText Hint::GetAreaHintText(uint8_t slot) const {
#ifdef RSBS_SINGLE_EXECUTABLE
    // RedShipBlueShip (#575 H3a): a Termina slot names the exact MM area, in its
    // English name for every language (epic #575, decision 3).
    if (areas[slot] == RA_TERMINA && slot < foreignAreas.size()) {
        const char* name = ForeignAreaName(foreignAreas[slot]);
        if (name != nullptr) {
            return HintText(CustomMessage(name, name, name));
        }
    }
#endif
    CustomMessage areaText;
    if (yourPocket && areas[slot] == RA_LINKS_POCKET) {
        return StaticData::hintTextTable[RHT_YOUR_POCKET];
    } else {
        return StaticData::hintTextTable[Rando::StaticData::areaNames[areas[slot]]];
    }
}

const CustomMessage Hint::GetItemName(uint8_t slot, bool mysterious) const {
    uint8_t nameNum = 0;
    if (itemNamesChosen.size() > slot) {
        nameNum = itemNamesChosen[slot];
    }
    return GetItemHintText(slot, mysterious).GetHintMessage(nameNum);
}

const CustomMessage Hint::GetAreaName(uint8_t slot) const {
    uint8_t nameNum = 0;
    if (areaNamesChosen.size() > slot) {
        nameNum = areaNamesChosen[slot];
    }
    return GetAreaHintText(slot).GetHintMessage(nameNum);
}

CustomMessage Hint::GetBridgeReqsText() {
    auto ctx = Rando::Context::GetInstance();
    CustomMessage bridgeMessage;

    if (ctx->GetOption(RSK_RAINBOW_BRIDGE).Is(RO_BRIDGE_ALWAYS_OPEN)) {
        return StaticData::hintTextTable[RHT_BRIDGE_OPEN_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_RAINBOW_BRIDGE).Is(RO_BRIDGE_VANILLA)) {
        return StaticData::hintTextTable[RHT_BRIDGE_VANILLA_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_RAINBOW_BRIDGE).Is(RO_BRIDGE_STONES)) {
        bridgeMessage = StaticData::hintTextTable[RHT_BRIDGE_STONES_HINT].GetHintMessage();
        bridgeMessage.InsertNumber(ctx->GetOption(RSK_RAINBOW_BRIDGE_STONE_COUNT).Get());
    } else if (ctx->GetOption(RSK_RAINBOW_BRIDGE).Is(RO_BRIDGE_MEDALLIONS)) {
        bridgeMessage = StaticData::hintTextTable[RHT_BRIDGE_MEDALLIONS_HINT].GetHintMessage();
        bridgeMessage.InsertNumber(ctx->GetOption(RSK_RAINBOW_BRIDGE_MEDALLION_COUNT).Get());
    } else if (ctx->GetOption(RSK_RAINBOW_BRIDGE).Is(RO_BRIDGE_DUNGEON_REWARDS)) {
        bridgeMessage = StaticData::hintTextTable[RHT_BRIDGE_REWARDS_HINT].GetHintMessage();
        bridgeMessage.InsertNumber(ctx->GetOption(RSK_RAINBOW_BRIDGE_REWARD_COUNT).Get());
    } else if (ctx->GetOption(RSK_RAINBOW_BRIDGE).Is(RO_BRIDGE_DUNGEONS)) {
        bridgeMessage = StaticData::hintTextTable[RHT_BRIDGE_DUNGEONS_HINT].GetHintMessage();
        bridgeMessage.InsertNumber(ctx->GetOption(RSK_RAINBOW_BRIDGE_DUNGEON_COUNT).Get());
    } else if (ctx->GetOption(RSK_RAINBOW_BRIDGE).Is(RO_BRIDGE_TOKENS)) {
        bridgeMessage = StaticData::hintTextTable[RHT_BRIDGE_TOKENS_HINT].GetHintMessage();
        bridgeMessage.InsertNumber(ctx->GetOption(RSK_RAINBOW_BRIDGE_TOKEN_COUNT).Get());
    } else if (ctx->GetOption(RSK_RAINBOW_BRIDGE).Is(RO_BRIDGE_GREG)) {
        return StaticData::hintTextTable[RHT_BRIDGE_GREG_HINT].GetHintMessage();
    }
    return bridgeMessage;
}

CustomMessage Hint::GetGanonBossKeyText() {
    auto ctx = Rando::Context::GetInstance();
    CustomMessage ganonBossKeyMessage;

    if (ctx->GetOption(RSK_TRIFORCE_HUNT).IsNot(RO_TRIFORCE_HUNT_OFF)) {
        return StaticData::hintTextTable[RHT_GANON_BK_TRIFORCE_HINT].GetHintMessage();
    }

    if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_STARTWITH)) {
        return StaticData::hintTextTable[RHT_GANON_BK_START_WITH_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_VANILLA)) {
        return StaticData::hintTextTable[RHT_GANON_BK_VANILLA_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_OWN_DUNGEON)) {
        return StaticData::hintTextTable[RHT_GANON_BK_OWN_DUNGEON_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_ANY_DUNGEON)) {
        return StaticData::hintTextTable[RHT_GANON_BK_ANY_DUNGEON_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_OVERWORLD)) {
        return StaticData::hintTextTable[RHT_GANON_BK_OVERWORLD_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_ANYWHERE)) {
        return StaticData::hintTextTable[RHT_GANON_BK_ANYWHERE_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_KAK_TOKENS)) {
        return StaticData::hintTextTable[RHT_GANON_BK_SKULLTULA_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_LACS_VANILLA)) {
        return StaticData::hintTextTable[RHT_LACS_VANILLA_HINT].GetHintMessage();
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_LACS_STONES)) {
        ganonBossKeyMessage = StaticData::hintTextTable[RHT_LACS_STONES_HINT].GetHintMessage();
        ganonBossKeyMessage.InsertNumber(ctx->GetOption(RSK_LACS_STONE_COUNT).Get());
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_LACS_MEDALLIONS)) {
        ganonBossKeyMessage = StaticData::hintTextTable[RHT_LACS_MEDALLIONS_HINT].GetHintMessage();
        ganonBossKeyMessage.InsertNumber(ctx->GetOption(RSK_LACS_MEDALLION_COUNT).Get());
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_LACS_REWARDS)) {
        ganonBossKeyMessage = StaticData::hintTextTable[RHT_LACS_REWARDS_HINT].GetHintMessage();
        ganonBossKeyMessage.InsertNumber(ctx->GetOption(RSK_LACS_REWARD_COUNT).Get());
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_LACS_DUNGEONS)) {
        ganonBossKeyMessage = StaticData::hintTextTable[RHT_LACS_DUNGEONS_HINT].GetHintMessage();
        ganonBossKeyMessage.InsertNumber(ctx->GetOption(RSK_LACS_DUNGEON_COUNT).Get());
    } else if (ctx->GetOption(RSK_GANONS_BOSS_KEY).Is(RO_GANON_BOSS_KEY_LACS_TOKENS)) {
        ganonBossKeyMessage = StaticData::hintTextTable[RHT_LACS_TOKENS_HINT].GetHintMessage();
        ganonBossKeyMessage.InsertNumber(ctx->GetOption(RSK_LACS_TOKEN_COUNT).Get());
    }
    return ganonBossKeyMessage;
}

// SoH #7341, adapted: upstream reads its win-condition setting (RSK_WINCON, which
// this tree does not have). Here the win condition is the paired file's combo goal,
// frozen at creation, so the line follows that record: beat-oot reads upstream's
// "defeat Ganon" line and triforce-hunt its "Triforce Pieces" line with the combo
// requirement. Every other goal, and an unpaired file, adds nothing, so the altar
// reads as it did before.
CustomMessage Hint::GetWinconText() {
    CustomMessage winconMessage;
#ifdef RSBS_SINGLE_EXECUTABLE
    uint16_t required = 0;
    switch (Combo_GoalAltarLine(&required)) {
        case RSBS_GOAL_ALTAR_LINE_DEFEAT_GANON:
            return StaticData::hintTextTable[RHT_WINCON_DEFEAT_GANON_HINT].GetHintMessage();
        case RSBS_GOAL_ALTAR_LINE_TRIFORCE_PIECES:
            winconMessage = StaticData::hintTextTable[RHT_WINCON_TRIFORCE_PIECES_HINT].GetHintMessage();
            // The combo total is at most RSBS_TRIFORCE_COMBO_MAX (255), so is its requirement.
            winconMessage.InsertNumber((uint8_t)required);
            break;
        default:
            break;
    }
#endif
    return winconMessage;
}

void Hint::AddHintedLocation(RandomizerCheck location) {
    locations.push_back(location);
}

std::vector<RandomizerCheck> Hint::GetHintedLocations() const {
    return locations;
}

void Hint::SetHintType(HintType type) {
    hintType = type;
}

HintType Hint::GetHintType() const {
    return hintType;
}

void Hint::AddHintedArea(RandomizerArea area) {
    areas.push_back(area);
}

std::vector<RandomizerArea> Hint::GetHintedAreas() const {
    return areas;
}

void Hint::SetDistribution(std::string distributionName) {
    distribution = distributionName;
}

const std::string& Hint::GetDistribution() const {
    return distribution;
}

bool Hint::IsEnabled() const {
    return enabled;
}

std::vector<RandomizerHintTextKey> Hint::GetHintTextKeys() const {
    return hintKeys;
}

std::vector<RandomizerGet> Hint::GetHintedItems() const {
    return items;
}

std::vector<uint8_t> Hint::GetItemNamesChosen() const {
    return itemNamesChosen;
}

std::vector<uint8_t> Hint::GetHintTextsChosen() const {
    return hintTextsChosen;
}
std::vector<uint8_t> Hint::GetAreaTextsChosen() const {
    return areaNamesChosen;
}

std::vector<TrialKey> Hint::GetHintedTrials() const {
    return trials;
}

int Hint::GetNum() {
    return num;
}

void Hint::ResetVariables() {
    ownKey = RH_NONE;
    num = 0;
    yourPocket = false;
    messages = {};
    hintKeys = {};
    locations = {};
    items = {};
    trials = {};
    hintType = HINT_TYPE_HINT_KEY;
    areas = {};
    distribution = "";
    enabled = false;
    itemNamesChosen = {};
    hintTextsChosen = {};
    areaNamesChosen = {};
    unknownName = false; // RSBS (#1731)
#ifdef RSBS_SINGLE_EXECUTABLE
    foreignAreas = {};
#endif
}

#ifdef RSBS_SINGLE_EXECUTABLE
void Hint::SetForeignAreas(std::vector<uint8_t> foreignAreas_) {
    foreignAreas = std::move(foreignAreas_);
}

std::vector<uint8_t> Hint::GetForeignAreas() const {
    return foreignAreas;
}

std::vector<std::string> Hint::GetForeignAreaNames() const {
    bool any = false;
    for (const uint8_t area : foreignAreas) {
        any = any || ForeignAreaName(area) != nullptr;
    }
    std::vector<std::string> names = {};
    if (!any) {
        return names;
    }
    for (const uint8_t area : foreignAreas) {
        const char* name = ForeignAreaName(area);
        names.push_back(name != nullptr ? name : Combo_Area_Name(ComboArea{ (uint8_t)GAME_MM, COMBO_AREA_NONE }));
    }
    return names;
}
#endif

} // namespace Rando
