/**
 * @file mm_world_pickup_draw_test.cpp
 * Majora's Mask's world pickups show the item they really hold (#1600 step 7).
 *
 *   mm-world-pickup-draw (CTest MmWorldPickupDraw, redship tier, ROM-free,
 *   generates nothing). The C half (src/common/tests/test_mm_host_contract.c)
 *   first reads every world pickup's draw from source; this half then drives
 *   the real draws into a real MM GraphicsContext (the ForeignModel row's
 *   FakeDrawPlay, ForeignModelSingleExe.cpp, copied here).
 *
 *   THE RULE. A pot, crate, barrel, snowball, grass, tree, hive, butterfly,
 *   freestanding item, token, stray fairy or heart container that hosts an
 *   Ocarina of Time item holds MM's junk cover in RANDO_SAVE_CHECKS; drawing
 *   that cover would hide a progression item behind a rupee. Every such draw
 *   goes through Rando::ActorBehavior::DrawCheckItem, which draws the hosted
 *   item's own model (the shop shelf's way, EnGirlA_RandoDrawFunc), or MM's
 *   model-less sparkle when MM cannot draw it here; never the cover.
 *
 *   (d) THE DRAWS, run only when the C half found every draw in source (a draw
 *       that still drew the cover would load the cover's model, which a
 *       ROM-free row has not got): with the OoT item on a pot, a grass, a
 *       freestanding item, a Gold Skulltula token, Odolwa's heart container and
 *       a Deku Playground rupee, and no model archive mounted (so the foreign
 *       model is refused and the stand-in shows), each draw emits no list,
 *       matrix or vertex command (the stand-in, Rando::DrawItem(RI_NONE) on an
 *       even frame, writes only the actor's highlight, while the cover draws an
 *       MM model, which loads a setup list, a matrix and its own list; red
 *       before) and leaves the matrix stack where it was. The pot, grass and
 *       freestanding draws are lambdas handed to CustomItem::Spawn, which a
 *       ROM-free row cannot spawn: they are driven through DrawCheckItem, the
 *       one call the C half finds in them; the token, heart and rupee through
 *       their own named draw functions.
 *   (v) THE DRESSING ("Chest Size & Texture Matches Contents"): a pot hosting
 *       the OoT item (a major item in OoT) is dressed as major
 *       (Rando::ActorBehavior::DressingTypeForCheck, Rando::Foreign::
 *       ChestItemTypeForCheck's answer, as a chest is dressed), and ObjGrass's
 *       three real list choosers (a bush, its translucent layer, a cuttable
 *       grass) give a grass hosting it the lists a grass holding MM's own
 *       Hookshot gets, not the junk cover's (red before: the cover's junk
 *       dressing). The C half also reads the four dressing files: each asks the
 *       helper, and none reads an item's type itself.
 *
 *   Every piece of state touched (the whole MM SaveContext, the combo record,
 *   the play and game state, the matrix stack, the model mount answer, the
 *   dressing CVar) is restored before the row returns.
 */

#include "global.h"

#include <libultraship/bridge/consolevariablebridge.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <vector>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_WorldPickupDraw_Run(uint8_t, uint16_t, int) {
    return 1;
}
#else

#include "2s2h/ObjectExtension/ObjectExtension.h"
#include "2s2h/Rando/ActorBehavior/ActorBehavior.h"
#include "2s2h/Rando/Foreign.h"
#include "2s2h/Rando/Rando.h"
#include "2s2h/Rando/StaticData/StaticData.h"
#include "context.h"
#include "crossing_store.h"
#include "foreign_items.h"
#include "shared_items.h"

extern "C" {
#include "variables.h"
// Rando/ForeignModelSingleExe.cpp: -1 asks the archive manager, 0 / 1 answers that.
void MM_ForeignModel_TestSetMountOverride(int value);
}

// The named draws of three world pickups (Rando/ActorBehavior).
void EnSi_DrawCustom(Actor* thisx, PlayState* play);
void ItemBHeart_DrawCustom(Actor* thisx, PlayState* play);
void Gamelupy_RandoDrawFunc(Actor* actor, PlayState* play);
// ObjGrass's list choosers (Rando/ActorBehavior/ObjGrass.cpp).
Gfx* GetObjGrassDList(RandoCheckId randoCheckId);
Gfx* GetObjGrassXluDList(RandoCheckId randoCheckId);
Gfx* GetCuttableGrassDList(RandoCheckId randoCheckId);

