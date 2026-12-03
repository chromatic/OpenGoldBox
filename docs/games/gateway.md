# Gateway to the Savage Frontier: how its files differ

*Gateway to the Savage Frontier* (1991) runs on the engine *Secret of the
Silver Blades* grew, rebuilt for VGA. This page records what its files change,
as the census (`opengold_census`, [GAMES.md](../GAMES.md)) reads them. The
facts come from the reconstructed source of the DOS release 1.2 and from the
files themselves; the wording is our own.

Since 2026-11-13 every file decodes, the music in `MUSIC.DAX` too (below).

## The files

| Files | What they hold | Change from *Secret* |
|---|---|---|
| `GEO2`–`GEO6` | 30 maps | None |
| `ECL2`–`ECL6` | 26 scripts | Two commands take more operands; new engine routines (below) |
| `MON2CHA`–`MON6CHA` | 72 creatures | Back to *Curse*'s record of 422 bytes (below) |
| `MON*ITM`, `ITEM2`–`ITEM6` | Creatures' items, item lists | None: 63 bytes an item, the name bytes scratch |
| `MON*SPC` | Creatures' effects | None: 9 bytes an effect |
| `ITEMS.1` | 128 item types | 24 bytes a type, not 16 (below) |
| `HEAD`, `BODY`, `PIC`–`PIC6`, `BIGPIC`, `BIGPIC1`–`5`, `TITLE`, `SKY` | Pictures | A color header and 32 colors (below) |
| `CHEAD`, `CBODY`, `CPIC2`–`CPIC6`, `COMSPR` | Combat icons | The pictures' format (below) |
| `DUNGCOM`, `WILDCOM`, `RANDCOM` | Battlefield tiles | None |
| `8X8D`, `8X8D1`–`8X8D6`, `WALLDEF`, `WALLDEF2`–`WALLDEF5` | Wall tiles, symbols and walls | Files without a disk number; large symbol sets (below) |
| `8X8D1` | The font (201), the symbols of set 4 (202) and the shared tiles (203) | As in *Curse* |
| `ZOUNDS` | Nine sound effects | New file: digitized sounds (below) |
| `MUSIC` | The music: a driver program (0) and a bank of instruments and a song (1) | New file (below) |

There are no `SPRIT` files. The names of items and spells are in the
program, not in a `START.EXE`: `GAME.EXE`, packed with EXEPACK as the earlier
`START.EXE` files are, holds the 255 item words in slots of 21 bytes
(`decode_item_words`). The census does not read them.

## Pictures

Every picture starts as before: its height in rows, its width in columns of
8 pixels, its origin and its number of frames, nine bytes. Then comes a color
header. When its first byte has none of the bits CCh set, it is the older
header: eight bytes of a CGA color map, with the pixels packed two to a byte,
as in the earlier games. Otherwise that byte is a set of flags, each adding a
part:

| Flag | Part |
|---|---|
| 01h | A CGA color map: 8 bytes, two bits a color |
| 02h | An EGA color map: 16 bytes, four bits a color, the even color in the low nibble |
| 04h | The pixels are five planes, not packed nibbles |
| 08h | The picture's own colors: 24 bytes |

With five planes, each row of a frame holds five runs of one bit a pixel,
each run as long as the row is wide in bytes; the first run is a color's
lowest bit. A pixel is then one of 32 colors. The EGA mode shows each through
the EGA map. The VGA mode shows colors 0 to 15 as the EGA colors, 16 and 17 as
two fixed oranges, and 18 to 31 from the picture's own colors: 4-bit levels of
red, green and blue, the low nibbles of the 24 bytes for colors 16 to 23 and
the high nibbles for 24 to 31. `gateway::picture_image` draws the VGA mode's
colors.

A picture with no rows or columns holds only its colors: `COMSPR` 254 and 255
give the colors of the exploring view's and the combat screen's frames.

`PIC` records stay animations: a frame count, then for each frame its delay
(four bytes), the nine-byte header and color header, and one frame of pixels.
Later frames hold their difference from the first, color by color. A later
frame whose header is only the flag 04h takes the first frame's colors. The
game keeps at most six frames.

The combat icons (`CPIC`, `COMSPR`, `CHEAD`, `CBODY`) are pictures of this
format; an icon's second frame is the record 128 above its first.

## Walls

Wall tiles and symbols are pictures of 8 by 8 frames in the new format.
`8X8D.DAX` and `WALLDEF.DAX` have no disk number: the original first looks for
a record there, then in the file named with the current disk's number. Each
`WALLDEF` record is paired with the tiles of the same number, as before.

