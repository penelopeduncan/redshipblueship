/**
 * @file mm_sarias_song_played_text_test.cpp
 * Majora's Mask's half of the ROM-free row mm-saria-song-played-text (CTest
 * MMSariaSongPlayedText, redship tier, generating nothing; #1587 stage S). The
 * row's common half and the z_message.c / SariasSongHint.cpp anchors are
 * src/common/tests/test_mm_sarias_song_played_text.c; the dispatch is
 * src/common/test_runner.cpp.
 *
 * Over a zeroed stand-in play state whose message table holds a stand-in 0x1B78
 * (MM's "You played the Song of Time!" header: box 3, top, no icon) and a stand-in
 * 0x1B77 (MM's empty Saria's Song entry: box 0, bottom, icon 15), with the combo
 * record frozen as mm-shared-saria-hooks freezes it, it calls the helpers
 * z_message.c's SETUP_DISPLAY_SONG_PLAYED and DISPLAY_SONG_PLAYED_TEXT_BEGIN call:
 *   S1 shared (the record frozen with RSBS_XITEM2_SHARED_SONG_SARIAS):
 *      MM_SariasSongMM_IsPlayedState is true for state 5 alone (0..0x1FF).
 *   S2 MM_SariasSongMM_PlayedTextId(5) returns CUSTOM_MESSAGE_ID and leaves OoTMM's
 *      text "You played %gSaria's Song%w!" in activeCustomMessage with 0x1B78's
 *      header, not 0x1B77's.
 *   S3 That entry loaded as the OnOpenText hook loads it: the font buffer holds the
 *      header and "You played " 0x02 (green) "Saria's Song" 0x00 "!" 0xBF.
 *   S4 UNCHANGED, under three records: the rule off (stage D's unshared copy:
 *      frozen with 0), only the Sun's rule (frozen with the Sun's bit), and nothing
 *      frozen (ComboContext_Init alone: a solo file). For every state 0..0x1FF
 *      IsPlayedState is false and PlayedTextId returns 0x1B72 + state and arms
 *      nothing. Under the shared rule, every state other than 5 does the same.
 * The stand-in play state, MM_gPlayState, activeCustomMessage, gComboCtx and its
 * overflow segment are put back on every exit. Nothing here reads a CVar,
 * OTRGlobals or a hook registry.
 */

#include "global.h"

#include <cstdio>

