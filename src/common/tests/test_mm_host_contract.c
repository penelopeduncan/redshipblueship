/**
 * @file test_mm_host_contract.c
 * @brief MAJORA'S MASK'S HOST CONTRACT (#1600 steps 3, 5 and 6): the C halves of
 *        the mm-host-contract-sweep, mm-host-actor-arming and mm-host-reasons
 *        rows.
 *
 * ============================================================================
 * mm-host-contract-sweep (CTest MmHostContractSweep, redship tier, ROM-free,
 * generates nothing)
 * ============================================================================
 *
 *  The runtime legs, (a) the classes, (c) the delivery sweep and (d) the
 *  counts, live in games/mm/2s2h/mm_host_contract_sweep_test.cpp
 *  (MM_HostContractSweep_Run), which this wrapper drives with OoT's Megaton
 *  Hammer, an item that crosses. Then, from source, (b) the arming table that
 *  file exports:
 *    (b1) every row's file is readable and holds the row's hook (red when a
 *         hook is renamed or moved, so the table names a site that is gone);
 *    (b2) every ACTOR check of a type whose row says its file names its checks
 *         is named, as a whole word, in one of its type's files (red when a new
 *         flagless check is added with no arming code, or its arming moves to a
 *         file the table does not name).
 *
 * ============================================================================
 * mm-host-actor-arming (CTest MmHostActorArming, redship tier, ROM-free,
 * generates nothing)
 * ============================================================================
 *
 *  (r) FROM SOURCE, FIRST: Rando::ActorBehavior::IsSpentForeignHost answers
 *      Rando::Foreign::IsDeliveredForeignHost, and each respawn gate of #1600
 *      step 5 asks it next to `cycleObtained`: kMhcGates gives each file's
 *      count of calls (ObjTsubo, ObjKibako, ObjTaru, ObjSnowball, ObjGrass five,
 *      ObjTree two, ObjComb two, EnButte, EnItem00 two, EnTakaraya, WonderItems
 *      five, EnRuppecrow, EnGamelupy; since step 7 ItemBHeart, EnSi, EnElforg
 *      three, EnCow, EnMinifrog, ObjWarpstone two), and every call sits within
 *      a few lines of a `cycleObtained` read (EnTakaraya's: of the check id's
 *      range test, as it gates the swap to the rando's action; ItemBHeart's: of
 *      its save check's read; EnSi's: of its `shuffled` test; EnElforg's: of a
 *      stray fairy name). Red when a gate is reverted or a new copy of one is
 *      added without the helper.
 *  Then the runtime legs in games/mm/2s2h/mm_host_actor_arming_test.cpp
 *  (MM_HostActorArming_Run), told whether (r) passed: its spawn-gate legs run
 *  only then, as a reverted spawn gate would spawn into a stand-in play state.
 *
 * ============================================================================
 * mm-host-reasons (CTest MmHostReasons, redship tier, ROM-free, generates
 * nothing)
 * ============================================================================
 *
 *  Every leg lives in games/mm/2s2h/mm_host_contract_sweep_test.cpp
 *  (MM_HostReasons_Run), beside the step 3 classes it is checked against: the
 *  predicate before #1600 step 6, restated, answers as the reason table does
 *  for every id in every state it read; the rows per reason, the HOST_OK rows
 *  and the song rows are frozen; a made-up type is DENY_UNCLASSIFIED; and every
 *  row that can host is in a class the step 3 sweep covers. The sweep proves
 *  delivery for the FLAG rows only; for the songs it is SongCheckTables and
 *  MMSongHostGuard, for Tingle's maps, the Hags' slot and the shelves
 *  ForeignItemGiveShop (Gorman's milk and the Milk Bar: arming by name only).
 *
 * ============================================================================
 * mm-world-pickup-draw (CTest MmWorldPickupDraw, redship tier, ROM-free,
 * generates nothing; #1600 step 7)
 * ============================================================================
 *
 *  (w) FROM SOURCE, FIRST: Rando::ActorBehavior::DrawCheckItem (ActorBehavior.cpp)
 *      draws a foreign host's own model (Rando::Foreign::DrawForeignModelForCheck)
 *      or MM's model-less stand-in, and every world pickup's draw goes through
 *      it: kMhcDraws gives each file's count of calls (one each: ObjTsubo,
 *      ObjKibako, ObjTaru, ObjSnowball, ObjGrass, ObjTree, ObjComb, EnItem00,
 *      EnButte, EnGamelupy, EnRuppecrow, EnElforg, EnSi, ItemBHeart), and none
 *      of those files still draws the save table's item itself
 *      (`Rando::DrawItem(Rando::ConvertItem(`), which for a foreign host is the
 *      junk cover. Red when a draw is put back. The nine drops' 30x and the
 *      butterfly's 8x, which no runtime case can reach, are pinned too: each
 *      must be the statement right before the file's DrawCheckItem call.
 *  (v) FROM SOURCE: Rando::ActorBehavior::DressingTypeForCheck answers
 *      Rando::Foreign::ChestItemTypeForCheck over the item's own type, and the
 *      four files that dress a pickup under "Chest Size & Texture Matches
 *      Contents" ask it (kMhcDressings: ObjTsubo one, ObjKibako two, ObjTaru
 *      one, ObjGrass three) and never read an item's type themselves
 *      (`Rando::StaticData::Items[`), which for a foreign host is the junk
 *      cover's.
 *  Then the runtime legs in games/mm/2s2h/mm_world_pickup_draw_test.cpp
 *  (MM_WorldPickupDraw_Run), told whether (w) passed: its draws run only then,
 *  as a draw of the cover would load a model a ROM-free row has not got.
 *
 * Linkage note: #included into test_runner.cpp at FILE SCOPE (compiled as C++),
 * like its neighbours; every symbol under test is C-linkage. Helpers carry the
 * Mhc prefix because every included test file shares one translation unit.
 */

