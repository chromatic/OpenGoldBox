extends "save_fixture.gd"

# The new art's portraits and their ready-made thumbnails: every cataloged
# portrait is full size and has a thumbnail made from its file as it is now
# (tools/portrait_thumbnails.gd), and the
# picker's sheet shrinks a portrait itself when its folder's has gone stale.
const PortraitThumbnail := preload("res://scenes/portrait_thumbnail.gd")


func _initialize() -> void:
    call_deferred("run_checks")


# A PNG's width and height, the first fields of its header chunk.
func png_size(path: String) -> Vector2i:
    var file := FileAccess.open(path, FileAccess.READ)
    if file == null:
        return Vector2i.ZERO
    file.big_endian = true
    file.seek(16)
    var width := file.get_32()
    return Vector2i(width, file.get_32())


func run_checks() -> void:
    var theme: Theme = load("res://themes/opengold.tres")
    var size := theme.get_constant("portrait_thumbnail_size", "OpenGoldMetrics")
    var folder := OS.get_environment("OPENGOLD_NEW_ART_DIR").path_join("portraits")
    var catalog: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(folder.path_join("portraits.json")))
    var names: Array = catalog.keys()
    names.sort()
    var manifests := {}
    var missing := []
    for name: String in names:
        if PortraitThumbnail.ready_made(folder.path_join(name), size, manifests) == null:
            missing.append(name)
    require(missing.is_empty(), "Run tools/portrait_thumbnails.gd: no current thumbnail for " + str(missing.slice(0, 5)) + " of " + str(missing.size()))
    require(manifests[folder]["sources"].size() == names.size(), "The manifest lists only cataloged portraits")
    # A current thumbnail shows its portrait decoded when the thumbnail was made;
    # the header gives the size without decoding it again.
    var odd := names.filter(func(name: String) -> bool: return png_size(folder.path_join(name)) != Vector2i(1254, 1254))
    require(odd.is_empty(), "Every portrait is 1254 x 1254: " + str(odd.slice(0, 5)))

    # The tool and the sheet shrink alike.
    for name: String in [names[0], names[names.size() / 2], names[-1]]:
        var shrunk := Image.load_from_file(folder.path_join(name))
        PortraitThumbnail.shrink(shrunk, size)
        var kept := PortraitThumbnail.ready_made(folder.path_join(name), size, manifests)
        require(kept.get_data() == shrunk.get_data(), "Run tools/portrait_thumbnails.gd: " + name + " shrinks differently now")

    var copy := ProjectSettings.globalize_path("user://thumbnails-check")
    DirAccess.make_dir_recursive_absolute(copy.path_join(PortraitThumbnail.FOLDER))
    var file := copy.path_join(names[0])
    DirAccess.copy_absolute(folder.path_join(names[0]), file)
    DirAccess.copy_absolute(folder.path_join(PortraitThumbnail.FOLDER).path_join(names[0]), copy.path_join(PortraitThumbnail.FOLDER).path_join(names[0]))
    var listed := FileAccess.open(copy.path_join(PortraitThumbnail.FOLDER).path_join(PortraitThumbnail.MANIFEST), FileAccess.WRITE)
    listed.store_string(JSON.stringify({"size": size, "sources": {names[0]: FileAccess.get_sha256(file)}}))
    listed.close()
    require(PortraitThumbnail.ready_made(file, size, {}) != null, "A current thumbnail is used")
    require(PortraitThumbnail.ready_made(file, size + 1, {}) == null, "A thumbnail of another size is not used")
    DirAccess.copy_absolute(folder.path_join(names[1]), file)
    require(PortraitThumbnail.ready_made(file, size, {}) == null, "A replaced portrait's old thumbnail is not used")
    print("Portrait thumbnail checks passed")
    quit(0)
