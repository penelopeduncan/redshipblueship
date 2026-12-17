/**
 * @file ForeignModelHostOoT.cpp
 * @brief OoT as the HOST of a foreign model: an MM item's model drawn in OoT,
 *        re-expressed from MM's descriptor with OoT's own primitives (#800 S1,
 *        on #577 M2's registry).
 *
 * The first OoT consumer is the plain shop shelf (#800 pass 1): an OoT shop slot
 * that hosts an MM item draws that item's model on the shelf (z_en_girla.c,
 * OoT_EnGirlA_Draw). The twin of MM's host side (ForeignModelSingleExe.cpp,
 * #577 M3) and written to be reused by OoT's get-item cutscene (#577 M4).
 *
 * WHAT IS DRAWN (HostModelForItem, the one answer both consumers draw). A
 * DESCRIPTOR whose every display-list path a mounted archive holds
 * (foreign_model.h, THREE ANSWERS: the answer says nothing about mounts, the
 * consumer checks). MM's archives are added the first time MM is entered in
 * this process (rsbs/src/main.cpp, Combo_EnsureGameArchivesLoaded), and
 * redship-oot.o2r carries the MM content #577 M6 curates for OoT; an MM model
 * none of them holds answers "no model" here. A HOST_NATIVE answer (a colliding
 * MM model OoT's host-native table maps to OoT's own draw row, #577 M7) draws
 * that row, re-expressed by path from OoT's own recipe for it
 * (OoT_ComboModel_DrawRowModel; #832), under the same mount check. In every
 * "no model" case the caller keeps its stand-in.
 *
 * HOW. Each layer, in the order both games' z_draw.c emit it: the setup list
 * (the ORIGIN's own, which the descriptor carries: the two tables differ, #1171),
 * the layer's scrolling segments, its segment colour lists (#964), its colours
 * (and the grayscale tint), the matrix, the plain parts, then the camera-facing
 * parts under their offset and the billboard rotation. A part that names a
 * joint (#964: MM's stray fairy, a posed skeleton) draws under that joint's
 * matrix instead, posed from the matrix its group would draw under, with the
 * joint array bound to the joint segment first. The descriptor's own scale and
 * rotation go on top of the caller's matrix. Every display list is named by its "__OTR__" path, which
 * OoT's gSPDisplayList resolves through the shared resource manager (GbiWrap.cpp).
 *
 * WHAT IT NEVER DOES: call an MM draw function, or read MM's live state.
 */
#ifdef RSBS_SINGLE_EXECUTABLE

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <ship/Context.h>
#include <ship/resource/ResourceManager.h>
#include <ship/resource/archive/ArchiveManager.h>

#include "soh/OTRGlobals.h"
#include "soh/ResourceManagerHelpers.h"
#include "soh/frame_interpolation.h"
#include "soh/Enhancements/custom-message/CustomMessageTypes.h" // TEXT_RANDOMIZER_CUSTOM_ITEM
#include "soh/Enhancements/randomizer/randomizerTypes.h"        // MOD_RANDOMIZER, RG_BLUE_RUPEE
#include "soh/Enhancements/randomizer/draw.h"                   // Randomizer_DrawRocsFeather (the M13 refusal)
#include "soh/Enhancements/randomizer/static_data.h"            // RetrieveItem (the chest-game prize bridge)
#include "soh/ObjectExtension/ObjectExtension.h"                // the world pickups' host record (#1600)
#include "ForeignModelHostOoT.h"
#include "game.h"            // src/common: GAME_MM
#include "warp_song_items.h" // src/common: Combo_ForeignGameTag, one tag after the name (#1169 XW11)

extern "C" {
#include <z64.h>
#include "macros.h"
#include "functions.h"
#include "variables.h"
#include "src/overlays/actors/ovl_Item_Etcetera/z_item_etcetera.h" // the chest-game prize bridge
// sys_matrix.c's stack (no header declares it): the test bridge below gives the
// draw a private stack and puts these back.
extern MtxF* OoT_sMatrixStack;
extern MtxF* OoT_sCurrentMatrix;
// OTRGlobals.cpp; OTRGlobals.h declares it for C translation units only.
GetItemEntry GetItemMystery();
// z_skelanime.c (no header declares it).
void OoT_SkelAnime_GetFrameData(AnimationHeader* animation, s32 frame, s32 limbCount, Vec3s* frameTable);
}

#include "context.h"          // src/common — GameId
#include "foreign_items.h"    // src/common — Combo_GetForeignPlacementForOoTCheck
#include "foreign_masks.h"    // src/common — Combo_ForeignMask_Info
#include "foreign_model.h"    // src/common — the registry
#include "shared_resources.h" // src/common — Combo_SharedFamilyMemberId

// ForeignModelOoT.cpp: OoT's own draw row for a HOST_NATIVE answer, as a
// descriptor of the lists OoT's own recipe draws for it.
extern "C" int OoT_ComboModel_DrawRowModel(int drawId, ComboModel* out);
// ForeignItemsSingleExe.cpp (#800, #577 M5): the world pickups' host record (#1600).
extern "C" int OoT_Rando_Foreign_HostsForeign(uint16_t rc);
extern "C" int OoT_Rando_Foreign_ChestCategory(uint16_t rc, int coverCategory);

namespace {

constexpr uint8_t kHostOpa = (uint8_t)COMBO_MODEL_LAYER_OPA;
constexpr uint8_t kHostXlu = (uint8_t)COMBO_MODEL_LAYER_XLU;

// TEST ONLY: -1 = ask the archive manager; 0 / 1 = answer that.
int sHostMountOverride = -1;
// TEST ONLY: separate mount override for animations (-1 = ask the archive
// manager, never sHostMountOverride), so M17/M12 forcing sHostMountOverride = 1
// never load animations (#1165).
int sHostAnimMountOverride = -1;
// TEST ONLY: synthetic SkelAnime frame-table override, replacing animation load
// when an animation is mounted (#1165).
const int16_t (*sHostAnimTableOverride)[3] = nullptr;
int sHostAnimTableCount = 0;
// TEST ONLY: emit each part's path as the display-list pointer without loading
// it, so a ROM-free row can read the emitted lists back.
bool sHostEmitUnresolved = false;

bool HostPathInArchives(const char* path) {
    static const char kOtr[] = "__OTR__";
    if (path == nullptr || std::strncmp(path, kOtr, sizeof(kOtr) - 1) != 0) {
        return false;
    }
    auto ctx = Ship::Context::GetInstance();
    if (ctx == nullptr || ctx->GetResourceManager() == nullptr) {
        return false;
    }
    auto archives = ctx->GetResourceManager()->GetArchiveManager();
    return archives != nullptr && archives->HasFile(std::string(path + sizeof(kOtr) - 1));
}

bool HostPathMounted(const char* dl) {
    if (sHostMountOverride >= 0) {
        return sHostMountOverride == 1;
    }
    return HostPathInArchives(dl);
}

bool HostAnimMounted(const char* anim) {
    if (sHostAnimMountOverride >= 0) {
        return sHostAnimMountOverride == 1;
    }
    return HostPathInArchives(anim);
}

bool HostModelMounted(const ComboModel& model) {
    for (uint8_t i = 0; i < model.partCount; i++) {
        if (!HostPathMounted(model.parts[i].dl)) {
            return false;
        }
    }
    return model.partCount > 0;
}

int OoTMaskDrawId(uint8_t foreignMaskId) {
    switch (foreignMaskId) {
        case COMBO_FOREIGN_MASK_OOT_GERUDO:
            return GID_MASK_GERUDO;
        case COMBO_FOREIGN_MASK_OOT_SKULL:
            return GID_MASK_SKULL;
        case COMBO_FOREIGN_MASK_OOT_SPOOKY:
            return GID_MASK_SPOOKY;
        default:
            return -1;
    }
}

bool HostModelForMMOoTMask(const SharedItem& item, ComboModel* model) {
    if (item.originGame != (uint8_t)GAME_MM) {
        return false;
    }
    for (uint8_t mask = COMBO_FOREIGN_MASK_OOT_GERUDO; mask <= COMBO_FOREIGN_MASK_OOT_SPOOKY; mask++) {
        const ComboForeignMaskInfo* info = Combo_ForeignMask_Info(mask);
        uint16_t mmId = 0;
        if (info != nullptr && Combo_SharedFamilyMemberId(GAME_MM, info->sharedRuleBit, &mmId) && mmId == item.id) {
            const int drawId = OoTMaskDrawId(mask);
            return drawId >= 0 && OoT_ComboModel_DrawRowModel(drawId, model) == 1;
        }
    }
    return false;
}

/** The model OoT draws, as the host, for MM item `item`: MM's DESCRIPTOR, or for
 *  a colliding MM model OoT's host-native table maps (#577 M7), OoT's OWN row as
 *  OoT's own recipe draws it (#832), or OoT's own mask row for MM's copy of an
 *  OoT mask (#1568); either way only when a mounted archive holds every path.
 *  0 and a zeroed *out otherwise (the caller's stand-in). */
bool HostModelForItem(const SharedItem& item, ComboModel* out) {
    Combo_ModelInit(out);
    ComboModelAnswer answer;
    ComboModel model;
    if (HostModelForMMOoTMask(item, &model)) {
        if (!HostModelMounted(model)) {
            return false;
        }
        *out = model;
        return true;
    }
    const uint8_t kind = Combo_GetForeignItemModel((uint8_t)GAME_OOT, item, &answer);
    if (kind == COMBO_MODEL_ANSWER_DESCRIPTOR) {
        model = answer.model;
    } else if (kind == COMBO_MODEL_ANSWER_HOST_NATIVE) {
        if (OoT_ComboModel_DrawRowModel((int)answer.hostKey, &model) != 1) {
            return false;
        }
    } else {
        return false;
    }
    if (!HostModelMounted(model)) {
        return false;
    }
    *out = model;
    return true;
}

void HostEmitPart(Gfx* pkt, const char* dl) {
    Gfx* list = reinterpret_cast<Gfx*>(const_cast<char*>(dl));
    if (sHostEmitUnresolved) {
        __gSPDisplayList(pkt, list);
    } else {
        gSPDisplayList(pkt, list);
    }
}

} // namespace

