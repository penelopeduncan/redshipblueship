/**
 * @file oot_shared_songs_test.cpp
 * OoT's half of the Shared Epona's Song / Shared Song of Storms lock (#1066; the
 * rules are RSBS_XITEM_SHARED_SONG_EPONA and RSBS_XITEM_SHARED_SONG_STORMS in
 * src/common/foreign_items.h).
 *
 * THE SHIM HELPERS the redship row `shared-songs-merge`
 * (src/common/tests/test_shared_songs.c) drives OoT's REAL
 * OoT_HarvestSharedResources / OoT_ApplySharedResources through. They only put
 * a song's quest bit in a known state and read it back; every merge decision is
 * the production shims' and the registered family member's. A song is playable
 * on OoT's ocarina exactly when its quest bit is set: the staff builds its
 * available-song mask from the quest bits alone (z_message_PAL.c, the
 * CHECK_QUEST_ITEM(QUEST_SONG_MINUET + i) loop), so the bit is the whole of
 * "knowing" the song. `song` is 0 for Epona's Song and 1 for the Song of Storms.
 *
 * THE WORLD READERS the rando rows `shared-songs-one-copy-*` (#1085) count with:
 * how many of OoT's own checks hold a song in the generated world, and which
 * vanilla songs are still at their vanilla checks. They read the seed context
 * only.
 *
 * THE EPONA HELPERS shared-songs-merge's Skip Epona Race leg (#1351) drives
 * OoT's REAL arrival and load seams through: they put OoT's live save and the
 * seed context's Skip Epona Race in a known state and read Epona's flag back.
 */

#include <cstring>
#include <memory>

// At file scope, not inside an extern "C" block: z64.h includes <memory> under
// C++ (oot_shared_kokiri_sword_test.cpp says why).
#include <z64.h>
#include "variables.h"
#include "macros.h"
#include "soh/OTRGlobals.h"
#include "soh/Enhancements/randomizer/randomizer.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/logic.h"
#include "soh/Enhancements/item-tables/ItemTableManager.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"

namespace {
int OoTSongQuestBit(int song) {
    return (song == 0) ? (int)QUEST_SONG_EPONA : (int)QUEST_SONG_STORMS;
}
} // namespace

/** Teach (1) or forget (0) the song, as OoT's own Item_Give(ITEM_SONG_*) writes
 *  it: its quest bit and nothing else. */
extern "C" void OoT_SharedSongsTest_SetHeld(int song, int held) {
    const uint32_t bit = 1u << OoTSongQuestBit(song);
    if (held != 0) {
        gSaveContext.inventory.questItems |= bit;
    } else {
        gSaveContext.inventory.questItems &= ~bit;
    }
}

/** 1 when OoT knows the song (its ocarina can play it), else 0. */
extern "C" int OoT_SharedSongsTest_Held(int song) {
    return CHECK_QUEST_ITEM(OoTSongQuestBit(song)) ? 1 : 0;
}

/** OoT's pool id for the song: the RG_* its pool places it as. */
extern "C" int OoT_SharedSongsTest_PoolId(int song) {
    return (song == 0) ? (int)RG_EPONAS_SONG : (int)RG_SONG_OF_STORMS;
}

// ---- #1351: Skip Epona Race's Epona -------------------------------------------

namespace {
/** The seed context Skip Epona Race is read from. Rando::Context keeps its
 *  instance as a weak pointer, so a ROM-free row must hold one for as long as
 *  it reads it (oot_shared_ocarina_buttons_test.cpp does the same). */
std::shared_ptr<Rando::Context> sEponaContext;
bool sEponaCreatedContext = false;
uint8_t sEponaPriorSkip = 0;
} // namespace

/** Hold OoT's seed context for the leg (creating one in a process that never
 *  generated) and remember its Skip Epona Race value. */
