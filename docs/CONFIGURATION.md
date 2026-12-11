# First-run setup and configuration

The packaged game saves `settings.cfg` in the player's user data folder, beside
the campaign saves: `%APPDATA%\OpenGold\settings.cfg` on
Windows and `~/Library/Application Support/OpenGold/settings.cfg` on macOS and
`~/.local/share/OpenGold/settings.cfg` on Linux. The game's own folder can be read-only. A `settings.cfg` left beside
`opengoldbox.exe` by an earlier build is no longer read; the first launch asks for
the language and the game folder again.

Earlier builds used Godot's `app_userdata` folder: `%APPDATA%\Godot\app_userdata\OpenGold`,
`~/Library/Application Support/Godot/app_userdata/OpenGold` and
`~/.local/share/godot/app_userdata/OpenGold`. At startup the game moves that
folder's settings, saves and other files into the new one, keeping any file
the new folder already has, and removes the old folder once it is empty.

```ini
[game]
path="D:/Games/POOLRAD/GAME/POOLRAD"
difficulty="normal"

[games]
CURSE="D:/Games/CURSE"

[interface]
language="es"

[combat]
combat_zoom=100
combat_speed=1
encounter_challenge=33
keep_quick="off"

[exploration]
always_show_position="off"

[monsters]
legendary="hard"

[original_shops]
POOLRAD="on"

[darkness_gazes]
DARKNESS="off"

[mines_stay_safe]
SECRET="off"

[ghouls_spare_elves]
GATEWAY="off"

[stone_golem_plus_two]
GATEWAY="off"

[command_every_round]
buck-rogers-countdown-to-doomsday="off"

[empty_helm_dodges]
buck-rogers-countdown-to-doomsday="off"

[boarding_fuel]
buck-rogers-countdown-to-doomsday="on"

[direct_flight]
buck-rogers-countdown-to-doomsday="on"

[course_flown]
buck-rogers-countdown-to-doomsday="off"

[original_movement]
CURSE="on"

[ring_spells]
CURSE="on"

[win_training]
CURSE="on"

[step_time]
CURSE=60

[search_step_time]
CURSE=600

[party_spell_ai]
death_limit=5
hurt_share=50
hurt_chance=50
fight_end_chance=75
party_weight=2.0

[ship_picture_shrinks]
buck-rogers-countdown-to-doomsday="on"

[design_difficulty]
UA="both"

[art]
directory="/Users/you/OpenGoldBox-new-art"
walls="new"
combat="new"
portraits="new"

[gear]
auto_equip="on"
unidentified_magic="skip"

[sound]
effects=100
music=100
```

Use the actual folder containing `START.EXE`, `ITEMS`, and the original `.DAX`
archives, not the Steam launcher directory. Store an absolute folder path.
The supported language codes are `en` and `es`.

