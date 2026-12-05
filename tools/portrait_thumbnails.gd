extends SceneTree

# Writes a portrait folder's ready-made thumbnails and their manifest. Only a
# portrait whose source changed is shrunk again, and a thumbnail without a
# cataloged portrait is removed. Run after adding or replacing portraits:
#   godot --headless --script tools/portrait_thumbnails.gd -- new-art-pack/portraits

# The game's portrait_thumbnail_size; opengold_godot_portrait_thumbnails fails
# when they differ.
const SIZE := 100


func _initialize() -> void:
    var arguments := OS.get_cmdline_user_args()
    if arguments.size() != 1:
        _fail("Name the portrait folder after --")
        return
    var here: String = (get_script() as Script).resource_path.get_base_dir()
    var thumbnail: Script = load(here.path_join("../src/OpenGoldBox/godot/scenes/portrait_thumbnail.gd"))
    var folder := arguments[0]
    var catalog: Variant = JSON.parse_string(FileAccess.get_file_as_string(folder.path_join("portraits.json")))
    if not catalog is Dictionary:
        _fail("Cannot read portraits.json in " + folder)
        return
    var output: String = folder.path_join(thumbnail.FOLDER)
    DirAccess.make_dir_recursive_absolute(output)
    var before: Dictionary = thumbnail.manifest(folder)
    var kept: Dictionary = before.get("sources", {}) if int(before.get("size", 0)) == SIZE else {}
    var sources := {}
    var made := 0
    var names: Array = catalog.keys()
    names.sort()
    for name: String in names:
        var source := folder.path_join(name)
        var hash := FileAccess.get_sha256(source)
        var target := output.path_join(name)
        if hash.is_empty():
            _fail("Cannot read " + source)
            return
        sources[name] = hash
        if kept.get(name, "") == hash and FileAccess.file_exists(target):
            continue
        var image := Image.load_from_file(source)
        if image == null:
            _fail("Cannot load " + source)
            return
        thumbnail.shrink(image, SIZE)
        if image.save_png(target) != OK:
            _fail("Cannot write " + target)
            return
        made += 1
    for file in DirAccess.get_files_at(output):
        if file.ends_with(".png") and not sources.has(file):
            DirAccess.remove_absolute(output.path_join(file))
    var manifest := FileAccess.open(output.path_join(thumbnail.MANIFEST), FileAccess.WRITE)
    manifest.store_string(JSON.stringify({"size": SIZE, "sources": sources}, "  ") + "\n")
    manifest.close()
    print("Portrait thumbnails: ", sources.size(), " listed, ", made, " made")
    quit(0)


func _fail(message: String) -> void:
    printerr(message)
    quit(1)
