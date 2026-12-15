/**
 * @file test_shared_start_credit.c
 * @brief shared-start-credit (redship): THE STARTED SHARED FAMILIES' builder
 *        (#1552), Combo_SingleBag_StartedSharedCredits, over both rule words.
 *
 * When Ocarina of Time starts with the native copy of a family a frozen shared rule
 * arms, Combo_SingleBag_Run hands Majora's Mask's member of that family to the
 * coordinator as a start credit (Combo_Logic_SetStartCredits), so MM's engine holds
 * it from the start, as OoTMM's has(X) || has(SHARED_X) does. This row drives the
 * NON-INSTALLING entry the installer calls, ROM-free and without a generation: a
 * frozen record (Combo_FreezeComboSettingsEx2), the family members both games'
 * static registrars put in the registry, and a stub for OoT's starting inventory
 * (Combo_SingleBag_TestSetOoTStartProbe). Every expected id is read back from the
 * registry, so the row checks the mapping from OoT's member to MM's.
 *
 * It never calls Combo_Logic_SetStartCredits and never runs Combo_SingleBag_Run, and
 * it checks at the end that nothing was installed. The installer's own call site is
 * covered by shared-warp-songs-edges' G6 leg, which generates.
 *
 * #1702 C8: the shared Bombchu Bag is no family slot, so its start credit is the
 * builder's one appended entry: MM's logic-only stand-in (RI_BOMBCHU_BAG, read back
 * from the registry) when the file freezes 0x80 and OoT starts with its Bombchu Bag,
 * probed by OoT's RG_PROGRESSIVE_BOMBCHU_BAG (read from OoT's own TU). Legs (C8a-e)
 * check the credit, its two conditions, its place after the families and the
 * refusal of a buffer one short; (5) checks the installer's bound holds every family
 * slot and the bag (RSBS_COMBO_LOGIC_START_CREDIT_CAP, one more than the slots).
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE (compiled as C++),
 * like its neighbours; every symbol under test is C-linkage. Every file-local
 * helper is prefixed Ssc (the declaration-collision gate).
 */

#include "../combo_logic.h"
#include "../combo_single_bag.h"
#include "../context.h"
#include "../foreign_items.h"
#include "../shared_items.h"
#include "../shared_resources.h"
#include "../test_runner.h"

#include <cstdio>
#include <cstring>

// #1702 C8: OoT's RG_PROGRESSIVE_BOMBCHU_BAG, from OoT's own TU
// (games/oot/soh/oot_shared_tier_test.cpp), not through the export under test.
extern "C" int OoT_SharedTierTest_ChuBagId(void);

static int sSscFailures;

#define SSC_CHECK(cond, ...)                          \
    do {                                              \
        if (!(cond)) {                                \
            printf("[TEST] FAIL: ");                  \
            printf(__VA_ARGS__);                      \
            printf(" (%s:%d)\n", __FILE__, __LINE__); \
            sSscFailures++;                           \
        }                                             \
    } while (0)

