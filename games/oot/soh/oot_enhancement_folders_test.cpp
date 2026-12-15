/**
 * @file oot_enhancement_folders_test.cpp
 * ROM-free, display-free lock for the #1753 enhancement-folder backport (SoH
 * b424e4d57, upstream PR 6689; af8cac9e6, upstream PR 6973). CTest label
 * "redship", row OoTEnhancementFolders in CMake/SingleExecutable.cmake,
 * dispatch "oot-enhancement-folders" in src/common/test_runner.cpp.
 *
 * WHAT IT CHECKS. The two upstream commits move 17 enhancement hook files
 * into upstream's Graphics/, Items/, QoL/, TimeSavers/ and Minigames/ folders
 * with no content change. Each of those files registers through file-static
 * RegisterShipInitFunc objects (soh/ShipInit.hpp), which record their
 * std::source_location under "*". The row reads those registration sites.
 *
 * THE LEGS.
 *   (d) Once: ShipInit's "*" list is not empty, so an empty map cannot pass.
 *   For each of the 17 files:
 *   (a) the sites ending in enhancements/<new path> number exactly the
 *       expected count (3 for Items/InjectItemCounts.cpp, 1 for the others);
 *   (b) no site ends in the file's old place (written below in lower case);
 *   (c) the sites whose basename is the file's basename number exactly the
 *       expected count, so a copy left behind (two compiled copies) fails.
 * Sites are compared after turning every backslash into '/' and lower-casing
 * ASCII letters, since MSVC may report either. A suffix matches only at a '/'
 * boundary; no directory above enhancements/ is required.
 *
 * STATE. The row only reads ShipInit's map. It writes no CVar, no global and
 * no save memory, runs no registrar, and needs no Context bring-up.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include "soh/ShipInit.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

#define EF_ASSERT(cond, ...)                                   \
    do {                                                       \
        if (!(cond)) {                                         \
            printf("[TEST] FAIL (oot-enhancement-folders): "); \
            printf(__VA_ARGS__);                               \
            printf(" (%s:%d)\n", __FILE__, __LINE__);          \
            return 1;                                          \
        }                                                      \
    } while (0)

struct EfFolderExpect {
    const char* newPath;   // under Enhancements/, as in the tree
    const char* oldPlace;  // lower case, the place before the move
    const char* oldPlace2; // lower case, a second earlier place, or nullptr
    int count;             // registrars under "*"
};

const EfFolderExpect kEfFolders[] = {
    { "Graphics/DisableHeatHaze.cpp", "enhancements/disableheathaze.cpp", nullptr, 1 },
    { "Graphics/DisableJabuWobble.cpp", "enhancements/disablejabuwobble.cpp", nullptr, 1 },
    { "Graphics/DisableSandstorm.cpp", "enhancements/disablesandstorm.cpp", nullptr, 1 },
    { "Graphics/RemoveSpinAttackDarkness.cpp", "enhancements/removespinattackdarkness.cpp", nullptr, 1 },
    { "Items/ArrowCycle.cpp", "enhancements/arrowcycle.cpp", nullptr, 1 },
    { "Items/AssignableTunicsAndBoots.cpp", "enhancements/assignabletunicsandboots.cpp", nullptr, 1 },
    { "Items/BlueFireArrows.cpp", "enhancements/bluefirearrows.cpp", nullptr, 1 },
    { "Items/InjectItemCounts.cpp", "enhancements/injectitemcounts.cpp", nullptr, 3 },
    { "Items/ItemUnequip.cpp", "enhancements/itemunequip.cpp", nullptr, 1 },
    { "Items/MaskSelect.cpp", "enhancements/maskselect.cpp", nullptr, 1 },
    { "Items/UnsheatheWithoutSlashing.cpp", "enhancements/unsheathewithoutslashing.cpp", nullptr, 1 },
    { "QoL/NoSkulltulaFreeze.cpp", "enhancements/noskulltulafreeze.cpp", nullptr, 1 },
    { "QoL/RebottleBlueFire.cpp", "enhancements/rebottlebluefire.cpp", nullptr, 1 },
    { "QoL/ReworkedTargeting.cpp", "enhancements/reworkedtargeting.cpp", nullptr, 1 },
    { "TimeSavers/timesaver_hook_handlers.cpp", "enhancements/timesaver_hook_handlers.cpp", nullptr, 1 },
    { "Minigames/SkipAmyPuzzle.cpp", "enhancements/skipamypuzzle.cpp", "enhancements/timesavers/skipamypuzzle.cpp", 1 },
    { "Minigames/DivingGameTimer.cpp", "enhancements/difficulty/divinggametimer.cpp", nullptr, 1 },
};

// Backslashes to '/', ASCII letters to lower case.
std::string EfNormalizePath(const char* text) {
    std::string out = (text != nullptr) ? text : "";
    for (size_t i = 0; i < out.size(); i++) {
        const char c = out[i];
        if (c == '\\') {
            out[i] = '/';
        } else if (c >= 'A' && c <= 'Z') {
            out[i] = static_cast<char>(c - 'A' + 'a');
        }
    }
    return out;
}

// True when @p path ends with @p suffix at a '/' boundary (or is exactly it).
bool EfPathEndsWith(const std::string& path, const std::string& suffix) {
    if (suffix.empty() || path.size() < suffix.size()) {
        return false;
    }
    if (path.compare(path.size() - suffix.size(), suffix.size(), suffix) != 0) {
        return false;
    }
    return path.size() == suffix.size() || path[path.size() - suffix.size() - 1] == '/';
}

std::string EfBaseNameOf(const std::string& path) {
    const size_t slash = path.rfind('/');
    return (slash == std::string::npos) ? path : path.substr(slash + 1);
}

int EfCountSuffix(const std::vector<std::string>& sites, const std::string& suffix) {
    int found = 0;
    for (const std::string& site : sites) {
        if (EfPathEndsWith(site, suffix)) {
            found++;
        }
    }
    return found;
}

int EfCountBaseName(const std::vector<std::string>& sites, const std::string& baseName) {
    int found = 0;
    for (const std::string& site : sites) {
        if (EfBaseNameOf(site) == baseName) {
            found++;
        }
    }
    return found;
}

} // namespace

extern "C" int OoT_EnhancementFolders_RunHeadless(void) {
    auto& all = ShipInit::GetAll();
    const auto star = all.find("*");
    EF_ASSERT(star != all.end() && !star->second.empty(), "ShipInit's \"*\" list is empty");

    std::vector<std::string> sites;
    sites.reserve(star->second.size());
    for (const ShipInitEntry& entry : star->second) {
        sites.push_back(EfNormalizePath(entry.registeredAt.file_name()));
    }

    for (const EfFolderExpect& want : kEfFolders) {
        const std::string newPath = EfNormalizePath(want.newPath);
        const std::string newSuffix = "enhancements/" + newPath;

        const int atNew = EfCountSuffix(sites, newSuffix);
        EF_ASSERT(atNew == want.count, "%s: %d registrar(s) under \"*\" registered from it, want %d", want.newPath,
                  atNew, want.count);

        const int atOld = EfCountSuffix(sites, want.oldPlace);
        EF_ASSERT(atOld == 0, "%s: %d registrar(s) still registered from its old place %s", want.newPath, atOld,
                  want.oldPlace);
        if (want.oldPlace2 != nullptr) {
            const int atOld2 = EfCountSuffix(sites, want.oldPlace2);
            EF_ASSERT(atOld2 == 0, "%s: %d registrar(s) still registered from its old place %s", want.newPath, atOld2,
                      want.oldPlace2);
        }

        const int byBase = EfCountBaseName(sites, EfBaseNameOf(newPath));
        EF_ASSERT(byBase == want.count, "%s: %d registrar(s) carry its basename anywhere, want %d", want.newPath,
                  byBase, want.count);
    }

    printf("[TEST] oot-enhancement-folders: PASS (%d files, %zu sites under \"*\")\n",
           static_cast<int>(sizeof(kEfFolders) / sizeof(kEfFolders[0])), sites.size());
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
