/**
 * @file mm_chu_bag_test.cpp
 * MM's half of the mm-bombchu-bag-gate lock (#1702 C8): the pair's one Bombchu Bag.
 *
 * THE HELPERS (MM_McbTest_*) the redship row `mm-bombchu-bag-gate`
 * (src/common/tests/test_chu_bag_mm.c) drives MM's REAL give (MM_Item_Give,
 * Rando::GiveItem), obtainability (MM_Item_CheckObtainability,
 * Rando::IsItemObtainable), conversion (Rando::ConvertItem), ammo change
 * (MM_Inventory_ChangeAmmo) and removal (Rando::RemoveItem) through. They only
 * name MM's ids and put MM's live save in a known state; every decision is the
 * production code's (WalletChuGate.h over src/common's
 * Combo_SharedChuBagCapacityFor). Nothing here reads a CVar, OTRGlobals or
 * MM_gPlayState: the Bombchu and Bomb Bag branches of the give touch gSaveContext
 * only (z_parameter.c).
 *
 * The same helpers serve the rows that extend C8's coverage elsewhere:
 * shared-bombchu-bag-world (MM's birth and first arrival), shared-bombchu-pickup
 * (a randomizer save, so the thermometer is read) and combo-item-view
 * (MM_McbTest_AuthorViewSave, which writes only the buffer it is handed).
 */

#include "global.h"

#include <cstring>

#if !defined(RSBS_SINGLE_EXECUTABLE)
// The pair's one Bombchu Bag is a single-exe surface; test_runner.cpp declares
// these unconditionally, so a standalone 2ship build links.
extern "C" void MM_McbTest_Arm(int rando, int bombBagTier, int chuFlags, int held, int ammo) {
    (void)rando;
    (void)bombBagTier;
    (void)chuFlags;
    (void)held;
    (void)ammo;
}
extern "C" int MM_McbTest_Ammo(void) {
    return -1;
}
extern "C" int MM_McbTest_Held(void) {
    return -1;
}
extern "C" int MM_McbTest_Flags(void) {
    return -1;
}
extern "C" int MM_McbTest_BombAmmo(void) {
    return -1;
}
extern "C" int MM_McbTest_BombBagTier(void) {
    return -1;
}
extern "C" int MM_McbTest_ItemId(int which) {
    (void)which;
    return -1;
}
extern "C" int MM_McbTest_GetItemId(int which) {
    (void)which;
    return -1;
}
extern "C" int MM_McbTest_RandoId(int which) {
    (void)which;
    return -1;
}
extern "C" int MM_McbTest_Give(int item) {
    (void)item;
    return -1;
}
extern "C" int MM_McbTest_CheckObtainability(int item) {
    (void)item;
    return -1;
}
extern "C" void MM_McbTest_ChangeAmmo(int delta) {
    (void)delta;
}
extern "C" int MM_McbTest_Obtainable(int ri) {
    (void)ri;
    return -1;
}
extern "C" int MM_McbTest_Convert(int ri) {
    (void)ri;
    return -1;
}
extern "C" void MM_McbTest_GiveRando(int ri) {
    (void)ri;
}
extern "C" void MM_McbTest_RemoveRando(int ri) {
    (void)ri;
}
extern "C" int MM_McbTest_AuthorViewSave(void* buf, size_t size, int chuFlags) {
    (void)buf;
    (void)size;
    (void)chuFlags;
    return 0;
}
#else

extern "C" {
#include "z64save.h"
extern SaveContext gSaveContext;
}

#include "2s2h/Rando/Rando.h"

