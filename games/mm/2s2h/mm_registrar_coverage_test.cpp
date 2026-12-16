/**
 * @file mm_registrar_coverage_test.cpp
 * ROM-free, display-free lock for #516: MM's single-exe bring-up must actually
 * POPULATE the hook registries that BenPort.cpp's exclusion emptied.
 * CTest label "redship", row MMRegistrarCoverage in CMake/SingleExecutable.cmake,
 * dispatch "mm-registrar-coverage" in src/common/test_runner.cpp.
 *
 * WHAT WAS BROKEN (#516). games/mm/2s2h/BenPort.cpp is excluded from the single
 * exe (games/mm/CMakeLists.txt), and it was the SOLE caller of InitOTR's
 * registration sequence. 2ship_enh is a plain STATIC archive, so with no
 * inbound reference those TUs were link-elided outright: CustomItem::
 * RegisterHooks, S2H::CustomMessage::RegisterHooks, InitEnhancements (and
 * through it RegisterSavingEnhancements / RegisterAutosave) and
 * GfxPatcher_ApplyNecessaryAuthenticPatches were all 0-hit in redship.map.
 * Player-visible: every randomized custom item uncollectable, every rando/hint
 * textbox rendering vanilla message 0x004B, no owl-save persistence, no
 * autosave. The registrars have since been re-homed into MM_Rando_Init
 * (games/mm/2s2h/GameExports_SingleExe.cpp).
 *
 * WHY THIS ROW EXISTS ALONGSIDE THE CI SYMBOL GATE. .github/scripts/
 * check-registrar-elision.sh greps the linked binary for a per-symbol
 * allowlist. That proves the registrars LINKED. It cannot prove they RAN --
 * a call moved under a condition that is never true, or a once-guard that
 * latches before the call, both keep the symbol in the binary and leave every
 * registry as empty as full elision did. This row closes that gap the way the
 * script's own header recommends for ForeignItemsSingleExe.cpp: "ask the
 * running binary whether MM's pool actually registered. A dropped initializer
 * is a red test, not a subtle count."
 *
 * It is also the ONLY possible gate for RegisterAutosave. That symbol cannot
 * be allowlisted in the CI script: OoT ships a static RegisterAutosave
 * (games/oot/soh/Enhancements/QoL/Autosave.cpp:80), so a demangled-name grep
 * is satisfied by OoT's copy whether or not MM's ever links. Attribution by
 * name is impossible; attribution by REGISTRY CONTENT is exact, because
 * OnGameStateDrawFinish has exactly one registrant in the whole MM tree
 * (SavingEnhancements.cpp, inside RegisterAutosave's CVar-gated branch).
 * That closes #516's open question 1 without renaming upstream-tracked code.
 *
 * ATTRIBUTION -- why each probe names exactly one registrar.
 *   - BeforeMoonCrashSaveReset: sole registrant in all of games/mm is
 *     SavingEnhancements.cpp (RegisterSavingEnhancements). Non-empty => it ran.
 *   - OnGameStateDrawFinish:    sole registrant is SavingEnhancements.cpp
 *     (RegisterAutosave, CVar-gated). Non-empty => it ran.
 *   - OnOpenText[0x004B]:       sole registrant for that id is
 *     CustomMessage.cpp (CustomMessage::RegisterHooks).
 *   - ShouldActorInit[EN_ITEM00]: FOUR registrants exist -- CustomItem.cpp
 *     (unconditional) plus ChuDrops.cpp, JPGrottos.cpp (each CVar-gated) and
 *     Rando/ActorBehavior/EnItem00.cpp (IS_RANDO-gated). The two CVar-gated
 *     ones are forced OFF below, so a non-empty bucket can only be
 *     CustomItem's. Without that forcing this probe could pass on a default
 *     flip while CustomItem::RegisterHooks stayed dead -- the exact vacuity
 *     #516 is about. The IS_RANDO one cannot be forced from here without
 *     touching gSaveContext (MM's z64save.h carries no extern "C" guard, so a
 *     C++ TU that includes global.h at file scope cannot also take a C-linkage
 *     declaration of it), so it is caught rather than prevented: the bucket is
 *     asserted to hold EXACTLY ONE registrant, and a second one fails loudly as
 *     a precondition violation instead of silently propping up the probe.
 *
 * NON-VACUITY. Every probe asserts its registry is EMPTY before MM_Rando_Init
 * and non-empty after, so a registry populated by something else, or by an
 * earlier phase of the harness, cannot satisfy it. Verified red before green:
 * commenting out any one of the four calls in MM_Rando_Init fails this row at
 * that probe's own FAIL code, and re-adding it turns it green. The two Phase-3
 * probes below follow the same contract on their own state -- not run before,
 * run after (FAIL 8), patched-after-scan after (FAIL 9).
 *
 * DELIBERATELY NOT REFERENCED HERE. This row drives only the production entry
 * point MM_Rando_Init(); it never calls CustomItem::RegisterHooks and friends
 * directly. That is load-bearing, not stylistic: a direct call from this
 * always-linked test TU would itself be an inbound reference that keeps those
 * symbols in the binary, which would make the CI symbol gate pass on a build
 * where production had dropped every call. The test must not prop up what the
 * gate measures.
 *
 * PHASE 3 (#618) -- THE TWO ENTRIES WITH NO REGISTRY. OTRExtScanner and
 * PlayerCustomFlipbooks_Patch were the complete remainder of BenPort's InitOTR
 * list after PR #616's audit: both depend on the SHARED ExtensionCache having
 * been re-scanned once MM's archives are mounted, which is why they could not
 * ride Phases 1-2. Neither is a hook registrar, so neither has a registry to
 * probe. What this row probes instead is that MM_Rando_Init REACHED them, and
 * in the right order, through the state MM_ExtensionRescan_AfterArchiveMount
 * records (GameExports_SingleExe.cpp). The order matters on its own:
 * PlayerCustomFlipbooks_Patch latches the Alt Assets state it resolved for, so
 * running it before the rescan would pin MM's faces to vanilla, until the next
 * Alt Assets toggle, against a cache that had never seen mm.o2r. That the
 * rescan actually ADDS MM-scoped entries and removes none of OoT's is the
 * separate MMExtensionRescan row's job
 * (src/common/tests/test_mm_extension_rescan.c), which needs a staged archive
 * and so SKIPs where this row cannot.
 *
 * PHASE 4 (#1005-#1009) -- THE FIVE CHEATS TUs. Cheats/Infinite.cpp,
 * ClimbAnywhere.cpp, HookshotAnywhere.cpp, MoonJump.cpp and
 * EasyFrameAdvance.cpp register only through a file-scope RegisterShipInitFunc
 * keyed on one gCheats.* CVar each, in the plain `2ship_enh` archive, so the
 * linker dropped all five and the shared Cheats rows did nothing in Majora's
 * Mask. Every one of these registrars is CVar-gated (the COND_* macros register
 * only when the key reads true), so the registries are empty after MM_Rando_Init
 * for ANY link. What distinguishes a linked TU is that it answers
 * ShipInit::Init(<its key>): the probe turns the CVar on, drives exactly that
 * key (what OoT's ShipInit::Init forwards when the player toggles the row) and
 * requires the matching registry to rise by exactly one. Each key is read by
 * one TU tree-wide (BenMenu.cpp only draws it), so the delta is attributable;
 * nothing the five TUs define is named here (a reference would un-elide them).
 *   - gCheats.InfiniteHealth / InfiniteMagic / InfiniteMoney: three
 *     OnGameStateUpdate registrants, one per key (Infinite.cpp).
 *   - gCheats.ClimbEverything: ShouldVanillaBehavior[VB_BE_CLIMBABLE_SURFACE].
 *   - gCheats.HookshotEverything: ShouldVanillaBehavior[VB_BE_HOOKSHOT_SURFACE].
 *   - gCheats.MoonJumpOnL: OnActorUpdate[ACTOR_PLAYER].
 *   - gCheats.EasyFrameAdvance: OnGameStateMainStart.
 * The probe puts every key back to 0 and re-drives it, so the row is order-free.
 *
 * PHASE 5 (#1018-#1022) -- THE SKIPS & SPEED-UPS TUs. Cutscenes/HideTitleCards,
 * SkipIntroSequence, SkipEntranceCutscenes, SkipOnePointCutscenes and the
 * StoryCutscenes/* set register only through a file-scope RegisterShipInitFunc
 * keyed on the converged gEnhancements.TimeSavers.* key SoH's row writes, in the
 * plain `2ship_enh` archive, so the linker dropped them and the rows did
 * nothing in Majora's Mask. Each registrar is CVar-gated, so what proves a TU is
 * linked is that ShipInit::Init(<its key>) with the key ON raises the registry
 * the TU writes to by EXACTLY the number of registrations the table below names
 * for that key. Exact, not "at least": the Story key is also read by linked TUs
 * (SkipGiantsChamber) and by the #1071 song teachers, which are in the table, so
 * a TU of this set falling out of the link leaves the delta short by its own
 * count. Adding a Story registrant means adding its line to the table. Nothing a
 * TU defines is named here (a reference would un-elide it).
 *   - one key, one TU: Title Card (VB_SHOW_TITLE_CARD), Intro
 *     (VB_PLAY_TRANSITION_CS), Entrances (VB_PLAY_ENTRANCE_CS, VB_START_CUTSCENE),
 *     One Point (VB_CAMERA_SET_FOCAL_ACTOR, VB_START_CUTSCENE).
 *   - Story: the remaining StoryCutscenes TUs, minus HealingMikauAudio, which is
 *     unconditional and is probed separately: OnActorInit[ACTOR_EN_ZOG] has no
 *     other registrant, empty before MM_Rando_Init and one after.
 *
 * PHASE 6 (#1010-#1017) -- THE EIGHT ENHANCEMENT TUs. Timesavers/FastChests,
 * Graphics/EnemyHealthBars, Graphics/BowReticle, Graphics/DisableBlackBars,
 * Player/InstantPutaway, Equipment/ItemUnequip, Restorations/PauseBufferInputs
 * and DifficultyOptions/HyperEnemies register only through a file-scope
 * RegisterShipInitFunc keyed on the converged gEnhancements.* key SoH's row
 * writes (kConvergedKeys), in the plain `2ship_enh` archive, so the linker
 * dropped all eight and the rows did nothing in Majora's Mask. Same probe as
 * Phase 5: the key ON plus ShipInit::Init(key) must raise the registry the TU
 * writes to by EXACTLY the count the table names. Every key is read by one TU
 * tree-wide (BenMenu.cpp only draws it), so the delta is attributable. Nothing a
 * TU defines is named here (a reference would un-elide it).
 *   - FastChests: VB_PLAY_SLOW_CHEST_CS.   DisableBlackBars: VB_DISABLE_LETTERBOX.
 *   - InstantPutaway: VB_RESET_PUTAWAY_TIMER.
 *   - ItemUnequip: VB_KALEIDO_EQUIP_ITEM_TO_BUTTON; the same TU's second key,
 *     DpadEquips, arms VB_KALEIDO_SWITCH_PAGE_WITH_DPAD.
 *   - PauseBufferWindow: VB_KALEIDO_UNPAUSE_CLOSE and OnGameStateMainStart.
 *   - HyperEnemies: OnActorUpdate (unkeyed).
 *   - BowReticle: OnPlayerPostLimbDraw keyed on PLAYER_LIMB_RIGHT_HAND, the
 *     ForID leg MM_GameHooks_ExecuteOnPlayerPostLimbDraw runs from
 *     Player_PostLimbDrawGameplay (z_player_lib.c): the draw hook of the aiming
 *     reticle.
 *   - EnemyHealthBars: OnInterfaceDrawStart (+1), and the TU's unconditional
 *     OnActorInit registrant must NOT grow when the key is toggled (it used to
 *     register again on every toggle; the unkeyed OnActorInit bucket is read
 *     before and after the drive).
 * Each key is driven TWICE per probe, so a registrar that stacks one
 * registration per toggle shows up as a second delta.
 *
 * PHASE 7 (#1024-#1026) -- THE THREE AUDIO EDITOR TUs. Audio/Sfx/MuteLowHpAlarm,
 * Audio/Sfx/DisableEnemyProximityMusic and Audio/AudioHook (the sequence-name
 * notification) register only through a file-scope RegisterShipInitFunc keyed on
 * the gAudioEditor.* key SoH's Audio Editor row writes (kSharedIntentKeys), in
 * the plain `2ship_enh` archive, so the linker dropped all three and the rows did
 * nothing in Majora's Mask. Same probe as Phases 5 and 6: the key ON plus
 * ShipInit::Init(key), driven twice, must raise the registry the TU writes to by
 * EXACTLY the count the table names. Nothing a TU defines is named here (a
 * reference would un-elide it).
 *   - gAudioEditor.LowHpAlarm: VB_PLAY_LOW_HP_ALARM (z_lifemeter.c).
 *   - gAudioEditor.EnemyBGMDisable: VB_PLAY_ENEMY_PROXIMITY_MUSIC (z_player.c).
 *   - gAudioEditor.SeqNameNotification: OnSeqPlayerInit, unkeyed (audio/lib/load.c).
 *     The duration row, gAudioEditor.SeqNameNotificationDuration, is READ by that
 *     same TU's handler at emit time, so it has no registration of its own.
 * #1239 (W6-AUDIO-SFX) adds the Audio Editor's four other Sfx TUs, same drive:
 *   - gAudioEditor.MuteCarpenterSfx: ShouldActorInit keyed on ACTOR_OBJ_SOUND
 *     (Audio/Sfx/MuteCarpenterSfx.cpp; MM row in SoH's Audio Options block).
 *   - gAudioEditor.ChildGoronCry: VB_PLAY_GORON_CHILD_CRY (ovl_En_Gk; MM row).
 *   - gAudioEditor.DisableNaviCallAudio: VB_PLAY_TATL_CALL_AUDIO (z_parameter.c).
 *     SoH's Navi call row: MM's Tatl call converged onto it (kConvergedKeys).
 *   - gAudioEditor.LinkVoiceFreqMultiplier: VB_LINK_VOICE_PITCH_MULTIPLIER
 *     (z_actor.c). SoH's float slider, translated onto MM's pitch hook
 *     (kTranslatedKeys): any value but 1.0 arms it, so this probe drives the
 *     float (onFloat) instead of an integer 1, and clears the key afterwards.
 *
 * PHASE 8 (#1023) -- FREE LOOK. Camera/FreeLook.cpp registers only through a
 * file-scope RegisterShipInitFunc keyed on gSettings.FreeLook.Enabled (the
 * converged key SoH's Settings > Controls > Free Look row writes), in the plain
 * `2ship_enh` archive, so the linker dropped it and Free Look, Camera Distance
 * and Camera Transition Speed did nothing in Majora's Mask. Same probe as
 * Phases 5-7: the key ON plus ShipInit::Init(key), driven twice, must raise each
 * registry the TU writes to by EXACTLY the count the table names. The key is read
 * by one TU tree-wide (BenMenu.cpp only draws it), so the delta is attributable.
 * Nothing the TU defines is named here (a reference would un-elide it).
 *   - ShouldVanillaBehavior[VB_USE_CUSTOM_CAMERA] (z_camera.c, Camera_Update): the
 *     free-look camera itself. DebugCam.cpp also registers there but keys on
 *     gEnhancements.Camera.DebugCam.Enable (linked since W6-CAM-GYRO, which drives it beside Free Look).
 *   - OnCameraChangeModeFlags, unkeyed (z_camera.c, Camera_ChangeMode): the
 *     per-mode "may free-look" reset.
 *
 * PHASE 9 (#1030-#1034) -- THE FIVE KEY-GAP TUs. Accessibility/NoScreenFlashForEnemyKill,
 * Graphics/3DItemDrops, Cutscenes/MiscInteractions/* (27 TUs with #1755), Songs/SkipScarecrowSong and
 * Equipment/ArrowCycle register only through a file-scope RegisterShipInitFunc
 * keyed on the key SoH's row writes (PR #1046 moved MM's readers onto it:
 * gSettings.A11yNoScreenFlashForFinishingBlow, gEnhancements.NewDrops,
 * gEnhancements.TimeSavers.SkipMiscInteractions, gEnhancements.InstantScarecrow,
 * gEnhancements.BowArrowCycle), in the plain `2ship_enh` archive, so the linker
 * dropped all 29 and the five rows stayed dead even once mapped. Same probe as
 * Phases 5-8: the key ON plus ShipInit::Init(key), driven twice, must raise every
 * registry the TU(s) write to by EXACTLY the count the table names. Each key is
 * read by these TUs alone (BenMenu.cpp only draws it; ChuDrops.cpp reads
 * gEnhancements.NewDrops inline and registers nothing on it), so the delta is
 * attributable. Since 2Ship b41f365aa Minigames/Archery.cpp's Swamp registrar is
 * also keyed on Skip Misc Interactions (its VB_ARCHERY_ADD_BONUS_POINTS gate);
 * its row names that bucket. Nothing a TU defines is named here (a reference would un-elide it).
 *   - Skip Misc Interactions: the 28 TUs' registrations (the 27 MiscInteractions TUs and Minigames/Archery.cpp)
 *     are summed per bucket in the table below, each bucket attributed to its TU(s) by name. Several TUs share a bucket
 *     (VB_START_CUTSCENE has nine of them), so one dropped TU leaves its bucket short.
 *   - #1411 adds Accessibility/NoFinalDayQuakes and Accessibility/NoScreenDistortion to the same table. Their keys
 *     (gEnhancements.A11y.NoFinalDayQuakes, gEnhancements.A11y.NoScreenDistortion) are MM's own, not converged: hosted
 *     rows on SoH's Settings > General write them. Each TU is the only registrant of its VB (VB_EARTHQUAKE_ON_DAY_3,
 *     VB_APPLY_SCREEN_DISTORTION), so the probe is the same.
 *   - 2Ship #1951 adds Player/FasterHookshot to the same table. Its key (gEnhancements.Player.FasterHookshot) is MM's
 *     own: a hosted row in a Majora's Mask block at the end of SoH's Enhancements > Items > Hookshot section writes
 *     it. The TU is the only registrant of VB_HOOKSHOT_SHOOT and VB_HOOKSHOT_SET_SPEED, so each bucket must rise by
 *     exactly one.
 *   - 2Ship #1972 adds Cycle/MayorArguesUntilMoonfall to the same table. Its key
 *     (gEnhancements.Cycle.MayorArguesUntilMoonfall) is MM's own: a hosted row in the Majora's Mask block of SoH's
 *     Enhancements > Quality of Life > Time of Day writes it. The TU is the only registrant of
 *     VB_MAYOR_MEETING_END_ON_FINAL_NIGHT and of OnActorEntryHalfDaysBits (keyed on En_Muto, En_Baisen, En_Heishi and
 *     En_Daiku), so each of its five buckets must rise by exactly one.
 *   - 2Ship #1989 adds Items/HotWaterNeverCools to the same table. Its key (gEnhancements.Items.HotWaterNeverCools)
 *     is MM's own: a hosted row in the Majora's Mask block of SoH's Enhancements > Items > Equipment writes it. The TU
 *     is the only registrant of VB_COOL_HOT_WATER, so the probe is the same.
 *
 * PHASE 10 (#1035, #1036, #1038) -- THE THREE REMAINING KEY-GAP TUs. Equipment/SkipMagicArrowEquip,
 * DifficultyOptions/PermanentHeartLoss and Restorations/N64WeirdFrames/N64WeirdFrames have the shape of
 * Phase 9 (PR #1046 moved their readers onto gEnhancements.SkipArrowAnimation, gEnhancements.PermanentHeartLoss
 * and gEnhancements.N64WeirdFrames; each registers only through a file-scope RegisterShipInitFunc in the plain
 * `2ship_enh` archive) and ride the same table. Each key is read by its one TU alone, so the delta is
 * attributable.
 *   - Skip Magic Arrow Equip Animation: OnKaleidoUpdate, unkeyed (z_kaleido_scope_NES.c, through
 *     MM_GameHooks_ExecuteOnKaleidoUpdate).
 *   - Permanent Heart Loss: OnActorUpdate[ACTOR_PLAYER].
 *   - N64 Weird Frames: VB_LOAD_PLAYER_ANIMATION_FRAME (z_skelanime.c, AnimTaskQueue_AddLoadPlayerFrame).
 *
 * PHASE 11 (#1123) -- SKIP BOSS INTRODUCTIONS. Cutscenes/SkipEnemyCutscenes reads SoH's
 * gEnhancements.TimeSavers.SkipCutscene.BossIntro (it read MM's own Cutscenes.SkipEnemyCutscenes, which nothing in
 * the single exe writes) and registers only through three file-scope RegisterShipInitFuncs on that key. Same table
 * as Phase 9; the key is read by this one TU alone in games/mm, so the delta is attributable. Since #1426 the three
 * also re-run on "IS_RANDO" and read SoH's IS_RANDO default; this row holds the key at 0 or 1 explicitly, so the
 * default never decides here (mm_runtime_parity_test.cpp drives it).
 *
 * PHASE 12 (#1215, #1221) -- THE RANDO-FORCED GATES. Four 2s2h/Enhancements TUs register a `CVAR || IS_RANDO` gate
 * through a file-scope RegisterShipInitFunc only: Cheats/UnbreakableRazorSword, Cycle/EndOfCycle,
 * Cycle/OceansideWalletAnyDay and Cycle/OceansideSpiderHouseSquatter. Upstream forces each on for every rando file;
 * without them a rando file runs the vanilla behaviour. #1224 ported their IS_RANDO halves while the TUs were
 * unlinked; W6-CYCLE-CHEATS (#1236) links them whole, each CVar drawn by an MM row, and retires the port, so each gate
 * must still register exactly once. A row-on leg sits between the two: with IS_RANDO off and a gate's own key on, the
 * gate registers once and answers as under rando (the Razor restore's count only), and with both off it is gone.
 * EndOfCycle's Razor restore is MMCycleRazorSword's (mm_cycle_keep_items_test.cpp). This phase probes the other three
 * through the production arm drive (saveType SAVETYPE_RANDO, then ShipInit::Init("IS_RANDO"), what OnSaveLoadHandler
 * runs on every MM load): disarmed first (the vanilla control and the non-vacuity baseline), then armed, where each
 * bucket must rise by EXACTLY one and the answer must flip. The rando-only registrants armed from OnFileLoad (the
 * OfferGetItem catch-all, the OnFlagSet check hand-off) are not ShipInit registrars, so they cannot move these deltas.
 * Nothing those TUs define is named here (a reference would un-elide them).
 *   - ShouldVanillaBehavior[VB_LOWER_RAZOR_SWORD_DURABILITY] (#1215, the Razor's ~100-hit break, z_player.c
 *     func_8083FFEC): the verdict is "do not lower" under rando, "lower" on a vanilla file.
 *   - ShouldVanillaBehavior[VB_GIVE_ITEM_FROM_OFFER] (#1221 row 1, z_actor.c MM_Actor_OfferGetItem): a stand-in
 *     EnSth (STH_TYPE_OCEANSIDE_SPIDER_HOUSE_GREET) offering GI_RUPEE_PURPLE, the day-2 reward, with the wallet flag
 *     clear sets WEEKEVENTREG_RECEIVED_OCEANSIDE_WALLET_UPGRADE (RC_OCEAN_SPIDER_HOUSE_WALLET's flag) and offers the
 *     next wallet under rando; a vanilla file keeps the rupee and the flag stays clear.
 *   - OnFlagSet, unkeyed (#1221 row 2, Mikau's grave z_en_sekihi.c): BUYER_MOVED_IN set before the reward is
 *     collected is cleared again under rando (it stays set on a vanilla file), and collecting the reward sets it.
 * The whole SaveContext is saved first and copied back, and the "IS_RANDO" drive re-runs under the restored saveType,
 * so the phase is order-free.
 *
 * THE W6 PHASES (#1233) -- ONE LIST, ONE CODE. The Majora's Mask enhancement settings lanes each link a batch of
 * RegisterShipInitFunc-only TUs, the Phase 5-11 shape. Instead of a phase and a failure code each, a lane registers
 * one SkipKeyProbe table in the self-registering W6 list (W6Phases, above Phase 4); ZeroW6PhaseKeys holds every key
 * off before MM_Rando_Init, and RunW6PhaseList drives each table as Phases 5-9 do, failing with 18 and naming the
 * phase and key. A synthetic phase whose key arms nothing is driven through the same code first, on every run, and
 * must come back 18. Each table attributes its TUs by registry content, never by a symbol they define.
 *
 * W6-PLAYER'S BOMBCHU DROPS RULE (#1236, review H1) -- FAIL 22. The W6-PLAYER table shows that ChuDrops.cpp
 * registers; this leg shows what its registrant decides. The Bombchu count is a shared PROGRESSION quantity
 * (src/common/shared_items.h), so MM's Enable Bombchu Drops may convert a Bomb drop only while
 * INV_CONTENT(ITEM_BOMBCHU) == ITEM_BOMBCHU already holds, Ship of Harkinian's first clause for its own Enable
 * Bombchu Drops. 2Ship gives every Bomb drop the conversion roll whatever Link carries, and the pickup's Item_Give
 * would hand Termina the Bombchu item and Hyrule, through the pool, the count and the item before the seed placed
 * them. The leg arms the key, takes the ONE ShouldActorInit[EN_ITEM00] registrant arming added, and calls it on a
 * stand-in Bomb drop (ITEM00_BOMBS_A) over a zeroed stand-in play state (without one the hook's play-state guard
 * returns first and both cases would pass vacuously), with Ship_Random seeded so the first roll keeps the Bomb
 * (>= 50; 2Ship converts below 50) and the second roll differs. The roll drawn after a call then says how many rolls
 * the call took:
 *   - no Bombchus held: no roll, and the Bomb drop is kept;
 *   - Bombchus held: exactly one roll, so the drop is up for conversion, and the Bomb is kept because the roll said
 *     so. This is also the leg's non-vacuity control: a stand-in the hook never reached would take no roll here.
 * The converting roll spawns a CustomItem through MM_Actor_Spawn, which needs a live actor context, so the leg never
 * takes it; a Bombchu appearing is the playtest's. Nothing ChuDrops.cpp defines is named here.
 *
 * FASTER HOOKSHOT DOUBLES THE HOOK'S SPEEDS (2Ship #1951) -- FAIL 26. The key-gap table shows that
 * Player/FasterHookshot.cpp registers; this leg shows what its two registrants answer, through the production
 * dispatcher (GameInteractor_Should, which is MM_GameHooks_ExecuteVBShould), with the arguments MM_ArmsHook_Wait and
 * MM_ArmsHook_Shoot (z_arms_hook.c) hand them, on a zeroed stand-in hook with no child and no attached actor:
 *   - key off: VB_HOOKSHOT_SET_SPEED returns its verdict and leaves the velocity as handed, and VB_HOOKSHOT_SHOOT
 *     returns its verdict and leaves the hook alone;
 *   - key on: the free hook's velocity reads 400 (upstream's 200 doubled) and the verdict comes back false; a hook
 *     about to fire (verdict true) over a zeroed stand-in play state with a stand-in Player is fired by the handler at
 *     speed 40 with a 13-frame timer, parented to that Player, and the verdict comes back false; a hook already fired
 *     (verdict false) and a hook with no play state (the single exe's guard) are left alone;
 *   - key back off: both verdicts come back as handed, so the registrants left with their key.
 * Not covered: that the overlay calls the dispatcher (its Update needs a live play state and collider), and the
 * faster shot itself, which is the playtest's. Nothing FasterHookshot.cpp defines is named here.
 *
 * MAYOR ARGUES UNTIL MOONFALL KEEPS THE MEETING GOING (2Ship #1972) -- FAIL 24. The key-gap table shows that
 * Cycle/MayorArguesUntilMoonfall.cpp registers (one VB_MAYOR_MEETING_END_ON_FINAL_NIGHT handler and one
 * OnActorEntryHalfDaysBits handler for each of En_Muto, En_Baisen, En_Heishi and En_Daiku); this leg shows what they
 * answer, through the production dispatchers (GameInteractor_Should, which is MM_GameHooks_ExecuteVBShould, and
 * GameInteractor_ExecuteOnActorEntryHalfDaysBits, #1618's bridge), with the verdicts the five overlays and z_actor.c
 * hand them on the night of the Final Day:
 *   - key off: the meeting ends (the vanilla verdict comes back) and no entry's half-day mask changes;
 *   - key on, before the Couple's Mask heart piece: the meeting does not end, each of the four entries in the Mayor's
 *     Residence gains HALFDAYBIT_DAY3_NIGHT (with its other bits kept), a flagged entry id (0x8000) is matched the same
 *     way, and Dotour's entry, an entry in another scene, an entry after the meeting is resolved and an entry with no
 *     play state are left alone;
 *   - key on, after the heart piece: the meeting ends again;
 *   - key back off: the vanilla verdicts come back, so the registrants left with their key.
 * A stand-in zeroed play state carries the scene id (without one the half-day body's play-state guard returns first
 * and the widened cases would fail, never pass vacuously). The weekEventReg bytes the leg touches are written raw
 * and put back. Not covered: that the five overlays call the dispatcher with the right verdict (their Init and
 * Update need a live play state, skeleton and collider), which is the playtest's: talk to the Mayor on the Final
 * Night. Nothing MayorArguesUntilMoonfall.cpp defines is named here.
 *
 * HOT WATER NEVER COOLS DECIDES THE COOLING (2Ship #1989) -- FAIL 23. The key-gap table shows that
 * Items/HotWaterNeverCools.cpp registers; this leg shows what its registrant answers, through the production
 * dispatcher (GameInteractor_Should, which is MM_GameHooks_ExecuteVBShould), with the verdict
 * Interface_UpdateBottleTimers (z_parameter.c) hands it for a bottle of Hot Spring Water whose timer ran out:
 *   - key off: nothing is registered on VB_COOL_HOT_WATER and the water cools (the dispatcher returns the verdict);
 *   - key on: the water does not cool, and a bottle holding anything else is still left alone;
 *   - key back off: the water cools again, so the registrant left with its key.
 * The on case is red when the TU is out of the link (nothing answers) and when the body stops clearing the verdict.
 * Nothing HotWaterNeverCools.cpp defines is named here.
 *
 * ACTIVE ITEM ON B OVERRIDES B AND PASSES THE SEAM (2Ship #1870, #1578, #1566) -- FAIL 25. The W6-PLAYER table shows
 * that Equipment/ActiveItemOnB.cpp registers (one handler each on VB_GET_ITEM_ON_BUTTON,
 * VB_EXIT_FIRST_PERSON_MODE_FROM_BUTTON and OnActorUpdate[ACTOR_PLAYER]); this leg drives MM_Player_GetItemOnButton
 * and Player_Dpad_GetItemOnButton (z_player_lib.c) over a zeroed stand-in play state and player:
 *   - (a) key off, GFS held, B returns the equipped Kokiri Sword;
 *   - (b) key on, GFS held, B returns the Great Fairy's Sword;
 *   - (c) key on, Deku Stick held, B returns the Deku Stick;
 *   - (d) key on, GFS held as Zora Link, B returns the Kokiri Sword;
 *   - (e) key on, GFS held with the Blast Mask worn, B returns the Kokiri Sword;
 *   - (f) key on, GFS held with B empty (ITEM_NONE), B still returns the Great Fairy's Sword (#1578: dispatch sits
 *     above the item >= ITEM_FD guard);
 *   - (g) key off, a probe handler on VB_GET_ITEM_ON_BUTTON observes all five button dispatches (B, C-left, C-down,
 *     C-right with isDpad false, and D-right with isDpad true);
 *   - (h) key back off, nothing of the TU stays registered and (a) holds again.
 * The leg never takes the click putaway path (pressing a held item's own C or D-pad button calls func_8082FDC4, which
 * reads z_player.c's sPlayerControlInput, unset in a headless run) and never aims a first-person item (that path
 * writes the B slot); both are playtest items. Nothing ActiveItemOnB.cpp defines is named here.
 *
 * PAUSE MENU SAVE'S DEFAULT (#1728, the operator's ruling of 2026-11-19) -- FAIL 27 and FAIL 28. The W6-TIMESAVERS
 * table shows that Saving/PauseSave.cpp and Fixes/BgmReplay.cpp arm on the key stored 1; these legs show what they do
 * with the key ABSENT, which now means on. BgmReplay.cpp's other two gates (Faster Scene Transitions, Debug Mode) are
 * held at 0 so its count moves only with this key.
 *   - FAIL 27: key unset, SavingEnhancements_PauseSaveOn() is 1; driven, VB_SAVE_ON_B_BUTTON_IN_PAUSE_MENU and
 *     VB_PLAY_SCENE_SEQUENCE each gain one handler; MM_Combo_EndPauseSaveCommit clears isOwlSave and
 *     pauseSaveEntrance. Stored 0: the helper is 0, both handlers go, and the commit's clear leaves the pair alone.
 *     z_kaleido_scope_NES.c's four reads need a live pause context; test_pause_save_default_has_one_reader
 *     (tools/tests/test_repo_invariants.py) proves they call the helper.
 *   - FAIL 28: a stored 0 driven, then the key cleared as a SoH preset clears gEnhancements, inside the bulk CVar
 *     write scope applyPreset opens (#1811, MM_ShipInit_BeginBulkCVarWrite / MM_ShipInit_EndBulkCVarWrite in
 *     ShipInitBridge_SingleExe.cpp): before the scope closes the gates stay frozen off (the staleness), closing it
 *     arms both, and a stored 0 written in a second scope disarms both. The row never clears the gEnhancements block
 *     (it would erase every other row's stored state); test_repo_invariants.py proves applyPreset opens the scope.
 * Both leave the key at a stored 0, re-driven. SavingEnhancements.cpp is anchored by production already
 * (z_kaleido_scope_NES.c calls SavingEnhancements_CanSave), so naming its helper here props up nothing the gate
 * measures.
 *
 * A BULK CVAR WRITE RE-ARMS WHAT IT CHANGED (#1811) -- FAIL 29. A preset or a dropped config file rewrites many keys
 * and then runs OoT's ShipInit::InitAll, whose "*" never reaches MM; the bulk scope re-drives the MM registrars of the
 * keys that changed. Three registrar kinds and the gfx leg:
 *   - (a) inside a scope, Fast Chests 1 (COND_VB_SHOULD on VB_PLAY_SLOW_CHEST_CS), Easy Frame Advance 1 (COND_HOOK on
 *     OnGameStateMainStart) and Pause Menu Save cleared from a stored 0 (default on): nothing arms before the scope
 *     closes; End returns 3 and each registry gains one handler;
 *   - (b) an empty scope returns 0 and moves nothing (End drives only changed keys);
 *   - (c) Fast Chests 0, Easy Frame Advance cleared and Pause Menu Save 0 in one scope: End returns 3 and every
 *     registry is back at its baseline;
 *   - (d) Fix Out of Bounds Textures flipped in a scope: End returns 1 (no registrar key, one gfx reapply request),
 *     an empty scope returns 0, and flipping it back returns 1. With no mm.o2r the reapply itself is a no-op here;
 *     MM_GfxPatchesTest_ReapplyRequests counts the reapply calls, so each flipping scope must add exactly one and
 *     the empty scope none;
 *   - (e) Fix Circle Shadow Streaks flipped in a scope: End returns 1, not 2, and the reapply count rises by one. It
 *     is the only gfx key with an MM registrar, so this is what tells Begin's gfx-key exclusion from its absence
 *     (its registrar body returns early with no archive, so the patch itself stays the integration tier's).
 * Every key ends where the row had it: Fast Chests and Easy Frame Advance at the stored 0 the row's start wrote,
 * Pause Menu Save at a stored 0, Fix Out of Bounds Textures and Fix Circle Shadow Streaks as found (cleared again if
 * they were absent).
 *
 * TURNING DEBUG MODE OFF RE-DRIVES DISABLE OBJECT DEPENDENCY (#1817) -- FAIL 30. DeveloperTools.cpp's Debug Mode
 * registrar clears Disable Object Dependency when Debug Mode goes off, but ObjectDependency.cpp's registrar is keyed
 * only on its own key, and the hosted row is disabled without Debug Mode, so the player could not click it back:
 *   - (a) both keys 1 and driven: VB_ENABLE_OBJECT_DEPENDENCY gains one handler;
 *   - (b) Debug Mode cleared and ONLY Debug Mode driven: the key is cleared (absent, not a stored 0) and the handler
 *     is gone. Without the re-drive in RegisterDebugMode the handler stays, which is the bug;
 *   - (c) Debug Mode back on and driven with the key at 1: the handler stays and the key stays 1 (a fix that clears
 *     or disarms under Debug Mode on is red);
 *   - (d) both off: driving Debug Mode leaves no handler and stores neither key.
 * Both keys end as found, re-driven.
 *
 * WHAT THIS DOES NOT COVER. GfxPatcher_ApplyNecessaryAuthenticPatches is a
 * one-shot resource patcher, not a hook registrar, and MM_Rando_Init gates it
 * behind MM_Rando_AssetsReady() because its ResourceMgr_Load*ByName helpers
 * null-deref with no mm.o2r. It therefore does not run in this ROM-free row and
 * has no registry to probe; it stays covered by the CI symbol allowlist alone.
 * Nor does this row prove the registered handlers are ever DISPATCHED -- that
 * is MMHookDispatch's invariant (#511/#512), and the two rows are complementary:
 * dispatch without registration and registration without dispatch are both
 * silent, and each was a real shipped bug.
 */

