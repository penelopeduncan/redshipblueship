/**
 * @file oot_cutscene_time_test.cpp
 * ROM-free, display-free lock for the #1747 cutscene-time backport (SoH
 * ad7d0a66d, upstream PR 7235). CTest label "redship", row OoTCutsceneTime in
 * CMake/SingleExecutable.cmake, dispatch "oot-cutscene-time" in
 * src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. Calls CutsceneTime_SimulateScript directly on hand-built
 * 4-byte-aligned command scripts (raw buffers fail ResourceMgr_OTRSigCheck, so
 * the resource manager is never reached and no Context bring-up is needed).
 *
 * THE LEGS (fadeInFrames 0 unless said; frame 0 is always paused):
 *   (a) Empty script {0, 10}, time 0x8000, speed 10 -> 0x8064.
 *   (b) Same script at night, time 0x1000, speed 10 -> 0x10C8.
 *   (c) Same script, time 0x8000, speed 10, fadeInFrames 4 -> 0x803C.
 *   (d) CS_CMD_TEXTBOX base 0x1000, startFrame 2, endFrame 6, lastFrame 10 ->
 *       0x8046; same entry with base 0xFFFF pauses nothing -> 0x8064.
 *   (e) CS_CMD_SETTIME startFrame 5, hour 8, minute 0, lastFrame 10 -> 0x55BE.
 *   (f) CS_CMD_MISC base 34 (CS_MISC_FREEZE_TIME), startFrame 1, endFrame 11,
 *       lastFrame 10 -> 0x8000.
 *   (g) Null script -> passed-in time unchanged.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory>
// under C++ and CutsceneTime.h includes <functional>.
#include <z64.h>
#include "soh/Enhancements/TimeSavers/SkipCutscene/CutsceneTime.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int sFailures = 0;

#define CT_CHECK(cond, ...)                              \
    do {                                                 \
        if (!(cond)) {                                   \
            printf("[TEST] FAIL (oot-cutscene-time): "); \
            printf(__VA_ARGS__);                         \
            printf(" (%s:%d)\n", __FILE__, __LINE__);    \
            sFailures++;                                 \
        }                                                \
    } while (0)

constexpr uint16_t kCsMiscFreezeTime = 34;
constexpr size_t kTextboxWords = sizeof(CsCmdTextbox) / sizeof(CutsceneData);
constexpr size_t kActorCueWords = sizeof(CsCmdActorCue) / sizeof(CutsceneData);

template <typename T>
std::vector<uint32_t> MakeSingleCmdScript(int32_t lastFrame, uint32_t cmdType, size_t slotWords, const T& entry) {
    std::vector<uint32_t> script(4 + slotWords, 0);
    script[0] = 1;
    script[1] = static_cast<uint32_t>(lastFrame);
    script[2] = cmdType;
    script[3] = 1;
    std::memcpy(&script[4], &entry, sizeof(entry));
    return script;
}

void RunLegs() {
    const uint32_t emptyScript[] = { 0, 10 };

    // (a) Empty script during day
    const uint16_t resA = CutsceneTime_SimulateScript(emptyScript, 0x8000, 10);
    CT_CHECK(resA == 0x8064, "leg (a): expected 0x8064, got 0x%04X", resA);

    // (b) Empty script at night (double speed)
    const uint16_t resB = CutsceneTime_SimulateScript(emptyScript, 0x1000, 10);
    CT_CHECK(resB == 0x10C8, "leg (b): expected 0x10C8, got 0x%04X", resB);

    // (c) Empty script with fadeInFrames 4
    const uint16_t resC = CutsceneTime_SimulateScript(emptyScript, 0x8000, 10, 4);
    CT_CHECK(resC == 0x803C, "leg (c): expected 0x803C, got 0x%04X", resC);

    // (d) Textbox pauses frames 3-5; 0xFFFF pauses nothing
    CsCmdTextbox tb{};
    tb.base = 0x1000;
    tb.startFrame = 2;
    tb.endFrame = 6;
    const auto tbScript = MakeSingleCmdScript(10, CS_CMD_TEXTBOX, kTextboxWords, tb);
    const uint16_t resD1 = CutsceneTime_SimulateScript(tbScript.data(), 0x8000, 10);
    CT_CHECK(resD1 == 0x8046, "leg (d1): expected 0x8046, got 0x%04X", resD1);

    CsCmdTextbox tbNone{};
    tbNone.base = 0xFFFF;
    tbNone.startFrame = 2;
    tbNone.endFrame = 6;
    const auto tbNoneScript = MakeSingleCmdScript(10, CS_CMD_TEXTBOX, kTextboxWords, tbNone);
    const uint16_t resD2 = CutsceneTime_SimulateScript(tbNoneScript.data(), 0x8000, 10);
    CT_CHECK(resD2 == 0x8064, "leg (d2): expected 0x8064, got 0x%04X", resD2);

    // (e) SetTime at frame 5 to 8:00
    CsCmdDayTime setTime{};
    setTime.startFrame = 5;
    setTime.hour = 8;
    setTime.minute = 0;
    const auto setTimeScript = MakeSingleCmdScript(10, CS_CMD_SETTIME, kTextboxWords, setTime);
    const uint16_t resE = CutsceneTime_SimulateScript(setTimeScript.data(), 0x8000, 10);
    CT_CHECK(resE == 0x55BE, "leg (e): expected 0x55BE, got 0x%04X", resE);

    // (f) Misc freeze time across frames 1..10
    CsCmdBase freeze{};
    freeze.base = kCsMiscFreezeTime;
    freeze.startFrame = 1;
    freeze.endFrame = 11;
    const auto freezeScript = MakeSingleCmdScript(10, CS_CMD_MISC, kActorCueWords, freeze);
    const uint16_t resF = CutsceneTime_SimulateScript(freezeScript.data(), 0x8000, 10);
    CT_CHECK(resF == 0x8000, "leg (f): expected 0x8000, got 0x%04X", resF);

    // (g) Null script
    const uint16_t resG = CutsceneTime_SimulateScript(nullptr, 0x8000, 10);
    CT_CHECK(resG == 0x8000, "leg (g): expected 0x8000, got 0x%04X", resG);
}

} // namespace

extern "C" int OoT_CutsceneTime_RunHeadless(void) {
    sFailures = 0;
    RunLegs();

    if (sFailures != 0) {
        printf("[TEST] FAIL (oot-cutscene-time): %d failure(s)\n", sFailures);
        return 1;
    }
    printf("[TEST] oot-cutscene-time: PASS\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