// At global scope, not in the anonymous namespace: OPEN_DISPS / CLOSE_DISPS
// re-declare the frame-interpolation calls at block scope, and inside a
// namespace that declaration would name a C++-linkage function of that
// namespace instead of the extern "C" one frame_interpolation.h declares.

/** The matrix of every joint of `parent`'s subtree into `out` (indexed by
 *  joint), each its parent's (the current matrix for a root) times
 *  Matrix_TranslateRotateZYX of its own position and rotation: SkelAnime's
 *  walk, so frame interpolation records it the same way (#964). */
static void OoTHostModel_PoseJoints(const ComboModel& model, const ComboModelJoint* posedJoints, int parent, Mtx* out) {
    for (int i = parent + 1; i < (int)model.jointCount; i++) {
        const ComboModelJoint& joint = posedJoints[i];
        if (joint.parent != parent) {
            continue;
        }
        Vec3f pos = { (f32)joint.pos[0], (f32)joint.pos[1], (f32)joint.pos[2] };
        Vec3s rot = { joint.rot[0], joint.rot[1], joint.rot[2] };
        OoT_Matrix_Push();
        OoT_Matrix_TranslateRotateZYX(&pos, &rot);
        OoT_Matrix_ToMtx(&out[i], const_cast<char*>(__FILE__), __LINE__);
        OoTHostModel_PoseJoints(model, posedJoints, i, out);
        OoT_Matrix_Pop();
    }
}

/** The layer's plain (`billboard` false) or camera-facing parts, under `base`
 *  (already loaded) or, for a part that names a joint, that joint's matrix,
 *  posed from the current matrix; the joint array is bound to the joint
 *  segment first, as a flex skeleton binds segment 0xD (#964). */
static void OoTHostModel_EmitParts(GraphicsContext* gfxCtx, const ComboModel& model, const ComboModelJoint* posedJoints,
                                   uint8_t layer, bool billboard, Mtx* base, Gfx*& disp) {
    bool jointed = false;
    for (uint8_t i = 0; i < model.partCount; i++) {
        const ComboModelPart& part = model.parts[i];
        jointed |= part.layer == layer && (part.billboard != 0) == billboard && part.joint != 0;
    }
    Mtx* joints = nullptr;
    if (jointed) {
        joints = (Mtx*)Graph_Alloc(gfxCtx, model.jointCount * sizeof(Mtx));
        OoTHostModel_PoseJoints(model, posedJoints, -1, joints);
        if (model.jointSegment != 0) {
            gSPSegment(disp++, model.jointSegment, (uintptr_t)joints);
        }
    }
    bool baseLoaded = true;
    for (uint8_t i = 0; i < model.partCount; i++) {
        const ComboModelPart& part = model.parts[i];
        if (part.layer != layer || (part.billboard != 0) != billboard) {
            continue;
        }
        if (part.joint != 0) {
            gSPMatrix(disp++, &joints[part.joint - 1], G_MTX_MODELVIEW | G_MTX_LOAD);
            baseLoaded = false;
        } else if (!baseLoaded) {
            gSPMatrix(disp++, base, G_MTX_MODELVIEW | G_MTX_LOAD);
            baseLoaded = true;
        }
        HostEmitPart(disp++, part.dl);
    }
}

/** One layer of the descriptor (see the file header for the order). */
static void OoTHostModel_DrawLayer(PlayState* play, const ComboModel& model, const ComboModelJoint* posedJoints,
                                   uint8_t layer) {
    const uint8_t setup = layer == kHostOpa ? model.opaSetupDl : model.xluSetupDl;
    const void* setupList = layer == kHostOpa ? model.opaSetupList : model.xluSetupList;
    if (setup == 0 || setupList == nullptr) {
        return; // no part on this layer (Combo_ModelIsWellFormed)
    }
    GraphicsContext* gfxCtx = play->state.gfxCtx;
    const s32 frames = (s32)play->state.frames;
    const ComboModelColor& color = layer == kHostOpa ? model.opaColor : model.xluColor;

    OPEN_DISPS(gfxCtx);
    Gfx*& disp = layer == kHostOpa ? POLY_OPA_DISP : POLY_XLU_DISP;

    // The ORIGIN's setup list, never OoT's own entry at the same index: the two
    // tables differ (OoT's 26 is 1-cycle, MM's 2-cycle; #1171).
    __gSPDisplayList(disp++, reinterpret_cast<Gfx*>(const_cast<void*>(setupList)));
    for (const ComboModelScroll& s : model.scrolls) {
        if (s.segment == 0 || s.layer != layer) {
            continue;
        }
        Gfx* tex = s.twoTiles ? OoT_Gfx_TwoTexScroll(gfxCtx, G_TX_RENDERTILE, (u32)(s.x1 + s.x1PerFrame * frames),
                                                     (u32)(s.y1 + s.y1PerFrame * frames), s.w1, s.h1, 1,
                                                     (u32)(s.x2 + s.x2PerFrame * frames),
                                                     (u32)(s.y2 + s.y2PerFrame * frames), s.w2, s.h2)
                              : OoT_Gfx_TexScroll(gfxCtx, (u32)(s.x1 + s.x1PerFrame * frames),
                                                  (u32)(s.y1 + s.y1PerFrame * frames), s.w1, s.h1);
        gSPSegment(disp++, s.segment, (uintptr_t)tex);
    }
    // #964: a colour track frozen at one frame, the list MM's
    // AnimatedMat_SetColor binds (the parts jump into the segment).
    for (const ComboModelSegmentColor& c : model.segmentColors) {
        if (c.segment == 0 || c.layer != layer) {
            continue;
        }
        Gfx* list = (Gfx*)Graph_Alloc(gfxCtx, 3 * sizeof(Gfx));
        Gfx* g = list;
        gDPSetPrimColor(g++, 0, c.primLodFrac, c.prim[0], c.prim[1], c.prim[2], c.prim[3]);
        gDPSetEnvColor(g++, c.env[0], c.env[1], c.env[2], c.env[3]);
        gSPEndDisplayList(g++);
        gSPSegment(disp++, c.segment, (uintptr_t)list);
    }
    if (color.set) {
        gDPSetPrimColor(disp++, 0, color.primLodFrac, color.prim[0], color.prim[1], color.prim[2], 255);
        gDPSetEnvColor(disp++, color.env[0], color.env[1], color.env[2], 255);
    }
    if (model.grayscale) {
        gDPSetGrayscaleColor(disp++, model.grayscaleRgb[0], model.grayscaleRgb[1], model.grayscaleRgb[2], 255);
        gSPGrayscale(disp++, true);
    }

    Mtx* base = MATRIX_NEWMTX(gfxCtx);
    gSPMatrix(disp++, base, G_MTX_MODELVIEW | G_MTX_LOAD);
    OoTHostModel_EmitParts(gfxCtx, model, posedJoints, layer, false, base, disp);
    bool anyBillboard = false;
    for (uint8_t i = 0; i < model.partCount; i++) {
        anyBillboard |= model.parts[i].layer == layer && model.parts[i].billboard != 0;
    }
    if (anyBillboard) {
        OoT_Matrix_Push();
        OoT_Matrix_Translate(model.billboardOffset[0], model.billboardOffset[1], model.billboardOffset[2],
                             MTXMODE_APPLY);
        OoT_Matrix_ReplaceRotation(&play->billboardMtxF);
        Mtx* facing = MATRIX_NEWMTX(gfxCtx);
        gSPMatrix(disp++, facing, G_MTX_MODELVIEW | G_MTX_LOAD);
        OoTHostModel_EmitParts(gfxCtx, model, posedJoints, layer, true, facing, disp);
        OoT_Matrix_Pop();
    }
    if (model.grayscale) {
        gSPGrayscale(disp++, false);
    }

    CLOSE_DISPS(gfxCtx);
}