#include "../test_runner.h"
#include "test_named_items.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

extern "C" {
// games/mm/2s2h/mm_host_contract_sweep_test.cpp.
int MM_HostContractSweep_Run(uint8_t ootOrigin, uint16_t ootItemId);
int MM_HostContractSweep_ArmingSiteCount(void);
int MM_HostContractSweep_ArmingSite(int i, const char** typeName, const char** actor, const char** file,
                                    const char** hook, int* namesEachCheck);
int MM_HostContractSweep_ActorCheckCount(void);
int MM_HostContractSweep_ActorCheck(int i, const char** typeName, const char** checkName);
// games/mm/2s2h/mm_host_actor_arming_test.cpp.
int MM_HostActorArming_Run(uint8_t ootOrigin, uint16_t ootItemId, int gatesInSource);
// games/mm/2s2h/mm_host_contract_sweep_test.cpp (#1600 step 6).
int MM_HostReasons_Run(void);
// games/mm/2s2h/mm_world_pickup_draw_test.cpp (#1600 step 7).
int MM_WorldPickupDraw_Run(uint8_t ootOrigin, uint16_t ootItemId, int drawsInSource);
}

namespace {

int sMhcFailures = 0;

#define MHC_CHECK(cond, ...)        \
    do {                            \
        if (!(cond)) {              \
            printf("[TEST] FAIL "); \
            printf(__VA_ARGS__);    \
            sMhcFailures++;         \
        }                           \
    } while (0)

/** @p rel under the source tree, with '\r' dropped; "" if unreadable. */
std::string MhcReadSource(const char* rel) {
#ifdef RSBS_SOURCE_DIR
    std::ifstream in(std::string(RSBS_SOURCE_DIR) + "/" + rel, std::ios::binary);
    if (!in.good()) {
        return std::string();
    }
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::string out;
    out.reserve(text.size());
    for (const char c : text) {
        if (c != '\r') {
            out.push_back(c);
        }
    }
    return out;
#else
    (void)rel;
    return std::string();
#endif
}

bool MhcIsIdentChar(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

/** True when @p word occurs in @p text with no identifier character on either side. */
bool MhcHasWord(const std::string& text, const char* word) {
    const size_t len = strlen(word);
    for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 1)) {
        const bool before = at == 0 || !MhcIsIdentChar(text[at - 1]);
        const bool after = at + len >= text.size() || !MhcIsIdentChar(text[at + len]);
        if (before && after) {
            return true;
        }
    }
    return false;
}

