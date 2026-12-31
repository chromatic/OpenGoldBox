extends "save_fixture.gd"

const SAVE_COMPLETION := preload("save_completion.gd")
var fixture := ""
var captures := ""
var output := ""
var locales := ["en", "es"]
const SLOT = "Rogue advancement test"
func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg == "--rogue-demo": locales = ["en"]
        if arg.begins_with("--rogue-fixture="): fixture = arg.trim_prefix("--rogue-fixture=")
        if arg.begins_with("--rogue-captures="): captures = arg.trim_prefix("--rogue-captures=")
        if arg.begins_with("--rogue-output="): output = arg.trim_prefix("--rogue-output=")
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
        for attained in [2,3,4]:
            await press("PartyPanel/Roster/Member1/Advance")
            var level: Window = current_scene.get_node("LevelUp")
            require(level.visible and str(attained) in level.get_node("Title").text, "Ordinary level-up opens for next Rogue level")
            if attained >= 3:
                require("Thief" in level.get_node("Note").text if locale == "en" else "Ladrón" in level.get_node("Note").text, "Unimplemented subclass scope stays explicit")
            if attained == 4:
                require(not level.get_node("Feat").disabled and level.get_node("Ability1").selected == 2, "Existing level-four controls default to Dexterity ASI")
            require(level.get_node("Note").get_rect().end.y <= level.get_node("Error").position.y, "Class note fits above validation errors: level=" + str(attained) + " locale=" + locale + " note=" + str(level.get_node("Note").get_rect()) + " error=" + str(level.get_node("Error").position) + " lines=" + str(level.get_node("Note").get_line_count()))
            await capture("rogue-level-" + str(attained) + "-" + locale, level)
            var before: String = current_scene.get_node("PartyPanel/Sheet").text
            await press("LevelUp/Cancel")
            require(not level.visible and current_scene.get_node("PartyPanel/Sheet").text == before, "Cancel preserves character")
            await press("PartyPanel/Roster/Member1/Advance")
            level.get_node("Confirm").grab_focus(); await key(level, KEY_ENTER)
            require(not level.visible, "Keyboard confirms complete advancement")
        await press("PartyPanel/Save"); current_scene.get_node("SaveSlots/Name").text = SLOT
        var previous_save := FileAccess.get_file_as_bytes(slot)
        await press("SaveSlots/Action"); await press("SaveSlots/Action")
        require(await SAVE_COMPLETION.wait_for_write(self, slot, previous_save), "The campaign save completes")
        require(not current_scene.get_node("SaveSlots").visible, "Advanced Rogue saves through ordinary party flow")
        if not output.is_empty():
            f = FileAccess.open(output + "-" + locale + ".ogs", FileAccess.WRITE); f.store_buffer(FileAccess.get_file_as_bytes(slot)); f.close()
        await load_fixture_slot(SLOT)
        require(not current_scene.get_node("PartyPanel/Roster/Member1/Advance").visible, "Reload retains level four and offers no level five without its experience")
    restore_files(); print("Rogue advancement UI checks passed"); quit(0)
