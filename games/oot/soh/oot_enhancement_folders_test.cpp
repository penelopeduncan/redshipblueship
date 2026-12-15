/**
 * @file oot_enhancement_folders_test.cpp
 * ROM-free, display-free lock for the #1753 enhancement-folder backport (SoH
 * b424e4d57, upstream PR 6689; af8cac9e6, upstream PR 6973). CTest label
 * "redship", row OoTEnhancementFolders in CMake/SingleExecutable.cmake,
 * dispatch "oot-enhancement-folders" in src/common/test_runner.cpp.
 *
 * WHAT IT CHECKS. The two upstream commits move 17 enhancement hook files
 * into upstream's Graphics/, Items/, QoL/, TimeSavers/ and Minigames/ folders
 * with no content change. The row checks where each file is in the source tree,
 * and that the build registers it through its file-static RegisterShipInitFunc
 * objects (soh/ShipInit.hpp), which record their std::source_location under
 * "*".
 *
 * THE LEGS.
 *   (d) Once: ShipInit's "*" list is not empty, so an empty map cannot pass.
 *   For each of the 17 files:
 *   (a) the source tree has the file at its new place;
 *   (b) the source tree has no file at its old place (two for
 *       SkipAmyPuzzle.cpp);
 *   (c) the sites whose basename is the file's basename number exactly the
 *       expected count (3 for Items/InjectItemCounts.cpp, 1 for the others),
 *       so a registrar that is gone or a second compiled copy fails.
 *
 * WHY THE FOLDER COMES FROM THE SOURCE TREE. A compiler cache may serve a moved
 * file's object from its old place: sccache with MSVC does, since a pure rename
 * leaves the preprocessed text unchanged, and the registration site then still
 * names the old folder. Only the basename of a site is reliable. Basenames are
 * compared after turning every backslash into '/' and lower-casing ASCII
 * letters.
 *
 * STATE. The row reads ShipInit's map and opens source files for reading. It
 * writes no CVar, no global and no save memory, runs no registrar, and needs no
 * Context bring-up.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include "soh/ShipInit.hpp"

#include <cstdio>
#include <fstream>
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
    const char* newDir; // under soh/Enhancements/, with a trailing '/'
    const char* file;
    const char* oldDir;  // the folder before the move; "" is soh/Enhancements/ itself
    const char* oldDir2; // a second earlier folder, or nullptr
    int count;           // registrars under "*"
};

const EfFolderExpect kEfFolders[] = {
    { "Graphics/", "DisableHeatHaze.cpp", "", nullptr, 1 },
    { "Graphics/", "DisableJabuWobble.cpp", "", nullptr, 1 },
    { "Graphics/", "DisableSandstorm.cpp", "", nullptr, 1 },
    { "Graphics/", "RemoveSpinAttackDarkness.cpp", "", nullptr, 1 },
    { "Items/", "ArrowCycle.cpp", "", nullptr, 1 },
    { "Items/", "AssignableTunicsAndBoots.cpp", "", nullptr, 1 },
    { "Items/", "BlueFireArrows.cpp", "", nullptr, 1 },
    { "Items/", "InjectItemCounts.cpp", "", nullptr, 3 },
    { "Items/", "ItemUnequip.cpp", "", nullptr, 1 },
    { "Items/", "MaskSelect.cpp", "", nullptr, 1 },
    { "Items/", "UnsheatheWithoutSlashing.cpp", "", nullptr, 1 },
    { "QoL/", "NoSkulltulaFreeze.cpp", "", nullptr, 1 },
    { "QoL/", "RebottleBlueFire.cpp", "", nullptr, 1 },
    { "QoL/", "ReworkedTargeting.cpp", "", nullptr, 1 },
    { "TimeSavers/", "timesaver_hook_handlers.cpp", "", nullptr, 1 },
    { "Minigames/", "SkipAmyPuzzle.cpp", "", "TimeSavers/", 1 },
    { "Minigames/", "DivingGameTimer.cpp", "Difficulty/", nullptr, 1 },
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

// True when the source tree holds soh/Enhancements/<dir><file>.
bool EfSourceHas(const char* sourceDir, const char* dir, const char* file) {
    const std::ifstream in(std::string(sourceDir) + "/games/oot/soh/Enhancements/" + dir + file, std::ios::binary);
    return in.good();
}

std::string EfBaseNameOf(const std::string& path) {
    const size_t slash = path.rfind('/');
    return (slash == std::string::npos) ? path : path.substr(slash + 1);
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

extern "C" int OoT_EnhancementFolders_RunHeadless(const char* sourceDir) {
    EF_ASSERT(sourceDir != nullptr && sourceDir[0] != '\0', "no source directory");
    auto& all = ShipInit::GetAll();
    const auto star = all.find("*");
    EF_ASSERT(star != all.end() && !star->second.empty(), "ShipInit's \"*\" list is empty");

    std::vector<std::string> sites;
    sites.reserve(star->second.size());
    for (const ShipInitEntry& entry : star->second) {
        sites.push_back(EfNormalizePath(entry.registeredAt.file_name()));
    }

    for (const EfFolderExpect& want : kEfFolders) {
        EF_ASSERT(EfSourceHas(sourceDir, want.newDir, want.file), "%s is not in soh/Enhancements/%s", want.file,
                  want.newDir);
        EF_ASSERT(!EfSourceHas(sourceDir, want.oldDir, want.file), "%s is still in its old place, soh/Enhancements/%s",
                  want.file, want.oldDir);
        EF_ASSERT(want.oldDir2 == nullptr || !EfSourceHas(sourceDir, want.oldDir2, want.file),
                  "%s is still in its old place, soh/Enhancements/%s", want.file, want.oldDir2);

        const int byBase = EfCountBaseName(sites, EfNormalizePath(want.file));
        EF_ASSERT(byBase == want.count, "%s: %d registrar(s) under \"*\" carry its basename, want %d", want.file,
                  byBase, want.count);
    }

    printf("[TEST] oot-enhancement-folders: PASS (%d files, %zu sites under \"*\")\n",
           static_cast<int>(sizeof(kEfFolders) / sizeof(kEfFolders[0])), sites.size());
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