A wall set's tiles number 70, or 210 for a large set. The walls of a set of 70
name symbols in the shared space, shifted 70 for each slot past the first, as
in *Secret*. A large set keeps its own numbers: its walls name the 45 shared
symbols as 1 to 45 and its own 210 tiles as 46 to 255, in whatever slot it is
loaded. `8X8D` 15 and 30, `8X8D2` 31 and 36, `8X8D3` 36 and `8X8D4` 31 are
large. `8X8D6` holds 13 sets of 70 with no walls in any `WALLDEF`: on the
overland the game loads a symbol set alone.

`decode_wall_tiles` reads these tiles in the colors the EGA mode shows. The
census pads each set to the three slots' symbol space, as for *Secret*.

## Creatures

The creature record is *Curse*'s again: 422 bytes, with the same fields at the
same places ([curse.md](curse.md)); byte 331 holds the creature's type flags. `decode_character(bytes, game)` reads it with
*Curse*'s decoder, and byte 331 besides: its bit 8 marks a ranger's foes
(its fire and hill giants, ettin, scrag, trolls, one of its ogres and its
stone golem), which a ranger strikes for its level more, near or far.

Two options of the Options screen change two creatures from the original,
both off by default ([CONFIGURATION.md](../CONFIGURATION.md)): Gateway's
ghouls spares elves a ghoul's paralyzing touch, the AD&D 2nd edition rule
(the original's ghoul paralyzes elves too), and Gateway's stone golem lets
only a weapon of +2 or better harm the golem (the original's takes harm from
any magic weapon).

## Items

`ITEMS.1` holds two bytes, then 128 item types of 24 bytes: the 16 of the
earlier games' `ITEMS`, then 8 the game never reads. The first 16 bytes match
*Curse*'s for all but six types (9, 28, 67, 73, 88 and 89).

## Scripts

Scripts load and run as in *Secret*: at 8000h, to 9DFFh. A new game starts
with script 1 on disk 2 (`ECL2.DAX`); the demonstration runs script 82. The
commands are *Secret*'s, but two take more operands:

| Code | Command | Operands |
|---|---|---|
| 32h | FIND ITEM | 4: the item type (0 for any), then its three name words from the last |
| 40h | DESTROY ITEMS | 4: the same; it removes the first matching item in the party |

CALL keeps *Curse*'s routines (less 7FFFh: AE11h redraws the view, 1 and 2
the duels, 3201h the sound or music, 401Fh the step forward, E804h the next
portrait frame). 401Bh rereads the wall and event of the party's cell, where
*Curse* had 4019h. Three are new: 880Ah waits for Enter, 880Dh asks Yes or
No and sets the comparison, and 8810h changes the current character's coins
up into larger ones.

Other commands as Gateway's engine has them (its eclvm.pas):

- ECL CLOCK passes its amount of its clock unit: 0 six seconds, 1 a minute,
  2 ten minutes, 3 an hour, 4 a day (GameTime.AdvanceTime), and effects run
  out with the time. The overland's steps off a map's edge (ECL6:21 0x82DB)
  and the voyages (ECL4:8, 10, 11, 12) pass 12 hours; the drift from the
  Kraken headquarters to Neverwinter two days (ECL4:13 0x8766).
- SPELL only finds who has the spell memorized: the place in the member's
  spells, or 255 for no one, and the member. The script spends the spell
  itself where it should: the squid tank's water clears each fire spell, one
  a question, until none is left (ECL2:2 0x9263). At Ascore's locked door
  Knock opens it and stays memorized (ECL6:20 0x8549).
- PROGRAM 3 ends the game as a party's defeat does (its partyDefeated):
  giving the four statuettes to Sundabar's fountain (ECL5:19 0x8FCE) shows
  the journal's entry 60 and then the defeat, with only a saved game to load.
- Cell 4CF7h puts a fight under water: the squid tank's (ECL2:2 0x9174).
  There no one, party or monster, shoots or throws a weapon, the computer's
  fighters ready their melee weapons, and a Fireball, a Necklace of
  Missiles' too, does nothing ("Nothing happens."). Moves are not slowed, as
  they are in *Dark Queen*'s water. The fight's end leaves the water.
- Cell 4D03h counts the monsters that got away or surrendered in the last
  fight. One of the Star Mounts' two dragons that fled or gave up is found
  on the cliff's edge and falls to the rocks (ECL5:18 0x9304).

