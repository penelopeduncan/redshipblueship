/**
 * @file oot_items_text_hookify_test.cpp
 * ROM-free, display-free lock for the #1753 items/text hookify backport (SoH
 * e628cf057, upstream PR 7209; d9ebce9f9, upstream PR 6278; 412b60a02,
 * upstream PR 6520; b81d47d79, upstream PR 6881). CTest label "redship", row
 * OoTItemsTextHookify in CMake/SingleExecutable.cmake, dispatch
 * "oot-items-text-hookify" in src/common/test_runner.cpp.
 *
 * WHAT IT DRIVES. Each of the four hook files' ShipInit registrars
 * (Items/BlueFireArrows.cpp, Items/AdditionalReticles.cpp, Text/TextSpeed.cpp,
 * Text/BetterOwl.cpp), found in ShipInit::GetAll() by registration site, then
 * the REAL GameInteractor_Should dispatch over zeroed static game structs.
 *
 * THE LEGS.
 *   (R) Registrars present under "*" and each expected key.
 *   (off) All six keys cleared (first and last): every answer is the default
 *         passed in and no stand-in field changes.
 *   (1) Blue Fire Arrows: dmgFlags & DMG_ARROW_ICE on cylinder1/cylinder2 ->
 *       true; old CheckAC pointer with null acHitInfo -> false; DMG_ARROW_FIRE
 *       -> false.
 *   (2) Reticles: VB_DRAW_ADDITIONAL_RETICLES hook count tracks BowReticle and
 *       BoomerangReticle; Hookshot held (true), Bow with null heldActor (false),
 *       and Boomerang with BoomerangReticle off (false) confirm the hook never
 *       overrides the result.
 *   (3) Text Speed 3: fast crawl (normal & clamped), slow crawl, quicktext,
 *       softlock fix.
 *   (4) Text Speed 6: instant crawl sets textDrawPos = decodedTextLen + 1.
 *   (5) Text Speed 1, Slow Text Speed 3: slow crawl timer steps, quicktext
 *       returns default.
 *   (6) Better Owl on: textId 0x2066 sets choiceIndex 1; 0x1234 leaves 0.
 *
 * MOVE IN FIRST PERSON (#1753: SoH 97fb13cbe, upstream PR 7189; 3e0225272,
 * upstream PR 6104; VB_PLAYER_MODIFY_FIRST_PERSON_SPEED from bd8a5825f).
 * FirstPerson.cpp's registrar and SpeedModifiers.cpp's (the Bunny Hood's
 * first-person answer), then the REAL dispatch with a zeroed Player standing in
 * first person (unk_6AD 1), the stick pushed (OoT_sControlStickMagnitude 60,
 * clamped to unk_880 4.0) and REG(19) large enough to reach the target in one
 * step.
 *   (7R) FirstPerson.cpp registers under "*", Move in First Person and Right
 *        Stick Aiming once each; SpeedModifiers.cpp under "*".
 *   (7a) Move in First Person on, Right Stick Aiming off: no hook answers; the
 *        left stick aims, the deceleration is not replaced, the yaw stays
 *        aligned.
 *   (7b) Both on, on land: the left stick stops aiming; the deceleration is
 *        replaced and Link takes speed 4.0 and the stick's yaw (stick angle +
 *        camera input yaw); unk_6AD is 1 again afterwards; the yaw is not
 *        realigned while he moves, and is once he stops.
 *   (7c) Both on, in water: the speed is capped at the swim speed
 *        (R_RUN_SPEED_LIMIT / 100 * 0.8 = 2.0), and VB_PLAYER_MODIFY_FIRST_PERSON_SPEED
 *        is not asked at all (a counting hook stays at 0 with the Bunny Hood on
 *        and worn; the cap alone would hide an ask made before it).
 *   (7d) Bunny Hood Effect on: wearing the hood, land speed 6.0 (the hood's 1.5
 *        run factor, asked through VB_PLAYER_MODIFY_FIRST_PERSON_SPEED and read
 *        through OoT_BunnyHoodEffectMode); not wearing it, 4.0; and the hook
 *        multiplies a speed it is asked about directly.
 *   (7S) Source: z_player.c asks VB_PLAYER_FIRST_PERSON_DECELERATE twice and
 *        VB_PLAYER_FIRST_PERSON_ALIGN_YAW once, all inside
 *        Player_Action_8084B1D8 (the first-person action), so the movement runs
 *        only in first person; VB_PLAYER_AIM_WITH_LEFT_STICK four times inside
 *        func_8084ABD8; no inline MoveInFirstPerson read is left; and the
 *        Bindings window greys the row out while Right Stick Aiming is off.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under C++.
#include <z64.h>
#include "overlays/actors/ovl_Bg_Ice_Shelter/z_bg_ice_shelter.h"

#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/Enhancements/enhancementTypes.h" // BUNNY_HOOD_FAST

#include <climits>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

extern "C" {
extern SaveContext gSaveContext;
extern PlayState* OoT_gPlayState;
extern GameInfo* gGameInfo;
extern f32 OoT_sControlStickMagnitude;
extern s16 OoT_sControlStickAngle;
s16 OoT_Camera_GetInputDirYaw(Camera* camera);
}

namespace {

#define ITH_ASSERT(cond, ...)                                 \
    do {                                                      \
        if (!(cond)) {                                        \
            printf("[TEST] FAIL (oot-items-text-hookify): "); \
            printf(__VA_ARGS__);                              \
            printf(" (%s:%d)\n", __FILE__, __LINE__);         \
            return 1;                                         \
        }                                                     \
    } while (0)

const char* const kBlueFireKey = CVAR_ENHANCEMENT("BlueFireArrows");
const char* const kBowReticleKey = CVAR_ENHANCEMENT("BowReticle");
const char* const kBoomerangReticleKey = CVAR_ENHANCEMENT("BoomerangReticle");
const char* const kTextSpeedKey = CVAR_ENHANCEMENT("TextSpeed");
const char* const kSlowTextSpeedKey = CVAR_ENHANCEMENT("SlowTextSpeed");
const char* const kBetterOwlKey = CVAR_ENHANCEMENT("BetterOwl");
const char* const kMoveInFirstPersonKey = CVAR_SETTING("MoveInFirstPerson");
const char* const kRightStickAimKey = CVAR_SETTING("Controls.RightStickAim");
const char* const kBunnyHoodKey = CVAR_ENHANCEMENT("MMBunnyHood");

const char* const kAllKeys[] = {
    kBlueFireKey,  kBowReticleKey,        kBoomerangReticleKey, kTextSpeedKey, kSlowTextSpeedKey,
    kBetterOwlKey, kMoveInFirstPersonKey, kRightStickAimKey,    kBunnyHoodKey,
};
constexpr int kAllKeyCount = 9;
constexpr int kUnset = INT_MIN;

const char* const kBlueFireFile = "BlueFireArrows.cpp";
const char* const kReticlesFile = "AdditionalReticles.cpp";
const char* const kTextSpeedFile = "TextSpeed.cpp";
const char* const kBetterOwlFile = "BetterOwl.cpp";
const char* const kFirstPersonFile = "FirstPerson.cpp";
const char* const kSpeedModifiersFile = "SpeedModifiers.cpp";

struct SiteExpect {
    const char* file;
    const char* key;
    int count;
};

const SiteExpect kSites[] = {
    { kBlueFireFile, "*", 1 },  { kBlueFireFile, "IS_RANDO", 1 },     { kBlueFireFile, kBlueFireKey, 1 },
    { kReticlesFile, "*", 1 },  { kReticlesFile, kBowReticleKey, 1 }, { kReticlesFile, kBoomerangReticleKey, 1 },
    { kTextSpeedFile, "*", 1 }, { kTextSpeedFile, kTextSpeedKey, 1 }, { kTextSpeedFile, kSlowTextSpeedKey, 1 },
    { kBetterOwlFile, "*", 1 }, { kBetterOwlFile, kBetterOwlKey, 1 },
};

// (7R)
const SiteExpect kFirstPersonSites[] = {
    { kFirstPersonFile, "*", 1 },
    { kFirstPersonFile, kMoveInFirstPersonKey, 1 },
    { kFirstPersonFile, kRightStickAimKey, 1 },
    { kSpeedModifiersFile, "*", 1 },
};

PlayState sPlay;
Player sPlayer;
BgIceShelter sShelter;
ColliderInfo sHitInfo;
Actor sArrow;
Actor sArrowIce;
GameInfo sGameInfo;

bool IsSiteOf(const ShipInitEntry& entry, const char* want) {
    const std::string file = entry.registeredAt.file_name();
    const size_t n = strlen(want);
    if (file.size() < n || file.compare(file.size() - n, n, want) != 0) {
        return false;
    }
    return file.size() == n || file[file.size() - n - 1] == '/' || file[file.size() - n - 1] == '\\';
}

bool IsRowSite(const ShipInitEntry& entry) {
    return IsSiteOf(entry, kBlueFireFile) || IsSiteOf(entry, kReticlesFile) || IsSiteOf(entry, kTextSpeedFile) ||
           IsSiteOf(entry, kBetterOwlFile) || IsSiteOf(entry, kFirstPersonFile) || IsSiteOf(entry, kSpeedModifiersFile);
}

int CountSites(const char* file, const char* key) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (IsSiteOf(entry, file)) {
            found++;
        }
    }
    return found;
}

void RunSitesUnder(const char* key) {
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (IsRowSite(entry)) {
            entry.initFunc();
        }
    }
}

void ClearAllKeys() {
    for (int i = 0; i < kAllKeyCount; i++) {
        CVarClear(kAllKeys[i]);
    }
}

void ResetFixtures() {
    memset(&sPlay, 0, sizeof(sPlay));
    memset(&sPlayer, 0, sizeof(sPlayer));
    memset(&sShelter, 0, sizeof(sShelter));
    memset(&sHitInfo, 0, sizeof(sHitInfo));
    memset(&sArrow, 0, sizeof(sArrow));
    memset(&sArrowIce, 0, sizeof(sArrowIce));
    memset(&sGameInfo, 0, sizeof(sGameInfo));
}

void BeginLeg() {
    ClearAllKeys();
    RunSitesUnder("*");
    ResetFixtures();
}

size_t ReticleHookCount() {
    GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, false, &sPlayer);
    return GameInteractor::RegisteredGameHooks<
               GameInteractor::OnVanillaBehavior>::functionsForID[VB_DRAW_ADDITIONAL_RETICLES]
        .size();
}

int CheckOffLeg(const char* label) {
    BeginLeg();
    sPlay.msgCtx.textDrawPos = 12;
    sPlay.msgCtx.textDelay = 2;
    sPlay.msgCtx.textDelayTimer = 5;
    sPlay.msgCtx.decodedTextLen = 40;
    sPlay.msgCtx.msgMode = MSGMODE_TEXT_DISPLAYING;
    sPlay.msgCtx.textId = 0x2066;
    sPlay.msgCtx.choiceIndex = 0;

    ITH_ASSERT(!GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter), "%s: VB_BG_ICE_SHELTER_MELT changed",
               label);
    ITH_ASSERT(GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, true, &sPlayer),
               "%s: VB_DRAW_ADDITIONAL_RETICLES(true) changed", label);
    ITH_ASSERT(!GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, false, &sPlayer),
               "%s: VB_DRAW_ADDITIONAL_RETICLES(false) changed", label);
    ITH_ASSERT(!GameInteractor_Should(VB_ENABLE_QUICKTEXT, false, 10), "%s: VB_ENABLE_QUICKTEXT(false) changed", label);
    ITH_ASSERT(GameInteractor_Should(VB_ENABLE_QUICKTEXT, true, 10), "%s: VB_ENABLE_QUICKTEXT(true) changed", label);
    ITH_ASSERT(!GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, false, 9),
               "%s: VB_FIX_TEXT_SPEED_SOFTLOCK(false) changed", label);
    ITH_ASSERT(GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, true, 15),
               "%s: VB_FIX_TEXT_SPEED_SOFTLOCK(true) changed", label);
    ITH_ASSERT(!GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10), "%s: VB_TEXT_CRAWL_FASTER(false) changed",
               label);
    ITH_ASSERT(!GameInteractor_Should(VB_OWL_CHOOSE_BETTER, false), "%s: VB_OWL_CHOOSE_BETTER(false) changed", label);

    ITH_ASSERT(sPlay.msgCtx.textDrawPos == 12 && sPlay.msgCtx.textDelay == 2 && sPlay.msgCtx.textDelayTimer == 5 &&
                   sPlay.msgCtx.decodedTextLen == 40 && sPlay.msgCtx.msgMode == MSGMODE_TEXT_DISPLAYING &&
                   sPlay.msgCtx.textId == 0x2066 && sPlay.msgCtx.choiceIndex == 0,
               "%s: stand-in msgCtx field mutated with options off", label);
    return 0;
}

// (7c) counts asks of VB_PLAYER_MODIFY_FIRST_PERSON_SPEED; file scope so a late call never touches a dead frame.
int sFirstPersonSpeedAsks = 0;

// A zeroed Player standing in first person with the stick pushed, on a PlayState whose active camera exists.
void FirstPersonFixture() {
    ResetFixtures();
    gGameInfo = &sGameInfo;
    REG(19) = 1000; // func_8083DF68's speed step: 10.0, so one call reaches any target here
    REG(45) = 250;  // R_RUN_SPEED_LIMIT: swim cap 2.5 * 0.8 = 2.0
    sPlay.cameraPtrs[0] = &sPlay.mainCamera;
    sPlay.activeCamera = 0;
    sPlay.mainCamera.inputDir.y = 0x1000;
    OoT_sControlStickMagnitude = 60.0f;
    OoT_sControlStickAngle = 0x2000;
    sPlayer.unk_6AD = 1;
    sPlayer.unk_880 = 4.0f; // the stick's raw target (about 6.6) is clamped to this
    sPlayer.yaw = 0;
    sPlayer.actor.shape.rot.y = 0;
}

void ArmFirstPerson(int move, int rightStick, int bunny) {
    BeginLeg();
    if (move) {
        CVarSetInteger(kMoveInFirstPersonKey, 1);
    }
    if (rightStick) {
        CVarSetInteger(kRightStickAimKey, 1);
    }
    if (bunny) {
        CVarSetInteger(kBunnyHoodKey, BUNNY_HOOD_FAST);
    }
    RunSitesUnder("*");
    FirstPersonFixture();
}

int FirstPersonLegs() {
    // (7a) Right Stick Aiming off: Move in First Person alone arms nothing.
    ArmFirstPerson(1, 0, 0);
    ITH_ASSERT(GameInteractor_Should(VB_PLAYER_AIM_WITH_LEFT_STICK, true, &sPlayer),
               "(7a): the left stick stopped aiming with Right Stick Aiming off");
    ITH_ASSERT(GameInteractor_Should(VB_PLAYER_FIRST_PERSON_DECELERATE, true, &sPlayer),
               "(7a): the first-person deceleration was replaced with Right Stick Aiming off");
    sPlayer.linearVelocity = 3.0f;
    ITH_ASSERT(GameInteractor_Should(VB_PLAYER_FIRST_PERSON_ALIGN_YAW, true, &sPlayer),
               "(7a): the yaw stopped aligning with Right Stick Aiming off");

    // (7b) Both on, on land.
    ArmFirstPerson(1, 1, 0);
    const s16 expectYaw = static_cast<s16>(0x2000 + OoT_Camera_GetInputDirYaw(&sPlay.mainCamera));
    ITH_ASSERT(!GameInteractor_Should(VB_PLAYER_AIM_WITH_LEFT_STICK, true, &sPlayer),
               "(7b): the left stick still aims with both options on");
    ITH_ASSERT(!GameInteractor_Should(VB_PLAYER_FIRST_PERSON_DECELERATE, true, &sPlayer),
               "(7b): the first-person deceleration was not replaced");
    ITH_ASSERT(sPlayer.linearVelocity == 4.0f, "(7b): land speed %f, expected 4.0",
               static_cast<double>(sPlayer.linearVelocity));
    ITH_ASSERT(sPlayer.yaw == expectYaw, "(7b): yaw 0x%X, expected the stick's 0x%X",
               static_cast<unsigned>(static_cast<u16>(sPlayer.yaw)),
               static_cast<unsigned>(static_cast<u16>(expectYaw)));
    ITH_ASSERT(sPlayer.unk_6AD == 1, "(7b): unk_6AD is %d after the movement, expected 1 (first person)",
               static_cast<int>(sPlayer.unk_6AD));
    ITH_ASSERT(!GameInteractor_Should(VB_PLAYER_FIRST_PERSON_ALIGN_YAW, true, &sPlayer),
               "(7b): the yaw was realigned to where Link faces while he moves");
    sPlayer.linearVelocity = 0.0f;
    ITH_ASSERT(GameInteractor_Should(VB_PLAYER_FIRST_PERSON_ALIGN_YAW, true, &sPlayer),
               "(7b): the yaw was not realigned once Link stopped");

    // (7c) Both on, in water, Bunny Hood on and worn: the swim cap, and no first-person speed hook.
    ArmFirstPerson(1, 1, 1);
    sPlayer.stateFlags1 |= PLAYER_STATE1_IN_WATER;
    sPlayer.currentMask = PLAYER_MASK_BUNNY;
    sFirstPersonSpeedAsks = 0;
    const HOOK_ID speedCounter = GameInteractor::Instance->RegisterGameHookForID<GameInteractor::OnVanillaBehavior>(
        VB_PLAYER_MODIFY_FIRST_PERSON_SPEED, [](GIVanillaBehavior, bool*, va_list) { sFirstPersonSpeedAsks++; });
    const bool replacedInWater = !GameInteractor_Should(VB_PLAYER_FIRST_PERSON_DECELERATE, true, &sPlayer);
    GameInteractor::Instance->UnregisterGameHookForID<GameInteractor::OnVanillaBehavior>(speedCounter);
    ITH_ASSERT(replacedInWater, "(7c): the first-person deceleration was not replaced in water");
    ITH_ASSERT(sPlayer.linearVelocity == 2.0f, "(7c): swim speed %f, expected the 2.0 cap",
               static_cast<double>(sPlayer.linearVelocity));
    ITH_ASSERT(sFirstPersonSpeedAsks == 0, "(7c): VB_PLAYER_MODIFY_FIRST_PERSON_SPEED was asked %d time(s) in water",
               sFirstPersonSpeedAsks);

    // (7d) Bunny Hood Effect on, on land.
    ArmFirstPerson(1, 1, 1);
    sPlayer.currentMask = PLAYER_MASK_BUNNY;
    ITH_ASSERT(!GameInteractor_Should(VB_PLAYER_FIRST_PERSON_DECELERATE, true, &sPlayer),
               "(7d): the first-person deceleration was not replaced");
    ITH_ASSERT(sPlayer.linearVelocity == 6.0f, "(7d): speed %f in the Bunny Hood, expected 6.0",
               static_cast<double>(sPlayer.linearVelocity));
    f32 asked = 2.0f;
    ITH_ASSERT(GameInteractor_Should(VB_PLAYER_MODIFY_FIRST_PERSON_SPEED, true, &sPlayer, &asked) && asked == 3.0f,
               "(7d): VB_PLAYER_MODIFY_FIRST_PERSON_SPEED gave %f for 2.0 in the Bunny Hood, expected 3.0",
               static_cast<double>(asked));

    FirstPersonFixture();
    ITH_ASSERT(!GameInteractor_Should(VB_PLAYER_FIRST_PERSON_DECELERATE, true, &sPlayer),
               "(7d): the first-person deceleration was not replaced");
    ITH_ASSERT(sPlayer.linearVelocity == 4.0f, "(7d): speed %f without the hood, expected 4.0",
               static_cast<double>(sPlayer.linearVelocity));
    return 0;
}

std::string ReadSource(const char* sourceDir, const char* relPath) {
    if (sourceDir == nullptr || sourceDir[0] == '\0') {
        return std::string();
    }
    std::ifstream in(std::string(sourceDir) + "/" + relPath, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

int CountIn(const std::string& text, const char* needle, size_t from, size_t to) {
    int found = 0;
    const size_t n = strlen(needle);
    for (size_t at = text.find(needle, from); at != std::string::npos && at + n <= to; at = text.find(needle, at + n)) {
        found++;
    }
    return found;
}

// The body of the function whose definition opens with `head`: from it to the first closing brace in column 0.
bool BodyOf(const std::string& text, const char* head, size_t* from, size_t* to) {
    *from = text.find(head);
    if (*from == std::string::npos) {
        return false;
    }
    *to = text.find("\n}", *from);
    return *to != std::string::npos;
}

int FirstPersonSourceLeg(const char* sourceDir) {
    const std::string player = ReadSource(sourceDir, "games/oot/src/overlays/actors/ovl_player_actor/z_player.c");
    ITH_ASSERT(!player.empty(), "(7S): could not read z_player.c under '%s'", sourceDir ? sourceDir : "(null)");
    size_t from = 0;
    size_t to = 0;
    ITH_ASSERT(BodyOf(player, "void Player_Action_8084B1D8(Player* this, PlayState* play) {", &from, &to),
               "(7S): Player_Action_8084B1D8's definition not found");
    ITH_ASSERT(CountIn(player, "VB_PLAYER_FIRST_PERSON_DECELERATE", 0, player.size()) == 2 &&
                   CountIn(player, "VB_PLAYER_FIRST_PERSON_DECELERATE", from, to) == 2,
               "(7S): VB_PLAYER_FIRST_PERSON_DECELERATE is not asked exactly twice, both in Player_Action_8084B1D8");
    ITH_ASSERT(CountIn(player, "VB_PLAYER_FIRST_PERSON_ALIGN_YAW", 0, player.size()) == 1 &&
                   CountIn(player, "VB_PLAYER_FIRST_PERSON_ALIGN_YAW", from, to) == 1,
               "(7S): VB_PLAYER_FIRST_PERSON_ALIGN_YAW is not asked exactly once, in Player_Action_8084B1D8");
    ITH_ASSERT(BodyOf(player, "s16 func_8084ABD8(PlayState* play, Player* this, s32 arg2, s16 arg3) {", &from, &to),
               "(7S): func_8084ABD8's definition not found");
    ITH_ASSERT(CountIn(player, "VB_PLAYER_AIM_WITH_LEFT_STICK", 0, player.size()) == 4 &&
                   CountIn(player, "VB_PLAYER_AIM_WITH_LEFT_STICK", from, to) == 4,
               "(7S): VB_PLAYER_AIM_WITH_LEFT_STICK is not asked exactly four times, all in func_8084ABD8");
    ITH_ASSERT(CountIn(player, "MoveInFirstPerson", 0, player.size()) == 0,
               "(7S): z_player.c still reads Move in First Person itself");

    const std::string window = ReadSource(sourceDir, "games/oot/soh/Enhancements/controls/SohInputEditorWindow.cpp");
    ITH_ASSERT(!window.empty(), "(7S): could not read SohInputEditorWindow.cpp");
    ITH_ASSERT(CountIn(window, "Forced off because Right Stick Aiming is disabled.", 0, window.size()) == 1,
               "(7S): the Move in First Person row is not greyed out while Right Stick Aiming is off");
    return 0;
}

int RunLegs(const char* sourceDir) {
    // (R) Registrars
    for (const auto& site : kSites) {
        const int count = CountSites(site.file, site.key);
        ITH_ASSERT(count == site.count, "%s: expected %d registrar(s) under \"%s\", got %d", site.file, site.count,
                   site.key, count);
    }
    for (const auto& site : kFirstPersonSites) {
        const int count = CountSites(site.file, site.key);
        ITH_ASSERT(count == site.count, "(7R) %s: expected %d registrar(s) under \"%s\", got %d", site.file, site.count,
                   site.key, count);
    }

    // (off) before
    if (CheckOffLeg("(off, before)") != 0) {
        return 1;
    }

    // (1) Blue Fire Arrows, key on
    BeginLeg();
    CVarSetInteger(kBlueFireKey, 1);
    RunSitesUnder(kBlueFireKey);

    sHitInfo.toucher.dmgFlags = DMG_ARROW_ICE;
    sShelter.cylinder1.info.acHitInfo = &sHitInfo;
    sShelter.cylinder1.base.ac = NULL;
    ITH_ASSERT(GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter),
               "(1a): cylinder1 ice arrow hit did not melt");

    ResetFixtures();
    sHitInfo.toucher.dmgFlags = DMG_ARROW_ICE;
    sShelter.cylinder2.info.acHitInfo = &sHitInfo;
    ITH_ASSERT(GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter),
               "(1b): cylinder2 ice arrow hit did not melt");

    ResetFixtures();
    sArrow.id = ACTOR_EN_ARROW;
    sArrowIce.id = ACTOR_ARROW_ICE;
    sArrow.child = &sArrowIce;
    sShelter.cylinder1.base.ac = &sArrow;
    ITH_ASSERT(!GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter),
               "(1c): legacy CheckAC pointer melted without acHitInfo");

    ResetFixtures();
    sHitInfo.toucher.dmgFlags = DMG_ARROW_FIRE;
    sShelter.cylinder1.info.acHitInfo = &sHitInfo;
    ITH_ASSERT(!GameInteractor_Should(VB_BG_ICE_SHELTER_MELT, false, &sShelter), "(1d): DMG_ARROW_FIRE melted red ice");

    // (2) Reticles
    BeginLeg();
    const size_t baseReticleHooks = ReticleHookCount();

    CVarSetInteger(kBowReticleKey, 1);
    RunSitesUnder(kBowReticleKey);
    ITH_ASSERT(ReticleHookCount() == baseReticleHooks + 1, "(2): BowReticle did not register 1 hook");

    CVarClear(kBowReticleKey);
    CVarSetInteger(kBoomerangReticleKey, 1);
    RunSitesUnder(kBoomerangReticleKey);
    ITH_ASSERT(ReticleHookCount() == baseReticleHooks + 1, "(2): BoomerangReticle did not register 1 hook");

    CVarClear(kBoomerangReticleKey);
    RunSitesUnder(kBoomerangReticleKey);
    ITH_ASSERT(ReticleHookCount() == baseReticleHooks, "(2): cleared reticle keys did not unregister hook");

    CVarSetInteger(kBowReticleKey, 1);
    RunSitesUnder(kBowReticleKey);
    ResetFixtures();
    sPlayer.heldActor = NULL;

    // The hook never overrides the result (*should stays unchanged).
    sPlayer.heldItemAction = PLAYER_IA_HOOKSHOT;
    ITH_ASSERT(GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, true, &sPlayer),
               "(2): Hookshot held did not keep true");

    // The hook never overrides the result (*should stays unchanged).
    sPlayer.heldItemAction = PLAYER_IA_BOW;
    ITH_ASSERT(!GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, false, &sPlayer),
               "(2): Bow with null heldActor changed false");

    // The hook never overrides the result (*should stays unchanged).
    sPlayer.heldItemAction = PLAYER_IA_BOOMERANG;
    ITH_ASSERT(!GameInteractor_Should(VB_DRAW_ADDITIONAL_RETICLES, false, &sPlayer),
               "(2): Boomerang with BoomerangReticle off changed false");

    // (3) Text Speed 3 (Slow Text Speed unset -> follows 3)
    BeginLeg();
    CVarSetInteger(kTextSpeedKey, 3);
    RunSitesUnder(kTextSpeedKey);

    sPlay.msgCtx.textDelay = 0;
    sPlay.msgCtx.decodedTextLen = 40;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10) && sPlay.msgCtx.textDrawPos == 13,
               "(3): fast crawl expected true and textDrawPos 13");

    sPlay.msgCtx.decodedTextLen = 11;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10) && sPlay.msgCtx.textDrawPos == 12,
               "(3): clamped fast crawl expected true and textDrawPos 12");

    sPlay.msgCtx.textDelay = 2;
    sPlay.msgCtx.textDelayTimer = 5;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10) && sPlay.msgCtx.textDelayTimer == 2,
               "(3): slow crawl timer 5 expected true and 2");

    sPlay.msgCtx.textDelayTimer = 0;
    ITH_ASSERT(!GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 10), "(3): slow crawl timer 0 expected false");

    sPlay.msgCtx.msgMode = MSGMODE_TEXT_DISPLAYING;
    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(GameInteractor_Should(VB_ENABLE_QUICKTEXT, false, 10), "(3): quicktext i=10 expected true");
    ITH_ASSERT(!GameInteractor_Should(VB_ENABLE_QUICKTEXT, false, 5), "(3): quicktext i=5 expected false");

    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, false, 9) && sPlay.msgCtx.textDrawPos == 9,
               "(3): softlock default false next 9 expected true and 9");
    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(!GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, true, 12),
               "(3): softlock default true next 12 expected false");
    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(GameInteractor_Should(VB_FIX_TEXT_SPEED_SOFTLOCK, true, 15) && sPlay.msgCtx.textDrawPos == 15,
               "(3): softlock default true next 15 expected true and 15");

    // (4) Text Speed 6
    BeginLeg();
    CVarSetInteger(kTextSpeedKey, 6);
    RunSitesUnder(kTextSpeedKey);
    sPlay.msgCtx.decodedTextLen = 25;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 0) && sPlay.msgCtx.textDrawPos == 26,
               "(4): instant crawl expected true and decodedTextLen + 1");

    // (5) Text Speed 1, Slow Text Speed 3
    BeginLeg();
    CVarSetInteger(kTextSpeedKey, 1);
    CVarSetInteger(kSlowTextSpeedKey, 3);
    RunSitesUnder(kSlowTextSpeedKey);

    sPlay.msgCtx.textDelayTimer = 5;
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 0) && sPlay.msgCtx.textDelayTimer == 2,
               "(5): timer 5 expected true and 2");
    ITH_ASSERT(GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 0) && sPlay.msgCtx.textDelayTimer == 0,
               "(5): timer 2 expected true and 0");
    ITH_ASSERT(!GameInteractor_Should(VB_TEXT_CRAWL_FASTER, false, 0), "(5): timer 0 expected false");

    sPlay.msgCtx.msgMode = MSGMODE_TEXT_DISPLAYING;
    sPlay.msgCtx.textDrawPos = 12;
    ITH_ASSERT(!GameInteractor_Should(VB_ENABLE_QUICKTEXT, false, 10), "(5): quicktext false changed");
    ITH_ASSERT(GameInteractor_Should(VB_ENABLE_QUICKTEXT, true, 10), "(5): quicktext true changed");

    // (6) Better Owl on
    BeginLeg();
    CVarSetInteger(kBetterOwlKey, 1);
    RunSitesUnder(kBetterOwlKey);

    sPlay.msgCtx.textId = 0x2066;
    sPlay.msgCtx.choiceIndex = 0;
    GameInteractor_Should(VB_OWL_CHOOSE_BETTER, false);
    ITH_ASSERT(sPlay.msgCtx.choiceIndex == 1, "(6): textId 0x2066 did not set choiceIndex 1");

    sPlay.msgCtx.textId = 0x1234;
    sPlay.msgCtx.choiceIndex = 0;
    GameInteractor_Should(VB_OWL_CHOOSE_BETTER, false);
    ITH_ASSERT(sPlay.msgCtx.choiceIndex == 0, "(6): textId 0x1234 changed choiceIndex");

    // (7a)-(7d) Move in First Person
    if (FirstPersonLegs() != 0) {
        return 1;
    }

    // (7S)
    if (FirstPersonSourceLeg(sourceDir) != 0) {
        return 1;
    }

    // (off) after
    if (CheckOffLeg("(off, after)") != 0) {
        return 1;
    }

    return 0;
}

} // namespace

extern "C" int OoT_ItemsTextHookify_RunHeadless(const char* sourceDir) {
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    Context_SetCurrentGame(GAME_OOT);

    int saved[kAllKeyCount];
    for (int i = 0; i < kAllKeyCount; i++) {
        saved[i] = CVarGetInteger(kAllKeys[i], kUnset);
    }
    PlayState* const savedPlayState = OoT_gPlayState;
    const u8 savedQuestId = gSaveContext.ship.quest.id;
    GameInfo* const savedGameInfo = gGameInfo;
    const f32 savedStickMagnitude = OoT_sControlStickMagnitude;
    const s16 savedStickAngle = OoT_sControlStickAngle;

    OoT_gPlayState = &sPlay;
    gSaveContext.ship.quest.id = QUEST_NORMAL;
    const int rc = RunLegs(sourceDir);

    for (int i = 0; i < kAllKeyCount; i++) {
        if (saved[i] == kUnset) {
            CVarClear(kAllKeys[i]);
        } else {
            CVarSetInteger(kAllKeys[i], saved[i]);
        }
    }
    OoT_gPlayState = savedPlayState;
    gSaveContext.ship.quest.id = savedQuestId;
    gGameInfo = savedGameInfo;
    OoT_sControlStickMagnitude = savedStickMagnitude;
    OoT_sControlStickAngle = savedStickAngle;
    RunSitesUnder("*");
    Context_SetCurrentGame(prevGame);

    if (rc == 0) {
        printf("[TEST] oot-items-text-hookify: PASS\n");
    }
    return rc;
}

#endif // RSBS_SINGLE_EXECUTABLE
