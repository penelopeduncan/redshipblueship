# Golden determinism digests: what they pin, and how to re-pin them

RedShipBlueShip generates one paired OoT+MM world from one seed. Two different
properties of that generator get confused constantly, and until #688 only one of
them was tested:

| Property | Question | Enforced by |
|---|---|---|
| **Reproducibility** | does the same seed produce the same world *twice in a row*? | `SeedDeterminism`, `MMPairedAttemptDeterminism` (self-diff rows) |
| **Stability** | does the same seed still produce *the world we shipped*? | `GoldenSeedDigestDefault`, `GoldenSeedDigestProfileV1`, `GoldenPairedAttemptDigest`, `GoldenSeedDigestArmedCaps`, `GoldenSeedDigestEntrances`, `GoldenSeedDigestExcludesTricks`, `GoldenSeedDigestShopsanity`, `GoldenSeedDigestDirectionForward`, `GoldenSeedDigestAllMasks`, `GoldenSeedDigestBeatableOnly`, `GoldenSeedDigestNoLogic`, `GoldenSeedDigestMMConfined`, `GoldenSeedDigestNewOptions`, `GoldenSeedDigestOoTConfined`, `GoldenSeedDigestWorldPickups` (golden rows), `GoldenSeedDigestPlayerPath` (the player's path against the default golden), and `GoldenSeedDigestMMNearlyNoLogic` (an explicit MM Logic against the default golden, #1367) |

The self-diff rows run one seed twice and compare the two runs **against each
other**. Nothing in them compares anything to a stored value, so a change that
moves every placement *deterministically* passes all of them, green and
unremarked. That is not hypothetical: a reachability gate that computed its
closure from a stale simulated inventory silently removed nine reachable hosts
from the cross-game pool, and every determinism row passed on that binary.

The golden rows close that gap. Each runs one generation and compares its digest
against a text file committed under `tests/golden/`. **A green self-diff row is
never evidence that a world did not change.** If you need to make that claim,
cite a golden row, or a measured before/after comparison.

## The files

```
tests/golden/seed-digest-default.txt      # --test rando-determinism, SHIPPED profile
tests/golden/seed-digest-profile-v1.txt   # --test rando-determinism, RSBS_DIAG_CVARS=gRandoSettings.ShuffleSongs=2
tests/golden/paired-attempt-digest.txt    # --test mm-paired-attempt, the ladder world
tests/golden/seed-digest-armed-caps.txt   # --test rando-armed-caps-digest, every give-capability family armed (the composed bag)
tests/golden/seed-digest-entrances.txt    # --test rando-determinism, RSBS_DIAG_CVARS=gRandoSettings.ShuffleInteriorsEntrances=2,gRandoSettings.ShuffleOverworldEntrances=1
tests/golden/seed-digest-excludes-tricks.txt     # --test rando-determinism, OoT and MM excludes and tricks (#982)
tests/golden/seed-digest-shopsanity.txt          # --test rando-determinism, OoT Shop Shuffle with Balanced (drawn) prices (#982)
tests/golden/seed-digest-direction-forward.txt   # --test rando-determinism, RSBS_DIAG_CVARS=gCombo.Rando.Direction=2 (#982)
tests/golden/seed-digest-all-masks.txt           # --test rando-determinism, every mask option on: the five shared masks (#978), the Blast and Stone Masks in OoT and their shared variants (#979), the Gerudo, Skull and Spooky Masks in MM and their shared variants (#980)
tests/golden/seed-digest-beatable-only.txt       # --test rando-determinism, RSBS_DIAG_CVARS=gCombo.Rando.Logic=2 (#1367 R5)
tests/golden/seed-digest-no-logic.txt            # --test rando-determinism, RSBS_DIAG_CVARS=gCombo.Rando.Logic=1 (#1367 R5)
tests/golden/seed-digest-mm-confined.txt         # --test rando-determinism, MM's Small Keys, Boss Keys, chest and freestanding Stray Fairies at Own Dungeon, and its dead RO_SHUFFLE_SONGS=1 (#1502, #1548)
tests/golden/seed-digest-new-options.txt         # --test rando-determinism, the clean save break's options on: MM Wonder Items, Hive Drops, Grass Drops, Butterflies; OoT Butterfly Fairies (#1406, #1410, #1407; generated at #1363's gate)
tests/golden/seed-digest-oot-confined.txt        # --test rando-determinism, RSBS_DIAG_CVARS=gRandoSettings.ShuffleChestMinigame=1,gRandoSettings.ShuffleSilver=1 (#1530; generated at its gate)
tests/golden/seed-digest-world-pickups.txt       # --test rando-determinism, every world-pickup shuffle of both games on; REQUIRE_POSITIVE crossingsOnWorldPickupsInOoT,crossingsOnWorldPickupsInMM (#1600 step 7)
```

Every golden without `gCombo.Rando.Logic` in its profile is an **All Locations**
world: that is the shipped `[Both Games] Logic` since #1367 R5 (generator 4). The
other two rungs have one golden each, `seed-digest-beatable-only` (the default
before R5) and `seed-digest-no-logic` (no round: `bagRounds=0`). The file
`seed-digest-mm-nearly-no-logic.txt`, which no row read after #1367, is deleted
(see "The MM Logic variant").

`GoldenSeedDigestPlayerPath` has no file of its own: it compares the player's path
with `seed-digest-default.txt` (see "The player's path" below). Nor does
`GoldenSeedDigestPackagePath`, which compares a file created from a seed package
with it (see "The package path" below).

`seed-digest-entrances` exists because the shipped profile shuffles no entrance, so
in the other goldens `entranceCount` is 0 and `entranceDigest` is the empty hash: it
pins nothing. This profile shuffles every interior and the overworld on the same
seed and dispatch as `seed-digest-default` (132 overrides; the single bag places on
ladder attempt 1 in two batch attempts, 488 rounds, since the OoTMM-defaults re-pin
(one batch attempt of 268 rounds before it at generator 4, 266 at generator 3, 258
before #974 added the mask shop's masks), far from the 2500-round budget, so the
golden does not ride machine speed). A heavier profile with dungeon entrances shuffled too was
measured first and rejected: on this seed its single bag hit the 30 s per-attempt
budget of the time (1250 rounds, before the 2026-10-28 floor of 60 s), and a
golden must never pin a world a slower machine would not reach.

`seed-digest-armed-caps` exists because the shipped profile arms none of the four
MM give-capability families (souls, ocarina buttons, swim, clocks; #681), so under
the other goldens no capability-gated row ever enters the single bag. Its dispatch
arms all four through MM's own option CVars, generates the same seed with the same
OoT settings as `seed-digest-default` (so `settingsHash` and `placementHash` match
that file), and then composes the single bag (ADR 0010 increment 3) from OoT's
deferred general-pass pool and MM's pool under the frozen armed profile, without
running the fill: the armed MM fill hit its wall-clock budget on this seed when
this golden was added, and a golden riding a machine-speed timeout would have been
flaky (since #950 that budget counts fill rounds, so it no longer depends on the
machine, but the golden still stops before the fill). What it pins is the bag:
the published caps (`armedGiveCaps`), each game's pool size (`armedOoTPoolRows`,
`armedMMPoolRows`), the admitted rows (`armedBagRows`, `armedBagCapabilityRows`,
`armedBagDigest`) and each game's disposition counts (`armedOoT`, `armedMM`). A
changed arming row in the O8 table, a changed compose rule or a reordered pool all
move it. The dispatch refuses to write a digest whose world did not publish every
family or whose bag holds no capability row. Like the other goldens it is pinned
archive-free and, in a ROM-staged tree, checked ROM-mounted too. (Until increment 3
it pinned the retired reverse pass's armed draw, in per-slot lines then named
`foreignOoT<n>`.) It stops before the fill, so it carries none of the content
fields below.

Each is the digest text the corresponding dispatch writes, one `key=value` per
line. The comparison is line-by-line after stripping CR, never a byte compare:
the digest writers use stdio text mode, so the same world writes LF on Linux and
CRLF on Windows, and a byte compare would report every field as moved on one of
them. The committed bytes are LF regardless of where a re-pin ran, because
`.gitattributes` carries `* text=auto eol=lf`.

Two OoT profiles rather than one, because a single golden pins one settings
profile's fill and says nothing about whether a change is settings-sensitive.
`default` sets no `RSBS_DIAG_CVARS` at all, so it is the shipped settings profile;
`profile-v1` is the pinned profile the self-diff rows use, so that golden and that
self-diff describe the same world and can be read against each other. Since #702
the archive set no longer separates these worlds from a player's: the ROM-mounted
environment generates the same digest as the archive-free one, and a ROM-staged run
checks that (see "The archive set is part of the pin"). They are still generated
headlessly, with the empty exclude and trick sets the harness passes in when a profile
names none, which is a separate question from the archive set; #982 added a profile
that names both, and a row that runs the player's own path (both below). Both resolve combo direction `BOTH` at the
shipped defaults, so both cover **both crossing directions**: `crossingDigest` over
the single bag's crossings, then `crossingsInOoT` and the per-slot `crossingOoT<n>`
lines (`host:origin:id`, OoT checks hosting MM items) and `crossingsInMM` and the
per-slot `crossingMM<n>` lines (MM checks hosting OoT items) are in every one of
these digests. (Before ADR 0010 increment 3 retired the overlay passes these were
`foreignOoTHash`/`foreignOoT<n>` and `foreignCount`/`foreign<n>`; a digest older than
that reads with those names.)

Since #1600 step 7 every digest of a filled paired world (all of them but
`seed-digest-armed-caps`, which stops before the fill) also carries
`crossingsOnWorldPickupsInOoT` and `crossingsOnWorldPickupsInMM`, after
`crossingsInMM`: how many of each game's
crossings sit on a world pickup (a pot, grass, a crate, a tree, a hive, a wonder
spot, a freestanding item, a heart piece or boss heart, a fairy, a butterfly, a
cow, a skull token, and in Majora's Mask also a barrel, a snowball, an owl statue or
a frog; in Ocarina of Time also a rock, a boulder, a bush, an icicle, red ice, a
freestanding small key, a Gerudo Fortress key or an overworld fish). The engines
answer it (`OoT_ComboLogic_HostIsWorldPickup`, `Rando::Foreign::IsWorldPickupHost`),
and all three writers in `mm_rando_gen_test.cpp` print both lines. Heart pieces
and boss hearts are always shuffled, so the counts can be above 0 even in a
default world. A golden row may name these fields in its optional seventh field,
`REQUIRE_POSITIVE` (see "Adding a golden"): the row and both re-pin targets then
refuse, before they compare or write, a digest in which either is absent or 0.
`seed-digest-world-pickups` names both, so it can never be re-pinned from a world
in which world pickups stopped hosting the other game's items.

### What a player reads, pays and starts with (#949)

A placement hash says where every item is and nothing else. A hint drawn in a
different order, a price drawn from a different stream position, a starting item
granted on one platform only or a different entrance table all leave every
placement where it was, so until #949 they could differ between two binaries, or
between Windows and Linux, with every row green. Every digest of a **complete**
paired world (`seed-digest-default`, `seed-digest-profile-v1`,
`paired-attempt-digest`, `seed-digest-entrances`, and the self-diff rows that run the
same writers) now also
carries:

| Field | What it folds |
|---|---|
| `ootHintCount`, `ootHintDigest` | every enabled OoT hint in `RandomizerHint` order: key, type, hinted checks, hinted areas and every message in English (`MF_CLEAN`); the gossip stones, the static hints, the altars, Ganondorf and the foolish hints alike |
| `mmHintCount`, `mmHintDigest` | every check an MM gossip stone may hint, in candidate order, with the free stone's text for it (a stone picks among these when it is read, so this is what the frozen world decides about MM's hints) |
| `mmFoolishAreas` | MM's foolish areas, ascending (`none` when there are none); the free stone's foolish variant names one of them |
| `mmFreeStoneCount`, `mmFreeStoneDigest` | what every free gossip stone placed in MM says (#1047): for each of the 58 En_Gs placements in MM's scene actor lists (a ROM-free table in `EnGs.cpp`), its seed, the check it picks and its text, through the functions the stone's hooks call. `mmHintDigest` pins what a stone *may* say; this pins what each stone *does* say |
| `ootPriceCount`, `ootPriceDigest` | every OoT check whose `GetPrice()` is non-zero, in `RandomizerCheck` order |
| `mmPriceCount`, `mmPriceDigest` | every MM check with a price (`RANDO_SAVE_CHECKS[].price`: shops, Tingle, merchants), in check order |
| `ootStartingItems` | `<count>/<digest>` of OoT's starting inventory, in the order generation granted it |
| `mmStartingItems` | `<count>/<digest>` of the frozen start MM's save holds (`randoStartingItems`; the paired start since #879) |
| `mmStartInventory` | MM's inventory, health, rupees and magic after creation, field by field: what `GrantStartingItems` granted |
| `entranceCount`, `entranceDigest` | every entrance override OoT's shuffle wrote, in table order (`entranceCount` is the non-empty rows) |

The two hint digests fold English text, so a wording change to a hint moves them as
surely as a moved draw does; that is intended, and the re-pin commit says which.
MM's four fixed-NPC hints (boss remains, Oath to Order, the hookshot Zora, the
Spider Houses) are composed when their text opens and are off by default; they are
not folded. The entrance fields mean something only under a profile with entrance
shuffle on: under the shipped profile the table is empty (`entranceCount=0`).