DIVIDE leaves its remainder in 7F3Fh, as in every game after *Pool of
Radiance*. The scripts lean on it: leaving a building, shop or inn, they turn
the party round by (facing + 2) DIVIDE 4, step it out and turn it back
(ECL2:3 0x82EE and the other towns' like it), so the party stands a square
outside the door, facing it. OpenGoldBox's own step out of a shop
([DEVIATIONS](../DEVIATIONS.md)) is left out where the script has already
moved the party. Silverymoon's script reckons the day of the week by the
remainder (ECL2:4 0x9BDE), and Neverwinter's smith counts the days to the
Sword of Stonecutting by it (ECL3:6 0x89E9).

## Items, shops and treasure

What the player sees (2026-12-02):

- **Item names.** *Gateway* keeps *Pool of Radiance*'s item type numbers but
  adds types Pool never named (the staff sling, 101; the silver mirror, 71)
  and names every item by its own words (`charhlp.pas`, PrintItemString).
  So every item, magic or not, is named by the item words of `GAME.EXE`, in
  shops, treasure and monsters' gear (`names_every_item`): "Staff Sling",
  "Splint Mail", "Holy Water vial", where the lists showed "Item type 101" and
  Pool's type names.
- **List order.** TREASURE puts each item at the head of its list
  (`eclvm.pas`, EclTreasure), so a treasure and a shop show their list last
  item first: a weapon shop starts with the battle axe and ends with the
  staff sling.
- **Treasure waiting for a fight.** A TREASURE's items wait in its list for
  the next COMBAT, and a later TREASURE adds its own in front of them, its
  money replacing the first's (`eclvm.pas`, EclTreasure): Ascore's
  magic-user's bracers (ECL6:20 0x970E), which no fight follows, come with
  the next fight's treasure.
- **Prices.** A shop's script sets its price level in cell 7F6Dh, as
  *Curse*'s and *Secret*'s do: 1, 2, 4 and 8 a sixteenth to a half of the
  value, 20h, 40h and 80h twice to eight times, any other the value. Lars
  Noneck in Tuern (ECL4:10 0x882C) asks twice. An item worth nothing (a
  sling, a javelin, darts) costs 1 gp before the scaling (`shop.pas`).
- **Appraise.** Every shop has an Appraise button and every temple an
  *Appraise gems and jewelry* choice (`money.pas`, AppraiseMenu; `temple.pas`).
  The menu counts the party's gems and jewelry; each one appraised leaves the
  purse and is valued then, a gem at 10, 50, 100, 500, 1,000 or 5,000 gp on
  a d100, a piece of jewelry at 100 to 11,999. It is sold for a fifth of its
  value in platinum, or kept by the selected member as an item named "Gem" or
  "Jewelry" (type 70), worth its value and weighing a coin, when the member
  can carry one more item.
- **FIND ITEM and DESTROY ITEMS** look for an item of the type with the three
  name words the script gives (Scripts, above): Lhyssich asks for meteorite
  ore, a type 70 like a necklace or a kept gem, and takes only the ore; the
  Silverymoon festival's Banite asks for Banite robes.
- **Monster loot.** The giants' boulders (types 87 to 89) and the manticore's
  tail spines (98) are never left after a fight (`postcbt.pas`,
  DetermineLootExp).

## Modify Character

The party menu's Modify changes a new character's scores, Hit Points and
name while its experience is still creation's 3,000 (1,500 or 1,000 for each
class of a multi-class character), or none (`chargen.pas`,
`ModifyCharacterMenu`), with *Curse*'s limits. OpenGoldBox's party screen
offers it so ([ORIGINAL-RULES.md](../ORIGINAL-RULES.md#modify-character)).

## The opening

A new game runs script 1 of disk 2 (`ECL2.DAX`), its load entry only, as the
original's game loop does. It loads map 1 of `GEO2.DAX`, Yartar, with the wall
sets 36, 31 and 15, all three large: 36 and 31 from `WALLDEF2` and `8X8D2`, 15
from the files without a disk number. Over picture 5 (`PIC2`), the tavern, it
tells the night of celebration after the caravan from Citadel Adbar, naming
two members of the party, then the morning's loss of everything to Yartar's
thieves, and leaves the party in the inn's room at (1,10) facing north.
Between its screens it waits for Enter (CALL 880Ah).

`load_campaign(folder, GoldBoxGame::gateway_to_the_savage_frontier)` plays it
with the loader of *Curse* and *Secret* (`campaign_session.cpp`). What Gateway
changes there:

- Script numbers are unique across the disks, as in *Curse*; a script's disk
  is the `ECLn.DAX` that holds it. Scripts played out of any map use the
  files of disk 6, the overland's.
- A record of `8X8D`, `WALLDEF`, `PIC`, `BIGPIC`, `HEAD` and `BODY` is looked
  for first in the file without a disk number, then in the disk's, as the
  original's LoadDax does: `PIC` 73 is `PIC.DAX`'s on every disk, though
  `PIC5.DAX` has one too.
- Pictures and animations are drawn in the VGA mode's colors
  (`gateway::picture_image`). Wall tiles keep the 16 colors of the EGA mode
  (`decode_wall_tiles`); the large sets' own colors match them.
- `load_wall_art` draws a large set from the shared symbols 1 to 45 and its
  own 210 tiles as 46 to 255, unshifted, in whatever slot it is loaded; a set
  of 70 draws from the view's one space of symbols, which holds the first 70
  tiles of each slot, as before.
- The item types are read from `ITEMS.1`, the item words from `GAME.EXE`, the
  creatures from `MON2CHA` to `MON6CHA` as *Curse*'s records. There are no
  sprite files.
- CALL 880Ah (wait for Enter) and 880Dh (Yes or No) are menus the script
  machine asks the player: Enter clears the text, and 880Dh stores Yes as 0
  and No as 1 in 7F79h and compares the answer with 1.

- CALL 8810h (the address 080Fh), which the inns and halls call before a
  payment (ECL2:1 0x9AC0), changes the current character's coins up into
  larger ones, as its Money.ConvertMoney(3) does: ten copper a silver, ten
  silver an electrum, two electrum a gold and five gold a platinum. The party
  keeps one purse, so the purse is changed up (`change_coins_up`), worth what
  it was.

## What the route needed

The route ([GAMES.md](../GAMES.md), phase 5 step 5) needed more of the script
host, each as Gateway's engine has it:

- PROGRAM 12h brings every member to full Hit Points and compares equal when
  it healed anyone (its HealPartyForProgram), as Krevish's last wish does in
  Ascore (ECL6:28 0x8904).
- LOAD CHARACTER with bit 7 makes the member at its position current and,
  when the script has cleared the name and status cells, removes that member
  (its EclLoadCharacter): Erek leaves with Amanitas (ECL3:5 0x90F9), though
  the record the script cleared is another member's.
- The record a script reads shows the Dexterity (byte 17h), which the Kraken
  cell's grating rolls a climb against (ECL2:2 0x8798), as well as *Curse*'s
  Intelligence and gender.
- SPELL asks for any memorized spell (Scripts): the squid tank's water ruins
  each fire spell, one a question, until none is left (ECL2:2 0x9263).
- A companion whose record marks two items readied in one place (Brinshaar,
  ECL3:9) wears the first; the other stays packed.
- Many events look at the party's facing, which the scripts read from 03B2h:
  Gundbarg's ship sails only for a party facing down its pier (south), and
  Silverymoon's forge opens to one facing east.
- The entries that run after a map's load entry read the event of the
  square the load entry put the party on, as the original's redraw of the
  view (MapView.DisplayMapView) rereads it between them: the Kraken
  headquarters' landing (ECL4:13 0x8092) moves the party after loading the
  map, and the square it left (a guard patrol's, event 2) sounded the alarm
  where the original meets no one.
- Look takes ten minutes, as the map menu's L does (AdvanceTime(1, 2)), in
  every game since (ORIGINAL-RULES.md, Decisions): the
  cluebook has the party look about in the Pearl Chest's room (event 125)
  until its guards come 30 minutes after the landing. A step takes a
  minute, ten in search mode (explore.pas, MovePartyForward3D), so the route
  races there out of search mode.
- Effect 84 is the charming gaze in Pool of Radiance only. In *Curse* and
  Gateway it is a shambling mound's absorbing of electricity (their
  effhndlr.pas), which charmed the party at the foot of the Star Mounts.
- Ascore's maze of fights (script 27, maps 27 to 30) sets the combat mode,
  cell 4D01h, to 1. In it the first member to get away ends the fight, the
  monsters left behind and worth nothing, and the party leaves facing the
  side it ran off (cbtacts.pas, AttemptFlee; postcbt.pas), which the script
  reads to choose the next part of the maze (`rules::Encounter::escape_ends_fight`,
  `Snapshot::escape_side`).

## Companions and the camp

What the player sees, as Gateway's engine has it (2026-12-02):

- A companion joins as its record stands, with the record's experience and
  Hit Points (`saveload.pas`, AddCreatureToParty): Krevish with 3,005
  experience, Erek with 5,792, Brinshaar with 22,575, Rishpal with 6,108,
  Jagaerda with 8,195 and Muthtur with 14,379.
- A script names a member by its place in the party's list, the player
  characters and then the companions (`eclvm.pas`, EclLoadCharacter;
  `RolfTourSession::script_member_slot`), so a party of fewer than six
  player characters still meets every companion's scenes: Krevish leaves
  when he is down after a fight (ECL2:1 0x9D5F), and the scans for Erek,
  Brinshaar, Jagaerda, Rishpal and Muthtur find them. The member's place
  the record shows (2B1h) and the caster SPELL names count the same way.
- The record a script reads (`eclmenu.pas`, SpecialReadZ1) holds the eight
  thief skills from A5h, the class levels from C9h (magic-user, cleric,
  thief, fighter, monk, druid, paladin, ranger, an earlier class's added
  while it counts again) and the status at 100h: 1 for a member who can act,
  80h for one who is down, dead or stone. So a thief's Find/Remove Traps
  finds each map's secret passages in search mode (ECL2:1 0x9C25), its Open
  Locks opens Ascore's chest (ECL6:20 0x86B4), its level helps it climb the
  Kraken cell's grating (ECL2:2 0x879F), and Krevish and Brinshaar leave
  when they are down (ECL2:1 0x9D5F, ECL3:9 0x9B6B).
- After a won fight each companion who is up takes its record's shares of
  the coins (byte 248, its low three bits) before the party, and the game
  says so (`postcbt.pas`, NpcTreasureShare).
- The camp offers Fix ([ORIGINAL-RULES.md](../ORIGINAL-RULES.md), *Gateway*'s
  camp's Fix); a party missing no Hit Points is told it has nothing to fix.
- The camp names the Ring of Reversal (cell 4C21h) and each statuette the
  party holds (4C27h: the east's, the west's, the north's and the south's),
  and once the mission is done (4D02h) says so instead (`camp.pas`,
  CampMainMenu).

## The ending

Script 28 of disk 6, which Ascore's last fight leads to, tells of the
statuettes set in the altar and Vaalgamon's fall, then calls PROGRAM 8, the
original's WinGame: six screens of four lines over BIGPIC 126 to 131. Their
words are read from the player's `GAME.OVR` (`read_ending`, at 2CFA8h of the
release of 347,622 bytes; another release yields none), each screen's
"(More)" left out and a word broken at a line's end joined whole, and shown
with "You have won." as a win (`game_won`) until the player goes on, as
*Curse*'s is. The view then plays `endings/GATEWAY.ogv` when it is there
([ENDING-FILMS.md](../ENDING-FILMS.md)). The script goes on to Yartar (NEW ECL
1), as the original's does. `opengold_gateway_tests` plays script 28 to the
win.

## Area names

The exploration screen names each map as the cluebook's sections do. The
overland's six maps are named by their region: 21, 22 and 23 by the towns the
route enters from them, 24 to 26 by where the overland script's edges lead
(24 east of 23, 25 and 26 south of the first row), which the route has not
crossed yet. Ascore's final battle (maps 27 to 30) is Ascore.

| Map | Name | Map | Name |
|---|---|---|---|
| 1 | Yartar | 16 | Llorkh |
| 2 | Kraken Complex in Sub-Yartar | 17 | Arena Beneath Llorkh |
| 3 | Nesme | 18 | Star Mounts |
| 4 | Silverymoon | 19 | Sundabar |
| 5 | Everlund | 20, 27 to 30 | Ascore |
| 6 | Neverwinter | 21 | The Sword Coast |
| 7 | Port Llast and the Gallant Prince | 22 | The Dessarin Valley |
| 8 | Luskan | 23 | The Silver Marches |
| 9 | Hosttower of the Arcane | 24 | The Eastern Wilds |
| 10 | Uttersea, Tuern | 25 | The High Forest |
| 11 | Gundarlun | 26 | The Delimbiyr Vale |
| 12 | Purple Rocks | | |
| 13 | Kraken Headquarters | | |
| 14 | Secomber | | |
| 15 | Loudwater | | |

## The overland

The overland is script 21 of disk 6. It clears the in-dungeon cell (4BE6h)
and loads the map its cell 4C24h names, one of maps 21 to 26 of `GEO6`; the
script that leads out sets it (Yartar's sets 22), and the script itself
changes it as the party walks off an edge. No script names these maps in a
LOAD FILES, so the loader gives every map no script names to the scripts of
its disk that load maps by cells. Its LOAD PIECES names the symbol sets 18,
twice the map and 8, and twice the map and 9 (`8X8D6`'s sets of 70); outside
a dungeon the original loads them alone, with no walls (view3d's
LoadWallSet). Each square's north-and-east wall byte is the number of a
symbol of the three sets, and the view shows the 11 by 11 squares around the
party from above with its arrow (`8X8D1`'s set 202, by facing), as its
DrawOverlandView does (`render_symbol_map`).

What else the overland changes, as the original has it:

- Every new script starts in a dungeon (its EclInit sets the cell to 1, as
  NEW ECL and entering a map do here) and clears 4C00h to 4C1Fh and 7F79h to
  7F82h.
- The scripts read the barrier ahead in 4CF6h: the side's barrier where it
  has a wall or on the overland, else open (1).
- On the overland a step passes only an open way (barrier 1), with a wall or
  without; monsters stand 2 squares off, and Parley replaces Advance.
- Fights there are on grass (its BuildWildernessArena): a river with fords
  by chance on rough ground, trees one or two squares tall, and scattered
  features, by the class bits of the ground (cell 4CA1h, which the overland
  script sets before each fight from its table of terrains, ECL6:21 0x8B62). The terrains (each one's movement cost and `WILDCOM` tile) and
  the 32 grounds' classes are read from the unpacked `GAME.EXE`
  (`gateway_wilderness`). In the original a step onto a terrain costs its
  movement cost, 4 to wade the river (`cbtacts.pas` `CombatMoveCreature`),
  as in *Curse*'s, *Champions*' and *Death Knights*' fields out of doors; the
  field carries each square's cost, charged while Original movement is on
  (docs/ORIGINAL-RULES.md). Gateway's earned-ending test plays with it off
  until its route is re-tuned.

## Earned campaign verification (2026-11-18)

The earned route (`opengold_gateway_earned_ending`) starts with Gateway's
actual 3,000 XP and 35 platinum per character. It buys ordinary weapons,
chain armor and shields from Yartar's real armory. Training and recovery
use the earned purse and actual services. Its invariants reject injected
rewards, equipment, healing, flags, positions, time and combat victories.
The fresh full route passes in 135.22s: 67 actual encounters resolved, zero
retained defeats and the actual Ascore winning event. Evidence is recorded in
[PLAYABILITY.md](../PLAYABILITY.md).

Since Krevish takes his shares of each won fight's coins (2026-12-02), the
purse no longer trains everyone at Gundbarg's hall: the route trains the
clerics first there, then the magic-user, the fighters and Krevish.

Physical travel exposed a movement bug hidden by the older diagnostic's
placements. On entering the overland, `4CF6` could retain a blocked town
barrier despite the open path ahead. Gateway's redraw (`2E10h`), current-cell
refresh (`C01Ah`) and scripted step (`C01Eh`) now refresh the barrier with
the cell, as RefreshCurrentMapCell does. The native regression fails before
the correction and checks both an open barrier and the next cell's locked
barrier. Original files and the save format are unchanged.

Service visits approach the exterior door and step inside, respecting the
hall's ejection after training. Where pier guards forbid camping, the route
waits with actual ten-minute Look commands and normal events until the ship's
departure window. No clock is set directly.

The route collects Nesme's magic mace, chain mail and ring, Sub-Yartar's +2
sword and the Hosttower's bracers from actual treasure. Its paid Sundabar
temple visit restores the petrified paladin before Ascore. In Ascore the
paladins' Cure Disease cures a member a mummy's touch diseased, so the
clerics' cures heal it again (under Original movement, 2026-11-21, the mummies
reach a cleric too). The final maze
uses the intended northward exits. All six PCs and Krevish are healthy at the
win; after actual Continue, the script dismisses Krevish and returns the six
PCs to Yartar. That normal post-ending save reencodes byte-identically. The
later winner-availability feature must retain the roster present at the win,
before these scripted departures.

Travel changed on 2026-12-02, when DIVIDE began leaving its remainder. The
overland's step check turns the party round, steps it back and turns it
again (ECL6:21 0x82DB); without the remainder it left the party facing north
and stepped it two squares unchecked, over rivers, mountains and the
overland's barriers, and the route's overland steps were written around
that. Now a step goes one square, through an open way only, and no deep
water passes on foot. The route therefore goes as the cluebook has it: by
boat from Nesme to Silverymoon and from Silverymoon to Everlund; across the
Dessarin by the bridge south of Yartar; into Neverwinter from the south and
Llorkh from the west; up and back down the Delimbiyr Vale through Loudwater;
into Sundabar from the east and out by its east gate, the gate to Ascore.
The earned walker plans each overland leg around the barriers, deep water
and mountains (`gateway_overland_blocks`). In Loudwater Vaalgamon's roadblock
holds the main street; the route goes round it by the north streets, fighting
the three patrols there one at a time, as the cluebook bids; coming back,
it leaves the taverns' room by the west exit. With a step taking the
original's minute (2026-12-02) the earned ending wins again with no defeats.

## The walk

`opengold_gateway_walk` (`opengold_gold_box_games_tests --gateway-walk`)
walks every square of every map, the overland's too, with six fighters made
under Gateway's rules and runs each event and fight. Entering a map directly,
it sets cell 4C24h as the way there would: the overland map entered, else
Yartar's (22). What the walk needed:

- Combat icons are pictures of Gateway's format, drawn as its LoadIconAnim
  draws them: the VGA mode's colors, black transparent and dark gray shown
  black (`gateway::decode_combat_icon`).
- The overland and its fights, above.

## Sound effects

`ZOUNDS.DAX` holds digitized sounds: unsigned 8-bit samples that a resident
driver (`SBLASTER.EXE`, `IBMSND.EXE`, `TANSLTL.EXE` or `ADLIB.EXE`) plays. The
game loads effects 2, 4, 5 and 7 to 12, each into a buffer of 9000 bytes, and
plays 3 and 6 as 9. The rates are the program's, in samples a second:

| Effect | 2 | 4 | 5 | 7 | 8 | 9 | 10 | 11 | 12 |
|---|---|---|---|---|---|---|---|---|---|
| Rate | 4000 | 7075 | 9000 | 8200 | 8000 | 8101 | 8107 | 7546 | 7075 |

`gateway::decode_sound_sample` reads them.

## The title

The full introduction shows `TITLE.DAX`'s pictures 1 to 5, each alone on a
cleared screen, for 3, 3, 10, 20 and 20 seconds; a key passes the picture
shown, except that a key on the first ends the whole title. The title music
(`MUSIC.DAX`'s song) starts with the second picture, and the last stays until
the song ends when the music is on (OpenGoldBox keeps it its 20 seconds).
`load_title_screens` draws them with `gateway::picture_image`.

## The music

`MUSIC.DAX` holds the music driver (record 0) and the bank it plays (record 1),
a library of instruments and one song. It is the driver of *Secret*'s title
music, in a later build that divides the song's tempo by 84 to time its notes
(the song's tempo 2D00h gives 137 units a tick; its tracks last 3973 ticks).
The layout is in [later-sound.md](later-sound.md); `decode_music_bank`
reads the bank.

## The user's changes to the original (2026-12-02)

Departures the user chose after the cluebook audit, each in
[DEVIATIONS.md](../DEVIATIONS.md). The scripts' bytes stay the original's:
OpenGoldBox reads the changed operands where each script loads
(`mend_gateway_scripts`), and changes the item records as their lists load
(`mend_gateway_items`).

- The Elven Long Sword +2 vs Undead from Ascore's mirror-room pit strikes
  the undead as a +2 (1 better to hit, 1 more damage) and anything else as
  the +1 its record holds.
- Ascore's Zhentarim magic-user's AC 4 Bracers give AC 4, not the
  original's AC 6.
- Ascore's trapped chest is disarmed when its roll of 0 to 100 comes under
  the member's Open Locks; at or above it the trap springs. A member
  without the skill always springs it.
- At Loudwater, once all six patrols are beaten, Vaalgamon's main force is
  counted as none left: at the bridge he sneers, rides away, no one stays
  to fight, and Rishpal surrenders. Before that his force and manticores
  are counted as the original counts them.
- A rest interrupted by scrags at Purple Rocks is a fight with the two or
  three scrags it shows.
- The Garden Society man in Neverwinter gives a Long Bow +1, and Luskan's
  fortress's tribute is a Light Crossbow +1, where the original gave 20
  arrows +1 each, which OpenGoldBox has no use for.

## Bugs

OpenGoldBox's own bugs found in *Gateway* and fixed (the original's are in
[ORIGINAL-RULES.md](../ORIGINAL-RULES.md), Bugs):

| Bug | Fixed |
|---|---|
| The effects *Gateway* numbers as *Curse* does were all played by *Curse*'s rules, where nine of them differ: the shambling mound's engulfing, the owlbear's hug and squeeze, a held creature's casting, the petrifying gaze's reach, the giant slug's acid, the hits poison and paralysis ride, holy water against the mummy and the fight's start (2026-11-15) | Each by *Gateway*'s own rules ([ORIGINAL-RULES.md](../ORIGINAL-RULES.md), *Gateway*'s alike-numbered effects) |
| *Gateway*'s own effects (126, 148 to 159 and 161) did nothing: its stirges, squids and harpies only struck, and its black dragon never surrendered (2026-11-15) | They play ([ORIGINAL-RULES.md](../ORIGINAL-RULES.md), *Gateway*'s own effects) |
| FIND ITEM and DESTROY ITEMS read only the item type: any type 70 item counted as Lhyssich's meteorite ore, and bringing it took every type 70 item the party carried (2026-12-02) | They match the name words too, and DESTROY ITEMS takes the first match (Items, shops and treasure) |
| Plain items were named by *Pool of Radiance*'s type names: shops sold "Item type 101", "Item type 86" (2026-12-02) | Named by *Gateway*'s words (Items, shops and treasure) |
| Shops ignored the price level in cell 7F6Dh and sold items worth nothing for nothing; lists showed in file order (2026-12-02) | Priced and ordered as the original (Items, shops and treasure) |
| Gems and jewelry could never be appraised or sold (2026-12-02) | Shops and temples appraise (Items, shops and treasure) |
| Boulders and manticore spines were left as loot (2026-12-02) | Never left (Items, shops and treasure) |
| Three effects *Gateway* shares with *Pool of Radiance* went by *Curse*'s numbers and did nothing: the wild boar never fought on after falling (99), the Ascorian mummy took poison and paralysis (111) and holy water hurt the undead no more than water (117); the efreeti's 1 less fire a die (113) was not read (2026-12-02) | The boar gets back up for 1d4+1 rounds, the mummy shrugs off poison, paralysis and stinking clouds, holy water burns the undead for 1d6+1 and fire harms the efreeti 1 less a die, never below 1 a die |
| A ranger struck harder only creatures of type 1 named as giants (an ogre or troll), not *Gateway*'s fire and hill giants, ettin, scrag or stone golem (2026-12-02) | The creatures its record's byte 331 flags (bit 8), near or far, as its EffRangerDamageBonus |
| The hell hound's breath was fire and breath, so proof against breath turned it aside (2026-12-02) | Fire alone, as its EffBreatheFireAdjacent |
| Lightning Bolt ran *Pool of Radiance*'s bolt of 8 squares, reaching 4 squares and 1 a level, in every game (2026-11-15) | *Gateway*'s: 7 squares, reaching 4 and 1 a level ([ORIGINAL-RULES.md](../ORIGINAL-RULES.md), Lightning Bolt by game) |

## The vault

The scripts open the vault by setting 4CFCh to 1 before a COMBAT with no
monsters, as *Secret*'s do. Its menu is the original's own (`vault.pas`,
PoolVault; the user, 2026-12-02: vaults only as the originals have them),
in `game_vault.cpp`:

- **Deposit**, the original's character sheet, lists the kinds of coin the
  party carries and each member's items; a kind of coin is left whole, an
  item put away first.
- **Withdraw**, offered once the vault holds something, lists its money by
  kind and its items; a kind comes back whole, and an item goes to the
  member chosen.
- **Vault**, offered while a member carries an item, leaves one.
- **Pool**, offered while the party has money, puts it all in the vault.
- **Share**, offered while the vault has money, gives it all back: the
  original divides it among the members, whose money is here the party's
  one purse.
- **Exit** keeps the vault, clears 4CFCh and lets the script go on.

The original asks how many coins to leave or take; here all of a kind moves
(DEVIATIONS.md, "The vault's menu"). The vault is kept with each saved game,
as the original copies its `vault.<letter>` in and out of `vault.dat` when a
game is loaded and saved (`saveload.pas`, SyncVault), in the save.
`opengold_gold_box_games_tests` (`realms_vaults_open_their_originals_menus`)
opens it from its door in the scripts.
