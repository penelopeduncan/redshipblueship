/**
 * ROM-free lock for MM's spoiler-drop notification toast (#1887, #1755,
 * upstream PR 1732). CTest label "redship" (display-free); row
 * `mm-spoiler-drop-toast-1755` in src/common/test_runner.cpp.
 *
 * Drives Rando::Spoiler::HandleFileDropped directly against per-process scratch
 * files and asserts that its success and copy-failure toasts reach the shared
 * notification overlay unmuted, while non-spoiler files emit no toast and copy
 * nothing into Rando::Spoiler::SpoilerDirectory().
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

#include "test_scratch.h"

#include <libultraship/bridge/consolevariablebridge.h>

#include "Rando/Spoiler/Spoiler.h"

// src/common — outside any extern "C" block; the header manages its own linkage.
#include "notification_bridge.h"

namespace {

int SdtFail(int code, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    fprintf(stderr, "[MM-SPOILER-DROP-TOAST] FAIL(%d): ", code);
    vfprintf(stderr, fmt, args);
    fprintf(stderr, "\n");
    va_end(args);
    fflush(stderr);
    return code;
}

bool SdtWriteFile(const std::filesystem::path& path, const char* contents) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out << contents;
    out.flush();
    return out.good();
}

struct SdtRestoreGuard {
    std::filesystem::path spoilerDir;
    std::string nonSpoilerName;
    std::string validName;
    std::string failName;
    bool hadSpoilerFile;
    std::string prevSpoilerFile;
    bool hadSpoilerFileIndex;
    int32_t prevSpoilerFileIndex;

    ~SdtRestoreGuard() {
        std::error_code ec;
        std::filesystem::remove(spoilerDir / nonSpoilerName, ec);
        ec.clear();
        std::filesystem::remove(spoilerDir / validName, ec);
        ec.clear();
        std::filesystem::remove_all(spoilerDir / failName, ec);

        try {
            Rando::Spoiler::RefreshOptions();
        } catch (...) {}

        if (hadSpoilerFile) {
            CVarSetString("gRando.SpoilerFile", prevSpoilerFile.c_str());
        } else {
            CVarClear("gRando.SpoilerFile");
        }
        if (hadSpoilerFileIndex) {
            CVarSetInteger("gRando.SpoilerFileIndex", prevSpoilerFileIndex);
        } else {
            CVarClear("gRando.SpoilerFileIndex");
        }

        OoT_Notification_ClearForTest();
        OoT_Notification_RecordForTest(0);
    }
};

} // namespace

extern "C" int MM_SpoilerDropToast1755_RunHeadless(void) {
    const std::filesystem::path spoilerDir = Rando::Spoiler::SpoilerDirectory();
    const std::filesystem::path scratchDir = rsbs::test::ScratchDir("rsbs_sdt_1755");
    const std::string procTag = rsbs::test::ScratchProcessRoot().filename().string();

    const std::string nonSpoilerName = procTag + "_not_spoiler.json";
    const std::string validName = procTag + "_valid.json";
    const std::string failName = procTag + "_fail.json";

    const bool hadSpoilerFile = CVarExists("gRando.SpoilerFile");
    const char* rawSpoilerFile = hadSpoilerFile ? CVarGetString("gRando.SpoilerFile", "") : "";
    const std::string prevSpoilerFile = rawSpoilerFile != nullptr ? rawSpoilerFile : "";
    const bool hadSpoilerFileIndex = CVarExists("gRando.SpoilerFileIndex");
    const int32_t prevSpoilerFileIndex = hadSpoilerFileIndex ? CVarGetInteger("gRando.SpoilerFileIndex", 0) : 0;

    OoT_Notification_ClearForTest();
    OoT_Notification_RecordForTest(1);

    SdtRestoreGuard restoreGuard = { spoilerDir,     nonSpoilerName,  validName,           failName,
                                     hadSpoilerFile, prevSpoilerFile, hadSpoilerFileIndex, prevSpoilerFileIndex };

    // Leg 1: non-spoiler JSON returns false, emits no toast, and copies nothing.
    const std::filesystem::path srcNonSpoiler = scratchDir / nonSpoilerName;
    if (!SdtWriteFile(srcNonSpoiler, "{\"type\":\"2S2H_SAVE\"}")) {
        return SdtFail(10, "failed to write leg 1 input %s", srcNonSpoiler.string().c_str());
    }
    std::string dropPath1 = srcNonSpoiler.string();
    const int before1 = OoT_Notification_EmittedCountForTest();
    const bool handled1 = Rando::Spoiler::HandleFileDropped(dropPath1.data());
    if (handled1) {
        return SdtFail(11, "HandleFileDropped returned true for a non-spoiler file");
    }
    const int after1 = OoT_Notification_EmittedCountForTest();
    if (after1 != before1) {
        return SdtFail(12, "non-spoiler drop emitted %d toast(s), expected 0", after1 - before1);
    }
    std::error_code ec;
    const bool exists1 = std::filesystem::exists(spoilerDir / nonSpoilerName, ec);
    if (ec || exists1) {
        return SdtFail(13, "non-spoiler drop created %s in SpoilerDirectory", nonSpoilerName.c_str());
    }

    // Leg 2: valid spoiler JSON returns true, copies file, updates CVar, and
    // emits one unmuted "Spoiler file loaded" toast with configured duration.
    const std::filesystem::path srcValid = scratchDir / validName;
    if (!SdtWriteFile(srcValid, "{\"type\":\"2S2H_RANDO_SPOILER\"}")) {
        return SdtFail(20, "failed to write leg 2 input %s", srcValid.string().c_str());
    }
    std::string dropPath2 = srcValid.string();
    const int before2 = OoT_Notification_EmittedCountForTest();
    const bool handled2 = Rando::Spoiler::HandleFileDropped(dropPath2.data());
    if (!handled2) {
        return SdtFail(21, "HandleFileDropped returned false for a valid spoiler file");
    }
    ec.clear();
    const bool exists2 = std::filesystem::exists(spoilerDir / validName, ec);
    if (ec || !exists2) {
        return SdtFail(22, "valid spoiler file %s was not copied into SpoilerDirectory", validName.c_str());
    }
    const char* rawSelected = CVarGetString("gRando.SpoilerFile", "");
    const std::string gotSelected = rawSelected != nullptr ? rawSelected : "";
    if (gotSelected != validName) {
        return SdtFail(23, "gRando.SpoilerFile = \"%s\", expected \"%s\"", gotSelected.c_str(), validName.c_str());
    }
    const int after2 = OoT_Notification_EmittedCountForTest();
    if (after2 != before2 + 1) {
        return SdtFail(24, "valid spoiler drop emitted %d toast(s), expected 1", after2 - before2);
    }
    char emitted2[256] = {};
    if (OoT_Notification_EmittedAtForTest(before2, emitted2, sizeof(emitted2)) != 1 ||
        std::strcmp(emitted2, "Spoiler file loaded") != 0) {
        return SdtFail(25, "recorded toast = \"%s\", expected \"Spoiler file loaded\"", emitted2);
    }
    ComboNotification last2 = {};
    if (OoT_Notification_PeekLastForTest(&last2) != 1) {
        return SdtFail(26, "PeekLastForTest returned 0 after valid spoiler drop");
    }
    if (last2.message == nullptr || std::strcmp(last2.message, "Spoiler file loaded") != 0) {
        return SdtFail(27, "last toast message = \"%s\", expected \"Spoiler file loaded\"",
                       last2.message != nullptr ? last2.message : "(null)");
    }
    if ((last2.prefix != nullptr && last2.prefix[0] != '\0') || (last2.suffix != nullptr && last2.suffix[0] != '\0')) {
        return SdtFail(28, "expected empty prefix and suffix on spoiler loaded toast, got \"%s\" / \"%s\"",
                       last2.prefix != nullptr ? last2.prefix : "", last2.suffix != nullptr ? last2.suffix : "");
    }
    if (last2.mute != 0) {
        return SdtFail(29, "expected unmuted spoiler loaded toast (mute == 0), got %d", last2.mute);
    }
    if (last2.remainingTime <= 0.0f) {
        return SdtFail(30, "expected remainingTime > 0.0f on spoiler loaded toast, got %f",
                       static_cast<double>(last2.remainingTime));
    }

    // Leg 3: copy failure (destination is a directory) returns false and emits
    // one unmuted "Failed to load file" toast.
    const std::filesystem::path failDestDir = spoilerDir / failName;
    ec.clear();
    std::filesystem::remove_all(failDestDir, ec);
    ec.clear();
    if (!std::filesystem::create_directories(failDestDir, ec) || ec) {
        return SdtFail(31, "failed to create destination directory %s", failDestDir.string().c_str());
    }
    const std::filesystem::path srcFail = scratchDir / failName;
    if (!SdtWriteFile(srcFail, "{\"type\":\"2S2H_RANDO_SPOILER\"}")) {
        return SdtFail(32, "failed to write leg 3 input %s", srcFail.string().c_str());
    }
    std::string dropPath3 = srcFail.string();
    const int before3 = OoT_Notification_EmittedCountForTest();
    const bool handled3 = Rando::Spoiler::HandleFileDropped(dropPath3.data());
    if (handled3) {
        return SdtFail(33,
                       "HandleFileDropped returned true: copy_file onto directory %s did not throw on this platform",
                       failDestDir.string().c_str());
    }
    const int after3 = OoT_Notification_EmittedCountForTest();
    if (after3 != before3 + 1) {
        return SdtFail(34, "failed copy drop emitted %d toast(s), expected 1", after3 - before3);
    }
    char emitted3[256] = {};
    if (OoT_Notification_EmittedAtForTest(before3, emitted3, sizeof(emitted3)) != 1 ||
        std::strcmp(emitted3, "Failed to load file") != 0) {
        return SdtFail(35, "recorded failure toast = \"%s\", expected \"Failed to load file\"", emitted3);
    }
    ComboNotification last3 = {};
    if (OoT_Notification_PeekLastForTest(&last3) != 1) {
        return SdtFail(36, "PeekLastForTest returned 0 after failed spoiler drop");
    }
    if (last3.message == nullptr || std::strcmp(last3.message, "Failed to load file") != 0) {
        return SdtFail(37, "last failure toast message = \"%s\", expected \"Failed to load file\"",
                       last3.message != nullptr ? last3.message : "(null)");
    }
    if (last3.mute != 0) {
        return SdtFail(38, "expected unmuted failure toast (mute == 0), got %d", last3.mute);
    }

    printf("[TEST] PASS: mm-spoiler-drop-toast-1755 - HandleFileDropped emits unmuted shared-overlay toasts on "
           "spoiler load and copy failure, and emits none for non-spoiler files\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