#include "global.h"

#include <cstdio>
#include <vector>

#if !defined(RSBS_SINGLE_EXECUTABLE)
/**
 * The S2H::GameHooks registry and the BenPort exclusion that motivates this
 * lock both exist only in the single-exe build. Outside it MM runs its own
 * InitOTR and there is nothing to re-home, so the row reports pass rather than
 * failing to link. test_runner.cpp declares this unconditionally.
 */
extern "C" int MM_RegistrarCoverage_RunHeadless(void) {
    printf("[TEST] mm-registrar-coverage: PASS (not applicable outside RSBS_SINGLE_EXECUTABLE)\n");
    return 0;
}
#else

#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>

#include "2s2h/GameInteractor/GameInteractor.h"
#include "2s2h/CustomMessage/CustomMessage.h"
#include "2s2h/Rando/Rando.h"
#include "2s2h/ShipInit.hpp"
#include "2s2h/ShipUtils.h"
#include "mm_game_hooks.h"

#include <cstring>
#include <memory>
#include <random>

extern "C" {
// Phase 12 (#1215, #1221): the rando arm drive and the gates' flags.
#include "variables.h"
#include "overlays/actors/ovl_En_Sth/z_en_sth.h"
// 2Ship #1951: the hook actor FAIL 26's leg hands VB_HOOKSHOT_SHOOT and VB_HOOKSHOT_SET_SPEED.
#include "overlays/actors/ovl_Arms_Hook/z_arms_hook.h"
// W6-CYCLE-CHEATS: z_player.c's Deku-glide distance pair, which Longer Deku Flower Glide rewrites.
extern f32 D_8085D958[2];
}

extern "C" {
// The production bring-up under test. Declared, never defined here.
void MM_Rando_Init(void);
// ADR 0010 increment 2 (P13): the core/asset split's observable and the
// asset phase's #618 entry, both driven directly by this row.
int MM_Rando_AssetPhaseLatched(void);

// #618 (#516 Phase 3) state, recorded by MM_ExtensionRescan_AfterArchiveMount
// in GameExports_SingleExe.cpp. Declaring the ACCESSORS rather than the two
// restored entries keeps this row from becoming an inbound reference to
// PlayerCustomFlipbooks_Patch — the same discipline the rest of this file
// follows (see DELIBERATELY NOT REFERENCED HERE in the header).
int MM_ExtensionRescan_Scanned(void);
int MM_ExtensionRescan_FlipbooksPatchedAfterScan(void);
int MM_ExtensionRescan_CallCount(void);
// The asset phase's #618 entry point, driven by name below (ADR 0010 increment
// 2 moved it out of the core phase — see the call site for why).
void MM_ExtensionRescan_AfterArchiveMount(void);
// #1728 (FAIL 27, 28): the pause save's post-commit clear (GameExports_SingleExe.cpp), read through
// SavingEnhancements_PauseSaveOn.
void MM_Combo_EndPauseSaveCommit(void);
// #1811 (FAIL 28, 29): the bulk CVar write scope SoH's preset and config-drop paths open
// (games/mm/2s2h/ShipInitBridge_SingleExe.cpp).
void MM_ShipInit_BeginBulkCVarWrite(void);
int MM_ShipInit_EndBulkCVarWrite(void);
// #1811 (FAIL 29 (d), (e)): how many times MM_GfxPatches_Reapply was called (games/mm/2s2h/MmGraphicsSingleExe.cpp).
int MM_GfxPatchesTest_ReapplyRequests(void);
}
#include "2s2h/Enhancements/Saving/SavingEnhancements.h" // #1728: SavingEnhancements_PauseSaveOn

namespace {

#define RC_ASSERT(cond, code, msg)                                                      \
    do {                                                                                \
        if (!(cond)) {                                                                  \
            printf("[TEST] FAIL(%d): %s (%s:%d)\n", (code), (msg), __FILE__, __LINE__); \
            return (code);                                                              \
        }                                                                               \
    } while (0)

// Settled counts. Unregistration in S2H::GameHooks is DEFERRED -- Unregister
// only queues an id, and the queue is drained at the next Execute of that hook
// type. RegisterAutosave in particular unregisters-then-registers on every
// call, so counting the raw maps without draining first could credit a hook
// that is already slated for removal. Flushing makes each count the state a
// real dispatch would see.
template <typename H> size_t SettledUnkeyedCount() {
    S2H::GameHooks::FlushPendingUnregistrations<H>();
    return S2H::GameHooks::Registry<H>::functions.size();
}

template <typename H> size_t SettledCountForId(int32_t forId) {
    S2H::GameHooks::FlushPendingUnregistrations<H>();
    auto& buckets = S2H::GameHooks::Registry<H>::functionsForID;
    auto it = buckets.find(forId);
    return it == buckets.end() ? 0u : it->second.size();
}

// ---- W6 phases (#1233): the self-registering phase list -------------------
// Each W6 lane that links MM enhancement TUs adds ONE probe table (Phase 5's SkipKeyProbe shape: a key, its row, and
// per registry the TUs' summed registration count) and ONE static registration, at the anchor its brief names:
//
//     const std::vector<SkipKeyProbe>& TimesaverProbes() { static const std::vector<SkipKeyProbe> p = { ... }; ... }
//     RegisterW6Phase sTimesaverPhase{ "W6-TIMESAVERS (#1236)", TimesaverProbes };
//
// and never edits the runner: ZeroW6PhaseKeys holds every registered key off before MM_Rando_Init, and RunW6Phases
// drives each table exactly as Phases 5-9 do (key on, ShipInit::Init twice, exact deltas, key off), failing with one
// code, 18, that names the phase and the key. A table registered before its TUs link is red, which is the lane's lock.
struct SkipKeyProbe; // Phase 5's probe shape, defined below.

struct W6Phase {
    const char* name;
    const std::vector<SkipKeyProbe>& (*probes)();
};

std::vector<W6Phase>& W6Phases() {
    static std::vector<W6Phase> phases;
    return phases;
}

struct RegisterW6Phase {
    RegisterW6Phase(const char* name, const std::vector<SkipKeyProbe>& (*probes)()) {
        W6Phases().push_back(W6Phase{ name, probes });
    }
};

// The two CVar-gated OTHER ShouldActorInit[ACTOR_EN_ITEM00] registrants, forced
// off so the probe can only be satisfied by CustomItem's unconditional one.
// (The third competitor, EnItem00.cpp's IS_RANDO leg, is caught by the
// exactly-one assertion rather than prevented -- see the file header.)
constexpr const char* kChuDropsCVar = "gEnhancements.Equipment.ChuDrops";
// 2Ship #1989: the key-gap probe and FAIL 23's leg (see the file header).
constexpr const char* kHotWaterNeverCoolsCVar = "gEnhancements.Items.HotWaterNeverCools";
// 2Ship #1870: W6-PLAYER's probe and FAIL 25's leg (see the file header).
constexpr const char* kActiveItemOnBCVar = "gEnhancements.Equipment.ActiveItemOnB";
constexpr const char* kJPGrottosCVar = "gEnhancements.Restorations.JPGrottos";
// 2Ship #1951: the key-gap probe and FAIL 26's leg (see the file header).
constexpr const char* kFasterHookshotCVar = "gEnhancements.Player.FasterHookshot";
// 2Ship #1972: the key-gap probe and FAIL 24's leg (see the file header).
constexpr const char* kMayorArguesCVar = "gEnhancements.Cycle.MayorArguesUntilMoonfall";
// #1728: Pause Menu Save and BgmReplay.cpp's two other gates, for FAIL 27's and FAIL 28's legs (see the file header).
constexpr const char* kPauseSaveCVar = "gEnhancements.Saving.PauseSave";
constexpr const char* kPauseSaveFasterTransitionsCVar = "gEnhancements.Timesavers.FasterSceneTransitions";
constexpr const char* kPauseSaveDebugModeCVar = "gDeveloperTools.DebugEnabled";

// RegisterAutosave registers nothing unless this is set -- it is a runtime
// toggle, not an unconditional registrar. Forced ON so its absence is a real
// failure rather than a configuration artifact.
constexpr const char* kAutosaveCVar = "gEnhancements.Autosave";

// ---- Phase 4 (#1005-#1009): the five Cheats TUs ---------------------------
// One probe per gCheats.* key. `count` reads the settled registry the key's
// registrar writes to; see PHASE 4 in the file header for the attribution.
struct CheatProbe {
    const char* key;
    const char* what;
    size_t (*count)();
};

size_t UpdateCount() {
    return SettledUnkeyedCount<GameInteractor::OnGameStateUpdate>();
}
size_t ClimbCount() {
    return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_BE_CLIMBABLE_SURFACE);
}
size_t HookshotCount() {
    return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_BE_HOOKSHOT_SURFACE);
}
size_t PlayerUpdateCount() {
    return SettledCountForId<GameInteractor::OnActorUpdate>(ACTOR_PLAYER);
}
size_t MainStartCount() {
    return SettledUnkeyedCount<GameInteractor::OnGameStateMainStart>();
}

const CheatProbe kCheatProbes[] = {
    { "gCheats.InfiniteHealth", "Infinite Health: OnGameStateUpdate (Cheats/Infinite.cpp)", UpdateCount },
    { "gCheats.InfiniteMagic", "Infinite Magic: OnGameStateUpdate (Cheats/Infinite.cpp)", UpdateCount },
    { "gCheats.InfiniteMoney", "Infinite Money: OnGameStateUpdate (Cheats/Infinite.cpp)", UpdateCount },
    { "gCheats.ClimbEverything", "Climb Everything: VB_BE_CLIMBABLE_SURFACE (Cheats/ClimbAnywhere.cpp)", ClimbCount },
    { "gCheats.HookshotEverything", "Hookshot Everything: VB_BE_HOOKSHOT_SURFACE (Cheats/HookshotAnywhere.cpp)",
      HookshotCount },
    { "gCheats.MoonJumpOnL", "Moon Jump on L: OnActorUpdate[ACTOR_PLAYER] (Cheats/MoonJump.cpp)", PlayerUpdateCount },
    { "gCheats.EasyFrameAdvance", "Easy Frame Advance: OnGameStateMainStart (Cheats/EasyFrameAdvance.cpp)",
      MainStartCount },
};

// ---- W6-TIMERS (#1235, #1239): MM's Time Splits actions ----------------------
// One key, the Enable row's (SohGui/HostedMm/SohMenuHostedMmTimers.cpp): with it on, Trackers/TimeSplits/
// TimeSplitsActions.cpp's registrar puts one hook in each registry below and nothing else does on a vanilla save (the
// rando legs of the two great-fairy VBs are IS_RANDO). The TU is named only in the text; nothing it defines is.
struct TimerSplitRegistry {
    const char* what;
    size_t (*count)();
};

const TimerSplitRegistry kTimerSplitRegistries[] = {
    { "OnItemGive, unkeyed (TimeSplits/TimeSplitsActions.cpp)",
      []() { return SettledUnkeyedCount<GameInteractor::OnItemGive>(); } },
    { "OnBottleContentsUpdate, unkeyed (TimeSplits/TimeSplitsActions.cpp)",
      []() { return SettledUnkeyedCount<GameInteractor::OnBottleContentsUpdate>(); } },
    { "OnBossDefeated, unkeyed (TimeSplits/TimeSplitsActions.cpp)",
      []() { return SettledUnkeyedCount<GameInteractor::OnBossDefeated>(); } },
    { "VB_GIVE_ITEM_FROM_GREAT_FAIRY (TimeSplits/TimeSplitsActions.cpp)",
      []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GIVE_ITEM_FROM_GREAT_FAIRY); } },
    { "VB_GIVE_ITEM_FROM_STRAY_FAIRY_MANAGER (TimeSplits/TimeSplitsActions.cpp)",
      []() {
          return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GIVE_ITEM_FROM_STRAY_FAIRY_MANAGER);
      } },
    { "OnSceneInit, unkeyed (TimeSplits/TimeSplitsActions.cpp)",
      []() { return SettledUnkeyedCount<GameInteractor::OnSceneInit>(); } },
};

// The registries above as one Phase 5 probe. Defined after Phase 12 (SkipKeyProbe is complete there).
const std::vector<SkipKeyProbe>& TimerProbes();
RegisterW6Phase sTimerPhase{ "W6-TIMERS (#1235, #1239)", TimerProbes };

// Puts every probed key back to 0 and re-drives it, so the registrants a probe
// armed are queued for removal and the row leaves no hook behind.
void ResetCheatKeys() {
    for (const auto& probe : kCheatProbes) {
        CVarSetInteger(probe.key, 0);
        ShipInit::Init(probe.key);
    }
    for (const auto& probe : kCheatProbes) {
        (void)probe.count();
    }
}

// ---- W6-CYCLE-CHEATS (#1236, #1240): MM's cheats and Time Cycle options --------
// One row per key the hosted rows write (SohGui/HostedMm/SohMenuHostedMmCycleCheats.cpp): the registry its TU puts a
// hook in when the key turns on, with IS_RANDO off. The nine TUs are named only in the text; nothing they define is.
//   - Longer Deku Flower Glide registers no hook: its registrar rewrites z_player.c's glide-distance pair
//     (D_8085D958, 600/960 vanilla), so its "registry" is that pair being lifted past vanilla, 0 or 1.
//   - Do Not Reset Rupees / Consumables expect +0: EndOfCycle.cpp holds both restores off in the single exe (the
//     combo's cycle hooks and the frozen Keep Items on Cycle Reset decide them), so a hand-set key arms nothing.
//   - Infinite Consumables rides Cheats/Infinite.cpp, linked since #1005-#1009; only its row is new.
struct CycleCheatRow {
    const char* key;
    const char* row;
    const char* what;
    size_t (*count)();
    size_t expected;
};

size_t CycleCheatGlideLifted() {
    return D_8085D958[0] > 960.0f ? 1u : 0u;
}

#define CYCLE_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }
#define CYCLE_UNKEYED_COUNT(hook) []() { return SettledUnkeyedCount<GameInteractor::hook>(); }

const CycleCheatRow kCycleCheatRows[] = {
    { "gCheats.InfiniteConsumables", "MM Consumables", "OnGameStateUpdate (Cheats/Infinite.cpp)",
      CYCLE_UNKEYED_COUNT(OnGameStateUpdate), 1 },
    { "gCheats.UnrestrictedItems", "MM Unrestricted Items", "VB_ITEM_BE_RESTRICTED (Cheats/UnrestrictedItems.cpp)",
      CYCLE_VB_COUNT(VB_ITEM_BE_RESTRICTED), 1 },
    { "gCheats.LongerFlowerGlide", "Longer Deku Flower Glide",
      "z_player.c's glide distance lifted (Cheats/LongerFlowerGlide.cpp)", CycleCheatGlideLifted, 1 },
    { "gCheats.ElegyAnywhere", "Elegy of Emptiness Anywhere", "VB_ELEGY_CHECK_SCENE (Cheats/ElegyAnywhere.cpp)",
      CYCLE_VB_COUNT(VB_ELEGY_CHECK_SCENE), 1 },
    { "gCheats.TempleTimeStop", "Stop Time in Dungeons", "AfterRoomSceneCommands, unkeyed (Cheats/TimeStop.cpp)",
      CYCLE_UNKEYED_COUNT(AfterRoomSceneCommands), 1 },
    { "gCheats.UnbreakableRazorSword", "Unbreakable Razor Sword",
      "VB_LOWER_RAZOR_SWORD_DURABILITY (Cheats/UnbreakableRazorSword.cpp)",
      CYCLE_VB_COUNT(VB_LOWER_RAZOR_SWORD_DURABILITY), 1 },
    { "gEnhancements.Cycle.DoNotResetBottleContent", "Do Not Reset Bottle Contents",
      "AfterEndOfCycleSave, unkeyed (Cycle/EndOfCycle.cpp)", CYCLE_UNKEYED_COUNT(AfterEndOfCycleSave), 1 },
    { "gEnhancements.Cycle.DoNotResetRazorSword", "Do Not Reset Razor Sword",
      "AfterEndOfCycleSave, unkeyed (Cycle/EndOfCycle.cpp)", CYCLE_UNKEYED_COUNT(AfterEndOfCycleSave), 1 },
    { "gEnhancements.Cycle.DoNotResetTimeSpeed", "Do Not Reset Time Speed",
      "AfterEndOfCycleSave, unkeyed (Cycle/EndOfCycle.cpp)", CYCLE_UNKEYED_COUNT(AfterEndOfCycleSave), 1 },
    { "gEnhancements.Cycle.DoNotResetRupees", "(no row: the combo keeps the shared rupees)",
      "AfterEndOfCycleSave, unkeyed (Cycle/EndOfCycle.cpp, held off)", CYCLE_UNKEYED_COUNT(AfterEndOfCycleSave), 0 },
    { "gEnhancements.Cycle.DoNotResetConsumables", "(no row: the combo and Keep Items on Cycle Reset decide)",
      "AfterEndOfCycleSave, unkeyed (Cycle/EndOfCycle.cpp, held off)", CYCLE_UNKEYED_COUNT(AfterEndOfCycleSave), 0 },
    { "gEnhancements.Cycle.KeepExpressMail", "Keep Express Mail", "VB_MSG_SCRIPT_DEL_ITEM (Cycle/KeepExpressMail.cpp)",
      CYCLE_VB_COUNT(VB_MSG_SCRIPT_DEL_ITEM), 1 },
    { "gEnhancements.Cycle.StopOceansideSpiderHouseSquatter", "Stop Oceanside Spider House Squatter",
      "OnFlagSet, unkeyed (Cycle/OceansideSpiderHouseSquatter.cpp)", CYCLE_UNKEYED_COUNT(OnFlagSet), 1 },
    { "gEnhancements.Cycle.OceansideWalletAnyDay", "Oceanside Wallet Any Day",
      "VB_GIVE_ITEM_FROM_OFFER (Cycle/OceansideWalletAnyDay.cpp)", CYCLE_VB_COUNT(VB_GIVE_ITEM_FROM_OFFER), 1 },
};

// The rows above in Phase 5's probe shape. Defined after Phase 12 (SkipKeyProbe is complete there).
const std::vector<SkipKeyProbe>& CycleCheatProbes();
RegisterW6Phase sCycleCheatPhase{ "W6-CYCLE-CHEATS (#1236, #1240)", CycleCheatProbes };

// ---- Phase 5 (#1018-#1022): the Skips & Speed-ups TUs ---------------------
// One probe per SoH-written key. Each registry row names the TUs that put a
// hook there when the key turns on; `expected` is their summed count.
struct SkipRegistry {
    const char* what;
    size_t (*count)();
    size_t expected;
};

struct SkipKeyProbe {
    const char* key;
    const char* row;
    std::vector<SkipRegistry> registries;
    // #1239: 0 = an integer toggle, driven to 1 and back to 0. Otherwise a float key (SoH's voice-pitch slider),
    // driven to this value and cleared afterwards, since an integer write would leave a key its reader ignores.
    float onFloat = 0.0f;
    // W6-CAM-GYRO: keys the W6 drive holds on (1) around this probe, for a TU whose registrar ANDs two keys (the speed
    // modifiers' master and walk / swim enables) or a probe that measures one TU beside another (the debug camera
    // beside Free Look). Set and driven before the baseline is read, put back to 0 and driven after. Empty for every
    // other table, which the drive then treats exactly as before.
    std::vector<const char*> alsoOn = {};
};

#define SKIP_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }
#define SKIP_ACTOR_INIT_COUNT(id) []() { return SettledCountForId<GameInteractor::OnActorInit>(id); }

const std::vector<SkipKeyProbe>& SkipProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gEnhancements.TimeSavers.DisableTitleCard",
          "Disable Title Card",
          { { "VB_SHOW_TITLE_CARD (Cutscenes/HideTitleCards.cpp)", SKIP_VB_COUNT(VB_SHOW_TITLE_CARD), 1 } } },
        { "gEnhancements.TimeSavers.SkipCutscene.Intro",
          "Skip Intro",
          { { "VB_PLAY_TRANSITION_CS (Cutscenes/SkipIntroSequence.cpp)", SKIP_VB_COUNT(VB_PLAY_TRANSITION_CS), 1 } } },
        { "gEnhancements.TimeSavers.SkipCutscene.Entrances",
          "Skip Entrance Cutscenes",
          { { "VB_PLAY_ENTRANCE_CS (Cutscenes/SkipEntranceCutscenes.cpp)", SKIP_VB_COUNT(VB_PLAY_ENTRANCE_CS), 1 },
            { "VB_START_CUTSCENE (Cutscenes/SkipEntranceCutscenes.cpp)", SKIP_VB_COUNT(VB_START_CUTSCENE), 1 } } },
        { "gEnhancements.TimeSavers.SkipCutscene.OnePoint",
          "Skip One Point Cutscenes",
          { { "VB_CAMERA_SET_FOCAL_ACTOR (Cutscenes/SkipOnePointCutscenes.cpp)",
              SKIP_VB_COUNT(VB_CAMERA_SET_FOCAL_ACTOR), 1 },
            { "VB_START_CUTSCENE (Cutscenes/SkipOnePointCutscenes.cpp)", SKIP_VB_COUNT(VB_START_CUTSCENE), 1 } } },
        // The Story key. Per registry, the contributing TUs (StoryCutscenes/ unless noted):
        //   VB_START_CUTSCENE 14 = Biggoron, DefeatCaptain, HealingMikau, IkanaCurse x2 (Pamela, Sharp),
        //     PrincessDelivery, RaisingWoodfall, StoppingMoon, WakingAndRidingTurtle (9, #1022) +
        //     LearningElegy, LearningGoronLullaby, LearningNewWaveBossaNova, LearningSonataOfAwakening,
        //     LearningSongOfStorms (5, #1071).
        //   VB_QUEUE_CUTSCENE 4 = BombBagTheft, HealingDarmani, IkanaCurse (3, #1022) + LearningEponasSong (#1071).
        //   VB_PLAY_TRANSITION_CS 5 = ClockTowerOpen, FirstSongOfTimeFlashbacks, MilkRun, MoonCrash (4, #1022) +
        //     SkipGiantsChamber (already linked).
        //   VB_GIVE_ITEM_FROM_OFFER 1 = SkipGiantsChamber (already linked, CVAR && !IS_RANDO).
        //   The 1-of-1 buckets: VB_SAKON_TAKE_DAMAGE (BombBagTheft), VB_CLOCK_TOWER_OPENING_CONSIDER_THIS_FIRST_CYCLE
        //     (ClockTowerOpen), VB_PLAY_DEFEAT_CAPTAIN_SEQUENCE (DefeatCaptain), VB_PLAY_SONG_OF_TIME_CS
        //     (LearningSongOfTime), OnActorInit[DM_STK] and [DM_CHAR02] (ClockTowerSkullKidEncounter),
        //     OnActorInit[EN_PO_COMPOSER] (IkanaCurse).
        { "gEnhancements.TimeSavers.SkipCutscene.Story",
          "Skip Story Cutscenes",
          { { "VB_START_CUTSCENE", SKIP_VB_COUNT(VB_START_CUTSCENE), 14 },
            { "VB_QUEUE_CUTSCENE", SKIP_VB_COUNT(VB_QUEUE_CUTSCENE), 4 },
            { "VB_PLAY_TRANSITION_CS", SKIP_VB_COUNT(VB_PLAY_TRANSITION_CS), 5 },
            { "VB_GIVE_ITEM_FROM_OFFER", SKIP_VB_COUNT(VB_GIVE_ITEM_FROM_OFFER), 1 },
            { "VB_SAKON_TAKE_DAMAGE (SkipBombBagTheftCutscene.cpp)", SKIP_VB_COUNT(VB_SAKON_TAKE_DAMAGE), 1 },
            { "VB_CLOCK_TOWER_OPENING_CONSIDER_THIS_FIRST_CYCLE (SkipClockTowerOpen.cpp)",
              SKIP_VB_COUNT(VB_CLOCK_TOWER_OPENING_CONSIDER_THIS_FIRST_CYCLE), 1 },
            { "VB_PLAY_DEFEAT_CAPTAIN_SEQUENCE (SkipDefeatCaptainSequence.cpp)",
              SKIP_VB_COUNT(VB_PLAY_DEFEAT_CAPTAIN_SEQUENCE), 1 },
            { "VB_PLAY_SONG_OF_TIME_CS (SkipLearningSongOfTime.cpp)", SKIP_VB_COUNT(VB_PLAY_SONG_OF_TIME_CS), 1 },
            { "OnActorInit[DM_STK] (SkipClockTowerSkullKidEncounter.cpp)", SKIP_ACTOR_INIT_COUNT(ACTOR_DM_STK), 1 },
            { "OnActorInit[DM_CHAR02] (SkipClockTowerSkullKidEncounter.cpp)", SKIP_ACTOR_INIT_COUNT(ACTOR_DM_CHAR02),
              1 },
            { "OnActorInit[EN_PO_COMPOSER] (SkipIkanaCurseCutscenes.cpp)", SKIP_ACTOR_INIT_COUNT(ACTOR_EN_PO_COMPOSER),
              1 } } },
    };
    return probes;
}

// ---- W6-MINIGAMES (#1236): MM's minigame TUs --------------------------------
// One probe per key; each TU registers only through a file-scope RegisterShipInitFunc. Attributed by registry content:
// every bucket is keyed on a VB id, an actor id or a text id, and the delta is measured with every other key off, so
// only the TU behind the probed key can move it. Per key, the TU: Timesavers/BombersHideAndSeek.cpp,
// Minigames/SwordsmanSchool.cpp, HoneyAndDarling.cpp (one registrar on its three keys), Archery.cpp (Town, Swamp and
// Boat scores, Koume's health, Invincible; the Swamp bonus VB is Skip Misc Interactions' since 2Ship b41f365aa),
// RomaniTargetPractice.cpp, AlwaysWinDoggyRace.cpp, CuccoShackCuccoCount.cpp, SkipHorseRace.cpp, BeaverRace.cpp (two
// keys), DifficultyOptions/GoronRace.cpp, TreasureChestShopFullMaze.cpp and MarkShootingGalleryOctoroks.cpp.
//
// Most of these are sliders whose default (MM's vanilla value) is the one value that disarms them: they arm while the
// key differs from it, so the drive's "off" (0) would arm them too. Every count below first puts each such key that
// reads 0 back to its default (cleared) and re-drives it, the Zora Egg Count shape: 0 before the drive, +1 while the
// drive holds the probed key at 1 (a one-point target), and every key is left cleared and disarmed by the counts after
// the drive. Goron Race's 1 is Balanced, its rubber-band leg; its Skip leg (2) shares the one registrar, so the
// transition bucket must stay put.
constexpr const char* kW6MinigameDefaultKeys[] = {
    "gEnhancements.Minigames.BombersHideAndSeek",   "gEnhancements.Minigames.SwordsmanSchoolScore",
    "gEnhancements.Minigames.HoneyAndDarlingDay1",  "gEnhancements.Minigames.HoneyAndDarlingDay2",
    "gEnhancements.Minigames.HoneyAndDarlingDay3",  "gEnhancements.Minigames.TownArcheryScore",
    "gEnhancements.Minigames.SwampArcheryScore",    "gEnhancements.Minigames.RomaniTargetPractice",
    "gEnhancements.Minigames.CuccoShackCuccoCount", "gEnhancements.Minigames.BeaverRaceRingsCollected",
    "gEnhancements.Minigames.BoatArcheryScore",     "gEnhancements.Minigames.BoatArcheryHealth",
};

void SettleW6MinigameDefaults() {
    for (const char* key : kW6MinigameDefaultKeys) {
        if (CVarGetInteger(key, -1) == 0) {
            CVarClear(key);
            ShipInit::Init(key);
        }
    }
}

template <typename H> size_t W6MinigameCount(int32_t forId) {
    SettleW6MinigameDefaults();
    return SettledCountForId<H>(forId);
}

#define W6_MINIGAME_VB_COUNT(vb) []() { return W6MinigameCount<GameInteractor::ShouldVanillaBehavior>(vb); }
#define W6_MINIGAME_UPDATE_COUNT(id) []() { return W6MinigameCount<GameInteractor::ShouldActorUpdate>(id); }

