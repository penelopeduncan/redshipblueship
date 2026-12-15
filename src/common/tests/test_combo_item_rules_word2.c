/**
 * @file test_combo_item_rules_word2.c
 * @brief Locks for the SECOND cross-game rules word and its fourteen keys
 *        (#1169 lane XW2; ADR 0011's 2026-11-04 amendment, ADR 0009 claim 19).
 *
 * Two rows, split by what each one needs:
 *
 *   combo-item-rules-second-word (CTest ComboItemRulesSecondWord, redship tier;
 *   needs the CVar store, so the runner brings up the display-free shared
 *   context first) -- THE WORD. Its carve (offset 925 after #1439's Way of the
 *   Hero record, four bytes, reserved[] from 929; reserved[] is frozen at 64
 *   bytes since save format 6)
 *   and its little-endian codec; the
 *   pinned bit space (OoTMM's seven warp-song extensions at bits 0-6, the seven
 *   shared songs at 7-13, each requiring its extension); the fourteen keys
 *   (OoTMM's names, off by default, exactly 0 or 1) and the resolver (a shared
 *   song without its extension resolves off); THE GATE: an unallocated bit and a
 *   shared song alone (every warp-song rule is offered since #1169 XW14; #1587's
 *   two rules, offered since its stage C, are shared-sun-saria-rule's) are refused by the one
 *   predicate Generate, a seed package's validation and a .redsave load ask, and
 *   from source, Generate asks it before the freeze and the package validation
 *   asks it; the fingerprint (folded only when set, pinned vectors computed
 *   outside the build, every bit moves it); the freeze, the KEEP invalidation,
 *   the creation rollback and retraction; divergence (a frozen word the session
 *   cannot author is named and restored through the keys, a word with a bit this
 *   build does not allocate is refused as another build's; a
 *   session's stray key is put back to a file's "off"); and THE ROUND TRIPS:
 *   the seed package's world record (WorldRecordBytes -> ApplyComboWorld) and a
 *   real .redsave Save/Load carry the word and the second family word, an
 *   offered word loads (with the session's keys unset or equal to it), and another
 *   build's word is refused at load and not quarantined.
 *
 *   rules-off-goldens-unchanged (CTest RulesOffGoldensUnchanged, redship tier,
 *   ROM-free, no CVar store needed) -- INERT. With every second-word rule off
 *   the fingerprint at every generator version, the world hash, the single
 *   bag's coordinator, trim and foolish seeds, the divergence diff and a seed
 *   package's world record are exactly main's: pinned to vectors computed
 *   outside the build with main's formula, and to the pre-XW2 (Ex) entry points.
 *
 * Every key is spelled from the identity prefix rather than as a literal, so
 * the tier-4 classification scan sees only the manifest's spelling.
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE (compiled as C++),
 * like its neighbours; every symbol under test is C-linkage. Helpers carry the
 * Xw2 prefix because every included test file shares one translation unit.
 */

#include "../combo_settings_view.h"
#include "../combo_single_bag.h"
#include "../context.h"
#include "../cvar_shared_keys.h"
#include "../foreign_items.h"
#include "../mm_warp_song_play.h" // #1169 XW12: the warp-song record invariant's legs
#include "../save.h"
#include "../shared_resources.h"
#include "../test_runner.h"
#include "../test_scratch.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>

#ifdef __cplusplus
extern "C" {
#endif
// games/oot/soh/Enhancements/randomizer/SeedPackageSingleExe.cpp: the package's
// world-record copy and its apply, end to end.
int OoT_SeedPackage_WorldRecordRoundTripForTest(const ComboContext* live, ComboContext* outRecordBytes);
#ifdef __cplusplus
}
#endif

static int sXw2Failures;

#define XW2_CHECK(cond, ...)                          \
    do {                                              \
        if (!(cond)) {                                \
            printf("[TEST] FAIL: ");                  \
            printf(__VA_ARGS__);                      \
            printf(" (%s:%d)\n", __FILE__, __LINE__); \
            sXw2Failures++;                           \
        }                                             \
    } while (0)

namespace {

// The identity terms the fingerprint vectors below were computed over (outside
// the build, FNV-1a 32 over main's byte string; the same terms test_combo_settings.c
// and test_cross_item_rules.c pin their vectors with).
const uint32_t kXw2SettingsHash = 0xDEADBEEFu;
const uint32_t kXw2ProfileDigest = 0x0BADF00Du;
const uint32_t kXw2Seed = 0x0169A0FFu;
const char* const kXw2LoadDir = "rsbs_test_combo_item_rules_word2_load";

// The bits, spelled as literals: they are .redsave and seed-package format, so
// the lock states them rather than reading them back from the header under test.
const uint32_t kXw2Soaring = 0x00000001u;       // songSoaringOot
const uint32_t kXw2SharedSoaring = 0x00000080u; // sharedSongSoaring
const uint32_t kXw2SoaringPair = kXw2Soaring | kXw2SharedSoaring;
const uint32_t kXw2Minuet = 0x00000002u; // songMinuetMm (#1169 XW12's invariant legs)

/** The highest bit of the second word no rule of this build takes. Rules are
 *  taken bottom-up (foreign_items.h, "a later rule takes the next free bit"),
 *  so this is the last bit a later build allocates. 0 when the word is full.
 *  Derived rather than spelled (#1587 S1 took bits 14 and 15, the bit these legs
 *  used to spell), so allocating a rule never turns these legs into legs about an
 *  allocated one. */
uint32_t Xw2HighestUnallocatedBit() {
    const uint32_t freeBits = ~(uint32_t)RSBS_XITEM2_ALL_V1;
    for (int b = 31; b >= 0; --b) {
        if ((freeBits & (1u << b)) != 0u) {
            return 1u << b;
        }
    }
    return 0u;
}

/** The lowest bit of the second word no rule of this build takes: the next
 *  bit a later build allocates. 0 when the word is full. */
uint32_t Xw2LowestUnallocatedBit() {
    const uint32_t freeBits = ~(uint32_t)RSBS_XITEM2_ALL_V1;
    for (int b = 0; b < 32; ++b) {
        if ((freeBits & (1u << b)) != 0u) {
            return 1u << b;
        }
    }
    return 0u;
}

/** The index of the single bit @p bit, or -1. */
int Xw2BitIndex(uint32_t bit) {
    for (int b = 0; b < 32; ++b) {
        if (bit == (1u << b)) {
            return b;
        }
    }
    return -1;
}

const uint32_t kXw2Later = Xw2HighestUnallocatedBit(); // another build's rule (#1169 XW14's legs)
const uint32_t kXw2Next = Xw2LowestUnallocatedBit();   // the next rule a later build takes

/** The fourteen keys, in OoTMM's order, with OoTMM's key and option name. */
struct Xw2Key {
    ComboSettingId id;
    uint32_t bit;
    const char* cvarSuffix; // after the identity prefix
    const char* label;      // OoTMM's option name (data.ts)
    const char* rule;       // OoTMM's key (data.ts)
};
const Xw2Key kXw2Keys[] = {
    { COMBO_SETTING_SONG_SOARING_OOT, 0x0001u, "SongSoaringOoT", "Song of Soaring (OoT)", "songSoaringOot" },
    { COMBO_SETTING_SONG_MINUET_MM, 0x0002u, "SongMinuetMM", "Minuet of Forest (MM)", "songMinuetMm" },
    { COMBO_SETTING_SONG_BOLERO_MM, 0x0004u, "SongBoleroMM", "Bolero of Fire (MM)", "songBoleroMm" },
    { COMBO_SETTING_SONG_SERENADE_MM, 0x0008u, "SongSerenadeMM", "Serenade of Water (MM)", "songSerenadeMm" },
    { COMBO_SETTING_SONG_REQUIEM_MM, 0x0010u, "SongRequiemMM", "Requiem of Spirit (MM)", "songRequiemMm" },
    { COMBO_SETTING_SONG_NOCTURNE_MM, 0x0020u, "SongNocturneMM", "Nocturne of Shadow (MM)", "songNocturneMm" },
    { COMBO_SETTING_SONG_PRELUDE_MM, 0x0040u, "SongPreludeMM", "Prelude of Light (MM)", "songPreludeMm" },
    { COMBO_SETTING_SHARED_SONG_SOARING, 0x0080u, "SharedSongSoaring", "Shared Song of Soaring", "sharedSongSoaring" },
    { COMBO_SETTING_SHARED_SONG_MINUET, 0x0100u, "SharedSongMinuet", "Shared Minuet of Forest", "sharedSongMinuet" },
    { COMBO_SETTING_SHARED_SONG_BOLERO, 0x0200u, "SharedSongBolero", "Shared Bolero of Fire", "sharedSongBolero" },
    { COMBO_SETTING_SHARED_SONG_SERENADE, 0x0400u, "SharedSongSerenade", "Shared Serenade of Water",
      "sharedSongSerenade" },
    { COMBO_SETTING_SHARED_SONG_REQUIEM, 0x0800u, "SharedSongRequiem", "Shared Requiem of Spirit",
      "sharedSongRequiem" },
    { COMBO_SETTING_SHARED_SONG_NOCTURNE, 0x1000u, "SharedSongNocturne", "Shared Nocturne of Shadow",
      "sharedSongNocturne" },
    { COMBO_SETTING_SHARED_SONG_PRELUDE, 0x2000u, "SharedSongPrelude", "Shared Prelude of Light", "sharedSongPrelude" },
};

/** Publish a paired identity and freeze the shipped combo record, every
 *  first-word rule off and @p rules2 as the second word, the way
 *  Playthrough_Init stamps a world. */
void Xw2FreezeWorld(uint32_t rules2) {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = kXw2Seed;
    gComboCtx.sharedRandoSettingsHash = kXw2SettingsHash;
    gComboCtx.mmProfileDigest = kXw2ProfileDigest;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    Combo_FreezeComboSettingsEx2(&rec, NULL, rules2);
}

void Xw2SeedShadows(uint8_t fill) {
    Context_InitFrozenStates();
    std::vector<uint8_t> oot(OOT_SAVE_CONTEXT_SIZE, fill);
    std::vector<uint8_t> mm(MM_SAVE_CONTEXT_SIZE, (uint8_t)(fill ^ 0xFFu));
    Context_UpdateShadowCopy(GAME_OOT, oot.data(), oot.size());
    Context_UpdateShadowCopy(GAME_MM, mm.data(), mm.size());
}

void Xw2ClearKeys() {
    if (!Combo_ComboSettingStoreAvailable()) {
        return;
    }
    for (const Xw2Key& k : kXw2Keys) {
        CVarClear(Combo_ComboSettingKey(k.id));
    }
}

/** The text of @p rel under the checkout, or "" when it cannot be read. */
std::string Xw2ReadSource(const char* rel) {
#ifdef RSBS_SOURCE_DIR
    std::ifstream in(std::string(RSBS_SOURCE_DIR) + "/" + rel, std::ios::binary);
    if (!in.good()) {
        return std::string();
    }
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
#else
    (void)rel;
    return std::string();
#endif
}

} // namespace

