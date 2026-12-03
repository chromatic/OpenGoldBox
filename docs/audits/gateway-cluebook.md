# Gateway to the Savage Frontier: cluebook audit (2026-12-02)

The original cluebook (`~/GoldBox/docs/GATEWAY/Cluebook.pdf`, kept out of the
repository) was compared, entry by entry, with what OpenGoldBox plays at
401dec989. It is used for facts only; nothing here is quoted from it. Where
the cluebook and the original disagree, the reconstructed source
(`~/GoldBox/original_src/gateway-to-the-savage-frontier`) and the player's own
files decide, and the difference is listed as a note.

**How it was checked.** OpenGoldBox plays the original's own scripts, maps,
creatures and items, so the content exists by construction; what can fall
short is how the engine carries out a command and everything the engine owns.
Each numbered entry of the twenty maps (A Yartar to T Ascore), the wilderness,
the monsters, the NPCs, the magic items and the city directory was matched to
its script command (`opengold_scripts --inspect`), its item lists were decoded
from `ITEM2`–`ITEM6` and `MON*ITM`, and its result was checked in the engine's
code, in the walk of every square (`--gateway-walk`) and in a full run of the
earned route (`--gateway-earned-ending`: 65 fights, no defeat, the campaign
won). Scripts are named `ECLdisk:record`, addresses are the script's own.

## Summary

Every place, event, fight, NPC, riddle, statuette and placed treasure the
cluebook describes is in the game. The defects are in the script host and the
engine's services:

| # | Defect | Where the player meets it |
|---|---|---|
| G1 | DIVIDE keeps no remainder (cell 7F3Fh) | Every exit from an inn, shop, temple, hall or boat rental leaves the party a square north facing north; Silverymoon's Festival of Mielikki never comes (Broadhand's forge, the Banite robes) |
| G2 | The host steps the party out of a script shop that already steps it out | Every shop, once G1 is fixed |
| G3 | ECL CLOCK ignores its unit: 12 hours pass as 72 seconds, two days as 12 | Every overland step, every voyage, the drift after the Kraken HQ; day and night, the Ascore cliff's hours |
| G4 | A step takes six seconds, not the original's minute (ten in search mode) | The Kraken HQ's Pearl Chest race lasts ten times too long |
| G5 | PROGRAM 3 (the party is defeated) is skipped | Sundabar's fountain: giving up the statuettes pays 64,000 gp and the game goes on |
| G6 | The record cells scripts read lack the thief skills, the class levels and the disabled status | Secret-passage searches roll Open Locks; Ascore's chest reads 0; no thief bonus at the Kraken grating; an unconscious Krevish or Brinshaar counts as able |
| G7 | NPCs join with no experience | Krevish (3,005), Erek, Brinshaar, Rishpal, Jagaerda, Muthtur (14,379): training delayed |
| G8 | NPCs take no share of a won fight's coins | Every fight with an NPC along |
| G9 | Scripts look for an NPC by raw slot, not by place in the party | With fewer than six player characters, Erek, Brinshaar, Jagaerda, Rishpal and Muthtur never leave |
| G10 | Effects 99, 111 and 117 are read as *Curse*'s numbers | Wild boars never fight on after death; holy water does nothing to undead; Ascorian mummies lose their immunities |
| G11 | The creature's giant flag (byte 331) is not read | Rangers' bonus misses fire giants, hill giants, scrags, ettins, stone golems |
| G12 | The efreeti's fire resistance (effect 113) is not read | Star Mounts |
| G13 | The hell hound's breath counts as dragon breath | Breath immunity blocks it |
| G14 | FIND ITEM and DESTROY ITEMS ignore the item's name; DESTROY takes every match | Neverwinter's Meteorite Ore: any type-70 item (the Necklace of Missiles) gets the sword made, and handing in the ore destroys the necklace too; Silverymoon's robes |
| G15 | Ordinary items are named by *Pool of Radiance*'s types; lists are in file order | Shops show "Item type 101/86/71/85" for the staff sling, oil, silver mirror and holy water; lists reversed |
| G16 | The shop price level (7F6Dh) and the original's 1 gp floor are ignored | Lars Noneck in Tuern sells at half his price; slings, javelins and darts are free |
| G17 | Gems and jewelry cannot be appraised or sold | Silverymoon's and Everlund's jewelry, the owlbears' gems |
| G18 | Boulders and manticore spines are left as loot | After giants' and manticores' fights |
| G19 | The squid tank's underwater cell (4CF7h) is ignored | Missiles and Fireball work under water in Sub-Yartar |
| G20 | SPELL casts the spell when a script only asks who has it | Ascore's locked door spends Knock |
| G21 | Cell 4D03h (foes that fled or surrendered) is never kept | The Star Mounts dragon's flight and fall is never told |
| G22 | Camp does not list the Ring of Reversal, the statuettes or the mission's end | Nothing shows which statuettes the party holds |
| G23 | Camp has no Fix | Every rest |

