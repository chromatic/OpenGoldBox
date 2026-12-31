extends "save_fixture.gd"

const COMPLETION := preload("save_completion.gd")
const SAVED := "Dialogue history fixture"
const LEGACY := "Dialogue legacy fixture"
const QUICK := "Quick save"
const DIARY := "CampaignTown/%Dialogue"
const OPTION := "GameMenu/Options/Interface/Page/Choices/DialogueHistorySize"
const GAMEPLAY := "GameMenu/Options/Gameplay/Scroll/Page/Choices"
const INITIAL := "Read a proclamation.\nMet Éloïse and 日本語."
const LATER := "Found the City Hall."
const AFTER_QUICK := "Explored an unsaved alley."
var fixture := ""


func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--dialogue-fixture="):
            fixture = arg.trim_prefix("--dialogue-fixture=")
    call_deferred("run_checks")


func press(path: String) -> void:
    var button: Button = current_scene.get_node(path)
    require(not button.disabled, "Enabled control: " + path)
    button.pressed.emit()
    await process_frame


func begin_view(slot: String) -> void:
    require(change_scene_to_file("res://scenes/character_creation.tscn") == OK,
        "Open a fresh campaign view")
    await scene_changed
    await press("Party")
    await load_fixture_slot(slot)
    await press("PartyPanel/ActionRow2/Explore")


func reload_slot(slot: String) -> void:
    await press("CampaignTown/%Menu")
    await press("GameMenu/Menu/Load")
    await open_slot(slot)
    await press("PartyPanel/ActionRow2/Explore")


func save_manual(slot: String) -> void:
    await press("CampaignTown/%Menu")
    await press("GameMenu/Menu/Save")
    var dialog: Window = current_scene.get_node("SaveSlots")
    dialog.get_node("Name").text = slot
    await press("SaveSlots/Action")
    if dialog.visible:
        await press("SaveSlots/Action")
    require(not dialog.visible, "The named save is queued")


func location() -> String:
    return current_scene.get_node("CampaignTown/%Coordinates").text


func save_path(label: String) -> String:
    return ProjectSettings.globalize_path("user://saves/" + label.to_utf8_buffer().hex_encode() + ".ogs")


func remember(path: String) -> void:
    originals[path] = FileAccess.get_file_as_bytes(path) if FileAccess.file_exists(path) else null


func write_fixture(label: String) -> String:
    var path := save_path(label)
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    remember(path)
    remember(path + ".bak")
    var output := FileAccess.open(path, FileAccess.WRITE)
    require(output != null and output.store_buffer(FileAccess.get_file_as_bytes(fixture)),
        "Install exploration fixture " + label)
    output.close()
    return path


