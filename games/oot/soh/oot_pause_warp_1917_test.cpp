/**
 * @file oot_pause_warp_1917_test.cpp
 * ROM-free, display-free lock for the #1928 Pause Warp backport (SoH 1a8528752,
 * upstream PR 7261). CTest label "redship", row OoTPauseWarp1917 in
 * CMake/SingleExecutable.cmake, dispatch "oot-pause-warp-1917" in
 * src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. Finds PauseWarp.cpp's registrar in ShipInit's map under "*"
 * and under CVAR_ENHANCEMENT("PauseWarp"), diffs the hook maps before and after
 * enabling the key to isolate Pause Warp's own std::function handlers, then
 * drives those handlers on a zeroed static PlayState/Player/SaveContext.
 *
 * THE LEGS.
 *   PW0: registrar count under "*" and PauseWarp key, and one new hook in each
 *        expected map/bucket (fails and skips PW1-PW7 if any is missing).
 *   PW1: TEXT_CANNOT_PLAY_OCARINA_MSG differs from all four Song of Soaring
 *        text ids and adds nothing to RSBS_OOT_TEXT_SOARING_CONFIRM.
 *   PW2: OnOpenText builds the English "Can't play the Ocarina here!" message
 *        into msgCtx.font.msgBuf and sets loadFromMessageTable = false.
 *   PW3: L/Z page-arrow cursor position does not close pause; A on Minuet
 *        closes pause (state == 0x12) without playing or locking Link yet.
 *   PW4: 3 airborne frames with VB_OVERRIDE_BUTTON_ITEM_USED fired do not start
 *        playback.
 *   PW5: 2 grounded frames without VB_OVERRIDE_BUTTON_ITEM_USED do not start
 *        playback (5 refused frames total; never triggers the ROM-dependent 6th).
 *   PW6: OnSceneInit(0) clears the pending retry so a grounded frame with VB
 *        fired no longer starts playback.
 *   PW7: A on Minuet arms the retry: five refused frames open nothing and the
 *        sixth opens the custom "Can't play" box (msgMode TEXT_START). Scratch
 *        polyOpa and textbox buffers take what OoT_Message_OpenText writes: its
 *        texture invalidations and the box background's path.
 *
 * PW4-PW6 can go red only by a crash: a started warp reaches
 * OoT_Message_StartTextbox for a table message, which needs the ROM's message
 * table and, in their zeroed PlayState, writes through a NULL gfxCtx.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory>
// under C++ (see oot_shared_kokiri_sword_test.cpp).
#include <z64.h>
#include "variables.h"
#include "macros.h"

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/custom-message/CustomMessageTypes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "warp_song_soaring_map.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

extern "C" {
extern PlayState* OoT_gPlayState;
}

namespace {

int sPw1917Failures = 0;

#define PW1917_CHECK(cond, ...)                            \
    do {                                                   \
        if (!(cond)) {                                     \
            printf("[TEST] FAIL (oot-pause-warp-1917): "); \
            printf(__VA_ARGS__);                           \
            printf(" (%s:%d)\n", __FILE__, __LINE__);      \
            sPw1917Failures++;                             \
        }                                                  \
    } while (0)

const char* const kPw1917Key = CVAR_ENHANCEMENT("PauseWarp");
const char* const kPw1917File = "PauseWarp.cpp";
constexpr u16 kPw1917SentinelSong = 0xFFFF;

// File-static: PlayState, Player and SaveContext are large; every leg re-zeroes.
PlayState sPw1917Play;
Player sPw1917Player;
GameInfo sPw1917GameInfo;
SaveContext sPw1917SavedCtx;
GraphicsContext sPw1917GfxCtx;
Gfx sPw1917GfxBuf[256];      // OoT_Message_OpenText invalidates 120 font textures
char sPw1917TextboxBuf[256]; // and copies the box background's texture path here

GameInteractor::OnKaleidoUpdate::fn sPw1917KaleidoHook;
GameInteractor::OnGameFrameUpdate::fn sPw1917FrameHook;
GameInteractor::OnSceneInit::fn sPw1917SceneInitHook;
GameInteractor::OnOpenText::fn sPw1917OpenTextHook;

bool Pw1917IsSite(const ShipInitEntry& entry, const char* want) {
    const std::string file = entry.registeredAt.file_name();
    const size_t n = strlen(want);
    if (file.size() < n || file.compare(file.size() - n, n, want) != 0) {
        return false;
    }
    return file.size() == n || file[file.size() - n - 1] == '/' || file[file.size() - n - 1] == '\\';
}

int Pw1917CountRegistrars(const char* key, const char* file) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (Pw1917IsSite(entry, file)) {
            found++;
        }
    }
    return found;
}

void Pw1917RunRegistrar(const char* key, const char* file) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (Pw1917IsSite(entry, file)) {
            entry.initFunc();
        }
    }
}

void Pw1917SetKey(bool on) {
    if (on) {
        CVarSetInteger(kPw1917Key, 1);
    } else {
        CVarClear(kPw1917Key);
    }
}

template <typename Map> std::set<HOOK_ID> Pw1917SnapshotKeys(const Map& hooks) {
    std::set<HOOK_ID> keys;
    for (const auto& kv : hooks) {
        keys.insert(kv.first);
    }
    return keys;
}

template <typename Buckets> std::set<HOOK_ID> Pw1917SnapshotBucketKeys(const Buckets& buckets, int32_t id) {
    auto it = buckets.find(id);
    if (it == buckets.end()) {
        return {};
    }
    return Pw1917SnapshotKeys(it->second);
}

template <typename Map, typename Fn>
size_t Pw1917FindNewHooks(const Map& hooks, const std::set<HOOK_ID>& before, Fn* outFn) {
    size_t count = 0;
    for (const auto& kv : hooks) {
        if (before.find(kv.first) == before.end()) {
            if (outFn != nullptr) {
                *outFn = kv.second;
            }
            count++;
        }
    }
    return count;
}

template <typename Buckets, typename Fn>
size_t Pw1917FindNewBucketHooks(const Buckets& buckets, int32_t id, const std::set<HOOK_ID>& before, Fn* outFn) {
    auto it = buckets.find(id);
    if (it == buckets.end()) {
        return 0;
    }
    return Pw1917FindNewHooks(it->second, before, outFn);
}

void Pw1917ResetState(void) {
    memset(&sPw1917Play, 0, sizeof(sPw1917Play));
    memset(&sPw1917Player, 0, sizeof(sPw1917Player));
    memset(&gSaveContext, 0, sizeof(gSaveContext));

    sPw1917Play.actorCtx.actorLists[ACTORCAT_PLAYER].head = &sPw1917Player.actor;
    sPw1917Play.interfaceCtx.unk_1F0 = DO_ACTION_NONE;
    sPw1917Play.msgCtx.lastPlayedSong = kPw1917SentinelSong;

    gSaveContext.fileNum = 0;
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.language = LANGUAGE_ENG;
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    gSaveContext.inventory.items[SLOT_OCARINA] = ITEM_OCARINA_FAIRY;
    gSaveContext.inventory.questItems |= OoT_gBitFlags[QUEST_SONG_MINUET];
}

void Pw1917FireItemButtonsVb(void) {
    s32 btn = 0;
    s32 item = ITEM_NONE;
    GameInteractor_Should(VB_OVERRIDE_BUTTON_ITEM_USED, true, &btn, &sPw1917Player, &item);
}

void Pw1917RunLegs(void) {
    PW1917_CHECK(Pw1917CountRegistrars("*", kPw1917File) == 1,
                 "PW0: PauseWarp.cpp boot registrar not in ShipInit map exactly once");
    PW1917_CHECK(Pw1917CountRegistrars(kPw1917Key, kPw1917File) == 1,
                 "PW0: PauseWarp.cpp registrar does not re-run on %s", kPw1917Key);
    if (sPw1917Failures != 0) {
        return;
    }

    Pw1917SetKey(false);
    Pw1917RunRegistrar(kPw1917Key, kPw1917File);

    const std::set<HOOK_ID> kaleidoBefore =
        Pw1917SnapshotKeys(GameInteractor::RegisteredGameHooks<GameInteractor::OnKaleidoUpdate>::functions);
    const std::set<HOOK_ID> frameBefore =
        Pw1917SnapshotKeys(GameInteractor::RegisteredGameHooks<GameInteractor::OnGameFrameUpdate>::functions);
    const std::set<HOOK_ID> sceneBefore =
        Pw1917SnapshotKeys(GameInteractor::RegisteredGameHooks<GameInteractor::OnSceneInit>::functions);
    const std::set<HOOK_ID> openTextCannotPlayBefore = Pw1917SnapshotBucketKeys(
        GameInteractor::RegisteredGameHooks<GameInteractor::OnOpenText>::functionsForID, TEXT_CANNOT_PLAY_OCARINA_MSG);
    const std::set<HOOK_ID> openTextSoaringBefore = Pw1917SnapshotBucketKeys(
        GameInteractor::RegisteredGameHooks<GameInteractor::OnOpenText>::functionsForID, RSBS_OOT_TEXT_SOARING_CONFIRM);
    const std::set<HOOK_ID> vbBefore =
        Pw1917SnapshotBucketKeys(GameInteractor::RegisteredGameHooks<GameInteractor::OnVanillaBehavior>::functionsForID,
                                 VB_OVERRIDE_BUTTON_ITEM_USED);

    Pw1917SetKey(true);
    Pw1917RunRegistrar(kPw1917Key, kPw1917File);

    const size_t kaleidoNew =
        Pw1917FindNewHooks(GameInteractor::RegisteredGameHooks<GameInteractor::OnKaleidoUpdate>::functions,
                           kaleidoBefore, &sPw1917KaleidoHook);
    const size_t frameNew =
        Pw1917FindNewHooks(GameInteractor::RegisteredGameHooks<GameInteractor::OnGameFrameUpdate>::functions,
                           frameBefore, &sPw1917FrameHook);
    const size_t sceneNew =
        Pw1917FindNewHooks(GameInteractor::RegisteredGameHooks<GameInteractor::OnSceneInit>::functions, sceneBefore,
                           &sPw1917SceneInitHook);
    const size_t openTextCannotPlayNew =
        Pw1917FindNewBucketHooks(GameInteractor::RegisteredGameHooks<GameInteractor::OnOpenText>::functionsForID,
                                 TEXT_CANNOT_PLAY_OCARINA_MSG, openTextCannotPlayBefore, &sPw1917OpenTextHook);
    const size_t vbNew = Pw1917FindNewBucketHooks(
        GameInteractor::RegisteredGameHooks<GameInteractor::OnVanillaBehavior>::functionsForID,
        VB_OVERRIDE_BUTTON_ITEM_USED, vbBefore, static_cast<GameInteractor::OnVanillaBehavior::fn*>(nullptr));
    const size_t openTextSoaringNew = Pw1917FindNewBucketHooks(
        GameInteractor::RegisteredGameHooks<GameInteractor::OnOpenText>::functionsForID, RSBS_OOT_TEXT_SOARING_CONFIRM,
        openTextSoaringBefore, static_cast<GameInteractor::OnOpenText::fn*>(nullptr));

    PW1917_CHECK(kaleidoNew == 1, "PW0: expected 1 new OnKaleidoUpdate hook, got %zu", kaleidoNew);
    PW1917_CHECK(frameNew == 1, "PW0: expected 1 new OnGameFrameUpdate hook, got %zu", frameNew);
    PW1917_CHECK(sceneNew == 1, "PW0: expected 1 new OnSceneInit hook, got %zu", sceneNew);
    PW1917_CHECK(openTextCannotPlayNew == 1, "PW0: expected 1 new OnOpenText hook for cannot-play, got %zu",
                 openTextCannotPlayNew);
    PW1917_CHECK(vbNew == 1, "PW0: expected 1 new VB_OVERRIDE_BUTTON_ITEM_USED hook, got %zu", vbNew);
    if (sPw1917Failures != 0) {
        return;
    }

    // PW1: TEXT_CANNOT_PLAY_OCARINA_MSG stays off Song of Soaring's ids.
    const uint16_t cannotPlayId = static_cast<uint16_t>(TEXT_CANNOT_PLAY_OCARINA_MSG);
    PW1917_CHECK(cannotPlayId != static_cast<uint16_t>(RSBS_OOT_TEXT_SOARING_PLAYED),
                 "PW1: TEXT_CANNOT_PLAY_OCARINA_MSG collides with RSBS_OOT_TEXT_SOARING_PLAYED");
    PW1917_CHECK(cannotPlayId != static_cast<uint16_t>(RSBS_OOT_TEXT_SOARING_NO_STATUES),
                 "PW1: TEXT_CANNOT_PLAY_OCARINA_MSG collides with RSBS_OOT_TEXT_SOARING_NO_STATUES");
    PW1917_CHECK(cannotPlayId != static_cast<uint16_t>(RSBS_OOT_TEXT_SOARING_CHOOSER),
                 "PW1: TEXT_CANNOT_PLAY_OCARINA_MSG collides with RSBS_OOT_TEXT_SOARING_CHOOSER");
    PW1917_CHECK(cannotPlayId != static_cast<uint16_t>(RSBS_OOT_TEXT_SOARING_CONFIRM),
                 "PW1: TEXT_CANNOT_PLAY_OCARINA_MSG collides with RSBS_OOT_TEXT_SOARING_CONFIRM");
    PW1917_CHECK(openTextSoaringNew == 0, "PW1: PauseWarp registered %zu hook(s) on RSBS_OOT_TEXT_SOARING_CONFIRM",
                 openTextSoaringNew);

    // PW2: OnOpenText builds the "Can't play" text instead of reading the table.
    Pw1917ResetState();
    uint16_t textId = TEXT_CANNOT_PLAY_OCARINA_MSG;
    bool loadFromMessageTable = true;
    sPw1917OpenTextHook(&textId, &loadFromMessageTable);
    PW1917_CHECK(!loadFromMessageTable, "PW2: loadFromMessageTable remained true");
    PW1917_CHECK(sPw1917Play.msgCtx.msgLength > 0, "PW2: msgLength was %d, expected > 0", sPw1917Play.msgCtx.msgLength);
    const size_t msgLen = (sPw1917Play.msgCtx.msgLength > 0 &&
                           static_cast<size_t>(sPw1917Play.msgCtx.msgLength) <= sizeof(sPw1917Play.msgCtx.font.msgBuf))
                              ? static_cast<size_t>(sPw1917Play.msgCtx.msgLength)
                              : 0;
    const std::string builtMsg(sPw1917Play.msgCtx.font.msgBuf, msgLen);
    PW1917_CHECK(builtMsg.find("Ocarina here!") != std::string::npos,
                 "PW2: built message did not contain \"Ocarina here!\"");

    // PW3: L/Z does not fire; A on a song closes pause and arms retry without warping at once.
    Pw1917ResetState();
    sPw1917Play.pauseCtx.state = 6;
    sPw1917Play.pauseCtx.pageIndex = PAUSE_QUEST;
    sPw1917Play.pauseCtx.cursorPoint[PAUSE_QUEST] = QUEST_SONG_MINUET;
    sPw1917Play.state.input[0].press.button = BTN_A;

    sPw1917Play.pauseCtx.cursorSpecialPos = PAUSE_CURSOR_PAGE_LEFT;
    sPw1917KaleidoHook();
    PW1917_CHECK(sPw1917Play.pauseCtx.state == 6, "PW3(a): L/Z arrow cursor changed pauseCtx.state to 0x%X",
                 sPw1917Play.pauseCtx.state);

    sPw1917Play.pauseCtx.cursorSpecialPos = 0;
    sPw1917KaleidoHook();
    PW1917_CHECK(sPw1917Play.pauseCtx.state == 0x12, "PW3(b): expected pauseCtx.state == 0x12, got 0x%X",
                 sPw1917Play.pauseCtx.state);
    PW1917_CHECK(sPw1917Play.msgCtx.lastPlayedSong == kPw1917SentinelSong,
                 "PW3(b): playback started immediately (lastPlayedSong=0x%X)", sPw1917Play.msgCtx.lastPlayedSong);
    PW1917_CHECK(sPw1917Play.msgCtx.msgMode == MSGMODE_NONE, "PW3(b): msgMode became %d", sPw1917Play.msgCtx.msgMode);
    PW1917_CHECK(sPw1917Player.csAction == 0, "PW3(b): csAction became %u", sPw1917Player.csAction);

    // PW4: No warp mid-air (3 frames with VB fired while bgCheckFlags == 0).
    sPw1917Play.pauseCtx.state = 0;
    sPw1917Player.actor.bgCheckFlags = 0;
    for (int i = 0; i < 3; i++) {
        ++sPw1917Play.gameplayFrames;
        Pw1917FireItemButtonsVb();
        sPw1917FrameHook();
        PW1917_CHECK(sPw1917Play.msgCtx.lastPlayedSong == kPw1917SentinelSong && sPw1917Player.csAction == 0,
                     "PW4(frame %d): mid-air warp started (lastPlayedSong=0x%X, csAction=%u)", i + 1,
                     sPw1917Play.msgCtx.lastPlayedSong, sPw1917Player.csAction);
    }

    // PW5: No warp when grounded unless the game read item buttons this frame (2 frames, 5 refused total).
    sPw1917Player.actor.bgCheckFlags = 1;
    for (int i = 0; i < 2; i++) {
        ++sPw1917Play.gameplayFrames;
        sPw1917FrameHook();
        PW1917_CHECK(sPw1917Play.msgCtx.lastPlayedSong == kPw1917SentinelSong && sPw1917Player.csAction == 0,
                     "PW5(frame %d): warp started without VB (lastPlayedSong=0x%X, csAction=%u)", i + 1,
                     sPw1917Play.msgCtx.lastPlayedSong, sPw1917Player.csAction);
    }

    // PW6: A scene init drops the pending retry so a grounded frame with VB fired no longer starts playback.
    sPw1917SceneInitHook(0);
    ++sPw1917Play.gameplayFrames;
    Pw1917FireItemButtonsVb();
    sPw1917FrameHook();
    PW1917_CHECK(sPw1917Play.msgCtx.lastPlayedSong == kPw1917SentinelSong && sPw1917Player.csAction == 0,
                 "PW6: OnSceneInit did not drop pending retry (lastPlayedSong=0x%X, csAction=%u)",
                 sPw1917Play.msgCtx.lastPlayedSong, sPw1917Player.csAction);

    // PW7: A on a song arms the retry; with no frame able to play, the sixth opens the "Can't play" box.
    Pw1917ResetState();
    memset(&sPw1917GfxCtx, 0, sizeof(sPw1917GfxCtx));
    sPw1917GfxCtx.polyOpa.size = sizeof(sPw1917GfxBuf);
    sPw1917GfxCtx.polyOpa.bufp = sPw1917GfxBuf;
    sPw1917GfxCtx.polyOpa.p = sPw1917GfxBuf;
    sPw1917GfxCtx.polyOpa.d = sPw1917GfxBuf + ARRAY_COUNT(sPw1917GfxBuf);
    sPw1917Play.state.gfxCtx = &sPw1917GfxCtx;
    sPw1917Play.msgCtx.textboxSegment = sPw1917TextboxBuf;
    sPw1917Play.pauseCtx.state = 6;
    sPw1917Play.pauseCtx.pageIndex = PAUSE_QUEST;
    sPw1917Play.pauseCtx.cursorPoint[PAUSE_QUEST] = QUEST_SONG_MINUET;
    sPw1917Play.state.input[0].press.button = BTN_A;
    sPw1917KaleidoHook();
    PW1917_CHECK(sPw1917Play.pauseCtx.state == 0x12, "PW7: expected pauseCtx.state == 0x12, got 0x%X",
                 sPw1917Play.pauseCtx.state);
    sPw1917Play.state.input[0].press.button = 0;
    sPw1917Play.pauseCtx.state = 0;
    sPw1917Player.actor.bgCheckFlags = 0;
    for (int i = 0; i < 5; i++) {
        ++sPw1917Play.gameplayFrames;
        sPw1917FrameHook();
        PW1917_CHECK(sPw1917Play.msgCtx.msgMode == MSGMODE_NONE, "PW7(frame %d): msgMode became %d early", i + 1,
                     sPw1917Play.msgCtx.msgMode);
    }
    ++sPw1917Play.gameplayFrames;
    sPw1917FrameHook();
    PW1917_CHECK(sPw1917Play.msgCtx.msgMode == MSGMODE_TEXT_START,
                 "PW7: retry not armed: 6th refused frame left msgMode %d, expected MSGMODE_TEXT_START",
                 sPw1917Play.msgCtx.msgMode);
    PW1917_CHECK(sPw1917Play.msgCtx.textId == TEXT_CANNOT_PLAY_OCARINA_MSG, "PW7: textId 0x%X, expected 0x%X",
                 sPw1917Play.msgCtx.textId, static_cast<unsigned>(TEXT_CANNOT_PLAY_OCARINA_MSG));
    PW1917_CHECK(sPw1917Play.msgCtx.lastPlayedSong == kPw1917SentinelSong && sPw1917Player.csAction == 0,
                 "PW7: refused retry started playback (lastPlayedSong=0x%X, csAction=%u)",
                 sPw1917Play.msgCtx.lastPlayedSong, sPw1917Player.csAction);
    // One closed-box frame lets PauseWarp_FadeCannotPlay drop its active flag before cleanup.
    sPw1917Play.msgCtx.msgMode = MSGMODE_NONE;
    ++sPw1917Play.gameplayFrames;
    sPw1917FrameHook();
}

} // namespace

extern "C" int OoT_PauseWarp1917_RunHeadless(void) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    PlayState* const prevPlay = OoT_gPlayState;
    GameInfo* const prevGameInfo = gGameInfo;
    sPw1917SavedCtx = gSaveContext;
    const int savedKey = CVarGetInteger(kPw1917Key, 0);

    sPw1917KaleidoHook = nullptr;
    sPw1917FrameHook = nullptr;
    sPw1917SceneInitHook = nullptr;
    sPw1917OpenTextHook = nullptr;

    Context_SetCurrentGame(GAME_OOT);
    OoT_gPlayState = &sPw1917Play;
    memset(&sPw1917GameInfo, 0, sizeof(sPw1917GameInfo));
    gGameInfo = &sPw1917GameInfo;
    sPw1917Failures = 0;

    Pw1917RunLegs();

    if (sPw1917SceneInitHook != nullptr) {
        sPw1917SceneInitHook(0);
    }
    if (savedKey != 0) {
        CVarSetInteger(kPw1917Key, savedKey);
    } else {
        CVarClear(kPw1917Key);
    }
    Pw1917RunRegistrar(kPw1917Key, kPw1917File);
    Pw1917RunRegistrar("*", kPw1917File);

    gSaveContext = sPw1917SavedCtx;
    OoT_gPlayState = prevPlay;
    gGameInfo = prevGameInfo;
    Context_SetCurrentGame(prevGame);

    if (sPw1917Failures != 0) {
        printf("[TEST] FAIL (oot-pause-warp-1917): %d failure(s)\n", sPw1917Failures);
        return 1;
    }
    printf("[TEST] oot-pause-warp-1917: PASS\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
