/**
 * @file oot_warnings_cleanup_1746_test.cpp
 * ROM-free, display-free lock for #1878 (upstream PR 7051, 490e13616):
 *   W1 (GbiWrap): gDPSetTileSizeInterp encodes its opcode, tile, and four
 *       IEEE-754 float bit patterns into Gfx[3] via std::bit_cast<u32>.
 *   W2 (SohUtils): GetSceneName(0) and GetRandomizerCheckAreaPrefix(0) still
 *       accept valid index 0 after tightening range checks to `>=`.
 *   W3 (ResolutionEditor): UpdateResolutionVars assigns the file-scope
 *       max_integerScaleFactor and integerScale_maximumBounds rather than
 *       declaring shadowing locals.
 *   W4 (OTRGlobals): StringToU16 skips 0xF8-0xFF lead bytes (490e13616,
 *       upstream PR 7051) and still decodes ASCII and multi-byte UTF-8.
 * CTest label "redship", row OoTWarningsCleanup1746 in CMake/SingleExecutable.cmake,
 * dispatch "oot-warnings-cleanup-1746" in src/common/test_runner.cpp.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include "soh/util.h"
#include "z64.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

extern "C" void gDPSetTileSizeInterp(Gfx* pkt, int t, float uls, float ult, float lrs, float lrt);
std::wstring StringToU16(const std::string& s);

namespace {

#define WC1746_ASSERT(cond, ...)                      \
    do {                                              \
        if (!(cond)) {                                \
            printf("[TEST] FAIL: ");                  \
            printf(__VA_ARGS__);                      \
            printf(" (%s:%d)\n", __FILE__, __LINE__); \
            failures++;                               \
        }                                             \
    } while (0)

uintptr_t Wc1746FloatBits(float value) {
    uint32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    return static_cast<uintptr_t>(bits);
}

bool Wc1746ReadNormalizedFile(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    std::string raw = ss.str();
    out.clear();
    out.reserve(raw.size());
    for (char ch : raw) {
        if (ch != '\r') {
            out.push_back(ch);
        }
    }
    return true;
}

} // namespace

extern "C" int OoT_WarningsCleanup1746_RunHeadless(const char* sourceDir) {
    int failures = 0;

    // W1: GbiWrap::gDPSetTileSizeInterp
    {
        Gfx g[3] = {};
        gDPSetTileSizeInterp(g, 5, 1.5f, -2.25f, 320.0f, 240.5f);

        WC1746_ASSERT(g[0].words.w0 == static_cast<uintptr_t>(0x44000000u),
                      "W1: g[0].words.w0 = 0x%llx (want 0x44000000)", static_cast<unsigned long long>(g[0].words.w0));
        WC1746_ASSERT(g[0].words.w1 == static_cast<uintptr_t>(0x05000000u),
                      "W1: g[0].words.w1 = 0x%llx (want 0x05000000)", static_cast<unsigned long long>(g[0].words.w1));
        WC1746_ASSERT(g[1].words.w0 == Wc1746FloatBits(1.5f), "W1: g[1].words.w0 mismatch for 1.5f");
        WC1746_ASSERT(g[1].words.w1 == Wc1746FloatBits(-2.25f), "W1: g[1].words.w1 mismatch for -2.25f");
        WC1746_ASSERT(g[2].words.w0 == Wc1746FloatBits(320.0f), "W1: g[2].words.w0 mismatch for 320.0f");
        WC1746_ASSERT(g[2].words.w1 == Wc1746FloatBits(240.5f), "W1: g[2].words.w1 mismatch for 240.5f");
    }

    // W2: SohUtils range checks accept valid id 0
    {
        const std::string& sceneName = SohUtils::GetSceneName(0);
        WC1746_ASSERT(sceneName == "Inside the Deku Tree", "W2: GetSceneName(0) = '%s' (want 'Inside the Deku Tree')",
                      sceneName.c_str());

        const std::string& areaPrefix = SohUtils::GetRandomizerCheckAreaPrefix(0);
        WC1746_ASSERT(areaPrefix == "KF", "W2: GetRandomizerCheckAreaPrefix(0) = '%s' (want 'KF')", areaPrefix.c_str());
    }

    // W3: ResolutionEditor::UpdateResolutionVars writes file-scope bounds without shadowing locals
    {
        if (sourceDir == nullptr || sourceDir[0] == '\0') {
            WC1746_ASSERT(false, "W3: sourceDir is empty");
        } else {
            const std::string path = std::string(sourceDir) + "/games/oot/soh/SohGui/ResolutionEditor.cpp";
            std::string text;
            if (!Wc1746ReadNormalizedFile(path, text)) {
                WC1746_ASSERT(false, "W3: failed to read %s", path.c_str());
            } else {
                const std::string sig = "void UpdateResolutionVars() {";
                const size_t start = text.find(sig);
                WC1746_ASSERT(start != std::string::npos, "W3: '%s' not found", sig.c_str());
                if (start != std::string::npos) {
                    const size_t end = text.find("\n}\n", start);
                    WC1746_ASSERT(end != std::string::npos, "W3: closing '}' for UpdateResolutionVars not found");
                    if (end != std::string::npos) {
                        const std::string body = text.substr(start, end - start + 2);
                        WC1746_ASSERT(body.find("\n    max_integerScaleFactor = default_maxIntegerScaleFactor;") !=
                                          std::string::npos,
                                      "W3: missing file-scope max_integerScaleFactor assignment");
                        WC1746_ASSERT(body.find("\n    integerScale_maximumBounds = 1;") != std::string::npos,
                                      "W3: missing file-scope integerScale_maximumBounds assignment");
                        WC1746_ASSERT(body.find("short max_integerScaleFactor") == std::string::npos,
                                      "W3: shadowing local 'short max_integerScaleFactor' still present");
                        WC1746_ASSERT(body.find("short integerScale_maximumBounds") == std::string::npos,
                                      "W3: shadowing local 'short integerScale_maximumBounds' still present");
                    }
                }
            }
        }
    }

    // W4: OTRGlobals::StringToU16 skips 0xF8-0xFF lead bytes and decodes valid UTF-8
    {
        for (unsigned char badLead : { static_cast<unsigned char>(0xF8), static_cast<unsigned char>(0xFF) }) {
            const std::string input{ 'A', static_cast<char>(badLead), 'B' };
            const std::wstring got = StringToU16(input);
            if (got != L"AB") {
                std::string detail;
                for (size_t k = 0; k < got.size(); k++) {
                    char buf[32];
                    snprintf(buf, sizeof(buf), " 0x%lx", static_cast<unsigned long>(got[k]));
                    detail += buf;
                }
                WC1746_ASSERT(false, "W4a: StringToU16(0x%02X) size=%zu (want 2):%s", static_cast<unsigned>(badLead),
                              got.size(), detail.c_str());
            }
        }

        const std::wstring ascii = StringToU16("AB");
        WC1746_ASSERT(ascii == L"AB", "W4b: StringToU16(\"AB\") size=%zu (want 2)", ascii.size());

        const std::string utf8Eacute{ static_cast<char>(0xC3), static_cast<char>(0xA9) };
        const std::wstring decoded = StringToU16(utf8Eacute);
        WC1746_ASSERT(decoded.size() == 1 && decoded[0] == static_cast<wchar_t>(0xE9),
                      "W4b: StringToU16(0xC3 0xA9) size=%zu u0=0x%lx (want size=1 u0=0xE9)", decoded.size(),
                      decoded.empty() ? 0UL : static_cast<unsigned long>(decoded[0]));
    }

    printf("[TEST] oot-warnings-cleanup-1746: %s (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures;
}

#endif // RSBS_SINGLE_EXECUTABLE
