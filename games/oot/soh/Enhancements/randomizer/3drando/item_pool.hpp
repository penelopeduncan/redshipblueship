#pragma once

#include <cstddef>
#include <vector>
#include <stdint.h>
#include "../randomizerTypes.h"

class ItemLocation;

void AddItemToPool(std::vector<RandomizerGet>& pool, const RandomizerGet item, size_t count = 1);
RandomizerGet GetJunkItem();
void GenerateItemPool();
// [RSBS #1736] upstream PR 6949's junk list for the current settings (GenerateItemPool calls it).
void BuildJunkPoolItems();
// [RSBS #1736] Is `item` a Bombchus pack that is only filler in this world (any Bombchu Bag setting but None)?
bool BombchuRefillIsJunk(RandomizerGet item);

extern std::vector<RandomizerGet> itemPool;
extern std::vector<RandomizerGet> JunkPoolItems;
