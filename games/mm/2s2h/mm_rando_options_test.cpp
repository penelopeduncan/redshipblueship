/**
 * ROM-free locks for MM's randomizer option surface (#497 step 4, #499).
 * CTest label "redship" (display-free); rows `mm-rando-options` and
 * `mm-paired-profile` in src/common/test_runner.cpp.
 *
 * Lives MM-side because it is the ONE place where both tables are in scope:
 * `Rando::StaticData::Options` (MM's, needing MM's headers) and the flat
 * descriptor table the combo pane consumes (`src/common/combo_mm_options_view.h`).
 * Asserting they agree from src/common would require common code to acquire an
 * MM header, which is exactly what the seam exists to avoid.
 *
 * ============================================================================
 * mm-rando-options — the table lock
 * ============================================================================
 *
 * Drives the REAL registrar, not a copy, and asserts:
 *
 *  (a) every `RandoOptionId < RO_MAX` has a `StaticData::Options` row. RED
 *      before this arc: RO_ACCESS_MAJORA_REMAINS was declared and never given
 *      one (47 ids, 46 rows), so the snapshot loop skipped its
 *      RANDO_SAVE_OPTIONS slot and every iteration over the id space was
 *      silently partial.
 *  (b) every id also has a DESCRIPTOR row, and the descriptor's `cvar`,
 *      `name` and `defaultValue` are the StaticData row's own. This is the
 *      lock that matters: a pane bound to a key MM does not read is a control
 *      that flips a CVar and changes nothing — ADR 0004 §5's vacuous gate, in
 *      the form hardest to notice, because the widget works.
 *  (c) the emitted set covers the table EXACTLY — no duplicate ids, no rows
 *      for ids outside the table, count equal on both sides.
 *  (d) capability-gating honesty, both directions: a PARTIAL/DORMANT row must
 *      carry a non-empty reason, and a LIVE/GENERATION_ONLY row must carry an
 *      empty one. A dormant row with no reason reads as a broken port; a live
 *      row with a reason reads as broken and is not.
 *  (e) widget well-formedness: combo rows have >= 2 value labels and a default
 *      inside them, slider/time rows have min < max and a default inside them.
 *      A combo whose default sits outside its label array indexes out of
 *      bounds in the pane's preview.
 *  (f) the value accessors round-trip through the real CVar store, and clamp:
 *      an out-of-range write must not reach RANDO_SAVE_OPTIONS, which is
 *      indexed by generation code.
 *  (g) no gated row blames a hook type that dispatches (#669). This is the
 *      anti-staleness lock, and it exists because the defect recurred: a
 *      reason names a hook as its blocker, the hook later gains an MM dispatch
 *      point, and the row stays disabled for months citing a cause that is
 *      gone. kReasonActorInitDrop did it once (#438's remainder) and
 *      kReasonOpenText did it again to thirteen rows (#669). The dispatched set
 *      is not transcribed here — each entry takes the address of the
 *      MM_GameHooks_Execute* bridge that dispatches it, so the linker proves
 *      the claim on every build and the list cannot rot the way the reasons
 *      did. Check (d) already said a gated row must explain itself; (g) says
 *      the explanation must be true.
 *  (h) every option sits in SoH's randomizer vocabulary (#1101, option C):
 *      the group taxonomy is SoH's Randomizer headers, in SoH's order (Logic,
 *      Win Condition, Area Access, Shuffle Items, Shuffle Shops & Merchants,
 *      Additional Items, Traps, Hints, Starting Items), and each id is under
 *      the header its OoT twin uses. Spelled here by NAME, independently of
 *      the enum, so a regrouping that renames or drops a header turns red.
 *
 * ============================================================================
 * mm-paired-profile — the profile lock (#499 Tier 1; #498/#564 phase 2)
 * ============================================================================
 *
 * Drives the REAL `Rando::Foreign::ResolvePairedProfile()` — the same function
 * OnFileCreate calls, not a re-derivation — over a zeroed MM SaveContext, with
 * no fill and no display. It asserts the profile, the paired MM Logic
 * derived from [Both Games] Logic (#1367: Glitchless under a proving rung, No
 * Logic under No Logic, whatever MM's own key holds, while a world created
 * before keeps its own), and the FREEZE semantics the #564 ruling made
 * mandatory:
 *
 *  - an unstamped (legacy) pair freezes its profile at resolution;
 *  - a stamped pair REFUSES a divergent resolution (throws, never overwrites
 *    the stamp — reverting the compare turns the refusal assertions red);
 *  - the creation-side computation (MM_Rando_ComputeProfileStamp, what OoT's
 *    Playthrough_Init stamps) and the arrival-side resolution agree bit-exact
 *    under identical inputs — the two sites cannot drift;
 *  - the identity term is WIDER than the option table (#564 V4): a
 *    gRando.ExcludedChecks edit moves the digest even though no option value
 *    changed. Under the pre-widening digest that assertion is red.
 *
 * THE TRAP THIS DESIGN AVOIDS, stated because the obvious test is vacuous: an
 * assertion of the form "set a CVar, generate, observe it in the save" passes
 * TODAY — that path has always worked — and proves nothing about the profile
 * being chosen rather than defaulted. What is asserted instead is behavior
 * that was not true before: the rung decides MM's Logic, divergence refuses,
 * and every generation input moves the digest.
 */

#ifdef RSBS_SINGLE_EXECUTABLE

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include <libultraship/bridge/consolevariablebridge.h>

#include "Rando/Rando.h"
#include "Rando/Types.h"
#include "Rando/Foreign.h"
#include "Rando/StaticData/StaticData.h"

// src/common — outside any extern "C" block; these headers manage their own
// linkage (matching Foreign.cpp).
#include "combo_mm_options_view.h"
#include "combo_settings_view.h" // COMBO_SETTING_LOGIC: [Both Games] Logic (#1367)
#include "cvar_shared_keys.h"    // #1587 stage A: the Shared Sun's Song / Saria's Song rule keys
#include "foreign_items.h"
#include "shared_items.h" // ComboItemClassRow, RSBS_FILL_ARM_CLOCKS* (#1437)

extern "C" {
#include "variables.h"
// Foreign.cpp (#1367): the stamp a world created before [Both Games] Logic carried.
uint32_t MM_Rando_ComputeLegacyProfileStampForTest(void);
// ComboLogicEngineSingleExe.cpp (#1437): MM's classifier, for the clock rows' arming.
int MM_ComboLogic_ClassifyItem(uint16_t id, ComboItemClassRow* out);
// SPIDER_HOUSE_TOKENS_REQUIRED — the vanilla token requirement the derived
// correction falls back to.
#include "overlays/actors/ovl_En_Sth/z_en_sth.h"
}

