/**
 * @file test_oot_custom_equipment_fallback.c
 * @brief Source lock for the OoT custom-equipment fallback port (#1846, SoH 6e4c010ff).
 *
 * The patched handlers are static inside customequipment.cpp and only act when
 * a custom-equipment pack is loaded (no custom pack ships in the repo), so this
 * ROM-free, display-free row locks the ported fallback, sword-lookup, child
 * hand DL, and dummy-player checks directly against the comment-stripped source.
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE (compiled as C++).
 */

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <string>

namespace {

int sCefFailures = 0;

void CefFail(const char* detail) {
    printf("  [FAIL] %s\n", detail);
    sCefFailures++;
}

void CefCheck(bool cond, const char* detail) {
    if (!cond) {
        CefFail(detail);
    }
}

std::string CefReadSource(const char* rel) {
#ifdef RSBS_SOURCE_DIR
    std::ifstream in(std::string(RSBS_SOURCE_DIR) + "/" + rel, std::ios::binary);
    if (!in.good()) {
        return std::string();
    }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
#else
    (void)rel;
    return std::string();
#endif
}

std::string CefStripComments(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '/' && i + 1 < text.size() && text[i + 1] == '/') {
            while (i < text.size() && text[i] != '\n') {
                i++;
            }
            if (i < text.size()) {
                out.push_back('\n');
            }
        } else if (text[i] == '/' && i + 1 < text.size() && text[i + 1] == '*') {
            const size_t end = text.find("*/", i + 2);
            i = (end == std::string::npos) ? text.size() : end + 1;
            out.push_back(' ');
        } else {
            out.push_back(text[i]);
        }
    }
    return out;
}

size_t CefMatchClose(const std::string& text, size_t open) {
    const char o = text[open];
    const char c = (o == '{') ? '}' : ')';
    int depth = 0;
    for (size_t q = open; q < text.size(); q++) {
        if (text[q] == o) {
            depth++;
        } else if (text[q] == c && --depth == 0) {
            return q + 1;
        }
    }
    return std::string::npos;
}

std::string CefBodyOf(const std::string& src, const std::string& name) {
    const std::string needle = name + "(";
    const bool head = name.find(' ') != std::string::npos;
    size_t at = 0;
    while ((at = src.find(needle, at)) != std::string::npos) {
        const size_t lineStart =
            at == 0 || src.rfind('\n', at - 1) == std::string::npos ? 0 : src.rfind('\n', at - 1) + 1;
        const std::string prefix = src.substr(lineStart, at - lineStart);
        const bool topLevel = head ? prefix.empty()
                                   : !prefix.empty() && prefix[0] != ' ' && prefix[0] != '\t' &&
                                         prefix.find_first_of("(;=#{}") == std::string::npos &&
                                         (prefix.back() == ' ' || prefix.back() == '*');
        if (topLevel) {
            size_t p = CefMatchClose(src, at + name.size());
            while (p != std::string::npos && p < src.size() &&
                   (src[p] == ' ' || src[p] == '\n' || src[p] == '\t')) {
                p++;
            }
            if (p != std::string::npos && p < src.size() && src[p] == '{') {
                const size_t end = CefMatchClose(src, p);
                if (end != std::string::npos) {
                    return src.substr(p, end - p);
                }
            }
        }
        at += needle.size();
    }
    return std::string();
}

std::string CefCollapseWhitespace(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    bool inSpace = true;
    for (unsigned char ch : text) {
        if (std::isspace(ch) != 0) {
            if (!inSpace) {
                out.push_back(' ');
                inSpace = true;
            }
        } else {
            out.push_back(static_cast<char>(ch));
            inSpace = false;
        }
    }
    if (!out.empty() && out.back() == ' ') {
        out.pop_back();
    }
    return out;
}

std::string CefInnerTrimmed(const std::string& body) {
    if (body.size() < 2 || body.front() != '{' || body.back() != '}') {
        return std::string();
    }
    return CefCollapseWhitespace(body.substr(1, body.size() - 2));
}

bool CefInOrder(const std::string& text, std::initializer_list<const char*> needles) {
    size_t at = 0;
    for (const char* needle : needles) {
        at = text.find(needle, at);
        if (at == std::string::npos) {
            return false;
        }
        at += std::strlen(needle);
    }
    return true;
}

void CefCheckLongswordHand(const std::string& body, const char* funcName, const char* customTag) {
    const std::string collapsed = CefCollapseWhitespace(body);
    CefCheck(collapsed.find("leftHandClosed = isChild ? gLinkChildLeftFistNearDL : gLinkAdultLeftHandClosedNearDL;") !=
                 std::string::npos,
             (std::string("(4) ") + funcName + " does not declare child-aware leftHandClosed").c_str());

    const std::string expectedEntry = std::string("\"") + customTag + "\", leftHandClosed }";
    CefCheck(collapsed.find(expectedEntry) != std::string::npos,
             (std::string("(4) ") + funcName + " does not pass leftHandClosed after " + customTag).c_str());

    CefCheck(collapsed.find("gLinkAdultLeftHandClosedNearDL }") == std::string::npos,
             (std::string("(4) ") + funcName + " still passes gLinkAdultLeftHandClosedNearDL }").c_str());
}

} // namespace