extern "C" void OoT_SharedSongsTest_EponaBegin(void) {
    sEponaContext = Rando::Context::GetInstance();
    sEponaCreatedContext = false;
    if (sEponaContext == nullptr) {
        sEponaContext = Rando::Context::CreateInstance();
        sEponaCreatedContext = true;
    }
    sEponaPriorSkip = sEponaContext->GetOption(RSK_SKIP_EPONA_RACE).Get();
}

/** Put Skip Epona Race back and let go of the context EponaBegin held. */
extern "C" void OoT_SharedSongsTest_EponaEnd(void) {
    if (sEponaContext == nullptr) {
        return;
    }
    sEponaContext->GetOption(RSK_SKIP_EPONA_RACE).Set(sEponaPriorSkip);
    if (sEponaCreatedContext) {
        sEponaContext->GetLogic()->SetContext(nullptr);
    }
    sEponaContext.reset();
    sEponaCreatedContext = false;
}

/** OoT's live save as a randomizer file (@p rando 1) or a vanilla one (0), with
 *  Skip Epona Race @p skip (0 Don't Skip, 1 Skip) and Epona not obtained. Call
 *  after OoT_SharedSwordTest_ArmLive and OoT_SharedSongsTest_EponaBegin. */
extern "C" void OoT_SharedSongsTest_SetEponaFile(int rando, int skip) {
    gSaveContext.ship.quest.id = (rando != 0) ? QUEST_RANDOMIZER : QUEST_NORMAL;
    if (sEponaContext != nullptr) {
        sEponaContext->GetOption(RSK_SKIP_EPONA_RACE)
            .Set((uint8_t)(skip != 0 ? RO_GENERIC_SKIP : RO_GENERIC_DONT_SKIP));
    }
    gSaveContext.eventChkInf[EVENTCHKINF_EPONA_OBTAINED >> 4] &= (u16) ~(1u << (EVENTCHKINF_EPONA_OBTAINED & 0xF));
}

/** 1 when OoT's save has Epona (EVENTCHKINF_EPONA_OBTAINED, the flag every
 *  summon reads), else 0. */
extern "C" int OoT_SharedSongsTest_EponaObtained(void) {
    return GET_EVENTCHKINF(EVENTCHKINF_EPONA_OBTAINED) ? 1 : 0;
}

// hook_handlers.cpp: the randomizer's item-receive hook, and the give slot's test bridge.
void RandomizerOnItemReceiveHandler(GetItemEntry receivedItemEntry);
extern "C" void OoT_Rando_TestQueueGive(uint16_t rc, const GetItemEntry* entry);

/** #1917 (SoH d74cf3376): Epona's Song received while a check holds the give slot, through OoT's REAL
 *  item-receive hook (the only path that is not OoT_ReconcileEponaObtained). The slot holds Malon's check with
 *  another entry, so the hook's tracker-and-save branch (a live file's) stays out; the song line runs either way.
 *  The slot is freed and the OnFlagSet hooks are set aside for the call. */
extern "C" void OoT_SharedSongsTest_ReceiveQueuedEponaSong(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    decltype(GameInteractor::RegisteredGameHooks<GameInteractor::OnFlagSet>::functions) functions;
    decltype(GameInteractor::RegisteredGameHooks<GameInteractor::OnFlagSet>::functionsForFilter) filters;
    functions.swap(GameInteractor::RegisteredGameHooks<GameInteractor::OnFlagSet>::functions);
    filters.swap(GameInteractor::RegisteredGameHooks<GameInteractor::OnFlagSet>::functionsForFilter);
    GetItemEntry slot;
    std::memset(&slot, 0, sizeof(slot));
    slot.modIndex = MOD_RANDOMIZER;
    slot.itemId = RG_BLUE_RUPEE;
    slot.getItemId = RG_BLUE_RUPEE;
    OoT_Rando_TestQueueGive((uint16_t)RC_SONG_FROM_MALON, &slot);
    GetItemEntry song;
    std::memset(&song, 0, sizeof(song));
    song.modIndex = MOD_NONE;
    song.itemId = ITEM_SONG_EPONA;
    RandomizerOnItemReceiveHandler(song);
    OoT_Rando_TestQueueGive(0, nullptr);
    functions.swap(GameInteractor::RegisteredGameHooks<GameInteractor::OnFlagSet>::functions);
    filters.swap(GameInteractor::RegisteredGameHooks<GameInteractor::OnFlagSet>::functionsForFilter);
}

