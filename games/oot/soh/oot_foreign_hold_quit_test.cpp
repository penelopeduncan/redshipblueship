/**
 * @file oot_foreign_hold_quit_test.cpp
 * ROM-free, display-free lock for #1635: an Ocarina of Time host of a Majora's
 * Mask item that is held (the full outbox, #1222) or queued (the RC-queue drain
 * has not run yet) when the player quits survives the quit. CTest label
 * "redship", row ForeignHoldSurvivesQuitOoT in CMake/SingleExecutable.cmake,
 * dispatch "foreign-hold-survives-quit-oot" in src/common/test_runner.cpp.
 *
 * WHAT WAS BROKEN. The host's own taken flag is set when the player collects it
 * and reaches the save at the next commit, but the item lived only in the drain's
 * RAM queue or hold list, which OnLoadGame emptied. After a reload the flag said
 * collected and nothing ever gave the item.
 *
 * THE FIX UNDER TEST. The durable pending set (gComboCtx.crossingPendingOoT,
 * Tier-1): set at both flag-hook push sites (hook_handlers.cpp) and at the hold
 * (OoT_Rando_Foreign_HoldPickup), cleared in the call that writes the outbox row
 * or credits the shared pool (OoT_Rando_Foreign_RecordPickup), carried by every
 * commit, never promoted to found by the load reconcile (CheckStateLoadSingleExe.cpp), and restored by
 * OnLoadGame's queue reset (OoT_Rando_Foreign_RestoreHolds through the bridge
 * OoT_Rando_TestResetQueuesForLoad).
 *
 * THE FILE. Four OoT hosts of four MM items, as crossing rows 0..3:
 *   C  the Kokiri Sword chest (a chest flag; the scene-flag hook queues it),
 *   R  the Kokiri Forest bridge rupee (a RandomizerInf; the flag hook queues it),
 *   H  Mido's top-left chest (held for a full outbox, then handed back to the
 *      drain by a freed row, and the player quits before the drain records it),
 *   U  the Lake Hylia freestanding heart piece (queued, but the committed half
 *      no longer holds its flag: a half that went back).
 * C, R and U are queued and never drained (the queue window). R's tracker status
 * reads found at the reload (the newest save says pending: pending wins).
 * R hosts MM's Hookshot, a shared capacity tier (RSBS_SHARED_RES_HOOKSHOT_TIER):
 * its record steps the shared pool at pickup (#1120) and writes no outbox row, so
 * R covers the pool-credit clear and C and H cover the outbox-row clear.
 *
 * LEGS, every one through a real save and load (two commits on disk, the real
 * OnLoadFile seam, OnLoadGame's queue reset):
 *   1 the reconcile does not promote a pending host to found;
 *   2 without a live pairing the restore queues nothing and moves no bit;
 *   3 with the pairing the restore queues C, R and H in row order, resets R's
 *     found status, and drops U's bit without queueing it;
 *   4 the drain records each once and every bit clears: C and H one outbox row
 *     each, R no row and the hookshot pool stepped exactly once (0 to 1);
 *   5 a second save and load queues nothing, the outbox holds one row each for
 *     C and H, and the pool still holds 1 after the reload's drain (a pool host
 *     handed back again would step it to 2, the Longshot);
 *   6 (no save on disk) a check of its own OoT item, queued or in the give slot
 *     and not obtained, holds the save: the pause menu's Play_PerformSave does
 *     nothing; a crossing host alone, or an obtained check, holds nothing.
 *   7 (#1993) the crossing cannot be held, so such checks travel with it: the real
 *     F10 departure lists them (gComboCtx.pendingGivesOoT), the real crossing
 *     commits, a save in Termina and a quit keep the list, and the reload queues
 *     each once. One check per kind of flag a save keeps, one with none, and one
 *     whose flag the saved half lacks. Coming back to OoT without a quit empties
 *     the list instead, for the RAM queue still holds them (leg 8).
 * Every leg runs before any verdict, so a red run shows them all.
 */

#include <z64.h>

#include "context.h"
#include "crossing_store.h"
#include "entrance.h"
#include "foreign_items.h"
#include "game.h"
#include "save.h"
#include "shared_items.h"
#include "shared_resources.h"
#include "tests/test_named_items.h"

#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/item_location.h"
#include "soh/Enhancements/randomizer/logic.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/SaveManager.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
#include "test_scratch.h" // a scratch directory per process

extern "C" SaveContext gSaveContext;
// The seam (games/oot/soh/SaveManager.cpp).
extern "C" void OoT_Combo_OnLoadFileSeam(int32_t fileNum, uint32_t savGeneration,
                                         const RsbsOoTSavIdentity* savIdentity);
// hook_handlers.cpp: the real hooks a host's flag fires, OnLoadGame's queue
// reset, and the bridge that empties the queue the hooks feed.
void RandomizerOnFlagSetHandler(int16_t flagType, int16_t flag);
void RandomizerOnSceneFlagSetHandler(int16_t sceneNum, int16_t flagType, int16_t flag);
extern "C" int OoT_Rando_TestResetQueuesForLoad(void);
extern "C" int OoT_Rando_TestTakeQueuedChecks(uint16_t* out, int cap);
// games/mm/2s2h/Rando/Foreign.cpp: an MM half that is the given pair's world.
extern "C" int MM_Rando_AuthorPairHalfForTest(void* mmHalf, size_t mmHalfSize, uint32_t masterSeed);
// Leg 6 (hook_handlers.cpp, z_play.c, SaveManager.cpp): the save gate for a check whose flag is
// set while its own OoT item waits in the queue or the give slot, the playtest queue bridge, the
// give-slot bridge, the pause menu's save, and the sav directory a row may set.
extern "C" int OoT_Rando_SaveWouldStrandGive(void);
extern "C" int OoT_Rando_Foreign_PlaytestQueueCheck(uint16_t rc);
extern "C" void OoT_Rando_TestQueueGive(uint16_t rc, const GetItemEntry* entry);
extern "C" void Play_PerformSave(PlayState* play);
extern "C" void OoT_SaveManager_SetSavDirectoryForTest(const char* dir);
// Legs 7 and 8 (GameExports_SingleExe.cpp, z_play.c): the F10 departure's freeze driver, what an
// arrival into OoT runs, and the play state the departure flush reads (none here).
extern "C" int Combo_FreezeActiveGameForHotSwap(GameId departing);
extern "C" void OoT_Play_ApplyArrivalShared(void);
extern "C" PlayState* OoT_gPlayState;

