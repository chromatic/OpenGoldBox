extends Node

# Navigation keys and advertised commands already handled by the host.
# Everything else uses a mnemonic in the visible window or overlay.
const NATIVE := {
    &"RolfTourView": {
        &"Camp": "C", &"Search": "S", &"Look": "L", &"Wait": "T", &"Cast": "M",
        &"Inventory": "I", &"Menu": "Esc", &"Close": "Esc",
    },
    &"CombatView": {
        &"OpenMenu": "Esc", &"End": "Enter", &"Nick": "Shift+N", &"AdrenalineRush": "Shift+J",
        &"ActionSurge": "Shift+S", &"CastCantrip": "Shift+C",
    },
    &"ShipCombatView": {
        &"Fire": "F", &"Target": "T", &"Load": "L", &"JuryRig": "J", &"Quit": "Q",
        &"View": "V", &"Close": "C", &"Withdraw": "W", &"Ram": "R", &"Board": "B",
        &"Command": "C", &"Aid": "A", &"Boost": "B", &"Sensors": "S",
    },
}
const ALPHABET := "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
const STYLES := [&"normal", &"hover", &"pressed", &"hover_pressed", &"disabled"]
const PORTRAIT_CARD := preload("res://scenes/party_member_row.gd")

class Binding:
    var button: BaseButton
    var badge: Label
    var generated: Shortcut
    var generated_key := 0
    var tooltip_shortcut := true
    var authored_styles := {}
    var padded_styles := {}
    var hint := ""
    var padding := 0.0
    var bottom := false

var _bindings: Array[Binding] = []
var _windows: Array[Window] = []
var _inline_hint := RegEx.new()


func _ready() -> void:
    process_mode = Node.PROCESS_MODE_ALWAYS
    _inline_hint.compile("(?:\\(|\\[)((?:(?:Shift|Ctrl|Alt)\\+)?(?:[A-Z0-9]|Enter|Esc|Space|F[0-9]+))(?:\\)|\\])$")
    get_tree().node_added.connect(_track)


func _track(node: Node) -> void:
    if node is Window and node != get_tree().root and node not in _windows:
        _windows.append(node)
        node.visibility_changed.connect(_raise_window.bind(node))
    if node is BaseButton and not node.has_meta(&"shortcut_registered"):
        var binding := Binding.new()
        binding.button = node
        _bindings.append(binding)
        node.set_meta(&"shortcut_registered", true)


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
    var scene := get_tree().current_scene
    if scene:
        for panel: Node in get_tree().get_nodes_in_group("button_shortcut_context"):
            if panel is Control and panel.is_visible_in_tree():
                return panel
    return root


func _native_hint(button: BaseButton, text: String) -> String:
    if button.has_meta(&"shortcut_in_text") or button.theme_type_variation == &"NavigationKeycap" \
            or _inline_hint.search(text.strip_edges()):
        return "inline"
    var parent := button.get_parent()
    while parent and not parent is Window:
        var kind := parent.get_class()
        if NATIVE.has(kind):
            if button.get_script() == PORTRAIT_CARD:
                var cards := button.get_parent().get_children().filter(
                    func(node: Node) -> bool: return node.get_script() == PORTRAIT_CARD and node.visible)
                if kind == &"RolfTourView":
                    cards.sort_custom(func(a: Button, b: Button) -> bool:
                        return a.get("_party_slot") < b.get("_party_slot"))
                return str(cards.find(button) + 1)
            var hint: String = NATIVE[kind].get(button.name, "")
            if kind == &"RolfTourView" and button.name == &"Close":
                var inventory := parent.get_node_or_null("InventoryPanel")
                if not inventory or not inventory.is_ancestor_of(button):
                    return ""
            if kind == &"ShipCombatView" and not parent.get_node("Margin/Columns/Main/Orders").is_ancestor_of(button):
                return ""
            return hint
        parent = parent.get_parent()
    return ""


# Dense stepper rows already show the plus and minus keys. These two keys
# apply while the stepper has focus, so other rows can reuse them.
func _stepper_key(button: Button) -> bool:
    if not button.has_meta(&"stepper_shortcut") or button.text not in ["+", "-"]:
        return false
    if not button.shortcut:
        var add := button.text == "+"
        var events: Array[InputEvent] = []
        for code in ([KEY_PLUS, KEY_KP_ADD, KEY_EQUAL] if add else [KEY_MINUS, KEY_KP_SUBTRACT]):
            var event := InputEventKey.new()
            event.keycode = code
            event.shift_pressed = code == KEY_EQUAL
            events.append(event)
        var shortcut := Shortcut.new()
        shortcut.events = events
        button.shortcut_context = button
        button.shortcut_in_tooltip = false
        button.shortcut = shortcut
    return true


func _label(button: BaseButton) -> String:
    if button is Button and not button.text.is_empty():
        return button.text
    if not button.accessibility_name.is_empty():
        return button.accessibility_name
    return String(button.name).capitalize()


# Prefer a letter in the action's label, then use the remaining keys. A
# second bank covers large grids. Alt+X remains reserved for STING.
func _assign(text: String, used: Dictionary) -> int:
    var choices := text.to_upper() + ALPHABET
    for shift in [false, true]:
        for letter in choices:
            if not ALPHABET.contains(letter) or letter == "X":
                continue
            var code := letter.unicode_at(0)
            var id := code | (KEY_MASK_SHIFT if shift else 0)
            if used.has(id):
                continue
            used[id] = true
            return id
    return 0



