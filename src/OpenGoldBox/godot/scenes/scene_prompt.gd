extends PanelContainer

# A line across the foot of the 3D view's picture, such as the close-up's
# "Click or press any key to continue". It wraps within the picture and grows upward,
# so it is whole at every text size.
var _picture := Rect2()


func _ready() -> void:
    minimum_size_changed.connect(_settle)


func show_on(picture: Rect2) -> void:
    _picture = picture
    show()
    _settle()


func _settle() -> void:
    if not visible or not _picture.has_area():
        return
    # The width first: the wrapped text's height depends on it.
    size.x = _picture.size.x
    size = Vector2(_picture.size.x, get_combined_minimum_size().y)
    position = Vector2(_picture.position.x, _picture.end.y - size.y)
