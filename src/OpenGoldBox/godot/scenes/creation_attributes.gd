extends ColorRect

# The Attributes step fills only the content area of the creation page. The
# page itself supplies the frame, title, instruction, step list, Back, Next and
# credit line, so this step looks like the steps beside it. The rules supply
# both results of each step. Keep the six fields alive so a repeated click,
# keyboard focus and the scroll position survive refreshes.
signal adjust(index: int, raise_score: bool)

const STEPPER := preload("res://scenes/control_templates/attribute_stepper.tscn")
const LEVEL := "LabelText18"
const HEADER := "AttributeColumn"
const STRONG := "AttributeColumn"
const NOTE := "LabelMuted"
const ASIDE := "LabelMutedText14"
const LEFT := HORIZONTAL_ALIGNMENT_LEFT
const CENTER := HORIZONTAL_ALIGNMENT_CENTER
const RIGHT := HORIZONTAL_ALIGNMENT_RIGHT
const HEADER_HEIGHT := 40
const ROW_HEIGHT := 72
const EFFECT_HEIGHT := 40
const DETAIL_HEIGHT := 40
# The page's own controls stay in view: they are this step's chrome.
const CHROME := ["PageTitle", "Instructions", "AttributesArea", "Status", "Back", "Next",
    "Restart", "Party", "StepList", "Footer"]

var _form: Array[Control] = []
var _covered: Array[Control] = []
var _rows: Array[HBoxContainer] = []
var _groups: Array[Control] = []
var _active := 0
var _data: Dictionary
var _buttons := {}
var _compact := false
var _budget_spacer := Control.new()
var _prompt: Label
var _shown_prompt := ""
var _roll_note: Label
var _score_header: HBoxContainer
var _area: Control
var _layout: Control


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


func _palette(key: String) -> Color:
    return get_theme_color(key, "OpenGoldPalette")


# A modifier is coloured by whether it helps (benefit > 0) or hurts the
# character, and keeps its sign, so colour is never the only cue; no change
# stays plain (UI style guide, 6.2).
func _tint(label: Label, benefit: int) -> void:
    if benefit == 0:
        label.remove_theme_color_override("font_color")
    else:
        label.add_theme_color_override("font_color",
            _palette("score_positive" if benefit > 0 else "score_negative"))


# A row of a table, with the list's guide line under it. A selected row is
# drawn with the list's selection, like a chosen alignment.
func _strip(parent: Control, height: int, header := false) -> Control:
    var strip := MarginContainer.new()
    strip.mouse_filter = MOUSE_FILTER_IGNORE
    strip.custom_minimum_size.y = height
    for side in ["left", "right"]:
        strip.add_theme_constant_override("margin_" + side, 16)
    strip.set_meta("header", header)
    strip.set_meta("selected", false)
    strip.draw.connect(_draw_strip.bind(strip))
    parent.add_child(strip)
    return strip


func _draw_strip(strip: Control) -> void:
    if strip.get_meta("selected"):
        strip.draw_style_box(get_theme_stylebox("selected", "ItemList"), Rect2(Vector2.ZERO, strip.size))
    elif strip.get_index() < strip.get_parent().get_child_count() - 1:
        strip.draw_line(Vector2(0, strip.size.y - 0.5), Vector2(strip.size.x, strip.size.y - 0.5),
            get_theme_color("guide_color", "ItemList"), 1)


func _mark(strip: Control, selected: bool) -> void:
    strip.set_meta("selected", selected)
    strip.queue_redraw()


func _line(strip: Control) -> HBoxContainer:
    var line := HBoxContainer.new()
    line.theme_type_variation = "HBoxContainerGap16"
    strip.add_child(line)
    return line


