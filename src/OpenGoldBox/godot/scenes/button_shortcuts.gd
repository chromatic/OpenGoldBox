extends Node

# Screens declare button_key for Godot shortcuts and key_hint for commands
# handled by the screen itself. Unassigned buttons use normal GUI navigation.
const ICON_KEYS := "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
const PARTY_CARD := preload("res://scenes/party_member_row.gd")
const MEMBER_PORTRAIT := preload("res://scenes/member_portrait.gd")

class Binding:
    var button: BaseButton
    var generated: Shortcut
    var key := ""
    var explanation := ""
    var shown_tooltip := ""

var _bindings: Dictionary = {}
var _windows: Array[Window] = []


func _ready() -> void:
    process_mode = Node.PROCESS_MODE_ALWAYS
    get_tree().node_added.connect(_track)


func _track(node: Node) -> void:
    if node is Window and node != get_tree().root and node not in _windows:
        _windows.append(node)
        node.visibility_changed.connect(_raise_window.bind(node))
    if node is BaseButton and not _bindings.has(node.get_instance_id()):
        if node.get_script() == PARTY_CARD or node.get_script() == MEMBER_PORTRAIT:
            return
        var binding := Binding.new()
        binding.button = node
        binding.explanation = node.tooltip_text
        binding.shown_tooltip = node.tooltip_text
        node.shortcut_in_tooltip = false
        _bindings[node.get_instance_id()] = binding


func _raise_window(window: Window) -> void:
    if window.visible:
        _windows.erase(window)
        _windows.append(window)


func _active_context() -> Node:
    var root := get_tree().root
    for index in range(_windows.size() - 1, -1, -1):
        var window := _windows[index]
        if is_instance_valid(window) and not window is PopupPanel and window.is_inside_tree() and window.visible:
            return window
    for panel: Node in get_tree().get_nodes_in_group("button_shortcut_context"):
        if panel is Control and panel.is_visible_in_tree():
            return panel
    return root


# Skill and specialization rows apply + and - to the focused stepper.
func _stepper_key(button: Button) -> String:
    if not button.has_meta(&"stepper_shortcut") or button.text not in ["+", "-"]:
        return ""
    if not button.shortcut:
        var events: Array[InputEvent] = []
        var codes := [KEY_PLUS, KEY_KP_ADD, KEY_EQUAL] if button.text == "+" else [KEY_MINUS, KEY_KP_SUBTRACT]
        for code in codes:
            var event := InputEventKey.new()
            event.keycode = code
            event.shift_pressed = code == KEY_EQUAL
            events.append(event)
        var shortcut := Shortcut.new()
        shortcut.events = events
        button.shortcut_context = button
        button.shortcut = shortcut
    return button.text


func _button_key(button: BaseButton) -> String:
    if button.has_meta(&"character_icon_shortcut"):
        return ICON_KEYS[String(button.name).trim_prefix("Icon").to_int()]
    return button.get_meta(&"button_key", "")


func _hint(binding: Binding, generated: String) -> String:
    var button := binding.button
    if button is Button:
        var stepper := _stepper_key(button)
        if not stepper.is_empty():
            return stepper
    var native: String = button.get_meta(&"key_hint", "")
    if not native.is_empty():
        return native
    if not generated.is_empty() and binding.generated:
        return generated
    if button.shortcut:
        return button.shortcut.get_as_text()
    # Options and choices with explanations can still be opened or toggled
    # with the usual focused Space key.
    if (button is OptionButton or button is CheckBox or button is CheckButton) and \
            button.focus_mode != Control.FOCUS_NONE and not binding.explanation.is_empty():
        return "Space"
    return ""


func _process(_delta: float) -> void:
    _windows = _windows.filter(is_instance_valid)
    var scope := _active_context()
    var window := scope as Window if scope is Window else (scope as Control).get_window()
    var focused := window.gui_get_focus_owner()
    var editing := focused is LineEdit or focused is TextEdit
    for id in _bindings.keys():
        var binding: Binding = _bindings[id]
        var button := binding.button
        if not is_instance_valid(button):
            _bindings.erase(id)
            continue
        var in_scope := (button.is_inside_tree() and button.get_window() == window
            and scope.is_ancestor_of(button) and button.is_visible_in_tree())
        var key := _button_key(button) if in_scope else ""
        var active_key := key if not editing else ""
        _apply(binding, active_key)
        if button.tooltip_text != binding.shown_tooltip:
            binding.explanation = button.tooltip_text
        if button.is_visible_in_tree():
            var suspended := editing and not key.is_empty()
            var focus_path: NodePath = button.get_meta(&"key_hint_focus", NodePath())
            var needs_focus := not focus_path.is_empty() and button.get_node(focus_path) != focused
            if in_scope and (needs_focus or (suspended and button.disabled)):
                _show_tooltip(binding, button.tr(binding.explanation))
            else:
                _tooltip(binding, _hint(binding, active_key) if in_scope and not suspended else "")
        else:
            _show_tooltip(binding, binding.explanation)


func _apply(binding: Binding, key: String) -> void:
    if binding.key == key:
        return
    var button := binding.button
    if binding.generated and button.shortcut == binding.generated:
        button.shortcut = null
    binding.generated = null
    binding.key = key
    if key.is_empty() or button.shortcut:
        return
    var event := InputEventKey.new()
    event.keycode = KEY_ESCAPE if key == "Esc" else OS.find_keycode_from_string(key)
    if event.keycode == KEY_NONE:
        return
    var shortcut := Shortcut.new()
    shortcut.events = [event]
    button.shortcut = shortcut
    binding.generated = shortcut


func _tooltip(binding: Binding, key: String) -> void:
    var button := binding.button
    var text := ""
    if not key.is_empty():
        text = tr("Key: {binding}").format({"binding": key})
        if not binding.explanation.is_empty():
            text += "\n" + button.tr(binding.explanation)
    _show_tooltip(binding, text)


func _show_tooltip(binding: Binding, text: String) -> void:
    if binding.button.tooltip_text != text:
        binding.button.tooltip_text = text
    binding.shown_tooltip = text
