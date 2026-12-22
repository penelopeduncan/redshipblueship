/**
 * @file test_runner.cpp
 * @brief Integration test runner for single-executable architecture
 */

#include "test_runner.h"
#include "context.h"
#include "entrance.h"
#include "foreign_items.h"        // ADR 0010 inc. 2: the frozen record + the O8 give-caps surface
#include "combo_logic.h"          // ADR 0010 inc. 3: the armed-caps bag pin (lane K11)
#include "combo_single_bag.h"     // #1231: the debug seed's proof
#include "crossing_store.h"       // #1231: the debug seed's crossings
#include "shared_items.h"         // ADR 0010 inc. 3: the O8 arming rows the armed-caps pin reads
#include "gen_budget.h"           // ADR 0010 inc. 2: the #582 fill budget + progress surface
#include "gen_progress_overlay.h" // #582: the on-screen creation-progress surface
#include "save.h"                 // the #533 slot-session surface the creation/arrival legs reset
#include "cvar_shared_keys.h"     // #1369: the armed-caps golden turns Shared Swim off by its key
#include "notification_bridge.h"  // the toast a refused creation shows (RSBS_DEBUG_SEED_EXPECT_REFUSAL)

#include "integration_test_hooks.h"
#include "headless_crash.h"
#include "test_window_focus.h" // lane F1: test windows never take focus
#include "test_scratch.h"      // #926: per-process scratch dirs, removed when a row passes
#include "test_home.h"         // #1692: TestHome_RowOutputPath, the per-row home
#include "rsbs_version.h"
#include <SDL2/SDL_hints.h>
#include <clocale> // #1346: the windows-utf8-code-page row reads the CRT locale
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <atomic>
#include <chrono> // #950: the budget clock is wall time (a timed sleep)
#include <filesystem>
#include <thread> // #950: the budget clock is wall time (a timed sleep)
#include <vector> // the #656 reachability leg collects its host list

#include <ship/Context.h>
#include <ship/config/Config.h>
#include <ship/resource/ResourceManager.h>
// For Test_ZipContention's headless factory registration (#560): both games
// register these only inside their display-bound Initialize paths.
#include <ship/resource/File.h>
#include <ship/resource/ResourceLoader.h>
#include <ship/resource/ResourceType.h>
#include <ship/resource/factory/BlobFactory.h>
#include <fast/resource/ResourceType.h>
#include <fast/resource/factory/TextureFactory.h>
// For Test_CrossGameModel (#577): the model pipeline's factories, registered
// by both games only inside their display-bound Initialize paths.
#include <fast/resource/factory/DisplayListFactory.h>
#include <fast/resource/factory/VertexFactory.h>
#include <fast/resource/type/DisplayList.h>
#include <ship/resource/archive/Archive.h>
#include <ship/resource/archive/ArchiveManager.h>
// For Test_ConsoleSetParseGuard (#935): the Console window registers `set` itself.
#include <ship/debug/Console.h>
#include <ship/window/gui/ConsoleWindow.h>

#ifdef _WIN32
// #1346: the windows-utf8-code-page row reads the OS ANSI code page. Declared here,
// at file scope, rather than through <windows.h>, which this TU keeps out (it
// includes libultraship's headers); the declaration matches winnls.h's, so a
// transitive include agrees with it.
extern "C" __declspec(dllimport) unsigned int __stdcall GetACP(void);
#endif

// Shared-context bring-up entries for the boot regression tests (#329/#330).
// Defined in games/oot/soh/OTRGlobals.cpp and
// games/mm/2s2h/GameExports_SingleExe.cpp; resolved at final link like the
// ArchiveHotswap_* helpers.
extern "C" {
int OoT_InitSharedContextSubsystems(void);
int MM_RegisterResourceFactoriesHeadless(void);
// Model-pipeline factories for the #577 cross-game model row (Texture,
// DisplayList, Vertex, and the game-owned 'OARR' Array reader that extracted
// vertex data needs). Defined in games/oot/soh/OTRGlobals.cpp — OoT's own TU,
// so the row runs against the factory surface a real OoT session has.
int OoT_RegisterModelResourceFactoriesHeadless(void);
// #1190: an XML skeleton limb marked with Fast64's "gEmptyDL" has no display
// list, through the factory and the loader. Body in
// games/oot/soh/oot_xml_skeleton_empty_limb_test.cpp. Return 0 on pass.
int OoT_XmlSkeletonEmptyLimb_RunHeadless(void);
// MM scene-command EXECUTE regression (#344). Body lives in an MM TU
// (games/mm/2s2h/mm_scene_execute_test.cpp) so MM's global.h / PlayState never
// enters this translation unit; called through this C entry point, mirroring
// MM_RegisterResourceFactoriesHeadless. Returns 0 on pass, non-zero on fail.
int MM_SceneExecute_RunHeadless(void);
// #539 — the CVar-change driver for MM's S2H::ShipInit map. The body lives in
// an OoT TU (games/oot/soh/soh_shipinit_driver_test.cpp) because it must call
// OoT's inline ShipInit::Init, the exact entry every SohMenu widget uses; its
// probes live in an MM TU (games/mm/2s2h/mm_shipinit_driver_test.cpp) because
// they must sit in MM's map. No TU can hold both games' ShipInit headers —
// which is the same seam that let the bug exist. Returns 0 on pass.
int OoT_ShipInitMMDriver_RunHeadless(void);
// CosmeticEditor gfx-wrapper contract (games/mm/2s2h/CosmeticGfxSingleExe.cpp):
// MM's HUD draw consumes these wrappers' Gfx* return as its display-list
// write pointer; the old void stubs in mm_stubs.c fed it garbage (WRITE AV
// at 0xA7 in MM_Interface_DrawItemButtons, first HUD-visible MM frame).
// Returns 0 on pass, non-zero on fail.
int CosmeticGfxStub_RunHeadless(void);
// MM HUD placement reader (W6-HUD-A, #1239; games/mm/2s2h/mm_hud_editor_reader_test.cpp): MM's HUD draws honour the
// shared menu's gHudEditor.* keys and its presets write them. It reads and writes CVars, so its wrapper
// (Test_MMHudEditorReader, after CreateHarnessStyleContext) runs the display-free shared bring-up first. 0 on pass.
int MM_HudEditorReader_RunHeadless(void);
// MM text mods (2Ship #2000; games/mm/2s2h/mm_text_mods_test.cpp): a TextMM XML under override/<a message table's
// folder>/ replaces or adds that table's entries, the highest-priority archive winning. Its wrapper (Test_MMTextMods)
// runs the display-free shared bring-up for the ResourceManager. 0 on pass.
int MM_TextMods_RunHeadless(void);
// MM resume-path cold-boot contracts (games/mm/2s2h/mm_resume_state_test.cpp):
// (a) mm-resume-arena — MM_ResumeColdBootPrep must make an exhausted system
//     arena allocatable again (the cycle-2 re-entry crash class: the retired
//     session leaks the whole arena and the next boot chain's first gamestate
//     malloc returned NULL -> memset(NULL) AV).
// (b) mm-startup-restore — MM_Play_ConsumeStartupEntrance must re-apply the
//     frozen MM save after the boot chain's SaveContext wipes, then spawn at
//     the startup entrance with cutscene/game-mode state reset, and re-derive
//     the sound mode from the restored options (sSoundMode lives outside
//     gSaveContext, so the restore memcpy cannot carry it — #483).
// Return 0 on pass, non-zero on fail.
int MM_ResumeArena_RunHeadless(void);
int MM_StartupRestore_RunHeadless(void);
// (c) mm-abandoned-session-statics (#666) — MM's registered suspend, which
//     retires the Play gamestate without MM_Play_Destroy, must then reset the
//     overlays that still had clients (En_Test4's sIsLoaded latch among them),
//     leave client-free overlays alone, restore the statics only Destroy used
//     to restore, and drop every per-actor ObjectExtension entry.
int MM_AbandonedSessionStatics_RunHeadless(void);
// mm-actor-overlay-entry-guard (#1308, games/mm/2s2h/mm_actor_overlay_entry_guard_test.cpp):
// MM_Actor_OverlayEntryIsValid, MM_Actor_ResolveValidOverlayEntry, MM_Actor_Delete,
// and the per-actor update/draw canary reject corrupted actor->overlayEntry
// pointers (including the Southern Swamp float 0x456EE46C = 3822.27f), recover
// &gActorOverlayTable[actor->id], and identify the culprit actor ID.
int MM_ActorOverlayEntryGuard_RunHeadless(void);
// oot-abandoned-session-statics (#750, the OoT leg of #666) — OoT's registered
// suspend, which retires the Play gamestate without Play_Destroy, must then
// reset every ActorDB entry that still had clients (and zero its count, which
// OoT never zeroes again otherwise), leave client-free entries alone, restore
// the statics only Destroy used to restore, and drop every per-actor
// ObjectExtension entry, on a second abandonment as on the first.
int OoT_AbandonedSessionStatics_RunHeadless(void);
// mm-creation-new-file / -world (#765, games/mm/2s2h/mm_creation_new_file_test.cpp):
// the paired creation event arms an MM half carrying what MM's own new-file path
// stamps (marker, checksum, fileNum 0xFF, flashSaveAvailable), which the tracker,
// the slot panel and the moon-crash reset then read as a started file.
int MM_CreationNewFile_RunSynthetic(void);
int MM_CreationNewFile_RunWorld(void);
// combo-player-name (#773, same file): OoT's typed name translates into MM's
// charset for the paired half (OoTMM's mapping), and the slot panel decodes it.
int MM_CreationPlayerName_Run(void);
// mm-moon-crash-never-saved (#785, same file): a paired half created and never
// saved restores as created after a moon crash; no commit at all restarts the
// clock at dawn.
int MM_MoonCrashNeverSaved_Run(void);
// mm-moon-crash-pool-applied (#785 review, same file): after a moon crash
// restores a commit taken on OoT's side, MM's consumables equal the pool.
int MM_MoonCrashPoolApplied_Run(void);
// mm-moon-crash-cycle-forced / mm-moon-crash-cycle-reset (#1069, same file): the
// frozen Moon Crash Behavior (OoTMM's moonCrash), forced to New Cycle by the
// Shared Song of Time rule; and a crash under New Cycle starts a new cycle.
int MM_MoonCrashCycleForced_Run(void);
int MM_MoonCrashCycleReset_Run(void);
// mm-moon-crash-arrival (#1278, same file): after a moon crash a paired file
// lands in South Clock Town (0xD800), not the salesman's Clock Tower scene.
int MM_MoonCrashArrival_Run(void);
// mm-moon-crash-story-skip-icons (#1305, same file): the Story skip's New Cycle
// moon crash on a play state Play_Init has not built faults on no icon reload.
int MM_MoonCrashStorySkipIcons_Run(void);
// mm-cycle-keep-items / mm-keep-items-reset-frozen (#1175,
// games/mm/2s2h/mm_cycle_keep_items_test.cpp): a Powder Keg crossing arrives as
// one keg, and the frozen Keep Items on Cycle Reset (OoTMM's keepItemsReset)
// keeps it and the beans through the three-day reset; its freeze and identity.
int MM_CycleKeepItems_Run(void);
int MM_KeepItemsResetFrozen_Run(void);
// mm-cycle-razor-sword (#1215, same file): the rando's cycle-save path keeps the
// seed's Razor Sword (equipped or stolen) through the three-day reset.
int MM_CycleRazorSword_Run(void);
// #1850 (tracker #1755, games/mm/2s2h/mm_cycle_options_1755_test.cpp): Do Not Reset
// Chateau Status, Do Not Reset Scarecrow's Song, and Tingle Always in Clock Town.
// Needs the display-free shared Context bring-up (no MM InitAll). Return 0 on pass.
int MM_CycleOptions1755_RunHeadless(void);
// The cross-game arrival IS MM's intro event (#654, operator ruling 2026-09-16;
// games/mm/2s2h/mm_combo_first_cycle_test.cpp). Vanilla MM proxies "the intro
// has not happened yet" off "no Ocarina of Time" and degrades Termina Field to
// its EMPTY first-cycle scene layer (no enemies, no BGM) plus the 5x first-cycle
// clock. A combo arrival skips the intro, so every MM half that is not a live
// paired rando one got the empty field permanently, with no Song of Time to
// leave the cycle. Locks the extracted gate, the vanilla-paired grants, the
// rando-paired no-op, and the first-entry-only wiring. 0 on pass.
int MM_ComboFirstCycle_RunHeadless(void);
// MM extended-culling binding (games/mm/2s2h/mm_culling_test.cpp, #382): MM's
// Ship_ExtendedCullingActor* calls used to bind OoT's bodies, which index
// Actor::projectedPos 8 bytes earlier than MM's Actor puts it, and the restore
// was a one-parameter no-op stub. Returns 0 on pass, non-zero on fail.
int MM_CullingBinding_RunHeadless(void);
// MM GameInteractor shim lock (games/mm/2s2h/mm_gi_shim_test.cpp, #395): MM's
// hook registrations must never touch the shared 4-byte OoT-owned
// GameInteractor instance through MM's larger view of the class (a ~60-92
// byte out-of-bounds write, layout is platform-dependent). Returns 0 on
// pass, non-zero on fail.
int MM_GIShim_RunHeadless(void);
// MM notification bridge lock (games/mm/2s2h/mm_notification_binding_test.cpp,
// #427 item 1): MM's 2s2h/BenGui/Notification.cpp is excluded from single-exe
// builds, so MM's toasts render on OoT's overlay. They used to get there by ABI
// coincidence — MM's Notification::Emit call bound OoT's identically-mangled
// body and handed it MM's own view of Options, with no link error possible when
// the two structs drift (one Emit definition survives). This drives the
// explicit bridge that replaced it from MM's side, reads the toast back out of
// OoT's store field by field, and still compares the two ports' Options
// layouts — both trees declare the type, so their implicit ctor/dtor
// COMDAT-fold even now that the struct no longer crosses. Returns 0 on pass,
// non-zero on fail.
int MM_NotificationBinding_RunHeadless(void);
// MM scaled framebuffer-draw binding (games/mm/2s2h/mm_fb_effects_test.cpp,
// #386): MM's FB_DrawFromFramebufferScaled used to bind OoT's surviving body,
// which reads OoT_gScreenWidth/Height — the wrong dimensions for MM, which go
// to HiRes 576 while the Bombers' Notebook is open. Returns 0 on pass, non-zero
// on fail.
int MM_FbEffectsBinding_RunHeadless(void);
// MM flash page-table OOB lock (games/mm/2s2h/mm_flash_filenum_test.cpp): a
// cross-game MM session runs with gSaveContext.fileNum == 0xFF, the "no real
// slot" sentinel. The flash paths index the fixed-size gFlashSave*Pages /
// gFlashOwlSave*Pages tables by fileNum * FLASH_SAVE_MAIN_MULTIPLIER, so 0xFF
// runs hundreds of entries past their end -- a wild flash page number the
// moon-crash reset then copies over the live save (the Fierce-Deity /
// all-Ocarina corruption). Returns 0 on pass, non-zero on fail.
int MM_FlashFileNumOob_RunHeadless(void);
int MM_UnifiedSaveCapture_RunHeadless(void);
// MM save-failure surface (games/mm/2s2h/mm_save_failure_surface_test.cpp,
// #564 V18): a capture that cannot commit queues one "Save failed:" toast per
// cause, instead of reporting on stderr only.
int MM_SaveFailureSurface_RunHeadless(void);
// MM new-save session guard (games/mm/2s2h/mm_new_save_guard_test.cpp, #564
// V21): MM may not author a new save over an open paired file, and MM's
// TitleSetup retires the session before it authors its bootstrap.
int MM_NewSaveSessionGuard_RunHeadless(void);
// MM capture harvest gate (games/mm/2s2h/mm_capture_harvest_gate_test.cpp,
// #591): MM_Combo_CaptureSaveToUnifiedSlot harvested the shared-resource pool
// BEFORE RsbsSave_Save checked the #533/#568 write latch, so a refused capture
// still advanced gComboCtx.sharedResources and the RAM watermark table for a
// commit that never landed -- and apply ASSIGNS the consumable kinds, so the
// phantom pool was materialized verbatim on the far side of the next crossing.
// Returns 0 on pass, non-zero on fail.
int MM_CaptureHarvestGate_RunHeadless(void);
// OoT exit-save harvest gate (games/oot/soh/oot_exit_harvest_gate_test.cpp,
// #606, same class as #591 above): the OnExitGame GameInteractor hook
// (SaveManager.cpp :252-275) ran OoT_HarvestSharedResources() BEFORE
// RsbsSave_Save checked the #533/#568 armed-session latch, so an
// un-established or REFUSED slot still moved the shared-resource pool and the
// RAM watermark table for a record that never reached disk. OoT's OTHER
// staging seam (SaveManager.cpp SaveSection, ~:1553) already guarded the
// identical sequence; OnExitGame was the one seam left unguarded. Returns 0
// on pass, non-zero on fail.
int OoT_ExitHarvestGate_RunHeadless(void);
// soh_port menu registrar survival (games/oot/soh/soh_menu_registrar_test.cpp,
// #640): Network/Anchor/Menu.cpp and SohGui/ResolutionEditor.cpp register their
// widgets purely through RegisterMenuInitFunc / RegisterMenuUpdateFunc static
// initializers and export nothing anything references, and soh_port was the one
// OoT archive linked without WHOLE_ARCHIVE, so the linker dropped both members
// -- the Anchor page shipped with columnCount = 2 and zero widgets, whose
// unconsumed SetNextWindowPos undocked the game window, and the resolution
// editor never appeared in Settings / Graphics on any platform.
// Asserts the registrars RAN by the exact size of the registries they populate,
// naming neither symbol (a reference would un-elide them by itself). Returns 0
// on pass, non-zero on fail.
int OoT_MenuRegistrars_RunHeadless(void);
// OoT netplay / Anchor / DummyPlayer / GameInteractor fixes (#1751, #1750;
// games/oot/soh/oot_netplay_fixes_test.cpp): verifies HandlePacket_PlayerUpdate
// missing-key defaults & complete payload updates, DummyPlayer_Update unk_862
// clamping past GID_MAXIMUM, and GameInteractor::IsGameplayPaused /
// IsPlayerInControl null-PlayState guards. Pure (no display, no ROM, no
// connection). Returns 0 on pass, non-zero on fail.
int OoT_NetplayFixes_RunHeadless(void);
// Tier-4 combo-settings ROWS (games/oot/soh/soh_combo_settings_rows_test.cpp,
// #655): the six gCombo.Rando.* keys are SohMenu rows -- in the tier-4 Combo
// section's Cross-Game Rules page since #497 step 6 moved them off their interim
// host -- not the pop-out pane PR #652 shipped. Builds a SohMenu headless, calls
// the real AddMenuCombo(), and drives the rows' PreFuncs/Callbacks --
// asserting ADR 0004 §4.2's marker is in each row's NAME, that no row binds one
// of the keys as a CVar widget (which would be a second, ungated writer), and
// that once the record is frozen every row is read-only with the MODEL's reason
// and shows the SAVE's values while its Callback cannot move the store. Needs
// the display-free shared bring-up (the keys live in the CVar store). Returns 0
// on pass, non-zero on fail.
int OoT_ComboSettingsRows_RunHeadless(void);
// The UI snapshot harness (games/oot/soh/soh_ui_snapshot.cpp): renders SoH's own
// menu pages and every page this project added into PNGs, a text log and a
// manifest under RSBS_UI_SNAPSHOT_OUT, and asserts STRUCTURE only (drawn, not
// blank, reachable, converged, isolated). Needs a window; `ui` label.
// Returns 0 on pass, non-zero on fail.
int OoT_UiSnapshot_Run(const char* pages, const char* outDir);
// SohMenu capability gating and the shared-intent marker
// (games/oot/soh/soh_menu_capability_test.cpp, #497 steps 3 and 5). ADR 0004 §5:
// a row may declare a capability and must render disabled-WITH-REASON when it is
// absent. Driven non-vacuously through both answers of a REAL capability -- MM's
// item pool is un-registered and re-registered around the assertions -- plus §6's
// four presentation states and the §4.2 marker pass over a production section
// (Dev Tools, the one that registers ROM-free). Needs the display-free shared
// bring-up: AddMenuDevTools reads CVars while it registers. Returns 0 on pass.
int OoT_MenuCapabilityGating_RunHeadless(void);
// The tier-4 Combo section (games/oot/soh/soh_menu_combo_section_test.cpp, #497
// step 6): ADR 0004 §4's ninth top-level header, its two shipped pages, the
// pointer row left on the interim host so a persisted "Cross-Game" sidebar
// selection is not stranded, the seven window rows' CVar/WindowName pairs, and
// the contributed-page extension point lane G hangs #682's MM enhancement rows
// off. Needs the display-free shared bring-up for the same reason the row above
// does. Returns 0 on pass, non-zero on fail.
int OoT_MenuComboSection_RunHeadless(void);
// The curated MM enhancement page (games/oot/soh/soh_menu_mm_enhancements_test.cpp,
// #682): MM's own menu TU is excluded from the single exe, so its enhancement
// toggles had no widget anywhere -- #653 is what that cost. This row is the
// PRESENTATION half: the contributed Combo page is registered, every
// RSBS::kHostedMmEnhancements key has a row bound to exactly that key inside the
// one column the page draws, and each row's ADR 0004 §5 presentation matches its
// manifest liveness class (driven twice, because ApplyPresentation runs from a
// PreFunc with its own name as the base). Synthetic Partial/Dormant rows drive
// the disabled path, which the all-Live shipped manifest otherwise never
// exercises. Needs the same display-free shared bring-up as the two rows above.
// Returns 0 on pass, non-zero on fail.
int OoT_MenuMmEnhancementRows_RunHeadless(void);
// MM's randomizer options and tricks as Combo pages
// (games/oot/soh/soh_menu_mm_randomizer_pages_test.cpp; ADR 0004's 2026-09-27
// host amendment): the registered rows equal MM's descriptor table, sit in the
// page model's columns, carry its states and write only through the gated
// writers. Same display-free shared bring-up as the row above. Returns 0 on pass.
int OoT_MenuMmRandomizerPages_RunHeadless(void);
// MM single-exe hook dispatch (games/mm/2s2h/mm_hook_dispatch_test.cpp, #511 /
// #438): the COND_* macros park registrations in the MM-owned S2H::GameHooks
// registry, but ShouldActorInit / OnActorInit / OnActorDraw / OnOpenText
// dispatched through upstream names that reach OoT's gated wrappers or
// mm_stubs.c no-ops -- so 21 TUs' chest-model rewrites and 24 TUs' rando text
// overrides were registered and never run. Returns 0 on pass, non-zero on fail.
int MM_HookDispatch_RunHeadless(void);
// MM playtime seed (games/mm/2s2h/mm_playtime_seed_test.cpp, #513): with
// lastTimeLog unseeded (0), SavingEnhancements_AdvancePlaytime accrued now-0 --
// a full Unix epoch -- into the persisted filePlaytime. The fix treats the zero
// as the seed. Returns 0 on pass, non-zero on fail.
int MM_PlaytimeSeed_RunHeadless(void);
// MM registrar coverage (games/mm/2s2h/mm_registrar_coverage_test.cpp, #516):
// BenPort.cpp's exclusion elided InitOTR's whole registration list, so
// CustomItem / CustomMessage / RegisterSavingEnhancements / RegisterAutosave
// were absent from the binary. They are re-homed into MM_Rando_Init; this row
// drives that production entry point and asserts each one's registry actually
// filled. Complements the CI symbol allowlist, which can only prove the
// symbols LINKED -- and which cannot attribute RegisterAutosave at all, since
// OoT ships a static twin of that name. Returns 0 on pass, non-zero on fail.
int MM_RegistrarCoverage_RunHeadless(void);
// RO_CLOCK_SHUFFLE's Songs handlers (games/mm/2s2h/mm_clock_shuffle_songs_test.cpp,
// #678): BetterSongOfDoubleTime.cpp and SkipSoTCutscenes.cpp register only
// through a file-scope RegisterShipInitFunc, so plain-archive 2ship_enh dropped
// both objects -- two dead enhancements, and with them the only callers of
// Rando::ClockShuffle's half-day ownership API. Now carved into the
// WHOLE_ARCHIVE'd 2ship_enh_clockshuffle; this row asserts both TUs are in the
// link AND that their registrars run when their CVar is driven. Needs the
// display-free shared bring-up first (CVarSetInteger). Returns 0 on pass,
// non-zero on fail.
int MM_ClockShuffleSongs_RunHeadless(void);
// Shuffle Time's Final Hours (games/mm/2s2h/mm_clock_shuffle_final_hours_test.cpp,
// #1229): with Shuffle Time on an unowned half-day is never playable, and when
// none is left the moon falls at the end of the last owned one (OoTMM's rule);
// 2Ship's terminal window handed out Night 3's 00:00-06:00. Drives the real
// EnTest4 pre-update hook and the VB hooks over a stand-in play state, and
// restores everything it touches. Returns 0 on pass, non-zero on fail.
int MM_ClockShuffleFinalHours_RunHeadless(void);
// Shuffle Time's first MM arrival (games/mm/2s2h/mm_clock_shuffle_first_arrival_test.cpp,
// #1415): a half-day found in Ocarina of Time is owned when the arrival's
// OnSaveLoad re-dispatch picks the cycle's starting half-day. Drives the real
// MM_Play_ConsumeStartupEntrance after the boot chain's OnSaveLoad disarm, and
// the first gameplay frame's drain over a stand-in play state; restores
// everything it touches. Returns 0 on pass, non-zero on fail.
int MM_ClockShuffleFirstArrival_RunHeadless(void);
// The song-teacher hooks (games/mm/2s2h/mm_song_teacher_hooks_test.cpp,
// #1071): the nine StoryCutscenes/SkipLearning*.cpp TUs register only through a
// file-scope RegisterShipInitFunc, so plain-archive 2ship_enh dropped all nine
// and every song-teacher check in Termina could give the vanilla song instead of
// the seed's item. Asserts each one arms under the production rando path and
// that the Epona and Healing hooks survive a missing play state. Needs the
// display-free shared bring-up first. Returns 0 on pass, non-zero on fail.
int MM_SongTeacherHooks_RunHeadless(void);
// #1426's MM runtime parity with OoTMM (games/mm/2s2h/mm_runtime_parity_test.cpp):
// Skip Boss Introductions arms on a rando file with the key untouched (SoH's
// IS_RANDO default), and Lenient Goron Spikes' three verdicts, its IS_RANDO
// default and its order-independence from Goron Rolling Ignores Magic. Needs the
// display-free shared bring-up first. Returns 0 on pass, non-zero on fail.
int MM_RuntimeParity_RunHeadless(void);
// The 2Ship fixes ported from #1754 and #1755 (games/mm/2s2h/mm_upstream_fixes_1754_test.cpp):
// Pause Owl Warp's Soaring, Ocarina and button gate, the Saria's Song restricted-song text,
// the soulless-alien cue, telescope inversion, En_Rail_Skb's reset, Ammo Buyback's arrows,
// Auto Bank Deposit's milestones and Fix Deku Butler Shock Animation. Needs the display-free
// shared bring-up first. Returns 0 on pass, non-zero on fail.
int MM_UpstreamFixes1754_RunHeadless(void);
// #1883 (tracker #1754): MM Better Owl Warp Menu (2Ship 2a9dd1da1, upstream PR 1572). Display-free and ROM-free;
// body in games/mm/2s2h/mm_better_owl_warp_menu_test.cpp.
int MM_BetterOwlWarpMenu_RunHeadless(void);
// #1919 (tracker #1917): MM No Random Drops stray fairy exception (2Ship 6d9dffcf1, upstream PR 2049).
// Display-free and ROM-free; body in games/mm/2s2h/mm_no_random_drops_stray_fairy_test.cpp.
int MM_NoRandomDropsStrayFairy_RunHeadless(void);
// #1754: Song of Soaring (2Ship e3bfae008 + 74e519def) and Bank Reward (2Ship 2056ebc7a) hint
// options (games/mm/2s2h/mm_hint_options_1754_test.cpp): descriptors, HintSources Listed and
// Resolve, Legacy/Textbox parity, and OnOpenText hooks. Needs the display-free shared bring-up
// first. Returns 0 on pass, non-zero on fail.
int MM_HintOptions1754_RunHeadless(void);
// #1754 / #1853: Transformation Mask Hints option (games/mm/2s2h/mm_transformation_mask_hints_test.cpp):
// descriptor, HintSources Listed/Resolve/Legacy parity, and EnTalk 0x1C18 OnOpenText hook.
// Needs the display-free shared bring-up first. Returns 0 on pass, non-zero on fail.
int MM_TransformationMaskHints_RunHeadless(void);
// #1587 stage A (games/mm/2s2h/mm_shared_saria_test.cpp): under the frozen Shared Sun's
// Song / Shared Saria's Song MM's GeneratePools pools no copy of its own, and a shared
// Saria's Song runs none of 2Ship's prompt, hint or removal. Need the display-free
// shared bring-up first. Return 0 on pass, non-zero on fail.
int MM_SharedSongPoolSkip_RunHeadless(void);
int MM_SharedSariaHooks_RunHeadless(void);
// #1755: Majora's Mask cutscene skips (games/mm/2s2h/mm_cutscene_skips_test.cpp).
// Returns 0 on pass.
int MM_CutsceneSkips_RunHeadless(void);
// The MM rando minigame reward hooks (games/mm/2s2h/mm_minigame_offer_hooks_test.cpp):
// a rupee that stands in for an open check is not given on top of it (#1216).
// Drives the Rando/ActorBehavior hooks through OnFileLoad against a calloc'd
// play state. Needs the display-free shared bring-up first. Return 0 on pass.
int MM_GalleryRupeeStandIn_RunHeadless(void);
// Same TU: the Doggy Racetrack reward follows the vanilla selector and is
// given once per cycle (#1219).
int MM_DoggyRaceReward_RunHeadless(void);
// Same TU: the Deku Playground, the lab fish and Flat's tomb arm their check
// once per cycle (#1220).
int MM_MinigameRepeatGuards_RunHeadless(void);
// The monkey's destroy-time Sonata (games/mm/2s2h/mm_monkey_destroy_sonata_test.cpp,
// #1203): unloading the tied-up monkey after its choice teaches the Sonata in a
// vanilla save only; a rando save gets the seed's item through the check and
// no song. Needs the display-free shared bring-up first. Returns 0 on pass.
int MM_MonkeyDestroySonata_RunHeadless(void);
// #1203 guards from the Woodfall forensics, green before and after the fix:
// an MM song crossed from Hyrule lands as its quest bit and free play accepts it
// (games/mm/2s2h/mm_crossing_song_playable_test.cpp), and the Woodfall platform's
// Sonata trigger box (games/mm/2s2h/mm_woodfall_sonata_trigger_test.cpp). Both
// need the display-free shared bring-up first. Return 0 on pass.
int MM_CrossingSongPlayable_RunHeadless(void);
int MM_WoodfallSonataTrigger_RunHeadless(void);
// #1062/#1099 guard (games/mm/2s2h/mm_ocarina_dpad_test.cpp): with
// gSettings.CustomOcarina.Dpad on, each D-pad direction plays its C-button
// twin's note through MM's real AudioOcarina_Update and four songs play on the
// D-pad in free play. Needs the display-free shared bring-up. Returns 0 on pass.
int MM_OcarinaDpad_RunHeadless(void);
// Majora's Mask tree shuffle (games/mm/2s2h/mm_tree_shuffle_test.cpp, #1121):
// the option, its page row, the 53 tree checks and the pool switch; then the
// tree behaviour arming from ActorBehavior::OnFileLoad and running. Both need
// the display-free shared bring-up first. Return 0 on pass.
int MM_TreeShuffle_RunHeadless(void);
int MM_TreeShuffleHooks_RunHeadless(void);
// Majora's Mask wonder item shuffle (games/mm/2s2h/mm_wonder_items_test.cpp,
// #1406): the option, its page row, the 116 wonder item checks, the id runs the
// hooks index and the pool switch; then the behaviour arming from
// ActorBehavior::OnFileLoad and running. Both need the display-free shared
// bring-up first. Return 0 on pass.
int MM_WonderItems_RunHeadless(void);
int MM_WonderItemsHooks_RunHeadless(void);
// Majora's Mask beehive shuffle and the extra / Keaton grass rows
// (games/mm/2s2h/mm_hive_grass_shuffle_test.cpp, #1410): the hive option, its
// page row, the 19 hive checks and the pool switch; the 171 grass rows behind
// Shuffle Grass Drops; then ObjComb.cpp's and ObjGrass.cpp's hooks arming from
// ActorBehavior::OnFileLoad and identifying their checks. All three need the
// display-free shared bring-up first. Return 0 on pass.
int MM_HiveShuffle_RunHeadless(void);
int MM_ExtraGrassShuffle_RunHeadless(void);
int MM_HiveGrassShuffleHooks_RunHeadless(void);
// Majora's Mask butterfly shuffle (games/mm/2s2h/mm_butterfly_shuffle_test.cpp,
// #1407): the option, its page row, the 25 butterfly checks, their hint areas
// and the pool switch; then the butterfly behaviour arming from
// ActorBehavior::OnFileLoad and running. Same bring-up as the tree rows.
// Return 0 on pass.
int MM_ButterflyShuffle_RunHeadless(void);
int MM_ButterflyShuffleHooks_RunHeadless(void);
// Majora's Mask's shop and Tingle price modes (games/mm/2s2h/mm_shop_prices_test.cpp,
// #1427): the options, their page rows and the logic tiers; then the price pass
// over a real pool generation and its determinism. Both need the display-free
// shared bring-up first. Return 0 on pass.
int MM_ShopPrices_RunHeadless(void);
int MM_ShopPricesPool_RunHeadless(void);
// Majora's Mask's Tingle maps (games/mm/2s2h/mm_tingle_maps_test.cpp, #1499): one
// copy of each map in a real pool generation (none of a starting map); then every
// surface of a shop slot holding an owned map names the junk it sells, once. Both
// need the display-free shared bring-up first. Return 0 on pass.
int MM_TingleMapPool_RunHeadless(void);
int MM_TingleMapDisplay_RunHeadless(void);
// Backport M8 (games/mm/2s2h/mm_ocarina_dive_test.cpp, 2Ship #1842/#1847/#1853): the
// always-on ocarina-dive registrant is linked and gives a hover exactly two grace
// frames, and Faster Song Playback leaves a falling song alone. Needs the
// display-free shared bring-up first (it runs MM_Rando_Init). Return 0 on pass.
int MM_OcarinaDive_RunHeadless(void);
// #1843 (games/mm/2s2h/mm_fierce_deity_sheaths_test.cpp, 2Ship upstream PR 1606 /
// upstream PR 1623): the always-on Fierce Deity sheaths registrant is linked and leaves
// human Link and unmodded Fierce Deity sheathDLists unchanged. Needs the display-free
// shared bring-up first (it runs MM_Rando_Init). Return 0 on pass.
int MM_FierceDeitySheaths_RunHeadless(void);
// The curated MM enhancement keys' liveness evidence
// (games/mm/2s2h/mm_enhancement_toggles_test.cpp, #682): the EVIDENCE half of the
// pair above, MM-side because the registries are. Per key: exactly one
// S2H::ShipInit registrar under the CVar the menu row writes, the registry empty
// with the key off, exactly one registrant with it on, and nothing in the other
// keys' registries -- arming one at a time is what makes the attribution exact.
// It is the only possible gate for MM's RegisterAutosave, whose name OoT's static
// twin satisfies. Its last leg drives the real MM_GameOver_Update from
// GAMEOVER_DEATH_FADE_OUT with gEnhancements.Kaleido.GameOver cleared and then
// set, because that key has no registrar at all and its read site IS its
// evidence (#653's recommended lock). Needs the display-free shared bring-up.
// Returns 0 on pass, non-zero on fail.
int MM_EnhancementToggles_RunHeadless(void);
// Entrance -> region cache boundary (games/mm/2s2h/mm_entrance_region_cache_test.cpp,
// #659): Rando::Logic::Regions is filled by eighteen ShipInit registrars in link
// order, and the cache inside GetRegionIdFromEntrance used to be guarded on its
// own emptiness -- a lookup against a PARTIALLY populated graph built a
// non-empty map and froze it, so every entrance owned by a not-yet-run registrar
// resolved to RR_MAX forever. This row drives the real MM_Rando_Init and reads
// whether anything looked an entrance up mid-registration (the probe #659 asked
// for; link order is not answerable statically), then locks the fix by reducing
// Regions to one region, missing a lookup, restoring, and demanding the right
// answer. Needs the display-free shared bring-up first (MM_Rando_Init's
// registrars read ConsoleVariables). Returns 0 on pass, non-zero on fail.
int MM_EntranceRegionCache_RunHeadless(void);
// MM tracker registration surface (games/mm/2s2h/mm_trackers_gui_test.cpp,
// #392): the four MM tracker windows must register on a Gui under
// "MM "-prefixed names (SoH owns the unprefixed ones and Gui::AddGuiWindow
// rejects duplicates), and their Draw/Update path must be inert unless MM is
// the active game (unified gSaveContext storage — an ungated MM tracker
// would read OoT bytes through MM's layout). Needs the display-free shared
// bring-up first (ConsoleVariables/Config/Console). Returns 0 on pass,
// non-zero on fail.
int MM_TrackersGui_RunHeadless(void);
// W6-DEV (#1238 slice 3, games/mm/2s2h/mm_dev_viewers_test.cpp): MM's Event Log
// window registers de-collided, gates on GAME_MM, toggles/closes cleanly, and
// wires OnFlagUnset / OnSceneFlagUnset hooks.
int MM_DevViewersGate_RunHeadless(void);
// OoT's twin (games/oot/soh/oot_windows_gate_test.cpp, #797): the eight SoH
// windows that read or write OoT save/play state must run no Draw, Update or
// menu-embed DrawElement body unless OoT is the running game. Same bring-up.
// Returns 0 on pass, non-zero on fail.
int OoT_WindowsGate_RunHeadless(void);
// src/common/tests/test_combo_spoiler_window.c — same bridge shape: the
// spoiler window's ctor reads ConsoleVariables off the Ship::Context
// singleton, so its body needs the display-free shared bring-up below.
int Combo_SpoilerWindow_RunHeadless(void);
// src/common/tests/test_combo_mm_options_page.c — the MM options pages' view
// model (the pane it replaced was a window; the bridge shape stayed, because
// the model's init brings up the tier-4 settings window, whose ctor reads
// ConsoleVariables off the Ship::Context singleton).
int Combo_MMOptionsPage_RunHeadless(void);
// src/common/tests/test_combo_tracker_view.c — the combo tracker's per-game
// adapters (#458). Needs the shared bring-up because the OoT authoring seam
// constructs a real Rando::Context. test_combo_tracker_window.c is the
// window's lock — same bridge shape as the spoiler window above.
int Combo_TrackerView_RunHeadless(void);
int Combo_TrackerWindow_RunHeadless(void);
// src/common/tests/test_combo_item_view.c (#458 U1a) - the unified item view
// over OoT's item adapter and the shared-resource pool. Same bridge shape.
int Combo_ItemView_RunHeadless(void);
// src/common/tests/test_combo_item_tracker_window.c (#458 U2) - the unified Item
// Tracker overlay's lock. Same bridge shape as the tracker window's.
int Combo_ItemTrackerWindow_RunHeadless(void);
// games/mm/2s2h/mm_rando_options_test.cpp (#497 step 4, #499): the option TABLE
// and the paired PROFILE. Both bodies live in an MM TU because they drive
// Rando::StaticData::Options and Rando::Foreign::ResolvePairedProfile, which
// need MM's headers — this file must never acquire them. Return 0 on pass.
int MM_RandoOptions_RunHeadless(void);
int MM_PairedProfile_RunHeadless(void);
// #1587 stage A (same TU): the Shared Sun's Song / Shared Saria's Song force MM's own
// rows in a paired profile, from the keys, while offered.
int MM_SharedSongRowCoupled_RunHeadless(void);
// games/mm/2s2h/mm_placement_confinement_test.cpp (#1502): MM's placement settings
// as the single bag's host groups, and the fold of the four options. MM-side for
// the same reason (2Ship's PlacementConstraints and the live save's options). The
// world check runs after a real paired generation. Return 0 on pass.
int MM_PlacementConfinement_RunHeadless(void);
int MM_PlacementConfinedWorld_Check(void);
int MM_PlacementDefaultWorld_Check(void);
int MM_PlacementAnywhereWorld_Check(void);
// games/mm/2s2h/mm_trick_table_test.cpp (#578 part 1): MM's per-trick
// vocabulary. MM-side for the same reason as the two above — they drive
// Rando::StaticData::Tricks, Rando::Logic::CanKillEnemy and
// Rando::Logic::Regions. The table bridge is graph-free and runs in the
// display-free tier; the GBT bridge needs the region graph. Return 0 on pass.
int MM_TrickTable_RunHeadless(void);
// games/mm/2s2h/mm_locations_view_test.cpp (#1101 lane R3): Randomizer > MM
// Locations' model over MM's check table and gRando.ExcludedChecks. Return 0 on pass.
int MM_LocationsView_RunHeadless(void);
int MM_TrickGbtGate_RunHeadless(void);
// games/mm/2s2h/mm_trick_bindings_test.cpp (#578 part 2): the table-driven
// red/green lock on every trick binding part 2 authored. Needs the region graph
// for the same reason the GBT bridge does. Return 0 on pass.
int MM_TrickBindings_RunHeadless(void);
// games/mm/2s2h/mm_spoiler_identity_test.cpp (#610): the spoiler-drop identity
// gate on the cross-game commit, and the foreign-pickup durable-record gate.
// MM-side for the same reason as the two above — they drive
// Rando::Spoiler::LoadFromFile/ApplyToSaveContext and
// Rando::Foreign::RecordForeignPickup. Return 0 on pass.
int MM_SpoilerIdentity_RunHeadless(void);
int MM_SpoilerDropToast1755_RunHeadless(void);
int MM_ForeignPickupGate_RunHeadless(void);
// games/mm/2s2h/mm_rando_polish_test.cpp (2Ship backport M4): the Check
// Tracker's plain scene names and the spoiler-load unknown-item refusal.
// Return 0 on pass.
int MM_RandoPolish_RunHeadless(void);
// #1055: where a paired spoiler goes when its seed-named file is another
// identity's (same file, MM_Rando_ChoosePairedSpoilerName). Return 0 on pass.
int MM_PairedSpoilerName_RunHeadless(void);
// games/mm/2s2h/mm_combo_settings_test.cpp (#498, ADR 0011 increment 1): the
// COMBO-LEVEL arrival identity gate. MM-side because it drives the REAL
// MM_Rando_PairOnCrossGameArrival, and because reaching its combo leg means
// first satisfying its MM-profile leg. Returns 0 on pass.
int MM_ComboSettingsGate_RunHeadless(void);
// src/common/tests/test_combo_settings.c (ADR 0011 increment 2): the tier-4
// AUTHORING surface. Needs the shared bring-up because the six gCombo.Rando.*
// keys live in the CVar store on the Ship::Context singleton — the increment-1
// rows in the same file deliberately run WITHOUT one. Returns 0 on pass.
int Combo_SettingsAuthoring_RunHeadless(void);
// src/common/tests/test_combo_settings_window.c — the combo settings pane's
// window lock; same bridge shape as the MM options pane above.
int Combo_SettingsWindow_RunHeadless(void);
// games/mm/2s2h/mm_death_decline_autosave_test.cpp (ADR 0009 decision 4b,
// #590/#625): MM's cross-game death-decline exit is an autosave point iff the
// Autosave enhancement is on -- a whole-file commit after the revive, clock
// reset -- and writes nothing with it off. MM-side because it drives the real
// MM_Combo_GameOverExitToOoT and RegisterAutosave. Returns 0 on pass.
int MM_DeathDeclineAutosave_RunHeadless(void);
// Pre-freeze discipline (#638 / #626), one TU per game:
//   games/mm/2s2h/mm_scene_flag_freeze_test.cpp and
//   games/oot/soh/oot_scene_flag_freeze_test.cpp.
// Both games keep the CURRENT scene's flags in the live PlayState and copy them
// into gSaveContext only on a scene transition (Actor_CleanupContext), which a
// cross-game departure never reaches: the entrance switch freezes the instant
// nextEntrance is assigned and the switch then kills the gamestate without
// Play_Destroy, so every flag set during the final scene visit was frozen as
// unset and the pickup respawned on the return leg (#635's heart-piece dupe).
// The MM row also locks #626: an F10 during MM's game-over screen bypasses the
// kaleido death exit PR #625 guarded and froze health == 0, which the suspend
// harvest then handed to OoT as the shared CONSUMABLE bar. Both drive the two
// REAL freeze drivers (Combo_CheckEntranceSwitch and
// Combo_FreezeActiveGameForHotSwap). Return 0 on pass.
int MM_SceneFlagFreeze_RunHeadless(void);
int OoT_SceneFlagFreeze_RunHeadless(const char* sourceDir); // checkout root: #1642's source leg
// #849 / #803's load leg: after a load, OoT's check statuses follow the save
// half that was loaded, not the .sav's tracker section. Drives OoT's OnLoadFile
// seam over a real .redsave; games/oot/soh/oot_check_state_load_test.cpp.
int OoT_CheckStateLoad_RunHeadless(void);
int MM_PauseSaveReload_RunHeadless(void);
// #1635: an OoT host of an MM item held or queued at a quit is given after the
// reload, once; games/oot/soh/oot_foreign_hold_quit_test.cpp. Its MM twin keeps
// a held host eligible through a commit, a moon crash, a cycle reset and a load;
// games/mm/2s2h/mm_foreign_hold_quit_test.cpp.
int OoT_ForeignHoldSurvivesQuit_RunHeadless(void);
int MM_ForeignHoldSurvivesQuit_Run(void);
// #1217: under Shuffle Jabber Nuts the Deku Theater leader gives the seed's item
// and no vanilla capacity upgrade; games/oot/soh/oot_deku_theater_prize_test.cpp.
int OoT_DekuTheaterPrize_RunHeadless(void);
// #1800: SoH 63597ec63's game-side hunks: the diving-game Zora needs the Zora
// Jabber Nut, and a super cucco needs the Grab ability;
// games/oot/soh/oot_diving_zora_talon_cucco_test.cpp.
int OoT_DivingZoraTalonCucco_RunHeadless(void);
// Backport bundle O6 (SoH #6795, #6798, #7183): HasItem's folded boss-soul and
// overworld-door answers, and the shuffled-drop despawn exemption;
// games/oot/soh/oot_has_item_fold_test.cpp.
int OoT_HasItemFold_RunHeadless(void);
// #1163 / #1159: loading a paired file reconciles OoT's live save with the
// shared pool before anything is earned or spent. Drives OoT's OnLoadFile seam
// over a real .redsave; games/oot/soh/oot_load_reconcile_test.cpp.
int OoT_LoadReconcile_RunHeadless(void);
// #661: the Happy Mask Shop interior pair is the OoT<->MM crossing and must
// never enter OoT's own entrance-shuffle pools. Both bodies live in
// games/oot/soh/oot_entrance_pin_test.cpp. The pool probe is ROM-free and
// display-free (it only needs the rando region graph); the generated-seed lock
// runs a real fill with interior shuffle ALL + mixed + decoupled and therefore
// needs the display bring-up, like the other rando-tier rows. Return 0 on pass.
int OoTTest_EntrancePinPool(void);
int RandoTest_EntrancePinGenerated(void);
// #1749: pins for three SoH refactors (Text moved to custom-message, the 3drando CustomMessages helpers and
// Getuint32_t removed, AssumeEntrancePool's Spirit return exempted by region key). ROM-free and display-free;
// body in games/oot/soh/oot_rando_refactor_pins_test.cpp. Return 0 on pass.
int OoTTest_RandoRefactorPins(void);
// SoH #6474 + #7383 hunks 2 and 3: the Save Editor's player-name text box stores the typed text in the
// game's PAL or NTSC encoding (spaces from the first NUL on) and shows a stored name as its text. ROM-free
// and display-free; body in games/oot/soh/oot_save_editor_name_input_test.cpp. Return 0 on pass.
int OoTTest_SaveEditorNameInput(void);
// #1848 (slice of #1752): Mod Menu group selection/drop and Save Editor state flag names;
// ROM-free and display-free, body in games/oot/soh/oot_dev_tools_1752_test.cpp. Return 0 on pass.
int OoTTest_ModMenuGroupSelect(void);
int OoTTest_SaveEditorStateNames(void);
// #999: a Range price setting's tracker minimum is min(range 1, range 2) * 5 in
// either slider order. ROM-free and display-free; body in
// games/oot/soh/oot_price_range_test.cpp. Return 0 on pass.
int OoTTest_PriceRangeMinimum(void);
// SoH #7383 (backport O35): the Save Editor's player-name encode and decode round-trip every
// character and code the PAL and NTSC tables cover, and a language change keeps the name. ROM-free and
// display-free; body in games/oot/soh/oot_save_editor_name_test.cpp. Return 0 on pass.
int OoTTest_SaveEditorNameEncoding(void);
// #1420: Ship of Harkinian's tracker fixes in the unified tracker's OoT pane (the
// tower chest under Triforce Hunt, where Available Checks starts, the credits item
// pane, entrance names, the pause screen's list). ROM-free; the display-free shared
// bring-up for the CVar store. Body in games/oot/soh/oot_tracker_soh_fixes_test.cpp;
// returns its failure count. Wrapper: Test_OoTTrackerSohFixes, beside
// twoship-import-mm-keys.
int OoTTest_TrackerSohFixes(void);
// #948: in a paired world the night Market's Happy Mask Shop door is a
// scene-exit door, so the crossing works at night. ROM-free and display-free;
// body in games/oot/soh/oot_mask_shop_night_door_test.cpp. Return 0 on pass.
int OoT_MaskShopNightDoor_RunHeadless(void);
// #1336: func_80096A74 guards camId == -1 through VB_SHOULD_LOAD_BG_IMAGE, and
// Goron.cpp registers RegisterGoronMessages in ShipInit ("IS_RANDO"). ROM-free
// and display-free; body in games/oot/soh/oot_room_bg_cam_guard_test.cpp.
int OoT_RoomBgCamGuard_RunHeadless(void);
// #1588: z_parameter.c and z_boss_va.c query VB hooks instead of randomizer state directly,
// RandomizerOnVanillaBehaviorHandler answers them, and RemoveAllQueuedHooks drains queued hooks.
int OoT_VanillaMagicBoundary_RunHeadless(const char* sourceDir);
// #1755: seven small MM options (PictoBoxOnCUp, AlwaysShowShrineFeathers, DashAfterRoll, AlwaysFindRockSirloin,
// FishermanJumpingGame, Persistent Bunny Hood per file (2Ship upstream PR 1933), Extra Powder Kegs (2Ship upstream PR
// 1600)). Display-free and ROM-free; body in games/mm/2s2h/mm_small_options_1755_test.cpp.
int MM_SmallOptions1755_RunHeadless(void);
// #1927 (tracker #1755): MM Curiosity Shop Refills (2Ship upstream PR 1465/1518/1523/1752) and Ammo Buyback Seahorse.
// Display-free and ROM-free; body in games/mm/2s2h/mm_curiosity_shop_refills_1755_test.cpp.
int MM_CuriosityShopRefills1755_RunHeadless(void);
// #1884 (tracker #1755): Treasure Chest Shop maze enhancement (Off, Full Height, Tiered; 2Ship upstream PR 1830).
// Display-free and ROM-free; body in games/mm/2s2h/mm_treasure_chest_shop_maze_test.cpp.
int MM_TreasureChestShopMaze1755_RunHeadless(void);
// #1926 (tracker #1755): Boss Health Multiplier (2Ship upstream PR 1735) and Goron Rolling Spikes Require Shield
// (2Ship upstream PR 1818). Display-free and ROM-free; body in games/mm/2s2h/mm_difficulty_options_1755_test.cpp.
int MM_DifficultyOptions1755_RunHeadless(void);
// #702: the per-area exclude-location groups reach OoT's settings fingerprint at
// their shipped sizes, whichever archives are mounted. Body in
// games/oot/soh/oot_settings_fold_test.cpp. Runs a real generation, so it needs
// the display bring-up like the other rando-tier rows. Return 0 on pass.
int RandoTest_SettingsFoldExcludes(void);
// #952: two real paired generations that differ in one MM option print the same
// five icons and different fingerprints beside them. Body in
// games/oot/soh/oot_combo_identity_display_test.cpp. Return 0 on pass.
int RandoTest_ComboIdentityDisplayWorld(void);
// #855: the scrub's offer textbox follows Scrub Hint Text, not Merchant Hint Text.
// Body in games/oot/soh/oot_scrub_text_hint_test.cpp. Return 0 on pass.
int RandoTest_ScrubTextHintSetting(void);
// #1749 / #1917: the last bean's price and text, the bought carpet salesman's text, and a
// disguised ice trap's name and colour at merchants and the Skulltula house, and the
// get-item skip's adjusted category (a source anchor read under @p sourceDir). Body in
// games/oot/soh/oot_merchant_text_fixes_test.cpp. Return 0 on pass.
int RandoTest_OoTMerchantTextFixes(const char* sourceDir);
// #2007: every shuffled drop and fairy spawn in the ten OoT randomizer files checks
// for a null result before dereferencing it (read under @p sourceDir). Body in
// games/oot/soh/oot_shuffled_drop_guard_test.cpp. Return 0 on pass.
int OoT_ShuffledDropGuardTest_Run(const char* sourceDir);
// #1187: CustomMessage::Replace returns when the replacement contains the search
// string; a map's text names the map; every compass opens the compass text. Bodies
// in games/oot/soh/oot_custom_message_text_test.cpp. Return 0 on pass.
int OoT_CustomMessageReplaceTest_Run(void);
int RandoTest_MapCompassText(void);
// #1746: missing translations fall back to English and round-trip through
// itemNameToEnum; articles sit in their language's slot; colour codes are
// well-formed; area and trial names read back. Body in
// games/oot/soh/oot_custom_message_text_test.cpp. Return 0 on pass.
int OoT_ItemTextTest_Run(void);
// #1746: trick display names, Hard Ground Jumps description, quoted trick
// cross-reference and spoiler-log enabledTricks lookup (SoH c021a0e8a,
// 692ef416e). Body in games/oot/soh/oot_trick_text_1746_test.cpp. Return 0 on pass.
int OoT_TrickText1746Test_Run(void);
// #1749: tricks saved by name tag (SoH 4cae79fd8 / upstream PR 6267): the stored
// list's reader, writer and frozen legacy numbers. Body in
// games/oot/soh/oot_trick_name_tags_test.cpp. Return 0 on pass.
int OoT_TrickNameTagsTest_Run(void);
// #1844 (slice of #1746): OoT grass and Market Guard House GS short names,
// spoiler names, locationNameToEnum lookup and ParseExcludedLocationsJson (SoH
// 7899b6a04). Body in games/oot/soh/oot_grass_names_1746_test.cpp. Return 0 on pass.
int OoT_GrassNames1746Test_Run(void);
// #1906 (slice of #1746): Progressive Ocarina int32_t count, Fire Arrows clear
// cast, and a source-text check that debugconsole set_slot carries the 0..2
// bounds check (SoH 490e13616 / upstream PR 7051).
// Body in games/oot/soh/oot_warnings_tail_1746_test.cpp. Return 0 on pass.
int OoT_WarningsTail1746_RunHeadless(const char* sourceDir);
// #1556: MM's CustomMessage::AddLineBreaks places its newlines and box breaks where
// the font widths say. Body in games/mm/2s2h/mm_custom_message_line_breaks_test.cpp.
// Return 0 on pass.
int MM_CustomMessageLineBreaks_RunHeadless(void);
// #1164 green pin: SoH's bombchu drop rule under the Bombchu Bag setting. Body in
// games/oot/soh/oot_shared_bombchu_test.cpp. Return 0 on pass.
int OoT_BombchuDropRuleTest_Run(void);
// #1736 (SoH 44909ab23, upstream PR 6949): Bombchus packs are junk under a Bombchu
// Bag; the second half of the same row. Body in
// games/oot/soh/oot_upstream_generation_1736_test.cpp. Return 0 on pass.
int OoT_JunkChuRefillsTest_Run(const char* sourceDir);
// #1736 (SoH 31c0d8554, upstream PR 7275): the pared playthrough beats each seed by
// itself. Body in games/oot/soh/oot_upstream_generation_1736_test.cpp. Return 0 on pass.
int OoT_PlaythroughParingTest_Run(void);
// #1218: a respawn out of the Ganon's Tower collapse keeps a shuffled, unfound
// Master Sword ungiven. Body in games/oot/soh/oot_master_sword_respawn_test.cpp.
// Return 0 on pass.
int OoT_MasterSwordRespawnTest_Run(void);
// #1169 XW3: a cross-game warp's arrival in OoT takes the seed's entrance override
// (and a grotto return's respawn), a door arrival does not, and before Entrance_Init
// the vanilla pad stands. Body in games/oot/soh/oot_warp_arrival_test.cpp. Return 0
// on pass.
int OoT_WarpArrivalTest_Run(void);
// SoH backport bundle O7: grotto void-outs and exits, a grotto hole under the
// Bunny Hood speed-up, the tracker's Ganon's Tower rows. Body in
// games/oot/soh/oot_grotto_void_test.cpp. Return 0 on pass.
int OoT_GrottoVoidTest_Run(void);
// #1289: a shuffled fairy is an item pickup, not a heal; #6405: only an EnElf takes
// the shuffled fairy's bottle path; #1296: ShuffleFairies_FairyExists checks the
// actor, not the address of its own local pointer. Bodies in
// games/oot/soh/oot_shuffled_fairy_test.cpp. Return 0 on pass.
int OoT_ShuffledFairyNoHealTest_Run(void);
int OoT_ShuffledFairyBottleGuardTest_Run(void);
int OoT_ShuffledFairyExistsTest_Run(void);
// #1407: Shuffle Butterfly Fairies stays out of the settings fold while off and
// its checks out of the pool; its hooks and Easy Butterfly Fairies' change nothing
// while off. Bodies in games/oot/soh/oot_butterfly_fairy_test.cpp. Return 0 on pass.
int OoT_ButterflyFairyShuffleTest_Run(void);
int OoT_ButterflyFairyHooksTest_Run(void);
// VB-affinity regression: MM's GameInteractor_* calls resolve to OoT's
// extern "C" wrappers in single-exe builds, and the two games' vanilla-
// behavior ordinals alias each other. The wrappers gate on the active game;
// these helpers (GameInteractor_Hooks.cpp) arm a veto hook to prove it.
bool GameInteractor_Should(int32_t flag, uint32_t result, ...);
void GameInteractor_TestArmVBVeto(int32_t flag);
void GameInteractor_TestDisarmVBVeto(void);
}

// Lifecycle unit tests — included directly to avoid static library link ordering issues
extern "C" {
#include "tests/test_game_lifecycle.c"
}

// Roundtrip SaveContext byte-integrity test (issue #262). Included at FILE
// SCOPE (compiled as C++), NOT inside the extern "C" block above: its body
// calls the C++-linkage ComboEntrance_Init/Entrance_RegisterDefaultLinks from
// entrance.h's C++ section. (Before #665 the reset was spelled Entrance_Init,
// the same spelling as OoT's C-linkage randomizer function; that hazard is gone
// with the rename, the placement stays.)
#include "tests/test_roundtrip_integrity.c"

// Shared-state plumbing smoke test (issue #264) — included like the lifecycle
// test (its own extern "C" block) to avoid static-library link ordering
// issues. It only references C-linkage ComboContext_* symbols and gComboCtx.
extern "C" {
#include "tests/test_shared_state_roundtrip.c"
}

// Hot-swap (F10) freeze/consume contract (issue #364). Included inside its own
// extern "C" block: it only touches C-linkage Context_/Combo_/Switch_ symbols,
// so it has no reason to be compiled as C++ and bind anything by mangled name.
extern "C" {
#include "tests/test_hotswap_freeze.c"
}

// Cross-game session invalidation on soft reset / new game (issue #440).
// Included at FILE SCOPE (compiled as C++): it drives the C++-linkage
// rsbs::SaveManager to prove a legitimate existing-slot load still restores,
// and the C++-linkage Entrance_* API to stage the arrival negative control.
#include "tests/test_session_invalidation.c"

// Archive hot-swap regression test (issue #263). Included at FILE SCOPE (not
// inside an extern "C" block): it is compiled as C++ and uses the C++-linkage
// Entrance_* API for setup. Its cross-TU ArchiveHotswap_* helpers are wrapped
// in their own extern "C" inside the file.
#include "tests/test_archive_hotswap.c"

// Unified save (.redsave) headless tests (issue #35, Phase 2 T6). Included at
// FILE SCOPE (compiled as C++): they drive the C++-linkage rsbs::SaveManager.
#include "tests/test_save_roundtrip.c"

// REFUSED-state locks (#533): refusal quarantines the evidence (renamed aside,
// reason-tagged, never overwritten), the refusing session latches the slot
// against writes, and ABSENT / VALID / REFUSED surface as three different
// facts. FILE SCOPE (compiled as C++) for rsbs::SaveManager.
#include "tests/test_save_refusal.c"

// Save format 6's layout rows: the layout pins' measured values and the committed
// format-6 fixture read back by name. FILE SCOPE (compiled as C++).
#include "tests/test_save_layout.c"

// The .redsave commit choke point (#537/#531): monotonic commit generation,
// the torn-write impossibility (stage on the game thread, write from the
// immutable snapshot only), and the load-time cross-artifact freshness
// comparison surfaced through the #533 machinery. FILE SCOPE (compiled as
// C++), same reason as above.
#include "tests/test_commit_generation.c"

// WHOLE-FILE COMMIT (#589, operator ruling 2026-08-04) — the read half of the
// same machinery, and what structurally retires #531: one commit carries BOTH
// halves at ONE generation, and on load the newest whole commit's OoT half is
// the AUTHORITY rather than a warning. FILE SCOPE (compiled as C++), same
// reason as above.
#include "tests/test_whole_file_commit.c"

// EVERY CROSSING IS A COMMIT (#837, decision 16 ruled 2026-10-01): the real
// GameRunner_SwitchTo with mock games writes a whole-file commit between the
// departing suspend and the target's resume, and writes nothing for a latched,
// slot-less, freeze-less or not-live departure. FILE SCOPE (compiled as C++),
// same reason as above.
#include "tests/test_crossing_commit.c"

// A REFUSED CROSSING LEAVES THE GAME RUNNING (#954): the real
// Combo_CheckEntranceSwitch refuses a door into an unplayable game before it
// freezes anything and hands back the entrance outside the door, F10 is refused
// the same way, and GameRunner_ReenterActive is suspend-then-resume. FILE SCOPE
// (compiled as C++) for entrance.h's C++-linkage ComboEntrance_Init.
#include "tests/test_crossing_refusal.c"

// THE ONE-SHOT CROSS-GAME WARP TARGET (#1169 XW1): armed, consumed by its
// (game, marker) and spent by any other entrance check, refused while a switch
// is pending, carried through the real Combo_CheckEntranceSwitch, the #954
// refusal and the crossing commit, with its kind on the startup entrance. FILE
// SCOPE (compiled as C++) for entrance.h's C++-linkage API and rsbs::SaveManager.
#include "tests/test_entrance_warp_target.c"

// The frozen COMBO-LEVEL rule record (ADR 0011 increment 1, #498): the 16-byte
// carve at 880/884 as .redsave format, the byte-pinned canonical() encoder and
// its golden-vector fingerprint, the field-level divergence diff behind the
// named refusal, and the O5 transitional writer for legacy pairs. FILE SCOPE
// (compiled as C++) for rsbs::SaveManager; everything under test is C-linkage.
#include "tests/test_combo_settings.c"

// Lane C1 foreign-item pipeline locks (#392, ADR 0002): give-path tagging,
// round-trip survival with a real pool entry, and the foreignPlacements carve
// serialization. FILE SCOPE (compiled as C++) for rsbs::SaveManager; the
// pipeline symbols it drives are C-linkage and declared in the file.
#include "tests/test_foreign_items.c"
// #575 H1: the shared hint area vocabulary, both adapters and MM's table
#include "tests/test_combo_area.c"
#include "tests/test_foolish_hints.c"
#include "tests/test_playtime_frozen.c"  // #1047: stone seeds and trap types are pure functions of the world
#include "tests/test_trap_type_parity.c" // #1424: every OoTMM trap type works in both games
// #1060: SoH's Skip Get Item Animations drives MM's get-item presentation
#include "tests/test_mm_get_item_presentation.c"
#include "tests/test_mm_unique_key_models.c"    // #1172: MM's dungeon keys draw 2S2H's dungeon key models
#include "tests/test_hookshot_reticle_colour.c" // #1173: the hookshot reticle turns green on a hookshot surface
#include "tests/test_map_compass_colour.c"      // SoH #6351: maps and compasses draw in their dungeon's colour
#include "tests/test_foreign_shop_mm.c"
#include "tests/test_foreign_award.c"
#include "tests/test_foreign_outbox_full.c"
#include "tests/test_crossing_toasts.c"        // #878: a crossing toasts nothing its pickup announced
#include "tests/test_tracker_arrival_recalc.c" // #990: an arrival schedules the tracker recalc

// Lane C1 in-game spoiler VIEW model (#496): the read-only projection of
// gComboCtx.foreignPlacements the combo spoiler window renders — named
// crossings in slot order, their collected state, and "not paired" reported
// distinctly from "no crossings". FILE SCOPE (compiled as C++) for
// rsbs::SaveManager, like test_foreign_items.c above.
#include "tests/test_combo_spoiler_view.c"

// The window that renders that model (#496 steps 3-4, ADR 0008): registration,
// idempotence, name de-collision, and a hard tripwire that its draw path stays
// out of ImGui under GAME_OOT/GAME_MM/GAME_NONE alike. FILE SCOPE — it drives
// the C++-linkage ComboGui::RegisterComboSpoilerWindow.
#include "tests/test_combo_spoiler_window.c"

// The MM randomizer options pages' view model (ADR 0004's 2026-09-27 host
// amendment; the pop-out window it replaced was #497 step 4's): the columns, the
// row states and reasons, the notes, the freeze gate on the writers, and the
// combo_ui seam the trick rows still draw through. FILE SCOPE, compiled as C++,
// like the window lock it replaces.
#include "tests/test_combo_mm_options_page.c"

// Pure helpers for MM's frozen Hookshot Anywhere option (#1574).
#include "tests/test_mm_hookshot_anywhere.c"

// Operator ruling 2026-11-05: the shipped Standard and Beginner presets pin no
// option whose default the D wave moved to OoTMM's, and reset the paired profile.
// ROM-free: it reads the checkout only. FILE SCOPE (compiled as C++); its
// RandoPresets_ReadShipped also hands the files to the rando-preset-world rows
// below, because RSBS_SOURCE_DIR is this translation unit's.
#include "tests/test_rando_presets.c"

// The combo settings pane's window (ADR 0011 increment 2, ADR 0004 §6 + 0008):
// same registration/idempotence/de-collision shape as the two above, plus the
// draw-path tripwire under all three pairing states the pane renders
// differently. FILE SCOPE — it drives the C++-linkage
// ComboGui::RegisterComboSettingsWindow.
#include "tests/test_combo_settings_window.c"

// Combo tracker (#458): the per-game adapters over an authored MM shadow blob
// + an authored OoT heap context, and the window's ADR 0008 inertness
// tripwire. FILE SCOPE (compiled as C++) — the view lock uses std::vector for
// the authored blob and the window lock drives the C++-linkage
// ComboGui::RegisterComboTrackerWindow.
#include "tests/test_combo_tracker_view.c"
#include "tests/test_combo_tracker_window.c"
// The combined Hint Tracker (#1475 lane H2): the window, SoH's grouping, MM's
// Journal decisions and the cross-game Seen plumbing. FILE SCOPE (compiled as
// C++) for the C++-linkage ComboGui functions.
#include "tests/test_combo_hint_tracker_window.c"
// Unified item view (#458 U1a): FILE SCOPE (compiled as C++) for the authored
// std::vector buffers; every symbol it drives is extern-C.
#include "tests/test_combo_item_view.c"
// The unified Item Tracker overlay (#458 U2): FILE SCOPE (compiled as C++) for
// the C++-linkage ComboGui::RegisterComboItemTrackerWindow.
#include "tests/test_combo_item_tracker_window.c"

// Sourced-grant model locks (ADR 0005, netplay 1a #460): per-source cursor
// idempotency, switch-free received-order redemption, loud overflow with
// redeemed-slot reclamation, and .redsave durability including the
// pre-netplay migration path and the #440-composing reset atomicity. FILE
// SCOPE (compiled as C++) for rsbs::SaveManager; the grant API is C-linkage
// via shared_items.h.
#include "tests/test_grant_sources.c"

// Shared cross-game RESOURCE locks (#525): the delta-harvest watermark that
// survives an unequal wallet cap (a live tier below the pool's), the monotonic/consumable split, the
// first-harvest seed that stops a .redsave load from doubling the player's
// money, and the canonical heart quantity with its 20-heart clamp. FILE SCOPE
// (compiled as C++) like the file above; every symbol it drives is C-linkage
// via shared_resources.h.
#include "tests/test_shared_resources.c"

// The RETIRED Shared Ocarina rule (#879; it replaced #668's row): the ocarina
// kind is never armed, and a world whose frozen record carries the bit loads
// healthy and shares nothing. FILE SCOPE for the same reason as its neighbour.
#include "tests/test_shared_ocarina_retired.c"

// The Shared Kokiri Sword option (#886): with the frozen comboFlags bit on, either
// game's Kokiri Sword lights both through the two games' real harvest/apply
// shims; with it off, neither crosses. FILE SCOPE for the same reason as its
// neighbour.
#include "tests/test_shared_kokiri_sword.c"

// The Shared Bottles rule (#970): the key reaches the frozen record, the bottle
// count is one shared tier through both games' real shims, and the fill trims
// the pair's bottle items to four. FILE SCOPE for the same reason as its
// neighbours.
#include "tests/test_shared_bottles.c"

// The shared wallet (#991, #992): a wallet found in Termina is the pair's wallet,
// so OoT's arrival apply sets the possession flag and an arrival with no wallet
// never debits the rupee pool. FILE SCOPE for the same reason as its neighbours.
#include "tests/test_shared_wallet.c"

// #1061: a bombchu pack found in the other game credits the shared count at its
// pickup instead of crossing into MM's bomb-bag-capped give. FILE SCOPE for the
// same reason as its neighbours.
#include "tests/test_shared_bombchu.c"

// #1120: a far game's capacity tier found on a host steps the shared pool at
// its pickup instead of crossing into a round trip. FILE SCOPE like its
// neighbours.
#include "tests/test_shared_tier.c"

// The cross-game item rules and the shared-family bitset (#976, epic #975 P1):
// the sibling record's format, fingerprint, freeze and load check, and the OR
// merge through both games' real harvest/apply shims. FILE SCOPE for
// rsbs::SaveManager, like its neighbours.
#include "tests/test_cross_item_rules.c"
// #1065: the Shared Lens of Truth, the first family a player can turn on: the
// rule, its key and restore (shared-lens-rule, needs the CVar store), the merge
// through both games' real shims, and the shared bag row (shared-lens-bag, rando).
#include "tests/test_shared_lens.c"
// #1066: Shared Epona's Song and Shared Song of Storms, the lens's three rows
// for two more families (shared-songs-rule, -merge, -bag).
#include "tests/test_shared_songs.c"
// #1169 XW10: the seven SHARED warp songs on the second family word: the storage,
// the registry and pairs (shared-warp-family-storage), the held question
// (warp-song-held), the real shims (shared-warp-songs-merge), and the one-copy
// worlds (shared-warp-songs-one-copy-*, shared-warp-songs-edges, rando).
#include "tests/test_shared_warp_songs.c"
// #1552: the started shared families' builder, both rule words (shared-start-credit).
#include "tests/test_shared_start_credit.c"
// #1587 S1: the Shared Sun's Song and Shared Saria's Song rules, two more bits of
// the second rules word, offered since #1587 stage C (shared-sun-saria-rule).
#include "tests/test_shared_sun_saria.c"
// #968: Shared Fire, Ice and Light Arrows, the same three rows for the three
// arrow families #976 reserved (shared-arrows-rule, -merge, -bag).
#include "tests/test_shared_arrows.c"
// #978 (absorbs #969): the five shared masks, the same three rows for the mask
// families #976 reserved, and the Bunny Hood's speed in Hyrule under its rule
// (shared-masks-rule, -merge, -bag, -bunny-boost).
#include "tests/test_shared_masks.c"

// The Shared Shields rule (#1068): both games register both shield pairs, the
// bag makes each one shared row, and the arrival gives and wears the shield in
// the other game. FILE SCOPE for the same reason as its neighbours.
#include "tests/test_shared_shields.c"
// The Shared Song of Time rule (#1069): both games register their Song of Time
// as one family, the bag makes it one shared row, and the arrival teaches it in
// the other game. FILE SCOPE for the same reason as its neighbours.
#include "tests/test_shared_song_of_time.c"

// The Shared Ocarina Buttons rule (#1067): both games register all five button
// pairs, the bag makes each one shared row, and a button found in one game is
// owned in the other on arrival. FILE SCOPE for the same reason as its neighbours.
#include "tests/test_shared_ocarina_buttons.c"
// The pair's one Deku Stick Bag / Deku Nut Bag shuffle (#1652 A0): two frozen
// comboFlags bits from OoT's options, carried by the record, a package and a
// .redsave. FILE SCOPE likewise.
#include "tests/test_combo_bag_shuffle.c"
// #1652 A1 / A3: under that frozen shuffle Majora's Mask is born without the bag,
// refuses sticks and nuts until the pair's one bag, and a bag found in Termina
// steps the shared tier at its pickup. FILE SCOPE likewise.
#include "tests/test_stick_nut_bag_mm.c"
// #1702 C3: Majora's Mask's own Shuffle Child's Wallet, the split case: the gate,
// the birth, the give, the rupee caps, CAN_AFFORD and the pickup step (and the
// world row's run, mm-child-wallet-world). FILE SCOPE likewise.
#include "tests/test_child_wallet_gate_mm.c"
// #1702 C4: Majora's Mask's own Tycoon's Wallet, a shared tier: the third step,
// the give, CAN_AFFORD, the removal, the fill class and the compose guard. FILE SCOPE
// likewise.
#include "tests/test_tycoon_wallet_mm.c"
// #1702 C8: the pair's one Bombchu Bag: Majora's Mask's capacity and licence, the
// give, the shelves, the birth, the Bomb Bag and the pickup step. FILE SCOPE
// likewise.
#include "tests/test_chu_bag_mm.c"
// The Shared Swim rule and the pair's one Shuffle Swim / Shuffle Ocarina Buttons
// (#1369): the gated freeze, both games' swim as one family, the coupling at MM's
// sites, and the arrival through both games' real shims. FILE SCOPE likewise.
#include "tests/test_shared_swim.c"

// Netplay grant-relay loopback locks (ADR 0007, #460). Guarded: with
// RSBS_NETPLAY=OFF (the default) the relay sources are not in the build at all,
// so the code under test does not exist. The `#include "tests/..."` text is
// still present for redship_check_test_sources(), which globs the directory and
// greps this file — the guard hides the code from the compiler, not the file
// from the completeness check.
//
// Inside its own extern "C" block: every symbol it drives (Relay_*,
// RelayProto_*, Combo_*) is C-linkage.
#ifdef RSBS_NETPLAY
extern "C" {
#include "tests/test_netplay_relay.c"
}
#endif

// MM scene-command parse regression (issue #344). Included at FILE SCOPE
// (compiled as C++): it drives MM's S2H::ResourceFactoryBinarySceneV0 directly
// over a synthetic scene buffer — no ROM archives or display needed.
#include "tests/test_mm_scene_parse.c"

// Sequence-map capacity bounds (#371, #378). Included at FILE SCOPE: it calls
// the two C-linkage capacity helpers in games/oot/src/code/audio_load.c and
// games/mm/src/audio/lib/load.c, which it declares itself in an extern "C"
// block (including either game's z64audio.h here would collide on
// MAX_AUTHENTIC_SEQID). Pure arithmetic — no audio subsystem, no archives.
#include "tests/test_seq_map_bounds.c"

// Sound font ids in 16 bits in both games (#1743, #1467 item 1). Included at FILE SCOPE: it declares the C-linkage
// helpers of both games' audio loaders itself (no game header), drives the shared AudioSequence factory over a
// temporary O2R and MM's by-value GetFontsForSequence. Wrapper: Test_AudioFontIds, beside mm-audio-editor-replacement.
#include "tests/test_audio_font_ids.c"

// MM sequence replacement (W6-AUDIO-SEQ, #1239): the lookup MM's audio core calls answers from MM's own namespaced
// replacement keys, never SoH's, and SoH's randomize combobox reaches MM. C entry point in
// games/mm/2s2h/mm_audio_editor_test.cpp; returns 0 on pass, non-zero on fail. Wrapper: beside mm-hud-editor-reader.
extern "C" int MM_AudioEditorReplacement_RunHeadless(void);

// SoH Audio Editor backport O12 (SoH #5685, #6608, #7372): the missing music rows, the Ending group's count and the
// "None" replacement. C entry point in games/oot/soh/oot_audio_editor_entries_test.cpp; returns 0 on pass.
// Wrapper: Test_OoTAudioEditorEntries, beside mm-audio-editor-replacement.
extern "C" int OoT_AudioEditorEntries_RunHeadless(void);

// OoT pause-menu item age table bounds (#983). Included at FILE SCOPE: it reads
// the entry count z_kaleido_scope_PAL.c exports for it, declared in its own
// extern "C" block, so no game header is needed. ROM-free, display-free.
#include "tests/test_item_age_reqs_bounds.c"

// OoT item-action table bounds (#984). Included at FILE SCOPE: it reads the entry count and
// raw entry z_player.c exports for it (the table is static), declared in its own extern "C"
// block, so no game header is needed. ROM-free, display-free.
#include "tests/test_item_actions_bounds.c"

// Cross-game CVar classification lock (#34, ADR 0003 §6.5 + the
// enhancement-classification inventory). Manifest self-consistency, the
// migrator's pure decision rules, and a source scan over games/ that catches
// drift in BOTH directions — a converged key diverging again, and a per-game
// key being merged because the names looked equivalent.
#include "tests/test_cvar_classification.c"

// 2Ship config import (#1240, W6-IMPORT): every MM-only key with a shared-menu row reaches the combined game, the
// ammo-colour key keeps its live spelling, and no do-not-import key moves. C entry point in
// games/oot/soh/soh_twoship_import_test.cpp, which drives SOH::ImportTwoShipConfigFile on a synthetic
// 2ship2harkinian.json; returns 0 on pass. Wrapper: Test_TwoShipImportMmKeys, beside mm-audio-editor-replacement.
extern "C" int OoT_TwoShipImport_RunHeadless(void);

// ADR 0004 §3's "one shell" proviso, mechanized (#497 step 2's second half).
// Ship::Gui holds a SINGLE menu slot, so a second SetMenu call replaces the first
// with no error and no warning -- which is why the COUNT of first-party call
// sites, and MM's shell staying out of every target, are the invariant. A source
// scan over games/, src/ and rsbs/ plus games/mm/CMakeLists.txt and
// libultraship's Gui.h. FILE SCOPE, like the rest; no subsystem, no archives.
#include "tests/test_setmenu_count.c"

// Active-thread-queue contract (issue #385). soh/stubs.c's empty-bodied
// __osGetActiveQueue fed a return register to the crash handler's thread walk
// (fault.c:537). Included at FILE SCOPE like the rest; declares the C-linkage
// symbols it needs itself. No subsystem, no archives.
#include "tests/test_active_queue.c"

// OoT audio producer init-guard (#365). The shared OTRAudio_Thread dispatches
// OoT_AudioMgr_CreateNextAudioBuffer whenever MM's synth is inactive, including
// while OoT is suspended with gAudioContextInitalized == false — the producer
// must no-op there rather than drive the synth against a torn-down context.
// FILE SCOPE; declares its C-linkage symbols itself. No audio heap, no archives.
#include "tests/test_oot_audio_init_guard.c"

// MM live volume apply (#1235): SoH's Settings > Audio sliders reach MM's sequence players while MM's audio is up,
// through src/common/mm_volume_bridge.h. games/mm/2s2h/mm_volume_live_apply_test.cpp; returns 0 on pass. It reads
// the shared volume keys, so its wrapper (Test_MMVolumeLiveApply) runs the display-free shared bring-up first.
extern "C" int MM_VolumeLiveApply_RunHeadless(void);

// Gameplay round-trip phase watchdog (#376 item 4). FILE SCOPE: it exercises
// the pure watchdog helpers declared in integration_test_hooks.h (already
// included above), proving the budget is wall-clock and can fire before the
// CTest timeout. No display, no ROM archives, no game loop.
#include "tests/test_gp_watchdog.c"

// Stderr-capture read-after-write lock (#901). FILE SCOPE: it drives the
// production stderr tee declared in integration_test_hooks.h (already included
// above) and checks a query sees the line written just before it. No display,
// no ROM archives, no game loop.
#include "tests/test_stderr_capture_sync.c"

// The paired-creation rows' single-bag watcher accepts Generate's completion
// line (#1135). FILE SCOPE, beside the tee lock above: it drives the same tee.
#include "tests/test_pfc_creation_bag_line.c"

// Concurrent save-writing rows lock (#926). FILE SCOPE: it starts two processes
// of this executable per save-writing row through test_scratch.h and requires
// both to pass. No display, no ROM archives, no game loop.
#include "tests/test_scratch_concurrent.c"

// The same save-writing rows in a working directory whose every fixed name is
// taken (#824, #925). FILE SCOPE: it starts this executable per group of rows
// through test_scratch.h and requires each to pass. No display, no ROM archives.
#include "tests/test_scratch_poisoned_cwd.c"

// Row-home probes (#1692): where a row given RSBS_TEST_HOME writes, alone and as
// a concurrent pair. FILE SCOPE: Ship::Context's static path helpers and
// test_scratch.h's spawner. No display, no ROM archives, no Ship::Context.
#include "tests/test_row_home.c"

// #560 root-cause contention lock over the shared per-archive handle. FILE
// SCOPE (compiled as C++): it drives the C++-linkage Ship::Context /
// ResourceManager / ArchiveManager APIs directly. The wrapper
// (Test_ZipContention below) performs the display-free shared bring-up and the
// soh.o2r resolvability check (#562) before this body spins its loader
// threads.
#include "tests/test_zip_contention.c"

// Curated-archive mount-order lock (#595) and the mod-survives-a-switch lock
// (#593). FILE SCOPE (compiled as C++): both drive the C++-linkage
// Ship::Context / ArchiveManager APIs directly, and the #593 body calls the
// production Combo_EnsureGameArchivesLoaded defined in rsbs/src/main.cpp. The
// wrappers below resolve the staged archives and SKIP when they are absent.
#include "tests/test_curated_archive_order.c"

// #981 resource cache owner locks. FILE SCOPE (compiled as C++): the ROM-free
// row drives the C++-linkage ResourceManager over two temporary O2R zips, and
// ResourceCacheOwner_CheckArrival (C linkage) is the per-arrival check both
// games' integration hooks call.
#include "tests/test_resource_cache_owner.c"

// #1176 skeleton patcher layout lock. FILE SCOPE (compiled as C++): it drives
// OoT's SkeletonPatcher through C-linkage seams and both games' SkelAnime size
// exports, and registers through the production ResourceMgr_LoadSkeletonByName.
#include "tests/test_skeleton_patcher_layout.c"

// SoH d097e0f60 (#1917) text-to-speech scene names of Ganon's Castle. FILE
// SCOPE (compiled as C++): reads the three scenes_*.json banks through
// RSBS_SOURCE_DIR.
#include "tests/test_oot_tts_scene_names.c"

// #987 ArchiveManager::AddArchive de-duplication lock. FILE SCOPE (compiled as
// C++): the ROM-free row drives the C++-linkage ArchiveManager over two
// temporary O2R zips.
#include "tests/test_archive_add_dedup.c"

// #618 (#516 Phase 3) ExtensionCache rescan lock. FILE SCOPE (compiled as C++):
// it drives the C++-linkage Ship::Context / ResourceManager APIs directly and
// declares the C-linkage cache/rescan entry points it needs itself. The wrapper
// (Test_MMExtensionRescan below) performs the display-free OoT bring-up and
// resolves the staged MM-side archive, SKIPping when it is absent.
#include "tests/test_mm_extension_rescan.c"

// #670 MM mods/ mount + shared-mods-tree partition lock. FILE SCOPE (compiled as
// C++): it drives the C++-linkage ArchiveManager to ask which archive owns a
// contested path, calls MM's production glob through
// MM_MountModArchivesHeadless, and calls the production
// Combo_EnsureGameArchivesLoaded for both switch directions. Must be included
// AFTER test_curated_archive_order.c so the wrapper can reuse CaoResolveArchive.
#include "tests/test_mm_mods_mount.c"

// #577 cross-game model resolution lock. FILE SCOPE (compiled as C++): it walks
// a parsed Fast::DisplayList and drives the C++-linkage ResourceManager /
// ArchiveManager. The wrapper (Test_CrossGameModel below) performs the
// display-free OoT bring-up, mounts the curated cross-game archive, and
// registers the DisplayList/Vertex/Texture factories first.
#include "tests/test_crossgame_model.c"

// #577 M1 curated-archive mount-and-identity lock. FILE SCOPE (compiled as
// C++): it drives the production Combo_EnsureGameArchivesLoaded (rsbs/src/
// main.cpp) against stand-in curated archives and asks the shared
// ArchiveManager who owns each path, and with which game's identity
// (Combo_ArchivePathIsMM). The wrapper (Test_CuratedArchiveMount below) does
// the display-free OoT bring-up and SKIPs when soh.o2r is not staged.
#include "tests/test_curated_archive_mount.c"

// The combo-logic coordinator's locks (ADR 0010 increment 3, #645): the engine
// contract, one round's fixpoint, and the single-bag fill — all three driven over
// two synthetic stub engines the test authors and registers through
// Combo_Logic_RegisterEngine, so no ROM, no display and no generated world are
// involved. FILE SCOPE (compiled as C++, like every file in that directory);
// every symbol under test is C-linkage through combo_logic.h.
#include "tests/test_combo_logic.c"
// R6: OoTMM's critical-renewables rule under All Locations, over both games'
// registered sources and over the stub engines above (whose fixture it reuses, so
// it is included after them). ROM-free; FILE SCOPE (compiled as C++).
#include "tests/test_critical_renewables.c"
// #1482: a bought shuffled OoT shop shelf sells OoTMM's renewables again, over
// ShopRestockSingleExe.cpp's bridges. ROM-free; FILE SCOPE (compiled as C++).
#include "tests/test_oot_shelf_restock.c"
// #1439: the pair-level Way of the Hero over the stub engines above, both games'
// stones naming it, and MM's hints on by default. FILE SCOPE, after
// test_combo_logic.c, whose fixture it drives.
#include "tests/test_woth_hints.c"

// #605: the curated-archive GENERATOR's raw-segmented-texture admission guard.
// FILE SCOPE (compiled as C++): unlike test_crossgame_model.c, this drives
// scripts/make_redship_otr.py itself as a subprocess against the real
// extracted archives, so what is under test is the generator's own admission
// decision rather than a re-implementation of it. The wrapper
// (Test_CuratedArchiveGenerator below) resolves the Python interpreter, the
// script, the shipped manifest and the extracted archives, and SKIPs when any
// of them are unavailable.
#include "tests/test_curated_archive_generator.c"

// #806: the IN-APP curated-archive generator (src/common/curated_archives.cpp),
// which a packaged build runs at boot in place of GenerateRedshipOtr. FILE SCOPE
// (compiled as C++): it writes synthetic archives through libzip, drives
// rsbs::curated::Generate / Ensure, and runs make_redship_otr.py as a
// subprocess for the parity legs. Included after test_curated_archive_generator.c
// (whose CagRunGenerator-style helpers it does not reuse) and after
// test_curated_archive_order.c (whose CaoResolveArchive its staged leg reuses).
#include "tests/test_curated_archive_inapp.c"

// The creation-progress surface's state machine (#582). Display-free by
// construction: the row installs a counting painter, never a renderer.
#include "tests/test_gen_progress_overlay.c"
// The font-licensing invariant (license follow-up to #578). FILE SCOPE
// (compiled as C++): it scans the asset and source trees via RSBS_SOURCE_DIR
// and calls SOH::ResolveOverlayFontName, which is defined in
// games/oot/soh/OTRGlobals.cpp and declared inside the test rather than
// included, so redship_common takes no header dependency on OoT's port glue.
#include "tests/test_font_license.c"

// The OoT half of the combo-logic engine surface (ADR 0010 increment 3, #645,
// lane K2a). Unlike test_combo_logic.c above — which drives the coordinator over
// synthetic stubs — this one drives the REGISTERED OoT engine over the REAL rando
// graph after a real headless generation, so it belongs to the `rando` tier. FILE
// SCOPE (compiled as C++); it forward-declares the shared harness helpers because
// this include sits above their definitions.
#include "tests/test_oot_logic_export.c"

// Increment 3's first two MEASUREMENTS (#645, lane K3): what one linked round
// costs and whether the single-bag assumed fill converges, over BOTH real
// engines. Same tier and the same reason as the row above (a ROM-free process has
// no generated world, so every count would be zero and every sanity assertion
// vacuous), and the same FILE SCOPE / C++ compilation. It asserts no timing — PR
// #581 §2a's rule — only that everything terminates, the same seed reproduces,
// and production state comes back byte-identical.
#include "tests/test_combo_logic_measure.c"

// The single-owner item classification table (ADR 0010 answer O8; #645 lane K5):
// the owner in shared_items.{h,c} driven over the REAL sources both engine TUs
// register, against both games' real item tables. Display-free and ROM-free (OoT's
// item table is brought up by a bridge; MM's is a static map), so it is a `redship`
// row. FILE SCOPE (compiled as C++).
#include "tests/test_shared_items_class.c"
// The multiplicity ruling over both REAL engines (#645, combo_logic.h ABI 3):
// OoT's progressive and counter clamps, order independence, MM's counter maxima
// and per-host harvest.
// Same tier, same FILE SCOPE / C++ compilation and the same reason as the row
// above: with no generated world every count it reads would be zero.
#include "tests/test_combo_logic_multiplicity.c"
// #705: loose (unpacked) asset folders for both games — the discovery rule
// (loose-mods-discovery, archive-free, never skips) and the real mounts over a
// staged mods tree plus the production switch-time re-apply (loose-mods-mount,
// SKIPs when soh.o2r/2ship.o2r is unstaged). FILE SCOPE, compiled as C++.
#include "tests/test_loose_mods_mount.c"
// ADR 0010 answer O6's CI grow-check over both REAL engines (#645, #500): the
// bag granted one copy at a time in four orders, tricks off and on, the reached
// check and region sets never shrinking, a planted negation observed red. Same
// tier, FILE SCOPE / C++ compilation and reason as the two rows above.
#include "tests/test_combo_logic_monotonicity.c"
// ADR 0010 answer O10: one shared triforce piece count across both worlds — the
// frozen record's rule, the freeze and its refusal, the MONOTONIC discipline pin,
// the cross-game sum through BOTH games' real shims, the win decision, and the
// coordinator's triforce-hunt predicate over stub engines. Display-free and
// ROM-free (`redship` tier). FILE SCOPE (compiled as C++).
#include "tests/test_triforce_hunt.c"
// #726: OoT's OWN fill under a plentiful pool — the native full-world harvest
// never holds a progressive tier past the top, and the wallet never wraps. Same
// tier, FILE SCOPE / C++ compilation and reason as the rows above.
#include "tests/test_oot_plentiful_progressive.c"
// ADR 0010 O7: the cross-game placement store and its three routes (the .redsave
// v3 Tier-4 block, the one spoiler's combo.crossingStore section, the
// coordinator hydrate). ROM-free and display-free; FILE SCOPE (compiled as C++)
// for rsbs::SaveManager, like test_foreign_items.c.
#include "tests/test_crossing_store.c"
// The UI snapshot harness's pixel half (src/common/ui_snapshot_image.c): the PNG
// writer and decoder, the content hash, the blank-page oracle and the composites,
// round-tripped over a synthetic image. Display-free and ROM-free, so it runs in
// the default tier on every PR even though the window-bound harness does not.
// FILE SCOPE (compiled as C++).
#include "tests/test_ui_snapshot_image.c"
// ADR 0010 increment 3 (lane K11): the single-bag fill at the creation event over
// both real engines, and D5's pair-level locks paired with removal. rando tier;
// FILE SCOPE (compiled as C++) like its combo-logic siblings.
#include "tests/test_combo_single_bag.c"
// THE SHARED-QUANTITY POOL POLICY and the composer's trim (lane K13; #525 x #645):
// the policy table, the budgets, the trim over a synthetic pool shaped like both
// shipped pools, and the play-side carrier walk. ROM-free and display-free; FILE
// SCOPE (compiled as C++). Its SqpDeadHeartPickups is also called by
// combo-logic-bag-composition B7 (declared there).
#include "tests/test_shared_quantity_policy.c"
// #706: MM's enabled mod set — enable, disable and reorder round-trip through
// the persisted lists, and the scan's rules. ROM-free and display-free; FILE
// SCOPE (compiled as C++). Its wrapper (Test_MMModSet) is below, after the shared
// bring-up helpers it needs.
#include "tests/test_mm_mod_set.c"
// #1196: OoT's mod menu names an archive by its path under mods/, so two same-named
// archives in different folders both mount, and a list saved by file name migrates.
// ROM-free and archive-free (it writes its own zips); FILE SCOPE (compiled as C++).
// Its wrapper (Test_OoTModSet) is beside Test_MMModSet.
#include "tests/test_oot_mod_set.c"
// A foreign item's icon in MM's get-item textbox (#607): the origin's answer for
// every OoT progression item, the fallbacks, and the real load/decode/draw chain
// (its MM half is games/mm/2s2h/Rando/ForeignTextboxIconSingleExe.cpp). FILE
// SCOPE (compiled as C++).
#include "tests/test_foreign_textbox_icon.c"
// The foreign get-item model descriptor registry (#577 M2): every draw row and
// progression item of both games classifies, descriptors round-trip, and the
// collision table matches the asset trees. FILE SCOPE (compiled as C++).
#include "tests/test_foreign_model.c"
// OoT hosting MM's copies of OoT's Gerudo, Skull and Spooky Masks (#1452 item 3,
// #1568): MM's registered ids draw OoT's own mask rows under the mount check.
// FILE SCOPE (compiled as C++).
#include "tests/test_oot_host_mm_masks.c"
// Wearing the other game's masks (#977): the worn-mask table and its curated
// models, both games' equip rules, the fields' persistence, and OoT's list-based
// child trade cycle. FILE SCOPE (compiled as C++).
#include "tests/test_foreign_masks.c"
// The Blast Mask in Ocarina of Time (#979, epic #975 P4): its three Cross-Game
// Rules keys and the cooldown table (blast-mask-oot-rule), then the custom
// ItemID's table bounds, rule-gated ownership, the shared pair and OoT's logic
// (blast-mask-oot-items). FILE SCOPE (compiled as C++).
#include "tests/test_blast_mask_oot.c"
// The Stone Mask in Ocarina of Time (#979, epic #975 P4's second mask): its two
// Cross-Game Rules keys and OoTMM's ignore list (stone-mask-oot-rule), then the
// custom ItemID's table bounds, rule-gated ownership, the trade cycle after the
// Blast Mask, the shared pair, OoT's logic and the update seam
// (stone-mask-oot-items). FILE SCOPE (compiled as C++), after the Blast Mask's.
#include "tests/test_stone_mask_oot.c"
// Ocarina of Time's Gerudo, Skull and Spooky Masks in Majora's Mask (#980, epic
// #975 P5): their six Cross-Game Rules keys and the record's round trip
// (oot-masks-mm-rule), then the appended MM ids, the give and the owned bits,
// rule-gated ownership, the shared pairs, the wear path and the actor seam
// (oot-masks-mm-items). FILE SCOPE (compiled as C++), after the Stone Mask's.
#include "tests/test_oot_masks_mm.c"
#include "tests/test_oot_masks_mm_pool.c"
// #1169 lane XW2: the second cross-game rules word and its fourteen hidden
// warp-song keys (combo-item-rules-second-word, needs the CVar store), and the
// rules-off world staying main's byte for byte (rules-off-goldens-unchanged).
// FILE SCOPE (compiled as C++).
#include "tests/test_combo_item_rules_word2.c"
// #1169 lane XW4: the Song of Soaring (OoT) item, its rule and OoTMM's "Not
// enough locations" refusal: three ROM-free rows (oot-soaring-table-bounds,
// oot-soaring-rule-logic, oot-soaring-rules-off-unchanged) and two rando rows
// over real paired OoT generations through the hidden-bit test seam. FILE SCOPE
// (compiled as C++).
#include "tests/test_song_soaring_oot.c"
// #1542 (D2): the pair's one songs setting: OoT's Shuffle Songs onto MM's and the
// creation capture MM's half reads, its KEEP/DROP rule and its call sites
// (pair-songs-mapping, ROM-free, generation-free). FILE SCOPE (compiled as C++).
#include "tests/test_combo_song_pool.c"
// #1542 (S0): the song checks of both games as cross-game hosts behind one dormant
// switch (song-check-tables) and MM's delivered-song-host guard over CheckQueue
// and the real three-day reset (mm-song-host-guard). Both ROM-free and
// generation-free. FILE SCOPE (compiled as C++).
#include "tests/test_song_check_tables.c"
// #1602 (#1600 step 2): OoT's check-keyed receive effects run for a check hosting
// a Majora's Mask item too; the literal list of every check the receive path
// tests, from source, and the behaviour legs in
// games/oot/soh/oot_check_receive_effects_test.cpp (oot-check-receive-effects,
// ROM-free). FILE SCOPE (compiled as C++).
#include "tests/test_oot_check_receive_effects.c"
// #1542 (S3): the shared song-location pool over real paired generations: every
// song of either game on a song check of either game, leftovers junked, Healing a
// host, and nothing of it under Anywhere (song-pool-union-world,
// song-pool-anywhere-unconfined; rando tier). FILE SCOPE (compiled as C++).
#include "tests/test_song_pool_union.c"
// #1169 lane XW6: OoT's Song of Soaring to a Termina owl: the owls and MM's
// frozen owl flags (soaring-owl-table), the gates and the chooser
// (oot-soaring-gates), and OoT's real free-play checker (oot-soaring-matcher).
// All three ROM-free and generation-free. FILE SCOPE (compiled as C++).
#include "tests/test_warp_song_soaring.c"
// #1169 lane XW8: the Termina owl map OoT's Song of Soaring opens in its pause:
// the picker, the route and the pause precondition (soaring-map-picker), and
// MM's page data and resource paths checked against MM's own source and the
// curated manifest (soaring-map-tables). Both ROM-free and generation-free.
// FILE SCOPE (compiled as C++).
#include "tests/test_warp_song_soaring_map.c"
// #1169 lane XW5: Ocarina of Time's six warp songs as Majora's Mask items and
// their ownership byte: the items, the pool and the button sets
// (mm-warp-songs-items, needs the CVar store), ownership surviving creation, an
// MM in-game save, a freeze and a .redsave reload (mm-warp-songs-ownership, the
// same bring-up), and the rules-off world staying main's
// (mm-warp-songs-rules-off-unchanged). FILE SCOPE (compiled as C++).
#include "tests/test_warp_songs_mm.c"
// #1169 lane XW7: those six songs PLAYED in Majora's Mask: the record, the gates,
// the texts, the age and the vendored branches' anchors (mm-warp-song-play); the
// MM rows' entry points (mm-warp-song-matcher, mm-warp-song-departure) are declared
// there. All three ROM-free and generation-free. FILE SCOPE (compiled as C++).
#include "tests/test_mm_warp_song_play.c"
// #1169 lane XW13: the pure half of IntMMWarpSongMinuet (MM's test input seam, the
// row's note schedule, its crossing decisions) and the seam's anchors in MM's padmgr
// (mm-warp-drive-seam, ROM-free, generation-free). Directly after the file above:
// it reuses that file's source readers. FILE SCOPE (compiled as C++).
#include "tests/test_mm_warp_drive.c"
// #1587 stage T: the Sun's Song's own "You played" text in Majora's Mask
// (mm-sun-song-played-text, ROM-free, generation-free). After
// test_mm_warp_song_play.c: it reuses that file's source readers. FILE SCOPE
// (compiled as C++).
#include "tests/test_mm_suns_song_played_text.c"
// #1587 stage S: a shared Saria's Song's own "You played" text, no fanfare and its
// tune as sub-BGM in Majora's Mask (mm-saria-song-played-text, ROM-free,
// generation-free). After test_mm_warp_song_play.c: it reuses that file's source
// readers. FILE SCOPE (compiled as C++).
#include "tests/test_mm_sarias_song_played_text.c"
// #1169 lane XW9: the travel facts' game-side locks: OoT's six warp-song root
// exits, its Soaring fact and XW7's destination rule (oot-warp-travel-edges,
// ROM-free, generation-free); MM's half (mm-warp-travel-edges) is declared with its
// wrapper below. The coordinator's half is combo-logic-travel-facts
// (test_combo_logic.c). FILE SCOPE (compiled as C++).
#include "tests/test_warp_travel_facts.c"
// #1169 lane XW11: the added warp songs' tracker rules and names, and the check
// trackers' travel facts from the frozen world (warp-song-tracker, ROM-free,
// generation-free, no CVar store). FILE SCOPE (compiled as C++).
#include "tests/test_warp_song_tracker.c"
// #755 + #757: the Combo Tracker's and the Cross-Game Spoiler's crossing rows
// read the crossing store in both directions, named, with found state per host
// check from each game's save. combo-crossing-views is ROM-free (redship tier);
// combo-crossing-views-world runs over the ComboSingleBag pinned seed's real
// world against the one spoiler's combo section (rando tier). FILE SCOPE
// (compiled as C++).
#include "tests/test_combo_crossing_views.c"
// The paired game's end under the frozen combo goal (#762): the predicate, the
// decision for every goal in both orders, each port's redirect (its helpers are
// games/oot/soh/oot_combo_goal_test.cpp and games/mm/2s2h/mm_combo_goal_test.cpp)
// and the call sites' wiring from source. FILE SCOPE (compiled as C++).
#include "tests/test_combo_goal.c"
// #604: OoT's and MM's 'OARR' Array readers parse vertices identically (the boot
// check, a synthetic payload with mutated-copy sensitivity controls, real MM
// vertex arrays) and the production 'Array' slot hands MM's archive to MM's
// reader. FILE SCOPE (compiled as C++). Must come after
// test_curated_archive_order.c: it reuses CaoResolveArchive / CaoMakeManager /
// CaoLoadThroughWinner.
#include "tests/test_array_reader_agreement.c"
// Lane W5: the Dev Tools > Save Files page's model (src/common/combo_save_files_view.cpp):
// every refusal reason's words, the toast's words where one was posted, one row
// per slot state, the cached view's read count, the seam and the note.
// ROM-free, display-free and disk-free. FILE SCOPE (compiled as C++).
#include "tests/test_combo_save_files_view.c"
// #952: the fingerprint and build beside the seed icons and the paired seed
// string (src/common/combo_identity_display.cpp). ROM-free and display-free;
// its .redsave writes go to a scratch directory. FILE SCOPE (compiled as C++).
#include "tests/test_combo_identity_display.c"
// #1044: the seed package's container and the production load's generator
// refusal (src/common/seed_package.h). ROM-free and display-free; its files go
// to a scratch directory. FILE SCOPE (compiled as C++).
#include "tests/test_seed_package.c"
// #944: the in-app MM extraction bridge (src/common/mm_extract.h): a silent ROM
// scan and validation, the ROM search dirs and the tools check, ROM-free; plus
// the staged MM ROM when OTRExporter/mm.z64 exists. FILE SCOPE (compiled as C++).
#include "tests/test_mm_extract.c"
// #1590: ROM-free source lock for the non-Windows file-picker availability
// guard in OoT and MM Extract.cpp and the OoT extractFailed/popup wiring in
// OTRGlobals.cpp::RunExtract. FILE SCOPE (compiled as C++).
#include "tests/test_extractor_picker_guard.c"
// #1475 (lane H1): the combined Hint Tracker's Majora's Mask side: MM's hint
// sources, the resolver, the read record and its round trips, the pane and the
// hooks' wiring (mm-hint-sources, ROM-free), and the same over a real paired world
// (mm-hint-sources-world, rando tier). FILE SCOPE (compiled as C++): it drives
// rsbs::SaveManager, after test_crossing_commit.c and test_combo_crossing_views.c.
#include "tests/test_mm_hint_sources.c"

// SoH #6709: ROM-free: Camera_Subj4 (the crawlspace camera) writes Link's world
// position and shape yaw as console does, from source.
#include "tests/test_oot_camera_subj4.c"

// #1667 (SoH 7006ef740): ROM-free: a hidden placement (an unshuffled Master Sword)
// is never hintable, and WritePlaythrough leaves it out of the spoiler playthrough.
#include "tests/test_oot_hidden_not_hintable.c"

// #1591: ROM-free: EnKz_StopMweep restores gameplayCamera and Link cs action
// behind this->cutsceneCamera != CAM_ID_MAIN instead of re-querying VB_PLAY_MWEEP_CS.
#include "tests/test_oot_mweep_stop.c"

// SoH #7158: ROM-free: Skip One Point Cutscenes leaves the Jabu-Jabu Big Octo platform's
// cutscene alone, and the child Ruto skip keeps camera setting 2 whatever that CVar says.
#include "tests/test_oot_big_octo_cs.c"

// #1600 steps 3 and 5: ROM-free: Majora's Mask's host contract over every check id
// and the arming hooks' respawn gates (games/mm/2s2h/mm_host_*_test.cpp).
#include "tests/test_mm_host_contract.c"

// MM scene-command EXECUTE regression (issue #344). Unlike the parse test, the
// body runs the parsed commands against a PlayState, so it needs MM's global.h
// — which lives in an MM TU (games/mm/2s2h/mm_scene_execute_test.cpp) to keep
// MM's umbrella headers out of this TU. Thin wrapper over the C entry point.
static TestResult Test_MMSceneExecute(void) {
    return MM_SceneExecute_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// CosmeticEditor gfx-wrapper contract: defined further down, right after
// CreateHarnessStyleContext, because its colour lookup reads the Ship::Context
// singleton's ConsoleVariables (W6-COS-A, #1239).

// MM resume-path cold-boot contract (see the extern decls above). Thin
// wrapper over the C entry point in games/mm/2s2h/mm_resume_state_test.cpp.
// Its sibling, Test_MMStartupRestore, is defined further down right after
// CreateHarnessStyleContext instead of here: unlike this row, it needs that
// display-free shared Context bring-up (#617), and CreateHarnessStyleContext
// lives inside the anonymous namespace that starts below this point, so it
// cannot be forward-declared from file scope here.
static TestResult Test_MMResumeArena(void) {
    return MM_ResumeArena_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM abandoned-session contract (#666; see the extern decl above). Thin wrapper
// over the C entry point in games/mm/2s2h/mm_resume_state_test.cpp. No display,
// no ROM, no arena; a scope guard restores everything it seeds on every exit.
static TestResult Test_MMAbandonedSessionStatics(void) {
    return MM_AbandonedSessionStatics_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMActorOverlayEntryGuard(void) {
    return MM_ActorOverlayEntryGuard_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// OoT abandoned-session contract (#750; see the extern decl above). Thin wrapper
// over the C entry point in games/oot/soh/oot_abandoned_session_test.cpp. No
// display, no ROM; a scope guard restores everything it seeds on every exit.
static TestResult Test_OoTAbandonedSessionStatics(void) {
    return OoT_AbandonedSessionStatics_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The creation-authored MM half as MM's own new-file path would author it (#765;
// see the extern decls above). Thin wrappers over the C entry points in
// games/mm/2s2h/mm_creation_new_file_test.cpp. The world row's wrapper sits beside
// Test_ComboCrossingViewsWorld: it needs the same generation bring-up.
//
// The production registration is checked from source (#765 review). Both rows
// call MM_SlotMeta_Register() themselves, and rsbs/src/main.cpp dispatches
// `--test` (TestRunner_Run, then _Exit) before its game init, so no runtime row
// can see main.cpp's own call: deleting it left both rows green while every
// slot's MM half went back to "not started". The scan holds the shape instead:
// main.cpp calls MM_SlotMeta_Register() (and Combo_TrackerWindow_Init(), which
// registers the tracker adapter the tracker gate reads through) as live
// statements, once each, after the `--test` exit and before the game loop.
#include <fstream>
#include <iterator>
#include <string>
static bool MMCreationNewFile_EntryPointRegisters(void) {
#ifdef RSBS_SOURCE_DIR
    std::ifstream in(std::string(RSBS_SOURCE_DIR) + "/rsbs/src/main.cpp", std::ios::binary);
    if (!in.good()) {
        printf("[TEST] FAIL: mm-creation-new-file: cannot read rsbs/src/main.cpp under RSBS_SOURCE_DIR\n");
        return false;
    }
    std::string text;
    for (std::istreambuf_iterator<char> it(in), end; it != end; ++it) {
        if (*it != '\r') {
            text.push_back(*it);
        }
    }
    const size_t testExit = text.find("_Exit(testResult);");
    const size_t gameLoop = text.find("while (keepRunning)");
    if (testExit == std::string::npos || gameLoop == std::string::npos || gameLoop < testExit) {
        printf("[TEST] FAIL: mm-creation-new-file: main.cpp's `--test` exit or game loop moved; the scan's "
               "anchors (_Exit(testResult); / while (keepRunning)) need updating\n");
        return false;
    }
    // A live statement: its own line, only indentation before it (so neither a
    // comment nor the forward declaration `void MM_SlotMeta_Register(void);`).
    auto statementAt = [&text](const std::string& stmt, size_t* count) {
        size_t found = std::string::npos;
        *count = 0;
        for (size_t at = text.find(stmt); at != std::string::npos; at = text.find(stmt, at + 1)) {
            size_t lineStart = text.rfind('\n', at);
            lineStart = lineStart == std::string::npos ? 0 : lineStart + 1;
            const bool indentOnly = text.find_first_not_of(" \t", lineStart) == at;
            const bool endsLine = text.find('\n', at) == at + stmt.size();
            if (indentOnly && endsLine) {
                found = at;
                ++*count;
            }
        }
        return found;
    };
    bool ok = true;
    for (const char* stmt : { "MM_SlotMeta_Register();", "Combo_TrackerWindow_Init();" }) {
        size_t count = 0;
        const size_t at = statementAt(stmt, &count);
        const bool placed = count == 1 && at > testExit && at < gameLoop;
        printf("[TEST] mm-creation-new-file: main.cpp `%s` live statements=%zu, after the --test exit and "
               "before the game loop=%d\n",
               stmt, count, placed ? 1 : 0);
        if (!placed) {
            printf("[TEST] FAIL: mm-creation-new-file: main.cpp does not call %s exactly once on the non-test "
                   "path; the .redsave slot panel / Combo Tracker lose MM in production while every runtime row "
                   "stays green (#765 review)\n",
                   stmt);
            ok = false;
        }
    }
    return ok;
#else
    printf("[TEST] FAIL: mm-creation-new-file: RSBS_SOURCE_DIR undefined; main.cpp's registration cannot be "
           "checked\n");
    return false;
#endif
}

static TestResult Test_MMMoonCrashNeverSaved(void) {
    return MM_MoonCrashNeverSaved_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMMoonCrashPoolApplied(void) {
    return MM_MoonCrashPoolApplied_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMMoonCrashCycleReset(void) {
    return MM_MoonCrashCycleReset_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMCreationNewFile(void) {
    const bool synthetic = MM_CreationNewFile_RunSynthetic() == 0;
    const bool entryPoint = MMCreationNewFile_EntryPointRegisters();
    return entryPoint && synthetic ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_ComboPlayerName(void) {
    return MM_CreationPlayerName_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM extended-culling binding (see the extern decl above). Thin wrapper over
// the C entry point in games/mm/2s2h/mm_culling_test.cpp.
static TestResult Test_MMCullingBinding(void) {
    return MM_CullingBinding_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM GameInteractor shim lock (see the extern decl above). Thin wrapper over
// the C entry point in games/mm/2s2h/mm_gi_shim_test.cpp.
static TestResult Test_MMGIShim(void) {
    return MM_GIShim_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM notification bridge lock (see the extern decl above). Thin wrapper over
// the C entry point in games/mm/2s2h/mm_notification_binding_test.cpp.
static TestResult Test_MMNotificationBinding(void) {
    return MM_NotificationBinding_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM scaled framebuffer-draw binding lock (see the extern decl above). Thin
// wrapper over the C entry point in games/mm/2s2h/mm_fb_effects_test.cpp.
static TestResult Test_MMFbEffectsBinding(void) {
    return MM_FbEffectsBinding_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM flash page-table OOB lock (see the extern decl above). Thin wrapper over
// the C entry point in games/mm/2s2h/mm_flash_filenum_test.cpp.
static TestResult Test_MMFlashFileNumOob(void) {
    return MM_FlashFileNumOob_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMUnifiedSaveCapture(void) {
    return MM_UnifiedSaveCapture_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM save-failure surface (#564 V18; see the extern decl above).
static TestResult Test_MMSaveFailureSurface(void) {
    return MM_SaveFailureSurface_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM new-save session guard (#564 V21): the wrapper lives further down, beside the other rows that need the
// display-free shared Context bring-up, because CreateHarnessStyleContext is defined below this point.

// MM capture harvest gate (#591; see the extern decl above). Thin wrapper over
// the C entry point in games/mm/2s2h/mm_capture_harvest_gate_test.cpp.
static TestResult Test_MMCaptureHarvestGate(void) {
    return MM_CaptureHarvestGate_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// OoT exit-save harvest gate (#606; see the extern decl above). Thin wrapper
// over the C entry point in games/oot/soh/oot_exit_harvest_gate_test.cpp.
static TestResult Test_OoTExitHarvestGate(void) {
    return OoT_ExitHarvestGate_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// soh_port menu registrar survival (#640; see the extern decl above). Thin
// wrapper over the C entry point in games/oot/soh/soh_menu_registrar_test.cpp.
static TestResult Test_OoTMenuRegistrars(void) {
    return OoT_MenuRegistrars_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// OoT netplay / Anchor / DummyPlayer / GameInteractor fixes (#1751, #1750; see
// the extern decl above). Thin wrapper over the C entry point in
// games/oot/soh/oot_netplay_fixes_test.cpp.
static TestResult Test_OoTNetplayFixes(void) {
    return OoT_NetplayFixes_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Tier-4 combo-settings menu rows (#655) — the wrapper lives further down,
// beside the other rows that need the display-free shared Context bring-up,
// because CreateHarnessStyleContext is defined below this point.

// MM hook-dispatch lock (see the extern decl above). Thin wrapper over the C
// entry point in games/mm/2s2h/mm_hook_dispatch_test.cpp.
static TestResult Test_MMHookDispatch(void) {
    return MM_HookDispatch_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM playtime-seed lock (see the extern decl above). Thin wrapper over the C
// entry point in games/mm/2s2h/mm_playtime_seed_test.cpp.
static TestResult Test_MMPlaytimeSeed(void) {
    return MM_PlaytimeSeed_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Pre-freeze discipline locks (#638 / #626; see the extern decls above). Thin
// wrappers over the C entry points in games/mm/2s2h/mm_scene_flag_freeze_test.cpp
// and games/oot/soh/oot_scene_flag_freeze_test.cpp.
static TestResult Test_MMSceneFlagFreeze(void) {
    return MM_SceneFlagFreeze_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_OoTSceneFlagFreeze(void) {
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (oot-scene-flag-freeze): RSBS_SOURCE_DIR is undefined\n");
    return TEST_FAIL;
#else
    return OoT_SceneFlagFreeze_RunHeadless(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
#endif
}

// #661 pool-candidate probe (see the extern decl above). Thin wrapper over the C
// entry point in games/oot/soh/oot_entrance_pin_test.cpp. Display-free: it brings
// up only the rando region graph, no Ship::Context and no archives.
static TestResult Test_OoTEntrancePin(void) {
    return OoTTest_EntrancePinPool() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1749 (see the extern decl above). Thin wrapper over the C entry point in
// games/oot/soh/oot_rando_refactor_pins_test.cpp. Display-free and ROM-free: it brings up only the hint text
// table and the rando region graph, and restores every option it pins.
static TestResult Test_OoTRandoRefactorPins(void) {
    return OoTTest_RandoRefactorPins() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH #6474 + #7383 (see the extern decl above). Thin wrapper over the C entry point in
// games/oot/soh/oot_save_editor_name_input_test.cpp. Display-free and ROM-free.
static TestResult Test_OoTSaveEditorNameInput(void) {
    return OoTTest_SaveEditorNameInput() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1848 (slice of #1752, see the extern decls above). Thin wrappers over the C entry points in
// games/oot/soh/oot_dev_tools_1752_test.cpp. Display-free and ROM-free.
static TestResult Test_OoTModMenuGroupSelect(void) {
    return OoTTest_ModMenuGroupSelect() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_OoTSaveEditorStateNames(void) {
    return OoTTest_SaveEditorStateNames() == 0 ? TEST_PASS : TEST_FAIL;
}

// #999 (see the extern decl above). Thin wrapper over the C entry point in
// games/oot/soh/oot_price_range_test.cpp. Display-free and ROM-free.
static TestResult Test_OoTPriceRangeMinimum(void) {
    return OoTTest_PriceRangeMinimum() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH #7383 (see the extern decl above). Thin wrapper over the C entry point in
// games/oot/soh/oot_save_editor_name_test.cpp. Display-free and ROM-free.
static TestResult Test_OoTSaveEditorNameEncoding(void) {
    return OoTTest_SaveEditorNameEncoding() == 0 ? TEST_PASS : TEST_FAIL;
}

// #948 (see the extern decl above). Thin wrapper over the C entry point in
// games/oot/soh/oot_mask_shop_night_door_test.cpp.
static TestResult Test_OoTMaskShopNightDoor(void) {
    return OoT_MaskShopNightDoor_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1336 (see the extern decl above). Thin wrapper over the C entry point in
// games/oot/soh/oot_room_bg_cam_guard_test.cpp.
static TestResult Test_OoTRoomBgCamGuard(void) {
    return OoT_RoomBgCamGuard_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The project hash in each game, declared here at file scope (not inside the
// anonymous namespace below) for Test_HashBytesUnsigned (#951).
namespace SohUtils {
uint32_t Hash(std::string str);
}
uint32_t Ship_Hash(std::string str);

// ============================================================================
// Internal state
// ============================================================================

namespace {

bool sTestMode = false;
bool sIntegrationTestMode = false;
GameId sTargetGame = GAME_NONE;
std::atomic<bool> sBootComplete{ false };
const char* sIntegrationTestName = nullptr;

// ============================================================================
// Test implementations
// ============================================================================

// Reproduce the harness's exact pre-boot state (rsbs/src/main.cpp): an
// uninitialized Ship::Context singleton. SHIP_HOME is pointed at a sandbox
// directory first so InitConfiguration/InitLogging write their files there
// instead of the working tree (same pattern as the .redsave tests). Note:
// libultraship only honors SHIP_HOME on Linux/macOS — on Windows the files
// land in the working directory like any portable-mode run. If the
// singleton already exists (e.g. --test all ran the other boot test first),
// CreateUninitializedInstance returns it unchanged — which mirrors the
// second game's arrival on a live context.
static std::shared_ptr<Ship::Context> CreateHarnessStyleContext(void) {
    const char* kBootTestHome = "rsbs_test_boot_home";
    std::error_code ec;
    std::filesystem::create_directories(kBootTestHome, ec);
#ifdef _WIN32
    _putenv_s("SHIP_HOME", kBootTestHome);
#else
    setenv("SHIP_HOME", kBootTestHome, 1);
#endif
    auto ctx = Ship::Context::CreateUninitializedInstance(RsbsVersion_WindowTitle(), "soh", "shipofharkinian.json");

    // Take crash handling before any bring-up runs (#388). A unit test is
    // unattended by definition even though it runs under a live DISPLAY
    // (rando-gen needs Xvfb), so say so explicitly rather than letting the
    // DISPLAY heuristic conclude "desktop session". Without this, a fault
    // inside the bring-up below ends in libultraship's modal
    // SDL_ShowSimpleMessageBox and the test burns its full CTest timeout
    // instead of reporting a crash.
    HeadlessCrash_ForceHeadless();
    if (ctx) {
        HeadlessCrash_ClaimAndInstall();
    }

    return ctx;
}

// MM HUD placement reader (W6-HUD-A, see the extern decl beside cosmetic-gfx-stub). The display-free shared
// bring-up, because the row writes and clears MM's gHudEditor.* keys.
static TestResult Test_MMHudEditorReader(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_HudEditorReader_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM text mods (2Ship #2000, see the extern decl beside mm-hud-editor-reader). The display-free shared bring-up, for
// the ResourceManager the row mounts its two scratch folders into.
//
// SKIP (not FAIL) when soh.o2r is unresolvable, the same policy as zip-contention: with no archive mounted at the
// bring-up libultraship pauses the resource thread pool, so the row's synchronous table load would never return and
// the netplay-relay job's archive-less control run of this label would burn the row's timeout (and AllTests').
static TestResult Test_MMTextMods(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    const std::string sohArchive = Ship::Context::LocateFileAcrossAppDirs("soh.o2r");
    if (!std::filesystem::exists(sohArchive)) {
        printf("[TEST] SKIP: no soh.o2r resolvable (tried '%s'): the archive-less redship control run keeps this row "
               "skipped by design (#562)\n",
               sohArchive.c_str());
        return TEST_SKIP;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_TextMods_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Sound font ids in 16 bits (#1743, #1467 item 1); body in src/common/tests/test_audio_font_ids.c. The display-free
// shared bring-up, because the resource legs mount a temporary O2R and parse sequences through the resource manager.
static TestResult Test_AudioFontIds(void) {
    printf("[TEST] audio-font-ids: sound font ids are 16-bit in both games (#1743, #1467 item 1)\n");
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return AudioFontIds_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM sequence replacement (W6-AUDIO-SEQ, see the extern decl beside seq-map-bounds). The display-free shared
// bring-up, because the row writes and clears MM's and SoH's gAudioEditor.* keys.
static TestResult Test_MMAudioEditorReplacement(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_AudioEditorReplacement_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH Audio Editor backport O12 (see the extern decl beside mm-audio-editor-replacement). The display-free shared
// bring-up, because leg 3 writes and puts back one gAudioEditor.ReplacedSequences.* key.
static TestResult Test_OoTAudioEditorEntries(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_AudioEditorEntries_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// 2Ship config import (W6-IMPORT, see the extern decl beside cvar-classification). The display-free shared bring-up,
// because the row writes and clears the imported keys in the CVar store (in memory only: it saves no config).
static TestResult Test_TwoShipImportMmKeys(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_TwoShipImport_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Backport O16 (SoH 0cf2b3701, faed544b2): the Dark Link guards arm under the
// enemy randomizer, Crowd Control or Sail, and the GELDB labels read "Gerudo
// Thief". Body in games/oot/soh/oot_dark_link_fixes_test.cpp; return 0 on
// pass. The display-free shared bring-up, because the row writes and clears
// the three trigger CVars.
extern "C" int OoT_DarkLinkFixes_RunHeadless(void);
static TestResult Test_OoTDarkLinkFixes(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_DarkLinkFixes_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

extern "C" int OoT_EnemyRandoCleanup_RunHeadless(void);
static TestResult Test_OoTEnemyRandoCleanup(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_EnemyRandoCleanup_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Backport #1753 (SoH 236c9c81f, 5c55c01c6, cca66cdc5): the Bombchu Bowling, frogs' Ocarina game and Shooting
// Gallery options are GameInteractor_Should hooks. Body in games/oot/soh/oot_minigame_hookify_test.cpp; return 0
// on pass. The display-free shared bring-up, because the row writes and clears the option CVars.
extern "C" int OoT_MinigameHookify_RunHeadless(void);
static TestResult Test_OoTMinigameHookify(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_MinigameHookify_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Backport #1925 (slice of #1753; SoH ca0a17cfe, upstream PR 7070): Bombchu Bowling's First Prize option arms under
// CustomizeBombchuBowling on non-randomizer files, and the randomizer's prize-select and prize-order logic runs as
// GameInteractor_Should VB hooks. Body in games/oot/soh/oot_bombchu_bowling_first_prize_test.cpp; return 0 on pass.
// The display-free shared bring-up, because the row writes and clears the option CVars.
extern "C" int OoT_BombchuBowlingFirstPrize_RunHeadless(void);
static TestResult Test_OoTBombchuBowlingFirstPrize(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_BombchuBowlingFirstPrize_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Backport #1753 (SoH e628cf057, d9ebce9f9, 412b60a02, b81d47d79): Blue Fire Arrows, Additional Reticles, Text
// Speed, and Better Owl hooks; and (SoH 97fb13cbe, 3e0225272, bd8a5825f) Move in First Person's hooks, with z_player.c
// and the Bindings window read from the checkout (RSBS_SOURCE_DIR). Body in
// games/oot/soh/oot_items_text_hookify_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and clears the nine option CVars.
extern "C" int OoT_ItemsTextHookify_RunHeadless(const char* sourceDir);
static TestResult Test_OoTItemsTextHookify(void) {
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (oot-items-text-hookify): RSBS_SOURCE_DIR is undefined\n");
    return TEST_FAIL;
#else
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_ItemsTextHookify_RunHeadless(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
#endif
}

// Backport #1923 (SoH 228f9fece, upstream PR 6642): adult mask display lists for mods
// (AgeDependentMasks.cpp, object_link_boy.h, GIVanillaBehavior.h, z_player.c). Body in
// games/oot/soh/oot_adult_mask_dl_test.cpp; return 0 on pass.
//
// SKIP (not FAIL) when soh.o2r is unresolvable, the same policy as mm-text-mods: with no archive mounted at the
// bring-up libultraship pauses the resource thread pool, so leg 3's ResourceGetIsCustomByName would never return and
// the netplay-relay job's archive-less control run of this label would burn the row's timeout (and AllTests').
extern "C" int OoT_AdultMaskDl_RunHeadless(const char* sourceDir);
static TestResult Test_OoTAdultMaskDl(void) {
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (oot-adult-mask-dl): RSBS_SOURCE_DIR is undefined\n");
    return TEST_FAIL;
#else
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    const std::string sohArchive = Ship::Context::LocateFileAcrossAppDirs("soh.o2r");
    if (!std::filesystem::exists(sohArchive)) {
        printf("[TEST] SKIP: no soh.o2r resolvable (tried '%s'): the archive-less redship control run keeps this row "
               "skipped by design (#562)\n",
               sohArchive.c_str());
        return TEST_SKIP;
    }
    if (OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_AdultMaskDl_RunHeadless(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
#endif
}

// Backport #1753 (SoH b424e4d57, upstream PR 6689; af8cac9e6, upstream PR 6973): 17 enhancement hook files sorted
// into upstream's folders. Body in games/oot/soh/oot_enhancement_folders_test.cpp; return 0 on pass. No bring-up: the
// row only reads ShipInit's registration sites and the source tree, and writes nothing.
extern "C" int OoT_EnhancementFolders_RunHeadless(const char* sourceDir);
static TestResult Test_OoTEnhancementFolders(void) {
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (oot-enhancement-folders): RSBS_SOURCE_DIR is undefined\n");
    return TEST_FAIL;
#else
    return OoT_EnhancementFolders_RunHeadless(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
#endif
}

// Backport #1847 and #1882 (slice of #1751; SoH 1c58bcc3e, 65ffd5445,
// b09c0733e, upstream PR 6815): IvanCoop.cpp ShipInit hooks, lazy ActorDB
// registration, immediate kill on toggle-off, and ShouldActorUpdate distance
// patch/clamp. Body in games/oot/soh/oot_ivan_coop_test.cpp; return 0 on pass.
extern "C" int OoT_IvanCoop_RunHeadless(void);
static TestResult Test_OoTIvanCoop(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_IvanCoop_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH c93b6188c (#1748): the swim-void respawn takes the entrance's room. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; pure helper, no Context needed.
extern "C" int OoT_SwimVoidRespawnRoom_RunHeadless(void);
static TestResult Test_OoTSwimVoidRespawnRoom(void) {
    return OoT_SwimVoidRespawnRoom_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 8584ced40b (#1742): the Fix Two-Handed Idle Animations option. Body in
// games/oot/soh/oot_two_handed_idle_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and clears the TwoHandedIdle CVar.
extern "C" int OoT_TwoHandedIdleAnim_RunHeadless(void);
static TestResult Test_OoTTwoHandedIdleAnim(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_TwoHandedIdleAnim_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 16ee01404 (#1747): the bow unequips a bow-with-magic-arrow button. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; pure helper, no Context needed.
extern "C" int OoT_ItemUnequipBow_RunHeadless(void);
static TestResult Test_OoTItemUnequipBow(void) {
    return OoT_ItemUnequipBow_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 172b373fb (#1747): the customised fishing minimum sets the vanilla prize. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and clears two fishing CVars.
extern "C" int OoT_FishingPrizeThreshold_RunHeadless(void);
static TestResult Test_OoTFishingPrizeThreshold(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_FishingPrizeThreshold_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 490e13616 (#1746): the Save Editor's sword test. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; pure helper, no Context needed.
extern "C" int OoT_SaveEditorSwordRange_RunHeadless(void);
static TestResult Test_OoTSaveEditorSwordRange(void) {
    return OoT_SaveEditorSwordRange_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 8b3d91506 (#1750): title card position names and the All margins buttons. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and clears the HUD position and margin CVars.
extern "C" int OoT_TitleCardCvars_RunHeadless(void);
static TestResult Test_OoTTitleCardCvars(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_TitleCardCvars_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 11fd0e0e7 (#1750): the Bow Body colour and its derived colours. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and restores cosmetic colour CVars.
extern "C" int OoT_BowBodyCosmetic_RunHeadless(void);
static TestResult Test_OoTBowBodyCosmetic(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_BowBodyCosmetic_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1924 (SoH bf37645d7, 0e5083931, e9bdda9c8, 6a5172019, cb215ede8): OoT custom equipment rewrite,
// milk held-bottle handler, limb-draw/pause dispatches, and Cosmetics Editor OnAssetAltChange hook.
// Body in games/oot/soh/oot_custom_equipment_refactor_test.cpp; display-free and ROM-free.
extern "C" int OoT_CustomEquipmentRefactor_RunHeadless(void);
// SKIP (not FAIL) when soh.o2r is unresolvable, the same policy as mm-text-mods: with no archive mounted at the
// bring-up libultraship pauses the resource thread pool, so ResourceGetIsCustomByName on an absent path never returns.
static TestResult Test_OoTCustomEquipmentRefactor(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    const std::string sohArchive = Ship::Context::LocateFileAcrossAppDirs("soh.o2r");
    if (!std::filesystem::exists(sohArchive)) {
        printf("[TEST] SKIP: no soh.o2r resolvable (tried '%s'): the archive-less redship control run keeps this row "
               "skipped by design (#562)\n",
               sohArchive.c_str());
        return TEST_SKIP;
    }
    if (OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_CustomEquipmentRefactor_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 847e3cd32 (#1747): Lake Hylia's minimap follows the raised-water flag. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; pure helper over gSaveContext (restored), no Context needed.
extern "C" int OoT_LakeHyliaMinimap_RunHeadless(void);
static TestResult Test_OoTLakeHyliaMinimap(void) {
    return OoT_LakeHyliaMinimap_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 7b7b799fa (#1749): the randomizer's Lake Hylia water switch moves the water 10x faster. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// runs actor code that logs and dispatches the flag hooks.
extern "C" int OoT_LakeHyliaWaterSpeed_RunHeadless(void);
static TestResult Test_OoTLakeHyliaWaterSpeed(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_LakeHyliaWaterSpeed_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 8bc72638c, upstream PR 6568 (#1747): the randomizer's Lake Hylia water switches live in
// LakeHyliaWaterControl.cpp. Body in games/oot/soh/oot_upstream_small_fixes_test.cpp; return 0 on pass. The
// display-free shared bring-up, because the row runs game code that logs and the departure's retire.
// SKIP (not FAIL) when soh.o2r is unresolvable, as oot-custom-equipment-refactor does: leg (b)'s switch hook loads the
// minimap texture by name, and with no archive mounted libultraship pauses the resource thread pool, so that load never
// returns.
extern "C" int OoT_LakeHyliaWaterControl_RunHeadless(void);
static TestResult Test_OoTLakeHyliaWaterControl(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    const std::string sohArchive = Ship::Context::LocateFileAcrossAppDirs("soh.o2r");
    if (!std::filesystem::exists(sohArchive)) {
        printf("[TEST] SKIP: no soh.o2r resolvable (tried '%s'): the archive-less redship control run keeps this row "
               "skipped by design (#562)\n",
               sohArchive.c_str());
        return TEST_SKIP;
    }
    if (OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_LakeHyliaWaterControl_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH a089fa60b (#1747): Hover Fishing restores the NTSC 1.0 cast. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and clears the HoverFishing CVar.
extern "C" int OoT_HoverFishing_RunHeadless(void);
static TestResult Test_OoTHoverFishing(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_HoverFishing_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH c642e8c4d (#1732, the gu_pc.c hunks): guMtxIdent writes a fixed-point identity matrix when GBI_FLOATS is
// unset, and guMtxF2L/guMtxL2F round-trip S15.16 values. Body in games/oot/soh/oot_upstream_small_fixes_test.cpp;
// pure helper, no Context needed.
extern "C" int OoT_GuMtxIdent_RunHeadless(void);
static TestResult Test_OoTGuMtxIdent(void) {
    return OoT_GuMtxIdent_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 5494a81eb (#1749): Market Sneak replaces only the Market Entrance night guard's text. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and clears the MarketSneak CVar.
extern "C" int OoT_MarketSneakScene_RunHeadless(void);
static TestResult Test_OoTMarketSneakScene(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_MarketSneakScene_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 37db03481 (#1749): the injected Gold Skulltula count says "1 token". Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and clears the item-count CVars.
extern "C" int OoT_SkulltulaTokenCount_RunHeadless(void);
static TestResult Test_OoTSkulltulaTokenCount(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_SkulltulaTokenCount_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 25eb09180, 3be7eff02, 38e12a33c (#1749): Arrow Cycle's rewrite and magic check. Body in
// games/oot/soh/oot_upstream_small_fixes_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and clears the BowArrowCycle and TimelessEquipment CVars.
extern "C" int OoT_ArrowCycleMagic_RunHeadless(void);
static TestResult Test_OoTArrowCycleMagic(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_ArrowCycleMagic_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH d097e0f60 (#1917): the screen reader's Ganon's Castle scene names. Body in
// src/common/tests/test_oot_tts_scene_names.c; display-free and ROM-free source read, no Context needed.
static TestResult Test_OoTTtsSceneNames(void) {
    return OoTTtsSceneNames_Run();
}

// #1737 (SoH 2af5d2112): Reworked Targeting answers the two Z-target vanilla behaviours only while its setting is on.
// Body in games/oot/soh/oot_camera_targeting_options_test.cpp; return 0 on pass. The display-free shared bring-up,
// because the row writes and clears the setting's CVars.
extern "C" int OoT_CameraTargetingOptions_RunHeadless(void);
static TestResult Test_OoTCameraTargetingOptions(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_CameraTargetingOptions_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1741: the four custom ocarina-note buttons' saved mapping id lists lose the pre-#1740 Cosmetics Editor D-pad copies
// at start-up, without touching the D-pad's own list or settings record. Body in
// games/oot/soh/oot_ocarina_note_mapping_cleanup_test.cpp; return 0 on pass. The display-free shared bring-up, because
// the row writes and restores controller CVars in memory. This bring-up runs the once-per-process #1741 hook, which
// saves the config only if the staged config already holds strays; the row never calls ReloadAllMappingsFromConfig.
extern "C" int OoT_OcarinaNoteMappingCleanup_RunHeadless(void);
static TestResult Test_OoTOcarinaNoteMappingCleanup(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_OcarinaNoteMappingCleanup_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1747: OoT minigame options (IngoRaceOnce, HorsebackArchery, DivingGameTimer, RupeeDashScaling).
extern "C" int OoT_MinigameOptions_RunHeadless(void);
static TestResult Test_OoTMinigameOptions(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_MinigameOptions_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1747 (upstream PR 7373): OoT minimum heat/water timer (HazardTimerMin.cpp).
extern "C" int OoT_HazardTimerMin_RunHeadless(void);
static TestResult Test_OoTHazardTimerMin(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_HazardTimerMin_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1930 (#1917): OoT streamed music, 2D background / weather fixes, shop fixed camera, and One-Hit Gold Skulltulas.
extern "C" int OoT_EnhBackports1917_RunHeadless(void);
static TestResult Test_OoTEnhBackports1917(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_EnhBackports1917_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1929 (slice of #1917; upstream PR 6650, upstream PR 7493, upstream PR 7550):
// Crowd Control game-thread execution, AddOrTakeAmmo clamp, and Return_Item Giant's Knife.
extern "C" int OoT_NetplayFixes1917_RunHeadless(void);
static TestResult Test_OoTNetplayFixes1917(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_NetplayFixes1917_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1420 (see the extern decl beside oot-price-range-minimum). The display-free shared bring-up, because leg 1 writes
// and clears the randomizer's Triforce Hunt and Ganon's Boss Key keys and the [Both Games] goal (in memory only).
static TestResult Test_OoTTrackerSohFixes(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoTTest_TrackerSohFixes() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1588 (see the extern decl beside oot-room-bg-cam-guard). The display-free shared bring-up, because the handler
// leg reads and restores Consumable_MagicInfinite.* in the CVar store (in memory only).
static TestResult Test_OoTVanillaMagicBoundary(void) {
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (oot-vanilla-magic-boundary): RSBS_SOURCE_DIR is undefined\n");
    return TEST_FAIL;
#else
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_VanillaMagicBoundary_RunHeadless(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
#endif
}

// #1747 (SoH 6606eefbf, ef014a35e, 3250cc27f, 0ed782ddc, a629af2e9): the five QoL options' VB handlers. Body in
// games/oot/soh/oot_qol_options_1747_test.cpp; return 0 on pass. The display-free shared bring-up, because the row
// writes and clears the six option CVars (in memory only).
extern "C" int OoT_QolOptions1747_RunHeadless(void);
static TestResult Test_OoTQolOptions1747(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_QolOptions1747_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1917 (SoH 1a8528752, upstream PR 7261): Pause Warp L/Z and ocarina checks. Body in
// games/oot/soh/oot_pause_warp_1917_test.cpp; return 0 on pass. Display-free shared Context bring-up (writes/clears
// PauseWarp in memory only).
extern "C" int OoT_PauseWarp1917_RunHeadless(void);
static TestResult Test_OoTPauseWarp1917(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_PauseWarp1917_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1921 (upstream PR 6136, upstream PR 7108): Remote Bombchu registration, key gating, unconditional OnPlayDestroy,
// StartControl reached and the no-free-sub-camera case, the departure reset, the option-off path with either game
// running, and the teardown stop with no Player. Body in games/oot/soh/oot_remote_bombchu_test.cpp; return 0 on pass.
// Display-free shared Context bring-up (writes/clears gEnhancements.RemoteBombchu in memory only).
extern "C" int OoT_RemoteBombchu_RunHeadless(void);
static TestResult Test_OoTRemoteBombchu(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_RemoteBombchu_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1909 (upstream PR 6305): Kokiri fade hookify (VB_FADE_KOKIRI). Body in games/oot/soh/oot_kokiri_fade_test.cpp;
// return 0 on pass. Display-free shared Context bring-up (writes/clears DisableKokiriDrawDistance in memory only).
extern "C" int OoT_KokiriFade_RunHeadless(void);
static TestResult Test_OoTKokiriFade(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_KokiriFade_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1747 (SoH ad7d0a66d, upstream PR 7235): CutsceneTime_SimulateScript clock stepping. Body in
// games/oot/soh/oot_cutscene_time_test.cpp; return 0 on pass. Display-free, ROM-free, no Context bring-up.
extern "C" int OoT_CutsceneTime_RunHeadless(void);
static TestResult Test_OoTCutsceneTime(void) {
    return OoT_CutsceneTime_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1755: seven small MM options (display-free shared Context bring-up for ShipInit CVar reads/writes).
static TestResult Test_MMSmallOptions1755(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_SmallOptions1755_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1927 (tracker #1755): MM Curiosity Shop Refills + Ammo Buyback Seahorse (display-free shared Context bring-up).
static TestResult Test_MMCuriosityShopRefills1755(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_CuriosityShopRefills1755_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1884 (tracker #1755): Treasure Chest Shop maze enhancement (display-free shared Context bring-up).
static TestResult Test_MMTreasureChestShopMaze1755(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_TreasureChestShopMaze1755_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1926 (tracker #1755): Boss Health Multiplier and Goron Rolling Spikes Require Shield (display-free bring-up).
static TestResult Test_MMDifficultyOptions1755(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_DifficultyOptions1755_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM new-save session guard (#564 V21; see the extern decl above). The display-free shared bring-up, because leg 7
// (W6-DEV, #1238) writes and clears Debug Mode's gDeveloperTools.* keys and drives MM's ShipInit registrars on them,
// and every CVar call dereferences the Ship::Context singleton (a pure row has none, so the leg faulted).
static TestResult Test_MMNewSaveSessionGuard(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_NewSaveSessionGuard_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM resume-path cold-boot contract (see the extern decl above). Thin wrapper
// over the C entry point in games/mm/2s2h/mm_resume_state_test.cpp. Unlike
// its mm-resume-arena sibling, this one needs the same display-free shared
// bring-up as the Gui/registrar-coverage rows below — MM_StartupRestore_RunHeadless
// now drives RegisterSavingEnhancements directly (#617), so its restored
// shipSaveContext.lastTimeLog assertion is checking the same live seeder a
// real MM boot has, not an isolated process that never registered it. That
// registrar's CVAR_REMEMBER_SAVE_LOCATION leg also reads the Ship::Context
// singleton's ConsoleVariables.
TestResult Test_MMStartupRestore(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_StartupRestore_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// CosmeticEditor gfx-wrapper contract (see the extern decl above). Thin
// wrapper over the C entry point in games/mm/2s2h/CosmeticGfxSingleExe.cpp.
// Since W6-COS-A (#1239) the wrappers' colour lookup reads SoH's Cosmetics
// Editor keys and MM's own colour keys, so the row needs the display-free
// shared bring-up for the ConsoleVariables it sets and clears.
TestResult Test_CosmeticGfxStub(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return CosmeticGfxStub_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The cross-game arrival is MM's intro event (#654; see the extern decl above).
// Thin wrapper over the C entry point in
// games/mm/2s2h/mm_combo_first_cycle_test.cpp. Needs the same display-free
// shared bring-up as its mm-startup-restore sibling, and for the same reason: it
// drives the real MM_Play_ConsumeStartupEntrance, whose closing
// GameInteractor_ExecuteOnSaveLoad dispatches whatever registrars an earlier row
// in this process armed, and those read the Ship::Context singleton's
// ConsoleVariables.
TestResult Test_MMComboFirstCycle(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_ComboFirstCycle_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Needs the display-free shared bring-up its mm-paired-profile sibling has: it
// drives the real ResolvePairedProfile and MM_Rando_ComputeProfileStamp, which
// read the Ship::Context singleton's ConsoleVariables (alone in its process, as
// CTest runs it, that singleton is otherwise null and the row crashes).
TestResult Test_MMMoonCrashCycleForced(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_MoonCrashCycleForced_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1278: the Story skip leg arms SkipMoonCrash.cpp through ShipInit and its CVar,
// so the row takes the same display-free bring-up as mm-moon-crash-cycle-forced.
static TestResult Test_MMMoonCrashArrival(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_MoonCrashArrival_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1305: the same bring-up as mm-moon-crash-arrival (the Story skip's hook armed
// through ShipInit and its CVar).
static TestResult Test_MMMoonCrashStorySkipIcons(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_MoonCrashStorySkipIcons_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1175: the crossing's give and the cycle reset run 2Ship code that may read
// a CVar, and the profile stamp and the load-time restore read the CVar store,
// so both rows take the same display-free bring-up as
// mm-moon-crash-cycle-forced.
static TestResult Test_MMCycleKeepItems(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_CycleKeepItems_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMCycleRazorSword(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_CycleRazorSword_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1850 (tracker #1755): three backported Time Cycle options (display-free shared Context bring-up).
static TestResult Test_MMCycleOptions1755(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_CycleOptions1755_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMKeepItemsResetFrozen(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_KeepItemsResetFrozen_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_BootOoT(void) {
    printf("[TEST] boot-oot: shared-context bring-up leaves no null subsystems (#329)\n");
    sTargetGame = GAME_OOT;
    sBootComplete = false;

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    // Run the display-free prefix of the bring-up OoT's OTRGlobals
    // constructor performs. #329's failure mode was exactly this being
    // skipped on the harness context: OTRGlobals::Initialize() then crashed
    // dereferencing the null ResourceManager. Scope honesty: this drives the
    // extracted helper, not the constructor itself — a regression INSIDE the
    // constructor's branch logic (e.g. re-adding an early return before the
    // helper call) is only caught by the archive-gated int-boot tests, which
    // boot the real binary. Window/audio init needs a display and likewise
    // stays in the int tier.
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: OoT_InitSharedContextSubsystems reported failure\n");
        return TEST_FAIL;
    }

    if (ctx->GetConfig() == nullptr) {
        printf("[TEST] FAIL: Config is null after bring-up\n");
        return TEST_FAIL;
    }
    if (ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: ConsoleVariables is null after bring-up\n");
        return TEST_FAIL;
    }
    if (ctx->GetControlDeck() == nullptr) {
        printf("[TEST] FAIL: ControlDeck is null after bring-up\n");
        return TEST_FAIL;
    }
    if (ctx->GetResourceManager() == nullptr) {
        printf("[TEST] FAIL: ResourceManager is null after bring-up — the #329 crash predicate\n");
        return TEST_FAIL;
    }
    if (ctx->GetResourceManager()->GetArchiveManager() == nullptr) {
        printf("[TEST] FAIL: ArchiveManager is null after bring-up\n");
        return TEST_FAIL;
    }
    if (ctx->GetConsole() == nullptr) {
        printf("[TEST] FAIL: Console is null after bring-up\n");
        return TEST_FAIL;
    }

    printf("[TEST] PASS: display-free shared subsystems all initialized\n");
    return TEST_PASS;
}

// #990 tracker-arrival-recalc (body: tests/test_tracker_arrival_recalc.c). The arrival's
// apply + redeem reach the real consumers, which read the CVar store, so the
// row needs the display-free shared Context bring-up first.
static TestResult Test_TrackerArrivalRecalc(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    CVarSetInteger("gSettings.Notifications.Mute", 1);
    const TestResult result = TrackerArrivalRecalc_Run();
    CVarClear("gSettings.Notifications.Mute");
    return result;
}

// #878 crossing-arrival-toasts (body: tests/test_crossing_toasts.c, included
// beside test_foreign_award.c). The overlay's Emit reads the CVar store, so the
// row needs the display-free shared Context bring-up first; it mutes the
// overlay so no unmuted toast reaches OoT's audio.
static TestResult Test_CrossingArrivalToasts(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    CVarSetInteger("gSettings.Notifications.Mute", 1);
    const TestResult result = CrossingArrivalToasts_Run();
    CVarClear("gSettings.Notifications.Mute");
    return result;
}

// #1222 foreign-outbox-full-mm (body: tests/test_foreign_outbox_full.c): the
// refused sale's toast reaches the overlay's Emit, so the same bring-up and mute.
static TestResult Test_ForeignOutboxFullMM(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    CVarSetInteger("gSettings.Notifications.Mute", 1);
    const TestResult result = ForeignOutboxFullMM_Run();
    CVarClear("gSettings.Notifications.Mute");
    return result;
}

extern "C" int Rando_HeadlessSeedTest(const char* seedStr);
// Full-bring-up generation lock (#560 "Why CI never saw it"; body in
// games/oot/soh/Enhancements/randomizer/randomizer.cpp). Driven by the ONE rando
// row that does not set RSBS_DISABLE_OTR_INIT=1: it first proves the normally
// masked init block actually ran (populated ExtensionCache + vanilla item table +
// registered debug console — the anti-vacuity guard), then generates through the
// THREADED entry a player's file select takes rather than the synchronous
// overload every other row uses.
extern "C" int Rando_HeadlessFullInitSeedTest(const char* seedStr);
// Lane B unified-seed determinism bridge (body in
// games/oot/soh/Enhancements/randomizer/3drando/menu.cpp). Runs ONE seed
// generation, asserts the live producer stamped gComboCtx, and writes a
// canonical placement+seed digest to `outPath` (NULL => stdout). Returns 0 on
// success. Kept behind a C entry point so the OoT randomizer headers never enter
// this delicate multi-include TU, mirroring MM_SceneExecute_RunHeadless.
extern "C" int Rando_HeadlessSeedDeterminismDigest(const char* seedStr, const char* outPath);
// Lane C1 foreign-placement determinism (body in games/mm/2s2h/
// mm_rando_gen_test.cpp): generates the PAIRED MM world keyed off the
// gComboCtx the OoT digest run just stamped and APPENDS the MM world identity
// + every foreign placement to the same digest file, so the SeedDeterminism
// two-process diff covers the whole paired world.
extern "C" int MM_Rando_HeadlessForeignDigest(const char* outPath);
// #982 (body in games/mm/2s2h/mm_rando_gen_test.cpp): the player's path, digested:
// the Generate button's worker-thread generation with the full OTR bring-up, then
// the real paired creation event, written with the same two writers as above.
extern "C" int MM_Rando_HeadlessPlayerPathDigest(const char* seedStr, const char* outPath);
// #1044 (bodies in games/mm/2s2h/mm_rando_gen_test.cpp): the seed package's
// rando-tier locks -- the two-process round trip, the settings changed between
// Generate and file creation, and the golden of a file created from a package.
extern "C" int MM_SeedPackage_TestWrite(const char* seed, const char* pkgPath, const char* reportPath);
extern "C" int MM_SeedPackage_TestGenerate(const char* seed);
// ForeignItemsSingleExe.cpp (#1044): the completed paired world's parts, the digest among them.
extern "C" int OoT_PairedGen_CompletedWorld(const uint8_t** outHalf, size_t* outHalfSize, const char** outDigest,
                                            const char** outMMProfile, uint32_t* outUnprovedHalves, unsigned* outGoal);
extern "C" int MM_SeedPackage_TestLoad(const char* pkgPath, const char* reportPath);
extern "C" int MM_SeedPackage_TestCVarsFrozen(const char* seed, const char* scratchDir);
// #1542 (review): MM's Shuffle Songs is the freeze's at both completions.
extern "C" int MM_SeedPackage_TestSongsFrozenAtCreation(const char* seed, const char* scratchDir);
extern "C" int MM_SeedPackage_TestGoldenWrite(const char* seed, const char* pkgPath);
extern "C" int MM_SeedPackage_TestGoldenCreate(const char* pkgPath, const char* outPath);
// randomizer.cpp (#982): Rando_HeadlessFullInitSeedTest's audio teardown.
extern "C" void Rando_HeadlessFullInitTeardown(void);
extern "C" int OoT_ComboLogic_TestSetNativeGeneralPass(int native);
// Hint-validity lock (#441, body in menu.cpp): generates one seed, then asserts
// every enabled hint names a REAL item — no hint may resolve to the no-item
// sentinel, hinted locations must hold items, and each hinted location's name
// must round-trip through locationNameToEnum (the transform the save file puts
// hints through). Returns 0 only if every enabled hint passes all three.
extern "C" int Rando_HeadlessHintValidityTest(const char* seedStr);
// #1162 (menu.cpp): the same checks under Hint Distribution = Useless (40 gag
// stones, never "No Hint") and under two Ganon's Trials (only required ones hinted).
extern "C" int Rando_HeadlessHintValidityVariantsTest(const char* seedStr);
// #1435 (menu.cpp): Ganon's door with its key "Start With": "your pocket" with no
// Triforce Hunt, no hint at all under one (the hunt opens the door).
extern "C" int Rando_HeadlessGanonDoorHintTest(const char* seedStr);
// Hint-RELOAD lock (#441, body in menu.cpp): generates one seed, then drives the
// REAL randomizer section through save -> Rando::Context reset -> reload (exactly
// as loading a saved file does) and asserts every enabled item hint still renders
// the same text and never the no-item sentinel. This is the runtime complement to
// the generation-time RandoHintValidity lock: #445's checks re-render hints
// against the live, fully-filled context, so they cannot see a placement table
// that fails to rehydrate on load.
extern "C" int Rando_HeadlessHintReloadTest(const char* seedStr);
// Cross-game arrival lock (#441, body in menu.cpp): THE operator-visible defect.
// A switch into OoT cold-boots the title chain, whose Title_Destroy ->
// OoT_Sram_InitSram -> Save_Init wiped the Rando::Context placement table while
// the frozen save is restored without re-running LoadRandomizer, so every item
// hint stranded on RG_NONE ("No Item") though its location phrasing survived.
// Drives the real Save_Init with and without the arrival flag.
extern "C" int Rando_HeadlessHintCrossGameTest(const char* seedStr);
extern "C" void InitOTRForMMFirstBoot(int argc, char* argv[]);
// Arrival-rehydration lock (#482), bodies in the three OoT tracker TUs
// (randomizer_item_tracker.cpp / randomizer_check_tracker.cpp /
// randomizer_hint_tracker.cpp). Each drives the REAL SaveManager initFunc that
// the arrival title-demo Save_InitFile(true) dispatches (ItemTrackerInitFile /
// InitTrackerData / HintTracker::InitHintTrackerData), with the OoT arrival flag
// set (the out-of-save tracker global must survive) and without it (the clear
// must still fire, so the pass is not vacuous). All are pure -- no OTR/display
// -- so they run in the display-free suite. Each returns a failure count.
extern "C" int RandoTest_ItemTrackerArrivalLock(void);
extern "C" int RandoTest_CheckTrackerArrivalLock(void);
extern "C" int RandoTest_HintTrackerArrivalLock(void);
// 490e13616 (#1749, item_pool.cpp): the Ice Trap Percent rolls and junkToAdd of the last item pool.
extern "C" void OoT_ItemPool_TestIceTrapRolls(uint32_t* outRolls, uint32_t* outJunkToAdd);

TestResult Test_RandoGen(void) {
    printf("[TEST] rando-gen: seed generation succeeds with default settings (#337)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    // Full OoT bring-up minus the extraction prompt (the MM-first path):
    // tolerant of a missing oot.o2r, constructs OTRGlobals::Instance,
    // gRandomizer and gRandoContext, which the fill logic dereferences all
    // over. Needs a display (Fast3dWindow) — run under Xvfb.
    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = Rando_HeadlessSeedTest("RSBSDIAG1");
    printf("[TEST] %s: seed generation rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    if (rc != 0) {
        return TEST_FAIL;
    }
    // 490e13616 (#1749): Ice Trap Percent 0 draws no ice trap roll for the junk it adds (upstream `> 0`; the
    // old `>= 0` drew one Random(0, 101) per junk item and could add nothing). The default world (RandoGen)
    // asserts no roll, and so does RandoGenIceTrapPlentiful (Item Pool Plentiful); RandoGenIceTrapPercent (Ice
    // Trap Percent 50) asserts one roll per junk item, so the counter is live.
    uint32_t iceRolls = 0;
    uint32_t iceJunk = 0;
    OoT_ItemPool_TestIceTrapRolls(&iceRolls, &iceJunk);
    const int icePercent = CVarGetInteger("gRandoSettings.IceTrapPercent", 0);
    printf("[TEST] rando-gen: Ice Trap Percent %d: %u roll(s) for %u junk item(s)\n", icePercent, (unsigned)iceRolls,
           (unsigned)iceJunk);
    if (icePercent < 100 && iceJunk == 0) {
        printf("[TEST] FAIL: the item pool added no junk, so the Ice Trap Percent leg cannot tell its rolls\n");
        return TEST_FAIL;
    }
    const uint32_t iceWant = (icePercent > 0 && icePercent < 100) ? iceJunk : 0u;
    if (iceRolls != iceWant) {
        printf("[TEST] FAIL: Ice Trap Percent %d drew %u roll(s), want %u (490e13616)\n", icePercent,
               (unsigned)iceRolls, (unsigned)iceWant);
        return TEST_FAIL;
    }
    return TEST_PASS;
}

// #560 coverage hole. rando-gen above, and all 13 of its siblings, run under
// RSBS_DISABLE_OTR_INIT=1, so CI's only seed-generation coverage runs a bring-up
// with OTRAudio_Init / OTRExtScanner / VanillaItemTable_Init / DebugConsole_Init
// all skipped (OTRGlobals.cpp:1811-1823), and drives the synchronous 3-arg
// GenerateRandomizer inline. This entry is the same generation with none of that
// masked and with the fill on a worker thread, which is what a player gets. It
// asserts the un-masking BEFORE generating so the row cannot pass vacuously if
// the env flag is ever re-added to it. Needs a display (Fast3dWindow) like
// rando-gen, so `--test all` skips it.
TestResult Test_RandoGenFullInit(void) {
    printf("[TEST] rando-gen-full-init: seed generation with the full OTR bring-up live, on a worker thread "
           "(#560)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    // Hard precondition, checked before bring-up because the failure mode is a
    // 300-second HANG rather than a crash. With no archive loaded libultraship
    // pauses the ResourceManager thread pool permanently (libultraship
    // ResourceManager.cpp:58-61, "Nothing ever unpauses the thread pool"), and
    // OTRAudio_Init inside the un-masked block does a synchronous
    // ResourceMgr_LoadDirectory("audio") whose .get() then never returns. That is
    // the real, previously-undocumented reason this tier carries
    // RSBS_DISABLE_OTR_INIT=1 — and it is why CI's rando rows had been running
    // with zero archives mounted for as long as the tier has existed (they were
    // staged where only the install rules look; #560 fixes that in BOTH places
    // the archive can come from — copy-existing-otrs.cmake / the Generate*Otr
    // targets for a locally built archive, and a staging step in each workflow
    // for the CI case where it arrives as a downloaded artifact instead).
    // Resolve exactly the way the bring-up will (OTRGlobals.cpp:
    // LocateFileAcrossAppDirs("soh.o2r")) and fail in a second with a readable
    // reason instead of burning the row's timeout. Deliberately a FAIL and not a
    // CTest SKIP: a staging regression must be loud, since the symptom it
    // otherwise produces is a silently masked subsystem.
    const std::string sohArchive = Ship::Context::LocateFileAcrossAppDirs("soh.o2r");
    if (!std::filesystem::exists(sohArchive)) {
        printf("[TEST] FAIL: no soh.o2r resolvable (tried '%s'). This row needs a mounted archive: with none, "
               "libultraship pauses the resource thread pool and OTRAudio_Init's synchronous load never "
               "returns. Build the port archives once ('cmake --build <dir> --target GenerateSohOtr "
               "Generate2ShipOtr'), which now also lands them in the build root where the ctest rows look "
               "(#560).\n",
               sohArchive.c_str());
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = Rando_HeadlessFullInitSeedTest("RSBSFULL1");
    printf("[TEST] %s: full-init seed generation rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// Hint-validity lock (#441). Gossip stones were reading "They say that catching
// Big Poes leads to No Item" while the spoiler for that same seed named a real
// item, so the fill was complete and only the hint-side resolution was wrong.
// This drives one generation and proves no hint resolves to the no-item
// sentinel. Needs a display (Fast3dWindow) like rando-gen, so `--test all`
// skips it.
TestResult Test_RandoHintValidity(void) {
    printf("[TEST] rando-hint-validity: every generated hint names a real item (#441)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = Rando_HeadlessHintValidityTest("RSBSHINT1");
    printf("[TEST] %s: hint validity rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    if (rc != 0) {
        return TEST_FAIL;
    }
    // #1162: seed-independent RED for the junk stones and the trial filter.
    rc = Rando_HeadlessHintValidityVariantsTest("RSBSHINT1");
    printf("[TEST] %s: hint validity under Useless / two trials rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    if (rc != 0) {
        return TEST_FAIL;
    }
    // #1435: seed-independent RED for Ganon's door when Link starts with its key.
    rc = Rando_HeadlessGanonDoorHintTest("RSBSHINT1");
    printf("[TEST] %s: Ganon's door hint with its key \"Start With\", without and under a Triforce Hunt rc=%d\n",
           rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// Hint-RELOAD lock (#441). The operator saw gossip stones read "catching Big
// Poes leads to No Item" while the spoiler named a real item. The hint's
// location survives a load (it is stored by name), but the item name is resolved
// at RUNTIME from the placement table, which is thrown away and rebuilt from the
// save on every load. This drives the real save -> context-reset -> reload cycle
// and proves item hints still name their real item afterward. Needs a display
// (Fast3dWindow) like rando-gen, so `--test all` skips it.
TestResult Test_RandoHintReload(void) {
    printf("[TEST] rando-hint-reload: item hints survive a save/reload cycle (#441)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = Rando_HeadlessHintReloadTest("RSBSHINT1");
    printf("[TEST] %s: hint reload rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// Cross-game arrival lock (#441). THE operator-visible defect: gossip stones read
// "catching Big Poes leads to No Item" after an OoT->MM->OoT switch. The switch
// into OoT cold-boots the title chain, whose Title_Destroy -> OoT_Sram_InitSram
// -> Save_Init wiped the Rando::Context placement table (ClearItemLocations),
// and the frozen save is restored afterwards without going through Save_LoadFile,
// so nothing re-ran LoadRandomizer to rehydrate it. Drives the real Save_Init
// with the arrival flag set (placements must survive) and without it (the clear
// must still fire). Needs a display like rando-gen, so `--test all` skips it.
TestResult Test_RandoHintCrossGame(void) {
    printf("[TEST] rando-hint-crossgame: item hints survive a cross-game OoT arrival (#441)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = Rando_HeadlessHintCrossGameTest("RSBSHINT1");
    printf("[TEST] %s: hint cross-game rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// The two games' frame-interpolation recorders (#965). Every name but
// Interpolate is extern "C"; this TU sees neither game's Mtx/MtxF, so the
// matrix arguments are opaque here. MM's carry the MM_ prefix
// (games/mm/include/mm_frame_interpolation_prefix.h). The probe is the seam in
// games/oot/soh/OTRGlobals.cpp next to the shared Graph_ProcessGfxCommands.
extern "C" {
void FrameInterpolation_StartRecord(void);
void FrameInterpolation_StopRecord(void);
void FrameInterpolation_RecordMatrixMtxFToMtx(void* src, void* dest);
void MM_FrameInterpolation_ShouldInterpolateFrame(bool shouldInterpolate);
void MM_FrameInterpolation_StartRecord(void);
void MM_FrameInterpolation_StopRecord(void);
void MM_FrameInterpolation_RecordMatrixMtxFToMtx(void* src, void* dest);
int OoT_Graph_ProbeInterpolatedFrame(float step, const void* mtx, float* out16);
}

// One recorded frame holding one matrix conversion: src filled with `value`,
// written to `dest`. Only dest's address matters (it keys the replacement).
static void FrameInterpLock_RecordFrame(bool mm, float value, void* dest) {
    float src[16];
    for (float& f : src) {
        f = value;
    }
    if (mm) {
        MM_FrameInterpolation_ShouldInterpolateFrame(true); // MM skips one frame after a camera cut
        MM_FrameInterpolation_StartRecord();
        MM_FrameInterpolation_RecordMatrixMtxFToMtx(src, dest);
        MM_FrameInterpolation_StopRecord();
    } else {
        FrameInterpolation_StartRecord();
        FrameInterpolation_RecordMatrixMtxFToMtx(src, dest);
        FrameInterpolation_StopRecord();
    }
}

// One processed frame of the shared processor, asking for `dest`'s replacement.
// expect < 0: no replacement; otherwise a replacement whose 16 floats all equal expect.
static bool FrameInterpLock_Expect(const char* leg, const void* dest, const char* destName, float expect) {
    float out[16] = {};
    int found = OoT_Graph_ProbeInterpolatedFrame(0.5f, dest, out);
    bool ok = expect < 0.0f ? found == 0 : found == 1;
    for (int i = 0; ok && found && i < 16; i++) {
        ok = out[i] == expect;
    }
    if (found) {
        printf("[TEST]   %s: %s replaced with %.2f (want %s) %s\n", leg, destName, out[0],
               expect < 0.0f ? "no replacement" : "that value", ok ? "ok" : "WRONG");
    } else {
        printf("[TEST]   %s: %s not replaced (want %s) %s\n", leg, destName,
               expect < 0.0f ? "no replacement" : "a replacement", ok ? "ok" : "WRONG");
    }
    return ok;
}

// #965 lock: the shared Graph_ProcessGfxCommands (games/oot/soh/OTRGlobals.cpp)
// runs every frame of BOTH games, and MM's draw code records into MM's own
// recorder. The processor must build its interpolated sub-frames from the
// ACTIVE game's recorder, or MM's sub-frames get OoT's (empty or stale)
// replacements and frame interpolation does nothing in MM. And the first frame
// after the active game changes must interpolate nothing: the arriving game's
// recorder still holds its last frame from before it was suspended. Records two
// frames into each recorder (OoT 0 -> 4, MM 0 -> 2, so the halfway step is 2.0
// from OoT's and 1.0 from MM's), then probes the processor's step with each game
// active. Needs a display: the recorders record only while
// OTRGlobals::GetInterpolationFPS() is above 20, which reads the window.
TestResult Test_CrossGameFrameInterpolation(void) {
    printf("[TEST] crossgame-frame-interpolation: the shared gfx processor interpolates with the active game's "
           "recorder (#965)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    // In memory only (never saved): the recorders record only above 20 fps.
    CVarSetInteger("gSettings.InterpolationFPS", 60);

    static unsigned char sOoTDest[64];
    static unsigned char sMMDest[64];
    FrameInterpLock_RecordFrame(false, 0.0f, sOoTDest);
    FrameInterpLock_RecordFrame(false, 4.0f, sOoTDest);
    FrameInterpLock_RecordFrame(true, 0.0f, sMMDest);
    FrameInterpLock_RecordFrame(true, 2.0f, sMMDest);

    GameId prevGame = Context_GetCurrentGame();
    bool ok = true;

    Context_SetCurrentGame(GAME_OOT);
    bool ootRecorded = FrameInterpLock_Expect("OoT active", sOoTDest, "OoT's matrix", 2.0f);
    if (!ootRecorded) {
        printf("[TEST]   precondition: OoT's recorder did not interpolate (did it record? "
               "GetInterpolationFPS() must be above 20)\n");
    }
    ok = ootRecorded && ok;
    ok = FrameInterpLock_Expect("OoT active", sMMDest, "MM's matrix", -1.0f) && ok;

    Context_SetCurrentGame(GAME_MM);
    ok = FrameInterpLock_Expect("first MM frame after the switch", sOoTDest, "OoT's matrix", -1.0f) && ok;
    ok = FrameInterpLock_Expect("MM active", sMMDest, "MM's matrix", 1.0f) && ok;
    ok = FrameInterpLock_Expect("MM active", sOoTDest, "OoT's matrix", -1.0f) && ok;

    Context_SetCurrentGame(GAME_OOT);
    ok = FrameInterpLock_Expect("first OoT frame after the switch", sOoTDest, "OoT's matrix", -1.0f) && ok;
    ok = FrameInterpLock_Expect("OoT active again", sOoTDest, "OoT's matrix", 2.0f) && ok;
    ok = FrameInterpLock_Expect("OoT active again", sMMDest, "MM's matrix", -1.0f) && ok;

    Context_SetCurrentGame(prevGame);
    CVarClear("gSettings.InterpolationFPS");

    printf("[TEST] %s: crossgame-frame-interpolation\n", ok ? "PASS" : "FAIL");
    return ok ? TEST_PASS : TEST_FAIL;
}

// W6-MODES-DIFF (#1236, #1240): SoH's Mirrored World row drives the key MM acts on
// (games/mm/2s2h/mm_mirrored_world_test.cpp). Needs the display-free shared
// bring-up for CVarSetInteger, like MMRegistrarCoverage. Returns 0 on pass.
extern "C" int MM_MirroredWorld_RunHeadless(void);
static TestResult Test_MMMirroredWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_MirroredWorld_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Arrival-rehydration lock (#482). More instances of the #441 class on the OoT
// side: the check tracker's `areasSpoiled`, the item tracker's typed
// `itemTrackerNotes` and the hint tracker's `readHints` (#1366) are blanked by
// SaveManager initFuncs that the arrival title-demo Save_InitFile(true)
// dispatches, but the frozen save is restored at Play_ConsumeStartupEntrance
// without re-running Save_LoadFile, so nothing rehydrates them -- they live
// OUTSIDE gSaveContext. All three are guarded with
// Combo_HasStartupEntranceForGame("oot"). This lock drives the real init
// functions with the arrival flag set (state must survive) and without it (the
// clear must still fire, proving the pass is non-vacuous). Pure (no display, no
// OTR, no game archive), so unlike the rando-hint locks it runs in the
// display-free suite and is NOT skipped by `--test all`.
TestResult Test_TrackerArrivalRehydration(void) {
    printf("[TEST] tracker-arrival-rehydration: check/item/hint tracker state survives a cross-game OoT arrival "
           "(#482)\n");
    int failures = 0;
    failures += RandoTest_CheckTrackerArrivalLock();
    failures += RandoTest_ItemTrackerArrivalLock();
    failures += RandoTest_HintTrackerArrivalLock();
    printf("[TEST] %s: tracker arrival rehydration failures=%d\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// #661 end-to-end lock: a real OoT fill with interior shuffle ALL plus the
// strongest pool-mixing settings must still leave the mask-shop crossing out of
// the generated entrance-override table, while OTHER interiors are shuffled.
// Needs the display bring-up like rando-gen (it runs a real generation), so
// `--test all` skips it. Assertions in games/oot/soh/oot_entrance_pin_test.cpp.
TestResult Test_RandoEntrancePin(void) {
    printf("[TEST] rando-entrance-pin: generated seeds never shuffle the Happy Mask Shop crossing (#661)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = RandoTest_EntrancePinGenerated();
    printf("[TEST] %s: entrance-pin generation rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1736 (SoH 31c0d8554, upstream PR 7275): real OoT generations with fill.cpp's
// paring probe armed; the pared playthrough must beat each seed by itself. Same
// bring-up as the row above, and skipped by `--test all` for the same reason.
// Assertions in games/oot/soh/oot_upstream_generation_1736_test.cpp.
TestResult Test_OoTPlaythroughParing(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = OoT_PlaythroughParingTest_Run();
    printf("[TEST] %s: playthrough paring rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #800 pass 1, MM side: a REAL paired creation with both shop shuffles on puts at
// least one OoT item in an MM shop slot on a fixed seed. The OoT generation and
// MM's creation-time half are the ones the determinism rows run, with OoT's
// shopsanity (4 slots per shop) and MM's Shuffle Shops set by this dispatch, so
// the profile travels with the lock. Before #800 MM's host rule refused every
// shop slot, so the MM-hosted crossings could only ever land in chests. Prints
// both directions' crossing counts; the OoT-shop half is #800's OoT-side change.
// #800 pass 2 turns MM's "Shuffle Tingle Maps" on too and requires a crossing in
// one of Tingle's map slots as well.
// #863: each shop or Tingle host is also read back through MM's real spoiler
// writer, which must list it with the slot's price, as it lists a native item.
extern "C" int MM_Rando_Foreign_TestCheckShopClass(uint16_t randoCheckId, int* outIsShop, int* outIsTingleShop);
// #863: the same crossings, read back through MM's real spoiler writer.
extern "C" int MM_Rando_Foreign_TestSpoilerEntry(uint16_t randoCheckId, int* outHasPrice, int* outSpoilerPrice,
                                                 int* outSlotPrice, int* outNamesForeign);

TestResult Test_RandoShopCrossingsMM(void) {
    printf("[TEST] rando-shop-crossings-mm: a paired creation with both shop shuffles on crosses an OoT item into an "
           "MM shop slot (#800)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    static const char* const kShopCvars[] = { "gRandoSettings.Shopsanity", "gRandoSettings.ShopsanityCount",
                                              "gRando.Options.RO_SHUFFLE_SHOPS",
                                              "gRando.Options.RO_SHUFFLE_TINGLE_SHOPS" };
    CVarSetInteger(kShopCvars[0], 1); // "Specific Count"
    CVarSetInteger(kShopCvars[1], 4);
    CVarSetInteger(kShopCvars[2], 1);
    CVarSetInteger(kShopCvars[3], 1); // #800 pass 2: Tingle's map slots host crossings too
    // RSBS_SHOP_CROSSING_SEED overrides the pinned seed, for re-pinning by scan.
    const char* seedEnv = std::getenv("RSBS_SHOP_CROSSING_SEED");
    const char* seed = (seedEnv != nullptr && seedEnv[0] != '\0') ? seedEnv : "RSBSSHOPS2";
    // Beside the build directory's other collected digests even when the row runs in
    // its private home (#1692): CI uploads this file from there by name.
    const std::string digestPathStr = TestHome_RowOutputPath("rsbs_shop_crossings_digest.txt");
    const char* digestPath = digestPathStr.c_str();
    std::remove(digestPath);
    const int ootRc = Rando_HeadlessSeedDeterminismDigest(seed, digestPath);
    const int mmRc = ootRc == 0 ? MM_Rando_HeadlessForeignDigest(digestPath) : -1;
    for (const char* cvar : kShopCvars) {
        CVarClear(cvar);
    }
    if (ootRc != 0 || mmRc != 0) {
        printf("[TEST] FAIL: the paired creation for seed %s failed (OoT rc=%d, MM rc=%d)\n", seed, ootRc, mmRc);
        return TEST_FAIL;
    }

    const int mmHosted = Combo_Crossings_Count(GAME_MM);
    int mmShopHosted = 0;
    int mmTingleHosted = 0;
    int spoilerFailures = 0;
    for (int i = 0; i < mmHosted; i++) {
        ComboCrossing row;
        int isShop = 0;
        int isTingle = 0;
        if (Combo_Crossings_At(GAME_MM, i, &row) &&
            MM_Rando_Foreign_TestCheckShopClass(row.hostCheck, &isShop, &isTingle)) {
            if (isShop) {
                mmShopHosted++;
                printf("[TEST]   MM shop slot %u hosts OoT item %u\n", (unsigned)row.hostCheck, (unsigned)row.item.id);
            } else if (isTingle) {
                mmTingleHosted++;
                printf("[TEST]   MM Tingle map slot %u hosts OoT item %u\n", (unsigned)row.hostCheck,
                       (unsigned)row.item.id);
            }
            // #863: the MM spoiler lists a shop or Tingle host with the slot's
            // price, as it does a native item on the same shelf, and still
            // names the OoT item it hosts.
            if (isShop || isTingle) {
                int hasPrice = 0;
                int spoilerPrice = -1;
                int slotPrice = -1;
                int namesForeign = 0;
                if (!MM_Rando_Foreign_TestSpoilerEntry(row.hostCheck, &hasPrice, &spoilerPrice, &slotPrice,
                                                       &namesForeign)) {
                    printf("[TEST] FAIL: the MM spoiler does not list host check %u\n", (unsigned)row.hostCheck);
                    spoilerFailures++;
                } else if (!hasPrice || spoilerPrice != slotPrice || !namesForeign) {
                    printf("[TEST] FAIL: the MM spoiler entry for host check %u: price %s (spoiler %d, slot %d), "
                           "names the OoT item: %s\n",
                           (unsigned)row.hostCheck, hasPrice ? "present" : "MISSING", spoilerPrice, slotPrice,
                           namesForeign ? "yes" : "NO");
                    spoilerFailures++;
                } else {
                    printf("[TEST]     spoiler lists host check %u with price %d (slot price %d)\n",
                           (unsigned)row.hostCheck, spoilerPrice, slotPrice);
                }
            }
        }
    }
    printf("[TEST] rando-shop-crossings-mm: seed %s: %d crossings hosted in OoT, %d in MM, %d of them in MM shop "
           "slots, %d in Tingle map slots\n",
           seed, Combo_Crossings_Count(GAME_OOT), mmHosted, mmShopHosted, mmTingleHosted);
    if (mmShopHosted < 1) {
        printf("[TEST] FAIL: no OoT item crossed into an MM shop slot\n");
        return TEST_FAIL;
    }
    if (mmTingleHosted < 1) {
        printf("[TEST] FAIL: no OoT item crossed into a Tingle map slot\n");
        return TEST_FAIL;
    }
    if (spoilerFailures > 0) {
        printf("[TEST] FAIL: %d shop/Tingle host(s) listed in the MM spoiler without the slot's price (#863)\n",
               spoilerFailures);
        return TEST_FAIL;
    }
    printf("[TEST] PASS: an OoT item crossed into an MM shop slot and into a Tingle map slot, and the MM spoiler "
           "lists each with its price\n");
    return TEST_PASS;
}

// ab678038a (upstream PR 7441, #1917) and #1949: one-off items are not "already
// had" for a foreign slot value, and the pickup toast names every item in every
// language. Same bring-up as rando-triforce-hunt-win (one headless generation).
// Assertions in games/oot/soh/oot_one_off_obtainability_test.cpp.
extern "C" int OoT_OneOffObtainability_RunGenerated(void);
TestResult Test_RandoOneOffObtainability(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char oooArg0[] = "redship";
    static char* oooArgv[] = { oooArg0, nullptr };
    InitOTRForMMFirstBoot(1, oooArgv);
    return OoT_OneOffObtainability_RunGenerated() == 0 ? TEST_PASS : TEST_FAIL;
}

// #951: THE STATIC HINTS' TEXT IS A FUNCTION OF THE SEED, NOT OF THE STL. A real paired
// creation with every on/off static hint on, then every static hint's English text
// against a pinned digest. CreateStaticHints used to walk staticHintInfoMap, an
// unordered_map whose order differs between MSVC's STL and libstdc++, and a static
// hint that names a location spanning several areas draws one of them from the fill's
// stream, so the same seed could read different text on Windows and Linux; it now
// builds them in RandomizerHint order, and both CI legs check this one pin. It means
// something only while at least two static hints draw, so that is asserted first.
// RSBS_STATIC_HINT_ORDER=1 (reverse) or 2 (the map's own order) drives the test seam
// and RSBS_STATIC_HINT_NO_FIXTURE skips the fixture below, for RED evidence; no CTest
// row sets either.
extern "C" void Rando_TestSetStaticHintOrder(int mode);
extern "C" int Rando_TestStaticHintsThatDrew(void);
extern "C" uint32_t Rando_TestStaticHintTexts(int* outCount);
extern "C" void OoT_HintArea_TestAreaRange(int* outFirst, int* outLast);
extern "C" int OoT_HintArea_TestSetArea(uint16_t rc, int ra);
// Re-pinned by #1367 R5 (generator 4, was 0x54BF77F4): the default paired world is
// an All Locations world now, and the static hints name where its items landed.
// Re-pinned again by the OoTMM-defaults re-pin (#1428, #1425, #1427; still generator
// 4, was 0x2387DBDD): the shipped goal gates and OoT shuffles move OoT's settings
// string, so every static hint names a moved placement; the count stays 17.
// Re-pinned again by the D wave 2 re-pin (#1434, #1435, #1439, #1443, #979; still
// generator 4, was 0x759F783D): Ganon's door names Link's pocket for the Start With
// key (#1435), and Time Travel Requires Master Sword and MM's hint defaults move the
// placements every static hint names; the count stays 17.
// Re-pinned again by the OoT logic P3 backports (#1396, #1397; still generator 4,
// was 0xAC30C06B): the OoT logic changes move the default world's placements named
// by the static hints; the count stays 17.
// Re-pinned again by the MM logic P3 backports (#1398; generator 5, was 0x2DC34889):
// the MM logic changes (the Fisherman's heart piece behind the Hookshot, the
// postbox's region, the region order) move the default world's placements named by
// the static hints; the count stays 17.
// Re-pinned again by the pedestal child check (#1484; generator 5, was 0x1F6A69EB):
// with Shuffle Master Sword on the pedestal is reachable as a child, which moves the
// default world's placements named by the static hints; the count stays 17.
// Re-pinned again by the one songs setting (#1542 D2; generator 5, was 0xD5F895FF):
// Majora's Mask's Shuffle Songs follows Ocarina of Time's, so in the default world
// its songs stay on its own song locations, which moves the placements named by the
// static hints; the count stays 17.
// Re-pinned again by the shared song-location pool (#1542 D1, D5; generator 5, was
// 0x362833B2): under Song Locations the songs of both games share the song checks of
// both, Ocarina of Time's songs are placed by the single bag, and the song check left
// over holds junk, which moves the placements named by the static hints; the count
// stays 17.
// Re-pinned again by the starting-items backport (packet #1404, PR #1555; generator
// 5, was 0xEF3042B8): the backport changes the text of Ocarina of Time's settings
// fold, so settingsHash moves in every golden and each pinned seed is a different
// world (docs/determinism-goldens.md has the fields); the count stays 17.
// Re-pinned again by the Moon Crash default (#1671, PR #1673; generator 6, was
// 0x8F5935FF): Majora's Mask's Moon Crash Behavior defaults to New Cycle, which
// every default world folds into its identity, so each pinned seed is a different
// world (docs/determinism-goldens.md has the fields); the count stays 17.
// Re-pinned again by the text fixes of #1746 (PR #1764; generator 6, was
// 0x8F5E9C45): Ship of Harkinian f35f134c9's grammar fixes change the English
// text of six static hints (Big Poes, the chickens, Malon, horseback archery,
// the loach, Biggoron). No placement moves through them; the count stays 17.
// Re-pinned again by the bomb sharing rows (#1702 C6, PR #1890; generator 8, was
// 0x63EB5596): Shared Bomb Bags and Shared Bombchu ship off, so a new default
// paired world freezes the two split rules, folds them into its identity and
// keeps each game's Bomb Bags in its own pool; each pinned seed is a different
// world (docs/determinism-goldens.md has the fields); the count stays 17.
// Re-pinned again by the upstream generation fixes of #1749 and #1746 (PR #1954;
// generator 8, was 0x2E5688A6): an Ice Trap Percent of 0 no longer draws a roll
// per junk slot, so the same pinned seed is a different world with the same
// identity (docs/determinism-goldens.md has the fields); the count stays 17.
// Re-pinned again by the world pickups (#1600 step 7, PR #1998; generator 8, was
// 0xB456D406): pots, grass, crates and the other pickups found in the world can hold
// an item of the other game, so each pinned seed is a different world with the same
// identity (docs/determinism-goldens.md has the fields); the count stays 17. With the
// opening switched off the same build reads 0xB456D406 again.
static const uint32_t kStaticHintTextDigest = 0x3EA8F5F5u;
static const int kStaticHintCount = 17;
static const char* const kStaticHintSeed = "RSBSUNIFIED1";

TestResult Test_RandoStaticHintOrder(void) {
    printf("[TEST] rando-static-hint-order: static hints read the same text for the same seed on every STL (#951)\n");
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    const char* orderEnv = std::getenv("RSBS_STATIC_HINT_ORDER");
    Rando_TestSetStaticHintOrder(orderEnv != nullptr ? atoi(orderEnv) : 0);
    // Every static hint whose option is a plain on/off. "MaskShopHint" stays in the
    // profile, but a paired world generates it off (#973: its sign is inside the
    // Happy Mask Shop), so it is not among the counted hints.
    static const char* const kProfile[] = {
        "SariaHint",    "MidoHint",     "FrogsHint",       "OoTHint",  "BiggoronHint",
        "BigPoesHint",  "ChickensHint", "MalonHint",       "HBAHint",  "LoachHint",
        "MaskShopHint", "DampeHint",    "FishingPoleHint", "GregHint", "BossKeyHint",
    };
    std::vector<std::string> cvars;
    for (const char* name : kProfile) {
        cvars.push_back(std::string("gRandoSettings.") + name);
        CVarSetInteger(cvars.back().c_str(), 1);
    }
    // Beside the build directory's other collected digests even when the row runs in
    // its private home (#1692): CI uploads this file from there by name.
    const std::string digestPathStr = TestHome_RowOutputPath("rsbs_static_hint_order_digest.txt");
    const char* digestPath = digestPathStr.c_str();
    std::remove(digestPath);
    // RSBS_STATIC_HINT_SEED overrides the pinned seed, for re-pinning by scan.
    const char* seedEnv = std::getenv("RSBS_STATIC_HINT_SEED");
    const char* seed = (seedEnv != nullptr && seedEnv[0] != '\0') ? seedEnv : kStaticHintSeed;
    const int ootRc = Rando_HeadlessSeedDeterminismDigest(seed, digestPath);
    // THE FIXTURE. A static hint draws only when the location it names spans more
    // than one area, and in a generated world almost none do (4 of OoT's locations
    // under the shipped profile, 14 with interior and overworld entrances shuffled;
    // no static hint drew on any of 18 seeds scanned). So between OoT's general pass
    // and the creation tail that builds the hints, every location is given two more
    // areas, as a placement on a multi-area location would: every static hint that
    // names a location then draws, and the order they are built in shows in the text.
    int widened = 0;
    if (ootRc == 0 && std::getenv("RSBS_STATIC_HINT_NO_FIXTURE") == nullptr) {
        int firstArea = 0;
        int lastArea = 0;
        OoT_HintArea_TestAreaRange(&firstArea, &lastArea);
        for (uint16_t rc = 1; OoT_HintArea_TestSetArea(rc, firstArea) == 0; rc++) {
            OoT_HintArea_TestSetArea(rc, firstArea + 1);
            widened++;
        }
    }
    const int mmRc = ootRc == 0 ? MM_Rando_HeadlessForeignDigest(digestPath) : -1;
    for (const std::string& cvar : cvars) {
        CVarClear(cvar.c_str());
    }
    Rando_TestSetStaticHintOrder(0);
    if (ootRc != 0 || mmRc != 0) {
        printf("[TEST] FAIL: the paired creation failed (OoT rc=%d, MM rc=%d)\n", ootRc, mmRc);
        return TEST_FAIL;
    }
    const int drew = Rando_TestStaticHintsThatDrew();
    int count = 0;
    const uint32_t digest = Rando_TestStaticHintTexts(&count);
    printf("[TEST] rando-static-hint-order: seed %s: %d locations widened, %d static hints enabled, %d drew from the "
           "fill's stream, text %08X (pinned %d / %08X)\n",
           seed, widened, count, drew, (unsigned)digest, kStaticHintCount, (unsigned)kStaticHintTextDigest);
    if (drew < 2) {
        printf("[TEST] FAIL: only %d static hint(s) drew from the fill's stream, so the order they are built in "
               "cannot show and this lock is vacuous\n",
               drew);
        return TEST_FAIL;
    }
    if (count != kStaticHintCount || digest != kStaticHintTextDigest) {
        printf("[TEST] FAIL: the static hints' text moved: %d hints / %08X, pinned %d / %08X\n", count,
               (unsigned)digest, kStaticHintCount, (unsigned)kStaticHintTextDigest);
        return TEST_FAIL;
    }
    printf("[TEST] PASS: the static hints read the pinned text\n");
    return TEST_PASS;
}

// #951: THE PROJECT HASH FOLDS BYTES UNSIGNED. SohUtils::Hash and Ship_Hash (FNV-1a 32)
// used to fold (uint32_t)str[pos], which sign-extends a byte >= 0x80 where char is
// signed (x86) and not where it is unsigned (ARM), so a seed typed with a non-ASCII
// character made a different world on each. Both now fold through uint8_t. These
// vectors are the unsigned fold; on a signed-char target the old code reads "\x80" as
// 04F3B29F and the UTF-8 seed as D07CCF05, so reverting either cast turns this red on
// both CI legs. "a" pins that ASCII did not move. (Both are declared at file scope,
// above the anonymous namespace.)
TestResult Test_HashBytesUnsigned(void) {
    struct HashVector {
        const char* label;
        const char* bytes;
        uint32_t want;
    };
    static const HashVector kVectors[] = {
        { "\"a\"", "a", 0xE40C292Cu },
        { "\"\\x80\"", "\x80", 0x850B939Fu },
        { "\"RSBS\\xC3\\xA9\" (a UTF-8 seed)", "RSBS\xC3\xA9", 0x2BBFE705u },
    };
    int failures = 0;
    for (const HashVector& v : kVectors) {
        const uint32_t oot = SohUtils::Hash(v.bytes);
        const uint32_t mm = Ship_Hash(v.bytes);
        printf("[TEST] hash-bytes-unsigned: %s: SohUtils::Hash %08X, Ship_Hash %08X, pinned %08X\n", v.label,
               (unsigned)oot, (unsigned)mm, (unsigned)v.want);
        if (oot != v.want || mm != v.want) {
            printf("[TEST] FAIL: %s hashes %08X (OoT) / %08X (MM), not the unsigned fold %08X\n", v.label,
                   (unsigned)oot, (unsigned)mm, (unsigned)v.want);
            failures++;
        }
    }
    if (failures > 0) {
        return TEST_FAIL;
    }
    printf("[TEST] PASS: both games' hashes fold every byte unsigned\n");
    return TEST_PASS;
}

// CLEAN SAVE BREAK, PART 2: THE PLACEMENT HASHES FOLD ONLY PLACED ROWS. The golden
// digests' placementHash and ootFinalPlacementHash (OoT_FoldPlacedRows, 3drando/
// menu.cpp) and mmPlacementHash (FoldShuffledMMRows, mm_rando_gen_test.cpp) used to
// fold every check id, so a backport that only added checks behind an option that
// is off moved every pinned world. Each game's real fold runs here over a synthetic
// table: an unplaced row (OoT RG_NONE; MM unshuffled, holding a vanilla item as
// GeneratePools leaves one) must not move the hash, and a changed, moved, added or
// removed placed row must. The exact text is checked against an independent FNV-1a
// of the expected blob, so the format ("<id>:<item>;" in ascending id order) is
// pinned without a magic number and folds the same on every platform.
static uint32_t PlacementFoldFnv1a(const std::string& text) {
    uint32_t h = 0x811C9DC5u;
    for (unsigned char c : text) {
        h ^= (uint32_t)c;
        h *= 0x01000193u;
    }
    return h;
}

extern "C" uint32_t OoT_Rando_TestPlacementFold(const int* items, int count, size_t* outPlaced);
extern "C" uint32_t MM_Rando_TestPlacementFold(const int* checkIds, const int* items, const unsigned char* shuffled,
                                               int count);

TestResult Test_PlacementHashPlacedRows(void) {
    int failures = 0;
    auto expect = [&failures](const char* what, bool ok) {
        printf("[TEST] placement-hash-placed-rows: %s: %s\n", what, ok ? "ok" : "FAIL");
        if (!ok) {
            failures++;
        }
    };

    // ---- OoT: rows 0..7, three placed (RG_NONE is 0). ----
    {
        int base[8] = { 0, 12, 0, 34, 0, 0, 56, 0 };
        size_t placed = 0;
        const uint32_t h0 = OoT_Rando_TestPlacementFold(base, 8, &placed);
        expect("OoT folds exactly \"1:12;3:34;6:56;\"", h0 == PlacementFoldFnv1a("1:12;3:34;6:56;"));
        expect("OoT counts the three placed rows", placed == 3);

        // More RG_NONE rows appended (a backport's new checks with their option off).
        int grown[12] = { 0, 12, 0, 34, 0, 0, 56, 0, 0, 0, 0, 0 };
        expect("OoT: appended RG_NONE rows leave the hash", OoT_Rando_TestPlacementFold(grown, 12, nullptr) == h0);

        int changed[8] = { 0, 12, 0, 35, 0, 0, 56, 0 };
        expect("OoT: a placed row's item moves the hash", OoT_Rando_TestPlacementFold(changed, 8, nullptr) != h0);

        int swapped[8] = { 0, 34, 0, 12, 0, 0, 56, 0 };
        expect("OoT: two placed rows trading items move the hash",
               OoT_Rando_TestPlacementFold(swapped, 8, nullptr) != h0);

        int moved[8] = { 0, 12, 34, 0, 0, 0, 56, 0 };
        expect("OoT: a placed item moving host moves the hash", OoT_Rando_TestPlacementFold(moved, 8, nullptr) != h0);

        int added[8] = { 0, 12, 0, 34, 0, 0, 56, 78 };
        expect("OoT: a newly placed row moves the hash", OoT_Rando_TestPlacementFold(added, 8, &placed) != h0);
        expect("OoT counts the added row", placed == 4);

        int removed[8] = { 0, 12, 0, 0, 0, 0, 56, 0 };
        expect("OoT: a placed row emptied moves the hash", OoT_Rando_TestPlacementFold(removed, 8, nullptr) != h0);
    }

    // ---- MM: checks 1..6 (real RandoCheckIds; 0 is RC_UNKNOWN). ----
    {
        // Shuffled 1, 3, 5 (5 holds item 0: a shuffled row is folded whatever it
        // holds); 2 and 4 unshuffled holding their "vanilla" items.
        const int ids[5] = { 1, 2, 3, 4, 5 };
        const int items[5] = { 21, 99, 43, 77, 0 };
        const unsigned char shuf[5] = { 1, 0, 1, 0, 1 };
        const uint32_t h0 = MM_Rando_TestPlacementFold(ids, items, shuf, 5);
        expect("MM folds exactly \"1:21;3:43;5:0;\"", h0 == PlacementFoldFnv1a("1:21;3:43;5:0;"));

        const int idsGrown[6] = { 1, 2, 3, 4, 5, 6 };
        const int itemsGrown[6] = { 21, 99, 43, 77, 0, 88 };
        const unsigned char shufGrown[6] = { 1, 0, 1, 0, 1, 0 };
        expect("MM: an added unshuffled row holding its vanilla item leaves the hash",
               MM_Rando_TestPlacementFold(idsGrown, itemsGrown, shufGrown, 6) == h0);

        const int itemsVanilla[5] = { 21, 98, 43, 76, 0 };
        expect("MM: an unshuffled row's item leaves the hash",
               MM_Rando_TestPlacementFold(ids, itemsVanilla, shuf, 5) == h0);

        const int itemsChanged[5] = { 21, 99, 44, 77, 0 };
        expect("MM: a shuffled row's item moves the hash",
               MM_Rando_TestPlacementFold(ids, itemsChanged, shuf, 5) != h0);

        const int itemsSwapped[5] = { 43, 99, 21, 77, 0 };
        expect("MM: two shuffled rows trading items move the hash",
               MM_Rando_TestPlacementFold(ids, itemsSwapped, shuf, 5) != h0);

        const unsigned char shufOn[5] = { 1, 1, 1, 0, 1 };
        expect("MM: a row becoming shuffled moves the hash", MM_Rando_TestPlacementFold(ids, items, shufOn, 5) != h0);

        const unsigned char shufOff[5] = { 1, 0, 1, 0, 0 };
        expect("MM: a shuffled row becoming unshuffled moves the hash",
               MM_Rando_TestPlacementFold(ids, items, shufOff, 5) != h0);
    }

    if (failures > 0) {
        printf("[TEST] FAIL: %d placement-fold assertion(s) failed\n", failures);
        return TEST_FAIL;
    }
    printf("[TEST] PASS: both placement hashes fold exactly their placed rows\n");
    return TEST_PASS;
}

// #710: WHERE A DIGEST DISPATCH WRITES, AND SAYING SO WHEN IT WRITES NOWHERE.
//
// The digest dispatches below read their output path from the environment and
// print the digest to stdout when it is unset. Only the CTest rows set it
// (CMake/CheckSeedDeterminism.cmake, CheckPairedAttemptDeterminism.cmake,
// CheckGoldenDigest.cmake), so a hand-run `redship --test rando-determinism`
// writes no file, and the seed-determinism-run1.txt on disk is still whatever
// the last ctest run wrote: a plausible file with a plausible mtime. Comparing a
// main binary's "artifact" against a branch's then compares one stale file to
// itself and reports no difference, which reads as a pass (PR #703's first
// revision made two wrong sensitivity claims that way). Every digest dispatch
// resolves its path HERE, and a run that writes no file says so, loudly, at the
// start and again at the end, naming the variable and the rows that do write.
// The DigestOutHandRun row checks that every dispatch below goes through this
// resolver (no raw getenv of a *_DIGEST_OUT variable survives anywhere) and
// HandRunDigestHonesty drives the real dispatches with the variable unset/set.
struct DigestOutDispatch {
    const char* dispatch; // the --test name
    const char* envVar;   // the variable its CTest rows set
    const char* rows;     // the CTest rows that DO write a file (a -R regex body)
    const char* files;    // what those rows write, which this run does NOT refresh
};

static const DigestOutDispatch kDigestOutDispatches[] = {
    { "rando-determinism", "RSBS_SEED_DIGEST_OUT", "SeedDeterminism|GoldenSeedDigestDefault|GoldenSeedDigestProfileV1",
      "seed-determinism-run1.txt, golden-*-actual.txt" },
    { "rando-armed-caps-digest", "RSBS_SEED_DIGEST_OUT", "GoldenSeedDigestArmedCaps",
      "golden-seed-digest-armed-caps-actual.txt" },
    { "mm-paired-attempt", "RSBS_ATTEMPT_DIGEST_OUT", "MMPairedAttemptDeterminism|GoldenPairedAttemptDigest",
      "paired-attempt-run1.txt, golden-paired-attempt-digest-actual.txt" },
    { "rando-player-path-digest", "RSBS_SEED_DIGEST_OUT", "GoldenSeedDigestPlayerPath",
      "golden-seed-digest-default-player-path-actual.txt" },
    { "seed-package-golden-create", "RSBS_SEED_DIGEST_OUT", "GoldenSeedDigestPackagePath",
      "golden-seed-digest-default-package-path-actual.txt" },
};

static const DigestOutDispatch* DigestOut_Find(const char* dispatch) {
    for (const DigestOutDispatch& d : kDigestOutDispatches) {
        if (strcmp(d.dispatch, dispatch) == 0) {
            return &d;
        }
    }
    return nullptr;
}

// The one-line notice. Its first words are the contract the rows grep for.
static std::string DigestOut_Notice(const DigestOutDispatch& d) {
    std::string s = "[digest-out] NOTICE: ";
    s += d.envVar;
    s += " is unset, so '--test ";
    s += d.dispatch;
    s += "' prints its digest to STDOUT and writes NO digest file; any ";
    s += d.files;
    s += " on disk is from an EARLIER run, not this one. For a file: set ";
    s += d.envVar;
    s += "=<path>, or run ctest -R \"^(";
    s += d.rows;
    s += ")$\" (docs/determinism-goldens.md)\n";
    return s;
}

// The resolved output path, or nullptr (digest to stdout) after printing the
// notice. Empty counts as unset: every digest writer treats "" as stdout.
static const char* DigestOut_Resolve(const char* dispatch, bool* outNoticed) {
    const DigestOutDispatch* d = DigestOut_Find(dispatch);
    if (outNoticed != nullptr) {
        *outNoticed = false;
    }
    if (d == nullptr) {
        printf("[digest-out] FAIL: '%s' is not in kDigestOutDispatches; its output path cannot be resolved\n",
               dispatch);
        return nullptr;
    }
    const char* path = std::getenv(d->envVar);
    if (path != nullptr && path[0] != '\0') {
        return path;
    }
    fputs(DigestOut_Notice(*d).c_str(), stdout);
    fflush(stdout);
    if (outNoticed != nullptr) {
        *outNoticed = true;
    }
    return nullptr;
}

// Repeats the notice when the dispatch returns, so it is also the last thing a
// hand-runner sees after thousands of lines of generation log.
struct DigestOutHandRunReminder {
    const char* dispatch;
    bool noticed;
    ~DigestOutHandRunReminder() {
        const DigestOutDispatch* d = DigestOut_Find(dispatch);
        if (noticed && d != nullptr) {
            fputs(DigestOut_Notice(*d).c_str(), stdout);
            fflush(stdout);
        }
    }
};

static void DigestOut_SetEnv(const char* name, const char* value) {
#ifdef _WIN32
    _putenv_s(name, value != nullptr ? value : ""); // "" removes it on Windows
#else
    if (value != nullptr) {
        setenv(name, value, 1); // "" stays set-but-empty, which must still count as unset
    } else {
        unsetenv(name);
    }
#endif
}

static std::string DigestOut_ReadSource(const char* rel) {
#ifdef RSBS_SOURCE_DIR
    FILE* f = fopen((std::string(RSBS_SOURCE_DIR) + "/" + rel).c_str(), "rb");
    if (f == nullptr) {
        return std::string();
    }
    std::string s;
    char buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        s.append(buf, n);
    }
    fclose(f);
    return s;
#else
    (void)rel;
    return std::string();
#endif
}

extern const TestDescriptor gTests[];

// #710 lock, display-free half (the real dispatches need a window, so they are
// driven by the HandRunDigestHonesty rando row instead):
//   H1 every kDigestOutDispatches entry is a live gTests dispatch;
//   H2 with the variable unset (and set to ""), the resolver returns nullptr and
//      emits the notice, whose text names the variable, the dispatch, "NO digest
//      file", the rows that write one and the doc;
//   H3 with the variable set, it returns that exact path and emits nothing;
//   H4 from source: no raw getenv of a *_DIGEST_OUT variable survives in the
//      runner or the two bridge TUs, and each table dispatch resolves through
//      DigestOut_Resolve by name.
TestResult Test_DigestOutHandRun(void) {
    printf("[TEST] digest-out-hand-run: a digest dispatch run without its output variable says it wrote no file "
           "(#710)\n");
    int failures = 0;
#define DOH_ASSERT(cond, ...)        \
    do {                             \
        if (!(cond)) {               \
            printf("[TEST] FAIL: "); \
            printf(__VA_ARGS__);     \
            printf("\n");            \
            failures++;              \
        }                            \
    } while (0)

    for (const DigestOutDispatch& d : kDigestOutDispatches) {
        bool live = false;
        for (int i = 0; gTests[i].name != nullptr; i++) {
            if (strcmp(gTests[i].name, d.dispatch) == 0) {
                live = true;
            }
        }
        DOH_ASSERT(live, "H1: '%s' is in kDigestOutDispatches but not in gTests", d.dispatch);

        const char* saved = std::getenv(d.envVar);
        const std::string savedCopy = saved != nullptr ? saved : "";
        const bool hadSaved = saved != nullptr;

        const char* unsetValues[] = { nullptr, "" };
        for (const char* v : unsetValues) {
            DigestOut_SetEnv(d.envVar, v);
            bool noticed = false;
            const char* path = DigestOut_Resolve(d.dispatch, &noticed);
            DOH_ASSERT(path == nullptr, "H2: %s %s but the resolver returned '%s'", d.envVar,
                       v == nullptr ? "unset" : "empty", path != nullptr ? path : "");
            DOH_ASSERT(noticed, "H2: %s %s and '%s' printed no notice", d.envVar, v == nullptr ? "unset" : "empty",
                       d.dispatch);
        }
        const std::string notice = DigestOut_Notice(d);
        const std::string wantPrefix = std::string("[digest-out] NOTICE: ") + d.envVar + " is unset";
        DOH_ASSERT(notice.rfind(wantPrefix, 0) == 0, "H2: the notice for '%s' does not start '%s'", d.dispatch,
                   wantPrefix.c_str());
        DOH_ASSERT(notice.find(std::string("--test ") + d.dispatch) != std::string::npos,
                   "H2: the notice does not name the dispatch '%s'", d.dispatch);
        DOH_ASSERT(notice.find("NO digest file") != std::string::npos,
                   "H2: the notice for '%s' does not say NO "
                   "digest file was written",
                   d.dispatch);
        DOH_ASSERT(notice.find(d.rows) != std::string::npos, "H2: the notice for '%s' does not name the rows %s",
                   d.dispatch, d.rows);
        DOH_ASSERT(notice.find("docs/determinism-goldens.md") != std::string::npos,
                   "H2: the notice for '%s' does not point at the doc", d.dispatch);
        size_t newlines = 0;
        for (char c : notice) {
            newlines += c == '\n' ? 1u : 0u;
        }
        DOH_ASSERT(newlines == 1 && notice.back() == '\n', "H2: the notice for '%s' is not exactly one line",
                   d.dispatch);

        const char* kPath = "rsbs-digest-out-probe/never-written.txt";
        DigestOut_SetEnv(d.envVar, kPath);
        bool noticed = true;
        const char* path = DigestOut_Resolve(d.dispatch, &noticed);
        DOH_ASSERT(path != nullptr && strcmp(path, kPath) == 0, "H3: %s=%s but the resolver returned '%s'", d.envVar,
                   kPath, path != nullptr ? path : "(null)");
        DOH_ASSERT(!noticed, "H3: %s is set and '%s' still printed the notice", d.envVar, d.dispatch);

        DigestOut_SetEnv(d.envVar, hadSaved ? savedCopy.c_str() : nullptr);
    }

#ifndef RSBS_SOURCE_DIR
    DOH_ASSERT(false, "H4: RSBS_SOURCE_DIR is undefined: the dispatch sources cannot be checked");
#else
    static const char* const kSources[] = {
        "src/common/test_runner.cpp",
        "games/oot/soh/Enhancements/randomizer/3drando/menu.cpp",
        "games/mm/2s2h/mm_rando_gen_test.cpp",
    };
    std::string runner;
    for (const char* rel : kSources) {
        const std::string src = DigestOut_ReadSource(rel);
        DOH_ASSERT(!src.empty(), "H4: could not read %s", rel);
        if (strcmp(rel, "src/common/test_runner.cpp") == 0) {
            runner = src;
        }
        // A raw read is `getenv(` followed by a quoted *_DIGEST_OUT literal.
        size_t at = 0;
        while ((at = src.find("getenv(", at)) != std::string::npos) {
            const size_t close = src.find(')', at);
            const std::string call = src.substr(at, close == std::string::npos ? 64 : close - at + 1);
            const bool raw =
                call.find("\"RSBS_") != std::string::npos && call.find("DIGEST_OUT\"") != std::string::npos;
            DOH_ASSERT(!raw,
                       "H4: %s reads %s directly; resolve it through DigestOut_Resolve so a hand-run says it "
                       "wrote no file",
                       rel, call.c_str());
            at += 7;
        }
    }
    for (const DigestOutDispatch& d : kDigestOutDispatches) {
        const std::string call = std::string("DigestOut_Resolve(\"") + d.dispatch + "\"";
        DOH_ASSERT(runner.find(call) != std::string::npos, "H4: no %s...) call in test_runner.cpp", call.c_str());
    }
#endif
#undef DOH_ASSERT
    printf("[TEST] %s: digest-out resolver, %d dispatch(es), %d failure(s)\n", failures == 0 ? "PASS" : "FAIL",
           (int)(sizeof(kDigestOutDispatches) / sizeof(kDigestOutDispatches[0])), failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// Lane F1 lock (wave 7g, Refs #310): a test process never shows a window that
// takes the keyboard from the person at the workstation.
//   W1 main.cpp armed the policy for --test (TestWindowFocus_IsArmed);
//   W2 SDL_HINT_WINDOW_NO_ACTIVATION_WHEN_SHOWN reads "1" -- measured with the
//      same-named ENVIRONMENT variable REMOVED from this process first, so the
//      value is main's in-code override, not the one every CTest row now also
//      carries (a plain SDL_SetHint under that variable is refused by SDL and
//      would leave nothing here);
//   W3 SDL_HINT_FORCE_RAISEWINDOW reads "0" (same measurement);
//   W4 a real shown window, pumped for a few frames, did not take keyboard
//      focus: no SDL keyboard focus, no SDL_WINDOW_INPUT_FOCUS, zero
//      FOCUS_GAINED/TAKE_FOCUS events. Asserted on Windows (the workstation);
//      reported elsewhere, because an Xvfb display has no window manager and
//      hands X input focus to a new window whatever the hint says (the UI
//      harness's Linux CI manifests read windowActivated=true with the hint set),
//      and a hosted runner's redship tier has no display at all.
// No gated raise call exists to count: SDL_RaiseWindow, SDL_SetWindowInputFocus,
// SetForegroundWindow and BringWindowToTop appear nowhere in libultraship/src,
// games/oot/soh, games/mm/2s2h, src/common or rsbs; W4 measures the show itself.
// Red half: RSBS_TEST_FOCUS_SABOTAGE=no-hint makes main skip the arming, which
// turns W1-W3 red; W4 is then not run (no window is shown without the hint).
TestResult Test_TestWindowNoActivation(void) {
    printf("[TEST] test-window-no-activation: a test window is shown without taking keyboard focus\n");
    int failures = 0;
#define TWNA_ASSERT(cond, ...)       \
    do {                             \
        if (!(cond)) {               \
            printf("[TEST] FAIL: "); \
            printf(__VA_ARGS__);     \
            printf("\n");            \
            failures++;              \
        }                            \
    } while (0)

    DigestOut_SetEnv(SDL_HINT_WINDOW_NO_ACTIVATION_WHEN_SHOWN, nullptr);
#ifdef SDL_HINT_FORCE_RAISEWINDOW
    DigestOut_SetEnv(SDL_HINT_FORCE_RAISEWINDOW, nullptr);
#endif

    TWNA_ASSERT(TestWindowFocus_IsArmed() == 1,
                "W1: main.cpp did not arm the no-activation policy for --test (TestWindowFocus_ArmForTestMode)");
    const char* noAct = SDL_GetHint(SDL_HINT_WINDOW_NO_ACTIVATION_WHEN_SHOWN);
    TWNA_ASSERT(noAct != nullptr && strcmp(noAct, "1") == 0,
                "W2: SDL_HINT_WINDOW_NO_ACTIVATION_WHEN_SHOWN is '%s' with the environment variable removed, not "
                "'1'",
                noAct != nullptr ? noAct : "(unset)");
#ifdef SDL_HINT_FORCE_RAISEWINDOW
    const char* raise = SDL_GetHint(SDL_HINT_FORCE_RAISEWINDOW);
    TWNA_ASSERT(raise != nullptr && strcmp(raise, "0") == 0,
                "W3: SDL_HINT_FORCE_RAISEWINDOW is '%s' with the environment variable removed, not '0'",
                raise != nullptr ? raise : "(unset)");
#endif

    // W4 shows its window only under the hint W2 just read as "1". Without it the
    // window WOULD take the keyboard from the person at the workstation -- the
    // very thing this lane exists to stop -- so a run that is already red on W2
    // (the RSBS_TEST_FOCUS_SABOTAGE=no-hint red half included) does not also steal
    // focus to say so again.
    const bool hintArmed = noAct != nullptr && strcmp(noAct, "1") == 0;
    TestWindowFocusProbeResult r;
    if (hintArmed) {
        TestWindowFocus_ShowProbeWindow(&r);
    } else {
        memset(&r, 0, sizeof(r));
        snprintf(r.why, sizeof(r.why), "the no-activation hint is not '1' (W2), so a shown window would take focus");
    }
    if (r.ran == 0) {
        printf("[TEST] W4 not run: %s\n", r.why);
    } else {
        printf("[FOCUS] probe window: keyboardFocus=%s inputFocusFlag=%d focusGainedEvents=%d\n",
               r.keyboardFocus != 0 ? "TAKEN" : "none", r.inputFocusFlag, r.focusGainedEvents);
#ifdef _WIN32
        TWNA_ASSERT(r.keyboardFocus == 0 && r.inputFocusFlag == 0 && r.focusGainedEvents == 0,
                    "W4: the probe window took keyboard focus when shown (keyboardFocus=%d inputFocusFlag=%d "
                    "focusGainedEvents=%d)",
                    r.keyboardFocus, r.inputFocusFlag, r.focusGainedEvents);
#else
        printf("[TEST] W4 reported, not asserted, off Windows (no window manager decides focus here)\n");
#endif
    }
#undef TWNA_ASSERT
    printf("[TEST] %s: test-window-no-activation, %d failure(s)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// #1690 lock: a crash under --test prints on stderr enough to name the faulting
// code from redship.map, with no debugger and no rebuild. The row runs itself
// again as a child (RSBS_CRASH_TRACE_CHILD=1, and RSBS_HEADLESS=1 over any outer
// "0") that writes through a null pointer (HeadlessCrash_SelfTestFault) with
// only what main's --test branch installed, no Ship::Context, and reads what
// the child printed:
//   T1 it exited 128 + SIGSEGV (139; macOS may raise SIGBUS for it, 138);
//   T2 the first line tools already read, "[CRASH] Windows exception: 0xc0000005"
//      with the exe_offset= field (Windows), "[CRASH] SIGSEGV" or "SIGBUS" (POSIX);
//   T3 "[CRASH] fault at <exe>+0x<hex>" (Windows and Linux; macOS prints no
//      fault PC), and on Windows that offset equals exe_offset and frame #0's;
//   T4 at least two "[CRASH] #<n> <exe>+0x<hex>" frames, <exe> being redship
//      (redship.exe on Windows);
//   T5 the handler's last line, "[CRASH] exiting immediately".
// Red half: without HeadlessCrash_InstallForTestMode at the top of main's --test
// branch the child has only main's startup handler, which prints the exception
// code alone and then hands a Windows fault to the system (exit 0xC0000005; the
// child turned the fault dialog off first) or exits 1 (POSIX): T1, T3, T4 fail.
// ROM-free and display-free; the parent leg only spawns and reads a file.
static void CtmoSetEnv(const char* name, const char* value) {
#ifdef _WIN32
    _putenv_s(name, value != nullptr ? value : "");
#else
    if (value != nullptr) {
        setenv(name, value, 1);
    } else {
        unsetenv(name);
    }
#endif
}

// The module of a "<module>+0x<hex>" token, lower-cased, and its offset;
// false when @p text holds no such token.
static bool CtmoParseModuleOffset(const std::string& text, std::string& module, std::string& offset) {
    const size_t plus = text.find("+0x");
    if (plus == std::string::npos) {
        return false;
    }
    const size_t start = text.rfind(' ', plus);
    module =
        text.substr(start == std::string::npos ? 0 : start + 1, plus - (start == std::string::npos ? 0 : start + 1));
    for (char& c : module) {
        if (c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
    }
    size_t end = plus + 3;
    while (end < text.size() && ((text[end] >= '0' && text[end] <= '9') || (text[end] >= 'a' && text[end] <= 'f'))) {
        end++;
    }
    offset = text.substr(plus + 3, end - (plus + 3));
    return !module.empty() && !offset.empty();
}

static bool CtmoIsExe(const std::string& module) {
    return module == "redship" || module == "redship.exe";
}

static TestResult Test_CrashTraceModuleOffsets(void) {
    const char* childEnv = getenv("RSBS_CRASH_TRACE_CHILD");
    if (childEnv != nullptr && strcmp(childEnv, "1") == 0) {
        printf("[TEST] crash-trace-module-offsets: child, writing through a null pointer\n");
        fflush(stdout);
        HeadlessCrash_SelfTestFault();
        printf("[TEST] FAIL: crash-trace-module-offsets: the null write did not fault\n");
        return TEST_FAIL;
    }

    printf("[TEST] crash-trace-module-offsets: a crash under --test prints its frames as module+offset\n");
    int failures = 0;
#define CTMO_ASSERT(cond, ...)       \
    do {                             \
        if (!(cond)) {               \
            printf("[TEST] FAIL: "); \
            printf(__VA_ARGS__);     \
            printf("\n");            \
            failures++;              \
        }                            \
    } while (0)

    const std::filesystem::path dir = rsbs::test::ScratchDir("crash_trace_module_offsets");
    const std::filesystem::path logPath = dir / "child.log";
    const char* outerHeadless = getenv("RSBS_HEADLESS");
    const std::string savedHeadless = outerHeadless != nullptr ? outerHeadless : "";
    const bool hadHeadless = outerHeadless != nullptr;
    CtmoSetEnv("RSBS_CRASH_TRACE_CHILD", "1");
    CtmoSetEnv("RSBS_HEADLESS", "1");
    const int rc = rsbs::test::RunRowsInDir("crash-trace-module-offsets", dir, logPath);
    CtmoSetEnv("RSBS_CRASH_TRACE_CHILD", nullptr);
    CtmoSetEnv("RSBS_HEADLESS", hadHeadless ? savedHeadless.c_str() : nullptr);

    std::vector<std::string> lines;
    {
        std::ifstream in(logPath, std::ios::binary);
        std::string line;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            lines.push_back(line);
        }
    }
    printf("[TEST] child exit code %d, %zu line(s) of output:\n", rc, lines.size());
    for (const std::string& line : lines) {
        printf("[TEST]   | %s\n", line.c_str());
    }

#if defined(__APPLE__)
    CTMO_ASSERT(rc == 139 || rc == 138, "T1 the child exited %d, expected 128 + SIGSEGV (139) or SIGBUS (138)", rc);
#else
    CTMO_ASSERT(rc == 139, "T1 the child exited %d, expected 128 + SIGSEGV (139)", rc);
#endif

    bool sawFirst = false;
    bool sawExit = false;
    std::string exeOffset;
    std::string faultModule;
    std::string faultOffset;
    std::string frame0Offset;
    int exeFrames = 0;
    for (const std::string& line : lines) {
#ifdef _WIN32
        if (line == "[CRASH] Windows exception: 0xc0000005") {
            sawFirst = true;
        }
        const size_t field = line.find(" exe_offset=0x");
        if (line.rfind("[CRASH] addr=0x", 0) == 0 && field != std::string::npos) {
            exeOffset = line.substr(field + 14);
        }
#else
        if (line.rfind("[CRASH] SIGSEGV", 0) == 0 || line.rfind("[CRASH] SIGBUS", 0) == 0) {
            sawFirst = true;
        }
#endif
        if (line.rfind("[CRASH] exiting immediately", 0) == 0) {
            sawExit = true;
        }
        std::string module;
        std::string offset;
        if (line.rfind("[CRASH] fault at ", 0) == 0 && CtmoParseModuleOffset(line, module, offset)) {
            faultModule = module;
            faultOffset = offset;
        }
        if (line.rfind("[CRASH] #", 0) == 0 && CtmoParseModuleOffset(line, module, offset) && CtmoIsExe(module)) {
            exeFrames++;
            if (line.rfind("[CRASH] #0 ", 0) == 0) {
                frame0Offset = offset;
            }
        }
    }

    CTMO_ASSERT(sawFirst, "T2 no first [CRASH] line naming the access violation");
#ifdef _WIN32
    CTMO_ASSERT(!exeOffset.empty(), "T2 no [CRASH] addr= line with an exe_offset= field");
#endif
#if defined(_WIN32) || defined(__linux__)
    CTMO_ASSERT(CtmoIsExe(faultModule), "T3 no '[CRASH] fault at redship+0x<offset>' line (module '%s')",
                faultModule.c_str());
#endif
#ifdef _WIN32
    CTMO_ASSERT(faultOffset == exeOffset, "T3 the fault's offset 0x%s is not exe_offset 0x%s", faultOffset.c_str(),
                exeOffset.c_str());
    CTMO_ASSERT(frame0Offset == exeOffset, "T3 frame #0's offset 0x%s is not exe_offset 0x%s", frame0Offset.c_str(),
                exeOffset.c_str());
#endif
    CTMO_ASSERT(exeFrames >= 2, "T4 %d '[CRASH] #<n> redship+0x<offset>' frame line(s), expected at least 2",
                exeFrames);
    CTMO_ASSERT(sawExit, "T5 no '[CRASH] exiting immediately' line");
#undef CTMO_ASSERT

    printf("[TEST] %s: crash-trace-module-offsets, %d failure(s)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// #1152 lock: a test process never plays the operator's game controller. Its
// window never holds the keyboard (the row above), so SDL would drop pad input
// for it -- except that libultraship's Gui::ImGuiWMInit (Gui.cpp:204/212) sets
// SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS to "1" for every process (while
// gSettings.AllowBackgroundInputs is on, its default), and the
// ROM-staged rows then walked, warped and loaded files on the operator's pad.
//   C1 after a normal-priority SDL_SetHint(..., "1") standing in for Gui.cpp:204,
//      the background-events hint still reads "0" (the environment variable of
//      the same name removed first, as W2 does, so the value is main's in-code
//      override and not the one every CTest row also carries);
//   C2 SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT is armed (same
//      measurement), so every SDL driver that consults SDL_ShouldIgnoreJoystick
//      enumerates nothing;
//   C3 the ControlDeck's own scan (ConnectedPhysicalDeviceManager::
//      RefreshConnectedSDLGamepads) opens no game controller. Asserted only when
//      SDL enumerates at least one joystick: with no pad connected (CI) the scan
//      has nothing to open and C3 proves nothing, so the row says so and C1/C2
//      carry it. On main with a pad connected C3 is red as well.
TestResult Test_TestControllersIgnored(void) {
    printf("[TEST] test-controllers-ignored: a test process ignores and opens no game controller\n");
    int failures = 0;
#define TCI_ASSERT(cond, ...)        \
    do {                             \
        if (!(cond)) {               \
            printf("[TEST] FAIL: "); \
            printf(__VA_ARGS__);     \
            printf("\n");            \
            failures++;              \
        }                            \
    } while (0)

    DigestOut_SetEnv(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, nullptr);
#ifdef SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT
    DigestOut_SetEnv(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, nullptr);
#endif

    // libultraship's call, verbatim (normal priority), as Gui::ImGuiWMInit makes it.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    const char* bg = SDL_GetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS);
    TCI_ASSERT(bg != nullptr && strcmp(bg, "0") == 0,
               "C1: SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS reads '%s' after libultraship's SDL_SetHint(\"1\") "
               "with the environment variable removed, not '0' (an unfocused test window takes the pad)",
               bg != nullptr ? bg : "(unset)");
#ifdef SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT
    const char* except = SDL_GetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT);
    TCI_ASSERT(except != nullptr && except[0] != '\0',
               "C2: SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT is '%s' with the environment variable removed, "
               "so SDL enumerates the operator's pad in a test process",
               except != nullptr ? except : "(unset)");
#endif

    int seen = 0;
    char why[256] = "";
    const int opened = TestWindowFocus_ScanControllersLikeControlDeck(&seen, why, (int)sizeof(why));
    if (opened < 0) {
        printf("[TEST] C3 not run: %s\n", why);
    } else {
        printf("[FOCUS] controller scan: joysticks=%d openedByControlDeckScan=%d\n", seen, opened);
        if (seen > 0) {
            TCI_ASSERT(opened == 0,
                       "C3: the ControlDeck's scan opened %d game controller(s) of the %d joystick(s) SDL "
                       "enumerates in a test process",
                       opened, seen);
        } else {
            printf("[TEST] C3 not asserted: SDL enumerates no joystick here (no pad connected, or the test "
                   "arming hid every device); C1 and C2 carry the row\n");
        }
    }
#undef TCI_ASSERT
    printf("[TEST] %s: test-controllers-ignored, %d failure(s)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// Silent tests (S0): a --test / --integration-test process never plays audio,
// whatever the staged config's Window.AudioBackend or the caller's environment say.
// Two layers hold it: redship_add_test() puts SDL_AUDIODRIVER=dummy in every row's
// environment, and main.cpp pins SDL's audio driver in code
// (TestWindowFocus_ArmSilentAudio). This row proves the in-code layer alone: it
// REMOVES SDL_AUDIODRIVER from its own environment first (the CMake layer has
// already put it there, so leaving it would make the row pass vacuously), then
// asserts the pin survives and a real SDL audio init lands on the dummy driver.
// The SDL driver pin does not silence a Windows run on its own: libultraship's
// default Ship audio backend there is WASAPI (Config::GetCurrentAudioBackend, when
// Window.AudioBackend is absent or "wasapi"), and a WASAPI player never goes
// through SDL's driver. So a second layer forces the Ship backend to "null" in
// memory before Context::InitAudio (TestWindowFocus_ForceNullAudioBackend, called
// from OTRGlobals) and puts the key back after. A4-A8 drive that layer on throw-away
// Ship::Config files in a scratch directory (never the staged config, whose own
// "null" would make them pass vacuously), with the key absent and with "sdl".
// Red half, one switch per assertion group (RSBS_TEST_AUDIO_SABOTAGE, comma-joinable):
//   no-default  main skips the whole arm            -> A1-A3, A5, A7 red
//   no-config   the force call is removed           -> A5, A7 red
//   no-restore  the restore call is removed         -> A6, A8 red
// RSBS_TEST_AUDIO=1 is the operator's opt-out, so the row reports and skips rather
// than failing a deliberate choice (SKIP_RETURN_CODE 77 in CMake).
TestResult Test_TestAudioSilent(void) {
    printf("[TEST] test-audio-silent: a test process defaults SDL to the dummy audio driver in code\n");
    const char* optOut = getenv("RSBS_TEST_AUDIO");
    if (optOut != nullptr && strcmp(optOut, "1") == 0) {
        printf("[TEST] SKIP: RSBS_TEST_AUDIO=1 is set, so main left audio at the platform default on purpose\n");
        return TEST_SKIP;
    }
    int failures = 0;
#define TAS_ASSERT(cond, ...)        \
    do {                             \
        if (!(cond)) {               \
            printf("[TEST] FAIL: "); \
            printf(__VA_ARGS__);     \
            printf("\n");            \
            failures++;              \
        }                            \
    } while (0)

    DigestOut_SetEnv("SDL_AUDIODRIVER", nullptr);
    TAS_ASSERT(SDL_getenv("SDL_AUDIODRIVER") == nullptr || SDL_getenv("SDL_AUDIODRIVER")[0] == '\0',
               "A0: setup: SDL_AUDIODRIVER is still in the environment after removing it");

    TAS_ASSERT(TestWindowFocus_IsAudioArmed() == 1,
               "A1: main.cpp did not pin the audio driver for --test (TestWindowFocus_ArmSilentAudio)");
    const char* hint = SDL_GetHint(SDL_HINT_AUDIODRIVER);
    TAS_ASSERT(hint != nullptr && strcmp(hint, "dummy") == 0,
               "A2: SDL_HINT_AUDIODRIVER is '%s' with the environment variable removed, not 'dummy'",
               hint != nullptr ? hint : "(unset)");

    // A3 brings the SDL audio subsystem up for real and asks which driver won. That
    // opens the driver, never a device, so even the red half (no pin: the platform's
    // own driver) makes no sound; the FAIL line names the driver that would have played.
    const bool audioWasUp = SDL_WasInit(SDL_INIT_AUDIO) != 0;
    if (!audioWasUp && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        TAS_ASSERT(false, "A3: SDL_InitSubSystem(SDL_INIT_AUDIO) failed (%s)", SDL_GetError());
    } else {
        const char* driver = SDL_GetCurrentAudioDriver();
        printf("[AUDIO] row: SDL_GetCurrentAudioDriver() = %s\n", driver != nullptr ? driver : "(null)");
        TAS_ASSERT(driver != nullptr && strcmp(driver, "dummy") == 0,
                   "A3: SDL_GetCurrentAudioDriver() is '%s' after SDL_InitSubSystem(SDL_INIT_AUDIO), not 'dummy'",
                   driver != nullptr ? driver : "(null)");
        if (!audioWasUp) {
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
        }
    }

    // A4-A8: the Ship backend layer, on throw-away configs.
    {
        namespace fs = std::filesystem;
        const fs::path dir = rsbs::test::ScratchDir("audio-silent-config");
        const char* kKey = "Window.AudioBackend";
        auto backendName = [](Ship::AudioBackend b) {
            return b == Ship::AudioBackend::NUL ? "null" : b == Ship::AudioBackend::SDL ? "sdl" : "wasapi";
        };
        auto writeConfig = [&](const char* file, const char* body) {
            const fs::path p = dir / file;
            std::ofstream(p, std::ios::trunc) << body;
            return p.string();
        };
        auto readFile = [](const std::string& path) {
            std::ifstream in(path);
            return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        };

        // Key ABSENT (a "Window" block with another key, so only the audio key is missing).
        const std::string absentPath = writeConfig("absent.json", "{\"Window\":{\"PositionX\":100}}");
        {
            Ship::Config control(absentPath);
            const Ship::AudioBackend def = control.GetCurrentAudioBackend();
            printf("[AUDIO] row: key absent, unforced Ship backend = %s\n", backendName(def));
            TAS_ASSERT(def != Ship::AudioBackend::NUL,
                       "A4: control: a config without Window.AudioBackend already reads 'null', so A5 proves nothing");
        }
        {
            Ship::Config c(absentPath);
            const TestSilentAudioConfigState st = TestWindowFocus_ForceNullAudioBackend(&c);
            const Ship::AudioBackend forced = c.GetCurrentAudioBackend();
            TAS_ASSERT(forced == Ship::AudioBackend::NUL,
                       "A5: with Window.AudioBackend absent the forced Ship backend is '%s', not 'null' "
                       "(the platform default would build a real audio player)",
                       backendName(forced));
            c.Save(); // what Audio::Init does while the key is forced
            TestWindowFocus_RestoreAudioBackend(&c, st);
            const std::string after = c.GetString(kKey);
            const std::string disk = readFile(absentPath);
            TAS_ASSERT(after.empty() && disk.find("AudioBackend") == std::string::npos,
                       "A6: the absent key was not put back: memory '%s', on disk %s", after.c_str(),
                       disk.find("AudioBackend") == std::string::npos ? "absent" : "still holds the key");
        }

        // Key "sdl": an explicit real backend is overridden too, then put back as it was.
        const std::string sdlPath =
            writeConfig("sdl.json", "{\"Window\":{\"AudioBackend\":\"sdl\",\"PositionX\":100}}");
        {
            Ship::Config c(sdlPath);
            const TestSilentAudioConfigState st = TestWindowFocus_ForceNullAudioBackend(&c);
            const Ship::AudioBackend forced = c.GetCurrentAudioBackend();
            TAS_ASSERT(forced == Ship::AudioBackend::NUL,
                       "A7: with Window.AudioBackend 'sdl' the forced Ship backend is '%s', not 'null'",
                       backendName(forced));
            c.Save();
            TestWindowFocus_RestoreAudioBackend(&c, st);
            const std::string after = c.GetString(kKey);
            const std::string disk = readFile(sdlPath);
            TAS_ASSERT(after == "sdl" && disk.find("\"sdl\"") != std::string::npos,
                       "A8: the 'sdl' key was not put back: memory '%s', on disk %s", after.c_str(),
                       disk.find("\"sdl\"") != std::string::npos ? "'sdl'" : "not 'sdl'");
        }
    }
#undef TAS_ASSERT
    printf("[TEST] %s: test-audio-silent, %d failure(s)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// #1346 (SFX-23) lock: on Windows the CRT and the OS agree that narrow strings are
// UTF-8, so a path built from getenv, argv or an -A API never throws inside
// std::filesystem.
//   U1 main.cpp's setlocale(LC_ALL, ".UTF8") ran (SoH 5ed3db0a7): the CRT's
//      LC_CTYPE code page (___lc_codepage_func) is CP_UTF8, 65001;
//   U2 main.cpp put LC_NUMERIC back on "C" (SoH d657862aa), so strtod and printf
//      stay dot-decimal under a comma-decimal user locale;
//   U3 the OS ANSI code page (GetACP) is CP_UTF8 too: rsbs/windows/redship.manifest
//      (activeCodePage UTF-8, SoH 0017fc55b) was embedded and honoured. U1 without
//      U3 is the split that ends an accented %TEMP% in std::terminate at
//      OTRGlobals.cpp's std::filesystem::canonical(getenv("TEMP")).
// Windows 10 1903+ honours activeCodePage, so U3 fails on older Windows by design.
// Off Windows the row reports and skips (SKIP_RETURN_CODE 77): main sets no locale.
// Red half: U3 is red on a build without the manifest on an ANSI-code-page machine
// (not one with the system-wide "Beta: Use Unicode UTF-8" option on, where GetACP is
// already 65001); U1 and U2 are red without main.cpp's two setlocale calls.
TestResult Test_WindowsUtf8CodePage(void) {
    printf("[TEST] windows-utf8-code-page: the CRT locale and the OS ANSI code page are both UTF-8\n");
#ifndef _WIN32
    printf("[TEST] SKIP: not Windows, so main sets no locale and there is no ANSI code page to check\n");
    return TEST_SKIP;
#else
    int failures = 0;
#define WUCP_ASSERT(cond, ...)       \
    do {                             \
        if (!(cond)) {               \
            printf("[TEST] FAIL: "); \
            printf(__VA_ARGS__);     \
            printf("\n");            \
            failures++;              \
        }                            \
    } while (0)

    const unsigned int kCpUtf8 = 65001;
    const unsigned int crtCodePage = ___lc_codepage_func();
    const unsigned int ansiCodePage = GetACP();
    const char* ctype = setlocale(LC_CTYPE, nullptr);
    const char* numeric = setlocale(LC_NUMERIC, nullptr);
    printf("[LOCALE] row: LC_CTYPE=%s (CRT code page %u), LC_NUMERIC=%s, GetACP()=%u\n",
           ctype != nullptr ? ctype : "(null)", crtCodePage, numeric != nullptr ? numeric : "(null)", ansiCodePage);

    WUCP_ASSERT(crtCodePage == kCpUtf8,
                "U1: the CRT's LC_CTYPE code page is %u, not 65001: main.cpp's setlocale(LC_ALL, \".UTF8\") did "
                "not run",
                crtCodePage);
    WUCP_ASSERT(numeric != nullptr && strcmp(numeric, "C") == 0,
                "U2: LC_NUMERIC is '%s', not 'C': main.cpp's setlocale(LC_NUMERIC, \"C\") did not run",
                numeric != nullptr ? numeric : "(null)");
    WUCP_ASSERT(ansiCodePage == kCpUtf8,
                "U3: GetACP() is %u, not 65001: redship.exe carries no activeCodePage UTF-8 manifest (or Windows "
                "is older than 10 1903), so getenv and the -A APIs hand the UTF-8 CRT ANSI bytes",
                ansiCodePage);
#undef WUCP_ASSERT
    printf("[TEST] %s: windows-utf8-code-page, %d failure(s)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
#endif
}

// #880 lock: the version a person sees names the commit it was built from.
// Every build between two release tags used to read the same
// "RedShipBlueShip v0.1.1-prealpha (Morpheus Bravo)", so a stale build could not
// be told from a current one. The expected identity comes from configure through
// the row's environment (CMake/SingleExecutable.cmake), not from the string
// under test:
//   V1 RsbsVersion_Display() == RSBS_VERSION_STRING "+<short>" ["-dirty"], or the
//      bare RSBS_VERSION_STRING when configure saw no git ("none");
//   V2 RsbsVersion_WindowTitle() (the context name: the window title, and the
//      first line of --version) == RSBS_APP_NAME " " <V1> " (" codename ")";
//   V3 the release part is RSBS_VERSION_STRING unchanged (the tag rule) and the
//      build part is empty or "+" and 7 lowercase hex digits, then "-dirty" or
//      nothing.
// Without RSBS_EXPECT_SHORT_COMMIT (a run outside CTest, `--test all`) only V3
// is checked.
TestResult Test_VersionShortCommit(void) {
    printf("[TEST] version-short-commit: the window title and --version carry the configured short commit\n");
    int failures = 0;
    const std::string display = RsbsVersion_Display();
    const std::string title = RsbsVersion_WindowTitle();
    printf("[TEST] display: '%s'\n", display.c_str());
    printf("[TEST] window title: '%s'\n", title.c_str());

    const std::string release = RSBS_VERSION_STRING;
    if (display.compare(0, release.size(), release) != 0) {
        printf("[TEST] FAIL V3: display does not start with RSBS_VERSION_STRING '%s'\n", release.c_str());
        failures++;
    } else {
        const std::string build = display.substr(release.size());
        bool shapeOk = build.empty();
        if (!shapeOk && build.size() >= 8 && build[0] == '+') {
            shapeOk = true;
            for (size_t i = 1; i < 8; i++) {
                const char c = build[i];
                if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
                    shapeOk = false;
                }
            }
            const std::string rest = build.substr(8);
            if (!rest.empty() && rest != "-dirty") {
                shapeOk = false;
            }
        }
        if (!shapeOk) {
            printf("[TEST] FAIL V3: build part '%s' is neither empty nor +<7 hex>[-dirty]\n", build.c_str());
            failures++;
        }
    }

    const char* expectShort = getenv("RSBS_EXPECT_SHORT_COMMIT");
    const char* expectDirty = getenv("RSBS_EXPECT_DIRTY");
    if (expectShort == nullptr || expectShort[0] == '\0') {
        printf("[TEST] RSBS_EXPECT_SHORT_COMMIT not set (not run by CTest): V1/V2 not checked\n");
    } else {
        std::string expectedDisplay = release;
        if (strcmp(expectShort, "none") != 0) {
            expectedDisplay += std::string("+") + expectShort;
            if (expectDirty != nullptr && strcmp(expectDirty, "1") == 0) {
                expectedDisplay += "-dirty";
            }
        }
        printf("[TEST] configured: short='%s' dirty='%s' -> expected display '%s'\n", expectShort,
               expectDirty != nullptr ? expectDirty : "(unset)", expectedDisplay.c_str());
        if (display != expectedDisplay) {
            printf("[TEST] FAIL V1: display '%s' != expected '%s'\n", display.c_str(), expectedDisplay.c_str());
            failures++;
        }
        const std::string expectedTitle =
            std::string(RSBS_APP_NAME) + " " + expectedDisplay + " (" + RSBS_VERSION_CODENAME + ")";
        if (title != expectedTitle) {
            printf("[TEST] FAIL V2: window title '%s' != expected '%s'\n", title.c_str(), expectedTitle.c_str());
            failures++;
        }
    }
    printf("[TEST] %s: version-short-commit, %d failure(s)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// #702 lock: the settings fingerprint folds every exclude-location group at its
// shipped size. The bring-up is the harness's own (InitOTRForMMFirstBoot), so the
// environment decides the init order exactly as it does for a player: with
// oot.o2r in the working directory the SoH menu is set up and reaches
// Settings::CreateOptions() first, which is the order that used to leave every
// group empty. Assertions in games/oot/soh/oot_settings_fold_test.cpp.
TestResult Test_RandoSettingsFoldExcludes(void) {
    printf("[TEST] rando-settings-fold-excludes: exclude groups reach the settings fingerprint (#702)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = RandoTest_SettingsFoldExcludes();
    printf("[TEST] %s: settings-fold excludes rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #952 over real generations: the same bring-up as the row above. Assertions in
// games/oot/soh/oot_combo_identity_display_test.cpp.
TestResult Test_ComboIdentityDisplayWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = RandoTest_ComboIdentityDisplayWorld();
    printf("[TEST] %s: combo identity display world rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #855 lock: the scrub's offer follows Scrub Hint Text. Same bring-up as the rows
// above. Assertions in games/oot/soh/oot_scrub_text_hint_test.cpp.
TestResult Test_ScrubTextHintSetting(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = RandoTest_ScrubTextHintSetting();
    printf("[TEST] %s: scrub text hint setting rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1749 / #1917 (SoH 14b464bab, b728e671b, 6c47bb970): merchant and Skulltula house
// text through the real builders. Same bring-up as the row above. Assertions in
// games/oot/soh/oot_merchant_text_fixes_test.cpp.
TestResult Test_OoTMerchantTextFixes(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char mtfArg0[] = "redship";
    static char* mtfArgv[] = { mtfArg0, nullptr };
    InitOTRForMMFirstBoot(1, mtfArgv);

    int rc = RandoTest_OoTMerchantTextFixes(RSBS_SOURCE_DIR);
    printf("[TEST] %s: oot merchant text fixes rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #2007: source scan of the ten shuffled-drop and fairy files; no bring-up.
// Assertions in games/oot/soh/oot_shuffled_drop_guard_test.cpp.
TestResult Test_OoTShuffledDropGuard(void) {
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (oot-shuffled-drop-guard): RSBS_SOURCE_DIR is undefined\n");
    return TEST_FAIL;
#else
    return OoT_ShuffledDropGuardTest_Run(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
#endif
}

// #1187: CustomMessage is plain strings, so no bring-up. Assertions in
// games/oot/soh/oot_custom_message_text_test.cpp.
TestResult Test_CustomMessageReplace(void) {
    return OoT_CustomMessageReplaceTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1746: the ROM-free item and hint tables (OoT_ComboLogic_TestEnsureItemTableTransient,
// OoT_HintArea_TestInitStaticData), no Rando::Context left behind. Assertions in
// games/oot/soh/oot_custom_message_text_test.cpp.
TestResult Test_OoTItemText(void) {
    return OoT_ItemTextTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1746: trick display names, Hard Ground Jumps description, quoted trick
// cross-reference and spoiler-log enabledTricks lookup (SoH c021a0e8a,
// 692ef416e). Same bring-up as Test_MasterSwordRespawn (OTRGlobals' randomizer
// context, needed by Settings::CreateOptions). Assertions in
// games/oot/soh/oot_trick_text_1746_test.cpp.
TestResult Test_OoTTrickText1746(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = OoT_TrickText1746Test_Run();
    printf("[TEST] %s: oot trick text 1746 rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1749: tricks saved by name tag (SoH 4cae79fd8 / upstream PR 6267). Same
// bring-up as Test_OoTTrickText1746 (CreateOptions registers the tags and reads
// OTRGlobals::Instance). No generation. Assertions in
// games/oot/soh/oot_trick_name_tags_test.cpp.
TestResult Test_OoTTrickNameTags(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = OoT_TrickNameTagsTest_Run();
    printf("[TEST] %s: oot trick name tags rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1844 (slice of #1746): OoT grass and Market Guard House GS short names,
// spoiler names, locationNameToEnum lookup and ParseExcludedLocationsJson (SoH
// 7899b6a04). Same bring-up as Test_OoTTrickText1746. Assertions in
// games/oot/soh/oot_grass_names_1746_test.cpp.
TestResult Test_OoTGrassNames1746(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = OoT_GrassNames1746Test_Run();
    printf("[TEST] %s: oot grass names 1746 rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// Progressive Ocarina int32_t count, Fire Arrows clear cast, and a source-text
// check that debugconsole set_slot carries the 0..2 bounds check (the handler is
// not called; SoH 490e13616 / upstream PR 7051). Same bring-up as
// Test_OoTTrickText1746. Assertions in games/oot/soh/oot_warnings_tail_1746_test.cpp.
TestResult Test_OoTWarningsTail1746(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

#ifdef RSBS_SOURCE_DIR
    const std::string sourceDir = RSBS_SOURCE_DIR;
#else
    const std::string sourceDir;
#endif
    int rc = OoT_WarningsTail1746_RunHeadless(sourceDir.c_str());
    printf("[TEST] %s: oot warnings tail 1746 rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1556: MM's AddLineBreaks is plain strings and a static width table, so no
// bring-up either. Assertions in games/mm/2s2h/mm_custom_message_line_breaks_test.cpp.
TestResult Test_MMCustomMessageLineBreaks(void) {
    return MM_CustomMessageLineBreaks_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1187: a map's get-item text and the compass rows' text ids. Same bring-up as
// the row above it (BuildMapMessage reads the generated context's options).
TestResult Test_MapCompassText(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = RandoTest_MapCompassText();
    printf("[TEST] %s: map and compass text rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1164 green pin: a bomb drop becomes a bombchu drop under Bombchu Bag Single
// with no bomb bag, and is cancelled under None. Same bring-up as the row above
// (OTRGlobals' randomizer context). Assertions in
// games/oot/soh/oot_shared_bombchu_test.cpp.
TestResult Test_BombchuDropRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = OoT_BombchuDropRuleTest_Run();
    printf("[TEST] %s: bombchu drop rule rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    // #1736: the junk rule for Bombchus packs under the same setting (upstream PR 6949).
    const int junk = OoT_JunkChuRefillsTest_Run(RSBS_SOURCE_DIR);
    printf("[TEST] %s: Bombchus packs as junk rc=%d\n", junk == 0 ? "PASS" : "FAIL", junk);
    return (rc == 0 && junk == 0) ? TEST_PASS : TEST_FAIL;
}

// #1218: under Shuffle Master Sword, a respawn out of the Ganon's Tower collapse
// or Ganon's arena (Play_LoadToLastEntrance) no longer gives the unfound Master
// Sword. Same bring-up as the row above (OTRGlobals' randomizer context).
// Assertions in games/oot/soh/oot_master_sword_respawn_test.cpp.
TestResult Test_MasterSwordRespawn(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = OoT_MasterSwordRespawnTest_Run();
    printf("[TEST] %s: master sword respawn rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1169 XW3: a cross-game warp's arrival in OoT runs the override tail of
// Entrance_OverrideNextIndex (no crossing check) and the forced grotto return,
// only for a warp kind and only once Entrance_Init has filled the override table.
// Same bring-up as the row above (OTRGlobals' randomizer context). Assertions in
// games/oot/soh/oot_warp_arrival_test.cpp.
TestResult Test_RandoWarpArrival(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = OoT_WarpArrivalTest_Run();
    printf("[TEST] %s: warp arrival rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH backport bundle O7 (849928689, 69681e608, d1d6a564e, aa25eb4d5, 9eafd15fe):
// grotto exits and swim void-outs through the real grotto override and the
// randomizer's OnPlayerUpdate handler, the tracker's Ganon's Tower rows, and the
// Door_Ana grab under the Bunny Hood. Same bring-up as the row above. Assertions
// in games/oot/soh/oot_grotto_void_test.cpp.
TestResult Test_RandoGrottoVoid(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = OoT_GrottoVoidTest_Run();
    printf("[TEST] %s: grotto void rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1289: a shuffled fairy's touch gives its item and no heal or magic refill; a
// fairy with no check still heals. #6405: a non-EnElf actor with a check identity
// does not take the fairy's bottle path. Same bring-up as the row above
// (OTRGlobals' randomizer context). Assertions in
// games/oot/soh/oot_shuffled_fairy_test.cpp.
static TestResult RunShuffledFairyRow(int (*run)(void), const char* what) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = run();
    printf("[TEST] %s: %s rc=%d\n", rc == 0 ? "PASS" : "FAIL", what, rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_ShuffledFairyNoHeal(void) {
    return RunShuffledFairyRow(OoT_ShuffledFairyNoHealTest_Run, "shuffled fairy no heal");
}

TestResult Test_ShuffledFairyBottleGuard(void) {
    return RunShuffledFairyRow(OoT_ShuffledFairyBottleGuardTest_Run, "shuffled fairy bottle guard");
}

TestResult Test_ShuffledFairyExists(void) {
    return RunShuffledFairyRow(OoT_ShuffledFairyExistsTest_Run, "shuffled fairy exists");
}

// #1407: the same bring-up (OTRGlobals' randomizer context). Assertions in
// games/oot/soh/oot_butterfly_fairy_test.cpp.
TestResult Test_OoTButterflyFairyShuffle(void) {
    return RunShuffledFairyRow(OoT_ButterflyFairyShuffleTest_Run, "butterfly fairy shuffle");
}

TestResult Test_OoTButterflyFairyHooks(void) {
    return RunShuffledFairyRow(OoT_ButterflyFairyHooksTest_Run, "butterfly fairy hooks");
}

// Lane B unified-seed lock. Single run: bring up OoT, generate one pinned seed,
// and (inside the bridge) assert the LIVE producer stamped
// gComboCtx.sourceIsRando/sharedRandoSeed at generation time, then emit a
// canonical digest of the seed fields + full placement. The two-process
// same-seed determinism comparison is driven by the SeedDeterminism CTest row
// (CMake/CheckSeedDeterminism.cmake), which runs this dispatch twice with
// distinct RSBS_SEED_DIGEST_OUT paths and diffs them — two processes, because
// re-entering the generator in one process is unverified. Needs a display
// (Fast3dWindow) like rando-gen, so it is skipped by `--test all`.
TestResult Test_RandoDeterminism(void) {
    printf("[TEST] rando-determinism: unified-seed producer fires + placement digest emitted (Lane B)\n");
    // #710: resolved first, so a hand-run's notice precedes the generation log.
    DigestOutHandRunReminder handRun{ "rando-determinism", false };
    const char* digestOut = DigestOut_Resolve("rando-determinism", &handRun.noticed); // NULL => stdout

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    // Pinned SEED for the unified-seed contract. The pinned SETTINGS profile is
    // supplied via the CTest ENVIRONMENT (RSBS_DIAG_CVARS), so the determinism
    // wrapper's two runs share it (see CMake/CheckSeedDeterminism.cmake).
    const char* seed = "RSBSUNIFIED1";
    // RSBS_OOT_NATIVE_GENERAL_PASS=1 (set by no CTest row): OoT's OWN general pass
    // for this paired world, so the digest's OoT lines (placementHash,
    // placedCount) can be compared same-seed against a main-lineage binary, whose
    // paired generation ran that pass natively (PR #743 review). The MM half
    // below then finds no deferred world to fill and fails; only the OoT lines
    // are the comparison.
    if (const char* native = std::getenv("RSBS_OOT_NATIVE_GENERAL_PASS")) {
        if (atoi(native) > 0) {
            (void)OoT_ComboLogic_TestSetNativeGeneralPass(1);
        }
    }
    // #950: RSBS_GENBUDGET_HOST_SCALE pins the host scale for the whole run (the
    // GoldenSeedDigestDefaultHostScale300 row), to prove no host input reaches the
    // world: the digest must still equal the golden pinned at whatever scale the
    // re-pin host measured. Refused when the scale did not take, so the row cannot
    // pass on the measured scale by accident.
    if (const char* scaleEnv = std::getenv("RSBS_GENBUDGET_HOST_SCALE")) {
        const uint32_t requested = (uint32_t)strtoul(scaleEnv, nullptr, 10);
        Combo_GenBudget_SetHostScalePercentOverride(requested);
        const uint32_t inForce = Combo_GenBudget_HostScalePercent();
        printf("[TEST] rando-determinism: host scale pinned at %u%% (requested %s)\n", inForce, scaleEnv);
        if (requested == 0u || inForce != requested) {
            printf("[TEST] FAIL: RSBS_GENBUDGET_HOST_SCALE=%s did not pin the host scale (in force: %u%%)\n", scaleEnv,
                   inForce);
            return TEST_FAIL;
        }
    }
    int rc = Rando_HeadlessSeedDeterminismDigest(seed, digestOut);
    printf("[TEST] %s: determinism digest rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    if (rc != 0) {
        return TEST_FAIL;
    }

    // Lane C1: the MM half of the paired world, keyed off the gComboCtx the
    // live OoT producer stamped during the generation above — the real
    // end-to-end pairing path. Appends to the same digest, so the
    // SeedDeterminism diff locks OoT fill + MM fill + foreign placements
    // together.
    int mmRc = MM_Rando_HeadlessForeignDigest(digestOut);
    printf("[TEST] %s: foreign-placement digest rc=%d\n", mmRc == 0 ? "PASS" : "FAIL", mmRc);
    return mmRc == 0 ? TEST_PASS : TEST_FAIL;
}

// #982: THE PLAYER'S PATH AGAINST THE DEFAULT GOLDEN. Driven only by the
// GoldenSeedDigestPlayerPath row, which runs WITHOUT RSBS_DISABLE_OTR_INIT and
// compares this digest with tests/golden/seed-digest-default.txt (the pinned seed
// of rando-determinism, at the shipped profile). The golden is written by the
// headless harness; this generates the same seed the way a player does -- the full
// OTR bring-up, GenerateRandomizer(seed) on the Generate button's worker thread,
// then OoT_RunPairedCreationEvent -- and writes the same fields with the same
// writers. A difference is a finding about the two paths, never a re-pin, which is
// why the row sits outside REDSHIP_GOLDEN_DIGESTS. Needs a display and a mounted
// soh.o2r like rando-gen-full-init, so `--test all` skips it.
TestResult Test_RandoPlayerPathDigest(void) {
    printf("[TEST] rando-player-path-digest: the Generate button's worker thread and the creation event, digested "
           "(#982)\n");
    DigestOutHandRunReminder handRun{ "rando-player-path-digest", false };
    const char* digestOut = DigestOut_Resolve("rando-player-path-digest", &handRun.noticed); // NULL => stdout

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    // rando-gen-full-init's precondition, for its reason: with no archive the
    // un-masked bring-up's synchronous audio load never returns.
    const std::string sohArchive = Ship::Context::LocateFileAcrossAppDirs("soh.o2r");
    if (!std::filesystem::exists(sohArchive)) {
        printf("[TEST] FAIL: no soh.o2r resolvable (tried '%s'); the full OTR bring-up needs a mounted archive\n",
               sohArchive.c_str());
        return TEST_FAIL;
    }
    if (std::getenv("RSBS_DISABLE_OTR_INIT") != nullptr) {
        printf("[TEST] FAIL: RSBS_DISABLE_OTR_INIT is set, so this would digest the headless bring-up again, not a "
               "player's\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    const int rc = MM_Rando_HeadlessPlayerPathDigest("RSBSUNIFIED1", digestOut);
    Rando_HeadlessFullInitTeardown();
    printf("[TEST] %s: player-path digest rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1044: THE SEED PACKAGE'S RANDO-TIER LOCKS. Generate completes the paired world,
// writes it as Randomizer/<seed>-<fingerprint>.rsbs-seed.zip and stages it; file
// creation binds the staged package and never fills (src/common/seed_package.h).
//
// The package's path and a report path come from the environment, set by the
// rows' CMake drivers: RSBS_SEED_PACKAGE_PATH and RSBS_SEED_PACKAGE_REPORT.
static const char* SeedPackageEnv(const char* name) {
    const char* v = std::getenv(name);
    if (v == nullptr || v[0] == '\0') {
        printf("[TEST] FAIL: %s is unset; this dispatch is driven by its CMake row, which sets it\n", name);
        return nullptr;
    }
    return v;
}

// The headless bring-up the RSBS_DISABLE_OTR_INIT rows share.
static bool SeedPackageHeadlessBringUp(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return false;
    }
    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);
    return true;
}

// The full OTR bring-up the player's-path rows share (rando-player-path-digest's
// precondition and refusal, for its reason).
static bool SeedPackageFullBringUp(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return false;
    }
    const std::string sohArchive = Ship::Context::LocateFileAcrossAppDirs("soh.o2r");
    if (!std::filesystem::exists(sohArchive)) {
        printf("[TEST] FAIL: no soh.o2r resolvable (tried '%s'); the full OTR bring-up needs a mounted archive\n",
               sohArchive.c_str());
        return false;
    }
    if (std::getenv("RSBS_DISABLE_OTR_INIT") != nullptr) {
        printf("[TEST] FAIL: RSBS_DISABLE_OTR_INIT is set, so this would run the headless bring-up, not a player's\n");
        return false;
    }
    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);
    return true;
}

// SeedPackageRoundTrip, process 1 (CMake/CheckSeedPackageRoundTrip.cmake).
TestResult Test_SeedPackageWrite(void) {
    printf("[TEST] seed-package-write: Generate completes a paired world and writes its seed package (#1044)\n");
    const char* pkg = SeedPackageEnv("RSBS_SEED_PACKAGE_PATH");
    const char* report = SeedPackageEnv("RSBS_SEED_PACKAGE_REPORT");
    if (pkg == nullptr || report == nullptr || !SeedPackageHeadlessBringUp()) {
        return TEST_FAIL;
    }
    const int rc = MM_SeedPackage_TestWrite("RSBSUNIFIED1", pkg, report);
    printf("[TEST] %s: seed package write rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// SeedPackageRoundTrip, process 2 (CMake/CheckSeedPackageRoundTrip.cmake).
TestResult Test_SeedPackageLoad(void) {
    printf("[TEST] seed-package-load: a process that never generated loads the seed package (#1044)\n");
    const char* pkg = SeedPackageEnv("RSBS_SEED_PACKAGE_PATH");
    const char* report = SeedPackageEnv("RSBS_SEED_PACKAGE_REPORT");
    if (pkg == nullptr || report == nullptr || !SeedPackageHeadlessBringUp()) {
        return TEST_FAIL;
    }
    const int rc = MM_SeedPackage_TestLoad(pkg, report);
    printf("[TEST] %s: seed package load rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// SeedPackageCVarsCannotMoveWorld.
TestResult Test_SeedPackageCVarsFrozen(void) {
    printf("[TEST] seed-package-cvars-frozen: settings changed between Generate and file creation do not reach the "
           "world (#1044)\n");
    if (!SeedPackageHeadlessBringUp()) {
        return TEST_FAIL;
    }
    const std::filesystem::path dir = rsbs::test::ScratchDir("rsbs-seed-package-cvars");
    const int rc = MM_SeedPackage_TestCVarsFrozen("RSBSUNIFIED1", dir.string().c_str());
    printf("[TEST] %s: seed package cvars frozen rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// SongPoolOverCapacity (#1542 S3): the shared song pool's capacity refusal through
// Generate's completion; song-pool-creation-agrees' bring-up.
extern "C" int MM_SeedPackage_TestSongPoolOverCapacity(const char* seed);
TestResult Test_SongPoolOverCapacity(void) {
    printf("[TEST] song-pool-over-capacity: more songs than the song checks they may use are refused before any "
           "attempt with OoTMM's sentence, and the identity is retracted; 23 songs for 23 creates (#1542)\n");
    if (!SeedPackageHeadlessBringUp()) {
        return TEST_FAIL;
    }
    const int rc = MM_SeedPackage_TestSongPoolOverCapacity("RSBSSONGPOOLCAP");
    printf("[TEST] %s: song pool over capacity rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// SongPoolCreationAgrees (#1542 review): seed-package-cvars-frozen's bring-up.
TestResult Test_SongPoolCreationAgrees(void) {
    printf("[TEST] song-pool-creation-agrees: Majora's Mask's half follows Ocarina of Time's Shuffle Songs as frozen "
           "at Generate, at Generate's completion and at a file creation's, with both keys moved since (#1542)\n");
    if (!SeedPackageHeadlessBringUp()) {
        return TEST_FAIL;
    }
    const std::filesystem::path dir = rsbs::test::ScratchDir("rsbs-song-pool-creation");
    const int rc = MM_SeedPackage_TestSongsFrozenAtCreation("RSBSSONGPOOL1", dir.string().c_str());
    printf("[TEST] %s: song pool creation agrees rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// GoldenSeedDigestPackagePath, process 1 (CheckGoldenDigest.cmake's PRE_DISPATCH).
TestResult Test_SeedPackageGoldenWrite(void) {
    printf("[TEST] seed-package-golden-write: the player's Generate writes the seed package (#1044)\n");
    const char* pkg = SeedPackageEnv("RSBS_SEED_PACKAGE_PATH");
    if (pkg == nullptr || !SeedPackageFullBringUp()) {
        return TEST_FAIL;
    }
    const int rc = MM_SeedPackage_TestGoldenWrite("RSBSUNIFIED1", pkg);
    Rando_HeadlessFullInitTeardown();
    printf("[TEST] %s: seed package golden write rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// GoldenSeedDigestPackagePath, process 2: the digest CheckGoldenDigest compares.
TestResult Test_SeedPackageGoldenCreate(void) {
    printf("[TEST] seed-package-golden-create: a file created from a loaded seed package, digested (#1044)\n");
    DigestOutHandRunReminder handRun{ "seed-package-golden-create", false };
    const char* digestOut = DigestOut_Resolve("seed-package-golden-create", &handRun.noticed); // NULL => stdout
    const char* pkg = SeedPackageEnv("RSBS_SEED_PACKAGE_PATH");
    if (pkg == nullptr || !SeedPackageFullBringUp()) {
        return TEST_FAIL;
    }
    const int rc = MM_SeedPackage_TestGoldenCreate(pkg, digestOut);
    Rando_HeadlessFullInitTeardown();
    printf("[TEST] %s: seed package golden create rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1231: DEBUG SEEDS WITH FORCED PLACEMENTS. RSBS_FORCE_PLACEMENTS names the rows,
// comma-separated, each `<host game>:<check>=<origin game>:<item>`, where a game is
// `oot` or `mm` and a check or item is its describer name (the spoiler's) or `#<id>`:
//   oot:KF Mido Top Left Chest=mm:Sonata of Awakening,oot:KF Mido Top Right Chest=mm:Deku Mask
// The seed is RSBS_DEBUG_SEED (default RSBSMIDOSDEBUG); the package goes to
// RSBS_SEED_PACKAGE_PATH when set (that is how a debug seed is made: see
// docs/playtest-fixtures/midos-house-sonata-deku/README.md), else to a scratch dir.
// The world is the headless Generate's (seed-package-write's) with the rows pinned
// by Combo_Logic_TestSetForcedPlacements; the row asserts the fill PROVED the GOAL
// and that every cross-game row is in the crossing store on its host.
//
// #1286: REPLAYING A WORLD AS IT WAS MADE. RSBS_FORCE_PLACEMENTS=none pins no row,
// so RSBS_DEBUG_SEED under a profile in RSBS_DIAG_CVARS is created exactly as the
// player's Generate created it, through the production completion (hint creation
// included), and can be timed: an operator's slow creation replays from its seed
// string and settings alone. Unset still refuses, so a row that forgets the
// variable cannot quietly run unforced. Every run prints two measurement lines (the
// ladder attempt, the fill's rounds against the round budget, the fill's and the
// completion's wall time; then the rules fingerprint and each game's pool rows);
// RSBS_DEBUG_SEED_ROUND_CEILING_PERCENT=<p> makes the first an assertion: the
// rounds the whole ladder charged must be at most p% of the per-attempt round
// budget (the CreationHeavyProfileBudget row's "with room").
// RSBS_DEBUG_SEED_MIN_POOL_ROWS=<oot>,<mm> makes the second one: each game's pool
// must be at least that many rows, so the profile provably took effect.
//
// RSBS_DEBUG_SEED_EXPECT_REFUSAL=<status> turns the row round: the creation must be
// REFUSED with that Combo_Logic_StatusName, on the first ladder attempt and after at
// most one batch attempt (settings no seed can serve are refused, not ground through). It
// completes as the file select does, and reads back the one toast a player would see.
static bool DebugSeedParseGame(const std::string& text, uint8_t* out) {
    if (text == "oot" || text == "OoT" || text == "OOT") {
        *out = (uint8_t)GAME_OOT;
        return true;
    }
    if (text == "mm" || text == "MM") {
        *out = (uint8_t)GAME_MM;
        return true;
    }
    return false;
}

static bool DebugSeedParseCheck(uint8_t game, const std::string& text, uint16_t* out) {
    if (!text.empty() && text[0] == '#') {
        *out = (uint16_t)strtoul(text.c_str() + 1, nullptr, 10);
        return *out != 0;
    }
    int found = 0;
    for (uint32_t c = 1; c < 0x10000u; ++c) {
        const char* name = Combo_DescribeCheckName(game, (uint16_t)c);
        if (name != nullptr && text == name) {
            *out = (uint16_t)c;
            ++found;
        }
    }
    if (found > 1) {
        printf("[TEST] FAIL: check name '%s' names %d checks; use #<id>\n", text.c_str(), found);
    }
    if (found == 0) {
        printf("[TEST] FAIL: no %s check is named '%s'; checks whose name contains it:\n", Game_ToString((GameId)game),
               text.c_str());
        for (uint32_t c = 1; c < 0x10000u; ++c) {
            const char* name = Combo_DescribeCheckName(game, (uint16_t)c);
            if (name != nullptr && strstr(name, text.c_str()) != nullptr) {
                printf("[TEST]   #%u '%s'\n", (unsigned)c, name);
            }
        }
    }
    return found == 1;
}

static bool DebugSeedParseItem(uint8_t game, const std::string& text, SharedItem* out) {
    memset(out, 0, sizeof(*out));
    if (!text.empty() && text[0] == '#') {
        out->originGame = game;
        out->id = (uint16_t)strtoul(text.c_str() + 1, nullptr, 10);
        return out->id != 0;
    }
    if (!Combo_GetForeignItemByNameFor(game, text.c_str(), out)) {
        printf("[TEST] FAIL: no %s item is named '%s'\n", Game_ToString((GameId)game), text.c_str());
        return false;
    }
    return true;
}

static int DebugSeedParseSpec(const char* spec, ComboLogicForcedPlacement* out, int cap) {
    int n = 0;
    std::string rest(spec);
    while (!rest.empty()) {
        const size_t comma = rest.find(',');
        const std::string row = rest.substr(0, comma);
        rest = (comma == std::string::npos) ? std::string() : rest.substr(comma + 1);
        const size_t eq = row.find('=');
        const size_t c1 = row.find(':');
        const size_t c2 = (eq == std::string::npos) ? std::string::npos : row.find(':', eq);
        if (eq == std::string::npos || c1 == std::string::npos || c1 > eq || c2 == std::string::npos || n >= cap) {
            printf("[TEST] FAIL: RSBS_FORCE_PLACEMENTS row '%s' is not <game>:<check>=<game>:<item> (or > %d rows)\n",
                   row.c_str(), cap);
            return -1;
        }
        ComboLogicForcedPlacement p;
        memset(&p, 0, sizeof(p));
        uint8_t itemGame = 0;
        if (!DebugSeedParseGame(row.substr(0, c1), &p.hostGame) ||
            !DebugSeedParseCheck(p.hostGame, row.substr(c1 + 1, eq - c1 - 1), &p.hostCheck) ||
            !DebugSeedParseGame(row.substr(eq + 1, c2 - eq - 1), &itemGame) ||
            !DebugSeedParseItem(itemGame, row.substr(c2 + 1), &p.item)) {
            printf("[TEST] FAIL: RSBS_FORCE_PLACEMENTS row '%s' names an unknown game, check or item\n", row.c_str());
            return -1;
        }
        printf("[TEST] forced: %s check %u ('%s') <- %s item %u ('%s')\n", Game_ToString((GameId)p.hostGame),
               (unsigned)p.hostCheck, Combo_DescribeCheckName(p.hostGame, p.hostCheck),
               Game_ToString((GameId)p.item.originGame), (unsigned)p.item.id, Combo_DescribeItemName(p.item));
        out[n++] = p;
    }
    return n;
}

TestResult Test_DebugSeedForcedPlacements(void) {
    printf("[TEST] debug-seed-forced-placements: a paired seed with pinned placements, proved and packaged (#1231)\n");
    const char* spec = SeedPackageEnv("RSBS_FORCE_PLACEMENTS");
    const char* seedEnv = std::getenv("RSBS_DEBUG_SEED");
    const std::string seed = (seedEnv != nullptr && seedEnv[0] != '\0') ? seedEnv : "RSBSMIDOSDEBUG";
    const std::filesystem::path dir = rsbs::test::ScratchDir("rsbs-debug-seed");
    const char* pkgEnv = std::getenv("RSBS_SEED_PACKAGE_PATH");
    const std::string pkg =
        (pkgEnv != nullptr && pkgEnv[0] != '\0') ? std::string(pkgEnv) : (dir / "debug-seed.rsbs-seed.zip").string();
    const std::string report = (dir / "debug-seed-report.txt").string();
    if (spec == nullptr || !SeedPackageHeadlessBringUp()) {
        return TEST_FAIL;
    }
    const char* ceilingEnv = std::getenv("RSBS_DEBUG_SEED_ROUND_CEILING_PERCENT");
    const unsigned long ceilingPercent =
        (ceilingEnv != nullptr && ceilingEnv[0] != '\0') ? strtoul(ceilingEnv, nullptr, 10) : 0ul;
    if (ceilingEnv != nullptr && ceilingEnv[0] != '\0' && (ceilingPercent == 0ul || ceilingPercent > 100ul)) {
        printf("[TEST] FAIL: RSBS_DEBUG_SEED_ROUND_CEILING_PERCENT='%s' is not a percent from 1 to 100\n", ceilingEnv);
        return TEST_FAIL;
    }
    // #1286: RSBS_DEBUG_SEED_MIN_POOL_ROWS=<oot>,<mm> anchors a replay to its
    // profile: each game's pool (the rows the single bag was handed) must be at
    // least that many, so a renamed or ignored setting that lightens the world
    // fails the row instead of quietly measuring a lighter one.
    const char* minRowsEnv = std::getenv("RSBS_DEBUG_SEED_MIN_POOL_ROWS");
    unsigned long minRowsOoT = 0ul;
    unsigned long minRowsMM = 0ul;
    if (minRowsEnv != nullptr && minRowsEnv[0] != '\0') {
        char* end = nullptr;
        minRowsOoT = strtoul(minRowsEnv, &end, 10);
        if (end != nullptr && *end == ',') {
            minRowsMM = strtoul(end + 1, &end, 10);
        }
        if (end == nullptr || *end != '\0' || minRowsOoT == 0ul || minRowsMM == 0ul) {
            printf("[TEST] FAIL: RSBS_DEBUG_SEED_MIN_POOL_ROWS='%s' is not <OoT rows>,<MM rows>\n", minRowsEnv);
            return TEST_FAIL;
        }
    }
    ComboLogicForcedPlacement rows[RSBS_COMBO_LOGIC_FORCED_CAP];
    // #1286: "none" is the explicit zero-row replay (the comment above).
    const bool replay = strcmp(spec, "none") == 0;
    const int count = replay ? 0 : DebugSeedParseSpec(spec, rows, RSBS_COMBO_LOGIC_FORCED_CAP);
    if (replay ? Combo_Logic_TestSetForcedPlacements(nullptr, 0) != 0
               : (count <= 0 || Combo_Logic_TestSetForcedPlacements(rows, count) != count)) {
        return TEST_FAIL;
    }
    const char* refusalEnv = std::getenv("RSBS_DEBUG_SEED_EXPECT_REFUSAL");
    if (refusalEnv != nullptr && refusalEnv[0] != '\0') {
        OoT_Notification_RecordForTest(1);
        const int made = MM_SeedPackage_TestGenerate(seed.c_str());
        Combo_Logic_TestSetForcedPlacements(nullptr, 0);
        const ComboSingleBagReport* refused = Combo_SingleBag_LastReport();
        const char* status = Combo_Logic_StatusName(refused->status);
        char toast[160] = "";
        const int toasts = OoT_Notification_EmittedCountForTest();
        OoT_Notification_EmittedAtForTest(toasts - 1, toast, sizeof(toast));
        OoT_Notification_RecordForTest(0);
        const bool first =
            made < 0 && strcmp(status, refusalEnv) == 0 && refused->ladderAttempt == 0 && refused->fill.attempts <= 1;
        // No new seed helps here, so the player must not be told to try one.
        const bool told = toasts == 1 && strncmp(toast, "Not generated: ", 15) == 0 &&
                          strstr(toast, "new seed") == nullptr && toast[15] != '\0';
        printf("[TEST] %s: debug seed '%s' returned %d with '%s' on ladder attempt %d after %d batch attempt(s) and "
               "%d round(s), and %d toast(s), the last '%s'; expected a refusal with '%s' on the first attempt and "
               "one toast that names the reason\n",
               first && told ? "PASS" : "FAIL", seed.c_str(), made, status, refused->ladderAttempt + 1,
               refused->fill.attempts, refused->fill.rounds, toasts, toast, refusalEnv);
        return first && told ? TEST_PASS : TEST_FAIL;
    }
    const int rc = MM_SeedPackage_TestWrite(seed.c_str(), pkg.c_str(), report.c_str());
    Combo_Logic_TestSetForcedPlacements(nullptr, 0);
    if (rc != 0) {
        printf("[TEST] FAIL: generating and packaging seed '%s' returned %d\n", seed.c_str(), rc);
        return TEST_FAIL;
    }
    int failures = 0;
    // #1600 step 7 review: the package carries its world's digest whatever
    // RSBS_DIAG_CVARS names; a golden profile's key check is no part of Generate.
    const char* packageDigest = nullptr;
    if (OoT_PairedGen_CompletedWorld(nullptr, nullptr, &packageDigest, nullptr, nullptr, nullptr) != 1 ||
        packageDigest == nullptr || packageDigest[0] == '\0') {
        printf("[TEST] FAIL: the completed world of seed '%s' carries no digest\n", seed.c_str());
        failures++;
    }
    const ComboSingleBagReport* bag = Combo_SingleBag_LastReport();
    if (bag->status != RSBS_COMBO_LOGIC_OK || !bag->fill.goalProven) {
        printf("[TEST] FAIL: the single-bag fill did not prove the GOAL (status %s, goalProven %d)\n",
               Combo_Logic_StatusName(bag->status), bag->fill.goalProven ? 1 : 0);
        failures++;
    }
    // #1286: THE MEASUREMENT, read off the creation that just completed. The ladder's
    // charge is every round every attempt ran (combo_single_bag.c), so a world that
    // climbed a rung counts the dead end's rounds too; the completion's wall time is
    // the second progress session's (Generate's completion), hint creation included.
    {
        const uint32_t perAttempt = Combo_GenBudget_RoundsPerAttempt(0);
        const uint32_t total = Combo_GenBudget_TotalRounds();
        const uint32_t charged = Combo_GenBudget_RoundsCharged();
        const uint64_t usedPercent = perAttempt > 0u ? ((uint64_t)charged * 100u) / (uint64_t)perAttempt : 0u;
        printf("[TEST] measurement: seed '%s' created on ladder attempt %d; its fill ran %d round(s) in %d batch "
               "attempt(s) in %ums; the ladder charged %u round(s), %u%% of the %u-round per-attempt budget and of "
               "the %u-round total %u%%; the completion took %ums wall\n",
               seed.c_str(), bag->ladderAttempt + 1, bag->fill.rounds, bag->fill.attempts, (unsigned)bag->wallMs,
               (unsigned)charged, (unsigned)usedPercent, (unsigned)perAttempt, (unsigned)total,
               total > 0u ? (unsigned)(((uint64_t)charged * 100u) / (uint64_t)total) : 0u,
               (unsigned)Combo_GenProgress_Current()->elapsedMs);
        if (ceilingPercent > 0ul && (charged == 0u || usedPercent > (uint64_t)ceilingPercent)) {
            printf("[TEST] FAIL: the creation charged %u round(s), %u%% of the %u-round per-attempt budget; this row "
                   "allows at most %lu%% (RSBS_DEBUG_SEED_ROUND_CEILING_PERCENT)\n",
                   (unsigned)charged, (unsigned)usedPercent, (unsigned)perAttempt, ceilingPercent);
            failures++;
        }
        // The world's size, so the measurement names what it measured: the pair's
        // rules fingerprint and the pool rows each game handed the fill.
        printf("[TEST] measurement: rules fingerprint %08X; the fill was handed %d OoT + %d MM pool row(s) and "
               "composed a %d-row bag\n",
               (unsigned)gComboCtx.comboSettingsHash, bag->ootRows, bag->mmRows, bag->bagCount);
        const unsigned long ootRows = bag->ootRows > 0 ? (unsigned long)bag->ootRows : 0ul;
        const unsigned long mmRows = bag->mmRows > 0 ? (unsigned long)bag->mmRows : 0ul;
        if (minRowsOoT > 0ul && (ootRows < minRowsOoT || mmRows < minRowsMM)) {
            printf("[TEST] FAIL: the profile did not take effect: the fill was handed %lu OoT + %lu MM pool row(s); "
                   "this row requires at least %lu + %lu (RSBS_DEBUG_SEED_MIN_POOL_ROWS)\n",
                   ootRows, mmRows, minRowsOoT, minRowsMM);
            failures++;
        }
    }
    // The pair's Deku Stick and Nut Bags may add no pool row the floor above can see, so a profile that names
    // one is held to the frozen record instead: a renamed key would create the world without the bag (#2004).
    const char* const profileEnv = std::getenv("RSBS_DIAG_CVARS");
    const std::string profile = profileEnv != nullptr ? profileEnv : "";
    if ((profile.find("gRandoSettings.ShuffleDekuStickBag=1") != std::string::npos && !Combo_ComboStickBagShuffled()) ||
        (profile.find("gRandoSettings.ShuffleDekuNutBag=1") != std::string::npos && !Combo_ComboNutBagShuffled())) {
        printf("[TEST] FAIL: the profile did not take effect: it shuffles the pair's stick or nut bag, and the frozen "
               "record says stick %d, nut %d\n",
               Combo_ComboStickBagShuffled() ? 1 : 0, Combo_ComboNutBagShuffled() ? 1 : 0);
        failures++;
    }
    for (int i = 0; i < count; ++i) {
        if (rows[i].hostGame == rows[i].item.originGame) {
            continue; // an own-game row is the engine's placement, not a crossing
        }
        const SharedItem* held = Combo_Crossings_Lookup((GameId)rows[i].hostGame, rows[i].hostCheck);
        if (held == nullptr || held->originGame != rows[i].item.originGame || held->id != rows[i].item.id) {
            printf("[TEST] FAIL: %s check %u holds %s, not %s item %u\n", Game_ToString((GameId)rows[i].hostGame),
                   (unsigned)rows[i].hostCheck, held == nullptr ? "no crossing" : Combo_DescribeItemName(*held),
                   Game_ToString((GameId)rows[i].item.originGame), (unsigned)rows[i].item.id);
            failures++;
        }
    }
    printf("[TEST] %s: debug seed '%s' -> %s (%d forced row(s), %d failure(s))\n", failures == 0 ? "PASS" : "FAIL",
           seed.c_str(), pkg.c_str(), count, failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// #681 review, re-aimed by ADR 0010 increment 3 (lane K11): THE ARMED CAPABILITY
// ROWS, PINNED. Driven only by the GoldenSeedDigestArmedCaps golden row
// (CMake/SingleExecutable.cmake, REDSHIP_GOLDEN_DIGESTS), which compares the
// digest this writes against tests/golden/seed-digest-armed-caps.txt.
//
// WHY IT EXISTS. The other goldens run the shipped profile, which arms no
// give-capability family (every family's MM option defaults off), so MM's
// capability rows (souls, ocarina buttons, swim, clocks) never reach a pinned
// world. This dispatch generates the SAME seed as rando-determinism with all four
// families armed through MM's own option CVars.
//
// WHAT IT PINS NOW. It used to pin the REVERSE overlay pass's table under the
// armed draw; that pass is retired (items leave origin pools). Under one bag a
// capability family's arming decides whether its rows ENTER THE BAG (REQUIRED, so
// they may cross) or stay CONFINED at home, so the pin is the composed bag over
// OoT's deferred general-pass pool and MM's pool under the frozen armed profile:
// per-game disposition counts, how many bag rows need a capability, and an FNV
// digest of the bag's rows in order. A reorder of the capability rows, an arming
// rule change or a pool change moves it.
//
// WHY THE FILL IS NOT RUN. The bag is decided before any fill, and the armed MM
// profile's bag is large enough that a fill would ride the per-attempt wall clock
// — a golden must not. The MM-side fields stay pinned by the other goldens.
extern "C" {
int OoT_ComboLogic_ExportPool(int source, uint16_t* outItems, uint16_t* outHosts, uint16_t* outFlags, int cap);
uint32_t OoT_ComboLogic_ConfinementArmed(void);
int MM_ComboLogic_TestPairedPool(uint16_t* outItems, uint16_t* outFlags, int cap);
void MM_Rando_InitCore(void);
uint16_t OoT_ComboLogic_StartingHealth(void);
uint16_t MM_ComboLogic_StartingHealth(void);
uint32_t Combo_SingleBag_TrimSeed(void);
}

TestResult Test_RandoArmedCapsDigest(void) {
    printf("[TEST] rando-armed-caps-digest: the composed bag with every give-capability family armed (#681, lane "
           "K11)\n");
    DigestOutHandRunReminder handRun{ "rando-armed-caps-digest", false };                   // #710
    const char* digestOut = DigestOut_Resolve("rando-armed-caps-digest", &handRun.noticed); // NULL => stdout

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    // MM's own option CVars, by name (the StaticData rows' "gRando.Options.<id>"
    // keys) - the same surface the combo pane writes. Souls need BOTH shuffles
    // (MM_Rando_PublishProfileGiveCaps); concrete clocks arm in the RANDOM mode.
    static const char* const kArming[] = {
        "gRando.Options.RO_SHUFFLE_ENEMY_SOULS",     "gRando.Options.RO_SHUFFLE_BOSS_SOULS",
        "gRando.Options.RO_SHUFFLE_OCARINA_BUTTONS", "gRando.Options.RO_SHUFFLE_SWIM",
        "gRando.Options.RO_CLOCK_SHUFFLE",
    };
    for (const char* cvar : kArming) {
        CVarSetInteger(cvar, 1);
    }
    // #1437: Time Progression ships Ascending now, so the RANDOM mode this golden
    // has always pinned (the six concrete clocks, armed by RSBS_GIVECAP_CLOCKS) is
    // named explicitly: the pinned world, its options string and its caps word
    // (000F) are the ones it pinned before. The progressive bit is the other
    // mode's, so "every family" here is every bit but that one.
    static const char* const kClockMode = "gRando.Options.RO_CLOCK_SHUFFLE_PROGRESSIVE";
    CVarSetInteger(kClockMode, 0); // RO_CLOCK_SHUFFLE_RANDOM
    const uint32_t kArmedCaps = RSBS_GIVECAP_ALL_V1 & ~(uint32_t)RSBS_GIVECAP_CLOCKS_PROGRESSIVE;
    // #1369: this golden pins the armed MM profile with every Cross-Game Rule off,
    // the world it pinned before the rules existed. Shared Swim ships ON and would
    // freeze here, where MM shuffles swim (and OoT's swim would be generated
    // shuffled too); its own rows lock that world (SharedSwimRule, -Pairs).
    CVarSetInteger(RSBS_CVAR_COMBO_RANDO_SHARED_SWIM, 0);
    auto clearArming = [&]() {
        for (const char* cvar : kArming) {
            CVarClear(cvar);
        }
        CVarClear(kClockMode);
        CVarClear(RSBS_CVAR_COMBO_RANDO_SHARED_SWIM);
    };

    const int rc = Rando_HeadlessSeedDeterminismDigest("RSBSUNIFIED1", digestOut);
    if (rc != 0) {
        clearArming();
        printf("[TEST] FAIL: armed-profile determinism digest rc=%d\n", rc);
        return TEST_FAIL;
    }
    if (!Combo_ForeignGiveCapsPublished((uint8_t)GAME_MM) || Combo_ForeignGiveCaps((uint8_t)GAME_MM) != kArmedCaps) {
        clearArming();
        printf("[TEST] FAIL: the armed profile published caps=%04X (published=%d); expected every family a RANDOM "
               "clock mode arms (%04X) - this golden would pin a world that is not the armed one\n",
               (unsigned)Combo_ForeignGiveCaps((uint8_t)GAME_MM),
               Combo_ForeignGiveCapsPublished((uint8_t)GAME_MM) ? 1 : 0, (unsigned)kArmedCaps);
        return TEST_FAIL;
    }

    // The two pools the creation would hand the single bag, under the frozen
    // armed profile (the CVars stay set until MM's profile has been resolved).
    MM_Rando_InitCore();
    std::vector<uint16_t> ootItems(8192, 0), ootFlags(8192, 0), mmItems(8192, 0), mmFlags(8192, 0);
    const int ootRows = OoT_ComboLogic_ExportPool(0, ootItems.data(), nullptr, ootFlags.data(), 8192);
    const int mmRows = MM_ComboLogic_TestPairedPool(mmItems.data(), mmFlags.data(), 8192);
    clearArming();
    if (ootRows <= 0 || mmRows <= 0 || ootRows > 8192 || mmRows > 8192) {
        printf("[TEST] FAIL: the pools could not be read (OoT %d, MM %d rows)\n", ootRows, mmRows);
        return TEST_FAIL;
    }
    std::vector<ComboLogicPoolRow> rows;
    for (int i = 0; i < ootRows; i++) {
        ComboLogicPoolRow r;
        memset(&r, 0, sizeof(r));
        r.item.originGame = (uint8_t)GAME_OOT;
        r.item.id = ootItems[(size_t)i];
        r.poolFlags = ootFlags[(size_t)i];
        rows.push_back(r);
    }
    for (int i = 0; i < mmRows; i++) {
        ComboLogicPoolRow r;
        memset(&r, 0, sizeof(r));
        r.item.originGame = (uint8_t)GAME_MM;
        r.item.id = mmItems[(size_t)i];
        r.poolFlags = mmFlags[(size_t)i];
        rows.push_back(r);
    }
    ComboLogicComposeRequest creq;
    memset(&creq, 0, sizeof(creq));
    creq.rows = rows.data();
    creq.rowCount = (int)rows.size();
    creq.armedOoT = OoT_ComboLogic_ConfinementArmed() | Combo_ItemClassArmedFromFrozen((uint8_t)GAME_OOT);
    creq.armedMM = Combo_ItemClassArmedFromFrozen((uint8_t)GAME_MM);
    creq.composeFlags = RSBS_COMBO_COMPOSE_ADMIT_CONFINED_HOME;
    // THE SHARED-QUANTITY TRIM exactly as production composes it
    // (combo_single_bag.c): the identity's trim seed and both frozen starting
    // healths (MM's reads the profile TestPairedPool just resolved into the save).
    creq.trimSeed = Combo_SingleBag_TrimSeed();
    creq.startingHealthOoT = OoT_ComboLogic_StartingHealth();
    creq.startingHealthMM = MM_ComboLogic_StartingHealth();
    std::vector<ComboLogicBagItem> bag((size_t)RSBS_COMBO_LOGIC_BAG_CAP);
    ComboLogicComposeResult cres;
    const int cst = Combo_Logic_ComposeBag(&creq, bag.data(), RSBS_COMBO_LOGIC_BAG_CAP, nullptr, &cres);
    if (cst != RSBS_COMBO_LOGIC_OK) {
        printf("[TEST] FAIL: the armed bag could not be composed (%s)\n", Combo_Logic_StatusName(cst));
        return TEST_FAIL;
    }
    int capabilityRows = 0;
    uint32_t bagDigest = 2166136261u;
    for (int i = 0; i < cres.bagCount; i++) {
        const ComboLogicBagItem& b = bag[(size_t)i];
        if ((Combo_ItemClassArmedBy(b.item) & RSBS_FILL_ARM_GIVECAPS_MASK) != 0u) {
            capabilityRows++;
        }
        const uint8_t bytes[5] = { b.item.originGame, (uint8_t)(b.item.id & 0xFF), (uint8_t)(b.item.id >> 8),
                                   (uint8_t)(b.bagFlags & 0xFF), (uint8_t)(b.bagFlags >> 8) };
        for (uint8_t v : bytes) {
            bagDigest ^= v;
            bagDigest *= 16777619u;
        }
    }
    printf("[TEST] rando-armed-caps-digest: %d bag rows, %d of them need a give capability\n", cres.bagCount,
           capabilityRows);
    if (capabilityRows <= 0) {
        printf("[TEST] FAIL: no armed capability row entered the bag, so this golden would not pin the arming\n");
        return TEST_FAIL;
    }

    FILE* out = stdout;
    bool closeOut = false;
    if (digestOut != nullptr && digestOut[0] != '\0') {
        out = fopen(digestOut, "a"); // APPEND: the OoT half wrote the file first
        if (out == nullptr) {
            printf("[TEST] FAIL: cannot open digest output '%s'\n", digestOut);
            return TEST_FAIL;
        }
        closeOut = true;
    }
    const ComboLogicComposeCounts& o = cres.perGame[GAME_OOT];
    const ComboLogicComposeCounts& m = cres.perGame[GAME_MM];
    fprintf(out,
            "armedGiveCaps=%04X\n"
            "armedOoTPoolRows=%d\n"
            "armedMMPoolRows=%d\n"
            "armedBagRows=%d\n"
            "armedBagCapabilityRows=%d\n"
            "armedBagDigest=%08X\n"
            "armedOoT=req%d/sur%d/conf%d/ren%d/junk%d/trap%d/trim%d\n"
            "armedMM=req%d/sur%d/conf%d/ren%d/junk%d/trap%d/trim%d\n"
            "armedTrimSeed=%08X\n"
            "armedStartingHealth=%04X/%04X\n",
            (unsigned)Combo_ForeignGiveCaps((uint8_t)GAME_MM), ootRows, mmRows, cres.bagCount, capabilityRows,
            bagDigest, o.rows[RSBS_COMBO_COMPOSE_REQUIRED], o.rows[RSBS_COMBO_COMPOSE_SURPLUS],
            o.rows[RSBS_COMBO_COMPOSE_CONFINED], o.rows[RSBS_COMBO_COMPOSE_RENEWABLE], o.rows[RSBS_COMBO_COMPOSE_JUNK],
            o.rows[RSBS_COMBO_COMPOSE_TRAP], o.rows[RSBS_COMBO_COMPOSE_TRIMMED], m.rows[RSBS_COMBO_COMPOSE_REQUIRED],
            m.rows[RSBS_COMBO_COMPOSE_SURPLUS], m.rows[RSBS_COMBO_COMPOSE_CONFINED],
            m.rows[RSBS_COMBO_COMPOSE_RENEWABLE], m.rows[RSBS_COMBO_COMPOSE_JUNK], m.rows[RSBS_COMBO_COMPOSE_TRAP],
            m.rows[RSBS_COMBO_COMPOSE_TRIMMED], creq.trimSeed, (unsigned)creq.startingHealthOoT,
            (unsigned)creq.startingHealthMM);
    if (closeOut) {
        fclose(out);
    }
    printf("[TEST] PASS: armed-profile bag digest written\n");
    return TEST_PASS;
}

// ============================================================================
// ADR 0010 INCREMENT 2 — THE MERGED CREATION EVENT, END TO END (epic #644)
//
// One row, because the increment's claims are about ORDER and they only mean
// anything together. Each numbered leg below is one of the locks the epic's
// deliverable 3 names, and each is written so the failure mode it guards is the
// thing that turns it red — not a paraphrase of it.
//
//   1  the freeze PRECEDES OoT's Fill() (P1; ADR 0009 D2's amendment), observed
//      through the progress surface's phase order rather than inferred from a
//      value being set afterwards
//   2  the values-publishing surface exists and is published by that freeze
//      (ADR 0011 O8)
//   3  creation-time generation runs with MM NEVER BOOTED, authors the MM half
//      and ARMS it, and dispatches MM's generation entry point EXACTLY ONCE
//   4  OoT's in-progress save survives the snapshot bracket BYTE-EXACT — the
//      one thing that can go silently wrong when two games share one
//      gSaveContext buffer (src/common/unified_save.c)
//   5  an arrival with a valid shadow HYDRATES and generates NOTHING (the
//      generation dispatch counter does not move)
//   6  an arrival with a DIVERGENT identity refuses, still does not generate,
//      and does not self-heal the stamp
//   7  the single spoiler artifact carries both halves and both crossing
//      directions (#660)
//   8  the #582 budget numbers are the ruled ones
//   9  #585's join is in force (MM_Rando_Logic_JoinOrderProbe: red before the
//      fix, green after)
//  10  the #582 on-screen progress overlay PAINTS FROM INSIDE the blocking
//      creation call — the one observation that needs both a real window (this
//      tier has one) and a real paired creation (only this row runs one), and
//      the one a display-free row provably cannot make. Four parts: (a) frames
//      are presented from inside the call; (b) the install RE-ARMS after the
//      slots are cleared, which the row forces on purpose; (c) those frames
//      carry ImGui's mouse and keyboard suppression, because they submit the
//      whole SoH menu while the creation's gSaveContext bracket is active; and
//      (d) a GuiWindow registered beside SoH's trackers, and drawn from the same
//      Gui::DrawMenu() loop, saw OoT's save bytes on those frames rather than
//      MM's in-flight world — the property leg 4's post-creation byte compare
//      structurally cannot see
//
// WHY THE `rando` TIER. Every leg downstream of 1 needs a REAL OoT fill: the
// creation event refuses to run without a live pairing identity, and the
// reverse placement pass reads fill results. A ROM-free run would pass legs 3-7
// with empty tables — the same vacuity trap foreign-placement-oot records.
// ============================================================================
extern "C" {
int OoT_RunPairedCreationEvent(int slot);
int MM_Rando_GateCrossGameArrival(void);
void MM_Rando_HydrateCrossGameArrival(int hadFrozenState, int refused);
uint32_t MM_Rando_OnSaveInitDispatchCount(void);
int MM_Rando_Logic_JoinOrderProbe(void);
void MM_Rando_LastPairedSpoilerStats(int* outForward, int* outReverse, int* outIdentityOk);
int Combo_ConsumeFrozenState(const char* gameId, void* saveContext, size_t size);
int Rando_TestCheckPairedSpoilerCrossingHints(const char* path, int* outNamed);
int Rando_TestReloadPairedSpoiler(const char* path, int* outMarked, int* outPairedLoaded, int* outStrippedLoaded,
                                  int* outRefusalToast);
// #582's overlay leg. games/oot/soh/SohGui/CreationProgressOverlay.h documents
// why the probe returns whether it could present rather than asserting it.
int OoT_CreationProgressOverlay_TestPresentOnce(void);
uint32_t OoT_CreationProgressOverlay_TestPresentedFrames(void);
int OoT_CreationProgressOverlay_TestIsArmed(void);
int OoT_CreationProgressOverlay_TestLastFrameSuppressedInput(void);
int OoT_CreationProgressOverlay_TestLastRefusal(void);
int OoT_CreationProgressOverlay_TestInstallSaveObserver(void);
uint32_t OoT_CreationProgressOverlay_TestObservedSaveSignature(void);
uint32_t OoT_CreationProgressOverlay_TestObservedSaveDraws(void);
uint32_t OoT_CreationProgressOverlay_TestObservedBracketedDraws(void);
uint32_t OoT_CreationProgressOverlay_TestObservedMismatchedDraws(void);
// The UNIFIED save buffer (src/common/unified_save.c): one char array both games
// reinterpret through their own layouts. Declared as what it is, because leg 4
// compares it byte for byte and neither game's struct spans all of it.
extern char gSaveContext[];
}

// Leg 1's observable. The progress surface reports a phase at each boundary of
// the creation; recording the order is how "the freeze precedes the fill"
// becomes an assertion instead of a comment.
static uint8_t sCreationPhaseOrder[16];
static int sCreationPhaseCount = 0;

static void CreationPhaseSink(const ComboGenProgress* progress) {
    const int cap = (int)(sizeof(sCreationPhaseOrder) / sizeof(sCreationPhaseOrder[0]));
    // TRANSITIONS, not reports (lane K11): the single-bag fill reports its
    // progress inside RSBS_GENPHASE_MM_FILL about once a second, so a long fill
    // would otherwise spend this fixed array on repeats of one phase and push the
    // PUBLISH record the order legs look for off the end.
    if (progress != NULL && sCreationPhaseCount > 0 &&
        sCreationPhaseOrder[sCreationPhaseCount - 1] == progress->phase) {
        return;
    }
    if (progress != NULL && sCreationPhaseCount < cap) {
        sCreationPhaseOrder[sCreationPhaseCount++] = progress->phase;
    }
}

static int CreationPhaseIndexOf(uint8_t phase) {
    for (int i = 0; i < sCreationPhaseCount; i++) {
        if (sCreationPhaseOrder[i] == phase) {
            return i;
        }
    }
    return -1;
}

/**
 * The operator's 2026-10-28 ruling: the paired-world creation's per-attempt
 * budget is sized to a 60 s floor, not the 30 s one #582 ruled. ROM-free and
 * pure: it reads the pinned constants and the overlay estimate at the reference
 * host scale, and restores the scale override before every return.
 */
TestResult Test_GenBudgetFloor(void) {
    printf("[TEST] gen-budget-floor: the per-attempt budget is the 60 s floor (2500 fill rounds, 5000 per creation)\n");
    const uint32_t roundsPerAttempt = (uint32_t)RSBS_GENBUDGET_ROUNDS_PER_ATTEMPT;
    const uint32_t totalRounds = (uint32_t)RSBS_GENBUDGET_TOTAL_ROUNDS;
    Combo_GenBudget_SetHostScalePercentOverride(100);
    const uint32_t estimateAtReference = Combo_GenBudget_FillBudgetMs(0);
    const uint32_t shippedRounds = Combo_GenBudget_RoundsPerAttempt(0);
    const uint32_t shippedTotal = Combo_GenBudget_TotalRounds();
    Combo_GenBudget_SetHostScalePercentOverride(0);
    printf("[TEST] gen-budget-floor: floor %ums, %u rounds per attempt, %u in total, estimate at scale 100%% %ums, "
           "ceiling %ums\n",
           (unsigned)RSBS_GENBUDGET_FLOOR_MS, roundsPerAttempt, totalRounds, estimateAtReference,
           (unsigned)RSBS_GENBUDGET_CEILING_MS);
    if (roundsPerAttempt != 2500u || shippedRounds != 2500u) {
        printf("[TEST] FAIL: %u / %u fill rounds per attempt, expected 2500 (60 s / 24 ms)\n", roundsPerAttempt,
               shippedRounds);
        return TEST_FAIL;
    }
    if (totalRounds != 5000u || shippedTotal != 5000u) {
        printf("[TEST] FAIL: %u / %u fill rounds per creation, expected 5000 (2 x 2500)\n", totalRounds, shippedTotal);
        return TEST_FAIL;
    }
    if (estimateAtReference < 60000u) {
        printf("[TEST] FAIL: the reference host's per-attempt estimate is %ums, below the 60000 ms floor\n",
               estimateAtReference);
        return TEST_FAIL;
    }
    // The ceiling keeps its 3x headroom over the floor, so the slowest clamped
    // host's estimate is not cut short of the round budget it really spends.
    if ((uint32_t)RSBS_GENBUDGET_CEILING_MS < 3u * (uint32_t)RSBS_GENBUDGET_FLOOR_MS) {
        printf("[TEST] FAIL: the estimate ceiling %ums is under 3x the %ums floor\n",
               (unsigned)RSBS_GENBUDGET_CEILING_MS, (unsigned)RSBS_GENBUDGET_FLOOR_MS);
        return TEST_FAIL;
    }
    printf("[TEST] PASS: gen-budget-floor\n");
    return TEST_PASS;
}

TestResult Test_ComboCreationEvent(void) {
    printf("[TEST] combo-creation-event: the whole paired creation runs at one seam; the arrival hydrates or "
           "refuses (ADR 0010 increment 2, #644)\n");

    auto shipCtx = CreateHarnessStyleContext();
    if (!shipCtx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    // ------------------------------------------------------------------
    // Leg 8 — the #582 budget numbers, asserted BEFORE anything arms an
    // override, so the values under test are the shipped ones.
    // ------------------------------------------------------------------
    {
        const uint32_t scale = Combo_GenBudget_HostScalePercent();
        const uint32_t perAttempt = Combo_GenBudget_FillBudgetMs(0);
        const uint32_t total = Combo_GenBudget_TotalBudgetMs();
        printf("[TEST] budget: host scale %u%%, per-attempt %ums, total %ums\n", scale, perAttempt, total);
        if (scale < 100u || scale > (uint32_t)RSBS_GENBUDGET_MAX_SCALE_PERCENT) {
            printf("[TEST] FAIL: host scale %u%% outside [100, %u]\n", scale,
                   (unsigned)RSBS_GENBUDGET_MAX_SCALE_PERCENT);
            return TEST_FAIL;
        }
        // THE OPERATOR'S FLOOR. "~30 second cap as the floor" is a product
        // decision (#582, 2026-08-04), raised to 60 s by the operator on
        // 2026-10-28 (GenBudgetFloor pins it); a tuning pass that quietly drops below it
        // changes what was ruled, so the number is asserted rather than trusted.
        if (perAttempt < (uint32_t)RSBS_GENBUDGET_FLOOR_MS || perAttempt > (uint32_t)RSBS_GENBUDGET_CEILING_MS) {
            printf("[TEST] FAIL: per-attempt budget %ums outside [%u, %u]\n", perAttempt,
                   (unsigned)RSBS_GENBUDGET_FLOOR_MS, (unsigned)RSBS_GENBUDGET_CEILING_MS);
            return TEST_FAIL;
        }
        if (total != perAttempt * (uint32_t)RSBS_GENBUDGET_TOTAL_MULTIPLIER) {
            printf("[TEST] FAIL: total budget %ums is not %u x the per-attempt budget\n", total,
                   (unsigned)RSBS_GENBUDGET_TOTAL_MULTIPLIER);
            return TEST_FAIL;
        }
        // A slower host must get MORE, never less — the point of calibrating at
        // all. BOTH SIDES OF THE COMPARISON ARE OVERRIDDEN SCALES, which is what
        // makes the monotonicity claim host-independent; the reference side is
        // established FIRST for the same reason.
        //
        // Comparing the 200% override against `perAttempt` — the budget at
        // whatever scale THIS host measured — is what this leg used to do, and it
        // is only true on a host that measures at or below 200%. A GitHub Linux
        // runner measured 300% (per-attempt 90000ms under the 30 s floor), so pinning 200% correctly
        // produced a smaller number and the row failed with "a 2x-slower host got
        // a SMALLER budget" while asserting nothing about the scaling at all. The
        // same runner had passed this row hours earlier; the defect is latent in
        // the assertion, not in the budget code, and a re-run on a faster runner
        // would only have hidden it.
        Combo_GenBudget_SetHostScalePercentOverride(100);
        const uint32_t referenceBudget = Combo_GenBudget_FillBudgetMs(0);
        if (referenceBudget != (uint32_t)RSBS_GENBUDGET_FLOOR_MS) {
            printf("[TEST] FAIL: the reference host did not get exactly the floor (%ums, expected %u)\n",
                   referenceBudget, (unsigned)RSBS_GENBUDGET_FLOOR_MS);
            return TEST_FAIL;
        }
        Combo_GenBudget_SetHostScalePercentOverride(200);
        const uint32_t doubledBudget = Combo_GenBudget_FillBudgetMs(0);
        if (doubledBudget < referenceBudget) {
            printf("[TEST] FAIL: a 2x-slower host got a SMALLER budget (%ums against the reference host's %ums)\n",
                   doubledBudget, referenceBudget);
            return TEST_FAIL;
        }
        // #950: THE STOPS COUNT ROUNDS, and no host input reaches them. The
        // millisecond figures above are the overlay's estimate; the two stops are
        // these, and they must be the pinned constants at every host scale.
        Combo_GenBudget_SetHostScalePercentOverride(100);
        const uint32_t roundsAtReference = Combo_GenBudget_RoundsPerAttempt(0);
        const uint32_t totalAtReference = Combo_GenBudget_TotalRounds();
        Combo_GenBudget_SetHostScalePercentOverride(300);
        const uint32_t roundsAtSlowest = Combo_GenBudget_RoundsPerAttempt(0);
        const uint32_t totalAtSlowest = Combo_GenBudget_TotalRounds();
        Combo_GenBudget_SetHostScalePercentOverride(0);
        printf("[TEST] budget: %u rounds per attempt, %u in total, at host scale 100%% and %u / %u at 300%%\n",
               roundsAtReference, totalAtReference, roundsAtSlowest, totalAtSlowest);
        if (roundsAtReference != (uint32_t)RSBS_GENBUDGET_ROUNDS_PER_ATTEMPT ||
            totalAtReference != (uint32_t)RSBS_GENBUDGET_TOTAL_ROUNDS || roundsAtSlowest != roundsAtReference ||
            totalAtSlowest != totalAtReference ||
            totalAtReference != roundsAtReference * (uint32_t)RSBS_GENBUDGET_TOTAL_MULTIPLIER) {
            printf("[TEST] FAIL: the round budget read the host (%u/%u rounds at 100%%, %u/%u at 300%%; pinned %u/%u) "
                   "- a seed's verdict would depend on the machine (#950)\n",
                   roundsAtReference, totalAtReference, roundsAtSlowest, totalAtSlowest,
                   (unsigned)RSBS_GENBUDGET_ROUNDS_PER_ATTEMPT, (unsigned)RSBS_GENBUDGET_TOTAL_ROUNDS);
            return TEST_FAIL;
        }
        // #950: THE CLOCK IS WALL TIME on every platform. It was C clock(), the
        // process's CPU time under glibc, which does not advance while the
        // thread sleeps; the elapsed display and the timing lines read wall time.
        const uint32_t sleepStartMs = Combo_GenBudget_NowMs();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        const uint32_t sleptMs = Combo_GenBudget_NowMs() - sleepStartMs;
        printf("[TEST] budget clock: a 100 ms sleep read as %u ms\n", sleptMs);
        if (sleptMs < 80u) {
            printf("[TEST] FAIL: the budget clock advanced %u ms across a 100 ms sleep - it is not wall time (#950)\n",
                   sleptMs);
            return TEST_FAIL;
        }
    }

    // ------------------------------------------------------------------
    // Legs 1-2 — a REAL OoT generation, with the phase order recorded.
    // ------------------------------------------------------------------
    sCreationPhaseCount = 0;
    Combo_GenProgress_SetSink(CreationPhaseSink);

    const char* kSeed = "RSBSINC2CREATION";
    int rc = Rando_HeadlessSeedTest(kSeed);
    if (rc != 0) {
        printf("[TEST] FAIL: seed generation rc=%d\n", rc);
        Combo_GenProgress_SetSink(NULL);
        return TEST_FAIL;
    }
    // Leg 7 reads back the spoiler this creation writes. A paired spoiler is
    // never written over another pair's (#564 V23), and a file an earlier build
    // left at this seed's path names whatever identity that build froze, so it
    // goes first (CsbOoTSpoilerPath, tests/test_combo_single_bag.c).
    std::remove(CsbOoTSpoilerPath().c_str());

    const int freezeAt = CreationPhaseIndexOf((uint8_t)RSBS_GENPHASE_FREEZE);
    const int fillAt = CreationPhaseIndexOf((uint8_t)RSBS_GENPHASE_OOT_FILL);
    if (freezeAt < 0 || fillAt < 0 || freezeAt >= fillAt) {
        // THE LOCK P1 IS ABOUT. Before this increment the MM profile digest and
        // the combo record were stamped AFTER Fill() and after the spoiler — a
        // post-hoc receipt of a world already decided, which is exactly why
        // reverse-pool criterion 3 could say "OoT's placement pass cannot read
        // MM's option profile". Ordering is the deliverable, so ordering is the
        // assertion.
        printf("[TEST] FAIL: the creation freeze did not precede OoT's Fill() (freeze idx %d, fill idx %d) — ADR "
               "0009 D2's amendment is what this increment delivers\n",
               freezeAt, fillAt);
        Combo_GenProgress_SetSink(NULL);
        return TEST_FAIL;
    }
    printf("[TEST] freeze precedes Fill() (phase order index %d < %d)\n", freezeAt, fillAt);

    if (!Combo_ComboSettingsFrozen()) {
        printf("[TEST] FAIL: generation did not freeze the combo record\n");
        Combo_GenProgress_SetSink(NULL);
        return TEST_FAIL;
    }
    // ADR 0011 O8's values-publishing surface. "Published" and "arms nothing"
    // are different states, and the narrowing that will consume this depends on
    // telling them apart — so published-ness is what is asserted.
    if (!Combo_ForeignGiveCapsPublished((uint8_t)GAME_MM)) {
        printf("[TEST] FAIL: the freeze published no MM give capabilities — ADR 0011 O8's surface is missing\n");
        Combo_GenProgress_SetSink(NULL);
        return TEST_FAIL;
    }
    printf("[TEST] MM give capabilities published: %04X\n", (unsigned)Combo_ForeignGiveCaps((uint8_t)GAME_MM));

    // ------------------------------------------------------------------
    // Legs 3-4 — the creation event itself, bracketed.
    // ------------------------------------------------------------------
    // A recognisable pattern across the WHOLE unified buffer, so leg 4 catches a
    // restore that is merely "the right size" as well as one that is missing.
    static unsigned char sBefore[OOT_SAVE_CONTEXT_SIZE];
    unsigned char* saveBytes = (unsigned char*)gSaveContext;
    for (size_t i = 0; i < (size_t)OOT_SAVE_CONTEXT_SIZE; i++) {
        saveBytes[i] = (unsigned char)(0xA5u ^ (unsigned char)(i * 31u));
    }
    memcpy(sBefore, saveBytes, sizeof(sBefore));

    const uint32_t dispatchesBeforeCreation = MM_Rando_OnSaveInitDispatchCount();
    sCreationPhaseCount = 0;

    // ------------------------------------------------------------------
    // Leg 10 (#582) — THE OVERLAY ACTUALLY PAINTS DURING THE CREATION.
    //
    // This is the only place in the suite where that can be observed: the leg
    // needs a real Fast3dWindow (this tier has one) AND a real paired creation
    // (this row is the only one that runs one). The self-probe below answers
    // "can this process present a gui-only frame at all" first, so a renderer
    // that cannot (software GL, a backend that declines frames) skips the leg
    // instead of reddening a row about creation.
    //
    // The count is taken AROUND the creation, so what it proves is specifically
    // that frames were pumped from INSIDE the blocking call — which is the whole
    // deliverable, and the thing a green display-free row cannot show.
    //
    // PRESENTED frames, not painter invocations. ComboGenOverlay_PaintCount()
    // counts calls into the painter, every one of which could have bailed at a
    // guard; the presented counter only moves when the whole StartDraw ->
    // EndFrame sequence completed. Asserting the former would have been the
    // vacuous version of this leg.
    const int overlayRendererWorks = OoT_CreationProgressOverlay_TestPresentOnce();
    const uint32_t overlayPresentsBefore = OoT_CreationProgressOverlay_TestPresentedFrames();
    // 10c — WHICH WORLD'S BYTES A PUMPED FRAME'S WIDGETS READ. Registered with the
    // same Gui SoH registers its item and check trackers with, and drawn from the
    // same `for (mGuiWindows)` loop inside Gui::DrawMenu(), so what it records is
    // what a tracker left open across a creation would have read. Leg 4 below
    // cannot see this: it compares gSaveContext AFTER the creation returned, where
    // the seam has already restored OoT's snapshot unconditionally — it stays green
    // with the paint bracket deleted outright.
    const int saveObserverRegistered = OoT_CreationProgressOverlay_TestInstallSaveObserver();
    ComboGenOverlay_Reset();
    printf("[TEST] overlay: this process %s present a gui-only frame\n", overlayRendererWorks ? "CAN" : "canNOT");
    if (overlayRendererWorks && !OoT_CreationProgressOverlay_TestIsArmed()) {
        printf("[TEST] FAIL: the overlay presented a probe frame yet reports itself un-armed (#582)\n");
        return TEST_FAIL;
    }
    // WHY THE SKIP IS NOT A FREE PASS. "This process cannot present" is a legitimate
    // answer on a software-GL or frame-declining box, and the leg below skips for it.
    // It is NOT legitimate when the install ARMED the overlay — the install asked the
    // same questions and said yes — so a refusal from one of the wiring guards is a
    // defect being hidden by a skip. This row was shipped once with a missing
    // render-thread latch: every paint refused OFF_THREAD, the probe answered
    // "canNOT", and leg 10 skipped itself green on a workstation that can present.
    if (!overlayRendererWorks && OoT_CreationProgressOverlay_TestIsArmed()) {
        const int refusal = OoT_CreationProgressOverlay_TestLastRefusal();
        if (refusal != RSBS_GENOVERLAY_REFUSED_WINDOW_CLOSING && refusal != RSBS_GENOVERLAY_REFUSED_NO_RENDER_LOOP &&
            refusal != RSBS_GENOVERLAY_REFUSED_FRAME_DECLINED) {
            printf("[TEST] FAIL: the overlay armed itself — so this process IS presentable — yet the probe frame was "
                   "refused by guard %d, which is a wiring defect and not a headless box (#582)\n",
                   refusal);
            return TEST_FAIL;
        }
        printf("[TEST] overlay: armed, and the probe was declined by the environment (guard %d)\n", refusal);
    }
    // THE INSTALL'S RED HALF. The probe above already installed, so the slots are
    // armed; clearing them here is what a process that installs, tears down and
    // creates again does — and it is what the shipped teardown of
    // test_gen_progress_overlay.c does to the same process-global slots. With the
    // install's old shape (a `gInstalled` once-guard ABOVE the slot writes, with
    // only the thread latch outside it) this clearing was PERMANENT: the creation
    // below would present nothing and leg 10 would go red. The install now either
    // arms all three slots or arms none, so it re-arms here.
    ComboGenOverlay_SetPainter(NULL);
    Combo_GenProgress_SetDisplaySink(NULL);

    const int created = OoT_RunPairedCreationEvent(0);
    // The observer formed its verdict INSIDE each frame (it had to; see
    // OoT_Creation_LiveSaveIsOoTSnapshot). These are its tallies.
    const uint32_t observedSaveDraws = OoT_CreationProgressOverlay_TestObservedSaveDraws();
    const uint32_t observedBracketedDraws = OoT_CreationProgressOverlay_TestObservedBracketedDraws();
    const uint32_t observedMismatchedDraws = OoT_CreationProgressOverlay_TestObservedMismatchedDraws();
    const uint32_t overlayPaints = ComboGenOverlay_PaintCount();
    const uint32_t overlayPresents = OoT_CreationProgressOverlay_TestPresentedFrames() - overlayPresentsBefore;
    const uint32_t dispatchesAfterCreation = MM_Rando_OnSaveInitDispatchCount();
    const uint32_t creationMs = Combo_GenProgress_Current()->elapsedMs;
    Combo_GenProgress_SetSink(NULL);

    if (!created) {
        printf("[TEST] FAIL: the paired creation event failed for the pinned seed\n");
        return TEST_FAIL;
    }
    if (memcmp(sBefore, saveBytes, sizeof(sBefore)) != 0) {
        // gSaveContext is ONE buffer both games reinterpret. If the bracket ever
        // stops restoring it, the file the seam is in the middle of creating is
        // overwritten with MM's world and written to disk that way.
        //
        // WHAT THIS DOES *NOT* COVER, stated because the first cut of #582 claimed
        // it did. The overlay's paint bracket swaps OoT's snapshot in for a frame
        // and MM's bytes back afterwards; only the RESTORE half could ever land
        // here, and only if it were missing entirely — this comparison runs after
        // the creation returned, where the seam restores OoT's snapshot
        // unconditionally anyway. Deleting both of the bracket's memcpys leaves
        // this leg green. Which world a pumped frame's widgets READ is leg 10c's
        // job, and it needed its own observer.
        printf("[TEST] FAIL: the creation event did not restore OoT's gSaveContext byte-exact — MM's world leaked "
               "into the file being created (src/common/unified_save.c)\n");
        return TEST_FAIL;
    }
    // Leg 10's verdict. A renderer that could present a probe frame and then
    // painted nothing across a whole paired creation means the surface is wired
    // to nothing — exactly the state this issue was open for.
    if (overlayRendererWorks) {
        if (overlayPresents == 0) {
            printf("[TEST] FAIL: this process can present a gui-only frame, yet the paired creation PRESENTED %u "
                   "(painter invoked %u times) — the on-screen progress surface is not reached from inside the "
                   "blocking call (#582)\n",
                   (unsigned)overlayPresents, (unsigned)overlayPaints);
            return TEST_FAIL;
        }
        printf("[TEST] overlay: the paired creation PRESENTED %u frames from inside the blocking call (painter "
               "invoked %u times) (#582)\n",
               (unsigned)overlayPresents, (unsigned)overlayPaints);
        // A pumped frame submits SoH's whole menu and every registered GuiWindow
        // (Gui::StartDraw -> DrawMenu) while the creation seam's gSaveContext
        // bracket is active. If input is live on those frames, a click runs a menu
        // handler re-entrantly on the render thread in the middle of the creation.
        // Read from the live io INSIDE the last pumped frame, not from the line
        // that sets it.
        if (!OoT_CreationProgressOverlay_TestLastFrameSuppressedInput()) {
            printf("[TEST] FAIL: the creation's pumped frames accepted input — the whole SoH menu was live and "
                   "clickable during the creation (#582)\n");
            return TEST_FAIL;
        }
        printf("[TEST] overlay: those frames were submitted with mouse and keyboard suppressed, so the menu they "
               "draw is inert\n");
        // 10c's verdict. The observer draws from inside Gui::DrawMenu()'s
        // registered-window loop, which is one statement INSIDE gui->StartDraw() —
        // so this is red unless the gSaveContext bracket wraps the whole
        // StartDraw -> EndFrame sequence. It was not, in the first cut of #582: the
        // bracket wrapped only the overlay's own ImGui draw, and every tracker on
        // the frame read MM's in-flight world as OoT inventory with nothing
        // observing it.
        if (!saveObserverRegistered) {
            printf("[TEST] FAIL: this process presented frames from inside the creation yet the save observer could "
                   "not register — leg 10c cannot be evaluated and must not pass silently (#582)\n");
            return TEST_FAIL;
        }
        if (observedSaveDraws == 0) {
            printf("[TEST] FAIL: %u frames were presented from inside the creation and the registered save observer "
                   "was drawn on NONE of them — the pumped frame does not run Gui::DrawMenu's window loop, so "
                   "nothing here observes what a tracker would read (#582)\n",
                   (unsigned)overlayPresents);
            return TEST_FAIL;
        }
        // NON-VACUITY, and it is not padding. A frame painted outside the creation's
        // bracket (the terminal one is) has no answer to give, so a run whose only
        // observed frames were those would report zero mismatches no matter how
        // wrong the bracket is — which is exactly how the first version of this leg
        // passed under a deliberately mis-placed bracket.
        if (observedBracketedDraws == 0) {
            printf("[TEST] FAIL: the save observer was drawn on %u frames but on NONE of them was the creation's "
                   "gSaveContext bracket active — every answer it gave was vacuous, so leg 10c proved nothing "
                   "(#582)\n",
                   (unsigned)observedSaveDraws);
            return TEST_FAIL;
        }
        if (observedMismatchedDraws != 0) {
            printf("[TEST] FAIL: on %u of %u bracketed frames a widget drawn from Gui::DrawMenu's window loop was "
                   "shown MM's in-flight world (gSaveContext signature %08X) instead of OoT's snapshot — the paint "
                   "bracket does not cover Gui::StartDraw, so SoH's item and check trackers read MM bytes as OoT "
                   "inventory during the creation (#582)\n",
                   (unsigned)observedMismatchedDraws, (unsigned)observedBracketedDraws,
                   (unsigned)OoT_CreationProgressOverlay_TestObservedSaveSignature());
            return TEST_FAIL;
        }
        printf("[TEST] overlay: a GuiWindow registered beside the trackers was drawn on %u frames, %u of them with "
               "the creation bracket active, and was shown OoT's world on every one of those\n",
               (unsigned)observedSaveDraws, (unsigned)observedBracketedDraws);
    } else {
        printf("[TEST] overlay: SKIPPED the paint assertion — this renderer cannot present a gui-only frame here "
               "(the phase channel's stderr leg is the surface in that case)\n");
    }
    if (dispatchesAfterCreation != dispatchesBeforeCreation + 1u) {
        printf("[TEST] FAIL: the creation event dispatched MM generation %u times, expected exactly 1\n",
               (unsigned)(dispatchesAfterCreation - dispatchesBeforeCreation));
        return TEST_FAIL;
    }
    if (!Context_HasFrozenState(GAME_MM)) {
        printf("[TEST] FAIL: the creation event authored no ARMED MM half — the arrival would have nothing to "
               "hydrate\n");
        return TEST_FAIL;
    }
    if (Context_GetFrozenReturnEntrance(GAME_MM) != MM_ENTR_SOUTH_CLOCK_TOWN_0) {
        printf("[TEST] FAIL: the armed MM half's return entrance is %04X, expected South Clock Town\n",
               (unsigned)Context_GetFrozenReturnEntrance(GAME_MM));
        return TEST_FAIL;
    }
    if (CreationPhaseIndexOf((uint8_t)RSBS_GENPHASE_PUBLISH) < 0) {
        printf("[TEST] FAIL: the creation event reported no publish phase — the progress surface is not wired\n");
        return TEST_FAIL;
    }
    // P12's measurement, printed on every run so a cost regression is visible in
    // CI logs before it is a player complaint.
    printf("[TEST] creation event: MM half authored and armed, one generation dispatch, OoT's save intact, %ums\n",
           creationMs);

    // ------------------------------------------------------------------
    // Leg 5 — the arrival HYDRATES and generates nothing.
    // ------------------------------------------------------------------
    {
        const uint32_t before = MM_Rando_OnSaveInitDispatchCount();
        const int refused = MM_Rando_GateCrossGameArrival();
        if (refused) {
            printf("[TEST] FAIL: a healthy pair's arrival was refused\n");
            return TEST_FAIL;
        }
        const int hadFrozenState = Combo_ConsumeFrozenState("mm", gSaveContext, (size_t)MM_SAVE_CONTEXT_SIZE);
        if (!hadFrozenState) {
            printf("[TEST] FAIL: the arrival found no frozen MM half to hydrate\n");
            return TEST_FAIL;
        }
        MM_Rando_HydrateCrossGameArrival(hadFrozenState, refused);
        if (MM_Rando_OnSaveInitDispatchCount() != before) {
            // ADR 0010 increment 2 deletes the arrival's generation dispatch
            // outright. This counter is what keeps it deleted.
            printf("[TEST] FAIL: the arrival DISPATCHED GENERATION — it must hydrate or refuse, never author\n");
            return TEST_FAIL;
        }
        printf("[TEST] arrival: hydrated the frozen MM half, zero generation dispatches\n");
    }

    // ------------------------------------------------------------------
    // Leg 6 — a DIVERGENT identity is refused, still without generating.
    // ------------------------------------------------------------------
    {
        const uint32_t before = MM_Rando_OnSaveInitDispatchCount();
        const uint32_t frozenDigest = gComboCtx.mmProfileDigest;
        const uint32_t divergent = frozenDigest ^ 0x5A5A5A5Au; // "the options changed after creation"
        gComboCtx.mmProfileDigest = divergent;
        const int refused = MM_Rando_GateCrossGameArrival();
        if (!refused) {
            printf("[TEST] FAIL: a divergent MM profile was not refused at the arrival\n");
            gComboCtx.mmProfileDigest = frozenDigest;
            return TEST_FAIL;
        }
        MM_Rando_HydrateCrossGameArrival(/*hadFrozenState=*/0, refused);
        if (MM_Rando_OnSaveInitDispatchCount() != before) {
            printf("[TEST] FAIL: a refused arrival still dispatched generation\n");
            gComboCtx.mmProfileDigest = frozenDigest;
            return TEST_FAIL;
        }
        // NEVER self-healed: overwriting the stamp with the divergent value would
        // make every divergence disappear the instant it was detected.
        if (gComboCtx.mmProfileDigest != divergent) {
            printf("[TEST] FAIL: the refusal rewrote the identity stamp\n");
            return TEST_FAIL;
        }
        gComboCtx.mmProfileDigest = frozenDigest;
        printf("[TEST] arrival: a divergent identity is refused, nothing generated, the stamp untouched\n");
    }

    // ------------------------------------------------------------------
    // Leg 7 — ONE spoiler artifact carrying both halves and both crossing
    // directions (#660). The counts come from the joiner RE-READING the file it
    // wrote, so this asserts what landed on disk rather than what was built.
    // ------------------------------------------------------------------
    {
        int forward = 0;
        int reverse = 0;
        int identityOk = 0;
        MM_Rando_LastPairedSpoilerStats(&forward, &reverse, &identityOk);
        if (!identityOk) {
            printf("[TEST] FAIL: no combined spoiler was written, or its embedded identity is not this pair's "
                   "(#660)\n");
            return TEST_FAIL;
        }
        if (forward == 0 || reverse == 0) {
            // A stable-but-empty section is the vacuity this leg exists to
            // avoid: the counts are what prove the sections describe a world,
            // and the reverse placements appeared in NEITHER old artifact.
            printf("[TEST] FAIL: the spoiler's crossing sections are empty (%d forward, %d reverse)\n", forward,
                   reverse);
            return TEST_FAIL;
        }
        printf("[TEST] spoiler: ONE artifact with both worlds and %d + %d crossings\n", forward, reverse);
    }

    // ------------------------------------------------------------------
    // Leg 9 — #585's join.
    // ------------------------------------------------------------------
    {
        const int probeRc = MM_Rando_Logic_JoinOrderProbe();
        if (probeRc != 0) {
            printf("[TEST] FAIL: the #585 join probe returned %d\n", probeRc);
            return TEST_FAIL;
        }
        printf("[TEST] #585: the fill's reachability traversal joins time states instead of first-visit-wins\n");
    }

    // ------------------------------------------------------------------
    // Leg 11 — a paired world's OoT spoiler is REFUSED as a solo OoT world (PR
    // #743 review). File select re-parses CVAR SpoilerLog when no seed was
    // generated in-process (z_file_choose.c); under the single bag that document
    // holds cover items where MM items cross in and lacks the OoT items that
    // crossed out, so a solo file built from it could not be finished. Last,
    // because the parse replaces the live OoT context.
    // ------------------------------------------------------------------
    {
        std::string relative = CVarGetString("gGeneral.SpoilerLog", "");
        if (relative.rfind("./", 0) == 0) {
            relative = relative.substr(2);
        }
        if (relative.empty()) {
            printf("[TEST] FAIL: the paired creation left no OoT spoiler on record to reload\n");
            return TEST_FAIL;
        }
        const std::string absolute = Ship::Context::GetPathRelativeToAppDirectory(relative.c_str());
        // #575 H3b: the stones of the spoiler the creation WROTE (under its
        // paired-spoiler gate) name a crossing host by the MM item it yields.
        // Before the reload below, which replaces the live OoT context.
        {
            int named = 0;
            const int hintFailures = Rando_TestCheckPairedSpoilerCrossingHints(absolute.c_str(), &named);
            printf("[TEST] spoiler hints: %d entr%s name an OoT crossing host, %d failure(s) (#575 H3b)\n", named,
                   named == 1 ? "y" : "ies", hintFailures);
            if (hintFailures != 0) {
                printf("[TEST] FAIL: the paired world's written spoiler names a crossing host's cover, not the MM "
                       "item it yields, or could not be read (see [rando-hints])\n");
                return TEST_FAIL;
            }
            if (named == 0) {
                printf("[TEST] FAIL: no hint of the written spoiler names a crossing host, so the check proves "
                       "nothing\n");
                return TEST_FAIL;
            }
        }
        int marked = 0;
        int pairedLoaded = -1;
        int strippedLoaded = -1;
        int refusalToast = -1;
        const int reloadRc =
            Rando_TestReloadPairedSpoiler(absolute.c_str(), &marked, &pairedLoaded, &strippedLoaded, &refusalToast);
        printf("[TEST] spoiler reload: rc=%d marked=%d paired-loaded=%d stripped-loaded=%d refusal-toast=%d (%s)\n",
               reloadRc, marked, pairedLoaded, strippedLoaded, refusalToast, absolute.c_str());
        if (reloadRc != 0 || marked != 1) {
            printf("[TEST] FAIL: the paired world's spoiler could not be read back or carries no paired-world "
                   "marker\n");
            return TEST_FAIL;
        }
        if (pairedLoaded != 0) {
            printf("[TEST] FAIL: a paired world's spoiler loaded as a solo OoT world — its crossing hosts hold cover "
                   "items and the OoT items that crossed into Termina are missing from it\n");
            return TEST_FAIL;
        }
        if (strippedLoaded != 1) {
            printf("[TEST] FAIL: the same document without its paired-world markers did not load, so the refusal "
                   "is not what refused it\n");
            return TEST_FAIL;
        }
        if (refusalToast != 1) {
            // The refusal SITE (Context::ParseSpoiler) must queue the emitter's
            // copy (OoT_EmitPairedSpoilerRefusalToast): that copy is what
            // pairing-refusal-toast-fit keeps on screen, and a site emitting its
            // own text would pass that lock unseen.
            printf("[TEST] FAIL: the paired-spoiler refusal did not queue the refusal emitter's toast (see the line "
                   "above)\n");
            return TEST_FAIL;
        }
        printf("[TEST] spoiler reload: the paired world's spoiler is refused as a solo world; unmarked, it loads\n");
    }

    // ------------------------------------------------------------------
    // Leg 12 (#836 P0) — a randomizer file is never CREATED unpaired. The
    // stripped document above loaded as a solo OoT world; a solo spoiler's drop
    // discards the resident pairing stamp (context.cpp), which is what the
    // ComboContext_Init below stands in for. z_sram.c writes the file iff
    // OoT_Creation_AuthorRandoFile returns 1, which is the event's answer. The
    // file select refuses to open a randomizer file with no pairing, so the
    // creation must refuse first: no file, the slot latched, "Not created:".
    // ------------------------------------------------------------------
    {
        const int kSoloSlot = 1;
        ComboContext_Init();
        RsbsSave_ArmSlotOnCreate(kSoloSlot); // what OoT_Sram_InitSave does before the event
        const int soloCreated = OoT_RunPairedCreationEvent(kSoloSlot);
        printf("[TEST] solo-world creation: paired=%d event rc=%d (1 = the file is written) slot writable=%d "
               "reason=%d\n",
               Combo_ForeignPairingActive() ? 1 : 0, soloCreated, RsbsSave_IsSlotWritable(kSoloSlot),
               RsbsSave_GetSlotRefuseReason(kSoloSlot));
        if (soloCreated != 0 || RsbsSave_IsSlotWritable(kSoloSlot) != 0) {
            printf("[TEST] FAIL: a randomizer world with no cross-game pairing was created as a file (#836 P0): the "
                   "file would be born unpaired, and the file select would refuse to open it\n");
            ComboContext_Init();
            RsbsSave_ResetSlotSessionState();
            return TEST_FAIL;
        }
    }

    ComboContext_Init();
    RsbsSave_ResetSlotSessionState();
    printf("[TEST] PASS: one creation event authored both halves; the arrival hydrates or refuses and never "
           "generates\n");
    return TEST_PASS;
}

// #510's REVERSE-pool row (foreign-placement-oot) is RETIRED with the overlay
// pass it locked (ADR 0010 increment 3, D3; lane K11). Its successor is
// combo-single-bag (tests/test_combo_single_bag.c): the crossings are the single
// bag's, placed at the creation event over both real engines, and D5's
// pair-level locks with removal are asserted there.

// Lane C0 reachability lock (#392): MM's 2ship_rando is un-elided and
// actually generates — ShipInit registrars populated the Logic/Regions
// graph, OnFileCreate runs GeneratePools + a logic apply headlessly, and the
// spoiler JSON lands on disk tagged 2S2H_RANDO_SPOILER. Bridge body in
// games/mm/2s2h/mm_rando_gen_test.cpp (extern "C" so MM headers never enter
// this multi-include TU). Needs a display like rando-gen (the shared bring-up
// constructs the Fast3dWindow), so `--test all` skips it.
extern "C" int MM_Rando_HeadlessGenTest(void);

TestResult Test_MMRandoGen(void) {
    printf("[TEST] mm-rando-gen: MM seed generation runs headlessly and writes a tagged spoiler (Lane C0)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_Rando_HeadlessGenTest();
    printf("[TEST] %s: MM rando generation rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// Switch-entry activation lock (#439). MMRandoGen drives the OnSaveInit chain
// directly; this row drives the path a player actually takes — the cold
// gamestate-chain boot a cross-game switch performs, then the real
// MM_Play_ConsumeStartupEntrance consumption point — and additionally locks
// that an EXISTING MM save (vanilla or paired) is never regenerated. Bridge
// body in games/mm/2s2h/mm_rando_gen_test.cpp. Needs a display, same as
// mm-rando-gen, so `--test all` skips it.
extern "C" int MM_Rando_HeadlessPairSwitchEntry(void);

// Attempt-ladder locks (ADR 0010 increment 1.2), bridge bodies in
// games/mm/2s2h/mm_rando_gen_test.cpp. The digest bridge generates the paired
// MM world for a pinned master seed KNOWN to dead-end its first ladder
// attempt, asserts convergence + the provenance record, and writes a world
// digest to RSBS_ATTEMPT_DIGEST_OUT; the MMPairedAttemptDeterminism CTest row
// (CMake/CheckPairedAttemptDeterminism.cmake) runs it twice in two processes
// and diffs. The exhaustion bridge drives a cannot-converge profile through
// the full switch-entry arrival and asserts the loud #533 refusal. Both need
// a display like mm-rando-gen, so `--test all` skips them.
extern "C" int MM_Rando_HeadlessPairedAttemptDigest(const char* outPath);
extern "C" int MM_Rando_HeadlessPairedExhaustion(void);
// #950: the round budget's two locks (host scale, golden seeds); same file, same
// display requirement.
extern "C" int MM_Rando_HeadlessRoundBudgetHostScale(void);
extern "C" int MM_Rando_HeadlessGoldenSeedsRoundBudget(void);
// R6: the critical-renewables rule in two generated All Locations worlds; same
// file, same display requirement.
extern "C" int MM_Rando_HeadlessCriticalRenewables(void);

TestResult Test_MMPairSwitchEntry(void) {
    printf("[TEST] mm-pair-switch-entry: paired MM world activates through the switch-entry path (#439)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_Rando_HeadlessPairSwitchEntry();
    printf("[TEST] %s: switch-entry pairing rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// The combo owns MM's paired start (#879): a paired creation grants MM exactly
// the Ocarina of Time and the Song of Time whatever 2Ship's StartingItems config
// block says, the identity ignores that block, and the Kokiri Sword and the
// Hero's Shield are MM pool items the bag places. Body in
// games/mm/2s2h/mm_paired_start_test.cpp. Needs a generation, like
// mm-pair-switch-entry, so `--test all` skips it.
extern "C" int MM_PairedStart_RunHeadless(void);

TestResult Test_MMPairedStart(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    return MM_PairedStart_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1671 lane B1: under MM's frozen Shuffle Ocarina option the paired start drops
// the Ocarina (it is placed from MM's pool and credited when found), keeps the
// Song of Time and plays New Cycle; the option-off identity never moves. Same
// body file and the same bring-up; `--test all` skips it.
extern "C" int MM_PairedStartShuffleOcarina_RunHeadless(void);

TestResult Test_MMPairedStartShuffleOcarina(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    return MM_PairedStartShuffleOcarina_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1069: under the frozen Shared Song of Time rule MM's paired start drops the
// song (the pair's one copy is a pool item) and the identity list never moves.
// Same body file and the same bring-up; `--test all` skips it.
extern "C" int MM_PairedStartSharedSongTime_RunHeadless(void);

TestResult Test_MMPairedStartSharedSongTime(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    return MM_PairedStartSharedSongTime_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1169 XW5: Ocarina of Time's warp songs as MM items over real paired creations,
// rules off, on through their keys, and shared. Body in
// games/mm/2s2h/mm_warp_songs_mm_test.cpp; mm-paired-start's bring-up; `--test all`
// skips it.
extern "C" int MM_WarpSongsPooled_RunHeadless(void);

TestResult Test_MMWarpSongsPooledOnlyWhenRuleOn(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char xw5PoolArg0[] = "redship";
    static char* xw5PoolArgv[] = { xw5PoolArg0, nullptr };
    InitOTRForMMFirstBoot(1, xw5PoolArgv);

    return MM_WarpSongsPooled_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1169 XW7: the creation's warp-song record over real paired creations (shuffled
// with hints on and off, unshuffled), written at the end of OoT's side of the tail
// from the world it created, and carried by a package. Body in
// games/mm/2s2h/mm_warp_songs_mm_test.cpp; mm-paired-start's bring-up; `--test all`
// skips it.
extern "C" int MM_WarpSongRecordWorld_RunHeadless(void);

TestResult Test_OoTWarpSongRecord(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char xw7RecordArg0[] = "redship";
    static char* xw7RecordArgv[] = { xw7RecordArg0, nullptr };
    InitOTRForMMFirstBoot(1, xw7RecordArgv);

    return MM_WarpSongRecordWorld_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Attempt-ladder convergence + determinism digest (ADR 0010 increment 1.2
// lock (b)). Single-run assertions here; the two-process byte-diff runs via
// the MMPairedAttemptDeterminism row (CMake/CheckPairedAttemptDeterminism
// .cmake), which invokes this same dispatch twice with distinct
// RSBS_ATTEMPT_DIGEST_OUT paths. Needs a display like mm-rando-gen, so
// `--test all` skips it.
TestResult Test_MMPairedAttempt(void) {
    printf("[TEST] mm-paired-attempt: pinned multi-attempt master seed converges deterministically on the ladder "
           "(ADR 0010 inc. 1.2)\n");
    DigestOutHandRunReminder handRun{ "mm-paired-attempt", false };                   // #710
    const char* digestOut = DigestOut_Resolve("mm-paired-attempt", &handRun.noticed); // NULL => stdout

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_Rando_HeadlessPairedAttemptDigest(digestOut);
    printf("[TEST] %s: attempt-ladder digest rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// Attempt-ladder exhaustion surfaces loudly (ADR 0010 increment 1.2 lock (c)):
// a cannot-converge profile must run the bounded ladder dry and refuse
// through the #533 machinery at the arrival — never a silent vanilla Termina.
// Needs a display like mm-rando-gen, so `--test all` skips it.
TestResult Test_MMPairedExhaustion(void) {
    printf("[TEST] mm-paired-exhaustion: an unconvergeable paired profile exhausts the ladder and refuses loudly "
           "(ADR 0010 inc. 1.2)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_Rando_HeadlessPairedExhaustion();
    printf("[TEST] %s: exhaustion surface rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #950: the round budget gives one seed one verdict at every host scale
// (mm-round-budget-host-scale), and every golden seed still creates on its pinned
// attempt inside it (mm-golden-seeds-round-budget). Display like mm-rando-gen, so
// `--test all` skips them.
static TestResult RunRoundBudgetDispatch(const char* name, int (*bridge)(void)) {
    printf("[TEST] %s: the creation's round budget (#950)\n", name);
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);
    const int rc = bridge();
    printf("[TEST] %s: %s rc=%d\n", rc == 0 ? "PASS" : "FAIL", name, rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_MMRoundBudgetHostScale(void) {
    return RunRoundBudgetDispatch("mm-round-budget-host-scale", MM_Rando_HeadlessRoundBudgetHostScale);
}

TestResult Test_MMGoldenSeedsRoundBudget(void) {
    return RunRoundBudgetDispatch("mm-golden-seeds-round-budget", MM_Rando_HeadlessGoldenSeedsRoundBudget);
}

// R6: OoTMM's critical renewables in a real All Locations creation, with MM's
// shops shuffled (the rule acts) and vanilla (it has nothing to do). The same
// harness as the golden rows, so the same dispatch; `--test all` skips it.
TestResult Test_CriticalRenewablesWorld(void) {
    return RunRoundBudgetDispatch("critical-renewables-world", MM_Rando_HeadlessCriticalRenewables);
}

// Non-arrival entry-path arm-state lock (#439 follow-up). MMPairSwitchEntry
// covers the cross-game arrival convergence; this row covers the OTHER paths
// into MM gameplay that the arrival fix does not touch — the file-select LOAD
// re-arm after the boot chain's disarm (the ordering the owl-save reload
// relies on) and the in-session reload (Song of Time / cycle reset / DayTelop)
// that must leave a live rando session's armed hooks alone. Reads arm state
// through S2H::GameHooks::CountForTest<OnFlagSet>. Bridge body in
// games/mm/2s2h/mm_rando_gen_test.cpp. Needs a display, same as mm-rando-gen,
// so `--test all` skips it.
extern "C" int MM_Rando_HeadlessReloadArmState(void);

TestResult Test_MMReloadArmState(void) {
    printf("[TEST] mm-reload-arm-state: IS_RANDO hooks match the save on the non-arrival entry paths (#439)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_Rando_HeadlessReloadArmState();
    printf("[TEST] %s: reload arm-state rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// Moon-crash arm-state lock (the operator-confirmed P0). A moon crash reloads
// the file from flash over gSaveContext.save; ShipSaveInfo (saveType + the whole
// rando block) is a MEMBER of Save, so an in-memory paired world loses its
// randomizer identity and MM silently plays vanilla from then on -- permanently,
// because the next switch-out freezes the vanilla save. Drives the REAL
// Sram_ResetSaveFromMoonCrash and probes arm state through a VB verdict (not a
// hook count, which lags a deferred unregister). Bridge body in
// games/mm/2s2h/mm_rando_gen_test.cpp. Needs a display, same as mm-rando-gen.
extern "C" int MM_Rando_HeadlessMoonCrashArmState(void);

TestResult Test_MMMoonCrashArmState(void) {
    printf("[TEST] mm-moon-crash-arm-state: a moon crash preserves the paired world and its IS_RANDO hooks\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_Rando_HeadlessMoonCrashArmState();
    printf("[TEST] %s: moon-crash arm-state rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// Owl-save arm-state lock (#487). The same class as the moon crash, on the save
// a player performs every cycle: Sram_UpdateWriteToFlashOwlSave re-reads the
// file it just wrote and memcpy's it over gSaveContext, and MM's flash read is a
// no-op stub in single-exe, so the paired world's ShipSaveInfo (saveType + the
// whole rando block) is committed away as zeros. Also covers the file-copy leg
// (func_80147414). Probes arm state through a VB verdict; a hook count is blind
// here in both directions, since nothing re-dispatches OnSaveLoad after the
// readback. Bridge body in games/mm/2s2h/mm_rando_gen_test.cpp. Needs a display,
// same as mm-rando-gen.
extern "C" int MM_Rando_HeadlessOwlSaveArmState(void);

TestResult Test_MMOwlSaveArmState(void) {
    printf("[TEST] mm-owl-save-arm-state: an owl save preserves the paired world and its IS_RANDO hooks\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_Rando_HeadlessOwlSaveArmState();
    printf("[TEST] %s: owl-save arm-state rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_BootMM(void) {
    printf("[TEST] boot-mm: MM-first bring-up prerequisites (#330)\n");
    sTargetGame = GAME_MM;
    sBootComplete = false;

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    // MM-first boots reach the same display-free bring-up through
    // MM_Game_Init -> InitOTRForMMFirstBoot -> OTRGlobals(). Drive it
    // directly (window creation needs a display) and then assert the two
    // things MM_Game_Init needs from it: a live ResourceManager for
    // LoadMMArchives, and MM's resource factories registering against it.
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    if (ctx->GetResourceManager() == nullptr) {
        printf("[TEST] FAIL: ResourceManager is null — LoadMMArchives precondition (#330)\n");
        return TEST_FAIL;
    }

    if (MM_RegisterResourceFactoriesHeadless() != 0) {
        printf("[TEST] FAIL: MM resource factory registration failed\n");
        return TEST_FAIL;
    }

    printf("[TEST] PASS: MM-first bring-up prerequisites satisfied\n");
    return TEST_PASS;
}

// #560 root-cause lock: libultraship's O2rArchive reads ONE shared zip_t with
// no synchronization anywhere (ResourceManager::mMutex guards only the cache
// map). During menu-triggered seed generation, a resource-pool worker and the
// render thread zip_fread the same handle concurrently; both reads come back
// zeroed ("type 0x0, Format 0, Version 0" — the exact logged pair from the
// field crash), both loads return nullptr, and one unchecked consumer AVs. The
// fix is a per-archive-object mutex in the libultraship fork; this row is its
// deterministic regression tripwire. Body in
// src/common/tests/test_zip_contention.c: 4 loader threads over disjoint cold
// slices of real soh.o2r entries + 1 hot reader over cached ones, all through
// the REAL ResourceManager against the archive #562 now mounts in-tier, with a
// single-threaded calibration pass first so a contention failure can only mean
// concurrency.
//
// Display-free (no Fast3dWindow needed): the loads run on this test's own
// threads via LoadResourceProcess — the render thread's exact call shape — so
// concurrency never depends on the resource pool's sizing, and the row runs in
// the display-free redship tier and inside `--test all`.
//
// SKIP (not FAIL) when soh.o2r is unresolvable: the netplay-relay CI job
// re-runs the redship label archive-less ON PURPOSE, as the tier's
// archive-less control (#562). This does not reopen the silent-staging hole —
// the rando-tier RandoGenFullInit row hard-fails on exactly that condition, so
// a staging regression stays loud there while this row reports an honest CTest
// "Skipped" (SKIP_RETURN_CODE 77) instead of a false red.
TestResult Test_ZipContention(void) {
    printf("[TEST] zip-contention: concurrent cold loads from one o2r return intact resources (#560)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    const std::string sohArchive = Ship::Context::LocateFileAcrossAppDirs("soh.o2r");
    if (!std::filesystem::exists(sohArchive)) {
        printf("[TEST] SKIP: no soh.o2r resolvable (tried '%s') — the archive-less redship control run keeps "
               "this row skipped by design; RandoGenFullInit is the loud tripwire for a staging regression "
               "(#560/#562)\n",
               sohArchive.c_str());
        return TEST_SKIP;
    }

    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    // Give the calibration pass the factory surface the real bring-up would
    // have. MM's headless registrar (the same call Test_BootMM makes) brings
    // the Path/Room/Cutscene per-archive dispatchers and MM's own types; the
    // Texture/Blob factories below are otherwise registered only inside the
    // games' display-bound Initialize paths. Texture matters here: the
    // OTR-format textures in soh.o2r are the largest factory-parseable
    // entries, and a cold glyph texture load is the render-thread arm of the
    // #560 race.
    if (MM_RegisterResourceFactoriesHeadless() != 0) {
        printf("[TEST] FAIL: MM resource factory registration failed\n");
        return TEST_FAIL;
    }
    auto loader = ctx->GetResourceManager()->GetResourceLoader();
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryTextureV0>(), RESOURCE_FORMAT_BINARY,
                                    "Texture", static_cast<uint32_t>(Fast::ResourceType::Texture), 0);
    loader->RegisterResourceFactory(std::make_shared<Fast::ResourceFactoryBinaryTextureV1>(), RESOURCE_FORMAT_BINARY,
                                    "Texture", static_cast<uint32_t>(Fast::ResourceType::Texture), 1);
    loader->RegisterResourceFactory(std::make_shared<Ship::ResourceFactoryBinaryBlobV0>(), RESOURCE_FORMAT_BINARY,
                                    "Blob", static_cast<uint32_t>(Ship::ResourceType::Blob), 0);

    int rc = ZipContention_RunHeadless();
    printf("[TEST] %s: zip contention rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_CrossGameModel(void) {
    printf("[TEST] crossgame-model: an MM-exclusive model resolves and draws from an OoT-only session (#577)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    // OoT's curated cross-game half (redship-oot.o2r: the MM-origin content OoT
    // draws, #577 M1) is produced by GenerateRedshipOtr, which needs BOTH games
    // extracted. A tree that has not run it (or the tier's deliberate
    // archive-less control run) skips rather than going red — the same
    // convention as ZipContention.
    const std::string crossGameArchive = Ship::Context::LocateFileAcrossAppDirs("redship-oot.o2r");
    if (!std::filesystem::exists(crossGameArchive)) {
        printf("[TEST] SKIP: no redship-oot.o2r resolvable (tried '%s') — run the GenerateRedshipOtr target "
               "(needs both oot.o2r and mm.o2r extracted) to arm this row (#577)\n",
               crossGameArchive.c_str());
        return TEST_SKIP;
    }

    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    // ONLY OoT has been brought up at this point: the bring-up mounts soh.o2r
    // and nothing else. Mounting the curated half here is what makes an
    // MM-exclusive path reachable. The runtime mounts it through
    // Combo_EnsureGameArchivesLoaded / Combo_MountCuratedArchive (rsbs/src/
    // main.cpp, whose mount and identity the curated-archive-mount row locks);
    // this row mounts it with the same ArchiveManager::AddArchive call so that
    // what it proves is the MODEL's drawability, independent of those. If this
    // row ever passes without this mount, the lock has gone vacuous.
    auto archiveManager = ctx->GetResourceManager()->GetArchiveManager();
    if (archiveManager == nullptr || archiveManager->AddArchive(crossGameArchive) == nullptr) {
        printf("[TEST] FAIL: could not mount the cross-game archive at '%s'\n", crossGameArchive.c_str());
        return TEST_FAIL;
    }

    // The model pipeline's factories, registered by OoT's own TU so this row
    // exercises the factory surface a real OoT session has — Texture,
    // DisplayList, Vertex, AND the game-owned 'OARR' Array reader that every
    // extracted object's vertex data actually needs. Registering that set by
    // hand here is how the first run of this row went red for the wrong reason
    // (see the comment on OoT_RegisterModelResourceFactoriesHeadless).
    if (OoT_RegisterModelResourceFactoriesHeadless() != 0) {
        printf("[TEST] FAIL: OoT model factory registration failed\n");
        return TEST_FAIL;
    }

    int rc = CrossGameModel_RunHeadless();
    printf("[TEST] %s: cross-game model rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #577 M1: each game's curated cross-game half (redship-oot.o2r /
// redship-mm.o2r) is mounted on that game's arrival with that game's identity,
// under its mods. Body in src/common/tests/test_curated_archive_mount.c: a
// ROM-free leg over synthetic stand-ins, and a ROM-staged leg over the real
// generated halves that SKIPs itself when they are absent.
//
// Needs a live ArchiveManager, hence the display-free shared bring-up; SKIPs
// when soh.o2r is unstaged, the same policy as CuratedArchiveOrder (the
// netplay-relay job re-runs this label archive-less on purpose, #562).
TestResult Test_CuratedArchiveMount(void) {
    printf("[TEST] curated-archive-mount: each curated half mounts on arrival with its host's identity (#577)\n");

    const std::string sohArchive = CaoResolveArchive("soh.o2r");
    if (sohArchive.empty()) {
        printf("[TEST] SKIP: soh.o2r not staged — the archive-less control run keeps this row skipped by design "
               "(#562)\n");
        return TEST_SKIP;
    }

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    int rc = CuratedArchiveMount_RunHeadless();
    printf("[TEST] %s: curated archive mount rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #595: the two archives we generate ourselves — soh.o2r and 2ship.o2r —
// collided on 595 paths, 21 differing in content, in the ONE flat
// ArchiveManager both are mounted into. Resolution is last-added-wins, so which
// copy either game rendered depended on which game booted first and whether a
// switch had happened (observed: chest-corner textures). This row mounts them
// BOTH WAYS ROUND and requires every path to resolve to the same bytes either
// way. Body + anti-vacuity guards in
// src/common/tests/test_curated_archive_order.c.
//
// Archive-layer only: no ResourceManager, no factories, no display. SKIPs when
// either curated archive is unstaged, matching the ZipContention policy (the
// netplay-relay job re-runs this label archive-less on purpose, #562).
TestResult Test_CuratedArchiveOrder(void) {
    printf("[TEST] curated-archive-order: soh.o2r/2ship.o2r resolve identically in either mount order (#595)\n");

    const std::string sohArchive = CaoResolveArchive("soh.o2r");
    const std::string mmArchive = CaoResolveArchive("2ship.o2r");
    if (sohArchive.empty() || mmArchive.empty()) {
        printf("[TEST] SKIP: curated archives not staged (soh.o2r '%s', 2ship.o2r '%s') — the archive-less "
               "control run keeps this row skipped by design (#562)\n",
               sohArchive.c_str(), mmArchive.c_str());
        return TEST_SKIP;
    }

    int rc = CuratedArchiveOrder_RunHeadless(sohArchive.c_str(), mmArchive.c_str());
    printf("[TEST] %s: curated archive order rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #981: one path parsed by one game must never be served to the other. Body in
// src/common/tests/test_resource_cache_owner.c: two temporary O2R zips with
// different Blob contents at one path, loaded under two cache owners through the
// fork's ResourceManager::SetDefaultCacheOwner. ROM-free and archive-free: it
// needs only the display-free shared bring-up and the Blob factory.
TestResult Test_ResourceCacheOwner(void) {
    printf("[TEST] resource-cache-owner: each cache owner keeps its own copy of a shared path (#981)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    ctx->GetResourceManager()->GetResourceLoader()->RegisterResourceFactory(
        std::make_shared<Ship::ResourceFactoryBinaryBlobV0>(), RESOURCE_FORMAT_BINARY, "Blob",
        static_cast<uint32_t>(Ship::ResourceType::Blob), 0);

    int rc = ResourceCacheOwner_RunHeadless();
    printf("[TEST] %s: resource cache owner rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1040 R4: an unload with an explicit owner in its ResourceFilter must unload
// that owner's entries, not the current default owner's. Body in
// src/common/tests/test_resource_cache_owner.c; same bring-up as the row above.
TestResult Test_ResourceCacheOwnerUnloadFilter(void) {
    printf("[TEST] resource-cache-owner-unload-filter: a filtered unload honours the filter's owner (#1040)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    ctx->GetResourceManager()->GetResourceLoader()->RegisterResourceFactory(
        std::make_shared<Ship::ResourceFactoryBinaryBlobV0>(), RESOURCE_FORMAT_BINARY, "Blob",
        static_cast<uint32_t>(Ship::ResourceType::Blob), 0);

    int rc = ResourceCacheOwner_RunUnloadFilterHeadless();
    printf("[TEST] %s: filtered unload rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1176: OoT's skeleton patcher must not write skeletonHeader into a Majora's
// Mask SkelAnime, which ends before that field. Body in
// src/common/tests/test_skeleton_patcher_layout.c; the registration leg needs
// the shared bring-up (ResourceMgr_LoadSkeletonByName asks the resource manager).
TestResult Test_SkeletonPatcherMMLayout(void) {
    printf(
        "[TEST] skeleton-patcher-mm-layout: the skeleton patcher writes only the fields MM's SkelAnime has (#1176)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    // Leg 4 serves its probe path from a scratch archive's Blob.
    ctx->GetResourceManager()->GetResourceLoader()->RegisterResourceFactory(
        std::make_shared<Ship::ResourceFactoryBinaryBlobV0>(), RESOURCE_FORMAT_BINARY, "Blob",
        static_cast<uint32_t>(Ship::ResourceType::Blob), 0);

    const int failures = SkeletonPatcherLayout_RunHeadless();
    printf("[TEST] %s: skeleton patcher layout (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// #1040 R1: OoT's Cosmetics Editor patches display lists in whatever copy the
// current resource cache owner holds (#981). While Majora's Mask runs that is
// MM's owner, so a colour changed then would parse OoT-only display lists again
// under MM's owner and write OoT's command indices into MM's copies of the ones
// both archives carry. The editor must patch only while OoT runs, owe the pass
// otherwise, and pay it once on OoT's next frame. Seams in
// games/oot/soh/Enhancements/cosmetics/CosmeticsEditor.cpp. ROM-free: the row
// skips the patch body once a pass is counted, because that body reads
// OTRGlobals::Instance (the Greg Bridge check), which this bring-up never builds.
extern "C" int CosmeticsEditor_CustomGfxPatchPasses(void);
extern "C" int CosmeticsEditor_CustomGfxPatchesDeferred(void);
extern "C" void CosmeticsEditor_ApplyCustomGfxPatches(void);
extern "C" void CosmeticsEditor_ReapplyDeferredGfxPatches(void);
extern "C" void CosmeticsEditor_SetCustomGfxPatchBodySkipped(int skip);
// W6-COS-B (#1239): the MM inverse's seams (games/mm/2s2h/CosmeticGfxSingleExe.cpp) and MM's registrar map
// (games/mm/2s2h/ShipInitBridge_SingleExe.cpp).
extern "C" int MM_CosmeticPlayerPatches_Passes(void);
extern "C" int MM_CosmeticPlayerPatches_Owed(void);
extern "C" void MM_CosmeticPlayerPatches_SetBodySkipped(int skip);
extern "C" void MM_CosmeticPlayerPatches_OnMmFrame(void);
extern "C" int MM_ShipInit_RegistrarCountForPath(const char* path);
extern "C" void MM_ShipInit_OnCVarChanged(const char* path);

TestResult Test_CosmeticsPatchOwnerGate(void) {
    printf("[TEST] cosmetics-patch-owner-gate: the Cosmetics Editor patches only while OoT runs (#1040)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    const GameId savedGame = Context_GetCurrentGame();
    CosmeticsEditor_SetCustomGfxPatchBodySkipped(1);
    int failures = 0;
    auto expect = [&failures](bool ok, const char* what, int passes, int deferred) {
        if (!ok) {
            printf("[TEST] FAIL: %s (patch passes %d, deferred %d)\n", what, passes, deferred);
            failures++;
        }
    };

    // 1. OoT runs: a change patches at once and owes nothing.
    Context_SetCurrentGame(GAME_OOT);
    const int p0 = CosmeticsEditor_CustomGfxPatchPasses();
    CosmeticsEditor_ApplyCustomGfxPatches();
    int passes = CosmeticsEditor_CustomGfxPatchPasses();
    int deferred = CosmeticsEditor_CustomGfxPatchesDeferred();
    expect(passes == p0 + 1 && deferred == 0, "under OoT a change did not patch at once", passes - p0, deferred);

    // 2. MM runs: a change reaches no patch (that would write MM's owner's copies)
    //    and is owed to OoT. A reapply attempt while MM still runs pays nothing.
    Context_SetCurrentGame(GAME_MM);
    const int p1 = CosmeticsEditor_CustomGfxPatchPasses();
    CosmeticsEditor_ApplyCustomGfxPatches();
    passes = CosmeticsEditor_CustomGfxPatchPasses();
    deferred = CosmeticsEditor_CustomGfxPatchesDeferred();
    expect(passes == p1, "under MM a change reached the patches", passes - p1, deferred);
    expect(deferred == 1, "under MM a change was not owed to OoT", passes - p1, deferred);
    CosmeticsEditor_ReapplyDeferredGfxPatches();
    passes = CosmeticsEditor_CustomGfxPatchPasses();
    deferred = CosmeticsEditor_CustomGfxPatchesDeferred();
    expect(passes == p1 && deferred == 1, "the owed pass was paid while MM still ran", passes - p1, deferred);

    // 3. OoT's next frame pays the owed pass, once.
    Context_SetCurrentGame(GAME_OOT);
    CosmeticsEditor_ReapplyDeferredGfxPatches();
    passes = CosmeticsEditor_CustomGfxPatchPasses();
    deferred = CosmeticsEditor_CustomGfxPatchesDeferred();
    expect(passes == p1 + 1 && deferred == 0, "OoT's return did not pay the owed pass", passes - p1, deferred);
    CosmeticsEditor_ReapplyDeferredGfxPatches();
    passes = CosmeticsEditor_CustomGfxPatchPasses();
    expect(passes == p1 + 1, "the owed pass was paid twice", passes - p1, deferred);

    // 4. W6-COS-B (#1239): the inverse for Majora's Mask. Link's per-form model colours patch MM's display lists and
    //    palettes (games/mm/2s2h/CosmeticGfxSingleExe.cpp), so their registrars are registered on every key that
    //    decides a colour (MM's own, and SoH's Kokiri Tunic and Hair for Human Link's twins), and a change refuses
    //    to patch while OoT owns the cache: it is owed to MM's next frame, which pays it.
    {
        static const char* const kPlayerKeys[] = {
            "gCosmetic.Player.DekuTunic.Changed",  "gCosmetic.Player.DekuTunic.Color",
            "gCosmetic.Player.KafeiHair.Color",    "gCosmetic.Player.ZoraTunic.Changed",
            "gCosmetics.Link.KokiriTunic.Changed", "gCosmetics.Link.Hair.Value",
        };
        for (const char* key : kPlayerKeys) {
            if (MM_ShipInit_RegistrarCountForPath(key) < 1) {
                printf("[TEST] FAIL: no MM patch registrar is registered on %s\n", key);
                failures++;
            }
        }
        MM_CosmeticPlayerPatches_SetBodySkipped(1);
        Context_SetCurrentGame(GAME_OOT);
        const int m0 = MM_CosmeticPlayerPatches_Passes();
        MM_ShipInit_OnCVarChanged("gCosmetic.Player.DekuTunic.Changed");
        int mmPasses = MM_CosmeticPlayerPatches_Passes();
        int owed = MM_CosmeticPlayerPatches_Owed();
        expect(mmPasses == m0, "under OoT an MM colour change reached MM's patches", mmPasses - m0, owed);
        expect(owed == 1, "under OoT an MM colour change was not owed to MM", mmPasses - m0, owed);
        MM_CosmeticPlayerPatches_OnMmFrame();
        mmPasses = MM_CosmeticPlayerPatches_Passes();
        owed = MM_CosmeticPlayerPatches_Owed();
        expect(mmPasses == m0 && owed == 1, "the owed MM pass was paid while OoT still ran", mmPasses - m0, owed);
        Context_SetCurrentGame(GAME_MM);
        MM_CosmeticPlayerPatches_OnMmFrame();
        mmPasses = MM_CosmeticPlayerPatches_Passes();
        owed = MM_CosmeticPlayerPatches_Owed();
        expect(mmPasses == m0 + 1 && owed == 0, "MM's frame did not pay the owed pass", mmPasses - m0, owed);
        MM_ShipInit_OnCVarChanged("gCosmetic.Player.DekuTunic.Changed");
        mmPasses = MM_CosmeticPlayerPatches_Passes();
        owed = MM_CosmeticPlayerPatches_Owed();
        expect(mmPasses == m0 + 2 && owed == 0, "under MM an MM colour change did not patch at once", mmPasses - m0,
               owed);
        MM_CosmeticPlayerPatches_SetBodySkipped(0);
    }

    CosmeticsEditor_SetCustomGfxPatchBodySkipped(0);
    Context_SetCurrentGame(savedGame);
    printf("[TEST] %s: cosmetics patch owner gate (%d failure(s))\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? TEST_PASS : TEST_FAIL;
}

// #987: a game switch re-adds the arriving game's archives by path, and the
// ArchiveManager must not mount a second copy of one that is already mounted.
// Body in src/common/tests/test_archive_add_dedup.c: two temporary O2R zips
// added and re-added, counts and newest-wins asserted. ROM-free and
// archive-free: it needs only the display-free shared bring-up.
TestResult Test_ArchiveAddDedup(void) {
    printf("[TEST] archive-add-dedup: re-adding a mounted archive path mounts nothing new (#987)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    int rc = ArchiveAddDedup_RunHeadless();
    printf("[TEST] %s: archive add dedup rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1190: a re-added .otr must release the MPQ of the copy it replaced (every
// boot re-adds the mods after the curated half; every switch re-adds them).
// Body in its own TU, src/common/tests/test_otr_readd_releases_handle.cpp
// (StormLib's header brings in <windows.h>): a one-file MPQ re-added eight
// times, the process's open handle count asserted. ROM-free and archive-free.
extern "C" int OtrReaddReleasesHandle_RunHeadless(void);
TestResult Test_OtrReaddReleasesHandle(void) {
    printf("[TEST] otr-readd-releases-handle: a re-added .otr releases the MPQ it replaced (#1190)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    int rc = OtrReaddReleasesHandle_RunHeadless();
    printf("[TEST] %s: otr re-add releases handle rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1352: the Fast3D texture cache must leave no mRenderingState.mTextures slot on a
// node it frees (TextureCacheClear, TextureCacheDelete, LRU eviction), or GfxSpTri1
// writes sampler state through the freed node, and must not rehash while it fills.
// Body in its own TU, src/common/tests/test_texture_cache_freed_node.cpp
// (fast/interpreter.h brings in the whole LUS GBI): a standalone Fast::Interpreter
// over a stub rendering API. ROM-free, archive-free and display-free; no context.
extern "C" int TextureCacheFreedNode_RunHeadless(void);
TestResult Test_TextureCacheFreedNode(void) {
    printf("[TEST] texture-cache-freed-node: the texture cache leaves no slot on a node it freed (#1352)\n");
    int rc = TextureCacheFreedNode_RunHeadless();
    printf("[TEST] %s: texture cache freed node rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1384: the libultraship hardening batch, on the parts that run headless.
// Config::Save stages "<config>.tmp" and renames it, so a blocked staging path
// leaves the live config byte-identical; a tile on two empty TMEM slots caches
// and uploads nothing, and one on an empty slot imports the other slot's texture
// with key, bytes and size from that slot; gfx_check_image_signature rejects an
// address below 0x10000 or above the 48-bit user range without reading it.
// Body in its own TU, src/common/tests/test_lus_hardening.cpp (fast/interpreter.h
// brings in the whole LUS GBI). ROM-free, archive-free and display-free; no context.
extern "C" int LusHardening_RunHeadless(void);
TestResult Test_LusHardening(void) {
    printf("[TEST] lus-hardening: atomic config save, null-address texture import, signature bounds (#1384)\n");
    int rc = LusHardening_RunHeadless();
    printf("[TEST] %s: lus hardening rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #593: a user mod overrides a base asset only by being mounted after it, and
// the switch-time base re-add (the #154 fix) put the base archives back on top
// — silently revoking every override, with the mods still listed as enabled.
// This row drives the production Combo_EnsureGameArchivesLoaded against the
// real shared ArchiveManager with a copy of 2ship.o2r standing in for a mod,
// and carries its own empty-registry negative control. Body in
// src/common/tests/test_curated_archive_order.c.
TestResult Test_ModArchiveSurvivesSwitch(void) {
    printf("[TEST] mod-survives-switch: a registered mod archive still wins after a game switch (#593)\n");

    const std::string sohArchive = CaoResolveArchive("soh.o2r");
    const std::string mmArchive = CaoResolveArchive("2ship.o2r");
    if (sohArchive.empty() || mmArchive.empty()) {
        printf("[TEST] SKIP: no staged archive to stand in for a base archive and a mod (soh.o2r '%s', "
               "2ship.o2r '%s')\n",
               sohArchive.c_str(), mmArchive.c_str());
        return TEST_SKIP;
    }

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    int rc = ModArchiveSurvivesSwitch_RunHeadless(sohArchive.c_str(), mmArchive.c_str());
    printf("[TEST] %s: mod survives switch rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #618 (#516 Phase 3): the ExtensionCache rescan that BenPort's last two InitOTR
// entries depend on. The display-free shared bring-up mounts soh.o2r, which is
// the OoT baseline the body scans and then re-verifies path by path; the body
// mounts the MM-side archive itself, through MM's own recorder, because the
// rescan's "mm" scope keys on that registry.
//
// 2ship.o2r, not mm.o2r: mm.o2r is ROM-derived and undistributable, so CI never
// stages it, and a row needing it would skip on every CI run. SKIPs when
// 2ship.o2r is unresolvable — the netplay-relay job re-runs this label
// archive-less on purpose (#562) — and also self-skips (kMerSkip) when the
// staged archive cannot support a non-vacuous comparison.
TestResult Test_MMExtensionRescan(void) {
    const std::string mmArchive = MerResolveArchive("2ship.o2r");
    if (mmArchive.empty()) {
        printf("[TEST] SKIP: no 2ship.o2r resolvable — the archive-less control run keeps this row skipped by "
               "design (#562/#618)\n");
        return TEST_SKIP;
    }

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    int rc = MMExtensionRescan_RunHeadless(mmArchive.c_str());
    if (rc == kMerSkip) {
        return TEST_SKIP;
    }
    printf("[TEST] %s: mm extension rescan rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #670: MM mounted no mod archives at all in single-exe (its glob is in the
// excluded BenPort.cpp), so Combo_GetModArchiveCount(GAME_MM) was structurally 0
// and #593's switch-time re-apply was a permanent no-op for MM. The body stages a
// private mods/ tree from copies of the two staged archives, runs MM's real
// glob/mount over it, and drives the production Combo_EnsureGameArchivesLoaded in
// both directions.
//
// The display-free shared bring-up is needed because the body asks the shared
// ArchiveManager who owns a contested path, and because
// Combo_EnsureGameArchivesLoaded re-adds soh.o2r through it. SKIPs when either
// curated archive is unstaged — the netplay-relay job re-runs this label
// archive-less on purpose (#562).
// #670: the shared-tree partition and the shared archive-extension rule, as pure
// path logic. No archive, no Ship::Context, so it NEVER skips — which is the point
// of it being its own row: this was part 1 of Test_MMModsMount, which returns
// TEST_SKIP before reaching the body when either curated archive is unstaged, so
// the only lock on Combo_ModPathIsForGame did not run in the one CI job that
// deliberately runs this label archive-less (#562).
TestResult Test_MMModsPartition(void) {
    int rc = MMModsPartition_RunHeadless();
    printf("[TEST] %s: mm mods partition rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_MMModsMount(void) {
    const std::string sohArchive = CaoResolveArchive("soh.o2r");
    const std::string mmArchive = CaoResolveArchive("2ship.o2r");
    if (sohArchive.empty() || mmArchive.empty()) {
        printf("[TEST] SKIP: no staged archive to stand in for a base archive and a mod (soh.o2r '%s', "
               "2ship.o2r '%s')\n",
               sohArchive.c_str(), mmArchive.c_str());
        return TEST_SKIP;
    }

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    int rc = MMModsMount_RunHeadless(sohArchive.c_str(), mmArchive.c_str());
    printf("[TEST] %s: mm mods mount rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// The UI snapshot harness (see the extern decl above). Everything it takes comes
// from the environment (RSBS_UI_SNAPSHOT_*), which the harness reads itself, so
// the wrapper passes nothing. Needs a window and soh.o2r; `ui` label, and
// skipped by `--test all`.
TestResult Test_UiSnapshot(void) {
    const int rc = OoT_UiSnapshot_Run(nullptr, nullptr);
    printf("[TEST] %s: ui-snapshot rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #705: which folders are each game's loose asset layer. Lists a staged directory
// tree only — no archive, no Ship::Context — so it never skips.
TestResult Test_LooseModsDiscovery(void) {
    int rc = LooseModsDiscovery_RunHeadless();
    printf("[TEST] %s: loose mods discovery rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #705: a loose file under each game's mods partition overrides like a packed mod,
// is registered only to its own game, and is shadowed on arrival in the other game on
// the paths that game's base archives ship. Same bring-up and SKIP policy as Test_MMModsMount: the
// staged archives are the base archives the loose files must beat and the byte
// sources for the packed stand-ins.
TestResult Test_LooseModsMount(void) {
    const std::string sohArchive = CaoResolveArchive("soh.o2r");
    const std::string mmArchive = CaoResolveArchive("2ship.o2r");
    if (sohArchive.empty() || mmArchive.empty()) {
        printf("[TEST] SKIP: no staged archive to stand in for a base archive and a packed mod (soh.o2r '%s', "
               "2ship.o2r '%s')\n",
               sohArchive.c_str(), mmArchive.c_str());
        return TEST_SKIP;
    }

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    int rc = LooseModsMount_RunHeadless(sohArchive.c_str(), mmArchive.c_str());
    printf("[TEST] %s: loose mods mount rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #605: scripts/make_redship_otr.py must refuse a curated model whose display
// list carries a raw segmented texture reference (see the module docstring's
// constraint 5), not just a path collision or a dispatched resource type
// (#602/#603). Drives the REAL generator script as a subprocess against the
// REAL extracted oot.o2r/mm.o2r — body + both controls in
// src/common/tests/test_curated_archive_generator.c.
//
// SKIPs when the Python interpreter path baked in at configure time, the
// generator script, the shipped manifest, or either extracted archive is
// unavailable — same policy as CrossGameModel/CuratedArchiveOrder above.
TestResult Test_CuratedArchiveGenerator(void) {
    printf("[TEST] curated-archive-generator: make_redship_otr.py refuses a raw-segmented-texture model (#605)\n");

#ifdef REDSHIP_PYTHON3_EXECUTABLE
    const std::string pythonExe = REDSHIP_PYTHON3_EXECUTABLE;
#else
    const std::string pythonExe;
#endif
#ifdef RSBS_SOURCE_DIR
    const std::string generatorScript = std::string(RSBS_SOURCE_DIR) + "/scripts/make_redship_otr.py";
    const std::string shippedManifest = std::string(RSBS_SOURCE_DIR) + "/assets/crossgame/manifest.txt";
#else
    const std::string generatorScript;
    const std::string shippedManifest;
#endif

    // The generator consumes already-EXTRACTED archives (constraint 1: it
    // carves curated paths out of them, it does not extract anything itself),
    // so it needs the same two candidate locations GenerateRedshipOtr does
    // (CMakeLists.txt): ExtractAssets normalizes oot.o2r to the source root,
    // but ExtractMMAssets leaves mm.o2r in games/mm. CaoResolveArchive's
    // app-dir search covers a tree that staged them directly in the build
    // root instead (the local-verification convention this repo documents).
    const std::string ootArchive = CaoResolveArchive("oot.o2r");
    const std::string mmArchive = CaoResolveArchive("mm.o2r");

    if (pythonExe.empty() || !std::filesystem::exists(pythonExe)) {
        printf("[TEST] SKIP: no Python interpreter baked in at configure time (REDSHIP_PYTHON3_EXECUTABLE='%s')\n",
               pythonExe.c_str());
        return TEST_SKIP;
    }
    if (generatorScript.empty() || !std::filesystem::exists(generatorScript) || shippedManifest.empty() ||
        !std::filesystem::exists(shippedManifest)) {
        printf("[TEST] SKIP: source tree not found (RSBS_SOURCE_DIR undefined, or generator script / shipped "
               "manifest missing) — tried script '%s', manifest '%s'\n",
               generatorScript.c_str(), shippedManifest.c_str());
        return TEST_SKIP;
    }
    if (ootArchive.empty() || mmArchive.empty()) {
        printf("[TEST] SKIP: extracted archives not staged (oot.o2r '%s', mm.o2r '%s') — the archive-less control "
               "run keeps this row skipped by design\n",
               ootArchive.c_str(), mmArchive.c_str());
        return TEST_SKIP;
    }

    int rc = CuratedArchiveGenerator_RunHeadless(pythonExe.c_str(), generatorScript.c_str(), shippedManifest.c_str(),
                                                 ootArchive.c_str(), mmArchive.c_str());
    printf("[TEST] %s: curated archive generator rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #806: the curated archives are generated by the game itself on a player's
// machine (src/common/curated_archives.cpp). ROM-free: synthetic archives,
// parity with make_redship_otr.py when a Python interpreter was configured,
// stale-stamp regeneration. The staged leg (the real extracted archives)
// reports itself skipped when they are absent; the row never skips as a whole.
// Body in src/common/tests/test_curated_archive_inapp.c.
TestResult Test_CuratedArchiveInApp(void) {
    printf("[TEST] curated-archive-inapp: the game generates the curated archives itself (#806)\n");

#ifdef REDSHIP_PYTHON3_EXECUTABLE
    std::string pythonExe = REDSHIP_PYTHON3_EXECUTABLE;
#else
    std::string pythonExe;
#endif
    if (!pythonExe.empty() && !std::filesystem::exists(pythonExe)) {
        pythonExe.clear();
    }
#ifdef RSBS_SOURCE_DIR
    std::string generatorScript = std::string(RSBS_SOURCE_DIR) + "/scripts/make_redship_otr.py";
    std::string shippedManifest = std::string(RSBS_SOURCE_DIR) + "/assets/crossgame/manifest.txt";
#else
    std::string generatorScript;
    std::string shippedManifest;
#endif
    if (!generatorScript.empty() && !std::filesystem::exists(generatorScript)) {
        generatorScript.clear();
    }
    if (!shippedManifest.empty() && !std::filesystem::exists(shippedManifest)) {
        shippedManifest.clear();
    }

    int rc = CuratedArchiveInApp_RunHeadless(pythonExe, generatorScript, shippedManifest);
    printf("[TEST] %s: in-app curated archives rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_SwitchOoTMM(void) {
    printf("[TEST] switch-oot-mm: Test game switch OoT -> MM\n");

    // Initialize entrance system
    ComboEntrance_Init();
    Entrance_RegisterDefaultLinks();

    // Simulate OoT triggering Happy Mask Shop entrance
    uint16_t result = Entrance_CheckCrossGame(GAME_OOT, OOT_ENTR_HAPPY_MASK_SHOP);

    if (!Entrance_IsCrossGameSwitch()) {
        printf("[TEST] FAIL: Cross-game switch not triggered\n");
        return TEST_FAIL;
    }

    if (Entrance_GetSwitchTargetGame() != GAME_MM) {
        printf("[TEST] FAIL: Target game should be MM\n");
        return TEST_FAIL;
    }

    // OoT->MM arrival is the South Clock Town tower-exit spawn (as if the
    // player just walked out of the Clock Tower), NOT Clock Tower Interior.
    if (Entrance_GetSwitchTargetEntrance() != MM_ENTR_SOUTH_CLOCK_TOWN_0) {
        printf("[TEST] FAIL: Target entrance incorrect\n");
        return TEST_FAIL;
    }

    printf("[TEST] PASS: OoT -> MM switch correctly triggered\n");
    Entrance_ClearPendingSwitch();
    return TEST_PASS;
}

TestResult Test_SwitchMMOoT(void) {
    printf("[TEST] switch-mm-oot: Test game switch MM -> OoT\n");

    // Initialize entrance system
    ComboEntrance_Init();
    Entrance_RegisterDefaultLinks();

    // Simulate MM entering the Clock Tower from South Clock Town — the
    // tower door is the MM->OoT trigger (the SCT tower-exit spawn 0xD800 is
    // the ARRIVAL and must never trigger: MM's own cycle resets target it).
    uint16_t result = Entrance_CheckCrossGame(GAME_MM, MM_ENTR_CLOCK_TOWER_INTERIOR_1);

    if (!Entrance_IsCrossGameSwitch()) {
        printf("[TEST] FAIL: Cross-game switch not triggered\n");
        return TEST_FAIL;
    }

    if (Entrance_GetSwitchTargetGame() != GAME_OOT) {
        printf("[TEST] FAIL: Target game should be OoT\n");
        return TEST_FAIL;
    }

    printf("[TEST] PASS: MM -> OoT switch correctly triggered\n");
    Entrance_ClearPendingSwitch();
    return TEST_PASS;
}

TestResult Test_Roundtrip(void) {
    printf("[TEST] roundtrip: Full round-trip with state verification (issue #170)\n");

    // Initialize systems
    Context_InitFrozenStates();
    Context_ClearAllFrozenStates();
    ComboEntrance_Init();
    Entrance_RegisterDefaultLinks();

    // ------------------------------------------------------------------
    // Leg 1: OoT -> MM via Happy Mask Shop
    // ------------------------------------------------------------------
    // Use the production C API (Combo_*) — this is the same surface the
    // game code actually calls from z_play.c. Exercising it here guards
    // against the pre-#170 bug where Combo_CheckEntranceSwitch hardcoded
    // "oot" as the source game on both legs.
    Combo_CheckCrossGameEntrance("oot", OOT_ENTR_HAPPY_MASK_SHOP);
    if (!Combo_IsCrossGameSwitch()) {
        printf("[TEST] FAIL: Leg 1 - OoT->MM switch not triggered\n");
        return TEST_FAIL;
    }
    if (strcmp(Combo_GetSwitchTargetGameId(), "mm") != 0) {
        printf("[TEST] FAIL: Leg 1 - Target should be mm, got %s\n", Combo_GetSwitchTargetGameId());
        return TEST_FAIL;
    }

    // Freeze a fingerprint for OoT so we can verify integrity after the trip.
    // Static: at the full runtime blob capacity these buffers are too large to
    // keep on the stack (OoT alone is ~136KB).
    static uint8_t fakeOoTSave[OOT_SAVE_CONTEXT_SIZE];
    memset(fakeOoTSave, 0, sizeof(fakeOoTSave));
    fakeOoTSave[0] = 0xDE;
    fakeOoTSave[1] = 0xAD;
    fakeOoTSave[OOT_SAVE_CONTEXT_SIZE - 1] = 0xEF; // Tail marker
    Combo_FreezeState("oot", Combo_GetSwitchReturnEntrance(), fakeOoTSave, sizeof(fakeOoTSave));
    Entrance_ClearPendingSwitch();

    // ------------------------------------------------------------------
    // Leg 2: MM -> OoT via the Clock Tower door
    // ------------------------------------------------------------------
    // This is the leg that pre-#170 silently no-op'd because the shared
    // Combo_CheckEntranceSwitch implementation looked up "oot" links for
    // MM's entrance id and always missed.
    Combo_CheckCrossGameEntrance("mm", MM_ENTR_CLOCK_TOWER_INTERIOR_1);
    if (!Combo_IsCrossGameSwitch()) {
        printf("[TEST] FAIL: Leg 2 - MM->OoT switch not triggered\n");
        return TEST_FAIL;
    }
    if (strcmp(Combo_GetSwitchTargetGameId(), "oot") != 0) {
        printf("[TEST] FAIL: Leg 2 - Target should be oot, got %s\n", Combo_GetSwitchTargetGameId());
        return TEST_FAIL;
    }

    // Also freeze MM state; both games' frozen states must coexist.
    static uint8_t fakeMMSave[MM_SAVE_CONTEXT_SIZE];
    memset(fakeMMSave, 0, sizeof(fakeMMSave));
    fakeMMSave[0] = 0xBE;
    fakeMMSave[1] = 0xEF;
    Combo_FreezeState("mm", Combo_GetSwitchReturnEntrance(), fakeMMSave, sizeof(fakeMMSave));

    // ------------------------------------------------------------------
    // Leg 3: Verify OoT state can be restored after the round-trip.
    // ------------------------------------------------------------------
    static uint8_t restoredSave[OOT_SAVE_CONTEXT_SIZE];
    memset(restoredSave, 0, sizeof(restoredSave));
    if (!Combo_RestoreState("oot", restoredSave, sizeof(restoredSave))) {
        printf("[TEST] FAIL: Leg 3 - OoT state restore failed\n");
        return TEST_FAIL;
    }
    if (restoredSave[0] != 0xDE || restoredSave[1] != 0xAD || restoredSave[OOT_SAVE_CONTEXT_SIZE - 1] != 0xEF) {
        printf("[TEST] FAIL: Leg 3 - Restored OoT data corrupted\n");
        return TEST_FAIL;
    }

    // And MM's frozen state is still intact.
    static uint8_t restoredMM[MM_SAVE_CONTEXT_SIZE];
    memset(restoredMM, 0, sizeof(restoredMM));
    if (!Combo_RestoreState("mm", restoredMM, sizeof(restoredMM))) {
        printf("[TEST] FAIL: Leg 3 - MM state restore failed\n");
        return TEST_FAIL;
    }
    if (restoredMM[0] != 0xBE || restoredMM[1] != 0xEF) {
        printf("[TEST] FAIL: Leg 3 - Restored MM data corrupted\n");
        return TEST_FAIL;
    }

    printf("[TEST] PASS: Full OoT<->MM round-trip preserves both SaveContexts\n");
    Entrance_ClearPendingSwitch();
    Context_ClearAllFrozenStates();
    return TEST_PASS;
}

// Regression lock for #374: two links must never share a source door.
//
// The default (mask shop) and test (Mido's House) links both return through MM
// 0xC010. Both used to be registered unconditionally, and because
// Entrance_CheckCrossGame resolves by first match, the default silently won:
// entering MM from Mido's House and walking back into the Clock Tower dumped
// you in Hyrule Market (0x01D1) instead of Kokiri Forest (0x0443). Nothing
// reported the shadowing.
//
// ROM-free: pure table logic, no archives, no display.
TestResult Test_EntranceDedup(void) {
    printf("[TEST] entrance-dedup: duplicate links rejected; each portal face routes home\n");

    // --- Leg 1: the production portal registers, and routes both ways. ------
    ComboEntrance_Init();
    if (!Entrance_RegisterPortalLinks(false)) {
        printf("[TEST] FAIL: default portal registration was rejected on an empty table\n");
        return TEST_FAIL;
    }
    if (Entrance_GetLinkCount() != 2) {
        printf("[TEST] FAIL: expected 2 links after default registration, got %zu\n", Entrance_GetLinkCount());
        return TEST_FAIL;
    }

    Entrance_CheckCrossGame(GAME_MM, MM_ENTR_CLOCK_TOWER_INTERIOR_1);
    if (!Entrance_IsCrossGameSwitch() || Entrance_GetSwitchTargetGame() != GAME_OOT ||
        Entrance_GetSwitchTargetEntrance() != OOT_ENTR_MARKET_FROM_MASK_SHOP) {
        printf("[TEST] FAIL: default return leg should land at Market 0x%04X, got 0x%04X\n",
               OOT_ENTR_MARKET_FROM_MASK_SHOP, Entrance_GetSwitchTargetEntrance());
        return TEST_FAIL;
    }
    Entrance_ClearPendingSwitch();

    // --- Leg 2: stacking the test link on top must be REJECTED, atomically. -
    // This is the exact call pair main.cpp used to make unconditionally.
    if (Entrance_RegisterTestLinks()) {
        printf("[TEST] FAIL: test links were accepted despite MM 0x%04X already being claimed\n",
               MM_ENTR_CLOCK_TOWER_INTERIOR_1);
        return TEST_FAIL;
    }
    // Atomicity: a rejected call must not leave its forward leg behind. A
    // half-registered link is a one-way portal — worse than the collision.
    if (Entrance_GetLinkCount() != 2) {
        printf("[TEST] FAIL: rejected registration mutated the table (%zu links, expected 2)\n",
               Entrance_GetLinkCount());
        return TEST_FAIL;
    }
    if (Entrance_HasLinkFor(GAME_OOT, OOT_ENTR_MIDOS_HOUSE)) {
        printf("[TEST] FAIL: rejected registration left a dangling forward leg for Mido's House\n");
        return TEST_FAIL;
    }

    // --- Leg 3: the test portal, registered alone, returns to Kokiri. -------
    // Under the old first-match shadowing this produced 0x01D1 (the #374 bug).
    ComboEntrance_Init();
    if (!Entrance_RegisterPortalLinks(true)) {
        printf("[TEST] FAIL: test portal registration was rejected on an empty table\n");
        return TEST_FAIL;
    }
    if (Entrance_HasLinkFor(GAME_OOT, OOT_ENTR_HAPPY_MASK_SHOP)) {
        printf("[TEST] FAIL: test portal must not also register the mask-shop face\n");
        return TEST_FAIL;
    }

    Entrance_CheckCrossGame(GAME_OOT, OOT_ENTR_MIDOS_HOUSE);
    if (!Entrance_IsCrossGameSwitch() || Entrance_GetSwitchTargetEntrance() != MM_ENTR_SOUTH_CLOCK_TOWN_0 ||
        Entrance_GetSwitchReturnEntrance() != OOT_ENTR_KOKIRI_FROM_MIDOS) {
        printf("[TEST] FAIL: Mido's outbound leg wrong (target 0x%04X, return 0x%04X)\n",
               Entrance_GetSwitchTargetEntrance(), Entrance_GetSwitchReturnEntrance());
        return TEST_FAIL;
    }
    Entrance_ClearPendingSwitch();

    Entrance_CheckCrossGame(GAME_MM, MM_ENTR_CLOCK_TOWER_INTERIOR_1);
    if (!Entrance_IsCrossGameSwitch() || Entrance_GetSwitchTargetGame() != GAME_OOT ||
        Entrance_GetSwitchTargetEntrance() != OOT_ENTR_KOKIRI_FROM_MIDOS) {
        printf("[TEST] FAIL: test return leg should land at Kokiri 0x%04X, got 0x%04X "
               "(0x%04X means the default link shadowed it — #374)\n",
               OOT_ENTR_KOKIRI_FROM_MIDOS, Entrance_GetSwitchTargetEntrance(), OOT_ENTR_MARKET_FROM_MASK_SHOP);
        return TEST_FAIL;
    }
    Entrance_ClearPendingSwitch();

    // --- Leg 4: rejection is keyed per-leg, not per-call. -------------------
    // A link whose OoT face is fresh but whose MM face is taken must still be
    // rejected — the MM trigger is the scarce resource.
    if (Entrance_RegisterBidirectionalLink(GAME_OOT, OOT_ENTR_HAPPY_MASK_SHOP, OOT_ENTR_MARKET_FROM_MASK_SHOP, GAME_MM,
                                           MM_ENTR_SOUTH_CLOCK_TOWN_0, MM_ENTR_CLOCK_TOWER_INTERIOR_1)) {
        printf("[TEST] FAIL: accepted a link reusing the claimed MM trigger 0x%04X\n", MM_ENTR_CLOCK_TOWER_INTERIOR_1);
        return TEST_FAIL;
    }

    // A link colliding with itself (forward source == reverse source) is dead
    // on arrival and must be rejected too.
    if (Entrance_RegisterBidirectionalLink(GAME_OOT, 0x0EDD, 0x0EDE, GAME_OOT, 0x0EDF, 0x0EDD)) {
        printf("[TEST] FAIL: accepted a self-colliding link\n");
        return TEST_FAIL;
    }

    // A genuinely distinct pair still registers — the guard rejects duplicates,
    // not everything.
    const size_t before = Entrance_GetLinkCount();
    if (!Entrance_RegisterBidirectionalLink(GAME_OOT, 0x0EE0, 0x0EE1, GAME_MM, 0x0EE2, 0x0EE3)) {
        printf("[TEST] FAIL: rejected a link with no source collision\n");
        return TEST_FAIL;
    }
    if (Entrance_GetLinkCount() != before + 2) {
        printf("[TEST] FAIL: accepted registration did not add both legs\n");
        return TEST_FAIL;
    }

    // Restore the default table for tests that run after this one.
    ComboEntrance_Init();
    Entrance_RegisterDefaultLinks();
    printf("[TEST] PASS: duplicate source doors rejected atomically; each face routes home\n");
    return TEST_PASS;
}

TestResult Test_MidosHouse(void) {
    printf("[TEST] midos-house: Test Mido's House entrance (test mode)\n");

    // Initialize with TEST links (Mido's House instead of Happy Mask Shop)
    ComboEntrance_Init();
    Entrance_RegisterTestLinks();

    // Simulate entering Mido's House in OoT
    uint16_t result = Entrance_CheckCrossGame(GAME_OOT, OOT_ENTR_MIDOS_HOUSE);

    if (!Entrance_IsCrossGameSwitch()) {
        printf("[TEST] FAIL: Cross-game switch not triggered for Mido's House\n");
        return TEST_FAIL;
    }

    if (Entrance_GetSwitchTargetGame() != GAME_MM) {
        printf("[TEST] FAIL: Target should be MM\n");
        return TEST_FAIL;
    }

    if (Entrance_GetSwitchTargetEntrance() != MM_ENTR_SOUTH_CLOCK_TOWN_0) {
        printf("[TEST] FAIL: Should target South Clock Town (tower-exit arrival)\n");
        return TEST_FAIL;
    }

    printf("[TEST] PASS: Mido's House -> MM portal link works\n");
    Entrance_ClearPendingSwitch();
    return TEST_PASS;
}

TestResult Test_StartupEntrance(void) {
    printf("[TEST] startup-entrance: Test startup entrance flow\n");

    // Initialize systems
    ComboEntrance_Init();
    Entrance_RegisterTestLinks();

    // Step 1: Simulate OoT triggering Mido's House entrance
    Entrance_CheckCrossGame(GAME_OOT, OOT_ENTR_MIDOS_HOUSE);
    if (!Entrance_IsCrossGameSwitch()) {
        printf("[TEST] FAIL: Switch not triggered\n");
        return TEST_FAIL;
    }

    // Step 2: Set the startup entrance (this is what main.cpp does)
    uint16_t targetEntrance = Entrance_GetSwitchTargetEntrance();
    Entrance_SetStartupEntrance(targetEntrance);

    // Step 3: Verify startup entrance is set (the OoT->MM arrival, i.e. the
    // South Clock Town tower-exit spawn)
    uint16_t startup = Combo_GetStartupEntrance();
    if (startup != MM_ENTR_SOUTH_CLOCK_TOWN_0) {
        printf("[TEST] FAIL: Startup entrance not set correctly (got 0x%04X, expected 0x%04X)\n", startup,
               MM_ENTR_SOUTH_CLOCK_TOWN_0);
        return TEST_FAIL;
    }

    // Step 4: Clear and verify (simulates what Play_Init does)
    Combo_ClearStartupEntrance();
    if (Combo_GetStartupEntrance() != 0) {
        printf("[TEST] FAIL: Startup entrance not cleared\n");
        return TEST_FAIL;
    }

    // ------------------------------------------------------------------
    // Step 5: Game affinity — the exact condition behind the Market
    // cutscene crash. An entrance tagged for one game must be invisible to
    // the other, so a cross-game value (MM Clock Tower 0xC010) can never be
    // applied to OoT's entranceIndex and index gEntranceTable out of bounds.
    // ------------------------------------------------------------------
    Entrance_SetStartupEntrance(MM_ENTR_CLOCK_TOWER_INTERIOR_1, GAME_MM);

    // MM (the tagged game) sees it...
    if (!Entrance_HasStartupEntranceForGame(GAME_MM) ||
        Entrance_GetStartupEntranceForGame(GAME_MM) != MM_ENTR_CLOCK_TOWER_INTERIOR_1) {
        printf("[TEST] FAIL: MM-tagged startup entrance not visible to MM\n");
        return TEST_FAIL;
    }
    // ...but OoT must NOT — this is precisely what prevents the OOB crash.
    if (Entrance_HasStartupEntranceForGame(GAME_OOT) || Entrance_GetStartupEntranceForGame(GAME_OOT) != 0) {
        printf("[TEST] FAIL: MM-tagged startup entrance leaked to OoT (crash condition)\n");
        return TEST_FAIL;
    }
    // The C API used by the game code must agree with the C++ API.
    if (!Combo_HasStartupEntranceForGame("mm") || Combo_HasStartupEntranceForGame("oot") ||
        Combo_GetStartupEntranceForGame("oot") != 0 ||
        Combo_GetStartupEntranceForGame("mm") != MM_ENTR_CLOCK_TOWER_INTERIOR_1) {
        printf("[TEST] FAIL: Combo_*ForGame C API disagrees with affinity\n");
        return TEST_FAIL;
    }

    // Symmetric: an OoT-tagged entrance must be invisible to MM.
    Entrance_SetStartupEntrance(OOT_ENTR_MARKET_FROM_MASK_SHOP, GAME_OOT);
    if (!Entrance_HasStartupEntranceForGame(GAME_OOT) || Entrance_HasStartupEntranceForGame(GAME_MM)) {
        printf("[TEST] FAIL: OoT-tagged startup entrance leaked to MM\n");
        return TEST_FAIL;
    }

    // Back-compat: the legacy 1-arg setter tags wildcard, visible to both.
    Entrance_SetStartupEntrance(OOT_ENTR_HAPPY_MASK_SHOP);
    if (!Entrance_HasStartupEntranceForGame(GAME_OOT) || !Entrance_HasStartupEntranceForGame(GAME_MM)) {
        printf("[TEST] FAIL: wildcard (1-arg) startup entrance not visible to both games\n");
        return TEST_FAIL;
    }

    // Clearing resets the affinity tag too.
    Combo_ClearStartupEntrance();
    if (Entrance_HasStartupEntranceForGame(GAME_OOT) || Entrance_HasStartupEntranceForGame(GAME_MM)) {
        printf("[TEST] FAIL: startup entrance affinity not cleared\n");
        return TEST_FAIL;
    }

    printf("[TEST] PASS: Startup entrance flow + game affinity verified\n");
    Entrance_ClearPendingSwitch();
    return TEST_PASS;
}

TestResult Test_VBAffinity(void) {
    printf("[TEST] vb-affinity: OoT VB hooks must not fire while MM is active\n");

    // 206 is the aliased ordinal behind the Market -> Clock Tower crash: MM's
    // VB_SETUP_TRANSITION and OoT's VB_PLAY_RAINBOW_BRIDGE_CS share it, so an
    // OoT hook could veto MM's transition setup and leave transitionCtx.init
    // NULL (called at games/mm/src/code/z_play.c TRANS_MODE_INSTANCE_INIT).
    const int32_t kAliasedOrdinal = 206;

    GameId prevGame = Context_GetCurrentGame();
    GameInteractor_TestArmVBVeto(kAliasedOrdinal);

    // With OoT active, dispatch must reach OoT's hook registry: veto applies.
    Context_SetCurrentGame(GAME_OOT);
    bool vetoed = GameInteractor_Should(kAliasedOrdinal, 1);

    // With MM active, the affinity gate must return the vanilla default before
    // any OoT hook runs.
    Context_SetCurrentGame(GAME_MM);
    bool mmTrueDefault = GameInteractor_Should(kAliasedOrdinal, 1);
    bool mmFalseDefault = GameInteractor_Should(kAliasedOrdinal, 0);

    GameInteractor_TestDisarmVBVeto();
    Context_SetCurrentGame(prevGame);

    if (vetoed != false) {
        printf("[TEST] FAIL: OoT-active dispatch ignored the armed veto hook\n");
        return TEST_FAIL;
    }
    if (mmTrueDefault != true || mmFalseDefault != false) {
        printf("[TEST] FAIL: MM-active call did not get vanilla behavior (got %d/%d, want 1/0)\n", (int)mmTrueDefault,
               (int)mmFalseDefault);
        return TEST_FAIL;
    }

    printf("[TEST] PASS: MM-active VB calls stay vanilla; OoT-active hooks still fire\n");
    return TEST_PASS;
}

// Tier-4 combo-settings menu rows (#655; body in
// games/oot/soh/soh_combo_settings_rows_test.cpp). Needs the display-free shared
// bring-up for both of its reasons at once: SohMenu::AddMenuCombo reads
// CVars while it REGISTERS, so libultraship's C bridge dereferences a null
// ConsoleVariables before the first row exists; and Combo_ComboSettingSet
// refuses outright with no store, which would make every behavioural leg
// vacuous. No window, and no ImGui context — the rows' PreFuncs and Callbacks
// are driven directly, which is possible only because they touch neither.
static TestResult Test_ComboSettingsRows(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return OoT_ComboSettingsRows_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SohMenu capability gating + the §4.2 marker and §6's four presentation states
// (#497 steps 3 and 5; body in games/oot/soh/soh_menu_capability_test.cpp). Needs
// the display-free shared bring-up: AddMenuDevTools registers real rows and
// libultraship's CVar bridge dereferences ConsoleVariables unconditionally, and
// SOH_MENU_CAP_COMBO_HOSTED's predicate asks whether that store exists at all.
static TestResult Test_MenuCapabilityGating(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return OoT_MenuCapabilityGating_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The tier-4 Combo section's shape (#497 step 6; body in
// games/oot/soh/soh_menu_combo_section_test.cpp). Same bring-up requirement as
// the two rows above, for the same reason.
static TestResult Test_MenuComboSection(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return OoT_MenuComboSection_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Backport packet #1733 (menu robustness): ExcludedLocations round-trip, MQ Dungeons
// visibility under Selection Only / All, Audio API backend filtering, slider label
// suffix stripping, checkbox label wrapping past a hidden ID suffix (its call sites read
// from source). ROM-free; body in games/oot/soh/oot_menu_robustness_test.cpp.
extern "C" int OoT_MenuRobustness_RunHeadless(const char* sourceDir);

static TestResult Test_OoTMenuRobustness(void) {
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (oot-menu-robustness): RSBS_SOURCE_DIR is undefined\n");
    return TEST_FAIL;
#else
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_MenuRobustness_RunHeadless(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
#endif
}

// games/oot/soh/soh_presets_folder_test.cpp (#1210): a non-JSON file in the
// presets folder is skipped with one log line instead of throwing out of
// LoadPresets (a boot-time RegisterMenuInitFunc). No bring-up: the seam reads
// only the folder it is handed.
extern "C" int Soh_PresetsSkipNonJson_RunHeadless(void);

static TestResult Test_PresetsSkipNonJson(void) {
    return Soh_PresetsSkipNonJson_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/soh_preset_migrations_test.cpp (#1842): ConfigVersion
// migrations for presets and dropped configs, shipped preset stamps, and
// DeletePreset through its scratch-folder seam (legs 1-5), plus source
// call-site checks (leg 6). ROM-free and display-free; needs the shared
// Context bring-up for the live CVar store.
extern "C" int Soh_PresetMigrations_RunHeadless(const char* sourceDir);

static TestResult Test_OoTPresetMigrations(void) {
#ifndef RSBS_SOURCE_DIR
    printf("[TEST] FAIL (oot-preset-migrations): RSBS_SOURCE_DIR is undefined\n");
    return TEST_FAIL;
#else
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return Soh_PresetMigrations_RunHeadless(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
#endif
}

// games/oot/soh/soh_write_file_safely_test.cpp (#1467 item 2):
// SaveManager::WriteFileSafely, Presets_WriteFile, Plandomizer_WriteSpoilerFile
// and TimeSplits_WriteFile write atomically via <target>.tmp and leave the
// target intact when the temp path cannot be opened. No bring-up: the helpers
// read no CVars or Ship::Context.
extern "C" int Soh_WriteFileSafelyWriters_RunHeadless(void);

static TestResult Test_WriteFileSafelyWriters(void) {
    return Soh_WriteFileSafelyWriters_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #682's presentation half. Same display-free shared bring-up as the row above,
// for the same reason: AddMenuCombo registers rows whose PreFuncs and option
// defaults read the Ship::Context singleton's ConsoleVariables, and this row also
// runs each row's PreFunc itself.
static TestResult Test_MenuMmEnhancementRows(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return OoT_MenuMmEnhancementRows_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM's randomizer options and tricks as Combo pages. Same display-free shared
// bring-up as the row above, for the same reason: AddMenuCombo registers rows
// whose PreFuncs read the Ship::Context singleton's ConsoleVariables, and this
// row runs each row's PreFunc and Callback itself.
static TestResult Test_MenuMmRandomizerPages(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return OoT_MenuMmRandomizerPages_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM tracker registration surface (#392). The bridge (see the extern decl at
// the top) constructs a standalone Ship::Gui, so it needs the same
// display-free shared bring-up as boot-oot: GuiWindow ctors read
// ConsoleVariables, ItemTrackerSettings::InitElement reads Config, and the
// Gui ctor's default ConsoleWindow registers Console commands.
TestResult Test_MMTrackersGui(void) {
    printf("[TEST] mm-trackers-gui: MM tracker windows register de-collided + gate on the active game (#392)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_TrackersGui_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_MMDevViewersGate(void) {
    printf("[TEST] mm-dev-viewers-gate: MM Event Log registration, gating, hooks, and Popout Event Log row (#1238)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    if (MM_DevViewersGate_RunHeadless() != 0) {
        return TEST_FAIL;
    }

    // Leg (e) hosted-menu binding check: Dev Tools > General holds Popout Event Log
    // bound to RSBS_CVAR_MM_WINDOW_EVENT_LOG, WindowName "MM Event Log", and
    // disabled outside MM gameplay.
    const std::string hostedMenu = DigestOut_ReadSource("games/oot/soh/SohGui/HostedMm/SohMenuHostedMmDevTools.cpp");
    if (hostedMenu.empty()) {
        printf("[TEST] FAIL: cannot read SohMenuHostedMmDevTools.cpp under RSBS_SOURCE_DIR\n");
        return TEST_FAIL;
    }
    // Scoped to the row's own statement inside AddMmDevToolsBlock: the warp-point
    // rows carry their own DISABLE_FOR_MM_NOT_IN_GAMEPLAY, so a whole-file scan
    // would stay green with this row's PreFunc deleted.
    const size_t blockStart = hostedMenu.find("void AddMmDevToolsBlock(");
    const size_t blockEnd = blockStart == std::string::npos ? std::string::npos : hostedMenu.find("\n}", blockStart);
    const size_t rowStart =
        blockStart == std::string::npos ? std::string::npos : hostedMenu.find("\"Popout Event Log\"", blockStart);
    if (blockEnd == std::string::npos || rowStart == std::string::npos || rowStart > blockEnd) {
        printf("[TEST] FAIL: Popout Event Log row is not in AddMmDevToolsBlock (SohMenuHostedMmDevTools.cpp)\n");
        return TEST_FAIL;
    }
    const size_t nextRow = hostedMenu.find("AddHostedMmWidget(", rowStart);
    const size_t rowEnd = (nextRow != std::string::npos && nextRow < blockEnd) ? nextRow : blockEnd;
    const std::string eventLogRow = hostedMenu.substr(rowStart, rowEnd - rowStart);
    if (eventLogRow.find("WIDGET_WINDOW_BUTTON") == std::string::npos ||
        eventLogRow.find(".CVar(RSBS_CVAR_MM_WINDOW_EVENT_LOG)") == std::string::npos ||
        eventLogRow.find(".WindowName(\"MM Event Log\")") == std::string::npos ||
        eventLogRow.find("!MM_DevTools_WarpPointAvailable()") == std::string::npos ||
        eventLogRow.find("DISABLE_FOR_MM_NOT_IN_GAMEPLAY") == std::string::npos ||
        eventLogRow.find("Tooltip(\"Enables the Event Log window. Majora's Mask only.\")") == std::string::npos) {
        printf("[TEST] FAIL: SohMenuHostedMmDevTools.cpp Popout Event Log row is missing its window button, CVar, "
               "window name, gameplay disable or tooltip\n");
        return TEST_FAIL;
    }
    printf("[TEST] leg (e): Dev Tools > General Popout Event Log row and availability gate verified\n");
    return TEST_PASS;
}

// #797, the source half of the OoTWindowsGate lock. The runtime half proves the
// wrapper gates; this proves production uses it: SohGui::SetupGuiElements must
// construct exactly the ten save/play-state windows through OoTActiveGated<>
// and every other window it constructs must be on the exempt list, so a window
// added upstream later has to be classified here before this row passes.
static bool OoTWindowsGate_ScanSetupGuiElements(void) {
    const std::string src = DigestOut_ReadSource("games/oot/soh/SohGui/SohGui.cpp");
    if (src.empty()) {
        printf("[TEST] FAIL: oot-windows-gate: cannot read games/oot/soh/SohGui/SohGui.cpp under RSBS_SOURCE_DIR\n");
        return false;
    }
    const size_t begin = src.find("void SetupGuiElements() {");
    const size_t end = begin == std::string::npos ? std::string::npos : src.find("\nvoid Destroy()", begin);
    if (begin == std::string::npos || end == std::string::npos) {
        printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements() not found in SohGui.cpp\n");
        return false;
    }
    const std::string body = src.substr(begin, end - begin);

    static const char* const kGated[] = {
        "SaveEditorWindow",
        "ValueViewerWindow",
        "MessageViewer",
        "ColViewerWindow",
        "GameplayStatsWindow",
        "CheckTracker::CheckTrackerWindow",
        "EntranceTracker::EntranceTrackerWindow",
        "HintTracker::HintTrackerWindow",
        "ItemTrackerWindow",
        "TimeSplitWindow",
    };
    // #797's census: no save/play-state reads (console, debuggers, input
    // viewer, mod menu, plandomizer, notifications, the four tracker settings
    // windows, which draw CVar rows only), already guarded (Additional Timers,
    // Actor Viewer, Anchor Room), or reading fileCreatedAt only on a user action
    // (Audio Editor, Cosmetics Editor).
    static const char* const kExempt[] = {
        "SohConsoleWindow",
        "SohGfxDebuggerWindow",
        "SohStatsWindow",
        "ModMenuWindow",
        "AudioEditor",
        "InputViewer",
        "InputViewerSettingsWindow",
        "CosmeticsEditorWindow",
        "ActorViewerWindow",
        "HookDebuggerWindow",
        "DLViewerWindow",
        "CheckTracker::CheckTrackerSettingsWindow",
        "EntranceTracker::EntranceTrackerSettingsWindow",
        "HintTracker::HintTrackerSettingsWindow",
        "ItemTrackerSettingsWindow",
        "PlandomizerWindow",
        "Notification::Window",
        "TimeDisplayWindow",
        "AnchorRoomWindow",
    };
    int gatedSeen[sizeof(kGated) / sizeof(kGated[0])] = {};
    int sites = 0;
    int wrapped = 0;
    bool ok = true;

    // #1132: the two SoH windows the unified Check Tracker and Item Tracker replace;
    // #1475 (lane H2): and SoH's Hint Tracker, which the combined Hint Tracker replaces.
    static const char* const kRetired[] = {
        "CheckTracker::CheckTrackerWindow",
        "ItemTrackerWindow",
        "HintTracker::HintTrackerWindow",
    };
    int retiredSeen[sizeof(kRetired) / sizeof(kRetired[0])] = {};
    static const std::string kRetiredWrap = "RetiredInSingleExe<";

    static const std::string kOpen = "std::make_shared<";
    static const std::string kWrap = "OoTActiveGated<";
    // W6-TIMERS (#1237) / W6-DEV (#1238): the gate that also hosts MM's body under MM; only SoH's Time Splits,
    // Message Viewer and Collision Viewer windows use it.
    static const std::string kHostingWrap = "OoTGatedHostingMm<";
    static const char* const kHosted[] = {
        "TimeSplitWindow",
        "MessageViewer",
        "ColViewerWindow",
    };
    int hostedSeen[sizeof(kHosted) / sizeof(kHosted[0])] = {};
    for (size_t at = body.find(kOpen); at != std::string::npos; at = body.find(kOpen, at + kOpen.size())) {
        const size_t typeBegin = at + kOpen.size();
        const size_t typeEnd = body.find(">(", typeBegin);
        if (typeEnd == std::string::npos) {
            printf("[TEST] FAIL: oot-windows-gate: unterminated make_shared at SetupGuiElements offset %zu\n", at);
            return false;
        }
        std::string type;
        for (char c : body.substr(typeBegin, typeEnd - typeBegin)) {
            if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
                type += c;
            }
        }
        sites++;
        const bool hosting = type.rfind(kHostingWrap, 0) == 0;
        if (type.rfind(kWrap, 0) == 0 || hosting) {
            wrapped++;
            const size_t wrapLen = hosting ? kHostingWrap.size() : kWrap.size();
            std::string inner = type.substr(wrapLen, type.size() - wrapLen - 1);
            if (hosting) {
                bool hostedKnown = false;
                for (size_t i = 0; i < sizeof(kHosted) / sizeof(kHosted[0]); i++) {
                    if (inner == kHosted[i]) {
                        hostedSeen[i]++;
                        hostedKnown = true;
                    }
                }
                if (!hostedKnown) {
                    printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements hosts MM in %s; only SoH's Time Splits, "
                           "Message Viewer and Collision Viewer windows host an MM body\n",
                           inner.c_str());
                    ok = false;
                }
            }
            // #1132 (ruling D1): SoH's Check Tracker and Item Tracker are retired,
            // registered for their hooks and never drawn (SohRetiredWindow.h).
            if (inner.rfind(kRetiredWrap, 0) == 0 && inner.back() == '>') {
                inner = inner.substr(kRetiredWrap.size(), inner.size() - kRetiredWrap.size() - 1);
                bool retiredKnown = false;
                for (size_t i = 0; i < sizeof(kRetired) / sizeof(kRetired[0]); i++) {
                    if (inner == kRetired[i]) {
                        retiredSeen[i]++;
                        retiredKnown = true;
                    }
                }
                if (!retiredKnown) {
                    printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements retires %s, which the unified windows do "
                           "not replace (#1132)\n",
                           inner.c_str());
                    ok = false;
                }
            }
            bool known = false;
            for (size_t i = 0; i < sizeof(kGated) / sizeof(kGated[0]); i++) {
                if (inner == kGated[i]) {
                    gatedSeen[i]++;
                    known = true;
                }
            }
            if (!known || type.back() != '>') {
                printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements wraps %s, which is not on the gated list\n",
                       type.c_str());
                ok = false;
            }
            continue;
        }
        bool classified = false;
        for (const char* exempt : kExempt) {
            classified = classified || type == exempt;
        }
        for (size_t i = 0; i < sizeof(kGated) / sizeof(kGated[0]); i++) {
            if (type == kGated[i]) {
                printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements constructs %s without OoTActiveGated<> "
                       "(it reads or writes OoT save/play state, #797)\n",
                       type.c_str());
                ok = false;
                classified = true;
            }
        }
        if (!classified) {
            printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements constructs %s, which is on neither the gated nor "
                   "the exempt list: classify it (#797)\n",
                   type.c_str());
            ok = false;
        }
    }
    for (size_t i = 0; i < sizeof(kGated) / sizeof(kGated[0]); i++) {
        if (gatedSeen[i] != 1) {
            printf("[TEST] FAIL: oot-windows-gate: %s is wrapped in OoTActiveGated<> %d times in SetupGuiElements, "
                   "want exactly 1\n",
                   kGated[i], gatedSeen[i]);
            ok = false;
        }
    }
    for (size_t i = 0; i < sizeof(kRetired) / sizeof(kRetired[0]); i++) {
        if (retiredSeen[i] != 1) {
            printf("[TEST] FAIL: oot-windows-gate: %s is constructed through RetiredInSingleExe<> %d times in "
                   "SetupGuiElements, want exactly 1: the unified window replaces it (#1132, ruling D1), and it must "
                   "stay registered, never drawn\n",
                   kRetired[i], retiredSeen[i]);
            ok = false;
        }
    }
    for (size_t i = 0; i < sizeof(kHosted) / sizeof(kHosted[0]); i++) {
        if (hostedSeen[i] != 1) {
            printf("[TEST] FAIL: oot-windows-gate: %s is constructed through OoTGatedHostingMm<> %d times in "
                   "SetupGuiElements, want exactly 1 (Time Splits, Message Viewer and Collision Viewer)\n",
                   kHosted[i], hostedSeen[i]);
            ok = false;
        }
    }
    std::string compactBody;
    compactBody.reserve(body.size());
    for (char c : body) {
        if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
            compactBody.push_back(c);
        }
    }
    static const char* const kHostMmMessageViewerCall =
        "messageViewerWindow->HostMm(MM_MessageViewer_HostedActive,MM_MessageViewer_DrawHostedElement,"
        "MM_MessageViewer_UpdateHostedElement);";
    if (compactBody.find(kHostMmMessageViewerCall) == std::string::npos) {
        printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements does not wire messageViewerWindow->HostMm("
               "MM_MessageViewer_HostedActive, MM_MessageViewer_DrawHostedElement, "
               "MM_MessageViewer_UpdateHostedElement) (#1238)\n");
        ok = false;
    }
    static const char* const kHostMmTimeSplitsCall =
        "timeSplitWindow->HostMm(MM_TimeSplits_HostedActive,MM_TimeSplits_DrawHostedElement);";
    if (compactBody.find(kHostMmTimeSplitsCall) == std::string::npos) {
        printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements does not wire timeSplitWindow->HostMm("
               "MM_TimeSplits_HostedActive, MM_TimeSplits_DrawHostedElement) with two pointers (#1238)\n");
        ok = false;
    }
    static const char* const kHostMmCollisionViewerCall =
        "colViewerWindow->HostMm(MM_CollisionViewer_HostedActive,MM_CollisionViewer_DrawHostedElement,"
        "MM_CollisionViewer_UpdateHostedElement);";
    if (compactBody.find(kHostMmCollisionViewerCall) == std::string::npos) {
        printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements wraps ColViewerWindow in OoTGatedHostingMm<> "
               "without wiring HostMm()\n");
        ok = false;
    }
    const int expectedSites = (int)(sizeof(kGated) / sizeof(kGated[0]) + sizeof(kExempt) / sizeof(kExempt[0]));
    if (wrapped != 10 || sites != expectedSites) {
        printf("[TEST] FAIL: oot-windows-gate: SetupGuiElements has %d make_shared sites (%d OoTActiveGated<>), want "
               "%d (10)\n",
               sites, wrapped, expectedSites);
        ok = false;
    }
    if (ok) {
        printf("[TEST] oot-windows-gate: source scan: %d windows in SetupGuiElements, %d through OoTActiveGated<>, the "
               "rest exempt\n",
               sites, wrapped);
    }
    return ok;
}

// #797. Same display-free bring-up as mm-trackers-gui: the GuiWindow ctors read
// ConsoleVariables. No ImGui context and no OTRGlobals::Instance, which is what
// makes the runtime half's tripwire hard.
TestResult Test_OoTWindowsGate(void) {
    printf("[TEST] oot-windows-gate: OoT's save/play-state windows, their menu embeds, its console commands and the "
           "Giant's Knife toggle gate on the active game (#797, #798)\n");

    if (!OoTWindowsGate_ScanSetupGuiElements()) {
        return TEST_FAIL;
    }

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return OoT_WindowsGate_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Backport M2, 2Ship c74ad0e38 (#1753): ImGui::BeginChild must ALWAYS be paired with
// ImGui::EndChild, whatever BeginChild returned. The mod menu called EndChild only
// inside `if (BeginChild(...))`, so a frame on which the child is clipped (BeginChild
// returns false: the Mod Menu window collapsed or sized so the child has no visible
// area) left the child window on ImGui's stack, which trips ImGui's stack-mismatch
// assert at the next End(). Our MM mod list (SohMenuComboMmMods.cpp) has no child; the
// hunk applies to OoT's mod_menu.cpp, the same code. The window cannot be drawn in the
// harness (it needs SohGui's menu), so this is a source scan scoped to the live
// "Enabled Mods" child: no EndChild inside its `if` body, and EndChild is the first
// statement after that body.
static TestResult Test_ModMenuChildScope(void) {
    printf("[TEST] mod-menu-child-scope: the mod menu's Enabled Mods child ends outside its BeginChild branch "
           "(2Ship #1753)\n");
    const std::string src = DigestOut_ReadSource("games/oot/soh/Enhancements/mod_menu.cpp");
    if (src.empty()) {
        printf("[TEST] FAIL: cannot read games/oot/soh/Enhancements/mod_menu.cpp under RSBS_SOURCE_DIR\n");
        return TEST_FAIL;
    }
    // The two needles are assembled from pieces: ui-parity-lint's S0 rule takes any file under src/common/ holding the
    // text of an ImGui call for a file that draws, and this row only reads another file's source.
    const std::string ns = "ImGui";
    const std::string opener = "if (" + ns + "::BeginChild(\"Enabled Mods\"";
    const std::string closer = ns + "::EndChild();";
    const size_t at = src.find(opener);
    if (at == std::string::npos || src.find(opener, at + 1) != std::string::npos) {
        printf("[TEST] FAIL: expected exactly one live `%s` in mod_menu.cpp\n", opener.c_str());
        return TEST_FAIL;
    }
    // The `if` body: from its opening brace to the matching closing brace.
    const size_t open = src.find('{', at);
    if (open == std::string::npos) {
        printf("[TEST] FAIL: the Enabled Mods `if` has no body\n");
        return TEST_FAIL;
    }
    int depth = 0;
    size_t close = std::string::npos;
    for (size_t i = open; i < src.size(); i++) {
        if (src[i] == '{') {
            depth++;
        } else if (src[i] == '}' && --depth == 0) {
            close = i;
            break;
        }
    }
    if (close == std::string::npos) {
        printf("[TEST] FAIL: the Enabled Mods `if` body is unterminated\n");
        return TEST_FAIL;
    }
    const std::string body = src.substr(open, close - open);
    if (body.find("EndChild") != std::string::npos) {
        printf("[TEST] FAIL: EndChild is inside the `if (BeginChild(\"Enabled Mods\"))` body: a clipped child "
               "(BeginChild false) is never ended\n");
        return TEST_FAIL;
    }
    const size_t next = src.find_first_not_of(" \t\r\n", close + 1);
    if (next == std::string::npos || src.compare(next, closer.size(), closer) != 0) {
        printf("[TEST] FAIL: the first statement after the Enabled Mods `if` body is not `%s`\n", closer.c_str());
        return TEST_FAIL;
    }
    printf("[TEST] mod-menu-child-scope: Enabled Mods child is ended unconditionally\n");
    return TEST_PASS;
}

// #935: libultraship's own `set` command (ConsoleWindow::SetCommand, registered by the Console window directly through
// Console::AddCommand, so #930's OoT wrapper never sees it) parsed its value with std::stof / std::stoul / std::stoi
// and caught nothing, and nothing above it catches either. A value CheckVarType classifies as a number but no parse
// accepts threw out of Ship::Console::Run and the process died (C++ exception 0xe06d7363). Each value below must now
// fail the command (non-zero, the console's own error line as its output) and leave the CVar as it was; a parsable
// value afterwards must still set it, so the guard did not simply disable the command. Display-free and ROM-free: the
// window is constructed and initialised (InitElement registers the commands) but never drawn.
static TestResult Test_ConsoleSetParseGuard(void) {
    printf("[TEST] console-set-parse-guard: `set` with a value it cannot parse fails the command instead of ending "
           "the process (#935)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    auto console = ctx->GetConsole();
    auto cvars = ctx->GetConsoleVariables();
    // Under `--test all` an earlier row's bring-up has already initialised a Console window on the shared Console;
    // Init again would only warn that `set` exists. Either way the handler must be the Console window's own, which
    // its description identifies (nothing else in the tree registers `set`).
    std::shared_ptr<Ship::ConsoleWindow> window;
    if (!console->HasCommand("set")) {
        window = std::make_shared<Ship::ConsoleWindow>("gConsoleEnabled", "Console");
        window->Init();
    }
    if (!console->HasCommand("set") || console->GetCommand("set").Description != "Sets a console variable.") {
        printf("[TEST] FAIL: console-set-parse-guard: `set` is not the Console window's own command\n");
        return TEST_FAIL;
    }

    const char* kVar = "gRsbsTest.ConsoleSetParseGuard";
    cvars->SetInteger(kVar, 7);

    struct Probe {
        const char* value;
        const char* why;
        const char* error;
    };
    const Probe kProbes[] = {
        { ".", "FLOAT, std::stof throws invalid_argument", "is not a number" },
        { "#", "RGBA, std::stoul(\"\") throws invalid_argument", "is not a number" },
        { "#zz", "RGBA, std::stoul throws invalid_argument", "is not a number" },
        { "#FFFFFFFFFFFFFFFFFFFF", "RGBA, std::stoul throws out_of_range", "is out of range" },
        { "99999999999", "INTEGER, std::stoi throws out_of_range", "is out of range" },
    };

    int failures = 0;
    for (const Probe& probe : kProbes) {
        const std::string line = std::string("set ") + kVar + " " + probe.value;
        const std::string want =
            std::string("[LUS] Could not set ") + kVar + ": '" + probe.value + "' " + probe.error + ".";
        printf("[TEST] console-set-parse-guard: running `%s` (%s)\n", line.c_str(), probe.why);
        fflush(stdout); // before the fix the process dies inside Run: keep the line that names the value
        std::string output;
        const int32_t rc = console->Run(line, &output);
        auto cvar = cvars->Get(kVar);
        const bool unchanged =
            cvar != nullptr && cvar->Type == Ship::ConsoleVariableType::Integer && cvar->Integer == 7;
        if (rc == 0 || output != want || !unchanged) {
            printf("[TEST] FAIL: console-set-parse-guard: `%s` returned %d with output \"%s\" (want non-zero and "
                   "\"%s\"); %s is %s\n",
                   line.c_str(), rc, output.c_str(), want.c_str(), kVar,
                   unchanged ? "unchanged" : "no longer the integer 7");
            failures++;
        } else {
            printf("[TEST] console-set-parse-guard: `%s` failed the command (returned %d): %s\n", line.c_str(), rc,
                   output.c_str());
        }
    }

    // Positive control: a parsable value still reaches the CVar through the same handler.
    {
        const std::string line = std::string("set ") + kVar + " 42";
        std::string output;
        const int32_t rc = console->Run(line, &output);
        const int32_t value = cvars->GetInteger(kVar, -1);
        if (rc != 0 || value != 42) {
            printf("[TEST] FAIL: console-set-parse-guard: `%s` returned %d with output \"%s\" and left %s = %d (want "
                   "0 and 42)\n",
                   line.c_str(), rc, output.c_str(), kVar, value);
            failures++;
        } else {
            printf("[TEST] console-set-parse-guard: `%s` set %s to %d\n", line.c_str(), kVar, value);
        }
    }

    cvars->ClearVariable(kVar);
    cvars->Save();

    if (failures != 0) {
        return TEST_FAIL;
    }
    printf("[TEST] console-set-parse-guard: %zu unparsable values failed the command and the process survived\n",
           sizeof(kProbes) / sizeof(kProbes[0]));
    return TEST_PASS;
}

// #539/#614: a CVar change on the unified menu path must re-arm MM's
// registrars, not only OoT's. Legs 1-5 (the original #539 lock) touch only
// the two registrar maps and a synthetic probe, so they never needed a
// Ship::Context. Leg 6 (#614) is different: RegisterAutosave was missing from
// MM's map entirely, and proving the fix means driving the REAL registrar
// through the REAL Autosave CVar and observing ITS OWN settled hook-registry
// state — which means CVarGetInteger/CVarSetInteger need a live
// ConsoleVariables, the same reason Test_MMRegistrarCoverage below needs this
// same bring-up. Legs 1-5 are unaffected by Context now being available; they
// still touch nothing but the registrar maps.
static TestResult Test_MMShipInitDriver(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return OoT_ShipInitMMDriver_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM registrar coverage (#516). Needs the same display-free shared bring-up as
// the Gui rows above, for a different reason: it drives the real MM_Rando_Init,
// whose ShipInit registrars and CVar-gated legs read the Ship::Context
// singleton's ConsoleVariables. Without it MM_Rando_Init dereferences a null
// singleton rather than reporting a clean failure.
TestResult Test_MMRegistrarCoverage(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_RegistrarCoverage_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM_GOAL's "Majora defeated" conjunct (#658, ADR 0010 D1). Needs the same
// display-free shared bring-up as the rows around it: the row drives
// MM_Rando_InitCore, whose ShipInit registrars read the Ship::Context
// singleton's ConsoleVariables, and that same call is what populates
// Rando::Logic::Regions for the fill-inertness leg. Bridge body in
// games/mm/2s2h/mm_majora_goal_test.cpp (extern "C" so MM headers never enter
// this multi-include TU). It brackets gSaveContext with a memcpy
// snapshot/restore, so it leaves the shared `--test all` process untouched.
extern "C" int MM_MajoraGoal_RunHeadless(void);

static TestResult Test_MMMajoraGoal(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_MajoraGoal_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// RO_CLOCK_SHUFFLE's Songs handlers (#678). Needs the same display-free shared
// bring-up as the rows above, for the narrowest of the usual reasons: the row
// drives MM's registrars through CVarSetInteger + MM_ShipInit_OnCVarChanged,
// and both read the Ship::Context singleton's ConsoleVariables. It leaves both
// CVars back at 0 and both registries drained, so it is order-free with respect
// to every other row.
static TestResult Test_MMClockShuffleSongs(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_ClockShuffleSongs_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1229. Same display-free shared bring-up as mm-clock-shuffle-songs. It
// restores the SaveContext image and MM_gPlayState and leaves the ClockShuffle
// hooks disarmed, so it has no ordering constraints.
static TestResult Test_MMClockShuffleFinalHours(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_ClockShuffleFinalHours_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1415. Same display-free shared bring-up as mm-clock-shuffle-final-hours,
// for two reasons: the row drives MM_Rando_InitCore, whose ShipInit registrars
// read the CVar store, and its sourced grant's arrival toast reaches the
// overlay's Emit, which reads it too; the overlay is muted so no toast reaches
// OoT's audio. It restores what it touches and leaves the ClockShuffle hooks
// disarmed; it must stay after mm-registrar-coverage in the table.
static TestResult Test_MMClockShuffleFirstArrival(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    CVarSetInteger("gSettings.Notifications.Mute", 1);
    const TestResult result = MM_ClockShuffleFirstArrival_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
    CVarClear("gSettings.Notifications.Mute");
    return result;
}

// #1071. Same display-free shared bring-up as mm-clock-shuffle-songs: the
// registrars it arms read CVars through the Ship::Context singleton. It restores
// the SaveContext image, MM_gPlayState, the event queue and the Story CVar and
// re-runs the IS_RANDO drive on the way out, so it has no ordering constraints.
static TestResult Test_MMSongTeacherHooks(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_SongTeacherHooks_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1426. Same display-free shared bring-up as mm-song-teacher-hooks: the registrars
// it drives read CVars through the Ship::Context singleton. It restores the
// SaveContext image, MM_gPlayState, sPlayerControlInput and every key it touches,
// and re-runs each key's drive and the IS_RANDO drive on the way out, so it has no
// ordering constraints.
static TestResult Test_MMRuntimeParity(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_RuntimeParity_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1754, #1755. Same display-free shared bring-up as mm-runtime-parity: the legs read CVars
// and drive ShipInit registrars through the Ship::Context singleton. It restores the
// SaveContext image, MM_gPlayState and every key it touches, and re-runs SariasSongHint()
// under the restored save, so its only constraint is to stay after mm-registrar-coverage
// (it registers hooks while it runs).
static TestResult Test_MMUpstreamFixes1754(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_UpstreamFixes1754_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1883 (tracker #1754): MM Better Owl Warp Menu (display-free shared bring-up for ShipInit and CVars).
static TestResult Test_MMBetterOwlWarpMenu(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_BetterOwlWarpMenu_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1919 (tracker #1917): MM No Random Drops stray fairy (display-free shared bring-up for ShipInit and CVars).
static TestResult Test_MMNoRandomDropsStrayFairy(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_NoRandomDropsStrayFairy_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1754: Song of Soaring and Bank Reward hint options. Same display-free shared bring-up as
// mm-upstream-fixes-1754: reads CVars and registers EnTimeTag/BankSignHint hooks, restoring
// everything it touches (including re-running both Init functions under the restored save).
static TestResult Test_MMHintOptions1754(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_HintOptions1754_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1754 / #1853: Transformation Mask Hints option. Same display-free shared bring-up as
// mm-hint-options-1754: reads CVars and registers EnTalk 0x1C18 hook, restoring everything
// it touches (including re-running InitEnTalkBehavior under the restored save).
static TestResult Test_MMTransformationMaskHints(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_TransformationMaskHints_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1587 stage A. Same display-free shared bring-up as mm-upstream-fixes-1754: MM's
// GeneratePools reads CVars, and the Saria's Song legs drive ShipInit-registered hooks
// through the Ship::Context singleton. Both restore everything they touch; the hooks
// row re-runs SariasSongHint() under the restored save, so it stays after
// mm-registrar-coverage (it registers hooks while it runs).
static TestResult Test_MMSharedSongPoolSkip(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_SharedSongPoolSkip_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMSharedSariaHooks(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_SharedSariaHooks_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1755. Same display-free shared bring-up as mm-runtime-parity: the registrars
// it drives read CVars through the Ship::Context singleton. It restores
// gSaveContext, MM_gPlayState and both CVars on the way out, so it has no
// ordering constraints.
static TestResult Test_MMCutsceneSkips(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_CutsceneSkips_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1216. Same display-free shared bring-up as mm-song-teacher-hooks. Restores
// the SaveContext image and MM_gPlayState and re-runs OnFileLoad on the way
// out, so it has no ordering constraints.
static TestResult Test_MMGalleryRupeeStandIn(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_GalleryRupeeStandIn_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1219. Same bring-up and cleanup as mm-gallery-rupee-stand-in.
static TestResult Test_MMDoggyRaceReward(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_DoggyRaceReward_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1220. Same bring-up and cleanup as mm-gallery-rupee-stand-in, plus the
// ShipInit "IS_RANDO" drive and the Story CVar, restored like
// mm-song-teacher-hooks does.
static TestResult Test_MMMinigameRepeatGuards(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_MinigameRepeatGuards_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1203. Same bring-up as mm-song-teacher-hooks (the behaviour registrars read
// CVars). Restores the SaveContext image and MM_gPlayState and re-runs
// ActorBehavior::OnFileLoad on the way out, so it has no ordering constraints.
static TestResult Test_MMMonkeyDestroySonata(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_MonkeyDestroySonata_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1203 guards. Same bring-up as mm-monkey-destroy-sonata; each restores what it
// writes, so neither has ordering constraints.
static TestResult Test_MMCrossingSongPlayable(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_CrossingSongPlayable_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1062/#1099 guard. Same bring-up (CVars); restores every CVar it touches and
// the ocarina state, so it has no ordering constraints.
static TestResult Test_MMOcarinaDpadNotes(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_OcarinaDpad_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1235's live volume apply (see the extern decl beside oot-audio-init-guard). The display-free shared bring-up,
// because the row writes the five shared volume keys.
static TestResult Test_MMVolumeLiveApply(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_VolumeLiveApply_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMWoodfallSonataTrigger(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_WoodfallSonataTrigger_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Tree shuffle (#1121). Same display-free bring-up as mm-song-teacher-hooks: the
// option table, the page view model and the hook registries are all in the
// link, and the CVar store must exist.
static TestResult Test_MMTreeShuffle(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_TreeShuffle_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMTreeShuffleHooks(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_TreeShuffleHooks_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Wonder item shuffle (#1406). Same display-free bring-up as mm-tree-shuffle.
static TestResult Test_MMWonderItems(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_WonderItems_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMWonderItemsHooks(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_WonderItemsHooks_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Beehive shuffle and the extra / Keaton grass rows (#1410). Same display-free
// bring-up as mm-tree-shuffle.
static TestResult RunMMHiveGrassRow(int (*run)(void)) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return run() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMHiveShuffle(void) {
    return RunMMHiveGrassRow(MM_HiveShuffle_RunHeadless);
}

static TestResult Test_MMExtraGrassShuffle(void) {
    return RunMMHiveGrassRow(MM_ExtraGrassShuffle_RunHeadless);
}

static TestResult Test_MMHiveGrassShuffleHooks(void) {
    return RunMMHiveGrassRow(MM_HiveGrassShuffleHooks_RunHeadless);
}

// Butterfly shuffle (#1407). The tree rows' bring-up.
static TestResult Test_MMButterflyShuffle(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_ButterflyShuffle_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMButterflyShuffleHooks(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_ButterflyShuffleHooks_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The MM price modes (#1427). Same display-free bring-up as mm-tree-shuffle: the
// option table, the page view model and the region graph are all in the link,
// and the CVar store must exist.
static TestResult Test_MMShopPrices(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_ShopPrices_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMShopPricesPool(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_ShopPricesPool_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The Tingle maps (#1499). Same display-free bring-up as mm-shop-prices-pool.
static TestResult Test_MMTingleMapPool(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_TingleMapPool_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

static TestResult Test_MMTingleMapDisplay(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_TingleMapDisplay_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Backport M8: the ocarina-dive trio. Same display-free bring-up as mm-tingle-map-pool.
static TestResult Test_MMOcarinaDive(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_OcarinaDive_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1843: Fierce Deity sheaths modding hook. Same display-free bring-up as mm-ocarina-dive.
static TestResult Test_MMFierceDeitySheaths(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_FierceDeitySheaths_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #682's evidence half. Same display-free shared bring-up and the same reason as
// mm-clock-shuffle-songs: it drives MM's registrars through CVarSetInteger +
// MM_ShipInit_OnCVarChanged, and reads the Ship::Context singleton's
// ConsoleVariables. It leaves every key at 0 and every probed registry drained
// (its leg 4 is that assertion), so it is order-free with respect to every other
// row -- including mm-registrar-coverage, which asserts OnGameStateDrawFinish is
// empty before its own bring-up.
static TestResult Test_MMEnhancementToggles(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_EnhancementToggles_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The entrance -> region cache's registration boundary (#659). Same display-free
// shared bring-up as the rows above, for the same reason mm-registrar-coverage
// needs it: it drives the real MM_Rando_Init, whose ShipInit registrars read the
// Ship::Context singleton's ConsoleVariables.
//
// ORDER-SENSITIVE IN ONE DIRECTION ONLY. Its probe leg needs a process where
// MM_Rando_Init has not yet run, which is exactly this row's own CTest process;
// inside `--test all` mm-registrar-coverage has already run it (irreversibly),
// and the probe reports itself as not run rather than passing vacuously. The
// boundary lock below it needs no freshness and runs either way. Nothing it
// touches outlives it: the region graph is snapshotted and restored, and the
// cache is left rebuilt against the complete graph.
static TestResult Test_MMEntranceRegionCache(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_EntranceRegionCache_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Cross-game spoiler window (#496, ADR 0008). Same bring-up as the MM tracker
// bridge above and for the same reason: the test constructs real
// Ship::GuiWindow objects on a standalone Ship::Gui, and the GuiWindow ctor
// reads its visibility CVar off the Ship::Context singleton's
// ConsoleVariables. Without this the ctor dereferences a null singleton.
TestResult Test_ComboSpoilerWindow(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return Combo_SpoilerWindow_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM randomizer options pages' view model (ADR 0004's 2026-09-27 host
// amendment). Same bring-up as the two Gui bridges above and for the same reason.
TestResult Test_ComboMMOptionsPage(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return Combo_MMOptionsPage_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Combo tracker adapters (#458). No Gui, but the OoT-side authoring seam
// constructs a real Rando::Context, so it gets the same display-free bring-up
// as the Gui bridges (cheap insurance against ctor-time singleton reads).
TestResult Test_ComboTrackerView(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return Combo_TrackerView_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #575 H3c: MM's hints name the OoT area of an MM item hosted in OoT. The same
// display-free bring-up as the tracker view above: the purchasable hint reads
// OoT's check status through that view, over an authored Rando::Context.
TestResult Test_MmHintCrossedArea(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MmHintCrossedArea_RunHeadless();
}

// OoT's check state follows the loaded half (#849, #803). The same display-free
// bring-up as the tracker view above: the row authors a real Rando::Context.
TestResult Test_OoTCheckStateLoad(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return OoT_CheckStateLoad_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1635: a held or queued OoT crossing host survives a save and quit. The same
// display-free bring-up as Test_OoTCheckStateLoad: the row authors a real
// Rando::Context and loads through OoT's OnLoadFile seam.
static TestResult Test_ForeignHoldSurvivesQuitOoT(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoT_ForeignHoldSurvivesQuit_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1635, the MM twin: MM's durable `eligible` already survives every path. The
// Song of Time leg arms the rando through the production load path
// (ShipInit::Init("IS_RANDO") re-drives registrars that read CVars), so the row
// takes the same display-free bring-up as mm-cycle-razor-sword, which drives the
// identical DriveRandoLoad + Song of Time (alone in its process, as CTest runs
// it, the Ship::Context singleton is otherwise null and the row crashes).
static TestResult Test_ForeignHoldSurvivesQuitMM(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_ForeignHoldSurvivesQuit_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1298, #1302: an MM Pause Menu Save commits both halves, persists and clears
// pauseSaveEntrance + shipSaveInfo.respawn, and reconciles both games' check
// trackers on reload. Same display-free bring-up as Test_OoTCheckStateLoad.
TestResult Test_MMPauseSaveReload(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_PauseSaveReload_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The Deku Theater leader's prize under the randomizer (#1217). The same
// display-free bring-up as the row above: the row authors a real Rando::Context.
TestResult Test_OoTDekuTheaterPrize(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoT_DekuTheaterPrize_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// SoH 63597ec63's game-side hunks (#1800): the real VB_SPEAK hook and Talon's
// real cucco-game frame on a stub play state. The same display-free bring-up as
// the row above: the row authors a real Rando::Context.
TestResult Test_OoTDivingZoraTalonCucco(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoT_DivingZoraTalonCucco_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Backport bundle O6: HasItem's folded boss souls and overworld door keys, and the
// shuffled-drop despawn exemption. The same display-free bring-up as the row
// above: the row authors a real Rando::Context.
TestResult Test_OoTHasItemFold(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoT_HasItemFold_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The load reconciles OoT with the shared pool (#1163, #1159). The same
// display-free bring-up as the row above: the seam it drives is the same one.
TestResult Test_SharedPoolLoadReconcile(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoT_LoadReconcile_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Combo tracker window (#458, ADR 0008). Same bring-up as the Gui bridges
// above and for the same reason (GuiWindow ctors read ConsoleVariables off
// the Ship::Context singleton).
TestResult Test_ComboTrackerWindow(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return Combo_TrackerWindow_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The combined Hint Tracker (#1475 lane H2). The Check Tracker window's bring-up,
// for the same reason (GuiWindow ctors read ConsoleVariables off the singleton).
TestResult Test_ComboHintTrackerWindow(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return Combo_HintTrackerWindow_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Unified item view (#458 U1a). No Gui; the display-free bring-up because the
// shared group reads the ocarina kind's arming, which resolves a CVar before a
// world exists.
TestResult Test_ComboItemView(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return Combo_ItemView_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The same view over the save Ship of Harkinian's own new-file path authors
// (#873). Save_InitFile reads OTRGlobals and SaveManager::Instance, which only
// the full OoT bring-up constructs, so the rando tier's bring-up (display).
TestResult Test_ComboItemViewNewFile(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char civArg0[] = "redship";
    static char* civArgv[] = { civArg0, nullptr };
    InitOTRForMMFirstBoot(1, civArgv);
    return Combo_ItemView_NewFileRunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/oot_debug_save_flags_test.cpp (#1879, SoH 7459f6b90, upstream PR 7311):
// SetDebugRandoAbilities / InitDebugSave / InitFileMaxed over Save_InitFile(1).
extern "C" int OoT_DebugSaveFlags_RunHeadless(void);

TestResult Test_OoTDebugSaveFlags(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char dsfArg0[] = "redship";
    static char* dsfArgv[] = { dsfArg0, nullptr };
    InitOTRForMMFirstBoot(1, dsfArgv);
    return OoT_DebugSaveFlags_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/oot_file_select_hide_quests_test.cpp (#1907, upstream PR 7093 +
// upstream PR 7210): File Select quest visibility, NextVisibleQuest seam,
// ConfigVersion 12 migration, and FileSelect.* ShipInit registrars.
extern "C" int OoT_FileSelectHideQuests_RunHeadless(void);

TestResult Test_OoTFileSelectHideQuests(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char fshqArg0[] = "redship";
    static char* fshqArgv[] = { fshqArg0, nullptr };
    InitOTRForMMFirstBoot(1, fshqArgv);
    return OoT_FileSelectHideQuests_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Unified Item Tracker overlay (#458 U2). The Gui bridges' bring-up (GuiWindow
// ctors read ConsoleVariables off the Ship::Context singleton).
TestResult Test_ComboItemTrackerWindow(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return Combo_ItemTrackerWindow_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM option TABLE lock (#497 step 4, #499 step 5). No Gui, but it reads and
// writes the option CVars through the real ConsoleVariables store, so it needs
// the same display-free bring-up.
TestResult Test_MMRandoOptions(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_RandoOptions_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1502: MM's placement settings as the single bag's host groups. ROM-free and
// display-free: the static tables, the registered MM engine's `hostGroups`, and
// the live save's option slots it sets and restores; MM_RandoOptions' bring-up.
TestResult Test_MMPlacementConfinement(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_PlacementConfinement_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1542 (D2): the pair's one songs setting, pure plus source anchors; the KEEP and
// DROP invalidations need the CVar store, so MM_RandoOptions' bring-up.
TestResult Test_PairSongsMapping(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return PairSongsMapping_Run();
}

// #1542 (S0): the song checks as cross-game hosts. Neither row needs a CVar for
// its own decisions, but OoT's item table (TestNamedItem), the location table and
// MM's rando registrars (mm-song-host-guard: OnFileLoad and ShipInit::Init) are
// brought up as pair-songs-mapping and mm-cycle-razor-sword bring them up.
TestResult Test_SongCheckTables(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return SongCheckTables_Run();
}

TestResult Test_MMSongHostGuard(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MMSongHostGuard_Run();
}

// Paired MM PROFILE lock (#499 steps 2-4). Drives the real resolver over a
// zeroed MM SaveContext — no fill, no region graph, no window — which is the
// whole point of extracting it out of OnFileCreate.
TestResult Test_MMPairedProfile(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_PairedProfile_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1587 stage A: the Shared Sun's / Saria's Song force MM's own rows. The same
// bring-up as mm-paired-profile (the CVar store; the resolver reads the rule keys).
TestResult Test_MMSharedSongRowCoupled(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_SharedSongRowCoupled_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM per-trick TABLE lock (#578 part 1). Same display-free bring-up as the two
// rows above: no Gui and no region graph, but it reads and writes the
// gRando.Tricks.* CVars through the real ConsoleVariables store and drives the
// real ResolvePairedProfile.
TestResult Test_MMTrickTable(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_TrickTable_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Randomizer > MM Locations' model (#1101 lane R3). The bring-up mm-trick-table
// uses: no Gui and no region graph, the real ConsoleVariables store, and the
// real MM_Rando_ComputeProfileStamp.
TestResult Test_MMLocations(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_LocationsView_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM trick GATE lock on the live region graph (#578 finding (b)). Needs MM's
// boot, because Rando::Logic::Regions is populated by ShipInit registrars — the
// same requirement (and the same bring-up) as mm-rando-gen, so `--test all`
// skips it and it runs as a rando-label CTest.
TestResult Test_MMTrickGbtGate(void) {
    printf("[TEST] mm-trick-gbt-gate: the GBT boss-key edge is gated on MMRT_GBT_BOSS_KEY_ICE (#578)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_TrickGbtGate_RunHeadless();
    printf("[TEST] %s: MM trick GBT gate rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// The red/green lock on part 2's trick bindings (#578 part 2). Same bring-up and
// the same reason as mm-trick-gbt-gate above: every edge it evaluates is a
// std::function inside the ShipInit-populated Rando::Logic::Regions, so `--test
// all` skips it and it runs as a rando-label CTest.
TestResult Test_MMTrickBindings(void) {
    printf("[TEST] mm-trick-bindings: part 2's trick bindings each move their own edge (#578)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_TrickBindings_RunHeadless();
    printf("[TEST] %s: MM trick bindings rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// MM's REAL ComboLogicEngine, behind lane K1's coordinator surface (#645
// increment 3). Same bring-up and the same reason as the two trick rows above:
// every answer the engine gives comes from a std::function inside the
// ShipInit-populated Rando::Logic::Regions, and the row runs the real
// CrawlReachableRegions and Rando::GiveItem paths — so `--test all` skips it and
// it runs as a rando-label CTest. The coordinator itself is locked over synthetic
// stub engines by the three combo-logic-* rows, which need neither.
extern "C" int MM_ComboLogicEngine_RunHeadless(void);

TestResult Test_MMComboLogicEngine(void) {
    printf("[TEST] mm-combo-logic-engine: MM's registered ComboLogicEngine against the real region graph (#645)\n");

    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);

    int rc = MM_ComboLogicEngine_RunHeadless();
    printf("[TEST] %s: MM combo-logic engine rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// Spoiler-drop identity gate (#610). Drives the REAL spoiler-LOAD consumer pair
// (Rando::Spoiler::LoadFromFile + ApplyToSaveContext — the two calls
// OnFileCreate's LOAD branch makes) over a spoiler written by the real writer
// and staged the way HandleFileDropped stages one. Needs the shared bring-up:
// the spoiler path resolves against the live Ship::Context's app directory and
// the refusal surfaces through the shared notification overlay.
TestResult Test_MMSpoilerIdentity(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_SpoilerIdentity_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// MM spoiler-drop toast (#1887, upstream PR 1732): HandleFileDropped emits
// unmuted toasts through the shared notification overlay; mute the player-level
// setting here so OoT's Audio_PlaySoundGeneral stays out of a display-free row.
TestResult Test_MMSpoilerDropToast1755(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    CVarSetInteger("gSettings.Notifications.Mute", 1);
    const TestResult result = MM_SpoilerDropToast1755_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
    CVarClear("gSettings.Notifications.Mute");
    return result;
}

// 2Ship backport M4 (#1775, #1478): the Check Tracker heads five scenes with
// their plain names and the Combo Tracker's MM pane says the same words, and
// ApplyToSaveContext refuses a spoiler naming an unknown item but keeps a
// cross-game host's label. Same bring-up as mm-spoiler-identity.
TestResult Test_MMRandoPolish(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_RandoPolish_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Foreign-pickup durable-record gate (#610), the defense-in-depth half: a
// populated placement table with no live pairing must author no shared-item
// record. Same bring-up as its sibling for consistency; the gate itself reads
// only gComboCtx.
TestResult Test_MMForeignPickupGate(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_ForeignPickupGate_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1055: a paired spoiler whose seed-named file is another identity's goes to
// <seed>-<fingerprint>.json. File I/O in a per-process scratch directory and
// gComboCtx only: no bring-up.
TestResult Test_MMPairedSpoilerName(void) {
    return MM_PairedSpoilerName_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The COMBO-LEVEL arrival identity gate (#498, ADR 0011 increment 1). Drives
// the REAL MM_Rando_PairOnCrossGameArrival: a divergent frozen record must
// refuse through the #533/#568 surface AND name the diverged rule (the
// capability ADR 0011 decision 1.1 justification 2 claims, without which the
// twelve-byte record buys display alone), while a legacy pair freezes the
// shipped defaults instead of being orphaned. Needs the shared bring-up: the
// refusal surfaces through the shared notification overlay, and the MM-profile
// leg the gate reaches first resolves against MM's option tables.
TestResult Test_MMComboSettingsGate(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_ComboSettingsGate_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #952: the same bring-up, for the CVar store MM's profile stamp reads.
// Assertions in tests/test_combo_identity_display.c.
TestResult Test_ComboIdentityDisplay(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return ComboIdentityDisplay_RunHeadless();
}

// #1044: the seed package's container (tests/test_seed_package.c). Display-free.
TestResult Test_SeedPackageContainer(void) {
    printf("[TEST] seed-package-container: entries round-trip, refusals name their cause, the name and the "
           "generator check (#1044)\n");
    return SeedPackageContainer_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1044: the production load refuses a package from another generator version
// before applying anything (tests/test_seed_package.c). Display-free.
TestResult Test_SeedPackageGeneratorRefused(void) {
    printf("[TEST] seed-package-generator-refused: a package from another generator version is refused (#1044)\n");
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    return SeedPackageGeneratorRefused_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// The tier-4 authoring surface (ADR 0011 increment 2). Needs the shared
// bring-up because the five keys live in the CVar store on the Ship::Context
// singleton, and libultraship's C bridge dereferences that singleton without
// checking; the increment-1 rows in the same file run without one on purpose.
TestResult Test_ComboSettingsAuthoring(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return Combo_SettingsAuthoring_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1065: the Shared Lens of Truth's rule row reads and writes its tier-4 key, so
// it needs the CVar store: the same bring-up as combo-settings-authoring.
TestResult Test_SharedLensRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return SharedLensRule_Run();
}

// #1369: the Shared Swim rule row reads and writes its tier-4 keys, the same
// bring-up as shared-lens-rule.
TestResult Test_SharedSwimRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return SharedSwimRule_Run();
}

// #1652 A0: the bag-shuffle row writes OoT's option CVars and a real .redsave,
// the same bring-up as combo-item-rules-second-word.
TestResult Test_ComboBagShuffleFrozen(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return ComboBagShuffleFrozen_Run();
}

// #1066: the shared songs' rule rows, the same bring-up as shared-lens-rule.
TestResult Test_SharedSongsRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return SharedSongsRule_Run();
}

// #1587 S1: the Shared Sun's Song and Shared Saria's Song rules, the same bring-up
// as shared-songs-rule (the CVar store and the shared registrars).
TestResult Test_SharedSunSariaRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return SharedSunSariaRule_Run();
}

// #1587 S2: the Shared Sun's Song and Shared Saria's Song members through the real
// shims. ROM-free and no bring-up, as shared-warp-songs-merge: the rules are frozen
// directly and nothing it calls reads a CVar.
TestResult Test_SharedSunSariaMerge(void) {
    return SharedSunSariaMerge_Run();
}

// #968: the shared arrows' rule rows, the same bring-up as shared-lens-rule.
TestResult Test_SharedArrowsRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return SharedArrowsRule_Run();
}

// #978: the shared masks' rule rows, the same bring-up as shared-lens-rule.
TestResult Test_SharedMasksRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return SharedMasksRule_Run();
}

// #969: the Bunny Hood's speed in Hyrule under the frozen rule. Needs only the
// console variables, the rule rows' bring-up.
TestResult Test_SharedMasksBunnyBoost(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return SharedMasksBunnyBoost_Run();
}

// #979: the Blast Mask's Cross-Game Rules rows, the same bring-up as
// shared-masks-rule.
TestResult Test_BlastMaskOoTRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return BlastMaskOoTRule_Run();
}

// #1615: headless OoT Blast Mask shrub-cutting + Market guard house world.pos
// lock, with display-free CVar store bring-up.
TestResult Test_BlastMaskOoTShrubGuardHouse(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return BlastMaskOoTShrubGuardHouse_Run();
}

// #979: the Stone Mask's Cross-Game Rules rows, the Blast Mask's bring-up.
TestResult Test_StoneMaskOoTRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return StoneMaskOoTRule_Run();
}

// #980: the Gerudo, Skull and Spooky Masks (MM)'s Cross-Game Rules rows, the Blast
// Mask's bring-up.
TestResult Test_OoTMasksMMRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoTMasksMMRule_Run();
}

// #1169 XW2: the second rules word's fourteen keys read and write the CVar
// store, the same bring-up as blast-mask-oot-rule.
TestResult Test_ComboItemRulesSecondWord(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return ComboItemRulesSecondWord_Run();
}

// #1169 XW6: OoT's free-play checker reads a CVar on every note (func_800ED200),
// so oot-soaring-matcher needs the same bring-up; without it the row crashed on
// every compiler.
TestResult Test_OoTSoaringMatcher(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoTSoaringMatcher_Run();
}

// #1169 XW5: the MM warp songs' pool reads the CVar store (GeneratePools) and a
// .redsave load compares the warp-song keys, the same bring-up as
// combo-item-rules-second-word.
TestResult Test_MMWarpSongsItems(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MMWarpSongsItems_Run();
}
TestResult Test_MMWarpSongsOwnership(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MMWarpSongsOwnership_Run();
}

// #1169 XW7: playing them. The same bring-up as mm-warp-songs-items: the MM rows
// drive the ocarina path, which reads the CustomOcarina CVars, and the common row
// round-trips a seed package's world record and the file-create invalidation.
static TestResult Test_MMWarpSongPlayRow(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MMWarpSongPlay_Run();
}
static TestResult Test_MMWarpSongMatcher(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_WarpSongPlay_MatcherRunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
static TestResult Test_MMWarpSongDeparture(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MM_WarpSongPlay_DepartureRunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1587 T: the same bring-up as mm-warp-song-play; MM's half swaps in a stand-in
// play state and message table and reads no CVar.
static TestResult Test_MMSunSongPlayedText(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MMSunsSongPlayedText_Run();
}
// #1587 S: the same bring-up; MM's half swaps in a stand-in play state, message
// table and combo record and reads no CVar.
static TestResult Test_MMSariaSongPlayedText(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return MMSariasSongPlayedText_Run();
}
// #1169 XW13: no bring-up: the row reads no CVar and no play state.
static TestResult Test_MMWarpDriveSeam(void) {
    return MMWarpDriveSeam_Run();
}

// The combo settings pane's window (ADR 0011 increment 2). Same bring-up as
// the Gui bridges above and for the same reason.
TestResult Test_ComboSettingsWindow(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return Combo_SettingsWindow_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #970: the Shared Bottles record row reads gCombo.Rando.SharedBottles, which
// lives in the CVar store on the Ship::Context singleton, so it needs the same
// display-free bring-up. Assertions in tests/test_shared_bottles.c.
TestResult Test_SharedBottlesRule(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared bring-up failed\n");
        return TEST_FAIL;
    }
    return SharedBottlesRule_Run();
}

// #1047: the trap row sets the gRando.Traps.* CVars, which live on the
// Ship::Context singleton, so it needs the same display-free bring-up.
TestResult Test_MmTrapRollFrozen(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared bring-up failed\n");
        return TEST_FAIL;
    }
    return MmTrapRollFrozen_Run();
}

// #1424: the parity row sets SoH's ExtraTraps.* CVars, which live on the
// Ship::Context singleton, so it needs the same display-free bring-up.
TestResult Test_TrapTypeParity(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared bring-up failed\n");
        return TEST_FAIL;
    }
    return TrapTypeParity_Run();
}

// #1060: the row sets SoH's and MM's get-item CVars, which live on the
// Ship::Context singleton, so it needs the same display-free bring-up.
TestResult Test_MmGetItemPresentation(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared bring-up failed\n");
        return TEST_FAIL;
    }
    return MmGetItemPresentation_Run();
}

// #1173: the reticle rows set the HookshotableReticle and cosmetics CVars,
// which live on the Ship::Context singleton, so they need the same bring-up.
TestResult Test_OotHookshotReticleColour(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared bring-up failed\n");
        return TEST_FAIL;
    }
    return OotHookshotReticleColour_Run();
}

TestResult Test_MmHookshotReticleColour(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: the display-free shared bring-up failed\n");
        return TEST_FAIL;
    }
    return MmHookshotReticleColour_Run();
}

// ADR 0009 decision 4b (#590/#625): MM's cross-game death-decline exit is an
// autosave point iff the Autosave enhancement is on. Needs the shared bring-up
// for ONE reason: the lock arms and disarms the REAL RegisterAutosave through
// the Autosave CVar (CVarSetInteger), and the CVar bridge dereferences the
// Ship::Context singleton unconditionally. The exit under test needs no
// Context of its own -- it reads the registrar's armed state, not the CVar --
// which is what lets mm-unified-save-capture's check 13 keep driving the same
// exit Context-free.
TestResult Test_MMDeathDeclineAutosave(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }

    return MM_DeathDeclineAutosave_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The OoT combo-logic engine over the real rando graph (#645, lane K2a). The
// wrapper owns the display-free bring-up because CreateHarnessStyleContext is a
// file-static defined above here but BELOW the tests/ include block, which is the
// same reason Test_CrossGameModel is split this way.
TestResult Test_OoTLogicExport(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char oleArg0[] = "redship";
    static char* oleArgv[] = { oleArg0, nullptr };
    InitOTRForMMFirstBoot(1, oleArgv);
    return OoTLogicExport_Run();
}

// Increment 3's two measurements (#645, lane K3). Same split and the same
// bring-up as Test_OoTLogicExport above: the body needs a real OoT generation AND
// MM's rando graph, and CreateHarnessStyleContext is a file-static defined below
// the tests/ include block, so the bring-up lives in the wrapper.
TestResult Test_ComboLogicMeasure(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char clmArg0[] = "redship";
    static char* clmArgv[] = { clmArg0, nullptr };
    InitOTRForMMFirstBoot(1, clmArgv);
    return ComboLogicMeasure_Run();
}

// The NULL-play give probe (#645, lane K3). Its own dispatch rather than an env
// mode of combo-logic-measure, because as an env mode an exported
// RSBS_COMBO_MEASURE_PROBE turned that measuring row into a green no-op that ran no
// generation and no assertion but S1 — and CTest does not scrub the inherited
// environment. It has NO CTest row: its intended outcome is an access violation on
// a bad id, which is a diagnostic, not a lock. Same bring-up as its sibling.
TestResult Test_ComboLogicGiveProbe(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char clgpArg0[] = "redship";
    static char* clgpArgv[] = { clgpArg0, nullptr };
    InitOTRForMMFirstBoot(1, clgpArgv);
    return ComboLogicGiveProbe_Run();
}

// The multiplicity ruling over both real engines (#645). Same bring-up split as
// Test_ComboLogicMeasure above, for the same reason.
TestResult Test_ComboLogicMultiplicity(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char clxArg0[] = "redship";
    static char* clxArgv[] = { clxArg0, nullptr };
    InitOTRForMMFirstBoot(1, clxArgv);
    return ComboLogicMultiplicity_Run();
}

// The single-bag fill at the creation event over both real engines (lane K11).
// Same bring-up split as Test_ComboLogicMeasure above, for the same reason.
TestResult Test_ComboSingleBag(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char csbArg0[] = "redship";
    static char* csbArgv[] = { csbArg0, nullptr };
    InitOTRForMMFirstBoot(1, csbArgv);
    return ComboSingleBag_Run();
}

// #1065: the shared lens's bag row over a real generation. Same bring-up as
// combo-single-bag, for the same reason.
TestResult Test_SharedLensBag(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char slbArg0[] = "redship";
    static char* slbArgv[] = { slbArg0, nullptr };
    InitOTRForMMFirstBoot(1, slbArgv);
    return SharedLensBag_Run();
}

// #1066: the shared songs' bag rows over a real generation, shared-lens-bag's
// bring-up.
TestResult Test_SharedSongsBag(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char ssbArg0[] = "redship";
    static char* ssbArgv[] = { ssbArg0, nullptr };
    InitOTRForMMFirstBoot(1, ssbArgv);
    return SharedSongsBag_Run();
}

// #1085: one copy of each shared song per Shuffle Songs value (0 Off, 1 Song
// Locations, 2 Dungeon Rewards, 3 Anywhere), shared-lens-bag's bring-up.
static TestResult SharedSongsOneCopyRow(int shuffleSongs, int mmShuffleSongs) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char ssoArg0[] = "redship";
    static char* ssoArgv[] = { ssoArg0, nullptr };
    InitOTRForMMFirstBoot(1, ssoArgv);
    return SharedSongsOneCopy_Run(shuffleSongs, mmShuffleSongs);
}
TestResult Test_SharedSongsOneCopyOff(void) {
    return SharedSongsOneCopyRow(0, -1);
}
TestResult Test_SharedSongsOneCopySongLocations(void) {
    return SharedSongsOneCopyRow(1, -1);
}
TestResult Test_SharedSongsOneCopyDungeonRewards(void) {
    return SharedSongsOneCopyRow(2, -1);
}
TestResult Test_SharedSongsOneCopyAnywhere(void) {
    return SharedSongsOneCopyRow(3, -1);
}
// #1502: OoT's songs Anywhere (3), MM's Shuffle Songs Vanilla (2).
TestResult Test_SharedSongsOneCopyMMVanilla(void) {
    return SharedSongsOneCopyRow(3, 2);
}

// #1169 XW10: one copy of each SHARED WARP SONG per Shuffle Songs value, and the
// edges, shared-songs-one-copy's bring-up.
static TestResult SharedWarpSongsRow(int shuffleSongs) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char swsArg0[] = "redship";
    static char* swsArgv[] = { swsArg0, nullptr };
    InitOTRForMMFirstBoot(1, swsArgv);
    return shuffleSongs < 0 ? SharedWarpSongsEdges_Run() : SharedWarpSongsOneCopy_Run(shuffleSongs);
}
TestResult Test_SharedWarpSongsOneCopyOff(void) {
    return SharedWarpSongsRow(0);
}
TestResult Test_SharedWarpSongsOneCopySongLocations(void) {
    return SharedWarpSongsRow(1);
}
TestResult Test_SharedWarpSongsOneCopyDungeonRewards(void) {
    return SharedWarpSongsRow(2);
}
TestResult Test_SharedWarpSongsOneCopyAnywhere(void) {
    return SharedWarpSongsRow(3);
}
TestResult Test_SharedWarpSongsEdges(void) {
    return SharedWarpSongsRow(-1);
}

// #1587 stages A and B: one copy of the Shared Sun's Song and the Shared Saria's Song
// per Shuffle Songs value (Off: on OoT's default check, stage B),
// shared-warp-songs-one-copy's bring-up.
static TestResult SharedSunSariaOneCopyRow(int shuffleSongs) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char ssocArg0[] = "redship";
    static char* ssocArgv[] = { ssocArg0, nullptr };
    InitOTRForMMFirstBoot(1, ssocArgv);
    return SharedSunSariaOneCopy_Run(shuffleSongs);
}
TestResult Test_SharedSunSariaOneCopyOff(void) {
    return SharedSunSariaOneCopyRow(0);
}
TestResult Test_SharedSunSariaOneCopySongLocations(void) {
    return SharedSunSariaOneCopyRow(1);
}
TestResult Test_SharedSunSariaOneCopyDungeonRewards(void) {
    return SharedSunSariaOneCopyRow(2);
}
TestResult Test_SharedSunSariaOneCopyAnywhere(void) {
    return SharedSunSariaOneCopyRow(3);
}

// #1587 stage D: Majora's Mask's own, unshared Sun's Song and Saria's Song (both
// Shared rules off, MM's own rows on), the same bring-up as the rows above.
static TestResult UnsharedMMSongRow(int shuffleSongs) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char umsArg0[] = "redship";
    static char* umsArgv[] = { umsArg0, nullptr };
    InitOTRForMMFirstBoot(1, umsArgv);
    return UnsharedMMSong_Run(shuffleSongs);
}
TestResult Test_UnsharedMMSongOff(void) {
    return UnsharedMMSongRow(0);
}
TestResult Test_UnsharedMMSongSongLocations(void) {
    return UnsharedMMSongRow(1);
}

// #1702 C3: one paired creation with Majora's Mask's own Shuffle Child's Wallet on,
// the same bring-up as the rows above.
TestResult Test_MMChildWalletWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char cwwArg0[] = "redship";
    static char* cwwArgv[] = { cwwArg0, nullptr };
    InitOTRForMMFirstBoot(1, cwwArgv);
    return MMChildWalletWorld_Run();
}

// #1702 C5: one paired creation under the Shared Child's Wallet rule, the same
// bring-up as the row above.
TestResult Test_SharedChildWalletWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char scwwArg0[] = "redship";
    static char* scwwArgv[] = { scwwArg0, nullptr };
    InitOTRForMMFirstBoot(1, scwwArgv);
    return SharedChildWalletWorld_Run();
}

// #1900: two paired creations with Majora's Mask's Start With Child's Wallet on, the
// same bring-up as the rows above.
TestResult Test_MMStartChildWalletWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char mscwwArg0[] = "redship";
    static char* mscwwArgv[] = { mscwwArg0, nullptr };
    InitOTRForMMFirstBoot(1, mscwwArgv);
    return MMStartChildWalletWorld_Run();
}

// #1702 C4: one paired creation with Majora's Mask's own Tycoon's Wallet on, the
// same bring-up as mm-child-wallet-world.
TestResult Test_MMTycoonWalletWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char tywArg0[] = "redship";
    static char* tywArgv[] = { tywArg0, nullptr };
    InitOTRForMMFirstBoot(1, tywArgv);
    return MMTycoonWalletWorld_Run();
}

// #1702 C8: two paired creations sharing one Bombchu Bag, the same bring-up as
// shared-child-wallet-world.
TestResult Test_SharedBombchuBagWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char sbbwArg0[] = "redship";
    static char* sbbwArgv[] = { sbbwArg0, nullptr };
    InitOTRForMMFirstBoot(1, sbbwArgv);
    return SharedBombchuBagWorld_Run();
}

// #1932: one paired creation with OoT's Tycoon's Wallet and a starting Giant's
// Wallet (MM's Tycoon off), the same bring-up as mm-tycoon-wallet-world.
TestResult Test_OoTTycoonStartWalletWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char otswArg0[] = "redship";
    static char* otswArgv[] = { otswArg0, nullptr };
    InitOTRForMMFirstBoot(1, otswArgv);
    return OoTTycoonStartWalletWorld_Run();
}

// #1938: one paired creation under the Shared Child's Wallet rule with both
// Tycoon's Wallets and both Plentiful pools, the same bring-up.
TestResult Test_SharedWalletTycoonPlentifulWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char swtpArg0[] = "redship";
    static char* swtpArgv[] = { swtpArg0, nullptr };
    InitOTRForMMFirstBoot(1, swtpArgv);
    return SharedWalletTycoonPlentifulWorld_Run();
}

// #1502: the confined golden's profile (Small Keys, Boss Keys and Stray Fairies at
// Own Dungeon, Shuffle Songs at Song Locations) created for real, and the world
// checked against 2Ship's groups. shared-lens-bag's bring-up.
TestResult Test_MMPlacementConfinedWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char mpcArg0[] = "redship";
    static char* mpcArgv[] = { mpcArg0, nullptr };
    InitOTRForMMFirstBoot(1, mpcArgv);
    printf("[TEST] mm-placement-confined-world: with MM's keys, boss keys and fairies at Own Dungeon and its songs at "
           "Song Locations, every confined MM item lands in its group and none crosses (#1502)\n");
    ComboContext_Init();
    // #1548 split the fairy row: both halves are set, so the freestanding fairies are confined too (with only the
    // chest row at Own Dungeon this profile would be the default world, which MMPlacementDefaultWorld already pins).
    static const char* const kKeys[5] = { "gRando.Options.RO_PLACEMENT_SMALL_KEYS",
                                          "gRando.Options.RO_PLACEMENT_BOSS_KEYS",
                                          "gRando.Options.RO_PLACEMENT_STRAY_FAIRIES",
                                          "gRando.Options.RO_PLACEMENT_STRAY_FAIRIES_OTHER",
                                          "gRando.Options.RO_SHUFFLE_SONGS" };
    struct Restore {
        ~Restore() {
            for (const char* key : kKeys) {
                CVarClear(key);
            }
        }
    } restore;
    for (const char* key : kKeys) {
        CVarSetInteger(key, 1); // RO_DUNGEON_ITEM_OWN_DUNGEON / RO_SONG_SHUFFLE_SONG_LOCATIONS
    }
    const int gen = Rando_HeadlessSeedTest("RSBSMMCONFINED1");
    const int mmHalf = (gen == 0) ? MM_Rando_HeadlessPairedHalf() : -1;
    if (gen != 0 || mmHalf != 0) {
        printf("[TEST] FAIL: the confined paired generation failed (OoT %d, MM %d)\n", gen, mmHalf);
        return TEST_FAIL;
    }
    const ComboSingleBagReport* bag = Combo_SingleBag_LastReport();
    if (bag->status != RSBS_COMBO_LOGIC_OK || !bag->fill.goalProven) {
        printf("[TEST] FAIL: the single-bag fill did not prove the GOAL under the confined profile (%s)\n",
               Combo_Logic_StatusName(bag->status));
        return TEST_FAIL;
    }
    return MM_PlacementConfinedWorld_Check() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1548: shipped defaults (Small Keys, Boss Keys and Dungeon Chest Fairies Own
// Dungeon; Dungeon Freestanding Fairies Vanilla; Songs Song Locations) generated for real.
TestResult Test_MMPlacementDefaultWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char mpdArg0[] = "redship";
    static char* mpdArgv[] = { mpdArg0, nullptr };
    InitOTRForMMFirstBoot(1, mpdArgv);
    ComboContext_Init();
    static const char* const kClearKeys[6] = {
        "gRando.Options.RO_PLACEMENT_SMALL_KEYS",    "gRando.Options.RO_PLACEMENT_BOSS_KEYS",
        "gRando.Options.RO_PLACEMENT_STRAY_FAIRIES", "gRando.Options.RO_PLACEMENT_STRAY_FAIRIES_OTHER",
        "gRando.Options.RO_SHUFFLE_SONGS",           RSBS_OOT_SHUFFLE_SONGS_CVAR,
    };
    struct Restore {
        ~Restore() {
            for (const char* key : kClearKeys) {
                CVarClear(key);
            }
        }
    } restore;
    for (const char* key : kClearKeys) {
        CVarClear(key);
    }
    const int gen = Rando_HeadlessSeedTest("RSBSMMDEFAULT1");
    const int mmHalf = (gen == 0) ? MM_Rando_HeadlessPairedHalf() : -1;
    if (gen != 0 || mmHalf != 0) {
        printf("[TEST] FAIL: default paired generation failed (OoT %d, MM %d)\n", gen, mmHalf);
        return TEST_FAIL;
    }
    const ComboSingleBagReport* bag = Combo_SingleBag_LastReport();
    if (bag->status != RSBS_COMBO_LOGIC_OK || !bag->fill.goalProven) {
        printf("[TEST] FAIL: default single-bag fill failed (%s)\n", Combo_Logic_StatusName(bag->status));
        return TEST_FAIL;
    }
    return MM_PlacementDefaultWorld_Check() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1548: explicit all-Anywhere paired generation (pre-#1548 placement mode).
TestResult Test_MMPlacementAnywhereWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char mpaArg0[] = "redship";
    static char* mpaArgv[] = { mpaArg0, nullptr };
    InitOTRForMMFirstBoot(1, mpaArgv);
    ComboContext_Init();
    static const char* const kKeys[5] = {
        "gRando.Options.RO_PLACEMENT_SMALL_KEYS",    "gRando.Options.RO_PLACEMENT_BOSS_KEYS",
        "gRando.Options.RO_PLACEMENT_STRAY_FAIRIES", "gRando.Options.RO_PLACEMENT_STRAY_FAIRIES_OTHER",
        "gRando.Options.RO_SHUFFLE_SONGS",
    };
    struct Restore {
        ~Restore() {
            for (const char* key : kKeys) {
                CVarClear(key);
            }
            CVarClear(RSBS_OOT_SHUFFLE_SONGS_CVAR);
        }
    } restore;
    for (const char* key : kKeys) {
        CVarSetInteger(key, 0); // RO_DUNGEON_ITEM_ANYWHERE / RO_SONG_SHUFFLE_ANYWHERE
    }
    CVarSetInteger(RSBS_OOT_SHUFFLE_SONGS_CVAR, (int)RSBS_OOT_SONGS_ANYWHERE);
    const int gen = Rando_HeadlessSeedTest("RSBSMMANYWHERE1");
    const int mmHalf = (gen == 0) ? MM_Rando_HeadlessPairedHalf() : -1;
    if (gen != 0 || mmHalf != 0) {
        printf("[TEST] FAIL: Anywhere paired generation failed (OoT %d, MM %d)\n", gen, mmHalf);
        return TEST_FAIL;
    }
    const ComboSingleBagReport* bag = Combo_SingleBag_LastReport();
    if (bag->status != RSBS_COMBO_LOGIC_OK || !bag->fill.goalProven) {
        printf("[TEST] FAIL: Anywhere single-bag fill failed (%s)\n", Combo_Logic_StatusName(bag->status));
        return TEST_FAIL;
    }
    return MM_PlacementAnywhereWorld_Check() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1169 XW4: the Song of Soaring (OoT)'s pool and OoTMM's overflow refusal over
// real paired OoT generations, shared-songs-one-copy's bring-up.
TestResult Test_OoTSoaringPooledOnlyWhenRuleOn(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char xw4PoolArg0[] = "redship";
    static char* xw4PoolArgv[] = { xw4PoolArg0, nullptr };
    InitOTRForMMFirstBoot(1, xw4PoolArgv);
    return OoTSoaringPooledOnlyWhenRuleOn_Run();
}
TestResult Test_SongLocationsOverflowRefused(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char xw4OverArg0[] = "redship";
    static char* xw4OverArgv[] = { xw4OverArg0, nullptr };
    InitOTRForMMFirstBoot(1, xw4OverArgv);
    return SongLocationsOverflowRefused_Run();
}

// #1542 S3: the shared song pool over real paired generations, the overflow row's
// bring-up.
TestResult Test_SongPoolUnionWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char spuWorldArg0[] = "redship";
    static char* spuWorldArgv[] = { spuWorldArg0, nullptr };
    InitOTRForMMFirstBoot(1, spuWorldArgv);
    return SongPoolUnionWorld_Run();
}
TestResult Test_SongPoolAnywhereUnconfined(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char spuAnyArg0[] = "redship";
    static char* spuAnyArgv[] = { spuAnyArg0, nullptr };
    InitOTRForMMFirstBoot(1, spuAnyArgv);
    return SongPoolAnywhereUnconfined_Run();
}
TestResult Test_SongPoolCrossesBothWays(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char spuCbwArg0[] = "redship";
    static char* spuCbwArgv[] = { spuCbwArg0, nullptr };
    InitOTRForMMFirstBoot(1, spuCbwArgv);
    return SongPoolCrossesBothWays_Run();
}
TestResult Test_SongPoolPocketAdvancement(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char spuAdvArg0[] = "redship";
    static char* spuAdvArgv[] = { spuAdvArg0, nullptr };
    InitOTRForMMFirstBoot(1, spuAdvArgv);
    return SongPoolPocketAdvancement_Run();
}
TestResult Test_SongPoolAllLocations(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char spuAlrArg0[] = "redship";
    static char* spuAlrArgv[] = { spuAlrArg0, nullptr };
    InitOTRForMMFirstBoot(1, spuAlrArgv);
    return SongPoolAllLocations_Run();
}
TestResult Test_SongPoolCrossedHints(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char spuHntArg0[] = "redship";
    static char* spuHntArgv[] = { spuHntArg0, nullptr };
    InitOTRForMMFirstBoot(1, spuHntArgv);
    return SongPoolCrossedHints_Run();
}

// #968: the shared arrows' bag rows over a real generation, shared-lens-bag's
// bring-up.
TestResult Test_SharedArrowsBag(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char sabArg0[] = "redship";
    static char* sabArgv[] = { sabArg0, nullptr };
    InitOTRForMMFirstBoot(1, sabArgv);
    return SharedArrowsBag_Run();
}

// #978: the shared masks' bag rows over a real generation, shared-lens-bag's
// bring-up.
TestResult Test_SharedMasksBag(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char smbArg0[] = "redship";
    static char* smbArgv[] = { smbArg0, nullptr };
    InitOTRForMMFirstBoot(1, smbArgv);
    return SharedMasksBag_Run();
}

// #755/#757's two rows (tests/test_combo_crossing_views.c). The synthetic row
// needs the display-free shared bring-up for the OoT authoring seam, like
// combo-tracker-view; the world row needs a generation, like combo-single-bag.
TestResult Test_ComboCrossingViews(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return ComboCrossingViews_RunSynthetic();
}

TestResult Test_ComboCrossingViewsWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char cxvArg0[] = "redship";
    static char* cxvArgv[] = { cxvArg0, nullptr };
    InitOTRForMMFirstBoot(1, cxvArgv);
    return ComboCrossingViews_RunWorld();
}

// #765's world row (games/mm/2s2h/mm_creation_new_file_test.cpp): the production
// creation event over the ComboSingleBag pinned seed, so the same bring-up as the
// crossing-views world row above.
TestResult Test_MMCreationNewFileWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char cnfArg0[] = "redship";
    static char* cnfArgv[] = { cnfArg0, nullptr };
    InitOTRForMMFirstBoot(1, cnfArgv);
    return MM_CreationNewFile_RunWorld() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1475's two rows (tests/test_mm_hint_sources.c): the ROM-free row gets the
// display-free shared bring-up, like combo-crossing-views (it saves, loads and
// switches games); the world row needs a generation, like combo-crossing-views-world.
TestResult Test_MmHintSources(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MmHintSources_RunSynthetic();
}

TestResult Test_MmHintSourcesWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char mhsArg0[] = "redship";
    static char* mhsArgv[] = { mhsArg0, nullptr };
    InitOTRForMMFirstBoot(1, mhsArgv);
    return MmHintSources_RunWorld();
}

// ADR 0010 answer O6's grow-check over both real engines (#645, #500). Same
// bring-up split as Test_ComboLogicMeasure above, for the same reason.
TestResult Test_ComboLogicMonotonicity(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char clmonoArg0[] = "redship";
    static char* clmonoArgv[] = { clmonoArg0, nullptr };
    InitOTRForMMFirstBoot(1, clmonoArgv);
    return ComboLogicMonotonicity_Run();
}

// ADR 0010 answer O10's win trigger, in BOTH games' real piece-give arms: OoT's
// Randomizer_Item_Give reads the seed's settings through a generated context,
// and MM's Rando::GiveItem dispatches GameInteractor hooks, so both need the
// same bring-up as the rows above. Assertions in
// games/oot/soh/oot_triforce_hunt_test.cpp and games/mm/2s2h/mm_triforce_hunt_test.cpp.
extern "C" int OoT_TriforceHuntWin_RunGenerated(void);
extern "C" int MM_TriforceHuntWin_RunHeadless(void);
TestResult Test_RandoTriforceHuntWin(void) {
    printf("[TEST] rando-triforce-hunt-win: a paired triforce hunt ends at the combo requirement, in whichever game "
           "reaches it (ADR 0010 O10)\n");
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char tfwArg0[] = "redship";
    static char* tfwArgv[] = { tfwArg0, nullptr };
    InitOTRForMMFirstBoot(1, tfwArgv);
    const int oot = OoT_TriforceHuntWin_RunGenerated();
    const int mm = MM_TriforceHuntWin_RunHeadless();
    printf("[TEST] %s: rando-triforce-hunt-win (OoT rc=%d, MM rc=%d)\n", (oot == 0 && mm == 0) ? "PASS" : "FAIL", oot,
           mm);
    return (oot == 0 && mm == 0) ? TEST_PASS : TEST_FAIL;
}

// #997: under the combo triforce hunt OoT's own hunt is generated as "Win". Same
// bring-up as the row above (a real paired creation through the headless bridge).
// Assertions in games/oot/soh/oot_triforce_hunt_test.cpp.
extern "C" int OoT_ComboHuntOwnMode_RunGenerated(void);
TestResult Test_RandoComboHuntOwnMode(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char chomArg0[] = "redship";
    static char* chomArgv[] = { chomArg0, nullptr };
    InitOTRForMMFirstBoot(1, chomArgv);
    return OoT_ComboHuntOwnMode_RunGenerated() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1389: the [Both Games] Triforce Hunt rows read and write their tier-4 keys and
// a load restores them, so they need the CVar store: combo-settings-authoring's
// bring-up. Assertions in tests/test_triforce_hunt.c.
TestResult Test_ComboTriforceRows(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return ComboTriforceRows_Run();
}

// #1389: a real paired triforce-hunt world through the single bag. Same bring-up
// as shared-lens-bag (a real paired generation and MM's creation-time half).
TestResult Test_PairedTriforceBag(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char ptbArg0[] = "redship";
    static char* ptbArgv[] = { ptbArg0, nullptr };
    InitOTRForMMFirstBoot(1, ptbArgv);
    return PairedTriforceBag_Run();
}

// #973: a paired world generates OoT's Mask Quest as "Shuffle" and its Mask Shop
// Hint off, because the Happy Mask Shop's door leads to Termina. Same bring-up as
// the row above (a real paired generation, then the registered OoT engine).
// Assertions in games/oot/soh/oot_mask_quest_paired_test.cpp.
extern "C" int OoT_MaskQuestPaired_RunGenerated(void);
TestResult Test_RandoMaskQuestPaired(void) {
    printf("[TEST] rando-mask-quest-paired: a paired world shuffles the Happy Mask Shop's masks (#973)\n");
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char mqpArg0[] = "redship";
    static char* mqpArgv[] = { mqpArg0, nullptr };
    InitOTRForMMFirstBoot(1, mqpArgv);
    return OoT_MaskQuestPaired_RunGenerated() == 0 ? TEST_PASS : TEST_FAIL;
}

// #994: the two native check trackers' reachability. Same bring-up as the row
// above (a real paired generation and creation, or MM's real region graph);
// assertions in games/oot/soh/oot_tracker_reachability_test.cpp and
// games/mm/2s2h/mm_tracker_in_logic_test.cpp. Each body returns its failure count.
extern "C" int OoT_TrackerAvailability_RunArrival(void);
extern "C" int OoT_TrackerFillSuperset_RunOoT(void);
extern "C" int MM_TrackerInLogic_RunArrival(void);
extern "C" int MM_TrackerFillSuperset_RunMM(void);
extern "C" int OoT_TrackerOoTPanelList_Run(void);       // #1126, same file as the OoT rows above
extern "C" int OoT_TrackerSohFixes_RunPaired(void);     // #1420, the same file, over the panel list's paired file
extern "C" int OoT_HintTrackerCrossing_RunPaired(void); // #1366, the same file, over the same paired file
extern "C" int OoT_TrackerWarpTravel_RunPaired(void);   // #1169 XW11, the same file, over the arrival's paired file
extern "C" int MM_TrackerSoaringTravel_Run(void);       // #1169 XW11, mm_tracker_in_logic_test.cpp
static bool TrackerReachabilityBringUp(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return false;
    }
    static char trrArg0[] = "redship";
    static char* trrArgv[] = { trrArg0, nullptr };
    InitOTRForMMFirstBoot(1, trrArgv);
    return true;
}
// #1169 XW11: each tracker's warp-travel legs follow over the same state (the OoT
// arrival's paired file; MM's real region graph), driving the real entry points.
TestResult Test_TrackerAvailabilityArrival(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    const int arrival = OoT_TrackerAvailability_RunArrival();
    const int warps = OoT_TrackerWarpTravel_RunPaired();
    printf("[TEST] %s: tracker-availability-arrival (arrival failures %d, #1169 XW11 failures %d)\n",
           (arrival == 0 && warps == 0) ? "PASS" : "FAIL", arrival, warps);
    return (arrival == 0 && warps == 0) ? TEST_PASS : TEST_FAIL;
}
TestResult Test_MMTrackerInLogicArrival(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    const int arrival = MM_TrackerInLogic_RunArrival();
    const int soaring = MM_TrackerSoaringTravel_Run();
    printf("[TEST] %s: mm-tracker-in-logic-arrival (arrival failures %d, #1169 XW11 failures %d)\n",
           (arrival == 0 && soaring == 0) ? "PASS" : "FAIL", arrival, soaring);
    return (arrival == 0 && soaring == 0) ? TEST_PASS : TEST_FAIL;
}
// #1498: MM's enemy drops answered per instance, by both trackers, and the per-id
// answer the fill reads left as it was. Same bring-up (MM's real region graph);
// bodies in games/mm/2s2h/mm_enemy_drop_instances_test.cpp.
extern "C" int MM_EnemyDropInstances_Run(void);
extern "C" int MM_CheckInstancesPerId_Run(void);
TestResult Test_MMEnemyDropInstances(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return MM_EnemyDropInstances_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
TestResult Test_MMCheckInstancesPerId(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return MM_CheckInstancesPerId_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1434: Time Travel Requires Master Sword (OoTMM's timeTravelSword): the option's
// default, the pedestal's real wait action, OoT's real search through the pedestal,
// and a stored world's own value. Same bring-up as the rows above (OTRGlobals'
// randomizer context); body in games/oot/soh/oot_time_travel_sword_test.cpp.
extern "C" int OoT_TimeTravelSwordTest_Run(void);
TestResult Test_OoTTimeTravelSword(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_TimeTravelSwordTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1414: Early Granny's Potion Shop opens Granny's real offer and sale without the
// Claim Check, and folds into the settings fingerprint only while it can matter.
// Same bring-up as the rows above; body in games/oot/soh/oot_early_granny_shop_test.cpp.
extern "C" int OoT_EarlyGrannyShopTest_Run(void);
TestResult Test_OoTEarlyGrannyShop(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_EarlyGrannyShopTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1736 (SoH 360f4882d, upstream PR 6727): Swordless Epona Items, its four
// temporary-B hooks through the real handler, and the settings fold that never
// reads it. Same bring-up as the row above; body in
// games/oot/soh/oot_upstream_generation_1736_test.cpp.
extern "C" int OoT_SwordlessEponaItemsTest_Run(const char* sourceDir);
TestResult Test_OoTSwordlessEponaItems(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_SwordlessEponaItemsTest_Run(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
}
// #1749 lane w8-names (SoH 92a1d260d, upstream PR 6213): Link's Pocket Reward Type's option, menu state and nine
// generations, the load aliases of the lane's renames, and the Hell Mode preset. Same bring-up as the row above;
// body in games/oot/soh/oot_links_pocket_reward_test.cpp.
extern "C" int OoT_LinksPocketRewardTest_Run(const char* sourceDir);
TestResult Test_OoTLinksPocketReward(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_LinksPocketRewardTest_Run(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
}
// #1364 / #1530: Shuffle Treasure Chest Game (SoH 6706b49d1, 4868b0712): the options,
// the settings fold over default and enabled paired generations, and the shopkeeper's
// real wait action. Same bring-up as the row above; body in
// games/oot/soh/oot_chest_game_shuffle_test.cpp.
extern "C" int OoT_ChestGameShuffleTest_Run(void);
TestResult Test_OoTChestGameShuffle(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_ChestGameShuffleTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1363 / #1530: Shuffle Silver Rupees (SoH b76e303ce): the silver checks' flag map,
// the option, the settings fold over default and enabled paired generations, the
// option-off logic fallback, and Spirit boulder names (#1589). Same bring-up as the
// row above; body in games/oot/soh/oot_shuffle_silver_test.cpp.
extern "C" int OoT_ShuffleSilverTest_Run(void);
TestResult Test_OoTShuffleSilver(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_ShuffleSilverTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1530: ROM-free confinement check of OoT's local hostGroups and PoolRowConfineMasks
// for Shuffle Chest Minigame and Shuffle Silver Rupees; body in
// games/oot/soh/oot_chest_silver_confinement_test.cpp.
extern "C" int OoT_ChestSilverConfinementTest_Run(void);
TestResult Test_OoTChestSilverConfinement(void) {
    return OoT_ChestSilverConfinementTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1530: finished paired worlds across every Shuffle Chest Minigame and Shuffle
// Silver Rupees mode, proving OoT home-only confinement, shopkeeper single-give,
// and no residue between generations; body in games/oot/soh/oot_chest_silver_paired_test.cpp.
extern "C" int OoT_ChestSilverPairedTest_Run(void);
TestResult Test_OoTChestSilverPaired(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_ChestSilverPairedTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1405: Shuffle Wonder Items (SoH 412e9e262): the wonder item checks' flag map and
// IdentifyWonderItem, the option, the settings fold at default settings, and a
// paired generation with the option on. Same bring-up as the row above; body in
// games/oot/soh/oot_shuffle_wonder_items_test.cpp.
extern "C" int OoT_ShuffleWonderItemsTest_Run(void);
TestResult Test_OoTShuffleWonderItems(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_ShuffleWonderItemsTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// QC #1558 (operator ruling: Shuffle Wonder Items stays live in paired worlds, with
// tests): one seed finished as a paired creation with the option off and on. The
// song-pool rows' bring-up (they finish paired worlds too); body in
// games/oot/soh/oot_wonder_items_paired_test.cpp.
extern "C" int OoT_WonderItemsPairedTest_Run(void);
TestResult Test_OoTWonderItemsPaired(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char wipArg0[] = "redship";
    static char* wipArgv[] = { wipArg0, nullptr };
    InitOTRForMMFirstBoot(1, wipArgv);
    return OoT_WonderItemsPairedTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1408: Shuffle Icicles and Shuffle Red Ice (SoH 49e740b6f, 68d4c6049): the checks'
// flag map, the options (shipped off and enabled), the settings fold over two real
// generations, and exact quest-matched selection with both on. Same bring-up as the
// row above; body in games/oot/soh/oot_shuffle_ice_test.cpp.
extern "C" int OoT_ShuffleIceTest_Run(void);
TestResult Test_OoTShuffleIce(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_ShuffleIceTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1408 / #1562 (operator ruling: both stay live in paired worlds, with tests): one
// seed finished as a paired creation with both options off and on. Same bring-up as
// oot-wonder-items-paired; body in games/oot/soh/oot_ice_paired_test.cpp.
extern "C" int OoT_IcePairedTest_Run(void);
TestResult Test_OoTIcePaired(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char wipArg0[] = "redship";
    static char* wipArgv[] = { wipArg0, nullptr };
    InitOTRForMMFirstBoot(1, wipArgv);
    return OoT_IcePairedTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1409 (operator ruling, 2026-11-13: Shuffle Rocks and Shuffle Boulders stay live
// in paired worlds, with tests): one seed finished as a paired creation with both
// options off and on (widest setting: On / All Boulders). The song-pool and
// wonder-items paired rows' bring-up; body in games/oot/soh/oot_rocks_paired_test.cpp.
extern "C" int OoT_RocksPairedTest_Run(void);
TestResult Test_OoTRocksPaired(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char rpArg0[] = "redship";
    static char* rpArgv[] = { rpArg0, nullptr };
    InitOTRForMMFirstBoot(1, rpArgv);
    return OoT_RocksPairedTest_Run() == 0 ? TEST_PASS : TEST_FAIL;
}
TestResult Test_TrackerFillSuperset(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    const int oot = OoT_TrackerFillSuperset_RunOoT();
    const int mm = MM_TrackerFillSuperset_RunMM(); // over the MM half the OoT half's creation armed
    printf("[TEST] %s: tracker-fill-superset (OoT failures %d, MM failures %d)\n",
           (oot == 0 && mm == 0) ? "PASS" : "FAIL", oot, mm);
    return (oot == 0 && mm == 0) ? TEST_PASS : TEST_FAIL;
}
// #1126: the combo tracker's OoT panel against SoH's Check Tracker on one paired
// creation save. Same bring-up as the rows above. #1420's paired legs (the tower
// chest row under Triforce Hunt, generation untouched, Available Checks from
// Link's entrance, age and time) follow over the same file, then #1366's (an item
// hint at a crossing host: the Hint Tracker's Journal ranks the crossed MM item,
// and the host is Seen under Obscure and Ambiguous clarity).
TestResult Test_TrackerOoTPanelList(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    const int list = OoT_TrackerOoTPanelList_Run();
    const int fixes = OoT_TrackerSohFixes_RunPaired();
    const int hints = OoT_HintTrackerCrossing_RunPaired();
    const bool pass = list == 0 && fixes == 0 && hints == 0;
    printf("[TEST] %s: tracker-oot-panel-list (list failures %d, #1420 failures %d, #1366 failures %d)\n",
           pass ? "PASS" : "FAIL", list, fixes, hints);
    return pass ? TEST_PASS : TEST_FAIL;
}
// #1168: the talking, grabbing and time gates ported from upstream, through each
// game's real search (OoT's per-region event fixpoint and location question, MM's
// reachability crawl). Same bring-up as the rows above; bodies in
// games/oot/soh/oot_logic_gates_test.cpp and games/mm/2s2h/mm_logic_gates_test.cpp.
extern "C" int OoT_LogicGates_RunHeadless(void);
extern "C" int OoT_SpoilerJsonSections_RunHeadless(void);
extern "C" int OoT_ItemTrackerGatedSections_RunHeadless(void);
extern "C" int OoT_TrackerNameEntry1917_RunHeadless(void);
extern "C" int MM_LogicGates_RunHeadless(void);
TestResult Test_OoTLogicGates(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_LogicGates_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1748: SoH 29948f27a const-reference spoiler JSON parsers and SoH 18f8770ea
// item tracker section gating. Same bring-up as Test_OoTLogicGates; bodies in
// games/oot/soh/oot_tracker_spoiler_json_test.cpp.
TestResult Test_OoTSpoilerJsonSections(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_SpoilerJsonSections_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
TestResult Test_OoTItemTrackerGatedSections(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_ItemTrackerGatedSections_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1931: SoH 9757ed672 LinkDefaultNameCursor registration/hook/dispatch and
// SoH e43d7e3c0 Item Tracker Misc-window fallback for Greg and Fishing Pole.
// Same bring-up as Test_OoTItemTrackerGatedSections; body in
// games/oot/soh/oot_tracker_name_entry_1917_test.cpp.
TestResult Test_OoTTrackerNameEntry1917(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_TrackerNameEntry1917_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
TestResult Test_MMLogicGates(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return MM_LogicGates_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1453: an MM logic edge carries only the half-days its condition holds on, in
// CrawlReachableRegions and FindReachableRegions, over a synthetic region map
// swapped in for Rando::Logic::Regions (games/mm/2s2h/mm_time_edges_test.cpp).
// Same bring-up as mm-logic-gates; skipped by `--test all` below because it
// swaps the process-wide region map and resets the entrance->region cache.
extern "C" int MM_TimeEdges_RunHeadless(void);
TestResult Test_MMTimeEdges(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return MM_TimeEdges_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #980: Ocarina of Time's masks in MM's logic (games/mm/2s2h/mm_oot_masks_test.cpp),
// over MM's real region lambdas. Same bring-up as mm-logic-gates.
extern "C" int MM_OoTMasksLogic_RunHeadless(void);
TestResult Test_OoTMasksMMLogic(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return MM_OoTMasksLogic_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1703: Pirates' Fortress CAN_EVADE_GERUDO logic sites (games/mm/2s2h/mm_fortress_evade_test.cpp),
// over MM's real region lambdas. Same bring-up as mm-logic-gates.
extern "C" int MM_FortressEvade_RunHeadless(void);
TestResult Test_MMFortressEvadeGerudo(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return MM_FortressEvade_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1702 C3: every MM logic row that spends rupees outside CAN_AFFORD needs MM's own
// Child's Wallet under its Shuffle Child's Wallet (games/mm/2s2h/mm_child_wallet_gate_test.cpp),
// over MM's real region lambdas. Same bring-up as mm-logic-gates.
extern "C" int MM_ChildWalletLogic_RunHeadless(void);
TestResult Test_MMChildWalletLogic(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return MM_ChildWalletLogic_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1569: MM pool counts for OoT's masks under frozen rules (tests/test_oot_masks_mm_pool.c),
// using Test_RandoArmedCapsDigest's bring-up (InitOTRForMMFirstBoot + MM_Rando_InitCore).
TestResult Test_OoTMasksMMPool(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char arg0[] = "redship";
    static char* fakeArgv[] = { arg0, nullptr };
    InitOTRForMMFirstBoot(1, fakeArgv);
    MM_Rando_InitCore();
    return OmmpRunPoolChecks();
}
// #1169 XW9: MM's half of the travel-fact locks over MM's real region graph
// (games/mm/2s2h/mm_warp_travel_test.cpp). Same bring-up as mm-logic-gates;
// skipped by `--test all` below because it rebinds MM's rando graph.
extern "C" int MM_WarpTravelEdges_RunHeadless(void);
TestResult Test_MMWarpTravelEdges(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return MM_WarpTravelEdges_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1169 XW9: the travel facts through Combo_Logic_RunRound over both real engines on
// one real paired world (games/mm/2s2h/mm_warp_travel_test.cpp, its end).
// oot-warp-song-record's bring-up (a paired creation); `--test all` skips it.
extern "C" int MM_WarpTravelRounds_RunHeadless(void);
TestResult Test_ComboWarpTravelRounds(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char xw9RoundsArg0[] = "redship";
    static char* xw9RoundsArgv[] = { xw9RoundsArg0, nullptr };
    InitOTRForMMFirstBoot(1, xw9RoundsArgv);

    return MM_WarpTravelRounds_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1169 XW12: real paired creations with one warp-song rule ON through its key (the
// production mask since XW13) (games/mm/2s2h/mm_warp_travel_test.cpp, its end). The same
// bring-up as combo-warp-travel-rounds; `--test all` skips it (a generation row).
extern "C" int MM_WarpSongWorld_RunHeadless(void);
TestResult Test_ComboWarpSongWorld(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }

    static char xw12WorldArg0[] = "redship";
    static char* xw12WorldArgv[] = { xw12WorldArg0, nullptr };
    InitOTRForMMFirstBoot(1, xw12WorldArgv);

    return MM_WarpSongWorld_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}
// #1428: OoT's goal gates at OoTMM's defaults on one paired creation save, Triforce
// Hunt's override of Ganon's Boss Key and a stored world's own gates. Same bring-up
// as the rows above; body in games/oot/soh/oot_goal_gate_defaults_test.cpp.
extern "C" int OoT_GoalGateDefaults_Run(void);
TestResult Test_RandoGoalGateDefaults(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_GoalGateDefaults_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// Operator ruling 2026-11-05: a paired world made from the shipped Standard or
// Beginner preset takes the D wave's OoTMM defaults and is proved under All
// Locations. The preset is read from the checkout here (RandoPresets_ReadShipped,
// tests/test_rando_presets.c); same bring-up as the rows above; body in
// games/oot/soh/oot_preset_world_test.cpp.
extern "C" int OoT_PresetWorld_Run(const char* presetName, const char* presetJson, const char* seed);
static TestResult RandoPresetWorld(const char* name, const char* seed) {
    std::string json;
    std::string why;
    if (!RandoPresets_ReadShipped(name, &json, &why)) {
        printf("[TEST] FAIL: rando-preset-world (%s): %s\n", name, why.c_str());
        return TEST_FAIL;
    }
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_PresetWorld_Run(name, json.c_str(), seed) == 0 ? TEST_PASS : TEST_FAIL;
}
TestResult Test_RandoPresetWorldStandard(void) {
    return RandoPresetWorld("Standard", "RSBSPRESETS1");
}
TestResult Test_RandoPresetWorldBeginner(void) {
    return RandoPresetWorld("Beginner", "RSBSPRESETB1");
}

// The bag composition rule over both real pools (#645 lane K9; #731, #733). Same
// bring-up split as Test_ComboLogicMeasure above, for the same reason; the row
// body lives in tests/test_combo_logic_measure.c beside the composition helpers
// it shares with the measurement.
TestResult Test_ComboLogicBagComposition(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char clbcArg0[] = "redship";
    static char* clbcArgv[] = { clbcArg0, nullptr };
    InitOTRForMMFirstBoot(1, clbcArgv);
    return ComboLogicBagComposition_Run();
}

// #726: OoT's native fill on a plentiful profile. Same bring-up as the two
// rows above; the profile itself is set inside the row.
TestResult Test_OoTPlentifulProgressive(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    static char plpArg0[] = "redship";
    static char* plpArgv[] = { plpArg0, nullptr };
    InitOTRForMMFirstBoot(1, plpArgv);
    return OoTPlentifulProgressive_Run();
}

// #706: MM's enabled mod set. Needs only the console variables, i.e. the
// display-free shared bring-up; no archive, so it never skips.
TestResult Test_MMModSet(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    const int rc = MMModSet_RunHeadless();
    printf("[TEST] %s: mm mod set rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1196: OoT's enabled mod set keyed by path. The display-free shared bring-up gives
// it the console variables and the ArchiveManager; it stages its own archives, so it
// never skips.
TestResult Test_OoTModSet(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    const int rc = OoTModSet_RunHeadless();
    printf("[TEST] %s: oot mod set rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_RoundtripIntegrity(void) {
    printf("[TEST] roundtrip-integrity: OoT SaveContext byte-integrity across roundtrip (issue #262)\n");
    int failures = TestRoundtripIntegrity_Run();
    return (failures == 0) ? TEST_PASS : TEST_FAIL;
}

TestResult Test_HotSwapFreeze(void) {
    printf("[TEST] hotswap-freeze: F10 freeze + single-use frozen state (issue #364)\n");
    int failures = TestHotSwapFreeze_Run();
    return (failures == 0) ? TEST_PASS : TEST_FAIL;
}

TestResult Test_Lifecycle(void) {
    printf("[TEST] lifecycle: Game lifecycle unit tests\n");
    int failures = TestLifecycle_RunAll();
    return (failures == 0) ? TEST_PASS : TEST_FAIL;
}

TestResult Test_Context(void) {
    printf("[TEST] context: Test context/state management\n");

    Context_InitFrozenStates();
    // Clear any state from previous tests
    Context_ClearAllFrozenStates();

    // Test that no frozen state exists initially
    if (Context_HasFrozenState(GAME_OOT)) {
        printf("[TEST] FAIL: OoT should not have frozen state initially\n");
        return TEST_FAIL;
    }

    // Freeze a state (static: too large for the stack at the full blob capacity)
    static uint8_t testData[OOT_SAVE_CONTEXT_SIZE];
    memset(testData, 0, sizeof(testData));
    testData[100] = 0x42;
    Context_FreezeState(GAME_OOT, 0x1234, testData, sizeof(testData));

    // Verify frozen state exists
    if (!Context_HasFrozenState(GAME_OOT)) {
        printf("[TEST] FAIL: OoT should have frozen state after freeze\n");
        return TEST_FAIL;
    }

    // Verify return entrance
    if (Context_GetFrozenReturnEntrance(GAME_OOT) != 0x1234) {
        printf("[TEST] FAIL: Return entrance mismatch\n");
        return TEST_FAIL;
    }

    // Restore and verify
    static uint8_t restored[OOT_SAVE_CONTEXT_SIZE];
    memset(restored, 0, sizeof(restored));
    if (!Context_RestoreState(GAME_OOT, restored, sizeof(restored))) {
        printf("[TEST] FAIL: Restore failed\n");
        return TEST_FAIL;
    }

    if (restored[100] != 0x42) {
        printf("[TEST] FAIL: Restored data mismatch\n");
        return TEST_FAIL;
    }

    // ComboContext_Init stamps the magic + zero-inits the cross-game fields.
    // (Ported from the removed combo/tests/context_test.cpp in T10 #265 so the
    // one assertion not already covered by the live CTest suite isn't lost.)
    ComboContext_Init();
    if (strncmp(gComboCtx.magic, COMBO_CONTEXT_MAGIC, 8) != 0) {
        printf("[TEST] FAIL: ComboContext magic not initialized\n");
        return TEST_FAIL;
    }
    if (ComboContext_IsSwitchPending() || gComboCtx.targetGame != GAME_NONE) {
        printf("[TEST] FAIL: ComboContext not in a clean post-init state\n");
        return TEST_FAIL;
    }

    printf("[TEST] PASS: Context management working correctly\n");
    return TEST_PASS;
}

// #664: an F10 from EITHER game's game-over screen hands the other game a live
// shared health bar. Driver in games/oot/soh/oot_gameover_revive_test.cpp (MM
// layout through games/mm/2s2h/mm_gameover_revive_test.cpp). ROM-free and
// display-free; takes the shared bring-up for ONE reason: leg 5 drives OoT's
// FullHealthSpawn CVar, and the CVar bridge dereferences the Ship::Context
// singleton unconditionally.
extern "C" int OoT_GameOverRevive_RunHeadless(void);
TestResult Test_ComboGameOverRevive(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoT_GameOverRevive_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #604: ROM-free and context-free — the readers are stateless, so the boot
// check and the synthetic comparison need no bring-up. Never skips.
TestResult Test_ArrayReaderAgreement(void) {
    printf("[TEST] array-reader-agreement: OoT's and MM's 'OARR' readers fill vertices identically (#604)\n");
    const int rc = ArrayReaderAgreement_RunSynthetic();
    printf("[TEST] %s: array reader agreement rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #604 over real MM data. SKIPs when mm.o2r (ROM-derived, never in CI) is not
// staged. The display-free shared bring-up is for the production-slot leg,
// which loads through the global ResourceManager.
TestResult Test_ArrayReaderAgreementMM(void) {
    printf("[TEST] array-reader-agreement-mm: real MM vertex arrays, and the production 'Array' slot (#604)\n");
    const std::string mmArchive = CaoResolveArchive("mm.o2r");
    if (mmArchive.empty()) {
        printf("[TEST] SKIP: no mm.o2r resolvable — extract MM to arm this row (#604)\n");
        return TEST_SKIP;
    }
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    const int rc = ArrayReaderAgreement_RunMM(mmArchive.c_str());
    printf("[TEST] %s: array reader agreement (MM) rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #604 (b) without a ROM: the per-archive 'Array' slot over two staged
// loose-folder archives (one recorded as MM's, one nobody's), so a removed Array
// dispatcher is caught where ArrayReaderAgreementMM SKIPs. Needs the display-free
// shared bring-up (it loads through the global ResourceManager). Never skips.
TestResult Test_ArrayReaderDispatch(void) {
    printf("[TEST] array-reader-dispatch: the 'Array' slot routes by owning archive, ROM-free (#604)\n");
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    const int rc = ArrayReaderDispatch_RunHeadless();
    printf("[TEST] %s: array reader dispatch rc=%d\n", rc == 0 ? "PASS" : "FAIL", rc);
    return rc == 0 ? TEST_PASS : TEST_FAIL;
}

// #1190 without a ROM: Fast64's "gEmptyDL" limb marker through SoH's XML limb
// factory alone, then a synthetic loose-folder skeleton through the shared
// loader (the display-free shared bring-up). Never skips.
TestResult Test_XmlSkeletonEmptyLimb(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoT_XmlSkeletonEmptyLimb_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// The cross-game refusal toasts fit the screen (games/oot/soh/soh_notification_fit_test.cpp).
// Display-free: SoH's notification overlay draws into a private ImGui context. The
// shared bring-up for the CVar store the overlay and Notification::Emit read.
extern "C" int OoT_NotificationFit_RunHeadless(const char* fontPath);
TestResult Test_PairingRefusalToastFit(void) {
    // SoH's default font, from the file soh.o2r packs it from. Resolved from the
    // source tree so the row also runs inside AllTests (`--test all`), which
    // carries no per-row environment.
#ifdef RSBS_SOURCE_DIR
    const std::string fontPath = std::string(RSBS_SOURCE_DIR) + "/games/oot/assets/custom/fonts/Montserrat-Regular.ttf";
#else
    const std::string fontPath;
#endif
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return OoT_NotificationFit_RunHeadless(fontPath.c_str()) == 0 ? TEST_PASS : TEST_FAIL;
}

// #1600 step 7: MM's world pickups show the item they host, never the junk cover.
TestResult Test_MmWorldPickupDraw(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MmWorldPickupDraw_Run();
}

// games/mm/2s2h/mm_paired_load_restore_test.cpp (#781): loading a paired file
// whose rules the session changed at the title screen. MM-side because the MM
// half is authored the way creation authors it and the arrival gate is MM's.
// Needs the shared bring-up: the rules and the MM profile are CVars.
extern "C" int MM_PairedLoadRestore_RunHeadless(void);

// #1602: the display-free shared bring-up, because the row sets aside and puts
// back SoH's Skip Story Cutscenes key.
static TestResult Test_OoTCheckReceiveEffects(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoTCheckReceiveEffects_Run();
}

// games/oot/soh/oot_file_select_refusal_test.cpp (#836): the file select's gate
// and the backstop, through the hooks a fresh SoH SaveManager registers.
extern "C" int OoT_FileSelectRefusal_RunHeadless(void);

static TestResult Test_OoTFileSelectRefusal(void) {
    return OoT_FileSelectRefusal_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/oot_gameplay_stats_test.cpp (SoH #7385, #7404): the stats
// section saves and loads gameComplete, and a finished triforce hunt's time
// outranks Ganon's in the RTA total.
extern "C" int OoT_GameplayStats_RunHeadless(void);

static TestResult Test_OoTGameplayStats(void) {
    return OoT_GameplayStats_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/oot_log_noise_test.cpp (#1204): the interval autosave's slot
// probe and the item queue's give retries log once, not once per frame.
extern "C" int OoT_LogNoise_RunHeadless(void);

static TestResult Test_OoTLogNoise(void) {
    return OoT_LogNoise_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/oot_warnings_cleanup_1746_test.cpp (#1878, SoH 490e13616):
// GbiWrap bit_cast encoding, SohUtils id-0 bounds, ResolutionEditor unshadowed bounds.
extern "C" int OoT_WarningsCleanup1746_RunHeadless(const char* sourceDir);

static TestResult Test_OoTWarningsCleanup1746(void) {
#ifdef RSBS_SOURCE_DIR
    const std::string sourceDir = RSBS_SOURCE_DIR;
#else
    const std::string sourceDir;
#endif
    return OoT_WarningsCleanup1746_RunHeadless(sourceDir.c_str()) == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/oot_autosave_load_clock_test.cpp (#1735, SoH d46bfd971): the
// interval autosave registers an option-gated OnLoadGame hook that resets its
// clock. Display-free shared bring-up because the row reads, writes and clears
// CVAR_ENHANCEMENT("Autosave").
extern "C" int OoT_AutosaveLoadClock_RunHeadless(void);

static TestResult Test_OoTAutosaveLoadClock(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
    return OoT_AutosaveLoadClock_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/oot_runtime_fixes_1749_test.cpp (#1749): spoken names for the
// custom pause items, Infinite Ammo bombchus, the time-saver chime and hooks, the
// credits blue warp, the container item categories, the one-point timers, bean
// planting, an item given without an actor, the speed modifier
// slider's range (the real Enhancements menu, built headless), the fishing
// owner's no-record length and the dropped config's page refresh. Display-free shared
// bring-up because the row reads, writes and clears the TimeSavers keys; the
// source tree for the banks and the source legs.
extern "C" int OoT_RuntimeFixes1749_RunHeadless(const char* sourceDir);

static TestResult Test_OoTRuntimeFixes1749(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
#ifdef RSBS_SOURCE_DIR
    const std::string sourceDir = RSBS_SOURCE_DIR;
#else
    const std::string sourceDir;
#endif
    return OoT_RuntimeFixes1749_RunHeadless(sourceDir.c_str()) == 0 ? TEST_PASS : TEST_FAIL;
}

// #1600 step 7 (Task B): an OoT world pickup hosting an MM item draws and is
// dressed by that item. Display-free shared bring-up because the row reads and
// writes the Mysterious Shuffle key; the source tree for its source legs. Body
// in games/oot/soh/oot_world_pickup_draw_test.cpp.
extern "C" int OoT_WorldPickupDraw_RunHeadless(const char* sourceDir);

static TestResult Test_OoTWorldPickupDraw(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx || OoT_InitSharedContextSubsystems() != 0 || ctx->GetConsoleVariables() == nullptr) {
        printf("[TEST] FAIL: the display-free shared Context bring-up failed\n");
        return TEST_FAIL;
    }
#ifdef RSBS_SOURCE_DIR
    const std::string sourceDir = RSBS_SOURCE_DIR;
#else
    const std::string sourceDir;
#endif
    return OoT_WorldPickupDraw_RunHeadless(sourceDir.c_str()) == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/oot_older_save_meta_test.cpp (SoH #7434): the file select's
// meta read takes older OoT saves (old magic names, numeric or absent
// isMasterQuest, no sohStats) instead of throwing.
extern "C" int OoT_OlderSaveMeta_RunHeadless(void);

static TestResult Test_OoTOlderSaveMeta(void) {
    return OoT_OlderSaveMeta_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_PairedLoadRestore(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MM_PairedLoadRestore_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// games/oot/soh/oot_departure_scene_exit_test.cpp (#770): the save writes the
// windmill gear's and Lake Hylia's Destroys make on any scene exit reach the
// frozen OoT half on both departure drivers. ROM-free and display-free.
extern "C" int OoT_DepartureWindmillFlag_RunHeadless(void);
extern "C" int OoT_DepartureLakeFlag_RunHeadless(void);

TestResult Test_OoTDepartureWindmillFlag(void) {
    return OoT_DepartureWindmillFlag_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_OoTDepartureLakeFlag(void) {
    return OoT_DepartureLakeFlag_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// Same source (#807): a Sunlight-Arrows-lit sun switch's unset and the Player
// Destroy's linkAge write (with Play_Destroy's equipment swap) reach the blob.
extern "C" int OoT_DepartureSunSwitchFlag_RunHeadless(void);
extern "C" int OoT_DepartureLinkAge_RunHeadless(void);

TestResult Test_OoTDepartureSunSwitchFlag(void) {
    return OoT_DepartureSunSwitchFlag_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

TestResult Test_OoTDepartureLinkAge(void) {
    return OoT_DepartureLinkAge_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1752 / #1735: ROM-free savestate plain-data round-trip (boss statics,
// OoT_sEffectContext, z_player statics, AudioOcarina statics, transition actor IDs).
// Body in games/oot/soh/oot_savestate_roundtrip_test.cpp.
extern "C" int OoT_SaveStateRoundtrip_RunHeadless(void);

TestResult Test_OoTSaveStateRoundtrip(void) {
    return OoT_SaveStateRoundtrip_RunHeadless() == 0 ? TEST_PASS : TEST_FAIL;
}

// #1600 step 6: MM's host reasons. The OoT bring-up lets leg (a) hold an OoT
// context for each Shuffle Songs value, as song-check-tables does.
TestResult Test_MmHostReasons(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MmHostReasons_Run();
}
// #1600 step 3: MM's host contract sweep. OoT's item table (TestNamedItem) and
// MM's rando registrars are brought up as mm-song-host-guard brings them up.
TestResult Test_MmHostContractSweep(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MmHostContractSweep_Run();
}

// #1600 step 5: delivered means spent, MM's respawn gates and arming hooks.
TestResult Test_MmHostActorArming(void) {
    auto ctx = CreateHarnessStyleContext();
    if (!ctx) {
        printf("[TEST] FAIL: could not create Ship::Context singleton\n");
        return TEST_FAIL;
    }
    if (OoT_InitSharedContextSubsystems() != 0) {
        printf("[TEST] FAIL: shared bring-up reported failure\n");
        return TEST_FAIL;
    }
    return MmHostActorArming_Run();
}

// #1600 step 4 (Ocarina of Time): the host contract, swept over every check. Same
// bring-up as oot-time-travel-sword (the flag handlers ask OTRGlobals' randomizer
// context which dungeons are Master Quest); body in
// games/oot/soh/oot_host_contract_sweep_test.cpp.
extern "C" int OoT_HostContractSweep_Run(const char* sourceDir);
TestResult Test_OoTHostContractSweep(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_HostContractSweep_Run(RSBS_SOURCE_DIR) == 0 ? TEST_PASS : TEST_FAIL;
}

// #1600 step 6 (Ocarina of Time): the host predicate's reason table. Same bring-up
// as oot-host-contract-sweep; body at the end of
// games/oot/soh/oot_host_contract_sweep_test.cpp.
extern "C" int OoT_HostReasons_Run(void);
TestResult Test_OoTHostReasons(void) {
    if (!TrackerReachabilityBringUp()) {
        return TEST_FAIL;
    }
    return OoT_HostReasons_Run() == 0 ? TEST_PASS : TEST_FAIL;
}

// ============================================================================
// Test registry
// ============================================================================

const TestDescriptor gTests[] = {
    { "rando-gen", "Seed generation succeeds with default settings (#337)", Test_RandoGen },
    // #560: the same generation with the RSBS_DISABLE_OTR_INIT mask OFF and the
    // fill on a worker thread — the bring-up and call shape a player actually
    // gets. Needs a display like rando-gen, so `--test all` skips it (below).
    { "rando-gen-full-init", "Seed generation with the full OTR bring-up live, on a worker thread (#560)",
      Test_RandoGenFullInit },
    // #441: no generated hint may resolve to the no-item sentinel. Needs a
    // display like rando-gen, so `--test all` skips it (below).
    { "rando-hint-validity", "Every generated hint names a real item (#441)", Test_RandoHintValidity },
    // #441 runtime complement: item hints must still name their real item after a
    // save/reload cycle rebuilds the placement table. Needs a display like
    // rando-gen, so `--test all` skips it (below).
    { "rando-hint-reload", "Item hints survive a save/reload cycle (#441)", Test_RandoHintReload },
    // #441 root-cause lock: item hints must survive a cross-game OoT arrival,
    // whose title-chain Save_Init used to wipe the placement table. Needs a
    // display like rando-gen, so `--test all` skips it (below).
    { "rando-hint-crossgame", "Item hints survive a cross-game OoT arrival (#441)", Test_RandoHintCrossGame },
    // #965: the shared gfx processor interpolates with the active game's recorder.
    // Needs a display like rando-gen, so `--test all` skips it (below).
    { "crossgame-frame-interpolation", "The shared gfx processor interpolates with the active game's recorder (#965)",
      Test_CrossGameFrameInterpolation },
    // W6-MODES-DIFF (#1236): SoH's Mirrored World row sets the key MM acts on. Display-free and ROM-free.
    { "mm-mirrored-world", "SoH's Mirrored World row sets the key Majora's Mask acts on (#1236)",
      Test_MMMirroredWorld },
    // #575 H1: the shared area vocabulary. Display-free and ROM-free, so it
    // runs in the redship tier and in `--test all`.
    { "combo-area-vocabulary", "One shared hint area vocabulary over both games (#575 H1)", Test_ComboAreaVocabulary },
    // #482: more instances of the #441 class -- the check tracker's
    // areasSpoiled, the item tracker's typed notes and the hint tracker's read
    // hints (#1366) are blanked by arrival init-funcs and never rehydrated. Pure
    // (no display), so it runs in the display-free suite (NOT skipped by `--test all`).
    { "tracker-arrival-rehydration", "Check/item/hint tracker state survives a cross-game OoT arrival (#482)",
      Test_TrackerArrivalRehydration },
    // #990: the same arrival must also schedule the tracker's Available Checks recalculation.
    { "tracker-arrival-recalc", "A cross-game arrival into OoT schedules the tracker's Available Checks recalc (#990)",
      Test_TrackerArrivalRecalc },
    // Lane B unified seed: producer stamps gComboCtx at generation time; the
    // two-process same-seed determinism diff runs via the SeedDeterminism row.
    // Needs a display like rando-gen, so `--test all` skips it (below).
    { "rando-determinism", "Unified-seed producer fires + same-seed fill is reproducible (Lane B)",
      Test_RandoDeterminism },
    // #681 review: the armed reverse draw's exact table. Driven only by the
    // GoldenSeedDigestArmedCaps golden row; needs a display, so `--test all`
    // skips it (below).
    { "rando-armed-caps-digest", "Armed-profile reverse draw digest for the GoldenSeedDigestArmedCaps pin (#681)",
      Test_RandoArmedCapsDigest },
    // #982: the player's path digested against the default golden. Driven only by
    // the GoldenSeedDigestPlayerPath row; needs a display and soh.o2r, so `--test
    // all` skips it (below).
    { "rando-player-path-digest", "The Generate button's worker thread and the creation event, digested (#982)",
      Test_RandoPlayerPathDigest },
    // #1044: the seed package's rando-tier locks. Driven by their CMake rows, which
    // set the package and report paths; need a display, so `--test all` skips them.
    { "seed-package-write", "Generate completes a paired world and writes its seed package (#1044)",
      Test_SeedPackageWrite },
    { "seed-package-load", "A process that never generated loads a seed package to the same world (#1044)",
      Test_SeedPackageLoad },
    { "seed-package-cvars-frozen", "Settings changed between Generate and file creation do not reach the world (#1044)",
      Test_SeedPackageCVarsFrozen },
    { "song-pool-creation-agrees",
      "MM's Shuffle Songs is the freeze's at Generate's and a creation's completion, keys moved since (#1542)",
      Test_SongPoolCreationAgrees },
    { "song-pool-over-capacity",
      "More songs than the shared song pool's song checks are refused at Generate's completion before any attempt, "
      "with OoTMM's sentence and the identity retracted; 23 for 23 creates (#1542)",
      Test_SongPoolOverCapacity },
    { "seed-package-golden-write", "The player's Generate writes the seed package the package golden loads (#1044)",
      Test_SeedPackageGoldenWrite },
    { "seed-package-golden-create", "A file created from a loaded seed package, digested against the golden (#1044)",
      Test_SeedPackageGoldenCreate },
    { "debug-seed-forced-placements",
      "A debug seed with RSBS_FORCE_PLACEMENTS pinned (or none, a timed replay), proved and packaged (#1231, #1286)",
      Test_DebugSeedForcedPlacements },
    // Lane C0: MM's randomizer is reachable and generates headlessly. Needs a
    // display like rando-gen, so `--test all` skips it (below).
    { "mm-rando-gen", "MM rando generation runs headlessly + writes tagged spoiler (Lane C0)", Test_MMRandoGen },
    // #510: the reverse pool end to end over a REAL fill. In this tier, not the
    // display-free one, because OoT's host predicate reads a fill result — with
    // no fill it accepts nothing and the lock would pass vacuously.
    // ADR 0010 increment 2 (#644): the whole paired creation at one seam,
    // the arrival reduced to hydrate-or-refuse, the #582 budget, the one
    // spoiler and #585's join. Same tier and the same reason as the row
    // above: without a REAL fill every table is empty and the legs pass
    // vacuously.
    { "combo-creation-event",
      "One creation event authors both halves; arrival hydrates or refuses and never generates (ADR 0010 "
      "increment 2, #644)",
      Test_ComboCreationEvent },
    // #439: the paired world must activate on the SWITCH-ENTRY path (the only
    // flow a player actually takes), not just the direct OnSaveInit chain.
    // Same display requirement as mm-rando-gen, so `--test all` skips it.
    { "mm-pair-switch-entry", "Paired MM world activates via switch-entry; existing saves untouched (#439)",
      Test_MMPairSwitchEntry },
    // #879: the combo owns MM's paired start; sword and shield are pool items.
    // Same display requirement as mm-pair-switch-entry, so `--test all` skips it.
    { "mm-paired-start",
      "A paired MM half starts with exactly the Ocarina and the Song of Time, never 2Ship's StartingItems block; "
      "the Kokiri Sword and the Hero's Shield are MM pool items (#879)",
      Test_MMPairedStart },
    // #1671 lane B1: the same start under MM's Shuffle Ocarina option.
    { "mm-paired-start-shuffle-ocarina",
      "Under MM's frozen Shuffle Ocarina a paired MM half starts with the Song of Time alone, the Ocarina is placed "
      "from MM's pool and credited when found, and the moon crash plays New Cycle (#1671)",
      Test_MMPairedStartShuffleOcarina },
    // #1069: the same start under the Shared Song of Time rule.
    { "mm-paired-start-shared-song-time",
      "Under the frozen Shared Song of Time rule a paired MM half starts with the Ocarina alone and the Song of Time "
      "is an MM pool item; with the rule off the start keeps it; MM's identity never moves with the rule (#1069)",
      Test_MMPairedStartSharedSongTime },
    // ADR 0010 increment 1.2 lock (b): a pinned master seed that NEEDS the
    // attempt ladder converges, records its winning attempt, and digests the
    // world for the two-process MMPairedAttemptDeterminism diff. Same display
    // requirement as mm-rando-gen, so `--test all` skips it.
    { "mm-paired-attempt", "Pinned multi-attempt seed converges deterministically on the ladder (ADR 0010 inc. 1.2)",
      Test_MMPairedAttempt },
    // ADR 0010 increment 1.2 lock (c): exhaustion is a LOUD failure on the
    // #533 surface, never a silent vanilla Termina. Same display requirement
    // as mm-rando-gen, so `--test all` skips it.
    { "mm-paired-exhaustion", "Unconvergeable paired profile exhausts the ladder and refuses loudly (ADR 0010)",
      Test_MMPairedExhaustion },
    { "mm-round-budget-host-scale", "One seed, one budget verdict at every host scale (#950)",
      Test_MMRoundBudgetHostScale },
    { "mm-golden-seeds-round-budget", "Every golden seed creates on its pinned attempt in the round budget (#950)",
      Test_MMGoldenSeedsRoundBudget },
    // #439 follow-up: the OTHER entry paths into MM gameplay (file-select LOAD,
    // Song of Time / cycle reset, DayTelop) must also reach a live PlayState
    // with the IS_RANDO hooks matching the save. Same display requirement as
    // mm-rando-gen, so `--test all` skips it.
    { "mm-reload-arm-state", "IS_RANDO hooks match the save on MM's non-arrival entry paths (#439)",
      Test_MMReloadArmState },
    // The operator-confirmed P0: a moon crash must not strip a paired world's
    // randomizer identity. Same display requirement, so `--test all` skips it.
    { "mm-moon-crash-arm-state", "A moon crash preserves the paired MM world and its IS_RANDO hooks",
      Test_MMMoonCrashArmState },
    // #487: the owl save (and the file copy) do the same readback-then-commit
    // over gSaveContext that the moon crash did. Same display requirement, so
    // `--test all` skips it.
    { "mm-owl-save-arm-state", "An owl save preserves the paired MM world and its IS_RANDO hooks (#487)",
      Test_MMOwlSaveArmState },
    { "boot-oot", "Shared-context bring-up leaves no null subsystems (#329)", Test_BootOoT },
    { "boot-mm", "MM-first bring-up prerequisites on the shared context (#330)", Test_BootMM },
    // #560: the archive-handle contention lock. Display-free — its own threads
    // ARE the concurrency — so `--test all` runs it; it SKIPs itself when no
    // soh.o2r is mounted (the netplay-relay archive-less control tier).
    { "zip-contention", "Concurrent cold o2r loads return intact resources (#560)", Test_ZipContention },
    { "crossgame-model", "An MM-exclusive model resolves+draws from an OoT-only session (#577)", Test_CrossGameModel },
    { "curated-archive-mount", "Each curated cross-game half mounts on arrival with its host's identity (#577)",
      Test_CuratedArchiveMount },
    // #595/#593: archive-layer order locks. Display-free; both SKIP when the
    // curated archives are not staged.
    { "curated-archive-order", "soh.o2r/2ship.o2r resolve identically in either mount order (#595)",
      Test_CuratedArchiveOrder },
    { "mod-survives-switch", "A registered mod archive still wins after a game switch (#593)",
      Test_ModArchiveSurvivesSwitch },
    { "resource-cache-owner", "Each resource cache owner keeps its own copy of a shared path (#981)",
      Test_ResourceCacheOwner },
    { "resource-cache-owner-unload-filter", "A filtered unload honours the filter's cache owner (#1040)",
      Test_ResourceCacheOwnerUnloadFilter },
    { "skeleton-patcher-mm-layout", "The skeleton patcher writes only the fields MM's SkelAnime has (#1176)",
      Test_SkeletonPatcherMMLayout },
    { "cosmetics-patch-owner-gate", "The Cosmetics Editor patches only while OoT runs (#1040)",
      Test_CosmeticsPatchOwnerGate },
    { "archive-add-dedup", "Re-adding a mounted archive path mounts nothing new (#987)", Test_ArchiveAddDedup },
    { "otr-readd-releases-handle", "A re-added .otr releases the MPQ of the copy it replaced (#1190)",
      Test_OtrReaddReleasesHandle },
    { "texture-cache-freed-node", "The texture cache leaves no slot on a node it freed (#1352)",
      Test_TextureCacheFreedNode },
    { "lus-hardening", "Atomic config save, null-address texture import and signature bounds (#1384)",
      Test_LusHardening },
    { "curated-archive-generator", "make_redship_otr.py refuses a raw-segmented-texture model (#605)",
      Test_CuratedArchiveGenerator },
    { "curated-archive-inapp", "The game generates the curated archives itself, as make_redship_otr.py would (#806)",
      Test_CuratedArchiveInApp },
    { "switch-oot-mm", "Test game switch OoT -> MM", Test_SwitchOoTMM },
    { "switch-mm-oot", "Test game switch MM -> OoT", Test_SwitchMMOoT },
    { "midos-house", "Test Mido's House entrance (test mode)", Test_MidosHouse },
    { "entrance-dedup", "Duplicate entrance links rejected; each portal face routes home (#374)", Test_EntranceDedup },
    { "startup-entrance", "Test startup entrance flow", Test_StartupEntrance },
    { "vb-affinity", "OoT VB hooks stay quiet while MM is active", Test_VBAffinity },
    { "cosmetic-gfx-stub", "MM HUD gfx wrappers write commands and advance the display list", Test_CosmeticGfxStub },
    { "mm-hud-editor-reader", "MM's HUD draws honour the shared menu's HUD placement keys and presets (#1239)",
      Test_MMHudEditorReader },
    { "mm-text-mods", "MM text mods replace and add message table entries, highest priority first (2Ship #2000)",
      Test_MMTextMods },
    { "roundtrip", "Full round-trip with state verification", Test_Roundtrip },
    { "roundtrip-integrity", "OoT SaveContext byte-identical across OoT->MM->OoT (issue #262)",
      Test_RoundtripIntegrity },
    { "shared-roundtrip", "Shared flag/seed survive OoT->MM switch (issue #264)", Test_SharedStateRoundtrip },
    { "shared-item-roundtrip", "Origin-tagged item survives suspend->switch->resume x2, both dirs (ADR 0002)",
      Test_SharedItemRoundtrip },
    // Lane C1: the foreign-item give path tags the shared structure, the
    // crossing awards exactly once, and the placement carve serializes.
    { "foreign-item-give", "Foreign give path tags shared structure; awards once; placements serialize (Lane C1)",
      Test_ForeignItemGive },
    // #493: the reverse direction's OoT-keyed placement carve is a separate key
    // space from the MM-keyed one, serializes byte-exact, and zero-extends.
    { "foreign-item-give-reverse",
      "Reverse (MM->OoT) placement carve: separate key space, serializes, redeems once (#493)",
      Test_ForeignItemGiveReverse },
    // #800 pass 1: an OoT item in an MM shop slot is sold once, crosses once, and is
    // drawn as itself on the shelf and in the Bomb Shop owner's hand.
    { "foreign-item-give-shop", "An OoT item in an MM shop slot: sold once, crosses once, drawn as itself (#800)",
      Test_ForeignItemGiveShop },
    // #488: host selection must reject any check class the game does not arm —
    // the give path is gated on `.eligible`, so an unarmed host strands a
    // crossing and no error is ever raised.
    { "foreign-host-eligibility", "Crossing hosts limited to game-armed check classes (#488)",
      Test_ForeignHostEligibility },
    // #575 item 2: MM gossip stones can hint a crossing host, by the crossed item.
    { "foreign-host-gossip-hint", "MM gossip stones hint crossing hosts by the crossed item (#575)",
      Test_ForeignHostGossipHint },
    // #575 H5a: MM's free stone names a foolish area, in MM's voice.
    { "mm-foolish-stone-hint", "MM's free gossip stone names a foolish area (#575 H5a)", Test_MmFoolishStoneHint },
    // #1439: the pair-level Way of the Hero, both games' stones, MM's hints on.
    { "woth-hints",
      "The pair's Way of the Hero is the hosts its goal cannot do without in either game, both games' stones name "
      "it, and MM's hints default on (#1439)",
      Test_WothHints },
    // #1475 (lane H1): the combined Hint Tracker's MM side. The world row needs a
    // generation; skipped by `--test all` below like its siblings.
    { "mm-hint-sources",
      "MM's 76 hint sources, the resolver's stream, the read record (cleared by a new file, round-tripped by a "
      ".redsave and an OoT -> MM -> OoT crossing pair), the masked pane and the hooks' wiring (#1475)",
      Test_MmHintSources },
    { "mm-hint-sources-world",
      "Over a real paired world the MM hint resolver is the textbox for every source, over the frozen half as over "
      "the live save, moves no stream, and a read item hint marks its MM check Seen (#1475)",
      Test_MmHintSourcesWorld },
    // #1047: a free stone's seed and a trap's type are pure functions of the frozen world.
    { "mm-gossip-stone-seed", "MM's free gossip stone seeds are defined integers (#1047)", Test_MmGossipStoneSeed },
    { "mm-trap-roll-frozen", "MM trap types come from the frozen world and the check (#1047)", Test_MmTrapRollFrozen },
    { "trap-type-parity",
      "Every OoTMM trap type works in both games, its save half reaches the shared pool, and no existing roll moved "
      "(#1424)",
      Test_TrapTypeParity },
    // #1060: SoH's Skip Get Item Animations decides MM's get-item presentation.
    { "mm-get-item-presentation", "SoH's Skip Get Item Animations decides MM's get-item presentation (#1060)",
      Test_MmGetItemPresentation },
    // #1172: MM's small and boss keys draw 2S2H's dungeon key models.
    { "mm-unique-key-models", "MM's dungeon keys draw 2S2H's dungeon key models (#1172)", Test_MmUniqueKeyModels },
    // #1173: the hookshot reticle turns green on a hookshot surface, in both games, and only for the hookshot.
    { "oot-hookshot-reticle-colour", "Only the Hookshot and Longshot reticles turn green on a hookshot surface (#1173)",
      Test_OotHookshotReticleColour },
    { "mm-hookshot-reticle-colour", "Termina's hookshot reticle turns green on a hookshot surface (#1173)",
      Test_MmHookshotReticleColour },
    // SoH #6351: every dungeon map and compass draws in its dungeon's colour.
    { "oot-map-compass-colours", "Every dungeon map and compass draws in its dungeon's colour (SoH #6351)",
      Test_OoTMapCompassColours },
    // #575 H2: MM's own hints name the shared area (H1), never the scene.
    { "mm-hint-area-text", "MM's hints name the shared area, not the scene (#575 H2)", Test_MmHintAreaText },
    // #575 H3c: MM's hints name the OoT area of an MM item hosted in OoT.
    { "mm-hint-crossed-area", "MM's hints name the OoT area of an MM item hosted in OoT (#575 H3c)",
      Test_MmHintCrossedArea },
    // #502: MM's half of the crossing. The reverse row above deliberately stops
    // at a test award callback because MM_AwardSharedItem was a placeholder
    // fprintf; this one drives the real one and the real give behind it.
    { "foreign-award-mm", "MM's real award reaches the real give: once per crossing, deferred safely (#502)",
      Test_ForeignAwardMM },
    // #1222: a foreign pickup the full shared outbox would refuse is held, not lost.
    { "foreign-outbox-full-mm", "MM: a full outbox holds a foreign pickup open and refuses its shop sale (#1222)",
      Test_ForeignOutboxFullMM },
    { "foreign-outbox-full-oot",
      "OoT: the drain holds a pickup the full outbox would refuse, until a row frees (#1222)",
      Test_ForeignOutboxFullOoT },
    // #1635: a held or queued crossing survives a save and quit.
    { "foreign-hold-survives-quit-oot",
      "OoT: a host of an MM item held or queued at a quit is given after the reload, once (#1635)",
      Test_ForeignHoldSurvivesQuitOoT },
    { "foreign-hold-survives-quit-mm",
      "MM: a held host stays eligible through a commit, a moon crash, a cycle reset and a load (#1635)",
      Test_ForeignHoldSurvivesQuitMM },
    // #878: both arrivals' real consumers redeem a crossing and toast nothing:
    // the item was announced at its pickup.
    { "crossing-arrival-toasts", "A crossing toasts nothing its pickup already announced, on both legs (#878)",
      Test_CrossingArrivalToasts },
    // #1203 guard (Woodfall forensics): a crossed MM song lands as its quest bit
    // and free play accepts it. Restores what it touches.
    { "mm-crossing-song-playable", "An MM song crossed from Hyrule is owned and playable in Termina (#1203 guard)",
      Test_MMCrossingSongPlayable },
    // #1062/#1099 guard: the D-pad plays MM's ocarina notes and songs.
    { "mm-ocarina-dpad-notes", "The D-pad plays Termina's ocarina notes and songs with the D-pad key on (#1062 guard)",
      Test_MMOcarinaDpadNotes },
    // #510's foreign-pool-mm and #495's foreign-item-class rows are RETIRED with
    // the pinned pools (ADR 0010 increment 3, D3); see the note at the end of
    // tests/test_foreign_items.c for where each claim is locked now.
    // #525: shared cross-game resources. Display-free, ROM-free and save-free —
    // everything under test is gComboCtx plus a RAM watermark table.
    { "shared-resources", "One quantity across both games: watermark, disciplines, seed, heart clamp (#525)",
      Test_SharedResources },
    // #879: the Shared Ocarina rule (#668) is retired. Same display-free,
    // ROM-free, save-free shape as the row above — gComboCtx, the RAM watermark
    // table, and the frozen record.
    { "shared-ocarina-retired",
      "The retired Shared Ocarina rule: the ocarina is never shared, and an older world's bit loads healthy (#879)",
      Test_SharedOcarinaRetired },
    // #886: one Kokiri Sword across both games when the frozen combo bit arms it.
    // ROM-free: gComboCtx, the RAM watermark table and both games' real shims.
    { "shared-kokiri-sword",
      "One Kokiri Sword across both games when the frozen combo bit arms it, and neither crosses when it does not "
      "(#886)",
      Test_SharedKokiriSword },
    // #970: the Shared Bottles rule. ROM-free: the resolver and the frozen record,
    // both games' real harvest and apply shims, and the real composer over both
    // games' real classifications.
    { "shared-bottles-rule",
      "The Shared Bottles key is read into the frozen item rules record, and the fingerprint carries it (#970)",
      Test_SharedBottlesRule },
    { "shared-bottles-tier",
      "With the Shared Bottles rule on, a bottle found in one game unlocks an empty bottle slot in the other on "
      "arrival, up to OoT's four; off, nothing crosses (#970)",
      Test_SharedBottlesTier },
    { "shared-bottles-trim",
      "With the Shared Bottles rule on, the fill keeps four of the pair's bottle items; off, it trims none (#970)",
      Test_SharedBottlesTrim },
    // #991/#992: one wallet progression across both games. ROM-free: gComboCtx,
    // the RAM watermark table, OoT's real shims, logic's capacity and the
    // per-frame rupee handler.
    { "shared-wallet",
      "A wallet found in Termina is the pair's wallet: the apply sets OoT's flag, and a wallet-less arrival never "
      "debits the rupee pool (#991, #992)",
      Test_SharedWallet },
    // #1163 / #1159: a load reconciles OoT's live save with the pool. ROM-free:
    // a real .redsave, OoT's real load seam, harvest and give.
    { "shared-pool-load-reconcile",
      "Loading a paired file puts the shared pool into OoT before anything is earned or spent: rupees, hearts and "
      "magic gained after a load are no longer dropped, and a file saved from Termina shows the pool (#1163, #1159)",
      Test_SharedPoolLoadReconcile },
    // #1061: a bombchu pack found in the other game credits the one shared count
    // at its pickup. ROM-free: gComboCtx, the RAM watermark table, both games'
    // real shims, pickup cores and MM's arrival consumer.
    { "shared-bombchu-pickup",
      "A bombchu pack found in the other game credits the shared count at its pickup, and MM's bomb-bag cap no "
      "longer eats it (#1061)",
      Test_SharedBombchuPickup },
    // #1120: the #1061 credit for the capacity tiers. ROM-free: gComboCtx, the
    // RAM watermark table, both games' real shims, pickup cores and arrival
    // consumers.
    { "shared-tier-pickup",
      "A far game's capacity tier found on a host steps the shared pool at its pickup and raises the finder's tier "
      "at once, never crossing (#1120)",
      Test_SharedTierPickup },
    // #1284: a far game's wallet stepped at its pickup fills the running game's
    // rupees to the new cap under the pair's frozen fill-wallets rule. ROM-free.
    { "shared-wallet-fill-hyrule",
      "MM's wallet found in Hyrule fills OoT's rupees to the new cap when the pair's frozen fill-wallets rule (OoT's "
      "Full Wallets) is on (#1284)",
      Test_SharedWalletFillHyrule },
    { "shared-wallet-fill-termina",
      "OoT's wallet found in Termina fills MM's rupees to the new cap when the pair's frozen fill-wallets rule is on, "
      "once (#1284)",
      Test_SharedWalletFillTermina },
    // #976: the cross-game item rules record and the shared-family OR merge.
    { "cross-item-rules-record",
      "The cross-game item rules are a frozen record folded into the fingerprint only when set, and a file with a "
      "rule this build cannot honour is refused at load (#976)",
      Test_CrossItemRulesRecord },
    { "shared-family-merge",
      "The shared-family bitset merges by OR in both directions, arms only from the frozen rules, and reaches both "
      "games through their real harvest and apply shims (#976)",
      Test_SharedFamilyMerge },
    // #1068: the Shared Shields rule on the #976 mechanism. ROM-free: the
    // registry, the bag's pair list, the real composer over both games' real
    // classifications, and both games' real harvest and apply shims.
    { "shared-shields-pairs",
      "The Shared Shields rule arms the Hylian/Hero's and Mirror/Mirror families both games register, and the bag "
      "makes each one row both solvers credit (#1068)",
      Test_SharedShieldsPairs },
    { "shared-shields-arrival",
      "With the Shared Shields rule on, a shield found in one game is given and worn in the other on arrival; off, "
      "nothing crosses (#1068)",
      Test_SharedShieldsArrival },
    // #1069: the Shared Song of Time rule on the same mechanism. ROM-free, as
    // the shields rows.
    { "shared-song-of-time-pairs",
      "The Shared Song of Time rule arms the family both games register their Song of Time as, and the bag makes the "
      "two copies one row both solvers credit (#1069)",
      Test_SharedSongOfTimePairs },
    { "shared-song-of-time-arrival",
      "With the Shared Song of Time rule on, the song learnt in one game is known in the other at its arrival; off, "
      "nothing crosses (#1069)",
      Test_SharedSongOfTimeArrival },
    // #1065: the Shared Lens of Truth on the #976 mechanism.
    { "shared-lens-rule",
      "The Shared Lens of Truth is one Cross-Game Rule, off by default, frozen at creation into the fingerprint, and "
      "restored from the file at load (#1065)",
      Test_SharedLensRule },
    { "shared-lens-merge",
      "Both games register their Lens of Truth as the shared family, and a lens found in either game is in the "
      "other's inventory at arrival through the real shims (#1065)",
      Test_SharedLensMerge },
    // #1066: Shared Epona's Song and Shared Song of Storms on the same mechanism.
    { "shared-songs-rule",
      "Shared Epona's Song and Shared Song of Storms are two Cross-Game Rules, off by default, frozen at creation "
      "into the fingerprint, and restored from the file at load (#1066)",
      Test_SharedSongsRule },
    // #1587 S1: the Shared Sun's Song and Shared Saria's Song rules, hidden.
    { "shared-sun-saria-rule",
      "Shared Sun's Song and Shared Saria's Song are two second-word Cross-Game Rules, off by default, hidden "
      "(Generate refuses them), frozen into the fingerprint, and restored from the file at load (#1587)",
      Test_SharedSunSariaRule },
    { "shared-songs-merge",
      "Both games register Epona's Song and the Song of Storms as shared families, and a song learnt in either game "
      "is known in the other at arrival through the real shims (#1066)",
      Test_SharedSongsMerge },
    { "shared-songs-off-junk-give",
      "Under Shuffle Songs Off, armed first-word shared songs stay fixed at home and convert only the second-reached "
      "default check to junk in either pickup order (#1561)",
      Test_SharedSongsOffJunkGive },
    // #1169 XW10: the seven shared warp songs on the second family word. ROM-free.
    { "shared-warp-family-storage",
      "The second family word is appended at 2716 (layout revision 4), its members register at the shared warp-song "
      "bits only, it is armed from the frozen word, harvested by OR and carried by the live shims, and the bag's "
      "pairs follow the first word's without truncation (#1169 XW10)",
      Test_SharedWarpFamilyStorage },
    { "shared-start-credit",
      "A shared family OoT starts with becomes one start credit of MM's member, in both rule words, only under its "
      "frozen rule, and the builder installs nothing (#1552)",
      Test_SharedStartCredit },
    { "warp-song-held",
      "Whether Link holds a warp song in a game is OoTMM's has_song_X over every song, game, extension, shared rule "
      "and holding (#1169 XW10)",
      Test_WarpSongHeld },
    { "shared-warp-songs-merge",
      "Both games register their own copy of each warp song, and through the real shims a song learnt in either game "
      "is known in the other at arrival and at the load seam; the matchers answer from the family; a far copy is "
      "credited at pickup (#1169 XW10)",
      Test_SharedWarpSongsMerge },
    // #1587 S2: the Shared Sun's Song and Shared Saria's Song members. ROM-free.
    { "shared-sun-saria-merge",
      "Both games register their own Sun's Song and Saria's Song as the shared families' members, and through the "
      "real shims a song learnt in either game is known in the other at arrival, at the load seam and at pickup; the "
      "MM members' pooled follows the frozen rule, so the pair is built with MM's row at 0 (#1587)",
      Test_SharedSunSariaMerge },
    // #1067: the Shared Ocarina Buttons rule on the same mechanism, five pairs
    // behind one bit. ROM-free, as the shields rows.
    { "shared-ocarina-buttons-pairs",
      "The Shared Ocarina Buttons rule arms the five button families both games register, and the bag makes each one "
      "row both solvers credit (#1067)",
      Test_SharedOcarinaButtonsPairs },
    { "shared-ocarina-buttons-arrival",
      "With the Shared Ocarina Buttons rule on, a button found in one game is owned in the other on arrival; a game "
      "whose own shuffle is off shares nothing; off, nothing crosses (#1067)",
      Test_SharedOcarinaButtonsArrival },
    // #1369: the Shared Swim rule and the pair's one Shuffle Swim / Shuffle
    // Ocarina Buttons. The rule row needs the CVar store; the other two are
    // ROM-free, as the buttons rows.
    { "shared-swim-rule",
      "The Shared Swim rule ships on and freezes only while a game shuffles swim, the coupled-buttons marker only with "
      "the buttons rule and a button shuffle, and a load reads the gated bit as the file decided it (#1369)",
      Test_SharedSwimRule },
    // #1652 A0 / #1702 C0: the pair's one stick bag / nut bag shuffle, and its one
    // Child's Wallet / Bombchu Bag shuffle, frozen world identity.
    { "combo-bag-shuffle-frozen",
      "The pair's one Deku Stick Bag / Deku Nut Bag shuffle, and its one Child's Wallet / Bombchu Bag shuffle, freeze "
      "at the paired creation from OoT's options, read false unfrozen, ignore a later change of the option, and "
      "survive the rollback, a seed package and a .redsave (#1652, #1702)",
      Test_ComboBagShuffleFrozen },
    // #1652 A1 / A3: the bag gates both games. ROM-free: gComboCtx, the RAM
    // watermark table, MM's real give, conversion and gate helpers, MM's real
    // pickup core and both games' real shims; no CVar, no OTRGlobals.
    { "mm-stick-nut-bag-gate",
      "Under the pair's frozen Deku Stick Bag / Deku Nut Bag shuffle Majora's Mask is born without the bag, its give, "
      "drops, shelves and checks refuse sticks and nuts until the pair's one bag, and a bag found in Termina opens "
      "both games at its pickup; with the shuffles off nothing changes (#1652)",
      MMStickNutBagGate_Run },
    // #1702 C3: Majora's Mask's own Shuffle Child's Wallet. ROM-free: gComboCtx, the
    // RAM watermark table, MM's real give, conversion, gate helpers and shims; no
    // CVar, no OTRGlobals.
    { "mm-child-wallet-gate",
      "Under Majora's Mask's own Shuffle Child's Wallet the half is born with no wallet and no rupees, holds none "
      "until its own Child's Wallet, and pays nothing above price 0 without it; files made before it are unchanged "
      "(#1702)",
      MMChildWalletGate_Run },
    // #1702 C4: Majora's Mask's own Tycoon's Wallet. ROM-free: MM's real
    // obtainability, conversion, give and removal; no CVar, no OTRGlobals.
    { "mm-tycoon-wallet",
      "Under Majora's Mask's own Tycoon's Wallet its third Progressive Wallet is the Tycoon's (tier 3, 999 Rupees, "
      "the shared tier); with the option off every answer is 2Ship's (#1702)",
      MMTycoonWallet_Run },
    // #1702 C8: the pair's one Bombchu Bag. ROM-free: MM's real give, obtainability,
    // conversion, ammo change, removal, gate helpers, shims and pickup core; no CVar,
    // no OTRGlobals.
    { "mm-bombchu-bag-gate",
      "In a file that shares one Bombchu Bag Majora's Mask holds Bombchus only in that bag (20 / 30 / 50, Single 50), "
      "never in its Bomb Bag, and refuses them before it; every other file answers as before (#1702)",
      MMBombchuBagGate_Run },
    { "shared-swim-pairs",
      "Both games register their swim as the Shared Swim family, the bag pairs them into one row both solvers credit, "
      "and MM's sites take the pair's one shuffle from the frozen record (#1369)",
      Test_SharedSwimPairs },
    { "shared-swim-arrival",
      "With the Shared Swim rule on, swim found in one game is held in the other on arrival, and a coupled MM shares "
      "the button it found; off, nothing crosses (#1369)",
      Test_SharedSwimArrival },
    // #968: Shared Fire, Ice and Light Arrows on the same mechanism.
    { "shared-arrows-rule",
      "Shared Fire, Ice and Light Arrows are three Cross-Game Rules, off by default, frozen at creation into the "
      "fingerprint, and restored from the file at load (#968)",
      Test_SharedArrowsRule },
    { "shared-arrows-merge",
      "Both games register their Fire, Ice and Light Arrows as shared families, and an arrow found in either game is "
      "in the other's inventory at arrival through the real shims (#968)",
      Test_SharedArrowsMerge },
    // #978 (absorbs #969): the five shared masks on the same mechanism.
    { "shared-masks-rule",
      "The Shared Goron, Zora, Keaton and Truth masks and the Shared Bunny Hood are five Cross-Game Rules, off by "
      "default, frozen at creation into the fingerprint, and restored from the file at load (#978)",
      Test_SharedMasksRule },
    { "shared-masks-merge",
      "Both games register their five shared masks as shared families, and a mask found in either game is owned in "
      "the other at arrival through the real shims (#978)",
      Test_SharedMasksMerge },
    { "shared-masks-bunny-boost",
      "With the shared Bunny Hood rule frozen on, OoT's Bunny Hood gets SoH's Bunny Hood Effect speed boost whatever "
      "the enhancement's own setting, and nothing is written to that setting (#969)",
      Test_SharedMasksBunnyBoost },
    { "combo-spoiler-view", "In-game spoiler view model: named crossings, collected state, unpaired != empty (#496)",
      Test_ComboSpoilerView },
    { "combo-spoiler-window", "Common-owned spoiler window registers de-collided; inert under every active game (#496)",
      Test_ComboSpoilerWindow },
    // Combo tracker (#458): both games' progress through per-game adapters —
    // MM's frozen shadow at registered offsets, OoT's suspended heap through a
    // registered vtable — staleness-labelled, plus the window's inertness.
    { "combo-tracker-view", "Tracker adapters recover authored MM shadow + OoT heap worlds, staleness-labelled (#458)",
      Test_ComboTrackerView },
    { "combo-tracker-window",
      "Combo tracker window registers de-collided; inert under every active game and absent adapters (#458)",
      Test_ComboTrackerWindow },
    { "combo-hint-tracker-window",
      "Combined Hint Tracker under SoH's name: inert, SoH's grouping both panes, cross-game Seen (#1475)",
      Test_ComboHintTrackerWindow },
    { "combo-item-view",
      "Item rows from OoT's live save or frozen shadow, never live for the inactive game; shared group label (#458)",
      Test_ComboItemView },
    { "combo-item-view-new-file",
      "The OoT item adapter and the .redsave slot panel read the save Ship of Harkinian's own new-file path authors "
      "(Save_InitFile, no 'ZELDAZ') as a save, live and as the shadow; the title's attract save stays no data (#873)",
      Test_ComboItemViewNewFile },
    { "oot-debug-save-flags",
      "Debug saves (attract, mode 1, maxed mode 2) set rando ability flags and bean souls while mode 0 stays "
      "normal (upstream PR 7311, #1879)",
      Test_OoTDebugSaveFlags },
    { "oot-file-select-hide-quests",
      "File Select quest visibility, NextVisibleQuest seam, version 12 migration, and registrars (#1907)",
      Test_OoTFileSelectHideQuests },
    { "combo-item-tracker-window",
      "Item Tracker overlay registers de-collided; inert under every game and while unpaused; draws the view (#458)",
      Test_ComboItemTrackerWindow },
    // MM randomizer options surface (#497 step 4, #499). Three locks, split by
    // what they can see: the table needs MM's headers, the profile needs MM's
    // SaveContext, the window needs a Gui.
    { "mm-rando-options", "Every MM rando option has a row, a label, a bound cvar, and honest gating (#497)",
      Test_MMRandoOptions },
    { "mm-placement-confinement",
      "MM's Own Dungeon and Song Locations reach the single bag as host groups that agree with 2Ship's rule, the "
      "defaults confine nothing, and the four placement options fold by name only when set (#1502)",
      Test_MMPlacementConfinement },
    { "pair-songs-mapping",
      "Majora's Mask's Shuffle Songs follows Ocarina of Time's through one mapping, captured at the freeze, kept "
      "through the file-create invalidation and cleared once MM's half is made (#1542)",
      Test_PairSongsMapping },
    { "song-check-tables",
      "Both games' 23 song checks host the other game's item only behind one switch that is off in production; Impa "
      "refuses under Skip Child Zelda; with the switch off every host answer is the base commit's (#1542 S0)",
      Test_SongCheckTables },
    { "mm-song-host-guard",
      "A delivered MM song host armed again on a later cycle gives and shows nothing; first deliveries, chests and "
      "the three-day reset of Healing's crossing host deliver exactly once (#1542 S0)",
      Test_MMSongHostGuard },
    { "mm-paired-profile", "The paired MM profile honours explicit choices and publishes a moving digest (#499)",
      Test_MMPairedProfile },
    // #1587 stage A: MM's own Sun's Song / Saria's Song rows under the shared rules.
    { "mm-shared-song-row-coupled",
      "Under an offered Shared Sun's Song or Shared Saria's Song MM's own row resolves on in a paired profile, from "
      "the keys and never the frozen record, without writing MM's key, and the load matches at the file's word "
      "(#1587)",
      Test_MMSharedSongRowCoupled },
    // Spoiler-drop identity gate (#610): a dropped spoiler's cross-game section
    // is a COMBO commit, so it reaches gComboCtx only when its identity names
    // the live pairing; divergence refuses through the #533 surface.
    { "mm-spoiler-identity", "A spoiler's foreign section commits only when its identity names the live pairing (#610)",
      Test_MMSpoilerIdentity },
    { "mm-spoiler-drop-toast-1755", "MM's spoiler drop toasts reach the shared overlay (2Ship upstream PR 1732)",
      Test_MMSpoilerDropToast1755 },
    { "mm-rando-polish",
      "Plain Check Tracker scene names in both trackers and a refused unknown spoiler item (2Ship #1775, #1478)",
      Test_MMRandoPolish },
    { "mm-foreign-pickup-gate", "An unpaired session authors no durable shared-item record on a foreign pickup (#610)",
      Test_MMForeignPickupGate },
    { "mm-paired-spoiler-name", "A paired spoiler whose seed name is another identity's goes to <seed>-<fp> (#1055)",
      Test_MMPairedSpoilerName },
    // ADR 0011 increment 1 (#498): the arrival gate that CONSUMES the combo
    // divergence diff. The refusal must NAME the diverged rule, not merely
    // refuse — that capability is what the twelve-byte record buys over ADR
    // 0009's reserved four-byte digest.
    { "mm-combo-settings-gate",
      "A divergent combo record refuses at arrival BY NAME; a legacy pair freezes the shipped defaults (#498)",
      Test_MMComboSettingsGate },
    { "combo-mm-options-page",
      "The MM options pages' model: columns, row states and reasons, notes, and the freeze gate (#497)",
      Test_ComboMMOptionsPage },
    { "mm-hookshot-anywhere", "Hookshot Anywhere (MM) pure surface and logical helpers (#1574)",
      Test_MMHookshotAnywhere },
    // Netplay 1a (ADR 0005, #460): the sourced-grant model, transport-free.
    { "grant-idempotency", "Retransmit delivers once; a second gift of the same item delivers twice (ADR 0005)",
      Test_GrantIdempotency },
    { "grant-redeem-no-switch", "Grants redeem in received order at a safe point, no switch machinery (ADR 0005)",
      Test_GrantRedeemNoSwitch },
    { "grant-overflow", "Full array refuses loudly, backpressures sources, reclaims redeemed slots (ADR 0005)",
      Test_GrantOverflow },
    { "grant-persistence",
      "Cursors + overflow ride the .redsave; legacy loads unset; reset retires atomically "
      "(ADR 0005)",
      Test_GrantPersistence },
#ifdef RSBS_NETPLAY
    // Netplay 1b (ADR 0007, #460): the grant relay, over a loopback ledger with
    // multi-server's semantics. Registered only when the relay is built.
    { "relay-wire-format", "Relay wire format matches golden vectors; foreign payloads skip (ADR 0007)",
      Test_RelayWireFormat },
    { "relay-loopback",
      "Loopback peers: retransmit delivers once, two peers' same item delivers twice, "
      "self-echo filtered (ADR 0007)",
      Test_RelayLoopback },
    { "relay-catchup", "Late joiner catches up from ledger base 0; grants survive a cross-game switch (ADR 0007)",
      Test_RelayCatchup },
    { "relay-backpressure", "A full array backpressures the relay without losing the grant (ADR 0007)",
      Test_RelayBackpressure },
    { "relay-suspend-latch",
      "Suspend stops applying but not polling; resume drains in order; session "
      "invalidation retires the inbox (ADR 0007)",
      Test_RelaySuspendLatch },
#endif
    { "context", "Test context/state management", Test_Context },
    // Clears all frozen states on entry and exit, so it must not run between a
    // test that freezes and one that expects that freeze to still be there.
    { "hotswap-freeze", "F10 hot swap freezes the departing game; frozen state is single-use (#364)",
      Test_HotSwapFreeze },
    // #440: the inverse #400 never got. Retiring a blob ON CONSUME stops it
    // being consumed twice; it does nothing about a dead session's blob still
    // being there for the NEXT session's first consume. Like hotswap-freeze
    // this clears all frozen states on entry and exit, so it must not run
    // between a test that freezes and one expecting that freeze to persist.
    { "session-invalidation", "Soft reset / new game retire cross-game session state; loads still restore (#440)",
      Test_SessionInvalidation },
    { "lifecycle", "Game lifecycle unit tests", Test_Lifecycle },
    // Unified save (.redsave) headless coverage (issue #35, Phase 2 T6).
    { "save-roundtrip-tiers", "Unified .redsave preserves ComboContext + both SaveContexts (#35)",
      Test_SaveRoundtripTiers },
    { "save-header", "Unified .redsave header fields + CRC are well-formed (#35)", Test_SaveHeader },
    { "save-has-delete", "Unified save HasSave/DeleteSave lifecycle (#35)", Test_SaveHasDelete },
    { "save-version-reject", "Unified save Load rejects unknown version, no clobber (#35)", Test_SaveVersionReject },
    { "save-size-mismatch", "Unified save Load rejects oversized tier, no clobber (#35)", Test_SaveSizeMismatch },
    { "save-legacy-size", "Unified save Load zero-extends shorter v6 tiers; v1-v5 refused as older (#35)",
      Test_SaveLegacySize },
    { "save-crc-corrupt", "Unified save Load rejects corrupt payload, no clobber (#35)", Test_SaveCrcCorrupt },
    // #533: REFUSED as a first-class slot state, distinct from ABSENT.
    { "save-refused-quarantine", "A refused .redsave is quarantined byte-exact and the slot write-latched (#533)",
      Test_SaveRefusedQuarantine },
    { "save-write-latch", "Save refuses slots this session never loaded/created/erased (#533)", Test_SaveWriteLatch },
    { "save-arm-on-create", "File-create quarantines a failing .redsave before its first write (#533)",
      Test_SaveArmOnCreate },
    { "save-refused-meta", "The slot surface reports ABSENT / VALID / REFUSED distinctly (#533)",
      Test_SaveRefusedMeta },
    // Tier-1 format-headroom locks: the migration path Lane A's widened
    // sharedItems rides on. Without these, "ComboContext can grow" is a claim.
    { "save-combo-legacy-record", "A shorter v6 Tier-1 record still loads and zero-extends",
      Test_SaveComboLegacyRecord },
    { "save-combo-record-fixed", "Tier-1 written at a fixed padded size; headroom round-trips",
      Test_SaveComboRecordFixed },
    { "save-combo-oversize", "Load rejects an oversized Tier-1 record, no clobber", Test_SaveComboOversize },
    { "save-layout-pins", "Save format 6: every layout pin's compiled value, UNPINNED while 0", Test_SaveLayoutPins },
    { "save-format-v6-fixture", "Save format 6: the committed fixture loads and reads back by name",
      Test_SaveFormatV6Fixture },
    { "save-tagged-items", "Origin-tagged shared items round-trip; empty slots stay unset (ADR 0002)",
      Test_SaveTaggedItems },
    // The shared-item overflow (Tier-5, format v5): one logical outbox past the fixed 64 slots (Refs #1222).
    { "save-shared-item-overflow-roundtrip", "Crossings past the fixed 64 shared-item slots save and load in order",
      Test_SaveSharedItemOverflowRoundtrip },
    { "save-shared-item-overflow-legacy",
      "A v4 .redsave is refused as an older version; a v6 save ends in an empty Tier-5",
      Test_SaveSharedItemOverflowLegacy },
    { "save-shared-item-overflow-reset-restore",
      "The moon-crash reset restores both shared-item segments to the last commit (#785)",
      Test_SaveSharedItemOverflowResetRestore },
    { "shared-item-overflow-order", "Both shared-item segments are one array: pickup order, compaction across them",
      Test_SharedItemOverflowOrder },
    { "shared-item-overflow-has-room", "The outbox has room at 64 un-redeemed crossings, refuses only at its cap",
      Test_SharedItemOverflowHasRoom },
    // The commit choke point (#537/#531): one game-thread-marshalled snapshot,
    // a monotonic generation in both artifacts, and load-time skew detection.
    { "commit-generation-monotonic", "Choke-point commits stamp a monotonic Tier-1 generation (#537)",
      Test_CommitGenerationMonotonic },
    { "commit-torn-write", "Post-stage mutation cannot reach the .redsave; the #537 tear is unrepresentable",
      Test_CommitTornWrite },
    { "commit-generation-order", "An older generation never replaces a newer .redsave commit (#851)",
      Test_CommitGenerationOrder },
    { "commit-generation-skew", "Load detects .redsave/.sav freshness divergence (#531/#589)",
      Test_CommitGenerationSkew },
    // Whole-file commit (#589): a durable save in either half commits BOTH
    // halves at one generation, and on load the newest whole commit wins —
    // which is what retires #531's permanent item loss.
    { "whole-file-commit", "One commit carries both halves; the newest whole commit is the authority (#589)",
      Test_WholeFileCommit },
    { "whole-file-redeemed-item", "A REDEEMED record and the world it was redeemed into survive together (#531)",
      Test_WholeFileRedeemedItem },
    // The frozen COMBO-LEVEL rule record (ADR 0011 increment 1, #498). Four
    // rows split by what each can prove: the carve is format, the digest input
    // is byte-pinned, the diff names the rule, and a legacy pair freezes rather
    // than being orphaned. The arrival GATE that consumes the diff is its own
    // row (mm-combo-settings-gate), MM-side.
    { "combo-settings-format", "The combo record is .redsave format and its defaults reproduce today's world (#498)",
      Test_ComboSettingsFormat },
    { "combo-settings-canonical",
      "canonical() and the whole-pair fingerprint are pinned byte-for-byte (ADR 0011 decision 1.4)",
      Test_ComboSettingsCanonical },
    { "combo-generator-version",
      "comboSettingsHash folds RSBS_GENERATOR_VERSION; older files verify; the bag seed ignores it (#1003)",
      Test_ComboGeneratorVersion },
    { "combo-settings-divergence", "The divergence diff names WHICH combo rule diverged (ADR 0011 decision 1.1)",
      Test_ComboSettingsDivergence },
    { "combo-settings-legacy-freeze",
      "A legacy paired file freezes the shipped defaults at its first crossing and compares thereafter (O5)",
      Test_ComboSettingsLegacyFreeze },
    // ADR 0011 increment 2: the tier-4 keys and the pane. The authoring row
    // proves the keys reach the record BEFORE the freeze and are refused after
    // it; the window row is the common-owned pane's headless lock.
    { "combo-settings-authoring",
      "The six tier-4 keys author the combo record before the freeze and are refused after it (ADR 0011 inc 2, #668)",
      Test_ComboSettingsAuthoring },
    { "combo-settings-window",
      "Common-owned combo settings pane registers de-collided; inert under every game and pairing state (ADR 0011)",
      Test_ComboSettingsWindow },
    { "mm-scene-parse", "MM scene commands parse via the S2H factory (#344)", Test_MMSceneParse },
    { "seq-map-bounds", "Sequence-map capacity covers the id range + custom slack (#371, #378)", Test_SeqMapBounds },
    { "audio-font-ids", "Sound font ids are 16-bit in both games, through the shared factory (#1743, #1467)",
      Test_AudioFontIds },
    { "mm-audio-editor-replacement",
      "MM's sequence lookup answers from MM's own replacement keys, and SoH's randomize mode reaches MM (#1239)",
      Test_MMAudioEditorReplacement },
    { "oot-audio-editor-entries",
      "SoH's Audio Editor shows its missing music rows, randomizes Ending, and keeps None silent (O12)",
      Test_OoTAudioEditorEntries },
    { "item-age-reqs-bounds", "OoT's gItemAgeReqs covers ITEM_ROCS_FEATHER and every u8 ItemID (#983)",
      Test_ItemAgeReqsBounds },
    { "item-actions-bounds", "OoT sItemActions covers ITEM_ROCS_FEATHER and every u8 ItemID (#984)",
      Test_ItemActionsBounds },
    { "cvar-classification", "Cross-game CVar classification matches ADR 0003 + the inventory (#34)",
      Test_CVarClassification },
    { "twoship-import-mm-keys", "The 2Ship config import carries every MM-only key with a shared-menu row (#1240)",
      Test_TwoShipImportMmKeys },
    { "active-queue", "__osGetActiveQueue returns a walkable list, not a return register (#385)", Test_ActiveQueue },
    { "oot-audio-init-guard", "OoT synth no-ops while gAudioContextInitalized == false (#365)",
      Test_OoTAudioInitGuard },
    { "mm-volume-live-apply",
      "SoH's volume sliders reach MM's sequence players while MM's audio is up, a no-op while it is down (#1235)",
      Test_MMVolumeLiveApply },
    { "gp-watchdog", "Gameplay round-trip watchdog is wall-clock budgeted, can fire before the timeout (#376)",
      Test_GpWatchdog },
    { "stderr-capture-sync", "A stderr-capture query sees the line its caller just wrote (#901)",
      Test_StderrCaptureSync },
    { "pfc-creation-bag-line", "The paired-creation watcher accepts Generate's completion single-bag line (#1135)",
      Test_PfcCreationBagLine },
    { "mm-scene-execute", "MM scene commands execute against a PlayState (#344)", Test_MMSceneExecute },
    { "mm-culling-binding", "MM's Ship_ExtendedCulling* bind MM's Actor, not OoT's (#382)", Test_MMCullingBinding },
    { "mm-gi-shim", "MM hook registration goes through the MM-owned shim, not the shared 4-byte instance (#395)",
      Test_MMGIShim },
    { "mm-notification-binding",
      "MM's toasts reach OoT's overlay through the MM_Notify_Emit bridge, Options stays layout-identical (#427)",
      Test_MMNotificationBinding },
    { "mm-fb-effects-binding", "MM's scaled framebuffer draw binds its own body against MM's dimensions (#386)",
      Test_MMFbEffectsBinding },
    // Flash page-table OOB from the 0xFF fileNum sentinel: the moon-crash reset
    // (and the owl-delete write it fires) index the fixed-size flash tables far
    // out of bounds in a cross-game MM session, then copy the garbage over the
    // live save. Pure (no display), so it runs in the display-free suite.
    { "mm-flash-filenum-oob", "Flash page indices stay in bounds for fileNum 0xFF; moon-crash reset keeps the save",
      Test_MMFlashFileNumOob },
    // MM's redship-native unified-save capture (#35 follow-up). MM has no
    // persistence in single-exe (2s2h/SaveManager/*.cpp is link-excluded and
    // the flash stubs are a -1 read plus an empty write), so every .redsave's
    // Tier-3 was zeros and sourceGame could never say GAME_MM. Locks slot
    // normalization, the no-slot no-op, the file round trip, and — the subtle
    // one — that the capture is FULL-WIDTH rather than a sizeof(Save) prefix.
    // Pure (no display, no ROM).
    { "mm-unified-save-capture",
      "MM captures its live SaveContext into the unified slot, full-width and round-tripping",
      Test_MMUnifiedSaveCapture },
    // #926: two copies of each save-writing row at once must both pass (each
    // process writes its own scratch directory). Spawns this executable.
    { "test-scratch-concurrent", "Two concurrent copies of each save-writing row both pass (per-process scratch dirs)",
      Test_TestScratchConcurrent },
    // #824/#925: the same rows, plus the foreign-item and .redsave rows, in a
    // working directory whose every fixed name is already taken. Spawns this
    // executable.
    { "test-scratch-poisoned-cwd",
      "Save-writing rows pass in a working directory whose Save/ and fixed scratch names are poisoned (#824, #925)",
      Test_TestScratchPoisonedCwd },
    // #1692: a row given a private home (RSBS_TEST_HOME) writes only there, and two
    // at once write only their own. Driven by CMake/CheckRowHome.cmake (the
    // RowHomeIsolation row); without its variables both skip.
    { "row-home-probe", "Reports where a row given RSBS_TEST_HOME works and writes there (#1692)", Test_RowHomeProbe },
    { "row-home-probe-pair", "Two row-home probes at once in one directory, each with its own home (#1692)",
      Test_RowHomeProbePair },
    // #564 V18: an MM save that cannot commit is told to the player, once per
    // cause. Pure (no display, no ROM).
    { "mm-save-failure-surface", "An MM save that cannot commit shows a 'Save failed:' toast, once per cause",
      Test_MMSaveFailureSurface },
    // #564 V21: MM may not author a new save over an open paired file. No display,
    // no ROM; the display-free shared Context bring-up for leg 7's Debug Mode keys.
    { "mm-new-save-session-guard", "MM authors no new save over an open paired file; its title retires the session",
      Test_MMNewSaveSessionGuard },
    // A capture the #533/#568 write latch refuses must be a no-op on the
    // SHARED-RESOURCE POOL too, not just on the file: the harvest used to run
    // ahead of the latch check, so a refused commit still credited (or debited)
    // rupees/hearts/magic/ammo and raised permanent monotonic tiers for a record
    // that never reached disk. Pure (no display, no ROM).
    { "mm-capture-harvest-gate", "a latch-refused MM capture leaves the shared-resource pool untouched (#591)",
      Test_MMCaptureHarvestGate },
    // Same class as mm-capture-harvest-gate above, on OoT's OnExitGame seam:
    // the harvest used to run ahead of the #533/#568 latch check, so a
    // refused exit-save still credited (or debited) rupees/hearts/magic and
    // raised permanent monotonic tiers for a record that never reached disk.
    // Pure (no display, no ROM).
    { "oot-exit-harvest-gate", "a latch-refused OoT exit-save leaves the shared-resource pool untouched (#606)",
      Test_OoTExitHarvestGate },
    // ADR 0009 decision 4b: MM's cross-game game-over "don't continue" exit is
    // an AUTOSAVE POINT iff the Autosave enhancement is on -- a whole-file
    // commit after the #625 revive with the interval clock reset -- and writes
    // nothing at the death moment with it off. Display-free and ROM-free; the
    // bring-up it takes is for CVarSetInteger only.
    { "mm-death-decline-autosave",
      "MM's death-decline exit commits a whole-file autosave iff Autosave is on, nothing otherwise (ADR 0009 4b)",
      Test_MMDeathDeclineAutosave },
    // Hook dispatch reaches the MM-owned registry the COND_* macros register
    // into. Registers through the production macros and drives each dispatcher
    // through the name MM's call sites spell, so both a deleted bridge and a
    // dropped rebind #define fail here. Pure (no display, no ROM).
    { "mm-hook-dispatch", "ShouldActorInit/OnActorInit/OnActorDraw/OnOpenText dispatch reaches S2H::GameHooks (#511)",
      Test_MMHookDispatch },
    // The sibling of the row above, one layer earlier: a hook is only as armed
    // as the registrar that (un)registers it, and MM's registrar map had no
    // CVar-change driver at all — the unified menu re-armed OoT and left MM
    // latched at its first-boot value. Pure (no display, no ROM).
    { "mm-shipinit-driver",
      "A unified-menu CVar change re-arms MM's ShipInit registrars, including RegisterAutosave (#539, #614)",
      Test_MMShipInitDriver },
    // filePlaytime epoch injection: AdvancePlaytime accrued now-lastTimeLog with
    // lastTimeLog unseeded (0), writing a full Unix epoch into the persisted
    // playtime. Pure (no display), so it runs in the display-free suite.
    { "mm-playtime-seed", "AdvancePlaytime seeds an unset lastTimeLog instead of injecting an epoch (#513)",
      Test_MMPlaytimeSeed },
    { "mm-trackers-gui", "MM tracker windows register de-collided on the shared Gui + gate on the active game (#392)",
      Test_MMTrackersGui },
    { "mm-dev-viewers-gate",
      "MM Event Log window registration, GAME_MM gate, OnFlagUnset/OnSceneFlagUnset hooks, and Dev Tools row (#1238)",
      Test_MMDevViewersGate },
    // #797: OoT's eight save/play-state windows (and the Port Menu's embeds of
    // them) run only while OoT is the running game; source scan + ROM-free
    // tripwire. Pure (no display, no ROM). #798 extends it to OoT's console
    // commands and the Giant's Knife toggle (memcmp canary over gSaveContext).
    { "oot-windows-gate",
      "OoT save/play-state windows, menu embeds, console commands and the Giant's Knife toggle gate on the active game "
      "(#797, #798)",
      Test_OoTWindowsGate },
    // Backport M2 (2Ship #1753): the mod menu's Enabled Mods child is ended whatever
    // BeginChild returned. Source scan; display-free, ROM-free.
    { "mod-menu-child-scope", "Mod menu Enabled Mods child ends outside its BeginChild branch (2Ship #1753)",
      Test_ModMenuChildScope },
    // #1848 (slice of #1752): Mod Menu group selection and drop reorder (SoH 5a322418f; Shift range, including the
    // std::min / std::max lines of 490e13616). Display-free (creates/destroys its own ImGui context) and ROM-free.
    { "oot-mod-menu-group-select",
      "Mod menu Enabled Mods click, Ctrl-click, Shift range (including the std::min / std::max lines of 490e13616) "
      "and group drop reorder (SoH 5a322418f)",
      Test_OoTModMenuGroupSelect },
    // #935: libultraship's own `set` command fails on a value it cannot parse instead of ending the process.
    // Display-free, ROM-free.
    { "console-set-parse-guard",
      "Console `set` with an unparsable value fails the command, the process survives (#935)",
      Test_ConsoleSetParseGuard },
    // Pre-freeze discipline (#638 / #626): both freeze drivers must fold the
    // live scene flags (and, on MM, a dead health bar) into gSaveContext before
    // capturing it. Each row publishes a calloc'd PlayState as the game's live
    // pointer, drives the REAL Combo_CheckEntranceSwitch and
    // Combo_FreezeActiveGameForHotSwap, and reads the frozen blob back. Pure
    // (no display, no ROM). Both re-register the default entrance links on the
    // way out, so they are order-free with respect to everything but the
    // archive-hotswap-logic row, which must stay last.
    { "mm-scene-flag-freeze",
      "MM's live scene flags + a dead health bar are folded into the blob on both freeze drivers (#638, #626)",
      Test_MMSceneFlagFreeze },
    { "oot-scene-flag-freeze", "OoT's live scene flags are folded into the blob on both freeze drivers (#638)",
      Test_OoTSceneFlagFreeze },
    // Registrar coverage: BenPort.cpp's exclusion elided InitOTR's whole
    // registration list, so the re-homed registrars in MM_Rando_Init must be
    // shown to POPULATE their registries, not merely to link. Runs the real
    // MM_Rando_Init, which is irreversible in-process (the once-guard cannot
    // be cleared) — it used to be skipped by `--test all` for exactly that
    // reason, until it conflicted with mm-startup-restore's byte-exact tail
    // assertion. #617 fixed that assertion (see TestRunner_Run's "all"
    // dispatch for the retirement), so this entry now also runs there,
    // ahead of the resume-contract rows below, matching real boot order.
    { "mm-registrar-coverage", "MM_Rando_Init populates the registries BenPort's exclusion emptied (#516)",
      Test_MMRegistrarCoverage },
    // The same elided-registrar class, one archive over (#678): the two Songs
    // TUs carrying RO_CLOCK_SHUFFLE's half-day ownership checks were dropped by
    // plain-archive 2ship_enh and are now carved into the WHOLE_ARCHIVE'd
    // 2ship_enh_clockshuffle. Asserts both are in the link and that their
    // registrars run when the CVar is driven. Pure (no display, no ROM);
    // restores both CVars and drains both registries on the way out, so it has
    // no ordering constraints.
    { "mm-clock-shuffle-songs", "RO_CLOCK_SHUFFLE's Songs handlers survive the link and their registrars run (#678)",
      Test_MMClockShuffleSongs },
    // Shuffle Time's Final Hours (#1229): no unowned half-day is handed out,
    // and the moon falls at the end of the last owned one. Restores everything
    // it touches, so it has no ordering constraints.
    { "mm-clock-shuffle-final-hours",
      "Shuffle Time hands out no unowned Final Hours; the moon falls at the last owned half-day (#1229)",
      Test_MMClockShuffleFinalHours },
    // Shuffle Time's first MM arrival (#1415): a half-day found in Hyrule is
    // owned when the arrival picks the cycle's start. It drives MM_Rando_InitCore,
    // so it MUST stay after mm-registrar-coverage (that row needs the registries
    // empty before its own MM_Rando_Init); it restores everything else it touches.
    { "mm-clock-shuffle-first-arrival",
      "A half-day found in Hyrule is owned when MM's first arrival picks the cycle's start (#1415)",
      Test_MMClockShuffleFirstArrival },
    // The same elided-registrar class again (#1071): the nine song-teacher
    // hooks, carved into the WHOLE_ARCHIVE'd 2ship_enh_registrars. Restores
    // everything it touches, so it has no ordering constraints.
    { "mm-song-teacher-hooks", "The nine SkipLearning song-teacher hooks are linked and arm under rando (#1071)",
      Test_MMSongTeacherHooks },
    // #1426: MM runtime parity with OoTMM. Restores everything it touches.
    { "mm-runtime-parity",
      "Skip Boss Introductions arms on an untouched key in a rando file, and Lenient Goron Spikes keeps the charge "
      "through a landing, charges at a lower speed and keeps spikes out at any speed, on by default under rando "
      "(#1426)",
      Test_MMRuntimeParity },
    // #1754, #1755: eight 2Ship fixes. After mm-registrar-coverage (it registers hooks while it
    // runs); restores everything it touches.
    { "mm-upstream-fixes-1754",
      "Pause Owl Warp asks for the Ocarina and its buttons, and seven more 2Ship fixes hold (#1754, #1755)",
      Test_MMUpstreamFixes1754 },
    // #1883 (tracker #1754): Better Owl Warp Menu (after mm-registrar-coverage; restores CVars, MM_gPlayState, hooks).
    { "mm-better-owl-warp-menu",
      "Better Owl Warp Menu follows stick direction and mirrors cleanly (2Ship upstream PR 1572)",
      Test_MMBetterOwlWarpMenu },
    // #1919 (tracker #1917): MM No Random Drops stray fairy exception (after mm-registrar-coverage; restores CVars,
    // MM_gPlayState and hooks).
    { "mm-no-random-drops-stray-fairy",
      "No Random Drops allows stray fairies while keeping other drops and bit-0x10000 drops blocked (2Ship upstream "
      "PR 2049)",
      Test_MMNoRandomDropsStrayFairy },
    // #1754: Song of Soaring and Bank Reward hint options. After mm-registrar-coverage (it
    // registers hooks while it runs); restores everything it touches.
    { "mm-hint-options-1754",
      "Song of Soaring and Bank Reward hint options: descriptors, HintSources resolver, and OnOpenText hooks (#1754)",
      Test_MMHintOptions1754 },
    // #1754 / #1853: Transformation Mask Hints option. After mm-registrar-coverage (it registers
    // hooks while it runs); restores everything it touches.
    { "mm-transformation-mask-hints",
      "Transformation Mask Hints option: descriptor, HintSources resolver, and EnTalk 0x1C18 hook (#1754, #1853)",
      Test_MMTransformationMaskHints },
    // #1587 stage A: after mm-registrar-coverage (the hooks row registers hooks while it
    // runs); both restore everything they touch.
    { "mm-shared-song-pool-skip",
      "Under the frozen Shared Sun's Song or Shared Saria's Song MM's GeneratePools pools no copy of its own; "
      "unshared, 2Ship's copy stays (#1587)",
      Test_MMSharedSongPoolSkip },
    { "mm-shared-saria-hooks",
      "A shared Saria's Song plays 2Ship's fanfare fix in MM with no prompt, no redirect, no hint text and no "
      "removal; unshared, 2Ship's prompt still loads (#1587)",
      Test_MMSharedSariaHooks },
    // #1755: Majora's Mask cutscene skips. Restores everything it touches.
    { "mm-cutscene-skips",
      "MM cutscene skips: OnePoint bell/owl/bean-subtype, Sakon's Hideout (Ikana 14/34, Secom 21), and Couple's Mask "
      "(#1755)",
      Test_MMCutsceneSkips },
    // The MM rando minigame reward hooks (#1216). Restores everything it touches.
    { "mm-gallery-rupee-stand-in",
      "A minigame rupee standing in for an open MM check is not given on top of it (#1216)",
      Test_MMGalleryRupeeStandIn },
    { "mm-doggy-race-reward", "The Doggy Racetrack reward follows the vanilla selector, once per cycle (#1219)",
      Test_MMDoggyRaceReward },
    { "mm-minigame-repeat-guards", "The Deku Playground, lab fish and Song of Storms checks arm once per cycle (#1220)",
      Test_MMMinigameRepeatGuards },
    // #1203: the monkey's destroy-time Sonata is a vanilla-only give. Restores
    // what it touches, so it has no ordering constraints.
    { "mm-monkey-destroy-sonata", "Unloading the tied-up monkey teaches no Sonata in a rando save (#1203)",
      Test_MMMonkeyDestroySonata },
    // #1203 guard (Woodfall forensics): the platform's Sonata trigger box.
    // Restores what it touches.
    { "mm-woodfall-sonata-trigger", "Deku Link's Sonata raises Woodfall Temple inside the platform box only (#1203)",
      Test_MMWoodfallSonataTrigger },
    // Tree shuffle (#1121). After mm-registrar-coverage: mm-tree-shuffle runs the
    // irreversible MM_Rando_Init to fill the region graph. Both restore what
    // they write.
    { "mm-tree-shuffle", "Shuffle Tree Drops is an MM option, a page row, 53 checks and a pool switch (#1121)",
      Test_MMTreeShuffle },
    { "mm-tree-shuffle-hooks", "The MM tree behaviour arms from OnFileLoad and suppresses a tree check's drop (#1121)",
      Test_MMTreeShuffleHooks },
    // Wonder item shuffle (#1406). After mm-registrar-coverage for the same
    // reason as the tree rows (mm-wonder-items runs MM_Rando_Init). Both
    // restore what they write.
    { "mm-wonder-items",
      "Shuffle Wonder Items is an MM option, a page row, 116 checks, id runs and a pool switch (#1406)",
      Test_MMWonderItems },
    { "mm-wonder-items-hooks",
      "The MM wonder item behaviour arms from OnFileLoad and suppresses a Hit Tag's drop (#1406)",
      Test_MMWonderItemsHooks },
    // Beehive shuffle and the extra / Keaton grass rows (#1410). After
    // mm-registrar-coverage for the same reason as the tree rows (the table
    // rows run MM_Rando_Init). All three restore what they write.
    { "mm-hive-shuffle", "Shuffle Hive Drops is an MM option, a page row, 19 checks and a pool switch (#1410)",
      Test_MMHiveShuffle },
    { "mm-extra-grass-shuffle",
      "MM's 171 new grass checks sit behind Shuffle Grass Drops; ring rewards follow Wonder Items (#1410)",
      Test_MMExtraGrassShuffle },
    { "mm-hive-grass-shuffle-hooks",
      "The MM hive and Keaton grass behaviours arm from OnFileLoad and find their checks (#1410)",
      Test_MMHiveGrassShuffleHooks },
    // Butterfly shuffle (#1407). After mm-registrar-coverage for the same reason
    // as the tree rows (the first runs MM_Rando_Init). Both restore what they write.
    { "mm-butterfly-shuffle",
      "Shuffle Butterflies is an MM option, a page row, 25 checks with hint areas and a pool switch (#1407)",
      Test_MMButterflyShuffle },
    { "mm-butterfly-shuffle-hooks",
      "The MM butterfly behaviour arms from OnFileLoad and gives a butterfly group its checks only when on (#1407)",
      Test_MMButterflyShuffleHooks },
    // The MM price modes (#1427). After mm-registrar-coverage for the same
    // reason as the tree rows (the pool row runs MM_Rando_Init). Both restore
    // what they write.
    { "mm-shop-prices", "MM Shop Prices and Tingle Prices are OoTMM's four modes; logic asks for the wallet (#1427)",
      Test_MMShopPrices },
    { "mm-shop-prices-pool",
      "MM's price pass draws in a fixed order from the seeded stream, Vanilla by default (#1427)",
      Test_MMShopPricesPool },
    // The Tingle maps (#1499). After mm-registrar-coverage for the same reason as
    // the tree rows (the pool row runs MM_Rando_Init). Both restore what they write.
    { "mm-tingle-map-pool", "MM's pool holds one copy of each Tingle map, none of a starting map (#1499)",
      Test_MMTingleMapPool },
    { "mm-tingle-map-display", "A shop slot holding an owned Tingle map is named and sold as junk, once (#1499)",
      Test_MMTingleMapDisplay },
    // Backport M8. After mm-registrar-coverage for the same reason as the Tingle
    // rows (it runs MM_Rando_Init); restores what it writes.
    { "mm-ocarina-dive",
      "MM's ocarina dive: two grace frames while hovering, no faster song while falling (2Ship #1842)",
      Test_MMOcarinaDive },
    // #1843. After mm-registrar-coverage for the same reason as mm-ocarina-dive
    // (it runs MM_Rando_Init); restores the stand-in's fields.
    { "mm-fierce-deity-sheaths",
      "MM's Fierce Deity sheaths hook is registered once and leaves unmodded sheathDLists unchanged (#1843)",
      Test_MMFierceDeitySheaths },
    // The two MM resume-contract tests below mutate process-global state
    // (mm-resume-arena re-inits the MM system arena + heaps; mm-startup-restore
    // scribbles and re-zeroes the unified gSaveContext). Both clean up after
    // themselves, but a future test that depends on live MM arena contents or
    // a pre-populated gSaveContext must run BEFORE them.
    { "mm-resume-arena", "MM resume re-arms an exhausted system arena for the cold boot chain", Test_MMResumeArena },
    { "mm-startup-restore", "MM startup-entrance consumption restores the frozen save post-wipe",
      Test_MMStartupRestore },
    // Must stay AFTER mm-startup-restore for the same reason mm-startup-restore
    // stays after mm-resume-arena: it scribbles and re-zeroes the unified
    // gSaveContext, and it latches MM as a cross-game half (src/common/
    // entrance.cpp) before clearing it again on the way out.
    { "mm-combo-first-cycle", "MM's cross-game arrival is the intro event; the first-cycle gates know it (#654)",
      Test_MMComboFirstCycle },
    // soh_port registrar elision (#640): the Anchor page's and the resolution
    // editor's RegisterMenuInitFunc registrars must have RUN, observed by the
    // exact size of the MenuInit registries they populate. Pure (no display,
    // no ROM, no Ship::Context).
    { "oot-menu-registrars", "soh_port's RegisterMenuInitFunc registrars survive the link (#640)",
      Test_OoTMenuRegistrars },
    // Anchor / DummyPlayer / GameInteractor fixes (#1751, #1750): pure (no
    // display, no ROM, no Ship::Context, no connection).
    { "oot-netplay-fixes", "PlayerUpdate defaults, DummyPlayer unk_862 clamp & null PlayState (#1751, #1750)",
      Test_OoTNetplayFixes },
    // Crowd Control game-thread execution, AddOrTakeAmmo clamp & Giant's Knife
    // Return_Item (#1929, slice of #1917; upstream PR 6650 / 7493 / 7550):
    // display-free, ROM-free, connection-free.
    { "oot-netplay-fixes-1917", "Crowd Control game-thread queue, ammo floor & Giant's Knife Return_Item (#1929)",
      Test_OoTNetplayFixes1917 },
    // #618 (#516 Phase 3): the ExtensionCache rescan MM's two remaining InitOTR
    // entries depend on. Placed near the END on purpose — it MOUNTS an extra MM
    // archive into the shared ArchiveManager, and resolution is last-added-wins,
    // so rows that read soh.o2r paths through the ResourceManager (zip-contention
    // in particular) must have run already. SKIPs when 2ship.o2r is unstaged.
    { "mm-extension-rescan", "A rescan after MM's archives mount adds MM extension entries, keeps OoT's (#618)",
      Test_MMExtensionRescan },
    // #670: MM's mods/mm mount, the shared mods/ tree partition, and an MM mod
    // override that survives a switch without shadowing an OoT path. Placed here,
    // next to mm-extension-rescan, for the same reason: it MOUNTS extra archives
    // (two stand-in mods plus whatever Combo_EnsureGameArchivesLoaded re-adds) into
    // the shared ArchiveManager, so every row that reads soh.o2r paths through the
    // ResourceManager must have run first. It restores the manager's archive list
    // from a snapshot on the way out, so nothing after it inherits the re-order.
    { "mm-mods-mount",
      "MM mounts mods/mm; the shared mods tree is partitioned and the override survives a switch "
      "(#670)",
      Test_MMModsMount },
    // #670, the archive-free half: the shared mods/ tree partition and the shared
    // archive-extension rule as pure path logic. Needs nothing staged and no
    // bring-up, so it runs (and can fail) in the archive-less netplay-relay job
    // where mm-mods-mount SKIPs.
    { "mm-mods-partition",
      "Each game's claim on the shared mods/ tree is pinned independently, disjoint everywhere and total under the "
      "root; plus the roots-shared gate and the shared archive-extension rule (#670)",
      Test_MMModsPartition },
    // The tier-4 combo settings' menu rows (#655). Builds a SohMenu headless, so
    // it needs the display-free shared bring-up above but no window; it writes
    // the five gCombo.Rando.* keys and freezes gComboCtx, and restores both.
    { "combo-settings-rows", "The six tier-4 combo settings are marked, model-backed SohMenu rows (#655, #668)",
      Test_ComboSettingsRows },
    // The entrance -> region cache's registration boundary (#659). Its probe leg
    // wants a process where MM_Rando_Init has not run; in THIS array
    // mm-registrar-coverage has already run it, so the probe reports itself as
    // not run and the row's own CTest process carries that claim. The boundary
    // lock needs no freshness. Snapshots and restores Rando::Logic::Regions.
    { "mm-entrance-region-cache",
      "No lookup runs against a half-registered region graph, and a partial build cannot freeze the cache (#659)",
      Test_MMEntranceRegionCache },
    // #497 steps 3, 5 and 6 and step 2's second half. The first two build a
    // SohMenu headless like the row above, so they need the display-free shared
    // bring-up and no window. menu-capability-gating un-registers MM's foreign
    // item pool to drive a real capability ABSENT and re-registers it before
    // returning; it also installs and withdraws two synthetic capability keys.
    // setmenu-count is a pure source scan (RSBS_SOURCE_DIR) and touches nothing.
    { "menu-capability-gating", "SohMenu rows gate on capabilities and render ADR 0004 §6's four states (#497)",
      Test_MenuCapabilityGating },
    { "menu-combo-section",
      "No Combo header: its former rows sit on their SoH hosts and a persisted Combo selection is carried "
      "(#497, #1133)",
      Test_MenuComboSection },
    { "setmenu-count", "Exactly one menu shell reaches Ship::Gui::SetMenu (#497, ADR 0004 §3)", Test_SetMenuCount },
    // #1733: ROM-free, display-free menu robustness checks (ExcludedLocations
    // round-trip, MQ location visibility, Audio API backend filtering, slider
    // label suffix stripping, checkbox label wrapping past a hidden ID suffix).
    { "oot-menu-robustness",
      "Locations menu ExcludedLocations round-trip and MQ visibility, Audio API backend filtering, slider label "
      "suffix stripping, and checkbox labels wrapped without their hidden ID suffix (#1733)",
      Test_OoTMenuRobustness },
    { "presets-skip-non-json", "A non-JSON file in presets/ is skipped with one log line, not thrown (#1210)",
      Test_PresetsSkipNonJson },
    { "oot-preset-migrations",
      "Preset/drop ConfigVersion migrations, shipped preset stamps, and custom-preset delete seam (#1842)",
      Test_OoTPresetMigrations },
    { "write-file-safely-writers",
      "WriteFileSafely, Presets, Plandomizer and Time Splits write via temp+rename, keep target on failure (#1467)",
      Test_WriteFileSafelyWriters },
    { "rando-presets-follow-defaults",
      "The shipped Standard and Beginner presets pin no option whose default the D wave moved to OoTMM's, and "
      "reset the paired profile (operator ruling 2026-11-05)",
      Test_RandoPresetsFollowDefaults },
    // #658: MM_GOAL's "Majora defeated" conjunct. Display-free and ROM-free,
    // but it MUST stay after mm-registrar-coverage in this table: it drives
    // MM_Rando_InitCore, and that row's non-vacuity requires the registries to
    // be empty before its own MM_Rando_Init call. It restores gSaveContext
    // byte-for-byte, so it is otherwise order-free.
    { "mm-majora-goal",
      "MM_GOAL's \"Majora defeated\" predicate answers from the save and stays out of the fill "
      "(#658, ADR 0010 D1)",
      Test_MMMajoraGoal },
    // MM's per-trick vocabulary (#578 part 1). Two rows because they see
    // different things: the table lock is graph-free (it proves finding (a) on
    // Rando::Logic::CanKillEnemy, a plain inline function), while finding (b)'s
    // edge is a std::function inside the ShipInit-populated region graph and so
    // needs MM's boot. Both sit after mm-majora-goal, which has its own
    // ordering requirement relative to mm-registrar-coverage.
    { "mm-trick-table",
      "MM's trick table is total, mirrored and honest; the Powder Keg gate and the trick digest term are real (#578)",
      Test_MMTrickTable },
    { "mm-locations",
      "MM Locations lists MM's checks and writes gRando.ExcludedChecks only through gated writers the digest "
      "follows (#1101)",
      Test_MMLocations },
    { "mm-trick-gbt-gate", "The Great Bay Temple boss-key edge is gated on MMRT_GBT_BOSS_KEY_ICE (#578)",
      Test_MMTrickGbtGate },
    // Keep archive-hotswap-logic LAST: it re-inits the entrance table, so it
    // must not run before any test that relies on the default links.
    { "archive-hotswap-logic", "Headless multi-switch archive/state regression (#263)", Test_ArchiveHotswapLogic },
    // #661: the Happy Mask Shop interior pair is the OoT<->MM crossing, so it
    // must never be a candidate in OoT's own entrance shuffle. The pool probe is
    // display-free and runs here; the generated-seed row needs a display like
    // rando-gen, so `--test all` skips it (below). Both appended after
    // archive-hotswap-logic to honour its "keep LAST" comment for the rows that
    // depend on the default entrance links: neither of these touches the combo
    // entrance table (the pool probe reads the rando region graph; the generation
    // row runs in its own process under the rando label).
    { "oot-entrance-pin", "The Happy Mask Shop pair never enters OoT's entrance-shuffle pools (#661)",
      Test_OoTEntrancePin },
    // #1749: display-free and ROM-free; reads the hint text table and the rando region graph, generates nothing.
    { "oot-rando-refactor-pins",
      "Text lives in custom-message, Getuint32_t is gone and the Spirit return is exempted by region key (#1749)",
      Test_OoTRandoRefactorPins },
    // SoH #6474 + #7383: display-free and ROM-free; calls two pure functions and touches no state.
    { "oot-save-editor-name-input",
      "The Save Editor's player-name text box stores and shows the name in the game's encoding (SoH #6474, "
      "#7383)",
      Test_OoTSaveEditorNameInput },
    // #1848 (slice of #1752): Save Editor player state flag widths and 13 renamed entries (SoH 4c04c7615).
    // Display-free and ROM-free.
    { "oot-save-editor-state-names",
      "Save Editor player state flag lists have expected widths and match PLAYER_STATE1_*/PLAYER_STATE2_* names "
      "(SoH 4c04c7615)",
      Test_OoTSaveEditorStateNames },
    // #999: display-free and ROM-free; sets the three price families' own options in
    // a fresh rando Context and touches nothing else.
    { "oot-price-range-minimum",
      "A Range price setting's tracker minimum is min(range 1, range 2) * 5 in either slider order (#999)",
      Test_OoTPriceRangeMinimum },
    // SoH #7383: display-free and ROM-free; calls two pure functions and touches no state.
    { "oot-save-editor-name-encoding",
      "The Save Editor's player-name encoding round-trips the PAL and NTSC tables and keeps a name across a "
      "language change (SoH #7383)",
      Test_OoTSaveEditorNameEncoding },
    // #1420: ROM-free over a heap rando Context and the region graph; puts back every
    // key, option and save field it changes.
    { "oot-tracker-soh-fixes",
      "SoH's tracker fixes in the OoT pane: the tower chest offered under Triforce Hunt, Available Checks start from "
      "the saved entrance and Link's age and time, the credits item pane is live, the fortress grotto and owl rows, "
      "and the pause screen's new entries (#1420)",
      Test_OoTTrackerSohFixes },
    // SoH #6709: ROM-free: Camera_Subj4's three console writes to Link are live code.
    { "oot-camera-subj4-console",
      "Camera_Subj4 (the crawlspace camera) writes Link's world position and shape yaw as console does (SoH #6709)",
      Test_OoTCameraSubj4Console },
    // #1667 (SoH 7006ef740): ROM-free: hidden placements are unhintable and stay out of the playthrough.
    { "oot-hidden-location-not-hintable",
      "A hidden placement (an unshuffled Master Sword, a vanilla song) answers IsHintable() false, and "
      "WritePlaythrough writes a sphere's location only when it is not hidden (SoH #6146)",
      Test_OoTHiddenLocationNotHintable },
    // #948: display-free and ROM-free, and order-free: it restores the current
    // game, the active slot and OoT_gPlayState, and clears the combo identity.
    { "oot-mask-shop-night-door",
      "In a paired world the night Market's Happy Mask Shop door opens as the day door does, so the crossing works "
      "at night; a vanilla file keeps the sign, and the other night shops and the day door are unchanged (#948)",
      Test_OoTMaskShopNightDoor },
    // Backport O16: display-free and ROM-free; restores the three trigger
    // CVars (cleared, never stored), the guards and the current game.
    { "oot-dark-link-fixes",
      "The Dark Link guards (voidout, fall damage, distant clank, floor-type statics, Like-Like grab) arm when the "
      "enemy randomizer, Crowd Control or Sail is on and only then, Link is never refused, and the Gerudo Fighter "
      "labels read Gerudo Thief (SoH #7054, #7272)",
      Test_OoTDarkLinkFixes },
    // Backport #1852: display-free and ROM-free; restores RandomizedEnemies,
    // BetterDebugWarpScreenMQMode, OoT_gPlayState, gGameInfo, ZeldaArena, ActorDB and game.
    { "oot-enemy-rando-cleanup",
      "Enemy rando GameInteractor_Should hooks replace canRandomize, discard Lost Woods Octorok, and rewrite Spirit "
      "Temple pot params without mutating ActorEntry (SoH b35883e1f, upstream PR 6327; ccdd8e63f, upstream PR 6395)",
      Test_OoTEnemyRandoCleanup },
    // Backport #1753: display-free and ROM-free; restores the thirteen option
    // CVars (cleared, never stored, when unset), OoT_gPlayState, the age, the
    // frog pointers, the hooks and the current game.
    { "oot-minigame-hookify",
      "The Bombchu Bowling, frogs' Ocarina game and Shooting Gallery options are GameInteractor hooks: every answer is "
      "vanilla with the options off, and each of the ten moved behaviours holds with its option on (SoH #6968, #6969, "
      "#6972)",
      Test_OoTMinigameHookify },
    // Backport #1925 (slice of #1753): display-free and ROM-free; restores the
    // two option CVars (cleared, never stored, when unset), OoT_gPlayState,
    // quest.id, itemGetInf, the hooks and the current game.
    { "oot-bombchu-bowling-first-prize",
      "Bombchu Bowling's First Prize option starts the prize cycle where it says, never on a randomizer file, and the "
      "randomizer's prize order holds as a VB hook (upstream PR 7070)",
      Test_OoTBombchuBowlingFirstPrize },
    // Backport #1753: display-free and ROM-free; restores the six option CVars
    // (cleared, never stored, when unset), OoT_gPlayState, quest.id, the hooks
    // and the current game.
    { "oot-items-text-hookify",
      "Blue Fire Arrows checks dmgFlags, AdditionalReticles tracks its CVars and Player*, and TextSpeed/BetterOwl "
      "hooks handle text crawl, quicktext, softlock fix, and owl choice (SoH e628cf057, d9ebce9f9, 412b60a02, "
      "b81d47d79); Move in First Person moves Link in first person only with Right Stick Aiming on, capped in water "
      "and sped by the Bunny Hood (SoH 97fb13cbe, 3e0225272, bd8a5825f)",
      Test_OoTItemsTextHookify },
    // Backport #1923: display-free and ROM-free; restores gSettings.AltAssets
    // (cleared, never stored, when unset), gSaveContext.linkAge, the hook and
    // the current game.
    { "oot-adult-mask-dl",
      "Adult mask display lists for mods: VB_DRAW_PLAYER_MASK follows Alt Assets, keeps the vanilla mask without a "
      "mod, and is dispatched from OoT_Player_DrawGameplay (SoH 228f9fece, upstream PR 6642)",
      Test_OoTAdultMaskDl },
    // Backport #1753: display-free and ROM-free; only reads ShipInit's map and the source tree.
    { "oot-enhancement-folders",
      "OoT enhancement hook files sit in upstream's Graphics/Items/QoL/TimeSavers/Minigames folders and register "
      "(upstream PR 6689, upstream PR 6973)",
      Test_OoTEnhancementFolders },
    // Backport #1847 and #1882 (slice of #1751): display-free and ROM-free;
    // restores IvanCoopModeEnabled, OoT_gPlayState, RandomizedEnemies,
    // gMapLoading, gGameInfo, owned ActorDB, the hooks and the current game.
    { "oot-ivan-coop",
      "IvanCoop.cpp registers under '*' and IvanCoopModeEnabled, lazily registers En_Partner in ActorDB on first "
      "spawn, kills Ivan on toggle-off, and patches/clamps ShouldActorUpdate distances (SoH 1c58bcc3e, 65ffd5445, "
      "b09c0733e, upstream PR 6815)",
      Test_OoTIvanCoop },
    // SoH c93b6188c: display-free, ROM-free, no global state.
    { "oot-swim-void-respawn-room",
      "A swim void without Swim respawns in the entrance's room when the entrance is in the current scene, and "
      "keeps the current room otherwise (SoH c93b6188c)",
      Test_OoTSwimVoidRespawnRoom },
    // SoH 8584ced40b: display-free and ROM-free; clears the TwoHandedIdle CVar and re-runs the registrar.
    { "oot-two-handed-idle-anim",
      "With Fix Two-Handed Idle Animations on, Biggoron's Sword and the Deku Stick reach the swing fidget and never "
      "the shield one; with it off the vanilla choice passes through (SoH 8584ced40b)",
      Test_OoTTwoHandedIdleAnim },
    // SoH 16ee01404: display-free, ROM-free, no global state.
    { "oot-item-unequip-bow",
      "Re-pressing a button over the bow unequips the fire, ice or light arrow bow on it, and the existing unequip "
      "pairs are unchanged (SoH 16ee01404)",
      Test_OoTItemUnequipBow },
    // SoH 172b373fb: display-free and ROM-free; restores the fishing CVars (cleared, never stored) and the save fields.
    { "oot-fishing-prize-threshold",
      "Outside the randomizer, Customize Fishing's minimum weight decides the vanilla fishing prize, once per age; "
      "off or in a randomizer file the vanilla result passes through (SoH 172b373fb)",
      Test_OoTFishingPrizeThreshold },
    // SoH 490e13616: display-free, ROM-free, no global state.
    { "oot-save-editor-sword-range",
      "The Save Editor's B-button selector treats Kokiri, Master and Biggoron's swords, the broken Goron's Sword and "
      "the broken Giant's Knife as swords and nothing else (SoH 490e13616, #1986)",
      Test_OoTSaveEditorSwordRange },
    // SoH 8b3d91506: display-free and ROM-free; restores every HUD CVar it writes (cleared, never stored).
    { "oot-title-card-cvars",
      "The title cards follow the Cosmetics Editor's HUD.TitleCard position settings, and All margins on skips "
      "hidden elements and the unanchored title cards at their original place (SoH 8b3d91506)",
      Test_OoTTitleCardCvars },
    // SoH 11fd0e0e7: display-free and ROM-free; puts back every cosmetic CVar it writes (cleared if absent).
    { "oot-bow-body-cosmetic",
      "Editing Bow Body keeps the picked colour and derives Bow Tips and Bow Handle from it, not from a cached "
      "default (SoH 11fd0e0e7)",
      Test_OoTBowBodyCosmetic },
    // #1924: display-free and ROM-free; restores AltAssets, EquipmentAlwaysVisible, ScaleAdultEquipmentAsChild,
    // OoT_gPlayState, linkAge, InvisibleLinkActive, and re-runs registrars under "*".
    { "oot-custom-equipment-refactor",
      "OoT custom equipment registrar, milk held-bottle handler, pause/gameplay limb-draw dispatches, "
      "Cosmetics Editor OnAssetAltChange hook, and alt/-only paths counted only while Alternate Assets are on (#1924)",
      Test_OoTCustomEquipmentRefactor },
    // SoH 847e3cd32: display-free, ROM-free; restores the gSaveContext fields it writes.
    { "oot-lake-hylia-minimap",
      "In a randomizer file Lake Hylia's minimap shows the lowered-water map exactly when the raised-water flag is "
      "clear; vanilla files still follow the Water Medallion (SoH 847e3cd32)",
      Test_OoTLakeHyliaMinimap },
    // SoH 7b7b799fa: display-free and ROM-free; restores the quest id and eventChkInf, sets the flag hooks aside.
    { "oot-lake-hylia-water-speed",
      "In a randomizer file the water switch lowers and raises Lake Hylia's water in about 100 frames, not about "
      "690; a vanilla file's rise keeps its pace (SoH 7b7b799fa)",
      Test_OoTLakeHyliaWaterSpeed },
    // SoH a089fa60b: display-free and ROM-free; clears the HoverFishing CVar and re-runs the registrar.
    { "oot-hover-fishing",
      "With Hover Fishing off the fishing cast checks and the stop are vanilla; on, the cast keeps Link's speed "
      "(SoH a089fa60b)",
      Test_OoTHoverFishing },
    // SoH c642e8c4d: display-free and ROM-free; pure fixed-point matrix math, no Context needed.
    { "oot-gu-mtx-ident",
      "guMtxIdent writes a fixed-point identity matrix (not float bit patterns) and guMtxF2L/guMtxL2F round-trip "
      "S15.16 values (SoH c642e8c4d)",
      Test_OoTGuMtxIdent },
    // SoH 5494a81eb: display-free and ROM-free; restores the CVar (cleared, never stored), the hooks and the play
    // state.
    { "oot-market-sneak-scene",
      "With Market Sneak on, only the Market Entrance night guard's text becomes the walk offer; other guards, no play "
      "state or the option off keep the vanilla text (SoH 5494a81eb)",
      Test_OoTMarketSneakScene },
    // SoH 37db03481: display-free and ROM-free; restores both CVars, the hooks and the save fields it writes.
    { "oot-skulltula-token-count",
      "The injected Gold Skulltula count reads \"1 token\" and \"2 tokens\" (French \"symbole\" and \"symboles\"); "
      "the option off keeps the vanilla text (SoH 37db03481)",
      Test_OoTSkulltulaTokenCount },
    // SoH 25eb09180, 3be7eff02, 38e12a33c: display-free and ROM-free; restores both CVars, the hooks and the save
    // fields.
    { "oot-arrow-cycle-magic",
      "Arrow Cycle needs adult Link (or Timeless Equipment) outside minigames and the Shooting Gallery, skips magic "
      "arrows the magic cannot pay for, and keeps the vanilla draw check when short of magic (SoH 25eb09180, "
      "3be7eff02, 38e12a33c)",
      Test_OoTArrowCycleMagic },
    // SoH d097e0f60: display-free and ROM-free source read of the scene banks.
    { "oot-tts-scene-names",
      "The screen reader's scene bank names Ganon's Castle's grounds (100) and interior (13) in English, and the "
      "grounds in French and German (SoH d097e0f60)",
      Test_OoTTtsSceneNames },
    // #1737: display-free and ROM-free; restores the two CVars (cleared, never stored, when they were unset), the
    // hooks, the fake play state and the current game.
    { "oot-camera-targeting-options",
      "Reworked Targeting answers the Z-target switch behaviours only while on: off is vanilla, on with a focus actor "
      "un-targets on a plain Z press, the button combo switches only when a next target exists, and off again is "
      "vanilla (SoH #6322)",
      Test_OoTCameraTargetingOptions },

    // #1741: display-free and ROM-free; restores every controller key it touches
    // (cleared, never stored, when it was unset) and saves nothing to disk.
    { "oot-ocarina-note-mapping-cleanup",
      "Stray D-pad mapping ids saved on the four custom ocarina-note buttons are dropped at start-up, the notes' own "
      "and unparseable ids are kept, and the D-pad's own list and settings record are untouched (#1741)",
      Test_OoTOcarinaNoteMappingCleanup },
    // #1747: display-free and ROM-free; restores CVars, gSaveContext, OoT_gPlayState, gGameInfo, game, and hooks.
    { "oot-minigame-options",
      "OoT minigame options registrars and VB/OnPlayerUpdate dispatch match setting toggles (#1747)",
      Test_OoTMinigameOptions },
    // #1747 (upstream PR 7373): display-free and ROM-free; restores CVar, gSaveContext, OoT_gPlayState, game, hooks.
    { "oot-hazard-timer-min",
      "HazardTimerMin registrar and OnGameFrameUpdate hook clamp timerSeconds in PREVIEW when a save is loaded "
      "(upstream PR 7373)",
      Test_OoTHazardTimerMin },
    // #1930 (#1917): display-free and ROM-free; restores CVars, gSaveContext, OoT_gPlayState, gGameInfo, audio, hooks.
    { "oot-enh-backports-1917",
      "StreamedMusic, Disable2DBackgrounds, Scene_CommandLightSettingsList, DisableFixedCamera shops, and "
      "OneHitGoldSkulltulas registrars and dispatches (#1930)",
      Test_OoTEnhBackports1917 },
    // #1336: display-free and ROM-free: func_80096A74 short-circuits via
    // VB_SHOULD_LOAD_BG_IMAGE when camDataIdx == -1, loads normally when
    // camDataIdx >= 0, and Goron.cpp registers RegisterGoronMessages.
    { "oot-room-bg-cam-guard",
      "func_80096A74 short-circuits via VB_SHOULD_LOAD_BG_IMAGE when camDataIdx == -1, loads normally when "
      "camDataIdx >= 0, and Goron.cpp registers RegisterGoronMessages (#1336)",
      Test_OoTRoomBgCamGuard },
    // SoH #7158: ROM-free: Skip One Point Cutscenes leaves the Big Octo platform's cutscene alone.
    { "oot-big-octo-onepoint-kept",
      "Skip One Point Cutscenes breaks out for BgBdanObjects params 0 before the chime, and the child Ruto skip "
      "guards cameraSetting != 2 without the one-point CVar (SoH #7158)",
      Test_OoTBigOctoOnePointKept },
    // #1591: ROM-free: EnKz_StopMweep restores gameplayCamera and Link cs action
    // behind this->cutsceneCamera != CAM_ID_MAIN instead of re-querying VB_PLAY_MWEEP_CS.
    { "oot-mweep-stop-restores-camera",
      "EnKz_StopMweep restores gameplayCamera and Link cs action behind this->cutsceneCamera != CAM_ID_MAIN "
      "instead of re-querying VB_PLAY_MWEEP_CS (#1591)",
      Test_OoTMweepStopRestoresCamera },
    // #1588: display-free and ROM-free; restores gSaveContext, active game, CVars, Rando::Context, and hooks.
    { "oot-vanilla-magic-boundary", "OoT magic and Barinade VB boundary (#1588)", Test_OoTVanillaMagicBoundary },
    // #1747: display-free and ROM-free; restores the six option CVars (cleared,
    // never stored), the five registrars, OoT_gPlayState, gGameInfo and the
    // current game.
    { "oot-qol-options-1747",
      "Goron Pot spin, heat haze, Saria's gesture, dropping throw-only actors, roll chaining and roll steering follow "
      "their options and are vanilla with them off (SoH #6138, #6663, #6569, #7023, #6604)",
      Test_OoTQolOptions1747 },
    // #1917 (SoH 1a8528752, upstream PR 7261): display-free and ROM-free; restores PauseWarp (cleared, never stored,
    // when unset), registrar state, gSaveContext, OoT_gPlayState, gGameInfo and the current game.
    { "oot-pause-warp-1917",
      "Pause Warp ignores L/Z arrows, builds cannot-play text off Soaring ids, waits for grounded item-button read, "
      "and drops retry on scene init (SoH 1a8528752, upstream PR 7261)",
      Test_OoTPauseWarp1917 },
    // #1921 (upstream PR 6136, upstream PR 7108): display-free and ROM-free; restores gEnhancements.RemoteBombchu
    // (cleared, never stored, when unset), registrar state, the control state, OoT_gPlayState, gGameInfo and the
    // current game.
    { "oot-remote-bombchu",
      "Remote Bombchu registration, ACTOR_EN_BOM_CHU hook key gating, unconditional OnPlayDestroy, StartControl and "
      "its SUBCAM_NONE guard, the departure reset and the option-off path (upstream PR 6136, upstream PR 7108)",
      Test_OoTRemoteBombchu },
    // #1909 (upstream PR 6305): display-free and ROM-free; restores DisableKokiriDrawDistance (cleared, never stored,
    // when unset), registrar state, OoT_gPlayState, gDbgCamEnabled and the current game.
    { "oot-kokiri-fade",
      "Kokiri and Mido fade follow Disable Kokiri Fade and the Kokiri table radius with it off "
      "(Saria in-game only; upstream PR 6305)",
      Test_OoTKokiriFade },
    // #1747 (SoH ad7d0a66d, upstream PR 7235): display-free, ROM-free, no global state.
    { "oot-cutscene-time",
      "CutsceneTime_SimulateScript simulates day/night speed, fadeInFrames, textbox pauses, CS_CMD_SETTIME, "
      "CS_MISC_FREEZE_TIME and null scripts (SoH ad7d0a66d, upstream PR 7235)",
      Test_OoTCutsceneTime },
    // #1755: seven small MM options (display-free and ROM-free; restores gSaveContext, CVars, play state, hooks).
    { "mm-small-options-1755",
      "MM seven small enhancement options (2Ship #1558/#1594/#1905/#1938/#1944/#1947, upstream PR 1933 and 1600)",
      Test_MMSmallOptions1755 },
    // #1927 (tracker #1755): MM Curiosity Shop Refills + Ammo Buyback Seahorse (display-free, ROM-free).
    { "mm-curiosity-shop-refills-1755",
      "MM Curiosity Shop Refills and Ammo Buyback Seahorse sale (2Ship upstream PR 1465/1518/1523/1752)",
      Test_MMCuriosityShopRefills1755 },
    // #1884 (tracker #1755): Treasure Chest Shop maze enhancement (display-free, ROM-free; restores state).
    { "mm-treasure-chest-shop-maze-1755",
      "MM Treasure Chest Shop maze: Off, Full Height and Tiered (2Ship upstream PR 1830)",
      Test_MMTreasureChestShopMaze1755 },
    // #1926 (tracker #1755): Boss Health Multiplier and Goron Spikes Require Shield (display-free, ROM-free).
    { "mm-difficulty-options-1755",
      "MM Boss Health Multiplier and Goron Spikes Require Shield (2Ship upstream PR 1735, upstream PR 1818)",
      Test_MMDifficultyOptions1755 },
    // #682's two halves. Both display-free and ROM-free, and both order-free:
    // menu-mm-enhancement-rows builds its own SohMenu probes and touches only
    // their private registries, and mm-enhancement-toggles leaves every key at 0,
    // every probed S2H::GameHooks registry drained, and the gSaveContext fields
    // its game-over leg writes restored. They are appended after
    // archive-hotswap-logic for the same reason the two rows above are: neither
    // touches the combo entrance table, so the "keep LAST" comment's dependency
    // does not apply to them.
    { "menu-mm-enhancement-rows",
      "The curated MM enhancement page's rows bind their manifest keys and render their liveness class (#682)",
      Test_MenuMmEnhancementRows },
    { "mm-enhancement-toggles",
      "Every curated MM enhancement key reaches a live provider, and the key the menu writes is the one MM re-arms on "
      "(#682)",
      Test_MMEnhancementToggles },
    { "menu-mm-randomizer-pages",
      "MM's randomizer options and tricks are Randomizer pages whose rows equal the descriptor table and keep its "
      "gates (#497)",
      Test_MenuMmRandomizerPages },
    { "rando-entrance-pin", "A generated seed with interior shuffle ON keeps the mask-shop door vanilla (#661)",
      Test_RandoEntrancePin },
    { "oot-playthrough-paring",
      "The pared playthrough beats each generated seed by itself; no item past the win condition stands in for a "
      "pared one (#1736, upstream PR 7275)",
      Test_OoTPlaythroughParing },
    // #800 pass 1, MM side: a real paired creation with both shop shuffles on
    // crosses an OoT item into an MM shop slot.
    { "rando-shop-crossings-mm",
      "A paired creation with both shop shuffles on crosses an OoT item into an MM shop slot (#800)",
      Test_RandoShopCrossingsMM },
    // ab678038a (upstream PR 7441, #1917) and #1949. Needs a generation; skipped
    // by `--test all` below like its siblings.
    { "rando-one-off-obtainability",
      "One-off items are not \"already had\" while their slot holds another item, and the pickup toast names every "
      "item in every language (ab678038a, #1949)",
      Test_RandoOneOffObtainability },
    { "rando-static-hint-order", "Static hints read the pinned text for the pinned seed on every STL (#951)",
      Test_RandoStaticHintOrder },
    { "hash-bytes-unsigned", "SohUtils::Hash and Ship_Hash fold bytes >= 0x80 unsigned (#951)",
      Test_HashBytesUnsigned },
    { "placement-hash-placed-rows",
      "The placement hashes fold only placed rows: unplaced rows never move them (clean break part 2)",
      Test_PlacementHashPlacedRows },
    // #578 part 2: the trick BINDINGS. Appended at the end of the block rather
    // than next to its part-1 siblings above, because those sit before
    // archive-hotswap-logic's "keep LAST" row and this one runs a real generation
    // (it needs a display, so `--test all` skips it and it runs under the rando
    // label in its own process).
    { "mm-trick-bindings",
      "Every trick part 2 bound closes its edge off and opens it on, and none removes reach (#578)",
      Test_MMTrickBindings },
    // #582: the on-screen creation-progress surface's headless half — the two
    // channel legs' independence, the monotone bar across the attempt ladder,
    // the state machine's two terminal edges, and "no painter means no
    // behaviour". Appended at the end of the block; it touches only its own
    // sinks and restores them, so it is order-free.
    { "gen-progress-overlay",
      "Creation progress reaches both channel legs, the bar never rewinds across the ladder, and the overlay's state "
      "machine has two distinct terminal edges (#582)",
      Test_GenProgressOverlay },
    // The 2026-10-28 ruling: the per-attempt budget's floor is 60 s (2500 fill
    // rounds, 5000 per creation). Pure and order-free.
    { "gen-budget-floor", "The paired creation's per-attempt budget is the 60 s floor: 2500 fill rounds, 5000 in total",
      Test_GenBudgetFloor },
    // The font-licensing invariant (license follow-up to #578). Order-free: an
    // asset/source scan under RSBS_SOURCE_DIR plus SOH::ResolveOverlayFontName,
    // a pure function over string literals. It reads no globals and writes none,
    // so the "keep archive-hotswap-logic LAST" dependency does not apply.
    { "font-license",
      "No ungranted font ships, the OFL 1.1 and CC0 texts are in the tree, and a stale gOverlayFont resolves to a "
      "loaded font (#578 follow-up)",
      Test_FontLicense },
    // The combo-logic coordinator (#645). Order-free: each row registers its own
    // stub engines, resets the coordinator's tables before every scenario, and
    // un-registers both engines before returning, so nothing it touches outlives
    // it and it depends on nothing that ran earlier. No ROM, no display.
    { "combo-logic-engine-surface",
      "The engine contract holds: registration validation, the GOAL table, ADR 0002 routing, and both premise "
      "watchdogs (#645)",
      Test_ComboLogicEngineSurface },
    { "combo-logic-fixpoint",
      "One round terminates, is order-independent, exchanges both ways, and proves the pair-level goal that removing "
      "the MM host un-proves (#645)",
      Test_ComboLogicFixpoint },
    { "combo-logic-fill",
      "The single-bag fill is seed-determined, `none` draws from all empties with no round run, and beat-either is "
      "never biased (#645)",
      Test_ComboLogicFill },
    // The OoT ENGINE behind that coordinator (#645, lane K2a). `rando` tier: every
    // fact it asserts is a function of a fill result and of the region graph, so a
    // ROM-free run would make the whole row vacuous rather than red.
    { "oot-logic-export",
      "OoT's real solver satisfies the combo-logic engine contract: the detach resets, identical queries agree across "
      "a residue-producing search, and no placement or save byte moves (#645)",
      Test_OoTLogicExport },
    // MM's REAL engine behind that surface (#645 increment 3). Needs MM's boot for
    // the same reason mm-trick-gbt-gate does — every answer is a std::function
    // inside the ShipInit-populated Rando::Logic::Regions — so `--test all` skips
    // it (below) and it runs as a rando-label CTest.
    //
    // ORDER-FREE, and the claim is now backed rather than asserted: the row
    // restores gSaveContext and the game-events queue depth byte-for-byte, puts
    // Rando::Logic::gCurrentRegionTime back, un-does its own placements, and — the
    // part an earlier draft got wrong — restores Rando::Logic::Regions through
    // SCOPE GUARDS rather than by hand after the assertions. Its graph-surgery legs
    // (5, 12) return early from RunLegs on failure, and a hand-written swap-back
    // never ran on those paths, so one failed assertion used to leave the region
    // graph permanently empty for every later row in a `--test all` process.
    { "mm-combo-logic-engine",
      "MM's ComboLogicEngine answers from the real region graph, brackets the live save byte-exactly, harvests its "
      "own-origin placements, is monotone under assume and agrees with itself (#645, ADR 0010 inc. 3)",
      Test_MMComboLogicEngine },
    { "combo-logic-contract-edges",
      "An engine may offer a whole check pool of hosts, a beginQuery that refuses after detaching still gets its "
      "endQuery (with or without a snapshot), and RunFill takes both tables empty (#701)",
      Test_ComboLogicContractEdges },
    { "combo-logic-forbidden-host",
      "A round's forbidden host is never harvested or exchanged, an empty forbidden set changes no round, and a host "
      "its engine cannot withhold is refused (ABI 6, #575 H4)",
      Test_ComboLogicForbiddenHost },
    { "combo-logic-shared-pair",
      "One shared-pair bag row is credited by both engines, its far half goes through the crossing gate, and the "
      "composer replaces both games' rows with one (ABI 7, #976)",
      Test_ComboLogicSharedPair },
    { "combo-logic-fixed-credit",
      "A shared item fixed on its own game's check credits the other engine once per round when that check is "
      "reached, through the crossing gate, never from a forbidden host, and the credits outlive a reset (#1169 XW15)",
      Test_ComboLogicFixedCredit },
    { "combo-logic-start-credit",
      "A shared family OoT starts with credits MM's engine once per round at seeding, opens nothing while OoT's "
      "crossing is closed, survives a reset, and an OoT-origin credit is refused (#1552)",
      Test_ComboLogicStartCredit },
    { "combo-logic-host-groups",
      "A confined bag row lands only on its own game's hosts in its group, is drawn first, drops alone as surplus, "
      "and a group with more rows than hosts is refused before any attempt (ABI 9, #1502)",
      Test_ComboLogicHostGroups },
    { "combo-logic-song-pool",
      "A combo-wide row lands only on the wide hosts of either game, crosses only where the host accepts foreign "
      "items, an exclusive group keeps every other row off them, and capacity is Hall's condition over both games "
      "(ABI 11, #1542)",
      Test_ComboLogicSongPool },
    { "combo-logic-travel-facts",
      "An MM warp-song fact reaches OoT only with OoT's crossing open, OoT's Soaring fact reaches MM only with both "
      "crossings open, chains converge, a vanished fact is non-monotone and silent engines change nothing (ABI 10, "
      "#1169)",
      Test_ComboLogicTravelFacts },
    // Increment 3's two §6.3 MEASUREMENTS, over both real engines at once (#645,
    // lane K3). Needs a real OoT generation AND MM's rando graph, hence the
    // `rando` tier and the `--test all` skip below. It asserts no timing: only
    // that every round and fill terminates, that the same coordinator seed
    // reproduces while a different one does not, that OoT's world digest comes back
    // equal, and that the unified save buffer comes back byte-identical to the state
    // MM's shipped profile left it in — checked BEFORE the teardown's restoring
    // memcpy, which is the whole content of that assertion.
    { "combo-logic-measure",
      "The linked round's cost and the single-bag fill's convergence, measured over both real solvers; asserts "
      "termination, seed reproducibility and that the measurement returns the live save to the profile-applied state, "
      "never a wall clock (#645)",
      Test_ComboLogicMeasure },
    // The give probe, deliberately a SEPARATE dispatch with no CTest row: it is
    // designed to abort the process on an id whose give dereferences a NULL
    // MM_gPlayState or gRegEditor, and it measures nothing.
    { "combo-logic-give-probe",
      "Diagnostic, NOT a lock: walks MM's giveable vanilla ids through Rando::GiveItem headlessly so a fault names the "
      "id on stderr. No CTest row; RSBS_COMBO_PROBE_FROM resumes past a known fault (#645)",
      Test_ComboLogicGiveProbe },
    // The single-owner item classification table (ADR 0010 O8; #645 lane K5).
    { "shared-item-class",
      "One fill class (progression/junk/renewable/trap) per item of both games, owned by shared_items.c and sourced "
      "from each engine TU: full coverage, traps never progression, sources agree, a second registration is refused, "
      "and crossing is a predicate over the frozen settings (ADR 0010 O8)",
      Test_SharedItemClass },
    // The multiplicity ruling (2026-09-26, combo_logic.h ABI 3). The stub half is
    // ROM-free; the real-engine half needs a generation and is skipped by
    // `--test all` below like its siblings.
    { "combo-logic-bag-model",
      "One assume per COPY (coordinator shape over a counting stub); surplus copies on the rung's host source and "
      "dropped last-first and deterministically, leftover hosts handed to each game's own per-game pass, exact fit, "
      "and surplus never load-bearing (#645)",
      Test_ComboLogicBagModel },
    { "combo-logic-multiplicity",
      "Over both real engines: OoT progressive copies stop at the top tier and OoT counters at their derived maxima "
      "(each wraps or overshoots without the clamp), rounds are order-independent (red half observed), MM counters "
      "stop at their derived maxima, and the own-origin harvest is per host (#645)",
      Test_ComboLogicMultiplicity },
    // ADR 0010 answer O6's grow-check (#645, #500). Needs a generation; skipped
    // by `--test all` below like its siblings.
    { "combo-logic-monotonicity",
      "Over both real engines: the bag (required, surplus and filler copies, traps included) granted one copy at a "
      "time in four orders, tricks off and on - the reached check and region sets never shrink, the orders close "
      "on one set, tricks only add, the coordinator's prefixes never lose a host, and a planted negated edge goes "
      "red at its item's grant (ADR 0010 O6)",
      Test_ComboLogicMonotonicity },
    // ADR 0010 O7 (#645): the cross-game placement store. Redship tier, ROM-free.
    { "crossing-store-roundtrip",
      "The crossing store: capture keeps only the coordinator's crossings, both give-path accessors read them (pinned "
      "first), hydrate rebuilds the coordinator with no engine call and re-captures byte-identical, freeze/restore/arm "
      "leave the block exact, KEEP/DROP invalidation, a refused capture leaves the store empty (ADR 0010 O7)",
      Test_CrossingStoreRoundtrip },
    { "crossing-store-capacity",
      "The crossing store holds exactly its cap per host; one over is refused and never truncated through the API and "
      "a crafted .redsave; bad rows and repeated hosts are refused; the frozen set refuses divergence (ADR 0010 O7)",
      Test_CrossingStoreCapacity },
    { "crossing-store-redsave",
      "The .redsave's Tier-4 is the serialized crossing block; save/load is byte-identical with MM never booted; a "
      "refused load applies nothing; malformed and truncated blocks refuse; a v2 file is refused as an older version "
      "(ADR 0010 O7)",
      Test_CrossingStoreRedsave },
    { "crossing-store-spoiler",
      "combo.crossingStore round-trips write -> load byte-identical, reloads as a no-op, and refuses a different "
      "frozen "
      "set, an unreproduced digest and an absent origin without changing the store (ADR 0010 O7)",
      Test_CrossingStoreSpoiler },
    // #705: loose (unpacked) asset folders. The mount row MOUNTS extra archives into
    // the shared ArchiveManager and restores it from a snapshot on the way out, the
    // mm-mods-mount discipline; placed last so nothing after it could inherit a
    // re-order even if that restore regressed.
    { "loose-mods-discovery",
      "Each game's loose asset folder is found only as the first folder of its own half of the shared mods/ tree "
      "(#705)",
      Test_LooseModsDiscovery },
    { "loose-mods-mount",
      "A loose file under each game's mods partition overrides its base archive and packed mods, is re-applied on "
      "arrival, is registered only to its own game, and is shadowed by the other game's base archives there (#705)",
      Test_LooseModsMount },
    // ADR 0010 answer O10. The first row is display-free and ROM-free; the
    // second drives both games' real give arms and is skipped by `--test all`
    // below like its rando-tier siblings.
    { "combo-triforce-hunt",
      "One shared triforce piece count across both worlds: the frozen record's rule and refusal, the MONOTONIC "
      "discipline pin, k+m in both games through both real shims, the win decision, and the coordinator's "
      "triforce-hunt predicate over stub engines (ADR 0010 O10)",
      Test_ComboTriforceHunt },
    { "rando-triforce-hunt-win",
      "Both games' real piece-give arms: unarmed each ends its own hunt as upstream; paired, only the combo "
      "requirement "
      "ends the combo, in whichever game reaches it (ADR 0010 O10)",
      Test_RandoTriforceHuntWin },
    // #997. Needs a generation; skipped by `--test all` below like its siblings.
    { "rando-combo-hunt-own-mode",
      "Under the combo triforce hunt a paired creation generates OoT's own \"Ganon's Boss Key\" hunt as \"Win\", "
      "so RC_TRIFORCE_COMPLETED never holds Ganon's Boss Key (#997)",
      Test_RandoComboHuntOwnMode },
    // #1389: the [Both Games] Triforce Hunt rows (display-free, ROM-free, the CVar
    // store) and a real paired triforce-hunt world (a generation; skipped by
    // `--test all` below like its siblings).
    { "combo-triforce-rows",
      "[Both Games] Triforce Pieces / Triforce Goal: their keys and clamp, the hunt frozen from them won at the goal "
      "from either game, the load restore of the file's counts, and MM's hunt rows set by them (#1389)",
      Test_ComboTriforceRows },
    { "paired-triforce-bag",
      "A paired Triforce Hunt world is generated: the single bag places exactly the [Both Games] pieces, each game's "
      "half on its own hosts, and proves the goal (#1389)",
      Test_PairedTriforceBag },
    // #973. Needs a generation; skipped by `--test all` below like its siblings.
    { "rando-mask-quest-paired",
      "A paired world generates Mask Quest as Shuffle and the Mask Shop Hint off, all eight OoT masks are in the "
      "world, and each Deku Theater check is reached only once its mask is assumed (#973)",
      Test_RandoMaskQuestPaired },
    // #994: the native check trackers' reachability. Each needs a generation or
    // MM's real region graph; skipped by `--test all` below like their siblings.
    { "tracker-availability-arrival",
      "OoT's Check Tracker on a paired creation save: sphere zero, a slingshot redeemed at an arrival flips its "
      "gated check after the deferred recalculation, and no Mask Shop mask is ever credited (#994, #990, #973)",
      Test_TrackerAvailabilityArrival },
    { "mm-tracker-in-logic-arrival",
      "MM's Check Tracker in-logic set: a hookshot tier applied at an arrival brings the South Clock Town lower chest "
      "into logic, obtained drops it, and the computation writes nothing (#994)",
      Test_MMTrackerInLogicArrival },
    { "mm-enemy-drop-instances",
      "MM enemy drops per instance: with a Kokiri Sword, Mini Baba is in logic, the native tracker's Beneath the Well "
      "copy is not, and the combo pane lists it in every area the native tracker does, each greyed alike (#1498, "
      "#1127)",
      Test_MMEnemyDropInstances },
    { "mm-check-instances-per-id",
      "The per-instance check answer leaves the per-id answer the fill reads unchanged, raw and under the reset-time "
      "guard (#1498)",
      Test_MMCheckInstancesPerId },
    { "tracker-fill-superset",
      "On one paired creation save, each game's tracker shows every check the fill's sphere zero reaches, minus "
      "obtained (#994)",
      Test_TrackerFillSuperset },
    { "tracker-oot-panel-list",
      "On a paired creation save, the combo tracker's OoT panel lists what SoH's Check Tracker lists: its total, a "
      "shuffled chest, not an excluded location or an unshuffled shop slot, and the same list while MM is played "
      "(#1126); the tower chest is a row under Triforce Hunt, generation ignores Link's state, and Available Checks "
      "start from Link's entrance, age and time (#1420)",
      Test_TrackerOoTPanelList },
    // #1168. Each needs its game's real region graph; skipped by `--test all` below.
    { "oot-logic-gates",
      "Song from Malon and the Thieves' Hideout carpenters need the Hylian jabber nut, Talon's chickens the Power "
      "Bracelet, and the carpet merchant both the nut and the price (#1168)",
      Test_OoTLogicGates },
    { "oot-spoiler-json-sections",
      "OoT spoiler JSON parsers take const references, treat missing optional sections as empty without throwing, and "
      "throw when \"seed\" is absent (SoH 29948f27a, #1748)",
      Test_OoTSpoilerJsonSections },
    { "oot-item-tracker-gated-sections",
      "OoT's retired Item Tracker UpdateVectors gates Greg on IS_RANDO, Jabber Nuts on RSK_SHUFFLE_SPEAK, and Fishing "
      "Pole on RSK_SHUFFLE_FISHING_POLE, and hides them when keys are cleared (SoH 18f8770ea, #1748)",
      Test_OoTItemTrackerGatedSections },
    { "oot-tracker-name-entry-1917",
      "LinkDefaultNameCursor starts on END when prefilled (upstream PR 7512) and Greg/Fishing Pole fall back to "
      "mainWindowItems when Misc is in the main window (upstream PR 7574) (#1931)",
      Test_OoTTrackerNameEntry1917 },
    { "mm-logic-gates",
      "Romani Ranch's cows, Epona's Song and the alien drop need the Milk Road boulder broken on Day 1, and the "
      "Circus Leader's Mask needs Romani's Mask (#1168)",
      Test_MMLogicGates },
    // #1453. Swaps the region map; skipped by `--test all` below like its siblings.
    { "mm-time-edges",
      "A night-only MM logic edge carries no day time into its target, in the crawl and the glitchless fill (#1453)",
      Test_MMTimeEdges },
    // #980. Skipped by `--test all` below like its siblings.
    { "oot-masks-mm-logic",
      "Under their frozen rules the Skull Mask opens the Deku Palace, the Gerudo Mask gets past the purple guard, "
      "and the Spooky Mask passes the Gibdos at night only, in MM's real logic (#980)",
      Test_OoTMasksMMLogic },
    // #1703. Skipped by `--test all` below like its siblings.
    { "mm-fortress-evade-gerudo",
      "Pirates' Fortress guard-evasion sites require Bow, Hookshot, Zora, Stone, or frozen Gerudo Mask (#1703)",
      Test_MMFortressEvadeGerudo },
    // #1702 C3. Skipped by `--test all` below like its siblings.
    { "mm-child-wallet-logic",
      "Every MM logic row that spends rupees outside CAN_AFFORD needs Majora's Mask's own Child's Wallet under its "
      "Shuffle Child's Wallet (#1702)",
      Test_MMChildWalletLogic },
    // #1569. Needs InitOTRForMMFirstBoot + MM_Rando_InitCore; skipped by `--test all` like oot-masks-mm-logic.
    { "oot-masks-mm-pool",
      "MM's pool adds RI_MASK_GERUDO/SKULL/SPOOKY only under their frozen OoT-mask rules and keeps one copy under "
      "each shared rule (#1569)",
      Test_OoTMasksMMPool },
    // #1428. Needs a paired creation; skipped by `--test all` below like its siblings.
    { "rando-goal-gate-defaults",
      "OoT's Rainbow Bridge and Ganon's Boss Key ship at OoTMM's defaults (Medallions, all six; Start With) on a "
      "paired creation, Triforce Hunt still decides the key, and a stored world keeps its own gates (#1428)",
      Test_RandoGoalGateDefaults },
    // Operator ruling 2026-11-05. Each needs a paired creation; skipped by `--test
    // all` below like its siblings.
    { "rando-preset-world-standard",
      "A paired world from the shipped Standard preset takes the D wave's OoTMM defaults and is proved under All "
      "Locations (operator ruling 2026-11-05)",
      Test_RandoPresetWorldStandard },
    { "rando-preset-world-beginner",
      "A paired world from the shipped Beginner preset takes the D wave's OoTMM defaults and is proved under All "
      "Locations (operator ruling 2026-11-05)",
      Test_RandoPresetWorldBeginner },
    // The bag composition rule over both real pools (#645 lane K9). Needs a
    // generation; skipped by `--test all` below like its siblings.
    { "combo-logic-bag-composition",
      "Over both real pools: the composed bag holds progression copies only (plentiful copies as surplus, restricted "
      "passes confined, filler and traps counted), surplus follows the profile, and MM's heart rows are REQUIRED and "
      "load-bearing for CHECK_MAX_HP (#731, #733)",
      Test_ComboLogicBagComposition },
    // #726: OoT's own fill under a plentiful pool. Needs a generation; skipped by
    // `--test all` below like its siblings.
    { "oot-plentiful-progressive",
      "OoT's own fill on a plentiful + tycoon profile: after the native full-world harvest no progressive tier is "
      "past its top and the wallet rests at the tycoon tier instead of wrapping to 0 (#726)",
      Test_OoTPlentifulProgressive },
    // The UI snapshot harness: its display-free pixel half, then the window-bound
    // capture itself (skipped by `--test all`; the `ui` CTest label runs it).
    { "ui-snapshot-image",
      "The UI snapshot harness's PNG writer, decoder, content hash, blank-page oracle and composites round-trip "
      "a synthetic image",
      Test_UiSnapshotImage },
    { "ui-snapshot",
      "Render SoH's reference menu pages and every RedShipBlueShip page into PNGs, text logs and a manifest "
      "(structure-only asserts; RSBS_UI_SNAPSHOT_* env)",
      Test_UiSnapshot },
    // ADR 0010 increment 3 (lane K11): the single-bag fill at the creation event
    // over both real engines, and D5's pair-level locks paired with removal.
    // Needs a generation; skipped by `--test all` below like its siblings.
    { "combo-single-bag",
      "The single-bag fill at the creation event over both real engines: the GOAL proven with crossings both ways on "
      "deliverable hosts, D5's removal locks in both directions, the direction gate, and OoT's remainder",
      Test_ComboSingleBag },
    { "shared-lens-bag",
      "With the Shared Lens of Truth on, the single bag holds one lens row both solvers credit, placed once over "
      "both games, and the GOAL is still proven (#1065)",
      Test_SharedLensBag },
    { "shared-songs-bag",
      "With both shared-song rules on, the single bag holds one row per song both solvers credit, each placed once "
      "over both games, and the GOAL is still proven (#1066)",
      Test_SharedSongsBag },
    { "shared-songs-one-copy-off",
      "With the three shared-song rules on and Shuffle Songs Off, each shared song stays on both games' default "
      "checks with two-way fixed credits and second-check junk (#1085, #1561)",
      Test_SharedSongsOneCopyOff },
    { "shared-songs-one-copy-song-locations",
      "With the three shared-song rules on and Shuffle Songs at Song Locations, the paired world holds one copy of "
      "each shared song (#1085)",
      Test_SharedSongsOneCopySongLocations },
    { "shared-songs-one-copy-dungeon-rewards",
      "With the three shared-song rules on and Shuffle Songs at Dungeon Rewards, the paired world holds one copy of "
      "each shared song (#1085)",
      Test_SharedSongsOneCopyDungeonRewards },
    { "shared-songs-one-copy-anywhere",
      "With the three shared-song rules on and Shuffle Songs Anywhere, the paired world holds one copy of each shared "
      "song (#1085)",
      Test_SharedSongsOneCopyAnywhere },
    { "shared-songs-one-copy-mm-vanilla",
      "With MM's own Shuffle Songs key at Vanilla and OoT's at Anywhere, MM's half follows OoT's (Anywhere) and each "
      "shared song is still ONE copy over both games (#1502, #1542)",
      Test_SharedSongsOneCopyMMVanilla },
    // #1169 XW10: one copy of each shared warp song, all fourteen rules on (their
    // keys, offered since XW14), one real paired generation per Shuffle Songs value.
    { "shared-warp-songs-one-copy-off",
      "With every warp-song rule on and Shuffle Songs Off, each shared warp song stays on its own default check (no "
      "bag row, never Link's Pocket, every OoT song vanilla, MM's Song of Soaring on its unshuffled check) and the "
      "other game's logic is credited there (#1169 XW10, XW15)",
      Test_SharedWarpSongsOneCopyOff },
    { "shared-warp-songs-one-copy-song-locations",
      "With every warp-song rule on and Shuffle Songs at Song Locations, each shared warp song is one bag pair row on "
      "a song check of either game (#1169 XW10)",
      Test_SharedWarpSongsOneCopySongLocations },
    { "shared-warp-songs-one-copy-dungeon-rewards",
      "With every warp-song rule on and Shuffle Songs at Dungeon Rewards, each shared warp song is one bag pair row "
      "over both worlds (#1169 XW10)",
      Test_SharedWarpSongsOneCopyDungeonRewards },
    { "shared-warp-songs-one-copy-anywhere",
      "With every warp-song rule on and Shuffle Songs Anywhere, each shared warp song is one bag pair row over both "
      "worlds, never Link's Pocket (#1169 XW10)",
      Test_SharedWarpSongsOneCopyAnywhere },
    // #1587: the Shared Sun's Song and Shared Saria's Song, one copy each (stage A:
    // Song Locations, Dungeon Rewards, Anywhere; stage B: under Off each stays on
    // OoT's default check). Each needs a paired creation; skipped by `--test all`
    // below like its siblings.
    { "shared-sun-saria-one-copy-off",
      "With the Shared Sun's Song and Shared Saria's Song on and Shuffle Songs Off, each stays on OoT's default check "
      "(Royal Family's Tomb, Saria), no copy in MM, one fixed credit OoT -> MM each, delivered (#1587)",
      Test_SharedSunSariaOneCopyOff },
    { "shared-sun-saria-one-copy-song-locations",
      "With the Shared Sun's Song and Shared Saria's Song on and Shuffle Songs at Song Locations, each is one bag "
      "pair row over both worlds and MM's own rows resolve on (#1587)",
      Test_SharedSunSariaOneCopySongLocations },
    { "shared-sun-saria-one-copy-dungeon-rewards",
      "With the Shared Sun's Song and Shared Saria's Song on and Shuffle Songs at Dungeon Rewards, each is one bag "
      "pair row over both worlds and MM's own rows resolve on (#1587)",
      Test_SharedSunSariaOneCopyDungeonRewards },
    { "shared-sun-saria-one-copy-anywhere",
      "With the Shared Sun's Song and Shared Saria's Song on and Shuffle Songs Anywhere, each is one bag pair row over "
      "both worlds, under Balanced and under Plentiful (the #1653 trim), never Link's Pocket (#1587)",
      Test_SharedSunSariaOneCopyAnywhere },
    // #1587 stage D: MM's own, unshared copy (both Shared rules off, MM's own rows on).
    // Each needs a paired creation; skipped by `--test all` below like its siblings.
    { "unshared-mm-song-off",
      "With both Shared rules off and Shuffle Songs Off, MM's own Sun's Song and Saria's Song are pooled once each "
      "with no group, placed once, unpaired, with no fixed credit, and OoT's songs stay home (#1587)",
      Test_UnsharedMMSongOff },
    { "unshared-mm-song-song-locations",
      "With both Shared rules off and Shuffle Songs at Song Locations, MM's own Sun's Song is one pool row with the "
      "song group, placed on a song check of either game, with no Plentiful copy (#1587)",
      Test_UnsharedMMSongSongLocations },
    // #1702 C3: a paired creation; skipped by `--test all` below like its siblings.
    { "mm-child-wallet-world",
      "A paired world with Majora's Mask's own Shuffle Child's Wallet on is beatable, freezes the own-child-wallets "
      "marker, and places MM's Child's Wallet on no MM check that costs rupees (#1702)",
      Test_MMChildWalletWorld },
    // #1702 C5: a paired creation; skipped by `--test all` below like its siblings.
    { "shared-child-wallet-world",
      "Under the Shared Child's Wallet rule a paired world turns both games' Shuffle Child's Wallet on with OoT's "
      "start zeroed, freezes the rule with no split marker, is beatable, and pools no MM Child's Wallet (#1702)",
      Test_SharedChildWalletWorld },
    // #1900: two paired creations; skipped by `--test all` below like its siblings.
    { "mm-start-child-wallet-world",
      "With Majora's Mask's Start With Child's Wallet on a paired world is beatable, MM is born holding its Child's "
      "Wallet with the shuffle-off world's rupees and no pending fill, and the wallet is placed nowhere (#1900)",
      Test_MMStartChildWalletWorld },
    // #1702 C4: a paired creation; skipped by `--test all` below like its siblings.
    { "mm-tycoon-wallet-world",
      "A paired world with Majora's Mask's own Tycoon's Wallet on is beatable and places all three of MM's "
      "Progressive Wallets (#1702)",
      Test_MMTycoonWalletWorld },
    // #1702 C8: two paired creations; skipped by `--test all` below like its siblings.
    { "shared-bombchu-bag-world",
      "With Shared Bombchu on and OoT's Bombchu Bag not None a paired world freezes one Bombchu Bag for the pair, is "
      "beatable, credits every OoT copy to MM's solver, and a started Single bag reaches MM with capacity 50 (#1702)",
      Test_SharedBombchuBagWorld },
    // #1932: a paired creation; skipped by `--test all` below like its siblings.
    { "oot-tycoon-start-wallet-world",
      "A paired world with Ocarina of Time's Tycoon's Wallet and a starting Giant's Wallet keeps every wallet copy and "
      "credits none, because the two games' top wallet tiers differ (#1932)",
      Test_OoTTycoonStartWalletWorld },
    // #1938: a paired creation; skipped by `--test all` below like its siblings.
    { "shared-wallet-tycoon-plentiful-world",
      "Under the Shared Child's Wallet rule with both Tycoon's Wallets and both Plentiful pools a paired world places "
      "8 wallet-tier copies, every one credited (#1938)",
      Test_SharedWalletTycoonPlentifulWorld },
    { "shared-warp-songs-edges",
      "The Song of Soaring (OoT) beside a shared Minuet fits Dungeon Rewards, under Off the songs family is armed for "
      "a lone Soaring (OoT) whatever the shared rules and never for a shared warp song alone, and a started shared "
      "Minuet is no bag row (#1169 XW10, XW15)",
      Test_SharedWarpSongsEdges },
    { "mm-placement-confined-world",
      "A real paired generation with MM's keys, boss keys and fairies at Own Dungeon and its songs at Song Locations: "
      "every confined MM item lands in its group and none crosses into Ocarina of Time (#1502)",
      Test_MMPlacementConfinedWorld },
    { "mm-placement-default-world",
      "A real paired generation under shipped #1548 defaults (Small/Boss/Chest Fairies Own Dungeon, Freestanding "
      "Fairies "
      "Vanilla, Songs Song Locations): 44 locally confined rows stay in-dungeon and all 30 freestanding/CT fairies "
      "stay vanilla",
      Test_MMPlacementDefaultWorld },
    { "mm-placement-anywhere-world",
      "A real paired generation with MM keys, boss keys, chest/freestanding fairies and songs set to Anywhere (#1548): "
      "zero confinement masks, and all 61 fairies plus 13 keys entered MM's pool and are conserved across the pair",
      Test_MMPlacementAnywhereWorld },
    { "shared-arrows-bag",
      "With all three shared-arrow rules on, the single bag holds one row per arrow both solvers credit, each placed "
      "once over both games, and the GOAL is still proven (#968)",
      Test_SharedArrowsBag },
    { "shared-masks-bag",
      "With all five shared-mask rules on, the single bag holds one row per mask both solvers credit, each placed "
      "once over both games, the GOAL is still proven, OoT's logic reads each mask's ownership, and the only Goron "
      "or Zora Mask forced onto an OoT check still proves Snowhead or Great Bay in MM's half (#978)",
      Test_SharedMasksBag },
    { "shared-quantity-policy",
      "Capacity-like shared families are trimmed to the shared maximum: 44 pieces + 6 containers + 1 double defense, "
      "tiers to the pools' own ceiling (unequal ceilings kept whole), removed copies become origin filler, and the "
      "trimmed hearts end the shared bar at exactly 320 with zero dead pickups (lane K13)",
      Test_SharedQuantityPolicy },
    { "mm-abandoned-session-statics",
      "A cross-game departure retires MM's abandoned Play session: overlays with live clients are reset once "
      "(En_Test4's clock latch) after the graph is retired, client-free overlays are not, the statics only Destroy "
      "restored are restored, and no per-actor ObjectExtension entry survives (#666)",
      Test_MMAbandonedSessionStatics },
    { "mm-actor-overlay-entry-guard",
      "MM_Actor_Delete and the per-actor update/draw canary validate actor->overlayEntry against "
      "&gActorOverlayTable[actor->id], guard against float-overwritten pointers (0x456EE46C), recover the canonical "
      "overlay entry, and identify the culprit actor ID (#1308)",
      Test_MMActorOverlayEntryGuard },
    { "mm-mod-set",
      "MM's enabled mod set: enable, disable and reorder round-trip through the persisted lists; unset lists keep the "
      "stem order, new archives arrive enabled on top, a disabled mod stays disabled (#706)",
      Test_MMModSet },
    { "oot-mod-set",
      "OoT's mod menu keys archives by path under mods/: two same-named archives in different folders both mount "
      "and survive a switch, and a list saved by file name migrates to paths keeping its mods and order (#1196)",
      Test_OoTModSet },
    { "combo-gameover-revive",
      "An F10 from either game's game-over screen revives the departing bar to that game's continue value (a spent "
      "fairy's refill mid-revive) before the freeze, and the other game arrives with it, not the one-heart floor "
      "(#664, #626)",
      Test_ComboGameOverRevive },
    { "foreign-textbox-icon",
      "A foreign (OoT) item picked up in MM shows OoT's own icon in the blue get-item textbox: every OoT progression "
      "item answers a well-formed icon with an MM textbox branch, unknown ids fall back to the icon-less textbox, and "
      "the real load, header decode and draw carry it (#607)",
      Test_ForeignTextboxIcon },
    { "custom-message-replace",
      "CustomMessage::Replace returns when the replacement contains the search string, in both overloads and through "
      "AutoFormat(ItemID) (#1187); Capitalize, InsertNames' capital flags and GetAllMessages' format take effect "
      "(#1746)",
      Test_CustomMessageReplace },
    { "oot-item-text",
      "OoT item names with a missing German or French translation read their English name and map back to the same "
      "item; articles sit in their language's slot; colour codes are well-formed; area and trial names read back "
      "through the translation maps (#1746)",
      Test_OoTItemText },
    { "oot-trick-text-1746",
      "OoT trick display names, Hard Ground Jumps description, cross-referenced trick description, and spoiler-log "
      "enabledTricks lookup match SoH c021a0e8a and 692ef416e (#1746)",
      Test_OoTTrickText1746 },
    { "oot-trick-name-tags",
      "OoT tricks are saved by name tag: the stored list's reader and writer take tags and frozen legacy numbers, "
      "every trick round-trips, and Enable All's list reads back whole (SoH 4cae79fd8, #1749)",
      Test_OoTTrickNameTags },
    { "oot-grass-names-1746",
      "OoT Market/Graveyard/LH grass and Market Guard House GS short names, spoiler names, locationNameToEnum lookup, "
      "and ParseExcludedLocationsJson match SoH 7899b6a04 (#1844)",
      Test_OoTGrassNames1746 },
    { "oot-warnings-tail-1746",
      "OoT Progressive Ocarina int32_t count and Fire Arrows clear cast match SoH 490e13616, and debugconsole "
      "set_slot source carries the 0..2 bounds check (#1906)",
      Test_OoTWarningsTail1746 },
    { "mm-custom-message-line-breaks",
      "MM's AddLineBreaks wraps at spaces, makes every fourth wrap a box break, restarts the count at an explicit "
      "one, adds no width for an overflowing space, and loses no letter (#1556)",
      Test_MMCustomMessageLineBreaks },
    { "foreign-model",
      "A foreign item's get-item model is answered by its origin game: every draw row and progression item of both "
      "games classifies to a descriptor of its own display lists, a host-native model or a named no-model, "
      "descriptors round-trip, and the collision table matches both asset trees (#577 M2)",
      Test_ForeignModel },
    { "oot-host-mm-masks-model",
      "MM's registered copies of OoT's Gerudo, Skull and Spooky Masks draw OoT's own mask rows in OoT under the mount "
      "check, while other MM items answer as before (#1452 item 3, #1568)",
      Test_OoTHostMMMasksModel },
    { "foreign-mask-table",
      "Each game wears three of the other's masks: every mask is hosted by the other game, its worn list and icon are "
      "curated in the host's half, its rule bits are the item rules record's, it is wearable only under its frozen "
      "extension rule, every byte sanitizes to a mask the host wears or none, and the toggle, ownership, shared-slot "
      "and list-cycle rules hold (#977)",
      Test_ForeignMaskTable },
    { "foreign-mask-rules",
      "A worn foreign mask never reaches currentMask in either game; OoT wears one mask at a time, as a child (and the "
      "Blast and Stone Masks as an adult while Masks Equippable as Adult holds, #1647), off at a scene load unless "
      "Persistent Masks and at the Master Sword pedestal's next load; MM in human form only, with the shared pause "
      "slots' cycle, equip and icon; neither wears a mask whose extension rule the world did not freeze on (#977)",
      Test_ForeignMaskRules },
    { "foreign-mask-persistence",
      "Both games' worn-mask fields are appended to their saves, cross with the frozen half and survive a .redsave "
      "save and load (#977)",
      Test_ForeignMaskPersistence },
    { "oot-child-trade-cycle",
      "OoT's list-based child trade cycle answers exactly as the contiguous cycle for every slot value and ownership "
      "set, and visits a registered custom ItemID (#977)",
      Test_OoTChildTradeCycle },
    { "blast-mask-oot-rule",
      "The Blast Mask (OoT), Shared Blast Mask and Blast Mask Cooldown are three Cross-Game Rules, off and Default by "
      "default, the shared one only with its extension, restored from the file at load; OoTMM's cooldown table and "
      "one blast per cooldown (#979)",
      Test_BlastMaskOoTRule },
    { "blast-mask-oot-items",
      "The Blast Mask's custom ItemID stays inside OoT's tables and out of SLOT(), is owned and cycled only under the "
      "frozen rule, pairs into one bag row under the shared rule, its age row and the trade slot are freed for an "
      "adult only while allowed (#1647), and OoT's logic credits it as a child's explosive only then (#979)",
      Test_BlastMaskOoTItems },
    { "blast-mask-oot-spawn",
      "Combo_BlastMask_StepOotSpawn anchors the bomb spawn and truncated int16_t explosionCollider sphere center at "
      "Link's world.pos once per cooldown (#1615)",
      Test_BlastMaskOoTSpawn },
    { "blast-mask-oot-shrub-guardhouse",
      "Child Link's Blast Mask cuts adjacent ground shrubs (ACTOR_EN_KUSA) and spawns/centers ACTOR_EN_BOM at Link's "
      "world.pos in the Market guard house without OoT_EnBom_Draw (#1615); adult Link wears, is drawn and blasts "
      "with it only while Masks Equippable as Adult holds, and loses it the frame that stops (#1647); the blast goes "
      "off only on a frame that reaches the item buttons, as OoTMM's wrapper (#1718): in water surface swimming, "
      "sinking after a fall, every dive and the Iron Boots, never surfacing for breath, hit in water or with the "
      "hookshot held or in flight (#1701, #1714), and on land never in a sword swing, jump attack, roll, knockdown, "
      "shock or freeze, the call sitting in OoT_Player_UpdateItems alone",
      Test_BlastMaskOoTShrubGuardHouse },
    { "stone-mask-oot-rule",
      "The Stone Mask (OoT) and Shared Stone Mask are two Cross-Game Rules, off by default, the shared one only with "
      "its extension, restored from the file at load in OoTMM's order; OoTMM's actors lose sight of the wearer (#979)",
      Test_StoneMaskOoTRule },
    { "stone-mask-oot-items",
      "The Stone Mask's custom ItemID stays inside OoT's tables and out of SLOT(), is owned and cycled after the Blast "
      "Mask only under the frozen rule, pairs into one bag row under the shared rule, its age row and the trade slot "
      "are freed for an adult only while allowed (#1647), OoT's logic credits it for a child only then (Masks as "
      "Adult off), and a listed actor's update runs with Link out of sight (#979)",
      Test_StoneMaskOoTItems },
    { "oot-masks-mm-rule",
      "The Gerudo, Skull and Spooky Masks (MM) and their shared variants are six Cross-Game Rules, off by default, "
      "each shared one only with its mask in MM, restored from the file at load in OoTMM's order (#980)",
      Test_OoTMasksMMRule },
    { "oot-masks-mm-items",
      "The three MM ids are appended with every saved id unchanged, owned through the slot state byte only under the "
      "frozen rule, pair into one bag row under the shared rule, are worn from a cell whose own mask is not owned, "
      "and OoTMM's actors read them for exactly their update (#980)",
      Test_OoTMasksMMItems },
    // #1569. Reads C++ static-init OwnedSource before ShipInit/OnSaveLoad; skipped by `--test all` below.
    { "oot-masks-mm-owned-source",
      "MM's static-init registrar sets OwnedSource before ShipInit, MM_Rando_InitCore, or OnSaveLoad runs (#1569)",
      Test_OoTMasksMMOwnedSource },
    // #1169 XW2: the second cross-game rules word. The first needs the CVar store
    // (its wrapper brings it up); the second is ROM-free and store-free.
    { "combo-item-rules-second-word",
      "The second cross-game rules word is a frozen world field folded into the fingerprint only when set; its "
      "fourteen warp-song keys exist, a shared song needs its extension, an unallocated bit is refused, Generate "
      "refuses any of them while hidden, and the record, a .redsave and a seed package carry it (#1169)",
      Test_ComboItemRulesSecondWord },
    { "rules-off-goldens-unchanged",
      "With every second-word rule off, the fingerprint, the world hash, the single bag's seeds, the divergence diff "
      "and a seed package's record are main's (#1169)",
      Test_RulesOffGoldensUnchanged },
    // #1169 XW4: the Song of Soaring (OoT). Three ROM-free rows; the last two run
    // real paired OoT generations (rando tier) through the hidden-bit test seam.
    { "oot-soaring-table-bounds",
      "The Song of Soaring (OoT) is appended after the masks in OoT's item, hint and RAND_INF enums, adds no ItemID, "
      "still fits the 512 saved RAND_INF words, and its item row is a song with its own flag, note, text and hint "
      "(#1169)",
      Test_OoTSoaringTableBounds },
    { "oot-soaring-rule-logic",
      "The frozen Song of Soaring (OoT) rule pools one copy unless the song is shared, OoT's logic plays it only as a "
      "child with an ocarina and C-down, C-up and C-left under the rule, its effect is its flag, and OoTMM's refusal "
      "and warning are worded (#1169)",
      Test_OoTSoaringRuleLogic },
    { "oot-soaring-rules-off-unchanged",
      "With the warp-song rules off no world a player can make pools the Song of Soaring (OoT), credits it or meets "
      "the song-spot refusal, and every id before it is main's; the rule and its shared song are offered (#1169)",
      Test_OoTSoaringRulesOffUnchanged },
    // #1169 XW6: playing the Song of Soaring (OoT). Three ROM-free rows that
    // generate nothing.
    { "soaring-owl-table",
      "The Song of Soaring's ten owls are MM's own entrances and names, MM_SlotMeta_Register registers the owl-flag "
      "layout, and the owl mask is exactly MM's frozen half's: none unfrozen, unmarked, on day 0 or for the hidden "
      "owl (#1169)",
      Test_SoaringOwlTable },
    { "oot-soaring-gates",
      "The Song of Soaring refuses any warp-song restriction, an unplayable MM and no owls with OCARINA_MODE_04, its "
      "chooser cycles, only A soars, every exit hands control back, and the message branches act on these decisions "
      "(#1169)",
      Test_OoTSoaringGates },
    // #1169 XW8: the Termina owl map. Two ROM-free rows that generate nothing.
    { "soaring-map-picker",
      "The Song of Soaring's owl map offers exactly the active owls in MM's order and moves with MM's stick repeat, "
      "every input has MM's outcome, every close restores the HUD and hands back OCARINA_MODE_04, the route falls "
      "back to the text chooser, and the pause precondition ignores the ocarina's own cutscene flag (#1169)",
      Test_SoaringMapPicker },
    { "soaring-map-tables",
      "The owl map's quads, cursors, clouds and names are MM's own tables, every asset path is MM's own define and "
      "curated for OoT, and none is an OoT path (#1169)",
      Test_SoaringMapTables },
    { "oot-soaring-matcher",
      "OoT's real free-play checker matches the Song of Soaring only for a child who owns it under the frozen rule in "
      "a paired world, every vanilla song still answers itself, and Pierre's song wins a same-note tie (#1169)",
      Test_OoTSoaringMatcher },
    { "oot-soaring-pooled-only-when-rule-on",
      "A real paired OoT generation pools no Song of Soaring (OoT) with the rule off, exactly one with it on through "
      "the test seam, and none with the shared song; its hint names it and its give sets only its flag (#1169)",
      Test_OoTSoaringPooledOnlyWhenRuleOn },
    { "song-locations-overflow-refused",
      "Thirteen songs on the twelve spots of Dungeon Rewards are refused at Generate with OoTMM's \"Not enough "
      "locations\" wording; under Song Locations they share the 23 song checks of both games and generate (#1542); "
      "a starting song, a shared song or Anywhere generates (#1169)",
      Test_SongLocationsOverflowRefused },
    { "song-pool-union-world",
      "Under Song Locations every song of either game sits on a song check of either game, a leftover song check "
      "holds junk, the Song of Healing is a host and Link's Pocket holds no song, over real paired worlds (#1542)",
      Test_SongPoolUnionWorld },
    { "song-pool-anywhere-unconfined",
      "Under Shuffle Songs Anywhere nothing of the shared song pool runs, the song-host override included, and at "
      "Song Locations the switch moves the world (#1542)",
      Test_SongPoolAnywhereUnconfined },
    { "song-pool-crosses-both-ways",
      "Under Song Locations crossings occur in both directions across seeds, and every song is placed as many times "
      "as its game's pool holds it, on a song check (#1549)",
      Test_SongPoolCrossesBothWays },
    { "song-pool-pocket-advancement",
      "With Link's Pocket set to Advancement (dungeon rewards Any Dungeon), the pocket holds an advancement item and "
      "no song, songs are held for the bag, and row/host counts still agree (#1549)",
      Test_SongPoolPocketAdvancement },
    { "song-pool-all-locations",
      "Under All Locations the fill freezes that rung, and MM's leftover song check never takes a pending critical "
      "renewable first copy (#1549)",
      Test_SongPoolAllLocations },
    { "song-pool-crossed-hints",
      "Hint text for a crossed song names the right game's check, and the Song of Time reveal text names the crossed "
      "song behind it (#1549)",
      Test_SongPoolCrossedHints },
    // #1169 XW5: Ocarina of Time's warp songs as MM items. The first two need the
    // CVar store (their wrappers bring it up); the third is ROM-free and
    // store-free; the fourth runs real paired creations (rando tier).
    { "mm-warp-songs-items",
      "Ocarina of Time's six warp songs are MM items appended after the masks with OoTMM's names, owned through one "
      "byte of the combo record only under their frozen rules, pooled once each unless shared, played with OoTMM's "
      "buttons, and no simulated pickup owns one (#1169)",
      Test_MMWarpSongsItems },
    { "mm-warp-songs-ownership",
      "A starting MM warp song is owned after creation, after an MM in-game save and a .redsave load, and a pickup "
      "after a freeze, the crossing's commit and a reload; the fingerprint never moves (#1169)",
      Test_MMWarpSongsOwnership },
    { "mm-warp-songs-rules-off-unchanged",
      "With the warp-song rules off no world pools or credits an MM warp song, and owning one moves no "
      "fingerprint, bag seed or package record; the rules and their shared songs are offered (#1169)",
      Test_MMWarpSongsRulesOffUnchanged },
    { "mm-warp-songs-pooled-only-when-rule-on",
      "Real paired creations pool no MM warp song with the rules off, one of each with them on through the test seam, "
      "none of a shared song, place every copy and leave none owned (#1169)",
      Test_MMWarpSongsPooledOnlyWhenRuleOn },
    // #1169 XW7: playing them. Three ROM-free rows that generate nothing; their
    // wrappers bring up the CVar store.
    { "mm-warp-song-play",
      "The creation's OoT warp-song record is a 20-byte creation record appended after the watermark with a strict "
      "validator; the pads, OoTMM's buttons, the matcher, the gates in order, the texts and OoT's frozen age "
      "answer from it alone, and every vendored branch sits where it claims (#1169)",
      Test_MMWarpSongPlayRow },
    { "mm-warp-song-matcher",
      "MM's real free-play checker matches an OoT warp song only under its frozen rule, owned, paired and in free "
      "play, "
      "on its last note; vanilla songs win same-note ties and the Termina wall shows no OoT song under the rules "
      "(#1169)",
      Test_MMWarpSongMatcher },
    { "mm-warp-song-departure",
      "En_Test7's real final action departs an OoT warp song once: it arms MM -> OoT Minuet's pad with the warp kind, "
      "later calls write nothing, and every refusal arms nothing and reloads in place (#1169)",
      Test_MMWarpSongDeparture },
    // #1587 stage T: ROM-free and generation-free; the wrapper brings up the CVar store.
    { "mm-sun-song-played-text",
      "Playing the Sun's Song in any MM file shows OoTMM's \"You played the Sun's Song!\" (the name in yellow) in "
      "0x1B78's box, not MM's empty 0x1B7D; every other song keeps its text, and z_message.c takes the Sun's Song "
      "after the warp songs and before the plain arm (#1587)",
      Test_MMSunSongPlayedText },
    // #1587 stage S: ROM-free and generation-free; the wrapper brings up the CVar store.
    { "mm-saria-song-played-text",
      "Under the frozen Shared Saria's Song rule, playing Saria's Song in MM shows OoTMM's \"You played Saria's "
      "Song!\" (the name in green) in 0x1B78's box, not MM's empty 0x1B77, with no fanfare and its tune as sub-BGM "
      "at the text's close; unshared and solo files keep 0x1B72 + song (#1587)",
      Test_MMSariaSongPlayedText },
    // #1169 XW13: ROM-free and generation-free.
    { "mm-warp-drive-seam",
      "MM's test input seam ORs a latch into controller 1 once and clears it, refuses outside an integration run and "
      "sits before the D-pad masks and the press edges; the row's Minuet schedule, its arm proofs and its expected OoT "
      "arrival answer as the drive needs (#1169)",
      Test_MMWarpDriveSeam },
    // #1169 XW9: the travel facts in each game's logic. The first is ROM-free and
    // generation-free; the second needs MM's rando graph (rando tier, skipped by
    // `--test all` below) and generates nothing.
    { "oot-warp-travel-edges",
      "OoT's warp-song root exits open for an MM warp only for a child at day in a round with the song's fact and a "
      "destination play always lands, and OoT's Soaring fact is can_play_soaring behind RR_ROOT's child-day access "
      "(#1169)",
      Test_OoTWarpTravelEdges },
    { "mm-warp-travel-edges",
      "MM's root owl landings open for OoT's Soaring fact only for an active owl on Day 1, MM's own Soaring is "
      "unchanged, the crawl and the reset-time guard agree, and MM's warp-song facts are can_play_tp_* (#1169)",
      Test_MMWarpTravelEdges },
    // #1169 XW11: the check trackers' side of the same facts, from the frozen world,
    // and the added songs' rows and names. ROM-free, generation-free.
    { "warp-song-tracker",
      "The added warp songs show only under their frozen rules and carry one game tag; each check tracker credits "
      "the other game's warp song from that game's frozen save, its own crossing and the frozen record's "
      "destination, armed for a tracker-scoped second search only (#1169)",
      Test_WarpSongTracker },
    // ... and through a coordinator round over both real engines on a real paired
    // world (rando tier, a generation row: on the --test all skip list).
    { "combo-warp-travel-rounds",
      "Over a real paired world and both real engines, MM's Minuet of Forest reaches OoT's root exit and OoT's Song "
      "of Soaring reaches MM's owl landings through a coordinator round only with their frozen rules on, and the "
      "rule bits alone change no answer (#1169)",
      Test_ComboWarpTravelRounds },
    // #1169 XW12: a real paired world with one warp-song rule on (rando tier, a
    // generation row: on the --test all skip list).
    { "combo-warp-song-world",
      "A real paired creation with one warp-song rule on through its key places exactly one copy, proves the world "
      "beatable with its travel credited and freezes the warp-song record; under Shuffle Songs Off the Song of "
      "Soaring (OoT) roams and the shared Song of Soaring stays on its own check, credited to both games (#1169)",
      Test_ComboWarpSongWorld },
    // #1169 XW7: the creation's warp-song record over real paired creations
    // (rando tier, a generation row: on the --test all skip list).
    { "oot-warp-song-record",
      "A real paired creation freezes OoT's warp-song record at the end of OoT's side of the tail, from the world it "
      "created (the real entrance table's pads, OoT's own warp prompt's areas), and a package carries it (#1169)",
      Test_OoTWarpSongRecord },
    { "combo-crossing-views",
      "The Combo Tracker and the Cross-Game Spoiler list the crossing store's rows in both directions, named, with "
      "found state per host check from each game's save, across a game switch and a .redsave load (#755, #757)",
      Test_ComboCrossingViews },
    { "combo-crossing-views-world",
      "Over the ComboSingleBag pinned seed's real single-bag world, both panes list exactly the one spoiler's "
      "combo.crossingStore rows, named, found per host (#755, #757)",
      Test_ComboCrossingViewsWorld },
    { "combo-goal-ending",
      "The paired game ends when the frozen goal is met, in the game whose final boss meets it: beat-both withholds "
      "the first boss's ending and plays the second's, single-game goals end on their own boss, triforce-hunt on the "
      "shared count, unpaired files as upstream; each port's redirect, Time Splits, fail-open, and every call site "
      "wired under its guard (#762)",
      Test_ComboGoalEnding },
    { "oot-abandoned-session-statics",
      "A cross-game departure retires OoT's abandoned Play session, twice: ActorDB entries with live clients are "
      "reset once each time after the graph is retired and no client count outlives a departure, client-free entries "
      "are not reset, the statics only Destroy restored are restored, and no per-actor ObjectExtension entry survives "
      "(#750)",
      Test_OoTAbandonedSessionStatics },
    { "rando-settings-fold-excludes",
      "Every per-area exclude-location group reaches OoT's settings fingerprint at its shipped size, whichever "
      "archives are mounted (#702)",
      Test_RandoSettingsFoldExcludes },
    { "combo-identity-display-world",
      "Two real paired generations of one seed that differ in one MM option print the same five seed icons and "
      "different fingerprints beside them; the panes print the seed string, a blank field's ten digits (#952)",
      Test_ComboIdentityDisplayWorld },
    { "scrub-text-hint-setting",
      "A scrub's offer textbox names its item exactly when Scrub Hint Text is on, whatever Merchant Hint Text says "
      "(#855)",
      Test_ScrubTextHintSetting },
    { "oot-merchant-text-fixes",
      "The last Magic Bean costs the 99 rupees its text says, its German and French choices work, the bought carpet "
      "salesman keeps the ROM's text, and a disguised ice trap is named and coloured as its disguise at merchants "
      "and the Skulltula house; the junk-only get-item skip reads the adjusted item category (#1749, #1917)",
      Test_OoTMerchantTextFixes },
    { "oot-shuffled-drop-guard",
      "Every shuffled drop and fairy spawn in the ten OoT randomizer files guards against a null result before "
      "writing through it (#2007)",
      Test_OoTShuffledDropGuard },
    { "map-compass-text",
      "A dungeon map's get-item text names the map and opens with its icon; every compass opens the compass text "
      "(#1187)",
      Test_MapCompassText },
    { "bombchu-drop-rule",
      "SoH's drop rule turns a bomb drop into a bombchu drop under Bombchu Bag Single with no bomb bag, and cancels "
      "it under None (#1164); under a Bombchu Bag a Bombchus pack is junk, joins the junk list with drops on, and is "
      "a blue rupee before the bag (#1736)",
      Test_BombchuDropRule },
    { "master-sword-respawn",
      "Under Shuffle Master Sword, dying, voiding out or running out the escape timer in the Ganon's Tower collapse "
      "or Ganon's arena no longer gives the unfound Master Sword; the respawn still leaves the collapse (#1218). "
      "Shuffle Master Sword, Shuffle Ocarinas and Shuffle Gerudo Membership Card ship on, OoTMM's defaults (#1425)",
      Test_MasterSwordRespawn },
    { "rando-warp-arrival",
      "A cross-game warp's arrival in OoT lands on the seed's override for its pad (a grotto-return override sets the "
      "respawn after the arrival's neutralisation), keeps the vanilla pad before Entrance_Init, and a door arrival "
      "with overworld ER runs no override (#1169 XW3)",
      Test_RandoWarpArrival },
    { "rando-grotto-void",
      "With grottos shuffled but not mixed or decoupled a grotto exit keeps the pre-grotto respawn; a swim void-out "
      "in a grotto reloads it, none fires mid-transition, one after a grotto return lands on the grotto's point; the "
      "tracker's Ganon's Tower rows are oneExit; a grotto hole waits for the fade-in under the Bunny Hood (SoH O7)",
      Test_RandoGrottoVoid },
    { "shuffled-fairy-no-heal",
      "A randomized fairy (gossip stone, fountain, fairy spot, bean) gives its item on touch and no heal, and a "
      "randomized big fairy no magic refill; a fairy with no check still heals and the big one refills magic (#1289)",
      Test_ShuffledFairyNoHeal },
    { "shuffled-fairy-bottle-guard",
      "Only an EnElf takes the shuffled fairy's bottle path: a pot, crate, grass patch, beehive or tree carrying a "
      "check identity stays an ordinary bottle swing (SoH 5e13570b8, #1289)",
      Test_ShuffledFairyBottleGuard },
    { "shuffled-fairy-exists",
      "ShuffleFairies_FairyExists inspects the actor in ACTORCAT_ITEMACTION rather than the address of its own local "
      "pointer, and the gossip-stone hook suppresses duplicate fairy spawns while the check's fairy lives (#1296)",
      Test_ShuffledFairyExists },
    { "oot-butterfly-fairy-shuffle",
      "Shuffle Butterfly Fairies ships off, and while off the settings fold reads none of its lines and none of "
      "its 20 checks is a location; on, every line folds and every check is a location (#1407)",
      Test_OoTButterflyFairyShuffle },
    { "oot-butterfly-fairy-hooks",
      "With Shuffle Butterfly Fairies and Easy Butterfly Fairies off no butterfly hook is registered and both "
      "dispatches keep the vanilla answer; on, each arms once and a butterfly resolves to its own check (#1407)",
      Test_OoTButterflyFairyHooks },
    // #1434. Replaces the randomizer context in its last leg; skipped by `--test all`
    // below like its siblings.
    { "oot-time-travel-sword",
      "Time Travel Requires Master Sword ships on (OoTMM's timeTravelSword); with the sword shuffled the Pedestal of "
      "Time offers the pull and logic sends Link through time, either way, only with the sword; a world saved before "
      "the option keeps its pedestal (#1434)",
      Test_OoTTimeTravelSword },
    { "oot-early-granny-shop",
      "Early Granny's Potion Shop: with Shuffle Adult Trade off and no Claim Check, Granny offers and sells her "
      "shuffled item; off, or under Shuffle Adult Trade, nothing changes and the settings fingerprint does not fold "
      "it (#1414)",
      Test_OoTEarlyGrannyShop },
    { "oot-swordless-epona-items",
      "Swordless Epona Items: off, a swordless player on Epona keeps the forced B and no C items as before; on, the "
      "vanilla glitch is theirs; a sword on B survives the restore, and the settings fingerprint never folds it "
      "(#1736, upstream PR 6727)",
      Test_OoTSwordlessEponaItems },
    { "oot-links-pocket-reward",
      "Link's Pocket Reward Type: shown and hidden as upstream means, a stone or a medallion in Link's Pocket, one "
      "settings line only when not the default; and Sleeping Waterfall, All Grass/Bushes, the old grotto stone and "
      "fairy names and six French item names still load (#1749, upstream PR 6213)",
      Test_OoTLinksPocketReward },
    // #1364 / #1530. Two real generations; skipped by `--test all` below like its siblings.
    { "oot-chest-game-shuffle",
      "Shuffle Chest Minigame ships off and enabled, a default world's settings fold reads none of the lines it "
      "added, a paired generation with it on keeps it on and folds its lines, and the chest game's shopkeeper gives "
      "his item without queueing it a second time (SoH 4868b0712) (#1364, #1530)",
      Test_OoTChestGameShuffle },
    // #1363 / #1530. Two real generations; skipped by `--test all` below like its siblings.
    { "oot-shuffle-silver",
      "Every silver rupee check has its own flag, Shuffle Silver Rupees ships off and enabled, a default world's "
      "settings fold reads none of the lines it added, a paired generation with it on keeps it on and folds its lines, "
      "logic reads each silver rupee item's own event while it is off (#1363, #1530), and the Spirit boulder silver "
      "checks carry their corrected names (#1589)",
      Test_OoTShuffleSilver },
    // #1530. ROM-free; runs in `--test all`.
    { "oot-chest-silver-confinement",
      "OoT's local hostGroups and PoolRowConfineMasks confine chest-game keys/keyring and silver rupee items to OoT "
      "hosts without overlapping the wide song pool or moving default worlds (#1530)",
      Test_OoTChestSilverConfinement },
    // #1530. Eight finished paired worlds; skipped by `--test all` below like its siblings.
    { "oot-chest-silver-paired",
      "Finished paired worlds across every Shuffle Chest Minigame and Shuffle Silver Rupees mode place every "
      "chest-game key/keyring and silver rupee item on an OoT check, prove beatable, give the shopkeeper check once, "
      "and leave no residue: a default world generated after them matches the first (#1530)",
      Test_OoTChestSilverPaired },
    // #1405. Two real generations; skipped by `--test all` below like its siblings.
    { "oot-shuffle-wonder-items",
      "Every wonder item check has its own flag and IdentifyWonderItem finds it from its key, Shuffle Wonder Items "
      "ships off, a default world's settings fold reads none of the lines it added, and a paired world with it on "
      "keeps it on and makes every wonder check its quests select a location (#1405)",
      Test_OoTShuffleWonderItems },
    // QC #1558. Two finished paired worlds; skipped by `--test all` below like its siblings.
    { "oot-wonder-items-paired",
      "A paired world with Shuffle Wonder Items on places and mixes every wonder check it selects, crosses no MM "
      "item onto one and leaves MM's own option alone; with it off no wonder check is a location (QC #1558)",
      Test_OoTWonderItemsPaired },
    // #1408. Two real generations; skipped by `--test all` below like its siblings.
    { "oot-shuffle-ice",
      "Every icicle and red ice check has its own flag, Shuffle Icicles and Shuffle Red Ice ship off and enabled, "
      "a default world's settings fold reads none of the lines they added, and a paired world with both on keeps "
      "both on and makes every quest-selected check a location (#1408)",
      Test_OoTShuffleIce },
    // #1408 / #1562. Two finished paired worlds; skipped by `--test all` below like its siblings.
    { "oot-ice-paired",
      "A paired world with Shuffle Icicles and Shuffle Red Ice on places and mixes every check they select, crosses "
      "no MM item onto one and leaves MM's own options alone; with both off none is a location (#1408, #1562)",
      Test_OoTIcePaired },
    // #1409. Two finished paired worlds; skipped by `--test all` below like its siblings.
    { "oot-rocks-paired",
      "A paired world with Shuffle Rocks and Shuffle Boulders on (All) places and mixes every rock and boulder check "
      "it selects, crosses no MM item onto one and leaves MM's options alone; with both off none is a location "
      "(#1409)",
      Test_OoTRocksPaired },
    { "mm-creation-new-file",
      "A creation-authored MM half carries what MM's own new-file path stamps (OoT's typed name in MM's charset, the "
      "'ZELDA3' marker, the checksum, fileNum 0xFF, flashSaveAvailable): the tracker reads it present by the marker "
      "alone, the slot panel reads it started under that name, and a moon crash restores the last whole commit "
      "(#765, #773, #785)",
      Test_MMCreationNewFile },
    { "mm-creation-new-file-world",
      "The production paired creation over the ComboSingleBag pinned seed arms an MM half MM's own new-file path "
      "would recognize: OoT's typed name in MM's charset, marker, fileNum 0xFF, tracker present, slot started under "
      "that name, a moon crash restores the last whole commit (#765, #773, #785)",
      Test_MMCreationNewFileWorld },
    { "digest-out-hand-run",
      "A digest dispatch run without its output variable prints a one-line notice that it wrote NO digest file, "
      "naming the variable and the CTest rows that do; set, it resolves the exact path; every digest dispatch "
      "resolves through the one resolver (#710)",
      Test_DigestOutHandRun },
    { "pairing-refusal-toast-fit",
      "Every cross-game refusal toast fits a 640-px and an 832-px window at Notifications.Size 1.8 and 1.0, drawn "
      "by SoH's own notification overlay in its default font (#749's toast shape), at the player's size from 832 px "
      "up (#906); every MM item's OoT pickup toast reads 'You found <item> (MM)' and fits too (#865, #906); the "
      "load's 'Restored ...' toasts fit a 640-px and an 832-px window (#881)",
      Test_PairingRefusalToastFit },
    { "paired-load-restore",
      "Loading a paired file whose Cross-Game Rules or MM options changed at the title screen restores the file's "
      "own values, names them in a toast, and never plays the file unpaired; what the file cannot restore is "
      "refused or flagged visibly (#781)",
      Test_PairedLoadRestore },
    { "oot-check-receive-effects",
      "What OoT does because a check gave its item (the Silver Gauntlets chest marking Nabooru captured) runs when "
      "that check hosts a Majora's Mask item too, once, and every such check is named in one literal (#1602)",
      Test_OoTCheckReceiveEffects },
    { "oot-file-select-refusal",
      "A file the open path would refuse is not opened at the OoT file select (A/START consumed, one toast, nothing "
      "written), and a load refused after the gate returns to the file select instead of Play (#836)",
      Test_OoTFileSelectRefusal },
    { "oot-gameplay-stats",
      "OoT's stats section saves and loads gameComplete, so a finished file stays finished after a reload, and a "
      "finished triforce hunt's timestamp outranks Ganon's in the RTA total time (SoH #7385, #7404)",
      Test_OoTGameplayStats },
    { "oot-log-noise",
      "The interval autosave's slot probe never asks for the 0xFF sentinel and logs a slot's existence once per "
      "change; a give the player cannot take yet logs one attempt and one count, not one line per frame (#1204)",
      Test_OoTLogNoise },
    { "oot-warnings-cleanup-1746",
      "GbiWrap std::bit_cast encoding, SohUtils id-0 bounds, and ResolutionEditor unshadowed integer scale bounds "
      "(#1878)",
      Test_OoTWarningsCleanup1746 },
    { "oot-autosave-load-clock",
      "Autosave registers an option-gated OnLoadGame hook that resets lastSaveTimestamp to GetUnixTimestamp() "
      "(#1735, SoH d46bfd971)",
      Test_OoTAutosaveLoadClock },
    { "oot-runtime-fixes-1749",
      "Text to speech speaks Roc's Feather and the Blast and Stone Masks and never throws on a missing key, Infinite "
      "Ammo holds bombchus at the progressive bag, the time-saver chime counts gameplay frames and resets on scene "
      "init, the blue-warp skip leaves the credits alone, containers share one item category adjustment, skipped one "
      "point cutscenes drop the waits of light switches and the Water Temple gate, planting a bean is quick, a "
      "randomizer item is given during a cutscene, the speed modifier slider goes below 100%, with no record the "
      "fishing owner quotes Customize Fishing's minimum, and a dropped config marks the Locations and Tricks pages for "
      "a re-read (#1749)",
      Test_OoTRuntimeFixes1749 },
    { "oot-older-save-meta",
      "The file select reads an older OoT save (magicAcquired/doubleMagic, a numeric or absent isMasterQuest, no "
      "sohStats) instead of throwing and quarantining it (SoH #7434)",
      Test_OoTOlderSaveMeta },
    { "crossing-commit",
      "Every cross-game crossing is a whole-file commit taken between the departing suspend and the target's "
      "resume: a kill after the crossing reloads it; a latched, slot-less, freeze-less or not-live departure "
      "writes nothing (#837)",
      Test_CrossingCommit },
    { "crossing-refusal",
      "A door or F10 into a game this session cannot run is refused before anything is frozen and Link is handed "
      "back the entrance outside the door; a refusal after the loop returned re-enters the game by suspend then "
      "resume (#954)",
      Test_CrossingRefusal },
    { "entrance-warp-target",
      "The one-shot cross-game warp target: a (game, marker) match fills the pending switch with the warp's kind and "
      "the hot-swap return entrance, any other entrance check spends it, arming is refused while a switch is pending, "
      "the real Combo_CheckEntranceSwitch freezes, refuses (#954) and commits as for the door, and the kind rides the "
      "startup entrance (#1169 XW1)",
      Test_EntranceWarpTarget },
    { "oot-check-state-load",
      "After a load, OoT's check statuses follow the save half that was loaded: a heart piece the newer .redsave "
      "half holds reads found, a chest that half has closed gives its item again, and a check whose flag both "
      "halves agree on keeps its status (#849, #803)",
      Test_OoTCheckStateLoad },
    { "mm-pause-save-reload",
      "An MM Pause Menu Save commits both halves into the .redsave, persists and clears pauseSaveEntrance and "
      "shipSaveInfo.respawn, and a subsequent reload reconciles OoT's check statuses and MM's Combo Tracker panel "
      "(#1298, #1302)",
      Test_MMPauseSaveReload },
    { "oot-deku-theater-prize",
      "Under Shuffle Jabber Nuts the Deku Theater leader gives the seed's item for the Skull Mask and Mask of Truth "
      "checks and no vanilla Deku Stick or Nut capacity upgrade; a vanilla file still gets the upgrade (#1217)",
      Test_OoTDekuTheaterPrize },
    { "oot-diving-zora-talon-cucco",
      "Under Shuffle Jabber Nuts the diving-game Zora refuses to talk without the Zora Jabber Nut, and under Shuffle "
      "Grab Talon does not count a carried super cucco without the Grab ability (SoH 63597ec63, #1800)",
      Test_OoTDivingZoraTalonCucco },
    { "oot-has-item-fold",
      "Logic::HasItem answers boss souls under Shuffle Boss Souls and overworld door keys under Lock Overworld Doors, "
      "and a shuffled key or heart drop's despawn timer is stopped (SoH #6795, #6798, #7183)",
      Test_OoTHasItemFold },
    { "combo-player-name",
      "The paired world has one name: OoT's typed name, in each OoT filename charset, translates into MM's charset "
      "as OoTMM's copyName does (no-glyph bytes to MM's space), every typable character prints in MM as in OoT, "
      "and the slot panel decodes MM's charset (#773)",
      Test_ComboPlayerName },
    { "test-window-no-activation",
      "A --test process arms SDL's no-activation hint in code (not only from the environment) and a shown window "
      "takes no keyboard focus, so a tier never steals the caret from the person at the workstation (lane F1, #310)",
      Test_TestWindowNoActivation },
    { "crash-trace-module-offsets",
      "A crash under --test, in a row with no Ship::Context, prints the fault and its frames as module+offset on "
      "stderr and exits 128 + SIGSEGV with no crash dialog, so redship.map names the faulting code (#1690)",
      Test_CrashTraceModuleOffsets },
    { "test-controllers-ignored",
      "A --test process keeps SDL's joystick background events off in code over libultraship's \"1\" and its "
      "ControlDeck opens no game controller, so a tier never plays the operator's pad (#1152)",
      Test_TestControllersIgnored },
    { "test-audio-silent",
      "A --test process pins SDL's audio driver to the dummy driver in code (not only from the CTest environment), "
      "so a tier never plays game audio through the speakers of the person at the workstation (S0)",
      Test_TestAudioSilent },
    { "windows-utf8-code-page",
      "On Windows the CRT locale main sets (\".UTF8\", LC_NUMERIC \"C\") and the OS ANSI code page redship's "
      "manifest sets (activeCodePage UTF-8) are both UTF-8, so std::filesystem never throws on an accented path "
      "from getenv or an -A API (#1346)",
      Test_WindowsUtf8CodePage },
    { "version-short-commit",
      "The window title and --version read the release version plus the configured short commit (and -dirty), so "
      "a build says which commit it is; the release part stays RSBS_VERSION_STRING (#880)",
      Test_VersionShortCommit },
    { "mm-moon-crash-never-saved",
      "A moon crash in a paired MM half created and never saved restores the half as created (its only commit is "
      "the creation's, vanilla's new-file flash write): day 0, 05:59, not day 4; a session with no commit at all "
      "restarts the clock at dawn and keeps the half (#785)",
      Test_MMMoonCrashNeverSaved },
    { "mm-moon-crash-pool-applied",
      "A moon crash that restores a commit taken on OoT's side (the pool moved after MM's departure) leaves MM's "
      "rupees, health and ammo EQUAL to the restored pool, and a later spend is an exact delta (#785)",
      Test_MMMoonCrashPoolApplied },
    { "mm-moon-crash-cycle-forced",
      "The frozen Moon Crash Behavior (OoTMM's moonCrash) is New Cycle by default (#1671), the frozen option "
      "otherwise, and New Cycle whenever the frozen Shared Song of Time rule is on; the rule never moves MM's profile "
      "stamp, and a Last Save world folds no identity term (#1069)",
      Test_MMMoonCrashCycleForced },
    { "mm-moon-crash-cycle-reset",
      "A moon crash under New Cycle starts a new cycle (Dawn of the First Day, human form, no mask) keeping inventory "
      "and quest items found after the last commit, and commits it; the last-commit rollback does not run (#1069); "
      "the reset runs at the moon's fall from Play_Init and writes the landing, so no crash cutscene plays (#1789); "
      "under Shuffle Time the first EnTest4 update lands on the earliest owned half-day (#1671)",
      Test_MMMoonCrashCycleReset },
    { "mm-moon-crash-arrival",
      "After a moon crash (Last Save or New Cycle, Story cutscene skipped or not) a paired file lands in South Clock "
      "Town (0xD800), the Song of Time's spawn, not the Clock Tower interior's spawn 3 (0xC030) with the salesman's "
      "cutscene; other entrances and a session with no combo file are unchanged (#1278); through Play_Init, New "
      "Cycle skips the crash cutscenes and resets once with or without the Story skip, and Last Save does not (#1789)",
      Test_MMMoonCrashArrival },
    { "mm-moon-crash-story-skip-icons",
      "With the Story cutscene skip on, a New Cycle moon crash with a trade item or a bottled drink on a C or D-pad "
      "button does not fault reloading an icon on the play state Play_Init has not built, clears the button for "
      "Interface_Init, keeps the Southern Swamp's cycle flags and lands in South Clock Town; a built play state still "
      "reloads "
      "(#1305)",
      Test_MMMoonCrashStorySkipIcons },
    { "mm-cycle-keep-items",
      "A Powder Keg found in Hyrule arrives in Termina as one keg and survives a round trip; the frozen Keep Items on "
      "Cycle Reset keeps it and the Magic Beans through the three-day reset (off: vanilla, both wiped), the shared "
      "counts and rupees kept either way (#1175)",
      Test_MMCycleKeepItems },
    { "mm-cycle-razor-sword",
      "A rando file keeps the seed's Razor Sword through the three-day reset, equipped or stolen by Takkuri; a "
      "vanilla file drops it to the Kokiri Sword (#1215)",
      Test_MMCycleRazorSword },
    { "mm-cycle-options-1755",
      "MM Time Cycle options (Do Not Reset Chateau Status, Do Not Reset Scarecrow's Song, Tingle Always in Clock "
      "Town) and EndOfCycle Before snapshot (#1850)",
      Test_MMCycleOptions1755 },
    { "mm-keep-items-reset-frozen",
      "Keep Items on Cycle Reset freezes into the combo record at creation, moves MM's profile stamp only when on, "
      "and is kept by the file-create invalidation, a seed package, a .redsave and the load-time restore (#1175)",
      Test_MMKeepItemsResetFrozen },
    { "oot-departure-windmill-flag",
      "A cross-game departure (F10 or door) from the windmill with the gear live freezes the Song of Storms windmill "
      "flag cleared, as the gear's Destroy leaves it on any non-cutscene exit; no gear, a cutscene, or no PlayState "
      "writes nothing (#770)",
      Test_OoTDepartureWindmillFlag },
    { "mm-world-pickup-draw",
      "A Majora's Mask pot, grass, crate, freestanding item, token, stray fairy or heart container that holds an "
      "Ocarina of Time item shows that item, never the junk cover (#1600)",
      Test_MmWorldPickupDraw },
    { "oot-departure-lake-flag",
      "A cross-game departure from a lowered Lake Hylia in rando after the Water Temple blue warp freezes the lake "
      "lowered and puts the river water box back, as the lake objects' Destroy does on any exit; vanilla, no blue "
      "warp, no lake object or no PlayState keep the save as it is (#770, #1747)",
      Test_OoTDepartureLakeFlag },
    { "oot-departure-sun-switch-flag",
      "With SoH's Sunlight Arrows, a cross-game departure (F10 or door) freezes a sun switch a Light Arrow lit "
      "unset, as its Destroy leaves it on any exit; sunlight, BURN, room 25, destroy order, no destroy or no "
      "PlayState keep it as the Destroy would (#807)",
      Test_OoTDepartureSunSwitchFlag },
    { "oot-departure-link-age",
      "A cross-game departure between an age-change write and its reload freezes linkAge = linkAgeOnLoad wearing "
      "the new age's equipment, as Play_Destroy's swap and the Player Destroy leave it; no pending change, no Player "
      "or no PlayState write nothing (#807)",
      Test_OoTDepartureLinkAge },
    { "array-reader-agreement",
      "OoT's and MM's 'OARR' Array readers fill vertices identically: the boot check, then a synthetic payload whose "
      "one-line reader mutations are each detected (#604)",
      Test_ArrayReaderAgreement },
    { "array-reader-agreement-mm",
      "Real MM vertex arrays parse identically through both readers, and the production 'Array' slot hands MM's "
      "archive to MM's reader: the Zora barrier's X8 alpha bytes equal the file's (#604)",
      Test_ArrayReaderAgreementMM },
    { "array-reader-dispatch",
      "ROM-free: the per-archive 'Array' slot hands an MM-recorded archive's file to MM's reader and an unowned "
      "archive's to OoT's, over two staged loose-folder archives (#604)",
      Test_ArrayReaderDispatch },
    { "xml-skeleton-empty-limb",
      "ROM-free: an XML skeleton limb whose DisplayList1 is Fast64's \"gEmptyDL\" has no display list, through the "
      "XML limb factory and through the loader over a staged loose-folder skeleton, whose limbs with a display list "
      "then number DisplayListCount (#1190)",
      Test_XmlSkeletonEmptyLimb },
    { "oot-world-pickup-draw",
      "An Ocarina of Time world pickup hosting a Majora's Mask item draws that item's model and is dressed by its "
      "class, Mysterious Shuffle still draws the mystery item, and every drop and dressing site asks (#1600)",
      Test_OoTWorldPickupDraw },
    { "combo-save-files-view",
      "The Dev Tools > Save Files page's model: every .redsave refusal reason has short player words, a refusal that "
      "posted a toast shows that toast's words, each slot state yields its row, one cached read serves every frame "
      "until the page opens or the save state moves, and the note names each case (lane W5)",
      Test_ComboSaveFilesView },
    { "combo-identity-display",
      "The file select prints a paired world's fingerprint (comboSettingsHash) and the build beside the seed icons, "
      "for a generated world and for a file's record; an MM option moves it; the panes print the seed string (#952)",
      Test_ComboIdentityDisplay },
    { "seed-package-container",
      "The seed package's container: entries round-trip byte for byte, refusals name their cause, the file name and "
      "the generator check (#1044)",
      Test_SeedPackageContainer },
    // SoH 8bc72638c and 847e3cd32 (#1747): display-free, ROM-free; restores the save fields and the play state it
    // writes, sets the hooks it dispatches aside.
    { "oot-lake-hylia-water-control",
      "In a randomizer file both Lake Hylia water switches drive one flag, the floating Water Temple lock follows the "
      "water, the frozen switch before the blue warp cannot be pressed, a vanilla file is untouched, and a departure "
      "forgets the switches (SoH 8bc72638c, #1747)",
      Test_OoTLakeHyliaWaterControl },
    { "seed-package-generator-refused",
      "The production load refuses a seed package from another generator version before applying anything (#1044)",
      Test_SeedPackageGeneratorRefused },
    { "mm-extract",
      "In-app Majora's Mask extraction seams: silent ROM scan and validation, search dirs, tools check (#944)",
      Test_MmExtract },
    { "extractor-picker-guard",
      "Source lock: non-Windows file-picker guard in OoT and MM Extract.cpp and OoT extractFailed/popup wiring in "
      "RunExtract (#1590)",
      Test_ExtractorPickerGuard },
    // R6: OoTMM's critical renewables under All Locations. ROM-free: both games'
    // registered sources by real id, the predicates, the remainders' plan and the
    // coordinator over the stub engines.
    { "critical-renewables-rule",
      "Under All Locations the first copy of each critical renewable lands on its own game's renewing host; Beatable "
      "Only and No Logic are unchanged, and a world whose kinds are renewed is the world it was (#1443)",
      Test_CriticalRenewablesRule },
    // #1482: ROM-free; the restock list, a real shelf check's answer and the
    // nothing-to-add refusals.
    { "oot-shelf-restock",
      "A bought shuffled Ocarina of Time shop shelf sells OoTMM's renewables again and sells out everything else, "
      "a shelf hosting a Majora's Mask item included (#1482)",
      Test_OoTShelfRestock },
    // R6, rando tier (needs a display, like the golden rows): two real creations.
    { "critical-renewables-world",
      "A generated All Locations world puts every critical renewable's first copy on a host that renews it, with MM's "
      "shops shuffled and vanilla (#1443)",
      Test_CriticalRenewablesWorld },
    { "oot-savestate-roundtrip",
      "ROM-free: newly wired OoT savestate blocks (Barinade/Bongo/Morpha, OoT_sEffectContext, z_player, AudioOcarina, "
      "and transition actor IDs with live-count clamp) round-trip across Save/Load (#1752, #1735)",
      Test_OoTSaveStateRoundtrip },
    { "mm-host-reasons",
      "Every Majora's Mask check carries one host reason; the host predicate answers as it did before the reasons for "
      "every check in every state, and a check type nobody classified is refused (#1600)",
      Test_MmHostReasons },
    { "mm-host-contract-sweep",
      "Every Majora's Mask check is a flag, pot, actor or direct-give host; every flagless type has an arming site; "
      "every flag and pot check holding an Ocarina of Time item delivers one crossing and consumes a re-arm (#1600)",
      Test_MmHostContractSweep },
    { "mm-host-actor-arming",
      "A Majora's Mask check that delivered its Ocarina of Time item is never offered again by a pot, crate, barrel, "
      "snowball, grass, tree, hive, butterfly, freestanding item or the Treasure Chest Shop; native checks are "
      "unchanged (#1600)",
      Test_MmHostActorArming },
    { "oot-host-contract-sweep",
      "#1600 step 4: every Ocarina of Time check is armed by its own flag and delivered through the RC queue once, "
      "or is a listed exception with its reason",
      Test_OoTHostContractSweep },
    { "oot-host-reasons",
      "#1600 step 6: the Ocarina of Time host predicate is \"accepted unless a reason denies it\", answers as before "
      "for every id, and its reason counts are literals",
      Test_OoTHostReasons },
    { nullptr, nullptr, nullptr } // Sentinel
};

// Integration tests that require actually booting the game
struct IntegrationTestDescriptor {
    const char* name;
    const char* description;
    IntegrationTestMode mode;
    GameId targetGame;
    // Only read for INT_TEST_GAMEPLAY_ROUNDTRIP rows; every other row leaves it
    // at GP_VARIANT_ROUNDTRIP (value-initialized).
    GameplayVariant gameplayVariant;
};

const IntegrationTestDescriptor gIntegrationTests[] = {
    { "int-boot-oot", "Boot OoT and verify title screen (integration)", INT_TEST_BOOT_OOT, GAME_OOT },
    { "int-boot-mm", "Boot MM and verify title screen (integration)", INT_TEST_BOOT_MM, GAME_MM },
    { "int-switch-oot-hms-to-mm",
      "Boot OoT into gameplay on a debug save, trigger Happy Mask Shop entrance (0x0530), verify spawn at MM South "
      "Clock Town tower exit (0xD800) (#544)",
      INT_TEST_SWITCH_OOT_HMS_TO_MM, GAME_OOT },
    { "int-switch-mm-clocktown-south-to-oot",
      "Boot MM, trigger the Clock Tower door (0xC010), verify spawn at OoT Market from Mask Shop (0x01D1)",
      INT_TEST_SWITCH_MM_CLOCKTOWN_SOUTH_TO_OOT, GAME_MM },
    { "int-archive-hotswap-cycle",
      "Boot OoT, hot-swap OoT<->MM >=3 times, verify healthy runtime (no missing assets, bounded RSS) (#263)",
      INT_TEST_ARCHIVE_HOTSWAP_CYCLE, GAME_OOT },
    { "int-resource-cache-owner",
      "Boot OoT into gameplay on a debug save, cross to MM through the Happy Mask Shop and back: each game is served "
      "its own gOctorokSkel and staff text, and OoT gets back the objects it had (#981)",
      INT_TEST_RESOURCE_CACHE_OWNER, GAME_OOT },
    { "int-gameplay-roundtrip",
      "Operator crash repro: debug save, live gameplay, production OoT<->MM round trip (freeze/restore + "
      "resume leg), post-return debug warp, door transition. Env: RSBS_GP_FRAMES/CYCLES/BOOT|WARP|EXIT_ENTRANCE",
      INT_TEST_GAMEPLAY_ROUNDTRIP, GAME_OOT },
    { "int-paired-first-crossing",
      "The first crossing of a PAIRED file with the archives mounted, in one process: generate the pinned world "
      "(RSBSSINGLEBAG1) on the shipped defaults, create the file through OoT's new-file seam (the production creation "
      "event), load it as the file select does, walk into MM through the Happy Mask Shop, assert the arrival hydrated "
      "the creation-frozen half (stderr lines, pairing, crossing store, no refusal), and come back restored. "
      "RSBS_PFC_SKIP_CREATION=1 is the red half",
      INT_TEST_GAMEPLAY_ROUNDTRIP, GAME_OOT, GP_VARIANT_PAIRED_FIRST_CROSSING },
    { "int-soaring-to-owl",
      "The paired first crossing with OoT's Song of Soaring rule revealed (#1169 XW6): an adult plays it and nothing "
      "matches; the creation shadow shows the no-statues text; the Windmill refuses it; after an MM leg that "
      "activates two owls (one an owl save with a pause-save entrance, the swamp cleared) the return leg cancels the "
      "fallback text chooser, opens and cancels the owl map (#1169 XW8), answers its prompt No, then soars to the "
      "second owl from the map: MM must land on the cleared swamp's owl, not the pause-save spot, with the one-shot "
      "target spent",
      INT_TEST_GAMEPLAY_ROUNDTRIP, GAME_OOT, GP_VARIANT_SOARING_TO_OWL },
    { "int-foreign-hold-quit",
      "The paired first crossing with two MM items pinned on Mido's chests (#1635 step 7): the first is queued and the "
      "player quits through the console's reset, reloads through the real file select, and the drain must give it "
      "once; the second is recorded in Mido's House and the player quits there without saving, reloads, and it must "
      "come back open and never be given again; after the round trip Majora's Mask has redeemed each exactly once",
      INT_TEST_GAMEPLAY_ROUNDTRIP, GAME_OOT, GP_VARIANT_FOREIGN_HOLD_QUIT },
    { "int-mm-warp-song-minuet",
      "The paired first crossing with Majora's Mask's Minuet of Forest rule on (#1169 XW13): in South Clock Town, once "
      "the arrival's starting checks are paid out, Link takes the Ocarina of Time out from C-down and plays the Minuet "
      "through MM's test input seam; the song is matched, 'You played' shows, the warp prompt offers OK, and OK arms "
      "the one-shot target (MM, this entrance, OoT, Minuet's pad, the warp-song kind); OoT must then arrive as a "
      "child at the destination frozen in the creation's warp-song record, restored, with the switch spent",
      INT_TEST_GAMEPLAY_ROUNDTRIP, GAME_OOT, GP_VARIANT_MM_WARP_SONG_MINUET },
    { "int-mm-warp-song-minuet-shared",
      "int-mm-warp-song-minuet with the Shared Minuet of Forest on too (#1169 XW14): OoT is given its own Minuet "
      "before the Happy Mask Shop door and the MM drive gives nothing; at PREPARE MM's arrival apply must have given "
      "MM its Minuet through the shared family (the apply's give record, not a starting-check payout), and the "
      "Minuet is then played in Majora's Mask and crosses to Ocarina of Time as in the unshared row, OoT's own "
      "Minuet still held at the arrival",
      INT_TEST_GAMEPLAY_ROUNDTRIP, GAME_OOT, GP_VARIANT_MM_WARP_SONG_MINUET_SHARED },
    { "int-mm-shared-sun-saria",
      "int-mm-warp-song-minuet with the Shared Sun's Song and the Shared Saria's Song frozen on (#1587, the in-game "
      "rows of stages T and A; the hidden rules through the test reveal): OoT is given its own two songs before the "
      "Happy Mask Shop door and MM's arrival apply must give both; in South Clock Town the Sun's Song is played, its "
      "played text reads 'You played the Sun's Song!' in 0x1B78's box, and the speed-up runs the clock past 18:00 and "
      "puts the time speed back; Saria's Song is played and ends with no 0x1B95 redirect and no restricted mode, still "
      "owned, its played text reading 'You played Saria's Song!' in 0x1B78's box (stage S), no Saria's Song fanfare "
      "and its tune on the sub-BGM player after the text closes; then the Minuet crosses as in the unshared row, OoT "
      "still holding both songs at the arrival",
      INT_TEST_GAMEPLAY_ROUNDTRIP, GAME_OOT, GP_VARIANT_MM_SHARED_SUN_SARIA },
    { "int-mm-shuffle-ocarina",
      "The paired first crossing with Majora's Mask's Shuffle Ocarina on and Moon Crash Behavior on Last Save "
      "(#1671 B2): the first MM arrival holds the Song of Time and no ocarina, its clock runs at the scene's speed "
      "(not the first cycle's 5), Termina Field is not emptied and the frozen moon crash is New Cycle; on Day 3 "
      "midnight in North Clock Town no festival warp fires, and the moon falling at 6:00 starts a new cycle that "
      "keeps the file's progress and its frozen Last Save byte",
      INT_TEST_GAMEPLAY_ROUNDTRIP, GAME_OOT, GP_VARIANT_MM_SHUFFLE_OCARINA },
    { "int-crossing-refused",
      "With MM's game or port archive set aside (CMake/CheckCrossingRefused.cmake): debug save outside the Happy "
      "Mask Shop, walk into the door, verify the crossing is refused while OoT is still in its frame loop and Link "
      "plays on outside the door; then a switch request that leaves the loop is refused by main and OoT comes back "
      "through its suspend/resume contract (#954)",
      INT_TEST_CROSSING_REFUSED, GAME_OOT },
    { "int-crossing-refused-mm",
      "With oot.o2r set aside (CMake/CheckCrossingRefused.cmake), MM boots first: MM's debug save outside the Clock "
      "Tower, walk into its door, verify the crossing is refused while MM is still in its frame loop and Link plays "
      "on in South Clock Town; then a switch request that leaves the loop is refused by main and MM comes back "
      "through its suspend/resume contract with its save (#954)",
      INT_TEST_CROSSING_REFUSED_MM, GAME_MM },
    { "int-mm-moon-crash-cycle",
      "MM boots on its debug save outside the Clock Tower, the file is marked New Cycle (OoTMM's moonCrash 'cycle'), "
      "and the moon falls: no frame plays in Termina Field or the Fire Wall (the cutscene skip and the reset each log "
      "once, #1789), and the first scene after the fade, the Clock Tower interior, must be a NEW cycle (one more "
      "three-day reset, the cycle's Deku record cleared) at the Dawn of the First Day with the mask, the bottle and "
      "the song kept (#1069)",
      INT_TEST_MM_MOON_CRASH_CYCLE, GAME_MM },
    { nullptr, nullptr, INT_TEST_NONE, GAME_NONE } // Sentinel
};

TestResult RunSingleTest(const char* name) {
    for (int i = 0; gTests[i].name != nullptr; i++) {
        if (strcmp(gTests[i].name, name) == 0) {
            return gTests[i].runFunc();
        }
    }
    printf("[TEST] ERROR: Unknown test '%s'\n", name);
    return TEST_ERROR;
}

} // anonymous namespace

// ============================================================================
// Public API
// ============================================================================

extern "C" {

int TestRunner_Run(const char* testName) {
    sTestMode = true;

    printf("=== RedShip Test Runner ===\n\n");

    if (strcmp(testName, "list") == 0) {
        TestRunner_ListTests();
        return 0;
    }

    // `--test all-skips` prints the rows `--test all` skips, through the very
    // condition below, and runs nothing. TestRegistrationComplete reads it (#1465):
    // every rando-label CTest row must be on this list or be declared
    // redship_test_not_generating(), so a new generation row that is missed here
    // fails registration by name instead of poisoning a later row in AllTests.
    const bool listSkipsOnly = strcmp(testName, "all-skips") == 0;
    if (strcmp(testName, "all") == 0 || listSkipsOnly) {
        int failures = 0;
        int passed = 0;
        int skipped = 0;
        int total = 0;

        if (listSkipsOnly) {
            printf("Skipped by --test all:\n");
        }
        for (int i = 0; gTests[i].name != nullptr; i++) {
            // rando-gen / rando-determinism need a display (Fast3dWindow
            // bring-up) and the RSBS_DISABLE_OTR_INIT environment; they run as
            // their own CTests ("rando" label, under xvfb-run) rather than in
            // this display-free suite, where they would hang the 60s timeout.
            if (strcmp(gTests[i].name, "rando-gen") == 0 || strcmp(gTests[i].name, "rando-gen-full-init") == 0 ||
                strcmp(gTests[i].name, "rando-determinism") == 0 ||
                strcmp(gTests[i].name, "rando-armed-caps-digest") == 0 ||
                strcmp(gTests[i].name, "rando-player-path-digest") == 0 ||
                strcmp(gTests[i].name, "seed-package-write") == 0 || strcmp(gTests[i].name, "seed-package-load") == 0 ||
                strcmp(gTests[i].name, "seed-package-cvars-frozen") == 0 ||
                strcmp(gTests[i].name, "song-pool-creation-agrees") == 0 ||
                strcmp(gTests[i].name, "song-pool-over-capacity") == 0 ||
                strcmp(gTests[i].name, "seed-package-golden-write") == 0 ||
                strcmp(gTests[i].name, "seed-package-golden-create") == 0 ||
                strcmp(gTests[i].name, "debug-seed-forced-placements") == 0 ||
                strcmp(gTests[i].name, "rando-hint-validity") == 0 ||
                strcmp(gTests[i].name, "rando-hint-reload") == 0 ||
                strcmp(gTests[i].name, "rando-hint-crossgame") == 0 ||
                strcmp(gTests[i].name, "crossgame-frame-interpolation") == 0 ||
                strcmp(gTests[i].name, "mm-rando-gen") == 0 || strcmp(gTests[i].name, "mm-pair-switch-entry") == 0 ||
                strcmp(gTests[i].name, "mm-paired-start") == 0 ||
                strcmp(gTests[i].name, "mm-paired-start-shuffle-ocarina") == 0 ||
                strcmp(gTests[i].name, "mm-paired-start-shared-song-time") == 0 ||
                strcmp(gTests[i].name, "mm-paired-attempt") == 0 ||
                strcmp(gTests[i].name, "mm-paired-exhaustion") == 0 ||
                strcmp(gTests[i].name, "mm-round-budget-host-scale") == 0 ||
                strcmp(gTests[i].name, "mm-golden-seeds-round-budget") == 0 ||
                strcmp(gTests[i].name, "mm-reload-arm-state") == 0 ||
                strcmp(gTests[i].name, "mm-moon-crash-arm-state") == 0 ||
                strcmp(gTests[i].name, "mm-owl-save-arm-state") == 0 ||
                strcmp(gTests[i].name, "combo-creation-event") == 0 ||
                strcmp(gTests[i].name, "mm-trick-gbt-gate") == 0 || strcmp(gTests[i].name, "mm-trick-bindings") == 0 ||
                strcmp(gTests[i].name, "mm-combo-logic-engine") == 0 ||
                strcmp(gTests[i].name, "combo-logic-measure") == 0 ||
                strcmp(gTests[i].name, "combo-logic-multiplicity") == 0 ||
                strcmp(gTests[i].name, "combo-logic-monotonicity") == 0 ||
                strcmp(gTests[i].name, "rando-triforce-hunt-win") == 0 ||
                strcmp(gTests[i].name, "rando-combo-hunt-own-mode") == 0 ||
                strcmp(gTests[i].name, "paired-triforce-bag") == 0 ||
                strcmp(gTests[i].name, "rando-mask-quest-paired") == 0 ||
                strcmp(gTests[i].name, "tracker-availability-arrival") == 0 ||
                strcmp(gTests[i].name, "mm-tracker-in-logic-arrival") == 0 ||
                strcmp(gTests[i].name, "mm-enemy-drop-instances") == 0 ||
                strcmp(gTests[i].name, "mm-check-instances-per-id") == 0 ||
                strcmp(gTests[i].name, "tracker-fill-superset") == 0 ||
                strcmp(gTests[i].name, "tracker-oot-panel-list") == 0 ||
                strcmp(gTests[i].name, "oot-logic-gates") == 0 ||
                strcmp(gTests[i].name, "oot-spoiler-json-sections") == 0 ||
                strcmp(gTests[i].name, "oot-item-tracker-gated-sections") == 0 ||
                strcmp(gTests[i].name, "oot-tracker-name-entry-1917") == 0 ||
                strcmp(gTests[i].name, "mm-logic-gates") == 0 || strcmp(gTests[i].name, "mm-time-edges") == 0 ||
                strcmp(gTests[i].name, "oot-masks-mm-logic") == 0 ||
                strcmp(gTests[i].name, "mm-fortress-evade-gerudo") == 0 ||
                strcmp(gTests[i].name, "mm-child-wallet-logic") == 0 ||
                strcmp(gTests[i].name, "mm-child-wallet-world") == 0 ||
                strcmp(gTests[i].name, "shared-child-wallet-world") == 0 ||
                strcmp(gTests[i].name, "mm-start-child-wallet-world") == 0 ||
                strcmp(gTests[i].name, "mm-tycoon-wallet-world") == 0 ||
                strcmp(gTests[i].name, "shared-bombchu-bag-world") == 0 ||
                strcmp(gTests[i].name, "oot-tycoon-start-wallet-world") == 0 ||
                strcmp(gTests[i].name, "shared-wallet-tycoon-plentiful-world") == 0 ||
                strcmp(gTests[i].name, "oot-masks-mm-pool") == 0 ||
                // #1569: each CTest row is its own process, so the first thing it reads is the static-init state;
                // under `--test all`, FmResetAll clears sOwnedSources[GAME_MM] in-process.
                strcmp(gTests[i].name, "oot-masks-mm-owned-source") == 0 ||
                strcmp(gTests[i].name, "mm-warp-travel-edges") == 0 ||
                strcmp(gTests[i].name, "combo-warp-travel-rounds") == 0 ||
                strcmp(gTests[i].name, "combo-warp-song-world") == 0 ||
                strcmp(gTests[i].name, "rando-goal-gate-defaults") == 0 ||
                strncmp(gTests[i].name, "rando-preset-world-", 19) == 0 ||
                strcmp(gTests[i].name, "combo-logic-bag-composition") == 0 ||
                strcmp(gTests[i].name, "oot-plentiful-progressive") == 0 ||
                strcmp(gTests[i].name, "combo-single-bag") == 0 || strcmp(gTests[i].name, "shared-lens-bag") == 0 ||
                strcmp(gTests[i].name, "shared-songs-bag") == 0 || strcmp(gTests[i].name, "shared-arrows-bag") == 0 ||
                strcmp(gTests[i].name, "shared-masks-bag") == 0 ||
                strncmp(gTests[i].name, "shared-songs-one-copy-", 22) == 0 ||
                strncmp(gTests[i].name, "shared-warp-songs-one-copy-", 27) == 0 ||
                strncmp(gTests[i].name, "shared-sun-saria-one-copy-", 26) == 0 ||
                strncmp(gTests[i].name, "unshared-mm-song-", 17) == 0 ||
                strcmp(gTests[i].name, "shared-warp-songs-edges") == 0 ||
                strcmp(gTests[i].name, "mm-placement-confined-world") == 0 ||
                strcmp(gTests[i].name, "mm-placement-default-world") == 0 ||
                strcmp(gTests[i].name, "mm-placement-anywhere-world") == 0 ||
                strcmp(gTests[i].name, "combo-crossing-views-world") == 0 ||
                strcmp(gTests[i].name, "combo-item-view-new-file") == 0 ||
                strcmp(gTests[i].name, "oot-debug-save-flags") == 0 ||
                strcmp(gTests[i].name, "oot-file-select-hide-quests") == 0 ||
                strcmp(gTests[i].name, "mm-creation-new-file-world") == 0 ||
                // Also skipped for a second reason: it is a diagnostic whose
                // intended outcome on a bad id is a process abort, so it must never
                // run inside a suite whose result is a pass/fail count.
                strcmp(gTests[i].name, "combo-logic-give-probe") == 0 ||
                strcmp(gTests[i].name, "rando-entrance-pin") == 0 ||
                strcmp(gTests[i].name, "oot-playthrough-paring") == 0 ||
                strcmp(gTests[i].name, "rando-shop-crossings-mm") == 0 ||
                strcmp(gTests[i].name, "rando-one-off-obtainability") == 0 ||
                strcmp(gTests[i].name, "rando-static-hint-order") == 0 ||
                strcmp(gTests[i].name, "oot-logic-export") == 0 ||
                strcmp(gTests[i].name, "rando-settings-fold-excludes") == 0 ||
                strcmp(gTests[i].name, "combo-identity-display-world") == 0 ||
                strcmp(gTests[i].name, "scrub-text-hint-setting") == 0 ||
                strcmp(gTests[i].name, "oot-merchant-text-fixes") == 0 ||
                strcmp(gTests[i].name, "map-compass-text") == 0 || strcmp(gTests[i].name, "bombchu-drop-rule") == 0 ||
                strcmp(gTests[i].name, "master-sword-respawn") == 0 ||
                strcmp(gTests[i].name, "oot-trick-text-1746") == 0 ||
                strcmp(gTests[i].name, "oot-trick-name-tags") == 0 ||
                strcmp(gTests[i].name, "oot-grass-names-1746") == 0 ||
                strcmp(gTests[i].name, "oot-warnings-tail-1746") == 0 ||
                strcmp(gTests[i].name, "rando-warp-arrival") == 0 || strcmp(gTests[i].name, "rando-grotto-void") == 0 ||
                strcmp(gTests[i].name, "shuffled-fairy-no-heal") == 0 ||
                strcmp(gTests[i].name, "shuffled-fairy-bottle-guard") == 0 ||
                strcmp(gTests[i].name, "shuffled-fairy-exists") == 0 ||
                strcmp(gTests[i].name, "oot-butterfly-fairy-shuffle") == 0 ||
                strcmp(gTests[i].name, "oot-butterfly-fairy-hooks") == 0 ||
                strcmp(gTests[i].name, "oot-time-travel-sword") == 0 ||
                strcmp(gTests[i].name, "oot-early-granny-shop") == 0 ||
                strcmp(gTests[i].name, "oot-swordless-epona-items") == 0 ||
                strcmp(gTests[i].name, "oot-links-pocket-reward") == 0 ||
                strcmp(gTests[i].name, "oot-chest-game-shuffle") == 0 ||
                strcmp(gTests[i].name, "oot-shuffle-silver") == 0 ||
                strcmp(gTests[i].name, "oot-chest-silver-paired") == 0 ||
                strcmp(gTests[i].name, "oot-shuffle-wonder-items") == 0 ||
                strcmp(gTests[i].name, "oot-wonder-items-paired") == 0 ||
                strcmp(gTests[i].name, "oot-shuffle-ice") == 0 || strcmp(gTests[i].name, "oot-ice-paired") == 0 ||
                strcmp(gTests[i].name, "oot-rocks-paired") == 0 ||
                strcmp(gTests[i].name, "critical-renewables-world") == 0 ||
                // #1169 XW4's two generation rows. Like every row above, a real
                // generation leaves its world alive for the rest of the process
                // (Rando_HeadlessSeedTest hands the heap Rando::Context to
                // Rando::Settings), so a later ROM-free row that needs no heap
                // world (combo-crossing-views' .redsave leg, combo-tracker-view's
                // never-booted leg) would read it.
                strcmp(gTests[i].name, "oot-soaring-pooled-only-when-rule-on") == 0 ||
                strcmp(gTests[i].name, "song-locations-overflow-refused") == 0 ||
                // #1542 S3's two generation rows, for the same reason.
                strcmp(gTests[i].name, "song-pool-union-world") == 0 ||
                strcmp(gTests[i].name, "song-pool-anywhere-unconfined") == 0 ||
                strcmp(gTests[i].name, "song-pool-crosses-both-ways") == 0 ||
                strcmp(gTests[i].name, "song-pool-pocket-advancement") == 0 ||
                strcmp(gTests[i].name, "song-pool-all-locations") == 0 ||
                strcmp(gTests[i].name, "song-pool-crossed-hints") == 0 ||
                // #1169 XW5's generation row: like every row above, a real
                // generation leaves its world alive for the rest of the process.
                strcmp(gTests[i].name, "mm-warp-songs-pooled-only-when-rule-on") == 0 ||
                // #1169 XW7's generation row, for the same reason.
                strcmp(gTests[i].name, "oot-warp-song-record") == 0 ||
                strcmp(gTests[i].name, "mm-hint-sources-world") == 0 ||
                // #1600 step 4: OTRGlobals' randomizer context, as oot-time-travel-sword.
                strcmp(gTests[i].name, "oot-host-contract-sweep") == 0 ||
                strcmp(gTests[i].name, "oot-host-reasons") == 0 ||
                // A window and soh.o2r, and a run of its own: the `ui` CTest label.
                strcmp(gTests[i].name, "ui-snapshot") == 0) {
                if (listSkipsOnly) {
                    printf("  %-20s skipped by --test all\n", gTests[i].name);
                    skipped++;
                    continue;
                }
                printf("\n--- Skipping: %s (needs display; runs as a %s-label CTest) ---\n", gTests[i].name,
                       strcmp(gTests[i].name, "ui-snapshot") == 0 ? "ui" : "rando");
                continue;
            }
            if (listSkipsOnly) {
                continue;
            }
            // mm-registrar-coverage used to be skipped here: it is the only row
            // that runs the real MM_Rando_Init, which is IRREVERSIBLE in-process
            // (the once-guard cannot be cleared), and mm-startup-restore's old
            // byte-exact tail assertion broke once RegisterSavingEnhancements'
            // live OnSaveLoad hook seeded shipSaveContext.lastTimeLog --
            // shipSaveContext was the LAST member of SaveContext, so the seed
            // overwrote the very tail byte that assertion pinned.
            //
            // #617 resolved that as a test bug, not a production one:
            // shipSaveContext is documented (z64save.h) as "values added by
            // 2S2H that aren't persisted to the save file", production zeroes
            // lastTimeLog in lockstep on every new-file/continue path
            // (z_sram_NES.c), and MM_Play_ConsumeStartupEntrance dispatching
            // OnSaveLoad after every restore is deliberate (#439). The tail
            // assertion is now byte-exact only up to (excluding) shipSaveContext,
            // plus a freshness check on lastTimeLog — both true whether or not
            // MM_Rando_Init has already run in this process, since
            // mm-startup-restore now brings its own seeder up (see
            // Test_MMStartupRestore / MM_StartupRestore_RunHeadless). Running
            // mm-registrar-coverage's real MM_Rando_Init here, ahead of it in
            // this array, matches real boot order and no longer costs anything.
            printf("\n--- Running: %s ---\n", gTests[i].name);
            TestResult result = gTests[i].runFunc();
            rsbs::test::ScratchDirs_EndRow(gTests[i].name, result == TEST_PASS || result == TEST_SKIP);
            total++;

            if (result == TEST_PASS) {
                passed++;
            } else if (result == TEST_SKIP) {
                // Environment-gated (e.g. zip-contention with no archive
                // mounted): counted and reported, never a failure.
                skipped++;
            } else if (result == TEST_FAIL || result == TEST_ERROR) {
                failures++;
            }
        }

        if (listSkipsOnly) {
            printf("\n%d row(s) skipped by --test all\n", skipped);
            return 0;
        }

        printf("\n=== Test Summary ===\n");
        printf("Total: %d, Passed: %d, Skipped: %d, Failed: %d\n", total, passed, skipped, failures);

        return failures;
    }

    // `--test a,b,c`: the named rows back to back in THIS process, in the order
    // given, each followed by its scratch directories' end-of-row sweep -- what
    // `--test all` does, for a chosen few. A row that fails does not stop the
    // rest. The exit code is 0 only if every row passed or skipped.
    if (strchr(testName, ',') != nullptr) {
        int listFailures = 0;
        const std::string list(testName);
        size_t from = 0;
        while (from <= list.size()) {
            const size_t comma = list.find(',', from);
            const std::string name = list.substr(from, comma == std::string::npos ? std::string::npos : comma - from);
            from = comma == std::string::npos ? list.size() + 1 : comma + 1;
            if (name.empty()) {
                continue;
            }
            printf("\n--- Running: %s ---\n", name.c_str());
            const TestResult one = RunSingleTest(name.c_str());
            rsbs::test::ScratchDirs_EndRow(name.c_str(), one == TEST_PASS || one == TEST_SKIP);
            if (one != TEST_PASS && one != TEST_SKIP) {
                listFailures++;
            }
        }
        printf("\n=== Test Summary ===\nFailed: %d\n", listFailures);
        return listFailures == 0 ? 0 : 1;
    }

    // Run single test
    TestResult result = RunSingleTest(testName);
    // #926: the row's scratch directories go when it passed, stay when it did not.
    rsbs::test::ScratchDirs_EndRow(testName, result == TEST_PASS || result == TEST_SKIP);
    // Whether this row's window (if it had one) holds the keyboard as the row
    // ends: one [FOCUS] line per row, so a tier log answers "did anything steal
    // focus" row by row (lane F1). Report only; the lock is the
    // test-window-no-activation row.
    TestWindowFocus_Probe(testName);
    TestWindowFocus_AudioProbe(testName);
    if (result == TEST_SKIP) {
        // Rows that can self-skip declare SKIP_RETURN_CODE 77 in
        // CMake/SingleExecutable.cmake, so ctest reports "Skipped" rather than
        // a false red (the netplay-relay job re-runs the redship label
        // archive-less as a control; see Test_ZipContention).
        return 77;
    }
    return (result == TEST_PASS) ? 0 : 1;
}

void TestRunner_ListTests(void) {
    printf("Available unit tests (--test <name>):\n\n");
    for (int i = 0; gTests[i].name != nullptr; i++) {
        printf("  %-20s %s\n", gTests[i].name, gTests[i].description);
    }
    printf("\nSpecial commands:\n");
    printf("  %-20s Run all unit tests\n", "all");
    printf("  %-20s Show this list\n", "list");
    printf("  %-20s List the rows `all` skips (#1465)\n", "all-skips");

    printf("\nIntegration tests (--integration-test <name>):\n");
    printf("  (These tests actually boot the game - requires display/Xvfb)\n\n");
    for (int i = 0; gIntegrationTests[i].name != nullptr; i++) {
        printf("  %-20s %s\n", gIntegrationTests[i].name, gIntegrationTests[i].description);
    }
}

const char* TestRunner_ParseArgs(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--test") == 0 && i + 1 < argc) {
            return argv[i + 1];
        }
        // Also support --test=name syntax
        if (strncmp(argv[i], "--test=", 7) == 0) {
            return argv[i] + 7;
        }
    }
    return nullptr;
}

void TestRunner_SignalBootComplete(GameId game) {
    if (game == sTargetGame) {
        sBootComplete = true;
        printf("[TEST] Boot complete signaled for %s\n", Game_ToString(game));

        // Also signal through integration test hooks if active
        if (sIntegrationTestMode) {
            IntegrationTest_SignalBootComplete(game, "TestRunner_SignalBootComplete");
        }
    }
}

bool TestRunner_IsTestMode(void) {
    return sTestMode;
}

GameId TestRunner_GetTargetGame(void) {
    return sTargetGame;
}

// ============================================================================
// Integration Test API
// ============================================================================

const char* TestRunner_ParseIntegrationArgs(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--integration-test") == 0 && i + 1 < argc) {
            return argv[i + 1];
        }
        // Also support --integration-test=name syntax
        if (strncmp(argv[i], "--integration-test=", 19) == 0) {
            return argv[i] + 19;
        }
    }
    return nullptr;
}

bool TestRunner_SetupIntegrationTest(const char* testName) {
    // Find the integration test
    for (int i = 0; gIntegrationTests[i].name != nullptr; i++) {
        if (strcmp(gIntegrationTests[i].name, testName) == 0) {
            sIntegrationTestMode = true;
            sTestMode = true;
            sTargetGame = gIntegrationTests[i].targetGame;
            sIntegrationTestName = testName;
            sBootComplete = false;

            // Set up integration test hooks
            IntegrationTest_SetMode(gIntegrationTests[i].mode);
            if (gIntegrationTests[i].mode == INT_TEST_GAMEPLAY_ROUNDTRIP) {
                IntegrationTest_SetGameplayVariant(gIntegrationTests[i].gameplayVariant);
            }
            // The wall-clock watchdog thread (#793): from here until the
            // verdict, a stall with no frame or stage progress fails the run
            // with its stage instead of reaching the CTest timeout.
            IntegrationTest_WatchdogStart();

            printf("[INT-TEST] Setting up integration test: %s\n", testName);
            printf("[INT-TEST] Target game: %s\n", Game_ToString(sTargetGame));

            return true;
        }
    }

    printf("[INT-TEST] ERROR: Unknown integration test '%s'\n", testName);
    TestRunner_ListTests();
    return false;
}

bool TestRunner_IsIntegrationTestMode(void) {
    return sIntegrationTestMode;
}

GameId TestRunner_GetIntegrationTestGame(void) {
    if (!sIntegrationTestMode) {
        return GAME_NONE;
    }
    return sTargetGame;
}

int TestRunner_GetIntegrationTestResult(void) {
    if (!sIntegrationTestMode) {
        return 1; // Error - not in integration test mode
    }

    bool passed = IntegrationTest_BootPassed();
    // RSBS_PFC_DIVERGE=1 (#804): put the three keys it moved back to unset, pass
    // or fail, so the config stays as the shipped-defaults check found it.
    IntegrationTest_PairedDivergeCleanup();
    // int-soaring-to-owl (#1169 XW6) and int-mm-warp-song-minuet (#1169 XW13): the
    // keys they set in memory go back, MM's test buttons are cleared and the hidden
    // rules are hidden again, pass or fail.
    IntegrationTest_SoaringCleanup();
    // The paired row's stderr tee (a no-op for every other row): drain it and
    // put fd 2 back before the process _Exit()s, so no line is lost in the pipe.
    IntegrationTest_StderrCaptureStop();
    IntegrationTest_WatchdogReport();
    printf("\n=== Integration Test Result ===\n");
    printf("Test: %s\n", sIntegrationTestName);
    printf("Result: %s\n", passed ? "PASS" : "FAIL");

    return passed ? 0 : 1;
}

} // extern "C"