namespace {

// The rule bits, spelled as allocated (.redsave format), not read back from the
// header under test.
const uint32_t kSscSharedEpona = 0x00400000u;   // first word: Shared Epona's Song (#1066)
const uint32_t kSscSharedShields = 0x02000000u; // first word: Shared Shields (#1068)
const uint32_t kSscMirrorSlot = 0x80000000u;    // its second pair's family slot
const uint32_t kSscMinuetMM = 0x00000002u;      // second word: the Minuet (MM) extension
const uint32_t kSscSharedMinuet = 0x00000100u;  // second word: Shared Minuet of Forest
const uint32_t kSscSharedSun = 0x00004000u;     // second word: Shared Sun's Song (hidden, #1587)

// OoT's starting inventory, as the stub probe reads it.
uint16_t sSscStarted[8];
int sSscStartedCount;

int SscStartProbe(uint16_t ootId) {
    for (int i = 0; i < sSscStartedCount; ++i) {
        if (sSscStarted[i] == ootId) {
            return 1;
        }
    }
    return 0;
}

void SscStart(const uint16_t* ids, int count) {
    sSscStartedCount = 0;
    for (int i = 0; i < count && i < 8; ++i) {
        sSscStarted[sSscStartedCount++] = ids[i];
    }
}

/** Freeze a paired world with the shipped combo record, first-word rules @p rules1
 *  and second word @p rules2 (no Generate, so a hidden bit is frozen as written). */
void SscFreezeCombo(uint32_t rules1, uint32_t rules2, uint8_t comboFlags) {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x1552F00Du;
    gComboCtx.sharedRandoSettingsHash = 0xDEADBEEFu;
    gComboCtx.mmProfileDigest = 0x0BADF00Du;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    ComboItemRulesRecord r1;
    memset(&r1, 0, sizeof(r1));
    r1.crossItemFlags = rules1;
    rec.comboFlags |= comboFlags;
    Combo_FreezeComboSettingsEx2(&rec, &r1, rules2);
}

void SscFreeze(uint32_t rules1, uint32_t rules2) {
    SscFreezeCombo(rules1, rules2, 0u);
}

// #1702 C8's comboFlags bits, spelled as allocated (.redsave format): OoT's Bombchu
// Bag not None (0x40) and one Bombchu Bag for the pair (0x80).
const uint8_t kSscChuBagReleased = 0x40u;
const uint8_t kSscChuBagShared = 0x80u;

/** A family's two registered members (word 1 when @p word2 is false). */
bool SscMembers(bool word2, uint32_t bit, uint16_t* ootId, uint16_t* mmId) {
    return word2
               ? (Combo_SharedFamily2MemberId(GAME_OOT, bit, ootId) && Combo_SharedFamily2MemberId(GAME_MM, bit, mmId))
               : (Combo_SharedFamilyMemberId(GAME_OOT, bit, ootId) && Combo_SharedFamilyMemberId(GAME_MM, bit, mmId));
}

/** The builder's answer into @p out (RSBS_XFAMILY_SLOT_COUNT entries). */
int SscBuild(SharedItem* out) {
    memset(out, 0, sizeof(SharedItem) * RSBS_XFAMILY_SLOT_COUNT);
    return Combo_SingleBag_StartedSharedCredits(out, (int)RSBS_XFAMILY_SLOT_COUNT);
}

bool SscIsMM(const SharedItem& it, uint16_t mmId) {
    return it.originGame == (uint8_t)GAME_MM && it.id == mmId;
}

/** Restores the probe, the frozen record and the coordinator's start credits on
 *  every exit of the row. */
struct SscGuard {
    ~SscGuard() {
        Combo_SingleBag_TestSetOoTStartProbe(NULL);
        sSscStartedCount = 0;
        (void)Combo_Logic_SetStartCredits(NULL, 0);
        ComboContext_Init();
    }
};

} // namespace