func _ready() -> void:
    color = _palette("panel")
    var host := get_parent()
    _layout = host.get_node("LargeTextForm")
    _area = host.get_node("AttributesArea")
    for fields in _layout.rows:
        for path in fields.split(" ", false):
            if not path in CHROME:
                _form.append(host.get_node(path))
    _area.item_rect_changed.connect(_follow_area)
    _buttons.Back = host.get_node("Back")
    _buttons.Next = host.get_node("Next")
    _prompt = host.get_node("Status")
    _score_header = _line(_strip(%Scores, HEADER_HEIGHT, true))
    for weight in [1.5, 0.8, 0.8]:
        _label(_score_header, "", HEADER, LEFT if _score_header.get_child_count() == 0 else CENTER, weight)
    _label(_score_header, "", HEADER, CENTER)
    for index in 6:
        var row := _line(_strip(%Scores, ROW_HEIGHT))
        _rows.append(row)
        _label(row, "", LEVEL, LEFT, 1.5)
        _label(row, "", LEVEL, CENTER, 0.8)
        _label(row, "", LEVEL, CENTER, 0.8)
        var field: Control = STEPPER.instantiate()
        field.size_flags_vertical = SIZE_SHRINK_CENTER
        row.add_child(field)
        field.name = "Score" + str(index)
        field.get_node("Field/Value").theme_type_variation = LEVEL
        field.draw.connect(_draw_focus.bind(field))
        # The stepper draws its focus ring over its field and arrows.
        for part in ["Field", "Buttons"]:
            field.get_node(part).show_behind_parent = true
        field.focus_entered.connect(_select.bind(index))
        field.focus_exited.connect(field.queue_redraw)
        field.gui_input.connect(_key.bind(index))
        for up in [true, false]:
            var button := _arrow(index, up)
            button.pressed.connect(_change.bind(index, up))
    # The totals come first so they stay in place as Roll again's note
    # changes length; the note says what a reroll discards.
    _label(%Budget, "", LEVEL)
    _label(%Budget, "", STRONG)
    %Budget.add_child(VSeparator.new())
    _label(%Budget, "", LEVEL)
    var remaining := HBoxContainer.new()
    remaining.theme_type_variation = "HBoxContainerGap6"
    %Budget.add_child(remaining)
    _label(remaining, "", STRONG)
    _label(remaining, "", LEVEL)
    %Budget.add_child(_budget_spacer)
    _budget_spacer.custom_minimum_size.x = 8
    var roll := Button.new()
    roll.name = "Roll"
    roll.size_flags_vertical = SIZE_SHRINK_CENTER
    roll.pressed.connect(func(): host.get_node("Roll").pressed.emit())
    %Budget.add_child(roll)
    _buttons.Roll = roll
    _roll_note = _label(%Budget, "", NOTE, LEFT, 1)
    for panel in [%Scores.get_parent(), %EffectsPanel]:
        _keep_fitted(panel)
    %Body.minimum_size_changed.connect(_fit_area)
    $Main.minimum_size_changed.connect(_fit_area)
    resized.connect(_reflow)
    get_node("/root/DisplayLayout").text_size_changed.connect(func(_value): _reflow())


# This step occupies the page's content area wherever the page puts it.
func _follow_area() -> void:
    position = _area.position
    size = _area.size
    # On the stacked large-text page this step scrolls with the area.
    if _area.has_meta("scrollable_form_field"):
        set_meta("scrollable_form_field", true)
    else:
        remove_meta("scrollable_form_field")


# When the page stacks its rows for large text, the whole page scrolls, so the
# area takes the full height of this step instead of scrolling a second time.
func _fit_area() -> void:
    if not visible:
        return
    var needed := 0.0
    if _layout.handles_layout():
        # The scroll adds nothing to the page's minimum, so add what it holds.
        needed = $Main.get_combined_minimum_size().y + %Body.get_combined_minimum_size().y
    if not is_equal_approx(_area.custom_minimum_size.y, needed):
        _area.custom_minimum_size.y = needed


# The chosen attribute's row shows the list's selection; keyboard focus is a
# ring around the stepper itself, as on a button, so the two never look alike.
func _draw_focus(field: Control) -> void:
    if field.has_focus():
        field.draw_style_box(get_theme_stylebox("focus", "Button"), Rect2(Vector2.ZERO, field.size))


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


