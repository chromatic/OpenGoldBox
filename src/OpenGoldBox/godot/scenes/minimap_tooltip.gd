extends Control

@onready var _view := get_parent()


func _ready() -> void:
    while _view and not _view.has_method("tour_visuals"):
        _view = _view.get_parent()


func _get_tooltip(at_position: Vector2) -> String:
    if not _view:
        return ""
    var data: Dictionary = _view.tour_visuals()
    if not data.has("landmarks"):
        return ""
    var columns: int = data["columns"]
    var rows: int = data["rows"]
    var cell := minf(size.x / columns, size.y / rows)
    if cell <= 0.0:
        return ""
    var tile := Vector2i(floori(at_position.x / cell), floori(at_position.y / cell))
    if not Rect2i(0, 0, columns, rows).has_point(tile):
        return ""
    var landmark: Dictionary = data["landmarks"].get(tile.y * columns + tile.x, {})
    if landmark.is_empty():
        return ""
    return landmark["tooltip"]


# Godot's own tooltip never wraps, and the halls' list of classes is long.
func _make_custom_tooltip(for_text: String) -> Object:
    var label := Label.new()
    label.theme_type_variation = &"TooltipLabel"
    # The words are translated already.
    label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
    label.text = for_text
    var widest := get_viewport_rect().size.x / 2
    var font := get_theme_font("font", "TooltipLabel")
    var font_size := get_theme_font_size("font_size", "TooltipLabel")
    if font.get_multiline_string_size(for_text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x > widest:
        label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
        label.custom_minimum_size.x = widest
    return label
