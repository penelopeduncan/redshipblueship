#include "savestates.h"

#include <soh/GameVersions.h>

#include <algorithm>
#include <cstdio> // std::sprintf
#include <memory>

#include <spdlog/spdlog.h>

#include <soh/OTRGlobals.h>
#include <soh/OTRAudio.h>

#include "z64.h"
#include "z64save.h"
#include <variables.h>
#include <functions.h>
#include "savestate_serialize.h"

#include <libultraship/libultraship.h>

extern "C" PlayState* OoT_gPlayState;

extern "C" void BgDdanKd_SaveState(SaveStateCtx* ctx);
extern "C" void BgDodoago_SaveState(SaveStateCtx* ctx);
extern "C" void BgHakaTrap_SaveState(SaveStateCtx* ctx);
extern "C" void BgHidanRock_SaveState(SaveStateCtx* ctx);
extern "C" void BgMenkuriEye_SaveState(SaveStateCtx* ctx);
extern "C" void BgMoriHineri_SaveState(SaveStateCtx* ctx);
extern "C" void BgPoEvent_SaveState(SaveStateCtx* ctx);
extern "C" void BgRelayObjects_SaveState(SaveStateCtx* ctx);
extern "C" void BgSpot18Basket_SaveState(SaveStateCtx* ctx);
extern "C" void BossGanon_SaveState(SaveStateCtx* ctx);
extern "C" void BossGanon2_SaveState(SaveStateCtx* ctx);
extern "C" void BossTw_SaveState(SaveStateCtx* ctx);
extern "C" void Demo6k_SaveState(SaveStateCtx* ctx);
extern "C" void DemoDu_SaveState(SaveStateCtx* ctx);
extern "C" void DemoKekkai_SaveState(SaveStateCtx* ctx);
extern "C" void DoorWarp1_SaveState(SaveStateCtx* ctx);
extern "C" void EnBw_SaveState(SaveStateCtx* ctx);
extern "C" void EnClearTag_SaveState(SaveStateCtx* ctx);
extern "C" void EnFr_SaveState(SaveStateCtx* ctx);
extern "C" void EnGoma_SaveState(SaveStateCtx* ctx);
extern "C" void EnInsect_SaveState(SaveStateCtx* ctx);
extern "C" void EnIshi_SaveState(SaveStateCtx* ctx);
extern "C" void EnNiw_SaveState(SaveStateCtx* ctx);
extern "C" void EnPoField_SaveState(SaveStateCtx* ctx);
extern "C" void EnTakaraMan_SaveState(SaveStateCtx* ctx);
extern "C" void EnXc_SaveState(SaveStateCtx* ctx);
extern "C" void EnZf_SaveState(SaveStateCtx* ctx);
extern "C" void EnZl3_SaveState(SaveStateCtx* ctx);
extern "C" void ObjectKankyo_SaveState(SaveStateCtx* ctx);
extern "C" void EnHeishi1_SaveState(SaveStateCtx* ctx);

extern "C" void Matrix_SaveState(SaveStateCtx* ctx);
extern "C" void Lights_SaveState(SaveStateCtx* ctx);
extern "C" void MapMark_SaveState(SaveStateCtx* ctx);
extern "C" void Camera_SaveState(SaveStateCtx* ctx);
extern "C" void OnePointCutscene_SaveState(SaveStateCtx* ctx);
extern "C" void Environment_SaveState(SaveStateCtx* ctx);
extern "C" void MapExp_SaveState(SaveStateCtx* ctx);
extern "C" void AudioOca_SaveState(SaveStateCtx* ctx);
extern "C" void MessagePAL_SaveState(SaveStateCtx* ctx);

static void SaveOverlayState(std::unique_ptr<uint8_t[]>& buf, void (*fn)(SaveStateCtx*)) {
    SaveStateCtx ctx = {};
    ctx.mode = SHIP_SAVESTATE_MEASURE;
    fn(&ctx);
    buf = std::make_unique<uint8_t[]>(ctx.offset);
    ctx.mode = SHIP_SAVESTATE_SAVE;
    ctx.buffer = buf.get();
    ctx.offset = 0;
    fn(&ctx);
}

static void LoadOverlayState(std::unique_ptr<uint8_t[]>& buf, void (*fn)(SaveStateCtx*)) {
    SaveStateCtx ctx = {};
    ctx.mode = SHIP_SAVESTATE_LOAD;
    ctx.buffer = buf.get();
    ctx.offset = 0;
    fn(&ctx);
}

// Copies of file-local types from vendored C files, needed to size the saved arrays: BossVaEffect
// (z_boss_va.c), BossMoEffect (z_boss_mo.c), SfxPlayerState / FreqLerp / OcarinaStick
// (code_800EC960.c). Keep each field-for-field identical to its source, and update the copies in
// games/oot/soh/oot_savestate_roundtrip_test.cpp with them.
struct BossVa;

typedef struct BossVaEffect {
    /* 0x00 */ Vec3f pos;
    /* 0x0C */ Vec3f velocity;
    /* 0x18 */ Vec3f accel;
    /* 0x24 */ u8 type;
    /* 0x26 */ u16 timer;
    /* 0x28 */ s16 mode;
    /* 0x2A */ Vec3s rot;
    /* 0x30 */ s16 primColor[4];
    /* 0x38 */ s16 envColor[4];
    /* 0x40 */ f32 scale;
    /* 0x44 */ f32 scaleMod;
    /* 0x48 */ Vec3f offset;
    /* 0x54 */ struct BossVa* parent;
    u32 epoch;
} BossVaEffect; // size = 0x58

typedef struct {
    /* 0x00 */ Vec3f pos;
    /* 0x0C */ Vec3f vel;
    /* 0x18 */ Vec3f accel;
    /* 0x24 */ u8 type;
    /* 0x25 */ u8 timer;
    /* 0x26 */ u8 stopTimer;
    /* 0x28 */ s16 unk_28; // unused?
    /* 0x2A */ s16 alpha;
    /* 0x2C */ s16 rippleMode;
    /* 0x2E */ s16 maxAlpha;
    /* 0x30 */ f32 scale;
    /* 0x30 */ f32 fwork[2];
    /* 0x3C */ Vec3f* targetPos;
    u32 epoch;
} BossMoEffect; // size = 0x40

typedef struct {
    /* 0x0 */ f32 vol;
    /* 0x4 */ f32 freqScale;
    /* 0x8 */ s8 reverb;
    /* 0x9 */ s8 panSigned;
    /* 0xA */ s8 stereoBits;
    /* 0xB */ u8 filter;
    /* 0xC */ u8 unk_0C;
} SfxPlayerState;

typedef struct {
    /* 0x0 */ f32 value;
    /* 0x4 */ f32 target;
    /* 0x8 */ f32 step;
    /* 0xC */ s32 remainingFrames;
} FreqLerp;

typedef struct {
    s8 x;
    s8 y;
} OcarinaStick;

#include "savestates_extern.inc"