func _select(index: int) -> void:
    _active = index
    _rows[index].get_child(3).queue_redraw()
    _highlight()


# The chosen attribute's row and its effects are drawn as the list's selection.
func _highlight() -> void:
    for i in _rows.size():
        _mark(_rows[i].get_parent(), i == _active and _data.rolled)
    for group in _groups:
        _mark(group, group.get_meta("ability") == _active)


func _clear(parent: Control) -> void:
    for child in parent.get_children():
        parent.remove_child(child)
        child.queue_free()


# Each ability with an effect names itself once, beside its effects. A long
# list scrolls: rows never shrink to fit.
func _effects() -> void:
    _groups.clear()
    _clear(%Effects)
    var header := _line(_strip(%Effects, HEADER_HEIGHT, true))
    _label(header, _data.effect_header[0], HEADER, LEFT, 1.15)
    _label(header, _data.effect_header[1], HEADER, LEFT, 1.65)
    _label(header, _data.effect_header[2], HEADER, RIGHT, 0.6)
    var by_ability := {}
    for entry in _data.effects:
        if not by_ability.has(entry[0]):
            by_ability[entry[0]] = []
        by_ability[entry[0]].append(entry)
    for ability in by_ability:
        var group := _strip(%Effects, EFFECT_HEIGHT)
        group.set_meta("ability", ability)
        var line := _line(group)
        var row: Array = _data.rows[ability]
        _label(line, row[0] + " " + row[3], LEVEL, LEFT, 1.15)
        var effects := VBoxContainer.new()
        effects.add_theme_constant_override("separation", 0)
        effects.size_flags_horizontal = SIZE_EXPAND_FILL
        effects.size_flags_stretch_ratio = 2.25
        line.add_child(effects)
        for entry in by_ability[ability]:
            var effect := HBoxContainer.new()
            effect.theme_type_variation = "HBoxContainerGap16"
            effect.custom_minimum_size.y = EFFECT_HEIGHT
            effects.add_child(effect)
            _effect_name(effect, entry[1])
            _tint(_label(effect, entry[2], LEVEL, RIGHT, 0.6), entry[3])
        _groups.append(group)
    if by_ability.is_empty():
        _label(_line(_strip(%Effects, EFFECT_HEIGHT)), _data.no_effects, NOTE, LEFT, 1)


# A closing parenthetical, such as "(lower is better)", is a smaller muted aside.
func _effect_name(parent: Control, value: String) -> void:
    var aside := value.rfind(" (")
    if not value.ends_with(")") or aside < 0:
        _label(parent, value, LEVEL, LEFT, 1.65)
        return
    var name := HBoxContainer.new()
    name.theme_type_variation = "HBoxContainerGap6"
    name.size_flags_horizontal = SIZE_EXPAND_FILL
    name.size_flags_stretch_ratio = 1.65
    parent.add_child(name)
    _label(name, value.left(aside), LEVEL)
    _label(name, value.substr(aside + 1), ASIDE, LEFT, 1.0)


# A new wrapped label is first measured with no width, many lines tall. Its
# row of panels lays out with that height, and does not lay out again when the
# label shrinks, since the row's own size has not changed. So a panel left
# taller than its row allows asks the row to lay out again.
func _keep_fitted(panel: Control) -> void:
    panel.resized.connect(func():
        var row: BoxContainer = panel.get_parent()
        var height := panel.get_combined_minimum_size().y if row.vertical else row.size.y
        if panel.size.y > height + 0.5:
            row.queue_sort())


func _number(value: String) -> int:
    return int(value.replace("+", ""))


# How a cell of a detail table helps the character: in a comparison, against
# the current row; elsewhere a signed modifier by its sign.
func _benefit(value: String, column: int, current_row: Array, current: bool) -> int:
    if current_row.is_empty():
        return signi(_number(value)) if value.begins_with("+") or value.begins_with("-") else 0
    if current or column < 3:
        return 0
    return signi(_number(value) - _number(current_row[column]))