const std::vector<SkipKeyProbe>& W6MinigameProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gEnhancements.Minigames.BombersHideAndSeek",
          "Bombers Hide-and-Seek",
          { { "ShouldActorUpdate[EN_BOMJIMB] (Timesavers/BombersHideAndSeek.cpp)",
              W6_MINIGAME_UPDATE_COUNT(ACTOR_EN_BOMJIMB), 1 } } },
        { "gEnhancements.Minigames.SwordsmanSchoolScore",
          "Swordsman School",
          { { "ShouldActorUpdate[EN_KENDO_JS] (Minigames/SwordsmanSchool.cpp)",
              W6_MINIGAME_UPDATE_COUNT(ACTOR_EN_KENDO_JS), 1 } } },
        { "gEnhancements.Minigames.HoneyAndDarlingDay1",
          "Honey & Darling Day 1",
          { { "VB_HONEY_AND_DARLING_MINIGAME_FINISH (Minigames/HoneyAndDarling.cpp)",
              W6_MINIGAME_VB_COUNT(VB_HONEY_AND_DARLING_MINIGAME_FINISH), 1 } } },
        { "gEnhancements.Minigames.HoneyAndDarlingDay2",
          "Honey & Darling Day 2",
          { { "VB_HONEY_AND_DARLING_MINIGAME_FINISH (Minigames/HoneyAndDarling.cpp)",
              W6_MINIGAME_VB_COUNT(VB_HONEY_AND_DARLING_MINIGAME_FINISH), 1 } } },
        { "gEnhancements.Minigames.HoneyAndDarlingDay3",
          "Honey & Darling Day 3",
          { { "VB_HONEY_AND_DARLING_MINIGAME_FINISH (Minigames/HoneyAndDarling.cpp)",
              W6_MINIGAME_VB_COUNT(VB_HONEY_AND_DARLING_MINIGAME_FINISH), 1 } } },
        { "gEnhancements.Minigames.TownArcheryScore",
          "Town Archery Score",
          { { "ShouldActorUpdate[EN_SYATEKI_MAN] (Minigames/Archery.cpp, Town)",
              W6_MINIGAME_UPDATE_COUNT(ACTOR_EN_SYATEKI_MAN), 1 } } },
        { "gEnhancements.Minigames.SwampArcheryScore",
          "Swamp Archery Score",
          { { "ShouldActorUpdate[EN_SYATEKI_MAN] (Minigames/Archery.cpp, Swamp)",
              W6_MINIGAME_UPDATE_COUNT(ACTOR_EN_SYATEKI_MAN), 1 } } },
        { "gEnhancements.Minigames.RomaniTargetPractice",
          "Romani Target Practice",
          { { "VB_WIN_ROMANI_PRACTICE (Minigames/RomaniTargetPractice.cpp)",
              W6_MINIGAME_VB_COUNT(VB_WIN_ROMANI_PRACTICE), 1 } } },
        { "gEnhancements.Minigames.AlwaysWinDoggyRace",
          "Always Win Doggy Race",
          { { "VB_DOGGY_RACE_SET_MAX_SPEED (Minigames/AlwaysWinDoggyRace.cpp)",
              W6_MINIGAME_VB_COUNT(VB_DOGGY_RACE_SET_MAX_SPEED), 1 } } },
        { "gEnhancements.Minigames.CuccoShackCuccoCount",
          "Cucco Shack Count",
          { { "ShouldActorUpdate[EN_HS] (Minigames/CuccoShackCuccoCount.cpp)", W6_MINIGAME_UPDATE_COUNT(ACTOR_EN_HS),
              1 } } },
        { "gEnhancements.Minigames.SkipHorseRace",
          "Skip Gorman Horse Race",
          { { "VB_PLAY_TRANSITION_CS (Minigames/SkipHorseRace.cpp)", W6_MINIGAME_VB_COUNT(VB_PLAY_TRANSITION_CS),
              1 } } },
        { "gEnhancements.Minigames.BeaverRaceRingsCollected",
          "Beaver Race Rings",
          { { "ShouldActorUpdate[EN_AZ] (Minigames/BeaverRace.cpp, rings)", W6_MINIGAME_UPDATE_COUNT(ACTOR_EN_AZ),
              1 } } },
        { "gEnhancements.Minigames.SkipLittleBeaver",
          "Skip Little Beaver Races",
          { { "ShouldActorUpdate[EN_AZ] (Minigames/BeaverRace.cpp, speed-up)", W6_MINIGAME_UPDATE_COUNT(ACTOR_EN_AZ),
              1 },
            { "OnOpenText[0x10D6] (Minigames/BeaverRace.cpp)",
              []() { return W6MinigameCount<GameInteractor::OnOpenText>(0x10D6); }, 1 },
            { "OnOpenText[0x10FA] (Minigames/BeaverRace.cpp)",
              []() { return W6MinigameCount<GameInteractor::OnOpenText>(0x10FA); }, 1 } } },
        { "gEnhancements.DifficultyOptions.GoronRace",
          "Goron Race (Balanced)",
          { { "VB_GORON_RACE_RUBBERBANDING (DifficultyOptions/GoronRace.cpp)",
              W6_MINIGAME_VB_COUNT(VB_GORON_RACE_RUBBERBANDING), 1 },
            { "VB_PLAY_TRANSITION_CS: the Skip leg stays off at Balanced (DifficultyOptions/GoronRace.cpp)",
              W6_MINIGAME_VB_COUNT(VB_PLAY_TRANSITION_CS), 0 } } },
        { "gEnhancements.Minigames.BoatArcheryScore",
          "Boat Archery Score",
          { { "OnActorInit[EN_DNH] (Minigames/Archery.cpp, Boat)",
              []() { return W6MinigameCount<GameInteractor::OnActorInit>(ACTOR_EN_DNH); }, 1 } } },
        { "gEnhancements.Minigames.BoatArcheryHealth",
          "Koume's Health",
          { { "VB_FAIL_BOAT_ARCHERY (Minigames/Archery.cpp, Koume's health)",
              W6_MINIGAME_VB_COUNT(VB_FAIL_BOAT_ARCHERY), 1 },
            { "OnOpenText[0x0877] (Minigames/Archery.cpp, Koume's health)",
              []() { return W6MinigameCount<GameInteractor::OnOpenText>(0x0877); }, 1 } } },
        { "gEnhancements.Minigames.BoatArcheryInvincible",
          "Invincible Koume",
          { { "VB_KOUME_TAKE_DAMAGE (Minigames/Archery.cpp, Invincible)", W6_MINIGAME_VB_COUNT(VB_KOUME_TAKE_DAMAGE),
              1 } } },
        { "gEnhancements.Minigames.TreasureChestShopShowFullMaze",
          "Treasure Shop Maze",
          { { "OnActorUpdate[OBJ_TAKARAYA_WALL] (Minigames/TreasureChestShopFullMaze.cpp)",
              []() { return W6MinigameCount<GameInteractor::OnActorUpdate>(ACTOR_OBJ_TAKARAYA_WALL); }, 1 } } },
        { "gEnhancements.Minigames.MarkShootingGalleryOctoroks",
          "Mark Gallery Octoroks",
          { { "OnActorDraw[EN_SYATEKI_OKUTA] (Minigames/MarkShootingGalleryOctoroks.cpp)",
              []() { return W6MinigameCount<GameInteractor::OnActorDraw>(ACTOR_EN_SYATEKI_OKUTA); }, 1 } } },
    };
    return probes;
}

RegisterW6Phase sW6MinigamePhase{ "W6-MINIGAMES (#1236)", W6MinigameProbes };

