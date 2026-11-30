# Curse of the Azure Bonds: cluebook audit (2026-11-30)

The original *Curse of the Azure Bonds* cluebook (`~/GoldBox/docs/CURSE`, kept
out of the repository) was compared, entry by entry, with what OpenGoldBox
plays at 719f00e34. The cluebook is used for facts only; nothing here is
quoted from it. Where the cluebook and the original disagree, the
reconstructed source (`~/GoldBox/original_src/curse-of-the-azure-bonds`) and
the player's own files decide.

OpenGoldBox plays *Curse* from the original's own scripts, maps, creatures
and items, so every event the cluebook describes is in the game's data. What
can be missing is the engine's side: a command or operand form the host
refuses (the event is rolled back and never happens), a rule or item power
it lacks, or behaviour that differs from the original. Every script command
and operand form *Curse* uses was inventoried; the host runs all of them but
the ones listed under **Broken events**.

Cluebook areas: A Tilverton, B the Thieves' Guild, C the sewers, D the Fire
Knife hideout, E Haptooth, F the Cave of the Dracolich, G the Wizard's Tower,
H Yulash, I the Pit of Moander, J Zhentil Keep, K the Shrine of Bane, L the
Cave of the Beholder, M the Burial Glen, N the ruins of Myth Drannor, O the
Grand Ruined Temple, P the Overland, Q to Z the optional dungeons and ruins.
Scripts are named `ECLdisk:record`, addresses are the script's own.

## Broken events (the engine refuses them)

| Cluebook | What breaks | Where | Original |
|---|---|---|---|
| F6, the Salamander Cavern and its six casks | FIND SPECIAL 20 is refused for *Curse*: the salamanders' fight and every cask roll back. Lost: Gauntlets of Dexterity, the only Long Sword +2 Dragon Slayer, a Mace +3, a scroll of protection from dragon breath, two random items | ECL5:50 0x824D, 0x83BE; `phlan_session.cpp` case 63 | Sets the equal flag when the selected member has effect 20, the Resist Fire *spell* (item effect 61 does not count) |
| K3, the Shrine's altar trap door (Detect Trap); L4, the dead elf's pouch (Find Traps) | SPELL 22 (Find Traps) is refused: only Knock is answered for *Curse* | ECL4:33 0x8E2A, ECL4:34 0x879F | Finds a member with Find Traps memorized and writes its place (255 for none) and the member; the script spends it, then rolls the disarm against the record's remove-traps byte |
| P, Dagger Falls' bar ("Do you go?" answered No) | SETUP MONSTER asks for sprite 18, which SPRIT1 lacks; the fight rolls back | ECL1:80 0x8A48 | Loads a distant sprite only in the 3D view; the wilderness shows none |

## Rules the engine lacks or plays differently

