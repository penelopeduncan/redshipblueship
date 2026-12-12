/**
 * @file oot_warnings_tail_1746_test.cpp
 * Rando-tier lock for #1906 (tracker #1746, SoH 490e13616 / upstream PR 7051):
 *   WT1 (logic.cpp): RG_PROGRESSIVE_OCARINA counts in int32_t so undoing from an
 *       empty slot keeps ITEM_NONE rather than wrapping uint8_t to ITEM_OCARINA_TIME.
 *   WT2 (logic.cpp): RG_FIRE_ARROWS clears to ITEM_NONE with (uint16_t) cast.
 *   WT3 (debugconsole.cpp): source-text check only (the handler is file-static and
 *       its error path needs the GUI, so it is not called): StateSlotSelectHandler
 *       (set_slot) declares an int32_t slot and checks (slot < 0 || slot > 2)
 *       before SetCurrentSlot(slot).
 * CTest label "rando", row OoTWarningsTail1746 in CMake/SingleExecutable.cmake,
 * dispatch "oot-warnings-tail-1746" in src/common/test_runner.cpp.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include "soh/Enhancements/randomizer/randomizerTypes.h"
#include "soh/Enhancements/randomizer/SeedContext.h"
#include "soh/Enhancements/randomizer/logic.h"
#include "soh/Enhancements/randomizer/static_data.h"
#include "soh/OTRGlobals.h"

// At file scope, never inside an extern "C" block: z64.h includes C++ headers.
#include <z64.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>

namespace {

int sWt1746Failures = 0;

void Wt1746CheckU32(const char* leg, uint32_t got, uint32_t expected, const char* detail) {
    if (got != expected) {
        std::printf("[TEST] FAIL (oot-warnings-tail-1746): %s: %s (expected %u, got %u)\n", leg, detail, expected, got);
        ++sWt1746Failures;
        return;
    }
    std::printf("[TEST]   ok (%s): %s\n", leg, detail);
}

void Wt1746CheckBool(const char* leg, bool cond, const char* detail) {
    if (!cond) {
        std::printf("[TEST] FAIL (oot-warnings-tail-1746): %s: %s\n", leg, detail);
        ++sWt1746Failures;
        return;
    }
    std::printf("[TEST]   ok (%s): %s\n", leg, detail);
}

class Wt1746SaveGuard {
  public:
    Wt1746SaveGuard(const std::shared_ptr<Rando::Logic>& logic, SaveContext* savedSave)
        : mLogic(logic), mSavedSave(savedSave) {
    }

    ~Wt1746SaveGuard() {
        mLogic->SetSaveContext(mSavedSave);
    }

    Wt1746SaveGuard(const Wt1746SaveGuard&) = delete;
    Wt1746SaveGuard& operator=(const Wt1746SaveGuard&) = delete;

  private:
    std::shared_ptr<Rando::Logic> mLogic;
    SaveContext* mSavedSave;
};

std::unique_ptr<SaveContext> Wt1746MakeEmptyProbe() {
    auto probe = std::make_unique<SaveContext>();
    std::memset(probe.get(), 0, sizeof(SaveContext));
    std::memset(probe->inventory.items, ITEM_NONE, sizeof(probe->inventory.items));
    return probe;
}

bool Wt1746ReadNormalizedFile(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    std::string cleaned;
    cleaned.reserve(out.size());
    for (char ch : out) {
        if (ch != '\r') {
            cleaned.push_back(ch);
        }
    }
    out = std::move(cleaned);
    return true;
}

} // namespace

extern "C" int OoT_WarningsTail1746_RunHeadless(const char* sourceDir) {
    if (OTRGlobals::Instance == nullptr || OTRGlobals::Instance->gRandoContext == nullptr ||
        OTRGlobals::Instance->gRandomizer == nullptr) {
        std::printf("[TEST] FAIL (oot-warnings-tail-1746): missing OTRGlobals randomizer context\n");
        return 1;
    }

    std::shared_ptr<Rando::Logic> logic = OTRGlobals::Instance->gRandoContext->GetLogic();
    if (logic == nullptr) {
        std::printf("[TEST] FAIL (oot-warnings-tail-1746): OTRGlobals gRandoContext->GetLogic() returned null\n");
        return 1;
    }

    sWt1746Failures = 0;

    // WT1: Progressive Ocarina count uses int32_t (no uint8_t wrap on undo from empty).
    {
        auto probe = Wt1746MakeEmptyProbe();
        Wt1746SaveGuard guard(logic, logic->GetSaveContext());
        logic->SetSaveContext(probe.get());

        Rando::Item& ocarina = Rando::StaticData::RetrieveItem(RG_PROGRESSIVE_OCARINA);

        logic->ApplyItemEffect(ocarina, false);
        Wt1746CheckU32("WT1a", logic->CurrentInventory(ITEM_OCARINA_FAIRY), static_cast<uint32_t>(ITEM_NONE),
                       "undoing progressive ocarina from empty slot keeps ITEM_NONE");

        std::memset(probe->inventory.items, ITEM_NONE, sizeof(probe->inventory.items));
        logic->ApplyItemEffect(ocarina, true);
        Wt1746CheckU32("WT1b", logic->CurrentInventory(ITEM_OCARINA_FAIRY), static_cast<uint32_t>(ITEM_OCARINA_FAIRY),
                       "first grant gives ITEM_OCARINA_FAIRY");
        logic->ApplyItemEffect(ocarina, true);
        Wt1746CheckU32("WT1b", logic->CurrentInventory(ITEM_OCARINA_FAIRY), static_cast<uint32_t>(ITEM_OCARINA_TIME),
                       "second grant upgrades to ITEM_OCARINA_TIME");
        logic->ApplyItemEffect(ocarina, true);
        Wt1746CheckU32("WT1b", logic->CurrentInventory(ITEM_OCARINA_FAIRY), static_cast<uint32_t>(ITEM_OCARINA_TIME),
                       "third grant clamps at ITEM_OCARINA_TIME");
        logic->ApplyItemEffect(ocarina, false);
        Wt1746CheckU32("WT1b", logic->CurrentInventory(ITEM_OCARINA_FAIRY), static_cast<uint32_t>(ITEM_OCARINA_FAIRY),
                       "first undo downgrades to ITEM_OCARINA_FAIRY");
        logic->ApplyItemEffect(ocarina, false);
        Wt1746CheckU32("WT1b", logic->CurrentInventory(ITEM_OCARINA_FAIRY), static_cast<uint32_t>(ITEM_NONE),
                       "second undo clears to ITEM_NONE");
    }

    // WT2: Fire Arrows apply/clear with (uint16_t)ITEM_NONE cast preserves inventory state.
    {
        auto probe = Wt1746MakeEmptyProbe();
        Wt1746SaveGuard guard(logic, logic->GetSaveContext());
        logic->SetSaveContext(probe.get());

        Rando::Item& fireArrows = Rando::StaticData::RetrieveItem(RG_FIRE_ARROWS);
        logic->ApplyItemEffect(fireArrows, true);
        Wt1746CheckU32("WT2", logic->CurrentInventory(ITEM_ARROW_FIRE), static_cast<uint32_t>(ITEM_ARROW_FIRE),
                       "granting RG_FIRE_ARROWS sets ITEM_ARROW_FIRE");
        logic->ApplyItemEffect(fireArrows, false);
        Wt1746CheckU32("WT2", logic->CurrentInventory(ITEM_ARROW_FIRE), static_cast<uint32_t>(ITEM_NONE),
                       "removing RG_FIRE_ARROWS sets ITEM_NONE");
    }

    // WT3: source text of the debugconsole.cpp set_slot handler declares int32_t and checks 0..2 bounds.
    {
        if (sourceDir == nullptr || sourceDir[0] == '\0') {
            Wt1746CheckBool("WT3", false, "sourceDir is empty");
        } else {
            const std::string path = std::string(sourceDir) + "/games/oot/soh/Enhancements/debugconsole.cpp";
            std::string text;
            if (!Wt1746ReadNormalizedFile(path, text)) {
                Wt1746CheckBool("WT3", false, "failed to read games/oot/soh/Enhancements/debugconsole.cpp");
            } else {
                const size_t start = text.find("static bool StateSlotSelectHandler(");
                Wt1746CheckBool("WT3", start != std::string::npos, "StateSlotSelectHandler not found");
                if (start != std::string::npos) {
                    const size_t end = text.find("\n}\n", start);
                    Wt1746CheckBool("WT3", end != std::string::npos, "StateSlotSelectHandler closing brace not found");
                    if (end != std::string::npos) {
                        const std::string body = text.substr(start, end - start + 2);
                        Wt1746CheckBool("WT3", body.find("\n    int32_t slot;\n") != std::string::npos,
                                        "missing int32_t slot declaration");
                        Wt1746CheckBool("WT3", body.find("if (slot < 0 || slot > 2) {") != std::string::npos,
                                        "missing 0..2 range check");
                        Wt1746CheckBool("WT3", body.find("Slot must be between 0 and 2") != std::string::npos,
                                        "missing slot range refusal message");
                        Wt1746CheckBool("WT3", body.find("SetCurrentSlot(slot);") != std::string::npos,
                                        "missing SetCurrentSlot(slot) call");
                        Wt1746CheckBool("WT3", body.find("uint8_t slot;") == std::string::npos,
                                        "legacy uint8_t slot declaration still present");
                    }
                }
            }
        }
    }

    std::printf("[TEST] oot-warnings-tail-1746: %s (%d failure(s))\n", sWt1746Failures == 0 ? "PASS" : "FAIL",
                sWt1746Failures);
    return sWt1746Failures == 0 ? 0 : 1;
}

#endif // RSBS_SINGLE_EXECUTABLE