typedef struct SaveStateInfo {
    unsigned char sysHeapCopy[SYSTEM_HEAP_SIZE];
    unsigned char audioHeapCopy[AUDIO_HEAP_SIZE];

    SaveContext saveContextCopy;
    GameInfo gameInfoCopy;
    EffectContext effectContextCopy;
    u8 transitionActorCount_copy;
    s16 transitionActorIds_copy[256];
    AudioContext audioContextCopy;
    uint32_t rngSeed;

    SeqScriptState seqScriptStateCopy[4]; // Unrelocated
    ActiveSequence gActiveSeqsCopy[4];

    ActiveSound gActiveSoundsCopy[7][MAX_CHANNELS_PER_BANK];
    uint8_t gSoundBankMutedCopy[7];

    u8 D_801333F0_copy;
    u8 gAudioSfxSwapOff_copy;
    uint16_t gAudioSfxSwapSource_copy[10];
    uint16_t gAudioSfxSwapTarget_copy[10];
    uint8_t gAudioSfxSwapMode_copy[10];
    void (*D_801755D0_copy)(void);

    // Static data (per-translation-unit, serialized via SHIP_SAVESTATE_DEFINE)
    std::unique_ptr<uint8_t[]> matrixState;
    std::unique_ptr<uint8_t[]> lightsState;
    std::unique_ptr<uint8_t[]> doorWarp1State;
    std::unique_ptr<uint8_t[]> mapMarkState;
    std::unique_ptr<uint8_t[]> cameraState;
    std::unique_ptr<uint8_t[]> onePointCutsceneState;
    std::unique_ptr<uint8_t[]> environmentState;
    std::unique_ptr<uint8_t[]> mapExpState;
    std::unique_ptr<uint8_t[]> audioOcaState;
    std::unique_ptr<uint8_t[]> messagePalState;

    // Overlay static data
    std::unique_ptr<uint8_t[]> bgDdanKdState;
    std::unique_ptr<uint8_t[]> bgDodoagoState;
    std::unique_ptr<uint8_t[]> bgHakaTrapState;
    std::unique_ptr<uint8_t[]> bgHidanRockState;
    std::unique_ptr<uint8_t[]> bgMenkuriEyeState;
    std::unique_ptr<uint8_t[]> bgMoriHineriState;
    std::unique_ptr<uint8_t[]> bgPoEventState;
    std::unique_ptr<uint8_t[]> bgRelayObjectsState;
    std::unique_ptr<uint8_t[]> bgSpot18BasketState;
    std::unique_ptr<uint8_t[]> bossGanonState;
    std::unique_ptr<uint8_t[]> bossGanon2State;
    std::unique_ptr<uint8_t[]> bossTwState;
    std::unique_ptr<uint8_t[]> demo6kState;
    std::unique_ptr<uint8_t[]> demoDuState;
    std::unique_ptr<uint8_t[]> demoKekkaiState;
    std::unique_ptr<uint8_t[]> enBwState;
    std::unique_ptr<uint8_t[]> enClearTagState;
    std::unique_ptr<uint8_t[]> enFrState;
    std::unique_ptr<uint8_t[]> enGomaState;
    std::unique_ptr<uint8_t[]> enInsectState;
    std::unique_ptr<uint8_t[]> enIshiState;
    std::unique_ptr<uint8_t[]> enNiwState;
    std::unique_ptr<uint8_t[]> enPoFieldState;
    std::unique_ptr<uint8_t[]> enTakaraManState;
    std::unique_ptr<uint8_t[]> enXcState;
    std::unique_ptr<uint8_t[]> enZfState;
    std::unique_ptr<uint8_t[]> enZl3State;
    std::unique_ptr<uint8_t[]> objectKankyoState;
    std::unique_ptr<uint8_t[]> enHeishi1State;

    // z_boss_mo
    void* sMorphaCore_copy;
    void* sMorphaTent1_copy;
    void* sMorphaTent2_copy;
    BossMoEffect OoT_sEffects_copy[300];
    s32 sBossMoSeed1_copy;
    s32 sBossMoSeed2_copy;
    s32 sBossMoSeed3_copy;

    // z_boss_sst
    void* sHead_copy;
    void* sHands_copy[2];
    void* sFloor_copy;
    Vec3f sHandOffsets_copy[2];
    s16 sHandYawOffsets_copy[2];
    s16 sCutsceneCamera_copy;
    u32 sBodyStatic_copy;
    Color_RGBA8 sBodyColor_copy;
    Color_RGBA8 sStaticColor_copy;

    // z_boss_va
    u8 sKillBari_copy;
    u8 sBodyBari_copy[10];
    s16 sCsCamera_copy;
    BossVaEffect sVaEffects_copy[400];
    u8 sBodyState_copy;
    u8 sFightPhase_copy;
    s8 sCsState_copy;
    s16 sDoorState_copy;
    u8 sPhase3StopMoving_copy;
    Vec3s sZapperRot_copy;
    u16 sPhase2Timer_copy;
    s8 sPhase4HP_copy;

    // z_player
    s32 D_80858AA0_copy;
    s32 OoT_sSavedCurrentMask_copy;
    Vec3f OoT_sInteractWallCheckResult_copy;
    Input* sControlInput_copy;
    u32 OoT_sNoclipEnabled_copy;
    f32 OoT_sControlStickMagnitude_copy;
    s16 OoT_sControlStickAngle_copy;
    s16 OoT_sControlStickWorldYaw_copy;
    s32 OoT_sUpperBodyIsBusy_copy;
    s32 sFloorType_copy;
    f32 OoT_sWaterSpeedFactor_copy;
    f32 OoT_sInvWaterSpeedFactor_copy;
    u32 sTouchedWallFlags_copy;
    u32 sConveyorSpeed_copy;
    s16 sIsFloorConveyor_copy;
    s16 sConveyorYaw_copy;
    f32 sYDistToFloor_copy;
    s32 OoT_sPrevFloorProperty_copy;
    s32 OoT_sShapeYawToTouchedWall_copy;
    s32 OoT_sWorldYawToTouchedWall_copy;
    s16 sFloorShapePitch_copy;
    s32 sUseHeldItem_copy;
    s32 sHeldItemButtonIsHeldDown_copy;

    // code_800EC960 extra (#1769)
    OcarinaNote sOcarinaSongs_memoryGame_copy[20];
    OcarinaNote sOcarinaSongs_scarecrow_copy[20];
    u8 sOcaMinigameAppendPos_copy;
    u8 sOcaMinigameEndPos_copy;
    f32 D_801305B0_copy;
    s8 D_801305B4_copy;
    s8 D_801305B8_copy;
    s8 D_801305BC_copy;
    s8 D_801305C0_copy;
    u8 OoT_sAudioIncreasingTranspose_copy;
    u8 OoT_sPrevChargeLevel_copy;
    f32 D_801305F4_copy;
    u8 D_80130600_copy;
    s8 D_80130608_copy;
    s8 OoT_sAudioCutsceneFlag_copy;
    s8 OoT_sSpecReverb_copy;
    s8 OoT_sAudioEnvReverb_copy;
    s8 OoT_sAudioCodeReverb_copy;
    u8 OoT_sPrevSeqMode_copy;
    f32 sAudioEnemyDist_copy;
    s8 sAudioEnemyVol_copy;
    u16 OoT_sPrevMainBgmSeqId_copy;
    u8 D_8013062C_copy;
    u8 D_80130630_copy;
    u32 OoT_sNumFramesStill_copy;
    u32 OoT_sNumFramesMoving_copy;
    u8 OoT_sAudioBaseFilter_copy;
    u8 OoT_sAudioExtraFilter_copy;
    u8 OoT_sAudioBaseFilter2_copy;
    u8 OoT_sAudioExtraFilter2_copy;
    Vec3f* sSariaBgmPtr_copy;
    f32 D_80130650_copy;
    f32 D_8016B7A8_copy;
    f32 D_8016B7AC_copy;
    f32 D_8016B7B0_copy;
    f32 D_8016B7B4_copy;
    FreqLerp OoT_sRiverFreqScaleLerp_copy;
    FreqLerp OoT_sWaterfallFreqScaleLerp_copy;
    f32 D_8016B7D8_copy;
    s8 D_8016B7DC_copy;
    f32 D_8016B7E0_copy;
    u8 D_8016B8B0_copy;
    u8 D_8016B8B1_copy;
    u8 D_8016B8B2_copy;
    u8 D_8016B8B3_copy;
    u8 sAudioGanonDistVol_copy;
    SfxPlayerState OoT_sSfxChannelState_copy[0x10];
    u8 D_8016B9D8_copy;
    u8 D_8016B9F2_copy;
    u8 D_8016B9F3_copy;
    u8 D_8016B9F4_copy;
    u16 D_8016B9F6_copy;
    u8 OoT_sRecordingState_copy;
    u8 OoT_sRecordSongPos_copy;
    u32 D_80131860_copy;
    u8 D_80131864_copy;
    u8 D_80131868_copy;
    u8 D_8013186C_copy;
    s8 D_80131870_copy;
    u8 D_80131874_copy;
    u8 D_80131878_copy;
    u8 D_8013187C_copy;
    u8 OoT_sOcarinaDropInputTimer_copy;
    OcarinaStaff OoT_sPlayingStaff_copy;
    OcarinaStaff sDisplayedStaff_copy;
    OcarinaStaff OoT_sRecordingStaff_copy;
    u8 OoT_sNotePlaybackVolume_copy;
    u8 OoT_sNotePlaybackVibrato_copy;
    s8 sNotePlaybackTone_copy;
    f32 sNormalizedNotePlaybackTone_copy;
    f32 sNormalizedNotePlaybackVolume_copy;
    s32 D_80130F68_copy;
    u16 D_80130F4C_copy;
    u32 D_8016BA04_copy;
    OcarinaStick sCurOcaStick_copy;

} SaveStateInfo;