// Puts every probed key back to 0 and re-drives it, so the registrants a probe
// armed are queued for removal and the row leaves no hook behind.
void ResetSkipKeys() {
    for (const auto& probe : SkipProbes()) {
        CVarSetInteger(probe.key, 0);
        ShipInit::Init(probe.key);
    }
    for (const auto& probe : SkipProbes()) {
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
}

// ---- W6-TIMESAVERS (#1236, #1240): MM's dialogue, time-saver and pause-save TUs
// -------------------------------------- One probe per MM key a hosted row writes, plus the shared Debug Mode key, the
// third of Fixes/BgmReplay.cpp's gates (driven here so ZeroW6PhaseKeys holds it off and the other two attribute
// BgmReplay exactly). Per registry, the TUs: Dialogue/FastBankSelection.cpp, Dialogue/AutoBombersCode.cpp,
// Timesavers/SwampBoatSkip.cpp, GalleryTwofer.cpp, MarineLabHP.cpp, DampeDiggingSkip.cpp (two actor buckets),
// FasterSceneTransitions.cpp, AutoBankDeposit.cpp, Minigames/SkipPowderKegCertification.cpp (its OnOpenText leg is
// !IS_RANDO; this phase runs on a vanilla save), Minigames/SkipBalladOfWindfish.cpp, Saving/PauseSave.cpp, and
// Fixes/BgmReplay.cpp under all three of its keys. Fast Text has no TU (z_message.c reads it), so it has no probe.
#define TS_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }
#define TS_ACTOR_UPDATE_COUNT(id) []() { return SettledCountForId<GameInteractor::OnActorUpdate>(id); }

const std::vector<SkipKeyProbe>& TimesaverProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gEnhancements.Dialogue.FastBankSelection",
          "Fast Bank Selection",
          { { "OnActorUpdate[EN_GINKO_MAN] (Dialogue/FastBankSelection.cpp)", TS_ACTOR_UPDATE_COUNT(ACTOR_EN_GINKO_MAN),
              1 } } },
        { "gEnhancements.Dialogue.AutoBombersCode",
          "Auto Bombers' Code",
          { { "OnActorUpdate[EN_BOMBERS2] (Dialogue/AutoBombersCode.cpp)", TS_ACTOR_UPDATE_COUNT(ACTOR_EN_BOMBERS2),
              1 } } },
        { "gEnhancements.Timesavers.SwampBoatSpeed",
          "Swamp Boat Timesaver",
          { { "OnActorUpdate[BG_INGATE] (Timesavers/SwampBoatSkip.cpp)", TS_ACTOR_UPDATE_COUNT(ACTOR_BG_INGATE),
              1 } } },
        { "gEnhancements.Timesavers.GalleryTwofer",
          "Both Gallery Rewards",
          { { "OnFlagSet, unkeyed (Timesavers/GalleryTwofer.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnFlagSet>(); }, 1 } } },
        { "gEnhancements.Timesavers.MarineLabHP",
          "Fast Marine Lab Fish",
          { { "OnActorInit[EN_FISH2] (Timesavers/MarineLabHP.cpp)",
              []() { return SettledCountForId<GameInteractor::OnActorInit>(ACTOR_EN_FISH2); }, 1 } } },
        { "gEnhancements.Timesavers.DampeDiggingSkip",
          "Fast Dampe Flame Digging",
          { { "OnActorUpdate[EN_TK] (Timesavers/DampeDiggingSkip.cpp)", TS_ACTOR_UPDATE_COUNT(ACTOR_EN_TK), 1 },
            { "OnActorUpdate[EN_BIGPO] (Timesavers/DampeDiggingSkip.cpp)", TS_ACTOR_UPDATE_COUNT(ACTOR_EN_BIGPO),
              1 } } },
        { "gEnhancements.Timesavers.FasterSceneTransitions",
          "Faster Scene Transitions",
          { { "VB_SETUP_TRANSITION (Timesavers/FasterSceneTransitions.cpp)", TS_VB_COUNT(VB_SETUP_TRANSITION), 1 },
            { "VB_PLAY_SCENE_SEQUENCE (Fixes/BgmReplay.cpp)", TS_VB_COUNT(VB_PLAY_SCENE_SEQUENCE), 1 } } },
        { "gEnhancements.Timesavers.PowderKegCertification",
          "Skip Powder Keg Certification",
          { { "VB_EXEC_MSG_EVENT (Minigames/SkipPowderKegCertification.cpp)", TS_VB_COUNT(VB_EXEC_MSG_EVENT), 1 },
            { "OnOpenText[0x0C86] (Minigames/SkipPowderKegCertification.cpp)",
              []() { return SettledCountForId<GameInteractor::OnOpenText>(0x0C86); }, 1 } } },
        { "gEnhancements.Timesavers.SkipBalladOfWindfish",
          "Skip Ballad of Windfish",
          { { "VB_BALLAD_PLAYED_FORM (Minigames/SkipBalladOfWindfish.cpp)", TS_VB_COUNT(VB_BALLAD_PLAYED_FORM), 1 } } },
        { "gEnhancements.Timesavers.AutoBankDeposit",
          "Auto Bank Deposit",
          { { "VB_DISCARD_EXCESS_RUPEES (Timesavers/AutoBankDeposit.cpp)", TS_VB_COUNT(VB_DISCARD_EXCESS_RUPEES),
              1 } } },
        { "gEnhancements.Saving.PauseSave",
          "Pause Menu Save",
          { { "VB_SAVE_ON_B_BUTTON_IN_PAUSE_MENU (Saving/PauseSave.cpp)",
              TS_VB_COUNT(VB_SAVE_ON_B_BUTTON_IN_PAUSE_MENU), 1 },
            { "VB_PLAY_SCENE_SEQUENCE (Fixes/BgmReplay.cpp)", TS_VB_COUNT(VB_PLAY_SCENE_SEQUENCE), 1 } } },
        { "gDeveloperTools.DebugEnabled",
          "Debug Mode (BgmReplay's third gate)",
          { { "VB_PLAY_SCENE_SEQUENCE (Fixes/BgmReplay.cpp)", TS_VB_COUNT(VB_PLAY_SCENE_SEQUENCE), 1 } } },
    };
    return probes;
}

RegisterW6Phase sTimesaverPhase{ "W6-TIMESAVERS (#1236)", TimesaverProbes };

// ---- Phase 6 (#1010-#1017): the eight enhancement TUs ----------------------
// Same shape as Phase 5 (SkipKeyProbe). `expected` may be 0: that row asserts a
// registry does NOT grow when the key is driven (the EnemyHealthBars OnActorInit
// once-only registration).
#define ENH_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }

const std::vector<SkipKeyProbe>& EnhProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gEnhancements.FastChests",
          "Fast Chests",
          { { "VB_PLAY_SLOW_CHEST_CS (Timesavers/FastChests.cpp)", ENH_VB_COUNT(VB_PLAY_SLOW_CHEST_CS), 1 } } },
        { "gEnhancements.EnemyHealthBar",
          "Enemy Health Bars",
          { { "OnInterfaceDrawStart (Graphics/EnemyHealthBars.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnInterfaceDrawStart>(); }, 1 },
            { "OnActorInit, unkeyed: must not grow per toggle (Graphics/EnemyHealthBars.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnActorInit>(); }, 0 } } },
        { "gEnhancements.BowReticle",
          "Aiming Reticle for the Bow/Slingshot",
          { { "OnPlayerPostLimbDraw[PLAYER_LIMB_RIGHT_HAND] (Graphics/BowReticle.cpp)",
              []() { return SettledCountForId<GameInteractor::OnPlayerPostLimbDraw>(PLAYER_LIMB_RIGHT_HAND); }, 1 } } },
        { "gEnhancements.DisableBlackBars",
          "Disable Black Bar Letterboxes",
          { { "VB_DISABLE_LETTERBOX (Graphics/DisableBlackBars.cpp)", ENH_VB_COUNT(VB_DISABLE_LETTERBOX), 1 } } },
        { "gEnhancements.InstantPutaway",
          "Instant Putaway",
          { { "VB_RESET_PUTAWAY_TIMER (Player/InstantPutaway.cpp)", ENH_VB_COUNT(VB_RESET_PUTAWAY_TIMER), 1 } } },
        { "gEnhancements.ItemUnequip",
          "Unequip C-Items on Re-press",
          { { "VB_KALEIDO_EQUIP_ITEM_TO_BUTTON (Equipment/ItemUnequip.cpp)",
              ENH_VB_COUNT(VB_KALEIDO_EQUIP_ITEM_TO_BUTTON), 1 } } },
        { "gEnhancements.DpadEquips",
          "D-pad Equips (the dpad page-switch half of Equipment/ItemUnequip.cpp)",
          { { "VB_KALEIDO_SWITCH_PAGE_WITH_DPAD (Equipment/ItemUnequip.cpp)",
              ENH_VB_COUNT(VB_KALEIDO_SWITCH_PAGE_WITH_DPAD), 1 } } },
        { "gEnhancements.PauseBufferWindow",
          "Pause Buffer Input Window",
          { { "VB_KALEIDO_UNPAUSE_CLOSE (Restorations/PauseBufferInputs.cpp)", ENH_VB_COUNT(VB_KALEIDO_UNPAUSE_CLOSE),
              1 },
            { "OnGameStateMainStart (Restorations/PauseBufferInputs.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnGameStateMainStart>(); }, 1 } } },
        { "gEnhancements.HyperEnemies",
          "Hyper Enemies",
          { { "OnActorUpdate, unkeyed (DifficultyOptions/HyperEnemies.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnActorUpdate>(); }, 1 } } },
    };
    return probes;
}

// ---- W6-MASKS-SONGS (#1236, #1240): MM's Masks and Ocarina TUs ----------------
// One probe per key; each TU registers only through a file-scope RegisterShipInitFunc. Attributed by registry content:
// every bucket is keyed on a VB id, an actor id, a limb or a pause page, or is an unkeyed registry no other W6 key
// arms, and the delta is measured with every other key off, so only the TU behind the probed key can move it (the
// unconditional registrants on the same buckets, Rando/ForeignMaskMM.cpp's head draw and player update among them, are
// in both counts). Pause Owl Warp's TU was already linked (z_kaleido_*.c calls its extern "C" accessor); its probe is
// held here so a link change cannot drop its registrar unseen now that a row writes its key.
#define W6_MASKS_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }

constexpr const char* kW6ZoraEggCountCVar = "gEnhancements.Songs.ZoraEggCount";

const std::vector<SkipKeyProbe>& W6MasksSongsProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gEnhancements.Masks.EquipWhileSwimming",
          "Equippable While Swimming",
          { { "VB_USE_ITEM_CONSIDER_ITEM_ACTION (Masks/EquipWhileSwimming.cpp)",
              W6_MASKS_VB_COUNT(VB_USE_ITEM_CONSIDER_ITEM_ACTION), 1 },
            { "VB_DISABLE_ITEM_UNDERWATER (Masks/EquipWhileSwimming.cpp)",
              W6_MASKS_VB_COUNT(VB_DISABLE_ITEM_UNDERWATER), 1 } } },
        { "gEnhancements.Masks.BlastMaskKeg",
          "Blast Mask Has Powder Keg Force",
          { { "ShouldActorInit[ACTOR_EN_BOM] (Masks/BlastMaskKeg.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldActorInit>(ACTOR_EN_BOM); }, 1 } } },
        { "gEnhancements.Masks.FastTransformation",
          "Fast Transformation",
          { { "VB_PREVENT_MASK_TRANSFORMATION_CS (Masks/FastTransformation.cpp)",
              W6_MASKS_VB_COUNT(VB_PREVENT_MASK_TRANSFORMATION_CS), 1 } } },
        { "gEnhancements.Masks.FierceDeitysAnywhere",
          "Fierce Deity's Mask Anywhere",
          { { "VB_DISABLE_FD_MASK (Masks/FierceDeityAnywhere.cpp)", W6_MASKS_VB_COUNT(VB_DISABLE_FD_MASK), 1 },
            { "VB_DAMAGE_EFFECT (Masks/FierceDeityAnywhere.cpp)", W6_MASKS_VB_COUNT(VB_DAMAGE_EFFECT), 1 },
            { "VB_BE_NEAR_DOOR (Masks/FierceDeityAnywhere.cpp)", W6_MASKS_VB_COUNT(VB_BE_NEAR_DOOR), 1 },
            { "ShouldActorUpdate[ACTOR_EN_BIGOKUTA] (Masks/FierceDeityAnywhere.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldActorUpdate>(ACTOR_EN_BIGOKUTA); }, 1 },
            { "ShouldActorInit[ACTOR_EN_CLEAR_TAG] (Masks/FierceDeityAnywhere.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldActorInit>(ACTOR_EN_CLEAR_TAG); }, 1 } } },
        // UpdatePersistentMasksState unregisters its two id-keyed hooks before it registers them again, so driving the
        // key twice settles at +1 on each; with the key off it unregisters them and turns the open file's hood off.
        { "gEnhancements.Masks.PersistentBunnyHood.Enabled",
          "Persistent Bunny Hood",
          { { "OnPlayerPostLimbDraw[PLAYER_LIMB_HEAD] (Masks/PersistentMasks.cpp)",
              []() { return SettledCountForId<GameInteractor::OnPlayerPostLimbDraw>(PLAYER_LIMB_HEAD); }, 1 },
            { "BeforeKaleidoDrawPage[PAUSE_MASK] (Masks/PersistentMasks.cpp)",
              []() { return SettledCountForId<GameInteractor::BeforeKaleidoDrawPage>(PAUSE_MASK); }, 1 },
            { "VB_CONSIDER_BUNNY_HOOD_EQUIPPED (Masks/PersistentMasks.cpp)",
              W6_MASKS_VB_COUNT(VB_CONSIDER_BUNNY_HOOD_EQUIPPED), 1 },
            { "VB_GET_ITEM_ACTION_FROM_MASK (Masks/PersistentMasks.cpp)",
              W6_MASKS_VB_COUNT(VB_GET_ITEM_ACTION_FROM_MASK), 1 } } },
        { "gEnhancements.Masks.NoBlastMaskCooldown",
          "No Blast Mask Cooldown",
          { { "VB_SET_BLAST_MASK_COOLDOWN_TIMER (Masks/NoBlastMaskCooldown.cpp)",
              W6_MASKS_VB_COUNT(VB_SET_BLAST_MASK_COOLDOWN_TIMER), 1 } } },
        { "gEnhancements.Masks.GoronRollingIgnoresMagic",
          "Goron Rolling Ignores Magic",
          { { "VB_GORON_ROLL_CONSUME_MAGIC (Masks/GoronRollingIgnoresMagic.cpp)",
              W6_MASKS_VB_COUNT(VB_GORON_ROLL_CONSUME_MAGIC), 1 },
            { "VB_GORON_ROLL_DISABLE_SPIKE_MODE (Masks/GoronRollingIgnoresMagic.cpp)",
              W6_MASKS_VB_COUNT(VB_GORON_ROLL_DISABLE_SPIKE_MODE), 1 },
            { "VB_GORON_ROLL_INCREASE_SPIKE_LEVEL (Masks/GoronRollingIgnoresMagic.cpp)",
              W6_MASKS_VB_COUNT(VB_GORON_ROLL_INCREASE_SPIKE_LEVEL), 1 } } },
        // #1926 (tracker #1755, 2Ship upstream PR 1818): Goron Spikes Require Shield, answered by Ignores Magic's
        // charge and spike hooks while every other W6 key is held off.
        { "gEnhancements.Masks.GoronRollingSpikesRequireShield",
          "Goron Spikes Require Shield",
          { { "VB_GORON_ROLL_DISABLE_SPIKE_MODE (Masks/GoronRollingIgnoresMagic.cpp)",
              W6_MASKS_VB_COUNT(VB_GORON_ROLL_DISABLE_SPIKE_MODE), 1 },
            { "VB_GORON_ROLL_INCREASE_SPIKE_LEVEL (Masks/GoronRollingIgnoresMagic.cpp)",
              W6_MASKS_VB_COUNT(VB_GORON_ROLL_INCREASE_SPIKE_LEVEL), 1 } } },
        { "gEnhancements.Masks.GoronRollingFastSpikes",
          "Goron Rolling Fast Spikes",
          { { "VB_GORON_ROLL_INCREASE_SPIKE_LEVEL (Masks/GoronRollingFastSpikes.cpp)",
              W6_MASKS_VB_COUNT(VB_GORON_ROLL_INCREASE_SPIKE_LEVEL), 1 } } },
        // #1426: Lenient Goron Spikes, this project's own TU. Its verdicts and its IS_RANDO default are
        // mm_runtime_parity_test.cpp's; this probe holds its link. The landing VB has no other registrant.
        { "gEnhancements.Masks.GoronRollingLenientSpikes",
          "Lenient Goron Spikes",
          { { "VB_GORON_ROLL_INCREASE_SPIKE_LEVEL (Masks/GoronRollingLenientSpikes.cpp)",
              W6_MASKS_VB_COUNT(VB_GORON_ROLL_INCREASE_SPIKE_LEVEL), 1 },
            { "VB_GORON_ROLL_DISABLE_SPIKE_MODE (Masks/GoronRollingLenientSpikes.cpp)",
              W6_MASKS_VB_COUNT(VB_GORON_ROLL_DISABLE_SPIKE_MODE), 1 },
            { "VB_GORON_ROLL_RESET_SPIKE_LEVEL_ON_LANDING (Masks/GoronRollingLenientSpikes.cpp)",
              W6_MASKS_VB_COUNT(VB_GORON_ROLL_RESET_SPIKE_LEVEL_ON_LANDING), 1 } } },
        { "gEnhancements.Songs.PauseOwlWarp",
          "Pause Owl Warp",
          { { "OnKaleidoUpdate, unkeyed (Songs/PauseOwlWarp.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnKaleidoUpdate>(); }, 1 } } },
        { "gEnhancements.Songs.BetterOwlWarpMenu",
          "Better Owl Warp Menu",
          { { "VB_OWL_WARP_MENU_USE_LINEAR_CURSOR (Songs/BetterOwlWarpMenu.cpp)",
              W6_MASKS_VB_COUNT(VB_OWL_WARP_MENU_USE_LINEAR_CURSOR), 1 } } },
        { "gEnhancements.Songs.EnableSunsSong",
          "Enable Sun's Song",
          { { "VB_SONG_AVAILABLE_TO_PLAY (Songs/EnableSunsSong.cpp)", W6_MASKS_VB_COUNT(VB_SONG_AVAILABLE_TO_PLAY),
              1 } } },
        // A slider whose default (7, every egg) is the one value that disarms it: ZoraEggCount.cpp arms while the key
        // is not 7, so the drive's "off" (0) would arm it too. This count first puts a 0 back to the default (cleared,
        // so 7) and re-drives it, then reads the bucket: 0 before the drive, +1 while the drive holds the key at 1 (one
        // egg), and the key is left cleared and disarmed by every count after the drive. Without the TU in the link
        // nothing arms and the probe is red.
        { kW6ZoraEggCountCVar,
          "Zora Eggs for Bossa Nova",
          { { "OnActorUpdate[ACTOR_EN_MK] (Songs/ZoraEggCount.cpp)",
              []() {
                  if (CVarGetInteger(kW6ZoraEggCountCVar, 7) == 0) {
                      CVarClear(kW6ZoraEggCountCVar);
                      ShipInit::Init(kW6ZoraEggCountCVar);
                  }
                  return SettledCountForId<GameInteractor::OnActorUpdate>(ACTOR_EN_MK);
              },
              1 } } },
        { "gEnhancements.Songs.FasterSongPlayback",
          "Faster Song Playback",
          { { "OnActorUpdate[ACTOR_PLAYER] (Songs/FasterSongPlayback.cpp)",
              []() { return SettledCountForId<GameInteractor::OnActorUpdate>(ACTOR_PLAYER); }, 1 },
            { "ShouldActorInit[ACTOR_EFF_CHANGE] (Songs/FasterSongPlayback.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldActorInit>(ACTOR_EFF_CHANGE); }, 1 },
            { "VB_ELEGY_STATUE_FADE_IN_OUT (Songs/FasterSongPlayback.cpp)",
              W6_MASKS_VB_COUNT(VB_ELEGY_STATUE_FADE_IN_OUT), 1 } } },
        { "gEnhancements.Songs.SkipSoaringCutscene",
          "Skip Soaring Cutscene",
          { { "ShouldActorInit[ACTOR_EN_TEST7] (Songs/SkipSoaringCutscene.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldActorInit>(ACTOR_EN_TEST7); }, 1 } } },
        { "gEnhancements.Player.UnderwaterOcarina",
          "Underwater Ocarina",
          { { "VB_DISABLE_ITEM_UNDERWATER (Player/UnderwaterOcarina.cpp)",
              W6_MASKS_VB_COUNT(VB_DISABLE_ITEM_UNDERWATER), 1 } } },
    };
    return probes;
}

RegisterW6Phase sW6MasksSongsPhase{ "W6-MASKS-SONGS (#1236, #1240)", W6MasksSongsProbes };

// Puts every probed key back to 0 and re-drives it, so the registrants a probe
// armed are queued for removal and the row leaves no hook behind.
void ResetEnhKeys() {
    for (const auto& probe : EnhProbes()) {
        CVarSetInteger(probe.key, 0);
        ShipInit::Init(probe.key);
    }
    for (const auto& probe : EnhProbes()) {
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
}

// ---- W6-PLAYER (#1236): MM's Player, Equipment and PlayerActions TUs ---------
// One probe per key; each TU registers only through a file-scope RegisterShipInitFunc. Attributed by registry
// content: every bucket below is keyed on a VB id, an actor id or a text id, and the delta is measured with every
// other key off, so only the TU behind the probed key can move it. ShouldActorInit[EN_ITEM00] also holds
// CustomItem's unconditional registrant, JPGrottos' (forced off) and the rando EnItem00 leg: the harness configuration
// forces ChuDrops off before MM_Rando_Init (kChuDropsCVar) and ZeroW6PhaseKeys does again, so the exactly-one probe
// (FAIL 7) runs honest; this phase turns ChuDrops on, measures +1 and clears it.
#define W6_PLAYER_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }

constexpr const char* kW6PlayerClimbSpeedCVar = "gEnhancements.Player.ClimbSpeed";

const std::vector<SkipKeyProbe>& W6PlayerProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gEnhancements.Player.FastFlowerLaunch",
          "Fast Deku Flower Launch",
          { { "OnActorUpdate[ACTOR_PLAYER] (Player/FastFlowerLaunch.cpp)",
              []() { return SettledCountForId<GameInteractor::OnActorUpdate>(ACTOR_PLAYER); }, 1 } } },
        { "gEnhancements.Player.InfiniteDekuHopping",
          "Infinite Deku Hopping",
          { { "VB_DEKU_LINK_SPIN_ON_LAST_HOP (Player/InfiniteDekuHopping.cpp)",
              W6_PLAYER_VB_COUNT(VB_DEKU_LINK_SPIN_ON_LAST_HOP), 1 },
            { "VB_APPLY_AIR_CONTROL (Player/InfiniteDekuHopping.cpp)", W6_PLAYER_VB_COUNT(VB_APPLY_AIR_CONTROL),
              1 } } },
        { "gEnhancements.Player.FierceDeityPutaway",
          "Fierce Deity Putaway",
          { { "VB_SHOULD_PUTAWAY (Player/FierceDeityPutaway.cpp)", W6_PLAYER_VB_COUNT(VB_SHOULD_PUTAWAY), 1 },
            { "VB_FD_ALWAYS_WIELD_SWORD (Player/FierceDeityPutaway.cpp)", W6_PLAYER_VB_COUNT(VB_FD_ALWAYS_WIELD_SWORD),
              1 } } },
        // A slider: ClimbSpeed.cpp arms only past 1x (`CVAR > 1`), and the W6 drive turns a key "on" with 1. So this
        // count, read while the drive holds the key at 1, first re-drives it at 2x (the slider's lowest armed value),
        // and reads the bucket there; the drive's own "off" (0) then disarms it. Before the drive the key is 0 and the
        // count is a plain read. Without the TU in the link the re-drive arms nothing and the probe is red.
        { kW6PlayerClimbSpeedCVar,
          "MM Vine/Ladder Climb Speed",
          { { "VB_SET_CLIMB_SPEED at 2x (Player/ClimbSpeed.cpp)",
              []() {
                  if (CVarGetInteger(kW6PlayerClimbSpeedCVar, 0) == 1) {
                      CVarSetInteger(kW6PlayerClimbSpeedCVar, 2);
                      ShipInit::Init(kW6PlayerClimbSpeedCVar);
                      ShipInit::Init(kW6PlayerClimbSpeedCVar);
                  }
                  return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_SET_CLIMB_SPEED);
              },
              1 } } },
        { "gEnhancements.Player.FasterPushAndPull",
          "Faster Push/Pull",
          { { "VB_GREAT_BAY_GEAR_CLAMP_PUSH_SPEED (Player/FasterPushAndPull.cpp)",
              W6_PLAYER_VB_COUNT(VB_GREAT_BAY_GEAR_CLAMP_PUSH_SPEED), 1 },
            { "VB_PUSH_BLOCK_SET_SPEED (Player/FasterPushAndPull.cpp)", W6_PLAYER_VB_COUNT(VB_PUSH_BLOCK_SET_SPEED),
              1 },
            { "VB_PUSH_BLOCK_SET_TIMER (Player/FasterPushAndPull.cpp)", W6_PLAYER_VB_COUNT(VB_PUSH_BLOCK_SET_TIMER),
              1 },
            { "VB_SKATE_BLOCK_BEGIN_MOVE (Player/FasterPushAndPull.cpp)", W6_PLAYER_VB_COUNT(VB_SKATE_BLOCK_BEGIN_MOVE),
              1 },
            { "VB_BLOCK_BEGIN_MOVE (Player/FasterPushAndPull.cpp)", W6_PLAYER_VB_COUNT(VB_BLOCK_BEGIN_MOVE), 1 },
            { "VB_BLOCK_BE_FINISHED_PULLING (Player/FasterPushAndPull.cpp)",
              W6_PLAYER_VB_COUNT(VB_BLOCK_BE_FINISHED_PULLING), 1 } } },
        { "gEnhancements.Player.PreventDiveOverWater",
          "Prevent Diving Over Water",
          { { "VB_LINK_DIVE_OVER_WATER (Player/PreventDiveOverWater.cpp)", W6_PLAYER_VB_COUNT(VB_LINK_DIVE_OVER_WATER),
              1 } } },
        { "gEnhancements.Player.ManualJump",
          "Manual Jump",
          { { "VB_START_JUMPSLASH (Player/ManualJump.cpp)", W6_PLAYER_VB_COUNT(VB_START_JUMPSLASH), 1 } } },
        { "gEnhancements.PlayerActions.InstantRecall",
          "Instant Fin Boomerangs Recall",
          { { "OnActorUpdate[ACTOR_EN_BOOM] (Equipment/InstantRecall.cpp)",
              []() { return SettledCountForId<GameInteractor::OnActorUpdate>(ACTOR_EN_BOOM); }, 1 } } },
        { "gEnhancements.Equipment.TwoHandedSwordSpinAttack",
          "Two-Handed Sword Spin Attack",
          { { "VB_CHECK_HELD_ITEM_BUTTON_PRESS (Equipment/TwoHandedSwordSpinAttack.cpp)",
              W6_PLAYER_VB_COUNT(VB_CHECK_HELD_ITEM_BUTTON_PRESS), 1 },
            { "VB_MAGIC_SPIN_ATTACK_CHECK_FORM (Equipment/TwoHandedSwordSpinAttack.cpp)",
              W6_PLAYER_VB_COUNT(VB_MAGIC_SPIN_ATTACK_CHECK_FORM), 1 },
            { "VB_TRANSFORM_THUNDER_MATRIX (Equipment/TwoHandedSwordSpinAttack.cpp)",
              W6_PLAYER_VB_COUNT(VB_TRANSFORM_THUNDER_MATRIX), 1 } } },
        { "gEnhancements.Equipment.BetterPictoMessage",
          "Better Picto Message",
          { { "OnOpenText[0xF8] (Equipment/BetterPictoMessage.cpp)",
              []() { return SettledCountForId<GameInteractor::OnOpenText>(0xF8); }, 1 } } },
        { kChuDropsCVar,
          "MM Enable Bombchu Drops",
          { { "ShouldActorInit[ACTOR_EN_ITEM00] (Equipment/ChuDrops.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldActorInit>(ACTOR_EN_ITEM00); }, 1 } } },
        { kActiveItemOnBCVar,
          "Active Item on B",
          { { "VB_GET_ITEM_ON_BUTTON (Equipment/ActiveItemOnB.cpp)", W6_PLAYER_VB_COUNT(VB_GET_ITEM_ON_BUTTON), 1 },
            { "VB_EXIT_FIRST_PERSON_MODE_FROM_BUTTON (Equipment/ActiveItemOnB.cpp)",
              W6_PLAYER_VB_COUNT(VB_EXIT_FIRST_PERSON_MODE_FROM_BUTTON), 1 },
            { "OnActorUpdate[ACTOR_PLAYER] (Equipment/ActiveItemOnB.cpp)",
              []() { return SettledCountForId<GameInteractor::OnActorUpdate>(ACTOR_PLAYER); }, 1 } } },
    };
    return probes;
}

RegisterW6Phase sW6PlayerPhase{ "W6-PLAYER (#1236)", W6PlayerProbes };

// ---- Phase 7 (#1024-#1026): the three Audio Editor TUs ---------------------
// Same shape as Phase 5 (SkipKeyProbe).
const std::vector<SkipKeyProbe>& AudioProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gAudioEditor.LowHpAlarm",
          "Mute Low HP Alarm",
          { { "VB_PLAY_LOW_HP_ALARM (Audio/Sfx/MuteLowHpAlarm.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_PLAY_LOW_HP_ALARM); }, 1 } } },
        { "gAudioEditor.EnemyBGMDisable",
          "Disable Enemy Proximity Music",
          { { "VB_PLAY_ENEMY_PROXIMITY_MUSIC (Audio/Sfx/DisableEnemyProximityMusic.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_PLAY_ENEMY_PROXIMITY_MUSIC); },
              1 } } },
        { "gAudioEditor.SeqNameNotification",
          "Display Sequence Name in Notifications",
          { { "OnSeqPlayerInit, unkeyed (Audio/AudioHook.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnSeqPlayerInit>(); }, 1 } } },
        // #1239 (W6-AUDIO-SFX): the Audio Editor's four other Sfx TUs.
        { "gAudioEditor.MuteCarpenterSfx",
          "MM Mute Carpenter Sounds",
          { { "ShouldActorInit[ACTOR_OBJ_SOUND] (Audio/Sfx/MuteCarpenterSfx.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldActorInit>(ACTOR_OBJ_SOUND); }, 1 } } },
        { "gAudioEditor.ChildGoronCry",
          "MM Mute Crying Goron Child",
          { { "VB_PLAY_GORON_CHILD_CRY (Audio/Sfx/MuteCryingGoronChild.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_PLAY_GORON_CHILD_CRY); },
              1 } } },
        { "gAudioEditor.DisableNaviCallAudio",
          "Disable Navi Call Audio",
          { { "VB_PLAY_TATL_CALL_AUDIO (Audio/Sfx/DisableTatlCallAudio.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_PLAY_TATL_CALL_AUDIO); },
              1 } } },
        { "gAudioEditor.LinkVoiceFreqMultiplier",
          "Link's Voice Pitch Multiplier",
          { { "VB_LINK_VOICE_PITCH_MULTIPLIER (Audio/Sfx/LinksVoicePitchMultiplier.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_LINK_VOICE_PITCH_MULTIPLIER); },
              1 } },
          1.5f },
    };
    return probes;
}

// #1239: turn a probed key on (an integer 1, or its float) and off (0, or cleared).
void AudioProbeKeyOn(const SkipKeyProbe& probe) {
    if (probe.onFloat != 0.0f) {
        CVarSetFloat(probe.key, probe.onFloat);
    } else {
        CVarSetInteger(probe.key, 1);
    }
}
void AudioProbeKeyOff(const SkipKeyProbe& probe) {
    if (probe.onFloat != 0.0f) {
        CVarClear(probe.key);
    } else {
        CVarSetInteger(probe.key, 0);
    }
}

// Puts every probed key back to 0 and re-drives it, so the registrants a probe
// armed are queued for removal and the row leaves no hook behind.
void ResetAudioKeys() {
    for (const auto& probe : AudioProbes()) {
        AudioProbeKeyOff(probe);
        ShipInit::Init(probe.key);
    }
    for (const auto& probe : AudioProbes()) {
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
}

// ---- W6-DEV (#1238): MM's developer switches and debug save ------------------
// DeveloperTools/DeveloperTools.cpp and DeveloperTools/ObjectDependency.cpp, each registering only through file-scope
// RegisterShipInitFuncs. Attributed by registry content, each bucket measured with every other key off:
//  - Debug Mode on arms the debug-save OnSaveInit registrant (RegisterDebugSaveCreate), because Debug Save File Mode
//    is left unset and reads 1 (Vanilla), the shared default both games agree on;
//  - the three Prevent switches arm only UNDER Debug Mode, so their probes hold Debug Mode on (alsoOn: set and driven
//    before the baseline, put back to 0 and driven after, so RegisterDebugMode clears the switches again);
//  - Disable Object Dependency arms its VB_ENABLE_OBJECT_DEPENDENCY rewrite with no Debug Mode gate.
constexpr const char* kW6DevDebugModeCVar = "gDeveloperTools.DebugEnabled";

const std::vector<SkipKeyProbe>& W6DevProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { kW6DevDebugModeCVar,
          "Debug Save File Mode (under Debug Mode)",
          { { "OnSaveInit, unkeyed (DeveloperTools.cpp RegisterDebugSaveCreate)",
              []() { return SettledUnkeyedCount<GameInteractor::OnSaveInit>(); }, 1 } } },
        { "gDeveloperTools.PreventActorUpdate",
          "Prevent Actor Update",
          { { "ShouldActorUpdate, unkeyed (DeveloperTools.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::ShouldActorUpdate>(); }, 1 } },
          0.0f,
          { kW6DevDebugModeCVar } },
        { "gDeveloperTools.PreventActorDraw",
          "Prevent Actor Draw",
          { { "ShouldActorDraw, unkeyed (DeveloperTools.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::ShouldActorDraw>(); }, 1 } },
          0.0f,
          { kW6DevDebugModeCVar } },
        { "gDeveloperTools.PreventActorInit",
          "Prevent Actor Init",
          { { "ShouldActorInit, unkeyed (DeveloperTools.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::ShouldActorInit>(); }, 1 } },
          0.0f,
          { kW6DevDebugModeCVar } },
        { "gDeveloperTools.DisableObjectDependency",
          "Disable Object Dependency",
          { { "VB_ENABLE_OBJECT_DEPENDENCY (ObjectDependency.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_ENABLE_OBJECT_DEPENDENCY); },
              1 } } },
    };
    return probes;
}

RegisterW6Phase sW6DevPhase{ "W6-DEV (#1238)", W6DevProbes };

// ---- W6-AUDIO-SEQ (#1239): SoH's randomize-audio combobox, translated onto MM's two randomize-all hooks -------
// Enhancements/Audio/AudioEditorSingleExe.cpp registers both through one file-scope RegisterShipInitFunc keyed on
// SoH's gAudioEditor.RandomizeAudioGenModes. The drive turns the key "on" with 1, SoH's On New Scene: that arms the
// new-scene hook (VB_PLAY_TRANSITION_CS, z_play.c via func_800EDDB0) and must not arm the randomizer-generation one
// (OnRandoSeedGeneration, Rando/MiscBehavior/OnFileCreate.cpp), which waits for On Rando Gen Only.
const std::vector<SkipKeyProbe>& AudioSeqProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gAudioEditor.RandomizeAudioGenModes",
          "Automatically Randomize All Music and Sound Effects (On New Scene)",
          { { "VB_PLAY_TRANSITION_CS (Audio/AudioEditorSingleExe.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_PLAY_TRANSITION_CS); }, 1 },
            { "OnRandoSeedGeneration, unkeyed: not armed by On New Scene (Audio/AudioEditorSingleExe.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnRandoSeedGeneration>(); }, 0 } } },
    };
    return probes;
}
RegisterW6Phase sAudioSeqPhase{ "W6-AUDIO-SEQ (#1239)", AudioSeqProbes };

// ---- Phase 8 (#1023): Free Look ---------------------------------------------
// Same shape as Phase 5 (SkipKeyProbe).
const std::vector<SkipKeyProbe>& FreeLookProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gSettings.FreeLook.Enabled",
          "Free Look",
          { { "VB_USE_CUSTOM_CAMERA (Camera/FreeLook.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_USE_CUSTOM_CAMERA); }, 1 },
            { "OnCameraChangeModeFlags, unkeyed (Camera/FreeLook.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnCameraChangeModeFlags>(); }, 1 } } },
    };
    return probes;
}

// ---- W6-GFX (#1237, #1240): MM's two clock-style TUs ------------------------
// One probe on MM's three-way clock style (0 original, 1 MM3D, 2 text only). Graphics/3DSClock.cpp registers on
// VB_PREVENT_CLOCK_DISPLAY at style 1 and Graphics/TextBasedClock.cpp at style 2. The W6 drive turns the key "on" with
// 1, which arms the MM3D clock alone, so the first count reads the bucket there. The second re-drives the key at 2:
// the MM3D registrant must leave and the text one arrive, so the bucket is again one above its base. The drive's own
// "off" (0) then disarms both. Attributed by registry content: with either TU out of the link one count stays at its
// base and the phase is red. 24 Hours Clock has no TU of its own (z_parameter.c and both clocks read it inline).
constexpr const char* kW6GfxClockTypeCVar = "gEnhancements.Graphics.ClockType";

const std::vector<SkipKeyProbe>& W6GfxProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { kW6GfxClockTypeCVar,
          "Clock Type",
          { { "VB_PREVENT_CLOCK_DISPLAY at MM3D style (Graphics/3DSClock.cpp)",
              []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_PREVENT_CLOCK_DISPLAY); }, 1 },
            { "VB_PREVENT_CLOCK_DISPLAY at text only (Graphics/TextBasedClock.cpp)",
              []() {
                  if (CVarGetInteger(kW6GfxClockTypeCVar, 0) == 1) {
                      CVarSetInteger(kW6GfxClockTypeCVar, 2);
                      ShipInit::Init(kW6GfxClockTypeCVar);
                      ShipInit::Init(kW6GfxClockTypeCVar);
                  }
                  return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_PREVENT_CLOCK_DISPLAY);
              },
              1 } } },
    };
    return probes;
}

RegisterW6Phase sW6GfxPhase{ "W6-GFX (#1237, #1240)", W6GfxProbes };

// Puts every probed key back to 0 and re-drives it, so the registrants a probe
// armed are queued for removal and the row leaves no hook behind.
void ResetFreeLookKeys() {
    for (const auto& probe : FreeLookProbes()) {
        CVarSetInteger(probe.key, 0);
        ShipInit::Init(probe.key);
    }
    for (const auto& probe : FreeLookProbes()) {
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
}

// ---- W6-CAM-GYRO (#1235, #1236, #1240): the debug camera, Remote Bombchu Control and the speed modifiers -----------
// Camera/DebugCam.cpp, Equipment/RemoteBombchu.cpp and Player/LinkSpeedModifier.cpp each register only through a
// file-scope RegisterShipInitFunc. The debug camera is driven with Free Look held on: both answer
// VB_USE_CUSTOM_CAMERA, and the debug camera must add its own registrant beside Free Look's, leaving Free Look's
// legs in place (Phase 8 drives Free Look alone). LinkSpeedModifier ANDs the master enable with the walk or swim
// one, so each of those is driven with the master held on; the toggle re-runs the registrar and must stack nothing.
// Hooks: VB_USE_CUSTOM_CAMERA (z_camera.c), VB_SPEED_MODIFIER_WALK / _SWIM (z_player.c) via
// MM_GameHooks_ExecuteVBShould; OnPassPlayerInputs (z_player.c via GameInteractor_ExecuteOnPassPlayerInputs);
// OnConsoleLogoUpdate (z_title.c); OnActorInit / OnActorUpdate / OnActorDestroy keyed on ACTOR_EN_BOM_CHU (z_actor.c
// via the MM_GameHooks_Execute* ForID legs). Each key is read by its TU alone, so the deltas are attributable.
#define CAMGYRO_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }
#define CAMGYRO_ID_COUNT(hook, id) []() { return SettledCountForId<GameInteractor::hook>(id); }
#define CAMGYRO_UNKEYED_COUNT(hook) []() { return SettledUnkeyedCount<GameInteractor::hook>(); }

const std::vector<SkipKeyProbe>& CamGyroProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gEnhancements.Camera.DebugCam.Enable",
          "MM Debug Camera (beside Free Look)",
          { { "VB_USE_CUSTOM_CAMERA (Camera/DebugCam.cpp, Free Look's own held)",
              CAMGYRO_VB_COUNT(VB_USE_CUSTOM_CAMERA), 1 },
            { "OnPassPlayerInputs, unkeyed (Camera/DebugCam.cpp)", CAMGYRO_UNKEYED_COUNT(OnPassPlayerInputs), 1 },
            { "OnCameraChangeModeFlags, unkeyed (Camera/FreeLook.cpp, untouched)",
              CAMGYRO_UNKEYED_COUNT(OnCameraChangeModeFlags), 0 } },
          0.0f,
          { "gSettings.FreeLook.Enabled" } },
        { "gEnhancements.PlayerActions.RemoteBombchu",
          "Remote Bombchu Control",
          { { "OnActorInit[EN_BOM_CHU] (Equipment/RemoteBombchu.cpp)", CAMGYRO_ID_COUNT(OnActorInit, ACTOR_EN_BOM_CHU),
              1 },
            { "OnActorUpdate[EN_BOM_CHU] (Equipment/RemoteBombchu.cpp)",
              CAMGYRO_ID_COUNT(OnActorUpdate, ACTOR_EN_BOM_CHU), 1 },
            { "OnActorDestroy[EN_BOM_CHU] (Equipment/RemoteBombchu.cpp)",
              CAMGYRO_ID_COUNT(OnActorDestroy, ACTOR_EN_BOM_CHU), 1 } } },
        { "gSettings.SpeedModifier.WalkEnable",
          "MM Enable Walk Speed Modifier (master enable held on)",
          { { "VB_SPEED_MODIFIER_WALK (Player/LinkSpeedModifier.cpp)", CAMGYRO_VB_COUNT(VB_SPEED_MODIFIER_WALK), 1 },
            { "VB_SPEED_MODIFIER_SWIM (Player/LinkSpeedModifier.cpp, swim off)",
              CAMGYRO_VB_COUNT(VB_SPEED_MODIFIER_SWIM), 0 },
            { "OnPassPlayerInputs, unkeyed (Player/LinkSpeedModifier.cpp)", CAMGYRO_UNKEYED_COUNT(OnPassPlayerInputs),
              1 },
            { "OnConsoleLogoUpdate, unkeyed (Player/LinkSpeedModifier.cpp)", CAMGYRO_UNKEYED_COUNT(OnConsoleLogoUpdate),
              1 } },
          0.0f,
          { "gSettings.SpeedModifier.Enable" } },
        { "gSettings.SpeedModifier.SwimEnable",
          "MM Enable Swim Speed Modifier (master enable held on)",
          { { "VB_SPEED_MODIFIER_SWIM (Player/LinkSpeedModifier.cpp)", CAMGYRO_VB_COUNT(VB_SPEED_MODIFIER_SWIM), 1 },
            { "VB_SPEED_MODIFIER_WALK (Player/LinkSpeedModifier.cpp, walk off)",
              CAMGYRO_VB_COUNT(VB_SPEED_MODIFIER_WALK), 0 },
            { "OnPassPlayerInputs, unkeyed (Player/LinkSpeedModifier.cpp)", CAMGYRO_UNKEYED_COUNT(OnPassPlayerInputs),
              1 } },
          0.0f,
          { "gSettings.SpeedModifier.Enable" } },
        { "gSettings.SpeedModifier.Toggle",
          "MM Toggle modifier instead of holding (master and walk held on)",
          { { "VB_SPEED_MODIFIER_WALK (Player/LinkSpeedModifier.cpp, re-run, no stacking)",
              CAMGYRO_VB_COUNT(VB_SPEED_MODIFIER_WALK), 0 },
            { "OnPassPlayerInputs, unkeyed (Player/LinkSpeedModifier.cpp, re-run, no stacking)",
              CAMGYRO_UNKEYED_COUNT(OnPassPlayerInputs), 0 } },
          0.0f,
          { "gSettings.SpeedModifier.Enable", "gSettings.SpeedModifier.WalkEnable" } },
    };
    return probes;
}

RegisterW6Phase sCamGyroPhase{ "W6-CAM-GYRO (#1235, #1236, #1240)", CamGyroProbes };

// ---- Phase 9 (#1030-#1034): the five key-gap TUs ---------------------------
// Same shape as Phase 5 (SkipKeyProbe).
#define GAP_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }
#define GAP_HOOK_COUNT(hook, id) []() { return SettledCountForId<GameInteractor::hook>(id); }
#define GAP_UNKEYED_COUNT(hook) []() { return SettledUnkeyedCount<GameInteractor::hook>(); }

// TargetScore arms whenever the CVar differs from its default (20), so a probe drive that leaves it at 0 leaves
// OnOpenText[0x109A] and VB_FAIL_FISHERMAN_JUMPING_GAME armed. Clear a 0 reading before baseline/reset.
template <typename H> size_t GapJumpingGameTargetCount(int32_t forId) {
    constexpr const char* key = "gEnhancements.Minigames.FishermanJumpingGame.TargetScore";
    if (CVarGetInteger(key, -1) == 0) {
        CVarClear(key);
        ShipInit::Init(key);
    }
    return SettledCountForId<H>(forId);
}

#define GAP_JUMPING_GAME_TARGET_COUNT(hook, id) []() { return GapJumpingGameTargetCount<GameInteractor::hook>(id); }

const std::vector<SkipKeyProbe>& KeyGapProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gSettings.A11yNoScreenFlashForFinishingBlow",
          "Disable Screen Flash for Finishing Blow",
          { { "VB_FLASH_SCREEN_FOR_ENEMY_KILL (Accessibility/NoScreenFlashForEnemyKill.cpp)",
              GAP_VB_COUNT(VB_FLASH_SCREEN_FOR_ENEMY_KILL), 1 } } },
        { "gEnhancements.A11y.NoFinalDayQuakes",
          "Disable Final Day Quakes",
          { { "VB_EARTHQUAKE_ON_DAY_3 (Accessibility/NoFinalDayQuakes.cpp)", GAP_VB_COUNT(VB_EARTHQUAKE_ON_DAY_3),
              1 } } },
        // 2Ship #1972: MM's own key, written by the hosted Mayor Argues Until Moonfall row.
        { kMayorArguesCVar,
          "Mayor Argues Until Moonfall",
          { { "VB_MAYOR_MEETING_END_ON_FINAL_NIGHT (Cycle/MayorArguesUntilMoonfall.cpp)",
              GAP_VB_COUNT(VB_MAYOR_MEETING_END_ON_FINAL_NIGHT), 1 },
            { "OnActorEntryHalfDaysBits[EN_MUTO] (Cycle/MayorArguesUntilMoonfall.cpp)",
              GAP_HOOK_COUNT(OnActorEntryHalfDaysBits, ACTOR_EN_MUTO), 1 },
            { "OnActorEntryHalfDaysBits[EN_BAISEN] (Cycle/MayorArguesUntilMoonfall.cpp)",
              GAP_HOOK_COUNT(OnActorEntryHalfDaysBits, ACTOR_EN_BAISEN), 1 },
            { "OnActorEntryHalfDaysBits[EN_HEISHI] (Cycle/MayorArguesUntilMoonfall.cpp)",
              GAP_HOOK_COUNT(OnActorEntryHalfDaysBits, ACTOR_EN_HEISHI), 1 },
            { "OnActorEntryHalfDaysBits[EN_DAIKU] (Cycle/MayorArguesUntilMoonfall.cpp)",
              GAP_HOOK_COUNT(OnActorEntryHalfDaysBits, ACTOR_EN_DAIKU), 1 } } },
        // #1850 (2Ship upstream PR 1619, upstream PR 1692, upstream PR 1707, upstream PR 1690, upstream PR 2010):
        // three Time Cycle keys written by their hosted rows.
        { "gEnhancements.Cycle.DoNotResetChateau",
          "Do Not Reset Chateau Status",
          { { "AfterEndOfCycleSave, unkeyed (Cycle/EndOfCycle.cpp)", GAP_UNKEYED_COUNT(AfterEndOfCycleSave), 1 } } },
        { "gEnhancements.Cycle.DoNotResetScarecrowSong",
          "Do Not Reset Scarecrow's Song",
          { { "AfterEndOfCycleSave, unkeyed (Cycle/EndOfCycle.cpp)", GAP_UNKEYED_COUNT(AfterEndOfCycleSave), 1 },
            { "OnSaveLoad, unkeyed (Cycle/EndOfCycle.cpp)", GAP_UNKEYED_COUNT(OnSaveLoad), 1 } } },
        { "gEnhancements.Cycle.TingleAlwaysInClockTown",
          "Tingle Always in Clock Town",
          { { "OnActorEntryHalfDaysBits[EN_BAL] (Cycle/TingleAlwaysInClockTown.cpp)",
              GAP_HOOK_COUNT(OnActorEntryHalfDaysBits, ACTOR_EN_BAL), 1 } } },
        { "gEnhancements.A11y.NoScreenDistortion",
          "Disable Screen Distortion",
          { { "VB_APPLY_SCREEN_DISTORTION (Accessibility/NoScreenDistortion.cpp)",
              GAP_VB_COUNT(VB_APPLY_SCREEN_DISTORTION), 1 } } },
        { "gEnhancements.NewDrops",
          "Enable 3D Dropped Items/Projectiles",
          { { "VB_DRAW_SLIME_BODY_ITEM (Graphics/3DItemDrops.cpp)", GAP_VB_COUNT(VB_DRAW_SLIME_BODY_ITEM), 1 },
            { "OnActorInit[EN_ITEM00] (Graphics/3DItemDrops.cpp)", GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_ITEM00), 1 },
            { "OnActorUpdate[EN_ITEM00] (Graphics/3DItemDrops.cpp)", GAP_HOOK_COUNT(OnActorUpdate, ACTOR_EN_ITEM00),
              1 },
            { "OnActorInit[EN_TANRON5] (Graphics/3DItemDrops.cpp)", GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_TANRON5), 1 },
            { "OnActorUpdate[EN_TANRON5] (Graphics/3DItemDrops.cpp)", GAP_HOOK_COUNT(OnActorUpdate, ACTOR_EN_TANRON5),
              1 } } },
        { "gEnhancements.InstantScarecrow",
          "Skip Playing Scarecrow's Song",
          { { "VB_NEED_SCARECROW_SONG (Songs/SkipScarecrowSong.cpp)", GAP_VB_COUNT(VB_NEED_SCARECROW_SONG), 1 } } },
        { "gEnhancements.BowArrowCycle",
          "Arrow Cycle",
          { { "VB_SHIELD_FROM_BUTTON_HOLD (Equipment/ArrowCycle.cpp)", GAP_VB_COUNT(VB_SHIELD_FROM_BUTTON_HOLD), 1 },
            { "VB_EXIT_FIRST_PERSON_MODE_FROM_BUTTON (Equipment/ArrowCycle.cpp)",
              GAP_VB_COUNT(VB_EXIT_FIRST_PERSON_MODE_FROM_BUTTON), 1 },
            { "OnActorUpdate[PLAYER] (Equipment/ArrowCycle.cpp)", GAP_HOOK_COUNT(OnActorUpdate, ACTOR_PLAYER), 1 } } },
        // #1035, #1036, #1038: the three providers PR #1046 mapped and the first link wave left out.
        { "gEnhancements.SkipArrowAnimation",
          "Skip Magic Arrow Equip Animation",
          { { "OnKaleidoUpdate, unkeyed (Equipment/SkipMagicArrowEquip.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnKaleidoUpdate>(); }, 1 } } },
        { "gEnhancements.PermanentHeartLoss",
          "Permanent Heart Loss",
          { { "OnActorUpdate[PLAYER] (DifficultyOptions/PermanentHeartLoss.cpp)",
              GAP_HOOK_COUNT(OnActorUpdate, ACTOR_PLAYER), 1 } } },
        { "gEnhancements.N64WeirdFrames",
          "N64 Weird Frames",
          { { "VB_LOAD_PLAYER_ANIMATION_FRAME (Restorations/N64WeirdFrames/N64WeirdFrames.cpp)",
              GAP_VB_COUNT(VB_LOAD_PLAYER_ANIMATION_FRAME), 1 } } },
        // #1037: the held-apart damage multiplier (MM's own key, hosted beside SoH's row).
        { "gEnhancements.DifficultyOptions.DamageMultiplier",
          "Damage Multiplier",
          { { "VB_MULTIPLY_INFLICTED_DMG (DifficultyOptions/DamageMultiplier.cpp)",
              GAP_VB_COUNT(VB_MULTIPLY_INFLICTED_DMG), 1 } } },
        // #1926 (tracker #1755, 2Ship upstream PR 1735): Boss Health Multiplier. OnActorDestroy is armed with true
        // unconditionally, so only the five OnActorUpdate buckets move with the key.
        { "gEnhancements.DifficultyOptions.BossHealthMultiplier",
          "Boss Health Multiplier",
          { { "OnActorUpdate[ACTOR_BOSS_01] (DifficultyOptions/BossHealthMultiplier.cpp)",
              GAP_HOOK_COUNT(OnActorUpdate, ACTOR_BOSS_01), 1 },
            { "OnActorUpdate[ACTOR_BOSS_HAKUGIN] (DifficultyOptions/BossHealthMultiplier.cpp)",
              GAP_HOOK_COUNT(OnActorUpdate, ACTOR_BOSS_HAKUGIN), 1 },
            { "OnActorUpdate[ACTOR_BOSS_03] (DifficultyOptions/BossHealthMultiplier.cpp)",
              GAP_HOOK_COUNT(OnActorUpdate, ACTOR_BOSS_03), 1 },
            { "OnActorUpdate[ACTOR_BOSS_02] (DifficultyOptions/BossHealthMultiplier.cpp)",
              GAP_HOOK_COUNT(OnActorUpdate, ACTOR_BOSS_02), 1 },
            { "OnActorUpdate[ACTOR_BOSS_07] (DifficultyOptions/BossHealthMultiplier.cpp)",
              GAP_HOOK_COUNT(OnActorUpdate, ACTOR_BOSS_07), 1 } } },
        // Skip Misc Interactions: 27 TUs under Cutscenes/MiscInteractions/ (25 from #1032 + SakonsHideoutCutscenes and
        // CouplesMaskCutscene from #1755) and Minigames/Archery.cpp's Swamp registrar (2Ship b41f365aa), one key. Per
        // registry, the contributors:
        //   VB_START_CUTSCENE 9 = AlienStartAndFail, DekuTelescope, GivingBombersNotebook, KamaroTeachDance,
        //     KotakeFlying, MayorsOfficeCutscene, RosaSistersDance, SakonsHideoutCutscenes, TurtleGoodbye.
        //   VB_PLAY_TRANSITION_CS 3 = AlienStartAndFail, EvanSong, TatlInterrupts.
        //   ShouldActorInit: EN_MA4 (AlienWarning), DOOR_WARP1 (BossWarpPrompt), EN_SELLNUTS (DekuSalesman),
        //     EN_GEG (HungryGoronDialogue), EN_ZOG (PushingMikau), EN_BAL (TingleTime).
        //   OnActorInit: EN_GINKO_MAN (BankerDialogue), EN_STOP_HEISHI (GateGuards), EN_BOM_BOWL_MAN
        //     (GivingBombersNotebook), EN_OWL (OwlInteractions).
        //   OnActorUpdate: EN_SELLNUTS and EN_AKINDONUTS (DekuSalesman), EN_SCOPENUTS (DekuTelescope),
        //     EN_BJI_01 (FallingMoonsTear), EN_KAKASI (ScarecrowDance). OnActorDestroy: EN_BJI_01 (FallingMoonsTear).
        //   OnOpenText: 0x72F and 0x716 (GivingBombersNotebook), 0x296A (KafeiReveal).
        //   The rest are single VB buckets, one TU each (named on the row).
        { "gEnhancements.TimeSavers.SkipMiscInteractions",
          "Skip Misc Interactions",
          { { "VB_START_CUTSCENE", GAP_VB_COUNT(VB_START_CUTSCENE), 9 },
            { "VB_PLAY_TRANSITION_CS", GAP_VB_COUNT(VB_PLAY_TRANSITION_CS), 3 },
            { "VB_QUEUE_CUTSCENE (SkipEponaReveal.cpp)", GAP_VB_COUNT(VB_QUEUE_CUTSCENE), 1 },
            { "VB_CONTINUE_BANKER_DIALOGUE (SkipBankerDialogue.cpp)", GAP_VB_COUNT(VB_CONTINUE_BANKER_DIALOGUE), 1 },
            { "VB_MONKEY_WAIT_TO_TALK_AFTER_APPROACH (SkipBothersomeMonkey.cpp)",
              GAP_VB_COUNT(VB_MONKEY_WAIT_TO_TALK_AFTER_APPROACH), 1 },
            { "VB_SETUP_EAST_CLOCK_TOWN_BOM_BOWL_MAN (SkipGivingBombersNotebook.cpp)",
              GAP_VB_COUNT(VB_SETUP_EAST_CLOCK_TOWN_BOM_BOWL_MAN), 1 },
            { "VB_START_GREAT_FAIRY_CUTSCENE (SkipGreatFairyCutscene.cpp)", GAP_VB_COUNT(VB_START_GREAT_FAIRY_CUTSCENE),
              1 },
            { "VB_OWL_TELL_ABOUT_SHRINE (SkipOwlInteractions.cpp)", GAP_VB_COUNT(VB_OWL_TELL_ABOUT_SHRINE), 1 },
            { "VB_PLAY_COUPLES_MASK_CS (SkipCouplesMaskCutscene.cpp)", GAP_VB_COUNT(VB_PLAY_COUPLES_MASK_CS), 1 },
            { "VB_TATL_INTERRUPT_MSG (SkipTatlInterrupts.cpp)", GAP_VB_COUNT(VB_TATL_INTERRUPT_MSG), 1 },
            { "VB_TATL_INTERRUPT_MSG3 (SkipTatlInterrupts.cpp)", GAP_VB_COUNT(VB_TATL_INTERRUPT_MSG3), 1 },
            { "VB_TATL_INTERRUPT_MSG4 (SkipTatlInterrupts.cpp)", GAP_VB_COUNT(VB_TATL_INTERRUPT_MSG4), 1 },
            { "VB_TATL_INTERRUPT_MSG6 (SkipTatlInterrupts.cpp)", GAP_VB_COUNT(VB_TATL_INTERRUPT_MSG6), 1 },
            { "ShouldActorInit[EN_MA4] (SkipAlienWarning.cpp)", GAP_HOOK_COUNT(ShouldActorInit, ACTOR_EN_MA4), 1 },
            { "ShouldActorInit[DOOR_WARP1] (SkipBossWarpPrompt.cpp)", GAP_HOOK_COUNT(ShouldActorInit, ACTOR_DOOR_WARP1),
              1 },
            { "ShouldActorInit[EN_SELLNUTS] (SkipDekuSalesman.cpp)", GAP_HOOK_COUNT(ShouldActorInit, ACTOR_EN_SELLNUTS),
              1 },
            { "ShouldActorInit[EN_GEG] (SkipHungryGoronDialogue.cpp)", GAP_HOOK_COUNT(ShouldActorInit, ACTOR_EN_GEG),
              1 },
            { "ShouldActorInit[EN_ZOG] (SkipPushingMikau.cpp)", GAP_HOOK_COUNT(ShouldActorInit, ACTOR_EN_ZOG), 1 },
            { "ShouldActorInit[EN_BAL] (SkipTingleTime.cpp)", GAP_HOOK_COUNT(ShouldActorInit, ACTOR_EN_BAL), 1 },
            { "OnActorInit[EN_GINKO_MAN] (SkipBankerDialogue.cpp)", GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_GINKO_MAN),
              1 },
            { "OnActorInit[EN_STOP_HEISHI] (SkipGateGuards.cpp)", GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_STOP_HEISHI),
              1 },
            { "OnActorInit[EN_BOM_BOWL_MAN] (SkipGivingBombersNotebook.cpp)",
              GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_BOM_BOWL_MAN), 1 },
            { "OnActorInit[EN_OWL] (SkipOwlInteractions.cpp)", GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_OWL), 1 },
            { "OnActorUpdate[EN_SELLNUTS] (SkipDekuSalesman.cpp)", GAP_HOOK_COUNT(OnActorUpdate, ACTOR_EN_SELLNUTS),
              1 },
            { "OnActorUpdate[EN_AKINDONUTS] (SkipDekuSalesman.cpp)", GAP_HOOK_COUNT(OnActorUpdate, ACTOR_EN_AKINDONUTS),
              1 },
            { "OnActorUpdate[EN_SCOPENUTS] (SkipDekuTelescope.cpp)", GAP_HOOK_COUNT(OnActorUpdate, ACTOR_EN_SCOPENUTS),
              1 },
            { "OnActorUpdate[EN_BJI_01] (SkipFallingMoonsTear.cpp)", GAP_HOOK_COUNT(OnActorUpdate, ACTOR_EN_BJI_01),
              1 },
            { "OnActorUpdate[EN_KAKASI] (SkipScarecrowDance.cpp)", GAP_HOOK_COUNT(OnActorUpdate, ACTOR_EN_KAKASI), 1 },
            { "OnActorDestroy[EN_BJI_01] (SkipFallingMoonsTear.cpp)", GAP_HOOK_COUNT(OnActorDestroy, ACTOR_EN_BJI_01),
              1 },
            { "OnOpenText[0x72F] (SkipGivingBombersNotebook.cpp)", GAP_HOOK_COUNT(OnOpenText, 0x72F), 1 },
            { "OnOpenText[0x716] (SkipGivingBombersNotebook.cpp)", GAP_HOOK_COUNT(OnOpenText, 0x716), 1 },
            { "OnOpenText[0x296A] (SkipKafeiReveal.cpp)", GAP_HOOK_COUNT(OnOpenText, 0x296A), 1 },
            // 2Ship b41f365aa: the Swamp archery bonus speed-up is gated on this key, not on the Swamp score.
            { "VB_ARCHERY_ADD_BONUS_POINTS (Minigames/Archery.cpp, Swamp)", GAP_VB_COUNT(VB_ARCHERY_ADD_BONUS_POINTS),
              1 } } },
        // #1123: Skip Boss Introductions. One TU, Cutscenes/SkipEnemyCutscenes.cpp, three registrars on the one key:
        //   VB_START_CUTSCENE 2 = the boss-warp leg and the enemy-cutscene leg. The other buckets are one each; a
        //   representative set of its ShouldActorInit / OnActorInit / ShouldActorUpdate / OnActorUpdate ids is probed.
        { "gEnhancements.TimeSavers.SkipCutscene.BossIntro",
          "Skip Boss Introductions",
          { { "VB_START_CUTSCENE (Cutscenes/SkipEnemyCutscenes.cpp)", GAP_VB_COUNT(VB_START_CUTSCENE), 2 },
            { "VB_SET_CAMERA_AT_EYE (Cutscenes/SkipEnemyCutscenes.cpp)", GAP_VB_COUNT(VB_SET_CAMERA_AT_EYE), 1 },
            { "VB_SET_CAMERA_FOV (Cutscenes/SkipEnemyCutscenes.cpp)", GAP_VB_COUNT(VB_SET_CAMERA_FOV), 1 },
            { "VB_PLAYER_CUTSCENE_ACTION (Cutscenes/SkipEnemyCutscenes.cpp)", GAP_VB_COUNT(VB_PLAYER_CUTSCENE_ACTION),
              1 },
            { "ShouldActorInit[BOSS_01] (Cutscenes/SkipEnemyCutscenes.cpp)",
              GAP_HOOK_COUNT(ShouldActorInit, ACTOR_BOSS_01), 1 },
            { "ShouldActorInit[BOSS_07] (Cutscenes/SkipEnemyCutscenes.cpp)",
              GAP_HOOK_COUNT(ShouldActorInit, ACTOR_BOSS_07), 1 },
            { "ShouldActorInit[EN_DINOFOS] (Cutscenes/SkipEnemyCutscenes.cpp)",
              GAP_HOOK_COUNT(ShouldActorInit, ACTOR_EN_DINOFOS), 1 },
            { "OnActorInit[EN_BIGPO] (Cutscenes/SkipEnemyCutscenes.cpp)", GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_BIGPO),
              1 },
            { "OnActorInit[EN_WIZ] (Cutscenes/SkipEnemyCutscenes.cpp)", GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_WIZ), 1 },
            { "ShouldActorUpdate[EN_KNIGHT] (Cutscenes/SkipEnemyCutscenes.cpp)",
              GAP_HOOK_COUNT(ShouldActorUpdate, ACTOR_EN_KNIGHT), 1 },
            { "OnActorUpdate[BOSS_06] (Cutscenes/SkipEnemyCutscenes.cpp)", GAP_HOOK_COUNT(OnActorUpdate, ACTOR_BOSS_06),
              1 },
            { "OnActorUpdate[EN_KAIZOKU] (Cutscenes/SkipEnemyCutscenes.cpp)",
              GAP_HOOK_COUNT(OnActorUpdate, ACTOR_EN_KAIZOKU), 1 } } },
        // #1412: the MM halves of settings SoH already ships, each on SoH's own key (kConvergedKeys). No Random Drops
        // is not here: its MM rule differs from SoH's, so its key is held apart and probed in W6-MODES-DIFF.
        { "gEnhancements.UnsheatheWithoutSlashing",
          "Unsheathe Sword Without Slashing",
          { { "VB_USE_HELD_ITEM_AFTER_CHANGE (Player/UnsheatheWithoutSlashing.cpp)",
              GAP_VB_COUNT(VB_USE_HELD_ITEM_AFTER_CHANGE), 1 } } },
        // 2Ship #1951: MM's own key, written by the hosted Faster Hookshot row.
        { kFasterHookshotCVar,
          "Faster Hookshot",
          { { "VB_HOOKSHOT_SHOOT (Player/FasterHookshot.cpp)", GAP_VB_COUNT(VB_HOOKSHOT_SHOOT), 1 },
            { "VB_HOOKSHOT_SET_SPEED (Player/FasterHookshot.cpp)", GAP_VB_COUNT(VB_HOOKSHOT_SET_SPEED), 1 } } },
        { "gEnhancements.RemoveExplosiveLimit",
          "Remove Explosive Limit",
          { { "VB_LIMIT_EXPLOSIVES (Items/RemoveExplosiveLimit.cpp)", GAP_VB_COUNT(VB_LIMIT_EXPLOSIVES), 1 } } },
        // 2Ship #1989: MM's own key, written by the hosted Hot Water Never Cools row.
        { kHotWaterNeverCoolsCVar,
          "Hot Water Never Cools",
          { { "VB_COOL_HOT_WATER (Items/HotWaterNeverCools.cpp)", GAP_VB_COUNT(VB_COOL_HOT_WATER), 1 } } },
        { "gEnhancements.NoHeartDrops",
          "No Heart Drops",
          { { "VB_DROP_COLLECTIBLE (DifficultyOptions/NoHeartDrops.cpp)", GAP_VB_COUNT(VB_DROP_COLLECTIBLE), 1 } } },
        { "gCheats.DropsDontDie",
          "Drops Don't Despawn",
          { { "VB_UPDATE_ITEM00 (DifficultyOptions/NoDropDespawning.cpp)", GAP_VB_COUNT(VB_UPDATE_ITEM00), 1 } } },
        { "gEnhancements.FasterRupeeAccumulator",
          "Faster Rupee Accumulator",
          { { "OnGameStateUpdate, unkeyed (Timesavers/FasterRupeeAccumulator.cpp)",
              GAP_UNKEYED_COUNT(OnGameStateUpdate), 1 } } },
        { "gEnhancements.FastBottles",
          "Skip Bottle Pickup Messages",
          { { "VB_PLAY_BOTTLE_CATCH_TEXT (Dialogue/SkipBottleCatch.cpp)", GAP_VB_COUNT(VB_PLAY_BOTTLE_CATCH_TEXT),
              1 } } },
        { "gEnhancements.FasterBottleEmpty",
          "Empty Bottles Faster",
          { { "VB_USE_BOTTLE_ITEM (Timesavers/FasterBottles.cpp)", GAP_VB_COUNT(VB_USE_BOTTLE_ITEM), 1 } } },
        { "gEnhancements.DisableBombBillboarding",
          "Disable Bomb Billboarding",
          { { "VB_APPLY_BOMB_BILLBOARDING (Graphics/DisableBombBillboarding.cpp)",
              GAP_VB_COUNT(VB_APPLY_BOMB_BILLBOARDING), 1 } } },
        { "gEnhancements.DisableGrottoRotation",
          "Disable Grotto Fixed Rotation",
          { { "VB_ROTATE_GROTTO_ENTRANCE (Graphics/DisableGrottoRotation.cpp)", GAP_VB_COUNT(VB_ROTATE_GROTTO_ENTRANCE),
              1 } } },
        { "gCheats.InfiniteEponaBoost",
          "Epona Boost",
          { { "VB_CONSUME_EPONA_CARROT (Cheats/InfiniteEponaCarrots.cpp)", GAP_VB_COUNT(VB_CONSUME_EPONA_CARROT),
              1 } } },
        // #1755: five small MM options (SkipMiscInteractions stays off around AlwaysShowShrineFeathers).
        { "gEnhancements.Items.PictoBoxOnCUp",
          "Picto Box on C-Up",
          { { "VB_FIRST_PERSON_CAMERA (Items/PictoBoxOnCUp.cpp)", GAP_VB_COUNT(VB_FIRST_PERSON_CAMERA), 1 } } },
        { "gEnhancements.Timesavers.AlwaysShowShrineFeathers",
          "Always Show Shrine of Truth Feathers",
          { { "OnActorInit[EN_OWL] (Timesavers/AlwaysShowShrineFeathers.cpp)",
              GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_OWL), 1 },
            { "OnActorUpdate[EN_OWL] (Timesavers/AlwaysShowShrineFeathers.cpp)",
              GAP_HOOK_COUNT(OnActorUpdate, ACTOR_EN_OWL), 1 },
            { "VB_OWL_SPAWN_FEATHER (Timesavers/AlwaysShowShrineFeathers.cpp)", GAP_VB_COUNT(VB_OWL_SPAWN_FEATHER), 1 },
            { "VB_OWL_DESPAWN_FEATHER (Timesavers/AlwaysShowShrineFeathers.cpp)", GAP_VB_COUNT(VB_OWL_DESPAWN_FEATHER),
              1 } } },
        { "gEnhancements.Player.DashAfterRoll",
          "Dash After Roll",
          { { "OnPassPlayerInputs, unkeyed (Player/DashAfterRoll.cpp)", GAP_UNKEYED_COUNT(OnPassPlayerInputs), 1 },
            { "VB_CONSIDER_BUNNY_HOOD_EQUIPPED (Player/DashAfterRoll.cpp)",
              GAP_VB_COUNT(VB_CONSIDER_BUNNY_HOOD_EQUIPPED), 1 } } },
        { "gEnhancements.DifficultyOptions.AlwaysFindRockSirloin",
          "Always Find Rock Sirloin",
          { { "VB_FIND_ROCK_SIRLOIN (DifficultyOptions/AlwaysFindRockSirloin.cpp)", GAP_VB_COUNT(VB_FIND_ROCK_SIRLOIN),
              1 } } },
        { "gEnhancements.Shops.CuriosityShopRefills",
          "Curiosity Shop Refills",
          { { "OnActorInit[EN_FSN] (Timesavers/CuriosityShopRefills.cpp)", GAP_HOOK_COUNT(OnActorInit, ACTOR_EN_FSN),
              1 },
            { "VB_EN_FSN_HAS_ITEMS (Timesavers/CuriosityShopRefills.cpp)", GAP_VB_COUNT(VB_EN_FSN_HAS_ITEMS), 1 },
            { "OnOpenText[0x0841] (Timesavers/CuriosityShopRefills.cpp)", GAP_HOOK_COUNT(OnOpenText, 0x0841), 1 },
            { "OnOpenText[0x0842] (Timesavers/CuriosityShopRefills.cpp)", GAP_HOOK_COUNT(OnOpenText, 0x0842), 1 } } },
        // 2Ship upstream PR 1600 (#1755): Extra Powder Kegs, four VB ids and the three Goron lines about the limit.
        { "gEnhancements.Items.ExtraPowderKegs",
          "Extra Powder Kegs",
          { { "VB_POWDER_KEG_SET_AMMO_ON_GIVE (Items/ExtraPowderKegs.cpp)",
              GAP_VB_COUNT(VB_POWDER_KEG_SET_AMMO_ON_GIVE), 1 },
            { "VB_POWDER_KEG_CAP_AMMO (Items/ExtraPowderKegs.cpp)", GAP_VB_COUNT(VB_POWDER_KEG_CAP_AMMO), 1 },
            { "VB_POWDER_KEG_CHECK_HAS (Items/ExtraPowderKegs.cpp)", GAP_VB_COUNT(VB_POWDER_KEG_CHECK_HAS), 1 },
            { "VB_POWDER_KEG_AMMO_AT_CAPACITY (Items/ExtraPowderKegs.cpp)",
              GAP_VB_COUNT(VB_POWDER_KEG_AMMO_AT_CAPACITY), 1 },
            { "OnOpenText[0x0C87] (Items/ExtraPowderKegs.cpp)", GAP_HOOK_COUNT(OnOpenText, 0x0C87), 1 },
            { "OnOpenText[0x0C8B] (Items/ExtraPowderKegs.cpp)", GAP_HOOK_COUNT(OnOpenText, 0x0C8B), 1 },
            { "OnOpenText[0x0673] (Items/ExtraPowderKegs.cpp)", GAP_HOOK_COUNT(OnOpenText, 0x0673), 1 } } },
        { "gEnhancements.Minigames.FishermanJumpingGame.TorchTimeLimit",
          "Jumping Game Time Limit",
          { { "VB_JUMPING_GAME_TORCH_RUN_OUT (Minigames/FishermanJumpingGame.cpp)",
              GAP_VB_COUNT(VB_JUMPING_GAME_TORCH_RUN_OUT), 1 } } },
        { "gEnhancements.Minigames.FishermanJumpingGame.TargetScore",
          "Jumping Game Score",
          { { "VB_FAIL_FISHERMAN_JUMPING_GAME (Minigames/FishermanJumpingGame.cpp)",
              GAP_JUMPING_GAME_TARGET_COUNT(ShouldVanillaBehavior, VB_FAIL_FISHERMAN_JUMPING_GAME), 1 },
            { "OnOpenText[0x109A] (Minigames/FishermanJumpingGame.cpp)",
              GAP_JUMPING_GAME_TARGET_COUNT(OnOpenText, 0x109A), 1 } } },
        { "gEnhancements.Minigames.FishermanJumpingGame.EarlyWin",
          "Win Jumping Game Early",
          { { "VB_JUMPING_GAME_END (Minigames/FishermanJumpingGame.cpp)", GAP_VB_COUNT(VB_JUMPING_GAME_END), 1 } } },
    };
    return probes;
}

// ---- W6-MODES-DIFF (#1236, #1240): MM's Modes, Difficulty and 'Other' TUs, and the Mirrored World translator ------
// One probe per key; each TU registers only through a file-scope RegisterShipInitFunc. Attributed by registry content:
// every bucket is keyed on a VB id, an actor id, a limb or a text id, or is an unkeyed registry no other W6 key arms
// while this key is the only one on. Mirrored World's key is SoH's gEnhancements.MirroredWorldMode (1 = Always): the
// translator (Modes/MirroredWorld.cpp) arms one unkeyed OnSceneInit hook for any mode but Off. DeleteFileOnDeath.cpp
// is not linked (INTENTIONAL: MM's SaveManager is not in the single exe, and a paired file may only be deleted whole),
// so it has no probe.
#define W6_MODES_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }
#define W6_MODES_ID_COUNT(hook, id) []() { return SettledCountForId<GameInteractor::hook>(id); }

constexpr const char* kW6JinxedTimerCVar = "gEnhancements.DifficultyOptions.JinxedTimer";

const std::vector<SkipKeyProbe>& W6ModesDifficultyProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gModes.PlayAsKafei",
          "Play as Kafei",
          { { "OnPlayDestroy, unkeyed (Modes/PlayAsKafei.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnPlayDestroy>(); }, 1 } } },
        { "gModes.HyruleWarriorsStyledLink",
          "Hyrule Warriors Styled Link",
          { { "OnPlayerPostLimbDraw[PLAYER_LIMB_HEAD] (Modes/HyruleWarriorsStyledLink.cpp)",
              W6_MODES_ID_COUNT(OnPlayerPostLimbDraw, PLAYER_LIMB_HEAD), 1 },
            { "OnPlayerPostLimbDraw[PLAYER_LIMB_WAIST] (Modes/HyruleWarriorsStyledLink.cpp)",
              W6_MODES_ID_COUNT(OnPlayerPostLimbDraw, PLAYER_LIMB_WAIST), 1 } } },
        { "gModes.TimeMovesWhenYouMove",
          "Time Moves when you Move",
          { { "OnActorUpdate[ACTOR_PLAYER] (Modes/TimeMovesWhenYouMove.cpp)",
              W6_MODES_ID_COUNT(OnActorUpdate, ACTOR_PLAYER), 1 },
            { "OnKaleidoUpdate, unkeyed (Modes/TimeMovesWhenYouMove.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnKaleidoUpdate>(); }, 1 } } },
        { "gEnhancements.MirroredWorldMode",
          "Mirrored World (SoH's row, translated)",
          { { "OnSceneInit, unkeyed (Modes/MirroredWorld.cpp)",
              []() { return SettledUnkeyedCount<GameInteractor::OnSceneInit>(); }, 1 } } },
        // A slider that arms BELOW its default (`CVAR < 60`), so the drive's 0 and 1 both arm it. This count, read
        // while the key is 0 (before the drive turns it on, and after it turns it off), first re-drives it at 60
        // (the default, unarmed), so the drive's 1 measures exactly the TU's one registration. Without the TU in the
        // link nothing arms and the probe is red. It leaves the key at its default, 60.
        { kW6JinxedTimerCVar,
          "Jinxed Timer",
          { { "ShouldActorUpdate[ACTOR_PLAYER] (DifficultyOptions/JinxedTimer.cpp)",
              []() {
                  if (CVarGetInteger(kW6JinxedTimerCVar, 60) == 0) {
                      CVarSetInteger(kW6JinxedTimerCVar, 60);
                      ShipInit::Init(kW6JinxedTimerCVar);
                  }
                  return SettledCountForId<GameInteractor::ShouldActorUpdate>(ACTOR_PLAYER);
              },
              1 } } },
        { "gEnhancements.DifficultyOptions.LowerBankRewardThresholds",
          "Lower Bank Reward Thresholds",
          { { "VB_PASS_FIRST_BANK_THRESHOLD (DifficultyOptions/CustomBankRewardThresholds.cpp)",
              W6_MODES_VB_COUNT(VB_PASS_FIRST_BANK_THRESHOLD), 1 },
            { "VB_PASS_SECOND_BANK_THRESHOLD_ALT (DifficultyOptions/CustomBankRewardThresholds.cpp)",
              W6_MODES_VB_COUNT(VB_PASS_SECOND_BANK_THRESHOLD_ALT), 1 },
            { "OnOpenText[0x045B] (DifficultyOptions/CustomBankRewardThresholds.cpp)",
              W6_MODES_ID_COUNT(OnOpenText, 0x045B), 1 } } },
        { "gEnhancements.DifficultyOptions.DisableTakkuriSteal",
          "Disable Takkuri Steal",
          { { "VB_THIEF_BIRD_STEAL (DifficultyOptions/DisableTakkuriSteal.cpp)", W6_MODES_VB_COUNT(VB_THIEF_BIRD_STEAL),
              1 } } },
        // #1412: MM's No Random Drops, held apart from SoH's (kMustStayDistinct) and hosted as "MM No Random Drops".
        // VB_DROP_COLLECTIBLE's other registrant, No Heart Drops (Phase 9), is off while this probe runs.
        { "gEnhancements.DifficultyOptions.NoRandomDrops",
          "MM No Random Drops",
          { { "VB_DROP_COLLECTIBLE (DifficultyOptions/NoRandomDrops.cpp)", W6_MODES_VB_COUNT(VB_DROP_COLLECTIBLE),
              1 } } },
        { "gEnhancements.DifficultyOptions.DekuGuardSearchBalls",
          "Deku Guard Search Balls",
          { { "VB_DEKU_GUARD_SHOW_SEARCH_BALLS (DifficultyOptions/DekuGuardSearchBalls.cpp)",
              W6_MODES_VB_COUNT(VB_DEKU_GUARD_SHOW_SEARCH_BALLS), 1 } } },
        { "gEnhancements.DifficultyOptions.GibdoTradeSequence",
          "Gibdo Trade Sequence Options",
          { { "VB_GIBDO_TRADE_SEQUENCE_SUFFICIENT_QUANTITY_PRESENTED (DifficultyOptions/GibdoTradeSequenceOptions.cpp)",
              W6_MODES_VB_COUNT(VB_GIBDO_TRADE_SEQUENCE_SUFFICIENT_QUANTITY_PRESENTED), 1 },
            { "VB_GIBDO_TRADE_SEQUENCE_ACCEPT_RED_POTION (DifficultyOptions/GibdoTradeSequenceOptions.cpp)",
              W6_MODES_VB_COUNT(VB_GIBDO_TRADE_SEQUENCE_ACCEPT_RED_POTION), 1 },
            { "VB_GIBDO_TRADE_SEQUENCE_TAKE_MORE_THAN_ONE_ITEM (DifficultyOptions/GibdoTradeSequenceOptions.cpp)",
              W6_MODES_VB_COUNT(VB_GIBDO_TRADE_SEQUENCE_TAKE_MORE_THAN_ONE_ITEM), 1 } } },
        { "gEnhancements.DifficultyOptions.HiddenGrottosVisibility",
          "Hidden Grottos Visibility",
          { { "OnActorDraw[ACTOR_DOOR_ANA] (DifficultyOptions/HiddenGrottosVisibility.cpp)",
              W6_MODES_ID_COUNT(OnActorDraw, ACTOR_DOOR_ANA), 1 } } },
        { "gEnhancements.DifficultyOptions.FrogChoirCount",
          "Frog Choir Count",
          { { "OnActorUpdate[ACTOR_EN_MINIFROG] (Minigames/FrogChoirCount.cpp)",
              W6_MODES_ID_COUNT(OnActorUpdate, ACTOR_EN_MINIFROG), 1 } } },
        { "gEnhancements.Minigames.CremiaHugs",
          "Milk Run Reward Options",
          { { "VB_PLAY_CREMIA_HUG_CUTSCENE (Minigames/CremiaHugs.cpp)", W6_MODES_VB_COUNT(VB_PLAY_CREMIA_HUG_CUTSCENE),
              1 } } },
        { "gEnhancements.Items.AmmoBuyback",
          "Ammo Buyback Options",
          { { "OnActorUpdate[ACTOR_EN_FSN] (Items/AmmoBuyback.cpp)", W6_MODES_ID_COUNT(OnActorUpdate, ACTOR_EN_FSN),
              1 },
            { "OnActorDestroy[ACTOR_EN_FSN] (Items/AmmoBuyback.cpp)", W6_MODES_ID_COUNT(OnActorDestroy, ACTOR_EN_FSN),
              1 },
            { "OnOpenText[0x29EF] (Items/AmmoBuyback.cpp)", W6_MODES_ID_COUNT(OnOpenText, 0x29EF), 1 },
            { "VB_MSG_LOAD_RUPEES_TEXT (Items/AmmoBuyback.cpp)", W6_MODES_VB_COUNT(VB_MSG_LOAD_RUPEES_TEXT), 1 } } },
    };
    return probes;
}

RegisterW6Phase sW6ModesDifficultyPhase{ "W6-MODES-DIFF (#1236, #1240)", W6ModesDifficultyProbes };

// Puts every probed key back to 0 and re-drives it, so the registrants a probe
// armed are queued for removal and the row leaves no hook behind.
void ResetKeyGapKeys() {
    for (const auto& probe : KeyGapProbes()) {
        CVarSetInteger(probe.key, 0);
        ShipInit::Init(probe.key);
    }
    for (const auto& probe : KeyGapProbes()) {
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
}

// ---- W6-FIXES (#1237): MM's Fixes and Restorations TUs ------------------------------------------------------------
// One probe per key; each TU registers only through a file-scope RegisterShipInitFunc on its own key. Per key, the TU:
// Fixes/FixEponaStealingSword.cpp, Fixes/FierceDeityZTargetMovement.cpp, Fixes/CompletedHeartContainerAudio.cpp,
// Fixes/FixDekuButlerShockLoopAnimation.cpp (2Ship f7ccda83a),
// Restorations/FlipHopVariable.cpp (ConstantFlipsHops), PowerCrouchStab.cpp, SideRoll.cpp, OoTFasterSwim.cpp,
// TatlISG.cpp, WoodfallMountainAppearance.cpp, JPGrottos.cpp and BonkCollision.cpp. Attributed by registry content:
// every bucket is keyed on a VB id, an actor id or a scene id, and the delta is measured with every other key off.
// The four row-only Fixes keys (Targeting Camera Snap, Ammo Count Color, Ikana Great Fairy Fountain Color, Text Control
// Characters) have no TU (z_camera.c, z_parameter.c, z_kankyo.c and z_message_nes.c read them), so they have no probe.
//
// JP GROTTOS: BOTH LEGS TOGETHER. JPGrottos.cpp's four ShouldActorInit legs delete Deku Palace's vanilla grottos and
// torches unless isSpawningJPGrottos is set, and its AfterRoomSceneCommands[SCENE_22DEKUCITY] leg is the flag's only
// writer (GameExports_SingleExe.cpp's ExecuteForID leg dispatches it). A link that armed the deleting legs without the
// spawning one would leave Deku Palace with no grottos at all, so the probe asserts every leg, the spawning one
// included, under the one key. The harness configuration still forces the key off before MM_Rando_Init
// (kJPGrottosCVar) and ZeroW6PhaseKeys does again, so the EN_ITEM00 exactly-one probe (FAIL 7) runs honest; this phase
// turns it on, measures it and clears it.
#define W6_FIXES_VB_COUNT(vb) []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(vb); }
#define W6_FIXES_SHOULD_INIT_COUNT(id) []() { return SettledCountForId<GameInteractor::ShouldActorInit>(id); }

constexpr const char* kW6FixesPowerCrouchStabCVar = "gEnhancements.Restorations.PowerCrouchStab";

const std::vector<SkipKeyProbe>& W6FixesProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { "gFixes.FixEponaStealingSword",
          "Fix Epona Stealing Sword",
          { { "VB_CLEAR_B_BUTTON_FOR_NO_BOW (Fixes/FixEponaStealingSword.cpp)",
              W6_FIXES_VB_COUNT(VB_CLEAR_B_BUTTON_FOR_NO_BOW), 1 } } },
        { "gEnhancements.Fixes.FierceDeityZTargetMovement",
          "Fix Fierce Deity Z-Target Movement",
          { { "VB_ZTARGET_SPEED_CHECK (Fixes/FierceDeityZTargetMovement.cpp)",
              W6_FIXES_VB_COUNT(VB_ZTARGET_SPEED_CHECK), 1 } } },
        { "gEnhancements.Fixes.CompletedHeartContainerAudio",
          "Fix Completed Heart Container Audio",
          { { "VB_PLAY_HEART_CONTAINER_GET_FANFARE (Fixes/CompletedHeartContainerAudio.cpp)",
              W6_FIXES_VB_COUNT(VB_PLAY_HEART_CONTAINER_GET_FANFARE), 1 } } },
        { "gEnhancements.Fixes.DekuButlerFixShockLoopAnimation",
          "Fix Deku Butler Shock Animation",
          { { "VB_DEKU_BUTLER_CHANGE_SHOCK_ANIMATION (Fixes/FixDekuButlerShockLoopAnimation.cpp)",
              W6_FIXES_VB_COUNT(VB_DEKU_BUTLER_CHANGE_SHOCK_ANIMATION), 1 } } },
        { "gEnhancements.Restorations.ConstantFlipsHops",
          "Constant Distance Backflips and Sidehops",
          { { "VB_APPLY_AIR_CONTROL (Restorations/FlipHopVariable.cpp)", W6_FIXES_VB_COUNT(VB_APPLY_AIR_CONTROL),
              1 } } },
        // A combobox: 1 = Unpatched (JP) arms the VB leg alone, 2 = Unpatched (OoT) also arms OnActorInit[PLAYER] (the
        // Kokiri Sword damage flags). The drive turns the key "on" with 1, so the VB bucket is read there; the second
        // count, read while the drive holds the key at 1, re-drives it at 2 first and reads the actor bucket there.
        // Before the drive the key is 0 and both counts are plain reads; the drive's own "off" (0) disarms both.
        { kW6FixesPowerCrouchStabCVar,
          "MM Power Crouch Stab",
          { { "VB_PATCH_POWER_CROUCH_STAB at Unpatched (JP) (Restorations/PowerCrouchStab.cpp)",
              W6_FIXES_VB_COUNT(VB_PATCH_POWER_CROUCH_STAB), 1 },
            { "OnActorInit[ACTOR_PLAYER] at Unpatched (OoT) (Restorations/PowerCrouchStab.cpp)",
              []() {
                  if (CVarGetInteger(kW6FixesPowerCrouchStabCVar, 0) == 1) {
                      CVarSetInteger(kW6FixesPowerCrouchStabCVar, 2);
                      ShipInit::Init(kW6FixesPowerCrouchStabCVar);
                      ShipInit::Init(kW6FixesPowerCrouchStabCVar);
                  }
                  return SettledCountForId<GameInteractor::OnActorInit>(ACTOR_PLAYER);
              },
              1 } } },
        { "gEnhancements.Restorations.SideRoll",
          "Side Rolls",
          { { "VB_PATCH_SIDEROLL (Restorations/SideRoll.cpp)", W6_FIXES_VB_COUNT(VB_PATCH_SIDEROLL), 1 } } },
        { "gEnhancements.Restorations.OoTFasterSwim",
          "Faster Swim",
          { { "VB_CLAMP_ANIMATION_SPEED (Restorations/OoTFasterSwim.cpp)", W6_FIXES_VB_COUNT(VB_CLAMP_ANIMATION_SPEED),
              1 } } },
        { "gEnhancements.Restorations.TatlISG",
          "Tatl ISG (Restoration)",
          { { "VB_TATL_CONVERSATION_AVAILABLE (Restorations/TatlISG.cpp)",
              W6_FIXES_VB_COUNT(VB_TATL_CONVERSATION_AVAILABLE), 1 } } },
        { "gEnhancements.Restorations.WoodfallMountainAppearance",
          "Woodfall Mountain Appearance",
          { { "OnActorInit[ACTOR_BG_BREAKWALL] (Restorations/WoodfallMountainAppearance.cpp)",
              []() { return SettledCountForId<GameInteractor::OnActorInit>(ACTOR_BG_BREAKWALL); }, 1 } } },
        { kJPGrottosCVar,
          "JP Deku Palace Grottos",
          { { "ShouldActorInit[ACTOR_DOOR_ANA] (Restorations/JPGrottos.cpp, deletes the vanilla grottos)",
              W6_FIXES_SHOULD_INIT_COUNT(ACTOR_DOOR_ANA), 1 },
            { "ShouldActorInit[ACTOR_OBJ_SYOKUDAI] (Restorations/JPGrottos.cpp)",
              W6_FIXES_SHOULD_INIT_COUNT(ACTOR_OBJ_SYOKUDAI), 1 },
            { "ShouldActorInit[ACTOR_OBJ_MURE3] (Restorations/JPGrottos.cpp)",
              W6_FIXES_SHOULD_INIT_COUNT(ACTOR_OBJ_MURE3), 1 },
            { "ShouldActorInit[ACTOR_EN_ITEM00] (Restorations/JPGrottos.cpp)",
              W6_FIXES_SHOULD_INIT_COUNT(ACTOR_EN_ITEM00), 1 },
            { "VB_PLAY_TRANSITION_CS (Restorations/JPGrottos.cpp)", W6_FIXES_VB_COUNT(VB_PLAY_TRANSITION_CS), 1 },
            { "AfterRoomSceneCommands[SCENE_22DEKUCITY] (Restorations/JPGrottos.cpp, spawns the JP grottos and is the "
              "only writer of the flag the deleting legs wait on)",
              []() { return SettledCountForId<GameInteractor::AfterRoomSceneCommands>(SCENE_22DEKUCITY); }, 1 } } },
        { "gEnhancements.Restorations.BonkCollision",
          "Bonk Collision",
          { { "VB_SET_PLAYER_CYLINDER_OC_FLAGS (Restorations/BonkCollision.cpp)",
              W6_FIXES_VB_COUNT(VB_SET_PLAYER_CYLINDER_OC_FLAGS), 1 } } },
    };
    return probes;
}

RegisterW6Phase sW6FixesPhase{ "W6-FIXES (#1237)", W6FixesProbes };

// ---- W6 phases (#1233): the zero and run helpers ---------------------------
// The list itself is above Phase 4 (W6Phases). Both helpers take the list, so the control below can drive a synthetic
// phase through the very code the registered ones go through.

// W6-CAM-GYRO: sets each of @p probe's held keys (SkipKeyProbe::alsoOn) to @p value and drives it.
void DriveW6HeldKeys(const SkipKeyProbe& probe, int32_t value) {
    for (const char* key : probe.alsoOn) {
        CVarSetInteger(key, value);
        ShipInit::Init(key);
    }
}

void ZeroW6PhaseKeys(const std::vector<W6Phase>& phases) {
    for (const W6Phase& phase : phases) {
        for (const auto& probe : phase.probes()) {
            CVarSetInteger(probe.key, 0);
            for (const char* key : probe.alsoOn) {
                CVarSetInteger(key, 0);
            }
        }
    }
}

void ResetW6PhaseKeys(const std::vector<W6Phase>& phases) {
    for (const W6Phase& phase : phases) {
        for (const auto& probe : phase.probes()) {
            CVarSetInteger(probe.key, 0);
            ShipInit::Init(probe.key);
            DriveW6HeldKeys(probe, 0);
        }
    }
    for (const W6Phase& phase : phases) {
        for (const auto& probe : phase.probes()) {
            for (const auto& reg : probe.registries) {
                (void)reg.count();
            }
        }
    }
}

/** Drive every probe of every phase as Phases 5-9 do. Returns 0, or 18 naming the phase and key (printed only when
 *  @p report: the control expects its 18 and must not print a FAIL line). Leaves every key off and re-driven. */
int RunW6Phases(const std::vector<W6Phase>& phases, bool report) {
    for (const W6Phase& phase : phases) {
        for (const auto& probe : phase.probes()) {
            DriveW6HeldKeys(probe, 1);
            std::vector<size_t> before;
            for (const auto& reg : probe.registries) {
                before.push_back(reg.count());
            }
            CVarSetInteger(probe.key, 1);
            ShipInit::Init(probe.key);
            ShipInit::Init(probe.key);
            for (size_t i = 0; i < probe.registries.size(); ++i) {
                const auto& reg = probe.registries[i];
                const size_t after = reg.count();
                if (after != before[i] + reg.expected) {
                    if (report) {
                        printf("[TEST] FAIL(18): %s: %s went %zu -> %zu when %s was turned on and driven twice, "
                               "expected exactly +%zu - the TU(s) behind the \"%s\" row are not in the link (a plain "
                               "2ship_enh archive drops a TU whose only anchor is a RegisterShipInitFunc), or one "
                               "stacks a registration per toggle, so the row SoH's menu draws does nothing or "
                               "misbehaves in Majora's Mask (#1233)\n",
                               phase.name, reg.what, before[i], after, probe.key, reg.expected, probe.row);
                    }
                    ResetW6PhaseKeys(phases);
                    return 18;
                }
            }
            CVarSetInteger(probe.key, 0);
            ShipInit::Init(probe.key);
            DriveW6HeldKeys(probe, 0);
            for (const auto& reg : probe.registries) {
                (void)reg.count();
            }
        }
    }
    ResetW6PhaseKeys(phases);
    return 0;
}

// The control's synthetic phase: a key no registrar is keyed on, claimed to arm one OnGameStateUpdate hook. The run
// helper must refuse it with 18, or its green over the registered phases proves nothing.
constexpr const char* kW6ControlKey = "gEnhancements.RsbsW6PhaseControl";

const std::vector<SkipKeyProbe>& W6ControlProbes() {
    static const std::vector<SkipKeyProbe> probes = {
        { kW6ControlKey,
          "Synthetic W6 Control",
          { { "OnGameStateUpdate (no TU: the control)",
              []() { return SettledUnkeyedCount<GameInteractor::OnGameStateUpdate>(); }, 1 } } },
    };
    return probes;
}

/** The runner's one W6 call: the control first (a synthetic phase whose key arms nothing must come back 18, quietly),
 *  then every registered phase. Returns 0 or 18. */
int RunW6PhaseList() {
    const std::vector<W6Phase> control = { W6Phase{ "W6 control (synthetic)", W6ControlProbes } };
    const int controlRc = RunW6Phases(control, false);
    CVarClear(kW6ControlKey);
    if (controlRc != 18) {
        printf("[TEST] FAIL(18): the W6 phase drive passed a synthetic phase whose key arms nothing (rc %d), so its "
               "pass over the registered phases would prove nothing (#1233)\n",
               controlRc);
        return 18;
    }
    const int rc = RunW6Phases(W6Phases(), true);
    if (rc == 0) {
        printf("[TEST] W6 phases: the control was refused with 18; %zu registered phase(s) armed exactly their TUs\n",
               W6Phases().size());
    }
    return rc;
}

// ---- W6-PLAYER (#1236, review H1): MM Enable Bombchu Drops' conversion rule ----------
// See W6-PLAYER'S BOMBCHU DROPS RULE in the file header. Returns 0 or 22; leaves the key off, its registrant gone, the
// Bombchu slot and MM_gPlayState as found, and Ship_Random reseeded from the device as an unseeded process would be.
int RunChuDropsRuleLeg() {
    using Init = GameInteractor::ShouldActorInit;

    // A seed whose first roll keeps the Bomb and whose second differs. Searched rather than hard-coded, so a change to
    // Ship_Random's generator cannot leave the leg on a first roll that converts (that would spawn into the stand-in).
    uint64_t seed = 0;
    s32 firstRoll = 0;
    s32 secondRoll = 0;
    for (uint64_t candidate = 1; candidate < 4096 && seed == 0; ++candidate) {
        Ship_Random_Seed(candidate);
        const s32 first = Ship_Random(0, 100);
        const s32 second = Ship_Random(0, 100);
        if (first >= 50 && first != second) {
            seed = candidate;
            firstRoll = first;
            secondRoll = second;
        }
    }
    RC_ASSERT(seed != 0, 22, "no Ship_Random seed below 4096 gives a first roll >= 50 and a different second roll");

    // Arm the key and take the registrant arming added. RunW6PhaseList left the key off and re-driven.
    auto registrants = []() {
        S2H::GameHooks::FlushPendingUnregistrations<Init>();
        std::vector<uint32_t> ids;
        auto& buckets = S2H::GameHooks::Registry<Init>::functionsForID;
        if (auto it = buckets.find(ACTOR_EN_ITEM00); it != buckets.end()) {
            for (auto& [id, fn] : it->second) {
                ids.push_back(id);
            }
        }
        return ids;
    };
    const std::vector<uint32_t> before = registrants();
    CVarSetInteger(kChuDropsCVar, 1);
    ShipInit::Init(kChuDropsCVar);
    ShipInit::Init(kChuDropsCVar);
    std::vector<uint32_t> added;
    for (uint32_t id : registrants()) {
        bool seen = false;
        for (uint32_t b : before) {
            seen = seen || b == id;
        }
        if (!seen) {
            added.push_back(id);
        }
    }
    auto disarm = [&]() {
        CVarSetInteger(kChuDropsCVar, 0);
        ShipInit::Init(kChuDropsCVar);
        return registrants().size() == before.size();
    };
    if (added.size() != 1) {
        printf("[TEST] FAIL(22): arming \"%s\" added %zu ShouldActorInit[EN_ITEM00] registrants, expected exactly 1 "
               "(ChuDrops.cpp's)\n",
               kChuDropsCVar, added.size());
        (void)disarm();
        return 22;
    }
    const Init::fn chuDrops = S2H::GameHooks::Registry<Init>::functionsForID[ACTOR_EN_ITEM00][added[0]];

    // A stand-in Bomb drop over a zeroed stand-in play state.
    Actor bomb;
    memset(&bomb, 0, sizeof(bomb));
    bomb.id = ACTOR_EN_ITEM00;
    bomb.params = ITEM00_BOMBS_A;
    std::vector<char> playStorage(sizeof(PlayState), 0);
    PlayState* const savedPlay = MM_gPlayState;
    MM_gPlayState = reinterpret_cast<PlayState*>(playStorage.data());
    const u8 savedChuSlot = INV_CONTENT(ITEM_BOMBCHU);

    struct Case {
        const char* held;
        u8 slot;
        int expectedRolls; // 0: the next roll drawn is firstRoll; 1: it is secondRoll
    };
    const Case cases[] = { { "no Bombchus held", ITEM_NONE, 0 }, { "Bombchus held", ITEM_BOMBCHU, 1 } };
    int failures = 0;
    for (const Case& c : cases) {
        INV_CONTENT(ITEM_BOMBCHU) = c.slot;
        Ship_Random_Seed(seed);
        bool should = true;
        chuDrops(&bomb, &should);
        const s32 next = Ship_Random(0, 100);
        const int rolls = next == firstRoll ? 0 : (next == secondRoll ? 1 : -1);
        printf("[TEST] mm-registrar-coverage: (22) %s: a Bomb drop took %d conversion roll(s) and was %s (expected "
               "%d, kept)\n",
               c.held, rolls, should ? "kept" : "converted", c.expectedRolls);
        if (rolls != c.expectedRolls || !should) {
            printf("[TEST] FAIL(22): with \"%s\" on and %s, a Bomb drop took %d conversion roll(s) (expected %d) and "
                   "was %s (expected kept: the seeded roll keeps the Bomb). MM's Enable Bombchu Drops may convert a "
                   "Bomb drop only while Link already has Bombchus: the Bombchu count is a shared PROGRESSION "
                   "quantity, and a converted drop's Item_Give hands Termina the Bombchu item and Hyrule, through "
                   "the pool, the count and the item before the seed placed them (#1236, review H1)\n",
                   kChuDropsCVar, c.held, rolls, c.expectedRolls, should ? "kept" : "converted");
            failures++;
        }
    }

    INV_CONTENT(ITEM_BOMBCHU) = savedChuSlot;
    MM_gPlayState = savedPlay;
    Ship_Random_Seed(static_cast<uint64_t>(std::random_device{}()));
    const bool disarmed = disarm();
    RC_ASSERT(disarmed, 22, "ChuDrops' registrant stayed registered after its key went back off");
    if (failures != 0) {
        return 22;
    }
    printf("[TEST] W6-PLAYER: MM Enable Bombchu Drops gives a Bomb drop its conversion roll only while Link has "
           "Bombchus\n");
    return 0;
}

// ---- 2Ship #1951: Faster Hookshot doubles the hook's speeds (FAIL 26) ---------------------------------------------
// See FASTER HOOKSHOT in the file header. The arguments are the ones z_arms_hook.c passes: the hook, and for
// VB_HOOKSHOT_SET_SPEED a pointer to the velocity MM_ArmsHook_Shoot is about to pick.
int RunFasterHookshotLeg() {
    using Vb = GameInteractor::ShouldVanillaBehavior;
    auto drive = [](int32_t value) {
        CVarSetInteger(kFasterHookshotCVar, value);
        ShipInit::Init(kFasterHookshotCVar);
        S2H::GameHooks::FlushPendingUnregistrations<Vb>();
    };
    std::vector<char> hookStorage(sizeof(ArmsHook), 0);
    ArmsHook* const hook = reinterpret_cast<ArmsHook*>(hookStorage.data());
    std::vector<char> playStorage(sizeof(PlayState), 0);
    PlayState* const play = reinterpret_cast<PlayState*>(playStorage.data());
    std::vector<char> playerStorage(sizeof(Player), 0);
    Player* const player = reinterpret_cast<Player*>(playerStorage.data());
    play->actorCtx.actorLists[ACTORCAT_PLAYER].first = &player->actor;
    PlayState* const savedPlay = MM_gPlayState;

    // The velocity a free hook gets, from a sentinel, and the verdict.
    auto speed = [hook](bool& verdict) {
        memset(hook, 0, sizeof(ArmsHook));
        f32 velocity = -1.0f;
        verdict = GameInteractor_Should(VB_HOOKSHOT_SET_SPEED, true, hook, &velocity);
        return velocity;
    };
    // A fresh hook handed to VB_HOOKSHOT_SHOOT with the verdict over the play state; the hook is left to inspect.
    auto shoot = [hook](bool verdictIn, PlayState* withPlay) {
        memset(hook, 0, sizeof(ArmsHook));
        MM_gPlayState = withPlay;
        return GameInteractor_Should(VB_HOOKSHOT_SHOOT, verdictIn, hook);
    };
    auto untouched = [hook]() {
        return hook->timer == 0 && hook->actionFunc == nullptr && hook->actor.parent == nullptr &&
               hook->actor.speed == 0.0f;
    };

    drive(0);
    bool speedVerdictOff = false;
    const f32 velocityOff = speed(speedVerdictOff);
    const bool shootVerdictOff = shoot(true, play);
    const bool shootUntouchedOff = untouched();

    drive(1);
    const size_t armedShoot = SettledCountForId<Vb>(VB_HOOKSHOT_SHOOT);
    const size_t armedSpeed = SettledCountForId<Vb>(VB_HOOKSHOT_SET_SPEED);
    bool speedVerdictOn = true;
    const f32 velocityOn = speed(speedVerdictOn);
    const bool shootVerdictOn = shoot(true, play);
    const bool fired = hook->timer == 13 && hook->actionFunc != nullptr && hook->actor.parent == &player->actor &&
                       hook->actor.speed > 39.9f && hook->actor.speed < 40.1f;
    const bool shootVerdictFired = shoot(false, play);
    const bool firedUntouched = untouched();
    const bool shootVerdictNoPlay = shoot(true, nullptr);
    const bool noPlayUntouched = untouched();

    drive(0);
    bool speedVerdictAfter = false;
    const f32 velocityAfter = speed(speedVerdictAfter);
    const bool shootVerdictAfter = shoot(true, play);
    const bool shootUntouchedAfter = untouched();
    MM_gPlayState = savedPlay;

    RC_ASSERT(speedVerdictOff && velocityOff == -1.0f, 26,
              "with Faster Hookshot off, VB_HOOKSHOT_SET_SPEED no longer returns the vanilla verdict or changed the "
              "velocity it was handed");
    RC_ASSERT(shootVerdictOff && shootUntouchedOff, 26,
              "with Faster Hookshot off, VB_HOOKSHOT_SHOOT no longer returns the vanilla verdict or changed the hook");
    RC_ASSERT(armedShoot == 1 && armedSpeed == 1, 26,
              "turning Faster Hookshot on did not register exactly one VB_HOOKSHOT_SHOOT and one "
              "VB_HOOKSHOT_SET_SPEED handler (Player/FasterHookshot.cpp is out of the link, or it stacks)");
    RC_ASSERT(!speedVerdictOn && velocityOn == 400.0f, 26,
              "with Faster Hookshot on, a free hook's velocity is not 400 (200 doubled), or the vanilla speed "
              "block still runs");
    RC_ASSERT(!shootVerdictOn && fired, 26,
              "with Faster Hookshot on, a hook about to fire was not fired at speed 40 with a 13-frame timer and "
              "parented to the Player, or the vanilla shot still runs");
    RC_ASSERT(!shootVerdictFired && firedUntouched, 26,
              "with Faster Hookshot on, a hook that had already fired was fired again");
    RC_ASSERT(shootVerdictNoPlay && noPlayUntouched, 26,
              "with Faster Hookshot on and no play state, VB_HOOKSHOT_SHOOT did not leave the vanilla shot to run");
    RC_ASSERT(speedVerdictAfter && velocityAfter == -1.0f && shootVerdictAfter && shootUntouchedAfter, 26,
              "Faster Hookshot's handlers stayed registered after its key went back off");
    printf("[TEST] 2Ship #1951: Faster Hookshot doubles the hook's speeds only while its key is on\n");
    return 0;
}

// ---- 2Ship #1972: Mayor Argues Until Moonfall keeps the meeting going (FAIL 24) -------------------------------------
// See MAYOR ARGUES UNTIL MOONFALL in the file header. The VB verdict is the one the five overlays pass ((day == 3) &&
// isNight), and the half-day mask is one z_actor.c decodes from an entry that excludes the Final Night.
int RunMayorArguesUntilMoonfallLeg() {
    using Vb = GameInteractor::ShouldVanillaBehavior;
    using HalfDays = GameInteractor::OnActorEntryHalfDaysBits;
    auto drive = [](int32_t value) {
        CVarSetInteger(kMayorArguesCVar, value);
        ShipInit::Init(kMayorArguesCVar);
        S2H::GameHooks::FlushPendingUnregistrations<Vb>();
        S2H::GameHooks::FlushPendingUnregistrations<HalfDays>();
    };
    // Raw weekEventReg writes, so arranging the leg dispatches no OnFlagSet.
    auto rawWeekEventReg = [](u32 flag, bool set) {
        const u8 cur = GET_WEEKEVENTREG(flag >> 8);
        WEEKEVENTREG(flag >> 8) = set ? (u8)(cur | (flag & 0xFF)) : (u8)(cur & (u8) ~(flag & 0xFF));
    };
    static constexpr s32 kVanillaMask = HALFDAYBIT_ALL & ~HALFDAYBIT_DAY3_NIGHT;
    static constexpr s32 kWidenedMask = HALFDAYBIT_ALL;
    // One entry's mask after dispatch. A NULL play means no play state at all.
    auto maskFor = [](s16 entryId, PlayState* play, s16 sceneId) {
        if (play != nullptr) {
            play->sceneId = sceneId;
        }
        PlayState* const savedPlay = MM_gPlayState;
        MM_gPlayState = play;
        ActorEntry entry;
        memset(&entry, 0, sizeof(entry));
        entry.id = entryId;
        s32 halfDaysBits = kVanillaMask;
        GameInteractor_ExecuteOnActorEntryHalfDaysBits(&entry, &halfDaysBits);
        MM_gPlayState = savedPlay;
        return halfDaysBits;
    };
    struct MauArguer {
        s16 id;
        const char* who;
    };
    const MauArguer arguers[] = { { ACTOR_EN_MUTO, "Mutoh (En_Muto)" },
                                  { ACTOR_EN_BAISEN, "Viscen (En_Baisen)" },
                                  { ACTOR_EN_HEISHI, "the soldier (En_Heishi)" },
                                  { ACTOR_EN_DAIKU, "the carpenter (En_Daiku)" } };

    std::vector<char> playStorage(sizeof(PlayState), 0);
    PlayState* const play = reinterpret_cast<PlayState*>(playStorage.data());
    const u8 savedHeartPieceByte = GET_WEEKEVENTREG(WEEKEVENTREG_RECEIVED_MAYOR_HEART_PIECE >> 8);
    const u8 savedResolvedByte = GET_WEEKEVENTREG(WEEKEVENTREG_RESOLVED_MAYOR_MEETING >> 8);
    auto restoreFlags = [&]() {
        WEEKEVENTREG(WEEKEVENTREG_RECEIVED_MAYOR_HEART_PIECE >> 8) = savedHeartPieceByte;
        WEEKEVENTREG(WEEKEVENTREG_RESOLVED_MAYOR_MEETING >> 8) = savedResolvedByte;
    };
    rawWeekEventReg(WEEKEVENTREG_RECEIVED_MAYOR_HEART_PIECE, false);
    rawWeekEventReg(WEEKEVENTREG_RESOLVED_MAYOR_MEETING, false);

    int failures = 0;
    auto expect = [&failures](bool ok, const char* what) {
        if (!ok) {
            printf("[TEST] FAIL(24): %s\n", what);
            failures++;
        }
    };

    // Key off: vanilla.
    drive(0);
    expect(GameInteractor_Should(VB_MAYOR_MEETING_END_ON_FINAL_NIGHT, true),
           "with Mayor Argues Until Moonfall off, the meeting no longer breaks up on the Final Night");
    for (const MauArguer& a : arguers) {
        if (maskFor(a.id, play, SCENE_SONCHONOIE) != kVanillaMask) {
            printf("[TEST] FAIL(24): with Mayor Argues Until Moonfall off, %s's entry mask changed\n", a.who);
            failures++;
        }
    }

    // Key on, before the Couple's Mask heart piece.
    drive(1);
    expect(SettledCountForId<Vb>(VB_MAYOR_MEETING_END_ON_FINAL_NIGHT) == 1,
           "turning Mayor Argues Until Moonfall on did not register exactly one VB_MAYOR_MEETING_END_ON_FINAL_NIGHT "
           "handler (Cycle/MayorArguesUntilMoonfall.cpp is out of the link, or it stacks)");
    expect(!GameInteractor_Should(VB_MAYOR_MEETING_END_ON_FINAL_NIGHT, true),
           "with Mayor Argues Until Moonfall on and no heart piece, the meeting still breaks up on the Final Night");
    expect(!GameInteractor_Should(VB_MAYOR_MEETING_END_ON_FINAL_NIGHT, false),
           "with Mayor Argues Until Moonfall on, the meeting breaks up before the Final Night");
    for (const MauArguer& a : arguers) {
        const s32 mask = maskFor(a.id, play, SCENE_SONCHONOIE);
        const s32 flaggedMask = maskFor((s16)(a.id | 0x8000), play, SCENE_SONCHONOIE);
        if (mask != kWidenedMask || flaggedMask != kWidenedMask) {
            printf("[TEST] FAIL(24): with Mayor Argues Until Moonfall on, %s's entry in the Mayor's Residence came "
                   "back 0x%X (flagged id 0x%X), expected 0x%X: it is not granted the Final Night\n",
                   a.who, (unsigned)mask, (unsigned)flaggedMask, (unsigned)kWidenedMask);
            failures++;
        }
        if (maskFor(a.id, play, SCENE_CLOCKTOWER) != kVanillaMask) {
            printf("[TEST] FAIL(24): with Mayor Argues Until Moonfall on, %s's entry outside the Mayor's Residence "
                   "was widened\n",
                   a.who);
            failures++;
        }
        if (maskFor(a.id, nullptr, 0) != kVanillaMask) {
            printf("[TEST] FAIL(24): with no play state, %s's entry mask changed\n", a.who);
            failures++;
        }
    }
    expect(maskFor(ACTOR_EN_DT, play, SCENE_SONCHONOIE) == kVanillaMask,
           "with Mayor Argues Until Moonfall on, Dotour's own entry (En_Dt) was widened; upstream lists only the four "
           "who argue with him");
    rawWeekEventReg(WEEKEVENTREG_RESOLVED_MAYOR_MEETING, true);
    expect(maskFor(ACTOR_EN_MUTO, play, SCENE_SONCHONOIE) == kVanillaMask,
           "with Mayor Argues Until Moonfall on, an entry was widened after the meeting was resolved");
    rawWeekEventReg(WEEKEVENTREG_RESOLVED_MAYOR_MEETING, false);

    // Key on, after the heart piece: the meeting ends as in vanilla.
    rawWeekEventReg(WEEKEVENTREG_RECEIVED_MAYOR_HEART_PIECE, true);
    expect(GameInteractor_Should(VB_MAYOR_MEETING_END_ON_FINAL_NIGHT, true),
           "with Mayor Argues Until Moonfall on, the meeting still runs on the Final Night after the heart piece");
    rawWeekEventReg(WEEKEVENTREG_RECEIVED_MAYOR_HEART_PIECE, false);

    // Key back off.
    drive(0);
    expect(GameInteractor_Should(VB_MAYOR_MEETING_END_ON_FINAL_NIGHT, true),
           "Mayor Argues Until Moonfall's VB handler stayed registered after its key went back off");
    expect(maskFor(ACTOR_EN_MUTO, play, SCENE_SONCHONOIE) == kVanillaMask,
           "Mayor Argues Until Moonfall's half-day handlers stayed registered after its key went back off");

    restoreFlags();
    if (failures != 0) {
        return 24;
    }
    printf("[TEST] 2Ship #1972: Mayor Argues Until Moonfall keeps the meeting going on the Final Night only while its "
           "key is on and the heart piece is not yet given\n");
    return 0;
}

// ---- 2Ship #1989: Hot Water Never Cools decides VB_COOL_HOT_WATER (FAIL 23) ----------------------------------------
// See HOT WATER NEVER COOLS in the file header. The verdict is the one Interface_UpdateBottleTimers passes (is this
// bottle Hot Spring Water?), and the argument is its bottle index.
int RunHotWaterNeverCoolsLeg() {
    using Vb = GameInteractor::ShouldVanillaBehavior;
    auto drive = [](int32_t value) {
        CVarSetInteger(kHotWaterNeverCoolsCVar, value);
        ShipInit::Init(kHotWaterNeverCoolsCVar);
        S2H::GameHooks::FlushPendingUnregistrations<Vb>();
    };

    drive(0);
    const bool coolsWhenOff = GameInteractor_Should(VB_COOL_HOT_WATER, true, 0);
    drive(1);
    const size_t armed = SettledCountForId<Vb>(VB_COOL_HOT_WATER);
    const bool coolsWhenOn = GameInteractor_Should(VB_COOL_HOT_WATER, true, 0);
    const bool otherBottleWhenOn = GameInteractor_Should(VB_COOL_HOT_WATER, false, 3);
    drive(0);
    const bool coolsAfterOff = GameInteractor_Should(VB_COOL_HOT_WATER, true, 0);

    RC_ASSERT(coolsWhenOff, 23,
              "with Hot Water Never Cools off, VB_COOL_HOT_WATER no longer returns the vanilla "
              "verdict, so Hot Spring Water stops cooling for everyone");
    RC_ASSERT(armed == 1, 23,
              "turning Hot Water Never Cools on did not register exactly one VB_COOL_HOT_WATER "
              "handler (Items/HotWaterNeverCools.cpp is out of the link, or it stacks)");
    RC_ASSERT(!coolsWhenOn, 23,
              "with Hot Water Never Cools on, a bottle of Hot Spring Water whose timer ran out "
              "still cools into Spring Water");
    RC_ASSERT(!otherBottleWhenOn, 23,
              "with Hot Water Never Cools on, a bottle that is not Hot Spring Water is "
              "turned into Spring Water");
    RC_ASSERT(coolsAfterOff, 23, "Hot Water Never Cools' handler stayed registered after its key went back off");
    printf("[TEST] 2Ship #1989: Hot Water Never Cools keeps Hot Spring Water hot only while its key is on\n");
    return 0;
}

// ---- 2Ship #1870, #1578, #1566: Active Item on B and VB_GET_ITEM_ON_BUTTON seam (FAIL 25) ---------------------------
// See ACTIVE ITEM ON B in the file header. Copies gSaveContext and MM_gPlayState first and puts both back on every
// exit, pass or fail.
int RunActiveItemOnBLeg() {
    using Vb = GameInteractor::ShouldVanillaBehavior;
    using OnUpdate = GameInteractor::OnActorUpdate;
    auto drive = [](int32_t value) {
        CVarSetInteger(kActiveItemOnBCVar, value);
        ShipInit::Init(kActiveItemOnBCVar);
        S2H::GameHooks::FlushPendingUnregistrations<Vb>();
        S2H::GameHooks::FlushPendingUnregistrations<OnUpdate>();
    };

    auto savedSave = std::make_unique<uint8_t[]>(sizeof(gSaveContext));
    memcpy(savedSave.get(), &gSaveContext, sizeof(gSaveContext));
    PlayState* const savedPlay = MM_gPlayState;
    struct RestoreGuard {
        uint8_t* save;
        PlayState* play;
        ~RestoreGuard() {
            CVarSetInteger(kActiveItemOnBCVar, 0);
            ShipInit::Init(kActiveItemOnBCVar);
            S2H::GameHooks::FlushPendingUnregistrations<Vb>();
            S2H::GameHooks::FlushPendingUnregistrations<OnUpdate>();
            memcpy(&gSaveContext, save, sizeof(gSaveContext));
            MM_gPlayState = play;
        }
    } guard{ savedSave.get(), savedPlay };

    static PlayState play;
    static Player player;
    memset(&play, 0, sizeof(play));
    memset(&player, 0, sizeof(player));
    memset(&gSaveContext, 0, sizeof(gSaveContext));
    play.actorCtx.actorLists[ACTORCAT_PLAYER].first = &player.actor;
    MM_gPlayState = &play;

    auto resetFixture = [&]() {
        gSaveContext.save.playerForm = PLAYER_FORM_HUMAN;
        gSaveContext.buttonStatus[EQUIP_SLOT_B] = BTN_ENABLED;
        gSaveContext.bButtonStatus = BTN_ENABLED;
        CUR_FORM_EQUIP(EQUIP_SLOT_B) = ITEM_SWORD_KOKIRI;
        player.transformation = PLAYER_FORM_HUMAN;
        player.currentMask = PLAYER_MASK_NONE;
        player.heldItemAction = PLAYER_IA_SWORD_TWO_HANDED;
        player.heldItemId = ITEM_SWORD_GREAT_FAIRY;
    };

    // (a) key off, GFS held, B: ITEM_SWORD_KOKIRI.
    drive(0);
    const size_t baseGetItem = SettledCountForId<Vb>(VB_GET_ITEM_ON_BUTTON);
    const size_t baseExitFp = SettledCountForId<Vb>(VB_EXIT_FIRST_PERSON_MODE_FROM_BUTTON);
    const size_t baseUpdate = SettledCountForId<OnUpdate>(ACTOR_PLAYER);
    resetFixture();
    RC_ASSERT(MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_B) == ITEM_SWORD_KOKIRI, 25,
              "(a) with Active Item on B off and GFS held, B did not return ITEM_SWORD_KOKIRI");

    // (b) key on, GFS held, B: ITEM_SWORD_GREAT_FAIRY.
    drive(1);
    resetFixture();
    RC_ASSERT(MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_B) == ITEM_SWORD_GREAT_FAIRY, 25,
              "(b) with Active Item on B on and GFS held, B did not return ITEM_SWORD_GREAT_FAIRY");

    // (c) key on, Deku Stick held, B: ITEM_DEKU_STICK.
    resetFixture();
    player.heldItemAction = PLAYER_IA_DEKU_STICK;
    player.heldItemId = ITEM_DEKU_STICK;
    RC_ASSERT(MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_B) == ITEM_DEKU_STICK, 25,
              "(c) with Active Item on B on and Deku Stick held, B did not return ITEM_DEKU_STICK");

    // (d) key on, GFS held, Zora transformation, B: ITEM_SWORD_KOKIRI.
    resetFixture();
    player.transformation = PLAYER_FORM_ZORA;
    RC_ASSERT(MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_B) == ITEM_SWORD_KOKIRI, 25,
              "(d) with Active Item on B on and GFS held as Zora Link, B did not return ITEM_SWORD_KOKIRI");

    // (e) key on, GFS held, Blast Mask worn, B: ITEM_SWORD_KOKIRI.
    resetFixture();
    player.currentMask = PLAYER_MASK_BLAST;
    RC_ASSERT(MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_B) == ITEM_SWORD_KOKIRI, 25,
              "(e) with Active Item on B on and Blast Mask worn, B did not return ITEM_SWORD_KOKIRI");

    // (f) key on, GFS held, B empty (ITEM_NONE): ITEM_SWORD_GREAT_FAIRY (#1578).
    resetFixture();
    CUR_FORM_EQUIP(EQUIP_SLOT_B) = ITEM_NONE;
    RC_ASSERT(MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_B) == ITEM_SWORD_GREAT_FAIRY, 25,
              "(f) with Active Item on B on and B empty, GFS held did not return ITEM_SWORD_GREAT_FAIRY (#1578)");

    // (g) key off, the seam: five dispatches with expected slots and isDpad flags (#1566, #1870).
    drive(0);
    resetFixture();
    struct SeamCall {
        int slot;
        bool isDpad;
    };
    std::vector<SeamCall> seamCalls;
    auto seamProbe = [&](GIVanillaBehavior, bool*, va_list originalArgs) {
        va_list args;
        va_copy(args, originalArgs);
        const int slot = va_arg(args, int);
        (void)va_arg(args, ItemId*);
        const bool isDpad = (bool)va_arg(args, int);
        va_end(args);
        seamCalls.push_back({ slot, isDpad });
    };
    const uint32_t probeId = S2H::GameHooks::RegisterForID<Vb>(VB_GET_ITEM_ON_BUTTON, seamProbe);
    (void)MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_B);
    (void)MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_C_LEFT);
    (void)MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_C_DOWN);
    (void)MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_C_RIGHT);
    (void)Player_Dpad_GetItemOnButton(&play, &player, EQUIP_SLOT_D_RIGHT);
    S2H::GameHooks::UnregisterForID<Vb>(probeId);
    S2H::GameHooks::FlushPendingUnregistrations<Vb>();
    const bool seamOk = seamCalls.size() == 5 && seamCalls[0].slot == EQUIP_SLOT_B && !seamCalls[0].isDpad &&
                        seamCalls[1].slot == EQUIP_SLOT_C_LEFT && !seamCalls[1].isDpad &&
                        seamCalls[2].slot == EQUIP_SLOT_C_DOWN && !seamCalls[2].isDpad &&
                        seamCalls[3].slot == EQUIP_SLOT_C_RIGHT && !seamCalls[3].isDpad &&
                        seamCalls[4].slot == EQUIP_SLOT_D_RIGHT && seamCalls[4].isDpad;
    RC_ASSERT(seamOk, 25, "(g) VB_GET_ITEM_ON_BUTTON did not pass all five button slots with expected isDpad");

    // (h) key back off: nothing of this TU stays registered, and (a) holds again.
    drive(0);
    resetFixture();
    const bool disarmed = SettledCountForId<Vb>(VB_GET_ITEM_ON_BUTTON) == baseGetItem &&
                          SettledCountForId<Vb>(VB_EXIT_FIRST_PERSON_MODE_FROM_BUTTON) == baseExitFp &&
                          SettledCountForId<OnUpdate>(ACTOR_PLAYER) == baseUpdate;
    RC_ASSERT(disarmed, 25, "(h) Active Item on B left a handler registered after its key went back off");
    RC_ASSERT(MM_Player_GetItemOnButton(&play, &player, EQUIP_SLOT_B) == ITEM_SWORD_KOKIRI, 25,
              "(h) after turning Active Item on B back off, B with GFS held did not return ITEM_SWORD_KOKIRI");

    printf("[TEST] 2Ship #1870: Active Item on B overrides B for scoped human Link and passes the 5-button seam\n");
    return 0;
}

// ---- #1728: Pause Menu Save is on by default (FAIL 27) and a SoH preset re-drives it (FAIL 28) ---------------------
// See PAUSE MENU SAVE'S DEFAULT in the file header. Both legs hold BgmReplay's other two gates off, so its
// VB_PLAY_SCENE_SEQUENCE count moves only with this key, and leave the key at a stored 0, re-driven, as
// ResetW6PhaseKeys does. Every leg sets the key's state itself first: RunW6Phases left it at a stored 0.
size_t PauseSaveDefaultHookCount() {
    return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_SAVE_ON_B_BUTTON_IN_PAUSE_MENU);
}

size_t PauseSaveDefaultBgmCount() {
    return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_PLAY_SCENE_SEQUENCE);
}

void PauseSaveDefaultHoldOtherBgmGates() {
    CVarSetInteger(kPauseSaveFasterTransitionsCVar, 0);
    ShipInit::Init(kPauseSaveFasterTransitionsCVar);
    CVarSetInteger(kPauseSaveDebugModeCVar, 0);
    ShipInit::Init(kPauseSaveDebugModeCVar);
}

void PauseSaveDefaultLeaveOff() {
    CVarSetInteger(kPauseSaveCVar, 0);
    ShipInit::Init(kPauseSaveCVar);
    (void)PauseSaveDefaultHookCount();
    (void)PauseSaveDefaultBgmCount();
}

int RunPauseSaveDefaultLeg() {
    auto savedSave = std::make_unique<uint8_t[]>(sizeof(gSaveContext));
    memcpy(savedSave.get(), &gSaveContext, sizeof(gSaveContext));
    struct RestoreGuard {
        uint8_t* save;
        ~RestoreGuard() {
            memcpy(&gSaveContext, save, sizeof(gSaveContext));
            PauseSaveDefaultLeaveOff();
        }
    } restore{ savedSave.get() };

    PauseSaveDefaultHoldOtherBgmGates();
    PauseSaveDefaultLeaveOff();
    const size_t baseHook = PauseSaveDefaultHookCount();
    const size_t baseBgm = PauseSaveDefaultBgmCount();

    // (a) The key absent: the helper every reader calls reads on.
    CVarClear(kPauseSaveCVar);
    RC_ASSERT(SavingEnhancements_PauseSaveOn() == 1, 27,
              "(a) with Pause Menu Save's key unset, SavingEnhancements_PauseSaveOn() is not 1: the default is no "
              "longer on (#1728, RSBS_MM_PAUSE_SAVE_DEFAULT)");

    // (b) Driven with the key absent: PauseSave.cpp's and BgmReplay.cpp's gates read on and arm one handler each.
    ShipInit::Init(kPauseSaveCVar);
    RC_ASSERT(PauseSaveDefaultHookCount() == baseHook + 1, 27,
              "(b) with the key unset and driven, VB_SAVE_ON_B_BUTTON_IN_PAUSE_MENU did not gain exactly one handler: "
              "PauseSave.cpp's gate does not read the shared default, so B in the pause menu offers no save");
    RC_ASSERT(PauseSaveDefaultBgmCount() == baseBgm + 1, 27,
              "(b) with the key unset and driven, VB_PLAY_SCENE_SEQUENCE did not gain exactly one handler: "
              "BgmReplay.cpp's Pause Menu Save gate does not read the shared default");

    // (c) MM_Combo_EndPauseSaveCommit reads on: it clears the pair the prompt set before its commit.
    gSaveContext.save.isOwlSave = true;
    gSaveContext.save.shipSaveInfo.pauseSaveEntrance = 0x1A30;
    MM_Combo_EndPauseSaveCommit();
    RC_ASSERT(!gSaveContext.save.isOwlSave && gSaveContext.save.shipSaveInfo.pauseSaveEntrance == -1, 27,
              "(c) with the key unset, MM_Combo_EndPauseSaveCommit left isOwlSave / pauseSaveEntrance set: it does "
              "not read the shared default, so a default-on pause save spawns Link standing on the next scene");

    // (d) A stored 0 wins everywhere.
    CVarSetInteger(kPauseSaveCVar, 0);
    ShipInit::Init(kPauseSaveCVar);
    RC_ASSERT(SavingEnhancements_PauseSaveOn() == 0, 27,
              "(d) with Pause Menu Save stored 0, SavingEnhancements_PauseSaveOn() is not 0: a player's off is lost");
    RC_ASSERT(PauseSaveDefaultHookCount() == baseHook && PauseSaveDefaultBgmCount() == baseBgm, 27,
              "(d) with Pause Menu Save stored 0 and driven, a PauseSave.cpp or BgmReplay.cpp handler stayed armed");
    gSaveContext.save.isOwlSave = true;
    gSaveContext.save.shipSaveInfo.pauseSaveEntrance = 0x1A30;
    MM_Combo_EndPauseSaveCommit();
    RC_ASSERT(gSaveContext.save.isOwlSave && gSaveContext.save.shipSaveInfo.pauseSaveEntrance == 0x1A30, 27,
              "(d) with Pause Menu Save stored 0, MM_Combo_EndPauseSaveCommit cleared the pair: it ignores the "
              "stored value");

    printf("[TEST] #1728: Pause Menu Save reads on with its key unset (both hook gates and the commit's clear), and a "
           "stored 0 keeps it off\n");
    return 0;
}

int RunPauseSavePresetRedriveLeg() {
    struct RestoreGuard {
        ~RestoreGuard() {
            (void)MM_ShipInit_EndBulkCVarWrite(); // closes a scope a failed assertion left open; 0 otherwise
            PauseSaveDefaultLeaveOff();
        }
    } restore;

    PauseSaveDefaultHoldOtherBgmGates();
    PauseSaveDefaultLeaveOff();
    const size_t offHook = PauseSaveDefaultHookCount();
    const size_t offBgm = PauseSaveDefaultBgmCount();

    // (a) What a SoH preset does to this key (it clears or replaces the whole gEnhancements block, then runs
    // ShipInit::InitAll, which the MM bridge does not forward), inside the bulk scope applyPreset opens (#1811), and
    // without wiping the block for the rest of the process. The gates froze off at the stored 0, so the key reads on
    // and nothing is armed: the staleness the scope's close fixes. The count check below is a precondition for (b),
    // not a regression lock: CVarClear runs no registrar.
    MM_ShipInit_BeginBulkCVarWrite();
    CVarClear(kPauseSaveCVar);
    RC_ASSERT(SavingEnhancements_PauseSaveOn() == 1, 28,
              "(a) after the key was cleared, SavingEnhancements_PauseSaveOn() is not 1");
    RC_ASSERT(PauseSaveDefaultHookCount() == offHook && PauseSaveDefaultBgmCount() == offBgm, 28,
              "(a) clearing the key alone changed a hook count, so (b) could not tell the re-drive from its absence");

    // (b) Closing the scope arms both gates at once, in step with the ticked row.
    const int armedKeys = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(PauseSaveDefaultHookCount() == offHook + 1 && PauseSaveDefaultBgmCount() == offBgm + 1, 28,
              "(b) closing the bulk CVar write did not arm exactly one VB_SAVE_ON_B_BUTTON_IN_PAUSE_MENU and one "
              "VB_PLAY_SCENE_SEQUENCE handler with the key unset: after a SoH preset the row shows Pause Menu Save "
              "on while B in Majora's Mask's pause menu still closes it");
    RC_ASSERT(armedKeys == 1, 28, "(b) the bulk CVar write's close did not report exactly the one key it changed");

    // (c) A stored 0 wins on the same path.
    MM_ShipInit_BeginBulkCVarWrite();
    CVarSetInteger(kPauseSaveCVar, 0);
    const int disarmedKeys = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(PauseSaveDefaultHookCount() == offHook && PauseSaveDefaultBgmCount() == offBgm, 28,
              "(c) closing a bulk CVar write that stored Pause Menu Save 0 left a handler armed");
    RC_ASSERT(disarmedKeys == 1, 28, "(c) the bulk CVar write's close did not report exactly the one key it changed");

    printf("[TEST] #1728: a SoH preset's re-drive arms Pause Menu Save's two gates when it cleared the key, and "
           "respects a stored 0\n");
    return 0;
}

// ---- #1811: a bulk CVar write re-arms the MM registrars of the keys it changed (FAIL 29) ---------------------------
// See A BULK CVAR WRITE RE-ARMS WHAT IT CHANGED in the file header.
constexpr const char* kBulkCVarWriteFastChestsCVar = "gEnhancements.FastChests";
constexpr const char* kBulkCVarWriteFrameAdvanceCVar = "gCheats.EasyFrameAdvance";
constexpr const char* kBulkCVarWriteFixTexturesOobCVar = "gEnhancements.FixTexturesOOB";
constexpr const char* kBulkCVarWriteCircleShadowCVar = "gFixes.FixCircleShadowStreaks";

size_t BulkCVarWriteChestCount() {
    return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_PLAY_SLOW_CHEST_CS);
}

void BulkCVarWriteLeaveOff() {
    CVarSetInteger(kBulkCVarWriteFastChestsCVar, 0);
    ShipInit::Init(kBulkCVarWriteFastChestsCVar);
    CVarSetInteger(kBulkCVarWriteFrameAdvanceCVar, 0);
    ShipInit::Init(kBulkCVarWriteFrameAdvanceCVar);
    PauseSaveDefaultLeaveOff();
    (void)BulkCVarWriteChestCount();
    (void)MainStartCount();
}

int RunBulkCVarWriteLeg() {
    // Fast Chests' gate is CVAR && !IS_RANDO, so the leg runs on a vanilla save; the whole SaveContext goes back after.
    auto savedSave = std::make_unique<uint8_t[]>(sizeof(gSaveContext));
    memcpy(savedSave.get(), &gSaveContext, sizeof(gSaveContext));
    const bool oobWasStored = CVarExists(kBulkCVarWriteFixTexturesOobCVar);
    const int32_t oobValue = CVarGetInteger(kBulkCVarWriteFixTexturesOobCVar, 0);
    const bool shadowWasStored = CVarExists(kBulkCVarWriteCircleShadowCVar);
    const int32_t shadowValue = CVarGetInteger(kBulkCVarWriteCircleShadowCVar, 1);
    struct RestoreGuard {
        uint8_t* save;
        bool oobWasStored;
        int32_t oobValue;
        bool shadowWasStored;
        int32_t shadowValue;
        ~RestoreGuard() {
            (void)MM_ShipInit_EndBulkCVarWrite(); // closes a scope a failed assertion left open; 0 otherwise
            memcpy(&gSaveContext, save, sizeof(gSaveContext));
            if (oobWasStored) {
                CVarSetInteger(kBulkCVarWriteFixTexturesOobCVar, oobValue);
            } else {
                CVarClear(kBulkCVarWriteFixTexturesOobCVar);
            }
            if (shadowWasStored) {
                CVarSetInteger(kBulkCVarWriteCircleShadowCVar, shadowValue);
            } else {
                CVarClear(kBulkCVarWriteCircleShadowCVar);
            }
            BulkCVarWriteLeaveOff();
        }
    } restore{ savedSave.get(), oobWasStored, oobValue, shadowWasStored, shadowValue };

    gSaveContext.save.shipSaveInfo.saveType = SAVETYPE_VANILLA;
    PauseSaveDefaultHoldOtherBgmGates();
    BulkCVarWriteLeaveOff();
    const size_t baseChest = BulkCVarWriteChestCount();
    const size_t baseMainStart = MainStartCount();
    const size_t baseHook = PauseSaveDefaultHookCount();
    const size_t baseBgm = PauseSaveDefaultBgmCount();

    // (a) Off to on, in one scope: a stored 1 for Fast Chests and Easy Frame Advance, and Pause Menu Save cleared from
    // a stored 0 (absent reads on). Nothing may arm before the scope closes (a write runs no registrar), which is what
    // lets the close's deltas be credited to the close.
    MM_ShipInit_BeginBulkCVarWrite();
    CVarSetInteger(kBulkCVarWriteFastChestsCVar, 1);
    CVarSetInteger(kBulkCVarWriteFrameAdvanceCVar, 1);
    CVarClear(kPauseSaveCVar);
    RC_ASSERT(BulkCVarWriteChestCount() == baseChest && MainStartCount() == baseMainStart &&
                  PauseSaveDefaultHookCount() == baseHook && PauseSaveDefaultBgmCount() == baseBgm,
              29, "(a) a hook count moved before the bulk CVar write closed, so the close could not be told apart");
    int driven = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(driven == 3, 29,
              "(a) closing the bulk CVar write did not drive exactly the three MM registrar keys it changed: it "
              "missed a change, or drove a key whose value did not change");
    RC_ASSERT(BulkCVarWriteChestCount() == baseChest + 1, 29,
              "(a) Fast Chests (COND_VB_SHOULD on VB_PLAY_SLOW_CHEST_CS) did not arm when a bulk CVar write turned it "
              "on: after a preset the row shows it on while Majora's Mask still plays the slow chest cutscene");
    RC_ASSERT(MainStartCount() == baseMainStart + 1, 29,
              "(a) Easy Frame Advance (COND_HOOK on OnGameStateMainStart) did not arm when a bulk CVar write turned it "
              "on");
    RC_ASSERT(PauseSaveDefaultHookCount() == baseHook + 1 && PauseSaveDefaultBgmCount() == baseBgm + 1, 29,
              "(a) Pause Menu Save's two gates did not arm when a bulk CVar write cleared its stored 0");

    // (b) An empty scope drives nothing: End compares against a fresh snapshot and re-drives only changes.
    MM_ShipInit_BeginBulkCVarWrite();
    driven = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(driven == 0, 29,
              "(b) an empty bulk CVar write drove registrars: it re-drives unchanged keys, or Begin did not refresh "
              "its snapshot");
    RC_ASSERT(BulkCVarWriteChestCount() == baseChest + 1 && MainStartCount() == baseMainStart + 1 &&
                  PauseSaveDefaultHookCount() == baseHook + 1 && PauseSaveDefaultBgmCount() == baseBgm + 1,
              29, "(b) an empty bulk CVar write changed a hook count (a registrar stacked or lost its hook)");

    // (c) On to off, in one scope: Fast Chests a stored 0, Easy Frame Advance cleared, Pause Menu Save a stored 0.
    MM_ShipInit_BeginBulkCVarWrite();
    CVarSetInteger(kBulkCVarWriteFastChestsCVar, 0);
    CVarClear(kBulkCVarWriteFrameAdvanceCVar);
    CVarSetInteger(kPauseSaveCVar, 0);
    driven = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(driven == 3, 29, "(c) closing the bulk CVar write did not drive exactly the three keys it turned off");
    RC_ASSERT(BulkCVarWriteChestCount() == baseChest && MainStartCount() == baseMainStart &&
                  PauseSaveDefaultHookCount() == baseHook && PauseSaveDefaultBgmCount() == baseBgm,
              29,
              "(c) a handler stayed armed after a bulk CVar write turned its option off: after a preset Majora's Mask "
              "keeps an option the row shows off");

    // (d) The gfx leg: Fix Out of Bounds Textures has no MM registrar, so the close must request the keyed reapply
    // (MM_GfxPatches_Reapply) instead. With no mm.o2r the reapply does nothing past its entry; the return value and
    // the reapply's call counter are the observables.
    int reapplies = MM_GfxPatchesTest_ReapplyRequests();
    MM_ShipInit_BeginBulkCVarWrite();
    CVarSetInteger(kBulkCVarWriteFixTexturesOobCVar, oobValue != 0 ? 0 : 1);
    driven = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(driven == 1, 29,
              "(d) a bulk CVar write that flipped Fix Out of Bounds Textures did not request exactly one gfx reapply "
              "(and no registrar drive): after a preset Majora's Mask keeps its old out-of-bounds texture patches");
    RC_ASSERT(MM_GfxPatchesTest_ReapplyRequests() == reapplies + 1, 29,
              "(d) the close of a bulk CVar write that flipped Fix Out of Bounds Textures did not call "
              "MM_GfxPatches_Reapply exactly once");
    reapplies = MM_GfxPatchesTest_ReapplyRequests();
    MM_ShipInit_BeginBulkCVarWrite();
    driven = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(driven == 0 && MM_GfxPatchesTest_ReapplyRequests() == reapplies, 29,
              "(d) an empty bulk CVar write requested a gfx reapply");
    MM_ShipInit_BeginBulkCVarWrite();
    if (oobWasStored) {
        CVarSetInteger(kBulkCVarWriteFixTexturesOobCVar, oobValue);
    } else {
        CVarClear(kBulkCVarWriteFixTexturesOobCVar);
    }
    driven = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(driven == 1 && MM_GfxPatchesTest_ReapplyRequests() == reapplies + 1, 29,
              "(d) putting Fix Out of Bounds Textures back did not request exactly one gfx reapply");

    // (e) Fix Circle Shadow Streaks is the one gfx key with an MM registrar. Begin must keep it out of the ShipInit
    // snapshot, so the close requests the owner-gated reapply and never drives that registrar, whose body is not
    // owner-gated. End returns 1 when it is excluded and 2 when it leaks into the snapshot (one drive plus one
    // reapply). Safe ROM-free either way: the registrar returns at its MM_Rando_AssetsReady() check.
    reapplies = MM_GfxPatchesTest_ReapplyRequests();
    MM_ShipInit_BeginBulkCVarWrite();
    CVarSetInteger(kBulkCVarWriteCircleShadowCVar, shadowValue != 0 ? 0 : 1);
    driven = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(driven == 1, 29,
              "(e) a bulk CVar write that flipped Fix Circle Shadow Streaks did not report exactly one gfx reapply "
              "and no registrar drive: the key leaked into the ShipInit snapshot, so its registrar ran under "
              "whichever game owns the resource cache");
    RC_ASSERT(MM_GfxPatchesTest_ReapplyRequests() == reapplies + 1, 29,
              "(e) the close of a bulk CVar write that flipped Fix Circle Shadow Streaks did not call "
              "MM_GfxPatches_Reapply exactly once");
    MM_ShipInit_BeginBulkCVarWrite();
    if (shadowWasStored) {
        CVarSetInteger(kBulkCVarWriteCircleShadowCVar, shadowValue);
    } else {
        CVarClear(kBulkCVarWriteCircleShadowCVar);
    }
    driven = MM_ShipInit_EndBulkCVarWrite();
    RC_ASSERT(driven == 1, 29, "(e) putting Fix Circle Shadow Streaks back did not request exactly one gfx reapply");

    printf("[TEST] #1811: a bulk CVar write re-arms the MM registrars of exactly the keys it changed (COND_VB_SHOULD, "
           "COND_HOOK and Pause Menu Save's default) and requests one gfx reapply for Fix Out of Bounds Textures and "
           "Fix Circle Shadow Streaks\n");
    return 0;
}

// ---- #1817: turning Debug Mode off re-drives Disable Object Dependency (FAIL 30) -----------------------------------
// See TURNING DEBUG MODE OFF RE-DRIVES DISABLE OBJECT DEPENDENCY in the file header.
constexpr const char* kDebugOffObjectDependencyCVar = "gDeveloperTools.DisableObjectDependency";

size_t DebugOffObjectDependencyCount() {
    return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_ENABLE_OBJECT_DEPENDENCY);
}

void DebugOffObjectDependencyClearBoth() {
    CVarClear(kDebugOffObjectDependencyCVar);
    ShipInit::Init(kDebugOffObjectDependencyCVar);
    CVarClear(kW6DevDebugModeCVar);
    ShipInit::Init(kW6DevDebugModeCVar);
    (void)DebugOffObjectDependencyCount();
}

int RunDebugOffObjectDependencyLeg() {
    const bool debugWasStored = CVarExists(kW6DevDebugModeCVar);
    const int32_t debugValue = CVarGetInteger(kW6DevDebugModeCVar, 0);
    const bool depWasStored = CVarExists(kDebugOffObjectDependencyCVar);
    const int32_t depValue = CVarGetInteger(kDebugOffObjectDependencyCVar, 0);
    struct RestoreGuard {
        bool debugWasStored;
        int32_t debugValue;
        bool depWasStored;
        int32_t depValue;
        ~RestoreGuard() {
            DebugOffObjectDependencyClearBoth();
            if (depWasStored) {
                CVarSetInteger(kDebugOffObjectDependencyCVar, depValue);
            }
            if (debugWasStored) {
                CVarSetInteger(kW6DevDebugModeCVar, debugValue);
            }
            ShipInit::Init(kDebugOffObjectDependencyCVar);
            ShipInit::Init(kW6DevDebugModeCVar);
            (void)DebugOffObjectDependencyCount();
        }
    } restore{ debugWasStored, debugValue, depWasStored, depValue };

    DebugOffObjectDependencyClearBoth();
    const size_t base = DebugOffObjectDependencyCount();

    // (a) Both on, each driven: the rewrite arms.
    CVarSetInteger(kW6DevDebugModeCVar, 1);
    ShipInit::Init(kW6DevDebugModeCVar);
    CVarSetInteger(kDebugOffObjectDependencyCVar, 1);
    ShipInit::Init(kDebugOffObjectDependencyCVar);
    RC_ASSERT(DebugOffObjectDependencyCount() == base + 1, 30,
              "(a) Disable Object Dependency did not arm VB_ENABLE_OBJECT_DEPENDENCY with Debug Mode on");

    // (b) Debug Mode off, only Debug Mode driven (what SoH's row runs): the clear must take the rewrite with it.
    CVarClear(kW6DevDebugModeCVar);
    ShipInit::Init(kW6DevDebugModeCVar);
    RC_ASSERT(!CVarExists(kDebugOffObjectDependencyCVar), 30,
              "(b) turning Debug Mode off did not clear Disable Object Dependency, or stored a value for it");
    RC_ASSERT(DebugOffObjectDependencyCount() == base, 30,
              "(b) turning Debug Mode off cleared Disable Object Dependency but left its VB_ENABLE_OBJECT_DEPENDENCY "
              "rewrite armed: RegisterDebugMode did not re-drive the key it cleared, and the row is disabled without "
              "Debug Mode, so the player cannot click it back");

    // (c) Debug Mode on with the key at 1: driving Debug Mode keeps both.
    CVarSetInteger(kW6DevDebugModeCVar, 1);
    ShipInit::Init(kW6DevDebugModeCVar);
    CVarSetInteger(kDebugOffObjectDependencyCVar, 1);
    ShipInit::Init(kDebugOffObjectDependencyCVar);
    ShipInit::Init(kW6DevDebugModeCVar);
    RC_ASSERT(CVarGetInteger(kDebugOffObjectDependencyCVar, 0) == 1 && DebugOffObjectDependencyCount() == base + 1, 30,
              "(c) driving Debug Mode while it is on cleared or disarmed Disable Object Dependency");

    // (d) Both off: driving Debug Mode arms nothing and stores neither key.
    DebugOffObjectDependencyClearBoth();
    ShipInit::Init(kW6DevDebugModeCVar);
    RC_ASSERT(DebugOffObjectDependencyCount() == base && !CVarExists(kDebugOffObjectDependencyCVar) &&
                  !CVarExists(kW6DevDebugModeCVar),
              30, "(d) driving Debug Mode off with Disable Object Dependency off armed the rewrite or stored a key");

    printf("[TEST] #1817: turning Debug Mode off clears Disable Object Dependency and disarms its "
           "VB_ENABLE_OBJECT_DEPENDENCY rewrite\n");
    return 0;
}

// ---- Phase 12 (#1215, #1221): the rando-forced gates the link dropped ------
// See PHASE 12 in the file header for the attribution of each bucket.
struct RandoGateCounts {
    size_t durability;
    size_t offer;
    size_t flagSet;
};

RandoGateCounts ReadRandoGateCounts() {
    return { SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_LOWER_RAZOR_SWORD_DURABILITY),
             SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GIVE_ITEM_FROM_OFFER),
             SettledUnkeyedCount<GameInteractor::OnFlagSet>() };
}

// The production rando arm path (Rando/Rando.cpp OnSaveLoadHandler's ShipInit half).
void DriveRandoArm(bool rando) {
    gSaveContext.save.shipSaveInfo.saveType = rando ? SAVETYPE_RANDO : SAVETYPE_VANILLA;
    ShipInit::Init("IS_RANDO");
}

// Raw flag writes for the setup, so arranging a leg dispatches no OnFlagSet.
void RawClearWeekEventReg(u32 flag) {
    WEEKEVENTREG(flag >> 8) = GET_WEEKEVENTREG(flag >> 8) & (u8) ~(flag & 0xFF);
}

struct RandoGateVerdicts {
    bool durabilityLowers;  // VB_LOWER_RAZOR_SWORD_DURABILITY's verdict
    bool walletFlagSet;     // the Oceanside wallet check's flag after a day-2 offer
    s32 offered;            // the item that offer ends up with
    bool movedInStays;      // BUYER_MOVED_IN after Mikau's grave sets it, reward not collected
    bool movedInWithReward; // BUYER_MOVED_IN after the reward is collected
};

RandoGateVerdicts ProbeRandoGates() {
    RandoGateVerdicts v{};
    v.durabilityLowers = GameInteractor_Should(VB_LOWER_RAZOR_SWORD_DURABILITY, true);

    // The Oceanside Spider House man at the entrance, offering the day-2 reward
    // with the wallet tier at 0 and the check's flag clear.
    RawClearWeekEventReg(WEEKEVENTREG_RECEIVED_OCEANSIDE_WALLET_UPGRADE);
    Actor sth;
    memset(&sth, 0, sizeof(sth));
    sth.id = ACTOR_EN_STH;
    sth.params = STH_TYPE_OCEANSIDE_SPIDER_HOUSE_GREET;
    GetItemId gi = GI_RUPEE_PURPLE;
    (void)GameInteractor_Should(VB_GIVE_ITEM_FROM_OFFER, true, &gi, &sth);
    v.walletFlagSet = CHECK_WEEKEVENTREG(WEEKEVENTREG_RECEIVED_OCEANSIDE_WALLET_UPGRADE);
    v.offered = (s32)gi;

    // Mikau's grave sets BUYER_MOVED_IN before the man has been spoken to.
    RawClearWeekEventReg(WEEKEVENTREG_OCEANSIDE_SPIDER_HOUSE_BUYER_MOVED_IN);
    RawClearWeekEventReg(WEEKEVENTREG_OCEANSIDE_SPIDER_HOUSE_COLLECTED_REWARD);
    SET_WEEKEVENTREG(WEEKEVENTREG_OCEANSIDE_SPIDER_HOUSE_BUYER_MOVED_IN);
    v.movedInStays = CHECK_WEEKEVENTREG(WEEKEVENTREG_OCEANSIDE_SPIDER_HOUSE_BUYER_MOVED_IN);

    // The reward collected: the squatter may move in now.
    RawClearWeekEventReg(WEEKEVENTREG_OCEANSIDE_SPIDER_HOUSE_BUYER_MOVED_IN);
    RawClearWeekEventReg(WEEKEVENTREG_OCEANSIDE_SPIDER_HOUSE_COLLECTED_REWARD);
    SET_WEEKEVENTREG(WEEKEVENTREG_OCEANSIDE_SPIDER_HOUSE_COLLECTED_REWARD);
    v.movedInWithReward = CHECK_WEEKEVENTREG(WEEKEVENTREG_OCEANSIDE_SPIDER_HOUSE_BUYER_MOVED_IN);
    return v;
}

// W6-CYCLE-CHEATS: the row-on leg (see the call in RunRandoGateLegs). @p disarmed is the vanilla baseline.
int RunGateRowLegs(const RandoGateCounts& disarmed) {
    struct GateRow {
        const char* key;
        size_t (*count)();
        bool (*answered)(const RandoGateVerdicts&); // null: no verdict probe (the Razor restore, MMCycleRazorSword's)
        size_t baseline;
    };
    const GateRow rows[] = {
        { "gCheats.UnbreakableRazorSword",
          []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_LOWER_RAZOR_SWORD_DURABILITY); },
          [](const RandoGateVerdicts& v) { return !v.durabilityLowers; }, disarmed.durability },
        { "gEnhancements.Cycle.OceansideWalletAnyDay",
          []() { return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_GIVE_ITEM_FROM_OFFER); },
          [](const RandoGateVerdicts& v) { return v.walletFlagSet && v.offered == GI_WALLET_ADULT; }, disarmed.offer },
        { "gEnhancements.Cycle.StopOceansideSpiderHouseSquatter",
          []() { return SettledUnkeyedCount<GameInteractor::OnFlagSet>(); },
          [](const RandoGateVerdicts& v) { return !v.movedInStays && v.movedInWithReward; }, disarmed.flagSet },
        { "gEnhancements.Cycle.DoNotResetRazorSword",
          []() { return SettledUnkeyedCount<GameInteractor::AfterEndOfCycleSave>(); }, nullptr,
          SettledUnkeyedCount<GameInteractor::AfterEndOfCycleSave>() },
    };
    for (const GateRow& row : rows) {
        CVarSetInteger(row.key, 1);
        ShipInit::Init(row.key);
        const size_t on = row.count();
        const bool answered = row.answered == nullptr || row.answered(ProbeRandoGates());
        CVarSetInteger(row.key, 0);
        ShipInit::Init(row.key);
        const size_t off = row.count();
        CVarClear(row.key);
        printf("[TEST] mm-registrar-coverage: (12) row on, rando off: %s registrants %zu -> %zu, answered %d; "
               "row off: %zu (expected +1, 1, back to %zu)\n",
               row.key, row.baseline, on, answered ? 1 : 0, off, row.baseline);
        RC_ASSERT(on == row.baseline + 1, 21,
                  "a gate's own row, turned on outside rando, did not register its gate exactly once - its TU is not "
                  "in the link, or the gate answers \"IS_RANDO\" alone, so the MM row SoH's menu draws does nothing "
                  "(#1236, #1240)");
        RC_ASSERT(answered, 21,
                  "a gate's own row, turned on outside rando, registered but did not answer as it does under rando "
                  "(#1236, #1240)");
        RC_ASSERT(off == row.baseline, 21,
                  "a gate stayed registered with its row off and rando off - nothing may arm it then (#1236, #1240)");
    }
    return 0;
}

