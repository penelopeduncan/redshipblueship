/**
 * @file save_layout_pins.h
 * @brief Save format 6's LAYOUT PINS: the measured sizeof/offsetof values of every
 *        saved structure the .redsave stores raw (src/common/save.h).
 *
 * Tier-1 is a raw ComboContext, Tier-2 a raw OoT SaveContext and Tier-3 a raw MM
 * SaveContext. A field that moves inside one of them reinterprets every file
 * already written, so each value a reader depends on is pinned here, in ONE
 * place, and asserted where the struct is visible:
 *   - ComboContext's in context.h (C and C++);
 *   - OoT's in games/oot/soh/GameExports_SingleExe.cpp;
 *   - MM's in games/mm/2s2h/GameExports_SingleExe.cpp.
 *
 * HOW A PIN IS SET. The values cannot be worked out by hand with certainty
 * (padding, and three compilers: MSVC, GCC, Apple Clang), so every pin starts at 0,
 * which means "NOT YET MEASURED: THE ASSERT IS OFF". The ROM-free redship row
 * SaveLayoutPins (`redship --test save-layout-pins`) prints every measured value,
 * one line each, as
 *     [LAYOUT] <name>=<decimal>
 * and, for a pin still at 0, also
 *     [LAYOUT] UNPINNED <name>
 * The row passes while pins are 0, so a tree with unmeasured pins builds and runs
 * green. The values are read from the row's output on all three CI legs (Windows,
 * Linux, macOS); when they agree they are written here, and from then on a
 * nonzero pin that differs from the compiled value FAILS THE BUILD through its
 * static_assert (RSBS_LAYOUT_PIN_ASSERT). If the legs disagree, the layout is not
 * identical across compilers, which is itself a defect to fix before the pin is
 * set (every saved field is fixed-width, with no bitfield and no new bool).
 *
 * WHEN A PIN FIRES. The message names the rule (context.h's growth rule): a new
 * field is carved from the front of a spare block (OoT
 * ShipRandomizerSaveContextData::rsbsSpare, MM RandoSaveInfo::rsbsSpare) or
 * appended at the very end of its struct (ComboContext; OoT's `ship`, the last
 * member of SaveContext), RSBS_SAVE_LAYOUT_REVISION (save.h) rises by one, and the
 * pins that legitimately moved are re-measured with the row: after a ComboContext
 * append RSBS_PIN_COMBO_CONTEXT_SIZEOF; after an append to OoT's `ship`
 * RSBS_PIN_OOT_SAVE_CONTEXT_SIZEOF; after a carve of a spare block the spare's
 * offset (RSBS_PIN_MM_RANDO_SPARE moves by the carved bytes plus any alignment
 * padding; OoT's spare is not pinned). Any other movement of a pinned field is a
 * save format generation
 * (RSBS_SAVE_VERSION and RSBS_SAVE_VERSION_MIN rise together), never an edit of
 * the pin alone.
 *
 * Plain macros, no game include: game.h's rule (no game headers in src/common)
 * holds here too.
 */

#ifndef RSBS_COMMON_SAVE_LAYOUT_PINS_H
#define RSBS_COMMON_SAVE_LAYOUT_PINS_H

#include <stdio.h>

#ifdef __cplusplus
#define RSBS_LAYOUT_STATIC_ASSERT_(cond, msg) static_assert(cond, msg)
#else
#define RSBS_LAYOUT_STATIC_ASSERT_(cond, msg) _Static_assert(cond, msg)
#endif

#define RSBS_LAYOUT_PIN_RULE                                                                                        \
    "the raw .redsave tier layout changed: carve rsbsSpare, or append at the end of ComboContext or of OoT's "      \
    "`ship`, bump RSBS_SAVE_LAYOUT_REVISION (save.h) and re-measure with the SaveLayoutPins row; anything else is " \
    "a save format generation (context.h growth rule 6)"

/**
 * The one assert form. With the pin at 0 the condition is always true (the assert
 * is off: not yet measured); with a nonzero pin it is a real static_assert that
 * the compiled value equals the pin.
 */
