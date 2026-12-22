/**
 * @file oot_shuffled_drop_guard_test.cpp
 * @brief #2007: every shuffled drop and fairy spawn in the ten Ocarina of Time
 *        randomizer files tests its result for null before writing through it.
 *        Row OoTShuffledDropGuard (default `redship` tier, no game files, no
 *        generation), dispatch `oot-shuffled-drop-guard` in
 *        src/common/test_runner.cpp.
 *
 * Reads the ten source files under RSBS_SOURCE_DIR by file name alone (never a
 * path baked into this translation unit's object):
 *   1. Every assignment from OoT_Item_DropCollectible,
 *      OoT_Item_DropCollectible2, and OoT_Actor_Spawn tests that variable for
 *      null and returns (returning true in ShuffleFairies.cpp) before its first
 *      `->`, before any other use of the variable, and before marking the
 *      location as used.
 *   2. Exactly 13 places are checked across the ten files, so an unreadable
 *      file or a broken pattern fails the row.
 *   3. Any new call to one of those functions in the ten files whose result is
 *      used unchecked (whether assigned or used directly) fails the row.
 */
#ifdef RSBS_SINGLE_EXECUTABLE

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

const char* const kSdgFiles[] = {
    "ShuffleBeehives.cpp", "ShuffleCrates.cpp", "ShuffleGrass.cpp", "ShuffleIcicles.cpp",     "ShufflePots.cpp",
    "ShuffleRedIce.cpp",   "ShuffleRocks.cpp",  "ShuffleTrees.cpp", "ShuffleWonderItems.cpp", "ShuffleFairies.cpp",
};

constexpr size_t kSdgFileCount = sizeof(kSdgFiles) / sizeof(kSdgFiles[0]);
constexpr int kSdgExpectedPlaces = 13;

struct SdgReport {
    int checkedPlaces = 0;
    int failures = 0;
};

struct SdgTok {
    std::string text;
    size_t pos = 0;
};

