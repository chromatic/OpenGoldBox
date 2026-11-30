# Pool of Radiance: cluebook audit (2026-11-30)

The original *Pool of Radiance* cluebook (`~/GoldBox/docs/POOLRAD`, kept out
of the repository) was compared, entry by entry, with what OpenGoldBox plays
at 719f00e34 under the original rules. The cluebook is used for facts only;
nothing here is quoted from it. Where the cluebook and the original disagree,
the original's own scripts (the player's installed files) and the
reconstructed 1.3 source (`~/src/Unsafe/pool-of-radiance`) decide, and the
game follows them. [cluebook-check.md](cluebook-check.md) is an earlier,
smaller check of the same book.

About 620 claims were checked in nine parts: New Phlan and the Slums; Sokal
Keep, Kuto's Well, Mendor's Library and Podol Plaza; the Cadorna Textile
House, the Temple of Bane and Kovel Mansion; the wilderness, the nomads and
the kobold caves; Sorcerer's Island, the lizard men's keep and the
buccaneers; Zhentil Keep's outpost, Valhingen Graveyard and Stojanow Gate;
Valjevo Castle; and the rules and spell chapters. Since the game plays the
original scripts, nearly every place, meeting, reward and rest rule was
already there. Most of what the audit found was in the engine: a command
form, a record field or a rule that a script relies on. All of it is fixed,
listed below. Many area routes are still tested only with SRD parties.

## Fixed

Scripts are named `ECLdisk:record`, with the script's own addresses.

| Cluebook | Was | Now |
|---|---|---|
| Cadorna's reward for the sealed box | City Hall's shortcut (CADORNA-1) marked the payment due, so the clerk could pay twice | Only the west gate's watch marks it due, as in ECL3:0, and the clerk pays once |
| The inn: rest as long as you like for a platinum piece | One day's rest a coin | Under the original rules the coin opens the camp, to rest any length undisturbed; the SRD keeps one Long Rest a night |
| Hired NPCs take a share of the treasure | They took nothing | After a won fight each NPC who is up takes its record's share of every coin |
| Fleeing a fight | Experience for monsters killed (FLEE-1) | Nothing under the original rules, as the original; FLEE-1 stays for the SRD |
| The nomads, Hassad and his guards fight the kobolds beside the party | They fought for the kobolds | The script's side change (ECL7:17 0x9A74) is applied |
| No magic in the lizard men's keep | The ban (0x49E5) was ignored | Cast and item Use are barred while it holds, under both rules |
| Wizard-locked and barred doors yield to great Strength | Bash could never open them under the original rules | Pool's barred column: Strength 18/91 and up; a weaker member's try takes Bash away until the party moves |
| Thief skills in scripts (Kobold Caves' traps, Kovel's lock, the dry well) | Every byte from 0xA5 read the same chance | Each byte holds its own skill |
| Valjevo's trap door and well | The save (0x9B) and movement (0x11B) were unset | Both are filled; a status of 87h turns a member to stone |
| Saving throws against script damage | Lasting effects (Shield, curses) did not count | They count, as in a fight |
| Encounters sized by the party's power | An SRD-style rating | The original's PARTY STRENGTH rating, dead members included |
| Continue Battle after a won round | Not asked | Asked, as in every game but the Buck Rogers ones |
| Script to-hit changes (the narrow caves, the keep's lizards) | 0x6E70 and 0x6E71 were cleared, never applied | Added to the monsters' and the party's attack rolls in the next fight |
| Attacking an ally | Not under the original rules | A member may; the scripts hear of it (0x6E33) and the NPCs turn hostile |
| The game's speed setting | None | Options: combat speed 0 to 9 |
| Some places hide where the party is | The position and area map always showed | Hidden where the script sets 0x49FB, with an Options switch to always show them (off by default) |
| Camp spells: Find Traps, Detect Magic, Friends, Dispel Magic and others | Combat only, or not castable | Castable in camp as the original allows |
| Detect Magic marks magic items | No mark | Loot and item lists mark them |
| Reading scrolls in camp, and Restoration | Not outside fights | Readable in camp; Restoration gives back a drained level |
| A drained level lowers experience | Experience kept | Lowered to the new level's minimum |
| Random scrolls | Another game's table | Pool's own, spell levels 1 to 3 |
| The tavern free-for-all and the throne room's trolls | The NPC byte a script writes to a staged monster was ignored | Its morale is set from it; under the original rules monsters the script sides with the party fight on its side |

Found on the way:

- An encounter's flight compared an original-rules member's movement
  doubled (24 for a 12), so the party escaped too easily; it now compares the
  original's own figure, in every game.
- Pool's Restoration now raises the class its own spell chooses (the lowest
  level whose next needs least), not the drained one.
- The NPC byte a script writes is the creature's morale (high bit set, the
  low bits halved), not a "berserk" mark as an earlier audit read it.

## Original bugs fixed

Each is in [DEVIATIONS.md](../DEVIATIONS.md) and the Bugs table of
[ORIGINAL-RULES.md](../ORIGINAL-RULES.md#bugs-in-the-original):

- Sokal Keep is safe to rest in once four patrols are beaten, not five.
- Norris's loot still waits for a party that left Kuto's Well before taking it.
- The western wilderness's roll 15 meets the buccaneers; the original sent it
  to their base's door.
- The lizard men's keep counts the giant lizards left from those killed (0x4A5F).
- Stojanow Gate's alarm lasts an hour.
- Kovel Mansion's lock rolls open locks, not pick pockets.
- Valjevo's trap door stones on a failed save, not a good one.
- The backstab multiplier is x2 to level 4, x3 to 8, x4 from 9 (BACKSTAB-1).
- The NPCs' treasure share is not cut to a byte.
- The lizard men's keep's ban also stops the computer's casting.

## Where the cluebook differs from the original

The game plays these as the original does. Among them:

- Kovel Mansion's boat also goes to the bay's north side.
- The temple's wooden holy symbol is Tyr's; Tempus's is iron.
- Every room in the Slums is safe to rest in, beaten or not.
- Thief skills never depend on armor; only backstab asks for leather.
- Dirten is a level-5 cleric whose record reads human.
- Search mode does not help find Kovel's traps; the party's best chance does.
- Kuto's Well's scorpions are all huge ones.
- Distance from the kobold caves does not change the patrols' odds.
- Stojanow Gate has no guards to fight; forcing it brings boulders.
- City Hall gives no crown-jewel item.
- Zhentil Keep's outpost has no barracks fight and no event in its towers.
- In the graveyard, the undead's number follows the party's strength, not
  the time spent there.
- A Raise Dead at the temple also cures poison.

## Kept by earlier decisions

- Robbery takes coins only (PODOL-1; the user's choice).
- Armor slows by its load (2026-11-12).
- Animate Dead is cast in combat only (2026-11-30).
- The code-wheel check is skipped ([DEVIATIONS.md](../DEVIATIONS.md)).