// ============================================================================
// combo-item-rules-second-word
// ============================================================================

TestResult ComboItemRulesSecondWord_Run(void) {
    printf("[TEST] combo-item-rules-second-word: the second cross-game rules word is a frozen world field folded "
           "into the fingerprint only when set, its fourteen warp-song keys exist and are offered, and the record, "
           "a .redsave and a seed package carry it (#1169 XW2)\n");
    sXw2Failures = 0;
    XW2_CHECK(Combo_ComboSettingStoreAvailable(), "no CVar store: every key leg below would pass on the defaults");
    Combo_ComboItemRules2RevealForTest(0);
    ComboContext_Init();
    Xw2ClearKeys();

    // ---- (0) The carve and the codec ----------------------------------------------
    {
        XW2_CHECK(sizeof(ComboItemRules2Record) == 4u, "sizeof(ComboItemRules2Record) is %u, expected 4",
                  (unsigned)sizeof(ComboItemRules2Record));
        // #1475 then carved the 10-byte MM hint read record (mmHintsRead, 929) after the word,
        // and #1169 XW5 took one byte from the END of reserved[] (1003), so 64 at 939.
        XW2_CHECK(offsetof(ComboContext, comboFillWallets) == 913u && offsetof(ComboContext, comboWoth) == 914u &&
                      offsetof(ComboContext, comboItemRules2) == 925u && offsetof(ComboContext, mmHintsRead) == 929u &&
                      offsetof(ComboContext, reserved) == 939u && sizeof(((ComboContext*)0)->reserved) == 64u,
                  "the second word is at %u and reserved[] is %u bytes at %u; expected 925 (after #1439's 11-byte "
                  "comboWoth at 914), then #1475's read record at 929 and 64 at 939 (#1169 XW5's byte is the tail)",
                  (unsigned)offsetof(ComboContext, comboItemRules2), (unsigned)sizeof(((ComboContext*)0)->reserved),
                  (unsigned)offsetof(ComboContext, reserved));
        XW2_CHECK(sizeof(((ComboContext*)0)->reserved) >= 64u,
                  "reserved[] shrank below its frozen 64 bytes (save format 6, ADR 0009 amendment)");
        XW2_CHECK(offsetof(ComboContext, reserved) + sizeof(((ComboContext*)0)->reserved) == 1003u &&
                      offsetof(ComboContext, mmWarpSongsOwned) == 1003u &&
                      offsetof(ComboContext, trackerAvailCountOoT) == 1004u &&
                      offsetof(ComboContext, trackerAvailOoT) == 1008u,
                  "the carve moved the record behind reserved[] (ends %u, captures at %u, OoT capture at %u): every "
                  ".redsave and every seed package's combo record would be reinterpreted",
                  (unsigned)(offsetof(ComboContext, reserved) + sizeof(((ComboContext*)0)->reserved)),
                  (unsigned)offsetof(ComboContext, trackerAvailCountOoT),
                  (unsigned)offsetof(ComboContext, trackerAvailOoT));

        ComboItemRules2Record r;
        memset(&r, 0xEE, sizeof(r));
        Combo_ComboItemRules2Store(&r, 0x04030201u);
        XW2_CHECK(r.crossItemFlags2[0] == 0x01u && r.crossItemFlags2[1] == 0x02u && r.crossItemFlags2[2] == 0x03u &&
                      r.crossItemFlags2[3] == 0x04u && Combo_ComboItemRules2Word(&r) == 0x04030201u,
                  "the word is not stored little-endian a byte at a time (%02X %02X %02X %02X)",
                  (unsigned)r.crossItemFlags2[0], (unsigned)r.crossItemFlags2[1], (unsigned)r.crossItemFlags2[2],
                  (unsigned)r.crossItemFlags2[3]);
        XW2_CHECK(Combo_ComboItemRules2Word(NULL) == 0u, "a NULL record must read as every rule off");
        ComboContext_Init();
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == 0u && Combo_ComboCrossItemFlags2() == 0u,
                  "a fresh (zero-extended) record must read every second-word rule off");
    }

    // ---- (1) The pinned bit space and validity --------------------------------------
    {
        uint32_t all = 0u;
        for (const Xw2Key& k : kXw2Keys) {
            all |= k.bit;
            XW2_CHECK(strcmp(Combo_ComboItemRule2Name(k.bit), k.rule) == 0, "bit %04X is named '%s', OoTMM's key is %s",
                      (unsigned)k.bit, Combo_ComboItemRule2Name(k.bit), k.rule);
        }
        // The fourteen are bits 0-13; the exact ALL_V1 is pinned by the header's
        // static assert and by shared-sun-saria-rule (#1587 S1 took bits 14-15).
        XW2_CHECK(all == 0x00003FFFu && (RSBS_XITEM2_ALL_V1 & 0x00003FFFu) == 0x00003FFFu,
                  "the fourteen warp-song rules are not bits 0-13 (%08X, ALL_V1 %08X)", (unsigned)all,
                  (unsigned)RSBS_XITEM2_ALL_V1);
        XW2_CHECK(kXw2Later != 0u && (kXw2Later & (uint32_t)RSBS_XITEM2_ALL_V1) == 0u,
                  "the second word is full (no unallocated bit, %08X): these legs need a new free bit",
                  (unsigned)kXw2Later);
        XW2_CHECK(kXw2Next != 0u && (kXw2Next & (uint32_t)RSBS_XITEM2_ALL_V1) == 0u && kXw2Next != kXw2Later,
                  "the second word has fewer than two unallocated bits (lowest %08X, highest %08X): the "
                  "unallocated-bit legs probe both ends of the free range",
                  (unsigned)kXw2Next, (unsigned)kXw2Later);
        XW2_CHECK(RSBS_XITEM2_SONG_SOARING_OOT == kXw2Soaring && RSBS_XITEM2_SHARED_SONG_SOARING == kXw2SharedSoaring &&
                      RSBS_XITEM2_SONG_PRELUDE_MM == 0x40u && RSBS_XITEM2_SHARED_SONG_PRELUDE == 0x2000u,
                  "a warp-song bit moved; they are .redsave format, append-only");
        // Only the warp-song rules: #1587's Sun's and Saria's rules (offered since
        // #1587 stage C) are shared-sun-saria-rule's to pin.
        XW2_CHECK((RSBS_XITEM2_HIDDEN & 0x00003FFFu) == 0u,
                  "since XW14 no warp-song rule is hidden (the seven shared warp songs are offered), not %08X",
                  (unsigned)RSBS_XITEM2_HIDDEN);
        // The rows' predicate (Combo_ComboItemRule2Offered): every one of the
        // fourteen is offered (the Song of Soaring (OoT) since XW12, the six MM
        // ones since XW13, the seven shared songs since XW14, each once its
        // integration row proved its path); no mask of two bits, no unallocated
        // bit and no zero is "a rule". Catches any of the fourteen hidden again.
        for (const Xw2Key& k : kXw2Keys) {
            XW2_CHECK(Combo_ComboItemRule2Offered(k.bit), "%s is not offered; since XW14 every allocated rule is",
                      k.rule);
        }
        // The MM reveal level reads the production mask: the same answers. Catches
        // the level drifting from production (a row passing it would then test a
        // mask no player has).
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_MM_SONGS);
        for (const Xw2Key& k : kXw2Keys) {
            XW2_CHECK(Combo_ComboItemRule2Offered(k.bit),
                      "RSBS_XITEM2_REVEAL_MM_SONGS no longer reads the production mask: %s is not offered", k.rule);
        }
        Combo_ComboItemRules2RevealForTest(0);
        XW2_CHECK(!Combo_ComboItemRule2Offered(0u) && !Combo_ComboItemRule2Offered(kXw2Later) &&
                      !Combo_ComboItemRule2Offered(kXw2SoaringPair),
                  "zero, an unallocated bit or a mask of two bits reads as an offered rule");
        Combo_ComboItemRules2RevealForTest(1);
        XW2_CHECK(Combo_ComboItemRule2Offered(kXw2SharedSoaring) && Combo_ComboItemRule2Offered(0x2000u),
                  "the seam does not reveal the shared rows (the rows test relies on it)");
        Combo_ComboItemRules2RevealForTest(0);
        for (uint32_t b = 0; b < 7u; b++) {
            XW2_CHECK(Combo_ComboItemRule2Requires(1u << (b + 7u)) == (1u << b) &&
                          Combo_ComboItemRule2Requires(1u << b) == 0u,
                      "shared song bit %u must require extension bit %u, and the extension nothing", b + 7u, b);
        }
        XW2_CHECK(Combo_ComboItemRule2Requires(0u) == 0u && Combo_ComboItemRule2Requires(kXw2Later) == 0u &&
                      Combo_ComboItemRule2Requires(kXw2SoaringPair) == 0u,
                  "an unallocated bit or a mask of two bits requires nothing");
        XW2_CHECK(strcmp(Combo_ComboItemRule2Name(kXw2Later), "(unknown)") == 0 &&
                      strcmp(Combo_ComboItemRule2Name(kXw2SoaringPair), "(unknown)") == 0,
                  "an unallocated bit or a mask of two bits has no name");
        XW2_CHECK(Combo_ComboItemRules2Valid(0u) && Combo_ComboItemRules2Valid(kXw2Soaring) &&
                      Combo_ComboItemRules2Valid(kXw2SoaringPair) && Combo_ComboItemRules2Valid(0x3FFFu),
                  "an allocated word with every shared song's extension is a world");
        XW2_CHECK(!Combo_ComboItemRules2Valid(kXw2SharedSoaring) && !Combo_ComboItemRules2Valid(0x0100u),
                  "a SHARED BIT REQUIRES ITS EXTENSION: a shared song alone is not a world");
        XW2_CHECK(!Combo_ComboItemRules2Valid(kXw2Later) && !Combo_ComboItemRules2Valid(kXw2Next),
                  "AN UNALLOCATED BIT IS REFUSED: it is a later build's rule");
    }

    // ---- (2) The keys: OoTMM's names, off by default, exactly 0 or 1 ---------------
    {
        const std::string prefix = RSBS::kComboIdentityKeyPrefix;
        uint32_t keyed = 0u;
        for (const Xw2Key& k : kXw2Keys) {
            XW2_CHECK(Combo_ComboSettingKey(k.id) == prefix + k.cvarSuffix, "the key for %s is %s", k.rule,
                      Combo_ComboSettingKey(k.id));
            XW2_CHECK(strcmp(Combo_ComboSettingLabel(k.id), k.label) == 0, "the %s key is labelled '%s', not '%s'",
                      k.rule, Combo_ComboSettingLabel(k.id), k.label);
            XW2_CHECK(Combo_ComboSettingDefault(k.id) == 0, "%s must ship off (OoTMM's default; no world moves)",
                      k.rule);
            XW2_CHECK(Combo_ComboSettingValueValid(k.id, 0) && Combo_ComboSettingValueValid(k.id, 1) &&
                          !Combo_ComboSettingValueValid(k.id, 2) && !Combo_ComboSettingValueValid(k.id, -1),
                      "%s is not exactly 0 or 1", k.rule);
            XW2_CHECK(Combo_ComboItemRule2BitFor(k.id) == k.bit, "%s authors %08X, not %08X", k.rule,
                      (unsigned)Combo_ComboItemRule2BitFor(k.id), (unsigned)k.bit);
            keyed |= k.bit;
        }
        // This file's keys are the fourteen warp-song rules; every allocated bit
        // (#1587's two included, which shared-sun-saria-rule checks one by one, and
        // #1702's rule) has a key, except the derived markers no key authors
        // (RSBS_XITEM2_DERIVED, #1702 C2).
        XW2_CHECK(keyed == 0x00003FFFu && (Combo_ComboItemRule2KeyedBits() & 0x00003FFFu) == keyed &&
                      Combo_ComboItemRule2KeyedBits() == (RSBS_XITEM2_ALL_V1 & ~RSBS_XITEM2_DERIVED),
                  "the keyed second-word bits are %08X, expected every allocated non-derived bit",
                  (unsigned)Combo_ComboItemRule2KeyedBits());
        XW2_CHECK(Combo_ComboItemRule2BitFor(COMBO_SETTING_SHARED_SONG_TIME) == 0u &&
                      Combo_ComboItemRule2BitFor(COMBO_SETTING_GOAL) == 0u,
                  "a first-word rule or a record field authors no second-word bit");
    }

    // ---- (3) The resolver ------------------------------------------------------------
    {
        XW2_CHECK(Combo_ResolveComboItemRules2() == 0u, "unset keys resolved %08X",
                  (unsigned)Combo_ResolveComboItemRules2());
        XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SHARED_SONG_SOARING, 1) == 1,
                  "the writer refused Shared Song of Soaring before creation");
        XW2_CHECK(Combo_ResolveComboItemRules2() == 0u,
                  "the Shared Song of Soaring without its extension resolved %08X; OoTMM's cond makes it off",
                  (unsigned)Combo_ResolveComboItemRules2());
        XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SONG_SOARING_OOT, 1) == 1,
                  "the writer refused Song of Soaring (OoT) before creation");
        XW2_CHECK(Combo_ResolveComboItemRules2() == kXw2SoaringPair, "both Soaring keys on resolved %08X",
                  (unsigned)Combo_ResolveComboItemRules2());
        ComboItemRulesRecord first;
        Combo_ResolveComboItemRules(&first);
        XW2_CHECK(first.crossItemFlags == 0u, "a second-word key reached the FIRST word (%08X)",
                  (unsigned)first.crossItemFlags);
        Xw2ClearKeys();
    }

    // ---- (4) THE GATE: Generate refuses only a bit this build does not know -----------
    {
        char names[192];
        XW2_CHECK(Combo_ComboItemRules2Refused(0u, names, sizeof(names)) == 0u && names[0] == '\0',
                  "a word with every rule off is refused ('%s')", names);
        for (const Xw2Key& k : kXw2Keys) {
            const uint32_t word = k.bit | Combo_ComboItemRule2Requires(k.bit);
            const uint32_t refused = Combo_ComboItemRules2Refused(word, names, sizeof(names));
            // Every rule with its requirement is offered since XW14, so Generate
            // takes it (a shared song with its extension included).
            XW2_CHECK(refused == 0u && names[0] == '\0', "since XW14 %s is offered, yet it is refused ('%s')", k.rule,
                      names);
        }
        // The MM reveal level (the production mask): the same answers.
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_MM_SONGS);
        for (const Xw2Key& k : kXw2Keys) {
            const uint32_t word = k.bit | Combo_ComboItemRule2Requires(k.bit);
            const uint32_t refused = Combo_ComboItemRules2Refused(word, names, sizeof(names));
            XW2_CHECK(refused == 0u && names[0] == '\0', "under RSBS_XITEM2_REVEAL_MM_SONGS %s refused %08X ('%s')",
                      k.rule, (unsigned)refused, names);
        }
        Combo_ComboItemRules2RevealForTest(0);
        // The creation's own question, over the session's resolution. (i) The
        // Song of Soaring (OoT) alone: offered, Generate proceeds.
        XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SONG_SOARING_OOT, 1) == 1, "the writer refused the key");
        uint32_t refused = Combo_ComboItemRules2Refused(Combo_ResolveComboItemRules2(), names, sizeof(names));
        printf("[TEST] (4) Generate with Song of Soaring (OoT) set: refused %08X (%s)\n", (unsigned)refused, names);
        XW2_CHECK(Combo_ResolveComboItemRules2() == kXw2Soaring && refused == 0u,
                  "GENERATE MUST TAKE AN OFFERED RULE: resolved %08X, refused %08X ('%s')",
                  (unsigned)Combo_ResolveComboItemRules2(), (unsigned)refused, names);
        Xw2ClearKeys();
        // (ii) A stray SHARED key without its extension (set out of band): the
        // resolver drops it (OoTMM's cond), so Generate proceeds with the bit 0.
        XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SHARED_SONG_SOARING, 1) == 1, "the writer refused the key");
        refused = Combo_ComboItemRules2Refused(Combo_ResolveComboItemRules2(), names, sizeof(names));
        XW2_CHECK(Combo_ResolveComboItemRules2() == 0u && refused == 0u,
                  "a stray shared key without its extension resolved %08X and refused %08X; OoTMM's cond drops it",
                  (unsigned)Combo_ResolveComboItemRules2(), (unsigned)refused);
        // (iii) The shared key with its extension: offered since XW14, so Generate
        // takes both Soaring rules.
        XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SONG_SOARING_OOT, 1) == 1, "the writer refused the key");
        refused = Combo_ComboItemRules2Refused(Combo_ResolveComboItemRules2(), names, sizeof(names));
        printf("[TEST] (4) Generate with both Soaring keys set: refused %08X (%s)\n", (unsigned)refused, names);
        XW2_CHECK(Combo_ResolveComboItemRules2() == kXw2SoaringPair && refused == 0u && names[0] == '\0',
                  "GENERATE MUST TAKE THE OFFERED SHARED SONG OF SOARING: resolved %08X, refused %08X ('%s')",
                  (unsigned)Combo_ResolveComboItemRules2(), (unsigned)refused, names);
        Xw2ClearKeys();

        // Revealed (a no-op since XW14): the allocated rules pass, validity still holds.
        Combo_ComboItemRules2RevealForTest(1);
        XW2_CHECK(Combo_ComboItemRules2Refused(kXw2SoaringPair, names, sizeof(names)) == 0u,
                  "once revealed, a valid word must be creatable ('%s')", names);
        XW2_CHECK(Combo_ComboItemRules2Refused(kXw2SharedSoaring, names, sizeof(names)) == kXw2SharedSoaring &&
                      strcmp(names, "sharedSongSoaring") == 0,
                  "a shared song without its extension is refused even revealed ('%s')", names);
        char laterName[16];
        snprintf(laterName, sizeof(laterName), "bit %d", Xw2BitIndex(kXw2Later));
        XW2_CHECK(Combo_ComboItemRules2Refused(kXw2Later | kXw2Soaring, names, sizeof(names)) == kXw2Later &&
                      strcmp(names, laterName) == 0,
                  "an unallocated bit is refused, named by position ('%s', want '%s')", names, laterName);
        Combo_ComboItemRules2RevealForTest(0);

        // From source: Generate asks before it freezes, and the seed package's
        // validation asks too. (Playthrough_Init needs ROMs; its wiring is
        // checked here, its predicate above.)