| Cluebook | OpenGoldBox | Original |
|---|---|---|
| Fights the party may lose without dying: the guards' first wave (A9), the sewer and hideout checkpoints (C1, C2, D), the cave's guards, patrols and Crimdrac (F, F14), Yulash's spies and Red Plumes (H1, H4, H5), the Pit's push-back fights (I5), Zhentil Keep's street fights, court, trial and arena (J, J7, J8, J11) | A lost fight ends the game; cell 7EE6h is read only for *Buck Rogers* | With 7EE6h set, a lost fight leaves the fallen at 1 Hit Point, writes 80h to the fight's result and the script goes on to jail, robbery, the brig, capture or the court (`postcbt.pas`) |
| Script to-hit changes: Burly's Symbol of Pain (G3), dark elves in the light (E), Daemir's blessing or curse, which reaches the final battle (M3, O18), the spider nests (M17), the Shadowdale dungeon's dragons (Q) | Cells 7F70h (monsters) and 7F71h (party) are ignored for *Curse* | Added to every attack roll (`fxengine.pas`) |
| The member's class and magic-user level: the explosive rune paper (G7, so the spike trap G9 always springs), the sphere duel (G13), the Commander's judgement of class (H, item E) | Read as 0 | Served from the record (`eclmenu.pas`, SpecialReadZ1) |
| The member's status, in loops over the party (H10, H11) and WHO | 1 alive, 0 dead | 1 able to act, 80h dead or unconscious, 0 no such member |
| Robbery: the sewer surrender (C1, C2), cave patrols (F), Burly's bribe (G5), the sphere (G13), the trial (J) | Coins only, as decided for *Pool of Radiance* under the SRD (PODOL-1) | Also a chance on each item, by its weight |
| Shop prices: Zhentil Keep's inflated shops (J3 to J5), Dagger Falls to bond-bearers, Oxam's magic shop, Ashabenford, Voonlar, Phlan, Yulash | List price everywhere | Scaled by cell 7F6Dh (÷16 to ×8); any other value leaves the price unset, an original bug |
| Journeys take days (P) | ECL CLOCK's amount × 6 seconds | Unit 4 is a day |
| Whole-party script damage (S8 and others) | Rolled for each member | One roll for the party |
| The win (O18) | The ending's text; play goes on | Heals and raises everyone, opens training in any class, offers a save and returns to the menu |
| Tirsheya the rakshasa (N1) | Joins and stays: the script's rename of his record is dropped, so the DUMP after the fight finds no one | Leaves after the fight |
| Zhentil Keep's pickpocket (not a key) | Record byte A5h is read as picking locks | In *Curse* it is picking pockets |
| The margoyles' rocks (N7) | Reported as arrows | Rocks |
| Change of class (the cluebook's sample parties all rely on it) | None | The party menu's class change; the earlier class's powers return once the new level passes it |
| Camp Fix | Only in *Secret* and *Treasures* | Casts every cure, heals in party order, can be repeated |
| Magic-user spells in armor | No test | A human with armor readied cannot cast magic-user spells in combat unless a ranger above level 8 |
| Reading scrolls | Anyone | A magic-user or cleric (now or before a change of class), or a thief above level 9 at 75% |
| Backstab | *Pool of Radiance*'s rule | *Curse*'s: ×2 at levels 1 to 4 up to ×4 at 9 to 12, no armor limit, the defender of man size or smaller, rear Armor Class 4 worse, and the defender turns only for its first attacker |
| Fire Shield | Makes its caster immune to lightning and never strikes back | Strikes back at melee attackers |
| Wand of Defoliation | Other creatures save or take full damage | Other creatures always take half |
| Characters from earlier games | Fixed 2026-11-30: OpenGoldBox's *Pool of Radiance* saves, and the original *Pool of Radiance*'s and *Curse*'s saved characters and saved games ([games/curse.md](../games/curse.md#characters-from-the-original-games)); *Hillsfar*'s are not read, by the user's choice ([DEVIATIONS.md](../DEVIATIONS.md#party-and-parley)) | Also the original *Pool of Radiance*'s and *Hillsfar*'s files, and *Curse*'s own saved characters |

## Item powers not played

| Cluebook item | Power missing |
|---|---|
| Ring of Wizardry | Doubled magic-user spells |
| Gauntlets of Dexterity (F6), Girdle of Storm Giant Strength, ioun stones (B2), Girdle of the Dwarves, Gloves of Thievery | Their scores and thief skills |
| Robe of Powerlessness, Hat of Stupidity, Gauntlets of Fumbling | Their lowered scores (their curses do hold) |
| Flame Tongue, Frost Brand, Dragon Slayer, Sword of Berserking | Their bonuses against creature types, fire, berserking |

## Present and working

Every bond and artifact (script flags, all reached by the earned route);
creation, Modify, experience bonuses, level limits and Constitution Hit
Points; paladins' Protection from Evil (on the paladin alone, as the original
gives it; the cluebook overstates it), Lay on Hands and Cure Disease; rangers
against giants; deployment, free attacks, adjacent missiles and interrupted
casters; every spell the cluebook names; every shop, temple, training hall
and inn on the route; Alias, Dragonbait and Akabar; the Commander's judgement
apart from class; every Overland encounter, town and dungeon entrance;
Oxam's Tower, its dungeon and caverns; the dungeons below Shadowdale,
Ashabenford and Essembra and the ruins of Voonlar, Phlan, Teshwave and
Hillsfar; the Dust of Disappearance, the Necklace of Missiles, the wands,
bracers, Cloak of Displacement and the royal treasures' blessed quarrels.
The code wheel's question at the Overland's bridge is passed without asking,
as Pool's rune scrolls are (SOKAL-1).

The cluebook is wrong in places, and the game follows the original's data:
the Bracers AC 2 are Dracandros's, not the Yulash mage's; the dying man's
cache holds a Long Sword +5, not +3; the Road of Moander's lair does hold
treasure; the trial takes 95% of the money, not 90%.

## Not reached by any test

The guild's rooms (B2 to B4, B6), the Shrine's rooms (K1 to K4, K8, the
refusal at K9), the tower (map 51: the walk's party dies to the roof's
dragons), the cave beyond its entrance, Tirsheya, the court and trial, and
every optional area (R to Z and the Overland's Search, Inn, Bar and Patrol
Forest).
