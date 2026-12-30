extends Control


# Godot's default tooltip does not wrap long text.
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
