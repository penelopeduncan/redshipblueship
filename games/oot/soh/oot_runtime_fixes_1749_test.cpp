/**
 * @file oot_runtime_fixes_1749_test.cpp
 * ROM-free, display-free lock for eight small Ocarina of Time runtime fixes taken
 * from Ship of Harkinian for #1749. CTest label "redship", row
 * OoTRuntimeFixes1749 in CMake/SingleExecutable.cmake, dispatch
 * "oot-runtime-fixes-1749" in src/common/test_runner.cpp. Generates nothing.
 *
 * THE LEGS.
 *   (a) Text to speech (178471bf2 part b, upstream PR 6425):
 *       (a1) the three kaleidoscope banks, loaded from the source tree, speak
 *            Roc's Feather, the Blast Mask and the Stone Mask by their names
 *            (keys 156, 157, 158: this tree's item ids, not upstream's);
 *       (a2) a missing key reads "unknown" and does not throw, and so does any
 *            key of a bank that is null json (what InitTTSBank leaves with no
 *            OoT archive), which upstream's json::value() would throw on;
 *       (a3) from z64item.h, every item id after ITEM_NUT_UPGRADE_40 (the custom
 *            items) has a string key in all three banks.
 *   (b) Infinite Ammo (178471bf2 part c): with the Progressive Bombchu Bag at
 *       level 1 the real OnGameFrameUpdateInfiniteAmmo holds bombchus at 20,
 *       at level 2 at 30; the Single bag control still fills to 50.
 *   (c) Success chime (f19ad1e75, upstream PR 6309, with 9c321862c, upstream
 *       PR 6512): the cooldown is gameplayFrames + 120; a second success on the
 *       same frame is silent and one 121 frames later chimes with no frame hook
 *       run; after gameplayFrames is zeroed (a cross-game arrival) the chime is
 *       muted until the registrar's OnSceneInit reset runs, then sounds.
 *   (d) Time-saver registration (f19ad1e75): the registrar is keyed on IS_RANDO
 *       and the four TimeSavers keys; OnFlagSet is registered outside rando
 *       only while an option is on; a rando file gets no OnFlagSet,
 *       OnItemReceive or OnPlayerUpdate hook and two OnSceneInit hooks; a second
 *       pass registers no second OnLoadGame hook (the RSBS departure: that pass
 *       runs inside the OnLoadGame dispatch on a real load).
 *   (e) Blue warp in the credits (3b65eaa4e, upstream PR 6534): with Skip Story
 *       on, the real VB_PLAY_TRANSITION_CS hook rewrites the Deku Tree blue-warp
 *       arrival in normal play (the control) and leaves it alone in the end
 *       credits.
 *   (f) Item category (4729eef7c, upstream PR 6434): from source, the chest,
 *       both crates, the tree, the pot and the grass ask
 *       Randomizer_AdjustItemCategory and keep no inline bombchu copy, and the
 *       chest keeps a foreign host's category; the helper itself dresses owned
 *       bombchus as lesser and a small key under the Skeleton Key as junk.
 *   (g) One-point timers (695c05d33, upstream PR 6461), with Skip One Point
 *       Cutscenes on and off, through the real GameInteractor_Should dispatch:
 *       (g1) a light switch's VB_PLAY_ONEPOINT_ACTOR_CS zeroes its toggleDelay
 *            in any scene (SkipTimerDelay.cpp did it only in two Spirit Temple
 *            rooms, under Skip Misc Interactions);
 *       (g2) the Spirit Temple sun on the floor jumps its timer to 9;
 *       (g3) SkipWaterGateDelay.cpp registers under the One Point key, and the
 *            real BgSpot06Objects_GateWaitToOpen opens the Water Temple gate on
 *            the first frame (off: the timer counts down from 100);
 *       (g4) the real ObjSwitch_SetOn and ObjSwitch_SetOff leave no cooldown
 *            when the one-point cutscene is skipped (with the option off they
 *            would start a camera cutscene, which a row without a camera cannot
 *            run; the hook's own cooldownTimer write is the control);
 *       (g5) with the key never set, a normal file keeps the gate's wait and a
 *            randomizer file arms the skip on load, through the registrar's
 *            IS_RANDO key (an [RSBS] departure: upstream keys it on One Point
 *            only, so a default randomizer file kept the wait).
 *   (h) Bean planting (4122d8079, upstream PR 6473), with Skip Misc
 *       Interactions on and off: the real func_80B8FE00 (z_obj_bean.c) through
 *       the real dispatch keeps the soil's 60-frame wait only with the option
 *       off; from source, OoT_Player_ActionHandler_13 sets Link's 0x50-frame
 *       planting wait only inside the VB_PLAY_BEAN_PLANTING_CS test (Link's
 *       action handler cannot run without a ROM).
 *   (i) A randomizer item given without an actor (806398a65, upstream PR 6556:
 *       the Ganon's Castle Great Fairy's Double Defense under Skip Misc
 *       Interactions outside rando): the real GiveItemEntryWithoutActor takes a
 *       MOD_RANDOMIZER entry outside rando while Link is in a cutscene and holds
 *       nothing; a vanilla entry there still waits (the control), and takes
 *       when he holds an actor; in a randomizer file a vanilla entry now waits
 *       too, as upstream has it. From source, OoT_Player_ActionHandler_2 always
 *       shows the get-item cutscene for a MOD_RANDOMIZER entry and skips a
 *       drop's only for a MOD_NONE one (Link's handler needs a ROM). The
 *       TimeSaverQueueItem calls of the flag handler are a pure refactor.
 *   (j) Speed modifier (b6f227961, upstream PR 6465): the real Enhancements >
 *       Cheats page, built through AddMenuEnhancements, has the "Multiplier:"
 *       slider on gCheats.SpeedModifier.Value starting above 0 and below 100%
 *       (1%), up to 500%, default 100%.
 *   (k) Fishing record (256ab0163, upstream PR 6523): from source, Fishing_Init's
 *       no-record branch, child and adult, takes Customize Fishing's minimum
 *       (Fishing_GetMinimumRequiredScore) before the vanilla 6 or 7 lbs length.
 *   (l) Dropped config (ccfa31a24, upstream PR 6559): from source,
 *       SoH_HandleConfigDrop calls SohGui::MarkRandomizerMenusDirty after
 *       UpdateAllOptions, and that function marks both the Locations and the
 *       Tricks page.
 *
 * Every global the row writes (gSaveContext, OoT_gPlayState, the TTS banks, the
 * TimeSavers keys, the chime cooldown, the hooks it registered, the Rando
 * context) is put back before it returns, on pass or fail. The time-saver
 * hooks are put back by state, not by id: the registrar's COND_HOOKs drop the
 * ids a boot pass registered, so when a pass had run before the row, teardown
 * runs the registrar once more under the restored keys and save. One hook is
 * kept either way: the once-only OnLoadGame reset, whose function-static guard
 * in timesaver_hook_handlers.cpp would otherwise point at a dead hook and stop
 * every later pass in the process from registering it again (it only clears
 * the vanilla item queue on a load, which a boot pass registers anyway).
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under
// C++ (see oot_shared_kokiri_sword_test.cpp).
#include <z64.h>

#include <libultraship/bridge.h>
#include "context.h"
#include "soh/ShipInit.hpp"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/game-interactor/GameInteractor.h"
#include "soh/Enhancements/game-interactor/GameInteractor_Hooks.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/logic.h"
#include "soh/Enhancements/randomizer/item_category_adj.h"
#include "soh/SohGui/SohMenu.h" // (j): the Cheats page's Speed Modifier slider

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

extern "C" {
extern SaveContext gSaveContext;
extern PlayState* OoT_gPlayState;
#include "variables.h"
#include "macros.h"
#include "src/overlays/actors/ovl_Obj_Lightswitch/z_obj_lightswitch.h"
#include "src/overlays/actors/ovl_Bg_Jya_Bombchuiwa/z_bg_jya_bombchuiwa.h"
#include "src/overlays/actors/ovl_Bg_Spot06_Objects/z_bg_spot06_objects.h"
#include "src/overlays/actors/ovl_Obj_Switch/z_obj_switch.h"
#include "src/overlays/actors/ovl_Obj_Bean/z_obj_bean.h"
// z_bg_spot06_objects.c and z_obj_switch.c.
void BgSpot06Objects_GateWaitToOpen(BgSpot06Objects* thisx, PlayState* play);
void BgSpot06Objects_GateOpen(BgSpot06Objects* thisx, PlayState* play);
void ObjSwitch_SetOn(ObjSwitch* thisx, PlayState* play);
void ObjSwitch_SetOff(ObjSwitch* thisx, PlayState* play);
// z_obj_bean.c: the soil starts its wait once the bean is in.
void func_80B8FE00(ObjBean* thisx);
// z_actor.c.
s32 GiveItemEntryWithoutActor(PlayState* play, GetItemEntry getItemEntry);
// z_camera.c: the one-point handler writes it (timesaver_hook_handlers.cpp).
extern int32_t D_8011D3AC;
// code_800F7260.c: the sound request ring's write index; one request per sound.
extern u8 sSoundRequestWriteIndex;
// tts.cpp test bridges.
int OoT_Tts_TestSetBank(int bank, const char* jsonText);
void OoT_Tts_TestRestoreBanks(void);
int OoT_Tts_TestLookup(int bank, const char* key, const char* arg, char* out, size_t cap);
// timesaver_hook_handlers.cpp test bridges.
void OoT_TimeSaver_TestChime(void);
uint32_t OoT_TimeSaver_TestChimeCooldown(void);
void OoT_TimeSaver_TestSetChimeCooldown(uint32_t value);
}

// Cheats/Infinite/Ammo.cpp and TimeSavers/SkipCutscene/Story/SkipBlueWarp.cpp
// (C++ linkage there).
void OnGameFrameUpdateInfiniteAmmo();
void RegisterShouldPlayBlueWarp();

namespace {

int sRf1749Failures = 0;

void Rf1749Fail(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    printf("[TEST] oot-runtime-fixes-1749: FAIL: ");
    vprintf(fmt, args);
    printf("\n");
    va_end(args);
    sRf1749Failures++;
}

#define RF1749_CHECK(cond, ...)      \
    do {                             \
        if (!(cond)) {               \
            Rf1749Fail(__VA_ARGS__); \
        }                            \
    } while (0)

// tts.cpp's TextBank values (file-local there).
const int kRf1749BankMisc = 1;
const int kRf1749BankKaleido = 2;

const char* const kRf1749TimeSaverKeys[] = {
    CVAR_ENHANCEMENT("TimeSavers.SkipMiscInteractions"),
    CVAR_ENHANCEMENT("TimeSavers.SkipCutscene.BossIntro"),
    CVAR_ENHANCEMENT("TimeSavers.SkipCutscene.Story"),
    CVAR_ENHANCEMENT("TimeSavers.SkipCutscene.LearnSong"),
};
const char* const kRf1749StoryKey = CVAR_ENHANCEMENT("TimeSavers.SkipCutscene.Story");
const char* const kRf1749OnePointKey = CVAR_ENHANCEMENT("TimeSavers.SkipCutscene.OnePoint");

std::string Rf1749ReadFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.good()) {
        return std::string();
    }
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// The body of the function whose definition starts with `signature`, braces
// matched from the first '{' at or after the signature's start (a signature
// may end with the function's own opening brace); empty when not found.
std::string Rf1749FunctionBody(const std::string& source, const std::string& signature) {
    const size_t at = source.find(signature);
    if (at == std::string::npos) {
        return std::string();
    }
    const size_t open = source.find('{', at);
    if (open == std::string::npos) {
        return std::string();
    }
    int depth = 0;
    for (size_t i = open; i < source.size(); i++) {
        if (source[i] == '{') {
            depth++;
        } else if (source[i] == '}') {
            depth--;
            if (depth == 0) {
                return source.substr(open, i - open + 1);
            }
        }
    }
    return std::string();
}

std::string Rf1749BaseName(const char* path) {
    std::string out = (path != nullptr) ? path : "";
    std::replace(out.begin(), out.end(), '\\', '/');
    const size_t slash = out.rfind('/');
    return (slash == std::string::npos) ? out : out.substr(slash + 1);
}

// ---------------------------------------------------------------------------
// (a) text to speech

std::string Rf1749Lookup(int bank, const std::string& key, const char* arg, int* ok) {
    char out[256] = {};
    *ok = OoT_Tts_TestLookup(bank, key.c_str(), arg, out, sizeof(out));
    return std::string(out);
}

// The item enumerators from the one after ITEM_NUT_UPGRADE_40 up to, not
// including, ITEM_LAST_USED, in order (none of them has an explicit value).
std::vector<std::string> Rf1749CustomItemNames(const std::string& header) {
    std::vector<std::string> names;
    const size_t from = header.find("ITEM_NUT_UPGRADE_40,");
    const size_t to = header.find("ITEM_LAST_USED", from == std::string::npos ? 0 : from);
    if (from == std::string::npos || to == std::string::npos) {
        return names;
    }
    std::istringstream lines(header.substr(from, to - from));
    std::string line;
    bool first = true;
    while (std::getline(lines, line)) {
        if (first) { // the ITEM_NUT_UPGRADE_40 line itself
            first = false;
            continue;
        }
        const size_t slashes = line.find("//");
        if (slashes != std::string::npos) {
            line = line.substr(0, slashes);
        }
        size_t open;
        while ((open = line.find("/*")) != std::string::npos) {
            const size_t close = line.find("*/", open + 2);
            line.erase(open, close == std::string::npos ? std::string::npos : close + 2 - open);
        }
        const size_t item = line.find("ITEM_");
        if (item == std::string::npos) {
            continue;
        }
        size_t end = item;
        while (end < line.size() && (isalnum((unsigned char)line[end]) || line[end] == '_')) {
            end++;
        }
        names.push_back(line.substr(item, end - item));
    }
    return names;
}

