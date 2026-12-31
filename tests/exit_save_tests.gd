extends "quick_save_tests.gd"

const OPTIONS := "GameMenu/Options/Gameplay/Scroll/Page/Choices/"
const SETUP := "RulesDialog/Rows/ExitOnlySave"


func named_save(name: String) -> String:
    return ProjectSettings.globalize_path("user://saves/" + name.to_utf8_buffer().hex_encode() + ".ogs")


func wait_for_exit_save_error() -> AcceptDialog:
    var deadline := Time.get_ticks_msec() + 30000
    var problem: AcceptDialog = root.get_node_or_null("ApplicationLifecycle/ExitSaveError")
    while (problem == null or not problem.visible) and Time.get_ticks_msec() < deadline:
        await process_frame
        problem = root.get_node_or_null("ApplicationLifecycle/ExitSaveError")
    require(problem != null and problem.visible and "Cannot save before exiting" in problem.dialog_text,
        "A write failure leaves the campaign open and explains the error")
    return problem


func check_pending_quick_save_at_exit() -> void:
    var path := quick_save_file()
    require(DirAccess.make_dir_recursive_absolute(path) == OK, "Block the quick save destination")
    var lifecycle := root.get_node("ApplicationLifecycle")
    lifecycle.hold_save_worker_for_check(true)
    await key(KEY_F5)
    await open_menu()
    await press("GameMenu/Menu/Desktop")
    lifecycle.hold_save_worker_for_check(false)
    var problem := await wait_for_exit_save_error()
    problem.hide()
    require(DirAccess.remove_absolute(path) == OK, "Make the quick slot writable again")


func new_campaign(restricted: bool) -> void:
    change_scene_to_file("res://scenes/startup.tscn")
    for frame in range(300):
        await process_frame
        if current_scene and current_scene.has_node("RulesDialog") and current_scene.get_node("RulesDialog").visible:
            break
    var checkbox := current_scene.get_node_or_null(SETUP) as CheckBox
    require(checkbox != null and checkbox.is_visible_in_tree() and not checkbox.button_pressed,
        "New-game setup offers Exit Only Save, unchecked by default")
    if checkbox == null:
        return
    var rules_select := current_scene.get_node("RulesDialog/Rows/Rules") as OptionButton
    rules_select.select(1)
    rules_select.item_selected.emit(1)
    checkbox.button_pressed = restricted
    await press("RulesDialog/Rows/Begin")
    await reach_exploring()
    for attempt in 500:
        var menu := await open_menu()
        var ready := not (menu.get_node("Menu/Load") as Button).disabled
        await press("GameMenu/Menu/Resume")
        if ready:
            return
        var advance := town().get_node("%Continue") as Button
        if advance.visible and not advance.disabled:
            advance.pressed.emit()
            await settle()
        else:
            await create_timer(0.25).timeout
    require(false, "The New Phlan opening reaches ordinary exploration")