/** (b1) and (b2). */
void MhcCheckArmingTable() {
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (mm-host-contract-sweep): (b) RSBS_SOURCE_DIR is not defined, so no arming site can be read\n");
    sMhcFailures++;
#else
    const int sites = MM_HostContractSweep_ArmingSiteCount();
    MHC_CHECK(sites > 0, "(mm-host-contract-sweep): (b) the arming table is empty\n");
    std::map<std::string, std::string> sources;                  // file -> text
    std::map<std::string, std::vector<std::string>> namingFiles; // type -> files that name its checks
    for (int i = 0; i < sites; i++) {
        const char* typeName = nullptr;
        const char* actor = nullptr;
        const char* file = nullptr;
        const char* hook = nullptr;
        int namesEachCheck = 0;
        if (!MM_HostContractSweep_ArmingSite(i, &typeName, &actor, &file, &hook, &namesEachCheck)) {
            continue;
        }
        if (sources.find(file) == sources.end()) {
            sources[file] = MhcReadSource(file);
        }
        const std::string& text = sources[file];
        MHC_CHECK(!text.empty(), "(mm-host-contract-sweep): (b1) %s / %s: %s is not readable\n", typeName, actor, file);
        MHC_CHECK(text.empty() || text.find(hook) != std::string::npos,
                  "(mm-host-contract-sweep): (b1) %s / %s: %s no longer holds its arming hook \"%s\"\n", typeName,
                  actor, file, hook);
        if (namesEachCheck != 0) {
            namingFiles[typeName].push_back(file);
        }
    }
    const int checks = MM_HostContractSweep_ActorCheckCount();
    int named = 0;
    int unnamed = 0;
    for (int i = 0; i < checks; i++) {
        const char* typeName = nullptr;
        const char* checkName = nullptr;
        if (!MM_HostContractSweep_ActorCheck(i, &typeName, &checkName)) {
            continue;
        }
        const auto files = namingFiles.find(typeName);
        if (files == namingFiles.end()) {
            continue; // a type armed by base + offset names only its bases
        }
        bool found = false;
        for (const std::string& file : files->second) {
            found = found || MhcHasWord(sources[file], checkName);
        }
        if (found) {
            named++;
        } else {
            if (unnamed < 25) {
                printf("[TEST] FAIL (mm-host-contract-sweep): (b2) flagless %s (%s) is named in none of its type's "
                       "arming files\n",
                       checkName, typeName);
            }
            unnamed++;
        }
    }
    sMhcFailures += unnamed;
    printf("[TEST] mm-host-contract-sweep: (b) %d arming rows, %d ACTOR checks, %d named in their type's arming "
           "files\n",
           sites, checks, named);
#endif
}