void Rf1749TtsLegs(const std::string& sourceDir) {
    struct Lang {
        const char* file;
        const char* names[3];
    };
    const Lang langs[] = {
        { "kaleidoscope_eng.json", { "Roc's Feather", "Blast Mask", "Stone Mask" } },
        { "kaleidoscope_fra.json", { "Plume de Roc", "Masque Explosif", "Masque de Pierre" } },
        { "kaleidoscope_ger.json", { "Greifenfeder", "Explosionsmaske", "Steinmaske" } },
    };
    const int ids[3] = { ITEM_ROCS_FEATHER, ITEM_MASK_BLAST, ITEM_MASK_STONE };
    const std::string dir = sourceDir + "/games/oot/assets/custom/accessibility/texts/";

    std::vector<nlohmann::json> banks;
    for (const Lang& lang : langs) {
        const std::string text = Rf1749ReadFile(dir + lang.file);
        RF1749_CHECK(!text.empty(), "(a1) cannot read %s", lang.file);
        RF1749_CHECK(OoT_Tts_TestSetBank(kRf1749BankKaleido, text.c_str()) == 1, "(a1) %s is not valid json",
                     lang.file);
        banks.push_back(nlohmann::json::parse(text, nullptr, false));
        for (int i = 0; i < 3; i++) {
            int ok = 0;
            const std::string said = Rf1749Lookup(kRf1749BankKaleido, std::to_string(ids[i]), nullptr, &ok);
            RF1749_CHECK(ok == 1, "(a1) %s: the lookup of item %d threw (the pause menu would crash)", lang.file,
                         ids[i]);
            RF1749_CHECK(said == lang.names[i], "(a1) %s: item %d is spoken as \"%s\", want \"%s\"", lang.file, ids[i],
                         said.c_str(), lang.names[i]);
        }
    }

    // (a2) a missing key, then a null bank (the kaleido one, and the misc one
    // through its "$0" substitution path).
    int ok = 0;
    std::string said = Rf1749Lookup(kRf1749BankKaleido, "999", nullptr, &ok);
    RF1749_CHECK(ok == 1 && said == "unknown", "(a2) a missing key gave ok %d \"%s\", want 1 \"unknown\"", ok,
                 said.c_str());
    OoT_Tts_TestSetBank(kRf1749BankKaleido, nullptr);
    said = Rf1749Lookup(kRf1749BankKaleido, std::to_string(ITEM_ROCS_FEATHER), nullptr, &ok);
    RF1749_CHECK(ok == 1 && said == "unknown", "(a2) a null kaleido bank gave ok %d \"%s\", want 1 \"unknown\"", ok,
                 said.c_str());
    OoT_Tts_TestSetBank(kRf1749BankMisc, nullptr);
    said = Rf1749Lookup(kRf1749BankMisc, "yes", "x", &ok);
    RF1749_CHECK(ok == 1 && said == "unknown", "(a2) a null misc bank gave ok %d \"%s\", want 1 \"unknown\"", ok,
                 said.c_str());

    // (a3) every custom item id has a spoken name in every language.
    const std::vector<std::string> custom =
        Rf1749CustomItemNames(Rf1749ReadFile(sourceDir + "/games/oot/include/z64item.h"));
    RF1749_CHECK(custom.size() >= 3, "(a3) found %zu item ids after ITEM_NUT_UPGRADE_40 in z64item.h, want 3 or more",
                 custom.size());
    for (size_t k = 0; k < custom.size(); k++) {
        const std::string key = std::to_string(ITEM_NUT_UPGRADE_40 + 1 + (int)k);
        for (size_t l = 0; l < banks.size(); l++) {
            const bool has = banks[l].is_object() && banks[l].contains(key) && banks[l][key].is_string();
            RF1749_CHECK(has, "(a3) %s (%s) has no spoken name in %s", custom[k].c_str(), key.c_str(), langs[l].file);
        }
    }
    printf("[TEST] oot-runtime-fixes-1749: (a) %zu custom item id(s) checked in 3 languages\n", custom.size());
}