G1's remainder is stored by every later original (*Curse*, *Secret*,
*Treasures*, *Pools of Darkness*, *Champions*), not only Gateway; G4's minute
a step is every original's (see question 10).

Also wrong: `docs/games/gateway.md` says nothing sets cell 4CA1h, the ground
under an overland fight; the overland script sets it before every fight from
its terrain table (ECL6:21 0x8B62). The engine reads it, so fights are right.

### Fixed (2026-12-02)

Each fix follows the original (the reconstructed source) and has its own
test; `docs/games/gateway.md` describes what the player now sees.

- G2–G23 are fixed. G1 (DIVIDE's remainder) is fixed in every game whose
  original keeps it.
- Found while fixing: Gateway's other flags in byte 331 (Dispel Evil's evil,
  a dwarf's and a gnome's foes) and the dwarf's and gnome's defenses against
  tall creatures now follow its effect handlers, not *Pool of Radiance*'s
  names; and a TREASURE adds its items to those still waiting for a fight,
  as EclTreasure does, so Ascore's magic-user's bracers, which no fight
  follows, come with the next fight's treasure.
- The user's answers 1–7 and 9 are in, each in `docs/DEVIATIONS.md` where it
  departs from the original; answer 10's step times are a per-game option.
- The routes were changed, not the game, where the fixes moved their clocks
  or purses: the party waits for Uttersea's ship and Ascore's daylight, and
  trains at Gundbarg in a new order now that companions take their shares.
  With G1 fixed an overland step goes one square through an open way, so
  the route travels as the cluebook has it: by boat to Silverymoon and
  Everlund, over the bridge south of Yartar, and round Loudwater's
  roadblock by the north streets.

