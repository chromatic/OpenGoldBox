extends "save_fixture.gd"
var captures := ""
var fixtures := ""
var save_path := ""
func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--entangle-capture="): captures = arg.trim_prefix("--entangle-capture=")
        if arg.begins_with("--entangle-fixtures="): fixtures = arg.trim_prefix("--entangle-fixtures=")
    call_deferred("run_checks")
func settle() -> void:
    for frame in range(4): await process_frame
func load_fixture(which: String) -> void:
    var bytes := FileAccess.get_file_as_bytes(fixtures.path_join(which + ".save"))
    require(not bytes.is_empty(), "Native character fixture exists")
    var file := FileAccess.open(save_path, FileAccess.WRITE)
    file.store_buffer(bytes); file.close()
    current_scene.get_node("Load").pressed.emit()
    await settle()
func key(code: Key) -> void:
    for down in [true, false]:
        var event := InputEventKey.new()
        event.keycode = code; event.pressed = down
        root.push_input(event)
    await settle()
func click_cell(cell: Vector2, button := MOUSE_BUTTON_LEFT) -> void:
    var canvas: Control = current_scene.get_node("BattlefieldScroll/Canvas")
    var tile := canvas.get_combined_minimum_size().x / 12.0
    var position := canvas.get_global_transform_with_canvas() * ((cell + Vector2(0.5, 0.5)) * tile)
    for down in [true, false]:
        var event := InputEventMouseButton.new()
        event.button_index = button; event.pressed = down; event.position = position
        root.push_input(event, true)
    await settle()
func hover_cell(cell: Vector2) -> void:
    var canvas: Control = current_scene.get_node("BattlefieldScroll/Canvas")
    var event := InputEventMouseMotion.new()
    event.position = canvas.get_global_transform_with_canvas() * ((cell + Vector2(0.5, 0.5)) * current_scene.cell_pixels())
    root.push_input(event, true)
    await settle()
func area_cells() -> Array:
    return current_scene.battlefield_visuals().overlays.filter(func(item): return item.kind == "area").map(func(item): return item.cell)
func cycle_to(combat: Node, label: String) -> bool:
    for attempt in range(30):
        await key(KEY_A)
        if combat.get_node("Prompt").text.contains(label): return true
    return false
func run_checks() -> void:
    save_path = ProjectSettings.globalize_path("user://checks/combat.save")
    for suffix in ["", ".bak"]:
        originals[save_path + suffix] = FileAccess.get_file_as_bytes(save_path + suffix) if FileAccess.file_exists(save_path + suffix) else null
    DirAccess.make_dir_recursive_absolute(save_path.get_base_dir())
    for locale in ["en", "es"]:
        TranslationServer.set_locale(locale)
        change_scene_to_file("res://scenes/combat_demo.tscn")
        await settle()
        var combat := current_scene
        combat.set_process(false)
        root.size = Vector2i(1120, 800)
        await settle()
        await load_fixture("entangle")
        var label := "Entangle" if locale == "en" else "Enmarañar"
        var aim := "Aim the spell." if locale == "en" else "Elige dónde apuntar el conjuro."
        require(await cycle_to(combat, label), "The A cycle offers Entangle: " + locale)
        await key(KEY_SPACE)
        require(combat.get_node("Prompt").text.contains(aim), "Space starts aiming: " + locale)
        await key(KEY_RIGHT)
        await key(KEY_ESCAPE)
        require(not combat.get_node("Prompt").text.contains(aim), "Escape cancels the aim: " + locale)
        require(await cycle_to(combat, label), "Entangle is still offered after cancelling: " + locale)
        await hover_cell(Vector2(6, 1))
        var preview := area_cells()
        require(preview.has(Vector2i(6, 1)), "Hover previews Entangle: " + locale)
        await hover_cell(Vector2(2, 3))
        require(not area_cells().is_empty() and area_cells() != preview, "Moving changes the preview")
        await click_cell(Vector2(2, 3), MOUSE_BUTTON_RIGHT)
        require(area_cells().is_empty(), "Right-click clears the preview")
        require(await cycle_to(combat, label), "Right-click leaves the spell available")
        await key(KEY_SPACE)
        await click_cell(Vector2(6, 1), MOUSE_BUTTON_RIGHT)
        require(not combat.get_node("Prompt").text.contains(aim), "Right-click cancels a keyboard aim")
        require(await cycle_to(combat, label), "The slot is still available")
        await hover_cell(Vector2(6, 1))
        await click_cell(Vector2(6, 1))
        var cast := "Ranger casts Entangle." if locale == "en" else "Ranger lanza Enmarañar."
        require(combat.get_node("%Log").get_parsed_text().contains(cast), "A left click casts: " + locale)
    TranslationServer.set_locale("en")
    restore_files()
    print("Entangle view checks passed")
    quit(0)
