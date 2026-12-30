extends SceneTree

# The portrait sheet makes a thumbnail from a portrait's small copy where the
# build made one, and from the original where it did not.
# Runs headless: no game files or art.


func _initialize() -> void:
    call_deferred("run_checks")


func require(ok: bool, message: String) -> void:
    if not ok:
        push_error(message)
        quit(1)
        assert(ok, message)


func portrait(file: String, color: Color) -> String:
    var path := ProjectSettings.globalize_path("user://" + file)
    var image := Image.create_empty(64, 64, false, Image.FORMAT_RGB8)
    image.fill(color)
    require(image.save_png(path) == OK, "Cannot write " + path)
    return path


func run_checks() -> void:
    var copied := portrait("copied.png", Color.RED)
    var plain := portrait("plain.png", Color.GREEN)
    # A copy unlike its original shows which of the two was read.
    var copies := ProjectSettings.globalize_path("res://bin/portrait_copies")
    DirAccess.make_dir_recursive_absolute(copies)
    FileAccess.open(copies.path_join(".gdignore"), FileAccess.WRITE).close()
    var copy := copies.path_join(FileAccess.get_md5(copied) + ".jpg")
    var blue := Image.create_empty(32, 32, false, Image.FORMAT_RGB8)
    blue.fill(Color.BLUE)
    require(blue.save_jpg(copy) == OK, "Cannot write " + copy)

    var sheet: Control = load("res://scenes/portrait_sheet.gd").new()
    sheet.size = Vector2(400, 400)
    root.add_child(sheet)
    sheet.show_portraits(PackedStringArray([copied, plain]), PackedStringArray(["a", "b"]), -1, true)
    for frame in range(4):
        await process_frame
    DirAccess.remove_absolute(copy)

    var from_copy: Color = sheet._thumbnails[copied].get_image().get_pixel(0, 0)
    var from_original: Color = sheet._thumbnails[plain].get_image().get_pixel(0, 0)
    require(from_copy.b > 0.9 and from_copy.r < 0.1, "The small copy is read: " + str(from_copy))
    require(from_original.g > 0.9, "A portrait without a copy is read itself: " + str(from_original))
    print("Portrait thumbnail checks passed")
    quit(0)
