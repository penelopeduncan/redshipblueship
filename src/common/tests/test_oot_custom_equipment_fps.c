/**
 * @file test_oot_custom_equipment_fps.c
 * @brief Source lock for OoT custom equipment cleanup and FPS model support
 *        (#1881, SoH 8c4d4738c / upstream PR 6396 and 30dcd7946 / upstream PR 6543).
 *
 * The patched handlers are static inside customequipment.cpp and only act when
 * a custom-equipment pack with FPS models is loaded (the repo ships none), so
 * this ROM-free, display-free row locks the cleanup and FPS model resolution
 * directly against customequipment.cpp and object_custom_equip.h.
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE right after
 * test_oot_custom_equipment_fallback.c (compiled as C++), reusing its
 * anonymous-namespace Cef* helpers.
 */

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>

namespace {

size_t CfpsCount(const std::string& text, const std::string& needle) {
    size_t n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size())) {
        n++;
    }
    return n;
}

void CfpsCheckCount(const std::string& text, const std::string& needle, size_t expected, const char* detail) {
    CefCheck(CfpsCount(text, needle) == expected, detail);
}

void CfpsCheckHeaderFps(const std::string& hdr, const char* name) {
    const std::string macro = std::string("#define dgCustomFPS") + name +
                              "DL \"__OTR__objects/object_custom_equip/gCustomFPS" + name + "DL\"";
    const std::string array =
        std::string("static const ALIGN_ASSET(2) char gCustomFPS") + name + "DL[] = dgCustomFPS" + name + "DL;";
    CefCheck(hdr.find(macro) != std::string::npos, (std::string("(3) object_custom_equip.h missing ") + macro).c_str());
    CefCheck(hdr.find(array) != std::string::npos, (std::string("(3) object_custom_equip.h missing ") + array).c_str());
}

} // namespace

