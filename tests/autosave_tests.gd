extends "area_crossing_tests.gd"

const OPTIONS := "GameMenu/Options/Gameplay/Scroll/Page/Choices/"
const AUTO_SLOT := "Autosave"


func configure(map_changes: bool, timed: bool, restricted := false) -> void:
    await press("CampaignTown/%Menu")
    await press("GameMenu/Menu/Options")
    var exit_only: CheckBox = current_scene.get_node(OPTIONS + "ExitOnlySave")
    exit_only.button_pressed = false
    var maps: CheckBox = current_scene.get_node(OPTIONS + "MapAutosave")
    var time: CheckBox = current_scene.get_node(OPTIONS + "TimedAutosave")
    maps.button_pressed = map_changes
    time.button_pressed = timed
    var interval: OptionButton = current_scene.get_node(OPTIONS + "AutosaveInterval")
    require(interval.disabled == not timed, "An interval is selectable only when timed autosave is enabled")
    if timed:
        require(interval.get_item_text(0) == "1 minute" and interval.get_item_text(5) == "1 hour",
            "Intervals include minutes and hours")
        interval.select(0)
        interval.item_selected.emit(0)
    if restricted:
        exit_only.button_pressed = true
        require(maps.disabled and time.disabled and interval.disabled and
            maps.button_pressed and time.button_pressed, "Exit-Only Save pauses both autosave options")
    await press("GameMenu/Options/Close")
    await press("GameMenu/Menu/Resume")


func cross_to_slums() -> void:
    for attempt in range(8):
        await face("West")
        if await step_forward():
            require_at("Slums", "15, 4", "West")
            return
        await explore_fixture()
    require(false, "The west gate reaches the Slums without a wandering fight")


func elapse_interval() -> void:
    Engine.time_scale = 120
    for frame in range(42):
        await process_frame
    Engine.time_scale = 1


func autosave_bytes() -> PackedByteArray:
    var path := slot_path(AUTO_SLOT)
    return FileAccess.get_file_as_bytes(path) if FileAccess.file_exists(path) else PackedByteArray()


func read_autosave() -> void:
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    await press("Party")
    await press("PartyPanel/Load")
    await open_slot(AUTO_SLOT)
    await press("PartyPanel/ActionRow2/Explore")


func run_checks() -> void:
    root.gui_embed_subwindows = true
    TranslationServer.set_locale("en")
    if OS.get_cmdline_user_args().has("--verify-autosave"):
        await read_autosave()
        require_at("Slums", "15, 4", "East")
        await press("CampaignTown/%Menu")
        await press("GameMenu/Menu/Options")
        var interval: OptionButton = current_scene.get_node(OPTIONS + "AutosaveInterval")
        require(current_scene.get_node(OPTIONS + "MapAutosave").button_pressed and
            current_scene.get_node(OPTIONS + "TimedAutosave").button_pressed and
            not interval.disabled and interval.get_item_text(interval.selected) == "1 minute",
            "Both triggers and the player's interval persist across a fresh process")
        print("Autosave preferences and destination restored")
        quit(0)
        return

    require(FileAccess.file_exists(fixture), "Install the West Gate campaign fixture")
    var path := slot_path(FIXTURE_SLOT)
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    require(DirAccess.copy_absolute(fixture, path) == OK, "The isolated campaign save is ready")
    await explore_fixture()
    await press("CampaignTown/%Menu")
    await press("GameMenu/Menu/Options")
    require(not current_scene.get_node(OPTIONS + "MapAutosave").button_pressed and
        not current_scene.get_node(OPTIONS + "TimedAutosave").button_pressed,
        "Both autosave triggers default off")
    await press("GameMenu/Options/Close")
    await press("GameMenu/Menu/Resume")
    await cross_to_slums()
    await elapse_interval()
    require(autosave_bytes().is_empty(), "With both triggers off, travel and time do not write a save")

    await explore_fixture()
    await configure(true, false)
    await elapse_interval()
    require(autosave_bytes().is_empty(), "With only map autosave, stationary exploration does not save")
    await cross_to_slums()
    require(await SAVE_COMPLETION.wait_for_write(self, slot_path(AUTO_SLOT)), "Autosave writes its snapshot")
    var after_map := autosave_bytes()
    require(not after_map.is_empty(), "Crossing the West Gate saves the settled Slums arrival")
    await read_autosave()
    require_at("Slums", "15, 4", "West")

    await explore_fixture()
    await configure(false, true)
    await cross_to_slums()
    require(autosave_bytes() == after_map, "With only timed autosave, crossing a map does not save early")
    await face("East")
    await press("CampaignTown/%Menu")
    await elapse_interval()
    require(autosave_bytes() == after_map, "Paused menus do not count toward the interval")
    await press("GameMenu/Menu/Resume")
    await elapse_interval()
    require(await SAVE_COMPLETION.wait_for_write(self, slot_path(AUTO_SLOT), after_map), "Autosave writes its snapshot")
    var after_timer := autosave_bytes()
    require(after_timer != after_map and not after_timer.is_empty(), "Elapsed exploration saves the updated facing")
    await read_autosave()
    require_at("Slums", "15, 4", "East")

    await explore_fixture()
    await configure(true, true, true)
    await cross_to_slums()
    await elapse_interval()
    require(autosave_bytes() == after_timer, "Exit-Only Save blocks both triggers during play")
    await explore_fixture()
    await configure(true, true)
    await cross_to_slums()
    require(await SAVE_COMPLETION.wait_for_write(self, slot_path(AUTO_SLOT), after_timer), "Autosave writes its snapshot")
    var after_both := autosave_bytes()
    require(after_both != after_timer and not after_both.is_empty(), "Map changes still autosave with both triggers enabled")
    await face("East")
    await elapse_interval()
    require(await SAVE_COMPLETION.wait_for_write(self, slot_path(AUTO_SLOT), after_both),
        "The timer still saves with both triggers enabled")

    print("Map and timed autosave triggers passed")
    quit(0)
