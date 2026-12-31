# Create your own OpenGoldBox asset pack

An asset pack can replace a single picture or as much artwork as you want.
Use **Manage asset packs** to try it in your own game. You can share a ZIP
with friends who can install it the same way. Local packs work without an
online catalog entry or a signing key.

## Make a one-picture pack

Start with the portrait for the jeweler in New Phlan at (8, 10), in
*Pool of Radiance*. Pick or draw a PNG you have permission to use. Choose
a picture that is easy to distinguish from the current shopkeeper when
you test it. A portrait can be up to 2048 pixels on each side. A roughly
5:6 image, such as 320 × 384, fits the portrait well.

Create this folder structure with the exact file names and capitalization:

```text
my-jeweler/
├── asset-pack.json
└── portraits/
    └── NPCs/
        └── phlan-jeweler-08-10.png
```

Save this as `my-jeweler/asset-pack.json`. Change the author and terms to
match your own artwork before sharing.

```json
{
  "format": "opengold-asset-pack-v1",
  "id": "my-jeweler",
  "version": "0.1.0",
  "name": "My New Phlan Jeweler",
  "description": "A custom portrait for the New Phlan jeweler.",
  "games": ["POOLRAD"],
  "author": "Your name",
  "license": "Personal use",
  "source": "Original portrait by the pack author"
}
```

`POOLRAD` is the folder ID for *Pool of Radiance*. For another campaign,
use its ID from the [supported game folders](CAMPAIGN-GUIDE.md#docs-games-the-games).
List multiple IDs only if you have checked that the replacement paths
make sense in each game. Use a unique pack ID made of lowercase letters,
digits and hyphens. Keep the same ID when you update your own pack and
increment the version.

## Install and see it in game

1. Open **Options → Interface → Manage asset packs**. In **Game**, choose
   **Pool of Radiance**. Choose **Add local pack** and select the entire
   `my-jeweler` folder containing `asset-pack.json`.
2. Set **Status** to **Enabled**. You should see **My New Phlan Jeweler**
   in the list. If you have another portrait pack that replaces the
   jeweler, drag your pack above it.
3. Return to New Phlan, enter the jeweler at (8, 10) and open the shop.
   You should see your PNG. Leave the shop before changing the load order.
   Disable your pack, return to the shop and check that the previous
   portrait comes back.

A folder stays where you put it. Keep it in a stable location, and reopen
the relevant screen after changing its artwork. An installed ZIP is a
snapshot. Build and install a new one to update it.

## Choose another kind of artwork

Use an asset path for the game and asset you want to replace. Match full
names and capital letters. Every picture must be a decodable PNG, no
larger than 16 MiB or 2048 × 2048 pixels.

| Artwork | How to find the path and prepare it |
| --- | --- |
| Player portraits | Put each image at `portraits/<name>.png`, with a lowercase file name, and add `portraits/portraits.json`. Add one entry per PNG using its full file name and the three filters `Race`, `Gender` and `Class`. |
| NPCs, shops and temples | Look up the portrait name for the location. The [Pool of Radiance NPC list](../asset-pack/portraits/NPCs/portraits.json), [shop and temple locations](../data/shops/locations.json), and individual [shop records](../data/shops/) show those keys. Use `portraits/NPCs/<name>.png` or `portraits/shops/<name>.png` as indicated by the key. Each portrait is a complete replacement on its own. |
| First-person walls, doors and other features | The [Replacement Art Creator](../dev_tools/replacement_art_creator/README.md) identifies the appearance folder and exports its full set of ten perspective views. Keep the ten files together inside `walls/WALLDEF<n>_DAX_<n>_<n>/`. Use the exact dimensions below. |
| Monster combat sprites | Use the technical creature and pose-set names from the [Combat Sprite Catalog](../dev_tools/combat_sprite_catalog/README.md). Include both `ready.png` and `action.png` in `monsters/mon<n>cha_dax_<n>/<set>/`, each exactly 128 × 128. Test that the creature uses the weapon set you changed. |
| Encounter close-ups | Use the campaign's picture record ID, such as `closeups/pic1_dax_29/`. Find it in the [close-up reference](../dev_tools/combat_sprite_catalog/README.md#close-ups). Supply `frame_0.png`, `frame_1.png`, and any further frames in sequence, with no gaps. Each frame is exactly 352 × 422. |
| Thrown boulder | Use `missiles/boulder.png`. This is the image for a boulder in flight. To test it, watch a creature actually throw one in combat. |

A portrait index for a pack with `portraits/alara.png` looks like this:

```json
{
  "alara.png": { "Race": "Elf", "Gender": "Female", "Class": "Fighter" }
}
```

Use the race, gender and class names you want the portrait picker to show.
There must be a corresponding PNG for every entry and an entry for every
player portrait. NPC and shop portraits do not use this index.

Every wall appearance needs the following files. Sizes are width × height.

| Files | Pixels |
| --- | --- |
| `far_front.png`, `far_extension.png` | 32 × 64 |
| `far_left.png`, `far_right.png` | 32 × 128 |
| `middle_front.png` | 96 × 128 |
| `middle_left.png`, `middle_right.png` | 64 × 256 |
| `near_front.png` | 224 × 256 |
| `near_left.png`, `near_right.png` | 64 × 352 |

See the [full file and group rules](ASSET-PACKS.md#asset-packs-validation)
for naming restrictions and metadata.

## Build and share a ZIP

You need the game repository and Python 3.11 or later with Pillow for this
step. From the root of the repository, run the following on macOS or Linux:

```sh
python3 -m venv build/pack-tools
build/pack-tools/bin/python -m pip install Pillow
build/pack-tools/bin/python tools/asset_packs.py build "/path/to/my-jeweler" --out build/local-packs --tag local-test
```

On Windows, use `py -3 -m venv build/pack-tools` to create the environment
and `build/pack-tools/Scripts/python.exe` for the next two commands.

The build command creates `build/local-packs/my-jeweler-0.1.0.zip`. It also creates
a catalog JSON file for publishers. Share just the ZIP, along with any
applicable notices and the game it is for. The tool puts the file list and
checksums into the ZIP's manifest.

In **Manage asset packs**, choose the matching game and **Add local pack**,
then select the ZIP. It replaces the folder with the same pack ID in that
game's load order and retains its enabled or disabled state. If you disabled
it during the earlier check, click **Enable** on the installed pack. Confirm
it appears in **Enabled** and enter the same shop again.

## When the art does not appear

- **Check the game and status.** A pack is enabled separately for each game.
  Reordering is available in the **Enabled** view for the selected game.
  Higher packs take precedence when they supply the same asset. If none
  supplies a usable replacement, the original artwork shows.
- **Check the folder root and file names.** Select the folder that directly
  contains `asset-pack.json`. Compare characters and capitalization in
  the replacement path. Make sure the PNG opens normally and has the
  dimensions expected for its category.
- **Check the whole replacement.** A wall with nine views or a combat sprite
  with only one pose is incomplete. A local folder can still load other
  complete groups. The ZIP builder rejects invalid groups and reports
  what it could not package.
- **Rebuild a rejected ZIP.** Use the build command above from the source
  folder. Editing a generated ZIP can invalidate the record of its files
  and checksums.
- **Verify the exact scene.** Go back to the same location, creature or
  action. A portrait for one shop does not replace another shopkeeper.
  Leave the shop or encounter before applying load-order changes.