// ---- #1085: the world readers ------------------------------------------------

namespace {
/** OoT's vanilla song placement, item_pool.cpp's Shuffle Songs Off block. */
struct OoTVanillaSong {
    RandomizerCheck rc;
    RandomizerGet song;
};
const OoTVanillaSong kOoTVanillaSongs[] = {
    { RC_SHEIK_IN_FOREST, RG_MINUET_OF_FOREST },
    { RC_SHEIK_IN_CRATER, RG_BOLERO_OF_FIRE },
    { RC_SHEIK_IN_ICE_CAVERN, RG_SERENADE_OF_WATER },
    { RC_SHEIK_AT_COLOSSUS, RG_REQUIEM_OF_SPIRIT },
    { RC_SHEIK_IN_KAKARIKO, RG_NOCTURNE_OF_SHADOW },
    { RC_SHEIK_AT_TEMPLE, RG_PRELUDE_OF_LIGHT },
    { RC_SONG_FROM_IMPA, RG_ZELDAS_LULLABY },
    { RC_SONG_FROM_MALON, RG_EPONAS_SONG },
    { RC_SONG_FROM_SARIA, RG_SARIAS_SONG },
    { RC_SONG_FROM_ROYAL_FAMILYS_TOMB, RG_SUNS_SONG },
    { RC_SONG_FROM_OCARINA_OF_TIME, RG_SONG_OF_TIME },
    { RC_SONG_FROM_WINDMILL, RG_SONG_OF_STORMS },
};

RandomizerGet OoTPlacedAt(const std::shared_ptr<Rando::Context>& ctx, RandomizerCheck rc) {
    Rando::ItemLocation* il = ctx->GetItemLocation(rc);
    return (il == nullptr) ? RG_NONE : il->GetPlacedRandomizerGet();
}
} // namespace

/** How many of the generated world's OoT checks hold @p rg (an RG_* id), or -1
 *  with no seed context. */
extern "C" int OoT_SharedSongsTest_WorldCopies(int rg) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    int copies = 0;
    for (const RandomizerCheck rc : ctx->allLocations) {
        if (OoTPlacedAt(ctx, rc) == (RandomizerGet)rg) {
            copies++;
        }
    }
    return copies;
}

/** How many of the twelve vanilla songs NOT among @p sharedRgs (RG_* ids) are at
 *  their vanilla check, or -1 with no seed context. */
extern "C" int OoT_SharedSongsTest_OtherVanillaSongsAtHome(const int* sharedRgs, int sharedCount) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    int atHome = 0;
    for (const OoTVanillaSong& v : kOoTVanillaSongs) {
        bool shared = false;
        for (int i = 0; sharedRgs != nullptr && i < sharedCount; i++) {
            shared = shared || sharedRgs[i] == (int)v.song;
        }
        if (!shared && OoTPlacedAt(ctx, v.rc) == v.song) {
            atHome++;
        }
    }
    return atHome;
}

/** The number of vanilla songs OoT_SharedSongsTest_OtherVanillaSongsAtHome walks. */
extern "C" int OoT_SharedSongsTest_VanillaSongCount(void) {
    return (int)(sizeof(kOoTVanillaSongs) / sizeof(kOoTVanillaSongs[0]));
}

// ---- #1169 XW10: the shared warp songs' OoT members ---------------------------
//
// `song` is the warp song's index (src/common/warp_song_family.h): 0 the Song of
// Soaring (OoT), owned through RAND_INF_OBTAINED_SONG_OF_SOARING_OOT; 1 .. 6 the
// Minuet of Forest .. the Prelude of Light, owned through their quest bits. The
// flag is written straight into the saved words, as z_actor.c's
// Flags_SetRandomizerInf stores it, without its flag-set hook (a ROM-free row).

