#include "ActorBehavior.h"
#include <libultraship/bridge/consolevariablebridge.h>
#include "2s2h/ObjectExtension/ActorListIndex.h"
#include "2s2h/CustomItem/CustomItem.h"
#ifdef RSBS_SINGLE_EXECUTABLE
#include "2s2h/Rando/StickNutBagGate.h" // #1652 A1: MM_Combo_Item00Gated
#endif

extern "C" {
#include "functions.h"
#include "variables.h"
#include "overlays/actors/ovl_Obj_Mure3/z_obj_mure3.h"
#ifdef RSBS_SINGLE_EXECUTABLE
#include "overlays/actors/ovl_En_Dekubaba/z_en_dekubaba.h"
#include "overlays/actors/ovl_En_Karebaba/z_en_karebaba.h"

void MM_EnDekubaba_DeadStickDrop(EnDekubaba* enDekubaba, PlayState* play);
void MM_EnKarebaba_DeadItemDrop(EnKarebaba* enKarebaba, PlayState* play);
void MM_EnKarebaba_SetupDead(EnKarebaba* enKarebaba);
#endif
}

std::map<std::tuple<u16, u8, s16>, RandoCheckId> freestandingMap = {
    { { SCENE_HAKASHITA, 0, 0 }, RC_BENEATH_THE_GRAVEYARD_NIGHT_2_FREESTANDING_RUPEE_01 },
    { { SCENE_22DEKUCITY, 1, 17 }, RC_DEKU_PALACE_FREESTANDING_RUPEE_12 },
};

EnItem00* spawnReplacementItem(Vec3f& pos, Rando::StaticData::RandoStaticCheck& randoStaticCheck) {
    s16 itemParams = CustomItem::KILL_ON_TOUCH;
    // Freestanding PoH & HC cannot be picked up by boomerangs
    if (randoStaticCheck.randoCheckType == RCTYPE_FREESTANDING) {
        itemParams |= CustomItem::ABLE_TO_ZORA_RANG;
    }
    // Beehive items (including the heart piece in the bio baba grotto beehive) need to be tossed to fall to the ground
    if (randoStaticCheck.randoCheckType == RCTYPE_BEEHIVE ||
        randoStaticCheck.randoCheckId == RC_TERMINA_FIELD_BIO_BABA_GROTTO) {
        itemParams |= CustomItem::TOSS_ON_SPAWN;
    }

    // If it hasn't been collected yet, spawn a dummy item
    return CustomItem::Spawn(
        pos.x, pos.y, pos.z, 0, itemParams, randoStaticCheck.randoCheckId,
        [](Actor* actor, PlayState* play) {
            auto& randoStaticCheck = Rando::StaticData::Checks[(RandoCheckId)CUSTOM_ITEM_PARAM];
            switch (randoStaticCheck.flagType) {
                case FLAG_NONE:
                    if (RANDO_SAVE_CHECKS[randoStaticCheck.randoCheckId].shuffled) {
                        RANDO_SAVE_CHECKS[randoStaticCheck.randoCheckId].eligible = true;
                    }
                    break;
                case FLAG_CYCL_SCENE_COLLECTIBLE:
                    MM_Flags_SetCollectible(play, randoStaticCheck.flag);
                    break;
                default:
                    break;
            }
        },
        [](Actor* actor, PlayState* play) {
            auto& randoSaveCheck = RANDO_SAVE_CHECKS[CUSTOM_ITEM_PARAM];
            MM_Matrix_Scale(30.0f, 30.0f, 30.0f, MTXMODE_APPLY);
            Rando::ActorBehavior::DrawCheckItem((RandoCheckId)CUSTOM_ITEM_PARAM, actor);
        });
}