// ---------------------------------------------------------------------------
// (b) Infinite Ammo

struct Rf1749Stage {
    PlayState* play;
    Player* player;
};

void Rf1749ArmSave(Rf1749Stage& s, u8 questId) {
    memset(&gSaveContext, 0, sizeof(SaveContext));
    gSaveContext.ship.quest.id = questId;
    gSaveContext.gameMode = GAMEMODE_NORMAL;
    gSaveContext.fileNum = 0;
    memset(s.play, 0, sizeof(PlayState));
    memset(s.player, 0, sizeof(Player));
    s.player->actor.id = ACTOR_PLAYER;
    s.play->actorCtx.actorLists[ACTORCAT_PLAYER].head = &s.player->actor;
    OoT_gPlayState = s.play;
}

int Rf1749AmmoAfterFrame(Rf1749Stage& s, Rando::Context& world, u8 bagOption, u8 bagLevel) {
    Rf1749ArmSave(s, QUEST_RANDOMIZER);
    INV_CONTENT(ITEM_BOMBCHU) = ITEM_BOMBCHU;
    AMMO(ITEM_BOMBCHU) = 5;
    world.GetOption(RSK_BOMBCHU_BAG).Set(bagOption);
    gSaveContext.ship.quest.data.randomizer.bombchuUpgradeLevel = bagLevel;
    OnGameFrameUpdateInfiniteAmmo();
    return AMMO(ITEM_BOMBCHU);
}

void Rf1749AmmoLegs(Rf1749Stage& s, Rando::Context& world) {
    // The logic reads the live save, as after a file load (SaveManager.cpp). A fresh Logic has no save of its own, and
    // the one GetSaveContext would make asks OTRGlobals::Instance, which a ROM-free row does not have.
    SaveContext* const prevLogicSave = world.GetLogic()->mSaveContext;
    world.GetLogic()->SetSaveContext(&gSaveContext);
    const int level1 = Rf1749AmmoAfterFrame(s, world, RO_BOMBCHU_BAG_PROGRESSIVE, 1);
    RF1749_CHECK(level1 == 20, "(b) progressive bag level 1: Infinite Ammo set %d bombchus, want 20", level1);
    const int level2 = Rf1749AmmoAfterFrame(s, world, RO_BOMBCHU_BAG_PROGRESSIVE, 2);
    RF1749_CHECK(level2 == 30, "(b) progressive bag level 2: Infinite Ammo set %d bombchus, want 30", level2);
    const int single = Rf1749AmmoAfterFrame(s, world, RO_BOMBCHU_BAG_SINGLE, 1);
    RF1749_CHECK(single == 50,
                 "(b) control, single bag: Infinite Ammo set %d bombchus, want 50 (the frame did not "
                 "reach the write, so the progressive legs prove nothing)",
                 single);
    world.GetLogic()->SetSaveContext(prevLogicSave);
    printf("[TEST] oot-runtime-fixes-1749: (b) bombchus %d / %d / %d\n", level1, level2, single);
}

// ---------------------------------------------------------------------------
// (c) and (d) the time savers

template <typename Hook> std::vector<HOOK_ID> Rf1749HookIds() {
    std::vector<HOOK_ID> ids;
    for (auto& kv : GameInteractor::RegisteredGameHooks<Hook>::functions) {
        ids.push_back(kv.first);
    }
    return ids;
}

template <typename Hook> std::vector<HOOK_ID> Rf1749NewIds(const std::vector<HOOK_ID>& before) {
    std::vector<HOOK_ID> out;
    for (HOOK_ID id : Rf1749HookIds<Hook>()) {
        if (std::find(before.begin(), before.end(), id) == before.end()) {
            out.push_back(id);
        }
    }
    return out;
}

// Snapshots of the seven hook lists the time-saver registrar writes, taken
// before the row touches them, so teardown can unregister what it added.
struct Rf1749HookSnapshot {
    std::vector<HOOK_ID> sceneInit, vanilla, actorInit, loadGame, itemReceive, playerUpdate, flagSet, frame;
    void Take() {
        sceneInit = Rf1749HookIds<GameInteractor::OnSceneInit>();
        vanilla = Rf1749HookIds<GameInteractor::OnVanillaBehavior>();
        actorInit = Rf1749HookIds<GameInteractor::OnActorInit>();
        loadGame = Rf1749HookIds<GameInteractor::OnLoadGame>();
        itemReceive = Rf1749HookIds<GameInteractor::OnItemReceive>();
        playerUpdate = Rf1749HookIds<GameInteractor::OnPlayerUpdate>();
        flagSet = Rf1749HookIds<GameInteractor::OnFlagSet>();
        frame = Rf1749HookIds<GameInteractor::OnGameFrameUpdate>();
    }
};

// Unregisters every id added since `before` that already existed in
// `beforeRestore`; ids registered after that snapshot (by the teardown's
// restoring pass) stay.
template <typename Hook>
void Rf1749UnregisterNew(const std::vector<HOOK_ID>& before, const std::vector<HOOK_ID>& beforeRestore) {
    for (HOOK_ID id : Rf1749NewIds<Hook>(before)) {
        if (std::find(beforeRestore.begin(), beforeRestore.end(), id) != beforeRestore.end()) {
            GameInteractor::Instance->UnregisterGameHook<Hook>(id);
        }
    }
}

// `beforeRestore` is taken just before the restoring pass: ids already in it
// are the row's own and go; ids registered after it are the restored set.
// OnLoadGame is left alone (the once-only reset; see the file header).
void Rf1749UnregisterAllNew(const Rf1749HookSnapshot& before, const Rf1749HookSnapshot& beforeRestore) {
    Rf1749UnregisterNew<GameInteractor::OnSceneInit>(before.sceneInit, beforeRestore.sceneInit);
    Rf1749UnregisterNew<GameInteractor::OnVanillaBehavior>(before.vanilla, beforeRestore.vanilla);
    Rf1749UnregisterNew<GameInteractor::OnActorInit>(before.actorInit, beforeRestore.actorInit);
    Rf1749UnregisterNew<GameInteractor::OnItemReceive>(before.itemReceive, beforeRestore.itemReceive);
    Rf1749UnregisterNew<GameInteractor::OnPlayerUpdate>(before.playerUpdate, beforeRestore.playerUpdate);
    Rf1749UnregisterNew<GameInteractor::OnFlagSet>(before.flagSet, beforeRestore.flagSet);
    Rf1749UnregisterNew<GameInteractor::OnGameFrameUpdate>(before.frame, beforeRestore.frame);
}

// True when a live (not pending-removal) OnVanillaBehavior hook was registered
// from timesaver_hook_handlers.cpp: every registrar pass leaves one, since its
// COND_HOOK(OnVanillaBehavior, true, ...) has no condition.
bool Rf1749TimeSaverHooksLive(void) {
    using Vb = GameInteractor::OnVanillaBehavior;
    const auto& pending = GameInteractor::HooksToUnregister<Vb>::hooks;
    const auto& data = GameInteractor::RegisteredGameHooks<Vb>::hookData;
    for (const auto& kv : GameInteractor::RegisteredGameHooks<Vb>::functions) {
        if (std::find(pending.begin(), pending.end(), kv.first) != pending.end()) {
            continue;
        }
        const auto info = data.find(kv.first);
        if (info != data.end() && Rf1749BaseName(info->second.registering.file) == "timesaver_hook_handlers.cpp") {
            return true;
        }
    }
    return false;
}

