extends "save_fixture.gd"

# Original-data integration: OPENGOLD_GAME_DIR must point at the installed game
# the fixture was written for. The fixture (goblins.ogs from
# OPENGOLD_SLUMS_FIXTURES in opengold_expedition_tests) is the party on a Slums
# street, one step from angry goblins two squares away. They walk up through
# all three distance frames while the menu waits, and its choices still act on
# the distance the rules keep.
const EXPLORATION_INPUT = preload("exploration_test_input.gd")
const SLOT := "Approach fixture"
const CHOICES := ["Fight", "Wait", "Flee", "Advance"]
var fixture := ""


func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--slums-fixture="):
            fixture = arg.trim_prefix("--slums-fixture=")
    call_deferred("run_checks")


func settle(frames := 5) -> void:
    for frame in range(frames):
        await process_frame


func press(path: String) -> void:
    var button: Button = current_scene.get_node(path)
    require(not button.disabled, "Disabled control: " + path)
    button.pressed.emit()
    await settle()


func town() -> Control:
    return current_scene.get_node("CampaignTown")


func choices() -> Array:
    var list: ItemList = town().get_node("%Choices")
    return range(list.item_count).map(func(row: int) -> String: return list.get_item_text(row))


# Loads the save and steps forward to the goblins. On Easy a load keeps the
# save's dice, so every run meets the same ones.
func meet_goblins() -> void:
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle(12)
    await press("Party")
    await press("PartyPanel/Load")
    await open_slot(SLOT)
    if not town().visible:
        await press("PartyPanel/ActionRow2/Explore")
    EXPLORATION_INPUT.tap(root, KEY_UP)
    var give_up := Engine.get_process_frames() + 1200
    while choices() != CHOICES and Engine.get_process_frames() < give_up:
        await process_frame
    require(choices() == CHOICES, "The goblins' meeting offers its choices: %s" % [choices()])


# Each stage's distance frame and its place in the 88-pixel view, in order.
func watch_approach() -> Array:
    var stages := []
    var give_up := Engine.get_process_frames() + 360
    while Engine.get_process_frames() < give_up:
        var visuals: Dictionary = town().tour_visuals()
        require(visuals.has("sprite") and not visuals.has("picture"), "The goblins stand in the 3D view")
        if stages.is_empty() or stages[-1]["frame"] != visuals["sprite_frame"]:
            stages.append({"frame": visuals["sprite_frame"], "place": visuals["sprite_rect"],
                "at": Engine.get_process_frames()})
        await process_frame
    return stages


func check_approach() -> void:
    var stages := await watch_approach()
    require(stages.map(func(stage: Dictionary) -> int: return stage["frame"]) == [2, 1, 0],
        "The goblins come through every distance and stop before the party: %s" % [stages])
    for near in [1, 2]:
        var before: Rect2 = stages[near - 1]["place"]
        var after: Rect2 = stages[near]["place"]
        require(after.size.y > before.size.y and after.end.y > before.end.y,
            "Each stage is larger and stands lower: %s after %s" % [after, before])
        var frames: int = stages[near]["at"] - stages[near - 1]["at"]
        require(frames >= 55 and frames <= 65, "Each approach stage lasts about one second: %d frames" % frames)
    require((stages[2]["place"] as Rect2).end.y == 88, "The nearest stands at the view's foot")
    require((stages[0]["place"] as Rect2).end.y < 66, "The farthest stands up toward the vanishing point")
    require(choices() == CHOICES, "The choices stay as they were: %s" % [choices()])

func enter_key(pressed: bool, echo := false) -> void:
    var event := InputEventKey.new()
    event.keycode = KEY_ENTER
    event.physical_keycode = KEY_ENTER
    event.pressed = pressed
    event.echo = echo
    root.push_input(event, true)

func check_fight_close_up() -> void:
    town().get_node("%Choices").select(CHOICES.find("Fight"))
    enter_key(true)
    await settle()
    var prompt: Control = town().get_node("TourVisuals/FightPrompt")
    require(prompt.is_visible_in_tree() and prompt.get_node("Text").text == "Press any key to continue",
        "Return at the near sprite opens the separate close-up and shows the key prompt")
    var pictures := {}
    for frame in range(240):
        enter_key(true, true)
        await process_frame
        require(EXPLORATION_INPUT.close_up_waits(town()) and not current_scene.has_node("CampaignCombat"),
            "Holding the first key and waiting past the former timeout keeps the close-up open")
        var picture: Texture2D = town().tour_visuals().get("picture")
        require(picture != null, "The close-up still draws the goblin")
        if picture: pictures[picture.get_instance_id()] = true
    require(pictures.size() == 2, "The original goblin close-up alternates its two frames")
    enter_key(false)
    EXPLORATION_INPUT.tap(root, KEY_ESCAPE)
    await settle()
    require(current_scene.has_node("CampaignCombat") and not current_scene.get_node("GameMenu").visible,
        "A fresh key opens combat without becoming a combat command")


func choose(label: String) -> void:
    town().get_node("%Choices").select(CHOICES.find(label))
    await press("CampaignTown/%Continue")


# Advance still takes one step of the two the rules keep; a second brings the
# goblins face to face, where Parley replaces it. They do not walk up again.
func check_advance() -> void:
    await choose("Advance")
    require(choices() == CHOICES and town().tour_visuals()["sprite_frame"] == 0,
        "One step on, the goblins still stand before the party: %s" % [choices()])
    await choose("Advance")
    require(choices().back() == "Parley", "Two steps on, the party may parley: %s" % [choices()])


func run_checks() -> void:
    require(not fixture.is_empty(), "--slums-fixture required")
    var settings := ConfigFile.new()
    settings.set_value("game", "difficulty", "easy")
    settings.set_value("art", "walls", "original")
    require(settings.save(OS.get_environment("OPENGOLD_SETTINGS_FILE")) == OK, "The check has its own settings")
    var path := ProjectSettings.globalize_path("user://saves/" + SLOT.to_utf8_buffer().hex_encode() + ".ogs")
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    originals[path] = FileAccess.get_file_as_bytes(path) if FileAccess.file_exists(path) else null
    var file := FileAccess.open(path, FileAccess.WRITE)
    file.store_buffer(FileAccess.get_file_as_bytes(fixture))
    file.close()
    root.gui_embed_subwindows = true
    await meet_goblins()
    EXPLORATION_INPUT.tap(root, KEY_ENTER)
    require(choices() == CHOICES and not EXPLORATION_INPUT.close_up_waits(town()),
        "Return cannot skip the distant approach frames")
    await check_approach()
    await check_fight_close_up()
    await meet_goblins()
    var frames := 0
    while town().tour_visuals().get("sprite_frame", -1) != 0 and frames < 180:
        frames += 1
        await process_frame
    await check_advance()
    restore_files()
    print("Approach checks passed")
    quit(0)
