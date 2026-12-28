extends "save_fixture.gd"

# The effects at work on a member (#1258), on the exploration screen as a
# player sees them: opengold_character_sheet_tests writes a party of four, one
# under six effects, one downed and blinded, one dead and one with nothing.
const SLOT := "Effects fixture"
const MIRA := ["Bless", "Protection from Evil", "Resist Fire", "Invisible", "Mirror Image", "Blinded"]
var fixture := ""
var capture := ""


func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--sheet-fixture="):
            fixture = arg.trim_prefix("--sheet-fixture=").get_base_dir().path_join("effects.ogs")
        # --capture=<folder> saves the pictures a reviewer compares.
        if arg.begins_with("--capture="):
            capture = arg.trim_prefix("--capture=")
    call_deferred("run_checks")


func settle(frames := 8) -> void:
    for frame in range(frames):
        await process_frame


func press(path: String) -> void:
    var button: Button = current_scene.get_node(path)
    require(not button.disabled, "Disabled control: " + path)
    button.pressed.emit()
    await settle()


func member(slot: int) -> Button:
    return current_scene.get_node("CampaignTown/%PartyList/Rows/Member" + str(slot))


func status(slot: int) -> String:
    return (member(slot).get_node("Status") as Label).text


func resize(width: int, height: int, percent := 100) -> void:
    root.size = Vector2i(width, height)
    require(root.get_node("DisplayLayout").set_text_size(percent), "Set the text size")
    await settle()


func shoot(picture: String) -> void:
    if capture.is_empty():
        return
    await RenderingServer.frame_post_draw
    root.get_texture().get_image().save_png(capture.path_join(picture + ".png"))


func load_party() -> void:
    var path := ProjectSettings.globalize_path("user://saves/" + SLOT.to_utf8_buffer().hex_encode() + ".ogs")
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    var file := FileAccess.open(path, FileAccess.WRITE)
    file.store_buffer(FileAccess.get_file_as_bytes(fixture))
    file.close()
    root.gui_embed_subwindows = true
    TranslationServer.set_locale("en")
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    await press("Party")
    await press("PartyPanel/Load")
    await open_slot(SLOT)
    await press("PartyPanel/ActionRow2/Explore")
    await settle(20)


func check_cards(context: String) -> void:
    # The smallest window's card is too narrow for both words.
    require(status(1) == "Downed, Blinded" or (root.size.x == 1120 and status(1) == "Downed, …"),
        context + ": downed comes first: " + status(1))
    require(status(2) == "Dead", context + ": the dead member: " + status(2))
    require(status(3).is_empty(), context + ": nothing at work leaves the line blank: " + status(3))
    var line: Label = member(0).get_node("Status")
    var width := line.get_theme_font("font").get_string_size(line.text, HORIZONTAL_ALIGNMENT_LEFT, -1,
        line.get_theme_font_size("font_size")).x
    var told := line.text.trim_suffix(", …").split(", ")
    require(line.text.ends_with(", …") and told == PackedStringArray(MIRA).slice(0, told.size()),
        "%s: whole names, then an ellipsis: %s" % [context, line.text])
    require(width <= line.size.x and Rect2(Vector2.ZERO, member(0).size).encloses(line.get_rect()),
        "%s: the line stays in the card: %s in %s" % [context, line.get_rect(), member(0).size])
    var hover: String = member(0).get_tooltip(line.get_rect().get_center())
    for effect: String in MIRA:
        require(hover.count(effect) == 1, "%s: hovering the line tells %s once: %s" % [context, effect, hover])


func run_checks() -> void:
    await load_party()
    for dimensions: Vector2i in [Vector2i(1920, 1080), Vector2i(1600, 1000), Vector2i(1120, 800)]:
        await resize(dimensions.x, dimensions.y)
        check_cards(str(dimensions))
        await shoot("cards_%d" % dimensions.x)
    await resize(1920, 1080)
    restore_files()
    print("Sheet view passed: effects")
    quit(0)
