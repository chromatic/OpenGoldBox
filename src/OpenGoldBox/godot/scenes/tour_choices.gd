extends "res://scenes/tour_inventory_rows.gd"


func _make_custom_tooltip(for_text: String) -> Object:
    for row in item_count:
        var note: Variant = get_item_metadata(row)
        if note is String and not note.is_empty() and get_item_tooltip(row) == for_text:
            var contents := VBoxContainer.new()
            contents.add_theme_constant_override("separation", 0)
            contents.add_child(_tooltip_label(for_text.trim_suffix("\n" + note)))
            var warning := _tooltip_label(note)
            warning.add_theme_color_override("font_color",
                get_theme_color("shop_item_unusable", "OpenGoldPalette"))
            contents.add_child(warning)
            return contents
    return null


func _tooltip_label(text: String) -> Label:
    var label := Label.new()
    label.theme_type_variation = &"TooltipLabel"
    label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
    label.text = text
    var width := get_viewport_rect().size.x / 2
    var font := get_theme_font("font", "TooltipLabel")
    var font_size := get_theme_font_size("font_size", "TooltipLabel")
    if font.get_multiline_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x > width:
        label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
        label.custom_minimum_size.x = width
    return label
