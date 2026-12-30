extends "res://scenes/wrapped_tooltip.gd"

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