#ifdef RSBS_SOURCE_DIR
        const std::string gen = Xw2ReadSource("games/oot/soh/Enhancements/randomizer/3drando/playthrough.cpp");
        const size_t gate = gen.find("Combo_ComboItemRules2Refused(rsbsItemRules2");
        const size_t freeze =
            gen.find("Combo_FreezeComboSettingsEx2(&comboSettings, &comboItemRules, rsbsFrozenRules2)");
        const size_t progress = gen.find("Combo_GenProgress_Begin();");
        XW2_CHECK(!gen.empty() && gate != std::string::npos && freeze != std::string::npos &&
                      progress != std::string::npos && gate < progress && progress < freeze,
                  "Playthrough_Init does not refuse the hidden rules before anything is frozen (gate %zu, progress "
                  "%zu, freeze %zu)",
                  gate, progress, freeze);
        const std::string pkg = Xw2ReadSource("games/oot/soh/Enhancements/randomizer/SeedPackageSingleExe.cpp");
        XW2_CHECK(!pkg.empty() && pkg.find("Combo_ComboItemRules2Refused(rules2") != std::string::npos &&
                      pkg.find("memcpy(&rec->comboItemRules2, &live.comboItemRules2") != std::string::npos &&
                      pkg.find("records.comboItemRules2 = rec.comboItemRules2;") != std::string::npos,
                  "the seed package does not copy, apply and validate the second rules word");
        // #1169 XW12: the warp-song record invariant at the two entries no ROM-free
        // row can drive end to end, each searched INSIDE the function it claims:
        // the package's Validate asks it after the refused-rules check and before
        // returning OK, and OoT's creation tail fails on it after the freeze.
        {
            const size_t vBegin = pkg.find("int Validate(const rsbs::seedpkg::Entries& entries");
            const size_t vEnd =
                vBegin == std::string::npos ? std::string::npos : pkg.find("\nvoid ApplyComboWorld", vBegin);
            const size_t vRefused = vBegin == std::string::npos
                                        ? std::string::npos
                                        : pkg.find("Combo_ComboItemRules2Refused(rules2", vBegin);
            const size_t vRecord = vBegin == std::string::npos
                                       ? std::string::npos
                                       : pkg.find("Combo_MMWarpSongRecordBroken(rules2, &rec.comboOoTWarps)", vBegin);
            XW2_CHECK(vBegin != std::string::npos && vEnd != std::string::npos && vRefused != std::string::npos &&
                          vRecord != std::string::npos && vRefused < vRecord && vRecord < vEnd,
                      "the seed package's Validate does not refuse an MM warp-song rule with no PRESENT record (begin "
                      "%zu, refused %zu, record %zu, end %zu)",
                      vBegin, vRefused, vRecord, vEnd);
            const std::string fis = Xw2ReadSource("games/oot/soh/Enhancements/randomizer/ForeignItemsSingleExe.cpp");
            const size_t fBegin = fis.find("extern \"C\" int OoT_Creation_FinishPairedHalf(int writeSpoiler) {");
            const size_t fEnd = fBegin == std::string::npos ? std::string::npos : fis.find("\n}\n", fBegin);
            const size_t fFreeze = fBegin == std::string::npos
                                       ? std::string::npos
                                       : fis.find("OoT_Creation_FreezeWarpSongRecord() != 0 &&", fBegin);
            const size_t fFail = fBegin == std::string::npos ? std::string::npos : fis.find("return -3;", fBegin);
            XW2_CHECK(fBegin != std::string::npos && fEnd != std::string::npos && fFreeze != std::string::npos &&
                          fFail != std::string::npos && fFreeze < fFail && fFail < fEnd,
                      "OoT_Creation_FinishPairedHalf does not fail (-3) when the record cannot be frozen with an MM "
                      "warp-song rule on (begin %zu, freeze %zu, fail %zu, end %zu)",
                      fBegin, fFreeze, fFail, fEnd);
        }
