extends ItemList

# Keep the native list's hit testing, selection, keyboard search and icon
# proportions. The script lays out each character's identity beside the icon.
const MemberTooltip := preload("res://scenes/member_tooltip.gd")
var _members: Array = []
# Each member's hit points and conditions, for its tooltip.
var _vitals := PackedStringArray()
var _lines: Array[PackedStringArray] = []
var _empty_portrait := PlaceholderTexture2D.new()
var _leader := -1
var _creation_layout := false
# While a member is dragged: the row the line marks (-1 for none), and whether
# the line runs below it rather than above.
var _drop_row := -1
var _drop_below := false


func _ready() -> void:
    _empty_portrait.size = Vector2.ONE
    theme_changed.connect(_fit_lines)
    resized.connect(_fit_lines)
    _fit_lines()


func set_creation_layout(active: bool) -> void:
    if _creation_layout != active:
        _creation_layout = active
        _fit_lines()


func _fit_lines() -> void:
    var metric := "party_creation_portrait_size" if _creation_layout else "party_roster_portrait_size"
    var portrait := get_theme_constant(metric, "OpenGoldMetrics")
    var font := get_theme_font("font")
    var font_size := get_theme_font_size("font_size")
    var width := _text_width(portrait)
    var longest := 0
    _lines.clear()
    for member: PackedStringArray in _members:
        var lines := PackedStringArray()
        for field: String in member:
            var paragraph := TextParagraph.new()
            paragraph.width = width
            paragraph.break_flags = TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND \
                | TextServer.BREAK_ADAPTIVE
            paragraph.add_string(field, font, font_size)
            for row in paragraph.get_line_count():
                var span := paragraph.get_line_range(row)
                lines.append(field.substr(span.x, span.y - span.x).strip_edges())
        longest = maxi(longest, lines.size())
        _lines.append(lines)
    # ItemList reserves the height of its icon. The artwork itself is fitted
    # inside this envelope by the native list, so text can make the row taller.
    fixed_icon_size = Vector2i(portrait, maxi(portrait, ceili(_line_height() * longest)))
    queue_redraw()


func _text_width(portrait: int) -> float:
    var inset := get_theme_stylebox("panel").get_minimum_size().x
    # Reserve the scrollbar's width before measuring so adding a reserve member
    # or revealing a scrollbar cannot make an existing line run off its row.
    return maxf(1.0, size.x - inset - get_v_scroll_bar().get_combined_minimum_size().x \
        - portrait - get_theme_constant("icon_margin") - 2 * get_theme_constant("h_separation"))


func show_members(members: Array, vitals: PackedStringArray) -> void:
    _members = members
    _vitals = vitals
    for index in item_count:
        # A row without artwork needs the same minimum height as its peers.
        if not get_item_icon(index):
            set_item_icon(index, _empty_portrait)
        set_item_custom_fg_color(index, Color.TRANSPARENT)
    _fit_lines()


# Over a member, its hit points and conditions; past the last one, how to
# change the order.
func _get_tooltip(at_position: Vector2) -> String:
    var index := get_item_at_position(at_position, true)
    return _vitals[index] if index >= 0 and index < _vitals.size() else tooltip_text


func _make_custom_tooltip(for_text: String) -> Object:
    if for_text == tooltip_text:
        return null
    return MemberTooltip.telling(func() -> String: return _get_tooltip(get_local_mouse_position()))


func mark_leader(index: int) -> void:
    _leader = index


func show_drop(row: int, below: bool) -> void:
    if row == _drop_row and below == _drop_below:
        return
    _drop_row = row
    _drop_below = below
    queue_redraw()


func _notification(what: int) -> void:
    if what == NOTIFICATION_DRAG_END:
        show_drop(-1, false)


func set_advancement(active: bool) -> void:
    theme_type_variation = &"LevelUpRoster" if active else &"ItemList"


# Where an item's text starts, past its photo.
func text_left(index: int) -> float:
    return get_item_rect(index).position.x + fixed_icon_size.x \
        + get_theme_constant("icon_margin") + get_theme_constant("h_separation")


# The middle of an item's last line, before scrolling, where its Level up
# button stands (party_advance.gd).
func last_line_center(index: int) -> float:
    var line := _line_height()
    var count := _lines[index].size() if index < _lines.size() else 1
    var rect := get_item_rect(index)
    return rect.position.y + (rect.size.y - line * count) / 2 + line * (count - 0.5)


func _line_height() -> float:
    return get_theme_font("font").get_height(get_theme_font_size("font_size"))


# Where the item's last line must end: short of its Level up button.
func last_line_end(index: int) -> float:
    for child in get_children():
        var button := child as Button
        if button and button.visible and button.get_meta("roster_row", -1) == index:
            return button.position.x - get_theme_constant("party_arrow_gap", "OpenGoldMetrics")
    return INF


func _draw() -> void:
    var font := get_theme_font("font")
    var font_size := get_theme_font_size("font_size")
    var line := _line_height()
    var scroll := get_v_scroll_bar().value
    for index in mini(_lines.size(), item_count):
        var lines := _lines[index]
        var rect := get_item_rect(index)
        var top := rect.position.y - scroll + (rect.size.y - line * lines.size()) / 2
        var color := get_theme_color("font_selected_color" if is_selected(index) else "font_color")
        var left := text_left(index)
        for row in lines.size():
            var shade := get_theme_color("gold", "OpenGoldPalette") \
                if row == 0 and index == _leader else color
            var end := last_line_end(index) if row == lines.size() - 1 else INF
            if end < INF:
                var clipped := TextLine.new()
                clipped.add_string(lines[row], font, font_size)
                clipped.width = maxf(0.0, end - left)
                clipped.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
                clipped.draw(get_canvas_item(), Vector2(left, top + row * line), shade)
                continue
            draw_string(font, Vector2(left, top + font.get_ascent(font_size) + row * line),
                lines[row], HORIZONTAL_ALIGNMENT_LEFT, -1, font_size, shade)
    if _drop_row >= 0 and _drop_row < item_count:
        var target := get_item_rect(_drop_row)
        var y := target.position.y - scroll + (target.size.y if _drop_below else 0.0)
        draw_line(Vector2(target.position.x, y), Vector2(target.end.x, y),
            get_theme_color("gold", "OpenGoldPalette"), 3.0)
