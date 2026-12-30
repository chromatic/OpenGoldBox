extends "quick_save_tests.gd"

const OPTIONS := "GameMenu/Options/Gameplay/Scroll/Page/Choices/ExitOnlySave"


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


func run_checks() -> void:
    root.gui_embed_subwindows = true
    Engine.time_scale = 8
    change_scene_to_file("res://scenes/startup.tscn")
    await settle()
    if OS.get_cmdline_user_args().has("--verify-exit-save"):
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
        require(current_scene.get_node(OPTIONS).button_pressed, "The checkbox remains checked")
        print("Exit save restored")
        quit(0)
        return

    await reach_exploring()
    await reach_saving()
    await check_pending_quick_save_at_exit()
    await open_menu()
    await press("GameMenu/Menu/Options")
    var checkbox: CheckBox = current_scene.get_node(OPTIONS)
    require(not checkbox.button_pressed, "Exit-Only Save defaults off")
    await press("GameMenu/Options/Close")
    await press("GameMenu/Menu/Save")
    var dialog: Window = current_scene.get_node("SaveSlots")
    dialog.get_node("Name").text = "Manual baseline"
    dialog.get_node("Name").text_changed.emit("Manual baseline")
    await press("SaveSlots/Action")
    await key(KEY_F5)
    require(await SAVE_COMPLETION.wait_for_write(self, named_save("Manual baseline")), "The named save completes")
    require(await SAVE_COMPLETION.wait_for_write(self, quick_save_file()), "The quick save completes")
    var prior_quick := FileAccess.get_file_as_bytes(quick_save_file())

    await turn_right()
    var location_file := FileAccess.open("user://expected-exit-location", FileAccess.WRITE)
    location_file.store_string(location())
    location_file.close()

    var menu := await open_menu()
    await press("GameMenu/Menu/Options")
    checkbox.button_pressed = true
    await press("GameMenu/Options/Close")
    require(menu.get_node("Menu/Save").disabled and menu.get_node("Menu/QuickSave").disabled,
        "Enabling Exit-Only Save immediately disables both save controls")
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
