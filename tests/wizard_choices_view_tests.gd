extends "save_fixture.gd"

const SAVE_COMPLETION := preload("save_completion.gd")
var fixture := ""
var captures := ""
var output := ""
var locales := ["en", "es"]
const SLOT = "Wizard choices test"
func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg == "--wizard-demo": locales = ["en"]
        if arg.begins_with("--wizard-fixture="): fixture = arg.trim_prefix("--wizard-fixture=")
        if arg.begins_with("--wizard-captures="): captures = arg.trim_prefix("--wizard-captures=")
        if arg.begins_with("--wizard-output="): output = arg.trim_prefix("--wizard-output=")
    call_deferred("run_checks")
func settle() -> void:
    for frame in range(5): await process_frame
func press(path: String) -> void:
    var b: Button = current_scene.get_node(path)
    require(not b.disabled, "Disabled control: " + path)
    b.pressed.emit(); await settle()
func key(window: Window, code: Key) -> void:
    for down in [true, false]:
        var event := InputEventKey.new(); event.keycode = code; event.pressed = down
        if code == KEY_ESCAPE: window.window_input.emit(event)
        else: window.push_input(event, true)
    await settle()
func capture(name: String, window: Window) -> void:
    for size in [Vector2i(1120,800), Vector2i(1920,1080)]:
        root.size = size; await settle(); window.popup_centered(); await settle()
        if not captures.is_empty():
            DirAccess.make_dir_recursive_absolute(captures); await RenderingServer.frame_post_draw
            require(root.get_texture().get_image().save_png(captures.path_join(name + "-" + str(size.x) + ".png")) == OK, "Capture layout")
func run_checks() -> void:
    require(not fixture.is_empty(), "Fixture required")
    var slot := ProjectSettings.globalize_path("user://saves/" + SLOT.to_utf8_buffer().hex_encode() + ".ogs")
    DirAccess.make_dir_recursive_absolute(slot.get_base_dir())
    for suffix in ["", ".bak"]: originals[slot + suffix] = FileAccess.get_file_as_bytes(slot + suffix) if FileAccess.file_exists(slot + suffix) else null
    var source := FileAccess.get_file_as_bytes(fixture)
    root.gui_embed_subwindows = true
    for locale in locales:
        TranslationServer.set_locale(locale)
        var f = FileAccess.open(slot, FileAccess.WRITE); f.store_buffer(source); f.close()
        change_scene_to_file("res://scenes/character_creation.tscn"); await settle(); await press("Party"); await load_fixture_slot(SLOT)
        await press("PartyPanel/Roster/Member1/Advance")
        var level: Window = current_scene.get_node("LevelUp")
        var scholar: OptionButton = level.get_node("AdvancementTraining")
        scholar.select(1); scholar.item_selected.emit(1); await settle()
        await press("LevelUp/Confirm")
        require(level.get_node("SpellChoicesPage").visible and level.get_node("Back").visible, "Wizard second page presents spell choices")
        await press("LevelUp/Back")
        require(scholar.selected == 1, "Back retains Scholar selection")
        await press("LevelUp/Confirm"); await press("LevelUp/Confirm")
        require(not level.visible, "Atomic Wizard level two completes")
        await press("PartyPanel/Roster/Member1/Advance"); await press("LevelUp/Confirm")
        var rows = level.get_node("SpellChoicesPage/Rows")
        require(rows.get_node("prepared/magic_missile").disabled and rows.get_node("prepared/magic_missile").button_pressed, "Earlier preparation is locked at level-up")
        var blind: CheckBox = rows.get_node("spellbook_3/blindness")
        blind.set_pressed(false); await settle()
        require(level.get_node("Confirm").disabled and not rows.get_node("prepared/blindness").visible, "Removing proposed learning also removes its preparation")
        blind.set_pressed(true); await settle()
        var prep: CheckBox = rows.get_node("prepared/blindness")
        prep.grab_focus(); await key(level, KEY_SPACE)
        require(not level.get_node("Confirm").disabled, "Independent learning and preparation validate")
        await capture("wizard-advance-" + locale, level)
        await press("LevelUp/Back"); await press("LevelUp/Confirm")
        require(prep.button_pressed and blind.button_pressed, "Both spell selections survive Back")
        await press("LevelUp/Confirm")
        await press("PartyPanel/Save"); current_scene.get_node("SaveSlots/Name").text = SLOT
        var previous_save := FileAccess.get_file_as_bytes(slot)
        await press("SaveSlots/Action"); await press("SaveSlots/Action")
        require(await SAVE_COMPLETION.wait_for_write(self, slot, previous_save), "The campaign save completes")
        require(not current_scene.get_node("SaveSlots").visible, "Wizard choices save")
        if not output.is_empty():
            f = FileAccess.open(output, FileAccess.WRITE); f.store_buffer(FileAccess.get_file_as_bytes(slot)); f.close()
        await load_fixture_slot(SLOT)
    restore_files(); print("Wizard choices view checks passed"); quit(0)