bool Rf1749IsTimeSaverSite(const ShipInitEntry& entry) {
    return Rf1749BaseName(entry.registeredAt.file_name()) == "timesaver_hook_handlers.cpp";
}

int Rf1749CountTimeSaverRegistrars(const char* key) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[key]) {
        if (Rf1749IsTimeSaverSite(entry)) {
            found++;
        }
    }
    return found;
}

// Runs the time-saver registrar as a change of IS_RANDO does, and nothing else.
void Rf1749RunTimeSaverRegistrar(void) {
    for (const auto& entry : ShipInit::GetAll()["IS_RANDO"]) {
        if (Rf1749IsTimeSaverSite(entry)) {
            entry.initFunc();
        }
    }
}

u8 Rf1749ChimeRequests(void) {
    const u8 before = sSoundRequestWriteIndex;
    OoT_TimeSaver_TestChime();
    return (u8)(sSoundRequestWriteIndex - before);
}

void Rf1749ChimeLegs(Rf1749Stage& s) {
    Rf1749ArmSave(s, QUEST_NORMAL);
    OoT_TimeSaver_TestSetChimeCooldown(0);

    // (c1) the first success chimes and arms the cooldown at gameplayFrames + 120.
    s.play->gameplayFrames = 5000;
    u8 n = Rf1749ChimeRequests();
    RF1749_CHECK(n == 1, "(c1) the first success made %u sound request(s), want 1", (unsigned)n);
    RF1749_CHECK(OoT_TimeSaver_TestChimeCooldown() == 5120, "(c1) the cooldown is %u, want gameplayFrames + 120 = 5120",
                 (unsigned)OoT_TimeSaver_TestChimeCooldown());
    // (c2) a second success on the same frame is silent.
    n = Rf1749ChimeRequests();
    RF1749_CHECK(n == 0, "(c2) a second success on the same frame made %u sound request(s), want 0", (unsigned)n);
    // (c3) 121 frames later it chimes, with no OnGameFrameUpdate hook run.
    s.play->gameplayFrames = 5121;
    n = Rf1749ChimeRequests();
    RF1749_CHECK(n == 1, "(c3) a success 121 gameplay frames later made %u sound request(s), want 1", (unsigned)n);

    // (c4) a cross-game arrival zeroes gameplayFrames (z_play.c); the old
    // cooldown mutes the chime until the OnSceneInit reset (9c321862c) runs.
    s.play->gameplayFrames = 0;
    n = Rf1749ChimeRequests();
    RF1749_CHECK(n == 0, "(c4) before the scene reset a success made %u sound request(s); the setup is wrong",
                 (unsigned)n);

    for (const char* key : kRf1749TimeSaverKeys) {
        CVarClear(key);
    }
    const auto beforeScene = Rf1749HookIds<GameInteractor::OnSceneInit>();
    Rf1749RunTimeSaverRegistrar();
    const auto sceneHooks = Rf1749NewIds<GameInteractor::OnSceneInit>(beforeScene);
    RF1749_CHECK(sceneHooks.size() == 1,
                 "(c4) outside rando with every time saver off the registrar added %zu OnSceneInit hook(s), want 1 "
                 "(the cooldown reset)",
                 sceneHooks.size());
    if (sceneHooks.size() == 1) {
        GameInteractor::RegisteredGameHooks<GameInteractor::OnSceneInit>::functions[sceneHooks[0]](0);
    }
    RF1749_CHECK(OoT_TimeSaver_TestChimeCooldown() == 0, "(c4) the scene reset left the cooldown at %u, want 0",
                 (unsigned)OoT_TimeSaver_TestChimeCooldown());
    s.play->gameplayFrames = 10;
    n = Rf1749ChimeRequests();
    RF1749_CHECK(n == 1, "(c4) after the scene reset a success made %u sound request(s), want 1", (unsigned)n);
}

void Rf1749RegistrationLegs(Rf1749Stage& s) {
    // (d1) the registrar's keys.
    RF1749_CHECK(Rf1749CountTimeSaverRegistrars("*") == 1, "(d1) %d time-saver registrar(s) under \"*\", want 1",
                 Rf1749CountTimeSaverRegistrars("*"));
    RF1749_CHECK(Rf1749CountTimeSaverRegistrars("IS_RANDO") == 1,
                 "(d1) %d time-saver registrar(s) under IS_RANDO, want 1", Rf1749CountTimeSaverRegistrars("IS_RANDO"));
    for (const char* key : kRf1749TimeSaverKeys) {
        RF1749_CHECK(Rf1749CountTimeSaverRegistrars(key) == 1, "(d1) %d time-saver registrar(s) under %s, want 1",
                     Rf1749CountTimeSaverRegistrars(key), key);
    }

    // (d2) outside rando, OnFlagSet only while an option is on.
    Rf1749ArmSave(s, QUEST_NORMAL);
    CVarSetInteger(kRf1749StoryKey, 1);
    auto beforeFlag = Rf1749HookIds<GameInteractor::OnFlagSet>();
    Rf1749RunTimeSaverRegistrar();
    size_t added = Rf1749NewIds<GameInteractor::OnFlagSet>(beforeFlag).size();
    RF1749_CHECK(added == 1, "(d2) Skip Story on outside rando: the registrar added %zu OnFlagSet hook(s), want 1",
                 added);

    // (d3) a second pass, as a load runs it from inside the OnLoadGame
    // dispatch, registers no second OnLoadGame hook.
    const auto beforeLoad = Rf1749HookIds<GameInteractor::OnLoadGame>();
    Rf1749RunTimeSaverRegistrar();
    added = Rf1749NewIds<GameInteractor::OnLoadGame>(beforeLoad).size();
    RF1749_CHECK(added == 0,
                 "(d3) a second registrar pass added %zu OnLoadGame hook(s), want 0 (it runs inside the OnLoadGame "
                 "dispatch on a load)",
                 added);
    CVarClear(kRf1749StoryKey);

    // (d4) a rando file: the vanilla-only hooks are not registered, and the
    // scene handler is on by default beside the cooldown reset.
    Rf1749ArmSave(s, QUEST_RANDOMIZER);
    const auto beforeRandoFlag = Rf1749HookIds<GameInteractor::OnFlagSet>();
    const auto beforeRandoItem = Rf1749HookIds<GameInteractor::OnItemReceive>();
    const auto beforeRandoPlayer = Rf1749HookIds<GameInteractor::OnPlayerUpdate>();
    const auto beforeRandoScene = Rf1749HookIds<GameInteractor::OnSceneInit>();
    Rf1749RunTimeSaverRegistrar();
    const size_t flag = Rf1749NewIds<GameInteractor::OnFlagSet>(beforeRandoFlag).size();
    const size_t item = Rf1749NewIds<GameInteractor::OnItemReceive>(beforeRandoItem).size();
    const size_t player = Rf1749NewIds<GameInteractor::OnPlayerUpdate>(beforeRandoPlayer).size();
    const size_t scene = Rf1749NewIds<GameInteractor::OnSceneInit>(beforeRandoScene).size();
    RF1749_CHECK(flag == 0 && item == 0 && player == 0,
                 "(d4) a rando file got %zu OnFlagSet, %zu OnItemReceive and %zu OnPlayerUpdate hook(s), want 0", flag,
                 item, player);
    RF1749_CHECK(scene == 2, "(d4) a rando file got %zu OnSceneInit hook(s), want 2 (the handler and the reset)",
                 scene);
    printf("[TEST] oot-runtime-fixes-1749: (d) rando pass: %zu scene, %zu flag, %zu item, %zu player hook(s)\n", scene,
           flag, item, player);
}

// ---------------------------------------------------------------------------
// (e) the blue-warp skip in the credits

std::vector<HOOK_ID> Rf1749VbIds(GIVanillaBehavior flag) {
    std::vector<HOOK_ID> ids;
    for (auto& kv : GameInteractor::RegisteredGameHooks<GameInteractor::OnVanillaBehavior>::functionsForID[flag]) {
        ids.push_back(kv.first);
    }
    return ids;
}

std::vector<HOOK_ID> Rf1749NewVbIds(GIVanillaBehavior flag, const std::vector<HOOK_ID>& before) {
    std::vector<HOOK_ID> out;
    for (HOOK_ID id : Rf1749VbIds(flag)) {
        if (std::find(before.begin(), before.end(), id) == before.end()) {
            out.push_back(id);
        }
    }
    return out;
}