func run_checks() -> void:
    root.gui_embed_subwindows = true
    TranslationServer.set_locale("en")
    require(FileAccess.file_exists(fixture), "The Original Rules exploration fixture is required")
    var save := write_fixture(SAVED)
    var legacy := write_fixture(LEGACY)
    var quick := save_path(QUICK)
    remember(quick)
    remember(quick + ".bak")
    # Old sidecars cannot be paired with the campaign state. In particular a
    # previous build may have overwritten this one while playing past the save.
    var legacy_sidecar := legacy + ".dialogue.txt"
    remember(legacy_sidecar)
    var sidecar := FileAccess.open(legacy_sidecar, FileAccess.WRITE)
    require(sidecar != null, "Install a stale legacy sidecar")
    sidecar.store_string(AFTER_QUICK)
    sidecar.close()
    var initial_bytes := FileAccess.get_file_as_bytes(save)
    var initial_quick := FileAccess.get_file_as_bytes(quick) if FileAccess.file_exists(quick) else PackedByteArray()

    require(GameLifecycle.dialogue_history_limit_bytes() == 512 * 1024, "Default is 512 KiB")
    await begin_view(SAVED)
    var log_box: RichTextLabel = current_scene.get_node(DIARY)
    var original_passage: String = log_box.call("current_passage")
    log_box.call("restore_history", INITIAL)
    log_box.call("set_history_limit", 11)
    log_box.call("show_passage", "Found a door.")
    log_box.call("show_passage", "Éloïse.")
    require(log_box.get_parsed_text() == "Éloïse.", "The oldest lines roll off but the newest survives")
    log_box.call("show_passage", "ééééééé")
    require(log_box.get_parsed_text() == "ééééé", "Oversized lines retain a valid UTF-8 suffix")

    await press("CampaignTown/%Menu")
    await press("GameMenu/Menu/Options")
    await press("GameMenu/Options/Tabs/Row/InterfaceTab")
    var option: OptionButton = current_scene.get_node(OPTION)
    require(option.item_count == 5 and option.selected == 0, "The five doubling sizes start at 512 KiB")
    option.select(2)
    option.item_selected.emit(2)
    require(GameLifecycle.dialogue_history_limit_bytes() == 2 * 1024 * 1024 and
        log_box.get("_limit") == 2 * 1024 * 1024, "The chosen size applies immediately")
    await press("GameMenu/Options/Close")
    await press("GameMenu/Menu/Resume")

    var lifecycle := root.get_node("ApplicationLifecycle")
    lifecycle.call("hold_save_worker_for_check", true)
    log_box.call("restore_history", INITIAL, original_passage)
    var saved_location := location()
    await save_manual(SAVED)
    require(FileAccess.get_file_as_bytes(save) == initial_bytes, "A queued save does not yet change the slot")
    await press("CampaignTown/%Right")
    var moved_location := location()
    require(moved_location != saved_location, "The game still accepts movement while the writer is held")
    var moved_passage: String = log_box.call("current_passage")
    var quick_history := INITIAL + "\n" + LATER
    log_box.call("restore_history", quick_history, moved_passage)
    await press("CampaignTown/%QuickSave")
    log_box.call("show_passage", AFTER_QUICK)
    require(FileAccess.get_file_as_bytes(save) == initial_bytes, "Playing after Save does not update its pending snapshot")
    lifecycle.call("hold_save_worker_for_check", false)
    require(await COMPLETION.wait_for_write(self, save, initial_bytes), "The named snapshot is written")
    require(await COMPLETION.wait_for_write(self, quick, initial_quick), "The later quick snapshot is written")
    require(not FileAccess.file_exists(save + ".dialogue.txt"), "The atomic snapshot uses no sidecar")

    await reload_slot(SAVED)
    log_box = current_scene.get_node(DIARY)
    require(location() == saved_location and log_box.call("history_text") == INITIAL and
        log_box.call("current_passage") == original_passage,
        "Reload returns both the campaign and dialogue to the named save point")
    log_box.call("show_passage", AFTER_QUICK)
    await reload_slot(SAVED)
    log_box = current_scene.get_node(DIARY)
    require(log_box.call("history_text") == INITIAL, "Reloading the same slot discards unsaved dialogue")

    await press("CampaignTown/%QuickLoad")
    await press("QuickLoad/Load")
    await press("PartyPanel/ActionRow2/Explore")
    log_box = current_scene.get_node(DIARY)
    require(location() == moved_location and log_box.call("history_text") == quick_history and
        log_box.call("current_passage") == moved_passage,
        "Quick Load restores its own campaign position and dialogue boundary")
    log_box.call("show_passage", AFTER_QUICK)
    require(log_box.call("history_text") == quick_history + "\n" + AFTER_QUICK,
        "New exploration is appended after restoring a quick save")

    await reload_slot(LEGACY)
    log_box = current_scene.get_node(DIARY)
    require(not log_box.get_parsed_text().contains("Éloïse") and
        not log_box.get_parsed_text().contains(AFTER_QUICK) and
        log_box.call("current_passage") == original_passage,
        "A save without snapshot history starts at the loaded campaign passage")
    require(FileAccess.get_file_as_string(legacy_sidecar) == AFTER_QUICK,
        "Loading no longer rewrites old dialogue sidecars")
    await check_dialogue_display(log_box)
    restore_files()
    print("Exploration dialogue history passed")
    quit(0)


func check_dialogue_display(log_box: RichTextLabel) -> void:
    await press("CampaignTown/%Menu")
    await press("GameMenu/Menu/Options")
    var rolls := current_scene.get_node_or_null(GAMEPLAY + "/ShowExplorationRolls") as CheckBox
    require(rolls != null and rolls.button_pressed, "Exploration dice details are on by default")
    if rolls == null:
        return
    var normal := current_scene.get_node(GAMEPLAY + "/ExplorationOrdinaryColor") as ColorPickerButton
    var color := current_scene.get_node(GAMEPLAY + "/ExplorationOriginalColor") as ColorPickerButton
    var dice := current_scene.get_node(GAMEPLAY + "/ExplorationRollColor") as ColorPickerButton
    require(normal.color == Color.WHITE and color.color == Color("#ffe45c") and dice.color == Color("#59adff"),
        "Default normal, original and roll colors are independent")
    var custom := Color("#e19ab4")
    require(color.get_picker().get_presets().has(Color("#ffe45c")), "Original yellow is in the preset palette")
    color.color = custom
    color.color_changed.emit(custom)
    var settings := ConfigFile.new()
    require(settings.load(OS.get_environment("OPENGOLD_SETTINGS_FILE")) == OK and
        settings.get_value("exploration_dialogue", "original_color", "") == "e19ab4" and
        normal.color == Color.WHITE and dice.color == Color("#59adff"),
        "The custom RGB value is saved and leaves the other colors alone")
    var authored := "ORIGINAL WORDS"
    var engine := "ENGINE WORDS"
    var roll := "Arden, Dexterity saving throw: d20 14, modifier 1, total 15 vs 13 — success."
    var passage := authored + "\n" + engine + "\n" + roll
    log_box.call("reset_history")
    log_box.call("show_passage", passage, false,
        [Vector3i(0, authored.length(), 1), Vector3i(authored.length() + engine.length() + 2, roll.length(), 2)])
    var history: String = log_box.call("history_for_save")
    require(log_box.get_parsed_text() == passage and history.contains("\u001eOGB:0,14,1\t" + authored)
        and not history.contains("\t" + engine), "Only original prose and roll results receive annotations")
    rolls.button_pressed = false
    require(log_box.get_parsed_text() == authored + "\n" + engine,
        "Hiding dice removes just the roll while preserving the words and their order")
    log_box.call("restore_history", history, passage)
    require(log_box.get_parsed_text() == authored + "\n" + engine,
        "Reopening the saved text preserves the role of each line")
    rolls.button_pressed = true
    require(log_box.get_parsed_text() == passage, "Restoring the toggle shows the retained roll again")
