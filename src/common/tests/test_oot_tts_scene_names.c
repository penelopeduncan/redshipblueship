/**
 * @file test_oot_tts_scene_names.c
 * @brief Lock for the text-to-speech scene names of Ganon's Castle (SoH d097e0f60, upstream PR 7592; #1917).
 *
 * The screen reader speaks a scene's title card from the "scenes" bank (games/oot/soh/Enhancements/tts/tts.cpp,
 * loadBank("scenes")), keyed by scene id. Scene 13 (0x0D, SCENE_INSIDE_GANONS_CASTLE) read "Ganon's Castle" and
 * scene 100 (0x64, SCENE_OUTSIDE_GANONS_CASTLE) was empty, so the grounds were silent and the interior had the
 * grounds' name. This ROM-free, display-free row reads the three source banks through RSBS_SOURCE_DIR (they are
 * packed into soh.o2r unchanged) and checks the values:
 *   (a) English 13 is "Inside Ganon's Castle" (red before: "Ganon's Castle");
 *   (b) English, French and German 100 are "Ganon's Castle", "Chateau de Ganon" (with the circumflex) and
 *       "Teufelsturm" (red before: "");
 *   (c) French and German 13 keep their names, which upstream did not touch.
 * A key's line is found by its quoted key at the start of the trimmed line, so a neighbouring comment does not count.
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE (compiled as C++).
 */

#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace {

int sTsnFailures = 0;

std::string TsnReadBank(const char* lang) {
#ifdef RSBS_SOURCE_DIR
    const std::string path =
        std::string(RSBS_SOURCE_DIR) + "/games/oot/assets/custom/accessibility/texts/scenes_" + lang + ".json";
    std::ifstream in(path, std::ios::binary);
    if (!in.good()) {
        return std::string();
    }
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
#else
    (void)lang;
    return std::string();
#endif
}

/** The value of `"key": "..."` in `bank`, or "<missing>" when no line holds that key. */
std::string TsnValue(const std::string& bank, const char* key) {
    const std::string want = std::string("\"") + key + "\": \"";
    size_t start = 0;
    while (start < bank.size()) {
        size_t end = bank.find('\n', start);
        if (end == std::string::npos) {
            end = bank.size();
        }
        const std::string line = bank.substr(start, end - start);
        const size_t first = line.find_first_not_of(" \t");
        if (first != std::string::npos && line.compare(first, want.size(), want) == 0) {
            const size_t open = first + want.size();
            const size_t close = line.find('"', open);
            return close == std::string::npos ? std::string("<unterminated>") : line.substr(open, close - open);
        }
        start = end + 1;
    }
    return "<missing>";
}

void TsnExpect(const std::string& bank, const char* lang, const char* key, const char* want) {
    const std::string got = TsnValue(bank, key);
    if (got != want) {
        printf("  [FAIL] scenes_%s.json \"%s\" is \"%s\", want \"%s\"\n", lang, key, got.c_str(), want);
        sTsnFailures++;
    }
}

} // namespace

static TestResult OoTTtsSceneNames_Run(void) {
    printf("[TEST] oot-tts-scene-names: the screen reader's scene bank names Ganon's Castle's grounds (100) and "
           "interior (13) (SoH d097e0f60)\n");
    sTsnFailures = 0;
    const std::string eng = TsnReadBank("eng");
    const std::string fra = TsnReadBank("fra");
    const std::string ger = TsnReadBank("ger");
    if (eng.empty() || fra.empty() || ger.empty()) {
        printf("  [FAIL] cannot read the scene banks through RSBS_SOURCE_DIR\n");
        return TEST_FAIL;
    }
    // (a) and (b): the values d097e0f60 sets.
    TsnExpect(eng, "eng", "13", "Inside Ganon's Castle");
    TsnExpect(eng, "eng", "100", "Ganon's Castle");
    TsnExpect(fra, "fra", "100", "Ch\xC3\xA2teau de Ganon");
    TsnExpect(ger, "ger", "100", "Teufelsturm");
    // (c): untouched upstream.
    TsnExpect(fra, "fra", "13", "Tour de Ganon");
    TsnExpect(ger, "ger", "13", "Ganons Schlo\xC3\x9F");
    // Anti-vacuity: a neighbour that did not change still reads (the parser finds keys).
    TsnExpect(eng, "eng", "99", "Lon Lon Ranch");

    const bool pass = sTsnFailures == 0;
    printf("[TEST] oot-tts-scene-names: %s\n", pass ? "PASS" : "FAIL");
    return pass ? TEST_PASS : TEST_FAIL;
}
