/**
 * @file oot_rando_refactor_pins_test.cpp
 * #1749: pins for three Ship of Harkinian refactors, taken as upstream has them.
 *
 * Row OoTRandoRefactorPins (CTest label "redship", dispatch
 * "oot-rando-refactor-pins"). ROM-free and display-free: it brings up only the
 * hint text table (OoT_HintArea_TestInitStaticData) and the rando region graph
 * (Rando_InitRegionGraphForTest), as OoTItemText and OoTEntrancePin do.
 *
 * Legs:
 *   C1  aa5379a8e (upstream PR 6538): the 3drando CustomMessages helper header is gone.
 *   C2  The RHT_WARP_SONG prompt still carries exactly one two-way-choice byte (0x1B) in
 *       English, German and French; the swap to CustomMessage::TWO_WAY_CHOICE kept it.
 *   T5  94a5311cb (upstream PR 6541): Text lives at custom-message/text.h and the old
 *       3drando/text.hpp is gone.
 *   T6  94a5311cb, second half: Text is constructible from one std::string but no longer
 *       converts to it implicitly (the one-argument constructor is explicit).
 *   T7  The four-argument constructor keeps its Spanish text (it used to store ""), and
 *       operator+ carries it: {"a","b","c","d"} + {"x"} reads "dx" in Spanish, not "ax".
 *   T8  Text has no Capitalize or SetForm, and text.h defines neither PLURAL nor SINGULAR.
 *   G1  6b160fac1 (upstream PR 6186): neither Entrance nor Location has Getuint32_t.
 *   G2  Region::GetExit (which now compares GetConnectedRegionKey) returns the exit
 *       with the asked-for connected region and the right parent.
 *   G2b Both probed forward entrances are typed Dungeon, so K1-K4 test the branch
 *       the exemption sits in.
 *   K1-K4  92ff8407f (upstream PR 7375): AssumeEntrancePool keeps Desert Colossus's
 *       Spirit Temple return open by its ORIGINAL region key, not by its name. K2
 *       renames that reverse (as upstream renamed the region) and must stay open;
 *       K4 gives the Forest Temple reverse the old exempt name and must stay closed.
 *
 * The member probes (G1, T8) use the detection idiom on class templates, not a
 * requires-expression in a plain function: outside a template a missing member
 * is a hard compile error, so such a leg could never report.
 */

// text.h comes before every header that can pull in windows.h: see the SetForm note at the T8 probe.
#include "soh/Enhancements/custom-message/text.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/entrance.h"
#include "soh/Enhancements/randomizer/location.h"

#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>

// HintAreaOoT.cpp: the hint text table without a ROM or a Rando::Context.
extern "C" int OoT_HintArea_TestInitStaticData(void);
// entrance.cpp: the region graph without a display or a ROM.
extern "C" int Rando_InitRegionGraphForTest(void);
// Rando_AssumeReturnOpenForTest is declared in entrance.h (EntranceShuffler befriends it).

namespace {

#if __has_include("soh/Enhancements/randomizer/3drando/custom_messages.hpp")
constexpr bool kRrpOldCustomMessagesHeader = true;
#else
constexpr bool kRrpOldCustomMessagesHeader = false;
#endif

#if __has_include("soh/Enhancements/randomizer/3drando/text.hpp")
constexpr bool kRrpOldTextHeader = true;
#else
constexpr bool kRrpOldTextHeader = false;
#endif

#if __has_include("soh/Enhancements/custom-message/text.h")
constexpr bool kRrpNewTextHeader = true;
#else
constexpr bool kRrpNewTextHeader = false;
#endif

template <class T, class = void> struct RrpHasGetuint32 : std::false_type {};
template <class T>
struct RrpHasGetuint32<T, std::void_t<decltype(std::declval<const T&>().Getuint32_t())>> : std::true_type {};

template <class T, class = void> struct RrpHasTextCapitalize : std::false_type {};
template <class T>
struct RrpHasTextCapitalize<T, std::void_t<decltype(std::declval<const T&>().Capitalize())>> : std::true_type {};

// winspool.h (through windows.h) defines SetForm as SetFormW. With that macro in force the probe asks Text for a
// SetFormW, which it never had, and T8 could not fail on Windows.
#undef SetForm
template <class T, class = void> struct RrpHasTextSetForm : std::false_type {};
template <class T>
struct RrpHasTextSetForm<T, std::void_t<decltype(std::declval<T&>().SetForm(0))>> : std::true_type {};

#if defined(PLURAL) || defined(SINGULAR)
constexpr bool kRrpTextFormMacros = true;
#else
constexpr bool kRrpTextFormMacros = false;
#endif

int RrpCountByte(const std::string& text, char byte) {
    int count = 0;
    for (char c : text) {
        if (c == byte) {
            count++;
        }
    }
    return count;
}

// One run of the real AssumeEntrancePool. Returns the assumed return's open state (0 or 1),
// or -1 when the probe could not run; *isDungeon receives the forward entrance's type check.
int RrpAssumedReturnOpen(RandomizerRegion parent, RandomizerRegion connected, const char* renameReverse,
                         int* isDungeon) {
    int open = -1;
    *isDungeon = -1;
    const int rc = Rando_AssumeReturnOpenForTest((int)parent, (int)connected, renameReverse, &open, isDungeon);
    if (rc != 0) {
        printf("[TEST]   probe failed with code %d\n", rc);
        return -1;
    }
    return open;
}

} // namespace

