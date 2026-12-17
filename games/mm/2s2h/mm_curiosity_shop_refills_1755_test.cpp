/**
 * @file mm_curiosity_shop_refills_1755_test.cpp
 * ROM-free, display-free lock for #1927 (tracker #1755): MM Curiosity Shop Refills (2Ship a0411a1b0 / 4ed83dbf5 /
 * 68190d40d / 8d46b8939, upstream PR 1465 / 1518 / 1523 / 1752) and Ammo Buyback Seahorse sale.
 * CTest label none (redship row), row MMCuriosityShopRefills1755 in CMake/SingleExecutable.cmake,
 * dispatch "mm-curiosity-shop-refills-1755" in src/common/test_runner.cpp.
 *
 * Legs (driving production registrars solely through CVarSetInteger / CVarClear + ShipInit::Init; nothing defined by
 * CuriosityShopRefills.cpp or AmmoBuyback.cpp is named here so link-elision gates stay honest):
 *   CS1. Off: key 0 + WEEKEVENTREG_57_08 set -> VB_EN_FSN_HAS_ITEMS false, EnFsn_HasItemsToSell() false.
 *   CS2. Call site & Chateau refill: key 1 + WEEKEVENTREG_57_08 set -> EnFsn_HasItemsToSell() true; cleared -> false.
 *   CS3. Flag fix (8d46b8939): key 1 + WEEKEVENTREG_ESCORTED_CREMIA set, WEEKEVENTREG_57_08 clear -> false.
 *   CS4. Refill already held: key 1 + WEEKEVENTREG_57_08 set + ITEM_CHATEAU in bottle -> EnFsn_HasItemsToSell() false.
 *   CS5. Seahorse rule (4ed83dbf5): (a) WEEKEVENTREG_RECEIVED_SEAHORSE_HEART_PIECE only -> false; (b) Ocarina +
 *        Epona + Zora Mask + Pictograph Box -> true; (c) without Zora Mask -> false; (d) Soaring without owl -> false,
 *        with OWL_WARP_GREAT_BAY_COAST -> true; (e) Soaring with only OWL_WARP_ZORA_CAPE -> true; (f) the (b) setup
 *        without the Pictograph Box -> false.
 *   CS6. Guards: non-shop scene (SCENE_BANDROOM) -> EnFsn_HasItemsToSell() false; MM_gPlayState == nullptr -> false.
 *   CS7. Randomizer file (SAVETYPE_RANDO): (a) RI_BOTTLE_GOLD_DUST unobtained vs obtained; (b) RO_SHUFFLE_SWIM
 *        gated on RANDO_INF_OBTAINED_SWIM.
 *   CS8. Ammo Buyback Seahorse (4ed83dbf5): Vanilla leaves price 0; Full Price offers 50; Half Price offers 25.
 *        The row then calls OnActorDestroy to release the sale; it does not assert what that clears.
 *   CS9. Shop text (a0411a1b0): OnOpenText[0x0841] and [0x0842] populate "Chateau Romani: 200 Rupees" and "I'll buy it"
 *        over a fake messageTableNES; the 0x0842 header carries 200 in bytes 5-6, the price z_message.c charges.
 *   CS10. Purchase rule (CuriosityShopRefillsPurchase.h, header-only): no empty bottle -> NEED_EMPTY_BOTTLE (also
 *        with no rupees); too few rupees -> NEED_RUPEES; enough -> SUCCESS_1, never SUCCESS_2, which would set
 *        WEEKEVENTREG_BOUGHT_CURIOSITY_SHOP_SPECIAL_ITEM in EnFsn_HandleCanPlayerBuyItem ([RSBS #1927]).
 *        The refill actor's canBuyFunc wiring (RefillItem_Init) is not driven: no row spawns the shelf.
 *   CS11. Refused for want of a bottle ([RSBS #1755] in z_en_fsn.c): EnFsn_HandleCanPlayerBuyItem on a shelf item
 *        whose canBuyFunc answers NEED_EMPTY_BOTTLE continues the box with 0x06BC and moves to
 *        EnFsn_PlayerCannotBuy, exactly as NEED_RUPEES does with 0x29F0, and sells nothing. The texts come from a fake
 *        messageTableNES; the error sound is queued but not observed.
 */