int RunRandoGateLegs() {
    // ---- disarmed: the vanilla control and the baseline ----------------------
    DriveRandoArm(false);
    const RandoGateCounts before = ReadRandoGateCounts();
    const RandoGateVerdicts vanilla = ProbeRandoGates();
    printf("[TEST] mm-registrar-coverage: (12) vanilla file: durability lowers %d, wallet flag %d (offered 0x%02X), "
           "moved-in stays %d, moved-in with reward %d (expected 1, 0 (0x%02X), 1, 0)\n",
           vanilla.durabilityLowers, vanilla.walletFlagSet, (unsigned)vanilla.offered, vanilla.movedInStays,
           vanilla.movedInWithReward, (unsigned)GI_RUPEE_PURPLE);
    RC_ASSERT(vanilla.durabilityLowers, 18,
              "a vanilla file's Razor Sword does not lose durability - a rando-only gate leaked outside rando, "
              "and the leg-2 durability probe would be vacuous (#1215)");
    RC_ASSERT(!vanilla.walletFlagSet && vanilla.offered == GI_RUPEE_PURPLE, 18,
              "a vanilla file's day-2 Oceanside reward was rewritten - a rando-only gate leaked outside rando, and "
              "the leg-2 wallet probe would be vacuous (#1221)");
    RC_ASSERT(vanilla.movedInStays && !vanilla.movedInWithReward, 18,
              "a vanilla file's spider-house squatter flag was rewritten - a rando-only gate leaked outside rando, "
              "and the leg-2 squatter probe would be vacuous (#1221)");

    // ---- W6-CYCLE-CHEATS: each gate's own row, rando off --------------------------
    // With IS_RANDO off and the key on, the gate registers exactly once and answers as under rando; with both off it
    // is gone again. Red while the four TUs are unlinked (the port armed on "IS_RANDO" alone).
    if (const int rc = RunGateRowLegs(before); rc != 0) {
        return rc;
    }

    // ---- armed through the production path -----------------------------------
    DriveRandoArm(true);
    const RandoGateCounts after = ReadRandoGateCounts();
    printf("[TEST] mm-registrar-coverage: (12) rando arm: VB_LOWER_RAZOR_SWORD_DURABILITY %zu -> %zu, "
           "VB_GIVE_ITEM_FROM_OFFER %zu -> %zu, OnFlagSet %zu -> %zu (expected +1 each)\n",
           before.durability, after.durability, before.offer, after.offer, before.flagSet, after.flagSet);
    RC_ASSERT(after.durability == before.durability + 1, 19,
              "VB_LOWER_RAZOR_SWORD_DURABILITY did not gain exactly one registrant when rando armed - nothing "
              "answers the Razor's durability in a rando file, so ~100 hits break the seed's Razor into the Kokiri "
              "Sword (#1215)");
    RC_ASSERT(after.offer == before.offer + 1, 19,
              "VB_GIVE_ITEM_FROM_OFFER did not gain exactly one registrant when rando armed - the Oceanside Spider "
              "House reward is lost on day 2 or 3 in a rando file (#1221)");
    RC_ASSERT(after.flagSet == before.flagSet + 1, 19,
              "OnFlagSet did not gain exactly one registrant when rando armed - Mikau's grave moves the spider-house "
              "squatter in and the Oceanside reward is lost for the cycle in a rando file (#1221)");

    const RandoGateVerdicts rando = ProbeRandoGates();
    printf("[TEST] mm-registrar-coverage: (12) rando file: durability lowers %d, wallet flag %d (offered 0x%02X), "
           "moved-in stays %d, moved-in with reward %d (expected 0, 1 (0x%02X), 0, 1)\n",
           rando.durabilityLowers, rando.walletFlagSet, (unsigned)rando.offered, rando.movedInStays,
           rando.movedInWithReward, (unsigned)GI_WALLET_ADULT);
    RC_ASSERT(!rando.durabilityLowers, 20,
              "a rando file's Razor Sword still loses durability - ~100 hits break the seed's Razor (#1215)");
    RC_ASSERT(rando.walletFlagSet && rando.offered == GI_WALLET_ADULT, 20,
              "a rando file's day-2 Oceanside reward did not set the wallet check's flag - the reward is lost for "
              "the cycle (#1221)");
    RC_ASSERT(!rando.movedInStays, 20,
              "a rando file kept BUYER_MOVED_IN before the reward was collected - the man leaves the entrance and "
              "the Oceanside reward is lost for the cycle (#1221)");
    RC_ASSERT(rando.movedInWithReward, 20,
              "a rando file did not move the squatter in once the reward was collected (#1221)");

    // ---- #1574: frozen RO_HOOKSHOT_ANYWHERE arms VB_BE_HOOKSHOT_SURFACE under rando ----
    // Cheat is off (ResetCheatKeys). Under a rando save, Off (0) leaves VB_BE_HOOKSHOT_SURFACE
    // disarmed (even if the live gRando.Options CVar is non-zero), while On and Logical arm it
    // once; under a vanilla save, a non-zero slot arms nothing.
    {
        auto surfaceCount = []() {
            return SettledCountForId<GameInteractor::ShouldVanillaBehavior>(VB_BE_HOOKSHOT_SURFACE);
        };
        CVarSetInteger("gCheats.HookshotEverything", 0);
        CVarSetInteger("gRando.Options.RO_HOOKSHOT_ANYWHERE", RO_HOOKSHOT_ANYWHERE_LOGICAL);
        RANDO_SAVE_OPTIONS[RO_HOOKSHOT_ANYWHERE] = RO_HOOKSHOT_ANYWHERE_OFF;
        DriveRandoArm(true);
        const size_t hookOff = surfaceCount();
        const bool ansOff = GameInteractor_Should(VB_BE_HOOKSHOT_SURFACE, false);
        CVarClear("gRando.Options.RO_HOOKSHOT_ANYWHERE");

        RANDO_SAVE_OPTIONS[RO_HOOKSHOT_ANYWHERE] = RO_HOOKSHOT_ANYWHERE_ON;
        ShipInit::Init("IS_RANDO");
        ShipInit::Init("IS_RANDO");
        const size_t hookOn = surfaceCount();
        const bool ansOn = GameInteractor_Should(VB_BE_HOOKSHOT_SURFACE, false);

        RANDO_SAVE_OPTIONS[RO_HOOKSHOT_ANYWHERE] = RO_HOOKSHOT_ANYWHERE_LOGICAL;
        ShipInit::Init("IS_RANDO");
        const size_t hookLogical = surfaceCount();
        const bool ansLogical = GameInteractor_Should(VB_BE_HOOKSHOT_SURFACE, false);

        DriveRandoArm(false);
        const size_t hookVanilla = surfaceCount();
        const bool ansVanilla = GameInteractor_Should(VB_BE_HOOKSHOT_SURFACE, false);

        RANDO_SAVE_OPTIONS[RO_HOOKSHOT_ANYWHERE] = RO_HOOKSHOT_ANYWHERE_OFF;
        DriveRandoArm(false);
        const size_t hookRestored = surfaceCount();

        printf("[TEST] mm-registrar-coverage: (#1574) RO_HOOKSHOT_ANYWHERE: off=%zu/%d, on=%zu/%d, logical=%zu/%d, "
               "vanilla=%zu/%d, restored=%zu\n",
               hookOff, ansOff ? 1 : 0, hookOn, ansOn ? 1 : 0, hookLogical, ansLogical ? 1 : 0, hookVanilla,
               ansVanilla ? 1 : 0, hookRestored);
        RC_ASSERT(hookOff == 0 && !ansOff, 23, "RO_HOOKSHOT_ANYWHERE Off armed VB_BE_HOOKSHOT_SURFACE (#1574)");
        RC_ASSERT(hookOn == 1 && ansOn, 23, "RO_HOOKSHOT_ANYWHERE On did not arm VB_BE_HOOKSHOT_SURFACE (#1574)");
        RC_ASSERT(hookLogical == 1 && ansLogical, 23, "RO_HOOKSHOT_ANYWHERE Logical did not arm surface hook (#1574)");
        RC_ASSERT(hookVanilla == 0 && !ansVanilla, 23, "RO_HOOKSHOT_ANYWHERE leaked onto a vanilla save (#1574)");
        RC_ASSERT(hookRestored == 0, 23, "RO_HOOKSHOT_ANYWHERE left VB_BE_HOOKSHOT_SURFACE armed after restore");
    }
    return 0;
}