class SaveState {
    friend class SaveStateMgr;

  public:
    SaveState(std::shared_ptr<SaveStateMgr> mgr, unsigned int slot);
#ifdef RSBS_SINGLE_EXECUTABLE
    void SavePlainBlocksForTest(void);
    void LoadPlainBlocksForTest(void);
#endif

  private:
    unsigned int slot;
    std::shared_ptr<SaveStateMgr> saveStateMgr;
    std::shared_ptr<SaveStateInfo> info;

    void Save(void);
    void Load(void);
    void BackupSeqScriptState(void);
    void LoadSeqScriptState(void);
    void SaveOverlayStaticData(void);
    void LoadOverlayStaticData(void);

    void SaveMiscCodeData(void);
    void LoadMiscCodeData(void);
    void SaveEffectData(void);
    void LoadEffectData(void);
    void SaveTransitionActors(void);
    void LoadTransitionActors(void);

    SaveStateInfo* GetSaveStateInfo(void);
};

SaveStateMgr::SaveStateMgr() {
    this->SetCurrentSlot(0);
}
SaveStateMgr::~SaveStateMgr() {
    this->states.clear();
}

SaveState::SaveState(std::shared_ptr<SaveStateMgr> mgr, unsigned int slot)
    : slot(slot), saveStateMgr(mgr), info(nullptr) {
    this->info = std::make_shared<SaveStateInfo>();
}

void SaveState::BackupSeqScriptState(void) {
    for (unsigned int i = 0; i < 4; i++) {
        info->seqScriptStateCopy[i].value = gAudioContext.seqPlayers[i].scriptState.value;

        info->seqScriptStateCopy[i].remLoopIters[0] = gAudioContext.seqPlayers[i].scriptState.remLoopIters[0];
        info->seqScriptStateCopy[i].remLoopIters[1] = gAudioContext.seqPlayers[i].scriptState.remLoopIters[1];
        info->seqScriptStateCopy[i].remLoopIters[2] = gAudioContext.seqPlayers[i].scriptState.remLoopIters[2];
        info->seqScriptStateCopy[i].remLoopIters[3] = gAudioContext.seqPlayers[i].scriptState.remLoopIters[3];

        info->seqScriptStateCopy[i].depth = gAudioContext.seqPlayers[i].scriptState.depth;

        info->seqScriptStateCopy[i].pc =
            (u8*)((uintptr_t)gAudioContext.seqPlayers[i].scriptState.pc - (uintptr_t)OoT_gAudioHeap);

        info->seqScriptStateCopy[i].stack[0] =
            (u8*)((uintptr_t)gAudioContext.seqPlayers[i].scriptState.stack[0] - (uintptr_t)OoT_gAudioHeap);
        info->seqScriptStateCopy[i].stack[1] =
            (u8*)((uintptr_t)gAudioContext.seqPlayers[i].scriptState.stack[1] - (uintptr_t)OoT_gAudioHeap);
        info->seqScriptStateCopy[i].stack[2] =
            (u8*)((uintptr_t)gAudioContext.seqPlayers[i].scriptState.stack[2] - (uintptr_t)OoT_gAudioHeap);
        info->seqScriptStateCopy[i].stack[3] =
            (u8*)((uintptr_t)gAudioContext.seqPlayers[i].scriptState.stack[3] - (uintptr_t)OoT_gAudioHeap);
    }
}

void SaveState::LoadSeqScriptState(void) {
    for (unsigned int i = 0; i < 4; i++) {
        gAudioContext.seqPlayers[i].scriptState.value = info->seqScriptStateCopy[i].value;

        gAudioContext.seqPlayers[i].scriptState.remLoopIters[0] = info->seqScriptStateCopy[i].remLoopIters[0];
        gAudioContext.seqPlayers[i].scriptState.remLoopIters[1] = info->seqScriptStateCopy[i].remLoopIters[1];
        gAudioContext.seqPlayers[i].scriptState.remLoopIters[2] = info->seqScriptStateCopy[i].remLoopIters[2];
        gAudioContext.seqPlayers[i].scriptState.remLoopIters[3] = info->seqScriptStateCopy[i].remLoopIters[3];

        gAudioContext.seqPlayers[i].scriptState.depth = info->seqScriptStateCopy[i].depth;

        gAudioContext.seqPlayers[i].scriptState.pc =
            (u8*)((uintptr_t)info->seqScriptStateCopy[i].pc + (uintptr_t)OoT_gAudioHeap);

        gAudioContext.seqPlayers[i].scriptState.stack[0] =
            (u8*)((uintptr_t)info->seqScriptStateCopy[i].stack[0] + (uintptr_t)OoT_gAudioHeap);
        gAudioContext.seqPlayers[i].scriptState.stack[1] =
            (u8*)((uintptr_t)info->seqScriptStateCopy[i].stack[1] + (uintptr_t)OoT_gAudioHeap);
        gAudioContext.seqPlayers[i].scriptState.stack[2] =
            (u8*)((uintptr_t)info->seqScriptStateCopy[i].stack[2] + (uintptr_t)OoT_gAudioHeap);
        gAudioContext.seqPlayers[i].scriptState.stack[3] =
            (u8*)((uintptr_t)info->seqScriptStateCopy[i].stack[3] + (uintptr_t)OoT_gAudioHeap);
    }
}