namespace {
bool OoTWarpSongIndexOk(int song) {
    return song >= 0 && song <= 6;
}
} // namespace

extern "C" void OoT_SharedWarpSongsTest_SetHeld(int song, int held) {
    if (!OoTWarpSongIndexOk(song)) {
        return;
    }
    if (song == 0) {
        const int flag = (int)RAND_INF_OBTAINED_SONG_OF_SOARING_OOT;
        const u16 bit = (u16)(1u << (flag & 0xF));
        if (held != 0) {
            gSaveContext.ship.randomizerInf[flag >> 4] |= bit;
        } else {
            gSaveContext.ship.randomizerInf[flag >> 4] &= (u16)~bit;
        }
        return;
    }
    const uint32_t bit = 1u << ((int)QUEST_SONG_MINUET + song - 1);
    if (held != 0) {
        gSaveContext.inventory.questItems |= bit;
    } else {
        gSaveContext.inventory.questItems &= ~bit;
    }
}

extern "C" int OoT_SharedWarpSongsTest_Held(int song) {
    if (!OoTWarpSongIndexOk(song)) {
        return -1;
    }
    if (song == 0) {
        const int flag = (int)RAND_INF_OBTAINED_SONG_OF_SOARING_OOT;
        return (gSaveContext.ship.randomizerInf[flag >> 4] & (1u << (flag & 0xF))) != 0 ? 1 : 0;
    }
    return CHECK_QUEST_ITEM((int)QUEST_SONG_MINUET + song - 1) ? 1 : 0;
}

/** OoT's id for the song: the RG_* its pool places (or would place) it as. */
extern "C" int OoT_SharedWarpSongsTest_PoolId(int song) {
    if (!OoTWarpSongIndexOk(song)) {
        return -1;
    }
    return song == 0 ? (int)RG_SONG_OF_SOARING_OOT : (int)RG_MINUET_OF_FOREST + song - 1;
}

/** The item the generated world puts in Link's Pocket, or -1 with no seed context. */
extern "C" int OoT_SharedWarpSongsTest_LinksPocket(void) {
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    return (int)OoTPlacedAt(ctx, RC_LINKS_POCKET);
}

/** An OoT song no shared rule names, for the Link's Pocket bridge's negative case. */
extern "C" int OoT_SharedWarpSongsTest_UnsharedSongId(void) {
    return (int)RG_ZELDAS_LULLABY;
}

// ---- #1587 S2: the Shared Sun's Song and Shared Saria's Song's OoT members ------
//
// `song` is 0 for the Sun's Song and 1 for Saria's Song, each owned through its
// quest bit alone, as OoT's own Item_Give(ITEM_SONG_SUN / ITEM_SONG_SARIA) writes it.

namespace {
int OoTSunSariaQuestBitIndex(int song) {
    return song == 0 ? (int)QUEST_SONG_SUN : song == 1 ? (int)QUEST_SONG_SARIA : -1;
}
} // namespace

extern "C" void OoT_SharedSunSariaTest_SetHeld(int song, int held) {
    const int q = OoTSunSariaQuestBitIndex(song);
    if (q < 0) {
        return;
    }
    if (held != 0) {
        gSaveContext.inventory.questItems |= 1u << q;
    } else {
        gSaveContext.inventory.questItems &= ~(1u << q);
    }
}

extern "C" int OoT_SharedSunSariaTest_Held(int song) {
    const int q = OoTSunSariaQuestBitIndex(song);
    return q < 0 ? -1 : (CHECK_QUEST_ITEM(q) ? 1 : 0);
}

/** OoT's id for the song: the RG_* its pool places it as. */
extern "C" int OoT_SharedSunSariaTest_PoolId(int song) {
    return song == 0 ? (int)RG_SUNS_SONG : song == 1 ? (int)RG_SARIAS_SONG : -1;
}

