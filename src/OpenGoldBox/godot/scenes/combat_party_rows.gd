extends ScrollContainer

# The eight party slots keep their share of the sidebar until wrapped names
# and statistics need taller cards. Then the list scrolls within that region.
const WRAP := TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_ADAPTIVE

var _rows: Array = []
var _heights := PackedFloat32Array()
@onready var cards: Control = $Cards


func _ready() -> void:
    cards.draw.connect(_draw_cards)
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
        total += height
    cards.custom_minimum_size.y = ceilf(total)
    cards.visible = not _rows.is_empty()
    if _rows.is_empty():
        scroll_vertical = 0
        queue_sort()
    cards.queue_redraw()


func slot_at_root(local: Vector2) -> int:
    if not get_rect().has_point(local) or (get_v_scroll_bar().visible and
            get_v_scroll_bar().get_rect().has_point(local - position)):
        return -1
    var y := local.y - position.y + scroll_vertical
    for slot in _heights.size():
        y -= _heights[slot]
        if y < 0:
            return slot
    return -1


func _draw_cards() -> void:
    var top := 0.0
    var font := get_theme_default_font()
    var name_size := int(_metric("combat_name_font_size"))
    var detail_size := int(_metric("combat_detail_font_size"))
    for slot in _heights.size():
        var entry: Dictionary = _rows[slot]
        var height := _heights[slot]
        cards.draw_rect(Rect2(0, top, cards.size.x, height - _metric("combat_party_row_gap")),
            _color("combat_row_selected" if entry.get("selected", false) else "combat_row"))
        if not entry.is_empty():
            var side := minf(_metric("combat_party_portrait_max"),
                height - _metric("combat_party_portrait_height_reserve"))
            var portrait := Rect2(_metric("combat_party_portrait_left"),
                top + _metric("combat_party_portrait_top"), side, side)
            cards.draw_rect(portrait, _color("creation_field"))
            if entry.get("portrait"):
                cards.draw_texture_rect(entry["portrait"], portrait, false)
            var hp: int = entry["hp"]
            var maximum := maxi(1, entry["maximum"])
            var bar := Rect2(portrait.position.x, portrait.end.y + _metric("combat_party_hp_gap"),
                side, _metric("combat_party_hp_height"))
            cards.draw_rect(bar, _color("combat_hp_track"))
            bar.size.x *= clampf(float(hp) / maximum, 0, 1)
            var shade := "score_negative" if hp * 100 <= maximum * _metric("combat_low_hp_percent") \
                else "score_positive" if hp < maximum else "hp_full"
            cards.draw_rect(bar, _color(shade))
            var x := _metric("combat_party_text_left")
            var y := top + 4
            cards.draw_multiline_string(font, Vector2(x, y + font.get_ascent(name_size)), _name(entry),
                HORIZONTAL_ALIGNMENT_LEFT, _text_width(), name_size, -1, _color("combat_name"), WRAP)
            y += _text_height(_name(entry), name_size) + 2
            cards.draw_multiline_string(font, Vector2(x, y + font.get_ascent(detail_size)),
                entry["detail"], HORIZONTAL_ALIGNMENT_LEFT, _text_width(), detail_size, -1,
                _color("combat_detail"), WRAP)
        top += height