namespace {

// ---------------------------------------------------------------------------
// THE DISPATCHED HOOK TYPES (#669) — the set a reason string may not name.
//
// Every stale reason this table has ever carried failed the same way: it named
// a hook type as the blocker, someone later gave that hook type an MM dispatch
// point, and the reason went on telling the player a lie no test could see.
// That happened to kReasonActorInitDrop (#438's remainder) and then to
// kReasonOpenText and the whole PARTIAL batch around it (#669). Two rounds of
// the same defect is a missing lock, not bad luck.
//
// So: a PARTIAL/DORMANT row may not name a hook type that dispatches. The set
// below is not a hand-copied list of names — each row takes the ADDRESS of the
// MM_GameHooks_Execute* bridge that dispatches that hook type, so the claim
// "this hook type has an MM dispatch point" is checked by the LINKER on every
// build. Delete a bridge and this TU stops linking; rename one and it stops
// compiling. Neither can drift quietly, which is the whole point.
//
// The bridges are declared in 2s2h/GameInteractor/GameInteractor.h (force-
// included into every MM C++ TU) and games/mm/include/mm_game_hooks.h. A
// handful of dispatched hook types reach S2H::GameHooks through differently
// spelled entry points that no header this TU sees declares (the MM-only
// names, and the ones fixed in place rather than bridged); they are listed
// after the macro with a null bridge, since the lock still has to reject a
// reason naming them. Derived from the dispatch points in
// games/mm/2s2h/GameExports_SingleExe.cpp, which is the same source of truth
// the mm-hook-dispatch row drives.
// ---------------------------------------------------------------------------
#define MM_BRIDGED_HOOK_TYPES(X)                                    \
    X(AfterCameraUpdate, AfterCameraUpdate)                         \
    X(AfterEndOfCycleSave, AfterEndOfCycleSave)                     \
    X(AfterInterfaceClockDraw, AfterInterfaceClockDraw)             \
    X(AfterKaleidoDrawPage, AfterKaleidoDrawPage)                   \
    X(BeforeEndOfCycleSave, BeforeEndOfCycleSave)                   \
    X(BeforeInterfaceClockDraw, BeforeInterfaceClockDraw)           \
    X(BeforeKaleidoDrawPage, BeforeKaleidoDrawPage)                 \
    X(OnActorDestroy, OnActorDestroy)                               \
    X(OnActorDraw, OnActorDraw)                                     \
    X(OnActorInit, OnActorInit)                                     \
    X(OnActorKill, OnActorKill)                                     \
    X(OnBossDefeated, OnBossDefeated)                               \
    X(OnBottleContentsUpdate, OnBottleContentsUpdate)               \
    X(OnCameraChangeModeFlags, OnCameraChangeModeFlags)             \
    X(OnCameraChangeSettingsFlags, OnCameraChangeSettingsFlags)     \
    X(OnConsoleLogoUpdate, OnConsoleLogoUpdate)                     \
    X(OnFileSelectSaveLoad, OnFileSelectSaveLoad)                   \
    X(OnGameCompletion, OnGameCompletion)                           \
    X(OnGameStateMainFinish, OnGameStateMainFinish)                 \
    X(OnGameStateMainStart, OnGameStateMainStart)                   \
    X(OnInterfaceDrawStart, OnInterfaceDrawStart)                   \
    X(OnItemGive, OnItemGive)                                       \
    X(OnKaleidoUpdate, OnKaleidoUpdate)                             \
    X(OnOpenText, OnOpenText)                                       \
    X(OnPlayDestroy, OnPlayDestroy)                                 \
    X(OnPlayDrawWorldEnd, OnPlayDrawWorldEnd)                       \
    X(OnPlayerPostLimbDraw, OnPlayerPostLimbDraw)                   \
    X(OnSeqPlayerInit, OnSeqPlayerInit)                             \
    X(ShouldActorDraw, ShouldActorDraw)                             \
    X(ShouldActorInit, ShouldActorInit)                             \
    X(ShouldActorUpdate, ShouldActorUpdate)                         \
    X(ShouldItemGive, ShouldItemGive)                               \
    /* The one whose bridge is not spelled after its hook type. */  \
    X(ShouldVanillaBehavior, VBShould)

struct DispatchedHook {
    const char* name;
    /** The bridge that dispatches it, or NULL when this TU has no declaration. */
    const void* bridge;
};

const DispatchedHook kDispatchedHooks[] = {
#define MM_DISPATCHED_HOOK_ROW(hookType, bridge) \
    { #hookType, reinterpret_cast<const void*>(&MM_GameHooks_Execute##bridge) },
    MM_BRIDGED_HOOK_TYPES(MM_DISPATCHED_HOOK_ROW)
#undef MM_DISPATCHED_HOOK_ROW
    // Dispatched, but not through a bridge declared where this TU can see it.
    // AfterRoomSceneCommands / OnRoomInit were fixed in place (their MM-side
    // definitions walked the wrong registry, #438); the rest are MM-only names
    // defined directly in GameExports_SingleExe.cpp.
    { "AfterRoomSceneCommands", NULL },
    { "BeforeMoonCrashSaveReset", NULL },
    { "OnActorUpdate", NULL },
    { "OnFlagSet", NULL },
    { "OnGameStateDrawFinish", NULL },
    { "OnGameStateUpdate", NULL },
    { "OnPassPlayerInputs", NULL },
    { "OnRoomInit", NULL },
    { "OnSaveInit", NULL },
    { "OnSaveLoad", NULL },
    { "OnSceneFlagSet", NULL },
    { "OnSceneInit", NULL },
};

int Fail(int code, const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    fprintf(stderr, "[MM-RANDO-OPTIONS] FAIL(%d): ", code);
    vfprintf(stderr, fmt, args);
    fprintf(stderr, "\n");
    va_end(args);
    return code;
}

/** Clear every option CVar so a run starts from "nobody has chosen anything". */
void ClearAllOptionCVars() {
    for (auto& [randoOptionId, row] : Rando::StaticData::Options) {
        (void)randoOptionId;
        CVarClear(row.cvar);
    }
}

} // namespace

extern "C" int MM_RandoOptions_RunHeadless(void) {
    printf("[TEST] mm-rando-options: MM's 47 rando options have rows, labels, honest gating, and CVar-bound "
           "widgets (#497 step 4, #499 step 5)\n");

    // Drive the real registrar. Combo_MMOptionsPages_Init also calls this;
    // calling it directly is what keeps this test a lock on the TABLE rather
    // than on the window.
    MM_RandoOptionsUi_Register();

    // ---- (a) every id has a StaticData row --------------------------------
    // This is the 47-vs-46 skew. It must be checked over the ENUM, not over the
    // map: iterating the map can only ever find rows that exist.
    for (int id = 0; id < RO_MAX; id++) {
        if (Rando::StaticData::Options.find((RandoOptionId)id) == Rando::StaticData::Options.end()) {
            return Fail(23, "RandoOptionId %d has no Rando::StaticData::Options row (the 47-vs-46 skew)", id);
        }
    }
    if ((int)Rando::StaticData::Options.size() != RO_MAX) {
        return Fail(24, "Options table holds %d rows for %d ids", (int)Rando::StaticData::Options.size(), (int)RO_MAX);
    }

    // ---- the dispatched-hook table is real, not a wish list (#669) --------
    // Reading the addresses is what makes the linker resolve every bridge in
    // MM_BRIDGED_HOOK_TYPES; without a runtime use the table could be folded
    // away and the "the linker proves it" claim in check (g) would be empty.
    for (const DispatchedHook& hook : kDispatchedHooks) {
        if (hook.name == NULL || hook.name[0] == '\0') {
            return Fail(74, "the dispatched-hook table has an unnamed entry");
        }
    }

    // ---- (b)(c) descriptor coverage, exactness, and binding ---------------
    // Every RO_* option, plus the combo's own MM rows (#1069's Moon Crash
    // Behavior, #1175's Keep Items on Cycle Reset), which no RandoStaticOption
    // row backs.
    const int kComboOwnRows = 2;
    const int descCount = Combo_MMOptionCount();
    if (descCount != RO_MAX + kComboOwnRows) {
        return Fail(25, "descriptor table holds %d rows for %d option ids and %d combo rows — the pane would "
                        "silently omit options",
                    descCount, (int)RO_MAX, kComboOwnRows);
    }

    bool seen[RO_MAX] = { false };
    int moonCrashAt = -1;
    int keepItemsAt = -1;
    for (int i = 0; i < descCount; i++) {
        const ComboMMOptionDesc* desc = Combo_MMOptionAt(i);
        if (desc == NULL) {
            return Fail(26, "descriptor index %d is NULL below the reported count", i);
        }
        if (desc->id == (uint16_t)RSBS_MM_OPTION_ID_MOON_CRASH) {
            // #1069: OoTMM's moonCrash, the combo's own row. No StaticData row to
            // compare with, so its binding is checked against the one spelling.
            if (desc->cvar == NULL || strcmp(desc->cvar, RSBS_CVAR_MM_MOON_CRASH) != 0 ||
                desc->defaultValue != RSBS_MM_MOON_CRASH_CYCLE || desc->widget != (uint8_t)COMBO_MM_WIDGET_COMBO ||
                desc->valueCount != 2 || desc->valueLabels == NULL || desc->label == NULL || desc->tooltip == NULL ||
                desc->liveness != (uint8_t)COMBO_MM_LIVENESS_LIVE || desc->disabledReason == NULL ||
                desc->disabledReason[0] != '\0') {
                return Fail(77,
                            "the Moon Crash Behavior row does not bind %s, default New Cycle (#1671), two values, live",
                            RSBS_CVAR_MM_MOON_CRASH);
            }
            moonCrashAt = i;
            continue;
        }
        if (desc->id == (uint16_t)RSBS_MM_OPTION_ID_KEEP_ITEMS_RESET) {
            // #1175: OoTMM's keepItemsReset ("Keep Items on Cycle Reset", a
            // boolean, default off), the combo's own row, drawn right after Moon
            // Crash Behavior in its group. Checked against the one spelling.
            if (desc->cvar == NULL || strcmp(desc->cvar, RSBS_CVAR_MM_KEEP_ITEMS_RESET) != 0 ||
                desc->defaultValue != 0 || desc->widget != (uint8_t)COMBO_MM_WIDGET_CHECKBOX || desc->label == NULL ||
                strcmp(desc->label, "Keep Items on Cycle Reset") != 0 || desc->tooltip == NULL ||
                desc->tooltip[0] == '\0' || desc->liveness != (uint8_t)COMBO_MM_LIVENESS_LIVE ||
                desc->disabledReason == NULL || desc->disabledReason[0] != '\0') {
                return Fail(79, "the Keep Items on Cycle Reset row does not bind %s, a checkbox, default off, live",
                            RSBS_CVAR_MM_KEEP_ITEMS_RESET);
            }
            keepItemsAt = i;
            continue;
        }
        if (desc->id >= (uint16_t)RO_MAX) {
            return Fail(27, "descriptor %d carries id %u, outside the option id space", i, (unsigned)desc->id);
        }
        if (seen[desc->id]) {
            return Fail(28, "descriptor id %u appears twice — the pane would draw two widgets on one CVar",
                        (unsigned)desc->id);
        }
        seen[desc->id] = true;

        const auto& row = Rando::StaticData::Options.at((RandoOptionId)desc->id);
        if (desc->cvar == NULL || strcmp(desc->cvar, row.cvar) != 0) {
            return Fail(29, "descriptor for %s binds cvar '%s', but MM reads '%s'", row.name,
                        desc->cvar ? desc->cvar : "(null)", row.cvar);
        }
        if (desc->name == NULL || strcmp(desc->name, row.name) != 0) {
            return Fail(30, "descriptor for %s carries name '%s'", row.name, desc->name ? desc->name : "(null)");
        }
        if (desc->defaultValue != (int32_t)row.defaultValue) {
            return Fail(31, "descriptor for %s carries default %d, StaticData says %u", row.name,
                        (int)desc->defaultValue, (unsigned)row.defaultValue);
        }
        if (desc->label == NULL || desc->label[0] == '\0') {
            return Fail(32, "descriptor for %s has no human label", row.name);
        }
        if (desc->tooltip == NULL) {
            return Fail(33, "descriptor for %s has a NULL tooltip (ImGui would be handed an invalid pointer)",
                        row.name);
        }
        if (desc->group >= (uint8_t)COMBO_MM_GROUP_COUNT) {
            return Fail(34, "descriptor for %s is in group %u, outside the taxonomy", row.name,
                        (unsigned)desc->group);
        }

        // ---- (d) capability-gating honesty, BOTH directions ---------------
        const bool blocked =
            desc->liveness == COMBO_MM_LIVENESS_PARTIAL || desc->liveness == COMBO_MM_LIVENESS_DORMANT;
        if (desc->disabledReason == NULL) {
            return Fail(35, "descriptor for %s has a NULL reason string", row.name);
        }
        if (blocked && desc->disabledReason[0] == '\0') {
            return Fail(36, "%s is gated (liveness %u) but carries no reason — the row would read as broken",
                        row.name, (unsigned)desc->liveness);
        }
        if (!blocked && desc->disabledReason[0] != '\0') {
            return Fail(37, "%s is live but carries a disabled reason ('%s')", row.name, desc->disabledReason);
        }

        // ---- (g) a reason may not blame a hook that dispatches (#669) ------
        // The staleness lock. Twice now a reason has outlived its blocker by
        // naming a hook type that later gained an MM dispatch point, and both
        // times the row stayed disabled for months after the thing it blamed
        // was fixed. A reason naming a live hook is not a small inaccuracy: it
        // is the pane telling the player an option is unavailable for a cause
        // that no longer exists, and there is no way to notice by reading it.
        //
        // Counterfactual: restore kReasonOpenText ("...MM OnOpenText dispatch
        // not placed") on any gated row and this goes red on the name.
        if (blocked) {
            for (const DispatchedHook& hook : kDispatchedHooks) {
                if (strstr(desc->disabledReason, hook.name) != NULL) {
                    return Fail(72,
                                "%s is gated with a reason naming '%s', but that hook type HAS an MM dispatch "
                                "point — the row is stale, not blocked (reason: '%s')",
                                row.name, hook.name, desc->disabledReason);
                }
            }
            // #438 is the dispatch-coverage tracker, and it is complete: every
            // hook type MM registers on now has a dispatch point. So a reason
            // citing it is stale by construction, whatever else it says —
            // which catches the paraphrase the name check above would miss
            // ("needs the MM hook dispatch from #438").
            if (strstr(desc->disabledReason, "#438") != NULL) {
                return Fail(73,
                            "%s is gated with a reason citing #438 ('%s'), but #438's dispatch surface is "
                            "complete — name the real blocker instead of the tracker",
                            row.name, desc->disabledReason);
            }
        }

        // ---- (e) widget well-formedness ------------------------------------
        switch ((ComboMMOptionWidget)desc->widget) {
            case COMBO_MM_WIDGET_CHECKBOX:
                if (desc->defaultValue < 0 || desc->defaultValue > 1) {
                    return Fail(38, "%s is a checkbox with default %d", row.name, (int)desc->defaultValue);
                }
                break;
            case COMBO_MM_WIDGET_COMBO:
                if (desc->valueLabels == NULL || desc->valueCount < 2) {
                    return Fail(39, "%s is a combo with %u value labels", row.name, (unsigned)desc->valueCount);
                }
                if (desc->defaultValue < 0 || desc->defaultValue >= (int32_t)desc->valueCount) {
                    return Fail(40, "%s defaults to %d, outside its %u value labels — the pane would index out "
                                    "of bounds drawing the preview",
                                row.name, (int)desc->defaultValue, (unsigned)desc->valueCount);
                }
                for (int v = 0; v < (int)desc->valueCount; v++) {
                    if (desc->valueLabels[v] == NULL || desc->valueLabels[v][0] == '\0') {
                        return Fail(41, "%s value label %d is empty", row.name, v);
                    }
                }
                break;
            case COMBO_MM_WIDGET_SLIDER:
            case COMBO_MM_WIDGET_TIME:
                if (desc->minValue >= desc->maxValue) {
                    return Fail(42, "%s is a slider with range [%d, %d]", row.name, (int)desc->minValue,
                                (int)desc->maxValue);
                }
                if (desc->defaultValue < desc->minValue || desc->defaultValue > desc->maxValue) {
                    return Fail(43, "%s defaults to %d, outside its range [%d, %d]", row.name,
                                (int)desc->defaultValue, (int)desc->minValue, (int)desc->maxValue);
                }
                break;
            default:
                return Fail(44, "%s carries widget kind %u", row.name, (unsigned)desc->widget);
        }
    }
    // #1175: Keep Items on Cycle Reset is the row after Moon Crash Behavior, in
    // the same group (the page draws a group's rows in table order).
    if (keepItemsAt < 0 || moonCrashAt < 0 || keepItemsAt != moonCrashAt + 1 ||
        Combo_MMOptionAt(keepItemsAt)->group != Combo_MMOptionAt(moonCrashAt)->group) {
        return Fail(80, "Keep Items on Cycle Reset is not the row after Moon Crash Behavior in its group (at %d, %d)",
                    keepItemsAt, moonCrashAt);
    }
    for (int id = 0; id < RO_MAX; id++) {
        if (!seen[id]) {
            return Fail(45, "option id %d (%s) has no descriptor row — the pane cannot show it", id,
                        Rando::StaticData::Options.at((RandoOptionId)id).name);
        }
    }

    // ---- the RO_ACCESS_MAJORA_REMAINS retirement (ADR 0010 answer O1) -----
    // Operator-accepted 2026-07-31: the dead row is RETIRED — it never gains a
    // consumer and never becomes a working control — while the always-zero
    // StaticData row stays as a save-format tombstone and the pane keeps
    // drawing it disabled-with-reason. Pinned here so "implementing" it one
    // day is a deliberate act against a red test naming the ruling, never an
    // accidental finish of what looked like a TODO. Counterfactual: flip the
    // descriptor's liveness to LIVE (or drop the retirement wording from its
    // reason) and this goes red.
    {
        const ComboMMOptionDesc* retired = Combo_MMOptionById((uint16_t)RO_ACCESS_MAJORA_REMAINS);
        if (retired == NULL) {
            return Fail(69, "RO_ACCESS_MAJORA_REMAINS has no descriptor");
        }
        if (retired->liveness != COMBO_MM_LIVENESS_DORMANT) {
            return Fail(70, "RO_ACCESS_MAJORA_REMAINS is liveness %u — the operator retired this row (ADR 0010 "
                            "answer O1); it must stay a dormant tombstone, never a working control",
                        (unsigned)retired->liveness);
        }
        if (retired->disabledReason == NULL || strstr(retired->disabledReason, "Retired") == NULL) {
            return Fail(71, "RO_ACCESS_MAJORA_REMAINS's reason ('%s') no longer names the retirement — the pane "
                            "would present an operator-retired row as merely unfinished",
                        retired->disabledReason ? retired->disabledReason : "(null)");
        }
    }

    // #1610: RO_PLACEMENT_STRAY_FAIRIES_OTHER is named "Dungeon Freestanding Fairies".
    {
        const ComboMMOptionDesc* otherFairies = Combo_MMOptionById((uint16_t)RO_PLACEMENT_STRAY_FAIRIES_OTHER);
        if (otherFairies == NULL || otherFairies->label == NULL ||
            strcmp(otherFairies->label, "Dungeon Freestanding Fairies") != 0) {
            return Fail(81, "RO_PLACEMENT_STRAY_FAIRIES_OTHER label is '%s', expected 'Dungeon Freestanding Fairies'",
                        (otherFairies && otherFairies->label) ? otherFairies->label : "(null)");
        }
    }

    // ---- (f) the value accessors actually reach the CVar store ------------
    {
        const ComboMMOptionDesc* logic = Combo_MMOptionById((uint16_t)RO_LOGIC);
        if (logic == NULL) {
            return Fail(46, "RO_LOGIC has no descriptor");
        }
        CVarClear(logic->cvar);
        if (Combo_MMOptionIsExplicit(logic)) {
            return Fail(47, "RO_LOGIC reads as explicitly set after CVarClear");
        }
        if (Combo_MMOptionGetValue(logic) != logic->defaultValue) {
            return Fail(48, "an unset option does not read back its default");
        }
        Combo_MMOptionSetValue(logic, RO_LOGIC_VANILLA);
        if (!Combo_MMOptionIsExplicit(logic) || Combo_MMOptionGetValue(logic) != RO_LOGIC_VANILLA) {
            return Fail(49, "a written option does not read back its value");
        }
        // Clamping: RO_LOGIC has 4 values, so 99 must land on 3, not on 99.
        // An unclamped write reaches RANDO_SAVE_OPTIONS and is then used as an
        // index by generation code.
        Combo_MMOptionSetValue(logic, 99);
        if (Combo_MMOptionGetValue(logic) != (int32_t)logic->valueCount - 1) {
            return Fail(50, "an over-range combo write was not clamped (read back %d)",
                        (int)Combo_MMOptionGetValue(logic));
        }
        Combo_MMOptionSetValue(logic, -7);
        if (Combo_MMOptionGetValue(logic) != 0) {
            return Fail(51, "an under-range combo write was not clamped (read back %d)",
                        (int)Combo_MMOptionGetValue(logic));
        }
        Combo_MMOptionClear(logic);
        if (Combo_MMOptionIsExplicit(logic)) {
            return Fail(52, "Combo_MMOptionClear left the option explicitly set");
        }
    }

    // ---- (h) SoH's vocabulary (#1101, option C) ---------------------------
    // The groups are SoH's Randomizer headers, in SoH's order, and every option
    // sits under the header its OoT twin uses (settings.cpp's RSG_MENU_SECTION_*
    // groups): the win counts and the triforce rows under Win Condition, as
    // SoH's Triforce Hunt is; the two access rows under Area Access; the souls,
    // swim, buttons, clock and pool rows under Additional Items; the two trap
    // rows under Traps. Names, not enumerators, so this cannot agree with a
    // regrouping by construction.
    {
        static const char* const kSohHeaders[] = {
            "Logic",
            "Win Condition",
            "Area Access",
            "Shuffle Items",
            "Shuffle Shops & Merchants",
            "Additional Items",
            "Traps",
            "Hints",
            "Starting Items",
        };
        const int headerCount = (int)(sizeof(kSohHeaders) / sizeof(kSohHeaders[0]));
        if ((int)COMBO_MM_GROUP_COUNT != headerCount) {
            return Fail(77, "the option taxonomy has %d groups, SoH's Randomizer headers are %d",
                        (int)COMBO_MM_GROUP_COUNT, headerCount);
        }
        for (int g = 0; g < headerCount; g++) {
            if (strcmp(Combo_MMOptionGroupName((uint8_t)g), kSohHeaders[g]) != 0) {
                return Fail(77, "option group %d is named '%s', SoH's header in that place is '%s'", g,
                            Combo_MMOptionGroupName((uint8_t)g), kSohHeaders[g]);
            }
        }
        struct Placement {
            RandoOptionId id;
            const char* header;
        };
        static const Placement kPlacement[] = {
            { RO_LOGIC, "Logic" },
            { RO_HOOKSHOT_ANYWHERE, "Logic" },
            { RO_SHUFFLE_TRIFORCE_PIECES, "Win Condition" },
            { RO_TRIFORCE_PIECES_MAX, "Win Condition" },
            { RO_TRIFORCE_PIECES_REQUIRED, "Win Condition" },
            { RO_ACCESS_MOON_MASKS_COUNT, "Win Condition" },
            { RO_ACCESS_MOON_REMAINS_COUNT, "Win Condition" },
            { RO_ACCESS_MAJORA_MASKS_COUNT, "Win Condition" },
            { RO_ACCESS_MAJORA_REMAINS_COUNT, "Win Condition" },
            { RO_ACCESS_MAJORA_REMAINS, "Win Condition" },
            { RO_ACCESS_DUNGEONS, "Area Access" },
            { RO_ACCESS_TRIALS, "Area Access" },
            { RO_SHUFFLE_SONGS, "Shuffle Items" },
            { RO_SHUFFLE_COWS, "Shuffle Items" },
            { RO_SHUFFLE_OWL_STATUES, "Shuffle Items" },
            { RO_SHUFFLE_FREESTANDING_ITEMS, "Shuffle Items" },
            { RO_SHUFFLE_POT_DROPS, "Shuffle Items" },
            { RO_SHUFFLE_SNOWBALL_DROPS, "Shuffle Items" },
            { RO_SHUFFLE_CRATE_DROPS, "Shuffle Items" },
            { RO_SHUFFLE_BARREL_DROPS, "Shuffle Items" },
            { RO_SHUFFLE_GRASS_DROPS, "Shuffle Items" },
            { RO_SHUFFLE_TREE_DROPS, "Shuffle Items" },
            { RO_SHUFFLE_WONDER_ITEMS, "Shuffle Items" },
            { RO_SHUFFLE_HIVE_DROPS, "Shuffle Items" },
            { RO_SHUFFLE_BUTTERFLIES, "Shuffle Items" },
            { RO_SHUFFLE_BOSS_REMAINS, "Shuffle Items" },
            { RO_SHUFFLE_GOLD_SKULLTULAS, "Shuffle Items" },
            { RO_MINIMUM_SKULLTULA_TOKENS, "Shuffle Items" },
            { RO_SKULLTULA_SHUFFLED, "Shuffle Items" },
            { RO_PLACEMENT_SMALL_KEYS, "Shuffle Items" },
            { RO_PLACEMENT_BOSS_KEYS, "Shuffle Items" },
            { RO_PLACEMENT_STRAY_FAIRIES, "Shuffle Items" },
            { RO_PLACEMENT_STRAY_FAIRIES_OTHER, "Shuffle Items" },
            { RO_MINIMUM_STRAY_FAIRIES, "Shuffle Items" },
            { RO_STRAY_FAIRIES_MAX, "Shuffle Items" },
            { RO_SHUFFLE_FROGS, "Shuffle Items" },
            { RO_SHUFFLE_SHOPS, "Shuffle Shops & Merchants" },
            { RO_SHOP_PRICES, "Shuffle Shops & Merchants" },
            { RO_SHUFFLE_TINGLE_SHOPS, "Shuffle Shops & Merchants" },
            { RO_TINGLE_PRICES, "Shuffle Shops & Merchants" },
            { RO_SHUFFLE_SWIM, "Additional Items" },
            { RO_SHUFFLE_OCARINA, "Additional Items" },
            { RO_SHUFFLE_OCARINA_BUTTONS, "Additional Items" },
            { RO_SHUFFLE_CHILD_WALLET, "Additional Items" },  // #1702 C3
            { RO_SHUFFLE_TYCOON_WALLET, "Additional Items" }, // #1702 C4
            { RO_SHUFFLE_SKELETON_KEY, "Additional Items" },
            { RO_SHUFFLE_SONG_DOUBLE_TIME, "Additional Items" },
            { RO_SHUFFLE_SONG_INVERTED_TIME, "Additional Items" },
            { RO_SHUFFLE_SONG_SUN, "Additional Items" },
            { RO_SHUFFLE_SONG_SARIA, "Additional Items" },
            { RO_SHUFFLE_BOSS_SOULS, "Additional Items" },
            { RO_SHUFFLE_ENEMY_SOULS, "Additional Items" },
            { RO_SHUFFLE_ENEMY_DROPS, "Additional Items" },
            { RO_CLOCK_SHUFFLE, "Additional Items" },
            { RO_CLOCK_SHUFFLE_PROGRESSIVE, "Additional Items" },
            { RO_CLOCK_TERMINAL_TIME, "Additional Items" },
            { RO_PLENTIFUL_ITEMS, "Additional Items" },
            { RO_SHUFFLE_TRAPS, "Traps" },
            { RO_TRAP_AMOUNT, "Traps" },
            { RO_HINTS_GOSSIP_STONES, "Hints" },
            { RO_HINTS_PURCHASEABLE, "Hints" },
            { RO_HINTS_SPIDER_HOUSES, "Hints" },
            { RO_HINTS_SONG_OF_SOARING, "Hints" },
            { RO_HINTS_HOOKSHOT, "Hints" },
            { RO_HINTS_BANK_SIGN, "Hints" },
            { RO_HINTS_BOSS_REMAINS, "Hints" },
            { RO_HINTS_OATH_TO_ORDER, "Hints" },
            { RO_HINTS_TRANSFORMATIONS, "Hints" },
            { RO_HINTS_MOON_GOSSIP_STONES, "Hints" },
            { RO_STARTING_HEALTH, "Starting Items" },
            { RO_STARTING_CONSUMABLES, "Starting Items" },
            { RO_STARTING_RUPEES, "Starting Items" },
            { RO_STARTING_MAPS_AND_COMPASSES, "Starting Items" },
            { RO_STARTING_CHILD_WALLET, "Starting Items" }, // #1900
        };
        const int placed = (int)(sizeof(kPlacement) / sizeof(kPlacement[0]));
        if (placed != RO_MAX) {
            return Fail(78, "the vocabulary table places %d options of %d: an option was added without a header",
                        placed, (int)RO_MAX);
        }
        for (const Placement& want : kPlacement) {
            const ComboMMOptionDesc* desc = Combo_MMOptionById((uint16_t)want.id);
            if (desc == NULL) {
                return Fail(78, "option id %d has no descriptor", (int)want.id);
            }
            if (strcmp(Combo_MMOptionGroupName(desc->group), want.header) != 0) {
                return Fail(78, "%s sits under '%s', SoH's vocabulary puts it under '%s'", desc->name,
                            Combo_MMOptionGroupName(desc->group), want.header);
            }
        }
        // Within a group the rows keep SoH's reading order: the triforce rows
        // lead Win Condition, as SoH's Triforce Hunt leads its own.
        int firstWin = -1;
        for (int i = 0; i < descCount && firstWin < 0; i++) {
            if (strcmp(Combo_MMOptionGroupName(Combo_MMOptionAt(i)->group), "Win Condition") == 0) {
                firstWin = i;
            }
        }
        if (firstWin < 0 || Combo_MMOptionAt(firstWin)->id != (uint16_t)RO_SHUFFLE_TRIFORCE_PIECES) {
            return Fail(78, "Win Condition does not open with Triforce Hunt, as SoH's does");
        }
        // #1574: Hookshot Anywhere (MM) is registered with default 0 (Off), a
        // 3-value combobox (Off / On / Logical), and LIVE liveness.
        const ComboMMOptionDesc* hookshotAnywhere = Combo_MMOptionById((uint16_t)RO_HOOKSHOT_ANYWHERE);
        if (hookshotAnywhere == NULL || hookshotAnywhere->defaultValue != 0 ||
            Rando::StaticData::Options.at(RO_HOOKSHOT_ANYWHERE).defaultValue != RO_HOOKSHOT_ANYWHERE_OFF ||
            hookshotAnywhere->widget != (uint8_t)COMBO_MM_WIDGET_COMBO || hookshotAnywhere->valueCount != 3 ||
            hookshotAnywhere->valueLabels == NULL || strcmp(hookshotAnywhere->valueLabels[0], "Off") != 0 ||
            strcmp(hookshotAnywhere->valueLabels[1], "On") != 0 ||
            strcmp(hookshotAnywhere->valueLabels[2], "Logical") != 0 ||
            strcmp(hookshotAnywhere->label, "Hookshot Anywhere") != 0 ||
            hookshotAnywhere->liveness != (uint8_t)COMBO_MM_LIVENESS_LIVE) {
            return Fail(80, "RO_HOOKSHOT_ANYWHERE is not registered with default 0, Off/On/Logical combo, LIVE");
        }
        // #1671 (B1.7): Shuffle Ocarina is a LIVE checkbox, default off (0, both in
        // its descriptor and its StaticData row), labelled as the operator asked,
        // in Additional Items DIRECTLY before Shuffle Ocarina Buttons.
        const ComboMMOptionDesc* shuffleOcarina = Combo_MMOptionById((uint16_t)RO_SHUFFLE_OCARINA);
        if (shuffleOcarina == NULL || shuffleOcarina->defaultValue != 0 ||
            Rando::StaticData::Options.at(RO_SHUFFLE_OCARINA).defaultValue != RO_GENERIC_OFF ||
            shuffleOcarina->widget != (uint8_t)COMBO_MM_WIDGET_CHECKBOX ||
            shuffleOcarina->group != (uint8_t)COMBO_MM_GROUP_ADDITIONAL_ITEMS ||
            strcmp(shuffleOcarina->label, "Shuffle Ocarina") != 0 ||
            shuffleOcarina->liveness != (uint8_t)COMBO_MM_LIVENESS_LIVE) {
            return Fail(82, "RO_SHUFFLE_OCARINA is not registered as a LIVE 'Shuffle Ocarina' checkbox, default 0, "
                            "in Additional Items (#1671)");
        }
        int shuffleOcarinaAt = -1;
        for (int i = 0; i < descCount; i++) {
            if (Combo_MMOptionAt(i)->id == (uint16_t)RO_SHUFFLE_OCARINA) {
                shuffleOcarinaAt = i;
            }
        }
        if (shuffleOcarinaAt < 0 || shuffleOcarinaAt + 1 >= descCount ||
            Combo_MMOptionAt(shuffleOcarinaAt + 1)->id != (uint16_t)RO_SHUFFLE_OCARINA_BUTTONS) {
            return Fail(82, "Shuffle Ocarina (row %d) is not the row directly before Shuffle Ocarina Buttons (#1671)",
                        shuffleOcarinaAt);
        }
        // #1702 C3: Shuffle Child's Wallet is a LIVE checkbox, default off (0 in its
        // descriptor and its StaticData row), labelled as SoH labels its own, in
        // Additional Items directly after Shuffle Ocarina Buttons. Catches the row
        // missing, gated, defaulted on, or moved between the two ocarina rows.
        const ComboMMOptionDesc* childWallet = Combo_MMOptionById((uint16_t)RO_SHUFFLE_CHILD_WALLET);
        if (childWallet == NULL || childWallet->defaultValue != 0 ||
            Rando::StaticData::Options.at(RO_SHUFFLE_CHILD_WALLET).defaultValue != RO_GENERIC_OFF ||
            childWallet->widget != (uint8_t)COMBO_MM_WIDGET_CHECKBOX ||
            childWallet->group != (uint8_t)COMBO_MM_GROUP_ADDITIONAL_ITEMS ||
            strcmp(childWallet->label, "Shuffle Child's Wallet") != 0 ||
            childWallet->liveness != (uint8_t)COMBO_MM_LIVENESS_LIVE ||
            Combo_MMOptionAt(shuffleOcarinaAt + 2) == NULL ||
            Combo_MMOptionAt(shuffleOcarinaAt + 2)->id != (uint16_t)RO_SHUFFLE_CHILD_WALLET) {
            return Fail(326, "RO_SHUFFLE_CHILD_WALLET is not a LIVE 'Shuffle Child's Wallet' checkbox, default 0, in "
                             "Additional Items directly after Shuffle Ocarina Buttons (#1702 C3)");
        }
        // #1702 C4: the Tycoon's Wallet is a LIVE checkbox, default off (0 in its
        // descriptor and its StaticData row), under its own gRando.Options key,
        // labelled as SoH labels its own (Include Tycoon Wallet), in Additional Items
        // directly after Shuffle Child's Wallet, with a tooltip that ends a sentence
        // within 200 characters. Catches the row missing, gated, defaulted on, rebound
        // or moved.
        const ComboMMOptionDesc* tycoonWallet = Combo_MMOptionById((uint16_t)RO_SHUFFLE_TYCOON_WALLET);
        const size_t tycoonTipLength =
            (tycoonWallet != NULL && tycoonWallet->tooltip != NULL) ? strlen(tycoonWallet->tooltip) : 0;
        if (tycoonWallet == NULL || tycoonWallet->defaultValue != 0 ||
            Rando::StaticData::Options.at(RO_SHUFFLE_TYCOON_WALLET).defaultValue != RO_GENERIC_OFF ||
            strcmp(Rando::StaticData::Options.at(RO_SHUFFLE_TYCOON_WALLET).cvar,
                   "gRando.Options.RO_SHUFFLE_TYCOON_WALLET") != 0 ||
            tycoonWallet->widget != (uint8_t)COMBO_MM_WIDGET_CHECKBOX ||
            tycoonWallet->group != (uint8_t)COMBO_MM_GROUP_ADDITIONAL_ITEMS ||
            strcmp(tycoonWallet->label, "Include Tycoon Wallet") != 0 ||
            tycoonWallet->liveness != (uint8_t)COMBO_MM_LIVENESS_LIVE || tycoonTipLength == 0 ||
            tycoonTipLength > 200 || tycoonWallet->tooltip[tycoonTipLength - 1] != '.' ||
            Combo_MMOptionAt(shuffleOcarinaAt + 3) == NULL ||
            Combo_MMOptionAt(shuffleOcarinaAt + 3)->id != (uint16_t)RO_SHUFFLE_TYCOON_WALLET) {
            return Fail(332, "RO_SHUFFLE_TYCOON_WALLET is not a LIVE 'Include Tycoon Wallet' checkbox, default 0, "
                             "bound to its own key, in Additional Items directly after Shuffle Child's Wallet "
                             "(#1702 C4)");
        }
        // #1900: Start With Child's Wallet is a GENERATION_ONLY checkbox like its four
        // Starting Items siblings (read only at creation and at a load's compare),
        // default off (0 in its descriptor and its StaticData row), under its own
        // gRando.Options key, with no capability reason (the page's lock is a rule,
        // not a block), in Starting Items directly after Start With Map & Compass,
        // with a tooltip that ends a sentence within 200 characters. Catches the row
        // missing, gated, defaulted on, rebound or moved.
        const ComboMMOptionDesc* startWallet = Combo_MMOptionById((uint16_t)RO_STARTING_CHILD_WALLET);
        const size_t startWalletTipLength =
            (startWallet != NULL && startWallet->tooltip != NULL) ? strlen(startWallet->tooltip) : 0;
        int mapsAt = -1;
        for (int i = 0; i < descCount; i++) {
            if (Combo_MMOptionAt(i)->id == (uint16_t)RO_STARTING_MAPS_AND_COMPASSES) {
                mapsAt = i;
            }
        }
        if (startWallet == NULL || startWallet->defaultValue != 0 ||
            Rando::StaticData::Options.at(RO_STARTING_CHILD_WALLET).defaultValue != RO_GENERIC_OFF ||
            strcmp(Rando::StaticData::Options.at(RO_STARTING_CHILD_WALLET).cvar,
                   "gRando.Options.RO_STARTING_CHILD_WALLET") != 0 ||
            startWallet->widget != (uint8_t)COMBO_MM_WIDGET_CHECKBOX ||
            startWallet->group != (uint8_t)COMBO_MM_GROUP_STARTING ||
            strcmp(startWallet->label, "Start With Child's Wallet") != 0 ||
            startWallet->liveness != (uint8_t)COMBO_MM_LIVENESS_GENERATION_ONLY ||
            startWallet->disabledReason == NULL || startWallet->disabledReason[0] != '\0' ||
            startWalletTipLength == 0 || startWalletTipLength > 200 ||
            startWallet->tooltip[startWalletTipLength - 1] != '.' || mapsAt < 0 ||
            Combo_MMOptionAt(mapsAt + 1) == NULL ||
            Combo_MMOptionAt(mapsAt + 1)->id != (uint16_t)RO_STARTING_CHILD_WALLET) {
            return Fail(341, "RO_STARTING_CHILD_WALLET is not a GENERATION_ONLY 'Start With Child's Wallet' checkbox, "
                             "default 0, bound to its own key, in Starting Items directly after Start With Map & "
                             "Compass (#1900)");
        }
    }

    ClearAllOptionCVars();
    printf("[TEST] PASS: %d option ids all have StaticData rows and descriptor rows, every widget is bound to the "
           "row's own cvar, and every gated row names a reason that is not a hook with a dispatch point\n",
           (int)RO_MAX);
    return 0;
}

extern "C" int MM_PairedProfile_RunHeadless(void) {
    printf("[TEST] mm-paired-profile: the real ResolvePairedProfile decides the paired MM profile and publishes its "
           "digest (#499 steps 2-4)\n");

    const GameId prevGame = Context_GetCurrentGame();
    ClearAllOptionCVars();

    // A zeroed MM SaveContext, no fill, no display — the whole point of
    // extracting the resolver is that this is enough to drive it.
    memset(&gSaveContext, 0, sizeof(gSaveContext));
    ComboContext_Init();

    // ---- unpaired: options resolve, nothing else happens -------------------
    Rando::Foreign::ResolvePairedProfile(false);
    for (auto& [randoOptionId, row] : Rando::StaticData::Options) {
        // #1437: Time Progression's unset key resolves to Random while Shuffle
        // Time is off (its default), whatever the row's own default.
        const uint32_t expected = randoOptionId == RO_CLOCK_SHUFFLE_PROGRESSIVE ? (uint32_t)RO_CLOCK_SHUFFLE_RANDOM
                                                                                : (uint32_t)row.defaultValue;
        if (RANDO_SAVE_OPTIONS[randoOptionId] != expected && !(randoOptionId == RO_MINIMUM_SKULLTULA_TOKENS)) {
            return Fail(53, "unpaired resolution wrote %u to %s, expected %u",
                        (unsigned)RANDO_SAVE_OPTIONS[randoOptionId], row.name, (unsigned)expected);
        }
    }
    if (RANDO_SAVE_OPTIONS[RO_LOGIC] != RO_LOGIC_GLITCHLESS) {
        return Fail(54, "unpaired resolution applied the paired logic pin (RO_LOGIC = %u)",
                    (unsigned)RANDO_SAVE_OPTIONS[RO_LOGIC]);
    }
    if (gComboCtx.mmProfileDigest != 0) {
        // A solo file claiming a paired identity is the mispairing class ADR
        // 0002 exists to prevent, arriving from the cheapest possible mistake.
        return Fail(55, "unpaired resolution stamped a profile digest (%08X)", gComboCtx.mmProfileDigest);
    }

    // ---- #1403: Minimum Stray Fairies is clamped to Stray Fairies in Pool ----
    // On the unpaired resolution, where Stray Fairies in Pool is not PARTIAL-forced
    // to its default (a paired one always reads 15, so the clamp cannot fire there):
    // a Great Fairy asking for 10 with 5 in each dungeon's pool asks for 5. A 0
    // pool (a half from before the option, read as every fairy) clamps nothing.
    // RED if ResolveProfileValues' (2-) clamp or its `!= 0` guard is removed.
    {
        const char* const maxKey = Rando::StaticData::Options[RO_STRAY_FAIRIES_MAX].cvar;
        const char* const minKey = Rando::StaticData::Options[RO_MINIMUM_STRAY_FAIRIES].cvar;
        CVarSetInteger(maxKey, 5);
        CVarSetInteger(minKey, 10);
        Rando::Foreign::ResolvePairedProfile(false);
        const uint32_t clampedMin = RANDO_SAVE_OPTIONS[RO_MINIMUM_STRAY_FAIRIES];
        const uint32_t clampedMax = RANDO_SAVE_OPTIONS[RO_STRAY_FAIRIES_MAX];
        CVarSetInteger(maxKey, 0);
        Rando::Foreign::ResolvePairedProfile(false);
        const uint32_t zeroPoolMin = RANDO_SAVE_OPTIONS[RO_MINIMUM_STRAY_FAIRIES];
        CVarClear(maxKey);
        CVarClear(minKey);
        printf("[TEST] mm-paired-profile #1403 clamp: pool 5, minimum 10 -> minimum %u (pool %u); pool 0, minimum "
               "10 -> minimum %u\n",
               (unsigned)clampedMin, (unsigned)clampedMax, (unsigned)zeroPoolMin);
        if (clampedMin != 5 || clampedMax != 5) {
            return Fail(108, "Minimum Stray Fairies 10 with 5 in the pool resolved to %u (pool %u), not 5",
                        (unsigned)clampedMin, (unsigned)clampedMax);
        }
        if (zeroPoolMin != 10) {
            return Fail(109, "a 0 Stray Fairies in Pool (every fairy) clamped Minimum Stray Fairies 10 to %u",
                        (unsigned)zeroPoolMin);
        }
    }

    // Every paired probe below starts from a FRESH, unstamped pairing carrier:
    // under freeze semantics a stamped pair refuses a different profile rather
    // than re-stamping, so digest-motion probes must model what they are — a
    // NEW creation under new inputs, not an edit to a live pair.
    auto restampUnfrozenCarrier = []() {
        ComboContext_Init();
        gComboCtx.sourceIsRando = true;
        gComboCtx.sharedRandoSeed = 0xC0FFEE11u;
        gComboCtx.sharedRandoSettingsHash = 0x5EED0411u;
    };
    CVarClear("gRando.ExcludedChecks");

    // ---- paired, nothing chosen: the ADR 0010 default applies --------------
    // Increment 1.1's flip (lock a of the increment's CI set): the paired MM
    // world defaults to GLITCHLESS — beatable by MM's own logic — superseding
    // the #426 Nearly No Logic MVP default. Counterfactual: restore the old
    // NNL pin in ResolveProfileValues and this goes red.
    restampUnfrozenCarrier();
    const uint32_t defaultDigest = Rando::Foreign::ResolvePairedProfile(true);
    if (RANDO_SAVE_OPTIONS[RO_LOGIC] != RO_LOGIC_GLITCHLESS) {
        return Fail(56, "with no explicit choice, the paired profile did not default RO_LOGIC to Glitchless "
                        "(ADR 0010 increment 1.1; got %u)",
                    (unsigned)RANDO_SAVE_OPTIONS[RO_LOGIC]);
    }
    if (defaultDigest == 0 || gComboCtx.mmProfileDigest != defaultDigest) {
        return Fail(57, "unstamped paired resolution did not freeze a non-zero digest (returned %08X, ctx holds "
                        "%08X)",
                    defaultDigest, gComboCtx.mmProfileDigest);
    }

    // ---- the creation site and the arrival site are ONE computation --------
    // MM_Rando_ComputeProfileStamp is what OoT's Playthrough_Init stamps at
    // the creation event; ResolvePairedProfile is what the arrival resolves.
    // If they can disagree under identical inputs, every post-freeze pair
    // refuses its own arrival — the falsifiable no-drift lock (#498/#564).
    const uint32_t creationStamp = MM_Rando_ComputeProfileStamp();
    if (creationStamp != defaultDigest) {
        return Fail(65, "creation-side stamp %08X disagrees with the arrival-side resolution %08X under identical "
                        "inputs — every pair would refuse its own arrival",
                    creationStamp, defaultDigest);
    }

    // Stability: same inputs, same digest, no refusal. Without this, "the
    // digest detects a mismatch" is unprovable — an unstable digest reports a
    // mismatch between a world and itself.
    const uint32_t repeatDigest = Rando::Foreign::ResolvePairedProfile(true);
    if (repeatDigest != defaultDigest) {
        return Fail(58, "the profile digest is not stable across runs (%08X then %08X)", defaultDigest,
                    repeatDigest);
    }

    // The summary the pane reads must agree with the context.
    ComboMMProfileSummary summary;
    Combo_MMProfileSummary(&summary);
    if (!summary.paired || summary.mmProfileDigest != defaultDigest) {
        return Fail(59, "the pane's summary disagrees with gComboCtx (paired=%d digest=%08X)", summary.paired ? 1 : 0,
                    summary.mmProfileDigest);
    }

    // ---- #1403: a PARTIAL row's hand-set key never reaches a paired profile --
    // The pane greys Skeleton Key (PARTIAL) and presets refuse it, but a key set
    // by hand was copied into the paired profile and pooled an item with no
    // Ocarina of Time model. A paired resolution now reads every PARTIAL row's
    // default: the stamped pair resolves the same profile with the key on, no
    // refusal, and the half holds Off. RED if ResolveProfileValues (1a) is removed
    // (the folded On diverges from the stamp and the resolution throws).
    {
        const auto& keyRow = Rando::StaticData::Options[RO_SHUFFLE_SKELETON_KEY];
        if (MM_RandoOptionsUi_RowIsPartial((uint16_t)RO_SHUFFLE_SKELETON_KEY) != 1 ||
            MM_RandoOptionsUi_RowIsPartial((uint16_t)RO_SHUFFLE_COWS) != 0) {
            return Fail(110, "the liveness accessor does not read Skeleton Key as PARTIAL and Shuffle Cows as not: the "
                             "leg below would not test the pane's own liveness");
        }
        CVarSetInteger(keyRow.cvar, RO_GENERIC_ON);
        bool threw = false;
        uint32_t keyDigest = 0;
        try {
            keyDigest = Rando::Foreign::ResolvePairedProfile(true);
        } catch (const std::exception&) {
            threw = true;
        }
        const uint32_t keyHeld = RANDO_SAVE_OPTIONS[RO_SHUFFLE_SKELETON_KEY];
        const uint32_t keyStamp = MM_Rando_ComputeProfileStamp();
        CVarClear(keyRow.cvar);
        printf("[TEST] mm-paired-profile #1403 PARTIAL: Skeleton Key key On -> threw %d, half holds %u, digest %08X, "
               "stamp %08X (default %08X)\n",
               threw ? 1 : 0, (unsigned)keyHeld, (unsigned)keyDigest, (unsigned)keyStamp, (unsigned)defaultDigest);
        if (threw || keyHeld != keyRow.defaultValue || keyDigest != defaultDigest || keyStamp != defaultDigest) {
            return Fail(111,
                        "a hand-set key on the PARTIAL Skeleton Key row reached the paired profile (threw %d, half "
                        "holds %u, digest %08X, stamp %08X, default %08X)",
                        threw ? 1 : 0, (unsigned)keyHeld, (unsigned)keyDigest, (unsigned)keyStamp,
                        (unsigned)defaultDigest);
        }
    }

    // ---- paired, MM's own Logic explicitly chosen: [Both Games] Logic wins ---
    // #1367 (operator ruling 2026-11-02): a paired world's strictness is ONE
    // [Both Games] choice and MM's Logic row follows it. Before, an explicit MM
    // choice was honoured (#499 step 3), but the paired fill never read it (the
    // combo rung decides the proof), so Nearly No Logic only re-seeded a world
    // still proved Beatable. Now an explicit NEARLY NO LOGIC changes nothing at
    // the default rung: the same Glitchless profile and the same stamp, with the
    // stamp still in place (no throw). Counterfactual: restore the "honour
    // explicit" pin and Fail(90) goes red.
    CVarSetInteger(Rando::StaticData::Options[RO_LOGIC].cvar, RO_LOGIC_NEARLY_NO_LOGIC);
    {
        bool threw = false;
        uint32_t explicitDigest = 0;
        try {
            explicitDigest = Rando::Foreign::ResolvePairedProfile(true);
        } catch (const std::exception&) {
            threw = true;
        }
        if (threw || RANDO_SAVE_OPTIONS[RO_LOGIC] != RO_LOGIC_GLITCHLESS || explicitDigest != defaultDigest ||
            MM_Rando_ComputeProfileStamp() != defaultDigest) {
            return Fail(90,
                        "an explicit MM Nearly No Logic decided a paired world (threw %d, RO_LOGIC %u, digest %08X "
                        "vs the default %08X); [Both Games] Logic decides it (#1367)",
                        threw ? 1 : 0, (unsigned)RANDO_SAVE_OPTIONS[RO_LOGIC], explicitDigest, defaultDigest);
        }
        if (MM_Rando_PairedLogicShown() != RO_LOGIC_GLITCHLESS) {
            return Fail(91, "MM's Logic row shows %d under Beatable Only with Nearly No Logic in its key; it must "
                            "show what the world is made with (Glitchless)",
                        MM_Rando_PairedLogicShown());
        }
    }

    // ---- STAMPED pair + divergent inputs: REFUSED, never re-stamped --------
    // The freeze lock itself (#564 V8: the digest acquires comparators).
    // gComboCtx still carries defaultDigest; turning a shuffle on now models a
    // post-creation edit reaching generation. The resolution must THROW
    // (OnFileCreate's catch turns that into the vanilla revert — no divergent
    // world is authored) and must NOT self-heal the stamp. Revert the compare
    // in ResolvePairedProfile and both halves go red. (A shuffle, not MM's
    // Logic, since #1367: MM's Logic no longer diverges a paired profile.)
    CVarSetInteger(Rando::StaticData::Options[RO_SHUFFLE_COWS].cvar, RO_GENERIC_ON);
    {
        bool refused = false;
        try {
            Rando::Foreign::ResolvePairedProfile(true);
        } catch (const std::exception&) {
            refused = true;
        }
        if (!refused) {
            return Fail(66, "a stamped pair accepted a DIVERGENT profile resolution — post-creation edits would be "
                            "honored instead of refused (#564)");
        }
        if (gComboCtx.mmProfileDigest != defaultDigest) {
            return Fail(67, "the refusal self-healed the creation stamp (%08X -> %08X) — divergence must never "
                            "rewrite identity",
                        defaultDigest, gComboCtx.mmProfileDigest);
        }
    }
    CVarClear(Rando::StaticData::Options[RO_SHUFFLE_COWS].cvar);

    // ---- paired, [Both Games] Logic "No Logic": MM's Logic derives No Logic --
    // #1367: the base rung makes the MM half No Logic at creation, whatever MM's
    // own key holds (it still holds Nearly No Logic: it folds into No Logic),
    // and that is a different world: a different stamp. A fresh carrier: this
    // is a NEW creation. Counterfactual: drop the derivation and Fail(60) goes red.
    restampUnfrozenCarrier();
    if (Combo_ComboSettingSet(COMBO_SETTING_LOGIC, (int32_t)RSBS_COMBO_RUNG_NONE) != 1) {
        return Fail(92, "[Both Games] Logic \"No Logic\" could not be authored before a creation");
    }
    const uint32_t noLogicDigest = Rando::Foreign::ResolvePairedProfile(true);
    const uint32_t noLogicMm = RANDO_SAVE_OPTIONS[RO_LOGIC];
    const int noLogicShown = MM_Rando_PairedLogicShown();
    const uint32_t noLogicStamp = MM_Rando_ComputeProfileStamp();
    Combo_ComboSettingClear(COMBO_SETTING_LOGIC);
    printf("[TEST] mm-paired-profile #1367: rung No Logic -> MM Logic %u (row shows %d), digest %08X (stamp %08X); "
           "rung Beatable Only -> %08X\n",
           (unsigned)noLogicMm, noLogicShown, noLogicDigest, noLogicStamp, defaultDigest);
    if (noLogicMm != RO_LOGIC_NO_LOGIC || noLogicShown != RO_LOGIC_NO_LOGIC) {
        return Fail(60, "[Both Games] Logic \"No Logic\" created MM Logic %u (row shows %d), not No Logic (#1367)",
                    (unsigned)noLogicMm, noLogicShown);
    }
    if (noLogicDigest == defaultDigest || noLogicStamp != noLogicDigest) {
        return Fail(61, "the No Logic world's MM stamp %08X equals the Beatable Only one, or the creation stamp "
                        "%08X disagrees with the resolution — two different MM worlds would carry one identity",
                    noLogicDigest, noLogicStamp);
    }

    // ---- a world created BEFORE #1367 keeps its own MM Logic -----------------
    // Such a world stamped MM's own row (explicit Nearly No Logic here) at rung
    // Beatable. The compare's second candidate matches it while the key holds
    // its Logic, and a re-resolution against its stamp keeps that Logic; with
    // the key cleared it does not match (the load restore writes it back,
    // paired-load-restore leg 2f). A NEW world's stamp still matches with the
    // stale key in place.
    {
        const uint32_t legacyDigest = MM_Rando_ComputeLegacyProfileStampForTest();
        const bool legacyMatches = MM_Rando_ProfileStampMatches(legacyDigest) != 0;
        const bool newMatches = MM_Rando_ProfileStampMatches(defaultDigest) != 0;
        restampUnfrozenCarrier();
        gComboCtx.mmProfileDigest = legacyDigest;
        bool threw = false;
        try {
            Rando::Foreign::ResolvePairedProfile(true);
        } catch (const std::exception&) {
            threw = true;
        }
        const uint32_t legacyMm = RANDO_SAVE_OPTIONS[RO_LOGIC];
        const int legacyShown = MM_Rando_PairedLogicShown();
        CVarClear(Rando::StaticData::Options[RO_LOGIC].cvar);
        const bool legacyMatchesCleared = MM_Rando_ProfileStampMatches(legacyDigest) != 0;
        printf("[TEST] mm-paired-profile #1367 legacy: stamp %08X matches %d (new world's %d), re-resolved MM Logic "
               "%u (threw %d), row shows %d; with the key cleared it matches %d\n",
               legacyDigest, legacyMatches ? 1 : 0, newMatches ? 1 : 0, (unsigned)legacyMm, threw ? 1 : 0,
               legacyShown, legacyMatchesCleared ? 1 : 0);
        if (legacyDigest == defaultDigest || !legacyMatches || !newMatches) {
            return Fail(93, "the compare does not accept both a pre-#1367 world with its own MM Logic and a new "
                            "world under the same keys; existing files would be refused");
        }
        if (threw || legacyMm != RO_LOGIC_NEARLY_NO_LOGIC || legacyShown != RO_LOGIC_NEARLY_NO_LOGIC) {
            return Fail(94, "a pre-#1367 world re-resolved with MM Logic %u (threw %d, row shows %d), not its own "
                            "Nearly No Logic",
                        (unsigned)legacyMm, threw ? 1 : 0, legacyShown);
        }
        if (legacyMatchesCleared) {
            return Fail(95, "a pre-#1367 world's stamp matched with MM's Logic key cleared: the second candidate is "
                            "not keyed on the world's own Logic");
        }
    }

    // ---- a flipped shuffle row also moves the digest -----------------------
    CVarClear(Rando::StaticData::Options[RO_LOGIC].cvar);
    CVarSetInteger(Rando::StaticData::Options[RO_SHUFFLE_COWS].cvar, RO_GENERIC_ON);
    restampUnfrozenCarrier();
    const uint32_t cowsDigest = Rando::Foreign::ResolvePairedProfile(true);
    if (RANDO_SAVE_OPTIONS[RO_SHUFFLE_COWS] != RO_GENERIC_ON) {
        return Fail(62, "an explicitly enabled shuffle did not reach RANDO_SAVE_OPTIONS");
    }
    if (cowsDigest == defaultDigest) {
        return Fail(63, "flipping RO_SHUFFLE_COWS did not change the profile digest");
    }

    // ---- the WIDENED identity term (#564 V4) -------------------------------
    // gRando.ExcludedChecks shapes the generated world (GeneratePools reads it
    // at fill time) but is not an option row, so the pre-widening digest could
    // not see it: same seed + same digest, different world — a vacuous guard.
    // With every option back at its default, an excluded-check edit ALONE must
    // move the digest. Narrow the identity back to the option table and this
    // goes red.
    ClearAllOptionCVars();
    CVarSetString("gRando.ExcludedChecks", "12,34");
    restampUnfrozenCarrier();
    const uint32_t excludedDigest = Rando::Foreign::ResolvePairedProfile(true);
    if (excludedDigest == defaultDigest) {
        return Fail(68, "editing gRando.ExcludedChecks did not change the profile digest — the identity term is "
                        "narrower than the generator's input set (#564 V4)");
    }
    CVarClear("gRando.ExcludedChecks");

    // ---- the derived correction still applies -----------------------------
    // With skulltulas unshuffled the token requirement is the vanilla one
    // whatever the slider says. Regressing this makes an unreachable check.
    CVarSetInteger(Rando::StaticData::Options[RO_SHUFFLE_GOLD_SKULLTULAS].cvar, RO_GENERIC_OFF);
    CVarSetInteger(Rando::StaticData::Options[RO_MINIMUM_SKULLTULA_TOKENS].cvar, 5);
    restampUnfrozenCarrier();
    Rando::Foreign::ResolvePairedProfile(true);
    if (RANDO_SAVE_OPTIONS[RO_MINIMUM_SKULLTULA_TOKENS] != SPIDER_HOUSE_TOKENS_REQUIRED) {
        return Fail(64, "with skulltulas unshuffled the token requirement was not forced to vanilla (got %u)",
                    (unsigned)RANDO_SAVE_OPTIONS[RO_MINIMUM_SKULLTULA_TOKENS]);
    }

    // ---- clock crossings arm only in the RANDOM clock mode (#681 review) ----
    // RSBS_GIVECAP_CLOCKS admits the six CONCRETE half-day rows (Time (Day 1) ..
    // Time (Night 3)) into the reverse draw. In the two progressive modes MM's
    // logic reads time ownership as a COUNT, not per flag (Logic/Logic.h,
    // OwnsHalfDayForMode: ASCENDING owns "the first N half-days", DESCENDING
    // "the last N"), and the world only ever hands out half-days in that order
    // (ConvertItem.cpp, RI_TIME_PROGRESSIVE). A crossed Time (Night 3) in an
    // ascending world would set the Night 3 flag while the logic reads "Day 1
    // owned" off the count: the flags and the logic would describe different
    // worlds. So the capability is published only in RANDOM mode, where both
    // read the flags. RED before the gate: ASCENDING and DESCENDING published it.
    //
    // #1437: the progressive modes publish RSBS_GIVECAP_CLOCKS_PROGRESSIVE
    // instead, which admits Progressive Time alone (its give resolves in the
    // world's order at the redemption, so the count stays true). RED before
    // #1437: no mode published it, so a progressive clock never left MM.
    ClearAllOptionCVars();
    CVarSetInteger(Rando::StaticData::Options[RO_CLOCK_SHUFFLE].cvar, RO_GENERIC_ON);
    struct ClockModeCase {
        int32_t mode;
        bool arms;
        bool armsProgressive;
        const char* name;
    };
    static const ClockModeCase kClockModes[] = {
        { RO_CLOCK_SHUFFLE_RANDOM, true, false, "RANDOM" },
        { RO_CLOCK_SHUFFLE_ASCENDING, false, true, "ASCENDING" },
        { RO_CLOCK_SHUFFLE_DESCENDING, false, true, "DESCENDING" },
    };
    for (const ClockModeCase& m : kClockModes) {
        CVarSetInteger(Rando::StaticData::Options[RO_CLOCK_SHUFFLE_PROGRESSIVE].cvar, m.mode);
        MM_Rando_PublishProfileGiveCaps(/*fromSave=*/0);
        const bool armed = (Combo_ForeignGiveCaps((uint8_t)GAME_MM) & RSBS_GIVECAP_CLOCKS) != 0u;
        if (armed != m.arms) {
            return Fail(75,
                        "clock shuffle ON in %s mode published RSBS_GIVECAP_CLOCKS=%d, expected %d - a concrete "
                        "half-day crossing %s",
                        m.name, armed ? 1 : 0, m.arms ? 1 : 0,
                        m.arms ? "is now refused where the logic reads each flag"
                               : "would break the progressive order the logic counts");
        }
        const bool armedProgressive = (Combo_ForeignGiveCaps((uint8_t)GAME_MM) & RSBS_GIVECAP_CLOCKS_PROGRESSIVE) != 0u;
        if (armedProgressive != m.armsProgressive) {
            return Fail(96,
                        "clock shuffle ON in %s mode published RSBS_GIVECAP_CLOCKS_PROGRESSIVE=%d, expected %d - "
                        "Progressive Time %s (#1437)",
                        m.name, armedProgressive ? 1 : 0, m.armsProgressive ? 1 : 0,
                        m.armsProgressive ? "stays confined to MM checks, as before OoTMM's rule was followed"
                                          : "would cross into a world whose pool holds the concrete half-days");
        }
    }
    // Control: clock shuffle OFF never arms either family, in the modes that would.
    CVarSetInteger(Rando::StaticData::Options[RO_CLOCK_SHUFFLE].cvar, RO_GENERIC_OFF);
    for (const ClockModeCase& m : kClockModes) {
        CVarSetInteger(Rando::StaticData::Options[RO_CLOCK_SHUFFLE_PROGRESSIVE].cvar, m.mode);
        MM_Rando_PublishProfileGiveCaps(/*fromSave=*/0);
        if ((Combo_ForeignGiveCaps((uint8_t)GAME_MM) & (RSBS_GIVECAP_CLOCKS | RSBS_GIVECAP_CLOCKS_PROGRESSIVE)) != 0u) {
            return Fail(76, "clock shuffle OFF in %s mode published a clock capability", m.name);
        }
    }
    Combo_ClearForeignGiveCaps();

    // ---- #1437: each clock row carries its own mode's bit -------------------
    // The classifier is what the bag reads: the six concrete half-days need the
    // RANDOM bit and Progressive Time the progressive one, so neither family can
    // roam under the other mode's caps.
    for (int ri = RI_TIME_DAY_1; ri <= RI_TIME_PROGRESSIVE; ri++) {
        ComboItemClassRow row;
        if (MM_ComboLogic_ClassifyItem((uint16_t)ri, &row) != 1) {
            return Fail(97, "MM's classifier has no row for clock RI id %d", ri);
        }
        const uint32_t want =
            ri == RI_TIME_PROGRESSIVE ? (uint32_t)RSBS_FILL_ARM_CLOCKS_PROGRESSIVE : (uint32_t)RSBS_FILL_ARM_CLOCKS;
        if (row.armedBy != want) {
            return Fail(97, "clock RI id %d is armed by %08X, expected %08X", ri, (unsigned)row.armedBy,
                        (unsigned)want);
        }
    }

    // ---- #1437: Time Progression ships Ascending, inert while Shuffle Time is off
    // OoTMM's progressiveClocks defaults to 'ascending' (data.ts). The row says so
    // (the pane reads it there); the resolution keeps the unset key at Random
    // while Shuffle Time is off, so a default world's options string and identity
    // are the ones every world before the change froze, and an explicit key is
    // honoured in both states.
    const auto& modeRow = Rando::StaticData::Options[RO_CLOCK_SHUFFLE_PROGRESSIVE];
    if (modeRow.defaultValue != RO_CLOCK_SHUFFLE_ASCENDING) {
        return Fail(98, "Time Progression defaults to %u, expected Ascending (OoTMM's progressiveClocks)",
                    (unsigned)modeRow.defaultValue);
    }
    ClearAllOptionCVars();
    restampUnfrozenCarrier();
    const uint32_t unsetDigest = Rando::Foreign::ResolvePairedProfile(true);
    if (RANDO_SAVE_OPTIONS[RO_CLOCK_SHUFFLE_PROGRESSIVE] != RO_CLOCK_SHUFFLE_RANDOM || unsetDigest != defaultDigest) {
        return Fail(99,
                    "with Shuffle Time off and Time Progression unset the mode resolved to %u (digest %08X vs the "
                    "default world's %08X); expected Random and the same world",
                    (unsigned)RANDO_SAVE_OPTIONS[RO_CLOCK_SHUFFLE_PROGRESSIVE], unsetDigest, defaultDigest);
    }
    CVarSetInteger(modeRow.cvar, RO_CLOCK_SHUFFLE_RANDOM);
    restampUnfrozenCarrier();
    if (Rando::Foreign::ResolvePairedProfile(true) != defaultDigest) {
        return Fail(99, "an explicit Random with Shuffle Time off is not the default world's identity");
    }
    CVarSetInteger(modeRow.cvar, RO_CLOCK_SHUFFLE_ASCENDING);
    restampUnfrozenCarrier();
    if (Rando::Foreign::ResolvePairedProfile(true) == defaultDigest ||
        RANDO_SAVE_OPTIONS[RO_CLOCK_SHUFFLE_PROGRESSIVE] != RO_CLOCK_SHUFFLE_ASCENDING) {
        return Fail(99,
                    "an explicit Ascending with Shuffle Time off was not honoured (resolved %u): a world frozen "
                    "with it would no longer match its own stamp",
                    (unsigned)RANDO_SAVE_OPTIONS[RO_CLOCK_SHUFFLE_PROGRESSIVE]);
    }
    ClearAllOptionCVars();
    CVarSetInteger(Rando::StaticData::Options[RO_CLOCK_SHUFFLE].cvar, RO_GENERIC_ON);
    restampUnfrozenCarrier();
    Rando::Foreign::ResolvePairedProfile(true);
    if (RANDO_SAVE_OPTIONS[RO_CLOCK_SHUFFLE_PROGRESSIVE] != RO_CLOCK_SHUFFLE_ASCENDING) {
        return Fail(100, "with Shuffle Time on and Time Progression unset the mode resolved to %u, expected Ascending",
                    (unsigned)RANDO_SAVE_OPTIONS[RO_CLOCK_SHUFFLE_PROGRESSIVE]);
    }
    MM_Rando_PublishProfileGiveCaps(/*fromSave=*/0);
    if ((Combo_ForeignGiveCaps((uint8_t)GAME_MM) & (RSBS_GIVECAP_CLOCKS | RSBS_GIVECAP_CLOCKS_PROGRESSIVE)) !=
        RSBS_GIVECAP_CLOCKS_PROGRESSIVE) {
        return Fail(100,
                    "the shipped Shuffle Time profile published caps %04X, expected the progressive clock bit "
                    "alone",
                    (unsigned)Combo_ForeignGiveCaps((uint8_t)GAME_MM));
    }
    Combo_ClearForeignGiveCaps();

    // ---- #1437: the load restore puts a Random world's mode back ------------
    // A world frozen with Shuffle Time on and Time Progression left at the old
    // default (Random), loaded while the key holds Shuffle Time off: the unset
    // mode agrees with the file (Random while off) until Shuffle Time is put back,
    // and then resolves to Ascending. RED with one pass: the restore wrote Shuffle
    // Time alone and its after-check refused the file.
    {
        ClearAllOptionCVars();
        CVarSetInteger(Rando::StaticData::Options[RO_CLOCK_SHUFFLE].cvar, RO_GENERIC_ON);
        CVarSetInteger(modeRow.cvar, RO_CLOCK_SHUFFLE_RANDOM);
        restampUnfrozenCarrier();
        const uint32_t frozen = MM_Rando_ComputeProfileStamp();
        gComboCtx.mmProfileDigest = frozen;
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        Rando::Foreign::ResolvePairedProfile(true);
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        ClearAllOptionCVars(); // the player turned Shuffle Time off at the title
        const int classified = MM_Rando_ClassifyProfileForLoad(half.data(), half.size(), frozen);
        char names[256] = { 0 };
        int count = 0;
        const int restored =
            MM_Rando_RestoreProfileForLoad(half.data(), half.size(), frozen, names, sizeof(names), &count);
        const uint32_t after = MM_Rando_ComputeProfileStamp();
        printf("[TEST] mm-paired-profile: Random clock world, keys cleared: classified %d, restore %d (%d key(s): "
               "%s), stamp %08X vs frozen %08X\n",
               classified, restored, count, names, (unsigned)after, (unsigned)frozen);
        if (classified != RSBS_MM_PROFILE_LOAD_RESTORABLE || restored != RSBS_MM_PROFILE_LOAD_RESTORED ||
            after != frozen || CVarGetInteger(modeRow.cvar, RO_CLOCK_SHUFFLE_ASCENDING) != RO_CLOCK_SHUFFLE_RANDOM) {
            return Fail(101,
                        "a world frozen with Shuffle Time in Random was not restored (classified %d, restore %d, "
                        "stamp %08X vs %08X): the restore's second pass is missing",
                        classified, restored, (unsigned)after, (unsigned)frozen);
        }
        gComboCtx.mmProfileDigest = 0;
    }

    // MM's hint rows (#1439): on by default since #1446, Off on every build
    // before it. A world created before #1437 was created before #1439 as well.
    static const RandoOptionId kHintRows[] = {
        RO_HINTS_BOSS_REMAINS,  RO_HINTS_GOSSIP_STONES, RO_HINTS_HOOKSHOT,
        RO_HINTS_OATH_TO_ORDER, RO_HINTS_PURCHASEABLE,  RO_HINTS_SPIDER_HOUSES,
    };
    auto setHintRows = [](int32_t value) {
        for (const RandoOptionId id : kHintRows) {
            CVarSetInteger(Rando::StaticData::Options[id].cvar, value);
        }
    };
    auto clearHintRows = []() {
        for (const RandoOptionId id : kHintRows) {
            CVarClear(Rando::StaticData::Options[id].cvar);
        }
    };
    auto hintKeysUnset = []() {
        for (const RandoOptionId id : kHintRows) {
            if (Combo_CVarIsExplicitInt(Rando::StaticData::Options[id].cvar)) {
                return false;
            }
        }
        return true;
    };
    auto hintRowsOff = [](const uint32_t* options) {
        for (const RandoOptionId id : kHintRows) {
            if (options[id] != RO_GENERIC_OFF) {
                return false;
            }
        }
        return true;
    };

    // MM's placement defaults (#1548): Small Keys, Boss Keys and Dungeon Chest
    // Fairies shipped at Own Dungeon (1) and Dungeon Freestanding Fairies at
    // Vanilla (3), where every pre-#1548 world defaulted all four to Anywhere (0).
    static const RandoOptionId kPlacementRows[] = {
        RO_PLACEMENT_SMALL_KEYS,
        RO_PLACEMENT_BOSS_KEYS,
        RO_PLACEMENT_STRAY_FAIRIES,
        RO_PLACEMENT_STRAY_FAIRIES_OTHER,
    };
    auto setPlacementRows = [](int32_t value) {
        for (const RandoOptionId id : kPlacementRows) {
            CVarSetInteger(Rando::StaticData::Options[id].cvar, value);
        }
    };
    auto clearPlacementRows = []() {
        for (const RandoOptionId id : kPlacementRows) {
            CVarClear(Rando::StaticData::Options[id].cvar);
        }
    };
    auto placementKeysUnset = []() {
        for (const RandoOptionId id : kPlacementRows) {
            if (Combo_CVarIsExplicitInt(Rando::StaticData::Options[id].cvar)) {
                return false;
            }
        }
        return true;
    };
    auto placementRowsAnywhere = [](const uint32_t* options) {
        for (const RandoOptionId id : kPlacementRows) {
            if (options[id] != RO_DUNGEON_ITEM_ANYWHERE) {
                return false;
            }
        }
        return true;
    };

    // ---- #1437: a world made before Ascending shipped loads where it did ------
    // Created with Shuffle Time on and Time Progression never touched, so its
    // stamp folds the old row default, Random, (#1439) the hint rows' old
    // default, Off, and (#1548) the placement rows' old default, Anywhere. Its
    // half cannot always say so: a pair created before K11 has none, and a half
    // written before #1101 reads later SaveContext fields where the
    // excluded-check set now sits, so its candidate misses. With the keys as
    // the player left them the load matched on main and must still match, and a
    // generation against the stamp keeps Random, the hint rows Off and the
    // placement rows Anywhere. RED without the pre-#1437 candidate: both
    // classify UNRESTORABLE (the file select refuses the slot) and the
    // re-resolution throws; and RED as well with a candidate that resolves the
    // hint or placement rows as today, which no world made before #1437 has.
    {
        ClearAllOptionCVars();
        CVarSetInteger(Rando::StaticData::Options[RO_CLOCK_SHUFFLE].cvar, RO_GENERIC_ON);
        // The stamp a creation before #1437 made from these keys. Spelled out only
        // to compute it: the identity folds values, not whether a key was set.
        CVarSetInteger(modeRow.cvar, RO_CLOCK_SHUFFLE_RANDOM);
        setHintRows(RO_GENERIC_OFF);
        setPlacementRows(RO_DUNGEON_ITEM_ANYWHERE);
        restampUnfrozenCarrier();
        const uint32_t frozen = MM_Rando_ComputeProfileStamp();
        // The half that world's creation wrote, then aged into one written before
        // #1101: the bytes now read as the excluded-check set hold something else.
        gComboCtx.mmProfileDigest = frozen;
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        Rando::Foreign::ResolvePairedProfile(true);
        gSaveContext.save.shipSaveInfo.rando.randoSaveExcludedChecks[4] = 0xFF;
        std::vector<uint8_t> oldHalf(sizeof(SaveContext));
        memcpy(oldHalf.data(), &gSaveContext, sizeof(SaveContext));
        CVarClear(modeRow.cvar); // the keys as the player left them
        clearHintRows();
        clearPlacementRows();
        const uint32_t today = MM_Rando_ComputeProfileStamp();
        const bool matches = MM_Rando_ProfileStampMatches(frozen) != 0;
        const int classifiedNone = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen);
        const int classifiedOld = MM_Rando_ClassifyProfileForLoad(oldHalf.data(), oldHalf.size(), frozen);
        char names[256] = { 0 };
        int count = -1;
        const int restored =
            MM_Rando_RestoreProfileForLoad(oldHalf.data(), oldHalf.size(), frozen, names, sizeof(names), &count);
        const bool keyUnset = !Combo_CVarIsExplicitInt(modeRow.cvar) && hintKeysUnset() && placementKeysUnset();
        // The arrival of a pair with no half: its generation re-resolves the keys
        // against the stamp (ResolvePairedProfile's compare-or-stamp).
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        bool threw = false;
        uint32_t resolved = 0;
        try {
            resolved = Rando::Foreign::ResolvePairedProfile(true);
        } catch (const std::exception&) {
            threw = true;
        }
        const uint32_t resolvedMode = RANDO_SAVE_OPTIONS[RO_CLOCK_SHUFFLE_PROGRESSIVE];
        const bool resolvedHintsOff = hintRowsOff(RANDO_SAVE_OPTIONS);
        const bool resolvedPlacementAny = placementRowsAnywhere(RANDO_SAVE_OPTIONS);
        printf("[TEST] mm-paired-profile #1437 legacy: stamp %08X (today's keys %08X) matches %d; no half %d, old half "
               "%d, restore %d (%d key(s), mode/hint/placement keys unset %d); re-resolved %08X mode %u hints off %d "
               "placement any %d (threw %d)\n",
               (unsigned)frozen, (unsigned)today, matches ? 1 : 0, classifiedNone, classifiedOld, restored, count,
               keyUnset ? 1 : 0, (unsigned)resolved, (unsigned)resolvedMode, resolvedHintsOff ? 1 : 0,
               resolvedPlacementAny ? 1 : 0, threw ? 1 : 0);
        if (today == frozen || !matches || classifiedNone != RSBS_MM_PROFILE_LOAD_MATCHES ||
            classifiedOld != RSBS_MM_PROFILE_LOAD_MATCHES || restored != RSBS_MM_PROFILE_LOAD_MATCHES || count != 0 ||
            !keyUnset) {
            return Fail(102,
                        "a world created with Shuffle Time on and Time Progression unset before it shipped Ascending "
                        "no longer loads from a half that cannot restore it (matches %d, no half %d, old half %d, "
                        "restore %d)",
                        matches ? 1 : 0, classifiedNone, classifiedOld, restored);
        }
        if (threw || resolved != frozen || resolvedMode != RO_CLOCK_SHUFFLE_RANDOM || !resolvedHintsOff ||
            !resolvedPlacementAny) {
            return Fail(102,
                        "a pair created before #1437 with no half re-resolved mode %u, hint rows off %d, placement any "
                        "%d (digest %08X vs %08X, threw %d); its generation must keep Random, hints Off and placement "
                        "Anywhere",
                        (unsigned)resolvedMode, resolvedHintsOff ? 1 : 0, resolvedPlacementAny ? 1 : 0,
                        (unsigned)resolved, (unsigned)frozen, threw ? 1 : 0);
        }

        // Guards: the candidate is the unset key's old value and nothing else. An
        // explicit Ascending is a different world, and a world frozen in
        // Descending is not matched by the candidate (it supplies Random alone).
        CVarSetInteger(modeRow.cvar, RO_CLOCK_SHUFFLE_ASCENDING);
        const int explicitAscending = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen);
        CVarSetInteger(modeRow.cvar, RO_CLOCK_SHUFFLE_DESCENDING);
        const uint32_t descending = MM_Rando_ComputeProfileStamp();
        CVarClear(modeRow.cvar);
        const int descendingUnset = MM_Rando_ClassifyProfileForLoad(nullptr, 0, descending);
        if (explicitAscending != RSBS_MM_PROFILE_LOAD_UNRESTORABLE ||
            descendingUnset != RSBS_MM_PROFILE_LOAD_UNRESTORABLE) {
            return Fail(103,
                        "the pre-#1437 candidate matched a different world (Random stamp with an explicit Ascending: "
                        "%d; Descending stamp with the key unset: %d)",
                        explicitAscending, descendingUnset);
        }
        gComboCtx.mmProfileDigest = 0;
    }

    // ---- #1437: the restore compares Time Progression last ------------------
    // A default file (Shuffle Time off, the mode Random) loaded while the session
    // has Shuffle Time on and the mode unset. Putting Shuffle Time back makes the
    // unset mode resolve to Random again, so only Shuffle Time is written and
    // named, and the mode key stays unset (the next creation still gets
    // Ascending). RED when the mode is compared in the first pass: it is written
    // as an explicit Random and named in the load toast.
    {
        ClearAllOptionCVars();
        restampUnfrozenCarrier();
        const uint32_t frozen = MM_Rando_ComputeProfileStamp();
        gComboCtx.mmProfileDigest = frozen;
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        Rando::Foreign::ResolvePairedProfile(true);
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        CVarSetInteger(Rando::StaticData::Options[RO_CLOCK_SHUFFLE].cvar, RO_GENERIC_ON);
        char names[256] = { 0 };
        int count = 0;
        const int restored =
            MM_Rando_RestoreProfileForLoad(half.data(), half.size(), frozen, names, sizeof(names), &count);
        const bool keyUnset = !Combo_CVarIsExplicitInt(modeRow.cvar);
        const uint32_t after = MM_Rando_ComputeProfileStamp();
        printf("[TEST] mm-paired-profile #1437: default file loaded with Shuffle Time on: restore %d (%d key(s): %s), "
               "mode key unset %d, stamp %08X vs frozen %08X\n",
               restored, count, names, keyUnset ? 1 : 0, (unsigned)after, (unsigned)frozen);
        if (restored != RSBS_MM_PROFILE_LOAD_RESTORED || count != 1 || !keyUnset || after != frozen) {
            return Fail(104,
                        "loading a default file while Shuffle Time was on restored %d key(s) (%s), mode key unset %d: "
                        "Time Progression was written for nothing",
                        count, names, keyUnset ? 1 : 0);
        }
        gComboCtx.mmProfileDigest = 0;
    }

    // ---- #1439: a world made before MM's hints shipped on loads where it did ---
    // Created with the hint rows never touched, so its stamp folds their old
    // default, Off, where today's unset keys resolve on. A half that can say so is
    // restored (the rows are written Off, as the release note says). One that
    // cannot (none before K11, or written before #1101) must still match with the
    // keys as the player left them, as #1437's world does above, and a generation
    // against the stamp keeps the rows Off. RED without the pre-#1439 candidate:
    // both classify UNRESTORABLE (the file select refuses the slot) and the
    // re-resolution throws.
    {
        ClearAllOptionCVars();
        // The stamp a creation before #1439 made from unset keys, spelled out only
        // to compute it.
        setHintRows(RO_GENERIC_OFF);
        setPlacementRows(RO_DUNGEON_ITEM_ANYWHERE);
        restampUnfrozenCarrier();
        const uint32_t frozen = MM_Rando_ComputeProfileStamp();
        gComboCtx.mmProfileDigest = frozen;
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        Rando::Foreign::ResolvePairedProfile(true);
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        // The same half aged into one written before #1101.
        gSaveContext.save.shipSaveInfo.rando.randoSaveExcludedChecks[4] = 0xFF;
        std::vector<uint8_t> oldHalf(sizeof(SaveContext));
        memcpy(oldHalf.data(), &gSaveContext, sizeof(SaveContext));
        clearHintRows(); // the keys as the player left them
        clearPlacementRows();
        const uint32_t today = MM_Rando_ComputeProfileStamp();
        const bool matches = MM_Rando_ProfileStampMatches(frozen) != 0;
        const int classifiedNone = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen);
        const int classifiedOld = MM_Rando_ClassifyProfileForLoad(oldHalf.data(), oldHalf.size(), frozen);
        char names[256] = { 0 };
        int count = -1;
        const int restoredOld =
            MM_Rando_RestoreProfileForLoad(oldHalf.data(), oldHalf.size(), frozen, names, sizeof(names), &count);
        const bool keysUnset = hintKeysUnset() && placementKeysUnset();
        // The arrival of a pair with no half: its generation re-resolves the keys
        // against the stamp (ResolvePairedProfile's compare-or-stamp).
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        bool threw = false;
        uint32_t resolved = 0;
        try {
            resolved = Rando::Foreign::ResolvePairedProfile(true);
        } catch (const std::exception&) {
            threw = true;
        }
        const bool resolvedHintsOff = hintRowsOff(RANDO_SAVE_OPTIONS);
        const bool resolvedPlacementAny = placementRowsAnywhere(RANDO_SAVE_OPTIONS);
        printf("[TEST] mm-paired-profile #1439 legacy: stamp %08X (today's keys %08X) matches %d; no half %d, old half "
               "%d, restore %d (%d key(s), keys unset %d); re-resolved %08X hints off %d placement any %d (threw %d)\n",
               (unsigned)frozen, (unsigned)today, matches ? 1 : 0, classifiedNone, classifiedOld, restoredOld, count,
               keysUnset ? 1 : 0, (unsigned)resolved, resolvedHintsOff ? 1 : 0, resolvedPlacementAny ? 1 : 0,
               threw ? 1 : 0);
        if (today == frozen || !matches || classifiedNone != RSBS_MM_PROFILE_LOAD_MATCHES ||
            classifiedOld != RSBS_MM_PROFILE_LOAD_MATCHES || restoredOld != RSBS_MM_PROFILE_LOAD_MATCHES ||
            count != 0 || !keysUnset) {
            return Fail(105,
                        "a world created before MM's hints shipped on no longer loads from a half that cannot restore "
                        "it (today's stamp moved %d, matches %d, no half %d, old half %d, restore %d)",
                        today != frozen ? 1 : 0, matches ? 1 : 0, classifiedNone, classifiedOld, restoredOld);
        }
        if (threw || resolved != frozen || !resolvedHintsOff || !resolvedPlacementAny) {
            return Fail(105,
                        "a pair created before #1439 with no half re-resolved hint rows off %d, placement any %d "
                        "(digest %08X vs %08X, threw %d); its generation must keep hints Off and placement Anywhere",
                        resolvedHintsOff ? 1 : 0, resolvedPlacementAny ? 1 : 0, (unsigned)resolved, (unsigned)frozen,
                        threw ? 1 : 0);
        }

        // Guards: the candidate is the unset keys' old value and nothing else. An
        // explicit On in every hint key is a different world, and a world frozen
        // with one hint row on is not matched by the candidate with the keys unset
        // (it supplies Off alone).
        setHintRows(RO_GENERIC_ON);
        const int explicitOn = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen);
        setHintRows(RO_GENERIC_OFF);
        CVarSetInteger(Rando::StaticData::Options[RO_HINTS_GOSSIP_STONES].cvar, RO_GENERIC_ON);
        const uint32_t oneOn = MM_Rando_ComputeProfileStamp();
        clearHintRows();
        const int oneOnUnset = MM_Rando_ClassifyProfileForLoad(nullptr, 0, oneOn);
        if (explicitOn != RSBS_MM_PROFILE_LOAD_UNRESTORABLE || oneOnUnset != RSBS_MM_PROFILE_LOAD_UNRESTORABLE) {
            return Fail(106,
                        "the pre-#1439 candidate matched a different world (hints-Off stamp with every key On: %d; "
                        "one-row-On stamp with the keys unset: %d)",
                        explicitOn, oneOnUnset);
        }

        // A half that can say so is restored, not matched: the candidate is asked
        // only when the half cannot. The five hint rows that resolve on today are
        // written Off, Purchaseable Gossip Hints (Off in both) is not, the four
        // placement rows that resolve Own Dungeon / Vanilla today are written
        // Anywhere, and the stamp then matches today's rules. RED if the candidate
        // ran first: the load would match, write nothing and leave the rows at
        // today's defaults.
        const int classifiedNew = MM_Rando_ClassifyProfileForLoad(half.data(), half.size(), frozen);
        names[0] = '\0';
        count = -1;
        const int restoredNew =
            MM_Rando_RestoreProfileForLoad(half.data(), half.size(), frozen, names, sizeof(names), &count);
        bool rowsWrittenOff = true;
        for (const RandoOptionId id : kHintRows) {
            const bool expectWritten = id != RO_HINTS_PURCHASEABLE;
            const auto& row = Rando::StaticData::Options[id];
            if (Combo_CVarIsExplicitInt(row.cvar) != expectWritten ||
                (expectWritten && CVarGetInteger(row.cvar, RO_GENERIC_ON) != RO_GENERIC_OFF)) {
                rowsWrittenOff = false;
            }
        }
        bool placementWrittenAnywhere = true;
        for (const RandoOptionId id : kPlacementRows) {
            const auto& row = Rando::StaticData::Options[id];
            if (!Combo_CVarIsExplicitInt(row.cvar) ||
                CVarGetInteger(row.cvar, RO_DUNGEON_ITEM_VANILLA) != RO_DUNGEON_ITEM_ANYWHERE) {
                placementWrittenAnywhere = false;
            }
        }
        const uint32_t after = MM_Rando_ComputeProfileStamp();
        printf("[TEST] mm-paired-profile #1439: restorable half: classified %d, restore %d (%d key(s): %s), rows "
               "written Off %d, placement written Anywhere %d, stamp %08X vs frozen %08X\n",
               classifiedNew, restoredNew, count, names, rowsWrittenOff ? 1 : 0, placementWrittenAnywhere ? 1 : 0,
               (unsigned)after, (unsigned)frozen);
        if (classifiedNew != RSBS_MM_PROFILE_LOAD_RESTORABLE || restoredNew != RSBS_MM_PROFILE_LOAD_RESTORED ||
            count != 9 || !rowsWrittenOff || !placementWrittenAnywhere || after != frozen) {
            return Fail(107,
                        "a world created before MM's hints shipped on, with a half that records them, was not "
                        "restored (classified %d, restore %d, %d key(s): %s; stamp %08X vs %08X)",
                        classifiedNew, restoredNew, count, names, (unsigned)after, (unsigned)frozen);
        }
        clearHintRows();
        clearPlacementRows();
        gComboCtx.mmProfileDigest = 0;
    }

    // ---- #1548: a world made after #1439 and before #1548 loads where it did ---
    {
        ClearAllOptionCVars();
        setPlacementRows(RO_DUNGEON_ITEM_ANYWHERE);
        restampUnfrozenCarrier();
        const uint32_t frozen = MM_Rando_ComputeProfileStamp();
        gComboCtx.mmProfileDigest = frozen;
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        Rando::Foreign::ResolvePairedProfile(true);
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        gSaveContext.save.shipSaveInfo.rando.randoSaveExcludedChecks[4] = 0xFF;
        std::vector<uint8_t> oldHalf(sizeof(SaveContext));
        memcpy(oldHalf.data(), &gSaveContext, sizeof(SaveContext));
        clearPlacementRows();
        const uint32_t today = MM_Rando_ComputeProfileStamp();
        const bool matches = MM_Rando_ProfileStampMatches(frozen) != 0;
        const int classifiedNone = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen);
        const int classifiedOld = MM_Rando_ClassifyProfileForLoad(oldHalf.data(), oldHalf.size(), frozen);
        char names[256] = { 0 };
        int count = -1;
        const int restoredOld =
            MM_Rando_RestoreProfileForLoad(oldHalf.data(), oldHalf.size(), frozen, names, sizeof(names), &count);
        const bool keysUnset = placementKeysUnset();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        bool threw = false;
        uint32_t resolved = 0;
        try {
            resolved = Rando::Foreign::ResolvePairedProfile(true);
        } catch (const std::exception&) {
            threw = true;
        }
        const bool resolvedPlacementAny = placementRowsAnywhere(RANDO_SAVE_OPTIONS);
        printf("[TEST] mm-paired-profile #1548 legacy: stamp %08X (today's keys %08X) matches %d; no half %d, old half "
               "%d, restore %d (%d key(s), keys unset %d); re-resolved %08X placement any %d (threw %d)\n",
               (unsigned)frozen, (unsigned)today, matches ? 1 : 0, classifiedNone, classifiedOld, restoredOld, count,
               keysUnset ? 1 : 0, (unsigned)resolved, resolvedPlacementAny ? 1 : 0, threw ? 1 : 0);
        if (today == frozen || !matches || classifiedNone != RSBS_MM_PROFILE_LOAD_MATCHES ||
            classifiedOld != RSBS_MM_PROFILE_LOAD_MATCHES || restoredOld != RSBS_MM_PROFILE_LOAD_MATCHES ||
            count != 0 || !keysUnset) {
            return Fail(110,
                        "a world created before #1548's placement defaults no longer loads from a half that cannot "
                        "restore it (today's stamp moved %d, matches %d, no half %d, old half %d, restore %d)",
                        today != frozen ? 1 : 0, matches ? 1 : 0, classifiedNone, classifiedOld, restoredOld);
        }
        if (threw || resolved != frozen || !resolvedPlacementAny) {
            return Fail(110,
                        "a pair created before #1548 with no half re-resolved placement any %d (digest %08X vs %08X, "
                        "threw %d); its generation must keep all four Anywhere",
                        resolvedPlacementAny ? 1 : 0, (unsigned)resolved, (unsigned)frozen, threw ? 1 : 0);
        }

        // Guards: explicit non-Anywhere placement is a different world, and a
        // stamp with Small Keys Vanilla (not legacy all-Anywhere) does not match
        // unset keys.
        CVarSetInteger(Rando::StaticData::Options[RO_PLACEMENT_BOSS_KEYS].cvar, RO_DUNGEON_ITEM_OWN_DUNGEON);
        const int explicitBossOwn = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen);
        setPlacementRows(RO_DUNGEON_ITEM_ANYWHERE);
        CVarSetInteger(Rando::StaticData::Options[RO_PLACEMENT_SMALL_KEYS].cvar, RO_DUNGEON_ITEM_VANILLA);
        const uint32_t smallVanilla = MM_Rando_ComputeProfileStamp();
        clearPlacementRows();
        const int smallVanillaUnset = MM_Rando_ClassifyProfileForLoad(nullptr, 0, smallVanilla);
        if (explicitBossOwn != RSBS_MM_PROFILE_LOAD_UNRESTORABLE ||
            smallVanillaUnset != RSBS_MM_PROFILE_LOAD_UNRESTORABLE) {
            return Fail(111,
                        "the pre-#1548 candidate matched a different world (explicit Boss Own: %d; Small Keys Vanilla "
                        "unset: %d)",
                        explicitBossOwn, smallVanillaUnset);
        }

        const int classifiedNew = MM_Rando_ClassifyProfileForLoad(half.data(), half.size(), frozen);
        names[0] = '\0';
        count = -1;
        const int restoredNew =
            MM_Rando_RestoreProfileForLoad(half.data(), half.size(), frozen, names, sizeof(names), &count);
        bool placementWrittenAnywhere = true;
        for (const RandoOptionId id : kPlacementRows) {
            const auto& row = Rando::StaticData::Options[id];
            if (!Combo_CVarIsExplicitInt(row.cvar) ||
                CVarGetInteger(row.cvar, RO_DUNGEON_ITEM_VANILLA) != RO_DUNGEON_ITEM_ANYWHERE) {
                placementWrittenAnywhere = false;
            }
        }
        const uint32_t after = MM_Rando_ComputeProfileStamp();
        if (classifiedNew != RSBS_MM_PROFILE_LOAD_RESTORABLE || restoredNew != RSBS_MM_PROFILE_LOAD_RESTORED ||
            count != 4 || !placementWrittenAnywhere || after != frozen) {
            return Fail(112,
                        "a pre-#1548 world with a restorable half was not restored (classified %d, restore %d, %d "
                        "key(s): %s; stamp %08X vs %08X)",
                        classifiedNew, restoredNew, count, names, (unsigned)after, (unsigned)frozen);
        }
        clearPlacementRows();
        gComboCtx.mmProfileDigest = 0;
    }

    // Leave global state clean for whatever runs next.
    ClearAllOptionCVars();
    CVarClear("gRando.ExcludedChecks");
    memset(&gSaveContext, 0, sizeof(gSaveContext));
    ComboContext_Init();
    Context_SetCurrentGame(prevGame);

    printf("[TEST] PASS: the paired profile derives MM's Logic from [Both Games] Logic, freezes at creation, keeps a "
           "pre-#1367 world's own Logic, refuses divergence without self-healing, and its widened digest moves with "
           "every generation input\n");
    return 0;
}

