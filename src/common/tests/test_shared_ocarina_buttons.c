/**
 * @file test_shared_ocarina_buttons.c
 * @brief Locks for the Shared Ocarina Buttons cross-game rule (#1067, OoTMM
 *        sharedOcarinaButtons): each game's five ocarina buttons are ONE set
 *        for the pair, behind ONE frozen record bit.
 *
 * Two CTest rows (label "redship"), both display-free and ROM-free:
 *
 *   SharedOcarinaButtonsPairs ("shared-ocarina-buttons-pairs") - THE CREDITING.
 *   Both games' real registrations (OoT_/MM_RegisterSharedOcarinaButtonFamilies)
 *   put each game's copy of all five buttons into the shared-family registry;
 *   the frozen rule arms all five family slots (the rule bit for the A buttons,
 *   the four extra slots for the C buttons); the bag's shared-pair list
 *   (Combo_SingleBag_SharedPairs, what Combo_SingleBag_Run hands the composer)
 *   names all five pairs; and the real composer, over both games' REAL item
 *   classifications, makes each pair ONE RSBS_COMBO_BAG_SHARED_PAIR row both
 *   solvers credit, with the other game's REQUIRED copy trimmed. The pairs need
 *   BOTH games' own button shuffles on (OoT's seed option, MM's frozen
 *   RSBS_GIVECAP_OCARINA_BUTTONS): a shared row may be hosted in either game,
 *   and a game without the shuffle never sees a button given there, so with one
 *   shuffle off no pair is built and each game's buttons stay its own items.
 *   With the rule off nothing is armed and no pair exists. #1653: under Plentiful
 *   (a spare of each copy in each game) a paired family whose item is on OoTMM's
 *   Plentiful list keeps ONE spare as a SURPLUS shared row (OoTMM's extra shared
 *   copy) and every other spare, of either origin, is TRIMMED, for the buttons
 *   and for one family of each other kind (a shield, a magic arrow, Lens of
 *   Truth, masks of each registration, swim, a first-word song and a second-word
 *   song; the shields, swim and the Gerudo Mask keep no spare); and a crossed
 *   item of an
 *   armed family is named with no game tag (Combo_ForeignItemTag), in the helper
 *   and in each game's own pickup text (OoT's get-item cutscene, MM's pickup
 *   sentence).
 *
 *   SharedOcarinaButtonsArrival ("shared-ocarina-buttons-arrival") - THE
 *   ARRIVAL. Through both games' REAL harvest and apply shims (driven as
 *   test_shared_shields.c drives them, one live save at a time): a button found
 *   in one game is owned in the other on arrival, and only that button. A game
 *   whose own shuffle is off starts with all five and finds none, so it shares
 *   none. With the rule off nothing crosses.
 *
 * Buttons are numbered in OoT's order for both games: 0 A, 1 C-Up, 2 C-Down,
 * 3 C-Left, 4 C-Right (the helpers map MM's own order).
 */

#include "../combo_logic.h"
#include "../combo_single_bag.h"
#include "../context.h"
#include "../foreign_items.h"
#include "../game.h"
#include "../shared_items.h"
#include "../shared_resources.h"
#include "../test_runner.h"
#include "../warp_song_items.h"

#include <cstdio>
#include <cstring>

#ifdef __cplusplus
extern "C" {
#endif
// Each game's production registration (GameExports_SingleExe.cpp).
void OoT_RegisterSharedOcarinaButtonFamilies(void);
void MM_RegisterSharedOcarinaButtonFamilies(void);
// The live-save helpers (games/oot/soh/oot_shared_ocarina_buttons_test.cpp,
// games/mm/2s2h/mm_shared_ocarina_buttons_test.cpp, and the sword row's
// ArmLive pair).
void OoT_SharedSwordTest_ArmLive(void);
void MM_SharedSwordTest_ArmLive(void);
void OoT_SharedButtonsTest_Begin(void);
void OoT_SharedButtonsTest_End(void);
void OoT_SharedButtonsTest_Set(int shuffle, unsigned heldMask);
unsigned OoT_SharedButtonsTest_Held(void);
int OoT_SharedButtonsTest_PoolId(int button);
void MM_SharedButtonsTest_Set(int shuffle, unsigned heldMask);
unsigned MM_SharedButtonsTest_Held(void);
int MM_SharedButtonsTest_PoolId(int button);
int OoT_ComboLogic_TestEnsureItemTableTransient(void);
// #1653's Plentiful legs: the other kinds' production registrations.
void OoT_RegisterSharedShieldFamilies(void);
void MM_RegisterSharedShieldFamilies(void);
void OoT_RegisterSharedSwimFamily(void);
void MM_RegisterSharedSwimFamily(void);
void MM_OoTMasks_RegisterRuntime(void); // MM's Gerudo, Skull and Spooky halves (Rando/OoTMasksMM.cpp)
// #1653's naming legs: OoT's get-item cutscene words for the MM item an OoT check
// holds (oot_shared_ocarina_buttons_test.cpp, through Messages/ItemMessages.cpp),
// and MM's pickup sentence for an OoT item (Rando/ForeignTextboxIconSingleExe.cpp,
// through MiscBehavior/CheckQueue.cpp's Rando::Foreign::ForeignPickupMessage).
int OoT_SharedButtonsTest_ShowOnlyText(uint16_t rc, char* out, int cap);
int MM_ForeignTextboxIcon_TestPickupLayout(const char* article, const char* name, uint16_t ootId, char* out, int cap,
                                           int* lines, int* pages);
void OoT_HarvestSharedResources(void);
void OoT_ApplySharedResources(void);
void MM_HarvestSharedResources(void);
void MM_ApplySharedResources(void);
#ifdef __cplusplus
}
#endif

#define SOB_BUTTONS 5
#define SOB_ALL 0x1Fu
#define SOB_A 0x01u
#define SOB_C_UP 0x02u
#define SOB_C_DOWN 0x04u
#define SOB_C_LEFT 0x08u
#define SOB_C_RIGHT 0x10u

static const char* const kSobNames[SOB_BUTTONS] = { "A", "C-Up", "C-Down", "C-Left", "C-Right" };

/** The family slot of button i: the rule bit for A, an extra slot per C button. */
static uint32_t SobSlot(int button) {
    static const uint32_t kSlots[SOB_BUTTONS] = { (uint32_t)RSBS_XITEM_SHARED_OCARINA_BUTTONS,
                                                  (uint32_t)RSBS_XFAMILY_SLOT_OCARINA_C_UP,
                                                  (uint32_t)RSBS_XFAMILY_SLOT_OCARINA_C_DOWN,
                                                  (uint32_t)RSBS_XFAMILY_SLOT_OCARINA_C_LEFT,
                                                  (uint32_t)RSBS_XFAMILY_SLOT_OCARINA_C_RIGHT };
    return kSlots[button];
}

static uint32_t SobAllSlots(void) {
    uint32_t slots = 0u;
    for (int i = 0; i < SOB_BUTTONS; ++i) {
        slots |= SobSlot(i);
    }
    return slots;
}

/** Drop both games' button members, and only those: a whole-registry clear
 *  would also drop the other families' static-init members (#1065's lens) for
 *  every later row of an AllTests process. */
static void SobUnregisterButtons(void) {
    const GameId games[2] = { GAME_OOT, GAME_MM };
    for (int g = 0; g < 2; g++) {
        for (int i = 0; i < SOB_BUTTONS; ++i) {
            Combo_RegisterSharedFamilyMember(games[g], SobSlot(i), NULL);
        }
    }
}

static int sSobFailures;

#define SOB_CHECK(cond, ...)                          \
    do {                                              \
        if (!(cond)) {                                \
            printf("[TEST] FAIL: ");                  \
            printf(__VA_ARGS__);                      \
            printf(" (%s:%d)\n", __FILE__, __LINE__); \
            sSobFailures++;                           \
        }                                             \
    } while (0)

