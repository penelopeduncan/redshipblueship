#pragma once
#include "../SeedContext.h"

#include <vector>
#include <array>

struct PriceSettingsStruct {
    RandomizerSettingKey main;
    RandomizerSettingKey fixedPrice;
    RandomizerSettingKey range1;
    RandomizerSettingKey range2;
    RandomizerSettingKey noWallet;
    RandomizerSettingKey childWallet;
    RandomizerSettingKey adultWallet;
    RandomizerSettingKey giantWallet;
    RandomizerSettingKey tycoonWallet;
    RandomizerSettingKey affordable;

    PriceSettingsStruct(RandomizerSettingKey _main, RandomizerSettingKey _fixedPrice, RandomizerSettingKey _range1,
                        RandomizerSettingKey _range2, RandomizerSettingKey _noWallet, RandomizerSettingKey _childWallet,
                        RandomizerSettingKey _adultWallet, RandomizerSettingKey _giantWallet,
                        RandomizerSettingKey _tycoonWallet, RandomizerSettingKey _affordable);
};

extern void PlaceVanillaShopItems();
extern std::vector<RandomizerGet> GetMinVanillaShopItems(int total_replaced);
extern uint16_t GetRandomPrice(Rando::Location* loc, PriceSettingsStruct priceSettings);
extern uint16_t GetCheapBalancedPrice();
extern int GetShopsanityReplaceAmount();
namespace Rando {
namespace Traps {
/// @brief A fake item name for an ice trap, with the article to use when it appears in a sentence (SoH 404ec05fc).
/// An empty article slot means the name takes none in that language: read the slots raw, never through GetFrench()
/// or GetGerman(), which answer English for an empty slot.
struct TrickName {
    Text name;
    Text article;
};
} // namespace Traps
} // namespace Rando

extern Rando::Traps::TrickName GetIceTrapName(uint16_t id);
// RSBS: the table's names for a trap looking like `id` (no draw; empty when it has none).
extern const std::vector<Rando::Traps::TrickName>& GetIceTrapNames(uint16_t id);
// RSBS: the article of a stored trick name with no stored article, looked up in the table; false when not found.
extern bool GetIceTrapArticle(uint16_t id, const Text& name, Text* article);
