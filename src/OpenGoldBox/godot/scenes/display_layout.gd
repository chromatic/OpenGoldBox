extends Node

signal text_size_changing
signal text_size_changed(percent: int)

const MIN_TEXT := 16
var percent := 100
var authored: Theme = preload("res://themes/opengold.tres")
var active: Theme
var _distance_field_font: FontFile


func _ready() -> void:
    # Made here, after ApplicationLifecycle has given the font its symbol fallback.
    _distance_field_font = _make_distance_field_font()
    percent = GameLifecycle.text_size_percent()
    _apply()


static func _make_distance_field_font() -> FontFile:
    var font := ThemeDB.fallback_font.duplicate() as FontFile
    font.multichannel_signed_distance_field = true
    return font


func set_text_size(value: int) -> bool:
    if not GameLifecycle.save_text_size(value):
        return false
    text_size_changing.emit()
    percent = value
    _apply()
    text_size_changed.emit(percent)
    return true


# Theme sizes are logical pixels on the reference canvas. The window scales
# the whole surface uniformly, including controls, text, and pointer input.
func _apply() -> void:
    var next: Theme = authored.duplicate()
    # Distance-field glyphs stay readable at fractional window scales. Keep
    # one font across window sizes so line wrapping does not change.
    next.default_font = _distance_field_font
    next.default_font_size = _size(18)
    for type in authored.get_font_size_type_list():
        for key in authored.get_font_size_list(type):
            var reference := authored.get_font_size(key, type)
            # This native roster status font fits long localized conditions.
            var minimum := reference if type == &"PartyStatus" else MIN_TEXT
            next.set_font_size(key, type, _size(reference, minimum))
    for key in authored.get_constant_list("OpenGoldMetrics"):
        if key.ends_with("_font_size") or key == "tour_solar_name_size":
            next.set_constant(key, "OpenGoldMetrics",
                _size(authored.get_constant(key, "OpenGoldMetrics")))
    active = next
    get_tree().root.theme = active


func _size(reference: int, minimum := MIN_TEXT) -> int:
    return roundi(maxi(reference, minimum) * percent / 100.0)