void SaveState::SaveOverlayStaticData(void) {
    SaveOverlayState(info->matrixState, Matrix_SaveState);
    SaveOverlayState(info->lightsState, Lights_SaveState);
    SaveOverlayState(info->doorWarp1State, DoorWarp1_SaveState);
    SaveOverlayState(info->mapMarkState, MapMark_SaveState);
    SaveOverlayState(info->cameraState, Camera_SaveState);
    SaveOverlayState(info->onePointCutsceneState, OnePointCutscene_SaveState);
    SaveOverlayState(info->environmentState, Environment_SaveState);
    SaveOverlayState(info->mapExpState, MapExp_SaveState);
    SaveOverlayState(info->audioOcaState, AudioOca_SaveState);
    SaveOverlayState(info->messagePalState, MessagePAL_SaveState);
    SaveOverlayState(info->bgDdanKdState, BgDdanKd_SaveState);
    SaveOverlayState(info->bgDodoagoState, BgDodoago_SaveState);
    SaveOverlayState(info->bgHakaTrapState, BgHakaTrap_SaveState);
    SaveOverlayState(info->bgHidanRockState, BgHidanRock_SaveState);
    SaveOverlayState(info->bgMenkuriEyeState, BgMenkuriEye_SaveState);
    SaveOverlayState(info->bgMoriHineriState, BgMoriHineri_SaveState);
    SaveOverlayState(info->bgPoEventState, BgPoEvent_SaveState);
    SaveOverlayState(info->bgRelayObjectsState, BgRelayObjects_SaveState);
    SaveOverlayState(info->bgSpot18BasketState, BgSpot18Basket_SaveState);
    SaveOverlayState(info->bossGanonState, BossGanon_SaveState);
    SaveOverlayState(info->bossGanon2State, BossGanon2_SaveState);
    SaveOverlayState(info->bossTwState, BossTw_SaveState);
    SaveOverlayState(info->demo6kState, Demo6k_SaveState);
    SaveOverlayState(info->demoDuState, DemoDu_SaveState);
    SaveOverlayState(info->demoKekkaiState, DemoKekkai_SaveState);
    SaveOverlayState(info->enBwState, EnBw_SaveState);
    SaveOverlayState(info->enClearTagState, EnClearTag_SaveState);
    SaveOverlayState(info->enFrState, EnFr_SaveState);
    SaveOverlayState(info->enGomaState, EnGoma_SaveState);
    SaveOverlayState(info->enInsectState, EnInsect_SaveState);
    SaveOverlayState(info->enIshiState, EnIshi_SaveState);
    SaveOverlayState(info->enNiwState, EnNiw_SaveState);
    SaveOverlayState(info->enPoFieldState, EnPoField_SaveState);
    SaveOverlayState(info->enTakaraManState, EnTakaraMan_SaveState);
    SaveOverlayState(info->enXcState, EnXc_SaveState);
    SaveOverlayState(info->enZfState, EnZf_SaveState);
    SaveOverlayState(info->enZl3State, EnZl3_SaveState);
    SaveOverlayState(info->objectKankyoState, ObjectKankyo_SaveState);
    SaveOverlayState(info->enHeishi1State, EnHeishi1_SaveState);

    info->sMorphaCore_copy = sMorphaCore;
    info->sMorphaTent1_copy = sMorphaTent1;
    info->sMorphaTent2_copy = sMorphaTent2;
    memcpy(info->OoT_sEffects_copy, OoT_sEffects, sizeof(OoT_sEffects));
    info->sBossMoSeed1_copy = sBossMoSeed1;
    info->sBossMoSeed2_copy = sBossMoSeed2;
    info->sBossMoSeed3_copy = sBossMoSeed3;
    info->sHead_copy = sHead;
    memcpy(info->sHands_copy, sHands, sizeof(sHands));
    info->sFloor_copy = sFloor;
    memcpy(info->sHandOffsets_copy, sHandOffsets, sizeof(sHandOffsets));
    memcpy(info->sHandYawOffsets_copy, sHandYawOffsets, sizeof(sHandYawOffsets));
    info->sCutsceneCamera_copy = sCutsceneCamera;
    info->sBodyStatic_copy = sBodyStatic;
    info->sBodyColor_copy = sBodyColor;
    info->sStaticColor_copy = sStaticColor;
    info->sKillBari_copy = sKillBari;
    memcpy(info->sBodyBari_copy, sBodyBari, sizeof(sBodyBari));
    info->sCsCamera_copy = sCsCamera;
    memcpy(info->sVaEffects_copy, sVaEffects, sizeof(sVaEffects));
    info->sBodyState_copy = sBodyState;
    info->sFightPhase_copy = sFightPhase;
    info->sCsState_copy = sCsState;
    info->sDoorState_copy = sDoorState;
    info->sPhase3StopMoving_copy = sPhase3StopMoving;
    info->sZapperRot_copy = sZapperRot;
    info->sPhase2Timer_copy = sPhase2Timer;
    info->sPhase4HP_copy = sPhase4HP;

    info->D_80858AA0_copy = D_80858AA0;
    info->OoT_sSavedCurrentMask_copy = OoT_sSavedCurrentMask;
    info->OoT_sInteractWallCheckResult_copy = OoT_sInteractWallCheckResult;
    info->sControlInput_copy = sControlInput;
    info->OoT_sNoclipEnabled_copy = OoT_sNoclipEnabled;
    info->OoT_sControlStickMagnitude_copy = OoT_sControlStickMagnitude;
    info->OoT_sControlStickAngle_copy = OoT_sControlStickAngle;
    info->OoT_sControlStickWorldYaw_copy = OoT_sControlStickWorldYaw;
    info->OoT_sUpperBodyIsBusy_copy = OoT_sUpperBodyIsBusy;
    info->sFloorType_copy = sFloorType;
    info->OoT_sWaterSpeedFactor_copy = OoT_sWaterSpeedFactor;
    info->OoT_sInvWaterSpeedFactor_copy = OoT_sInvWaterSpeedFactor;
    info->sTouchedWallFlags_copy = sTouchedWallFlags;
    info->sConveyorSpeed_copy = sConveyorSpeed;
    info->sIsFloorConveyor_copy = sIsFloorConveyor;
    info->sConveyorYaw_copy = sConveyorYaw;
    info->sYDistToFloor_copy = sYDistToFloor;
    info->OoT_sPrevFloorProperty_copy = OoT_sPrevFloorProperty;
    info->OoT_sShapeYawToTouchedWall_copy = OoT_sShapeYawToTouchedWall;
    info->OoT_sWorldYawToTouchedWall_copy = OoT_sWorldYawToTouchedWall;
    info->sFloorShapePitch_copy = sFloorShapePitch;
    info->sUseHeldItem_copy = sUseHeldItem;
    info->sHeldItemButtonIsHeldDown_copy = sHeldItemButtonIsHeldDown;
}