// (r) Each respawn gate's file, its count of IsSpentForeignHost calls, and the
// text each call sits beside: `cycleObtained`, except the Treasure Chest Shop,
// whose call gates the swap to the rando's action (the check id's range test),
// so a spent host keeps the vanilla game.
struct MhcGateFile {
    const char* file;
    int calls;
    const char* beside;
};
const MhcGateFile kMhcGates[] = {
    { "games/mm/2s2h/Rando/ActorBehavior/ObjTsubo.cpp", 1, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjKibako.cpp", 1, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjTaru.cpp", 1, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjSnowball.cpp", 1, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjGrass.cpp", 5, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjTree.cpp", 2, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjComb.cpp", 2, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/EnButte.cpp", 1, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/EnItem00.cpp", 2, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/EnTakaraya.cpp", 1, "RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_ZORA" },
    { "games/mm/2s2h/Rando/ActorBehavior/WonderItems.cpp", 5, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/EnRuppecrow.cpp", 1, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/EnGamelupy.cpp", 1, "cycleObtained" },
    // #1600 step 7: the world actors whose check gives once per file (spent: spawns nothing).
    { "games/mm/2s2h/Rando/ActorBehavior/ItemBHeart.cpp", 1, "RANDO_SAVE_CHECKS" },
    { "games/mm/2s2h/Rando/ActorBehavior/EnSi.cpp", 1, "shuffled" },
    { "games/mm/2s2h/Rando/ActorBehavior/EnElforg.cpp", 3, "STRAY_FAIRY" },
    // A spent cow, frog or owl statue behaves as one taken this cycle.
    { "games/mm/2s2h/Rando/ActorBehavior/EnCow.cpp", 1, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/EnMinifrog.cpp", 1, "cycleObtained" },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjWarpstone.cpp", 2, "cycleObtained" },
};

/** (r); the number of failures. */
int MhcCheckGatesInSource() {
    int failures = 0;
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (mm-host-actor-arming): (r) RSBS_SOURCE_DIR is not defined, so no gate can be read\n");
    failures++;
#else
    const char* const call = "Rando::ActorBehavior::IsSpentForeignHost(";
    const std::string helperFile = MhcReadSource("games/mm/2s2h/Rando/ActorBehavior/ActorBehavior.cpp");
    const size_t def = helperFile.find("bool Rando::ActorBehavior::IsSpentForeignHost(RandoCheckId rc) {");
    const size_t end = def == std::string::npos ? def : helperFile.find("\n}\n", def);
    const std::string body =
        def == std::string::npos || end == std::string::npos ? std::string() : helperFile.substr(def, end - def);
    if (body.find("return Rando::Foreign::IsDeliveredForeignHost(rc);") == std::string::npos) {
        printf("[TEST] FAIL (mm-host-actor-arming): (r) IsSpentForeignHost (ActorBehavior.cpp) does not answer "
               "Rando::Foreign::IsDeliveredForeignHost(rc)\n");
        failures++;
    }
    for (const MhcGateFile& gate : kMhcGates) {
        const std::string text = MhcReadSource(gate.file);
        int calls = 0;
        int unpaired = 0;
        for (size_t at = text.find(call); at != std::string::npos; at = text.find(call, at + 1)) {
            calls++;
            const size_t from = at > 240 ? at - 240 : 0;
            if (text.substr(from, at - from).find(gate.beside) == std::string::npos) {
                unpaired++;
            }
        }
        if (text.empty() || calls != gate.calls || unpaired != 0) {
            printf("[TEST] FAIL (mm-host-actor-arming): (r) %s asks IsSpentForeignHost %d time(s) (%d away from "
                   "%s), expected %d, each beside it: a respawn gate lost the delivered-means-spent rule\n",
                   gate.file, calls, unpaired, gate.beside, gate.calls);
            failures++;
        }
    }
#endif
    return failures;
}

// (w) Each world pickup's draw file, its count of DrawCheckItem calls, and the
// pre-scale the line before its call applies (nullptr: none to pin).
struct MhcDrawFile {
    const char* file;
    int calls;
    const char* scale;
};

const char* const kMhcDropScale = "MM_Matrix_Scale(30.0f, 30.0f, 30.0f, MTXMODE_APPLY);";
const MhcDrawFile kMhcDraws[] = {
    { "games/mm/2s2h/Rando/ActorBehavior/ObjTsubo.cpp", 1, kMhcDropScale },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjKibako.cpp", 1, kMhcDropScale },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjTaru.cpp", 1, kMhcDropScale },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjSnowball.cpp", 1, kMhcDropScale },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjGrass.cpp", 1, kMhcDropScale },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjTree.cpp", 1, kMhcDropScale },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjComb.cpp", 1, kMhcDropScale },
    { "games/mm/2s2h/Rando/ActorBehavior/EnItem00.cpp", 1, kMhcDropScale },
    { "games/mm/2s2h/Rando/ActorBehavior/EnButte.cpp", 1, "MM_Matrix_Scale(8.0f, 8.0f, 8.0f, MTXMODE_APPLY);" },
    { "games/mm/2s2h/Rando/ActorBehavior/EnGamelupy.cpp", 1 },
    { "games/mm/2s2h/Rando/ActorBehavior/EnRuppecrow.cpp", 1, kMhcDropScale },
    { "games/mm/2s2h/Rando/ActorBehavior/EnElforg.cpp", 1 },
    { "games/mm/2s2h/Rando/ActorBehavior/EnSi.cpp", 1 },
    { "games/mm/2s2h/Rando/ActorBehavior/ItemBHeart.cpp", 1 },
};