static TestResult OoTCustomEquipmentFps_Run(void) {
    printf("[TEST] oot-custom-equipment-fps: OoT custom equipment cleanup and FPS model resolvers match SoH "
           "8c4d4738c and 30dcd7946 (#1881)\n");
    sCefFailures = 0;

    const std::string raw = CefReadSource("games/oot/soh/Enhancements/customequipment.cpp");
    const std::string hdr = CefReadSource("games/oot/assets/objects/object_custom_equip/object_custom_equip.h");
    if (raw.empty() || hdr.empty()) {
        CefFail("(0) could not read customequipment.cpp or object_custom_equip.h (RSBS_SOURCE_DIR)");
        printf("[TEST] oot-custom-equipment-fps: FAIL\n");
        return TEST_FAIL;
    }

    const std::string code = CefStripComments(raw);
    const std::string fpsSlingshot = CefBodyOf(code, "static const char* GetCustomFPSSlingshotDL");
    const std::string fpsBow = CefBodyOf(code, "static const char* GetCustomFPSBowDL");
    const std::string fpsHookshot = CefBodyOf(code, "static const char* GetCustomFPSHookshotDL");
    const std::string fpsLongshot = CefBodyOf(code, "static const char* GetCustomFPSLongshotDL");
    const std::string applyCommon = CefBodyOf(code, "static void ApplyCommonEquipmentPatches");
    const std::string updateEquip = CefBodyOf(code, "static void UpdateCustomEquipment");
    const std::string refreshEquip = CefBodyOf(code, "static void RefreshCustomEquipment");
    const std::string patchEquip = CefBodyOf(code, "static void PatchCustomEquipment");

    // (0) All target function bodies must be found non-empty.
    CefCheck(!fpsSlingshot.empty(), "(0) missing body for static const char* GetCustomFPSSlingshotDL");
    CefCheck(!fpsBow.empty(), "(0) missing body for static const char* GetCustomFPSBowDL");
    CefCheck(!fpsHookshot.empty(), "(0) missing body for static const char* GetCustomFPSHookshotDL");
    CefCheck(!fpsLongshot.empty(), "(0) missing body for static const char* GetCustomFPSLongshotDL");
    CefCheck(!applyCommon.empty(), "(0) missing body for static void ApplyCommonEquipmentPatches");
    CefCheck(!updateEquip.empty(), "(0) missing body for static void UpdateCustomEquipment");
    CefCheck(!refreshEquip.empty(), "(0) missing body for static void RefreshCustomEquipment");
    CefCheck(!patchEquip.empty(), "(0) missing body for static void PatchCustomEquipment");

    if (sCefFailures != 0) {
        printf("[TEST] oot-custom-equipment-fps: FAIL\n");
        return TEST_FAIL;
    }

    // (1) 8c4d4738c registrar moved to the end of customequipment.cpp.
    CefCheck(CefInOrder(patchEquip,
                        {
                            "COND_HOOK(OnPlayerSetModels, true, UpdateCustomEquipmentSetModel);",
                            "COND_HOOK(OnLinkEquipmentChange, true, UpdateCustomEquipment);",
                            "COND_HOOK(OnLinkSkeletonInit, true, UpdateCustomEquipment);",
                            "COND_HOOK(OnAssetAltChange, true, UpdateCustomEquipment);",
                        }),
             "(1) PatchCustomEquipment missing expected COND_HOOK registrations in order");

    const std::string regLine = "static RegisterShipInitFunc initFunc(PatchCustomEquipment);";
    const size_t regPos = code.find(regLine);
    const size_t updatePos = code.find("\nvoid UpdatePatchCustomEquipmentDlists() {");
    CefCheck(CfpsCount(code, regLine) == 1 && updatePos != std::string::npos && regPos > updatePos,
             "(1) RegisterShipInitFunc initFunc(PatchCustomEquipment) must appear once after "
             "UpdatePatchCustomEquipmentDlists");

    // (2) 8c4d4738c folded guards and cleaned declarations/includes.
    const std::string expectedGuard =
        "if (!GameInteractor::IsSaveLoaded() || OoT_gPlayState == nullptr || GET_PLAYER(OoT_gPlayState) == nullptr || "
        "IsDummyPlayer(GET_PLAYER(OoT_gPlayState))) { return; }";
    const std::string updateTrimmed = CefInnerTrimmed(updateEquip);
    const std::string refreshTrimmed = CefInnerTrimmed(refreshEquip);
    CefCheck(updateTrimmed.compare(0, expectedGuard.size(), expectedGuard) == 0,
             "(2) UpdateCustomEquipment does not start with folded guard");
    CefCheck(refreshTrimmed.compare(0, expectedGuard.size(), expectedGuard) == 0,
             "(2) RefreshCustomEquipment does not start with folded guard");
    CefCheck(updateEquip.find("Player* player =") == std::string::npos && updateEquip.find("NULL") == std::string::npos,
             "(2) UpdateCustomEquipment still contains Player* player = or NULL");
    CefCheck(refreshEquip.find("Player* player =") == std::string::npos &&
                 refreshEquip.find("NULL") == std::string::npos,
             "(2) RefreshCustomEquipment still contains Player* player = or NULL");
    CefCheck(code.find("z_en_elf.h") == std::string::npos && code.find("\"soh_assets.h\"") == std::string::npos &&
                 code.find("\"kaleido.h\"") == std::string::npos &&
                 code.find("Overlay_DisplayText") == std::string::npos,
             "(2) customequipment.cpp still contains removed includes or Overlay_DisplayText");
    CefCheck(CefInOrder(code,
                        {
                            "extern \"C\" {",
                            "#include \"variables.h\"",
                            "#include \"macros.h\"",
                            "extern SaveContext gSaveContext;",
                            "extern PlayState* OoT_gPlayState;",
                            "}",
                            "void DummyPlayer_Update(Actor* actor, PlayState* play);",
                        }),
             "(2) customequipment.cpp missing expected extern \"C\" include/declaration block order");
    CefCheck(CfpsCount(code, "extern PlayState* OoT_gPlayState;") == 1,
             "(2) extern PlayState* OoT_gPlayState; must occur exactly once");

    // (3) 30dcd7946 object_custom_equip.h FPS asset declarations.
    CfpsCheckHeaderFps(hdr, "Bow");
    CfpsCheckHeaderFps(hdr, "Slingshot");
    CfpsCheckHeaderFps(hdr, "Hookshot");
    CfpsCheckHeaderFps(hdr, "Longshot");

    // (4) 30dcd7946 FPS resolver functions.
    CefCheck(CefInnerTrimmed(fpsSlingshot) ==
                 "return ResolveCustomChain({ gCustomFPSSlingshotDL, gCustomSlingshotDL });",
             "(4) GetCustomFPSSlingshotDL body mismatch");
    CefCheck(CefInnerTrimmed(fpsBow) == "return ResolveCustomChain({ gCustomFPSBowDL, gCustomBowDL });",
             "(4) GetCustomFPSBowDL body mismatch");
    CefCheck(CefInnerTrimmed(fpsHookshot) == "return ResolveCustomChain({ gCustomFPSHookshotDL, gCustomHookshotDL });",
             "(4) GetCustomFPSHookshotDL body mismatch");
    CefCheck(CefInnerTrimmed(fpsLongshot) == "return ResolveCustomChain({ gCustomFPSLongshotDL, gCustomLongshotDL });",
             "(4) GetCustomFPSLongshotDL body mismatch");

    // (5) 30dcd7946 ApplyCommonEquipmentPatches FPS entries and third-person preservation.
    const std::string common = CefCollapseWhitespace(applyCommon);
    CfpsCheckCount(common,
                   "{ gLinkAdultRightHandHoldingHookshotFarDL, GetCustomFPSHookshotDL(), "
                   "\"customHookshotFPS1\", \"customHookshotFPS2\", \"customHookshotFPS3\", fpsHand }",
                   1, "(5) missing Hookshot FPS entry with GetCustomFPSHookshotDL()");
    CfpsCheckCount(common,
                   "{ gLinkAdultRightHandHoldingHookshotFarDL, GetCustomFPSLongshotDL(), "
                   "\"customHookshotFPS1\", \"customHookshotFPS2\", \"customHookshotFPS3\", fpsHand }",
                   1, "(5) missing Longshot FPS entry with GetCustomFPSLongshotDL()");
    CfpsCheckCount(common,
                   "{ gLinkAdultRightHandHoldingBowFirstPersonDL, GetCustomFPSBowDL(), \"customBowFPS1\", "
                   "\"customBowFPS2\", \"customBowFPS3\", fpsHand }",
                   1, "(5) missing Bow FPS entry with GetCustomFPSBowDL()");
    CfpsCheckCount(common,
                   "{ gLinkChildRightArmStretchedSlingshotDL, GetCustomFPSSlingshotDL(), "
                   "\"customSlingshotFPS1\", \"customSlingshotFPS2\", \"customSlingshotFPS3\", fpsHand }",
                   2, "(5) missing Slingshot FPS entries with GetCustomFPSSlingshotDL()");

    CefCheck(common.find("gLinkAdultRightHandHoldingHookshotFarDL, gCustomHookshotDL") == std::string::npos &&
                 common.find("gLinkAdultRightHandHoldingHookshotFarDL, gCustomLongshotDL") == std::string::npos &&
                 common.find("gLinkAdultRightHandHoldingBowFirstPersonDL, gCustomBowDL") == std::string::npos &&
                 common.find("gLinkChildRightArmStretchedSlingshotDL, gCustomSlingshotDL") == std::string::npos,
             "(5) first-person entries still reference third-person DLs directly");

    CfpsCheckCount(common, "{ gLinkAdultRightHandHoldingHookshotNearDL, gCustomHookshotDL, \"customHookshot1\"", 1,
                   "(5) Hookshot third-person entry count changed");
    CfpsCheckCount(common, "{ gLinkAdultRightHandHoldingHookshotNearDL, gCustomLongshotDL, \"customHookshot1\"", 1,
                   "(5) Longshot third-person entry count changed");
    CfpsCheckCount(common, "{ gLinkAdultRightHandHoldingBowNearDL, gCustomBowDL, \"customBow1\"", 1,
                   "(5) Bow third-person entry count changed");
    CfpsCheckCount(common, "{ gLinkChildRightHandHoldingSlingshotNearDL, gCustomSlingshotDL, \"customSlingshot1\"", 2,
                   "(5) Slingshot third-person entry count changed");

    const bool pass = sCefFailures == 0;
    printf("[TEST] oot-custom-equipment-fps: %s\n", pass ? "PASS" : "FAIL");
    return pass ? TEST_PASS : TEST_FAIL;
}
