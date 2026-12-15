#pragma once

#include "soh/Enhancements/custom-message/text.h"
#include "3drando/hints.hpp"
#include "../custom-message/CustomMessageManager.h"
#include "randomizerTypes.h"
#include <vector>
#include "nlohmann/json.hpp"
using oJson = nlohmann::ordered_json;

namespace Rando {
#ifdef RSBS_SINGLE_EXECUTABLE
/**
 * #1746 (SoH ca38dba19, upstream PR 6477, Hint Clarity for item hints): the hint text naming item `shown` placed at
 * check `rc` in a world this generator made (Combo_ResidentWorldIsW8DefaultText): the item's own hint text, with its
 * ambiguous and obscure names; an ice trap as the item it looks like (#1950), its trick name at Clear after the trick
 * name's own article (TrickNameInSentence, SoH 404ec05fc); a shared item under its plain name at Clear (#1560); an item
 * with no hint text (RHT_NONE) as its article and name, as before. Item hints, merchants and the Skulltula house read
 * it.
 */
HintText PlacedItemHintText(RandomizerCheck rc, RandomizerGet shown);

class ItemOverride;
/**
 * SoH 404ec05fc (upstream PR 7044): ice trap `trap`'s trick name as a sentence names it, after its own article (the
 * stored one, else the one the trick name table gives its name, else none), in English, French and German.
 */
Text TrickNameInSentence(ItemOverride& trap);
#endif

class Hint {
  public:
    Hint();
    Hint(RandomizerHint ownKey_, HintType hintType_, std::string distributionName_,
         std::vector<RandomizerHintTextKey> hintKeys_, std::vector<RandomizerCheck> locations_,
         std::vector<RandomizerArea> areas_ = {}, std::vector<TrialKey> trials_ = {});
    Hint(RandomizerHint ownKey_, HintType hintType_, std::vector<RandomizerHintTextKey> hintKeys_,
         std::vector<RandomizerCheck> locations_ = {}, std::vector<RandomizerArea> areas_ = {},
         std::vector<TrialKey> trials_ = {}, bool yourPocket_ = false, int num_ = 0);
    Hint(RandomizerHint ownKey_, std::vector<CustomMessage> messages_);
    Hint(RandomizerHint ownKey_, nlohmann::json json_);
    void FillGapsInData();
    void SetLocationsAsHinted() const;
    void NamesChosen();
    size_t GetNumberOfMessages() const;
    const std::vector<std::string> GetAllMessageStrings(MessageFormat format = MF_AUTO_FORMAT) const;
    const CustomMessage GetHintMessage(MessageFormat format = MF_AUTO_FORMAT, size_t id = 0) const;
    const HintText GetHintText(size_t id = 0) const;
    oJson toJSON();
    void logHint(oJson& jsonData);
    const HintText GetItemHintText(uint8_t slot, bool mysterious = false) const;
    const HintText GetAreaHintText(uint8_t slot) const;
    const CustomMessage GetItemName(uint8_t slot, bool mysterious = false) const;
    const CustomMessage GetAreaName(uint8_t slot) const;
    static CustomMessage GetBridgeReqsText();
    static CustomMessage GetGanonBossKeyText();
    static CustomMessage GetWinconText();
    void AddHintedLocation(RandomizerCheck location);
    std::vector<RandomizerCheck> GetHintedLocations() const;
    void SetHintType(HintType type);
    HintType GetHintType() const;
    void AddHintedArea(RandomizerArea area);
    std::vector<RandomizerArea> GetHintedAreas() const;
    void SetDistribution(std::string distribution);
    const std::string& GetDistribution() const;
    bool IsEnabled() const;
    std::vector<RandomizerHintTextKey> GetHintTextKeys() const;
    std::vector<RandomizerGet> GetHintedItems() const;
    std::vector<uint8_t> GetItemNamesChosen() const;
    std::vector<uint8_t> GetHintTextsChosen() const;
    std::vector<uint8_t> GetAreaTextsChosen() const;
    std::vector<TrialKey> GetHintedTrials() const;
    int GetNum();
    void ResetVariables();
    // RSBS (#1731): true when Hint(key, json) met a type, location, area or trial name this build does not know and
    // loaded the hint disabled.
    bool HasUnknownName() const;
#ifdef RSBS_SINGLE_EXECUTABLE
    // RedShipBlueShip (#575 H3a): the Majora's Mask area a slot names. Parallel to
    // `areas`: an MM area of src/common's shared vocabulary (combo_area.h) for a
    // slot whose area is RA_TERMINA, else 0. Empty when no slot names Termina.
    void SetForeignAreas(std::vector<uint8_t> foreignAreas_);
    std::vector<uint8_t> GetForeignAreas() const;
    // Each slot's MM area by its shared-vocabulary name, as the spoiler and the save
    // write it; empty when no slot names one.
    std::vector<std::string> GetForeignAreaNames() const;
#endif

  private:
    void MarkUnknownName(const char* field, const nlohmann::json& name);
    bool unknownName = false;
    RandomizerHint ownKey = RH_NONE;
    HintType hintType = HINT_TYPE_HINT_KEY;
    std::string distribution = "";
    std::vector<RandomizerHintTextKey> hintKeys = {};
    std::vector<RandomizerCheck> locations = {};
    std::vector<RandomizerArea> areas = {};
    std::vector<TrialKey> trials = {};
    bool yourPocket = false;
    int num = 0;
    std::vector<CustomMessage> messages = {};
    std::vector<RandomizerGet> items = {};
    bool enabled = false;
    std::vector<uint8_t> itemNamesChosen = {};
    std::vector<uint8_t> hintTextsChosen = {};
    std::vector<uint8_t> areaNamesChosen = {};
#ifdef RSBS_SINGLE_EXECUTABLE
    std::vector<uint8_t> foreignAreas = {};
#endif
};
} // namespace Rando