/** The quest bit of the song, for exact-bit asserts against _SongBits. */
extern "C" uint32_t OoT_SharedSunSariaTest_QuestBit(int song) {
    const int q = OoTSunSariaQuestBitIndex(song);
    return q < 0 ? 0u : (1u << q);
}

/** Every song quest bit OoT's live save holds (QUEST_SONG_MINUET .. QUEST_SONG_STORMS),
 *  nothing else, so a give of the wrong song (Epona's) or of extra songs shows. */
extern "C" uint32_t OoT_SharedSunSariaTest_SongBits(void) {
    const uint32_t songs = (1u << ((int)QUEST_SONG_STORMS + 1)) - (1u << (int)QUEST_SONG_MINUET);
    return gSaveContext.inventory.questItems & songs;
}

// ---- #1561: Shuffle Songs Off vanilla checks, reachability, and junk give -------
//
// `song` is 0 for Epona's Song, 1 for the Song of Storms, and 2 for the Song of Time.

extern "C" {
int RandoTest_HintTrackerCategorySlot(int category);
int RandoTest_HintTrackerSetRead(int hintKey, int read);
int RandoTest_HintTrackerPaneRow(int hintKey, int* outCount, uint32_t* outJournalKey, char* outText, int textCap);
uint32_t RandoTest_HintTrackerItemGroupKey(void);
}

namespace {
static bool OoTSharedSongsOffValid(int song) {
    return song >= 0 && song <= 2;
}

static RandomizerCheck OoTSharedSongsOffCheck(int song) {
    if (song == 0) {
        return RC_SONG_FROM_MALON;
    }
    if (song == 1) {
        return RC_SONG_FROM_WINDMILL;
    }
    return RC_SONG_FROM_OCARINA_OF_TIME;
}

static RandomizerGet OoTSharedSongsOffGet(int song) {
    if (song == 0) {
        return RG_EPONAS_SONG;
    }
    if (song == 1) {
        return RG_SONG_OF_STORMS;
    }
    return RG_SONG_OF_TIME;
}

static RandomizerCheck OoTSharedSongsOffGatedCheck(int song) {
    return (song == 1) ? RC_ZR_FROGS_IN_THE_RAIN : RC_ZR_FROGS_OCARINA_GAME;
}
} // namespace

/** OoT's default check id for @p song (0 Epona, 1 Storms, 2 Time), or -1. */
extern "C" int OoT_SharedSongsTest_OffVanillaCheckId(int song) {
    if (!OoTSharedSongsOffValid(song)) {
        return -1;
    }
    return (int)OoTSharedSongsOffCheck(song);
}

/** 1 when @p song sits hidden on its OoT vanilla check in the generated world. */
extern "C" int OoT_SharedSongsTest_OffVanillaAtHome(int song) {
    if (!OoTSharedSongsOffValid(song)) {
        return -1;
    }
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    Rando::ItemLocation* il = ctx->GetItemLocation(OoTSharedSongsOffCheck(song));
    if (il == nullptr) {
        return -1;
    }
    return (il->GetPlacedRandomizerGet() == OoTSharedSongsOffGet(song) && il->IsHidden()) ? 1 : 0;
}

/** 1 when the MOST RECENT Combo_Logic_RunRound reached OoT's check gated on @p
 *  song: the reach marks are the last OoT search's, so read it straight after the
 *  round it is about. */
extern "C" int OoT_SharedSongsTest_OffLastRoundReached(int song) {
    if (!OoTSharedSongsOffValid(song)) {
        return -1;
    }
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    Rando::ItemLocation* il = ctx->GetItemLocation(OoTSharedSongsOffGatedCheck(song));
    if (il == nullptr) {
        return -1;
    }
    return il->IsAddedToPool() ? 1 : 0;
}