// (v) Each file that dresses a pickup by its item, and its count of DressingTypeForCheck calls.
const MhcDrawFile kMhcDressings[] = {
    { "games/mm/2s2h/Rando/ActorBehavior/ObjTsubo.cpp", 1 },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjKibako.cpp", 2 },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjTaru.cpp", 1 },
    { "games/mm/2s2h/Rando/ActorBehavior/ObjGrass.cpp", 3 },
};

/** The occurrences of @p what in @p text. */
int MhcCount(const std::string& text, const char* what) {
    int n = 0;
    for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1)) {
        n++;
    }
    return n;
}

/** (w) and (v); the number of failures. */
int MhcCheckDrawsInSource() {
    int failures = 0;
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (mm-world-pickup-draw): (w) RSBS_SOURCE_DIR is not defined, so no draw can be read\n");
    failures++;
#else
    const std::string helperFile = MhcReadSource("games/mm/2s2h/Rando/ActorBehavior/ActorBehavior.cpp");
    const size_t def = helperFile.find("void Rando::ActorBehavior::DrawCheckItem(RandoCheckId rc, Actor* actor) {");
    const size_t end = def == std::string::npos ? def : helperFile.find("\n}\n", def);
    const std::string body =
        def == std::string::npos || end == std::string::npos ? std::string() : helperFile.substr(def, end - def);
    const size_t foreign = body.find("if (Rando::Foreign::IsForeignCheck(rc)) {");
    const size_t model = body.find("Rando::Foreign::DrawForeignModelForCheck(rc, MM_gPlayState)");
    const size_t standIn = body.find("Rando::DrawItem(RI_NONE, actor);");
    const size_t native =
        body.find("Rando::DrawItem(Rando::ConvertItem(RANDO_SAVE_CHECKS[rc].randoItemId, rc), actor);");
    if (foreign == std::string::npos || model == std::string::npos || standIn == std::string::npos ||
        native == std::string::npos || !(foreign < model && model < standIn && standIn < native)) {
        printf("[TEST] FAIL (mm-world-pickup-draw): (w) DrawCheckItem (ActorBehavior.cpp) does not draw a foreign "
               "host's model (or the stand-in) before, and instead of, the save table's item\n");
        failures++;
    }
    for (const MhcDrawFile& draw : kMhcDraws) {
        const std::string text = MhcReadSource(draw.file);
        const int calls = MhcCount(text, "Rando::ActorBehavior::DrawCheckItem(");
        const int cover = MhcCount(text, "Rando::DrawItem(Rando::ConvertItem(");
        if (draw.scale != nullptr) {
            // The pre-scale is the statement right before the call: a changed scale resizes the hosted model.
            const size_t call = text.find("Rando::ActorBehavior::DrawCheckItem(");
            const size_t last = call == std::string::npos ? call : text.find_last_not_of(" \t\r\n", call - 1);
            const size_t len = strlen(draw.scale);
            if (last == std::string::npos || last + 1 < len || text.compare(last + 1 - len, len, draw.scale) != 0) {
                printf("[TEST] FAIL (mm-world-pickup-draw): (w) %s does not apply `%s` right before its "
                       "DrawCheckItem call: the pickup's hosted model would change size\n",
                       draw.file, draw.scale);
                failures++;
            }
        }
        if (text.empty() || calls != draw.calls || cover != 0) {
            printf("[TEST] FAIL (mm-world-pickup-draw): (w) %s calls DrawCheckItem %d time(s), expected %d, and draws "
                   "the save table's item itself %d time(s), expected 0: a world pickup would show a foreign host's "
                   "junk cover\n",
                   draw.file, calls, draw.calls, cover);
            failures++;
        }
    }
    const size_t dress = helperFile.find("RandoItemType Rando::ActorBehavior::DressingTypeForCheck(RandoCheckId rc) {");
    const size_t dressEnd = dress == std::string::npos ? dress : helperFile.find("\n}\n", dress);
    const std::string dressBody = dress == std::string::npos || dressEnd == std::string::npos
                                      ? std::string()
                                      : helperFile.substr(dress, dressEnd - dress);
    if (dressBody.find("randoItemType = Rando::Foreign::ChestItemTypeForCheck(rc, randoItemType);") ==
        std::string::npos) {
        printf("[TEST] FAIL (mm-world-pickup-draw): (v) DressingTypeForCheck (ActorBehavior.cpp) does not dress a "
               "foreign host by the hosted item's class (Rando::Foreign::ChestItemTypeForCheck)\n");
        failures++;
    }
    for (const MhcDrawFile& dressing : kMhcDressings) {
        const std::string text = MhcReadSource(dressing.file);
        const int calls = MhcCount(text, "Rando::ActorBehavior::DressingTypeForCheck(");
        const int own = MhcCount(text, "Rando::StaticData::Items[");
        if (text.empty() || calls != dressing.calls || own != 0) {
            printf("[TEST] FAIL (mm-world-pickup-draw): (v) %s asks DressingTypeForCheck %d time(s), expected %d, and "
                   "reads an item's type itself %d time(s), expected 0: a pickup would be dressed by a foreign "
                   "host's junk cover\n",
                   dressing.file, calls, dressing.calls, own);
            failures++;
        }
    }
#endif
    return failures;
}

} // namespace

