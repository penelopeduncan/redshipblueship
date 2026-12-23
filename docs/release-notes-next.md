# Release notes: next release (draft)

**Status:** draft, not released. There is no tag yet, and a build from `main` still reads `v0.5.3-alpha` in its
window title until the release candidate changes `src/common/rsbs_version.h`.
**Version:** not decided. A `z` bump under [`VERSIONING.md`](VERSIONING.md) would be `v0.5.4-alpha`, codename
"Ellen Echo". Saves stay save format 6; seeds come from generator 8.
**Last release:** `v0.5.3-alpha` ("Ellen Delta"), tagged 2026-11-20. Its notes follow this section.
**Covers:** everything merged after `v0.5.3-alpha`. Numbers in parentheses are issues of this project.

## Since v0.5.3-alpha

### Read this first

- **Seeds come from generator 8.** A seed package exported by `v0.5.3-alpha` is refused ("Seed package from another
  generator"), so generate the seed again. Expect a different world from the same seed and settings, also with the
  default settings: many more places can hold an item of the other game, the logic of both games is corrected, and an
  Ice Trap Percent of 0 no longer uses up random numbers (issues #1600, #1917, #1749 and #1746; see Cross-game
  randomizer, Ocarina of Time randomizer and Majora's Mask randomizer below). A file you have already made keeps its
  world. The save format is still 6, but see the point after next before you save an older file in this version.
- **New paired files no longer share bombs by default** (issue #1702). Two new rows, Shared Bomb Bags and Shared
  Bombchu, decide whether the two games share their Bomb Bags, bombs and bombchus, and both are off by default, as in
  OoTMM. Every paired file before this version shared all three, and a file created before this version keeps sharing
  them. A new file created with the rows off gives each game its own, and Majora's Mask then loses its own bombs and
  bombchus at the Song of Time unless Keep Items on Cycle Reset is on, as in the original game and in OoTMM. To keep
  the old sharing, tick both rows before you create the file. See Cross-game randomizer below.
- **Once this version writes a file, `v0.5.3-alpha` refuses it** (issue #1702). The save format is still 6, and files
  from `v0.5.1-alpha`, `v0.5.2-alpha` and `v0.5.3-alpha` open in this version as before. But the first time this version
  writes the file, it marks the file as written by a newer build. That is any save in either game (an autosave, an owl
  save or a Song of Time save included), a crossing between the two games, or quitting to the title from Ocarina of
  Time's game-over screen. Those three versions then refuse the file ("Refused: File made by another build"). The file
  is not damaged and opens in this version, so do not erase it in the older one. There is no way back to an older
  version for that file: copy `Save/` first if you may go back. Opening a file does not mark it by itself. Builds of
  `main` from before this release refuse files in the same way. One that lacks any of the changes this version makes to
  what a file records refuses any file this version has written. Those changes include the new randomizer options of both
  games, Majora's Mask's corrected logic, the shared Bombchu Bag, the Thieves' Hideout as a place in hints and the list
  of items still on their way.
- **If this version then says "Cross-game record is missing" for a file you tried in an older version**, the file is
  not lost. An older version that refuses a file also renames its cross-game save in `Save/`: `redship_slot0.redsave`
  (file 1; `slot1` is file 2 and `slot2` file 3) gets a name ending in `.refused-version.bak` or
  `.refused-tiersize.bak`. Rename it back to its old name, or put back your copy of `Save/`, and the file opens here
  again.
- **Ocarina of Time's tricks are now saved by name: clear them before you go back to an older version** (issue #1749).
  Once you change any trick on Randomizer > Tricks/Glitches in this version, your settings, and any preset you then save
  with them, hold trick names that `v0.5.3-alpha` and older cannot read. Those versions crash when you open that page or
  apply such a preset, and they generate no seed. Before you go back to one, press Disable All on that page in this
  version. To share such a preset with somebody who plays one, apply it, press Disable All and save the preset again.
  See Ocarina of Time randomizer below.
- **Majora's Mask's pause menu now offers a save.** Pause Menu Save is on by default (issue #1728): wherever a save is
  allowed, B in Majora's Mask's pause menu now opens the save prompt instead of closing the menu, and START closes the
  menu. If you never changed the option, it is now on. If you ticked it on and then off again, it stays off. See Options
  and quality of life below.

### Ocarina of Time randomizer

- **Shuffle Jabber Nuts: the carpet salesman's bombchus wait for the Hylian Jabber Nut** (issue #1798). Logic counted
  the carpet salesman in the Haunted Wasteland as a way to restock bombchus as soon as you could reach him and pay
  his price. Every sale starts with a conversation, and the game refuses that conversation without the Hylian Jabber
  Nut. Logic now asks for the nut there, as the salesman's own check already did.
- **Shuffle Jabber Nuts: handing over an adult trade item needs no Jabber Nut, and that is now tested** (issue
  #1798). A missing Jabber Nut stops Link starting a conversation with A. It does not stop him showing an item from
  a C button, so a trade item can be handed over to someone he cannot talk to yet: for the sleeping Talon in
  Kakariko, stand close to him and use the Pocket Cucco from its C button. Logic and the check tracker already
  counted the hand-overs this way, as Ship of Harkinian does. Getting the Pocket Egg from Anju is a conversation and
  still needs the Hylian Jabber Nut. This comes from reading the game's code, not from a playtest.
- **Shuffle Jabber Nuts: the Zora of the Diving Minigame waits for the Zora Jabber Nut** (issue #1800). The Zora who
  runs the diving game in Zora's Domain talked to Link without the nut, unlike the other Zoras. Logic already asked
  for the nut at his check.
- **Epona has to be won again when Skip Epona Race is off** (issue #1917), from Ship of Harkinian. With the option off,
  the default, a check that gave Link Epona's Song in Ocarina of Time also marked Epona as won, so you could call her
  without racing Ingo. Now she comes only after the race, as the option says.
- **Shuffle Grab: Talon's chickens wait for the Power Bracelet** (issue #1800). While Link lacks the ability to
  grab, Talon's game at Lon Lon Ranch no longer counts a super cucco as found. Logic already asked for the Power
  Bracelet at that check (Talons Chickens). This line and the one above are the two parts of Ship of Harkinian's
  commit `63597ec63` that an earlier port had left out. Nobody has played Talon's game without the bracelet yet.
- **Trick tooltip corrected: Lost Woods Adult GS with Hookshot** (issue #1790). The tooltip said that killing the
  Skulltula above the Deku Theater (the check LW GS Above Theater) and taking its token with the Longshot was in default
  logic. It is not: without the Magic Bean, logic asks for this trick with the Longshot as well as with the Hookshot.
  The tooltip now says what the trick allows. Logic did not change.
- **Locations page: Master Quest checks can be excluded under Selection Only** (issue #1733). With MQ Dungeon Setting on
  Selection Only, the Locations page (Randomizer > Locations) hid every Master Quest check. None of them could be
  excluded, and seed generation dropped any that were already on the excluded list. They are now listed, and an
  exclusion is kept. Under Selection Only the page lists both the vanilla and the Master Quest checks of every dungeon,
  whichever quest each dungeon is set to. With the setting on None, Set Number or Random the page lists what it listed
  before. The page also follows a change of MQ Dungeon Setting or MQ Dungeon Count at once. This comes from Ship of
  Harkinian. Tests check which checks count as visible; no test draws the page or generates a seed with such an
  exclusion.
- **Locations page: the filter covers both columns, and whole groups of checks can be moved** (issue #1733). The filter
  box now sits above the two columns and filters the Excluded column as well as the Included one. Each column has
  Collapse All and Open All buttons for its areas. Exclude Visible moves every check that the Included column lists at
  that moment to the excluded list, and Include Visible moves every check that the Excluded column lists back. A check
  in a collapsed area, or one the filter hides, is not moved. With an empty filter and every area open, Exclude Visible
  excludes every check on the page in one click, without asking first. This comes from Ship of Harkinian. Nobody has
  pressed the new buttons in a running game.
- **Logic corrected in three places** (issue #1917), from Ship of Harkinian. The first two can move any new Ocarina of
  Time world; before them, a seed could ask for something you could not do.
  - Ganon's Tower: the trials' barrier is now asked for on the stairs up the tower. Logic used to ask for it at the door
    between the castle and the tower, so arriving inside the tower's entryway by another way (with shuffled entrances)
    walked past it.
  - Shadow Trial: crossing with the Longshot from the torch to the platform with the Golden Gauntlets chest now needs
    fire as well. The other ways to that platform are unchanged.
  - Thieves' Hideout: the double cell no longer counts as having an exit to the outskirts of Gerudo's Fortress. The game
    has no such door.
  - A file made before this change keeps its world, but its check tracker follows the corrected logic.
- **Bombchus packs are junk when you play with a Bombchu Bag** (issue #1736), from Ship of Harkinian. With Bombchu Bag
  on Single Bag or Progressive Bags, a pack of Bombchus opens nothing in logic, so it is now treated as junk. The
  Standard and Advanced presets set a Single Bag, and Hell Mode sets Progressive Bags.
  - With Bombchu Drops on (the default), packs of 5 and 10 are also among the items that fill junk spots.
  - In a paired world, such a pack stays in Ocarina of Time and no longer crosses into Majora's Mask.
  - In a file made before this change, an Ocarina of Time pack that comes from Majora's Mask before you have the bag
    gives a Blue Rupee, unless the two games share their Bombchus.
  - A pack of 20 is now drawn as a Bombchu, no longer as a Bombchu Bag.
- **New option: Swordless Epona Items** (issue #1736), from Ship of Harkinian. A checkbox on Randomizer > Logic/Access,
  after Slingshot/Bow Can Break Beehives; off by default. With it on, Link can use the items on his C buttons while he
  rides Epona without a sword, which is a glitch of the original game. With it off, the randomizer blocks that, as
  before. It changes no world. Nobody has ridden Epona without a sword with it on yet.
- **The spoiler log's playthrough no longer leans on items past the goal** (issue #1736), from Ship of Harkinian. In an
  Ocarina of Time world made without Majora's Mask, the playthrough could leave out a needed item because a copy that
  you reach only after the win condition stood in for it. Only that list in the spoiler log changes: the items, prices
  and hints of a world stay the same. Paired worlds do not use this code.
- **Hint Clarity now applies to items** (issue #1746), from Ship of Harkinian. Ocarina of Time's hints used to name
  items exactly, whatever you chose for Hint Clarity on Randomizer > Hints/Traps; only the places followed it. In a
  world made by this version, the items follow it too: the Kokiri Sword is "the Kokiri Sword" on Clear (the default), "a
  sword" on Ambiguous, and on Obscure one of its vague names, such as "a butter knife".
  - The same goes for what a Business Scrub, the bean salesman, Medigoron, Granny and the carpet salesman offer, and for
    the rewards in the House of Skulltula. Shop shelves keep the plain item names. With Gossip Stone Hints on No Hints,
    the Hint Clarity row is hidden, but these people still follow its last value.
  - A merchant outside a shop whose item is hidden now offers "a Mysterious Item"; the "a" was missing.
  - On Ambiguous, a hint used to call a disguised ice trap an "Ice Trap". On Ambiguous and Obscure, the trap now gets
    the vague name of the item it looks like.
  - A Majora's Mask item at an Ocarina of Time check is still named exactly, in English. The Blast Mask, Stone Mask and
    Song of Soaring that Ocarina of Time holds as its own items follow Hint Clarity like any other item.
  - Ocarina of Time files from before this version keep naming items as they did.
- **The Thieves' Hideout is its own place in hints** (issue #1749), from Ship of Harkinian. A hint about a check in the
  hideout now says "the Thieves' Hideout" instead of "Gerudo's Fortress", in both games. Way of the Hero and foolish
  hints treat the two as separate places. Files from before this version keep the old way.
  - In French, "le Repaire des Voleurs" used to mean the whole fortress. It is now the hideout, and the fortress is "la
    Forteresse Gerudo", also in older files.
- **Ice traps in disguise use the right article** (issue #1749), from Ship of Harkinian. In a world made by this
  version, with Hint Clarity on Clear, hints, the merchants who talk to you and the House of Skulltula give a disguised
  ice trap its own article: "an Ordon Shield", "the Gilded Sword". Each false name has one in English, French and
  German, or none where the name takes none ("One Ruby"). Shop shelves still show the name alone.
- **New option: Link's Pocket Reward Type** (issue #1749), from Ship of Harkinian. On Randomizer > Starting Items, below
  Link's Pocket: choose which dungeon reward Link starts with: any of the nine (Dungeon Reward, the default), one of the
  three Spiritual Stones (Stone) or one of the six Medallions (Medallion). The row is there when Shuffle Dungeon Rewards
  is on End of Dungeons, or when Link's Pocket is on Dungeon Reward and Shuffle Dungeon Rewards is not on Vanilla.
- **Two new tricks** (issue #1749), from Ship of Harkinian. Both are on Randomizer > Tricks/Glitches and off by default.
  - Dodongo's Cavern Alcove GS from Below with Longshot: adult Link takes the Gold Skulltula in the alcove with the
    Longshot from the bottom of the staircase room, without lowering the stairs. Only for the original Dodongo's Cavern,
    not Master Quest.
  - Gerudo Valley Bridge with only Hookshot: an adult crosses the broken bridge with the Hookshot alone. Item Extension
    used to allow this; it no longer does, so turn the new trick on if you want it.
- **Logic with Ignore Visible Collision and Flawed Boulder Collision** (issue #1749), from Ship of Harkinian.
  - With Ignore Visible Collision on, logic knows three more ways through Master Quest dungeons: the box cage in the
    Fire Temple's maze with the bow, slingshot or boomerang; the Gold Skulltula after the wind in the Shadow Temple
    without explosives; and the stairs of Dodongo's Cavern with the Hookshot.
  - With it off, logic no longer expects you to climb back from the Stone Umbrella to the huge pit in the Shadow Temple.
  - With Flawed Boulder Collision on, the lower Lizalfos room of Master Quest Dodongo's Cavern opens with a shot at the
    eye target through the boulders.
- **Ice Trap Percent 0 means none** (issue #1746), from Ship of Harkinian. At 0, the default, the randomizer still
  rolled the dice for every junk item and never replaced one. It no longer rolls. No trap appears or disappears by this,
  but every world made from the same seed comes out differently.
- **Names that changed** (issues #1749 and #1917), from Ship of Harkinian. Your settings and presets follow them.
  - Sleeping Waterfall is now Sleepless Waterfall, both as a randomizer option and in Play Zelda's Lullaby to Open
    Sleepless Waterfall (Enhancements). If you go back to an older version, set both again there, and again when you
    return to this one.
  - The last choice of Shuffle Grass is now All Grass; it was All Grass/Bushes.
  - The fairies at three gossip stones in grottos now have Grotto in their names, as the stones already had in hints: KF
    Storms Grotto, HF Near Market Grotto and HF Southeast Grotto, each with a Gossip Stone Fairy and a Gossip Stone Big
    Fairy.
  - Six item names are corrected in French: the three magic arrows, the Magic Bean, Double Defense and Greg.
- **The Hell Mode preset shuffles more** (issue #1749), from Ship of Harkinian. It now also turns on Shuffle Trees,
  Shuffle Bushes, Shuffle Bean Souls, Shuffle Climb, Shuffle Crawl, Shuffle Grab, Shuffle Jabber Nuts and Shuffle Open
  Chest. It shuffles and mixes the entrances of the Thieves' Hideout, and shuffles the entrance of Ganon's Tower. Its
  trials are locked by their medallions, its Bombchu Bag is on Progressive Bags, and it no longer skips Epona's race.
- **Small text fixes** (issue #1749), from Ship of Harkinian. A hint says "Hyrule Field" where it said "Hyrle Field";
  the two sun fairies of the Spirit Temple have hint texts of their own; and Malon's question before the Obstacle Course
  has no empty line any more.
- **French and German notifications name silver rupees** (issue #1949). In a randomizer file, an item given without its
  get-item animation shows a notification such as "Vous obtenez: ..." or "Du erhältst: ...". The 22 silver rupee items
  of Shuffle Silver Rupees have no French or German name, and in those two languages the notification read "Vous
  obtenez: TranslateThis" or "Du erhältst: TranslateThis". It now gives their English name, for example "Shadow Silver:
  Blades". Silver rupees come without the animation only with Skip Get Item Animations (Randomizer > General) on All
  Items; on Junk Items, the default, they show it. A test checks the notification's name for all 22 in both languages;
  nobody has seen it in a running game.
- **Merchants, the Treasure Chest Game and ice traps** (issues #1749, #1917), from Ship of Harkinian.
  - The bean salesman's last Magic Bean now costs the 99 rupees his text names; before, he asked for 100. His German and
    French Yes/No boxes for it work now.
  - With Shuffle Chest Minigame on, the Treasure Chest Game's shopkeeper keeps selling his item if you reach the last
    room before you have paid him. Before, he refused to talk there until you left the shop.
  - The carpet salesman no longer opens an empty text box once you have bought his shuffled item; he makes his usual
    Bombchu offer.
  - An ice trap sold by a merchant, a scrub or a shop shelf is written in the colour of the item it pretends to be;
    before, it was always green. With a GS Hint on (Randomizer > Hints/Traps), a cursed man in the House of Skulltula
    whose reward is an ice trap now offers the item it pretends to be; before, he named the Ice Trap.
  - With Skip Get Item Animations on Junk Items (the default), a second bottle, and a Bombchu Bag found when you already
    have Bombchus, now skip the animation too.
  - The Boomerang, the Lens of Truth, the Megaton Hammer, the Fire, Ice and Light Arrows, Din's Fire, Farore's Wind and
    Nayru's Love (with Roc's Feather off) counted as yours as soon as anything at all sat in their place among Link's
    items. That happens when something else is put there, for example a bottle placed in Din's Fire's spot with the Save
    Editor (Dev Tools > Save Editor). A shop shelf under Shop Shuffle then refused to sell you Din's Fire, and other
    checks holding it gave a Blue Rupee. Now only the item itself in its spot counts. With something else in the
    ocarina's or the hookshot's spot, a Progressive Ocarina or Progressive Hookshot now gives the Fairy Ocarina or the
    Hookshot, where a check gave a Blue Rupee and a shop refused it. A test checks every one of these items without a
    running game; nobody has tried it in play.
- **Lake Hylia's water switch works faster** (issue #1749), from Ship of Harkinian. In a randomizer file, the water now
  rises and falls about seven times as fast when adult Link uses the switch: in about 5 seconds instead of about 35. The
  water's rise after the Water Temple keeps its usual speed.
- **Lake Hylia has a second water switch, and the lake keeps its level** (issue #1747), from Ship of Harkinian. In a
  randomizer file, adult Link now finds a second switch on the fishing island. Once you have used the Water Temple's
  blue warp, either switch lowers or raises the lake. The lake stays as you set it when you leave, save and reload, or
  cross to Majora's Mask; until now leaving always raised it again. The floating lock of the Water Temple follows the
  water, and the minimap changes as soon as you press a switch.
- **Triforce Hunt: the credits wait for the items still to come** (issue #1749), from Ship of Harkinian. With Triforce
  Hunt on Win (Randomizer > Logic/Access, under Win Condition; Off by default), the piece that completes the hunt no
  longer starts the credits at once. When several checks are collected at the same moment, their items are given one
  after another; the game now gives every item still waiting behind the last piece, then saves, shows "Game autosaved"
  and goes to the credits. In `v0.5.3-alpha` it saved and went to the credits straight after the last piece, so the
  items still waiting were never given and the autosave was written without them. Gameplay Stats now records the end of
  the hunt at that later moment. If the file is saved during that wait and loaded later, the credits play right after it
  loads.
  - In a paired file whose goal is Triforce Hunt (Randomizer > Cross-Game), the same holds when the piece that completes
    the hunt is found in Ocarina of Time. Until the last waiting item has been given, the Happy Mask Shop door puts Link
    back outside and F10 does nothing, so you cannot leave for Majora's Mask before the credits. This does not hold back
    leaving Majora's Mask.
  - Tests drive the wait, the save and the refusals without a running game; nobody has finished a hunt with this version
    yet.
- **Eight trick names reworded** (issue #1746), from Ship of Harkinian. On Randomizer > Tricks/Glitches, seven tricks
  now say "Jumpslash" where they said "Jump Slash" (Kakariko Tower GS with Jumpslash, for example), and "Dodongo's
  Cavern Dodongo without Bombchus" is now "Dodongo's Cavern Dodongo with Only Bombchus". Several tooltips say
  "jumpslash" too, and Hard Ground Jumps has a new, shorter tooltip (it is a Glitch trick, so you see it only with the
  Glitch tag switched on). No logic changed, and tricks you had enabled stay enabled. In the Filter box, "jump slash" no
  longer finds the seven; "jumpslash" does. Majora's Mask's trick list still says "Jump Slash". A solo Ocarina of Time
  spoiler log from an older version that names one of the eight by its old name still loads, with that trick off and no
  message.
- **Tricks are saved by name** (issue #1749), from Ship of Harkinian. The settings file used to keep your tricks on
  Randomizer > Tricks/Glitches as numbers that depend on the order of the trick list, so a trick added in a later
  version would have turned your choices into other tricks. They are now kept as short names. Numbers from older
  versions are still read as the tricks they meant, and the list is rewritten the first time you change a trick. No
  world changes.
  - Older versions cannot read the names; see Read this first.
  - Hammer Through Collision, a trick of `v0.4.4-alpha` and older that has done nothing since `v0.5.0-alpha`, is not
    carried over. Turn on Ignore Visible Collision if you want that logic.
- **A hand-edited list of excluded locations, tricks or glitches no longer crashes the game** (issue #1819). The Ocarina
  of Time randomizer keeps three lists in `shipofharkinian.json` (under `gRandoSettings`), with commas between the
  entries: `ExcludedLocations` and `EnabledGlitches` hold numbers, and `EnabledTricks` holds trick names or the numbers
  of older versions (the point above). The menu writes the locations and tricks lists cleanly and never writes the
  glitches list, so this only concerns a settings or preset file edited by hand, or one written by a build whose ids
  differ. In such a list, `v0.5.3-alpha` took numbers only: an entry that did not begin with one (a word, for example),
  a number too large to store or, for tricks and glitches, an empty entry (two commas in a row) crashed RedShipBlueShip
  as soon as Randomizer > Locations or Randomizer > Tricks/Glitches was first drawn, or a preset holding such a list was
  applied. In `v0.5.3-alpha` an empty entry was enough on the Locations page too. A bad entry in the locations or tricks
  list also made Generate Randomizer fail with no seed and no message outside the log. Such an entry is now skipped and
  the rest of the list applies; a warning goes to the log, except for an empty entry. Numbers are also read more
  strictly: `12abc` and `+12` used to be read as 12 and are now skipped, and an id this build does not have is skipped
  instead of being passed on to generation. Reading a list does not change your settings file, but the skipped entries
  are dropped from it the next time you change that list on the Locations or Tricks/Glitches page. A new test feeds
  malformed lists to all three readers (for the Tricks/Glitches page it checks only that nothing throws); nobody has
  tried it with a real settings file.
- **Shorter check names for the grass of three areas and one Skulltula** (issue #1746), from Ship of Harkinian. The
  spoiler log and the Locations page named these checks with their area twice, as in "Market Market Grass 1" and "LH
  LH Grass 1". They are now Market Grass 1 to 8, Graveyard Grass 1 to 12, LH Grass 1 to 36, LH Child Grass 1 to 4, LH
  Warp Pad Grass 1 and 2, and Market GS Guard House. No placement, price or setting changes. Two things stop working
  with older files, as accepted for this change:
  - An Ocarina of Time spoiler log written by an older version no longer loads, because every such log names the Gold
    Skulltula in the Market's guard house by its old name. The Plandomizer shows "Invalid Spoiler Log Format" for one.
  - A save made by an older version still loads, but a saved hint in it that names one of the renamed checks loads
    disabled.
- **Saving in Ocarina of Time no longer loses a shuffled item that is still on its way** (issue #1993). While Link
  carries something or rides Epona, the item of a place he touches waits until his hands are free. That can happen with
  a Piece of Heart, a small key, a boss Heart Container, a Gold Skulltula token, a freestanding rupee or heart, a fairy,
  a silver rupee, or grass that Epona cuts. Saving in that moment recorded the place as taken but not the item, so after
  loading the file the item was gone for good. `v0.5.3-alpha` has this fault too.
  - If you save from the pause menu or after a game over while an item waits, nothing is saved and a notice says "Save
    held: an item is still on its way". Put down what Link carries, or get off Epona, take the item and save again.
  - The autosave tries again later. If you quit the game while an item waits, that moment is not saved either: your last
    save stands. In it the place is open again, or, if you had crossed between the games with the item still waiting,
    you get the item after you load the file.
  - If you cross to Majora's Mask while an item waits, the file remembers the item. You get it when you are back in
    Ocarina of Time. If you save in Majora's Mask and quit first, you get it in Ocarina of Time after you load the file.
    The saved file gains a short list for this, so a build of `main` from before this change refuses a file this version
    has saved ("File made by another build") and a seed package it exports ("Seed package from a newer build").
  - An item of Majora's Mask lying in Ocarina of Time was never lost this way.
  - A file that has already lost an item does not get it back. All this comes from reading the code and from tests, not
    from a playtest.

### Cross-game randomizer

- **World pickups can hold the other game's items** (issue #1600), as in OoTMM. Until this version an item of the other
  game could be in a chest, on a shop shelf, with a merchant, on a song check and in a few other places. Now it can also
  be in almost everything else a shuffle adds to the world. There is no new option: a place takes part when the Crossing
  Direction lets items into its game and the place is shuffled.
  - Always shuffled, so this is new with the default settings too: Pieces of Heart lying in the open and boss Heart
    Containers in both games, and in Ocarina of Time the small keys lying in the open (unless Small Key Shuffle is
    Vanilla).
  - In both games, each with its own shuffle on: pots, grass, crates, trees, beehives, wonder items, freestanding items,
    butterflies, cows and Gold Skulltula tokens. Where a shuffle covers only the dungeons or only the overworld, only
    those places take part.
  - In Majora's Mask also barrels, snowballs, owl statues and frogs, each with its shuffle on, and the stray fairies
    outside chests when Dungeon Freestanding Fairies is not Vanilla (the Clock Town fairy only with Anywhere).
  - In Ocarina of Time also rocks, boulders, bushes, icicles, red ice and the fairies of fountains, gossip stones, beans
    and fairy spots, each with its shuffle on; the Gerudo Fortress keys when Gerudo Fortress Keys is not Vanilla (with
    Fortress Carpenters on Fast only the first one, on Free none); and the fish in grottos and Zora's Domain when
    Fishsanity is Shuffle Overworld Fish or Shuffle Both.
  - Still never: silver rupees, the Treasure Chest Game's chests other than its prize, the fishing pond, the drops that
    Majora's Mask's Shuffle Enemy Drops adds, rewards that a character or a minigame hands over (Ocarina of Time's frogs
    and Dampé's digging tour included) and dungeon rewards.
  - The more of these shuffles are on, the more items cross between the games. With the pot and grass shuffles on, most
    crossed items are in pots, grass and the like, because there are far more of those than chests. The same seed and
    settings give a different world than in an older version, also with the default settings.
  - The item lies in the world as its own model, taken from the game it belongs to. When that model cannot be drawn, you
    see the same stand-in as in the shops. In Ocarina of Time, Mysterious Shuffle still shows the mystery item, as for
    every pickup.
  - Picking it up plays the full get-item scene and names the game it belongs to. In Majora's Mask, Skip Get Item
    Animations never shortens that. In Ocarina of Time, with Skip Get Item Animations on All Items, no scene plays and a
    notice names the item instead. Items picked up together come one after the other.
  - With Containers Match Contents on (Enhancements > Quality of Life), a place that holds an item of the other game is
    dressed by what that item is: in Ocarina of Time pots, crates, grass, trees, bushes, rocks, boulders, icicles, red
    ice and wonder items, in Majora's Mask pots, grass, crates and barrels. Beehives, and in Majora's Mask trees and
    snowballs, have no such look.
  - In Majora's Mask the three-day reset does not bring the other game's item back. The pot, the grass or the cow gives
    its usual thing again, the frog stays away and the owl statue stays active. A Gold Skulltula token, a boss Heart
    Container and a stray fairy that floats free, sits in a box or waits in Clock Town do not appear again. A stray
    fairy held by an enemy or a bubble still appears; catching it restores health and adds nothing to the count.
  - Nobody has played with these places yet. The checks so far are automatic ones.
- **Majora's Mask: a room full of objects no longer crashes the game when a shuffled item appears** (issue #1600).
  `v0.5.3-alpha` has this crash for every shuffled item in Majora's Mask, also without the other game's items. Now an
  item that would drop from a pot, grass, a ring of rupees and the like does not appear that time when the room has no
  space left. An item handed straight to you comes a moment later, once there is space.
- **Shared Sun's Song and Shared Saria's Song** (issue #1587). Two new checkboxes, "[Both Games] Shared Sun's Song" and
  "[Both Games] Shared Saria's Song", under Randomizer > Cross-Game > Shared Items, after "[Both Games] Shared Song of
  Time". Both are off by default.
  - With one on, learning that song in either game teaches it in the other. Only one copy is placed, except with
    Ocarina of Time's Item Pool on Plentiful and Shuffle Songs set to Anywhere, where a second copy is placed, as OoTMM
    does, unless Ocarina of Time starts with that song.
  - With Shuffle Songs off, the song stays at its Ocarina of Time check, and reaching that check teaches it in Majora's
    Mask too.
  - The rule turns on Majora's Mask's own Sun's Song or Saria's Song option. Until a file is created, the MM Randomizer
    page shows that option ticked and greyed, with "Set by Shared Sun's Song (Cross-Game)" or "Set by Shared Saria's
    Song (Cross-Game)"; once a file exists it reads "Already Decided", like every row there.
  - In Majora's Mask the Sun's Song shows "You played the Sun's Song!" when played and, where the clock runs, speeds it
    up. Saria's Song can be played, gives no hint and is never used up. With the rule on, playing it in Majora's Mask
    shows "You played Saria's Song!" with the name in green, as OoTMM does. When that text closes, the game starts the
    Saria's Song tune as background music and mutes the area's music, following OoTMM's code; nobody has listened to
    it yet. No fanfare plays when Link's notes replay; Majora's Mask has no Ocarina of Time Saria's Song fanfare to
    play there. A test checks that the fanfare player stays silent, but nobody has listened to it in a running game.
    That is a known gap, tracked in issue #1899 (see Known issues). Majora's Mask's logic never needs either song.
  - Both item trackers show the song as held once either game has it. Majora's Mask's item tracker gains a Sun's Song
    and a Saria's Song row after the Oath to Order when that song's Shared rule, or Majora's Mask's own row for it
    (next point), is on, in its default layout only (see Known issues).
  - A file created before this version loads unchanged, and a world generated with both rows off is the same world as
    before.
- **Majora's Mask's own Sun's Song and Saria's Song in a paired world** (issue #1587). On Randomizer > MM Randomizer,
  under Additional Items, the "Sun's Song" and "Saria's Song" rows can now be ticked in a paired world; they read "Not
  Yet Supported in Paired Worlds" before. Both are off by default.
  - Each adds Majora's Mask's own copy of the song, as OoTMM does, and Ocarina of Time keeps its own copy.
  - With Shuffle Songs set to Song Locations (Ocarina of Time's setting; Majora's Mask's Shuffle Songs row follows it in
    a paired world) the copy sits on a song check: one of either game when the Crossing Direction is MM Items to OoT or
    Both Directions, otherwise one of Majora's Mask's own. It gets no Plentiful copy and is never a path hint. Generate
    refuses when the songs outnumber the song checks they can use; each row's tooltip says how to make room. With the
    default settings one of the two rows fits but not both, and one row no longer fits once another song is added. When
    the Crossing Direction keeps Majora's Mask's items at home (Off or OoT Items to MM), the refusal asks for a song to
    be shared, a Majora's Mask song to be started with, or the Crossing Direction to be changed: starting with an
    Ocarina of Time song does not help there.
  - With Shuffle Songs set to Off, Dungeon Rewards or Anywhere the copy is placed like any other Majora's Mask item, as
    far as the Crossing Direction lets it go, because Majora's Mask has no song check of its own for either song. There
    it can be named by a path hint, and with Majora's Mask's Plentiful Items on it gets a second copy.
  - Saria's Song (MM) keeps 2Ship's one-time hint: once the song names a place, Majora's Mask's copy is used up.
    Ocarina of Time's own Saria's Song is not. Found in Ocarina of Time, Saria's Song (MM) shows Ocarina of Time's
    green Saria's Song note.
  - With Shared Sun's Song or Shared Saria's Song on, the row stays ticked and greyed, as before.
  - A file made by an older version keeps the rules it was created with.
- **Shared Bomb Bags and Shared Bombchu** (issue #1702). Two new checkboxes under Randomizer > Cross-Game > Shared
  Items, "[Both Games] Shared Bomb Bags" and "[Both Games] Shared Bombchu". Both are off by default, as in OoTMM.
  - Shared Bomb Bags makes the Bomb Bags one item across both games and the bombs one count: a Bomb Bag found in
    either game raises your bag in both, and bombs found or bought in one game are there in the other. Usually only
    one set of Bomb Bags is shuffled; when one game's item pool holds more Bomb Bags than the other's (for example
    Ocarina of Time's Item Pool on Plentiful), both games' Bomb Bags are kept.
  - Shared Bombchu makes the bombchus one count across both games. It can be ticked only with Shared Bomb Bags on or
    with Ocarina of Time's Bombchu Bag setting other than None. With that setting on None, Majora's Mask still needs
    its Bomb Bag to hold bombchus; with any other choice the two games share one Bombchu Bag (next point).
  - With a row off, each game keeps its own Bomb Bags and bombs, or its own bombchus.
  - Bombs and bombchus that Majora's Mask does not share are its own, and the Song of Time takes them, as in the
    original game and in OoTMM, unless Keep Items on Cycle Reset (Randomizer > MM Randomizer; off by default) is on.
    Shared bombs and bombchus are kept through the Song of Time, as before.
  - Until this version every paired world shared its Bomb Bags, bombs and bombchus. A file created before this
    version keeps sharing them and loads unchanged. With both rows ticked, the default pinned test seed gives the world
    it gave before.
  - A build from before this change refuses a file created with either row off.
- **One Bombchu Bag for both games** (issue #1702). In a new paired file with Shared Bombchu on and Ocarina of Time's
  Bombchu Bag setting other than None, the two games share that Bombchu Bag and its sizes. There is no new row.
  - Majora's Mask then holds bombchus only in the Bombchu Bag, never in its Bomb Bag: up to 20, 30 and 50 as the bag
    grows with Progressive Bags, and up to 50 with Single Bag, whose bag arrives with 20. Until the bag is found,
    Majora's Mask holds none: its own bombchu packs found in Majora's Mask turn into junk, and Majora's Mask's shops,
    and an Ocarina of Time shop offering a Majora's Mask bombchu pack, show bombchus but do not sell them.
  - Bombchu packs found in the other game before the bag (Ocarina of Time's in Majora's Mask, Majora's Mask's in
    Ocarina of Time) are kept in the shared count. Once the bag is found they are added to it as far as it has room,
    at the latest the next time you switch games. The rest stay in the shared count and top the bag up when you switch
    games.
  - Both games' logic counts the bag wherever it is found. In Majora's Mask's logic, Honey and Darling's first-day
    game no longer opens with bombchus alone, because Majora's Mask's bombchus no longer come with its Bomb Bag.
  - A file created before this version keeps holding Majora's Mask's bombchus in its Bomb Bag.
- **A paired seed can no longer ask for more rupees than your wallet can hold** (issue #1932). With Ocarina of Time's
  Include Tycoon Wallet on, Majora's Mask's off, and Ocarina of Time starting with the Adult's or Giant's Wallet (with
  Infinite Upgrades set to Progressive, only the Giant's Wallet), Ocarina of Time's logic counted a Majora's Mask
  wallet as a step to the Tycoon's Wallet, but a Majora's Mask wallet found in Majora's Mask stops at the Giant's
  Wallet. A needed item could then cost more than 500 rupees with no way to hold them, so the seed could not be
  finished. `v0.5.2-alpha` and `v0.5.3-alpha` have this fault. A new file keeps every wallet of both games in such a
  world, and each game's logic counts only its own. A file created before this version keeps its old world, fault
  included.
- **Settings that leave nothing to find at the start are refused at once** (issue #2000). With Ocarina of Time's
  Shuffle Open Chest on and Closed Forest set to On, every check you can reach first can be a chest that needs the
  Open Chests item. Such a world cannot start. Until this version the creation kept trying, for more than two minutes
  with Shuffle Open Chest alone, and then told you to try a new seed. It now stops within seconds with "Not generated:
  nothing can be found at the start.", or "Not created:" and the same words on the file select screen. Set Closed
  Forest to Deku Only or Off, or also shuffle something that is free to take in Kokiri Forest, for example with Shop
  Shuffle or Shuffle Freestanding Items. This changes no world that could be made before.
- **A wallet found in the other game no longer raises the shared wallet past what the file allows** (issue #1933). In
  a paired file, an Ocarina of Time wallet found in Majora's Mask after the shared wallet has reached the largest size
  Ocarina of Time's settings allow is now sent to Ocarina of Time. There it gives the Child's Wallet if that is still
  missing, or the infinite wallet if Infinite Upgrades is on. If neither is needed, it is usually a Blue Rupee.
  Before, it raised the shared wallet to 999 rupees even with no Tycoon's Wallet in the file, and the infinite wallet
  was lost. A Majora's Mask wallet found in Ocarina of Time now raises the shared wallet only up to the larger of the
  two games' largest sizes; after that it is sent to Majora's Mask, where it becomes junk. Before, it could raise the
  shared wallet up to 999 rupees in any file. Both rules also apply to a file created before this version; its world
  stays as it was.
- **The item tracker shows 999 as the wallet's largest size in both games** (issue #1936) when either game's Tycoon's
  Wallet can be found in the paired file and the tracker's numbers are set to Current Capacity / Max Capacity; once
  the wallet has reached that size, the size shows alone. Before, either game's row could show 500 until the shared
  wallet reached the Tycoon's Wallet; with the shipped Randomizer presets (Beginner, Standard, Advanced and Hell Mode,
  not Reset to Default), which include Ocarina of Time's Tycoon's Wallet, both did. This also applies to a file
  created before this version.
- **Shared Child's Wallet** (issue #1702). A new checkbox under Randomizer > Cross-Game > Shared Items, "[Both Games]
  Shared Child's Wallet", after Shared Mask of Truth. It is off by default.
  - With it on, the two games share one Child's Wallet: the first wallet you find in either game is the Child's
    Wallet, and it opens both games' wallets.
  - It turns on both games' Shuffle Child's Wallet. Majora's Mask's row then shows ticked and greyed with "Set by
    Shared Child's Wallet (Cross-Game)", and Ocarina of Time's with "This option is disabled because Shared Child's
    Wallet on Randomizer > Cross-Game turns it on." Neither row's own setting is changed.
  - Ocarina of Time then starts with no wallet upgrade, and the wallet in its Starting Items list is greyed out.
  - Each game's item pool holds three Progressive Wallets, and the pair keeps three of the six, counted by both games'
    logic. With a Tycoon's Wallet, a Plentiful item pool, or Ocarina of Time's Infinite Upgrades set to Progressive,
    the count differs (see Known issues).
  - Wallet upgrades stay shared in every paired file, as before.
- **A Progressive Wallet in Ocarina of Time no longer turns into a Blue Rupee before its Child's Wallet** (issue
  #1702). In a paired file with Ocarina of Time's Shuffle Child's Wallet on and Shared Child's Wallet off, Majora's
  Mask's wallets can raise the shared wallet size before Ocarina of Time has found its Child's Wallet. Once that size
  had reached the largest Ocarina of Time's own wallets reach, a Progressive Wallet found in Ocarina of Time was given
  as a Blue Rupee instead of its Child's Wallet. By the code it now gives the Child's Wallet; a test checks only that
  the fix is in the code, and nobody has seen it in a running game.
- **Hints name a shared item's place in the other game** (issue #1839). With a Shared rule on, a hint about that item
  now names the area of the check that holds it, even when that check is in the other game. Only these hints do so:
  Majora's Mask's Song of Soaring engraving, and Ocarina of Time's Ganondorf and Sheik hints for the Light Arrows under
  Shared Light Arrows. The engraving needs Song of Soaring Hint (Randomizer > MM Randomizer, under Hints) and Shared
  Song of Soaring, which needs Song of Soaring (OoT); the Light Arrows hints need Ganondorf Hint or Sheik Light Arrow
  Hint and Shared Light Arrows. Before, the engraving said "What you seek lies nowhere." and Ganondorf's and Sheik's
  hints named "an Isolated Place". The Hint Tracker's row shows the same place. A file created before this version
  keeps the old answers. The saved file gains a small table for this, so a build of `main` from before this change
  refuses a file or seed package this version writes. It refuses the file as "File made by another build" and the seed
  package as "Seed package from a newer build"; a build older than generator 8, `v0.5.3-alpha` included, says "Seed
  package from another generator".
- **Plentiful places one extra copy of a shared item, as OoTMM does** (issue #1653). Since `v0.5.1-alpha`, with
  Plentiful item pools and a Shared Items rule on, each shared item was placed once. It now gets one extra copy, as
  OoTMM places it, for these items: the ocarina buttons, the Fire, Ice and Light Arrows and the Lens of Truth; the
  Goron Mask, Zora Mask, Bunny Hood, Keaton Mask, Mask of Truth, Blast Mask and Stone Mask; and the shared songs, under
  Shuffle Songs set to Anywhere. With Plentiful on in both games there is still one extra copy. The extra copy is the
  Plentiful game's own spare, so a shared Song of Soaring gets one only with Majora's Mask's Plentiful Items on, and an
  item that Ocarina of Time starts with gets no second copy (see the next point). The second copy is named without a
  game tag, and whichever copy you find second gives nothing new. Shared Shields, Shared Swim and the Shared Gerudo,
  Skull and Spooky Masks get no extra shared copy. For the shields and the three masks this is what OoTMM does. OoTMM
  adds a shared scale, where this build adds one more Ocarina of Time scale upgrade instead, and only with Ocarina of
  Time's Item Pool set to Plentiful. Only a new file with Plentiful in at least one game (Ocarina of Time's Item Pool
  set to Plentiful, or Majora's Mask's Plentiful Items) and one of these rules on can make a different world. Files
  already created keep their world.
- **Starting with a shared item counts in Majora's Mask's logic** (issue #1552). When Ocarina of Time starts with an
  item that one of its Shared rules shares (for example Start with Epona's Song under Shared Epona's Song, or Start with
  Minuet of Forest under Shared Minuet of Forest, which is under Cross-Game Songs), Majora's Mask's logic now counts
  that item from the start, as OoTMM does. This covers the Lens of Truth, the magic arrows, the Hylian and Mirror
  Shields, the Goron Mask, Zora Mask, Keaton Mask, Mask of Truth, Gerudo Mask, Skull Mask, Spooky Mask and Bunny Hood,
  Epona's Song, the Song of Storms, the Song of Time, the Sun's Song, Saria's Song and the six warp songs. A Kokiri
  Sword, bottles or a scale that you start with is not counted yet. Majora's Mask's own copy of a counted item is no
  longer placed. Three cases differ. With Shuffle Songs set to Off, Epona's Song, the Song of Storms and the Song of
  Time stay on their usual Majora's Mask checks, which give junk once you hold the song. Majora's Mask has no copy of
  its own of a shared warp song, the Sun's Song or Saria's Song, so there is none to remove. With Majora's Mask's shops
  shuffled, the Hero's Shields from its shops join its pool as well; only one Hero's Shield is removed and the others
  are still placed. With Plentiful on in Majora's Mask, one extra copy of an item from the Plentiful list above is
  still placed, except a warp song, the Sun's Song or Saria's Song, which Majora's Mask has no copy of to add. Only a
  new file that starts with such an item can make a different world. Files already created keep their world.
- **A shop shelf with Deku Sticks or Deku Nuts waits for the bag** (issue #1788). With Shuffle Deku Stick Bag or Shuffle
  Deku Nut Bag on, every shop shelf that holds sticks or nuts, in either game and from either game, now shows them
  before the bag is found and refuses the sale with the shop's own "can't buy this now" reply, as OoTMM does. Before, a
  shuffled Majora's Mask shelf sold junk once in their place, and a shelf that held the other game's pack, in either
  game, sold it and gave junk or a blue rupee. Ocarina of Time's own shelves and unshuffled Majora's Mask shelves
  already refused. The Hags' potion shelf no longer turns your mushroom into junk when its item is sticks or nuts.
  Before the bag she takes the mushroom and gives nothing for it, and her shelf then shows the sticks or nuts and
  refuses the sale until the bag is found. A mushroom handed over after the bag gets the item as her usual gift. Sellers
  that are not shop shelves (Tingle, the Business Scrubs, the Milk Bar) are unchanged: before the bag they still give
  junk. Seeds and the save format do not change. Checked by tests without a running game; nobody has played it yet.

### Majora's Mask randomizer

- **Majora's Mask's logic corrected in many rooms** (issue #1917), from 2Ship. This can move any new world with Majora's
  Mask in it. A file made before this change keeps its world, but its check tracker follows the corrected logic.
  - With Shuffle Pot Drops, Shuffle Grass Drops or Shuffle Crate Drops on, the pots, grass and crates in rooms that stay
    locked until their enemies are dead now expect you to win the fight or to leave with the Song of Time. In the four
    temples the Song of Soaring counts as well, and in the Secret Shrine it counts once an Owl Statue is active.
  - Dropping down to the Ocean Spider House's lower entrance now expects a way back: the Goron Mask, the Song of Time,
    or the Song of Soaring with an Owl Statue active.
  - The Milk Bar turns you out at 9 PM, and the Treasure Chest Shop at 10 PM on the first two nights; logic now knows
    both.
  - Great Bay: carrying the seahorse to Pinnacle Rock expects a bottle. With Swim shuffled, the way from the Great Bay
    Temple's map room to its central room expects Swim.
  - Hot spring water now counts only where you can bring it while it is hot. Water from Beneath the Well melts the ice
    at the Smithy and at the Lullaby Intro only if you can soar to Mountain Village, and water from the Goron Graveyard
    or the grotto on the Path to Goron Village opens the well's cow room only if you can soar to Ikana Canyon. Either
    water, in a bottle and with a way to soar to Clock Town, now also opens the frozen path north in Termina Field,
    which used to expect the Bow.
- **Majora's Mask: Shuffle Child's Wallet** (issue #1702). A new checkbox on Randomizer > MM Randomizer, under
  Additional Items, after Shuffle Ocarina Buttons. It is off by default and acts in a paired file and in a Majora's
  Mask file on its own. It has no effect under Vanilla logic.
  - With it on, Majora's Mask starts with no wallet and no rupees, and its Child's Wallet is in the item pool. Until
    that wallet is found, Majora's Mask holds no rupees: rupees you find there are lost, Starting Rupees gives none,
    and the rupee counter is hidden. The Child's Wallet shows the Adult's Wallet model and icon.
  - Logic asks for the Child's Wallet at every check with a price other than 0, and at checks that cost rupees to
    try, such as the bank, the Lottery, Honey & Darling and the Swordsman School.
  - A bigger wallet found before the Child's Wallet raises Majora's Mask's wallet size, but Majora's Mask still holds
    no rupees until it has the Child's Wallet (OoTMM always gives the Child's Wallet first; see Known issues).
  - When the Child's Wallet is found in a paired file, Majora's Mask's rupees are filled to the wallet's size only with
    Ocarina of Time's Full Wallets on. In a Majora's Mask file on its own they are always filled.
  - Start With Child's Wallet, a new checkbox under Starting Items on the same page (issue #1900), starts Majora's Mask
    with the wallet, and the wallet is then in no item pool. It is off by default. The row is greyed out while Shuffle
    Child's Wallet is off, since Majora's Mask then always starts with the wallet, and while Shared Child's Wallet is
    on. In a paired file the started wallet brings no rupees, even with Ocarina of Time's Full Wallets on; Start With
    Full Wallet still fills it when the file is created, until the first crossing puts the shared rupees in their place.
    In a Majora's Mask file on its own the started wallet comes full.
- **Majora's Mask: Include Tycoon Wallet** (issue #1702), from 2Ship. A new checkbox on Randomizer > MM Randomizer,
  under Additional Items, after Shuffle Child's Wallet. It is off by default and acts in a paired file and in a
  Majora's Mask file on its own. It has no effect under Vanilla logic.
  - With it on, Majora's Mask's item pool holds one more Progressive Wallet. The Progressive Wallet's step after the
    Giant's Wallet is the Tycoon's Wallet, which holds 999 rupees.
  - In a paired file the wallet size is shared, so a Tycoon's Wallet found in either game raises both games' wallets
    to 999 Rupees; a game still waiting for its Child's Wallet holds no rupees until it finds it.
  - When the Tycoon's Wallet is found, Majora's Mask's rupees are filled to 999 in a Majora's Mask file on its own,
    and in a paired file only with Ocarina of Time's Full Wallets on. While Majora's Mask still waits for its Child's
    Wallet, it fills nothing.
  - Shop Prices and Tingle Prices set to Weighted Random or Random can now ask up to 995 rupees instead of 500, and
    logic asks for the Tycoon's Wallet at a price above 500.
  - With Ocarina of Time's Infinite Upgrades set to Progressive or Condensed Progressive and its own Include Tycoon
    Wallet off, a Progressive Wallet found in Ocarina of Time after Majora's Mask's Tycoon's Wallet has raised the
    shared wallet gives Ocarina of Time's infinite wallet, as long as Ocarina of Time already has its Child's Wallet
    and does not hold the infinite wallet yet. This has not been checked in a running game.
- **Moon Crash Behavior: New Cycle skips the moon-crash cutscene, as OoTMM does** (issue #1789). When the Moon falls on
  the Final Day, or the Clock Tower roof's timer runs out, the screen fades to white and, in a paired file, the Dawn of
  the First Day begins at once in South Clock Town. The Termina Field moonfall and the wall of fire no longer play.
  Nothing else about the new cycle changes: you keep your items and progress as before. Last Save still plays both
  cutscenes, unless Skip Story Cutscenes is on. When the Giants fail to stop the Moon, that cutscene still plays, as in
  OoTMM. Checked by automated tests; nobody has played it yet.
- **Majora's Mask: the Sun's Song says that you played it** (issue #1587). With Enable Sun's Song on (Enhancements >
  Items > Ocarina, in the Majora's Mask block; off by default), playing the Sun's Song in Majora's Mask now shows "You
  played the Sun's Song!" with the song's name in yellow, as OoTMM does, instead of an empty text box. The integration
  row `IntMMSharedSunSaria` checks the text in a running game, reached with the Shared Sun's Song rule on rather than
  Enable Sun's Song; nobody has played it yet.
- **Two new hint options from 2Ship: Song of Soaring Hint and Bank Reward Hint** (issue #1754). Both are checkboxes on
  Randomizer > MM Randomizer, under Hints. Both are off by default and act only in a randomizer file. Like the other
  Majora's Mask randomizer options they are fixed when the file is created: ticking one later does nothing for a file
  that already exists, and a file made before this version has both off.
  - **Song of Soaring Hint.** With it on, the engraved stone in Southern Swamp, where the Song of Soaring is normally
    learned, says "A note is carved into the stone..." and then, in a second box, "What you seek lies" followed by the
    area that holds the Song of Soaring, with the word that fits the area (in, on, around, inside or at). The stone says
    this every time you read it, also after you have found the song. If Majora's Mask's song was placed in Ocarina of
    Time, the stone names that Ocarina of Time area. With Song of Soaring (OoT) on there are two songs, and the stone
    only points to Majora's Mask's own, unless Shared Song of Soaring is on: then the two games share one song, and
    the stone names the area that holds it in either game (issue #1839). With the hint off the stone keeps its usual
    text. Either way, reading the stone still makes its own check collectable, as before.
  - **Bank Reward Hint.** With it on, the sign next to the bank in West Clock Town reads "Special Promotion! Deposit
    5000 Rupees in your account and receive", then the item on the bank's last reward (a Piece of Heart in the original
    game), and is signed "-Clock Town Bank". The amount reads 1000 while Lower Bank Reward Thresholds is on; it follows
    the current setting, not the one the file was made with. The sign shows this only while that check is shuffled and
    not yet collected; otherwise it shows its usual text. If an Ocarina of Time item was placed there, the sign names
    that item.
  - **Hint Tracker.** While its option is on, each hint has a row on the Hint Tracker's Locations tab: "Engraving (Song
    of Soaring)" and "Bank Sign (Bank Reward)". The row shows "???" until you read the hint; then its text shows and it
    also appears on the Journal tab. The bank sign counts as read only when you read it while it shows the promotion, so
    its row stays "???" if you collect the reward first.
  - **Seeds.** In a paired file, turning either option on makes the same seed give a different world. In a Majora's Mask
    file on its own, the same seed gives the same placements either way. With both off, these options change no world.
  - **Tested how.** A test runs both text hooks over a made-up message table and checks that each one replaces the text
    and marks the hint read. The texts themselves (the stone's opening and area, the bank's 5000 or 1000) are checked
    through the code the hooks use, for items placed in Majora's Mask, and the stone's text also for a shared Song of
    Soaring placed in Ocarina of Time (on test records). Nobody has read the stone or the sign in the game, so the look
    of the two text boxes is unchecked, and no test covers Majora's Mask's own Song of Soaring or a bank item placed in
    Ocarina of Time.
- **Majora's Mask: Transformation Mask Hints** (issue #1754), from 2Ship. A new checkbox on Randomizer > MM
  Randomizer, under Hints, after Oath to Order Hint. It is off by default and acts only in a randomizer file. Like the
  other Majora's Mask randomizer options it is fixed when the file is created.
  - With it on, the sign in South Clock Town opens with "Departed Soul Alert!" and then gives one page each to the
    Deku Mask (Butler's Son), the Goron Mask (Darmani) and the Zora Mask (Mikau), naming the area of the check that
    holds that mask.
  - A mask placed at more than one check in Majora's Mask names every one of them. Once you have collected one of
    those, or when no check in either game holds the mask, its page reads "Link's pocket". A mask placed only in
    Ocarina of Time is named by the Ocarina of Time area that holds it, even after you have collected it (see Known
    issues).
  - While the option is on, the Hint Tracker has three rows for the sign: "Clock Town Sign (Deku Mask)", "Clock Town
    Sign (Goron Mask)" and "Clock Town Sign (Zora Mask)". Reading a page counts as reading its row.
  - In a paired file, turning it on makes the same seed give a different world. With it off, this option changes no
    world.
- **Majora's Mask: the Secret Shrine's first chest is now the "Secret Shrine Dinolfos Chest"** (issue #1754), from
  2Ship, which fixed the enemy's spelling (it was "Dinalfos") in the check's name: the spoiler log, the Check Tracker
  and the check lists show the new name. A spoiler log written before the change, which names the old one, still loads
  with that chest's item.
- **Majora's Mask: Moon Gossip Stone Hints** (issue #1754), from 2Ship. A new checkbox on Randomizer > MM Randomizer,
  under Hints, after Transformation Mask Hints. It is off by default and acts only in a randomizer file. Like the
  other Majora's Mask randomizer options it is fixed when the file is created.
  - With it on, each of the 20 gossip stones in the Moon's four trials tells you where the mask it describes in the
    unmodified game is: the area of the check that holds it, in Majora's Mask or in Ocarina of Time, or Link's Pocket
    for a shared mask the file starts with. A mask no check holds is said to be nowhere in this world.
  - You do not need the Mask of Truth on to hear these stones, as with the other gossip stone hints. Ocarina of
    Time's Gossip Stone Hints setting (which can ask for the Mask of Truth) is Ocarina of Time's own and does not
    change them.
  - The Hint Tracker lists the 20 stones under their own rows, as it does with Gossip Stone Hints on; with both on, a
    Moon stone gives its mask hint instead of its random hint.
  - In a paired file, turning it on makes the same seed give a different world. With it off, this option changes no
    world.
- **Majora's Mask: some shuffled items no longer vanish when you leave before taking them** (issue #1993). Until this
  version they stayed away until the next Song of Time.
  - Path to Mountain Village: four of the large snowballs disappear together once you have broken one of them and come
    back. With Shuffle Snowball Drops on, the items you have not taken now lie where those snowballs stood.
  - The rings of rupees in the Deku Palace and, on the second night, Beneath the Graveyard stay as long as one of their
    shuffled rupees is not taken in this cycle (Shuffle Freestanding Items).
  - With Shuffle Enemy Drops on, the item of Captain Keeta lies in its place again when you come back. The items of Igos
    du Ikana and Gomess can still be lost until the next Song of Time (see Known issues).
- **Majora's Mask: Shuffle Butterflies works together with Shuffle Pot Drops and Shuffle Shops** (issue #1999). Every
  butterfly needs a Deku Stick, and logic knew sticks only from pots and shops that are not shuffled. With all three
  options on and [Both Games] Logic on All Locations (the default), every paired world was refused; `v0.5.2-alpha` and
  `v0.5.3-alpha` have this fault. Logic now also counts the stick that a withered Deku Baba leaves, for which it
  expects a sword or the Deku, Goron or Zora Mask, and the stick of the large Deku Babas in Termina Field, for which it
  expects a sword or the Deku Mask. With Shuffle Deku Stick Bag on, these sticks count only once the bag is found, as
  in the game. A new world with Shuffle Butterflies on can differ from what the same seed gave before. A file made
  before this change keeps its world, but its check tracker follows the corrected logic.
- **Majora's Mask: logic counts Deku Sticks only where you can get one again** (issue #2004). The Song of Time takes
  your sticks away (unless Keep Items on Cycle Reset is on), but logic still counted sticks you once had, found in a
  shuffled spot or got with the Deku Stick Bag. It now asks for a place that gives a stick in every cycle: a Deku Baba
  (with what cuts it, as above), the Trading Post while Shuffle Shops is off, or the pots of Goron Shrine and Woodfall
  while Shuffle Pot Drops is off. The same rule now holds for the other things logic uses a stick for, not only for
  butterflies: lighting torches (Beneath the Well, Woodfall Temple, both spider houses and more), the Rock Sirloin in
  Goron Shrine, and the wonder items in East Clock Town, the Cucco Shack and Termina Field. The trick Deku Stick
  Fighting (off by default) is unchanged: it still counts a stick you hold. With the default options a stick is as easy
  to get as before.
  The same seed can give a different world, mainly with Shuffle Shops on. A file made before this change keeps its
  world, but its check tracker follows the corrected logic. This has not been playtested.

### Options and quality of life

- **Majora's Mask: Pause Menu Save is on by default** (issue #1728). OoTMM has no such option and always offers the
  pause-menu save where it allows one; this build now offers it by default. Wherever a save is allowed, B in Majora's
  Mask's pause menu opens the save prompt instead of closing the menu; B in the prompt goes back to the menu, and START
  closes it. Where a save is refused (before you first reach Clock Town, during dialogue or a cutscene, in some
  minigames), B closes the menu as before. In a paired file the save is a save of the whole file. Under New Cycle you
  can save on the Clock Tower roof and come back in South Clock Town. Saves on the Moon and in Majora's lair work as
  before (a lair save comes back on the Moon field); OoTMM refuses those, and this build does not. If you never changed
  the option, it is now on. If you ticked it on and then off again, it stays off until an Enhancements preset (Reset to
  Default or a curated one) resets it. The option is under Enhancements > Quality of Life > Saving, in the Majora's Mask
  block. Autosave stays off by default.
- **Majora's Mask: seven small options from 2Ship** (issue #1755). Each one acts in Majora's Mask only, sits in the
  Majora's Mask block of the page named, and changes nothing until you set it:
  - **Picto Box on C-Up** (Enhancements > Items; off by default). While Link has the Pictograph Box and holds no
    picture, C-Up opens the Pictograph Box instead of the plain first-person view, so the box needs no C button. With a
    picture held, or without the box, C-Up looks around as before.
  - **Always Show Shrine of Truth Feathers** (Enhancements > Skips & Speed-ups; off by default). The feathers that mark
    the invisible path from Goron Village to the Lens of Truth cave are all in place whenever the area loads, and they
    stay. You no longer follow the owl to see them, and they are there after you have the Lens of Truth too.
  - **Dash After Roll** (Enhancements > Quality of Life; Off, On or Stack with Bunny Hood; Off by default). Keep A held
    after a roll that hits nothing and Link dashes for as long as he runs with A held. On gives the Bunny Hood's speed,
    and wearing the Bunny Hood adds nothing to it. Stack with Bunny Hood multiplies the running speed by 1.5 once more,
    so with the hood worn the dash is 2.25 times the normal speed.
  - **Always Find Rock Sirloin** (Enhancements > Difficulty; off by default). The first pot you break on the chandelier
    in the Goron Shrine drops the Rock Sirloin, whichever pot it is.
  - **Jumping Game Time Limit** (Enhancements > Minigames; Normal, Double or Infinity; Normal by default). In the
    Fisherman's Jumping Game a torch stays lit for 5 seconds before it moves to another platform. Double makes that 10
    seconds. With Infinity the torch moves only when Link lands on its platform. The game's own two-minute timer does
    not change.
  - **Jumping Game Score** (Enhancements > Minigames; 1 to 40 points, 20 by default). The score that wins the
    Fisherman's Jumping Game. The fisherman's explanation of the rules shows the number you chose.
  - **Win Jumping Game Early** (Enhancements > Minigames; off by default). The game ends as soon as the score reaches
    the target, without waiting for the timer.
  2Ship calls the two Jumping Game rows "Fisherman's Jumping Game Torch Time Limit" and "Fisherman's Jumping Game Target
  Score"; the names are shorter here so that they fit the column. Only the first start of RedShipBlueShip imports your
  2Ship settings, and that import brings your values for the seven options along. If you have started any earlier
  version, the import has already run, even if it found no 2Ship settings at the time, and it does not run again: set
  the seven options here. Checked by tests without a running game; nobody has played with any of the seven yet.
- **Ocarina of Time: six new options from Ship of Harkinian** (issue #1747). Each one acts in Ocarina of Time only and
  is off by default. Checked by tests without a running game; nobody has played with them yet.
  - **Improved Roll** (Enhancements > Skips & Speed-ups, Animations). Press A at the end of a roll and Link goes
    straight into the next one at full speed. With it on, **Improved Roll Steering** appears below it: the control
    stick then turns Link a little while he rolls, but not while Z is held.
  - **Allow Dropping Throw-Only Objects** (Enhancements > Quality of Life, Misc). Standing still, A puts down what Link
    could otherwise only throw, such as Cuccos, pots, grass and small rocks.
  - **Disable Link Spinning With Goron Pot** (Enhancements > Graphics, Misc.). Link no longer turns when the Goron Pot
    in Goron City starts to spin.
  - **Saria's Friends Forever Gesture** (Enhancements > Fixes, Graphical Restorations). Brings back an unused animation
    of Saria for the line "Saria and Link will be friends forever."
  - **Disable Heat Haze** (Settings > General, Accessibility). Turns off the wavering picture in hot places such as
    Death Mountain Crater and the Fire Temple.
- **Targeting and camera: three new options from Ship of Harkinian** (issue #1737). All are off by default. Checked by
  tests without a running game; nobody has played with them yet.
  - **Reworked Targeting** (Enhancements > Quality of Life, Controls; Ocarina of Time only). With the targeting mode on
    Switch, Z while Link has a target always lets go of it. To move to the next target instead, choose the buttons for
    it under Target Switch Button Combination, which appears below the option; no button is set at first.
  - **Follow Default Camera Distance** (Settings > Controls > Popout Bindings Window > Camera Controls; both games).
    With Free Look on, the camera moves nearer and farther as the game's own camera does, instead of keeping the fixed
    Camera Distance.
  - **Disable Third-Person Mouse Controls** (same place; Ocarina of Time only). With Mouse Controls on, the mouse no
    longer moves the camera behind Link or starts a quick spin, and still aims in first person and moves the shield.
- **Bombchu Bowling: Remove Small Cucco and Remove Big Cucco act at once** (issue #1753). The options of Bombchu
  Bowling, the Frogs' Ocarina Game and the Shooting Gallery (Enhancements > Minigames) now work through the game's
  hooks, as they do in Ship of Harkinian. The rows, their settings and what they do are the same, with one difference:
  turning Remove Small Cucco or Remove Big Cucco on while Link stands in the Bombchu Bowling Alley now removes that
  cucco at once, and so does turning Customize Behavior back on there while one of the two is already ticked. Before,
  the cucco was gone only the next time the alley loaded. Turning the option off still brings the cucco back only when
  the alley loads again. Tests call the hooks with made-up game data; no run plays any of the three minigames.
- **Bombchu Bowling: First Prize** (issue #1753), from Ship of Harkinian. A new choice on Enhancements > Minigames,
  under Bombchu Bowling after Bombchu Count: Random (the default), Bomb Bag, Purple Rupee, Bombchus, Heart Piece or
  Bombs. It sets the prize the alley shows first; the others follow in the usual order. It needs Customize Behavior, and
  it does nothing in a randomizer file. If you have already won the Bomb Bag or the Heart Piece, a Purple Rupee stands
  in for it, as in the original game. Nobody has played the alley with it.
- **Audio API lists only what your system has** (issue #1733). Settings > Audio > Audio API offered Windows Audio
  Session API on every system. On Linux and macOS the list now holds SDL and Null only. On Windows it is unchanged. If
  you chose Windows Audio Session API on Linux or macOS in an earlier version, the game has had no sound since then. The
  box now shows SDL although sound is still off: choose SDL in the list, then restart the game as the setting asks.
- **Large music packs keep their own instruments in both games** (issues #1743, #1467), from Ship of Harkinian and
  2Ship. A custom track can bring its own sound font, the set of instruments it plays with; a streamed (recorded) track
  always names one. Each game numbers these custom sound fonts after its own. In `v0.5.3-alpha` a sound font's number
  could not go past 255: 255 meant "no instruments", and the numbers after it started again from 0. Ocarina of Time has
  38 sound fonts of its own, so a track using the 218th custom sound font played silent, and tracks using a later one
  played with the wrong instruments: first those of one of the game's own sound fonts, further on those of another
  custom sound font. Majora's Mask has 41, so there it went wrong from the 215th, and it counts the sound fonts of the
  packs Ocarina of Time loads from the `mods` folder as well as those in `mods/mm`. Both games now number custom sound
  fonts far past that, and Majora's Mask makes room for every sound font and track it finds. A smaller pack sounds as
  before. One limit remains in Ocarina of Time: in one session it keeps at most 512 sound fonts and tracks loaded, and
  past that a custom sound font played for the first time is silent until you restart RedShipBlueShip. Tests check the
  numbering and the reading of the files without a running game; nobody has listened to a pack this large yet.
- **Ocarina of Time: a fanfare that cuts into another one stops it first** (issue #1973). When a fanfare starts while
  another fanfare is still playing, Ocarina of Time compares the first sound font, the set of instruments, of the two.
  If they differ, it now stops the old fanfare and starts the new one a few frames later, as the original game does. If
  they are the same, the new fanfare takes over at once, as before. In `v0.5.3-alpha` this comparison was broken and
  usually found the two the same, so the new fanfare took over at once. The comparison uses the fanfares the Audio
  Editor has put in place of the originals. Majora's Mask already worked this way. A test checks the lookup without a
  running game; nobody has listened to it in play.
- **Menu search: rows with the same name no longer share an ID** (issue #1733). Skip Child Stealth, Blue Fire Arrows and
  Sunlight Arrows each exist twice, as an enhancement and as a randomizer option. In search results the two rows of a
  pair had the same internal ID; each row now has its own. A side effect: searching for "randomizer" lists every
  randomizer option row.
- **A preset or a dropped config file now reaches Majora's Mask at once** (issue #1811). Applying a preset (Settings >
  Presets > Apply) or dropping a Ship of Harkinian config file on the window changed the menu rows, but for options that
  Majora's Mask sets up once, Autosave for example, Majora's Mask went on with the old value until you clicked the row
  or restarted the game. (Fast Chests also caught up when you next loaded a file or crossed into Majora's Mask.) Now
  every such option that the preset or the file changed takes effect in Majora's Mask at once. That includes options the
  preset or file does not name and so puts back to their defaults: the curated Enhancements presets and Reset to Default
  replace all enhancement, cheat and randomizer-enhancement settings. A Majora's Mask graphics fix that a preset or file
  changed (Fix Out of Bounds Textures, for example) is applied at once while Majora's Mask runs, and otherwise the next
  time you enter Majora's Mask. The developer console's `set` command is not covered: a value set there still waits as
  before. Tests open the same scope that a preset or a dropped file opens and change options themselves; no run presses
  Apply or drops a file.
- **Lost Woods Ocarina Game: Unlimited Playback Time fits on one line** (issue #1818). When the menu broke a checkbox
  name into lines, it counted the name's hidden ID as part of the text. On a page with three columns a name could
  therefore lose its last word to a second line although the visible text fits. In `v0.5.3-alpha` that happened to
  Unlimited Playback Time (Enhancements > Minigames, Lost Woods Ocarina Game). Names are now measured by their visible
  text only. A name that is too long for one line, such as Time Travel Requires Master Sword, still breaks as before.
  Checked by tests on the label text and on the menu code that draws checkboxes; nobody has looked at the pages since
  the fix.
- **Ocarina of Time: the autosave timer restarts when you load a file** (issue #1735), from Ship of Harkinian. With
  Autosave on (Enhancements > Quality of Life > Saving; off by default), Ocarina of Time autosaves once 3 minutes of
  real time have passed since its last autosave, as soon as you are not paused, in dialogue or in a cutscene. The timer
  used to start when the program started, so a file loaded more than 3 minutes later was autosaved a few seconds after
  it opened. Loading a file from Ocarina of Time's file select now restarts the timer. Coming into Ocarina of Time from
  Majora's Mask does not restart it, and turning Autosave on while a file is loaded does not either, so in those two
  cases the first autosave can come right away. Majora's Mask's autosave, which the same checkbox switches on and which
  has its own interval row below it, is unchanged. Tests check that Autosave's load hook resets the timer; no run loads
  a file or waits out an interval.
- **Fix Out of Bounds Textures: Ocarina of Time follows a preset too** (issue #1817). Fix Out of Bounds Textures
  (Enhancements > Fixes, one row for both games, off by default) chooses in Ocarina of Time how arrow tips, child Link's
  held Deku Stick, the Freezard and parts of the Iron Knuckle's armour are textured. When a preset or a dropped config
  file changed the option, Ocarina of Time kept its old textures until you toggled the row while Ocarina of Time ran
  (twice, to keep the preset's value) or restarted RedShipBlueShip. The three curated Enhancements presets turn the
  option on, and Reset to Default turns it off. Ocarina of Time now follows at once while it is the running game;
  otherwise it catches up on its first frame after you go back to it. Clicking the row while Majora's Mask ran used to
  patch a second copy of Ocarina of Time's models kept for Majora's Mask, which nothing draws, and left the copy Ocarina
  of Time uses unchanged. That click now changes Majora's Mask at once and Ocarina of Time when it next runs. Tests
  drive the bookkeeping with the texture patches themselves skipped; nobody has looked at the textures.
- **Majora's Mask: turning Debug Mode off also switches Disable Object Dependency off** (issue #1817). Turning Debug
  Mode off (Dev Tools > General) clears Disable Object Dependency and greys its row out, but Majora's Mask kept letting
  an actor spawn even when its object was not loaded, as if the option were still on, until you restarted
  RedShipBlueShip or turned Debug Mode on again and ticked and unticked the row. The option is now switched off in the
  game as soon as Debug Mode goes off. In normal play every actor's object is loaded, so this only shows when you spawn
  actors yourself.
- **Ocarina of Time model options changed while Majora's Mask runs now reach Ocarina of Time** (issue #1829). Five
  options change Ocarina of Time's models in memory: Fix Hand Holding Hammer (Enhancements > Fixes), Show Age-Dependent
  Equipment and Color Temple of Time's Medallions (Enhancements > Graphics), Mirrored World (Enhancements > Extra Modes)
  and Map & Compass Colors Match Dungeon (Randomizer > General; it only shows in a randomizer seed whose maps and
  compasses are shuffled outside their dungeons). When one of them changed while Majora's Mask was the running game, by
  a click on its row, a preset or a dropped config file, four of them were applied to a copy of the models that Ocarina
  of Time does not draw, and a Mirrored World change did nothing for Ocarina of Time at that moment. The change is now
  held back and made on Ocarina of Time's own models once you are back: Mirrored World set to Disabled on Ocarina of
  Time's first frame (the other mirror modes when the arrival scene loads, as before), the other four in the first frame
  of the scene you arrive in, before that frame is drawn. Several changes of one option while Majora's Mask runs end in
  one change with the last value. Applying an Enhancements preset counts as a change of all five: a preset replaces the
  whole Enhancements block, so it also turns off Show Age-Dependent Equipment, sets Mirrored World to Disabled, turns
  Fix Hand Holding Hammer on (off with Reset to Default), turns the medallion colours off (Curated Randomizer turns them
  on) and puts Map & Compass Colors Match Dungeon back to on. A mirror that an older version left stuck with Mirrored
  World set to Disabled is cleared on Ocarina of Time's first frame in this version. Tests drive the bookkeeping, with
  the patch code of four options skipped and Mirrored World's real code run with no models loaded; nobody has looked at
  any of these models on screen. What you saw before this version, back in Ocarina of Time:
  - Fix Hand Holding Hammer, Show Age-Dependent Equipment or Color Temple of Time's Medallions turned off: the old look
    stayed until you changed the option, applied an Enhancements preset or dropped a config file while Ocarina of Time
    ran, or restarted RedShipBlueShip. Turning one of them on already worked: the hammer and equipment options from the
    scene you arrived in (the hammer fix only shows on adult Link), the medallion colours from the next time you entered
    the Temple of Time.
  - Map & Compass Colors Match Dungeon changed either way: Ocarina of Time kept the old colours until you loaded a file
    from Ocarina of Time's file select, or changed the option, applied an Enhancements preset or dropped a config file
    while Ocarina of Time ran.
  - Mirrored World set to Disabled from its row: Ocarina of Time's whole world stayed mirrored. The row click saves your
    settings, so a restart did not undo it. Picking Always in an Ocarina of Time scene and then Disabled there did, and
    so did applying an Enhancements preset.
- **Starting in Majora's Mask no longer leaves Ocarina of Time without its texture patches** (issue #1829). This only
  concerns you if you start RedShipBlueShip with the command-line flag `--game mm`, which boots into Majora's Mask;
  nothing in the menus does that. Ocarina of Time's start-up texture patches were then made on a copy of its models that
  Ocarina of Time does not draw. After the first switch to Ocarina of Time, its arrow tips, child Link's held Deku
  Stick, the Freezard and the Iron Knuckle's armour had neither form of the Fix Out of Bounds Textures patch, and
  boulder fragments were missing a patch without which, by a note in the code, they are drawn invisible. That lasted
  until you clicked Fix Out of Bounds Textures while Ocarina of Time ran (twice, to keep its value) or restarted without
  the flag. The patches are now made on Ocarina of Time's first frame after the first switch. On a normal start nothing
  should look different: the same patches are now made on Ocarina of Time's first frame instead of during start-up,
  before any of these models is drawn. Integration tests that start in Majora's Mask and switch to Ocarina of Time run
  the new code, but none checks a model.
- **Majora's Mask: three Time of Day options from 2Ship** (issue #1755). Three new checkboxes in the Majora's Mask
  block of Enhancements > Quality of Life, under Time of Day, all off by default. "Do Not Reset Chateau Status" and
  "Do Not Reset Scarecrow's Song" sit after Do Not Reset Time Speed, and "Tingle Always in Clock Town" after Oceanside
  Wallet Any Day.
  - Do Not Reset Chateau Status: the infinite magic from Chateau Romani lasts through the Song of Time.
  - Do Not Reset Scarecrow's Song: the Scarecrow's Song you taught in Majora's Mask lasts through the Song of Time.
    Ocarina of Time's own Scarecrow's Song is separate and unchanged.
  - Tingle Always in Clock Town: Tingle stands in North Clock Town at night too, not only by day. In a randomizer
    file, logic still counts his maps only by day.
- **Majora's Mask: Treasure Shop Maze has a Tiered choice** (issue #1755), from 2Ship. The checkbox "Treasure Shop Full
  Maze" (Enhancements > Minigames, Majora's Mask block) is now a list, "Treasure Shop Maze", with Off, Full Height and
  Tiered; Off is the default. Full Height is what the ticked checkbox did, and a ticked checkbox now shows as Full
  Height. Tiered raises the back row of the maze highest and each row toward the entrance a little lower, so the front
  rows do not hide the rest. The option acts only while the Treasure Chest Shop game's timer runs.
- **Majora's Mask: dropping a spoiler file shows a notification** (issue #1755), from 2Ship. When you drop a Majora's
  Mask randomizer spoiler file on the window, "Spoiler file loaded" (or "Failed to load file") now shows as a
  notification, in the notification corner and for as long as notifications last (10 seconds by default), with the
  notification sound unless notifications are muted. Before, the text stayed for 30 seconds.
- **Ocarina of Time: Minimum Heat/Water Timer** (issue #1747), from Ship of Harkinian. A new slider on Enhancements >
  Difficulty, under Switch Timer Multiplier, from 0 to 150 seconds; 0, the default, turns it off. Above 0, the heat
  timer (in Death Mountain Crater, or the Fire Temple without the Goron Tunic) and the underwater timer start at no
  less than that many seconds, then count down as usual. It has no effect in Majora's Mask.
- **Ocarina of Time: a skipped cutscene moves the clock as the cutscene would** (issue #1747), from Ship of Harkinian.
  When one of these cutscenes is skipped, the time of day now moves as it would have during the cutscene: learning the
  Sun's Song (always skipped in a randomizer file), Impa's escort out of the castle, Zelda fleeing the castle, an owl
  flight from Lake Hylia or Death Mountain Trail, the Fire Arrows at Lake Hylia, and an area's first-visit cutscene
  where time runs. Before, learning the Sun's Song and the owl flights left the clock where it was, Impa's escort set
  noon and Zelda's flight set about 7:00. Majora's Mask's clock is not affected.
- **Ocarina of Time: switches, the Water Temple gate and magic beans without the wait** (issue #1749), from Ship of
  Harkinian. Both options are on Enhancements > Skips & Speed-ups, on by default in a randomizer file and off otherwise.
  Nobody has tried this in a running game.
  - With Skip One Point Cutscenes on, sun switches, the rock a Bombchu breaks to let light into the Spirit Temple and
    the Water Temple gate in Lake Hylia react at once, and crystal switches no longer wait before they settle.
  - The gate, the rock and the sun switches in two rooms of the Spirit Temple followed Skip Misc Interactions before.
    With that option on and Skip One Point Cutscenes off, their waits play again.
  - With Skip Misc Interactions on, Link and the soil no longer wait while he plants a magic bean.
- **Settings > Presets: custom presets can be edited** (issue #1733), from Ship of Harkinian. Each custom preset now has
  an Edit button between Apply and Delete. It opens the New Preset window with the preset's name and the sections
  ticked on its row; Save stores your current settings for the ticked sections under that name, and a new name renames
  the preset. Presets are now saved with a settings version. When any section of an older custom preset is applied
  (issue #1934), or an older settings file is dropped on the window, its old settings are converted after they are
  loaded; for example, an older preset with Skip Child Zelda on now gives Zelda's Letter at the start and Skip Waking
  Talon. Nobody has tried Edit, a rename or an older preset by hand.
- **Ocarina of Time: Ivan the Fairy reworked** (issue #1751), from Ship of Harkinian. With Ivan the Fairy (Coop Mode)
  on (Enhancements > Extra Modes; off by default), Ivan now appears as soon as the option is ticked and leaves as soon
  as it is cleared, instead of at the next area. His Farore's Wind is now a gust that pushes Link away from him while
  held, costing magic, instead of letting Link float. His Megaton Hammer now hits things, and he can break pots,
  crates, grass, rocks and bombable walls even far from Link. No Ivan appears in Majora's Mask.
- **Ocarina of Time: Enemy Randomizer replaces fewer enemies** (issue #1748), from Ship of Harkinian. With Enemy
  Randomizer on (Enhancements > Extra Modes; off by default), only the enemies an area places when it loads, and a few
  particular spawns such as Dark Link and Hyrule Field's Stalchildren, are replaced. Enemies that appear during play,
  such as the larvae Queen Gohma lays or those a flying Peahat drops, are no longer replaced. The young of a Bari, and
  those a Peahat releases when it is hit on the ground, still are (next entry). Nobody has checked this in a running
  game.
- **Ocarina of Time: Enemy Randomizer rooms that can be cleared** (issue #1748), from Ship of Harkinian. All of this
  acts only while Enemy Randomizer is on, and nobody has tried it in a running game.
  - New checkbox Enemies Walk over Voidout Pits (Enhancements > Extra Modes, above the Enemy List; off by default). In
    rooms you must clear and in timed rooms, a ground enemy over a pit or floor that would void Link out is lifted to
    the height of the floor Link stands on and walks on air there.
  - In the same rooms, an enemy that ends up far below Link is now removed, so the room can still be cleared. This needs
    no checkbox. Keese and Guays are never removed.
  - Six more rooms count as rooms to clear, so they no longer get enemies that are hard or impossible to kill there: one
    in the Spirit Temple, two in the Fire Temple, and in Master Quest one each in Dodongo's Cavern, Inside Jabu-Jabu's
    Belly and the Fire Temple.
  - Dark Link can now appear in Death Mountain Crater, in the lava room of Gerudo Training Ground and in the Bottom of
    the Well's room with holes; before, he was kept out of them. Queen Gohma's room accepts more kinds of enemies than
    before, but the larvae she lays are no longer replaced (entry above). Stalfos no longer appear in one room of the
    Spirit Temple's child side, where they jumped out of bounds. In one room of the Master Quest Fire Temple, the first
    enemy is never a Lizalfos, Dinolfos, Bari, Skulltula or Peahat, which got stuck in the room above.
  - A Peahat that is hit on the ground still releases up to three random enemies instead of its larvae. Now, when one of
    them dies, it can release another, as it does with its larvae, and with Random (Seeded) they are the same each time.
    The same now holds for the three small jellyfish of a Bari, which were random before, and none of them can be
    another Bari.
  - With Random (Seeded), some places hold another enemy than in `v0.5.3-alpha`.
- **Mod packs: more models can be replaced** (issues #1750, #1737), from Ship of Harkinian and 2Ship. Where a pack lacks
  one of these models, the one used before stays, except where an entry below says otherwise. No test loads a pack, and
  nobody has looked at one in a running game.
  - Ocarina of Time draws custom equipment the way Ship of Harkinian now does: the pack's models are put in place each
    time Link is drawn. The sword on Link's back follows the sword he has equipped, so putting Deku Sticks on B no
    longer drops or changes it. The sword in his hand follows the item on B.
  - Link's bow, slingshot, hookshot and longshot can have their own first-person models, and the Longshot its own tip
    and chain. If a pack has one of these weapons but no first-person hand, the weapon shows with no hand in first
    person.
  - Link's body and hands can have a different model for each tunic, his hands in first person too.
  - The bottle in Link's hand and everything it can hold can have their own models. A pack's own bottle looks empty when
    it holds something the pack has no model for.
  - Adult Link can have his own models of the eight Ocarina of Time masks; until now he wore the child's. Invisible
    Bunny Hood does not hide such a pack's Bunny Hood on him. This does not let him wear a mask: for that, see Masks
    Equippable as Adult under Enhancements > Items.
  - A Majora's Mask pack can give Fierce Deity Link his own sheath: one model with the sword in it and one that is
    empty, for when he holds his sword. The pack needs both; with only one, nothing changes.
  - Two things change without a pack, while Enable Mods is on (the default). When Link drinks from a full bottle of Lon
    Lon Milk in Ocarina of Time, the bottle in his hand shows the milk that is left at the end instead of looking empty;
    the bottle among your items was already half full. And turning Enable Mods on or off puts the Cosmetics Editor's
    colours back on the newly loaded models.
- **Time Splits: a failed save no longer wipes your lists** (issue #1467), from Ship of Harkinian. Ocarina of Time's
  Time Splits window now saves a list to `timesplitdata.json` through a temporary file, so a crash or a full disk while
  saving a list no longer loses every saved list. If such a save fails, the old file stays and an error line goes to
  the log. Deleting a list still rewrites the file directly.
- **Mod Menu and Save Editor** (issue #1752), from Ship of Harkinian. In Ocarina of Time's Mod Menu, enabled mods can
  be selected several at a time (Ctrl-click, Shift-click, or dragging a box in empty space) and dragged together to
  a new place in the order; as before, a new order applies after Apply & Close and a restart. The Save Editor's Player
  tab gains a search box for the player state flags, and in the Flags tab's search results clicking a flag's name
  toggles it.
- **Small fixes from Ship of Harkinian** (issue #1746). In Ocarina of Time's advanced resolution settings, the Integer
  Scale slider's maximum can now go above 6 when the window is large enough, instead of staying at 6, and a negative
  Vertical Pixel Count is set to 240 instead of 4320. Text-to-speech no longer cuts off long numbers it reads in the
  pause menu. Gameplay Stats no longer shows an empty tooltip box on rows without a tooltip. In Dev Tools > General,
  Ocarina of Time's Log Level row now shows while Debug Mode is off, as in Ship of Harkinian.
- **More fixes from Ship of Harkinian** (issues #1749, #1746, #1917), all in Ocarina of Time. Tests cover most of them
  without a running game, but not the fixes for the ice, Ask to Equip New Items and Skip Boss Introductions. Nobody has
  checked any of them in play.
  - Text to Speech no longer crashes the game when the pause menu's cursor reaches Roc's Feather, the Blast Mask or the
    Stone Mask; it now reads their names. It also names the grounds of Ganon's Castle, which it skipped, and in English
    it calls the inside "Inside Ganon's Castle".
  - Arrow Cycle (Enhancements > Items) skips a magic arrow you do not have the magic for, works for adult Link only
    unless Timeless Equipment is on, and is now also off in the Shooting Gallery. The buttons no longer flash.
  - Exit Market at Night (Enhancements > Quality of Life) no longer changes what other night guards say, such as the one
    at Kakariko Village's gate.
  - The Infinite Ammo cheat fills Bombchus only up to the size of your Bombchu Bag when Bombchu Bag is on Progressive
    Bags. Before, it always gave 50, and with Bombchus shared the surplus reached Majora's Mask.
  - Containers Match Contents now treats Bombchus you already have and a second bottle as lesser items, and small keys
    as junk once you hold the Skeleton Key, in chests, crates, trees, pots and grass, as it already did in icicles and
    rocks. Before, pots and grass followed none of these rules, and chests, crates and trees showed such Bombchus as
    junk and ignored the Skeleton Key.
  - The chime that tells you a time saver has skipped something waits about six seconds before it sounds again. That
    wait no longer runs while the game is paused, and it starts afresh in each area, so a chime just before you change
    area no longer silences one just after.
  - With Skip Story Cutscenes on (Enhancements > Skips & Speed-ups; on by default in a randomizer file), or with dungeon
    or boss entrances shuffled, the end credits no longer drop Link at a blue warp's destination.
  - Gameplay Stats: with RTA Timing on, the time of Ganon's defeat could be stored as zero. It no longer is.
  - With Gold Skulltula Tokens ticked under Item Count Messages, the first token says "1 token".
  - The ice of Twinrova, the Freezards and frozen enemies needs less graphics memory at high frame rates. Its moving
    texture now changes at the game's own 20 frames a second.
  - With Link as Default File Name on (Enhancements > Skips & Speed-ups), the cursor of the name entry starts on END, so
    one press accepts the name.
  - Ask to Equip New Items (Enhancements > Items): answering Yes for a sword now also tells the game that Link has a
    sword again, as equipping it on the pause menu does.
  - With Skip Boss Introductions on (Enhancements > Skips & Speed-ups; on by default in a randomizer file), Link no
    longer slides on when he enters Ganon's arena at high speed (a superslide).
  - With a custom music pack that uses streamed (recorded) tracks, the background music no longer goes silent for good
    once an enemy has come near and the battle music has faded in, or once you have come near Saria's Song in the Lost
    Woods.
  - Link Sword Scale (Enhancements > Cosmetics Editor, Silly tab; 1.0x by default): once the slider had been moved,
    setting it back to 1.0x by hand left the sword shifted along Link's hand. Now 1.0x draws the sword as normal. At
    other sizes the sword sits in a different place than before: above 1.0x it is shifted less, and below 1.0x it is
    shifted the other way. Its Reset button already put the sword right.
  - With Skip Misc Interactions on (Enhancements > Skips & Speed-ups), the Great Fairy outside Ganon's Castle now really
    gives Double Defense in a file without the randomizer. Before, her skipped scene gave nothing there.
  - The Speed Modifier's Multiplier (Enhancements > Cheats) now goes down to 1%; before, its lowest value was 100%. Its
    label no longer reads "Nultiplier".
  - With Customize Behavior on under Fishing (Enhancements > Minigames) and no record yet at Link's age, the pond's
    owner names your Child or Adult Minimum Weight as the record to beat, not always 6 or 7 pounds.
  - Dropping a settings file on the window now updates Randomizer > Locations and Randomizer > Tricks/Glitches at once.
  - In the Audio Editor (Enhancements > Audio Editor), Ocarina of Time's Randomize All and Randomize All Groups buttons,
    and Automatically Randomize All Music and Sound Effects on On New Scene or On File Load, now shuffle differently
    each time. Before, they started from the same point every time RedShipBlueShip started, so each session went through
    the same shuffles, and after a seeded pass (On File Load (Seeded) or On Rando Gen Only) they went on from that seed.
    The seeded choices are unchanged, and Manual stays the default.
- **Ocarina of Time: Blue Fire Arrows, the extra reticles, Text Speed and Better Owl work through hooks** (issue
  #1753), from Ship of Harkinian. These options should work as before; nobody has played with them yet. Two
  differences: with Blue Fire Arrows on, an ice-arrow hit now melts red ice even when the arrow itself is gone in the
  same frame; and at Text Speed 1 (the default) a quick-text block in a text box is handled as in the original game,
  without Ship of Harkinian's extra check.
- **Majora's Mask: Better Owl Warp Menu** (issue #1754), from 2Ship. A new checkbox in the Majora's Mask block of
  Enhancements > Items > Ocarina, after Pause Owl Warp; off by default. With it on, when you choose an Owl Statue to
  warp to, on the Song of Soaring map or on the pause menu's map with Pause Owl Warp, the cursor moves to an activated
  statue in the direction you push the Control Stick, instead of stepping through the statues in a fixed order.
- **Ocarina of Time: hide quests in File Select** (issue #1747), from Ship of Harkinian. Enhancements > Graphics has
  a new File Select heading after the UI rows.
  - More Info in File Select and Enable Passage of Time on File Select moved under it as More Info and Enable Passage
    of Time. Your settings for them are carried over the first time this version starts, a custom preset saved by an
    older version still sets them, and the three curated Enhancements presets use the new names.
  - Four new checkboxes follow, all off by default: Hide Original, Hide Master Quest, Hide Randomizer and Hide Boss
    Rush. Each hides that quest from File Select's quest menu. Hide Original can be ticked only while the original
    archive is loaded and Hide Master Quest only while the Master Quest archive is loaded, and the menu does not let
    you hide the last quest left visible (these menu limits have not been checked in a running game).
  - When only one quest is visible, File Select skips the quest menu and goes on as if you had picked that quest.
- **Ocarina of Time: Kokiri Draw Distance is now Disable Kokiri Fade** (issue #1753), from Ship of Harkinian. The
  checkbox under Draw Distance on Enhancements > Graphics, shown while Increase Actor Draw Distance is above 1x, has a
  new name and keeps your setting.
  - With it on, Mido now also stays visible in Kokiri Forest after the Great Deku Tree's death; before, he still faded
    there at a short distance until you talked to him.
  - With it off, one of the Kokiri children now fades in from a little farther away than before (240 instead of 180).
- **Ocarina of Time: save states on Ship of Harkinian's newer code** (issue #1752). The small pieces of data that
  individual actors and engine parts keep for themselves are now saved and restored by those parts; the rest of a save
  state is copied as before. What a state holds changes in four small ways: the Zora's River frogs' state and the
  Gohma Larvae's spawn count, which a state saved but never put back, are now restored when you load it, and the eye
  switches' count and one camera value are now saved too.
- **Ocarina of Time: Remote Bombchu** (issue #1747), from Ship of Harkinian. A new checkbox on Enhancements > Items,
  first under Explosives; off by default. With it on, you steer a Bombchu once you have dropped it: the Control Stick
  steers, B detonates it, and A gives control back to Link, who stands still until you press A or the Bombchu explodes.
  The camera follows the Bombchu. Majora's Mask keeps its own checkbox, Remote Bombchu Control, and each acts in its own
  game only. Nobody has steered one in a running game.
- **Ocarina of Time: Pause Warp waits until Link can play** (issue #1917), from Ship of Harkinian. With Pause Warp on
  (Enhancements > Quality of Life; off by default), choosing a warp song on the pause menu now closes the menu first,
  and the song plays only if Link could take out the ocarina where he is. Before, the warp began at once, even in
  mid-air or while he swam. Nobody has tried this in a running game.
  - If he still cannot play after a few frames, "Can't play the Ocarina here!" shows for a moment and closes by itself.
  - Where warp songs are blocked, the song plays and the game's own refusal follows, as when you play the song on the
    ocarina. Before, Pause Warp took Link away from such places too.
  - Pressing A while the cursor is on one of the menu's page arrows no longer starts a warp.
- **Ocarina of Time: moving in first person needs Right Stick Aiming** (issue #1753), from Ship of Harkinian. "Allow
  moving while in first-person mode" (in the Bindings window, under Camera Controls, right below Right Stick Aiming; off
  by default) now works only while Right Stick Aiming is on. Nobody has moved in first person with it in a running game
  yet.
  - Before, with the option ticked and Right Stick Aiming off, the left stick moved Link and could not aim, and the menu
    did not show the row. Now the left stick aims again, and the row is greyed out and says why.
  - Link now gathers speed and slows down as he does outside first person, instead of being pushed at a fixed speed. In
    water he moves at swimming speed, not at his speed on land, and the Bunny Hood speeds him up on land only.
  - Majora's Mask has its own "MM Allow moving while in first-person mode", which does not change.
- **Ocarina of Time: One-Hit Gold Skulltulas** (issue #1917), from Ship of Harkinian. A new checkbox on Enhancements >
  Skips & Speed-ups, under Misc; off by default. With it on, any attack kills a Gold Skulltula in one hit. One that is
  already there when you tick it needs its usual hits until the area loads again. Nobody has played with it yet.
- **Ocarina of Time: shops and the Market without pre-rendered backgrounds** (issues #1749, #1917), from Ship of
  Harkinian. Nobody has looked at these in a running game.
  - With Disable 2D Pre-Rendered Scenes on (Enhancements > Graphics; off by default), the Bombchu Shop loses its flat
    background too, as the other shops did.
  - With the same option, the Market of Link's childhood, its entrance and the outside of the Temple of Time always have
    clear weather, and the sun and moon show there and in the Back Alley. Before, they could keep the weather of the
    area you came from.
  - With Disable Fixed Camera on as well, the free camera works in eight shops where it did not: the Kokiri, Goron and
    Zora Shops, the Potion Shops in Kakariko and the Market, the Bombchu Shop, the Happy Mask Shop and the Bazaar. After
    you have browsed the shelves it goes back to where it was.
  - With Disable Fixed Camera on as well, the free camera now also stays when you talk to the person on the balcony
    above the Bombchu Bowling Alley, in the Market of Link's childhood by day. Before, the camera switched to a fixed
    view there.
- **Ocarina of Time: Crowd Control effects wait their turn** (issue #1917), from Ship of Harkinian. Nobody has tried a
  live Crowd Control session with these changes.
  - An effect now starts on the next frame of Ocarina of Time, not in the middle of one. In a paired file, an effect
    that arrives while you are in Majora's Mask waits until you are back, and a timed effect does not count down
    meanwhile. The timer on Crowd Control's own overlay does keep running.
  - Disable (Network > Crowd Control) now ends the timed effects that are still on. Before, they stayed.
  - An effect that takes ammo never takes more than you have. Before, taking Bombchus could leave their count below
    zero, which could crash the game.
  - A request without a viewer's name, or for an effect the game does not know, is ignored. Before, an unknown effect
    started a Cucco storm.
  - The game now tells Crowd Control its version. It is Ship of Harkinian's version, not this project's.
- **Ocarina of Time: Anchor ignores numbers that point at nothing** (issue #1917), from Ship of Harkinian. In online
  play through Anchor (Network > Anchor), a number from another player's game that points at nothing, such as a check, a
  flag, a scene, a room, an entrance, a sound or a randomizer item, is now ignored. Before, such a number could change
  the wrong part of your save or crash the game. A player update with such a number is dropped as a whole, and a
  teleport to a room the area does not have puts Link in the room he enters by. This build checks more of these numbers
  than Ship of Harkinian does. The Anchor page is greyed out in this build ("Paired Worlds Not Supported Yet"), so this
  matters only if your settings already had Anchor switched on, which still connects when the game starts. Nobody has
  played online with this.
- **Majora's Mask: Boss Health Multiplier, Goron Spikes Require Shield and Curiosity Shop Refills** (issue #1755), from
  2Ship. Three more options that act in Majora's Mask only, sit in the Majora's Mask block of the page named, and change
  nothing until you set them. The first start of RedShipBlueShip imports your 2Ship settings, these three options among
  them; if you have started any earlier version, that import has already run, so set them here. Nobody has played with
  them yet.
  - **Boss Health Multiplier** (Enhancements > Difficulty; 1x, 1.25x, 1.50x, 1.75x or 2x; 1x by default). It multiplies
    the health of Odolwa, Goht, Gyorg, Twinmold and Majora: at 2x they have twice their usual health. Odolwa's bugs and
    Majora's remains count as bosses here. Going from 1x to a higher value during a fight multiplies the health the boss
    has left at once; any other change takes effect when the area is loaded again. With Enemy Health Bars on, the bar of
    such a boss stays inside its box.
  - **Goron Spikes Require Shield** (Enhancements > Items, under Masks; off by default). Goron Link builds up and keeps
    his spikes only while you hold R as he rolls.
  - **Curiosity Shop Refills** (Enhancements > Difficulty; off by default). The free spots on the Curiosity Shop's shelf
    offer up to three refills for an empty bottle: a Seahorse for 100 Rupees, Gold Dust for 200 and Chateau Romani for
    200. Gold Dust and Chateau Romani appear once you have got their bottles. A refill is not offered while you still
    carry that item in a bottle, and without an empty bottle the shopkeeper refuses it with the error sound. The
    Seahorse appears once you have the Ocarina, the Zora Mask, the Pictograph Box and a way to Great Bay (Epona's Song,
    or the Song of Soaring with an Owl Statue there); with Shuffle Swim in a randomizer file it also needs Swim. A
    refill does not take the place of the third day's special item. In a paired file, Gold Dust and Chateau Romani are
    not offered when their bottle was placed in Ocarina of Time.
  - With Ammo Buyback Options on Full Price or Half Price, the Curiosity Shop also buys a bottled Seahorse, for 50 or 25
    Rupees, and gives the bottle back. Switching games with F10 in the middle of any sale under Ammo Buyback Options no
    longer leaves B and C-Up blocked when you come back.
- **Majora's Mask: MM No Random Drops leaves stray fairies alone** (issue #1917), from 2Ship. With that option on
  (Enhancements > Difficulty, under Drops; off by default), the stray fairies in pots and the like did not come out, so
  those in Woodfall Temple and Great Bay Temple could not all be found. Now they do. Every other drop is blocked as
  before. Nobody has broken such a pot in a running game.
- **Majora's Mask: Persistent Bunny Hood is kept per file** (issue #1755), from 2Ship. With Persistent Bunny Hood on
  (Enhancements > Items > Masks, Majora's Mask block), the hood you switched on was on in every file that had the Bunny
  Hood. It now belongs to the file: it stays on there through saving, the Song of Time, a death and a visit to Hyrule,
  and it is off in a new file. After the update it is off in every file until you switch it on there. Switching the
  option off takes the hood off in the file you are playing. Nobody has tried this across files in a running game.
- **Majora's Mask: Extra Powder Kegs** (issue #1755), from 2Ship. A new checkbox in the Majora's Mask block of
  Enhancements > Difficulty, between Ammo Buyback Options and Curiosity Shop Refills; off by default. With it on, Link
  can carry three Powder Kegs instead of one. The Gorons say "three", and the number of kegs turns green at three. If
  you switch it off with more than one keg, you keep them until you use one or get another; then one is left. Nobody has
  carried three in a running game yet.
- **Hint Tracker: the search box finds the words of a hint you have read** (issue #1937), from Ship of Harkinian. The
  search box of the Hint Tracker (Randomizer > Hint Tracker) now also looks at the text of a hint you have read wherever
  the window shows that text: in both games' panes, in the Locations view and in the Journal. Before, it looked only at
  a hint's name and the name of its group. In the Journal, a Way of the Hero or Foolish hint shown as a line of area
  names is still found by those names only. It never looks at the text of a hint you have not read, so a search cannot
  give one away. Nobody has tried it in a running game.
- **Outdated game archives are removed from every folder** (issue #1732), from Ship of Harkinian. When `oot.o2r` or
  `oot-mq.o2r` was made by an incompatible version, the game now deletes both files from its data folder and its install
  folder as well as from the folder it was started in, and you extract them again. If it cannot delete one, it asks you
  to delete them yourself and closes. Before, it told you to extract the game again even when the old file was still
  there. Nobody has started this version with a real outdated archive.
- **Item Tracker: Ocarina of Time's Bombchus count like a bag** (issue #1749), from Ship of Harkinian. Ocarina of Time's
  Bombchus now follow Ammo/Capacity Tracking (Randomizer > Item Tracker, under Item Tracker Settings; Current Capacity
  by default) as the bomb bag does. With Bombchu Bag on Progressive Bags, their capacity is the size of your bag: 20, 30
  or 50. With any other Bombchu Bag setting, and in a file without the randomizer, it is 50. So by default the Bombchus
  cell now shows how many Bombchus Link can carry, where it showed how many he held. Current Ammo and Current Ammo /
  Current Capacity show the number held. Majora's Mask's Bombchus cell still shows how many Link holds. Nobody has
  looked at it in a running game.

### Build and tests

- **Spirit Temple logic: one term that could never matter is gone** (issue #1797). The logic for checks that a child
  collects in rooms both ages can reach named the adult's reverse-entry rule without ever evaluating it, so that term
  was always true. It is removed, and new logic tests pin the small-key counts around it: the Master Quest like-like pot
  and north climb chest stay in logic with 6 small keys. No world and no check's logic changes.
- **Groundwork: a started shared item is recorded as Link's Pocket** (issue #1860). The saved table behind the hints
  that name a shared item's place now records a shared item that Ocarina of Time starts with as being in Link's Pocket
  when no copy of it is placed in either game, as OoTMM answers. With Majora's Mask's Plentiful Items its spare copy is
  placed, and the table records where that copy is instead. No hint in this version reads a Link's Pocket entry: the
  only Majora's Mask hint that asks about a shared item is the Song of Soaring engraving, and Ocarina of Time has no
  option to start with that song. So no text changes yet. A test now creates a whole world in which Ocarina of Time
  starts with a shared item while Majora's Mask uses Plentiful Items.
- **Developer tools from Ship of Harkinian** (issues #1746, #1751). In Ocarina of Time's developer console, `set_slot`
  now refuses a save-state slot other than 0, 1 or 2 with "Invalid slot passed. Slot must be between 0 and 2"; before,
  it accepted 3, and a number such as 256 wrapped around to slot 0. This comes from reading the code; nobody has tried
  the command in a running game. Ivan the Fairy's actor is now added to the game's
  actor list the first time Ivan appears, instead of when the game starts.
- **The shared Sun's Song and Saria's Song are played by an integration test** (issue #1587). The row
  `IntMMSharedSunSaria` turns the two rules on through their own settings, creates a world and gives Ocarina of Time its
  own Sun's Song and Saria's Song. In Majora's Mask, in a running game, it then plays both. The Sun's Song must show its
  played text and speed the clock up until past 18:00. Saria's Song must end without Majora's Mask's "You can't use that
  song here" text or any extra prompt, and must still be owned afterwards. It must also show its own played text, play
  no Saria's Song fanfare, and start the Saria's Song tune as background music once that text closes. The row sees
  which tune is playing where, not what a player hears.
- **Developer and documentation changes from Ship of Harkinian** (issues #1747, #1748, #1732). An Ocarina of Time debug
  save file (Dev Tools) now starts with every randomizer ability (swimming, climbing, crawling, grabbing, opening
  chests, the six languages, the Child's Wallet, the five ocarina buttons and the Fishing Pole), with Nayru's Love,
  Roc's Feather and the bean souls. Ocarina of Time's save code hands each save to its writers in a new way; what a save
  holds does not change. `BUILDING.md`, `CUSTOM_MUSIC.md` and `VERSIONING.md` take Ship of Harkinian's documentation
  updates.
- **Build and code hygiene from Ship of Harkinian** (issue #1732). Eight small upstream changes. When RedShipBlueShip
  is started from a terminal on Linux or macOS, the console log shows each line's level in colour; the Windows release
  has no console, and the log file in `logs/` is unchanged. A debug log line about unmatched colour marks in custom
  messages prints its text instead of a literal "%s"; that line is written only when the log level is Debug or Trace.
  Ocarina of Time's cutscene loader no longer copies a shared pointer each time one of its four small read helpers
  runs. On Linux and macOS the math library is linked explicitly, and configuring no longer warns about a CMake package
  named PkgConf that does not exist; opusfile is found as before. The install rules also drop a leading "./" from their
  paths, which moves no installed file. When a source file is added to or removed from Ocarina of Time's include, soh
  or src folders, the build now re-runs CMake's configure step by itself, so nobody has to re-run it by hand. Git now
  ignores a local `.clangd` file. The helper that writes a fixed-point identity matrix is corrected; nothing in either
  game reaches it today. A new test row, `OoTGuMtxIdent`, calls that helper directly, without a running game, and checks
  the fixed-point identity it writes and the round trip of -1.5 and 0.25 through the matrix conversions. No world, save
  or option changes.
- **Randomizer clean-ups from Ship of Harkinian** (issue #1749). How the Ocarina of Time randomizer stores its texts and
  tells its regions apart follows Ship of Harkinian's newer code, which makes later imports easier. Nothing a player
  sees changes.
- **Small clean-ups from Ship of Harkinian** (issue #1748). The readers of spoiler logs and of tracker presets no longer
  copy the whole file each time they read part of it. A solo Ocarina of Time spoiler log that lacks an optional section
  still loads, and one without its "seed" or "finalSeed" entry is still refused, with only a line in the log, as before.
  The look-up behind the swim-void respawn in the Ocarina of Time randomizer is simpler and behaves the same. Ship of
  Harkinian's own Item Tracker window is never shown to players in this build: it stays because its set-up feeds the
  Item Tracker you do see, and the UI snapshot test draws it for reference. That window now hides Greg outside
  randomizer files, hides the Fishing Pole, Bean Souls, Jabber Nuts and Ocarina Buttons unless they are shuffled, and
  hides Overworld Keys unless Lock Overworld Doors is on. Nothing a player sees changes. Two new test rows in the
  randomizer tier cover part of this: one checks that six of the eight spoiler-log readers accept a log with sections
  missing and that a log without its seed is refused; the other checks that Greg, Jabber Nuts and the Fishing Pole are
  left out of that window's main panel when their condition is not met.
- **More clean-ups from Ship of Harkinian** (issues #1917, #1746). Nothing a player sees changes.
  - Ship of Harkinian's own Item Tracker and Hint Tracker windows, which players never see here, take three more
    upstream changes: where Greg and the Fishing Pole go when the Misc items sit in the main window, when the main
    window opens, and a search that also matches the text of hints you have read. The trackers you do see are not
    changed by this.
  - The printer for on-screen debug text skips a byte that cannot begin a character, instead of reading an undefined
    value.
  - The Linux AppImage is now packaged with linuxdeploy 1-alpha-20251107-1. Nobody has started an AppImage made this way
    on a real machine.

# Release notes: v0.5.3-alpha ("Ellen Delta")

**Status:** released on 2026-11-20. The tag `v0.5.3-alpha` is on `main`, on the commit that brought this text.
**Version:** `v0.5.3-alpha`, codename "Ellen Delta" (`src/common/rsbs_version.h`). Under
[`VERSIONING.md`](VERSIONING.md) the number is a `z` bump, so it keeps the film character ("Ellen") and takes the
next NATO phonetic code word, Delta. A build's window title reads
`RedShipBlueShip v0.5.3-alpha+<commit> (Ellen Delta)`. Saves written by this version are save format 6; seeds come
from generator 7.
**Last release:** `v0.5.2-alpha` ("Ellen Charlie"), tagged 2026-11-19. Its notes follow this section.
**Covers:** everything merged after `v0.5.2-alpha`. Numbers in parentheses are issues of this project.
**Get it:** the [release page](https://github.com/penelopeduncan/redshipblueship/releases/tag/v0.5.3-alpha) carries
`redshipblueship-v0.5.3-alpha-windows.zip`, `redshipblueship-v0.5.3-alpha-linux.AppImage` and
`redshipblueship-v0.5.3-alpha-macos.dmg`.

## Since v0.5.2-alpha

### Read this first

- **This release corrects logic rules that `v0.5.2-alpha` shipped with** (issue #1793). A review had found them before
  `v0.5.2-alpha` was released, and the finding was not acted on in time. Most apply only under non-default settings:
  Master Quest dungeons, the Voidout Collection trick, or Masks as Adult. One can matter with the default settings:
  the Gold Skulltula on the frozen waterfall in Zora's Domain, whose token counts toward the Skulltula House rewards.
  In a seed made with `v0.5.2-alpha`, logic may have expected something that does not work in those places.
- **Updating does not repair a file in progress.** A paired file keeps the world it was created with, and this version
  opens it as it is. Only a new seed, in a new file, is made with the corrected logic. If you think a `v0.5.2-alpha`
  seed is asking for something impossible in one of the places below, start a new one.
- **Seeds come from generator 7.** A seed package exported by `v0.5.2-alpha` is refused ("Seed package from another
  generator"), so generate the seed again. With the default settings the pinned test seeds place every item and word
  every hint as they did in `v0.5.2-alpha`; another seed can differ where the frozen-waterfall Skulltula's rule
  mattered. The save format did not change.

### Ocarina of Time randomizer

- **Voidout Collection asks that you survive every real void-out** (issue #1793). With the trick on, the three hearts
  in the Shadow Trial of Ganon's Castle, and a silver rupee in the Master Quest Fire Trial, were in logic even when
  the void-out would kill Link (one-hit KO, or one heart without Double Defense, in either case with no fairy). They
  now need what the trick's other void-outs need.
- **Master Quest Ganon's Castle: the Shadow Trial's silver rupees** (issue #1793). Logic counted them as collected
  with the Lens of Truth (or its trick) and only the Hover Boots, or only the Bunny Hood effect. Those ways now also
  need an adult with the Fairy Bow and the trick "Shadow Trial MQ Torch with Bow", as the exit beside them already
  did.
- **Master Quest Gerudo Training Ground: the far lava platform** (issue #1793). With Masks as Adult on and Bunny Hood
  Effect off, logic expected a Bunny Hood jump that gave no boost. The rule now asks for the Bunny Hood effect.
- **Master Quest Spirit Temple: one Bunny Hood jump is no longer in logic** (issue #1793): from the statue's head back
  to the inner right hand. It could only have counted with Masks as Adult and Bunny Hood Effect on.
- **The Gold Skulltula on the frozen waterfall in Zora's Domain no longer counts bombs** (issue #1793). The rule says
  the terrain blocks bomb throws, but an adult with magic and bombs was in logic. This is the correction that can
  matter with the default settings. Bombchus still count. OoTMM does count bombs here; this build takes the stricter
  rule until someone has tried it.

### Fixes

- **Item text** (issue #1793). In French the Zora's Sapphire read "leSaphir Zora"; in English a hint could read
  "theGreat Deku Tree Map". Both articles are corrected. The description of the trick "Dodongo's Cavern Dodongo with
  Goron Bracelet and Bunnyhovers" now calls the option by its name, Bunny Hood Effect.

### Build and tests

- **CI: the registrar check also requires the Deku Butler fix's registrar** (from `v0.5.2-alpha`'s Majora's Mask
  fixes). Nothing in the game changes.

# Release notes: v0.5.2-alpha ("Ellen Charlie")

**Status:** released on 2026-11-19. The tag `v0.5.2-alpha` is on `main` at `60637a0fc`.
**Version:** `v0.5.2-alpha`, codename "Ellen Charlie" (`src/common/rsbs_version.h`). Under
[`VERSIONING.md`](VERSIONING.md) the number is a `z` bump, so it keeps the film character ("Ellen") and takes the
next NATO phonetic code word, Charlie. A build's window title reads
`RedShipBlueShip v0.5.2-alpha+<commit> (Ellen Charlie)`. Saves written by this version are save format 6; seeds come
from generator 6.
**Last release:** `v0.5.1-alpha` ("Ellen Bravo"), tagged 2026-11-16. Its notes follow this section.
**Next release:** `v0.5.3-alpha` ("Ellen Delta") corrects logic rules of this one; see the section above.
**Covers:** everything merged after `v0.5.1-alpha`. Numbers in parentheses are issues of this project, or pull
requests of Ship of Harkinian (SoH) or 2Ship2Harkinian (2Ship) where those are named.
**Get it:** the [release page](https://github.com/penelopeduncan/redshipblueship/releases/tag/v0.5.2-alpha) carries
`redshipblueship-v0.5.2-alpha-windows.zip`, `redshipblueship-v0.5.2-alpha-linux.AppImage` and
`redshipblueship-v0.5.2-alpha-macos.dmg`.

## Since v0.5.1-alpha

### Read this first

- **Seeds come from generator 6.** The same seed and settings can make a different world than `v0.5.1-alpha` made,
  with the default settings too. The Death Mountain Crater and Fire Trial reworks, the dungeon logic reworks, the
  stricter Gold Skulltula outside Ganon's Castle, the stick and nut bag gating of Majora's Mask and its new Moon
  Crash default each move items (all are described below). A seed package exported by `v0.5.1-alpha` is refused
  ("Seed package from another generator"), so generate the seed again.
- **Save files from `v0.5.1-alpha` still open, but there is no way back.** The save format did not change. Once
  this version saves a `v0.5.1-alpha` file, `v0.5.1-alpha` refuses it ("File made by another build"), so copy
  `Save/` first if you may go back. If you do open such a file in `v0.5.1-alpha`, that build also renames the
  file's cross-game save aside, and you must rename it back before this version opens the file again (see "Back
  up your saves" in the known issues). A file keeps the rules it was created with. An older file keeps the Moon
  Crash Behavior it was made with: Last Save, unless you chose New Cycle or Shared Song of Time is on, which
  always makes it New Cycle. In an older file the Deku Stick Bag and Deku Nut Bag shuffles gate Ocarina of Time
  only, as they did when it was made.
- **Loading an older file can change your Majora's Mask settings.** Loading a file puts its Majora's Mask settings
  back into the menu, and a message lists what changed ("Restored for Majora's Mask"). This is not new, but it now
  matters more: loading any file made before this version turns Shuffle Ocarina off, and if that file was made
  with Last Save it also sets Moon Crash Behavior to Last Save. The next file you create uses those values, so
  check them before you create one.

### Cross-game randomizer

- **The Deku Stick Bag and Deku Nut Bag shuffles gate both games** (issue #1652). With Shuffle Deku Stick Bag or
  Shuffle Deku Nut Bag on, Majora's Mask starts without sticks or nuts too. Until the pair's one bag is found, in
  either game, Majora's Mask's drops, shops and checks give none. A stick or nut check opened before the bag gives
  junk instead, and a shuffled shop shelf sells junk once and stocks the item again after the bag. A stick or nut
  pack from the other game that you find before the bag also becomes junk (a blue rupee in Ocarina of Time).
  Each item waits for its own bag (issue #1691). Before the Deku Stick Bag, a Deku Baba or a withered Deku Baba (and
  a Mini Baba in Majora's Mask) leaves no stick in either game, and Ocarina of Time's Business Scrubs do not sell
  sticks. Before the Deku Nut Bag, the Scrubs do not sell nuts, and an unshuffled Majora's Mask chest that holds
  nuts gives a blue rupee instead: that is the Treasure Chest Shop's prize when you win again as Deku Link in the
  same cycle. A bag found
  in Termina opens both games at once and fills it (10 sticks or 20 nuts). Logic in both games knows the rule. A
  world made with either shuffle on differs from the one `v0.5.1-alpha` made.
- **The tracker's Shared Deku Sticks and Deku Nuts rows show what the running game holds** (issue #1652). Under
  either bag shuffle they no longer show sticks or nuts as held before the bag is found, and neither do Ocarina of
  Time's own stick and nut slots in a custom tracker layout.
- **Shared items are named without a game tag in more places** (issues #1560, #1688, #1698). While their Shared rule is
  on, the shared Gerudo, Skull and Spooky Masks and the shared warp songs (the Song of Soaring and Ocarina of
  Time's six warp songs) are now named without "(MM)" or "(OoT)" in hints and gossip stones, the
  spoiler log's playthrough and hint entries, the check trackers, pickup and get-item messages, shop shelves and
  purchase text in both games, and the item tracker layout editor. Only the spoiler logs keep the tag: in their
  location lists, which the game reads back, and in the list of cross-game placements.
- **A shared item found in the other game is yours at once** (issue #1551). This covers the Lens of Truth, Epona's
  Song, the Song of Storms and the Song of Time, the magic arrows, the shared masks, the shields, the ocarina
  buttons and swimming, when their shared option is on. If one of these items from the other game turned up where
  you were playing (for example an extra Hero's Shield from a Majora's Mask shop), it used to travel to its home
  game first, and the game you were playing got it only after a trip there and back. It is now yours where you pick
  it up.
- **Link's Pocket never takes a shared song's only copy** (issue #1552). With Shuffle Songs set to Anywhere and
  Link's Pocket set to Advancement, the pocket could take Epona's Song, the Song of Storms or the Song of Time when
  its shared option was on. It no longer does, as under Song Locations and Dungeon Rewards. A world made with those
  settings differs from the one `v0.5.1-alpha` made.
- **Shuffle Chest Minigame and Shuffle Silver Rupees work in a paired game** (issue #1530). Both were locked off
  when Majora's Mask was paired. They can now be turned on: the Treasure Chest Game keys (or key ring) and the
  silver rupees and pouches are placed in Ocarina of Time only, so they never land on a Majora's Mask check.

### Majora's Mask randomizer

- **Moon Crash Behavior defaults to New Cycle** (issue #1671). When the Moon crashes, a new cycle starts at the
  Dawn of the First Day and you keep your items and progress, as with the Song of Time. It is always New Cycle when
  Shuffle Ocarina or the Cross-Game Rule Shared Song of Time is on. Last Save can still be chosen: Majora's Mask
  then goes back to the file's last save, and what you did in Majora's Mask since then is lost. The choice is part
  of the world, so the same seed makes a different world than before with the default settings. A save on the
  Clock Tower roof under New Cycle is described under "Options and quality of life" below.
- **New option: Shuffle Ocarina** (issue #1671; Randomizer > MM Randomizer, Additional Items; off by default).
  Majora's Mask then starts without the Ocarina of Time, which joins the item pool and can be found in either game.
  You keep the starting Song of Time (unless Shared Song of Time is on), but no song can be played until the
  ocarina is found. The Moon Crash is always New Cycle, so a first cycle without the ocarina cannot lose your
  progress, and that first cycle plays like any later one: the clock runs at its normal speed, Termina Field is
  not empty, and midnight of the Final Day does not pull you into the festival scene in Clock Town. Most
  song checks give their item without the ocarina. The imprisoned monkey, the Goron baby and the Zora eggs need it
  in hand, and logic knows that. Some first-cycle sights and lines stay as they are in the original game before you
  get the ocarina; the known issues list them.
- **Logic: Beneath the Well's Two Spikes Room** (2Ship #1893). With Shuffle Grass Drops on, the two grass checks
  there now need a Deku Stick or Fire Arrows, as in 2Ship2Harkinian.
- **Logic: the Pirates' Fortress asks for a way past the guards** (issue #1703), as OoTMM's does. Nine rules
  there now need the Bow, the Hookshot, the Zora Mask, the Stone Mask or, with its rule on, the Gerudo Mask
  (MM): the Silver Rupee chest, two of the plaza's large crates, the way from the plaza's upper left ledge into
  the plaza, and the doors between three guard rooms and their egg aquariums. Every way into the fortress needs
  the Zora Mask, which is one of the five, so no seed changes.

### Ocarina of Time randomizer

- **Death Mountain Crater logic follows Ship of Harkinian's rework** (SoH #6294, issue #1647). Each way into the
  crater has its own heat and heart thresholds, and the Bunny Hood counts there under Bunny Hood Effect. This
  changes where items can land with the default settings too.
- **Ganon's Castle Fire Trial logic** (SoH #6336, #6487, issue #1647). Master Quest's Fire Trial now follows Fewer
  Tunic Requirements, so it no longer always needs the Goron Tunic. In both quests, logic now treats the trial's
  main room by which door you came in through, and it may expect a Hover Boots route there.
- **New trick: Voidout Collection** (SoH #6453, issue #1647). With it on, logic can expect you to grab some items
  by jumping to them even though you void out, when you can survive that (more than one heart, or a fairy in a
  bottle). It covers wonder items in the castle moat, Zora's River and Gerudo Valley, rupees in Zora's River and
  the Gerudo Valley Octorok grotto, the Colossus oasis, the Thieves' Hideout kitchen, the Gold Skulltula outside
  Ganon's Castle, the Deku Tree hearts before the boss, and a few Master Quest Shadow Temple and Ganon's Castle
  checks. It also covers the Water Temple Gold Skulltula near the boss key chest, two crates in the Master Quest
  Water Temple's whirlpool room, the hearts in Ganon's Castle's Shadow Trial and the Forest Trial's on-target
  silver rupee.
  With it off (the default), the Gold Skulltula outside Ganon's Castle now expects the Hookshot or Boomerang, which
  moves items in default worlds. The Gerudo Valley waterfall wonder items and the Master Quest Shadow Temple Gold
  Skulltula near the boss also need more than before, and adult Link needs nothing for the left and right Deku Tree
  hearts before the boss.
- **Logic for five dungeons follows Ship of Harkinian's rework** (SoH #7032, issue #1647): Dodongo's Cavern,
  Jabu-Jabu's Belly, the Forest Temple, the Fire Temple and the Ice Cavern, in both quests, and a few rules
  outside them. Rooms are divided more finely and many rules were rewritten, so items can land elsewhere with
  the default settings too. Two examples that need no trick: logic no longer asks for the Goron Tunic at the
  door from the Fire Temple's first room to the big lava room, and in Goron City the fire a child lights with
  a Deku Stick in Darunia's chamber no longer opens the shortcut to the Lost Woods for an adult (a child
  holding Deku Sticks still uses it, and Din's Fire, explosives, the Fairy Bow, Goron's Bracelet or the
  Megaton Hammer open the shortcut as before). With Bunny Hood Effect on, logic expects more hood jumps in
  Dodongo's Cavern, the Forest Temple and the Fire Temple; most of the new Fire Temple ones, and every hood
  jump with the Hover Boots, also need Masks as Adult. The trick "Dodongo's Cavern MQ Early Bomb Bag Area as
  Child" is now called "Dodongo's Cavern Lobby Recoil to Ledge as Child", Ship of Harkinian's name for it,
  and also covers the same jumpslash to the lobby ledge in the vanilla quest. It and four other tricks have
  Ship of Harkinian's newer descriptions. A spoiler log of an unpaired Ocarina of Time world from an earlier
  build that lists the old name loads with this trick off (a paired world's spoiler log is not loaded at all).
  Until now, a trick name the build did not know switched on "Ignore Visible Collision" instead when such a
  log was loaded.
- **Logic for the remaining dungeons follows the same rework** (SoH #7032, issue #1647): the Water Temple, the Spirit
  Temple, the Shadow Temple, Gerudo Training Ground and Ganon's Castle, in both quests, and a few rules outside them.
  That completes the port of Ship of Harkinian's logic overhaul. Examples that need no trick: an adult passes the
  Beamos on the Spirit Temple's big wall with the Hookshot, the Longshot or the Fairy Bow; in Ganon's Castle the
  Shadow Trial's front chest needs nothing and its chest platform needs only the Longshot; and the Gold Skulltula on
  the frozen waterfall in Zora's Domain opens to an adult with Bombchus, or with magic and either bombs or Din's Fire.
  Most of the Water Temple's changed rules matter only under a trick or Shuffle Swim. The boss entryways of the Water,
  Spirit and Shadow Temples now lead back into their dungeons, which matters once boss entrances are shuffled. One
  trick is new: "Navigate Gerudo Training Ground MQ Lava Room without Fire". The trick "Lost Woods Adult GS without
  Bean" is now called "Lost Woods Adult GS with Hookshot", Ship of Harkinian's name for it; a spoiler log of an
  unpaired Ocarina of Time world that lists the old name loads with the trick off. With the default settings the
  pinned test seed places every item where it did; other seeds can place items differently.
- **A spoiler log or Plandomizer log with an unknown name is refused** (issue #1731). A log that names a location,
  item, hint, hint type, area or trial this build does not know is no longer read as the first entry of that list. A
  spoiler log now fails to load, and the Plandomizer refuses the log with its "Invalid Spoiler Log Format" message.
  Before, the name quietly became "Invalid Location", "No Item" or the Light Trial, and the Plandomizer could write
  "No Item" back into the file on Save. A saved hint that names something unknown now loads switched off. The
  Plandomizer also loads a log whose hint has several messages.
- **Item names, hint texts and messages take Ship of Harkinian's corrections** (issue #1746). Six fixed hints read
  better in English (the Big Poe collector, the chickens, Malon, horseback archery, the loach and Biggoron). The two
  Temple of Time altar hints start each area name with a capital letter. French and German item names that were
  missing are filled in, and a text with no translation is shown in English instead of a placeholder. Many option
  descriptions and tooltips lose typos. No rule and no placement changes; a world's hints can read differently than
  the same seed's did before.
- **A fixed placement stays out of the playthrough and location hints** (SoH #6146). Some checks always keep their
  own item when they are not shuffled: the Master Sword in the Temple of Time, the Kokiri Sword, vanilla songs,
  unshuffled Gold Skulltula tokens and a few others. They are no longer listed in the spoiler log's playthrough,
  and location hints skip them. Vanilla dungeon rewards, maps, compasses, keys and shop items are not affected.

### Trackers

- **The Check Tracker's Majora's Mask pane lists enemy drops and indoor checks where Majora's Mask's own Check
  Tracker lists them** (issues #1127, #1706). An enemy drop is listed under every area where that enemy lives.
  With Enable Available Checks on, each area's copy shows an open or closed lock for whether the kill there is in
  logic, and Only Show Available Checks hides the copies that are not. Each copy counts in its own area's numbers,
  so the areas add up to more than the pane's total. Killing that enemy anywhere checks off every copy, and
  skipping one copy skips them all. The checks inside shops, houses and other rooms (the Great Fairy Fountains,
  the Swordsman's School, the Ghost Hut and the like) are listed under the area their door opens onto, for
  example the Bomb Shop under West Clock Town and the Cucco Shack under Romani Ranch. Only Show Current Area
  inside one shows that area, and the Hint Tracker's Majora's Mask pane follows it: inside the Stock Pot Inn it
  scrolls to East Clock Town's hints rather than the Inn's.
- **The Check Tracker's Majora's Mask pane lists six more checks where Majora's Mask's own Check Tracker lists
  them** (issues #1709, #1711): the Bombers' Notebook, the Clock Town postbox, the Clock Town stray fairy, the
  Keaton quiz, the Oath to Order and the Moon's Tear. A check that several places hold is listed under each of
  their areas, and each copy counts in its own area's numbers. Unlike an enemy drop's copies, all copies of
  such a check show the same lock: once the check is in logic from one of its places, it shows and counts as
  available in all of them, as in Majora's Mask's own tracker. The Oath to Order is listed with each of the
  four bosses and no longer under the Giants' Chamber. The Moon's Tear is listed under Termina Field and no
  longer under the Astral Observatory, so Only Show Current Area does not show it inside the observatory.
- **Item tracker rows for the cross-game masks** (issue #1570). In a randomizer file, the item tracker shows
  Majora's Mask's Gerudo, Skull and Spooky Masks and Ocarina of Time's Blast and Stone Masks when their rules are on
  (Gerudo Mask (MM), Skull Mask (MM), Spooky Mask (MM), Blast Mask (OoT), Stone Mask (OoT)). Each mask has a Shared
  row while its Shared rule is on, and the layout editor's Shared Masks & Arrows group can now place these five
  Shared masks. While Ocarina of Time is running, the Shared mask rows use Ocarina of Time's own icons.

### Options and quality of life

- **Cross-Game Masks: the Blast Mask goes off in water** (issues #1701, #1714). In Ocarina of Time, with the Blast
  Mask (OoT) rule on, the mask's blast now works in water as OoTMM's does: while Link swims or treads water at
  the surface, while he is under water after falling or jumping in, in a dive, and in the Iron Boots. As in
  OoTMM, it does not go off while he comes up for breath, reels from a hit in water or carries something, or
  while the Hookshot's hook is out or pulling him along. Unlike OoTMM's, it does not go off while he aims in
  first person. Logic does not change.
- **Cross-Game Masks: the Blast Mask goes off only when Link could use an item** (issue #1718). In Ocarina of
  Time, with the Blast Mask (OoT) rule on, B is the mask's only on a frame on which the game handles the item
  buttons, as in OoTMM. So the blast no longer goes off in the middle of a sword swing, a jump attack or a roll,
  or while Link is knocked down, shocked, frozen, grabbed by an enemy, or gripping, pushing or pulling a block.
  The mask no longer takes B in those moments either, so B counts again toward breaking out of ice or a grab.
  The blast still goes off at the end of a stagger and at the end of getting up, as OoTMM's does. Logic does not
  change.
- **Cross-Game Masks: new cosmetic, Gerudo Mask Tunic** (issue #1581; Enhancements > Cosmetics Editor, Link &
  Items tab, below Majora's Mask's Link colours; off by default). With it on, Human Link's tunic is purple in
  Majora's Mask while he wears the Gerudo Mask, as in OoTMM. The mask is in Majora's Mask only in a randomizer
  file with the Gerudo Mask (MM) rule on, where it is an item to find. While the mask is on, the purple replaces
  a custom Kokiri Tunic colour. Logic does not change.
- **Majora's Mask: Active Item on B** (2Ship #1870; Enhancements > Items, Equipment; off by default). It replaces
  Great Fairy Sword B-Button Attack. B uses the item Link has out: the Great Fairy's Sword or a Deku Stick while
  held, and the Bow or Hookshot while you aim them (not while locked onto a target). Pressing the item's own button
  again puts it away. It works only as human Link, and not while wearing the Blast, Bremen or Kamaro Mask. The old
  setting is not carried over, so turn the new one on if you used it.
- **Majora's Mask: Faster Hookshot** (2Ship #1951; Enhancements > Items, Hookshot; off by default). The Hookshot
  fires, pulls back and pulls Link along twice as fast. Its reach is unchanged.
- **Majora's Mask: owl and pause saves load a cleared area as cleared** (2Ship #1952; new option Fix Owl Save Scene
  Layers in Enhancements > Fixes, Gameplay Fixes; on by default). This matters for a file loaded from Majora's
  Mask's own file select, for example Great Bay Coast after Gyorg. A crossing or a paired file's load already did
  this.
- **Majora's Mask: in a paired New Cycle file, a save on the Clock Tower roof comes back in South Clock Town** (issue
  #1728), as in OoTMM. With Pause Menu Save or Autosave on, such a save now comes back in South Clock Town even with
  Remember Save Location on; before, that option brought you back to the roof with its timer started again. In a New
  Cycle file, arriving in Termina from Hyrule within about ten in-game minutes of the Moon's fall also pulls the clock
  back to about ten minutes before it (05:49 on the Final Day without Shuffle Time); that holds for every such
  arrival, not only after a roof save. Last Save files are unchanged: there a roof save with Remember Save Location on
  still comes back on the roof, with the Moon's timer running.
- **Majora's Mask: Pause Menu Save and Autosave work on the Moon** (2Ship #2007, issue #1744), in its four trials and
  in Majora's lair too. Both options stay off by default. With Remember Save Location off, a reload comes back on the
  Moon field; with it on, at the last entrance Link went through, which can be a trial's. A save in Majora's lair
  always comes back on the Moon field, because the lair has no exit; 2Ship2Harkinian brings it back inside the lair
  when Remember Save Location is on. In a paired file the first crossing into Termina after you reopen the file lands
  there instead of in Clock Town. The known issues list the ways off the Moon.
- **Majora's Mask: more cutscenes can be skipped** (from 2Ship2Harkinian). "Skip One Point Cutscenes (Chests, Door
  Unlocks, etc.)" now also covers the Laundry Pool bell and the owl statues, and a statue is activated as soon as you
  strike it (with owl statues shuffled, the strike makes the statue's check available instead). Skip Misc Interactions
  now also covers Kafei running to town, the door and the conveyor belt in Sakon's Hideout, and the Couple's Mask
  cutscene. Both settings are shared by the two games, but in a randomizer file the checkbox shows ticked before you
  have ever touched it while Majora's Mask reads it as off: untick and tick it once to skip the Termina cutscenes.
- **Ocarina of Time: new minigame options** (from Ship of Harkinian). Each keeps the game's own behaviour until you
  change it. Ingo's Race > Number of Races (Twice, Once or None) gives Epona after one race or none; it works only
  while you ride Epona. Horseback Archery has its own settings (Instant Win, Always Score 100, Arrow Count) and, under
  Multiple Prizes, can award both prizes for a high score. The Rupee Diving Game's time limit has a slider (30 to 120
  seconds). Turning Rupee Dash Wallet Scaling off makes Rupee Dash drain at a fixed rate.
- **Ocarina of Time dev tools and Boss Rush** (from Ship of Harkinian). The Actor Viewer shows category numbers and
  hexadecimal actor ids and parameters, the Mod Menu has a Clear List button, the Collision Viewer has a new
  Scarecrow Spawn setting (off until you choose it), and booting into the debug warp screen applies the time
  savers. Boss Rush sets Link's name in the PAL encoding, so its text boxes read correctly on a non-PAL ROM.

### Fixes

- **Ocarina of Time: the ruined market has its fog and sky with Disable 2D Pre-Rendered Scenes** (from Ship of
  Harkinian). With that option on (Enhancements > Graphics), the ruined Market, its entrance and the ruined Temple
  of Time exterior were drawn without their fog or sky.
- **Ocarina of Time: quitting with Autosave on no longer makes the check tracker forget dungeons** (issue #1689).
  The autosave made as you quit could be written after the check tracker had already reset itself. A dungeon the
  tracker had revealed without a collected check (one you had only entered, or one revealed by its map) was then
  hidden again the next time you loaded the file, until you went back in.
- **Ocarina of Time: each Bombchu Bag size on the Starting Items page has its own button** (SoH #7520, issue
  #1739; Randomizer > Starting Items). With Bombchu Bag set to Progressive Bags, the three sizes in the Bombchu
  picker shared one internal id. Ship of Harkinian's report of the same code says they showed an error when
  hovered and could not be picked. This was not tried in this build before the fix.
- **Ocarina of Time: the Cosmetics Editor no longer puts the D-pad's bindings on four ocarina notes** (SoH
  #7521, issue #1739; Enhancements > Cosmetics Editor, HUD Placement). While one of the four "C Button ...
  position" sections was open, the D-pad's bindings were also put on the F, A, B and high D notes under Ocarina
  Controls in the controller settings. They did nothing there, but two rows then held the same binding, and Ship
  of Harkinian reports an error, and possibly a crash, when one was removed. Copies made before this fix are
  removed when the game starts, and the D-pad keeps its own bindings (issue #1741).
- **Ocarina of Time: eleven fixes from Ship of Harkinian** (issues #1742, #1747, #1748, #1750). A swim void without
  Swim respawns in the entrance's room. Fix Two-Handed Idle Animations works. The Item Tracker's "Personal notes"
  setting is no longer greyed out, though this build's Item Tracker does not show notes yet. The bow can unequip a
  magic-arrow button. Customize Fishing's minimum weights also set the vanilla prize, and Fish while Hovering casts as
  on NTSC 1.0, so Link keeps his momentum. The Save Editor's B-button sword picker updates Link's sword. Title-card
  positions from the Cosmetics Editor take effect, and positions already saved apply at once. Bow Body keeps the
  colour picked. The title screen's logo shift is right on Master Quest. In a randomizer file the Lake Hylia minimap
  matches the water level.
- **Majora's Mask: fixes from 2Ship2Harkinian** (issues #1754, #1755). Pause Owl Warp now needs the Ocarina and, in a
  randomizer file, the ocarina buttons the Song of Soaring uses; with Shuffle Ocarina on it stays closed until the
  Ocarina is found. A restricted song no longer opens an empty text box when Saria's Song is shuffled. Aliens without
  their soul are drawn gray. The telescope follows the aiming inversion settings. Replaced music no longer swaps sound
  effects. With Ammo Buyback Options at half price, arrows still sell back at full price. The Swamp archery bonus
  speed-up follows Skip Misc Interactions. Auto Bank Deposit notifies only at milestones. There is a new option, Fix
  Deku Butler Shock Animation.
- **Ocarina of Time: Anchor, Crowd Control and Sail fixes from Ship of Harkinian** (issues #1750, #1751). Anchor skips
  a packet with a missing field instead of failing (a player update fills in defaults), a dummy player's held item is
  kept inside the draw table, Crowd Control effects wait until Link is in control and respect the infinite magic,
  money and ammo cheats, invisible Link's equipment is no longer drawn, and Sail's hooks no longer wait for a
  connection or a loaded save.
- **Ocarina of Time: save states keep more of the game** (from Ship of Harkinian; issue #1752). A save state now also
  keeps the Barinade, Bongo Bongo and Morpha fights, active effects, more of Link's own state, the ocarina and doors
  between rooms. A save state holds Ocarina of Time only; while Majora's Mask runs, F5 and F7 say "states not
  available here" (see the known issues).

### Build and tests

- **Tests: the rando tier runs two rows at a time** (issue #1692). The rando test rows now each work in a folder
  of their own (most in `<build>/rsbs-rows/<row>`), so rows that run at the same time no longer write to the same
  files. CI runs that tier two rows at a time on the same runner. In its first three runs the tier took 13 to 26
  minutes on Linux (25 to 40 before) and 23 to 29 minutes on Windows (28 to 58 before, usually about 44). Nothing
  in the game changes.

# Release notes: v0.5.1-alpha ("Ellen Bravo")

**Status:** released on 2026-11-16. The tag `v0.5.1-alpha` is on `main` at `ac9ace343`.
**Version:** `v0.5.1-alpha`, codename "Ellen Bravo" (`src/common/rsbs_version.h`). Under
[`VERSIONING.md`](VERSIONING.md) the number is a `z` bump, so it keeps the film character ("Ellen") and takes the
next NATO phonetic code word, Bravo. A build's window title reads
`RedShipBlueShip v0.5.1-alpha+<commit> (Ellen Bravo)`. Saves written by this version are save format 6; seeds come
from generator 5.
**Last release:** `v0.5.0-alpha` ("Ellen Alfa"), tagged 2026-11-06. Its notes follow this section.
**Covers:** everything merged after `v0.5.0-alpha`. Numbers in parentheses are issues of this project, or pull
requests of Ship of Harkinian (SoH) or 2Ship2Harkinian (2Ship) where those are named.
**Get it:** the [release page](https://github.com/penelopeduncan/redshipblueship/releases/tag/v0.5.1-alpha) carries
`redshipblueship-v0.5.1-alpha-windows.zip`, `redshipblueship-v0.5.1-alpha-linux.AppImage` and
`redshipblueship-v0.5.1-alpha-macos.dmg`.

## Since v0.5.0-alpha

### Read this first

- **Save files from v0.5.0-alpha and earlier cannot be opened. This includes plain (non-randomizer) files.** This
  version stores more checks and settings for both games, with room for the ones upstream keeps adding (Wonder Items,
  beehives and extra grass, butterflies and butterfly fairies, silver rupees), so the save format changed. Old files
  are not converted. When you pick one, the game refuses it with "Refused: File made by an older version" and leaves
  the file on disk. Erase it to start a new file in that slot. Seed packages from `v0.5.0-alpha` are refused too
  ("Seed package from another generator"), so generate a new seed. Saves and seed packages made with development
  builds between releases are not supported. A file saved by this version does not open in `v0.5.0-alpha` or any
  older build.

  The new format leaves room for upstream additions, so future check and setting additions should not need another
  save break.
- **Seeds come from generator 5.** The same seed and settings can make a different world than `v0.5.0-alpha` made,
  with the default settings too: the logic fixes from Ship of Harkinian and 2Ship2Harkinian, the Master Sword
  pedestal (now a child check), the Starting Items changes, Majora's Mask's new dungeon item defaults, and Majora's
  Mask's songs following Ocarina of Time's Shuffle Songs in one shared pool of song locations can all move items.
  Shuffle Tingle Maps, Shuffle Time, Plentiful Items and the pot, crate and freestanding shuffles can move them
  further, as the notes below say. A seed package exported by `v0.5.0-alpha` is refused ("Seed package from another
  generator"), so generate the seed again. Saved files are a separate break (above).

### Majora's Mask randomizer

- **A Progressive Time found in Ocarina of Time shows the half-day it grants** (issue #1481). It is named and drawn
  as that half-day (for example "Time (Night 1)") at its pickup, in its toast and on a shop shelf, as OoTMM does.
- **Each Tingle map is placed once** (issue #1499). With Shuffle Tingle Maps on, a new file's pool holds one copy of
  each of the six maps, and none with Starting Maps and Compasses on, so no check holds a map you already own. A shop
  or Tingle slot whose item you already own shows and sells junk, once, and a paid junk sale never gives "literally
  nothing". A seed made with Shuffle Tingle Maps on makes a different world than before (with or without Plentiful).
- **Majora's Mask logic fixes from 2Ship2Harkinian** (issue #1398). These change where items can land, so the same
  seed and settings can make a different world than before, with the default settings too:
  - The Peahat's drop and its grotto chest are in logic only by day, since a Peahat cannot be fought at night.
  - The Great Bay Coast fisherman's minigame and the tree on its platforms need the Hookshot after Great Bay Temple is
    cleared. Ice Arrows no longer count, and the minigame is in logic from 7:00 to 4:00 on each of the three days.
  - Water enemies (Shellblade, Desbreko, Skullfish) need Swim, and the Pirates' Fortress aquarium drops need the
    Hookshot.
  - Logic uses the Song of Soaring warp to Woodfall's owl statue.
  - The Clock Town postbox is listed under East Clock Town, and a duplicate Bad Bat drop in the upper graveyard is
    gone.
- **More Majora's Mask logic fixes from 2Ship2Harkinian** (2Ship #1954, #1984, #2006, #2017, #2018). These change
  where items can land, so the same seed and settings can make a different world than before, with the default
  settings too:
  - Freeing the Deku Princess in Woodfall Temple needs a sword.
  - Pinnacle Rock's first chest needs the Deep Python beaten, as its other chests do.
  - Stone Tower Temple's inverted upper east chest needs the underwater switch in the deep pool (Zora Mask and Swim),
    and the lava chest in the Armos room needs the Armos beaten.
  - The Grandma's two stories in the Stock Pot Inn had each other's time rules; they are swapped back.
  - Kafei's Sun's Mask, the Wolfos drop and the later pots in Sakon's hideout need a way past the Deku Babas.
  - The Clock Town stray fairy can be caught with the Great Fairy's Mask, and the Curiosity Shop is in logic from
    22:00 to 5:00 each night.
  - The Moon's Zora trial Heart Piece needs Swim. Woodfall Temple's maze bubble fairy needs Swim, or the Great Fairy's
    Mask and a way to pop the bubble, and its entrance pot needs nothing.
  - After the first day the Magic Hags' Potion Shop sells once Kotake has been met in the Woods of Mystery.
  - The Twin Islands snowballs and tree on the far ledge need the Goron Mask or the Hookshot with the Scarecrow.
  - The Termina Field wall's night-only wonder items are the right three, and three more Termina Field wonder items
    are easier to reach.
  - The Beneath the Well grass in the four-spikes room needs the room lit (Fire Arrows, or a Deku Stick lit from the
    Big Poe room).
- **Plentiful Items adds one extra copy of every major item, mask, key and lesser item** (issue #1398), as 2Ship now
  does, where it used to add a random selection. Maps, compasses and Tingle maps get no extra copy.
- **Majora's Mask dungeon item placement works in paired worlds** (issue #1502). Majora's Mask's Small Keys, Boss Keys
  and Stray Fairies rows are no longer marked Not Yet Supported in Paired Worlds. Own Dungeon keeps each item in its
  own dungeon in Majora's Mask, and Vanilla and Start With behave as in 2Ship2Harkinian. Majora's Mask's songs now
  follow Ocarina of Time's Shuffle Songs (next notes).
- **Majora's Mask takes OoTMM's dungeon item defaults, and Stray Fairies is two settings** (issue #1548). Small Keys and
  Boss Keys now default to Own Dungeon. The Stray Fairies placement row is split as in OoTMM: Dungeon Chest Fairies
  (default Own Dungeon) and Dungeon Freestanding Fairies (default Vanilla, which also covers the Clock Town fairy). With the
  defaults, each dungeon's keys and chest fairies are found inside that dungeon and are never sent to Ocarina of Time,
  and the freestanding fairies sit where they do in the original game. Set the rows back to Anywhere for the old
  behaviour. Worlds created with the defaults change. A spoiler file written before this change loads with both fairy
  rows at the value its single row had.
- **One Shuffle Songs setting for both games** (issue #1542), as OoTMM has. In a paired world Ocarina of Time's
  Shuffle Songs decides both games' songs, and Majora's Mask's row follows it and is read-only ("Set by Ocarina of
  Time's Shuffle Songs"): Song Locations puts the songs of both games on one pool of song checks (next note), Dungeon
  Rewards puts Majora's Mask's songs on Majora's Mask's song checks, Anywhere leaves them anywhere, and Off leaves them
  vanilla. With the default (Song Locations), Majora's Mask's songs follow that setting, so the same seed and settings
  can make a different world.
- **One shared pool of song locations** (issue #1542), as in OoTMM. Under Shuffle Songs: Song Locations the song
  checks of both games are one pool: a song of either game can be found on a song check of either game, a shared song
  is one item on one of them, and a song check never holds anything but a song or, for the one left over, junk. The
  starting Song of Healing check is one of them again, so a new file starts with the Song of Time and whatever that
  check holds. When there are more songs than song checks they may use, Generate refuses before placing anything and
  says which side is short. Anywhere, Off and Dungeon Rewards are unchanged.
- **New option: Shuffle Wonder Items** (issue #1406), from 2Ship2Harkinian, under Shuffle Items. It is off by default.
  With it on, the 116 hidden rewards of Majora's Mask become checks: the invisible rupees, the rupees that fall when
  you hit a hidden spot, the Swordsman's School gong, the Termina Field pillar rupee, the song wall's drops and the
  red rupee you get for cutting a whole ring of Keaton grass. A hidden one sparkles until you collect it. In a paired
  world the option is set when the file is created, like every other setting, and these checks only ever hold Majora's
  Mask items, never an Ocarina of Time item. With it off, worlds are made exactly as before.
- **New option: Shuffle Hive Drops** (issue #1410), from 2Ship2Harkinian, under Shuffle Items. It is off by default.
  With it on, the item that falls when you break each of Majora's Mask's 19 beehives is a check. In a paired world the
  option is set when the file is created, and these checks only ever hold Majora's Mask items. With it off, worlds are
  made exactly as before.
- **Shuffle Grass Drops covers more grass** (issue #1410), from 2Ship2Harkinian: 171 more patches of Majora's Mask
  grass are checks, among them the three rings of Keaton grass, each bush its own check. With Shuffle Grass Drops on
  (it is off by default), a seed makes a different world than before; in a paired world these checks only ever hold
  Majora's Mask items. With it off, worlds are made exactly as before.
- **New option: Shuffle Butterflies** (issue #1407), from 2Ship2Harkinian, under Shuffle Items. It is off by default.
  With it on, 25 of Majora's Mask's butterflies (in Termina Field, Great Bay Coast, Mountain Village in spring and
  four grottos) each carry a check: hold out a Deku Stick near one and it flies to the stick and gives you the item.
  In a paired world the option is set when the file is created, and these checks only ever hold Majora's Mask items.
  With it off, worlds are made exactly as before.
- **Seven Majora's Mask options from 2Ship2Harkinian are in the menu, greyed out** (issue #1403): Shuffle Skeleton Key,
  the Skulltula and Stray Fairy pool limits, and shuffles for the Song of Double Time, the Inverted Song of Time, the
  Sun's Song and Saria's Song. They read "Not Yet Supported in Paired Worlds" and cannot be turned on yet.
- **New option: Hookshot Anywhere** (issue #1574), as in OoTMM, among Majora's Mask's logic options. It is off by
  default. On lets the Hookshot latch onto any surface in Majora's Mask for that file. Logical does the same and also
  lets logic expect it in some places, on its own and in six Majora's Mask tricks that need it. Five of those tricks,
  among them Escape the Monkey Cage with Hookshot Anywhere, were greyed out before and can now be turned on. Logic
  expects it in fewer places than OoTMM does. The option is set when the file is created, and it is separate from the
  Hookshot Everything cheat, which logic never counts. With it off, worlds are made exactly as before.
- **Majora's Mask randomizer polish from 2Ship2Harkinian** (2Ship2Harkinian #1614, #1450, #1706, #1775, #1478,
  #1769). With Shuffle Enemy Souls on, an enemy whose soul you do not have yet is drawn in grey. Enemy soul items draw
  with their proper textures and colours, a randomized pot uses the major pot model when Containers Match Contents
  is off, and the file select's randomizer box follows the File Select Plates colour. Both check trackers
  name Southern Swamp, Mountain Village, Goron Village, Path to Goron Village and Lone Peak Shrine without "(poison)",
  "(winter)" or "& Grottos". An unpaired Majora's Mask file whose seed cannot be made shows a "Seed Failure:" toast
  with the reason, and a spoiler file that names an item Majora's Mask does not have is refused.

### Ocarina of Time randomizer

- **New option: Shuffle Butterfly Fairies** (issue #1407), from Ship of Harkinian, under the fairy shuffles. It is off
  by default. With it on, the fairy that 20 of Ocarina of Time's butterflies turn into when you hold a Deku Stick near
  them is a check (in Hyrule Castle, the Lost Woods, the Graveyard, Zora's River and Fountain, Lake Hylia, Kakariko and
  nine grottos). In a paired world the option is set when the file is created, and these checks only ever hold
  Ocarina of Time items. With it off, worlds are made exactly as before. The new Easy Butterfly Fairies enhancement
  turns a butterfly into its fairy as soon as you hold a Deku Stick near it; it is always on while Shuffle Butterfly
  Fairies is.
- **New option: Shuffle Silver Rupees** (issue #1363), from Ship of Harkinian. It is off by default, and in this
  build it stays off: every world here is a paired world, and the option is greyed out ("the cross-game randomizer
  does not support Silver Rupees yet") and generated off, because its silver rupees cannot yet be kept in their own
  dungeons in a paired world (issue #1530). It comes with Ship of Harkinian's newer logic for the silver rupee rooms
  of the Shadow and Spirit Temples, Bottom of the Well, the Ice Cavern, Gerudo Training Ground, Ganon's Castle and
  Master Quest Dodongo's Cavern, which applies with the option off too, so the same seed and settings can make a
  different world than before.
- **Shuffled pots, crates and freestanding items in Gerudo Training Ground and Ganon's Castle follow the right
  dungeon** (from Ship of Harkinian, with issue #1363). With any of those shuffles on in dungeons (they are off by
  default), Gerudo Training Ground's items now follow its own Master Quest setting instead of Ganon's Castle's, and
  the Master Quest or vanilla items inside Ganon's Castle are now in the item pool. A seed made with one of those
  shuffles on makes a different world than before.
- **New randomizer option: Early Granny's Potion Shop** (issue #1414). With Shuffle Adult Trade off, Granny's shop in
  Kakariko is open from the start, without the Claim Check, and logic counts her item that way. It is off by
  default, and a seed made with it off makes the same world as before.
- **Shuffle Chest Minigame is in the menu, greyed out** (issue #1364). Ship of Harkinian's shuffle of the Market's
  Treasure Chest Game (its chests, its keys and the item you pay for) is ported, but a paired world cannot keep the
  room's keys in Ocarina of Time yet, so the option and its Chest Minigame Keyring are disabled and every world is
  generated with it off. The same seed and settings make the same world as before.
- **The Master Sword pedestal is a child check while the sword is shuffled** (issue #1484), as it is in OoTMM. With
  Shuffle Master Sword on, the pedestal hands over its item as child Link walks up to it, once the Door of Time is
  open; the item no longer waits behind the sword. The pedestal still sends you forward in time only once you hold
  the Master Sword (with Time Travel Requires Master Sword on). With the sword unshuffled nothing changes: pulling
  the sword is the check.
- **Starting Items is one page of icons** (issue #1404), from Ship of Harkinian. Randomizer > Starting Items shows
  what you can start with as icons you click, as in the Save Editor: swords (the Kokiri Sword, the Master Sword, the
  Giant's Knife or Biggoron's Sword), shields, tunics, boots, the Stone of Agony, the Gerudo Card, strength upgrades,
  scales, magic and wallets; Deku Sticks and Nuts, the Bomb Bag, Bow and Slingshot at any size, the three magic
  arrows and three spells, the Ocarina, the Hookshot or Longshot, the Boomerang, the Lens of Truth, Magic Beans, the
  Megaton Hammer, up to four bottles (the first can hold Ruto's Letter), the Claim Check, Zelda's Letter and the
  eight Happy Mask Shop masks; the songs; and Link's Pocket, Skulltula tokens and hearts. The Weird Egg can be picked
  only with Shuffle Weird Egg on Shuffled, and the Bombchu Bag only with the Bombchu Bag setting on. An item you
  start with is not also placed in the world. The starting wallet, scale and strength upgrade are greyed out while
  Shuffle Child's Wallet, Shuffle Swim or Shuffle Grab is on. With Zora's Fountain not Open (it is Closed by
  default), a fourth starting bottle is dropped unless the first bottle holds Ruto's Letter.
- **New option: Shuffle Zelda's Letter** (issue #1404), under Shuffle Items, off by default. With it on, Zelda's Letter
  can be anywhere, and Zelda's check holds a shuffled item. Start with Zelda's Letter, on the Starting Items page,
  opens the Kakariko gate. If the letter is not shuffled, it also skips meeting child Zelda: you start with what her
  check and Impa's song check hold.
- **Shuffle Weird Egg has three choices** (issue #1404): Vanilla (Malon gives it), Shuffled, and Skip Waking Talon,
  where Talon and Malon are already back at the ranch and Malon's egg check counts as done (you do not get the egg).
- **New option: Progressive Goron Sword** (issue #1404), under Additional Items, off by default. With it on, the first
  one you find is the Giant's Knife and the next is Biggoron's Sword. With merchants unshuffled, Medigoron only
  replaces a broken knife.
- **Kakariko Gate and Skip Child Zelda are gone from the menus** (issue #1404), as in Ship of Harkinian. The first time
  this version starts, a saved Skip Child Zelda becomes Start with Zelda's Letter plus Shuffle Weird Egg: Skip Waking
  Talon. A saved Kakariko Gate setting is dropped: to open the gate, start with Zelda's Letter. The Beginner, Standard
  and Advanced presets now start with Zelda's Letter and use Skip Waking Talon in place of both. Hell Mode no longer
  opens the gate and shuffles Zelda's Letter instead.
- **Malon's song and Talon's chickens follow Talon** (issue #1404). In logic they open once the Weird Egg has woken
  Talon at the castle (or with Skip Waking Talon), not once you hold Zelda's Letter.
- **Weird Egg fix** from Ship of Harkinian (issue #1404). In a randomizer file the egg hatches only for child Link, and
  only if you have it.
- **New option: Shuffle Wonder Items** (issue #1405), from Ship of Harkinian. It is off by default, with Dungeons,
  Overworld and All Items as choices. Wonder items are the invisible spots that drop something when you walk through,
  shoot or hit them. A shuffled one is marked with swirling particles and gives its item the first time it is collected.
  It works in paired worlds, and in that release these spots never held a Majora's Mask item (they can now: see World
  pickups under Since v0.5.3-alpha).
- **New options: Shuffle Icicles and Shuffle Red Ice** (issue #1408), from Ship of Harkinian, both off by default. With
  Shuffle Icicles on, the stalagmites and stalactites in the Ice Cavern and Ganon's Castle hold an item, shown by a
  halo, and give it when broken. With Shuffle Red Ice on, red ice holds an item, shown by a particle effect inside it,
  and gives it when melted. Both work in paired worlds, and in that release never held a Majora's Mask item (they can
  now: see World pickups under Since v0.5.3-alpha).
- **New options: Shuffle Rocks and Shuffle Boulders** (issue #1409), from Ship of Harkinian, both off by default. A
  small rock gives an item the first time it is lifted or destroyed. A boulder gives one the first time it is destroyed,
  with Dungeons, Overworld and All Boulders as choices. A new trick, Precise Bomb Detonation, comes with them. Both work
  in paired worlds, and in that release never held a Majora's Mask item (they can now: see World pickups under Since
  v0.5.3-alpha).
- **Restocking shop shelves no longer say "ONE LEFT!", and potion and milk bottles restock as refills** (issue #1547),
  as in OoTMM. A shuffled Ocarina of Time shelf that will sell its item again drops the "Special deal! ONE LEFT!" line,
  and a shelf that sells out keeps it. A shelf that sold a bottle of red, green or blue potion or of milk sells the
  refill afterwards. Logic counts a restocking shelf as a place to buy that item again.
- **Ocarina of Time logic fixes from Ship of Harkinian** (SoH #7417, #7396). With Shuffle Grass on, an adult riding
  Epona can cut the Lake Hylia grass. With Shuffle Rocks on, the rocks across the Gerudo Valley bridge need something
  that breaks or lifts them. In Master Quest Ganon's Castle, the Fire Trial's last room leads back to the barred-door
  side of the lava. With Shuffle Grass or Shuffle Rocks on, the same seed and settings can make a different world
  than before. Worlds made with the defaults do not change.
- **Bunny Hood Effect seed setting from Ship of Harkinian** (SoH #7032, #7488). A new Ocarina of Time randomizer
  option under Logic, off by default. With it on, the Bunny Hood makes Link run 1.5x faster and jump 1.5x further in
  Ocarina of Time for that file, whatever the Bunny Hood Effect enhancement says, and logic may expect Link to jump to
  the Lost Woods bridge with the hood: child Link with a sword or Deku Sticks, or adult Link with Masks as Adult on
  (see below). Worlds made with the defaults do not change.
- **More Bunny Hood jumps in logic** (SoH #7032, #7145, issue #1647). With Bunny Hood Effect on, logic now expects
  child Link to use the hood's longer jump in many more places, among them the Deku Tree basement, Kakariko's backyard
  fence, Dampe's second race, the Death Mountain Trail chest and dungeon rooms across both quests. Two new tricks go
  with it, both off by default: Wasteland Crossing with Bunny Hood, and Water Temple Jump to High Emblem with Nothing
  (adult with nothing, or child with the hood). With the Simple hover boosts trick on, logic may also expect the Hover
  Boots and a recoil to reach Gerudo Valley's upper stream and crate ledge from the grotto ledge, and with Simple
  damage boosts on it no longer expects an adult to reach the Water Temple's high emblem with a bomb damage boost, so
  the same seed and settings can make a different world with either trick on. Worlds made with the defaults do not
  change.
- **Masks as Adult seed setting from Ship of Harkinian** (SoH #7032, issue #1647). A new Ocarina of Time randomizer
  option under Logic, off by default. With it on, adult Link can wear the masks in that file, whatever the Masks
  Equippable as Adult enhancement says, and logic may expect him to wear the Skull Mask, the Mask of Truth or the Bunny
  Hood, or the Blast and Stone Masks from Majora's Mask (see the next note). With Bunny
  Hood Effect on too, logic may expect adult Link to use the hood's longer jump, alone or with the Hover Boots, in
  dungeons, Gerudo's Fortress, Gerudo Valley, Sacred Forest Meadow and Zora's River. A new trick goes
  with it, off by default: Dodongo's Cavern Dodongo with Goron Bracelet and Bunnyhovers. Worlds made with the defaults
  do not change.
- **Adult Link can wear the Blast and Stone Masks** (issue #1647). In Ocarina of Time, with Masks as Adult, the Masks
  Equippable as Adult enhancement or Timeless Equipment on, adult Link can wear Majora's Mask's Blast and Stone Masks as
  child Link does: the Blast Mask's blast and cooldown on B, and the Stone Mask hiding him from the same enemies and
  guards. With Masks as Adult on, logic may expect him to use them (Beamos, Gerudo guards, explosions). How the masks
  sit on adult Link's face has not been checked by eye yet. Worlds made with the defaults do not change.
- **The Starting Items, Zelda's Letter and Weird Egg changes can make a different world** (issue #1404). Even with
  every new option off, the same seed and settings can make a different world than `v0.5.0-alpha` made, with a
  different fingerprint, so both players sharing a seed need this version.
- **The Temple of Time altar names the goal** (SoH #7341), from Ship of Harkinian. As an adult, the altar's text now
  names the goal of a world whose goal is "Ganon" ("the Triforce will be granted once the evil one is defeated") or
  "Triforce Hunt" (how many Triforce Pieces both games together need), just before its closing line. With any other
  goal, "Ganon & Majora" among them (the default), the altar reads as before.

### Cross-game songs

- **Song of Soaring in Ocarina of Time** (issue #1169). Randomizer > Cross-Game has a new Cross-Game Songs section
  with Song of Soaring (OoT), off by default. It adds Majora's Mask's Song of Soaring to Ocarina of Time as its own
  item. Played as a child, it opens Majora's Mask's owl map in the pause menu: pick an owl statue you have activated
  and you soar to it in Termina. Both games' logic counts the warp. Under Shuffle Songs: Off the song has no location
  of its own and is placed like any other item.
- **Too many songs for the song checks is refused with a toast.** When the songs you added outnumber the song checks
  they may use, Generate says "Not generated: too many songs for the song spots." and makes no world.
- **Ocarina of Time's six warp songs in Majora's Mask** (issue #1169). Six more Cross-Game Songs rows, Minuet of Forest
  (MM) to Prelude of Light (MM), off by default. Each adds that song to Majora's Mask as its own item. Played as a child
  in Termina, OK on the prompt takes you to the song's place in Hyrule. Both games' logic counts the warp.
- **Shared Cross-Game Songs** (issue #1169). Seven more rows, Shared Song of Soaring to Shared Prelude of Light, off by
  default; each is greyed until its song is added. Under one of them the song is one item for both games: it is placed
  once, learning it in either game teaches it in both, both games' trackers show it held, and in item messages and
  the trackers the added copy is named without "(OoT)" or "(MM)" (hints and spoiler logs still show the tag, issue
  #1560). Sharing a song frees one song check under Shuffle Songs: Song Locations and Dungeon
  Rewards. With Shuffle Songs: Off a shared song stays at its usual place (Sheik's songs at Sheik, the Song of Soaring
  in the Southern Swamp) and both games' logic counts it from there.
- **Shared Epona's Song, Song of Storms and Song of Time stay at their usual checks under Shuffle Songs: Off**
  (issue #1561). With one of these Shared Items rules on and Shuffle Songs: Off, each game keeps the song at its own
  usual check (Malon and Romani Ranch, the Windmill and Beneath the Graveyard, the Ocarina of Time and the Clock Tower
  roof), and both games' logic counts either one. The first of the two you reach gives you the song; the second gives
  junk (a Blue Rupee in Ocarina of Time), and Ocarina of Time's hints do not promise a song there. Before, the song
  could be anywhere and its usual checks held other items, so with one of these rules on and Shuffle Songs: Off the
  same seed and settings can make a different world.

### Fixes

- **A Majora's Mask item in the Spirit Temple's Silver Gauntlets chest now moves Nabooru's story on** (issue #1602).
  Opening that chest marks Nabooru as captured by Twinrova (with story cutscenes skipped, the default) or takes you to
  the Desert Colossus cutscene, whichever item the chest holds. Before, only an Ocarina of Time item there did.
- **A Triforce Hunt that cannot fit names the game** (issue #1483). When a setting leaves one game more items of its
  own than it has checks, as a hunt with too many pieces does, Generate now fails with a toast that names the game,
  for example "Not generated: too many Majora's Mask pieces.", instead of "try a new seed or other options." The
  file select's "Not created:" toast says the same, and a hunt whose goal can never be met reads "the Triforce Goal
  can never be met."
- **Majora's Mask logic no longer carries time through a time-gated path** (issue #1453). A time-gated path now
  carries only the half-days it is open on: a path open only at night (Milk Road's Night 2 exits, the graveyard holes)
  leads only to that night, so a daytime check behind it is no longer treated as reachable. Some settings, Shuffle Time
  above all, make different worlds from the same seed.
- **Majora's Mask solo randomizer: finding a clock no longer opens day-only checks behind night-only paths** (issue
  #1509). With Shuffle Time on, the fill used to give every region it had already reached the newly found half-day, so
  a daytime check behind a path open only at night could be placed as reachable. The fill now works the reachable
  regions out again from the start after each clock. Paired worlds were not affected.
- **macOS: the app carries both ROM extraction tools** (issue #1501). The `v0.5.0-alpha` dmg left them out, so a fresh
  install stopped at "ZAPD extractor executable not found" when it tried to extract your ROMs. A failed macOS build no
  longer holds back a release's Windows and Linux downloads.
- **Majora's Mask: the ocarina dive should be possible** (2Ship #1842, #1847, #1853), from 2Ship2Harkinian. While
  Link hovers, the second ocarina press now has two extra frames to land, as console lag gave it. With Faster Song
  Playback on (it is off by default), a song played while falling is no longer sped up.
- **Cross-Game Masks: an Ocarina of Time mask in a Majora's Mask slot is labelled as itself** (issue #1500). When the
  Gerudo, Skull or Spooky Mask sits in the Stone or Gibdo Mask's slot, the C button, the D-pad and the pause name now
  show that mask, not the slot's own, and so does the A-button description when it is the slot's only mask.
- **Ocarina of Time randomizer: dungeon maps take their dungeon's colour** (SoH #6351), from Ship of Harkinian. With
  Map & Compass Colors Match Dungeon on (the default) and maps and compasses shuffled to Any Dungeon, Overworld or
  Anywhere, maps now match their dungeon as compasses do, and the Ice Cavern compass is cyan instead of gold. That
  option and Jabber Nut Colors Match Kind are no longer greyed out when the current seed does not use them, but they
  still change nothing in such a seed.
- **The "Restored from file:" toast keeps Cross-Game Rule names whole** (issue #1479). After loading a save in a small
  window the toast no longer cuts a rule's name to "...", and its "+N" counts every restored rule, even on a long
  restore.
- **Majora's Mask "Hide Timer Background" fits its column** (issue #1487). The row on Enhancements > Timers was called
  "Hide In-Game Timer Background", which did not fit at the smallest window size.
- **Ocarina of Time: a Dark Link spawned by Crowd Control or Sail no longer acts on Link** (SoH
  #7054, #7272), from Ship of Harkinian. The enemy randomizer's guards now also apply with Crowd Control or Sail on, so
  such a Dark Link cannot void Link out, deal him fall damage, change how ice floors treat him or be grabbed by a
  Like-Like for him. The enemy randomizer and the Actor Viewer now call the Gerudo Fighter a Gerudo Thief.
- **A Majora's Mask chest that held an Ocarina of Time item no longer replays its message** (issue #1601). After a cycle
  reset such a chest could be opened again: it showed the item and "You found" and gave nothing. It now opens empty,
  with no message.
- **Ocarina of Time: Jabu-Jabu's Big Octo platform keeps its cutscene** (SoH #7158), from Ship of Harkinian. With Skip
  One Point Cutscenes on (the default in the randomizer), the short cutscene of the platform going up and down was
  skipped and gave you control while it was still moving. That cutscene now always plays.
- **Cross-Game Masks: an Ocarina of Time mask comes off where Majora's Mask takes its own masks off** (issue #1452):
  when a cutscene turns Link human again, on a game over, and when he respawns after falling into a void. At night the
  Spooky Mask now also stands in for the Gibdo Mask with Pamela, her father, the Bomb Shop and the Happy Mask Salesman.
- **Ocarina of Time grotto and void-out fixes** (SoH #6529, #6721, #6854, #6888, #7271, #7276), from Ship of
  Harkinian. With Shuffle Swim on and Swim not yet found, voiding out in a grotto's water reloads the grotto, and
  voiding out in water after leaving a shuffled grotto no longer puts Link on the wrong side of its boulder. With
  grottos shuffled but not mixed or decoupled, a void-out after leaving a grotto returns to the last entrance, not the
  grotto's exit. With the Bunny Hood's speed-up on, running into a grotto before the fade-in ends no longer breaks it.
  The Entrance Tracker lists blue warps with Decoupled Entrances on, and no longer hides the entrance between Ganon's
  Castle and Ganon's Tower.
- **Cross-Game Masks: Majora's Mask's copies of the Gerudo, Skull and Spooky Masks look like themselves in Ocarina of
  Time** (issue #1568). On a shop shelf and when picked up they were drawn as the mystery item.
- **Plentiful no longer places a second copy of a shared item** (issue #1653). With Plentiful item pools and a Shared
  Items rule on (the ocarina buttons, shields, magic arrows, Lens of Truth, masks, songs or swim), each game added a
  spare of the shared item, so you could find a second, tagged copy such as "C Down Button (MM)". The spare is now
  left out, so each shared item is placed once, and a crossed shared item is named without a game tag. Real second
  copies, such as the Hero's Shields on Majora's Mask's shop shelves, are kept as before. Only a seed with Plentiful
  in at least one game and a shared rule on can make a different world. OoTMM places one more shared copy under
  Plentiful; see the known issues.
- **Cross-Game Masks: the Blast Mask's blast in Ocarina of Time goes off where Link stands** (issue #1615). The cloud
  was drawn at Link, but the blast itself went off at one fixed point of the map in every scene. It is now centred on
  Link everywhere, the Market guard house included, and it cuts shrubs, as logic expects. As in Majora's Mask, the
  blast now also hurts Link and knocks him back.
- **A Majora's Mask stray fairy found in Ocarina of Time is animated** (issue #1165). It was drawn frozen in one pose.
- **Ocarina of Time: a shuffled key or Piece of Heart dropped by an enemy stays put** (SoH #7183), from Ship of
  Harkinian. A randomized drop such as a Gerudo guard's key used to vanish about ten seconds after it fell, as a rupee
  does. It now waits to be picked up, like the vanilla key.
- **Ocarina of Time: King Zora no longer leaves the camera stuck** (issue #1591, SoH #7349), from Ship of Harkinian.
  Switching Skip Story Cutscenes on while he was moving aside could leave the camera and Link frozen. The camera and
  Link are now given back at once, as soon as the setting is switched on.
- **Ocarina of Time: a finished file's gameplay timer stays stopped** (SoH #7385, #7404), from Ship of Harkinian.
  The Gameplay Stats window now remembers that the game was beaten after you quit and reload, so its real-time
  total no longer starts counting again, and a finished Triforce Hunt shows the time the hunt ended rather than an
  earlier Ganon fight.
- **First-run extraction says what went wrong** (issue #1590), from Ship of Harkinian and 2Ship2Harkinian. On Linux with
  no file picker installed, both games show a message instead of failing silently. Ocarina of Time shows a message when
  extracting a ROM fails, and cancelling the prompt for a second ROM lets you pick again.
- **Ocarina of Time: crawlspaces move Link as they do on console** (SoH #6709), from Ship of Harkinian. The crawlspace
  camera places Link and turns him with it again, so the crawlspace glitch behaves as it does on the original game.
- **Ocarina of Time: Barinade's room without her soul opens as on a first visit** (SoH #7415), from Ship of
  Harkinian. With Shuffle Boss Souls on, going back into Barinade's room before you have her soul now plays the
  opening of a first visit instead of starting the fight at once.
- **Preset and Plandomizer files are written safely** (issue #1467), from Ship of Harkinian. A write that fails part-way
  no longer leaves a cut-off preset or spoiler file behind.
- **A Majora's Mask item found in Ocarina of Time is not lost if you quit before it is sent** (issue #1635). An item
  waiting for the item queue (while Link carries something or a cutscene plays) is sent after you reload, and one held
  for a full outbox stays held across the quit until there is room. Quitting without saving also keeps the chests and
  pickups taken in the current scene, as it already kept everything else, so such a chest is no longer opened a second
  time.
- **Ocarina of Time's Save Editor keeps the player name when you change Player Name Language** (SoH #7383), from Ship
  of Harkinian. The name used to turn into other characters because only the language changed; now each letter,
  digit, space, hyphen and full stop is rewritten in the new encoding. Japanese characters become spaces.

### Trackers

- **Majora's Mask enemy drops show where the kill is in logic** (issue #1498). With Available Checks on, the Combo Tracker
  lists a drop under an area where it can be killed, and keeps it there once collected. MM's Check Tracker greys each
  area's copy on its own and names the areas in the drop's tooltip (when Out of Logic Checks is not Normal), as does the
  Combo Tracker's. In MM's Check Tracker, Only Show Current Scene now keeps a drop's copy for the scene played, and
  inside a grotto shows the checks of the scene the grotto opens from. Shop and house interiors are now listed under
  the scene they open from.
- **The trackers show an added warp song** (issue #1169). With Song of Soaring (OoT) on, the item trackers show it
  after Ocarina of Time's own songs, and an item named for its game is no longer tagged twice ("Song of Soaring (OoT)
  (OoT)", "Gerudo Mask (MM) (MM)") in toasts, textboxes, hints and the check trackers. Both check trackers count warp
  travel into the other game from that game's saved state, so a check you can only reach by soaring across is listed
  as available.
- **The Hint Tracker shows both games** (issue #1475). It keeps Ship of Harkinian's Locations and Journal views, with an
  Ocarina of Time pane and a Majora's Mask pane, works in either game, and each pane scrolls to the area you are in.
  Majora's Mask hints you have read are now listed. Reading a Majora's Mask hint about an item that crossed into Hyrule
  marks that Ocarina of Time check as Seen in the Check Tracker.

### Options and quality of life

- **Ocarina of Time: Text Speed has a sixth notch, Instant** (issue #1414). At 6 the slider shows each text box in
  full at once.
- **A bought Ocarina of Time shop shelf sells its item again when OoTMM would restock it** (issue #1482). With Shuffle
  Shops on, a shelf holding ammo, Bombchus, a Deku or Hylian Shield, a potion refill, milk, fish or a Recovery Heart
  stays on sale after you buy it; the second sale gives the item and charges the price. Bottles other than potion and
  milk (those sell the refill afterwards, issue #1547), other items and shelves holding Majora's Mask items still sell
  out, and a shelf whose Majora's Mask item was already collected shows as sold out as soon as the shop loads.
- **Linux: F9 toggles text-to-speech** (issue #1414), and a new line of speech now interrupts the one still playing
  instead of queueing behind it.
- **Ocarina of Time Audio Editor: the missing music, and None** (SoH #5685, #7372), from Ship of Harkinian. A new
  Ending tab holds the Ocarina of Time ending piece and End Credits I to IV, Hyrule Field Morning Theme and Seal of
  Six Sages are fanfares you can replace, and the two pieces that were named the wrong way round now carry their
  right names. If you had replaced the Fanfares row that was called Ocarina of Time, that choice now sits on the
  Ending tab's Ocarina of Time row, so set Seal of Six Sages again. A Background Music, Sound Effects or Voices row
  can be set to None, which plays nothing there.
- **Developer Tools: an Event Log for Majora's Mask** (issue #1572), from 2Ship2Harkinian. Popout Event Log opens a
  window that lists flags being set and cleared, actors spawning and dying and scene changes while Majora's Mask runs.
- **Developer Tools: the Message Viewer works in Majora's Mask** (issue #1575). The one Message Viewer window shows
  2Ship2Harkinian's viewer while Majora's Mask runs and Ship of Harkinian's while Ocarina of Time runs.
- **Developer Tools: the Collision Viewer works in Majora's Mask** (issue #1576). The one Collision Viewer window shows
  2Ship2Harkinian's viewer while Majora's Mask runs and Ship of Harkinian's while Ocarina of Time runs.
- **Developer Tools: Ocarina of Time's Save Editor has a new layout** (SoH #6474, #7383), from Ship of Harkinian. Its
  tabs are General, Inventory, Equipment, Quest Status, Dungeon Items, Flags and Player, laid out as cards. The player
  name is a text box kept in the game's encoding, B, C and D-pad items can be picked from icons, each dungeon has its
  own map, compass and key card, the flag tables can be searched, and a randomizer save gets a card for its Bombchu
  Bag, Triforce Pieces and shuffled abilities.
- **Majora's Mask: new option Hot Water Never Cools** (2Ship2Harkinian #1989). Under Enhancements > Items, it keeps
  Hot Spring Water in a bottle from cooling down into Spring Water. It is off by default.
- **Majora's Mask: new option Mayor Argues Until Moonfall** (2Ship2Harkinian #1972). Under Enhancements > Quality of
  Life > Time of Day, it keeps the mayor's meeting going on the night of the Final Day, so you can still show him the
  Couple's Mask for his Piece of Heart. It is off by default.
- **Majora's Mask text mods** (2Ship2Harkinian #2000, #2013). A Majora's Mask mod can now replace or add messages
  with a TextMM XML file under `override/text/message_data_static/`, written in readable tags (colours, buttons,
  line breaks, box type and position) instead of raw bytes. When two mods change the same message, the one
  higher in the Majora's Mask mod list wins. Ocarina of Time's text is not affected.

---

# Release notes: v0.5.0-alpha ("Ellen Alfa")

**Status:** released. The release is cut as the tag `v0.5.0-alpha` on the commit that merges this text (the version
bump, the release workflow's title and these notes), whose code is `main` at `a6d80794` and whose docs are that commit.
The next release's draft starts above this section when something merges after the tag.
**Version:** `v0.5.0-alpha`, codename "Ellen Alfa" (`src/common/rsbs_version.h`). Under [`VERSIONING.md`](VERSIONING.md) the number is a `y`
bump: major cross-game randomizer feature parity with OoTMM (`[Both Games] Logic` All Locations default, OoTMM goal gates and shuffles, Way of the Hero across both games, Ocarina of Time's Hint Tracker, Shared Swim, Paired Triforce Hunt, Cross-Game Masks, and the SoH 9.1.2–9.2.0 and 2Ship2Harkinian 3.0.0–4.0.1 backport waves) without a new `oot.otr` (the archive version, `project(Ship VERSION 9.1.1)`, is unchanged), so it takes a new film character ("Ellen") and resets the NATO phonetic code word to Alfa. A build's window title reads `RedShipBlueShip v0.5.0-alpha+<commit> (Ellen Alfa)`, and `redship --version` prints the same first line. Saves written by this version remain version 5; seeds come from generator 4.
**Last release:** `v0.4.4-alpha` ("Deckard Echo"), tagged 2026-11-01 at `a3a146d2`. Its notes follow this section.
**Merged up to:** `main` at `a6d80794` (2026-11-05) for the code, 60 commits after the tag: pull requests #1331 and #1353 to #1495.
**Covers:** everything merged after `a3a146d2`. Numbers in parentheses are pull requests; issues are written "issue #N".
**Get it:** the [release page](https://github.com/penelopeduncan/redshipblueship/releases/tag/v0.5.0-alpha) carries
`redshipblueship-v0.5.0-alpha-windows.zip`, `redshipblueship-v0.5.0-alpha-linux.AppImage`, and
`redshipblueship-v0.5.0-alpha-macos.dmg` once the tag's `generate-builds` run finishes.

---

## Since v0.4.4-alpha

### Read this first

- **`[Both Games] Logic` now defaults to All Locations** (#1392, issue #1367). This follows OoTMM's default: a new
  paired world is proved finishable, and every location in both games is proved reachable. Beatable Only and No Logic
  stay available on Randomizer > Cross-Game. A file made before this keeps its own Logic: loading it puts Beatable Only
  back into the row ("Restored from file: Logic"), and your next new file uses that until you change the row back.
- **Seeds come from generator 4** (#1392). The same seed and settings make a different world than on earlier builds.
  A seed package exported by an earlier build (generator 3) is refused ("Seed package from another generator"), so
  generate the seed again. Saved files are not affected. The OoTMM default changes below (#1436) are part of
  generator 4 too, as are Time Travel Requires Master Sword, Majora's Mask's hints and the Way of the Hero, and the
  critical renewables (#1446).
- **The proof counts a shared wallet in both games** (#1392). The pair keeps two progressive wallets, usually one in
  each game, and either game's copy raises the shared wallet in both. The fill now counts it that way, as it does for
  magic, quivers, bomb bags and Double Defense, and for Deku Stick and Nut capacity when both games' pools hold it.
  Before this, All Locations refused every seed, because the 300-rupee shop items and the West Clock Town bank's heart
  piece looked unreachable.
- **A goal no seed can reach is refused at Generate** (#1392). Under All Locations, settings whose goal cannot be met
  are refused at once with "Not generated: <game> can never be finished.", instead of running the whole fill ten times.
- **Ocarina of Time's goal gates follow OoTMM** (#1436, issue #1428). Rainbow Bridge now defaults to Medallions with all
  six required (OoTMM's "Opens when you have all Medallions"), not Vanilla. Ganon's Boss Key defaults to Start With, the
  closest Ship of Harkinian value to OoTMM's "Removed": you hold the key from the start, so the door to Ganondorf opens,
  and the Tower Boss Key Chest holds a random item that the Check Tracker lists and counts. The Light Arrow Cutscene is
  unchanged (the Shadow and Spirit Medallions). With Triforce Hunt on, the hunt still gives you Ganon's Boss Key: Start
  With does not hand it out at the start, so the hunt stays the lock on the door. The Standard and Beginner presets and
  "Reset to Default" use the new defaults (see "The Standard and Beginner presets follow OoTMM's defaults" below); the
  Advanced and Hell Mode presets keep their own bridge and boss key. This changes every new world, and a seed package
  from an earlier build is refused. Saved files keep the gates they were made with.
- **Shuffle Ocarinas, Shuffle Master Sword and Shuffle Gerudo Membership Card are now on by default** (#1436, issue
  #1425). This follows OoTMM's defaults. Ocarina of Time's two ocarinas, the Master Sword and the Gerudo Membership
  Card are in the item pool, and each can turn up in either game. Saria's gift, the Ocarina of Time at the castle moat,
  the Master Sword pedestal and the Gerudo Membership Card for freeing the carpenters hold other items. All three are
  on Randomizer > Shuffles > Shuffle Items. With the Master Sword shuffled, Link now needs it to travel through time
  at the pedestal, as in OoTMM (Time Travel Requires Master Sword, #1446, below). The Standard and Beginner presets
  now shuffle the Master Sword too, Beginner also the Gerudo Membership Card, and both still shuffle the Ocarina of
  Time (below). A saved file keeps the settings it was made with.
- **Time Travel Requires Master Sword is on by default** (#1446, issue #1434), as OoTMM's `timeTravelSword` is. With
  Shuffle Master Sword on (the default above), Link must hold the Master Sword to travel through time at the Pedestal
  of Time, in either direction, and logic agrees: a child start reaches the adult world only once the sword is found,
  and an adult start reaches the child world, and the Happy Mask Shop crossing into Termina, only after it. Without
  the sword the pedestal offers no pull. The row sits right under Shuffle Master Sword on Randomizer > Shuffles >
  Shuffle Items, greyed while the sword is not shuffled (pulling it then hands it over). A saved file or seed package
  made before this keeps the pedestal it was made with.
- **The Standard and Beginner presets follow OoTMM's defaults** (#1486, operator ruling 2026-11-05). Applying either
  preset now leaves Rainbow Bridge, Ganon's Boss Key, Shuffle Ocarinas, Shuffle Master Sword, Shuffle Gerudo Membership
  Card and Time Travel Requires Master Sword at the defaults above: the bridge needs all six Medallions, you start with
  Ganon's Boss Key, the Master Sword and the Gerudo Membership Card are shuffled, and the Ocarina of Time stays
  shuffled, as it was before (both presets still start you with the Fairy Ocarina, so one ocarina is in the item
  pool). Before, both presets opened the bridge once you found Greg the Green Rupee and handed out the boss key at the
  Light Arrow Cutscene after six (Beginner) or seven (Standard) dungeon rewards, both left the Master Sword on its
  pedestal, and Beginner left the Gerudo Membership Card with the carpenters. With the Master Sword shuffled, a world
  from either preset, Beginner's included, now needs the sword found before Link can travel to adult. Both presets now
  also put Majora's Mask's settings and the Cross-Game rules back to their defaults, as "Reset to Default" does:
  [Both Games] Logic is All Locations again, and Majora's Mask's hints, Time Progression and shop and Tingle prices are
  at the defaults described in this document. Everything else each preset sets is unchanged, Beginner's easier choices
  among them: it starts with the Kokiri Sword and still excludes the 40 and 50 Gold Skulltula rewards, the Frogs'
  Ocarina Game and the 1500-point horseback archery prize. The Advanced and Hell Mode presets are unchanged. As
  before, a preset cannot change a world that is already created.

### Majora's Mask randomizer

- **Shop Prices and Tingle Prices** (#1436, issue #1427). Randomizer > MM Randomizer has OoTMM's two price rows under
  Shuffle Shops & Merchants: Vanilla (the default), Affordable (10 Rupees), Weighted Random and Random (0 to 500 Rupees,
  Weighted Random favouring low prices). Until now every shuffled shop slot and Tingle map cost a random 0 to 199
  Rupees; by default they now cost their vanilla price. Logic asks for the wallet that holds the price, so the All-Night
  Mask (500 Rupees) needs the Giant's Wallet. The Milk Bar and Gorman's milk keep their vanilla prices, as in OoTMM.

### Majora's Mask: boss intros, Lenient Goron Spikes and Disable Crit Wiggle (#1433, issue #1426)

- **Termina's boss intros are skipped on a randomizer file by default**, as Hyrule's already were. Enhancements >
  Skips & Speed-ups > Skip Boss Introductions now has the same default in both games. If you turn it off, both games
  play the intros. In Majora's Mask the same option also skips the boss warp-out cutscenes and the miniboss cutscenes
  (Gekko, Wizrobe, Dinolfos and others), and Wart's and Majora's intros, which OoTMM plays.
- **Lenient Goron Spikes** (Enhancements > Items > Masks, Majora's Mask block): OoTMM's `lenientSpikes`, on by default
  in a randomizer file. Goron Link builds up spikes at a lower rolling speed, keeps that build-up when he lands, and
  keeps his spikes out however slowly he rolls.
- **[Both Games] Disable Crit Wiggle** (Enhancements > Quality of Life > Misc): SoH's row now also stops Majora's
  Mask's low-health camera wiggle. The low-health zoom stays in both games, as before.

### Majora's Mask: Time Progression defaults to Ascending (#1440, issue #1437)

- **Shuffle Time's Time Progression now defaults to Ascending**, OoTMM's `progressiveClocks` default (Randomizer > MM
  Randomizer > Additional Items). You start with the First Day, and each Progressive Time unlocks the next half-day.
  Shuffle Time itself is still off by default, so a default seed is unchanged. A file made with Shuffle Time on and
  Time Progression left at the old default keeps Random: loading it puts Random back into the row. A file from
  v0.2.0-prealpha or earlier cannot be restored that way; it loads as before and still plays Random, but the row shows
  the new default.
- **A Progressive Time can now be found in Ocarina of Time.** It unlocks the next half-day when you arrive in Termina,
  before the game picks the half-day your cycle starts on. Before, Progressive Time stayed in Majora's Mask's own
  checks. In Random, the six named half-days could already be found in Hyrule, and that is unchanged.

### Hints: the Way of the Hero in both games, and Majora's Mask's hints on (#1446, issue #1439)

- **Gossip stones in both games name areas on the Way of the Hero**, OoTMM's largest hint bucket. An area is on it when
  the paired goal cannot be finished without something there, whichever game it is in: a Hyrule stone may say "They
  say that the Southern Swamp is on the way of the hero.", and a Termina stone "They say Kokiri Forest is on the Way
  of the Hero." Generate works this out once, after it proves the world, so making a seed takes longer (up to one
  extra proof round per item the fill placed; "Finding the Way of the Hero" on the progress screen). No Logic claims
  none.
- **Majora's Mask's hints are on by default**, as OoTMM's are: gossip stones, the boss remains posters, Oath to Order,
  the spider house rewards and the Hookshot hint. Purchaseable Gossip Hints stays off (OoTMM has no rupee-bought
  hints). The hint rows are part of Majora's Mask's settings, so the same seed makes a different world, and a file
  made before this keeps its own rows (loading it restores them). Loading such a file writes its hint rows (off) back
  to your settings, so your next new file has them off too: turn them on again under Hints in Randomizer > MM Randomizer
  first. A file from v0.2.0-prealpha or earlier cannot be restored that way; it loads as before and keeps its hints
  off, but the rows show the new defaults.

### Ocarina of Time hints: Ganon's door and the Triforce Hunt (#1446, issue #1435)

- **Ganon's door names your pocket when you start with its key.** With Boss Door Hints on and Ganon's Boss Key on
  Start With (the default since #1436), the door's hint says the key is in your pocket, instead of "an Isolated
  Place". A hint read back from a save or a spoiler log says "your pocket" too, as the live hint does.
- **No Ganon's door hint under a Triforce Hunt.** The hunt gives the key, so the door keeps the game's own text, as
  OoTMM names no key for it either. The [Both Games] Triforce Hunt goal now greys the Ganon's Boss Key row with the
  reason Ocarina of Time's own Triforce Hunt row gives; when the goal moves away, the row follows that row again.

### Cross-Game Masks: the Stone Mask in Ocarina of Time (#1446, issue #979)

- **[Both Games] Stone Mask (OoT)** and **[Both Games] Shared Stone Mask** (OoTMM's `stoneMaskOot` and
  `sharedMaskStone`), both off by default, on Randomizer > Cross-Game, each right after its Blast Mask twin. The
  first puts Majora's Mask's Stone Mask in Ocarina of Time's pool and child trade cycle, after the Blast Mask: while
  child Link wears it, the enemies and guards on OoTMM's list ignore him, and logic lets it pass Big Skulltulas and
  the Gerudo guards. The second makes the two games' Stone Masks one item and needs the first. Both freeze at file
  creation. Kamaro's Mask, the last of this set, and Item Tracker rows for the Stone Mask are still to come.

### All Locations: critical renewables (#1446, issue #1443)

- **Under All Locations, the first copy of each critical renewable lands where it can be had again**, as OoTMM does:
  Majora's Mask's Hero's Shield, 10 Bombchus, Magic Bean, Red and Blue Potions and Milk, and Ocarina of Time's Deku and
  Hylian Shields. A Majora's Mask copy goes to a Termina shop shelf or counter, Tingle or a cow; Ocarina of Time's two
  shields are always on a vanilla shop shelf. Worlds change only with Majora's Mask's Shuffle Shops on (off by
  default): then the first Hero's Shield, 10 Bombchus and Red Potion go to a Termina host that sells or gives them
  again. Beatable Only and No Logic are unchanged.

### Traps

- **Every OoTMM trap type works in both games** (#1432, issue #1424). Majora's Mask gains Fire, Knockback, Drain, Anti-Magic and
  Rupoor Traps on Randomizer > MM Randomizer, after Time Traps. Ocarina of Time gains Drain, Anti-Magic and Rupoor
  Traps under Additional Traps, beside SoH's own (its Burn and Knockback Traps stand for OoTMM's Fire and Knockback).
  The new ones do what OoTMM's do: in Majora's Mask, Fire sets Link on fire (Goron Link does not burn) and Knockback
  throws him in a random direction; in both games, Drain leaves him a sliver of health, Anti-Magic empties the meter
  (and, in Majora's Mask, ends the Chateau Romani's endless magic), and a Rupoor takes 10 rupees. Health, magic and
  rupees are shared, so the loss counts in both games. All of them are off by default, and a file or seed that does
  not turn one on springs the same traps as before.

### Hint Tracker, Shared Swim, Paired Triforce Hunt, Cross-Game Masks & Songs

- **Hint Tracker window for Ocarina of Time** (#1468, #1480; issue #1366). Backported SoH's Hint Tracker window (`Randomizer > Hint Tracker`), with automatic Check Tracker "Seen" marking when a hint names a location. The window lists Ocarina of Time's hints only. #1480 adds Majora's Mask's hint sources (Gossip Stones, boss remains posters, Oath to Order, spider house rewards, and the Hookshot hint), one resolver for both textboxes and the tracker, and read records in the save, but nothing shows them yet: one window for both games is issue #1475.
- **Shared Swim, Shuffle Swim and Shuffle Ocarina Buttons** (#1375, issue #1369). Added unified `[Both Games] Shared Swim` and paired `Shuffle Swim` / `Shuffle Ocarina Buttons` support, OoT ability tracker rows, and MM ocarina button glyphs across both games.
- **Paired Triforce Hunt** (#1390, issue #1389). `[Both Games] Triforce Pieces` / `Triforce Goal` generates a unified Triforce Hunt across both Hyrule and Termina and can be won from either game upon collecting the required pieces.
- **Blast Mask in Ocarina of Time and Gerudo, Skull and Spooky Masks in Majora's Mask** (#1391, #1450; issues #979, #980). Added `[Both Games] Blast Mask (OoT)`, `[Both Games] Shared Blast Mask`, and `Blast Mask Cooldown`, plus `Gerudo Mask (MM)`, `Skull Mask (MM)`, `Spooky Mask (MM)` and their shared mask rules on `Randomizer > Cross-Game` (all off by default).
- **Groundwork: Song of Soaring in Ocarina of Time and MM Song Placement** (#1455, #1492; issues #1169, #1362). Neither can be used yet. The Song of Soaring item for Ocarina of Time, its pool and OoTMM's "Not enough locations" check sit behind a hidden cross-game warp song rule until the warp songs are finished (#1448, #1449; issue #1169). 2Ship's MM song placement (`Shuffle Songs`: Anywhere, Song Locations, Vanilla) and its key, boss key and stray fairy placement rows are listed in the menu as Not Yet Supported in Paired Worlds (issue #1502).

### Upstream SoH (9.1.2–9.2.0) and 2Ship2Harkinian (3.0.0–4.0.1) Backports & Engine Hardening

- **Ocarina of Time logic, shuffles, and runtime backports** (#1454, #1457, #1458, #1463, #1466, #1469, #1490, #1493, #1495; issues #1336–#1342, #1345, #1363–#1365, #1395–#1397, #1400, #1401, #1414). Backported SoH 9.1.2–9.2.0 overworld and dungeon logic fixes (Hyrule Castle grounds, Ganon's Tower blue warp, Closed Forest start age, Fire/Water/Shadow/Spirit/BotW/GTG/Ice Cavern/MQ dungeons, `Health()`/`EffectiveHealth()` heart-unit thresholds, and `RT_DMT_SHIELDLESS_CLIMB`), Shuffle Grass, Shuffle Crate/Pot/Freestanding/Fairy/Beehive updates, Quick Boss Deaths, Enemy Randomizer fixes, pause menu and actor fixes, and randomizer QoL options.
- **Majora's Mask logic, shuffles, accessibility, and runtime backports** (#1461, #1466, #1470, #1471, #1474, #1488, #1490; issues #1341–#1343, #1399, #1402, #1406, #1407, #1410–#1413). Backported 2Ship 3.0.0–4.0.1 region logic, Gomess enemy drop (`RC_ENEMY_DROP_GOMESS`), excluded junk-vanilla check handling, Barrel and Snowball shuffles, Moon Child time reset, Goron race and Kotake gifts, custom ocarina buttons, accessibility toggles (no screen distortion, no final-day earthquakes, invert Zora swim Y), and parity enhancement rows.
- **Cross-game, tracker, audio, save, and renderer hardening** (#1353–#1360, #1370–#1372, #1380–#1388, #1421–#1423, #1462, #1464). Fixed Majora's Mask pause-save entrance reload (#1353), texture cache eviction use-after-free (#1356), Item Tracker layout boot resilience (#1357) and Shared Ocarina Button labels (#1354), OoT No Logic paired Glitchless proving (#1355), MM cycle-reset arrival reachability (#1360), MM Reset returning paired files to the combo title (#1380), far-game Kokiri Sword progressive stepping (#1381), Check Tracker and OoT tracker pane accuracy (#1382, #1423), OoT mod menu archive-path keying (#1385), libultraship renderer/DX11/WASAPI/config hardening (#1386, #1422), audio and save bounds hardening (#1462), and UTF-8 / floating-point contraction build flags (#1464).

---

# Release notes: v0.4.4-alpha ("Deckard Echo")

Minor fixes. Huge performance issue in overlay, crash when getting a progressive ocarina in MM.

Can you tell I ran out of tokens? I'm typing my own release notes for my alpha. Yes I know the readme is slop I'll fix it eventually nerds.

# Release notes: v0.4.3-alpha ("Deckard Delta")

**Status:** released. The release is cut as the tag `v0.4.3-alpha` on the commit that merges this text (the version
bump, the release workflow's title and these notes), whose code is `main` at `25dcb287` and whose docs are that commit.
**Version:** `v0.4.3-alpha`, codename "Deckard Delta" (`src/common/rsbs_version.h`). Under [`VERSIONING.md`](VERSIONING.md) the number is a `z`
bump: bugfix collection, stability improvements, and gameplay refinements without a new `oot.otr` (the archive version,
`project(Ship VERSION 9.1.1)`, is unchanged), so it keeps the film character "Deckard" and advances the NATO phonetic code word
from Charlie to Delta. A build's window title reads `RedShipBlueShip v0.4.3-alpha+<commit> (Deckard Delta)`, and `redship --version`
prints the same first line. Saves written by this version remain version 5; seeds come from generator 3.
**Last release:** `v0.4.2-alpha` ("Deckard Charlie"), tagged 2026-10-31 at `43386c12` (code tip `2bf5d33c`). Its notes
follow this section.
**Merged up to:** `main` at `25dcb287` (2026-10-31) for the code, 4 commits after the tag: pull requests #1327 to
#1330.
**Covers:** everything merged after `43386c12`. Numbers in parentheses are pull requests; issues are written "issue
#N".
**Get it:** the [release page](https://github.com/penelopeduncan/redshipblueship/releases/tag/v0.4.3-alpha) carries
`redshipblueship-v0.4.3-alpha-windows.zip` and `redshipblueship-v0.4.3-alpha-linux.AppImage` once the tag's
`generate-builds` run finishes.

---

## Since v0.4.2-alpha

### Read this first

- **This is the fourth alpha release.** It introduces a 2Ship-style customizable 3-column Item Tracker layout editor with dungeon solver presets, excludes skipped checks from available totals in the Check Tracker with a new "Hide Skipped" toggle, and integrates extensive Ship of Harkinian and 2Ship2Harkinian upstream backport waves across performance, savefile, menus, hints, messages, cutscene skips, actors, skeletons, and logic.
- **Customizable 3-column Item Tracker layout engine and two-pane editor** (#1328). Adds a flexible layout engine and two-pane group/slot customization editor for the unified 3-column (Ocarina of Time, Majora's Mask, Shared) Item Tracker:
  - Origin-tagged catalog addressing: all 157 OoT, 112 MM, and 32 Shared item rows are tagged with stable `slotKey` identifiers (along with blank `"pad"` grid spacers). Unshuffled gated items (e.g. Boss Souls) resolve as collected when a save is loaded so solver grids stay aligned and illuminated. Custom per-game slots remain visible even when an item is shared in the active seed.
  - Multi-group 3-column layout engine: supports an ordered list of custom Active Groups per column with configurable 1..12 column widths, section assignments, and auto-hide unshuffled toggles. Includes built-in "Key Items" (Dungeon Solver) presets for both MM (6-wide [Remains, Song, Boss Key, Small Key, Boss Soul, Stray Fairy] rows per temple + [Oath to Order, Majora's Soul, Clock Town Stray Fairy]) and OoT (5-wide [Reward, Warp Song, Small Key, Boss Key, Boss Soul] rows per dungeon). Custom layouts persist under `ComboItemTrackerLayout` in the Ship JSON configuration.
  - Two-pane Group & Slot Editor UI under Item Tracker Settings: provides Available Groups and Active Groups customization panes with column target tabs, drag-and-drop onto slots/headers/empty groups, click-to-add popups, click-to-remove, group reorder/rename controls, column width sliders, section assignment controls, "Restore Default Groups", and "Load 'Key Items' Dungeon Solver Preset".
- **Check Tracker excludes skipped checks from available totals and adds "Hide Skipped" toggle** (#1329).
  - Excludes skipped checks from per-game `available` counts (OoT live, OoT stale/frozen capture, and MM live/stale) and per-area `available` totals while preserving individual row in-logic reachability status.
  - Adds a per-pane "Hide Skipped Checks" toggle in the unified Check Tracker header (backed by `gTrackers.CheckTracker.Skipped.Hide`).
  - Adds `RSBS_CVAR_COMBO_CHECKS_HIDE_SKIPPED_TOGGLE_VISIBLE` (`"gCombo.Tracker.Checks.HideSkippedToggleVisible"`) exposed under Check Tracker Settings > Tracker Header Visibility.
- **Extensive upstream SoH & 2S2H backport waves (O26, O2, O3, O4, O6, O8, O9, O10, O11, O13, O14, O21, M1, M2, M3, M4, M10, M15)** (#1327).
  - **Performance & Extractor (O26):** enabled `/O2` optimization for OoT x64 Release builds under MSVC (SoH #7188); optimized logic search with `std::array<uint32_t, RG_MAX>`, early-exit `AddCheckToLogic`, `std::bitset<RC_MAX>` in `ReachabilitySearch`, avoided `GetAreas()` copies in `FindIfBarren`/`CalculateBarren`, and increased `Fill()` retries to 10 (SoH #7369); fixed ROM extraction paths and working directories (SoH #7252, #6243).
  - **Savefile, Stats, Thread Join & Menus (O2, O8, O9, O10, O21):** capped Tycoon's Wallet at 999 rupees in `GiveLinkRupees` (SoH #6227); fixed `RSK_STARTING_OCARINA` granting Fairy Ocarina (SoH #6706); fixed `RSK_FULL_WALLETS` initialization order (SoH #6358); fixed Malon Egg and Zelda's Letter swap in `StartingItemGive` (SoH #6921); removed premature `EVENTCHKINF_EPONA_OBTAINED` (SoH #6846); synced preset tricks and locations in `SohGui` (SoH #7157); guarded C-button equip (SoH #7222); recorded 26 rando item gameplay-stat timestamps including `RG_CRAWL` (SoH #6883); guarded Bombchu timestamps, single Bombchu bag refills, and carrot HUD dimming (SoH #6717, #6371); improved rando generation thread-join safety (`IsRandoGenerating`, `WaitForRandoGeneration`, `JoinRandoGenerationThread`) (SoH #7136, #6786); guarded `Option::GetSelectedOptionText` clamping, `UIWidgets::Combobox`, `windowBackendsMap`, `SetSpoilerLoaded(false)` placement, and fixed spoiler log item-pool crash (SoH #7062, #6806, #6263, #7127).
  - **Runtime Hooks, Cutscene Skips & Actors (O4, O11, O13, O14):** added Ruto blue warp skip flags (SoH #6350); fixed Deku Tree blue warp age-switch crash (SoH #6258); added Master Sword pull swordless recovery on time travel (SoH #7112); added fast chest animation hook (SoH #6751); fixed Goron Link tunic shop buy behavior (SoH #6330); added skip-text hold guard (SoH #6873); added Forest Temple Poe sisters cutscene skip (SoH #6887); added vanilla behaviors `VB_BUSINESS_SCRUB_SPEAK` and `VB_SEND_MALON_HOME` (SoH #6255, #6299); fixed Malon castle hint text and Talon sleeping check (SoH #6308, #7211); cleaned up `SwitchAge` and forest stage actor guards (SoH #7286); added Big Poe target hook (SoH #7230).
  - **Hints, Messages & Region Logic (O3, O6):** added Ganon's Boss Key static hint condition (SoH #6546); fixed Goron Ruby message (SoH #6331); restored French accents and plural item messages (SoH #6295, #6332); added owl flight `RG_SPEAK_KOKIRI` logic (SoH #6912); backported dungeon and overworld region logic fixes across Dodongo's Cavern, Forest Temple, Shadow Temple, Spirit Temple, Water Temple, Death Mountain Trail, and Lake Hylia (SoH #7283, #7181, #7107, #6691); fixed Ganondorf boss-door spoiler log entry (SoH #6363); added Nabooru Iron Knuckle hook (SoH #7295); fixed vanilla shop and scrub prices and owl entrance destinations (SoH #6284).
  - **Majora's Mask Skeletons, Crash/UB, Logic & Enhancements (M1, M2, M3, M4, M10, M15):** unregister MM Player and Kafei skeletons on destroy and deduplicate `SkeletonPatcher` (2S2H #1980, #1800, #1689); bounded file-select loop and ensured ImGui format string safety (2S2H #1843, #1644); revised MM enemy soul and drop logic (2S2H #1454); reset Sun's Song state under Clock Shuffle (2S2H #1488); converted `RI_JUNK` on MM shop purchase (2S2H #1811); reverted pot, crate, barrel, and grass custom textures after check obtain (2S2H #1810); tuned Goron rolling speed threshold (2S2H #1834); excluded Hyper Enemies from shooting gallery (2S2H #1867); guarded Stone Tower block cutscenes (2S2H #1855); fixed shadow and Deku Baba frame interpolation (2S2H #1771, #1832).
- **POSIX process probe falls back to `ps` without `/proc`** (#1330). On macOS and BSD platforms without `/proc`, process liveness probing now falls back to `ps -o stat= -o lstart= -p <pid>` to detect zombie processes and reap tokens, fixing heartbeat timeouts when child processes exit.
- **Check Tracker navigation follow-ups** (#1382, issue #1189). The current area the tracker keeps for the game you are not playing now ends with the file: a slot load, a return to title and a new file forget it, so Majora's Mask's list, with Only Show Current Area on, no longer filters to another file's last scene. Majora's Mask's current area is known only on a randomizer file, as Ocarina of Time's is. Inside Lone Peak Shrine, Majora's Mask's list shows the shrine's own checks and Auto Scroll lands on them, instead of Goron Village's. Both games' lists still share one scroll (known issues).

---

# Release notes: v0.4.2-alpha ("Deckard Charlie")

**Status:** released. The release is cut as the tag `v0.4.2-alpha` on the commit that merges this text (the version
bump, the release workflow's title and these notes), whose code is `main` at `2bf5d33c` and whose docs are that commit.
The next release's draft starts above this section when something merges after the tag.
**Version:** `v0.4.2-alpha`, codename "Deckard Charlie" (`src/common/rsbs_version.h`). Under [`VERSIONING.md`](VERSIONING.md) the number is a `z`
bump: bugfix collection, stability improvements, and gameplay refinements without a new `oot.otr` (the archive version,
`project(Ship VERSION 9.1.1)`, is unchanged), so it keeps the film character "Deckard" and advances the NATO phonetic code word
from Bravo to Charlie. A build's window title reads `RedShipBlueShip v0.4.2-alpha+<commit> (Deckard Charlie)`, and `redship --version`
prints the same first line. Saves written by this version remain version 5; seeds come from generator 3 (bumping `RSBS_GENERATOR_VERSION` from 2u to 3u due to upstream pool and logic backports).
**Last release:** `v0.4.1-alpha` ("Deckard Bravo"), tagged 2026-10-30 at `c36ad916` (code tip `4b68e319`). Its notes
follow this section.
**Merged up to:** `main` at `2bf5d33c` (2026-10-31) for the code, 4 commits after the tag: pull requests #1322 to
#1325.
**Covers:** everything merged after `c36ad916`. Numbers in parentheses are pull requests; issues are written "issue
#N".
**Get it:** the [release page](https://github.com/penelopeduncan/redshipblueship/releases/tag/v0.4.2-alpha) carries
`redshipblueship-v0.4.2-alpha-windows.zip` and `redshipblueship-v0.4.2-alpha-linux.AppImage` once the tag's
`generate-builds` run finishes.

---

## Since v0.4.1-alpha

### Read this first

- **This is the third alpha release.** It incorporates critical crash, bounds, and audio backports from upstream Ship of Harkinian and 2Ship2Harkinian, restores Ocarina of Time Bean Souls item classification, adds MM shop and merchant item inspection tracking to the Check Tracker, auto-formats custom item messages, and advances the seed generator to version 3.
- **Upstream SoH and 2S2H stability, bounds, and audio backports** (#1323). Backported Tier 1 zero-golden-move stability fixes from upstream:
  - Removed premature `(PlayState*)OoT_gGameState` cast in `OoT_RunFrame`; zero-initialized `skyboxCtx` arrays in `OoT_Skybox_Init` and populated `SKYBOX_OVERCAST_SUNSET` segment 1 in `OoT_Skybox_Setup` (SoH #7045).
  - Bounds-checked `Item_GetSlot` against `OoT_gItemSlots` and `OoT_sExtraItemBases`, guarding `OoT_Item_Give` and `OoT_Item_CheckObtainability` (SoH #7021).
  - Guarded `INV_CONTENT(item.id)` with bounds check in `randomizer_item_tracker.cpp` (SoH #7103) and extended `sGauntletColors` in `z_player_lib.c` for RBA strength values 4-7 (SoH #6359).
  - Guarded inventory slot mapping and upgrade bounds in `debugSaveEditor.cpp` (SoH #6958).
  - Properly joined `randoThread` on exit in `OTRGlobals::~OTRGlobals` and `DeinitOTR` (SoH #7296).
  - Compared `originalIndex` against `dungeons[j].bossDoor` in `Entrance_Init` for boss room savewarp handling under dungeon entrance randomization (SoH #6676).
  - Initialized `realId` in `OoT_AudioLoad_AsyncLoadInner`, bounds-checked `fontId` in `OoT_AudioLoad_IsFontLoadComplete` / `SetFontLoadStatus`, and bounded persistent, permanent, and sample cache allocations in both OoT and MM audio heaps (SoH #7105, #6916, #6932).
  - Guarded unversioned `oot_save.sav` size in `SaveManager::ConvertFromUnversioned` and defaulted missing `filenameLanguage` (SoH #7090, #6157).
  - Guarded against null parent actor dereference in `EnAttackNiw` (2S2H #1935).
  - Added `EnOt_Reset` to `En_Ot_Profile` to clear static seahorse actor pointers across scene resets (2S2H #1469).
  - Gated Anju's grandmother story day-advance behind `VB_SCARECROW_DANCE_SET_TIME` so Clock Shuffle redirects to the next owned half-day instead of softlocking (2S2H #1479).
  - Prevented unsigned integer wraparound on narrower-than-4:3 aspect ratios in extended aspect ratio calculations (2S2H #1846).
  - Cleaned up pointer arithmetic in `MM_AnimTaskQueue_AddLoadPlayerFrame` using `(const uint8_t*)animData` (2S2H #1965).
  - Guarded Deku bubble `EnArrow` dereferences against `ACTOR_ARMS_HOOK` in `z_player_lib.c` (2S2H #1849).
  - Enabled `OBJECT_GI_SHIELD_2` alongside `OBJECT_RR` for Like Like Trap shield drops in `Traps.cpp` (2S2H #1857).
- **OoT Bean Soul item table entries restored** (#1322). Restored the 10 missing OoT Bean Soul rows in `games/oot/soh/Enhancements/randomizer/item_list.cpp` under `// Misc.`, matching upstream SoH. Bean souls were previously default-constructed in `itemTable`, causing them to be treated as unpopulated gap items; they are now properly classified as `RSBS_FILL_CLASS_PROGRESSION` with `RSBS_CHEST_GRADE_MAJOR`.
- **Auto-format `RG_CRAWL` message and guard `OoT_Message_Decode` bounds** (#1324). Auto-formatted custom get-item message for `RG_CRAWL` across English, German, and French, expanding color/newline formatting codes and ensuring a `MESSAGE_END` terminator is always written. Guarded `OoT_Message_Decode` in `z_message_PAL.c` against buffer overruns by injecting `MESSAGE_END` when buffer positions approach capacity.
- **Track observed and identified MM shop and merchant items in Check Tracker** (#1325). The Check Tracker now tracks whether Majora's Mask shop and merchant checks have been seen or identified before purchase:
  - Added `RandoCheckSeen` state (`RCSEEN_UNCHECKED`, `RCSEEN_SEEN`, `RCSEEN_IDENTIFIED`) stored in byte offset 9 of `RandoSaveCheck` (utilizing a former 1-byte alignment gap to keep struct size at 12 bytes and `.redsave` format unchanged).
  - Town and area shop items (`EnGirlA`) are marked seen upon shop initialization and shopkeeper dialogue, and identified when inspected on shelves.
  - Tingle map purchases (`EnBal`), Milk Bar drinks (`EnTab`), and Gorman Brothers milk (`EnIn`) are marked identified upon opening their purchase dialog.
  - Business Scrubs (`EnAkindonuts`, `EnScopenuts`) and the Powder Keg Goron (`EnGo`) mark checks seen when naming their offered item in dialogue.
  - The Check Tracker displays identified items with their name and price `(<itemName> - <price>)`, and seen items with their name `(<itemName>)`.

### Randomizer and logic

- **Upstream SoH and 2S2H pool and logic backports** (#1323).
  - Added missing `RG_FARORES_WIND` and scarce `RG_NAYRUS_LOVE` to item pool generation (SoH #6180, #6176).
  - Fixed map/compass pool generation passing explicit `count=1` to `AddFixedItemToPool` when not starting with maps/compasses, avoiding excess junk padding (SoH #6334).
  - Fixed inverted `IsBombchus(ignore, true)` check in `UpdateToFD` and progressive Bombchu bag handling in `Logic::ApplyItemEffect` (SoH #7117, #7274).
  - Always populate `destinationIndex` when `entrance->GetReverse() != nullptr` in `EntranceShuffle` (SoH #7085).
  - Backported OoT location access fixes across Forest Temple, Zora's River, Ganon's Castle, Spirit Temple, Water Temple, Gerudo Fortress, and Bottom of the Well (SoH #6248, #6154, #6314, #6254, #6275, #6251, #6818, #6247, #7324, #6674, #6743).
  - Fixed `Ship_Random` off-by-one upper bounds and `lower_bound` -> `upper_bound` in MM logic and starting items (2S2H #1777).
  - Extracted `Rando::GetComputedStartingItems` and filtered computed starting items (clocks, maps, songs, wallets) from the shuffled MM pool in `GeneratePools` (2S2H #1472).
  - Backported MM region logic fixes across Snowhead Temple, South, Spider Houses, Termina Field, West, Woodfall Temple, and Central (2S2H #1860, #1503, #1515, #1483, #1727).
- **Seed generator version bumped to 3** (#1323). Because upstream pool, logic, and `Ship_Random` backports alter item placement and determinism digests across seeds, `RSBS_GENERATOR_VERSION` was bumped from 2 to 3, and golden test digests were re-pinned.

---

# Release notes: v0.4.1-alpha ("Deckard Bravo")

**Status:** released. The release is cut as the tag `v0.4.1-alpha` on the commit that merges this text (the version
bump, the release workflow's title and these notes), whose code is `main` at `4b68e319` and whose docs are that commit.
The next release's draft starts above this section when something merges after the tag.
**Version:** `v0.4.1-alpha`, codename "Deckard Bravo" (`src/common/rsbs_version.h`). Under [`VERSIONING.md`](VERSIONING.md) the number is a `z`
bump: bugfix collection, stability improvements, and gameplay refinements without a new `oot.otr` (the archive version,
`project(Ship VERSION 9.1.1)`, is unchanged), so it keeps the film character "Deckard" and advances the NATO phonetic code word
from Alfa to Bravo. A build's window title reads `RedShipBlueShip v0.4.1-alpha+<commit> (Deckard Bravo)`, and `redship --version`
prints the same first line. Saves written by this version remain version 5 and seeds come from generator 2.
**Last release:** `v0.4.0-alpha` ("Deckard Alfa"), tagged 2026-10-28 at `37768b04` (code tip `347ba755`). Its notes
follow this section.
**Merged up to:** `main` at `4b68e319` (2026-10-29) for the code, 22 commits after the tag: pull requests #1285 to
#1320.
**Covers:** everything merged after `37768b04`. Numbers in parentheses are pull requests; issues are written "issue
#N".
**Get it:** the [release page](https://github.com/penelopeduncan/redshipblueship/releases/tag/v0.4.1-alpha) carries
`redshipblueship-v0.4.1-alpha-windows.zip` and `redshipblueship-v0.4.1-alpha-linux.AppImage` once the tag's
`generate-builds` run finishes.

---

## Since v0.4.0-alpha

### Read this first

- **This is the second alpha release.** It addresses stability, pause-save persistence, cross-game mod handling, and
  tracker usability discovered following the `v0.4.0-alpha` milestone.
- **Majora's Mask pause-save keeps its entrance and respawn** (#1317, issues #1298, #1302). Backported
  2Ship2Harkinian's pause-save entrance and respawn persistence (2Ship commits `16ef59bae`, `96611c3b3`). A reload
  after a Termina save opens in Hyrule, as in OoTMM; the first crossing into Termina after the reload arrives at the
  entrance the save recorded: a temple save returns to the temple, and with Remember Save Location on any pause save
  or autosave returns to its place (otherwise to South Clock Town). Corrected 2026-11-02: these notes first said the
  reload itself returned to the exact entrance and respawn of the save, which is not so for a paired file. The return
  on the first crossing comes with PR #1353 (issue #1348), merged after `v0.4.4-alpha`.
- **Menu Reset and Ctrl+R reset Majora's Mask while running** (#1315, issue #1274). The menu header's red Reset button
  and the Ctrl+R shortcut now dispatch to Majora's Mask's reset handler (`MM_gGameState`) when Termina is active,
  resolving the issue where resets were ignored outside Hyrule.
- **Cross-game mod eviction, actor overlay bounds, and UAF prevention** (#1311, #1319, #1320, issue #1308). Switching
  between Hyrule and Termina now evicts departing game mod archives from the active `ArchiveManager` to prevent
  conflicting textures, models, and scripts. `FileAltExists` and `UnloadOriginalWhenAltExists` verify that alt assets
  belong to currently mounted archives before attempting alt-replacement or eviction, preventing use-after-free
  crashes. `MM_Actor_Delete` validates actor overlay entries against table bounds with a per-actor canary, and
  `EnOkuta` and `SkelAnime` enforce limb count bounds against model definitions.
- **Moon crash New Cycle trade item crash fix** (#1307). Fixed a crash during New Cycle moon crashes with Skip Story
  Cutscenes enabled when a trade item or bottled drink was assigned to a C or D-pad button.
- **Moon crash respawn lands in South Clock Town** (#1288, issue #1278). After the moon falls, a paired file now
  consistently respawns at South Clock Town spawn 0 (`0xD800`, the Song of Time and crossing spawn), avoiding an
  unintended jump into the Happy Mask Salesman's Clock Tower interior cutscene (`0xC030`).
- **Paired-world creation per-attempt budget rises to 60 s** (#1285). The per-attempt generation floor was raised from
  30 s to 60 s (2500 fill rounds per attempt, 5000 per creation event; overlay ceiling 180 s), giving complex seeds
  ample headroom to complete generation without spurious timeouts.
- **Tycoon's Wallet holds 999 rupees in Majora's Mask** (#1297). Termina now recognizes Ocarina of Time's Tycoon's
  Wallet, displaying a full 3-digit counter (up to 999) with a purple rupee icon.
- **Full Wallets fills shared wallet when receiving a far game wallet** (#1304). Under Full Wallets, finding the other
  game's wallet now properly tops off the shared wallet to capacity.
- **Foreign item graphics in shops and get-item cutscenes** (#1295, #1310, issue #1299). Ocarina of Time shops and
  get-item cutscenes now display Majora's Mask clock items using the Clock Tower clock model instead of a placeholder '?'
  stand-in (#1295). Termina shops and get-item cutscenes display Ocarina of Time boss souls as tinted flames (#1310).

### Randomizer and logic

- **Hookshot Ladders trick backported** (#1318). Backported `RT_HOOKSHOT_LADDERS` and the logic helpers
  `CanClimbLadder` and `CanClimbHighLadder` from upstream Ship of Harkinian into Ocarina of Time logic.
- **Shuffle Climb ladder re-gating** (#1291). With Shuffle Climb enabled, OoT logic and the Check Tracker now enforce
  Climb requirements on ladders re-gated in upstream SoH.
- **Scene-dependent item usability logic** (#1290). OoT logic now checks item usability within specific scenes, such as
  requiring weapons permitted indoors before considering house pots reachable under Shuffle Grab.
- **Shuffled fairy check behavior** (#1292). Shuffled fairies in OoT now behave strictly as item checks without
  providing an unintended health or magic refill upon collection; vanilla fairies continue to heal and refill.
- **Gossip Stone and Sun's Song fairy double-spawns prevented** (#1312, issue #1296). Playing an Ocarina song at a
  Gossip Stone or Sun's Song at a fairy spot while its shuffled fairy is already active no longer spawns a duplicate.
- **Astral Observatory access logic** (#1314, issue #1306). MM logic now strictly requires the Bombers' Code or the
  Backflip Over Bomber Guard trick to enter the Astral Observatory from East Clock Town.

### Trackers and UI

- **Check Tracker improvements** (#1293, #1309). Skipped checks now sink to the bottom following SoH's sorting order,
  and the far pane correctly marks checks skipped across both games (#1309). Added a "Scroll to Current Area" button
  and a dedicated visibility toggle for "Only Show Current Area" (#1293).
- **Tatl ISG title casing and Audio Editor MM scroll** (#1316, issue #1276). Title-cased "Tatl ISG (Restoration)" and
  preserved scroll captures in the Audio Editor's MM pane.

### Build and Diagnostics

- **Release map files** (#1313, issue #1303). CI builds now emit `redship.map` as build artifacts and attach them to
  releases to assist in diagnostic and crash dump analysis.

---

# Release notes: v0.4.0-alpha ("Deckard Alfa")

**Status:** released. The release is cut as the tag `v0.4.0-alpha` on the commit that merges this text (the version
bump, the release workflow's title and these notes), whose code is `main` at `347ba755` and whose docs are `main` at
`53a49d42` plus that commit. The next release's draft starts above this section when something merges after the tag.
**Version:** `v0.4.0-alpha`, codename "Deckard Alfa" (`src/common/rsbs_version.h`), the first alpha: the stage word
(`RSBS_VERSION_STAGE`) moves from `prealpha` to `alpha`. Under [`VERSIONING.md`](VERSIONING.md) the number is a `y`
bump: major features and fixes without a new `oot.otr` (the archive version, `project(Ship VERSION 9.1.1)`, is
unchanged), so it takes a new film character and the code word starts again at Alfa. A build's window title reads
`RedShipBlueShip v0.4.0-alpha+<commit> (Deckard Alfa)`, and `redship --version` prints the same first line. Saves
written by this version are version 5 and seeds come from generator 2 (Read this first).
**Last release:** `v0.3.1-prealpha` ("Ripley Bravo"), tagged 2026-10-23 at `038ae33d` (code tip `c1023282`). Its notes
follow this section.
**Merged up to:** `main` at `347ba755` (2026-10-27) for the code, 67 commits after the tag: pull requests #1174 to
#1271 (#1174, #1179, #1183, #1193, #1208, #1214 and #1241 are docs; the numbers in that range that are not listed
below are issues); then the docs of #1273 (`53a49d42`) and the release commit.
**Covers:** everything merged after `038ae33d`. Numbers in parentheses are pull requests; issues are written "issue
#N". The operator played one path of it on the `347ba755` build on 2026-10-27, the Mido's House debug seed through
the crossing to Woodfall Temple, which rose at the first attempt (Read this first); nobody has played the rest. Every
change below is locked by test rows except the warp-song prompt's hint
(#1181; Mido's and the boss door's hints have generation coverage in a paired world since #1207, not a lock row), the
Nearly No Logic cow rule (#1178), the capital P's width (#1198) and the debug-print font path (#1206), the last two
locked by source checks in the Python tests, and the Mido's House debug seed (#1265, #1268: a fixture, made again);
#1174, #1179, #1183, #1193, #1208, #1214 and #1241 are docs. The Majora's Mask settings rows (#1242 to #1271) are
locked for their page, their key and the linking of their code; what each setting does in play is 2Ship2Harkinian's
code, run by no test row.
**Get it:** the [release page](https://github.com/penelopeduncan/redshipblueship/releases/tag/v0.4.0-alpha) carries
`redshipblueship-v0.4.0-alpha-windows.zip` and `redshipblueship-v0.4.0-alpha-linux.AppImage` once the tag's
`generate-builds` run finishes. What to test first is section W of [`playtest-2026-09.md`](playtest-2026-09.md).

---

## Since v0.3.1-prealpha

### Read this first

- **This is the first alpha.** The paired game is playable end to end through Woodfall: on 2026-10-27 the operator
  played the Mido's House debug seed on the `347ba755` build, opened the Mido's House chests, crossed at the Happy Mask
  Shop, received the Sonata of Awakening and the Deku Mask at the Clock Tower, and raised Woodfall Temple as Deku Link
  at the first attempt (issue #1070, below). Every menu row of both games has a home: Majora's Mask's settings sit
  beside their Ship of Harkinian twins, apart from the few that cannot act in paired play (listed below), and the
  Combo header is gone (#1242 to #1271, #1248). Saves are version 5 and
  seeds come from generator 2 (#1264, next items). Alpha does not mean finished: expect bugs and missing features, and
  a release can still break saves or seeds; each break is named here first. The open issues are in
  [`known-issues.md`](known-issues.md).
- **Woodfall Temple rises (issue #1070).** The operator's retest above closes the issue's retest condition. No code
  changed for it: its two reports came from the position box of Majora's Mask's own trigger (Deku Link must stand on
  the Deku Scrub symbol) and from the D-pad ocarina of `v0.2.0-prealpha`, fixed by #1099 in `v0.3.0-prealpha` (issue
  #1062).
- **Rupees, hearts, magic and ammo earned or spent between loading a paired file and the first save or crossing are
  no longer lost or refunded, and a file saved from Termina shows the right wallet, bags and hearts in Hyrule at
  once** (#1186, issue #1163). On `v0.3.1-prealpha` nothing reconciled Ocarina of Time with the shared pool at a
  load: what you earned in Hyrule before your first save or crossing was dropped at that crossing or save (and what
  you spent came back), and a file saved in Termina showed Ocarina of Time's older wallet, bags and hearts until the
  first crossing. Loading a paired file now applies the shared pool to Ocarina of Time as the file loads. It
  also fixes the load half of issue #1159: a Piece of Heart found in Termina counts toward Hyrule's next heart
  straight after a load. Files from `v0.3.1-prealpha` load as before; this fix did not change the save format (#1264
  did, next item).
- **Saves written by this build are version 5, and older builds refuse them** (#1264). The cross-game outbox grew a
  new block in the `.redsave` file (Cross-game outbox, below). Files from `v0.3.1-prealpha` and every earlier
  version-4 file load unchanged and are written as version 5 at their next save; from then on `v0.3.1-prealpha` and
  older builds refuse that file, because its version is outside their window. Back up `Save/` before you try this
  build if you may go back.
- **Seed packages from every earlier build are refused: generate the seed again** (#1264). Lifting the 64-crossing
  limit per side moves every world that reached it, so the seed generator's version is now 2: the same seed shows a
  different fingerprint at file select, and a seed package written by a generator-1 build is refused with "Seed
  package from another generator". The Mido's House debug seed was made again for generator 2 (#1268). The
  settings fingerprint (`comboSettingsHash`) moved in all eight golden digests (the generator label only), and
  `seed-digest-shopsanity`'s Majora's Mask placements, hints and free stones moved, because that world reached
  exactly 64 crossings into Hyrule; its crossings did not move.
- **Seeds.** The same seed and settings no longer make the same world as `v0.3.1-prealpha`. Two Majora's Mask logic
  gates (#1178) put Epona's Song and the Circus Leader's Mask, checks in every paired world, in a later sphere, so
  the single bag's crossings move; and gossip stones that read "No Hint" now read gag lines (#1181), which changes
  the hint text after the first such stone. Eight golden digests re-pinned (#1178: placement, crossing and hint
  fields; #1181: `ootHintDigest` only); `seed-digest-armed-caps` and the settings fingerprint (`settingsHash`,
  `comboSettings`) did not move. A file keeps the world it was created with.
- **Files created before #1181 keep their "No Hint" stones**, because hints are saved with the file. Create a new
  file to get gag lines.
- **A file in progress that has freed exactly one of the Double Cell and Steep Slope carpenters in the Thieves'
  Hideout loses an item after updating** (#1205, issue #1191). The two carpenters' keys now award their own cells'
  checks (Ocarina of Time randomizer, below); before, each awarded the other's. A save made before this fix that freed
  exactly one of the two cells shows that cell collected without its item, and gets the other cell's item twice:
  the remaining guard gives again the item you already received, and the freed cell's own item is lost for that file.
  Free the second cell before updating, or start a new file. Saves that freed neither or both cells are unaffected.
  A save does not record which build resolved the key, so no migration can repair it; breaking saves this way is
  accepted in the pre-alpha period.
- **Custom player models no longer crash the game at the first draw** (#1197, issue #1190). Since the January symbol
  namespacing, a skeleton mod whose limbs use Fast64's `gEmptyDL` marker for a limb with no mesh (the Heroine of
  Time Malon pack, for example) crashed where Link is first drawn: on the title screen with Alt Assets on, or when
  child Link first appears. Such a limb has no display list again. On an older build, disable the pack or turn Alt
  Assets off.
- **The Combo Tracker is now the Check Tracker, and the Combo Item Tracker the Item Tracker; SoH's own windows of
  those names are retired** (#1192, Trackers below). Open them from Randomizer > Check Tracker and Randomizer > Item
  Tracker.
- **The Combo header is gone** (#1248, Menus below): every Majora's Mask setting sits beside its Ship of Harkinian
  twin, Settings has OoT Mods and MM Mods, and Save Files is under Dev Tools. A menu last left on a Combo page opens
  on that page's new home. Older sections of these notes name the pages of their day: Combo > Windows is Randomizer >
  Check Tracker (and Randomizer > Item Tracker), Combo > Tracker Settings is Randomizer > Item Tracker, Combo >
  Majora's Mask is Enhancements > Quality of Life and Skips & Speed-ups, Combo > MM Mods is Settings > MM Mods,
  Combo > Save Files is Dev Tools > Save Files, and Combo > Cross-Game Rules, MM Randomizer and MM Tricks are
  Randomizer > Cross-Game, MM Randomizer and MM Tricks.
- **Majora's Mask's settings are in the shared menu** (#1242 to #1271, issue #1233). About 270 of
  2Ship2Harkinian's settings rows had no row in the shared menu, or no linked code, or both; they now sit on the
  Ship of Harkinian page that holds their twin, apart from a few that cannot act in paired play (listed below).
  Majora's Mask's first-person, right-stick aiming and free-camera Y axes start inverted, as Majora's Mask
  plays, and can at last be turned off (Settings > Controls > Popout Bindings Window > Camera Controls). The
  one-time import of 2Ship2Harkinian's settings runs only on the first boot of an install: see "Majora's Mask
  settings in the shared menu", below.

### Majora's Mask settings in the shared menu

The 2026-10-27 audit of 2Ship2Harkinian's menu (issue #1233, sections issues #1235 to #1240) found about 270 settings
rows a player could not reach in the single executable, or whose code was not linked, or both. Twenty lanes added
them through one seam for Majora's Mask rows hosted on Ship of Harkinian's pages (#1244): each row sits on the page
that holds its twin, or in a "Majora's Mask" block on the page of its nearest relatives, its code is linked, and its
tooltip ends "Majora's Mask only." A row whose name matches the SoH row beside it carries an "MM" label. Where one
setting already meant the same thing in both games, the one SoH row now drives both. The leftovers are tracked in
issue #1272.

What you will notice first:

- **The camera is no longer stuck inverted in Termina.** Majora's Mask's aiming, right-stick aiming, shield and
  camera inversion and sensitivity have their own rows in the Bindings window (Settings > Controls > Popout Bindings
  Window > Link (P1) > Camera Controls), beside SoH's. Majora's Mask's first-person, right-stick aiming and free-camera
  Y axes still start inverted, as Majora's Mask plays, and can now be turned off (#1243).
- **Disable Navi Call Audio also mutes Tatl's call**, and Link's Voice Pitch Multiplier changes Link's voice in
  Termina (Enhancements > Audio Editor > Audio Options); two new rows mute the Clock Town carpenters and the crying
  Goron child (#1242).
- **Every volume slider changes Majora's Mask at once**, instead of after a restart, and Settings > Audio has an
  Ambience Volume slider for Majora's Mask's wind, birdsong and night sounds, right after Sound Effects Volume (#1244).
- **MM Fast Text** has its own row under Text Speed (Enhancements > Skips & Speed-ups > Text): text draws fast and
  holding B advances it (#1247).
- **SoH's Mirrored World mirrors Termina** (Enhancements > Extra Modes): Always, Random and the Dungeons modes mirror
  Majora's Mask per scene; Dungeons (MQ) leaves it unmirrored, since Majora's Mask has no Master Quest (#1256).
- **The Cosmetics Editor reaches Majora's Mask**: its HUD can be moved, scaled and hidden, and its buttons, hearts,
  magic, Link's forms, arrows and trails take SoH's colours (below).
- **Coming from 2Ship2Harkinian?** The one-time import of 2Ship2Harkinian's settings now brings over every Majora's
  Mask setting that has a row (#1270), below.

By page:

- **Settings > Controls, Bindings window.** Camera Controls: the inversion and sensitivity rows above (#1243); MM Gyro
  Aiming and its four axis rows, MM Max / Min Camera Height Angle for the free camera, and MM Debug Camera, which takes
  over from Free Look while it is on (#1251). Modifier Buttons: Majora's Mask's walk and swim speed modifiers (hold or
  toggle), kept apart from SoH's (#1251).
- **Enhancements > Quality of Life.** Under Autosave, MM Autosave Interval (shown while Autosave is on; Autosave
  itself applies to both games) (#1248). A "Majora's Mask" block at the end of Time of Day: Do Not Reset Bottle
  Contents, Do Not Reset Razor Sword, Do Not Reset Time Speed, Keep Express Mail, Stop Oceanside Spider House Squatter
  and Oceanside Wallet Any Day (#1245), then Game Over Prompt and Better Double Time (#1248). Under Saving, Pause
  Menu Save, which saves the paired file (#1247). Under Controls, Manual Jump, Prevent Diving Over Water and Infinite
  Deku Hopping (#1246). Do Not Reset Rupees and Do Not Reset Consumables have no row: the shared rupees and ammo
  survive every Song of Time, and the Powder Keg and Magic Beans follow the file's Keep Items on Cycle Reset (#1245).
- **Enhancements > Skips & Speed-ups.** MM Fast Text (above); Skip Time Song Cutscenes right after Skip Song
  Cutscenes (#1248); a "Majora's Mask" block with Fast Bank Selection, Auto Bombers' Code and eight time savers (the
  swamp boat, Both Gallery Rewards, the lab fish, Dampe, Faster Scene Transitions, the Powder Keg certification, the
  Ballad of the Windfish and the automatic bank deposit) (#1247, #1262); under Animations, MM Vine/Ladder Climb Speed,
  Faster Push/Pull, Fast Deku Flower Launch and Fierce Deity Putaway (#1246).
- **Enhancements > Items.** Equipment: Two-Handed Sword Spin Attack, Great Fairy Sword B-Button Attack and Better Picto
  Message; Boomerang: Instant Fin Boomerangs Recall (#1246); Explosives: Remote Bombchu Control (#1251); Masks: eight
  rows (Equippable While Swimming, Blast Mask Has Powder Keg Force, Fast Transformation, Fierce Deity's Mask Anywhere,
  Persistent Bunny Hood, No Blast Mask Cooldown, Goron Rolling Ignores Magic, Goron Rolling Fast Spikes); Ocarina: six
  (Pause Owl Warp, Enable Sun's Song, Zora Eggs for Bossa Nova, Faster Song Playback, Skip Soaring Cutscene and
  Underwater Ocarina) (#1253).
- **Enhancements > Difficulty.** Under Drops, MM Enable Bombchu Drops turns bomb drops into Bombchu drops only once
  you hold Bombchus, so it never hands out Bombchus the seed has not given you in either game; SoH's own Enable
  Bombchu Drops does not change Majora's Mask (#1246). A "Majora's Mask" block: Jinxed Timer, Lower Bank Reward
  Thresholds, Disable Takkuri Steal, Deku Guard Search Balls, Gibdo Trade Sequence, Hidden Grottos Visibility, Frog
  Choir Count, Milk Run Reward Options and Ammo Buyback (#1256).
- **Enhancements > Extra Modes.** Mirrored World (above); Play as Kafei, Hyrule Warriors Styled Link and Time Moves
  When You Move (#1256).
- **Enhancements > Minigames.** Town and Swamp Archery Score and Mark Gallery Octoroks under Shooting Gallery, and a
  "Majora's Mask" block for the Bombers' hide-and-seek, Swordsman School, Honey & Darling, Romani's practice, the
  Doggy, Gorman, beaver and Goron races, the Cucco Shack, boat archery, Koume and the Treasure Chest Shop (#1255). On a
  randomizer file a shortcut win hands the check's item once, never a vanilla reward in its place.
- **Enhancements > Graphics.** Clock Type (MM3D Style or Text Only) and 24 Hours Clock in the UI column; Motion Blur
  Mode, Interpolate Motion Blur, Motion Blur Strength and Dynamic Motion Blur with its strength (Dynamic Motion Blur
  is live only while Majora's Mask runs); Fix Scene Geometry Seams and Disable Scene Geometry Distance Check; the
  scene-geometry and Fix Out of Bounds Textures switches take effect in Majora's Mask without a restart (#1254).
- **Enhancements > Fixes.** Each Majora's Mask row at the end of the SoH section that holds its relatives: Fix Epona
  Stealing Sword, Fix Fierce Deity Z-Target Movement, MM Power Crouch Stab, Fix Targeting Camera Snap, Fix Ammo Count
  Color, Fix Ikana Great Fairy Fountain Color, Fix Text Control Characters, Fix Completed Heart Container Audio, Tatl
  ISG (restoration), Constant Distance Backflips and Sidehops, Side Rolls, Faster Swim, Woodfall Mountain Appearance,
  JP Deku Palace Grottos and Bonk Collision (#1252).
- **Enhancements > Cheats.** MM Consumables under Infinite..., MM Unrestricted Items beside SoH's, and a "Majora's
  Mask" block with Longer Deku Flower Glide, Elegy of Emptiness Anywhere, Stop Time in Dungeons and Unbreakable Razor
  Sword (#1245).
- **Enhancements > Timers and Time Splits.** Majora's Mask's In-Game Timer is back, with its mode (Real-Time or
  In-Game Time), background and scale; on a paired file it measures Majora's Mask only. Time Splits has its six
  options, and the Time Splits window shows 2Ship2Harkinian's list management and split entries while Majora's Mask
  runs (#1258).
- **Enhancements > Audio Editor.** The Tatl call, voice pitch and mutes (above, #1242), and a new "Majora's Mask" tab
  that replaces, locks, shuffles and resets Majora's Mask's background music, fanfares, events, battle music, ocarina,
  instrument and song sequences, with its own shuffle pool; Automatically Randomize All Music and Sound Effects
  reaches Majora's Mask on a new scene or at randomizer generation (#1261).
- **Enhancements > Cosmetics Editor, HUD Placement.** A "Majora's Mask" section moves, scales and hides the B, A,
  Start and C buttons, the D-pad items, the minimap (#1257), the three-day clock in all three styles, hearts, magic
  meter, timers, carrots, minigame score and the rupee, key and skulltula counters (#1266); its HUD Preset (Vanilla,
  Hidden, Widescreen) covers them all.
- **Enhancements > Cosmetics Editor, colours.** SoH's A, B, C, D-Pad and Start buttons, small-key icon, minimap and
  spin attack rows colour Majora's Mask too, and the HUD tab has a Rupee Icon row (#1259). Hearts, Heart Border, DD
  Hearts and Magic (with its Active and Border rows) colour Majora's Mask's hearts and meter, and Kokiri Tunic and
  Hair colour human Link in Termina; Beating Hearts, DD Beating Hearts, Chateau Magic and the Deku, Goron and Zora
  forms and Kafei get rows of their own (#1269). The Arrow Effects rows colour Majora's Mask's fire, ice and light
  arrows, SoH's Kokiri Sword, Deku Stick and Boomerang trails colour Majora's Mask's, and a "Majora's Mask" block on
  the Effects tab has the Razor, Gilded, Great Fairy and Fierce Deity sword trails and the Deku spin, Zora punch and
  Zora kick trails (#1271).
- **Dev Tools > General.** Frame Advance, Advance 1 and Advance (Hold) step whichever game is running, Termina
  included. Under Warping, MM Better Debug Warp Screen (Majora's Mask's map select), MM Set Warp Point, MM Warp to
  Warp Point and MM Clear Warp Point; a "Majora's Mask" block has the Prevent Actor Update, Prevent Actor Draw,
  Prevent Actor Init and Disable Object Dependency switches, which turning Debug Mode off clears;
  Debug Save File Mode applies to Majora's Mask's own new saves, never to a paired world's (#1260).
- **The 2Ship2Harkinian settings import** (#1270). On the first boot of an install, the importer reads a standalone
  `2ship2harkinian.json` and now brings over every Majora's Mask setting that has a row (the camera inversion and
  sensitivity, gyro, Fast Text, motion blur, the cheats, the time savers and more), not just the settings both games
  share; a setting already changed in this build keeps its value. It runs once per install: an install that has
  already booted has the stamp `"TwoShipImport": {"Completed": true}` in `shipofharkinian.json`, and gets the wider
  import only after that entry is removed. Custom colours saved under 2Ship2Harkinian's `gCosmetic.Hearts`,
  `gCosmetic.Magic` and `gCosmetic.Player.Human` keys are not carried (issue #1272); set them again in the Cosmetics
  Editor.

Settings with no row on purpose: Fix Console Crashes (Majora's Mask's console-crash fixes are always on, #1252),
Authentic Logo (its console logo shows only on an unpaired `--game mm` boot, #1254), 3rd Save File Slot, Persistent
Owl Saves and Disable Save Delay (none can act in paired play, #1247), Do Not Reset Rupees and Do Not Reset
Consumables (above), and 2Ship2Harkinian's About panel (issue #1272).

### Menus: the Combo header is gone

- **Every Majora's Mask row sits beside its Ship of Harkinian twin** (#1248, issue #1133): the menu's headers are
  Settings, Enhancements, Randomizer, Network and Dev Tools, with no Combo header. Combo > Majora's Mask's rows went
  to Enhancements > Quality of Life (MM Autosave Interval, Game Over Prompt, Better Double Time) and Skips &
  Speed-ups (Skip Time Song Cutscenes).
- **Settings has OoT Mods and MM Mods**, side by side in the sidebar: OoT Mods is Ship of Harkinian's Mod Menu,
  renamed, and MM Mods is Majora's Mask's mod list, formerly Combo > MM Mods, with the same order arrows and disable.
  **Save Files** is the last page of Dev Tools.
- **A menu last left on a Combo page reopens on that page's new home**, and one last left on Settings > Mod Menu
  reopens on OoT Mods. The menu search finds the moved rows on their new pages.

### Shared items

- **Buying a bomb bag in Termina fills your shared bombchus at once**, and so does Ocarina of Time's bomb bag found
  on a Majora's Mask check; before, Termina showed no bombchus until the next arrival (nothing was lost). Hyrule
  names Majora's Mask's chu packs by count: "You found 1 Bombchu (MM)!", and "5 Bombchus" or "10 Bombchus". Termina
  holds bombchus only under a bomb bag, by design (OoTMM's Majora's Mask default); the count waits in the shared pool
  until then (#1184, issue #1160).

### Cross-game items

- **Majora's Mask's songs draw as notes on Hyrule's shelves and in its get-item cutscene**, in 2Ship2Harkinian's
  colour for each song (pink for the Song of Healing, red for the Goron Lullaby, purple for the Oath to Order),
  instead of the "?" stand-in; the Sun's Song, Song of Time, Song of Storms and Epona's Song show Ocarina of Time's
  own note in Ocarina of Time's colour (#1185, issue #1167).
- **Ocarina of Time's Gerudo Mask and the six medallions draw correctly in Termina**: each host now draws another
  game's model under that game's own setup list, where Majora's Mask used its own, different entry and smeared the
  texture (#1185, issue #1171).
- **Majora's Mask's masks and stray fairies in Hyrule's chests draw Ship of Harkinian's mask and fairy chests** when
  Containers Match Contents is on, where they drew the gold major chest (#1213, issue #1172). Ocarina of Time's own
  masks keep the major chest, as OoTMM grades them.
- **Ocarina of Time's Piece of Heart, Heart Container and Double Defense get the heart chest again** (#1213; SoH
  `614ec084f`); the Treasure Chest Game's heart stays a lesser chest. A Majora's Mask chest holding one of them shows
  Majora's Mask's heart chest.

### Cross-game outbox

- **The cross-game outbox holds up to 2048 pickups, and a seed can place any number of the other game's items on a
  side** (#1264, issue #1222; the operator's ruling of 2026-10-27). The outbox, which carries the other game's items
  you pick up until your next crossing, had 64 fixed slots, and the single bag never put more than 64 of one game's
  items in the other game's world. The 64 slots are kept and a new block of the save carries the rest; the fill's
  64-per-side cap is gone, so seeds mix the two games' items as OoTMM's do. The save format and the seed generator's
  version moved with it (Read this first). A moon-crash reset restores the overflow with the fixed slots (#1267).
- **A full outbox holds a pickup instead of losing it** (#1250, issue #1222). Before, a check in Termina that held a
  Hyrule item was marked delivered, and a shop slot sold with its price charged, even when the outbox had no room,
  and the item was lost. Now the item is held with an "Outbox full: cross to Hyrule to send it" toast ("cross to
  Termina" in Hyrule) and given after your next crossing; a Majora's Mask shop or Tingle refuses the sale and charges
  nothing, and counted packs and capacity upgrades wait for the crossing too. Since #1264 this needs 2048 un-redeemed
  pickups in one game.

### Keys and reticles

- **Termina's dungeon keys draw 2Ship2Harkinian's dungeon key models**: a small-key and a boss-key body shared by the
  four temples, each with its temple's emblem in the temple's colours (#1213, issue #1172; 2S2H `5d96fd84f`,
  `f56c7939e`). The boss key no longer draws its translucent gem, as in 2Ship2Harkinian. The models are in
  `2ship.o2r`: the GitHub Actions builds generate it and carry them; a locally staged tree needs the
  `Generate2ShipOtr` target run again, and until then the keys keep their tinted vanilla model. A Majora's Mask key
  drawn in Hyrule keeps its current look.
- **The Hookshot reticle turns green on a hookshot surface in Termina too** when Enhancements > Items > Hookshot >
  Targetable Hookshot Reticle is on, in the Cosmetics Editor's Hookshotable Reticle and Non-Hookshotable Reticle
  colours, as in Hyrule: the one option drives both games (#1212, issue #1173). It never turns green on an enemy.
- In Hyrule the **Bow, Slingshot and Boomerang reticles no longer turn green on hookshot targets** with that option
  on; only the Hookshot and Longshot reticles do (#1212; SoH `6340ad3d5`).

### Majora's Mask options

- **Keep Items on Cycle Reset** (OoTMM's option, off by default; #1194, issue #1175): a checkbox on Randomizer > MM
  Randomizer, right after Moon Crash Behavior. With it on, the Song of Time, the new day after the credits and a New
  Cycle moon crash keep your Powder Keg and Magic Beans; with it off the Song of Time takes them, as in vanilla
  Majora's Mask and in OoTMM. Rupees and the shared ammo are kept in every world, and the pictograph is still lost.
  It is frozen when the file is created, and loading the file puts its value back on the page. Like Moon Crash
  Behavior it is part of the world's identity, so turning it on changes the placements a seed makes; left off, no
  seed moves. Issue #1175's keg "with its slot but no keg" was this reset: a keg found in Hyrule arrives as one keg,
  and the three-day reset emptied it.
- **Shuffle Time no longer hands out hours the file does not own** (#1230, issue #1229). When no owned half-day is
  left, the moon falls at the end of the last owned one, as in OoTMM: a file without Time (Night 3) no longer jumps
  from 6:00 PM on Day 3 to 12:00 AM and gets six "Final Hours" with the Clock Tower open. The **Final Hours Start
  Time** row is retired: it is drawn disabled with "Option is Retired" and has no effect. Under Moon Crash Behavior
  "Last Save", a save taken shortly before the last owned half-day ends no longer crashes the moon again right after
  the restore. The Song of Double Time's prompt names "the Moon's Fall" when nothing owned is ahead, and the
  Scarecrow's dance then leaves the clock where it was: the scene fades and reloads with no message, which is
  intended. Logic never counted those hours, so placements do not move.

### Hints

- **Gossip stones' junk hints read gag lines again.** Under Balanced (the default) about one stone in eight read
  "No Hint", and under Useless all of them (#1181, issue #1162; SoH `2f262f492`).
- Three more Ship of Harkinian hint fixes came with it (#1181): under 1 to 3 Ganon's Trials the trial hints name
  required trials (all six were hinted, taking four stones), and an item hint naming several places keeps every
  name (SoH `af485bf64`); Mido's Hint and Boss Door Hints now show their text when on (SoH `983d04d36`); and with
  warp songs shuffled and Warp Song Hints off, playing a warp song asks about "a mysterious place" instead of naming
  its vanilla destination (SoH `0dcd52e5c`; the prompt only, the warp is unchanged).
- **A shuffled dungeon map's text box names its dungeon again, with the map icon, and the Great Deku Tree Compass
  shows the compass text instead of the map's** (#1207, issue #1187): the halves of SoH `983d04d36` that #1181 left
  out. With them, Ship of Harkinian's message text replacement no longer loops forever when a replacement contains
  the text it replaces, so an item text that puts its icon on every page can no longer hang the game when it runs to
  a second page (ported from SoH `983d04d36`, with the search resuming after the inserted text). Mido's hint and the
  boss-door hints now have generation coverage in a paired world, including a boss key the single bag put in
  Termina.

### Logic

- **Ocarina of Time** (Ship of Harkinian's location logic): under Shuffle Jabber Nuts, Song from Malon and the four
  Thieves' Hideout carpenters need the Hylian jabber nut; under Shuffle Grab, Talon's chickens need the Power
  Bracelet; and the Haunted Wasteland carpet salesman needs both the nut and his price, where a missing pair of
  brackets let any jumpslash reach him (#1178, issues #1168, #1182; SoH `c906c71f7`, `63597ec63`, `1413ceb33`,
  `0702b11b9`).
- **Majora's Mask** (2Ship2Harkinian's region logic): Romani Ranch's six cows, Epona's Song and the alien drop need
  the Milk Road boulder broken (the Goron Mask and a Powder Keg), and the Circus Leader's Mask needs Romani's Mask.
  Nearly No Logic never leaves Epona's Song on a cow (an unpaired Majora's Mask file only) (#1178; 2S2H `9b699dee1`,
  `cc5d87143`, `b754231c3`).

### Ocarina of Time randomizer

- **The Double Cell and Steep Slope carpenters' keys award their own cells' checks**; each awarded the other's
  (#1205, issue #1191; SoH `2bc50f605`). A file in progress that freed only one of the two: Read this first.
- **Under Shuffle Master Sword, a respawn out of the Ganon's Tower collapse or Ganon's arena no longer gives the
  Master Sword the seed placed elsewhere** (#1223, issue #1218): dying and picking Continue, letting the escape timer
  run out, or voiding out. A sword you already found is still put back on B, and with Shuffle Master Sword off, or on
  a vanilla file, the respawn gives the sword as before. Inherited from Ship of Harkinian.
- **Under Shuffle Jabber Nuts the Deku Theater leader gives the seed's item and no vanilla capacity upgrade** (#1226,
  issue #1217). Before, the randomizer's theater skip turned itself off under the option and the vanilla judge gave a
  Deku Stick or Deku Nut capacity upgrade on top of the theater check, which under Deku Stick Bag or Deku Nut Bag
  shuffle handed over the bag the seed placed elsewhere. A vanilla file still gets the upgrades.

### Majora's Mask randomizer

- **The seed's Razor Sword stays the Razor Sword** (#1224, issue #1215): the Song of Time and breaking after about
  100 hits no longer turn it back into the Kokiri Sword. Four 2Ship2Harkinian gates that the randomizer forces on
  were left out of the single executable's link; their randomizer halves are in now.
- **The Oceanside Spider House reward can be collected on any day, and passing Mikau's grave first no longer moves
  its owner away from the entrance** (#1224, issue #1221).
- **Leaving the Deku King's chamber after the monkey check no longer teaches the vanilla Sonata of Awakening**
  (#1225, issue #1203), so Woodfall Temple rises only once you have the Sonata the seed placed. The monkey still
  resets your instrument as you leave. The shared-item redeem lines (`[SharedItem] redeemed`, `[MM] shared-item
  redeem`, `[MM] foreign give (deferred to gameplay)`) now reach the log file.
- **Minigame rewards no longer give a second item for one check** (#1227, issues #1216, #1219, #1220). With the
  quiver maxed, a new Town gallery record or a Swamp "Perfect!" no longer adds a Purple or Red Rupee to the
  high-score check, nor does the first beaver race from the second cycle on. The Doggy Racetrack no longer adds an
  unplaced Red Rupee to its first win, and a later win in the same cycle gives the vanilla Red Rupee instead of the
  check again, as in OoTMM. A second Deku Playground win gives the vanilla Purple Rupee. A lab fish fed again after
  re-entering the Marine Research Lab gives nothing (its vanilla reward would be a heart piece), and targeting Flat's
  tomb again after re-entering the room no longer gives the Song of Storms check a second time.
- **The Hags' potion shop no longer waits forever on its free blue potion** when its first shelf hosts an Ocarina of
  Time item already delivered (#1250, issue #1228): on a later cycle that shelf shows its own line and "can't buy
  right now", never the free-potion offer, and the shop keeps working.

### Trackers

- **The Combo Tracker names a shop item once you have seen it, and adds its price once you have checked it**, as
  SoH's Check Tracker does: "(item - price)"; under Mysterious Shuffle a seen shuffled slot stays unnamed (#1180,
  issue #1166).
- **With Show Logic on** (Check Tracker Settings), hovering a check in either game's pane of the Combo Tracker shows
  its logic as a tooltip (#1180, issue #1161).
- Two Ship of Harkinian Check Tracker fixes came with it: an identified check that sells nothing (the Skulltula
  House rewards) no longer prints "- 0", and with Shuffle Merchants on All But Beans the bean salesman is no longer
  listed (#1180; SoH `2ba368e7e`, `6bf5ec514`).
- **The Combo Tracker scrolls to the area you are in** each time you enter a new one, in the game you are playing,
  and each game's list has its own Only Show Current Area toggle. Two new settings set them: Auto Scroll To Current
  Area (on by default) and Only Show Current Area (off by default) (#1188, issue #1131); since #1192 they are on
  Randomizer > Check Tracker.
- **The Check Tracker and Item Tracker replace Ship of Harkinian's** (#1192, issue #1132). The Combo Tracker is now
  named the Check Tracker and the Combo Item Tracker the Item Tracker, and SoH's own Toggle Check Tracker and Toggle
  Item Tracker buttons, on Randomizer > Check Tracker and Randomizer > Item Tracker, open them; SoH's single-game
  windows no longer draw. Randomizer > Check Tracker also carries Auto Scroll To Current Area, Only Show Current Area
  and the Cross-Game Spoiler's toggle. Combo > Windows is gone, and a menu last left on it opens on Randomizer > Check
  Tracker. (Combo > Tracker Settings kept the Item Tracker overlay's rows until #1202, below.) Searching the menu for
  one of SoH's six Check Tracker settings (Background Color, Window Type, Vanilla/MQ Dungeon Spoilers, Hide Unshuffled
  Shop Item Checks, Always Show Gold Skulltulas, Show Logic) still lands on SoH's Randomizer > Check Tracker page,
  which is now the unified tracker's page.
- **The Check Tracker draws its rows as SoH's does** (#1192): no status square before a check's name (the name's
  colour shows the status), the line under a pane's header only while a header control shows, and a search box that
  matches item names but no longer prices.
- **The Item Tracker follows SoH's Item Tracker Settings** (#1202, issue #1141). Its settings live on Randomizer >
  Item Tracker as one set: SoH's Item Tracker Settings (Window Type, Enable Dragging, Only Enable While Paused, the
  Combo Button Hold display mode, Background Color, Icon size and each section's display) govern it, and below them
  "Item Tracker Sections" (Ocarina of Time, Majora's Mask, Shared) and "Majora's Mask Groups" hide a column or one of
  Majora's Mask's groups. Combo > Tracker Settings is gone; a window type and icon size saved there carry over once,
  and a menu last left on it opens on Randomizer > Item Tracker. Owl faces fit their cells.
- **The Item Tracker honours SoH's count settings** in both games' sections (#1249, issue #1143): Ammo/Capacity
  Tracking, Align count to left side, Key Count Tracking, Triforce Piece Count, Hookshot Identifier, Icon margins and
  Text size. Both sections now default to SoH's "Current Capacity", so a held bow reads its quiver ("40", where it
  read "35/40"), and the Bombs, Deku Sticks and Deku Nuts show their bag's size; "Current Ammo" in Item Tracker
  Settings brings the counts back. Bombchus always show their count.
- **The Item Tracker shows more of Ocarina of Time** (#1263, issues #1142, #1158): its dungeon items (small keys,
  boss keys, maps and compasses) in SoH's compact layout, and, when the seed shuffles them, its boss and bean souls,
  jabber nuts, ocarina buttons, overworld keys, the fishing pole and Greg, each shown by SoH's own Item Tracker
  section setting (hidden under SoH's defaults; set a section to Main Window to see it). A small key's cell reads
  collected/max, or in-hand/collected/max under Key Count Tracking, with the Thieves' Hideout's count under Fast
  carpenters and a Master Quest dungeon's own count.
- **The Item Tracker's Shared column shows the heart pieces toward your next heart** (#1263, issue #1159): four pieces
  from either game make one shared heart. Issue #1159's report of five pieces to a heart stays open until a playtest
  confirms the display; no path in the code needs a fifth.

### Fixes

- Majora's Mask's Shooting Gallery time saver reads "Both Gallery Rewards", so it fits its column at the smallest
  window size (832x600) (#1262).
- With Debug Mode on, a Majora's Mask scene change to different music stops the old main music player first, as in
  2Ship2Harkinian, and the area music comes back after a mini-boss fight with Faster Scene Transitions on (#1247).
- Verdict, no code change: Woodfall Temple rises at the first attempt in the operator's 2026-10-27 play of the
  `347ba755` build (issue #1070, Read this first); the position box and the `v0.2.0-prealpha` D-pad ocarina (issue
  #1062, #1099) were the two causes.

- A file in `presets/` that is not a preset (a stray `index.html` from a recursive download, `Thumbs.db`,
  `.DS_Store`, a `.json.tmp` from an interrupted save) no longer closes the game about 110 ms after launch: it is
  skipped with one log line, and a `.json` that fails to parse is logged and skipped (#1211, issue #1210; SoH
  `5875ed880`, `7cdf69b20`). A preset renamed with an upper-case extension (`Foo.JSON`) is skipped too: rename it to
  `.json`.
- Toggling Alt Assets while in Termina no longer writes past Majora's Mask actors' animation state (#1177, issue
  #1176); this may have been the cause of issue #1063's delayed crash with an Ocarina of Time texture overhaul pack.
- Custom skeleton mods made with Fast64 draw again (#1197, issue #1190; Read this first).
- A capital P has its pixel width in the text auto-wrap of Ship of Harkinian's own messages (hints, shop and item
  texts) again, so a line with names such as "Pocket Egg" or "Prelude of Light" no longer runs past the text box's
  edge; the January namespacing had renamed the width table's "P" key (#1198, issue #1190).
- A re-added `.otr` mod no longer leaks its file handle (#1199, issue #1190; libultraship fork): every mod archive is
  mounted again after the curated archives, at boot and on every game switch, and each re-add of an `.otr` kept the
  replaced copy's file open. A release build's crash trace now prints each frame's module offset, which resolves
  against `redship.map`, where it printed meaningless symbol names.
- The spoiler's cross-game crossing rows (`combo.crossingStore`) give each item two names: `itemName`, the game's own
  name, and `displayName`, the name the tracker shows; a Majora's Mask single Bombchu reads "Bombchu" and
  "1 Bombchu" (#1201, issue #1200). A spoiler without `displayName` loads as before.
- A texture pack's replacement debug-print font (`textures/font/sGfxPrintFontData`) is picked up in Ocarina of Time
  again (#1206, issue #1195): the January namespacing had prefixed that resource path too. Nothing changes without
  such a pack. It was the last lookup key the namespacing damaged (Mods under Known limitations).
- The log no longer fills with "File[255] - does not exist" lines (about 113,000 in one session, one per frame with
  Autosave on), and a foreign-item give that waits, for a scrub's text box for example, logs one attempt line and
  then one line with its retry count instead of one line per frame (#1209, issue #1204). Items are given as before.

### For contributors

- `docs/upstream-issue-xref-2026-10-26.md`: the open issues cross-referenced against upstream Ship of Harkinian,
  2Ship2Harkinian and libultraship fixes (#1174), with three corrections from the 2026-10-26 triage (#1183).
- `docs/upstream-backport-audit-2026-10.md`: the bundled backport audit of the three upstreams since our import
  bases (#1179).
- `tools/namespace_symbols.py` rewrites code only, never string literals, char literals or comments, and has a
  read-only `--audit-literals` mode that lists the literals naming a game-prefixed symbol (#1206). A pytest invariant
  fails on any key-shaped literal (no whitespace) that names one.
- `--test debug-seed-forced-placements` makes a paired seed with items pinned to checks (`RSBS_FORCE_PLACEMENTS`),
  for reproducing reports (#1234). Its first use is the Mido's House debug seed in
  `docs/playtest-fixtures/midos-house-sonata-deku/`: the Sonata of Awakening, the Deku Mask and an Empty Bottle in
  Mido's House chests with Closed Forest off, a quick way to the Woodfall platform for issue #1070 (#1234, #1265),
  made again for generator 2 (#1268).
- `MMOcarinaDpadNotes` drives the D-pad through Majora's Mask's real ocarina note path, guarding the D-pad ocarina
  fix of #1099 (#1232).
- `SaveSharedItemOverflowResetRestore` proves the moon-crash reset restores the outbox's overflow with its fixed
  slots (#1267).
- Majora's Mask rows on Ship of Harkinian's pages go through one seam (`AddHostedMmWidget` / `AddHostedMmBlock`) that
  the UI snapshot captures, hovers and lints, with generic menu, classification and registrar locks (#1244); the
  hosted rows' label fit at 832x600 is measured against the widest SoH row on the same page (#1248).

### Known limitations added since v0.3.1-prealpha

- **Hints:** a file created before #1181 keeps its "No Hint" stones (above). The follow-ups of issue #1187 are in
  (#1207, above); the map and compass boxes were checked through their text builder and item table, not on screen.
- **Logic (#1178):** logic names the right cell for the Double Cell and Steep Slope carpenters, and since #1205 the
  game does too (Read this first for a file in progress). The game stays more permissive than logic in two
  places (the carpenter cutscene skip without the nut, Talon's game without the bracelet), so no seed becomes
  unbeatable. Link's House Cow shows available once everything needed to win Malon's race is held, as SoH's own
  tracker shows it: its logic assumes the race can be won (issue #1170, by design).
- **Bombchus (#1184):** Termina holds none without a bomb bag (by design, above). A Majora's Mask chu pack found in
  Termina with no Majora's Mask bag still becomes junk, and 2Ship2Harkinian's own Majora's Mask bomb-bag give can
  add chus to the shared count; both are follow-ups (issue #1061's root-cause comment).
- **Combo Tracker (#1180, #1188):** Majora's Mask's pane names only obtained checks (2Ship2Harkinian's tracker has no
  seen state or prices to mirror). A game's pane shows no logic tooltip until that game has booted once in the
  session. The current area the tracker keeps for the game you are not playing outlives the file: load another file
  in Hyrule and Majora's Mask's pane, with Only Show Current Area on, filters to the old file's last scene until you
  play Termina again (issue #1189).
- **Check Tracker and Item Tracker (#1192):** window positions saved for the old Combo Tracker and Combo Item Tracker
  are not carried (the windows take SoH's own windows' saved positions, if any), nor whether they were open: a
  tracker opened through Combo > Windows starts closed, and one opened through SoH's own toggle opens as the unified
  window. An SoH preset's Check Tracker position is applied to SoH's retired window, not the unified one. Some of
  SoH's Check Tracker settings govern nothing yet (Vanilla/MQ Dungeon Spoilers, for example). The menu search for one
  of SoH's tracker settings still lands on SoH's own page. SoH's Item Tracker Settings govern the Item Tracker since
  #1202 and its counts since #1249; SoH's notes, separate section windows, Circle and Horizontal display and Total
  Checks are not honoured.
- **Item Tracker (#1263):** with both on, Greg and the Fishing Pole each start a line of their own in the Ocarina of
  Time column, where SoH's main window puts them on one line, and a section set to SoH's Misc window shows in the
  overlay's one window. Majora's Mask's Dungeon and Boss Souls groups follow its own Majora's Mask Groups rows, not
  SoH's section settings. Nobody has seen the new Ocarina of Time groups on screen.
- **Keep Items on Cycle Reset (#1194):** logic does not read it, as OoTMM's does not, and the spoiler does not name
  it. OoTMM's separate Keep Bottles on Cycle Reset is not built.
- **Mods (#1197, #1198, #1206):** the January namespacing renamed string literals as well as symbols. The class is
  closed: the tool is fixed, its sweep found one more lookup key (the debug-print font path, above), and every
  damaged key is restored and locked by the Python invariant; the prefixed literals left are console, crash-screen
  and debug messages. Issue #1063's crash with a texture pack that
  "worked for a while" is still open: the skeleton crash was a different defect. Same-named archives in different mod
  folders never both mount (issue #1196, inherited from Ship of Harkinian).
- **Majora's Mask randomizer:** the monkey's vanilla Sonata (issue #1203) and the Hags' free potion (issue #1228)
  are fixed (#1225, #1250, above). Under Shuffle Time the time-left text still counts every owned half-day from the
  start of the cycle (cosmetic, no issue).
- **Cross-game outbox (#1250, #1264):** the lost pickup of issue #1222 is fixed (above). An Ocarina of Time pickup
  held for a full outbox at a quit or a file load, before a crossing, keeps its check collected and is not given;
  with 2048 slots this needs 2048 un-redeemed pickups. In Hyrule a shop purchase held that way is charged at the
  purchase and given after the next crossing. Nobody has carried more than 64 pickups across in play, nor opened a
  version-4 file on this build by hand (playtest guide, W14).
- **Ocarina of Time randomizer:** the Deku Theater's capacity upgrade under Shuffle Jabber Nuts (issue #1217) is fixed
  (#1226, above).
- **Majora's Mask settings (#1242 to #1271):** the rows landed (above); issue #1272 tracks what their reviews left
  over: in Termina the last full heart keeps its default red until the Majora's Mask-only Beating Hearts row is set
  (SoH's Hearts colour does not cover it, as it does in Hyrule); the magic-arrow hit flash stays vanilla in Termina;
  the import's once-per-install stamp and its uncarried colours (above); Faster Song Playback sits in the Majora's
  Mask Ocarina block rather than beside SoH's Fast Ocarina Playback; and 2Ship2Harkinian's About panel. A rainbow
  colour in the Cosmetics Editor holds still in Majora's Mask, and Randomize All, Reset All and Lock All skip the
  Majora's Mask rows (#1259). A recoloured Majora's Mask sword or form trail draws its inner edge opaque, where
  Ocarina of Time's keeps its fade (#1271). Finishing, skipping or removing the last Majora's Mask time split marks
  the file complete, as in 2Ship2Harkinian: Majora's Mask's playtime and its In-Game Timer then stop for that file
  (#1258). Ammo Buyback sells the shared ammo, so a sale in Termina lowers Hyrule's count too (one pool, #1256). Time
  Moves When You Move may save a stopped clock if you save while standing still (suspected, inherited from
  2Ship2Harkinian; playtest guide, W6). Nobody has played any of the rows; the playtest guide's section W lists one
  step per group.
- **Networking:** Ship of Harkinian's Network > Anchor page is present in release builds but unsupported on a paired
  file: it knows nothing of the pair, and a session is unsound until issue #574 (multiworld over the combo; issue
  #1272 asks for the page to be gated meanwhile).
- **Save editing:** there is no in-app way to edit a Termina save (issue #1231); Ship of Harkinian's Save Editor
  draws nothing while Termina runs and must never be used on Majora's Mask.
- **Keys and reticles (#1212, #1213):** a customised Non-Hookshotable Reticle colour applies to Hyrule's Bow reticle
  but not to Termina's, which stays red (a follow-up). Nobody has seen the Termina reticle, the mask and fairy chests
  or the key models on screen.
- **Woodfall Temple (issue #1070, resolved by the 2026-10-27 retest):** with Dungeon Access at its default (Transformation &
  Song), Majora's Mask's own trigger raises the temple only when Deku Link plays the Sonata standing on the Deku
  Scrub symbol on the floor between the pink flower and the owl statue; played on the flower, or where the Song of
  Soaring sets you down, the song gives its full announcement and nothing happens. A short chime as Deku Link takes
  out the pipes confirms the spot. A Sonata that crossed from Hyrule works the same as one learned in Termina
  (playtest guide, section U). The 2026-10-21 report, where no song with C-up was recognized, came from the D-pad
  ocarina on `v0.2.0-prealpha`, which played no note in Termina until `v0.3.0-prealpha` (issue #1062, #1099). The
  operator's retest on the `347ba755` build raised the temple at the first attempt (Read this first; playtest guide,
  U1).
- **Reset in Majora's Mask (issue #1274):** the menu header's Reset button and Ctrl+R do nothing while Majora's Mask
  runs: both send the console command `reset`, which is Ship of Harkinian's and refused outside Ocarina of Time
  (issue #798), and Majora's Mask's own reset is not linked. Cross back to Hyrule and reset there, or quit.

### Run record

The pull requests were merged once their hosted CI was green, and the pyramid driver runs the ROM tiers on `main`
itself. On `main`, `integration` passed 21 of 21 at `7c1aecf9` (cycle 25; `integration-soak` 1 of 1), 21 of 21 at
`095c8b83` (cycle 27, with #1177 to #1183; `integration-soak` 1 of 1) and 21 of 21 at `51bcfa4c` (cycle 28, with
#1178, #1184, #1185, #1186, #1188 and #1193; `integration-soak` 1 of 1). Cycle 29, at `0be75d87` (with #1192, #1197,
#1199 and #1201), was the first to run the unit tiers on `main` as well: `redship` 244 of 244, `rando` 77 of 77,
`integration` 21 of 21, `integration-soak` 1 of 1. The gate on `main` runs the unit tiers since issue #1200: `ComboCrossingViewsWorld` was
red in `main`'s hosted CI from `d94ab061` (#1184's chu-pack names on #1178's placements) until #1201, and a gate of
the ROM tiers alone did not see it. Cycle 30, at `38a5138c` (with #1194, #1198, #1206, #1207 and #1209), and cycle
31, at `722da4f8` (with #1211, #1212, #1213 and #1223), passed every tier: `redship` 248 of 248 and 252 of 252, `rando`
78 of 78 and 79 of 79, `integration` 21 of 21 and `integration-soak` 1 of 1 both times. Cycles 32 to 37
passed every tier too, at `3772e70d` (with #1205, #1224, #1225, #1227 and #1230), `c9fd36de`, `7ec19332`, `9ceea4bc`,
`11b2212b` and `791f26d3`: every `redship` row (260, 262, 263, 265, 267 and 271), every `rando` row (79, 80, 80, 80, 80
and 81), `integration` 21 of 21 and `integration-soak` 1 of 1 each time. Cycle 38, at `347ba755` (with #1268, #1259,
#1260, #1267, #1270, #1269 and #1271), passed every tier as well: `redship` 273 of 273, `rando` 81 of 81, `integration`
21 of 21, `integration-soak` 1 of 1. The record is under "Gates, 2026-10-26/27" in [`known-issues.md`](known-issues.md).
The release commit changes only the version string, the release workflow's title and docs, so cycle 38 is the code
record for `v0.4.0-alpha`. Beyond the operator's Woodfall run of 2026-10-27, nobody has played it.

---

# Release notes: v0.3.1-prealpha ("Ripley Bravo")

**Status:** released. The release is cut as the tag `v0.3.1-prealpha` on the commit that merges this text (the version
bump and these notes), whose code is `main` at `c1023282`. The next release's draft starts above this section when
something merges after the tag.
**Version:** `v0.3.1-prealpha`, codename "Ripley Bravo" (`src/common/rsbs_version.h`). Under [`VERSIONING.md`](VERSIONING.md)
that is a `z` bump: the film character stays and the code word moves from Alfa to Bravo. The archive version
(`project(Ship VERSION 9.1.1)`) is unchanged, but a paired file from `v0.3.0-prealpha` does not carry over (Read this
first). A build's window title reads `RedShipBlueShip v0.3.1-prealpha+<commit> (Ripley Bravo)`, and `redship --version`
prints the same first line.
**Last release:** `v0.3.0-prealpha` ("Ripley Alfa"), tagged 2026-10-22 at `f2f3d64f` (code tip `30b841c1`). Its notes
follow this section.
**Merged up to:** `main` at `c1023282` (2026-10-23), 21 commits after the tag: pull requests #1111 to #1155 (#1115 is
the previous release itself and #1148 and #1155 are docs for these notes; the numbers between them that are not listed
are issues or the revert #1150, closed unmerged).
**Covers:** everything merged after `f2f3d64f`. Numbers in parentheses are pull requests; issues are written "issue #N".
Nobody has played any of it: every change below is locked by test rows.

---

## Since v0.3.0-prealpha

### Read this first

- **Start a new paired file: files from `v0.3.0-prealpha` do not carry over.** Shuffle Tree Drops (#1125) added 53
  checks to Majora's Mask's check table, which sits in the middle of Majora's Mask's half of the save, so every field
  after it moved, the world's seed among them. A paired randomizer file saved by any build before `fabe7d33`
  (`v0.3.0-prealpha` included, and the `main` builds after the tag with #1111 to #1138) no longer reads as its own
  Majora's Mask world, and the file select refuses it ("Refused: This file has no Majora's Mask world"). The operator
  accepted this break before release (2026-10-23); there is no migration. Keep the build that wrote an old file if
  you want to finish it. See "The `v0.3.0-prealpha` save break" under "Save
  loss and corruption" in [`known-issues.md`](known-issues.md).
- **Files saved by this version do not open in `v0.3.0-prealpha`.** From `efe573ec` the save format is version 4 (the
  combo record grew from 1024 to 2048 bytes to keep the Combo Tracker's reachability for the game you are not playing,
  #1147), and `v0.3.0-prealpha` refuses a version 4 file as made by another build. A `v0.3.0-prealpha` file that
  this version opens at all (the save break above refuses paired ones) loads, and shows no reachability for the other
  game until you next cross.
- **Generate now makes the whole paired world** and writes it to a seed package in `Randomizer/` (next section). The
  progress overlay shows when you press Generate; creating the file is instant.
- **Seeds.** With every new option at its default (Shuffle Tree Drops off), no world moved after the tag: the same seed
  and settings make the same world with the same fingerprint (`comboSettingsHash`, `mmFinalSeed` and every placement
  field of the golden digests are unchanged). Eight golden digests re-pinned one field, `mmPlacementHash`, because that
  hash counts every Majora's Mask check, the 53 tree checks included, whether or not they are shuffled (#1125). With
  Shuffle Tree Drops on, or a shared song rule on while Shuffle Songs is not Anywhere (#1111), the world differs.

### Seed packages (issue #1044)

- **Generate builds the whole paired world** (both games' placements, the crossings and the spoiler) and writes it to
  `Randomizer/<icons>-<fingerprint>.rsbs-seed.zip`. The "Creating Your Paired World" overlay now shows at Generate. A
  generation that runs out of budget fails Generate with "Not generated: try a new seed or other options."
- **File creation uses the package and generates nothing**, so it is instant, and settings changed after Generate no
  longer change the world.
- **Randomizer > General > Seed Package:** a list of the packages in `Randomizer/`, "Load seed package" (stages one
  for the next file) and "Export seed package" (writes the staged one under a name you type, to share). A line names
  what is staged. A package from another generator version is refused ("Refused: Seed package from another
  generator") and nothing is staged (#1116).

### Majora's Mask randomizer

- **Shuffle Tree Drops** (Randomizer > MM Randomizer > Shuffle Items, after Shuffle Grass Drops; off by default),
  ported from 2Ship2Harkinian's Tree Shuffle: bonking into each of 53 trees that shake is a check, and trees that do
  not shake have no drops. The Gorman Track trees are not included. A tree check only ever holds a Majora's Mask item
  (#1125, issue #1121).

### Cross-Game Rules and shared items

- **A capacity upgrade found in the other game raises your tier at the pickup.** Majora's Mask's Progressive Bomb Bag
  on an Ocarina of Time check, or Ocarina of Time's Progressive Wallet in Termina, now raises the finder's tier at
  once, as a bombchu pack already did; the other game reads it from the shared pool at its next arrival. This covers
  the bomb bag, quiver, wallet, magic, Double Defense, Pieces of Heart and Heart Containers, the hookshot, and bottles
  under Shared Bottles. It used to arrive only after a round trip through the other game (#1122, issue #1120).
- **Shared Epona's Song, Shared Song of Storms and Shared Song of Time place one copy** whatever Ocarina of Time's
  Shuffle Songs says; the spot Ocarina of Time's own copy would have taken holds another item. With Shuffle Songs Off,
  the song's vanilla check (Malon, the Windmill, the Ocarina of Time) holds whatever the fill puts there (#1111, issue
  #1085).
- Groundwork for wearing the other game's masks (issue #977): no change in play until the mask items land (#1112).

### Majora's Mask now honours more of the shared settings

- **Skip Boss Introductions** (Enhancements > Skips & Speed-ups) now works in Majora's Mask: boss and miniboss intro
  cutscenes and the boss blue-warp cutscenes are skipped (#1124, issue #1123).
- **Damage Multiplier:** a new "MM Damage Multiplier" row on Enhancements > Difficulty, under Ocarina of Time's, with
  Majora's Mask's own values (Vanilla 1x to Foolish 16x, or 1 Hit KO). The two rows stay separate because the two
  games' value lists differ (#1119, issue #1037).

### Cross-game items

- Ocarina of Time's shop shelves and get-item cutscene show Majora's Mask's stray fairies (in their area's colour) and
  the bottled fairy instead of the "?" stand-in. The fairy is a still figure (#1113, issue #964).

### Trackers

- **The Combo Tracker follows Check Tracker Settings:** its Hide options, Filter Empty Areas and header toggles (Show
  Hidden Items, Expand/Collapse Buttons, Search Input, Check Totals). Each game pane has its own Show Hidden Items. The
  list is always drawn (there is no "Checks" node to open), and "Checks: n / m" counts skipped checks as checked, as
  both native trackers do. Its Crossings section is gone (the Cross-Game Spoiler still lists crossings), so Toggle
  Combo Tracker is no longer disabled in race mode (#1137, issue #1128).
- **The Combo Tracker's Ocarina of Time pane lists what Ocarina of Time's Check Tracker lists:** excluded and
  unshuffled checks are out, and Always Show Gold Skulltulas and Hide Unshuffled Shop Item Checks apply. While you
  play Majora's Mask it keeps the list from your last time in Hyrule (#1138, issue #1126).
- The Combo Item Tracker draws Majora's Mask's ocarina-button icons in Hyrule before Majora's Mask has started, where
  it drew the item's name as clipped text before (#1144).
- **The Combo Tracker shows which checks you can reach** in both games when Check Tracker Settings > Enable Available
  Checks is on: SoH's lock or open lock before each check, "N Available / Checks: x / y" on the totals
  line, "(available / checked / total)" on each area, and an Only Show Available Checks box in each game's pane (each
  pane its own). The game you are not playing shows what was reachable when you left it, kept in the save; it does
  not yet change as you collect things in the other game (issue #1146). Majora's Mask's pane refreshes every 20
  frames, as its own Check Tracker does (#1147, issue #1129; option 1 of issue #993).
- **The Combo Item Tracker's Majora's Mask section shows Majora's Mask's tracker rows** after Quest: a Heart Pieces
  count, Tokens (Swamp and Ocean Gold Skulltula Tokens against the file's minimum, 30 on a vanilla file), Stray
  Fairies (Clock Town, and each temple's count against the file's minimum, 15 on a vanilla file) and Dungeon (one
  column per temple: boss key, small keys found against the temple's total, lit while one is held, map and compass).
  When the file's options shuffle them, Boss Souls (no Majora under Triforce Hunt), Enemy Souls (one n/47 count),
  Owl Statues, Time (the six half-days) and Misc (Ability to Swim) follow the Ocarina Buttons. They draw as icons in
  Hyrule before Majora's Mask has started, from the curated icons of #1144 (#1149, issue #1140). At 1280x800 the
  overlay now draws at about 72% of SoH's size to fit Majora's Mask's longer section.
- **The Combo Tracker follows SoH's Check Tracker window settings** (Combo > Tracker Settings): Window Type (Floating
  overlay or Window), Enable Dragging, Only Enable While Paused, Display Mode (Always or Combo Button Hold), Background
  Color and Font Size. As Floating it has no title bar or close button, as SoH's overlays; as Window it keeps both
  (#1154, issue #1130).

### Fixes

- Majora's Mask's pause-menu and game-over saves on file 2 or 3 address that file's own save pages instead of file
  1's backup or file 2's save (inherited code, issue #599). In this executable Majora's Mask's saves go to the
  `.redsave`, so nothing changes in play (#1117).

### For contributors

- Test processes ignore game controllers: every `--test` and `--integration-test` process keeps SDL's joystick
  background events off and opens no controller, and each `[FOCUS]` line ends `controllerBackground=0
  openControllers=0` (any other value fails an integration run). A pad in use while the tiers run no longer moves
  Link in the unfocused test windows (#1153, issue #1152; row `TestControllersIgnored`).
- The integration rows accept the single-bag line that Generate's completion prints, and the integration stderr tee
  keeps it; five paired-creation rows had been red since #1116 (#1136, issue #1135).
- Save-writing test rows each use their own directory, so rows that run at the same time no longer share save files
  (#1118, refs issues #824, #925).
- The paired determinism digest no longer carries `mmReachableCount` / `mmReachableHash`, which generation does not
  use (#1114, issue #996).

### Known limitations added since v0.3.0-prealpha

- **The save break above** (#1125): a paired file from any build before `fabe7d33` (`v0.3.0-prealpha` included) is
  refused. Start a new file.
- **Seed packages from `main` builds before `efe573ec` are refused** (#1147). No released build wrote a seed package
  (they are new in this release, #1116), so a player coming from `v0.3.0-prealpha` has none. A package exported by a
  `main` build from `bc93e65e` to `e3de3ff1` is refused with "Refused: Seed package damaged or incomplete". From
  `fabe7d33`, `4fc4fd41` or `e3de3ff1` the log reads "the combo record is 1004 bytes; this build's is 1712", and issue
  #1151 would accept those packages; from `bc93e65e` to `f29a1a82` (before #1125) it reads "MM's half is N bytes; this
  build's is M", which #1151 does not change. Generate the seed again. See "Seed packages from `main` builds before
  `efe573ec` are refused" under "Randomizer generation" in [`known-issues.md`](known-issues.md).
- Ocarina of Time's Progressive Deku Stick and Nut upgrades found in Termina still cross and arrive at Ocarina of
  Time's next arrival, so Shuffle Deku Stick/Nut Bag keeps gating sticks and nuts. The ocarina still crosses as an
  ordinary item (#1122).
- With Shared Kokiri Sword on, Ocarina of Time's Kokiri Sword found in Termina still crosses and arrives at Ocarina
  of Time's next arrival, instead of stepping the shared sword at the pickup (issue #1145).
- With Shared Epona's Song, Shared Song of Storms or Shared Song of Time on and Shuffle Songs Off, the song's vanilla
  check holds a shuffled item, but Ocarina of Time's Check Tracker hides song checks under Off, so it is not listed
  there (#1111). The shared warp songs do not do this: they stay at their usual check (issue #1561 tracks the same for
  these three).
- Skip Song Cutscenes, Quick Boss Deaths and Exclude Glitch-Aiding Cutscenes are Ocarina of Time only. Majora's
  Mask's song-teacher cutscenes follow Skip Story Cutscenes, and its boss blue-warp cutscenes follow Skip Boss
  Introductions. Skip First Cycle has no row: the crossing already starts Majora's Mask past its first cycle. Tatl's
  long flashback at the tree in southern Termina Field, on the road to the swamp, follows Skip Misc Interactions, as
  in 2Ship2Harkinian (#1124).
- In a randomizer file whose config never touched the cutscene-skip checkboxes, Ocarina of Time skips story, entrance
  and boss-intro cutscenes by default but Majora's Mask plays them; tick the boxes once to apply them to both
  (#1124).
- The Combo Tracker's Saved Hide never hides a Majora's Mask check: every obtained Majora's Mask check counts as
  Collected, never Saved, so Collected Hide hides them even when saved (#1137).
- A saved Always Show Gold Skulltulas or Hide Unshuffled Shop Item Checks reaches the Combo Tracker's Ocarina of Time
  pane only once Ocarina of Time's Check Tracker window has been shown since launch (#1138).
- The Combo Tracker's Majora's Mask pane groups enemy drops and unconnected grottos differently from Majora's Mask's
  own Check Tracker (issue #1127, deferred).
- **Reachability in the Combo Tracker** (#1147): the pane of the game you are not playing keeps what was reachable
  when you left it and does not follow what you collect in the other game (issue #1146). Its "Available" counts can
  read higher than SoH's Check Tracker with Hide options on, because they count every listed check where SoH leaves
  out the checks its Hide options hide (issue #1146).
- **Combo Item Tracker, Majora's Mask rows** (#1149): with Owl Statue shuffle on, the owl cells draw wider than their
  cell and overlap their neighbours (the overlay does not yet clamp Majora's Mask's 46x24 owl face; lane IT-3, issue
  #1141). Majora's Mask's small keys show the keys found against the temple's total; SoH's Key Counts display mode
  is not honoured for them yet (issue #1143). The Heart Pieces row reads Majora's Mask's last snapshot of the shared
  pieces, so a piece found in Hyrule shows in the Shared section at once and in Majora's Mask's row only after the
  next crossing.
- Under Ocarina of Time both SoH's Check Tracker and the Combo Tracker draw under the same window settings, until
  SoH's window retires (lane L5 of the tracker scoping) (#1154).
- A stray fairy on an Ocarina of Time shelf or in its get-item cutscene is a still figure (no wing flap or colour
  pulse). The other items 2Ship2Harkinian draws with its own code (owl statues, souls, clocks, frogs, the swim ability,
  Triforce pieces, traps and ocarina buttons) still show "?" there (#1113).

### Open decisions (operator), added since v0.3.0-prealpha

- #1124: whether Majora's Mask's song-teacher cutscenes should follow Skip Song Cutscenes instead of Skip Story
  Cutscenes, and whether its boss blue-warp cutscenes should follow Skip Story Cutscenes (as Ocarina of Time's do)
  instead of Skip Boss Introductions. Both keep 2Ship2Harkinian's grouping for now.
- Issue #1123: whether Tatl's flashback on the road to the swamp should also be skipped under Skip Story Cutscenes.
  It follows Skip Misc Interactions only, as in 2Ship2Harkinian.
- Issue #993: its option 1, reachability in the Combo Tracker, is built (#1147); the issue stays open until the
  operator picks that option. Majora's Mask's own Check Tracker still has no menu row.
- #1149: whether Majora's Mask's Heart Pieces row stays (it shows a shared quantity a second time, from Majora's
  Mask's snapshot) or is dropped or read from the shared pool.

### Run record

The pull requests were merged once their hosted CI was green, and the pyramid driver runs the ROM tiers on
`main` itself (the replan of 2026-10-22). On `main`, `integration` passed 16 of 21 at `bc93e65e` (cycle 20: five
paired-creation rows waited for the log line #1116 renamed, issue #1135), 21 of 21 at `f416ecee` (cycle 21, with
#1136's fix; `integration-soak` 1 of 1), 16 of 21 at `fabe7d33` (cycle 22; `integration-soak` 0 of 1), 21 of 21 at
`e3de3ff1` (cycle 23; `integration-soak` 1 of 1) and 21 of 21 at `af4d941f` (cycle 24, with #1147, #1149 and #1153;
`integration-soak` 1 of 1). The cycle 22 red was not in the code: the operator's game controller was driving the
test windows. libultraship lets SDL deliver joystick events to a window without focus, so a moved stick walked Link
(the camera assertion failed) and pressed buttons took doors or loaded a file (warps and boots arrived at the wrong
entrance), with the failure point moving between runs. The driver's bisect assumed the last green tip was still
green, so it blamed #1137; its revert (#1150) was closed unmerged and #1137 cleared. Cycle 23 ran with the pad idle,
and since #1153 (issue #1152) a test process ignores controllers altogether. The full record is in the two
"Gates, 2026-10-23" sections of [`known-issues.md`](known-issues.md). Nobody has played any of it.

The release commit itself (`c1023282` plus the version bump and these notes) was gated on the workstation (Windows,
ROM archives mounted): `redship` 240 of 240, `rando` 74 of 74, `integration` 21 of 21. Two capture rows,
`IntGameplayRoundtripCapture` and `IntPairedFileSelectIdentity`, first failed because the build tree's
`shipofharkinian.json` had fallen back to libultraship's Windows default, DirectX 11, where no frame capture is
written; on the OpenGL backend the test setup requires, both passed.

---

# Release notes: v0.3.0-prealpha ("Ripley Alfa")

**Status:** released. The release is cut as the tag `v0.3.0-prealpha` on the commit that merges this text (the version
bump and these notes), whose code is `main` at `30b841c1`. The next release's draft starts above this section when
something merges after the tag.
**Version:** `v0.3.0-prealpha`, codename "Ripley Alfa" (`src/common/rsbs_version.h`). Under [`VERSIONING.md`](VERSIONING.md)
that is a `y` bump: major features and fixes without a new `oot.otr` (the archive version, `project(Ship VERSION
9.1.1)`, is unchanged), so it takes a new film character and the code word starts again at Alfa. A build's window
title reads `RedShipBlueShip v0.3.0-prealpha+<commit> (Ripley Alfa)`, and `redship --version` prints the same first
line.
**Last release:** `v0.2.0-prealpha` ("Trinity Alfa"), tagged 2026-10-20 at `1ace3c7b` (code tip `7671196a`). Its notes
are the release's own text and this file as it stood at the tag
([`release-notes-next.md` at `v0.2.0-prealpha`](https://github.com/penelopeduncan/redshipblueship/blob/v0.2.0-prealpha/docs/release-notes-next.md)).
They are kept below, unchanged, under "v0.2.0-prealpha, as released".
**Merged up to:** `main` at `30b841c1` (2026-10-22), 33 commits after the tag: pull requests #1073 to #1108 (#1085 is an
issue; #1103 and #1110 were the pyramid driver's landing PRs, and #1109 was a stale landing PR closed unmerged). #1081 to
#1100 landed through the two landing PRs, so each of their commits on `main` still carries its own PR number.
**Covers:** everything merged after `1ace3c7b`. Numbers in parentheses are pull requests; issues are written "issue #N".
Nobody has played any of it: every change below is locked by test rows and, for the menu, by the UI harness.
**Get it:** the [release page](https://github.com/penelopeduncan/redshipblueship/releases/tag/v0.3.0-prealpha) carries
`redshipblueship-v0.3.0-prealpha-windows.zip` and `redshipblueship-v0.3.0-prealpha-linux.AppImage` once the tag's
`generate-builds` run finishes. What to test first is section P of [`playtest-2026-09.md`](playtest-2026-09.md).

---

## Since v0.2.0-prealpha

### Read this first

- **Create a new paired file for this release.** The Majora's Mask half of a paired save gained two fields after the
  tag: Moon Crash Behavior (#1102) and the excluded-check list of Randomizer > MM Locations (#1106). Each is appended
  inside Majora's Mask's save, so it shifts the fields after it. A paired file saved by an earlier build,
  `v0.2.0-prealpha` included, loads as before while its Majora's Mask settings still match the ones it was created
  with. If they were changed at the title screen, so that the load has to restore them, the file is refused as
  unrestorable ("Refused: ..." at the file select). Pre-alpha saves are disposable; back up any file you care about.
- **Seeds.** With every new rule and option at its default, no golden world moved after the tag
  (`git diff 1ace3c7b 30b841c1 -- tests/golden/` is empty). A rule or option that is on, or a check moved to Forced
  Junk, changes the world and its fingerprint.
- **The randomizer pages moved.** Majora's Mask's randomizer pages and the Cross-Game rules are now under the
  Randomizer header (next section). A menu last left on one of the old Combo pages opens on it in its new place.

### One randomizer menu for both games (issue #1101)

The operator's ruling of 2026-10-21 (option C): one randomizer menu, as OoTMM has one generator, with every Ship of
Harkinian page left as it ships.

- **Majora's Mask's randomizer pages and the Cross-Game rules are pages of the Randomizer header**, after
  Tricks/Glitches and before Plandomizer, in this order: MM Randomizer, MM Locations, MM Tricks, Cross-Game. The
  "Cross-Game" page that used to say "Moved to Combo" is now the rules page itself. The Combo header keeps Windows,
  Majora's Mask, MM Mods, Save Files and Tracker Settings. A menu last left on one of the moved pages opens on it in
  its new place. Ship of Harkinian's own Randomizer pages, rows and wording are unchanged (#1104).
- **The same words as Ship of Harkinian and OoTMM.** Majora's Mask's randomizer options use SoH's section names
  (Logic, Win Condition, Area Access, Shuffle Items, Shuffle Shops & Merchants, Additional Items, Traps, Hints,
  Starting Items), and the Cross-Game page groups every shared-item rule under Shared Items, in OoTMM's order. Our
  randomizer pages share one status sentence ("These apply to the next world you generate. Loading a paired file
  shows its own."), and with a paired file loaded each says it was already decided and shows the fingerprint the
  file select prints beside the seed icons. MM Tricks' count of supported tricks is a gray note of its own (#1105).
- **Randomizer > MM Locations (new):** Majora's Mask's excluded checks, an Included / Forced Junk table drawn like
  SoH's Locations page, between MM Randomizer and MM Tricks. A check moved to Forced Junk holds junk in the next
  world. The list is part of the world: it is greyed once the world is created (and under Vanilla logic, which never
  reads it), and loading a paired file restores its own list, with a toast naming "Forced Junk Checks" (#1106).
- **Majora's Mask's trap types are rows:** Freeze, Blast, Shock, Jinx, Wallet, Like Like and Time Traps, under Traps
  on Randomizer > MM Randomizer, after Shuffle Traps and Trap Count. They used to be console-only. They are frozen
  with the world like every other MM option, and Reset MM Randomizer clears them; with none ticked, every trap is a
  Freeze Trap (#1107).
- The release notes, known issues and playtest guide were brought up to the merges after the tag (#1108).

### Cross-Game Rules: OoTMM's Shared Items

Each is a "[Both Games]" checkbox on Randomizer > Cross-Game under Shared Items (#1104, #1105), off by default, named
after OoTMM's option. With a rule on, one copy of the item is placed for both games, both games' logic counts it, and finding it in
either game gives it to you in the other at your next crossing. The rules freeze when the world is created, and
loading a paired file puts its own rules back. `v0.2.0-prealpha` refuses a file created with any of them on, and says
so by name.

- **Shared Shields** (OoTMM's sharedShields): Ocarina of Time's Hylian Shield and Majora's Mask's Hero's Shield are one
  item, and the two Mirror Shields are one item. In Majora's Mask the Mirror Shield replaces the Hero's Shield. Shops
  still sell each game's own shield (#1080).
- **Shared Lens of Truth** (sharedLens) (#1081).
- **Shared Epona's Song** and **Shared Song of Storms** (sharedSongEpona, sharedSongStorms) (#1083).
- **Shared Ocarina Buttons** (sharedOcarinaButtons): with both games' ocarina-button shuffles on, each button found in
  one game is yours in the other on your next arrival, and the Item Tracker shows the five buttons once, in the
  Shared group (#1084).
- **Shared Fire Arrows**, **Shared Ice Arrows** and **Shared Light Arrows** (sharedMagicArrowFire, Ice, Light)
  (#1088).
- **Shared Bottles:** the bottle count is shared up to Ocarina of Time's four, and each bottle's contents stay per
  game. Four bottle-slot items are placed across both games (Ruto's Letter is one of them while Zora's Fountain is
  closed). This differs from OoTMM's sharedBottles, which shares six bottles with their contents (#1094).
- **Shared Goron Mask**, **Shared Zora Mask**, **Shared Bunny Hood**, **Shared Keaton Mask** and **Shared Mask of
  Truth** (sharedMask*). With Shared Bunny Hood on, the Bunny Hood also gives Majora's Mask's speed boost in Hyrule,
  whatever Enhancements > Bunny Hood Effect says (#1095).
- **Shared Song of Time** (sharedSongTime): the Song of Time is one song for both games, Majora's Mask starts a paired
  world with the Ocarina alone, and its moon crash always starts a new cycle that keeps your progress (#1102,
  issue #1069).
- **New Majora's Mask option, Moon Crash Behavior** (OoTMM's moonCrash), on Randomizer > MM Randomizer under Logic:
  Last Save (the default: the crash restores the file's last save, as before) or New Cycle (a new cycle starts at the
  Dawn of the First Day and you keep your items and progress, as with the Song of Time). It is frozen with the world
  like every MM option, and Shared Song of Time forces New Cycle whatever it says. Forcing it is a divergence from
  OoTMM, which reasons about time resets in its logic instead (#1102).

### Majora's Mask now honours more of the shared settings

These rows were drawn for both games but did nothing in Majora's Mask, because MM's code for them was not linked into
the executable or did not read the shared key. Each now takes effect there too (audit issue #966).

- **Cheats:** Infinite Health, Magic and Money, Climb Everything, Hookshot Everything, Moon Jump on L and Easy Frame
  Advancing (#1079).
- **Skips & Speed-ups:** Disable Title Card, Skip Intro, Skip Entrance Cutscenes, Skip One Point Cutscenes and Skip
  Story Cutscenes (#1082).
- **Enhancements:** Fast Chests, Enemy Health Bars, Aiming Reticle for the Bow/Slingshot, Disable Black Bar
  Letterboxes, Instant Putaway, Unequip C-Items on Re-press (with D-pad Equips' page-switch prevention), Pause Buffer
  Input Window and Hyper Enemies (#1086).
- **Audio Editor:** Mute Low HP Alarm, Disable Enemy Proximity Music and Display Sequence Name in Notifications
  (#1087).
- **Free Look**, Camera Distance and Camera Transition Speed (#1089).
- **Frame interpolation** (Settings > Graphics) now smooths Majora's Mask as well as Ocarina of Time (#1091).
- **Disable Screen Flash for Finishing Blow**, Enable 3D Dropped Items/Projectiles, Skip Misc Interactions, Skip
  Playing Scarecrow's Song and Arrow Cycle (#1093).
- **Skip Magic Arrow Equip Animation**, Permanent Heart Loss, N64 Weird Frames, the ocarina D-pad, right-stick and
  dropped-input options, and Containers Match Contents. Turning Permanent Heart Loss off restores lost containers in
  Ocarina of Time only (#1099).
- **Skip Get Item Animations** (Randomizer > General) also decides Majora's Mask's get-item scenes: Off shows every
  one, Junk Items skips junk and repeated pickups, All Items skips them all. Story-cutscene gives on non-randomizer
  files keep their hold unless the setting is All Items. Majora's Mask's own Skip Item Get Cutscene key is no longer
  read; a value set by hand in `shipofharkinian.json` is ignored (#1100).

### Randomizer

- Majora's Mask's song-teacher checks (the Deku King's chamber monkey, Igos du Ikana, Romani, the Soaring engraving,
  Flat's tomb and the Goron Lullaby checks) give the item the seed placed there instead of teaching the vanilla song
  (#1078).
- Bombchu packs found in the other game add to the shared bombchu count the moment they are picked up; Majora's Mask
  no longer loses them to its bomb-bag cap (#1077).
- Business Scrubs' offer text follows Scrub Hint Text instead of Merchant Hint Text, as the setting's description and
  the Check Tracker do. Merchant Hint Text still governs the other merchants. This differs from Ship of Harkinian,
  which reads Merchant Hint Text for scrubs (#1074, issue #855).
- Under the combo Triforce Hunt, Ocarina of Time's own Triforce Hunt set to "Ganon's Boss Key" is generated as "Win",
  because the combo hunt's pieces end the game (#1090; a paired triforce-hunt world is still refused at Generate).
- A spoiler kept from an older build no longer stops a new paired file of the same seed from getting its spoiler: the
  new one is saved beside it, named with the world's fingerprint (`Randomizer/<icons>-<fingerprint>.json`) (#1076,
  issue #1055).

### Trackers

- The Combo Item Tracker shows Majora's Mask's five ocarina buttons when the file shuffles them, so a missing C-up is
  visible (#1075). With Shared Ocarina Buttons on they are shown once, in the Shared group (#1084).
- The Combo Item Tracker shows the pair's Bow, Bomb Bag, Deku Stick and Deku Nut capacity, and the shared Kokiri Sword
  when that rule is on, once in the Shared column; each game's own cell for it is faded (#1096).
- The Shared column follows the game you are playing, so a hookshot or wallet found in Hyrule shows there at once and
  the rupees match the HUD (#1097).

### Fixes

- Changing a colour in the Cosmetics Editor while Majora's Mask is running no longer patches Majora's Mask's models,
  and Ocarina of Time shows the new colour from its first frames after the next crossing (#1092, issue #1040).

### For contributors

- A release tag pushed as an annotated tag checks out in CI (#1073, issue #1059).
- Test rows drive both check trackers' reachability: Ocarina of Time's availability across an arrival, Majora's
  Mask's in-logic set after an apply, and the fill against the tracker (#1098, issue #994).

### Known limitations added since v0.2.0-prealpha

- With Shared Epona's Song, Shared Song of Storms or Shared Song of Time on and Ocarina of Time's Shuffle Songs at
  Song Locations (the default), Dungeon Rewards or Off, the world holds two copies of that song: Ocarina of Time's own
  and the shared one. Either teaches both games. Set Shuffle Songs to Anywhere for a single copy (issue #1085; a fix
  that places one copy whatever Shuffle Songs says is in review, PR #1111, and is not in this release).
- Under the plentiful item pool, Ocarina of Time still shuffles a surplus second copy of a shared Lens, arrow or mask.
- With Shared Shields on, a Mirror Shield found in Termina before any Hero's Shield also gives Ocarina of Time the
  Hylian Shield; Ocarina of Time's own Hylian Shield stays in the item pool beside the shared one; and the Item
  Tracker lists each game's shield in its own section rather than once under Shared.
- While Ocarina of Time is running, the tracker's Shared mask rows use Majora's Mask's icons.
- With Shared Bottles on, Majora's Mask's fifth and sixth bottle slots stay empty.
- Moon Crash Behavior's New Cycle (and the moon crash under Shared Song of Time) does not yet let you save on the
  Clock Tower roof, as OoTMM's does (#1102).
- Fast Chests does nothing in a Majora's Mask randomizer file: the chest contents belong to the randomizer.
- D-pad in text boxes, D-pad hold change, D-pad on the pause screen and Customize Ocarina Controls are Ocarina of
  Time only. Damage Multiplier is still Ocarina of Time only (issue #1037). Skip Enemy Cutscenes and Skip To File
  Select still do nothing in Majora's Mask.
- Majora's Mask's free look ignores the remote bombchu's camera focus.
- **Older paired files** (#1102, #1106): the Majora's Mask half of a paired save gained two fields (Moon Crash
  Behavior and the excluded-check list), and each shifts the fields after it. A paired file saved by an earlier
  build, `v0.2.0-prealpha` included, that needs its Majora's Mask settings restored at load (because they were
  changed at the title screen) is refused as unrestorable. A file whose settings were not changed loads as before.
  Create a new file for this release (see Read this first).
- The Randomizer sidebar has 16 entries (Ship of Harkinian's 12 and our MM Randomizer, MM Locations, MM Tricks and
  Cross-Game), so it scrolls in a small window; Ship of Harkinian's own 12 already scrolled at 832x600. The pull
  requests estimated this from the menu code (about 10 entries fit at 832x600, about 14 at 1280x800); nobody has
  measured it on screen (#1104, #1106).
- New reports, open: Woodfall Temple does not rise after the Sonata of Awakening (issue #1070: the playtester's save
  and the code are clean; the lead is Majora's Mask's rule that holding L while playing cancels songs in free play,
  and the playtester's controller config is awaited), and an Ocarina of Time texture overhaul pack crashed the game
  after a while (issue #1063: the pack's name is needed to reproduce it).

### Open decisions (operator), added since v0.2.0-prealpha

- #1106: the older-paired-file invalidation above ships in this release, as the trick set's did before it; whether a
  later build migrates such files is open.
- #1094: Shared Bottles shares the count, capped at Ocarina of Time's four, with per-game contents; OoTMM shares six
  bottles with their contents. Kept as a deliberate divergence, open to the operator.
- Issue #1085: a shared song places two copies under the default Shuffle Songs; the fix in review (PR #1111) makes it
  one copy.

### Run record

#1073 to #1100 were gated on the workstation (Windows, OpenGL, ROM archives mounted) by the pyramid driver: a pull
request's `[lock]` commits were built alone on `main` and their rows seen red, then the batch was built once and the
`redship`, `rando` and `ui` tiers and the parity lint run on it, then `integration` and `integration-soak`. #1081 to
#1100 were merged through the landing PRs #1103 and #1110, whose hosted CI rounds were green. #1102 and #1104 to #1108
were merged once their hosted CI was green, and the driver then ran the ROM tiers on `main`. On `main` itself,
`integration` passed 20 of 20 and `integration-soak` 1 of 1 at `db8d38e8` (cycle 17), then 21 of 21 and 1 of 1 at
`2a57d1c6` (cycle 18, with `IntMoonCrashCycle` of #1102) and at `30b841c1`, the code of this release (cycle 19), all
on 2026-10-22. Nobody has played the release; the full records are in [`known-issues.md`](known-issues.md).

---

# v0.2.0-prealpha ("Trinity Alfa"), as released

**Status:** released 2026-10-20 as the tag `v0.2.0-prealpha` at `1ace3c7b`. The text below is the draft as it was
published, kept for the links that point into it; it is not updated.
**Version:** `v0.2.0-prealpha`, codename "Trinity Alfa" (`src/common/rsbs_version.h`, PR
[#946](https://github.com/penelopeduncan/redshipblueship/pull/946)). Under [`VERSIONING.md`](VERSIONING.md) that is a
`y` bump: major features and fixes without a new `oot.otr` (the archive version, `project(Ship VERSION 9.1.1)`, is
unchanged).
**Built from:** `main` at `7e44b8a0` (2026-10-17, PR [#960](https://github.com/penelopeduncan/redshipblueship/pull/960);
which commit the tag takes, this one or a later one with the merges listed under "Since the last refresh", is the
operator's call):
`851b1ee9` (2026-10-12, PR [#940](https://github.com/penelopeduncan/redshipblueship/pull/940)) plus the code merged
after it: PR [#945](https://github.com/penelopeduncan/redshipblueship/pull/945) (the first launch also offers Majora's
Mask's ROM extraction), PR [#956](https://github.com/penelopeduncan/redshipblueship/pull/956) (the Happy Mask Shop door
opens at night), PR [#957](https://github.com/penelopeduncan/redshipblueship/pull/957) (a crossing refused for a
missing archive no longer crashes), the version bump of PR [#946](https://github.com/penelopeduncan/redshipblueship/pull/946)
(`ece56551`), PR [#958](https://github.com/penelopeduncan/redshipblueship/pull/958) (the goldens pin more; static hints
in a fixed order), PR [#959](https://github.com/penelopeduncan/redshipblueship/pull/959) (the creation budget counts
fill rounds) and PR [#960](https://github.com/penelopeduncan/redshipblueship/pull/960) (the fingerprint and build
beside the seed icons). Everything else merged after `851b1ee9` is documentation or agent tooling (PR #947). After
the operator's playtest of `7e44b8a0`, PR [#974](https://github.com/penelopeduncan/redshipblueship/pull/974) (2026-10-18)
makes a paired world shuffle the Happy Mask Shop's masks and drop the Mask Shop Hint, and moves generated worlds. The
version is unchanged: `v0.2.0-prealpha`, "Trinity Alfa".
**Since the last refresh (2026-10-18 to 2026-10-20):** 22 more pull requests merged, up to `main` at `7671196a`
(2026-10-20, PR [#1058](https://github.com/penelopeduncan/redshipblueship/pull/1058)); no tag has been cut yet, so they
are in this draft. The player-facing ones are listed under their headings below with links. Test and tooling only:
PR [#986](https://github.com/penelopeduncan/redshipblueship/pull/986) (the wave toolkit reads CTest 4.x summaries),
PR [#989](https://github.com/penelopeduncan/redshipblueship/pull/989) (the tracker reachability audit report,
`docs/tracker-reachability-audit-2026-10-18.md`), PR [#1041](https://github.com/penelopeduncan/redshipblueship/pull/1041)
(test processes play no sound), PR [#988](https://github.com/penelopeduncan/redshipblueship/pull/988) (an integration row
for Majora's Mask's side of a refused crossing, [#954](https://github.com/penelopeduncan/redshipblueship/issues/954)) and
PR [#1054](https://github.com/penelopeduncan/redshipblueship/pull/1054) (the crossing pin locked in OoT's one-way entrance
pools, [#998](https://github.com/penelopeduncan/redshipblueship/issues/998)). No generated world moved after #974: the
fingerprint at file select changed once (PR [#1004](https://github.com/penelopeduncan/redshipblueship/pull/1004)), the
placements did not.
**Covers:** everything since `v0.1.1-prealpha` (2026-07-03). That tag's commit, `eab838c1`, is not an
ancestor of `main`, so "since" is by date: 360 commits on `main` after 2026-07-03. The last 92 of them are
the pull requests of the 2026-09-30 wave ([#802](https://github.com/penelopeduncan/redshipblueship/pull/802) to
[#940](https://github.com/penelopeduncan/redshipblueship/pull/940)).

Before tagging: the tag must be `v0.2.0-prealpha`, the `RSBS_VERSION_STRING` that `src/common/rsbs_version.h` now
builds (its comment says it "must equal the git release tag"); the `create-release` job refuses any other tag. Since
PR #900 a build's window title adds its commit: `v0.2.0-prealpha+<commit> (Trinity Alfa)` from the bump on,
`v0.1.1-prealpha+<commit> (Morpheus Bravo)` before it.

Numbers in parentheses are pull requests. The full list of open problems is
[`known-issues.md`](known-issues.md); the playtest checklist is [`playtest-2026-09.md`](playtest-2026-09.md).

---

## Read this first

- **Saves from earlier builds.** A paired file created before 2026-10-10 is refused by this build: pressing A
  on it in the file select plays the error sound, shows "Refused: Majora's Mask options differ" and keeps you
  on the file list (#895). Erase it and create a new file. Pre-alpha saves are disposable; back up any file
  you care about.
- **Seeds.** A seed string and settings no longer make the world they made on an older build. Generated worlds
  moved in this wave (#840, #874, #895, #974; #958 for a typed seed with non-ASCII characters) and before it (#729,
  #763, #774). Sharing a seed means sharing the same seed string, OoT settings, MM options, Cross-Game Rules, extracted
  ROM type (vanilla or Master Quest) and build. The file select now prints the paired world's fingerprint and the
  build's short commit beside the five seed icons; the icons alone cover only the seed string and OoT's settings
  (#960). Since PR [#1004](https://github.com/penelopeduncan/redshipblueship/pull/1004) that fingerprint also names
  the generator's version, so a build that generates worlds differently shows a different fingerprint for the same
  seed and settings. Builds from before it show another fingerprint for the same world: compare fingerprints only
  between builds at or after `29e8dba5`. A paired file made by a newer generator is refused by an older build; open
  it in the build that made it or a newer one.
- **The first launch now also asks for your Majora's Mask ROM.** When no `mm.o2r` is found, the first-launch
  setup that generates `oot.o2r` now also offers to generate `mm.o2r` from your Majora's Mask ROM, with the same
  popups and progress dialog. If you already have `oot.o2r` but no `mm.o2r`, this is a new question on your next launch;
  "Not now" starts Ocarina of Time alone, as before, and the question returns at the next launch until
  `mm.o2r` exists (#945).
- **The operator played this build on 2026-10-17** (`7e44b8a0`, on DirectX 11): a new paired file, shops in both
  games selling crossed items, the Happy Mask Shop crossing both ways, play in Termina and the Combo Item Tracker
  overlay in both games. The first-launch extraction was checked on 2026-10-16 (#945). The findings are filed
  (issues #962 to #971), none is a crash, and the ones a player sees are under Known limitations. Not played yet:
  a crossing after quitting and relaunching the game or after a save made during play,
  "[Both Games] Shared Kokiri Sword" on, MM's game-over prompt, OoT's icon in MM's get-item textbox, and OpenGL
  compared with DirectX 11. (Corrected 2026-10-27: this list also named "the cross-game warp songs", which no code
  implements; issue #1169 scopes them.) An earlier build's two findings (2026-10-09) are fixed (#887, #889, #895).
  Of the
  2026-10-17 findings, the overlay's position and its Majora's Mask icons are fixed
  ([#962](https://github.com/penelopeduncan/redshipblueship/issues/962),
  [#963](https://github.com/penelopeduncan/redshipblueship/issues/963)), the boss remains and the Moon's Tear show
  their models in Hyrule ([#964](https://github.com/penelopeduncan/redshipblueship/issues/964), partly), and F10 on
  DirectX 11 is fixed in code ([#955](https://github.com/penelopeduncan/redshipblueship/issues/955)); nobody has
  played those fixes yet.

## The combo randomizer

- **One seed makes one paired world.** Generating an Ocarina of Time randomizer seed also generates the
  Majora's Mask world, and every randomizer file is a paired file (#680, #775). Both halves are generated
  together, once, when you create the file; arriving in Termina never generates anything. A failed generation
  fails the file creation itself, with a toast, and leaves no half-made file (#680, #743).
- **One bag of items for both games.** Items cross both ways, and an item that crosses leaves its home game's
  pool. One fill places the bag across both games' checks and proves the chosen goal can be reached with both
  games' logic, Glitchless by default (#581, #725, #728, #738, #743). A progress overlay shows while the world
  is filled ("Placing item n of N in both worlds"; #707, #749).
- **Shared resources.** Rupees, hearts, magic, ammo and the Hookshot's tier are shared between the games (#540,
  #554, #555, #556). Health is one bar that stops at 20 hearts, so the pair holds 44 Pieces of Heart, 6 Heart
  Containers and 1 Double Defense, and a capacity upgrade with the same top tier in both games is counted once
  (#744). One shared Triforce piece count (#740).
- **Goals.** Combo > Cross-Game Rules > Goal offers OoTMM's goals: Ganon & Majora (the default), Any Final
  Boss, Ganon, Majora. Meeting the goal ends the paired game; a final boss beaten earlier is recorded and puts
  you back in its game (#760, #769, #775).
- **Majora's Mask tricks.** 86 MM trick keys, 37 of them bound to a real logic edge, all off by default. Deku
  Stick combat now needs its trick (#686, #696, #703, #713, #729, #763).
- **The Happy Mask Shop door is never shuffled** by OoT's entrance randomizer: it is always the door to
  Termina (#691).
- **The Happy Mask Shop's masks are always in the item pool,** as in OoTMM. Because its door leads to Termina,
  the shop's room never loads, so a paired world is generated with "Mask Quest" as "Shuffle" (all eight masks
  in the pool; the pause menu's mask slot cycles through the masks you have) and "Mask Shop Hint" off, whatever the
  settings say. Both rows are greyed with the reason. Before this, "Vanilla" (the default) and "Completed" (the
  shipped presets) let the logic count masks only the shop (or, under "Completed", the optional Mask Select
  enhancement) puts in your hands, so the two Deku Theater checks could hold an item the seed needed. As in Ship
  of Harkinian's "Shuffle", the Deku Theater's Mask of Truth check no longer takes an "Always" gossip-stone hint
  (#974).
- **Majora's Mask's start in a paired world is the Ocarina of Time and the Song of Time.** The Kokiri Sword and
  the Hero's Shield are in MM's item pool, as in OoTMM (#895). A new rule, "[Both Games] Shared Kokiri Sword"
  (off by default), makes the two games' Kokiri Swords one item (#910).
- **Majora's Mask's trap types are part of the world.** The set of trap types is fixed when the file is created,
  and which type a check springs comes from the world's seed and the check, so the same check always springs the
  same trap. A change made before the first trip to Termina is put back when the file loads, as MM options and
  tricks are. Files created before this change spring Freeze traps only, which is what the single executable's
  pages could set anyway (PR [#1049](https://github.com/penelopeduncan/redshipblueship/pull/1049),
  [#1047](https://github.com/penelopeduncan/redshipblueship/issues/1047)).
- **Groundwork for shared and cross-game masks.** The file now records the cross-game item rules, every one off,
  so nothing changes in play yet; a file made by a later build with one of them on is refused by name
  (`crossItemFlags`) (PR [#1002](https://github.com/penelopeduncan/redshipblueship/pull/1002); the masks epic
  [#975](https://github.com/penelopeduncan/redshipblueship/issues/975) and
  [#976](https://github.com/penelopeduncan/redshipblueship/issues/976) stay open).
- **Retired rules.** "Shared Ocarina" is gone; a world created with it on loads with it ignored (#889). The
  "Max OoT/MM Items" sliders and the "OoT Classes" / "MM Classes" rows are gone: they changed the seed without
  changing a rule (#817, #839). Combo > Cross-Game Rules is now Goal, Crossing Direction, Shared Kokiri Sword
  and Reset, in one column (#907).

## Cross-game items and models

- **Foreign items keep their identity.** An Ocarina of Time item found in Termina shows its own name, its OoT
  icon in MM's textbox and its 3D model in MM's get-item cutscene. A Majora's Mask item found in Hyrule shows
  its MM model in OoT's get-item cutscene and is given on your next arrival in Termina (#551, #761, #822, #829,
  #845). An OoT song found in Termina shows a tinted note (#853).
- **The text says which game an item belongs to:** "You found the Song of Time (OoT)!" in Termina, "You found
  the Postman's Hat (MM)!" in Hyrule (#884).
- **One announcement per item.** An item is presented when you pick it up; crossing into its game no longer
  toasts it a second time (#887).
- **Chest appearance.** With "Chest Size & Texture Matches Contents" on, a chest holding the other game's item
  is dressed by that item's type, as OoTMM does, not always as a major chest. OoT has no fairy or mask chest,
  so an MM stray fairy or mask shows as major there (#892).
- **Majora's Mask's boss remains and the Moon's Tear show their real models** on Ocarina of Time's shop shelves
  and in its get-item cutscene, instead of the "?" stand-in. Stray fairies, the other items 2Ship2Harkinian draws
  with its own code (owl statues, boss and enemy souls, clocks, frogs, the swim ability, Triforce pieces, traps
  and ocarina buttons) and the bottled fairy still show "?" (PR [#1042](https://github.com/penelopeduncan/redshipblueship/pull/1042);
  [#964](https://github.com/penelopeduncan/redshipblueship/issues/964) stays open for the stray fairies).
- **The models come from your own ROMs.** The two curated archives (`redship-oot.o2r`, `redship-mm.o2r`) are
  built on your machine from your extracted game data at launch, and the result is written to `logs/*.log`
  (#810, #827, #867, #905).

## Shops

- **Shops sell the other game's items, in both directions.** With OoT's "Shop Shuffle" on, an OoT shop shelf
  can hold an MM item (#831). An MM shop slot can hold an OoT item, sold once for the whole game (#840). Also
  OoT's Business Scrubs with "Scrubs Shuffle" (#854), MM's Tingle with "Shuffle Tingle Maps" (#860), OoT's
  merchants with "Shuffle Merchants" (#870), and the Treasure Chest Game's prize in every world (#874).
  Shelves show the item's model (#858), and MM's spoiler lists such a slot's price (#893).

## Hints

- **One shared area vocabulary** for both games' hints (#908).
- MM's hints name a check's area with OoTMM's wording, "in the Southern Swamp", not its scene, so a grotto no
  longer reads "Lone Peak Shrine & Grottos" (#915).
- OoT's hints name the exact MM area an OoT item crossed to, not "Termina" (#916).
- MM's hints name the Hyrule area of an MM item placed in Hyrule, and MM's stones can hint it (#920).
- Gossip stones in both games can hint a check that holds the other game's item, naming that item (#814, #922).
- Foolish hints work in paired worlds again, in both games (#924).
- Majora's Mask's free gossip stones say the same hint on every platform: a stone's seed no longer depends on how
  the compiler converts a negative number (PR [#1049](https://github.com/penelopeduncan/redshipblueship/pull/1049),
  [#1047](https://github.com/penelopeduncan/redshipblueship/issues/1047)). Two things still vary from play to play by
  design: an MM junk check shows a cycling junk item and gives the one showing when you collect it, and a bought
  gossip-stone hint names a randomly chosen unobtained check each time.

## Seeds and determinism

- **The same seed and settings make the same world, and the same hints, on every machine.** Static hints are
  built in a fixed order, so the same seed reads the same hint text on Windows and Linux. Before, a world where a
  hinted item sat on a location spanning several hint areas could read different static-hint text on the two
  (#958).
- **File creation's budget counts the fill's work instead of time** (1250 fill rounds per attempt, 2500 per
  creation), so the same seed and settings are created, or refused, on every machine. Before, a slow or busy
  machine, or Linux (where the old clock measured CPU time), could refuse a seed another machine created (#959).
- **A typed seed that contains non-ASCII characters** (accents, emoji) now generates a different world than it
  did in earlier builds on Windows and x86 Linux, and the same world on every platform. ASCII seeds and generated
  seeds are unchanged (#958).
- The Combo Tracker, the Cross-Game Spoiler and the Combo settings pane print the paired seed as the seed string
  you typed (or the ten digits a blank seed field generated), which you can type back in, instead of a number
  (#960).
- The determinism goldens now pin hint text, shop prices, starting items and the entrance table for both games,
  and a new golden pins a world with entrances shuffled (#958).
- Four more goldens pin a world with excluded locations and tricks in both games, OoT shop shuffle with drawn
  prices, MM's Nearly No Logic and the combo direction FORWARD, and a new row checks the player's own Generate path
  (worker thread, full start-up, the real file-creation event) against the default golden (PR
  [#1001](https://github.com/penelopeduncan/redshipblueship/pull/1001),
  [#982](https://github.com/penelopeduncan/redshipblueship/issues/982)). The goldens also pin what each MM free
  gossip stone says (PR [#1049](https://github.com/penelopeduncan/redshipblueship/pull/1049)).
- **The fingerprint at file select names the generator's version.** A build that changes how worlds are made
  shows a different fingerprint for the same seed and settings, so two players can tell whether their builds make
  the same world; the version is a label and moves no placement. Files created by older builds still load. CI now
  compares the digests the Linux and Windows builds produce, field by field (PR
  [#1004](https://github.com/penelopeduncan/redshipblueship/pull/1004),
  [#1003](https://github.com/penelopeduncan/redshipblueship/issues/1003)).

## Trackers

- **One Check Tracker for both games.** Combo > Windows > Toggle Combo Tracker shows both games' checks: live
  for the game you are playing, as of the last game switch or save for the other (#553, #766, #811). Its check
  lists group by area with Ship of Harkinian's colours, search and found items, and the live game's checks can
  be marked skipped (#842, #864).
- **One Item Tracker overlay for both games.** Combo > Windows > Toggle Combo Item Tracker draws each game's
  own icon grid and the shared pool (#868, #875, #876). Its settings are on Combo > Tracker Settings (#890).
- The native check trackers name a crossed item, for example "(Bunny Hood (MM))", not the Blue Rupee or Junk
  the chest holds (#813).
- Combo > Windows keeps three buttons: Cross-Game Spoiler, Combo Tracker and Combo Item Tracker (#894). An MM
  tracker that an old config left open closes from its right-click menu (#917).
- The trackers no longer carry explanatory captions (#929).
- **The Item Tracker overlay draws Majora's Mask's icons from the start**, before Majora's Mask has run in the
  session, from the curated archive built at launch (PR [#1043](https://github.com/penelopeduncan/redshipblueship/pull/1043),
  [#963](https://github.com/penelopeduncan/redshipblueship/issues/963)).
- **The Item Tracker overlay starts below the HUD's hearts and magic bar**, at the left edge, instead of on top of
  them. Combo > Tracker Settings has a Move to Default Position button, and the Combo > Windows toggle's tooltip says
  how to drag the overlay. A position saved in `imgui.ini` by an earlier build is kept until you press Move to
  Default Position (PR [#1051](https://github.com/penelopeduncan/redshipblueship/pull/1051),
  [#962](https://github.com/penelopeduncan/redshipblueship/issues/962)).
- **Check Tracker: Available Checks update when you return to Hyrule from Termina,** at every crossing, door or
  F10: items redeemed and hearts or wallet applied from Majora's Mask count at once (PR
  [#1052](https://github.com/penelopeduncan/redshipblueship/pull/1052),
  [#990](https://github.com/penelopeduncan/redshipblueship/issues/990)).
- Check Tracker: a shop price range set with the higher number first no longer hides shop, scrub and merchant
  checks you can afford (PR [#1053](https://github.com/penelopeduncan/redshipblueship/pull/1053),
  [#999](https://github.com/penelopeduncan/redshipblueship/issues/999); inherited from Ship of Harkinian).
- Majora's Mask's own Check Tracker no longer rewrites the randomizer's event flags in the live save while it
  works out what is in logic, so what MM saves no longer depends on whether that window is open (PR
  [#1056](https://github.com/penelopeduncan/redshipblueship/pull/1056),
  [#995](https://github.com/penelopeduncan/redshipblueship/issues/995); inherited from 2Ship2Harkinian).
- With OoT's "Shuffle Child's Wallet" on, a wallet found in Termina counts as OoT's wallet, so the Check
  Tracker no longer shows about 115 price-gated checks as available while rupees are pinned at 0, and the
  shared rupee pool is no longer drained on every visit to Hyrule (PR [#1058](https://github.com/penelopeduncan/redshipblueship/pull/1058),
  [#991](https://github.com/penelopeduncan/redshipblueship/issues/991), [#992](https://github.com/penelopeduncan/redshipblueship/issues/992)). While Ocarina of Time has no wallet at all, pooled rupees
  show as 0 there and stay in the pool until a wallet is found.
- Ocarina of Time's Save Editor, Message Viewer and its other save windows, and its console commands, do
  nothing while you are in Majora's Mask, instead of writing MM's save or crashing (#812, #823).

## Saves and crossings

- **Every crossing saves the file.** Walking through the Happy Mask Shop or Clock Tower door, or pressing F10,
  saves the whole file, as OoTMM does at every game switch (#846). Closing the game after a crossing no longer
  loses it.
- **The Happy Mask Shop door opens at night in a paired world,** so the crossing into Termina works at any hour as
  child Link. On a vanilla file it still shows its "Apply during the day" sign, and the other night shops stay
  closed (#956). The crossing is child-only: as adult the Market is in ruins and has no Happy Mask Shop door.
- **A crossing into a game that cannot start is refused, and the game you are in keeps running.** If its archive
  is missing (for example after "Not now" to the Majora's Mask extraction, or with no `2ship.o2r`), the door leaves
  Link just outside it (the Market in Hyrule, South Clock Town in Termina), F10 does nothing, and a message says
  why. Before, such a refusal crashed the game (#957).
- **F10 switches games on DirectX 11.** Windows delivers F10 as a system key, and the DirectX 11 window passed it
  to Windows, which opened its menu loop and stalled the game. The window now hands F10 to the game, as the OpenGL
  window always did; Alt+F4 still closes the game. The fix is in the libultraship fork (its PR #11), and it reached
  `main` with PR [#1045](https://github.com/penelopeduncan/redshipblueship/pull/1045)'s pin
  ([#955](https://github.com/penelopeduncan/redshipblueship/issues/955)). Not yet tried by hand.
- Switching games no longer piles up another open copy of every archive it re-mounts (file handles and file lists);
  a mod still overrides the base game after every switch (PR
  [#1045](https://github.com/penelopeduncan/redshipblueship/pull/1045),
  [#987](https://github.com/penelopeduncan/redshipblueship/issues/987)).
- After such a reload Link wakes at a safe place (#871), OoT's collected checks stay collected (#856, #898),
  and an older save can never land over a newer one (#896).
- **Moon crash.** A moon crash in a paired file restores the file's last save instead of leaving you on day 4,
  and no longer rolls Hyrule back; a Termina chest you opened before leaving stays open (#772, #789, #866).
- **What you did in the scene you leave through the door is kept** (#650), and a dead health bar is revived
  before an F10 crossing (#650, #753).
- **The file's own rules win.** Loading a paired file puts its own Cross-Game Rules, MM options and tricks
  back into the menu, and a toast names what it reset (#787).
- **A paired file that cannot be played paired is never opened.** The file select refuses it with one toast
  that starts "Refused:" and keeps you on the file list; Combo > Save Files shows the same words (#848, #869,
  #872). This covers a file with a missing or damaged cross-game record, a vanilla MM half or another pair's,
  and a record that belongs to another file (#911).
- One generation makes one file: after a file is created, "Start Randomizer" greys out until you generate a
  new seed (#934). One spoiler per paired world, and no world writes over another's (#937). A paired spoiler
  is no longer loaded, with a toast, at every launch (#939).
- An MM save that cannot be written says so: "Save failed: ..." (#921). MM cannot write a new save over an
  open paired file (#928).
- MM's half carries the name you typed in OoT (#782). The first arrival in Clock Town starts at 06:00 with the
  dawn sequence (#648).
- Combo > Save Files shows each slot's state (#794).

## Menus and settings

- **A Combo section in the menu:** Cross-Game Rules, Windows, Majora's Mask, MM Randomizer, MM Tricks, MM Mods,
  Save Files and Tracker Settings (#672, #687, #695, #764, #771, #794, #890). Settings are pages; windows are
  for tools you use while playing (#771). Our pages use Ship of Harkinian's own widgets (#742, #745, #746,
  #748, #752, #759).
- **Majora's Mask enhancements** on Combo > Majora's Mask: the game-over prompt, Better Song of Double Time,
  skipping the Song of Time cutscenes, and MM's autosave interval (#695, #730). MM's clock-shuffle option
  works (#679).
- **MM mods and texture packs load** from `mods/mm/`, in their own order on Combo > MM Mods; loose folders
  load for both games (#704, #716, #732, #764).
- Toasts fit the default 640x480 window (#904, #912).
- **Three of Ship of Harkinian's settings now apply in Majora's Mask too:** Enhancements > Graphics > Increase
  Actor Draw Distance and Widescreen Actor Culling, and Enhancements > Fixes > Fix Out of Bounds Textures (which
  reaches Majora's Mask when it next starts: set it before your first crossing, or relaunch). Eight more rows now
  write the key Majora's Mask reads, but MM's code for them is not linked into the executable yet, so they still do
  nothing there (see Known limitations). Damage Multiplier stays Ocarina of Time only until its two value ranges
  are reconciled (PR [#1046](https://github.com/penelopeduncan/redshipblueship/pull/1046);
  [#1027](https://github.com/penelopeduncan/redshipblueship/issues/1027),
  [#1028](https://github.com/penelopeduncan/redshipblueship/issues/1028),
  [#1029](https://github.com/penelopeduncan/redshipblueship/issues/1029); audit
  [#966](https://github.com/penelopeduncan/redshipblueship/issues/966)).
- Console commands no longer end the game on input they cannot parse or when run at the wrong time, and
  `gen_rando` can no longer regenerate the world of a file you are playing (#847, #914, #932, #933, #938).

## Fixes since v0.1.1-prealpha

- Windows builds no longer corrupt the heap on every exit (#413).
- Crashes on the way back from Majora's Mask, at MM boot and in MM's first room (#345, #352, #356, #357).
- Audio no longer wedges across a game switch (#398, #412, #416).
- Network > Anchor no longer pushes the game view off screen in a wide window (#651).
- Seeds with song shuffle and with stock settings generate (#339, #340); gossip stones no longer read "No
  Item" after a crossing (#481); the Fire Temple boss key hint names the right key (#359).
- A Plentiful item pool no longer wraps the wallet inside the fill (#739).
- Leaving a game no longer leaves its actors' state behind, and the save writes those actors make on exit are
  applied (#751, #767, #792, #852).
- **Each game is served its own copy of the resource paths both archives carry.** Before, the game that loaded a
  shared path first supplied it to the other for the rest of the session: after Ocarina of Time had loaded an
  Octorok, Majora's Mask's Clock Town shooting gallery and the Southern Swamp route crashed, and MM's staff roll read
  OoT's credits table; MM's chests, bottles and shop models could show OoT's copies (PR
  [#1000](https://github.com/penelopeduncan/redshipblueship/pull/1000),
  [#981](https://github.com/penelopeduncan/redshipblueship/issues/981)).
- Ocarina of Time's item-age and item-action tables now cover every item id, so Ship of Harkinian's Roc's Feather
  no longer writes or reads past their ends (PRs [#985](https://github.com/penelopeduncan/redshipblueship/pull/985)
  and [#1048](https://github.com/penelopeduncan/redshipblueship/pull/1048);
  [#983](https://github.com/penelopeduncan/redshipblueship/issues/983),
  [#984](https://github.com/penelopeduncan/redshipblueship/issues/984)).

## For testers

- The window title and `redship --version` name the commit the build was made from, for example
  `RedShipBlueShip v0.2.0-prealpha+<commit> (Trinity Alfa) (OpenGL)`, and each build writes its own log file
  in `logs/` (#900).

## Known limitations

- macOS is not supported.
- Triforce Hunt is listed as a goal but refused for a paired world. OoT's hints have no pair-level Way of the
  Hero.
- Generation can still fail at file creation ("Not created: try a new seed or other options."); no partial
  file is left. Whether a seed and settings fail is the same on every machine (#959).
- At most 64 crossings each way, and netplay grants share those slots.
- In narrow windows Settings > General's Boot Sequence dropdown covers its label; Ship of Harkinian draws it
  the same way (#923).
- The config file is still `shipofharkinian.json`.
- Majora's Mask's stray fairies, the other items 2Ship2Harkinian draws with its own code (owl statues, boss and
  enemy souls, clocks, frogs, the swim ability, Triforce pieces, traps and ocarina buttons) and the bottled fairy,
  which no item reaches, still show as the "?" stand-in on Ocarina of Time's shop shelves and in its get-item
  cutscene; buying or getting one works. The boss remains and the Moon's Tear show their models since PR [#1042](https://github.com/penelopeduncan/redshipblueship/pull/1042)
  (issue [#964](https://github.com/penelopeduncan/redshipblueship/issues/964)).
- Frame interpolation (Settings > Graphics) smooths Ocarina of Time but not Majora's Mask, which stays at 20
  frames a second (issue #965).
- Some settings on the shared pages do nothing in Majora's Mask, because MM's code for them is not linked into the
  executable: among them the cheats, Fast Chests, Enemy Health Bars, the cutscene skips, Free Look, three audio
  options ([#1005](https://github.com/penelopeduncan/redshipblueship/issues/1005) to
  [#1026](https://github.com/penelopeduncan/redshipblueship/issues/1026)), and eight rows whose key Majora's Mask now
  reads, such as Permanent Heart Loss and 3D Dropped Items
  ([#1030](https://github.com/penelopeduncan/redshipblueship/issues/1030) to
  [#1036](https://github.com/penelopeduncan/redshipblueship/issues/1036),
  [#1038](https://github.com/penelopeduncan/redshipblueship/issues/1038)). Damage Multiplier is Ocarina of Time only
  ([#1037](https://github.com/penelopeduncan/redshipblueship/issues/1037)). The audit is
  [#966](https://github.com/penelopeduncan/redshipblueship/issues/966).
- A spoiler left in `Randomizer/` by a build before `29e8dba5` for the same seed belongs to another fingerprint, so a
  new paired world of that seed gets no spoiler (stderr says `[MM] spoiler: REFUSED ...`; the world plays normally).
  Move or delete the older spoiler with the same seed name before you create the file
  ([#1055](https://github.com/penelopeduncan/redshipblueship/issues/1055)).
- The Item Tracker overlay's Shared column updates at a save or a crossing, not live (issue #971).
- Not tested by anyone: networking, OpenGL compared with DirectX 11, and a crossing after
  quitting and relaunching the game or after a save made during play. (Corrected 2026-10-27: this line also named
  "cross-game warp songs", which no code implements; issue #1169 scopes them.)

## Open decisions (operator)

- #645: its two open items, O2 (the per-direction crossing-edge expressions, which no merged PR records) and
  O11 (the strictness presentation, which the Goal row of #760 does not record), and whether to close the
  epic.
- #497: build or close. PR #687 delivered its steps 3, 5 and 6 (capability gating, the shared-intent marker
  and the Combo section) and the `SetMenu`-count invariant; all that remains is ADR 0004 §4's pairing status,
  entrance links and hot-swap pages, which the ADR still lists as unbuilt.
- #573: cross-game entrance randomization.
- #574: networking / multiworld.
- #460: the rest of netplay increment 1a beyond the hygiene slice (#821).
- #599: close or keep. MM's regular-save and owl-save flash indexing has no effect in the single executable:
  MM's flash write ends in a no-op (`z_sram_NES.c` -> `sys_flashrom.c` -> `mm_save_manager_stubs.c`), and MM's
  saves are committed to the unified `.redsave` instead.
- Closing the trackers #500 and #492 and the QA pass #310.
- Playtests #694 (MM's game-over prompt) and #607 (an OoT item's icon in MM's textbox).
- Replies to the community reports #634, #635 and #636 (fixed by #651, #650 and #648).
- #577: every child has landed; close the epic.
- PR #928's question: should the new-save guard also cover vanilla cross-game sessions?
- #855: which setting the Business Scrub's offer reads (inherited from Ship of Harkinian).
- [#1037](https://github.com/penelopeduncan/redshipblueship/issues/1037): which value range wins when Damage Multiplier
  becomes one key for both games (OoT's 0-8 with 8 the one-hit KO, MM's 0-4 plus 10, or a union list).
- [#993](https://github.com/penelopeduncan/redshipblueship/issues/993): whether the Combo Tracker shows which checks
  you can reach, and whether Majora's Mask's own Check Tracker gets a menu row back (from the tracker reachability
  audit, PR [#989](https://github.com/penelopeduncan/redshipblueship/pull/989)).

## Run record

The closing smoke at `851b1ee9` (2026-10-12; Windows, OpenGL, ROM archives mounted) passed `redship` 179 of
179, `rando` 43 of 43 (all four golden-world rows), `ui` 2 of 2 with the parity lint, `integration` 14 of 14
and `integration-soak` 1 of 1. The gates of the three determinism pull requests (#958, #959, #960; 2026-10-17,
same setup) ended at `7e44b8a0`, the code of this release, with `redship` 184 of 184, `rando` 49 of 49 (the golden-world
rows among them, over five golden files now), `ui` 2 of 2 with the parity lint, `integration` 17 of 17 and `integration-soak` 1 of
1. There, 10 of 10 sample paired creations succeeded on the first attempt (258 fill rounds each against the
1250-round cap; 6.2-8.6 s, mean 7.1 s). The operator then played the build on DirectX 11 (see Read this first); OpenGL and DirectX 11 were not compared.
The merges of 2026-10-18 to 2026-10-20 were gated the same way, singly (#1000, #1041, #1001, #1004, #1058) and in three
merged batches, each merged tree checked equal to its gated tree; the last gate, PR #1058 at `7671196a`, passed `redship`
201 of 201, `rando` 55 of 55, `ui` 2 of 2, `integration` 19 of 19 and `integration-soak` 1 of 1. Nobody has played
them yet. The full records are in [`known-issues.md`](known-issues.md).
