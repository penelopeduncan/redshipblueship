#ifndef CURIOSITY_SHOP_REFILLS_PURCHASE_H
#define CURIOSITY_SHOP_REFILLS_PURCHASE_H

// 2Ship a0411a1b0 (upstream PR 1465): the purchase rule of a Curiosity Shop refill. Header-only so
// mm_curiosity_shop_refills_1755_test.cpp can test the decision without naming a symbol CuriosityShopRefills.cpp
// defines: such a reference would pull that registrar TU into the link by itself, and MMRegistrarCoverage could no
// longer see it dropped from ship__Enh_registrars.

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif
#include "overlays/actors/ovl_En_GirlA/z_en_girla.h"
#ifdef __cplusplus
}
#endif

static inline s32 CuriosityShopRefills_PurchaseResult(bool hasEmptyBottle, int rupees, int price) {
    if (!hasEmptyBottle) {
        return CANBUY_RESULT_NEED_EMPTY_BOTTLE;
    }

    if (rupees < price) {
        return CANBUY_RESULT_NEED_RUPEES;
    }

    // [RSBS #1927] Upstream returns CANBUY_RESULT_SUCCESS_2. On that result EnFsn_HandleCanPlayerBuyItem sets
    // WEEKEVENTREG_BOUGHT_CURIOSITY_SHOP_SPECIAL_ITEM, which hides the day 3 special item (or the randomizer check
    // standing there) until the next Song of Time. SUCCESS_1 is what the shop's ordinary items return.
    return CANBUY_RESULT_SUCCESS_1;
}

#endif // CURIOSITY_SHOP_REFILLS_PURCHASE_H
