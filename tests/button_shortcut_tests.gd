extends "save_fixture.gd"

const SHORTCUTS := preload("res://scenes/button_shortcuts.gd")


func _initialize() -> void:
    call_deferred("run_checks")


func settle() -> void:
    for frame in 4:
        await process_frame


func button(label: String, parent: Node, binding := "") -> Button:
    var control := Button.new()
    control.text = label
    if not binding.is_empty():
        control.set_meta(&"button_key", binding)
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


func check_hint(control: BaseButton, expected: String) -> void:
    var key := key_for(control)
    require(not key.alt_pressed and not key.ctrl_pressed and not key.shift_pressed and
        control.get_tooltip(Vector2.ZERO).get_slice("\n", 0) == "Key: " + expected and
        OS.get_keycode_string(key.keycode) == expected,
        "The tooltip reflects the active single-key shortcut for " + control.name)
    require(control.get_node_or_null("ShortcutHint") == null, "No shortcut badge is drawn on the face")

func run_checks() -> void:
    root.size = Vector2i(1920, 1080)
    root.gui_embed_subwindows = true
    if not root.has_node("ButtonShortcuts"):
        root.add_child(SHORTCUTS.new())
    var page := VBoxContainer.new()
    root.add_child(page)
    var sell := button("Sell", page, "S")
    var search := button("Search", page, "R")
    var unbound := button("Inspect", page)
    unbound.tooltip_text = "A prior description"
    var pressed: Array[String] = []
    sell.pressed.connect(func(): pressed.append("sell"))
    search.pressed.connect(func(): pressed.append("search"))
    await settle()
    check_hint(sell, "S")
    check_hint(search, "R")
    require(unbound.get_tooltip(Vector2.ZERO).is_empty() and unbound.shortcut == null,
        "An unbound action has no hover tooltip")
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
    sell.set_meta(&"button_key", "U")
    await settle()
    var undo := key_for(sell)
    check_hint(sell, "U")
    require(undo.keycode == KEY_U, "The shortcut label follows a changed action")

    var modal := Window.new()
    modal.exclusive = true
    modal.transient = true
    modal.visible = false
    root.add_child(modal)
    var choices := VBoxContainer.new()
    modal.add_child(choices)
    var use := button("Use", choices, "U")
    use.pressed.connect(func(): pressed.append("use"))
    var cancel := button("Cancel", choices, "Esc")
    cancel.pressed.connect(func(): modal.hide())
    var entry := LineEdit.new()
    choices.add_child(entry)
    modal.popup_centered(Vector2i(500, 230))
    use.grab_focus()
    await settle()
    require(sell.shortcut == null and search.shortcut == null, "Only the open window has active shortcuts")
    check_hint(use, "U")
    tap(search_key, root)
    require(pressed == ["sell", "search"], "The root shortcut cannot reach the screen behind a modal")
    tap(key_for(use), modal)
    require(pressed == ["sell", "search", "use"], "The modal can reuse the screen's mnemonic")
    entry.grab_focus()
    await settle()
    require(use.shortcut == null and use.tooltip_text.is_empty(), "Typing keeps its own keys and suppresses the shortcut hint")
    use.grab_focus()
    await settle()
    var escape := key_for(cancel)
    require(escape.keycode == KEY_ESCAPE and cancel.tooltip_text == "Key: Esc",
        "Cancel shows and accepts Esc")
    tap(escape, modal)
    await settle()
    require(not modal.visible, "Esc activates Cancel and dismisses the modal")
    tap(undo, root)
    require(pressed == ["sell", "search", "use", "sell"], "Closing the modal returns the screen's shortcut")
    require(root.get_node("DisplayLayout").set_text_size(200), "Enable large text")
    await settle()
    check_hint(sell, "U")
    check_hint(search, "R")
    print("Button shortcuts passed")
    quit()
