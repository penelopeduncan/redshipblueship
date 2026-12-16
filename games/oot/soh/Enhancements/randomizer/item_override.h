#pragma once

#include "randomizerTypes.h"
#include "soh/Enhancements/custom-message/text.h"

namespace Rando {
/// @brief Class representing overrides of individual items. Used for trick names and models for ice traps.
class ItemOverride {
  public:
    ItemOverride();
    ItemOverride(RandomizerCheck location, RandomizerGet looksLike);
    RandomizerCheck GetLocation() const;
    void SetLocation(RandomizerCheck location);
    RandomizerGet LooksLike() const;
    RandomizerGet& RefLooksLike();
    Text& GetTrickName();
    void SetTrickName(Text trickName);
    Text& GetTrickArticle();
    void SetTrickArticle(Text trickArticle);
    // RSBS: whether an article was set (generation, or a file that stored one). A trap loaded from a file made before
    // SoH 404ec05fc has none, and its article is looked up from its name (GetIceTrapArticle) when it is read.
    bool HasTrickArticle() const;

  private:
    RandomizerCheck mLocation;
    RandomizerGet mLooksLike;
    Text mTrickName;
    Text mTrickArticle;
    bool mHasTrickArticle = false;
};
} // namespace Rando