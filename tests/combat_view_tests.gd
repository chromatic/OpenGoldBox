extends SceneTree

# Exercise the game combat canvas through real Godot input and container layout.
func _initialize() -> void:
    call_deferred("run_checks")

func require(ok: bool, message: String) -> void:
    if not ok:
        push_error(message)
        quit(1)
        assert(ok, message)

func settle() -> void:
    for frame in range(4):
        await process_frame

func mouse_button(position: Vector2, button: MouseButton, pressed: bool, shift := false) -> void:
    var event := InputEventMouseButton.new()
    event.position = position
    event.button_index = button
    event.pressed = pressed
    event.shift_pressed = shift
    root.push_input(event, true)

# Window input uses physical coordinates. Godot maps them back to the fixed viewport.
func window_button(logical: Vector2, button: MouseButton, pressed: bool) -> void:
    var event := InputEventMouseButton.new()
    event.position = root.get_final_transform() * logical
    event.global_position = event.position
    event.button_index = button
    event.pressed = pressed
    root.push_input(event, false)

func movement_key(code: Key, shift := false) -> void:
    var event := InputEventKey.new()
    event.keycode = code
    event.pressed = true
    event.shift_pressed = shift
    root.push_input(event, true)

# The combat zoom settings.cfg holds, or -1 when it holds none.
func saved_zoom(config_path: String) -> int:
    var config := ConfigFile.new()
    if config.load(config_path) != OK:
        return -1
    return int(config.get_value("combat", "combat_zoom", -1))

