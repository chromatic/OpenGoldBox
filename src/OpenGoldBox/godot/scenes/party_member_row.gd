extends Button

# The exploration card remains a button. The text wraps beside the portrait,
# so the full Armor Class and HP remain available at every text size.
signal opened
signal inventory_requested
signal member_reordered(source: int, destination: int)

const PORTRAIT_SIDE := 128.0
const PORTRAIT_GAP := 10.0

var _portrait: Texture2D
var _identity := PackedStringArray()
var _health := PackedStringArray()
var _health_color := &""
var _condition := PackedStringArray()
var _leader := false
var _hostile := false
var _preferred_height := 0.0
var _party_slot := -1
var _drop_source := -1
var _name_label: Label
var _shortcut: Label
var _large_text: RichTextLabel


func _ready() -> void:
    _name_label = Label.new()
    _name_label.name = "Name"
    _name_label.mouse_filter = Control.MOUSE_FILTER_IGNORE
    _name_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    add_child(_name_label)
    _shortcut = Label.new()
    _shortcut.name = "Shortcut"
    _shortcut.theme_type_variation = &"LabelText16"
    _shortcut.mouse_filter = Control.MOUSE_FILTER_IGNORE
    add_child(_shortcut)
    _large_text = RichTextLabel.new()
    _large_text.mouse_filter = Control.MOUSE_FILTER_IGNORE
    _large_text.fit_content = true
    _large_text.scroll_active = false
    add_child(_large_text)
    _name_label.minimum_size_changed.connect(_layout_card, CONNECT_DEFERRED)
    _large_text.minimum_size_changed.connect(_layout_card, CONNECT_DEFERRED)
    resized.connect(_layout_card)
    theme_changed.connect(_format_card, CONNECT_DEFERRED)


func show_member(portrait: Texture2D, identity: PackedStringArray, health: PackedStringArray,
        health_color: StringName, condition: PackedStringArray, leader: bool,
        hostile := false) -> void:
    _portrait = portrait
    _identity = identity
    _health = health
    _health_color = health_color
    _condition = condition
    _leader = leader
    _hostile = hostile
    accessibility_name = identity[0] if not identity.is_empty() else ""
    accessibility_description = "".join(health)
    _format_card()


func set_shortcut_number(number: int) -> void:
    _shortcut.text = str(number)


func set_highlight(active: bool) -> void:
    theme_type_variation = &"SelectedMemberRow" if active else &"ButtonText16"


func _format_card() -> void:
    if not is_instance_valid(_large_text) or _identity.is_empty():
        return
    var font := get_theme_font("font")
    var font_size := get_theme_font_size("font_size")
    _name_label.add_theme_font_override("font", font)
    _name_label.add_theme_font_size_override("font_size", font_size)
    _name_label.add_theme_color_override("font_color", _name_color())
    _name_label.text = _identity[0]
    _large_text.add_theme_font_override("normal_font", font)
    _large_text.add_theme_font_size_override("normal_font_size", font_size)
    _large_text.add_theme_color_override("default_color", get_theme_color("font_color"))
    _large_text.clear()
    if not _health.is_empty():
        for index in _health.size():
            var shaded := index == 1 and not _health_color.is_empty()
            if shaded:
                _large_text.push_color(get_theme_color(_health_color, "OpenGoldPalette"))
            _large_text.add_text(_health[index])
            if shaded:
                _large_text.pop()
    for index in range(1, _identity.size()):
        if index > 1 or not _health.is_empty():
            _large_text.newline()
        _large_text.add_text(_identity[index])
    for condition in _condition:
        _large_text.add_text("\n" + condition)
    _layout_card()


func _name_color() -> Color:
    if _hostile:
        return get_theme_color("hostile", "OpenGoldPalette")
    if _leader:
        return get_theme_color("gold", "OpenGoldPalette")
    return get_theme_color("font_color")


func _preferred_portrait_side() -> float:
    var font := get_theme_font("font")
    return minf(PORTRAIT_SIDE, maxf(_preferred_height - 14, ceilf(font.get_height(get_theme_font_size("font_size")) * 4)))


func _portrait_side() -> float:
    var inner_width := size.x - get_theme_stylebox("normal").get_minimum_size().x
    return clampf(inner_width * 0.4, 0.0, _preferred_portrait_side())


# The Level up button, while the member may use it.
func _shown_arrow() -> Button:
    var arrow := get_node_or_null("Advance") as Button
    return arrow if arrow and arrow.visible else null


# Width needed for the complete health line beside the portrait. Below this,
# switch to one card per row and let the text wrap if the window is narrower.
func compact_width() -> float:
    var font := get_theme_font("font")
    var line := font.get_string_size("".join(_health), HORIZONTAL_ALIGNMENT_LEFT,
        -1, get_theme_font_size("font_size")).x
    return ceilf(get_theme_stylebox("normal").get_minimum_size().x +
        _preferred_portrait_side() + PORTRAIT_GAP + line)


