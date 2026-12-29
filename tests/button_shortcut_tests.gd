extends "save_fixture.gd"

const SHORTCUTS := preload("res://scenes/button_shortcuts.gd")


func _initialize() -> void:
    call_deferred("run_checks")


func settle() -> void:
    for frame in 4:
        await process_frame


func button(label: String, parent: Node) -> Button:
    var control := Button.new()
    control.text = label
    parent.add_child(control)
    return control


func key_for(control: BaseButton) -> InputEventKey:
    require(control.shortcut != null, "A shortcut is registered for " + control.name)
    return control.shortcut.events[0].duplicate()


func tap(key: InputEventKey, window: Window) -> void:
    for down in [true, false]:
        var event := key.duplicate() as InputEventKey
        event.pressed = down
        window.push_input(event)


func check_label(control: BaseButton) -> void:
    var badge := control.get_node("ShortcutHint") as Label
    var key := key_for(control)
    require(badge.visible and badge.text.ends_with(OS.get_keycode_string(key.keycode)),
        "The visible label reflects the active shortcut for " + control.name)
    require(Rect2(Vector2.ZERO, control.size).encloses(badge.get_rect()),
        "The shortcut fits on the button: %s in %s" % [badge.get_rect(), control.size])


func run_checks() -> void:
    root.size = Vector2i(1120, 800)
    root.gui_embed_subwindows = true
    if not root.has_node("ButtonShortcuts"):
        root.add_child(SHORTCUTS.new())
    var page := VBoxContainer.new()
    root.add_child(page)
    var sell := button("Sell", page)
    var search := button("Search", page)
    var pressed: Array[String] = []
    sell.pressed.connect(func(): pressed.append("sell"))
    search.pressed.connect(func(): pressed.append("search"))
    await settle()
    check_label(sell)
    check_label(search)
    var sell_key := key_for(sell)
    var search_key := key_for(search)
    require(sell_key.keycode == KEY_S and search_key.keycode != sell_key.keycode, "Prefer the mnemonic and avoid conflicts")
    tap(sell_key, root)
    tap(search_key, root)
    sell.disabled = true
    tap(sell_key, root)
    require(pressed == ["sell", "search"], "Each key activates exactly one enabled button")
    sell.disabled = false
    sell.text = "Undo Last Sale"
    await settle()
    var undo := key_for(sell)
    check_label(sell)
    require(undo.keycode == KEY_U, "The shortcut label follows a changed action")

    var modal := Window.new()
    modal.exclusive = true
    modal.transient = true
    modal.visible = false
    root.add_child(modal)
    var choices := VBoxContainer.new()
    modal.add_child(choices)
    var use := button("Use", choices)
    use.pressed.connect(func(): pressed.append("use"))
    var entry := LineEdit.new()
    choices.add_child(entry)
    modal.popup_centered(Vector2i(500, 230))
    use.grab_focus()
    await settle()
    require(sell.shortcut == null and search.shortcut == null, "Only the open window has active shortcuts")
    check_label(use)
    tap(key_for(use), modal)
    require(pressed == ["sell", "search", "use"], "The modal can reuse the screen's mnemonic")
    entry.grab_focus()
    await settle()
    require(use.shortcut == null, "Typing keeps its own keys")
    modal.hide()
    await settle()
    tap(undo, root)
    require(pressed == ["sell", "search", "use", "sell"], "Closing the modal returns the screen's shortcut")
    require(root.get_node("DisplayLayout").set_text_size(200), "Enable large text")
    await settle()
    check_label(sell)
    check_label(search)
    print("Button shortcuts passed")
    quit()
