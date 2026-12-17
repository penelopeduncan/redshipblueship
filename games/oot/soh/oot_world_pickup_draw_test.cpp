/**
 * @file oot_world_pickup_draw_test.cpp
 * ROM-free, display-free lock for #1600 step 7, Task B: an Ocarina of Time
 * world pickup that hosts a Majora's Mask item shows that item, never the junk
 * cover (a blue rupee) the OoT table holds at its check. CTest label "redship",
 * row OoTWorldPickupDraw in CMake/SingleExecutable.cmake, dispatch
 * "oot-world-pickup-draw" in src/common/test_runner.cpp. Generates nothing.
 *
 * Every MM item here is placed on an opaque OoT check id in the placement table
 * (Combo_SetForeignPlacementOoT), the table every host draw keys on, and every
 * actor takes its host record the way the game takes it: OoT_WorldPickup_ArmDrop
 * for a dropped item (what a pot, crate, grass, rock and the rest call after
 * spawning it), OoT_WorldPickup_NoteHost for the rest (what their OnActorInit
 * and spawn hooks call).
 *
 * THE LEGS.
 *   (a) DRAW. The real draw function of each world pickup, run into a real OoT
 *       GraphicsContext by ForeignModelHostOoT.cpp's bridge
 *       (OoT_WorldPickup_TestDraw), emits exactly the lists of the MM item's
 *       model on both layers, the model the shop shelf draws for that check
 *       (OoT_ForeignModel_ModelForOoTCheck), and never draws the entry the actor
 *       holds (here a recorder standing in for the cover): a dropped item
 *       (EnItem00_DrawRandomizedItem) holding MM's Hookshot, a boss heart
 *       (ItemBHeart_DrawRandomizedItem) holding the Deku Mask, a Gold Skulltula
 *       token (EnSi_DrawRandomizedItem) holding a Woodfall Stray Fairy, a fairy
 *       (ShuffleFairies_DrawRandomizedItem) holding MM's Hookshot and an
 *       overworld fish (Fishsanity_DrawEnFish) holding the Deku Mask. The
 *       fish is drawn only when leg (d4) holds: past the host test its draw
 *       goes on to the real fish lookup, which a ROM-free row must not reach.
 *   (b) MYSTERIOUS SHUFFLE AND NATIVE PICKUPS. With Mysterious Shuffle on, the
 *       shared helper OoT_DrawForeignWorldItem answers false and emits nothing
 *       for the same host, so each caller goes on to draw the mystery item as
 *       before; with the option off it draws the model (the control). An actor
 *       with no host record (every pickup of today's worlds) answers false and
 *       emits nothing: its caller draws exactly as before.
 *   (c) DRESSING. OoT_WorldPickup_CsmcCategory, what every "Chest Size &
 *       Texture Matches Contents" site asks, answers major for MM's Hookshot,
 *       lesser for a stray fairy and major for a mask (OoT's pot, crate and grass
 *       sets have neither a fairy nor a mask texture); a native actor keeps the
 *       class it was given, and noting a native check takes an old record away.
 *       ArmDrop writes the drop's own randoCheck for a native check too.
 *   (d) SOURCE. In each dressing site's function, every
 *       Randomizer_AdjustItemCategory( is followed by OoT_WorldPickup_CsmcCategory(
 *       before the next one, and no file holds one outside those functions (the
 *       tree and bush draw, EnWood02_RandomizerDraw, dresses its crate by that
 *       class too). Every dummy item00 a world pickup spawns with
 *       EnItem00_DrawRandomizedItem is armed on the next line, and each file
 *       notes its hosts as many times as it has identity sites a draw reads.
 *       (d4) Fishsanity_DrawEnFish begins with the host test's early return.
 *
 * RED BEFORE. On the base tree none of the helpers exist; each one-line
 * removal the report lists turns its leg red: without the draw call the real
 * draw function calls the recorder and emits no model list (a), without the
 * Mysterious test the helper draws the model (b), without the mask mapping the
 * mask answers the single-exe mask class (c), without an arming or wrapping
 * line the scan's count falls (d), without the fish's early return (d4) fails
 * and the fish is not drawn.
 *
 * Every global the row writes (the OoT placement table, the Mysterious Shuffle
 * key, the host records it made) is put back before it returns.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

// At file scope, not inside an extern "C" block: z64.h includes <memory> under
// C++ (see oot_shared_kokiri_sword_test.cpp).
#include <z64.h>

#include <libultraship/bridge.h>
#include "context.h"
#include "foreign_items.h"
#include "foreign_model.h"
#include "game.h"
#include "shared_items.h"
#include "tests/test_named_items.h"
#include "soh/cvar_prefixes.h"
#include "soh/Enhancements/randomizer/randomizerTypes.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <regex>
#include <sstream>
#include <string>

extern "C" {
#include "src/overlays/actors/ovl_Item_B_Heart/z_item_b_heart.h"
#include "src/overlays/actors/ovl_En_Si/z_en_si.h"
#include "src/overlays/actors/ovl_En_Elf/z_en_elf.h"
}

// hook_handlers.cpp, ShuffleFairies.cpp: the world pickups' draw functions.
void EnItem00_DrawRandomizedItem(EnItem00* enItem00, PlayState* play);
void ItemBHeart_DrawRandomizedItem(ItemBHeart* itemBHeart, PlayState* play);
void EnSi_DrawRandomizedItem(EnSi* enSi, PlayState* play);
void ShuffleFairies_DrawRandomizedItem(EnElf* enElf, PlayState* play);
bool OoT_DrawForeignWorldItem(Actor* actor, PlayState* play, f32 scale);
// fishsanity.h declares it for C; this TU needs only the one.
extern "C" void Fishsanity_DrawEnFish(struct Actor* actor, struct PlayState* play);

// ForeignModelHostOoT.cpp: the host record and the bridges.
extern "C" void OoT_WorldPickup_NoteHost(const void* actor, uint16_t rc);
extern "C" void OoT_WorldPickup_ArmDrop(EnItem00* item00, uint16_t rc);
extern "C" uint16_t OoT_WorldPickup_ForeignCheck(const void* actor);
extern "C" int OoT_WorldPickup_CsmcCategory(const void* actor, int category);
extern "C" int OoT_WorldPickup_TestDraw(void (*draw)(Actor*, PlayState*), Actor* actor, const ComboModel* want,
                                        const char* what);
extern "C" int OoT_ForeignModel_ModelForOoTCheck(uint16_t rc, ComboModel* out);
extern "C" void OoT_ForeignModel_TestSetMountOverride(int value);
extern "C" void OoT_ForeignModel_TestSetAnimMountOverride(int value);
// ObjectExtension.cpp: every record of an object, dropped.
extern "C" void ObjectExtension_Free(const void* object);

namespace {

int sWpdFailures = 0;

void WpdFail(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    printf("[TEST] FAIL (oot-world-pickup-draw): ");
    vprintf(fmt, args);
    printf("\n");
    va_end(args);
    sWpdFailures++;
}

#define WPD_CHECK(cond, ...)      \
    do {                          \
        if (!(cond)) {            \
            WpdFail(__VA_ARGS__); \
        }                         \
    } while (0)

const char* const kMysteriousKey = CVAR_RANDOMIZER_ENHANCEMENT("MysteriousShuffle");

// Opaque OoT check ids: the host draw and the record key on the placement alone.
constexpr uint16_t kHookshotCheck = 0x0161;
constexpr uint16_t kMaskCheck = 0x0162;
constexpr uint16_t kFairyCheck = 0x0163;

// ---------------------------------------------------------------------------
// The cover: what the actor holds. A recorder, so a draw that falls through to
// it is counted and loads nothing.

int sCoverDraws = 0;

void WpdCoverDraw(PlayState* play, GetItemEntry* entry) {
    (void)play;
    (void)entry;
    sCoverDraws++;
}

GetItemEntry WpdCoverEntry() {
    GetItemEntry entry = {};
    entry.modIndex = MOD_NONE;
    entry.drawModIndex = MOD_NONE;
    entry.drawItemId = 0;
    entry.getItemCategory = ITEM_CATEGORY_JUNK;
    entry.drawFunc = WpdCoverDraw;
    return entry;
}

// ---------------------------------------------------------------------------
// The actors (static: zeroed, never spawned) and their draw functions.

EnItem00 sDrop;
ItemBHeart sBossHeart;
EnSi sToken;
EnElf sFairy;
Actor sFish;
Actor sNative;
Actor sDressed[3];

bool sHelperAnswer = false;

void WpdDrawDrop(Actor* actor, PlayState* play) {
    EnItem00_DrawRandomizedItem(reinterpret_cast<EnItem00*>(actor), play);
}
void WpdDrawBossHeart(Actor* actor, PlayState* play) {
    ItemBHeart_DrawRandomizedItem(reinterpret_cast<ItemBHeart*>(actor), play);
}
void WpdDrawToken(Actor* actor, PlayState* play) {
    EnSi_DrawRandomizedItem(reinterpret_cast<EnSi*>(actor), play);
}
void WpdDrawFairy(Actor* actor, PlayState* play) {
    ShuffleFairies_DrawRandomizedItem(reinterpret_cast<EnElf*>(actor), play);
}
void WpdDrawFish(Actor* actor, PlayState* play) {
    Fishsanity_DrawEnFish(actor, play);
}
void WpdDrawHelperOnly(Actor* actor, PlayState* play) {
    sHelperAnswer = OoT_DrawForeignWorldItem(actor, play, 0.0f);
}

bool WpdNamed(const char* name, SharedItem* out) {
    const bool found = TestNamedItem((uint8_t)GAME_MM, name, out);
    WPD_CHECK(found, "setup: MM item \"%s\" is not in MM's name table", name);
    return found;
}

// The model the shop shelf draws for `rc`, every path mounted (the bridge's
// override), animations unmounted.
bool WpdShelfModel(uint16_t rc, ComboModel* out) {
    OoT_ForeignModel_TestSetMountOverride(1);
    OoT_ForeignModel_TestSetAnimMountOverride(0);
    const int found = OoT_ForeignModel_ModelForOoTCheck(rc, out);
    OoT_ForeignModel_TestSetAnimMountOverride(-1);
    OoT_ForeignModel_TestSetMountOverride(-1);
    WPD_CHECK(found == 1 && out->partCount > 0, "setup: no drawable MM model for OoT check 0x%04X", (unsigned)rc);
    return found == 1 && out->partCount > 0;
}

// An OoT check with no MM item on it (pinned table cleared by the caller; the
// crossing store may hold rows another row left behind).
uint16_t WpdNativeCheck() {
    for (uint16_t rc = 0x0F00; rc < 0x0FFF; rc++) {
        if (Combo_GetForeignPlacementForOoTCheck(rc) == nullptr) {
            return rc;
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// (a) draw

void WpdDrawLeg(const char* what, void (*draw)(Actor*, PlayState*), Actor* actor, uint16_t rc) {
    ComboModel want;
    if (!WpdShelfModel(rc, &want)) {
        return;
    }
    sCoverDraws = 0;
    const int drawn = OoT_WorldPickup_TestDraw(draw, actor, &want, what);
    WPD_CHECK(drawn == 0, "(a) %s does not draw the MM item's model (see the lines above)", what);
    WPD_CHECK(sCoverDraws == 0, "(a) %s drew the entry it holds (the junk cover) %d time(s)", what, sCoverDraws);
}

void WpdDrawLegs(const SharedItem& hookshot, const SharedItem& mask, const SharedItem& fairy, bool fishGuarded) {
    WPD_CHECK(Combo_SetForeignPlacementOoT(kHookshotCheck, hookshot) >= 0 &&
                  Combo_SetForeignPlacementOoT(kMaskCheck, mask) >= 0 &&
                  Combo_SetForeignPlacementOoT(kFairyCheck, fairy) >= 0,
              "(a) setup: the placement table refused a placement");

    std::memset(&sDrop, 0, sizeof(sDrop));
    sDrop.actor.params = ITEM00_SOH_DUMMY;
    sDrop.itemEntry = WpdCoverEntry();
    OoT_WorldPickup_ArmDrop(&sDrop, kHookshotCheck);
    WpdDrawLeg("a pot's dropped item holding MM's Hookshot", WpdDrawDrop, &sDrop.actor, kHookshotCheck);

    std::memset(&sBossHeart, 0, sizeof(sBossHeart));
    sBossHeart.sohItemEntry = WpdCoverEntry();
    OoT_WorldPickup_NoteHost(&sBossHeart.actor, kMaskCheck);
    WpdDrawLeg("a boss heart holding the Deku Mask", WpdDrawBossHeart, &sBossHeart.actor, kMaskCheck);

    std::memset(&sToken, 0, sizeof(sToken));
    sToken.sohGetItemEntry = WpdCoverEntry();
    OoT_WorldPickup_NoteHost(&sToken.actor, kFairyCheck);
    WpdDrawLeg("a Gold Skulltula token holding a Woodfall Stray Fairy", WpdDrawToken, &sToken.actor, kFairyCheck);

    // The fairy and the fish look their entry up from the check each frame; with
    // no CheckIdentity the fairy's own path returns before drawing anything.
    std::memset(&sFairy, 0, sizeof(sFairy));
    OoT_WorldPickup_NoteHost(&sFairy.actor, kHookshotCheck);
    WpdDrawLeg("a shuffled fairy holding MM's Hookshot", WpdDrawFairy, &sFairy.actor, kHookshotCheck);

    std::memset(&sFish, 0, sizeof(sFish));
    OoT_WorldPickup_NoteHost(&sFish, kMaskCheck);
    if (fishGuarded) {
        WpdDrawLeg("an overworld fish holding the Deku Mask", WpdDrawFish, &sFish, kMaskCheck);
    }
}

// ---------------------------------------------------------------------------
// (b) Mysterious Shuffle and native pickups

void WpdHelperLegs(uint16_t nativeCheck) {
    ComboModel want;
    if (!WpdShelfModel(kMaskCheck, &want)) {
        return;
    }
    Actor host = {};
    OoT_WorldPickup_NoteHost(&host, kMaskCheck);

    sHelperAnswer = false;
    const int control = OoT_WorldPickup_TestDraw(WpdDrawHelperOnly, &host, &want, "(b) control, option off");
    WPD_CHECK(control == 0 && sHelperAnswer,
              "(b) control: with Mysterious Shuffle off the helper answered %d and drew %s (the leg proves nothing)",
              sHelperAnswer ? 1 : 0, control == 0 ? "the model" : "something else");

    CVarSetInteger(kMysteriousKey, 1);
    sHelperAnswer = true;
    const int mysterious = OoT_WorldPickup_TestDraw(WpdDrawHelperOnly, &host, nullptr, "(b) Mysterious Shuffle on");
    CVarClear(kMysteriousKey);
    WPD_CHECK(mysterious == 0 && !sHelperAnswer,
              "(b) with Mysterious Shuffle on the helper answered %d and %s; want 0 and nothing, so the caller draws "
              "the mystery item",
              sHelperAnswer ? 1 : 0, mysterious == 0 ? "drew nothing" : "drew a model");

    std::memset(&sNative, 0, sizeof(sNative));
    OoT_WorldPickup_NoteHost(&sNative, nativeCheck);
    sHelperAnswer = true;
    const int native = OoT_WorldPickup_TestDraw(WpdDrawHelperOnly, &sNative, nullptr, "(b) a native pickup");
    WPD_CHECK(native == 0 && !sHelperAnswer && OoT_WorldPickup_ForeignCheck(&sNative) == 0,
              "(b) a pickup of a check with no MM item answered %d, %s, record 0x%04X; want 0, nothing, no record",
              sHelperAnswer ? 1 : 0, native == 0 ? "drew nothing" : "drew a model",
              (unsigned)OoT_WorldPickup_ForeignCheck(&sNative));
    ObjectExtension_Free(&host);
    ObjectExtension_Free(&sNative);
}

// ---------------------------------------------------------------------------
// (c) dressing

void WpdDressingLegs(uint16_t nativeCheck) {
    struct Row {
        uint16_t rc;
        int want;
        const char* what;
    };
    const Row rows[] = {
        { kHookshotCheck, (int)ITEM_CATEGORY_MAJOR, "MM's Hookshot" },
        { kFairyCheck, (int)ITEM_CATEGORY_LESSER, "a Woodfall Stray Fairy" },
        { kMaskCheck, (int)ITEM_CATEGORY_MAJOR, "the Deku Mask" },
    };
    for (int i = 0; i < 3; i++) {
        std::memset(&sDressed[i], 0, sizeof(Actor));
        OoT_WorldPickup_NoteHost(&sDressed[i], rows[i].rc);
        const int got = OoT_WorldPickup_CsmcCategory(&sDressed[i], (int)ITEM_CATEGORY_JUNK);
        printf("[TEST]   (c) a pot holding %s is dressed as class %d (want %d)\n", rows[i].what, got, rows[i].want);
        WPD_CHECK(got == rows[i].want, "(c) a pot holding %s is dressed as class %d, want %d (the cover's junk is 0)",
                  rows[i].what, got, rows[i].want);
    }
    // A native pickup keeps its own class; a native note takes an old record away.
    Actor native = {};
    OoT_WorldPickup_NoteHost(&native, nativeCheck);
    WPD_CHECK(OoT_WorldPickup_CsmcCategory(&native, (int)ITEM_CATEGORY_SMALL_KEY) == (int)ITEM_CATEGORY_SMALL_KEY,
              "(c) a native pot's class changed");
    OoT_WorldPickup_NoteHost(&sDressed[0], nativeCheck);
    WPD_CHECK(OoT_WorldPickup_CsmcCategory(&sDressed[0], (int)ITEM_CATEGORY_JUNK) == (int)ITEM_CATEGORY_JUNK &&
                  OoT_WorldPickup_ForeignCheck(&sDressed[0]) == 0,
              "(c) noting a native check left the old MM record on the actor");
    // A dropped item carries its check either way.
    EnItem00 drop = {};
    OoT_WorldPickup_ArmDrop(&drop, nativeCheck);
    WPD_CHECK((uint16_t)drop.randoCheck == nativeCheck && OoT_WorldPickup_ForeignCheck(&drop.actor) == 0,
              "(c) a native drop's randoCheck 0x%04X, record 0x%04X; want 0x%04X and none", (unsigned)drop.randoCheck,
              (unsigned)OoT_WorldPickup_ForeignCheck(&drop.actor), (unsigned)nativeCheck);
    OoT_WorldPickup_ArmDrop(&drop, kFairyCheck);
    WPD_CHECK((uint16_t)drop.randoCheck == kFairyCheck && OoT_WorldPickup_ForeignCheck(&drop.actor) == kFairyCheck,
              "(c) a hosting drop's randoCheck 0x%04X, record 0x%04X; want 0x%04X twice", (unsigned)drop.randoCheck,
              (unsigned)OoT_WorldPickup_ForeignCheck(&drop.actor), (unsigned)kFairyCheck);
    for (Actor& a : sDressed) {
        ObjectExtension_Free(&a);
    }
    ObjectExtension_Free(&native);
    ObjectExtension_Free(&drop.actor);
}

// ---------------------------------------------------------------------------
// (d) source

std::string WpdReadFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.good()) {
        return std::string();
    }
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// The body of the function whose definition starts with `signature`, braces
// matched from the first '{' at or after it; empty when not found.
std::string WpdFunctionBody(const std::string& source, const std::string& signature) {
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

int WpdCount(const std::string& text, const std::string& needle) {
    int n = 0;
    for (size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + needle.size())) {
        n++;
    }
    return n;
}

int WpdCountRegex(const std::string& text, const std::regex& re) {
    return (int)std::distance(std::sregex_iterator(text.begin(), text.end(), re), std::sregex_iterator());
}

void WpdSourceLegs(const std::string& sourceDir) {
    const std::string dir = sourceDir + "/games/oot/soh/Enhancements/randomizer/";
    const std::string kAdjust = "Randomizer_AdjustItemCategory(";
    const std::string kWrap = "OoT_WorldPickup_CsmcCategory(";

    // (d1) the dressing sites.
    struct Site {
        const char* file;
        const char* signature;
    };
    const Site sites[] = {
        { "ShufflePots.cpp", "extern \"C\" void ObjTsubo_RandomizerDraw(Actor* thisx, PlayState* play) {" },
        { "ShuffleCrates.cpp", "extern \"C\" void ObjKibako2_RandomizerDraw(Actor* thisx, PlayState* play) {" },
        { "ShuffleCrates.cpp", "extern \"C\" void ObjKibako_RandomizerDraw(Actor* thisx, PlayState* play) {" },
        { "ShuffleGrass.cpp", "extern \"C\" void EnKusa_RandomizerDraw(Actor* thisx, PlayState* play) {" },
        { "ShuffleRocks.cpp",
          "static void Sparkles(PlayState* play, Actor* actor, bool boulder, CheckIdentity rockIdentity) {" },
        { "ShuffleIcicles.cpp", "extern \"C\" void DrawItemHalo(Actor* icicleActor) {" },
        { "ShuffleRedIce.cpp", "void BgIceShelter_RandomizerDrawSetup(void* actor) {" },
        { "ShuffleWonderItems.cpp", "void EnWonderItem_RandomizerDrawSetup(void* refActor) {" },
        { "ShuffleTrees.cpp", "extern \"C\" void EnWood02_RandomizerDraw(Actor* thisx, PlayState* play) {" },
    };
    struct FileTotal {
        const char* file;
        int wrapped;
    };
    FileTotal totals[] = {
        { "ShufflePots.cpp", 0 },        { "ShuffleCrates.cpp", 0 },  { "ShuffleGrass.cpp", 0 },
        { "ShuffleRocks.cpp", 0 },       { "ShuffleIcicles.cpp", 0 }, { "ShuffleRedIce.cpp", 0 },
        { "ShuffleWonderItems.cpp", 0 }, { "ShuffleTrees.cpp", 0 },
    };
    for (const Site& site : sites) {
        const std::string body = WpdFunctionBody(WpdReadFile(dir + site.file), site.signature);
        WPD_CHECK(!body.empty(), "(d) cannot find %s in %s", site.signature, site.file);
        int wrapped = 0;
        for (size_t at = body.find(kAdjust); at != std::string::npos; at = body.find(kAdjust, at + 1)) {
            const size_t wrap = body.find(kWrap, at);
            const size_t next = body.find(kAdjust, at + 1);
            WPD_CHECK(wrap != std::string::npos && (next == std::string::npos || wrap < next),
                      "(d) %s: a Randomizer_AdjustItemCategory( in %s is not followed by OoT_WorldPickup_CsmcCategory(",
                      site.file, site.signature);
            wrapped++;
        }
        WPD_CHECK(wrapped > 0, "(d) %s: %s asks no Randomizer_AdjustItemCategory", site.file, site.signature);
        for (FileTotal& t : totals) {
            if (std::strcmp(t.file, site.file) == 0) {
                t.wrapped += wrapped;
            }
        }
    }
    for (const FileTotal& t : totals) {
        const int all = WpdCount(WpdReadFile(dir + t.file), kAdjust);
        WPD_CHECK(all == t.wrapped, "(d) %s asks Randomizer_AdjustItemCategory %d time(s), %d of them wrapped", t.file,
                  all, t.wrapped);
    }

    // (d2) every dummy item00 a world pickup spawns is armed on the next line.
    struct Drops {
        const char* file;
        int draws; // item00 draw assignments in the file
        int armed; // of them armed
    };
    const Drops drops[] = {
        { "ShufflePots.cpp", 1, 1 },
        { "ShuffleCrates.cpp", 2, 2 },
        { "ShuffleGrass.cpp", 1, 1 },
        { "ShuffleTrees.cpp", 2, 2 },
        { "ShuffleRocks.cpp", 1, 1 },
        { "ShuffleIcicles.cpp", 1, 1 },
        { "ShuffleRedIce.cpp", 1, 1 },
        { "ShuffleWonderItems.cpp", 2, 2 },
        { "ShuffleBeehives.cpp", 1, 1 },
        { "ShuffleFreestanding.cpp", 1, 1 },
        // The collectible heart pieces and keys; the other is the give-item-entry
        // item00, which hosts nothing.
        { "hook_handlers.cpp", 2, 1 },
    };
    const std::regex armedRe(R"(item00->actor\.draw = \(ActorFunc\)EnItem00_DrawRandomizedItem;\r?\n)"
                             R"((#ifdef RSBS_SINGLE_EXECUTABLE\r?\n)?\s*OoT_WorldPickup_ArmDrop\(item00, )");
    for (const Drops& d : drops) {
        const std::string text = WpdReadFile(dir + d.file);
        const int draws = WpdCount(text, "item00->actor.draw = (ActorFunc)EnItem00_DrawRandomizedItem;");
        const int armed = WpdCountRegex(text, armedRe);
        WPD_CHECK(!text.empty() && draws == d.draws && armed == d.armed,
                  "(d) %s: %d dropped-item draw(s), %d armed; want %d and %d", d.file, draws, armed, d.draws, d.armed);
    }

    // (d3) the host notes, one per identity site a draw or dressing reads.
    struct Notes {
        const char* file;
        int notes;
    };
    const Notes notes[] = {
        { "ShufflePots.cpp", 1 },
        { "ShuffleCrates.cpp", 2 },
        { "ShuffleGrass.cpp", 1 },
        { "ShuffleRocks.cpp", 3 },
        { "ShuffleIcicles.cpp", 1 },
        { "ShuffleRedIce.cpp", 1 },
        { "ShuffleWonderItems.cpp", 1 },
        { "ShuffleTrees.cpp", 1 },
        { "ShuffleFairies.cpp", 1 },
        { "fishsanity.cpp", 1 },
        // The boss heart and the token.
        { "hook_handlers.cpp", 2 },
    };
    const std::regex noteRe(R"(\n\s+OoT_WorldPickup_NoteHost\()");
    for (const Notes& n : notes) {
        const std::string text = WpdReadFile(dir + n.file);
        const int got = WpdCountRegex(text, noteRe);
        WPD_CHECK(!text.empty() && got == n.notes, "(d) %s notes its hosts %d time(s), want %d", n.file, got, n.notes);
    }
}

// (d4) the fish's draw asks the host test before anything else. Run before
// leg (a): without it the fish's draw reaches the real fish lookup.
bool WpdFishDrawGuarded(const std::string& sourceDir) {
    const std::string body =
        WpdFunctionBody(WpdReadFile(sourceDir + "/games/oot/soh/Enhancements/randomizer/fishsanity.cpp"),
                        "void Fishsanity_DrawEnFish(struct Actor* actor, struct PlayState* play) {");
    const size_t first = body.find_first_not_of(" \t\r\n", 1);
    const bool guarded = first != std::string::npos &&
                         body.compare(first, 51, "if (OoT_DrawForeignWorldItem(actor, play, 30.0f)) {") == 0 &&
                         body.find("return;", first) < body.find("IdentifyFish(");
    WPD_CHECK(guarded,
              "(d4) fishsanity.cpp: Fishsanity_DrawEnFish does not begin with the OoT_DrawForeignWorldItem early "
              "return (the fish draw leg is skipped)");
    return guarded;
}

} // namespace

extern "C" int OoT_WorldPickupDraw_RunHeadless(const char* sourceDir) {
    printf("[TEST] oot-world-pickup-draw: an OoT world pickup hosting an MM item draws and is dressed by that item "
           "(#1600 step 7)\n");
    sWpdFailures = 0;
    if (sourceDir == nullptr || sourceDir[0] == '\0') {
        printf("[TEST] FAIL (oot-world-pickup-draw): no source directory\n");
        return 1;
    }

    ComboForeignPlacement saved[RSBS_FOREIGN_PLACEMENT_CAP];
    std::memcpy(saved, gComboCtx.foreignPlacementsOoT, sizeof(saved));
    const int savedMysterious = CVarGetInteger(kMysteriousKey, 0);
    CVarClear(kMysteriousKey);
    Combo_ClearForeignPlacementsOoT();

    SharedItem hookshot;
    SharedItem mask;
    SharedItem fairy;
    const uint16_t nativeCheck = WpdNativeCheck();
    WPD_CHECK(nativeCheck != 0, "setup: no OoT check id without an MM item in 0x0F00-0x0FFE");
    if (WpdNamed("Hookshot", &hookshot) && WpdNamed("Deku Mask", &mask) && WpdNamed("Woodfall Stray Fairy", &fairy) &&
        nativeCheck != 0) {
        WpdDrawLegs(hookshot, mask, fairy, WpdFishDrawGuarded(sourceDir));
        WpdHelperLegs(nativeCheck);
        WpdDressingLegs(nativeCheck);
    }
    WpdSourceLegs(sourceDir);

    ObjectExtension_Free(&sDrop.actor);
    ObjectExtension_Free(&sBossHeart.actor);
    ObjectExtension_Free(&sToken.actor);
    ObjectExtension_Free(&sFairy.actor);
    ObjectExtension_Free(&sFish);
    std::memcpy(gComboCtx.foreignPlacementsOoT, saved, sizeof(saved));
    if (savedMysterious != 0) {
        CVarSetInteger(kMysteriousKey, savedMysterious);
    } else {
        CVarClear(kMysteriousKey);
    }

    if (sWpdFailures != 0) {
        printf("[TEST] FAIL (oot-world-pickup-draw): %d check(s) failed\n", sWpdFailures);
        return 1;
    }
    printf("[TEST] PASS (oot-world-pickup-draw): dropped items, boss hearts, tokens, fairies and overworld fish draw "
           "the MM item they host, Mysterious Shuffle still draws the mystery item, the containers are dressed by "
           "the MM item's class, and every drop and dressing site asks\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