void SaveState::LoadOverlayStaticData(void) {
    LoadOverlayState(info->matrixState, Matrix_SaveState);
    LoadOverlayState(info->lightsState, Lights_SaveState);
    LoadOverlayState(info->doorWarp1State, DoorWarp1_SaveState);
    LoadOverlayState(info->mapMarkState, MapMark_SaveState);
    LoadOverlayState(info->cameraState, Camera_SaveState);
    LoadOverlayState(info->onePointCutsceneState, OnePointCutscene_SaveState);
    LoadOverlayState(info->environmentState, Environment_SaveState);
    LoadOverlayState(info->mapExpState, MapExp_SaveState);
    LoadOverlayState(info->audioOcaState, AudioOca_SaveState);
    LoadOverlayState(info->messagePalState, MessagePAL_SaveState);
    LoadOverlayState(info->bgDdanKdState, BgDdanKd_SaveState);
    LoadOverlayState(info->bgDodoagoState, BgDodoago_SaveState);
    LoadOverlayState(info->bgHakaTrapState, BgHakaTrap_SaveState);
    LoadOverlayState(info->bgHidanRockState, BgHidanRock_SaveState);
    LoadOverlayState(info->bgMenkuriEyeState, BgMenkuriEye_SaveState);
    LoadOverlayState(info->bgMoriHineriState, BgMoriHineri_SaveState);
    LoadOverlayState(info->bgPoEventState, BgPoEvent_SaveState);
    LoadOverlayState(info->bgRelayObjectsState, BgRelayObjects_SaveState);
    LoadOverlayState(info->bgSpot18BasketState, BgSpot18Basket_SaveState);
    LoadOverlayState(info->bossGanonState, BossGanon_SaveState);
    LoadOverlayState(info->bossGanon2State, BossGanon2_SaveState);
    LoadOverlayState(info->bossTwState, BossTw_SaveState);
    LoadOverlayState(info->demo6kState, Demo6k_SaveState);
    LoadOverlayState(info->demoDuState, DemoDu_SaveState);
    LoadOverlayState(info->demoKekkaiState, DemoKekkai_SaveState);
    LoadOverlayState(info->enBwState, EnBw_SaveState);
    LoadOverlayState(info->enClearTagState, EnClearTag_SaveState);
    LoadOverlayState(info->enFrState, EnFr_SaveState);
    LoadOverlayState(info->enGomaState, EnGoma_SaveState);
    LoadOverlayState(info->enInsectState, EnInsect_SaveState);
    LoadOverlayState(info->enIshiState, EnIshi_SaveState);
    LoadOverlayState(info->enNiwState, EnNiw_SaveState);
    LoadOverlayState(info->enPoFieldState, EnPoField_SaveState);
    LoadOverlayState(info->enTakaraManState, EnTakaraMan_SaveState);
    LoadOverlayState(info->enXcState, EnXc_SaveState);
    LoadOverlayState(info->enZfState, EnZf_SaveState);
    LoadOverlayState(info->enZl3State, EnZl3_SaveState);
    LoadOverlayState(info->objectKankyoState, ObjectKankyo_SaveState);
    LoadOverlayState(info->enHeishi1State, EnHeishi1_SaveState);

    sMorphaCore = info->sMorphaCore_copy;
    sMorphaTent1 = info->sMorphaTent1_copy;
    sMorphaTent2 = info->sMorphaTent2_copy;
    memcpy(OoT_sEffects, info->OoT_sEffects_copy, sizeof(OoT_sEffects));
    sBossMoSeed1 = info->sBossMoSeed1_copy;
    sBossMoSeed2 = info->sBossMoSeed2_copy;
    sBossMoSeed3 = info->sBossMoSeed3_copy;
    sHead = info->sHead_copy;
    memcpy(sHands, info->sHands_copy, sizeof(sHands));
    sFloor = info->sFloor_copy;
    memcpy(sHandOffsets, info->sHandOffsets_copy, sizeof(sHandOffsets));
    memcpy(sHandYawOffsets, info->sHandYawOffsets_copy, sizeof(sHandYawOffsets));
    sCutsceneCamera = info->sCutsceneCamera_copy;
    sBodyStatic = info->sBodyStatic_copy;
    sBodyColor = info->sBodyColor_copy;
    sStaticColor = info->sStaticColor_copy;
    sKillBari = info->sKillBari_copy;
    memcpy(sBodyBari, info->sBodyBari_copy, sizeof(sBodyBari));
    sCsCamera = info->sCsCamera_copy;
    memcpy(sVaEffects, info->sVaEffects_copy, sizeof(sVaEffects));
    sBodyState = info->sBodyState_copy;
    sFightPhase = info->sFightPhase_copy;
    sCsState = info->sCsState_copy;
    sDoorState = info->sDoorState_copy;
    sPhase3StopMoving = info->sPhase3StopMoving_copy;
    sZapperRot = info->sZapperRot_copy;
    sPhase2Timer = info->sPhase2Timer_copy;
    sPhase4HP = info->sPhase4HP_copy;

    D_80858AA0 = info->D_80858AA0_copy;
    OoT_sSavedCurrentMask = info->OoT_sSavedCurrentMask_copy;
    OoT_sInteractWallCheckResult = info->OoT_sInteractWallCheckResult_copy;
    sControlInput = info->sControlInput_copy;
    OoT_sNoclipEnabled = info->OoT_sNoclipEnabled_copy;
    OoT_sControlStickMagnitude = info->OoT_sControlStickMagnitude_copy;
    OoT_sControlStickAngle = info->OoT_sControlStickAngle_copy;
    OoT_sControlStickWorldYaw = info->OoT_sControlStickWorldYaw_copy;
    OoT_sUpperBodyIsBusy = info->OoT_sUpperBodyIsBusy_copy;
    sFloorType = info->sFloorType_copy;
    OoT_sWaterSpeedFactor = info->OoT_sWaterSpeedFactor_copy;
    OoT_sInvWaterSpeedFactor = info->OoT_sInvWaterSpeedFactor_copy;
    sTouchedWallFlags = info->sTouchedWallFlags_copy;
    sConveyorSpeed = info->sConveyorSpeed_copy;
    sIsFloorConveyor = info->sIsFloorConveyor_copy;
    sConveyorYaw = info->sConveyorYaw_copy;
    sYDistToFloor = info->sYDistToFloor_copy;
    OoT_sPrevFloorProperty = info->OoT_sPrevFloorProperty_copy;
    OoT_sShapeYawToTouchedWall = info->OoT_sShapeYawToTouchedWall_copy;
    OoT_sWorldYawToTouchedWall = info->OoT_sWorldYawToTouchedWall_copy;
    sFloorShapePitch = info->sFloorShapePitch_copy;
    sUseHeldItem = info->sUseHeldItem_copy;
    sHeldItemButtonIsHeldDown = info->sHeldItemButtonIsHeldDown_copy;
}