void Rf1749EraseVbIds(GIVanillaBehavior flag, const std::vector<HOOK_ID>& ids) {
    auto& map = GameInteractor::RegisteredGameHooks<GameInteractor::OnVanillaBehavior>::functionsForID[flag];
    for (HOOK_ID id : ids) {
        map.erase(id);
        GameInteractor::RegisteredGameHooks<GameInteractor::OnVanillaBehavior>::hookData.erase(id);
    }
}

// As GameInteractor_Should passes it: `result` is an int for va_start.
bool Rf1749CallVb(GameInteractor::OnVanillaBehavior::fn& fn, GIVanillaBehavior flag, u32 result, ...) {
    va_list args;
    va_start(args, result);
    bool should = static_cast<bool>(result);
    fn(flag, &should, args);
    va_end(args);
    return should;
}

void Rf1749BlueWarpLegs(void) {
    const auto beforeTransition = Rf1749VbIds(VB_PLAY_TRANSITION_CS);
    const auto beforeEntered = Rf1749VbIds(VB_PLAY_BLUE_WARP_CS);
    RegisterShouldPlayBlueWarp();
    const auto transition = Rf1749NewVbIds(VB_PLAY_TRANSITION_CS, beforeTransition);
    const auto entered = Rf1749NewVbIds(VB_PLAY_BLUE_WARP_CS, beforeEntered);
    RF1749_CHECK(transition.size() == 1,
                 "(e) RegisterShouldPlayBlueWarp added %zu VB_PLAY_TRANSITION_CS hook(s), want 1", transition.size());
    if (transition.size() == 1) {
        auto& fn = GameInteractor::RegisteredGameHooks<
            GameInteractor::OnVanillaBehavior>::functionsForID[VB_PLAY_TRANSITION_CS][transition[0]];
        CVarSetInteger(kRf1749StoryKey, 1);

        // Control: normal play, the Deku Tree blue-warp arrival is rewritten.
        memset(&gSaveContext, 0, sizeof(SaveContext));
        gSaveContext.ship.quest.id = QUEST_NORMAL;
        gSaveContext.gameMode = GAMEMODE_NORMAL;
        gSaveContext.entranceIndex = ENTR_KOKIRI_FOREST_0;
        gSaveContext.cutsceneIndex = 0xFFF1;
        bool should = Rf1749CallVb(fn, VB_PLAY_TRANSITION_CS, true);
        RF1749_CHECK(gSaveContext.entranceIndex == ENTR_KOKIRI_FOREST_DEKU_TREE_BLUE_WARP && !should,
                     "(e) control: normal play left entrance 0x%X, should %d; want the Deku Tree blue warp 0x%X and 0 "
                     "(the hook did not run, so the credits leg proves nothing)",
                     (unsigned)gSaveContext.entranceIndex, should ? 1 : 0,
                     (unsigned)ENTR_KOKIRI_FOREST_DEKU_TREE_BLUE_WARP);

        // The end credits: the same vector is left alone.
        memset(&gSaveContext, 0, sizeof(SaveContext));
        gSaveContext.ship.quest.id = QUEST_NORMAL;
        gSaveContext.gameMode = GAMEMODE_END_CREDITS;
        gSaveContext.entranceIndex = ENTR_KOKIRI_FOREST_0;
        gSaveContext.cutsceneIndex = 0xFFF1;
        should = Rf1749CallVb(fn, VB_PLAY_TRANSITION_CS, true);
        RF1749_CHECK(gSaveContext.entranceIndex == ENTR_KOKIRI_FOREST_0 && gSaveContext.cutsceneIndex == 0xFFF1 &&
                         should,
                     "(e) end credits: entrance 0x%X, cutscene 0x%X, should %d; want 0x%X, 0xFFF1, 1 (the skip "
                     "rerouted a credits cutscene)",
                     (unsigned)gSaveContext.entranceIndex, (unsigned)gSaveContext.cutsceneIndex, should ? 1 : 0,
                     (unsigned)ENTR_KOKIRI_FOREST_0);
        CVarClear(kRf1749StoryKey);
    }
    Rf1749EraseVbIds(VB_PLAY_TRANSITION_CS, transition);
    Rf1749EraseVbIds(VB_PLAY_BLUE_WARP_CS, entered);
}

// ---------------------------------------------------------------------------
// (f) item category

void Rf1749CategoryLegs(const std::string& sourceDir) {
    struct Site {
        const char* file;
        const char* signature;
    };
    const Site sites[] = {
        { "games/oot/src/overlays/actors/ovl_En_Box/z_en_box.c",
          "void EnBox_UpdateTexture(EnBox* this, PlayState* play) {" },
        { "games/oot/soh/Enhancements/randomizer/ShuffleCrates.cpp",
          "extern \"C\" void ObjKibako2_RandomizerDraw(Actor* thisx, PlayState* play) {" },
        { "games/oot/soh/Enhancements/randomizer/ShuffleCrates.cpp",
          "extern \"C\" void ObjKibako_RandomizerDraw(Actor* thisx, PlayState* play) {" },
        { "games/oot/soh/Enhancements/randomizer/ShuffleTrees.cpp",
          "extern \"C\" void EnWood02_RandomizerDraw(Actor* thisx, PlayState* play) {" },
        { "games/oot/soh/Enhancements/randomizer/ShufflePots.cpp",
          "extern \"C\" void ObjTsubo_RandomizerDraw(Actor* thisx, PlayState* play) {" },
        { "games/oot/soh/Enhancements/randomizer/ShuffleGrass.cpp",
          "extern \"C\" void EnKusa_RandomizerDraw(Actor* thisx, PlayState* play) {" },
    };
    for (const Site& site : sites) {
        const std::string body = Rf1749FunctionBody(Rf1749ReadFile(sourceDir + "/" + site.file), site.signature);
        RF1749_CHECK(!body.empty(), "(f) cannot find %s in %s", site.signature, site.file);
        RF1749_CHECK(body.find("Randomizer_AdjustItemCategory(") != std::string::npos,
                     "(f) %s does not ask Randomizer_AdjustItemCategory", site.signature);
        RF1749_CHECK(body.find("RG_PROGRESSIVE_BOMBCHU_BAG") == std::string::npos,
                     "(f) %s still keeps an inline copy of the bombchu adjustment", site.signature);
    }
    const std::string chest = Rf1749FunctionBody(Rf1749ReadFile(sourceDir + "/" + sites[0].file), sites[0].signature);
    RF1749_CHECK(chest.find("OoT_Rando_Foreign_HostsForeign(") != std::string::npos,
                 "(f) EnBox_UpdateTexture lets OoT's Skeleton Key downgrade a chest hosting an MM small key");

    // The helper itself, on the save the draw functions read.
    memset(&gSaveContext, 0, sizeof(SaveContext));
    INV_CONTENT(ITEM_BOMBCHU) = ITEM_BOMBCHU;
    GetItemEntry chus = {};
    chus.modIndex = MOD_NONE;
    chus.getItemId = GI_BOMBCHUS_10;
    chus.getItemCategory = ITEM_CATEGORY_MAJOR;
    RF1749_CHECK(Randomizer_AdjustItemCategory(chus) == ITEM_CATEGORY_LESSER,
                 "(f) owned bombchus are dressed as category %d, want lesser %d",
                 (int)Randomizer_AdjustItemCategory(chus), (int)ITEM_CATEGORY_LESSER);
    GetItemEntry key = {};
    key.modIndex = MOD_RANDOMIZER;
    key.getItemCategory = ITEM_CATEGORY_SMALL_KEY;
    gSaveContext.ship.randomizerInf[RAND_INF_HAS_SKELETON_KEY >> 4] |= (u16)(1 << (RAND_INF_HAS_SKELETON_KEY & 0xF));
    RF1749_CHECK(Randomizer_AdjustItemCategory(key) == ITEM_CATEGORY_JUNK,
                 "(f) a small key under the Skeleton Key is dressed as category %d, want junk %d",
                 (int)Randomizer_AdjustItemCategory(key), (int)ITEM_CATEGORY_JUNK);
}

// ---------------------------------------------------------------------------
// (g) one-point timers

bool Rf1749IsWaterGateSite(const ShipInitEntry& entry) {
    return Rf1749BaseName(entry.registeredAt.file_name()) == "SkipWaterGateDelay.cpp";
}