/** Pose `model.joints` for `play->state.frames` when `model.animation` is set
 *  and mounted, into `scratch` (without mutating `model` or `sShowOnly`); else
 *  return the still `model.joints` fallback (#1165). */
static const ComboModelJoint* OoTHostModel_PoseForFrame(const PlayState* play, const ComboModel& model,
                                                        ComboModelJoint* scratch) {
    if (model.animation == nullptr || model.jointCount == 0 || !HostAnimMounted(model.animation)) {
        return model.joints;
    }
    if (sHostAnimTableOverride != nullptr) {
        Combo_ModelPoseFromFrameTable(&model, sHostAnimTableOverride, sHostAnimTableCount, scratch);
        return scratch;
    }
    AnimationHeaderCommon* anim = ResourceMgr_LoadAnimByName(model.animation);
    if (anim == nullptr) {
        return model.joints;
    }
    const int16_t length = OoT_Animation_GetLength(anim);
    const int frame = Combo_ModelAnimFrame((uint32_t)play->state.frames, length);
    Vec3s table[COMBO_MODEL_MAX_JOINTS + 1] = {};
    OoT_SkelAnime_GetFrameData(reinterpret_cast<AnimationHeader*>(anim), frame, (s32)model.jointCount + 1, table);
    int16_t rawTable[COMBO_MODEL_MAX_JOINTS + 1][3] = {};
    for (int i = 0; i < (int)model.jointCount + 1 && i < COMBO_MODEL_MAX_JOINTS + 1; i++) {
        rawTable[i][0] = table[i].x;
        rawTable[i][1] = table[i].y;
        rawTable[i][2] = table[i].z;
    }
    Combo_ModelPoseFromFrameTable(&model, rawTable, (int)model.jointCount + 1, scratch);
    return scratch;
}

/** The descriptor under the current matrix: its own scale, then its rotation
 *  (foreign_model.h), then both layers. */
static void OoTHostModel_Draw(PlayState* play, const ComboModel& model) {
    ComboModelJoint posedScratch[COMBO_MODEL_MAX_JOINTS];
    const ComboModelJoint* posedJoints = OoTHostModel_PoseForFrame(play, model, posedScratch);
    OoT_Matrix_Push();
    if (model.scale != 1.0f) {
        OoT_Matrix_Scale(model.scale, model.scale, model.scale, MTXMODE_APPLY);
    }
    if (model.rotation[0] != 0 || model.rotation[1] != 0 || model.rotation[2] != 0) {
        OoT_Matrix_RotateZYX(model.rotation[0], model.rotation[1], model.rotation[2], MTXMODE_APPLY);
    }
    OoTHostModel_DrawLayer(play, model, posedJoints, kHostOpa);
    OoTHostModel_DrawLayer(play, model, posedJoints, kHostXlu);
    OoT_Matrix_Pop();
}

/**
 * The drawable model of the MM item OoT check `rc` hosts: 1 and *out when the
 * check hosts an MM item (the placement table, and behind it the crossing store)
 * that HostModelForItem can draw (MM's DESCRIPTOR, or OoT's own row for a
 * HOST_NATIVE answer, every path mounted); 0 and a zeroed *out otherwise (the
 * caller's stand-in).
 */
extern "C" int OoT_ForeignModel_ModelForOoTCheck(uint16_t rc, ComboModel* out) {
    ComboModel scratch;
    ComboModel* model = out != nullptr ? out : &scratch;
    Combo_ModelInit(model);
    if (rc == 0) {
        return 0;
    }
    const SharedItem* item = Combo_GetForeignPlacementForOoTCheck(rc);
    // #1481: as the item it will be (a Progressive Time as its next half-day);
    // the check is not collected yet, so its own crossing is not in the array.
    return item != nullptr && HostModelForItem(Combo_PresentForeignItem(*item, false), model) ? 1 : 0;
}

/**
 * Draw the MM model OoT check `rc` hosts under the current matrix: 1 when it was
 * drawn, 0 when there is none to draw (OoT_ForeignModel_ModelForOoTCheck) and
 * the caller keeps its stand-in. Called by the shop shelf (OoT_EnGirlA_Draw).
 */
extern "C" int OoT_ForeignModel_DrawForOoTCheck(PlayState* play, uint16_t rc) {
    ComboModel model;
    if (play == nullptr || OoT_ForeignModel_ModelForOoTCheck(rc, &model) != 1) {
        return 0;
    }
    OoTHostModel_Draw(play, model);
    return 1;
}

/**
 * #979: draw MM item `item`'s model under the current matrix, as the shelf does
 * for a check (HostModelForItem: MM's descriptor or OoT's own row, every path
 * mounted): 1 when drawn, 0 when there is none and the caller keeps its stand-in.
 * The Blast Mask OoT gains under the Blast Mask (OoT) rule is shown as Majora's
 * Mask's own Blast Mask (BlastMaskOoT.cpp, Randomizer_DrawBlastMask).
 */
extern "C" int OoT_ForeignModel_DrawForeignItem(PlayState* play, uint8_t originGame, uint16_t id) {
    SharedItem item;
    item.originGame = originGame;
    item.flags = 0;
    item.id = id;
    ComboModel model;
    if (play == nullptr || !HostModelForItem(item, &model)) {
        return 0;
    }
    OoTHostModel_Draw(play, model);
    return 1;
}

// ============================================================================
// #1600 STEP 7: A WORLD PICKUP HOSTING AN MM ITEM
// ============================================================================
//
// A world pickup (a pot, a crate, grass, a tree, a rock, an icicle, red ice, a
// wonder spot, a hive, a freestanding item, a collectible heart or key, a boss
// heart, a token, a fairy, an overworld fish) draws, and "Chest Size & Texture
// Matches Contents" dresses its container, from the entry the OoT table holds at
// its check. A check hosting an MM item holds OoT's junk cover there
// (kOoTForeignJunkCover, a blue rupee), so both would show junk. They show the
// MM item instead, as the shelf does: its model (hook_handlers.cpp,
// OoT_DrawForeignWorldItem) and its class (OoT_WorldPickup_CsmcCategory).
//
// THE HOST RECORD. Whether a check hosts an MM item is a scan of the placement
// table and the crossing store (Combo_GetForeignPlacementForOoTCheck), and these
// draws run every frame for every pot and blade of grass. So it is asked once,
// when the actor learns its check (its OnActorInit, or the spawn of the dropped
// item), and only a host gets a record, which also holds the class it is
// dressed by. A native pickup carries none: its draw finds nothing and goes on
// exactly as before. A placement is fixed for the file, and the record goes
// with the actor (ObjectExtension_Free in Actor_Delete, ClearAll on a
// departure).

namespace {

struct OoTForeignWorldHost {
    uint16_t rc = 0;
    int category = (int)ITEM_CATEGORY_MAJOR;
};
ObjectExtension::Register<OoTForeignWorldHost> sForeignWorldHostRegister;

/** The MM item's class on OoT's world containers: the pot, crate and grass sets
 *  have no fairy and no mask texture, so the two single-exe classes rank as the
 *  particles rank them (particle_cmc.cpp): a mask is major, a stray fairy lesser. */
int WorldPickupCategory(int category) {
    if (category == (int)ITEM_CATEGORY_MM_MASK) {
        return (int)ITEM_CATEGORY_MAJOR;
    }
    if (category == (int)ITEM_CATEGORY_MM_STRAY_FAIRY) {
        return (int)ITEM_CATEGORY_LESSER;
    }
    return category;
}

} // namespace

/** Record whether `actor`, the pickup of OoT check `rc`, hosts an MM item. */
extern "C" void OoT_WorldPickup_NoteHost(const void* actor, uint16_t rc) {
    if (actor == nullptr) {
        return;
    }
    if (rc == 0 || OoT_Rando_Foreign_HostsForeign(rc) == 0) {
        ObjectExtension::GetInstance().Remove<OoTForeignWorldHost>(actor);
        return;
    }
    OoTForeignWorldHost host;
    host.rc = rc;
    host.category = WorldPickupCategory(OoT_Rando_Foreign_ChestCategory(rc, (int)ITEM_CATEGORY_MAJOR));
    ObjectExtension::GetInstance().Set<OoTForeignWorldHost>(actor, std::move(host));
}