namespace {

/** MM's Bombchu Bag thermometer: randoInf 81, 82, 83 (bits 1, 2, 4). */
const int kMcbFlags[3] = { RANDO_INF_OBTAINED_BOMBCHU_BAG, RANDO_INF_BOMBCHU_BAG_LEVEL_2,
                           RANDO_INF_BOMBCHU_BAG_LEVEL_3 };

void McbSetFlag(int flag, bool on) {
    if (on) {
        gSaveContext.save.shipSaveInfo.rando.randoInf[flag >> 4] |= (u16)(1u << (flag & 0xF));
    } else {
        gSaveContext.save.shipSaveInfo.rando.randoInf[flag >> 4] &= (u16) ~(1u << (flag & 0xF));
    }
}

bool McbFlag(int flag) {
    return (gSaveContext.save.shipSaveInfo.rando.randoInf[flag >> 4] & (1u << (flag & 0xF))) != 0;
}

} // namespace

/** MM's live save as a fresh file (every slot ITEM_NONE, human, the 0xFF session
 *  fileNum, GAMEMODE_NORMAL), a randomizer save when @p rando, the Bomb Bag at
 *  @p bombBagTier (the bomb item held for a nonzero tier, no bombs), the Bombchu
 *  Bag thermometer @p chuFlags (1 flag 81, 2 flag 82, 4 flag 83), the Bombchu item
 *  in its slot when @p held, holding @p ammo. */
extern "C" void MM_McbTest_Arm(int rando, int bombBagTier, int chuFlags, int held, int ammo) {
    memset(&gSaveContext, 0, sizeof(SaveContext));
    memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE, sizeof(gSaveContext.save.saveInfo.inventory.items));
    gSaveContext.fileNum = 0xFF;
    gSaveContext.flashSaveAvailable = true;
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
    if (rando != 0) {
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    }
    MM_Inventory_ChangeUpgrade(UPG_BOMB_BAG, (u32)bombBagTier);
    if (bombBagTier > 0) {
        INV_CONTENT(ITEM_BOMB) = ITEM_BOMB;
    }
    for (int i = 0; i < 3; i++) {
        McbSetFlag(kMcbFlags[i], (chuFlags & (1 << i)) != 0);
    }
    INV_CONTENT(ITEM_BOMBCHU) = held != 0 ? (u8)ITEM_BOMBCHU : (u8)ITEM_NONE;
    AMMO(ITEM_BOMBCHU) = (s8)ammo;
}

extern "C" int MM_McbTest_Ammo(void) {
    return (int)AMMO(ITEM_BOMBCHU);
}

extern "C" int MM_McbTest_Held(void) {
    return INV_CONTENT(ITEM_BOMBCHU) == ITEM_BOMBCHU ? 1 : 0;
}

/** The thermometer as bits: 1 flag 81, 2 flag 82, 4 flag 83. */
extern "C" int MM_McbTest_Flags(void) {
    int bits = 0;
    for (int i = 0; i < 3; i++) {
        if (McbFlag(kMcbFlags[i])) {
            bits |= 1 << i;
        }
    }
    return bits;
}

extern "C" int MM_McbTest_BombAmmo(void) {
    return (int)AMMO(ITEM_BOMB);
}

extern "C" int MM_McbTest_BombBagTier(void) {
    return (int)CUR_UPG_VALUE(UPG_BOMB_BAG);
}

/** MM's ITEM_* ids by index: 0 ITEM_BOMBCHU, 1 ITEM_BOMBCHUS_10, 2 ITEM_BOMBCHUS_20,
 *  3 ITEM_BOMBCHUS_5, 4 ITEM_BOMBCHUS_1, 5 ITEM_BOMBS_5 (not gated); -1 past it. */
extern "C" int MM_McbTest_ItemId(int which) {
    static const int kIds[] = { ITEM_BOMBCHU,    ITEM_BOMBCHUS_10, ITEM_BOMBCHUS_20,
                                ITEM_BOMBCHUS_5, ITEM_BOMBCHUS_1,  ITEM_BOMBS_5 };
    return (which >= 0 && which < (int)(sizeof(kIds) / sizeof(kIds[0]))) ? kIds[which] : -1;
}

/** MM's GI_* ids by index: 0 GI_BOMBCHUS_10, 1 GI_BOMBCHUS_1, 2 GI_RUPEE_BLUE (not
 *  gated); -1 past it. */
