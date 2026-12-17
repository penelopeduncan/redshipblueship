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
 *       a Deku Playground rupee, a pot's drop under the drops' 30x and a stray
 *       fairy (EnElforg_DrawCustom, which hands DrawCheckItem no actor), and no
 *       model archive mounted (so the foreign model is refused and the
 *       stand-in shows), each draw emits no list,
 *       matrix or vertex command (the stand-in, Rando::DrawItem(RI_NONE) on an
 *       even frame, writes only the actor's highlight, while the cover draws an
 *       MM model, which loads a setup list, a matrix and its own list; red
 *       before) and leaves the matrix stack where it was. The pot, grass and
 *       freestanding draws are lambdas handed to CustomItem::Spawn, which a
 *       ROM-free row cannot spawn: they are driven through DrawCheckItem, the
 *       one call the C half finds in them; the token, heart and rupee through
 *       their own named draw functions, the fairy through EnElforg_DrawCustom
 *       (its sparkles meet a full one-slot effect table, so none spawns). The
 *       drop draws are lambdas too; the 30x case restates their two lines.
 *   (m) THE MODEL: the same draws with every model path mounted (the override
 *       at 1, the shop shelf row's way, src/common/tests/test_foreign_shop_mm.c
 *       S4) and the parts emitted unloaded: each layer calls exactly the OoT
 *       item's descriptor lists (its setup list, then its parts, in
 *       ForeignModel_DrawLayer's order), never none (the stand-in) and never an
 *       MM list loaded by path (the cover); the first matrix each drawn layer
 *       loads is the draw's own pre-scale (1, 20 for the rupee and the fairy,
 *       30 for a drop) times the descriptor's scale, the factor MM's get-item
 *       scene (CheckQueue: 30x, then the descriptor) and the shelves (the
 *       shelf's 0.25 actor scale, then the descriptor) use over a native
 *       item; the matrix stack is balanced; and the fairy's actor-less call is
 *       safe. Red when DrawCheckItem skips the model, when the fairy's or the
 *       Deku Playground rupee's pre-scale changes, or when the actor-less call
 *       reaches the highlight. The drop case restates the drop lambdas' shape
 *       and pins no production line: the C half's (w) scan pins each drop's
 *       30x (and the butterfly's 8x, which no case drives) in source.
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
 *   unloaded-emit switch, the effect table, MM's random seed, which the
 *   fairy's sparkles advance, the dressing CVar) is restored before the row
 *   returns, and the junk item of the moment is forgotten. The randomizer's
 *   own stream (Ship_Random), which picking a visible junk item advances, is
 *   left where it is.
 */

#include "global.h"

#include <libultraship/bridge/consolevariablebridge.h>

#include <cmath>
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
#include "foreign_model.h"
#include "shared_items.h"

extern "C" {
#include "variables.h"
// Rando/ForeignModelSingleExe.cpp: -1 asks the archive manager, 0 / 1 answers that.
void MM_ForeignModel_TestSetMountOverride(int value);
// ... and 1 emits each model part's path as its list, unloaded, so the row reads the lists back.
void MM_ForeignModel_TestSetEmitUnresolved(int value);
// Rando/ConvertItem.cpp: the junk item of the moment, forgotten as at process start.
void MM_Rando_TestColdJunkCache(void);
// z_effect_soft_sprite.c: the effect table (NoEffectSlot).
extern EffectSsInfo MM_sEffectSsInfo;
}

// The named draws of four world pickups (Rando/ActorBehavior).
void EnElforg_DrawCustom(Actor* thisx, PlayState* play);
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
            case G_MTX_OTR_FILEPATH:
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
        MM_ForeignModel_TestSetEmitUnresolved(0);
        MM_Rando_TestColdJunkCache();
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
    float preScale; // the scale the draw applies before DrawCheckItem
};

/** EnElforg_DrawCustom spawns its sparkles every frame: a one-slot effect table
 *  whose slot outranks them, so the spawn finds no slot and returns before it
 *  touches the (absent) effect overlays. */
struct NoEffectSlot {
    EffectSsInfo saved;
    EffectSs full;
    NoEffectSlot() : saved(MM_sEffectSsInfo) {
        memset(&full, 0, sizeof(full));
        full.life = 1;     // in use
        full.priority = 0; // above every spawn's priority
        MM_sEffectSsInfo.table = &full;
        MM_sEffectSsInfo.searchStartIndex = 0;
        MM_sEffectSsInfo.tableSize = 1;
    }
    ~NoEffectSlot() {
        MM_sEffectSsInfo = saved;
    }
};

/** MM's random seed (rand.c keeps it file-static), put back exactly: one
 *  MM_Rand_Next reads the next state, and the multiplier's inverse mod 2^32
 *  steps it back. EnElforg_SpawnSparkles draws from it before its spawn finds
 *  no slot. */
struct RandRestore {
    u32 seed;
    RandRestore() {
        u32 inverse = RAND_MULTIPLIER; // odd: Newton's step doubles the bits correct (3 to start)
        for (int i = 0; i < 5; i++) {
            inverse *= 2u - (u32)RAND_MULTIPLIER * inverse;
        }
        seed = (MM_Rand_Next() - (u32)RAND_INCREMENT) * inverse;
        MM_Rand_Seed(seed);
    }
    ~RandRestore() {
        MM_Rand_Seed(seed);
    }
};

/** Every display-list call one layer carries, in order: a plain G_DL's target,
 *  or a marker for a list MM resolved by path (never a foreign model's: the
 *  row emits its parts unresolved). */
std::vector<const void*> LayerLists(const Gfx* begin, const Gfx* end) {
    static const char kResolved[] = "an MM list loaded by path";
    std::vector<const void*> lists;
    for (const Gfx* g = begin; g < end; g++) {
        switch (((uint32_t)g->words.w0 >> 24) & 0xFF) {
            case (uint8_t)G_DL:
                lists.push_back((const void*)(uintptr_t)g->words.w1);
                break;
            case G_DL_OTR_FILEPATH:
            case G_DL_OTR_HASH:
                lists.push_back(kResolved);
                break;
            default:
                break;
        }
    }
    return lists;
}

/** The lists `model` draws on `layer`, as ForeignModel_DrawLayer emits them:
 *  its setup list, then its plain parts, then its camera-facing parts. */
std::vector<const void*> ModelLists(const ComboModel& model, uint8_t layer) {
    std::vector<const void*> lists;
    for (int billboard = 0; billboard < 2; billboard++) {
        for (uint8_t i = 0; i < model.partCount; i++) {
            if (model.parts[i].layer == layer && (int)(model.parts[i].billboard != 0) == billboard) {
                lists.push_back(model.parts[i].dl);
            }
        }
    }
    if (!lists.empty()) {
        lists.insert(lists.begin(), layer == COMBO_MODEL_LAYER_OPA ? model.opaSetupList : model.xluSetupList);
    }
    return lists;
}

/** The uniform scale of the first matrix a layer loads, or -1 for none. */
float FirstMatrixScale(const Gfx* begin, const Gfx* end) {
    for (const Gfx* g = begin; g < end; g++) {
        if ((((uint32_t)g->words.w0 >> 24) & 0xFF) == (uint8_t)G_MTX) {
            MtxF mf;
            MM_Matrix_MtxToMtxF((Mtx*)(uintptr_t)g->words.w1, &mf);
            return std::sqrt(mf.mf[0][0] * mf.mf[0][0] + mf.mf[0][1] * mf.mf[0][1] + mf.mf[0][2] * mf.mf[0][2]);
        }
    }
    return -1.0f;
}

// ---- (d) and (m) -----------------------------------------------------------

int DrawLegs() {
    std::vector<DrawCase> cases;
    const auto direct = [](Actor* actor, PlayState*) {
        Rando::ActorBehavior::DrawCheckItem(Rando::ActorBehavior::GetObjectRandoCheckId(actor), actor);
    };
    // The drop draws' shape (ObjTsubo, ObjKibako, ObjTaru, ObjSnowball, ObjGrass,
    // ObjTree, ObjComb, EnItem00, EnRuppecrow): lambdas, so restated here.
    const auto drop = [](Actor* actor, PlayState*) {
        MM_Matrix_Scale(30.0f, 30.0f, 30.0f, MTXMODE_APPLY);
        Rando::ActorBehavior::DrawCheckItem(Rando::ActorBehavior::GetObjectRandoCheckId(actor), actor);
    };
    const RandoCheckId pot = FirstRow(RCTYPE_POT);
    const RandoCheckId grass = FirstRow(RCTYPE_GRASS);
    const RandoCheckId freestanding = FirstRow(RCTYPE_FREESTANDING);
    const RandoCheckId token = FirstFlaggedRow(RCTYPE_SKULL_TOKEN, FLAG_CYCL_SCENE_CHEST, 0x40);
    const RandoCheckId heart = Rando::StaticData::GetCheckIdFromName("RC_WOODFALL_TEMPLE_BOSS_CONTAINER");
    const RandoCheckId rupee = Rando::StaticData::GetCheckIdFromName("RC_DEKU_PLAYGROUND_DAY_1_RUPEE_01");
    const RandoCheckId fairy = FirstFlaggedRow(RCTYPE_STRAY_FAIRY, FLAG_CYCL_SCENE_COLLECTIBLE, 0x80);
    MWPD_ASSERT(pot != RC_UNKNOWN && grass != RC_UNKNOWN && freestanding != RC_UNKNOWN && token != RC_UNKNOWN &&
                    heart != RC_UNKNOWN && rupee != RC_UNKNOWN && fairy != RC_UNKNOWN,
                "(d) a world pickup's check is missing from the table\n");
    cases.push_back({ "a pot (ObjTsubo's drop)", pot, 0, direct, ACTOR_EN_ITEM00, 0, 1.0f });
    cases.push_back({ "a grass (ObjGrass's drop)", grass, 0, direct, ACTOR_EN_ITEM00, 0, 1.0f });
    cases.push_back(
        { "a freestanding item (EnItem00's replacement)", freestanding, 0, direct, ACTOR_EN_ITEM00, 0, 1.0f });
    const auto& tokenRow = Rando::StaticData::Checks.at(token);
    cases.push_back({ "a Gold Skulltula token (EnSi_DrawCustom)", token, (s16)tokenRow.sceneId, EnSi_DrawCustom,
                      ACTOR_EN_SI, (s16)(tokenRow.flag << 2), 1.0f });
    cases.push_back({ "Odolwa's heart container (ItemBHeart_DrawCustom)", heart, SCENE_MITURIN_BS,
                      ItemBHeart_DrawCustom, ACTOR_ITEM_B_HEART, 0, 1.0f });
    cases.push_back({ "a Deku Playground rupee (Gamelupy_RandoDrawFunc)", rupee, SCENE_DEKUTES, Gamelupy_RandoDrawFunc,
                      ACTOR_EN_GAMELUPY, 0, 20.0f });
    cases.push_back({ "a pot's drop at the drops' 30x", pot, 0, drop, ACTOR_EN_ITEM00, 0, 30.0f });
    cases.push_back({ "a stray fairy (EnElforg_DrawCustom, no actor to DrawCheckItem)", fairy, 0, EnElforg_DrawCustom,
                      ACTOR_EN_ELFORG, 0, 20.0f });

    // (m) the OoT item's own model, as MM's get-item scene and shelves draw it.
    ComboModelAnswer answer;
    MWPD_ASSERT(Combo_GetForeignItemModel((uint8_t)GAME_MM, sItem, &answer) == COMBO_MODEL_ANSWER_DESCRIPTOR,
                "(m) the OoT item has no model descriptor for MM\n");
    const ComboModel& model = answer.model;

    NoEffectSlot noEffects;
    RandRestore randRestore;
    for (int mounted = 0; mounted <= 1; mounted++) {
        // 0: no model archive, the foreign model is refused (d); 1: every path mounted (m).
        MM_ForeignModel_TestSetMountOverride(mounted);
        MM_ForeignModel_TestSetEmitUnresolved(mounted);
        for (const DrawCase& c : cases) {
            Combo_ClearForeignPlacements();
            MWPD_ASSERT(HostForeign(c.check), "(%c) %s: could not place the OoT item on its check\n",
                        mounted ? 'm' : 'd', c.name);
            FakeDrawPlay fake;
            fake.play->sceneId = c.sceneId;
            // The cover, RI_JUNK, draws the junk item of the moment, and one of those is "nothing", which would
            // pass as the stand-in. This stores one that has a model, for the draw below too (same frame).
            MWPD_ASSERT(Rando::CurrentPaidJunkItem() != RI_NONE && Rando::CurrentJunkItem() != RI_NONE,
                        "(%c) %s: the junk cover would draw nothing, so it could not be told from the stand-in\n",
                        mounted ? 'm' : 'd', c.name);
            void* block = calloc(1, 0x1000);
            MWPD_ASSERT(block != nullptr, "(%c) %s: no actor block\n", mounted ? 'm' : 'd', c.name);
            Actor* actor = (Actor*)block;
            actor->id = c.actorId;
            actor->params = c.params;
            actor->home.rot.x = (s16)c.check; // the Deku Playground rupee's and the stray fairy's check
            actor->world.pos.y = 40.0f;       // off the (zeroed) eye, so the highlight has a direction
            Rando::ActorBehavior::SetObjectRandoCheckId(actor, c.check);
            c.draw(actor, fake.play);
            ObjectExtension::GetInstance().Free(block);
            free(block);
            const bool balanced = MM_sCurrentMatrix == fake.stack;
            memset(&RANDO_SAVE_CHECKS[c.check], 0, sizeof(RandoSaveCheck));
            MWPD_ASSERT(balanced, "(%c) %s: the draw left the matrix stack unbalanced\n", mounted ? 'm' : 'd', c.name);
            if (mounted == 0) {
                const int commands = GeometryCommands(fake.opa.data(), fake.gfxCtx->polyOpa.p) +
                                     GeometryCommands(fake.xlu.data(), fake.gfxCtx->polyXlu.p);
                MWPD_ASSERT(commands == 0,
                            "(d) %s: the draw emitted %d list, matrix or vertex command(s); with the foreign model "
                            "refused it must show the model-less stand-in, never the junk cover\n",
                            c.name, commands);
                printf("[TEST] %s: (d) %s hosting an OoT item shows the stand-in, not the cover\n", kDrawRow, c.name);
                continue;
            }
            const struct {
                const char* name;
                uint8_t layer;
                const Gfx* begin;
                const Gfx* end;
            } layers[] = { { "OPA", COMBO_MODEL_LAYER_OPA, fake.opa.data(), fake.gfxCtx->polyOpa.p },
                           { "XLU", COMBO_MODEL_LAYER_XLU, fake.xlu.data(), fake.gfxCtx->polyXlu.p } };
            for (const auto& layer : layers) {
                const std::vector<const void*> got = LayerLists(layer.begin, layer.end);
                const std::vector<const void*> want = ModelLists(model, layer.layer);
                MWPD_ASSERT(got == want,
                            "(m) %s: %s emitted %zu display list(s), want the OoT model's %zu (its setup list and "
                            "parts, in order): never the stand-in (none) and never MM's cover (MM's own lists)\n",
                            c.name, layer.name, got.size(), want.size());
                if (want.empty()) {
                    continue;
                }
                const float scale = FirstMatrixScale(layer.begin, layer.end);
                const float expected = c.preScale * model.scale;
                MWPD_ASSERT(std::fabs(scale - expected) <= expected * 0.001f,
                            "(m) %s: %s loads its first matrix at scale %f, want %f (the draw's %gx times the "
                            "model's own %g, as MM's get-item scene and shelves scale it)\n",
                            c.name, layer.name, (double)scale, (double)expected, (double)c.preScale,
                            (double)model.scale);
            }
            printf("[TEST] %s: (m) %s hosting an OoT item draws that item's model at %gx\n", kDrawRow, c.name,
                   (double)(c.preScale * model.scale));
        }
    }
    MM_ForeignModel_TestSetEmitUnresolved(0);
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