/** Freeze a paired world the way a creation event does, with the Shared Ocarina
 *  Buttons rule on or off, and register both games' real copies of all five. */
static void SobFreezeWorld(bool on) {
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0x1067F00Du;
    gComboCtx.sharedRandoSettingsHash = 0x1067CA5Eu;
    gComboCtx.mmProfileDigest = 0x1067D16Eu;
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    ComboItemRulesRecord rules;
    memset(&rules, 0, sizeof(rules));
    rules.crossItemFlags = on ? (uint32_t)RSBS_XITEM_SHARED_OCARINA_BUTTONS : 0u;
    Combo_FreezeComboSettingsEx(&rec, &rules);
    // Another row may have cleared the registry (the AllTests process runs every
    // row in one process); the production registrations are idempotent.
    OoT_RegisterSharedOcarinaButtonFamilies();
    MM_RegisterSharedOcarinaButtonFamilies();
}

/** An OoT stint under OoT's button shuffle @p shuffle owning @p held, then OoT
 *  departs. */
static void SobOoTDeparts(int shuffle, unsigned held) {
    OoT_SharedSwordTest_ArmLive();
    OoT_SharedButtonsTest_Set(shuffle, held);
    OoT_HarvestSharedResources();
}

/** An MM stint under MM's button shuffle @p shuffle owning @p held, then MM
 *  departs. */
static void SobMMDeparts(int shuffle, unsigned held) {
    MM_SharedSwordTest_ArmLive();
    MM_SharedButtonsTest_Set(shuffle, held);
    MM_HarvestSharedResources();
}

/** OoT arrives owning @p held; leaves OoT live to read. */
static void SobOoTArrives(int shuffle, unsigned held) {
    OoT_SharedSwordTest_ArmLive();
    OoT_SharedButtonsTest_Set(shuffle, held);
    OoT_ApplySharedResources();
}

/** MM arrives owning @p held; leaves MM live to read. */
static void SobMMArrives(int shuffle, unsigned held) {
    MM_SharedSwordTest_ArmLive();
    MM_SharedButtonsTest_Set(shuffle, held);
    MM_ApplySharedResources();
}

/** Both games' own button shuffles as the bag reads them at generation: OoT's
 *  from its seed's option (the context OoT_SharedButtonsTest_Begin holds), MM's
 *  from its frozen published give caps (@p mm < 0: MM published nothing). */
static void SobSetShuffles(int oot, int mm) {
    OoT_SharedSwordTest_ArmLive();
    OoT_SharedButtonsTest_Set(oot, 0u);
    Combo_ClearForeignGiveCaps();
    if (mm >= 0) {
        Combo_PublishForeignGiveCaps((uint8_t)GAME_MM, mm != 0 ? (uint32_t)RSBS_GIVECAP_OCARINA_BUTTONS : 0u);
    }
}

/** The process's published give caps, put back when a row ends (the AllTests
 *  process runs every row in one process). */
typedef struct {
    bool published[2];
    uint32_t caps[2];
} SobGiveCaps;

static SobGiveCaps SobSaveGiveCaps(void) {
    SobGiveCaps g;
    for (int i = 0; i < 2; ++i) {
        const uint8_t game = i == 0 ? (uint8_t)GAME_OOT : (uint8_t)GAME_MM;
        g.published[i] = Combo_ForeignGiveCapsPublished(game);
        g.caps[i] = Combo_ForeignGiveCaps(game);
    }
    return g;
}

static void SobRestoreGiveCaps(const SobGiveCaps* g) {
    Combo_ClearForeignGiveCaps();
    for (int i = 0; i < 2; ++i) {
        if (g->published[i]) {
            Combo_PublishForeignGiveCaps(i == 0 ? (uint8_t)GAME_OOT : (uint8_t)GAME_MM, g->caps[i]);
        }
    }
}

/** Compose @p rowCount pool rows through the real composer with MM's frozen
 *  armed word holding the button shuffle (what MM's profile publishes when its
 *  shuffle is on, RSBS_GIVECAP_OCARINA_BUTTONS). */
static int SobCompose(ComboLogicPoolRow* pool, int rowCount, const ComboLogicSharedPair* pairs, int pairCount,
                      ComboLogicBagItem* bag, int bagCap, ComboLogicComposeResult* res) {
    ComboLogicComposeRequest req;
    memset(&req, 0, sizeof(req));
    req.rows = pool;
    req.rowCount = rowCount;
    req.armedMM = (uint32_t)RSBS_FILL_ARM_OCARINA_BUTTONS;
    req.quantityFlags = RSBS_COMBO_QUANTITY_KEEP_ALL; // no button is a quantity; keep the trim out of it
    req.sharedPairs = pairCount > 0 ? pairs : NULL;
    req.sharedPairCount = pairCount;
    int index[4 * SOB_BUTTONS]; // the largest pool a leg composes (#1653's Plentiful one)
    if (bagCap > 4 * SOB_BUTTONS) {
        bagCap = 4 * SOB_BUTTONS;
    }
    memset(res, 0, sizeof(*res));
    return Combo_Logic_ComposeBag(&req, bag, bagCap, index, res);
}

/**
 * #1653 THE PLENTIFUL SPARE, over the real composer and both real classifications:
 * a Plentiful pool of family (@p ootId, @p mmId) holds each game's own copy and
 * one PLENTIFUL spare each, which the rule table makes SURPLUS as both engines
 * mark them. Every armed-word bit is set, so no row is confined. The pair carries
 * `keepSpare` from Combo_SharedFamilyTakesPlentifulSpare(@p word, @p slot), as
 * SingleBagBuildSharedPairs sets it. With the pair handed in, @p expectRows rows
 * of the family survive: the shared row, and with the flag OoTMM's one extra
 * shared copy (the first spare in pool order, a SURPLUS shared row naming the far
 * id); the pair's other REQUIRED half is dropped as before and every other spare,
 * of either origin, is TRIMMED and counted so under its own game. With no pair,
 * every such copy stays a bag row. A copy the rule table does not admit (OoT's
 * RENEWABLE Hylian Shield) is left alone, and a second REQUIRED copy is never
 * trimmed (ComboLogicSharedPair (5f) pins that).
 */
