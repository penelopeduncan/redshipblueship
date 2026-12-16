/**
 * @file oot_trick_name_tags_test.cpp
 * Lock for #1749: OoT randomizer tricks are saved by name tag instead of by
 * enum index (Ship of Harkinian 4cae79fd8, upstream PR 6267).
 *
 * Rando-tier row `oot-trick-name-tags` (CTest OoTTrickNameTags), dispatch in
 * src/common/test_runner.cpp, same bring-up as OoTTrickText1746 (OTRGlobals'
 * randomizer context, required by Settings::CreateOptions, which registers the
 * tags). No generation.
 *
 * Legs:
 *   N1  the Generate button's reader (Rando_ReadMenuExcludesAndTricks) reads tags
 *       and the legacy numbers of hidden tricks.
 *   N2  a legacy number means the trick at that index by SYMBOL (frozen); "4" and
 *       "274" name no trick and are counted as dropped.
 *   N3  the writer (FormatEnabledTricks) writes tags, and hidden tricks as their
 *       legacy numbers; slot 4 is not written.
 *   N4  every trick in [0, RT_MAX) is writable and reads back as itself, with the
 *       exact counts of 4cae's set on our tree (201 tags, 74 hidden numbers).
 *   N5  what Enable All stores (every slot) reads back whole, minus slot 4.
 *   N6  the Tricks page's reader takes a mixed list without throwing, and the
 *       tags are registered once CreateOptions has run.
 *   N7  the two tricks appended after the legacy range (SoH c76d17552's DCAGSLS,
 *       SoH 178471bf2's GVHSBrg) are saved by tag only: the tag reads back as the
 *       trick, and their indices (274, 275) are NOT legacy numbers.
 */

#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/settings.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/OTRGlobals.h"

#include <libultraship/bridge.h>
#include <libultraship/libultraship.h>

#include <cstdint>
#include <cstdio>
#include <exception>
#include <memory>
#include <set>
#include <sstream>
#include <string>

// randomizer.cpp (#982): the Generate button's read of the exclude and trick CVars.
void Rando_ReadMenuExcludesAndTricks(std::set<RandomizerCheck>& excludedLocations,
                                     std::set<RandomizerTrick>& enabledTricks);

// SohMenuRandomizer.cpp: the Tricks page's read of EnabledTricks and EnabledGlitches.
namespace SohGui {
void UpdateMenuTricks();
} // namespace SohGui

namespace {

int sTnt1749Failures = 0;

void Tnt1749CheckBool(const char* leg, bool cond, const std::string& detail) {
    if (!cond) {
        std::printf("[TEST] FAIL (%s): %s\n", leg, detail.c_str());
        ++sTnt1749Failures;
        return;
    }
    std::printf("[TEST]   ok (%s): %s\n", leg, detail.c_str());
}

void Tnt1749CheckInt(const char* leg, long long got, long long expected, const std::string& detail) {
    if (got != expected) {
        std::printf("[TEST] FAIL (%s): %s (expected %lld, got %lld)\n", leg, detail.c_str(), expected, got);
        ++sTnt1749Failures;
        return;
    }
    std::printf("[TEST]   ok (%s): %s\n", leg, detail.c_str());
}

void Tnt1749CheckStr(const char* leg, const std::string& got, const std::string& expected, const std::string& detail) {
    if (got != expected) {
        std::printf("[TEST] FAIL (%s): %s\n  expected: \"%s\"\n  got:      \"%s\"\n", leg, detail.c_str(),
                    expected.c_str(), got.c_str());
        ++sTnt1749Failures;
        return;
    }
    std::printf("[TEST]   ok (%s): %s\n", leg, detail.c_str());
}

bool Tnt1749AllDigits(const std::string& text) {
    return !text.empty() && text.find_first_not_of("0123456789") == std::string::npos;
}

std::string Tnt1749Describe(const std::set<RandomizerTrick>& tricks) {
    std::string out = "{";
    for (const RandomizerTrick rt : tricks) {
        if (out.size() > 1) {
            out += ",";
        }
        out += std::to_string(static_cast<int>(rt));
    }
    return out + "}";
}

void Tnt1749CheckSet(const char* leg, const std::set<RandomizerTrick>& got, const std::set<RandomizerTrick>& expected,
                     const std::string& detail) {
    Tnt1749CheckBool(leg, got == expected,
                     detail + " (expected " + Tnt1749Describe(expected) + ", got " + Tnt1749Describe(got) + ")");
}

// The counts of 4cae's tag set on this tree at 324cac6a8. A backport that adds a trick
// changes them on purpose, together with its tag and the legacy table comment.
// 199 + 2: SoH c76d17552's RT_DC_ALCOVE_GS and SoH 178471bf2's RT_GV_HOOKSHOT_BRIDGE.
constexpr int kTnt1749NamedTricks = 201;
constexpr int kTnt1749HiddenTricks = 74;
constexpr int kTnt1749LegacyNumbers = 273;
// Every writable slot: the named tricks as tags plus the hidden ones as numbers. It equalled
// kTnt1749LegacyNumbers until a trick was appended after the frozen legacy range.
constexpr int kTnt1749WritableTricks = kTnt1749NamedTricks + kTnt1749HiddenTricks;

} // namespace

