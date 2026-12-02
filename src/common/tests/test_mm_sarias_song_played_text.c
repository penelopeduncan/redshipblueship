/**
 * @file test_mm_sarias_song_played_text.c
 * @brief Locks for #1587 stage S: under the frozen Shared Saria's Song rule,
 *        playing Saria's Song in Majora's Mask shows OoTMM's "You played Saria's
 *        Song!" (the name in green) in 0x1B78's box, not MM's empty 0x1B77; plays
 *        no fanfare; and starts the tune as sub-BGM when that text closes
 *        (src/common/mm_warp_song_play.{h,c}, the Combo_MMSariasSong_* helpers;
 *        MM's MM_SariasSongMM_* in games/mm/2s2h/Rando/WarpSongsMM.cpp; the call
 *        sites in z_message.c and SariasSongHint.cpp). The operator's rulings Q1
 *        and Q2 (2026-12-01) name the SHARED song only: an unshared or solo MM
 *        Saria's Song keeps 2Ship's behaviour.
 *
 * ONE ROM-FREE ROW (redship tier, generating nothing; the display-free shared
 * context is brought up first, as mm-sun-song-played-text does):
 *
 *   mm-saria-song-played-text (CTest MMSariaSongPlayedText):
 *     T1 the pure helpers: (state 5, shared) alone is a shared Saria's Song over
 *        0..0x1FF x {unshared, shared}; its text is exactly
 *        "You played %gSaria's Song%w!"; a buffer one byte short, a zero length
 *        and NULL are refused with "" left behind; 0x1B72 + 5 is 0x1B77. Catches
 *        a lost rule gate (the unshared copy would change), a wrong colour or
 *        wording, and a truncated text.
 *     T2 MM's helpers over a stand-in play state and message table
 *        (games/mm/2s2h/mm_sarias_song_played_text_test.cpp, legs S1-S4): the
 *        custom id, the armed text with 0x1B78's header, the bytes the OnOpenText
 *        hook loads, and every state left on 0x1B72 + state with the rule off,
 *        with only the Sun's rule, with nothing frozen, and (shared) for every
 *        other song.
 *     T3 the seams, by source anchor:
 *        - MM_Message_DrawMain's DISPLAY_SONG_PLAYED_TEXT_BEGIN: the warp branch,
 *          the Sun's branch, then the Saria branch continuing to
 *          MM_SariasSongMM_PlayedTextId, then the #endif, the scarecrow arm and
 *          the plain 0x1B72 + songPlayed arm, in that order.
 *        - Its SETUP_DISPLAY_SONG_PLAYED: the fanfare's condition carries the
 *          `&& !MM_SariasSongMM_IsPlayedState(...)` guard before the fanfare call
 *          (decision D1: no fanfare under the rule).
 *        - SariasSongHint.cpp's TEXT_CLOSING hook (the region from its
 *          COND_VB_SHOULD to the OnOpenText hook): the shared branch, the Saria
 *          guard, the sub-BGM call and the early return, all before the unshared
 *          redirect; the call appears exactly once in the file; the sink's
 *          production default is Audio_PlaySubBgm.
 *        Red if a branch, the guard or the call is removed or moved, or if a copy
 *        of the call is added outside the shared branch. The music's call itself
 *        is driven by mm-shared-saria-hooks (leg 4, 4b); a live drive of the text
 *        and the audio players is int-mm-shared-sun-saria (the integration tier).
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE (compiled as C++)
 * after test_mm_suns_song_played_text.c and test_mm_warp_song_play.c, whose
 * anonymous-namespace source readers (MwpReadSource, MwpFunctionBody, MwpRegion,
 * MwpInOrder) it reuses. Helpers carry the Msap prefix.
 */

#include "../mm_warp_song_play.h"
#include "../test_runner.h"

#include <cstdio>
#include <cstring>
#include <string>

#ifdef __cplusplus
extern "C" {
#endif
// games/mm/2s2h/mm_sarias_song_played_text_test.cpp
int MM_SariasSongPlayedText_RunHeadless(void);
#ifdef __cplusplus
}
#endif

static int sMsapFailures;

