# Secret of the Silver Blades: cluebook audit (2026-11-30)

The original cluebook (`~/GoldBox/docs/SECRET/Cluebook.pdf`, kept out of the
repository) was compared, page by page, with what OpenGoldBox plays. It is
used for facts only; nothing here is quoted from it. Where the cluebook and
the original's scripts or the reconstructed source disagree, the game follows
the original, and the difference is listed as a note.

**How it was checked.** OpenGoldBox plays the original's own scripts, so most
of the content exists by construction; what can fall short is how the engine
carries out a command and everything the engine owns (combat, monsters'
abilities, spells, items, shops, temples, training, resting, NPCs). Each
numbered event of every map was matched to its script command
(`opengold_scripts --inspect`), its item lists were decoded from
`ITEM1`–`ITEM3` and `MON1ITM`, and its result was checked in the engine's
code and in a full run of the earned route (`--secret-earned-ending`: 154
fights, no defeat, the campaign won), with every fight's log printed.
`--secret-walk` runs every event of every map without an unsupported
command.

## Summary

Every place, event, fight, riddle, key, teleporter, NPC and placed treasure
the cluebook describes is in the game, and all 39 creatures' abilities work
as the cluebook (or the original's data) has them. The defects are in the
engine's services and item effects:

| # | Defect | Where the player meets it |
|---|---|---|
| D1 | AWARD EXPERIENCE keeps only the low byte of its amount (`ecl_machine.cpp:1331`): 30,000 gives 48 | Every story award: staff pieces, riddles, Derf, the Sanctum, the giants, Oswulf (about 30 awards, up to 60,000) |
| D2 | Random magic items are rolled from Pool of Radiance's table and type numbers (`random_treasure.cpp`), not Secret's (`eclvm.pas` EclTreasure, `money.pas` GenerateRandomItem) | Every treasure of "n random items": items of the wrong kind with wrong names |
| D3 | Items that are not magic are named by Pool of Radiance's type names (`creature_catalog.cpp:413`; Secret is not in `names_every_item`) | The Armoury sells "Spear, Partisan, Scale armor…" for leather armor, bows, maces and the canary; inventories and treasure too |
| D4 | The ammunition filter uses Pool's type numbers (`authored_items.h`): Secret's Sling (28) is dropped, its arrows (30) kept | Armoury, treasure, monster loot |
| D5 | Cell 4CF4, the play level the scripts read for rest and flight odds, is never set (`phlan_session.cpp:385`) | Every map rests and flees at the easiest odds |
| D6 | Shop price level 7F6D is ignored (`campaign_party.cpp:1678`) | Marcus's men sell at ordinary prices, not four times over |
| D7 | The vault (COMBAT with 4CFC = 1) does nothing (`phlan_session.cpp:2826`) | New Verdigris Vault: Deposit and Withdraw do nothing |
| D8 | SPELL casts when a script only asks who has a spell (`phlan_session.cpp:2580`) | The Headquarters' flame sphere spends Dispel Magic before the player decides |
| D9 | Maximum Hit Points (7C76) read as 0 for Secret (`ecl_party_host.cpp:444`) | Derf's free healing after the staff would set everyone to 0 HP |
| D10 | The thief's trap checks (7CA7) read Open Locks, not Find/Remove Traps (`ecl_party_host.cpp:255, 472`) | Mine level 2's trapdoor, trapped chests, the castle's traps |
| D11 | A member's status (7D00) is 1 for anyone not dead; the original gives unconscious and stone their own values | Illusions can be seen through by a fallen member |
| D12 | NPCs join with 0 experience and full Hit Points (`campaign_party.cpp:937`) | Vala shows 0 XP (her record holds 1,500,300); Sir Deric joins whole, not hurt (18 of 70) |
| D13 | The hall says "Training costs 1000 gp" though Secret's training is free (`host_halls.cpp:322`) | Hall of Training |
| D14 | Girdle of Giant Strength and Gauntlets of Ogre Power give no Strength (`combatant.cpp:1143`) | Black Circle Sanctum, the golden warrior |
| D15 | Ring of Wizardry does not double 5th-level spells (`rules_module.cpp:212`) | Mines level 7 |
| D16 | Boots of Speed miss their 2 points of AC | Mines level 3 |
| D17 | Ring of Fire Resistance (Secret's 61) has no damage cut or save bonus (`combatant.cpp:830`) | Mines level 1 |
| D18 | Scroll of Protection from Dragon Breath cannot be read outside a fight in Secret (`rules_module.cpp:3330`) | Before the dragons |
| D19 | Script saves (traps) ignore effects such as the Stone of Good Luck and Bless (`rules_module.cpp:2958`) | Traps everywhere |
| D20 | ROB takes only money, from the pooled purse; the original also loses items and can rob one member | Sargatha's sign, the storm giants' map (see question 3) |

### Fixed (2026-11-30)

Each fix follows the original (the reconstructed source) and has its own
test; `docs/games/secret.md` describes what the player now sees.

- D1–D6, D8–D14 and D16–D19 are fixed. AWARD EXPERIENCE's whole word also
  fixes *Gateway*'s awards, and D19's shared save modifier changes trap and
  script saves in every game played under the original rules.
- D5's play level is Veteran, Secret's Normal, whatever difficulty is chosen
  (original rules play at Normal).
- D9's healing of everyone not an empty slot also raises the dead and the
  stoned, as the original's script does.
- D15 is fixed by the *Curse* fixes' readied-item powers (cff11df43): a
  readied Ring of Wizardry doubles a Secret magic-user's fifth-level slots
  (`magic_user_slots_with_items`, `opengold_original_rules_tests`).
- D7 (the vault) and D20 (robbery) were fixed on 2026-12-01, below.

The routes were changed, not the game, where the fixes changed their dice:
the crevasses and the soul's chamber replay a lost fight, the party rests on
until its wards and spells are memorized, and it readies the Bracers AC 3
only when a play's pile held them.

### Fixed (2026-12-01): the user's answers to questions 3, 4, 5 and 7

- Question 3, D20: ROB takes items as well as money, as Secret's EclRob
  does, each at the chance less 50 for an item heavier than 24 coins and 90
  above 255. Each item counts its own weight, as the user decided for
  *Curse*: the original's RobItems, the same in both games, kept the lowered
  chance for every item after a heavy one. Only Sargatha's scroll asks for
  items (half the light ones).
- Question 4: mine level 2's two trapped-chest rooms (ECL2:49 8869h, 88B1h)
  test their flag in the scratch cell, so the level's other flags stay set.
  The script is mended where it loads; its bytes are unchanged.
- Question 5: only the Ring of Tyr (Derf's gift, cell 4C85h) opens Vala's
  cage. Without it the Lizard King's fight is won and his treasure taken but
  the cage stays shut; a return without the ring is pushed back in the words
  of Oswulf's tomb, and a return with it frees her with no second fight.
- Question 7: cell 7C9Eh is the save against spells (*Pool of Radiance*'s
  fifth save cell) and holds the member's own, so the Dungeon's illusions
  and the Headquarters' illusion (ECL1:34) are seen through on a roll of 0
  to 20 at or above it.

Each is in `docs/DEVIATIONS.md` and `docs/games/secret.md`.

### Fixed (2026-12-01): questions 1, 2 and 6

The user answered; each fix has its own test, and `docs/games/secret.md`
describes it.

- Question 1, D7: the vault works. Its keepers open OpenGoldBox's menu of
  the original's PoolVault: Pool, Deposit, Take and Exit. The Options
  screen's Vaults keeps it as the original (one vault for all of Secret's
  saved games, written as the party leaves, in OpenGoldBox's own file), with
  each saved game (save version 58), or one vault for every game that has
  one, whose items another game takes only where it takes that game's
  characters. *Gateway*'s, *Pools of Darkness*'s and *Treasures*' vaults,
  opened the same way, work too, each with a vault per saved game as its
  original keeps.
- Question 2: a readied Periapt of Health keeps Cause Disease and Harm's
  disease off its wearer (DEVIATIONS.md).
- Question 6: the Options screen's Secret's mines, off by default as the
  original, keeps the mines and the Temple of Tyr below them safe after the
  mayor's thanks.

## By area

### New Verdigris, the Well, the Black Circle Headquarters, the Temple of Tyr (pages 2–9)

All present: the mayor's information and gift, the teleporter, the old man's
tales and gifts, the pub's rumours, the Temple of Gond's free healing, Marcus
and his trap and pets, the assassins, the Well's sixteen gates (each dead
until its far end is reached), its dragons, the factions' fight, the paid
riddle answers (which match the Dungeon's riddles exactly), every room of the
Headquarters and the Temple of Tyr, Derf and the Silver Blades' cache.
Defects: D3 and D4 at the Armoury, D6 at Marcus's shop and its later sale,
D7 at the vault, D8 at the flame sphere, D9 at Derf, D13 at the hall, D1 for
the Sanctum's and Derf's awards.

Notes (the original's data): the town's attackers include margoyles, not
basilisks; room C19 has four veterans and C22 troopers; the Headquarters has
no plain otyughs; the Well's survivors include a Banite priest; the Black
Circle Lord carries a Long Sword +2 and the Legion Wizard Bracers AC 4.

### The mines, levels 1 to 10 (pages 10–14)

All present: the lift and its force wall, the eight staff pieces, the dead
adventurer, the trapped chests and trapdoor, the lairs and patrols of every
level, the Lizard King and Vala, the barricade, the mage's cache and its umber
hulks, Oswulf's tomb, the malfunctioning teleporter, the toxic air and the
canary, digging for gems (doubled by a dwarf), the umber hulks bursting
through walls. Defects: D1 (each staff piece's 10,000), D5, D10, D12 (Vala).

Notes (the original's scripts): the tomb gives an eighth staff piece the
cluebook leaves out; gem boxes hold 11–21, not 10–20; the pouch, the secret
compartment and the mage's piece appear only after Derf's quest. Questions
4–6 below.

### The Dungeon, the ruins, the Drider Base (pages 15–20)

All present: the eight riddles (YOUR HEART, YOUR WORD, YOUR BREATH, RIVER,
WATER, SILENCE, WIND, FIRE; typed answers are upper-cased), the three keys
(each needing the Amulet of Eldamar), the sphinxes and their tithes, the
teleporters to the Well, the pits, the blind mage and NACACIA's cache, the
ruins' every sector, the two dragons' lairs, the ice wall to the crevasses,
the Drider Base with Sir Deric, Stiffbeard and the golem's DREADLORD
password. Defects: D2 (most treasures here), D1, D5, D12 (Sir Deric).

Notes (the original's scripts): random item counts differ from the cluebook
in several rooms (O-11 six, Q-41 three, R-54 six); R-61 has two purple worms;
the Dungeon's camp patrols have no necromancers; a riddle can be fought
instead (iron golems), and a wrong answer sends the party to the Well.
Question 7 below.

### The crevasses, the frost giant village, the castle, the Sanctum (pages 21–28)

All present: the clerk's trail and escape, the frost giant king and both
ways of winning his favour, the giants' posts and boulders, the white
dragons, Oswulf's last stand and the silver sword and shield, the castle's
rotating alcoves and levers, its traps (found and disarmed by a thief), the
flagstones, the storm giants' false map, the golems' password and the false
one, Sargatha's tricks, the Sanctum's illusions, keys, inscribed golems,
riddle door, the Dreadlord and the soul gem, and the win. Defects: D1 (the
giants' 30,000 and 60,000, Oswulf's 50,000), D5, D10, D20.

Notes (the original's data): legion wizards and legionaires stand in for
some of the cluebook's Black Circle wizards and lords; Sargatha's horde has
cockatrices, not basilisks; the Sanctum's guard room has storm giants, not
cloud giants; several random item counts are one higher; the lich's fourth
attack lands at its first room; the Sanctum's last teleporter goes to the
Well's gate 6 (the cluebook's own Well key says 6 too); fleeing a giants'
patrol always works; the castle becomes safe to rest in when the soul gem
shatters, not when the Dreadlord dies.

### Monsters (pages 29–31)

All 39 creatures do what the cluebook says: breath weapons, gazes and
mirrors, the drider's spells, magic resistance and paralyzing bite, weapon
immunities, the giants' boulders and the ranger's bonus against them, the
Sword vs. Giants, fire and cold immunities, storm giants' lightning and the
globes, the iron golem (healed by Fireball, slowed by lightning, hurt only by
+3 weapons), the hell hounds, the lich, the phase spider's blinking, the
remorhaz's swallowing, the slug's acid and immunity to bashing weapons, the
umber hulk's confusion.

Notes: the gynosphinx casts nothing (its record holds no spells). The medusa,
megalo-centipede, giant snake and giant spider poison only because of the
documented fix of the original's second-attack-only poison
(ORIGINAL-RULES.md).

### Magic items (pages 32–33, the humans' gear on pages 3–4)

Every item is placed where the cluebook says, and wands, the necklace of
missiles, the Eyes of Charming (unlimited Charm Person), the cloaks of
displacement, rings of invisibility, the Sword vs. Giants, the Fine Long
Bow, the silver shields (which turn gazes back) and the scroll of protection
in fights all work. Defects D14–D19.

Note: the Periapt of Health does nothing in the original (its effect's
handler is empty); question 2.

## Questions

1. Should Secret's vault be shared by every saved game, as the original's
   one vault file is, or kept with each save?
2. Should the Periapt of Health protect from disease, as the cluebook says,
   though the original's periapt does nothing?
3. Should Secret's robberies (Sargatha's sign, the storm giants' map) take
   items as well as money, as the original does?
4. Two trapped-chest rooms on mine level 2 erase the level's other flags
   (an original script bug), so its loot and staff pieces can be taken again.
   Fix it?
5. The original frees Vala without the Ring of Tyr, though the cluebook says
   only the ring opens her cage. Require the ring?
6. After the mayor's thanks, the original's mines turn dangerous again,
   though the cluebook says they stay safe. Keep them safe?
7. The Dungeon's illusions (the tortured prisoner, the weeping image) are
   always seen through, because the save they test reads a cell the original
   never fills. Give them a real save?

## Not checked

- The Well's paid answers, the vault's gem trade, the old man's gifts, the
  Black Circle's raids on the town, the Haughty and Sly parley, freeing the
  caged sphinx, NACACIA's cache and the golem's password were read in the
  scripts and engine code but never played (the walk and the route answer
  NO, and the route beats Marcus first).
- Monster loot of the golden warrior and the Dreadlord: the engine's path
  exists; the route does not record taking it.
- The hippogriff (never met) and Lightning Bolt on an iron golem and Dispel
  Evil on hell hounds (unit tests only).