void Rando::ActorBehavior::InitEnItem00Behavior() {
    // Identify freestanding based on the spawner's scene ID, room, and actor list index. The resulting RC is the base
    // value, with each child incrementing to it to get its own RC. The RCs must be contiguous for this to work.
    COND_VB_SHOULD(VB_OBJ_MURE3_DROP_COLLECTIBLE, IS_RANDO, {
        Actor* actor = va_arg(args, Actor*);
        auto it = freestandingMap.find({ MM_gPlayState->sceneId, actor->room, GetActorListIndex(actor) });
        if (it != freestandingMap.end()) {
            s32 i = va_arg(args, s32);
            RandoCheckId randoCheckId = static_cast<RandoCheckId>(it->second + i);
            auto randoStaticCheck = Rando::StaticData::Checks[randoCheckId];
            auto randoSaveCheck = RANDO_SAVE_CHECKS[randoStaticCheck.randoCheckId];
            if (randoSaveCheck.shuffled && !randoSaveCheck.cycleObtained &&
                !Rando::ActorBehavior::IsSpentForeignHost(randoCheckId)) {
                ObjMure3* objMure3 = (ObjMure3*)actor;
                Vec3f spawnPos;
                spawnPos.y = objMure3->actor.world.pos.y;
                if (i < 6) { // Ring of Rupees
                    s16 yRot = objMure3->actor.world.rot.y + 0x2AAA * i;
                    spawnPos.x = (MM_Math_SinS(yRot) * 40.0f) + objMure3->actor.world.pos.x;
                    spawnPos.z = (MM_Math_CosS(yRot) * 40.0f) + objMure3->actor.world.pos.z;
                    objMure3->unk148[i] = spawnReplacementItem(spawnPos, randoStaticCheck);
                    // RSBS: the actor table is full: vanilla spawns its own rupee.
                    if (objMure3->unk148[i] == nullptr) {
                        return;
                    }
                    objMure3->unk148[i]->actor.room = actor->room;
                } else { // Center Rupee
                    spawnPos.x = objMure3->actor.world.pos.x;
                    spawnPos.z = objMure3->actor.world.pos.z;
                    objMure3->unk160 = (Actor*)spawnReplacementItem(spawnPos, randoStaticCheck);
                    // RSBS: the actor table is full: vanilla spawns its own rupee.
                    if (objMure3->unk160 == nullptr) {
                        return;
                    }
                    objMure3->unk160->room = actor->room;
                }
                *should = false;
            } else if (randoSaveCheck.shuffled && MM_Flags_GetSwitch(MM_gPlayState, OBJMURE3_GET_SWITCH_FLAG(actor))) {
                // [RSBS] A ring kept with its flag set (VB_OBJ_MURE3_ALREADY_COLLECTED, below) gives
                // no vanilla rupee for a slot already taken: vanilla never gives those back.
                *should = false;
            }
        }
    });

    // [RSBS] A ring sets its switch flag when one of its VANILLA rupees is taken (a slot whose
    // check is already obtained this cycle spawns one), and removes itself at its Init while
    // the flag is set, with its untaken shuffled rupees. Keep the ring while any of its slots
    // holds a shuffled check not obtained this cycle; the flag stays as vanilla sets it.
    COND_VB_SHOULD(VB_OBJ_MURE3_ALREADY_COLLECTED, IS_RANDO, {
        if (!(*should)) {
            return;
        }

        Actor* actor = va_arg(args, Actor*);
        auto it = freestandingMap.find({ MM_gPlayState->sceneId, actor->room, GetActorListIndex(actor) });
        if (it == freestandingMap.end()) {
            return;
        }

        for (s32 i = 0; i <= 6; i++) { // the six of the ring and the center rupee, as above
            RandoCheckId randoCheckId = static_cast<RandoCheckId>(it->second + i);
            auto& randoSaveCheck = RANDO_SAVE_CHECKS[randoCheckId];
            if (randoSaveCheck.cycleObtained || Rando::ActorBehavior::IsSpentForeignHost(randoCheckId)) {
                continue; // taken this cycle, or its OoT item was delivered before (#1600 step 5)
            }
            if (randoSaveCheck.shuffled) {
                *should = false;
                return;
            }
        }
    });

    // For freestandings that are identifiable based on collectible flags, pre-empt their normal spawns and spawn a
    // custom item in their places.
    COND_ID_HOOK(ShouldActorInit, ACTOR_EN_ITEM00, IS_RANDO, [](Actor* actor, bool* should) {
        EnItem00* item00 = (EnItem00*)actor;

        // If it's one of our items ignore it
        if (item00->actor.params == ITEM00_NOTHING) {
            return;
        }

        auto randoStaticCheck = Rando::StaticData::GetCheckFromFlag(FLAG_CYCL_SCENE_COLLECTIBLE,
                                                                    ENITEM00_GET_7F00(actor), MM_gPlayState->sceneId);
        if (randoStaticCheck.randoCheckId == RC_UNKNOWN) {
            return;
        }

        // Pots handle their own items, ignore them
        if (randoStaticCheck.randoCheckType == RCTYPE_POT) {
            return;
        }

        auto randoSaveCheck = RANDO_SAVE_CHECKS[randoStaticCheck.randoCheckId];

        if (!randoSaveCheck.shuffled || randoSaveCheck.cycleObtained) {
            return;
        }

        // #1600: a spent foreign host goes back to its vanilla item.
        if (Rando::ActorBehavior::IsSpentForeignHost(randoStaticCheck.randoCheckId)) {
            // Except what vanilla gives once per file: the reset cleared the flag, so a
            // heart piece, heart container or stray fairy would come every cycle.
            if (randoStaticCheck.randoCheckType == RCTYPE_HEART ||
                randoStaticCheck.randoCheckType == RCTYPE_STRAY_FAIRY) {
                *should = false;
            }
            return;
        }

        // Prevent the original item from spawning
        *should = false;

        EnItem00* replacementItem = spawnReplacementItem(actor->world.pos, randoStaticCheck);

        // RSBS: CustomItem::Spawn returns NULL when the actor table is full (it tests
        // MM_Actor_Spawn's answer before touching the actor).
        if (replacementItem != nullptr && randoStaticCheck.randoCheckType == RCTYPE_WONDER_ITEM) {
            replacementItem->actor.draw = Rando::ActorBehavior::DrawWonderItemSparkle;
        }
    });

#ifdef RSBS_SINGLE_EXECUTABLE
    // #1652 A1: before the pair's one bag (its frozen shuffle, StickNutBagGate.h)
    // an unshuffled stick or nut drop is not spawned, whatever spawned it (the
    // drop tables, a Deku Baba, a pot, a scene's own actor), as OoT's actor-init
    // hook does (hook_handlers.cpp). The rando's own items (ITEM00_NOTHING) are not
    // drops; a shuffled check's replacement above is spawned regardless.
    COND_ID_HOOK(ShouldActorInit, ACTOR_EN_ITEM00, IS_RANDO, [](Actor* actor, bool* should) {
        if (actor->params != ITEM00_NOTHING && MM_Combo_Item00Gated(actor->params)) {
            *should = false;
        }
    });

    // #1691: a Deku Baba's stick is not an ITEM00: it is the baba itself in its
    // stick-drop state, offering GI_DEKU_STICKS_1, which MM_Item_Give then refuses
    // (the get-item scene plays and nothing is given). Run after the actor's own
    // update, so the frame that enters that state ends here, before any offer:
    // the Deku Baba goes as its stick does when it times out, and the withered or
    // Mini Baba goes straight to its dead state, as after its stick is taken, and
    // regrows as usual. OoT does the same (hook_handlers.cpp).
    COND_ID_HOOK(OnActorUpdate, ACTOR_EN_DEKUBABA, IS_RANDO, [](Actor* actor) {
        EnDekubaba* enDekubaba = (EnDekubaba*)actor;
        if (enDekubaba->actionFunc == MM_EnDekubaba_DeadStickDrop && MM_Combo_GetItemGated(GI_DEKU_STICKS_1)) {
            MM_Actor_Kill(actor);
        }
    });
    COND_ID_HOOK(OnActorUpdate, ACTOR_EN_KAREBABA, IS_RANDO, [](Actor* actor) {
        EnKarebaba* enKarebaba = (EnKarebaba*)actor;
        if (enKarebaba->actionFunc == MM_EnKarebaba_DeadItemDrop && MM_Combo_GetItemGated(GI_DEKU_STICKS_1)) {
            MM_EnKarebaba_SetupDead(enKarebaba);
        }
    });
#endif
}
