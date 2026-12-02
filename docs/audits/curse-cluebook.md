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

None now. The three this audit found play as the original's do since
2026-11-30 (see Fixed below).

## Rules the engine lacks or plays differently

| Cluebook | OpenGoldBox | Original |
|---|---|---|
| Fights the party may lose without dying: the guards' first wave (A9), the sewer and hideout checkpoints (C1, C2, D), the cave's guards, patrols and Crimdrac (F, F14), Yulash's spies and Red Plumes (H1, H4, H5), the Pit's push-back fights (I5), Zhentil Keep's street fights, court, trial and arena (J, J7, J8, J11) | Fixed (2026-11-30): as the original; was a lost fight ending the game | With 7EE6h set, a lost fight leaves the fallen at 1 Hit Point, writes 80h to the fight's result and the script goes on to jail, robbery, the brig, capture or the court (`postcbt.pas`) |
| Script to-hit changes: Burly's Symbol of Pain (G3), dark elves in the light (E), Daemir's blessing or curse, which reaches the final battle (M3, O18), the spider nests (M17), the Shadowdale dungeon's dragons (Q) | Fixed (2026-11-30): added to the fight's attack rolls (`curse_script_tests`, Moander's dragons); were ignored for *Curse* | Added to every attack roll (`fxengine.pas`) |
| Shop prices: Zhentil Keep's inflated shops (J3 to J5), Dagger Falls to bond-bearers, Oxam's magic shop, Ashabenford, Voonlar, Phlan, Yulash | Fixed (2026-11-30): scaled as the original, an unnamed scale charging the list price; was the list price everywhere | Scaled by cell 7F6Dh (÷16 to ×8); any other value leaves the price unset, an original bug |
| The win (O18) | Fixed (2026-11-30, 2026-12-02): heals and raises everyone, opens the training hall for every class (an option, on by default), banks the winning party and plays on (the user's choice: no quit) | Heals and raises everyone, opens training in any class, offers a save and returns to the menu |
| Change of class (the cluebook's sample parties all rely on it) | Fixed 2026-11-30: the training hall's list offers it to a human, and the earlier class counts again once the new one passes it (ORIGINAL-RULES.md, Curse) | The party menu's class change; the earlier class's powers return once the new level passes it |
| Camp Fix | Fixed 2026-11-30: the camp dialog's Fix, as Curse's | Casts every cure, heals in party order, can be repeated |
| Magic-user spells in armor | Fixed 2026-11-30 | A human with armor readied cannot cast magic-user spells in combat unless a ranger above level 8 |
| Reading scrolls | Fixed 2026-11-30 | A magic-user or cleric (now or before a change of class), or a thief above level 9 at 75% |
| Backstab | Fixed 2026-11-30 | *Curse*'s: ×2 at levels 1 to 4 up to ×4 at 9 to 12, no armor limit, the defender of man size or smaller, rear Armor Class 4 worse, and the defender turns only for its first attacker |
| Characters from earlier games | Fixed 2026-11-30: OpenGoldBox's *Pool of Radiance* saves, and the original *Pool of Radiance*'s and *Curse*'s saved characters and saved games ([games/curse.md](../games/curse.md#characters-from-the-original-games)); *Hillsfar*'s are not read, by the user's choice ([DEVIATIONS.md](../DEVIATIONS.md#party-and-parley)) | Also the original *Pool of Radiance*'s and *Hillsfar*'s files, and *Curse*'s own saved characters |

## Fixed since the audit (2026-11-30)

Each is played from the original's own script in
[curse_script_tests.cpp](../../tests/curse_script_tests.cpp).

| Cluebook | Now |
|---|---|
| F6, the Salamander Cavern's casks (ECL5:50 0x824D, 0x83BE) | FIND SPECIAL 20 asks for Resist Fire on the selected member: the casks open and give their items |
| K3, the Shrine's altar trap door; L4, the dead elf's pouch (ECL4:33 0x8E2A, ECL4:34 0x879F) | SPELL finds Find Traps and the script's write spends it; the pouch's write into the record's name, a slip in the original, spends it too (Bugs); the disarm reads the remove-traps byte |
| P, Dagger Falls' bar (ECL1:80 0x8A48) | No distance sprite out of the 3D view: the fight begins |
| The member's class and magic-user level (G7, G9, G13, H item E) | Served from the record; the Commander judges the selected member, the original's current character |
| The member's status (H10, H11, WHO) | 1 able to act, 80h dead, unconscious or stone, 0 no such member |
| Robbery (C1, C2, F, G5, G13, J) | Items too, each by its own weight (the original's lowered chance for the rest of the pack is a slip: Bugs, DEVIATIONS) |
| Journeys take days (P) | ECL CLOCK's second operand is its unit, 4 days |
| Whole-party script damage (S8 and others) | One roll for the party, in *Pool of Radiance* as well, whose EclDamage is the same |
| Tirsheya the rakshasa (N1) | The script's name write renames him, and he leaves after the fight |
| Zhentil Keep's pickpocket | Record byte A5h is picking pockets |
| The margoyles' rocks (N7) | Reported as rocks |

## Item powers not played

| Cluebook item | Power missing |
|---|---|
| Girdle of the Dwarves | The Hit Points of its Constitution (its scores are played) |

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
bracers, Cloak of Displacement and the royal treasures' blessed quarrels;
since 2026-11-30 Fire Shield's strike back, the Wand of Defoliation, which
harms only plants (its other targets count as saved, and its save takes
none: the audit's "always take half" misread the save), the Ring of Wizardry, the girdles, gauntlets, ioun
stones, gloves, hat and robe, and the Flame Tongue, Frost Brand, Dragon
Slayer and Sword of Berserking.
The code wheel's question at the Overland's bridge is passed without asking,
as Pool's rune scrolls are (SOKAL-1).

The cluebook is wrong in places, and the game follows the original's data:
the Bracers AC 2 are Dracandros's, not the Yulash mage's; the dying man's
cache holds a Long Sword +5, not +3; the Road of Moander's lair does hold
treasure; the trial takes 95% of the money, not 90%.

## Not reached by any test

The guild's rooms (B2 to B4, B6), the Shrine's rooms (K1, K2, K4, K8, the
refusal at K9), the tower (map 51: the walk's party dies to the roof's
dragons), the cave beyond its entrance, the court and trial, and
every optional area (R to Z and the Overland's Search, Inn and Patrol
Forest; Dagger Falls' bar fight is reached).
