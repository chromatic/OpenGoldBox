# Secret of the Silver Blades: how its files differ

*Secret of the Silver Blades* (1990) runs on the engine *Curse of the Azure
Bonds* grew. This page records what its files change, as the census
(`opengold_census`, [GAMES.md](../GAMES.md)) reads them. The facts come from the
reconstructed source of the DOS release 1.3 and from the files themselves; the
wording is our own.

Since 2026-11-13 every file decodes, the title music in `SOUND.DAX` too (below).

## The files

| Files | What they hold | Change from *Curse* |
|---|---|---|
| `GEO1`–`GEO3` | 17 maps | None |
| `ECL1`–`ECL3` | 22 scripts | One new command (below) |
| `MON1CHA` | 70 creatures, one file for every disk | A new record of 439 bytes (below) |
| `MON1ITM`, `ITEM1`–`ITEM3` | Creatures' items, item lists | 63 bytes an item; the name bytes are scratch (below) |
| `MON1SPC` | Creatures' effects | None: 9 bytes an effect |
| `ITEMS` | Item types | None |
| `PIC1`–`PIC5`, `BIGPIC1`–`3`, `SKY`, `TITLE` | Pictures | None |
| `CHEAD`, `CBODY`, `CPIC1`, `COMSPR`, `DUNGCOM` | Combat icons and tiles | None |
| `SPRIT1` | Monsters seen at a distance | None |
| `8X8D1`–`8X8D3`, `WALLDEF1`–`WALLDEF3` | Each disk's wall tiles and walls | Walls use the tiles of the sets loaded beside them (below) |
| `8X8D5` | The font (201), alone | The font moved from `8X8D1`; its bytes are *Curse*'s |
| `START.EXE` | Item and spell names, and the sound effects | 123 item words; the effects' songs play notes (below) |
| `SOUND.DAX` | The title music: a driver program (1) and its bank of instruments and song (2) | New file (below) |

## Scripts

Scripts load and run as in *Curse*: at 8000h, to 9DFFh, with the same zones of
cells. A new game starts with script 17 on disk 2. One command is new:

| Code | Command | Operands |
|---|---|---|
| 41h | AWARD EXPERIENCE | 2 |

AWARD EXPERIENCE gives its second operand in experience to the whole party
when its first is not 0, else to the selected character, saying so. The
amount is a whole 16-bit word, as the original's EclAwardExperience reads it
(a staff piece's 10,000, the giants' 30,000 and 60,000); each
member's share is divided among its classes, and only members in play gain
it. PROTECTION (3Ch) does nothing in *Secret*.

