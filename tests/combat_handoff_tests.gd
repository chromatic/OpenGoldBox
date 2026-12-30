extends SceneTree

# Original-data integration: OPENGOLD_GAME_DIR must point at an installed game.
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

func add_class(creation: Control, class_name_text: String) -> void:
    creation.get_node("PartyPanel/Pool").pressed.emit()
    var choices: ItemList = creation.get_node("PoolModal/List")
    var selected := -1
    for index in range(choices.item_count):
        if choices.get_item_text(index).begins_with(class_name_text + " / "):
            selected = index
            break
    require(selected >= 0, "Character pool must include " + class_name_text)
    choices.select(selected)
    choices.item_selected.emit(selected)
    creation.get_node("PoolModal/Add").pressed.emit()
    creation.get_node("PoolModal/Close").pressed.emit()

func capture() -> void:
    if not OS.get_cmdline_user_args().has("--capture"):
        return
    var screenshots := root.get_node("Screenshots")
    screenshots.request_capture()
    var result: Array = await screenshots.capture_completed
    require(result[1].is_empty(), "Combat handoff capture failed")

func check_log_frame(combat: Control) -> void:
    combat.set_process(false)
    var header: Label = combat.get_node("%LogHeader")
    var log: RichTextLabel = combat.get_node("%Log")
    var frame := log.get_parent() as PanelContainer
    if frame == null:
        require(false, "Only the scrollable combat history belongs in the framed panel")
        return
    require(frame.get_theme_stylebox("panel") == frame.get_theme_stylebox("panel", "TargetPanel"),
        "The combat history reuses the approved Targets panel border and padding")
    var turn: Label = combat.get_node("StatusStack/Turn")
    var prompt: Label = combat.get_node("Prompt")
    require(header.text.begins_with(prompt.text) and header.text.ends_with(turn.text.replace("\n", " | ")),
        "The action prompt and turn status appear above the history")
    var display := root.get_node("DisplayLayout")
    for setting in [[Vector2i(1920, 1080), 100], [Vector2i(1120, 800), 200]]:
        root.size = setting[0]
        require(display.set_text_size(setting[1]), "Set the combat history test text size")
        if setting[1] == 200:
            header.text = prompt.text + " " + "Choose a target before confirming the action. ".repeat(4).strip_edges() \
                + "\n" + turn.text.replace("\n", " | ")
        await settle()
        require(setting[1] != 200 or header.get_line_count() > 2,
            "The compact check exercises a wrapped action prompt")
        if setting[1] == 100:
            var font := log.get_theme_font("normal_font")
            var history_height := ceilf(font.get_height(log.get_theme_font_size("normal_font_size")) * 4)
            require(is_equal_approx(frame.get_combined_minimum_size().y, history_height),
                "The frame fits inside the history's standard four-line height budget")
        var frame_rect := frame.get_global_rect()
        require(header.get_global_rect().end.y <= frame_rect.position.y
            and header.get_visible_line_count() >= header.get_line_count()
            and combat.get_global_rect().encloses(frame_rect),
            "The full prompt and turn status fit above the history at %s and %s%% text" % setting)
        log.append_text("\n" + "A combatant strikes and the target takes damage.\n".repeat(40))
        await settle()
        var bar := log.get_v_scroll_bar()
        require(bar.visible and frame_rect.encloses(log.get_global_rect())
            and frame_rect.encloses(bar.get_global_rect()),
            "The history and its scrollbar both fit inside the frame at %s and %s%% text" % setting)
        require(log.focus_mode == Control.FOCUS_ALL and log.scroll_active,
            "The framed history remains scrollable and keyboard focusable")
        log.scroll_to_line(log.get_line_count() - 1)
        await settle()
        var bottom := bar.max_value - bar.page
        log.append_text("The next attack misses.\n")
        await settle()
        require(bar.max_value - bar.page > bottom and bar.value >= bar.max_value - bar.page - 2,
            "The history follows a new entry while reading at the bottom")
        var wheel := InputEventMouseButton.new()
        wheel.button_index = MOUSE_BUTTON_WHEEL_UP
        wheel.position = log.get_global_transform_with_canvas() * (log.size * 0.5)
        wheel.pressed = true
        root.push_input(wheel, true)
        await settle()
        require(bar.value < bar.max_value - bar.page - 2, "Mouse wheel scrolls the framed history")
        log.grab_focus()
        for pressed in [true, false]:
            var key := InputEventKey.new()
            key.keycode = KEY_HOME
            key.pressed = pressed
            root.push_input(key, true)
        await settle()
        require(is_zero_approx(bar.value), "Home scrolls the focused history to the beginning")
        var line_before := floorf((bar.max_value - bar.page) / 2.0)
        bar.value = line_before
        log.append_text("The next attack hits.\n")
        await settle()
        require(is_equal_approx(bar.value, line_before),
            "A new entry preserves the reading position when scrolled back")
        await capture()


func run_checks() -> void:
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    var creation := current_scene as Control
    require(creation.has_node("PartyPanel"), "Original character assets must load")
    creation.get_node("Party").pressed.emit()
    require(not creation.has_node("PartyPanel/ActionRow1/Recruit") and not creation.has_node("PartyPanel/ActionRow2/Combat"), "The roster offers no preview guard or practice fight")
    # An empty party can go nowhere.
    creation.get_node("PartyPanel/ActionRow2/Explore").pressed.emit()
    await settle()
    require(not creation.has_node("CampaignTown"), "Failed initialization must not open exploration")
    require(not creation.has_node("CampaignCombat"), "Failed initialization must not install a blank battlefield")
    require(creation.get_node("PartyPanel").is_visible_in_tree(), "Failed initialization must preserve the party screen")
    require(creation.get_node("PartyPanel/Status").text.contains("Add a party member first"), "The party screen must explain the failure")
    await capture()

    # The failed attempt must leave the party editable so users can retry.
    add_class(creation, "Fighter")
    creation.call("start_check_fight")
    await settle()
    var combat := creation.get_node_or_null("CampaignCombat")
    require(combat != null and combat.is_visible_in_tree(), "Supported party must start combat after a rejection")
    require(not creation.get_node("PartyPanel").visible, "Successful handoff opens the combat screen")
    require(not combat.get_node("StatusStack/Roster").text.is_empty(), "Successful handoff must contain actual combatants")
    var scroll: ScrollContainer = combat.get_node("BattlefieldScroll")
    var canvas: Control = scroll.get_node("Canvas")
    # The board is scaled to fill the view along its larger ratio, then zoomed.
    require(canvas.size.is_equal_approx(canvas.custom_minimum_size) and canvas.size.x >= scroll.size.x - 1 and canvas.size.y >= scroll.size.y - 1, "Mounted campaign battlefield must have its full canvas")
    await check_log_frame(combat)
    print("Combat handoff checks passed: refused empty party, visible diagnostic, party edits and successful retry")
    quit(0)