After the language, the startup menu offers Continue, Pick game, Options and
Exit to desktop; Pick game shows a button for each game. Choosing a game asks
for its folder the first time:
`[game] path` holds *Pool of Radiance*'s, and `[games]` the others' by their
folder name (`CURSE` for *Curse of the Azure Bonds*, `SECRET` for *Secret of the
Silver Blades*, `GATEWAY` for *Gateway to the Savage Frontier*, `DARKNESS` for
*Pools of Darkness*, `TREASURE` for *Treasures of the Savage Frontier*, `COK`,
`DKK` and `DQK` for the Krynn games, `buck-rogers-countdown-to-doomsday` and
`buck-rogers-matrix-cubed` for the Buck Rogers games). A game
whose folder is not saved, or whose saved folder no longer holds its files, is
looked for by its files, whatever its folder's name: in the folders
`OPENGOLD_GAME_DIR` and `OPENGOLD_GOLDBOX_DIR` name and the three levels of
folders below them, then upward from the game's own folder to the home folder
([TECH.md](TECH.md#finding-the-games-folders)). When it is found, the game
shows the folder and asks whether to use it: **Use this folder** saves it, so
the question comes once; **Choose another folder** opens the folder dialog for
the player to pick one, which is saved. When it is not found, the folder
dialog opens. Loading another game's save in play asks the same way before
that game plays; going back returns to the load screen. Bringing characters
in from an earlier game's save asks the same way before the save is read;
going back returns to the import. A party still takes its portraits and combat
art from *Pool of Radiance*'s files, so choosing another game asks for that
folder too when it is not set ([GAMES.md](GAMES.md)). `--game=` with a game's folder name (`--game=POOLRAD`, `--game=CURSE`, `--game=COK` and so on)
on the command line picks the game without the menu, as the packaged game's own checks
do.

*Unlimited Adventures*' folder (`[games] UA`) is the construction kit's, the
one holding `CKIT.EXE` and `DISK1` to `DISK3`. Choosing it then asks each time
for the design to play, a folder the kit names `NAME.DSN`, offering the last
one, which `[games] UA_DESIGN` keeps; `--game=UA` plays that one without
asking ([games/ua.md](games/ua.md), From the startup menu).

`difficulty` is one of `easy`, `normal`, `hard`, `nightmare` and `infernal`,
easiest first; the default, also used for an unknown value, is `normal`. The
Buck Rogers games add `novice`, below `easy`, and show the levels under
their own names: Novice, Cadet, Trooper, Veteran, Ace and Admiral
([BUCK-ROGERS.md](BUCK-ROGERS.md), Difficulty). Any other game plays `novice`
as `easy`. On
`hard` and above monsters use the potions, wands and scrolls they carry. Each level
also sets how many monsters a fight has and how strong they are ([DIFF-2](SRD-DECISIONS.md#diff-2-2026-11-02-each-level-changes-the-fights-not-only-the-tactics)). The
game reads it when exploration starts or a save is loaded, and new settings
files receive the default. See
[DIFF-1](SRD-DECISIONS.md#diff-1-2026-10-21-difficulty-and-monsters-that-use-their-items).

The in-game menu's **Options** screen (Escape) sets these settings and writes
them at once: under Gameplay `difficulty`, `encounter_challenge`, the
`[gear]` section, `keep_quick`, `combat_speed`, `always_show_position`, `[original_shops]`, `[darkness_gazes]`, `[original_movement]`, `[ring_spells]`, `[win_training]`, `[step_time]`, `[search_step_time]`, `[mines_stay_safe]`, `[ghouls_spare_elves]`, `[stone_golem_plus_two]`, the ship-combat
and solar-map options, `[design_difficulty]` and the `[monsters]` section below; under Interface `language`, which takes effect the
next time the game starts, `combat_zoom`, read when a fight opens, the
`[art]` section below, which takes effect at once, and `[sound]`.

`[sound]` holds the Options screen's two volume sliders (Interface), the same
for every game: `effects` for the games' sound effects (a fight's sounds, the
storm's thunder, footsteps, a title's sound) and `music` for a title's music.
Each is a percentage, 0 (silent) to 100, the default, which is the loudness
the games always played at. A change applies at once to the sounds of the
exploration screen and a fight; the startup menu's title sounds and music take
it the next time they start.

`[art]` chooses between the new art and the original game's (#274): `walls`
for the walls and animated close-ups of the 3D view, `combat` for the creatures in a fight (monsters
and Wild Shape's and summoned forms; party members keep theirs), `portraits`
for the characters' portraits (`original` shows their original head-and-body
portraits). Each is `new` or `original`; the default, also used for any other value, is `new`, and new
settings files receive it. The Options screen's 3D view art, Combat art and
Portraits switch them, redrawing the view or the fight on screen at once. With `new`,
any piece of new art the game cannot load (a wall look, a close-up, a
creature, or the party's combat looks) shows the original art it replaces,
and the game's log names the file it could not load.

The new art is a separate, optional download (`new-art-pack` in the
repository). `directory` names its folder, absolute; the Options screen's
**New art folder** (Interface) chooses it, accepting only a folder holding
the download's `new-art-pack.json`, and the game shows the new art at once,
loading the game in progress again with it. It can change whenever the menu
could load a game, not during a fight or an event. Without a folder, or with
one that is not the new art, the game shows only the original art, whatever
`walls`, `combat` and `portraits` say. The environment variable
`OPENGOLD_NEW_ART_DIR` overrides `directory`; the game's checks and developer tools set it to the
repository's `new-art-pack`.

`[gear]` is auto-equip ([EQUIP-1](SRD-DECISIONS.md#equip-1-2026-11-05-auto-equip-better-gear)):
`auto_equip` is `on` or `off`, and `unidentified_magic` is `skip`, which
leaves an unidentified magic item in the pack, or `equip`. The defaults, also
used for any other value, are `on` and `skip`. The Options screen shows
"Do not equip unidentified magic items" only while auto-equip is on; both take
effect when the menu closes, for the next item a character gains.

`keep_quick` is the Options screen's Keep Quick after a fight. `off`, the
default, also used for any other value, returns every character on Quick to
the player when a fight ends, win, lose or flee; `on` keeps them on Quick for
the next fight, as the original did. The combat screen reads it when a fight
starts.

`combat_speed` is the Options screen's Combat speed, the original's game
speed: 0 to 9, 0 fastest. A fight waits that many times 0.65 seconds after
each action of a monster, an ally or a character on Quick, and 0 waits only
for shots and spells to land. `1`, the default and the original's, also used
for any value that is not a number; a number outside 0 to 9 is taken as the
nearest end. The combat screen reads it when a fight opens.

`[exploration] always_show_position` is the Options screen's Always show the
position. `off`, the default, also used for any other value, hides the party's
coordinates and the area map where the area's script hides them, as the
original does (DEVIATIONS.md, "The position where an area hides it"); `on`
always shows them. It takes effect when the menu closes.

`[original_shops]` is the Options screen's Original shops, one key per game,
named by its folder (`POOLRAD`). `on`, the default, also used for any value
but `off`, keeps the game's shops as they were in the original: the original's
items at their records' values. `off` lets the game's modified shops sell:
Pool of Radiance's New Phlan adds the Rogue's Shop, behind its secret door,
and OpenGoldBox's gear (magic ink, the rogue's kits and poisons) at
OpenGoldBox's prices. Only Pool of Radiance has modified shops so far. It is
read when a game starts or loads.

`[darkness_gazes] DARKNESS` is the Options screen's Darkness's gazes
(the user, 2026-11-15). *Pools of Darkness*'s paralyzing gaze (its effect
114, the gaze spider's) and charming gaze (its 124, the vampires') have
handlers its original registers but no fight runs. `on` plays them as those
handlers describe: the paralyzing gaze holds its target for 10 rounds unless
it saves against paralysis at +3, and the charming gaze casts Charm Person.
`off`, the default, also used for any value but `on`, leaves them doing
nothing, as in the original. The combat screen reads it when a fight
starts.

`[mines_stay_safe] SECRET` is the Options screen's Secret's mines (the user,
2026-12-01). *Secret of the Silver Blades*' mines, and the Temple of Tyr
below them, are safe once Eldamar's soul is freed, but the mayor's thanks
leave its cell at a value their scripts do not know, so they turn dangerous
again ([games/secret.md](games/secret.md), The ending). `off`, the default,
also used for any value but `on`, plays that, as the original. `on` keeps
them safe, as the cluebook says. It takes effect at the party's next step.

`[ghouls_spare_elves] GATEWAY` is the Options screen's Gateway's ghouls (the
user, 2026-12-02). *Gateway to the Savage Frontier*'s ghoul paralyzes with
the hit its giant snake has (its effect 67), elves too. `off`, the default,
also used for any value but `on`, plays that, as the original. `on` spares
elves the ghoul's touch, the AD&D 2nd edition rule; half-elves and the giant
snake's bite are as they were. Only *Gateway* has it: *Pool of Radiance*'s
ghouls spare elves already, as do the Krynn games' and the kit's, *Curse*
has no ghouls, and *Secret*'s and the 256-color games' paralyzing touches
are effects of their own. The combat screen reads it when a fight starts
(`rules::RulesModule::spare_elves_from_ghouls`).

`[stone_golem_plus_two] GATEWAY` is the Options screen's Gateway's stone golem
(the user, 2026-12-02). *Gateway*'s stone golem record takes harm from any
magic weapon (its effect 119, as its margoyle). `off`, the default, also used
for any value but `on`, plays that, as the original. `on` lets only a weapon
of +2 or better harm it, as the cluebook describes it; it gains no proof
against spells. The combat screen reads it when a fight starts
(`rules::RulesModule::harm_stone_golem_only_by_plus_two`).

The vaults have no setting (the user, 2026-12-02: vaults only as the
originals have them). Each is kept as its original keeps it
([games/secret.md](games/secret.md), The vault): *Secret of the Silver
Blades*' one vault for all its saved games in `vaults/SECRET.vault` in the
user's folder, written as the party leaves the vault, and read as a vault
opens; *Gateway*'s, *Pools of Darkness*', *Treasures*', *Death Knights*' and
*The Dark Queen*'s a vault with each saved game, in the save. A vault file is
written in the save version's format; one of another version, or damaged,
is not opened. An older `settings.cfg`'s `[vaults]` section is ignored.

The ship-combat options are the Buck Rogers games' (the user, 2026-11-20;
[games/countdown.md](games/countdown.md), "Ship combat"), one key per game
named by its folder (`buck-rogers-countdown-to-doomsday`,
`buck-rogers-matrix-cubed`). The Options screen shows them, in the place of
Original shops, Gateway's money, Darkness's gazes and Secret's mines, only while a Buck
Rogers game is the game, and sets that game's. Each default is the Rule
Book's or OpenGoldBox's, and the other value plays the original's way
([DEVIATIONS.md](DEVIATIONS.md)):

- `[command_every_round]`, COMMAND every round: `off`, the default, also
  used for any value but `on`, offers a crew member COMMAND only while the
  pilot is dead or incapacitated, as the Rule Book says. `on` offers it once
  a round even with the pilot well, as the original does, so a second member
  may ram again in the same round.
- `[empty_helm_dodges]`, Empty helm dodges: `off`, the default, also used
  for any value but `on`, lets a ship with no one at the helm dodge a ram
  with 0, and the enemy weighs that. `on` dodges by the ship's own pilot
  value, 100 for the Maelstrom Rider, as the original does.
- `[boarding_fuel]`, Fuel from a boarded ship: `on`, the default, also used
  for any value but `off`, transfers the captured ship's fuel after a
  boarding, as the Rule Book says. `off` takes none, as the original does.
- `[ship_picture_shrinks]`, Ship picture by range (the user, 2026-11-20): `on`,
  the default, also used for any value but `off`, draws the enemy ship's
  picture smaller the farther away it is, an OpenGoldBox touch. `off` draws
  it at one size at every range, as the original does. The Options screen
  shows it in the place of *Unlimited Adventures*' Design difficulty.

The ship-combat screen reads them as a fight opens (`ShipCombatOptions`,
`buck_rogers_ship_combat.h`; [games/countdown.md](games/countdown.md), "The
ship combat screen").

The solar-map options are the Buck Rogers games' too (the user, 2026-11-20;
[games/countdown.md](games/countdown.md), "The solar map"), keyed and shown
the same way, below the ship-combat options; Unlimited Adventures' Design
difficulty steps aside for them while a Buck Rogers game is the game. The
solar map reads them as it draws and as the rocket flies:

- `[direct_flight]`, Fly at once: `on`, the default, also used for any value
  but `off`, flies the rocket a cell at each press of the pad or an arrow
  key. `off` plays the original's Move mode: Move first, then the pad and the
  keys fly, and Done stops.
- `[course_flown]`, Course flown: `off`, the default, also used for any
  value but `on`, draws no course, as the original. `on` marks the cells the
  rocket has flown since the solar map opened with dots.

`[original_movement]`, by game folder, is the Options screen's Original
movement, shown under the original rules (a Buck Rogers game always): `on`,
the default, also used for any value but `off`, moves the game's fights as
its original does ([ORIGINAL-RULES.md](ORIGINAL-RULES.md), Movement); `off`
plays OpenGoldBox's earlier movement ([DEVIATIONS.md](DEVIATIONS.md)). A
fight takes it as it starts (`rules::RulesModule::move_as_the_original`).

`[ring_spells]`, by game folder, is the Options screen's Ring of Wizardry's
spells (the user, 2026-12-01), shown under the original rules but for a Buck
Rogers game: `on`, the default, also used for any value but `off`, forgets
the memorized magic-user spells past the slots a Ring of Wizardry leaves as
it comes off, as the original does ([ORIGINAL-RULES.md](ORIGINAL-RULES.md),
Readied items' powers); `off` keeps them memorized, uncast until the ring is
readied again ([DEVIATIONS.md](DEVIATIONS.md)). The game takes it as a game
starts or loads and whenever the Options screen closes
(`rules::RulesModule::forget_spells_past_worn_slots`).

`[win_training] CURSE` is the Options screen's Training after the win (the
user, 2026-12-02), shown under the original rules but for a Buck Rogers
game: `on`, the default, also used for any value but `off`, opens *Curse*'s
training hall for every class, a change of class included, at its usual fee
once Tyranthraxus falls and the closing story is read, as the original's
win does; the game is won and the winning party saved as the party leaves
it. `off` wins and saves at once ([DEVIATIONS.md](DEVIATIONS.md)). The game
takes it as a game starts or loads and as the Options screen closes.

`[step_time]` and `[search_step_time]`, by game folder, are the Options
screen's Step time and Searching step time (the user, 2026-12-02), shown for
every game: how long a step forward in a dungeon or a town takes, and a step
in Search mode, in seconds. Step time is one of 6, 60 (the default), 120, 300
and 600; Searching step time one of 60, 600 (the default), 1200 and 1800. The
defaults are every original's, *Unlimited Adventures* included: a minute, ten
searching (each game's explore.pas, MovePartyForward3D, AdvanceTime(1, 1) or
(1, 2); the kit's move.c). Unset or any other value plays the default. A step
on a wilderness map keeps its game's own time. The game takes them as a game
starts or loads and whenever the Options screen closes
(`por::StepTimes`).

`[party_spell_ai]` is the Options screen's Party area spells (the user,
2026-11-21), shown under the original rules but for a Buck Rogers game, the
same for every game: how far a member of the party on Quick, or a companion
the computer plays, may risk its own side with a spell or item that strikes
an area ([ORIGINAL-RULES.md](ORIGINAL-RULES.md), Party area spells).

- `death_limit`, Death limit: it never casts while any member could go down
  with this chance or more, in percent; 5 unless set.
- `hurt_share`, Badly hurt: a member is badly hurt when it may lose at least
  this share of its most Hit Points, in percent, or be put out of the fight;
  50 unless set.
- `hurt_chance`, Badly hurt chance: how likely that loss must be to count,
  in percent; 50 unless set.
- `fight_end_chance`, Fight end chance: with a member badly hurt, it casts
  only if every enemy then goes down with this chance or more, in percent;
  75 unless set.
- `party_weight`, Party weight: for lighter harm, it casts only if the
  enemies' likely loss outweighs the party's, the party's counting this many
  times as much; 1.0 to 5.0, 2.0 unless set.

A percentage takes 0 to 100; a value outside its bounds is brought within
them, and one missing or not a number keeps its default. A fight takes them
as it starts (`rules::RulesModule::limit_party_area_spells`). The Gameplay
page of Options scrolls, its rows being more than a small window shows.

`[design_difficulty] UA` is the Options screen's Design difficulty: how
`difficulty` plays in an *Unlimited Adventures* design (the user, 2026-11-15;
[games/ua.md](games/ua.md), Fights). `design` plays the kit's own five
levels: the party's side +2, +1, 0, -1 or -2 to hit and the monsters' Hit
Points x (level + 1) / 4, Easy the kit's level 1, Normal its 3, Hard its 4,
Nightmare and Infernal its 5. `table` plays OpenGoldBox's difficulty table
for the monsters only: Easy -2 to hit, 75% Hit Points and Armor Class 2
worse; Normal as recorded; Hard +1, 125% and 1 better; Nightmare +2, 150%
and 2 better; Infernal +3, 200% and 3 better. `both`, the default, also used
for any other value, plays the kit's levels with the table's to-hit and
Armor Class for the monsters. It is read when a design starts or loads and
when the menu closes, for the next fight.

`[monsters]` switches monster abilities by difficulty. Each key names an
ability (`legendary`, `parry`, `breath`; the
[rules README](../data/rules/srd-5.2.1/README.md) lists them all) and its value
the lowest difficulty it is on at, or `never`. An ability without a key is on
at every difficulty, and a value that is neither a difficulty nor `never` keeps
the default. By default Legendary Actions and Legendary Resistance
(Tyranthraxus's and the vampire's) are on from `hard`, and the abilities that
take a character out of the fight for long, leave a lasting harm or add foes
from `normal` ([MONSTER-4](SRD-DECISIONS.md#monster-4-2026-10-28-monster-abilities-by-difficulty));
new settings files receive those keys. The combat screen
reads the section when a fight starts. See
[MONSTER-2](SRD-DECISIONS.md#monster-2-2026-10-25-legendary-actions-and-monster-riders)
and [MONSTER-3](SRD-DECISIONS.md#monster-3-2026-10-28-the-last-monster-abilities).

The combat screen reads `combat_zoom` from `[combat]` when it opens. The value
is a percentage, clamped to 10–1000. The default is 100, also recorded in the
Godot project config. New settings files receive this value automatically.
It controls the battlefield canvas, input coordinates, and centering; menus and
text retain their normal size.

`encounter_challenge` sizes original monster encounters, before the difficulty
scales it. It is a percentage of
the SRD 5.2.1 Moderate XP budget for the party, clamped to 0–200; the default is
33. An encounter whose monsters are worth more XP than that budget, or that has
more monsters than living characters, is scaled back proportionally, keeping at
least one of each kind. Encounters are never enlarged, and experience and loot
remain the original encounter's. The game reads the value when exploration
starts or a save is loaded, and new settings files receive the default. See
[MON-1](SRD-DECISIONS.md#mon-1-2026-10-02-original-monsters-as-srd-stat-blocks).

## Startup and reset controls

If the config is absent, the game asks for the language first, then the game folder.
If only one value is missing or invalid, it asks only for that value. A saved
folder that disappears or no longer holds the game's files is looked for again
as if none were saved: a folder found is offered to confirm, else the folder
dialog opens. One that still holds the game but lacks a file *Pool of
Radiance* needs opens the folder dialog, naming the missing files.
Setup completes before the chosen game's title.

From **cmd.exe**:

```bat
win-package\opengoldbox.exe --reset-lang
win-package\opengoldbox.exe --reset-game-path
win-package\opengoldbox.exe --reset-game-path --reset-lang
```

`--lang` has been removed. `--reset-lang` forces language selection;
`--reset-game-path` forces folder selection, skipping the question about a
folder found. Neither deletes the previous value
on launch. In the language dialog Cancel, the dialog X and Ctrl+X exit through
normal shutdown; in a game's folder dialog Cancel, the X and Escape go back to
the games, as the X and Escape do from the question about a folder found.
Only a confirmed replacement is saved. If the language is confirmed and the user
then cancels folder selection, the confirmed language remains saved.

The folder dialog accepts a typed path or **Browse...**, followed by **Continue**.
The language dialog offers native names **English** and **Español**. Highlighting
a language previews its dialog translation; Enter or the translated Continue
button confirms it. Initial setup text uses the active language when available,
otherwise the system language with English fallback.

Writes preserve unrelated config entries and replace the destination through a
temporary file. An unreadable/malformed config or a write failure displays an
error and leaves the saved file unchanged. Correct its syntax or permissions
and retry. No config is silently written to a different folder.

## Environment overrides

```bat
set "OPENGOLD_GAME_DIR=D:\Games\POOLRAD\GAME\POOLRAD"
set "OPENGOLD_LANG=es"
win-package\opengoldbox.exe
```

`OPENGOLD_LANG` overrides the saved language for that launch; it accepts `en`
and `es` (case-insensitive), and unsupported values are ignored.
`OPENGOLD_GAME_DIR` and `OPENGOLD_GOLDBOX_DIR` name folders where a game whose
folder is not saved is looked for first, by its files: each folder and the
three levels of folders below it ([TECH.md](TECH.md#finding-the-games-folders)).
A saved folder that still holds its game comes before them. Environment values
are not saved until the player confirms the folder found in them. Missing
config values still prompt.

A reset flag supersedes its corresponding environment override for that run.
An explicit confirmed dialog selection also takes precedence for the remainder
of the run. On the next ordinary launch, environment overrides apply again.

`OPENGOLD_SETTINGS_FILE` names the `settings.cfg` to read and write instead of
the usual one, for that launch. The Godot checks give each check its own, so
they run at the same time without sharing settings.
Every game view and campaign-save identity check uses the same resolved path.

## MD5 compatibility warning

Startup compares 115 file fingerprints against
`src/OpenGoldBox/godot/config/por-pc13-md5.json`. This manifest records the local
Steam PC 1.3 reference installation used for current development. It contains
only filenames and MD5 hashes, not original game content. The covered files are
`START.EXE` (sound data), `ITEMS`, and all 113 `.DAX` archives (including archives
read by the campaign asset-identity check). The installation has no `.DAT` files.
Other executables/overlays that OpenGoldBox does not read are excluded.

Missing or unreadable required files return to folder selection. Different MD5
values show a scrollable filename list with **Quit to OS** and **Continue**.
Quit preserves the previous settings; Continue accepts that compatibility risk
for this launch and saves the folder if it was being selected. The warning
appears again on later launches while the files differ. It does not certify
other revisions as compatible or change the existing native decoder checks.

These hashes identify a known local revision; they are not a security or
authenticity guarantee. The reference is bundled and never relearned from an
arbitrary folder selected by a player. Adding a supported revision requires a
reviewed manifest change and decoder validation.

## Crash reports

When a session does not shut down normally, whether from a crash, a force quit or
a power loss, the next launch writes a report to `crash-reports/` in the user data
folder, beside `settings.cfg`. Each is a text file named
`crash-<date>-<process id>.txt`, holding the game version, engine, system, and the
last 400 lines of that session's engine log and game log, with the backtrace when the
game crashed.
The ten newest are kept. The log is also in `logs/` in the same folder, where the
engine keeps the last five. Beside them the game keeps its own log of each session,
`opengold-<date>.log`, the newest five: the game's version and settings, every
action the player takes, every die rolled and what it was for, every command and
line of each fight, and the errors met, the engine's included
([TECH.md](TECH.md#diagnostic-log)). A crash report holds the end of both logs.

Nothing is sent anywhere; a player attaches the file to a bug report. Logs can
hold folder names, such as the player's account name in the path to the game files.

To read a macOS backtrace down to source lines, unzip the release's
`-macos-symbols.zip` and pass the `opengoldbox_game.dylib+<offset>` offsets from the
report (`arm64`, or `x86_64` on an Intel Mac):

```bash
atos -arch arm64 -l 0 -o opengoldbox_game.dylib.dSYM/Contents/Resources/DWARF/opengoldbox_game.dylib 0x10aa1c
```

To read a Windows backtrace, unzip the release's `-windows-symbols.zip` and pass
the `opengoldbox_game.dll+<offset>` offsets from the report:

```powershell
python tools\decode_windows_crash.py opengoldbox_game.pdb 22996e 95826
```

A running session marks itself in `sessions/` and clears the mark on a clean exit.
A second copy of the game leaves the first one's mark alone while it is running.

## Development and checks

Godot editor runs use `src/OpenGoldBox/godot/settings.cfg` rather than placing
project preferences beside the shared Godot executable. This development file
and its temporary file are ignored by Git and explicitly excluded from exports.

`tests/setup_config_tests.gd` exercises first run, partial settings, complete
settings, resets, environment precedence, invalid folders, synthetic checksum
mismatches, warning Continue/Quit, cancellation, preservation of unrelated keys,
malformed-config save failure, and a folder found: confirmed and not asked
again in a second process, declined for the folder dialog, found after a
saved folder lost its files, and *Curse of the Azure Bonds*' confirmed the
same way (`opengold_godot_setup_found_*`). Its other cases clear
`OPENGOLD_GOLDBOX_DIR`, so the game finds nothing. (`tests/saves_by_game_tests.gd`
loads a *Curse* save in *Pool of Radiance* from a folder found, confirmed and
declined, `opengold_godot_saves_by_game_found_*`.) It creates synthetic files rather than
copying original game assets. It requires the local reference installation of
*Pool of Radiance*, found by its files (`tests/find_games.cmake`) or named by
`OPENGOLD_GAME_DIR` when run by hand. Run by hand, it writes the ignored development
config, so back up that file first; under CTest it writes its own copy
(`OPENGOLD_SETTINGS_FILE`). Tests should use a workspace-local APPDATA.
`tests/language_dialog_tests.gd` checks keyboard progression, saved-language
restoration and the shared splash background with the new reset flag.
CTest runs both, and `tests/startup_tests.gd`, through `tests/settings_check.cmake`
(`opengold_godot_setup_*`, `opengold_godot_language*`, `opengold_godot_startup*`;
skipped without *Pool of Radiance*'s files), which gives each check a `settings.cfg` of
its own in its work folder, so the development config is never touched.

See [LOCALIZATION.md](LOCALIZATION.md) for catalogs and translated splash assets.

## Cheats

Start the game with `OPENGOLD_CHEATS=1` in its environment and F12 opens a
cheat dialog wherever Save game is allowed. It sets a member's name,
experience and rolled ability scores, and the party's gold. The scores are
the rolls before the background bonus (3 to 18) and only for the SRD's rules;
the original rules' games leave them as they are. Changing experience does not
change the level: the member takes the level-up through the game's own
dialog. Applying a change builds the game again from its own encoding, as a
save and load would.

```bash
OPENGOLD_CHEATS=1 ./linux-package/opengoldbox.x86_64
```