void SaveState::SaveMiscCodeData(void) {
    memcpy(info->sOcarinaSongs_memoryGame_copy, sOcarinaSongs[OCARINA_SONG_MEMORY_GAME],
           sizeof(sOcarinaSongs[OCARINA_SONG_MEMORY_GAME]));
    memcpy(info->sOcarinaSongs_scarecrow_copy, sOcarinaSongs[OCARINA_SONG_SCARECROW],
           sizeof(sOcarinaSongs[OCARINA_SONG_SCARECROW]));
    info->sOcaMinigameAppendPos_copy = sOcaMinigameAppendPos;
    info->sOcaMinigameEndPos_copy = sOcaMinigameEndPos;
    info->D_801305B0_copy = D_801305B0;
    info->D_801305B4_copy = D_801305B4;
    info->D_801305B8_copy = D_801305B8;
    info->D_801305BC_copy = D_801305BC;
    info->D_801305C0_copy = D_801305C0;
    info->OoT_sAudioIncreasingTranspose_copy = OoT_sAudioIncreasingTranspose;
    info->OoT_sPrevChargeLevel_copy = OoT_sPrevChargeLevel;
    info->D_801305F4_copy = D_801305F4;
    info->D_80130600_copy = D_80130600;
    info->D_80130608_copy = D_80130608;
    info->OoT_sAudioCutsceneFlag_copy = OoT_sAudioCutsceneFlag;
    info->OoT_sSpecReverb_copy = OoT_sSpecReverb;
    info->OoT_sAudioEnvReverb_copy = OoT_sAudioEnvReverb;
    info->OoT_sAudioCodeReverb_copy = OoT_sAudioCodeReverb;
    info->OoT_sPrevSeqMode_copy = OoT_sPrevSeqMode;
    info->sAudioEnemyDist_copy = sAudioEnemyDist;
    info->sAudioEnemyVol_copy = sAudioEnemyVol;
    info->OoT_sPrevMainBgmSeqId_copy = OoT_sPrevMainBgmSeqId;
    info->D_8013062C_copy = D_8013062C;
    info->D_80130630_copy = D_80130630;
    info->OoT_sNumFramesStill_copy = OoT_sNumFramesStill;
    info->OoT_sNumFramesMoving_copy = OoT_sNumFramesMoving;
    info->OoT_sAudioBaseFilter_copy = OoT_sAudioBaseFilter;
    info->OoT_sAudioExtraFilter_copy = OoT_sAudioExtraFilter;
    info->OoT_sAudioBaseFilter2_copy = OoT_sAudioBaseFilter2;
    info->OoT_sAudioExtraFilter2_copy = OoT_sAudioExtraFilter2;
    info->sSariaBgmPtr_copy = sSariaBgmPtr;
    info->D_80130650_copy = D_80130650;
    info->D_8016B7A8_copy = D_8016B7A8;
    info->D_8016B7AC_copy = D_8016B7AC;
    info->D_8016B7B0_copy = D_8016B7B0;
    info->D_8016B7B4_copy = D_8016B7B4;
    info->OoT_sRiverFreqScaleLerp_copy = OoT_sRiverFreqScaleLerp;
    info->OoT_sWaterfallFreqScaleLerp_copy = OoT_sWaterfallFreqScaleLerp;
    info->D_8016B7D8_copy = D_8016B7D8;
    info->D_8016B7DC_copy = D_8016B7DC;
    info->D_8016B7E0_copy = D_8016B7E0;
    info->D_8016B8B0_copy = D_8016B8B0;
    info->D_8016B8B1_copy = D_8016B8B1;
    info->D_8016B8B2_copy = D_8016B8B2;
    info->D_8016B8B3_copy = D_8016B8B3;
    info->sAudioGanonDistVol_copy = sAudioGanonDistVol;
    memcpy(info->OoT_sSfxChannelState_copy, OoT_sSfxChannelState, sizeof(OoT_sSfxChannelState));
    info->D_8016B9D8_copy = D_8016B9D8;
    info->D_8016B9F2_copy = D_8016B9F2;
    info->D_8016B9F3_copy = D_8016B9F3;
    info->D_8016B9F4_copy = D_8016B9F4;
    info->D_8016B9F6_copy = D_8016B9F6;
    info->OoT_sRecordingState_copy = OoT_sRecordingState;
    info->OoT_sRecordSongPos_copy = OoT_sRecordSongPos;
    info->D_80131860_copy = D_80131860;
    info->D_80131864_copy = D_80131864;
    info->D_80131868_copy = D_80131868;
    info->D_8013186C_copy = D_8013186C;
    info->D_80131870_copy = D_80131870;
    info->D_80131874_copy = D_80131874;
    info->D_80131878_copy = D_80131878;
    info->D_8013187C_copy = D_8013187C;
    info->OoT_sOcarinaDropInputTimer_copy = OoT_sOcarinaDropInputTimer;
    info->OoT_sPlayingStaff_copy = OoT_sPlayingStaff;
    info->sDisplayedStaff_copy = sDisplayedStaff;
    info->OoT_sRecordingStaff_copy = OoT_sRecordingStaff;
    info->OoT_sNotePlaybackVolume_copy = OoT_sNotePlaybackVolume;
    info->OoT_sNotePlaybackVibrato_copy = OoT_sNotePlaybackVibrato;
    info->sNotePlaybackTone_copy = sNotePlaybackTone;
    info->sNormalizedNotePlaybackTone_copy = sNormalizedNotePlaybackTone;
    info->sNormalizedNotePlaybackVolume_copy = sNormalizedNotePlaybackVolume;
    info->D_80130F68_copy = D_80130F68;
    info->D_80130F4C_copy = D_80130F4C;
    info->D_8016BA04_copy = D_8016BA04;
    info->sCurOcaStick_copy = sCurOcaStick;
}