int Rf1749CountWaterGateRegistrars(void) {
    int found = 0;
    for (const auto& entry : ShipInit::GetAll()[kRf1749OnePointKey]) {
        if (Rf1749IsWaterGateSite(entry)) {
            found++;
        }
    }
    return found;
}

// Runs SkipWaterGateDelay.cpp's registrar as a change of its key does.
void Rf1749RunWaterGateRegistrar(void) {
    for (const auto& entry : ShipInit::GetAll()[kRf1749OnePointKey]) {
        if (Rf1749IsWaterGateSite(entry)) {
            entry.initFunc();
        }
    }
}

// Runs SkipWaterGateDelay.cpp's registrar as a file load does (ShipInit::Init("IS_RANDO")); returns how many ran.
int Rf1749RunWaterGateLoadRegistrar(void) {
    int ran = 0;
    for (const auto& entry : ShipInit::GetAll()["IS_RANDO"]) {
        if (Rf1749IsWaterGateSite(entry)) {
            entry.initFunc();
            ran++;
        }
    }
    return ran;
}

// Opens a fresh gate at timer 100 for one frame; true when it rose at once.
bool Rf1749GateOpensAtOnce(Rf1749Stage& s, int* timer) {
    BgSpot06Objects gate;
    memset(&gate, 0, sizeof(gate));
    gate.dyna.actor.id = ACTOR_BG_SPOT06_OBJECTS;
    gate.timer = 100;
    BgSpot06Objects_GateWaitToOpen(&gate, s.play);
    *timer = gate.timer;
    return gate.actionFunc == BgSpot06Objects_GateOpen;
}

void Rf1749OnePointLegs(Rf1749Stage& s) {
    for (int on = 1; on >= 0; on--) {
        Rf1749ArmSave(s, QUEST_NORMAL);
        CVarSetInteger(kRf1749OnePointKey, on);
        const char* const state = on ? "on" : "off";

        // (g1) a light switch outside the Spirit Temple.
        ObjLightswitch light;
        memset(&light, 0, sizeof(light));
        light.actor.id = ACTOR_OBJ_LIGHTSWITCH;
        light.actor.category = ACTORCAT_SWITCH;
        light.toggleDelay = 100;
        bool should = GameInteractor_Should(VB_PLAY_ONEPOINT_ACTOR_CS, true, &light);
        const int wantDelay = on ? 0 : 100;
        RF1749_CHECK(light.toggleDelay == wantDelay && should == !on,
                     "(g1) One Point %s: a light switch's toggleDelay is %d and should %d, want %d and %d", state,
                     (int)light.toggleDelay, should ? 1 : 0, wantDelay, on ? 0 : 1);

        // (g2) the sun on the floor, hit on this frame.
        BgJyaBombchuiwa sun;
        memset(&sun, 0, sizeof(sun));
        sun.actor.id = ACTOR_BG_JYA_BOMBCHUIWA;
        sun.actor.category = ACTORCAT_BG;
        should = GameInteractor_Should(VB_PLAY_ONEPOINT_ACTOR_CS, true, &sun);
        const int wantTimer = on ? 9 : 0;
        RF1749_CHECK(sun.timer == wantTimer && should == !on,
                     "(g2) One Point %s: the sun on the floor's timer is %d and should %d, want %d and %d", state,
                     (int)sun.timer, should ? 1 : 0, wantTimer, on ? 0 : 1);

        // (g3) the Water Temple gate, one frame after the switch.
        const int sites = Rf1749CountWaterGateRegistrars();
        RF1749_CHECK(sites == 1, "(g3) %d SkipWaterGateDelay.cpp registrar(s) under %s, want 1", sites,
                     kRf1749OnePointKey);
        Rf1749RunWaterGateRegistrar();
        BgSpot06Objects gate;
        memset(&gate, 0, sizeof(gate));
        gate.dyna.actor.id = ACTOR_BG_SPOT06_OBJECTS;
        gate.timer = 100;
        BgSpot06Objects_GateWaitToOpen(&gate, s.play);
        const bool opened = gate.actionFunc == BgSpot06Objects_GateOpen;
        RF1749_CHECK(on ? (gate.timer == 0 && opened) : (gate.timer == 99 && !opened),
                     "(g3) One Point %s: the gate's timer is %d and it %s, want %d and %s", state, (int)gate.timer,
                     opened ? "rises" : "waits", on ? 0 : 99, on ? "rises" : "waits");

        if (on) {
            // (g4) a floor switch pressed, then a toggle switch released.
            ObjSwitch sw;
            memset(&sw, 0, sizeof(sw));
            sw.dyna.actor.id = ACTOR_OBJ_SWITCH;
            sw.dyna.actor.category = ACTORCAT_SWITCH;
            sw.dyna.actor.params = 5 << 8;
            sw.cooldownTimer = 7;
            ObjSwitch_SetOn(&sw, s.play);
            RF1749_CHECK(sw.cooldownTimer == 0,
                         "(g4) control: the one-point hook did not run for the switch "
                         "(cooldownTimer %d), so the cooldown checks prove nothing",
                         (int)sw.cooldownTimer);
            RF1749_CHECK(!sw.cooldownOn, "(g4) ObjSwitch_SetOn with the cutscene skipped left a cooldown");
            sw.dyna.actor.params = (5 << 8) | (1 << 4);
            ObjSwitch_SetOff(&sw, s.play);
            RF1749_CHECK(!sw.cooldownOn, "(g4) ObjSwitch_SetOff with the cutscene skipped left a cooldown");
        }
    }
    CVarClear(kRf1749OnePointKey);

    // (g5) the key never set: a normal file keeps the gate's wait, and loading a
    // randomizer file arms the skip through the registrar's IS_RANDO key.
    int timer = 0;
    Rf1749ArmSave(s, QUEST_NORMAL);
    Rf1749RunWaterGateRegistrar();
    bool opened = Rf1749GateOpensAtOnce(s, &timer);
    RF1749_CHECK(!opened && timer == 99,
                 "(g5) key unset, normal file: the gate's timer is %d and it %s, want 99 and waits", timer,
                 opened ? "rises" : "waits");
    Rf1749ArmSave(s, QUEST_RANDOMIZER);
    const int ran = Rf1749RunWaterGateLoadRegistrar();
    RF1749_CHECK(ran == 1, "(g5) %d SkipWaterGateDelay.cpp registrar(s) under IS_RANDO, want 1", ran);
    opened = Rf1749GateOpensAtOnce(s, &timer);
    RF1749_CHECK(opened && timer == 0,
                 "(g5) key unset, randomizer file loaded: the gate's timer is %d and it %s, want 0 and rises", timer,
                 opened ? "rises" : "waits");
    // Back to the normal-file state; the teardown re-derives the row's own.
    Rf1749ArmSave(s, QUEST_NORMAL);
    Rf1749RunWaterGateRegistrar();
}

// ---------------------------------------------------------------------------
// (h) bean planting

std::string Rf1749WithoutSpace(const std::string& text) {
    std::string out;
    for (char c : text) {
        if (!isspace((unsigned char)c)) {
            out.push_back(c);
        }
    }
    return out;
}

void Rf1749BeanLegs(Rf1749Stage& s, const std::string& sourceDir) {
    const char* const miscKey = kRf1749TimeSaverKeys[0];
    for (int on = 1; on >= 0; on--) {
        Rf1749ArmSave(s, QUEST_NORMAL);
        CVarSetInteger(miscKey, on);
        ObjBean bean;
        memset(&bean, 0, sizeof(bean));
        bean.dyna.actor.id = ACTOR_OBJ_BEAN;
        bean.timer = 7;
        func_80B8FE00(&bean);
        const int want = on ? 7 : 60;
        RF1749_CHECK(bean.timer == want, "(h) Skip Misc Interactions %s: the planted soil waits %d frame(s), want %d",
                     on ? "on" : "off", (int)bean.timer, want);
    }
    CVarClear(miscKey);

    const std::string body = Rf1749WithoutSpace(
        Rf1749FunctionBody(Rf1749ReadFile(sourceDir + "/games/oot/src/overlays/actors/ovl_player_actor/z_player.c"),
                           "s32 OoT_Player_ActionHandler_13(Player* this, PlayState* play) {"));
    RF1749_CHECK(!body.empty(), "(h) cannot find OoT_Player_ActionHandler_13 in z_player.c");
    RF1749_CHECK(body.find("if(GameInteractor_Should(VB_PLAY_BEAN_PLANTING_CS,true)){this->av2.actionVar2=0x50;}") !=
                     std::string::npos,
                 "(h) OoT_Player_ActionHandler_13 sets Link's bean planting wait outside VB_PLAY_BEAN_PLANTING_CS");
}