#else
        XW2_CHECK(false, "RSBS_SOURCE_DIR is undefined: the Generate and package wiring cannot be checked");
#endif
    }

    // ---- (5) THE FINGERPRINT: folded only when set -----------------------------------
    {
        ComboSettingsRecord rec;
        Combo_ComboSettingsDefaults(&rec);
        // Computed outside the build: canonical(defaults) ':' LE32(DEADBEEF) ':'
        // LE32(0BADF00D) [ '%' LE32(word) ] [ ':' LE32(version) ], FNV-1a 32.
        XW2_CHECK(Combo_ComputeComboSettingsHashForGeneratorEx2(&rec, NULL, kXw2SoaringPair, kXw2SettingsHash,
                                                                kXw2ProfileDigest, 0u) == 0xC5D0FBFBu &&
                      Combo_ComputeComboSettingsHashForGeneratorEx2(&rec, NULL, kXw2SoaringPair, kXw2SettingsHash,
                                                                    kXw2ProfileDigest, 4u) == 0xE59A4747u,
                  "the Soaring pair's fingerprint moved off its vectors (v0 %08X, v4 %08X)",
                  (unsigned)Combo_ComputeComboSettingsHashForGeneratorEx2(&rec, NULL, kXw2SoaringPair, kXw2SettingsHash,
                                                                          kXw2ProfileDigest, 0u),
                  (unsigned)Combo_ComputeComboSettingsHashForGeneratorEx2(&rec, NULL, kXw2SoaringPair, kXw2SettingsHash,
                                                                          kXw2ProfileDigest, 4u));
        // Beside a first-word record (test_cross_item_rules.c's ON record): the
        // second word's term comes after the first's, before the label.
        ComboItemRulesRecord on;
        memset(&on, 0, sizeof(on));
        on.crossItemFlags = 0x00000825u;
        on.blastMaskCooldown = (uint8_t)RSBS_BLAST_COOLDOWN_SHORT;
        XW2_CHECK(Combo_ComputeComboSettingsHashForGeneratorEx2(&rec, &on, kXw2SoaringPair, kXw2SettingsHash,
                                                                kXw2ProfileDigest, 0u) == 0x77069218u &&
                      Combo_ComputeComboSettingsHashForGeneratorEx2(&rec, &on, kXw2SoaringPair, kXw2SettingsHash,
                                                                    kXw2ProfileDigest, 4u) == 0xDC05C1A2u,
                  "both words' fingerprint moved off its vectors");
        static const uint32_t kPerBitV4[14] = {
            0x89FAC0C7u, 0x3E168D92u, 0x415C0378u, 0x9DC96CCCu, 0x7D3E0F04u, 0x10850754u, 0xEB6ABB74u,
            0x993A7EB4u, 0xC9C301A9u, 0xDCD2CD8Eu, 0x71CA8AC8u, 0x91ED73BCu, 0x929C0DC4u, 0x3B4104D4u,
        };
        const uint32_t base =
            Combo_ComputeComboSettingsHashForGeneratorEx2(&rec, NULL, 0u, kXw2SettingsHash, kXw2ProfileDigest, 4u);
        for (uint32_t b = 0; b < 14u; b++) {
            const uint32_t h = Combo_ComputeComboSettingsHashForGeneratorEx2(&rec, NULL, 1u << b, kXw2SettingsHash,
                                                                             kXw2ProfileDigest, 4u);
            XW2_CHECK(h == kPerBitV4[b] && h != base, "bit %u alone gives %08X, expected %08X (and not the base)", b,
                      (unsigned)h, (unsigned)kPerBitV4[b]);
        }
        // Every version this build knows recognizes a ruled fingerprint; the
        // word-blind check does not, so a load that read the record but not the
        // word would call a healthy world damaged.
        const uint32_t stamped =
            Combo_ComputeComboSettingsHashEx2(&rec, NULL, kXw2SoaringPair, kXw2SettingsHash, kXw2ProfileDigest);
        XW2_CHECK(Combo_ComboSettingsHashGeneratorVersionEx2(&rec, NULL, kXw2SoaringPair, kXw2SettingsHash,
                                                             kXw2ProfileDigest,
                                                             stamped) == (int)RSBS_GENERATOR_VERSION &&
                      Combo_ComboSettingsHashGeneratorVersionEx2(&rec, NULL, kXw2SoaringPair, kXw2SettingsHash,
                                                                 kXw2ProfileDigest, 0xC5D0FBFBu) == 0,
                  "a ruled fingerprint must verify at this generator and at the legacy formula");
        XW2_CHECK(Combo_ComboSettingsHashGeneratorVersionEx(&rec, NULL, kXw2SettingsHash, kXw2ProfileDigest, stamped) <
                      0,
                  "the word-blind check reproduced a fingerprint stamped over the second word");
    }

    // ---- (6) The freeze, the KEEP set, the rollback and the retraction ---------------
    {
        Xw2FreezeWorld(kXw2SoaringPair);
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == kXw2SoaringPair &&
                      Combo_ComboCrossItemFlags2() == kXw2SoaringPair &&
                      Combo_ComboCrossItemRule2(RSBS_XITEM2_SHARED_SONG_SOARING) &&
                      !Combo_ComboCrossItemRule2(RSBS_XITEM2_SONG_MINUET_MM),
                  "FreezeComboSettingsEx2 must store the word and the frozen accessors read it");
        XW2_CHECK(gComboCtx.comboSettingsHash == 0x264B438Bu && Combo_ComboSettingsWorldHash() == 0xC5D0FBFBu,
                  "the stamp is %08X and the world hash %08X; expected 264B438B (v8) and C5D0FBFB (v0, the bag's)",
                  (unsigned)gComboCtx.comboSettingsHash, (unsigned)Combo_ComboSettingsWorldHash());
        XW2_CHECK((Combo_ComboSettingsDivergence() & RSBS_COMBO_DIVERGE_FINGERPRINT) == 0u,
                  "a freshly frozen word does not reproduce its own fingerprint");
        Context_InvalidateSessionState(RSBS_SEED_STAMP_KEEP);
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == kXw2SoaringPair &&
                      gComboCtx.comboSettingsHash == 0x264B438Bu,
                  "the file-create invalidation dropped the second word while keeping the fingerprint over it");
        Context_InvalidateSessionState(RSBS_SEED_STAMP_DROP);
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == 0u && Combo_ComboCrossItemFlags2() == 0u,
                  "a DROP invalidation must drop the word with the record");

        // The plain Ex freeze is every second-word rule off, whatever was resident.
        Xw2FreezeWorld(kXw2SoaringPair);
        ComboSettingsRecord rec;
        Combo_ComboSettingsDefaults(&rec);
        Combo_FreezeComboSettingsEx(&rec, NULL);
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == 0u,
                  "Combo_FreezeComboSettingsEx kept a stale second word");

        // The creation's two failure exits.
        Xw2FreezeWorld(0u);
        ComboCreationRecords prior;
        memset(&prior, 0xEE, sizeof(prior));
        Combo_SnapshotCreationRecords(&prior);
        XW2_CHECK(Combo_ComboItemRules2Word(&prior.comboItemRules2) == 0u, "the snapshot did not take the word");
        Combo_FreezeComboSettingsEx2(&rec, NULL, kXw2SoaringPair);
        Combo_RestoreCreationRecords(&prior);
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == 0u &&
                      gComboCtx.comboSettingsHash == prior.comboSettingsHash &&
                      (Combo_ComboSettingsDivergence() & RSBS_COMBO_DIVERGE_FINGERPRINT) == 0u,
                  "the creation rollback left the failed generation's second word behind");
        Xw2FreezeWorld(kXw2SoaringPair);
        Combo_RetractCreationRecords();
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == 0u,
                  "the creation retraction left the second word behind an ABSENT record");
        ComboContext_Init();
    }

    // ---- (7) Divergence and the frozen-record restore ---------------------------------
    {
        Xw2ClearKeys();
        Xw2FreezeWorld(kXw2SoaringPair);
        const uint32_t bits = Combo_ComboSettingsDivergence();
        char fields[192];
        Combo_ComboSettingsDivergenceDescribe(bits, fields, sizeof(fields));
        printf("[TEST] (7) a Soaring world under a session with no key: %08X (%s)\n", (unsigned)bits, fields);
        XW2_CHECK(bits == RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS && !Combo_ComboSettingsDivergenceIsDamage(bits),
                  "the session diff is %08X; a frozen word this session would not freeze is named, not damage",
                  (unsigned)bits);
        const uint32_t frozen2 = Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2);
        // Offered since XW14: the Soaring pair is restorable on the production mask.
        XW2_CHECK(Combo_ComboSettingsUnrestorableBitsEx2(&gComboCtx.comboItemRules, frozen2, bits) == 0u &&
                      Combo_ComboSettingsCanRestoreLiveEx2(&gComboCtx.comboSettings, &gComboCtx.comboItemRules, frozen2,
                                                           &gComboCtx.comboTriforce, bits) == 1,
                  "since XW14 a file with both Soaring rules on must be restorable, not refused as another build's");
        // The keys put the file's word back, by name, in OoTMM's order (the seam
        // is a no-op since XW14).
        Combo_ComboItemRules2RevealForTest(1);
        char names[192];
        ComboSettingsKeyUndo undo;
        const int ok = Combo_ComboSettingsRestoreLiveEx2(&gComboCtx.comboSettings, &gComboCtx.comboItemRules, frozen2,
                                                         &gComboCtx.comboTriforce, bits, names, sizeof(names), &undo);
        printf("[TEST] (7) revealed restore: %d (%s)\n", ok, names);
        XW2_CHECK(ok == 1 && strcmp(names, "Song of Soaring (OoT), Shared Song of Soaring") == 0,
                  "the restore wrote '%s', not the two Soaring rows", names);
        XW2_CHECK(Combo_ComboSettingsDivergence() == 0u, "after the restore the pair still diverges by %08X",
                  (unsigned)Combo_ComboSettingsDivergence());
        Combo_ComboSettingsRestoreUndo(&undo);
        XW2_CHECK(!Combo_ComboSettingIsExplicit(COMBO_SETTING_SONG_SOARING_OOT) &&
                      !Combo_ComboSettingIsExplicit(COMBO_SETTING_SHARED_SONG_SOARING),
                  "the undo did not put the keys back to unset");
        Combo_ComboItemRules2RevealForTest(0);

        // A word flipped after the stamp: the record and the hash name different worlds.
        Combo_ComboItemRules2Store(&gComboCtx.comboItemRules2, kXw2Soaring);
        XW2_CHECK((Combo_ComboSettingsDivergence() & RSBS_COMBO_DIVERGE_FINGERPRINT) != 0u,
                  "a second word changed after the stamp must be FINGERPRINT damage");

        // A session's stray key against a file with every rule off: put back to
        // the file's "off", hidden or not (frozen wins at load, #781).
        Xw2FreezeWorld(0u);
        XW2_CHECK(Combo_ComboSettingsDivergence() == 0u, "a rules-off world under an unset session diverges");
        ComboContext_Init();
        XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SONG_MINUET_MM, 1) == 1, "the writer refused the stray key");
        Xw2FreezeWorld(0u);
        const uint32_t stray = Combo_ComboSettingsDivergence();
        XW2_CHECK(stray == RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS &&
                      Combo_ComboSettingsUnrestorableBitsEx2(&gComboCtx.comboItemRules, 0u, stray) == 0u,
                  "a stray second-word key against a rules-off file must be a restorable divergence (%08X)",
                  (unsigned)stray);
        const int back = Combo_ComboSettingsRestoreLiveEx2(&gComboCtx.comboSettings, &gComboCtx.comboItemRules, 0u,
                                                           &gComboCtx.comboTriforce, stray, names, sizeof(names), NULL);
        XW2_CHECK(back == 1 && strcmp(names, "Minuet of Forest (MM)") == 0 &&
                      Combo_ComboSettingResolved(COMBO_SETTING_SONG_MINUET_MM) == 0 &&
                      Combo_ComboSettingsDivergence() == 0u,
                  "the stray key was not put back to the file's off (%d, '%s')", back, names);

        // The session's keys EQUAL to the file's word: since XW14 no divergence
        // at all (the arrival and the load take it).
        Xw2ClearKeys();
        ComboContext_Init();
        XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SONG_SOARING_OOT, 1) == 1 &&
                      Combo_ComboSettingSet(COMBO_SETTING_SHARED_SONG_SOARING, 1) == 1,
                  "the writers refused the Soaring keys before the freeze");
        Xw2FreezeWorld(kXw2SoaringPair);
        XW2_CHECK(Combo_ResolveComboItemRules2() == kXw2SoaringPair,
                  "the session resolves %08X, not the file's word: the leg below would not test equal keys",
                  (unsigned)Combo_ResolveComboItemRules2());
        const uint32_t keyed = Combo_ComboSettingsDivergence();
        printf("[TEST] (7) a Soaring world under the same keys: %08X\n", (unsigned)keyed);
        XW2_CHECK(keyed == 0u,
                  "OFFERED UNDER EQUAL KEYS: the arrival diff is %08X; a Soaring-pair world under its own keys must "
                  "not diverge",
                  (unsigned)keyed);
        // Revealed, the same keys and the same world: no divergence at all.
        Combo_ComboItemRules2RevealForTest(1);
        XW2_CHECK(Combo_ComboSettingsDivergence() == 0u,
                  "revealed, a Soaring world under its own keys diverges by %08X",
                  (unsigned)Combo_ComboSettingsDivergence());
        Combo_ComboItemRules2RevealForTest(0);
        Xw2ClearKeys();
        ComboContext_Init();

        // (7b) #1169 XW12: an OFFERED extension, no seam. Under unset keys the
        // divergence is restorable and the restore names the row; under equal keys
        // there is none. Catches the extension left in the hidden mask, or a
        // restore probe that still refuses every second-word bit.
        Xw2FreezeWorld(kXw2Soaring);
        const uint32_t ext = Combo_ComboSettingsDivergence();
        const uint32_t ext2 = Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2);
        XW2_CHECK(ext == RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS &&
                      Combo_ComboSettingsUnrestorableBitsEx2(&gComboCtx.comboItemRules, ext2, ext) == 0u &&
                      Combo_ComboSettingsCanRestoreLiveEx2(&gComboCtx.comboSettings, &gComboCtx.comboItemRules, ext2,
                                                           &gComboCtx.comboTriforce, ext) == 1,
                  "a Song of Soaring (OoT) world under unset keys diverges %08X and is not restorable without the "
                  "seam: XW12 offers the rule",
                  (unsigned)ext);
        ComboSettingsKeyUndo extUndo;
        const int extOk =
            Combo_ComboSettingsRestoreLiveEx2(&gComboCtx.comboSettings, &gComboCtx.comboItemRules, ext2,
                                              &gComboCtx.comboTriforce, ext, names, sizeof(names), &extUndo);
        printf("[TEST] (7b) offered restore, no seam: %d (%s)\n", extOk, names);
        XW2_CHECK(extOk == 1 && strcmp(names, "Song of Soaring (OoT)") == 0 && Combo_ComboSettingsDivergence() == 0u,
                  "the offered restore wrote '%s' (%d) and left %08X", names, extOk,
                  (unsigned)Combo_ComboSettingsDivergence());
        Xw2ClearKeys();
        ComboContext_Init();

        // (7c) #1169 XW14: ANOTHER BUILD'S WORLD (a bit this build does not
        // allocate) still diverges at the arrival and is unrestorable. Catches a
        // refusal that disappeared with the hidden mask.
        Xw2FreezeWorld(kXw2Later);
        const uint32_t later = Combo_ComboSettingsDivergence();
        XW2_CHECK(later == RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS &&
                      Combo_ComboSettingsUnrestorableBitsEx2(&gComboCtx.comboItemRules, kXw2Later, later) ==
                          RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS &&
                      Combo_ComboSettingsCanRestoreLiveEx2(&gComboCtx.comboSettings, &gComboCtx.comboItemRules,
                                                           kXw2Later, &gComboCtx.comboTriforce, later) == 0,
                  "another build's word %08X diverges %08X and is not refused as unrestorable", (unsigned)kXw2Later,
                  (unsigned)later);
        Xw2ClearKeys();
        ComboContext_Init();
    }

    // ---- (8) THE SEED PACKAGE: the world record carries the word ---------------------
    {
        Xw2FreezeWorld(kXw2SoaringPair);
        gComboCtx.sharedFamilyOwned = 0x5u; // session state the record must NOT carry
        ComboContext live;
        memcpy(&live, &gComboCtx, sizeof(live));
        ComboContext_Init();
        ComboContext* carried = new ComboContext;
        memset(carried, 0xEE, sizeof(*carried));
        const int rt = OoT_SeedPackage_WorldRecordRoundTripForTest(&live, carried);
        XW2_CHECK(rt == 1 && Combo_ComboItemRules2Word(&carried->comboItemRules2) == kXw2SoaringPair &&
                      carried->sharedFamilyOwned == 0u,
                  "placement/combo-context.bin carries word %08X (family bits %08X); expected the world's %08X and "
                  "no session state",
                  (unsigned)Combo_ComboItemRules2Word(&carried->comboItemRules2), (unsigned)carried->sharedFamilyOwned,
                  (unsigned)kXw2SoaringPair);
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == kXw2SoaringPair &&
                      gComboCtx.comboSettingsHash == 0x264B438Bu &&
                      Combo_ComboSettingsHashGeneratorVersionEx2(
                          &gComboCtx.comboSettings, &gComboCtx.comboItemRules,
                          Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2), gComboCtx.sharedRandoSettingsHash,
                          gComboCtx.mmProfileDigest, gComboCtx.comboSettingsHash) == (int)RSBS_GENERATOR_VERSION,
                  "ApplyComboWorld did not bind the package's second word with the fingerprint over it");
        delete carried;
        ComboContext_Init();
    }

    // ---- (9) THE .redsave: carried, loaded and restored, another build's refused --
    {
        rsbs::SaveManager& mgr = rsbs::SaveManager::Instance();
        const std::string priorSaveDir = std::filesystem::path(mgr.SlotPath(0)).parent_path().string();
        mgr.SetSaveDirectory(rsbs::test::ScratchDir(kXw2LoadDir).string());

        // Offered since XW14, the keys unset: the Soaring-pair world loads.
        Xw2ClearKeys();
        RsbsSave_ResetSlotSessionState();
        mgr.DeleteSave(0);
        ComboContext_Init();
        Xw2SeedShadows(0x69u);
        Xw2FreezeWorld(kXw2SoaringPair);
        Xw2SeedShadows(0x69u);
        // #1169 XW14: the shared Song of Soaring's family owned, so the revealed
        // loads below prove gComboCtx.sharedFamilyOwned2 rides the .redsave (every
        // load starts from ComboContext_Init, which zeroes it).
        gComboCtx.sharedFamilyOwned2 = kXw2SharedSoaring;
        XW2_CHECK(mgr.Save(0), "Save(0) failed for the Soaring file");
        RsbsSave_ResetSlotSessionState();
        ComboContext_Init();
        const bool hiddenLoaded = mgr.Load(0);
        printf("[TEST] (9) offered, keys unset: loaded %d, quarantine %d, file present %d (expected 1, 0, 1)\n",
               hiddenLoaded ? 1 : 0, RsbsSave_HasQuarantine(0), RsbsSave_HasSave(0));
        XW2_CHECK(hiddenLoaded && Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == kXw2SoaringPair,
                  "since XW14 a file with both Soaring rules on did not load on the production mask");
        XW2_CHECK(RsbsSave_HasQuarantine(0) == 0 && RsbsSave_HasSave(0) == 1, "the loaded .redsave moved");
        Xw2ClearKeys();
        ComboContext_Init(); // the writer refuses a key while the loaded world is frozen

        // The session's keys the file's: it loads, the word resident.
        XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SONG_SOARING_OOT, 1) == 1 &&
                      Combo_ComboSettingSet(COMBO_SETTING_SHARED_SONG_SOARING, 1) == 1,
                  "the writers refused the keys before the keyed load");
        RsbsSave_ResetSlotSessionState();
        ComboContext_Init();
        const bool hiddenKeyedLoaded = mgr.Load(0);
        printf("[TEST] (9) offered, keys equal to the file's: loaded %d, quarantine %d, file present %d, resident "
               "word %08X (expected 1, 0, 1, 00000081)\n",
               hiddenKeyedLoaded ? 1 : 0, RsbsSave_HasQuarantine(0), RsbsSave_HasSave(0),
               (unsigned)Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2));
        XW2_CHECK(hiddenKeyedLoaded && Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == kXw2SoaringPair,
                  "since XW14 a file with both Soaring rules on did not load under keys equal to it");
        XW2_CHECK(RsbsSave_HasQuarantine(0) == 0 && RsbsSave_HasSave(0) == 1, "the loaded .redsave moved");
        Xw2ClearKeys();
        ComboContext_Init(); // the writer refuses a key while the loaded world is frozen

        // The session's keys the file's (the seam a no-op since XW14): the word
        // round-trips exactly.
        Combo_ComboItemRules2RevealForTest(1);
        XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SONG_SOARING_OOT, 1) == 1 &&
                      Combo_ComboSettingSet(COMBO_SETTING_SHARED_SONG_SOARING, 1) == 1,
                  "the writers refused the keys before the load");
        RsbsSave_ResetSlotSessionState();
        ComboContext_Init();
        const bool keyedLoaded = mgr.Load(0);
        XW2_CHECK(keyedLoaded && Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == kXw2SoaringPair &&
                      gComboCtx.comboSettingsHash == 0x264B438Bu && Combo_ComboSettingsDivergence() == 0u,
                  "THE .redsave ROUND TRIP: loaded %d, word %08X, fingerprint %08X", keyedLoaded ? 1 : 0,
                  (unsigned)Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2),
                  (unsigned)gComboCtx.comboSettingsHash);
        // #1169 XW14: the second family word round-trips with the world. Catches a
        // load that drops or zero-extends it, which would make a shared warp song
        // learnt before the save unknown in the other game after the load.
        XW2_CHECK(keyedLoaded && gComboCtx.sharedFamilyOwned2 == kXw2SharedSoaring,
                  "THE SHARED FAMILY WORD did not survive Save/Load: owned2 %08X after the load, want %08X",
                  (unsigned)gComboCtx.sharedFamilyOwned2, (unsigned)kXw2SharedSoaring);

        // The session's keys unset: frozen wins at load, the keys come back.
        Xw2ClearKeys();
        RsbsSave_ResetSlotSessionState();
        ComboContext_Init();
        const bool restoredLoaded = mgr.Load(0);
        XW2_CHECK(restoredLoaded && Combo_ComboSettingResolved(COMBO_SETTING_SONG_SOARING_OOT) == 1 &&
                      Combo_ComboSettingResolved(COMBO_SETTING_SHARED_SONG_SOARING) == 1 &&
                      Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == kXw2SoaringPair,
                  "the load did not restore the file's warp-song keys (loaded %d)", restoredLoaded ? 1 : 0);
        Combo_ComboItemRules2RevealForTest(0);

        // (9b) #1169 XW12: a Song of Soaring (OoT) file, NO seam, keys unset: it
        // loads (the rule is offered) and the load restores its key.
        Xw2ClearKeys();
        RsbsSave_ResetSlotSessionState();
        mgr.DeleteSave(0);
        ComboContext_Init();
        Xw2SeedShadows(0x69u);
        Xw2FreezeWorld(kXw2Soaring);
        Xw2SeedShadows(0x69u);
        XW2_CHECK(mgr.Save(0), "Save(0) failed for the Song of Soaring (OoT) file");
        RsbsSave_ResetSlotSessionState();
        ComboContext_Init();
        const bool offeredLoaded = mgr.Load(0);
        printf("[TEST] (9b) offered, no seam: loaded %d, key %d, word %08X (expected 1, 1, 00000001)\n",
               offeredLoaded ? 1 : 0, Combo_ComboSettingResolved(COMBO_SETTING_SONG_SOARING_OOT),
               (unsigned)Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2));
        XW2_CHECK(offeredLoaded && Combo_ComboSettingResolved(COMBO_SETTING_SONG_SOARING_OOT) == 1 &&
                      Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == kXw2Soaring,
                  "A SONG OF SOARING (OoT) FILE DID NOT LOAD WITHOUT THE SEAM, or its key was not restored");

        // (10) #1169 XW12: THE WARP-SONG RECORD INVARIANT at load. A Minuet of
        // Forest (MM) file whose record is UNSET is refused, intact, not
        // quarantined; the same file with a PRESENT record loads. The session's
        // key EQUALS the file's word, so nothing else diverges: the pair tells the
        // guard from its absence (without the check the UNSET file loads too, and
        // its arrival diff is 0). The six MM extensions are offered since XW13, so
        // the leg runs on the production mask: the PRESENT file loading is what
        // tells the record guard from the hidden gate (which would refuse both).
        for (int present = 0; present < 2; present++) {
            // The context still holds the world the last leg loaded, and the
            // writer refuses every key while a world is frozen: forget it first.
            ComboContext_Init();
            Xw2ClearKeys();
            XW2_CHECK(Combo_ComboSettingSet(COMBO_SETTING_SONG_MINUET_MM, 1) == 1,
                      "the writer refused Minuet of Forest (MM)");
            RsbsSave_ResetSlotSessionState();
            mgr.DeleteSave(0);
            ComboContext_Init();
            Xw2SeedShadows(0x69u);
            Xw2FreezeWorld(kXw2Minuet);
            if (present != 0) {
                (void)Combo_OoTWarpRecord_Build(&gComboCtx.comboOoTWarps, false, false, NULL, NULL);
            }
            const int status = Combo_OoTWarpRecord_Status();
            // The arrival's half: the resident pair breaks the invariant only UNSET.
            const uint32_t arrival = Combo_ComboSettingsDivergence();
            XW2_CHECK(present != 0
                          ? (status == COMBO_OOT_WARP_REC_PRESENT && arrival == 0u)
                          : (status == COMBO_OOT_WARP_REC_UNSET && arrival == RSBS_COMBO_DIVERGE_CROSS_ITEM_FLAGS),
                      "the %s record: status %d, arrival diff %08X (an UNSET record with the Minuet on must diverge)",
                      present != 0 ? "PRESENT" : "UNSET", status, (unsigned)arrival);
            Xw2SeedShadows(0x69u);
            XW2_CHECK(mgr.Save(0), "Save(0) failed for the Minuet file");
            std::vector<uint8_t> before;
            {
                std::ifstream in(mgr.SlotPath(0), std::ios::binary);
                before.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            }
            RsbsSave_ResetSlotSessionState();
            ComboContext_Init();
            const bool loaded = mgr.Load(0);
            std::vector<uint8_t> after;
            {
                std::ifstream in(mgr.SlotPath(0), std::ios::binary);
                after.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
            }
            printf("[TEST] (10) Minuet file, record %s: loaded %d, quarantine %d, bytes untouched %d\n",
                   present != 0 ? "PRESENT" : "UNSET", loaded ? 1 : 0, RsbsSave_HasQuarantine(0),
                   (!before.empty() && before == after) ? 1 : 0);
            if (present != 0) {
                XW2_CHECK(loaded && Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == kXw2Minuet &&
                              Combo_OoTWarpRecord_Status() == COMBO_OOT_WARP_REC_PRESENT,
                          "a Minuet of Forest (MM) file WITH its record did not load");
            } else {
                XW2_CHECK(!loaded && RsbsSave_HasQuarantine(0) == 0 && RsbsSave_HasSave(0) == 1 && !before.empty() &&
                              before == after,
                          "A MINUET OF FOREST (MM) FILE WITH NO WARP-SONG RECORD LOADED, or the refusal quarantined or "
                          "touched it: its logic credits warps that play refuses");
            }
        }

        // (11) #1169 XW14: ANOTHER BUILD'S WORLD (a bit this build does not
        // allocate) is refused at load, intact, not quarantined. Catches a load
        // refusal that disappeared with the hidden mask.
        Xw2ClearKeys();
        RsbsSave_ResetSlotSessionState();
        mgr.DeleteSave(0);
        ComboContext_Init();
        Xw2SeedShadows(0x69u);
        Xw2FreezeWorld(kXw2Later);
        Xw2SeedShadows(0x69u);
        XW2_CHECK(mgr.Save(0), "Save(0) failed for another build's file");
        RsbsSave_ResetSlotSessionState();
        ComboContext_Init();
        const bool laterLoaded = mgr.Load(0);
        printf("[TEST] (11) another build's word: loaded %d, quarantine %d, file present %d (expected 0, 0, 1)\n",
               laterLoaded ? 1 : 0, RsbsSave_HasQuarantine(0), RsbsSave_HasSave(0));
        XW2_CHECK(!laterLoaded && RsbsSave_HasQuarantine(0) == 0 && RsbsSave_HasSave(0) == 1,
                  "a file holding a rule bit this build does not allocate LOADED, or was quarantined or removed");

        Xw2ClearKeys();
        RsbsSave_ResetSlotSessionState();
        mgr.DeleteSave(0);
        mgr.SetSaveDirectory(priorSaveDir);
        ComboContext_Init();
    }

    Combo_ComboItemRules2RevealForTest(0);
    Xw2ClearKeys();
    ComboContext_Init();
    printf("[TEST] combo-item-rules-second-word: %s\n", sXw2Failures == 0 ? "PASS" : "FAIL");
    return sXw2Failures == 0 ? TEST_PASS : TEST_FAIL;
}