Each script a NEW ECL loads starts with its map's own cells cleared, 4C00h to
4C1Fh and 7F79h to 7F82h, as the original's EclInit clears them in *Curse*
and *Gateway* too (*Pool of Radiance*'s are 4A00h to 4A1Fh). The Castle
Entrance's levers (4C04h and 4C05h) are gone in the Sanctum, where 4C05h at 1
marks its Brass door open. Until 2026-11-14 OpenGoldBox cleared *Pool of
Radiance*'s 4A00h to 4A1Fh for every game but *Gateway*; each game now clears
its own (*Pools of Darkness* and *Treasures* 97h to C8h, their area's state),
and a loaded game keeps them, as the original skips the clearing on its first
start after a load.

One slip in the original's scripts is mended where the script loads, with
its bytes unchanged: mine level 2's two trapped-chest rooms (ECL2:49 8869h
and 88B1h) test their chest's flag in the scratch cell 7F79h, where the
original wrote the test's result back into the flag cell and cleared the
level's other flags with it (the user, 2026-12-01).

Only the Ring of Tyr opens Vala's cage in the Lizard King's throne room on
mine level 6 (ECL2:50), as the cluebook has it; the original's script frees
her as soon as the king's fight is won and never asks for the ring, Derf's
gift (cell 4C85h at 1). Without the ring the king's fight is fought and won
as a plain fight ends (898Ch), and his treasure taken; on a return the
cage's force pushes the party back in the words of Oswulf's tomb (8FE3h)
until it has the ring, and with the ring the room skips the fight and frees
her (868Eh). The host's reply to the room's SETUP MONSTER and the king's
TREASURE sends the script on there (the user, 2026-12-01; DEVIATIONS.md).

CALL's engine routines moved: the view's redraw is 2DCBh and the sound B203h
(*Curse*'s addresses less 7FFFh are compared, as there), the wall ahead and the
step forward keep *Curse*'s, and the duels are gone.

## Creatures

The record grew from 422 to 439 bytes. A character now knows up to 117 spells,
holds 75 memorized ones and has spell slots for seven spell levels; there are
seven classes (no monks), and type flags and a magic resistance take the
place of the type. Byte offsets:

| Offset | Field |
|---|---|
| 0 | Name: a length byte and up to 15 letters |
| 16–27 | Six abilities, each a permanent and a current score |
| 28, 29 | Exceptional Strength: current, permanent |
| 30–104 | Memorized spells, one a slot; bit 7 while still being memorized |
| 105 | Hours of rest before memorizing finishes |
| 106 | THAC0, as 60 minus the value |
| 107, 108 | Race, class |
| 109 | A paladin's Cure Disease uses left |
| 110 | Age (two bytes) |
| 112 | Maximum hit points |
| 113–229 | Known spells |
| 230, 231 | Attack level, icon size |
| 232–236 | Five saving throws |
| 237 | Movement |
| 238–241 | Highest level, level at the change of class, drained levels, drained hit points |
| 242 | Undead level, as in *Curse* (0 for every creature in `MON1CHA`) |
| 243–250 | Thief skills |
| 255 | NPC flag |
| 257 | The class a dual-class character left |
| 259–272 | Coins: copper, silver, electrum, gold, platinum, gems, jewelry (two bytes each) |
| 273–279 | Levels: cleric, druid, fighter, paladin, ranger, magic-user, thief |
| 280–286 | The same levels before the change of class |
| 287, 288 | Gender, alignment |
| 289, 290 | Attacks per two rounds, first and second attack |
| 291–296 | Their dice: two counts, two sides, two modifiers |
| 297 | Armor Class, as 60 minus the value |
| 298 | Whether Strength adds to hits and damage |
| 299 | Combat icon |
| 300 | Experience (four bytes) |
| 304, 305 | Class mask, hit points rolled |
| 306–333 | Spell slots: cleric, druid, unused and magic-user lists, levels 1 to 7 |
| 334 | Experience for defeating it (two bytes), then 336 experience per hit point |
| 339–342 | Portrait head and body, order, size |
| 343–348 | Combat icon colors |
| 349, 350 | Creature type flags, target flags |
| 352 | Number of items |
| 409–412 | Hands in use, saving throw bonus, encumbrance (two bytes) |
| 421 | Magic resistance |
| 422–425 | Status, in play, hostile, quick fight |
| 426–438 | Current THAC0, front and rear Armor Class, attacks, their dice, hit points and movement |

The other bytes hold pointers and the running game's bookkeeping.
`secret::decode_creature` reads the record into the fields every game's
records share (`por::CharacterRecord`), the cleric, druid and magic-user slots
of spell levels 1 to 5 among them.

## Items

An item's name is built from its three name words each time it is shown, so
the 41 name bytes at the start of an item hold whatever was last built there,
often not a name. OpenGoldBox reads the games after *Pool of Radiance* without
them (`decode_items(bytes, game)`). `START.EXE` holds 123 name words, not 255.

### What readied items do (2026-11-30)

An item's special byte (its third effect byte) from 80h says what it does
while readied (`viewchar.pas`, ToggleItemEffect). 80h lays the effect its
second byte names (`granted_effect`); the cluebook's items play as the
original has them (ORIGINAL-RULES.md, *Secret*'s combat):

- Gauntlets of Ogre Power (83h): Strength 18/00 in fights; the Girdle of
  Giant Strength (85h, second byte 5): 23 (`abilities_with_items`), in
  fights, checks and on the sheet.
  `opengold_original_combat_tests` readies them.
- Boots of Speed (its effect 74): twice the movement, and both Armor
  Classes 2 better as a blow is weighed (`EffBootsOfSpeed`).
  `opengold_original_combat_tests` strikes one in them.
- Ring of Fire Resistance (61): the kit's ring, the fight's 661
  (`EffRingFireRes`). `opengold_original_combat_tests` burns its wearer.
- Scroll of Protection from Dragon Breath (spell 95): readable out of a
  fight; its protection lasts 12 minutes and into the next fight.
  `opengold_original_creation_tests` reads it before one.
- Stone of Good Luck (78): 1 better on every saving throw, a trap's or a
  script's too. `opengold_original_creation_tests` saves against a trap
  with it.
- Periapt of Health (76, the fight's 476): its wearer takes no disease,
  from Cause Disease or Harm (the user, 2026-12-01; DEVIATIONS.md). The
  original's handler for 76 is empty, so its periapt does nothing.
  `opengold_original_combat_tests` casts both at a wearer.

Not yet: the Ring of Wizardry (81h), which doubles a magic-user's
fifth-level spells while readied.

### Random treasure

A TREASURE whose item code is 80h + n gives n items rolled on *Secret*'s own
tables (`eclvm.pas` EclTreasure, `money.pas` GenerateRandomItem), built with
its own item types and named by its own words (`random_treasure.cpp`). A d100
picks the kind: 1–31 a weapon (a second d100: 1–20 a hammer, mace, flail,
quarterstaff or staff sling; 21–44 darts, quarrels or arrows; 45–60 a javelin,
a bow, a sling or a quarterstaff; 61–100 three times in four a sword, else an
axe, dagger, morning star, pick, spear or halberd), 32–62 a magic-user's
scroll, 63–70 a cleric's scroll, 71–80 a shield, 81–85 a Ring of Protection
+1, 86–95 armor, 96–100 Bracers AC 6, a potion (extra healing, healing, speed
or invisibility), a Wand of Magic Missiles or a Potion of Giant Strength. A
weapon or armor is +1 (d10 1–6), +2 (7–9) or +3 (10), worth 1,000 gp a plus
(more for shields and mail, 50 for missiles); a javelin is one of Lightning on
a d5 of 5. A scroll holds d3 spells, each of a random level (magic-user 1–7,
cleric 1–6), worth 150 gp a level. A weapon or armor hides its plus until
identified, a potion what it is and a magic-user's scroll its number of
spells; a cleric's scroll is known at once. Arrows and quarrels are rolled
again (there is no ammunition). Before 2026-11-30 these treasures rolled
*Curse*'s table in *Pool of Radiance*'s item types and named the items by
*Pool*'s types.

## Walls

The original draws every wall from one space of symbols: the 45 shared ones,
then 70 for each of the three wall slots. A slot's definitions name symbols in
that space, shifted by 70 for each slot past the first. *Secret*'s walls also
name the tiles of the slots loaded beside their own: map 32's LOAD PIECES 7
and nothing else, for one, leaves slot 3 empty, yet set 7's second block draws
some of its pieces from slot 3. OpenGoldBox draws every game's walls this way
(`load_wall_art`): the three slots' tiles go into one space, empty slots
blank, and each slot's walls are read with its shift. The census decodes each
set alone, with the slots it does not fill left blank. LOAD PIECES leaves a
second or third slot of 127 empty, as of 255.

## Modify Character

The party menu's Modify changes a new character's scores, Hit Points and
name while its experience is still creation's 200,000 (100,000 or 66,667 for
each class of a multi-class character), or none (`chargen.pas`,
`ModifyCharacterMenu`). Its Hit Points are *Curse*'s limits with each class's
own Constitution bonus, a fighter or paladin past its Hit Dice gaining 2 a
level. OpenGoldBox's party screen offers it so
([ORIGINAL-RULES.md](../ORIGINAL-RULES.md#modify-character)).

## Bringing a Curse party across

*Secret* "will accept characters which were created and played in *Curse of
the Azure Bonds*" (Manual, Transferring Characters; its From Where menu's
CURSE "adds a character that last adventured in *Curse of the Azure
Bonds*"; the Quick Reference Card has the player remove them from their
*Curse* party and copy the save files over). When this was built
(2026-11-24) no reconstructed source of *Secret* was at hand, so what the
import does is OpenGoldBox's, built from the other games'. A reconstruction is
now in `~/GoldBox/original_src/secret-of-the-silver-blades`, and the import has
not yet been checked against it:

- **The character** comes as *Curse* brings in a *Pool of Radiance* one
  (`CampaignParty::bring_across`, `imported_draft`): its scores within
  *Secret*'s limits (*Curse*'s), its levels, Hit Points, age, experience and
  drained levels, and its magic-user spells but Animate Dead, under
  *Secret*'s own tables.
- **Its items** come readied as they were. Both games keep an item in the same
  63-byte record (`decode_items`), but *Secret* numbers its item types and
  name words as *Pool of Radiance* does, not as *Curse* (its long sword is
  type 18, *Curse*'s 36). The manual gives no table between them, and none
  like the one *Treasures*' `GAME.EXE` keeps for *Gateway*'s types was found
  in *Secret*'s `START.EXE` or `GAME.OVR`, so `curse_items_for_secret` renumbers an item by its name:
  each word becomes *Secret*'s word of the same letters, and its type the
  type of a *Secret* item of those words in *Secret*'s own item lists
  (`ITEM1` to `ITEM3`, `MON1ITM`), or else, for arms and armor, which both
  games name by the word of their type's number, *Secret*'s type of that word.
  A *Curse* long sword +1, plate mail and wand of fireballs arrive as
  *Secret*'s types 18, 36 and 52. An item left without a word or a type stays
  behind.
- **Its money**: each character brings its share of all the save's coins,
  the party's purse divided evenly among its player characters, as the Krynn
  games' imports do; a *Secret* character's record keeps all seven coins,
  and a new one brings none (Manual, Viewing Characters).
- A winning party's permanent NPC comes in an NPC position
  ([SAVES.md](../SAVES.md#the-winning-party)).

The party screen's *Add from Curse* offers them (`opengold_winner_bank_tests`,
`opengold_godot_secret_from_curse`).

## The opening

A new game runs script 17 of disk 2, which has no map: over picture 119 (the
valley, `BIGPIC2`) it tells the party's dream of the valley, the town, the
mine, the glacier with its castle and the well, then sets the disk cell
(7F12h) to 1 and runs NEW ECL 16. Script 16, on disk 1, loads map 16 with wall
set 21: New Verdigris, where the party lies at (3,3) facing south. Script
numbers are unique across the disks, as in *Curse*, so a script's disk is the
`ECLn.DAX` that holds it.

There Priam, the mayor, welcomes the party, gives it what the town could
gather (TREASURE: item list 18 of `ITEM1.DAX`, twelve items such as plate
mail +1 and a Wand of Ice Storm, of which the party finds eleven, its 30
Arrows +1 left out as there is no ammunition, and 20 gems), and tells it of
his house, the Black Circle and the teleporter to the Well of Knowledge.

`load_campaign(folder, GoldBoxGame::secret_of_the_silver_blades)` plays it
with *Curse*'s loader (`campaign_session.cpp`), which differs only in the
opening, in having no wilderness, and in reading the one sprite, combat icon
and creature file for every disk. *Secret* has no portrait files for its
scripts.

## Earned town opening (2026-11-18)

`opengold_secret_earned_opening` uses creation's actual 200,000 XP per
single-class PC, starting money and no granted equipment. Priam's real gift
supplies the first magic arms, armor and ice-storm wand. The party sells its
unused leather and scale magic armor for 400/412 gp, then buys at the
armory banded mail for the four members without armor, a broad sword, a mace
and six mirrors. The armory (`ITEM1` list 16) sells leather armor, banded
mail, a shield, long and short bows, a sling and a staff sling, a mace, a
quarterstaff, darts, a broad sword, a silver necklace, a mirror and a cute
yellow canary (its arrows are left out: there is no ammunition); it has no
plate.

*Secret* numbers its item types as *Champions of Krynn* does, not as *Pool
of Radiance*: its leather armor is type 31, where *Pool*'s 31 is a spear, and
its canary 54, *Pool*'s scale armor. Every item, magic or not, is therefore
named by *Secret*'s own words, in its shops, its treasure and its monsters'
gear (`renumbers_item_types`), as *Death Knights*, *Treasures* and *Pools of
Darkness* already were. Before 2026-11-30 the armory showed *Pool*'s names
(spear, partisan, scale armor), and the route's "scale armor" bought canaries.

The armory is entered from `(14,7)` north. Physical visits step in from
outside: its script ejects the party when the service ends. Marcus's corridor
is blocked until Black Circle hostility (`4C4D`) is established. Use the
mayor's portal `(3,0)`, resolve the fixed confrontation at Well `(4,1)` and
return through `(1,1)`. This requires no dragon or mine quest. Back in town,
enter the guarded shop from `(13,11)` east, choose Stay and refuse to leave;
win the guards, then approach Marcus from `(15,11)` north. His actual symbol
trap and pet battle run, setting `4C2D` to 255.

Gond's temple is entered from `(10,8)` south. Its free temple actions restore
casualties; original Heal leaves 1d4 HP missing, so normal Fix/cures/rest in
Priam's house finish recovery. The fresh ten-beat diagnostic wins four battles
without defeats or deaths and saves all six at full HP with mirrors and
221,182 XP each. Haste is not in this new mage's book; the opening uses
actual known spells. No injected rewards, gear, healing, flags or positions
are used. The fresh registered opening passes in 9.53s; all eight affected
integrated checks pass with no skips, including the separate legacy ending
and earned Curse ending. The normal save loader also round-trips the earned
checkpoint byte-identically. This opening does not certify Secret's later
quests or ending. See
[PLAYABILITY](../PLAYABILITY.md) for current traces and delivery.

## Earned Well dragon (2026-11-18)

The next earned milestone, `opengold_secret_earned_well`, keeps the actual
starting party and all town-opening actions. At Priam's house the clerics
memorize and cast Resist Fire on all six members, then Bless and Prayer.
Use the mayor's actual portal, approach the Well from `(7,6)` south and
step into its event once. The ancient dragon starts its actual fight with 88 HP. Its actual death sets `4C63=255` and makes the Well safe.
Declining the gem request pushes the party back to `(7,6)`; the route must
not repeatedly try to remain inside the completed event.

The party uses the real return portal, Gond's services and normal camp
recovery. A fresh seventeen-beat diagnostic wins nine battles with zero
retained defeats, ending with all six alive at full HP and 234,012 XP each
in town. No advancement, money, equipment, healing, flags, time or positions
are injected. The fresh registered milestone passes in 15.62s; seven affected
checks pass with no skips. The normal loader reencodes the earned save
byte-identically. This milestone does not certify the later ruins, mines or ending.

## Earned Eldamar amulet (2026-11-18)

`opengold_secret_earned_eldamar` continues the earned opening and Well route.
At the free training hall, approached from `(7,7)` north, only the eligible
ranger and two clerics advance to level 9. Leave by the actual east gate and
walk the ruins' scripted passages toward the Old Red Dragon's lair. These
rooms share map 32; the passages, rather than arbitrary relocation, advance
their sector cell `4C4B`.

Before the lair, normal camp prepares fire wards and known attack/cure spells.
Approach `(0,3)` north, step forward and Attack. Victory earns Eldamar's amulet
(`4C53=255`); collect the visible unidentified cloak, ring, plate armor and
long sword as equipment. The actual lair gateway returns to the safe Well,
where normal rest/cures finish recovery before saving at `(1,1)` without
entering the town portal. The fresh 45-beat replay wins twelve battles with
zero retained defeats and all six at full HP, 238,054 XP each. The fresh
registered milestone passes in 17.75s and all eight affected checks pass
with no skips; the normal loader round-trips the earned save byte-identically.
Headquarters, mines and the final ending remain separate completion gaps.

## Earned Black Circle headquarters (2026-11-18)

`opengold_secret_earned_headquarters` continues the earned amulet route through
actual ruins passages, the captain, door guards, commander and office. The
commanders' rewards permit a normal free-hall mage advancement to level 10.
The office's real portal opens the Well return gateway at `(14,14)`. Activate
an already-occupied gateway explicitly after resting; when walking across the
Well, decline other portals until reaching the intended destination.

Use normal movement in the headquarters and Look at `(8,4)` to search with
the actual key, then open the corridor and bash the locked door from `(8,7)`.
A step in Search mode takes ten minutes, not one, and exhausts short protections.
Memorize fire wards at the safe Well, then cast them with Bless and Prayer
past the door at `(8,8)`. The entrance confrontation ends near `(1,13)`;
`(7,9)` is already the next practice-room fight. Stop separately at those
places and at the later guarded room `(9,15)`, returning through cleared
passages and actual gateways for Gond's temple recovery and normal camp rest.
The six characters can then approach the pool and Inner Sanctum with their
real equipment and replenished spells.

The actual Sanctum victory sets `4C98=255`, awards its quest XP and opens its
return gateway. Recover at town afterward. A fresh diagnostic has completed
all 124 final beats with 36 victories and zero retained defeats, ending with
all six alive at full HP at the safe Well. It collects and pays to identify
the real girdle, bracers and lightning wand, then readies them before saving.
The fresh registered milestone passes in 113.61s; all nine affected integrated
checks pass with no skips. The normal loader reencodes the earned save
byte-identically. No advancement,
rewards, healing, flags, time, positions or outcomes are injected. This is
headquarters completion, not the remaining mines or final campaign ending.

## Earned Ring of Tyr and first staff piece (2026-11-18)

`opengold_secret_earned_first_staff` continues the earned headquarters campaign
through the real ruins and mine entrance. It defeats the minotaurs and talks
to Derf Strongarm for the Ring of Tyr quest (`4C85=1`). Derf shoos the party
south after the conversation. Leave through the outer temple aisle `(11,11)`
before approaching the exit `(8,0)`; the shorter geometric path reenters his
chamber and repeats the conversation without progress.

The actual wheel lift takes the party to level 1, whose established passage
plan is now walked throughout. Searching the dead adventurer finds the first
Staff of Oswulf piece (`4C84 & 1`) through Tyr's Ring. The earned continuation
finishes with all six at full HP on map 48/script 49, at `(1,1)`. No experience,
money, equipment, healing, flags, time, positions or outcomes are injected.

The mine save exposed a missing shared-map relationship. The lift loader
`ECL2:48` loads map 48 at 826Eh, then enters scripts 49/50 at 819Ah/81A8h
without another LOAD FILES. Both scripts retain that geometry. Core now records
those actual aliases so ordinary mine saves reload; the prior loader rejected
the earned checkpoint with a district/script disagreement. The normal loader
now reencodes it byte-identically, and both mine-script save regressions pass.
The save format/history and rules outcomes are unchanged. The fresh 219-beat
registered route wins 42 battles without retained defeats and passes in
145.62s. All seventeen affected checks pass with no skips, including the
separate legacy full ending (403.21s). Other staff pieces and an earned
campaign ending remain separate completion gaps.

## Earned restored Staff of Oswulf (2026-11-18)

`opengold_secret_earned_staff` continues from the first piece through the
actual lift, mine passages and searches on levels 2–8. All eight earned
piece bits (`4C84=255`) allow Derf to restore the staff (`4C86=1`). The
existing passage plan's necessary searches are preserved; every move and
quest interaction is played without relocating the party or injecting rewards.

The route recruits Vala through her actual join dialogue. The milestone still
requires six PCs with their earned XP and mirrors, and checks the health of
all party members; the NPC retains her original level and XP. Counting her as
a seventh PC incorrectly rejected the first successful quest replay. The
corrected validator preserves the companion rather than dismissing her.

The earned continuation wins thirty battles with zero retained defeats and
finishes with all six PCs and Vala at full HP in the temple, map 50/script 52
at `(14,3)`. The normal loader reencodes that seven-member save byte-identically.
An actual deeper-mine checkpoint on map 48/script 50 also round-trips identically,
exercising the corrected shared-map metadata during real play. The fresh
993-beat registered route wins 72 battles without retained defeats and passes
in 168.70s. All ten affected integrated checks pass with no skips. The lower
mine, crevasses, castle and final campaign ending
remain separate completion gaps.

## Earned campaign ending (2026-11-18)

`opengold_secret_earned_ending` extends the earned staff route through the
Dungeon, both crevasses, Oswulf, the castle and the soul gem. Its invariant
rejects injected experience, money, equipment, healing, quest flags, time,
positions and forced combat outcomes. The complete fresh registered test
passes in 584.75s: 168 battle victories, zero retained defeats, actual ending
shown and a byte-identical winning-save roundtrip.

The eastern crevasses reuse local coordinates on two sides (`4C6B`). The
teleporter guardian event is active on side 0. The route walks the actual
passages to that side, fights the three remorhaz, returns through the Well
and uses town's real temple and training hall. Original advancement caps XP
one point below the following threshold; a later earned camp battle enables
another hall visit for the next caster levels. No training reward is granted.

The finale uses the available Invisibility, 10' Radius, Haste, Mirror Image
and Globe of Invulnerability. It prepares cures and Raise Dead at the Well,
then follows cleared corridors without camping in the hostile castle. Its
healing sequence wakes unconscious members first, allowing a fallen cleric
to contribute its unspent spells. Camp and whole-event reloads restore the
battle counters together with their actual saved party/session; discarded
attempts remain visible in the diagnostic phase totals.

A victory over the Dreadlord may leave the mage as sole survivor. The route
uses script 99's eastern exit, selects the conscious mage at the key doors,
and carries the fallen through the cleared corridor and Well to Gond. The
actual temple raises and heals all six companions, including Vala. They
prepare again and return through the cleared rooms. A second memorized Haste
is cast after finding the soul chamber's secret door, before the final fight.

The fresh earned campaign finishes at beat 3069 with `4CD9=1` and the
actual winning event shown. All six PCs and Vala remain in the party, with
several PCs standing. No retained battle defeat accompanies this win.
The normal seven-member winning save reencodes byte-identically. Fresh whole
route results and integrated checks are recorded in [PLAYABILITY.md](../PLAYABILITY.md).

Since 2026-11-21 this ending plays with Original movement on, the default
([ORIGINAL-RULES.md](../ORIGINAL-RULES.md), Movement). Under it the clerics
spent their last spells curing the party after the last red dragons' guard
post, and the Black Circle's charge after the cloud giants' rear guard held
and killed the party in every play tried (each of the event's 20 reloads,
with five other dice, and with the full Globe of Invulnerability and Prayer
added). The party now camps past that guard post, at 10,15: it Fixes and
rests a night for its spells, as the cluebook says the crevasses mostly
allow, and then wins Oswulf's chained battles on the event's first play. A
camp nearer the castle draws its guards. The fresh registered test passes in
480s: 155 battle victories, no retained defeat, the actual ending shown.

## The script host

What *Secret*'s scripts need beyond *Curse*'s (found by walking every map):

- **AWARD EXPERIENCE** (41h): its second operand to every member in play, or
  with a first operand of 0 to the selected character alone; each member's
  share is divided among its classes, with no bonus for its prime scores.
- **ADD NPC** names a record of the one creature file, whatever the disk; a
  party already eight strong takes no one, as the original's
  AddCreatureToParty adds no one. The NPC joins as its record stands, with
  the record's experience and current Hit Points: Vala with her 1,500,300
  experience, Sir Deric hurt, at 18 of his 70 Hit Points.
- **ECL CLOCK** passes its amount of its clock unit, as *Curse*'s: an
  afternoon's talk of the town's past, 6 hours (ECL1:16 979Ch). Until
  2026-12-03 it passed 36 seconds.
- **DAMAGE**: bit 10h of the first operand hurts a member who saves as much
  as one who fails (the whole party's D0h form).
- **ROB** takes the money as in *Pool of Radiance* and, as *Curse*'s, the
  items: each, readied or not, at the third operand's chance, 50 less for one
  heavier than 24 coins and 90 less above 255, by its own weight (the user,
  2026-12-01; DEVIATIONS.md). Only Sargatha's scroll, signed unread
  (ECL3:96 8549h), asks for items: half of everyone's light ones go, with
  30% of the money. The sphinxes' tithes and the mines' tolls take money
  alone, and the storm giants' false map (ECL3:97 864Eh) all of one member's
  share.
- **CHECK PARTY** asks whether a race is in the party (by *Secret*'s race
  numbers: elf 1, half-elf 2, dwarf 3, gnome 4, halfling 5, human 6), and for
  Charisma and class levels (the lowest and highest of those at least the
  second operand, and the average of all).
- **SPELL** only asks who has a spell memorized (the Headquarters asks for a
  cleric's, 41, or a magic-user's, 46, Dispel Magic): it gives the spell's
  place in that member's spells, or 255 for no one, and the member, and
  casts nothing, as the original's EclSpell. When the player casts it, the
  script clears that place in the member's spells (SAVE TABLE to 7C1Bh and
  on), which spends that one spell.
- **The current character's record** serves, beyond *Pool of Radiance*'s
  cells, those of its own SpecialReadZ1 that the scripts read: Charisma
  (7C19h, a parley's odds in the mines), the maximum Hit Points (7C76h, which
  Derf heals everyone to after the staff) and the ranger level (7CD0h, the
  crevasses' trail). Its thief skills are its own eight in Secret's order,
  from Pick Pockets at 7CA5h, so 7CA7h, which the trapped chests, the mine's
  trapdoor and the castle's traps roll against, is Find/Remove Traps (and so
  is CHECK PARTY's A7h), not Open Locks. Its status (7D00h) takes the
  original's numbers: okay 1, dead 3, unconscious 5, turned to stone 7, and
  0 for a slot with no one, so a test of okay (1), as an illusion's, tells a
  fallen member apart, and loops over the party skip only empty slots. A
  script's write of okay makes the member okay and in play, raising the dead
  and the stoned (its SpecialWriteZ1): Derf's healing after the staff
  brings every member back whole. 7C9Eh, *Pool of Radiance*'s cell for the
  save against spells, holds the member's own save against spells (the
  record's number, before the effects a fight's roll adds): the Dungeon's
  illusions (the tortured prisoner, the weeping image) and the
  Headquarters' illusion (ECL1:34) let each member up roll 0 to 20, and the
  first to roll the save or more sees through. The original never fills the
  cell, so its first member up always saw through (the user, 2026-12-01;
  DEVIATIONS.md).
- **The play level** (4CF4h, the camp's Novice 0 to Champion 4) is Veteran,
  2, a new game's level in the original (its GameInit) and the original's
  own play, which the original rules play. The maps' scripts read it for the
  odds of a rest being interrupted (the Well's are 20 + 5 x the level) and of
  fleeing. It is set as each event starts, so an older save reads it too.
- The colour-selector cells C059h and C05Fh (and C05Ah, which the original
  ignores) are stored with no effect yet.

## Area names

As in *Curse*, the game shows no area's name, and the exploration screen
names each map as the cluebook's maps and the scripts' words do. Area 0, the
vision, which has no map, shows the game's title. The mine's wheel lift
(script 48) plays levels 1 to 4 with script 49 and 5 to 8 with script 50, both
on map 48, and levels 9 and 10 and the way to the temple with script 51 on
map 49, so both maps are the Mines of Verdigris.

| Map | Name | Map | Name |
|---|---|---|---|
| 16 | New Verdigris | 66 | Dungeon, levels 2 and 1 |
| 32 | Ruins of Old Verdigris | 68 | Drider Base |
| 33 | Well of Knowledge | 80 | Western Crevasses |
| 34 | Black Circle Headquarters | 81 | Frost Giant Village |
| 48, 49 | Mines of Verdigris | 82 | Eastern Crevasses |
| 50 | Temple of Tyr | 96 | Castle Entrance |
| 64 | Dungeon, levels 10 to 7 | 97 | Middle Level of the Castle |
| 65 | Dungeon, levels 6 to 3 | 98 | Dreadlord's Sanctum |

## The vault

New Verdigris's vault keepers (ECL1:16 8D74h) set cell 4CFC to 1 and run a
COMBAT with no monsters, which opens the original's vault (`vault.pas`,
PoolVault). OpenGoldBox opens the original's menu there
(`VaultService::open_vault`, `game_vault.cpp`; the user, 2026-12-02: vaults
only as the originals have them):

- **View** lists the kinds of coin the party carries and each member's
  items: a kind of coin is left whole, an item put away first. The
  original's View is the character sheet, whose money it leaves and whose
  item menu offers Deposit in place of Drop. A cursed item stays with its
  owner.
- **Take**, offered once the vault holds something, lists its money by kind
  and its items; a kind of coin comes back whole, and an item goes to the
  member chosen.
- **Pool** puts all the party's money in the vault, every kind of coin.
- **Exit** writes the vault back, clears 4CFC and lets the script go on.

The original asks how many coins to leave or take; here all of a kind moves
(DEVIATIONS.md, "The vault's menu"). *Gateway*'s vault has its own menu
([gateway.md](gateway.md), The vault); *Pools of Darkness*' and
*Treasures*' have the later one ([death-knights.md](death-knights.md), The
vault).

The vault holds any number of items, as the original's list does. It is
kept as the original keeps it (the user, 2026-12-02: vaults only as the
originals have them; no setting): one vault for all of Secret's saved games,
written as the party leaves it (the original's one `vault.dat` in its save
folder), in OpenGoldBox's own file `vaults/SECRET.vault` in the user's
folder, never the original's file; a saved game holds none. *Gateway*,
*Pools of Darkness* and *Treasures* open their vaults the same way (their
cells 4CFC, 31h and 31h); their originals keep a vault with each saved game
(*Gateway*'s `vault.<letter>`, copied in and out as a game is loaded and
saved; the others' `vault<letter>.dat`), and so does OpenGoldBox, in the save.
`opengold_gold_box_games_tests` finds each game's vault door in its scripts,
plays Secret's vault from two saved games, and opens *Gateway*'s, *Pools of
Darkness*' and *Treasures*' from their doors with their originals' menus.

## The temple

New Verdigris's Temple of Gond heals the town's champions for nothing: its
HealMenu takes no money, so every service costs 0.

## The Hall of Training

New Verdigris's Hall of Training trains for nothing, as the original's
TrainingMenu takes no money, and it names no fee: it only asks who will
train.

## The shops

A shop's script sets its price level in cell 7F6Dh before it opens, and each
item costs its value scaled by that level, as the original's shop.pas has
it: 10h asks the value, 20h, 40h and 80h twice, four and eight times it, and
8, 4, 2 and 1 a half, a quarter, an eighth and a sixteenth. An item worth 0
counts as worth 1. Marcus's men sell his trinkets at 40h, four times their
value; the town's later sale of his stash asks 10h, their value. A bought
item keeps its own value. A level outside these asks the value (the
original's listing shows that, though its Buy leaves such a price unset; no
script sets one).

## Rooms joined by passages

The ruins (map 32) and the mine's levels (map 48 for levels 1 to 8, map 49
for the temple level and levels 9 and 10) are each one 16x16 map that serves
many places. A wall of a given kind (7 or 8 in the ruins, 1 in the mines)
stepped into from a square with an event is a passage: the step script looks
the event up in the place's tables and moves the party to another square,
and perhaps another place.

- **The ruins**: cell 4C4B names the sector (1 to 10, each with its own
  table of 64 events); bit 64 of a table's entry moves to another sector, and
  4CFF turns the party's facing. 4CFD and 4CFE count the rooms on the
  cluebook's large map. Sector 5 holds the town's gate, sector 8 the Black
  Circle Headquarters' main entrance and the mine's entrance, sector 9 the Old
  Red Dragon's lair. The Well's corners lead into sectors 6 and 10.
- **The mines**: cell 4C69 is the level and 4C6B the level's half (each
  level has two tables, one a half); an entry of 128 or more is rubble. A
  hidden trapdoor on level 2 drops an unwary party to level 3 (search mode, a
  dwarf or a thief notices it).
- **The Dungeon** (map 64 for levels 10 to 7, 65 for 6 to 3, 66 for 2 and
  1): cell 4C87 is the level; its stairs are guarded by the spirit's
  riddles, and each key lies on its own map.
- **The crevasses** (maps 80 and 82): passages as the mines', the places told
  apart by cells 4C05 and 4C6B; 4CFD and 4CFE count the cluebook's
  coordinates, the x one wrapping at 99.

## The ending

The game has no ending of its own: script 99 tells of the soul gem's
shattering (it sets cell 4CD9 to 1) and the game goes on; back in New
Verdigris every building celebrates and the mayor thanks the party (ECL1:16
at 9132h), setting the cell to 255. OpenGoldBox wins the game as the event
that frees the soul ends ([DEVIATIONS.md](../DEVIATIONS.md)): its closing
words end "You have won." and the session's `game_won` holds until the player
goes on.

Once the soul is freed the mines and the Temple of Tyr below them are safe:
their scripts (ECL2:49 to 52) test the soul's cell for 1, the town for 1
and 255. So after the mayor's thanks the original's mines turn dangerous
again. Each of those ten tests reads OpenGoldBox's own cell 4CD4 in its
place (`point_secret_mines_at_their_safety`), which every event sets: safe
at 1, and at 255 too while the Options screen's Secret's mines is on (the
user, 2026-12-01; CONFIGURATION.md, DEVIATIONS.md). It is off by default,
as the original. `opengold_gold_box_games_tests` camps on mine level 1 at
each value.

## The route

`opengold_secret_route` (`opengold_gold_box_games_tests --secret-route`) plays
the cluebook's order of play with two paladins, a ranger, two clerics and a
magic-user made under Secret's rules, from New Verdigris to the soul gem's
shattering and the win; its beats and stand-ins are in [GAMES.md](../GAMES.md),
phase 4 step 4. Planning aids help change it: `OPENGOLD_SECRET_LINKS` prints the ruins' passages, and
`OPENGOLD_SECRET_FIND=X,Y[,MAP]` (or `*`, or `map:N`, with
`OPENGOLD_SECRET_KEYS` and `OPENGOLD_SECRET_GOAL` naming cells, and
`OPENGOLD_SECRET_SEARCHING`, and `OPENGOLD_SECRET_PREFER=WORD,...` for the
choices to take on the way) searches from where the route ends for the steps
that reach a square or set a cell, playing each step as the game does
(questions answered NO, every fight won at once), and prints them for the
route's `walk_passages`. `OPENGOLD_ROUTE_SAVE=FILE` saves the game where the
route ends and `OPENGOLD_ROUTE_RESUME=FILE` plays on from it (with
`OPENGOLD_ROUTE_BEATS=N` to stop after N beats), so a search starts in seconds
instead of after the route's six minutes.

### Stand-ins and win rates (2026-11-16)

On main before this work (4b5b95686, the party made with Modify) the route's
test won 17 fights: a basilisk and medusa patrol on the mine's tenth level,
ten in the Eastern Crevasses (the Black Circle's patrols, the three guard
posts of ancient red dragons, the cloud giants and white dragons, Oswulf's
last stand), Sargatha's horde and her lone medusa at the Castle Entrance,
and in the Sanctum the warrior in golden armor, a camp's fights by the
hydras, the Dreadlord and the soul gem's guards. The current route forces
none of these wins. What changed, each as a player plays it:

- **Dice a beat**, as Pools of Darkness's and Gateway's routes have, so a
  save resumed with `OPENGOLD_ROUTE_RESUME` plays on as the whole run does.
- **Arms:** the party takes from the mayor's pile its Shield +2 (paladin 1),
  Gauntlets of Ogre Power (paladin 2), Wand of Ice Storm and Bracers AC 6
  (the magic-user), and on the way the cluebook's items where its beats win
  them: the Old Red Dragon's cloak and ring (the magic-user), the dead
  adventurer's plate, sword, shield and ring on the mine's first level
  (paladin 1), the Ring of Wizardry, the mines' 81 (the sword against
  giants for the ranger, the banded mail +5 for paladin 2, the cloak for
  cleric 4), the frost giant king's plate, sword and shield, and Oswulf's
  Silver Long Sword and Silver Shield (paladin 1). Below the mine's tenth
  level each member readies its mirror in place of its shield, in the
  crevasses its shield again, and in the castle its mirror but the Silver
  Shield's bearer, whose shield turns gazes back.
- **Spells:** the casters memorize to the seventh level (Heal, Disintegrate),
  and the magic-user learns the Globe of Invulnerability and Disintegrate
  as it trains.
- **Healing:** the camp's Fix (ORIGINAL-RULES.md, *Secret*) whenever a member
  is hurt, and before each rest; a rest when a member is below half its Hit
  Points or the magic-user has cast half its spells. Fights won at the cost
  of members count as won, their dead raised by the Fix's Raise Dead.
- **Tactics:** the members strike first the enemy's casters (the Black
  Circle's and the Legion's wizards, the necromancers, the Banite priests)
  and those beginning a spell, and the magic-user casts its Fireball where it
  takes the most of them and spares the party, as the cluebook bids. This
  turned the Black Circle's patrols from 0 and 8 wins in 120 plays to 31 and
  40.
- **Reloads:** from the crevasses on, a fight lost in each of 120 plays is
  played up to 240 more times with new dice. It also retries a victory
  costing one member, including a petrified magic-user who cannot cure itself,
  within the same budget; a surviving victory is retained when that budget ends.

The final three forced victories were removed on 2026-11-16. A fresh
whole-route run with `OPENGOLD_ROUTE_PLAY_STAND_INS=1` reaches the actual
ending and wins Oswulf's chained battles, the Dreadlord and the soul-gem
fight through combat commands. The town hall spends already earned
experience on the mid-game return; a later temple visit raises the dead and
cures the petrified magic-user before further training. The last Well rest
retains the globe, Mass Invisibility, Mirror Image and Haste plan; under
Original movement (2026-11-21) Haste and Mass Invisibility are cast again on
the way to the soul chamber (2,4 and 2,3). Since the party area-spell
judgement (2026-11-21) the party first camps at 2,4, where the Dreadlord fell,
for those spells again, fighting the guards who come: a party only passing
through the castle, whose guards break its camps, would just Fix there and
meet the soul's guards without them. Globes
and Mass Invisibility are now available in camp, and the globes persist
into combat ([ORIGINAL-RULES.md](../ORIGINAL-RULES.md)). Holds prioritize
hostile casters, clerics retain Dispel Magic, and fireball planning respects
range and line of sight. An event can be reloaded as a whole when its chained
battles defeat the party; victories with survivors are kept even with casualties.

The former 0-of-360 measurements describe the old party preparation and
player tactics, not an engine impossibility. The successful complete replay
is recorded in [PLAYABILITY.md](../PLAYABILITY.md). It still has the
progression and relocation assistance below; it is not proof of a complete
unassisted playthrough.

The older assisted route still grants stand-in experience for a party from
*Curse*. The earned campaign above replaces those grants with actual
advancement and recovery; the older route remains a separate diagnostic.

The castle as the route plays it: the Castle Entrance's rotating alcoves turn
the party into the rooms beside the great hall and back only once the room's
lever is pulled (cells 4C04 and 4C05, a bit a room); a flagstone at 9,15
sends a party stepping east to 13,0, by the stairway up, and one at 13,0
stepping west back; its gateway at 6,9 and the Sanctum's at 12,11 lead to the
Well's gates 13 and 6. The Sanctum's three key doors open with the Silver Key
(12,0), the Gold Key (2,9) and the Brass Key (6,1; cells 4C06, 4C07 and 4C05
set to 1), the last onto script 99, which plays on the Sanctum's own map.

## Sound effects

The PC speaker's driver is *Curse*'s, found the same way, with 13 songs. Its
streams use the whole of the driver's language, which *Pool of Radiance*'s and
*Curse*'s effects use only part of: three-byte note events (the voice times
20h, the pitch in semitones, 7Fh for a rest, bit 7 on the step's last event,
and the step's length), the twelve note dividers of the lowest octave that
follow the eight voice blocks, halved an octave up, the transposition and
tempo fields, 0FAh to clear the selected voice, and the level envelopes a
note's sustain runs out into. Song 12, a long tune of notes, is never played
by the game.

## Sound and music

`SOUND.DAX` holds the music of the introduction: the music driver (record 1)
and the bank it plays (record 2), a library of instruments and one song of four
tracks. The later games keep this driver and its banks; the layout is in
[later-sound.md](later-sound.md). *Secret*'s build differs in three ways:

- its library holds 31 instruments, the Covox's last one missing;
- it finds the songs 1B2h bytes into the bank, where the library ends;
- it ignores the song's tempo and counts 118 units of a note's length a tick,
  so the title music's four tracks each last 6150 ticks, 84 seconds.

`decode_music_bank` reads the bank. The title plays its song, as an AdLib card
played it, from the first title picture until the title ends.