func set_preferred_height(height: float) -> void:
    _preferred_height = height
    _layout_card()


func _text_left() -> float:
    return get_theme_stylebox("normal").get_margin(SIDE_LEFT) + _portrait_side() + PORTRAIT_GAP


func _layout_card() -> void:
    if not is_instance_valid(_large_text):
        return
    var style := get_theme_stylebox("normal")
    var top := style.get_margin(SIDE_TOP)
    var right := style.get_margin(SIDE_RIGHT)
    var left := _text_left()
    var width := maxf(1, size.x - left - right)
    var font := _name_label.get_theme_font("font")
    var name_width := ceilf(font.get_string_size(_name_label.text, HORIZONTAL_ALIGNMENT_LEFT,
        -1, _name_label.get_theme_font_size("font_size")).x) + 1
    _name_label.position = Vector2(left, top)
    var arrow := _shown_arrow()
    var arrow_size := arrow.get_combined_minimum_size() if arrow else Vector2.ZERO
    # Level up stands beside the whole name, or on a line of its own under it
    # when both do not fit: the name never narrows to make room.
    _shortcut.size = _shortcut.get_minimum_size()
    _shortcut.position = Vector2(size.x - right - _shortcut.size.x, top)
    var heading_width := maxf(1, width - _shortcut.size.x - PORTRAIT_GAP)
    var beside := arrow != null and name_width + PORTRAIT_GAP + arrow_size.x <= heading_width
    _name_label.size.x = clampf(name_width, 1.0, heading_width)
    _name_label.size.y = _name_label.get_minimum_size().y
    var heading_height := maxf(_name_label.size.y, _shortcut.size.y)
    if arrow:
        arrow.size = arrow_size
        if beside:
            arrow.position = Vector2(_name_label.position.x + _name_label.size.x + PORTRAIT_GAP, top)
            heading_height = maxf(heading_height, arrow.size.y)
        else:
            arrow.position = Vector2(left, top + heading_height)
            heading_height += arrow.size.y
    _large_text.position = Vector2(left, top + heading_height)
    _large_text.size.x = width
    var content := float(_large_text.get_content_height())
    _large_text.size.y = content
    var height := ceilf(maxf(heading_height + content, _portrait_side()) + top + style.get_margin(SIDE_BOTTOM))
    custom_minimum_size.y = maxf(_preferred_height, height)
    queue_redraw()


# A double click opens the member's sheet. So do Enter and Space on the
# selected member; on another member they select it, as a click does.
func _gui_input(event: InputEvent) -> void:
    var click := event as InputEventMouseButton
    if click and click.pressed and click.button_index == MOUSE_BUTTON_RIGHT:
        accept_event()
        inventory_requested.emit()
    elif click and click.double_click and click.pressed and click.button_index == MOUSE_BUTTON_LEFT:
        opened.emit()
    elif event.is_action_pressed("ui_accept") and theme_type_variation == &"SelectedMemberRow":
        accept_event()
        opened.emit()


func set_reorder_slot(slot: int) -> void:
    _party_slot = slot


func _get_drag_data(_position: Vector2) -> Variant:
    if _party_slot < 0:
        return null
    var preview := TextureRect.new()
    preview.texture = _portrait
    preview.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
    preview.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
    preview.size = Vector2.ONE * _portrait_side()
    preview.modulate = get_theme_color("drag_preview", "OpenGoldPalette")
    set_drag_preview(preview)
    return {"exploration_member_slot": _party_slot}


func _can_drop_data(_position: Vector2, data: Variant) -> bool:
    var source: int = int(data.get("exploration_member_slot", -1)) if data is Dictionary else -1
    _drop_source = source if _party_slot >= 0 and source != _party_slot else -1
    queue_redraw()
    return _drop_source >= 0


func _drop_data(_position: Vector2, data: Variant) -> void:
    _drop_source = -1
    member_reordered.emit(int(data["exploration_member_slot"]), _party_slot)
    queue_redraw()


func _notification(what: int) -> void:
    if what == NOTIFICATION_DRAG_END or what == NOTIFICATION_MOUSE_EXIT:
        _drop_source = -1
        queue_redraw()


func _draw() -> void:
    if _portrait:
        var side := _portrait_side()
        var style := get_theme_stylebox("normal")
        var source := _portrait.get_size()
        var painted := source * (side / maxf(source.x, source.y))
        var upper_left := Vector2(style.get_margin(SIDE_LEFT), style.get_margin(SIDE_TOP))
        draw_texture_rect(_portrait, Rect2(upper_left + (Vector2.ONE * side - painted) / 2, painted), false)
    if _drop_source >= 0:
        var y := size.y - 2 if _drop_source < _party_slot else 2.0
        draw_line(Vector2(0, y), Vector2(size.x, y), get_theme_color("gold", "OpenGoldPalette"), 3.0)