namespace {

const char* const kDrawRow = "mm-world-pickup-draw";

#define MWPD_ASSERT(cond, ...)                                     \
    do {                                                           \
        if (!(cond)) {                                             \
            printf("[TEST] FAIL (%s): ", kDrawRow);                \
            printf(__VA_ARGS__);                                   \
            printf("  [%s] (%s:%d)\n", #cond, __FILE__, __LINE__); \
            return 1;                                              \
        }                                                          \
    } while (0)

/** A PlayState with a real GraphicsContext (three arenas) and a real matrix
 *  stack, so MM's own draw primitives run unmodified (ForeignModelSingleExe.cpp's
 *  FakeDrawPlay); everything it replaces is restored on destruction. */
struct FakeDrawPlay {
    PlayState* play = nullptr;
    GraphicsContext* gfxCtx = nullptr;
    std::vector<Gfx> opa = std::vector<Gfx>(4096);
    std::vector<Gfx> xlu = std::vector<Gfx>(1024);
    std::vector<Gfx> overlay = std::vector<Gfx>(64);
    MtxF stack[20];
    PlayState* savedPlay = nullptr;
    GameState* savedGame = nullptr;
    MtxF* savedStack = nullptr;
    MtxF* savedCurrent = nullptr;

    static void InitArena(TwoHeadGfxArena* arena, std::vector<Gfx>& buf) {
        arena->size = buf.size() * sizeof(Gfx);
        arena->start = buf.data();
        arena->p = buf.data();
        arena->d = buf.data() + buf.size();
    }
    static void Identity(MtxF* m) {
        std::memset(m, 0, sizeof(*m));
        for (int i = 0; i < 4; i++) {
            m->mf[i][i] = 1.0f;
        }
    }

    FakeDrawPlay() {
        play = (PlayState*)std::calloc(1, sizeof(PlayState));
        gfxCtx = (GraphicsContext*)std::calloc(1, sizeof(GraphicsContext));
        InitArena(&gfxCtx->polyOpa, opa);
        InitArena(&gfxCtx->polyXlu, xlu);
        InitArena(&gfxCtx->overlay, overlay);
        play->state.gfxCtx = gfxCtx;
        play->state.frames = 8; // even: the stand-in's sparkle spawns no effect
        Identity(&play->billboardMtxF);
        savedPlay = MM_gPlayState;
        savedGame = MM_gGameState;
        MM_gPlayState = play;
        MM_gGameState = &play->state;
        savedStack = MM_sMatrixStack;
        savedCurrent = MM_sCurrentMatrix;
        MM_sMatrixStack = stack;
        MM_sCurrentMatrix = stack;
        Identity(&stack[0]);
    }
    ~FakeDrawPlay() {
        MM_sMatrixStack = savedStack;
        MM_sCurrentMatrix = savedCurrent;
        MM_gPlayState = savedPlay;
        MM_gGameState = savedGame;
        std::free(gfxCtx);
        std::free(play);
    }
};

/** The list, matrix and vertex commands one layer carries. MM_gSPDisplayList
 *  resolves an OTR path before it emits G_DL, so an MM model cannot be told by
 *  its list's pointer; any model loads a list and a matrix, while the stand-in
 *  writes only the highlight (a LookAt and a tile). */
int GeometryCommands(const Gfx* begin, const Gfx* end) {
    int commands = 0;
    for (const Gfx* g = begin; g < end; g++) {
        switch (((uint32_t)g->words.w0 >> 24) & 0xFF) {
            case (uint8_t)G_DL:
            case G_DL_OTR_FILEPATH:
            case G_DL_OTR_HASH:
            case (uint8_t)G_MTX:
            case G_MTX_OTR:
            case G_MTX_OTR2:
            case G_VTX:
            case G_VTX_OTR_FILEPATH:
            case G_VTX_OTR_HASH:
                commands++;
                break;
            default:
                break;
        }
    }
    return commands;
}

/** Everything the row touches, put back on every exit. */
struct DrawRestore {
    std::unique_ptr<SaveContext> save;
    std::unique_ptr<ComboContext> combo;
    DrawRestore() : save(std::make_unique<SaveContext>()), combo(std::make_unique<ComboContext>()) {
        memcpy(save.get(), &gSaveContext, sizeof(SaveContext));
        memcpy(combo.get(), &gComboCtx, sizeof(ComboContext));
    }
    ~DrawRestore() {
        MM_ForeignModel_TestSetMountOverride(-1);
        memcpy(&gSaveContext, save.get(), sizeof(SaveContext));
        Combo_ClearForeignPlacements();
        Combo_Crossings_Clear();
        memcpy(&gComboCtx, combo.get(), sizeof(ComboContext));
    }
};

SharedItem sItem;

/** Check `id` hosts the OoT item: shuffled, MM's junk cover in the save table,
 *  the item in the placement table. */
bool HostForeign(RandoCheckId id) {
    memset(&RANDO_SAVE_CHECKS[id], 0, sizeof(RandoSaveCheck));
    RANDO_SAVE_CHECKS[id].shuffled = true;
    RANDO_SAVE_CHECKS[id].randoItemId = RI_JUNK; // the cover a crossing host holds
    return Combo_SetForeignPlacement((uint16_t)id, sItem) >= 0 && Rando::Foreign::IsForeignCheck(id);
}

/** The first check of `type` with a `flagType` flag below `flagLimit` that the
 *  flag lookup in its own scene maps back to it, or RC_UNKNOWN. */
RandoCheckId FirstFlaggedRow(RandoCheckType type, FlagType flagType, s16 flagLimit) {
    for (const auto& [id, row] : Rando::StaticData::Checks) {
        if (row.randoCheckType == type && row.flagType == flagType && row.flag >= 0 && row.flag < flagLimit &&
            Rando::StaticData::GetCheckFromFlag(flagType, row.flag, (s16)row.sceneId).randoCheckId == id) {
            return id;
        }
    }
    return RC_UNKNOWN;
}

/** The first check of `type`, or RC_UNKNOWN. */
RandoCheckId FirstRow(RandoCheckType type) {
    for (const auto& [id, row] : Rando::StaticData::Checks) {
        if (row.randoCheckType == type) {
            return id;
        }
    }
    return RC_UNKNOWN;
}

struct DrawCase {
    const char* name;
    RandoCheckId check;
    s16 sceneId;
    std::function<void(Actor*, PlayState*)> draw;
    s16 actorId;
    s16 params;
};

// ---- (d) -------------------------------------------------------------------

int DrawLegs() {
    std::vector<DrawCase> cases;
    const auto direct = [](Actor* actor, PlayState*) {
        Rando::ActorBehavior::DrawCheckItem(Rando::ActorBehavior::GetObjectRandoCheckId(actor), actor);
    };
    const RandoCheckId pot = FirstRow(RCTYPE_POT);
    const RandoCheckId grass = FirstRow(RCTYPE_GRASS);
    const RandoCheckId freestanding = FirstRow(RCTYPE_FREESTANDING);
    const RandoCheckId token = FirstFlaggedRow(RCTYPE_SKULL_TOKEN, FLAG_CYCL_SCENE_CHEST, 0x40);
    const RandoCheckId heart = Rando::StaticData::GetCheckIdFromName("RC_WOODFALL_TEMPLE_BOSS_CONTAINER");
    const RandoCheckId rupee = Rando::StaticData::GetCheckIdFromName("RC_DEKU_PLAYGROUND_DAY_1_RUPEE_01");
    MWPD_ASSERT(pot != RC_UNKNOWN && grass != RC_UNKNOWN && freestanding != RC_UNKNOWN && token != RC_UNKNOWN &&
                    heart != RC_UNKNOWN && rupee != RC_UNKNOWN,
                "(d) a world pickup's check is missing from the table\n");
    cases.push_back({ "a pot (ObjTsubo's drop)", pot, 0, direct, ACTOR_EN_ITEM00, 0 });
    cases.push_back({ "a grass (ObjGrass's drop)", grass, 0, direct, ACTOR_EN_ITEM00, 0 });
    cases.push_back({ "a freestanding item (EnItem00's replacement)", freestanding, 0, direct, ACTOR_EN_ITEM00, 0 });
    const auto& tokenRow = Rando::StaticData::Checks.at(token);
    cases.push_back({ "a Gold Skulltula token (EnSi_DrawCustom)", token, (s16)tokenRow.sceneId, EnSi_DrawCustom,
                      ACTOR_EN_SI, (s16)(tokenRow.flag << 2) });
    cases.push_back({ "Odolwa's heart container (ItemBHeart_DrawCustom)", heart, SCENE_MITURIN_BS,
                      ItemBHeart_DrawCustom, ACTOR_ITEM_B_HEART, 0 });
    cases.push_back({ "a Deku Playground rupee (Gamelupy_RandoDrawFunc)", rupee, SCENE_DEKUTES, Gamelupy_RandoDrawFunc,
                      ACTOR_EN_GAMELUPY, 0 });

    MM_ForeignModel_TestSetMountOverride(0); // no model archive: the foreign model is refused
    for (const DrawCase& c : cases) {
        Combo_ClearForeignPlacements();
        MWPD_ASSERT(HostForeign(c.check), "(d) %s: could not place the OoT item on its check\n", c.name);
        FakeDrawPlay fake;
        fake.play->sceneId = c.sceneId;
        void* block = calloc(1, 0x1000);
        MWPD_ASSERT(block != nullptr, "(d) %s: no actor block\n", c.name);
        Actor* actor = (Actor*)block;
        actor->id = c.actorId;
        actor->params = c.params;
        actor->home.rot.x = (s16)c.check; // the Deku Playground rupee's check
        actor->world.pos.y = 40.0f;       // off the (zeroed) eye, so the highlight has a direction
        Rando::ActorBehavior::SetObjectRandoCheckId(actor, c.check);
        c.draw(actor, fake.play);
        ObjectExtension::GetInstance().Free(block);
        free(block);
        const int commands = GeometryCommands(fake.opa.data(), fake.gfxCtx->polyOpa.p) +
                             GeometryCommands(fake.xlu.data(), fake.gfxCtx->polyXlu.p);
        const bool balanced = MM_sCurrentMatrix == fake.stack;
        memset(&RANDO_SAVE_CHECKS[c.check], 0, sizeof(RandoSaveCheck));
        MWPD_ASSERT(
            commands == 0,
            "(d) %s: the draw emitted %d list, matrix or vertex command(s); with the foreign model refused it must "
            "show the model-less stand-in, never the junk cover\n",
            c.name, commands);
        MWPD_ASSERT(balanced, "(d) %s: the draw left the matrix stack unbalanced\n", c.name);
        printf("[TEST] %s: (d) %s hosting an OoT item shows the stand-in, not the cover\n", kDrawRow, c.name);
    }
    MM_ForeignModel_TestSetMountOverride(-1);
    Combo_ClearForeignPlacements();
    return 0;
}

// ---- (v) -------------------------------------------------------------------

const char* const kCsmcCvar = "gEnhancements.ChestSizeAndTextureMatchContents";

/** The second grass check after `first`, or RC_UNKNOWN. */
RandoCheckId OtherGrass(RandoCheckId first) {
    for (const auto& [id, row] : Rando::StaticData::Checks) {
        if (row.randoCheckType == RCTYPE_GRASS && id != first) {
            return id;
        }
    }
    return RC_UNKNOWN;
}

int DressLegs() {
    struct CsmcOn {
        int saved;
        CsmcOn() : saved(CVarGetInteger(kCsmcCvar, 0)) {
            CVarSetInteger(kCsmcCvar, 1);
        }
        ~CsmcOn() {
            if (saved == 0) {
                CVarClear(kCsmcCvar);
            } else {
                CVarSetInteger(kCsmcCvar, saved);
            }
        }
    } csmc;

    const RandoCheckId pot = FirstRow(RCTYPE_POT);
    const RandoCheckId grass = FirstRow(RCTYPE_GRASS);
    const RandoCheckId other = OtherGrass(grass);
    MWPD_ASSERT(pot != RC_UNKNOWN && grass != RC_UNKNOWN && other != RC_UNKNOWN,
                "(v) a pot or two grass checks are missing from the table\n");
    Combo_ClearForeignPlacements();
    MWPD_ASSERT(HostForeign(pot) && HostForeign(grass), "(v) could not place the OoT item\n");
    const RandoItemType potType = Rando::ActorBehavior::DressingTypeForCheck(pot);
    MWPD_ASSERT(potType == RITYPE_MAJOR,
                "(v) a pot hosting the OoT item is dressed as type %d, want RITYPE_MAJOR (%d): the hosted item's "
                "class, never the junk cover's\n",
                (int)potType, (int)RITYPE_MAJOR);

    // The grass hosting the OoT item, against a grass holding MM's Hookshot (major) and one holding junk.
    using Chooser = Gfx* (*)(RandoCheckId);
    const struct {
        const char* name;
        Chooser choose;
    } choosers[] = { { "GetObjGrassDList", GetObjGrassDList },
                     { "GetObjGrassXluDList", GetObjGrassXluDList },
                     { "GetCuttableGrassDList", GetCuttableGrassDList } };
    for (const auto& chooser : choosers) {
        const Gfx* hosted = chooser.choose(grass);
        RANDO_SAVE_CHECKS[other].shuffled = true;
        RANDO_SAVE_CHECKS[other].randoItemId = RI_HOOKSHOT;
        const Gfx* major = chooser.choose(other);
        RANDO_SAVE_CHECKS[other].randoItemId = RI_JUNK;
        const Gfx* junk = chooser.choose(other);
        memset(&RANDO_SAVE_CHECKS[other], 0, sizeof(RandoSaveCheck));
        MWPD_ASSERT(major != junk, "(v) %s: MM's Hookshot and junk get the same list\n", chooser.name);
        MWPD_ASSERT(hosted == major, "(v) %s: a grass hosting the OoT item gets %s list, not a major item's\n",
                    chooser.name, hosted == junk ? "the junk cover's" : "another");
        printf("[TEST] %s: (v) %s dresses a grass hosting the OoT item as a major item\n", kDrawRow, chooser.name);
    }
    memset(&RANDO_SAVE_CHECKS[pot], 0, sizeof(RandoSaveCheck));
    memset(&RANDO_SAVE_CHECKS[grass], 0, sizeof(RandoSaveCheck));
    Combo_ClearForeignPlacements();
    printf("[TEST] %s: (v) a pot hosting the OoT item is dressed by the item's class\n", kDrawRow);
    return 0;
}

} // namespace

/**
 * @param ootOrigin, ootItemId an OoT item that crosses (Megaton Hammer).
 * @param drawsInSource 1 when the C half found every world pickup's draw in source.
 * @return 0 when every leg holds.
 */
extern "C" int MM_WorldPickupDraw_Run(uint8_t ootOrigin, uint16_t ootItemId, int drawsInSource) {
    printf("[TEST] %s: a world pickup that hosts an Ocarina of Time item shows that item, never the junk cover "
           "(#1600 step 7)\n",
           kDrawRow);
    memset(&sItem, 0, sizeof(sItem));
    sItem.originGame = ootOrigin;
    sItem.id = ootItemId;
    int rc = 0;
    {
        DrawRestore restore;
        // A fresh rando save: no item owned, so MM's Hookshot is offered as itself.
        memset(&gSaveContext, 0, sizeof(SaveContext));
        memset(gSaveContext.save.saveInfo.inventory.items, ITEM_NONE,
               sizeof(gSaveContext.save.saveInfo.inventory.items));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        Combo_ClearForeignPlacements();
        Combo_Crossings_Clear();
        if (drawsInSource == 0) {
            printf("[TEST] FAIL (%s): (d) skipped: the C half did not find every world pickup's draw in source, so a "
                   "draw could load the cover's model into a ROM-free row\n",
                   kDrawRow);
            rc = 1;
        } else {
            rc = DrawLegs();
        }
        if (rc == 0) {
            rc = DressLegs();
        }
    }
    if (rc != 0) {
        return rc;
    }
    printf("[TEST] PASS: %s\n", kDrawRow);
    return 0;
}

#endif