static void SobPlentifulLeg(const char* what, int word, uint32_t slot, int expectRows, uint16_t ootId, uint16_t mmId) {
    const uint16_t P = (uint16_t)RSBS_COMBO_POOL_PLENTIFUL;
    ComboLogicPoolRow pool[4];
    memset(pool, 0, sizeof(pool));
    const uint8_t origins[4] = { (uint8_t)GAME_OOT, (uint8_t)GAME_OOT, (uint8_t)GAME_MM, (uint8_t)GAME_MM };
    int live[3] = { 0, 0, 0 }; // REQUIRED or SURPLUS copies per GameId
    int required = 0;
    for (int i = 0; i < 4; ++i) {
        pool[i].item.originGame = origins[i];
        pool[i].item.id = origins[i] == (uint8_t)GAME_OOT ? ootId : mmId;
        pool[i].poolFlags = (i % 2 == 1) ? P : (uint16_t)0u;
        const int d = Combo_Logic_ComposeDisposition(pool[i].item, pool[i].poolFlags, 0xFFFFFFFFu);
        if (d == RSBS_COMBO_COMPOSE_REQUIRED || d == RSBS_COMBO_COMPOSE_SURPLUS) {
            live[origins[i]]++;
        }
        required += (d == RSBS_COMBO_COMPOSE_REQUIRED) ? 1 : 0;
    }
    SOB_CHECK(required >= 1 && live[GAME_MM] == 2,
              "(4c) %s: the premise moved (%d REQUIRED copies, MM admits %d of 2); the leg needs MM's copy and spare "
              "in the bag",
              what, required, live[GAME_MM]);
    ComboLogicSharedPair fam;
    memset(&fam, 0, sizeof(fam));
    fam.ootId = ootId;
    fam.mmId = mmId;
    fam.keepSpare = (uint8_t)(Combo_SharedFamilyTakesPlentifulSpare(word, slot) ? 1u : 0u);
    ComboLogicComposeRequest req;
    memset(&req, 0, sizeof(req));
    req.rows = pool;
    req.rowCount = 4;
    req.armedOoT = 0xFFFFFFFFu;
    req.armedMM = 0xFFFFFFFFu;
    req.quantityFlags = RSBS_COMBO_QUANTITY_KEEP_ALL; // no family is a quantity; keep the trim out of it
    req.sharedPairs = &fam;
    req.sharedPairCount = 1;
    ComboLogicBagItem bag[8];
    int index[8];
    ComboLogicComposeResult res;
    memset(&res, 0, sizeof(res));
    const int rc = Combo_Logic_ComposeBag(&req, bag, 8, index, &res);
    int family = 0;
    int spareRows = 0;
    bool spareNamesFar = true;
    int keptPer[3] = { 0, 0, 0 }; // bag rows per GameId
    uint8_t keptOrigin = (uint8_t)GAME_NONE;
    for (int i = 0; i < res.bagCount && i < 8; ++i) {
        family++;
        const uint8_t og = bag[i].item.originGame;
        if (og == (uint8_t)GAME_OOT || og == (uint8_t)GAME_MM) {
            keptPer[og]++;
        }
        const uint16_t f = bag[i].bagFlags;
        if (f == (uint16_t)RSBS_COMBO_BAG_SHARED_PAIR) {
            keptOrigin = og;
        } else if (f == (uint16_t)(RSBS_COMBO_BAG_SHARED_PAIR | RSBS_COMBO_BAG_SURPLUS)) {
            spareRows++;
            spareNamesFar = spareNamesFar && bag[i].pairId == (og == (uint8_t)GAME_OOT ? mmId : ootId);
        }
    }
    const int liveAll = live[GAME_OOT] + live[GAME_MM];
    printf(
        "[TEST] (4c) %s plentiful (OoT %u, MM %u, keepSpare %u): rc %d, %d family row(s) (expected %d), shared row "
        "from %u, %d spare row(s), %d trimmed of %d admitted; OoT req %d surplus %d trimmed %d, MM req %d surplus %d "
        "trimmed %d\n",
        what, (unsigned)ootId, (unsigned)mmId, (unsigned)fam.keepSpare, rc, family, expectRows, (unsigned)keptOrigin,
        spareRows, Combo_Logic_ComposeTrimmedCount(), liveAll, res.perGame[GAME_OOT].rows[RSBS_COMBO_COMPOSE_REQUIRED],
        res.perGame[GAME_OOT].rows[RSBS_COMBO_COMPOSE_SURPLUS], res.perGame[GAME_OOT].rows[RSBS_COMBO_COMPOSE_TRIMMED],
        res.perGame[GAME_MM].rows[RSBS_COMBO_COMPOSE_REQUIRED], res.perGame[GAME_MM].rows[RSBS_COMBO_COMPOSE_SURPLUS],
        res.perGame[GAME_MM].rows[RSBS_COMBO_COMPOSE_TRIMMED]);
    SOB_CHECK(rc == RSBS_COMBO_LOGIC_OK && res.sharedPairs == 1 && family == expectRows &&
                  keptOrigin != (uint8_t)GAME_NONE,
              "(4c) %s: %d bag row(s) of the family under Plentiful; exactly %d (the shared row%s) must survive", what,
              family, expectRows, expectRows == 2 ? " and OoTMM's one extra shared copy" : "");
    SOB_CHECK(spareRows == expectRows - 1 && res.sharedSpares == expectRows - 1 && spareNamesFar,
              "(4c) %s: %d SURPLUS shared row(s) (counted %d), expected %d, each naming the other game's id", what,
              spareRows, res.sharedSpares, expectRows - 1);
    SOB_CHECK(Combo_Logic_ComposeTrimmedCount() == liveAll - expectRows,
              "(4c) %s: %d copies trimmed, expected %d: every further spare of either origin is a dead pickup", what,
              Combo_Logic_ComposeTrimmedCount(), liveAll - expectRows);
    const GameId games[2] = { GAME_OOT, GAME_MM };
    for (int g = 0; g < 2; ++g) {
        const ComboLogicComposeCounts* c = &res.perGame[games[g]];
        const int kept = keptPer[games[g]];
        int total = 0;
        for (int d = 0; d < RSBS_COMBO_COMPOSE_COUNT; ++d) {
            total += c->rows[d];
        }
        SOB_CHECK(c->rows[RSBS_COMBO_COMPOSE_REQUIRED] + c->rows[RSBS_COMBO_COMPOSE_SURPLUS] == kept &&
                      c->rows[RSBS_COMBO_COMPOSE_TRIMMED] == live[games[g]] - kept && total == 2 && c->plentiful == 1,
                  "(4c) %s: %s's counts do not add up (kept %d, trimmed %d of %d, %d rows counted)", what,
                  Game_ToString(games[g]), kept, c->rows[RSBS_COMBO_COMPOSE_TRIMMED], live[games[g]], total);
    }

    // No pair built (the rule off, or one game not pooling its copy): the spares stay.
    req.sharedPairs = NULL;
    req.sharedPairCount = 0;
    const int rcOff = Combo_Logic_ComposeBag(&req, bag, 8, index, &res);
    SOB_CHECK(rcOff == RSBS_COMBO_LOGIC_OK && res.bagCount == liveAll && res.sharedPairs == 0 &&
                  res.sharedSpares == 0 && Combo_Logic_ComposeTrimmedCount() == 0,
              "(4c) %s: with no pair built the family must keep all %d copies (bag %d, trimmed %d)", what, liveAll,
              res.bagCount, Combo_Logic_ComposeTrimmedCount());
}

/** The registered (OoT, MM) ids of family slot @p slot of rule word @p word (0
 *  the first word, 1 the second: the two words reuse bit values, so a second-word
 *  slot read through the first word's registry names another family), or false. */
static bool SobFamilyIds(int word, uint32_t slot, uint16_t* outOoT, uint16_t* outMM) {
    if (word == 1) {
        return Combo_SharedFamily2MemberId(GAME_OOT, slot, outOoT) && Combo_SharedFamily2MemberId(GAME_MM, slot, outMM);
    }
    return Combo_SharedFamilyMemberId(GAME_OOT, slot, outOoT) && Combo_SharedFamilyMemberId(GAME_MM, slot, outMM);
}