# A comparison table in the list's panel. The current row is bold; elsewhere a
# result better or worse than the current one is coloured as a modifier is.
func _detail(headers: Array, values: Array, note := "") -> void:
    var panel := PanelContainer.new()
    panel.theme_type_variation = "CreationChoices"
    _keep_fitted(panel)
    %Details.add_child(panel)
    var lines := VBoxContainer.new()
    lines.add_theme_constant_override("separation", 0)
    panel.add_child(lines)
    var current_row: Array = []
    for entry in values:
        if entry[0] == tr("Current"):
            current_row = entry
    var header := _line(_strip(lines, DETAIL_HEIGHT, true))
    for i in headers.size():
        _label(header, headers[i], HEADER, LEFT if i == 0 else CENTER, 1.65 if i == 0 else 1.0)
    for entry in values:
        var current: bool = entry == current_row
        var line := _line(_strip(lines, DETAIL_HEIGHT))
        for i in entry.size():
            var cell := _label(line, entry[i], STRONG if current else LEVEL,
                LEFT if i == 0 else CENTER, 1.65 if i == 0 else 1.0)
            _tint(cell, _benefit(entry[i], i, current_row, current))
    if not note.is_empty():
        _label(_line(_strip(lines, DETAIL_HEIGHT)), note, NOTE, LEFT, 1)


func _reflow() -> void:
    if not is_inside_tree() or _data.is_empty():
        return
    var font_size := get_theme_font_size("font_size", LEVEL)
    _compact = font_size > 30
    %Tables.vertical = _compact
    _budget_spacer.visible = not _compact
    # With large text the note gets its own line under the budget, so it does
    # not take the height the scores need.
    var note_home: Control = $Main if _compact else %Budget
    if _roll_note.get_parent() != note_home:
        _roll_note.reparent(note_home, false)
        note_home.move_child(_roll_note, %Budget.get_index() + 1 if _compact else -1)
    for i in [0, 3]:
        %Budget.get_child(i).autowrap_mode = TextServer.AUTOWRAP_WORD_SMART if _compact else TextServer.AUTOWRAP_OFF
        %Budget.get_child(i).size_flags_horizontal = SIZE_EXPAND_FILL if _compact else SIZE_SHRINK_BEGIN
    var field_width := maxf(190.0, font_size * 7.0)
    _score_header.get_child(3).custom_minimum_size.x = field_width
    for row in _rows:
        row.get_child(3).custom_minimum_size.x = field_width
    _fit_area.call_deferred()


func present(data: Dictionary) -> void:
    var entering := not visible
    # The old form's fields leave focus traversal; their signal handlers stay.
    for child in _form:
        if child.visible:
            if not _covered.has(child):
                _covered.append(child)
            child.hide()
    _data = data
    _area.show()
    _follow_area()
    show()
    for i in 4:
        _score_header.get_child(i).text = data.header[i]
    for i in _rows.size():
        var row := _rows[i]
        var values: Array = data.rows[i]
        for j in 3:
            row.get_child(j).text = values[j]
        _tint(row.get_child(2), signi(_number(values[2])))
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
        _detail(data.compare_header, data.compare, data.note)
    if not data.skills.is_empty():
        _detail(data.skill_header, data.skills)
    _buttons.Roll.text = data.roll
    %Budget.get_child(0).text = data.total_label
    %Budget.get_child(1).text = data.total
    %Budget.get_child(3).text = data.budget_label
    %Budget.get_child(4).get_child(0).text = data.remaining
    %Budget.get_child(4).get_child(1).text = data.remaining_of
    _roll_note.text = data.roll_note
    # The page's status line, between Back and Next, says what Next will do.
    # An error the page reports there takes precedence.
    if _prompt.text.is_empty() or _prompt.text == _shown_prompt:
        _prompt.text = data.prompt
        _shown_prompt = data.prompt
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
    _area.hide()
    _area.custom_minimum_size.y = 0
    if _prompt.text == _shown_prompt:
        _prompt.text = ""
    _shown_prompt = ""
    for control in _covered:
        control.show()
    _covered.clear()
    _active = 0