Left for later (not Gateway's): *Curse* shares G10's and G13's effect
numbering; *Pool*, *Curse* and *Secret* share G8's companion shares and G9's
member numbering; a fight's own loot is still listed in file order.

## By area

### Yartar, the Kraken Complex, the Purple Rocks, the Kraken Headquarters (A, E, L, M)

All present: Krevish and the bandits, the Captain's job, the boats, the
spies, the festhall, the secret door into Sub-Yartar, the cell and the
escape, the grating, the squid tank, the Kraken Captain, the Purple Rocks'
otyughs, margoyles and scrags, the landing, the alarms, the Pearl Chest and
its guardians, the statuette of the West. Defects: G1 at every service, G3
on the boats, G4 at the Pearl Chest, G6 at the grating and searches, G7
(Krevish), G15 at the Armory and Frydhazes', G16, G19 at the squid tank.

Notes (the original's scripts): three spy attacks follow Sub-Yartar, not
two; the gates and boats open once Krevish is met; the inn's square is safe
whether or not the party pays; the festhall's front spies return each visit;
Sub-Yartar 9, 10 and 13 are 25%, not 50%; the HQ's escaping guard does not
sound the alarm; its patrol is always eight guards and eight otyughs; the
squid tank does not slow movement. Questions 7 and 8.

### Nesme, Silverymoon, Everlund, Secomber, Loudwater (B, C, D, N, O)

All present: the barbarians, the trolls and their bounty, the hidden temple
of Bane and its cleric, the festival, Erek, Broadhand, the Card of Counting,
the dungeon under Everlund and Amanitas, his riddles (one a visit, East,
West, North, South), the Ring of Reversal, Loudwater's patrols and
roadblock, Rishpal. Defects: G1 (every exit, and the festival), G14
(robes), G15, G17 (the jewelry).

Notes: Broadhand's answer is "sent from Nesme"; turning Erek away is final;
fighting the pier lizard men also ends the market bandits; Vaalgamon never
fights in Loudwater. Question 6.

### Neverwinter, Port Llast and the Gallant Prince, Luskan, the Hosttower, Tuern, Gundarlun (F to K)

All present: Lhyssich and the sword of stonecutting, the gardens and their
stirges, the River's Heart, the pirates, the Hosttower and Brinshaar (joining,
leaving at the door, or turning on the party), the statuette of the East,
Tuern's fire giants and the meteoric ore, the Armor of the Glacier, the
Company of the Brazen Pennant, Gundarlun and Princess Jagaerda, the kraken
that wrecks the ship. Defects: G3 (every voyage), G6 (Brinshaar), G14 (the
ore), G16 (Lars Noneck), G15.

Notes: the Wand of Ice Storm holds 15 charges, not 3; Brinshaar left at the
door never comes back, and rejected he brings no bracers; the Armor of the
Glacier halves only blows of creatures marked for it; Gundarlun's ship sails
from 9:00 to 9:29, Tuern's from 7:30 to 8:39; Neverwinter has at most three
stirge groups; fleeing Tuern's giants seals their room and the ore with it;
the voyage from Luskan takes 12 hours though its text says two days.
Question 9.

### Llorkh, the Arena, the Star Mounts, Sundabar, Ascore, the wilderness (P to T)

All present: the shop's chute, Rishpal's betrayal, the arena and its fights,
Muthtur, the keys, the statuette of the North, the Star Mounts, Ceptienne and
her dragon, the statuette of the South, Sundabar's fountain, Ascore's undead,
the combat maze, Vaalgamon, the altar and the win; the overland's terrains,
encounters and rest chances. Defects: G3, G5 (the fountain), G6 (Ascore's
chest, searches), G7 (Muthtur), G20 (Knock), G21 (the dragon), G22.

Notes: the arena's barracks are safe after three Zhentil fights, not five;
whoever the player picks gets the arena keys; Llorkh's inns spring their
trap on leaving; Ascore has four skeleton groups, not eight; the pit also
holds 600 gp. Question 5.

### Monsters, NPCs, magic items, the city directory

Every creature, NPC, item and service is there. Defects G7–G18. Working as
the cluebook says: gazes and the silver mirror, poison, the black dragon's
breath and surrender, acid, hugs and holds, the harpy's charm, the shambling
mound, trolls' and scrags' return, Vaalgamon's regeneration and magic
resistance, skeletons' resistance to edges and points, the Icewind Dale,
stonecutting and glacier powers, spines and boulders; the seven temples, five
training halls (1,000 gp), three vaults (each kept with its saved game, as
the original swaps its vault file on every save and load), inns, boats and
ships.

Notes (the original's data): there are no tigers or Ascorian zombies, and the
"large squid" is the giant squid; the displacer beast has no displacement;
the giant snake paralyzes rather than poisons; Brinshaar carries no Dagger
+1; the +2 battle axe is in a treasure, not on the ettin; the scroll of Cure
Disease holds it twice; the statuettes, the Ring of Reversal and the Card of
Counting are flags, not items; in the original NPCs are always run by the
computer, where OpenGoldBox lets the player command them (docs/AI.md);
arrows +1 are not given or sold, under the ammunition deviation. Questions
1 to 4.

## Questions

The user answered on 2026-12-02:

1. An option, off by default as the original; on, elves are spared, as
   AD&D's second edition has it.
2. An option, off by default as the original; on, the stone golem is hurt
   only by weapons of +2 or better.
3. Yes: the sword is +2 against undead.
4. Yes: the bracers give AC 4.
5. Yes: fixed.
6. Yes: the count stops at zero.
7. Yes: the scrags attack.
8. The original is kept.
9. Each gives a magic bow or crossbow instead.
10. Per-game options for a step's and a searching step's time, each game's
    original duration by default.

The questions as asked:

1. Ghouls: should their paralysis spare elves, as the cluebook says? The
   original's ghouls paralyze elves too.
2. Stone golem: should it need a +2 weapon and ignore spells, as the
   cluebook says? Its record is hurt by any magic weapon and has no spell
   immunity.
3. The "Elven Long Sword +2 vs Undead": should it be +2 against undead, as
   the cluebook says? The original's is a plain +1 sword.
4. Ascore's "AC 4" bracers: should they give AC 4, as the cluebook says? The
   original's are +4 (AC 6).
5. Ascore's trapped chest is checked backwards in the original: a better
   thief springs it more often. Fix it as an obvious bug?
6. Loudwater's roadblock: after all six patrols are beaten its count goes
   below zero and the last fight holds about 55 manticores. Fix it as an
   obvious bug (stop at zero)?
7. Purple Rocks: a rest prints a scrag attack but no fight follows, in the
   original too. Add the fight as an obvious bug?
8. Kraken HQ, the guards at their game (entry 5): the original sounds the
   alarm when the party attacks and not when it backs away; the cluebook
   says the reverse. Keep the original?
9. The Garden Society's gift and the Luskan fortress's tribute hold only
   arrows +1, which the ammunition deviation removes, so they give nothing.
   Give something in their place, or leave them empty?
10. Every original advances a minute a step (ten in search mode), where
    OpenGoldBox takes six seconds in all games but the two later Krynn games.
    Gateway now takes the minute; should *Pool of Radiance*, *Curse*,
    *Secret*, *Treasures* and *Pools of Darkness* too?

## Not checked

- Loudwater's patrols and roadblock, Rishpal joining, Amanitas's house in
  Secomber, Port Llast and the Gallant Prince, Neverwinter's gardens, inns
  and vault, Tuern's interior, Brinshaar rejected or left at the door, the
  Jagaerda rescue, the arena's released allies: read in the scripts and the
  engine, never played (the walk runs each event once, the route skips them).
- Monster abilities in a live fight: no fight log records individual blows.
- Which square carries which event, against the cluebook's map numbers (the
  maps were not decoded).