/** A dropped item's check (the dummy item00 a pot, crate, grass and the rest
 *  spawn): EnItem00's own randoCheck field, and the host record. */
extern "C" void OoT_WorldPickup_ArmDrop(EnItem00* item00, uint16_t rc) {
    if (item00 == nullptr) {
        return;
    }
    item00->randoCheck = (RandomizerCheck)rc;
    OoT_WorldPickup_NoteHost(&item00->actor, rc);
}

/** The OoT check whose MM item `actor` shows; 0 for a native pickup. */
extern "C" uint16_t OoT_WorldPickup_ForeignCheck(const void* actor) {
    const OoTForeignWorldHost* host = ObjectExtension::GetInstance().Get<OoTForeignWorldHost>(actor);
    return host != nullptr ? host->rc : 0;
}

/** The class a world container `actor` is dressed by, given the class of the
 *  entry the OoT table holds at its check (`category`, after
 *  Randomizer_AdjustItemCategory): the MM item's class for a host, as a chest
 *  hosting one is dressed (z_en_box.c), and `category` itself otherwise. */
extern "C" int OoT_WorldPickup_CsmcCategory(const void* actor, int category) {
    const OoTForeignWorldHost* host = ObjectExtension::GetInstance().Get<OoTForeignWorldHost>(actor);
    return host != nullptr ? host->category : category;
}

// ============================================================================
// #577 M4: OoT'S GET-ITEM CUTSCENE SHOWS THE MM ITEM AND GIVES NOTHING
// ============================================================================
//
// THE COUPLING. OoT's get-item cutscene grants on its first frame what it holds
// up: func_8084DFF4 (z_player.c) calls OoT_Item_Give or Randomizer_Item_Give on
// the very entry it shows. An MM item on an OoT check is MM's to give: the
// RC-queue drain records its crossing (OoT_Rando_Foreign_RecordPickup) and MM
// redeems it on the next arrival in Termina. So until now the drain skipped the
// cutscene and showed a toast (hook_handlers.cpp).
//
// THE DISPLAY-WITHOUT-GRANT PATH: one entry, built once, taken once.
//   1. BUILD (the drain, after the crossing is recorded): a GetItemEntry whose
//      drawFunc is ShowOnlyDraw, armed for one take. It carries a valid object
//      (the get-item DMA still reads OoT_gObjectTable[objectId]), a draw id so
//      the cutscene draws at all, the custom-item text id, the MAJOR category
//      (so "skip junk get-item animations" does not drop it as a collectible)
//      and MOD_RANDOMIZER (so the cutscene plays the item fanfare). Its item id
//      is OoT's foreign junk cover, the item the OoT table holds at every
//      crossing host (ComboLogicEngineOoT.cpp, kOoTForeignJunkCover): it never
//      reaches a give, and if a future give point forgot to ask (2), it would
//      give nothing of the MM item's identity.
//   2. TAKE (the give point, func_8084DFF4): asked before every give. Only the
//      armed entry, recognised by its draw function and its item ids, answers 1;
//      the give is then skipped, the arm is spent, and the drain's queue slot is
//      released (Randomizer_ReleaseQueuedShowOnly), which is what the
//      item-receive hook does for an entry that IS given. Every other entry,
//      custom-drawn or not, answers 0 and is given as before.
//   3. DRAW (the cutscene, OoT_Player_DrawGetItemImpl calls the entry's
//      drawFunc under its own 0.2-scale matrix): what the shelf draws too
//      (HostModelForItem): the MM model (a mounted DESCRIPTOR), or for a
//      colliding MM model OoT's host-native table maps (#577 M7), OoT's OWN row
//      for it, re-expressed by path the same way. Neither: the mystery item,
//      the stand-in the shelf uses too.
//   4. TEXT (Messages/ItemMessages.cpp): "You found <article><name> (MM)!" from
//      MM's describer, the name the toast used, marked with its game (#865).
//
// ONE ARMED ENTRY AT A TIME is all the drain can produce: it builds only when
// its queue slot is free and the player is in no item cutscene, and the slot is
// released only by the take.

// hook_handlers.cpp: release the RC queue's slot held by show-only check `rc`.
void Randomizer_ReleaseQueuedShowOnly(uint16_t rc);

static void ShowOnlyDraw(PlayState* play, GetItemEntry* entry);

namespace {

struct ShowOnlyState {
    bool armed = false;    // built, not yet taken
    uint16_t rc = 0;       // the OoT check it was built for
    SharedItem item = {};  // the MM item it shows
    bool hasModel = false; // false: the mystery stand-in
    ComboModel model = {};
    GetItemEntry entry = {};
};
ShowOnlyState sShowOnly;

bool IsShowOnlyEntry(const GetItemEntry* entry) {
    return entry != nullptr && entry->drawFunc == ShowOnlyDraw && entry->modIndex == sShowOnly.entry.modIndex &&
           entry->itemId == sShowOnly.entry.itemId && entry->getItemId == sShowOnly.entry.getItemId;
}

} // namespace

/** The cutscene's draw (see the section header, 3). */
static void ShowOnlyDraw(PlayState* play, GetItemEntry* entry) {
    (void)entry;
    if (play == nullptr) {
        return;
    }
    if (sShowOnly.hasModel) {
        OoTHostModel_Draw(play, sShowOnly.model);
        return;
    }
    GetItemEntry_Draw(play, GetItemMystery());
}

extern "C" int OoT_Rando_Foreign_BuildShowOnlyGetItem(uint16_t rc, GetItemEntry* out) {
    const SharedItem* item = rc != 0 ? Combo_GetForeignPlacementForOoTCheck(rc) : nullptr;
    if (item == nullptr || out == nullptr) {
        return 0;
    }
    GetItemEntry entry = GET_ITEM(RG_BLUE_RUPEE, OBJECT_GI_RUPY, GID_RUPEE_BLUE, TEXT_RANDOMIZER_CUSTOM_ITEM, 0x80,
                                  CHEST_ANIM_LONG, ITEM_CATEGORY_MAJOR, MOD_RANDOMIZER, RG_BLUE_RUPEE);
    entry.drawFunc = ShowOnlyDraw;
    sShowOnly.armed = true;
    sShowOnly.rc = rc;
    // #1481: the item as it will be granted (a Progressive Time as its half-day),
    // so the model and the text (OoT_Rando_Foreign_ShowOnlyItemText) agree. The
    // drain recorded this crossing before it queued the entry.
    sShowOnly.item = Combo_PresentForeignItem(*item, true);
    sShowOnly.hasModel = HostModelForItem(sShowOnly.item, &sShowOnly.model);
    sShowOnly.entry = entry;
    *out = entry;
    return 1;
}

extern "C" int OoT_Rando_Foreign_TakeShowOnlyGetItem(const GetItemEntry* entry) {
    if (!sShowOnly.armed || !IsShowOnlyEntry(entry)) {
        return 0;
    }
    sShowOnly.armed = false;
    Randomizer_ReleaseQueuedShowOnly(sShowOnly.rc);
    const char* name = Combo_GetForeignItemName(sShowOnly.item);
    std::fprintf(stderr, "[OoT] get-item cutscene shows the MM item %s from check %u and gives nothing (#577 M4)\n",
                 name != nullptr ? name : "?", (unsigned)sShowOnly.rc);
    std::fflush(stderr);
    return 1;
}

extern "C" int OoT_Rando_Foreign_IsShowOnlyGetItem(const GetItemEntry* entry) {
    return IsShowOnlyEntry(entry) ? 1 : 0;
}

extern "C" int OoT_Rando_Foreign_ShowOnlyItemText(const GetItemEntry* entry, const char** article, const char** name) {
    if (!IsShowOnlyEntry(entry)) {
        return 0;
    }
    const char* a = Combo_GetForeignItemArticle(sShowOnly.item);
    const char* n = Combo_GetForeignItemName(sShowOnly.item);
    // #1560: a shared song or mask whose own name carries its game's tag is named without it.
    const char* shared =
        n != nullptr ? Combo_SharedItemDisplayName(sShowOnly.item.originGame, sShowOnly.item.id) : nullptr;
    if (shared != nullptr) {
        n = shared;
    }
    if (article != nullptr) {
        *article = a != nullptr ? a : "";
    }
    if (name != nullptr) {
        *name = n != nullptr ? n : "a Majora's Mask item";
    }
    return 1;
}