TestResult MmWorldPickupDraw_Run(void) {
    SharedItem hammer;
    if (!TestNamedItem((uint8_t)GAME_OOT, "Megaton Hammer", &hammer)) {
        printf("[TEST] FAIL (mm-world-pickup-draw): OoT has no item named \"Megaton Hammer\"\n");
        return TEST_FAIL;
    }
    const int sourceFailures = MhcCheckDrawsInSource();
    const int rc = MM_WorldPickupDraw_Run(hammer.originGame, hammer.id, sourceFailures == 0 ? 1 : 0);
    if (rc != 0 || sourceFailures != 0) {
        printf("[TEST] FAIL (mm-world-pickup-draw): %d source failure(s), runtime legs %s\n", sourceFailures,
               rc == 0 ? "passed" : "failed");
        return TEST_FAIL;
    }
    printf("[TEST] PASS: mm-world-pickup-draw (source)\n");
    return TEST_PASS;
}

TestResult MmHostActorArming_Run(void) {
    SharedItem hammer;
    if (!TestNamedItem((uint8_t)GAME_OOT, "Megaton Hammer", &hammer)) {
        printf("[TEST] FAIL (mm-host-actor-arming): OoT has no item named \"Megaton Hammer\"\n");
        return TEST_FAIL;
    }
    const int sourceFailures = MhcCheckGatesInSource();
    const int rc = MM_HostActorArming_Run(hammer.originGame, hammer.id, sourceFailures == 0 ? 1 : 0);
    if (rc != 0 || sourceFailures != 0) {
        printf("[TEST] FAIL (mm-host-actor-arming): %d source failure(s), runtime legs %s\n", sourceFailures,
               rc == 0 ? "passed" : "failed");
        return TEST_FAIL;
    }
    printf("[TEST] PASS: mm-host-actor-arming (source)\n");
    return TEST_PASS;
}

TestResult MmHostContractSweep_Run(void) {
    SharedItem hammer;
    if (!TestNamedItem((uint8_t)GAME_OOT, "Megaton Hammer", &hammer)) {
        printf("[TEST] FAIL (mm-host-contract-sweep): OoT has no item named \"Megaton Hammer\"\n");
        return TEST_FAIL;
    }
    sMhcFailures = 0;
    const int rc = MM_HostContractSweep_Run(hammer.originGame, hammer.id);
    MhcCheckArmingTable();
    if (rc != 0 || sMhcFailures != 0) {
        printf("[TEST] FAIL (mm-host-contract-sweep): %d source failure(s), runtime legs %s\n", sMhcFailures,
               rc == 0 ? "passed" : "failed");
        return TEST_FAIL;
    }
    printf("[TEST] PASS: mm-host-contract-sweep (source)\n");
    return TEST_PASS;
}

TestResult MmHostReasons_Run(void) {
    return MM_HostReasons_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
