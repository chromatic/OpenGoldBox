extends ScrollContainer

# The creation steps beside every D&D creation page: the game and its rules,
# under the original rules the character's name, race and class as far as
# they are chosen, then each step numbered on a line, the current one marked
# in gold. The
# native view supplies the steps as lines like "> 2. Class" for the current
# step and "  1. Name" for the others.

@onready var _title := Label.new()
@onready var _rules := Label.new()
@onready var _name := Label.new()
@onready var _identity := Label.new()
@onready var _steps := VBoxContainer.new()
@onready var _content := VBoxContainer.new()
var _current := -1
var _count := 0


func _ready() -> void:
    horizontal_scroll_mode = SCROLL_MODE_DISABLED
    _content.theme_type_variation = "VBoxContainerGap8"
    _content.size_flags_horizontal = SIZE_EXPAND_FILL
    add_child(_content)
    _content.minimum_size_changed.connect(get_parent().get_node("Sidebar").request_layout)
    for label in [_title, _rules, _name, _identity]:
        label.auto_translate_mode = AUTO_TRANSLATE_MODE_DISABLED
        label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
        _content.add_child(label)
    _title.theme_type_variation = "CreationStepsTitle"
    _rules.theme_type_variation = "CreationStepsRules"
    _name.theme_type_variation = "CreationStep"
    _identity.theme_type_variation = "CreationStepsRules"
    _content.add_child(HSeparator.new())
    _steps.add_theme_constant_override("separation", 0)
    _content.add_child(_steps)



func content_height() -> float:
    return _content.get_combined_minimum_size().y


# The width that keeps each word of the game, its rules and the steps whole.
func narrowest_width() -> float:
    var needed := 0.0
    for label: Label in [_title, _rules, _identity]:
        needed = maxf(needed, _widest_word(label))
    for row: MarginContainer in _steps.get_children():
        needed = maxf(needed, _widest_word(row.get_child(0))
            + row.get_theme_constant("margin_left") + row.get_theme_constant("margin_right"))
    return ceilf(needed + get_v_scroll_bar().get_combined_minimum_size().x)


func _widest_word(label: Label) -> float:
    var widest := 0.0
    for word in label.text.split(" ", false):
        widest = maxf(widest, label.get_theme_font("font").get_string_size(word,
            HORIZONTAL_ALIGNMENT_LEFT, -1, label.get_theme_font_size("font_size")).x)
    return widest


func show_steps(title: String, rules: String, steps: String, name := "",
        identity := "") -> void:
    _title.text = title
    _rules.text = rules
    show_name(name)
    _identity.text = identity
    _identity.visible = not identity.is_empty()
    for child in _steps.get_children():
        _steps.remove_child(child)
        child.queue_free()
    var lines := steps.split("\n", false)
    var shown := _current
    for i in lines.size():
        var line := lines[i].strip_edges()
        var current := line.begins_with(">")
        line = line.trim_prefix(">").strip_edges()
        var dot := line.find(". ")
        var number := line.substr(0, dot) if dot > 0 else str(i + 1)
        var row := _step(number, line.substr(dot + 2) if dot > 0 else line, current,
            i == 0, i == lines.size() - 1)
        _steps.add_child(row)
        if current:
            _current = i
    if _current != shown or lines.size() != _count:
        _count = lines.size()
        _show_current.call_deferred()


func _show_current() -> void:
    # The new rows take their places first.
    await get_tree().process_frame
    if is_inside_tree() and _current >= 0 and _current < _steps.get_child_count():
        ensure_control_visible(_steps.get_child(_current))


func show_name(value: String) -> void:
    _name.text = value
    _name.visible = not value.is_empty()


func _palette(key: String) -> Color:
    return get_theme_color(key, "OpenGoldPalette")


# One step: its number in a circle on the line joining the steps, and its name.
func _step(number: String, name: String, current: bool, first: bool, last: bool) -> Control:
    var row := MarginContainer.new()
    row.mouse_filter = MOUSE_FILTER_IGNORE
    var label := Label.new()
    label.auto_translate_mode = AUTO_TRANSLATE_MODE_DISABLED
    label.text = name
    label.theme_type_variation = "CreationStep"
    label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
    if current:
        label.add_theme_color_override("font_color", _palette("gold"))
    row.add_child(label)
    var size := get_theme_font_size("font_size", "CreationStep")
    var radius := roundf(size * 0.8)
    row.add_theme_constant_override("margin_left", int(radius * 2 + 20))
    row.add_theme_constant_override("margin_right", 8)
    row.custom_minimum_size.y = roundf(size * 2.15)
    row.draw.connect(func():
        var height := row.size.y
        var center := Vector2(radius + 8, height / 2)
        if current:
            row.draw_rect(Rect2(Vector2.ZERO, row.size), _palette("panel").lerp(_palette("gold"), 0.15))
            row.draw_rect(Rect2(0, 0, 4, height), _palette("gold"))
        if not first:
            row.draw_line(Vector2(center.x, 0), Vector2(center.x, center.y - radius), _palette("line"), 2)
        if not last:
            row.draw_line(Vector2(center.x, center.y + radius), Vector2(center.x, height), _palette("line"), 2)
        var font := get_theme_font("font", "Label")
        var number_size := roundf(size * 0.85)
        if current:
            row.draw_circle(center, radius, _palette("gold"))
        else:
            row.draw_circle(center, radius, _palette("panel"))
            row.draw_arc(center, radius, 0, TAU, 32, _palette("creation_border"), 2, true)
        var width := font.get_string_size(number, HORIZONTAL_ALIGNMENT_LEFT, -1, number_size).x
        var baseline := center.y + (font.get_ascent(number_size) - font.get_descent(number_size)) / 2
        row.draw_string(font, Vector2(center.x - width / 2, baseline), number,
            HORIZONTAL_ALIGNMENT_LEFT, -1, number_size,
            _palette("background") if current else get_theme_color("font_color", "Label")))
    return row
