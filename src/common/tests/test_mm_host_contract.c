/**
 * @file test_mm_host_contract.c
 * @brief MAJORA'S MASK'S HOST CONTRACT (#1600 steps 3 and 5): the C halves of
 *        the mm-host-contract-sweep and mm-host-actor-arming rows.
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

} // namespace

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
