#pragma once

#include "SeedContext.h"
#include "option.h"
#include "randomizerTypes.h"
#include "3drando/spoiler_log.hpp"

#include <array>
#include <set>
#include <unordered_map>
#include <nlohmann/json.hpp>

namespace Rando {
class Settings {
  public:
    Settings();

    /**
     * @brief Hides or Unhides the price UI of Shopsanity based on settings.
     */
    void HandleShopsanityPriceUI();
    // [RSBS] SoH 92a1d260d: Link's Pocket Reward Type's shown/enabled state, one rule for both callbacks.
    void HandleLinksPocketRewardUI();
    // [RSBS] Whether Link's Pocket Reward Type can change a world: RandomizeDungeonRewards (3drando/fill.cpp) reads
    // it only under End of Dungeons, or with Link's Pocket on Dungeon Reward outside Vanilla. The menu shows the row
    // and the settings fold folds it only then.
    static bool LinksPocketRewardActs(uint8_t dungeonRewards, uint8_t linksPocket);

    /**
     * @brief Hides or Unhides the UI of Mixed Entrance Pools
     */
    void HandleMixedEntrancePoolsUI();

    /**
     * @brief Hides or Unhides the UI of the keyring options, and updates the max keyring count.
     */
    void HandleKeyringUI();

    /**
     * @brief UI Callback for handling UI state of Starting Age shuffle.
     */
    void HandleStartingAgeUI();

    /**
     * @brief Creates the `Option` and `OptionGroup` objects. This happens after construction because certain
     * other events in the codebase need to happen before all of the `Option`s can be created.
     * Idempotent: repeat calls are no-ops (mTricksByArea and friends would otherwise accumulate duplicates).
     */
    void CreateOptions();

    /**
     * @brief Populates the map used to translate strings into RandomiserSettingKeys
     *
     * @return std::unordered_map<std::string, RandomizerSettingKey>
     */

    std::unordered_map<std::string, RandomizerSettingKey> PopulateOptionNameToEnum();

    /**
     * @brief Get a reference to the `Option` corresponding to the provided RandomizerSettingKey.
     *
     * @param key
     * @return Option&
     */
    Option& GetOption(RandomizerSettingKey key);

    /**
     * @brief Get a reference to the `Option` corresponding to the provided RandomizerTrick key.
     *
     * @param key
     * @return Option&
     */
    TrickSetting& GetTrickSetting(RandomizerTrick key);

#ifdef RSBS_SINGLE_EXECUTABLE
    /**
     * @brief RSBS (#1749, upstream 4cae79fd8): read a stored enabled-tricks list (gRandoSettings.EnabledTricks).
     * Each comma field is a trick's name tag (registered by CreateOptions) or a frozen legacy number (the
     * StaticData::trickToEnum entries "0".."273", which every build through v0.5.3-alpha wrote). An empty field is
     * skipped silently; anything else that names no trick is skipped and counted in *dropped. Static: it reads only
     * StaticData::trickToEnum, so the number path works before CreateOptions has run.
     *
     * @param raw the stored list (null or empty gives the empty set)
     * @param dropped receives the number of skipped non-empty fields (may be null)
     */
    static std::set<RandomizerTrick> ParseEnabledTricks(const char* raw, int* dropped);

    /**
     * @brief RSBS (#1749): write an enabled-tricks set the way ParseEnabledTricks reads it back: a trick with a name
     * tag as its tag, a trick without one (hidden, no OPT_TRICK) as its frozen legacy number, and a value that has
     * neither (slot 4) not at all. Fields are joined with "," in set order, with no trailing comma.
     */
    std::string FormatEnabledTricks(const std::set<RandomizerTrick>& tricks) const;
#endif

    /**
     * @brief Get the RandomizerTrick corresponding to the provided name.
     *
     * @param name
     * @return int RandomizerTrick index or -1 if not found
     */
    int GetRandomizerTrickByName(const std::string& name);

    /**
     * @brief Returns a reference to the entire array of options.
     *
     * @return const std::array<Option, RSK_MAX>&
     */
    const std::array<Option, RSK_MAX>& GetAllOptions() const;