#if !defined(RSBS_SINGLE_EXECUTABLE)
extern "C" int MM_SariasSongPlayedText_RunHeadless(void) {
    printf("[TEST] mm-saria-song-played-text: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

// src/common: outside any extern "C" block (context.h's <type_traits>).
#include "combo_song_pool.h"
#include "context.h"
#include "foreign_items.h"
#include "mm_warp_song_play.h"
#include "2s2h/CustomMessage/CustomMessage.h"
#include "2s2h/Rando/WarpSongsMM.h"

extern "C" {
#include "variables.h"
#include "message_data_static.h" // MessageTableEntry
}

// CustomMessage.cpp's file-scope message the OnOpenText hook loads.
extern CustomMessage::Entry activeCustomMessage;

namespace {

#define MSAPT_ASSERT(cond, code, ...)                                       \
    do {                                                                    \
        if (!(cond)) {                                                      \
            printf("[TEST] FAIL(%d): mm-saria-song-played-text: ", (code)); \
            printf(__VA_ARGS__);                                            \
            printf(" (%s:%d)\n", __FILE__, __LINE__);                       \
            return (code);                                                  \
        }                                                                   \
    } while (0)

// Stand-in table segments: an 11-byte header, then the body (MESSAGE_HEADER_SIZE).
const char kMsaptBox1B78[] = "\x03\x00\xFE\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF"
                             "You played the \x01Song of Time\x00!\xBF";
const char kMsaptEmpty1B77[] = "\x00\x03\x0F\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF"
                               "\xBF";

/** The combo record frozen with @p rules2 as the second word and no pairing
 *  (mm_shared_saria_test.cpp's MssFreezeRules2), or, with @p freeze false, only
 *  initialised: nothing frozen, as in a solo MM file. */
void MsaptRecord(bool freeze, uint32_t rules2) {
    ComboContext_Init();
    if (!freeze) {
        return;
    }
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    Combo_FreezeComboSettingsEx2(&rec, NULL, rules2);
}

/** S4: every state (but @p skip, when it is below 0x200) answers false and keeps
 *  0x1B72 + state, arming nothing. */
int MsaptUnchanged(const char* label, unsigned skip, int code) {
    activeCustomMessage = CustomMessage::Entry{};
    activeCustomMessage.msg = "(sentinel)";
    activeCustomMessage.textboxType = 0x7F;
    for (unsigned state = 0; state < 0x200u; state++) {
        if (state == skip) {
            continue;
        }
        MSAPT_ASSERT(!MM_SariasSongMM_IsPlayedState(state), code, "S4 (%s) state %u reads as a shared Saria's Song",
                     label, state);
        const uint16_t id = MM_SariasSongMM_PlayedTextId(state);
        MSAPT_ASSERT(id == (uint16_t)(0x1B72u + state), code + 1, "S4 (%s) state %u continues to 0x%04X, want 0x%04X",
                     label, state, (unsigned)id, (unsigned)(uint16_t)(0x1B72u + state));
    }
    MSAPT_ASSERT(activeCustomMessage.msg == "(sentinel)" && activeCustomMessage.textboxType == 0x7F, code + 2,
                 "S4 (%s) a custom message was armed (\"%s\")", label, activeCustomMessage.msg.c_str());
    return 0;
}

int MsaptRunLegs(PlayState* play) {
    // S4 first for the three records the stage leaves alone.
    MsaptRecord(true, 0u);
    MSAPT_ASSERT(Combo_ComboSettingsFrozen(), 5, "the record frozen with no rule does not read as frozen");
    int rc = MsaptUnchanged("rule off, the unshared copy", 0x200u, 40);
    if (rc != 0) {
        return rc;
    }
    MsaptRecord(true, RSBS_XITEM2_SHARED_SONG_SUN);
    rc = MsaptUnchanged("the Sun's rule only", 0x200u, 43);
    if (rc != 0) {
        return rc;
    }
    MsaptRecord(false, 0u);
    MSAPT_ASSERT(!Combo_ComboSettingsFrozen(), 6, "ComboContext_Init left a record frozen: the solo leg is vacuous");
    rc = MsaptUnchanged("nothing frozen, a solo file", 0x200u, 46);
    if (rc != 0) {
        return rc;
    }

    // S1: under the shared rule, Saria's Song alone.
    MsaptRecord(true, RSBS_XITEM2_SHARED_SONG_SARIAS);
    MSAPT_ASSERT(Combo_SharedSongFrozenShared(RSBS_XITEM2_SHARED_SONG_SARIAS), 7,
                 "the frozen Shared Saria's Song does not read as shared: S1-S3 would be vacuous");
    for (unsigned state = 0; state < 0x200u; state++) {
        const bool want = state == 5u;
        MSAPT_ASSERT(MM_SariasSongMM_IsPlayedState(state) == want, 10, "S1 state %u answers %d, want %d", state,
                     (int)MM_SariasSongMM_IsPlayedState(state), (int)want);
    }
    // S4 under the rule: every other state, so S2's entry is the last one armed.
    rc = MsaptUnchanged("shared, another song", 5u, 49);
    if (rc != 0) {
        return rc;
    }

    // S2: a shared Saria's Song arms OoTMM's text in 0x1B78's box.
    const uint16_t id = MM_SariasSongMM_PlayedTextId(5u);
    MSAPT_ASSERT(id == (uint16_t)CUSTOM_MESSAGE_ID, 20, "S2 a shared Saria's Song continues to 0x%04X, want 0x%04X",
                 (unsigned)id, (unsigned)CUSTOM_MESSAGE_ID);
    MSAPT_ASSERT(activeCustomMessage.msg == "You played %gSaria's Song%w!", 21, "S2 the armed text is \"%s\"",
                 activeCustomMessage.msg.c_str());
    MSAPT_ASSERT(activeCustomMessage.textboxType == 3 && activeCustomMessage.textboxYPos == 0 &&
                     activeCustomMessage.icon == 0xFE && activeCustomMessage.nextMessageID == 0xFFFF,
                 22, "S2 the header is box %d, position %d, icon %d, next 0x%04X: not 0x1B78's (3, 0, 254, 0xFFFF)",
                 (int)activeCustomMessage.textboxType, (int)activeCustomMessage.textboxYPos,
                 (int)activeCustomMessage.icon, (unsigned)activeCustomMessage.nextMessageID);

    // S3: loaded as the OnOpenText hook loads it.
    play->msgCtx.msgLength = 0;
    std::memset(play->msgCtx.font.msgBuf.schar, 0, sizeof(play->msgCtx.font.msgBuf.schar));
    CustomMessage::LoadCustomMessageIntoFont(activeCustomMessage);
    static const char kWant[] = "\x03\x00\xFE\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF"
                                "You played \x02Saria's Song\x00!\xBF";
    const int wantLength = (int)sizeof(kWant) - 1;
    MSAPT_ASSERT(play->msgCtx.msgLength == wantLength, 30, "S3 the loaded message is %d bytes, want %d",
                 (int)play->msgCtx.msgLength, wantLength);
    MSAPT_ASSERT(std::memcmp(play->msgCtx.font.msgBuf.schar, kWant, (size_t)wantLength) == 0, 31,
                 "S3 the font buffer is not 0x1B78's header then \"You played \" green \"Saria's Song\" white \"!\"");
    return 0;
}

} // namespace

extern "C" int MM_SariasSongPlayedText_RunHeadless(void) {
    printf("[TEST] mm-saria-song-played-text: a shared Saria's Song's own played text in Majora's Mask (#1587 S)\n");

    MessageTableEntry table[3];
    std::memset(table, 0, sizeof(table));
    table[0].textId = 0x1B77;
    table[0].segment = kMsaptEmpty1B77;
    table[0].msgSize = (u32)(sizeof(kMsaptEmpty1B77) - 1);
    table[1].textId = 0x1B78;
    table[1].segment = kMsaptBox1B78;
    table[1].msgSize = (u32)(sizeof(kMsaptBox1B78) - 1);
    table[2].textId = 0xFFFF;

    PlayState* const savedPlay = MM_gPlayState;
    const CustomMessage::Entry savedActive = activeCustomMessage;
    auto savedCombo = std::make_unique<ComboContext>();
    std::memcpy(savedCombo.get(), &gComboCtx, sizeof(ComboContext));
    auto savedOverflow = std::make_unique<SharedItem[]>(RSBS_SHARED_ITEM_OVERFLOW_CAP);
    std::memcpy(savedOverflow.get(), gComboSharedItemOverflow, sizeof(gComboSharedItemOverflow));
    PlayState* play = static_cast<PlayState*>(std::calloc(1, sizeof(PlayState)));
    int rc = 1;
    if (play != nullptr) {
        play->msgCtx.messageTableNES = table;
        MM_gPlayState = play;
        rc = MsaptRunLegs(play);
    } else {
        printf("[TEST] FAIL(1): mm-saria-song-played-text: could not allocate the stand-in play state\n");
    }

    MM_gPlayState = savedPlay;
    activeCustomMessage = savedActive;
    std::memcpy(&gComboCtx, savedCombo.get(), sizeof(ComboContext));
    std::memcpy(gComboSharedItemOverflow, savedOverflow.get(), sizeof(gComboSharedItemOverflow));
    std::free(play);

    if (rc != 0) {
        return rc;
    }
    printf("[TEST] mm-saria-song-played-text: PASS (shared: state 5 alone, OoTMM's green text in 0x1B78's box; "
           "unshared, Sun's rule only and solo: every song keeps 0x1B72 + song)\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