// ---------------------------------------------------------------------------
// (i) a randomizer item given without an actor

// GiveItemEntryWithoutActor's answer with Link in a cutscene, holding `held`.
bool Rf1749GiveInCutscene(Rf1749Stage& s, u8 questId, u16 modIndex, s16 getItemId, Actor* held) {
    Rf1749ArmSave(s, questId);
    s.player->stateFlags1 = PLAYER_STATE1_IN_CUTSCENE;
    s.player->heldActor = held;
    GetItemEntry entry = {};
    entry.modIndex = modIndex;
    entry.getItemId = getItemId;
    entry.itemId = (u16)getItemId;
    const bool given = GiveItemEntryWithoutActor(s.play, entry) != 0;
    if (given && (s.player->getItemEntry.getItemId != getItemId || s.player->getItemEntry.modIndex != modIndex)) {
        Rf1749Fail("(i) GiveItemEntryWithoutActor answered yes but set mod %u item %d, want mod %u item %d",
                   (unsigned)s.player->getItemEntry.modIndex, (int)s.player->getItemEntry.getItemId, (unsigned)modIndex,
                   (int)getItemId);
    }
    return given;
}

void Rf1749GiveWithoutActorLegs(Rf1749Stage& s, const std::string& sourceDir) {
    bool given = Rf1749GiveInCutscene(s, QUEST_NORMAL, MOD_RANDOMIZER, RG_DOUBLE_DEFENSE, nullptr);
    RF1749_CHECK(given, "(i) outside rando, Link in a cutscene: the queued Double Defense (MOD_RANDOMIZER) is refused");
    given = Rf1749GiveInCutscene(s, QUEST_NORMAL, MOD_NONE, GI_HEART_CONTAINER, nullptr);
    RF1749_CHECK(!given, "(i) control: outside rando, Link in a cutscene holding nothing: a vanilla item is taken");
    Actor held;
    memset(&held, 0, sizeof(held));
    given = Rf1749GiveInCutscene(s, QUEST_NORMAL, MOD_NONE, GI_HEART_CONTAINER, &held);
    RF1749_CHECK(given, "(i) outside rando, Link in a cutscene holding an actor: a vanilla item is refused");
    given = Rf1749GiveInCutscene(s, QUEST_RANDOMIZER, MOD_NONE, GI_HEART_CONTAINER, nullptr);
    RF1749_CHECK(!given, "(i) a randomizer file, Link in a cutscene holding nothing: a vanilla item is taken (upstream "
                         "waits for the cutscene to end)");
    given = Rf1749GiveInCutscene(s, QUEST_RANDOMIZER, MOD_RANDOMIZER, RG_DOUBLE_DEFENSE, nullptr);
    RF1749_CHECK(given, "(i) a randomizer file, Link in a cutscene: a MOD_RANDOMIZER item is refused");

    const std::string body = Rf1749WithoutSpace(
        Rf1749FunctionBody(Rf1749ReadFile(sourceDir + "/games/oot/src/overlays/actors/ovl_player_actor/z_player.c"),
                           "s32 OoT_Player_ActionHandler_2(Player* this, PlayState* play) {"));
    RF1749_CHECK(!body.empty(), "(i) cannot find OoT_Player_ActionHandler_2 in z_player.c");
    RF1749_CHECK(body.find("IS_RANDO||giEntry.modIndex==MOD_RANDOMIZER||") != std::string::npos,
                 "(i) OoT_Player_ActionHandler_2 can skip the get-item cutscene of a MOD_RANDOMIZER item");
    RF1749_CHECK(body.find("skipItemCutsceneRando=IS_RANDO&&giEntry.modIndex==MOD_NONE&&") != std::string::npos,
                 "(i) OoT_Player_ActionHandler_2 skips the get-item cutscene of a randomizer item from a drop");
}

// `text` with every // comment cut to the end of its line, so a call that is
// commented out does not count as present.
std::string Rf1749StripLineComments(const std::string& text) {
    std::string out;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        const size_t slashes = line.find("//");
        out += (slashes == std::string::npos) ? line : line.substr(0, slashes);
        out += "\n";
    }
    return out;
}

// ---------------------------------------------------------------------------
// (j) speed modifier below 100%

// A real SohMenu whose pages the leg can read (soh_menu_capability_test.cpp).
class Rf1749MenuProbe final : public SohGui::SohMenu {
  public:
    Rf1749MenuProbe() : SohGui::SohMenu("", "Runtime Fixes 1749 Probe") {
    }

    std::unordered_map<std::string, MainMenuEntry>& Entries() {
        return menuEntries;
    }
};

void Rf1749SpeedModifierLegs() {
    Rf1749MenuProbe probe;
    probe.AddMenuEnhancements();
    auto& entries = probe.Entries();
    if (!entries.contains("Enhancements") || !entries.at("Enhancements").sidebars.contains("Cheats")) {
        Rf1749Fail("(j) AddMenuEnhancements registered no Enhancements > Cheats page");
        return;
    }
    const WidgetInfo* slider = nullptr;
    for (const std::vector<WidgetInfo>& column : entries.at("Enhancements").sidebars.at("Cheats").columnWidgets) {
        for (const WidgetInfo& row : column) {
            if (row.cVar != nullptr && std::string(row.cVar) == CVAR_CHEAT("SpeedModifier.Value")) {
                slider = &row;
            }
        }
    }
    if (slider == nullptr || slider->type != WIDGET_CVAR_SLIDER_FLOAT || slider->options == nullptr) {
        Rf1749Fail("(j) Cheats has no float slider bound to %s", CVAR_CHEAT("SpeedModifier.Value"));
        return;
    }
    RF1749_CHECK(slider->name == "Multiplier:", "(j) the speed slider is labelled \"%s\", want \"Multiplier:\"",
                 slider->name.c_str());
    const auto opts = std::static_pointer_cast<UIWidgets::FloatSliderOptions>(slider->options);
    // b6f227961: the slider reaches down to 1%, not 100%, so the modifier can slow Link as well as speed him up; it
    // stops above 0, where holding the button would stand Link still.
    RF1749_CHECK(opts->min > 0.0f && opts->min < 1.0f,
                 "(j) the speed slider starts at %.0f%%; it must go below 100%% (and stay above 0%%)",
                 opts->min * 100.0f);
    RF1749_CHECK(opts->max == 5.0f && opts->defaultValue == 1.0f,
                 "(j) the speed slider spans up to %.0f%% with default %.0f%%; want 500%% and 100%%",
                 opts->max * 100.0f, opts->defaultValue * 100.0f);
}

// ---------------------------------------------------------------------------
// (k) fishing record with a lowered minimum

void Rf1749FishingLegs(const std::string& sourceDir) {
    const std::string file = "games/oot/src/overlays/actors/ovl_Fishing/z_fishing.c";
    const std::string body = Rf1749StripLineComments(Rf1749FunctionBody(
        Rf1749ReadFile(sourceDir + "/" + file), "void Fishing_Init(Actor* thisx, PlayState* play2) {"));
    if (body.empty()) {
        Rf1749Fail("(k) cannot find Fishing_Init in %s", file.c_str());
        return;
    }
    struct Age {
        const char* name;
        const char* record;   // the branch that keeps a caught record
        const char* fallback; // the vanilla no-record length
        const char* pounds;
    };
    const Age ages[] = {
        { "child", "sFishingRecordLength = HIGH_SCORE(HS_FISHING) & HS_FISH_LENGTH_CHILD;",
          "sFishingRecordLength = 40.0f;", "6" },
        { "adult", "sFishingRecordLength = (HIGH_SCORE(HS_FISHING) & HS_FISH_LENGTH_ADULT) >> 0x18;",
          "sFishingRecordLength = 45.0f;", "7" },
    };
    for (const Age& age : ages) {
        const size_t record = body.find(age.record);
        const size_t fallback = (record == std::string::npos) ? std::string::npos : body.find(age.fallback, record);
        if (record == std::string::npos || fallback == std::string::npos) {
            Rf1749Fail("(k) Fishing_Init has no %s record branch followed by the vanilla %s lbs length", age.name,
                       age.pounds);
            continue;
        }
        // 256ab0163: with no record caught, Customize Fishing's minimum weight is the length the owner quotes, so
        // he no longer names the vanilla 6 or 7 lbs when the option lowers the bar.
        const std::string between = body.substr(record, fallback - record);
        RF1749_CHECK(between.find("CVarGetInteger(CVAR_ENHANCEMENT(\"CustomizeFishing\"), 0)") != std::string::npos &&
                         between.find("sFishingRecordLength = Fishing_GetMinimumRequiredScore();") != std::string::npos,
                     "(k) with no %s record Fishing_Init sets the vanilla %s lbs length even under Customize Fishing; "
                     "the owner should quote the minimum weight",
                     age.name, age.pounds);
    }
}