bool SdgIsSpace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool SdgIsIdentStart(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool SdgIsIdentChar(char c) {
    return SdgIsIdentStart(c) || (c >= '0' && c <= '9');
}

bool SdgIsStmtBoundary(char c) {
    return c == ';' || c == '{' || c == '}';
}

bool SdgIsTwoCharOp(const std::string& two) {
    if (two == "==" || two == "!=" || two == "->" || two == "::") {
        return true;
    }
    return two == "&&" || two == "||" || two == "<=" || two == ">=";
}

bool SdgIsTrackedCall(const std::string& ident) {
    if (ident.compare(0, 4, "OoT_") != 0) {
        return false;
    }
    const std::string base = ident.substr(4);
    return base == "Item_DropCollectible" || base == "Item_DropCollectible2" || base == "Actor_Spawn";
}

int SdgLineAt(const std::string& text, size_t offset) {
    int line = 1;
    const size_t limit = offset < text.size() ? offset : text.size();
    for (size_t i = 0; i < limit; i++) {
        if (text[i] == '\n') {
            line++;
        }
    }
    return line;
}

void SdgFail(SdgReport& out, bool verbose, const char* file, int line, const char* msg) {
    if (verbose) {
        printf("[TEST] oot-shuffled-drop-guard: FAIL: %s:%d: %s\n", file, line, msg);
    }
    out.failures++;
}

std::string SdgReadSource(const char* sourceDir, const char* fileName) {
    if (sourceDir == nullptr || sourceDir[0] == '\0') {
        return std::string();
    }
    const std::string path = std::string(sourceDir) + "/games/oot/soh/Enhancements/randomizer/" + fileName;
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::string();
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

/** Blanks comments and string/character literal contents while keeping every newline in place. */
std::string SdgStripCommentsAndStrings(const std::string& src) {
    std::string out = src;
    const size_t n = out.size();
    size_t i = 0;
    while (i < n) {
        if (out[i] == '/' && i + 1 < n && out[i + 1] == '/') {
            while (i < n && out[i] != '\n') {
                out[i] = ' ';
                i++;
            }
        } else if (out[i] == '/' && i + 1 < n && out[i + 1] == '*') {
            out[i] = ' ';
            out[i + 1] = ' ';
            i += 2;
            while (i < n) {
                if (out[i] == '*' && i + 1 < n && out[i + 1] == '/') {
                    out[i] = ' ';
                    out[i + 1] = ' ';
                    i += 2;
                    break;
                }
                if (out[i] != '\n') {
                    out[i] = ' ';
                }
                i++;
            }
        } else if (out[i] == '"' || out[i] == '\'') {
            const char quote = out[i];
            i++;
            while (i < n && out[i] != quote) {
                if (out[i] == '\\' && i + 1 < n) {
                    out[i] = ' ';
                    i++;
                    if (out[i] != '\n') {
                        out[i] = ' ';
                    }
                    i++;
                } else {
                    if (out[i] != '\n') {
                        out[i] = ' ';
                    }
                    i++;
                }
            }
            if (i < n) {
                i++;
            }
        } else {
            i++;
        }
    }
    return out;
}

std::vector<SdgTok> SdgTokenize(const std::string& text) {
    std::vector<SdgTok> out;
    const size_t n = text.size();
    size_t i = 0;
    while (i < n) {
        if (SdgIsSpace(text[i])) {
            i++;
            continue;
        }
        if (SdgIsIdentStart(text[i]) || (text[i] >= '0' && text[i] <= '9')) {
            const size_t start = i;
            while (i < n && SdgIsIdentChar(text[i])) {
                i++;
            }
            out.push_back({ text.substr(start, i - start), start });
            continue;
        }
        if (i + 1 < n) {
            const std::string two = text.substr(i, 2);
            if (SdgIsTwoCharOp(two)) {
                out.push_back({ two, i });
                i += 2;
                continue;
            }
        }
        out.push_back({ std::string(1, text[i]), i });
        i++;
    }
    return out;
}

std::vector<SdgTok> SdgSlice(const std::vector<SdgTok>& toks, size_t from, size_t to) {
    std::vector<SdgTok> out;
    for (size_t i = from; i < to && i < toks.size(); i++) {
        out.push_back(toks[i]);
    }
    return out;
}

bool SdgIsDiscardedPrefix(const std::vector<SdgTok>& pre) {
    if (pre.empty()) {
        return true;
    }
    if (pre.size() == 1 && pre[0].text == "else") {
        return true;
    }
    if (pre.size() == 3 && pre[0].text == "(" && pre[1].text == "void" && pre[2].text == ")") {
        return true;
    }
    return false;
}

bool SdgIsAllowedCast(const std::vector<SdgTok>& pre, const std::vector<SdgTok>& suf) {
    if (pre.empty() && suf.empty()) {
        return true;
    }
    if (pre.size() == 4 && suf.empty()) {
        const bool isPtrCast = pre[0].text == "(" && SdgIsIdentStart(pre[1].text[0]) && pre[2].text == "*";
        return isPtrCast && pre[3].text == ")";
    }
    if (pre.size() == 6 && suf.size() == 1 && suf[0].text == ")") {
        const bool isCastKw = pre[0].text == "static_cast" || pre[0].text == "reinterpret_cast";
        const bool isTypeArg = pre[1].text == "<" && SdgIsIdentStart(pre[2].text[0]) && pre[3].text == "*";
        return isCastKw && isTypeArg && pre[4].text == ">" && pre[5].text == "(";
    }
    return false;
}

bool SdgExtractAssignedVar(const std::vector<SdgTok>& pre, const std::vector<SdgTok>& suf, std::string& varOut) {
    size_t eqIdx = pre.size();
    for (size_t i = 0; i < pre.size(); i++) {
        if (pre[i].text == "=") {
            if (eqIdx != pre.size()) {
                return false;
            }
            eqIdx = i;
        }
    }
    if (eqIdx == 0 || eqIdx == pre.size()) {
        return false;
    }
    for (size_t i = 0; i + 1 < eqIdx; i++) {
        const std::string& t = pre[i].text;
        if (!SdgIsIdentStart(t[0]) && t != "*" && t != "::") {
            return false;
        }
    }
    const std::string& candidate = pre[eqIdx - 1].text;
    if (!SdgIsIdentStart(candidate[0]) || candidate == "return" || candidate == "if" || candidate == "while") {
        return false;
    }
    const std::vector<SdgTok> castToks = SdgSlice(pre, eqIdx + 1, pre.size());
    if (!SdgIsAllowedCast(castToks, suf)) {
        return false;
    }
    varOut = candidate;
    return true;
}

bool SdgIsNullTest(const std::vector<SdgTok>& cond, const std::string& varName) {
    if (cond.size() == 2 && cond[0].text == "!" && cond[1].text == varName) {
        return true;
    }
    if (cond.size() == 3 && cond[1].text == "==") {
        const bool rhsNull = cond[2].text == "nullptr" || cond[2].text == "NULL";
        const bool lhsNull = cond[0].text == "nullptr" || cond[0].text == "NULL";
        if (cond[0].text == varName && rhsNull) {
            return true;
        }
        if (lhsNull && cond[2].text == varName) {
            return true;
        }
    }
    return false;
}

bool SdgIsExpectedReturn(const char* fileName, const std::vector<SdgTok>& body) {
    if (std::strcmp(fileName, "ShuffleFairies.cpp") == 0) {
        return body.size() == 3 && body[0].text == "return" && body[1].text == "true" && body[2].text == ";";
    }
    return body.size() == 2 && body[0].text == "return" && body[1].text == ";";
}

bool SdgFindMatchingParen(const std::string& clean, size_t openPos, size_t& closeOut) {
    int depth = 1;
    for (size_t i = openPos + 1; i < clean.size(); i++) {
        if (clean[i] == '(') {
            depth++;
        } else if (clean[i] == ')') {
            depth--;
            if (depth == 0) {
                closeOut = i;
                return true;
            }
        }
    }
    return false;
}

bool SdgFindEnclosingBlockEnd(const std::string& clean, size_t startPos, size_t& endOut) {
    int depth = 1;
    for (size_t i = startPos; i < clean.size(); i++) {
        if (clean[i] == '{') {
            depth++;
        } else if (clean[i] == '}') {
            depth--;
            if (depth == 0) {
                endOut = i;
                return true;
            }
        }
    }
    return false;
}

bool SdgFindMatchingTok(const std::vector<SdgTok>& toks, size_t openIdx, const char* open, const char* close,
                        size_t& out) {
    int depth = 1;
    for (size_t i = openIdx + 1; i < toks.size(); i++) {
        if (toks[i].text == open) {
            depth++;
        } else if (toks[i].text == close) {
            depth--;
            if (depth == 0) {
                out = i;
                return true;
            }
        }
    }
    return false;
}

void SdgCheckVariableGuard(const char* fileName, const std::string& blockText, const std::string& varName, int callLine,
                           SdgReport& report, bool verbose) {
    const std::vector<SdgTok> toks = SdgTokenize(blockText);
    int braceDepth = 0;
    for (size_t k = 0; k < toks.size(); k++) {
        if (braceDepth == 0 && toks[k].text == "if" && k + 1 < toks.size() && toks[k + 1].text == "(") {
            size_t closeCond = 0;
            if (!SdgFindMatchingTok(toks, k + 1, "(", ")", closeCond)) {
                SdgFail(report, verbose, fileName, callLine, "unclosed if condition after drop assignment");
                return;
            }
            const std::vector<SdgTok> cond = SdgSlice(toks, k + 2, closeCond);
            if (SdgIsNullTest(cond, varName)) {
                if (closeCond + 1 >= toks.size()) {
                    SdgFail(report, verbose, fileName, callLine, "missing body on null guard");
                    return;
                }
                std::vector<SdgTok> body;
                size_t afterGuardIdx = 0;
                if (toks[closeCond + 1].text == "{") {
                    size_t closeBody = 0;
                    if (!SdgFindMatchingTok(toks, closeCond + 1, "{", "}", closeBody)) {
                        SdgFail(report, verbose, fileName, callLine, "unclosed brace on null guard");
                        return;
                    }
                    body = SdgSlice(toks, closeCond + 2, closeBody);
                    afterGuardIdx = closeBody + 1;
                } else {
                    size_t semi = closeCond + 1;
                    while (semi < toks.size() && toks[semi].text != ";") {
                        semi++;
                    }
                    if (semi >= toks.size()) {
                        SdgFail(report, verbose, fileName, callLine, "unterminated statement on null guard");
                        return;
                    }
                    body = SdgSlice(toks, closeCond + 1, semi + 1);
                    afterGuardIdx = semi + 1;
                }
                if (!SdgIsExpectedReturn(fileName, body)) {
                    SdgFail(report, verbose, fileName, callLine, "null guard does not return the expected value");
                    return;
                }
                for (size_t m = afterGuardIdx; m + 1 < toks.size(); m++) {
                    if (toks[m].text == varName && toks[m + 1].text == "->") {
                        report.checkedPlaces++;
                        return;
                    }
                }
                SdgFail(report, verbose, fileName, callLine, "guarded drop variable has no -> dereference in block");
                return;
            }
        }
        if (toks[k].text == "{") {
            braceDepth++;
        } else if (toks[k].text == "}") {
            braceDepth--;
        } else if (toks[k].text == varName) {
            SdgFail(report, verbose, fileName, callLine, "drop variable is used or dereferenced before a null guard");
            return;
        } else if (toks[k].text == "RC_UNKNOWN_CHECK" || toks[k].text == "Flags_SetRandomizerInf") {
            SdgFail(report, verbose, fileName, callLine, "location is marked used before the drop null guard");
            return;
        } else if (braceDepth == 0 && toks[k].text == "return") {
            SdgFail(report, verbose, fileName, callLine, "block returns before null-checking drop variable");
            return;
        }
    }
    SdgFail(report, verbose, fileName, callLine, "assigned drop variable has no null guard in enclosing block");
}

void SdgInspectFile(const char* fileName, const std::string& rawText, SdgReport& report, bool verbose) {
    const std::string clean = SdgStripCommentsAndStrings(rawText);
    const size_t n = clean.size();
    size_t i = 0;
    while (i < n) {
        if (!SdgIsIdentStart(clean[i]) || (i > 0 && SdgIsIdentChar(clean[i - 1]))) {
            i++;
            continue;
        }
        const size_t callPos = i;
        while (i < n && SdgIsIdentChar(clean[i])) {
            i++;
        }
        const std::string ident = clean.substr(callPos, i - callPos);
        if (!SdgIsTrackedCall(ident)) {
            continue;
        }
        const int callLine = SdgLineAt(clean, callPos);
        size_t openParen = i;
        while (openParen < n && SdgIsSpace(clean[openParen])) {
            openParen++;
        }
        if (openParen >= n || clean[openParen] != '(') {
            SdgFail(report, verbose, fileName, callLine, "tracked drop/spawn identifier is not a direct call");
            continue;
        }
        size_t closeParen = 0;
        if (!SdgFindMatchingParen(clean, openParen, closeParen)) {
            SdgFail(report, verbose, fileName, callLine, "unclosed argument list on tracked drop/spawn call");
            continue;
        }
        size_t stmtStart = callPos;
        while (stmtStart > 0 && !SdgIsStmtBoundary(clean[stmtStart - 1])) {
            stmtStart--;
        }
        size_t stmtEnd = closeParen + 1;
        while (stmtEnd < n && !SdgIsStmtBoundary(clean[stmtEnd])) {
            stmtEnd++;
        }
        if (stmtEnd >= n || clean[stmtEnd] != ';') {
            SdgFail(report, verbose, fileName, callLine, "tracked drop/spawn result is used directly in control flow");
            continue;
        }
        const std::vector<SdgTok> pre = SdgTokenize(clean.substr(stmtStart, callPos - stmtStart));
        const std::vector<SdgTok> suf = SdgTokenize(clean.substr(closeParen + 1, stmtEnd - (closeParen + 1)));
        if (SdgIsDiscardedPrefix(pre) && suf.empty()) {
            continue;
        }
        std::string varName;
        if (!SdgExtractAssignedVar(pre, suf, varName)) {
            SdgFail(report, verbose, fileName, callLine, "tracked drop/spawn result is used without variable guard");
            continue;
        }
        size_t blockEnd = 0;
        if (!SdgFindEnclosingBlockEnd(clean, stmtEnd + 1, blockEnd)) {
            SdgFail(report, verbose, fileName, callLine, "unclosed block around tracked drop/spawn call");
            continue;
        }
        const std::string blockText = clean.substr(stmtEnd + 1, blockEnd - (stmtEnd + 1));
        SdgCheckVariableGuard(fileName, blockText, varName, callLine, report, verbose);
    }
}

bool SdgReplaceFirst(std::string& text, const char* target, const char* replacement) {
    const size_t at = text.find(target);
    if (at == std::string::npos) {
        return false;
    }
    text.replace(at, std::strlen(target), replacement);
    return true;
}

void SdgRunCounterfactuals(const std::vector<std::string>& texts, SdgReport& report) {
    {
        std::string mutated = texts[0];
        const bool edited = SdgReplaceFirst(mutated, "if (item00 == nullptr)", "if (false)");
        SdgReport cf;
        SdgInspectFile("ShuffleBeehives.cpp", mutated, cf, false);
        if (!edited || cf.failures == 0) {
            SdgFail(report, true, "ShuffleBeehives.cpp", 1, "counterfactual: removing item00 null guard did not fail");
        }
    }
    {
        std::string mutated = texts[7];
        const char* after = "treeIdentity->randomizerCheck = RC_UNKNOWN_CHECK; if (item00 == nullptr)";
        const bool edited = SdgReplaceFirst(mutated, "if (item00 == nullptr)", after);
        SdgReport cf;
        SdgInspectFile("ShuffleTrees.cpp", mutated, cf, false);
        if (!edited || cf.failures == 0) {
            SdgFail(report, true, "ShuffleTrees.cpp", 1, "counterfactual: marking tree used before guard did not fail");
        }
    }
    {
        std::string mutated = texts[9];
        const size_t guardAt = mutated.find("if (fairy == nullptr)");
        bool edited = false;
        if (guardAt != std::string::npos) {
            const size_t retAt = mutated.find("return true;", guardAt);
            if (retAt != std::string::npos) {
                mutated.replace(retAt, std::strlen("return true;"), "return false;");
                edited = true;
            }
        }
        SdgReport cf;
        SdgInspectFile("ShuffleFairies.cpp", mutated, cf, false);
        if (!edited || cf.failures == 0) {
            SdgFail(report, true, "ShuffleFairies.cpp", 1, "counterfactual: returning false on fairy did not fail");
        }
    }
    {
        std::string mutated = texts[9];
        const char* after = "OoT_WorldPickup_NoteHost(fairy, 0); if (fairy == nullptr)";
        const bool edited = SdgReplaceFirst(mutated, "if (fairy == nullptr)", after);
        SdgReport cf;
        SdgInspectFile("ShuffleFairies.cpp", mutated, cf, false);
        if (!edited || cf.failures == 0) {
            SdgFail(report, true, "ShuffleFairies.cpp", 1, "counterfactual: NoteHost before fairy guard did not fail");
        }
    }
    {
        std::string mutated = texts[4];
        mutated += "\nvoid SdgExtra(PlayState* p, Vec3f* pos) {\n";
        mutated += "    EnItem00* x = (EnItem00*)OoT_Item_DropCollectible2(p, pos, 0);\n";
        mutated += "    x->randoInf = 0;\n";
        mutated += "}\n";
        SdgReport cf;
        SdgInspectFile("ShufflePots.cpp", mutated, cf, false);
        if (cf.failures == 0) {
            SdgFail(report, true, "ShufflePots.cpp", 1, "counterfactual: unchecked assigned drop call did not fail");
        }
    }
    {
        std::string mutated = texts[4];
        mutated += "\nvoid SdgDirect(PlayState* p, Vec3f* pos) {\n";
        mutated += "    ((EnItem00*)OoT_Item_DropCollectible(p, pos, 0))->randoInf = 0;\n";
        mutated += "}\n";
        SdgReport cf;
        SdgInspectFile("ShufflePots.cpp", mutated, cf, false);
        if (cf.failures == 0) {
            SdgFail(report, true, "ShufflePots.cpp", 1, "counterfactual: unchecked direct drop call did not fail");
        }
    }
}

} // namespace

/**
 * @param sourceDir The source tree root (RSBS_SOURCE_DIR).
 * @return 0 when all 13 places are guarded and no unchecked call exists, 1 otherwise.
 */
extern "C" int OoT_ShuffledDropGuardTest_Run(const char* sourceDir) {
    printf("[TEST] oot-shuffled-drop-guard: checking 13 shuffled drop/fairy spawn sites across 10 OoT files (#2007)\n");
    if (sourceDir == nullptr || sourceDir[0] == '\0') {
        printf("[TEST] oot-shuffled-drop-guard: FAIL: RSBS_SOURCE_DIR is empty\n");
        return 1;
    }

    SdgReport report;
    std::vector<std::string> texts(kSdgFileCount);
    for (size_t idx = 0; idx < kSdgFileCount; idx++) {
        texts[idx] = SdgReadSource(sourceDir, kSdgFiles[idx]);
        if (texts[idx].empty()) {
            SdgFail(report, true, kSdgFiles[idx], 1, "source file could not be read under RSBS_SOURCE_DIR");
            continue;
        }
        SdgInspectFile(kSdgFiles[idx], texts[idx], report, true);
    }

    if (report.checkedPlaces != kSdgExpectedPlaces) {
        printf("[TEST] oot-shuffled-drop-guard: FAIL: checked %d places, want %d\n", report.checkedPlaces,
               kSdgExpectedPlaces);
        report.failures++;
    }

    if (report.failures == 0) {
        SdgRunCounterfactuals(texts, report);
    }

    if (report.failures != 0) {
        printf("[TEST] FAIL (oot-shuffled-drop-guard): %d failure(s)\n", report.failures);
        return 1;
    }
    printf("[TEST] PASS: oot-shuffled-drop-guard (%d guarded sites verified)\n", report.checkedPlaces);
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