extern "C" const char* OoT_Rando_Foreign_ShowOnlyItemTag(const GetItemEntry* entry) {
    if (!IsShowOnlyEntry(entry)) {
        return "";
    }
    return Combo_ForeignItemTag(sShowOnly.item.originGame, sShowOnly.item.id, Combo_GetForeignItemName(sShowOnly.item));
}

// ---- TEST BRIDGES (ForeignModel row M12, src/common/tests/test_foreign_model.c)

/** M23 (#1481): the model the last built show-only entry draws: 1 and *out, or 0
 *  (and *out untouched) when it draws the mystery stand-in. */
extern "C" int OoT_ForeignModel_TestShowOnlyModel(ComboModel* out) {
    if (!sShowOnly.hasModel) {
        return 0;
    }
    if (out != nullptr) {
        *out = sShowOnly.model;
    }
    return 1;
}

extern "C" int OoT_ForeignModel_TestHostModelFor(uint8_t originGame, uint16_t id, ComboModel* out) {
    SharedItem item;
    item.originGame = originGame;
    item.flags = 0;
    item.id = id;
    ComboModel scratch;
    ComboModel* model = out != nullptr ? out : &scratch;
    return HostModelForItem(item, model) ? 1 : 0;
}

extern "C" int OoT_ForeignModel_TestForeignMaskDrawId(uint8_t foreignMaskId) {
    return OoTMaskDrawId(foreignMaskId);
}

extern "C" void OoT_ForeignModel_TestSetMountOverride(int value) {
    sHostMountOverride = value;
}

/** HostPathMounted with the override cleared: the PRODUCTION branch. */
extern "C" int OoT_ForeignModel_TestPathMountedReal(const char* dl) {
    const int saved = sHostMountOverride;
    sHostMountOverride = -1;
    const bool mounted = HostPathMounted(dl);
    sHostMountOverride = saved;
    return mounted ? 1 : 0;
}

extern "C" void OoT_ForeignModel_TestSetAnimMountOverride(int value) {
    sHostAnimMountOverride = value;
}

extern "C" void OoT_ForeignModel_TestSetAnimFrameTable(const int16_t (*table)[3], int count) {
    sHostAnimTableOverride = table;
    sHostAnimTableCount = count;
}

/** HostAnimMounted with the anim override cleared (independent of
 *  sHostMountOverride). */
extern "C" int OoT_ForeignModel_TestAnimMountedReal(const char* anim) {
    const int saved = sHostAnimMountOverride;
    sHostAnimMountOverride = -1;
    const bool mounted = HostAnimMounted(anim);
    sHostAnimMountOverride = saved;
    return mounted ? 1 : 0;
}

namespace {

/** A PlayState with a real GraphicsContext (three arenas) and a real matrix
 *  stack, so OoT's own draw primitives run unmodified; everything it replaces
 *  is restored on destruction. */
struct OoTFakeDrawPlay {
    PlayState* play = nullptr;
    GraphicsContext* gfxCtx = nullptr;
    std::vector<Gfx> opa = std::vector<Gfx>(4096);
    std::vector<Gfx> xlu = std::vector<Gfx>(1024);
    std::vector<Gfx> overlay = std::vector<Gfx>(64);
    MtxF stack[20];
    MtxF* savedStack = nullptr;
    MtxF* savedCurrent = nullptr;
    // Graph_Alloc reads HREG(59) through gGameInfo, which only OoT's own boot
    // allocates; a ROM-free row gets a zeroed one for the draw's duration.
    GameInfo* savedGameInfo = nullptr;
    GameInfo* ownGameInfo = nullptr;

    static void InitArena(TwoHeadGfxArena* arena, std::vector<Gfx>& buf) {
        arena->size = buf.size() * sizeof(Gfx);
        arena->bufp = buf.data();
        arena->p = buf.data();
        arena->d = buf.data() + buf.size();
    }
    static void Identity(MtxF* m) {
        std::memset(m, 0, sizeof(*m));
        for (int i = 0; i < 4; i++) {
            m->mf[i][i] = 1.0f;
        }
    }

    OoTFakeDrawPlay() {
        play = (PlayState*)std::calloc(1, sizeof(PlayState));
        gfxCtx = (GraphicsContext*)std::calloc(1, sizeof(GraphicsContext));
        InitArena(&gfxCtx->polyOpa, opa);
        InitArena(&gfxCtx->polyXlu, xlu);
        InitArena(&gfxCtx->overlay, overlay);
        play->state.gfxCtx = gfxCtx;
        play->state.frames = 7;
        Identity(&play->billboardMtxF);
        savedStack = OoT_sMatrixStack;
        savedCurrent = OoT_sCurrentMatrix;
        OoT_sMatrixStack = stack;
        OoT_sCurrentMatrix = stack;
        Identity(&stack[0]);
        savedGameInfo = gGameInfo;
        if (gGameInfo == nullptr) {
            ownGameInfo = (GameInfo*)std::calloc(1, sizeof(GameInfo));
            gGameInfo = ownGameInfo;
        }
    }
    ~OoTFakeDrawPlay() {
        gGameInfo = savedGameInfo;
        std::free(ownGameInfo);
        OoT_sMatrixStack = savedStack;
        OoT_sCurrentMatrix = savedCurrent;
        std::free(gfxCtx);
        std::free(play);
    }
};

/** The "__OTR__" display lists one layer's command list emits, in order, and
 *  whether a matrix was loaded before the first of them. */
std::vector<const char*> OoTHostReadParts(const Gfx* begin, const Gfx* end, bool* matrixFirst) {
    std::vector<const char*> parts;
    bool matrixSeen = false;
    *matrixFirst = false;
    for (const Gfx* g = begin; g < end; g++) {
        const uint32_t w0 = (uint32_t)g->words.w0;
        const uintptr_t w1 = (uintptr_t)g->words.w1;
        const uint32_t op = (w0 >> 24) & 0xFF;
        if (op == (uint32_t)(uint8_t)G_DL && w1 != 0 && std::memcmp((const void*)w1, "__OTR__", 7) == 0) {
            if (parts.empty()) {
                *matrixFirst = matrixSeen;
            }
            parts.push_back((const char*)w1);
        } else if (op == (uint32_t)(uint8_t)G_MTX) {
            matrixSeen = true;
        }
    }
    return parts;
}

} // namespace

/**
 * TEST BRIDGE (ForeignModel row M12): the shelf's REAL draw call
 * (OoT_ForeignModel_DrawForOoTCheck) for OoT check `rc` into a real OoT
 * GraphicsContext, both layers read back. `want` null: nothing drawn and no
 * model list emitted (the caller's stand-in). Returns 0 on success; prints the
 * failing observation.
 */
extern "C" int OoT_ForeignModel_TestShelfDraw(uint16_t rc, const ComboModel* want) {
    OoTFakeDrawPlay fake;
    sHostEmitUnresolved = true;
    const int drew = OoT_ForeignModel_DrawForOoTCheck(fake.play, rc);
    sHostEmitUnresolved = false;
    if (OoT_sCurrentMatrix != fake.stack) {
        std::printf("[TEST]   M12 the draw left OoT's matrix stack unbalanced\n");
        return 1;
    }
    for (uint8_t layer : { kHostOpa, kHostXlu }) {
        const Gfx* begin = layer == kHostOpa ? fake.opa.data() : fake.xlu.data();
        const Gfx* end = layer == kHostOpa ? fake.gfxCtx->polyOpa.p : fake.gfxCtx->polyXlu.p;
        bool matrixFirst = false;
        const std::vector<const char*> parts = OoTHostReadParts(begin, end, &matrixFirst);
        std::vector<const char*> expected;
        if (want != nullptr) {
            for (uint8_t i = 0; i < want->partCount; i++) {
                if (want->parts[i].layer == layer) {
                    expected.push_back(want->parts[i].dl);
                }
            }
        }
        std::printf("[TEST]   M12 %s: %zu model list(s) emitted, %zu expected%s%s\n", layer == kHostOpa ? "OPA" : "XLU",
                    parts.size(), expected.size(), parts.empty() ? "" : ", first ", parts.empty() ? "" : parts[0]);
        if (parts != expected) {
            std::printf("[TEST]   M12 the shelf draw emitted the wrong model lists on this layer\n");
            return 1;
        }
        if (!expected.empty() && !matrixFirst) {
            std::printf("[TEST]   M12 no matrix loaded before the first model list\n");
            return 1;
        }
    }
    if ((drew == 1) != (want != nullptr)) {
        std::printf("[TEST]   M12 the draw answered %d, want %d\n", drew, want != nullptr ? 1 : 0);
        return 1;
    }
    return 0;
}