TestResult Test_SharedStartCredit(void) {
    printf("[TEST] shared-start-credit: a shared family OoT starts with becomes one start credit of MM's member, in "
           "both rule words, and only while its rule is frozen on and OoT starts with it (#1552)\n");
    sSscFailures = 0;
    SscGuard guard;
    (void)Combo_Logic_SetStartCredits(NULL, 0);
    Combo_SingleBag_TestSetOoTStartProbe(SscStartProbe);
    SharedItem out[RSBS_XFAMILY_SLOT_COUNT];

    uint16_t ootMinuet = 0;
    uint16_t mmMinuet = 0;
    uint16_t ootSun = 0;
    uint16_t mmSun = 0;
    uint16_t ootEpona = 0;
    uint16_t mmEpona = 0;
    uint16_t ootHylian = 0;
    uint16_t mmHero = 0;
    uint16_t ootMirror = 0;
    uint16_t mmMirror = 0;
    const bool registered = SscMembers(true, kSscSharedMinuet, &ootMinuet, &mmMinuet) &&
                            SscMembers(true, kSscSharedSun, &ootSun, &mmSun) &&
                            SscMembers(false, kSscSharedEpona, &ootEpona, &mmEpona) &&
                            SscMembers(false, kSscSharedShields, &ootHylian, &mmHero) &&
                            SscMembers(false, kSscMirrorSlot, &ootMirror, &mmMirror);
    SSC_CHECK(registered, "(0) the static registrars did not register both games' members of the Minuet, Sun's Song, "
                          "Epona's Song and both shields families");
    if (!registered) {
        printf("[TEST] shared-start-credit: FAIL\n");
        return TEST_FAIL;
    }

    // ---- WORD 2 ----------------------------------------------------------------
    {
        SscFreeze(0u, kSscMinuetMM | kSscSharedMinuet);
        SscStart(&ootMinuet, 1);
        const int n = SscBuild(out);
        printf("[TEST] (2a) shared Minuet, started: %d credit(s), first {%u, %u} (expected 1, {%u, %u})\n", n,
               (unsigned)out[0].originGame, (unsigned)out[0].id, (unsigned)GAME_MM, (unsigned)mmMinuet);
        SSC_CHECK(n == 1 && SscIsMM(out[0], mmMinuet),
                  "(2a) a started shared Minuet did not give exactly one credit of MM's Minuet (%d)", n);

        SscFreeze(0u, kSscMinuetMM);
        SscStart(&ootMinuet, 1);
        const int nExt = SscBuild(out);
        SSC_CHECK(nExt == 0,
                  "(2b) a started Minuet under the extension alone gave %d credit(s): an unshared started "
                  "song is OoT's alone",
                  nExt);

        SscFreeze(0u, kSscMinuetMM | kSscSharedMinuet);
        SscStart(NULL, 0);
        const int nNone = SscBuild(out);
        SSC_CHECK(nNone == 0, "(2c) a shared Minuet OoT does not start with gave %d credit(s)", nNone);

        SscFreeze(0u, kSscSharedSun);
        SscStart(&ootSun, 1);
        const int nSun = SscBuild(out);
        printf("[TEST] (2d) hidden shared Sun's Song, started: %d credit(s), first {%u, %u} (expected 1, {%u, %u})\n",
               nSun, (unsigned)out[0].originGame, (unsigned)out[0].id, (unsigned)GAME_MM, (unsigned)mmSun);
        SSC_CHECK(nSun == 1 && SscIsMM(out[0], mmSun),
                  "(2d) a started shared Sun's Song did not give exactly one credit of MM's Sun's Song (%d)", nSun);
    }

    // ---- WORD 1 ----------------------------------------------------------------
    {
        SscFreeze(kSscSharedEpona, 0u);
        SscStart(&ootEpona, 1);
        const int n = SscBuild(out);
        printf("[TEST] (1a) shared Epona's Song, started: %d credit(s), first {%u, %u} (expected 1, {%u, %u})\n", n,
               (unsigned)out[0].originGame, (unsigned)out[0].id, (unsigned)GAME_MM, (unsigned)mmEpona);
        SSC_CHECK(n == 1 && SscIsMM(out[0], mmEpona),
                  "(1a) a started shared Epona's Song did not give exactly one credit of MM's Epona's Song (%d)", n);

        SscFreeze(kSscSharedShields, 0u);
        SscStart(&ootMirror, 1);
        const int nShield = SscBuild(out);
        printf("[TEST] (1b) shared shields, Mirror Shield started: %d credit(s), first {%u, %u} (expected 1, {%u, "
               "%u})\n",
               nShield, (unsigned)out[0].originGame, (unsigned)out[0].id, (unsigned)GAME_MM, (unsigned)mmMirror);
        SSC_CHECK(nShield == 1 && SscIsMM(out[0], mmMirror),
                  "(1b) a started Mirror Shield under the shared shields did not give exactly MM's Mirror Shield (%d): "
                  "the extra slot must be read, and the unstarted Hylian pair must give nothing",
                  nShield);

        SscFreeze(0u, 0u);
        SscStart(&ootEpona, 1);
        const int nOff = SscBuild(out);
        SSC_CHECK(nOff == 0, "(1c) a started Epona's Song with its rule off gave %d credit(s)", nOff);
    }

    // ---- BOTH WORDS, ORDER, COUNT-ONLY AND CAPACITY -------------------------------
    {
        SscFreeze(kSscSharedEpona, kSscMinuetMM | kSscSharedMinuet);
        const uint16_t both[2] = { ootMinuet, ootEpona };
        SscStart(both, 2);
        const int counted = Combo_SingleBag_StartedSharedCredits(NULL, 0);
        const int n = SscBuild(out);
        printf("[TEST] (3) both words: counted %d, built %d, {%u, %u} then {%u, %u} (expected 2, 2, Epona then "
               "Minuet)\n",
               counted, n, (unsigned)out[0].originGame, (unsigned)out[0].id, (unsigned)out[1].originGame,
               (unsigned)out[1].id);
        SSC_CHECK(counted == 2 && n == 2,
                  "(3) the count-only call (%d) and the filling call (%d) disagree or miss a "
                  "word",
                  counted, n);
        SSC_CHECK(n == 2 && SscIsMM(out[0], mmEpona) && SscIsMM(out[1], mmMinuet),
                  "(3) the credits are not the first word's then the second's");
        SharedItem tooSmall[1];
        memset(tooSmall, 0xA5, sizeof(tooSmall));
        const int refused = Combo_SingleBag_StartedSharedCredits(tooSmall, 1);
        SSC_CHECK(refused == -1 && tooSmall[0].id == (uint16_t)0xA5A5u,
                  "(3) a buffer smaller than the buildable credits must be refused (-1, nothing written), got %d",
                  refused);
    }

    // ---- #1702 C8: THE SHARED BOMBCHU BAG'S START CREDIT --------------------------
    // Catches, in combo_single_bag.c's SingleBagBuildStartedCredits: the appended
    // entry removed (C8a, C8d), its write (C8a's id), its frozen gate (C8b: the
    // registered stand-in without 0x80), its probe (C8c), its order after the
    // families and its count (C8d, C8e); and OoT_ComboLogic_ChuBagItemId's return
    // (C8a: the probe starts OoT's real RG_PROGRESSIVE_BOMBCHU_BAG only).
    {
        const uint16_t standIn =
            Combo_SharedCreditStandInRegistered((uint8_t)GAME_MM, (uint8_t)RSBS_SHARED_RES_BOMBCHU_BAG_TIER);
        const uint16_t ootChuBag = (uint16_t)OoT_SharedTierTest_ChuBagId();
        printf("[TEST] (C8) MM's registered Bombchu Bag stand-in %u, OoT's bag %u (expected both nonzero)\n",
               (unsigned)standIn, (unsigned)ootChuBag);
        SSC_CHECK(standIn != 0u && ootChuBag != 0u,
                  "(C8) MM's registrar names no Bombchu Bag stand-in (%u) or OoT has no bag id (%u)", (unsigned)standIn,
                  (unsigned)ootChuBag);

        SscFreezeCombo(0u, 0u, (uint8_t)(kSscChuBagReleased | kSscChuBagShared));
        SscStart(&ootChuBag, 1);
        const int n = SscBuild(out);
        printf("[TEST] (C8a) shared Bombchu Bag, started: %d credit(s), first {%u, %u} (expected 1, {%u, %u})\n", n,
               (unsigned)out[0].originGame, (unsigned)out[0].id, (unsigned)GAME_MM, (unsigned)standIn);
        SSC_CHECK(n == 1 && SscIsMM(out[0], standIn),
                  "(C8a) a started shared Bombchu Bag did not give exactly one credit of MM's stand-in (%d)", n);

        SscFreezeCombo(0u, 0u, kSscChuBagReleased);
        SscStart(&ootChuBag, 1);
        const int nReleased = SscBuild(out);
        SSC_CHECK(nReleased == 0,
                  "(C8b) a started Bombchu Bag in a file without the shared bag (0x40 alone) gave %d credit(s)",
                  nReleased);

        SscFreezeCombo(0u, 0u, (uint8_t)(kSscChuBagReleased | kSscChuBagShared));
        SscStart(NULL, 0);
        const int nNone = SscBuild(out);
        SSC_CHECK(nNone == 0, "(C8c) a shared Bombchu Bag OoT does not start with gave %d credit(s)", nNone);

        SscFreezeCombo(kSscSharedEpona, 0u, (uint8_t)(kSscChuBagReleased | kSscChuBagShared));
        const uint16_t both[2] = { ootChuBag, ootEpona };
        SscStart(both, 2);
        const int counted = Combo_SingleBag_StartedSharedCredits(NULL, 0);
        const int nBoth = SscBuild(out);
        printf("[TEST] (C8d) Epona's Song and the Bombchu Bag started: counted %d, built %d, {%u, %u} then {%u, %u} "
               "(expected 2, 2, {%u, %u} then {%u, %u})\n",
               counted, nBoth, (unsigned)out[0].originGame, (unsigned)out[0].id, (unsigned)out[1].originGame,
               (unsigned)out[1].id, (unsigned)GAME_MM, (unsigned)mmEpona, (unsigned)GAME_MM, (unsigned)standIn);
        SSC_CHECK(counted == 2 && nBoth == 2 && SscIsMM(out[0], mmEpona) && SscIsMM(out[1], standIn),
                  "(C8d) the bag's credit is not counted (%d), built (%d) or placed after the families", counted,
                  nBoth);

        SharedItem oneShort[1];
        memset(oneShort, 0xA5, sizeof(oneShort));
        const int refused = Combo_SingleBag_StartedSharedCredits(oneShort, 1);
        printf("[TEST] (C8e) a buffer of 1 for the 2 credits: %d, untouched %d (expected -1, 1)\n", refused,
               oneShort[0].id == (uint16_t)0xA5A5u ? 1 : 0);
        SSC_CHECK(refused == -1 && oneShort[0].id == (uint16_t)0xA5A5u,
                  "(C8e) a buffer one short of the family and the bag must be refused (-1, nothing written), got %d",
                  refused);
    }

    // ---- NON-INSTALLING ---------------------------------------------------------
    SSC_CHECK(Combo_Logic_StartCreditCount() == 0,
              "(4) the builder installed %d start credit(s): it must write no coordinator state",
              Combo_Logic_StartCreditCount());

    // ---- #1702 C8: THE INSTALLER'S BOUND ------------------------------------------
    // Every family slot of both words and the bag's credit: RSBS_XFAMILY_SLOT_COUNT + 1
    // (combo_logic.h). The installer sizes its buffer by the bound and
    // Combo_Logic_SetStartCredits refuses more, so a bound of the slots alone would
    // refuse a world starting every family and the bag (RSBS_COMBO_LOGIC_ERR_CAPACITY).
    // Catches the bound's `+ 1`. Installs, then clears: the guard clears again.
    {
        static SharedItem sSscFull[RSBS_XFAMILY_SLOT_COUNT + 2u];
        for (unsigned i = 0; i < RSBS_XFAMILY_SLOT_COUNT + 2u; ++i) {
            memset(&sSscFull[i], 0, sizeof(sSscFull[i]));
            sSscFull[i].originGame = (uint8_t)GAME_MM;
            sSscFull[i].id = (uint16_t)(1u + i);
        }
        const int full = (int)RSBS_XFAMILY_SLOT_COUNT + 1;
        const int accepted = Combo_Logic_SetStartCredits(sSscFull, full);
        const int installed = Combo_Logic_StartCreditCount();
        const int over = Combo_Logic_SetStartCredits(sSscFull, full + 1);
        printf("[TEST] (5) the bound %d; %d credits accepted %d (installed %d); %d credits %d (expected %d; %d, %d; "
               "-1)\n",
               (int)RSBS_COMBO_LOGIC_START_CREDIT_CAP, full, accepted, installed, full + 1, over, full, full, full);
        SSC_CHECK((int)RSBS_COMBO_LOGIC_START_CREDIT_CAP == full,
                  "(5) the start-credit bound is %d; every family slot and the Bombchu Bag need %d",
                  (int)RSBS_COMBO_LOGIC_START_CREDIT_CAP, full);
        SSC_CHECK(accepted == full && installed == full,
                  "(5) %d start credits (every family slot and the bag) were refused (%d, installed %d)", full,
                  accepted, installed);
        SSC_CHECK(over == -1, "(5) %d start credits, one past the bound, were accepted (%d)", full + 1, over);
        (void)Combo_Logic_SetStartCredits(NULL, 0);
    }

    printf("[TEST] shared-start-credit: %s\n", sSscFailures == 0 ? "PASS" : "FAIL");
    return sSscFailures == 0 ? TEST_PASS : TEST_FAIL;
}