void SaveState::LoadMiscCodeData(void) {
    memcpy(sOcarinaSongs[OCARINA_SONG_MEMORY_GAME], info->sOcarinaSongs_memoryGame_copy,
           sizeof(sOcarinaSongs[OCARINA_SONG_MEMORY_GAME]));
    memcpy(sOcarinaSongs[OCARINA_SONG_SCARECROW], info->sOcarinaSongs_scarecrow_copy,
           sizeof(sOcarinaSongs[OCARINA_SONG_SCARECROW]));
    sOcaMinigameAppendPos = info->sOcaMinigameAppendPos_copy;
    sOcaMinigameEndPos = info->sOcaMinigameEndPos_copy;
    D_801305B0 = info->D_801305B0_copy;
    D_801305B4 = info->D_801305B4_copy;
    D_801305B8 = info->D_801305B8_copy;
    D_801305BC = info->D_801305BC_copy;
    D_801305C0 = info->D_801305C0_copy;
    OoT_sAudioIncreasingTranspose = info->OoT_sAudioIncreasingTranspose_copy;
    OoT_sPrevChargeLevel = info->OoT_sPrevChargeLevel_copy;
    D_801305F4 = info->D_801305F4_copy;
    D_80130600 = info->D_80130600_copy;
    D_80130608 = info->D_80130608_copy;
    OoT_sAudioCutsceneFlag = info->OoT_sAudioCutsceneFlag_copy;
    OoT_sSpecReverb = info->OoT_sSpecReverb_copy;
    OoT_sAudioEnvReverb = info->OoT_sAudioEnvReverb_copy;
    OoT_sAudioCodeReverb = info->OoT_sAudioCodeReverb_copy;
    OoT_sPrevSeqMode = info->OoT_sPrevSeqMode_copy;
    sAudioEnemyDist = info->sAudioEnemyDist_copy;
    sAudioEnemyVol = info->sAudioEnemyVol_copy;
    OoT_sPrevMainBgmSeqId = info->OoT_sPrevMainBgmSeqId_copy;
    D_8013062C = info->D_8013062C_copy;
    D_80130630 = info->D_80130630_copy;
    OoT_sNumFramesStill = info->OoT_sNumFramesStill_copy;
    OoT_sNumFramesMoving = info->OoT_sNumFramesMoving_copy;
    OoT_sAudioBaseFilter = info->OoT_sAudioBaseFilter_copy;
    OoT_sAudioExtraFilter = info->OoT_sAudioExtraFilter_copy;
    OoT_sAudioBaseFilter2 = info->OoT_sAudioBaseFilter2_copy;
    OoT_sAudioExtraFilter2 = info->OoT_sAudioExtraFilter2_copy;
    sSariaBgmPtr = info->sSariaBgmPtr_copy;
    D_80130650 = info->D_80130650_copy;
    D_8016B7A8 = info->D_8016B7A8_copy;
    D_8016B7AC = info->D_8016B7AC_copy;
    D_8016B7B0 = info->D_8016B7B0_copy;
    D_8016B7B4 = info->D_8016B7B4_copy;
    OoT_sRiverFreqScaleLerp = info->OoT_sRiverFreqScaleLerp_copy;
    OoT_sWaterfallFreqScaleLerp = info->OoT_sWaterfallFreqScaleLerp_copy;
    D_8016B7D8 = info->D_8016B7D8_copy;
    D_8016B7DC = info->D_8016B7DC_copy;
    D_8016B7E0 = info->D_8016B7E0_copy;
    D_8016B8B0 = info->D_8016B8B0_copy;
    D_8016B8B1 = info->D_8016B8B1_copy;
    D_8016B8B2 = info->D_8016B8B2_copy;
    D_8016B8B3 = info->D_8016B8B3_copy;
    sAudioGanonDistVol = info->sAudioGanonDistVol_copy;
    memcpy(OoT_sSfxChannelState, info->OoT_sSfxChannelState_copy, sizeof(OoT_sSfxChannelState));
    D_8016B9D8 = info->D_8016B9D8_copy;
    D_8016B9F2 = info->D_8016B9F2_copy;
    D_8016B9F3 = info->D_8016B9F3_copy;
    D_8016B9F4 = info->D_8016B9F4_copy;
    D_8016B9F6 = info->D_8016B9F6_copy;
    OoT_sRecordingState = info->OoT_sRecordingState_copy;
    OoT_sRecordSongPos = info->OoT_sRecordSongPos_copy;
    D_80131860 = info->D_80131860_copy;
    D_80131864 = info->D_80131864_copy;
    D_80131868 = info->D_80131868_copy;
    D_8013186C = info->D_8013186C_copy;
    D_80131870 = info->D_80131870_copy;
    D_80131874 = info->D_80131874_copy;
    D_80131878 = info->D_80131878_copy;
    D_8013187C = info->D_8013187C_copy;
    OoT_sOcarinaDropInputTimer = info->OoT_sOcarinaDropInputTimer_copy;
    OoT_sPlayingStaff = info->OoT_sPlayingStaff_copy;
    sDisplayedStaff = info->sDisplayedStaff_copy;
    OoT_sRecordingStaff = info->OoT_sRecordingStaff_copy;
    OoT_sNotePlaybackVolume = info->OoT_sNotePlaybackVolume_copy;
    OoT_sNotePlaybackVibrato = info->OoT_sNotePlaybackVibrato_copy;
    sNotePlaybackTone = info->sNotePlaybackTone_copy;
    sNormalizedNotePlaybackTone = info->sNormalizedNotePlaybackTone_copy;
    sNormalizedNotePlaybackVolume = info->sNormalizedNotePlaybackVolume_copy;
    D_80130F68 = info->D_80130F68_copy;
    D_80130F4C = info->D_80130F4C_copy;
    D_8016BA04 = info->D_8016BA04_copy;
    sCurOcaStick = info->sCurOcaStick_copy;
}

void SaveState::SaveEffectData(void) {
    memcpy(&info->effectContextCopy, &OoT_sEffectContext, sizeof(EffectContext));
}

void SaveState::LoadEffectData(void) {
    memcpy(&OoT_sEffectContext, &info->effectContextCopy, sizeof(EffectContext));
}

void SaveState::SaveTransitionActors(void) {
    if (OoT_gPlayState != nullptr && OoT_gPlayState->transiActorCtx.list != nullptr) {
        info->transitionActorCount_copy = OoT_gPlayState->transiActorCtx.numActors;
        for (u32 i = 0; i < info->transitionActorCount_copy; i++) {
            info->transitionActorIds_copy[i] = OoT_gPlayState->transiActorCtx.list[i].id;
        }
    } else {
        info->transitionActorCount_copy = 0;
    }
}

void SaveState::LoadTransitionActors(void) {
    if (OoT_gPlayState != nullptr && OoT_gPlayState->transiActorCtx.list != nullptr) {
        u32 count = std::min<u32>(info->transitionActorCount_copy, OoT_gPlayState->transiActorCtx.numActors);
        for (u32 i = 0; i < count; i++) {
            OoT_gPlayState->transiActorCtx.list[i].id = info->transitionActorIds_copy[i];
        }
    }
}

extern "C" void ProcessSaveStateRequests(void) {
    OTRGlobals::Instance->gSaveStateMgr->ProcessSaveStateRequests();
}

void SaveStateMgr::SetCurrentSlot(unsigned int slot) {
    Ship::Context::GetInstance()->GetWindow()->GetGui()->GetGameOverlay()->TextDrawNotification(1.0f, true,
                                                                                                "slot %u set", slot);
    this->currentSlot = slot;
}

unsigned int SaveStateMgr::GetCurrentSlot(void) {
    return this->currentSlot;
}

