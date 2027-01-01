extends "save_fixture.gd"
# A foe's spell stops the play for Counterspell: the prompt says so, React names
# the spell and casts it. The fixture is from wizard_spell_tests.cpp.
var fixtures := ""
var save_path := ""

func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--wizard-fixtures="):
            fixtures = arg.trim_prefix("--wizard-fixtures=")
    call_deferred("run_checks")

func settle() -> void:
    for frame in range(4):
        await process_frame

func load_fixture() -> void:
    var bytes := FileAccess.get_file_as_bytes(fixtures.path_join("counterspell.save"))
    require(not bytes.is_empty(), "Native Counterspell fixture exists")
    var file := FileAccess.open(save_path, FileAccess.WRITE)
    file.store_buffer(bytes)
    file.close()
    current_scene.get_node("Load").pressed.emit()
    await settle()

func run_checks() -> void:
    save_path = ProjectSettings.globalize_path("user://checks/combat.save")
    for suffix in ["", ".bak"]:
        var path := save_path + String(suffix)
        originals[path] = FileAccess.get_file_as_bytes(path) if FileAccess.file_exists(path) else null
    DirAccess.make_dir_recursive_absolute(save_path.get_base_dir())
    change_scene_to_file("res://scenes/combat_demo.tscn")
    await settle()
    var combat := current_scene
    combat.set_process(false) # Keep the enemy AI from racing the checks.
    root.size = Vector2i(1920, 1080)
    for casts in [true, false]:
        await load_fixture()
        var react: Button = combat.get_node("%React")
        var decline: Button = combat.get_node("%Decline")
        var prompt: Label = combat.get_node("Prompt")
        require(prompt.text == "A spell is being cast. Cast Counterspell or decline.", "The prompt names the choice: " + prompt.text)
        require(react.visible and not react.disabled and react.text == "Cast Counterspell", "React casts Counterspell: " + react.text)
        require(decline.visible and not decline.disabled, "The Wizard may decline")
        require(prompt.get_line_count() * prompt.get_line_height() <= prompt.size.y, "The prompt fits its label")
        (react if casts else decline).pressed.emit()
        await settle()
        var log_text: String = combat.get_node("%Log").get_parsed_text()
        require(log_text.contains("Wizard casts Counterspell.") == casts, "Only React casts it")
    restore_files()
    print("Counterspell view checks passed")
    quit(0)
