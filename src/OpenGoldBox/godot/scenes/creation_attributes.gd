extends ColorRect

# The rules supply both results of each step. Keep the six fields alive so
# a repeated click, keyboard focus and the scroll position survive refreshes.
signal adjust(index: int, raise_score: bool)

const STEPPER := preload("res://scenes/control_templates/attribute_stepper.tscn")
const LEVEL := "LabelText24"
const TITLE := "LabelGoldText27"
const HEADER := "LabelText22"
const BONUS := "AttributeBonus"
const LEFT := HORIZONTAL_ALIGNMENT_LEFT
const CENTER := HORIZONTAL_ALIGNMENT_CENTER
const RIGHT := HORIZONTAL_ALIGNMENT_RIGHT

var _form: Array[Control] = []
var _covered: Array[Control] = []
var _rows: Array[HBoxContainer] = []
var _sources: Array[Control] = []
var _active := 0
var _data: Dictionary
var _buttons := {}
var _compact := false
var _budget_spacer := Control.new()
var _prompt: Label


func _label(parent: Control, value: String, style := LEVEL, align := LEFT, weight := 0.0) -> Label:
    var label := Label.new()
    label.auto_translate_mode = AUTO_TRANSLATE_MODE_DISABLED
    label.text = value
    label.theme_type_variation = style
    label.horizontal_alignment = align
    label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
    if weight > 0:
        label.size_flags_horizontal = SIZE_EXPAND_FILL
        label.size_flags_stretch_ratio = weight
        label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    parent.add_child(label)
    return label


func _action(parent: Control, source: String) -> Button:
    var button := Button.new()
    button.name = source
    button.theme_type_variation = "AttributeAction"
    button.custom_minimum_size = Vector2(184, 60)
    button.size_flags_vertical = SIZE_SHRINK_CENTER
    button.text = get_parent().get_node(source).text
    button.pressed.connect(func(): get_parent().get_node(source).pressed.emit())
    parent.add_child(button)
    _buttons[source] = button
    return button


func _palette(key: String) -> Color:
    return get_theme_color(key, "OpenGoldPalette")


func _band(parent: Control, height: int, header := false) -> HBoxContainer:
    var strip := ColorRect.new()
    strip.color = get_theme_stylebox("normal", "Button").bg_color if header else _palette("panel")
    strip.custom_minimum_size.y = height
    strip.mouse_filter = MOUSE_FILTER_IGNORE
    var line := HBoxContainer.new()
    line.theme_type_variation = "HBoxContainerGap16"
    strip.add_child(line)
    line.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
    line.offset_left = 18
    line.offset_right = -18
    line.offset_top = 3
    line.offset_bottom = -3
    # ColorRect has no intrinsic minimum size. Forward the row height after
    # translated labels reflow or the player changes text scale.
    var fit := func():
        strip.custom_minimum_size.y = maxf(height, line.get_combined_minimum_size().y + 6)
    line.minimum_size_changed.connect(fit)
    parent.add_child(strip)
    return line