extern "C" int OoTTest_RandoRefactorPins(void) {
    printf("[TEST] oot-rando-refactor-pins: Text moved to custom-message, CustomMessages helpers gone, "
           "Getuint32_t gone, Spirit return exempted by region key (#1749)\n");
    int failures = 0;

    // C1. aa5379a8e removed 3drando/custom_messages.{cpp,hpp}.
    printf("[TEST]   C1: 3drando/custom_messages.hpp present = %d\n", (int)kRrpOldCustomMessagesHeader);
    if (kRrpOldCustomMessagesHeader) {
        printf("[TEST] FAIL C1: 3drando/custom_messages.hpp still exists\n");
        failures++;
    }

    // T5. 94a5311cb moved Text to custom-message/text.h.
    printf("[TEST]   T5: custom-message/text.h present = %d, 3drando/text.hpp present = %d\n", (int)kRrpNewTextHeader,
           (int)kRrpOldTextHeader);
    if (!kRrpNewTextHeader || kRrpOldTextHeader) {
        printf("[TEST] FAIL T5: Text is not (only) at soh/Enhancements/custom-message/text.h\n");
        failures++;
    }

    // T6. The one-argument constructor is explicit: a std::string no longer becomes a Text unasked.
    {
        constexpr bool constructible = std::is_constructible_v<Text, std::string>;
        constexpr bool convertible = std::is_convertible_v<std::string, Text>;
        printf("[TEST]   T6: Text from std::string constructible = %d, implicitly convertible = %d\n",
               (int)constructible, (int)convertible);
        if (!constructible || convertible) {
            printf("[TEST] FAIL T6: Text(std::string) is not an explicit constructor\n");
            failures++;
        }
    }

    // T7. The four-argument constructor keeps its Spanish text, and operator+ (which builds a Text from four
    // strings) carries it.
    {
        const Text four{ "a", "b", "c", "d" };
        const Text sum = four + Text{ "x" };
        printf("[TEST]   T7: spanish = \"%s\", sum = {\"%s\", \"%s\", \"%s\", \"%s\"}\n", four.spanish.c_str(),
               sum.GetEnglish().c_str(), sum.GetFrench().c_str(), sum.GetGerman().c_str(), sum.GetSpanish().c_str());
        if (four.spanish != "d" || sum.GetEnglish() != "ax" || sum.GetFrench() != "bx" || sum.GetGerman() != "cx" ||
            sum.GetSpanish() != "dx") {
            printf("[TEST] FAIL T7: the four-argument Text lost its Spanish text\n");
            failures++;
        }
    }

    // T8. 94a5311cb removed Text::Capitalize, Text::SetForm and the PLURAL / SINGULAR macros.
    {
        const bool capitalize = RrpHasTextCapitalize<Text>::value;
        const bool setForm = RrpHasTextSetForm<Text>::value;
        printf("[TEST]   T8: Capitalize = %d, SetForm = %d, PLURAL or SINGULAR defined = %d\n", (int)capitalize,
               (int)setForm, (int)kRrpTextFormMacros);
        if (capitalize || setForm || kRrpTextFormMacros) {
            printf("[TEST] FAIL T8: Text still has Capitalize, SetForm, PLURAL or SINGULAR\n");
            failures++;
        }
    }

    // C2. The warp-song prompt keeps its two-way-choice byte in every language.
    if (OoT_HintArea_TestInitStaticData() != 0) {
        printf("[TEST] FAIL: the hint text table could not be brought up without a ROM\n");
        return 1;
    }
    {
        const CustomMessage& warp = Rando::StaticData::hintTextTable[RHT_WARP_SONG].GetClear();
        const std::string english = warp.GetEnglish(MF_RAW);
        const std::string german = warp.GetGerman(MF_RAW);
        const std::string french = warp.GetFrench(MF_RAW);
        const std::string expectEnglish = std::string("Warp to&#[[1]]#?&") + "\x1B" + "#OK&No#";
        const std::string expectGerman = std::string("Das Ziel liegt&#[[1]]#!&") + "\x1B" + "#Ja!&Nein!#";
        printf("[TEST]   C2: 0x1B count en=%d de=%d fr=%d\n", RrpCountByte(english, '\x1B'),
               RrpCountByte(german, '\x1B'), RrpCountByte(french, '\x1B'));
        if (english != expectEnglish || german != expectGerman || RrpCountByte(french, '\x1B') != 1 ||
            french.find("&\x1B#OK!&Non#") == std::string::npos) {
            printf("[TEST] FAIL C2: the RHT_WARP_SONG prompt lost or moved its two-way-choice byte\n");
            failures++;
        }
    }

    // G1. 6b160fac1 removed Entrance::Getuint32_t and Location::Getuint32_t.
    const bool entranceHas = RrpHasGetuint32<Rando::Entrance>::value;
    const bool locationHas = RrpHasGetuint32<Rando::Location>::value;
    printf("[TEST]   G1: Entrance::Getuint32_t = %d, Location::Getuint32_t = %d\n", (int)entranceHas, (int)locationHas);
    if (entranceHas || locationHas) {
        printf("[TEST] FAIL G1: Getuint32_t is still a member\n");
        failures++;
    }

    // G2. GetExit finds each exit by its connected region key.
    if (Rando_InitRegionGraphForTest() != 0) {
        printf("[TEST] FAIL: the rando region graph could not be brought up\n");
        return 1;
    }
    {
        const RandomizerRegion pairs[2][2] = { { RR_DESERT_COLOSSUS, RR_SPIRIT_TEMPLE_ENTRYWAY },
                                               { RR_SACRED_FOREST_MEADOW, RR_FOREST_TEMPLE_ENTRYWAY } };
        for (const auto& pair : pairs) {
            const Rando::Entrance* found = RegionTable(pair[0])->GetExit(pair[1]);
            if (found == nullptr || found->GetConnectedRegionKey() != pair[1] ||
                found->GetParentRegionKey() != pair[0]) {
                printf("[TEST] FAIL G2: GetExit(%d) from region %d did not return that exit\n", (int)pair[1],
                       (int)pair[0]);
                failures++;
            }
        }
    }

    // K1-K4 with G2b. Today's two region names both still match the old string, so K1 and K3
    // read the same either way; K2 and K4 tell the key comparison from the name comparison.
    const char* const kSpiritOldName = "Spirit Temple Entryway -> Desert Colossus From Spirit Entryway";
    const char* const kSpiritRenamed = "Spirit Temple Lobby -> Desert Colossus From Spirit Entryway";
    struct RrpLeg {
        const char* id;
        RandomizerRegion parent;
        RandomizerRegion connected;
        const char* rename;
        int expectOpen;
    };
    const RrpLeg legs[] = {
        { "K1", RR_DESERT_COLOSSUS, RR_SPIRIT_TEMPLE_ENTRYWAY, nullptr, 1 },
        { "K2", RR_DESERT_COLOSSUS, RR_SPIRIT_TEMPLE_ENTRYWAY, kSpiritRenamed, 1 },
        { "K3", RR_SACRED_FOREST_MEADOW, RR_FOREST_TEMPLE_ENTRYWAY, nullptr, 0 },
        { "K4", RR_SACRED_FOREST_MEADOW, RR_FOREST_TEMPLE_ENTRYWAY, kSpiritOldName, 0 },
    };
    for (const RrpLeg& leg : legs) {
        int isDungeon = -1;
        const int open = RrpAssumedReturnOpen(leg.parent, leg.connected, leg.rename, &isDungeon);
        printf("[TEST]   %s: assumed return open = %d (expect %d), forward is Dungeon = %d\n", leg.id, open,
               leg.expectOpen, isDungeon);
        if (isDungeon != 1) {
            printf("[TEST] FAIL G2b (%s): the forward entrance is not typed Dungeon\n", leg.id);
            failures++;
        }
        if (open != leg.expectOpen) {
            printf("[TEST] FAIL %s: AssumeEntrancePool %s the assumed return\n", leg.id,
                   open == 1 ? "left open" : "closed");
            failures++;
        }
    }

    if (failures != 0) {
        printf("[TEST] FAIL: oot-rando-refactor-pins: %d assertion(s) failed\n", failures);
        return 1;
    }
    printf("[TEST] PASS: the refactors are in place, Text is split as upstream has it, and the Spirit return is "
           "exempted by region key\n");
    return 0;
}