void SaveStateMgr::ProcessSaveStateRequests(void) {
    while (!this->requests.empty()) {
        const auto& request = this->requests.front();

        switch (request.type) {
            case RequestType::SAVE:
                if (!this->states.contains(request.slot)) {
                    this->states[request.slot] =
                        std::make_shared<SaveState>(OTRGlobals::Instance->gSaveStateMgr, request.slot);
                }
                this->states[request.slot]->Save();
                Ship::Context::GetInstance()->GetWindow()->GetGui()->GetGameOverlay()->TextDrawNotification(
                    1.0f, true, "saved state %u", request.slot);
                break;
            case RequestType::LOAD:
                if (this->states.contains(request.slot)) {
                    this->states[request.slot]->Load();
                    Ship::Context::GetInstance()->GetWindow()->GetGui()->GetGameOverlay()->TextDrawNotification(
                        1.0f, true, "loaded state %u", request.slot);
                } else {
                    SPDLOG_ERROR("Invalid SaveState slot: {}", request.slot);
                }
                break;
                [[unlikely]] default
                    : SPDLOG_ERROR("Invalid SaveState request type: Unknown ({})", static_cast<int>(request.type));
                break;
        }
        this->requests.pop();
    }
}

SaveStateReturn SaveStateMgr::AddRequest(const SaveStateRequest request) {
    if (OoT_gPlayState == nullptr) {
        SPDLOG_ERROR("[SOH] Can not save or load a state outside of \"GamePlay\"");
        Ship::Context::GetInstance()->GetWindow()->GetGui()->GetGameOverlay()->TextDrawNotification(
            1.0f, true, "states not available here", request.slot);
        return SaveStateReturn::FAIL_WRONG_GAMESTATE;
    }

    switch (request.type) {
        case RequestType::SAVE:
            requests.push(request);
            return SaveStateReturn::SUCCESS;
        case RequestType::LOAD:
            if (states.contains(request.slot)) {
                requests.push(request);
                return SaveStateReturn::SUCCESS;
            } else {
                SPDLOG_ERROR("Invalid SaveState slot: {}", request.slot);
                Ship::Context::GetInstance()->GetWindow()->GetGui()->GetGameOverlay()->TextDrawNotification(
                    1.0f, true, "state slot %u empty", request.slot);
                return SaveStateReturn::FAIL_INVALID_SLOT;
            }
            [[unlikely]] default
                : SPDLOG_ERROR("Invalid SaveState request type: Unknown ({})", static_cast<int>(request.type));
            return SaveStateReturn::FAIL_BAD_REQUEST;
    }
}

void SaveState::Save(void) {
    std::unique_lock<std::mutex> Lock(audio.mutex);
    memcpy(&info->sysHeapCopy, OoT_gSystemHeap, SYSTEM_HEAP_SIZE /* sizeof(OoT_gSystemHeap) */);
    memcpy(&info->audioHeapCopy, OoT_gAudioHeap, AUDIO_HEAP_SIZE /* sizeof(gAudioContext) */);

    memcpy(&info->audioContextCopy, &gAudioContext, sizeof(AudioContext));
    memcpy(&info->gActiveSeqsCopy, OoT_gActiveSeqs, sizeof(info->gActiveSeqsCopy));
    BackupSeqScriptState();

    memcpy(info->gActiveSoundsCopy, gActiveSounds, sizeof(gActiveSounds));
    memcpy(&info->gSoundBankMutedCopy, gSoundBankMuted, sizeof(info->gSoundBankMutedCopy));

    info->D_801333F0_copy = D_801333F0;
    info->gAudioSfxSwapOff_copy = gAudioSfxSwapOff;

    memcpy(&info->gAudioSfxSwapSource_copy, gAudioSfxSwapSource, sizeof(info->gAudioSfxSwapSource_copy));
    memcpy(&info->gAudioSfxSwapTarget_copy, gAudioSfxSwapTarget, sizeof(info->gAudioSfxSwapTarget_copy));
    memcpy(&info->gAudioSfxSwapMode_copy, gAudioSfxSwapMode, sizeof(info->gAudioSfxSwapMode_copy));

    info->D_801755D0_copy = D_801755D0;

    memcpy(&info->saveContextCopy, &gSaveContext, sizeof(gSaveContext));
    memcpy(&info->gameInfoCopy, gGameInfo, sizeof(*gGameInfo));

    // Various static data
    SaveOverlayStaticData();
    SaveMiscCodeData();
    SaveEffectData();
    SaveTransitionActors();
}

void SaveState::Load(void) {
    std::unique_lock<std::mutex> Lock(audio.mutex);
    memcpy(OoT_gSystemHeap, &info->sysHeapCopy, SYSTEM_HEAP_SIZE);
    memcpy(OoT_gAudioHeap, &info->audioHeapCopy, AUDIO_HEAP_SIZE);

    memcpy(&gAudioContext, &info->audioContextCopy, sizeof(AudioContext));
    memcpy(OoT_gActiveSeqs, &info->gActiveSeqsCopy, sizeof(info->gActiveSeqsCopy));
    LoadSeqScriptState();

    memcpy(&gSaveContext, &info->saveContextCopy, sizeof(gSaveContext));
    memcpy(gGameInfo, &info->gameInfoCopy, sizeof(*gGameInfo));

    memcpy(gActiveSounds, info->gActiveSoundsCopy, sizeof(gActiveSounds));
    memcpy(gSoundBankMuted, &info->gSoundBankMutedCopy, sizeof(info->gSoundBankMutedCopy));
    D_801333F0 = info->D_801333F0_copy;
    gAudioSfxSwapOff = info->gAudioSfxSwapOff_copy;

    memcpy(gAudioSfxSwapSource, &info->gAudioSfxSwapSource_copy, sizeof(info->gAudioSfxSwapSource_copy));
    memcpy(gAudioSfxSwapTarget, &info->gAudioSfxSwapTarget_copy, sizeof(info->gAudioSfxSwapTarget_copy));
    memcpy(gAudioSfxSwapMode, &info->gAudioSfxSwapMode_copy, sizeof(info->gAudioSfxSwapMode_copy));

    // Various static data
    D_801755D0 = info->D_801755D0_copy;
    LoadOverlayStaticData();
    LoadMiscCodeData();
    LoadEffectData();
    LoadTransitionActors();
}

#ifdef RSBS_SINGLE_EXECUTABLE
void SaveState::SavePlainBlocksForTest(void) {
    SaveOverlayStaticData();
    SaveMiscCodeData();
    SaveEffectData();
    SaveTransitionActors();
}

void SaveState::LoadPlainBlocksForTest(void) {
    LoadOverlayStaticData();
    LoadMiscCodeData();
    LoadEffectData();
    LoadTransitionActors();
}

extern "C" {
void* OoT_SaveState_TestCreate(void) {
    return new SaveState(nullptr, 0);
}

void OoT_SaveState_TestDestroy(void* state) {
    delete static_cast<SaveState*>(state);
}

void OoT_SaveState_TestSavePlainBlocks(void* state) {
    static_cast<SaveState*>(state)->SavePlainBlocksForTest();
}

void OoT_SaveState_TestLoadPlainBlocks(void* state) {
    static_cast<SaveState*>(state)->LoadPlainBlocksForTest();
}
}
#endif
