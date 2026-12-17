#pragma once

#include "libultraship/libultraship.h"

namespace SOH {
class ConfigVersion1Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion1Updater();
    void Update(Ship::Config* conf);
};

class ConfigVersion2Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion2Updater();
    void Update(Ship::Config* conf);
};

class ConfigVersion3Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion3Updater();
    void Update(Ship::Config* conf);
};

class ConfigVersion4Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion4Updater();
    void Update(Ship::Config* conf);
};

class ConfigVersion5Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion5Updater();
    void Update(Ship::Config* conf);
};

class ConfigVersion6Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion6Updater();
    void Update(Ship::Config* conf);
};

/**
 * RSBS version 7 — cross-game key convergence (ADR 0003 §5.1, §6.2-6.3).
 *
 * Moves MM onto OoT's spelling for settings both games mean identically, so a
 * volume slider or a tunic colour set in one game is the same setting in the
 * other. Zero-loss: every row copies before it clears, and a row whose legacy
 * key is absent is a no-op.
 */
class ConfigVersion7Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion7Updater();
    void Update(Ship::Config* conf);
};

/**
 * RSBS version 8 — the inventory §5.3 convergence remainder (#462).
 *
 * 23 more MM keys move onto OoT's spelling (groups A-D of the enhancement
 * classification: category-prefix strips, wording drift, the cutscene-skip
 * family, and free-look). All are PURE renames — each was verified to agree on
 * type, units, range and default on both sides before landing here, so unlike
 * version 7's audio family none needs a value transform. Same conflict rule
 * (OoT's value wins) via version8Migrations' RenameIfAbsent rows; zero-loss and
 * non-oscillating for the same reasons as version 7.
 */
class ConfigVersion8Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion8Updater();
    void Update(Ship::Config* conf);
};

/**
 * RSBS version 9 — the #966 key-name gaps (#1027-#1036, #1038).
 *
 * Eleven more MM keys move onto the spelling SoH's menu writes. All PURE
 * renames (type and range verified on both sides), same conflict rule (OoT's
 * value wins) via version9Migrations' RenameIfAbsent rows.
 */
class ConfigVersion9Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion9Updater();
    void Update(Ship::Config* conf);
};

/**
 * RSBS version 10 — #1272 item 5: MM's first-person auto-centering key moves onto SoH's
 * gSettings.DisableFirstPersonAutoCenterView. A pure rename, same conflict rule (OoT's value wins), via
 * version10Migrations' RenameIfAbsent row.
 */
class ConfigVersion10Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion10Updater();
    void Update(Ship::Config* conf);
};

/**
 * RSBS version 11 — #1404 (SoH #6938): the randomizer's Skip Child Zelda and Kakariko Gate settings left the
 * menus. A stored Skip Child Zelda becomes Start with Zelda's Letter + Shuffle Weird Egg "Skip Waking Talon";
 * both legacy keys are then cleared, as upstream's version 7 updater does.
 */
class ConfigVersion11Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion11Updater();
    void Update(Ship::Config* conf);
};

/**
 * RSBS version 12 — #1907 (upstream PR 7093): the File Select More Info and Passage of Time keys move
 * under gEnhancements.FileSelect.*.
 */
class ConfigVersion12Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion12Updater();
    void Update(Ship::Config* conf);
};

/**
 * RSBS version 13 — SoH d923dd3a4 (upstream PR 7514; upstream's ConfigVersion 8): Sleeping Waterfall becomes
 * Sleepless Waterfall, for the randomizer setting and the time saver, rename-if-absent.
 */
class ConfigVersion13Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion13Updater();
    void Update(Ship::Config* conf);
};

/**
 * RSBS version 14 — 2Ship upstream PR 1933 (#1755): Majora's Mask's Persistent Bunny Hood state moved into the file,
 * so its process-wide key gEnhancements.Masks.PersistentBunnyHood.State is cleared.
 */
class ConfigVersion14Updater final : public Ship::ConfigVersionUpdater {
  public:
    ConfigVersion14Updater();
    void Update(Ship::Config* conf);
};

/**
 * @brief The ADR 0003 §6.3 conflict rule, as a pure predicate.
 *
 * A config can legitimately hold BOTH spellings of a converged setting: the
 * OoT one written by OoT's live menu, and the MM one hand-edited or imported
 * from a 2Ship preset. They can disagree. CVarCopy overwrites unconditionally,
 * so the plain rename pattern would let the MM-spelled value clobber the OoT
 * one — the wrong winner.
 *
 * Rule: **OoT's value wins.** The MM-spelled value is adopted only when the
 * OoT key is absent. The OoT-spelled value is the one the user could have set
 * through a live menu, so it is the one they last saw take effect.
 *
 * Factored out (rather than inlined into Update) so the ROM-free CTest tier can
 * exercise the decision itself — the same shape as the sequence-map bound
 * functions #371/#378 pulled out for `--test seq-map-bounds`.
 *
 * @return true if the legacy value should be adopted into the canonical key.
 */
bool ShouldAdoptLegacyValue(bool legacyPresent, bool canonicalPresent);

/**
 * @brief Float scale (0..1) to OoT's integer percent (0-100), clamped.
 *
 * MM stored volumes as a float scale; OoT stores integer percent. Converging
 * the key without converting the value would leave a Float-typed CVar under a
 * key whose readers all call CVarGetInteger — and libultraship returns the
 * DEFAULT on a type mismatch, so the user's imported volume would silently
 * never apply. Clamped because a hand-edited config can hold anything.
 */
int32_t VolumePercentFromFloatScale(float scale);

void RegisterVersionUpdaters(Ship::Config* conf);

void RunVersionUpdatesFrom(uint32_t fromVersion);

uint32_t GetLatestConfigVersion();

uint32_t GetConfigVersion(const nlohmann::json& json, uint32_t defaultVersion);
} // namespace SOH