namespace {

inline const char* kSaveDir() {
    return rsbs::test::ScratchDirCStr("rsbs_test_foreign_hold_quit");
}
constexpr int kSlot = 0;
constexpr uint32_t kMasterSeed = 0x1635C0DEu;
constexpr uint32_t kSettingsHash = 0x16350001u;
constexpr uint16_t kFillId = 0x0042; // the OoT-bound rows that fill the outbox

// The hosts (location_list.cpp) and their flags.
constexpr RandomizerCheck kChest = RC_KF_KOKIRI_SWORD_CHEST;  // SCENE_KOKIRI_FOREST chest 0x00
constexpr RandomizerCheck kRupee = RC_KF_BRIDGE_RUPEE;        // RAND_INF_KF_BRIDGE_RUPEE
constexpr RandomizerCheck kHeld = RC_KF_MIDOS_TOP_LEFT_CHEST; // SCENE_MIDOS_HOUSE chest 0x00
constexpr RandomizerCheck kUnset = RC_LH_FREESTANDING_POH;    // SCENE_LAKE_HYLIA collectible 0x1E
// Leg 6: a host of its own OoT item (no crossing), and a play state for the pause menu's save.
constexpr RandomizerCheck kNative = RC_KF_MIDOS_TOP_RIGHT_CHEST;
PlayState sPlay;
// Legs 7 and 8: checks of their own OoT items still waiting when the player leaves for Termina,
// in the order they are to be given. kNative is in the give slot, the rest are queued.
constexpr RandomizerCheck kWaitHeart = RC_GV_CRATE_FREESTANDING_POH;       // SCENE_GERUDO_VALLEY collectible 0x02
constexpr RandomizerCheck kWaitToken = RC_KF_GS_KNOW_IT_ALL_HOUSE;         // Gold Skulltula flags 0x0C, bit 0x02
constexpr RandomizerCheck kWaitRupee = RC_KF_BOULDER_RUPEE_1;              // RAND_INF_KF_BOULDER_RUPEE_1
constexpr RandomizerCheck kWaitNoFlag = RC_GANON;                          // no flag a save keeps
constexpr RandomizerCheck kWaitClosed = RC_KF_MIDOS_BOTTOM_LEFT_CHEST;     // its flag is not in the saved half
constexpr RandomizerCheck kNothingPlaced = RC_KF_MIDOS_BOTTOM_RIGHT_CHEST; // no item placed
const RandomizerCheck kWaiting[6] = { kNative, kWaitHeart, kWaitToken, kWaitRupee, kWaitNoFlag, kWaitClosed };
constexpr uint32_t kChestBit = 1u << 0x00;
constexpr uint32_t kHeldBit = 1u << 0x00;
constexpr uint32_t kUnsetBit = 1u << 0x1E;
const RandomizerCheck kHosts[4] = { kChest, kRupee, kHeld, kUnset };
const char* const kHostNames[4] = { "C (chest)", "R (bridge rupee)", "H (held chest)", "U (flag unset)" };
const char* const kItemNames[4] = { "Lens of Truth", "Hookshot", "Odolwa's Remains", "Oath to Order" };
SharedItem sItems[4];

// File-static: SoH's runtime SaveContext is over 100 KB.
SaveContext sSavBase;
SaveContext sCommitted;

std::shared_ptr<Rando::Context> sWorld;
int sFailures = 0;

#define FHQ_CHECK(cond, msg)                                                                  \
    do {                                                                                      \
        if (!(cond)) {                                                                        \
            printf("[TEST] FAIL (foreign-hold-survives-quit-oot): %s  [%s]\n", (msg), #cond); \
            sFailures++;                                                                      \
        }                                                                                     \
    } while (0)

Rando::ItemLocation* Loc(RandomizerCheck rc) {
    return sWorld->GetItemLocation(rc);
}

bool AuthorWorld(void) {
    // SetCheckStatus dispatches a GameInteractor hook.
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    sWorld = Rando::Context::CreateInstance();
    if (sWorld == nullptr) {
        return false;
    }
    sWorld->SetSeed(0x1635);
    if (Rando::StaticData::GetLocation(kChest)->GetName().empty()) {
        Rando::StaticData::InitLocationTable();
    }
    if (Rando::StaticData::RetrieveItem(RG_BLUE_RUPEE).GetName().GetEnglish().empty()) {
        Rando::StaticData::InitItemTable();
    }
    for (RandomizerCheck rc : kHosts) {
        // A crossing host holds OoT's junk cover (ComboLogicEngineOoT.cpp).
        Loc(rc)->SetPlacedItem(RG_BLUE_RUPEE);
        Loc(rc)->SetCheckStatus(RCSHOW_UNCHECKED);
    }
    return true;
}

void ReleaseWorld(void) {
    if (sWorld != nullptr) {
        sWorld->GetLogic()->SetContext(nullptr);
    }
    sWorld.reset();
}

void BlankRandoHalf(SaveContext* s) {
    memset(s, 0, sizeof(SaveContext));
    s->ship.quest.id = QUEST_RANDOMIZER;
    s->fileNum = kSlot;
}

void SetRandoInf(SaveContext* s, RandomizerInf flag) {
    s->ship.randomizerInf[flag >> 4] |= (uint16_t)(1u << (flag & 0xF));
}

void Pair(void) {
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = kMasterSeed;
    gComboCtx.sharedRandoSettingsHash = kSettingsHash;
}

// The world's crossings, rows 0..3 in kHosts order.
bool StoreCrossings(void) {
    ComboCrossing rows[4];
    for (int i = 0; i < 4; i++) {
        rows[i].hostCheck = (uint16_t)kHosts[i];
        rows[i].itemClass = 0;
        rows[i].item = sItems[i];
    }
    Combo_Crossings_Clear();
    return Combo_Crossings_Replace(rows, 4, nullptr, 0) == 4;
}

int FhqRowsHolding(const SharedItem& item) {
    int n = 0;
    for (int i = 0; i < (int)RSBS_SHARED_ITEM_LOGICAL_CAP; i++) {
        const SharedItem* row = Combo_SharedItemSlot(i);
        if (row != nullptr && row->originGame == item.originGame && row->id == item.id) {
            n++;
        }
    }
    return n;
}

// R's item is MM's Hookshot, a shared capacity tier: its pickup steps this pool
// (#1120) instead of writing an outbox row. No slot reads as 0.
int FhqHookshotPool(void) {
    uint16_t v = 0;
    return Combo_GetSharedResource((uint8_t)RSBS_SHARED_RES_HOOKSHOT_TIER, &v) ? (int)v : 0;
}

void NoAward(const SharedItem*, void*) {
}

// The commit the .sav's last save matches (OoT half `sSavBase`), in a fresh slot.
// Returns its generation, which the .sav mirrors, or 0 on failure.
uint32_t CommitSavBase(void) {
    rsbs::SaveManager& mgr = rsbs::SaveManager::Instance();
    mgr.SetSaveDirectory(kSaveDir());
    mgr.DeleteSave(kSlot);
    mgr.ResetSlotSessionState();
    mgr.ArmSlotOnCreate(kSlot);
    mgr.SetActiveSlot(kSlot);

    static std::vector<uint8_t> sMMHalf(MM_SAVE_CONTEXT_SIZE, 0);
    std::fill(sMMHalf.begin(), sMMHalf.end(), (uint8_t)0);
    if (MM_Rando_AuthorPairHalfForTest(sMMHalf.data(), sMMHalf.size(), kMasterSeed) != 1) {
        return 0;
    }
    Context_UpdateShadowCopy(GAME_MM, sMMHalf.data(), sMMHalf.size());

    Context_UpdateShadowCopy(GAME_OOT, &sSavBase, sizeof(SaveContext));
    gComboCtx.sourceGame = GAME_OOT;
    return RsbsSave_Save(kSlot) == 1 ? gComboCtx.commitGeneration : 0;
}

// The process ends: nothing cross-game, and no queue, survives in memory.
void EndProcess(void) {
    ComboContext_Init();
    Combo_ClearSharedItemOutbox();
    Combo_Crossings_Clear();
    Context_ClearAllFrozenStates();
    (void)OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    OoT_Rando_TestQueueGive(0, nullptr);
    rsbs::SaveManager& mgr = rsbs::SaveManager::Instance();
    mgr.ResetSlotSessionState();
    mgr.SetActiveSlot(-1);
}

// Two commits on disk, as the file select later finds them: the one the .sav's
// last save matches, then the quit snapshot, whose OoT half is the live
// gSaveContext and whose Tier-1 carries the live pending set; then the process
// ends. Returns the .sav's mirrored generation, or 0 on failure.
uint32_t CommitAndQuit(void) {
    memcpy(&sCommitted, &gSaveContext, sizeof(SaveContext));
    const uint32_t savGeneration = CommitSavBase();
    if (savGeneration == 0) {
        return 0;
    }
    Context_UpdateShadowCopy(GAME_OOT, &sCommitted, sizeof(SaveContext));
    if (RsbsSave_Save(kSlot) != 1 || gComboCtx.commitGeneration != savGeneration + 1) {
        return 0;
    }
    EndProcess();
    return savGeneration;
}

// LoadFile as OoT's file select runs it: the .sav's base section and tracker
// statuses in memory, then the OnLoadFile seam (which loads the .redsave).
void LoadAsFileSelect(uint32_t savGeneration, const RandomizerCheckStatus statuses[4]) {
    memcpy(&gSaveContext, &sSavBase, sizeof(SaveContext));
    for (int i = 0; i < 4; i++) {
        Loc(kHosts[i])->SetCheckStatus(statuses[i]);
    }
    OoT_Combo_OnLoadFileSeam(kSlot, savGeneration, nullptr);
}

int RunLegs(void) {
    for (int i = 0; i < 4; i++) {
        FHQ_CHECK(TestNamedItem((uint8_t)GAME_MM, kItemNames[i], &sItems[i]), kItemNames[i]);
    }
    Context_InitFrozenStates();
    Context_ClearAllFrozenStates();
    ComboContext_Init();
    Combo_ClearSharedItemOutbox();
    Pair();
    FHQ_CHECK(StoreCrossings(), "setup: the four crossings are stored");
    FHQ_CHECK(Combo_ForeignPairingActive(), "setup: the pairing is live");
    if (sFailures != 0) {
        return 1;
    }
    OoT_Rando_Foreign_ClearHolds();
    (void)OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    BlankRandoHalf(&sSavBase);
    BlankRandoHalf(&gSaveContext);

    // ======================================================================
    // Session 1: the player collects all four, then quits.
    // ======================================================================
    // H: every outbox row holds an item OoT has not redeemed. The player opens
    // Mido's chest (its flag reaches the save when he leaves the house) and the
    // drain holds it: nothing recorded, nothing given.
    int filled = 0;
    for (uint32_t i = 0; i < RSBS_SHARED_ITEM_LOGICAL_CAP; i++) {
        filled += Combo_RecordSharedItemCrossing(GAME_OOT, kFillId) >= 0 ? 1 : 0;
    }
    gSaveContext.sceneFlags[SCENE_MIDOS_HOUSE].chest |= kHeldBit;
    const int held = OoT_Rando_Foreign_HoldPickup((uint16_t)kHeld);
    const bool heldPending = Combo_CrossingPendingOoT_Test((uint16_t)kHeld);
    // A crossing to Termina frees a row; the held chest goes back to the drain's
    // queue, and the player quits before the drain records it.
    gComboCtx.sharedItemsTagged[0].flags |= RSBS_SHARED_ITEM_REDEEMED;
    uint16_t released[4] = {};
    const int releasedCount = OoT_Rando_Foreign_TakeReleasedHolds(released, 4);
    const bool releasedPending = Combo_CrossingPendingOoT_Test((uint16_t)kHeld);
    printf("[TEST] foreign-hold-survives-quit-oot: H outbox filled %d/%u; hold %d, pending %d; handed back %d "
           "(check %u), still pending %d\n",
           filled, (unsigned)RSBS_SHARED_ITEM_LOGICAL_CAP, held, (int)heldPending, releasedCount, (unsigned)released[0],
           (int)releasedPending);
    FHQ_CHECK(filled == (int)RSBS_SHARED_ITEM_LOGICAL_CAP, "setup: every outbox row is recorded");
    FHQ_CHECK(held == 1 && heldPending, "H: the drain holds Mido's chest and marks it pending");
    FHQ_CHECK(releasedCount == 1 && released[0] == (uint16_t)kHeld && releasedPending,
              "H: a freed row hands the held chest back to the drain, and it stays pending until its record");

    // The queue window: C, R and U are collected and queued (the real hooks),
    // and the drain never runs (Link carries a pot, then the player quits).
    gSaveContext.sceneFlags[SCENE_KOKIRI_FOREST].chest |= kChestBit;
    RandomizerOnSceneFlagSetHandler(SCENE_KOKIRI_FOREST, FLAG_SCENE_TREASURE, 0x00);
    SetRandoInf(&gSaveContext, RAND_INF_KF_BRIDGE_RUPEE);
    RandomizerOnFlagSetHandler(FLAG_RANDOMIZER_INF, RAND_INF_KF_BRIDGE_RUPEE);
    gSaveContext.sceneFlags[SCENE_LAKE_HYLIA].collect |= kUnsetBit;
    RandomizerOnSceneFlagSetHandler(SCENE_LAKE_HYLIA, FLAG_SCENE_COLLECTIBLE, 0x1E);
    const bool pendingC = Combo_CrossingPendingOoT_Test((uint16_t)kChest);
    const bool pendingR = Combo_CrossingPendingOoT_Test((uint16_t)kRupee);
    const bool pendingU = Combo_CrossingPendingOoT_Test((uint16_t)kUnset);
    printf("[TEST] foreign-hold-survives-quit-oot: queue window: pending C %d, R %d, U %d (set count %d)\n",
           (int)pendingC, (int)pendingR, (int)pendingU, Combo_CrossingPendingOoT_Count());
    FHQ_CHECK(pendingC && pendingR && pendingU,
              "queue window: both flag hooks mark a queued host of an MM item pending (scene flag and RandomizerInf)");
    // U's committed half went back: it no longer holds the heart piece's flag.
    gSaveContext.sceneFlags[SCENE_LAKE_HYLIA].collect &= ~kUnsetBit;
    // R's tracker status reads found where the reload's .sav section has it
    // (below): the newest save still says pending.

    uint32_t savGeneration = CommitAndQuit();
    FHQ_CHECK(savGeneration != 0, "setup: the two commits are written");
    if (savGeneration == 0) {
        return 1;
    }

    // ======================================================================
    // Session 2: the file select loads the file.
    // ======================================================================
    const RandomizerCheckStatus atLoad[4] = { RCSHOW_UNCHECKED, RCSHOW_SAVED, RCSHOW_UNCHECKED, RCSHOW_UNCHECKED };
    LoadAsFileSelect(savGeneration, atLoad);
    const bool chestOpen = (gSaveContext.sceneFlags[SCENE_KOKIRI_FOREST].chest & kChestBit) != 0;
    const int pendingLoaded = Combo_CrossingPendingOoT_Count();
    const bool chestFound = Loc(kChest)->HasObtained();
    const bool heldFound = Loc(kHeld)->HasObtained();
    printf("[TEST] foreign-hold-survives-quit-oot: after the seam: chest open %d, pending count %d, C found %d, H "
           "found %d, R found %d, pairing %d\n",
           (int)chestOpen, pendingLoaded, (int)chestFound, (int)heldFound, (int)Loc(kRupee)->HasObtained(),
           (int)Combo_ForeignPairingActive());
    FHQ_CHECK(chestOpen && Combo_ForeignPairingActive(), "setup: the newer commit's half and its pairing loaded");
    FHQ_CHECK(pendingLoaded == 4, "the commit carries the pending set: four hosts pending after the load");
    FHQ_CHECK(!chestFound && !heldFound,
              "leg 1: the reconcile must not promote a pending host to found (its item was never delivered)");

    // ---- leg 2: no live pairing ---------------------------------------------
    gComboCtx.sourceIsRando = false;
    const int unpairedQueued = OoT_Rando_TestResetQueuesForLoad();
    const int unpairedPending = Combo_CrossingPendingOoT_Count();
    const int unpairedTaken = OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    gComboCtx.sourceIsRando = true;
    printf("[TEST] foreign-hold-survives-quit-oot: leg 2 unpaired: restored %d, queued %d, pending %d\n",
           unpairedQueued, unpairedTaken, unpairedPending);
    FHQ_CHECK(unpairedQueued == 0 && unpairedTaken == 0, "leg 2: without a live pairing the restore queues nothing");
    FHQ_CHECK(unpairedPending == 4, "leg 2: without a live pairing the restore leaves every bit as the file has it");

    // ---- leg 3: the restore -------------------------------------------------
    const int restored = OoT_Rando_TestResetQueuesForLoad();
    uint16_t queued[8] = {};
    const int queuedCount = OoT_Rando_TestTakeQueuedChecks(queued, 8);
    const bool rupeeFound = Loc(kRupee)->HasObtained();
    const bool unsetPending = Combo_CrossingPendingOoT_Test((uint16_t)kUnset);
    printf("[TEST] foreign-hold-survives-quit-oot: leg 3: restored %d, queued %d: %u %u %u %u; R found %d; U pending "
           "%d\n",
           restored, queuedCount, (unsigned)queued[0], (unsigned)queued[1], (unsigned)queued[2], (unsigned)queued[3],
           (int)rupeeFound, (int)unsetPending);
    FHQ_CHECK(restored == 3 && queuedCount == 3, "leg 3: the restore queues exactly the three hosts whose flag is set");
    FHQ_CHECK(queued[0] == (uint16_t)kChest, "leg 3: the chest queued at the quit is queued again after the reload");
    FHQ_CHECK(queued[1] == (uint16_t)kRupee,
              "leg 3: the bridge rupee (a RandomizerInf host) is queued again, though its tracker status read found "
              "(pending wins)");
    FHQ_CHECK(queued[2] == (uint16_t)kHeld, "leg 3: the held chest is queued again after the reload");
    FHQ_CHECK(!rupeeFound, "leg 3: pending wins: the restore resets the found status of a pending host");
    FHQ_CHECK(!unsetPending, "leg 3: a pending host whose flag the loaded save lacks is no longer pending (and is not "
                             "queued: opening it again queues it)");

    // ---- leg 4: the drain records each once ----------------------------------
    // Termina redeems what OoT owed, so the outbox has room again.
    (void)Combo_RedeemSharedItemsForGame(GAME_OOT, NoAward, nullptr);
    const int poolBeforeDrain = FhqHookshotPool();
    int recorded = 0;
    for (int i = 0; i < queuedCount && i < 8; i++) {
        if (OoT_Rando_Foreign_RecordPickup(queued[i]) == 1) {
            recorded++;
            Loc((RandomizerCheck)queued[i])->SetCheckStatus(RCSHOW_COLLECTED); // as the drain marks it
        }
    }
    int rows[4];
    for (int i = 0; i < 4; i++) {
        rows[i] = FhqRowsHolding(sItems[i]);
    }
    const int pendingAfterDrain = Combo_CrossingPendingOoT_Count();
    const int poolAfterDrain = FhqHookshotPool();
    printf("[TEST] foreign-hold-survives-quit-oot: leg 4: recorded %d; rows C %d R %d H %d U %d; hookshot pool %d -> "
           "%d; pending %d\n",
           recorded, rows[0], rows[1], rows[2], rows[3], poolBeforeDrain, poolAfterDrain, pendingAfterDrain);
    FHQ_CHECK(recorded == 3, "leg 4: the drain records each of the three restored hosts");
    FHQ_CHECK(rows[0] == 1 && rows[2] == 1 && rows[3] == 0,
              "leg 4: each restored outbox host (C, H) records its MM item in exactly one row, U in none");
    FHQ_CHECK(rows[1] == 0 && poolBeforeDrain == 0 && poolAfterDrain == 1,
              "leg 4: R's Hookshot (a shared tier) steps the shared pool exactly once at pickup and writes no outbox "
              "row (#1120)");
    FHQ_CHECK(pendingAfterDrain == 0, "leg 4: the record or the pool credit clears each host's pending bit");

    // ---- leg 5: save and load again ------------------------------------------
    BlankRandoHalf(&sSavBase); // the .sav's base is still the one before any of it
    savGeneration = CommitAndQuit();
    FHQ_CHECK(savGeneration != 0, "leg 5 setup: the two commits are written");
    if (savGeneration == 0) {
        return 1;
    }
    const RandomizerCheckStatus delivered[4] = { RCSHOW_SAVED, RCSHOW_SAVED, RCSHOW_SAVED, RCSHOW_UNCHECKED };
    LoadAsFileSelect(savGeneration, delivered);
    const int pendingSecond = Combo_CrossingPendingOoT_Count();
    const int restoredSecond = OoT_Rando_TestResetQueuesForLoad();
    uint16_t queuedAgain[8] = {};
    const int queuedSecond = OoT_Rando_TestTakeQueuedChecks(queuedAgain, 8);
    // Drain whatever the reload handed back, as the RC-queue drain would: a host
    // left pending would be recorded (or, for R, credited to the pool) again here.
    int recordedSecond = 0;
    for (int i = 0; i < queuedSecond && i < 8; i++) {
        recordedSecond += OoT_Rando_Foreign_RecordPickup(queuedAgain[i]) == 1 ? 1 : 0;
    }
    for (int i = 0; i < 4; i++) {
        rows[i] = FhqRowsHolding(sItems[i]);
    }
    const int poolSecond = FhqHookshotPool();
    printf("[TEST] foreign-hold-survives-quit-oot: leg 5: pending %d, restored %d, queued %d, recorded %d; rows C %d "
           "R %d H %d U %d; hookshot pool %d\n",
           pendingSecond, restoredSecond, queuedSecond, recordedSecond, rows[0], rows[1], rows[2], rows[3], poolSecond);
    FHQ_CHECK(pendingSecond == 0 && restoredSecond == 0 && queuedSecond == 0 && recordedSecond == 0,
              "leg 5: a delivered host is not pending in the next commit, so a second reload queues nothing (a host "
              "queued again would send its item a second time)");
    FHQ_CHECK(rows[0] == 1 && rows[1] == 0 && rows[2] == 1 && rows[3] == 0,
              "leg 5: the reloaded outbox holds exactly one row per outbox host (C, H) and none for R or U");
    FHQ_CHECK(poolSecond == 1,
              "leg 5: the reloaded pool holds R's Hookshot once: a pool-credited host is not credited again after a "
              "reload (2 would be a second step, the Longshot)");
    for (int i = 0; i < 4; i++) {
        printf("[TEST] foreign-hold-survives-quit-oot:   %s hosts %s%s\n", kHostNames[i], kItemNames[i],
               i == 1 ? " (a shared tier: credited to the pool at pickup, no outbox row)" : "");
    }
    return 0;
}

/**
 * Leg 6, A CHECK OF ITS OWN OoT ITEM. The same queue holds it from its flag hook until the
 * drain gives it, and the drain waits while Link carries something; pausing does not wait,
 * and nothing saves its pending state, so a save in that window kept the flag and lost the
 * item for good (the flag hooks never fire again for a set flag). While it waits, the
 * pause menu's save (Play_PerformSave, the game over's beside it, the autosave and the quit
 * snapshot) is refused; a host of an MM item in the same queue is not held (its #1635 bit
 * is saved with it), and nothing is held once the check is obtained.
 */
void RunNativePendingLeg(void) {
    if (SaveManager::Instance == nullptr) {
        SaveManager::Instance = new SaveManager(); // kept alive, like every other *::Instance singleton
    }
    OoT_SaveManager_SetSavDirectoryForTest(kSaveDir());
    (void)OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    OoT_Rando_TestQueueGive(0, nullptr);
    Loc(kNative)->SetPlacedItem(RG_LENS_OF_TRUTH);
    Loc(kNative)->SetCheckStatus(RCSHOW_UNCHECKED);
    Loc(kChest)->SetCheckStatus(RCSHOW_UNCHECKED); // a crossing host, not obtained

    const int empty = OoT_Rando_SaveWouldStrandGive();
    (void)OoT_Rando_Foreign_PlaytestQueueCheck((uint16_t)kChest);
    const int foreignOnly = OoT_Rando_SaveWouldStrandGive();
    (void)OoT_Rando_Foreign_PlaytestQueueCheck((uint16_t)kNative);
    const int nativeQueued = OoT_Rando_SaveWouldStrandGive();

    // The pause menu's save with the native host queued. fileNum 0xFE: SaveManager writes
    // nothing for it, so even a save that goes through only marks the save in RAM.
    std::memset(&sPlay, 0, sizeof(PlayState));
    sPlay.sceneNum = SCENE_KOKIRI_FOREST;
    gSaveContext.fileNum = 0xFE;
    gSaveContext.savedSceneNum = SCENE_LAKE_HYLIA;
    Play_PerformSave(&sPlay);
    const int refusedScene = gSaveContext.savedSceneNum;

    (void)OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    // A plain item: a progressive one asks OTRGlobals for its next tier, which no headless row has.
    const GetItemEntry entry = Rando::StaticData::RetrieveItem(RG_LENS_OF_TRUTH).GetGIEntry_Copy();
    OoT_Rando_TestQueueGive((uint16_t)kNative, &entry);
    const int inSlot = OoT_Rando_SaveWouldStrandGive();
    Loc(kNative)->SetCheckStatus(RCSHOW_COLLECTED);
    const int obtained = OoT_Rando_SaveWouldStrandGive();
    OoT_Rando_TestQueueGive(0, nullptr);
    Play_PerformSave(&sPlay);
    const int allowedScene = gSaveContext.savedSceneNum;
    printf("[TEST] foreign-hold-survives-quit-oot: leg 6: stranded empty %d, crossing host %d, native queued %d, in "
           "the slot %d, obtained %d; saved scene refused %d / allowed %d\n",
           empty, foreignOnly, nativeQueued, inSlot, obtained, refusedScene, allowedScene);
    FHQ_CHECK(empty == 0 && foreignOnly == 0,
              "leg 6: an empty queue, or one holding only a host of an MM item (#1635 saves it), holds no save");
    FHQ_CHECK(nativeQueued == 1 && inSlot == 1,
              "leg 6: a queued or slotted check of its own OoT item, not yet obtained, holds the save");
    FHQ_CHECK(refusedScene == SCENE_LAKE_HYLIA,
              "leg 6: the pause menu's save went through while a check's item waited: the save keeps the flag and "
              "the item is lost for good");
    FHQ_CHECK(obtained == 0 && allowedScene == SCENE_KOKIRI_FOREST,
              "leg 6: once the check is obtained the save is not held, and goes through");
    Loc(kNative)->SetPlacedItem(RG_NONE);
    OoT_SaveManager_SetSavDirectoryForTest(nullptr);
}

// Link touches the waiting checks while his hands are busy: each flag reaches the live save and
// its real hook queues the check, one of them (kNative) already in the give slot. A host of an MM
// item (kChest) is queued among them.
void TouchWaitingChecks(void) {
    for (RandomizerCheck rc : kWaiting) {
        Loc(rc)->SetPlacedItem(RG_LENS_OF_TRUTH);
        Loc(rc)->SetCheckStatus(RCSHOW_UNCHECKED);
    }
    Loc(kChest)->SetCheckStatus(RCSHOW_UNCHECKED);
    sWorld->GetOption(RSK_SHUFFLE_TOKENS).Set(RO_TOKENSANITY_ALL); // unshuffled, a token queues nothing
    BlankRandoHalf(&gSaveContext);

    gSaveContext.sceneFlags[SCENE_MIDOS_HOUSE].chest |= 1u << 0x01;
    const GetItemEntry entry = Rando::StaticData::RetrieveItem(RG_LENS_OF_TRUTH).GetGIEntry_Copy();
    OoT_Rando_TestQueueGive((uint16_t)kNative, &entry);

    gSaveContext.sceneFlags[SCENE_GERUDO_VALLEY].collect |= 1u << 0x02;
    RandomizerOnSceneFlagSetHandler(SCENE_GERUDO_VALLEY, FLAG_SCENE_COLLECTIBLE, 0x02);
    gSaveContext.sceneFlags[SCENE_KOKIRI_FOREST].chest |= kChestBit;
    RandomizerOnSceneFlagSetHandler(SCENE_KOKIRI_FOREST, FLAG_SCENE_TREASURE, 0x00);
    gSaveContext.gsFlags[0x0C >> 2] |= 0x02; // SET_GS_FLAGS(0x0C, 0x02), as En_Si does before its hook
    RandomizerOnFlagSetHandler(FLAG_GS_TOKEN, (int16_t)Rando::StaticData::GetLocation(kWaitToken)->GetActorParams());
    SetRandoInf(&gSaveContext, RAND_INF_KF_BOULDER_RUPEE_1);
    RandomizerOnFlagSetHandler(FLAG_RANDOMIZER_INF, RAND_INF_KF_BOULDER_RUPEE_1);
    (void)OoT_Rando_Foreign_PlaytestQueueCheck((uint16_t)kWaitNoFlag);
    (void)OoT_Rando_Foreign_PlaytestQueueCheck((uint16_t)kWaitClosed); // no flag set for it
}

// The player touches the checks and leaves for Termina with F10: the last OoT save is on disk, the
// real driver flushes and freezes OoT, and the real crossing commits. Returns the .sav's
// generation, or 0 on failure; *crossed is what the crossing's commit returned.
uint32_t LeaveForTermina(int* crossed) {
    EndProcess();
    OoT_Rando_Foreign_ClearHolds();
    Pair();
    BlankRandoHalf(&sSavBase);
    const uint32_t savGeneration = StoreCrossings() ? CommitSavBase() : 0;
    TouchWaitingChecks();
    const bool froze = Combo_FreezeActiveGameForHotSwap(GAME_OOT) == 1;
    *crossed = Switch_CommitCrossing(GAME_OOT, GAME_MM);
    return froze ? savGeneration : 0;
}

bool ListIs(const RandomizerCheck* want, int count) {
    bool same = Combo_PendingGivesOoT_Listed() == count && (int)gComboCtx.pendingGivesOoT.count == count;
    for (int i = 0; i < count; i++) {
        same = same && gComboCtx.pendingGivesOoT.checks[i] == (uint16_t)want[i];
    }
    return same;
}

/**
 * Leg 7, LEFT FOR TERMINA WHILE ITEMS WAIT, SAVED THERE, QUIT (#1993). OoT's half is frozen with
 * the checks' flags in it, and every save made in Termina writes that half. The items waited only
 * in OoT's RAM queue, so after the quit the flags said taken and nothing gave the items.
 */
void RunCrossedPendingLeg(void) {
    int crossed = 0;
    const uint32_t savGeneration = LeaveForTermina(&crossed);
    const bool listedAll = ListIs(kWaiting, 6);
    // The player saves in Termina and quits.
    const int savedInTermina = RsbsSave_Save(kSlot);
    printf("[TEST] foreign-hold-survives-quit-oot: leg 7: left with %d waiting (listed in order %d), crossing "
           "committed %d, saved in Termina %d\n",
           Combo_PendingGivesOoT_Listed(), (int)listedAll, crossed, savedInTermina);
    FHQ_CHECK(savGeneration != 0, "leg 7 setup: the last OoT save is written and the F10 departure freezes");
    FHQ_CHECK(listedAll, "leg 7: the departure lists every check whose own item waits, the give slot's first, then the "
                         "queue's in order, and no host of an MM item");
    FHQ_CHECK(crossed == 1 && savedInTermina == 1, "leg 7: the crossing commits while items wait, and so does the save "
                                                   "in Termina");
    EndProcess();
    if (savGeneration == 0) {
        return;
    }

    // The file select loads the file. The token's status reads found, as the .sav has it.
    for (RandomizerCheck rc : kWaiting) {
        Loc(rc)->SetCheckStatus(rc == kWaitToken ? RCSHOW_SAVED : RCSHOW_UNCHECKED);
    }
    const RandomizerCheckStatus untouched[4] = { RCSHOW_UNCHECKED, RCSHOW_UNCHECKED, RCSHOW_UNCHECKED,
                                                 RCSHOW_UNCHECKED };
    LoadAsFileSelect(savGeneration, untouched);
    const bool flagsLoaded = (gSaveContext.sceneFlags[SCENE_GERUDO_VALLEY].collect & (1u << 0x02)) != 0;
    const bool listLoaded = ListIs(kWaiting, 6);
    const bool promoted =
        Loc(kNative)->HasObtained() || Loc(kWaitHeart)->HasObtained() || Loc(kWaitRupee)->HasObtained();
    const int restored = OoT_Rando_TestResetQueuesForLoad();
    const int holdsSave = OoT_Rando_SaveWouldStrandGive();
    const int listedAfter = Combo_PendingGivesOoT_Listed();
    const bool tokenFound = Loc(kWaitToken)->HasObtained();
    uint16_t queued[16] = {};
    const int queuedCount = OoT_Rando_TestTakeQueuedChecks(queued, 16);
    const RandomizerCheck want[6] = { kChest, kNative, kWaitHeart, kWaitToken, kWaitRupee, kWaitNoFlag };
    bool asWanted = queuedCount == 6 && restored == 6;
    printf("[TEST] foreign-hold-survives-quit-oot: leg 7: after the reload: flags loaded %d, list loaded %d, promoted "
           "%d; restored %d, queued %d:",
           (int)flagsLoaded, (int)listLoaded, (int)promoted, restored, queuedCount);
    for (int i = 0; i < queuedCount && i < 16; i++) {
        printf(" %u", (unsigned)queued[i]);
        asWanted = asWanted && i < 6 && queued[i] == (uint16_t)want[i];
    }
    printf("; token found %d, holds the save %d, still listed %d\n", (int)tokenFound, holdsSave, listedAfter);
    FHQ_CHECK(flagsLoaded && listLoaded, "leg 7: the file saved in Termina holds the flags and, beside them, the list");
    FHQ_CHECK(!promoted, "leg 7: the reconcile must not promote a waiting check to found (its item was never given)");
    FHQ_CHECK(asWanted, "leg 7: the reload queues each waiting item once, in the order they were to be given: a chest, "
                        "a collectible, a Gold Skulltula token, a RandomizerInf and a check with no saved flag; not "
                        "the one whose flag the loaded save lacks");
    FHQ_CHECK(!tokenFound, "leg 7: the list beats the tracker: a waiting check that reads found is reset, or the drain "
                           "would skip it as given");
    FHQ_CHECK(holdsSave == 1, "leg 7: the restored items hold OoT's save until they are given");
    FHQ_CHECK(listedAfter == 0, "leg 7: the restore empties the list: OoT's queue has the items now, and the next save "
                                "must not list them again");

    // The next load of a list like this gives nothing for an entry that owes nothing.
    gSaveContext.sceneFlags[SCENE_MIDOS_HOUSE].chest |= 1u << 0x03; // kNothingPlaced's own flag
    Combo_CrossingPendingOoT_Clear((uint16_t)kChest);
    Loc(kWaitNoFlag)->SetCheckStatus(RCSHOW_COLLECTED);
    Combo_PendingGivesOoT_Add((uint16_t)RC_MAX);
    Combo_PendingGivesOoT_Add((uint16_t)kNothingPlaced);
    Combo_PendingGivesOoT_Add((uint16_t)kChest);
    Combo_PendingGivesOoT_Add((uint16_t)kWaitNoFlag);
    const int listedOwing = Combo_PendingGivesOoT_Listed();
    const int restoredOwing = OoT_Rando_TestResetQueuesForLoad();
    printf("[TEST] foreign-hold-survives-quit-oot: leg 7: %d entries that owe nothing: %d queued\n", listedOwing,
           restoredOwing);
    FHQ_CHECK(listedOwing == 4 && restoredOwing == 0,
              "leg 7: no such check, no item placed, a host of an MM item, and a check with no saved flag that is "
              "already obtained each queue nothing");
    EndProcess();
}

/**
 * Leg 8, BACK IN HYRULE WITHOUT A QUIT (#1993). OoT's RAM queue is still there and gives the items
 * itself. The crossing back must still save the list (the player can be killed before he has them),
 * and the arrival must then empty it, or OoT's next save would list items already given.
 */
void RunReturnedPendingLeg(void) {
    int crossed = 0;
    const uint32_t savGeneration = LeaveForTermina(&crossed);
    static std::vector<uint8_t> sTermina(MM_SAVE_CONTEXT_SIZE, 0);
    const bool termina = MM_Rando_AuthorPairHalfForTest(sTermina.data(), sTermina.size(), kMasterSeed) == 1;
    Context_FreezeState(GAME_MM, MM_ENTR_SOUTH_CLOCK_TOWN_0, sTermina.data(), sTermina.size());
    const int crossedBack = Switch_CommitCrossing(GAME_MM, GAME_OOT);
    const bool listedOnTheWay = ListIs(kWaiting, 6);
    OoT_Play_ApplyArrivalShared();
    const int listedInHyrule = Combo_PendingGivesOoT_Listed();
    uint16_t queued[16] = {};
    const int queuedCount = OoT_Rando_TestTakeQueuedChecks(queued, 16);
    printf("[TEST] foreign-hold-survives-quit-oot: leg 8: crossed %d, back %d (still listed %d); in Hyrule %d listed, "
           "%d queued\n",
           crossed, crossedBack, (int)listedOnTheWay, listedInHyrule, queuedCount);
    FHQ_CHECK(savGeneration != 0 && crossed == 1 && termina && crossedBack == 1, "leg 8 setup: both crossings commit");
    FHQ_CHECK(listedOnTheWay, "leg 8: the crossing back still saves the list: the items are not given yet");
    FHQ_CHECK(listedInHyrule == 0, "leg 8: the arrival empties the list, for the queue gives the items");
    FHQ_CHECK(queuedCount == 6, "leg 8: the arrival queues nothing again: the five queued natives and the crossing "
                                "host, as they were left");

    // A departure from the title screen owes nothing: what is left in the queue there belongs to
    // the file quit from, and its next load decides.
    (void)OoT_Rando_Foreign_PlaytestQueueCheck((uint16_t)kWaitHeart);
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    (void)Combo_FreezeActiveGameForHotSwap(GAME_OOT);
    const int listedInPlay = Combo_PendingGivesOoT_Listed();
    gSaveContext.gameMode = GAMEMODE_TITLE_SCREEN;
    (void)Combo_FreezeActiveGameForHotSwap(GAME_OOT);
    const int listedAtTitle = Combo_PendingGivesOoT_Listed();
    // A new file starts with nothing waiting.
    Combo_PendingGivesOoT_Add((uint16_t)kWaitHeart);
    Context_InvalidateSessionOnNewGame(1, kMasterSeed);
    const int listedInNewFile = Combo_PendingGivesOoT_Listed();
    printf("[TEST] foreign-hold-survives-quit-oot: leg 8: listed leaving in play %d, leaving from the title %d, in a "
           "new file %d\n",
           listedInPlay, listedAtTitle, listedInNewFile);
    FHQ_CHECK(listedInPlay == 2 && listedAtTitle == 0,
              "leg 8: each departure lists afresh (the give slot and the one queued), and one from the title screen "
              "lists nothing");
    FHQ_CHECK(listedInNewFile == 0, "leg 8: a new file starts with nothing waiting");
    EndProcess();
}

} // namespace

extern "C" int OoT_ForeignHoldSurvivesQuit_RunHeadless(void) {
    printf("[TEST] foreign-hold-survives-quit-oot: an OoT host of an MM item held or queued at a quit is given after "
           "the reload, once (#1635)\n");
    sFailures = 0;
    if (!AuthorWorld()) {
        printf("[TEST] FAIL (foreign-hold-survives-quit-oot): could not create a Rando::Context\n");
        return 1;
    }
    const int setup = RunLegs();
    RunNativePendingLeg();
    PlayState* const play = OoT_gPlayState;
    OoT_gPlayState = nullptr;
    RunCrossedPendingLeg();
    RunReturnedPendingLeg();
    OoT_gPlayState = play;

    // Leave process state clean for whatever runs next, on pass or fail.
    (void)OoT_Rando_TestTakeQueuedChecks(nullptr, 0);
    OoT_Rando_TestQueueGive(0, nullptr);
    OoT_Rando_Foreign_ClearHolds();
    rsbs::SaveManager& mgr = rsbs::SaveManager::Instance();
    mgr.DeleteSave(kSlot);
    mgr.ResetSlotSessionState();
    mgr.SetActiveSlot(-1);
    mgr.SetSaveDirectory("Save");
    ComboContext_Init();
    Combo_ClearSharedItemOutbox();
    Combo_Crossings_Clear();
    Context_ClearAllFrozenStates();
    memset(&gSaveContext, 0, sizeof(SaveContext));
    ReleaseWorld();

    if (setup != 0 || sFailures != 0) {
        printf("[TEST] FAIL (foreign-hold-survives-quit-oot): %d failure(s)\n", sFailures);
        return 1;
    }
    printf("[TEST] PASS: an OoT host held or queued at a quit is given after the reload, once, and so is OoT's own "
           "item left waiting at a crossing\n");
    return 0;
}