/**
 * @return 0 when every leg holds, 1 otherwise.
 */
extern "C" int OoT_TrickNameTagsTest_Run(void) {
    if (OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext == nullptr) {
        std::printf("[TEST] FAIL: oot-trick-name-tags needs OTRGlobals' randomizer context\n");
        return 1;
    }
    sTnt1749Failures = 0;

    const std::shared_ptr<Rando::Settings> settings = Rando::Settings::GetInstance();
    settings->CreateOptions();

    const char* const tricksKey = CVAR_RANDOMIZER_SETTING("EnabledTricks");
    const char* const excludesKey = CVAR_RANDOMIZER_SETTING("ExcludedLocations");
    const bool tricksExisted = CVarExists(tricksKey);
    const std::string savedTricks = CVarGetString(tricksKey, "");
    const bool excludesExisted = CVarExists(excludesKey);
    const std::string savedExcludes = CVarGetString(excludesKey, "");

    try {
        // N6 (registration): CreateOptions put the tags in the lookup table.
        Tnt1749CheckBool("N6", Rando::StaticData::trickToEnum.contains("NoSoA"),
                         "CreateOptions registers the name tag NoSoA in StaticData::trickToEnum");

        // N1: the production reader. Before #1749 it kept only {164, 211}.
        CVarSetString(excludesKey, "");
        CVarSetString(tricksKey, "NoSoA,FTR,164,211");
        std::set<RandomizerCheck> excl;
        std::set<RandomizerTrick> tricks;
        Rando_ReadMenuExcludesAndTricks(excl, tricks);
        Tnt1749CheckSet(
            "N1", tricks,
            { RT_GROTTOS_WITHOUT_AGONY, RT_FEWER_TUNIC_REQUIREMENTS, RT_SPIRIT_PLATFORM_HOOKSHOT, RT_HOOKSHOT_CLIP },
            "Generate reads two tags and two hidden tricks' legacy numbers");

        // N2: legacy numbers mean their trick by symbol, whatever the enum later becomes.
        int dropped = -1;
        Tnt1749CheckSet(
            "N2", Rando::Settings::ParseEnabledTricks("1,2,16,21,24", &dropped),
            { RT_GROTTOS_WITHOUT_AGONY, RT_FEWER_TUNIC_REQUIREMENTS, RT_LW_BRIDGE, RT_KAK_TOWER_GS, RT_GY_POH },
            "the numbers 1,2,16,21,24 are the five tricks they named in v0.5.3-alpha");
        Tnt1749CheckInt("N2", dropped, 0, "a list of legacy numbers drops nothing");
        Tnt1749CheckSet("N2", Rando::Settings::ParseEnabledTricks("016, 21 ,", &dropped),
                        { RT_LW_BRIDGE, RT_KAK_TOWER_GS }, "#1819's number form holds: leading zeros and spaces");
        Tnt1749CheckInt("N2", dropped, 0, "the trailing empty field is skipped, not counted");
        Tnt1749CheckSet("N2", Rando::Settings::ParseEnabledTricks("4", &dropped), {}, "4 names no trick");
        Tnt1749CheckInt("N2", dropped, 1, "4 is counted as dropped");
        Tnt1749CheckSet("N2", Rando::Settings::ParseEnabledTricks("274", &dropped), {},
                        "274 is past the frozen legacy range");
        Tnt1749CheckInt("N2", dropped, 1, "274 is counted as dropped");
        Tnt1749CheckSet("N2", Rando::Settings::ParseEnabledTricks(" NoSoA ,nosoa,abc,  ,2x", &dropped),
                        { RT_GROTTOS_WITHOUT_AGONY }, "a tag is trimmed; tags are case-sensitive; words are dropped");
        Tnt1749CheckInt("N2", dropped, 4, "nosoa, abc, a whitespace-only field and 2x are counted as dropped");

        // N3: the writer.
        const std::set<RandomizerTrick> fiveTricks = { RT_GROTTOS_WITHOUT_AGONY, RT_FEWER_TUNIC_REQUIREMENTS,
                                                       RT_LW_BRIDGE, RT_KAK_TOWER_GS, RT_GY_POH };
        Tnt1749CheckStr("N3", settings->FormatEnabledTricks(fiveTricks), "NoSoA,FTR,LWBrgJmp,KakGSJS,GYPoHRng",
                        "named tricks are written as their tags, in index order");
        Tnt1749CheckStr("N3",
                        settings->FormatEnabledTricks(
                            { RT_SPIRIT_PLATFORM_HOOKSHOT, RT_HOOKSHOT_CLIP, static_cast<RandomizerTrick>(4) }),
                        "164,211", "hidden tricks are written as their legacy numbers; slot 4 is not written");

        // N4: coverage. Every slot is writable and reads back as itself, except slot 4.
        int named = 0;
        int numeric = 0;
        int empty = 0;
        int emptySlot = -1;
        int roundTripFailures = 0;
        int tagFailures = 0;
        for (int i = 0; i < RT_MAX; i++) {
            const RandomizerTrick rt = static_cast<RandomizerTrick>(i);
            const std::string written = settings->FormatEnabledTricks({ rt });
            const std::string& name = settings->GetTrickSetting(rt).GetName();
            const std::string tag = settings->GetTrickSetting(rt).GetNameTag();
            if (!name.empty()) {
                named++;
                const auto found = Rando::StaticData::trickToEnum.find(tag);
                if (tag.empty() || Tnt1749AllDigits(tag) || found == Rando::StaticData::trickToEnum.end() ||
                    found->second != rt) {
                    tagFailures++;
                    std::printf("[TEST]   trick %d (%s) has no usable tag: \"%s\"\n", i, name.c_str(), tag.c_str());
                }
            }
            if (written.empty()) {
                empty++;
                emptySlot = i;
                continue;
            }
            if (Tnt1749AllDigits(written)) {
                numeric++;
            }
            int roundDropped = -1;
            const std::set<RandomizerTrick> back = Rando::Settings::ParseEnabledTricks(written.c_str(), &roundDropped);
            if (back != std::set<RandomizerTrick>{ rt } || roundDropped != 0) {
                roundTripFailures++;
                std::printf("[TEST]   trick %d writes \"%s\", which reads back as %s\n", i, written.c_str(),
                            Tnt1749Describe(back).c_str());
            }
        }
        Tnt1749CheckInt("N4", tagFailures, 0, "every named trick has a non-numeric tag that maps back to it");
        Tnt1749CheckInt("N4", roundTripFailures, 0, "every writable trick reads back as itself");
        Tnt1749CheckInt("N4", named, kTnt1749NamedTricks, "named (OPT_TRICK) tricks");
        Tnt1749CheckInt("N4", numeric, kTnt1749HiddenTricks, "hidden tricks written as legacy numbers");
        Tnt1749CheckInt("N4", empty, 1, "exactly one slot is not writable");
        Tnt1749CheckInt("N4", emptySlot, 4, "the slot that is not writable is 4");
        int numericEntries = 0;
        int tagEntries = 0;
        for (const auto& entry : Rando::StaticData::trickToEnum) {
            if (Tnt1749AllDigits(entry.first)) {
                numericEntries++;
            } else {
                tagEntries++;
            }
        }
        Tnt1749CheckInt("N4", numericEntries, kTnt1749LegacyNumbers, "frozen legacy numbers in trickToEnum");
        Tnt1749CheckInt("N4", tagEntries, kTnt1749NamedTricks, "name tags in trickToEnum");
        Tnt1749CheckBool("N4", !Rando::StaticData::trickToEnum.contains("4"), "trickToEnum has no entry \"4\"");

        // N5: what Enable All stores.
        std::set<RandomizerTrick> everySlot;
        for (int i = 0; i < RT_MAX; i++) {
            everySlot.insert(static_cast<RandomizerTrick>(i));
        }
        const std::string allWritten = settings->FormatEnabledTricks(everySlot);
        int fields = 0;
        int nonNumericFields = 0;
        std::stringstream fieldStream(allWritten);
        std::string field;
        while (std::getline(fieldStream, field, ',')) {
            fields++;
            if (!Tnt1749AllDigits(field)) {
                nonNumericFields++;
            }
        }
        Tnt1749CheckInt("N5", fields, kTnt1749WritableTricks, "Enable All writes one field per writable slot");
        Tnt1749CheckInt("N5", nonNumericFields, kTnt1749NamedTricks, "Enable All writes every named trick as a tag");
        std::set<RandomizerTrick> everySlotButFour = everySlot;
        everySlotButFour.erase(static_cast<RandomizerTrick>(4));
        int allDropped = -1;
        Tnt1749CheckSet("N5", Rando::Settings::ParseEnabledTricks(allWritten.c_str(), &allDropped), everySlotButFour,
                        "Enable All's list reads back as every slot but 4");
        Tnt1749CheckInt("N5", allDropped, 0, "Enable All's list drops nothing");

        // N7: the tricks appended after the legacy range are saved by tag only.
        Tnt1749CheckSet("N7", Rando::Settings::ParseEnabledTricks("DCAGSLS,GVHSBrg", &dropped),
                        { RT_DC_ALCOVE_GS, RT_GV_HOOKSHOT_BRIDGE },
                        "the tags DCAGSLS and GVHSBrg read back as the two appended tricks");
        Tnt1749CheckInt("N7", dropped, 0, "the two appended tags drop nothing");
        Tnt1749CheckStr("N7", settings->FormatEnabledTricks({ RT_DC_ALCOVE_GS, RT_GV_HOOKSHOT_BRIDGE }),
                        "DCAGSLS,GVHSBrg", "the two appended tricks are written as their tags");
        Tnt1749CheckInt("N7", static_cast<int>(RT_DC_ALCOVE_GS), 274, "RT_DC_ALCOVE_GS is appended at 274");
        Tnt1749CheckSet("N7", Rando::Settings::ParseEnabledTricks("274,275", &dropped), {},
                        "the appended tricks' indices are not legacy numbers");
        Tnt1749CheckInt("N7", dropped, 2, "274 and 275 are counted as dropped");

        // N6: the Tricks page's reader takes a mixed list without throwing.
        CVarSetString(tricksKey, "NoSoA,abc,16,,4,274,2x,164");
        SohGui::UpdateMenuTricks();
        Tnt1749CheckBool("N6", true, "the Tricks page's reader returned on a mixed list");
    } catch (const std::exception& e) { Tnt1749CheckBool("throw", false, std::string("a leg threw: ") + e.what()); }

    if (tricksExisted) {
        CVarSetString(tricksKey, savedTricks.c_str());
    } else {
        CVarClear(tricksKey);
    }
    if (excludesExisted) {
        CVarSetString(excludesKey, savedExcludes.c_str());
    } else {
        CVarClear(excludesKey);
    }
    SohGui::UpdateMenuTricks();

    std::printf("[TEST] oot-trick-name-tags: %d failure(s)\n", sTnt1749Failures);
    return sTnt1749Failures == 0 ? 0 : 1;
}
