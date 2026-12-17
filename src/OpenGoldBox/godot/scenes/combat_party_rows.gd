extends ScrollContainer

signal member_selected(slot: int)

# The eight party slots keep their share of the sidebar until wrapped names
# and statistics need taller cards. Then the list scrolls within that region.
const WRAP := TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_ADAPTIVE

var _rows: Array = []
var _heights := PackedFloat32Array()
var _buttons: Array[Button] = []
var _ink := Control.new()
@onready var cards: Control = $Cards


func _ready() -> void:
    for slot in 8:
        var button := Button.new()
        button.name = "Member%d" % slot
        button.theme_type_variation = &"ButtonText16"
        button.pressed.connect(member_selected.emit.bind(slot))
        cards.add_child(button)
        cards.move_child(button, slot)
        _buttons.append(button)
    _ink.mouse_filter = Control.MOUSE_FILTER_IGNORE
    cards.add_child(_ink)
    _ink.draw.connect(_draw_cards)
    cards.resized.connect(_measure)
    resized.connect(_measure)
    theme_changed.connect(_measure)
    var zoom: Control = get_parent().get_node("ZoomButtons")
    zoom.resized.connect(_fit_below.bind(zoom))
    _fit_below(zoom)
    _measure()


func _fit_below(zoom: Control) -> void:
    offset_top = zoom.get_rect().end.y + 10


func set_rows(rows: Array) -> void:
    if rows != _rows:
        _rows = rows
        _measure()


func _metric(name: String) -> float:
    return get_theme_constant(name, "OpenGoldMetrics")


func _color(name: String) -> Color:
    return get_theme_color(name, "OpenGoldPalette")


func _name(entry: Dictionary) -> String:
    var title: String = entry.get("name", "")
    if entry.get("quick", false):
        title += "  " + str(entry["quick_text"])
    return title


func _text_width() -> float:
    return maxf(1, cards.size.x - _metric("combat_party_text_left") - 5)


func _text_height(value: String, font_size: int) -> float:
    return get_theme_default_font().get_multiline_string_size(value, HORIZONTAL_ALIGNMENT_LEFT,
        _text_width(), font_size, -1, WRAP).y


func _measure() -> void:
    if not cards:
        return
    _heights.clear()
    var total := 0.0
    for slot in range(_rows.size(), _buttons.size()):
        _buttons[slot].hide()
    for slot in _rows.size():
        var entry: Dictionary = _rows[slot]
        var hp := cards.get_node("PartyHP%d" % slot) as RichTextLabel
        hp.size.x = _text_width()
        var hp_height := ceili(hp.get_theme_font("normal_font").get_height(hp.get_theme_font_size("normal_font_size")))
        hp.size.y = maxf(hp_height, hp.get_content_height())
        var needed := _text_height(_name(entry), int(_metric("combat_name_font_size"))) + \
            _text_height(str(entry.get("detail", "")), int(_metric("combat_detail_font_size"))) + 14
        if hp.visible:
            hp.position = Vector2(_metric("combat_party_text_left"), total + needed - 6)
            needed += hp.size.y
        var height := maxf(size.y / 8, needed)
        _heights.append(height)
        var button := _buttons[slot]
        button.disabled = entry.is_empty()
        button.theme_type_variation = &"SelectedMemberRow" if entry.get("selected", false) else &"ButtonText16"
        button.tooltip_text = _name(entry) + "\n" + hp.get_parsed_text() if not entry.is_empty() else ""
        button.position = Vector2(0, total)
        button.size = Vector2(cards.size.x, height - _metric("combat_party_row_gap"))
        button.show()
        total += height
    cards.custom_minimum_size.y = ceilf(total)
    cards.visible = not _rows.is_empty()
    if _rows.is_empty():
        scroll_vertical = 0
        queue_sort()
    _ink.queue_redraw()


func member_has_focus() -> bool:
    var focused := get_viewport().gui_get_focus_owner() as Button
    return focused != null and focused.get_parent() == cards


func _draw_cards() -> void:
    var top := 0.0
    var font := get_theme_default_font()
    var name_size := int(_metric("combat_name_font_size"))
    var detail_size := int(_metric("combat_detail_font_size"))
    for slot in _heights.size():
        var entry: Dictionary = _rows[slot]
        var height := _heights[slot]
        if not entry.is_empty():
            var side := minf(_metric("combat_party_portrait_max"),
                height - _metric("combat_party_portrait_height_reserve"))
            var portrait := Rect2(_metric("combat_party_portrait_left"),
                top + _metric("combat_party_portrait_top"), side, side)
            _ink.draw_rect(portrait, _color("creation_field"))
            if entry.get("portrait"):
                _ink.draw_texture_rect(entry["portrait"], portrait, false)
            var hp: int = entry["hp"]
            var maximum := maxi(1, entry["maximum"])
            var bar := Rect2(portrait.position.x, portrait.end.y + _metric("combat_party_hp_gap"),
                side, _metric("combat_party_hp_height"))
            _ink.draw_rect(bar, _color("combat_hp_track"))
            bar.size.x *= clampf(float(hp) / maximum, 0, 1)
            _ink.draw_rect(bar, _color(entry["hp_color"]))
            var x := _metric("combat_party_text_left")
            var y := top + 4
            _ink.draw_multiline_string(font, Vector2(x, y + font.get_ascent(name_size)), _name(entry),
                HORIZONTAL_ALIGNMENT_LEFT, _text_width(), name_size, -1, _color("combat_name"), WRAP)
            y += _text_height(_name(entry), name_size) + 2
            _ink.draw_multiline_string(font, Vector2(x, y + font.get_ascent(detail_size)),
                entry["detail"], HORIZONTAL_ALIGNMENT_LEFT, _text_width(), detail_size, -1,
                _color("combat_detail"), WRAP)
        top += height