#include "global.h"

#include <cstdio>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_CuriosityShopRefills1755_RunHeadless(void) {
    printf("[TEST] mm-curiosity-shop-refills-1755: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>

#include "2s2h/Enhancements/Enhancements.h"
#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/ShipInit.hpp"
#include "2s2h/CustomMessage/CustomMessage.h"
#include "2s2h/Rando/Rando.h"
#include "mm_game_hooks.h"

extern "C" {
#include "variables.h"
#include "functions.h"
#include "overlays/actors/ovl_En_Fsn/z_en_fsn.h"
#include <message_data_static.h>
s32 EnFsn_HasItemsToSell(void);
void EnFsn_StartBuying(EnFsn* thisx, PlayState* play);
void EnFsn_MakeOffer(EnFsn* thisx, PlayState* play);
void EnFsn_SelectItem(EnFsn* thisx, PlayState* play);
void EnFsn_PlayerCannotBuy(EnFsn* thisx, PlayState* play);
void EnFsn_HandleCanPlayerBuyItem(EnFsn* thisx, PlayState* play);
void MM_GameHooks_ExecuteOnActorUpdate(Actor* actor);
void MM_GameHooks_ExecuteOnActorDestroy(Actor* actor);
}

#include "2s2h/Enhancements/Timesavers/CuriosityShopRefillsPurchase.h"

namespace {

#define CSR1755_ASSERT(cond, code, msg)                                                                      \
    do {                                                                                                     \
        if (!(cond)) {                                                                                       \
            printf("[TEST] FAIL(%d): mm-curiosity-shop-refills-1755: %s (%s:%d)\n", (code), (msg), __FILE__, \
                   __LINE__);                                                                                \
            return (code);                                                                                   \
        }                                                                                                    \
    } while (0)

constexpr const char* kCsr1755RefillsKey = "gEnhancements.Shops.CuriosityShopRefills";
constexpr const char* kCsr1755AmmoBuybackKey = "gEnhancements.Items.AmmoBuyback";

struct Csr1755SavedKey {
    const char* key;
    bool existed;
    int32_t value;

    explicit Csr1755SavedKey(const char* k) : key(k), existed(CVarExists(k)), value(CVarGetInteger(k, 0)) {
    }

    void Restore() const {
        if (existed) {
            CVarSetInteger(key, value);
        } else {
            CVarClear(key);
        }
        ShipInit::Init(key);
    }
};

void Csr1755DriveKey(const char* key, int32_t value) {
    CVarSetInteger(key, value);
    ShipInit::Init(key);
}

void Csr1755ClearKey(const char* key) {
    CVarClear(key);
    ShipInit::Init(key);
}

void Csr1755SetWeekEvent(u16 flag) {
    WEEKEVENTREG(flag >> 8) |= static_cast<u8>(flag & 0xFF);
}

void Csr1755ClearWeekEvent(u16 flag) {
    WEEKEVENTREG(flag >> 8) &= static_cast<u8>(~(flag & 0xFF));
}

void Csr1755SetRandoInf(u16 flag) {
    gSaveContext.save.shipSaveInfo.rando.randoInf[flag >> 4] |= static_cast<u16>(1 << (flag & 0xF));
}

s32 Csr1755CanBuyNeedEmptyBottle(PlayState*, EnGirlA*) {
    return CANBUY_RESULT_NEED_EMPTY_BOTTLE;
}

s32 Csr1755CanBuyNeedRupees(PlayState*, EnGirlA*) {
    return CANBUY_RESULT_NEED_RUPEES;
}

void Csr1755ResetSaveFields() {
    for (auto& slot : gSaveContext.save.saveInfo.inventory.items) {
        slot = ITEM_NONE;
    }
    gSaveContext.save.saveInfo.inventory.questItems = 0;
    gSaveContext.save.saveInfo.playerData.owlActivationFlags = 0;
    memset(gSaveContext.save.saveInfo.weekEventReg, 0, sizeof(gSaveContext.save.saveInfo.weekEventReg));
    gSaveContext.save.saveInfo.stolenItems = 0;
    memset(&gSaveContext.save.shipSaveInfo.rando, 0, sizeof(gSaveContext.save.shipSaveInfo.rando));
    gSaveContext.save.day = 1;
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_VANILLA;
}

struct Csr1755ScopedStateRestore {
    PlayState* savedPlay;
    std::unique_ptr<uint8_t[]> savedSave;
    PlayState* testPlay = nullptr;
    Player* testPlayer = nullptr;
    EnFsn* testFsn = nullptr;
    EnGirlA* testGirlA = nullptr;
    std::vector<Csr1755SavedKey> keys;

    Csr1755ScopedStateRestore()
        : savedPlay(MM_gPlayState), savedSave(std::make_unique<uint8_t[]>(sizeof(gSaveContext))) {
        memcpy(savedSave.get(), &gSaveContext, sizeof(gSaveContext));
        keys.emplace_back(kCsr1755RefillsKey);
        keys.emplace_back(kCsr1755AmmoBuybackKey);
    }

    ~Csr1755ScopedStateRestore() {
        if (testFsn != nullptr) {
            MM_GameHooks_ExecuteOnActorDestroy(&testFsn->actor);
        }
        MM_gPlayState = savedPlay;
        memcpy(&gSaveContext, savedSave.get(), sizeof(gSaveContext));

        for (const auto& k : keys) {
            k.Restore();
        }
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::ShouldVanillaBehavior>();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorInit>();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnOpenText>();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorUpdate>();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorDestroy>();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnInterfaceDrawStart>();
        S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnGameStateMainStart>();

        free(testGirlA);
        free(testFsn);
        free(testPlayer);
        free(testPlay);
    }
};

int Csr1755RunLegs(Csr1755ScopedStateRestore& guard) {
    guard.testPlay = static_cast<PlayState*>(calloc(1, sizeof(PlayState)));
    guard.testPlayer = static_cast<Player*>(calloc(1, sizeof(Player)));
    guard.testFsn = static_cast<EnFsn*>(calloc(1, sizeof(EnFsn)));
    guard.testGirlA = static_cast<EnGirlA*>(calloc(1, sizeof(EnGirlA)));
    CSR1755_ASSERT(guard.testPlay != nullptr && guard.testPlayer != nullptr && guard.testFsn != nullptr &&
                       guard.testGirlA != nullptr,
                   1, "calloc failed for stand-in structs");

    PlayState* play = guard.testPlay;
    Player* player = guard.testPlayer;
    EnFsn* fsn = guard.testFsn;
    EnGirlA* girlA = guard.testGirlA;

    play->sceneId = SCENE_AYASHIISHOP;
    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = &player->actor;
    player->actor.id = ACTOR_PLAYER;
    MM_gPlayState = play;

    Csr1755ClearKey(kCsr1755RefillsKey);
    Csr1755ClearKey(kCsr1755AmmoBuybackKey);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::ShouldVanillaBehavior>();
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorInit>();
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnOpenText>();

    // ---- CS1: off ---------------------------------------------------------------------------------------------------
    Csr1755ResetSaveFields();
    Csr1755SetWeekEvent(WEEKEVENTREG_57_08);
    CSR1755_ASSERT(!GameInteractor_Should(VB_EN_FSN_HAS_ITEMS, false), 10,
                   "CS1: VB_EN_FSN_HAS_ITEMS returned true with key off");
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 11, "CS1: EnFsn_HasItemsToSell returned true with key off");

    // ---- CS2: call site and Chateau refill --------------------------------------------------------------------------
    Csr1755DriveKey(kCsr1755RefillsKey, 1);
    CSR1755_ASSERT(EnFsn_HasItemsToSell() != 0, 20,
                   "CS2: EnFsn_HasItemsToSell false with key on and WEEKEVENTREG_57_08");
    Csr1755ClearWeekEvent(WEEKEVENTREG_57_08);
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 21, "CS2: EnFsn_HasItemsToSell true with WEEKEVENTREG_57_08 cleared");

    // ---- CS3: flag fix (8d46b8939) ----------------------------------------------------------------------------------
    Csr1755ResetSaveFields();
    Csr1755SetWeekEvent(WEEKEVENTREG_ESCORTED_CREMIA);
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 30,
                   "CS3: EnFsn_HasItemsToSell true on weekly WEEKEVENTREG_ESCORTED_CREMIA alone");

    // ---- CS4: refill already held -----------------------------------------------------------------------------------
    Csr1755ResetSaveFields();
    Csr1755SetWeekEvent(WEEKEVENTREG_57_08);
    gSaveContext.save.saveInfo.inventory.items[SLOT_BOTTLE_1] = ITEM_CHATEAU;
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 40,
                   "CS4: EnFsn_HasItemsToSell offered Chateau Romani when already in bottle");

    // ---- CS5: Seahorse rule (4ed83dbf5) -----------------------------------------------------------------------------
    Csr1755ResetSaveFields();
    Csr1755SetWeekEvent(WEEKEVENTREG_RECEIVED_SEAHORSE_HEART_PIECE);
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 50, "CS5(a): old Seahorse heart piece flag alone offered refill");

    Csr1755ResetSaveFields();
    gSaveContext.save.saveInfo.inventory.items[SLOT_OCARINA] = ITEM_OCARINA_OF_TIME;
    SET_QUEST_ITEM(QUEST_SONG_EPONA);
    gSaveContext.save.saveInfo.inventory.items[SLOT_MASK_ZORA] = ITEM_MASK_ZORA;
    gSaveContext.save.saveInfo.inventory.items[SLOT_PICTOGRAPH_BOX] = ITEM_PICTOGRAPH_BOX;
    CSR1755_ASSERT(EnFsn_HasItemsToSell() != 0, 51,
                   "CS5(b): Ocarina + Epona + Zora Mask + Pictograph Box did not offer Seahorse");

    gSaveContext.save.saveInfo.inventory.items[SLOT_MASK_ZORA] = ITEM_NONE;
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 52, "CS5(c): missing Zora Mask still offered Seahorse");

    gSaveContext.save.saveInfo.inventory.items[SLOT_MASK_ZORA] = ITEM_MASK_ZORA;
    gSaveContext.save.saveInfo.inventory.questItems = 0;
    SET_QUEST_ITEM(QUEST_SONG_SOARING);
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 53, "CS5(d): Soaring without Great Bay owl offered Seahorse");

    SET_OWL_STATUE_ACTIVATED(OWL_WARP_GREAT_BAY_COAST);
    CSR1755_ASSERT(EnFsn_HasItemsToSell() != 0, 54,
                   "CS5(d): Soaring + OWL_WARP_GREAT_BAY_COAST did not offer Seahorse");

    gSaveContext.save.saveInfo.playerData.owlActivationFlags = 0;
    SET_OWL_STATUE_ACTIVATED(OWL_WARP_ZORA_CAPE);
    CSR1755_ASSERT(EnFsn_HasItemsToSell() != 0, 55, "CS5(e): Soaring + OWL_WARP_ZORA_CAPE did not offer Seahorse");

    Csr1755ResetSaveFields();
    gSaveContext.save.saveInfo.inventory.items[SLOT_OCARINA] = ITEM_OCARINA_OF_TIME;
    SET_QUEST_ITEM(QUEST_SONG_EPONA);
    gSaveContext.save.saveInfo.inventory.items[SLOT_MASK_ZORA] = ITEM_MASK_ZORA;
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 56, "CS5(f): missing Pictograph Box still offered Seahorse");

    // ---- CS6: guards ------------------------------------------------------------------------------------------------
    Csr1755ResetSaveFields();
    Csr1755SetWeekEvent(WEEKEVENTREG_57_08);
    play->sceneId = SCENE_BANDROOM;
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 60,
                   "CS6: EnFsn_HasItemsToSell returned true outside SCENE_AYASHIISHOP");

    MM_gPlayState = nullptr;
    CSR1755_ASSERT(!GameInteractor_Should(VB_EN_FSN_HAS_ITEMS, false), 61,
                   "CS6: VB_EN_FSN_HAS_ITEMS did not guard null MM_gPlayState");
    MM_gPlayState = play;
    play->sceneId = SCENE_AYASHIISHOP;

    // ---- CS7: randomizer file ---------------------------------------------------------------------------------------
    Csr1755ResetSaveFields();
    gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    RANDO_SAVE_CHECKS[RC_GORON_RACETRACK_GOLD_DUST].randoItemId = RI_BOTTLE_GOLD_DUST;
    RANDO_SAVE_CHECKS[RC_GORON_RACETRACK_GOLD_DUST].obtained = false;
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 70, "CS7(a): unobtained Gold Dust check offered refill");

    RANDO_SAVE_CHECKS[RC_GORON_RACETRACK_GOLD_DUST].obtained = true;
    CSR1755_ASSERT(EnFsn_HasItemsToSell() != 0, 71, "CS7(a): obtained Gold Dust check did not offer refill");

    RANDO_SAVE_CHECKS[RC_GORON_RACETRACK_GOLD_DUST].randoItemId = RI_NONE;
    RANDO_SAVE_CHECKS[RC_GORON_RACETRACK_GOLD_DUST].obtained = false;
    gSaveContext.save.saveInfo.inventory.items[SLOT_OCARINA] = ITEM_OCARINA_OF_TIME;
    SET_QUEST_ITEM(QUEST_SONG_EPONA);
    gSaveContext.save.saveInfo.inventory.items[SLOT_MASK_ZORA] = ITEM_MASK_ZORA;
    gSaveContext.save.saveInfo.inventory.items[SLOT_PICTOGRAPH_BOX] = ITEM_PICTOGRAPH_BOX;
    RANDO_SAVE_OPTIONS[RO_SHUFFLE_SWIM] = 1;
    CSR1755_ASSERT(EnFsn_HasItemsToSell() == 0, 72, "CS7(b): RO_SHUFFLE_SWIM without swim inf offered Seahorse");

    Csr1755SetRandoInf(RANDO_INF_OBTAINED_SWIM);
    CSR1755_ASSERT(EnFsn_HasItemsToSell() != 0, 73,
                   "CS7(b): RO_SHUFFLE_SWIM with RANDO_INF_OBTAINED_SWIM did not offer Seahorse");

    // ---- CS8: Ammo Buyback buys the Seahorse (4ed83dbf5) ------------------------------------------------------------
    Csr1755ResetSaveFields();
    fsn->actor.id = ACTOR_EN_FSN;
    fsn->actionFunc = EnFsn_StartBuying;
    fsn->price = 0;
    // AmmoBuyback.cpp TEXT_ID_FSN_REJECTION (0x29CF) triggers HandleStart on EnFsn_StartBuying.
    fsn->actor.textId = 0x29CF;
    player->heldItemButton = EQUIP_SLOT_C_LEFT;
    player->actor.textId = 0;
    gSaveContext.save.saveInfo.equips.buttonItems[0][EQUIP_SLOT_C_LEFT] = ITEM_SEAHORSE;
    AMMO(ITEM_SEAHORSE) = 0;

    Csr1755DriveKey(kCsr1755AmmoBuybackKey, AMMO_BUYBACK_VANILLA);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorUpdate>();
    MM_GameHooks_ExecuteOnActorUpdate(&fsn->actor);
    CSR1755_ASSERT(fsn->price == 0 && fsn->actionFunc == EnFsn_StartBuying && player->actor.textId == 0, 80,
                   "CS8: AMMO_BUYBACK_VANILLA modified Seahorse sale state");

    Csr1755DriveKey(kCsr1755AmmoBuybackKey, AMMO_BUYBACK_FULL_PRICE);
    MM_GameHooks_ExecuteOnActorUpdate(&fsn->actor);
    CSR1755_ASSERT(fsn->price == 50 && fsn->actionFunc == EnFsn_MakeOffer && player->actor.textId == 0x29EF, 81,
                   "CS8: Full Price did not offer 50 Rupees for Seahorse");

    fsn->actionFunc = EnFsn_StartBuying;
    fsn->price = 0;
    fsn->actor.textId = 0x29CF;
    player->actor.textId = 0;
    Csr1755DriveKey(kCsr1755AmmoBuybackKey, AMMO_BUYBACK_HALF_PRICE);
    MM_GameHooks_ExecuteOnActorUpdate(&fsn->actor);
    CSR1755_ASSERT(fsn->price == 25 && fsn->actionFunc == EnFsn_MakeOffer && player->actor.textId == 0x29EF, 82,
                   "CS8: Half Price did not offer 25 Rupees for Seahorse");

    MM_GameHooks_ExecuteOnActorDestroy(&fsn->actor);
    Csr1755ClearKey(kCsr1755AmmoBuybackKey);
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorUpdate>();
    S2H::GameHooks::FlushPendingUnregistrations<GameInteractor::OnActorDestroy>();

    // ---- CS9: shop text (a0411a1b0) ---------------------------------------------------------------------------------
    Csr1755ResetSaveFields();
    Csr1755DriveKey(kCsr1755RefillsKey, 1);
    play->msgCtx.talkActor = &fsn->actor;
    fsn->cursorIndex = 0;
    girlA->actor.world.rot.z = 2; // Chateau Romani row
    fsn->items[0] = girlA;

    char descRawBytes[MESSAGE_HEADER_SIZE + 4] = {};
    descRawBytes[9] = '\xFF';
    descRawBytes[10] = '\xFF';
    memcpy(descRawBytes + MESSAGE_HEADER_SIZE, "x\xBF", 2);

    char choiceRawBytes[MESSAGE_HEADER_SIZE + 4] = {};
    choiceRawBytes[9] = '\xFF';
    choiceRawBytes[10] = '\xFF';
    memcpy(choiceRawBytes + MESSAGE_HEADER_SIZE, "y\xBF", 2);

    MessageTableEntry fakeTable[3]{};
    fakeTable[0].textId = 0x0841;
    fakeTable[0].segment = descRawBytes;
    fakeTable[0].msgSize = sizeof(descRawBytes);
    fakeTable[1].textId = 0x0842;
    fakeTable[1].segment = choiceRawBytes;
    fakeTable[1].msgSize = sizeof(choiceRawBytes);
    fakeTable[2].textId = 0xFFFF;
    play->msgCtx.messageTableNES = fakeTable;

    u16 textId = 0x0841;
    bool loadFromTable = true;
    GameInteractor_ExecuteOnOpenText(&textId, &loadFromTable);
    CSR1755_ASSERT(!loadFromTable, 90, "CS9: OnOpenText[0x0841] did not clear loadFromMessageTable");
    CSR1755_ASSERT(play->msgCtx.msgLength > MESSAGE_HEADER_SIZE, 91, "CS9: OnOpenText[0x0841] produced empty buffer");
    const std::string descText(reinterpret_cast<const char*>(play->msgCtx.font.msgBuf.schar + MESSAGE_HEADER_SIZE),
                               play->msgCtx.msgLength - MESSAGE_HEADER_SIZE);
    CSR1755_ASSERT(descText.find("Chateau Romani: 200 Rupees") != std::string::npos, 92,
                   "CS9: OnOpenText[0x0841] missing Chateau Romani price text");

    textId = 0x0842;
    loadFromTable = true;
    GameInteractor_ExecuteOnOpenText(&textId, &loadFromTable);
    CSR1755_ASSERT(!loadFromTable, 93, "CS9: OnOpenText[0x0842] did not clear loadFromMessageTable");
    CSR1755_ASSERT(play->msgCtx.msgLength > MESSAGE_HEADER_SIZE, 94, "CS9: OnOpenText[0x0842] produced empty buffer");
    const std::string choiceText(reinterpret_cast<const char*>(play->msgCtx.font.msgBuf.schar + MESSAGE_HEADER_SIZE),
                                 play->msgCtx.msgLength - MESSAGE_HEADER_SIZE);
    CSR1755_ASSERT(choiceText.find("Chateau Romani: 200 Rupees") != std::string::npos &&
                       choiceText.find("I'll buy it") != std::string::npos,
                   95, "CS9: OnOpenText[0x0842] missing Chateau Romani or buy prompt");
    // z_message.c reads header bytes 5-6 into msgCtx->unk1206C, the price EnGirlA_BuyFanfare takes.
    const int choicePrice = ((u8)play->msgCtx.font.msgBuf.schar[5] << 8) | (u8)play->msgCtx.font.msgBuf.schar[6];
    CSR1755_ASSERT(choicePrice == 200, 96, "CS9: OnOpenText[0x0842] header price is not 200");

    play->msgCtx.messageTableNES = nullptr;
    play->msgCtx.talkActor = nullptr;
    fsn->items[0] = nullptr;

    // ---- CS10: purchase rule ([RSBS #1927]) -------------------------------------------------------------------------
    CSR1755_ASSERT(CuriosityShopRefills_PurchaseResult(false, 500, 200) == CANBUY_RESULT_NEED_EMPTY_BOTTLE, 100,
                   "CS10: no empty bottle was not refused with NEED_EMPTY_BOTTLE");
    CSR1755_ASSERT(CuriosityShopRefills_PurchaseResult(false, 0, 200) == CANBUY_RESULT_NEED_EMPTY_BOTTLE, 101,
                   "CS10: no bottle and no rupees did not report the bottle first");
    CSR1755_ASSERT(CuriosityShopRefills_PurchaseResult(true, 199, 200) == CANBUY_RESULT_NEED_RUPEES, 102,
                   "CS10: 199 rupees for a 200 refill was not refused with NEED_RUPEES");
    CSR1755_ASSERT(CuriosityShopRefills_PurchaseResult(true, 200, 200) == CANBUY_RESULT_SUCCESS_1, 103,
                   "CS10: a payable refill did not return SUCCESS_1 (SUCCESS_2 hides the day 3 special item)");

    // ---- CS11: no empty bottle is answered like no rupees ([RSBS #1755]) ------------------------------------------
    Csr1755ResetSaveFields();
    char bottleRawBytes[MESSAGE_HEADER_SIZE + 4] = {};
    bottleRawBytes[9] = '\xFF';
    bottleRawBytes[10] = '\xFF';
    memcpy(bottleRawBytes + MESSAGE_HEADER_SIZE, "b\xE0\xBF", 3);
    char rupeesRawBytes[MESSAGE_HEADER_SIZE + 4] = {};
    rupeesRawBytes[9] = '\xFF';
    rupeesRawBytes[10] = '\xFF';
    memcpy(rupeesRawBytes + MESSAGE_HEADER_SIZE, "r\xE0\xBF", 3);
    MessageTableEntry refuseTable[3]{};
    refuseTable[0].textId = 0x06BC;
    refuseTable[0].segment = bottleRawBytes;
    refuseTable[0].msgSize = sizeof(bottleRawBytes);
    refuseTable[1].textId = 0x29F0;
    refuseTable[1].segment = rupeesRawBytes;
    refuseTable[1].msgSize = sizeof(rupeesRawBytes);
    refuseTable[2].textId = 0xFFFF;
    play->msgCtx.messageTableNES = refuseTable;
    // MM_Message_ContinueTextbox stores the box's background here; the game allocates it with the scene.
    char* refuseSegments[TEXTBOX_SEG_MAX] = {};
    play->msgCtx.textboxSegment = refuseSegments;
    // Keeps MM_Message_ContinueTextbox off Interface_SetAButtonDoAction, which would load a do-action label.
    play->interfaceCtx.bButtonInterfaceDoActionActive = true;

    fsn->cursorIndex = 0;
    fsn->items[0] = girlA;
    fsn->itemIds[0] = 7;
    fsn->numSellingItems = 1;

    girlA->canBuyFunc = Csr1755CanBuyNeedRupees;
    fsn->actionFunc = EnFsn_SelectItem;
    play->msgCtx.currentTextId = 0;
    EnFsn_HandleCanPlayerBuyItem(fsn, play);
    CSR1755_ASSERT(fsn->actionFunc == EnFsn_PlayerCannotBuy && play->msgCtx.currentTextId == 0x29F0 &&
                       play->msgCtx.msgMode == MSGMODE_TEXT_CONTINUING,
                   110, "CS11: premise: NEED_RUPEES no longer continues with 0x29F0 into EnFsn_PlayerCannotBuy");

    girlA->canBuyFunc = Csr1755CanBuyNeedEmptyBottle;
    fsn->actionFunc = EnFsn_SelectItem;
    play->msgCtx.currentTextId = 0;
    play->msgCtx.msgMode = MSGMODE_NONE;
    EnFsn_HandleCanPlayerBuyItem(fsn, play);
    CSR1755_ASSERT(fsn->actionFunc == EnFsn_PlayerCannotBuy, 111,
                   "CS11: NEED_EMPTY_BOTTLE left the shop in EnFsn_SelectItem (\"I'll buy it\" did nothing)");
    CSR1755_ASSERT(play->msgCtx.currentTextId == 0x06BC && play->msgCtx.msgMode == MSGMODE_TEXT_CONTINUING, 112,
                   "CS11: NEED_EMPTY_BOTTLE did not continue the box with 0x06BC");
    CSR1755_ASSERT(fsn->numSellingItems == 1 && fsn->itemIds[0] == 7 && fsn->items[0] == girlA, 113,
                   "CS11: a refusal for want of a bottle took the item off the shelf");

    play->msgCtx.messageTableNES = nullptr;
    play->msgCtx.textboxSegment = nullptr;
    play->interfaceCtx.bButtonInterfaceDoActionActive = false;
    fsn->items[0] = nullptr;
    girlA->canBuyFunc = nullptr;

    return 0;
}

} // namespace

extern "C" int MM_CuriosityShopRefills1755_RunHeadless(void) {
    printf("[TEST] mm-curiosity-shop-refills-1755: Curiosity Shop Refills + Ammo Buyback Seahorse (2Ship upstream PR "
           "1465/1518/1523/1752)\n");

    auto ctx = Ship::Context::GetInstance();
    CSR1755_ASSERT(ctx != nullptr, 1, "Ship::Context singleton missing - run the shared bring-up first");
    CSR1755_ASSERT(ctx->GetConsoleVariables() != nullptr, 1, "ConsoleVariables missing - the legs read CVars");

    Csr1755ScopedStateRestore guard;
    const int rc = Csr1755RunLegs(guard);
    if (rc == 0) {
        printf("[TEST] mm-curiosity-shop-refills-1755: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