Some of these fields are the same in every golden, so they pin the writer and the
fixed values, not a draw. Under the shipped profiles OoT's prices do not depend on the
seed: `ootPriceCount=114` and `ootPriceDigest=B45358F7` appear in every paired
golden but one, and those are different worlds. The exception is
`seed-digest-shopsanity` (#982), the one profile with OoT's stream-drawn price path
(`3drando/shops.cpp`) on: `ootPriceCount=113`, `ootPriceDigest=233AA6DB`. Since #1427
MM's prices do not depend on the seed either: MM Shop Prices and MM Tingle Prices ship
at Vanilla, so every golden pins `mmPriceCount=37` (22 shop slots, Tingle's 12 maps
and the three merchants, each at its vanilla price) and `mmPriceDigest=A07C1459`.
Before #1427 every MM check that reached the price roll drew a 0-199 price from MM's
stream (`mmPriceCount=306` in most goldens), so the digest followed the MM seed:
`9E241182` in the goldens that share one MM seed, `46E226E3` in
`paired-attempt-digest`. `ootStartingItems` (`1/959CFCFB` since #1428: Ganon's Boss
Key, which the shipped Start With grants), `mmStartingItems` and `mmStartInventory`
are constant too, as expected for a fixed paired start. (These values are as of the
OoTMM-defaults re-pin below.)

### What the placement hashes fold (clean save break, part 2)

`placementHash`, `ootFinalPlacementHash` and `mmPlacementHash` fold
`<check>:<item>;` for every **placed** row, in ascending check order, through the
project's FNV-1a:

* OoT (`OoT_FoldPlacedRows`, `3drando/menu.cpp`): every `RandomizerCheck` below
  `RC_MAX` whose placed item is not `RG_NONE`. A location the world holds is never
  `RG_NONE` (pooled locations are filled, vanilla-kept ones hold their vanilla item,
  crossing hosts the foreign junk cover); `RG_NONE` is a location
  `GenerateLocationPool` left out. `placedCount` and `ootFinalPlacedCount` are the
  number of rows folded.
* MM (`FoldShuffledMMRows`, `mm_rando_gen_test.cpp`): every check whose
  `RANDO_SAVE_CHECKS[].shuffled` is set. That covers the fill, the single bag, the
  excluded-check junk, the vanilla-kept dungeon items and every crossing host; an
  unshuffled row plays vanilla and holds the static table's vanilla item.

Until the clean save break they folded every check id, placed or not, so a backport
that only added checks behind an option that is off moved every pinned world (the
53 MM tree checks of #1125 moved `mmPlacementHash` in eight goldens). Now such a
backport moves none of the three. A row entering or leaving the placed set still
moves its hash. `PlacementHashPlacedRows` (redship tier, ROM-free) runs both real
folds over synthetic tables and checks this.

### The profiles #982 added

The first five goldens vary the OoT settings, the ladder rung and MM's armed
capabilities. Four more profiles, on the same seed and dispatch as
`seed-digest-default`, each pin an input that none of the first five varies.

| Golden | Profile | What only it pins |
|---|---|---|
| `seed-digest-excludes-tricks` | OoT excludes 24, 44, 144, 194, 301 and tricks `NoSoA`, `FTR`, 16, 21, `GYPoHRng` (name tags and legacy numbers mixed; the same five tricks as 1, 2, 16, 21, 24); MM excluded checks 26, 77, 211; MM tricks `MMRT_LENS`, `MMRT_SCT_NOTHING`, `MMRT_BANK_ONE_WALLET` | a fill with per-check exclusions and extra tricks in both games; `ootExcludedLocations` and `ootEnabledTricks` say the sets took |
| `seed-digest-shopsanity` | Shop Shuffle "Specific Count", four items, prices "Balanced" | OoT's drawn prices (`ootPriceDigest`) and shop items in the pool |
| `seed-digest-mm-nearly-no-logic` | MM logic Nearly No Logic, the explicit choice the paired profile honoured (`Foreign.cpp`) | RETIRED by #1367 (the file deleted by #1367 R5): a paired world's MM Logic derives from [Both Games] Logic, so this profile is the default world (see "The MM Logic variant") |
| `seed-digest-direction-forward` | combo direction FORWARD (OoT items into MM checks only) | a one-way bag: `crossingsInOoT=0`, `bagHomeOnly` non-zero |
| `seed-digest-beatable-only` (#1367 R5) | `[Both Games] Logic` Beatable Only | the rung without the All Locations pre-flight and every-location exit term (`comboSettings=.../r2`) |
| `seed-digest-no-logic` (#1367 R5) | `[Both Games] Logic` No Logic | the base rung: no round (`bagRounds=0`), every row drawn from every empty host, OoT generated No Logic with All Locations Reachable off (`comboSettings=.../r1`) |
| `seed-digest-new-options` (#1363's gate) | MM Shuffle Wonder Items, Shuffle Hive Drops, Shuffle Grass Drops and Shuffle Butterflies, OoT Shuffle Butterfly Fairies, all on | a world holding the checks the clean save break's backports added (#1406, #1410, #1407). OoT Shuffle Silver Rupees is not in it: #1530 gave it and Shuffle Chest Minigame a profile of their own (next row), so this file did not move |
| `seed-digest-oot-confined` (#1530's gate) | OoT Shuffle Chest Minigame and Shuffle Silver Rupees, both On | a world whose chest-game keys and silver rupees are bag rows confined to Ocarina of Time's hosts (OoT's local group), with the room's 11 checks and the 80 vanilla silver rupee checks as locations |
| `seed-digest-world-pickups` (#1600 step 7) | OoT pots, grass, crates and boulders All, trees, bushes, rocks, hives, icicles, red ice, the five fairy shuffles (fountain, stone, bean, fairy spots and butterfly) and cows on, wonder items, freestanding items and tokens All, Gerudo Fortress keys Anywhere, Fishsanity Overworld; MM's pot, grass, crate, barrel, snowball, tree and hive drops, butterflies, wonder items, freestanding items, cows, Gold Skulltulas, owl statues and frogs on, freestanding fairies Anywhere | a world whose world pickups host the other game's items in both games, refused unless `crossingsOnWorldPickupsInOoT` and `crossingsOnWorldPickupsInMM` are both positive (`REQUIRE_POSITIVE`). Shuffle Butterfly Fairies is on: `RSBS_OOT_BUTTERFLY_FAIRIES_PAIRED_PIN` is 0, so a paired world generates it as set |

**How a profile names its sets.** The harness (`Rando_HeadlessSeedTest`,
`ReadGoldenProfileSets` in `3drando/menu.cpp`) reads three variables:

- `RSBS_GOLDEN_EXCLUDES` holds comma-separated `RandomizerCheck` ids, and
  `RSBS_GOLDEN_TRICKS` comma-separated trick name tags or frozen legacy trick
  numbers (#1749: a number means the trick at that index in
  `StaticData::trickToEnum`, frozen, so a trick inserted later does not shift it).
  Those are the forms the menu stores in
  `gRandoSettings.ExcludedLocations` and `gRandoSettings.EnabledTricks`. The
  harness writes them into those CVars and parses them back with
  `Rando_ReadMenuExcludesAndTricks`. That function is the Generate button's own
  parse, moved out of `GenerateRandomizerImgui` unchanged, visibility filter
  included.
- `RSBS_GOLDEN_MM_EXCLUDES` is written into `gRando.ExcludedChecks` as given. MM's
  pool generation parses it and MM's profile digest folds it, so write it sorted,
  as MM's menu does.

MM's tricks need no variable of their own: they are their `gRando.Tricks.MMRT_*`
CVars, set through `RSBS_DIAG_CVARS` like any other option.

**A profile never shrinks silently.** Four checks refuse to write a digest:

- The parse must keep every requested key. The visibility filter drops an exclude
  on a location the profile does not show, such as a shop item with Shop Shuffle
  off, and the harness then refuses.
- The generation's context must hold every requested exclude and trick (the head
  writer, `[rando-determinism] FAIL`).
- MM's world must hold every requested MM key (`GoldenMMProfileTook` in
  `mm_rando_gen_test.cpp`, `[MM-FOREIGN-DIGEST] FAIL(7)`). Each id in
  `RSBS_GOLDEN_MM_EXCLUDES` must be a check MM's pool generation skipped and filled
  with junk, and each `gRando.Tricks.*` CVar that `RSBS_DIAG_CVARS` turns on must
  name an MM trick that froze on in the save. A misspelled CVar names no trick, and
  a trick later flagged reserved resolves off (`ResolveTrickFromCVar`); either one
  refuses rather than letting a re-pin record the smaller set. Since #1600 step 7
  each `gRando.Options.RO_*` CVar in `RSBS_DIAG_CVARS` must also name an MM option
  that froze at the value asked (`RANDO_SAVE_OPTIONS`; zero values too), so a
  misspelled key and a PARTIAL row the paired profile resets to its default
  (`Foreign.cpp`) both refuse, and the log says which. Two keys a paired world
  derives from elsewhere must exist but are not compared (`kDerivedMMOptions`):
  `RO_SHUFFLE_SONGS`, which follows OoT's Shuffle Songs (#1542; the dead key of
  `seed-digest-mm-confined`), and `RO_LOGIC`, which follows `[Both Games] Logic`
  (#1367; the key `GoldenSeedDigestMMNearlyNoLogic` sets to show it moves nothing).
- Since #1600 step 7 each `gRandoSettings.*` CVar in `RSBS_DIAG_CVARS` must name an
  OoT setting, and the generation's context must hold the value asked
  (`GoldenOoTSettingsTook` in `3drando/menu.cpp`, rc 7 of
  `Rando_HeadlessSeedDeterminismDigest`, before the head writer runs). Generate's
  paired completion calls the head writer directly and is not checked, so a
  package's digest never depends on `RSBS_DIAG_CVARS`. Only
  Shuffle Butterfly Fairies is exempt, and only while
  `RSBS_OOT_BUTTERFLY_FAIRIES_PAIRED_PIN` pins it off. `gCombo.*` keys are not
  checked here.

The ids are enum positions. An upstream import that inserts an enumerator moves
this golden. Before re-pinning, read the `[golden-profile]` log lines, which name
every OoT key and every MM key, and correct the ids in the table instead if they
no longer name the same checks.

Every profile in the table is created on ladder attempt 1 against the 2500-round
per-attempt budget. Since the OoTMM-defaults re-pin (generator 4) the
excludes-and-tricks, Shop Shuffle and forward-direction profiles each fill in one
batch attempt of 272 rounds; `seed-digest-beatable-only` takes one batch attempt of
271 rounds, and `seed-digest-no-logic` runs no round at all. `GoldenSeedsRoundBudget`
checks the Shop Shuffle, forward-direction and Beatable Only profiles again, the ones
that `RSBS_DIAG_CVARS` alone describes and that run a round. Round counts do not tell
the profiles apart: `seed-digest-default` also takes one batch attempt of 272
rounds, and so do most of the other All Locations goldens. So that row ties
each entry to its golden by `bagSeed` as well, which folds the frozen identity
(both games' settings hashes and the combo settings) and so differs per profile:
an entry whose settings were dropped would generate the default world and fail
on its bag seed. The excludes-and-tricks profile also needs the harness's sets,
so its own golden row is where its creation inside the budget is checked.

### The all-masks profile (#978)

`seed-digest-all-masks` is `seed-digest-default`'s seed and dispatch with **every
mask option on**. Today that means fifteen keys:

* the five shared masks of P2 (#978): `gCombo.Rando.SharedMaskGoron`,
  `SharedMaskZora`, `SharedMaskBunny`, `SharedMaskKeaton` and `SharedMaskTruth`,
  OoTMM's five `sharedMask*` options;
* P4's first piece (#979): `gCombo.Rando.BlastMaskOoT` (OoTMM's `blastMaskOot`,
  which adds the Blast Mask to OoT's pool) and `gCombo.Rando.SharedMaskBlast`
  (`sharedMaskBlast`, which pairs it with Majora's Mask's copy);
* P4's second piece (#979): `gCombo.Rando.StoneMaskOoT` (OoTMM's `stoneMaskOot`,
  which adds the Stone Mask to OoT's pool) and `gCombo.Rando.SharedMaskStone`
  (`sharedMaskStone`, which pairs it with Majora's Mask's copy);
* P5 (#980): `gCombo.Rando.GerudoMaskMM`, `SkullMaskMM` and `SpookyMaskMM`
  (OoTMM's `gerudoMaskMm`, `skullMaskMm` and `spookyMaskMm`, which add Ocarina of
  Time's Gerudo, Skull and Spooky Masks to Majora's Mask's pool as
  `RI_MASK_GERUDO`, `RI_MASK_SKULL` and `RI_MASK_SPOOKY`) and
  `gCombo.Rando.SharedMaskGerudo`, `SharedMaskSkull` and `SharedMaskSpooky`
  (`sharedMaskGerudo`, `sharedMaskSkull`, `sharedMaskSpooky`, which pair each
  with OoT's own copy). The profile freezes `crossItemFlags` `0001DF7F`, which
  `GoldenSeedsRoundBudget`'s all-masks entry requires.

In this world the composer pairs each mask's two copies into one bag row (ABI 7).
The Blast Mask Cooldown (`gCombo.Rando.BlastMaskCooldown`, OoTMM's
`blastMaskCooldown`) is a value, not an on/off option, so the profile leaves it
at Default.

Against `seed-digest-default`, the five shared masks leave the seed, `settingsHash`,
`placementHash` and the rest of OoT's world at Generate where they were, because
the rules are combo settings and OoT's settings string does not fold them. What
moved when #978 pinned the five shared masks:

* `comboSettingsHash` (`FADB7B21` to `2769D409` at generator 4), which folds the
  five rule bits;
* `bagRows` (266 to 261) and `bagTrimmedMM` (29 to 34): five shared pairs, each
  keeping its OoT row and trimming its MM row to filler;
* the bag's seed and rounds, and every placement, crossing, hint and foolish area
  after them.

When it was pinned (generator version 3) it created on ladder attempt 1 in 262
rounds. Re-pinned at generator version 4 (All Locations by default, #1367 R5), it
creates on ladder attempt 1 in one batch attempt of 263 rounds.

#979 re-pins it with the two Blast Mask keys, also at generator version 4 (#1392
bumped the version to 4 in the same release window; this re-pin does not bump
it again). The Blast Mask (OoT) rule adds the Blast Mask to OoT's pool and the
shared rule pairs it with MM's Blast Mask, keeping the OoT row and trimming the MM
one. Against the five-mask pin, measured:

* `comboSettingsHash` (`2769D409` to `3DFE31F1`), which folds the two more rule
  bits; `comboSettings` does not carry the item rules and stays;
* `placementHash` (`568A4F87` to `B6E7890B`): unlike the shared masks, this rule
  changes OoT's own pool at Generate (the creation freezes before Fill), so OoT's
  world at Generate moves. The Blast Mask takes a junk item's place, so
  `placedCount` stays 277, and `settingsHash` stays;
* `bagTrimmedMM` (34 to 35): the sixth shared pair. `bagRows` stays 261 (OoT's
  Blast Mask row in, MM's trimmed out);
* the bag's seed and every placement, crossing, hint and foolish area after it
  (`crossingsInOoT` 54 to 40, `crossingsInMM` 31 to 20).

It still creates on ladder attempt 1 in one batch attempt of 263 rounds. The
re-pin commit names every field and value that moved. Rule 6 does not bump
`RSBS_GENERATOR_VERSION` for it: the world moved because this profile's inputs
changed, and the two new bits are folded into `comboSettingsHash` already, so no
two builds make different worlds behind one fingerprint. No world the profile
did not change moves: both rules ship off, so every other golden stays
byte-identical.

The OoTMM-defaults re-pin (see "The generator version") moved this golden with
every other one, because its profile inherits the shipped OoT and MM settings: it
now creates on ladder attempt 1 in one batch attempt of 267 rounds, with
`bagRows` 265 (the four new OoT rows) and `crossItemFlags` still `0000083F`.

#979's second piece appends the two Stone Mask keys. Like the Blast Mask (OoT)
rule, the Stone Mask (OoT) rule changes OoT's own pool at Generate (one
`RG_STONE_MASK`, pooled after the Blast Mask's), so `placementHash` moves with
`comboSettingsHash`, and the Shared Stone Mask is the seventh shared pair (OoT's
Stone Mask row in, MM's trimmed, one more `bagTrimmedMM`), so the bag's seed and
everything after it move too. Both rules ship off, so no other golden moves
because of them. This file was re-pinned once with the rest of that release
window's golden-moving changes (the D wave 2 re-pin under "The generator
version"), which also moved every other golden. Measured there: `bagTrimmedMM`
35 to 36 (the default world trims 29, so seven shared pairs), `bagRows` stays
265, `placedCount` stays 272 (the Stone Mask takes a junk item's place), and
`crossItemFlags` is `0000187F`. It still creates on ladder attempt 1 in one batch
attempt of 267 rounds.

#980 (P5) appends its six keys. The three MM rules add Ocarina of Time's Gerudo,
Skull and Spooky Masks to Majora's Mask's pool, and MM's logic credits them; the
three shared rules make them the eighth, ninth and tenth shared pairs (OoT's row
kept, MM's trimmed to filler). Only this golden moves: every other one leaves the
rules off, and the re-pin regenerated each of them unchanged. The re-pin was cut
on PR #1450's head after main's #1432 (trap parity) and #1449 (the second rules
word) had merged into it. Measured against the Stone Mask pin:

* INPUT: `comboSettingsHash` (`F7C49D31` to `0A12790D`), which folds the six rule
  bits. `seed`, `settingsHash`, `comboSettings` and `mmFinalSeed` (`03D4D40F`)
  stay.
* OoT's general pass does not move: `placementHash` (`F14595AC`), `placedCount`
  (272) and `ootStartingItems` stay, because the three masks join MM's pool, not
  OoT's.
* The bag: `bagTrimmedMM` 36 to 39 (ten shared pairs), while `bagRows` and
  `bagRequiredPlaced` stay 265 and `bagTrimmedOoT` stays 22. `bagLeftoverOoT` goes
  from 86 to 90 and `bagLeftoverMM` from 110 to 106.
* After that: `mmPlacementHash` (`ABFF43E8` to `3A33A2BA`), `bagSeed` (`7F894868`
  to `AA0C820D`), `coordinatorDigest` (`BB129AFD` to `252B1544`),
  `ootFinalPlacementHash` (`886AB207` to `FE858EE0`), `crossingDigest` (`FF41CD99`
  to `033E1662`) and every per-slot line (`crossingsInOoT` 42 to 43,
  `crossingsInMM` 24 to 30), `ootHintDigest` (`ootHintCount` stays 45),
  `mmHintCount` (208 to 213), `mmHintDigest`, `mmFoolishAreas` (`23,24,41,46` to
  `10,24,36,41,45`) and `mmFreeStoneDigest` (`mmFreeStoneCount` stays 58).
  `ootFinalPlacedCount` (490), both games' price lines, `mmStartingItems` and
  `mmStartInventory` stay.
* Rounds: it still creates on ladder attempt 1 in one batch attempt of 267
  rounds, so its `kGoldens` entry keeps `expectedAttempts` 1. `crossItemFlags` is
  `0001DF7F`.

Rule 6 does not bump `RSBS_GENERATOR_VERSION` for it, for #979's reasons: the
world moved because this profile's inputs changed, the six bits are folded into
`comboSettingsHash`, and no release had carried generator 4 then (the latest was
`v0.4.4-alpha`, generator 3).

**A profile key that does not take is refused.** `GoldenSeedsRoundBudget` lists
this golden with its fifteen keys and requires the frozen `crossItemFlags` to be
exactly the fifteen mask bits, `0001DF7F` (the five shared masks `0000001F`,
`RSBS_XITEM_BLAST_MASK_OOT` `00000020`, `RSBS_XITEM_STONE_MASK_OOT` `00000040`,
`RSBS_XITEM_GERUDO_MASK_MM` `00000100`, `RSBS_XITEM_SKULL_MASK_MM` `00000200`,
`RSBS_XITEM_SPOOKY_MASK_MM` `00000400`, `RSBS_XITEM_SHARED_BLAST` `00000800`,
`RSBS_XITEM_SHARED_STONE` `00001000`, `RSBS_XITEM_SHARED_GERUDO` `00004000`,
`RSBS_XITEM_SHARED_SKULL` `00008000` and `RSBS_XITEM_SHARED_SPOOKY`
`00010000`). It requires `0` for every other golden. A misspelled key resolves
off, and without this check the golden would record the default world's rules
under this profile's name. The check fails as `FAIL(12)`. Each shared variant
needs its extension: with `BlastMaskOoT` (or `StoneMaskOoT`, or one of P5's
three MM rules) dropped from the row, the resolver drops its shared rule too and
the frozen rules lose two bits, which this check refuses.

**P4 and P5 extend this golden; they do not add one.** P4 (#979: the Blast, Stone
and Kamaro masks in Ocarina of Time; the Blast and Stone Masks are done) and P5
(#980: the Gerudo, Skull and Spooky masks in Majora's Mask; done) each do four
things:

1. append their option keys to this row's `RSBS_DIAG_CVARS` in
   `REDSHIP_GOLDEN_DIGESTS`;
2. add the same keys and their bits to this golden's `GoldenSeedsRoundBudget`
   entry, widening `kGoldenCVarCap` (`mm_rando_gen_test.cpp`) when the keys no
   longer fit;
3. re-pin the file in the same PR, with rule 6 under "Re-pinning" deciding
   whether `RSBS_GENERATOR_VERSION` moves too;
4. say in the re-pin commit which fields the new masks moved.

### The player's path (#982)

Every golden is written by the headless harness:

- the row sets `RSBS_DISABLE_OTR_INIT=1`;
- `GenerateRandomizer(excludes, tricks, seed)` runs synchronously on the test
  thread;
- MM's `OnSaveInit` is driven directly, then `OoT_Creation_FinishPairedHalf(0)`
  runs OoT's side.

A player takes another path:

1. the full OTR bring-up;
2. the Generate button's `GenerateRandomizer(seed)` on its worker thread
   (`GenerateRandomizerImgui`), which takes the settings snapshot and parses the
   menu's exclude and trick CVars itself;
3. at file creation, `OoT_RunPairedCreationEvent`. That runs MM's half through
   `MM_Rando_AuthorHalfAtCreation`, stores the crossings, runs OoT's remainder,
   writes and joins the spoiler, and arms the MM shadow.

`GoldenSeedDigestPlayerPath` runs `--test rando-player-path-digest`:

- It generates `seed-digest-default`'s seed that way, with no
  `RSBS_DISABLE_OTR_INIT`. The dispatch refuses the variable, and it needs
  `soh.o2r`, which the archive-free sandbox carries.
- It writes the same fields with the same two writers:
  `Rando_HeadlessWriteDeterminismHead` after the worker joins, and
  `WritePairedHalfDigest` with the armed MM half brought into view.
- It requires `seed-digest-default.txt`, in both environments when ROM archives
  are staged.

One field has a different source. The creation's commit drops the coordinator's
tables before the event returns, so this row reads `coordinatorDigest` from the
fill's own digest of those tables (`fill.placementDigest`). The headless writer
reads the tables after OoT's remainder, and on the pinned seed the two agree.

When it was added, every field of the golden matched in both environments. The two paths
generate the same world.

The row sits outside `REDSHIP_GOLDEN_DIGESTS`, for the host-scale row's reason: a
re-pin must never record the default golden from this path. **If this row goes red
while `GoldenSeedDigestDefault` stays green, the two paths diverged. That is a bug
to find, not a re-pin.**

## Reading a failure

A mismatch is reported field by field, split into two kinds, because they demand
different reviews:

* **OUTPUT fields moved** — the world changed under the same question. Examples:
  `placementHash`, `placedCount`, `crossingDigest`, `crossingOoT<n>`,
  `crossingMM<n>`, `mmPlacementHash`, `ootFinalPlacementHash`,
  `ootHintDigest`, `mmPriceDigest`, `mmFinalSeed`, `winningAttempt`. Something in
  the PR changed what the fill, the hints, the prices or the start decided.
* **INPUT fields moved** — the fill was asked a different question:
  `seed`, `settingsHash`, `comboSettingsHash`, `comboSettings`,
  `ladderMasterSeed`, `sourceIsRando`. Somebody changed the pinned seed, the
  pinned settings profile, a settings default, or the canonical form a
  fingerprint hashes. An input move with outputs following it is expected; an
  input move *alone* means a fingerprint stopped describing the same record.

Any field name the checker does not recognise as an input is treated as an
output, so a field added to a digest later defaults to the strict reading.

A **missing** golden file is a failure, not a free pass. A row that silently pins
nothing is exactly the defect #688 was filed about.

## Re-pinning

One command, and it is the only supported way:

```
cmake --build build-cmake --target regen-golden-digests      # Linux: wrap in xvfb-run
```

It regenerates every golden from the binary in that build directory, under exactly
the dispatch, the environment **and** the archive-sensitivity its CTest row checks it
with — all three come from the single `REDSHIP_GOLDEN_DIGESTS` table in
`CMake/SingleExecutable.cmake`, so a golden cannot be re-pinned under a different
profile, or in a different archive environment, than the row checks it under.

It needs a GL-capable display and the **port archives only** (`soh.o2r`,
`2ship.o2r`, `redship-oot.o2r`, `redship-mm.o2r`). Move `oot.o2r` and `mm.o2r` out of the build directory
first — and if you forget, the target **stops with an error naming both files** rather
than silently pinning a world CI cannot reproduce. Reason and override in "The archive
set is part of the pin" below.

Re-pinning does **not** use the archive-free sandbox the checking rows use in a
ROM-staged tree (same section). That is a decision, not an oversight: a sandbox that
is subtly wrong turns a *checking* row red and somebody reads the field diff, but
would make a *re-pin* silently record a world nobody asked for — which is the whole
reason the refusal exists.

The target is deliberately not part of `all` and is not a CTest row. Re-pinning is
an act of authorship; a target that regenerated goldens as a side effect of a
build would turn the oracle back into a no-op.

**The diff of the golden files is the review artifact.** The rules:

1. A re-pin lands in **its own commit**, containing the golden files and nothing
   that is not needed to explain them.
2. The commit message names **which fields moved** and **why the new world is the
   intended one**. "Re-pin goldens" is not a re-pin message; neither is "tests
   were failing".
3. If the change was *not* supposed to move a world, do not re-pin. The red row
   is the bug report.
4. Re-pinning is a save-invalidating act in spirit: a player generating the same
   seed before and after gets different worlds. Say so in the PR body, as the
   pre-release save policy in `.claude/worker-prompts.md` requires.
5. Re-pin on **either** platform. Both CI legs check the same committed bytes (see
   "Which gate runs these rows"), so a re-pin on Linux and a re-pin on Windows are
   equally verifiable and a divergence between the two toolchains turns one leg red
   rather than passing unnoticed.
6. **Bump `RSBS_GENERATOR_VERSION`** (`src/common/foreign_items.h`) **once per
   release window**: in the first PR after a release that makes the same seed and
   settings produce a different world than the last *released* generator does,
   whether or not a golden pins that world. Do it in the same PR, so a re-pin
   commit in it records both the moved world and the moved `comboSettingsHash`.
   * **A later world-moving change in the same window does not bump again.** It
     rides the unreleased version, because only unreleased dev builds can show a
     matching fingerprint for a different world. Its history entry under "The
     generator version" names the version it rides and lists its residuals: the
     worlds or text that change behind an unchanged fingerprint against the earlier
     builds of that window.
   * **A world-moving change that no golden pins still bumps**, when it is the
     window's first. The version's purpose is that a released generator and a
     later build never show one fingerprint for two worlds, and a golden only
     samples the worlds.
   * A re-pin that moved only an input field or a digest writer does not bump it.

   Precedents: #1392 bumped to 4 after `v0.4.4-alpha` shipped generator 3; #979,
   #1436 and #1446 re-pinned worlds in the same window and rode generator 4. PR
   #1517 bumped to 5 after `v0.5.0-alpha` shipped generator 4, with no golden
   moved, for PRs #1507 and #1504, which moved worlds no golden pins. The
   world-moving re-pins that landed after it in that window (the #1398 logic
   backports among them) rode generator 5 and listed their residuals. PR #1664
   bumped to 6 after `v0.5.1-alpha` shipped generator 5, for the Death Mountain
   Crater, Voidout Collection and Fire Trial logic ports of #1647, which move
   default worlds. The world-moving changes after it in that window, the Moon
   Crash Behavior default (#1671, PR #1673), the stick and nut bag gating of
   Majora's Mask (#1652), the first overhaul batch of #1647 (PR #1724) and the
   second with the text fixes of #1746 (PRs #1756, #1760 and #1764), ride
   generator 6 and must list their residuals. PR #1795 bumped to 7 after
   `v0.5.2-alpha` shipped generator 6, for the logic corrections of #1793,
   which move worlds that no golden pins. PR #1799 bumped to 8 after
   `v0.5.3-alpha` shipped generator 7, for the carpet merchant's Jabber Nut
   term of #1798, which moves worlds only with Shuffle Speak on. The bomb
   sharing rows of #1702 (PR #1890) move every new default paired world and
   ride generator 8, which has not shipped; so do the world pickups of #1600
   step 7, which move every paired world. See
   "The generator version" below.

## The generator version (#1003)

The seed, the OoT settings hash and the MM profile digest name the question a
world answers, never the generator that answered it. So until #1003 two builds
whose generator differed made two different worlds behind one `comboSettingsHash`,
and the fingerprint #960 prints beside the seed icons at file select did not move
(#840, #874 and #895 each moved worlds that way).

`RSBS_GENERATOR_VERSION` (`src/common/foreign_items.h`) is a hand-bumped constant
folded into `comboSettingsHash` as a fourth term (ADR 0011, amendment of
2026-10-18). **Bump it once per release window, at the first change that moves a
world relative to the last released generator, pinned or not** (rule 6 under
"Re-pinning"). After a bump, a file created by the new build shows a
different fingerprint at file select than the same seed created by the old one.

What a bump moves, and what it must not:

* **`comboSettingsHash`** moves in the ten goldens that carry it
  (`seed-digest-default`, `seed-digest-profile-v1`, `seed-digest-entrances`,
  `seed-digest-armed-caps`, three of the four #982 added:
  `seed-digest-excludes-tricks`, `seed-digest-shopsanity`,
  `seed-digest-direction-forward` (the fourth, `seed-digest-mm-nearly-no-logic`,
  was retired by #1367), #978's `seed-digest-all-masks`, and #1367 R5's
  `seed-digest-beatable-only` and `seed-digest-no-logic`).
  `paired-attempt-digest` does not carry it. It
  is an INPUT field, so the checker reports it under
  "INPUT fields moved". A bump with nothing else moving is that line alone.
* **No placement moves.** The version is a label, not an entropy input. The
  single bag folds the fingerprint with the label taken off
  (`Combo_ComboSettingsWorldHash`, the version-0 value), so `crossingDigest`,
  `ootFinalPlacementHash`, `mmPlacementHash` and every per-slot line stay where the
  code put them. If a bump alone moves an output field, the label has leaked into
  generation.
* **Older files still load.** Version 0 is the formula as it was before #1003. The
  load and arrival check accepts a stored fingerprint that any version from 0 to
  this build's reproduces, so a file an older build created is refused only where
  it already was. A file from a *newer* generator reads as a fingerprint mismatch.

`ComboGeneratorVersion` (redship tier, ROM-free) locks the fold. It was red with
the term removed. It also locks the legacy and newer-version load legs, the
version-free bag seeds and the file-select text.

History: version 1 (#1003) is the first stamped generator, the worlds as of #974.
Re-pinning version 1 moved `comboSettingsHash` in the eight goldens that then
carried it (those above other than #978's later `seed-digest-all-masks`, plus
`seed-digest-mm-nearly-no-logic`) and nothing else. The four profiles #982 added were pinned at version 0 and re-pinned
after #982 merged, in the same PR as the bump.

Version 2 (2026-10-27): the per-side crossing bound lifted (the shared-item outbox's
Tier-5 overflow; a side no longer fills at 64 crossings). `seed-digest-shopsanity`
was the one pinned world that reached 64 crossings on a side: its `mmPlacementHash`,
`coordinatorDigest`, `mmHintDigest` and `mmFreeStoneDigest` moved, its crossings did
not. Every other golden moved `comboSettingsHash` only.

Version 3 (2026-10-31, #1323): upstream OoT/MM pool, logic and `Ship_Random`
backports; every world moved. `seed-digest-all-masks` (#978) was first pinned at
version 3.

Version 4 (2026-11-02, #1367 R5, PR #1392): `[Both Games] Logic` defaults to All Locations
(record byte 9: `r2` -> `r3`, which moves `comboSettings`, `comboSettingsHash` and,
in `seed-digest-armed-caps`, `armedTrimSeed`), and THE SHARED-QUANTITY CREDIT
(`combo_logic.h`) credits each copy of a shared tier family to both games' logic,
which moves every proving rung's candidate sets (`armedBagDigest` folds the new
bag flag). Every golden's bag, crossing, placement and hint lines moved; OoT's own
generation (`settingsHash`, `placementHash`, `placedCount`) did not.
`seed-digest-beatable-only` and `seed-digest-no-logic` were pinned at version 4.
#979 re-pinned `seed-digest-all-masks` at version 4, in the same release window,
with the Blast Mask keys added to its profile (an input change, not a bump; see
"The all-masks profile"). #980 re-pinned it again at version 4 with P5's six
keys added, for the same reason.

The OoTMM defaults (2026-11-03, PR #1436; #1428, #1425, #1427), still version 4.
Three default changes re-pinned together, because each one moves every golden:

* #1428: Rainbow Bridge defaults to Medallions (all six) and Ganon's Boss Key to
  Start With;
* #1425: Shuffle Ocarinas, Shuffle Master Sword and Shuffle Gerudo Membership Card
  default on;
* #1427: MM's price pass. MM Shop Prices and MM Tingle Prices default to Vanilla,
  an unsold slot charges its vanilla price, and the 0-199 junk price every MM
  check drew is gone.

Measured against the version-4 pins:

* INPUT: `settingsHash` in every golden that carries it (`seed-digest-default`
  `AA535593` to `60E949E7`), because OoT's settings string folds the five OoT
  options. `comboSettingsHash` moves with it (`FADB7B21` to `DB569499`). `seed`,
  `comboSettings` and `ladderMasterSeed` stay. `mmFinalSeed` stays in every golden
  (`74C32F12`; `4CF9E67F` in `seed-digest-no-logic`, `E74E56F7` in
  `paired-attempt-digest`), which shows that MM's seed derivation folds neither
  price mode at Vanilla, as #1427 intends.
* OoT's general pass: `placementHash` moves, and `placedCount` drops by five in
  every golden (277 to 272; `seed-digest-excludes-tricks` 282 to 277,
  `seed-digest-shopsanity` 245 to 240). Four pre-placements become pool rows (two
  ocarinas, the Master Sword and the Gerudo Membership Card), and the Tower Boss Key
  Chest's fixed key is gone. `ootStartingItems` moves from `0/811C9DC5` to
  `1/959CFCFB` (Ganon's Boss Key).
* The bag: `bagRows` and `bagRequiredPlaced` grow by four (266 to 270; 261 to 265 in
  `seed-digest-all-masks`), the four new OoT rows. `bagTrimmedOoT` and
  `bagTrimmedMM` stay. In `seed-digest-armed-caps`, `armedOoTPoolRows` goes from 173
  to 178 (the four rows plus the freed chest's filler), `armedOoT` from
  `req73/.../ren72` to `req77/.../ren73`, `armedBagRows` from 329 to 333, and
  `armedBagDigest` and `armedTrimSeed` move. `armedGiveCaps`, `armedMMPoolRows`,
  `armedMM` and `armedStartingHealth` stay.
* Prices: `mmPriceCount` goes from 306 (305 in `seed-digest-no-logic`, 304 in
  `paired-attempt-digest`) to 37, and `mmPriceDigest` to `A07C1459` in every
  golden. `ootPriceCount` and `ootPriceDigest` stay, except in
  `seed-digest-shopsanity`, whose drawn prices follow the moved stream
  (`790CE32C` to `233AA6DB`, still 113).
* After that: `bagSeed`, `coordinatorDigest`, `mmPlacementHash`,
  `ootFinalPlacementHash`, `crossingDigest`, the crossing counts and every
  per-slot line, `ootHintDigest` (`ootHintCount` stays 45), the MM hint and
  free-stone digests and foolish areas, and `entranceDigest` in
  `seed-digest-entrances`. `ootFinalPlacedCount` (490), `mmStartingItems` and
  `mmStartInventory` stay.
* Rounds: every golden still creates on its pinned ladder attempt. The default
  takes one batch attempt of 272 rounds (two, 516, before), Beatable Only one of 271
  (two, 531), the entrances profile two, 488 (one, 268), and the other round-running
  goldens 267 to 272.

Why no bump: #1392 bumped to 4 in this release window, and no release had carried
generator 4 then (the latest was `v0.4.4-alpha`, generator 3), which #979's re-pin also
relied on. The OoT changes are default changes that `settingsHash`, and so the
fingerprint, folds, so a default world made after this change does not share a
fingerprint with one made before it. #1427 changes the generator behind an
unchanged MM profile digest. A profile that sets all five OoT options explicitly
(each shipped preset did then; Advanced and Hell Mode still do, while Standard and
Beginner set none of them since the operator's 2026-11-05 ruling) therefore keeps
its `comboSettingsHash` while its MM half moves. That is true only against the
unreleased generator-4 builds between #1392 and this change, and a seed package one
of them wrote is refused anyway, because #1427's two new option slots change the MM
half's size (`ERR_LAYOUT`).
`RandoStaticHintOrder`'s hand pin `kStaticHintTextDigest` moved in the same re-pin
(`2387DBDD` to `759F783D`, still 17 hints, 15 of them drawing).

The D wave 2 re-pin (2026-11-03, PR #1446: #1438, #1441, #1442, #1444 and
#1445, combined into one branch and re-pinned once), still version 4. Five
reviewed changes, each of which moves worlds:

* #1442 (issue #1434): Time Travel Requires Master Sword (OoTMM's
  `timeTravelSword`), on by default. With Shuffle Master Sword on (#1436's
  default), OoT's settings fold adds the option and logic's age switch at the
  pedestal needs the sword.
* #1445 (issue #1439): Majora's Mask's five hint rows default on, and the pair's
  Way of the Hero hints, from an analysis after the fill that draws no RNG and
  moves no placement.
* #1441 (issue #979): the Stone Mask (OoT) and Shared Stone Mask rules, off by
  default, appended to `seed-digest-all-masks`'s profile (see "The all-masks
  profile").
* #1438 (issue #1435): Ganon's door hint names Link's pocket for a starting key.
  No golden profile turns the boss-door hints on, so only `kStaticHintTextDigest`
  sees it.
* #1444 (issue #1443): OoTMM's critical renewables under All Locations. No golden
  profile shuffles MM's shops, so MM's vanilla shops renew all six MM kinds before
  the fill and OoT's vanilla shelves renew both shields: the rule is inert in every
  golden.

Measured against the OoTMM-defaults pins:

* INPUT: `settingsHash` in every golden that carries it (`seed-digest-default`
  `60E949E7` to `87ACBBCC`), because OoT's settings string folds #1442's option
  while the sword is shuffled. `comboSettingsHash` moves with it and with MM's
  profile digest (`DB569499` to `5A6E8D11`). `seed`, `comboSettings` and
  `ladderMasterSeed` stay.
* `mmFinalSeed` moves in every golden (`74C32F12` to `03D4D40F`; `4CF9E67F` to
  `1EF066A2` in `seed-digest-no-logic`, `E74E56F7` to `A1BB0D40` in
  `paired-attempt-digest`): MM's seed derivation folds the five hint rows #1445
  turns on.
* OoT's general pass: `placementHash` moves (#1442's logic ask). `placedCount`
  stays (272; 277 in `seed-digest-excludes-tricks`, 240 in
  `seed-digest-shopsanity`), and so does `ootStartingItems` (`1/959CFCFB`).
* The bag: `bagRows`, `bagRequiredPlaced` and `bagTrimmedOoT` stay everywhere.
  In `seed-digest-all-masks`, `bagTrimmedMM` goes from 35 to 36 and the frozen
  `crossItemFlags` from `0000083F` to `0000187F` (the Stone Mask pair). In
  `seed-digest-armed-caps`, `armedBagDigest` and `armedTrimSeed` move with
  `settingsHash`; `armedGiveCaps`, `armedOoTPoolRows`, `armedMMPoolRows`,
  `armedBagRows`, `armedOoT`, `armedMM` and `armedStartingHealth` stay.
* After that: `bagSeed`, `coordinatorDigest`, `mmPlacementHash`,
  `ootFinalPlacementHash`, `crossingDigest`, the crossing counts and every
  per-slot line, `ootHintDigest` (`ootHintCount` stays 45: OoT's own Way of the
  Hero entry draws again and MM areas join it), `mmHintCount`, `mmHintDigest`,
  `mmFoolishAreas`, `mmFreeStoneDigest` (the free stone's Way of the Hero
  variant; `mmFreeStoneCount` stays), `entranceDigest` in
  `seed-digest-entrances`, and the drawn OoT prices in `seed-digest-shopsanity`
  (`233AA6DB` to `FDABC8EC`, still 113). `ootFinalPlacedCount` (490),
  `mmStartingItems`, `mmStartInventory`, `mmPriceCount` and `mmPriceDigest` stay.
* Rounds: every golden still creates on its pinned ladder attempt, so `kGoldens`'
  `expectedAttempts` is unchanged. The default takes one batch attempt of 272
  rounds (as before), Beatable Only one of 271, the entrances profile one of 272
  (two, 488, before), all-masks one of 267, and `paired-attempt-digest`'s ladder
  world three, 804 rounds (one, 272, before; two batches dead-ended near the end
  of the bag, and 804 is 32% of the 2500-round budget).
* The Way of the Hero runs after the fill in every proving golden: 191 to 196
  candidates in the worlds `GoldenSeedsRoundBudget` creates, one round each plus
  the baseline (197 rounds in the default world, 64 required hosts, 35 areas),
  under its 400-round cap and not charged to the fill's budget.

Why no bump: the same reasons as the OoTMM-defaults re-pin. #1392 bumped to 4 in
this release window and no release had carried generator 4 then (the latest was
`v0.4.4-alpha`, generator 3). #1442's and #1445's default changes are folded by
the fingerprint (OoT's settings string and MM's profile digest), so a default
world made after this re-pin never shares a fingerprint with one made before it.
The residuals, all against the unreleased generator-4 builds between #1392 and
this re-pin only:

* **Critical renewables (#1444) change the fill behind an unchanged fingerprint.**
  No setting changed, so an All Locations world with MM's Shuffle Shops on (off
  by default) keeps its `comboSettingsHash` while the first Hero's Shield, 10
  Bombchus and Red Potion move to renewing Termina hosts (with Shared Shields
  off, every bag draw after the shield's moves too). A seed package one of those
  builds wrote still loads its own world: a package binds its stored placements
  and is never refilled.
* **Hint text changes behind an unchanged fingerprint.** A profile that sets MM's
  five hint rows explicitly keeps MM's profile digest, yet OoT's Way of the Hero
  entry and MM's free stones now say something else (#1445), and Ganon's door
  with Boss Door Hints on names Link's pocket (#1438). No placement moves.
* #1442 has none: with the option off or the sword unshuffled, the fold leaves the
  option out and the world does not move. #1441's rules ship off, and their bits
  are folded into `comboSettingsHash` when on.

`RandoStaticHintOrder`'s hand pin `kStaticHintTextDigest` moved in the same re-pin
(`759F783D` to `AC30C06B`, still 17 hints, 15 of them drawing).

Version 5 (2026-11-09). `v0.5.0-alpha` shipped generator 4, and two fixes since
then make the same seed and settings produce a different world than it does:

* PR #1507 (issue #1499): with Shuffle Tingle Maps on, Majora's Mask's pool keeps
  one copy of each of the six Tingle maps (none with Starting Maps and Compasses
  on), and the other copies become junk in place. Every seed with Shuffle Tingle
  Maps on moves. With Plentiful on, the junk also changes Plentiful's lesser-copy
  gate.
* PR #1504 (issue #1453): MM logic carries only the half-days a time-gated path is
  open on, so with time shuffled (Shuffle Time, `RO_CLOCK_SHUFFLE`) reachability,
  and with it the fill, can differ.

No pinned world moved under either change. No golden profile turns Shuffle Tingle
Maps on, and no golden's world happened to move under the time logic, so no golden
was re-pinned for a world-moving reason and rule 6 as it read then (bump in a PR
that re-pins a golden for a world-moving reason) did not ask for this bump. The
version moves anyway, and rule 6 now says so (#1447), because its purpose is that
two builds whose generators differ never show the same fingerprint for the same
seed and settings, and that a seed package from the released generator is
refused. **This bump is for worlds no golden pins.** In the goldens it moves
`comboSettingsHash` alone, an INPUT field, in the ten goldens that carry it; no
placement field moves, because the version is a label (see the list above).

The one songs setting (2026-11-12, PR #1543; issue #1542, ruling D2), still version 5.
In a paired world Majora's Mask's Shuffle Songs follows Ocarina of Time's (Off to
Vanilla, Song Locations and Dungeon Rewards to Song Locations, Anywhere to
Anywhere), and MM's own key is no longer read. Every pinned profile leaves OoT's
Shuffle Songs at its default, Song Locations, so MM's songs go from Anywhere to
MM's own song locations in each of them. Twelve goldens moved.
`seed-digest-mm-confined` did not: its profile already set MM's songs to Song
Locations, which is now what OoT's default maps to.

Measured against the pins before it:

* INPUT: `comboSettingsHash` in the eleven moved goldens that carry it
  (`seed-digest-default` `0A424E00` to `C882AB8B`), because MM's profile digest folds
  `RO_SHUFFLE_SONGS` at Song Locations. `mmFinalSeed` moves with the profile.
  `seed`, `settingsHash`, `comboSettings` and `ladderMasterSeed` stay.
* OoT's general pass does not move: `placementHash`, `placedCount`,
  `ootStartingItems`, `ootPriceCount` and `ootPriceDigest` stay.
* The bag: `bagHomeOnly` goes from 0 to 10 in `seed-digest-default`, MM's ten
  confined song rows. `bagRows`, `bagTrimmedOoT`, `bagTrimmedMM` and
  `bagRequiredPlaced` stay. `bagSeed`, the leftover counts, `coordinatorDigest`,
  `mmPlacementHash`, `ootFinalPlacementHash`, `crossingDigest`, the crossing counts
  and every per-slot line move, and so do `ootHintDigest` (`ootHintCount` stays 45),
  the MM hint count and digest, the foolish areas and `mmFreeStoneDigest`.
* `seed-digest-armed-caps` moves `comboSettingsHash`, `armedBagDigest` and
  `armedTrimSeed` only.
* Rounds: `seed-digest-all-masks` now takes 486 rounds (267 before) and
  `seed-digest-entrances` 465 (272 before); the others keep their counts.

Why no bump, and the residuals: generator 5 had not shipped then. A world whose MM songs
value changes also changes its MM profile digest and so its fingerprint, so a
default world made after this change does not share a fingerprint with one made
before it. The one residual is against unreleased generator-5 builds: a paired
file made by one of them with OoT's Shuffle Songs at Anywhere and MM's own key set
to Song Locations or Vanilla, or with OoT's at Off and MM's at Anywhere or Song
Locations, keeps loading (the load compare tries MM's three values), and the same
seed and settings now make the world OoT's value maps to, under that world's own
fingerprint.
`RandoStaticHintOrder`'s hand pin `kStaticHintTextDigest` moved in the same re-pin
(`D5F895FF` to `362833B2`, still 17 hints), and `ComboSingleBag`'s
`kCsbFLoadBearingFixedChecks` is empty again.

The shared song-location pool (2026-11-12, PR #1546; issue #1542, rulings D1 and
D5), still version 5. Under Shuffle Songs: Song Locations the song checks of both
games are one pool (OoTMM's `songLocations`): Ocarina of Time's songs leave its
own song pass and are placed by the single bag, a song of either game may sit on a
song check of either game, a song check holds nothing but a song or junk, and the
one left over holds junk. Twelve goldens moved. `seed-digest-profile-v1` did not:
its profile has Shuffle Songs at Dungeon Rewards, where the shared pool is not
armed. `seed-digest-mm-confined` moved this time.

Measured against the pins before it (`seed-digest-default` unless named):

* INPUT: nothing. `seed`, `settingsHash`, `comboSettings`, `comboSettingsHash`,
  `mmFinalSeed` and `ladderMasterSeed` stay: no setting, default or fold changed.
* OoT's general pass: `placementHash` moves and `placedCount` drops by twelve
  (272 to 260), the twelve songs OoT no longer places before the seam.
* The bag: `bagRows` and `bagRequiredPlaced` grow by twelve (270 to 282; 265 to
  277 in `seed-digest-all-masks`, 269 to 281 in `seed-digest-mm-confined`), and
  `bagHomeOnly` goes from 10 to 0, because MM's songs are no longer held to MM.
  In `seed-digest-armed-caps`, `armedOoTPoolRows` goes from 178 to 190,
  `armedBagRows` from 333 to 345 and `armedOoT` from `req81` to `req93`.
* After that: `bagRounds` (272 to 284), the leftover counts, `coordinatorDigest`,
  `mmPlacementHash`, `ootFinalPlacementHash`, `crossingDigest`, the crossing counts
  (47 and 28 to 54 and 32) and every per-slot line, `ootHintDigest` (`ootHintCount`
  stays 45), the MM hint count and digest, the foolish areas and
  `mmFreeStoneDigest`.
* Rounds: every golden creates on its pinned ladder attempt in one batch attempt,
  except `seed-digest-excludes-tricks`, which takes two (533 rounds).
  `seed-digest-direction-forward` creates on ladder attempt 1 because the fill
  draws a shared group's rows fewest-usable-hosts first (`ComboLogicConfinedFirst`);
  drawn in shuffled order, Ocarina of Time's crossing songs took the song checks
  that Majora's Mask's songs, held to Termina by the one-way direction, needed,
  and the world only came on attempt 4.

Why no bump, and the residuals: generator 5 had not shipped then. Unlike the change
before it, this one moves no input, so a Song Locations world keeps its
fingerprint while its placements move. That is a residual against the unreleased
generator-5 builds only: against a build between PR #1543 and this change for
every Song Locations world, and against an earlier one for a world whose MM
Shuffle Songs key was set to Song Locations by hand (the `seed-digest-mm-confined`
profile). Worlds with Shuffle Songs at Anywhere, Off or Dungeon Rewards do not
move.
`RandoStaticHintOrder`'s hand pin `kStaticHintTextDigest` moved in the same re-pin
(`362833B2` to `EF3042B8`, still 17 hints). `ComboSingleBag`'s
`kCsbFLoadBearingFixedChecks` stays empty and leg G keeps its seed.

The starting-items backport (2026-11-12, PR #1555; issue #1404), still version 5.
Ship of Harkinian's Starting Items page comes to Ocarina of Time: most items,
upgrades and bottles and the eight Happy Mask Shop masks can be starting choices.
It brings Shuffle Zelda's Letter, Start with Zelda's Letter, a three-way Shuffle
Weird Egg (Vanilla, Shuffled, Skip Waking Talon) and Progressive Goron Sword.
Kakariko Gate and Skip Child Zelda leave the menus but still fold in `RSG_OPEN`
and `RSG_TIMESAVERS`. Malon's song and Talon's chickens now wait on
`LOGIC_MALON_RETURNED_FROM_CASTLE` and `LOGIC_TALON_RETURNED_FROM_CASTLE`
instead of Zelda's Letter. Every new option is off by default, but the settings
fold (`FoldSettingsString`) takes every Setting option of every group that holds
options, menu sections included, and no new option takes the skip for an inert
option at its default (the rule that #1363, #1364, #1407, #1414 and #1434 use). So
in a default world the fold text changes:

* It loses 25 lines: the four old Starting Items menu sections (22 lines), Skip
  Child Zelda's line in the Logic section, Kakariko Gate's in Area Access, and the
  duplicate Song of Time in `RSG_STARTING_SONGS`.
* It gains 47 lines: Shuffle Zelda's Letter and Progressive Goron Sword twice each,
  and 43 lines in `RSG_STARTING_ITEMS` (Start with Master Sword, moved from the old
  Equips section, and the 42 new starting options, each `Off`).
* Shuffle Weird Egg's two lines read `Vanilla` where they read `Off`.

The skip alone would not have kept the old text: the removed sections and the Weird
Egg text change it. All thirteen goldens moved: the twelve seed digests and
`paired-attempt-digest`.

Measured against the pins before it (`seed-digest-default` unless named):

* INPUT: `settingsHash` moves in all twelve seed digests (`87ACBBCC` to `45C1BE08` in
  the six that share it, `seed-digest-default` among them). `comboSettingsHash` moves
  with it in all twelve (`C882AB8B` to `3BD3C897`), because the fingerprint folds
  OoT's settings hash. `seed`, `comboSettings`, `mmFinalSeed` and `ladderMasterSeed`
  stay: neither MM's profile nor the combo record changed.
* OoT's general pass: `placementHash` moves (`C1C72F31` to `07BCF862`), because the
  fill's stream is seeded from the seed and the fold text together. `placedCount`
  (260) and `ootStartingItems` stay. The prices stay too, except in
  `seed-digest-shopsanity`, where `ootPriceCount` goes from 114 to 113 and
  `ootPriceDigest` moves.
* The bag: `bagRows`, `bagTrimmedOoT`, `bagTrimmedMM`, `bagRequiredPlaced` and
  `bagHomeOnly` stay. `bagSeed` moves (`540ECF17` to `0B2533DF`), because the bag's
  identity folds the settings hash and the fingerprint. In `seed-digest-armed-caps`,
  `armedBagDigest` and `armedTrimSeed` move and its row counts stay.
* After that: the leftover counts (75 and 116 to 76 and 115), `coordinatorDigest`,
  `mmPlacementHash`, `ootFinalPlacementHash` (`ootFinalPlacedCount` stays 490),
  `crossingDigest`, the crossing counts (54 and 32 to 57 and 36) and every per-slot
  line. Also `ootHintDigest` (`ootHintCount` stays 45), the MM hint count (216 to 220)
  and digest, the foolish areas and `mmFreeStoneDigest`. In `seed-digest-entrances`,
  `entranceDigest` moves too (`entranceCount` stays 132).
* `paired-attempt-digest` moves `bagSeed`, `mmPlacementHash`,
  `ootFinalPlacementHash`, `crossingDigest`, the crossing counts (54 and 32 to 50
  and 31), every per-slot line, `ootHintDigest`, the MM hint count (215 to 212)
  and digest, the foolish areas and `mmFreeStoneDigest`. It keeps
  `ladderMasterSeed`, `mmFinalSeed`, `winningAttempt`, `mmPairedAttempt` (2),
  `bagRows` and `bagRounds`.
* Rounds: `seed-digest-direction-forward` now takes three batch attempts (284 rounds
  to 316) and `seed-digest-excludes-tricks` one (533 to 284). The others keep their
  counts, and `mmPairedAttempt` stays 1 in every seed digest.

Why no bump, and the residuals: generator 5 had not shipped then. Unlike the change
before it, this one moves an input. With every new option off, a world's
`settingsHash`, and so its fingerprint, differ before and after this change. A
player who shares a seed and settings with someone on a generator-5 build from
before it gets a different world under a different fingerprint, so both players
need a build from after this change. Released builds were not affected then:
`v0.5.0-alpha` was generator 4, and its seed packages were already refused. A
stored Skip Child Zelda is converted to Start with Zelda's Letter and Skip Waking
Talon, and both it and a stored Kakariko Gate are cleared, once at boot (config
version 11). The two keys stay registered and folded, so a value that still
reaches them (a spoiler or seed package that restores them, a test row) changes
the fingerprint. `FinalizeSettings` maps a Skip Child Zelda it sees at generation
the same way, and the file's creation still honours either key.
`RandoStaticHintOrder`'s hand pin `kStaticHintTextDigest` moved in the same re-pin
(`EF3042B8` to `D78AAD4F`, still 17 hints), and `ComboSingleBag` needed no pin change.

OoTMM's placement defaults for Majora's Mask (2026-11-14, PR #1604; issue #1548,
rulings D3 and D4), still version 5. Majora's Mask's Small Keys and Boss Keys
default to Own Dungeon, and its single Stray Fairies row is split in two:
Dungeon Chest Fairies (default Own Dungeon) and Dungeon Freestanding Fairies (default
Vanilla). Songs were already at Song Locations. The new row is
`RO_PLACEMENT_STRAY_FAIRIES_OTHER` (id 64, appended last). Majora's Mask's
frozen identity folds each of the four placement values that is not 0, so every
world created with the defaults has a new `comboSettingsHash`. A profile with
all four rows explicitly at Anywhere (0) folds nothing and keeps the identity it
had before. In a default world the 29 freestanding dungeon fairies and the Clock
Town fairy stay at their vanilla checks and leave the pool (`bagRows` 282 to 252
in `seed-digest-default`), and 44 rows are confined to their own dungeon and
never cross: 9 small keys, 4 boss keys and 31 chest fairies (`bagHomeOnly` 0 to
44). Ocarina of Time's `settingsHash` and the `comboSettings` string moved in no
golden. All 13 golden files were regenerated. `seed-digest-mm-confined` has a
new profile: it also sets the freestanding row to Own Dungeon, because its old
profile had become the default world. `RandoStaticHintOrder`'s hand pin
`kStaticHintTextDigest` moved (`D78AAD4F` to `8F5935FF`, still 17 hints). Two
rows choose their seed for a property of the world instead of pinning a digest,
and both needed a new seed: `ComboSingleBag` leg G is on `RSBSSINGLEBAGSHOPS11`
(seeds 5 to 10 lack a crossing Majora's Mask item on a shelf, a scrub or a
merchant), and `ComboWarpTravelRounds` T5 and T6 are on `RSBSXW9TRAVEL4` (seeds
1 to 3 give no raw Soaring fact). `kCsbFLoadBearingFixedChecks` stays empty. A
player who shares a seed and settings with someone on a generator-5 build from
before this change gets a different world under a different fingerprint, so both
players need a build from after it. Released builds were not affected then:
`v0.5.0-alpha` was generator 4.

Version 6 (2026-11-16, PR #1664). `v0.5.1-alpha` shipped generator 5, and the
Ocarina of Time logic ports of #1647 make the same seed and settings produce a
different world than it does, in the default world too:

* The Death Mountain Crater refactor (Ship of Harkinian 7522f31cc and its
  follow-ups, PR #1664): each of the seven ways into the crater is its own entry
  region, with its own heat-timer and health threshold to every destination,
  and twenty `RR_DMC_*` regions replace twelve. The thresholds move what is
  reachable with few hearts, and the region ids after the crater's are
  renumbered, so the search and the pool builders walk regions in another order
  even where reachability does not move. The Bunny Hood counts in the crater
  under Bunny Hood Effect.
* The Fire Trial split (Ship of Harkinian 139381a0e and 88099e6eb, PR #1660): both Fire
  Trial rooms of Ganon's Castle are split by door, and the Master Quest trial's
  Goron Tunic test becomes heat-timer thresholds, so Fewer Tunic Requirements
  covers it.
* The Voidout Collection trick (Ship of Harkinian e86e0ff69, PR #1662,
  `RT_VOIDOUT_COLLECTION`, off by default). Its rows are not all additive with the trick off: the Gold
  Skulltula outside Ganon's Castle and the Shadow Temple MQ near-boss Gold
  Skulltula need the Hookshot or Boomerang, the Gerudo Valley waterfall wonder
  items need Swim, the Iron Boots or the bean, and the Deku Tree's left and right
  before-boss hearts are open to an adult with nothing.

Pinned worlds move, so rule 6 asks for this bump, and the goldens are re-pinned in
the same PR. As for every bump, the label itself moves `comboSettingsHash` in the
goldens that carry it and no placement field; the placements that move are the
logic's. Seed packages written by generator 5 are refused, as designed.

The Moon Crash default (2026-11-16, PR #1673; issue #1671), still version 6.
Majora's Mask's frozen Moon Crash Behavior defaults to New Cycle instead of Last
Save (an operator ruling; OoTMM's default is Last Save). The identity folds the
value only when it is not Last Save, so every world created with the default now
folds `|moonCrash:1`: `mmProfileDigest`, `bagSeed` and `comboSettingsHash` move
in every golden that carries them, and with the bag seed every placement field.
Under New Cycle the reset-time guard also counts a moon crash as a way to reset
time, so Majora's Mask's fill is no longer held back by it; `bagRounds` in
`seed-digest-default` went from 254 to 502. A profile that sets Moon Crash
Behavior to Last Save folds nothing and keeps the identity it had. All 13 golden
files were regenerated. It rides generator 6 with no residual behind an
unchanged fingerprint: against the generator-6 builds between PR #1664 and this
one, a default world has a different fingerprint as well as different
placements. `RandoStaticHintOrder`'s hand pin `kStaticHintTextDigest` moved in
the same re-pin (`8F5935FF` to `8F5E9C45`, still 17 hints), and
`ComboSingleBag`'s leg G seed went from `RSBSSINGLEBAGSHOPS11` to
`RSBSSINGLEBAGSHOPS12`, the next seed whose world has a crossing Majora's Mask
item on an Ocarina of Time shop shelf, Business Scrub and merchant.
`ComboWarpTravelRounds` T5 and T6 went from `RSBSXW9TRAVEL4` to
`RSBSXW9TRAVEL5`: seed 4's new world gives no raw Soaring fact, and seed 5 is
the next one whose row passes whole.

Shared item names in hints (2026-11-17, PR #1685; issue #1560), still version 6.
A hint names a shared item without its game tag ("Skull Mask", not "Skull Mask
(MM)") when the file's frozen record arms that shared rule. The hint digests
fold the displayed text, so `seed-digest-all-masks`, the one golden that arms
the three shared mask rules, moves `mmHintDigest` (`66E8B7F0` to `FD88D4A5`)
and `mmFreeStoneDigest` (`83E446D5` to `E6169D08`) and nothing else: no
placement, count or fingerprint field moves in it, and the other twelve goldens
do not move. A world with no shared rule armed has the hint text it had. The
residual behind the unchanged fingerprint is hint wording only: two generator-6
builds on either side of this change place every item the same.

The first overhaul batch of #1647 (2026-11-18, PR #1724), still version 6. It
ports Ship of Harkinian eca767dcb's logic for Dodongo's Cavern, Jabu-Jabu's
Belly, the Forest Temple, the Fire Temple and the Ice Cavern, and seven
overworld rules. Twelve `RandomizerRegion` ids are new (nine regions, and three
regions split in two), so the regions after them are renumbered, and rules
change. At least two of them can change a world with every option and trick
at its default: the Fire Temple's foyer no longer asks for the heat timer on
the way to the big lava room, and the fire a child lights in Goron City opens
the Lost Woods shortcut only for a child with Deku Sticks, no longer for an
adult. Others named in the pull request matter only under options or shuffles
that are off by default: the exit from the Fire Temple's boss entryway back to
its near-boss door is no longer closed, the Hyrule Castle drain ledge takes
the Hover Boots, an adult leaves the Lake Hylia fishing island without a scale
(which matters under Shuffle Swim), and Ruto reaches Jabu-Jabu's first floor
(in Master Quest, the water switch room opens) only once the holes room she
drops from has been reached. The way into the Kokiri Forest rupee alcove from
outside the Lost Woods no longer takes the bean; the way in from the village
still does, so nothing moves there.

One golden moves, `seed-digest-new-options`, in three fields: `placementHash`
(`82384983` to `50903423`), `ootFinalPlacementHash` (`CFFF9B4D` to `60E36385`)
and `ootHintDigest` (`59E362A3` to `9D9E64FE`). Its fingerprint fields, its
Majora's Mask fields and its counts do not move. The other twelve seed digests
and `paired-attempt-digest` are unchanged, the default profile's among them,
and no hand pin moved (`RandoStaticHintOrder`, `ComboSingleBag` and
`ComboWarpTravelRounds` pass as they were). That is what these pinned seeds do
and no more: the changed rules apply at the default settings, so another seed
can place items differently with every setting at its default.

The residual behind the unchanged fingerprint is therefore the placements
themselves. No option or trick is added and no trick index moves (the trick
`RT_DC_MQ_CHILD_BOMBS` is renamed `RT_DC_CHILD_LOBBY` in place), so
`comboSettingsHash` is the same on both sides of this change, and two
generator-6 builds, one from before it and one from after, can make different
Ocarina of Time worlds from the same seed and settings. Generator 6 has not
shipped, so no released build is on the far side of that.

The second overhaul batch of #1647 and the text fixes of #1746 (2026-11-19,
PRs #1756, #1760 and #1764, re-pinned once, in #1760), still version 6. The
overhaul's stages 4 and 5 port Ship of Harkinian eca767dcb's logic for the
Water Temple, the Spirit Temple, the Shadow Temple, Gerudo Training Ground and
Ganon's Castle. Ten `RandomizerRegion` ids are new (four in stage 4, six in
stage 5), so the regions after them are renumbered, and stage 5 changes rules
that the default settings use. In the Spirit Temple an adult passes the big
wall's Beamos with the Hookshot, the Longshot or the Bow. In Ganon's Castle
the Shadow Trial's front chest is free and its chest platform takes the
Longshot alone. The Zora's Domain frozen-waterfall Skulltula opens to an adult
with Bombchus, or with magic and either bombs or Din's Fire. The Water, Spirit
and Shadow boss entryways lead back into their dungeons, which matters once
boss entrances are shuffled. Most of stage 4's other Water Temple rules change
reach only under a trick or Shuffle Swim; in #1756's own CI run no golden
moves. One trick is new, `RT_GTG_MQ_LAVA_ROOM`, appended at the end of the
trick list and folded out of the fingerprint while it is off.

The text fixes port Ship of Harkinian's corrections to item names, hint texts
and message formatting. They change no rule and no placement; what they change
in a pinned world is the wording its hints carry.

The goldens were regenerated on main `d46138129` plus the three pull requests
and three others that touch no rule and no hint text (#1758, #1767 and #1774;
combined commit `64f6bf26e`). #1760's branch does not hold #1756, so its golden
rows pass only once #1756 is on main.

Eight seed digests and `paired-attempt-digest` move:

- `seed-digest-default` and `seed-digest-mm-confined`: `ootHintDigest` only
  (`DB98AB06` to `C02F7367`, and `405CCD0E` to `84274190`). That is the text
  fixes alone: in #1764's own CI run, `ootHintDigest` is the one field that
  moves in any golden. The default profile's pinned seed places every item
  where it did.
- `seed-digest-profile-v1`: `placementHash`, `ootFinalPlacementHash` and
  `ootHintDigest`.
- `seed-digest-entrances` and `seed-digest-new-options`: those three and
  `coordinatorDigest`.
- `seed-digest-shopsanity`: `placementHash`, `coordinatorDigest`,
  `ootFinalPlacementHash`, `crossingDigest`, `mmHintDigest` and the tenth
  Ocarina of Time crossing; its `ootHintDigest` does not move.
- `seed-digest-all-masks`: the same and `ootHintDigest`.
- `seed-digest-oot-confined`: placement, crossing and hint fields of both
  games, and its counts (`bagBatchAttempts` 2 to 1, `bagRounds` 676 to 340).
- `paired-attempt-digest`: `ootFinalPlacementHash` (`586654E5` to `98290E03`).

`seed-digest-armed-caps`, `seed-digest-beatable-only`,
`seed-digest-direction-forward`, `seed-digest-excludes-tricks` and
`seed-digest-no-logic` are unchanged. No fingerprint field moves in any golden.
`RandoStaticHintOrder`'s hand pin `kStaticHintTextDigest` moved in the same
re-pin (`8F5E9C45` to `63EB5596`, still 17 hints), through the English text of
six static hints. `GoldenSeedsRoundBudget`, `ComboWarpTravelRounds` and
`ComboSingleBag`'s seeds pass as they were.

The residual behind the unchanged fingerprint is the placements and the hint
wording. `comboSettingsHash` is the same on both sides of this change, so two
generator-6 builds, one from before it and one from after, can make different
Ocarina of Time worlds from the same seed and settings, and where the worlds
agree their hints can still read differently. Generator 6 has not shipped, so
no released build is on the far side of that.

`v0.5.2-alpha` (2026-11-19) ships generator 6. The entries above that say
generator 6 had not shipped were true when they were written. From this
release on, a change that makes a different world from a seed and settings
`v0.5.2-alpha` accepts bumps the generator version, once per release window
(rule 6).

Generator 7 (2026-11-19, PR #1795), the first change after `v0.5.2-alpha`. It
corrects five Ocarina of Time rules that could expect something the player
cannot do (issue #1793). The Voidout Collection clauses of the three Shadow
Trial hearts in Ganon's Castle, and of the Master Quest Fire Trial's pillar
rupee, now need `CanVoid`. The Master Quest Shadow Trial's silver rupee event
has its grouping corrected. The far lava platform of the Master Quest Gerudo
Training Ground asks for the Bunny Hood effect, not the item. The Gold
Skulltula on the frozen waterfall in Zora's Domain no longer counts bomb
throws. The Master Quest Spirit Temple's way from the statue's head back to
the inner right hand loses a Bunny Hood jump. The Skulltula rule can move a
world with the default settings, because its token counts toward the
Skulltula House rewards; the others need Master Quest dungeons, the Voidout
Collection trick or Masks as Adult. Two item articles also change item and
hint text (the Zora's Sapphire in French, the Deku Tree Map in English).

All thirteen seed digests move, in one field: `comboSettingsHash`, which folds
the generator version. No placement, crossing or hint field moves in any
golden, and `paired-attempt-digest` is unchanged. No hand pin moved
(`RandoStaticHintOrder`, `ComboSingleBag`, `GoldenSeedsRoundBudget` and
`ComboWarpTravelRounds` pass as they were). The fingerprints in
`test_cross_item_rules.c`, `test_combo_item_rules_word2.c` and
`test_warp_songs_mm.c` take their version-7 values; the first of the three
also pins version 6 beside the older versions. Seed packages written by
generator 6 are refused, as designed. There is no residual behind an
unchanged fingerprint: every world this build makes has a new one. No pinned
seed shows the default-settings move of the Skulltula rule.

Generator 8 (2026-11-24, PR #1799), the first change after `v0.5.3-alpha`.
With Shuffle Speak on, the Haunted Wasteland carpet merchant's event
(`LOGIC_CARPET_MERCHANT`) now needs the Hylian Jabber Nut, as his own check
already did (issue #1798): his first sale needs a conversation that the game
refuses without it. The event is a bombchu refill source, so a world can move
where the search counted on bombchus he refilled before that nut was found.
With Shuffle Speak off, which is the default, every Jabber Nut is held from the
start and no world moves. The adult trade steps are unchanged: handing over a
trade item is not a conversation the game refuses, and the same PR adds legs to
`OoTLogicGates` that keep those rules free of a Jabber Nut.

All thirteen seed digests move, in one field: `comboSettingsHash`, which folds
the generator version. No placement, crossing or hint field moves in any
golden, and `paired-attempt-digest` is unchanged. No hand pin moved
(`RandoStaticHintOrder`, `ComboSingleBag`, `GoldenSeedsRoundBudget` and
`ComboWarpTravelRounds` pass as they were). The fingerprints in
`test_cross_item_rules.c`, `test_combo_item_rules_word2.c` and
`test_warp_songs_mm.c` take their version-8 values; the first of the three
also pins version 7 beside the older versions. Seed packages written by
generator 7 are refused, as designed. There is no residual behind an
unchanged fingerprint: every world this build makes has a new one. No golden
turns Shuffle Speak on, so no pinned seed shows the move.

The bomb sharing rows of #1702 (2026-12-02, PR #1890), still version 8. The
Cross-Game page has two new rows, Shared Bomb Bags and Shared Bombchu, and both
ship off, as in OoTMM. They are stored inverted, as two split rules in the
second rules word (`RSBS_XITEM2_SPLIT_BOMB_BAGS`, `RSBS_XITEM2_SPLIT_BOMBCHU`),
so a world frozen without them, which is every world made before this change,
keeps sharing its Bomb Bags, bombs and Bombchus and keeps its fingerprint. A new
default paired world freezes both split rules and folds them into its identity.
The Bomb Bag tier is then no longer a shared quantity, so the trim keeps each
game's Bomb Bags in its own pool: in the default seed one copy fewer is trimmed
to filler in each game, and the single bag has two more rows (252 to 254).

All 14 golden files were regenerated. In every seed digest `comboSettingsHash`
moves, the bag has two more rows, and the fields that follow from the bag move
with it (`bagSeed`, `mmPlacementHash`, `ootFinalPlacementHash`, the crossings
and the hints). Ocarina of Time's own head (`seed`, `settingsHash`,
`placementHash`) is unchanged in every golden.
`seed-digest-armed-caps` moves in six fields: `comboSettingsHash`,
`armedBagRows` (315 to 317), `armedBagDigest`, `armedTrimSeed` and one more
required row in each of `armedOoT` and `armedMM`.

The switch is the only thing that moved. With both rows forced on
(`RSBS_DIAG_CVARS=gCombo.Rando.SharedBombBags=1,gCombo.Rando.SharedBombchu=1`)
the build that regenerated the goldens passed `GoldenSeedDigestDefault` and
`GoldenSeedDigestDefaultHostScale300` on the goldens as they were before, and
without that variable the default row failed on them. The player-path and
package-path rows do not read that variable (they create the file as a player
does, with the shipped defaults), so under it they showed the new default world.

`RandoStaticHintOrder`'s hand pin `kStaticHintTextDigest` moved in the same
re-pin (`63EB5596` to `2E5688A6`, still 17 hints). `GoldenSeedsRoundBudget`
reads its pins from the goldens and needed none of its own.
`ComboSingleBag`'s leg G seed went from `RSBSSINGLEBAGSHOPS12` to
`RSBSSINGLEBAGSHOPS14`, the next seed whose world has a crossing Majora's Mask
item on an Ocarina of Time shop shelf, Business Scrub and merchant.

The residual is the one the rows are for: a file made by this build with either
row off holds a rule bit that builds from before this change do not know, and
they refuse it. A file made with both rows on holds neither bit.

Upstream's logic corrections of November and December 2026 (issue #1917), still
version 8, in the same unreleased window: Ship of Harkinian `380197938` (upstream
PR 7546), `f44583b7c` (upstream PR 7559) and `0c9609066` (upstream PR 7505), and
2Ship2Harkinian `815584836` (upstream PR 2034), `dc83294ff` (upstream PR 2022) and
`f799f59b4` (upstream PR 2023). They correct region rules in both games; the
comment above `RSBS_GENERATOR_VERSION` (`src/common/foreign_items.h`) lists them.
No option, pool row or settings line changes, so no world's identity moves; only
where the fill puts things can.

Two of the 14 golden files were regenerated: `seed-digest-beatable-only` and
`seed-digest-excludes-tricks`. In both, the head (`seed`, `settingsHash`,
`comboSettingsHash`, `mmFinalSeed`, `bagSeed`, `bagRows`) and the prices, starting
items and entrance table are unchanged; `mmPlacementHash`, `ootFinalPlacementHash`,
`coordinatorDigest`, the crossings, the leftovers and the hints built from the
placements move. The other 12 pass as they were, the default seed among them.
Worlds of other seeds made with the default settings can still move. No hand pin
moved (`RandoStaticHintOrder`, `ComboSingleBag`, `GoldenSeedsRoundBudget`).

The residual: a world made by an earlier build of generator 8 has the same
identity as the one this build makes from the same seed, and can differ from it.
`RE_ACCESS_WELL_HOT_SPRING_WATER` raises Majora's Mask's event count, which every
save records, so a build from before this change refuses a file that this build
has written.

Three Ship of Harkinian generation commits (issue #1736), still version 8, in
the same unreleased window. Upstream PR 7275 (SoH `31c0d8554`) hides the items
reached only after the win condition while it pares the playthrough, so the
spoiler log's playthrough can change in an Ocarina of Time world made without
Majora's Mask. Its Way of the Hero and foolish hints do not: an item the seed
cannot be finished without is never pared, and a foolish area is one without
such an item and without a major item. A paired world never pares (the fill
returns at the paired seam before the playthrough), so no paired world moves.
Upstream PR 6949 (SoH `44909ab23`) adds Bombchus (5)
and (10) to the junk list when Bombchu Drops is on and the Bombchu Bag is not
None; with any Bombchu Bag a Bombchus pack is also junk for Link's Pocket, the
paired export (it stays out of the single bag) and a leftover song check. Worlds
under the Standard, Advanced and Hell Mode presets can move; the default
settings (Bombchu Bag None) do not. Upstream PR 6727 (SoH `360f4882d`) adds
Swordless Epona Items, which changes no world: the settings fold never reads
it, so every world keeps its fingerprint whichever way it is set.

No golden file, hand pin or seed was touched, and none is expected to move: no
golden sets a Bombchu Bag, and the goldens are paired worlds. The fold's line
count is pinned by `OoTEarlyGrannyShop` and, for the new option, by
`OoTSwordlessEponaItems`. `OoTPlaythroughParing` is a new invariant row, not a
pin: it hides the advancement items outside the pared playthrough (except spare
copies of a listed shop item and spare Gold Skulltula tokens) and asks the seed
to be beatable.

The residual: the new option raises `RSK_MAX`, which every save records, so a
build from before this change refuses a file that this build has written.

2026-12-15: logic corrections, the Thieves' Hideout as a hint area and Hint
Clarity for item hints (issues #1749 and #1746), still version 8, in the same
unreleased window. Ship of Harkinian `efc4086c6` (upstream PR 6445) moves three
region rules under Visible Collision (the Fire Temple Master Quest box cage, the
Shadow Temple Master Quest Gold Skulltula after the wind, and the Stone Umbrella's
way back to the lower huge pit); its crate hunks are inert here. `490e13616`
(upstream PR 7051) stops an Ice Trap Percent of 0 drawing a roll per junk slot, so
every world with junk room draws differently from that point of the fill on: the
default settings move. `5a8c6d036` (upstream PR 7025) gives the Thieves' Hideout
its own hint area (`RA_THIEVES_HIDEOUT`, `COMBO_AREA_OOT_THIEVES_HIDEOUT` = 36,
layout revision 8, no byte moved), so hints naming its checks name it. `ca38dba19`
(upstream PR 6477) names an item hint, a merchant's offer and a Skulltula house
reward by the item's hint text, which Hint Clarity governs; the default (Clear)
changes the text only, never a draw. `719bb87ed`, `1a46d2ec9` and `69ef35d25` are
text. Ship of Harkinian `404ec05fc` (upstream PR 7044) gives every ice trap trick
name an article of its own, with the later article corrections of `94f950f8d` and
`64df9cb8e`, so this commit also changes hint text in the same re-pin: at Clear an
item hint, a merchant who speaks in sentences and the Skulltula house name a
disguised trap with its own article ("an Ordon Shield", "One Ruby"), never the
disguise's, and no draw moves.

A world a released generator (7 or earlier) stamped keeps the hideout's checks in
Gerudo's Fortress and every item text it had: `Combo_ResidentWorldIsW8DefaultText`
gates the combo-level area map and the item texts on the resident world's stamp.
Area names are now written in English (the hint record of a save and the spoiler),
and the old French name of Gerudo's Fortress, "le Repaire des Voleurs" (now the
hideout's French name), is read back as Gerudo's Fortress. A released French file
therefore names that place "la Forteresse Gerudo": the same place, a new spelling.
The text fixes (Malon's Obstacle Course line, "Hyrule Field", the Spirit Temple
sun fairies) are read from the hint table when the text is shown, so they reach
released files too. Hint Clarity does not reach a Majora's Mask item hosted on an
OoT check: its hint names it exactly, in English, at every clarity, as before
(epic #575, decision 3).

All 14 golden files were regenerated. No identity field moves in any of them
(`seed`, `settingsHash`, `comboSettingsHash`, `mmFinalSeed`, `bagSeed`), and
neither do the number of bag rows, the starting items or Majora's Mask's prices.
`seed-digest-armed-caps` moves in `placementHash` alone. In the other 12 seed
digests `placementHash`, the first field the missing rolls reach, moves with
`mmPlacementHash`, `ootFinalPlacementHash`, `coordinatorDigest`, the crossings and
the hints; the leftover counts move in all of them but `seed-digest-new-options`.
`paired-attempt-digest` holds no `placementHash` and moves in its placement,
crossing and hint fields. What is drawn after the item pool moves where a golden
turns it on: the entrance table in `seed-digest-entrances`, and Ocarina of Time's
prices in `seed-digest-shopsanity` (114 checks have a price above 0, 113 before).
The Linux build of PR #1954 produced the same 14 worlds as the Windows build the
files were regenerated with.

`RandoStaticHintOrder`'s hand pin `kStaticHintTextDigest` moved in the same
re-pin (`2E5688A6` to `B456D406`, still 17 hints). `GoldenSeedsRoundBudget`,
which reads its pins from the goldens, and `CreationHeavyProfileBudget` pass as
they were. Two rows took the next seed whose world has what they test:
`ComboSingleBag`'s solo world (leg D2b) went from `RSBSH3BSOLOWORLD` to
`RSBSH3BSOLOWORLD2`, because the first seed's new world draws no junk hint, and
`ComboWarpTravelRounds` went from `RSBSXW9TRAVEL5` to `RSBSXW9TRAVEL6`, because
seed 5's new world gives no raw Soaring fact. `ComboSingleBag`'s leg G keeps its
seed.

The residual: a world made by an earlier build of generator 8 has the same
identity as the one this build makes from the same seed, and can differ from it.
A file this build writes may hold area 36, which a build from before this change
does not know.

2026-12-15: spoiler names and option-gated rows (issues #1749, #1746 and #1917),
still version 8, in the same unreleased window. No default world moves, and no
golden. Worlds move only with one of these on: the two appended tricks
(`RT_DC_ALCOVE_GS`, `RT_GV_HOOKSHOT_BRIDGE`; the fold skips both while they are
off); Item Extension, which no longer takes an adult over the broken Gerudo Valley
bridge with only the Hookshot (the bridge trick does); Visible Collision or
Boulder Collision with a Master Quest Dodongo's Cavern; Link's Pocket Reward Type
on Stone or Medallion where the reward draw reads it (the fold skips it
everywhere else); Shuffle Grass on All, whose value text "All Grass" the fold
reads, so each such world has a new settings hash and fill seed; and the Hell
Mode preset. `CreationHeavyProfileBudget` creates a world with Shuffle Grass on
All, so that row measures a different world than before. The comment above
`RSBS_GENERATOR_VERSION` (`src/common/foreign_items.h`) names the upstream
commits and the old names that stay load keys.

The residual: the new option raises `RSK_MAX` to 289, which every save records, so
a build from before this change refuses a file that this build has written.

2026-12-16: world pickups host cross-game items (Flip W, #1600 step 7), still
version 8, in the same unreleased window. A world pickup whose shuffle is on may
now hold the other game's item. In both games: pots, grass, crates, trees, hives,
wonder spots, freestanding items, heart pieces, boss heart containers, fairies
(Shuffle Butterfly Fairies included), butterflies, cows and skull tokens; in
Majora's Mask also barrels, snowballs, owl statues and frogs; in Ocarina of Time
also rocks, boulders, bushes, icicles, red ice, freestanding small keys, Gerudo
Fortress keys and the overworld fish. Silver rupees, the Treasure Chest Game's
other chests, the fishing pond, enemy drops, NPC and minigame prizes (Ocarina of
Time's frogs and Dampé's digging tour included) and dungeon rewards still never
host. No option, pool row or settings line changes: the bag is composed with no
host input, so `bagSeed`, `bagRows` and the trim and home-only counts keep their
values, and `comboSettingsHash` does not move. OoT's head (`seed`,
`settingsHash`, `placementHash`, `placedCount`) is written at OoT's general pass,
which never asks the host predicate, so it does not move either. What moves is
where the single bag places: heart pieces and boss hearts are shuffled in every
world, so every paired world, the default one included, gains hosts, and
`mmPlacementHash`, `ootFinalPlacementHash`, `coordinatorDigest`, the crossings and
the hints built from the placements can move in every seed digest.

Every digest of a filled paired world gains two lines,
`crossingsOnWorldPickupsInOoT` and `crossingsOnWorldPickupsInMM` (see the
crossing keys above), so the 13 golden files that pin one are regenerated in one
re-pin, and the new `seed-digest-world-pickups` is generated in it for the first
time, under `REQUIRE_POSITIVE` on both lines. `seed-digest-armed-caps` stops
before the fill and carries neither line; its bag has no host input, so it is not
expected to move. The re-pin commit names the fields that moved in each file. The
rows without a file of their own that compare against `seed-digest-default` (the
host-scale, MM Logic, player-path and package-path rows) follow it.
`CreationHeavyProfileBudget` turns most world-pickup shuffles of both games on, so
it creates a different world than before, and its rounds and time are measured at
the gate. `SeedDeterminism` and `MMPairedAttemptDeterminism` are self-diffs, and
`SeedPackageRoundTrip` writes both of its sides with one writer, so none of them
moves.

Three values kept by hand moved in the same re-pin. `RandoStaticHintOrder`'s
`kStaticHintTextDigest` went from `B456D406` to `3EA8F5F5`, still 17 hints; with
the opening switched off the same build reads `B456D406` again. `ComboSingleBag`'s
leg G went from `RSBSSINGLEBAGSHOPS14` to `RSBSSINGLEBAGSHOPS18`, the next seed
whose world has a crossing Majora's Mask item on a shop shelf, a Business Scrub
and a merchant, and its leg F names one fixed content of Majora's Mask again, the
Bomb Shop's third item. `OoTChestSilverPaired` pins no world, but its paired world
now puts Bombs (10) on the Treasure Chest Game's shopkeeper, which a save without
a Bomb Bag is given as a blue rupee; the row fills the vanilla item table it reads
that rupee from, which its short boot leaves empty. `GoldenSeedsRoundBudget` and
`CreationHeavyProfileBudget` pass as they were.

The residual: a world made by an earlier build of generator 8 has the same
identity as the one this build makes from the same seed and settings, and can
differ from it wherever a crossing now lands on a world pickup. The fingerprint
does not tell the two apart.

## Comparing two binaries by hand: never read a file a bare `--test` did not write

The golden rows answer one question: does *this* binary still produce the pinned
worlds? Sometimes a lane needs a different comparison — a main binary against a
branch binary under a profile no golden pins, or a sensitivity control. There is
one trap in doing that by hand, and it has already produced wrong claims (#710).

**A bare `redship --test rando-determinism` writes no digest file.** The three
digest dispatches — `rando-determinism`, `rando-armed-caps-digest` (both
`RSBS_SEED_DIGEST_OUT`) and `mm-paired-attempt` (`RSBS_ATTEMPT_DIGEST_OUT`) — write
a file only when that variable names one, and print the digest to stdout
otherwise. Only the CTest rows set it. So after a hand-run, `seed-determinism-run1.txt`,
`paired-attempt-run1.txt` and `golden-*-actual.txt` in the build directory are still
whatever the last ctest run wrote, with a plausible mtime and plausible contents.
"Compare the main binary's artifact against the branch's" then compares one stale
file with itself and reports no difference, which reads as a pass. PR #703's first
revision made two confident sensitivity claims that way; re-run, the digests were
byte-identical in every direction, including for controls that should have moved.

Since #710 a digest dispatch run with its variable unset (or empty) prints a
one-line `[digest-out] NOTICE:` that it wrote **no** file, naming the variable and
the rows that do write one — before the generation log and again as its last line.
If you see that notice, whatever file you were about to read is not from this run.

The recipes, in order of preference:

1. **Did my change move a pinned world?** Run the golden rows
   (`ctest --test-dir build-cmake -R "^Golden"` selects every one of them), never a hand
   comparison. Moving a
   world on purpose is a re-pin (above).
2. **The same seed and profile, two binaries, through the rows.** In each build
   directory run `ctest --test-dir <build> -R "^(SeedDeterminism|MMPairedAttemptDeterminism)$"`,
   then compare `<build>/seed-determinism-run1.txt` (and `paired-attempt-run1.txt`)
   across the two directories. Each row deletes its previous files before it runs
   and fails if a run wrote none, so a file that exists after a green row is that
   row's. Stage the same archive set in both build directories, so the archive set
   is not a second variable in the comparison: before #702 it moved the OoT world,
   and the golden rows still check that the two environments agree (next section).
3. **A profile no row pins (a sensitivity control, an `RSBS_DIAG_CVARS`
   experiment).** Hand-run with a path of your own that no row writes, deleted
   first, and check that it exists afterwards. From PowerShell:

   ```
   Remove-Item -ErrorAction Ignore $env:TEMP\main-probe.txt
   $env:SDL_AUDIODRIVER = 'dummy'; $env:RSBS_DISABLE_OTR_INIT = '1'
   $env:RSBS_DIAG_CVARS = 'gRandoSettings.ShuffleSongs=2'   # the SeedDeterminism profile; omit for the shipped one
   $env:RSBS_SEED_DIGEST_OUT = "$env:TEMP\main-probe.txt"
   .\build-cmake\redship.exe --test rando-determinism
   Test-Path $env:TEMP\main-probe.txt                        # must be True, or there is nothing to compare
   ```

   and the same with the other binary and another path. `RSBS_ATTEMPT_DIGEST_OUT`
   with `--test mm-paired-attempt` for the paired ladder world.

A comparison that reports **no difference** proves nothing until a control that
*must* differ (another seed, another profile) has been run the same way and did
differ. Byte-identical results in every direction, including for a control that
should have moved, is the signature of comparing a file with itself.

Two rows lock this: `DigestOutHandRun` (redship tier: the resolver's unset / empty /
set answers, the notice text, and a source check that every digest dispatch resolves
its path through one function) and `HandRunDigestHonesty` (rando tier,
`CMake/CheckHandRunDigest.cmake`: the real `rando-determinism` and
`mm-paired-attempt` dispatches run with the variable unset print the notice, leave a
planted stale file untouched and create no file; set, the file appears).

## The archive set is part of the pin

A golden pins a world **and the archive set that generated it**. The goldens are
generated **archive-free**: the port archives (`soh.o2r`, `2ship.o2r`,
`redship-oot.o2r`, `redship-mm.o2r`) and no ROM-derived `oot.o2r`/`mm.o2r`, because that is the
environment hosted CI has, and a runner can never have ROM-derived archives.

**Since #702 (2026-09-27) the ROM-mounted world is the same world**, and every
golden row checks that wherever both environments exist. Until then it was not.
With `oot.o2r` mounted, the 2,449 per-area exclude-location options (option groups
`RSG_EXCLUDES_KOKIRI_FOREST` .. `RSG_EXCLUDES_GANONS_CASTLE`) contributed
**nothing** to the settings string `Playthrough_Init` hashes; without it, all 2,449
did (3,087 folded option lines against 638, the 638 shared lines byte-equal). Since
the fill is re-seeded with `Hash(seed + settingsStr)`, that one difference moved
the whole OoT world and everything keyed on the settings fingerprint: the pinned
world was not the world a player generated.

The cause was init order, proved with a probe that logged the live exclude lists
and the group sizes at each step, same binary, same seed:

| Environment | Order | Exclude options in the groups at fold time | Lines folded | `settingsHash` |
|---|---|---|---|---|
| archive-free | `AddExcludedOptions` (fills the lists), then the harness's `CreateOptions` (copies them) | 2,449 | 3,087 | `01CBE129` |
| ROM-mounted | the SoH menu's `CreateOptions` (copies empty lists), then `AddExcludedOptions`, then the harness's `CreateOptions` (returns at once on the #340 guard; not logged, see below) | 0 (the lists held 2,449) | 638 | `4029E439` |

`CreateOptions()` builds each `RSG_EXCLUDES_*` group as a **copy** of
`mExcludeLocationsOptionsAreas[area]`, and those lists were filled only by
`Context::AddExcludedOptions()`. With a game archive mounted `InitOTRImpl` sets up
the SoH menu (`SohGui::SetupMenuElements`, gated on `hasGameArchive`), whose
randomizer page calls `CreateOptions()` before `InitOTRImpl` reaches
`AddExcludedOptions()`; without one the menu is skipped and the harness's own
`CreateOptions()` runs after the lists are full. The fix makes `CreateOptions()`
fill the lists itself before it builds the groups
(`Settings::PopulateExcludeLocationsOptions()`, the one filler, which
`AddExcludedOptions()` now calls too), so the folded option set no longer depends
on who ran first. The archive-free world did not move (all four goldens are
unchanged); the ROM-mounted world moved onto it.

The harness calls `CreateOptions()` in the ROM-mounted run too
(`Rando_HeadlessSeedTest` in `3drando/menu.cpp`, the bridge the golden dispatches
use), and it does so after `InitOTRImpl` has filled the lists. That later call
changes nothing only because of a once-guard, `if (mOptionsCreated) return;`, which
#340 (`c5c0fc25`) added to `CreateOptions()` and which the vendored upstream
`settings.cpp` (`639ea0d8`) does not have: it returns before building anything, so
the menu's empty-list copy is the one that sticks. The probe sat after that guard,
so it logged only the call that got past it, and the harness's early-returning call
does not appear in its output (the table's third step is read from the code, not
from the probe).

### What the settings fingerprint folds (decided 2026-09-27, #702)

`settingsStr` folds every `Setting`-category option of every non-subgroup option
group **including all 2,449 exclude-location options**, in both environments. The
default for this decision was upstream parity — fold what stock SoH folds — and it
departs from stock SoH's *behaviour* on purpose:

* **What stock SoH does.** Stock SoH's own boot has the same order: `SetupGuiElements`
  → `Gui::SetMenu` → `SohMenu::InitElement` → `AddMenuRandomizer` → `CreateOptions()`,
  and only then `AddExcludedOptions()` (the vendored tree's initial commit shows
  it). So a stock SoH seed hash folds **none** of the excludes. But its fold has a
  dedicated branch for exactly these groups (`i >= RSG_EXCLUDES_KOKIRI_FOREST && i <=
  RSG_EXCLUDES_GANONS_CASTLE`, reading each location's value from the context), so
  folding them is what the upstream code is written to do; the empty result is the
  same ordering accident this change removes.
* **Why fold them.** The excluded-location set is a generator input: it changes the
  pool and therefore the world. A fingerprint that leaves it out gives two different
  exclude sets the same `sharedRandoSettingsHash` and the same fill seed — the
  "digest narrower than the input set is vacuous" failure ADR 0009 decision 1's
  amendment names, and the reason the MM half's `mmProfileDigest` already folds
  `gRando.ExcludedChecks`. Omitting them would make the paired world's identity cover
  MM's excludes and not OoT's.
* **What it costs.** Nothing on the pinned side: the golden worlds were generated
  archive-free, where the excludes were already folded, so no golden moved. On the
  player side, a seed generated with ROM archives mounted before this change gives a
  different OoT world after it (see the PR's playtest note). Pre-release, saves and
  worlds may move; nothing stored in a save is recomputed from the fingerprint.

Folding 2,449 `Included` strings that are identical for every default seed adds no
discrimination for a default seed, and the fold is cheap; the value is that a seed
with exclusions gets its own fingerprint.

### How the rows use the two environments

* **A ROM-staged local `rando` run checks every golden in BOTH environments.** Each
  golden row runs its dispatch twice: once in an archive-free sandbox,
  `build-cmake/golden-archive-free/<golden-name>/` (a hard link to the binary and to
  the **port archives only**), and once in the build directory itself with
  `oot.o2r`/`mm.o2r` mounted — the archive set a player has, though not the whole of
  a player's bring-up: both runs are the headless dispatch, with the row's
  `RSBS_DISABLE_OTR_INIT=1` and the exclude and trick sets its profile names (empty
  for all but one), not the file-select Generate path, which `GoldenSeedDigestPlayerPath`
  runs in both environments instead (#982). Both digests are compared to the same golden, **and to
  each other**; a difference between the two is reported as `THE TWO ENVIRONMENTS
  GENERATED DIFFERENT WORLDS`, separately from a moved golden, because it is a
  different bug. The message names both candidate causes — #702 regressed, or
  build-directory content the sandbox does not carry (`mods/`, `assets/`) moved the
  world — and lists what the build directory's `mods/` holds. That cross-comparison is the lock on
  `settingsHash` (and every other field) being archive-independent: the same binary,
  two environments, one digest. On the unfixed code all four rows went red this way
  (`settingsHash 01CBE129 -> 4029E439` on `seed-digest-default`).

  The executable has to be in the sandbox because
  `Ship::Context::LocateFileAcrossAppDirs` searches the app-config directory (the
  cwd, in a portable build) **and the executable's own directory** before falling
  back to `./`, so moving only the working directory would still find
  `build-cmake/oot.o2r`. The port set is an **allowlist** (`soh.o2r`, `2ship.o2r`,
  `redship-oot.o2r`, `redship-mm.o2r`), so a ROM-derived archive the checker has never heard of cannot
  leak in by not being named — and because that makes a re-scan of the sandbox for
  ROM names unfailable by construction, the two checks that *can* fail are the ones
  the code makes instead: the port archives are resolved from the build directory
  **and from the binary's own directory** (they are not always the same directory)
  and a sandbox that ends up with none of them **fails**, rather than generating a
  no-archive world and blaming the fill; and `$SHIP_HOME`, the one directory the
  loader probes that the allowlist cannot control, is refused when a ROM-derived
  archive sits in it.

  **What travels into the sandbox, exhaustively:** the binary, the port archives the
  environment actually has, and `shipofharkinian.json` (so the window backend and
  every configured CVar come along). **What deliberately does not:** `mods/` — which
  since #670/#704 is resolved through the same probe list and therefore *is*
  load-bearing for the resource set — plus `assets/`, `gamecontrollerdb.txt`,
  `imgui.ini`, `Randomizer/`, `randomizer-mm/`, `Save/` and any earlier run's
  output. Dropping them is the intended reading (a hosted runner has none of them),
  but it is **not** the same claim as "the archive set is the only difference from a
  run in the build directory". The ROM-mounted run, by contrast, runs in the build
  directory as it is, `mods/` included; a tree with mods staged that changes the
  world will turn that half red, and the right reading is "mods moved the world",
  not "#702 regressed" — which is why the failure message offers both readings and
  prints the `mods/` listing rather than naming #702 alone.

  If the sandbox cannot be built, the row **fails** — it does not skip. A sandbox
  that cannot be built is a broken harness, not a false world move, and the failure
  message names both ways out (fix the reason it gives, or move `oot.o2r`/`mm.o2r`
  out of the build directory, which needs no sandbox at all — and then the row runs
  archive-free only).
* **Hosted CI runs each golden once, archive-free**, and the row's closing line says
  the ROM-mounted half did not run. The ROM half of the lock is enforced only where
  ROM archives are staged, which is the operator's local merge gate.
* **`RandoSettingsFoldExcludes`** is the direct lock on the mechanism: after a real
  generation in the build directory it asserts that each of the 32 exclude groups
  holds its area's exclude options (counted independently from the static location
  table, none zero) and that the fold read exactly that many lines from each. It was
  red on the unfixed code in a ROM-staged tree (every group held 0 of its 12-208 options,
  638 lines folded) and is green with and without the fix on CI, which cannot mount a
  ROM archive.
* **Re-pin with the port archives only — and the machinery enforces that.**
  `regen-golden-digests` **refuses** to re-pin an archive-free golden while
  `oot.o2r`/`mm.o2r` sit in the build directory, and the error names both paths to
  move. Since #702 a ROM-mounted re-pin should record the same world, but the refusal
  stays: a re-pin records one run, the one environment CI can reproduce is the one to
  record it in, and the COMPARE rows are what establish that the other environment
  agrees. **The deliberate override is its own target:**

  ```
  cmake --build build-cmake --target regen-golden-digests-rom-mounted
  ```

  It forwards `-DALLOW_ROM_ARCHIVE_REGEN=ON`, warns loudly, and pins the
  ROM-mounted world. It is a target rather than a `-D` on the build command because
  `cmake --build` does not forward `-D` to the inner `cmake -P`, and a cache entry
  would persist: somebody would set it once and every later re-pin in that tree would
  quietly pin the ROM-mounted world. For one PR this override was documented in four
  places while no caller forwarded the variable at all, so it could not be reached by
  any spelling; the checker now **fails** a REGEN caller that leaves it undefined.

## Which gate runs these rows

Two CI legs, and the answer was measured rather than reasoned about — the first
version of this machinery claimed "the Linux and Windows CI legs" while only Linux
ran them, and the correction very nearly went the other way, into a doc explaining
why Windows *could not*.

| Gate | Runs the golden rows? | How |
|---|---|---|
| Linux CI (`build-linux`) | **yes**, all of them | `ctest --label-regex '^rando$'` under `xvfb-run` |
| Windows CI (`build-windows`) | **yes**, all of them | `ctest --label-regex '^rando$'` — the whole tier, like Linux (#709) |
| Operator's local ROM-staged run | **yes**, all of them, in **both** environments | each row generates in an archive-free sandbox under `build-cmake/golden-archive-free/` AND in the build directory with `oot.o2r`/`mm.o2r` mounted, and compares both to the golden and to each other (#702) — see "The archive set is part of the pin" |
| Operator's local archive-free run | **yes**, all of them | this is how the goldens are generated and re-pinned |
| CI `digest-crossos-diff` (#1003) | compares the two legs' **produced** digests with each other | see "Platform portability" |

The golden rows carry `LABEL rando`, and for one PR the Windows job ran the `redship`
label only, so they were enforced on exactly one gate. The expectation was that
Windows *could not* run them: the `rando` rows bring up a Fast3dWindow, and a hosted
`windows-latest` runner's OpenGL was assumed to be the GDI generic 1.1
implementation. **Measured instead of assumed, and the assumption was wrong** — first
the three golden rows (3/3 in 5.4 s, run 35648094332, job 106493621321; the job then
selected them by `--tests-regex '^Golden'`), then the whole tier (#709):

| `rando` tier on `windows-latest` | Rows | ctest time | Step time |
|---|---|---|---|
| PR #723, run 36226677282, attempt 1 (job 108362021770) | 28/28 passed, 0 skipped | 46.1 s | 46 s |
| PR #723, run 36226677282, attempt 2 (job 108370383924) | 28/28 passed, 0 skipped | 68.0 s | 69 s |
| Linux leg, same PR, attempt 1 (xvfb-run) | 28/28 passed | 38.1 s | — |
| Before: Golden-only step, the three main runs of 2026-09-22 | 3/3 | — | 7-10 s |

So the Windows job runs the whole label, at a cost of about a minute of job time.

Things to keep in view rather than rediscover:

* The rows are selected **by label** on both legs. A new golden row needs no
  particular name to be enforced on Windows (it did until #709: a row not named
  `Golden...` would have run on Linux only, and configure refused such a name).
* Both legs check the **same committed bytes**, which is what makes "MSVC and GCC
  generate the same world for the same seed" a property CI re-verifies on every PR
  rather than a measurement somebody took once. See "Platform portability".
* The golden rows are enforced in a ROM-staged local run too, and more widely than
  on CI: CI's environment *is* archive-free, while the local row **constructs** an
  archive-free environment and also runs in the ROM-mounted one, which CI can never
  have. If that construction fails,
  the row **fails** — there is no skip path on any gate, so a `SKIPPED` golden row
  means somebody re-added one. The earlier version of this machinery skipped there,
  which left the enforcement of these two rows resting on a human noticing a skip
  message; the reason the skip existed (a COMPARE in a ROM-staged tree is red about a
  move that did not happen) never applied to "the sandbox could not be built".

## Platform portability

The golden is resolved as, in order:

```
tests/golden/<name>.<host-system>.txt   # Windows / Linux / Darwin
tests/golden/<name>.txt                 # portable — the normal case
```

**Measured verdict: Windows/MSVC and Linux/GCC produce byte-identical digests for
the same seed, once the archive set is held constant.** Only portable files exist.

The measurement is worth stating because it was earned the hard way. The first
goldens were generated ROM-staged on Windows and the Linux CI leg went red on both
seed rows — which looked exactly like a compiler divergence. Hiding `oot.o2r` and
`mm.o2r` and regenerating on the *same Windows machine* reproduced the Linux digest
field for field (`settingsHash` 01CBE129, `placementHash` 98F07849, the reverse
table's hash 9362087A in a field then named `foreignOoTHash`, `comboSettingsHash`
EAF43DC3, and every per-slot line), so the variable
was the archive set, not the platform. Windows and Linux agree.

**The measurement is re-taken on every PR, not remembered.** Both CI legs compare the
**same committed golden bytes** — Linux/GCC under `xvfb-run`, Windows/MSVC in its
`rando` tier step — so "MSVC and GCC produce the same world for the same
seed" is a property CI would go red about, on whichever leg diverged. That is why the
Windows step exists and why it must not be dropped: without it the property reverts to
folklore, and a golden re-pinned on one platform would silently stop saying anything
about the other. It also means a re-pin from **either** platform is fine, which is the
opposite of the rule this page briefly carried when only Linux ran the rows.

Every golden row prints its full digest before comparing (with the environment it
generated in, `work-dir` or `archive-free-sandbox`, on the same line), and **both**
jobs dump the digest artifacts in every run, pass or fail — `cat` on Linux,
`Get-Content` on Windows, each behind `if: always()` — so both platforms' worlds can
be read off their logs directly. The Windows half of that was missing for one PR
while this page claimed it: the fix and the measurement that found it are in
`.github/workflows/generate-builds.yml`.

Portability also has a mechanism behind it, which is why it was worth measuring
rather than assuming. The fill's randomness is `ShipUtils::next32` — a PCG-style
`state = state * 6364136223846793005 + 11634580027462260723` with an integer
xorshift and `std::rotr` — drawn through `ShipUtils::Random`'s rejection loop. No
`std::shuffle`, no `std::uniform_int_distribution`, no floating point in the draw
path; all three are implementation-defined and would differ between libstdc++ and
MSVC's STL. Ordered containers (`std::map`, `std::set`) and fixed enum ranges carry
the iteration order the digests fold.

**The two legs' produced digests are also diffed against each other (#1003).**
Checking both legs against one committed file proves they agree only on what a
committed golden pins. Each test job therefore uploads the digest files its tiers
wrote, as an artifact named `determinism-digests-linux` or
`determinism-digests-windows`:

* the golden rows' `golden-*-actual.txt`;
* the self-diff rows' `seed-determinism-run1.txt` and `paired-attempt-run1.txt`;
* the rando rows `RandoStaticHintOrder`'s and `RandoShopCrossingsMM`'s
  `rsbs_static_hint_order_digest.txt` and `rsbs_shop_crossings_digest.txt`.

The list is not a glob (#1692): each of these rows declares its file with
`OUTPUTS crossos=<file>` on its `redship_add_test` line, and
`CMake/CheckRowOutputs.cmake` copies exactly the declared files and fails the
build job, naming the row, when one is missing or empty. A leg can therefore no
longer upload a thinner set than the other without going red itself. Since every
rando row runs in its own home (`<build>/rsbs-rows/<row>`), the two rows that used
to write their digest relative to their working directory write it to
`RSBS_ROW_OUTPUT_DIR` (the build directory) instead, through
`TestHome_RowOutputPath` (`src/common/test_home.h`).

The `digest-crossos-diff` job (`.github/scripts/diff-crossos-digests.py`)
downloads both artifacts. It fails when any file differs field by field (CR
stripped) or exists on one leg only, and it reports each moved field by name.

This covers worlds no golden pins. It also answers the question a world-moving
PR raises: when both legs are red against the old golden, do they agree on the
new world? If they do, a re-pin from either platform is valid for the other. The
job runs even when a leg is red, and is skipped only when a leg never ran, as on
a docs-only PR, where generate-builds' `docs-only` job skips both build legs. It
is not a required check, so a docs-only PR is unaffected.

**A per-platform golden may be added only when a platform difference has been
measured, and this page must then say which field differs and why.** Adding one to
make a row go green would convert a real finding — *the same seed gives two
players different worlds* — into a silenced test.

## The host-scale variant (#950)

`GoldenSeedDigestDefaultHostScale300` runs the `seed-digest-default` dispatch with
`RSBS_GENBUDGET_HOST_SCALE=300` (the slowest host the progress overlay models) and
compares against the same `seed-digest-default.txt`. Since #950 the creation budget
counts fill rounds and no host input reaches generation, so the digest must not
move. The row sits outside `REDSHIP_GOLDEN_DIGESTS` on purpose: the re-pin loop
regenerates every table row, and a variant that re-pinned the default golden from
a pinned-scale run could hide the very leak it checks. It passes
`-DRUN_TAG=seed-digest-default-host-scale-300` to `CheckGoldenDigest.cmake` so its
digest files and sandbox never collide with `GoldenSeedDigestDefault`'s under
`ctest -j`. The dispatch refuses to run if the requested scale did not take.

## The MM Logic variant (#1367)

`GoldenSeedDigestMMNearlyNoLogic` runs the `seed-digest-default` dispatch with
`RSBS_DIAG_CVARS=gRando.Options.RO_LOGIC=2` (MM's own Logic row at Nearly No
Logic) and compares against `seed-digest-default.txt`. From #982 until #1367 the
paired profile honoured an explicit MM Logic, and this row pinned its own world in
`seed-digest-mm-nearly-no-logic.txt`. Since #1367 a paired world's MM Logic derives
from [Both Games] Logic (Glitchless under the proving rungs, All Locations by
default since #1367 R5; No Logic under No Logic), so the key must not reach the
world and the digest must equal the default's exactly. Like the host-scale variant
it sits outside `REDSHIP_GOLDEN_DIGESTS` and passes
`-DRUN_TAG=seed-digest-mm-nearly-no-logic`. The old file, read by no row since
#1367, is deleted (#1367 R5), and the No Logic golden it left owed is
`seed-digest-no-logic` (`gCombo.Rando.Logic=1`), in the table with
`seed-digest-beatable-only`.

`GoldenSeedsRoundBudget` (rando tier) creates each golden seed again under the
shipped round budget and requires it on its pinned ladder attempt, with its
`bagSeed`, `bagRounds` and `mmPairedAttempt` equal to the golden's when the file
is in the tree and its frozen item rules equal to the ones its profile names
(#978), and prints how much of the budget each one uses.

## Adding a golden

Add one line to `REDSHIP_GOLDEN_DIGESTS` in `CMake/SingleExecutable.cmake`. The
format is **six** pipe-separated fields, and an optional seventh:

```
<ctest-name>|<golden-name>|<dispatch>|<digest-env-var>|<archive-free-only>|<extra-env>[|<require-positive>]
```

`<require-positive>` (#1600 step 7) names digest fields, separated by `,`, that
must be present and a positive count in the generated digest. `CheckGoldenDigest`
checks it as `REQUIRE_POSITIVE`, on the archive-free digest, before the comparison
and before a re-pin writes, so a golden whose point is that something happened
cannot be pinned from a world where it did not. A row without it ends at the sixth
field (a line ending in `|` splits to six fields); all three consumers read the
seventh only when the line has one.

`<extra-env>` holds one or more `VAR=value` assignments, separated by `^` (#982). It
can never contain `;`, because the line is split into a CMake list on `|`. Commas
inside a value, as in `RSBS_DIAG_CVARS` and the exclude lists, are fine.

`<archive-free-only>` is `ON` when the golden is pinned archive-free and the row must
prove the ROM-mounted world agrees (every golden today). The field kept its name from
when the two worlds differed (#702). What `ON` does, exactly, when
`oot.o2r`/`mm.o2r` are present in the build directory:

* the **CTest row** builds an archive-free sandbox under
  `<build>/golden-archive-free/<golden-name>/` — a hard link to the binary, the port
  archives, `shipofharkinian.json` — and runs its dispatch *there*, then runs it
  again in the build directory with the ROM archives mounted, and compares both
  digests to the golden and to each other. If that sandbox cannot be built the row
  **fails**; it never skips. (`ON` used to mean "skip in a ROM-staged tree", then
  "run in the sandbox only"; each old meaning outlived its code in this paragraph for
  a PR, in the one section a future golden-adder reads to learn what the field does.)
* the **re-pin targets refuse**: `regen-golden-digests` stops with an error naming
  `oot.o2r` and `mm.o2r`, and only `regen-golden-digests-rom-mounted` (which forwards
  `-DALLOW_ROM_ARCHIVE_REGEN=ON`) will pin the ROM-mounted world.

Both behaviours are described in "The archive set is part of the pin". With `OFF` the
row runs once, in the build directory, whatever is mounted there, and nothing compares
the two environments; there is no golden that wants that today. Its closing line
says which case it was: "ran ROM-mounted only and nothing compared the two
environments" when `oot.o2r`/`mm.o2r` were present, "the ROM-mounted half of this row
did not run" when they were not. A five-field line aborts configure at `list(GET _golden_fields 5 ...)` with
`list index: 5 out of range`; all three consumers — the CTest loop and the two re-pin
targets — read all six.

**The row's name is free.** The `LABEL rando` the loop applies gets it run on both CI
legs and locally (see "Which gate runs these rows"). Naming it `Golden...` is still
the convention, but since #709 nothing selects on the name, and configure no longer
refuses another one.

Then run the regen target and commit the new file. The dispatch must write its
digest to the named environment variable's path and must emit one `key=value` per
line; free text cannot be diffed field by field and the checker refuses it.

## The package path (#1044)

Since #1044 the paired world is completed when the player presses Generate and
written as a seed package (`Randomizer/<seed name>-<fingerprint>.rsbs-seed.zip`,
src/common/seed_package.h), which file creation binds. The package carries this
document's digest of its own world as `digest.txt` (and in `identity.json`'s entry
table): the head is `Rando_HeadlessWriteDeterminismHead` over OoT's world at its
general pass, the rest is `WritePairedHalfDigest` with MM's finished half in view,
the player-path row's writers and sources.

`GoldenSeedDigestPackagePath` checks that a package is the pinned world. It runs
two processes through `CheckGoldenDigest.cmake`'s `PRE_DISPATCH`:

1. `--test seed-package-golden-write`: the player's Generate (the full OTR
   bring-up, the worker thread, then the file select's tick, which completes the
   world and writes the package), exported to
   `golden-seed-digest-default-package-path-actual.rsbs-seed.zip` beside the
   digest.
2. `--test seed-package-golden-create`: a process that never generated loads that
   package off disk, creates file 0 from it, and writes the digest: the
   generation's own lines (the identity head and the single bag's run, which
   describe how the world was made) from the package's `digest.txt`, and every
   world line (MM's world, OoT's final world, the content, every crossing)
   recomputed from the created file. It also requires the recomputed digest to
   equal the package's own.

It requires `seed-digest-default`, and sits outside `REDSHIP_GOLDEN_DIGESTS` for
the player-path row's reason: a difference is a finding about the package path,
never a world to re-pin. `SeedPackageRoundTrip` is its two-process twin over the
whole world (identity and records, OoT's placement and content, the crossings,
MM's half byte for byte, the spoiler's bytes) rather than the digest's fields.

A package is not compared byte for byte across platforms (deflate's output depends
on the zlib build); its entries are.
