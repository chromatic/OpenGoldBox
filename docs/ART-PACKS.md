# Art packs: download and installation

This document describes how the game finds, downloads, checks, installs and
uses art packs, for contributors who work on that code. Players should read
[the configuration section of the campaign guide](CAMPAIGN-GUIDE.md#docs-configuration);
artists and release maintainers should read
[the pack guide](../dev_tools/replacement_art_creator/README.md#new-art-pack-readme),
which covers a pack's contents, credits and the publishing commands.

An art pack is a folder of PNG files that replace the original game's art,
plus a manifest named `new-art-pack.json`. Packs are data only. They are never
bundled with the game: the packaging step fails if a package contains new art
([`package_common.cmake`](../src/OpenGoldBox/package_common.cmake)).

## Contents

- [Where the code is](#art-packs-code)
- [Overview](#art-packs-overview)
- [Files on disk](#art-packs-files)
- [The catalog](#art-packs-catalog)
- [Downloading a pack](#art-packs-download)
- [Installing a ZIP](#art-packs-install)
- [Adding a local folder](#art-packs-local-folder)
- [What a valid pack is](#art-packs-validation)
- [The load order](#art-packs-load-order)
- [How the game uses the installed packs](#art-packs-runtime)
- [Building and publishing](#art-packs-publishing)
- [Tests](#art-packs-tests)
- [Limits](#art-packs-limits)
- [Known gaps](#art-packs-gaps)

<a id="art-packs-code"></a>
## Where the code is

| File | Role |
| --- | --- |
| [`godot/scenes/art_packs.gd`](../src/OpenGoldBox/godot/scenes/art_packs.gd), `art_packs.tscn` | The **Manage art packs** screen: the Browse and Load order tabs, the catalog refresh, the download and the progress display. |
| [`godot/scenes/art_install.gd`](../src/OpenGoldBox/godot/scenes/art_install.gd) | The installer: reads a ZIP, checks every byte and moves the result into place. |
| [`godot/scenes/art_library.gd`](../src/OpenGoldBox/godot/scenes/art_library.gd) | The catalog's address, public key and signature check, and each game's load order. |
| [`godot/scenes/art_pack.gd`](../src/OpenGoldBox/godot/scenes/art_pack.gd) | The pack format: manifest rules, allowed paths, replacement groups and PNG checks. |
| [`application_settings.cpp`](../src/OpenGoldBox/application_settings.cpp) | `art_pack_root()` and `art_directories()`, which tell the game's art loaders which folders to read. |
| [`game_menu_view.cpp`](../src/OpenGoldBox/game_menu_view.cpp) | Opens the screen from **Options → Interface** and signals the game when the load order changed. |
| [`tools/art_packs.py`](../tools/art_packs.py) | Builds a pack's ZIP and catalog entry, and signs and publishes the catalog. |
| [`tests/art_pack_tests.gd`](../tests/art_pack_tests.gd), [`tests/art_pack_fixtures.py`](../tests/art_pack_fixtures.py) | The installer and load order checks and their ZIP fixtures. |

All paths in the first column of the table are under `src/OpenGoldBox/`
unless they start with `tools/` or `tests/`.

<a id="art-packs-overview"></a>
## Overview

```text
tools/art_packs.py build     ->  <id>-<version>.zip + catalog entry
tools/art_packs.py publish   ->  GitHub release in stdarg/OpenGoldBox-Packs:
                                 the ZIPs and the signed catalog-v1.json

Manage art packs screen
  1. fetch catalog-v1.json, verify its signature, keep a copy (catalog.json)
  2. download the chosen ZIP to pack.part
  3. installer: check and copy each file into .install-<token>/
  4. rename .install-<token>/ to github-<token>/ (or local-<token>/)
  5. add the folder to the game's load order (<game-folder>.json)

Game
  art_directories(game, category) reads <game-folder>.json and returns the
  enabled packs' folders in priority order; each art loader uses the first
  pack that has a usable replacement, then the original art.
```

Trust comes from one place: the RSA public key compiled into `art_library.gd`.
The key verifies the catalog, the catalog gives each ZIP's size and SHA-256,
and each ZIP's manifest gives the SHA-256 of every file in it. A ZIP that the
player adds from their own disk has no catalog entry, so only the manifest's
file hashes and the format rules protect it.

<a id="art-packs-files"></a>
## Files on disk

Everything is kept in one folder, the pack root. `art_pack_root()` returns
`user://art-packs` (Godot's user folder for the project, whose custom name is
`OpenGold`). When the `OPENGOLD_SETTINGS_FILE` environment variable is set, as
the tests do, the root is the settings file's path with `.packs` added.

| Entry in the pack root | What it is |
| --- | --- |
| `catalog.json` | The last catalog whose signature was verified, kept for offline use. |
| `<game-folder>.json` | One game's load order, for example `POOLRAD.json`. See [the load order](#art-packs-load-order). |
| `github-<token>/` | A pack installed from the catalog. `<token>` is 24 random hexadecimal digits. |
| `local-<token>/` | A pack installed from a ZIP the player chose. |
| `pack.part` | A download in progress. Deleted when the installation ends, succeeds or is cancelled. |
| `.install-<token>/` | An installation in progress. Renamed to `github-` or `local-<token>/` on success, deleted on failure or cancel. |
| `*.tmp` | A file being saved. `Pack.save` writes to `<name>.tmp` and renames it, so a reader never sees half a file. |

A folder the player adds with **Add local pack** is not copied. The load
order records its absolute path and the game reads it where it is.

<a id="art-packs-catalog"></a>
## The catalog

The catalog lists every published pack. The game downloads it from the latest
release of the pack repository:

```text
https://github.com/stdarg/OpenGoldBox-Packs/releases/latest/download/catalog-v1.json
```

The file is a JSON envelope with two base64 strings:

```json
{"payload": "<base64 of the catalog JSON>", "signature": "<base64 of the RSA signature>"}
```

`Library.verify` accepts the envelope only if all of the following hold.
Otherwise it returns an empty dictionary and the screen keeps the catalog it
already had.

- The signature is a valid RSA signature of the payload's SHA-256, checked
  with the public key in `art_library.gd`.
- The payload is a JSON object with `"schema": 1` and a `packs` array.
- Every entry passes the manifest rules in [What a valid pack is](#art-packs-validation)
  for its first game, and no two entries share an `id`.
- Every entry has a release `tag`, a 64-digit lowercase `sha256`, a size in
  `bytes` between 100 and 2 GiB − 1, a `coverage` dictionary and at most four
  `previews`, each with a `key`, an `artist` and a `png` (a base64 thumbnail).

An entry therefore holds everything the Browse tab shows (name, version,
author, license, source link, description, download size, the count of
replacements per category and the preview pictures) without downloading the
pack.

### When the catalog is fetched

`open_packs` first loads and verifies `catalog.json` from the pack root, so
the Browse tab works offline. It then requests a fresh catalog if there is no
valid cached one or the cached file is more than six hours old. An automatic
request is made at most once every five minutes. **Refresh catalog** requests
one at any time.

The request has a 30-second timeout and an 8 MiB body limit. A response is
used only if the request succeeded with status 200 and the envelope verifies;
then it replaces the catalog in memory and is saved, unchanged, as
`catalog.json`. On any failure the status line reads "Could not verify the
online catalog. Local packs still work."

<a id="art-packs-download"></a>
## Downloading a pack

**Download and install** in the Browse tab runs `_download`:

1. Check the free space in the pack root: twice the ZIP's size plus 8 MiB,
   for the ZIP and its unpacked copy. A platform that cannot report free space
   passes this check; every later write is checked as well.
2. Cancel any transfer in progress.
3. Request the ZIP. The address is built from the catalog entry by
   `Library.download_url`:
   `https://github.com/stdarg/OpenGoldBox-Packs/releases/download/<tag>/<id>-<version>.zip`.
   The response is written straight to `pack.part`, with the body limited to
   the entry's `bytes` and no timeout.
4. While the request runs, the status line shows the bytes received out of
   the total, and **Cancel** stops the request and deletes `pack.part`.
5. When the request succeeds with status 200, hand `pack.part` and the catalog
   entry to the installer. Any other result deletes `pack.part` and shows
   "Download failed. Try again."

The button is disabled when the installed pack with the same `id` already has
the catalog's version. When the versions differ it reads **Update**, and the
same steps run.

<a id="art-packs-install"></a>
## Installing a ZIP

The installer (`art_install.gd`) handles both a downloaded ZIP and a ZIP the
player picks with **Add local pack**. The only difference is the `expected`
argument: the catalog entry for a download, empty for a local ZIP.

The installer does not use a general ZIP reader. It reads the one layout that
`tools/art_packs.py` writes, from the first byte to the last, and rejects
anything else. That layout is: the manifest first, then every file in sorted
path order, each stored without compression, then the central directory. A
ZIP repacked by a desktop archive utility usually does not match and is
refused. Reading this way means the installer knows each file's name and size
before it reads the content, never follows a link or creates a directory
entry, and cannot disagree with another reader about what the archive holds.

### `start`

1. Open the ZIP. Refuse it if it is smaller than 100 bytes or larger than
   2 GiB − 1, or, for a download, if its length is not the catalog's `bytes`.
2. Create the pack root and check for free space: the ZIP's size plus 8 MiB.
3. Pick a random token and create the staging folder `.install-<token>/`.
4. Start a SHA-256 over the whole archive. Every later read feeds it.

### `advance`

The screen calls `advance` once per frame. Each call works for about 10 ms
and returns `false` until the job is done, so the interface stays responsive
and **Cancel** works during the installation. The status line shows
"Verifying and installing" with the count of files done.

The first call reads the manifest:

1. Read the first ZIP entry, which must be `new-art-pack.json` and at most
   2 MiB.
2. Apply the manifest rules for the selected game. `files` and `credits` must
   be dictionaries.
3. For a download, `id`, `version`, `games`, `name`, `author`, `license`,
   `source` and `description` must equal the catalog entry's, or the
   installation fails with "This pack differs from the catalog."
4. Sort the manifest's file paths into replacement groups. Every path must be
   allowed and every group complete.
5. Every key in `credits` must name a group, with a credit of 1 to 200
   characters.
6. Write the manifest into the staging folder.

Each later step reads one file, in sorted path order:

1. The next ZIP entry must carry exactly the expected path, be stored without
   compression or flags, have no extra field, and be between 1 byte and
   16 MiB.
2. Its SHA-256 must equal the manifest's value for that path.
3. Its content must be valid: `portraits/portraits.json` must describe exactly
   the pack's player portraits, and every other file must be a PNG of the
   right size that Godot can decode.
4. Write it into the staging folder.

After the last file:

1. Read the central directory. It must list the same entries in the same
   order, each matching its local header, marked as a regular file with mode
   0644, at the recorded offset. The end record must give the right counts,
   size and offset, have no comment, and end exactly at the end of the file.
2. For a download, the SHA-256 of the whole archive must equal the catalog's
   `sha256`.
3. Rename the staging folder to `github-<token>/` for a download or
   `local-<token>/` for a local ZIP. The rename is the moment the pack becomes
   installed; before it, nothing refers to the staging folder.

Any failure, and **Cancel**, deletes the staging folder and leaves the load
order and every installed pack as they were. The failure text appears in the
status line.

### Activation

When the installer finishes, the screen reads the new folder with
`Pack.local` and passes it to `Library.add`, which writes the load order (see
below). If that fails, the new folder is deleted. On success the screen
switches to the Load order tab with the new pack selected and shows
"Installed" with the pack's name.

The screen then clears the transfer, which deletes `pack.part`. A ZIP the
player chose from their own disk is never deleted.

<a id="art-packs-local-folder"></a>
## Adding a local folder

**Add local pack** opens a file dialog that accepts a `.zip` file or a
folder. A ZIP goes through the installer above. A folder goes to `add_folder`,
which calls `Pack.local` and then `Library.add`: nothing is copied or hashed.

`Pack.local` is more lenient than the installer, because it also reads the
repository's own `new-art-pack` folder, whose manifest has no `files` list:

- The manifest needs only the `format` and a `name`. `games`, when present,
  must include the selected game; `id`, when present, must be well formed.
- With a `files` list, the full manifest rules apply and only listed files
  that exist are counted.
- Without one, the folder is scanned: PNG files and `portraits/portraits.json`
  under `portraits`, `monsters`, `closeups`, `walls` and `missiles`, at most
  three levels deep, ignoring links.
- Groups are formed loosely: a file with a path that is not allowed, or an
  incomplete group, is left out instead of failing the pack.

The folder is accepted if at least one complete group remains. The same
function reads every pack named in the load order each time the screen
opens, so files deleted from an installed pack simply stop counting.

<a id="art-packs-validation"></a>
## What a valid pack is

These rules live in `art_pack.gd` and are repeated in `tools/art_packs.py`,
which applies them when a pack is built. Change both together.

### Manifest (`Pack.valid`)

| Field | Rule |
| --- | --- |
| `format` | `"opengold-new-art-pack-v1"` |
| `content` | `"art"` |
| `engine_api` | `1` |
| `games` | An array that contains the selected game's folder ID, such as `POOLRAD`. |
| `name`, `description`, `license`, `source`, `author` | Non-empty strings of at most 512 characters. |
| `id` | Lowercase letters, digits and hyphens, starting with a letter or digit, at most 63 characters. |
| `version` | Three numeric components, such as `0.1.0`. |

A built pack's manifest also has `files`, which maps every path to its
SHA-256, and `credits`, which maps a group key to an artist's name. The build
tool adds `content`, `engine_api` and `files`; the source manifest in the
repository does not have them.

### Paths and groups (`Pack.group`, `Pack.groups`)

A replacement is a group of files that must all be present. The group's key
is also the key used in `credits` and `previews`.

| Path | Group key | Complete when |
| --- | --- | --- |
| `portraits/<name>.png` | The path | Present, and listed in `portraits/portraits.json`. |
| `portraits/NPCs/<name>.png`, `portraits/shops/<name>.png` | The path | Present. |
| `missiles/boulder.png` | The path | Present. |
| `walls/WALLDEF<n>_DAX_<n>_<n>/<view>.png` | The folder | All ten views are present. |
| `monsters/mon<n>cha_dax_<n>/<set>/ready.png` and `action.png` | The folder | Both poses are present. |
| `closeups/pic<n>_dax_<n>/frame_<i>.png` | The folder | The frames are numbered from 0 with no gap. |

Any other path fails a strict check. So does a path longer than 180
characters, one containing `..` or a character outside `a-z A-Z 0-9 _ . / -`,
two paths that differ only in letter case, and an inventory that is empty or
has more than 10,000 files. Player portraits and `portraits/portraits.json`
must appear together or not at all. Because only `.png` files and that one
JSON file are allowed, a pack cannot carry a script or a scene.

### File content

- A PNG (`Pack.image`) must start with the PNG signature and header, be at
  most 16 MiB and at most 2048 pixels on each side, and decode. A wall view
  must have its view's exact size (the `WALLS` table), a monster pose
  128 × 128 and a close-up frame 352 × 422.
- `portraits/portraits.json` (`Pack.valid_catalog`) must have one entry per
  player portrait, each with non-empty `Race`, `Gender` and `Class`, and no
  other entries.

<a id="art-packs-load-order"></a>
## The load order

Each game has its own load order, saved as `<game-folder>.json` in the pack
root:

```json
{"enabled": ["/…/art-packs/github-0123…", "/home/me/my-pack"], "disabled": []}
```

Both arrays hold absolute folder paths. `enabled` is in priority order: the
first entry is priority 1 and wins. `Library.profile` reads the file and
rejects it when a field is not an array, an item is not an absolute path, or a
path appears twice. The screen then shows "Cannot read the saved load order."
and disables downloading and adding until the file is repaired or removed.

Until a game has this file, its load order is the single legacy folder from
the `[art] directory` setting, when that is set. The first change writes the
file, and the setting is no longer used for that game.

`Library` changes the order as follows, saving the file before it changes its
own state, so a failed save changes nothing:

- **`add`**: a pack whose `id` is already in the order takes the old
  version's place, enabled or disabled as the old one was. Any other pack goes
  to the end of `enabled`.
- **`change(path, -1)` and `change(path, 1)`** (Move up, Move down): move an
  enabled pack one place.
- **`change(path, 0)`** (Disable, Enable): move a pack to the end of the
  other list.

`Library` also keeps `providers`, which maps each group key to the enabled
packs that have it, in priority order. `in_use(key)` returns the first, or
nothing when the player chose **Original** for that category in the Options
screen. The Load order tab uses it to show "n of m in use" and to compare
overlapping artwork side by side.

Changes are saved at once. When the screen closes, it tells the game whether
the active game's order changed; the game then redraws with the new art. The
**Manage art packs** button is disabled during a fight or event.

<a id="art-packs-runtime"></a>
## How the game uses the installed packs

The game's art loaders do not know about packs, catalogs or manifests. Each
asks `settings::art_directories(game, category)` for a list of folders, where
the category is `walls`, `closeups`, `monsters`, `missiles` or `portraits`:

- If `OPENGOLD_NEW_ART_DIR` is set, or the game has no load order file, the
  list is the one legacy folder's `<category>` subfolder (the environment
  variable, else the `[art] directory` setting), when that folder exists and
  holds a `new-art-pack.json` of the right format.
- Otherwise the list is `<pack folder>/<category>` for each enabled pack, in
  priority order, leaving out packs that have no such subfolder. A load order
  file that cannot be parsed gives an empty list, which shows the original
  art.

Each loader walks the list and keeps the first usable replacement for each
piece of art: for example, `game_wall_art` merges whole, validated wall sets
with the first pack winning. A replacement that is missing or cannot be
loaded in one pack falls through to the next pack and finally to the original
art, and the game's log names the file. The installation checks are therefore
not the only defence: a pack edited or damaged after it was installed still
cannot break the game.

The **Original** choices for portraits, the 3D view and combat are applied by
the loaders' callers and override every pack.

<a id="art-packs-publishing"></a>
## Building and publishing

[The pack guide](../dev_tools/replacement_art_creator/README.md#new-art-pack-readme)
gives the commands. In terms of the mechanism above:

- `tools/art_packs.py build` validates the source folder with the same rules
  as the game, writes the full manifest with every file's SHA-256, and stores
  the files in the exact ZIP layout the installer reads. The output is
  reproducible: the same source gives the same bytes. It also writes the
  pack's catalog entry, with the ZIP's size and SHA-256, its coverage and up
  to four 192-pixel preview thumbnails.
- `tools/art_packs.py publish` takes every current catalog entry, checks each
  ZIP against its entry (on disk for the new release, on GitHub for retained
  ones), signs the catalog with the private key using OpenSSL, uploads to a
  draft release, verifies GitHub's digests, and only then marks the release
  as the latest. That last step is what makes the new catalog visible to the
  game.

A catalog entry names its own release `tag`, so a pack that did not change
stays in its older release. Older releases must stay available, because a
game with a cached catalog downloads from the tags that catalog names.

<a id="art-packs-tests"></a>
## Tests

`opengold_godot_art_packs` runs [`tests/art_pack_tests.gd`](../tests/art_pack_tests.gd)
against ZIPs that `opengold_art_pack_fixtures` builds with
[`tests/art_pack_fixtures.py`](../tests/art_pack_fixtures.py). The test needs
no network. It covers:

- A complete ZIP installs, and a per-image credit overrides the default
  author.
- The load order: priority 1 wins, move up and down, disable, an update keeps
  its disabled state, a re-enabled pack goes last, **Original** hides a
  category, and the twelve games' orders are separate and persist.
- The installer refuses a ZIP with a symbolic link, a path that leaves the
  folder, a script, two paths differing only in case, a broken PNG, half a
  monster pose pair, a truncated archive, corrupted content, the wrong game
  and a wrong archive SHA-256. None of these changes the load order.
- Cancel removes the staging folder.
- A catalog with a bad signature is refused.
- The screen: moving and disabling in the Load order tab, switching game and
  Back.

Run it alone with `ctest --test-dir build/<preset> -R art_pack`.

<a id="art-packs-limits"></a>
## Limits

| Limit | Value | Where |
| --- | --- | --- |
| Catalog size | 8 MiB | `Library.MAX_CATALOG` |
| ZIP size | 100 bytes to 2 GiB − 1 | `Pack.MAX_ZIP` |
| Manifest size | 2 MiB | `art_install.gd`, `Pack.read_dict` |
| One file | 16 MiB | `Pack.MAX_FILE` |
| Files in a pack | 10,000 | `Pack.groups` |
| Path length | 180 characters | `Pack.group` |
| Image side | 2048 pixels | `Pack.image` |
| Previews per catalog entry | 4 | `Library.verify` |
| Credit length | 200 characters | `art_install.gd` |
| Catalog request timeout | 30 seconds | `art_packs.gd` |
| Catalog age before an automatic refresh | 6 hours | `art_packs.gd` |
| Minimum time between automatic refreshes | 5 minutes | `art_packs.gd` |
| Free space margin | 8 MiB | `Installer.space` |
| Installer work per frame | 10 ms | `Installer.advance` |

<a id="art-packs-gaps"></a>
## Known gaps

These follow from the code as it is on 2026-12-21 and are recorded here so
nobody takes them for intended guarantees.

- **Nothing is ever uninstalled.** The screen can disable a pack but has no
  command to remove one. An update installs the new version into a new
  `github-<token>/` folder and replaces the old path in the load order, but
  the old folder stays on disk.
- **Leftovers of a crash are not cleaned up.** If the game exits during an
  installation, the `.install-<token>/` folder and `pack.part` remain. A later
  download overwrites `pack.part`; nothing removes the staging folder.
- **A pack shared by two games is installed twice.** Installing adds the pack
  to the selected game's load order only, and `find_id` looks only in that
  game's order.
- **Signature age is not checked.** A valid older catalog is accepted, so the
  catalog cannot revoke a pack; removing a pack from the catalog only stops
  new installations.