func _ready() -> void:
    color = _palette("background")
    var form = get_parent().get_node("LargeTextForm")
    _form.append(form)
    _form.append(get_parent().get_node("CreationCanvas"))
    for fields in form.rows:
        for path in fields.split(" ", false):
            _form.append(get_parent().get_node(path))
    _label(%Sidebar, "", TITLE, LEFT, 1)
    _label(%Sidebar, "", HEADER, LEFT, 1)
    %Sidebar.add_child(HSeparator.new())
    var steps := VBoxContainer.new()
    steps.size_flags_vertical = SIZE_EXPAND_FILL
    %Sidebar.add_child(steps)
    _action(%Sidebar, "Party")
    _action(%Sidebar, "Restart")
    _label(%Identity, "", "AttributeHeading")
    _label(%Identity, "", LEVEL, LEFT, 1)
    _label(%Identity, "", LEVEL, RIGHT)
    _label(%Identity, "", TITLE)
    var top := _band(%Scores, 46, true)
    for weight in [1.55, 0.85, 0.75]:
        _label(top, "", HEADER, LEFT if top.get_child_count() == 0 else CENTER, weight)
    _label(top, "", "LabelText28Gold", CENTER).custom_minimum_size.x = 190
    for index in 6:
        var row := _band(%Scores, 72)
        _rows.append(row)
        _label(row, "", LEVEL, LEFT, 1.55)
        _label(row, "", LEVEL, CENTER, 0.85)
        _label(row, "", LEVEL, CENTER, 0.75)
        var field: Control = STEPPER.instantiate()
        row.add_child(field)
        field.name = "Score" + str(index)
        field.focus_entered.connect(_select.bind(index))
        field.focus_exited.connect(_focus.bind(index, false))
        field.gui_input.connect(_key.bind(index))
        for up in [true, false]:
            var button := _arrow(index, up)
            button.pressed.connect(_change.bind(index, up))
    _action(%Budget, "Roll")
    %Budget.add_child(VSeparator.new())
    _label(%Budget, "", LEVEL, LEFT, 1)
    _label(%Budget, "", TITLE)
    %Budget.add_child(VSeparator.new())
    _label(%Budget, "", LEVEL, LEFT, 1)
    _label(%Budget, "", TITLE)
    %Budget.add_child(_budget_spacer)
    _budget_spacer.size_flags_horizontal = SIZE_EXPAND_FILL
    _budget_spacer.size_flags_stretch_ratio = 2.0
    _action(%Actions, "Back")
    # Compact actions stay in the tree. Reparenting a button on every
    # text-size change would register its native sound handler again.
    _action(%Actions, "Party")
    _action(%Actions, "Restart")
    _prompt = _label(%Actions, "", HEADER, RIGHT, 1)
    _action(%Actions, "Next")
    resized.connect(_reflow)
    get_node("/root/DisplayLayout").text_size_changed.connect(func(_value): _reflow())


func _arrow(index: int, up: bool) -> Button:
    return _rows[index].get_child(3).get_node("Buttons/Raise" if up else "Buttons/Lower")


func _key(event: InputEvent, index: int) -> void:
    if event is InputEventKey and event.pressed and event.keycode in [KEY_UP, KEY_DOWN]:
        accept_event()
        _change(index, event.keycode == KEY_UP)


func _change(index: int, up: bool) -> void:
    if _arrow(index, up).disabled:
        return
    _rows[index].get_child(3).grab_focus()
    adjust.emit(index, up)


func _focus(index: int, focused: bool) -> void:
    _rows[index].get_child(3).get_node("Field").theme_type_variation = "AttributeFocus" if focused else "AttributeField"


func _select(index: int) -> void:
    _active = index
    _focus(index, true)
    _highlight()


func _highlight() -> void:
    var normal := _palette("panel")
    var selected := normal.lerp(_palette("party"), 0.13)
    for i in _rows.size():
        _rows[i].get_parent().color = selected if i == _active else normal
    for row in _sources:
        row.get_parent().color = selected if row.get_meta("ability") == _active else normal


func _clear(parent: Control) -> void:
    for child in parent.get_children():
        parent.remove_child(child)
        child.queue_free()


func _effects() -> void:
    _sources.clear()
    _clear(%Effects)
    var header := _band(%Effects, 46, true)
    _label(header, _data.effect_header[0], HEADER, LEFT, 1.2)
    _label(header, _data.effect_header[1], HEADER, LEFT, 1.7)
    _label(header, _data.effect_header[2], HEADER, RIGHT, 0.7)
    var last := -1
    for entry in _data.effects:
        var row := _band(%Effects, 72)
        row.get_parent().size_flags_vertical = SIZE_EXPAND_FILL
        row.set_meta("ability", entry[0])
        _sources.append(row)
        var source: Array = _data.rows[entry[0]]
        _label(row, "" if last == entry[0] else source[0] + " " + source[3], LEVEL, LEFT, 1.2)
        _label(row, entry[1], LEVEL, LEFT, 1.7)
        _label(row, entry[2], BONUS, RIGHT, 0.7)
        last = entry[0]


func _detail(headers: Array, values: Array) -> void:
    for entry in [headers] + values:
        var header: bool = entry == headers
        var current: bool = entry[0] == tr("Current")
        var line := _band(%Details, 40, header)
        for i in entry.size():
            var style := HEADER if header else ("LabelText28Gold" if current else LEVEL)
            _label(line, entry[i], style, LEFT if i == 0 else CENTER, 1.65 if i == 0 else 1.0)