static TestResult OoTCustomEquipmentFallback_Run(void) {
    printf("[TEST] oot-custom-equipment-fallback: OoT custom equipment fallback, sword lookup, child hand DL and "
           "dummy player checks match SoH 6e4c010ff (#1846)\n");
    sCefFailures = 0;

    const std::string raw = CefReadSource("games/oot/soh/Enhancements/customequipment.cpp");
    if (raw.empty()) {
        CefFail("(0) could not read games/oot/soh/Enhancements/customequipment.cpp (RSBS_SOURCE_DIR)");
        printf("[TEST] oot-custom-equipment-fallback: FAIL\n");
        return TEST_FAIL;
    }

    const std::string code = CefStripComments(raw);
    const std::string updatePatch = CefBodyOf(code, "void UpdatePatchCustomEquipmentDlists");
    const std::string getSword = CefBodyOf(code, "static u8 GetEquippedSwordItem");
    const std::string resolveChain = CefBodyOf(code, "static const char* ResolveCustomChain");
    const std::string bgsPatches = CefBodyOf(code, "static void ApplyBiggoronSwordPatches");
    const std::string longswordPatches = CefBodyOf(code, "static void ApplyBreakableLongswordPatches");
    const std::string isDummy = CefBodyOf(code, "static bool IsDummyPlayer");
    const std::string setModel = CefBodyOf(code, "static void UpdateCustomEquipmentSetModel");
    const std::string refresh = CefBodyOf(code, "static void RefreshCustomEquipment");

    // (0) All target function bodies must be found non-empty.
    CefCheck(!updatePatch.empty(), "(0) missing body for void UpdatePatchCustomEquipmentDlists");
    CefCheck(!getSword.empty(), "(0) missing body for static u8 GetEquippedSwordItem");
    CefCheck(!resolveChain.empty(), "(0) missing body for static const char* ResolveCustomChain");
    CefCheck(!bgsPatches.empty(), "(0) missing body for static void ApplyBiggoronSwordPatches");
    CefCheck(!longswordPatches.empty(), "(0) missing body for static void ApplyBreakableLongswordPatches");
    CefCheck(!isDummy.empty(), "(0) missing body for static bool IsDummyPlayer");
    CefCheck(!setModel.empty(), "(0) missing body for static void UpdateCustomEquipmentSetModel");
    CefCheck(!refresh.empty(), "(0) missing body for static void RefreshCustomEquipment");

    if (sCefFailures != 0) {
        printf("[TEST] oot-custom-equipment-fallback: FAIL\n");
        return TEST_FAIL;
    }

    // (1) UpdatePatchCustomEquipmentDlists starts with GetEquippedSwordItem(), and buttonItems[0] is gone.
    const std::string updateInner = CefInnerTrimmed(updatePatch);
    const std::string expectedStart = "const u8 equippedSword = GetEquippedSwordItem();";
    CefCheck(updateInner.compare(0, expectedStart.size(), expectedStart) == 0,
             "(1) UpdatePatchCustomEquipmentDlists does not start with GetEquippedSwordItem()");
    CefCheck(code.find("buttonItems[0]") == std::string::npos,
             "(1) customequipment.cpp still references buttonItems[0]");

    // (2) GetEquippedSwordItem maps CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD) to the equipped sword item.
    CefCheck(CefInOrder(getSword,
                        {
                            "CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD)",
                            "EQUIP_VALUE_SWORD_NONE",
                            "ITEM_NONE",
                            "EQUIP_VALUE_SWORD_KOKIRI",
                            "ITEM_SWORD_KOKIRI",
                            "EQUIP_VALUE_SWORD_MASTER",
                            "ITEM_SWORD_MASTER",
                            "EQUIP_VALUE_SWORD_BIGGORON",
                            "CHECK_OWNED_EQUIP_ALT(EQUIP_TYPE_SWORD, EQUIP_INV_SWORD_BROKENGIANTKNIFE)",
                            "return ITEM_SWORD_KNIFE;",
                            "return ITEM_SWORD_BGS;",
                        }),
             "(2) GetEquippedSwordItem does not match expected sword mapping tokens in order");

    // (3) ResolveCustomChain accepts custom-only paths via ResourceGetIsCustomByName(path).
    CefCheck(resolveChain.find("ResourceMgr_FileExists(path) || ResourceGetIsCustomByName(path)") != std::string::npos,
             "(3) ResolveCustomChain missing ResourceMgr_FileExists(path) || ResourceGetIsCustomByName(path)");

    // (4) Biggoron Sword and Breakable Longsword use child-aware leftHandClosed.
    CefCheckLongswordHand(bgsPatches, "ApplyBiggoronSwordPatches", "customBGS3");
    CefCheckLongswordHand(longswordPatches, "ApplyBreakableLongswordPatches", "customGK3");

    // (5) IsDummyPlayer check and removal of HasDummyPlayers / EquipmentAlwaysVisible block.
    CefCheck(CefInnerTrimmed(isDummy) == "return player != nullptr && player->actor.update == DummyPlayer_Update;",
             "(5) IsDummyPlayer body mismatch");
    CefCheck(setModel.find("IsDummyPlayer(player)") != std::string::npos,
             "(5) UpdateCustomEquipmentSetModel guard missing IsDummyPlayer(player)");
    CefCheck(refresh.find("IsDummyPlayer(GET_PLAYER(OoT_gPlayState))") != std::string::npos,
             "(5) RefreshCustomEquipment missing IsDummyPlayer(GET_PLAYER(OoT_gPlayState))");
    CefCheck(code.find("HasDummyPlayers") == std::string::npos,
             "(5) customequipment.cpp still contains HasDummyPlayers");
    CefCheck(code.find("EquipmentAlwaysVisible") == std::string::npos,
             "(5) customequipment.cpp still contains EquipmentAlwaysVisible");

    const bool pass = sCefFailures == 0;
    printf("[TEST] oot-custom-equipment-fallback: %s\n", pass ? "PASS" : "FAIL");
    return pass ? TEST_PASS : TEST_FAIL;
}
