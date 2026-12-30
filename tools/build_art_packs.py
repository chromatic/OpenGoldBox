"""Build category-specific downloadable packs from the generated art source pack."""
import argparse
import json
from pathlib import Path
import shutil
import tempfile

from PIL import Image, ImageOps

import asset_packs


PLAYER_PORTRAIT_SIDE = 120
ORIGINAL_PLAYER_PORTRAIT_SIDE = 1254
PACKS = {
    "portraits": ("Portraits", ("portraits",)),
    "monsters": ("Monster Combat Sprites", ("monsters",)),
    "walls": ("First-Person Walls", ("walls",)),
    "misc": ("Projectiles and Misc", ("missiles", "closeups")),
}


def resize_portrait(source, destination, player_portrait):
    with Image.open(source, formats=["PNG"]) as original:
        asset_packs.require(original.n_frames == 1, f"Animated portrait: {source}")
        has_alpha = "A" in original.getbands() or "transparency" in original.info
        image = original.convert("RGBA" if has_alpha else "RGB")
        if player_portrait:
            if image.width != image.height:
                image = image.convert("RGBA")
            side = PLAYER_PORTRAIT_SIDE
            result = ImageOps.pad(image, (side, side), Image.Resampling.BICUBIC, color=(0, 0, 0, 0))
        else:
            scale = PLAYER_PORTRAIT_SIDE / ORIGINAL_PLAYER_PORTRAIT_SIDE
            size = tuple(max(1, round(side * scale)) for side in image.size)
            result = image.resize(size, Image.Resampling.BICUBIC)
        result.info.clear()
        result.save(destination, format="PNG", optimize=True)

def build_category(source_meta, files, groups, category, out, tag, version):
    label, directories = PACKS[category]
    selected_groups = {key: paths for key, paths in groups.items()
                       if key.split("/", 1)[0] in directories}
    asset_packs.require(selected_groups, f"No artwork for {label}")
    selected_paths = {name for paths in selected_groups.values() for name in paths}
    if category == "portraits" and asset_packs.PORTRAITS in files:
        selected_paths.add(asset_packs.PORTRAITS)
    metadata = {**source_meta,
                "id": f"{source_meta['id']}-{category}",
                "name": f"{source_meta['name'].removesuffix(' • Complete Art')} • {label}",
                "version": version,
                "description": f"{label} for {', '.join(source_meta['games'])}. "
                               f"{source_meta['description']}",
                "credits": {key: artist for key, artist in source_meta.get("credits", {}).items()
                            if key in selected_groups}}
    previews = [key for key in source_meta.get("previews", []) if key in selected_groups]
    metadata["previews"] = previews or [next(iter(selected_groups))]
    with tempfile.TemporaryDirectory(prefix="opengold-art-") as temporary:
        staging = Path(temporary)
        (staging / asset_packs.MANIFEST).write_bytes(asset_packs.encode(metadata))
        for name in sorted(selected_paths):
            target = staging / name
            target.parent.mkdir(parents=True, exist_ok=True)
            if category == "portraits" and name.endswith(".png"):
                resize_portrait(files[name], target, player_portrait=name.count("/") == 1)
            else:
                shutil.copyfile(files[name], target)
        asset_packs.build(staging, out, tag)


def main(category=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--tag", required=True)
    parser.add_argument("--version", required=True, help="Version of the output packs")
    if category is None:
        parser.add_argument("--category", action="append", choices=PACKS, required=True,
                            help="Repeat for each pack to build")
    args = parser.parse_args()

    try:
        source = args.source.resolve()
        out = args.out.resolve()
        asset_packs.require(not out.is_relative_to(source),
                            "Output must be outside the source art folder")
        metadata = json.loads((source / asset_packs.MANIFEST).read_bytes())
        asset_packs.validate_metadata(metadata)
        files, groups, _ = asset_packs.collect(source)
        categories = [category] if category else dict.fromkeys(args.category)
        for selected in categories:
            build_category(metadata, files, groups, selected, out, args.tag, args.version)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