#define RSBS_LAYOUT_PIN_ASSERT(pin, measured)                                                             \
    RSBS_LAYOUT_STATIC_ASSERT_((pin) == 0 || (unsigned long long)(pin) == (unsigned long long)(measured), \
                               "layout pin " #pin ": " RSBS_LAYOUT_PIN_RULE)

/**
 * The SaveLayoutPins row's report of one pin: the measured line, the UNPINNED line
 * for a pin at 0, and `mismatches` incremented for a nonzero pin that differs (the
 * static_assert above makes that unreachable in a build that compiled; the runtime
 * compare is what proves the assert form itself was not disabled).
 */
#define RSBS_LAYOUT_PIN_REPORT(pin, measured, mismatches)                                             \
    do {                                                                                              \
        const unsigned long long rsbsPinMeasured_ = (unsigned long long)(measured);                   \
        printf("[LAYOUT] %s=%llu\n", #pin, rsbsPinMeasured_);                                         \
        if ((pin) == 0) {                                                                             \
            printf("[LAYOUT] UNPINNED %s\n", #pin);                                                   \
        } else if ((unsigned long long)(pin) != rsbsPinMeasured_) {                                   \
            printf("[LAYOUT] FAIL %s: pinned %llu, compiled %llu\n", #pin, (unsigned long long)(pin), \
                   rsbsPinMeasured_);                                                                 \
            (mismatches)++;                                                                           \
        }                                                                                             \
    } while (0)

/**
 * The SaveFormatV6Fixture row's check of one named field (the committed format-6
 * fixture, read back through this build's struct): the line, and `bad`
 * incremented when the field does not hold what the fixture wrote. A field that
 * moved reads another field's bytes, so its check fails by name.
 */
#define RSBS_LAYOUT_FIXTURE_FIELD(name, expr, want, bad)                                                               \
    do {                                                                                                               \
        const unsigned long long rsbsFixtureGot_ = (unsigned long long)(expr);                                         \
        const unsigned long long rsbsFixtureWant_ = (unsigned long long)(want);                                        \
        printf("[FIXTURE] %s=%llu%s\n", (name), rsbsFixtureGot_, rsbsFixtureGot_ == rsbsFixtureWant_ ? "" : " MOVED"); \
        if (rsbsFixtureGot_ != rsbsFixtureWant_) {                                                                     \
            printf("[FIXTURE] FAIL %s: read %llu, the fixture wrote %llu\n", (name), rsbsFixtureGot_,                  \
                   rsbsFixtureWant_);                                                                                  \
            (bad)++;                                                                                                   \
        }                                                                                                              \
    } while (0)

// ---- Tier-1: ComboContext (context.h) --------------------------------------
// Offsets <= 1007 are pinned as literals in context.h already (unchanged by format
// 6). These are the members format 6 moved or added: the MM capture (after the
// OoT capture grew to 1024 bytes), the skip journal, the watermark, every append
// after it, and the size.
#define RSBS_PIN_COMBO_TRACKER_AVAIL_MM 2032u   // offsetof(ComboContext, trackerAvailMM)
#define RSBS_PIN_COMBO_SKIP_JOURNAL_COUNT 2544u // offsetof(ComboContext, trackerSkipJournalCountOoT)
#define RSBS_PIN_COMBO_SKIP_JOURNAL 2546u       // offsetof(ComboContext, trackerSkipJournalOoT)
#define RSBS_PIN_COMBO_SAVE_WATERMARK 2676u     // offsetof(ComboContext, saveWatermark)
// Layout revision 2 (#1169 XW7): comboOoTWarps appended directly after the
// watermark, by hand 2676 + 20 = 2696 (no padding: the watermark ends on a
// multiple of 4 and the record has alignment 1); sizeof 2696 + 20 = 2716, a
// multiple of the struct's alignment 4, so no tail padding. The gate re-measures.
#define RSBS_PIN_COMBO_OOT_WARPS 2696u // offsetof(ComboContext, comboOoTWarps)
// Layout revision 4 (#1169 XW10): sharedFamilyOwned2 appended directly after
// comboOoTWarps, by hand 2696 + 20 = 2716 (a multiple of 4, the u32's alignment,
// so no padding); sizeof 2716 + 4 = 2720, a multiple of the struct's alignment 4,
// so no tail padding. The gate re-measures.
#define RSBS_PIN_COMBO_FAMILY_OWNED2 2716u // offsetof(ComboContext, sharedFamilyOwned2)
// Layout revision 5 (#1635): crossingPendingOoT appended directly after
// sharedFamilyOwned2, by hand 2716 + 4 = 2720 (the array has alignment 1, so no
// padding); sizeof 2720 + 256 = 2976, a multiple of the struct's alignment 4, so
// no tail padding. The gate re-measures.
#define RSBS_PIN_COMBO_CROSSING_PENDING_OOT 2720u // offsetof(ComboContext, crossingPendingOoT)
// Layout revision 6 (#1702 C7): sharedResourcesExt2 appended directly after
// crossingPendingOoT, by hand 2720 + 256 = 2976. sharedResourcesExt2 has
// alignment 2 (ComboSharedResource is {u8,u8,u16}) and 2976 is a multiple of 2,
// so no padding precedes it; it is 8 x 4 = 32 bytes and ends at 3008, a multiple
// of ComboContext's 4-byte alignment, so no tail padding follows. The gate
// re-measures.
#define RSBS_PIN_COMBO_SHARED_RES_EXT2 2976u // offsetof(ComboContext, sharedResourcesExt2)
// Layout revision 7 (#1839): comboSharedHosts appended directly after
// sharedResourcesExt2, by hand 2976 + 32 = 3008. It has alignment 2 and 3008 is a
// multiple of 2, so no padding precedes it; it is 64 x 6 = 384 bytes and ends at
// 3392, a multiple of ComboContext's 4-byte alignment, so no tail padding
// follows. The gate re-measures.
#define RSBS_PIN_COMBO_SHARED_HOSTS 3008u // offsetof(ComboContext, comboSharedHosts)
// Layout revision 10 (#1993): pendingGivesOoT appended directly after
// comboSharedHosts, by hand 3008 + 384 = 3392. It has alignment 2 and 3392 is a
// multiple of 2, so no padding precedes it; it is 2 + 127 x 2 = 256 bytes and ends
// at 3648, a multiple of ComboContext's 4-byte alignment, so no tail padding
// follows. The gate re-measures.
#define RSBS_PIN_COMBO_PENDING_GIVES_OOT 3392u // offsetof(ComboContext, pendingGivesOoT)
#define RSBS_PIN_COMBO_CONTEXT_SIZEOF 3648u    // sizeof(ComboContext)

// ---- Tier-2: OoT SaveContext (games/oot/include/z64save.h) -------------------
// The fields src/common and the arrival/identity readers take by offset
// (SaveManager.cpp, ForeignMaskOoT.cpp), the start of `ship`, and the size.
#define RSBS_PIN_OOT_SAVE_CONTEXT_SIZEOF 139832u    // sizeof(SaveContext)
#define RSBS_PIN_OOT_SHIP 5192u                     // offsetof(SaveContext, ship)
#define RSBS_PIN_OOT_SHIP_QUEST 138752u             // offsetof(SaveContext, ship.quest)
#define RSBS_PIN_OOT_SHIP_FILENAME_LANGUAGE 138805u // offsetof(SaveContext, ship.filenameLanguage)
#define RSBS_PIN_OOT_SHIP_RANDOMIZER_INF 138806u    // offsetof(SaveContext, ship.randomizerInf)
#define RSBS_PIN_OOT_SHIP_FOREIGN_MASK 139830u      // offsetof(SaveContext, ship.foreignMask)

// ---- Tier-3: MM SaveContext (games/mm/include/z64save.h) ---------------------
// The fields read by offset from a raw half (Foreign.cpp's classifier,
// GameExports_SingleExe.cpp's arrival gate, ForeignMaskMM.cpp), the spare block,
// the first SaveContext field after Save (the tripwire for anything inside Save
// growing), and the sizes.
#define RSBS_PIN_MM_SAVE_CONTEXT_SIZEOF 70400u    // sizeof(SaveContext)
#define RSBS_PIN_MM_RANDO_SAVE_INFO_SIZEOF 51384u // sizeof(RandoSaveInfo)
#define RSBS_PIN_MM_SAVE_SIZEOF 55824u            // sizeof(Save): asserted <= SAVE_BUFFER_SIZE_HALF (the sram copy)
#define RSBS_PIN_MM_SAVE_TYPE 4148u               // offsetof(SaveContext, save.shipSaveInfo.saveType)
#define RSBS_PIN_MM_RANDO_FINAL_SEED 53880u       // offsetof(SaveContext, save.shipSaveInfo.rando.finalSeed)
#define RSBS_PIN_MM_RANDO_OPTIONS 53884u          // offsetof(SaveContext, save.shipSaveInfo.rando.randoSaveOptions)
#define RSBS_PIN_MM_RANDO_FOREIGN_MASK 55562u     // offsetof(SaveContext, save.shipSaveInfo.rando.foreignMask)
#define RSBS_PIN_MM_RANDO_SPARE 55566u            // offsetof(SaveContext, save.shipSaveInfo.rando.rsbsSpare)
#define RSBS_PIN_MM_EVENT_INF 55824u              // offsetof(SaveContext, eventInf)

#endif // RSBS_COMMON_SAVE_LAYOUT_PINS_H