func run_checks() -> void:
    root.gui_embed_subwindows = true
    Engine.time_scale = 8
    if OS.get_cmdline_user_args().has("--verify-exit-save"):
        change_scene_to_file("res://scenes/startup.tscn")
        await settle()
        var main: Window = current_scene.get_node("MainMenu")
        for frame in range(300):
            if main.visible:
                break
            await process_frame
        var next: Button = main.get_node("Buttons/Continue")
        require(main.visible and not next.disabled, "Continue recognizes the exit save after restart")
        next.pressed.emit()
        for frame in range(300):
            if current_scene.name == "CharacterCreation":
                break
            await process_frame
        if not town() or not town().visible:
            await press("PartyPanel/ActionRow2/Explore")
        await reach_exploring()
        require(location() == FileAccess.get_file_as_string("user://expected-exit-location"),
            "Continue restored the position and facing at exit")
        await open_menu()
        require(current_scene.get_node("GameMenu/Menu/Save").disabled,
            "Exit-Only Save restriction persists on restart")
        await press("GameMenu/Menu/Options")
        require(current_scene.get_node_or_null(OPTIONS + "ExitOnlySave") == null,
            "The pause Options page does not expose a global save-mode switch")
        await press("GameMenu/Options/Close")
        await press("GameMenu/Menu/Resume")
        await key(KEY_F9)
        await confirm_quick_load()
        var normal := await open_menu()
        require(not (normal.get_node("Menu/Save") as Button).disabled and
            not (normal.get_node("Menu/QuickSave") as Button).disabled,
            "Quick-loading the ordinary campaign restores unrestricted saving")
        await press("GameMenu/Menu/Load")
        var slots := current_scene.get_node("SaveSlots") as Window
        require(slots.visible, "The restarted game can load a manual save too")
        var list := slots.get_node("Slots") as ItemList
        var found := false
        for index in list.item_count:
            if list.get_item_text(index) == "Manual baseline":
                list.select(index)
                list.item_selected.emit(index)
                await press("SaveSlots/Action")
                await press("SaveSlots/Action")
                found = true
                break
        require(found and not slots.visible and not (current_scene.get_node("PartyPanel/Save") as Button).disabled,
            "The named save also restores ordinary saving after a restart")
        print("Exit save restored")
        quit(0)
        return

    var settings_path := OS.get_environment("OPENGOLD_SETTINGS_FILE")
    var legacy_settings := ConfigFile.new()
    require(legacy_settings.load(settings_path) == OK, "The isolated settings file exists")
    legacy_settings.set_value("save", "exit_only", "on")
    require(legacy_settings.save(settings_path) == OK, "Write the retired application-wide preference")
    await new_campaign(false)
    if not town():
        return
    await check_pending_quick_save_at_exit()
    await open_menu()
    await press("GameMenu/Menu/Save")
    var dialog: Window = current_scene.get_node("SaveSlots")
    dialog.get_node("Name").text = "Manual baseline"
    dialog.get_node("Name").text_changed.emit("Manual baseline")
    await press("SaveSlots/Action")
    await key(KEY_F5)
    require(await SAVE_COMPLETION.wait_for_write(self, named_save("Manual baseline")), "The named save completes")
    require(await SAVE_COMPLETION.wait_for_write(self, quick_save_file()), "The quick save completes")
    var prior_quick := FileAccess.get_file_as_bytes(quick_save_file())

    var autosave_path := named_save("Autosave")
    require(not FileAccess.file_exists(autosave_path), "The first campaign used the default autosave preferences")
    var autosave_settings := ConfigFile.new()
    require(autosave_settings.load(settings_path) == OK, "Read the current test settings")
    autosave_settings.set_value("save", "autosave_map_changes", "on")
    autosave_settings.set_value("save", "autosave_timed", "on")
    autosave_settings.set_value("save", "autosave_interval_minutes", "1")
    require(autosave_settings.save(settings_path) == OK, "Enable autosaves globally before choosing Exit Only Save")
    await new_campaign(true)
    var previous_scale := Engine.time_scale
    Engine.time_scale = 120
    for frame in 42:
        await process_frame
    Engine.time_scale = previous_scale
    require(not FileAccess.file_exists(autosave_path), "An elapsed autosave interval writes nothing in this campaign")
    await turn_right()
    var location_file := FileAccess.open("user://expected-exit-location", FileAccess.WRITE)
    location_file.store_string(location())
    location_file.close()

    var menu := await open_menu()
    require(menu.get_node("Menu/Save").disabled and menu.get_node("Menu/QuickSave").disabled,
        "The campaign choice disables both ordinary save controls")
    await press("GameMenu/Menu/Options")
    require(current_scene.get_node_or_null(OPTIONS + "ExitOnlySave") == null,
        "Exit Only Save is chosen at setup")
    require(current_scene.get_node(OPTIONS + "MapAutosave").disabled and
        current_scene.get_node(OPTIONS + "MapAutosave").button_pressed and
        current_scene.get_node(OPTIONS + "TimedAutosave").disabled and
        current_scene.get_node(OPTIONS + "TimedAutosave").button_pressed and
        current_scene.get_node(OPTIONS + "AutosaveInterval").disabled,
        "Both autosave triggers are disabled for this campaign")
    await press("GameMenu/Options/Close")
    await press("GameMenu/Menu/Resume")
    var quick_save: Button = town().get_node("%QuickSave")
    var quick_load: Button = town().get_node("%QuickLoad")
    require(quick_save.disabled and quick_save.tooltip_text.contains("Exit-Only Save is enabled."),
        "Exploration Quick Save is disabled and explains the restriction")
    require(not quick_load.disabled, "Exit-Only Save still lets players load their existing slot")
    await key(KEY_F5)
    var exit_path := named_save("Exit save")
    require(note() == "Exit-Only Save is enabled." and
        FileAccess.get_file_as_bytes(quick_save_file()) == prior_quick and not FileAccess.file_exists(exit_path),
        "F5 cannot write an exit save or replace the quick save")

    require(DirAccess.make_dir_absolute(exit_path) == OK, "Block the exit save destination")
    await open_menu()
    await press("GameMenu/Menu/Desktop")
    var problem := await wait_for_exit_save_error()
    problem.hide()
    require(DirAccess.remove_absolute(exit_path) == OK, "Make the exit slot writable again")
    current_scene.tree_exiting.connect(func():
        if FileAccess.file_exists(exit_path):
            print("Exit save written through the desktop button")
        else:
            push_error("No exit save was written"))
    await press("GameMenu/Menu/Desktop")
    var exit_deadline := Time.get_ticks_msec() + 30000
    while Time.get_ticks_msec() < exit_deadline:
        await process_frame
    require(false, "The desktop button should exit after saving")
