# Plan: sound effect packs

[Documentation index](../README.md#documentation)

This is a plan, not a description of the game. Nothing in it is built yet.
It proposes how to extend the art pack code
([how it works today](ART-PACKS.md)) so that a downloaded pack can also
replace sound effects, and what to leave ready for a later kind of pack:
character class definitions. Written 2026-12-21.

## Contents

- [Goal](#sound-plan-goal)
- [What exists today](#sound-plan-today)
- [Design](#sound-plan-design)
- [Compatibility with released games](#sound-plan-compatibility)
- [Work, in order](#sound-plan-phases)
- [What this leaves ready for class definition packs](#sound-plan-classes)
- [Decisions needed from the owner](#sound-plan-questions)
- [Out of scope](#sound-plan-out)

<a id="sound-plan-goal"></a>
## Goal

A player opens **Options → Interface → Manage art packs**, downloads a sound
pack for a game, and from then on that game plays the pack's sound effects in
place of the original's. A sound the pack lacks, or one that cannot be loaded,
plays the original's sound. An Options choice puts the original sounds back
without uninstalling anything. This is the same promise the game makes for
art.

<a id="sound-plan-today"></a>
## What exists today

### Sound

Every sound the game plays is decoded or synthesized at run time from the
player's own game files. The repository holds no audio files and the game
never reads one.

- **One path to the speakers.** `SoundBank` holds a game's clips, each with
  the original game's sound number as its ID and 48 kHz, 16-bit, mono samples
  ([`sound_bank.h`](../src/OpenGold.Core/include/opengold/sound_bank.h)).
  `SoundPlayer` plays a clip by ID through `GodotSoundOutput`, which turns
  each clip into an `AudioStreamWAV`
  ([`sound_player.h`](../src/OpenGold.Core/include/opengold/sound_player.h),
  [`godot_sound_output.cpp`](../src/OpenGoldBox/godot_sound_output.cpp)).
- **Three places build a bank of effects:** a fight
  ([`combat_view.cpp`](../src/OpenGoldBox/combat_view.cpp), where
  `SoundBank::load` is called for the three players), exploration
  ([`rolf_tour_view.cpp`](../src/OpenGoldBox/rolf_tour_view.cpp): thunder,
  footsteps and script sounds) and the title screens
  ([`startup_view.cpp`](../src/OpenGoldBox/startup_view.cpp)).
- **A sound is named by a number.** The number is the one the original game
  passes to its sound routine, and its meaning depends on the game: 2 is
  "Cast spell" in Pool of Radiance, "Spell bolt" in the other Forgotten
  Realms games and "Damage" in Buck Rogers
  ([`por_sound.cpp`](../src/OpenGold.Formats/src/por_sound.cpp)). A fight
  plays the same eight numbers in every game: 7 hit, 9 miss, 6 missile, 2
  spell, 11 Fireball, 8 Lightning Bolt, 5 death and 10 footstep.
- **Not every game has sounds.** Gateway, Unlimited Adventures and Dark Queen
  have no decoded effects; their fights borrow Pool of Radiance's bank if its
  files are present, and are silent otherwise. Outside Pools of Darkness and
  Treasures, a script's sound is counted but not played, and the footstep is
  a noise burst the game generates.
- **Settings.** `[sound]` holds two volumes, `effects` and `music`, shown as
  sliders on the Options screen's Interface page. Nothing chooses between new
  and original sounds.

### Packs

The pack code is already close to general. What ties it to art:

| Part | Tied to art? |
| --- | --- |
| Catalog, signature, download, resume, installer's ZIP checks, uninstall, load order ([`art_jobs.gd`](../src/OpenGoldBox/godot/scenes/art_jobs.gd), `art_download.gd`, `art_install.gd`, `art_library.gd`) | No. They handle files and hashes. |
| `settings::art_directories(game, category)` | No. It returns each enabled pack's `<category>` folder, for any category name. |
| Allowed paths, replacement groups and file checks (`art_pack.gd`: `group`, `groups`, `image`; repeated in `tools/art_packs.py`) | Yes. Only `.png` files and one JSON file under five folders are allowed, and any other path fails the pack. |
| Manifest check (`Pack.valid`) | Yes. `content` must be `"art"` and `engine_api` must be `1`. |
| The screen's details: pictures, the artwork pager, coverage labels | Yes. |
| The **Original** switches | Yes. Three art categories. |

<a id="sound-plan-design"></a>
## Design

### A sound in a pack

A replacement sound is one file, `sounds/<number>.wav`, where the number is
the sound number of the game the pack is enabled for. The group key, used for
credits and for the load order's "in use" count, is the path, as for a
portrait.

- **Format: WAV, uncompressed PCM, 16-bit, mono, 11,025 to 48,000 Hz, at most
  10 seconds.** This is what the bank already holds, so a replacement becomes
  a `SoundClip` and nothing after the bank changes: the player, the output,
  the volume and the one-voice rule stay as they are. The longest effect is a
  few seconds, so 21 uncompressed effects are a few megabytes. A compressed
  format would add an audio decoder to the files the game accepts from the
  network for no useful saving.
- **The game decodes it in C++**, in `OpenGold.Formats`, with a reader that
  accepts exactly that format and rejects everything else, and a fuzz case
  beside the existing sound ones (`tests/fuzz/fuzz_cases.cpp`). It resamples
  to 48 kHz as `sound_bank.cpp` already does for the digitized effects.
- **Valid numbers come from a table.** The pack tool must refuse `99.wav`. Add
  `data/sounds/sound_numbers.json`, listing each game's numbers and names,
  generated from the decoders' own tables and checked by a native test so the
  two cannot drift. The pack tool, the documentation and the screen's labels
  ("Melee hit", not "7") read it.

### Loading

One function builds a game's effect bank, as `game_wall_art()` does for walls:

```cpp
// src/OpenGoldBox/game_sounds.h
[[nodiscard]] opengold::por::SoundBank game_sound_bank(settings::Settings &settings,
                                                       opengold::GoldBoxGame game);
```

It loads the original bank as today (including the fall-back to Pool of
Radiance's), then, unless the player chose **Original** sounds, walks
`settings::art_directories(game, "sounds")` in priority order and replaces
each clip for which a pack has a readable file. The first pack wins. A file
that cannot be read is logged and skipped, so the next pack or the original
plays. The fight, exploration and the title screens call this function
in place of `SoundBank::load`.

Two consequences worth having:

- A pack can give sounds to a game that has none, because the bank can be
  built from replacements alone when the original cannot be loaded.
- Exploration should hold this bank for every game, not only Pools of Darkness
  and Treasures. Then a replacement for sound 10 replaces the generated
  footstep, and script sounds play wherever a clip exists.

Changing packs or the Original choice already reaches the running game through
`new_art_changed`; the views rebuild their sound players there, as they
rebuild walls.

### The Original choice

Add `[sound] effects_source`, `new` or `original`, default `new`, and a
**Sound effects** choice beside the three art choices on the Interface page.
The manager's load order hides the `sounds` category when it is `original`,
as it hides art categories now (`library.hidden`).

### One kind of content per pack

A pack holds art or sounds, not both. Its manifest says `"content": "sound"`.

- Released games refuse any pack whose paths they do not know, so a mixed
  pack could never be installed by them. Separate packs need no such care.
- Art and sound usually have different authors, licenses and sizes.
- Both kinds share one load order per game. Their group keys never collide,
  so priority among sound packs is independent of art packs without any new
  file or list.

### Pack rules by kind

Today `art_pack.gd` is one set of path rules. Turn it into a small table,
one entry per category, each giving its path pattern, how files form a group,
when a group is complete, and how one file is checked. `walls`, `monsters`,
`closeups`, `portraits` and `missiles` keep their present rules and check
files with `Pack.image`; `sounds` checks with a WAV header check that mirrors
the C++ reader's rules (format, channels, bits, rate, length). A pack's
`content` selects which categories it may contain. `tools/art_packs.py` gets
the same table; Python's standard `wave` module is enough to check a file.

This is the step that makes the next kind of pack cheap, so it comes before
sound is added, with the art tests proving nothing changed.

### The screen

- Coverage in Browse gains **Sounds** with a count.
- Where the load order shows pictures for an artwork group, a sound group
  shows its name and a **Play** button for each pack that provides it, so the
  player can compare the pack in use with the one it overrides.
- A catalog entry for a sound pack has no preview thumbnails. Its row shows no
  icon; the screen already handles a pack without previews.
- The screen's title and the Options button say "Art packs". Whether they
  should now say "Packs" is question 7 below.

This is new layout and control behaviour. It needs a design for review, with
the [UI style guide](UI-STYLE-GUIDE.md) applied, before it is built.

<a id="sound-plan-compatibility"></a>
## Compatibility with released games

Two checks in released games decide how sound packs must be published.

1. **`Library.verify` rejects the whole catalog if one entry fails
   `Pack.valid`.** A sound entry in `catalog-v1.json` would make every
   released game show "Could not verify the online catalog" and lose its
   Browse list. So sound packs go in a new file, `catalog-v2.json`, signed
   with the same key. `catalog-v1.json` stays, with art entries only, for
   released games. The publishing tool writes both.
2. **The v2 reader must skip what it does not know.** It keeps the signature
   and schema checks strict, but an entry whose `content` or `engine_api` the
   game does not support is left out of the list, not treated as a forgery.
   Then a later kind of pack needs no `catalog-v3.json`.

`engine_api` becomes 2 for a sound pack. A game accepts the values it knows:
1 for art, 2 for sound. The manifest file keeps its name,
`new-art-pack.json`, and the format string keeps its value; renaming either
would break every installed pack for no gain to the player.

<a id="sound-plan-phases"></a>
## Work, in order

Each step is pushed on its own and leaves the game working.

1. **Pack rules by kind** (`art_pack.gd`, `tools/art_packs.py`). No behaviour
   change. → verify: `opengold_godot_art_packs` passes unchanged, and the
   real art pack builds to a ZIP with the same SHA-256 as before.
2. **WAV reader and replacements in the bank** (`OpenGold.Formats`,
   `OpenGold.Core`): the reader, `SoundBank` taking replacement clips, the
   sound number table and its test. → verify: native tests for accepted and
   refused files (wrong bits, stereo, compressed, truncated, too long, wrong
   rate), for first-pack-wins and for fall-through; the fuzz smoke test
   passes; the full suite with playthroughs, because this touches Core and
   Formats.
3. **The game uses replacements** (`game_sounds.h`, the three views,
   `[sound] effects_source`, the Options choice). → verify: a Godot check
   installs a fixture sound pack and finds the fixture's samples in the
   fight's stream for sound 7, the original's with **Original** chosen, and
   the original's again after the pack is disabled; the volume checks still
   pass.
4. **Sound packs install** (`sounds` in the rules table, `content: "sound"`,
   `engine_api` 2, the pack tool, ZIP fixtures). → verify:
   `opengold_godot_art_packs` installs a valid sound ZIP and refuses a ZIP
   with an unknown number, a non-WAV file named `.wav`, a stereo file and a
   pack mixing art and sound.
5. **Catalog v2** (`art_library.gd`, the publishing tool). → verify: a check
   signs a catalog holding an art entry, a sound entry and an entry of an
   unknown kind, and the game lists the first two; `catalog-v1.json` built
   from the same entries holds only the art entry and verifies with a build
   of today's game.
6. **The screen** (after the design is approved). → verify: the screen audit
   sizes and languages, keyboard path to **Play**, and the style guide's
   review.
7. **Documentation and a first pack**: update `ART-PACKS.md`, the pack guide
   and the campaign guide; build and publish one small sound pack for Pool of
   Radiance; install it from the real catalog.

Steps 2 and 3 can be tried without steps 4 to 6 by pointing
`OPENGOLD_NEW_ART_DIR` at a folder with a `sounds` subfolder.

<a id="sound-plan-classes"></a>
## What this leaves ready for class definition packs

Moving character classes into data files that can be downloaded is a later
project. The sound work should leave these parts reusable as they are:

- **Transport.** Catalog, signature, resumable download, verified
  installation, uninstall and the background installer know nothing about
  what a pack contains.
- **Rules by kind.** A class pack is a new entry in the rules table: JSON
  files under a folder, checked against a schema by a validator.
- **A catalog that tolerates new kinds** (step 5).

Class definitions also differ from art and sound in ways the pack code must
not hide. They belong to that project's own plan:

- **They change how the game plays.** A save must record which class pack,
  version and hash it was made with, and refuse or migrate when they differ.
  That raises the save version, a shared number sessions claim on the board.
- **They cannot change during a game.** Art may change at any quiet moment.
  Rules data must be fixed when a campaign starts.
- **Falling through is wrong for them.** If a sound is missing, the original
  plays and nothing is lost. If a class file is invalid, the game must refuse
  the pack and say so, not quietly use another definition.
- **Priority between packs needs a rule.** "The first pack wins per file" is
  safe for pictures. Two packs that define the same class need an explicit
  decision.

<a id="sound-plan-questions"></a>
## Decisions needed from the owner

Numbers continue from the four questions already answered in this work.

5. **WAV only, or also Ogg Vorbis?** Recommended: WAV only. It needs no new
   decoder for files from the network and effects are short. Ogg matters only
   if music packs follow.
6. **May a sound pack add sounds where the game has none today?** That is:
   effects for Gateway, Unlimited Adventures and Dark Queen, script sounds in
   Buck Rogers and Death Knights, and a replacement for the generated
   footstep. Recommended: yes; it falls out of the design. The alternative is
   to replace only clips the original bank already has.
7. **Naming.** Keep "Art packs" on the screen and the Options button, or
   rename to "Packs" once sounds are in? Recommended: rename when the first
   sound pack is published, not before.
8. **Thunder shares a number with Fireball.** Pool of Radiance plays sound 11
   for both. Recommended: accept that one file replaces both for now. Giving
   thunder its own key means inventing names for sounds the original does not
   number.
9. **One kind per pack.** Recommended above. The alternative, art and sound
   in one pack, would need those packs kept out of reach of released games.

<a id="sound-plan-out"></a>
## Out of scope

- **Music.** Pieces are rendered from the original's music data. Replacing
  them needs long compressed files, looping and a different bank, and is
  better planned after sound effects work.
- **Interface sounds.** The game has none. Adding sounds for buttons is a
  design decision, not a pack feature.
- **More than one voice per player.** Unchanged.
- **A tool for making sounds.** The pack tool validates and packages files;
  it does not create them. The demo sound board could later play a pack's
  sound beside the original's.
- **Shipping any original sound.** As with art, a pack must not contain
  original game data, and the game still never writes decoded audio to disk.