TestResult Test_SharedOcarinaButtonsPairs(void) {
    printf("[TEST] shared-ocarina-buttons-pairs: the Shared Ocarina Buttons rule arms five shared families (A and the "
           "four C buttons) that both games register, and the bag makes each one row both solvers credit (#1067)\n");
    sSobFailures = 0;
    const SobGiveCaps priorCaps = SobSaveGiveCaps();
    OoT_SharedButtonsTest_Begin();
    const uint32_t R = (uint32_t)RSBS_XITEM_SHARED_OCARINA_BUTTONS;
    uint16_t ootId[SOB_BUTTONS];
    uint16_t mmId[SOB_BUTTONS];
    for (int i = 0; i < SOB_BUTTONS; ++i) {
        ootId[i] = (uint16_t)OoT_SharedButtonsTest_PoolId(i);
        mmId[i] = (uint16_t)MM_SharedButtonsTest_PoolId(i);
    }

    // ---- (0) The format -------------------------------------------------------
    SOB_CHECK(R == 0x01000000u && RSBS_XFAMILY_SLOT_OCARINA_C_UP == 0x20u &&
                  RSBS_XFAMILY_SLOT_OCARINA_C_DOWN == 0x40u && RSBS_XFAMILY_SLOT_OCARINA_C_LEFT == 0x80u &&
                  RSBS_XFAMILY_SLOT_OCARINA_C_RIGHT == 0x100u,
              "the Shared Ocarina Buttons bit is %08X and its C slots %08X %08X %08X %08X, expected 01000000 and 20 40 "
              "80 100 (.redsave format, append-only)",
              (unsigned)R, (unsigned)RSBS_XFAMILY_SLOT_OCARINA_C_UP, (unsigned)RSBS_XFAMILY_SLOT_OCARINA_C_DOWN,
              (unsigned)RSBS_XFAMILY_SLOT_OCARINA_C_LEFT, (unsigned)RSBS_XFAMILY_SLOT_OCARINA_C_RIGHT);
    SOB_CHECK((RSBS_XITEM_FAMILY_MASK & R) == R && (RSBS_XITEM_ALL_V1 & R) == R,
              "RSBS_XITEM_SHARED_OCARINA_BUTTONS is not an allocated family bit (ALL_V1 %08X, FAMILY_MASK %08X)",
              (unsigned)RSBS_XITEM_ALL_V1, (unsigned)RSBS_XITEM_FAMILY_MASK);
    SOB_CHECK((SobAllSlots() & ~R & (uint32_t)RSBS_XITEM_FAMILY_MASK) == 0u &&
                  (SobAllSlots() & ~R & ~(uint32_t)RSBS_XFAMILY_SLOTS_EXTRA) == 0u,
              "a C-button slot is a family rule's bit or not an extra slot (extra slots %08X)",
              (unsigned)RSBS_XFAMILY_SLOTS_EXTRA);

    // ---- (1) THE REGISTRATIONS: both games, all five buttons --------------------
    {
        SobUnregisterButtons();
        OoT_RegisterSharedOcarinaButtonFamilies();
        MM_RegisterSharedOcarinaButtonFamilies();
        for (int i = 0; i < SOB_BUTTONS; ++i) {
            uint16_t o = 0;
            uint16_t m = 0;
            const bool okO = Combo_SharedFamilyMemberId(GAME_OOT, SobSlot(i), &o);
            const bool okM = Combo_SharedFamilyMemberId(GAME_MM, SobSlot(i), &m);
            printf("[TEST] (1) %s at %08X: OoT %d/%u, MM %d/%u (expected 1/%u, 1/%u)\n", kSobNames[i],
                   (unsigned)SobSlot(i), okO ? 1 : 0, (unsigned)o, okM ? 1 : 0, (unsigned)m, (unsigned)ootId[i],
                   (unsigned)mmId[i]);
            SOB_CHECK(okO && o == ootId[i], "OoT did not register its %s button at its Shared Ocarina Buttons slot",
                      kSobNames[i]);
            SOB_CHECK(okM && m == mmId[i], "MM did not register its %s button at its Shared Ocarina Buttons slot",
                      kSobNames[i]);
        }
    }

    // ---- (2) OFF: nothing armed, no pair ---------------------------------------
    {
        SobFreezeWorld(false);
        SobSetShuffles(1, 1);
        ComboLogicSharedPair pairs[RSBS_XITEM_BIT_COUNT];
        const int n = Combo_SingleBag_SharedPairs(pairs, (int)RSBS_XITEM_BIT_COUNT);
        printf("[TEST] (2) off: armed %08X, %d pair(s) (expected 00000000, 0)\n", (unsigned)Combo_SharedFamiliesArmed(),
               n);
        SOB_CHECK(Combo_SharedFamiliesArmed() == 0u && n == 0,
                  "OFF: the rule off armed %08X and built %d pair(s); a world that never asked shares nothing",
                  (unsigned)Combo_SharedFamiliesArmed(), n);
    }

    // ---- (3) ON, both shuffles on: all five slots armed, all five pairs built ---
    ComboLogicSharedPair pairs[RSBS_XITEM_BIT_COUNT];
    int pairCount = 0;
    {
        SobFreezeWorld(true);
        SobSetShuffles(1, 1);
        pairCount = Combo_SingleBag_SharedPairs(pairs, (int)RSBS_XITEM_BIT_COUNT);
        printf("[TEST] (3) on: armed %08X, %d pair(s):", (unsigned)Combo_SharedFamiliesArmed(), pairCount);
        for (int i = 0; i < pairCount; ++i) {
            printf(" (%u, %u)", (unsigned)pairs[i].ootId, (unsigned)pairs[i].mmId);
        }
        printf(" (expected %08X, 5)\n", (unsigned)SobAllSlots());
        SOB_CHECK(Combo_SharedFamiliesArmed() == SobAllSlots(),
                  "ON: the rule armed %08X; it must arm exactly the five button slots %08X",
                  (unsigned)Combo_SharedFamiliesArmed(), (unsigned)SobAllSlots());
        SOB_CHECK(pairCount == SOB_BUTTONS, "ON: the bag built %d shared pair(s), expected five", pairCount);
        for (int b = 0; b < SOB_BUTTONS; ++b) {
            bool found = false;
            for (int i = 0; i < pairCount; ++i) {
                found = found || (pairs[i].ootId == ootId[b] && pairs[i].mmId == mmId[b]);
            }
            SOB_CHECK(found, "ON: the bag has no shared pair (OoT %u, MM %u) for the %s buttons", (unsigned)ootId[b],
                      (unsigned)mmId[b], kSobNames[b]);
        }
    }

    // ---- (3b) ON, ONE SHUFFLE OFF: no pair --------------------------------------
    // A shared row may be hosted at a check in either game, and that game gives
    // its own copy. A game without the shuffle never sees a button given there
    // (its HELD reads nothing), so the button would never reach the game that
    // needs it, while both solvers had credited it: an unbeatable seed. So with
    // either shuffle off (or MM's profile unpublished) the bag builds no pair,
    // though the rule still arms all five slots.
    {
        static const struct {
            int oot;
            int mm;
            const char* what;
        } kOneOff[] = {
            { 1, 0, "OoT on, MM off" },
            { 0, 1, "OoT off, MM on" },
            { 0, 0, "both off" },
            { 1, -1, "OoT on, MM unpublished" },
        };
        for (int k = 0; k < (int)(sizeof(kOneOff) / sizeof(kOneOff[0])); ++k) {
            SobFreezeWorld(true);
            SobSetShuffles(kOneOff[k].oot, kOneOff[k].mm);
            ComboLogicSharedPair none[RSBS_XITEM_BIT_COUNT];
            const int n = Combo_SingleBag_SharedPairs(none, (int)RSBS_XITEM_BIT_COUNT);
            printf("[TEST] (3b) on, %s: armed %08X, %d pair(s) (expected %08X, 0)\n", kOneOff[k].what,
                   (unsigned)Combo_SharedFamiliesArmed(), n, (unsigned)SobAllSlots());
            SOB_CHECK(Combo_SharedFamiliesArmed() == SobAllSlots(), "ON, %s: the rule armed %08X, expected %08X",
                      kOneOff[k].what, (unsigned)Combo_SharedFamiliesArmed(), (unsigned)SobAllSlots());
            SOB_CHECK(n == 0,
                      "ON, %s: the bag built %d shared button pair(s); a pair hosted in the game without the "
                      "shuffle is never delivered",
                      kOneOff[k].what, n);
        }
    }

    // ---- (4) THE CREDITING: the real composer over both real classifications ----
    {
        SOB_CHECK(OoT_ComboLogic_TestEnsureItemTableTransient() == 0, "OoT's item table did not come up");
        ComboLogicPoolRow pool[2 * SOB_BUTTONS];
        memset(pool, 0, sizeof(pool));
        for (int i = 0; i < SOB_BUTTONS; ++i) {
            pool[i].item.originGame = (uint8_t)GAME_OOT;
            pool[i].item.id = ootId[i];
            pool[SOB_BUTTONS + i].item.originGame = (uint8_t)GAME_MM;
            pool[SOB_BUTTONS + i].item.id = mmId[i];
        }
        // The premise the expectations rest on: every button is progression in
        // its own game, and MM's are REQUIRED once MM's profile arms its button
        // shuffle (they are CONFINED without it).
        for (int i = 0; i < SOB_BUTTONS; ++i) {
            const int dO = Combo_Logic_ComposeDisposition(pool[i].item, 0u, 0u);
            const int dM =
                Combo_Logic_ComposeDisposition(pool[SOB_BUTTONS + i].item, 0u, (uint32_t)RSBS_FILL_ARM_OCARINA_BUTTONS);
            printf("[TEST] (4) %s dispositions: OoT %d, MM %d (expected %d, %d)\n", kSobNames[i], dO, dM,
                   RSBS_COMBO_COMPOSE_REQUIRED, RSBS_COMBO_COMPOSE_REQUIRED);
            SOB_CHECK(dO == RSBS_COMBO_COMPOSE_REQUIRED && dM == RSBS_COMBO_COMPOSE_REQUIRED,
                      "the %s buttons are not REQUIRED in both games; the row's premise moved", kSobNames[i]);
        }

        ComboLogicBagItem bag[16];
        ComboLogicComposeResult res;
        const int rc = SobCompose(pool, 2 * SOB_BUTTONS, pairs, pairCount, bag, 16, &res);
        printf("[TEST] (4) compose: rc %d, %d bag row(s), %d pair(s), %d trimmed (expected 0, 5, 5, 5)\n", rc,
               res.bagCount, res.sharedPairs, Combo_Logic_ComposeTrimmedCount());
        SOB_CHECK(rc == RSBS_COMBO_LOGIC_OK && res.sharedPairs == SOB_BUTTONS && res.bagCount == SOB_BUTTONS,
                  "the composer made %d shared row(s) in %d bag row(s) (rc %d); each button pair must be ONE shared "
                  "row",
                  res.sharedPairs, res.bagCount, rc);
        for (int b = 0; b < SOB_BUTTONS; ++b) {
            // OoT's row is the earlier pool position, so it is the shared row,
            // naming MM's half; MM's own copy is trimmed.
            bool shared = false;
            for (int i = 0; i < res.bagCount && i < 16; ++i) {
                shared = shared || ((bag[i].bagFlags & RSBS_COMBO_BAG_SHARED_PAIR) != 0u &&
                                    bag[i].item.originGame == (uint8_t)GAME_OOT && bag[i].item.id == ootId[b] &&
                                    bag[i].pairId == mmId[b]);
            }
            SOB_CHECK(shared, "the two %s buttons are not ONE shared row (OoT's copy, naming MM's) both solvers credit",
                      kSobNames[b]);
        }
        bool mmTrimmed = Combo_Logic_ComposeTrimmedCount() == SOB_BUTTONS;
        for (int t = 0; t < Combo_Logic_ComposeTrimmedCount(); ++t) {
            int at = -1;
            mmTrimmed = mmTrimmed && Combo_Logic_ComposeTrimmedAt(t, &at) && at >= SOB_BUTTONS;
        }
        SOB_CHECK(mmTrimmed,
                  "MM's own five button rows were not the trimmed ones (%d trimmed): the pair holds ONE copy",
                  Combo_Logic_ComposeTrimmedCount());

        // ---- (4b) ONE SHUFFLE OFF: only MM's buttons are in a pool ------------
        // OoT starts with all five, so its buttons are in no pool, and (3b) built
        // no pair: MM's five rows are MM's own items, none shared, none trimmed.
        SobFreezeWorld(true);
        SobSetShuffles(0, 1);
        ComboLogicSharedPair oneOff[RSBS_XITEM_BIT_COUNT];
        const int oneOffCount = Combo_SingleBag_SharedPairs(oneOff, (int)RSBS_XITEM_BIT_COUNT);
        const int rcMM = SobCompose(pool + SOB_BUTTONS, SOB_BUTTONS, oneOff, oneOffCount, bag, 16, &res);
        int sharedMM = 0;
        for (int i = 0; i < res.bagCount && i < 16; ++i) {
            sharedMM += ((bag[i].bagFlags & RSBS_COMBO_BAG_SHARED_PAIR) != 0u) ? 1 : 0;
        }
        printf("[TEST] (4b) MM's buttons alone: rc %d, %d bag row(s), %d shared, %d trimmed (expected 0, 5, 0, 0)\n",
               rcMM, res.bagCount, sharedMM, Combo_Logic_ComposeTrimmedCount());
        SOB_CHECK(rcMM == RSBS_COMBO_LOGIC_OK && res.bagCount == SOB_BUTTONS && sharedMM == 0 &&
                      Combo_Logic_ComposeTrimmedCount() == 0,
                  "with OoT's buttons in no pool, MM's five rows must stay MM's own items, none shared, none trimmed");

        // ---- (4c) #1653 PLENTIFUL: OoTMM's one extra shared copy, every other spare trimmed ----
        // The playtest's world: Plentiful adds a spare of each button in each
        // game, and the MM spare crossed as "C Down Button (MM)". All five pairs
        // over one pool, as the bag builds them (each button slot takes OoTMM's
        // Plentiful copy, SHARED_BUTTON_* in ITEM_POOL_PLENTIFUL): per button, the
        // shared row, OoT's spare (the first in pool order) as a SURPLUS shared
        // row, and MM's own copy and spare TRIMMED. Then one family of each other
        // kind through the same leg.
        {
            const uint16_t P = (uint16_t)RSBS_COMBO_POOL_PLENTIFUL;
            ComboLogicPoolRow plentiful[4 * SOB_BUTTONS];
            memset(plentiful, 0, sizeof(plentiful));
            for (int i = 0; i < SOB_BUTTONS; ++i) {
                const uint16_t ids[4] = { ootId[i], ootId[i], mmId[i], mmId[i] };
                for (int k = 0; k < 4; ++k) {
                    ComboLogicPoolRow* r = &plentiful[4 * i + k];
                    r->item.originGame = k < 2 ? (uint8_t)GAME_OOT : (uint8_t)GAME_MM;
                    r->item.id = ids[k];
                    r->poolFlags = (k % 2 == 1) ? P : (uint16_t)0u;
                }
            }
            int keepFlags = 0;
            for (int i = 0; i < pairCount; ++i) {
                keepFlags += pairs[i].keepSpare != 0u ? 1 : 0;
            }
            ComboLogicBagItem pbag[4 * SOB_BUTTONS];
            const int rcP = SobCompose(plentiful, 4 * SOB_BUTTONS, pairs, pairCount, pbag, 4 * SOB_BUTTONS, &res);
            int sharedRows = 0;
            int spareRows = 0;
            for (int i = 0; i < res.bagCount && i < 4 * SOB_BUTTONS; ++i) {
                sharedRows += ((pbag[i].bagFlags & RSBS_COMBO_BAG_SHARED_PAIR) != 0u) ? 1 : 0;
                spareRows += (pbag[i].bagFlags == (uint16_t)(RSBS_COMBO_BAG_SHARED_PAIR | RSBS_COMBO_BAG_SURPLUS) &&
                              pbag[i].item.originGame == (uint8_t)GAME_OOT)
                                 ? 1
                                 : 0;
            }
            printf("[TEST] (4c) buttons plentiful: %d pair(s) keep a spare; rc %d, %d bag row(s), %d shared, %d spare, "
                   "%d trimmed; OoT req %d surplus %d trimmed %d, MM req %d surplus %d trimmed %d (expected 5; 0, 10, "
                   "10, 5, 10; 5 5 0, 0 0 10)\n",
                   keepFlags, rcP, res.bagCount, sharedRows, spareRows, Combo_Logic_ComposeTrimmedCount(),
                   res.perGame[GAME_OOT].rows[RSBS_COMBO_COMPOSE_REQUIRED],
                   res.perGame[GAME_OOT].rows[RSBS_COMBO_COMPOSE_SURPLUS],
                   res.perGame[GAME_OOT].rows[RSBS_COMBO_COMPOSE_TRIMMED],
                   res.perGame[GAME_MM].rows[RSBS_COMBO_COMPOSE_REQUIRED],
                   res.perGame[GAME_MM].rows[RSBS_COMBO_COMPOSE_SURPLUS],
                   res.perGame[GAME_MM].rows[RSBS_COMBO_COMPOSE_TRIMMED]);
            SOB_CHECK(keepFlags == SOB_BUTTONS,
                      "(4c) %d of the bag's %d button pairs keep a Plentiful spare; every button slot takes OoTMM's "
                      "extra shared copy (Combo_SharedFamilyTakesPlentifulSpare)",
                      keepFlags, pairCount);
            SOB_CHECK(rcP == RSBS_COMBO_LOGIC_OK && res.bagCount == 2 * SOB_BUTTONS && sharedRows == 2 * SOB_BUTTONS &&
                          spareRows == SOB_BUTTONS && res.sharedSpares == SOB_BUTTONS,
                      "(4c) Plentiful left %d bag row(s), %d shared, %d SURPLUS shared from OoT: each button must be "
                      "the shared row plus ONE extra shared copy",
                      res.bagCount, sharedRows, spareRows);
            SOB_CHECK(Combo_Logic_ComposeTrimmedCount() == 2 * SOB_BUTTONS &&
                          res.perGame[GAME_OOT].rows[RSBS_COMBO_COMPOSE_REQUIRED] == SOB_BUTTONS &&
                          res.perGame[GAME_OOT].rows[RSBS_COMBO_COMPOSE_SURPLUS] == SOB_BUTTONS &&
                          res.perGame[GAME_OOT].rows[RSBS_COMBO_COMPOSE_TRIMMED] == 0 &&
                          res.perGame[GAME_MM].rows[RSBS_COMBO_COMPOSE_REQUIRED] == 0 &&
                          res.perGame[GAME_MM].rows[RSBS_COMBO_COMPOSE_SURPLUS] == 0 &&
                          res.perGame[GAME_MM].rows[RSBS_COMBO_COMPOSE_TRIMMED] == 2 * SOB_BUTTONS,
                      "(4c) MM's own copy and MM's spare of every button must be TRIMMED, OoT's spare kept SURPLUS "
                      "(no MM-tagged C-Down to find)");
            // The rule off: no pair, every copy stays its own game's item.
            const int rcOffP = SobCompose(plentiful, 4 * SOB_BUTTONS, NULL, 0, pbag, 4 * SOB_BUTTONS, &res);
            SOB_CHECK(rcOffP == RSBS_COMBO_LOGIC_OK && res.bagCount == 4 * SOB_BUTTONS &&
                          Combo_Logic_ComposeTrimmedCount() == 0,
                      "(4c) with no pair built every button copy and spare must stay a bag row (%d, %d trimmed)",
                      res.bagCount, Combo_Logic_ComposeTrimmedCount());
        }
        {
            OoT_RegisterSharedShieldFamilies();
            MM_RegisterSharedShieldFamilies();
            OoT_RegisterSharedSwimFamily();
            MM_RegisterSharedSwimFamily();
            // MM's halves of the Gerudo, Skull and Spooky families, as its ship init
            // registers them (idempotent); every other family below registers at
            // static init in both games' GameExports_SingleExe.cpp.
            MM_OoTMasks_RegisterRuntime();
            // `rows`: the family's bag rows under Plentiful with the pair built: 2
            // where OoTMM's ITEM_POOL_PLENTIFUL lists the SHARED_* item (one extra
            // shared copy), 1 where it does not (shields, Gerudo) or where OoTMM's
            // extra copy is OoT's own progressive-scale spare (swim).
            static const struct {
                int word; // the rule word: 0 the first, 1 the second (RSBS_XITEM2_*)
                uint32_t slot;
                int rows;
                const char* what;
            } kKinds[] = {
                { 0, (uint32_t)RSBS_XFAMILY_SLOT_MIRROR_SHIELD, 1, "Mirror Shield" },
                { 0, (uint32_t)RSBS_XITEM_SHARED_SHIELDS, 1, "Hylian/Hero's Shield" }, // OoT's copy is RENEWABLE
                { 0, (uint32_t)RSBS_XITEM_SHARED_ARROW_FIRE, 2, "Fire Arrows" },
                { 0, (uint32_t)RSBS_XITEM_SHARED_LENS, 2, "Lens of Truth" },
                { 0, (uint32_t)RSBS_XITEM_SHARED_GORON, 2, "Goron Mask" },
                { 0, (uint32_t)RSBS_XITEM_SHARED_SWIM, 1, "swim" },
                { 0, (uint32_t)RSBS_XITEM_SHARED_GERUDO, 1, "Gerudo Mask" },
                { 0, (uint32_t)RSBS_XITEM_SHARED_BLAST, 2, "Blast Mask" },
                { 0, (uint32_t)RSBS_XITEM_SHARED_SONG_EPONA, 2, "Epona's Song" },
                { 1, (uint32_t)RSBS_XITEM2_SHARED_SONG_SUN, 2, "Sun's Song" },
            };
            const int kindCount = (int)(sizeof(kKinds) / sizeof(kKinds[0]));
            uint16_t kindOoT[sizeof(kKinds) / sizeof(kKinds[0])] = { 0 };
            uint16_t kindMM[sizeof(kKinds) / sizeof(kKinds[0])] = { 0 };
            int gerudoKind = -1;
            int sunKind = -1;
            for (int k = 0; k < kindCount; ++k) {
                uint16_t o = 0;
                uint16_t m = 0;
                const bool ok = SobFamilyIds(kKinds[k].word, kKinds[k].slot, &o, &m);
                SOB_CHECK(ok, "(4c) the %s family is not registered in both games", kKinds[k].what);
                kindOoT[k] = o;
                kindMM[k] = m;
                if (kKinds[k].word == 0 && kKinds[k].slot == (uint32_t)RSBS_XITEM_SHARED_GERUDO) {
                    gerudoKind = k;
                } else if (kKinds[k].word == 1 && kKinds[k].slot == (uint32_t)RSBS_XITEM2_SHARED_SONG_SUN) {
                    sunKind = k;
                }
                if (ok) {
                    SobPlentifulLeg(kKinds[k].what, kKinds[k].word, kKinds[k].slot, kKinds[k].rows, o, m);
                }
            }
            // The second word reuses the first word's bit values (the Sun's Song's
            // bit is the Gerudo Mask's): its ids must come from its own registry.
            SOB_CHECK(gerudoKind >= 0 && sunKind >= 0 && kindOoT[sunKind] != kindOoT[gerudoKind] &&
                          kindMM[sunKind] != kindMM[gerudoKind],
                      "(4c) the Sun's Song resolved to the Gerudo Mask's ids (OoT %u, MM %u): a second-word family "
                      "was read through the first word's registry",
                      sunKind >= 0 ? (unsigned)kindOoT[sunKind] : 0u, sunKind >= 0 ? (unsigned)kindMM[sunKind] : 0u);
        }
    }

    // ---- (4d) #1653 THE PLENTIFUL-SPARE TABLE: OoTMM's ITEM_POOL_PLENTIFUL ----
    // Every bit of both rule words against the families OoTMM's list names
    // (transform.ts:149-358, ItemGroups.SONGS under songs=anywhere). Swim is
    // false: OoTMM's SHARED_SCALE copy is OoT's own progressive-scale spare here.
    {
        const uint32_t want0 =
            (uint32_t)(RSBS_XITEM_SHARED_OCARINA_BUTTONS | RSBS_XFAMILY_SLOT_OCARINA_C_UP |
                       RSBS_XFAMILY_SLOT_OCARINA_C_DOWN | RSBS_XFAMILY_SLOT_OCARINA_C_LEFT |
                       RSBS_XFAMILY_SLOT_OCARINA_C_RIGHT | RSBS_XITEM_SHARED_ARROW_FIRE | RSBS_XITEM_SHARED_ARROW_ICE |
                       RSBS_XITEM_SHARED_ARROW_LIGHT | RSBS_XITEM_SHARED_LENS | RSBS_XITEM_SHARED_GORON |
                       RSBS_XITEM_SHARED_ZORA | RSBS_XITEM_SHARED_BUNNY | RSBS_XITEM_SHARED_KEATON |
                       RSBS_XITEM_SHARED_TRUTH | RSBS_XITEM_SHARED_BLAST | RSBS_XITEM_SHARED_STONE |
                       RSBS_XITEM_SHARED_KAMARO | RSBS_XITEM_SHARED_SONG_EPONA | RSBS_XITEM_SHARED_SONG_STORMS |
                       RSBS_XITEM_SHARED_SONG_TIME);
        const uint32_t want1 = (uint32_t)RSBS_XITEM2_SHARED_SONGS;
        uint32_t got0 = 0u;
        uint32_t got1 = 0u;
        uint32_t gotOther = 0u;
        for (uint32_t b = 0; b < 32u; ++b) {
            const uint32_t bit = 1u << b;
            got0 |= Combo_SharedFamilyTakesPlentifulSpare(0, bit) ? bit : 0u;
            got1 |= Combo_SharedFamilyTakesPlentifulSpare(1, bit) ? bit : 0u;
            gotOther |= Combo_SharedFamilyTakesPlentifulSpare(2, bit) ? bit : 0u;
        }
        printf("[TEST] (4d) Plentiful spare table: word 0 %08X, word 1 %08X, word 2 %08X (expected %08X, %08X, "
               "00000000)\n",
               (unsigned)got0, (unsigned)got1, (unsigned)gotOther, (unsigned)want0, (unsigned)want1);
        SOB_CHECK(got0 == want0,
                  "(4d) the first word's Plentiful-spare families are %08X, want %08X (missing %08X, extra %08X)",
                  (unsigned)got0, (unsigned)want0, (unsigned)(want0 & ~got0), (unsigned)(got0 & ~want0));
        SOB_CHECK(got1 == want1,
                  "(4d) the second word's Plentiful-spare families are %08X, want every shared song %08X",
                  (unsigned)got1, (unsigned)want1);
        SOB_CHECK(gotOther == 0u, "(4d) a word that is neither rule word answered %08X", (unsigned)gotOther);
        SOB_CHECK(!Combo_SharedFamilyTakesPlentifulSpare(0, (uint32_t)RSBS_XITEM_SHARED_SWIM) &&
                      !Combo_SharedFamilyTakesPlentifulSpare(0, (uint32_t)RSBS_XITEM_SHARED_SHIELDS) &&
                      !Combo_SharedFamilyTakesPlentifulSpare(0, (uint32_t)RSBS_XFAMILY_SLOT_MIRROR_SHIELD) &&
                      !Combo_SharedFamilyTakesPlentifulSpare(0, (uint32_t)RSBS_XITEM_SHARED_GERUDO) &&
                      !Combo_SharedFamilyTakesPlentifulSpare(0, (uint32_t)RSBS_XITEM_SHARED_SKULL) &&
                      !Combo_SharedFamilyTakesPlentifulSpare(0, (uint32_t)RSBS_XITEM_SHARED_SPOOKY),
                  "(4d) swim, the shields, the Mirror Shield or the Gerudo, Skull or Spooky Mask takes a Plentiful "
                  "spare; OoTMM adds none of them");
        SOB_CHECK(!Combo_SharedFamilyTakesPlentifulSpare(0, 0u) &&
                      !Combo_SharedFamilyTakesPlentifulSpare(
                          0, (uint32_t)(RSBS_XITEM_SHARED_LENS | RSBS_XITEM_SHARED_ARROW_FIRE)) &&
                      !Combo_SharedFamilyTakesPlentifulSpare(1, (uint32_t)RSBS_XITEM2_SHARED_SONGS),
                  "(4d) no slot, or more than one, must answer false");
    }

    // ---- (5) #1653 THE NAME: an armed shared family's item carries no game tag ----
    {
        static const char* const kName = "C Down Button";
        SobFreezeWorld(true);
        const char* on = Combo_ForeignItemTag((uint8_t)GAME_MM, mmId[2], kName);
        const char* onOoT = Combo_ForeignItemTag((uint8_t)GAME_OOT, ootId[0], "A Button");
        const char* unrelated = Combo_ForeignItemTag((uint8_t)GAME_MM, (uint16_t)0xFFF0u, "Fairy Bow");
        SobFreezeWorld(false);
        const char* off = Combo_ForeignItemTag((uint8_t)GAME_MM, mmId[2], kName);
        printf("[TEST] (5) tags: on \"%s\" / OoT \"%s\", unrelated \"%s\", off \"%s\" (expected \"\", \"\", \" (MM)\", "
               "\" (MM)\")\n",
               on, onOoT, unrelated, off);
        SOB_CHECK(std::strcmp(on, "") == 0 && std::strcmp(onOoT, "") == 0,
                  "(5) a crossed button of the armed Shared Ocarina Buttons family is tagged (\"%s\", \"%s\"); it is "
                  "both games' own",
                  on, onOoT);
        SOB_CHECK(std::strcmp(unrelated, " (MM)") == 0,
                  "(5) an item of no armed family lost its tag (\"%s\"): only a shared item goes untagged", unrelated);
        SOB_CHECK(std::strcmp(off, " (MM)") == 0, "(5) with the rule off the same button reads \"%s\", want \" (MM)\"",
                  off);
    }

    // ---- (5b) #1653 THE NAME AT EACH GAME'S PICKUP TEXT ---------------------------
    // The playtest's textbox, through each game's own sentence builder: OoT's
    // get-item cutscene for MM's C-Down held by an OoT check, and MM's pickup
    // sentence for OoT's C-Down. With the rule frozen on neither carries a game
    // tag; the same item with the rule off keeps it (the control that tells the
    // family test from its absence).
    {
        const uint16_t host = 0x0124; // an OoT check id; the placement table keys on it alone (as M13's host)
        SharedItem cDownMM;
        memset(&cDownMM, 0, sizeof(cDownMM));
        cDownMM.originGame = (uint8_t)GAME_MM;
        cDownMM.id = mmId[2];
        char ootOn[192] = "";
        char ootOff[192] = "";
        char mmOn[192] = "";
        char mmOff[192] = "";
        SobFreezeWorld(true); // ComboContext_Init clears the placement table
        const int placedOn = Combo_SetForeignPlacementOoT(host, cDownMM);
        const int ootLenOn = OoT_SharedButtonsTest_ShowOnlyText(host, ootOn, (int)sizeof(ootOn));
        MM_ForeignTextboxIcon_TestPickupLayout("the ", "C Down Button", ootId[2], mmOn, (int)sizeof(mmOn), NULL, NULL);
        SobFreezeWorld(false);
        const int placedOff = Combo_SetForeignPlacementOoT(host, cDownMM);
        const int ootLenOff = OoT_SharedButtonsTest_ShowOnlyText(host, ootOff, (int)sizeof(ootOff));
        MM_ForeignTextboxIcon_TestPickupLayout("the ", "C Down Button", ootId[2], mmOff, (int)sizeof(mmOff), NULL,
                                               NULL);
        Combo_ClearForeignPlacementsOoT();
        printf("[TEST] (5b) OoT cutscene: on \"%s\" (%d), off \"%s\" (%d); MM pickup: on \"%s\", off \"%s\"\n", ootOn,
               ootLenOn, ootOff, ootLenOff, mmOn, mmOff);
        SOB_CHECK(placedOn >= 0 && placedOff >= 0 && ootLenOn > 0 && ootLenOff > 0,
                  "(5b) OoT built no show-only entry for MM's C-Down on an OoT check (placed %d/%d, text %d/%d)",
                  placedOn, placedOff, ootLenOn, ootLenOff);
        SOB_CHECK(std::strstr(ootOn, "C Down Button!") != NULL && std::strstr(ootOn, " (MM)") == NULL,
                  "(5b) OoT's get-item cutscene reads \"%s\" under Shared Ocarina Buttons; the button is both games' "
                  "own, named with no \" (MM)\"",
                  ootOn);
        SOB_CHECK(std::strstr(ootOff, "C Down Button (MM)!") != NULL,
                  "(5b) with the rule off OoT's cutscene reads \"%s\", want the \" (MM)\" tag", ootOff);
        SOB_CHECK(std::strcmp(mmOn, "You found the C Down Button!") == 0,
                  "(5b) MM's pickup sentence reads \"%s\" under Shared Ocarina Buttons, want no \" (OoT)\"", mmOn);
        SOB_CHECK(std::strcmp(mmOff, "You found the C Down Button (OoT)!") == 0,
                  "(5b) with the rule off MM's pickup sentence reads \"%s\", want the \" (OoT)\" tag", mmOff);
    }

    SobUnregisterButtons();
    OoT_RegisterSharedOcarinaButtonFamilies();
    MM_RegisterSharedOcarinaButtonFamilies();
    OoT_SharedButtonsTest_End();
    // Leave OoT's live save a plain, non-randomizer file for the next row.
    OoT_SharedSwordTest_ArmLive();
    SobRestoreGiveCaps(&priorCaps);
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    if (sSobFailures != 0) {
        printf("[TEST] FAIL: shared-ocarina-buttons-pairs (%d failure(s))\n", sSobFailures);
        return TEST_FAIL;
    }
    printf("[TEST] PASS: shared-ocarina-buttons-pairs\n");
    return TEST_PASS;
}