// ============================================================================
// mm-shared-song-row-coupled (#1587 stage A)
// ============================================================================
//
// Under the Shared Sun's Song or Shared Saria's Song rule MM's own row for the song
// resolves ON in a paired profile (Foreign.cpp, ResolveProfileValues step 2d),
// derived from the rule KEYS and never written to MM's key, and only while the rule
// is offered (#1587 question 4; both are offered in production since #1587 stage C).
// Drives the real ResolvePairedProfile, the creation stamp and the load's probe and
// restore over a zeroed MM SaveContext. Every leg but (c), (c') and (h) runs under
// Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_ALL), restored on every return.
//
//  (a) a rule key on, MM's key unset: the half holds 1, the stamp moves and the
//      creation stamp agrees. RED if step 2d is removed.
//  (b) both rules off, MM's own keys unset: 0 and the default digest. RED if 2d
//      forces unconditionally.
//  (c) not offered (the TEST ONLY level RSBS_XITEM2_REVEAL_SUN_SARIA_HIDDEN, the mask
//      before #1587 stage C), keys on: 0 and the default digest. RED if the Offered
//      gate (Combo_SharedSongForcesMMRowIn) is dropped.
//  (c') the production mask, keys on: both rows 1 and (a)'s both-rules digest. RED if
//      the two bits go back into RSBS_XITEM2_HIDDEN.
//  (h) DefaultWorldUnmoved: keys unset, at the pre-stage-C level and on the production
//      mask: the default digest, rows 0/0 and the resolved word 0, the stamp inputs
//      the reveal could move. RED if 2d forces without the word's bit.
//  (d) MM's own key is never written by (a)-(g).
//  (e) a half made with both rules off matches with the rules off.
//  (f) a stale frozen record: frozen rule-on with the keys off folds 0, frozen
//      rule-off with the keys on folds 1. RED if 2d reads the record first.
//  (g) the load: nothing frozen, keys on, a rule-on half's restore answers MATCHES
//      and writes no MM key (RED for a frozen-record read, F1 of the stage A design);
//      the probe with the keys off answers MATCHES at the file's word and RESTORABLE
//      without it, and leaves no override behind (RED if the word is not carried into
//      sClassifyRules2Override).
//  (i) #1587 stage D: a rule off and MM's own key at 1: the row resolves 1 (the
//      author's value, MM's own unshared copy), the digest moves, the creation stamp
//      agrees and the key is untouched. RED if a row's liveness goes back to PARTIAL.
//  (j) LoadOldFileKeepsRules (#1587 stage D): a file made before stage D (rows frozen
//      off) loads and arrives with MM's Sun's Song key at 1: the arrival compare, the
//      no-half probe and a no-half generation match through
//      ProfileEra::PreUnsharedMMSongs and keep rows 0/0, and the .redsave restore
//      puts the key back to 0, naming the row; a stage D world made with the key on
//      never matches with it off, and a pre-stage-D Shared Sun's Song file keeps its
//      forced row only at its own rules word. RED if the era leaves kOlderProfileEras.
//  (k) LoadOldFileKeepsChildWallet (#1702 C3): the same routes for MM's own Shuffle
//      Child's Wallet key at 1 over a file made before C3 (row 0): matched through
//      ProfileEra::PreMMChildWallet, restored to 0 from its half; a C3 world made with
//      the key on never matches with it off. RED if the era leaves kOlderProfileEras.
//  (l) LoadOldFileKeepsTycoonWallet (#1702 C4): the same routes for MM's own Tycoon's
//      Wallet key at 1 over a file made before C4 (row 0): matched through
//      ProfileEra::PreMMTycoonWallet, restored to 0 from its half; a C4 world made with
//      the key on never matches with it off. RED if the era leaves kOlderProfileEras.
//  (m) #1702 C5: the Shared Child's Wallet key on, MM's own Shuffle Child's Wallet key
//      unset: on the production mask the row resolves 1 (step 2e), the digest moves,
//      MM_Rando_ResolveOwnChildWalletShuffle answers 1 and MM's key stays unset; at
//      the pre-C5 test level (RSBS_XITEM2_REVEAL_CHILD_WALLET_HIDDEN) the row is 0 and
//      the digest the default one; with the key off again, the load's classify at the
//      file's word matches the rule-on half. RED if step 2e is removed (row 0), forces
//      without the Offered clause (row 1 at the pre-C5 level), or the classify drops
//      the file's word.
//  (n) LoadOldFileKeepsStartingChildWallet (#1900): (l)'s routes for MM's Start With
//      Child's Wallet key at 1 over a file made before #1900 with MM's own Shuffle
//      Child's Wallet on (slot 0): matched through ProfileEra::PreMMStartingChildWallet,
//      restored to 0 from its half; a #1900 world made with the key on never matches
//      with it off; and a #1900 file (both rows on) loaded with the session's Shuffle
//      Child's Wallet off names that row alone. RED if the era leaves
//      kOlderProfileEras, or the restore compares the row before Shuffle Child's
//      Wallet is put back (two rows named).
//  (o) #1900's lock (ResolveProfileValues step 4): the start key on with MM's shuffle
//      off resolves 0 and the default digest; under the Shared Child's Wallet rule it
//      resolves 0 and the digest the start key unset gives, and 1 at the pre-C5 level
//      (rule not offered); MM_Rando_ResolveOwnChildWalletShuffle answers 0 for a
//      started wallet and 1 for a found one. RED if step 4's shuffle clause or rule
//      clause is dropped, or the marker question ignores the start.
namespace {

struct SsrcSong {
    RandoOptionId row;
    uint32_t bit;
    const char* key;
    const char* name;
};

const SsrcSong kSsrcSongs[2] = {
    { RO_SHUFFLE_SONG_SUN, RSBS_XITEM2_SHARED_SONG_SUN, RSBS_CVAR_COMBO_RANDO_SHARED_SONG_SUN, "Sun's Song" },
    { RO_SHUFFLE_SONG_SARIA, RSBS_XITEM2_SHARED_SONG_SARIAS, RSBS_CVAR_COMBO_RANDO_SHARED_SONG_SARIAS,
      "Saria's Song" },
};

void SsrcCarrier() {
    ComboContext_Init();
    gComboCtx.sourceIsRando = true;
    gComboCtx.sharedRandoSeed = 0xC0FFEE11u;
    gComboCtx.sharedRandoSettingsHash = 0x5EED0411u;
}

void SsrcFreezeRules2(uint32_t rules2) {
    ComboSettingsRecord rec;
    Combo_ComboSettingsDefaults(&rec);
    Combo_FreezeComboSettingsEx2(&rec, NULL, rules2);
}

void SsrcSetKeys(bool sun, bool saria) {
    if (sun) {
        CVarSetInteger(kSsrcSongs[0].key, 1);
    } else {
        CVarClear(kSsrcSongs[0].key);
    }
    if (saria) {
        CVarSetInteger(kSsrcSongs[1].key, 1);
    } else {
        CVarClear(kSsrcSongs[1].key);
    }
}

bool SsrcMMKeysUnset() {
    return !Combo_CVarIsExplicitInt(Rando::StaticData::Options[RO_SHUFFLE_SONG_SUN].cvar) &&
           !Combo_CVarIsExplicitInt(Rando::StaticData::Options[RO_SHUFFLE_SONG_SARIA].cvar);
}

/** ResolvePairedProfile(true); the two rows in @p sun / @p saria; 0 when it threw. */
uint32_t SsrcResolve(uint32_t* sun, uint32_t* saria) {
    uint32_t digest = 0;
    try {
        digest = Rando::Foreign::ResolvePairedProfile(true);
    } catch (const std::exception&) {
        digest = 0;
    }
    *sun = RANDO_SAVE_OPTIONS[RO_SHUFFLE_SONG_SUN];
    *saria = RANDO_SAVE_OPTIONS[RO_SHUFFLE_SONG_SARIA];
    return digest;
}

int SsrcRunLegs() {
    const uint32_t both = RSBS_XITEM2_SHARED_SONG_SUN | RSBS_XITEM2_SHARED_SONG_SARIAS;
    uint32_t sun = 0;
    uint32_t saria = 0;

    // ---- (b) both rules off --------------------------------------------------
    SsrcSetKeys(false, false);
    SsrcCarrier();
    const uint32_t defaultDigest = SsrcResolve(&sun, &saria);
    if (defaultDigest == 0 || sun != 0 || saria != 0) {
        return Fail(300, "(b) rules off: digest %08X, Sun's row %u, Saria's row %u (want non-zero, 0, 0)",
                    (unsigned)defaultDigest, (unsigned)sun, (unsigned)saria);
    }

    // ---- (a) each rule alone, then both --------------------------------------
    uint32_t songDigest[2] = { 0, 0 };
    for (int i = 0; i < 2; i++) {
        SsrcSetKeys(i == 0, i == 1);
        SsrcCarrier();
        songDigest[i] = SsrcResolve(&sun, &saria);
        const uint32_t own = i == 0 ? sun : saria;
        const uint32_t other = i == 0 ? saria : sun;
        const uint32_t stamp = MM_Rando_ComputeProfileStamp();
        printf("[TEST] mm-shared-song-row-coupled (a) Shared %s on: rows %u/%u, digest %08X (default %08X), "
               "creation stamp %08X\n",
               kSsrcSongs[i].name, (unsigned)sun, (unsigned)saria, (unsigned)songDigest[i], (unsigned)defaultDigest,
               (unsigned)stamp);
        if (own != (uint32_t)RO_GENERIC_YES || other != 0) {
            return Fail(301,
                        "(a) Shared %s on: its row resolved to %u and the other to %u (want 1 and 0): step 2d of "
                        "ResolveProfileValues does not force MM's own row",
                        kSsrcSongs[i].name, (unsigned)own, (unsigned)other);
        }
        if (songDigest[i] == 0 || songDigest[i] == defaultDigest || stamp != songDigest[i]) {
            return Fail(302,
                        "(a) Shared %s on: digest %08X, default %08X, creation stamp %08X (want a moved digest the "
                        "creation stamp agrees with)",
                        kSsrcSongs[i].name, (unsigned)songDigest[i], (unsigned)defaultDigest, (unsigned)stamp);
        }
        if (!SsrcMMKeysUnset()) {
            return Fail(303, "(d) Shared %s on: MM's own row key was written", kSsrcSongs[i].name);
        }
    }
    SsrcSetKeys(true, true);
    SsrcCarrier();
    const uint32_t bothDigest = SsrcResolve(&sun, &saria);
    if (sun != 1 || saria != 1 || bothDigest == songDigest[0] || bothDigest == songDigest[1] ||
        bothDigest == defaultDigest) {
        return Fail(304, "(a) both rules on: rows %u/%u, digest %08X (each alone %08X/%08X, default %08X)",
                    (unsigned)sun, (unsigned)saria, (unsigned)bothDigest, (unsigned)songDigest[0],
                    (unsigned)songDigest[1], (unsigned)defaultDigest);
    }

    // ---- (c) not offered: the mask before #1587 stage C forces nothing --------
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_SUN_SARIA_HIDDEN);
    SsrcCarrier();
    const uint32_t hiddenDigest = SsrcResolve(&sun, &saria);
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_ALL);
    if (sun != 0 || saria != 0 || hiddenDigest != defaultDigest) {
        return Fail(305,
                    "(c) both keys on but the rules hidden (the pre-stage-C level): rows %u/%u, digest %08X (default "
                    "%08X): a rule that is not offered forced MM's row (#1587 question 4)",
                    (unsigned)sun, (unsigned)saria, (unsigned)hiddenDigest, (unsigned)defaultDigest);
    }

    // ---- (c') the production mask offers both since #1587 stage C -------------
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE);
    SsrcCarrier();
    const uint32_t prodDigest = SsrcResolve(&sun, &saria);
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_ALL);
    if (sun != 1 || saria != 1 || prodDigest != bothDigest) {
        return Fail(314,
                    "(c') both keys on, production mask: rows %u/%u, digest %08X (want 1/1 and %08X): the two rules "
                    "are not offered in production (#1587 stage C)",
                    (unsigned)sun, (unsigned)saria, (unsigned)prodDigest, (unsigned)bothDigest);
    }

    // ---- (h) DefaultWorldUnmoved: with both keys unset the reveal moves nothing --
    // At the mask before #1587 stage C and at the production mask: MM's digest is
    // the rules-off default, both rows 0 and the resolved second word 0. Those are
    // the stamp inputs this stage could move: the fingerprint is a pure function
    // of them (Combo_ComputeComboSettingsHashEx2), and with the word 0 it folds no
    // second-word term, which SharedSunSariaRule leg 4 and RulesOffGoldensUnchanged
    // pin over fixed inputs; a generated default world's placements are pinned by
    // GoldenSeedDigestDefault and GoldenPairedAttemptDigest.
    {
        SsrcSetKeys(false, false);
        const int levels[2] = { RSBS_XITEM2_REVEAL_SUN_SARIA_HIDDEN, RSBS_XITEM2_REVEAL_NONE };
        for (int l = 0; l < 2; l++) {
            Combo_ComboItemRules2RevealForTest(levels[l]);
            SsrcCarrier();
            const uint32_t digest = SsrcResolve(&sun, &saria);
            const uint32_t word = Combo_ResolveComboItemRules2();
            printf("[TEST] mm-shared-song-row-coupled (h) keys unset at reveal level %d: rows %u/%u, digest %08X "
                   "(default %08X), word %08X\n",
                   levels[l], (unsigned)sun, (unsigned)saria, (unsigned)digest, (unsigned)defaultDigest,
                   (unsigned)word);
            if (sun != 0 || saria != 0 || digest != defaultDigest || word != 0u) {
                Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_ALL);
                return Fail(315,
                            "(h) keys unset at reveal level %d: rows %u/%u, digest %08X (default %08X), word %08X: a "
                            "default world moved",
                            levels[l], (unsigned)sun, (unsigned)saria, (unsigned)digest, (unsigned)defaultDigest,
                            (unsigned)word);
            }
        }
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_ALL);
    }

    // ---- (f) a stale frozen record never decides ----------------------------
    SsrcSetKeys(false, false);
    SsrcCarrier();
    SsrcFreezeRules2(both); // the last file's record, still resident
    const uint32_t staleOnDigest = SsrcResolve(&sun, &saria);
    if (sun != 0 || saria != 0 || staleOnDigest != defaultDigest) {
        return Fail(306,
                    "(f) record frozen rule-on, keys off: rows %u/%u, digest %08X (default %08X): the resolution "
                    "read the frozen record, not the keys",
                    (unsigned)sun, (unsigned)saria, (unsigned)staleOnDigest, (unsigned)defaultDigest);
    }
    SsrcSetKeys(true, true);
    SsrcCarrier();
    SsrcFreezeRules2(0u);
    const uint32_t staleOffDigest = SsrcResolve(&sun, &saria);
    if (sun != 1 || saria != 1 || staleOffDigest != bothDigest) {
        return Fail(307, "(f) record frozen rule-off, keys on: rows %u/%u, digest %08X (want %08X)", (unsigned)sun,
                    (unsigned)saria, (unsigned)staleOffDigest, (unsigned)bothDigest);
    }

    // ---- (e) a half made with the rules off matches with them off -----------
    {
        SsrcSetKeys(false, false);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t frozen = SsrcResolve(&sun, &saria);
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        ComboContext_Init();
        const int atKeys =
            MM_Rando_ClassifyProfileForLoadAtFileRules(half.data(), half.size(), frozen, -1, -1, -1, -1, -1);
        const int atWord =
            MM_Rando_ClassifyProfileForLoadAtFileRules(half.data(), half.size(), frozen, -1, -1, -1, -1, 0);
        if (frozen != defaultDigest || atKeys != RSBS_MM_PROFILE_LOAD_MATCHES ||
            atWord != RSBS_MM_PROFILE_LOAD_MATCHES) {
            return Fail(308,
                        "(e) a rules-off half (%08X, default %08X) classified %d at the keys and %d at its word 0 "
                        "(want MATCHES for both)",
                        (unsigned)frozen, (unsigned)defaultDigest, atKeys, atWord);
        }
    }

    // ---- (g) the load --------------------------------------------------------
    {
        SsrcSetKeys(true, true);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t frozen = SsrcResolve(&sun, &saria);
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        if (frozen != bothDigest || sun != 1 || saria != 1) {
            return Fail(309, "(g) the rule-on half was not made with both rows on (%u/%u, %08X vs %08X)",
                        (unsigned)sun, (unsigned)saria, (unsigned)frozen, (unsigned)bothDigest);
        }

        // A cold boot: nothing frozen, and the rules restore has put the file's keys back.
        ComboContext_Init();
        char names[256] = { 0 };
        int count = -1;
        const int restored =
            MM_Rando_RestoreProfileForLoad(half.data(), half.size(), frozen, names, sizeof(names), &count);
        printf("[TEST] mm-shared-song-row-coupled (g) cold-boot restore of a rule-on half: %d (%d key(s): %s)\n",
               restored, count, names);
        if (restored != RSBS_MM_PROFILE_LOAD_MATCHES || count != 0 || !SsrcMMKeysUnset()) {
            return Fail(310,
                        "(g) nothing frozen, rule keys on: the restore of a rule-on half answered %d with %d key(s) "
                        "written ('%s'), want MATCHES and none: the row is not read from the keys",
                        restored, count, names);
        }

        // The file-select probe runs BEFORE the rules restore: the keys are off.
        SsrcSetKeys(false, false);
        const int atWord = MM_Rando_ClassifyProfileForLoadAtFileRules(half.data(), half.size(), frozen, -1, -1, -1,
                                                                       -1, (int64_t)both);
        const int atKeys =
            MM_Rando_ClassifyProfileForLoadAtFileRules(half.data(), half.size(), frozen, -1, -1, -1, -1, -1);
        const int after = MM_Rando_ClassifyProfileForLoad(half.data(), half.size(), frozen);
        printf("[TEST] mm-shared-song-row-coupled (g) probe with the keys off: at the file's word %d, at the keys %d, "
               "after %d\n",
               atWord, atKeys, after);
        if (atWord != RSBS_MM_PROFILE_LOAD_MATCHES) {
            return Fail(311,
                        "(g) the probe at the file's second word answered %d, want MATCHES: step 2d does not read "
                        "sClassifyRules2Override",
                        atWord);
        }
        if (atKeys != RSBS_MM_PROFILE_LOAD_RESTORABLE || after != RSBS_MM_PROFILE_LOAD_RESTORABLE) {
            return Fail(312,
                        "(g) at the keys the probe answered %d and afterwards %d, want RESTORABLE for both (the leg "
                        "above would be vacuous, or the override leaked)",
                        atKeys, after);
        }
        if (!SsrcMMKeysUnset()) {
            return Fail(313, "(g) the probe or the restore wrote MM's own row key");
        }
    }

    // ---- (i) #1587 stage D: with the rule off, MM's own row is the author's ---
    // Both rows are LIVE: a paired profile reads MM's own key, so a key at 1 with
    // its rule off resolves 1 (MM's own unshared copy), the digest moves, the
    // creation stamp agrees, and the key is left as the author set it. RED if either
    // row's liveness goes back to PARTIAL (step 1a would reset it to 0).
    for (int i = 0; i < 2; i++) {
        if (MM_RandoOptionsUi_RowIsPartial((uint16_t)kSsrcSongs[i].row) != 0) {
            return Fail(316, "(i) MM's %s row is still PARTIAL (#1587 stage D makes it LIVE)", kSsrcSongs[i].name);
        }
        SsrcSetKeys(false, false);
        CVarSetInteger(Rando::StaticData::Options[kSsrcSongs[i].row].cvar, RO_GENERIC_YES);
        SsrcCarrier();
        const uint32_t digest = SsrcResolve(&sun, &saria);
        const uint32_t stamp = MM_Rando_ComputeProfileStamp();
        const uint32_t own = i == 0 ? sun : saria;
        const uint32_t other = i == 0 ? saria : sun;
        const bool keyKept = Combo_CVarIsExplicitInt(Rando::StaticData::Options[kSsrcSongs[i].row].cvar) &&
                             CVarGetInteger(Rando::StaticData::Options[kSsrcSongs[i].row].cvar, 0) == RO_GENERIC_YES;
        CVarClear(Rando::StaticData::Options[kSsrcSongs[i].row].cvar);
        printf("[TEST] mm-shared-song-row-coupled (i) rule off, MM's own %s key 1: rows %u/%u, digest %08X (default "
               "%08X), creation stamp %08X\n",
               kSsrcSongs[i].name, (unsigned)sun, (unsigned)saria, (unsigned)digest, (unsigned)defaultDigest,
               (unsigned)stamp);
        if (own != (uint32_t)RO_GENERIC_YES || other != 0 || digest == 0 || digest == defaultDigest ||
            stamp != digest || !keyKept) {
            return Fail(317,
                        "(i) rule off, MM's own %s key 1: its row %u, the other %u, digest %08X (default %08X), stamp "
                        "%08X, key kept %d (want 1, 0, a moved digest the stamp agrees with, the key untouched)",
                        kSsrcSongs[i].name, (unsigned)own, (unsigned)other, (unsigned)digest, (unsigned)defaultDigest,
                        (unsigned)stamp, keyKept ? 1 : 0);
        }
    }

    // ---- (j) LoadOldFileKeepsRules (#1587 stage D) ---------------------------
    // A file made before stage D froze both rows off whatever MM's key held (step 1a
    // reset the PARTIAL rows), so its stamp is the default one even when its key was
    // 1. Loaded or arriving with that key at 1, every route keeps the file's rules:
    // the arrival gate (c) and a probe or generation with no half (d), (e) match
    // through ProfileEra::PreUnsharedMMSongs, and a .redsave with its half (a) is
    // restored from the half, writing 0 back into the key. RED if
    // ProfileEra::PreUnsharedMMSongs is taken out of kOlderProfileEras (routes c, d
    // and e refuse the file).
    {
        const char* const sunKey = Rando::StaticData::Options[kSsrcSongs[0].row].cvar;
        SsrcSetKeys(false, false);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t frozen = SsrcResolve(&sun, &saria);
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        if (frozen != defaultDigest || sun != 0 || saria != 0) {
            return Fail(318, "(j) the pre-stage-D stamp is not the default one (%08X vs %08X, rows %u/%u)",
                        (unsigned)frozen, (unsigned)defaultDigest, (unsigned)sun, (unsigned)saria);
        }

        // An explicit 0 is today's resolution: nothing to keep.
        CVarSetInteger(sunKey, 0);
        const int zeroMatches = MM_Rando_ProfileStampMatches(frozen);
        const int zeroProbe = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen);
        if (zeroMatches != 1 || zeroProbe != RSBS_MM_PROFILE_LOAD_MATCHES) {
            return Fail(319, "(j) MM's Sun's Song key 0: the arrival compare answered %d and the probe %d (want 1 and "
                             "MATCHES)",
                        zeroMatches, zeroProbe);
        }

        // The key at 1: today's resolution folds the row on, so only the era matches.
        CVarSetInteger(sunKey, RO_GENERIC_YES);
        SsrcCarrier();
        const int arrival = MM_Rando_ProfileStampMatches(frozen);                      // route (c)
        const int probe = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen);        // route (d)
        const int probeAtWord = MM_Rando_ClassifyProfileForLoadAtFileRules(nullptr, 0, frozen, -1, -1, -1, -1, 0);
        gComboCtx.mmProfileDigest = frozen;                                           // route (e)
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t generated = SsrcResolve(&sun, &saria);
        printf("[TEST] mm-shared-song-row-coupled (j) pre-stage-D file, MM's Sun's Song key 1: arrival %d, probe %d "
               "(at the file's word %d), generation %08X with rows %u/%u (frozen %08X)\n",
               arrival, probe, probeAtWord, (unsigned)generated, (unsigned)sun, (unsigned)saria, (unsigned)frozen);
        if (arrival != 1 || probe != RSBS_MM_PROFILE_LOAD_MATCHES || probeAtWord != RSBS_MM_PROFILE_LOAD_MATCHES) {
            CVarClear(sunKey);
            return Fail(320,
                        "(j) a file made before stage D with MM's Sun's Song key 1 is refused: the arrival compare "
                        "answered %d and the no-half probe %d / %d (want 1 and MATCHES): ProfileEra::PreUnsharedMMSongs "
                        "is not a candidate",
                        arrival, probe, probeAtWord);
        }
        if (generated != frozen || sun != 0 || saria != 0) {
            CVarClear(sunKey);
            return Fail(321,
                        "(j) a pair with no half generated %08X with rows %u/%u for the frozen %08X (want the frozen "
                        "digest, rows 0/0: the file's own rules)",
                        (unsigned)generated, (unsigned)sun, (unsigned)saria, (unsigned)frozen);
        }

        // Route (a): a cold-boot .redsave load with its half restores the key to 0.
        ComboContext_Init();
        char names[256] = { 0 };
        int count = -1;
        const int restored =
            MM_Rando_RestoreProfileForLoad(half.data(), half.size(), frozen, names, sizeof(names), &count);
        const bool keyZero = Combo_CVarIsExplicitInt(sunKey) && CVarGetInteger(sunKey, 1) == 0;
        printf("[TEST] mm-shared-song-row-coupled (j) the same file's .redsave restore: %d (%d key(s): %s)\n",
               restored, count, names);
        CVarClear(sunKey);
        // The row is named by its page label, or by its option name when this process
        // has not registered the page's table (MMProfileRestoreLabel's fallback).
        const bool named = strstr(names, "Sun's Song") != nullptr || strstr(names, "RO_SHUFFLE_SONG_SUN") != nullptr;
        if (restored != RSBS_MM_PROFILE_LOAD_RESTORED || count < 1 || !named || !keyZero) {
            return Fail(322,
                        "(j) the restore of a pre-stage-D half answered %d, wrote %d key(s) ('%s'), key 0 %d (want "
                        "RESTORED, naming \"Sun's Song\", the key 0)",
                        restored, count, names, keyZero ? 1 : 0);
        }

        // Negative 1: a stage D world made with the key at 1 is not an old file: with
        // the key off again and no half, nothing matches it.
        CVarSetInteger(sunKey, RO_GENERIC_YES);
        SsrcCarrier();
        const uint32_t made = SsrcResolve(&sun, &saria);
        CVarClear(sunKey);
        const int madeArrival = MM_Rando_ProfileStampMatches(made);
        const int madeProbe = MM_Rando_ClassifyProfileForLoad(nullptr, 0, made);
        if (made == frozen || sun != 1 || madeArrival != 0 || madeProbe != RSBS_MM_PROFILE_LOAD_UNRESTORABLE) {
            return Fail(323,
                        "(j) a stage D world made with MM's Sun's Song on (%08X, row %u) matched with the key off: "
                        "arrival %d, probe %d (want 0 and UNRESTORABLE): the old era accepts a world made with the "
                        "row on",
                        (unsigned)made, (unsigned)sun, madeArrival, madeProbe);
        }

        // Negative 2: a file made before stage D under the Shared Sun's Song rule (Sun's
        // row forced 1) with MM's Saria key at 1 (reset to 0 then) matches through the
        // era only at the file's own rules word: the era keeps a forced row as it was.
        SsrcSetKeys(true, false);
        SsrcCarrier();
        const uint32_t forced = SsrcResolve(&sun, &saria);
        SsrcSetKeys(false, false);
        const char* const sariaKey = Rando::StaticData::Options[kSsrcSongs[1].row].cvar;
        CVarSetInteger(sariaKey, RO_GENERIC_YES);
        ComboContext_Init();
        const int atFileWord = MM_Rando_ClassifyProfileForLoadAtFileRules(nullptr, 0, forced, -1, -1, -1, -1,
                                                                          (int64_t)RSBS_XITEM2_SHARED_SONG_SUN);
        const int atKeyWord = MM_Rando_ClassifyProfileForLoadAtFileRules(nullptr, 0, forced, -1, -1, -1, -1, -1);
        CVarClear(sariaKey);
        printf("[TEST] mm-shared-song-row-coupled (j) pre-stage-D Shared Sun's Song file, MM's Saria key 1: at the "
               "file's word %d, at the keys %d\n",
               atFileWord, atKeyWord);
        if (sun != 1 || saria != 0 || atFileWord != RSBS_MM_PROFILE_LOAD_MATCHES ||
            atKeyWord != RSBS_MM_PROFILE_LOAD_UNRESTORABLE) {
            return Fail(324,
                        "(j) a pre-stage-D Shared Sun's Song file (rows %u/%u) with MM's Saria key 1 classified %d at "
                        "its word and %d at the keys (want MATCHES and UNRESTORABLE): the era does not keep the "
                        "forced row, or ignores the file's word",
                        (unsigned)sun, (unsigned)saria, atFileWord, atKeyWord);
        }
        if (!SsrcMMKeysUnset()) {
            return Fail(325, "(j) MM's own row keys were left set");
        }
    }

    // ---- (k) LoadOldFileKeepsChildWallet (#1702 C3) --------------------------
    // No build before C3 had MM's own Shuffle Child's Wallet, so every older world
    // resolved it 0 (its stamp is the default one). Loaded or arriving with that key
    // now at 1, the arrival compare, the no-half probe and a no-half generation match
    // through ProfileEra::PreMMChildWallet and keep the row 0, and the .redsave
    // restore from the half writes 0 back into the key. RED if
    // ProfileEra::PreMMChildWallet leaves kOlderProfileEras: PreUnsharedMMSongs then
    // changes no row of its own (both song rows are already off) and is discarded,
    // and every older era's candidate also moves the placement rows (and, from
    // PreHintsOn, the hint rows), so none reproduces the frozen digest and the file
    // is refused (Fail 328). A C3 world made with the key at 1 never matches with it off.
    {
        const char* const cwKey = Rando::StaticData::Options[RO_SHUFFLE_CHILD_WALLET].cvar;
        SsrcSetKeys(false, false);
        CVarClear(cwKey);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t frozen = SsrcResolve(&sun, &saria);
        const uint32_t frozenRow = RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET];
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        if (frozen != defaultDigest || frozenRow != 0) {
            return Fail(327, "(k) the pre-C3 stamp is not the default one (%08X vs %08X, row %u)", (unsigned)frozen,
                        (unsigned)defaultDigest, (unsigned)frozenRow);
        }

        CVarSetInteger(cwKey, RO_GENERIC_YES);
        SsrcCarrier();
        const int arrival = MM_Rando_ProfileStampMatches(frozen);               // the arrival compare
        const int probe = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen); // the no-half probe
        gComboCtx.mmProfileDigest = frozen;                                    // a no-half generation
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t generated = SsrcResolve(&sun, &saria);
        const uint32_t generatedRow = RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET];
        printf("[TEST] mm-shared-song-row-coupled (k) pre-C3 file, MM's Shuffle Child's Wallet key 1: arrival %d, "
               "probe %d, generation %08X with row %u (frozen %08X)\n",
               arrival, probe, (unsigned)generated, (unsigned)generatedRow, (unsigned)frozen);
        if (arrival != 1 || probe != RSBS_MM_PROFILE_LOAD_MATCHES) {
            CVarClear(cwKey);
            return Fail(328,
                        "(k) a file made before C3 with MM's Shuffle Child's Wallet key 1 is refused: the arrival "
                        "compare answered %d and the no-half probe %d (want 1 and MATCHES): "
                        "ProfileEra::PreMMChildWallet is not a candidate",
                        arrival, probe);
        }
        if (generated != frozen || generatedRow != 0) {
            CVarClear(cwKey);
            return Fail(329,
                        "(k) a pair with no half generated %08X with row %u for the frozen %08X (want the frozen "
                        "digest, row 0)",
                        (unsigned)generated, (unsigned)generatedRow, (unsigned)frozen);
        }

        // A cold-boot .redsave load with its half restores the key to 0.
        ComboContext_Init();
        char names[256] = { 0 };
        int count = -1;
        const int restored =
            MM_Rando_RestoreProfileForLoad(half.data(), half.size(), frozen, names, sizeof(names), &count);
        const bool keyZero = Combo_CVarIsExplicitInt(cwKey) && CVarGetInteger(cwKey, 1) == 0;
        printf("[TEST] mm-shared-song-row-coupled (k) the same file's .redsave restore: %d (%d key(s): %s)\n", restored,
               count, names);
        CVarClear(cwKey);
        const bool named =
            strstr(names, "Child's Wallet") != nullptr || strstr(names, "RO_SHUFFLE_CHILD_WALLET") != nullptr;
        if (restored != RSBS_MM_PROFILE_LOAD_RESTORED || count < 1 || !named || !keyZero) {
            return Fail(330,
                        "(k) the restore of a pre-C3 half answered %d, wrote %d key(s) ('%s'), key 0 %d (want "
                        "RESTORED, naming the Child's Wallet row, the key 0)",
                        restored, count, names, keyZero ? 1 : 0);
        }

        // A C3 world made with the key at 1 is not an old file.
        CVarSetInteger(cwKey, RO_GENERIC_YES);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t made = SsrcResolve(&sun, &saria);
        const uint32_t madeRow = RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET];
        CVarClear(cwKey);
        const int madeArrival = MM_Rando_ProfileStampMatches(made);
        const int madeProbe = MM_Rando_ClassifyProfileForLoad(nullptr, 0, made);
        if (made == frozen || madeRow != (uint32_t)RO_GENERIC_YES || madeArrival != 0 ||
            madeProbe != RSBS_MM_PROFILE_LOAD_UNRESTORABLE) {
            return Fail(331,
                        "(k) a C3 world made with MM's Shuffle Child's Wallet on (%08X, row %u) matched with the key "
                        "off: arrival %d, probe %d (want a moved digest, row 1, 0 and UNRESTORABLE)",
                        (unsigned)made, (unsigned)madeRow, madeArrival, madeProbe);
        }
    }

    // ---- (l) LoadOldFileKeepsTycoonWallet (#1702 C4) -------------------------
    // (k)'s routes for MM's own Tycoon's Wallet. No build before C4 had the row, so
    // every older world resolved it 0. RED if ProfileEra::PreMMTycoonWallet leaves
    // kOlderProfileEras: PreMMChildWallet then changes no row of its own (the Child's
    // Wallet row is already off) and is discarded, as is PreUnsharedMMSongs, and
    // every older era's candidate also moves the placement rows, so none reproduces
    // the frozen digest and the file is refused (Fail 334).
    {
        const char* const twKey = Rando::StaticData::Options[RO_SHUFFLE_TYCOON_WALLET].cvar;
        SsrcSetKeys(false, false);
        CVarClear(twKey);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t frozen = SsrcResolve(&sun, &saria);
        const uint32_t frozenRow = RANDO_SAVE_OPTIONS[RO_SHUFFLE_TYCOON_WALLET];
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        if (frozen != defaultDigest || frozenRow != 0) {
            return Fail(333, "(l) the pre-C4 stamp is not the default one (%08X vs %08X, row %u)", (unsigned)frozen,
                        (unsigned)defaultDigest, (unsigned)frozenRow);
        }

        CVarSetInteger(twKey, RO_GENERIC_YES);
        SsrcCarrier();
        const int arrival = MM_Rando_ProfileStampMatches(frozen);               // the arrival compare
        const int probe = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen); // the no-half probe
        gComboCtx.mmProfileDigest = frozen;                                    // a no-half generation
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t generated = SsrcResolve(&sun, &saria);
        const uint32_t generatedRow = RANDO_SAVE_OPTIONS[RO_SHUFFLE_TYCOON_WALLET];
        printf("[TEST] mm-shared-song-row-coupled (l) pre-C4 file, MM's Tycoon's Wallet key 1: arrival %d, probe %d, "
               "generation %08X with row %u (frozen %08X)\n",
               arrival, probe, (unsigned)generated, (unsigned)generatedRow, (unsigned)frozen);
        if (arrival != 1 || probe != RSBS_MM_PROFILE_LOAD_MATCHES) {
            CVarClear(twKey);
            return Fail(334,
                        "(l) a file made before C4 with MM's Tycoon's Wallet key 1 is refused: the arrival compare "
                        "answered %d and the no-half probe %d (want 1 and MATCHES): ProfileEra::PreMMTycoonWallet "
                        "is not a candidate",
                        arrival, probe);
        }
        if (generated != frozen || generatedRow != 0) {
            CVarClear(twKey);
            return Fail(335,
                        "(l) a pair with no half generated %08X with row %u for the frozen %08X (want the frozen "
                        "digest, row 0)",
                        (unsigned)generated, (unsigned)generatedRow, (unsigned)frozen);
        }

        // A cold-boot .redsave load with its half restores the key to 0.
        ComboContext_Init();
        char names[256] = { 0 };
        int count = -1;
        const int restored =
            MM_Rando_RestoreProfileForLoad(half.data(), half.size(), frozen, names, sizeof(names), &count);
        const bool keyZero = Combo_CVarIsExplicitInt(twKey) && CVarGetInteger(twKey, 1) == 0;
        printf("[TEST] mm-shared-song-row-coupled (l) the same file's .redsave restore: %d (%d key(s): %s)\n", restored,
               count, names);
        CVarClear(twKey);
        const bool named = strstr(names, "Tycoon") != nullptr || strstr(names, "RO_SHUFFLE_TYCOON_WALLET") != nullptr;
        if (restored != RSBS_MM_PROFILE_LOAD_RESTORED || count < 1 || !named || !keyZero) {
            return Fail(336,
                        "(l) the restore of a pre-C4 half answered %d, wrote %d key(s) ('%s'), key 0 %d (want "
                        "RESTORED, naming the Tycoon's Wallet row, the key 0)",
                        restored, count, names, keyZero ? 1 : 0);
        }

        // A C4 world made with the key at 1 is not an old file.
        CVarSetInteger(twKey, RO_GENERIC_YES);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t made = SsrcResolve(&sun, &saria);
        const uint32_t madeRow = RANDO_SAVE_OPTIONS[RO_SHUFFLE_TYCOON_WALLET];
        CVarClear(twKey);
        const int madeArrival = MM_Rando_ProfileStampMatches(made);
        const int madeProbe = MM_Rando_ClassifyProfileForLoad(nullptr, 0, made);
        if (made == frozen || madeRow != (uint32_t)RO_GENERIC_YES || madeArrival != 0 ||
            madeProbe != RSBS_MM_PROFILE_LOAD_UNRESTORABLE) {
            return Fail(337,
                        "(l) a C4 world made with MM's Tycoon's Wallet on (%08X, row %u) matched with the key off: "
                        "arrival %d, probe %d (want a moved digest, row 1, 0 and UNRESTORABLE)",
                        (unsigned)made, (unsigned)madeRow, madeArrival, madeProbe);
        }
    }

    // ---- (m) #1702 C5: the Shared Child's Wallet forces MM's own row (step 2e) ----
    {
        const char* const cwKey = Rando::StaticData::Options[RO_SHUFFLE_CHILD_WALLET].cvar;
        const char* const ruleKey = RSBS_CVAR_COMBO_RANDO_SHARED_CHILD_WALLET;
        SsrcSetKeys(false, false);
        CVarClear(cwKey);
        CVarSetInteger(ruleKey, 1);
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t forced = SsrcResolve(&sun, &saria);
        const uint32_t forcedRow = RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET];
        const int ownShuffle = MM_Rando_ResolveOwnChildWalletShuffle(/*fromSave=*/0);
        const bool keyUnset = !Combo_CVarIsExplicitInt(cwKey);
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_CHILD_WALLET_HIDDEN);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t hiddenDigest2e = SsrcResolve(&sun, &saria);
        const uint32_t hiddenRow = RANDO_SAVE_OPTIONS[RO_SHUFFLE_CHILD_WALLET];
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_ALL);
        CVarClear(ruleKey);
        SsrcCarrier();
        const int atFileWord = MM_Rando_ClassifyProfileForLoadAtFileRules(
            nullptr, 0, forced, -1, -1, -1, -1, (int64_t)RSBS_XITEM2_SHARED_CHILD_WALLET);
        printf("[TEST] mm-shared-song-row-coupled (m) Shared Child's Wallet on: row %u, digest %08X (default %08X), "
               "own shuffle %d, MM key unset %d; pre-C5 level row %u digest %08X; classify at the file's word %d\n",
               (unsigned)forcedRow, (unsigned)forced, (unsigned)defaultDigest, ownShuffle, keyUnset ? 1 : 0,
               (unsigned)hiddenRow, (unsigned)hiddenDigest2e, atFileWord);
        if (forcedRow != (uint32_t)RO_GENERIC_YES || forced == defaultDigest || ownShuffle != 1 || !keyUnset) {
            return Fail(338,
                        "(m) the Shared Child's Wallet on: MM's row %u, digest %08X (default %08X), own shuffle %d, "
                        "MM key unset %d (want 1, moved, 1, 1): step 2e of ResolveProfileValues does not force it",
                        (unsigned)forcedRow, (unsigned)forced, (unsigned)defaultDigest, ownShuffle, keyUnset ? 1 : 0);
        }
        if (hiddenRow != 0 || hiddenDigest2e != defaultDigest) {
            return Fail(339,
                        "(m) at the pre-C5 level the rule forced MM's row %u (digest %08X, default %08X): step 2e "
                        "forces a rule that is not offered",
                        (unsigned)hiddenRow, (unsigned)hiddenDigest2e, (unsigned)defaultDigest);
        }
        if (atFileWord != RSBS_MM_PROFILE_LOAD_MATCHES) {
            return Fail(340,
                        "(m) a rule-on half classified %d at its file's word with the keys off (want MATCHES): the "
                        "load does not pass the file's word to step 2e",
                        atFileWord);
        }
    }

    // ---- (n) LoadOldFileKeepsStartingChildWallet (#1900) ----------------------
    // (l)'s routes for MM's Start With Child's Wallet, over a world whose own Shuffle
    // Child's Wallet is on (else the row resolves 0 whatever its key holds, and the
    // era would never be needed). RED if ProfileEra::PreMMStartingChildWallet leaves
    // kOlderProfileEras: every older era's candidate also zeroes the Tycoon's or the
    // Child's Wallet row or more, so none reproduces this digest (Fail 343).
    {
        const char* const cwKey = Rando::StaticData::Options[RO_SHUFFLE_CHILD_WALLET].cvar;
        const char* const swKey = Rando::StaticData::Options[RO_STARTING_CHILD_WALLET].cvar;
        SsrcSetKeys(false, false);
        CVarSetInteger(cwKey, RO_GENERIC_YES);
        CVarClear(swKey);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t frozen = SsrcResolve(&sun, &saria);
        const uint32_t frozenRow = RANDO_SAVE_OPTIONS[RO_STARTING_CHILD_WALLET];
        std::vector<uint8_t> half(sizeof(SaveContext));
        memcpy(half.data(), &gSaveContext, sizeof(SaveContext));
        if (frozen == 0 || frozen == defaultDigest || frozenRow != 0) {
            CVarClear(cwKey);
            return Fail(342, "(n) the pre-#1900 stamp with MM's shuffle on is %08X (default %08X), row %u (want a "
                             "digest of its own, row 0)",
                        (unsigned)frozen, (unsigned)defaultDigest, (unsigned)frozenRow);
        }

        CVarSetInteger(swKey, RO_GENERIC_YES);
        SsrcCarrier();
        const int arrival = MM_Rando_ProfileStampMatches(frozen);               // the arrival compare
        const int probe = MM_Rando_ClassifyProfileForLoad(nullptr, 0, frozen); // the no-half probe
        gComboCtx.mmProfileDigest = frozen;                                    // a no-half generation
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t generated = SsrcResolve(&sun, &saria);
        const uint32_t generatedRow = RANDO_SAVE_OPTIONS[RO_STARTING_CHILD_WALLET];
        printf("[TEST] mm-shared-song-row-coupled (n) pre-#1900 file, MM's Start With Child's Wallet key 1: arrival "
               "%d, probe %d, generation %08X with row %u (frozen %08X)\n",
               arrival, probe, (unsigned)generated, (unsigned)generatedRow, (unsigned)frozen);
        if (arrival != 1 || probe != RSBS_MM_PROFILE_LOAD_MATCHES) {
            CVarClear(cwKey);
            CVarClear(swKey);
            return Fail(343,
                        "(n) a file made before #1900 with MM's Start With Child's Wallet key 1 is refused: the "
                        "arrival compare answered %d and the no-half probe %d (want 1 and MATCHES): "
                        "ProfileEra::PreMMStartingChildWallet is not a candidate",
                        arrival, probe);
        }
        if (generated != frozen || generatedRow != 0) {
            CVarClear(cwKey);
            CVarClear(swKey);
            return Fail(344,
                        "(n) a pair with no half generated %08X with row %u for the frozen %08X (want the frozen "
                        "digest, row 0)",
                        (unsigned)generated, (unsigned)generatedRow, (unsigned)frozen);
        }

        // A cold-boot .redsave load with its half restores the key to 0, naming that row alone.
        ComboContext_Init();
        char names[256] = { 0 };
        int count = -1;
        const int restored =
            MM_Rando_RestoreProfileForLoad(half.data(), half.size(), frozen, names, sizeof(names), &count);
        const bool keyZero = Combo_CVarIsExplicitInt(swKey) && CVarGetInteger(swKey, 1) == 0;
        printf("[TEST] mm-shared-song-row-coupled (n) the same file's .redsave restore: %d (%d key(s): %s)\n", restored,
               count, names);
        const bool named = strstr(names, "Start With Child's Wallet") != nullptr ||
                           strstr(names, "RO_STARTING_CHILD_WALLET") != nullptr;
        if (restored != RSBS_MM_PROFILE_LOAD_RESTORED || count != 1 || !named || !keyZero) {
            CVarClear(cwKey);
            CVarClear(swKey);
            return Fail(345,
                        "(n) the restore of a pre-#1900 half answered %d, wrote %d key(s) ('%s'), key 0 %d (want "
                        "RESTORED, one key, naming the Start With Child's Wallet row, the key 0)",
                        restored, count, names, keyZero ? 1 : 0);
        }

        // A #1900 world made with the key at 1 is not an old file.
        CVarSetInteger(cwKey, RO_GENERIC_YES);
        CVarSetInteger(swKey, RO_GENERIC_YES);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t made = SsrcResolve(&sun, &saria);
        const uint32_t madeRow = RANDO_SAVE_OPTIONS[RO_STARTING_CHILD_WALLET];
        std::vector<uint8_t> madeHalf(sizeof(SaveContext));
        memcpy(madeHalf.data(), &gSaveContext, sizeof(SaveContext));
        CVarClear(swKey);
        const int madeArrival = MM_Rando_ProfileStampMatches(made);
        const int madeProbe = MM_Rando_ClassifyProfileForLoad(nullptr, 0, made);
        if (made == frozen || madeRow != (uint32_t)RO_GENERIC_YES || madeArrival != 0 ||
            madeProbe != RSBS_MM_PROFILE_LOAD_UNRESTORABLE) {
            CVarClear(cwKey);
            return Fail(346,
                        "(n) a #1900 world made with MM's Start With Child's Wallet on (%08X, row %u) matched with "
                        "the key off: arrival %d, probe %d (want a moved digest, row 1, 0 and UNRESTORABLE)",
                        (unsigned)made, (unsigned)madeRow, madeArrival, madeProbe);
        }

        // That file loaded while the session holds Shuffle Child's Wallet 0 and the start
        // key 1: the restore puts Shuffle Child's Wallet back and names it alone. The
        // start row resolves through it (step 4), so it is compared only in the second
        // pass (MM_Rando_RestoreProfileForLoad's dependent rows), where it agrees; in the
        // first it would resolve 0, be rewritten to the 1 it holds and be named too.
        CVarSetInteger(cwKey, RO_GENERIC_NO);
        CVarSetInteger(swKey, RO_GENERIC_YES);
        ComboContext_Init();
        char dependentNames[256] = { 0 };
        int dependentCount = -1;
        const int dependentRestored = MM_Rando_RestoreProfileForLoad(
            madeHalf.data(), madeHalf.size(), made, dependentNames, sizeof(dependentNames), &dependentCount);
        const bool shuffleBack = CVarGetInteger(cwKey, 0) == RO_GENERIC_YES;
        const bool startKept = CVarGetInteger(swKey, 0) == RO_GENERIC_YES;
        printf("[TEST] mm-shared-song-row-coupled (n) a #1900 file under a session with Shuffle Child's Wallet off: "
               "restore %d (%d key(s): %s)\n",
               dependentRestored, dependentCount, dependentNames);
        CVarClear(cwKey);
        CVarClear(swKey);
        const bool shuffleNamed = strstr(dependentNames, "Shuffle Child's Wallet") != nullptr ||
                                  strstr(dependentNames, "RO_SHUFFLE_CHILD_WALLET") != nullptr;
        const bool startNamed = strstr(dependentNames, "Start With Child's Wallet") != nullptr ||
                                strstr(dependentNames, "RO_STARTING_CHILD_WALLET") != nullptr;
        if (dependentRestored != RSBS_MM_PROFILE_LOAD_RESTORED || dependentCount != 1 || !shuffleNamed || startNamed ||
            !shuffleBack || !startKept) {
            return Fail(347,
                        "(n) the restore of a #1900 half under Shuffle Child's Wallet off answered %d, wrote %d "
                        "key(s) ('%s'), shuffle key back %d, start key kept %d (want RESTORED, one key, Shuffle "
                        "Child's Wallet alone, 1, 1)",
                        dependentRestored, dependentCount, dependentNames, shuffleBack ? 1 : 0, startKept ? 1 : 0);
        }
    }

    // ---- (o) #1900: the lock (ResolveProfileValues step 4) and the marker ------
    {
        const char* const cwKey = Rando::StaticData::Options[RO_SHUFFLE_CHILD_WALLET].cvar;
        const char* const swKey = Rando::StaticData::Options[RO_STARTING_CHILD_WALLET].cvar;
        const char* const ruleKey = RSBS_CVAR_COMBO_RANDO_SHARED_CHILD_WALLET;
        // The start key on, MM's shuffle off: MM is born with its wallet, nothing moves.
        SsrcSetKeys(false, false);
        CVarClear(cwKey);
        CVarSetInteger(swKey, RO_GENERIC_YES);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t noShuffle = SsrcResolve(&sun, &saria);
        const uint32_t noShuffleRow = RANDO_SAVE_OPTIONS[RO_STARTING_CHILD_WALLET];
        // The rule on (production mask), both MM keys on: the rule decides.
        CVarSetInteger(ruleKey, 1);
        CVarSetInteger(cwKey, RO_GENERIC_YES);
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t ruleOn = SsrcResolve(&sun, &saria);
        const uint32_t ruleRow = RANDO_SAVE_OPTIONS[RO_STARTING_CHILD_WALLET];
        CVarClear(swKey);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        const uint32_t ruleOnUnset = SsrcResolve(&sun, &saria);
        // The rule key on but not offered (the pre-C5 level): the start resolves 1.
        CVarSetInteger(swKey, RO_GENERIC_YES);
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_CHILD_WALLET_HIDDEN);
        SsrcCarrier();
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_RANDO;
        (void)SsrcResolve(&sun, &saria);
        const uint32_t hiddenRow = RANDO_SAVE_OPTIONS[RO_STARTING_CHILD_WALLET];
        // The rule off: the marker question answers 0 for a started wallet, 1 for a found one.
        Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_ALL);
        CVarClear(ruleKey);
        SsrcCarrier();
        const int ownStarted = MM_Rando_ResolveOwnChildWalletShuffle(/*fromSave=*/0);
        CVarClear(swKey);
        const int ownFound = MM_Rando_ResolveOwnChildWalletShuffle(/*fromSave=*/0);
        CVarClear(cwKey);
        printf("[TEST] mm-shared-song-row-coupled (o) #1900 lock: shuffle off row %u digest %08X (default %08X); rule "
               "on row %u digest %08X (start unset %08X); pre-C5 level row %u; own shuffle started %d, found %d\n",
               (unsigned)noShuffleRow, (unsigned)noShuffle, (unsigned)defaultDigest, (unsigned)ruleRow,
               (unsigned)ruleOn, (unsigned)ruleOnUnset, (unsigned)hiddenRow, ownStarted, ownFound);
        if (noShuffleRow != 0 || noShuffle != defaultDigest) {
            return Fail(348,
                        "(o) the start key on with MM's shuffle off resolved row %u, digest %08X (want 0 and the "
                        "default %08X): step 4's shuffle clause is missing",
                        (unsigned)noShuffleRow, (unsigned)noShuffle, (unsigned)defaultDigest);
        }
        if (ruleRow != 0 || ruleOn == 0 || ruleOn != ruleOnUnset) {
            return Fail(349,
                        "(o) under the Shared Child's Wallet rule the start key resolved row %u, digest %08X (want 0 "
                        "and the start-unset %08X): step 4's rule clause is missing",
                        (unsigned)ruleRow, (unsigned)ruleOn, (unsigned)ruleOnUnset);
        }
        if (hiddenRow != (uint32_t)RO_GENERIC_YES) {
            return Fail(350,
                        "(o) with the rule key on but not offered the start resolved row %u (want 1): step 4 locks "
                        "for a rule this build does not offer",
                        (unsigned)hiddenRow);
        }
        if (ownStarted != 0 || ownFound != 1) {
            return Fail(351,
                        "(o) MM_Rando_ResolveOwnChildWalletShuffle answered %d for a started wallet and %d for a "
                        "found one (want 0 and 1)",
                        ownStarted, ownFound);
        }
    }
    return 0;
}

} // namespace

