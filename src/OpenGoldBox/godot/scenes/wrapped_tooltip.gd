extends Control

const TOOLTIP_TEXT := preload("res://scenes/tooltip_text.gd")

@export var measure_full_window := false
@export var use_label_text := false


func _get_tooltip(_at_position: Vector2) -> String:
    return str(get("text")) if use_label_text else tooltip_text


# Godot's default tooltip does not wrap long text.
func _make_custom_tooltip(for_text: String) -> Object:
    var label := Label.new()
    label.theme_type_variation = &"TooltipLabel"
    # The words are translated already.
    label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
    label.text = for_text
    var font := get_theme_font("font", "TooltipLabel")
    var font_size := get_theme_font_size("font_size", "TooltipLabel")
    if measure_full_window:
        var width := get_tree().root.get_visible_rect().size.x * 0.5 - 20.0
        label.text = TOOLTIP_TEXT.wrap(for_text, font, font_size, width)
        return label
    var widest := get_viewport_rect().size.x * 0.5
    if font.get_multiline_string_size(for_text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x > widest:
        label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
        label.custom_minimum_size.x = widest
    return label