// ---------------------------------------------------------------------------
// (l) a dropped config refreshes the Locations and Tricks pages

void Rf1749ConfigDropLegs(const std::string& sourceDir) {
    const std::string globals = Rf1749StripLineComments(Rf1749FunctionBody(
        Rf1749ReadFile(sourceDir + "/games/oot/soh/OTRGlobals.cpp"), "\nbool SoH_HandleConfigDrop(char* filePath) {"));
    const size_t options = globals.find("Rando::Settings::GetInstance()->UpdateAllOptions();");
    const size_t dirty = globals.find("SohGui::MarkRandomizerMenusDirty();");
    // ccfa31a24: the Locations and Tricks pages cache the lists they show and re-read the CVars only when marked
    // dirty, so a dropped config that rewrites ExcludedLocations or EnabledTricks must mark them, or the page shows
    // (and its next click writes back) the old list.
    RF1749_CHECK(options != std::string::npos && dirty != std::string::npos && dirty > options,
                 "(l) SoH_HandleConfigDrop does not mark the randomizer pages dirty after UpdateAllOptions "
                 "(UpdateAllOptions at %d, MarkRandomizerMenusDirty at %d)",
                 options == std::string::npos ? -1 : (int)options, dirty == std::string::npos ? -1 : (int)dirty);
    const std::string mark = Rf1749StripLineComments(
        Rf1749FunctionBody(Rf1749ReadFile(sourceDir + "/games/oot/soh/SohGui/SohMenuRandomizer.cpp"),
                           "\nvoid MarkRandomizerMenusDirty() {"));
    RF1749_CHECK(mark.find("locationsDirty = true;") != std::string::npos &&
                     mark.find("tricksDirty = true;") != std::string::npos,
                 "(l) MarkRandomizerMenusDirty does not mark both the Locations and the Tricks page");
}

} // namespace

extern "C" int OoT_RuntimeFixes1749_RunHeadless(const char* sourceDir) {
    printf("[TEST] oot-runtime-fixes-1749: spoken names, Infinite Ammo bombchus, chime cooldown, time-saver hooks, "
           "credits blue warp, item categories, one-point timers, bean planting, item given without an actor, speed "
           "below 100%%, fishing minimum, dropped config (#1749)\n");
    sRf1749Failures = 0;
    if (sourceDir == nullptr || sourceDir[0] == '\0') {
        printf("[TEST] FAIL (oot-runtime-fixes-1749): no source directory\n");
        return 1;
    }
    if (GameInteractor::Instance == nullptr) {
        GameInteractor::Instance = new GameInteractor();
    }
    const GameId prevGame = Context_GetCurrentGame();
    Context_SetCurrentGame(GAME_OOT);

    SaveContext* savedSave = (SaveContext*)malloc(sizeof(SaveContext));
    Rf1749Stage stage = {};
    stage.play = (PlayState*)calloc(1, sizeof(PlayState));
    stage.player = (Player*)calloc(1, sizeof(Player));
    if (savedSave == nullptr || stage.play == nullptr || stage.player == nullptr) {
        printf("[TEST] FAIL (oot-runtime-fixes-1749): could not allocate the stub state\n");
        free(savedSave);
        free(stage.play);
        free(stage.player);
        Context_SetCurrentGame(prevGame);
        return 1;
    }
    memcpy(savedSave, &gSaveContext, sizeof(SaveContext));
    PlayState* const prevPlay = OoT_gPlayState;
    const uint32_t prevCooldown = OoT_TimeSaver_TestChimeCooldown();
    bool hadKey[4];
    int keyValue[4];
    for (int i = 0; i < 4; i++) {
        hadKey[i] = CVarGet(kRf1749TimeSaverKeys[i]) != nullptr;
        keyValue[i] = hadKey[i] ? CVarGetInteger(kRf1749TimeSaverKeys[i], 0) : 0;
    }
    const bool hadOnePoint = CVarGet(kRf1749OnePointKey) != nullptr;
    const int onePointValue = hadOnePoint ? CVarGetInteger(kRf1749OnePointKey, 0) : 0;
    const int32_t prevCameraCategory = D_8011D3AC;
    u8 prevMuted[7];
    memcpy(prevMuted, gSoundBankMuted, sizeof(prevMuted));
    memset(gSoundBankMuted, 0, sizeof(prevMuted));
    Rf1749HookSnapshot hooks;
    hooks.Take();
    const bool timeSaversWereLive = Rf1749TimeSaverHooksLive();

    Rf1749TtsLegs(sourceDir);

    // A context another owner keeps alive is borrowed, and its option put back.
    const bool hadWorld = Rando::Context::GetInstance() != nullptr;
    std::shared_ptr<Rando::Context> world = Rando::Context::CreateInstance();
    u8 prevBagOption = 0;
    if (world == nullptr) {
        Rf1749Fail("(b) could not create a Rando::Context");
    } else {
        prevBagOption = world->GetOption(RSK_BOMBCHU_BAG).Get();
        Rf1749AmmoLegs(stage, *world);
    }

    Rf1749ChimeLegs(stage);
    Rf1749RegistrationLegs(stage);
    Rf1749BlueWarpLegs();
    Rf1749CategoryLegs(sourceDir);
    Rf1749OnePointLegs(stage);
    Rf1749BeanLegs(stage, sourceDir);
    Rf1749GiveWithoutActorLegs(stage, sourceDir);
    Rf1749SpeedModifierLegs();
    Rf1749FishingLegs(sourceDir);
    Rf1749ConfigDropLegs(sourceDir);

    // Teardown, on pass or fail. The keys and the save go back first, so a
    // restoring registrar pass sees the conditions the boot pass saw.
    for (int i = 0; i < 4; i++) {
        if (hadKey[i]) {
            CVarSetInteger(kRf1749TimeSaverKeys[i], keyValue[i]);
        } else {
            CVarClear(kRf1749TimeSaverKeys[i]);
        }
    }
    if (hadOnePoint) {
        CVarSetInteger(kRf1749OnePointKey, onePointValue);
    } else {
        CVarClear(kRf1749OnePointKey);
    }
    memcpy(&gSaveContext, savedSave, sizeof(SaveContext));
    // The water gate's hook is a per-id one the snapshots do not cover: its
    // registrar, run under the restored key and save, puts it back as it was.
    Rf1749RunWaterGateRegistrar();
    D_8011D3AC = prevCameraCategory;
    Rf1749HookSnapshot beforeRestore;
    beforeRestore.Take();
    if (timeSaversWereLive) {
        Rf1749RunTimeSaverRegistrar();
    }
    Rf1749UnregisterAllNew(hooks, beforeRestore);
    memcpy(gSoundBankMuted, prevMuted, sizeof(prevMuted));
    OoT_TimeSaver_TestSetChimeCooldown(prevCooldown);
    OoT_Tts_TestRestoreBanks();
    if (world != nullptr) {
        world->GetOption(RSK_BOMBCHU_BAG).Set(prevBagOption);
        if (!hadWorld) {
            // Context and its Logic hold each other by shared_ptr; cut the back
            // edge first (oot_deku_theater_prize_test.cpp).
            world->GetLogic()->SetContext(nullptr);
        }
        world.reset();
    }
    OoT_gPlayState = prevPlay;
    memcpy(&gSaveContext, savedSave, sizeof(SaveContext));
    free(savedSave);
    free(stage.play);
    free(stage.player);
    Context_SetCurrentGame(prevGame);

    if (sRf1749Failures != 0) {
        printf("[TEST] FAIL (oot-runtime-fixes-1749): %d failure(s)\n", sRf1749Failures);
        return 1;
    }
    printf("[TEST] PASS: oot-runtime-fixes-1749\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