extern "C" int MM_SharedSongRowCoupled_RunHeadless(void) {
    printf("[TEST] mm-shared-song-row-coupled: the Shared Sun's Song and Shared Saria's Song force MM's own rows in "
           "a paired profile, from the keys, while offered (#1587 stage A)\n");
    const GameId prevGame = Context_GetCurrentGame();
    ClearAllOptionCVars();
    CVarClear("gRando.ExcludedChecks");
    memset(&gSaveContext, 0, sizeof(gSaveContext));
    ComboContext_Init();
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_ALL);

    const int rc = SsrcRunLegs();

    // Leave global state clean for whatever runs next, on pass and on fail.
    Combo_ComboItemRules2RevealForTest(RSBS_XITEM2_REVEAL_NONE);
    SsrcSetKeys(false, false);
    ClearAllOptionCVars();
    memset(&gSaveContext, 0, sizeof(gSaveContext));
    ComboContext_Init();
    Context_SetCurrentGame(prevGame);
    if (rc != 0) {
        return rc;
    }
    printf("[TEST] PASS: mm-shared-song-row-coupled: each shared rule forces MM's own row on from the keys, only "
           "while offered, never writing MM's key; a stale record decides nothing; the load matches at the file's "
           "word\n");
    return 0;
}

#endif // RSBS_SINGLE_EXECUTABLE