// W6-CYCLE-CHEATS: kCycleCheatRows (registered with the W6 list after Phase 4) in Phase 5's probe shape.
const std::vector<SkipKeyProbe>& CycleCheatProbes() {
    static const std::vector<SkipKeyProbe> probes = []() {
        std::vector<SkipKeyProbe> out;
        for (const CycleCheatRow& r : kCycleCheatRows) {
            out.push_back(SkipKeyProbe{ r.key, r.row, { SkipRegistry{ r.what, r.count, r.expected } } });
        }
        return out;
    }();
    return probes;
}

// W6-TIMERS: kTimerSplitRegistries (registered with the W6 list after Phase 4), one hook each, under the Enable key.
const std::vector<SkipKeyProbe>& TimerProbes() {
    static const std::vector<SkipKeyProbe> probes = []() {
        SkipKeyProbe probe{ "gSettings.TimeSplits.Enable", "Enable Time Splits", {} };
        for (const TimerSplitRegistry& r : kTimerSplitRegistries) {
            probe.registries.push_back(SkipRegistry{ r.what, r.count, 1 });
        }
        return std::vector<SkipKeyProbe>{ probe };
    }();
    return probes;
}

} // namespace

extern "C" int MM_RegistrarCoverage_RunHeadless(void) {
    printf("[TEST] mm-registrar-coverage: MM bring-up populates the registries BenPort's exclusion emptied (#516)\n");

    auto ctx = Ship::Context::GetInstance();
    RC_ASSERT(ctx != nullptr, 1, "Ship::Context singleton missing — run the shared bring-up first");
    RC_ASSERT(ctx->GetConsoleVariables() != nullptr, 1,
              "ConsoleVariables missing — ShipInit registrars and the CVar forcing below need them");

    // ---- Harness configuration, before any registration runs ---------------
    // Competing EN_ITEM00 registrants off and autosave on (see ATTRIBUTION in
    // the file header). These must be set before MM_Rando_Init, because
    // COND_ID_HOOK evaluates its gate once, at ShipInit::InitAll time.
    CVarSetInteger(kChuDropsCVar, 0);
    CVarSetInteger(kJPGrottosCVar, 0);
    CVarSetInteger(kAutosaveCVar, 1);
    // Phase 4: the five Cheats keys start OFF whatever the operator's config
    // holds, so MM_Rando_Init arms none of them and the probe below measures
    // only what its own ShipInit::Init drive registers.
    for (const auto& probe : kCheatProbes) {
        CVarSetInteger(probe.key, 0);
    }
    // Phase 5: the same for the Skips & Speed-ups keys. They are not default-on
    // for MM, but the operator's config may hold them on (OoT's rando preset
    // writes them true), and a TU that is linked would then arm at MM_Rando_Init
    // and shrink the delta the probe measures.
    for (const auto& probe : SkipProbes()) {
        CVarSetInteger(probe.key, 0);
    }
    // Phase 6: the same for the enhancement keys (an operator config may hold
    // any of them on, and a linked TU would then arm at MM_Rando_Init).
    for (const auto& probe : EnhProbes()) {
        CVarSetInteger(probe.key, 0);
    }
    // Phase 7: the same for the Audio Editor keys.
    for (const auto& probe : AudioProbes()) {
        AudioProbeKeyOff(probe);
    }
    // Phase 8: the same for Free Look.
    for (const auto& probe : FreeLookProbes()) {
        CVarSetInteger(probe.key, 0);
    }
    // Phase 9: the same for the key-gap keys (#1030-#1036, #1038).
    for (const auto& probe : KeyGapProbes()) {
        CVarSetInteger(probe.key, 0);
    }
    // The W6 phases (#1233): the same for every registered lane table.
    ZeroW6PhaseKeys(W6Phases());

    // ---- Non-vacuity: every probed registry starts empty -------------------
    // If any of these is already populated, the "non-empty after" assertions
    // below prove nothing, so refuse to run rather than pass vacuously.
    RC_ASSERT(SettledCountForId<GameInteractor::ShouldActorInit>(ACTOR_EN_ITEM00) == 0, 2,
              "ShouldActorInit[EN_ITEM00] was already populated before MM_Rando_Init — probe would be vacuous");
    RC_ASSERT(SettledCountForId<GameInteractor::OnOpenText>(CUSTOM_MESSAGE_ID) == 0, 2,
              "OnOpenText[0x004B] was already populated before MM_Rando_Init — probe would be vacuous");
    RC_ASSERT(SettledUnkeyedCount<GameInteractor::BeforeMoonCrashSaveReset>() == 0, 2,
              "BeforeMoonCrashSaveReset was already populated before MM_Rando_Init — probe would be vacuous");
    RC_ASSERT(SettledUnkeyedCount<GameInteractor::OnGameStateDrawFinish>() == 0, 2,
              "OnGameStateDrawFinish was already populated before MM_Rando_Init — probe would be vacuous");
    // #618 Phase 3: same non-vacuity contract for the two restored InitOTR
    // entries. Neither may have run before the production bring-up does.
    RC_ASSERT(MM_ExtensionRescan_CallCount() == 0, 2,
              "the ExtensionCache rescan already ran before MM_Rando_Init — probe would be vacuous (#618)");
    RC_ASSERT(MM_ExtensionRescan_Scanned() == 0, 2,
              "the MM-scoped ExtensionCache scan already completed before MM_Rando_Init — probe would be "
              "vacuous (#618)");
    RC_ASSERT(MM_ExtensionRescan_FlipbooksPatchedAfterScan() == 0, 2,
              "PlayerCustomFlipbooks_Patch already ran before MM_Rando_Init — probe would be vacuous (#618)");
    RC_ASSERT(SettledCountForId<GameInteractor::OnActorInit>(ACTOR_EN_ZOG) == 0, 2,
              "OnActorInit[EN_ZOG] was already populated before MM_Rando_Init — probe would be vacuous (#1022)");

    // ---- The production bring-up -------------------------------------------
    // Once-only guarded internally; this row is the only caller in its process.
    //
    // TWO PHASES since ADR 0010 increment 2 (solver-inventory P13). The CORE
    // phase is everything in this row's coverage; the ASSET phase DEFERS with no
    // archives mounted, which is its entire purpose — the creation event runs
    // the core phase at OoT's file-create seam with MM never booted, and a latch
    // consumed there would rob the real MM boot of GfxPatcher, the tracker icons,
    // the asset-gated display-list copies and the ExtensionCache rescan.
    MM_Rando_Init();

    // P13, asserted rather than assumed: a full MM_Rando_Init in a ROM-free
    // process must leave the asset phase UNLATCHED. If this ever reads 1 here,
    // the split has silently collapsed back into one guard and the next real MM
    // boot after a creation event will skip every asset-dependent step.
    RC_ASSERT(MM_Rando_AssetPhaseLatched() == 0, 10,
              "the ASSET phase latched in a ROM-free process — a creation-time core bring-up would consume the "
              "real MM boot's asset work (ADR 0010 increment 2, P13)");

    // #618's trailing InitOTR pair belongs to the ASSET phase (the flipbook
    // patch latches the Alt Assets state it resolved for, so it must not run
    // before the ExtensionCache has seen MM's archives). Driven by name here,
    // which is what keeps this row's #618 coverage ROM-free: it is the SAME
    // function the asset phase calls, at the same point in the order.
    MM_ExtensionRescan_AfterArchiveMount();

    // ---- CustomItem::RegisterHooks (#516 critical) -------------------------
    // Without it CustomItem::Spawn's ACTOR_EN_ITEM00/ITEM00_NOTHING placeholder
    // is never swapped for the real item: every rando reward and every
    // cross-game arrival delivers nothing.
    const size_t enItem00Registrants = SettledCountForId<GameInteractor::ShouldActorInit>(ACTOR_EN_ITEM00);
    RC_ASSERT(enItem00Registrants > 0, 3,
              "ShouldActorInit[EN_ITEM00] empty after MM_Rando_Init — CustomItem::RegisterHooks never ran, "
              "every randomized custom item is uncollectable (#516)");
    // Attribution integrity, not a feature assertion. With ChuDrops and
    // JPGrottos forced off, CustomItem's unconditional registrant is the only
    // one that may be here. A second means a competing gate came on -- most
    // likely EnItem00.cpp's IS_RANDO leg, if a shared-process `--test all`
    // ordering left saveType == SAVETYPE_RANDO -- and the probe above would no
    // longer be evidence that CustomItem ran. Fail loudly rather than pass on
    // someone else's registrant; if a fifth registrant is added deliberately,
    // update the ATTRIBUTION note in this file's header along with this count.
    RC_ASSERT(enItem00Registrants == 1, 7,
              "ShouldActorInit[EN_ITEM00] has a competing registrant — the CustomItem probe above is no longer "
              "attributable; see ATTRIBUTION in this file's header (#516)");

    // ---- CustomMessage::RegisterHooks (#516 critical) ----------------------
    // Its registrant is the only code that clears loadFromMessageTable and
    // loads the staged custom message; without it MM falls through to the real
    // vanilla message table and every rando/hint textbox renders entry 0x004B.
    RC_ASSERT(SettledCountForId<GameInteractor::OnOpenText>(CUSTOM_MESSAGE_ID) > 0, 4,
              "OnOpenText[0x004B] empty after MM_Rando_Init — CustomMessage::RegisterHooks never ran, "
              "every rando/hint textbox renders vanilla message 0x004B (#516)");

    // ---- RegisterSavingEnhancements (#516 Phase 2) -------------------------
    // Sole registrant of BeforeMoonCrashSaveReset. Also carries the OnSaveLoad
    // leg that seeds shipSaveContext.lastTimeLog — the seeder whose absence
    // injected a full Unix epoch into filePlaytime (#513).
    RC_ASSERT(SettledUnkeyedCount<GameInteractor::BeforeMoonCrashSaveReset>() > 0, 5,
              "BeforeMoonCrashSaveReset empty after MM_Rando_Init — RegisterSavingEnhancements never ran, "
              "owl-save persistence and moon-crash cleanup are inert (#516)");

    // ---- RegisterAutosave (#516 Phase 2; ungateable by symbol name) --------
    // Sole registrant of OnGameStateDrawFinish, and the reason this row exists
    // at all: OoT's static twin makes the CI name-grep unattributable.
    RC_ASSERT(SettledUnkeyedCount<GameInteractor::OnGameStateDrawFinish>() > 0, 6,
              "OnGameStateDrawFinish empty after MM_Rando_Init — RegisterAutosave never ran, "
              "MM has no periodic autosave and no autosave icon (#516)");

    // ---- #618 / #516 Phase 3: the last two InitOTR entries ------------------
    // Presence. Neither entry has a hook registry to probe, so what is probed
    // instead is that the bring-up REACHED them: the rescan completed, and the
    // flipbook patch was then called. Without the rescan MM's own archives are
    // absent from the shared ExtensionCache and every ResourceMgr_FileExists on
    // an MM path reads false — MM's HD gfxprint font and the static FD/Deku/
    // Goron faces both silently stay vanilla.
    RC_ASSERT(MM_ExtensionRescan_CallCount() == 1, 8,
              "MM_Rando_Init did not call the ExtensionCache rescan exactly once — MM's archives never reach "
              "the shared extension map, so every MM custom-asset check reads false (#618)");
    RC_ASSERT(MM_ExtensionRescan_Scanned() == 1, 8,
              "the MM-scoped ExtensionCache scan did not complete during MM_Rando_Init — MM custom assets are "
              "invisible to ResourceMgr_FileExists (#618)");
    // Order. PlayerCustomFlipbooks_Patch latches the Alt Assets state it
    // resolved for (sFacePatchAltState) and re-evaluates only when that state
    // changes, so being called before the rescan would decide "no custom faces"
    // from a cache that had not yet seen MM's archives, until the next Alt
    // Assets toggle. This flag is only set when the patch ran with the scan
    // already complete, which is the ROM-free evidence of that ordering.
    RC_ASSERT(MM_ExtensionRescan_FlipbooksPatchedAfterScan() == 1, 9,
              "PlayerCustomFlipbooks_Patch did not run after the ExtensionCache rescan — its Alt Assets latch "
              "would fix MM's faces to vanilla against an unscanned cache (#618)");

    // ---- #1005-#1009: the five Cheats TUs -----------------------------------
    // Each probe turns ONE key on, drives ShipInit::Init(key), and requires its
    // registry to rise by exactly one. The baseline is read per probe, after the
    // previous probe's registrant is already counted, so the three
    // OnGameStateUpdate keys are attributed one at a time.
    for (const auto& probe : kCheatProbes) {
        const size_t before = probe.count();
        CVarSetInteger(probe.key, 1);
        ShipInit::Init(probe.key);
        const size_t after = probe.count();
        if (after != before + 1) {
            printf("[TEST] FAIL(11): %s went %zu -> %zu when %s was turned on, expected exactly +1 - its "
                   "Cheats/*.cpp registrar is not in the link (a plain 2ship_enh archive drops a TU whose only "
                   "anchor is a RegisterShipInitFunc), so the shared Cheats row does nothing in Majora's "
                   "Mask (#1005-#1009)\n",
                   probe.what, before, after, probe.key);
            ResetCheatKeys();
            return 11;
        }
    }
    ResetCheatKeys();

    // ---- #1022: HealingMikauAudio, the one unconditional Story TU -----------
    // Registers OnActorInit[EN_ZOG] at InitAll whatever any CVar says, and is the
    // only registrant of that bucket (SkipPushingMikau is ShouldActorInit).
    RC_ASSERT(SettledCountForId<GameInteractor::OnActorInit>(ACTOR_EN_ZOG) == 1, 12,
              "OnActorInit[EN_ZOG] is not exactly one after MM_Rando_Init - StoryCutscenes/HealingMikauAudio.cpp "
              "is not in the link, so the Healing Mikau cutscene loses its Great Bay Coast BGM (#1022)");

    // ---- #1018-#1022: the Skips & Speed-ups TUs ------------------------------
    // Each probe turns ONE key on, drives ShipInit::Init(key), and requires every
    // registry the key's TUs write to to rise by exactly the table's count. The
    // baseline is read per probe after the previous key was put back to 0.
    for (const auto& probe : SkipProbes()) {
        std::vector<size_t> before;
        for (const auto& reg : probe.registries) {
            before.push_back(reg.count());
        }
        CVarSetInteger(probe.key, 1);
        ShipInit::Init(probe.key);
        for (size_t i = 0; i < probe.registries.size(); ++i) {
            const auto& reg = probe.registries[i];
            const size_t after = reg.count();
            if (after != before[i] + reg.expected) {
                printf("[TEST] FAIL(13): %s went %zu -> %zu when %s was turned on, expected exactly +%zu - the "
                       "Skips & Speed-ups TU(s) behind the \"%s\" row are not in the link (a plain 2ship_enh "
                       "archive drops a TU whose only anchor is a RegisterShipInitFunc), so the row does "
                       "nothing in Majora's Mask (#1018-#1022)\n",
                       reg.what, before[i], after, probe.key, reg.expected, probe.row);
                ResetSkipKeys();
                ResetCheatKeys();
                return 13;
            }
        }
        // Back to 0 before the next key so the buckets two keys share
        // (VB_START_CUTSCENE) are measured one key at a time.
        CVarSetInteger(probe.key, 0);
        ShipInit::Init(probe.key);
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
    ResetSkipKeys();

    // ---- #1010-#1017: the eight enhancement TUs ------------------------------
    // Same drive as the Skips & Speed-ups loop above: ONE key on, ShipInit::Init
    // (key), every registry the key's TU writes to must move by exactly the
    // table's count (0 meaning "must not move"). The key is driven TWICE so a
    // registrar that stacks a registration per toggle shows up as a second delta.
    for (const auto& probe : EnhProbes()) {
        std::vector<size_t> before;
        for (const auto& reg : probe.registries) {
            before.push_back(reg.count());
        }
        CVarSetInteger(probe.key, 1);
        ShipInit::Init(probe.key);
        ShipInit::Init(probe.key);
        for (size_t i = 0; i < probe.registries.size(); ++i) {
            const auto& reg = probe.registries[i];
            const size_t after = reg.count();
            if (after != before[i] + reg.expected) {
                printf("[TEST] FAIL(14): %s went %zu -> %zu when %s was turned on and driven twice, expected "
                       "exactly +%zu - the enhancement TU behind the \"%s\" row is not in the link (a plain "
                       "2ship_enh archive drops a TU whose only anchor is a RegisterShipInitFunc), or it stacks "
                       "a registration per toggle, so the row does nothing or misbehaves in Majora's Mask "
                       "(#1010-#1017)\n",
                       reg.what, before[i], after, probe.key, reg.expected, probe.row);
                ResetEnhKeys();
                ResetSkipKeys();
                ResetCheatKeys();
                ResetAudioKeys();
                return 14;
            }
        }
        CVarSetInteger(probe.key, 0);
        ShipInit::Init(probe.key);
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
    ResetEnhKeys();

    // ---- #1024-#1026, #1239: the Audio Editor TUs ------------------------------
    // Same drive as the enhancement loop above: ONE key on, ShipInit::Init(key)
    // twice, every registry the key's TU writes to must move by exactly the
    // table's count.
    for (const auto& probe : AudioProbes()) {
        std::vector<size_t> before;
        for (const auto& reg : probe.registries) {
            before.push_back(reg.count());
        }
        AudioProbeKeyOn(probe);
        ShipInit::Init(probe.key);
        ShipInit::Init(probe.key);
        for (size_t i = 0; i < probe.registries.size(); ++i) {
            const auto& reg = probe.registries[i];
            const size_t after = reg.count();
            if (after != before[i] + reg.expected) {
                printf("[TEST] FAIL(15): %s went %zu -> %zu when %s was turned on and driven twice, expected "
                       "exactly +%zu - the Audio Editor TU behind the \"%s\" row is not in the link (a plain "
                       "2ship_enh archive drops a TU whose only anchor is a RegisterShipInitFunc), or it stacks "
                       "a registration per toggle, so the row does nothing or misbehaves in Majora's Mask "
                       "(#1024-#1026)\n",
                       reg.what, before[i], after, probe.key, reg.expected, probe.row);
                ResetAudioKeys();
                ResetEnhKeys();
                ResetSkipKeys();
                ResetCheatKeys();
                return 15;
            }
        }
        AudioProbeKeyOff(probe);
        ShipInit::Init(probe.key);
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
    ResetAudioKeys();

    // ---- #1023: Free Look ------------------------------------------------------
    // Same drive as the Audio Editor loop above.
    for (const auto& probe : FreeLookProbes()) {
        std::vector<size_t> before;
        for (const auto& reg : probe.registries) {
            before.push_back(reg.count());
        }
        CVarSetInteger(probe.key, 1);
        ShipInit::Init(probe.key);
        ShipInit::Init(probe.key);
        for (size_t i = 0; i < probe.registries.size(); ++i) {
            const auto& reg = probe.registries[i];
            const size_t after = reg.count();
            if (after != before[i] + reg.expected) {
                printf("[TEST] FAIL(16): %s went %zu -> %zu when %s was turned on and driven twice, expected "
                       "exactly +%zu - Camera/FreeLook.cpp behind the \"%s\" row is not in the link (a plain "
                       "2ship_enh archive drops a TU whose only anchor is a RegisterShipInitFunc), or it stacks "
                       "a registration per toggle, so Free Look, Camera Distance and Camera Transition Speed do "
                       "nothing or misbehave in Majora's Mask (#1023)\n",
                       reg.what, before[i], after, probe.key, reg.expected, probe.row);
                ResetFreeLookKeys();
                ResetAudioKeys();
                ResetEnhKeys();
                ResetSkipKeys();
                ResetCheatKeys();
                return 16;
            }
        }
        CVarSetInteger(probe.key, 0);
        ShipInit::Init(probe.key);
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
    ResetFreeLookKeys();

    // ---- #1030-#1034: the five key-gap rows --------------------------------------
    // Same drive as Free Look above.
    for (const auto& probe : KeyGapProbes()) {
        std::vector<size_t> before;
        for (const auto& reg : probe.registries) {
            before.push_back(reg.count());
        }
        CVarSetInteger(probe.key, 1);
        ShipInit::Init(probe.key);
        ShipInit::Init(probe.key);
        for (size_t i = 0; i < probe.registries.size(); ++i) {
            const auto& reg = probe.registries[i];
            const size_t after = reg.count();
            if (after != before[i] + reg.expected) {
                printf("[TEST] FAIL(17): %s went %zu -> %zu when %s was turned on and driven twice, expected "
                       "exactly +%zu - the TU(s) behind the \"%s\" row are not in the link (a plain 2ship_enh "
                       "archive drops a TU whose only anchor is a RegisterShipInitFunc), or one stacks a "
                       "registration per toggle, so the row SoH's menu draws does nothing or misbehaves in "
                       "Majora's Mask (#1030-#1034)\n",
                       reg.what, before[i], after, probe.key, reg.expected, probe.row);
                ResetKeyGapKeys();
                ResetFreeLookKeys();
                ResetAudioKeys();
                ResetEnhKeys();
                ResetSkipKeys();
                ResetCheatKeys();
                return 17;
            }
        }
        CVarSetInteger(probe.key, 0);
        ShipInit::Init(probe.key);
        for (const auto& reg : probe.registries) {
            (void)reg.count();
        }
    }
    ResetKeyGapKeys();

    // ---- #1233: the W6 phases, every registered lane table ------------------------
    if (const int rc = RunW6PhaseList(); rc != 0) {
        return rc;
    }

    // ---- #1236 (review H1): MM Enable Bombchu Drops converts only while Link has Bombchus --------
    if (const int rc = RunChuDropsRuleLeg(); rc != 0) {
        return rc;
    }

    // ---- 2Ship #1951: Faster Hookshot doubles the hook's speeds -------------------------------------------------
    if (const int rc = RunFasterHookshotLeg(); rc != 0) {
        return rc;
    }

    // ---- 2Ship #1972: Mayor Argues Until Moonfall keeps the meeting going on the Final Night --------------------
    if (const int rc = RunMayorArguesUntilMoonfallLeg(); rc != 0) {
        return rc;
    }

    // ---- 2Ship #1989: Hot Water Never Cools keeps Hot Spring Water from cooling -------------------------------------
    if (const int rc = RunHotWaterNeverCoolsLeg(); rc != 0) {
        return rc;
    }

    // ---- 2Ship #1870, #1578, #1566: Active Item on B overrides B and passes the 5-button seam -----------------------
    if (const int rc = RunActiveItemOnBLeg(); rc != 0) {
        return rc;
    }

    // ---- #1728: Pause Menu Save is on by default, and a SoH preset re-drives it -----------------------------------
    if (const int rc = RunPauseSaveDefaultLeg(); rc != 0) {
        return rc;
    }
    if (const int rc = RunPauseSavePresetRedriveLeg(); rc != 0) {
        return rc;
    }

    // ---- #1811: a bulk CVar write (a preset, a dropped config) re-arms the MM registrars of the keys it changed
    // ------
    if (const int rc = RunBulkCVarWriteLeg(); rc != 0) {
        return rc;
    }

    // ---- #1817: turning Debug Mode off re-drives Disable Object Dependency -------------------------------------
    if (const int rc = RunDebugOffObjectDependencyLeg(); rc != 0) {
        return rc;
    }

    // ---- #1215, #1221: the rando-forced gates the link dropped -------------------
    // The whole SaveContext is saved and copied back, and the "IS_RANDO" drive
    // re-runs under the restored saveType, on pass and on fail.
    {
        auto savedSave = std::make_unique<uint8_t[]>(sizeof(gSaveContext));
        memcpy(savedSave.get(), &gSaveContext, sizeof(gSaveContext));
        memset(&gSaveContext, 0, sizeof(gSaveContext));
        const int rc = RunRandoGateLegs();
        memcpy(&gSaveContext, savedSave.get(), sizeof(gSaveContext));
        ShipInit::Init("IS_RANDO");
        if (rc != 0) {
            return rc;
        }
    }

    printf("[TEST] mm-registrar-coverage: PASS (4 re-homed registrars populated their registries; the two "
           "Phase-3 ExtensionCache entries ran, in order; the 7 Cheats keys each armed one hook; the 5 "
           "Skips & Speed-ups keys each armed their TUs; the 9 enhancement keys of #1010-#1017 each armed "
           "theirs; the 3 Audio Editor keys of #1024-#1026 each armed theirs; Free Look "
           "of #1023 armed both its hooks; the 10 key-gap keys of #1030-#1038 and #1123 each armed their TUs; "
           "the three rando-forced gates of #1215/#1221 arm under rando and answer as upstream)\n");
    return 0;
}

#endif /* RSBS_SINGLE_EXECUTABLE */