/**
 * TEST BRIDGE (ForeignModel row M17, #964): the shelf's REAL draw call for OoT
 * check `rc`, every path mounted (test override), its XLU layer read back:
 * `bound[s]` 1 for each segment it binds before its first model list, the prim
 * and env colours (RGBA) the list bound to `colorSegment` sets (zero when none
 * is bound), and the translation of the matrix in force at each model list.
 * Returns the number of model lists, or -1 when the draw left OoT's matrix
 * stack unbalanced.
 */
extern "C" int OoT_ForeignModel_TestShelfXlu(uint16_t rc, uint8_t bound[16], uint8_t colorSegment, uint8_t prim[4],
                                             uint8_t env[4], float translation[][3], int maxParts) {
    OoTFakeDrawPlay fake;
    const int savedMount = sHostMountOverride;
    sHostMountOverride = 1;
    sHostEmitUnresolved = true;
    OoT_ForeignModel_DrawForOoTCheck(fake.play, rc);
    sHostEmitUnresolved = false;
    sHostMountOverride = savedMount;
    std::memset(bound, 0, 16);
    std::memset(prim, 0, 4);
    std::memset(env, 0, 4);
    if (OoT_sCurrentMatrix != fake.stack) {
        return -1;
    }
    int parts = 0;
    Mtx* current = nullptr;
    for (const Gfx* g = fake.xlu.data(); g < fake.gfxCtx->polyXlu.p; g++) {
        const uint32_t w0 = (uint32_t)g->words.w0;
        const uintptr_t w1 = (uintptr_t)g->words.w1;
        const uint32_t op = (w0 >> 24) & 0xFF;
        // F3DEX2's gMoveWd (gDma1p): the index in bits 16-23, the offset in bits 0-15.
        if (op == (uint32_t)(uint8_t)G_MOVEWORD && ((w0 >> 16) & 0xFF) == G_MW_SEGMENT) {
            const uint32_t segment = (w0 & 0xFFFF) / 4;
            if (parts == 0 && segment < 16) {
                bound[segment] = 1;
            }
            if (segment == colorSegment && w1 != 0) {
                // The bound colour list, read up to its end.
                for (const Gfx* c = (const Gfx*)w1; c < (const Gfx*)w1 + 8; c++) {
                    const uint32_t cop = ((uint32_t)c->words.w0 >> 24) & 0xFF;
                    const uint32_t rgba = (uint32_t)c->words.w1;
                    uint8_t* dst = cop == (uint32_t)(uint8_t)G_SETPRIMCOLOR  ? prim
                                   : cop == (uint32_t)(uint8_t)G_SETENVCOLOR ? env
                                                                             : nullptr;
                    if (dst != nullptr) {
                        dst[0] = (uint8_t)(rgba >> 24);
                        dst[1] = (uint8_t)(rgba >> 16);
                        dst[2] = (uint8_t)(rgba >> 8);
                        dst[3] = (uint8_t)rgba;
                    }
                    if (cop == (uint32_t)(uint8_t)G_ENDDL) {
                        break;
                    }
                }
            }
        } else if (op == (uint32_t)(uint8_t)G_MTX) {
            current = (Mtx*)w1;
        } else if (op == (uint32_t)(uint8_t)G_DL && w1 != 0 && std::memcmp((const void*)w1, "__OTR__", 7) == 0) {
            if (parts < maxParts && current != nullptr) {
                MtxF mf;
                OoT_Matrix_MtxToMtxF(current, &mf);
                translation[parts][0] = mf.xw;
                translation[parts][1] = mf.yw;
                translation[parts][2] = mf.zw;
            }
            parts++;
        }
    }
    return parts;
}

/**
 * TEST BRIDGE (ForeignModel row M24, #1165): OoT check `rc` drawn on the shelf
 * (`showOnly == 0`) or via `ShowOnlyDraw` (`showOnly != 0`), with all part DLs
 * mounted (test override) and animation following `sHostAnimMountOverride` /
 * `sHostAnimTableOverride`. Records each XLU part's translation and row-0 basis
 * vector. Returns XLU part count or -1 on failure / unbalanced matrix stack.
 */
extern "C" int OoT_ForeignModel_TestDrawXluPose(uint16_t rc, int showOnly, float translation[][3], float row0[][3],
                                                int maxParts) {
    OoTFakeDrawPlay fake;
    const int savedMount = sHostMountOverride;
    sHostMountOverride = 1;
    sHostEmitUnresolved = true;
    if (showOnly != 0) {
        GetItemEntry entry = {};
        if (OoT_Rando_Foreign_BuildShowOnlyGetItem(rc, &entry) != 1 || entry.drawFunc == nullptr) {
            sHostEmitUnresolved = false;
            sHostMountOverride = savedMount;
            return -1;
        }
        entry.drawFunc(fake.play, &entry);
    } else {
        OoT_ForeignModel_DrawForOoTCheck(fake.play, rc);
    }
    sHostEmitUnresolved = false;
    sHostMountOverride = savedMount;
    if (OoT_sCurrentMatrix != fake.stack) {
        return -1;
    }
    int parts = 0;
    Mtx* current = nullptr;
    for (const Gfx* g = fake.xlu.data(); g < fake.gfxCtx->polyXlu.p; g++) {
        const uint32_t w0 = (uint32_t)g->words.w0;
        const uintptr_t w1 = (uintptr_t)g->words.w1;
        const uint32_t op = (w0 >> 24) & 0xFF;
        if (op == (uint32_t)(uint8_t)G_MTX) {
            current = (Mtx*)w1;
        } else if (op == (uint32_t)(uint8_t)G_DL && w1 != 0 && std::memcmp((const void*)w1, "__OTR__", 7) == 0) {
            if (parts < maxParts && current != nullptr) {
                MtxF mf;
                OoT_Matrix_MtxToMtxF(current, &mf);
                if (translation != nullptr) {
                    translation[parts][0] = mf.xw;
                    translation[parts][1] = mf.yw;
                    translation[parts][2] = mf.zw;
                }
                if (row0 != nullptr) {
                    row0[parts][0] = mf.mf[0][0];
                    row0[parts][1] = mf.mf[0][1];
                    row0[parts][2] = mf.mf[0][2];
                }
            }
            parts++;
        }
    }
    return parts;
}

// ForeignModelOoT.cpp: a setup list's words, alpha dither cleared.
extern "C" int OoT_ComboModel_TestCopySetupList(const void* list, uint64_t words[][2], int max);

/**
 * TEST BRIDGE (ForeignModel row M18, #1171): `model` drawn by OoT's REAL host
 * draw (what the shelf and the get-item cutscene call) into a real OoT
 * GraphicsContext, and the setup list it emits first on `layer` read back word
 * by word (OoT_ComboModel_TestCopySetupList). The count, or -1 when the layer
 * emits no setup list or the draw left OoT's matrix stack unbalanced.
 */
extern "C" int OoT_ForeignModel_TestHostSetupList(const ComboModel* model, uint8_t layer, uint64_t words[][2],
                                                  int max) {
    if (model == nullptr) {
        return -1;
    }
    OoTFakeDrawPlay fake;
    sHostEmitUnresolved = true;
    OoTHostModel_Draw(fake.play, *model);
    sHostEmitUnresolved = false;
    if (OoT_sCurrentMatrix != fake.stack) {
        return -1;
    }
    const Gfx* begin = layer == kHostOpa ? fake.opa.data() : fake.xlu.data();
    const Gfx* end = layer == kHostOpa ? fake.gfxCtx->polyOpa.p : fake.gfxCtx->polyXlu.p;
    for (const Gfx* g = begin; g < end; g++) {
        const uint32_t op = ((uint32_t)g->words.w0 >> 24) & 0xFF;
        const uintptr_t w1 = (uintptr_t)g->words.w1;
        if (op == (uint32_t)(uint8_t)G_DL && w1 != 0) {
            // The first list the layer calls: a model part is an "__OTR__" path.
            if (std::memcmp((const void*)w1, "__OTR__", 7) == 0) {
                return -1;
            }
            return OoT_ComboModel_TestCopySetupList((const void*)w1, words, max);
        }
    }
    return -1;
}

/**
 * TEST BRIDGE (ForeignModel row M19, #1167): the shelf's REAL draw call for OoT
 * check `rc`, every path mounted (test override), read back. `xluParts` gets
 * the XLU layer's "__OTR__" lists (up to `maxParts`), `opaParts` the OPA layer's
 * count; `env` the last env colour and `gray` the last grayscale colour the XLU
 * layer sets before its first list (RGB), `envSet` / `graySet` whether it set
 * them, and `grayOn` whether grayscale is on at that list. Returns the XLU list
 * count, or -1 when the draw left OoT's matrix stack unbalanced.
 */
