# Default parties

The startup menu's **Play with Default Party** starts a new game with a
ready-made party of six, so the player can begin adventuring at once, as each
original game's pre-rolled party allowed. OpenGoldBox ships its own parties in
`data/default_parties/`, one file per game folder (`POOLRAD.json`,
`CURSE.json`, `SECRET.json`, `GATEWAY.json`, `DARKNESS.json`,
`TREASURE.json`, `UA.json`, `COK.json`, `DKK.json`, `DQK.json`,
`buck-rogers-countdown-to-doomsday.json`, `buck-rogers-matrix-cubed.json`).
They are OpenGoldBox's own characters: none of their names, scores or items
comes from the games' shipped saves, and the player's `SAVE` folder is never
read.

Each file holds six people. Each person has one name, gender, portrait and
combat icon, and a character under each rule set: the `original` rules and
the `srd` rules (SRD 5.2.1). The SRD character is the same person as the
nearest SRD species and class. *Gateway*, *Pools of Darkness* and *Treasures*
have their original-rules characters only: their SRD rules wait (GAMES.md,
phase 9), so their files have no `srd` part, and under the SRD rules the
button says the party has no SRD characters yet. The three *Krynn* games and
the two *Buck Rogers* games have original rules only (no SRD work for any
game but *Pool of Radiance* until every Gold Box game plays and wins), so
their files have no `srd` part either. To change a party, edit its
file; the game reads it when the button is pressed, and
`opengold_default_party_tests` builds every party under each rule set it has.

## How a party is made

Each member is made by the game's own creation rules for the chosen rule set
(`opengold::add_default_party`), as a player's new character is:

- **Original rules:** race, class, gender and alignment are chosen as on the
  creation pages, and the character is rolled by the game's own roll (seeded
  by its place in the party, so it is the same every time): its Hit Points,
  age, exceptional Strength and gold. The file's six scores then take the
  place of the rolled scores (`scores`, Strength first, after the race's
  adjustment). The starting age and the race's and class's limits still
  apply, so a shown score can differ by a point. Each game's starting
  experience, training, gold and platinum apply: level 1 in *Pool of
  Radiance*, 25,000 experience in *Curse*, 200,000 in *Secret*, 3,000 in
  *Gateway*, 1,500,001 in *Pools of Darkness* and 22,600 in *Treasures*, each
  trained at once as far as it reaches. Items are numbered by the game's own
  item types (*Pool of Radiance*, *Curse* and *Gateway* share theirs;
  *Secret* and *Treasures* share theirs), with the name each shows. *Pools of
  Darkness* gives each new character its equipment by its class
  (`outfit_original_character`), so its file lists none.
- **Krynn:** a cleric's god (`deity`: `paladine`, `majere`, `kiri_jolith`,
  `mishakal`, `sirrion`, `reorx` or `shinare`) is chosen as the creation's
  page chooses it, before the alignment, which the god limits; a cleric must
  have one and no one else may. A magic-user's robe follows its alignment
  (good White, neutral Red), and a knight starts in the Order of the Crown,
  as every new Krynn character does. Each game's starting experience
  follows the class: in *Champions* 2,500 for a knight (level 1), 5,000 with
  magic-user levels, 2,251 with ranger levels and 2,000 for a cleric/thief;
  in *Death Knights* 210,003 for one class and 105,002 or 70,001 for two or
  three; in *The Dark Queen* 1,000,001, 500,000 or 333,333. Creation gives
  the equipment by class, as each game does (`outfit_original_character`):
  in *Champions* a knight's plate mail, long sword and shield, packed, and
  nothing for the others; in *Death Knights* and *The Dark Queen* every
  class its own set, readied. The files list no items. Money is steel, as
  each game rolls it.
