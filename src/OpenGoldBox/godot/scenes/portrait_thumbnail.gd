extends RefCounted

# A portrait's thumbnail, and the ready-made ones a portrait folder carries in
# thumbnails/ (tools/portrait_thumbnails.gd writes them). thumbnails.json there
# names the size and, for each portrait, the SHA-256 of the source it was made
# from, so a portrait replaced since is shrunk from its new file.
const FOLDER := "thumbnails"
const MANIFEST := "thumbnails.json"


# Shrinks a portrait, in place, to a thumbnail of the given size.
static func shrink(image: Image, size: int) -> void:
    # Lanczos reads every source pixel under its kernel. Halving a large source
    # first leaves it a quarter of them, with no visible difference.
    if image.get_width() >= size * 4:
        image.shrink_x2()
    image.resize(size, size, Image.INTERPOLATE_LANCZOS)


# A folder's manifest; empty without one that can be read.
static func manifest(folder: String) -> Dictionary:
    var path := folder.path_join(FOLDER).path_join(MANIFEST)
    if not FileAccess.file_exists(path):
        return {}
    var read: Variant = JSON.parse_string(FileAccess.get_file_as_string(path))
    return read if read is Dictionary else {}


# The ready-made thumbnail of a portrait file, or null when its folder has none
# of this size made from the file as it is now. `manifests` keeps each folder's
# manifest once it is read.
static func ready_made(file: String, size: int, manifests: Dictionary) -> Image:
    var folder := file.get_base_dir()
    if not manifests.has(folder):
        manifests[folder] = manifest(folder)
    var listed: Dictionary = manifests[folder]
    var name := file.get_file()
    if int(listed.get("size", 0)) != size or not listed.get("sources", {}).has(name):
        return null
    var thumbnail := folder.path_join(FOLDER).path_join(name)
    if not FileAccess.file_exists(thumbnail) or listed["sources"][name] != FileAccess.get_sha256(file):
        return null
    return Image.load_from_file(thumbnail)