extern "C" int OoT_ForeignModel_TestShelfXluNote(uint16_t rc, const char** xluParts, int maxParts, int* opaParts,
                                                 int* envSet, uint8_t env[3], int* graySet, uint8_t gray[3],
                                                 int* grayOn) {
    OoTFakeDrawPlay fake;
    const int savedMount = sHostMountOverride;
    sHostMountOverride = 1;
    sHostEmitUnresolved = true;
    OoT_ForeignModel_DrawForOoTCheck(fake.play, rc);
    sHostEmitUnresolved = false;
    sHostMountOverride = savedMount;
    *envSet = 0;
    *graySet = 0;
    *grayOn = 0;
    std::memset(env, 0, 3);
    std::memset(gray, 0, 3);
    if (OoT_sCurrentMatrix != fake.stack) {
        return -1;
    }
    bool matrixFirst = false;
    *opaParts = (int)OoTHostReadParts(fake.opa.data(), fake.gfxCtx->polyOpa.p, &matrixFirst).size();
    int parts = 0;
    for (const Gfx* g = fake.xlu.data(); g < fake.gfxCtx->polyXlu.p; g++) {
        const uint32_t w0 = (uint32_t)g->words.w0;
        const uintptr_t w1 = (uintptr_t)g->words.w1;
        const uint32_t op = (w0 >> 24) & 0xFF;
        if (op == (uint32_t)(uint8_t)G_DL && w1 != 0 && std::memcmp((const void*)w1, "__OTR__", 7) == 0) {
            if (parts < maxParts) {
                xluParts[parts] = (const char*)w1;
            }
            parts++;
            continue;
        }
        if (parts != 0) {
            continue; // only what is in force at the first list
        }
        const uint32_t rgba = (uint32_t)w1;
        if (op == (uint32_t)(uint8_t)G_SETENVCOLOR) {
            *envSet = 1;
            env[0] = (uint8_t)(rgba >> 24);
            env[1] = (uint8_t)(rgba >> 16);
            env[2] = (uint8_t)(rgba >> 8);
        } else if (op == (uint32_t)(uint8_t)G_SETINTENSITY) {
            *graySet = 1;
            gray[0] = (uint8_t)(rgba >> 24);
            gray[1] = (uint8_t)(rgba >> 16);
            gray[2] = (uint8_t)(rgba >> 8);
        } else if (op == (uint32_t)(uint8_t)G_SETGRAYSCALE) {
            *grayOn = w1 != 0 ? 1 : 0;
        }
    }
    return parts;
}

// hook_handlers.cpp: the treasure chest game's prize display, seen through the
// Lens of Truth (the drawFunc the actor-init hook gives it).
void ItemEtcetera_DrawRandomizedItemThroughLens(ItemEtcetera* itemEtcetera, PlayState* play);

/**
 * TEST BRIDGE (combo-single-bag leg G, #800 pass 2): the treasure chest game's
 * prize display as EnChanger spawns it above the final chest (ACTOR_ITEM_ETCETERA,
 * params (0x0A << 8) + ITEM_ETC_HEART_PIECE_CHEST_GAME, in SCENE_TREASURE_BOX_SHOP),
 * seen through the Lens of Truth: its REAL randomized draw into a real OoT
 * GraphicsContext, holding the entry the actor-init hook gives a display whose
 * check holds OoT's junk cover (RG_BLUE_RUPEE, what every crossing host holds),
 * with every path mounted (test override). Both layers must emit exactly
 * `want`'s lists. Returns 0 on success; prints the failing observation.
 */
extern "C" int OoT_ForeignModel_TestChestGamePrizeDraw(const ComboModel* want) {
    if (want == nullptr) {
        return 1;
    }
    OoTFakeDrawPlay fake;
    fake.play->sceneNum = SCENE_TREASURE_BOX_SHOP;
    fake.play->actorCtx.lensActive = 1;
    ItemEtcetera* prize = (ItemEtcetera*)std::calloc(1, sizeof(ItemEtcetera));
    prize->actor.id = ACTOR_ITEM_ETCETERA;
    prize->actor.params = (0x0A << 8) + ITEM_ETC_HEART_PIECE_CHEST_GAME;
    prize->sohItemEntry = Rando::StaticData::RetrieveItem(RG_BLUE_RUPEE).GetGIEntry_Copy();
    const int savedMount = sHostMountOverride;
    sHostMountOverride = 1;
    sHostEmitUnresolved = true;
    ItemEtcetera_DrawRandomizedItemThroughLens(prize, fake.play);
    sHostEmitUnresolved = false;
    sHostMountOverride = savedMount;
    std::free(prize);
    if (OoT_sCurrentMatrix != fake.stack) {
        std::printf("[TEST]   chest-game prize: the draw left OoT's matrix stack unbalanced\n");
        return 1;
    }
    int result = 0;
    for (uint8_t layer : { kHostOpa, kHostXlu }) {
        const Gfx* begin = layer == kHostOpa ? fake.opa.data() : fake.xlu.data();
        const Gfx* end = layer == kHostOpa ? fake.gfxCtx->polyOpa.p : fake.gfxCtx->polyXlu.p;
        bool matrixFirst = false;
        const std::vector<const char*> parts = OoTHostReadParts(begin, end, &matrixFirst);
        std::vector<const char*> expected;
        for (uint8_t i = 0; i < want->partCount; i++) {
            if (want->parts[i].layer == layer) {
                expected.push_back(want->parts[i].dl);
            }
        }
        std::printf("[TEST]   chest-game prize %s: %zu model list(s) emitted, %zu expected%s%s\n",
                    layer == kHostOpa ? "OPA" : "XLU", parts.size(), expected.size(), parts.empty() ? "" : ", first ",
                    parts.empty() ? "" : parts[0]);
        if (parts != expected) {
            std::printf("[TEST]   chest-game prize: the Lens display emitted the wrong model lists on this layer\n");
            result = 1;
        }
    }
    return result;
}

// hook_handlers.cpp: the drain's show-only queueing and its queue slot.
extern "C" int OoT_Rando_Foreign_TestQueueShowOnly(uint16_t rc, GetItemEntry* queued);
extern "C" int OoT_Rando_Foreign_TestQueuedCheck(void);
// Messages/ItemMessages.cpp: the get-item cutscene's text for the show-only entry (#865).
extern "C" int OoT_Rando_Foreign_TestShowOnlyMessage(const GetItemEntry* entry, char* out, int cap);

/**
 * TEST BRIDGE (ForeignModel row M13, #577 M4): OoT's show-only get-item path for
 * OoT check `rc`, end to end short of a live Player.
 *   1. The DRAIN's queueing (RandomizerQueueForeignShowOnly, hook_handlers.cpp)
 *      takes the queue slot with the built entry, or, `wantEntry` 0, does not.
 *   2. The entry is one OoT's get-item cutscene shows: the show-only draw, a
 *      valid object, a draw id, the custom-item text, MOD_RANDOMIZER, MAJOR.
 *   3. The TEXT names `wantName`, and the cutscene's words are exactly "You
 *      found <article><wantName> (MM)!" (#865).
 *   4. The GIVE POINT's take refuses an ordinary custom-drawn randomizer entry
 *      (Roc's Feather's draw on the same ids) and the entry with its draw
 *      cleared, claims the entry once, releases the queue slot, and refuses it
 *      a second time.
 *   5. The entry's own draw function, into a real OoT GraphicsContext, emits
 *      exactly `want`'s lists (a matrix first); `want` null: the entry draws the
 *      mystery stand-in (not run here: it loads its resources), checked as "no
 *      model armed".
 * Returns 0 on success; prints the failing observation.
 */