TestResult Test_SharedOcarinaButtonsArrival(void) {
    printf("[TEST] shared-ocarina-buttons-arrival: with the Shared Ocarina Buttons rule on, a button found in one game "
           "is owned in the other on arrival; a game whose own shuffle is off shares nothing; off, nothing crosses "
           "(#1067)\n");
    sSobFailures = 0;
    OoT_SharedButtonsTest_Begin();

    // ---- (1) OFF: nothing crosses -------------------------------------------------
    {
        SobFreezeWorld(false);
        SobOoTDeparts(1, SOB_C_UP);
        SobMMArrives(1, 0u);
        const unsigned mm = MM_SharedButtonsTest_Held();
        printf("[TEST] (1) off, OoT C-Up -> MM: MM holds %02X, pool %08X (expected 00, 00000000)\n", mm,
               (unsigned)Combo_SharedFamiliesOwned());
        SOB_CHECK(mm == 0u, "OFF: OoT's C-Up button reached MM (MM holds %02X)", mm);
        SOB_CHECK(Combo_SharedFamiliesOwned() == 0u, "OFF: a harvest wrote the family bitset (%08X)",
                  (unsigned)Combo_SharedFamiliesOwned());
    }

    // ---- (2) ON, OoT -> MM: the C-Up found in Hyrule is MM's on arrival ----------
    {
        SobFreezeWorld(true);
        SobOoTDeparts(1, SOB_C_UP);
        SobMMArrives(1, 0u);
        const unsigned mm = MM_SharedButtonsTest_Held();
        printf("[TEST] (2) on, OoT C-Up -> MM: MM holds %02X (expected %02X)\n", mm, SOB_C_UP);
        SOB_CHECK(mm == SOB_C_UP,
                  "ON: MM arrived holding %02X after OoT found the C-Up button; it must hold C-Up, and "
                  "only C-Up",
                  mm);
    }

    // ---- (3) ON, MM -> OoT: the A and C-Left found in Termina are OoT's ----------
    {
        SobFreezeWorld(true);
        SobMMDeparts(1, SOB_A | SOB_C_LEFT);
        SobOoTArrives(1, SOB_C_RIGHT);
        const unsigned oot = OoT_SharedButtonsTest_Held();
        printf("[TEST] (3) on, MM A + C-Left -> OoT holding C-Right: OoT holds %02X (expected %02X)\n", oot,
               SOB_A | SOB_C_LEFT | SOB_C_RIGHT);
        SOB_CHECK(oot == (SOB_A | SOB_C_LEFT | SOB_C_RIGHT),
                  "ON: OoT arrived holding %02X after MM found A and C-Left; it must hold them beside its own C-Right",
                  oot);
    }

    // ---- (4) ON: a game whose shuffle is off shares nothing --------------------------
    // OoT's file starts with all five when its own shuffle is off (savefile.cpp);
    // none of them was found, so none may reach an MM that shuffles its buttons.
    {
        SobFreezeWorld(true);
        SobOoTDeparts(0, SOB_ALL);
        SobMMArrives(1, SOB_C_DOWN);
        const unsigned mm = MM_SharedButtonsTest_Held();
        printf("[TEST] (4) on, OoT shuffle off (holds all five) -> MM: MM holds %02X, pool %08X (expected %02X, "
               "00000000)\n",
               mm, (unsigned)Combo_SharedFamiliesOwned(), SOB_C_DOWN);
        SOB_CHECK(mm == SOB_C_DOWN, "ON: an OoT without the button shuffle gave MM buttons it never found (MM %02X)",
                  mm);
        SOB_CHECK(Combo_SharedFamiliesOwned() == 0u,
                  "ON: an OoT without the button shuffle harvested %08X into the pool",
                  (unsigned)Combo_SharedFamiliesOwned());
    }

    // ---- (5) ON, MONOTONIC: an MM stint holding less never takes a button back ----
    {
        SobFreezeWorld(true);
        SobMMDeparts(1, SOB_C_DOWN);
        SobMMDeparts(1, 0u); // a later MM stint; the pool keeps what was found
        SobOoTArrives(1, 0u);
        const unsigned oot = OoT_SharedButtonsTest_Held();
        printf("[TEST] (5) on, MM C-Down then an MM stint without it -> OoT: OoT holds %02X (expected %02X)\n", oot,
               SOB_C_DOWN);
        SOB_CHECK(oot == SOB_C_DOWN, "ON: the shared C-Down button was lost from the pair (OoT holds %02X)", oot);
    }

    OoT_SharedButtonsTest_End();
    // Leave both live saves plain, non-randomizer files for the next row (the
    // AllTests process runs every row in one process).
    OoT_SharedSwordTest_ArmLive();
    MM_SharedSwordTest_ArmLive();
    ComboContext_Init();
    Combo_ResetSharedResourceWatermarks();
    if (sSobFailures != 0) {
        printf("[TEST] FAIL: shared-ocarina-buttons-arrival (%d failure(s))\n", sSobFailures);
        return TEST_FAIL;
    }
    printf("[TEST] PASS: shared-ocarina-buttons-arrival\n");
    return TEST_PASS;
}