/** 1 when @p song's OoT vanilla check resolves to CANT_OBTAIN_ALREADY_HAVE and
 *  GetFinalGIEntry's junk entry (MOD_NONE's Blue Rupee), 0 when it resolves to
 *  CAN_OBTAIN and the song's own entry, -1 on mismatch/missing ctx. Entries are
 *  compared on getItemId (the GI_ id; itemId is the ITEM_ id). A row run with
 *  RSBS_DISABLE_OTR_INIT=1 skips VanillaItemTable_Init, so MOD_NONE has no table
 *  and the junk entry reads GET_ITEM_NONE there: the junk id is read from the
 *  table GetFinalGIEntry reads, not spelled GI_RUPEE_BLUE. */
extern "C" int OoT_SharedSongsTest_OffGiveIsJunk(int song) {
    if (!OoTSharedSongsOffValid(song)) {
        return -1;
    }
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr || OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandomizer == nullptr ||
        ItemTableManager::Instance == nullptr) {
        return -1;
    }
    const RandomizerCheck rc = OoTSharedSongsOffCheck(song);
    Rando::ItemLocation* il = ctx->GetItemLocation(rc);
    if (il == nullptr) {
        return -1;
    }
    const int16_t junkGi = ItemTableManager::Instance->RetrieveItemEntry(MOD_NONE, GI_RUPEE_BLUE).getItemId;
    const int16_t songGi = il->GetPlacedItem().GetGIEntry_Copy().getItemId;
    if (songGi == junkGi) {
        return -1;
    }
    const ItemObtainability obt = OTRGlobals::Instance->gRandomizer->GetItemObtainabilityFromRandomizerCheck(rc);
    const GetItemEntry gi = ctx->GetFinalGIEntry(rc, true, GI_NONE, false);
    if (obt == CANT_OBTAIN_ALREADY_HAVE && gi.getItemId == junkGi) {
        return 1;
    }
    if (obt == CAN_OBTAIN && gi.getItemId == songGi) {
        return 0;
    }
    return -1;
}

/** RH_OOT_HINT's integer key for Hint Tracker test bridges. */
extern "C" int OoT_SharedSongsTest_OoTHintKey(void) {
    return (int)RH_OOT_HINT;
}

/** Journal group slot (0 Major .. 6 Junk) for a single-location item hint naming
 *  @p song's OoT vanilla check on the combined Hint Tracker's OoT pane. */
extern "C" int OoT_SharedSongsTest_OffHintProbeSlot(int song) {
    if (!OoTSharedSongsOffValid(song)) {
        return -1;
    }
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr) {
        return -1;
    }
    const RandomizerHint key = RH_KF_DEKU_TREE_LEFT_GOSSIP_STONE;
    Rando::Hint* existing = ctx->GetHint(key);
    if (existing == nullptr) {
        return -1;
    }
    const Rando::Hint prior = *existing;
    const RandomizerCheck host = OoTSharedSongsOffCheck(song);
    Rando::ItemLocation* il = ctx->GetItemLocation(host);
    if (il == nullptr) {
        return -1;
    }
    const RandomizerArea area = il->GetAreas().empty() ? RA_NONE : il->GetFirstArea();
    ctx->AddHint(key, Rando::Hint(key, HINT_TYPE_ITEM, "off shared song probe", {}, { host }, { area }, {}));
    const int wasRead = RandoTest_HintTrackerSetRead((int)key, 1);
    uint32_t journalKey = 0xFFFFFFFFu;
    (void)RandoTest_HintTrackerPaneRow((int)key, nullptr, &journalKey, nullptr, 0);
    (void)RandoTest_HintTrackerSetRead((int)key, wasRead == 1 ? 1 : 0);
    ctx->AddHint(key, prior);
    if (journalKey == 0xFFFFFFFFu) {
        return -1;
    }
    return (int)(journalKey - RandoTest_HintTrackerItemGroupKey());
}

extern "C" int OoT_SharedSongsTest_MajorCategorySlot(void) {
    return RandoTest_HintTrackerCategorySlot((int)ITEM_CATEGORY_MAJOR);
}

extern "C" int OoT_SharedSongsTest_JunkCategorySlot(void) {
    return RandoTest_HintTrackerCategorySlot((int)ITEM_CATEGORY_JUNK);
}
