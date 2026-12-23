# CMake/SingleExecutable.cmake
# Single executable architecture for RedShip
#
# This module configures the build to produce a single `redship` executable
# that contains both OoT and MM compiled as object libraries with namespaced
# symbols (OoT_* and MM_*).

if(NOT SINGLE_EXECUTABLE_BUILD)
    return()
endif()

message(STATUS "=== Single Executable Architecture Enabled ===")

# ============================================================================
# Common sources for the single executable
# ============================================================================

set(REDSHIP_COMMON_SOURCES
    ${CMAKE_SOURCE_DIR}/src/common/game.c
    # The version a person sees (#880): window title and --version
    ${CMAKE_SOURCE_DIR}/src/common/rsbs_version.c
    ${CMAKE_SOURCE_DIR}/src/common/archive_check.cpp
    # #604: the boot-time output comparison of OoT's and MM's 'OARR' Array
    # readers (called from rsbs/src/main.cpp before anything can draw)
    ${CMAKE_SOURCE_DIR}/src/common/array_reader_agreement.cpp
    # Unattended-safe crash handling: replaces libultraship's modal crash
    # dialog with stderr + immediate non-zero exit on headless runs (#388)
    ${CMAKE_SOURCE_DIR}/src/common/headless_crash.cpp
    # Bundled ZAPD subprocess driver shared by both games' in-app extraction (#325)
    ${CMAKE_SOURCE_DIR}/src/common/zapd_subprocess.cpp
    ${CMAKE_SOURCE_DIR}/src/common/context.cpp
    ${CMAKE_SOURCE_DIR}/src/common/switch.cpp
    # Cross-game shared-item producers/consumers over gComboCtx.sharedItemsTagged
    # (ADR 0002, Lane A1) — read/written by both games' suspend + consumption hooks
    ${CMAKE_SOURCE_DIR}/src/common/shared_items.c
    # Shared cross-game RESOURCES over gComboCtx.sharedResources (#525) — one
    # quantity spanning both games (rupees, wallet tier, hearts, current health,
    # double defense), harvested at each game's suspend and applied at its
    # startup entrance. Distinct from shared_items.c: that carries one-way
    # single-use crossings, this carries a continuously shared value.
    ${CMAKE_SOURCE_DIR}/src/common/shared_resources.c
    # Foreign-item placement table over gComboCtx.foreignPlacements (Lane C1,
    # #392) — written by MM's paired-world generation, read by MM's give path
    # and both spoiler surfaces; the pinned pool itself is OoT-side
    # (soh/Enhancements/randomizer/ForeignItemsSingleExe.cpp)
    ${CMAKE_SOURCE_DIR}/src/common/foreign_items.c
    # Read-only view model over those placements (#496) — the in-game answer to
    # "which MM check hosts which OoT item, and has it been collected", so the
    # spoiler stops being a JSON path the operator has to be told
    ${CMAKE_SOURCE_DIR}/src/common/combo_spoiler_view.c
    # The one shared hint AREA vocabulary (#575 H1): origin-tagged {game, area},
    # English names, and the per-game check-to-area adapters each game registers
    ${CMAKE_SOURCE_DIR}/src/common/combo_area.c
    # The window that renders it — the first common-owned Gui element (ADR 0008)
    ${CMAKE_SOURCE_DIR}/src/common/ComboSpoilerWindow.cpp
    # Combo tracker (#458): both games' check progress through per-game
    # adapters — MM's frozen shadow via a registered offset descriptor, OoT's
    # suspended heap via a registered accessor vtable — staleness-labelled,
    # plus the window that renders it
    ${CMAKE_SOURCE_DIR}/src/common/combo_tracker_view.c
    ${CMAKE_SOURCE_DIR}/src/common/combo_item_view.c
    ${CMAKE_SOURCE_DIR}/src/common/ComboTrackerWindow.cpp
    # The combined Hint Tracker (#1475 lane H2): both games' hints in SoH's window
    ${CMAKE_SOURCE_DIR}/src/common/ComboHintTrackerWindow.cpp
    # The unified Item Tracker overlay over combo_item_view (#458 U2)
    ${CMAKE_SOURCE_DIR}/src/common/ComboItemTrackerWindow.cpp
    # MM randomizer options: the registry + value accessors over the descriptor
    # table MM publishes (#497 step 4, #499), and the pane that draws it. The
    # pane is common-owned because it must be reachable while OoT is running —
    # the paired MM profile snapshots at MM's arrival and is never regenerated
    ${CMAKE_SOURCE_DIR}/src/common/combo_mm_options_view.c
    # MM's per-trick table, same seam one id space over (#578 part 1). Separate
    # from the option registry because MMRT_* is a different id space indexing a
    # different save array, and the MMRandoOptions lock asserts the option
    # descriptor set covers RandoOptionId exactly.
    ${CMAKE_SOURCE_DIR}/src/common/combo_mm_tricks_view.c
    ${CMAKE_SOURCE_DIR}/src/common/combo_mm_options_page.c
    # MM's excluded-check list for Randomizer > MM Locations (#1101 lane R3):
    # the same seam a third time, over MM's check table.
    ${CMAKE_SOURCE_DIR}/src/common/combo_mm_locations_view.c
    # The combo_ui seam (UI parity M6): the table our common-owned panes draw
    # through, SoH's disabled-tooltip composer, the snapshot harness's rect
    # recorder, and the raw-ImGui fallback. SoH's implementation is
    # games/oot/soh/SohGui/ComboUiSoh.cpp (soh_port, by GLOB).
    ${CMAKE_SOURCE_DIR}/src/common/combo_ui.cpp
    # The tier-4 combo settings (ADR 0011 increment 2): the five gCombo.Rando.*
    # keys' authoring surface — the one reader the resolver uses and the one
    # writer pair that refuses once the record is frozen — and the pane that
    # renders it. C++ because the CVar store hangs off the Ship::Context
    # singleton and the read must be guarded on its existence.
    ${CMAKE_SOURCE_DIR}/src/common/combo_settings_view.cpp
    ${CMAKE_SOURCE_DIR}/src/common/ComboSettingsWindow.cpp
    # The paired half of a preset's Rando Settings block (#1368): MM's options,
    # trap types, tricks and excluded checks and the Cross-Game rules, captured
    # beside gRandoSettings and applied through each key's own writer.
    ${CMAKE_SOURCE_DIR}/src/common/combo_preset_profile.cpp
    # The combo-logic coordinator (ADR 0010 increment 3, #645; O4 = composition):
    # the union bag, the two origin-keyed placement tables and the round loop,
    # over a registered per-game engine vtable. Game-header-free like
    # foreign_items.c, and NOT wired into any production path at this commit —
    # no shipping TU registers an engine, so the coordinator is reachable only
    # from its own locks.
    ${CMAKE_SOURCE_DIR}/src/common/combo_logic.c
    # ADR 0010 O7: the cross-game placement store (which hosts of each game hold
    # an item of the other) and its .redsave v3 Tier-4 codec. Game-header-free.
    ${CMAKE_SOURCE_DIR}/src/common/crossing_store.c
    ${CMAKE_SOURCE_DIR}/src/common/entrance.cpp
    # Per-game registry of the user mod archives each port mounted (#593), so
    # the base-archive re-add on every cross-game switch can put them back on
    # top instead of silently revoking every mod override
    ${CMAKE_SOURCE_DIR}/src/common/mod_archives.cpp
    ${CMAKE_SOURCE_DIR}/src/common/test_runner.cpp
    ${CMAKE_SOURCE_DIR}/src/common/integration_test_hooks.cpp
    # Unified SaveContext storage for both games
    ${CMAKE_SOURCE_DIR}/src/common/unified_save.c
    # Unified cross-game save file (.redsave) — Phase 2 T6 (#35)
    ${CMAKE_SOURCE_DIR}/src/common/save.cpp
    # SharedGraphics for cross-game graphics context sharing
    ${CMAKE_SOURCE_DIR}/src/common/SharedGraphics.cpp
    # MM stubs and aliases for single-exe mode
    ${CMAKE_SOURCE_DIR}/src/common/mm_stubs.c
    ${CMAKE_SOURCE_DIR}/src/common/mm_stubs.cpp
    ${CMAKE_SOURCE_DIR}/src/common/game_lifecycle.c
    # The creation event's FILL BUDGET and PROGRESS SURFACE (#582's operator
    # decision; ADR 0010 increment 2). Host-speed calibration, the floor (60 s
    # since 2026-10-28; #582 ruled ~30 s)
    # and the phase channel the creation seam reports into. APPENDED, never
    # reordered.
    ${CMAKE_SOURCE_DIR}/src/common/gen_budget.c
    # The ON-SCREEN creation-progress surface's state machine (#582). The
    # presentation half lives in games/oot/soh/SohGui/CreationProgressOverlay.cpp;
    # this half is game-header-free C so a headless row can drive it. APPENDED,
    # never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/gen_progress_overlay.c
    # The combo triforce hunt (ADR 0010 answer O10): the frozen record, the
    # arming gate of the one shared piece count, and the win decision both
    # ports' piece-give arms call. Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/triforce_hunt.c
    # The UI snapshot harness's pixel half: RGBA buffer, libpng writer, stb
    # decoder, FNV-1a 64 and the composites. Game-header-free C; the capture half
    # is games/oot/soh/soh_ui_snapshot.cpp. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/ui_snapshot_image.c
    # In-process frame capture for playtest evidence (#843): env-gated, OpenGL
    # only; reads the window's back buffer inside the frame and writes it with
    # ui_snapshot_image.c's PNG writer. Reached from both games' graph.c.
    ${CMAKE_SOURCE_DIR}/src/common/frame_capture.cpp
    # Per-process scratch directories for the test rows that write files, and
    # the concurrent-copies driver of their lock (#926). Test tooling only.
    ${CMAKE_SOURCE_DIR}/src/common/test_scratch.cpp
    # A private working directory per CTest row (RSBS_TEST_HOME), so rows can
    # run side by side under ctest -j (#1692). Test tooling only.
    ${CMAKE_SOURCE_DIR}/src/common/test_home.cpp
    # The single-bag fill AT THE CREATION EVENT (ADR 0010 increment 3, D3/D5;
    # #645 lane K11): the coordinator's one production caller. Game-header-free.
    # APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/combo_single_bag.c
    # Majora's Mask's enabled mod set (#706): which mods/mm archives MM mounts and
    # in what order, read by MM's mount and the Combo > MM Mods page. Game-header-
    # free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/mm_mod_set.cpp
    # A foreign item's icon inside the host's get-item textbox (#607): the
    # registry each ORIGIN game answers through. Game-header-free. APPENDED,
    # never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/foreign_textbox_icon.c
    # A foreign item's get-item MODEL (#577 M2): the descriptor registry each
    # ORIGIN game answers through, and the host-native mapping seam for object
    # directories both archives carry. Game-header-free.
    ${CMAKE_SOURCE_DIR}/src/common/foreign_model.c
    # Wearing the other game's masks (#977): the worn-mask id space both saves
    # persist, the curated worn models and icons, and the equip rules. Game-header-free.
    ${CMAKE_SOURCE_DIR}/src/common/foreign_masks.c
    # The curated cross-game archives those models are drawn from, generated on
    # the player's machine (#806): a C++ port of scripts/make_redship_otr.py's
    # rules over the embedded assets/crossgame/manifest.txt, run at boot.
    # Game-header-free.
    ${CMAKE_SOURCE_DIR}/src/common/curated_archives.cpp
    # The Combo > Save Files page's model: each .redsave slot's state in the
    # player's words (lane W5, 2026-09-28; it replaces the never-constructed
    # ComboMenuBar panel). Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/combo_save_files_view.cpp
    # #952: the pair's fingerprint and build beside the file select's seed
    # icons, and the paired seed string the panes print. Game-header-free.
    ${CMAKE_SOURCE_DIR}/src/common/combo_identity_display.cpp
    # The paired game's END under the frozen combo goal (#762, OoTMM parity):
    # the defeat record, the goal predicate and the decision both ports' ending
    # sites call. Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/combo_goal.c
    # The cross-game refusal toasts' one-line copy (#749's toast shape): the MM
    # emitter, the ui tier's toast pages and the width lock read the same
    # strings. Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/pairing_refusal_toast.c
    # Test windows never take keyboard focus (lane F1, #310): the SDL
    # no-activation hints main.cpp arms for --test / --integration-test, the
    # [FOCUS] probe each row prints, and the probe window its lock shows.
    # APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/test_window_focus.cpp
    # #1044: the seed package's container (one paired world frozen at Generate in
    # one shareable zip, written and read through libzip, linked below for the
    # curated archives). Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/seed_package.cpp
    # The otr-readd-releases-handle row's body (#1190), its own TU because
    # StormLib's header brings in <windows.h>. Test tooling only. APPENDED.
    ${CMAKE_SOURCE_DIR}/src/common/tests/test_otr_readd_releases_handle.cpp
    # The texture-cache-freed-node row's body (#1352), its own TU because
    # libultraship's fast/interpreter.h brings in the whole LUS GBI. Test
    # tooling only. APPENDED.
    ${CMAKE_SOURCE_DIR}/src/common/tests/test_texture_cache_freed_node.cpp
    # The lus-hardening row's body (#1384), its own TU because libultraship's
    # fast/interpreter.h brings in the whole LUS GBI. Test tooling only.
    # APPENDED.
    ${CMAKE_SOURCE_DIR}/src/common/tests/test_lus_hardening.cpp
    # OoTMM's critical-renewables rule under All Locations (#1443): each game's
    # renewable-host source, and the rule the coordinator and both games' own
    # passes apply. Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/critical_renewables.c
    # #1439: the pair-level Way of the Hero (OoTMM's `woth` hint bucket): the
    # required-set analysis the single-bag fill runs once the world is proved,
    # and the frozen area record Majora's Mask's stones read. Game-header-free.
    # APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/combo_woth.c
    # #1169 XW4: the cross-game warp songs' game-neutral item rules: how many
    # separate Songs of Soaring OoT pools, and OoTMM's "Not enough locations"
    # refusal when the restricted song pass has more songs than spots.
    # Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_items.c
    # #1542 D2: the pair's one songs setting: OoT's Shuffle Songs onto MM's, and
    # the creation capture MM's paired resolution reads. Game-header-free.
    ${CMAKE_SOURCE_DIR}/src/common/combo_song_pool.cpp
    # #1169 XW6: OoT's Song of Soaring to a Termina owl, the game-neutral half:
    # the note matcher, the gates, the chooser's answers, MM's owl table and the
    # owl-flag read over MM's frozen half. Game-header-free. APPENDED, never
    # reordered.
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_soaring.c
    # #1169 XW8: the Termina owl map OoT's Song of Soaring opens in its pause,
    # the game-neutral half: the picker, the route to the map or the fallback
    # chooser, the pause precondition and MM's page data and resource paths.
    # Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_soaring_map.c
    # #1475 (lane H1): the combined Hint Tracker's view model, Majora's Mask pane:
    # MM's hint sources, the read record in the combo save record and the masked
    # rows over the MM save the check tracker reads. Game-header-free. APPENDED,
    # never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/combo_hint_view.c
    # #1169 XW5: Ocarina of Time's six warp songs as Majora's Mask items: how many
    # copies MM pools under the frozen rules, their names, and the ownership byte
    # in ComboContext (ADR 0009 claim 21). Game-header-free. APPENDED, never
    # reordered.
    ${CMAKE_SOURCE_DIR}/src/common/warp_songs_mm.c
    # #1169 XW7: those six songs PLAYED in Majora's Mask: the note matcher, the
    # prompt's gates and texts, the En_Test7 params, the pad table, OoT's frozen
    # age and the creation's warp-song record (ADR 0009 claim 22).
    # Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/mm_warp_song_play.c
    # #1728: Majora's Mask's save and arrival rules under the file's frozen Moon
    # Crash Behavior: a New Cycle roof save comes back in South Clock Town, and
    # OoTMM's grace period on an arrival. Game-header-free.
    ${CMAKE_SOURCE_DIR}/src/common/mm_moon_crash_rules.c
    # #1169 XW11: the check trackers' cross-game warp-song travel facts, read from
    # the frozen world for a tracker-scoped second search. Game-header-free.
    # APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_tracker.c
    # #1169 XW10: the seven SHARED warp songs: each song's host game and whether
    # Link holds a song in a game under its shared rule (the players' readers).
    # Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_family.c
    # #1169 XW13: the pure half of IntMMWarpSongMinuet: MM's test input seam
    # (Combo_TestPad_Apply), the row's note schedule and its crossing decisions.
    # Game-header-free. APPENDED, never reordered.
    ${CMAKE_SOURCE_DIR}/src/common/mm_warp_song_drive.c
)

# Windows-specific: import thunks for libultraship compatibility
if(WIN32)
    list(APPEND REDSHIP_COMMON_SOURCES
        ${CMAKE_SOURCE_DIR}/src/common/shared_graphics_win.cpp
    )
endif()

# ============================================================================
# Netplay grant relay (ADR 0007, #460) — OFF by default, and OFF means ABSENT
#
# These sources are appended ONLY when RSBS_NETPLAY is ON. The default build
# therefore gains no translation unit and links no new symbol, which is the
# strongest verifiable form of "byte-unaffected" (byte-identical binaries are
# not reproducible across toolchain nondeterminism; "no new linked symbols" is
# checkable, and the netplay-default-off CI job checks it).
#
# No submodule and no transport library: the wire format is length-prefixed
# binary over plain TCP, so a small socket shim beats putting a dependency in
# every CI checkout for code that is inert by default (ADR 0006 §7).
# ============================================================================
if(RSBS_NETPLAY)
    message(STATUS "Netplay grant relay: ENABLED (experimental, ADR 0007)")
    list(APPEND REDSHIP_COMMON_SOURCES
        ${CMAKE_SOURCE_DIR}/src/common/netplay/relay_protocol.c
        ${CMAKE_SOURCE_DIR}/src/common/netplay/relay_client.c
    )
endif()

set(REDSHIP_COMMON_HEADERS
    ${CMAKE_SOURCE_DIR}/src/common/game.h
    ${CMAKE_SOURCE_DIR}/src/common/archive_check.h
    ${CMAKE_SOURCE_DIR}/src/common/headless_crash.h
    ${CMAKE_SOURCE_DIR}/src/common/zapd_subprocess.h
    ${CMAKE_SOURCE_DIR}/src/common/context.h
    ${CMAKE_SOURCE_DIR}/src/common/shared_items.h
    # Header for shared_resources.c above (#525)
    ${CMAKE_SOURCE_DIR}/src/common/shared_resources.h
    ${CMAKE_SOURCE_DIR}/src/common/foreign_items.h
    ${CMAKE_SOURCE_DIR}/src/common/foreign_textbox_icon.h
    ${CMAKE_SOURCE_DIR}/src/common/foreign_model.h
    ${CMAKE_SOURCE_DIR}/src/common/foreign_masks.h
    ${CMAKE_SOURCE_DIR}/src/common/curated_archives.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_spoiler_view.h
    ${CMAKE_SOURCE_DIR}/src/common/ComboSpoilerWindow.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_tracker_view.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_hint_view.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_item_view.h
    ${CMAKE_SOURCE_DIR}/src/common/ComboTrackerWindow.h
    ${CMAKE_SOURCE_DIR}/src/common/ComboHintTrackerWindow.h
    ${CMAKE_SOURCE_DIR}/src/common/ComboItemTrackerWindow.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_mm_options_view.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_mm_options_page.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_mm_hookshot_anywhere.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_settings_view.h
    ${CMAKE_SOURCE_DIR}/src/common/ComboSettingsWindow.h
    # Header for combo_logic.c above — it also carries the ENGINE CONTRACT the
    # two follow-on lanes implement (#645)
    ${CMAKE_SOURCE_DIR}/src/common/combo_logic.h
    ${CMAKE_SOURCE_DIR}/src/common/crossing_store.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_single_bag.h
    ${CMAKE_SOURCE_DIR}/src/common/combo_woth.h
    ${CMAKE_SOURCE_DIR}/src/common/entrance.h
    # Header for mod_archives.cpp above (#593)
    ${CMAKE_SOURCE_DIR}/src/common/mod_archives.h
    ${CMAKE_SOURCE_DIR}/src/common/test_runner.h
    ${CMAKE_SOURCE_DIR}/src/common/integration_test_hooks.h
    # Header for frame_capture.cpp above (#843)
    ${CMAKE_SOURCE_DIR}/src/common/frame_capture.h
    # Header for test_scratch.cpp above (#926)
    ${CMAKE_SOURCE_DIR}/src/common/test_scratch.h
    # Header for test_home.cpp above (#1692)
    ${CMAKE_SOURCE_DIR}/src/common/test_home.h
    ${CMAKE_SOURCE_DIR}/src/common/game_lifecycle.h
    ${CMAKE_SOURCE_DIR}/src/common/SharedGraphics.h
    ${CMAKE_SOURCE_DIR}/src/common/save.h
    # The cross-game CVar classification manifest (ADR 0003 + the
    # enhancement-classification inventory), consumed by OoT's version-7
    # config updater, the 2Ship importer, and the classification lock.
    ${CMAKE_SOURCE_DIR}/src/common/cvar_shared_keys.h
    # DLL export/import macros (Phase 2 T10, #265); the only live consumer is
    # SharedGraphics.h above.
    ${CMAKE_SOURCE_DIR}/src/common/Export.h
    # RSBS's own release identity (#319), independent of the upstream Ship
    # VERSION baked into the archive/save validation.
    ${CMAKE_SOURCE_DIR}/src/common/rsbs_version.h
    # The plain-C cross-game notification interface (#427 item 1) and its
    # runtime layout-equality lock — see their header comments for why both
    # are still needed even though MM no longer hands OoT its own Options.
    ${CMAKE_SOURCE_DIR}/src/common/notification_bridge.h
    ${CMAKE_SOURCE_DIR}/src/common/notification_layout_probe.h
    # Header for triforce_hunt.c above (ADR 0010 O10)
    ${CMAKE_SOURCE_DIR}/src/common/triforce_hunt.h
    # Header for combo_goal.c above (#762)
    ${CMAKE_SOURCE_DIR}/src/common/combo_goal.h
    # Header for mm_mod_set.cpp above (#706)
    ${CMAKE_SOURCE_DIR}/src/common/mm_mod_set.h
    # Header for pairing_refusal_toast.c above
    ${CMAKE_SOURCE_DIR}/src/common/pairing_refusal_toast.h
    # Header for test_window_focus.cpp above (lane F1)
    ${CMAKE_SOURCE_DIR}/src/common/test_window_focus.h
    # Header for combo_save_files_view.cpp above (lane W5)
    ${CMAKE_SOURCE_DIR}/src/common/combo_save_files_view.h
    # Header for combo_identity_display.cpp above (#952)
    ${CMAKE_SOURCE_DIR}/src/common/combo_identity_display.h
    # Header for seed_package.cpp above (#1044)
    ${CMAKE_SOURCE_DIR}/src/common/seed_package.h
    # Header for critical_renewables.c above (#1443)
    ${CMAKE_SOURCE_DIR}/src/common/critical_renewables.h
    # Header for warp_song_items.c above (#1169 XW4)
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_items.h
    # Header for combo_song_pool.cpp above (#1542)
    ${CMAKE_SOURCE_DIR}/src/common/combo_song_pool.h
    # Header for warp_song_soaring.c above (#1169 XW6)
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_soaring.h
    # Header for warp_song_soaring_map.c above (#1169 XW8)
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_soaring_map.h
    # Header for warp_songs_mm.c above (#1169 XW5)
    ${CMAKE_SOURCE_DIR}/src/common/warp_songs_mm.h
    # Header for mm_warp_song_play.c above (#1169 XW7)
    ${CMAKE_SOURCE_DIR}/src/common/mm_warp_song_play.h
    # Header for mm_moon_crash_rules.c above (#1728)
    ${CMAKE_SOURCE_DIR}/src/common/mm_moon_crash_rules.h
    # Header for warp_song_tracker.c above (#1169 XW11)
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_tracker.h
    # Header for warp_song_family.c above (#1169 XW10)
    ${CMAKE_SOURCE_DIR}/src/common/warp_song_family.h
    # Header for mm_warp_song_drive.c above (#1169 XW13)
    ${CMAKE_SOURCE_DIR}/src/common/mm_warp_song_drive.h
)

# ============================================================================
# Common library (shared between OoT and MM)
# ============================================================================

add_library(redship_common STATIC
    ${REDSHIP_COMMON_SOURCES}
    ${REDSHIP_COMMON_HEADERS}
)

# #880: the build identity ("+<short commit>[-dirty]", from CMakeLists.txt) goes
# on rsbs_version.c alone, so a new commit recompiles one file, not the library.
set_source_files_properties(${CMAKE_SOURCE_DIR}/src/common/rsbs_version.c PROPERTIES
    COMPILE_DEFINITIONS "RSBS_BUILD_SUFFIX=\"${RSBS_BUILD_SUFFIX}\"")

target_include_directories(redship_common PUBLIC
    ${CMAKE_SOURCE_DIR}/src/common
    ${CMAKE_SOURCE_DIR}/rsbs/include
    # GameInteractor headers for integration test hooks
    ${CMAKE_SOURCE_DIR}/games/oot/soh/Enhancements
    ${CMAKE_SOURCE_DIR}/games/oot/soh
    ${CMAKE_SOURCE_DIR}/games/mm/2s2h
)

# PRIVATE: test_runner.cpp's mm-scene-parse test (#344) includes MM's S2H
# resource headers by their in-tree "2s2h/..." spelling.
target_include_directories(redship_common PRIVATE
    ${CMAKE_SOURCE_DIR}/games/mm
)

target_link_libraries(redship_common PUBLIC
    libultraship
)

# ui_snapshot_image.c writes PNGs through libpng (already REQUIRED by the
# top-level CMakeLists and linked through ZAPDLib, and listed in
# THIRD_PARTY_NOTICES.md) and decodes them through libultraship's `stb` target
# (stb_image). PRIVATE: nothing else in redship_common needs either.
target_link_libraries(redship_common PRIVATE PNG::PNG stb)

# curated_archives.cpp (#806) reads the extracted game archives and writes the
# two curated halves through libzip -- the library libultraship already
# requires on every platform (libultraship/src/CMakeLists.txt), found again
# here because that find_package's imported target is scoped to its own
# directory. PRIVATE: nothing else in redship_common needs it.
find_package(libzip REQUIRED)
target_link_libraries(redship_common PRIVATE libzip::zip)

# The manifest ships INSIDE the binary (#806): the in-app generator needs it on
# a player's machine, where no source tree exists, and embedding it keeps
# assets/crossgame/manifest.txt the one source both generators read. Re-embedded
# whenever the manifest changes (CMAKE_CONFIGURE_DEPENDS); file(CONFIGURE)
# rewrites the header only when its content changed.
set(RSBS_CURATED_MANIFEST ${CMAKE_SOURCE_DIR}/assets/crossgame/manifest.txt)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${RSBS_CURATED_MANIFEST})
file(READ ${RSBS_CURATED_MANIFEST} _rsbs_manifest_hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _rsbs_manifest_bytes "${_rsbs_manifest_hex}")
file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/generated/rsbs_curated_manifest.h
     CONTENT "// Generated from assets/crossgame/manifest.txt by CMake/SingleExecutable.cmake (#806). Do not edit.\n#pragma once\nstatic const unsigned char kRsbsCuratedManifest[] = { ${_rsbs_manifest_bytes} };\n"
     @ONLY)
target_include_directories(redship_common PRIVATE ${CMAKE_BINARY_DIR}/generated)

# Define COMBO_BUILDING_DLL so SharedGraphics exports symbols with __declspec(dllexport)
target_compile_definitions(redship_common PRIVATE COMBO_BUILDING_DLL)

# The CVar classification lock (--test cvar-classification, #34) scans games/
# for retired and must-stay-distinct key literals, so it needs to find the
# source tree at runtime. The test degrades to a loud WARNING (not a silent
# pass) when the path is absent, which is what happens if the binary is run
# from a relocated artifact rather than its build tree.
target_compile_definitions(redship_common PRIVATE RSBS_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# The curated-archive-generator lock (--test curated-archive-generator, #605)
# drives scripts/make_redship_otr.py as a real subprocess, so it needs an
# absolute interpreter path at runtime -- not a PATH-searched "python3", which
# ZapdSubprocess_Run's CreateProcessA/execv cannot resolve. This module is
# include()'d before the top-level CMakeLists.txt's own
# find_package(Python3 COMPONENTS Interpreter) call, so it is repeated here;
# find_package is idempotent and CMake caches the result either way. The test
# SKIPs (not fails) when no interpreter was found.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_EXECUTABLE)
    target_compile_definitions(redship_common PRIVATE REDSHIP_PYTHON3_EXECUTABLE="${Python3_EXECUTABLE}")
endif()

# Netplay relay (ADR 0007). PUBLIC so test_runner.cpp's guarded #include of
# tests/test_netplay_relay.c compiles in the same configuration the relay
# sources do — a PRIVATE define here would silently drop the tests while the
# relay itself built, which is the worst of both.
if(RSBS_NETPLAY)
    target_compile_definitions(redship_common PUBLIC RSBS_NETPLAY)
endif()

set_target_properties(redship_common PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
)

# MSVC runtime library - must match the games (static runtime)
if(MSVC)
    set_target_properties(redship_common PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
endif()

# ============================================================================
# Single executable (redship)
# ============================================================================

# Note: The actual game object libraries (OoT_objects, MM_objects) are
# created by their respective CMakeLists.txt files when SINGLE_EXECUTABLE_BUILD
# is enabled. They use symbol prefixing to avoid conflicts.

add_executable(redship
    ${CMAKE_SOURCE_DIR}/rsbs/src/main.cpp
)

target_include_directories(redship PRIVATE
    ${CMAKE_SOURCE_DIR}/src/common
    ${CMAKE_SOURCE_DIR}/rsbs/include
)

# Find additional libraries needed by game code
find_package(Ogg REQUIRED)
find_package(Vorbis REQUIRED)
find_package(opusfile CONFIG QUIET)
if(NOT opusfile_FOUND)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(opusfile REQUIRED IMPORTED_TARGET opusfile)
endif()

# Library dependencies are linked AFTER game OBJECT libraries in the root
# CMakeLists.txt to ensure correct link order on Linux (ld requires libraries
# after the objects that reference them).
# Store them in a variable for the root CMakeLists.txt to use.
#
# NOTE: Both ZAPDLib and OTRExporter variants are needed for ROM extraction:
# - OTRExporter_OoT extracts OoT ROM assets
# - OTRExporter_MM extracts MM ROM assets
# On Windows, duplicate symbols are handled with /FORCE:MULTIPLE (safe because
# the variants only differ by compile-time GAME_OOT/GAME_MM defines).
set(REDSHIP_LIBRARY_DEPS
    redship_common
    rsbs
    libultraship
    ZAPDLib_OoT
    ZAPDLib_MM
    OTRExporter_OoT
    OTRExporter_MM
    Ogg::ogg
    Vorbis::vorbis
    Vorbis::vorbisfile
    $<TARGET_NAME_IF_EXISTS:OpusFile::opusfile>
    $<$<NOT:$<TARGET_EXISTS:OpusFile::opusfile>>:PkgConfig::opusfile>
)

# SDL2_net is needed by OoT's Network.cpp when BUILD_REMOTE_CONTROL is enabled.
# Find it here; linking happens in root CMakeLists.txt after OBJECT files.
if(BUILD_REMOTE_CONTROL)
    find_package(SDL2_net)
    if(SDL2_net_FOUND)
        if(TARGET SDL2_net::SDL2_net-static)
            list(APPEND REDSHIP_LIBRARY_DEPS SDL2_net::SDL2_net-static)
        elseif(TARGET SDL2_net::SDL2_net)
            list(APPEND REDSHIP_LIBRARY_DEPS SDL2_net::SDL2_net)
        endif()
    endif()
endif()

# Game object libraries will be linked when they are available
# This is deferred because the games are added as subdirectories later

set_target_properties(redship PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

option(RSBS_EMIT_LINK_MAP "Emit redship.map when linking the redship executable (#1303)" ON)

# Platform-specific settings
if(MSVC)
    set_target_properties(redship PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
    # 8 MB stack reserve (upstream SoH's value), all configs. The randomizer
    # table-builder functions (InitLocationTable, RegisterPotLocations, ...)
    # are too large for MSVC to optimize (C4883), so every Location temporary
    # gets its own stack slot and each function carries a several-hundred-KB
    # frame. With the MSVC default 1 MB reserve the boot-time rando init
    # overflows the stack (0xc00000fd). The game targets' own /STACK flags
    # never reach this link: they sit on STATIC libraries, whose link options
    # do not propagate to the final executable. Reserve is virtual address
    # space, not committed memory, and applies to every thread created with
    # a default stack size.
    target_link_options(redship PRIVATE /STACK:8777216)
    if(RSBS_EMIT_LINK_MAP)
        # Crash tracebacks print redship.exe+0xOFFSET (#1199), which resolves
        # against redship.map (#1303). Put /MAP on the redship target rather
        # than relying on a local CMAKE_EXE_LINKER_FLAGS cache entry so CI
        # builds emit ${CMAKE_BINARY_DIR}/redship.map while ZAPD_OoT/ZAPD_MM
        # and CPack's player zip stay untouched.
        target_link_options(redship PRIVATE /MAP)
    endif()
endif()

if(UNIX AND NOT APPLE)
    target_link_options(redship PRIVATE -rdynamic)
    if(RSBS_EMIT_LINK_MAP)
        target_link_options(redship PRIVATE "-Wl,-Map=${CMAKE_BINARY_DIR}/redship.map")
    endif()
endif()

# ============================================================================
# CTest Integration
# ============================================================================

include(${CMAKE_CURRENT_LIST_DIR}/RedshipTests.cmake)

if(BUILD_TESTING)
    # Cache variables so a slow runner can raise these without editing the file.
    # They must be set before the first redship_add_test(): a row that passes no
    # TIMEOUT inherits REDSHIP_TEST_TIMEOUT.
    set(REDSHIP_TEST_TIMEOUT 60 CACHE STRING "Test timeout in seconds")
    set(REDSHIP_INTEGRATION_TEST_TIMEOUT 120 CACHE STRING "Integration test timeout in seconds")
    # The gameplay round-trip repro and its multi-cycle soak run far longer than
    # a boot check, so they keep their own knobs rather than the shared
    # integration value — but they are STILL cache variables, not literals baked
    # into the rows (#376 item 5): raising REDSHIP_INTEGRATION_TEST_TIMEOUT to
    # debug a slow runner used to leave the two longest tests untouched.
    set(REDSHIP_GAMEPLAY_TEST_TIMEOUT 300 CACHE STRING "Gameplay round-trip integration test timeout in seconds")
    set(REDSHIP_GAMEPLAY_SOAK_TIMEOUT 900 CACHE STRING "Gameplay round-trip soak (multi-cycle) test timeout in seconds")

    # A test source that is never #included compiles into nothing and can never
    # run. The glob notices the file; this asserts it is actually wired in.
    redship_check_test_sources()

    # ========================================================================
    # Unit tests (no display required)
    #
    # redship_add_test() performs add_test + set_tests_properties together and
    # defaults to LABELS "redship" / TIMEOUT ${REDSHIP_TEST_TIMEOUT}, so adding
    # a test is ONE appended line — there is no shared name list to edit (#376).
    # ========================================================================
    redship_add_test(NAME BootOoT COMMAND redship --test boot-oot)
    redship_add_test(NAME BootMM COMMAND redship --test boot-mm)
    redship_add_test(NAME SwitchOoTMM COMMAND redship --test switch-oot-mm)
    redship_add_test(NAME SwitchMMOoT COMMAND redship --test switch-mm-oot)
    # Startup-entrance flow incl. game-affinity regression: an MM-tagged
    # entrance (0xC010) must be invisible to OoT, whose entranceIndex is a
    # linear gEntranceTable index — the OOB-read crash behind the Market
    # cutscene 0xC0000005.
    redship_add_test(NAME StartupEntrance COMMAND redship --test startup-entrance)
    # Arrival-rehydration lock (#482): two more instances of the #441 class. A
    # switch INTO OoT cold-boots the title chain, whose Save_InitFile(true)
    # dispatches SaveManager initFuncs that blank the check tracker's areasSpoiled
    # and the item tracker's typed notes -- both OUTSIDE gSaveContext. The frozen
    # save is restored at Play_ConsumeStartupEntrance without re-running
    # Save_LoadFile, so nothing rehydrates them; the next save then persists the
    # blanked values. Guarded with Combo_HasStartupEntranceForGame("oot"). Drives
    # the real init functions with and without the arrival flag (survive vs. still
    # clear). Pure -- no display -- so it runs in this redship tier.
    redship_add_test(NAME TrackerArrivalRehydration COMMAND redship --test tracker-arrival-rehydration)
    # Arrival-recalc lock (#990): the same arrival restores the frozen save without Save_LoadFile, so
    # nothing armed the Check Tracker's deferred Available Checks recalculation, and the apply + redeem
    # run before OoT_gPlayState exists (every handler bails on IsSaveLoaded). Drives
    # OoT_Play_ApplyArrivalShared (what OoT_Play_Init runs) and the option toggle. ROM-free.
    redship_add_test(NAME TrackerArrivalRecalc COMMAND redship --test tracker-arrival-recalc)
    # Entrance-link dedup regression (#374): the default (mask shop) and test
    # (Mido's House) links both return through MM 0xC010, and both were
    # registered unconditionally. Entrance_CheckCrossGame resolves first-match,
    # so the default silently shadowed the test link — enter MM from Mido's
    # House, walk back into the Clock Tower, exit in Hyrule Market instead of
    # Kokiri Forest. Locks that a duplicate (sourceGame, sourceEntrance) is
    # rejected atomically and that each portal face routes to its own return.
    redship_add_test(NAME EntranceDedup COMMAND redship --test entrance-dedup)
    # VB-affinity regression: MM's GameInteractor_* calls bind to OoT's
    # extern "C" wrappers in single-exe builds, and the two games' vanilla-
    # behavior ordinals alias (MM VB_SETUP_TRANSITION == OoT
    # VB_PLAY_RAINBOW_BRIDGE_CS == 206). The wrappers must return vanilla
    # behavior while MM is active — the Market -> Clock Tower NULL-call crash.
    redship_add_test(NAME VBAffinity COMMAND redship --test vb-affinity)
    # MM HUD gfx-wrapper contract: the CosmeticEditor Override wrappers must
    # write commands and return the advanced display-list pointer. The old
    # void stubs in mm_stubs.c fed MM_Interface_DrawItemButtons a garbage
    # write pointer (WRITE AV at 0xA7, first HUD-visible MM frame — caught by
    # int-gameplay-roundtrip on the OoT->MM leg).
    redship_add_test(NAME CosmeticGfxStub COMMAND redship --test cosmetic-gfx-stub)
    # MM HUD placement reader (W6-HUD-A, #1239). 2Ship's HUD editor is excluded, and the
    # linked stand-ins answered "vanilla" to every MM HUD draw. Drives the ported reader
    # with the B button's keys (overridden, moved, scaled, hidden), the next-element
    # override, an element with no row, and the three presets. ROM-free, display-free.
    redship_add_test(NAME MMHudEditorReader COMMAND redship --test mm-hud-editor-reader)
    # MM text mods (2Ship #2000, #2013): a TextMM XML under override/<a message table's folder>/ replaces or adds
    # that table's entries through MM's XML TextMM reader, applied lowest archive priority first so the newest-mounted
    # mod wins, and adds go before the 0xFFFF terminator. Two scratch folders mounted as archives. ROM-free.
    # SKIP_RETURN_CODE: the row loads through the ResourceManager, which needs soh.o2r mounted at the bring-up; the
    # netplay-relay job's archive-less control run reports it "Skipped" (the ZipContention policy).
    redship_add_test(NAME MMTextMods COMMAND redship --test mm-text-mods)
    set_tests_properties(MMTextMods PROPERTIES SKIP_RETURN_CODE 77)
    # Cross-game CVar classification lock (#34). Keeps ADR 0003 and
    # docs/enhancement-classification.md from decaying into prose: fails when a
    # converged key diverges again, OR when a key the inventory marks per-game
    # gets merged because the names looked equivalent. The second direction is
    # the dangerous one — merging OoT's 1-5x text-speed slider with MM's
    # boolean yields a control that persists a value and does nothing.
    redship_add_test(NAME CVarClassification COMMAND redship --test cvar-classification)
    # 2Ship config import (#1240, W6-IMPORT): a synthetic 2ship2harkinian.json in the row's own scratch directory
    # imports every MM-only key that has a shared-menu row onto the key MM reads, keeps the ammo-colour key's live
    # spelling, and leaves every do-not-import key alone. ROM-free, display-free; saves no config.
    redship_add_test(NAME TwoShipImportMmKeys COMMAND redship --test twoship-import-mm-keys)
    redship_add_test(NAME Roundtrip COMMAND redship --test roundtrip)
    redship_add_test(NAME RoundtripIntegrity COMMAND redship --test roundtrip-integrity)
    redship_add_test(NAME SharedRoundtrip COMMAND redship --test shared-roundtrip)
    # Origin-tagged cross-game items (ADR 0002 / Lane A1): a recorded item must
    # survive the full suspend->switch->resume->switch->resume round trip through
    # the real producer/consumer + freeze/consume hooks, be visible in both
    # directions, and be awarded exactly once per crossing (covers the F10 path).
    redship_add_test(NAME SharedItemRoundtrip COMMAND redship --test shared-item-roundtrip)
    # Lane C1 (#392): foreign-item give path lands correctly tagged in the
    # shared structure, the crossing awards exactly once on the OoT side, and
    # gComboCtx.foreignPlacements round-trips through the .redsave record.
    redship_add_test(NAME ForeignItemGive COMMAND redship --test foreign-item-give)
    redship_add_test(NAME ForeignItemGiveReverse COMMAND redship --test foreign-item-give-reverse)
    # #800 pass 1: an OoT item in an MM shop slot. The real shelf functions sell it
    # once, hand it to the shared structure (or nothing, unpaired: #610), and draw
    # the origin's model on the shelf and in the Bomb Shop owner's hand.
    redship_add_test(NAME ForeignItemGiveShop COMMAND redship --test foreign-item-give-shop)
    # #488: a crossing may only be hosted by a check class the GAME arms.
    # CheckQueue's foreign branch is nested inside `if (eligible)`, so an
    # unarmed host strands the crossing and makes the paired world unwinnable
    # with no error. Drives the real host-class predicate (the MM engine's
    # hostAcceptsForeign) over MM's real check table; prints the host supply.
    redship_add_test(NAME ForeignHostEligibility COMMAND redship --test foreign-host-eligibility)
    # #575 item 2: a crossing host holds MM's junk cover, so the gossip-stone
    # filter (which drops junk holders) could never hint it, and a forced hint
    # named the cover. Drives the stone's real candidate filter and item-name
    # substitution (EnGs.cpp) with the crossing in the crossing store.
    redship_add_test(NAME ForeignHostGossipHint COMMAND redship --test foreign-host-gossip-hint)
    # #575 H5a: MM's free gossip stone also names a FOOLISH area, in MM's voice:
    # one whose shuffled checks hold no crossing, nothing the single bag placed
    # and nothing MM's fill counts. Authors a five-area world over MM's real
    # check table and reads the free stone's text (EnGs.cpp) for 512 stone seeds.
    redship_add_test(NAME MmFoolishStoneHint COMMAND redship --test mm-foolish-stone-hint)
    # #1439: the pair-level Way of the Hero (OoTMM's `woth` bucket): over the
    # coordinator's stub engines, the analysis names exactly the hosts each paired
    # goal cannot do without, in either game; the frozen area record is a creation
    # record; MM's free stone and OoT's foreign WotH hint name both games' areas in
    # their own words; MM's hints default on; and the generated-world wiring is
    # checked from source (RSBS_SOURCE_DIR). The generated half is ComboSingleBag
    # D2's P8 (rando tier).
    redship_add_test(NAME WothHints COMMAND redship --test woth-hints)
    # #1475 (lane H1): the combined Hint Tracker's MM side, ROM-free: MM's 79 hint
    # sources (58 stone placements, scene versions apart, and 21 fixed hints since
    # #1754; 1 of the read record's 80 bits is left), the resolver's
    # caller-held stream against Ship_Random, the read record carved at
    # .redsave 929 (cleared by a new file, round-tripped by a .redsave and an
    # OoT -> MM -> OoT crossing pair through the real switch commits), the masked
    # pane over an authored MM half, and the hooks' wiring from source. The
    # generated half is MmHintSourcesWorld (rando tier).
    redship_add_test(NAME MmHintSources COMMAND redship --test mm-hint-sources)
    # #1047: what MM decides while you play is a pure function of the frozen world.
    # A free stone's seed was a float sum converted to uint32_t (undefined when
    # negative, which 23 of MM's 58 stones are); a trap's type was rolled at pickup
    # from the live gRando.Traps.* CVars and the running stream. Each row runs once
    # here and twice, in two processes, in its *TwoProcesses row
    # (CMake/CheckPureTwoRuns.cmake: the "[pure]" lines must match).
    redship_add_test(NAME MmGossipStoneSeed COMMAND redship --test mm-gossip-stone-seed)
    redship_add_test(NAME MmGossipStoneSeedTwoProcesses
        COMMAND ${CMAKE_COMMAND} -DREDSHIP_EXE=$<TARGET_FILE:redship> -DTEST_NAME=mm-gossip-stone-seed
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckPureTwoRuns.cmake)
    redship_add_test(NAME MmTrapRollFrozen COMMAND redship --test mm-trap-roll-frozen)
    redship_add_test(NAME MmTrapRollFrozenTwoProcesses
        COMMAND ${CMAKE_COMMAND} -DREDSHIP_EXE=$<TARGET_FILE:redship> -DTEST_NAME=mm-trap-roll-frozen
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckPureTwoRuns.cmake)
    # #1424: every OoTMM trap type (Ice, Fire, Shock, Drain, Anti-Magic, Knockback,
    # Rupoor) works in both games. The appended types keep SoH's and MM's own at
    # their places (so no existing roll moves), each new save half reaches the
    # shared pool through both games' real harvest shims, MM's Fire spares Goron
    # Link, and MM's roll reads the frozen set's high byte.
    redship_add_test(NAME TrapTypeParity COMMAND redship --test trap-type-parity)
    # #1060: SoH's "Skip Get Item Animations" decides MM's get-item presentation
    # too. Every MM reader goes through Rando::StaticData::SkipGetItemCutsceneTier,
    # which maps SoH Off/Junk Items/All Items onto MM's Never/Junk Items Only/Always
    # and ignores MM's own key (whose widget and preset are not in the single exe).
    redship_add_test(NAME MmGetItemPresentation COMMAND redship --test mm-get-item-presentation)
    # #1172: MM's small and boss keys draw 2S2H's dungeon key models (the shared
    # body plus the dungeon's emblem, 2S2H 5d96fd84f/f56c7939e): the model choice
    # for each named key, and every list it answers is in games/mm/assets/custom.
    # Static tables and the checkout (RSBS_SOURCE_DIR): ROM-free, default tier.
    redship_add_test(NAME MmUniqueKeyModels COMMAND redship --test mm-unique-key-models)
    # #1173: SoH's "Targetable Hookshot Reticle" turns the hookshot reticle green on
    # a hookshot surface in both games, and only for the Hookshot/Longshot (SoH
    # 6340ad3d5: the Bow, Slingshot and Boomerang reticles never turn green).
    redship_add_test(NAME OoTHookshotReticleColour COMMAND redship --test oot-hookshot-reticle-colour)
    redship_add_test(NAME MmHookshotReticleColour COMMAND redship --test mm-hookshot-reticle-colour)
    # SoH #6351: every dungeon map row has Randomizer_DrawMap (maps never took their
    # dungeon's colour) and the Ice Cavern compass is cyan, not the GTG gold.
    # games/oot/soh/oot_map_compass_colour_test.cpp; ROM-free.
    redship_add_test(NAME OoTMapCompassColours COMMAND redship --test oot-map-compass-colours)
    # #575 H2: MM's hints said a check's scene, so every grotto check read "Lone
    # Peak Shrine & Grottos" and an enemy drop could be hinted. Drives the
    # stone's real text and candidate filter (EnGs.cpp) over MM's real check
    # table: each check is named by its shared area (H1) with OoTMM's preposition,
    # and a check with no area is never a candidate.
    redship_add_test(NAME MmHintAreaText COMMAND redship --test mm-hint-area-text)
    # #575 H3c: an MM item that crossed onto an OoT check was hinted "nowhere" by
    # MM's static hints and never by a stone. Authors the crossing in the store,
    # drives the static hints' item helper and the stone's real candidate list and
    # text: the OoT host's area is named, and OoT-hosted items are stone candidates.
    redship_add_test(NAME MmHintCrossedArea COMMAND redship --test mm-hint-crossed-area)
    # #502: MM's award callback was still the Lane A1 logging stub, so the whole
    # consumer walk landed on a no-op. Drives the REAL MM_ConsumeSharedItems ->
    # MM_AwardSharedItem -> MM_ForeignItem_Give chain and asserts one award per
    # crossing, order preservation, origin filtering, and that a NULL PlayState
    # defers the give instead of dereferencing it.
    redship_add_test(NAME ForeignAwardMM COMMAND redship --test foreign-award-mm)
    # #1222: with all 64 shared rows holding un-redeemed crossings the record is
    # refused; the MM give marked the host delivered anyway and a shop charged and
    # sold the slot, so the OoT item was lost. Fills the rows and drives the real
    # give, CheckQueue's hold and the shelf's purchase functions.
    redship_add_test(NAME ForeignOutboxFullMM COMMAND redship --test foreign-outbox-full-mm)
    # #1222, OoT leg: OoT's RC-queue drain fell through to the junk cover's give
    # on a refused record, marking the check collected. Drives the drain's hold
    # and hand-back seams over the same full outbox.
    redship_add_test(NAME ForeignOutboxFullOoT COMMAND redship --test foreign-outbox-full-oot)
    # #1635: a host held for a full outbox or queued for the drain lived only in
    # RAM, so a quit lost its item once its flag reached the save. Drives both
    # flag hooks, the hold, two real commits, the real OnLoadFile seam and
    # OnLoadGame's queue reset; a second save and load proves one row per host.
    # #1993: OoT's own items that wait when the player crosses are listed in the
    # save, so a save in Termina and a quit keep them (the real F10 departure,
    # crossing commit and arrival).
    # ROM-free. games/oot/soh/oot_foreign_hold_quit_test.cpp.
    redship_add_test(NAME ForeignHoldSurvivesQuitOoT COMMAND redship --test foreign-hold-survives-quit-oot)
    # #1635, MM: a held host stays eligible through the owl commit, the real moon
    # crash, the real Song of Time and a load. ROM-free.
    # games/mm/2s2h/mm_foreign_hold_quit_test.cpp.
    redship_add_test(NAME ForeignHoldSurvivesQuitMM COMMAND redship --test foreign-hold-survives-quit-mm)
    # #878: "duplicate toasts when you cross over". Each pickup of a cross-game
    # item is announced at the pickup; the arrival used to toast it again. Drives
    # both legs' real arrival consumers (MM's through its first-frame drain over a
    # stand-in PlayState) and requires each to redeem its crossing and toast nothing.
    redship_add_test(NAME CrossingArrivalToasts COMMAND redship --test crossing-arrival-toasts)
    # #1203 guard from the Woodfall forensics (green before and after the fix):
    # Sonata, Healing and Soaring crossed from Hyrule are redeemed at the arrival,
    # given on the first gameplay frame (stand-in PlayState), land as quest bits,
    # and free play's playable mask (MM_Message_BuildOcarinaAvailableSongs)
    # includes them; with the bits clear it does not.
    redship_add_test(NAME MMCrossingSongPlayable COMMAND redship --test mm-crossing-song-playable)
    # #1062/#1099 guard (#1070's D-pad report): with gSettings.CustomOcarina.Dpad
    # on, each D-pad direction plays its C-button twin's note through MM's real
    # AudioOcarina_Update (one fenced input seam), Sonata, Elegy, Song of Time and
    # Soaring play on the D-pad in free play, the key is the gate, and the L rule
    # restarts the staff on L+D-pad only.
    redship_add_test(NAME MMOcarinaDpadNotes COMMAND redship --test mm-ocarina-dpad-notes)
    # #510's ForeignPoolMM and #495's ForeignItemClass rows are RETIRED with the
    # pinned pools they locked (ADR 0010 increment 3, D3; lane K11): items leave
    # origin pools under one bag, so there is no pool to register or draw.
    # Shared cross-game resources (#525): rupees and hearts are ONE quantity
    # spanning both games. Locks the delta-harvest watermark that survives MM's
    # 500-rupee tier-3 wallet against OoT's 999 (a naive copy costs the player
    # 300 rupees per round trip), the monotonic/consumable split, the
    # first-harvest seed that stops a .redsave load from doubling the balance,
    # and the canonical heart quantity with its 20-heart clamp. Display-free,
    # ROM-free and save-free, so it runs in this redship tier.
    redship_add_test(NAME SharedResources COMMAND redship --test shared-resources)
    # The RETIRED shared ocarina (#879; #668's SharedOcarina row stood here). MM
    # starts every paired world with its Ocarina of Time, so the rule only ever
    # carried that free instrument to Hyrule; the operator removed it
    # (2026-10-09). Locks that the ocarina kind is never armed whatever the
    # frozen RSBS_COMBO_FLAG_SHARED_OCARINA bit says, that a world created with
    # the bit set loads without refusal (the bit stays reserved and pinned by
    # the fingerprint), and that it harvests and applies nothing, an older
    # save's slot included. Display-free, ROM-free and save-free.
    redship_add_test(NAME SharedOcarinaRetired COMMAND redship --test shared-ocarina-retired)
    # #886: the Shared Kokiri Sword option. With the frozen comboFlags bit on,
    # either game's Kokiri Sword lights both through the real harvest/apply shims;
    # with it off, neither crosses and no slot appears. Display-free, ROM-free.
    redship_add_test(NAME SharedKokiriSword COMMAND redship --test shared-kokiri-sword)
    # #970: the Shared Bottles rule. The key reaches the frozen record; with it on,
    # the bottle count is one tier through both games' real harvest/apply shims
    # (empty slots given, filled slots untouched, capped at OoT's four) and the
    # fill keeps four of the pair's bottle items. ROM-free.
    redship_add_test(NAME SharedBottlesRule COMMAND redship --test shared-bottles-rule)
    redship_add_test(NAME SharedBottlesTier COMMAND redship --test shared-bottles-tier)
    redship_add_test(NAME SharedBottlesTrim COMMAND redship --test shared-bottles-trim)
    # #991/#992: one wallet progression. A wallet found in Termina is the pair's
    # wallet, so OoT's arrival apply sets RAND_INF_HAS_WALLET at tier 1 or more
    # (logic's capacity and the per-frame rupee pin then agree with the tier),
    # and a wallet-less arrival leaves the shared rupee pool whole. OoT's real
    # shims, ROM-free.
    redship_add_test(NAME SharedWallet COMMAND redship --test shared-wallet)
    # #1163 / #1159: nothing reconciled OoT's live save with the pool when a file
    # was loaded, so the first harvest after the load seeded at OoT's live count
    # and dropped every gain (and refunded every spend) made before it, and a
    # file saved from Termina showed OoT's stale half. The load seam now applies
    # the pool. Drives the real OnLoadFile seam over a real .redsave, OoT's real
    # harvest and give; ROM-free. games/oot/soh/oot_load_reconcile_test.cpp.
    redship_add_test(NAME SharedPoolLoadReconcile COMMAND redship --test shared-pool-load-reconcile)
    # #1061: MM caps bombchus at its bomb bag (0 with none), and an MM bombchu pack
    # found in Hyrule crossed into that capped give and was lost. A counted pack
    # now credits the shared count at its pickup in either game (harvest, credit,
    # re-apply) and an older save's crossing is credited at redemption. Both
    # games' real shims and pickup cores, ROM-free.
    redship_add_test(NAME SharedBombchuPickup COMMAND redship --test shared-bombchu-pickup)
    # #1120: the #1061 credit for the capacity tiers. A far game's tier item (MM's
    # Progressive Bomb Bag on an OoT check) stepped nothing at its pickup and
    # crossed into a round trip: the finder held it two switches later. A tier
    # item now steps the shared pool at its pickup in either game (harvest, step,
    # re-apply through the kind's own apply), records no crossing, and an older
    # save's crossing is credited once at redemption. Both games' real shims,
    # pickup cores and arrival consumers, ROM-free.
    redship_add_test(NAME SharedTierPickup COMMAND redship --test shared-tier-pickup)
    # #1284: a far game's wallet stepped at its pickup (#1120) reached neither
    # game's give, so neither game's fill ran. Under the pair's frozen
    # fill-wallets rule (OoT's Full Wallets, OoTMM's fillWallets) the step now
    # fills the running game's rupees to the new cap, once, in either host; the
    # frozen byte is a creation record. ROM-free.
    redship_add_test(NAME SharedWalletFillHyrule COMMAND redship --test shared-wallet-fill-hyrule)
    redship_add_test(NAME SharedWalletFillTermina COMMAND redship --test shared-wallet-fill-termina)
    # #976 (epic #975 P1): the cross-game item rules record (carve, fingerprint
    # only when set, freeze, the load refusing a rule this build cannot honour)
    # and the shared-family OR merge through both games' real shims. ROM-free.
    redship_add_test(NAME CrossItemRulesRecord COMMAND redship --test cross-item-rules-record)
    redship_add_test(NAME SharedFamilyMerge COMMAND redship --test shared-family-merge)
    # #1068: the Shared Shields rule (OoTMM sharedShields) on that mechanism: the
    # two pairs registered by both games and composed into one shared row each,
    # and the arrival giving and wearing the shield in the other game. ROM-free.
    redship_add_test(NAME SharedShieldsPairs COMMAND redship --test shared-shields-pairs)
    redship_add_test(NAME SharedShieldsArrival COMMAND redship --test shared-shields-arrival)
    # #1069: the Shared Song of Time rule (OoTMM sharedSongTime) on that
    # mechanism: both games' Song of Time registered as one family and composed
    # into one shared row, and the song learnt in one game known in the other at
    # the arrival. ROM-free.
    redship_add_test(NAME SharedSongOfTimePairs COMMAND redship --test shared-song-of-time-pairs)
    redship_add_test(NAME SharedSongOfTimeArrival COMMAND redship --test shared-song-of-time-arrival)
    # #1065: the Shared Lens of Truth, a family a player can turn on. Its
    # bit, its Cross-Game Rules key (off by default, 0 or 1), the creation freezing
    # it into the fingerprint, and a load restoring it into the key (CVar store,
    # display-free bring-up); then both games' real lens registered as the family
    # and carried by the real harvest/apply shims. ROM-free.
    redship_add_test(NAME SharedLensRule COMMAND redship --test shared-lens-rule)
    redship_add_test(NAME SharedLensMerge COMMAND redship --test shared-lens-merge)
    # #1066: Shared Epona's Song and Shared Song of Storms, the lens's rows for two
    # more families: both bits and keys (off by default, 0 or 1), the freeze, the
    # fingerprint and the load restore; then both games' songs registered and
    # carried by the real harvest/apply shims, each rule only its own song. ROM-free.
    redship_add_test(NAME SharedSongsRule COMMAND redship --test shared-songs-rule)
    # #1587 S1: the Shared Sun's Song and Shared Saria's Song, two more second-word
    # rules: both bits (families, requiring nothing) and keys (off by default, 0 or
    # 1), the fingerprint, offered since #1587 stage C (the old hidden answers kept at
    # RSBS_XITEM2_REVEAL_SUN_SARIA_HIDDEN, and #1702's hidden bits proven still hidden),
    # and the restore through the API and a real .redsave. ROM-free, generates nothing.
    redship_add_test(NAME SharedSunSariaRule COMMAND redship --test shared-sun-saria-rule)
    redship_add_test(NAME SharedSongsMerge COMMAND redship --test shared-songs-merge)
    # #1561: under Shuffle Songs Off, armed first-word shared songs stay fixed at
    # both games' default checks and convert whichever default check is reached
    # second into junk. ROM-free.
    redship_add_test(NAME SharedSongsOffJunkGive COMMAND redship --test shared-songs-off-junk-give)
    # #1169 XW10: the seven SHARED warp songs (OoTMM sharedSongSoaring ..
    # sharedSongPrelude) on the second family word: the appended word, its registry
    # and pairs (word 1 first, never truncated, no narrow buffer left), the held
    # question, and both games' members carried by the real shims with every
    # first-word rule off, the matchers widened and a far copy credited at pickup.
    # ROM-free, the rules frozen directly (no Generate, so nothing to reveal).
    redship_add_test(NAME SharedWarpFamilyStorage COMMAND redship --test shared-warp-family-storage)
    # #1552: a shared family OoT STARTS with becomes one start credit of MM's member
    # (Combo_SingleBag_StartedSharedCredits), in both rule words, only under its
    # frozen rule. ROM-free, no generation, nothing installed.
    redship_add_test(NAME SharedStartCredit COMMAND redship --test shared-start-credit)
    redship_add_test(NAME WarpSongHeld COMMAND redship --test warp-song-held)
    redship_add_test(NAME SharedWarpSongsMerge COMMAND redship --test shared-warp-songs-merge)
    # #1587 S2: the Shared Sun's Song and Shared Saria's Song members (OoTMM
    # sharedSongSun, sharedSongSarias): both games' own songs registered at the two
    # second-word bits, MM's pooled following the frozen rule (the pair is built with
    # MM's own rows at 0), carried by the real shims, at the load seam and at pickup,
    # each rule only its own song. ROM-free, the rules frozen directly, generates nothing.
    redship_add_test(NAME SharedSunSariaMerge COMMAND redship --test shared-sun-saria-merge)
    # #1067: the Shared Ocarina Buttons rule (OoTMM sharedOcarinaButtons): five
    # pairs behind one bit, registered by both games and composed into one shared
    # row each, and a button found in one game owned in the other on arrival.
    redship_add_test(NAME SharedOcarinaButtonsPairs COMMAND redship --test shared-ocarina-buttons-pairs)
    redship_add_test(NAME SharedOcarinaButtonsArrival COMMAND redship --test shared-ocarina-buttons-arrival)
    # #1369: the Shared Swim rule (operator ruling 2026-11-02): ships on, frozen
    # only while a game shuffles swim (CVar store, display-free bring-up); OoT's
    # standalone bronze tier and MM's Ability to Swim registered and composed into
    # one shared row, MM's sites taking the pair's one shuffle; and swim (and a
    # coupled MM's button) found in one game held in the other on arrival. ROM-free.
    redship_add_test(NAME SharedSwimRule COMMAND redship --test shared-swim-rule)
    # #1652 A0: the pair's one Deku Stick Bag / Deku Nut Bag shuffle, two frozen
    # comboFlags bits from OoT's options (CVar store, display-free bring-up),
    # through the rollback, a seed package and a real .redsave; and #1702 C0's two
    # more, the pair's one Child's Wallet / Bombchu Bag shuffle, the same way; and
    # #1702 C2's one-game leg (a released 0x20 / 0x40 file disarms, through a
    # .redsave), the hidden Shared Child's Wallet rule, the derived marker and the
    # comboFlags 0x80 (reserved by C2, allocated by C8 with its writers and guard). ROM-free.
    redship_add_test(NAME ComboBagShuffleFrozen COMMAND redship --test combo-bag-shuffle-frozen)
    # #1652 A1 / A3: under that frozen shuffle Majora's Mask is born without the
    # bag; its give, drops, shelves and checks refuse sticks and nuts until the
    # pair's one bag; a bag found in Termina steps the shared tier at its pickup;
    # the call sites are checked from source (RSBS_SOURCE_DIR). MM's real give and
    # both games' real shims, ROM-free, no generation: default tier.
    redship_add_test(NAME MMStickNutBagGate COMMAND redship --test mm-stick-nut-bag-gate)
    # #1702 C3: under Majora's Mask's own Shuffle Child's Wallet the half is born
    # with no wallet and no rupees; the gate, the give's settle and fill, the rupee
    # caps, CAN_AFFORD and the pickup step; the call sites are checked from source
    # (RSBS_SOURCE_DIR). MM's real give and shims, ROM-free, no generation: default tier.
    redship_add_test(NAME MMChildWalletGate COMMAND redship --test mm-child-wallet-gate)
    # #1702 C4: Majora's Mask's own Tycoon's Wallet, a shared tier: obtainability,
    # conversion, the give (solo, gated, paired under Fill Wallets), CAN_AFFORD, the
    # removal, the fill class, the world predicate and the compose guard; the call
    # sites are checked from source (RSBS_SOURCE_DIR). ROM-free, no generation.
    redship_add_test(NAME MMTycoonWallet COMMAND redship --test mm-tycoon-wallet)
    # #1702 C8: the pair's one Bombchu Bag: Majora's Mask's Bombchu capacity and
    # licence in every world, the give, MM_Inventory_ChangeAmmo, obtainability and
    # conversion, the chest and shelf answers, the birth, the Bomb Bag's give and
    # removal, and the pickup step's fill; the call sites are checked from source
    # (RSBS_SOURCE_DIR). ROM-free, no generation: default tier.
    redship_add_test(NAME MMBombchuBagGate COMMAND redship --test mm-bombchu-bag-gate)
    redship_add_test(NAME SharedSwimPairs COMMAND redship --test shared-swim-pairs)
    redship_add_test(NAME SharedSwimArrival COMMAND redship --test shared-swim-arrival)
    # #968: Shared Fire, Ice and Light Arrows, three more families on the lens's
    # rows (#976 reserved their bits): the three keys (off by default, 0 or 1),
    # the freeze, the fingerprint and the load restore; then both games' arrows
    # registered and carried by the real harvest/apply shims, each rule only its
    # own arrow. ROM-free.
    redship_add_test(NAME SharedArrowsRule COMMAND redship --test shared-arrows-rule)
    redship_add_test(NAME SharedArrowsMerge COMMAND redship --test shared-arrows-merge)
    # #978 (absorbs #969): the five shared masks, five more families on the
    # lens's rows (#976 reserved their bits): the five keys (off by default, 0 or
    # 1), the freeze, the fingerprint and the load restore; then both games'
    # masks registered and carried by the real harvest/apply shims, each rule
    # only its own mask; then the Bunny Hood's speed in Hyrule under the frozen
    # shared Bunny Hood rule. ROM-free.
    redship_add_test(NAME SharedMasksRule COMMAND redship --test shared-masks-rule)
    redship_add_test(NAME SharedMasksMerge COMMAND redship --test shared-masks-merge)
    redship_add_test(NAME SharedMasksBunnyBoost COMMAND redship --test shared-masks-bunny-boost)
    redship_add_test(NAME ComboSpoilerView COMMAND redship --test combo-spoiler-view)
    redship_add_test(NAME ComboSpoilerWindow COMMAND redship --test combo-spoiler-window)
    # Combo tracker (#458). Display-free: the MM adapter is driven over an
    # AUTHORED shadow blob at the offsets the real MM TU registered, and the
    # OoT adapter over an authored heap Rando::Context — no fill, no archives.
    # The window row is the ADR 0008 inertness tripwire (no ImGui context, so
    # an ungated draw path aborts the process).
    redship_add_test(NAME ComboTrackerView COMMAND redship --test combo-tracker-view)
    redship_add_test(NAME ComboTrackerWindow COMMAND redship --test combo-tracker-window)
    # #1475 (lane H2): the combined Hint Tracker, display-free: registered under SoH's
    # window name and inert with no ImGui context, SoH's DrawHintList grouping over
    # synthetic rows, MM's Journal decisions over MM's real descriptor, and the
    # cross-game Seen plumbing over an authored MM half.
    redship_add_test(NAME ComboHintTrackerWindow COMMAND redship --test combo-hint-tracker-window)
    # Unified item view (#458 U1a). Display-free: OoT's item adapter reads
    # SaveContext images the OoT TU authors, handed to it as the frozen shadow
    # or a test live source; the shared group reads the resource pool.
    redship_add_test(NAME ComboItemView COMMAND redship --test combo-item-view)
    # #873: the same view and the .redsave slot panel over the save Ship of
    # Harkinian's own new-file path authors (Save_InitFile, which never writes
    # the 'ZELDAZ' marker). Rando tier: Save_InitFile reads OTRGlobals and
    # SaveManager::Instance, which only the full OoT bring-up constructs.
    redship_add_test(NAME ComboItemViewNewFile COMMAND redship --test combo-item-view-new-file
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1879 (SoH 7459f6b90, upstream PR 7311): SetDebugRandoAbilities, InitDebugSave,
    # and InitFileMaxed via Save_InitFile(1) across attract, mode 0, mode 1, and maxed mode 2.
    # Rando tier: Save_InitFile reads OTRGlobals and SaveManager::Instance.
    # games/oot/soh/oot_debug_save_flags_test.cpp.
    redship_add_test(NAME OoTDebugSaveFlags COMMAND redship --test oot-debug-save-flags
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1907 (upstream PR 7093 `2dd51f128` + upstream PR 7210 `01a4f3693`, tracker #1747):
    # SohFileSelect_IsQuestHidden, SohFileSelect_CountVisibleQuests, NextVisibleQuest
    # via OoT_FileChoose_NextVisibleQuestForTest, RSBS config version 12 migration,
    # and FileSelect.MoreInfo / FileSelect.TimeFlow ShipInit registrars.
    # games/oot/soh/oot_file_select_hide_quests_test.cpp.
    redship_add_test(NAME OoTFileSelectHideQuests COMMAND redship --test oot-file-select-hide-quests
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # The unified Item Tracker overlay (#458 U2): the ADR 0008 inertness
    # tripwire again (no ImGui context, so an ungated draw aborts the process),
    # the ShowOnlyPaused gate, the model reads its draw makes over authored
    # shadows and a test live source, and its chrome and grid decisions.
    redship_add_test(NAME ComboItemTrackerWindow COMMAND redship --test combo-item-tracker-window)
    # MM randomizer options (#497 step 4, #499). Display-free: the option table
    # is a static global in the WHOLE_ARCHIVE'd 2ship_rando, the profile resolver
    # runs over a zeroed MM SaveContext with no fill, and the page view model's
    # lock (ComboMMOptionsPage; the pages themselves are MenuMmRandomizerPages)
    # never reaches ImGui.
    redship_add_test(NAME MMRandoOptions COMMAND redship --test mm-rando-options)
    redship_add_test(NAME MMPairedProfile COMMAND redship --test mm-paired-profile)
    # #1587 stage A: under an offered Shared Sun's Song or Shared Saria's Song, MM's own
    # row resolves on in a paired profile (ResolveProfileValues step 2d), read from the
    # rule keys and never the frozen record (a stale record decides nothing), never
    # written to MM's key, and the load's probe matches at the file's own second word.
    # Display-free like the two above; generates nothing.
    redship_add_test(NAME MMSharedSongRowCoupled COMMAND redship --test mm-shared-song-row-coupled)
    # #1502: MM's Own Dungeon and Song Locations as the single bag's host groups
    # (the registered MM engine's `hostGroups` against 2Ship's IsItemAllowedAtCheck,
    # the defaults confining nothing) and the four placement options' fold into
    # the MM seed and identity strings, pinned. Display-free like the two above.
    # #1542 extends it with leg (g): MM's paired Shuffle Songs follows OoT's.
    redship_add_test(NAME MMPlacementConfinement COMMAND redship --test mm-placement-confinement)
    # #1542 (D2): the pair's one songs setting. PairSongsMapping: OoT's four Shuffle
    # Songs values onto MM's three, the creation capture (held, rolled back, KEPT by
    # the file-create invalidation, dropped by DROP) and its call sites from source.
    # ROM-free, generates nothing (src/common/tests/test_combo_song_pool.c).
    redship_add_test(NAME PairSongsMapping COMMAND redship --test pair-songs-mapping)
    # #1542 (S0, armed by S3): the song checks of both games as cross-game hosts,
    # armed exactly under Song Locations in a paired world (Combo_SongHostsArmed),
    # and the shared song pool's one predicate (OoT_ComboLogic_SongPoolUnion).
    # SongCheckTables: both games' song rows against OoTMM's 23 names, the verdict
    # table, the pure answers and the pool's truth table against literals, both
    # engines' answers under the override and production with a held Rando
    # context (the creation capture is no input; MM needs the pair active), both
    # engines' wide host groups and row masks under the pool, the half-armed pair
    # refused, every non-song row unmoved, both host tables with the switch off
    # against the base commit's rule, and the call sites from source.
    # MMSongHostGuard: CheckQueue consumes any delivered MM foreign host armed
    # again (songs, chests, any class; #1542 S0, #1600), leaves its first
    # delivery and a native re-give alone, and the real headless three-day
    # reset (Sram_SaveEndOfCycle) re-arms neither Healing's crossing host nor,
    # through the consume, the New Wave's or a closed chest's. Both ROM-free,
    # generate nothing (src/common/tests/test_song_check_tables.c,
    # games/mm/2s2h/mm_song_host_guard_test.cpp).
    redship_add_test(NAME SongCheckTables COMMAND redship --test song-check-tables)
    redship_add_test(NAME MMSongHostGuard COMMAND redship --test mm-song-host-guard)
    redship_add_test(NAME ComboMMOptionsPage COMMAND redship --test combo-mm-options-page)
    redship_add_test(NAME MMHookshotAnywhere COMMAND redship --test mm-hookshot-anywhere)
    # Spoiler-drop identity gate (#610). MM's spoiler-LOAD path rebuilt
    # gComboCtx.foreignPlacements from ANY dropped spoiler with no comparison
    # against the #570 identity terms, and the pickup that followed authored a
    # durable shared-item record a later genuine pair would redeem. Display-free
    # for the same reasons as the two rows above — the spoiler writer/loader and
    # the placement table need no fill, no display, and no ROM.
    redship_add_test(NAME MMSpoilerIdentity COMMAND redship --test mm-spoiler-identity)
    # MM spoiler-drop toast (#1887, #1755, upstream PR 1732). HandleFileDropped
    # emits unmuted toasts to the shared overlay on load and copy failure.
    redship_add_test(NAME MMSpoilerDropToast1755 COMMAND redship --test mm-spoiler-drop-toast-1755)
    # 2Ship backport M4 (#1775, #1478): the Check Tracker and the Combo Tracker's
    # MM pane head five scenes with their plain names, and a spoiler naming an
    # item no MM item answers to is refused while a cross-game host's
    # "(Ocarina of Time)" label still loads. Display-free, no ROM, no fill.
    redship_add_test(NAME MMRandoPolish COMMAND redship --test mm-rando-polish)
    redship_add_test(NAME MMForeignPickupGate COMMAND redship --test mm-foreign-pickup-gate)
    # #1055: a paired spoiler whose seed-named file is another identity's (an
    # older build's fingerprint, other MM options) goes to
    # <seed>-<fingerprint>.json instead of nowhere. Files in a per-process
    # scratch directory and gComboCtx only.
    redship_add_test(NAME MMPairedSpoilerName COMMAND redship --test mm-paired-spoiler-name)
    # Combo-level arrival identity gate (#498, ADR 0011 increment 1). Drives the
    # REAL MM_Rando_PairOnCrossGameArrival. A divergent frozen combo record must
    # refuse through the #533/#568 surface AND NAME the diverged rule — the
    # capability that justifies carving a 12-byte record instead of spending ADR
    # 0009 claim 2's 4-byte digest alone; without it the record buys display
    # only. The legacy legs pass hadFrozenState=1 so the gate returns before any
    # generation dispatch, which keeps this row ROM-free while exercising the
    # exact early-return path the O5 transitional writer has to sit ahead of.
    redship_add_test(NAME MMComboSettingsGate COMMAND redship --test mm-combo-settings-gate)
    # Cross-game session invalidation (#440). A soft reset or a new game must
    # retire the previous session's frozen blobs, shadows and gComboCtx
    # crossings — while a cross-game arrival and a legitimate existing-slot
    # load must still restore. Also the single-player half of the netplay
    # blocker (#460): a stale sharedItemsTagged carries another player's grants
    # from a dead room into a fresh seed.
    redship_add_test(NAME SessionInvalidation COMMAND redship --test session-invalidation)
    # Netplay 1a (ADR 0005, #460): sourced-grant model locks — cursor
    # idempotency, switch-free received-order redemption, loud overflow with
    # redeemed-slot reclamation, and .redsave durability + reset atomicity.
    redship_add_test(NAME GrantIdempotency COMMAND redship --test grant-idempotency)
    redship_add_test(NAME GrantRedeemNoSwitch COMMAND redship --test grant-redeem-no-switch)
    redship_add_test(NAME GrantOverflow COMMAND redship --test grant-overflow)
    redship_add_test(NAME GrantPersistence COMMAND redship --test grant-persistence)

    # Netplay grant relay (ADR 0007, #460). Registered only when the relay is
    # built, because with RSBS_NETPLAY=OFF the code under test does not exist —
    # a row here would fail rather than skip. The netplay-default-off CI job
    # builds with the flag ON and runs these; every other job stays default.
    #
    # What these lock, and the honest limit, is stated at the top of
    # src/common/tests/test_netplay_relay.c: they drive the real codec and the
    # real state machine over a mock ledger with multi-server's semantics, so
    # they prove our SEMANTICS but not our admissibility to the real wire.
    # Unlike the Archipelago case (ADR 0006 §2b) there is no external
    # gatekeeper, so a framing mismatch is a defect we can fix, not a wall.
    if(RSBS_NETPLAY)
        redship_add_test(NAME RelayWireFormat COMMAND redship --test relay-wire-format)
        redship_add_test(NAME RelayLoopback COMMAND redship --test relay-loopback)
        redship_add_test(NAME RelayCatchup COMMAND redship --test relay-catchup)
        redship_add_test(NAME RelayBackpressure COMMAND redship --test relay-backpressure)
        redship_add_test(NAME RelaySuspendLatch COMMAND redship --test relay-suspend-latch)
    endif()
    redship_add_test(NAME ArchiveHotswapLogic COMMAND redship --test archive-hotswap-logic)
    # #560 archive-handle contention lock: 4 loader threads + 1 hot reader
    # through the REAL ResourceManager against the soh.o2r that #562 mounts
    # in-tier, asserting no concurrent cold load ever returns null / init-data
    # type 0 / bytes differing from a single-threaded read. Deterministic
    # regression tripwire for the per-archive mutex in the libultraship fork —
    # on the unfixed archive layer (one shared, unlocked zip_t) it fails within
    # a few hundred loads. Display-free: the test's own threads are the
    # concurrency, so it needs no Fast3dWindow and runs in this tier.
    #
    # SKIP_RETURN_CODE: the netplay-relay job re-runs this label WITHOUT
    # archives on purpose (the tier's archive-less control, #562); there the
    # row self-skips (exit 77) instead of going red. That skip cannot mask a
    # staging regression — RandoGenFullInit hard-fails on exactly that
    # condition in the rando tier.
    redship_add_test(NAME ZipContention COMMAND redship --test zip-contention)
    set_tests_properties(ZipContention PROPERTIES SKIP_RETURN_CODE 77)
    # #577 cross-game model resolution lock: with ONLY OoT brought up, mount the
    # curated cross-game archive and assert an MM-exclusive model's display list
    # parses and every reference in its command stream resolves out of a non-OoT
    # archive, with no raw segmented texture reference left (those resolve
    # against the HOST game's segment table — the OoTMM kObjectPatches[] hazard,
    # and the one real objection to cross-game rendering).
    #
    # SKIP_RETURN_CODE: redship-oot.o2r only exists once GenerateRedshipOtr has run,
    # which needs BOTH games extracted. A single-game or archive-less tree skips
    # instead of going red, same convention as ZipContention above.
    #
    # RSBS_CROSSGAME_MODEL_PATH overrides which curated display list is walked.
    # It exists so the raw-segmented-texture assertion can be shown to fire
    # without a rebuild — curate an object that has one, point the variable at
    # it, watch the row go red. Unset in the shipped row, on purpose.
    redship_add_test(NAME CrossGameModel COMMAND redship --test crossgame-model)
    set_tests_properties(CrossGameModel PROPERTIES SKIP_RETURN_CODE 77)
    # #577 M1 curated-archive mount lock: the curated archive is split per
    # direction (redship-oot.o2r = MM content OoT draws, redship-mm.o2r = OoT
    # content MM draws), and each half must be mounted on its game's arrival
    # with that game's identity -- the per-archive factory dispatcher parses by
    # it -- and under that game's mods. Drives the production
    # Combo_EnsureGameArchivesLoaded over synthetic stand-ins (ROM-free), plus a
    # leg over the real generated halves that skips itself when they are absent.
    # Same SKIP_RETURN_CODE policy: needs soh.o2r for the shared bring-up.
    redship_add_test(NAME CuratedArchiveMount COMMAND redship --test curated-archive-mount)
    set_tests_properties(CuratedArchiveMount PROPERTIES SKIP_RETURN_CODE 77)

    # #595 curated-archive mount-order lock: soh.o2r and 2ship.o2r — the two
    # archives WE generate from in-tree custom assets — collided on 595 paths,
    # 21 differing in content, in the one flat ArchiveManager both are mounted
    # into. Last-added-wins meant chest-corner textures (and three accessibility
    # text banks, and Fast3D's four default shaders) depended on which game
    # booted first. This row mounts both archives BOTH WAYS ROUND and requires
    # every path to resolve to identical bytes either way, with anti-vacuity
    # guards on the archive sizes and on the collision set being non-empty.
    #
    # #593 mod-survival lock: EnsureGameArchivesLoaded re-adds the destination
    # game's base archives on every switch, which put them back on top of the
    # player's mods and silently revoked every override. This row drives the
    # production Combo_EnsureGameArchivesLoaded and carries its own
    # empty-registry negative control.
    #
    # Same SKIP_RETURN_CODE policy as ZipContention: the netplay-relay job
    # re-runs this label without archives on purpose.
    redship_add_test(NAME CuratedArchiveOrder COMMAND redship --test curated-archive-order)
    set_tests_properties(CuratedArchiveOrder PROPERTIES SKIP_RETURN_CODE 77)
    redship_add_test(NAME ModArchiveSurvivesSwitch COMMAND redship --test mod-survives-switch)
    set_tests_properties(ModArchiveSurvivesSwitch PROPERTIES SKIP_RETURN_CODE 77)
    # #981: the resource cache is keyed by owner as well as path, and each game
    # runs under its own owner. Two temporary O2R zips with different Blob
    # contents at one path, loaded under two owners through the fork's
    # ResourceManager::SetDefaultCacheOwner: each owner keeps its own bytes, and
    # the first keeps its original object. ROM-free and archive-free.
    redship_add_test(NAME ResourceCacheOwner COMMAND redship --test resource-cache-owner)
    # #1040 R4: UnloadResources with an explicit owner in its ResourceFilter
    # unloads that owner's entry and leaves the default owner's alone (the fork's
    # UnloadResourcesProcess once took mDefaultCacheOwner instead). ROM-free.
    redship_add_test(NAME ResourceCacheOwnerUnloadFilter COMMAND redship --test resource-cache-owner-unload-filter)
    # #1176: Majora's Mask registers its SkelAnimes with OoT's skeleton patcher,
    # whose Alt Assets update must not write skeletonHeader (OoT-only, trailing)
    # past an MM SkelAnime. Guard word after an MM-sized SkelAnime, plus the
    # registration's game tag. ROM-free.
    redship_add_test(NAME SkeletonPatcherMMLayout COMMAND redship --test skeleton-patcher-mm-layout)
    # #1040 R1: OoT's Cosmetics Editor patches display lists only while OoT
    # runs (under MM it would write MM's owner's copies); a change made under MM
    # is owed to OoT and paid once on OoT's next frame. ROM-free.
    redship_add_test(NAME CosmeticsPatchOwnerGate COMMAND redship --test cosmetics-patch-owner-gate)
    # #987: re-adding a mounted archive path (every game switch does) mounts
    # nothing new and keeps newest-wins. Two temporary O2R zips added and
    # re-added by path: archive count, game-version list and mount order
    # asserted. ROM-free and archive-free.
    redship_add_test(NAME ArchiveAddDedup COMMAND redship --test archive-add-dedup)
    # #1190: a re-added .otr releases the MPQ of the copy it replaced (boot
    # re-adds every mod after the curated half). A one-file MPQ written with
    # StormLib, re-added eight times; the process's open handle count must grow
    # by less than eight. ROM-free and archive-free.
    redship_add_test(NAME OtrReaddReleasesHandle COMMAND redship --test otr-readd-releases-handle)
    # #1352: the Fast3D texture cache frees map nodes (TextureCacheClear,
    # TextureCacheDelete, LRU eviction) that mRenderingState.mTextures may still
    # point at, and GfxSpTri1 then writes sampler state through the freed node.
    # A standalone Fast::Interpreter over a stub rendering API drives each free
    # and requires the slots to read null, and the bucket count to stay fixed
    # while the cache fills (the LRU holds map iterators). ROM-free, no display.
    redship_add_test(NAME TextureCacheFreedNode COMMAND redship --test texture-cache-freed-node)
    # #1384: the libultraship hardening batch, on the parts that run headless.
    # Config::Save must stage a temporary file and rename it (a blocked staging
    # path leaves the live config byte-identical); a tile on two empty TMEM
    # slots caches and uploads nothing, and one on an empty slot imports the
    # other slot's texture; gfx_check_image_signature rejects out-of-range
    # addresses. ROM-free, no display, no context.
    redship_add_test(NAME LusHardening COMMAND redship --test lus-hardening)

    # #605 curated-archive GENERATOR lock: make_redship_otr.py must refuse a
    # curated model whose display list carries a raw segmented texture
    # reference, not just a path collision (#602) or a dispatched resource
    # type (#603). Drives the real generator script as a subprocess against a
    # known-bad object (objects/object_slime/gChuchuEyesDL, the #577 spike's
    # own counterfactual) and, as a positive control, the real shipped
    # manifest. Same SKIP_RETURN_CODE policy: needs both extracted archives
    # and a configured Python interpreter.
    redship_add_test(NAME CuratedArchiveGenerator COMMAND redship --test curated-archive-generator)
    set_tests_properties(CuratedArchiveGenerator PROPERTIES SKIP_RETURN_CODE 77)
    # #806 in-app curated-archive lock: packaged builds have no GenerateRedshipOtr,
    # so the game itself generates both halves after extraction
    # (src/common/curated_archives.cpp). ROM-free: over synthetic archives the
    # C++ generator must write the same entries, payloads and stamp as
    # make_redship_otr.py for the same manifest, refuse what it refuses (writing
    # nothing), and regenerate a missing or stale-stamped half while leaving a
    # current one untouched. A further leg compares both generators over the real
    # extracted archives and reports itself skipped when they are not staged.
    redship_add_test(NAME CuratedArchiveInApp COMMAND redship --test curated-archive-inapp)
    # Unified save (.redsave) headless tests — Phase 2 T6 (#35)
    redship_add_test(NAME SaveRoundtripTiers COMMAND redship --test save-roundtrip-tiers)
    redship_add_test(NAME SaveHeader COMMAND redship --test save-header)
    redship_add_test(NAME SaveHasDelete COMMAND redship --test save-has-delete)
    redship_add_test(NAME SaveVersionReject COMMAND redship --test save-version-reject)
    redship_add_test(NAME SaveSizeMismatch COMMAND redship --test save-size-mismatch)
    redship_add_test(NAME SaveLegacySize COMMAND redship --test save-legacy-size)
    redship_add_test(NAME SaveCrcCorrupt COMMAND redship --test save-crc-corrupt)
    # REFUSED-state locks (#533): a .redsave that fails validation (CRC,
    # truncation, wrong header.slot, future version) is QUARANTINED (renamed
    # aside byte-exact with a reason suffix, never overwritten), the refusing
    # session takes a per-slot write latch so the next autosave cannot destroy
    # the evidence, file-create quarantines before its first write, and the
    # slot surface reports ABSENT / VALID / REFUSED as three different facts.
    # Counterfactual: revert the latch and SaveWriteLatch's direct Save() call
    # rename-overwrites the corrupt fixture — the exact #533 data loss.
    redship_add_test(NAME SaveRefusedQuarantine COMMAND redship --test save-refused-quarantine)
    redship_add_test(NAME SaveWriteLatch COMMAND redship --test save-write-latch)
    redship_add_test(NAME SaveArmOnCreate COMMAND redship --test save-arm-on-create)
    redship_add_test(NAME SaveRefusedMeta COMMAND redship --test save-refused-meta)
    # Tier-1 (ComboContext) format headroom — Phase 3 Wave 1. The loader used to
    # demand comboSize == sizeof(ComboContext) exactly, so the moment Lane A
    # widens sharedItems to carry an origin-game tag, every existing .redsave
    # would stop loading with no message to the user. These lock the migration:
    # a pre-headroom Tier-1 still loads and zero-extends, the record size is
    # fixed and padded so growth does not move it, and an oversized record is
    # refused rather than truncated.
    redship_add_test(NAME SaveComboLegacyRecord COMMAND redship --test save-combo-legacy-record)
    redship_add_test(NAME SaveComboRecordFixed COMMAND redship --test save-combo-record-fixed)
    redship_add_test(NAME SaveComboOversize COMMAND redship --test save-combo-oversize)
    # Save format 6 (the clean break, #1510/#1512/#1513/#1514): SaveLayoutPins prints
    # every sizeof/offsetof pin of src/common/save_layout_pins.h as "[LAYOUT]
    # <name>=<decimal>" ("[LAYOUT] UNPINNED <name>" while a pin is 0, which passes);
    # the pins are filled from all three CI legs and then fail the build when a
    # field moves. SaveFormatV6Fixture loads the committed format-6 .redsave
    # (tests/fixtures/save-format-6) and reads every field it wrote by name; it
    # prints "[FIXTURE] absent" and passes until the fixture and its REQUIRED
    # marker are committed (RSBS_WRITE_SAVE_FORMAT_V6_FIXTURE=1 authors it).
    redship_add_test(NAME SaveLayoutPins COMMAND redship --test save-layout-pins)
    redship_add_test(NAME SaveFormatV6Fixture COMMAND redship --test save-format-v6-fixture)
    # Origin-tagged shared items (ADR 0002): the array carved out of reserved[]
    # must round-trip byte-exact, and SaveComboLegacyRecord's crafted "legacy"
    # length is pinned to the pre-carve prefix (RSBS_COMBO_CONTEXT_PRECARVE_SIZE)
    # so the carve cannot silently widen what that test calls legacy.
    redship_add_test(NAME SaveTaggedItems COMMAND redship --test save-tagged-items)
    # The shared-item overflow (operator ruling 2026-10-27; Refs #1222): the outbox is one
    # logical array, the fixed 64 slots then an overflow segment carried as the .redsave
    # Tier-5 block (format v5). Crossings past 64 record and round-trip in order, a v4
    # file is refused as an older version (save format 6), and room runs out only at the
    # logical capacity.
    redship_add_test(NAME SaveSharedItemOverflowRoundtrip COMMAND redship --test save-shared-item-overflow-roundtrip)
    redship_add_test(NAME SaveSharedItemOverflowLegacy COMMAND redship --test save-shared-item-overflow-legacy)
    # The #785 moon-crash reset restores the overflow segment with the fixed slots (#1264 review N1).
    redship_add_test(NAME SaveSharedItemOverflowResetRestore COMMAND redship --test save-shared-item-overflow-reset-restore)
    redship_add_test(NAME SharedItemOverflowOrder COMMAND redship --test shared-item-overflow-order)
    redship_add_test(NAME SharedItemOverflowHasRoom COMMAND redship --test shared-item-overflow-has-room)
    # The .redsave commit choke point (#537/#531): every commit is a
    # game-thread-marshalled snapshot with a monotonic generation stamped into
    # both durable artifacts; the write phase reads no live state (the torn
    # .redsave becomes unrepresentable), and load compares the two artifacts'
    # stamps to detect freshness divergence.
    redship_add_test(NAME CommitGenerationMonotonic COMMAND redship --test commit-generation-monotonic)
    redship_add_test(NAME CommitTornWrite COMMAND redship --test commit-torn-write)
    redship_add_test(NAME CommitGenerationOrder COMMAND redship --test commit-generation-order)
    redship_add_test(NAME CommitGenerationSkew COMMAND redship --test commit-generation-skew)
    # Whole-file commit (#589, operator ruling 2026-08-04) — the read half of
    # the same machinery. A durable save-and-quit in EITHER half commits BOTH
    # halves at ONE generation, and on load the newest WHOLE commit wins: its
    # Tier-2 is armed and delivered over OoT's older .sav. That is what
    # structurally retires #531 (a durable RSBS_SHARED_ITEM_REDEEMED record
    # outliving the item it accounts for = permanent loss of a progression
    # item). Counterfactual: drop the Tier-2 arming from LoadSlot and
    # WholeFileRedeemedItem goes red on the assertion that names the loss.
    redship_add_test(NAME WholeFileCommit COMMAND redship --test whole-file-commit)
    redship_add_test(NAME WholeFileRedeemedItem COMMAND redship --test whole-file-redeemed-item)
    # The frozen COMBO-LEVEL rule record (#498, ADR 0011 increment 1): 16 bytes
    # out of reserved[124] -> reserved[108], carved at .redsave offsets 880
    # (comboSettingsHash, ADR 0009 claim 2 spent exactly as reserved) and 884
    # (ComboSettingsRecord, ADR 0011 claim 10). ComboSettingsCanonical is the
    # golden-vector row and it is the one #574's cross-peer identity handshake
    # will inherit: the digest input is pinned byte-for-byte precisely so a
    # struct-layout or endianness change is a red test rather than a silently
    # different world identity on one peer's build.
    redship_add_test(NAME ComboSettingsFormat COMMAND redship --test combo-settings-format)
    redship_add_test(NAME ComboSettingsCanonical COMMAND redship --test combo-settings-canonical)
    # #1003: the fingerprint folds RSBS_GENERATOR_VERSION (red with the fold
    # removed), a pre-#1003 file still verifies, and the bag seed ignores the label.
    redship_add_test(NAME ComboGeneratorVersion COMMAND redship --test combo-generator-version)
    # #951: the project hash (SohUtils::Hash, Ship_Hash) folds bytes >= 0x80
    # unsigned, so a non-ASCII seed makes the same world on signed- and
    # unsigned-char targets. Pinned vectors; reverting either cast is red on x86.
    redship_add_test(NAME HashBytesUnsigned COMMAND redship --test hash-bytes-unsigned)
    # Clean save break part 2: placementHash, ootFinalPlacementHash and
    # mmPlacementHash fold only placed rows (OoT not RG_NONE, MM shuffled), so a
    # backport's checks behind an off option stop moving the goldens. Each game's
    # real fold over a synthetic table: unplaced rows leave it, placed rows move it.
    redship_add_test(NAME PlacementHashPlacedRows COMMAND redship --test placement-hash-placed-rows)
    redship_add_test(NAME ComboSettingsDivergence COMMAND redship --test combo-settings-divergence)
    redship_add_test(NAME ComboSettingsLegacyFreeze COMMAND redship --test combo-settings-legacy-freeze)
    # ADR 0011 increment 2 (+ #668): the six tier-4 gCombo.Rando.* keys and the pane.
    # ComboSettingsAuthoring proves the keys reach the record BEFORE the freeze
    # (the frozen record is what the player authored), that the defaults still
    # reproduce the shipped record and its pinned fingerprint byte for byte
    # (which is why the GOLDEN rows do not move — this parenthesis used to name
    # "SeedDeterminism / MMRandoGen / HeadlessForeignDigest", of which the first
    # cannot detect a move at all and the last is not a CTest row; #688), that an
    # out-of-space store value resolves to the default and never
    # to a new enumerator, and that the writers refuse once frozen — the gate
    # is on the writers, not the widget (ADR 0004 §6). ComboSettingsWindow is
    # the common-owned pane's headless lock (ADR 0008). Both need the
    # display-free shared bring-up (the keys live in the CVar store) and run in
    # this ROM-free tier.
    redship_add_test(NAME ComboSettingsAuthoring COMMAND redship --test combo-settings-authoring)
    redship_add_test(NAME ComboSettingsWindow COMMAND redship --test combo-settings-window)
    # #655 moved the PRESENTATION into the one live menu: the six keys are rows —
    # in the tier-4 Combo section's Cross-Game Rules page since #497 step 6 moved
    # them off their interim host in SohMenuRandomizer.cpp — and the pane above is
    # registered but no longer opened by anything. ComboSettingsRows
    # builds a SohMenu headless, calls the real AddMenuCombo(), and drives
    # the rows' PreFuncs/Callbacks — so it locks the three ways a presentation
    # move goes wrong silently: a missing row, a CVar-typed row that writes the
    # store itself and never reaches the freeze gate, and a frozen row that shows
    # the CVar instead of the record the world was built from (ADR 0004 §4.2,
    # §6 state 4).
    redship_add_test(NAME ComboSettingsRows COMMAND redship --test combo-settings-rows)
    redship_add_test(NAME Context COMMAND redship --test context)
    # F10 hot-swap freeze/consume contract (#364): the hotkey path must freeze
    # the DEPARTING game (or refuse the switch), and a consumed frozen state
    # must be retired so it can never be re-applied. Before the fix, one
    # entrance switch left a blob that every later F10 return silently rolled
    # the player back to.
    redship_add_test(NAME HotSwapFreeze COMMAND redship --test hotswap-freeze)
    # MM scene-command parse + execute regressions — display-free, no ROM
    # archives (#344). Parse checks the wire format; execute runs the commands
    # against a PlayState and asserts the spawn-path pointers/fields populate.
    redship_add_test(NAME MMSceneParse COMMAND redship --test mm-scene-parse)
    redship_add_test(NAME MMSceneExecute COMMAND redship --test mm-scene-execute)
    # Sequence-map capacity bounds (#371, #378). The rest of AudioLoad_Init
    # needs a booted audio heap and real archives, but both bugs were
    # bound-arithmetic bugs, so the capacity computation was factored into pure
    # helpers this test calls directly — display-free, ROM-free.
    redship_add_test(NAME SeqMapBounds COMMAND redship --test seq-map-bounds)
    # Sound font ids in 16 bits in both games (#1743, SoH 9308ba794; #1467 item 1, 2Ship 818e7a6bb): the pure helpers
    # (custom font ids past 255, the widened fields, FONT_ID_NONE, the streamed CRC, MM's permanent cache, the
    # by-value SequenceData layout, the font-map bound), then sequences parsed by the one shared factory from a
    # temporary O2R and read through MM's by-value path. Display-free shared bring-up, ROM-free, generates nothing.
    redship_add_test(NAME AudioFontIds COMMAND redship --test audio-font-ids)
    # MM sequence replacement (W6-AUDIO-SEQ, #1239): MM's lookup answers from MM's namespaced replacement keys, a
    # colliding sfxKey under SoH's spelling leaves MM alone, and SoH's randomize combobox reaches MM's hooks. ROM-free.
    redship_add_test(NAME MMAudioEditorReplacement COMMAND redship --test mm-audio-editor-replacement)
    # SoH Audio Editor backport O12 (SoH #5685, #6608, #7372): the missing music rows (Seal of Six Sages, the
    # Ending group, Hyrule Field Morning), the Ending group's authentic count, and a row set to "None" answering
    # NA_BGM_DISABLED from the replacement lookup. ROM-free.
    redship_add_test(NAME OoTAudioEditorEntries COMMAND redship --test oot-audio-editor-entries)
    # OoT pause-menu item age table bounds (#983). OoT_Play_Init writes
    # gItemAgeReqs[ITEM_ROCS_FEATHER] (0x9C) and the pause menu reads it, but
    # the table held the 86 vanilla entries. Asserts the count the defining TU
    # exports covers that index and every u8 ItemID. Display-free, ROM-free.
    redship_add_test(NAME ItemAgeReqsBounds COMMAND redship --test item-age-reqs-bounds)
    # OoT item-action table bounds (#984). OoT_Player_ItemToItemAction indexes the static
    # sItemActions[] with an ItemID, and ITEM_ROCS_FEATHER (0x9C) sat 94 bytes past its
    # 62 vanilla entries. Asserts the count and entries z_player.c exports cover every u8
    # ItemID. Display-free, ROM-free.
    redship_add_test(NAME ItemActionsBounds COMMAND redship --test item-actions-bounds)
    # OoT audio producer init-guard (#365). The shared OTRAudio_Thread runs
    # OoT_AudioMgr_CreateNextAudioBuffer whenever MM's synth is inactive — every
    # MM frame before MM audio boots, and the mid-switch window where OoT is
    # suspended with gAudioContextInitalized == false. Without the guard that
    # drove the DMA/load/synth path against a torn-down context; the guard makes
    # it the no-op the thread's silence contract already assumes. Locks the
    # no-op via the producer's task counter (see test_oot_audio_init_guard.c).
    redship_add_test(NAME OoTAudioInitGuard COMMAND redship --test oot-audio-init-guard)
    # MM live volume apply (#1235). MM reads the five volume keys only in MM_AudioMgr_Init,
    # once per bring-up, and SoH's slider callbacks moved only OoT's players, so a slider
    # moved after MM's first init reached MM after a restart. Drives the bridge's
    # reapply with MM's audio down (a no-op) and up (each player at its key's percent).
    # Display-free and ROM-free: the port scales are floats in MM's static audio context.
    redship_add_test(NAME MMVolumeLiveApply COMMAND redship --test mm-volume-live-apply)
    # Gameplay round-trip phase watchdog (#376 item 4). The round-trip repro it
    # guards is ROM-gated, but the watchdog decision is pure — this row proves,
    # ROM-free, that the budget is wall-clock and stays under the CTest TIMEOUT
    # so its diagnostic dump can fire before the hard wall-clock kill (the old
    # frame budget of 4080 frames could not).
    redship_add_test(NAME GpWatchdog COMMAND redship --test gp-watchdog)
    # Stderr-capture read-after-write lock (#901). The paired drives judge their
    # own stderr lines through a pipe drained by a reader thread; a query taken
    # right after the write used to read before the reader caught up ("creation-
    # complete line absent" on a passing creation). Locks, ROM-free and under a
    # loaded reader, that every query sees the line its caller just wrote.
    redship_add_test(NAME StderrCaptureSync COMMAND redship --test stderr-capture-sync)
    # The paired-creation rows' single-bag watcher (#1135). Since #1116 a creation
    # on a world waiting at its general pass is completed by Generate's own
    # completion, which logs "[OoT] paired completion: single bag" instead of
    # "[OoT] creation event: single bag". Locks, ROM-free through the real tee,
    # that the watcher accepts that line and still refuses when neither exists.
    redship_add_test(NAME PfcCreationBagLine COMMAND redship --test pfc-creation-bag-line)
    # Active-thread-queue contract (#385). soh/stubs.c's empty-bodied
    # __osGetActiveQueue returned the return register, and both games' fault
    # handlers walk that as a thread list — so the crash handler was itself
    # liable to crash. Locks non-NULL, bounded termination at the priority == -1
    # sentinel, and call-to-call stability.
    redship_add_test(NAME ActiveQueue COMMAND redship --test active-queue)
    # MM cross-game resume contracts (games/mm/2s2h/mm_resume_state_test.cpp):
    # a resume must re-arm the (by-design leaked) system arena for the cold
    # gamestate-chain boot, and Play_Init's startup-entrance consumption must
    # restore the frozen save the boot chain wiped — the cycle-2 re-entry
    # crash + save-continuity faults caught by the int-gameplay-roundtrip
    # soak (docs/ci-gameplay-repro-postmortem.md).
    # MM must bind its OWN Ship_ExtendedCulling* bodies (#382) — OoT's index
    # Actor::projectedPos 8 bytes earlier than MM's Actor puts it, and only one
    # definition survived the link, so there was no ODR error to catch it.
    redship_add_test(NAME MMCullingBinding COMMAND redship --test mm-culling-binding)
    # MM GameInteractor shim (#395): MM-side hook registration must go through
    # the MM-owned extern "C" shim; registering through MM's larger view of
    # the shared class writes ~60-92 bytes past OoT's 4-byte allocation.
    redship_add_test(NAME MMGIShim COMMAND redship --test mm-gi-shim)
    # MM notification bridge (#427 item 1): MM's BenGui/Notification.cpp is
    # excluded, so MM's toasts render on OoT's overlay. They used to bind OoT's
    # identically-mangled Notification::Emit with MM's own Options — safe only
    # while both ports' structs stayed layout-identical, and unlockable at link
    # time (one Emit definition survives, so no link error can catch a
    # divergence). This drives the explicit ComboNotification bridge that
    # replaced that coincidence and checks the toast that lands in OoT's store,
    # and still compares the two ports' Options layouts: both trees declare the
    # type, so their implicit ctor/dtor COMDAT-fold whether or not the struct
    # itself crosses.
    redship_add_test(NAME MMNotificationBinding COMMAND redship --test mm-notification-binding)
    # MM scaled framebuffer draw (#386): MM's framebuffer_effects.c is excluded,
    # so MM's FB_DrawFromFramebufferScaled bound OoT's surviving body, which
    # reads OoT_gScreenWidth/Height. MM's dimensions diverge (HiRes 576 with the
    # Bombers' Notebook open vs OoT's 320), so the shared body mis-scales MM's
    # VisFbuf draw. This locks MM's call to its own MM_-dimension body (only one
    # definition survived, so no link error could catch the cross-bind).
    redship_add_test(NAME MMFbEffectsBinding COMMAND redship --test mm-fb-effects-binding)
    # MM flash page-table OOB from the 0xFF fileNum sentinel
    # (games/mm/2s2h/mm_flash_filenum_test.cpp). A cross-game MM session runs
    # with gSaveContext.fileNum == 0xFF (no real file slot); the moon-crash reset
    # and the owl-delete write it fires index gFlashSave*Pages /
    # gFlashOwlSave*Pages by fileNum * FLASH_SAVE_MAIN_MULTIPLIER, so 0xFF runs
    # hundreds of entries past the tables' end, and the reset copies the garbage
    # over the live save (spawn-as-Fierce-Deity / all-Ocarina corruption).
    # Display-free and ROM-free, so it runs in this redship tier.
    redship_add_test(NAME MMFlashFileNumOob COMMAND redship --test mm-flash-filenum-oob)
    # MM's redship-native unified-save capture (#35 follow-up,
    # games/mm/2s2h/mm_unified_save_test.cpp). MM persists nothing in
    # single-exe: 2s2h/SaveManager/*.cpp is filtered out of the link and the
    # replacement flash stubs are a -1 read plus an EMPTY write, so the only
    # thing that ever deposited MM bytes into the cross-game shadow was the
    # departure freeze on a portal crossing. An operator .redsave confirmed it:
    # Tier-2 had 16647 non-zero bytes, Tier-3 was 65536 zeros. Locks slot
    # normalization (0xFF must mean "no slot", never clamp), the no-slot no-op,
    # the round trip through a real file, sourceGame == GAME_MM, and that the
    # capture is FULL-WIDTH rather than the sizeof(Save) prefix the excluded
    # file used. Display-free and ROM-free, so it runs in this redship tier.
    redship_add_test(NAME MMUnifiedSaveCapture COMMAND redship --test mm-unified-save-capture)
    # #926 (src/common/tests/test_scratch_concurrent.c): two copies of each
    # save-writing row at once, as two worktrees' tiers overlap on one machine,
    # and both must pass. Those rows kept their .redsave files in a FIXED
    # directory under the shared temp directory, so the copies emptied and
    # renamed into each other's files ("Access is denied"); each process now has
    # its own (src/common/test_scratch.h). Display-free and ROM-free.
    redship_add_test(NAME TestScratchConcurrent COMMAND redship --test test-scratch-concurrent)
    # #824, #925: two rows of one build directory share its working directory, and
    # every save-writing row but the six above still wrote a fixed name there (and
    # SoH's Save/file<N>.sav is there too). This row plants a file under every such
    # name and a directory under every Save/file<N>.sav, then runs the slot-0
    # subtests of #925 and the foreign-item and .redsave rows of #824 back to back
    # in one process each: a row that still shares its working directory fails.
    # #1641: a third group (curated-archive-inapp and the rows that, like it,
    # emptied a fixed folder of their own there) must leave a sentinel folder under
    # each of those names untouched. Display-free and ROM-free. 240 s: the new
    # group runs make_redship_otr.py several times when Python is configured.
    redship_add_test(NAME TestScratchPoisonedCwd COMMAND redship --test test-scratch-poisoned-cwd TIMEOUT 240)
    # #1692: a row given a private home (RSBS_TEST_HOME, src/common/test_home.h) works
    # and writes only there. CMake/CheckRowHome.cmake runs the row-home-probe dispatch
    # in scratch folders under <build>/row-home-isolation: (a) it enters its home,
    # seeds it with the staged config and leaves the starting folder as it was; (b)
    # with no config to seed it still runs; (c) started outside RSBS_TEST_HOME_FROM it
    # keeps its folder; (d) two probes at once, one folder, two homes, each writes only
    # its own; (e) an executable outside RSBS_TEST_HOME_FROM is refused (not macOS);
    # (f) a seed that cannot be copied is refused. Display-free, ROM-free, no
    # Ship::Context. A meta row: the two dispatches are row-less (exempt below).
    redship_add_test(NAME RowHomeIsolation
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DSCRATCH_DIR=${CMAKE_BINARY_DIR}/row-home-isolation
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckRowHome.cmake
        TIMEOUT 120)
    redship_test_exempt(row-home-probe "Driven by RowHomeIsolation (CMake/CheckRowHome.cmake); skips without its env")
    redship_test_exempt(row-home-probe-pair "Driven by RowHomeIsolation (CMake/CheckRowHome.cmake); skips without its env")
    redship_test_not_generating(row-home-probe "Reports its directories and writes six small files; no seed")
    redship_test_not_generating(row-home-probe-pair "Spawns two row-home-probe children; no seed")
    # #564 V18 (games/mm/2s2h/mm_save_failure_surface_test.cpp): an MM save that
    # cannot commit (no active slot, a latched slot, a failed write) is shown to
    # the player as a "Save failed:" toast, once per cause, instead of running its
    # success ceremony with only a stderr line behind it. Display-free, ROM-free.
    redship_add_test(NAME MMSaveFailureSurface COMMAND redship --test mm-save-failure-surface)
    # #564 V21 (games/mm/2s2h/mm_new_save_guard_test.cpp): MM may not author a
    # new save over an open paired file. MM_Sram_InitNewSave and MM's file-select
    # new-file path refuse over a resident combo session (the paired creation
    # event and an arrival's boot chain are exempt), and MM's TitleSetup retires
    # the session first, as OoT's title does. Display-free, ROM-free.
    redship_add_test(NAME MMNewSaveSessionGuard COMMAND redship --test mm-new-save-session-guard)
    # MM's capture must not advance the SHARED-RESOURCE POOL for a commit the
    # write latch refuses (#591, games/mm/2s2h/mm_capture_harvest_gate_test.cpp).
    # MM_Combo_CaptureSaveToUnifiedSlot harvested rupees/hearts/magic/ammo into
    # gComboCtx.sharedResources BEFORE RsbsSave_Save checked the #533/#568
    # armed-session latch, so an un-established or REFUSED slot still moved the
    # pool and the RAM watermark table for a record that never reached disk.
    # Apply ASSIGNS the consumable kinds, so the far game materialized that
    # phantom balance verbatim at the next arrival; the monotonic tiers it also
    # raised could never decay back out. Display-free and ROM-free.
    redship_add_test(NAME MMCaptureHarvestGate COMMAND redship --test mm-capture-harvest-gate)
    # Same class as MMCaptureHarvestGate above (#591/#600), on OoT's OnExitGame
    # seam (#606, games/oot/soh/oot_exit_harvest_gate_test.cpp): the
    # SaveManager.cpp OnExitGame GameInteractor hook harvested OoT's shared
    # cross-game resources BEFORE RsbsSave_Save checked the #533/#568
    # armed-session latch, so an un-established or REFUSED slot still moved
    # the pool and the RAM watermark table for a record that never reached
    # disk. OoT's OTHER staging seam (SaveSection, ~:1553) already guarded the
    # identical sequence; OnExitGame was the one seam left unguarded.
    # Display-free and ROM-free, so it runs in this redship tier.
    redship_add_test(NAME OoTExitHarvestGate COMMAND redship --test oot-exit-harvest-gate)
    # ADR 0009 decision 4b (#590/#625, games/mm/2s2h/mm_death_decline_autosave_test.cpp):
    # MM's cross-game game-over "don't continue" exit is an AUTOSAVE POINT iff
    # the Autosave enhancement is on -- a whole-file commit through the #569
    # choke point taken AFTER the #625 revive, and the enhancement's interval
    # clock reset -- and writes NOTHING at the death moment with it off. Locks
    # both halves of the iff against the real MM_Combo_GameOverExitToOoT, the
    # gameMode (not fileNum) gate, the #533/#568 latch (a refused commit is not
    # an autosave: no file, no clock reset, no pool movement), and the
    # cross-game gate that keeps standalone 2ship vanilla. Display-free and
    # ROM-free; needs the shared bring-up only for CVarSetInteger.
    redship_add_test(NAME MMDeathDeclineAutosave COMMAND redship --test mm-death-decline-autosave)
    # MM single-exe hook dispatch (#511, #438): the COND_HOOK/COND_ID_HOOK
    # macros park registrations in the MM-owned S2H::GameHooks registry, but
    # ShouldActorInit / OnActorInit / OnActorDraw / OnOpenText dispatched
    # through the upstream GameInteractor_Execute* names, which reach OoT's
    # active-game-gated wrappers or src/common/mm_stubs.c no-ops. 21 TUs'
    # ShouldActorInit registrants (EnBox's chest-content rewrite among them) and
    # 24 TUs' OnOpenText registrants were registered and never run -- MM items
    # randomized while their models and dialog stayed vanilla. Display-free and
    # ROM-free, so it runs in this redship tier.
    redship_add_test(NAME MMHookDispatch COMMAND redship --test mm-hook-dispatch)
    # One layer earlier than the row above (#539): a hook is only as armed as the
    # registrar that (un)registers it, and MM's registrar map — S2H::ShipInit,
    # separate from OoT's since the #375 COMDAT-fold split — had no CVar-change
    # driver in the link. The unified menu's widgets call OoT's
    # ShipInit::Init(cvar), so a converged key like
    # gEnhancements.RememberSaveLocation re-armed OoT on the click and left MM
    # latched at its first-boot value for the rest of the process.
    # Display-free and ROM-free, so it runs in this redship tier.
    redship_add_test(NAME MMShipInitDriver COMMAND redship --test mm-shipinit-driver)
    # filePlaytime epoch injection (#513): SavingEnhancements_AdvancePlaytime is
    # called from plain C (z_sram_NES.c, z_kaleido_scope_NES.c) regardless of
    # hook wiring, and accrued now - lastTimeLog with lastTimeLog unseeded (0) --
    # the OnSaveLoad seeder was elided (#516) and the value is re-zeroed on
    # new-file paths -- writing a ~56-year Unix epoch into the PERSISTED
    # filePlaytime. Display-free and ROM-free, so it runs in this redship tier.
    redship_add_test(NAME MMPlaytimeSeed COMMAND redship --test mm-playtime-seed)
    # MM tracker registration surface (#392): the four MM tracker windows must
    # register on the shared Gui under "MM "-prefixed names (SoH owns the
    # unprefixed ones; Gui::AddGuiWindow rejects duplicates) and their
    # Draw/Update path must be inert unless MM is the active game — unified
    # gSaveContext storage means an ungated MM tracker reads OoT bytes through
    # MM's SaveContext layout.
    redship_add_test(NAME MMTrackersGui COMMAND redship --test mm-trackers-gui)
    # W6-DEV (#1238 slice 3): MM's Event Log window registers de-collided, toggles/closes via
    # gWindows.EventLog, gates on GAME_MM, and dispatches OnFlagUnset/OnSceneFlagUnset.
    redship_add_test(NAME MMDevViewersGate COMMAND redship --test mm-dev-viewers-gate)
    # OoT's twin (#797): the eight SoH windows that read or write OoT save/play
    # state (Save Editor, Value/Message Viewer, Gameplay Stats, the three
    # trackers, Time Splits) are built through OoTActiveGated<>, so their Draw,
    # Update and Port Menu embed paths run only while OoT is the running game.
    # Source scan of SohGui::SetupGuiElements + a ROM-free, display-free
    # tripwire, so it runs in this redship tier.
    redship_add_test(NAME OoTWindowsGate COMMAND redship --test oot-windows-gate)
    # Backport M2 (2Ship #1753): the mod menu's Enabled Mods child calls EndChild
    # whatever BeginChild returned. Source scan of mod_menu.cpp; ROM-free,
    # display-free.
    redship_add_test(NAME ModMenuChildScope COMMAND redship --test mod-menu-child-scope)
    # #1848 (slice of #1752): OoT Mod Menu group selection (SoH 5a322418f; Shift
    # range, including the std::min / std::max lines of 490e13616).
    # Creates its own ImGui context and drives Click, Ctrl-click, Shift-click and
    # OoT_ModMenu_DropSelectedHeadless; display-free and ROM-free.
    redship_add_test(NAME OoTModMenuGroupSelect COMMAND redship --test oot-mod-menu-group-select)
    # #935: libultraship's own Console `set` command (registered by the Console
    # window, so the #930 OoT wrapper does not cover it) fails the command on a
    # value it cannot parse instead of throwing out of Ship::Console::Run and
    # ending the process. ROM-free, display-free.
    redship_add_test(NAME ConsoleSetParseGuard COMMAND redship --test console-set-parse-guard)
    # Registrar coverage (#516): games/mm/2s2h/BenPort.cpp is excluded from the
    # single exe and was the SOLE caller of InitOTR's registration sequence, so
    # 2ship_enh (a plain STATIC archive) lost the TUs entirely -- CustomItem and
    # CustomMessage's RegisterHooks, RegisterSavingEnhancements and
    # RegisterAutosave were all 0-hit in redship.map, leaving every randomized
    # custom item uncollectable and every rando textbox on vanilla message
    # 0x004B. They are re-homed into MM_Rando_Init; this row drives that real
    # entry point and asserts each registry actually filled.
    #
    # It is NOT redundant with check-registrar-elision.sh's per-symbol
    # allowlist: that grep proves the symbols LINKED, which a call moved under a
    # never-true condition would still satisfy. It is also the only possible
    # gate on RegisterAutosave, whose name the script cannot attribute (OoT
    # ships a static twin at Enhancements/QoL/Autosave.cpp). Display-free and
    # ROM-free -- MM_Rando_Init gates its one asset-dependent call behind
    # MM_Rando_AssetsReady() -- so it runs in this redship tier.
    redship_add_test(NAME MMRegistrarCoverage COMMAND redship --test mm-registrar-coverage)
    # #618 (#516 Phase 3): the two entries BenPort's InitOTR list ends with,
    # OTRExtScanner and PlayerCustomFlipbooks_Patch, both depend on the SHARED
    # ExtensionCache having been re-scanned once MM's archives are mounted.
    # OTRExtScanner runs once, from OoT's InitOTR, with only OoT's archives
    # mounted, and MM's own copy is in the excluded BenPort.cpp — so MM's paths
    # were absent from the map ResourceMgr_FileExists answers from and MM's HD
    # gfxprint font and its static FD/Deku/Goron faces silently stayed vanilla.
    #
    # MMRegistrarCoverage above proves MM_Rando_Init REACHES both entries, in
    # order; it is ROM-free, so it cannot show the rescan finds anything. This row
    # mounts a real MM-side archive (2ship.o2r — mm.o2r is ROM-derived and never
    # staged on CI) and asserts the content contract: MM-owned paths appear, the
    # cache size grows by EXACTLY the reported number of new keys, a sampled set
    # of OoT-owned paths still resolves, a second rescan is a no-op, and both
    # scope directions add nothing where they should not.
    #
    # Same SKIP_RETURN_CODE policy as the other archive rows: the netplay-relay
    # job re-runs this label archive-less on purpose (#562), and the row also
    # self-skips when the staged archive cannot support a non-vacuous comparison.
    redship_add_test(NAME MMExtensionRescan COMMAND redship --test mm-extension-rescan)
    set_tests_properties(MMExtensionRescan PROPERTIES SKIP_RETURN_CODE 77)
    redship_add_test(NAME MMResumeArena COMMAND redship --test mm-resume-arena)
    redship_add_test(NAME MMStartupRestore COMMAND redship --test mm-startup-restore)
    # The cross-game arrival IS MM's intro event (#654, operator ruling
    # 2026-09-16). Vanilla MM proxies "the intro has not happened yet" off "no
    # Ocarina of Time" and degrades two first-cycle behaviours from it -- Termina
    # Field's EMPTY scene layer 5 (no enemies, no BGM) and the 5x first-cycle
    # clock -- and a combo arrival skips the intro that grants the ocarina, so an
    # MM half whose pairing is not a live rando one got the empty field forever,
    # with no Song of Time to leave the cycle. This row drives the extracted gate
    # (MM_Play_ShouldEmptyFirstCycleTerminaField), the grants
    # (MM_Play_GrantComboArrivalIntroRewards) for both a vanilla and a rando
    # pairing, and the real MM_Play_ConsumeStartupEntrance for the first-entry /
    # restored-return-leg split. Display-free and ROM-free, so it runs in this
    # redship tier.
    redship_add_test(NAME MMComboFirstCycle COMMAND redship --test mm-combo-first-cycle)
    # Pre-freeze discipline (#638, the agent tracker for #635; and #626). Both
    # games keep the CURRENT scene's flags in the live PlayState and copy them
    # into gSaveContext only on a scene transition (Actor_CleanupContext ->
    # Play_SaveCycleSceneFlags / Play_SaveSceneFlags). A cross-game departure
    # never reaches that copy -- the entrance switch freezes the instant
    # nextEntrance is assigned and then kills the gamestate without
    # Play_Destroy; F10 breaks the graph loop the same way -- so every flag set
    # during the final scene visit was frozen as unset and the pickup respawned
    # on the return leg. The MM row also locks #626: an F10 during MM's
    # game-over screen bypasses the kaleido death exit PR #625 guarded, froze
    # health == 0, and the suspend harvest handed OoT the shared CONSUMABLE bar
    # at zero. Each row drives the two REAL freeze drivers
    # (Combo_CheckEntranceSwitch, Combo_FreezeActiveGameForHotSwap) against a
    # calloc'd PlayState and reads the frozen blob back. Display-free and
    # ROM-free, so they run in this redship tier.
    redship_add_test(NAME MMSceneFlagFreeze COMMAND redship --test mm-scene-flag-freeze)
    redship_add_test(NAME OoTSceneFlagFreeze COMMAND redship --test oot-scene-flag-freeze)
    # soh_port registrar elision (#640): Network/Anchor/Menu.cpp and
    # SohGui/ResolutionEditor.cpp register their menu widgets purely through
    # RegisterMenuInitFunc static initializers and export nothing anything
    # references, and soh_port was the one OoT archive linked without
    # WHOLE_ARCHIVE, so the linker dropped both members. The Anchor page shipped
    # widget-less and its unconsumed SetNextWindowPos undocked the game window;
    # the resolution editor simply never appeared in Settings / Graphics, on
    # Windows included (measured, see the test TU). games/oot/CMakeLists.txt now
    # whole-archives soh_port; this row asserts the registrars actually RAN, by
    # the exact size of the MenuInit registries they populate, without naming
    # either symbol (a reference would un-elide them by itself). Runtime
    # complement of check-registrar-elision.sh's libsoh_port.a gate, which is
    # nm-based and Linux-only; this row runs on every platform. Its Anchor arm is
    # compiled in only under ENABLE_REMOTE_CONTROL, which CI sets everywhere and
    # a local build without SDL2_net does not -- see the test TU's header for
    # what that means for red-before-green. Pure (no display, no ROM, no
    # Ship::Context), so it runs in this redship tier.
    redship_add_test(NAME OoTMenuRegistrars COMMAND redship --test oot-menu-registrars)
    # #1751 / #1750: Anchor PlayerUpdate missing-key defaults, DummyPlayer unk_862
    # clamp, and GameInteractor null-PlayState pause/control guards. Pure (no
    # display, no ROM, no Ship::Context, no connection), so it runs in this
    # redship tier.
    redship_add_test(NAME OoTNetplayFixes COMMAND redship --test oot-netplay-fixes)
    # #1929 (slice of #1917; upstream PR 6650, upstream PR 7493, upstream PR 7550):
    # Crowd Control game-thread queue, timed-effect removal retry, version
    # response, AddOrTakeAmmo floor clamp, and Return_Item Giant's Knife.
    # Display-free, ROM-free, connection-free, so it runs in this redship tier.
    redship_add_test(NAME OoTNetplayFixes1917 COMMAND redship --test oot-netplay-fixes-1917)
    # The MM twin of the row above, and the same elided-registrar class (#678).
    # games/mm/2s2h/Enhancements/Songs/BetterSongOfDoubleTime.cpp and
    # SkipSoTCutscenes.cpp register only through a file-scope
    # RegisterShipInitFunc and export nothing anything references, so
    # plain-archive 2ship_enh dropped both objects: two enhancements that did
    # nothing when toggled, and with them the only callers of
    # Rando::ClockShuffle's half-day ownership API -- which is why
    # RO_CLOCK_SHUFFLE was the one row PR #677's re-measure could not promote.
    # They are carved into the WHOLE_ARCHIVE'd 2ship_enh_clockshuffle
    # (games/mm/CMakeLists.txt); this row asserts both TUs reached the link
    # (their ShipInit map entries exist) AND that their registrars RUN when the
    # CVar is driven through the production MM_ShipInit_OnCVarChanged path --
    # the half check-registrar-elision.sh's nm gate cannot see, and which it
    # also cannot see on Windows at all. Names no symbol from either TU (a
    # reference would un-elide them by itself). Pure (no display, no ROM);
    # needs the shared bring-up only for CVarSetInteger.
    redship_add_test(NAME MMClockShuffleSongs COMMAND redship --test mm-clock-shuffle-songs)
    # Shuffle Time's Final Hours (#1229, games/mm/2s2h/
    # mm_clock_shuffle_final_hours_test.cpp): with Shuffle Time on, a half-day
    # the file does not own is never playable, and when none is left the moon
    # falls at the end of the last owned one (OoTMM's rule). Drives the real
    # ClockShuffle EnTest4 pre-update hook, the Scarecrow and time-left VB hooks
    # and the ownership query; pins the retired Final Hours Start Time row.
    # #1415 adds the hook's guard (EVENTINF_17, not Doggy Racetrack state) and
    # the six half-day items' flags.
    # Pure (no display, no ROM); restores everything it touches.
    redship_add_test(NAME MMClockShuffleFinalHours COMMAND redship --test mm-clock-shuffle-final-hours)
    # Shuffle Time's first MM arrival (#1415, games/mm/2s2h/
    # mm_clock_shuffle_first_arrival_test.cpp): a half-day found in Ocarina of
    # Time is owned when MM's arrival picks the cycle's starting half-day, a
    # running cycle is not rewound, the first frame's drain moves nothing and
    # toasts only a sourced grant. Drives the real MM_Play_ConsumeStartupEntrance
    # after the boot chain's OnSaveLoad disarm, with MM_Rando_InitCore's OnSaveLoad
    # handler registered. Pure (no display, no ROM); restores what it touches.
    redship_add_test(NAME MMClockShuffleFirstArrival COMMAND redship --test mm-clock-shuffle-first-arrival)
    # The same class a third time (#1071): the nine song-teacher hooks under
    # games/mm/2s2h/Enhancements/Cutscenes/StoryCutscenes/SkipLearning*.cpp are
    # forced on under IS_RANDO because they ARE the rando hand-off for those
    # checks (the Sonata hook is the only caller of VB_GIVE_ITEM_FROM_MNK,
    # which Rando/ActorBehavior/EnMnk.cpp waits on), and plain-archive
    # 2ship_enh dropped all nine: the monkey taught the vanilla Sonata and the
    # seed's item was never given. They are carved into the WHOLE_ARCHIVE'd
    # 2ship_enh_registrars (games/mm/CMakeLists.txt); this row arms them through
    # the production rando path (saveType + ShipInit::Init("IS_RANDO")) and
    # attributes each one, by an exactly-one registry delta or by the VB
    # verdict and check hand-off only that hook produces, and checks the Epona
    # and Healing hooks survive a missing play state. Names no symbol from the
    # nine TUs. Pure (no display, no ROM); needs the shared bring-up only for
    # the CVar reads.
    redship_add_test(NAME MMSongTeacherHooks COMMAND redship --test mm-song-teacher-hooks)
    # #1426: MM runtime parity with OoTMM. Skip Boss Introductions (SkipEnemyCutscenes.cpp)
    # arms through the production rando path with its key untouched, SoH's IS_RANDO
    # default, and an explicit off still wins; Lenient Goron Spikes (OoTMM's
    # lenientSpikes) answers its three Goron-roll VBs as OoTMM's patch does, is on by
    # default under rando, and gives one answer whichever of it and Goron Rolling
    # Ignores Magic runs last. Driven over a calloc'd play state and player. Pure (no
    # display, no ROM); games/mm/2s2h/mm_runtime_parity_test.cpp.
    redship_add_test(NAME MMRuntimeParity COMMAND redship --test mm-runtime-parity)
    # #1754, #1755: eight 2Ship fixes. Pause Owl Warp needs Soaring, the Ocarina and (rando)
    # C-Down, C-Left and C-Up (2Ship afd85345d); the Saria's Song hook leaves a restricted
    # song's text alone (f443698ea); only soulless aliens of ACTOR_EN_INVADEPOH are cued and
    # the telescope follows both aiming inversions (#1927); En_Rail_Skb has a reset (#1702);
    # arrows sell back at full price (a5cbfdf1c); bank toasts only at milestones (24df3b56c);
    # Fix Deku Butler Shock Animation keeps the shock loop (f7ccda83a). Over a calloc'd play
    # state. Pure (no display, no ROM); games/mm/2s2h/mm_upstream_fixes_1754_test.cpp.
    redship_add_test(NAME MMUpstreamFixes1754 COMMAND redship --test mm-upstream-fixes-1754)
    # #1883 (tracker #1754): MM Better Owl Warp Menu (2Ship 2a9dd1da1, upstream PR 1572).
    # BetterOwlWarp_NextCursorPoint, BetterOwlWarp_IsCutoffOnSide, and VB_OWL_WARP_MENU_USE_LINEAR_CURSOR over a
    # calloc'd stand-in PlayState. Pure (no display, no ROM); games/mm/2s2h/mm_better_owl_warp_menu_test.cpp.
    redship_add_test(NAME MMBetterOwlWarpMenu COMMAND redship --test mm-better-owl-warp-menu)
    # #1919 (tracker #1917): MM No Random Drops stray fairy exception (2Ship 6d9dffcf1,
    # upstream PR 2049). Calls GameInteractor_Should(VB_DROP_COLLECTIBLE, ...) over a calloc'd
    # stand-in PlayState. Pure (no display, no ROM); games/mm/2s2h/mm_no_random_drops_stray_fairy_test.cpp.
    redship_add_test(NAME MMNoRandomDropsStrayFairy COMMAND redship --test mm-no-random-drops-stray-fairy)
    # #1754: Song of Soaring (2Ship e3bfae008 + 74e519def) and Bank Reward (2Ship 2056ebc7a)
    # hint options: live checkbox descriptors, HintSources Listed/Resolve/Legacy parity, and
    # EnTimeTag/BankSignHint OnOpenText hooks over a calloc'd play state with a three-row
    # messageTableNES. Pure (no display, no ROM); games/mm/2s2h/mm_hint_options_1754_test.cpp.
    redship_add_test(NAME MMHintOptions1754 COMMAND redship --test mm-hint-options-1754)
    # #1754 / #1853: Transformation Mask Hints (2Ship 3091256aa): live checkbox descriptor,
    # HintSources Listed/Resolve/Legacy parity (1/2/0/shared placements), ComboHintMMFixedNamesArea,
    # and EnTalk.cpp 0x1C18 OnOpenText hook over a calloc'd play state. Pure (no display, no ROM);
    # games/mm/2s2h/mm_transformation_mask_hints_test.cpp.
    redship_add_test(NAME MMTransformationMaskHints COMMAND redship --test mm-transformation-mask-hints)
    # #1587 stage A: under the frozen Shared Sun's Song / Shared Saria's Song MM's real
    # GeneratePools pools no copy of its own (the red gate for that skip: the bag's pair
    # pass would trim a second copy and hide it end to end), and a shared Saria's Song
    # keeps 2Ship's fanfare fix and runs none of its prompt, redirect, hint text or
    # removal. Over a fresh RandoSaveInfo and a calloc'd play state. Pure (no display,
    # no ROM), generates nothing; games/mm/2s2h/mm_shared_saria_test.cpp.
    redship_add_test(NAME MMSharedSongPoolSkip COMMAND redship --test mm-shared-song-pool-skip)
    redship_add_test(NAME MMSharedSariaHooks COMMAND redship --test mm-shared-saria-hooks)
    # #1755: Majora's Mask cutscene skips ported from 2Ship2Harkinian.
    # SkipOnePointCutscenes (bell, owl statue + immediate Sram_ActivateOwl, every
    # bean subtype still skipped as on main), SkipSakonsHideoutCutscenes (Ikana 14/34,
    # Sakon's Hideout 21), and SkipCouplesMaskCutscene (VB_PLAY_COUPLES_MASK_CS
    # phase advance and play-state guard). Pure (no display, no ROM);
    # games/mm/2s2h/mm_cutscene_skips_test.cpp.
    redship_add_test(NAME MMCutsceneSkips COMMAND redship --test mm-cutscene-skips)
    # The MM rando minigame reward hooks (Rando/ActorBehavior/, armed through
    # ActorBehavior::OnFileLoad and driven by VB dispatch against a calloc'd
    # play state). MMGalleryRupeeStandIn (#1216): while a shooting gallery's
    # quiver flag (its high-score check's own flag) is clear, the rupee a maxed
    # quiver falls through to stands in for that check and is not given on top
    # of it; repeats keep their rupee; the beavers' race-1 Red Rupee likewise.
    # Pure (no display, no ROM).
    redship_add_test(NAME MMGalleryRupeeStandIn COMMAND redship --test mm-gallery-rupee-stand-in)
    # MMDoggyRaceReward (#1219): the Doggy Racetrack's first win of a cycle is
    # hijacked with no rupee of the hook's own (the HasParent flag set arms the
    # check), a repeat win with the check spent keeps the vanilla Red Rupee and
    # does not re-arm it, and an unshuffled check keeps its heart piece.
    redship_add_test(NAME MMDoggyRaceReward COMMAND redship --test mm-doggy-race-reward)
    # MMMinigameRepeatGuards (#1220): the Deku Playground's any-day check, the
    # Marine Research Lab fish and Flat's tomb (Song of Storms, a ShipInit
    # IS_RANDO registrar) arm their check only while it is still open this
    # cycle; a repeat keeps the vanilla Purple Rupee, nothing, and a skipped
    # cutscene respectively.
    redship_add_test(NAME MMMinigameRepeatGuards COMMAND redship --test mm-minigame-repeat-guards)
    # #1203: EnMnk_Destroy taught the vanilla Sonata whenever a tied-up monkey
    # whose choice was answered unloaded, which the rando lesson skip's warp-out
    # does, so every rando file learned a song the seed placed elsewhere. The
    # give now asks VB_GIVE_ITEM_FROM_MNK_ON_DESTROY (Rando/ActorBehavior/
    # EnMnk.cpp answers false under rando). Vanilla control, rando leg (+1
    # registrant, no Sonata, EVENTINF_24 still cleared, no check re-armed).
    # Pure (no display, no ROM).
    redship_add_test(NAME MMMonkeyDestroySonata COMMAND redship --test mm-monkey-destroy-sonata)
    # #1203 guard (green before and after): the Woodfall platform's Sonata box.
    # Deku Link's Sonata raises the temple at (0, 200, 1040) and not at (0, 200,
    # 966), (0, 200, 987) or (1, 200, 1094); another form or song raises nothing.
    redship_add_test(NAME MMWoodfallSonataTrigger COMMAND redship --test mm-woodfall-sonata-trigger)
    # Majora's Mask tree shuffle (#1121; upstream 2Ship's Tree Shuffle minus the
    # Gorman Track trees). MMTreeShuffle: the option defaults off, the page draws
    # its row after Shuffle Grass Drops, the 53 trees are one check type, sit in
    # logic regions and Randomizer > MM Locations, never host an OoT item, and
    # enter the pool only with the option on (the option-off pool is the on pool
    # minus the trees). MMTreeShuffleHooks: ObjTree.cpp's hooks arm through
    # ActorBehavior::OnFileLoad (exactly +1 per probed hook), VB_TREE_DROP_
    # COLLECTIBLE suppresses a tree check's vanilla drop, and a missing play
    # state is tolerated. Pure (no display, no ROM); ids looked up by name.
    redship_add_test(NAME MMTreeShuffle COMMAND redship --test mm-tree-shuffle)
    redship_add_test(NAME MMTreeShuffleHooks COMMAND redship --test mm-tree-shuffle-hooks)
    # Majora's Mask wonder item shuffle (#1406; upstream 2Ship's Wonder Item
    # shuffle). MMWonderItems: the option defaults off, the page draws a live
    # checkbox, the 116 wonder items (#1410's three Keaton grass ring rewards
    # included) are one check type, sit in logic regions
    # and Randomizer > MM Locations, never host an OoT item, the id runs
    # WonderItems.cpp indexes (each Hit Tag's base + 1 / + 2, the Termina wall's
    # base + sRewardDropsIndex[hour] + 0..2) are the checks their names promise,
    # and the rows enter the pool only with the option on. MMWonderItemsHooks:
    # WonderItems.cpp's five hooks arm through ActorBehavior::OnFileLoad
    # (exactly +1 each), a mapped Hit Tag gets its check, VB_ENEMY_DROP_
    # COLLECTIBLE suppresses its vanilla drop once and latches it, and the gong
    # and an unshuffled invisible rupee keep vanilla. Pure (no display, no ROM).
    redship_add_test(NAME MMWonderItems COMMAND redship --test mm-wonder-items)
    redship_add_test(NAME MMWonderItemsHooks COMMAND redship --test mm-wonder-items-hooks)
    # Majora's Mask beehive shuffle and the extra / Keaton grass rows (#1410;
    # upstream 2Ship's Beehive Shuffle and Keaton grass shuffle). MMHiveShuffle:
    # Shuffle Hive Drops defaults off, the page draws its row after Shuffle
    # Butterflies (#1407), the 19 hives are the only RCTYPE_BEEHIVE rows, each
    # in exactly one logic region and Randomizer > MM Locations and never an OoT
    # host, and they enter the pool only with the option on. MMExtraGrassShuffle: the 171 new
    # grass rows sit behind the existing Shuffle Grass Drops, the three Keaton
    # rings own nine contiguous ids each, and the rings' three wonder items
    # follow Shuffle Wonder Items (#1406) and are hosts.
    # MMHiveGrassShuffleHooks: ObjComb.cpp's and ObjGrass.cpp's new hooks arm
    # through ActorBehavior::OnFileLoad (exactly +1 each), hives and a Keaton
    # ring identify their checks, and grass sprouts get their own draw.
    # Pure (no display, no ROM); ids looked up by name.
    redship_add_test(NAME MMHiveShuffle COMMAND redship --test mm-hive-shuffle)
    redship_add_test(NAME MMExtraGrassShuffle COMMAND redship --test mm-extra-grass-shuffle)
    redship_add_test(NAME MMHiveGrassShuffleHooks COMMAND redship --test mm-hive-grass-shuffle-hooks)
    # Majora's Mask butterfly shuffle (#1407; upstream 2Ship's Butterfly Shuffle).
    # MMButterflyShuffle: the option defaults off, the page draws its row after
    # Shuffle Tree Drops with a tooltip that says what MM's butterflies do, the 25
    # butterflies are one check type, sit in logic regions and Randomizer > MM
    # Locations, never host an OoT item, name their hint area (the 12 grotto ones
    # the area their grotto opens from), and enter the pool only with the option
    # on. MMButterflyShuffleHooks: EnButte.cpp's OnActorUpdate[ACTOR_OBJ_MURE] hook
    # arms through ActorBehavior::OnFileLoad (exactly +1) and gives the Termina
    # Field group's butterflies their checks only with the option on. Pure (no
    # display, no ROM).
    redship_add_test(NAME MMButterflyShuffle COMMAND redship --test mm-butterfly-shuffle)
    redship_add_test(NAME MMButterflyShuffleHooks COMMAND redship --test mm-butterfly-shuffle-hooks)
    # Majora's Mask's shop and Tingle price modes (#1427; OoTMM's priceMmShops
    # and priceMmTingle). MMShopPrices: both options default to Vanilla, the page
    # draws each as a four-value combo box after its shuffle, the price oracle
    # covers every shop and Tingle check, and CAN_AFFORD asks for exactly the
    # wallet that holds each price up to 500. MMShopPricesPool: over a real pool
    # generation the default prices every priced check at vanilla and draws
    # nothing, Affordable is 10, Random and Weighted Random follow OoTMM's
    # formulas over one stream in the table's order within 0-500, and the prices
    # are a function of the seed and the modes alone. Pure (no display, no ROM);
    # options looked up by name. #1702 C4: under MM's own Tycoon's Wallet the
    # wallet asked for reaches tier 3 and the draws OoTMM's colossalWallets 0-995.
    redship_add_test(NAME MMShopPrices COMMAND redship --test mm-shop-prices)
    redship_add_test(NAME MMShopPricesPool COMMAND redship --test mm-shop-prices-pool)
    # Majora's Mask's Tingle maps (#1499). MMTingleMapPool: over a real pool
    # generation with Shuffle Tingle Maps on, each map is in the item pool once
    # (with Plentiful off and on), none with Starting Maps and Compasses on, the
    # twelve Tingle checks stay in the check pool and the K9 seam describes the
    # pool. MMTingleMapDisplay: with Tingle's Clock Town Map on the Bomb Shop's
    # first slot and owned, the owner's hand, the shelf, its line, the MM Check
    # Tracker and the Combo Tracker's MM pane all name "Junk" (the map while not
    # owned); the shelf and a Tingle slot sell that junk once; a paid junk sale
    # never gives RI_NONE. Pure (no display, no ROM).
    redship_add_test(NAME MMTingleMapPool COMMAND redship --test mm-tingle-map-pool)
    redship_add_test(NAME MMTingleMapDisplay COMMAND redship --test mm-tingle-map-display)
    # Backport M8 (2Ship #1842, #1847, #1853): the always-on ocarina-dive registrant
    # (Restorations/OcarinaDive.cpp, attributed by registry content) is the one
    # unkeyed OnGameStateMainStart registrant; over a stand-in play state it re-queues
    # the promoted player-ocarina cutscene on two frames of a hover and never without
    # one; Faster Song Playback leaves a falling song's timer alone. Pure (no
    # display, no ROM).
    redship_add_test(NAME MMOcarinaDive COMMAND redship --test mm-ocarina-dive)
    # #1843 (2Ship upstream PR 1606, upstream PR 1623): the always-on Fierce Deity
    # sheaths registrant (GfxPatcher/FierceDeitySheaths.cpp, attributed by registry
    # content) is present once on OnActorUpdate[ACTOR_PLAYER]; leaves human Link
    # alone and leaves Fierce Deity sheathDLists unchanged when no mod ships the
    # custom display lists. Pure (no display, no ROM).
    redship_add_test(NAME MMFierceDeitySheaths COMMAND redship --test mm-fierce-deity-sheaths)
    # The entrance -> region cache's registration boundary (#659).
    # Rando::Logic::Regions is filled by eighteen independent ShipInit
    # registrars whose order is link order, and the cache inside
    # GetRegionIdFromEntrance used to be guarded on its own emptiness -- so a
    # lookup made while the graph was PARTIALLY populated built a non-empty map
    # and froze it, leaving every entrance owned by a not-yet-run registrar at
    # RR_MAX for the life of the process (silently: CrawlReachableRegions seeds
    # from it, so the world merely looks less reachable). This row is both the
    # probe #659 asked for -- drive the real MM_Rando_Init and read whether
    # anything looked an entrance up mid-registration, which no static reading of
    # link order can answer -- and the lock on the fix, by reducing Regions to
    # one region, looking up an entrance it does not own, restoring the graph and
    # demanding the right answer. Display-free and ROM-free (MM_Rando_Init's
    # asset phase defers with no archives mounted), so it runs in this redship
    # tier.
    redship_add_test(NAME MMEntranceRegionCache COMMAND redship --test mm-entrance-region-cache)
    # #497's SohMenu remainder, the three rows ADR 0004 asks for.
    #
    # MenuCapabilityGating is the lock #497 named `menu-capability-gating` and
    # recorded as not existing. §5's rule is that an entry appears enabled only
    # when its TU links AND its registrar ran AND its hook has a dispatch, and
    # everything else is disabled-WITH-REASON — so the one thing this row must not
    # do is check only the enabled case. It drives a REAL capability through both
    # answers: SOH_MENU_CAP_MM_HOSTED observes the foreign-item pool registry
    # (never a symbol in MM's TU, which would un-elide it and pass vacuously), and
    # the row un-registers that pool, watches a gated widget grey itself with the
    # capability's reason, then re-registers it and watches the widget recover its
    # NAME as well as its enabled state. Plus §6's four presentation states and
    # every transition between them, and §4.2's marker pass run over a PRODUCTION
    # section (Dev Tools, the only one that registers ROM-free).
    #
    # MenuComboSection owns step 6's shape: the Combo header and its own sidebar
    # CVar, its five pages non-empty (an empty multi-column page is #640's
    # undocked-window failure), every row inside a column the page draws, the
    # window rows' CVar/WindowName pairs with EmbedWindow(false), our pages under
    # the Randomizer header (#1101: MM Randomizer, MM Tricks, Cross-Game after
    # Tricks/Glitches), the persisted selections carried across renames and
    # headers, and the contributed-page extension point with its host.
    #
    # SetMenuCount is #497 step 2's second half, which shipped as prose: ADR 0004
    # §3's "one shell" proviso. Ship::Gui holds a SINGLE menu slot, so a second
    # SetMenu call replaces the first with no error — the count of first-party call
    # sites, and MM's BenMenu.cpp staying out of every target, are the invariant.
    # Source-level and therefore platform-independent, unlike
    # check-registrar-elision.sh's nm gate.
    #
    # All three are display-free and ROM-free; the first two need the shared
    # bring-up for the CVar store but no window.
    redship_add_test(NAME MenuCapabilityGating COMMAND redship --test menu-capability-gating)
    redship_add_test(NAME MenuComboSection COMMAND redship --test menu-combo-section)
    redship_add_test(NAME SetMenuCount COMMAND redship --test setmenu-count)
    # Backport packet #1733 (menu robustness): ExcludedLocations trailing-comma
    # round-trip, MQ Dungeons selection visibility, Audio API backend filtering,
    # slider label suffix stripping, and checkbox labels wrapped without their
    # hidden ID suffix (call sites read from source, RSBS_SOURCE_DIR). Default
    # redship tier; games/oot/soh/oot_menu_robustness_test.cpp.
    redship_add_test(NAME OoTMenuRobustness COMMAND redship --test oot-menu-robustness)
    # #1210: SoH's LoadPresets (a boot-time RegisterMenuInitFunc) parsed every
    # entry of presets/ as JSON with no filter and no catch, so a stray
    # index.html ended the process at boot. A scratch folder holding a preset,
    # an index.html and a truncated .json: the pass returns, lists the preset,
    # and names each bad file in one log line. Display-free and ROM-free.
    # games/oot/soh/soh_presets_folder_test.cpp.
    redship_add_test(NAME PresetsSkipNonJson COMMAND redship --test presets-skip-non-json)
    # #1842 (backport #1733): ConfigVersion migrations on presets and dropped
    # configs (upstream PR 7312) and custom preset DeletePreset (upstream PR
    # 5994). Checks GetConfigVersion, GetLatestConfigVersion == 13,
    # RunVersionUpdatesFrom (v11 SkipChildZelda -> StartingZeldasLetter +
    # ShuffleWeirdEgg), the nine shipped built-in preset stamps, DeletePreset
    # via its seam, and source call sites. Display-free and ROM-free.
    # games/oot/soh/soh_preset_migrations_test.cpp.
    redship_add_test(NAME OoTPresetMigrations COMMAND redship --test oot-preset-migrations)
    # #1467 (item 2): SaveManager::WriteFileSafely is public and Presets_WriteFile /
    # Plandomizer_WriteSpoilerFile / TimeSplits_WriteFile write via <target>.tmp + rename
    # instead of truncating in place. Fresh write, overwrite, stale temp and non-empty temp
    # directory failure legs. Display-free and ROM-free.
    # games/oot/soh/soh_write_file_safely_test.cpp.
    redship_add_test(NAME WriteFileSafelyWriters COMMAND redship --test write-file-safely-writers)
    # Operator ruling 2026-11-05: the shipped "Rando Seed Settings - Standard" and
    # "- Beginner" presets pin no gRandoSettings key whose default the D wave moved
    # to OoTMM's (#1425, #1428, #1434, #1367), carry a null pairedProfile (#1368's
    # reset, so the MM and Cross-Game defaults apply too), and Beginner keeps its
    # own excluded checks and starting Kokiri Sword. Reads the checkout only:
    # ROM-free, display-free. src/common/tests/test_rando_presets.c.
    redship_add_test(NAME RandoPresetsFollowDefaults COMMAND redship --test rando-presets-follow-defaults)
    # #1298 / #1302: an MM Pause Menu Save commits both halves into the .redsave,
    # persists and clears pauseSaveEntrance + shipSaveInfo.respawn, and a reload
    # reconciles OoT's check statuses and MM's Combo Tracker panel. Display-free
    # and ROM-free. games/oot/soh/oot_check_state_load_test.cpp +
    # games/mm/2s2h/mm_unified_save_test.cpp.
    redship_add_test(NAME MMPauseSaveReload COMMAND redship --test mm-pause-save-reload)
    # #658: MM_GOAL's "Majora defeated" conjunct (ADR 0010 D1). Three things in
    # one row, all display-free and ROM-free: the predicate answers from the save
    # at all (it used to fall through CanKillEnemy's default assert), its polarity
    # matches all three phases' damage tables in ovl_Boss_07 — notably that a
    # bow-only or hookshot-only kit can stun Majora forever and never kill it —
    # and the lair region carries NO fill-visible goal term, because a region
    # event or check there would bump the glitchless fill's `weight` and move
    # every generated world. Needs the shared bring-up for MM_Rando_InitCore's
    # registrars (they read the CVar store), which is also what populates the
    # region graph leg 2 reads.
    redship_add_test(NAME MMMajoraGoal COMMAND redship --test mm-majora-goal)
    # MM's per-trick vocabulary substrate (#578 part 1): the MMRT_* table's
    # integrity and mirror, the 20 reserved-and-inert keys, the frozen-save
    # predicate, the trick term in the profile identity digest, and finding (a)'s
    # Powder Keg gate proved on the real CanKillEnemy table. Graph-free, so it
    # runs in this display-free tier; finding (b)'s probe needs the region graph
    # and is MMTrickGbtGate in the rando tier below.
    redship_add_test(NAME MMTrickTable COMMAND redship --test mm-trick-table)
    # Randomizer > MM Locations' model (#1101 lane R3): the check table mirrors
    # MM's checks, the writers emit MM's one spelling of gRando.ExcludedChecks
    # and refuse while the profile is frozen or the logic is Vanilla, and the
    # profile digest moves with an edit. Display-free and ROM-free, the bring-up
    # MMTrickTable uses. games/mm/2s2h/mm_locations_view_test.cpp.
    redship_add_test(NAME MMLocations COMMAND redship --test mm-locations)

    # #661: the Happy Mask Shop interior door IS the OoT<->MM crossing, and OoT's
    # own entrance shuffle lists it as an ordinary EntranceType::Interior pair.
    # This row probes the POOL CANDIDATE LIST: it builds the Interior pool twice
    # off the same live region graph, unfiltered and pinned, and asserts the pair
    # is offered by the first and not by the second — so it fails if the pin is
    # removed AND if upstream ever stops offering the pair (which would make the
    # lock vacuous). It also asserts the pinned pair's entrance indices are
    # src/common/entrance.h's OOT_ENTR_HAPPY_MASK_SHOP / _MARKET_FROM_MASK_SHOP,
    # tying the region-keyed predicate to the index-keyed crossing.
    #
    # Display-free and ROM-free: it brings up only the rando region graph
    # (RegionTable_Init over a fresh Rando::Context), no window and no archives.
    # The end-to-end complement, which needs a real fill, is RandoEntrancePin in
    # the rando tier below.
    redship_add_test(NAME OoTEntrancePin COMMAND redship --test oot-entrance-pin)
    # #1749: three SoH refactors taken as upstream has them. aa5379a8e removed the
    # 3drando CustomMessages helpers (the warp-song prompt keeps its 0x1B byte);
    # 94a5311cb moved Text to custom-message/text.h; 6b160fac1 removed
    # Getuint32_t; 92ff8407f made AssumeEntrancePool exempt Desert Colossus's
    # Spirit Temple return by its original region key, not by its name. The row
    # runs the real AssumeEntrancePool over renamed reverses, so it tells the key
    # comparison from the old string one. Display-free and ROM-free.
    redship_add_test(NAME OoTRandoRefactorPins COMMAND redship --test oot-rando-refactor-pins)

    # SoH #6474 (Save editor v2) with SoH #7383 hunks 2 and 3: the Save Editor edits
    # the player name as an eight-character text box, stored in the game's PAL or NTSC
    # encoding. The row types names into storePlayerNameInput (spaces from the first
    # NUL on, even over old text left in the buffer) and reads them back through
    # decodePlayerNameInput (debugSaveEditor.cpp) in all three name languages.
    # Display-free and ROM-free.
    redship_add_test(NAME OoTSaveEditorNameInput COMMAND redship --test oot-save-editor-name-input)
    # #1848 (slice of #1752): Save Editor player state flag widths and 13 renamed
    # entries matching PLAYER_STATE1_* / PLAYER_STATE2_* (SoH 4c04c7615).
    # Display-free and ROM-free.
    redship_add_test(NAME OoTSaveEditorStateNames COMMAND redship --test oot-save-editor-state-names)

    # #999: the Check Tracker's Available Checks prices an unidentified shop, scrub
    # or merchant slot at GetMinimumPrice, and for a Range price setting that must
    # be min(range 1, range 2) * 5 whichever slider is higher; the inherited code
    # read range 1 for both ends, so a reversed range hid affordable checks. The row
    # sets each family to Range with a pair in both orders and asserts the minimum
    # through the bridge in location_access.cpp. Display-free and ROM-free: it needs
    # only the rando Context.
    redship_add_test(NAME OoTPriceRangeMinimum COMMAND redship --test oot-price-range-minimum)

    # SoH #7383 (backport O35): the Save Editor's player name is eight characters in
    # the game's PAL or NTSC encoding. The row round-trips every character and code
    # the two tables cover through decodePlayerNameChar / encodePlayerNameChar
    # (debugSaveEditor.cpp) and holds the Player Name Language change, which now
    # re-encodes the name instead of leaving its bytes to read as other characters.
    # Display-free and ROM-free.
    redship_add_test(NAME OoTSaveEditorNameEncoding COMMAND redship --test oot-save-editor-name-encoding)

    # #1420 (SFX-26): Ship of Harkinian's tracker fixes, which reach the unified
    # Check Tracker through its OoT pane. The Locations exclusion list offers the
    # Ganon's Tower boss key chest under Triforce Hunt (OoT's own or the [Both
    # Games] goal); Available Checks start from the saved entrance index (stepping
    # back to the scene's known entrance, Root for a graph without entrance stamps)
    # at Link's age and time; OoT's item pane reads the live save during the end
    # credits; the Gerudo Fortress grotto doors and the owl drops carry SoH's names
    # and groups; the pause screen lists the new shuffles. ROM-free; the
    # display-free shared bring-up for the CVar store. The legs that need a
    # generated world are in TrackerOoTPanelList (rando tier).
    redship_add_test(NAME OoTTrackerSohFixes COMMAND redship --test oot-tracker-soh-fixes)

    # SoH #7158: Skip One Point Cutscenes leaves the Jabu-Jabu Big Octo platform's
    # cutscene alone, and the child Ruto skip keeps camera setting 2. Display-free and ROM-free.
    redship_add_test(NAME OoTBigOctoOnePointKept COMMAND redship --test oot-big-octo-onepoint-kept)

    # #948: the same door at night. SCENE_MARKET_NIGHT places it as a sign door
    # (DOOR_CHECKABLE, text 0x0210), so the crossing waited for morning; in a
    # paired world MaskShopNightDoor.cpp gives it the day door's params before
    # its init. The row runs the hook's boot registrar out of ShipInit's map,
    # then the REAL ShouldActorInit dispatch and EnDoor_SetupType over the real
    # scene params, and asserts: paired -> the day door byte for byte (scene
    # exit, no sign text); no session, a vanilla file or a staged generation ->
    # the sign; the night Potion Shop, the day door and the same params in
    # another scene -> unchanged. Display-free and ROM-free.
    redship_add_test(NAME OoTMaskShopNightDoor COMMAND redship --test oot-mask-shop-night-door)

    # Backport O16 (SoH 0cf2b3701 #7054, faed544b2 #7272): the six Dark Link
    # guards (voidout, fall damage, distant clank, both floor-type statics,
    # Like-Like grab) live in Enhancements/Fixes/DarkLinkFixes.cpp and arm when
    # the enemy randomizer, Crowd Control or Sail is on, not only the first.
    # The row runs that registrar out of ShipInit's map under each key, then
    # the REAL GameInteractor_Should dispatch with a fake Dark Link and a fake
    # Link: all off -> vanilla; each trigger alone -> guarded; Link is never
    # refused; and the GELDB labels read "Gerudo Thief". Display-free and
    # ROM-free.
    redship_add_test(NAME OoTDarkLinkFixes COMMAND redship --test oot-dark-link-fixes)

    # Backport #1852 (SoH b35883e1f, upstream PR 6327; ccdd8e63f, upstream PR 6395):
    # Enemy randomizer hooks replace OoT_Actor_Spawn's old canRandomize parameter
    # via GameInteractor_Should, discarding Lost Woods Octorok spawns and
    # rewriting Spirit Temple Deku Shield pot params (24597 -> 24067) on a local
    # copy without mutating ActorEntry. Display-free and ROM-free.
    redship_add_test(NAME OoTEnemyRandoCleanup COMMAND redship --test oot-enemy-rando-cleanup)

    # Backport #1753 (SoH 236c9c81f #6968, 5c55c01c6 #6969, cca66cdc5 #6972):
    # the Bombchu Bowling, frogs' Ocarina game and Shooting Gallery options
    # live in Enhancements/Minigames/{BombchuBowling,FrogsOcarinaGame,
    # ShootingGallery}.cpp as GameInteractor_Should hooks. The row runs those
    # eleven registrars out of ShipInit's map (under "*" and under each CVar key),
    # then the REAL GameInteractor_Should dispatch with the arguments the
    # actors pass: options off -> every answer vanilla; one leg per moved
    # behaviour (ten) with the option on. Display-free and ROM-free.
    redship_add_test(NAME OoTMinigameHookify COMMAND redship --test oot-minigame-hookify)

    # Backport #1925 (slice of #1753; SoH ca0a17cfe, upstream PR 7070):
    # Bombchu Bowling's First Prize option sets prizeSelect before the vanilla
    # roll on non-randomizer files when CustomizeBombchuBowling is on, and the
    # randomizer's prize-select and prize-order logic lives in
    # RandomizerOnVanillaBehaviorHandler. The row checks BombchuBowling.cpp's
    # ShipInit registrars, runs GameInteractor_Should across Random/all five
    # prizes/QUEST_RANDOMIZER/master-off, and verifies the randomizer's five
    # prizes and claimed-flag fallbacks. Display-free and ROM-free.
    redship_add_test(NAME OoTBombchuBowlingFirstPrize COMMAND redship --test oot-bombchu-bowling-first-prize)
    # Backport #1847 (slice of #1751; SoH 1c58bcc3e, 65ffd5445): Ivan the Fairy
    # ShipInit registration, immediate despawn on toggle-off, and ShouldActorUpdate
    # distance patch/clamp for far pots and crates. Display-free and ROM-free.
    redship_add_test(NAME OoTIvanCoop COMMAND redship --test oot-ivan-coop)

    # Backport #1753 (SoH e628cf057, upstream PR 7209; d9ebce9f9, upstream PR
    # 6278; 412b60a02, upstream PR 6520; b81d47d79, upstream PR 6881): Blue
    # Fire Arrows damage-flag melt check, Bow/Boomerang additional reticles hook
    # with Player* arg, Text Speed / Slow Text Speed crawl + quicktext +
    # softlock hooks, and Better Owl hook. Runs the four registrars out of
    # ShipInit's map and drives GameInteractor_Should. Display-free and ROM-free.
    # Also #1753 Move in First Person (SoH 97fb13cbe, upstream PR 7189;
    # 3e0225272, upstream PR 6104; bd8a5825f): FirstPerson.cpp's hooks over a
    # zeroed first-person Player (Right Stick Aiming off -> nothing; land speed,
    # swim cap, Bunny Hood factor), and z_player.c / the Bindings window read
    # from the checkout (RSBS_SOURCE_DIR).
    redship_add_test(NAME OoTItemsTextHookify COMMAND redship --test oot-items-text-hookify)

    # Backport #1923 (SoH 228f9fece, upstream PR 6642): adult mask display lists
    # for mods via VB_DRAW_PLAYER_MASK in AgeDependentMasks.cpp, dispatched from
    # z_player.c OoT_Player_DrawGameplay. Display-free and ROM-free; SKIPs (77)
    # when soh.o2r is not resolvable (netplay-relay's archive-less control run).
    redship_add_test(NAME OoTAdultMaskDl COMMAND redship --test oot-adult-mask-dl)
    set_tests_properties(OoTAdultMaskDl PROPERTIES SKIP_RETURN_CODE 77)

    # Backport #1753 (SoH b424e4d57, upstream PR 6689; af8cac9e6, upstream PR
    # 6973): 17 enhancement hook files moved into upstream's Graphics/, Items/,
    # QoL/, TimeSavers/ and Minigames/ folders. The row reads the source
    # tree (each file is in its new folder, none in its old place) and
    # ShipInit's registration sites under "*" (each file registers the expected
    # number of times). It takes no folder from the sites: a compiler cache can
    # serve an object that still names the old one. Generates nothing; only
    # reads. Display-free and ROM-free.
    redship_add_test(NAME OoTEnhancementFolders COMMAND redship --test oot-enhancement-folders)

    # SoH c93b6188c (#1748): a swim void without Swim moves the respawn to the
    # entrance's position and now also to the entrance's room. The row drives
    # Randomizer_SwimVoidRespawnRoom (hook_handlers.cpp) with a fake entrance
    # list: own scene -> the entrance's room; another scene, no list or an
    # out-of-range index -> the current room. Display-free and ROM-free.
    redship_add_test(NAME OoTSwimVoidRespawnRoom COMMAND redship --test oot-swim-void-respawn-room)

    # SoH 8584ced40b (#1742): Fix Two-Handed Idle Animations did nothing, since
    # the swing fidget needed the shield hand. The row runs
    # FixTwoHandedIdleAnim.cpp's registrar out of ShipInit's map, then the REAL
    # VB_SET_IDLE_ANIM dispatch with a fake Link holding Biggoron's Sword, then
    # the Deku Stick: option off -> vanilla; on -> the swing is accepted and the
    # shield adjust refused; a one-handed sword is unchanged. Display-free and
    # ROM-free.
    redship_add_test(NAME OoTTwoHandedIdleAnim COMMAND redship --test oot-two-handed-idle-anim)

    # SoH 16ee01404 (#1747): Allow unequipping Items now also unequips the bow
    # when a magic arrow is on the button and the bow is under the cursor. The
    # row drives OoT_ItemUnequip_ShouldUnequip (Enhancements/Items/ItemUnequip.cpp):
    # the bow over each magic-arrow bow -> unequip; the old pairs unchanged.
    # Display-free and ROM-free.
    redship_add_test(NAME OoTItemUnequipBow COMMAND redship --test oot-item-unequip-bow)

    # SoH 172b373fb (#1747): outside the randomizer, the Customize Fishing
    # minimum weights now also set the weight that wins the vanilla prize. The
    # row runs Fishing.cpp's prize registrar out of ShipInit's map, then the REAL
    # VB_SHOULD_GIVE_VANILLA_FISHING_PRIZE dispatch on a vanilla adult file with
    # a 7 lb minimum: over it -> prize; under it or already won -> none; the
    # option off or a randomizer file -> vanilla. Display-free and ROM-free.
    redship_add_test(NAME OoTFishingPrizeThreshold COMMAND redship --test oot-fishing-prize-threshold)

    # SoH 490e13616 (#1746, the Save Editor hunk only): the B-button selector's
    # sword test was the empty range ITEM_SWORD_KOKIRI (0x3B)..ITEM_SWORD_BROKEN
    # (0x33), so a picked sword never reached Link's held sword. The row drives
    # OoT_SaveEditor_IsSwordItem (debugSaveEditor.cpp): the three whole swords,
    # the broken Goron's Sword and the broken Giant's Knife (#1986) -> true; the
    # Deku Shield, the Golden Scale, the Adult's Wallet, the Prescription and
    # ITEM_NONE -> false. Display-free and ROM-free.
    redship_add_test(NAME OoTSaveEditorSwordRange COMMAND redship --test oot-save-editor-sword-range)

    # SoH 8b3d91506 (#1750): the title cards read stale TitleCard.* position
    # names while the Cosmetics Editor writes HUD.TitleCard.*, and All margins on
    # let the last list entry win. The row drives OoT_TitleCard_ResolvePos
    # (z_actor.c; original, not anchored and hidden only, since the anchors read
    # the window) and OoT_CosmeticsEditor_ApplyMarginAll: the HUD.* settings move
    # each card; margins skip the unanchored cards at their original place and
    # hidden elements. Display-free and ROM-free.
    redship_add_test(NAME OoTTitleCardCvars COMMAND redship --test oot-title-card-cvars)

    # SoH 11fd0e0e7 (#1750): editing Bow Body multiplied the picked colour by
    # four, and the derived colours read a cached copy the colour picker never
    # refreshed. The row sets Bow Body's .Value as the picker does and runs
    # the editor's side effects (OoT_CosmeticsEditor_ApplySideEffectsById):
    # Bow Body stays as picked; Bow Tips is half of it and Bow Handle equals it;
    # a x2 copy saturates at 255. Display-free and ROM-free.
    redship_add_test(NAME OoTBowBodyCosmetic COMMAND redship --test oot-bow-body-cosmetic)

    # #1924 (SoH bf37645d7, 0e5083931, e9bdda9c8, 6a5172019, cb215ede8): custom
    # equipment rewrite with tunic hands and bottle contents. Drives
    # customequipment.cpp ShipInit registration, milk held-bottle handler,
    # pause/gameplay limb-draw VB dispatches, Cosmetics Editor OnAssetAltChange
    # hook, the order of the new VB ids, and, over a staged loose folder with
    # alt/-only display lists, that custom-equipment paths and the tunic redirect
    # count them only while Alternate Assets are on in the resource manager
    # (toggled, archive removed, Majora's Mask). Display-free and ROM-free.
    # SKIPs (77) when soh.o2r is not resolvable (netplay-relay's archive-less control run).
    redship_add_test(NAME OoTCustomEquipmentRefactor COMMAND redship --test oot-custom-equipment-refactor)
    set_tests_properties(OoTCustomEquipmentRefactor PROPERTIES SKIP_RETURN_CODE 77)

    # SoH 847e3cd32 (#1747, the z_map_exp.c hunk only): in a randomizer file
    # Lake Hylia's minimap keyed the lowered-water map on the Water Temple blue
    # warp, so it showed raised water after the floor switch lowered it. The row
    # drives OoT_Map_LakeHyliaShowsLoweredMap: blue warp but water lowered ->
    # lowered map; water raised without the blue warp -> raised map; vanilla
    # files still follow the Water Medallion; child -> raised. Display-free and
    # ROM-free.
    redship_add_test(NAME OoTLakeHyliaMinimap COMMAND redship --test oot-lake-hylia-minimap)

    # SoH 7b7b799fa, upstream PR 6492 (#1749): in a randomizer file the adult
    # water switch moves Lake Hylia's water up to 10 units a frame, not 1. The
    # row runs the REAL BgSpot06Objects_WaterControl_Lower and _Raise (the
    # switch's pair since SoH 847e3cd32, #1747) and WaterPlaneCutsceneRise on a
    # fake water plane and collision header until each hands the plane over:
    # randomizer lower and rise about 100 frames (about 690 before); the
    # cutscene rise keeps the vanilla pace. Display-free and ROM-free.
    redship_add_test(NAME OoTLakeHyliaWaterSpeed COMMAND redship --test oot-lake-hylia-water-speed)

    # SoH a089fa60b (#1747): Hover Fishing skipped every cast check; it now
    # restores NTSC 1.0 (only the rod-in-wall check, and Link keeps his speed)
    # through VB_NOT_CAST_FISHING and VB_FISHING_ZERO_XZ. The row runs
    # Fishing.cpp's registrar out of ShipInit's map, then the REAL dispatch:
    # off -> both vanilla; on -> the cast keeps Link's speed. The on-state cast
    # check reads the play state's collision and is not driven. Display-free and
    # ROM-free.
    redship_add_test(NAME OoTHoverFishing COMMAND redship --test oot-hover-fishing)

    # SoH c642e8c4d (#1732, the gu_pc.c hunks only): without GBI_FLOATS, Mtx is
    # fixed-point MtxS (int[4][4]) and guMtxIdent called guMtxIdentF(m->m),
    # writing float bit patterns into it. The row fills a Mtx with 0xCD, calls
    # guMtxIdent, checks the exact S15.16 identity words and guMtxL2F round-trip,
    # and locks guMtxF2L/guMtxL2F on -1.5f and 0.25f. Display-free and ROM-free.
    redship_add_test(NAME OoTGuMtxIdent COMMAND redship --test oot-gu-mtx-ident)

    # SoH 5494a81eb, upstream PR 6440 (#1749): Market Sneak replaced text 0x7003
    # for every night guard. The row runs MarketSneak.cpp's registrar out of
    # ShipInit's map, then the REAL OnOpenText dispatch with a fake play state:
    # Kakariko Village -> vanilla text; Market Entrance at night -> the walk
    # offer; no play state or the option off -> vanilla. Display-free and
    # ROM-free.
    redship_add_test(NAME OoTMarketSneakScene COMMAND redship --test oot-market-sneak-scene)

    # SoH 37db03481, upstream PR 6567 (#1749): the injected Gold Skulltula count
    # said "1 tokens". The row runs InjectItemCounts.cpp's registrar, then the
    # REAL OnOpenText dispatch on a vanilla file: 1 -> "token", 2 -> "tokens",
    # French "symbole" / "symboles"; the option off -> vanilla. Display-free and
    # ROM-free.
    redship_add_test(NAME OoTSkulltulaTokenCount COMMAND redship --test oot-skulltula-token-count)

    # SoH 25eb09180, 3be7eff02, 38e12a33c; upstream PRs 6490, 6532, 6686
    # (#1749): Arrow Cycle's rewrite. The row reads ArrowCycle.cpp's own
    # decisions through two test seams and runs the REAL
    # VB_PLAYER_ARROW_MAGIC_CONSUMPTION dispatch: child Link, the Shooting
    # Gallery and minigames cannot cycle; the cycle skips magic arrows the
    # magic cannot pay for; short of magic the draw keeps the vanilla check.
    # Display-free and ROM-free.
    redship_add_test(NAME OoTArrowCycleMagic COMMAND redship --test oot-arrow-cycle-magic)

    # SoH d097e0f60, upstream PR 7592 (#1917): the screen reader's scene bank
    # named the Ganon's Castle interior (13) "Ganon's Castle" and left the
    # grounds (100) empty. The row reads the three source banks through
    # RSBS_SOURCE_DIR: English 13 "Inside Ganon's Castle", 100 in English,
    # French and German set. Display-free and ROM-free.
    redship_add_test(NAME OoTTtsSceneNames COMMAND redship --test oot-tts-scene-names)

    # #1737 (SoH 2af5d2112 #6322): Reworked Targeting. Enhancements/QoL/ReworkedTargeting.cpp answers
    # VB_TOGGLE_Z_TARGET_SWITCH_TARGETS and VB_TOGGLE_Z_TARGET_SWITCH_DIRECTION only while the setting is on. The row
    # runs that registrar out of ShipInit's map, then the REAL GameInteractor_Should dispatch with a fake
    # OoT_gPlayState: off -> vanilla; on with a focus actor -> a plain Z press un-targets; the configured button combo
    # (R) with a next target switches, with none does not; off again -> vanilla. Display-free and ROM-free.
    redship_add_test(NAME OoTCameraTargetingOptions COMMAND redship --test oot-camera-targeting-options)

    # #1741: the pre-#1740 Cosmetics Editor left D-pad mapping ids on the four
    # custom ocarina-note buttons' saved id lists. The row builds that state in
    # the CVar store and runs the start-up clean-up: the stray ids go, the
    # notes' own and unparseable ids stay, every port is scanned, a second run
    # and a second bring-up change nothing, and the D-pad's own list and
    # settings record are untouched. Display-free and ROM-free.
    redship_add_test(NAME OoTOcarinaNoteMappingCleanup COMMAND redship --test oot-ocarina-note-mapping-cleanup)

    # #1336 (SFX-1, SFX-18): func_80096A74 short-circuits via
    # VB_SHOULD_LOAD_BG_IMAGE when camDataIdx == -1, loads normally when
    # camDataIdx >= 0, and Goron.cpp registers RegisterGoronMessages in
    # ShipInit's IS_RANDO map. Display-free and ROM-free.
    redship_add_test(NAME OoTRoomBgCamGuard COMMAND redship --test oot-room-bg-cam-guard)

    # SoH #6709: Camera_Subj4 (the crawlspace camera) writes Link's world position
    # and shape yaw from its eye as console does; read from source (RSBS_SOURCE_DIR).
    # Display-free and ROM-free (src/common/tests/test_oot_camera_subj4.c).
    redship_add_test(NAME OoTCameraSubj4Console COMMAND redship --test oot-camera-subj4-console)

    # #1667 (SoH 7006ef740): a hidden placement (an unshuffled Master Sword) answers
    # IsHintable() false through the item_location.cpp bridge, and WritePlaythrough
    # skips hidden locations (read from source, RSBS_SOURCE_DIR). Display-free and ROM-free.
    redship_add_test(NAME OoTHiddenLocationNotHintable COMMAND redship --test oot-hidden-location-not-hintable)

    # #1591: EnKz_StopMweep restores gameplayCamera and Link cs action behind
    # this->cutsceneCamera != CAM_ID_MAIN instead of re-querying VB_PLAY_MWEEP_CS.
    # Display-free and ROM-free.
    redship_add_test(NAME OoTMweepStopRestoresCamera COMMAND redship --test oot-mweep-stop-restores-camera)

    # #1588: OoT infinite-magic and Barinade rematch-intro VB boundary (source leg +
    # RandomizerOnVanillaBehaviorHandler + RemoveAllQueuedHooks). Display-free and ROM-free.
    redship_add_test(NAME OoTVanillaMagicBoundary COMMAND redship --test oot-vanilla-magic-boundary)

    # #1747 (SoH 6606eefbf #6138, ef014a35e #6663, 3250cc27f #6569, 0ed782ddc
    # #7023, a629af2e9 #6604): the five QoL options' registrars run out of
    # ShipInit's map under each key, then the REAL GameInteractor_Should
    # dispatch: Goron Pot spin, heat haze, Saria's gesture in her house,
    # dropping throw-only actors (and z_player.c's
    # OoT_Player_CanThrowCarriedActor), roll chaining and roll steering.
    # Display-free and ROM-free.
    redship_add_test(NAME OoTQolOptions1747 COMMAND redship --test oot-qol-options-1747)

    # #1917 (SoH 1a8528752, upstream PR 7261): PauseWarp.cpp registrar runs out of
    # ShipInit's map under PauseWarp, verifies TEXT_CANNOT_PLAY_OCARINA_MSG avoids
    # Song of Soaring's ids and builds its English text, L/Z arrow cursor guard,
    # delayed retry on air/missing item-button read, and OnSceneInit retry clear.
    # Display-free and ROM-free.
    redship_add_test(NAME OoTPauseWarp1917 COMMAND redship --test oot-pause-warp-1917)

    # #1921 (upstream PR 6136, upstream PR 7108): RemoteBombchu.cpp ShipInit
    # registration under "*" and gEnhancements.RemoteBombchu, key gating of
    # OnActorInit/OnActorUpdate/OnActorDestroy for ACTOR_EN_BOM_CHU, unconditional
    # OnPlayDestroy registration, no change when StartControl finds no free
    # sub-camera, StartControl reached by a moving Bombchu, control cleared by
    # OoT_RetireAbandonedSession, the option turned off with Majora's Mask running
    # (no Play touched) or OoT running, and OnPlayDestroy with no Player.
    # Display-free and ROM-free.
    redship_add_test(NAME OoTRemoteBombchu COMMAND redship --test oot-remote-bombchu)

    # #1909 (upstream PR 6305): DisableKokiriDrawDistance.cpp registrar, VB_FADE_KOKIRI,
    # EnKo table appearDist + fade, and EnMd fade under func_80AAB5A4. Display-free and ROM-free.
    redship_add_test(NAME OoTKokiriFade COMMAND redship --test oot-kokiri-fade)

    # #1747 (SoH ad7d0a66d, upstream PR 7235): CutsceneTime_SimulateScript steps
    # dayTime through empty day/night scripts, fadeInFrames, CS_CMD_TEXTBOX
    # (real and 0xFFFF), CS_CMD_SETTIME, CS_CMD_MISC freeze time, and null.
    # Display-free and ROM-free.
    redship_add_test(NAME OoTCutsceneTime COMMAND redship --test oot-cutscene-time)

    # #1755: seven small MM options (PictoBoxOnCUp, AlwaysShowShrineFeathers, DashAfterRoll,
    # AlwaysFindRockSirloin, FishermanJumpingGame, Persistent Bunny Hood per file (2Ship upstream PR 1933),
    # Extra Powder Kegs (2Ship upstream PR 1600)). Display-free and ROM-free; restores all state.
    redship_add_test(NAME MMSmallOptions1755 COMMAND redship --test mm-small-options-1755)

    # #1927 (tracker #1755): MM Curiosity Shop Refills (2Ship upstream PR 1465/1518/1523/1752) and
    # Ammo Buyback Seahorse sale. Display-free and ROM-free; restores gSaveContext, CVars, play state, hooks.
    redship_add_test(NAME MMCuriosityShopRefills1755 COMMAND redship --test mm-curiosity-shop-refills-1755)

    # #1884 (tracker #1755): Treasure Chest Shop maze enhancement (Off, Full Height, Tiered; 2Ship upstream PR 1830).
    # Display-free and ROM-free; restores CVar, timer state, and wall arrays.
    redship_add_test(NAME MMTreasureChestShopMaze1755 COMMAND redship --test mm-treasure-chest-shop-maze-1755)

    # #1926 (tracker #1755): Boss Health Multiplier (2Ship upstream PR 1735) and Goron Rolling Spikes Require Shield
    # (2Ship upstream PR 1818). Display-free and ROM-free; restores gSaveContext, CVars, play state, input, and hooks.
    redship_add_test(NAME MMDifficultyOptions1755 COMMAND redship --test mm-difficulty-options-1755)

    # #682: the curated MM enhancement toggles, in two halves that fail
    # differently on purpose.
    #
    # MenuMmEnhancementRows is the PRESENTATION half. The contributed Combo page
    # is registered (a file-scope registrar in a WHOLE_ARCHIVE'd OoT archive, but
    # #516/#640 are what "should not be elidable" looked like last time), every
    # manifest key has a row bound to exactly that key, every row is inside the
    # one column the page draws, and each row's ADR 0004 §5 presentation matches
    # its manifest liveness class — driven TWICE per row, because ApplyPresentation
    # is called from a PreFunc with its own name as the base and a non-idempotent
    # one compounds the suffix (the defect #497's lane found). All four shipped
    # rows are Live, so the leg that matters most — what a Partial or Dormant row
    # renders — is driven with synthetic rows through the same call.
    #
    # MMEnhancementToggles is the EVIDENCE half, MM-side because the registries
    # are. Per key: exactly one `S2H::ShipInit` registrar under the CVar the menu
    # writes (provider linked AND its initializer ran, in one observation), the
    # registry settles empty with the key off, exactly one registrant with it on,
    # and NOTHING in the other keys' registries — arming one at a time is what
    # makes the attribution exact rather than "something registered". It is also
    # the only possible gate for MM's `RegisterAutosave`, whose symbol name OoT's
    # own static twin satisfies, which is why check-registrar-elision.sh
    # deliberately leaves it off its allowlist. Its last leg is the one #653's
    # triage asked for: drive the real `MM_GameOver_Update` from
    # GAMEOVER_DEATH_FADE_OUT with `gEnhancements.Kaleido.GameOver` cleared and
    # then set, and assert the branch — vanilla reload versus the kaleido prompt
    # arm. That key has no registrar at all (two inline CVar reads in MM's decomp),
    # so its read site IS its liveness evidence.
    #
    # Both display-free and ROM-free; both need the shared bring-up for the CVar
    # store but no window.
    redship_add_test(NAME MenuMmEnhancementRows COMMAND redship --test menu-mm-enhancement-rows)
    redship_add_test(NAME MMEnhancementToggles COMMAND redship --test mm-enhancement-toggles)
    # MM's randomizer options and tricks as Randomizer pages (ADR 0004's
    # 2026-09-27 host amendment, moved under the Randomizer header by #1101).
    # Display-free and ROM-free, like the two rows above: it builds a SohMenu
    # probe, walks the registered rows of Randomizer > MM Randomizer and
    # Randomizer > MM Tricks, and runs their PreFuncs and Callbacks itself. The
    # row set must equal MM's descriptor table, each row must sit in the model's
    # column, carry the model's state (live, blocked with its reason, frozen) and
    # write only through the gated writers, and the Windows page must no longer
    # offer the retired pop-out.
    redship_add_test(NAME MenuMmRandomizerPages COMMAND redship --test menu-mm-randomizer-pages)

    # #1747: Minigame options backport (SoH #6965, #6975, #6991, #6517, #6982, #6476, #6778).
    # Drives IngoRaceOnce.cpp, HorsebackArchery.cpp, DivingGameTimer.cpp, and RupeeDash.cpp
    # registrars and real GameInteractor_Should / OnPlayerUpdate dispatch. Display-free, ROM-free.
    redship_add_test(NAME OoTMinigameOptions COMMAND redship --test oot-minigame-options)

    # #1930: OoT runtime enhancement backports (upstream PR 7126, 7542, 7555, 7554, 7528).
    # Drives StreamedMusic, Disable2DBackgrounds, Scene_CommandLightSettingsList, DisableFixedCamera
    # shops, and OneHitGoldSkulltulas registrars and dispatches. Display-free, ROM-free.
    redship_add_test(NAME OoTEnhBackports1917 COMMAND redship --test oot-enh-backports-1917)

    # #1747: Minimum heat/water timer backport (upstream PR 7373, commit a93fec263).
    # Drives HazardTimerMin.cpp registrars and real GameInteractor_ExecuteOnGameFrameUpdate
    # dispatch across save-load and timer-state legs. Display-free, ROM-free.
    redship_add_test(NAME OoTHazardTimerMin COMMAND redship --test oot-hazard-timer-min)

    # Every --test row in one process, so its time grows with the table. On the hosted
    # Windows runner it took 50 s and then timed out at the 60 s default (2026-11-11).
    redship_add_test(NAME AllTests COMMAND redship --test all
        TIMEOUT 300)

    # Registration-completeness guard (#376). Diffs the dispatch table the
    # binary actually links (`redship --test list`) against the rows registered
    # above, and FAILS on a disagreement in either direction: a gTests[] entry
    # with no row, or a row naming an entry that does not exist.
    #
    # It carries the "redship" label on purpose, so it runs in the tier it
    # polices — CI's `ctest -L "^redship$"` picks it up with no workflow change.
    # That makes this tier every redship_add_test row above, unchanged, plus
    # this guard.
    redship_add_test(NAME TestRegistrationComplete
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DMANIFEST=${CMAKE_BINARY_DIR}/redship-test-manifest.txt
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckTestRegistration.cmake)
    # Its red half (#1465): the same guard over the real manifest plus one
    # synthetic line per leg must fail, naming the row -- a rando-label row
    # missing from the `--test all` skip list, a non-generating declaration on a
    # skipped row, and a stale declaration.
    redship_add_test(NAME TestRegistrationAllSkipGuardRed
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DMANIFEST=${CMAKE_BINARY_DIR}/redship-test-manifest.txt
                -DSCRATCH_DIR=${CMAKE_BINARY_DIR}/test-registration-red
                -DGUARD=${CMAKE_CURRENT_LIST_DIR}/CheckTestRegistration.cmake
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckTestRegistrationRed.cmake)

    # Dispatch-table entries that deliberately have no dedicated CTest row.
    # Both predate this refactor and both still execute inside AllTests, which
    # runs the whole table; they simply never got a row of their own. Listing
    # them here is what lets the guard treat every OTHER row-less entry as an
    # error. The guard hard-fails if one of these leaves gTests[] or later gains
    # a row, so the list cannot rot into a rubber stamp.
    redship_test_exempt(lifecycle "Game lifecycle unit tests — runs inside AllTests only")
    redship_test_exempt(midos-house "Test-entrance (--test-entrance) path — runs inside AllTests only")
    # AllTests runs both, so the --test all skip-list check (#1465) asks whether they generate: neither does.
    redship_test_not_generating(lifecycle "TestLifecycle_RunAll only: no InitOTRForMMFirstBoot, no seed")
    redship_test_not_generating(midos-house "ComboEntrance link lookup only: no InitOTRForMMFirstBoot, no seed")

    # ========================================================================
    # Rando seed-generation test (requires a display for the Fast3dWindow
    # bring-up but NO game archives — CI runs it under xvfb-run; issue #337).
    # Not in the "redship" label because that tier runs display-free.
    # ========================================================================
    redship_add_test(NAME RandoGen COMMAND redship --test rando-gen
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # #560 ("Why CI never saw it"): every OTHER row in this tier sets
    # RSBS_DISABLE_OTR_INIT=1, which skips the whole OTRMessage_Init /
    # OTRAudio_Init / OTRExtScanner / VanillaItemTable_Init / DebugConsole_Init
    # block (games/oot/soh/OTRGlobals.cpp:1811-1823). The flag started life as a
    # bisect knob for init crashes (#199, e2a181c1) and reached this tier as
    # diagnostic scaffolding in the row above (#339, 8dc2786d) — it was then
    # copied verbatim onto 13 more rows. No row ever justified it independently —
    # but it turned out to be load-bearing for a reason nobody had written down,
    # found by adding this row and watching it hang for 300s on Linux CI:
    #
    #   CI staged soh.o2r where only the install rules look
    #   (${CMAKE_BINARY_DIR}/soh), while ctest rows run with cwd =
    #   ${CMAKE_BINARY_DIR} and resolve archives via LocateFileAcrossAppDirs,
    #   which probes the app-config dir, then the binary's own directory, then
    #   "./" — all three being ${CMAKE_BINARY_DIR} for a ctest row, and none of
    #   them ${CMAKE_BINARY_DIR}/soh. So every row in this tier was booting
    #   with ZERO archives mounted. With none loaded, libultraship PAUSES the
    #   ResourceManager thread pool forever (ResourceManager.cpp:58-61, "Nothing
    #   ever unpauses the thread pool"), and OTRAudio_Init's synchronous
    #   ResourceMgr_LoadDirectory("audio") then deadlocks on .get().
    #
    # The archives are now staged where the rows look, in both places they can
    # come from: the build itself (copy-existing-otrs.cmake and the Generate*Otr
    # targets also copy into ${CMAKE_BINARY_DIR}, which is what makes a plain
    # local `ctest --test-dir <dir>` work), and a staging step in each workflow
    # (CI downloads the archives as artifacts and never runs those targets in the
    # test job). So the tier runs with soh.o2r mounted and the pool live —
    # locally and on CI alike. With that fixed nothing in the block
    # needs the flag: soh.o2r carries no `audio/` entries so the precache is a
    # no-op and the audio thread parks on audio.cv_to_thread (no frame loop
    # signals it); OTRExtScanner / VanillaItemTable_Init / DebugConsole_Init are
    # pure in-process work; and OTRMessage_Init self-skips on its inner
    # hasGameArchive gate, which is false wherever oot.o2r is absent. The row
    # additionally asserts a mounted archive BEFORE bring-up, so a staging
    # regression fails in a second instead of hanging, and pairs OTRAudio_Init
    # with OTRAudio_Exit (defensively — `--test` mode ends at _Exit and never runs
    # static destructors today).
    #
    # This is the ONE row whose bring-up matches a player's, and the only one
    # whose fill runs on a worker thread (the 1-arg GenerateRandomizer overload
    # that z_file_choose.c:824 reaches, not the synchronous 3-arg one). It
    # asserts the un-masking before it generates, so re-adding the flag here
    # fails the row instead of quietly turning it into a RandoGen clone.
    #
    # It does NOT reproduce #560's crash and is not meant to: both sides of that
    # race read oot.o2r-only entries and one of them is the render thread, so a
    # ROM-free display-only tier structurally cannot host it. See #560.
    #
    # Deliberately NOT folded into RandoGen: that row's masked configuration is
    # the one 13 siblings share, so it stays as-is and this row is the diff.
    redship_add_test(NAME RandoGenFullInit COMMAND redship --test rando-gen-full-init
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy")

    # Hint validity (#441): a gossip stone read "catching Big Poes leads to No
    # Item" while that seed's spoiler named a real item, so the fill was fine
    # and only hint-side resolution was broken. Locks that no generated hint
    # resolves to the no-item sentinel. Same display-but-no-archives tier.
    redship_add_test(NAME RandoHintValidity COMMAND redship --test rando-hint-validity
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # Hint reload (#441), the RUNTIME complement to RandoHintValidity. That lock
    # re-renders hints against the same live, fully-filled context, so it cannot
    # see the operator-visible break: an item hint resolves its item at runtime
    # from the placement table, and a fresh game AND a reload both rebuild that
    # table from the save (FileChoose_LoadGame -> Save_LoadFile -> LoadRandomizer).
    # This drives the real save -> Rando::Context reset -> reload cycle and locks
    # that item hints still name their real item afterward. Same tier.
    redship_add_test(NAME RandoHintReload COMMAND redship --test rando-hint-reload
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # Cross-game arrival lock (#441) — THE root-cause lock. A switch into OoT
    # cold-boots the title chain, whose Title_Destroy -> OoT_Sram_InitSram ->
    # Save_Init wiped the Rando::Context placement table while the frozen save was
    # restored without re-running LoadRandomizer, so every item hint stranded on
    # "No Item" though its location phrasing survived (ClearItemLocations never
    # touches hintTable). Drives the real Save_Init with and without the arrival
    # flag. Same display-but-no-archives tier.
    redship_add_test(NAME RandoHintCrossGame COMMAND redship --test rando-hint-crossgame
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # Frame interpolation in MM (#965). The shared Graph_ProcessGfxCommands runs
    # both games' frames but built its interpolated sub-frames from OoT's recorder
    # only, while MM's draws record into MM's own, so interpolation did nothing in
    # MM. Records into both recorders and locks that the processor's step reads
    # the active game's, and nothing on the first frame after a switch. Needs the
    # window (the recorders run only while GetInterpolationFPS() is above 20), so
    # it sits in this display tier.
    redship_add_test(NAME CrossGameFrameInterpolation COMMAND redship --test crossgame-frame-interpolation
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # W6-MODES-DIFF (#1236, #1240): SoH's Mirrored World row sets gModes.MirroredWorld.State, the key MM acts on,
    # through its translator (games/mm/2s2h/mm_mirrored_world_test.cpp): Off and Always exactly, the Dungeons modes
    # per MM scene. Display-free and ROM-free.
    redship_add_test(NAME MMMirroredWorld COMMAND redship --test mm-mirrored-world
        LABEL rando)
    # It sets CVars through the shared bring-up and generates nothing, so `--test all` runs it (#1465).
    redship_test_not_generating(mm-mirrored-world "CVar translator only: no InitOTRForMMFirstBoot, no seed")

    # #575 H1: the one shared hint AREA vocabulary (src/common/combo_area.c).
    # Unlike the two rows above it is display-free and ROM-free, so it sits in
    # the redship tier: names unique per half and invertible, no OoT name equal
    # to an MM name, every MM check but the enemy drops in an MM area through
    # MM's adapter and every MM area holding a check, every RandomizerArea in a
    # distinct OoT area named in OoT's own English text, the dead
    # RandoStaticRegion decoy gone, and combo_area.{h,c} free of game headers.
    # RandoHintReload (above) holds the OoT adapter's answers across a reload.
    redship_add_test(NAME ComboAreaVocabulary COMMAND redship --test combo-area-vocabulary)

    # Song shuffle modes. Stock (RandoGen above) already covers mode 1 — "Song
    # Locations" is the default — which is the mode that regressed when the
    # linker dropped ShuffleSongs.cpp.o from the static soh_rando archive and
    # left the fill with 12 songs and 0 song locations.
    redship_add_test(NAME RandoGenSongsDungeonRewards COMMAND redship --test rando-gen
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_DIAG_CVARS=gRandoSettings.ShuffleSongs=2")
    redship_add_test(NAME RandoGenSongsAnywhere COMMAND redship --test rando-gen
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_DIAG_CVARS=gRandoSettings.ShuffleSongs=3")
    # 490e13616 (#1749): rando-gen's Ice Trap Percent leg at 50%, where every junk item draws one roll, so the
    # counter that RandoGen's default world asserts at zero is shown to count.
    redship_add_test(NAME RandoGenIceTrapPercent COMMAND redship --test rando-gen
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_DIAG_CVARS=gRandoSettings.IceTrapPercent=50")
    # The same leg under Item Pool Plentiful (0), whose extra items shrink the junk room: junk is still added
    # and Ice Trap Percent 0 still draws no roll for it.
    redship_add_test(NAME RandoGenIceTrapPlentiful COMMAND redship --test rando-gen
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_DIAG_CVARS=gRandoSettings.ItemPool=0")

    # #510: the reverse foreign pool over a REAL OoT fill. In the `rando` tier
    # rather than the display-free one for a correctness reason, not a
    # convenience one: OoT's host predicate reads GetPlacedRandomizerGet(), a
    # FILL RESULT, so with no fill every location is RG_NONE, the predicate
    # accepts nothing, and a "only chests are hosts" assertion passes with a
    # count of zero. The row asserts a NON-ZERO eligible-host count and prints
    # it, so host supply is visible before it becomes a shortfall.
    # (#510's ForeignPlacementOoT row is RETIRED with the reverse overlay pass it
    # locked; ADR 0010 increment 3, lane K11. Its successor is ComboSingleBag.)

    # ADR 0010 increment 2 (#644): THE MERGED CREATION EVENT, end to end. The
    # freeze precedes OoT's Fill(), the whole MM half is authored and armed at
    # the file-create seam with MM never booted, OoT's own in-progress save
    # survives the shared-gSaveContext bracket byte-exact, the arrival hydrates
    # or refuses and NEVER generates (a dispatch counter, not a comment), the
    # #582 budget is the ruled one, the pair writes ONE spoiler carrying both
    # crossing directions (#660), #585's join is in force, and (#582) the
    # on-screen progress overlay paints frames from INSIDE the blocking creation
    # call — which needs both a real window and a real creation, so this row is
    # the only place in the suite where it can be observed at all.
    #
    # In the `rando` tier for the same correctness reason as the row above: the
    # creation event refuses to run without a live pairing identity, and every
    # table it authors reads a fill result. The timeout is generous because this
    # row runs TWO real generations (OoT's plus the paired MM half) plus the
    # #585 probe's repeated graph traversals.
    redship_add_test(NAME ComboCreationEvent COMMAND redship --test combo-creation-event
        LABEL rando
        TIMEOUT 420
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # Lane C0 (#392): MM's 2ship_rando is un-elided and actually generates —
    # region graph populated via ShipInit registrars, OnFileCreate runs
    # GeneratePools + the glitchless logic apply headlessly, spoiler JSON
    # written with the 2S2H_RANDO_SPOILER tag. Same harness shape as the OoT
    # rando-gen rows (display via xvfb, no game archives).
    redship_add_test(NAME MMRandoGen COMMAND redship --test mm-rando-gen
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # #439: the paired MM world must activate on the flow a player actually
    # takes. MMRandoGen above drives the OnSaveInit chain DIRECTLY, which is
    # why CI stayed green through an entire playtest in which MM never paired:
    # entering MM through the Happy Mask Shop performs a cold gamestate-chain
    # boot (ConsoleLogo -> TitleSetup -> Play_Init) that authors a vanilla
    # bootstrap save and never dispatches OnSaveInit at all. This row drives
    # that boot + the real MM_Play_ConsumeStartupEntrance consumption point,
    # and additionally locks that an existing MM save (vanilla or already
    # paired) is never regenerated. MMRandoGen stays as direct-chain
    # regression cover. Same display requirement, hence the same label/env.
    redship_add_test(NAME MMPairSwitchEntry COMMAND redship --test mm-pair-switch-entry
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # #879 (operator ruling 2026-10-09): the combo owns MM's paired start. A real
    # paired creation, with a 2Ship `CVars.gRando.StartingItems` block present
    # that names a different list, grants MM exactly the Ocarina of Time and the
    # Song of Time; the creation stamp is the same with and without the block;
    # the Kokiri Sword and the Hero's Shield are in MM's pool and placed in the
    # world. Same display requirement as MMPairSwitchEntry, hence the same
    # label/env; the timeout covers one OoT generation plus MM's half.
    redship_add_test(NAME MMPairedStart COMMAND redship --test mm-paired-start
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1671 lane B1: paired creations with MM's Shuffle Ocarina on, at the default
    # rung and the No Logic rung: the start is the Song of Time alone, the Ocarina
    # is an MM pool item the bag places and the arrival credits, the moon crash
    # plays New Cycle; the identity list and the option-off stamp never move.
    # Same label/env; two generations, hence the longer timeout.
    redship_add_test(NAME MMPairedStartShuffleOcarina COMMAND redship --test mm-paired-start-shuffle-ocarina
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1069: the same paired creation under the Shared Song of Time rule (OoTMM
    # sharedSongTime): MM's start is the Ocarina alone and the song is an MM pool
    # item (the pair's one copy); with the rule off the start keeps it; MM's
    # identity list and creation stamp never move with the rule. Same label/env.
    redship_add_test(NAME MMPairedStartSharedSongTime COMMAND redship --test mm-paired-start-shared-song-time
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # ADR 0010 increment 1.2, lock (b), single-run half: a paired generation
    # whose first ladder attempt fails DETERMINISTICALLY climbs one rung,
    # converges through the real OnSaveInit chain, reports its winning
    # attempt, stamps the provenance record, and writes the world digest.
    # The failing rung is INJECTED (one short foreign-placement pass) rather
    # than scan-pinned: measured 2026-07-31, every natural first-attempt
    # failure under the dead-end-prone profile was the fill's 10s WALL-CLOCK
    # abort, and pinning one of those would pin a race that flips on machine
    # speed. Rationale, the scan recipe and the wall-clock discriminator live
    # at kLadderMasterSeed in games/mm/2s2h/mm_rando_gen_test.cpp. Also the
    # --test row the completeness guard requires for the mm-paired-attempt
    # dispatch entry. Timeout above its siblings: the fill runs twice by
    # construction.
    redship_add_test(NAME MMPairedAttemptGen COMMAND redship --test mm-paired-attempt
        LABEL rando
        TIMEOUT 240
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # ADR 0010 increment 1.2, lock (b), two-process half: the SAME pinned seed
    # must produce a byte-identical digest — final seed, winning attempt,
    # placement hash, every foreign placement — across two fresh processes
    # (CMake/CheckPairedAttemptDeterminism.cmake; two processes for the same
    # generator-re-entry reason SeedDeterminism uses them). This is the row
    # that goes red if the ladder derivation ever consumes runtime state the
    # documented hash recipe does not name. A meta row (its COMMAND drives no
    # --test entry); larger timeout because it runs the windowed bring-up twice.
    redship_add_test(NAME MMPairedAttemptDeterminism
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckPairedAttemptDeterminism.cmake
        LABEL rando
        TIMEOUT 480
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1"
        OUTPUTS "crossos=paired-attempt-run1.txt"
                "compare=paired-attempt-run2.txt")

    # ADR 0010 increment 1.2, lock (c): a profile that CANNOT converge (every
    # check excluded, so every attempt dies pre-fill) exhausts the bounded
    # ladder at the real switch-entry arrival and refuses LOUDLY — save
    # reverted to vanilla, slot latched REFUSED(generation) through the #533
    # machinery, no leaked placements, no stale provenance — while the same
    # arrival with the fixture undone generates and latches nothing. The
    # anti-regression row for the silent-vanilla-revert class (#564 V7).
    # Its third and fourth legs are the budget boundary (#950): a BUDGET STOP,
    # per attempt (a one-round budget) or for the whole creation (a one-round
    # total after a real fill), must stop the ladder at attempt 1 rather than
    # climb to a different world, so a budget can refuse a seed but never pick
    # its world.
    redship_add_test(NAME MMPairedExhaustion COMMAND redship --test mm-paired-exhaustion
        LABEL rando
        TIMEOUT 240
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #950: the creation's budget counts fill rounds, not milliseconds, so a seed
    # is creatable on every machine or on none. One seed created four times
    # through the real event: refused identically under a squeezed round budget at
    # host scale 100% and 300%, created identically (same rounds, placements and
    # crossings) under the shipped budget at both.
    redship_add_test(NAME MMRoundBudgetHostScale COMMAND redship --test mm-round-budget-host-scale
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #950: every golden seed (default, profile-v1, entrances, #982's shopsanity
    # and direction-forward, #978's all-masks, #1367 R5's beatable-only, the ladder
    # world; #982's mm-nearly-no-logic is the default world since #1367, and the
    # no-logic golden runs no round, so it has no budget to fit) still creates on
    # its pinned attempt inside the shipped round budget, and its bagSeed,
    # bagRounds and mmPairedAttempt match the golden's when the golden is in the
    # tree (bagSeed tells the profiles apart; #982).
    # TIMEOUT 600 (#1692): 193 s of its 300 at -j1 on the hosted Windows runner (run
    # 44165289141), the closest any rando row came to its timeout, before the tier
    # ran two rows at a time. It asserts fill ROUNDS, never time (gen_budget.h, #950).
    redship_add_test(NAME GoldenSeedsRoundBudget COMMAND redship --test mm-golden-seeds-round-budget
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_GOLDEN_DIR=${CMAKE_SOURCE_DIR}/tests/golden")

    # #439 follow-up: MMPairSwitchEntry locks the cross-game arrival convergence;
    # this row locks the OTHER paths into MM gameplay the arrival fix does not
    # touch. The IS_RANDO COND_HOOKs (Rando.h: saveType == SAVETYPE_RANDO, re-
    # evaluated on every OnSaveLoad) must match the save at every convergence:
    # the file-select LOAD must RE-ARM after the boot chain's disarming
    # OnSaveLoad (the disarm-then-rearm ordering #439 got wrong on the arrival
    # path, and the ordering the owl-save reload relies on), and an in-session
    # reload (Song of Time / cycle reset / DayTelop) must leave a live rando
    # session's armed hooks untouched. Same display requirement, hence the same
    # label/env.
    redship_add_test(NAME MMReloadArmState COMMAND redship --test mm-reload-arm-state
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # The operator-confirmed P0. A moon crash (three-day clock expiring, e.g.
    # while AFK) runs Sram_ResetSaveFromMoonCrash, which re-reads the file from
    # flash and memcpy's sizeof(Save) over gSaveContext.save. ShipSaveInfo --
    # saveType AND the whole rando block -- is a MEMBER of Save, and a cross-game
    # paired world lives only in memory until the player saves, so the reload
    # stripped the randomizer identity: every IS_RANDO COND_HOOK unregistered and
    # MM played vanilla, permanently, because the next switch-out froze that save.
    # Probes arm state through a VB verdict, not a hook count (COND_HOOK's
    # Unregister is deferred, so a count lags a disarm and would pass vacuously).
    # Same display requirement, hence the same label/env.
    redship_add_test(NAME MMMoonCrashArmState COMMAND redship --test mm-moon-crash-arm-state
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # #487, the same class on the save a player performs every cycle. An owl
    # save ends in Sram_UpdateWriteToFlashOwlSave re-reading the file it just
    # wrote and memcpy'ing it over gSaveContext for offsetof(SaveContext,
    # fileNum) -- all of struct Save, ShipSaveInfo included. MM's flash read is
    # a no-op stub in single-exe (games/mm/2s2h/mm_save_manager_stubs.c), so
    # that commit writes ZEROS over the paired world's randomizer identity, in
    # live gameplay. Also covers the file-copy leg (func_80147414).
    #
    # Tier: `rando`, not `redship`, and the choice was made on evidence rather
    # than by copying the neighbours (#491 step 1). The display requirement
    # comes from the DISPATCHER, not from the save code: every bridge in
    # mm_rando_gen_test.cpp runs InitOTRForMMFirstBoot, whose OTRGlobals ctor
    # constructs a Fast3dWindow when no window exists (games/oot/soh/
    # OTRGlobals.cpp). The probe additionally needs MM_Rando_Init and a
    # populated Rando::Logic::Regions. A display-free row IS possible for the
    # flash code alone -- MMFlashFileNumOob drives Sram_ResetSaveFromMoonCrash
    # with no window -- but it cannot carry the VB arm-state probe, which is
    # this row's entire point.
    redship_add_test(NAME MMOwlSaveArmState COMMAND redship --test mm-owl-save-arm-state
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # #578 finding (b): the Great Bay Temple boss-key connection is trick-gated.
    # Tier `rando` for one reason, stated so nobody "tidies" it into the cheap
    # tier: the edge is a std::function inside Rando::Logic::Regions, and that map
    # is populated by ShipInit registrars reached only through
    # InitOTRForMMFirstBoot, whose OTRGlobals ctor constructs a Fast3dWindow. The
    # probe evaluates the REAL lambda rather than re-stating its condition, which
    # is the whole point — a re-statement would pass with the gate deleted. The
    # table lock and finding (a)'s probe are graph-free and live in MMTrickTable.
    redship_add_test(NAME MMTrickGbtGate COMMAND redship --test mm-trick-gbt-gate
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # ========================================================================
    # Lane B — unified seed -> paired world (Phase 3.0)
    #
    # The pinned settings profile is the second half of the "one seed -> paired
    # world" contract: Playthrough_Init re-seeds the RNG with Hash(seed +
    # settings-string), so a seed reproduces a fill only under identical settings.
    # RSBS_DIAG_CVARS is that pinning vehicle; both rows below pin the same
    # profile (stock rando defaults + ShuffleSongs=2, the "RSBS unified pinned
    # profile v1").
    # ========================================================================
    #
    # Single-run lock: generation succeeds AND the LIVE producer stamps
    # gComboCtx.sourceIsRando/sharedRandoSeed at generation time (the dispatch
    # fails if it does not). Also the --test row the completeness guard requires
    # for the rando-determinism dispatch entry.
    redship_add_test(NAME RandoDeterminism COMMAND redship --test rando-determinism
        LABEL rando
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_DIAG_CVARS=gRandoSettings.ShuffleSongs=2")
    # Determinism diff: run the same seed twice in TWO processes and assert the
    # worlds are byte-identical (see CMake/CheckSeedDeterminism.cmake — two
    # processes because generator re-entry is unverified; distinct digest paths
    # because the same-seed spoiler log overwrites itself). A meta row (its
    # COMMAND drives no --test entry). Larger timeout than the single-run rows: it
    # spins up the windowed bring-up twice under llvmpipe.
    redship_add_test(NAME SeedDeterminism
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckSeedDeterminism.cmake
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_DIAG_CVARS=gRandoSettings.ShuffleSongs=2"
        OUTPUTS "crossos=seed-determinism-run1.txt"
                "compare=seed-determinism-run2.txt")

    # ========================================================================
    # #688 — THE GOLDEN ROWS. Stored digests, so a MOVED world fails.
    #
    # The three rows above and MMPairedAttemptDeterminism all diff two runs of
    # the SAME binary against each other. They detect NONDETERMINISM and nothing
    # else: a change that moves every placement deterministically passes every
    # one of them. These rows compare ONE run against a digest checked into
    # `tests/golden/`, which is the only thing in this tree that can make "the
    # generated world did not change" fail. They do not replace the self-diffs —
    # neither property implies the other — and they run the generation once
    # rather than twice, so the tier cost is one extra generation per row.
    #
    # Re-pinning is deliberate and reviewable: `cmake --build <dir> --target
    # regen-golden-digests` rewrites the files and the DIFF is the review
    # artifact. Policy and the field-by-field reading: docs/determinism-goldens.md.
    #
    # PROFILE COVERAGE. Two OoT profiles, because a single golden would pin one
    # settings profile's fill and say nothing about whether a change is
    # settings-sensitive:
    #   - `default` is the shipped SETTINGS profile (no RSBS_DIAG_CVARS at all),
    #     generated ARCHIVE-FREE. Until #702 that was a different world from the one
    #     a ROM-mounted run generates (the exclude-location groups dropped out of
    #     the settings string there); since #702 it is the same world, and a
    #     ROM-staged run checks both environments against this one golden;
    #   - `profile-v1` is the pinned "RSBS unified pinned profile v1"
    #     (ShuffleSongs=2) the self-diff rows above use, so the golden and the
    #     self-diff describe the same world and can be read against each other.
    # Both resolve combo direction BOTH at the shipped defaults, so both cover
    # BOTH crossing directions: crossingDigest over the single bag's crossings,
    # then crossingsInOoT plus the per-slot crossingOoT<n> lines (OoT checks
    # hosting MM items) and crossingsInMM plus the per-slot crossingMM<n> lines (MM
    # checks hosting OoT items) are in every one of these digests.
    #
    # #949: every digest of a COMPLETE paired world also folds what a player reads,
    # pays and starts with, which no placement hash can see: ootHint*/mmHint* (every
    # enabled hint with its English text, and the gossip stones' candidates and
    # text), mmFoolishAreas, ootPrice*/mmPrice* (every priced check), ootStartingItems,
    # mmStartingItems and mmStartInventory (the frozen start and what was granted),
    # and entranceCount/entranceDigest (the entrance table). The armed-caps golden
    # stops before the fill, so it carries none of them.
    #
    # Timeout is 300, which is the number SeedDeterminism carries too — the
    # clause that used to sit here ("not SeedDeterminism's") described the same
    # literal it was distinguishing itself from. What a golden row does IS the
    # cheaper half of what SeedDeterminism does: one windowed bring-up and one
    # generation, against two of each. 300 is headroom for a loaded hosted runner
    # under llvmpipe rather than a derived figure. Measured on the merged tip (run
    # 35650187916): all three rows together take 10.9 s on the Windows leg and
    # 4.5 s on the Linux leg.
    # ========================================================================
    # ONE TABLE, THREE CONSUMERS: the CTest rows below, and BOTH re-pin targets
    # generated from REDSHIP_GOLDEN_REGEN_TARGETS further down
    # (`regen-golden-digests` and `regen-golden-digests-rom-mounted`, one inner loop
    # over this table each). A golden therefore can never be RE-PINNED under a
    # different profile than the row CHECKS it under. That drift would be silent and
    # green — the worst possible failure for an oracle — and it is the reason this is
    # a table instead of nine hand-written blocks. The guarantee is only worth as
    # much as the fields every consumer actually reads: the regen loop below reads
    # all of 1, 2, 3, 4, 5 and 6, and a field added here must be wired into all three
    # consumers in the same commit. (This header said "TWO CONSUMERS" for one PR
    # after the second re-pin target was added, in the comment whose whole job is to
    # tell the next author how many places a new field must reach.)
    #
    # WHERE THESE ROWS ARE ACTUALLY ENFORCED: on BOTH CI legs and in the operator's
    # local ROM-staged run, all three by `LABEL rando`. Linux runs the `rando` tier
    # under xvfb-run; Windows runs the same label directly (#709 — measured 28/28 on
    # windows-latest, against the old expectation that a hosted runner could not
    # bring up the Fast3dWindow these rows need; before #709 the Windows job
    # selected only these three rows, by `--tests-regex '^Golden'`). The
    # archive-sensitive rows used to SKIP in a ROM-staged local
    # tree, leaving the merge gate with no golden coverage at all; they now run their
    # dispatch from an archive-free sandbox AND, since #702, in the ROM-mounted build
    # directory too (CheckGoldenDigest.cmake), so the local gate enforces them in
    # both environments — and a sandbox that cannot be built FAILS the row rather
    # than skipping it, so no path is left on which one of these rows reports
    # nothing.
    #
    # If you add a golden row here it gets `LABEL rando` from the loop below and so
    # runs on both CI legs and locally; nothing else selects it. (Until #709 the
    # Windows leg selected golden rows by name, and this loop FATAL_ERRORed on a row
    # not named `Golden...` to keep that selection honest; with the leg running the
    # label, the name carries no enforcement and the check was retired with it.)
    # Full picture: the header of CMake/CheckGoldenDigest.cmake and
    # docs/determinism-goldens.md.
    #
    # THE ARCHIVE SET IS PART OF THE PIN, and field 4 says how. Hosted CI can
    # never have ROM-derived archives, so the goldens pin the archive-free world.
    # Until #702 the ROM-mounted world was a different one (the 2,449 per-area
    # exclude-location options dropped out of the settings string Playthrough_Init
    # hashes: 638 folded option lines against 3087); since #702 it is the same
    # world, and a ROM-staged local run proves that on every row: it
    # hard-links the binary and the PORT archives into
    # <build>/golden-archive-free/<name>/ and runs the dispatch there, because the
    # binary resolves archives from its own directory as well as from the cwd, THEN
    # runs it again in the build directory with oot.o2r/mm.o2r mounted, and
    # requires both digests to equal the golden and each other. The
    # port archives are resolved from the build directory AND from the binary's own
    # directory, and a sandbox that ends up with none of them fails rather than
    # pinning a no-archive world. `mods/`, `assets/` and the rest of the build
    # directory do NOT travel into the sandbox — the goldens pin the world a hosted
    # runner reproduces, and the sandbox is not "the build directory minus the ROM
    # archives" (CheckGoldenDigest.cmake, _archive_free_sandbox).
    # Fields: <ctest-name>|<golden-name>|<dispatch>|<digest-env-var>|<archive-free-only>|<extra-env>[|<require-positive>]
    # <extra-env> holds VAR=value assignments separated by '^' (#982), never ';'
    # (the field is split into a CMake list on '|').
    # <require-positive> (optional, #1600 step 7): digest fields, separated by ',',
    # that CheckGoldenDigest requires present and non-zero in the GENERATED digest
    # before it compares or re-pins (REQUIRE_POSITIVE). Read by the CTest loop AND
    # both re-pin targets below.
    set(REDSHIP_GOLDEN_DIGESTS
        "GoldenSeedDigestDefault|seed-digest-default|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|"
        "GoldenSeedDigestProfileV1|seed-digest-profile-v1|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gRandoSettings.ShuffleSongs=2"
        # The paired MM world's own golden. Its digest carries the ladder rung the
        # world converged through (winningAttempt / mmPairedAttempt), so this row
        # pins not just the world but the DERIVATION that reached it.
        # Field 4 ON since ADR 0010 increment 3 (lane K11): the ladder world's
        # identity comes from a real OoT generation, whose settings string depended
        # on the mounted archive set until #702.
        "GoldenPairedAttemptDigest|paired-attempt-digest|mm-paired-attempt|RSBS_ATTEMPT_DIGEST_OUT|ON|"
        # #681 review: the ARMED reverse draw. The three goldens above run the
        # shipped profile, which arms no give-capability family, so the
        # capability rows and the per-family budget never ran under any pin. The
        # dispatch arms all four families through MM's option CVars itself and
        # stops after the OoT half (the armed MM fill rides its wall-clock abort
        # on this seed). Same seed and OoT settings as seed-digest-default, so the
        # two files differ only in what the capability narrowing changed.
        "GoldenSeedDigestArmedCaps|seed-digest-armed-caps|rando-armed-caps-digest|RSBS_SEED_DIGEST_OUT|ON|"
        # #949: the entrance table. Under the shipped profile it is empty, so
        # entranceDigest pins nothing in the goldens above; this profile shuffles
        # every interior and the overworld (132 overrides on the pinned seed, a
        # first-attempt single bag of 258 rounds, nowhere near the fill's wall
        # clock), so the table, and the hints and prices of a shuffled world, are
        # pinned too. Same seed and dispatch as seed-digest-default.
        "GoldenSeedDigestEntrances|seed-digest-entrances|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gRandoSettings.ShuffleInteriorsEntrances=2,gRandoSettings.ShuffleOverworldEntrances=1"
        # #982: four more profiles on the same seed and dispatch as
        # seed-digest-default, each pinning an input no row above varies.
        # Excludes and tricks, both games: every golden above generates with
        # EMPTY exclude and trick sets. The OoT keys are RandomizerCheck and
        # trick keys in the menu's own CVar form, parsed by the Generate
        # button's code (ReadGoldenProfileSets, 3drando/menu.cpp): excluded
        # 24 RC_KF_MIDOS_TOP_LEFT_CHEST, 44 RC_LW_TARGET_IN_WOODS,
        # 144 RC_KAK_10_GOLD_SKULLTULA_REWARD, 194 RC_GC_DARUNIAS_JOY,
        # 301 RC_LH_SUN; tricks NoSoA RT_GROTTOS_WITHOUT_AGONY,
        # FTR RT_FEWER_TUNIC_REQUIREMENTS, 16 RT_LW_BRIDGE, 21 RT_KAK_TOWER_GS,
        # GYPoHRng RT_GY_POH: name tags and frozen legacy numbers mixed, so both
        # forms of #1749's reader stay covered (the same five tricks as the
        # numbers 1,2,16,21,24 this row pinned before). MM's excluded checks are
        # RandoCheckId ids in gRando.ExcludedChecks form
        # (26 RC_CLOCK_TOWN_EAST_TREASURE_CHEST_GAME_GORON,
        # 77 RC_GREAT_BAY_COAST_FISHERMAN_MINIGAME, 211 RC_ROMANI_RANCH_ALIENS);
        # MM's tricks are their own gRando.Tricks.MMRT_* CVars. OoT trick numbers
        # are frozen (StaticData::trickToEnum), so an enum insertion no longer
        # moves this golden; an exclude id moved by an insertion still does: read
        # the [golden-profile] log lines, which name every OoT key, before re-pinning.
        "GoldenSeedDigestExcludesTricks|seed-digest-excludes-tricks|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_GOLDEN_EXCLUDES=24,44,144,194,301^RSBS_GOLDEN_TRICKS=NoSoA,FTR,16,21,GYPoHRng^RSBS_GOLDEN_MM_EXCLUDES=26,77,211^RSBS_DIAG_CVARS=gRando.Tricks.MMRT_LENS=1,gRando.Tricks.MMRT_SCT_NOTHING=1,gRando.Tricks.MMRT_BANK_ONE_WALLET=1"
        # OoT shopsanity with drawn prices (four items a shop, Balanced): under
        # every profile above OoT's prices are fixed (ootPriceDigest 2F60E6D1 in
        # all of them), so the stream-drawn price path of 3drando/shops.cpp is
        # pinned only here.
        "GoldenSeedDigestShopsanity|seed-digest-shopsanity|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gRandoSettings.Shopsanity=1,gRandoSettings.ShopsanityCount=4,gRandoSettings.ShopsanityPrices=2"
        # GoldenSeedDigestMMNearlyNoLogic left this table with #1367: an explicit
        # MM Logic no longer reaches a paired world, so it is a default-golden
        # variant now (below, beside GoldenSeedDigestDefaultHostScale300).
        # Combo direction FORWARD (OoT items into MM checks only): every profile
        # above resolves BOTH, so this is the one golden whose crossingsInOoT is 0.
        "GoldenSeedDigestDirectionForward|seed-digest-direction-forward|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gCombo.Rando.Direction=2"
        # #978 (epic #975): EVERY MASK OPTION ON, the one golden the mask phases
        # share. P2's five shared masks (OoTMM's sharedMaskGoron, sharedMaskZora,
        # sharedMaskBunny, sharedMaskKeaton, sharedMaskTruth) and, since P4's first
        # piece (#979), the Blast Mask in OoT and its shared pair (OoTMM's
        # blastMaskOot, sharedMaskBlast), and since its second, the Stone Mask in
        # OoT and its shared pair (stoneMaskOot, sharedMaskStone), and since P5
        # (#980), the Gerudo, Skull and Spooky Masks in MM and their shared pairs
        # (gerudoMaskMm, skullMaskMm, spookyMaskMm, sharedMaskGerudo,
        # sharedMaskSkull, sharedMaskSpooky): ten shared pairs in the bag, their
        # trimmed halves, and a comboSettingsHash no other golden has. The Blast
        # Mask Cooldown is a value, not an on/off option, and stays at Default. The
        # rest of P4 (#979, Kamaro's Mask) appends its mask options to this line and
        # re-pins this file, rather than adding a golden. Same seed and dispatch as
        # seed-digest-default.
        "GoldenSeedDigestAllMasks|seed-digest-all-masks|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gCombo.Rando.SharedMaskGoron=1,gCombo.Rando.SharedMaskZora=1,gCombo.Rando.SharedMaskBunny=1,gCombo.Rando.SharedMaskKeaton=1,gCombo.Rando.SharedMaskTruth=1,gCombo.Rando.BlastMaskOoT=1,gCombo.Rando.SharedMaskBlast=1,gCombo.Rando.StoneMaskOoT=1,gCombo.Rando.SharedMaskStone=1,gCombo.Rando.GerudoMaskMM=1,gCombo.Rando.SkullMaskMM=1,gCombo.Rando.SpookyMaskMM=1,gCombo.Rando.SharedMaskGerudo=1,gCombo.Rando.SharedMaskSkull=1,gCombo.Rando.SharedMaskSpooky=1"
        # #1367 R5: [Both Games] Logic defaults to All Locations, so every golden
        # above is an All Locations world. The other two rungs get one golden each
        # on the same seed and dispatch: Beatable Only (the default before R5; the
        # same algorithm without the pre-flight and the every-location exit term)
        # and No Logic (no round at all: every REQUIRED row drawn from every empty
        # host, OoT generated No Logic with All Locations Reachable off).
        "GoldenSeedDigestBeatableOnly|seed-digest-beatable-only|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gCombo.Rando.Logic=2"
        "GoldenSeedDigestNoLogic|seed-digest-no-logic|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gCombo.Rando.Logic=1"
        # #1502: MM's CONFINED placements, the one golden whose single bag hands the
        # fill host-group masks: Small Keys, Boss Keys and Stray Fairies at Own
        # Dungeon (1) and Shuffle Songs at Song Locations (1). Shuffle Songs follows
        # OoT since #1542 S1; every default-songs golden arms the shared song pool
        # (#1542 S3); mm-confined differs only in keys, boss keys and stray fairies;
        # its RO_SHUFFLE_SONGS=1 is a dead key, kept so this row's profile string
        # does not change. #1548 made keys, boss keys and chest fairies Own Dungeon
        # by default and split the freestanding and Clock Town fairies into their
        # own row (default Vanilla), so this row also sets that row to Own Dungeon:
        # it stays "every dungeon item Own Dungeon", as before the split, and not a
        # copy of seed-digest-default.
        # Same seed and dispatch as seed-digest-default.
        "GoldenSeedDigestMMConfined|seed-digest-mm-confined|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gRando.Options.RO_PLACEMENT_SMALL_KEYS=1,gRando.Options.RO_PLACEMENT_BOSS_KEYS=1,gRando.Options.RO_PLACEMENT_STRAY_FAIRIES=1,gRando.Options.RO_PLACEMENT_STRAY_FAIRIES_OTHER=1,gRando.Options.RO_SHUFFLE_SONGS=1"
        # The clean save break's backports (#1406, #1410, #1407, #1363): every golden
        # above generates with all of their options OFF, so none pins a world with
        # their checks in it. This one turns on every one a paired world can use:
        # MM Shuffle Wonder Items (#1406), Shuffle Hive Drops (#1410), Shuffle Grass
        # Drops (on main, which #1410 extends with the extra grass rows), MM Shuffle
        # Butterflies and OoT Shuffle Butterfly Fairies (#1407). OoT Shuffle Chest
        # Minigame (#1515) and OoT Shuffle Silver Rupees (#1512) are pinned by their
        # own row below (GoldenSeedDigestOoTConfined, #1530) so this file stays
        # unmoved. Same seed and dispatch as seed-digest-default. Until the orchestrator first generates
        # tests/golden/seed-digest-new-options.txt (regen-golden-digests), this row
        # FAILS by design: CheckGoldenDigest.cmake refuses a missing golden with
        # "A missing golden is a FAILURE, not a free pass" and prints the digest
        # the run produced.
        "GoldenSeedDigestNewOptions|seed-digest-new-options|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gRando.Options.RO_SHUFFLE_WONDER_ITEMS=1,gRando.Options.RO_SHUFFLE_HIVE_DROPS=1,gRando.Options.RO_SHUFFLE_GRASS_DROPS=1,gRando.Options.RO_SHUFFLE_BUTTERFLIES=1,gRandoSettings.ShuffleButterflyFairies=1"
        # #1530: OoT's home-confined item shuffles in a paired world — Shuffle Chest
        # Minigame (#1364 / PR #1515) and Shuffle Silver Rupees (#1363 / PR #1512)
        # both ON, exercising OoT's local hostGroups + PoolRowConfineMasks in the
        # single bag. Same seed and dispatch as seed-digest-default; expects
        # tests/golden/seed-digest-oot-confined.txt (generated by Claude's gate).
        "GoldenSeedDigestOoTConfined|seed-digest-oot-confined|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gRandoSettings.ShuffleChestMinigame=1,gRandoSettings.ShuffleSilver=1"
        # #1600 step 7 (Flip W): every world-pickup shuffle a paired world can use,
        # both games, and nothing else, so this golden isolates the flip. OoT: pots,
        # grass, crates and boulders All (3), trees, bushes, rocks, hives, icicles,
        # red ice, the five fairy shuffles (fountain, stone, bean, fairy spots and
        # butterfly; RSBS_OOT_BUTTERFLY_FAIRIES_PAIRED_PIN is 0, so a paired world
        # generates butterfly fairies as set) and cows on, wonder items, freestanding
        # items and tokens All (3), Gerudo Fortress keys Anywhere (3), Fishsanity
        # Overworld (3). MM: every drop and
        # world-pickup shuffle on, and the other stray fairies Anywhere (0) so the
        # freestanding fairy rows are hosts. Same seed and dispatch as
        # seed-digest-default. The seventh field makes the row refuse, before it
        # compares or re-pins, a world with no crossing on a world pickup in either
        # game (a shuffle key that never reached the paired world). Until the
        # orchestrator first generates tests/golden/seed-digest-world-pickups.txt
        # (regen-golden-digests), this row FAILS by design (a missing golden).
        "GoldenSeedDigestWorldPickups|seed-digest-world-pickups|rando-determinism|RSBS_SEED_DIGEST_OUT|ON|RSBS_DIAG_CVARS=gRandoSettings.ShufflePots=3,gRandoSettings.ShuffleGrass=3,gRandoSettings.ShuffleCrates=3,gRandoSettings.ShuffleTrees=1,gRandoSettings.ShuffleBushes=1,gRandoSettings.ShuffleRocks=1,gRandoSettings.ShuffleBoulders=3,gRandoSettings.ShuffleBeehives=1,gRandoSettings.ShuffleIcicles=1,gRandoSettings.ShuffleRedIce=1,gRandoSettings.ShuffleWonderItems=3,gRandoSettings.ShuffleFreestanding=3,gRandoSettings.ShuffleFountainFairies=1,gRandoSettings.ShuffleStoneFairies=1,gRandoSettings.ShuffleBeanFairies=1,gRandoSettings.ShuffleFairySpots=1,gRandoSettings.ShuffleButterflyFairies=1,gRandoSettings.ShuffleCows=1,gRandoSettings.ShuffleTokens=3,gRandoSettings.GerudoKeys=3,gRandoSettings.Fishsanity=3,gRando.Options.RO_SHUFFLE_POT_DROPS=1,gRando.Options.RO_SHUFFLE_GRASS_DROPS=1,gRando.Options.RO_SHUFFLE_CRATE_DROPS=1,gRando.Options.RO_SHUFFLE_BARREL_DROPS=1,gRando.Options.RO_SHUFFLE_SNOWBALL_DROPS=1,gRando.Options.RO_SHUFFLE_TREE_DROPS=1,gRando.Options.RO_SHUFFLE_HIVE_DROPS=1,gRando.Options.RO_SHUFFLE_BUTTERFLIES=1,gRando.Options.RO_SHUFFLE_WONDER_ITEMS=1,gRando.Options.RO_SHUFFLE_FREESTANDING_ITEMS=1,gRando.Options.RO_SHUFFLE_COWS=1,gRando.Options.RO_SHUFFLE_GOLD_SKULLTULAS=1,gRando.Options.RO_SHUFFLE_OWL_STATUES=1,gRando.Options.RO_SHUFFLE_FROGS=1,gRando.Options.RO_PLACEMENT_STRAY_FAIRIES_OTHER=0|crossingsOnWorldPickupsInOoT,crossingsOnWorldPickupsInMM"
    )
    set(REDSHIP_GOLDEN_DIR "${CMAKE_SOURCE_DIR}/tests/golden")

    foreach(_golden_spec IN LISTS REDSHIP_GOLDEN_DIGESTS)
        string(REPLACE "|" ";" _golden_fields "${_golden_spec}")
        list(GET _golden_fields 0 _golden_row)
        list(GET _golden_fields 1 _golden_name)
        list(GET _golden_fields 2 _golden_dispatch)
        list(GET _golden_fields 3 _golden_env_var)
        list(GET _golden_fields 4 _golden_archive_free_only)
        list(GET _golden_fields 5 _golden_extra_env)
        # #1600 step 7: the optional seventh field (REQUIRE_POSITIVE).
        set(_golden_require_positive "")
        list(LENGTH _golden_fields _golden_field_count)
        if(_golden_field_count GREATER 6)
            list(GET _golden_fields 6 _golden_require_positive)
        endif()
        set(_golden_env "SDL_AUDIODRIVER=dummy" "RSBS_DISABLE_OTR_INIT=1")
        if(_golden_extra_env)
            # #982: several assignments, separated by '^'.
            string(REPLACE "^" ";" _golden_extra_env "${_golden_extra_env}")
            list(APPEND _golden_env ${_golden_extra_env})
        endif()
        redship_add_test(NAME ${_golden_row}
            COMMAND ${CMAKE_COMMAND}
                    -DREDSHIP_EXE=$<TARGET_FILE:redship>
                    -DWORK_DIR=${CMAKE_BINARY_DIR}
                    -DDISPATCH=${_golden_dispatch}
                    -DDIGEST_ENV=${_golden_env_var}
                    -DGOLDEN_DIR=${REDSHIP_GOLDEN_DIR}
                    -DGOLDEN_NAME=${_golden_name}
                    -DARCHIVE_FREE_ONLY=${_golden_archive_free_only}
                    -DREQUIRE_POSITIVE=${_golden_require_positive}
                    -P ${CMAKE_CURRENT_LIST_DIR}/CheckGoldenDigest.cmake
            LABEL rando
            TIMEOUT 300
            ENVIRONMENT ${_golden_env}
            OUTPUTS "crossos=golden-${_golden_name}-actual.txt"
                    "compare=?golden-${_golden_name}-actual-rom-mounted.txt")
        # NO SKIP PROPERTY, DELIBERATELY. These two rows carried
        # `SKIP_REGULAR_EXPRESSION "RSBS_GOLDEN_SKIP:"` for the fallback where the
        # archive-free sandbox could not be built, which meant the local merge gate
        # was one silent step — a sandbox that fails to build for any reason — from
        # the zero-coverage state this machinery exists to end, with prose asking a
        # human to read the skip reason as the only thing in the way. A sandbox that
        # cannot be built is a broken harness, not a false world move, so
        # CheckGoldenDigest FATAL_ERRORs there instead and names both ways out. Every
        # golden row is now green or red on every gate; a SKIPPED golden row means
        # somebody re-added a skip path.
    endforeach()
    # #950: the default golden again with the host scale pinned at 300%, the
    # slowest host the overlay's estimate models. Since the budget counts fill
    # rounds no host input reaches the world, so the digest must equal
    # seed-digest-default exactly. Deliberately OUTSIDE REDSHIP_GOLDEN_DIGESTS:
    # the regen loop re-pins every table row, and a variant that re-pinned the
    # default golden from a pinned-scale run could hide the very leak it checks.
    redship_add_test(NAME GoldenSeedDigestDefaultHostScale300
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -DDISPATCH=rando-determinism
                -DDIGEST_ENV=RSBS_SEED_DIGEST_OUT
                -DGOLDEN_DIR=${REDSHIP_GOLDEN_DIR}
                -DGOLDEN_NAME=seed-digest-default
                -DRUN_TAG=seed-digest-default-host-scale-300
                -DARCHIVE_FREE_ONLY=ON
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckGoldenDigest.cmake
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_GENBUDGET_HOST_SCALE=300"
        OUTPUTS "crossos=golden-seed-digest-default-host-scale-300-actual.txt"
                "compare=?golden-seed-digest-default-host-scale-300-actual-rom-mounted.txt")
    # #1367: MM's own Logic row set to Nearly No Logic. Until #1367 the paired
    # profile honoured that choice and this row pinned its own world
    # (seed-digest-mm-nearly-no-logic, #982; the file is retired, #1367 R5). A
    # paired world's MM Logic now derives from [Both Games] Logic (Glitchless
    # under the default All Locations), so the key must not reach the world: the
    # digest must equal seed-digest-default exactly. Outside REDSHIP_GOLDEN_DIGESTS for the reason
    # the host-scale variant is: a regen from this run would re-pin the default
    # golden from a profile whose whole claim is that it changes nothing.
    redship_add_test(NAME GoldenSeedDigestMMNearlyNoLogic
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -DDISPATCH=rando-determinism
                -DDIGEST_ENV=RSBS_SEED_DIGEST_OUT
                -DGOLDEN_DIR=${REDSHIP_GOLDEN_DIR}
                -DGOLDEN_NAME=seed-digest-default
                -DRUN_TAG=seed-digest-mm-nearly-no-logic
                -DARCHIVE_FREE_ONLY=ON
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckGoldenDigest.cmake
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_DIAG_CVARS=gRando.Options.RO_LOGIC=2"
        OUTPUTS "crossos=golden-seed-digest-mm-nearly-no-logic-actual.txt"
                "compare=?golden-seed-digest-mm-nearly-no-logic-actual-rom-mounted.txt")
    # #982: THE PLAYER'S PATH against the default golden. Every golden is written
    # by the headless harness (RSBS_DISABLE_OTR_INIT=1, the synchronous generation,
    # MM's OnSaveInit driven directly); this row generates the same seed the way a
    # player does -- the full OTR bring-up, GenerateRandomizer(seed) on the Generate
    # button's worker thread, then the real OoT_RunPairedCreationEvent -- writes the
    # same fields with the same writers, and requires seed-digest-default. So NO
    # RSBS_DISABLE_OTR_INIT here (the dispatch refuses it), and it needs soh.o2r,
    # which the archive-free sandbox carries. Outside REDSHIP_GOLDEN_DIGESTS for
    # the host-scale row's reason: the re-pin loop must never pin the default
    # golden from this path, because a difference here is a finding about the two
    # paths, not a world to record.
    redship_add_test(NAME GoldenSeedDigestPlayerPath
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -DDISPATCH=rando-player-path-digest
                -DDIGEST_ENV=RSBS_SEED_DIGEST_OUT
                -DGOLDEN_DIR=${REDSHIP_GOLDEN_DIR}
                -DGOLDEN_NAME=seed-digest-default
                -DRUN_TAG=seed-digest-default-player-path
                -DARCHIVE_FREE_ONLY=ON
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckGoldenDigest.cmake
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy"
        OUTPUTS "crossos=golden-seed-digest-default-player-path-actual.txt"
                "compare=?golden-seed-digest-default-player-path-actual-rom-mounted.txt")
    # #1044: THE PACKAGE'S PATH against the default golden. Process 1
    # (PRE_DISPATCH seed-package-golden-write) is the player's Generate -- the full
    # OTR bring-up, the worker thread, then the file select's tick, which completes
    # the paired world and writes the seed package; process 2 never generates: it
    # loads that package off disk, creates file 0 from it and writes the golden's
    # fields, every world line recomputed from the created file. Requires
    # seed-digest-default, and the created file's digest must equal the package's
    # own. Outside REDSHIP_GOLDEN_DIGESTS for the player-path row's reason.
    redship_add_test(NAME GoldenSeedDigestPackagePath
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -DPRE_DISPATCH=seed-package-golden-write
                -DPACKAGE_ENV=RSBS_SEED_PACKAGE_PATH
                -DDISPATCH=seed-package-golden-create
                -DDIGEST_ENV=RSBS_SEED_DIGEST_OUT
                -DGOLDEN_DIR=${REDSHIP_GOLDEN_DIR}
                -DGOLDEN_NAME=seed-digest-default
                -DRUN_TAG=seed-digest-default-package-path
                -DARCHIVE_FREE_ONLY=ON
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckGoldenDigest.cmake
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy"
        OUTPUTS "crossos=golden-seed-digest-default-package-path-actual.txt"
                "compare=?golden-seed-digest-default-package-path-actual-rom-mounted.txt")
    # #1044: a package written by one process and loaded by another holds the same
    # world. Process 1 generates, completes the paired world and reports it from
    # the LIVE state before the package exists; process 2 never generates, loads
    # the package and reports the STAGED world with the same writer (identity and
    # records, OoT's placement and content, the crossings, the give caps, MM's half
    # byte for byte with its world and content, and the spoiler's bytes), then both
    # report what nothing applies (SeedPackageTestBridgeSingleExe.cpp): every
    # identity.json term, every entry's name, digest.txt's and both spoilers'
    # bytes, the world-only combo record and the crossing block; the driver
    # requires the two reports equal. RED with any term or entry the writer drops.
    redship_add_test(NAME SeedPackageRoundTrip
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckSeedPackageRoundTrip.cmake
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1"
        OUTPUTS "package=seed-package-roundtrip.rsbs-seed.zip"
                "package=seed-package-roundtrip-load.txt"
                "compare=seed-package-roundtrip-write.txt"
                "compare=seed-package-roundtrip-load.txt")
    # #1044: the CVars at file-select time cannot move the world. Generate (its
    # completion writes and stages the package), then an MM option, a Cross-Game
    # Rule and an OoT setting change, then a file is created: the created world
    # must be the staged one, field for field.
    redship_add_test(NAME SeedPackageCVarsCannotMoveWorld COMMAND redship --test seed-package-cvars-frozen
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1542 (review): the pair's one songs setting is the freeze's. OoT's Shuffle
    # Songs and MM's own key move after Generate and before MM's half is made:
    # Generate's completion and a file creation's (after z_sram's KEEP
    # invalidation) both make MM's half at Song Locations, one world between them,
    # and with the capture gone the completion refuses. Three OoT generations and
    # two MM halves, hence the timeout.
    redship_add_test(NAME SongPoolCreationAgrees COMMAND redship --test song-pool-creation-agrees
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1542 S3: the shared song pool's capacity refusal (OoTMM placeSemiShuffled's
    # "Not enough locations for songs/dungeon rewards") through Generate's
    # completion: MM's six OoT warp songs make 28 songs for the 23 song checks of
    # both games, and the Song of Soaring (OoT) with the Crossing Direction OFF 13
    # home-only OoT songs for 12; both refused before any attempt with the identity
    # and the capture retracted, and 23 for 23 creates. #1169 XW12 adds the exposed
    # rules per Crossing Direction: Soaring (OoT) + Minuet (MM) and two MM songs
    # under Direction Off make 24 for 23 (both games named: the whole pool is
    # checked first), the same two with an OoT starting song refuse on MM's own 11
    # song checks, and one MM song under Off creates. Seven paired generations,
    # every rule set by its key on the production mask (the MM ones offered since
    # XW13), so the
    # TIMEOUT is raised from 900 for the four added legs.
    # (No leg excludes an OoT song check: SoH keeps song checks out of its exclude
    # list under Song Locations, so that state cannot be set up.)
    # #1169 XW14 adds three shared-song legs (a shared song frees one check: 24
    # refused, 23 created, and leg (b)'s Direction Off world created once its Song
    # of Soaring is shared), ten paired generations, so the TIMEOUT is scaled from
    # 1800 by 10/7; the real cost is only known by running.
    # #1587 stage D adds leg (j), Majora's Mask's own Sun's Song and Saria's Song (24 for
    # 23, refused): eleven paired generations, the TIMEOUT scaled from 2600 by 11/10.
    redship_add_test(NAME SongPoolOverCapacity COMMAND redship --test song-pool-over-capacity
        LABEL rando
        TIMEOUT 2860
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1231: a DEBUG SEED with pinned placements (the #1070 Woodfall repro: the
    # Sonata and the Deku Mask in Mido's House) generates, proves the GOAL and
    # packages, with both items in the crossing store on their Mido's House chests.
    # Shuffle Songs is Anywhere here (#1542): a pinned row must be a placement the
    # fill itself could make, and under the shipped Song Locations the shared song
    # pool confines the Sonata to the song checks of both games, so the fill refuses
    # it on a chest (ComboLogicPlaceForced: "forced row 0 may not be placed").
    redship_add_test(NAME DebugSeedForcedPlacements COMMAND redship --test debug-seed-forced-placements
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_DIAG_CVARS=gRandoSettings.ShuffleSongs=3;RSBS_FORCE_PLACEMENTS=oot:KF Mido Top Left Chest=mm:Sonata of Awakening,oot:KF Mido Top Right Chest=mm:Deku Mask")
    # #1286: THE HEAVIEST PROFILE PLAYED SO FAR, AS A MEASUREMENT ROW. The
    # operator's paired seed 16-98-53-79-52 of 2026-10-27 (input seed 5759360843,
    # comboSettingsHash 97CADCA9 at 347ba755): every OoT shuffle they played on
    # (pots, grass, trees, freestanding, tokens, scrubs, merchants, shopsanity 7
    # with random prices, fishsanity, cows, crawl, grab, climb, swim, speak,
    # ocarina buttons, open chest, beehives, crates, dungeon rewards and keys
    # anywhere, key rings, plentiful), every MM one (pots, grass, barrels, crates,
    # snowballs, trees, freestanding, cows, swim, ocarina buttons, shops, Tingle,
    # boss souls and remains, clock shuffle, plentiful) and 16 Shared rules. It
    # took 36 s on the operator's screen against the overlay's 32 s estimate and
    # read as a near miss, while its fill ran 464 rounds in one batch (37% of the
    # 1250-round budget of the time, 18.6% of today's 2500). Replayed here exactly
    # as Generate makes it (RSBS_FORCE_PLACEMENTS=none: no pinned row, the
    # production completion, hint creation included), the row prints the
    # measurement lines and asserts the budget clears it WITH ROOM: the rounds the
    # whole ladder charged are at most half the per-attempt round budget. A rounds
    # figure, not a clock, so the verdict is the same on every machine (#950). The
    # profile is the operator's session's 125 CVars, verbatim. It is anchored by
    # size: at 347ba755 this profile handed the fill 1464 OoT + 2333 MM pool rows
    # where the default profile hands about 193 + 283, so the row also requires at
    # least 1000 + 1500 (RSBS_DEBUG_SEED_MIN_POOL_ROWS). A renamed or ignored
    # CVar that lightens the world fails the row instead of letting it measure a
    # lighter one. #1437 appends a 126th, RO_CLOCK_SHUFFLE_PROGRESSIVE=0: the
    # session left Time Progression unset with clock shuffle on, which resolved to
    # Random then and resolves to Ascending (the new default) now, so the replay
    # names Random to stay the operator's world.
    string(CONCAT RSBS_HEAVY_PROFILE_CVARS
        "gRandoSettings.40GSHint=1,gRandoSettings.50GSHint=1,gRandoSettings.BigPoeTargetCount=1,"
        "gRandoSettings.BlueFireArrows=1,gRandoSettings.BombchuBag=1,gRandoSettings.BossKeyHint=1,"
        "gRandoSettings.BossKeysanity=5,gRandoSettings.ChickensHint=1,gRandoSettings.ClosedForest=2,"
        "gRandoSettings.CuccosToReturn=1,gRandoSettings.DampeHint=1,gRandoSettings.DoorOfTime=2,"
        "gRandoSettings.EnableBombchuDrops=1,gRandoSettings.Fishsanity=3,gRandoSettings.FortressCarpenters=1,"
        "gRandoSettings.FrogsHint=1,gRandoSettings.FullWallets=1,gRandoSettings.GanonTrial=0,"
        "gRandoSettings.GerudoKeys=3,gRandoSettings.GregHint=1,gRandoSettings.HBAHint=1,"
        "gRandoSettings.IncludeTycoonWallet=1,gRandoSettings.ItemPool=0,gRandoSettings.KakarikoGate=1,"
        "gRandoSettings.Keysanity=5,gRandoSettings.LacsRewardCount=8,gRandoSettings.LinksPocket=2,"
        "gRandoSettings.MalonHint=1,gRandoSettings.ManualSeedEntry=0,gRandoSettings.MerchantText=1,"
        "gRandoSettings.MidoHint=1,gRandoSettings.RainbowBridge=7,gRandoSettings.RocsFeather=0,"
        "gRandoSettings.SariaHint=1,gRandoSettings.ScrubText=0,gRandoSettings.ScrubsFixedPrice=2,"
        "gRandoSettings.ScrubsPrices=3,gRandoSettings.SheikLAHint=1,gRandoSettings.Shopsanity=1,"
        "gRandoSettings.ShopsanityCount=7,gRandoSettings.ShopsanityPrices=2,gRandoSettings.ShuffleAdultTrade=1,"
        "gRandoSettings.ShuffleBeehives=1,gRandoSettings.ShuffleBossEntrances=0,gRandoSettings.ShuffleBossSouls=2,"
        "gRandoSettings.ShuffleClimb=1,gRandoSettings.ShuffleCows=1,gRandoSettings.ShuffleCrates=3,"
        "gRandoSettings.ShuffleCrawl=1,gRandoSettings.ShuffleDekuNutBag=1,gRandoSettings.ShuffleDekuStickBag=1,"
        "gRandoSettings.ShuffleDungeonReward=4,gRandoSettings.ShuffleDungeonsEntrances=0,"
        "gRandoSettings.ShuffleFishingPole=1,gRandoSettings.ShuffleFreestanding=3,"
        "gRandoSettings.ShuffleFrogSongRupees=1,gRandoSettings.ShuffleGanonBossKey=9,"
        "gRandoSettings.ShuffleGerudoToken=1,gRandoSettings.ShuffleGrab=1,gRandoSettings.ShuffleGrass=3,"
        "gRandoSettings.ShuffleKeyRings=2,gRandoSettings.ShuffleKeyRingsRandomCount=4,"
        "gRandoSettings.ShuffleKokiriSword=1,gRandoSettings.ShuffleMasterSword=1,gRandoSettings.ShuffleMerchants=3,"
        "gRandoSettings.ShuffleOcarinaButtons=1,gRandoSettings.ShuffleOcarinas=1,gRandoSettings.ShuffleOpenChest=1,"
        "gRandoSettings.ShuffleOverworldSpawns=0,gRandoSettings.ShufflePots=3,gRandoSettings.ShuffleScrubs=2,"
        "gRandoSettings.ShuffleSongs=3,gRandoSettings.ShuffleSpeak=1,gRandoSettings.ShuffleStoneFairies=1,"
        "gRandoSettings.ShuffleSwim=1,gRandoSettings.ShuffleTokens=3,gRandoSettings.ShuffleTrees=1,"
        "gRandoSettings.SkipChildZelda=1,gRandoSettings.SkipEponaRace=1,gRandoSettings.SkipPlantingBeans=1,"
        "gRandoSettings.SkipScarecrowsSong=1,gRandoSettings.SlingBowBeehives=1,gRandoSettings.StartingAge=0,"
        "gRandoSettings.StartingMapsCompasses=0,gRandoSettings.SunlightArrows=1,"
        "gCombo.Rando.SharedArrowFire=1,gCombo.Rando.SharedArrowIce=1,gCombo.Rando.SharedArrowLight=1,"
        "gCombo.Rando.SharedBottles=1,gCombo.Rando.SharedKokiriSword=1,gCombo.Rando.SharedLens=1,"
        "gCombo.Rando.SharedMaskBunny=1,gCombo.Rando.SharedMaskGoron=1,gCombo.Rando.SharedMaskKeaton=1,"
        "gCombo.Rando.SharedMaskTruth=1,gCombo.Rando.SharedMaskZora=1,gCombo.Rando.SharedOcarinaButtons=1,"
        "gCombo.Rando.SharedShields=1,gCombo.Rando.SharedSongEpona=1,gCombo.Rando.SharedSongStorms=1,"
        "gCombo.Rando.SharedSongTime=1,"
        "gRando.Options.MoonCrash=1,gRando.Options.RO_CLOCK_SHUFFLE=1,gRando.Options.RO_CLOCK_SHUFFLE_PROGRESSIVE=0,"
        "gRando.Options.RO_HINTS_BOSS_REMAINS=1,"
        "gRando.Options.RO_HINTS_GOSSIP_STONES=1,gRando.Options.RO_HINTS_HOOKSHOT=1,"
        "gRando.Options.RO_HINTS_OATH_TO_ORDER=1,gRando.Options.RO_HINTS_SPIDER_HOUSES=1,"
        "gRando.Options.RO_PLENTIFUL_ITEMS=1,gRando.Options.RO_SHUFFLE_BARREL_DROPS=1,"
        "gRando.Options.RO_SHUFFLE_BOSS_REMAINS=1,gRando.Options.RO_SHUFFLE_BOSS_SOULS=1,"
        "gRando.Options.RO_SHUFFLE_COWS=1,gRando.Options.RO_SHUFFLE_CRATE_DROPS=1,"
        "gRando.Options.RO_SHUFFLE_ENEMY_SOULS=0,gRando.Options.RO_SHUFFLE_FREESTANDING_ITEMS=1,"
        "gRando.Options.RO_SHUFFLE_GRASS_DROPS=1,gRando.Options.RO_SHUFFLE_OCARINA_BUTTONS=1,"
        "gRando.Options.RO_SHUFFLE_POT_DROPS=1,gRando.Options.RO_SHUFFLE_SHOPS=1,"
        "gRando.Options.RO_SHUFFLE_SNOWBALL_DROPS=1,gRando.Options.RO_SHUFFLE_SWIM=1,"
        "gRando.Options.RO_SHUFFLE_TINGLE_SHOPS=1,gRando.Options.RO_SHUFFLE_TREE_DROPS=1,"
        "gRando.Options.RO_STARTING_MAPS_AND_COMPASSES=1")
    redship_add_test(NAME CreationHeavyProfileBudget COMMAND redship --test debug-seed-forced-placements
        LABEL rando
        TIMEOUT 480
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_FORCE_PLACEMENTS=none;RSBS_DEBUG_SEED=5759360843;RSBS_DEBUG_SEED_ROUND_CEILING_PERCENT=50;RSBS_DEBUG_SEED_MIN_POOL_ROWS=1000,1500;RSBS_DIAG_CVARS=${RSBS_HEAVY_PROFILE_CVARS}")
    # Majora's Mask's butterflies, pots and shops shuffled, nothing else: no vanilla
    # Deku Stick is left in MM's logic, so the 25 butterflies are reached only through
    # the Deku Babas (CAN_GET_DEKU_STICK, games/mm/2s2h/Rando/Logic/Logic.h). Without
    # them All Locations refuses this world. The pool floor proves the three took.
    redship_add_test(NAME MMButterflySticksWorld COMMAND redship --test debug-seed-forced-placements
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_FORCE_PLACEMENTS=none;RSBS_DEBUG_SEED=RSBSBUTTERFLYSTICKS;RSBS_DEBUG_SEED_MIN_POOL_ROWS=180,800;RSBS_DIAG_CVARS=gRando.Options.RO_SHUFFLE_BUTTERFLIES=1,gRando.Options.RO_SHUFFLE_POT_DROPS=1,gRando.Options.RO_SHUFFLE_SHOPS=1")
    # The same world with the pair's Deku Stick Bag shuffled as well: the bag's own
    # sticks do not count (#2004), so a butterfly waits for the bag and for a weapon
    # that cuts a Deku Baba. The hardest stick rule there is; it must still be created.
    redship_add_test(NAME MMButterflySticksBagWorld COMMAND redship --test debug-seed-forced-placements
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_FORCE_PLACEMENTS=none;RSBS_DEBUG_SEED=RSBSBUTTERFLYSTICKS;RSBS_DEBUG_SEED_MIN_POOL_ROWS=180,800;RSBS_DIAG_CVARS=gRandoSettings.ShuffleDekuStickBag=1,gRando.Options.RO_SHUFFLE_BUTTERFLIES=1,gRando.Options.RO_SHUFFLE_POT_DROPS=1,gRando.Options.RO_SHUFFLE_SHOPS=1")
    # The rows above generate the default seed with the default settings and
    # read Randomizer/<icons>.json in the build tree (the round trip twice, around
    # its package write): one at a time under ctest -j, so none reads another's
    # spoiler mid-rewrite. CreationHeavyProfileBudget writes its own spoiler into
    # the same folder, so it waits its turn with them. Since #1692 every rando row
    # works in its own home (rsbs-rows/<row>), so each has its own Randomizer/ and
    # the lock is redundant; it is kept for the first -j trial and goes in a
    # follow-up once a serial run and a parallel run are seen to agree (it
    # serialises nine rows, some of them the heaviest).
    set_tests_properties(GoldenSeedDigestPlayerPath GoldenSeedDigestPackagePath SeedPackageRoundTrip
        SeedPackageCVarsCannotMoveWorld DebugSeedForcedPlacements CreationHeavyProfileBudget MMButterflySticksWorld
        MMButterflySticksBagWorld
        PROPERTIES RESOURCE_LOCK rsbs_default_seed_spoiler)

    # Ocarina of Time's Shuffle Open Chest and nothing else: with Closed Forest On every
    # check a child can reach first is a chest, so the world cannot start. Refused with its
    # reason after one batch attempt; it used to grind through the whole round budget
    # (about 160 s) and end in "try a new seed".
    redship_add_test(NAME CreationNoStartRefused COMMAND redship --test debug-seed-forced-placements
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_FORCE_PLACEMENTS=none;RSBS_DEBUG_SEED=RSBSNOSTART;RSBS_DEBUG_SEED_EXPECT_REFUSAL=no-start-host;RSBS_DIAG_CVARS=gRandoSettings.ShuffleOpenChest=1")
    set_tests_properties(CreationNoStartRefused PROPERTIES RESOURCE_LOCK rsbs_default_seed_spoiler)

    # #661 end to end: the OoTEntrancePin row above proves the pair is not a POOL
    # candidate; this one proves a REAL fill with entrance shuffle on never writes
    # an override that names it. The settings are the strongest configuration that
    # would otherwise swallow the pair (Interior = All, overworld entrances on,
    # mixed pools over interiors + overworld, decoupled), set by the dispatch
    # itself rather than via RSBS_DIAG_CVARS so the profile travels with the lock.
    # It also asserts the table is NOT near-empty, so "no row names the crossing"
    # cannot be true of a generation where the settings failed to take.
    #
    # In the rando tier for the same correctness reason as ForeignPlacementOoT:
    # the assertion reads a fill result, and with no fill there are no override
    # rows at all and the lock would pass vacuously. Timeout is generous because
    # decoupled + mixed pools makes entrance shuffle retry more than stock.
    redship_add_test(NAME RandoEntrancePin COMMAND redship --test rando-entrance-pin
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1736 (SoH 31c0d8554, upstream PR 7275): four real OoT generations (shipped
    # defaults and an early win condition, four fixed seeds each) with fill.cpp's
    # paring probe armed: with every advancement item the pared playthrough does
    # not list hidden, each seed is still beatable. RSBS_PARING_SEEDS replaces the
    # seeds for a sweep. Tier `rando` because it reads fills; eight generations, so a
    # longer timeout than the row above. games/oot/soh/oot_upstream_generation_1736_test.cpp.
    redship_add_test(NAME OoTPlaythroughParing COMMAND redship --test oot-playthrough-paring
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #800 pass 1, MM side: a real paired creation (OoT generation + MM's creation
    # half, as the determinism rows run them) with OoT shopsanity and MM Shuffle
    # Shops set by the dispatch itself, pinned to a seed on which at least one OoT
    # item crosses into an MM shop slot. Tier `rando` because it reads a fill.
    redship_add_test(NAME RandoShopCrossingsMM COMMAND redship --test rando-shop-crossings-mm
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1"
        OUTPUTS "crossos=rsbs_shop_crossings_digest.txt")
    # ab678038a (upstream PR 7441, #1917): shops, scrubs and every other check
    # test a one-off item's own slot for "already have", so a foreign value there
    # (a bottle) no longer refuses it; and #1949: the pickup toast names every item
    # in every language. `rando`: it reads the generated context (one headless
    # generation, no placement asserted). games/oot/soh/oot_one_off_obtainability_test.cpp.
    redship_add_test(NAME RandoOneOffObtainability COMMAND redship --test rando-one-off-obtainability
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #951: the static hints' text against one pinned digest, so Windows/MSVC and
    # Linux/GCC must build them in the same order. A real paired creation at the
    # default hint clarity, with every on/off static hint set on by the dispatch and
    # an area-widening fixture (every location given two more hint areas between
    # OoT's general pass and the hints), because a static hint draws from the fill's
    # stream only when the location it names spans several areas and no generated
    # profile makes that happen. It also requires at least two of them to draw,
    # without which the order could not show. Tier `rando` because it reads a fill.
    redship_add_test(NAME RandoStaticHintOrder COMMAND redship --test rando-static-hint-order
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1"
        OUTPUTS "crossos=rsbs_static_hint_order_digest.txt")

    # #578 part 2: every trick binding this pass authored, as a table of edges
    # each probed with the frozen trick bit off and then on. Tier `rando` for the
    # same reason as MMTrickGbtGate above, stated again because it is the reason
    # somebody would get wrong: these are std::functions inside
    # Rando::Logic::Regions, populated by ShipInit registrars reached only through
    # InitOTRForMMFirstBoot, whose OTRGlobals ctor constructs a Fast3dWindow. The
    # row evaluates the REAL lambdas — a re-statement of each condition would pass
    # with every binding deleted.
    #
    # Timeout 300, not 180: after the per-edge pairs it generates one glitchless
    # world and runs a full reachability crawl once per bound key to assert
    # monotonicity (a binding may only ever widen reach).
    redship_add_test(NAME MMTrickBindings COMMAND redship --test mm-trick-bindings
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # #582: the on-screen creation-progress surface. Default `redship` tier — it
    # installs a COUNTING painter rather than a renderer, so the whole row runs
    # with no window, no ImGui and no archives. The painting half (SohGui's
    # RunGuiOnly pump) genuinely needs a GPU and is verified by playtest; what
    # this row protects is everything that goes wrong silently: a bar that
    # rewinds across the attempt ladder, a channel leg displacing the other, and
    # a terminal edge that never reaches the presenter.
    redship_add_test(NAME GenProgressOverlay COMMAND redship --test gen-progress-overlay)
    # The operator's 2026-10-28 ruling: the creation's per-attempt budget is sized
    # to a 60 s floor (2500 fill rounds per attempt, 5000 per creation; the
    # overlay estimate's ceiling keeps 3x the floor). Pure; default tier.
    redship_add_test(NAME GenBudgetFloor COMMAND redship --test gen-budget-floor)

    # #670: MM mounted NO mod archives in single-exe — its whole mod-mount
    # sequence is in the excluded games/mm/2s2h/BenPort.cpp, so
    # Combo_GetModArchiveCount(GAME_MM) was structurally always 0 and #593's
    # switch-time re-apply loop was a permanent no-op for MM. This row drives
    # MM's REAL glob/mount (MountMMModArchives) against a privately staged
    # mods/ tree and the REAL Combo_EnsureGameArchivesLoaded, and asserts:
    # the shared mods/ tree is partitioned (MM takes mods/mm, OoT the
    # complement, total and disjoint over the path spellings that actually
    # occur); both registries are fed; the mod beats MM's base archive; an
    # OoT-owned path carried BY an MM mod is reclaimed by soh.o2r on the switch
    # to OoT; and the override returns on the switch back to MM.
    #
    # Same SKIP_RETURN_CODE policy as the other archive rows: it needs staged
    # soh.o2r/2ship.o2r as the base archives and as the byte sources for the
    # stand-in mods, and the netplay-relay job re-runs this label archive-less
    # on purpose (#562).
    redship_add_test(NAME MMModsMount COMMAND redship --test mm-mods-mount)
    set_tests_properties(MMModsMount PROPERTIES SKIP_RETURN_CODE 77)

    # #670, the archive-free half of that row. Combo_ModPathIsForGame is the ONE
    # predicate both globs consult, and Combo_ModArchiveExtensionIsValid is the one
    # rule for which files are archives at all; neither touches the disk. This row
    # asserts both — the partition is total and disjoint over the path spellings
    # that actually occur, and the extension set is the same on both sides of the
    # shared tree — with nothing staged, so it also runs in the netplay-relay job
    # that re-runs this label archive-less (#562), where MMModsMount SKIPs. It was
    # part of MMModsMount and therefore skipped there, which is precisely the gap.
    # No SKIP_RETURN_CODE: this row has no reason to skip, ever.
    redship_add_test(NAME MMModsPartition COMMAND redship --test mm-mods-partition)

    # The font-licensing invariant (license follow-up to #578). Three facts that
    # were prose in THIRD_PARTY_NOTICES.md and are now tree state: the ungranted
    # "All rights reserved" font named in that file's "Resolved by removal"
    # section is gone from both custom-asset trees and from every source and
    # build file under games/, src/, rsbs/ and CMake/ — this comment deliberately
    # does not name it, because the row below scans CMake/*.cmake too and would
    # fail on this line; the SIL OFL 1.1 text sits beside both font sets with
    # each shipped font's own name-table copyright line; and 2Ship2Harkinian's
    # CC0-1.0 grant is visible at games/mm/LICENSE. Plus the runtime consequence
    # of removing a SELECTABLE font: SOH::ResolveOverlayFontName maps a stale
    # CVAR_GAME_OVERLAY_FONT (gSettings.OverlayFont in this build) back to a
    # loaded name before Ship::GameOverlay::SetCurrentFont's mFonts[name] can
    # insert a null-valued dead row. Default `redship` tier: a source/asset scan
    # plus one pure function, no window, no archive, no ROM.
    redship_add_test(NAME FontLicense COMMAND redship --test font-license)

    # The combo-logic coordinator (ADR 0010 increment 3, #645). All three rows are
    # the default `redship` tier: they drive the coordinator over two SYNTHETIC
    # STUB ENGINES the test authors, so they need no ROM, no display and no
    # generated world. That is the whole reason the engine surface is a registered
    # vtable instead of fixed extern "C" symbols (src/common/combo_logic.h).
    redship_add_test(NAME ComboLogicEngineSurface COMMAND redship --test combo-logic-engine-surface)
    redship_add_test(NAME ComboLogicFixpoint COMMAND redship --test combo-logic-fixpoint)
    redship_add_test(NAME ComboLogicFill COMMAND redship --test combo-logic-fill)
    # The increment-3 review follow-up (#701): the host-enumeration cap, the
    # failed-bracket ownership rule, and RunFill's table reset. Same fixture, same
    # `redship` tier — but it drives a SYNTHETIC host pool of a few thousand ids,
    # because the quantity under test is the size of a game's check pool and six
    # authored hosts cannot express it.
    redship_add_test(NAME ComboLogicContractEdges COMMAND redship --test combo-logic-contract-edges)
    # The round's FORBIDDEN-HOST input (ABI 6, epic #575 H4): the input a hint
    # analysis (OoTMM's required set and foolish zig-zag) runs its rounds through.
    # Same stub fixture, same `redship` tier: a forbidden host's own-origin item is
    # never harvested, its cross-origin item never exchanged, and an empty set
    # changes no round.
    redship_add_test(NAME ComboLogicForbiddenHost COMMAND redship --test combo-logic-forbidden-host)
    # THE SHARED PAIR (ABI 7, #976): one bag row both engines credit. Same stub
    # fixture, same `redship` tier: seeded in both engines, placed as the host's
    # own half, the far half through the crossing gate, and composed from both
    # games' rows into one.
    redship_add_test(NAME ComboLogicSharedPair COMMAND redship --test combo-logic-shared-pair)
    # THE FIXED SHARED CREDIT (#1169 XW15): a shared item fixed on its own game's
    # check (a shared warp song under Shuffle Songs Off) credits the other engine
    # once per round when reached, through the gate, never from a forbidden host.
    # Same stub fixture, same `redship` tier; it generates nothing.
    redship_add_test(NAME ComboLogicFixedCredit COMMAND redship --test combo-logic-fixed-credit)
    # THE STARTED SHARED FAMILY (#1552): a shared family OoT starts with credits
    # MM's engine once per round at seeding, behind OoT's crossing gate; an
    # OoT-origin credit is refused. Same stub fixture, same `redship` tier; it
    # generates nothing.
    redship_add_test(NAME ComboLogicStartCredit COMMAND redship --test combo-logic-start-credit)
    # THE HOST GROUPS (ABI 9, #1502): a confined row (MM's Own Dungeon and Song
    # Locations) lands only on its own game's hosts in its group, is drawn first,
    # drops alone as surplus, and a group with more rows than hosts is refused
    # before any attempt. Same stub fixture, same `redship` tier.
    redship_add_test(NAME ComboLogicHostGroups COMMAND redship --test combo-logic-host-groups)
    # THE COMBO-WIDE GROUPS (ABI 11, #1542): a row confined to a combo-wide group
    # (the shared song pool's song checks) lands only on that group's hosts of
    # either game, crosses only where the host accepts foreign items and the row is
    # not home-only, an exclusive group keeps every unconfined row off those hosts,
    # capacity is Hall's condition over both games' hosts, a wide shared pair is
    # legal, and an engine that cannot answer the group is refused. Same stub
    # fixture, same `redship` tier; generates nothing.
    redship_add_test(NAME ComboLogicSongPool COMMAND redship --test combo-logic-song-pool)
    # THE TRAVEL FACTS (ABI 10, #1169 XW9): an MM warp-song fact reaches OoT only
    # with OoT's crossing open, OoT's Soaring fact reaches MM only with both
    # crossings open, a chain of facts converges, a vanished fact is non-monotone,
    # own-direction bits are dropped, and engines that report nothing change no
    # round or fill. Same stub fixture, same `redship` tier.
    redship_add_test(NAME ComboLogicTravelFacts COMMAND redship --test combo-logic-travel-facts)

    # The OoT ENGINE behind that coordinator (#645, lane K2a). `rando` tier, and
    # for a correctness reason rather than a convenience one: every fact this row
    # asserts is a function of a FILL RESULT and of the region graph. The reached
    # set comes from ReachabilitySearch over areaTable, the host lists read
    # GetPlacedRandomizerGet(), and goalReached looks for the check holding
    # RG_TRIFORCE — so in a ROM-free process with no generation every count is zero
    # and "the closure did not shrink" passes as 0 == 0. The row therefore runs a
    # REAL headless generation first and asserts STRICT inequalities wherever a
    # constant would otherwise satisfy it.
    #
    # Timeout 300 like the other real-generation rows: one generation, then about a
    # dozen full reachability closures over the OoT graph (each query expands to a
    # fixpoint, and the monotonicity leg runs two more over a deliberately
    # collapsed world).
    redship_add_test(NAME OoTLogicExport COMMAND redship --test oot-logic-export
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # MM's REAL engine behind that surface (#645 increment 3, lane K2b):
    # games/mm/2s2h/Rando/ComboLogicEngineSingleExe.cpp driven through
    # Combo_Logic_GetEngine(GAME_MM) — which makes the first leg a
    # registrar-elision lock too, since MM publishes the vtable from a file-scope
    # static in a TU nothing else references (#516/#678).
    #
    # Tier `rando`, not `redship`, and the reason is the same one MMTrickGbtGate
    # and MMTrickBindings give: every answer comes from a std::function inside the
    # ShipInit-populated Rando::Logic::Regions, and the row additionally runs
    # CrawlReachableRegions and the REAL Rando::GiveItem path a dozen times. Audit
    # §6.3 lists "can MM's crawl run without a display" as undetermined, so this
    # row is not the place to find out; MMMajoraGoal shows a display-free MM graph
    # row is possible, and moving this one down a tier is a follow-up with a
    # measurement attached, not a tidy-up.
    #
    # Timeout above the 180 its siblings use: the round is a full MM crawl plus a
    # reachable-check evaluation, and the monotonicity leg runs one round per
    # granted item (nine) plus the repeat-grant pair.
    redship_add_test(NAME MMComboLogicEngine COMMAND redship --test mm-combo-logic-engine
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # Increment 3's FIRST TWO WORK ITEMS, which are measurements rather than
    # features (#645; solver-inventory audit §6.3): what one linked round costs
    # against the #582 floor (30 s then, 60 s since 2026-10-28), and whether a single-bag assumed fill over MM's
    # forward-authored graph converges. Both are questions about
    # Combo_Logic_RunRound / Combo_Logic_RunFill driven over BOTH REAL engines, and
    # neither is answerable any other way — which is why this row exists at all.
    #
    # IT ASSERTS NO TIMING. PR #581 §2a's rule is that a wall clock never decides
    # anything here, and a row that went red when this shared build host got busy
    # would be deleted and its measurement lost with it. What it asserts is that
    # every round and fill TERMINATES inside the coordinator's watchdog, that the
    # same coordinator seed reproduces the same placement digest while a different
    # seed does not, that OoT's world placement digest comes back equal, and that
    # the whole unified save buffer comes back byte-identical TO THE STATE MM's
    # SHIPPED PROFILE LEFT IT IN — compared before the teardown's restoring memcpy,
    # not after it. The row's first four commits compared it after, i.e. against the
    # buffer it had just been copied from, which could not fail; the ordering is the
    # assertion and the file header's S4 says so at length. The numbers are printed
    # for the epic.
    #
    # Tier `rando`, for the correctness reason the two rows above give: a ROM-free
    # process has no generated OoT world and no populated Rando::Logic::Regions, so
    # the bag would be empty and every sanity assertion would pass as 0 == 0.
    #
    # TIMEOUT 1800, which is high on purpose and is not a symptom of a slow test.
    # The row runs one real OoT generation, then five assumed FILLS, and a fill
    # runs one reachability round PER BAG ITEM (audit §4.3) where each round is a
    # full OoT ReachabilitySearch plus a full MM CrawlReachableRegions plus a
    # whole-SaveContext memcpy. The default bag is deliberately a stride SAMPLE of
    # the real union bag so that the row fits a CI budget at all; the four
    # RSBS_COMBO_MEASURE_* variables open it up to the whole bag for the local run
    # whose numbers the epic quotes. If this row ever needs to be cheap, shrink the
    # sample through those variables — do not shrink the timeout.
    redship_add_test(NAME ComboLogicMeasure COMMAND redship --test combo-logic-measure
        LABEL rando
        TIMEOUT 1800
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # The give probe (#645, lane K3) is a DIAGNOSTIC and gets no row on purpose: its
    # intended outcome on a bad id is an access violation, so a green/red verdict
    # would be a verdict on whether MM's item table currently contains one — not a
    # property worth pinning, and not one a shared build host should abort over.
    #
    # It exists as its own dispatch rather than as an env mode of the row above
    # because as an env mode it was a hole in that row: `RSBS_COMBO_MEASURE_PROBE`
    # made combo-logic-measure return TEST_PASS before the generation and before
    # every assertion but S1, and CTest does not scrub the inherited environment, so
    # a developer shell or a CI image that exported it got a green row that measured
    # nothing. Two dispatch names cannot collide that way.
    # The armed-capability golden's dispatch has no plain --test row on purpose:
    # the GoldenSeedDigestArmedCaps row in REDSHIP_GOLDEN_DIGESTS drives it
    # through CheckGoldenDigest.cmake, and that row is a cmake -P wrapper, which
    # the manifest records as a meta row rather than as this dispatch's owner.
    redship_test_exempt(rando-armed-caps-digest
        "Driven by the GoldenSeedDigestArmedCaps golden row (cmake -P CheckGoldenDigest.cmake), which the manifest \
records as a meta row. A plain --test row would only regenerate the same world without comparing it (#681).")
    # The player-path golden's dispatch, for the same reason (#982).
    redship_test_exempt(rando-player-path-digest
        "Driven by the GoldenSeedDigestPlayerPath golden row (cmake -P CheckGoldenDigest.cmake), which the manifest \
records as a meta row. A plain --test row would only regenerate the same world without comparing it (#982).")
    # The seed package's two-process drivers (#1044), for the same reason: each
    # dispatch needs the package path its driver sets, and only the driver compares.
    redship_test_exempt(seed-package-write
        "Process 1 of the SeedPackageRoundTrip row (cmake -P CheckSeedPackageRoundTrip.cmake), which sets the package \
and report paths and compares the two processes' reports (#1044).")
    redship_test_exempt(seed-package-load
        "Process 2 of the SeedPackageRoundTrip row (cmake -P CheckSeedPackageRoundTrip.cmake), which sets the package \
and report paths and compares the two processes' reports (#1044).")
    redship_test_exempt(seed-package-golden-write
        "The PRE_DISPATCH of the GoldenSeedDigestPackagePath golden row (cmake -P CheckGoldenDigest.cmake), which \
writes the package the row's digest process loads (#1044).")
    redship_test_exempt(seed-package-golden-create
        "Driven by the GoldenSeedDigestPackagePath golden row (cmake -P CheckGoldenDigest.cmake), which the manifest \
records as a meta row (#1044).")

    redship_test_exempt(combo-logic-give-probe
        "Diagnostic, not a lock: walks MM's giveable vanilla ids through Rando::GiveItem headlessly so an id whose \
give dereferences a NULL MM_gPlayState/gRegEditor names itself on stderr. Its intended outcome on a bad id is a \
process abort, which is how the RI_TINGLE_MAP_* set and the gRegEditor stand-in were derived (#645). Run by hand: \
redship --test combo-logic-give-probe, RSBS_COMBO_PROBE_FROM=<n> to resume past a known fault.")

    # The single-owner item classification table (ADR 0010 answer O8; #645 lane K5).
    # Default `redship` tier: it needs no generation, because what it locks is a
    # property of the two item TABLES — OoT's itemTable, which a bridge brings up
    # display- and ROM-free, and MM's static Rando::StaticData::Items — and of the
    # two registered sources that classify them. Anti-vacuity is asserted in the row
    # (at least 200 fill items per game and every class present in each).
    redship_add_test(NAME SharedItemClass COMMAND redship --test shared-item-class)
    # The multiplicity ruling (2026-09-26; combo_logic.h ABI 3, #645). The bag
    # model over stub engines is ROM-free and display-free, so it is `redship`
    # tier: the coordinator's one-call-per-copy shape, and the surplus / filler /
    # exact-fit shapes of the bag, with the drop rule's determinism.
    redship_add_test(NAME ComboLogicBagModel COMMAND redship --test combo-logic-bag-model)
    # R6: OoTMM's critical-renewables rule under All Locations. ROM-free and
    # display-free: both games' registered sources answer OoTMM's list with this
    # port's exclusions by real id, the predicates and the remainders' plan, and
    # the coordinator over the stub engines (the first copy lands on its own
    # game's renewing host; Beatable Only and a renewed world are unchanged).
    redship_add_test(NAME CriticalRenewablesRule COMMAND redship --test critical-renewables-rule)
    # #1482: a bought shuffled OoT shop shelf sells OoTMM's renewables again.
    # ROM-free and display-free: the restock list by real id, a real shelf check's
    # answer on a transient context (also hosting an MM item), and the vanilla
    # shelves' nothing-to-add refusals on the live save.
    redship_add_test(NAME OoTShelfRestock COMMAND redship --test oot-shelf-restock)
    # R6, the same rule in two REAL All Locations creations of one seed, MM's
    # shops, cows and Tingle shuffled (the rule acts) and vanilla (it has nothing
    # to do). The golden rows' harness, label and environment.
    redship_add_test(NAME CriticalRenewablesWorld COMMAND redship --test critical-renewables-world
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # The same ruling over BOTH REAL engines: OoT's progressive top-tier and
    # counter clamps (and the wraps they prevent, observed with the clamp off),
    # order independence with its red half, and MM's counter maxima and per-host
    # harvest. One OoT generation and a handful of rounds, so the real-generation
    # rows' 300 s.
    redship_add_test(NAME ComboLogicMultiplicity COMMAND redship --test combo-logic-multiplicity
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #705: loose (unpacked) asset mods for both games. Nothing mounted a directory
    # as an archive, although libultraship's FolderArchive does exactly that for an
    # extension-less AddArchive path; each game now mounts `<mods>/loose` (OoT) or
    # `<mods>/mm/loose` (MM) after its packed mods through one shared helper.
    # LooseModsDiscovery pins which folders count, over a staged directory tree, with
    # nothing else staged — it never skips. LooseModsMount drives both ports' real
    # mod paths and the real switch-time re-apply over a staged tree with a loose
    # file under each partition and asserts, by the bytes a load returns, that each
    # overrides its game's base archive and packed mod, is registered only to its own
    # game, and is shadowed on arrival in the other game on every path that game's
    # base archives ship (a path they do not ship stays resolvable, as for a packed
    # mod). It SKIPs (77) when soh.o2r/2ship.o2r is unstaged, the #670 policy.
    redship_add_test(NAME LooseModsDiscovery COMMAND redship --test loose-mods-discovery)
    redship_add_test(NAME LooseModsMount COMMAND redship --test loose-mods-mount)
    set_tests_properties(LooseModsMount PROPERTIES SKIP_RETURN_CODE 77)
    # ADR 0010 answer O6's CI GROW-CHECK (#645, #500): the third of O6's three
    # mechanisms (the review rule and the static probe,
    # .github/scripts/check-monotonicity-negations.py, are the other two). Over
    # both REAL engines, from the shipped profile's starting state: the bag
    # granted one copy at a time in four orders, tricks off and every trick on,
    # asserting the reached check and region sets never shrink; order
    # independence; tricks only add; coordinator prefixes never lose a host; and
    # a planted negated edge observed red on both engines. `rando` tier for the
    # same reason as its siblings: without a generated world every set is empty.
    redship_add_test(NAME ComboLogicMonotonicity COMMAND redship --test combo-logic-monotonicity
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # ADR 0010 answer O10: ONE shared triforce piece count across both worlds.
    # ComboTriforceHunt is display-free and ROM-free: the frozen record's rule and
    # its refusal, the MONOTONIC discipline pin (a lower harvest after a full
    # apply keeps the count), collect k in OoT and m in MM through both games'
    # REAL shims and read k+m in both, the win decision both give arms call, and
    # the coordinator's triforce-hunt predicate over stub engines.
    # RandoTriforceHuntWin drives both games' REAL piece-give arms (OoT's needs a
    # generated context, MM's dispatches GameInteractor hooks), so it is `rando`.
    redship_add_test(NAME ComboTriforceHunt COMMAND redship --test combo-triforce-hunt)
    redship_add_test(NAME RandoTriforceHuntWin COMMAND redship --test rando-triforce-hunt-win
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #997: under the combo hunt OoT's own "Ganon's Boss Key" hunt is generated as
    # "Win", so RC_TRIFORCE_COMPLETED never holds the boss key the game grants only
    # as the paired game ends. `rando`: it needs a paired creation.
    redship_add_test(NAME RandoComboHuntOwnMode COMMAND redship --test rando-combo-hunt-own-mode
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1389: the [Both Games] Triforce Hunt rows (OoTMM's triforcePieces and
    # triforceGoal). ComboTriforceRows is ROM-free with the CVar store: the keys
    # and their clamp, the hunt frozen from them, the load restore of the file's
    # counts and MM's hunt rows set by them. PairedTriforceBag is `rando`: a real
    # paired triforce-hunt generation through the single bag.
    redship_add_test(NAME ComboTriforceRows COMMAND redship --test combo-triforce-rows)
    redship_add_test(NAME PairedTriforceBag COMMAND redship --test paired-triforce-bag
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #973: the Happy Mask Shop door is the crossing, so its room never loads. A
    # paired world generates Mask Quest as "Shuffle" and the Mask Shop Hint off
    # (under both authored modes a player can arrive with), all eight OoT masks are
    # in the world, and over the registered OoT engine each Deku Theater check is
    # reached only once its own mask is assumed. `rando`: it needs a generation.
    redship_add_test(NAME RandoMaskQuestPaired COMMAND redship --test rando-mask-quest-paired
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #994 (audit R4): the native check trackers' reachability, which nothing else
    # drives. TrackerAvailabilityArrival runs OoT's real Available Checks
    # recalculation on a paired creation save, across a real arrival redeem and the
    # deferred flag (#990), with #973's Mask Shop assertion; MMTrackerInLogicArrival
    # runs MM's ComputeChecksInLogic across a hookshot tier applied by the real
    # MM_ApplySharedResources; TrackerFillSuperset compares each tracker with the
    # fill's sphere-zero round on one paired creation. `rando`: a generation, or
    # MM's real region graph (the MMComboLogicEngine reason).
    redship_add_test(NAME TrackerAvailabilityArrival COMMAND redship --test tracker-availability-arrival
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME MMTrackerInLogicArrival COMMAND redship --test mm-tracker-in-logic-arrival
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1498: an MM enemy drop answered per instance. MMEnemyDropInstances: with a
    # Kokiri Sword, Mini Baba is in logic, MM's native tracker lists its Beneath the
    # Well copy out of logic, and the combo pane lists it in every area MM's own
    # tracker does, each greyed from its own kill (#1127), and lists every shop and
    # house interior's checks under the scene it opens from, as MM's tracker does
    # (#1706); MMCheckInstancesPerIdUnchanged: the per-instance answer
    # leaves the per-id answer the fill reads as it was. `rando`: MM's real region
    # graph (the MMTrackerInLogicArrival reason).
    redship_add_test(NAME MMEnemyDropInstances COMMAND redship --test mm-enemy-drop-instances
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME MMCheckInstancesPerIdUnchanged COMMAND redship --test mm-check-instances-per-id
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME TrackerFillSuperset COMMAND redship --test tracker-fill-superset
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1126: the combo tracker's OoT panel lists what SoH's Check Tracker lists
    # (its total, an excluded location and an unshuffled shop slot left out), live
    # and stale, on the same paired creation. `rando`: a generation. #1420's
    # paired legs follow on that file: the tower chest is a row under Triforce
    # Hunt, the combo engine's round ignores Link's entrance, age and time, and
    # Available Checks start from them. Then #1366's: an item hint at a crossing
    # host ranks by the crossed MM item in the Hint Tracker's Journal and marks
    # the host Seen under Obscure and Ambiguous hint clarity.
    redship_add_test(NAME TrackerOoTPanelList COMMAND redship --test tracker-oot-panel-list
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1168: the location gates ported from upstream (SoH c906c71f7, 1413ceb33,
    # 0702b11b9, 63597ec63; 2S2H 9b699dee1, cc5d87143), each asked of the game's
    # real search with and without the item the gate names. `rando`: the region
    # graphs (MMTrickBindings' reason for MM; RegionTable_Init's context for OoT).
    redship_add_test(NAME OoTLogicGates COMMAND redship --test oot-logic-gates
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1748: SoH 29948f27a const-reference JSON spoiler parsers (missing optional
    # sections read as empty without throwing; missing "seed" throws) and SoH
    # 18f8770ea item tracker section gating (Greg, Jabber Nuts, Fishing Pole).
    # Same TrackerReachabilityBringUp as OoTLogicGates: rando tier.
    # games/oot/soh/oot_tracker_spoiler_json_test.cpp.
    redship_add_test(NAME OoTSpoilerJsonSections COMMAND redship --test oot-spoiler-json-sections
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME OoTItemTrackerGatedSections COMMAND redship --test oot-item-tracker-gated-sections
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1931: upstream PR 7512 (LinkDefaultNameCursor registration, hook, and
    # FileChoose_ConfigModeUpdate dispatch) and upstream PR 7574 (Greg and
    # Fishing Pole Misc-window fallback in UpdateVectors()). Same
    # TrackerReachabilityBringUp as OoTItemTrackerGatedSections: rando tier.
    # games/oot/soh/oot_tracker_name_entry_1917_test.cpp.
    redship_add_test(NAME OoTTrackerNameEntry1917 COMMAND redship --test oot-tracker-name-entry-1917
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME MMLogicGates COMMAND redship --test mm-logic-gates
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1453: an MM logic edge carries only the half-days its own condition holds
    # on, in CrawlReachableRegions (paired fills, both trackers) and
    # FindReachableRegions (the solo glitchless fill): an IS_NIGHT2-only edge with
    # every slice owned and no stay carries no day slice, a day-gated row behind
    # it fails, and a time-free edge still carries the whole mask. A synthetic
    # region map swapped in for the real one; games/mm/2s2h/mm_time_edges_test.cpp.
    # Same bring-up as MMLogicGates.
    redship_add_test(NAME MMTimeEdges COMMAND redship --test mm-time-edges
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #980: Ocarina of Time's masks in MM's real logic, each leg with a control
    # that opens the same edge the native way: the Skull Mask opens the Deku
    # Palace, the Gerudo Mask gets past the purple guard, and the Spooky Mask
    # passes the Gibdos at night and not by day, each only under its frozen rule.
    # games/mm/2s2h/mm_oot_masks_test.cpp. Same bring-up as MMLogicGates.
    redship_add_test(NAME OoTMasksMMLogic COMMAND redship --test oot-masks-mm-logic
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1703: Pirates' Fortress CAN_EVADE_GERUDO (OoTMM can_evade_gerudo) across all
    # nine changed MM checks and connections plus two controls (Deku Nut on the
    # plaza-to-tower edge vs. crate 02; internal edge 3 Guard Room -> Purple Guard
    # Room). games/mm/2s2h/mm_fortress_evade_test.cpp. Same bring-up as MMLogicGates.
    redship_add_test(NAME MMFortressEvadeGerudo COMMAND redship --test mm-fortress-evade-gerudo
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1702 C3: every MM logic row that spends rupees outside CAN_AFFORD (the bank,
    # the games, the scrubs, the refills, the boat) closed without Majora's Mask's
    # own Child's Wallet and open with it, over MM's real region lambdas.
    # games/mm/2s2h/mm_child_wallet_gate_test.cpp. Same bring-up as MMLogicGates.
    redship_add_test(NAME MMChildWalletLogic COMMAND redship --test mm-child-wallet-logic
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1569: MM pool counts for RI_MASK_GERUDO/SKULL/SPOOKY under frozen rules
    # (InitOTRForMMFirstBoot + MM_Rando_InitCore + MM_ComboLogic_TestPairedPool).
    # On `--test all` skip list like OoTMasksMMLogic (CheckTestRegistration.cmake
    # rejects redship_test_not_generating on any row in the `--test all` skip list).
    redship_add_test(NAME OoTMasksMMPool COMMAND redship --test oot-masks-mm-pool
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1428 (operator ruling 2026-11-03): OoT's goal gates ship at OoTMM's defaults,
    # Rainbow Bridge Medallions (all six) and Ganon's Boss Key Start With (OoTMM's
    # "removed" in play). On one paired creation save (TrackerOoTPanelList's seed):
    # the defaults, the menu rows and exclusion list with no key stored, the
    # created world and its proof, five medallions against six in logic, the tower
    # chest in SoH's tracker, Triforce Hunt still deciding the key, and a stored
    # world's OLD gates restoring unchanged. `rando`: a paired creation.
    redship_add_test(NAME RandoGoalGateDefaults COMMAND redship --test rando-goal-gate-defaults
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # Operator ruling 2026-11-05: one paired world from each shipped preset the
    # ruling covers. The preset is applied as Settings > Presets applies it (over a
    # session holding the old pins), every value it holds is one its option offers,
    # the D wave's OoTMM defaults are read, and the world is created on the file
    # select's path with nothing left unproved under All Locations, holding the
    # defaults, the preset's own values and Beginner's excluded checks; after it the
    # same preset is refused. `rando`: a paired creation.
    # games/oot/soh/oot_preset_world_test.cpp.
    redship_add_test(NAME RandoPresetWorldStandard COMMAND redship --test rando-preset-world-standard
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME RandoPresetWorldBeginner COMMAND redship --test rando-preset-world-beginner
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # THE BAG COMPOSITION RULE over both REAL pools (#645 increment 3, lane K9;
    # #731, #733): the composed bag holds progression copies only, plentiful copies
    # are surplus, OoT's restricted passes confine their families, filler and traps
    # are counted and never admitted, and MM's heart rows are REQUIRED and
    # load-bearing for CHECK_MAX_HP(4) over MM's real engine (with a red half). Two
    # rows, one per profile, because each needs its own OoT generation: the shipped
    # defaults, and a plentiful profile (OoT plentiful + extra ice traps, MM
    # plentiful + traps) that also fills a small surplus-bearing bag over the real
    # engines. `rando` tier for the siblings' reason.
    redship_add_test(NAME ComboLogicBagComposition COMMAND redship --test combo-logic-bag-composition
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME ComboLogicBagCompositionPlentiful COMMAND redship --test combo-logic-bag-composition
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_COMBO_PROFILE=plentiful")
    # The "armed" profile (PR #738 review): plentiful plus OoT small keys, songs and
    # Ganon's boss key at ANYWHERE and every token shuffled — the only CTest-run
    # generation that reaches OoT_ComboLogic_ConfinementArmed with a bit set and
    # item_pool.cpp's tokensanity plentiful record (leg B6: the exact armed word and
    # exactly ten PLENTIFUL tokens).
    redship_add_test(NAME ComboLogicBagCompositionArmed COMMAND redship --test combo-logic-bag-composition
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_COMBO_PROFILE=armed")
    # #726: OoT's OWN fill under a plentiful pool. The pool holds more wallet,
    # bow, slingshot, bomb-bag, strength, scale and magic copies than tiers, and
    # upstream's `SetUpgrade(x, CurrentUpgrade + 1)` walked the native fill's
    # simulated save past the top (the wallet's two-bit field wrapped to 0 on the
    # tycoon profile). One native generation on plentiful + tycoon, then the
    # native full-world harvest: no tier past its top, the wallet at the top.
    # The profile is set inside the row so it travels with the lock.
    redship_add_test(NAME OoTPlentifulProgressive COMMAND redship --test oot-plentiful-progressive
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # ADR 0010 O7 (#645): the cross-game placement store. Where the single bag's
    # crossings persist (the .redsave v3 Tier-4 block), how the give path reads
    # them, how the one spoiler prints and reloads them, and how the coordinator's
    # tables are rebuilt from them. ROM-free and display-free: the default tier.
    redship_add_test(NAME CrossingStoreRoundtrip COMMAND redship --test crossing-store-roundtrip)
    redship_add_test(NAME CrossingStoreCapacity COMMAND redship --test crossing-store-capacity)
    redship_add_test(NAME CrossingStoreRedsave COMMAND redship --test crossing-store-redsave)
    redship_add_test(NAME CrossingStoreSpoiler COMMAND redship --test crossing-store-spoiler)
    # The UI snapshot harness (docs/ui-style-guide.md, section 12). UiSnapshotImage is
    # its display-free pixel half and runs in the default tier. UiSnapshot renders
    # SoH's own menu pages and every page this project added into
    # <build>/ui-snapshots/ and asserts STRUCTURE only -- never pixels against a
    # stored image, never generation. It has its OWN label, `ui`, not `rando`, so
    # CI runs it in a dedicated step with an explicit 24-bit xvfb screen and the
    # golden rows' environment is untouched. It needs soh.o2r (the menu fonts);
    # without oot.o2r only the ROM-free pages draw and the rest are recorded as
    # skipped. NOT RSBS_DISABLE_OTR_INIT, unlike the rando rows: that flag also
    # skips OTRMessage_Init, and Settings > General's Language row builds its combo
    # map from the loaded message tables, so with it the reference page throws
    # (std::map::at on an empty map) -- measured. soh.o2r being required is also
    # what keeps OTRAudio_Init's synchronous audio load from hanging. The runtime
    # lint compares against a checked-in baseline that may only shrink.
    redship_add_test(NAME UiSnapshotImage COMMAND redship --test ui-snapshot-image)
    redship_add_test(NAME UiSnapshot COMMAND redship --test ui-snapshot
        LABEL ui
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy"
                    "RSBS_UI_LINT_BASELINE=${CMAKE_SOURCE_DIR}/.github/scripts/ui-runtime-lint-baseline.txt")
    # The same harness pinned to the CONTRACT profile, min-832x600
    # (docs/ui-style-guide.md section 1, the width rule). UiSnapshot takes the
    # largest profile the desktop allows (desk-1280x800 on the Linux runner's
    # 1920x1080 xvfb), and no row of ours overran there even before the rule, so
    # R9 binds only where the profile is pinned. Our Combo pages are ROM-free, so
    # R9 measures them in CI too. Its own output directory, inside the one CI uploads.
    redship_add_test(NAME UiSnapshotMin COMMAND redship --test ui-snapshot
        LABEL ui
        TIMEOUT 180
        ENVIRONMENT "SDL_AUDIODRIVER=dummy"
                    "RSBS_UI_SNAPSHOT_PROFILE=min-832x600"
                    "RSBS_UI_SNAPSHOT_OUT=${CMAKE_BINARY_DIR}/ui-snapshots/min-832x600"
                    "RSBS_UI_LINT_BASELINE=${CMAKE_SOURCE_DIR}/.github/scripts/ui-runtime-lint-baseline.txt")
    # ADR 0010 increment 3 (lane K11): THE SINGLE-BAG FILL AT THE CREATION EVENT,
    # over both real engines: a paired OoT generation stops at its general pass,
    # MM's creation-time half places the union bag over both games (GOAL proven,
    # crossings both ways on hosts whose give path can deliver them, no trap
    # crossing, MM's fixed contents granted — #737), D5's pair-level locks paired
    # with removal in BOTH directions, the direction gate (OFF crosses nothing and
    # still proves), and OoT's remainder. rando tier: it needs a real generation.
    redship_add_test(NAME ComboSingleBag COMMAND redship --test combo-single-bag
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1065: the Shared Lens of Truth's ONE bag row over a real paired generation:
    # the composer pairs the two games' lenses, the coordinator places one copy
    # both solvers credit, MM's world holds no second lens, and the GOAL is proven.
    redship_add_test(NAME SharedLensBag COMMAND redship --test shared-lens-bag
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1066: each shared song's ONE bag row over a real paired generation (OoT's
    # songs shuffled anywhere, so both halves are bag rows): one copy per song,
    # both solvers credit it, MM's world holds no second copy, the GOAL proven.
    # #1552: a second paired generation in which OoT starts with the shared
    # Epona's Song: MM's engine is credited from the start and no copy is placed,
    # so the shared-pair host record holds one STARTED row (#1860). A third (#1860,
    # #1653) adds MM's Plentiful Items: the one kept spare is placed and the
    # record names it, with no STARTED row. Three paired generations, about 15 s.
    redship_add_test(NAME SharedSongsBag COMMAND redship --test shared-songs-bag
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1085: ONE copy of each shared song (Epona's, Storms, Time) in the paired
    # world whatever OoT's Shuffle Songs says, one real paired generation per value.
    redship_add_test(NAME SharedSongsOneCopyOff COMMAND redship --test shared-songs-one-copy-off
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedSongsOneCopySongLocations COMMAND redship --test shared-songs-one-copy-song-locations
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedSongsOneCopyDungeonRewards COMMAND redship --test shared-songs-one-copy-dungeon-rewards
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedSongsOneCopyAnywhere COMMAND redship --test shared-songs-one-copy-anywhere
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1502: the same with MM's Shuffle Songs key at Vanilla. #1542: MM's row follows
    # OoT's Shuffle Songs (Anywhere here), so the row now proves MM's key is ignored
    # for a paired world; under OoT Off (the -off row) MM is Vanilla and its copy
    # must leave its vanilla check to the bag's one shared row.
    redship_add_test(NAME SharedSongsOneCopyMMVanilla COMMAND redship --test shared-songs-one-copy-mm-vanilla
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1169 XW10: ONE copy of each shared warp song (all fourteen warp-song rules on
    # through their keys, offered since XW14), one real paired generation per Shuffle Songs
    # value; Off and Anywhere with Link's Pocket at Advancement. #1169 XW15: under
    # Off each shared warp song stays on its own check, and the -off row adds three
    # exit rounds (baseline, each default check forbidden). Edges: two paired
    # generations (Dungeon Rewards 12 for 12, a started shared Minuet with one more
    # exit round) and four more only to OoT's seam (the Off arm twice, and XW15's
    # leg (2b): a shared warp song alone arms nothing), hence the longer timeout.
    redship_add_test(NAME SharedWarpSongsOneCopyOff COMMAND redship --test shared-warp-songs-one-copy-off
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedWarpSongsOneCopySongLocations
        COMMAND redship --test shared-warp-songs-one-copy-song-locations
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedWarpSongsOneCopyDungeonRewards
        COMMAND redship --test shared-warp-songs-one-copy-dungeon-rewards
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedWarpSongsOneCopyAnywhere COMMAND redship --test shared-warp-songs-one-copy-anywhere
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1587 stage A: ONE copy of the Shared Sun's Song and the Shared Saria's Song (both
    # rules on through their keys; offered in production since #1587 stage C, no reveal),
    # one real paired generation per
    # Shuffle Songs value but Off (stage B's): one bag pair row each, no orphan half, MM's
    # own two rows resolved on, the goal proven. The -anywhere row runs a second
    # generation under Item Pool Plentiful, pinning #1653's OoTMM parity: two pair rows
    # per song (OoTMM's one extra shared copy). End-to-end only: MMSharedSongPoolSkip is
    # the pool skip's gate.
    # #1587 stage B: the -off row, one paired generation under Shuffle Songs Off: each song
    # on OoT's default check, no MM copy, no bag row, one fixed credit OoT -> MM each,
    # delivered in an exit round and withheld with Royal Family's Tomb forbidden.
    redship_add_test(NAME SharedSunSariaOneCopyOff COMMAND redship --test shared-sun-saria-one-copy-off
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedSunSariaOneCopySongLocations
        COMMAND redship --test shared-sun-saria-one-copy-song-locations
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedSunSariaOneCopyDungeonRewards
        COMMAND redship --test shared-sun-saria-one-copy-dungeon-rewards
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedSunSariaOneCopyAnywhere COMMAND redship --test shared-sun-saria-one-copy-anywhere
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1587 stage D: Majora's Mask's own, unshared Sun's Song and Saria's Song (both
    # Shared rules off, MM's own rows on). -off: one paired generation under Shuffle Songs
    # Off, each MM copy pooled once with no group and placed once, no fixed credit, OoT's
    # songs at home. -song-locations: two paired generations (MM Balanced, then MM
    # Plentiful), MM's Sun's Song one pool row with the song group on a song check of
    # either game. The capacity refusal is SongPoolOverCapacity's leg (j).
    redship_add_test(NAME UnsharedMMSongOff COMMAND redship --test unshared-mm-song-off
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME UnsharedMMSongSongLocations COMMAND redship --test unshared-mm-song-song-locations
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1702 C3: one paired generation with Majora's Mask's own Shuffle Child's Wallet
    # on: the goal proven, the own-child-wallets marker frozen, MM's half born gated,
    # and MM's one Child's Wallet on no MM check that costs rupees.
    redship_add_test(NAME MMChildWalletWorld COMMAND redship --test mm-child-wallet-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1702 C5: one paired generation under the Shared Child's Wallet rule (both games'
    # own options off): OoT's Shuffle Child's Wallet generated on with the start zeroed
    # (its CVar kept), the rule frozen with 0x20 and no split marker, the possession slot
    # armed, MM's own option frozen on and its half born gated, the goal proven, and MM's
    # own Child's Wallet never placed. MMChildWalletWorld's cost and timeout.
    redship_add_test(NAME SharedChildWalletWorld COMMAND redship --test shared-child-wallet-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1900: two paired generations (one seed, OoT's Full Wallets off then on) with
    # Majora's Mask's Shuffle Child's Wallet and Start With Child's Wallet on: the goal
    # proven, the start frozen into MM's half, MM born holding its Child's Wallet with
    # no rupees and no pending fill, no own-child-wallets marker, and the wallet placed
    # nowhere. Two generations, so twice MMChildWalletWorld's cost under the same timeout.
    redship_add_test(NAME MMStartChildWalletWorld COMMAND redship --test mm-start-child-wallet-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1702 C4: one paired generation with Majora's Mask's own Tycoon's Wallet on
    # (OoT's own Tycoon off, so the compose guard keeps the wallet family whole):
    # the goal proven, the option frozen into MM's half, and all three of MM's
    # Progressive Wallets placed.
    redship_add_test(NAME MMTycoonWalletWorld COMMAND redship --test mm-tycoon-wallet-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1702 C8: two paired generations with Shared Bombchu on. (a) OoT's Bombchu Bag
    # Progressive, the Balanced pool: the goal proven, 0x80 frozen without the Single
    # marker, every OoT copy credited to MM through the RI_BOMBCHU_BAG stand-in and none
    # confined, the pair holding OoT's 3 copies, MM born with no Bombchus. (b) a started
    # Single bag, the Minimal pool: no copy, the start credit, the Single marker, the goal
    # proven, and MM's first arrival holding the bag with capacity 50. Two generations,
    # so twice SharedChildWalletWorld's cost under the same timeout.
    redship_add_test(NAME SharedBombchuBagWorld COMMAND redship --test shared-bombchu-bag-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1932: one paired generation with OoT's Tycoon's Wallet and a starting Giant's
    # Wallet (MM's Tycoon off): the tops 3 / 2 keep the wallet family whole, so
    # OoT's one copy and MM's two are placed and none is credited (the old guard
    # trimmed them to 2 and credited both). MMTycoonWalletWorld's cost and timeout.
    redship_add_test(NAME OoTTycoonStartWalletWorld COMMAND redship --test oot-tycoon-start-wallet-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1938: one paired generation under the Shared Child's Wallet rule with both
    # Tycoon's Wallets and both Plentiful pools: 4 / 4 copies trimmed to 4, the
    # spares to 4, all 8 credited. The same cost and timeout.
    redship_add_test(NAME SharedWalletTycoonPlentifulWorld COMMAND redship --test shared-wallet-tycoon-plentiful-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SharedWarpSongsEdges COMMAND redship --test shared-warp-songs-edges
        LABEL rando
        TIMEOUT 1200
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1502: the confined golden's profile created for real: every MM key, boss key
    # and dungeon fairy in its own dungeon, every song-location song on an MM song
    # check, none crossing into OoT. The golden pins the digest; this row checks
    # the rule.
    redship_add_test(NAME MMPlacementConfinedWorld COMMAND redship --test mm-placement-confined-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1548: shipped defaults (keys, boss keys, chest fairies Own Dungeon;
    # freestanding/CT fairies Vanilla; songs Song Locations) and explicit
    # all-Anywhere override generated end-to-end.
    redship_add_test(NAME MMPlacementDefaultWorld COMMAND redship --test mm-placement-default-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME MMPlacementAnywhereWorld COMMAND redship --test mm-placement-anywhere-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #968: each shared arrow's ONE bag row over a real paired generation: one
    # copy per arrow, both solvers credit it (OoT's logic and MM's Snowhead, Great
    # Bay and Stone Tower logic), MM's world holds no second copy, the GOAL proven.
    redship_add_test(NAME SharedArrowsBag COMMAND redship --test shared-arrows-bag
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #978: each shared mask's ONE bag row over a real paired generation: one copy
    # per mask, both solvers credit it, MM's world holds no second copy, the GOAL
    # proven, and OoT's logic answers HasItem for each mask from its ownership.
    # Then the two forced-host legs (Combo_Logic_TestSetForcedPlacements): the only
    # Goron Mask on an OoT check still proves MM's goal through Snowhead, and the
    # only Zora Mask on an OoT check through Great Bay; withholding that one OoT
    # host, or the temple's boss remains, unproves it.
    redship_add_test(NAME SharedMasksBag COMMAND redship --test shared-masks-bag
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # THE SHARED-QUANTITY POOL POLICY (lane K13; #525 x #645 increment 3): every
    # capacity-like #525 family is trimmed in the bag composer to what the one shared
    # quantity can absorb (health 44 pieces + 6 containers, double defense 1, tiers to
    # the pools' own ceiling; unequal ceilings kept whole), the removed copies become
    # filler for their origin game, and the trimmed hearts end the shared bar at 320
    # with zero dead pickups through the REAL carrier. Synthetic sources and the real
    # carrier: ROM-free and display-free, so the default tier. The same trim over
    # both REAL pools is combo-logic-bag-composition B7.
    redship_add_test(NAME SharedQuantityPolicy COMMAND redship --test shared-quantity-policy)
    # #666: a cross-game departure retires MM's Play gamestate without
    # MM_Play_Destroy. The row drives MM's registered suspend and checks it
    # resets every overlay that still had clients (En_Test4's clock latch) after
    # the graph is retired, skips client-free ones, restores the statics only
    # Destroy used to restore, and drops every per-actor ObjectExtension entry.
    redship_add_test(NAME MMAbandonedSessionStatics COMMAND redship --test mm-abandoned-session-statics)
    # #1308: MM_Actor_Delete and the per-actor update/draw canary validate
    # actor->overlayEntry against &gActorOverlayTable[actor->id] before touching
    # overlayEntry->numLoaded, repairing float-corrupted pointers (0x456EE46C)
    # and logging the culprit and victim actor IDs.
    redship_add_test(NAME MMActorOverlayEntryGuard COMMAND redship --test mm-actor-overlay-entry-guard)
    # #664: an F10 from either game's game-over screen revives the departing bar
    # to that game's continue value -- or, mid fairy revive, to the spent fairy's
    # refill -- before the freeze (OoT_Combo_ReviveDeadHealthForFreeze and MM's
    # #626 twin), and the other game's arrival apply shows it rather than the
    # one-heart floor. Both directions, real drivers, ROM-free and display-free.
    redship_add_test(NAME ComboGameOverRevive COMMAND redship --test combo-gameover-revive)
    # #755 + #757: the Combo Tracker's and the Cross-Game Spoiler's crossing rows
    # read the crossing store (both directions, host check names, item names and
    # articles, found per host check from each game's save). The synthetic row is
    # ROM-free and display-free (default tier); the world row runs over the
    # ComboSingleBag pinned seed's real world and compares the panes with the one
    # spoiler's combo.crossingStore section (rando tier: it needs a generation).
    redship_add_test(NAME ComboCrossingViews COMMAND redship --test combo-crossing-views)
    redship_add_test(NAME ComboCrossingViewsWorld COMMAND redship --test combo-crossing-views-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1475 (lane H1): over the ComboSingleBag pinned seed's real paired world, the
    # Hint Tracker's MM resolver over the frozen MM half equals it over MM's live
    # save for every source, every stone's pick is main's global-stream pick and
    # its text the textbox's, every fixed hint's text is main's, neither the
    # resolver nor the read hook moves MM's stream, and reading a stone's item hint
    # marks its MM check Seen in the combined Check Tracker (rando tier: it needs a
    # generation).
    redship_add_test(NAME MmHintSourcesWorld COMMAND redship --test mm-hint-sources-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #750, the OoT leg of #666 (games/oot/soh/oot_abandoned_session_test.cpp):
    # the same departure shape on OoT, whose numLoaded is never zeroed again
    # after the ActorDB entry is created. The row drives OoT's registered
    # suspend twice and checks each abandoned session's overlays are reset once
    # after the graph is retired, client-free ones are not, no client count
    # outlives a departure, the statics only Destroy restored are restored, and
    # no per-actor ObjectExtension entry survives.
    redship_add_test(NAME OoTAbandonedSessionStatics COMMAND redship --test oot-abandoned-session-statics)

    # MM'S ENABLED MOD SET (#706): enable, disable and reorder round-trip through
    # the persisted lists, and the scan's rules, over a staged tree of empty files.
    # Needs the console variables only: ROM-free and display-free, the default
    # tier. MMModsMount proves the same set drives the real mount and the re-apply.
    redship_add_test(NAME MMModSet COMMAND redship --test mm-mod-set)
    # OoT'S ENABLED MOD SET KEYED BY PATH (#1196): two archives with one file name in
    # different folders both mount (each serves a path only it ships), are saved by
    # their path under mods/ and survive a switch's eviction and re-apply; a list
    # saved by file name before #1196 migrates to paths keeping its mods and order.
    # Drives OoT_UpdateModFilesHeadless, the init leg of UpdateModFiles over a staged
    # tree of zips the row writes itself: ROM-free and archive-free, the default tier.
    redship_add_test(NAME OoTModSet COMMAND redship --test oot-mod-set)
    # A FOREIGN ITEM'S ICON IN MM'S GET-ITEM TEXTBOX (#607, Tier 2b of #494): every
    # OoT progression item answers a well-formed icon with an MM textbox branch,
    # unknown ids and half-answers fall back, and the REAL CustomMessage load, the
    # vendored header decode and the icon draw put OoT's texture in MM's textbox at
    # its own format and size. Static tables and a heap PlayState: default tier.
    redship_add_test(NAME ForeignTextboxIcon COMMAND redship --test foreign-textbox-icon)
    # #1187: CustomMessage::Replace searched again from the start after each
    # replacement, so a replacement containing the search string (AutoFormat(ItemID)
    # on a two-page text) never returned. Plain strings under a watchdog: default
    # tier. games/oot/soh/oot_custom_message_text_test.cpp.
    redship_add_test(NAME CustomMessageReplace COMMAND redship --test custom-message-replace)
    # #1746: OoT item names with a missing translation fall back to English and
    # round-trip through itemNameToEnum, articles sit in their language's slot,
    # colour codes are well-formed, area and trial names read back. The ROM-free
    # item and hint tables, no seed: default tier.
    # games/oot/soh/oot_custom_message_text_test.cpp.
    redship_add_test(NAME OoTItemText COMMAND redship --test oot-item-text)
    # #1746: OoT trick display names, Hard Ground Jumps description, quoted trick
    # cross-reference and spoiler-log enabledTricks lookup (SoH c021a0e8a,
    # 692ef416e). Bring-up calls InitOTRForMMFirstBoot because CreateOptions reads
    # OTRGlobals::Instance (same as MasterSwordRespawn): rando tier.
    # games/oot/soh/oot_trick_text_1746_test.cpp.
    redship_add_test(NAME OoTTrickText1746 COMMAND redship --test oot-trick-text-1746
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1749: OoT tricks saved by name tag (SoH 4cae79fd8 / upstream PR 6267): the
    # stored list's reader and writer, the frozen legacy numbers, every trick's
    # round trip. Same bring-up as OoTTrickText1746 (CreateOptions registers the
    # tags): rando tier, no generation (on the --test all skip list for its
    # bring-up). games/oot/soh/oot_trick_name_tags_test.cpp.
    redship_add_test(NAME OoTTrickNameTags COMMAND redship --test oot-trick-name-tags
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1844 (slice of #1746): OoT grass and Market Guard House GS short names,
    # spoiler names, locationNameToEnum lookup, and ParseExcludedLocationsJson
    # after porting SoH 7899b6a04. Same bring-up as OoTTrickText1746: rando tier.
    # games/oot/soh/oot_grass_names_1746_test.cpp.
    redship_add_test(NAME OoTGrassNames1746 COMMAND redship --test oot-grass-names-1746
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1906 (slice of #1746): Progressive Ocarina int32_t count, Fire Arrows clear
    # cast, and debugconsole set_slot 0..2 bounds (SoH 490e13616 / upstream PR 7051).
    # Same bring-up as OoTTrickText1746: rando tier. games/oot/soh/oot_warnings_tail_1746_test.cpp.
    redship_add_test(NAME OoTWarningsTail1746 COMMAND redship --test oot-warnings-tail-1746
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1556: MM's CustomMessage::AddLineBreaks (backported with #1403): where its
    # newlines and box breaks land, the count restarting at an explicit box break,
    # and no width for an overflowing space. Plain strings and MM's static font
    # width table: default tier. games/mm/2s2h/mm_custom_message_line_breaks_test.cpp.
    redship_add_test(NAME MMCustomMessageLineBreaks COMMAND redship --test mm-custom-message-line-breaks)
    # A FOREIGN ITEM'S GET-ITEM MODEL (#577 M2): every draw row of both games'
    # get-item tables and every progression item classifies to a descriptor of
    # its own lists, a host-native answer or a named "no model"; descriptors
    # round-trip through the registry; the collision table equals the asset
    # trees' intersection; the registry includes no game header. Static tables
    # and the checkout (RSBS_SOURCE_DIR): ROM-free, default tier.
    redship_add_test(NAME ForeignModel COMMAND redship --test foreign-model)
    # MM'S COPIES OF OOT'S MASKS IN OOT (#1452 item 3, #1568): MM's registered
    # Gerudo, Skull and Spooky Mask ids draw OoT's own mask row in OoT under the
    # mount check, while other MM items answer as before. ROM-free.
    redship_add_test(NAME OoTHostMMMasksModel COMMAND redship --test oot-host-mm-masks-model)
    # WEARING THE OTHER GAME'S MASKS (#977, epic #975 P3): the worn-mask table and
    # its curated models (checked against the embedded manifest), both games' equip
    # rules on a heap Player (the worn field never reaches currentMask), the
    # fields' persistence across a crossing and a .redsave, and OoT's list-based
    # child trade cycle against the contiguous one it replaced. ROM-free.
    redship_add_test(NAME ForeignMaskTable COMMAND redship --test foreign-mask-table)
    redship_add_test(NAME ForeignMaskRules COMMAND redship --test foreign-mask-rules)
    redship_add_test(NAME ForeignMaskPersistence COMMAND redship --test foreign-mask-persistence)
    redship_add_test(NAME OoTChildTradeCycle COMMAND redship --test oot-child-trade-cycle)
    # THE BLAST MASK IN OCARINA OF TIME (#979, epic #975 P4; OoTMM blastMaskOot,
    # sharedMaskBlast, blastMaskCooldown): the three Cross-Game Rules keys (off and
    # Default by default, the shared one only with its extension, restored at
    # load) and OoTMM's cooldown table; then the custom ItemID's table bounds,
    # ownership and the child trade cycle gated by the frozen rule, the shared
    # member's give, the shared pair's one bag row, and OoT's real logic crediting
    # the mask as a child's explosive only under the rule. ROM-free.
    redship_add_test(NAME BlastMaskOoTRule COMMAND redship --test blast-mask-oot-rule)
    redship_add_test(NAME BlastMaskOoTItems COMMAND redship --test blast-mask-oot-items)
    redship_add_test(NAME BlastMaskOoTSpawn COMMAND redship --test blast-mask-oot-spawn)
    redship_add_test(NAME BlastMaskOoTShrubGuardHouse COMMAND redship --test blast-mask-oot-shrub-guardhouse)
    # THE STONE MASK IN OCARINA OF TIME (#979, epic #975 P4's second mask; OoTMM
    # stoneMaskOot, sharedMaskStone): the two Cross-Game Rules keys (off by
    # default, the shared one only with its extension, restored at load in OoTMM's
    # order) and OoTMM's list of the actors that lose sight of the wearer; then the
    # custom ItemID's table bounds, ownership and the child trade cycle (after the
    # Blast Mask) gated by the frozen rule, the shared member's give, the shared
    # pair's one bag row, OoT's real logic crediting the mask for a child only under
    # the rule, and the update seam that hides Link from a listed actor. ROM-free.
    redship_add_test(NAME StoneMaskOoTRule COMMAND redship --test stone-mask-oot-rule)
    redship_add_test(NAME StoneMaskOoTItems COMMAND redship --test stone-mask-oot-items)
    # OCARINA OF TIME'S MASKS IN MAJORA'S MASK (#980, epic #975 P5; OoTMM
    # gerudoMaskMm, skullMaskMm, spookyMaskMm and their shared variants): the six
    # Cross-Game Rules keys (off by default, each shared one only with its mask in
    # MM, restored at load in OoTMM's order); then the three MM ids appended before
    # RI_MAX_TRAP with every saved id unchanged, MM's real give and conversion
    # through the shared slot's owned bits, ownership gated by the frozen rule,
    # both games' shared members and one bag row per shared rule, the cell a slot
    # whose own mask is not owned shows, and the actor seam (OoTMM's list, the
    # Spooky Mask's night, the value put back after the update). ROM-free.
    redship_add_test(NAME OoTMasksMMRule COMMAND redship --test oot-masks-mm-rule)
    redship_add_test(NAME OoTMasksMMItems COMMAND redship --test oot-masks-mm-items)
    redship_add_test(NAME OoTMasksMMOwnedSource COMMAND redship --test oot-masks-mm-owned-source)
    # THE SECOND CROSS-GAME RULES WORD (#1169 lane XW2): a full 32-bit world field
    # carved at 925, after #1439's Way of the Hero record, for OoTMM's fourteen
    # warp-song rules. ComboItemRulesSecondWord:
    # the carve, the pinned bits (a shared song needs its extension, an unallocated
    # bit is refused), the fourteen keys hidden (Generate refuses any of them, and
    # from source asks before the freeze), the fingerprint only when set, the
    # freeze/KEEP/rollback, divergence and the frozen-record restore, and the round
    # trips through the seed package's world record and a real .redsave.
    # RulesOffGoldensUnchanged: a rules-off world's fingerprint, world hash, bag
    # seeds, divergence and package record are main's. ROM-free.
    redship_add_test(NAME ComboItemRulesSecondWord COMMAND redship --test combo-item-rules-second-word)
    redship_add_test(NAME RulesOffGoldensUnchanged COMMAND redship --test rules-off-goldens-unchanged)
    # THE SONG OF SOARING (OoT) (#1169 lane XW4; OoTMM songSoaringOot): an OoT
    # item pooled only under its hidden second-word rule, and OoTMM's "Not enough
    # locations" refusal when it makes thirteen songs for twelve spots.
    # OoTSoaringTableBounds: appended after the masks in the RG, RHT and RAND_INF
    # enums, no ItemID added, the 512 saved words, the item row and its textbox
    # icon. OoTSoaringRuleLogic: the pooled-copies rule, OoT's real logic (a child
    # with C-down, C-up and C-left, only under the rule), the flag effect, the
    # wording and the warning. OoTSoaringRulesOffUnchanged: the extension (XW12)
    # and the shared song (XW14) offered, the shared song alone refused, a
    # rules-off world pools and credits nothing, today's song pass is never
    # refused, main's ids. All three ROM-free. The last two are `rando`: real
    # paired OoT generations, every leg on the production mask.
    redship_add_test(NAME OoTSoaringTableBounds COMMAND redship --test oot-soaring-table-bounds)
    redship_add_test(NAME OoTSoaringRuleLogic COMMAND redship --test oot-soaring-rule-logic)
    redship_add_test(NAME OoTSoaringRulesOffUnchanged COMMAND redship --test oot-soaring-rules-off-unchanged)
    # PLAYING IT (#1169 lane XW6): SoaringOwlTable: the ten owls are MM's own,
    # MM_SlotMeta_Register registers the owl-flag layout, the mask is exactly MM's
    # frozen half's. OoTSoaringGates: every restriction, an unplayable MM and no
    # owls refuse with OCARINA_MODE_04, the chooser, and the branches' anchors.
    # OoTSoaringMatcher: OoT's real free-play checker behind every gate, vanilla
    # songs unchanged, Pierre's tie. All three ROM-free, generating nothing.
    # src/common/tests/test_warp_song_soaring.c.
    redship_add_test(NAME SoaringOwlTable COMMAND redship --test soaring-owl-table)
    redship_add_test(NAME OoTSoaringGates COMMAND redship --test oot-soaring-gates)
    # THE OWL MAP (#1169 lane XW8): SoaringMapPicker: the picker offers exactly
    # the active owls in MM's order with MM's stick repeat, every input's
    # outcome, the HUD restore and OCARINA_MODE_04 on every close, the route
    # with XW6's chooser as the fallback, the pause precondition without the
    # ocarina's own cutscene flag. SoaringMapTables: the quads, cursors, clouds,
    # names and resource paths are MM's own and curated for OoT. Both ROM-free,
    # generating nothing; OoTSoaringGates above also anchors the guarded kaleido
    # arms K1-K4 and the map's wiring. src/common/tests/test_warp_song_soaring_map.c.
    redship_add_test(NAME SoaringMapPicker COMMAND redship --test soaring-map-picker)
    redship_add_test(NAME SoaringMapTables COMMAND redship --test soaring-map-tables)
    redship_add_test(NAME OoTSoaringMatcher COMMAND redship --test oot-soaring-matcher)
    redship_add_test(NAME OoTSoaringPooledOnlyWhenRuleOn COMMAND redship --test oot-soaring-pooled-only-when-rule-on
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # SongLocationsOverflowRefused since #1542 S3: only Dungeon Rewards keeps the
    # 13-for-12 refusal; under Song Locations the 13 OoT songs share the 23 song
    # checks of both games (the shared song pool), so those legs finish the pair
    # (four paired fills, hence the longer timeout).
    redship_add_test(NAME SongLocationsOverflowRefused COMMAND redship --test song-locations-overflow-refused
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # THE SHARED SONG POOL (#1542 S3, rulings D1 and D5; OoTMM songLocations) over
    # real paired worlds, finished as a creation finishes them. SongPoolUnionWorld:
    # the shipped profile over two seeds, No Logic and Beatable Only; every song of
    # either game on a song check of either game, every leftover song check junk
    # from the pools, no MM song check skipped (the starting Song of Healing a
    # host), Link's Pocket no song. SongPoolAnywhereUnconfined: under Anywhere, with
    # the song-host override cleared and on, no group, mask or exclusive group of
    # the pool exists; at Song Locations the override 0 moves the world.
    redship_add_test(NAME SongPoolUnionWorld COMMAND redship --test song-pool-union-world
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SongPoolAnywhereUnconfined COMMAND redship --test song-pool-anywhere-unconfined
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # The rows #1546 owed (#1549), each generating and finishing paired worlds like
    # the two above (about 15-25 s per world on CI): SongPoolCrossesBothWays, three
    # seeds, crossings both ways and every song placed as often as its pool holds it;
    # SongPoolPocketAdvancement, one world with Link's Pocket = Advancement (dungeon
    # rewards Any Dungeon), the pocket no song; SongPoolAllLocations, two worlds,
    # the leftover song check never a pending critical renewable;
    # SongPoolCrossedHints, one world with three forced crossings and the OoT hint
    # on, the hints naming the crossed songs.
    redship_add_test(NAME SongPoolCrossesBothWays COMMAND redship --test song-pool-crosses-both-ways
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SongPoolPocketAdvancement COMMAND redship --test song-pool-pocket-advancement
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SongPoolAllLocations COMMAND redship --test song-pool-all-locations
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME SongPoolCrossedHints COMMAND redship --test song-pool-crossed-hints
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # OCARINA OF TIME'S WARP SONGS IN MAJORA'S MASK (#1169 lane XW5; OoTMM
    # songMinuetMm .. songPreludeMm, offered since XW13). MMWarpSongsItems: the
    # ownership byte carved from the tail of ComboContext's reserved[] (1003,
    # ADR 0009 claim 21), the six RI ids appended after the masks, their rows and
    # names, MM's real give and conversion, rule-gated ownership, the copies rule,
    # MM's real pool, OoTMM's button sets through MM's logic macro, and the
    # snapshot brackets. MMWarpSongsOwnershipSurvives: a starting song owned after
    # creation, an MM in-game save, a freeze, the .redsave reloads and the Song of
    # Time's real reset (XW12). Both bring up the CVar store.
    # MMWarpSongsRulesOffUnchanged: every MM extension and its shared song
    # offered (XW13, XW14), a shared song alone refused, a
    # rules-off world pools and credits nothing, and main's fingerprint, bag seeds
    # and package record with the byte at 0 or full. All three ROM-free.
    # MMWarpSongsPooledOnlyWhenRuleOn: `rando`, real paired creations, every leg
    # on the production mask.
    redship_add_test(NAME MMWarpSongsItems COMMAND redship --test mm-warp-songs-items)
    redship_add_test(NAME MMWarpSongsOwnershipSurvives COMMAND redship --test mm-warp-songs-ownership)
    redship_add_test(NAME MMWarpSongsRulesOffUnchanged COMMAND redship --test mm-warp-songs-rules-off-unchanged)
    redship_add_test(NAME MMWarpSongsPooledOnlyWhenRuleOn COMMAND redship --test mm-warp-songs-pooled-only-when-rule-on
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # PLAYING THEM (#1169 lane XW7). MMWarpSongPlay: the creation's warp-song record
    # (ADR 0009 claim 22: appended after the save watermark, a creation record),
    # the pads, OoTMM's buttons, the pure matcher, the gates in order, the texts
    # (ruling A1: shuffled with hints off is OoT's "a mysterious place"), OoT's frozen age,
    # the MM-first offer, the latches, and every vendored branch by a
    # function-scoped source anchor. MMWarpSongMatcher: MM's real free-play checker
    # and Termina wall behind every gate. MMWarpSongDeparture: the real
    # EnTest7_WarpCsWarp departs once, every refusal arms nothing. All three
    # ROM-free, generating nothing, the CVar store brought up.
    # src/common/tests/test_mm_warp_song_play.c, games/mm/2s2h/mm_warp_song_play_test.cpp.
    redship_add_test(NAME MMWarpSongPlay COMMAND redship --test mm-warp-song-play)
    redship_add_test(NAME MMWarpSongMatcher COMMAND redship --test mm-warp-song-matcher)
    redship_add_test(NAME MMWarpSongDeparture COMMAND redship --test mm-warp-song-departure)
    # #1587 stage T: playing the Sun's Song in any MM file shows OoTMM's "You played
    # the Sun's Song!" (the name in yellow) in 0x1B78's box, not MM's empty 0x1B7D:
    # the pure helpers, MM's helpers over a stand-in play state and message table
    # (every other song keeps 0x1B72 + song), and the z_message.c branch's place by
    # a function-scoped anchor. ROM-free, generating nothing, the CVar store brought
    # up. src/common/tests/test_mm_suns_song_played_text.c,
    # games/mm/2s2h/mm_suns_song_played_text_test.cpp.
    redship_add_test(NAME MMSunSongPlayedText COMMAND redship --test mm-sun-song-played-text)
    # #1587 stage S: under the frozen Shared Saria's Song rule, Saria's Song in MM
    # shows OoTMM's "You played Saria's Song!" (the name in green) in 0x1B78's box,
    # plays no fanfare and starts its tune as sub-BGM at the text's close: the pure
    # helpers, MM's helpers over a stand-in play state, message table and combo record
    # (unshared, Sun's-rule-only and solo files keep 0x1B72 + song), and the
    # z_message.c and SariasSongHint.cpp seams by region-scoped anchors. ROM-free,
    # generating nothing, the CVar store brought up.
    # src/common/tests/test_mm_sarias_song_played_text.c,
    # games/mm/2s2h/mm_sarias_song_played_text_test.cpp.
    redship_add_test(NAME MMSariaSongPlayedText COMMAND redship --test mm-saria-song-played-text)
    # #1169 XW13: the pure half IntMMWarpSongMinuet stands on (MM's test input seam
    # Combo_TestPad_Apply, the Minuet schedule, the arm proofs, the expected OoT
    # arrival), the setter's refusal outside an integration run, and the seam's
    # place in MM's PadMgr_UpdateInputs by a function-scoped anchor. ROM-free,
    # generating nothing, no bring-up. src/common/tests/test_mm_warp_drive.c.
    redship_add_test(NAME MMWarpDriveSeam COMMAND redship --test mm-warp-drive-seam)
    # THE TRAVEL FACTS IN EACH GAME'S LOGIC (#1169 lane XW9). OoTWarpTravelEdges:
    # OoT's six RR_ROOT_EXITS warp exits over the real region graph open for an MM
    # warp only for a child at day, in a round, with the song's fact and a
    # destination play always lands (a grave yes, a grotto pseudo index no); OoT's
    # Soaring fact is can_play_soaring behind RR_ROOT's child-day access. ROM-free,
    # generating nothing. MMWarpTravelEdges: MM's root owl landings over MM's real
    # region graph open for OoT's Soaring fact only for an active owl on Day 1, the
    # crawl and the reset-time guard agree, and MM's facts are can_play_tp_*.
    # `rando` (MM's rando graph, mm-logic-gates' bring-up), generating nothing.
    # src/common/tests/test_warp_travel_facts.c, games/mm/2s2h/mm_warp_travel_test.cpp.
    redship_add_test(NAME OoTWarpTravelEdges COMMAND redship --test oot-warp-travel-edges)
    redship_add_test(NAME MMWarpTravelEdges COMMAND redship --test mm-warp-travel-edges
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # THE CHECK TRACKERS' SIDE (#1169 lane XW11). WarpSongTracker: the added songs'
    # row rule and one game tag after their names (pure, plus the combo pane's row
    # text), each tracker's facts from the other game's FROZEN save through the
    # readers each item adapter's Register installs, the frozen record's
    # destination (a grotto pseudo index and an unset record credit nothing), both
    # engines' tracker arms outside a round, and function-scoped anchors on every
    # name site and both tracker entry points. ROM-free, generating nothing.
    # src/common/tests/test_warp_song_tracker.c.
    redship_add_test(NAME WarpSongTracker COMMAND redship --test warp-song-tracker)
    # ComboWarpTravelRounds: the same facts through Combo_Logic_RunRound over BOTH
    # real engines on one real paired world (created with the rules off, the frozen
    # word then set directly, never through Generate): MM's Minuet of Forest reaches
    # OoT's root exit and OoT's Soaring reaches MM's owl landings, each read by the
    # next expand, only with their rules on; the rule bits alone change no field of
    # a round. #1169 XW12: and with each crossing CLOSED over the real engines (MM's
    # by graph surgery, OoT's by holding the Market's Mask Shop exit false), the
    # gates drop exactly the facts they must, with vacuity guards on the raw facts.
    # `rando`, one paired generation (on the --test all skip list).
    redship_add_test(NAME ComboWarpTravelRounds COMMAND redship --test combo-warp-travel-rounds
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # ComboWarpSongWorld (#1169 XW12): three real paired creations with one warp-song
    # rule ON through its key (asserted offered by the production mask: the Song
    # of Soaring (OoT) since XW12, the Minuet since XW13): Minuet of Forest (MM) and
    # the Song of Soaring (OoT) under Song
    # Locations each place exactly one copy, the creation's fill reports every
    # location reached, and the created world's exit round proves the goal and
    # credits the song's travel (for Soaring, a second round with MM's own Song of
    # Soaring forbidden shows MM's crawl reading the fact at the owl landings); the
    # Minuet world freezes a PRESENT warp-song record; under Shuffle Songs Off the
    # Song of Soaring (OoT) arms OoT's songs to roam (D5); and (#1169 XW15, F4) under
    # Off the SHARED Song of Soaring stays on MM's own swamp check, no row carries
    # it, and the exit round credits it to OoT through the fixed shared credit. Not
    # asserted: where the fill needed the song (seed-specific) and the row's bag
    # disposition. `rando`, four paired generations (on the --test all skip list).
    # games/mm/2s2h/mm_warp_travel_test.cpp.
    redship_add_test(NAME ComboWarpSongWorld COMMAND redship --test combo-warp-song-world
        LABEL rando
        TIMEOUT 1200
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # OoTWarpSongRecord: the creation's warp-song record over real paired creations
    # (Shuffle Warp Songs with Warp Song Hints on and off, and unshuffled): written at
    # the end of OoT's side of the tail and nowhere before it, every destination what
    # the real Entrance_Init installs for its pad, every area what OoT's own warp
    # prompt names, and carried by a package. #1169 XW12 (D3): with a malformed
    # record forced, Minuet of Forest (MM) on makes OoT's tail fail (-3, store empty)
    # and Generate's completion refuse with the identity retracted, while the same
    # world with the rules off still creates: three more creations, so the TIMEOUT
    # is raised from 900. rando tier: it needs real generations.
    # games/mm/2s2h/mm_warp_songs_mm_test.cpp.
    redship_add_test(NAME OoTWarpSongRecord COMMAND redship --test oot-warp-song-record
        LABEL rando
        TIMEOUT 1500
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # THE PAIRED GAME'S END (#762, OoTMM parity): the frozen goal's predicate over
    # the two final-boss defeats recorded in sharedFlags, the decision for every
    # goal value in both orders (beat-both withholds the first boss's ending and
    # plays the second's), unpaired files ending as upstream, each port's redirect
    # over a replica of its site's assignments on a heap PlayState, Time Splits'
    # real completion, the fail-open answer for an unevaluable goal, and, from
    # source (RSBS_SOURCE_DIR), that every call site is wired under its guard and
    # no other completion writer exists. ROM-free and display-free: default tier.
    redship_add_test(NAME ComboGoalEnding COMMAND redship --test combo-goal-ending)
    # #710: A HAND-RUN DIGEST SAYS IT WROTE NO FILE. The digest dispatches write to
    # the file their *_DIGEST_OUT variable names and to stdout when it is unset;
    # only the CTest rows set it, so a hand-run `--test rando-determinism` left the
    # previous ctest run's seed-determinism-run1.txt on disk looking fresh. Every
    # digest dispatch now resolves its path through one resolver, which prints a
    # one-line notice (naming the variable and the rows that write a file) when it
    # is unset. This row is the display-free half: the resolver's unset / empty /
    # set answers, the notice's text, and from source (RSBS_SOURCE_DIR) that no raw
    # getenv of a *_DIGEST_OUT variable survives. HandRunDigestHonesty below drives
    # the real dispatches, which need a window.
    redship_add_test(NAME DigestOutHandRun COMMAND redship --test digest-out-hand-run)
    # #710, the real dispatches (CMake/CheckHandRunDigest.cmake): rando-determinism
    # and mm-paired-attempt run with the variable unset in a private directory
    # print the notice twice, leave a planted stale artifact byte-identical and
    # create no .txt file; set, the file appears and no notice is printed. A meta
    # row (drives no --test entry of its own); rando tier because the dispatches
    # bring up a Fast3dWindow. Three generations, so SeedDeterminism's timeout.
    redship_add_test(NAME HandRunDigestHonesty
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckHandRunDigest.cmake
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1;RSBS_DIAG_CVARS=gRandoSettings.ShuffleSongs=2")

    # #702: the per-area exclude-location option groups reach OoT's settings
    # fingerprint at their shipped sizes (nonzero, equal to each area's exclude
    # options counted independently from the static location table), and the fold
    # a real generation ran read exactly that many lines from each. The row runs
    # in the build directory, so it tests whichever init order that directory's
    # archive set produces: in a ROM-staged tree the SoH menu is set up first,
    # which is the order that used to leave all 32 groups empty (red on a binary
    # without the fix, observed). Hosted CI cannot mount a ROM-derived archive, so
    # there it is green with or without the fix; the cross-environment half of the
    # lock is the golden rows, which run in both environments where both exist
    # (CheckGoldenDigest.cmake). Tier `rando`: it generates, so it needs a window.
    redship_add_test(NAME RandoSettingsFoldExcludes COMMAND redship --test rando-settings-fold-excludes
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #952 over three real paired generations: one seed, one MM option moved:
    # the same five icons, different fingerprints beside them; the panes print
    # the seed string, and a blank field's ten generated digits.
    # games/oot/soh/oot_combo_identity_display_test.cpp.
    redship_add_test(NAME ComboIdentityDisplayWorld COMMAND redship --test combo-identity-display-world
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #855: a Business Scrub's offer textbox read Merchant Hint Text while the Check
    # Tracker's reveal and row name read Scrub Hint Text, so the two disagreed
    # whenever the settings differed. Gives a scrub check a known item and reads
    # the real builder's English offer for all four settings pairs: it must name
    # the item exactly when Scrub Hint Text is on. games/oot/soh/oot_scrub_text_hint_test.cpp.
    redship_add_test(NAME ScrubTextHintSetting COMMAND redship --test scrub-text-hint-setting
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1749 / #1917: the last Magic Bean costs the 99 rupees its text says (SoH
    # 14b464bab), its German and French choices work, the bought carpet salesman
    # keeps the ROM's text (b728e671b), and a disguised ice trap is named and
    # coloured as its disguise at merchants and the Skulltula house (6c47bb970);
    # a source anchor that the junk-only get-item skip reads the adjusted item
    # category (77f288351). One generation for the context, then the real
    # builders and the real bean sale. games/oot/soh/oot_merchant_text_fixes_test.cpp.
    redship_add_test(NAME OoTMerchantTextFixes COMMAND redship --test oot-merchant-text-fixes
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #2007: every shuffled drop and fairy spawn in the ten OoT randomizer files
    # checks for a null result before dereferencing it (13 places). Reads the
    # source files under RSBS_SOURCE_DIR; no game files, no generation: default
    # tier. games/oot/soh/oot_shuffled_drop_guard_test.cpp.
    redship_add_test(NAME OoTShuffledDropGuard COMMAND redship --test oot-shuffled-drop-guard)
    # #1187: a dungeon map's get-item text left "[[name]]" in place and was never
    # auto-formatted, and the Great Deku Tree Compass opened the map's text id.
    # Reads the real builder's text after a generation and every map and compass
    # row's text id. games/oot/soh/oot_custom_message_text_test.cpp.
    redship_add_test(NAME MapCompassText COMMAND redship --test map-compass-text
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1164 (green pin, not a fix): SoH's own drop rule makes bombchu drops under
    # Bombchu Bag Single with no bomb bag, and cancels a bomb drop under None.
    # Drives z_en_item00.c's func_8001F404 against OTRGlobals' randomizer
    # context. games/oot/soh/oot_shared_bombchu_test.cpp.
    # #1736 (upstream PR 6949), the row's second half: under a Bombchu Bag a
    # Bombchus pack is junk (the junk list, Link's Pocket, the paired export, a
    # leftover song check) and a blue rupee before the bag. No generation.
    # games/oot/soh/oot_upstream_generation_1736_test.cpp.
    redship_add_test(NAME BombchuDropRule COMMAND redship --test bombchu-drop-rule
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1218: under Shuffle Master Sword, a respawn out of the Ganon's Tower
    # collapse or Ganon's arena (Play_LoadToLastEntrance) does not give the
    # unfound Master Sword, and still leaves through the collapse exterior.
    # Leg 0 (#1425): Shuffle Master Sword, Shuffle Ocarinas and Shuffle Gerudo
    # Membership Card ship on (OoTMM's defaults), and the exclude list agrees.
    # games/oot/soh/oot_master_sword_respawn_test.cpp.
    redship_add_test(NAME MasterSwordRespawn COMMAND redship --test master-sword-respawn
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1169 XW3: a cross-game warp's arrival in OoT (OoT_Play_ApplyWarpArrival, what
    # OoT_Play_Init runs) lands on the seed's override for the warp pad, sets a
    # grotto return's respawn after the arrival's neutralisation, keeps the vanilla
    # pad before Entrance_Init, and runs nothing for a door arrival under overworld
    # ER. Overrides written into the context and installed by the real Entrance_Init.
    # games/oot/soh/oot_warp_arrival_test.cpp.
    redship_add_test(NAME RandoWarpArrival COMMAND redship --test rando-warp-arrival
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # SoH backport bundle O7: a normal grotto exit keeps the pre-grotto respawn
    # unless grottos are mixed or decoupled (849928689), a swim void-out in a
    # grotto reloads it (69681e608), none fires mid-transition and one after a
    # grotto return runs the forced grotto return (d1d6a564e), the tracker's
    # Ganon's Tower rows are oneExit (aa25eb4d5), and a grotto hole waits for the
    # fade-in under the Bunny Hood speed-up (9eafd15fe).
    # games/oot/soh/oot_grotto_void_test.cpp.
    redship_add_test(NAME RandoGrottoVoid COMMAND redship --test rando-grotto-void
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1289: a shuffled fairy (gossip stone, fountain, fairy spot, bean) gives its
    # item and no heal, and a shuffled big fairy no magic refill either; a fairy
    # with no check still heals (and the big one refills magic). The bottle-guard
    # row is SoH 5e13570b8 (#6405): a non-EnElf actor carrying a check identity
    # does not take the fairy's bottle path. Drives EnElf's real touch handler and
    # ShuffleFairies' real hooks. games/oot/soh/oot_shuffled_fairy_test.cpp.
    redship_add_test(NAME ShuffledFairyNoHeal COMMAND redship --test shuffled-fairy-no-heal
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME ShuffledFairyBottleGuard COMMAND redship --test shuffled-fairy-bottle-guard
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1296: ShuffleFairies_FairyExists checks the actor in ACTORCAT_ITEMACTION
    # rather than &actor (its own local pointer), and VB_SPAWN_GOSSIP_STONE_FAIRY
    # relies on it to suppress a duplicate spawn while the fairy lives.
    redship_add_test(NAME ShuffledFairyExists COMMAND redship --test shuffled-fairy-exists
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1407: Shuffle Butterfly Fairies (Shipwright's butterfly fairy shuffle).
    # OoTButterflyFairyShuffle: two real generations; with the option off (its
    # default) the settings fold reads none of the lines it added and no butterfly
    # check is a location, so default worlds keep their fingerprint; on, every
    # line folds, all 20 checks are locations and the paired fill gives each an
    # item (the paired-on leg N; RSBS_OOT_BUTTERFLY_FAIRIES_PAIRED_PIN pins the
    # option off if it fails). OoTButterflyFairyHooks: with it
    # and Easy Butterfly Fairies off no butterfly hook is registered and both
    # dispatches keep the vanilla answer; on, each arms once and does its job, and
    # each butterfly location resolves to its own check through ACTOR_EN_BUTTE.
    # games/oot/soh/oot_butterfly_fairy_test.cpp.
    redship_add_test(NAME OoTButterflyFairyShuffle COMMAND redship --test oot-butterfly-fairy-shuffle
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    redship_add_test(NAME OoTButterflyFairyHooks COMMAND redship --test oot-butterfly-fairy-hooks
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1434: Time Travel Requires Master Sword (OoTMM's timeTravelSword) ships on;
    # with the sword shuffled the Pedestal of Time's real wait action offers the
    # pull, and OoT's real search sends Link through time, either way, only with
    # the sword; a world saved before the option loads it off.
    # games/oot/soh/oot_time_travel_sword_test.cpp.
    redship_add_test(NAME OoTTimeTravelSword COMMAND redship --test oot-time-travel-sword
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1414: Early Granny's Potion Shop (Shipwright#6693): with Shuffle Adult Trade
    # off and no Claim Check, Granny's real offer (VB_OFFER_BLUE_POTION) and sale
    # gate both open; off, or under Shuffle Adult Trade, they answer as before and
    # the settings fold skips the option, so default worlds keep their fingerprint.
    # games/oot/soh/oot_early_granny_shop_test.cpp.
    redship_add_test(NAME OoTEarlyGrannyShop COMMAND redship --test oot-early-granny-shop
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1736 (SoH 360f4882d, upstream PR 6727): Swordless Epona Items, upstream's
    # option on the Logic page. Its four temporary-B hooks through the real
    # handler with the option off and on, the #1327 sword guard, the callers from
    # source, and the settings fold reading the same lines either way. No
    # generation; same bring-up as the row above.
    # games/oot/soh/oot_upstream_generation_1736_test.cpp.
    redship_add_test(NAME OoTSwordlessEponaItems COMMAND redship --test oot-swordless-epona-items
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1749 lane w8-names (SoH 92a1d260d, upstream PR 6213): Link's Pocket Reward
    # Type's option and menu state, nine real generations (the default folds no new
    # line; Stone and Medallion put one in Link's Pocket under End of Dungeons on
    # three seeds each, Stone under Any Dungeon with Link's Pocket on Dungeon Reward,
    # and Stone where the draw never reads it folds nothing), the load aliases of
    # the lane's renames (Sleeping Waterfall, All Grass/Bushes, the grotto stone and
    # fairy names, six French item names) and the Hell Mode preset. Nine
    # generations, so a longer timeout than oot-chest-game-shuffle's two. Same
    # bring-up as the row above. games/oot/soh/oot_links_pocket_reward_test.cpp.
    redship_add_test(NAME OoTLinksPocketReward COMMAND redship --test oot-links-pocket-reward
        LABEL rando
        TIMEOUT 1200
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1364 / #1530: Shuffle Treasure Chest Game (SoH 6706b49d1) ships off and
    # enabled; default generation folds none of the lines it added (the default
    # world's fingerprint is unchanged), a paired generation with it on keeps it on
    # and folds its lines, and the shopkeeper's real wait action gives his item
    # without queueing it a second time (SoH 4868b0712). Two generations, so twice
    # the neighbours' timeout. games/oot/soh/oot_chest_game_shuffle_test.cpp.
    redship_add_test(NAME OoTChestGameShuffle COMMAND redship --test oot-chest-game-shuffle
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1363 / #1530: Shuffle Silver Rupees (SoH b76e303ce): every silver check has
    # its own RandomizerInf and IdentifySilver finds it, the option ships off and
    # enabled, default generation folds none of the lines it added while a paired
    # generation with it on keeps it on and folds its lines, logic reads each silver
    # item's own LOGIC_* event while it is off, and Spirit boulder names match
    # (#1589). Two generations, so twice the neighbours' timeout.
    # games/oot/soh/oot_shuffle_silver_test.cpp.
    redship_add_test(NAME OoTShuffleSilver COMMAND redship --test oot-shuffle-silver
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1530: ROM-free check of OoT's local hostGroups and PoolRowConfineMasks across
    # all (Shuffle Chest Minigame) x (Shuffle Silver Rupees) x (Shuffle Songs)
    # combinations, plus item-classifier and foreign-host boundaries.
    # games/oot/soh/oot_chest_silver_confinement_test.cpp.
    redship_add_test(NAME OoTChestSilverConfinement COMMAND redship --test oot-chest-silver-confinement)
    # #1530: eight finished paired worlds on one seed (OFF, CG_KEYS + EnTakaraMan
    # single-give, CG_RING, SR_ON, SR_WALLET, SR_START, BOTH, OFF_AGAIN) proving
    # every chest-game key/keyring and silver rupee item stays on an OoT host and
    # the last default world matches the first (no residue; the goldens, not this
    # row, pin default worlds against main). games/oot/soh/oot_chest_silver_paired_test.cpp.
    redship_add_test(NAME OoTChestSilverPaired COMMAND redship --test oot-chest-silver-paired
        LABEL rando
        TIMEOUT 2400
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1405: Shuffle Wonder Items (SoH 412e9e262): every wonder item check has its
    # own RandomizerInf and IdentifyWonderItem finds it from its (room, index) or
    # (x, z) key, the option ships off, a default world folds none of the lines it
    # added, and a paired world with it on keeps it on, folds every line and places
    # every wonder check. Two generations, so twice the neighbours' timeout.
    # games/oot/soh/oot_shuffle_wonder_items_test.cpp.
    redship_add_test(NAME OoTShuffleWonderItems COMMAND redship --test oot-shuffle-wonder-items
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # QC #1558 (operator ruling: the option stays live in paired worlds, with tests):
    # one seed finished as a paired creation twice. On, every wonder check the
    # world selects is a location the bag fills or a restricted pass filled, none
    # is empty, at least one is mixed, none takes an MM item, and the world is the
    # off world plus exactly those checks; off, none is a location; MM's own Shuffle
    # Wonder Items stays at its default in both. Two finished paired worlds, the
    # song-pool rows' timeout. games/oot/soh/oot_wonder_items_paired_test.cpp.
    redship_add_test(NAME OoTWonderItemsPaired COMMAND redship --test oot-wonder-items-paired
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1408: Shuffle Icicles and Shuffle Red Ice (SoH 49e740b6f, 68d4c6049): every
    # icicle and red ice check has its own RandomizerInf, both options ship off and
    # enabled, a default world folds none of the lines they added, and a paired
    # world with both on keeps both on, folds all of their lines and selects every
    # quest-matching check into the pool. Two generations, so twice the
    # neighbours' timeout. games/oot/soh/oot_shuffle_ice_test.cpp.
    redship_add_test(NAME OoTShuffleIce COMMAND redship --test oot-shuffle-ice
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #1408 / #1562 (operator ruling: both stay live in paired worlds, with tests):
    # one seed finished as a paired creation twice. On, every quest-selected icicle
    # and red ice check is a location the bag fills or a restricted pass filled, none
    # is empty, at least one holds a non-vanilla item, none accepts or receives an
    # MM item, and the ON world is OFF plus exactly those checks; off, none is a
    # location; MM's own options stay untouched. Two finished paired worlds, the
    # song-pool rows' timeout. games/oot/soh/oot_ice_paired_test.cpp.
    redship_add_test(NAME OoTIcePaired COMMAND redship --test oot-ice-paired
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # #1409 (operator ruling, 2026-11-13: Shuffle Rocks and Shuffle Boulders stay
    # live in paired worlds, with tests): one seed finished as a paired creation
    # twice. On (ShuffleRocks On, ShuffleBoulders All), every rock and boulder check
    # the world selects is a location the bag fills or a restricted pass filled, none
    # is empty, at least one is mixed, none takes an MM item, and the world is the
    # off world plus exactly those checks; off, none is a location; MM's own options
    # stay untouched in both. Two finished paired worlds, the wonder-items paired
    # row's timeout. games/oot/soh/oot_rocks_paired_test.cpp.
    redship_add_test(NAME OoTRocksPaired COMMAND redship --test oot-rocks-paired
        LABEL rando
        TIMEOUT 900
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # #765: the paired creation event authors MM's half the way MM's own
    # file-select new-file path would -- the 'ZELDA3' marker, the checksum, and
    # the cross-game session's fileNum 0xFF / flashSaveAvailable -- so the Combo
    # Tracker reads it present by the marker alone (no save-type widening), the
    # .redsave slot panel reads it started (MM's slot metadata, registered from
    # the combo entry point), and a moon crash over the consumed half restores
    # the last whole .redsave commit (#785), not the pre-crash day 4.
    # games/mm/2s2h/mm_creation_new_file_test.cpp. The synthetic
    # row is ROM-free and display-free (default tier); the world row runs the
    # production creation event over the ComboSingleBag pinned seed (rando tier:
    # it needs a generation).
    redship_add_test(NAME MMCreationNewFile COMMAND redship --test mm-creation-new-file)
    redship_add_test(NAME MMCreationNewFileWorld COMMAND redship --test mm-creation-new-file-world
        LABEL rando
        TIMEOUT 600
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")
    # #773: the paired world's one name. OoT's typed name, in each of OoT's
    # filename charsets (NTSC English, NTSC Japanese, PAL), translates into MM's
    # charset the way OoTMM's copyName does (no-glyph bytes to MM's space), every
    # typable character prints in MM as it prints in OoT, and the slot panel
    # decodes MM's charset. ROM-free (default tier);
    # games/mm/2s2h/mm_creation_new_file_test.cpp.
    redship_add_test(NAME ComboPlayerName COMMAND redship --test combo-player-name)

    # The cross-game refusal toasts fit the screen (#749's toast shape): every
    # refusal (one prefix, "Refused:", #836), through its production emitter, and OoT's
    # paired-spoiler refusal, drawn by SoH's own Notification::Window in a private
    # display-free ImGui context whose default font is SoH's (Montserrat 20, the
    # file soh.o2r packs), at Notifications.Size 1.8 and 1.0, in the ui tier's
    # smallest window (832 px). The RULES refusal is drawn for every one of the
    # 8,191 divergence-field combinations. games/oot/soh/soh_notification_fit_test.cpp.
    redship_add_test(NAME PairingRefusalToastFit COMMAND redship --test pairing-refusal-toast-fit)
    # #781: loading a paired file whose Cross-Game Rules or MM options changed at
    # the title screen. The file's own values win at load (restored into the keys,
    # named in a toast), what the file cannot restore is refused or flagged
    # visibly, and the arrival gate agrees with a file that loaded. Loads through
    # the OnLoadFile seam's own calls. games/mm/2s2h/mm_paired_load_restore_test.cpp.
    redship_add_test(NAME PairedLoadRestore COMMAND redship --test paired-load-restore)
    # #1602 (#1600 step 2): what OoT does because a check gave its item runs when
    # that check hosts a Majora's Mask item too. From source, every check the
    # receive path tests is in one literal and lives in RandomizerOnCheckReceived;
    # the Silver Gauntlets chest's show-only release marks Nabooru captured (story
    # skipped) or arms the Colossus transition (story shown), once. Display-free and
    # ROM-free. src/common/tests/test_oot_check_receive_effects.c and
    # games/oot/soh/oot_check_receive_effects_test.cpp.
    redship_add_test(NAME OoTCheckReceiveEffects COMMAND redship --test oot-check-receive-effects)
    # #836: a refused paired file is never opened. The SoH SaveManager's file
    # select gate (OnFileChooseMain) keeps A/START on the file list for a file the
    # open path would refuse, writing nothing; its backstop (OnLoadGame) returns a
    # load the OnLoadFile seam refused to the file select instead of Play.
    # Display-free and ROM-free. games/oot/soh/oot_file_select_refusal_test.cpp.
    redship_add_test(NAME OoTFileSelectRefusal COMMAND redship --test oot-file-select-refusal)
    # SoH #7385 / #7404: OoT's stats section ("sohStats") saves and loads
    # gameComplete, and with RTA timing a finished triforce hunt's timestamp
    # outranks Ganon's in the total time. Display-free and ROM-free.
    # games/oot/soh/oot_gameplay_stats_test.cpp.
    redship_add_test(NAME OoTGameplayStats COMMAND redship --test oot-gameplay-stats)
    # #1204: two per-frame log floods. The interval autosave probed SaveManager for
    # the 0xFF sentinel slot every frame (113k "File[255] - does not exist" lines a
    # session), and the item queue logged every offer of a give the player could
    # not take yet. Display-free and ROM-free. games/oot/soh/oot_log_noise_test.cpp.
    redship_add_test(NAME OoTLogNoise COMMAND redship --test oot-log-noise)
    # #1878 (SoH 490e13616, upstream PR 7051): GbiWrap std::bit_cast encoding,
    # SohUtils id-0 bounds, and ResolutionEditor unshadowed integer scale bounds.
    # Display-free and ROM-free. games/oot/soh/oot_warnings_cleanup_1746_test.cpp.
    redship_add_test(NAME OoTWarningsCleanup1746 COMMAND redship --test oot-warnings-cleanup-1746)
    # #1735 (SoH d46bfd971, upstream PR 6298): Autosave registers an option-gated
    # OnLoadGame hook that resets lastSaveTimestamp to GetUnixTimestamp().
    # Display-free and ROM-free. games/oot/soh/oot_autosave_load_clock_test.cpp.
    redship_add_test(NAME OoTAutosaveLoadClock COMMAND redship --test oot-autosave-load-clock)
    # #1749: five small OoT runtime fixes from SoH. Text to speech names Roc's
    # Feather and the two MM masks on the pause screen and reads "unknown"
    # instead of throwing (178471bf2, upstream PR 6425); Infinite Ammo holds
    # bombchus at the Progressive Bombchu Bag's capacity (same commit); the
    # time-saver success chime counts gameplay frames and is reset on scene
    # init, and its hooks are registered by ShipInit (f19ad1e75 with 9c321862c,
    # upstream PRs 6309 and 6512); the blue-warp skip leaves the end credits
    # alone (3b65eaa4e, upstream PR 6534); containers share one item category
    # adjustment (4729eef7c, upstream PR 6434). Display-free and ROM-free, no
    # generation. games/oot/soh/oot_runtime_fixes_1749_test.cpp.
    redship_add_test(NAME OoTRuntimeFixes1749 COMMAND redship --test oot-runtime-fixes-1749)
    # SoH #7434: the file select's meta read (SaveManager::StartupCheckAndInitMetaImpl)
    # takes an older OoT save, with magicAcquired/doubleMagic, a numeric or absent
    # isMasterQuest, or no sohStats section, instead of throwing a json type_error
    # that quarantined the readable file. Display-free and ROM-free.
    # games/oot/soh/oot_older_save_meta_test.cpp.
    redship_add_test(NAME OoTOlderSaveMeta COMMAND redship --test oot-older-save-meta)
    # #837 (decision 16, ruled 2026-10-01): every cross-game crossing is a
    # whole-file commit, taken by GameRunner_SwitchTo between the departing
    # suspend and the target's resume/init (Switch_CommitCrossing). The real
    # runner with mock games: OoT -> MM and MM -> OoT survive a kill, and a
    # latched, slot-less, freeze-less or not-live departure writes nothing.
    # ROM-free. src/common/tests/test_crossing_commit.c.
    redship_add_test(NAME CrossingCommit COMMAND redship --test crossing-commit)
    # #954: a switch into a game this session cannot run (an archive missing, or
    # OoT not booted) is refused while the running game is still in its frame
    # loop. The real Combo_CheckEntranceSwitch hands back the entrance outside
    # the door (0x01D1 / 0xD800) with nothing pending or frozen, F10 requests
    # nothing, a playable target still crosses (the control), and the launcher's
    # late-refusal road, GameRunner_ReenterActive, is suspend then resume.
    # Target statuses are forced, so ROM-free. src/common/tests/test_crossing_refusal.c.
    redship_add_test(NAME CrossingRefusal COMMAND redship --test crossing-refusal)
    # #1169 XW1: the one-shot cross-game warp target. Consumed by its (game,
    # marker), spent by any other entrance check, refused while a switch is
    # pending, carried through the real Combo_CheckEntranceSwitch (freeze, the
    # #954 refusal) and GameRunner_SwitchTo's crossing commit; its kind rides the
    # startup entrance. Target statuses forced, mock games, scratch slot: ROM-free.
    # src/common/tests/test_entrance_warp_target.c.
    redship_add_test(NAME EntranceWarpTarget COMMAND redship --test entrance-warp-target)
    # #849 / #803's load leg: a load whose .redsave holds a newer OoT half than
    # the .sav makes OoT's check statuses follow that half (a check whose own
    # collection flag differs between the two halves takes the loaded half's
    # answer). Drives the real OnLoadFile seam over a real .redsave and an
    # authored Rando::Context; ROM-free. games/oot/soh/oot_check_state_load_test.cpp.
    redship_add_test(NAME OoTCheckStateLoad COMMAND redship --test oot-check-state-load)
    # #1217: under Shuffle Jabber Nuts the Deku Theater falls back to the vanilla
    # judge, and the leader (ovl_En_Dnt_Jiji) offered a vanilla Deku Stick or Nut
    # capacity upgrade on top of the theater check. Drives the leader's real talk
    # and give frames through the randomizer's real handlers; a vanilla file is
    # the control. ROM-free. games/oot/soh/oot_deku_theater_prize_test.cpp.
    redship_add_test(NAME OoTDekuTheaterPrize COMMAND redship --test oot-deku-theater-prize)
    # #1800: the two game-side hunks of SoH 63597ec63 (#1178 ported its logic hunk).
    # Under Shuffle Jabber Nuts the real VB_SPEAK hook refuses the diving-game
    # Zora's talk without the Zora Jabber Nut, and with Shuffle Grab Talon's real
    # EnTa_RunCuccoGame does not count a carried super cucco without the Grab
    # ability; a vanilla file and the abilities held are the controls. ROM-free,
    # no generation. games/oot/soh/oot_diving_zora_talon_cucco_test.cpp.
    redship_add_test(NAME OoTDivingZoraTalonCucco COMMAND redship --test oot-diving-zora-talon-cucco)
    # Backport bundle O6 (SoH #6795, #6798, #7183): Logic::HasItem answers boss
    # souls and overworld door keys under Shuffle Boss Souls and Lock Overworld
    # Doors (the folded HasBossSoul and CanOpenOverworldDoor), and the randomizer's
    # VB_ITEM00_TIMER_TICK handler stops the despawn timer of a shuffled key or
    # heart drop. ROM-free. games/oot/soh/oot_has_item_fold_test.cpp.
    redship_add_test(NAME OoTHasItemFold COMMAND redship --test oot-has-item-fold)
    # Lane F1 (wave 7g, #310): test windows never take keyboard focus from the
    # person at the workstation. main.cpp arms SDL's no-activation hint in code for
    # every --test / --integration-test process (src/common/test_window_focus.h),
    # and redship_add_test() also puts SDL_WINDOW_NO_ACTIVATION_WHEN_SHOWN=1 in
    # every row's environment. This row removes that variable from its own process
    # and asserts the in-code value, then shows a real window and (on Windows)
    # asserts it took no focus; with no display it reports and passes on the hint
    # halves. Default tier: SDL video only, no Fast3dWindow, no archive.
    redship_add_test(NAME TestWindowNoActivation COMMAND redship --test test-window-no-activation)
    # #1690: a crash under --test prints the fault and up to sixteen frames as
    # module+offset on stderr (src/common/headless_crash.cpp), for every row:
    # main.cpp installs the headless handler at the top of its --test branch. The
    # row runs itself again as a child that writes through a null pointer and
    # reads its output: exit 139, the first [CRASH] line and exe_offset=, a fault
    # line and at least two frames in redship. The child turns the Windows fault
    # dialog and core dumps off first. ROM-free, display-free, no Ship::Context.
    redship_add_test(NAME CrashTraceModuleOffsets COMMAND redship --test crash-trace-module-offsets)
    # #1152: test processes never play the operator's game controller. main.cpp
    # keeps SDL's joystick background events off in code over libultraship's "1"
    # (Gui.cpp:204) and hides every device from SDL (src/common/test_window_focus.h).
    # This row removes the same-named variables from its own process, re-makes
    # libultraship's SDL_SetHint, asserts the in-code values, then runs the
    # ControlDeck's own scan and (when SDL sees any joystick) asserts it opened
    # nothing. Default tier: SDL game controller subsystem only, no window.
    redship_add_test(NAME TestControllersIgnored COMMAND redship --test test-controllers-ignored)
    # S0: test processes are silent. redship_add_test() puts SDL_AUDIODRIVER=dummy
    # in every row's environment and main.cpp pins the driver in code for every
    # --test / --integration-test process (src/common/test_window_focus.h). This
    # row removes the variable from its own process and asserts the in-code pin
    # alone: SDL_GetHint, then a real SDL audio init reports the dummy driver.
    # Default tier: SDL audio only, no window, no archive.
    redship_add_test(NAME TestAudioSilent COMMAND redship --test test-audio-silent)
    # Self-skips (exit 77) when RSBS_TEST_AUDIO=1 is exported, the operator's opt-out.
    set_tests_properties(TestAudioSilent PROPERTIES SKIP_RETURN_CODE 77)
    # S0: every row's ENVIRONMENT carries SDL_AUDIODRIVER=, read back from
    # `ctest --show-only=json-v1`. Holds the integration rows (ROM-only, so never run
    # in hosted CI) and every redship_add_test() caller to the CMake half of the
    # silent default; a deleted PREPEND line or a bare add_test() fails it.
    redship_add_test(NAME TestAudioEnvCoverage
        COMMAND ${CMAKE_COMMAND}
                -DCTEST_EXE=${CMAKE_CTEST_COMMAND}
                -DBUILD_DIR=${CMAKE_BINARY_DIR}
                "-DEXEMPT=prism" # libultraship's own row; it runs no redship
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckTestAudioEnv.cmake
        # Lists every row through ctest, so its time grows with the table: 48 s and then
        # a timeout at the 60 s default on the hosted Windows runner (2026-11-11).
        TIMEOUT 300)
    # #1692: every rando row carries its private home in the REGISTERED properties
    # (RSBS_TEST_HOME and RSBS_TEST_HOME_FROM in ENVIRONMENT, the rsbs_row_homes
    # fixture), read back through `ctest --show-only=json-v1` the way the row above
    # reads SDL_AUDIODRIVER, so a deleted PREPEND line, a later set_tests_properties
    # that replaces ENVIRONMENT and a bare add_test(... LABELS rando) all fail here,
    # as do two homes equal after case-folding or a home outside rsbs-rows/. A row
    # without its home would run in the shared build directory, which nothing else
    # would notice. Same listing cost as the row above, hence the timeout.
    redship_add_test(NAME TestRowHomeCoverage
        COMMAND ${CMAKE_COMMAND}
                -DCTEST_EXE=${CMAKE_CTEST_COMMAND}
                -DBUILD_DIR=${CMAKE_BINARY_DIR}
                -DMANIFEST=${CMAKE_BINARY_DIR}/redship-test-manifest.txt
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckTestRowHome.cmake
        TIMEOUT 300)
    # #1346 (SFX-23): on Windows main.cpp's setlocale(LC_ALL, ".UTF8") makes the CRT
    # decode narrow paths as UTF-8, and rsbs/windows/redship.manifest (activeCodePage
    # UTF-8, root CMakeLists.txt) makes the OS ANSI code page UTF-8 to match, so an
    # accented %TEMP% or ROM path never throws inside std::filesystem. The row reads
    # the CRT code page, LC_NUMERIC and GetACP() in its own process, which is the
    # only check that the manifest was embedded (hosted runners have ASCII paths).
    # ROM-free, no window. Off Windows it reports and skips (exit 77).
    redship_add_test(NAME WindowsUtf8CodePage COMMAND redship --test windows-utf8-code-page)
    set_tests_properties(WindowsUtf8CodePage PROPERTIES SKIP_RETURN_CODE 77)
    # #880: the window title and --version carry the configured short commit
    # (and "-dirty"), so a build says which commit it is. The expected identity is
    # handed over from configure ("none" for a tree without git); run outside
    # CTest the row checks the string's shape only. ROM-free, no window.
    if(SHORT_COMMIT_HASH)
        set(RSBS_EXPECT_SHORT_COMMIT "${SHORT_COMMIT_HASH}")
    else()
        set(RSBS_EXPECT_SHORT_COMMIT "none")
    endif()
    redship_add_test(NAME VersionShortCommit COMMAND redship --test version-short-commit
        ENVIRONMENT "RSBS_EXPECT_SHORT_COMMIT=${RSBS_EXPECT_SHORT_COMMIT}" "RSBS_EXPECT_DIRTY=${RSBS_BUILD_DIRTY}")
    # #880, the person-visible surfaces through the real binary: `redship
    # --version` and the Ship::Context main() creates (the window title) carry
    # the same build identity. ROM-free and display-free: main() exits right
    # after creating the context (RSBS_INT_EXIT_AFTER_CONTEXT=1).
    # CMake/CheckVersionIdentity.cmake.
    redship_add_test(NAME VersionIdentity
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -DEXPECT_SHORT=${RSBS_EXPECT_SHORT_COMMIT}
                -DEXPECT_DIRTY=${RSBS_BUILD_DIRTY}
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckVersionIdentity.cmake)
    # #880, the "-dirty" bit's own oracle: the configure's rsbs_git_tree_dirty()
    # (CMake/RsbsBuildIdentity.cmake) on a scratch repository with known edits,
    # so the excludes and the verdicts are checked on every CI platform.
    # CMake/CheckBuildIdentityDirty.cmake.
    redship_add_test(NAME BuildIdentityDirty
        COMMAND ${CMAKE_COMMAND}
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckBuildIdentityDirty.cmake)
    # #1303: CI release and playtest builds emit redship.map beside the binary
    # (when RSBS_EMIT_LINK_MAP is ON, its default), assert it names
    # Context_GetCurrentGame, upload it as its own artifact outside the player
    # zip, and attach it to the GitHub Release. CMake/CheckLinkMapConfig.cmake.
    redship_add_test(NAME LinkMapConfig
        COMMAND ${CMAKE_COMMAND}
                -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
                -DBINARY_DIR=${CMAKE_BINARY_DIR}
                -DEMIT_LINK_MAP=${RSBS_EMIT_LINK_MAP}
                "-DRED_LINK_OPTIONS=$<JOIN:$<TARGET_PROPERTY:redship,LINK_OPTIONS>,|>"
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckLinkMapConfig.cmake)

    # #1600 step 7 (Task B): an Ocarina of Time world pickup hosting a Majora's
    # Mask item draws that item's model and is dressed by its class, Mysterious
    # Shuffle still draws the mystery item, and every drop and dressing site
    # asks. ROM-free; games/oot/soh/oot_world_pickup_draw_test.cpp.
    redship_add_test(NAME OoTWorldPickupDraw COMMAND redship --test oot-world-pickup-draw)

    # #785: a moon crash in a paired MM half restores the last whole .redsave
    # commit (the file as last saved, vanilla's flash reload; OoTMM's default
    # "Last Save"). This row is the never-saved case: a half whose only commit is
    # the creation's own restores AS CREATED (day 0, 05:59), and a session with
    # no commit at all restarts the clock alone at dawn instead of staying on
    # day 4. The committed-owl-save case rides mm-creation-new-file(-world).
    # ROM-free (default tier); games/mm/2s2h/mm_creation_new_file_test.cpp.
    redship_add_test(NAME MMMoonCrashNeverSaved COMMAND redship --test mm-moon-crash-never-saved)

    # #785 review: the last commit's pool and its MM half need not agree (an
    # OoT-side commit writes MM's half from its departure shadow while the pool
    # holds OoT's later balances). After the crash MM's consumables must equal
    # the restored pool, or a spend in OoT is refunded in MM. ROM-free (default
    # tier); games/mm/2s2h/mm_creation_new_file_test.cpp.
    redship_add_test(NAME MMMoonCrashPoolApplied COMMAND redship --test mm-moon-crash-pool-applied)

    # #1069: MM's Moon Crash Behavior (OoTMM's moonCrash: "Last Save", the rows
    # above, or "New Cycle", the default since #1671). The frozen value a file plays
    # under, forced to New Cycle by the Shared Song of Time rule (which never moves
    # MM's profile stamp); and a crash under New Cycle starting a new cycle that
    # keeps progress and is committed, not the last commit, and (#1671) lands a
    # Shuffle Time file on its earliest owned half-day. ROM-free (default
    # tier); games/mm/2s2h/mm_creation_new_file_test.cpp.
    redship_add_test(NAME MMMoonCrashCycleForced COMMAND redship --test mm-moon-crash-cycle-forced)
    redship_add_test(NAME MMMoonCrashCycleReset COMMAND redship --test mm-moon-crash-cycle-reset)
    # #1278: after the crash a paired file lands in South Clock Town (0xD800, OoTMM's
    # rewrite of 0xC030), never in the salesman's Clock Tower scene: the Fire Wall's
    # destination and the Story skip's, under both behaviours; and (#1789) through
    # Play_Init's func_800EDDB0, New Cycle skips the crash cutscenes and resets once
    # with or without the Story skip, Last Save does not. ROM-free (default tier);
    # games/mm/2s2h/mm_creation_new_file_test.cpp.
    redship_add_test(NAME MMMoonCrashArrival COMMAND redship --test mm-moon-crash-arrival)
    # #1305: the Story skip's New Cycle crash runs Sram_SaveEndOfCycle from Play_Init
    # before Interface_Init: a trade item or drink on a C or D-pad button must not
    # reload its icon through the NULL segment, nor the Swamp's cycle flags be clobbered.
    # ROM-free (default tier); games/mm/2s2h/mm_creation_new_file_test.cpp.
    redship_add_test(NAME MMMoonCrashStorySkipIcons COMMAND redship --test mm-moon-crash-story-skip-icons)

    # SoH 8bc72638c, upstream PR 6568, and 847e3cd32, upstream PR 6884 (#1747):
    # the randomizer's Lake Hylia water switch moved from z_bg_spot06_objects.c
    # into LakeHyliaWaterControl.cpp, with a second switch on the fishing island
    # and the floating Water Temple lock following the water. The row drives the
    # REAL hooks on fake actors: both switches drive one flag, the lock follows,
    # no switch works before the blue warp, a vanilla file is untouched, and a
    # departure (which skips Play_Destroy) forgets the switches. Display-free and
    # ROM-free; games/oot/soh/oot_upstream_small_fixes_test.cpp.
    # SKIPs (77) when soh.o2r is not resolvable (netplay-relay's archive-less
    # control run): the switch hook loads the minimap texture by name.
    redship_add_test(NAME OoTLakeHyliaWaterControl COMMAND redship --test oot-lake-hylia-water-control)
    set_tests_properties(OoTLakeHyliaWaterControl PROPERTIES SKIP_RETURN_CODE 77)

    # #1175: a Powder Keg found in Hyrule arrives in Termina as one keg (the real
    # crossing redemption and a suspend/resume round trip); MM's frozen "Keep Items
    # on Cycle Reset" (OoTMM's keepItemsReset, off by default) keeps it and the
    # Magic Beans through a headless Sram_SaveEndOfCycle, and off wipes them as
    # vanilla; the option's creation freeze, identity fold (only when on), and its
    # byte through file-create, a seed package, a .redsave and the load-time
    # restore. ROM-free (default tier); games/mm/2s2h/mm_cycle_keep_items_test.cpp.
    redship_add_test(NAME MMCycleKeepItems COMMAND redship --test mm-cycle-keep-items)
    # #1215: the rando's own cycle-save path (Rando/MiscBehavior/OnCycleSave.cpp) keeps
    # the seed's Razor Sword, equipped or stolen, through the same headless reset; a
    # vanilla file still drops it to the Kokiri Sword. ROM-free (default tier).
    redship_add_test(NAME MMCycleRazorSword COMMAND redship --test mm-cycle-razor-sword)
    # #1850 (tracker #1755): the three backported Time Cycle options (Do Not Reset
    # Chateau Status, Do Not Reset Scarecrow's Song, Tingle Always in Clock Town).
    # Runs the Razor control first before any option key drive so "IS_RANDO" in
    # EndOfCycle.cpp's Before list is proven, then drives each key through CVar +
    # ShipInit over headless Sram_SaveEndOfCycle, OnSaveLoad and
    # OnActorEntryHalfDaysBits. ROM-free (default tier);
    # games/mm/2s2h/mm_cycle_options_1755_test.cpp.
    redship_add_test(NAME MMCycleOptions1755 COMMAND redship --test mm-cycle-options-1755)
    redship_add_test(NAME MMKeepItemsResetFrozen COMMAND redship --test mm-keep-items-reset-frozen)

    # #770: two OoT actor Destroys write on ANY exit from their scene (the
    # windmill gear clears the Song of Storms windmill flag; every Lake Hylia
    # object puts the river water box back on the cached collision header, and
    # since #1747 no longer raises a lowered lake again), and a cross-game
    # departure skips every Destroy. The pre-freeze seam applies both writes
    # from the live actor lists; each row drives both real freeze drivers and
    # reads the frozen blob back. ROM-free (default tier);
    # games/oot/soh/oot_departure_scene_exit_test.cpp.
    redship_add_test(NAME OoTDepartureWindmillFlag COMMAND redship --test oot-departure-windmill-flag)
    redship_add_test(NAME OoTDepartureLakeFlag COMMAND redship --test oot-departure-lake-flag)
    # #807: the two residues of the same seam. A sun switch a Light Arrow lit
    # under SoH's Sunlight Arrows is unset by its Destroy on any exit; the
    # Player Destroy writes linkAge = play->linkAgeOnLoad after Play_Destroy's
    # equipment swap. Same test source.
    redship_add_test(NAME OoTDepartureSunSwitchFlag COMMAND redship --test oot-departure-sun-switch-flag)
    redship_add_test(NAME OoTDepartureLinkAge COMMAND redship --test oot-departure-link-age)

    # #604: both games ship an 'OARR' Array reader and one process holds both, so
    # a vertex array parses with whichever owns the loader slot for its archive
    # (OoT's for the curated cross-game archive). ArrayReaderAgreement runs the
    # boot check (rsbs/src/main.cpp refuses to start on a divergence) and the
    # synthetic comparison with its mutated-copy sensitivity controls: ROM-free,
    # never skips. ArrayReaderAgreementMM repeats it over real MM vertex arrays
    # and asserts the per-archive 'Array' slot hands mm.o2r to MM's reader (the
    # Zora barrier's X8 alpha ramp); it SKIPs without mm.o2r.
    # src/common/tests/test_array_reader_agreement.c.
    redship_add_test(NAME ArrayReaderAgreement COMMAND redship --test array-reader-agreement)
    redship_add_test(NAME ArrayReaderAgreementMM COMMAND redship --test array-reader-agreement-mm)
    set_tests_properties(ArrayReaderAgreementMM PROPERTIES SKIP_RETURN_CODE 77)
    # #604 (b) without a ROM: ArrayReaderAgreementMM SKIPs in CI, so this row
    # stages two loose-folder archives (one recorded as MM's, one nobody's) and
    # asserts the per-archive 'Array' slot routes each to the right reader. A
    # removed Array dispatcher turns it red in CI. Never skips.
    redship_add_test(NAME ArrayReaderDispatch COMMAND redship --test array-reader-dispatch)
    # #1190: Fast64 marks a mesh-less limb DisplayList1="gEmptyDL"; SoH's XML
    # limb factory must leave its display list null (the #53 namespacing pass
    # had rewritten the compared literal, and every such custom skeleton faulted
    # at its first draw). The factory alone, then a staged loose-folder skeleton
    # through the loader: the root has no display list and the limbs with one
    # number DisplayListCount. ROM-free, never skips;
    # games/oot/soh/oot_xml_skeleton_empty_limb_test.cpp.
    redship_add_test(NAME XmlSkeletonEmptyLimb COMMAND redship --test xml-skeleton-empty-limb)
    # Lane W5: the Combo > Save Files page's model (each .redsave slot's state in
    # the player's words, which replaces the never-constructed ComboMenuBar
    # panel): every refusal reason's words, a toast's words where one was posted,
    # one row per slot state, the cached view's read count, the test seam and the
    # note. ROM-free, display-free and disk-free (default tier);
    # src/common/tests/test_combo_save_files_view.c.
    redship_add_test(NAME ComboSaveFilesView COMMAND redship --test combo-save-files-view)
    # #952: what the file select prints beside the five seed icons (which cover
    # only OoT's seed and settings): the pair's fingerprint, comboSettingsHash,
    # and the build, for a generated world and for a file's .redsave record; one
    # MM option moves it; the panes print the paired seed string. ROM-free and
    # display-free (default tier); src/common/tests/test_combo_identity_display.c.
    redship_add_test(NAME ComboIdentityDisplay COMMAND redship --test combo-identity-display)
    # #1044: the seed package's container (entries round-trip byte for byte, a
    # rewrite is byte-identical, refusals name their cause, the file name, the
    # generator check) and the production load's refusal of a package from
    # another generator version before anything is applied. ROM-free and
    # display-free (default tier); src/common/tests/test_seed_package.c.
    redship_add_test(NAME SeedPackageContainer COMMAND redship --test seed-package-container)
    redship_add_test(NAME SeedPackageGeneratorVersionRefused COMMAND redship --test seed-package-generator-refused)
    # #944: a default launch offers to generate mm.o2r, reaching MM's extractor
    # through src/common/mm_extract.h. Leg A (ROM-free, display-free, never
    # skips): the silent ROM scan and validation reject a zeroed, a zipped, an
    # undersized, a non-ROM and a directory "ROM" without throwing or counting a
    # native box; the ROM search dirs de-duplicate and follow $APPIMAGE; the tools
    # check needs Config_N64_US.xml and ZAPD_MM. Leg B arms when
    # OTRExporter/mm.z64 is staged and prints its own SKIP line otherwise, so the
    # row never skips as a whole. src/common/tests/test_mm_extract.c.
    redship_add_test(NAME MmExtract COMMAND redship --test mm-extract)
    # #1590: ROM-free source lock for the non-Windows file-picker availability
    # guard in both extractors and the OoT CallZapd extractFailed wiring and
    # "Extraction Failed" popup in OTRGlobals.cpp::RunExtract. Default redship
    # tier; src/common/tests/test_extractor_picker_guard.c.
    redship_add_test(NAME ExtractorPickerGuard COMMAND redship --test extractor-picker-guard)

    # #1752 / #1735: ROM-free round-trip of newly wired OoT savestate plain-data
    # blocks (Barinade/Bongo/Morpha statics, OoT_sEffectContext, z_player statics,
    # AudioOcarina statics, and transition actor IDs + live numActors clamp).
    # Body in games/oot/soh/oot_savestate_roundtrip_test.cpp.
    redship_add_test(NAME OoTSaveStateRoundtrip COMMAND redship --test oot-savestate-roundtrip)

    # #1600 step 3: Majora's Mask's host contract over every check id. Each row of
    # the check table is FLAG, POT, ACTOR or GIVE_DIRECT (literal counts); every
    # flagless type has an arming file and hook (read from source); every FLAG and
    # POT check holding an OoT item through the real placement store arms through
    # its real hook, delivers exactly one crossing and consumes a re-arm silently.
    # ROM-free, generates nothing (games/mm/2s2h/mm_host_contract_sweep_test.cpp,
    # src/common/tests/test_mm_host_contract.c).
    redship_add_test(NAME MmHostContractSweep COMMAND redship --test mm-host-contract-sweep)
    # #1600 step 5, delivered means spent: a foreign host that delivered its
    # crossing is never offered again by a respawn gate (pots, crates, barrels,
    # snowballs, grass, trees, hives, butterflies, freestanding items, the Treasure
    # Chest Shop), read from source first; then the real hooks on side actors in six
    # states, native checks exactly as before, and the cow, owl, fairy and song
    # arming hooks. ROM-free, generates nothing
    # (games/mm/2s2h/mm_host_actor_arming_test.cpp, src/common/tests/test_mm_host_contract.c).
    redship_add_test(NAME MmHostActorArming COMMAND redship --test mm-host-actor-arming)
    # #1600 step 6: every MM check carries one host reason (Rando::Foreign::
    # HostReason). The predicate before the reasons, restated, answers the same
    # for every id in every state it read; rows per reason, the HOST_OK rows and
    # the song rows are frozen; a made-up type is DENY_UNCLASSIFIED; every row
    # that can host is in a class the step 3 sweep covers. ROM-free, generates
    # nothing (games/mm/2s2h/mm_host_contract_sweep_test.cpp,
    # src/common/tests/test_mm_host_contract.c).
    redship_add_test(NAME MmHostReasons COMMAND redship --test mm-host-reasons)
    # #1600 step 7: an MM world pickup (pot, grass, crate, barrel, snowball, tree,
    # hive, butterfly, freestanding item, token, stray fairy, heart container) that
    # hosts an OoT item draws that item through Rando::ActorBehavior::DrawCheckItem,
    # never the junk cover (read from source first, then the real draws), and is
    # dressed by it under Chest Size & Texture Matches Contents. ROM-free,
    # generates nothing (games/mm/2s2h/mm_world_pickup_draw_test.cpp,
    # src/common/tests/test_mm_host_contract.c).
    redship_add_test(NAME MmWorldPickupDraw COMMAND redship --test mm-world-pickup-draw)

    # #1600 step 4 (Ocarina of Time): the host contract, swept over every check of
    # the static location table: rcToRandomizerInf and the arming handlers find
    # every check back from its own flag, and its findings are literals. ROM-free;
    # rando tier for the bring-up the flag handlers need (OTRGlobals' randomizer
    # context answers which dungeons are Master Quest).
    # games/oot/soh/oot_host_contract_sweep_test.cpp. Runs in under a
    # second (local gate, 2026-12-16); TIMEOUT 300 is a ceiling, not the budget.
    redship_add_test(NAME OoTHostContractSweep COMMAND redship --test oot-host-contract-sweep
        LABEL rando
        TIMEOUT 300
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # #1600 step 6 (Ocarina of Time): the host predicate is "accepted unless a
    # reason denies it"; its reason table answers as the predicate did before,
    # for every id in every option state it read, and its counts are literals.
    # ROM-free; rando tier for OoTHostContractSweep's bring-up (OTRGlobals'
    # randomizer context holds the options). Body at the end of
    # games/oot/soh/oot_host_contract_sweep_test.cpp.
    redship_add_test(NAME OoTHostReasons COMMAND redship --test oot-host-reasons
        LABEL rando
        ENVIRONMENT "SDL_AUDIODRIVER=dummy;RSBS_DISABLE_OTR_INIT=1")

    # ========================================================================
    # Integration tests (requires display - use Xvfb in CI)
    # These tests actually boot the games and verify boot completion
    # ========================================================================
    redship_add_test(NAME IntBootOoT COMMAND redship --integration-test int-boot-oot
        LABEL integration TIMEOUT ${REDSHIP_INTEGRATION_TEST_TIMEOUT})
    redship_add_test(NAME IntBootMM COMMAND redship --integration-test int-boot-mm
        LABEL integration TIMEOUT ${REDSHIP_INTEGRATION_TEST_TIMEOUT})
    redship_add_test(NAME IntSwitchOoTHmsToMm
        COMMAND redship --integration-test int-switch-oot-hms-to-mm
        LABEL integration TIMEOUT ${REDSHIP_INTEGRATION_TEST_TIMEOUT})
    redship_add_test(NAME IntSwitchMmClockTownSouthToOoT
        COMMAND redship --integration-test int-switch-mm-clocktown-south-to-oot
        LABEL integration TIMEOUT ${REDSHIP_INTEGRATION_TEST_TIMEOUT})
    redship_add_test(NAME IntArchiveHotswapCycle
        COMMAND redship --integration-test int-archive-hotswap-cycle
        LABEL integration TIMEOUT ${REDSHIP_INTEGRATION_TEST_TIMEOUT})
    # #981: T1's crossing and back. Each game is served its own gOctorokSkel (OoT
    # 37 limbs, MM 15) and staff text (SOH::Text, S2H::TextMM with MM's credit
    # ids), and OoT gets back the very objects it had before it left. #1040 R2:
    # OoT patches a display list both archives carry before it leaves, MM
    # unpatches the same name under its own owner and keeps its copy cached and
    # untouched, and OoT's own unpatch on return still restores its original (the
    # per-owner gfx-patch registry, games/oot/soh/ResourceManagerHelpers.cpp).
    redship_add_test(NAME IntResourceCacheOwner
        COMMAND redship --integration-test int-resource-cache-owner
        LABEL integration TIMEOUT ${REDSHIP_INTEGRATION_TEST_TIMEOUT})
    # #806 on the real boot path: with the staged redship-oot.o2r replaced by an
    # unstamped zip and redship-mm.o2r removed, an OoT boot must regenerate both
    # (Combo_EnsureCuratedArchives, rsbs/src/main.cpp) BEFORE it mounts the
    # curated half, and a second boot must find them up to date. Deleting the
    # boot call, or moving it after Combo_MountCuratedArchive, turns it red.
    # The staged halves are set aside and restored. Two boots, hence two walls.
    # CMake/CheckCuratedBootRegen.cmake.
    math(EXPR _curated_boot_row_timeout "2 * ${REDSHIP_INTEGRATION_TEST_TIMEOUT} + 10")
    math(EXPR _curated_boot_run_timeout "${REDSHIP_INTEGRATION_TEST_TIMEOUT} - 5")
    redship_add_test(NAME IntCuratedArchiveBootRegen
        COMMAND ${CMAKE_COMMAND}
                -DREDSHIP_EXE=$<TARGET_FILE:redship>
                -DWORK_DIR=${CMAKE_BINARY_DIR}
                -DMODE=int-boot-oot
                -DRUN_TIMEOUT=${_curated_boot_run_timeout}
                -P ${CMAKE_CURRENT_LIST_DIR}/CheckCuratedBootRegen.cmake
        LABEL integration TIMEOUT ${_curated_boot_row_timeout})

    # #954: a crossing refused because one of MM's archives is missing must leave
    # OoT running. Each row sets one archive aside (restored pass or fail) and
    # runs int-crossing-refused: from live gameplay on the debug save, walk into
    # the Happy Mask Shop door, which must be refused while OoT is still in its
    # frame loop (Link plays on outside it, OoT_Game_Run entered once); then a
    # raw switch request that leaves the loop, which main must refuse and answer
    # by re-entering OoT through its suspend/resume contract. Before #954 the
    # door left the loop and main re-ran OoT's Main() on the retired gamestate:
    # an access violation in OoT_GameState_SetFrameBuffer. RUN_SERIAL because
    # the archive is missing from the build directory while the row runs.
    #
    # IntCrossingRefusedNoOoTArchive is the same gate from the other side: with
    # oot.o2r aside MM boots first (int-crossing-refused-mm), loads its debug
    # save outside the Clock Tower and walks into the door, which must be
    # refused while MM is still in its frame loop (z_play.c loads the 0xD800
    # Combo_CheckEntranceSwitch hands back; MM_Game_Run entered once); then the
    # raw switch request, after which MM must come back through suspend/resume
    # with its save. After each refusal both drivers also assert the resource
    # cache owner is still the booted game's 0 (#1040 R3: a refused switch never
    # reaches ApplyResourceCacheOwner, and --game mm boots MM at owner 0).
    # Each row also asserts the door's own refusal line, which only
    # Combo_CheckEntranceSwitch prints.
    #
    # CMake/CheckCrossingRefused.cmake; the drivers are in
    # games/oot/soh/GameExports_SingleExe.cpp and games/mm/2s2h/GameExports_SingleExe.cpp.
    math(EXPR _crossing_refused_run_timeout "${REDSHIP_INTEGRATION_TEST_TIMEOUT} - 5")
    foreach(_refusal
            "IntCrossingRefusedNoMMArchive|int-crossing-refused|mm.o2r|=== Majora's Mask archive missing ===|[COMBO] Crossing (oot) to mm refused"
            "IntCrossingRefusedNoPortArchive|int-crossing-refused|2ship.o2r|=== Majora's Mask port archive missing ===|[COMBO] Crossing (oot) to mm refused"
            "IntCrossingRefusedNoOoTArchive|int-crossing-refused-mm|oot.o2r|=== Ocarina of Time archive missing ===|[COMBO] Crossing (mm) to oot refused")
        string(REPLACE "|" ";" _refusal_fields "${_refusal}")
        list(GET _refusal_fields 0 _refusal_name)
        list(GET _refusal_fields 1 _refusal_mode)
        list(GET _refusal_fields 2 _refusal_hide)
        list(GET _refusal_fields 3 _refusal_report)
        list(GET _refusal_fields 4 _refusal_line)
        redship_add_test(NAME ${_refusal_name}
            COMMAND ${CMAKE_COMMAND}
                    -DREDSHIP_EXE=$<TARGET_FILE:redship>
                    -DWORK_DIR=${CMAKE_BINARY_DIR}
                    -DMODE=${_refusal_mode}
                    -DHIDE=${_refusal_hide}
                    "-DEXPECT_REPORT=${_refusal_report}"
                    "-DEXPECT_REFUSAL=${_refusal_line}"
                    -DRUN_TIMEOUT=${_crossing_refused_run_timeout}
                    -P ${CMAKE_CURRENT_LIST_DIR}/CheckCrossingRefused.cmake
            LABEL integration TIMEOUT ${REDSHIP_INTEGRATION_TEST_TIMEOUT})
        set_tests_properties(${_refusal_name} PROPERTIES RUN_SERIAL TRUE)
    endforeach()
    redship_test_exempt(int-crossing-refused
        "Driven by the IntCrossingRefusedNoMMArchive/NoPortArchive rows (cmake -P CheckCrossingRefused.cmake), which the \
manifest records as meta rows: each sets one of MM's archives aside first. A plain --integration-test row with every \
archive staged has no crossing to refuse (#954).")
    redship_test_exempt(int-crossing-refused-mm
        "Driven by the IntCrossingRefusedNoOoTArchive row (cmake -P CheckCrossingRefused.cmake), which the manifest \
records as a meta row: it sets oot.o2r aside first. A plain --integration-test row with every archive staged has no \
crossing to refuse (#954).")

    # #793: the wall-clock watchdog thread (src/common/integration_test_hooks.cpp).
    # Each row wedges a real run with RSBS_INT_WEDGE (a 600 s sleep with no frame
    # completing) at one of the three places the per-frame watchdogs cannot see:
    # inside an OoT frame, inside main's OoT->MM hand-off, inside an MM frame.
    # The row passes only when the watchdog names that stage AND ends the run with
    # INT_WATCHDOG_EXIT_CODE (3): CMake/CheckIntWatchdogExit.cmake asserts both,
    # because a PASS_REGULAR_EXPRESSION alone would ignore the exit code and a
    # watchdog exiting 0 would turn a real wedge in a plain row into a pass.
    # Without the thread the run reaches the CTest wall (the red half).
    math(EXPR _int_watchdog_run_timeout "${REDSHIP_INTEGRATION_TEST_TIMEOUT} - 10")
    foreach(_wedge
            "IntWatchdogWedgeOoTFrame|int-switch-oot-hms-to-mm|OoT frame|RSBS_INT_WEDGE=oot;RSBS_INT_WEDGE_FRAME=10"
            "IntWatchdogWedgeHandoff|int-switch-oot-hms-to-mm|hand-off to MM|RSBS_INT_WEDGE=handoff"
            "IntWatchdogWedgeMMFrame|int-boot-mm|MM frame|RSBS_INT_WEDGE=mm;RSBS_INT_WEDGE_FRAME=5")
        string(REPLACE "|" ";" _wedge_fields "${_wedge}")
        list(GET _wedge_fields 0 _wedge_name)
        list(GET _wedge_fields 1 _wedge_mode)
        list(GET _wedge_fields 2 _wedge_stage)
        list(SUBLIST _wedge_fields 3 -1 _wedge_env)
        redship_add_test(NAME ${_wedge_name}
            COMMAND ${CMAKE_COMMAND}
                    -DREDSHIP_EXE=$<TARGET_FILE:redship>
                    -DWORK_DIR=${CMAKE_BINARY_DIR}
                    -DMODE=${_wedge_mode}
                    "-DEXPECT_STAGE=${_wedge_stage}"
                    -DEXPECT_RC=3
                    -DRUN_TIMEOUT=${_int_watchdog_run_timeout}
                    -P ${CMAKE_CURRENT_LIST_DIR}/CheckIntWatchdogExit.cmake
            LABEL integration TIMEOUT ${REDSHIP_INTEGRATION_TEST_TIMEOUT}
            ENVIRONMENT ${_wedge_env} "RSBS_INT_WATCHDOG_SECS=15")
    endforeach()

    # Gameplay round-trip crash repro (docs/ci-gameplay-repro-postmortem.md):
    # the programmatic version of the operator's manual repro — debug save,
    # live gameplay, production cross-game round trip (SaveContext
    # freeze/restore + the OoT resume leg where the 2026-07 crash class
    # detonated), post-return debug warp, and a door transition. Requires
    # oot.o2r/mm.o2r (ROM-derived) + a GL-capable display (Xvfb+llvmpipe in
    # CI). Scene/frame parameters come from RSBS_GP_* env vars, so a soak
    # matrix can sweep scenes without new CTest rows. The soak variant runs
    # three round trips before the warp.
    #
    # These two carry their own timeout knobs rather than the shared integration
    # value: the repro is far longer than a boot check, and the soak runs it
    # three times over. Both are cache variables (see above), so a slow runner
    # can be debugged by raising REDSHIP_GAMEPLAY_TEST_TIMEOUT /
    # REDSHIP_GAMEPLAY_SOAK_TIMEOUT instead of editing these rows (#376 item 5).
    redship_add_test(NAME IntGameplayRoundtrip
        COMMAND redship --integration-test int-gameplay-roundtrip
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT})
    # #843: the same round trip with the in-process frame capture on
    # (src/common/frame_capture.h). Frames 100 and 200 of each game are
    # inside one round trip. Measured (RSBS_CAPTURE_FRAMES=every:10, three runs,
    # identical frame by frame): MM's leg ends between its frames 270 and 279
    # (frames 1-149 are the Dawn of the First Day card and the scene load,
    # 150 on are South Clock Town), so MM frame 200 has a margin of about 70
    # frames; OoT reaches past frame 540. A shorter MM load than this would
    # fail the row with "no mm frame 200". The frames are written to
    # build-cmake/frame-capture/<game>-frame-<n>.png, and the PASS requires all
    # four on disk, at least one per game not uniform (RSBS_CAPTURE_VERIFY).
    # Without the capture no file is written and the run fails at its PASS.
    redship_add_test(NAME IntGameplayRoundtripCapture
        COMMAND redship --integration-test int-gameplay-roundtrip
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT}
        ENVIRONMENT "RSBS_CAPTURE_FRAMES=100,200" "RSBS_CAPTURE_OUT=${CMAKE_BINARY_DIR}/frame-capture"
                    "RSBS_CAPTURE_VERIFY=1")
    redship_add_test(NAME IntGameplayRoundtripSoak
        COMMAND redship --integration-test int-gameplay-roundtrip
        LABEL integration-soak
        TIMEOUT ${REDSHIP_GAMEPLAY_SOAK_TIMEOUT}
        ENVIRONMENT "RSBS_GP_CYCLES=3")

    # #1069: the moon falls on a live MM session whose frozen Moon Crash Behavior
    # is New Cycle (OoTMM's moonCrash 'cycle', which the Shared Song of Time rule
    # forces; since #1671 the half is authored from a cleared key, so the row
    # proves New Cycle is the default). MM boots on its debug save outside the
    # Clock Tower, the crash runs
    # the real Interface_StartMoonCrash, and since #1789 (as OoTMM) New Cycle skips
    # the crash and Fire Wall cutscenes: Play_Init resets the save at the moon's
    # fall, so a frame in Termina Field or SCENE_SPOT00 is a FAIL, the skip's and
    # the reset's lines must each be logged once, and the first scene after the
    # fade is the Clock Tower interior (0xC030, an unpaired session). That scene
    # must be a NEW cycle (one more three-day reset, the cycle's Deku
    # record cleared) at the Dawn of the First Day with the mask, the bottle and
    # the song kept. Red under Last Save: a debug session has no commit, so that
    # path restarts the clock and keeps the bytes but counts no reset. Same
    # ROM/display needs and timeout as the round trip.
    redship_add_test(NAME IntMoonCrashCycle
        COMMAND redship --integration-test int-mm-moon-crash-cycle
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT})

    # The FIRST CROSSING OF A PAIRED FILE with the archives mounted, in one
    # process (hop 6 of the playtest path, which no row ran before: the rows
    # above cross with a vanilla debug save, and ComboCreationEvent /
    # MMPairSwitchEntry run creation and arrival with RSBS_DISABLE_OTR_INIT=1).
    # The gameplay round trip's paired variant: generate the pinned world
    # (RSBSSINGLEBAG1) on the shipped defaults, create file 3 through OoT's own
    # new-file seam (the production creation event), load it back as the file
    # select does, walk into MM through the Happy Mask Shop, and assert on the
    # REAL arrival: the "[MM] pairing:" stderr lines (profile match, HYDRATED
    # with the crossing store's counts), the pairing, the crossing store, and no
    # refusal line or toast; then back to OoT, restored and not regenerated.
    # RSBS_PFC_SKIP_CREATION=1 is the red half (debug save, no creation: fails on
    # skipped-because-no-paired-oot-world). Same ROM/display needs as the round
    # trip, so hosted CI cannot run it (workflow_dispatch only, like its
    # siblings). games/oot/soh/GameExports_SingleExe.cpp (boot, return leg),
    # games/mm/2s2h/GameExports_SingleExe.cpp (arrival).
    redship_add_test(NAME IntPairedFirstCrossing
        COMMAND redship --integration-test int-paired-first-crossing
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT})
    # #804: the same crossing after the player CHANGED SETTINGS between the
    # creation and the load (RSBS_PFC_DIVERGE=1): back at the title screen one MM
    # option, one MM trick and one Cross-Game Rule move; the load must put the
    # file's values back and toast it (#781, PR #787); then MM boots for real and
    # its arrival must match the profile AND the combo rules, with the keys still
    # holding the file's values. PairedLoadRestore calls the gate directly and
    # never boots MM; this is the row where a boot-time registrar re-applying the
    # player's pre-load value after the restore would show.
    # RSBS_PFC_MM_BOOT_WRITE_PROBE=1 is that control (an IS_RANDO registrar
    # writes the pre-load MM option value back during MM's boot: this row's
    # arrival is REFUSED, while IntPairedFirstCrossing, which has no pre-load
    # value, stays green). RSBS_PFC_SUPPRESS_MM_RESTORE=1 is the second control
    # (the load's MM restore undoes itself: the post-load key check fails). The
    # three keys are cleared when the verdict is taken.
    redship_add_test(NAME IntPairedFirstCrossingDiverged
        COMMAND redship --integration-test int-paired-first-crossing
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT}
        ENVIRONMENT "RSBS_PFC_DIVERGE=1")
    # #888 (the lock #885 asked for): the same paired file making TWO round
    # trips, so the SECOND MM arrival is checked too. It must carry the MM half
    # the first departure froze, not the creation-frozen half again: the drive
    # arms an MM-local continuity sentinel (saveInfo.dekuPlaygroundHighScores[0],
    # which no shared resource, pickup or arrival apply writes) at the first
    # departure and asserts it at the second arrival. Rupees cannot carry that
    # sentinel on a paired file: they are a shared resource, the base wallet
    # (99) clamps a value above it, and the world's own pickups move them.
    redship_add_test(NAME IntPairedFirstCrossingTwoCycles
        COMMAND redship --integration-test int-paired-first-crossing
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT}
        ENVIRONMENT "RSBS_GP_CYCLES=2")
    # #1055: the same creation with a spoiler of the same seed and another
    # identity (comboSettingsHash flipped: what an older build leaves behind)
    # planted at Randomizer/<seed>.json after the drive clears the pair's
    # spoilers. The planted file must stay as it was, the creation's spoiler must
    # land at Randomizer/<seed>-<fingerprint>.json with gGeneral.SpoilerLog naming
    # it, and the run must settle with no refusal line.
    redship_add_test(NAME IntPairedFirstCrossingForeignSpoiler
        COMMAND redship --integration-test int-paired-first-crossing
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT}
        ENVIRONMENT "RSBS_PFC_PLANT_FOREIGN_SPOILER=1")
    # #952: the same creation, then the REAL file select opens file 3 (A on the
    # file, as a player opens it) instead of loading it. On the confirm screen
    # the file's five seed icons must have the pair's fingerprint and the build
    # drawn beside them (the text the draw recorded is the created file's
    # comboSettingsHash over the short commit), and the frame is captured as
    # <build>/frame-capture/file-select-paired-identity.png for review. Same
    # ROM/display needs as its siblings. games/oot/soh/oot_file_select_identity_shot.cpp.
    redship_add_test(NAME IntPairedFileSelectIdentity
        COMMAND redship --integration-test int-paired-first-crossing
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT}
        ENVIRONMENT "RSBS_PFC_FILE_SELECT_SHOT=1" "RSBS_CAPTURE_OUT=${CMAKE_BINARY_DIR}/frame-capture")
    # #1542 S3: THE SHARED SONG POOL'S CROSSINGS, delivered live. The same paired
    # creation (the shipped defaults arm the pool, so RSBSSINGLEBAG1's song checks
    # hold either game's songs) with a longer play window per phase. Decision A's
    # two hosts are pinned through the debug-seed seam (PfcSongHostPin, the
    # DebugSeedForcedPlacements row's Combo_Logic_TestSetForcedPlacements), so each
    # run drives the same host whatever the seed made a crossing.
    # IntSongHostOoT (RSBS_PFC_SONG_HOST=oot): MM's Sonata of Awakening on OoT's
    # Song of Time check (a transition trigger); in the first OoT leg its
    # collection flag is set as its scene sets it; the RC-queue drain's foreign
    # branch must record exactly one MM-bound item and the check must read
    # collected, and a second trigger records nothing. IntSongHostMM
    # (RSBS_PFC_SONG_HOST=mm): OoT's Zelda's Lullaby on MM's starting Song of
    # Healing (armed at creation); CheckQueue's foreign branch must deliver it
    # once, and a re-arm (a later cycle, a re-entry) must be consumed by the
    # delivered-song-host guard with no second record and no get-item event or
    # textbox (the only thing that tells the guard from its absence: the record is
    # refused either way). The drive waits for the delivery (the arrival pays out
    # the Deku Mask's starting check first, so it lands near frame 170), then for
    # its presentation to end, then arms the check again and watches 60 frames,
    # hence the 600-frame window. Covered by trace only: the
    # other 21 song checks' own give paths, each song scene's own cutscene and
    # progression with a crossing on it, OoT's grant of the Lullaby after the
    # crossing back, and a live three-day reset (the ROM-free MMSongHostGuard row
    # drives the real headless one).
    redship_add_test(NAME IntSongHostOoT
        COMMAND redship --integration-test int-paired-first-crossing
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT}
        ENVIRONMENT "RSBS_PFC_SONG_HOST=oot" "RSBS_GP_FRAMES=500")
    redship_add_test(NAME IntSongHostMM
        COMMAND redship --integration-test int-paired-first-crossing
        LABEL integration
        TIMEOUT ${REDSHIP_GAMEPLAY_TEST_TIMEOUT}
        ENVIRONMENT "RSBS_PFC_SONG_HOST=mm" "RSBS_GP_FRAMES=600")
    # #1169 XW6: OoT's Song of Soaring crossing to a Termina owl, driven for real.
    # The paired first crossing with the songSoaringOot rule on through its key
    # and the production mask (offered since XW12, no test seam; never a stored
    # setting) and Shuffle Songs set to Anywhere in memory (the row's world was
    # authored before #1542, when 13 songs did not fit OoT's 12 song spots; under
    # Song Locations they now share the 23 song checks of both games, and only
    # Dungeon Rewards keeps the 12-spot limit); both are put back at the verdict. The notes are played
    # through SoH's emulated buttons (the controller input both the ocarina and
    # the message system read), so the message system's Soaring arms run for real.
    # First OoT leg: an adult's notes match nothing, the creation shadow (day 0, no
    # owl) shows the no-statues text, the Windmill (warp-song restriction 3)
    # refuses with 0x88C; each refusal ends in OCARINA_MODE_04 with nothing armed.
    # The MM leg activates the Clock Town and swamp owls, clears Woodfall and makes
    # the half an owl save with a pause-save entrance. Return leg (#1169 XW8):
    # XW6's text chooser, now the owl map's fallback, opens with the map's assets
    # forced absent and is cancelled with B (its only live leg: its crossing path
    # is covered by XW6's anchors and the shared Depart alone); then the owl map
    # opens (pause state 0x101, the roll-in, SELECT on Clock Town over exactly the
    # frozen owls) and B closes it through 0x112, 0x12 and 0x13 with
    # OCARINA_MODE_04 and the HUD back; then D-right, A, No, B (the HUD again);
    # then D-right, A, OK soars; MM must land at the CLEARED swamp's owl
    # (0x0CA0), not the pause-save spot, with the one-shot target spent. The first
    # OoT leg also checks every asset the map draws is mounted before MM ever
    # ran. The map legs are driven from the frame start (the map freezes the
    # world). games/oot/soh/GameExports_SingleExe.cpp (the OoT
    # legs), games/mm/2s2h/GameExports_SingleExe.cpp (the MM leg and the arrival).
    # Longer than its siblings: two more scene loads and seven songs. The first OoT
    # phase holds the paired drive's frames plus three ocarina legs and a Windmill
    # round trip, so the per-phase watchdog budget is doubled too (ceiling 4 x 120 s,
    # under the row's TIMEOUT). The world is the paired seed with two settings
    # moved, so a red on the inherited stone-hint or chest checks is a fixture
    # failure (its line says "soaring world"), not a Soaring leg. Not locked here:
    # the cancel arm's own OCARINA_MODE_04 write and the no-statues gate (the
    # vanilla close and the chooser's fallback do the same), and the day-0 gate
    # apart from the zero-owl case (the ROM-free SoaringOwlTable row has it).
    math(EXPR REDSHIP_SOARING_TO_OWL_TIMEOUT "${REDSHIP_GAMEPLAY_TEST_TIMEOUT} * 2")
    redship_add_test(NAME IntSoaringToOwl
        COMMAND redship --integration-test int-soaring-to-owl
        LABEL integration
        TIMEOUT ${REDSHIP_SOARING_TO_OWL_TIMEOUT}
        ENVIRONMENT "RSBS_GP_WATCHDOG_SECS=120")
    # #1635 step 7: a foreign hold survives a REAL quit, in one running process.
    # The ROM-free rows ForeignHoldSurvivesQuitOoT/MM call the product's functions
    # by hand; this row proves the wiring. The paired first crossing with MM's Lens
    # of Truth and Pictograph Box pinned on Mido's two chests (the debug-seed seam,
    # because the world's own placements are not predictable). After the first
    # leg's frames the first chest's flag is set where leaving Mido's House leaves
    # it and the real scene-flag hook queues it; in the same frame the player quits
    # through the console's `reset` (the Menu's Reset button and Ctrl+R): OnExitGame
    # stages the exit snapshot and commits. The title skips to the file select with
    # the product's Boot Sequence function, and A on file 3, A on Yes loads it
    # through FileChoose_LoadGame: OnLoadGame's queue reset must hand the host back
    # (OoT_Rando_Foreign_RestoreHolds), still pending, and the real drain must give
    # it once and clear the bit. Then the second chest is opened in Mido's House
    # (live flag only), recorded, and the player quits there without saving; after
    # the second reload it must come back open, nothing is pending or handed back,
    # and nothing is recorded again. Back in the Market, the stock crossing and
    # return run; Majora's Mask must have redeemed each item exactly once. Shortcuts
    # (no chest animation, the pin, the queue window instead of a full-outbox hold)
    # are named in games/oot/soh/oot_int_foreign_hold_quit_drive.cpp with the
    # mutation that turns each check red. Every stage prints one [FHQ] line and
    # has a frame budget; the title and file-select legs make no OoT gameplay
    # frames, so they sit under the doubled per-phase watchdog like Soaring's legs.
    redship_add_test(NAME IntForeignHoldQuit
        COMMAND redship --integration-test int-foreign-hold-quit
        LABEL integration
        TIMEOUT ${REDSHIP_SOARING_TO_OWL_TIMEOUT}
        ENVIRONMENT "RSBS_GP_WATCHDOG_SECS=120")
    # #1169 XW13: the other direction, driven for real. The paired first crossing
    # with MM's Minuet of Forest rule on through its key and the production mask
    # (no test seam: the row is the proof that exposed the six MM rules) and
    # Shuffle Songs on Anywhere, both in memory and put back at the verdict. In
    # South Clock Town the MM drive (games/mm/2s2h/mm_int_warp_song_drive.cpp)
    # waits for the arrival's starting-check payouts to drain, equips the Ocarina
    # of Time on C-down, and plays the Minuet through MM's test input seam
    # (padmgr.c, MMWarpDriveSeam): MM's real matcher, "You played", the warp
    # prompt, OK, then En_Test7 (or Player's plain fade) arms the one-shot target
    # (MM, this entrance, OoT, Minuet's pad, the warp-song kind), seen live. The
    # return leg is OoT's arrival as a child at the record's destination (the
    # unshuffled pad 0x0600, Sacred Forest Meadow, derived, never a literal),
    # restored, with the switch spent and the song still owned, plus every paired
    # return check but the Market entrance and the door count. Every wait has a
    # deadline and prints one dump line naming the state. Not covered live: the
    # adult refusal (MMWarpSongDeparture D5/D6b lock it against OoT's real
    # layout), a shuffled record, and the other five songs. RSBS_GP_FRAMES=300 so
    # the payouts are usually over when the drive starts (MM watchdog 4800 frames).
    redship_add_test(NAME IntMMWarpSongMinuet
        COMMAND redship --integration-test int-mm-warp-song-minuet
        LABEL integration
        TIMEOUT ${REDSHIP_SOARING_TO_OWL_TIMEOUT}
        ENVIRONMENT "RSBS_GP_WATCHDOG_SECS=120" "RSBS_GP_FRAMES=300")
    # #1671 lane B2: Majora's Mask's Shuffle Ocarina, live. The paired first
    # crossing with gRando.Options.RO_SHUFFLE_OCARINA=1 and Moon Crash Behavior on
    # Last Save (gRando.Options.MoonCrash=0), both in memory and put back at the
    # verdict, so the New Cycle the crash must take can only come from the
    # option's force (MM_Rando_FrozenMoonCrash), never from the frozen byte. At
    # the first MM arrival: the start list is the Song of Time alone, SLOT_OCARINA
    # is empty, the Song of Time is held, R_TIME_SPEED and the scene's time speed
    # are not the first cycle's 5 (B0's VB_FASTER_FIRST_CYCLE dispatch), the
    # Termina Field gate does not empty the field, and the frozen moon crash is
    # New Cycle over a Last Save byte. The MM drive
    # (games/mm/2s2h/mm_int_shuffle_ocarina_drive.cpp) waits for the payouts,
    # moves the file to Day 3 23:54 in North Clock Town and watches midnight pass
    # with no festival warp (B0's VB_CLOCK_TOWER_OPENING_CONSIDER_THIS_FIRST_CYCLE
    # registrant), then sets the clock to 5:58 and lets the three-day clock
    # actor drop the moon at 6:00; since #1789 New Cycle skips the crash and Fire
    # Wall cutscenes (a frame in either scene is a FAIL), and the first scene after
    # the white fade must be South Clock Town at 0xD800 and a new cycle (one more
    # three-day reset, the cycle's Deku record cleared, the "New Cycle" reset line
    # and the #1789 skip line each logged once)
    # at the Dawn of the First Day with the fixture items, the Song of Time and
    # the Last Save byte kept, still without the ocarina and still not on the
    # fast clock. The run ends there, in MM, and a pass erases file 3. Not driven:
    # a song-teaching NPC without the ocarina and finding the ocarina (playtest
    # steps in docs/playtest-2026-09.md). The budgets are the Minuet rows'.
    redship_add_test(NAME IntMMShuffleOcarina
        COMMAND redship --integration-test int-mm-shuffle-ocarina
        LABEL integration
        TIMEOUT ${REDSHIP_SOARING_TO_OWL_TIMEOUT}
        ENVIRONMENT "RSBS_GP_WATCHDOG_SECS=120" "RSBS_GP_FRAMES=300")
    # #1169 XW14: the same row with the Shared Minuet of Forest on too, through
    # its key and the production mask (no test seam: the row is the proof that
    # offered the seven shared rules). OoT is given its own
    # Minuet before the Happy Mask Shop door through its registered family member,
    # and the MM drive gives MM nothing: at PREPARE it requires the Minuet in MM's
    # arrival apply's give record (Combo_SharedFamilies2GivenAtLastApply), which no
    # starting-check payout writes, then in the family word and MM's ownership
    # byte. Everything after is the unshared row's, plus OoT's own Minuet still
    # held at the arrival. The same budget: one give fewer. A watchdog exit or a
    # crash skips the verdict-time cleanup, so the config keeps this row's keys
    # (now gCombo.Rando.SharedSongMinuet too) and the next paired row refuses it at
    # its shipped-defaults check; clear them from the staged config by hand.
    redship_add_test(NAME IntMMWarpSongMinuetShared
        COMMAND redship --integration-test int-mm-warp-song-minuet-shared
        LABEL integration
        TIMEOUT ${REDSHIP_SOARING_TO_OWL_TIMEOUT}
        ENVIRONMENT "RSBS_GP_WATCHDOG_SECS=120" "RSBS_GP_FRAMES=300")
    # #1587, the in-game rows of stages T (#1808) and A (#1810): the unshared
    # Minuet row with the Shared Sun's Song and the Shared Saria's Song frozen on
    # (their keys in memory, put back at the verdict; the production mask, no reveal,
    # since #1587 stage C). OoT
    # is given its own two songs before the Happy Mask Shop door; at PREPARE MM's
    # arrival apply must have given both (the give record), MM's own rows are
    # forced on (Foreign.cpp step 2d) and SariasSongHint registered. The drive
    # then plays the Sun's Song: matched, the played text 0x004B in 0x1B78's box
    # with stage T's bytes (0x1B7D never seen), SPEED_TIME with R_TIME_SPEED 400,
    # the clock past 18:00 and the speed put back; then Saria's Song: matched, no
    # 0x1B95, no restricted mode, still owned, and (stage S) the played text
    # 0x004B in 0x1B78's box with stage S's bytes (0x1B77 never seen), no 0x3E on
    # the fanfare player and 0x3E on BGM_SUB after the text closes; then the
    # Minuet, as the unshared row, and OoT must still hold both songs at the arrival.
    # Question 3 (blockSunsSong) is recorded only: a same-scene re-arm count, no
    # crossing inside it. One row for both songs: each costs a whole boot,
    # generation and creation. About 600 MM frames more than the Minuet row (two
    # more plays and a speed-up of about 100 frames), so the same 600 s timeout;
    # MM's frame watchdog gets 3600 frames more for this variant only. A crash
    # skips the cleanup: clear gCombo.Rando.SharedSongSun, SharedSongSarias and
    # this row's other keys from the staged config by hand, as for XW14.
    redship_add_test(NAME IntMMSharedSunSaria
        COMMAND redship --integration-test int-mm-shared-sun-saria
        LABEL integration
        TIMEOUT ${REDSHIP_SOARING_TO_OWL_TIMEOUT}
        ENVIRONMENT "RSBS_GP_WATCHDOG_SECS=120" "RSBS_GP_FRAMES=300")
    # #1055: every int-paired-first-crossing row generates the same pinned seed,
    # so they share Randomizer/<seed>.json, which each drive clears (and
    # IntPairedFirstCrossingForeignSpoiler plants into) between its generation
    # and its creation; they also all create save slot 3. One lock, so a
    # parallel ctest -j never interleaves two of them.
    set_tests_properties(IntPairedFirstCrossing IntPairedFirstCrossingDiverged IntPairedFirstCrossingTwoCycles
        IntPairedFirstCrossingForeignSpoiler IntPairedFileSelectIdentity IntSoaringToOwl IntForeignHoldQuit
        IntMMWarpSongMinuet IntMMShuffleOcarina IntMMWarpSongMinuetShared IntMMSharedSunSaria IntSongHostOoT
        IntSongHostMM PROPERTIES RESOURCE_LOCK rsbs_paired_first_crossing)

    # ========================================================================
    # #688 — THE ONE DOCUMENTED RE-PIN COMMAND.
    #
    #     cmake --build <build-dir> --target regen-golden-digests
    #
    # Regenerates every golden in `tests/golden/` from THIS binary, under exactly
    # the dispatch, the environment AND the archive-sensitivity its CTest row
    # checks it with — all three come from the REDSHIP_GOLDEN_DIGESTS table above,
    # so the row and the re-pin cannot disagree about any of them. The resulting
    # `git diff` of those files IS the review artifact, and a re-pin commit must
    # say which fields moved and why — docs/determinism-goldens.md.
    #
    # NOT part of `all`, and deliberately not a CTest row: re-pinning is an act
    # of authorship, and a target that regenerated goldens as a side effect of a
    # build would turn the oracle back into the no-op #688 was filed about.
    #
    # RUN IT WITH THE PORT ARCHIVES ONLY (soh.o2r / 2ship.o2r / redship-*.o2r) and
    # a GL-capable display; on a headless Linux box, under xvfb-run. Move oot.o2r
    # and mm.o2r out of the build directory first: a re-pin records one run, and
    # the archive-free environment is the one CI reproduces. Until #702 a golden
    # re-pinned with them mounted pinned a different world (they changed the OoT
    # settings string, see the table above) and every archive-free run went red;
    # since #702 the COMPARE rows prove the two environments agree, but the re-pin
    # still records the one CI can check.
    #
    # THAT IS NOW ENFORCED, NOT REQUESTED. The archive-sensitivity field is passed
    # through below, and CheckGoldenDigest REFUSES a REGEN of an archive-sensitive
    # golden while oot.o2r/mm.o2r are in WORK_DIR (the error names both paths). The
    # previous version of this block asked a human to remember instead, which was
    # the weakest possible defense for the most damaging mistake this target can
    # make: WORKING_DIRECTORY below is ${CMAKE_BINARY_DIR}, i.e. exactly the
    # ROM-staged tree the operator builds in, and the first symptom of a bad re-pin
    # is a red Linux leg on this PR and on every PR after it.
    #
    # TWO TARGETS, BECAUSE AN OVERRIDE NOBODY CAN REACH IS NOT AN OVERRIDE. The
    # refusal documents `-DALLOW_ROM_ARCHIVE_REGEN=ON` as the deliberate way out,
    # and for one PR that sentence stood in four places while the command line
    # generated here did not carry the variable at all: `cmake -P` has no cache and
    # imports no environment, so `cmake --build <dir> --target regen-golden-digests`
    # could not set it by any spelling. It is forwarded now, explicitly on both
    # targets — OFF on the normal one, ON on `regen-golden-digests-rom-mounted` —
    # and CheckGoldenDigest FATAL_ERRORs on a REGEN caller that leaves it undefined,
    # so the next caller that forgets finds out immediately. A target rather than a
    # cache entry: the override is then per-invocation and named at the point of
    # use, instead of a variable somebody sets once and forgets while every later
    # re-pin in that tree silently pins the ROM-mounted world.
    # ========================================================================
    set(REDSHIP_GOLDEN_REGEN_TARGETS
        "regen-golden-digests|OFF|Re-pinning the golden determinism digests in tests/golden/ (#688)"
        "regen-golden-digests-rom-mounted|ON|Re-pinning the golden determinism digests WITH the ROM archives mounted: pins a world hosted CI cannot reproduce (#688)"
    )
    foreach(_regen_spec IN LISTS REDSHIP_GOLDEN_REGEN_TARGETS)
        string(REPLACE "|" ";" _regen_fields "${_regen_spec}")
        list(GET _regen_fields 0 _regen_target)
        list(GET _regen_fields 1 _regen_allow_rom)
        list(GET _regen_fields 2 _regen_comment)
        add_custom_target(${_regen_target} COMMENT "${_regen_comment}")
        foreach(_golden_spec IN LISTS REDSHIP_GOLDEN_DIGESTS)
            string(REPLACE "|" ";" _golden_fields "${_golden_spec}")
            list(GET _golden_fields 1 _golden_name)
            list(GET _golden_fields 2 _golden_dispatch)
            list(GET _golden_fields 3 _golden_env_var)
            # Field 4 is read HERE too, not only by the CTest row above. Reading it
            # in one consumer and not the other is what let the regen target behave
            # identically for an archive-sensitive and an archive-insensitive golden
            # while this block claimed the table made that impossible.
            list(GET _golden_fields 4 _golden_archive_free_only)
            list(GET _golden_fields 5 _golden_extra_env)
            # #1600 step 7: field 6 is read HERE too, so a re-pin applies the same
            # REQUIRE_POSITIVE check its CTest row does.
            set(_golden_require_positive "")
            list(LENGTH _golden_fields _golden_field_count)
            if(_golden_field_count GREATER 6)
                list(GET _golden_fields 6 _golden_require_positive)
            endif()
            set(_golden_env "SDL_AUDIODRIVER=dummy" "RSBS_DISABLE_OTR_INIT=1")
            if(_golden_extra_env)
                # #982: several assignments, separated by '^' (as in the CTest loop).
                string(REPLACE "^" ";" _golden_extra_env "${_golden_extra_env}")
                list(APPEND _golden_env ${_golden_extra_env})
            endif()
            add_custom_command(TARGET ${_regen_target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E env ${_golden_env}
                        ${CMAKE_COMMAND}
                        -DREDSHIP_EXE=$<TARGET_FILE:redship>
                        -DWORK_DIR=${CMAKE_BINARY_DIR}
                        -DDISPATCH=${_golden_dispatch}
                        -DDIGEST_ENV=${_golden_env_var}
                        -DGOLDEN_DIR=${REDSHIP_GOLDEN_DIR}
                        -DGOLDEN_NAME=${_golden_name}
                        -DARCHIVE_FREE_ONLY=${_golden_archive_free_only}
                        -DALLOW_ROM_ARCHIVE_REGEN=${_regen_allow_rom}
                        -DREQUIRE_POSITIVE=${_golden_require_positive}
                        -DREGEN=ON
                        -P ${CMAKE_CURRENT_LIST_DIR}/CheckGoldenDigest.cmake
                # Explicit, because the binary resolves oot.o2r/mm.o2r/soh.o2r
                # relative to its working directory and a re-pin against a
                # half-staged directory would pin a world nobody can reproduce.
                WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
                VERBATIM)
        endforeach()
        add_dependencies(${_regen_target} redship)
    endforeach()

    # #1692: the slowest rando rows, by their serial seconds on the hosted Windows
    # runner (run 44165289141), so `ctest -j` starts them first instead of leaving
    # them as a one-row tail. Applied only with -DRSBS_TEST_COST=ON (CI sets it),
    # because CTest may order a serial run by COST too (see redship_test_cost).
    redship_test_cost(OoTChestSilverPaired 194)
    redship_test_cost(GoldenSeedsRoundBudget 193)
    redship_test_cost(ComboSingleBag 192)
    redship_test_cost(SongPoolAnywhereUnconfined 140)
    redship_test_cost(OoTWarpSongRecord 140)
    redship_test_cost(SongLocationsOverflowRefused 123)
    redship_test_cost(ComboLogicMonotonicity 92)
    redship_test_cost(ComboWarpSongWorld 89)
    # Must come after every redship_add_test()/redship_test_exempt() above —
    # writes the manifest TestRegistrationComplete reads.
    redship_finalize_tests(${CMAKE_BINARY_DIR}/redship-test-manifest.txt)
endif()

# ============================================================================
# AppImage packaging (Linux)
# ============================================================================

if(UNIX AND NOT APPLE)
    set_property(TARGET redship PROPERTY APPIMAGE_DESKTOP_FILE_TERMINAL YES)
    set_property(TARGET redship PROPERTY APPIMAGE_DESKTOP_FILE "${CMAKE_SOURCE_DIR}/scripts/linux/appimage/soh.desktop")
    set_property(TARGET redship PROPERTY APPIMAGE_ICON_FILE "${CMAKE_BINARY_DIR}/sohIcon.png")
endif()

# ============================================================================
# Installation
# ============================================================================

if("${CMAKE_SYSTEM_NAME}" STREQUAL "Darwin")
    # CPack's Bundle generator installs into <app>/Contents/Resources, so
    # ../MacOS is Contents/MacOS: the CFBundleExecutable that
    # rsbs/macosx/Info.plist.in names, and the file fixup_bundle starts from
    # (CMakeLists.txt, Darwin block).
    install(TARGETS redship RUNTIME DESTINATION ../MacOS COMPONENT ship)
else()
    install(TARGETS redship RUNTIME DESTINATION . COMPONENT ship)
endif()

message(STATUS "Single executable 'redship' will be built")
message(STATUS "Use --test option to run integration tests")