func _reflow() -> void:
    if not is_inside_tree() or _data.is_empty():
        return
    var font_size := get_theme_font_size("font_size", LEVEL)
    _compact = font_size > 28
    %Tables.vertical = _compact
    %Sidebar.visible = not _compact
    $Columns/Divider.visible = not _compact
    for key in ["Party", "Restart"]:
        %Actions.get_node(key).visible = _compact
    _budget_spacer.visible = not _compact
    for i in [2,5]:
        %Budget.get_child(i).autowrap_mode = TextServer.AUTOWRAP_WORD_SMART if _compact else TextServer.AUTOWRAP_OFF
        %Budget.get_child(i).size_flags_horizontal = SIZE_EXPAND_FILL if _compact else SIZE_SHRINK_BEGIN
    %Identity.get_child(0).visible = not _compact
    %Identity.get_child(1).text = (_data.name + " · " if _compact else "") + _data.identity
    var field_width := maxf(190.0, font_size * 6.5)
    %Scores.get_child(0).get_child(0).get_child(3).custom_minimum_size.x = field_width
    for row in _rows:
        row.get_child(3).custom_minimum_size.x = field_width


func present(data: Dictionary) -> void:
    var entering := not visible
    # This page owns its own scrolling and footer. Remove the old form's
    # controls from focus traversal while leaving its signal handlers intact.
    for child in _form:
        if child.visible:
            if not _covered.has(child):
                _covered.append(child)
            child.hide()
    _data = data
    show()
    %Sidebar.get_child(0).text = data.title
    %Sidebar.get_child(1).text = data.rules
    var steps := %Sidebar.get_child(3)
    _clear(steps)
    for step in data.steps.split("\n", false):
        var selected: bool = step.begins_with(">")
        var row := _band(steps, 58, selected)
        _label(row, step.trim_prefix(">").strip_edges(), TITLE if selected else HEADER, LEFT, 1)
    %Identity.get_child(0).text = data.name
    %Identity.get_child(2).text = data.hp_label if data.hp else ""
    %Identity.get_child(3).text = data.hp
    %Effects.visible = data.rolled
    for i in 4:
        %Scores.get_child(0).get_child(0).get_child(i).text = data.header[i]
    for i in _rows.size():
        var row := _rows[i]
        var values: Array = data.rows[i]
        for j in 3:
            row.get_child(j).text = values[j]
        row.get_child(2).theme_type_variation = BONUS if values[2] != "0" else LEVEL
        var field: Control = row.get_child(3)
        field.get_node("Field/Value").text = values[3]
        field.focus_mode = FOCUS_ALL if data.rolled else FOCUS_NONE
        _arrow(i, true).disabled = not values[4]
        _arrow(i, false).disabled = not values[5]
        _arrow(i, true).tooltip_text = values[0] + " · " + data.raise
        _arrow(i, false).tooltip_text = values[0] + " · " + data.lower
    _effects()
    _clear(%Details)
    if not data.compare.is_empty():
        _detail(data.compare_header, data.compare)
        _label(%Details, data.note, HEADER, LEFT, 1)
    if not data.skills.is_empty():
        _detail(data.skill_header, data.skills)
    for group in [%Sidebar, %Actions]:
        for button in group.get_children():
            if button is Button:
                button.text = tr(get_parent().get_node(NodePath(button.name)).text)
    _buttons.Roll.text = data.roll
    %Budget.get_child(2).text = data.total_label
    %Budget.get_child(3).text = data.total
    %Budget.get_child(5).text = data.budget_label
    %Budget.get_child(6).text = data.remaining
    _buttons.Next.disabled = not data.complete
    _prompt.text = data.prompt
    _highlight()
    _reflow()
    if entering:
        %Scroll.scroll_vertical = 0
        if data.rolled:
            _rows[0].get_child(3).grab_focus()
        else:
            _buttons.Roll.grab_focus()


func leave() -> void:
    hide()
    for control in _covered:
        control.show()
    _covered.clear()
    _active = 0