func _process(_delta: float) -> void:
    _windows = _windows.filter(is_instance_valid)
    _bindings = _bindings.filter(func(binding: Binding) -> bool: return is_instance_valid(binding.button))
    var scope := _active_context()
    var window := scope as Window if scope is Window else (scope as Control).get_window()
    var focused := window.gui_get_focus_owner()
    var editing := focused is LineEdit or focused is TextEdit
    var used := {}
    for binding in _bindings:
        var button := binding.button
        var in_scope := button.is_inside_tree() and button.get_window() == window and scope.is_ancestor_of(button)
        if not in_scope or not button.is_visible_in_tree() or (
                button.mouse_filter == Control.MOUSE_FILTER_IGNORE and button.focus_mode == Control.FOCUS_NONE):
            _apply(binding, "", 0)
            continue
        if button is Button and _stepper_key(button):
            continue
        if button is Button and button.has_meta(&"character_icon_shortcut"):
            var index := String(button.name).trim_prefix("Icon").to_int()
            var key: String = ALPHABET[index]
            button.text = key
            _apply(binding, "", 0 if editing else key.unicode_at(0))
            continue
        var text := _label(button)
        var hint := _native_hint(button, text)
        if not hint.is_empty():
            _apply(binding, "" if hint == "inline" else hint, 0)
        elif button.shortcut and button.shortcut != binding.generated:
            _apply(binding, button.shortcut.get_as_text(), 0)
        else:
            var preferred := String(button.get_meta(&"shortcut_mnemonic", ""))
            var id := _assign(preferred + button.tr(text), used)
            var key := OS.get_keycode_string((id & KEY_CODE_MASK) as Key) if id else ""
            var label := "" if key.is_empty() else ("Alt+Shift+" if id & KEY_MASK_SHIFT else "Alt+") + key
            _apply(binding, label, 0 if editing or id == 0 else id | KEY_MASK_ALT)


func _apply(binding: Binding, hint: String, id: int) -> void:
    var button := binding.button
    var previous := binding.generated
    if id and binding.generated_key != id:
        if not previous:
            binding.tooltip_shortcut = button.shortcut_in_tooltip
            button.shortcut_in_tooltip = false
        var event := InputEventKey.new()
        event.keycode = (id & KEY_CODE_MASK) as Key
        event.alt_pressed = bool(id & KEY_MASK_ALT)
        event.shift_pressed = bool(id & KEY_MASK_SHIFT)
        binding.generated = Shortcut.new()
        binding.generated.events = [event]
        button.shortcut = binding.generated
        binding.generated_key = id
    elif not id and previous:
        if button.shortcut == previous:
            button.shortcut = null
            button.shortcut_in_tooltip = binding.tooltip_shortcut
        binding.generated = null
        binding.generated_key = 0
    if hint == binding.hint:
        return
    binding.hint = hint
    if not binding.badge and not hint.is_empty():
        binding.badge = Label.new()
        binding.badge.name = "ShortcutHint"
        binding.badge.theme_type_variation = &"LabelGoldText16"
        binding.badge.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
        binding.badge.mouse_filter = Control.MOUSE_FILTER_IGNORE
        binding.badge.horizontal_alignment = HORIZONTAL_ALIGNMENT_RIGHT
        button.add_child(binding.badge, false, Node.INTERNAL_MODE_BACK)
        binding.badge.theme_changed.connect(_place_badge.bind(binding), CONNECT_DEFERRED)
    if binding.badge:
        binding.badge.text = hint
        binding.badge.visible = not hint.is_empty()
        _place_badge(binding)


func _place_badge(binding: Binding) -> void:
    var button := binding.button
    var badge := binding.badge
    if not is_instance_valid(button) or not button.is_inside_tree():
        return
    var bounds := badge.get_minimum_size()
    var card: bool = button.get_script() == PORTRAIT_CARD
    var below: bool = button.has_meta(&"shortcut_below") or (
        button is Button and (button.autowrap_mode != TextServer.AUTOWRAP_OFF or
        ((button is CheckBox or button is CheckButton) and not button.text.is_empty())))
    var inset := 26.0 if button is OptionButton and not below else 5.0
    badge.set_anchors_and_offsets_preset(Control.PRESET_BOTTOM_RIGHT if below else Control.PRESET_TOP_RIGHT)
    badge.offset_left = -inset - bounds.x
    badge.offset_right = -inset
    badge.offset_top = -bounds.y - 3 if below else 3.0
    badge.offset_bottom = -3.0 if below else bounds.y + 3
    if card:
        # The roster's card geometry is fixed. Paint the number in the
        # portrait border area away from the Armor Class and status line.
        badge.set_anchors_and_offsets_preset(Control.PRESET_TOP_LEFT)
        badge.position = Vector2(7, 4)
        badge.size = bounds
        return
    if not button is Button:
        return
    # Wrapped rows keep their text width. Give the hint its own line.
    var padding := (bounds.y + 3 if below else bounds.x + inset) if badge.visible else 0.0
    if is_equal_approx(padding, binding.padding) and binding.bottom == below:
        return
    binding.padding = padding
    binding.bottom = below
    for style in STYLES:
        var current := button.get_theme_stylebox(style)
        if button.has_theme_stylebox_override(style) and current != binding.padded_styles.get(style):
            binding.authored_styles[style] = current
        elif not button.has_theme_stylebox_override(style):
            binding.authored_styles.erase(style)
        button.remove_theme_stylebox_override(style)
        var base: StyleBox = binding.authored_styles.get(style, button.get_theme_stylebox(style))
        if padding > 0:
            var padded := base.duplicate() as StyleBox
            var side := SIDE_BOTTOM if below else SIDE_RIGHT
            padded.set_content_margin(side, base.get_margin(side) + padding)
            binding.padded_styles[style] = padded
            button.add_theme_stylebox_override(style, padded)
        elif binding.authored_styles.has(style):
            button.add_theme_stylebox_override(style, base)