    /**
     * @brief Get a list of Location Exclude `Option`s for the given
     * RandomizerCheckArea
     *
     * @param group
     * @return std::vector<Option*>&
     */
    std::vector<Option*>& GetExcludeOptionsForArea(RandomizerCheckArea area);

    /**
     * @brief Get a reference to all of the Exclude Location `Option` lists.
     *
     * @return const std::vector<std::vector<Option*>>&
     */
    const std::vector<std::vector<Option*>>& GetExcludeLocationsOptions() const;

#ifdef RSBS_SINGLE_EXECUTABLE
    /**
     * @brief Fills each area's Exclude Location `Option` list from the static location table: one option per
     * distinct name, for every check that can hold an item. Idempotent.
     *
     * #702: the one place these lists are filled. `CreateOptions()` calls it before it builds the
     * `RSG_EXCLUDES_*` groups (which COPY these lists), so the groups — and the settings string
     * `Playthrough_Init` folds them into — no longer depend on whether `Context::AddExcludedOptions()`
     * happened to run first. With `oot.o2r` mounted the SoH menu reaches `CreateOptions()` before
     * `InitOTRImpl` reaches `AddExcludedOptions()`; without it the order is reversed.
     */
    void PopulateExcludeLocationsOptions();
#endif

    /**
     * @brief Get the list of `OptionGroup`s.
     *
     * @return const std::array<OptionGroup, RSG_MAX>&
     */
    const std::array<OptionGroup, RSG_MAX>& GetOptionGroups();

    /**
     * @brief Get the `OptionGroup` corresponding to the provided RandomizerSettingGroupKey
     *
     * @param key
     * @return const OptionGroup&
     */
    const OptionGroup& GetOptionGroup(RandomizerSettingGroupKey key);

    /**
     * @brief Runs the Callback on every option, to ensure they are all
     * hidden/unhidden and/or disabled/enabled properly after applying a
     * preset or dropping a file.
     */
    void UpdateAllOptions();

    /**
     * @brief Parse Options from a JSON file.
     *
     * @param spoilerFileJson
     */
    void ParseJson(const nlohmann::json& spoilerFileJson);

    /**
     * @brief RSBS (#1730): turn on the tricks a spoiler log's "enabledTricks" array names.
     * A name this build does not know is skipped and is not added to the name table.
     *
     * @param enabledTricksJson the array of trick display names (null or empty turns nothing on)
     */
    void ParseEnabledTricksJson(const nlohmann::json& enabledTricksJson);

    /**
     * @brief RSBS (#1731): exclude the checks a spoiler log's "excludedLocations" array names.
     * A name this build does not know (or a value that is not a string) is not added to the name table: it throws
     * std::runtime_error, which fails the spoiler load (Context::ParseSpoiler's catch).
     *
     * @param jsonExcludedLocations the array of location names (null or empty excludes nothing)
     */
    void ParseExcludedLocationsJson(const nlohmann::json& jsonExcludedLocations);
    std::map<RandomizerArea, std::vector<RandomizerTrick>> mTricksByArea = {};

    /**
     * @brief Assigns a Rando::Context instance to this settings instance
     * with which to later instantiate and access OptionValues.
     *
     * @param ctx
     */
    void AssignContext(std::shared_ptr<Context> ctx);
    void ClearContext();

    /**
     * @brief Sets all the currently selected MenuIndexes to the currently assigned Rando::Context.
     */
    void SetAllToContext();

    static std::shared_ptr<Settings> GetInstance();

  private:
    /**
     * @brief Create the list of description strings for `Option`s.
     */
    void CreateOptionDescriptions();
    static std::shared_ptr<Settings> mInstance;
    std::shared_ptr<Context> mContext = nullptr;
    std::array<Option, RSK_MAX> mOptions = {};
    std::array<std::string, RSK_MAX> mOptionDescriptions = {};
    std::array<OptionGroup, RSG_MAX> mOptionGroups = {};
    std::array<TrickSetting, RT_MAX> mTrickSettings = {};
    std::vector<std::vector<Option*>> mExcludeLocationsOptionsAreas = {};
    std::unordered_map<std::string, RandomizerTrick> mTrickNameToEnum;
    bool mOptionsCreated = false;
};
} // namespace Rando
