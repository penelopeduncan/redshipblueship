/**
 * @file oot_one_off_obtainability_test.cpp
 * Rando row RandoOneOffObtainability (`--test rando-one-off-obtainability`, CMake/SingleExecutable.cmake beside
 * RandoShopCrossingsMM). Two small Ocarina of Time fixes that read the item table and the seed context, so they need
 * the generated context the headless bridge builds; the row asserts on no placement the generation made.
 *
 *   O. Ship of Harkinian ab678038a (upstream PR 7441; #1917): the "already have" test for one-off items compares the
 *      slot with the item itself, not with ITEM_NONE.
 *        O1: each of the ten one-off items (Boomerang, Lens, Hammer, the three arrows, Din's, Farore's, Nayru's with
 *            Roc's Feather off) with a bottle in its slot is CAN_OBTAIN (today: CANT_OBTAIN_ALREADY_HAVE, so a shop
 *            refuses it and every other check holding it gives a blue rupee). Controls: the item itself is
 *            CANT_OBTAIN_ALREADY_HAVE, ITEM_NONE is CAN_OBTAIN.
 *        O2: Progressive Ocarina / Hookshot with a bottle in the slot are CAN_OBTAIN (today the switch's `default:`
 *            refused them); only the top tier refuses.
 *        O3: Item::GetGIEntry gives the first tier for a foreign slot value (today RG_NONE's entry: ITEM_NONE,
 *            GI_RUPEE_GREEN), read through the logic's own save; the known tiers are unchanged.
 *        O4: end to end, Context::GetFinalGIEntry for a check holding Din's Fire, with a bottle in Din's slot, gives
 *            Din's Fire, not the blue rupee.
 *   L. #1949: the randomizer pickup toast (VB_GIVE_ITEM_FROM_ITEM_00, the get-item animation skipped) names the item
 *      through Text's getter.
 *        L1: every named row of the item table in English, German and French names something that is neither
 *            empty nor "TranslateThis" (the helper the toast calls).
 *        L2: the REAL hook, for each of the 22 silver rupee items in French and in German, toasts a name that is not
 *            "TranslateThis" (today the raw .french / .german members are printed). The counterfactual is observed:
 *            the raw French member of the first one is the placeholder.
 *
 * Everything the legs write (the live save, the logic save's slots, Roc's Feather, a check's placement and price,
 * OoT_gPlayState, the toast recorder) is put back before the row returns, pass or fail.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

#include "soh/OTRGlobals.h"
#include "soh/Enhancements/randomizer/randomizer.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/Enhancements/randomizer/item.h"
#include "soh/Enhancements/randomizer/item_location.h"
#include "soh/Enhancements/randomizer/logic.h"

extern "C" {
#include <z64.h>
#include "variables.h"
#include "macros.h"
extern PlayState* OoT_gPlayState;
}

// games/oot/soh/Enhancements/randomizer/3drando/menu.cpp: the headless generation bridge.
extern "C" int Rando_HeadlessSeedTest(const char* seedStr);
// hook_handlers.cpp (#1949): the toast's item name, and the real VB_GIVE_ITEM_FROM_ITEM_00 case.
extern "C" void OoT_Rando_TestItem00ToastRandoItemName(uint16_t rgid, uint8_t language, char* out, size_t cap);
extern "C" int OoT_Rando_TestItem00Give(EnItem00* item00);
// Notification.cpp: the toast recorder.
extern "C" void OoT_Notification_RecordForTest(int on);
extern "C" int OoT_Notification_EmittedCountForTest(void);
extern "C" int OoT_Notification_EmittedAtForTest(int index, char* out, size_t cap);

namespace {

#define OOO_ASSERT(cond, ...)                                      \
    do {                                                           \
        if (!(cond)) {                                             \
            printf("[TEST] FAIL (rando-one-off-obtainability): "); \
            printf(__VA_ARGS__);                                   \
            printf(" (%s:%d)\n", __FILE__, __LINE__);              \
            return 1;                                              \
        }                                                          \
    } while (0)

const char* OooObtainName(ItemObtainability o) {
    switch (o) {
        case CAN_OBTAIN:
            return "CAN_OBTAIN";
        case CANT_OBTAIN_ALREADY_HAVE:
            return "CANT_OBTAIN_ALREADY_HAVE";
        default:
            return "another refusal";
    }
}

struct OooOneOff {
    RandomizerGet rg;
    uint8_t item; // the ItemID whose slot is tested
    const char* name;
};

const OooOneOff kOooOneOffs[] = {
    { RG_BOOMERANG, ITEM_BOOMERANG, "Boomerang" },        { RG_LENS_OF_TRUTH, ITEM_LENS, "Lens of Truth" },
    { RG_MEGATON_HAMMER, ITEM_HAMMER, "Megaton Hammer" }, { RG_FIRE_ARROWS, ITEM_ARROW_FIRE, "Fire Arrows" },
    { RG_ICE_ARROWS, ITEM_ARROW_ICE, "Ice Arrows" },      { RG_LIGHT_ARROWS, ITEM_ARROW_LIGHT, "Light Arrows" },
    { RG_DINS_FIRE, ITEM_DINS_FIRE, "Din's Fire" },       { RG_FARORES_WIND, ITEM_FARORES_WIND, "Farore's Wind" },
    { RG_NAYRUS_LOVE, ITEM_NAYRUS_LOVE, "Nayru's Love" },
};

// Everything the row writes, put back however it returns.
struct OooStateGuard {
    std::unique_ptr<SaveContext> savedLive;
    SaveContext* logicSave;
    std::unique_ptr<SaveContext> savedLogic;
    uint8_t savedRocs;
    PlayState* prevPlay;
    RandomizerCheck placedRc = RC_UNKNOWN_CHECK;
    RandomizerGet placedBefore = RG_NONE;
    uint16_t priceBefore = 0;

    explicit OooStateGuard(const std::shared_ptr<Rando::Context>& ctx)
        : savedLive(new SaveContext(gSaveContext)), logicSave(ctx->GetLogic()->GetSaveContext()),
          savedRocs(ctx->GetOption(RSK_ROCS_FEATHER).Get()), prevPlay(OoT_gPlayState) {
        if (logicSave != nullptr) {
            savedLogic.reset(new SaveContext(*logicSave));
        }
    }
    ~OooStateGuard() {
        auto ctx = Rando::Context::GetInstance();
        if (placedRc != RC_UNKNOWN_CHECK) {
            ctx->GetItemLocation(placedRc)->SetPlacedItem(placedBefore);
            ctx->GetItemLocation(placedRc)->SetPrice(priceBefore);
        }
        ctx->GetOption(RSK_ROCS_FEATHER).Set(savedRocs);
        if (logicSave != nullptr && savedLogic != nullptr) {
            *logicSave = *savedLogic;
        }
        gSaveContext = *savedLive;
        OoT_gPlayState = prevPlay;
        OoT_Notification_RecordForTest(0);
    }
};

ItemObtainability OooObtain(RandomizerGet rg) {
    return OTRGlobals::Instance->gRandomizer->GetItemObtainabilityFromRandomizerGet(rg);
}

int OooRunObtainability(const std::shared_ptr<Rando::Context>& ctx, OooStateGuard& guard) {
    ctx->GetOption(RSK_ROCS_FEATHER).Set((uint8_t)0); // Nayru's Love is read from its slot only without it

    // ---- O1: the ten one-off items ---------------------------------------------
    for (const OooOneOff& o : kOooOneOffs) {
        INV_CONTENT(o.item) = ITEM_BOTTLE;
        const ItemObtainability foreign = OooObtain(o.rg);
        INV_CONTENT(o.item) = o.item;
        const ItemObtainability own = OooObtain(o.rg);
        INV_CONTENT(o.item) = ITEM_NONE;
        const ItemObtainability none = OooObtain(o.rg);
        printf("[TEST] O1 %s: a bottle in its slot -> %s, itself -> %s, empty -> %s\n", o.name, OooObtainName(foreign),
               OooObtainName(own), OooObtainName(none));
        OOO_ASSERT(foreign == CAN_OBTAIN,
                   "O1: %s counts as \"already have\" while its slot holds a bottle: the shop refuses it and every "
                   "other check holding it gives a blue rupee (ab678038a)",
                   o.name);
        OOO_ASSERT(own == CANT_OBTAIN_ALREADY_HAVE, "O1 control: %s is buyable while already held", o.name);
        OOO_ASSERT(none == CAN_OBTAIN, "O1 control: %s is refused with its slot empty", o.name);
    }

    // ---- O2: the progressive Ocarina and Hookshot --------------------------------
    struct Tiered {
        RandomizerGet rg;
        uint8_t slotItem;
        uint8_t first;
        uint8_t top;
        const char* name;
    };
    const Tiered kTiered[] = {
        { RG_PROGRESSIVE_OCARINA, ITEM_OCARINA_FAIRY, ITEM_OCARINA_FAIRY, ITEM_OCARINA_TIME, "Progressive Ocarina" },
        { RG_PROGRESSIVE_HOOKSHOT, ITEM_HOOKSHOT, ITEM_HOOKSHOT, ITEM_LONGSHOT, "Progressive Hookshot" },
    };
    for (const Tiered& t : kTiered) {
        INV_CONTENT(t.slotItem) = ITEM_BOTTLE;
        const ItemObtainability foreign = OooObtain(t.rg);
        INV_CONTENT(t.slotItem) = ITEM_NONE;
        const ItemObtainability none = OooObtain(t.rg);
        INV_CONTENT(t.slotItem) = t.first;
        const ItemObtainability first = OooObtain(t.rg);
        INV_CONTENT(t.slotItem) = t.top;
        const ItemObtainability top = OooObtain(t.rg);
        INV_CONTENT(t.slotItem) = ITEM_NONE;
        printf("[TEST] O2 %s: bottle -> %s, empty -> %s, first tier -> %s, top tier -> %s\n", t.name,
               OooObtainName(foreign), OooObtainName(none), OooObtainName(first), OooObtainName(top));
        OOO_ASSERT(foreign == CAN_OBTAIN, "O2: %s is refused while its slot holds a bottle (ab678038a)", t.name);
        OOO_ASSERT(none == CAN_OBTAIN && first == CAN_OBTAIN && top == CANT_OBTAIN_ALREADY_HAVE,
                   "O2 control: %s does not refuse at the top tier only", t.name);
    }

    // ---- O3: Item::GetGIEntry's first tier for a foreign slot value --------------
    // GetGIEntry reads the logic's own save (Logic::CurrentInventory), the live
    // save during play (savefile.cpp points it there); its slots are written here.
    SaveContext* logicSave = guard.logicSave;
    OOO_ASSERT(logicSave != nullptr, "O3 fixture: the logic has no save context");
    struct GiCase {
        RandomizerGet rg;
        uint8_t slotItem;
        uint8_t value;
        RandomizerGet expect;
    };
    const GiCase kGiCases[] = {
        { RG_PROGRESSIVE_OCARINA, ITEM_OCARINA_FAIRY, ITEM_BOTTLE, RG_FAIRY_OCARINA },
        { RG_PROGRESSIVE_OCARINA, ITEM_OCARINA_FAIRY, ITEM_NONE, RG_FAIRY_OCARINA },
        { RG_PROGRESSIVE_OCARINA, ITEM_OCARINA_FAIRY, ITEM_OCARINA_FAIRY, RG_OCARINA_OF_TIME },
        { RG_PROGRESSIVE_OCARINA, ITEM_OCARINA_FAIRY, ITEM_OCARINA_TIME, RG_OCARINA_OF_TIME },
        { RG_PROGRESSIVE_HOOKSHOT, ITEM_HOOKSHOT, ITEM_BOTTLE, RG_HOOKSHOT },
        { RG_PROGRESSIVE_HOOKSHOT, ITEM_HOOKSHOT, ITEM_NONE, RG_HOOKSHOT },
        { RG_PROGRESSIVE_HOOKSHOT, ITEM_HOOKSHOT, ITEM_HOOKSHOT, RG_LONGSHOT },
        { RG_PROGRESSIVE_HOOKSHOT, ITEM_HOOKSHOT, ITEM_LONGSHOT, RG_LONGSHOT },
    };
    for (const GiCase& c : kGiCases) {
        logicSave->inventory.items[OoT_gItemSlots[c.slotItem]] = c.value;
        const std::shared_ptr<GetItemEntry> got = Rando::StaticData::RetrieveItem(c.rg).GetGIEntry();
        const std::shared_ptr<GetItemEntry> want = Rando::StaticData::RetrieveItem(c.expect).GetGIEntry();
        logicSave->inventory.items[OoT_gItemSlots[c.slotItem]] =
            guard.savedLogic->inventory.items[OoT_gItemSlots[c.slotItem]];
        printf("[TEST] O3 %d with slot value 0x%02X: itemId 0x%02X getItemId 0x%02X (want itemId 0x%02X getItemId "
               "0x%02X)\n",
               (int)c.rg, (unsigned)c.value, got ? (unsigned)got->itemId : 0xFFFFu,
               got ? (unsigned)got->getItemId : 0xFFFFu, want ? (unsigned)want->itemId : 0xFFFFu,
               want ? (unsigned)want->getItemId : 0xFFFFu);
        OOO_ASSERT(
            got != nullptr && got == want,
            "O3: progressive item %d with slot value 0x%02X does not give tier %d (a foreign value gave RG_NONE's "
            "entry: no item; ab678038a)",
            (int)c.rg, (unsigned)c.value, (int)c.expect);
    }

    // ---- O4: end to end, a check holding Din's Fire -------------------------------
    guard.placedRc = RC_KF_MIDOS_TOP_LEFT_CHEST;
    guard.placedBefore = ctx->GetItemLocation(guard.placedRc)->GetPlacedRandomizerGet();
    guard.priceBefore = ctx->GetItemLocation(guard.placedRc)->GetPrice();
    ctx->GetItemLocation(guard.placedRc)->SetPlacedItem(RG_DINS_FIRE);
    INV_CONTENT(ITEM_DINS_FIRE) = ITEM_BOTTLE;
    // The refusal path builds a blue rupee through ItemTableManager, which this
    // process may lack: only the obtainable path is entered.
    const ItemObtainability dins = OooObtain(RG_DINS_FIRE);
    OOO_ASSERT(dins == CAN_OBTAIN,
               "O4: a check holding Din's Fire would give a blue rupee while Din's slot holds a bottle (ab678038a)");
    const GetItemEntry finalEntry = ctx->GetFinalGIEntry(guard.placedRc, true);
    const std::shared_ptr<GetItemEntry> dinsEntry = Rando::StaticData::RetrieveItem(RG_DINS_FIRE).GetGIEntry();
    printf("[TEST] O4: the check gives modIndex %d getItemId 0x%X (Din's Fire 0x%X)\n", (int)finalEntry.modIndex,
           (unsigned)finalEntry.getItemId, (unsigned)dinsEntry->getItemId);
    OOO_ASSERT(finalEntry.modIndex == dinsEntry->modIndex && finalEntry.getItemId == dinsEntry->getItemId,
               "O4: the check does not give Din's Fire");
    INV_CONTENT(ITEM_DINS_FIRE) = ITEM_NONE;
    return 0;
}

int OooRunToastNames(void) {
    // ---- L1: every row, three languages ---------------------------------------------
    const uint8_t kLanguages[3] = { LANGUAGE_ENG, LANGUAGE_GER, LANGUAGE_FRA };
    int rows = 0;
    int unnamed = 0;
    for (int rg = RG_NONE + 1; rg < RG_MAX; rg++) {
        // An id the table never fills has no English name; item_list.cpp skips
        // those rows too when it builds itemNameToEnum.
        if (Rando::StaticData::RetrieveItem((RandomizerGet)rg).GetName().english.empty()) {
            unnamed++;
            continue;
        }
        for (uint8_t lang : kLanguages) {
            char name[256] = { 0 };
            OoT_Rando_TestItem00ToastRandoItemName((uint16_t)rg, lang, name, sizeof(name));
            OOO_ASSERT(name[0] != '\0' && strcmp(name, "TranslateThis") != 0,
                       "L1: item %d in language %d names \"%s\" (#1949)", rg, (int)lang, name);
        }
        rows++;
    }
    // The counterfactual, observed: the raw member the toast used to print.
    const std::string rawFrench = Rando::StaticData::RetrieveItem(RG_SHADOW_SILVER_BLADES).GetName().french;
    printf("[TEST] L1: %d rows named in three languages (%d ids with no row); the raw French member of "
           "RG_SHADOW_SILVER_BLADES is \"%s\"\n",
           rows, unnamed, rawFrench.c_str());
    OOO_ASSERT(rows > 200, "L1 fixture: only %d named rows in the item table", rows);
    OOO_ASSERT(rawFrench == "TranslateThis",
               "L1 fixture: the silver rupee items are translated now, so this row no longer tells the getter from the "
               "raw member");

    // ---- L2: the real hook, the 22 silver rupee items, French and German -------------
    static PlayState sOooPlay;
    std::memset(&sOooPlay, 0, sizeof(sOooPlay));
    OoT_gPlayState = &sOooPlay;
    OoT_Notification_RecordForTest(1);
    const uint8_t kForeignLanguages[2] = { LANGUAGE_FRA, LANGUAGE_GER };
    int toasts = 0;
    for (int rg = RG_SHADOW_SILVER_BLADES; rg <= RG_GANONS_CASTLE_MQ_SILVER_SHADOW; rg++) {
        for (uint8_t lang : kForeignLanguages) {
            gSaveContext.language = lang;
            static EnItem00 sOooItem00;
            std::memset(&sOooItem00, 0, sizeof(sOooItem00));
            sOooItem00.actor.params = ITEM00_SOH_GIVE_ITEM_ENTRY;
            sOooItem00.itemEntry = *Rando::StaticData::RetrieveItem((RandomizerGet)rg).GetGIEntry();
            OOO_ASSERT(sOooItem00.itemEntry.modIndex == MOD_RANDOMIZER && sOooItem00.itemEntry.getItemId == rg,
                       "L2 fixture: item %d's entry is not a randomizer entry", rg);
            const int before = OoT_Notification_EmittedCountForTest();
            (void)OoT_Rando_TestItem00Give(&sOooItem00);
            char line[256] = { 0 };
            (void)OoT_Notification_EmittedAtForTest(OoT_Notification_EmittedCountForTest() - 1, line, sizeof(line));
            OOO_ASSERT(OoT_Notification_EmittedCountForTest() == before + 1,
                       "L2: the pickup of item %d in language %d toasted %d times", rg, (int)lang,
                       OoT_Notification_EmittedCountForTest() - before);
            OOO_ASSERT(strstr(line, "TranslateThis") == nullptr,
                       "L2: the pickup toast of item %d in language %d reads \"%s\" (#1949)", rg, (int)lang, line);
            toasts++;
        }
    }
    printf("[TEST] L2: %d silver rupee pickup toasts in French and German, none prints \"TranslateThis\"\n", toasts);
    OOO_ASSERT(toasts == 44, "L2 fixture: %d toasts, expected 22 items x 2 languages", toasts);
    return 0;
}

} // namespace

extern "C" int OoT_OneOffObtainability_RunGenerated(void) {
    printf("[TEST] rando-one-off-obtainability: one-off items are not \"already had\" for a foreign slot value "
           "(ab678038a), and the pickup toast names every item in every language (#1949)\n");
    const int genRc = Rando_HeadlessSeedTest("RSBSONEOFF1917");
    if (genRc != 0) {
        printf("[TEST] FAIL (rando-one-off-obtainability): headless OoT seed generation failed (%d)\n", genRc);
        return 1;
    }
    auto ctx = Rando::Context::GetInstance();
    if (ctx == nullptr || OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandomizer == nullptr) {
        printf("[TEST] FAIL (rando-one-off-obtainability): no randomizer context after generation\n");
        return 1;
    }
    int rc = 0;
    {
        OooStateGuard guard(ctx);
        rc = OooRunObtainability(ctx, guard);
    }
    if (rc == 0) {
        OooStateGuard guard(ctx);
        rc = OooRunToastNames();
    }
    printf("[TEST] %s: rando-one-off-obtainability\n", rc == 0 ? "PASS" : "FAIL");
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