// ============================================================================
// rules-off-goldens-unchanged
// ============================================================================

TestResult Test_RulesOffGoldensUnchanged(void) {
    printf("[TEST] rules-off-goldens-unchanged: with every second-word rule off, the fingerprint, the world hash, "
           "the single bag's seeds, the divergence diff and a seed package's record are main's (#1169 XW2)\n");
    sXw2Failures = 0;
    Combo_ComboItemRules2RevealForTest(0);

    ComboSettingsRecord defaults;
    Combo_ComboSettingsDefaults(&defaults);
    ComboItemRulesRecord on;
    memset(&on, 0, sizeof(on));
    on.crossItemFlags = 0x00000825u;
    on.blastMaskCooldown = (uint8_t)RSBS_BLAST_COOLDOWN_SHORT;

    // ---- (1) The formula: a 0 word is no term, at every version ----------------------
    {
        const ComboItemRulesRecord* rules[2] = { NULL, &on };
        for (int r = 0; r < 2; r++) {
            for (uint32_t v = 0; v <= RSBS_GENERATOR_VERSION; v++) {
                const uint32_t before = Combo_ComputeComboSettingsHashForGeneratorEx(
                    &defaults, rules[r], kXw2SettingsHash, kXw2ProfileDigest, v);
                const uint32_t after = Combo_ComputeComboSettingsHashForGeneratorEx2(
                    &defaults, rules[r], 0u, kXw2SettingsHash, kXw2ProfileDigest, v);
                XW2_CHECK(before == after, "rules %d at generator %u: %08X with a 0 second word, %08X without", r,
                          (unsigned)v, (unsigned)after, (unsigned)before);
            }
        }
        // Main's vectors, computed outside the build with main's formula (the
        // defaults' v0 and v1 are test_combo_settings.c's pins, the ON record's
        // v0 and v4 test_cross_item_rules.c's).
        XW2_CHECK(Combo_ComputeComboSettingsHashForGeneratorEx2(&defaults, NULL, 0u, kXw2SettingsHash,
                                                                kXw2ProfileDigest, 0u) == 0xCEA3786Bu &&
                      Combo_ComputeComboSettingsHashForGeneratorEx2(&defaults, NULL, 0u, kXw2SettingsHash,
                                                                    kXw2ProfileDigest, 1u) == 0x0F8DDDA2u &&
                      Combo_ComputeComboSettingsHashForGeneratorEx2(&defaults, NULL, 0u, kXw2SettingsHash,
                                                                    kXw2ProfileDigest, 4u) == 0xA06B18F7u,
                  "a rules-off world's fingerprint moved off main's vectors");
        XW2_CHECK(Combo_ComputeComboSettingsHashForGeneratorEx2(&defaults, &on, 0u, kXw2SettingsHash, kXw2ProfileDigest,
                                                                0u) == 0x4D8B1306u &&
                      Combo_ComputeComboSettingsHashForGeneratorEx2(&defaults, &on, 0u, kXw2SettingsHash,
                                                                    kXw2ProfileDigest, 4u) == 0x56B84E70u,
                  "a first-word world's fingerprint moved off main's vectors when the second word is off");
        XW2_CHECK(Combo_ComputeComboSettingsHashEx2(&defaults, &on, 0u, kXw2SettingsHash, kXw2ProfileDigest) ==
                      Combo_ComputeComboSettingsHashEx(&defaults, &on, kXw2SettingsHash, kXw2ProfileDigest),
                  "the production stamp differs with the second word off");
        for (uint32_t v = 0; v <= RSBS_GENERATOR_VERSION; v++) {
            const uint32_t stored =
                Combo_ComputeComboSettingsHashForGeneratorEx(&defaults, &on, kXw2SettingsHash, kXw2ProfileDigest, v);
            XW2_CHECK(Combo_ComboSettingsHashGeneratorVersionEx2(&defaults, &on, 0u, kXw2SettingsHash,
                                                                 kXw2ProfileDigest, stored) == (int)v,
                      "a file stamped by generator %u no longer verifies as that generator", (unsigned)v);
        }
    }

    // ---- (2) A frozen rules-off world: stamp, world hash and the bag's seeds ---------
    {
        Xw2FreezeWorld(0u);
        const uint32_t viaEx2 = gComboCtx.comboSettingsHash;
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == 0u && Combo_ComboCrossItemFlags2() == 0u,
                  "a rules-off freeze left a second-word bit");
        XW2_CHECK(viaEx2 == 0xE11C153Bu && Combo_ComboSettingsWorldHash() == 0xCEA3786Bu,
                  "a rules-off world stamps %08X with world hash %08X; expected E11C153B (generator 8) and CEA3786B",
                  (unsigned)viaEx2, (unsigned)Combo_ComboSettingsWorldHash());
        // The single bag's three seeds, computed outside the build from main's
        // SingleBagIdentityHash over (seed 0169A0FF, DEADBEEF, 0BADF00D, CEA3786B).
        static const uint32_t kBagSeeds[3] = { 0x7ED4B1E3u, 0x2EA872D2u, 0xDE7C33C1u };
        for (int a = 0; a < 3; a++) {
            XW2_CHECK(Combo_SingleBag_SeedFor(a) == kBagSeeds[a], "the bag seed for attempt %d is %08X; main's is %08X",
                      a, (unsigned)Combo_SingleBag_SeedFor(a), (unsigned)kBagSeeds[a]);
        }
        XW2_CHECK(Combo_SingleBag_TrimSeed() == 0x6F81C454u && Combo_SingleBag_FoolishSeed() == 0x4D84BC5Bu,
                  "the trim seed %08X or the foolish seed %08X moved off main's (6F81C454, 4D84BC5B)",
                  (unsigned)Combo_SingleBag_TrimSeed(), (unsigned)Combo_SingleBag_FoolishSeed());
        // The pre-XW2 freeze stamps the same world.
        ComboContext_Init();
        gComboCtx.sourceIsRando = true;
        gComboCtx.sharedRandoSeed = kXw2Seed;
        gComboCtx.sharedRandoSettingsHash = kXw2SettingsHash;
        gComboCtx.mmProfileDigest = kXw2ProfileDigest;
        Combo_FreezeComboSettingsEx(&defaults, NULL);
        XW2_CHECK(gComboCtx.comboSettingsHash == viaEx2 && Combo_SingleBag_SeedFor(0) == kBagSeeds[0],
                  "the Ex and Ex2 freezes stamp different worlds with every second-word rule off");
        // The divergence diff over the resident identity is the Ex form's.
        XW2_CHECK(Combo_ComboSettingsDivergenceForEx2(&gComboCtx.comboSettings, &gComboCtx.comboItemRules, 0u,
                                                      gComboCtx.comboSettingsHash, gComboCtx.sharedRandoSettingsHash,
                                                      gComboCtx.mmProfileDigest) ==
                      Combo_ComboSettingsDivergenceForEx(&gComboCtx.comboSettings, &gComboCtx.comboItemRules,
                                                         gComboCtx.comboSettingsHash, gComboCtx.sharedRandoSettingsHash,
                                                         gComboCtx.mmProfileDigest),
                  "the load's divergence check differs for a rules-off file");
        XW2_CHECK((Combo_ComboSettingsDivergence() & RSBS_COMBO_DIVERGE_FINGERPRINT) == 0u,
                  "a rules-off world is FINGERPRINT damage");
        XW2_CHECK(Combo_ComboItemRules2Refused(0u, NULL, 0) == 0u,
                  "Generate, a package and a load must take a rules-off world");
    }

    // ---- (3) The seed package's record of a rules-off world --------------------------
    {
        ComboContext live;
        memcpy(&live, &gComboCtx, sizeof(live));
        ComboContext* carried = new ComboContext;
        memset(carried, 0xEE, sizeof(*carried));
        const int rt = OoT_SeedPackage_WorldRecordRoundTripForTest(&live, carried);
        static const uint8_t kZero[4] = { 0, 0, 0, 0 };
        XW2_CHECK(rt == 1 && memcmp(carried->comboItemRules2.crossItemFlags2, kZero, sizeof(kZero)) == 0 &&
                      carried->comboSettingsHash == 0xE11C153Bu,
                  "a rules-off world's package record carries second-word bytes, or another fingerprint");
        XW2_CHECK(Combo_ComboItemRules2Word(&gComboCtx.comboItemRules2) == 0u &&
                      gComboCtx.comboSettingsHash == 0xE11C153Bu && Combo_SingleBag_SeedFor(0) == 0x7ED4B1E3u,
                  "applying a rules-off package moved the world");
        delete carried;
    }

    // ---- (4) #1702 C2's bits ship off, so every world above is still main's --------
    // Catches a default that ships the Shared Child's Wallet rule, the derived
    // marker or the Shared Bombchu Bag comboFlags 0x80 on (every new world's
    // fingerprint would move), and the resolver producing either new second-word
    // bit with no key set. #1702 C8 allocated 0x80 (flipped from "outside ALL_V1"):
    // it is inside ALL_V1 now, and the defaults still clear it.
    {
        ComboSettingsRecord shipped;
        Combo_ComboSettingsDefaults(&shipped);
        const uint32_t resolved = Combo_ResolveComboItemRules2();
        XW2_CHECK(RSBS_XITEM2_DEFAULTS == 0u &&
                      (shipped.comboFlags & (uint8_t)RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG) == 0u &&
                      (RSBS_COMBO_FLAGS_ALL_V1 & RSBS_COMBO_FLAG_SHARED_BOMBCHU_BAG) != 0u &&
                      (resolved & (RSBS_XITEM2_SHARED_CHILD_WALLET | RSBS_XITEM2_DERIVED)) == 0u,
                  "#1702 C2's bits do not ship off (defaults %08X, comboFlags %02X, ALL_V1 %02X, resolved %08X)",
                  (unsigned)RSBS_XITEM2_DEFAULTS, (unsigned)shipped.comboFlags, (unsigned)RSBS_COMBO_FLAGS_ALL_V1,
                  (unsigned)resolved);
        // The rule-off stamp of the shipped defaults, pinned at version 0 (main's
        // CEA3786B, as test_cross_item_rules.c and test_combo_settings.c pin it), so a default
        // that ships any C2 bit, or a fold of an all-clear second word, turns this red.
        const uint32_t stamp = Combo_ComputeComboSettingsHashForGeneratorEx2(&shipped, NULL, resolved, kXw2SettingsHash,
                                                                             kXw2ProfileDigest, 0u);
        XW2_CHECK(stamp == 0xCEA3786Bu, "with #1702 C2's bits off the shipped world's stamp is %08X, expected CEA3786B",
                  (unsigned)stamp);
    }

    // ---- (5) #1702 C3: the creation's marker decision ships off ------------------
    // Combo_OwnChildWalletsMarkerFor is what playthrough.cpp ORs into the frozen
    // word (MMChildWalletGate anchors the call). Catches a marker written with
    // neither game shuffling its Child's Wallet (every default world's fingerprint
    // would move), one missing when either game shuffles it (R2 would run in a
    // split file), and one written under the Shared Child's Wallet rule.
    {
        const uint32_t kMarker = (uint32_t)RSBS_XITEM2_OWN_CHILD_WALLETS;
        const uint32_t kRule = (uint32_t)RSBS_XITEM2_SHARED_CHILD_WALLET;
        const uint32_t neither = Combo_OwnChildWalletsMarkerFor(0u, false, false);
        const uint32_t ootOnly = Combo_OwnChildWalletsMarkerFor(0u, true, false);
        const uint32_t mmOnly = Combo_OwnChildWalletsMarkerFor(0u, false, true);
        const uint32_t both = Combo_OwnChildWalletsMarkerFor(0u, true, true);
        const uint32_t shared = Combo_OwnChildWalletsMarkerFor(kRule, true, true);
        const uint32_t songs = Combo_OwnChildWalletsMarkerFor((uint32_t)RSBS_XITEM2_SHARED_SONG_SUN, false, false);
        printf("[TEST] (5) marker: neither %08X, OoT %08X, MM %08X, both %08X, shared rule %08X, a song rule only "
               "%08X\n",
               (unsigned)neither, (unsigned)ootOnly, (unsigned)mmOnly, (unsigned)both, (unsigned)shared,
               (unsigned)songs);
        XW2_CHECK(
            neither == 0u && songs == 0u && ootOnly == kMarker && mmOnly == kMarker && both == kMarker && shared == 0u,
            "#1702 C3: the own-child-wallets marker decision is wrong (neither %08X, OoT %08X, MM %08X, both "
            "%08X, shared %08X, songs %08X)",
            (unsigned)neither, (unsigned)ootOnly, (unsigned)mmOnly, (unsigned)both, (unsigned)shared, (unsigned)songs);
    }

    // ---- (6) #1702 C6: the two rows ship OFF, so a NEW default world splits ----------
    // The one leg of this row whose world is NOT main's (operator ruling 2026-12-01).
    // With no key set the creation's split word is both bits, whether or not OoT has
    // a Bombchu Bag (the Shared Bombchu key is off either way); the resolver stays
    // positive-only (legs 1-4 hold); the split word folds into a new fingerprint;
    // and a word-0 file (every released file) still arms all three bomb kinds.
    // Catches: a default on (SplitAuthored 0), the split bits leaking into the
    // resolver (every compare and every pin above would move), the offer rule
    // changed, and the arming not reading the word.
    {
        const uint32_t splitNoBag = Combo_ComboItemRules2SplitAuthored(false);
        const uint32_t splitBag = Combo_ComboItemRules2SplitAuthored(true);
        XW2_CHECK(splitNoBag == (uint32_t)RSBS_XITEM2_SPLIT_RULES && splitBag == (uint32_t)RSBS_XITEM2_SPLIT_RULES &&
                      (Combo_ResolveComboItemRules2() & (uint32_t)RSBS_XITEM2_SPLIT_RULES) == 0u,
                  "(6) with no key set the creation splits %08X / %08X (want 00060000 both) and the resolver holds "
                  "%08X of the split bits (want 0)",
                  (unsigned)splitNoBag, (unsigned)splitBag,
                  (unsigned)(Combo_ResolveComboItemRules2() & (uint32_t)RSBS_XITEM2_SPLIT_RULES));
        XW2_CHECK(!Combo_ComboBombchuSharingOffered(false, false) && Combo_ComboBombchuSharingOffered(true, false) &&
                      Combo_ComboBombchuSharingOffered(false, true) && Combo_ComboBombchuSharingOffered(true, true),
                  "(6) Shared Bombchu must be offered exactly when Shared Bomb Bags is on or OoT has a Bombchu Bag");
        ComboSettingsRecord shipped;
        Combo_ComboSettingsDefaults(&shipped);
        // Computed outside the build with main's formula (FNV-1a over the canonical
        // record, ':', DEADBEEF, ':', 0BADF00D, '%', LE32(00060000)); the same
        // script reproduces CEA3786B for word 0 and E11C153B at generator 8.
        const uint32_t splitV0 = Combo_ComputeComboSettingsHashForGeneratorEx2(
            &shipped, NULL, (uint32_t)RSBS_XITEM2_SPLIT_RULES, kXw2SettingsHash, kXw2ProfileDigest, 0u);
        const uint32_t splitV8 = Combo_ComputeComboSettingsHashForGeneratorEx2(
            &shipped, NULL, (uint32_t)RSBS_XITEM2_SPLIT_RULES, kXw2SettingsHash, kXw2ProfileDigest, 8u);
        XW2_CHECK(splitV0 == 0xD7C93A3Cu && splitV8 == 0x2CAAD51Au,
                  "(6) the split default world stamps %08X (v0) / %08X (v8); expected D7C93A3C / 2CAAD51A",
                  (unsigned)splitV0, (unsigned)splitV8);
        static const uint8_t kXw2BombKinds[3] = { (uint8_t)RSBS_SHARED_RES_BOMB_BAG_TIER,
                                                  (uint8_t)RSBS_SHARED_RES_BOMB_COUNT,
                                                  (uint8_t)RSBS_SHARED_RES_BOMBCHU_COUNT };
        Xw2FreezeWorld(0u);
        int armedReleased = 0;
        for (uint8_t kind : kXw2BombKinds) {
            armedReleased += Combo_SharedResourceKindArmed(kind) ? 1 : 0;
        }
        Xw2FreezeWorld((uint32_t)RSBS_XITEM2_SPLIT_RULES);
        int armedSplit = 0;
        for (uint8_t kind : kXw2BombKinds) {
            armedSplit += Combo_SharedResourceKindArmed(kind) ? 1 : 0;
        }
        XW2_CHECK(armedReleased == 3 && armedSplit == 0,
                  "(6) a word-0 file arms %d of the three bomb kinds (want 3), a split file %d (want 0)", armedReleased,
                  armedSplit);
    }

    // ---- (7) #1702 C3 + C6: the four second words a creation can freeze ---------
    // Neither, marker only (a Child's Wallet shuffled with both bomb rows on), split
    // only (the new default) and both. Catches a fold that drops the marker or the
    // split bits (two of the four worlds would stamp alike), word 0 moving off main's
    // CEA3786B, the split default moving off leg (6)'s D7C93A3C, and either kind of
    // bit refused (hidden or unallocated again), which would refuse that world.
    {
        ComboSettingsRecord shipped;
        Combo_ComboSettingsDefaults(&shipped);
        const uint32_t kMarker = (uint32_t)RSBS_XITEM2_OWN_CHILD_WALLETS;
        const uint32_t kSplit = (uint32_t)RSBS_XITEM2_SPLIT_RULES;
        const uint32_t words[4] = { 0u, kMarker, kSplit, kMarker | kSplit };
        uint32_t stamps[4];
        bool refusedAny = false;
        for (int i = 0; i < 4; i++) {
            stamps[i] = Combo_ComputeComboSettingsHashForGeneratorEx2(&shipped, NULL, words[i], kXw2SettingsHash,
                                                                      kXw2ProfileDigest, 0u);
            refusedAny = refusedAny || Combo_ComboItemRules2Refused(words[i], NULL, 0) != 0u;
        }
        bool distinct = true;
        for (int i = 0; i < 4; i++) {
            for (int j = i + 1; j < 4; j++) {
                distinct = distinct && stamps[i] != stamps[j];
            }
        }
        XW2_CHECK(stamps[0] == 0xCEA3786Bu && stamps[2] == 0xD7C93A3Cu && distinct && !refusedAny,
                  "(7) the four words stamp %08X %08X %08X %08X (want CEA3786B, -, D7C93A3C, -, all distinct, none "
                  "refused)",
                  (unsigned)stamps[0], (unsigned)stamps[1], (unsigned)stamps[2], (unsigned)stamps[3]);
    }

    ComboContext_Init();
    printf("[TEST] rules-off-goldens-unchanged: %s\n", sXw2Failures == 0 ? "PASS" : "FAIL");
    return sXw2Failures == 0 ? TEST_PASS : TEST_FAIL;
}