func run_checks() -> void:
    var config_path := OS.get_environment("OPENGOLD_SETTINGS_FILE") if OS.has_environment("OPENGOLD_SETTINGS_FILE") else ProjectSettings.globalize_path("res://settings.cfg")
    var had_config := FileAccess.file_exists(config_path)
    var original_config := FileAccess.get_file_as_bytes(config_path) if had_config else PackedByteArray()
    if had_config:
        require(DirAccess.remove_absolute(config_path) == OK, "Isolate combat zoom test config")
    root.size = Vector2i(1920, 1080)
    change_scene_to_file("res://scenes/combat_demo.tscn")
    await settle()
    var combat := current_scene
    var scroll: ScrollContainer = combat.get_node("BattlefieldScroll")
    var canvas: Control = scroll.get_node("Canvas")
    require(ProjectSettings.get_setting("opengold/combat_zoom") == 300, "Combat zoom defaults to 300 in project config")
    require(combat.get_node("%ZoomLevel").text == "300%", "Combat opens at 300% without a saved preference")
    combat.get_node("%ZoomOut100").pressed.emit()
    combat.get_node("%ZoomOut100").pressed.emit()
    await settle()
    require(scroll.size.x > combat.size.x * 0.7, "Battlefield viewport fills the left side")
    require(is_equal_approx(scroll.position.y, 16.0), "Battlefield begins at the top of the screen")
    var dialogue: ScrollContainer = combat.get_node("LogStack")
    require(dialogue.size.y >= combat.size.y * 0.21,
        "The combat dialogue has space to read several rolls and actions")
    require(combat.get_node("%Log").global_position.y > scroll.position.y + scroll.size.y,
        "Combat log occupies the space below the battlefield")
    var reference := scroll.get_rect()
    var reference_tile: float = combat.cell_pixels()
    # The reference window, a taller one and a wider one: both larger windows
    # scale the canvas up, one with bars above and below, one with bars beside.
    # Their scales, 1.5 and 2, turn a logical drag into whole physical pixels.
    for dimensions in [Vector2i(1920, 1080), Vector2i(2880, 1800), Vector2i(5120, 2160)]:
        root.size = dimensions
        await settle()
        require(combat.get_viewport_rect().size == Vector2(1920, 1080) and
            scroll.get_rect().is_equal_approx(reference) and is_equal_approx(combat.cell_pixels(), reference_tile),
            "Window %s keeps the reference battlefield and zoom" % dimensions)
        var transform := root.get_final_transform()
        var scale := minf(float(dimensions.x) / 1920, float(dimensions.y) / 1080)
        require(transform.get_scale().distance_to(Vector2(scale, scale)) < 0.01,
            "Window %s scales the canvas proportionally" % dimensions)
        var display_bounds := transform * Rect2(0, 0, 1920, 1080)
        require(display_bounds.get_center().distance_to(Vector2(dimensions) / 2.0) <= 1.5,
            "Window %s centers the canvas in its letterbox" % dimensions)
        for name in ["ZoomIn100", "ZoomOut100"]:
            var control: Button = combat.get_node("%" + name)
            for down in [true, false]:
                window_button(control.get_global_rect().get_center(), MOUSE_BUTTON_LEFT, down)
            await settle()
            var expected := "200%" if name == "ZoomIn100" else "100%"
            require(combat.get_node("%ZoomLevel").text == expected,
                "A physical click at %s hits %s" % [dimensions, name])
            if name == "ZoomIn100":
                scroll.scroll_horizontal = 120
                scroll.scroll_vertical = 120
                await settle()
                var center := scroll.get_global_rect().get_center()
                var offset := Vector2(40, 30)
                window_button(center, MOUSE_BUTTON_MIDDLE, true)
                var drag := InputEventMouseMotion.new()
                drag.position = transform * (center + offset)
                drag.global_position = drag.position
                drag.relative = transform.basis_xform(offset)
                drag.button_mask = MOUSE_BUTTON_MASK_MIDDLE
                root.push_input(drag, false)
                window_button(center + offset, MOUSE_BUTTON_MIDDLE, false)
                require(scroll.scroll_horizontal == 80 and scroll.scroll_vertical == 90,
                    "A physical drag at %s pans both logical axes" % dimensions)
    root.size = Vector2i(1920, 1080)
    await settle()
    var map_rect := scroll.get_rect()
    var tile_before: float = combat.cell_pixels()
    var log_text: RichTextLabel = combat.get_node("%Log")
    var initial_text := log_text.get_theme_font_size("normal_font_size")
    var display := root.get_node("DisplayLayout")
    require(display.set_text_size(200), "Save maximum text size")
    await settle()
    require(log_text.get_theme_font_size("normal_font_size") >= initial_text * 2 - 1 and
        scroll.position.is_equal_approx(map_rect.position) and is_equal_approx(scroll.size.x, map_rect.size.x) and
        scroll.size.y <= map_rect.size.y + 1 and is_equal_approx(tile_before, combat.cell_pixels()),
        "Larger text can use more vertical space while keeping the map origin, width, and tile size")
    require(display.set_text_size(100), "Restore standard text size")
    root.size = Vector2i(1920, 1080)
    await settle()
    require(not combat.has_node("Title") and not combat.has_node("Subtitle"),
        "Combat header and instruction text are removed from the shared scene")
    require(combat.get_node("%ZoomLevel").text == "100%", "Zoom readout shows the initial level")
    var base_tile := 1490.0 / 12.0
    require(canvas.custom_minimum_size.is_equal_approx(Vector2(12, 9) * base_tile),
        "Battlefield uses configured 100% zoom")
    require(scroll.clip_contents, "Magnified battlefield must be clipped")
    require(scroll.scroll_horizontal >= 0 and scroll.scroll_vertical >= 0, "Initial battlefield scroll stays in bounds")
    var action_before: String = combat.get_node("Prompt").text
    var action_key := InputEventKey.new()
    action_key.keycode = KEY_A
    action_key.pressed = true
    root.push_input(action_key)
    require(combat.get_node("Prompt").text != action_before,
        "Keyboard action cycling remains available after removing the action panel")
    combat.get_node("Move").pressed.emit()
    var origin: Vector2i = combat.selected_character_cell()
    movement_key(KEY_RIGHT, true)
    require(combat.selected_character_cell() == origin + Vector2i(1, 1), "Shift+Right rotates to southeast")
    movement_key(KEY_DOWN, true)
    require(combat.selected_character_cell() == origin + Vector2i(0, 2), "Shift+Down rotates to southwest")
    movement_key(KEY_LEFT, true)
    require(combat.selected_character_cell() == origin + Vector2i(-1, 1), "Shift+Left rotates to northwest")
    movement_key(KEY_UP, true)
    require(combat.selected_character_cell() == origin, "Shift+Up rotates to northeast")
    combat.get_node("Training").pressed.emit()
    origin = combat.selected_character_cell()
    movement_key(KEY_KP_1)
    require(combat.selected_character_cell() == origin + Vector2i(-1, 1), "Numpad 1 moves southwest")
    movement_key(KEY_KP_3)
    require(combat.selected_character_cell() == origin + Vector2i(0, 2), "Numpad 3 moves southeast")
    movement_key(KEY_KP_7)
    require(combat.selected_character_cell() == origin + Vector2i(-1, 1), "Numpad 7 moves northwest")
    movement_key(KEY_KP_9)
    require(combat.selected_character_cell() == origin, "Numpad 9 moves northeast")
    combat.get_node("Training").pressed.emit()
    origin = combat.selected_character_cell()
    movement_key(KEY_DELETE)
    require(combat.selected_character_cell() == origin + Vector2i(-1, 1), "Delete moves southwest")
    movement_key(KEY_PAGEDOWN)
    require(combat.selected_character_cell() == origin + Vector2i(0, 2), "Page Down moves southeast")
    movement_key(KEY_INSERT)
    require(combat.selected_character_cell() == origin + Vector2i(-1, 1), "Insert moves northwest")
    movement_key(KEY_PAGEUP)
    require(combat.selected_character_cell() == origin, "Page Up moves northeast")
    combat.get_node("%ZoomIn100").pressed.emit()
    await settle()
    scroll.scroll_horizontal = 120
    scroll.scroll_vertical = 120
    await settle()
    var point := scroll.global_position + scroll.size / 2
    mouse_button(point, MOUSE_BUTTON_MIDDLE, true)
    var motion := InputEventMouseMotion.new()
    motion.position = point + Vector2(40, 30)
    motion.relative = Vector2(40, 30)
    motion.button_mask = MOUSE_BUTTON_MASK_MIDDLE
    root.push_input(motion)
    mouse_button(motion.position, MOUSE_BUTTON_MIDDLE, false)
    require(scroll.scroll_horizontal == 80 and scroll.scroll_vertical == 90, "Middle drag must pan both axes")
    await settle()
    require(scroll.scroll_horizontal == 80 and scroll.scroll_vertical == 90, "Manual pan must persist during the same turn")
    mouse_button(point, MOUSE_BUTTON_WHEEL_UP, true)
    require(combat.get_node("%ZoomLevel").text == "210%", "Wheel up zooms in")
    mouse_button(point, MOUSE_BUTTON_WHEEL_DOWN, true)
    require(combat.get_node("%ZoomLevel").text == "200%" and saved_zoom(config_path) == 200,
        "Wheel down zooms out and saves the result")
    await settle()
    scroll.scroll_horizontal = 80
    mouse_button(point, MOUSE_BUTTON_WHEEL_DOWN, true, true)
    mouse_button(point, MOUSE_BUTTON_WHEEL_DOWN, false, true)
    require(scroll.scroll_horizontal > 80, "Shift-wheel must scroll horizontally")
    var hbar := scroll.get_h_scroll_bar()
    var vbar := scroll.get_v_scroll_bar()
    require(hbar.is_visible_in_tree() and vbar.is_visible_in_tree(),
        "The zoomed battlefield can scroll on both axes")
    require(hbar.size.y == 15.0 and vbar.size.x == hbar.size.y,
        "Both battlefield scrollbars are 15 pixels thick: horizontal %s, vertical %s" % [hbar.size.y, vbar.size.x])
    root.size = Vector2i(2880, 1620)
    await settle()
    require(hbar.is_visible_in_tree() and vbar.is_visible_in_tree() and hbar.size.y == 15.0 and vbar.size.x == hbar.size.y,
        "The battlefield scrollbars stay matched after resizing")
    root.size = Vector2i(1920, 1080)
    await settle()
    for style in ["scroll", "grabber", "grabber_highlight", "grabber_pressed"]:
        require(hbar.get_theme_stylebox(style) == vbar.get_theme_stylebox(style),
            "The battlefield scrollbars share their %s colors and borders" % style)
    for bar: ScrollBar in [hbar, vbar]:
        bar.value = 0
        await settle()
        var thumb := bar.global_position + (Vector2(12, bar.size.y * 0.5) if bar == hbar
            else Vector2(bar.size.x * 0.5, 12))
        mouse_button(thumb, MOUSE_BUTTON_LEFT, true)
        var drag := InputEventMouseMotion.new()
        drag.relative = (Vector2.RIGHT if bar == hbar else Vector2.DOWN) * 35
        drag.position = thumb + drag.relative
        drag.button_mask = MOUSE_BUTTON_MASK_LEFT
        root.push_input(drag, true)
        mouse_button(drag.position, MOUSE_BUTTON_LEFT, false)
        require(bar.value > 0, "Dragging the thumb pans its battlefield axis")
    require(hbar.focus_mode == Control.FOCUS_ALL, "Horizontal scrollbar must support keyboard focus")
    hbar.grab_focus()
    var cell_before: Vector2i = combat.selected_character_cell()
    movement_key(KEY_RIGHT)
    require(combat.selected_character_cell() == cell_before + Vector2i(1, 0),
        "Arrow key moves selected character even when a scrollbar has focus")
    scroll.scroll_horizontal = 100000
    scroll.scroll_vertical = 100000
    await settle()
    require(scroll.scroll_horizontal <= canvas.size.x and scroll.scroll_vertical <= canvas.size.y, "Scrolling must clamp to battlefield bounds")
    var before := Vector2(scroll.scroll_horizontal, scroll.scroll_vertical)
    mouse_button(combat.get_node("StatusStack/Turn").global_position, MOUSE_BUTTON_WHEEL_UP, true)
    mouse_button(combat.get_node("StatusStack/Turn").global_position, MOUSE_BUTTON_WHEEL_UP, false)
    require(Vector2(scroll.scroll_horizontal, scroll.scroll_vertical) == before and
        combat.get_node("%ZoomLevel").text == "200%", "Wheel outside the battlefield keeps its zoom and pan")
    combat.get_node("%ZoomOut100").pressed.emit()
    await settle()
    root.size = Vector2i(2880, 1620)
    await settle()
    base_tile = 1490.0 / 12.0
    require(canvas.custom_minimum_size.is_equal_approx(Vector2(12, 9) * base_tile),
        "Resize preserves configured magnification")
    combat.get_node("%ZoomIn10").pressed.emit()
    await settle()
    require(canvas.custom_minimum_size.is_equal_approx(Vector2(12, 9) * base_tile * 1.1),
        "+10% button scales the shared battlefield")
    require(combat.get_node("%ZoomLevel").text == "110%", "Zoom readout follows the +10% control")
    require(saved_zoom(config_path) == 110, "A zoom button saves the zoom in settings.cfg")
    combat.get_node("%ZoomIn100").pressed.emit()
    await settle()
    require(canvas.custom_minimum_size.is_equal_approx(Vector2(12, 9) * base_tile * 2.1),
        "+100% button scales the shared battlefield")
    require(combat.get_node("%ZoomLevel").text == "210%", "Zoom readout follows the +100% control")
    combat.get_node("%ZoomOut100").pressed.emit()
    combat.get_node("%ZoomOut10").pressed.emit()
    await settle()
    require(canvas.custom_minimum_size.is_equal_approx(Vector2(12, 9) * base_tile),
        "Zoom buttons reverse to the 100% default")
    require(saved_zoom(config_path) == 100, "Every zoom change is saved")
    if OS.get_cmdline_user_args().has("--capture"):
        root.size = Vector2i(1920, 1080)
        await settle()
        await RenderingServer.frame_post_draw
        var path := ProjectSettings.globalize_path("res://../../../build/checks/combat-zoom.png")
        DirAccess.make_dir_recursive_absolute(path.get_base_dir())
        require(root.get_texture().get_image().save_png(path) == OK, "Capture failed")
    # Keep the real enemy controller from racing turn/resource assertions.
    combat.set_process(false)
    combat.get_node("Training").pressed.emit()
    await settle()
    origin = combat.selected_character_cell()
    var attacker: int = combat.selected_character_id()
    combat.get_node("Ranged").pressed.emit()
    var target := Vector2(9.5, 4.5) * (canvas.size.x / 12.0)
    scroll.scroll_horizontal = int(target.x - scroll.size.x / 2)
    scroll.scroll_vertical = int(target.y - scroll.size.y / 2)
    await settle()
    var target_point := canvas.get_global_transform_with_canvas() * target
    window_button(target_point, MOUSE_BUTTON_LEFT, true)
    window_button(target_point, MOUSE_BUTTON_LEFT, false)
    require(combat.attack_pose_active(attacker), "A physical click in the scaled window attacks the intended square")
    require(combat.get_node("Ranged").disabled, "Attack spends the action in the real scene")
    require(not combat.get_node("%End").disabled,
        "Player retains an explicit End Turn command after attacking")
    movement_key(KEY_RIGHT)
    require(combat.selected_character_cell() == origin + Vector2i(1, 0),
        "Keyboard movement works after attacking in the same turn")
    # The view stays where the player leaves it while the others act.
    combat.get_node("%ZoomIn100").pressed.emit()
    combat.set_process(true)
    await settle()
    combat.set_process(false)
    var actor_view := Vector2i(scroll.scroll_horizontal, scroll.scroll_vertical)
    scroll.scroll_horizontal = 0 if actor_view.x > 40 else 90
    scroll.scroll_vertical = 0 if actor_view.y > 40 else 70
    await settle()
    var left_at := Vector2i(scroll.scroll_horizontal, scroll.scroll_vertical)
    require(absi(left_at.x - actor_view.x) > 40 and absi(left_at.y - actor_view.y) > 40,
        "The player's view differs on both axes: %s from %s" % [left_at, actor_view])
    movement_key(KEY_ENTER)
    require(combat.get_node("%End").disabled, "Enter explicitly hands control to the enemy")
    # Resume the production AI: a ranged attack must now be followed by its
    # own End Turn command, returning control to the player without a stall.
    combat.set_process(true)
    for frame in range(600):
        await process_frame
        require(Vector2i(scroll.scroll_horizontal, scroll.scroll_vertical) == left_at,
            "Turns and movement leave the view at %s: %s" % [left_at,
                Vector2i(scroll.scroll_horizontal, scroll.scroll_vertical)])
        if not combat.get_node("%End").disabled:
            break
    require(not combat.get_node("%End").disabled,
        "Enemy AI finishes its retained turn and returns control to the player")
    var middle := scroll.global_position + scroll.size / 2
    var wheel := MOUSE_BUTTON_WHEEL_DOWN if left_at.x == 0 else MOUSE_BUTTON_WHEEL_UP
    mouse_button(middle, wheel, true, true)
    mouse_button(middle, wheel, false, true)
    require(scroll.scroll_horizontal != left_at.x, "The player can still scroll afterwards")
    var config := ConfigFile.new()
    config.set_value("combat", "show_available_moves", "on")
    require(config.save(config_path) == OK, "Prepare an older settings file without combat zoom")
    change_scene_to_file("res://scenes/combat_demo.tscn")
    await settle()
    var alternate_scroll: ScrollContainer = current_scene.get_node("BattlefieldScroll")
    var alternate_canvas: Control = alternate_scroll.get_node("Canvas")
    base_tile = 1490.0 / 12.0
    require(alternate_canvas.custom_minimum_size.is_equal_approx(Vector2(12, 9) * base_tile * 3),
        "Combat uses 300% for an older settings file without a zoom")
    movement_key(KEY_D)
    require(config.load(config_path) == OK and config.get_value("combat", "show_available_moves") == "off",
        "D hides the movement dots")
    movement_key(KEY_D)
    require(config.load(config_path) == OK and config.get_value("combat", "show_available_moves") == "on",
        "D restores the movement dots")
    # A zoom set with the buttons is the next fight's zoom.
    current_scene.get_node("%ZoomIn10").pressed.emit()
    await settle()
    require(saved_zoom(config_path) == 310, "The fight's +10% is saved")
    change_scene_to_file("res://scenes/combat_demo.tscn")
    await settle()
    require(current_scene.get_node("%ZoomLevel").text == "310%",
        "The next fight opens at the zoom the last one was left at")
    var log_view: RichTextLabel = current_scene.get_node("%Log")
    log_view.size.y = 60
    current_scene.get_node("Move").pressed.emit()
    await settle()
    var log_scroll := log_view.get_v_scroll_bar()
    require(log_scroll.max_value > log_scroll.page, "Combat log can scroll when text exceeds its window")
    log_view.scroll_to_line(log_view.get_line_count() - 1)
    current_scene.get_node("Move").pressed.emit()
    await settle()
    require(log_scroll.value >= log_scroll.max_value - log_scroll.page - 2,
        "Combat log follows new text while the player is at the bottom")
    log_scroll.value = 0
    current_scene.get_node("Move").pressed.emit()
    await settle()
    require(log_scroll.value == 0, "Combat log stays in place after the player scrolls up")
    if had_config:
        var file := FileAccess.open(config_path, FileAccess.WRITE)
        require(file != null, "Restore original config")
        file.store_buffer(original_config)
        file.close()
    else:
        require(DirAccess.remove_absolute(config_path) == OK, "Remove temporary config")
    print("Game combat view checks passed: zoom, input, attack then move, explicit End Turn, enemy completion")
    quit(0)