- **Buck Rogers:** there is no alignment and no portrait: a character's
  picture is its body icon (`body_icon`, 0 to 35), and the file gives no
  `portrait` or `combat_icon`. The roll makes the game's own record at the
  starting level (2 in *Countdown*, 7 in *Matrix Cubed*) with 1,000 credits;
  its seven scores (`scores`, then `tech`) are then set by Modify Character,
  as the party menu allows a character still at its starting experience,
  each within Modify's range for its race and career, the Hit Points kept
  within their limits. A Warrior's weapon specializations
  (`specializations`, each an item template's weapon type and its name; one
  in *Countdown*, three in *Matrix Cubed*) and the skill screen's points
  (`skills`, by the skill's name as the screen shows it) are made on
  creation's pages: in *Countdown* every one of the 80 career and 40
  general points must be spent, a skill's prerequisites met before its
  points; *Matrix Cubed*'s creation presets each career's skills, which its
  files keep, listing none. On joining, each carries the two items every new
  character does: a Bolt Gun with 100 rounds and a Spacesuit.
- **Creation's spell choices:** a *Treasures* magic-user chooses its first-
  to third-level spells on a page after the roll, slots x 4 / 3 of each level
  (ORIGINAL-RULES.md). Its `learned` list holds the choices; each level gets
  exactly as many as the page asks for, or the member is refused. It knows
  Read Magic besides.
- **Standing:** in *Pools of Darkness* and *Treasures* every character stands
  on one square in a fight, the dwarves and halflings too (their
  `chargen.pas`); their icons are drawn short as in every game.
- **SRD:** made as a hand-made companion is (`build_companion`, as in
  `data/companions`): level 1, the `rolled` scores plus the background's +2
  and +1, the class's and background's training choices by default, the
  listed cantrips and spells (a choice the list leaves short takes its first
  other options), and 3d6 x 10 gold pieces. Items are SRD equipment keys.
- **Items** are given, not bought: the creation money is kept. Items marked
  `"readied": true` are worn or held; the rest are packed.
- **Spells:** under the original rules the casters memorize the listed spells
  at a Long Rest the party takes before the game begins, as a new party does
  at its first camp (a spell listed twice is memorized twice). Under the SRD
  the cleric, wizard, paladin and ranger prepare theirs at creation.

## Pool of Radiance (`POOLRAD.json`)

| Name | Original rules | SRD 5.2.1 |
|---|---|---|
| Brannoc Stoutmere (male) | Dwarf Fighter, Lawful Good; Str 18 Dex 13 Con 17 Int 9 Wis 11 Cha 8; Long Sword, Chain Mail, Shield | Dwarf Fighter, Lawful Good, Soldier; rolled Str 15 Dex 13 Con 15 Int 9 Wis 11 Cha 8 (+2 Strength, +1 Constitution); Longsword, Chain Mail, Shield |
| Hilde Varrow (female) | Human Fighter, Lawful Neutral; Str 17 Dex 15 Con 16 Int 10 Wis 12 Cha 11; Long Sword, Chain Mail, Shield, Long Bow (packed), Arrows x40 (packed) | Human Fighter, Lawful Neutral, Soldier; rolled Str 15 Dex 15 Con 14 Int 10 Wis 12 Cha 11 (+2 Strength, +1 Constitution); Longsword, Chain Mail, Shield, Longbow (packed) |
| Aveline Harrow (female) | Human Cleric, Lawful Good; Str 14 Dex 10 Con 14 Int 11 Wis 17 Cha 13; Mace, Chain Mail, Shield; memorizes bless, cure light wounds, cure light wounds | Human Cleric, Lawful Good, Acolyte; rolled Str 14 Dex 10 Con 14 Int 11 Wis 15 Cha 12 (+2 Wisdom, +1 Charisma); Mace, Scale Mail, Shield; spells guidance, sacred flame, resistance, bless, cure wounds, guiding bolt, shield of faith |
| Corvin Mallory (male) | Human Magic-User, Neutral Good; Str 9 Dex 14 Con 13 Int 17 Wis 12 Cha 11; Quarterstaff, Dagger (packed); memorizes sleep | Human Wizard, Neutral Good, Sage; rolled Str 8 Dex 14 Con 13 Int 15 Wis 12 Cha 11 (+2 Intelligence, +1 Constitution); Quarterstaff, Dagger (packed); spells fire bolt, ray of frost, shocking grasp, magic missile, shield, sleep, mage armor, burning hands, detect magic |
| Tamsin Burrows (male) | Halfling Thief, Neutral; Str 11 Dex 18 Con 14 Int 12 Wis 10 Cha 10; Short Sword, Leather Armor, Sling (packed) | Halfling Rogue, Neutral, Criminal; rolled Str 10 Dex 15 Con 13 Int 12 Wis 10 Cha 10 (+2 Dexterity, +1 Constitution); Shortsword, Leather Armor, Sling (packed) |
| Sylvaine Ashgrove (female) | Elf Fighter/Magic-User, Chaotic Good; Str 16 Dex 17 Con 13 Int 16 Wis 10 Cha 12; Long Sword, Short Bow (packed), Arrows x40 (packed); memorizes sleep | Elf Fighter, Chaotic Good, Soldier; rolled Str 14 Dex 15 Con 13 Int 13 Wis 10 Cha 12 (+2 Dexterity, +1 Strength); Longsword, Studded Leather Armor, Shortbow (packed) |

## Curse of the Azure Bonds (`CURSE.json`)

| Name | Original rules | SRD 5.2.1 |
|---|---|---|
| Roderic Vance (male) | Human Paladin, Lawful Good; Str 17 Dex 12 Con 15 Int 10 Wis 14 Cha 17; Long Sword, Plate Mail, Shield | Human Paladin, Lawful Good, Soldier; rolled Str 15 Dex 12 Con 14 Int 10 Wis 12 Cha 15 (+2 Strength, +1 Constitution); Longsword, Chain Mail, Shield; spells bless, cure wounds |
| Wren Falconer (female) | Human Ranger, Chaotic Good; Str 16 Dex 16 Con 15 Int 13 Wis 14 Cha 10; Long Sword, Scale Mail, Long Bow (packed), Arrows x40 (packed) | Human Ranger, Chaotic Good, Soldier; rolled Str 13 Dex 15 Con 14 Int 12 Wis 14 Cha 10 (+2 Dexterity, +1 Constitution); Longsword, Scale Mail, Longbow (packed); spells cure wounds, longstrider |
| Durgan Flintcairn (male) | Dwarf Fighter, Neutral Good; Str 18 Dex 12 Con 18 Int 8 Wis 10 Cha 7; Battle Axe, Banded Mail, Shield | Dwarf Fighter, Neutral Good, Soldier; rolled Str 15 Dex 12 Con 15 Int 8 Wis 10 Cha 7 (+2 Strength, +1 Constitution); Battleaxe, Chain Mail, Shield |
| Mirela Sunward (female) | Human Cleric, Neutral Good; Str 13 Dex 11 Con 15 Int 12 Wis 18 Cha 14; Mace, Chain Mail, Shield; memorizes bless, cure light wounds, cure light wounds, cure light wounds, protection from evil, hold person, hold person, hold person, silence 15 radius, spiritual hammer, prayer, dispel magic | Human Cleric, Neutral Good, Acolyte; rolled Str 13 Dex 11 Con 14 Int 12 Wis 15 Cha 13 (+2 Wisdom, +1 Charisma); Mace, Scale Mail, Shield; spells guidance, sacred flame, resistance, bless, cure wounds, guiding bolt, shield of faith |
| Thalion Vey (male) | Elf Magic-User, Chaotic Good; Str 9 Dex 17 Con 12 Int 18 Wis 12 Cha 13; Quarterstaff, Dagger (packed); memorizes magic missile, magic missile, sleep, sleep, stinking cloud, stinking cloud, fireball | Elf Wizard, Chaotic Good, Sage; rolled Str 8 Dex 15 Con 12 Int 15 Wis 12 Cha 13 (+2 Intelligence, +1 Constitution); Quarterstaff, Dagger (packed); spells fire bolt, ray of frost, shocking grasp, magic missile, shield, sleep, mage armor, burning hands, detect magic |
| Nim Quickfinger (male) | Gnome Thief, Neutral; Str 12 Dex 18 Con 15 Int 13 Wis 10 Cha 9; Short Sword, Leather Armor, Sling (packed) | Gnome Rogue, Neutral, Criminal; rolled Str 10 Dex 15 Con 13 Int 13 Wis 10 Cha 9 (+2 Dexterity, +1 Intelligence); Shortsword, Leather Armor, Sling (packed) |

## Secret of the Silver Blades (`SECRET.json`)

| Name | Original rules | SRD 5.2.1 |
|---|---|---|
| Ysolde Marrick (female) | Human Paladin, Lawful Good; Str 16 Dex 13 Con 15 Int 11 Wis 14 Cha 17; Long Sword, Plate Mail, Shield | Human Paladin, Lawful Good, Soldier; rolled Str 14 Dex 13 Con 14 Int 11 Wis 12 Cha 15 (+2 Strength, +1 Constitution); Longsword, Chain Mail, Shield; spells bless, cure wounds |
| Orrin Hale (male) | Human Ranger, Neutral Good; Str 17 Dex 15 Con 16 Int 13 Wis 14 Cha 11; Long Sword, Scale Mail, Long Bow (packed), Arrows x40 (packed) | Human Ranger, Neutral Good, Soldier; rolled Str 14 Dex 15 Con 14 Int 12 Wis 14 Cha 11 (+2 Strength, +1 Dexterity); Longsword, Scale Mail, Longbow (packed); spells cure wounds, longstrider |
| Bruni Hammerfell (female) | Dwarf Fighter, Lawful Neutral; Str 18 Dex 13 Con 18 Int 9 Wis 11 Cha 8; Battle Axe, Banded Mail, Shield | Dwarf Fighter, Lawful Neutral, Soldier; rolled Str 15 Dex 13 Con 15 Int 9 Wis 11 Cha 8 (+2 Strength, +1 Constitution); Battleaxe, Chain Mail, Shield |
| Anselm Brightwater (male) | Human Cleric, Lawful Good; Str 14 Dex 10 Con 15 Int 12 Wis 18 Cha 13; Mace, Chain Mail, Shield; memorizes bless, cure light wounds, cure light wounds, cure light wounds, protection from evil, hold person, hold person, hold person, silence 15 radius, spiritual hammer, prayer, dispel magic, cure disease, remove curse, cure serious wounds, cure serious wounds, neutralize poison | Human Cleric, Lawful Good, Acolyte; rolled Str 14 Dex 10 Con 14 Int 12 Wis 15 Cha 12 (+2 Wisdom, +1 Charisma); Mace, Scale Mail, Shield; spells guidance, sacred flame, resistance, bless, cure wounds, guiding bolt, shield of faith |
| Liriel Moonbrook (female) | Elf Magic-User, Neutral Good; Str 8 Dex 17 Con 12 Int 18 Wis 13 Cha 12; Quarterstaff, Dagger (packed); memorizes magic missile, magic missile, sleep, shield, stinking cloud, mirror image, invisibility, fireball, lightning bolt, haste, confusion, minor globe of invulnerability, hold monster | Elf Wizard, Neutral Good, Sage; rolled Str 8 Dex 15 Con 12 Int 15 Wis 13 Cha 12 (+2 Intelligence, +1 Constitution); Quarterstaff, Dagger (packed); spells fire bolt, ray of frost, shocking grasp, magic missile, shield, sleep, mage armor, burning hands, detect magic |
| Fenn Applewood (male) | Halfling Thief, Neutral; Str 11 Dex 18 Con 15 Int 12 Wis 10 Cha 10; Short Sword, Leather Armor, Sling (packed) | Halfling Rogue, Neutral, Criminal; rolled Str 10 Dex 15 Con 13 Int 12 Wis 10 Cha 10 (+2 Dexterity, +1 Constitution); Shortsword, Leather Armor, Sling (packed) |

## Gateway to the Savage Frontier (`GATEWAY.json`)

Original rules only. Each starts with 3,000 experience; a fighter, paladin,
ranger, cleric and magic-user reach level 2, the thief level 3.

| Name | Original rules |
|---|---|
| Kestrel Dunmore (female) | Human Ranger, Chaotic Good; Str 17 Dex 16 Con 16 Int 13 Wis 14 Cha 10; Long Sword, Scale Mail, Long Bow (packed), Arrows x40 (packed) |
| Garran Holt (male) | Human Paladin, Lawful Good; Str 17 Dex 12 Con 16 Int 10 Wis 13 Cha 17; Long Sword, Plate Mail, Shield |
| Thrain Coppervein (male) | Dwarf Fighter, Lawful Neutral; Str 18 Dex 13 Con 17 Int 9 Wis 11 Cha 8; Battle Axe, Banded Mail, Shield |
| Maren Ashcombe (female) | Human Cleric, Neutral Good; Str 14 Dex 11 Con 15 Int 12 Wis 17 Cha 13; Mace, Chain Mail, Shield; memorizes bless, cure light wounds, cure light wounds, protection from evil |
| Elowen Brightleaf (female) | Elf Magic-User, Chaotic Good; Str 8 Dex 17 Con 12 Int 18 Wis 12 Cha 13; Quarterstaff, Dagger (packed); memorizes magic missile, sleep |
| Bram Thistlewood (male) | Halfling Thief, Neutral; Str 11 Dex 18 Con 14 Int 12 Wis 10 Cha 10; Short Sword, Leather Armor, Sling (packed) |

## Pools of Darkness (`DARKNESS.json`)

Original rules only. Each starts with 1,500,001 experience and 200 platinum:
the paladin reaches level 12, the ranger 13, the cleric and magic-user 14,
the thief 16, and the dwarf fighter stops at his race's 9. The game's
creation gives each its equipment by class: a fighter's long sword, plate
mail, shield, long bow and arrows; a thief's bracers, ring, long sword and
sling; a cleric's mace, plate mail, shield, staff sling and scrolls; a
magic-user's bracers, ring, quarterstaff and darts.

| Name | Original rules |
|---|---|
| Aldric Stormvale (male) | Human Paladin, Lawful Good; Str 17 Dex 13 Con 16 Int 10 Wis 14 Cha 17; memorizes bless, cure light wounds, hold person, spiritual hammer |
| Sera Nightbrook (female) | Human Ranger, Neutral Good; Str 16 Dex 17 Con 16 Int 13 Wis 14 Cha 11; memorizes magic missile, shield, mirror image, entangle, faerie fire, barkskin |
| Hrolf Granitehand (male) | Dwarf Fighter, Lawful Neutral; Str 18 Dex 12 Con 18 Int 9 Wis 10 Cha 8 |
| Ilona Dawnmere (female) | Human Cleric, Lawful Good; Str 13 Dex 10 Con 15 Int 12 Wis 18 Cha 14; memorizes bless x2, cure light wounds x4, protection from evil x2, hold person x4, silence 15' radius, spiritual hammer x2, resist fire, dispel magic x2, prayer x2, remove curse, cure disease, cure blindness, cure serious wounds x4, neutralize poison, protection from evil 10' radius, flame strike, cure critical wounds, raise dead, heal, blade barrier |
| Varis Quillon (male) | Human Magic-User, Neutral Good; Str 9 Dex 16 Con 13 Int 18 Wis 12 Cha 11; memorizes magic missile x4, shield, stinking cloud x2, mirror image x2, invisibility, fireball x2, lightning bolt, haste, dispel magic, ice storm x2, minor globe of invulnerability, fire shield, cone of cold x3, cloudkill, disintegrate, globe of invulnerability, delayed blast fireball |
| Tobble Fennick (male) | Gnome Thief, Neutral; Str 12 Dex 18 Con 15 Int 13 Wis 10 Cha 9 |

## Treasures of the Savage Frontier (`TREASURE.json`)

Original rules only. Each starts with 22,600 experience and 200 platinum: the
paladin reaches level 4, the ranger, fighter, cleric and magic-user 5, the
thief 6. Its battle axe takes both hands, so the dwarf carries no shield.

| Name | Original rules |
|---|---|
| Brenna Hawkmoor (female) | Human Paladin, Lawful Good; Str 17 Dex 12 Con 15 Int 11 Wis 14 Cha 17; Long Sword, Plate Mail, Shield |
| Oswin Greaves (male) | Human Ranger, Chaotic Good; Str 16 Dex 16 Con 15 Int 13 Wis 14 Cha 10; Long Sword, Scale Mail, Long Bow (packed), Arrows x40 (packed) |
| Dain Ironfold (male) | Dwarf Fighter, Neutral Good; Str 18 Dex 11 Con 18 Int 8 Wis 11 Cha 7; Battle Axe, Banded Mail |
| Halvard Penn (male) | Human Cleric, Neutral Good; Str 14 Dex 10 Con 15 Int 11 Wis 18 Cha 13; Mace, Chain Mail, Shield; memorizes bless x2, cure light wounds x3, hold person x3, silence 15' radius, spiritual hammer, dispel magic, prayer |
| Neris Silverfrond (female) | Elf Magic-User, Chaotic Good; Str 8 Dex 17 Con 12 Int 18 Wis 13 Cha 12; Quarterstaff, Dagger (packed); chooses burning hands, charm person, magic missile, shield, sleep, mirror image, stinking cloud and fireball at creation; memorizes magic missile x2, sleep, shield, stinking cloud, mirror image, fireball |
| Quill Bramblefoot (male) | Halfling Thief, Neutral; Str 11 Dex 18 Con 15 Int 12 Wis 10 Cha 10; Short Sword, Leather Armor, Sling (packed) |

## Unlimited Adventures (`UA.json`)

A design's party is made under the kit's rules with the design's own start
(its game record's experience, platinum, gems, jewelry and set of
equipment, as each new character of the design gets them,
`ua::outfit_new_character`), so the file lists no items: the design arms
them. Its casters memorize only first-level spells, which a design starting
its characters at level 1 still lets them. A design plays by the original
rules only; the SRD characters are there as in every file.

| Name | Original rules | SRD 5.2.1 |
|---|---|---|
| Garrick Thornwall (male) | Human Paladin, Lawful Good; Str 17 Dex 12 Con 16 Int 10 Wis 14 Cha 17 | Human Paladin, Lawful Good, Soldier; rolled Str 15 Dex 12 Con 14 Int 10 Wis 13 Cha 15 (+2 Strength, +1 Constitution); spells bless, cure wounds |
| Dagna Ironvein (female) | Dwarf Fighter, Lawful Neutral; Str 18 Dex 13 Con 17 Int 9 Wis 11 Cha 9 | Dwarf Fighter, Lawful Neutral, Soldier; rolled Str 15 Dex 13 Con 15 Int 9 Wis 11 Cha 9 (+2 Strength, +1 Constitution) |
| Bertram Ashby (male) | Human Cleric, Neutral Good; Str 14 Dex 10 Con 15 Int 11 Wis 17 Cha 13; memorizes cure light wounds | Human Cleric, Neutral Good, Acolyte; rolled Str 14 Dex 10 Con 14 Int 11 Wis 15 Cha 12 (+2 Wisdom, +1 Charisma); spells guidance, sacred flame, resistance, bless, cure wounds, guiding bolt, shield of faith |
| Maelis Starfall (female) | Elf Fighter/Magic-User, Chaotic Good; Str 16 Dex 17 Con 13 Int 16 Wis 10 Cha 12; memorizes sleep | Elf Fighter, Chaotic Good, Soldier; rolled Str 14 Dex 15 Con 13 Int 13 Wis 10 Cha 12 (+2 Dexterity, +1 Strength) |
| Pell Quickfoot (male) | Halfling Thief, Neutral; Str 11 Dex 18 Con 14 Int 12 Wis 10 Cha 10 | Halfling Rogue, Neutral, Criminal; rolled Str 10 Dex 15 Con 13 Int 12 Wis 10 Cha 10 (+2 Dexterity, +1 Constitution) |
| Ilsabet Vane (female) | Human Magic-User, Neutral Good; Str 9 Dex 15 Con 13 Int 17 Wis 12 Cha 11; memorizes sleep | Human Wizard, Neutral Good, Sage; rolled Str 8 Dex 14 Con 13 Int 15 Wis 12 Cha 11 (+2 Intelligence, +1 Constitution); spells fire bolt, ray of frost, shocking grasp, magic missile, shield, sleep, mage armor, burning hands, detect magic |

## Champions of Krynn (`COK.json`)

Original rules only. The knights start at level 1 in the Crown, the others
at levels 1 to 3 of each class; only the knights get creation's equipment
(plate mail, long sword and shield, packed), and the party its steel.

Why: the game's own journal asks for a kender (only a kender can taunt), a
knight (some adventures need one) and a mix of clerics, mages, thieves and
fighters, and its two sample parties are built of elf multiclass characters
around one knight. Players' advice agrees on knights at the front, usually
two; elves for their magic resistance and level limits, Qualinesti most;
two-class characters, which go further than one class and level faster than
three; a kender cleric/thief; and Majere (turning undead), Mishakal (healing)
and Kiri-Jolith (to hit) as the clerics' gods. The party is close to the CRPG
Addict's, with the fighter/Red mage of the journal's second sample and the
GOG thread's.

Sources: the *Champions* Adventurer's Journal, "Building a Successful Party";
<https://crpgaddict.blogspot.com/2013/08/game-112-champions-of-krynn-1990.html>;
<https://gog.com/forum/dungeons_dragons_krynn_series/need_opinions_on_party>;
<https://gog.com/forum/dungeons_dragons_krynn_series/champions_of_krynn_starter_questions/page3>.

| Name | Original rules |
|---|---|
| Corwen Ashdown (male) | Human Knight of Solamnia, Lawful Good; Str 18 Dex 14 Con 17 Int 10 Wis 13 Cha 15 |
| Elsabet Marrow (female) | Human Knight of Solamnia, Lawful Good; Str 17 Dex 13 Con 16 Int 11 Wis 14 Cha 14 |
| Thalindra Vael (female) | Silvanesti Elf Cleric/Ranger, cleric of Kiri-Jolith, Neutral Good; Str 16 Dex 17 Con 15 Int 13 Wis 16 Cha 12; memorizes bless, cure light wounds x2, detect magic (her god's) |
| Ilyan Sorrowind (male) | Qualinesti Elf Cleric/Magic-User (White Robe), cleric of Majere, Lawful Good; Str 12 Dex 16 Con 14 Int 17 Wis 16 Cha 11; memorizes bless, cure light wounds x2, protection from evil, magic missile, sleep, silence 15' radius (his god's) |
| Faelar Quinn (male) | Qualinesti Elf Fighter/Magic-User (Red Robe), True Neutral; Str 17 Dex 17 Con 15 Int 17 Wis 10 Cha 11; memorizes magic missile, sleep |
| Pip Thistledown (male) | Kender Cleric/Thief, cleric of Mishakal, Neutral Good; Str 12 Dex 18 Con 15 Int 11 Wis 16 Cha 12; memorizes bless, cure light wounds x2, and his god's remove curse, bless and charm person |

## Death Knights of Krynn (`DKK.json`)

Original rules only. Each starts at the game's experience: the knight and
the cleric at level 7, the others at levels 6 to 8 of each class, each with
creation's equipment by class, readied.

Why: players mostly bring their *Champions* party, and say a new party is no
weaker. Their advice for this game: add a single-class neutral cleric of
Shinare, the only cleric who reaches the seventh-level spells (Restoration,
against the many level-draining undead); keep the kender for its taunt and
its blunt hoopak's backstab; and carry more mages. The journal repeats
*Champions*' advice and sample parties, whose Silvanesti cleric of Majere /
fighter / White mage, Qualinesti fighter / Red mage, half-elf ranger /
cleric of Majere and kender cleric of Mishakal / thief the party takes.

Sources: the *Death Knights* Adventurer's Journal, "Building a Successful
Party"; <https://www.gog.com/forum/dungeons_dragons_krynn_series/party_tips_for_dkk/post1>;
<https://crpgaddict.blogspot.com/2015/08/death-knights-of-krynn-good-but-still.html>;
<https://gog.com/forum/dungeons_dragons_krynn_series/need_opinions_on_party>.

| Name | Original rules |
|---|---|
| Bertrand Halloway (male) | Human Knight of Solamnia, Lawful Good; Str 18 Dex 13 Con 17 Int 10 Wis 14 Cha 15 |
| Oriane Westmarch (female) | Human Cleric of Shinare, True Neutral; Str 13 Dex 12 Con 15 Int 12 Wis 18 Cha 13; memorizes bless x2, cure light wounds x4, hold person x3, silence 15' radius, spiritual hammer x2, dispel magic, prayer x2, cure disease, cure serious wounds x2, charm person (her god's) |
| Sylvar Nightbloom (male) | Silvanesti Elf Cleric/Fighter/Magic-User (White Robe), cleric of Majere, Neutral Good; Str 16 Dex 17 Con 14 Int 17 Wis 15 Cha 12; memorizes bless, cure light wounds x4, hold person x2, spiritual hammer, silence 15' radius, dispel magic, prayer, magic missile x3, shield, stinking cloud x2, fireball, lightning bolt, silence 15' radius (his god's) |
| Kaelin Thornbrook (female) | Qualinesti Elf Fighter/Magic-User (Red Robe), True Neutral; Str 16 Dex 18 Con 14 Int 17 Wis 11 Cha 12; memorizes magic missile x3, shield, mirror image x2, invisibility, haste, hold person, ice storm |
| Renna Larkspur (female) | Half-Elf Cleric/Ranger, cleric of Majere, Neutral Good; Str 17 Dex 15 Con 16 Int 13 Wis 16 Cha 12; memorizes bless, cure light wounds x4, hold person x3, spiritual hammer, silence 15' radius, dispel magic, prayer, cure serious wounds, silence 15' radius (her god's) |
| Fidget Applethorn (male) | Kender Cleric/Thief, cleric of Mishakal, Neutral Good; Str 12 Dex 18 Con 15 Int 12 Wis 16 Cha 11; memorizes bless, cure light wounds x4, hold person x2, spiritual hammer x2, silence 15' radius, prayer, remove curse, cure serious wounds, and his god's remove curse, bless and charm person |

## The Dark Queen of Krynn (`DQK.json`)

Original rules only. Each starts at the game's experience: the knight at
level 11, the magic-user at 12, the others at levels 8 to 10 of each class,
each with creation's equipment by class, readied.

Why: the players' party for this game is a human knight, a single-class
human White mage (it reaches the high levels sooner, with Delayed Blast
Fireball and Globe of Invulnerability), a Qualinesti cleric/ranger (Hit
Points, damage against large creatures, early mage spells) and up to three
Qualinesti fighter/Red mages (Fire Shield against the many fireballs, and the
Red Robe's spells for melee). They agree that thieves and kender fall off
here: backstabs are risky, many foes resist the taunt, and locks can be
bashed. The journal calls the cleric/fighter/magic-user the ultimate
multi-purpose character and clerics essential for healing, so the third Red
mage is a Qualinesti cleric of Shinare / fighter / Red mage, as in the
earlier journals' samples, and the cleric/ranger serves Mishakal.

Sources: the *Dark Queen* Adventurer's Journal, "Building a Successful
Party"; <https://gog.com/forum/dungeons_dragons_krynn_series/general_tips_abyss_warning>;
<https://crpgaddict.blogspot.com/2020/09/game-382-dark-queen-of-krynn-1992.html>.

| Name | Original rules |
|---|---|
| Gareth Stonebridge (male) | Human Knight of Solamnia, Lawful Good; Str 18 Dex 14 Con 17 Int 11 Wis 14 Cha 15 |
| Celestine Avar (female) | Human Magic-User (White Robe), Neutral Good; Str 9 Dex 16 Con 14 Int 18 Wis 13 Cha 12; memorizes magic missile x4, shield, stinking cloud x3, detect invisibility, fireball x2, dispel magic, hold person, fire shield x2, minor globe of invulnerability, ice storm, cone of cold x3, cloudkill, globe of invulnerability x3, delayed blast fireball, power word stun, Otto's irresistible dance |
| Rowan Ashvale (male) | Qualinesti Elf Cleric/Ranger, cleric of Mishakal, Neutral Good; Str 17 Dex 16 Con 16 Int 13 Wis 16 Cha 12; memorizes bless x2, cure light wounds x4, hold person x3, silence 15' radius, spiritual hammer x2, dispel magic, prayer, remove curse, cure serious wounds x2, neutralize poison, cure critical wounds, flame strike, magic missile, and his god's remove curse, bless and charm person |
| Aerin Duskwood (female) | Qualinesti Elf Fighter/Magic-User (Red Robe), True Neutral; Str 17 Dex 18 Con 14 Int 17 Wis 10 Cha 12; memorizes magic missile x4, shield, sleep, mirror image x2, stinking cloud x2, fireball, haste, lightning bolt, fire shield x2, cone of cold, iron skin, disintegrate |
| Talan Silverbough (male) | Qualinesti Elf Fighter/Magic-User (Red Robe), True Neutral; Str 17 Dex 17 Con 15 Int 18 Wis 11 Cha 10; memorizes magic missile x4, shield, sleep, mirror image x2, stinking cloud x2, fireball x2, slow, fire shield, ice storm, cone of cold x2, disintegrate |
| Ilaria Starbrook (female) | Qualinesti Elf Cleric/Fighter/Magic-User (Red Robe), cleric of Shinare, True Neutral; Str 16 Dex 17 Con 14 Int 17 Wis 16 Cha 12; memorizes bless, cure light wounds x5, hold person x3, silence 15' radius, spiritual hammer x2, dispel magic, prayer, remove curse, cure serious wounds x2, magic missile x4, shield, mirror image, stinking cloud x2, fireball x2, haste, fire shield, ice storm, charm person (her god's) |

## Buck Rogers: Countdown to Doomsday (`buck-rogers-countdown-to-doomsday.json`)

Original rules only, at level 2 with 1,000 credits each.

Why: the game's log book asks every team for at least one Rocketjock, one
Medic and one Engineer, and names the skills a team needs: medical skills,
Pilot Rocket, engineering skills such as Jury Rig for space combat, Maneuver
in Zero-G and Battle Tactics. Players agree on Desert Runners as the
Warriors (their Strength and Constitution; Strength matters more here, since
nothing raises it and heavy gear needs it) and often the Rocketjock,
Tinkers as the Medic and the Engineer (the only careers they may take, with
their Tech), one of each of the three careers the log book asks for, at
most one Rogue, and the rest Warriors. The Rogue is a Martian, as the CRPG
Addict's was, for the Dexterity and Charisma a Rogue needs. Players
specialize their Warriors in needle guns; another says the mono sword does
as well in a strong hand, so the second Warrior takes it. Navigation and
Astrogation need more general points in Mathematics and Astronomy than
creation gives, so no one starts with them.

Sources: the *Countdown* log book, "Careers and Races Mix" and "Skills Mix";
<https://gog.com/forum/forgotten_realms_collection/buck_rogers_party_help>;
<https://crpgaddict.blogspot.com/2013/12/game-126-buck-rogers-countdown-to.html>;
<https://lparchive.org/Buck-Rogers-Countdown-to-Doomsday/Update%202>.

| Name | Original rules |
|---|---|
| Rhea Kastor (female) | Desert Runner Warrior; Str 20 Dex 17 Con 18 Int 9 Wis 10 Cha 8 Tech 8; body icon 16; specializes in the Needle Gun; skills Battle Tactics 30, Maneuver in Zero-G 30, Leadership 20, Climb 20, Intimidate 20 |
| Brakk Torvin (male) | Desert Runner Warrior; Str 19 Dex 16 Con 19 Int 10 Wis 11 Cha 7 Tech 9; body icon 23; specializes in the Mono Sword; skills Maneuver in Zero-G 30, Demolitions 30, Notice 20, Climb 20, Acrobatics 20 |
| Dax Morrow (male) | Desert Runner Rocketjock; Str 15 Dex 18 Con 15 Int 13 Wis 10 Cha 12 Tech 11; body icon 24; skills Pilot Rocket 30, Use Jetpack 20, Pilot Fixed Wing 15, Maneuver in Zero-G 15, Sensor Operation 20, Commo Operation 20 |
| Tikka Bolt (female) | Tinker Medic; Str 9 Dex 18 Con 13 Int 15 Wis 17 Cha 10 Tech 17; body icon 17; skills Treat Light Wounds 30, Treat Serious Wounds 20, Diagnose 15, Treat Poisoning 15, First Aid 20, Library Search 20 |
| Nix Sprocket (male) | Tinker Engineer; Str 12 Dex 17 Con 14 Int 15 Wis 11 Cha 9 Tech 20; body icon 17; skills Repair Electrical 20, Repair Mechanical 20, Jury Rig 20, Repair Nuclear Engine 20, Mathematics 10, Programming 30 |
| Sable Orrin (female) | Martian Rogue; Str 12 Dex 19 Con 14 Int 13 Wis 12 Cha 16 Tech 13; body icon 25; skills Bypass Security 20, Open Lock 20, Move Silently 15, Hide in Shadows 10, Fast Talk/Convince 15, Intimidate 20, Shadowing 20 |

## Buck Rogers: Matrix Cubed (`buck-rogers-matrix-cubed.json`)

Original rules only, at level 7 with 1,000 credits each and the skills
*Matrix Cubed*'s creation presets for each career.

Why: the log book repeats *Countdown*'s advice. Players mostly bring their
*Countdown* team and propose no other, so the team is *Countdown*'s
composition (one player who changed his would trade a second Medic for a
Warrior; this team has one Medic). Commenters on the CRPG Addict's posts
call the needle gun the weapon to carry here, for its burst and because
chaff and aerosol do not foul it, and say a Warrior needs three ranks in it,
so each Warrior takes all three of creation's specializations in it.

Sources: the *Matrix Cubed* log book, "Careers and Races Mix" and "Skills
Mix"; <https://crpgaddict.blogspot.com/2020/08/game-374-buck-rogers-matrix-cubed-1992.html>;
<https://crpgaddict.blogspot.com/2020/09/buck-rogers-matrix-cubed-won-with.html>;
<https://www.cyberly.org/game-cheats/pc-walkthroughs/buck-rogers-2-matrix-cubed.html>;
<https://gog.com/forum/forgotten_realms_collection/buck_rogers_party_help>.

| Name | Original rules |
|---|---|
| Varga Stroud (male) | Desert Runner Warrior; Str 20 Dex 16 Con 19 Int 9 Wis 10 Cha 8 Tech 9; body icon 23; specializes in the Needle Gun x3 |
| Kesh Talon (female) | Desert Runner Warrior; Str 19 Dex 17 Con 18 Int 10 Wis 11 Cha 7 Tech 8; body icon 31; specializes in the Needle Gun x3 |
| Orla Quint (female) | Desert Runner Rocketjock; Str 15 Dex 18 Con 16 Int 13 Wis 11 Cha 12 Tech 10; body icon 16 |
| Fizz Coggle (male) | Tinker Medic; Str 10 Dex 18 Con 13 Int 16 Wis 17 Cha 9 Tech 16; body icon 17 |
| Tock Ratchet (female) | Tinker Engineer; Str 12 Dex 18 Con 14 Int 15 Wis 10 Cha 10 Tech 20; body icon 17 |
| Lyse Marrin (female) | Martian Rogue; Str 11 Dex 19 Con 13 Int 14 Wis 12 Cha 17 Tech 12; body icon 25 |

## Open choices

- *Pool of Radiance*'s elf fighter/magic-user, Sylvaine, is an SRD Fighter:
  the SRD has no multiclass character at level 1.
- The SRD has no holy symbols or spellbooks as items, so its casters carry
  none; the original rules have none either.
- Hit Points under the original rules come from the game's own roll; *Pool of
  Radiance*'s magic-user, Corvin, starts with few, as a first-level
  magic-user often does.
- The *Buck Rogers* games start every new Tinker with body icon 17, which
  both Tinkers of each team keep.
- The *Krynn* games' sample parties also list a dwarf ranger and a human
  cleric of Majere; players call dwarves weak picks (their Dexterity limit
  costs a point of Armor Class), so no party has one.
- *The Dark Queen*'s magic-user knows one sixth-level spell, Globe of
  Invulnerability, so she memorizes it three times.
