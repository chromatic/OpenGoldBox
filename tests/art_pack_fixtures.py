"""Small offline ZIPs for the game installer. Uses only the standard library."""
from hashlib import sha256
import json
from pathlib import Path
import sys
from zipfile import ZipFile, ZipInfo


def write(folder, name, content, *, pack_id="fixture", version="1.0.0", link=False):
    info = {
        "format": "opengold-new-art-pack-v1", "content": "art", "engine_api": 1,
        "id": pack_id, "version": version, "name": name, "games": ["POOLRAD"],
        "author": "Team", "source": "Local fixture", "description": "Example",
        "license": "MPL-2.0", "credits": {next(iter(content)): "Artist"},
        "files": {k: sha256(v).hexdigest() for k, v in content.items()},
    }
    with ZipFile(folder / f"{name}.zip", "w") as output:
        files = {"new-art-pack.json": json.dumps(info).encode(), **content}
        for path, data in files.items():
            entry = ZipInfo(path)
            entry.create_system = 3
            entry.external_attr = (0o120777 if link and path.endswith(".png") else 0o100644) << 16
            output.writestr(entry, data)


def main(folder):
    folder.mkdir(parents=True, exist_ok=True)
    target = "missiles/boulder.png"
    png = (Path(__file__).resolve().parents[1] / "new-art-pack" / target).read_bytes()
    write(folder, "first", {target: png})
    write(folder, "second", {target: png}, pack_id="alternate")
    write(folder, "update", {target: png}, version="1.1.0")
    write(folder, "link", {target: png}, link=True)
    write(folder, "escape", {"../outside.png": png})
    write(folder, "script", {"portraits/script.gd": b"extends Node"})
    write(folder, "case", {"portraits/NPCs/J.png": png, "portraits/NPCs/j.png": png})
    write(folder, "broken", {target: b"broken"})
    write(folder, "partial", {"monsters/mon1cha_dax_107/item_001__one_hand/ready.png": png})
    raw = (folder / "first.zip").read_bytes()
    (folder / "truncated.zip").write_bytes(raw[:-1])
    (folder / "corrupt.zip").write_bytes(raw.replace(png, b"x" * len(png)))


if __name__ == "__main__":
    main(Path(sys.argv[1]))