#define MSAP_CHECK(cond, ...)                                      \
    do {                                                           \
        if (!(cond)) {                                             \
            printf("[TEST] FAIL (mm-saria-song-played-text): ");   \
            printf(__VA_ARGS__);                                   \
            printf("  [%s] (%s:%d)\n", #cond, __FILE__, __LINE__); \
            sMsapFailures++;                                       \
        }                                                          \
    } while (0)

namespace {

/** How many times @p needle occurs in @p hay (non-overlapping). */
static size_t MsapCount(const std::string& hay, const char* needle) {
    const size_t n = strlen(needle);
    if (n == 0) {
        return 0;
    }
    size_t count = 0;
    for (size_t at = hay.find(needle); at != std::string::npos; at = hay.find(needle, at + n)) {
        count++;
    }
    return count;
}

void MsapCheckPure() {
    for (unsigned state = 0; state < 0x200u; state++) {
        MSAP_CHECK(!Combo_MMSariasSong_IsPlayedState(state, false),
                   "T1: Combo_MMSariasSong_IsPlayedState(%u, unshared) is true: the unshared copy would change\n",
                   state);
        MSAP_CHECK(Combo_MMSariasSong_IsPlayedState(state, true) == (state == 5u),
                   "T1: Combo_MMSariasSong_IsPlayedState(%u, shared) is not true for 5 alone\n", state);
    }
    MSAP_CHECK(RSBS_MMSARIA_SONG_STATE == 5u && RSBS_MMSUN_TEXT_VANILLA_BASE + RSBS_MMSARIA_SONG_STATE == 0x1B77u,
               "T1: Saria's Song's vanilla text is not 0x1B72 + 5 = 0x1B77\n");

    const char* const want = "You played %gSaria's Song%w!";
    const size_t wantLen = strlen(want);
    char out[64];
    MSAP_CHECK(Combo_MMSariasSong_PlayedText(out, sizeof(out)) == (int)wantLen && strcmp(out, want) == 0,
               "T1: Saria's Song's text is \"%s\", want \"%s\"\n", out, want);
    char exact[64];
    MSAP_CHECK(Combo_MMSariasSong_PlayedText(exact, wantLen + 1) == (int)wantLen && strcmp(exact, want) == 0,
               "T1: a buffer of exactly the text's size is refused\n");
    char shortBuf[64];
    shortBuf[0] = 'x';
    MSAP_CHECK(Combo_MMSariasSong_PlayedText(shortBuf, wantLen) == -1 && shortBuf[0] == '\0',
               "T1: a buffer one byte short is not refused with \"\" left behind\n");
    char untouched = 'x';
    MSAP_CHECK(Combo_MMSariasSong_PlayedText(&untouched, 0) == -1 && untouched == 'x',
               "T1: a zero-length buffer is written or accepted\n");
    MSAP_CHECK(Combo_MMSariasSong_PlayedText(NULL, sizeof(out)) == -1, "T1: a NULL buffer is accepted\n");
}

void MsapCheckAnchors() {
    const std::string message = MwpReadSource("games/mm/src/code/z_message.c");
    if (message.empty()) {
        MSAP_CHECK(false, "T3: games/mm/src/code/z_message.c could not be read (RSBS_SOURCE_DIR)\n");
        return;
    }
    const std::string drawMain = MwpFunctionBody(message, "void MM_Message_DrawMain(PlayState* play, Gfx** gfxP)");
    const std::string textBegin =
        MwpRegion(drawMain, "case MSGMODE_DISPLAY_SONG_PLAYED_TEXT_BEGIN:", "case MSGMODE_16:");
    MSAP_CHECK(MwpInOrder(textBegin,
                          { "#ifdef RSBS_SINGLE_EXECUTABLE", "if (MM_WarpSongMM_IsStaffState(msgCtx->songPlayed)) {",
                            "} else if (MM_SunsSongMM_IsPlayedState(msgCtx->songPlayed)) {",
                            "MM_Message_ContinueTextbox(play, MM_SunsSongMM_PlayedTextId(msgCtx->songPlayed));",
                            "} else if (MM_SariasSongMM_IsPlayedState(msgCtx->songPlayed)) {",
                            "MM_Message_ContinueTextbox(play, MM_SariasSongMM_PlayedTextId(msgCtx->songPlayed));",
                            "} else", "#endif", "if (msgCtx->songPlayed == OCARINA_SONG_SCARECROW_SPAWN) {",
                            "MM_Message_ContinueTextbox(play, 0x1B72 + msgCtx->songPlayed);" }),
               "T3: MSGMODE_DISPLAY_SONG_PLAYED_TEXT_BEGIN in MM_Message_DrawMain does not take a shared Saria's "
               "Song after the warp songs and the Sun's Song and before the scarecrow and plain 0x1B72 + song arms, "
               "inside the RSBS_SINGLE_EXECUTABLE block\n");
    const std::string setup =
        MwpRegion(drawMain, "case MSGMODE_SETUP_DISPLAY_SONG_PLAYED:", "case MSGMODE_DISPLAY_SONG_PLAYED_TEXT_BEGIN:");
    MSAP_CHECK(
        MwpInOrder(setup, { "AudioOcarina_SetPlaybackSong((u8)msgCtx->songPlayed + 1, 1);",
                            "if (msgCtx->songPlayed != OCARINA_SONG_SCARECROW_SPAWN", "#ifdef RSBS_SINGLE_EXECUTABLE",
                            "&& !MM_SariasSongMM_IsPlayedState(msgCtx->songPlayed)", "#endif",
                            "sOcarinaSongFanfares[msgCtx->songPlayed]" }),
        "T3: SETUP_DISPLAY_SONG_PLAYED in MM_Message_DrawMain does not skip the fanfare for a shared Saria's "
        "Song (decision D1) inside the RSBS_SINGLE_EXECUTABLE block\n");

    const std::string hint = MwpReadSource("games/mm/2s2h/Rando/MiscBehavior/SariasSongHint.cpp");
    if (hint.empty()) {
        MSAP_CHECK(false, "T3: games/mm/2s2h/Rando/MiscBehavior/SariasSongHint.cpp could not be read\n");
        return;
    }
    const std::string closing =
        MwpRegion(hint, "COND_VB_SHOULD(VB_MSG_CAPTURE_MSGMODE_TEXT_CLOSING_OCARINA_ACTION", "COND_ID_HOOK(OnOpenText");
    MSAP_CHECK(!closing.empty(), "T3: SariasSongHint.cpp's TEXT_CLOSING hook region could not be cut\n");
    MSAP_CHECK(
        MwpInOrder(closing, { "if (RsbsSariasSongShared()) {", "if (MM_sLastPlayedSong == OCARINA_SONG_SARIAS) {",
                              "sRsbsSariaSubBgm(NA_BGM_SARIAS_SONG);", "va_end(args);", "return;",
                              "MessageContext* msgCtx = &MM_gPlayState->msgCtx;",
                              "MM_Message_StartTextbox(MM_gPlayState, 0x1B95, NULL);" }),
        "T3: SariasSongHint.cpp's TEXT_CLOSING hook does not start the tune inside its shared branch, "
        "guarded on Saria's Song, before the early return and the unshared redirect\n");
    MSAP_CHECK(MsapCount(hint, "sRsbsSariaSubBgm(NA_BGM_SARIAS_SONG)") == 1,
               "T3: SariasSongHint.cpp starts the tune %u time(s), want exactly 1 (in the shared branch)\n",
               (unsigned)MsapCount(hint, "sRsbsSariaSubBgm(NA_BGM_SARIAS_SONG)"));
    MSAP_CHECK(MsapCount(hint, "static void (*sRsbsSariaSubBgm)(u16) = Audio_PlaySubBgm;") == 1,
               "T3: SariasSongHint.cpp's sub-BGM sink does not default to the real Audio_PlaySubBgm\n");
}

} // namespace

TestResult MMSariasSongPlayedText_Run(void) {
    sMsapFailures = 0;
    MsapCheckPure();
    MSAP_CHECK(MM_SariasSongPlayedText_RunHeadless() == 0, "T2: MM's half failed (its FAIL line is above)\n");
    MsapCheckAnchors();
    if (sMsapFailures != 0) {
        printf("[TEST] FAIL (mm-saria-song-played-text): %d failure(s)\n", sMsapFailures);
        return TEST_FAIL;
    }
    printf("[TEST] PASS: mm-saria-song-played-text\n");
    return TEST_PASS;
}