extern "C" int OoT_ForeignModel_TestShowOnlyGetItem(uint16_t rc, int wantEntry, const ComboModel* want,
                                                    const char* wantName) {
    GetItemEntry entry = {};
    const int queued = OoT_Rando_Foreign_TestQueueShowOnly(rc, &entry);
    const int slot = OoT_Rando_Foreign_TestQueuedCheck();
    std::printf("[TEST]   M13 drain: show-only entry %s, queue slot holds check %d\n", queued ? "QUEUED" : "not queued",
                slot);
    if (!wantEntry) {
        if (queued != 0 || slot == (int)rc) {
            std::printf("[TEST]   M13 a check with no MM item queued a show-only entry\n");
            return 1;
        }
        return 0;
    }
    if (queued != 1 || slot != (int)rc) {
        std::printf("[TEST]   M13 the drain queued no show-only entry for an OoT check hosting an MM item (the "
                    "toast-only presentation)\n");
        return 1;
    }
    std::printf("[TEST]   M13 entry: draw %s, object %u, gi %d, text 0x%04X, mod %u, category %u, item %u/%d\n",
                entry.drawFunc == ShowOnlyDraw ? "show-only" : "OTHER", (unsigned)entry.objectId, (int)entry.gi,
                (unsigned)entry.textId, (unsigned)entry.modIndex, (unsigned)entry.getItemCategory,
                (unsigned)entry.itemId, (int)entry.getItemId);
    if (entry.drawFunc != ShowOnlyDraw || entry.objectId == OBJECT_INVALID || entry.objectId >= OBJECT_ID_MAX ||
        entry.gi == 0 || !entry.collectable || entry.textId != TEXT_RANDOMIZER_CUSTOM_ITEM ||
        entry.modIndex != MOD_RANDOMIZER || entry.getItemCategory != ITEM_CATEGORY_MAJOR || entry.getItemId <= 0 ||
        entry.getItemId >= RG_MAX) {
        std::printf("[TEST]   M13 the entry is not one OoT's get-item cutscene shows as a major item\n");
        return 1;
    }

    const char* article = nullptr;
    const char* name = nullptr;
    if (OoT_Rando_Foreign_ShowOnlyItemText(&entry, &article, &name) != 1 || name == nullptr ||
        std::strcmp(name, wantName) != 0) {
        std::printf("[TEST]   M13 the textbox names \"%s\", want \"%s\"\n", name != nullptr ? name : "(none)",
                    wantName);
        return 1;
    }
    // #865: the words the cutscene shows (Messages/ItemMessages.cpp), whole, with
    // the item's game marked the way OoT's check tracker marks it.
    char text[256] = "";
    const int textLen = OoT_Rando_Foreign_TestShowOnlyMessage(&entry, text, (int)sizeof(text));
    const std::string wantText = std::string("You found ") + (article != nullptr ? article : "") + wantName +
                                 Combo_ForeignGameTag(wantName, GAME_MM) + "!";
    std::printf("[TEST]   M13 textbox: %s\n", text);
    if (textLen < 0 || wantText != text) {
        std::printf("[TEST]   M13 the get-item textbox reads \"%s\", want \"%s\"\n", text, wantText.c_str());
        return 1;
    }

    GetItemEntry feather = entry;
    feather.drawFunc = Randomizer_DrawRocsFeather;
    GetItemEntry plain = entry;
    plain.drawFunc = nullptr;
    const int takeFeather = OoT_Rando_Foreign_TakeShowOnlyGetItem(&feather);
    const int takePlain = OoT_Rando_Foreign_TakeShowOnlyGetItem(&plain);
    const int takeNull = OoT_Rando_Foreign_TakeShowOnlyGetItem(nullptr);
    const int slotBeforeTake = OoT_Rando_Foreign_TestQueuedCheck();
    const int take = OoT_Rando_Foreign_TakeShowOnlyGetItem(&entry);
    const int slotAfterTake = OoT_Rando_Foreign_TestQueuedCheck();
    const int takeAgain = OoT_Rando_Foreign_TakeShowOnlyGetItem(&entry);
    std::printf("[TEST]   M13 give point: feather %d, no draw %d, null %d, the entry %d (slot %d -> %d), again %d\n",
                takeFeather, takePlain, takeNull, take, slotBeforeTake, slotAfterTake, takeAgain);
    if (takeFeather != 0 || takePlain != 0 || takeNull != 0) {
        std::printf("[TEST]   M13 the give point's take claimed an entry that is not the show-only one\n");
        return 1;
    }
    if (take != 1 || slotBeforeTake != (int)rc || slotAfterTake != (int)RC_UNKNOWN_CHECK || takeAgain != 0) {
        std::printf("[TEST]   M13 the take did not claim the entry once and release the drain's slot\n");
        return 1;
    }

    if (want == nullptr) {
        if (sShowOnly.hasModel) {
            std::printf("[TEST]   M13 a model was armed where the stand-in is due\n");
            return 1;
        }
        std::printf("[TEST]   M13 draw: the mystery stand-in\n");
        return 0;
    }
    if (!sShowOnly.hasModel) {
        // Checked before drawing: the stand-in's draw loads its resources.
        std::printf("[TEST]   M13 the entry would draw the mystery stand-in where a model is due\n");
        return 1;
    }
    OoTFakeDrawPlay fake;
    sHostEmitUnresolved = true;
    entry.drawFunc(fake.play, &entry);
    sHostEmitUnresolved = false;
    if (OoT_sCurrentMatrix != fake.stack) {
        std::printf("[TEST]   M13 the draw left OoT's matrix stack unbalanced\n");
        return 1;
    }
    for (uint8_t layer : { kHostOpa, kHostXlu }) {
        const Gfx* begin = layer == kHostOpa ? fake.opa.data() : fake.xlu.data();
        const Gfx* end = layer == kHostOpa ? fake.gfxCtx->polyOpa.p : fake.gfxCtx->polyXlu.p;
        bool matrixFirst = false;
        const std::vector<const char*> parts = OoTHostReadParts(begin, end, &matrixFirst);
        std::vector<const char*> expected;
        for (uint8_t i = 0; i < want->partCount; i++) {
            if (want->parts[i].layer == layer) {
                expected.push_back(want->parts[i].dl);
            }
        }
        std::printf("[TEST]   M13 draw %s: %zu model list(s) emitted, %zu expected%s%s\n",
                    layer == kHostOpa ? "OPA" : "XLU", parts.size(), expected.size(), parts.empty() ? "" : ", first ",
                    parts.empty() ? "" : parts[0]);
        if (parts != expected) {
            std::printf("[TEST]   M13 the get-item cutscene's draw emitted the wrong model lists on this layer\n");
            return 1;
        }
        if (!expected.empty() && !matrixFirst) {
            std::printf("[TEST]   M13 no matrix loaded before the first model list\n");
            return 1;
        }
    }
    return 0;
}

/**
 * TEST BRIDGE (row OoTWorldPickupDraw, #1600 step 7): world pickup draw function
 * `draw` run on `actor` into a real OoT GraphicsContext, every path mounted
 * (test override), animations unmounted, each part emitted as its path; both
 * layers read back. With `want` each layer must emit exactly its lists, after a
 * matrix; with `want` null, no "__OTR__" list at all. The matrix stack must come
 * back balanced. 0 on success; prints what it saw, labelled `what`.
 */
extern "C" int OoT_WorldPickup_TestDraw(void (*draw)(Actor*, PlayState*), Actor* actor, const ComboModel* want,
                                        const char* what) {
    if (draw == nullptr || actor == nullptr) {
        return 1;
    }
    OoTFakeDrawPlay fake;
    // The hilite the draws set up reads the eye and the sun: away from the actor
    // and lit from above, so its look-at is a real one.
    fake.play->view.eye.z = 100.0f;
    fake.play->envCtx.dirLight1.params.dir.y = 127;
    const int savedMount = sHostMountOverride;
    const int savedAnim = sHostAnimMountOverride;
    sHostMountOverride = 1;
    sHostAnimMountOverride = 0;
    sHostEmitUnresolved = true;
    draw(actor, fake.play);
    sHostEmitUnresolved = false;
    sHostAnimMountOverride = savedAnim;
    sHostMountOverride = savedMount;
    if (OoT_sCurrentMatrix != fake.stack) {
        std::printf("[TEST]   %s: the draw left OoT's matrix stack unbalanced\n", what);
        return 1;
    }
    for (uint8_t layer : { kHostOpa, kHostXlu }) {
        const Gfx* begin = layer == kHostOpa ? fake.opa.data() : fake.xlu.data();
        const Gfx* end = layer == kHostOpa ? fake.gfxCtx->polyOpa.p : fake.gfxCtx->polyXlu.p;
        bool matrixFirst = false;
        const std::vector<const char*> parts = OoTHostReadParts(begin, end, &matrixFirst);
        std::vector<const char*> expected;
        if (want != nullptr) {
            for (uint8_t i = 0; i < want->partCount; i++) {
                if (want->parts[i].layer == layer) {
                    expected.push_back(want->parts[i].dl);
                }
            }
        }
        std::printf("[TEST]   %s %s: %zu model list(s) emitted, %zu expected%s%s\n", what,
                    layer == kHostOpa ? "OPA" : "XLU", parts.size(), expected.size(), parts.empty() ? "" : ", first ",
                    parts.empty() ? "" : parts[0]);
        if (parts != expected) {
            std::printf("[TEST]   %s: the draw emitted the wrong model lists on this layer\n", what);
            return 1;
        }
        if (!expected.empty() && !matrixFirst) {
            std::printf("[TEST]   %s: no matrix loaded before the first model list\n", what);
            return 1;
        }
    }
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