extern "C" int MM_McbTest_GetItemId(int which) {
    static const int kIds[] = { GI_BOMBCHUS_10, GI_BOMBCHUS_1, GI_RUPEE_BLUE };
    return (which >= 0 && which < (int)(sizeof(kIds) / sizeof(kIds[0]))) ? kIds[which] : -1;
}

/** MM's RI_* ids by index: 0 RI_BOMBCHU, 1 RI_BOMBCHU_5, 2 RI_BOMBCHU_10,
 *  3 RI_BOMB_BAG_20, 4 RI_BOMBCHU_BAG (the logic-only stand-in), 5 RI_BOMBS_5;
 *  -1 past it. */
extern "C" int MM_McbTest_RandoId(int which) {
    static const int kIds[] = { RI_BOMBCHU, RI_BOMBCHU_5, RI_BOMBCHU_10, RI_BOMB_BAG_20, RI_BOMBCHU_BAG, RI_BOMBS_5 };
    return (which >= 0 && which < (int)(sizeof(kIds) / sizeof(kIds[0]))) ? kIds[which] : -1;
}

/** MM's REAL give, MM_Item_Give(NULL, @p item); its return value. */
extern "C" int MM_McbTest_Give(int item) {
    return (int)MM_Item_Give(nullptr, (u8)item);
}

/** MM's REAL obtainability, MM_Item_CheckObtainability(@p item). */
extern "C" int MM_McbTest_CheckObtainability(int item) {
    return (int)MM_Item_CheckObtainability((u8)item);
}

/** MM's REAL MM_Inventory_ChangeAmmo(ITEM_BOMBCHU, @p delta). */
extern "C" void MM_McbTest_ChangeAmmo(int delta) {
    MM_Inventory_ChangeAmmo(ITEM_BOMBCHU, (s16)delta);
}

/** Rando::IsItemObtainable(@p ri), no check. */
extern "C" int MM_McbTest_Obtainable(int ri) {
    return Rando::IsItemObtainable((RandoItemId)ri) ? 1 : 0;
}

/** Rando::ConvertItem(@p ri), no check. */
extern "C" int MM_McbTest_Convert(int ri) {
    return (int)Rando::ConvertItem((RandoItemId)ri);
}

/** MM's REAL rando give, Rando::GiveItem(@p ri). */
extern "C" void MM_McbTest_GiveRando(int ri) {
    Rando::GiveItem((RandoItemId)ri);
}

/** MM's REAL rando removal, Rando::RemoveItem(@p ri). */
extern "C" void MM_McbTest_RemoveRando(int ri) {
    Rando::RemoveItem((RandoItemId)ri);
}

// Rando/ItemAdapterSingleExe.cpp: the item view's authored MM save.
extern "C" int MM_ItemAdapter_TestAuthorSave(void* buf, size_t size, int variant);

/** The item view's MM save for combo-item-view's Bombchu leg (#1702 C8): the
 *  adapter's variant-3 world (a level-2 Bomb Bag, 30, and 13 Bombchus in their
 *  slot) as a randomizer file holding the Bombchu Bag thermometer @p chuFlags (1
 *  flag 81, 2 flag 82, 4 flag 83). Writes @p buf only; returns 1, or 0 when the
 *  adapter refuses the buffer. */
extern "C" int MM_McbTest_AuthorViewSave(void* buf, size_t size, int chuFlags) {
    if (MM_ItemAdapter_TestAuthorSave(buf, size, 3) != 1) {
        return 0;
    }
    SaveContext* s = static_cast<SaveContext*>(buf);
    s->save.shipSaveInfo.saveType = SAVETYPE_RANDO;
    for (int i = 0; i < 3; i++) {
        if ((chuFlags & (1 << i)) != 0) {
            const int flag = kMcbFlags[i];
            s->save.shipSaveInfo.rando.randoInf[flag >> 4] |= (u16)(1u << (flag & 0xF));
        }
    }
    return 1;
}

#endif
