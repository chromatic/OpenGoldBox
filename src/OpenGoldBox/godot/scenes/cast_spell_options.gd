extends OptionButton

const TOOLTIP_TEXT := preload("res://scenes/tooltip_text.gd")


func set_spell_tooltip(row: int, description: String) -> void:
    var popup := get_popup()
    var font := popup.get_theme_font("font", "TooltipLabel")
    var size := popup.get_theme_font_size("font_size", "TooltipLabel")
    var width := get_tree().root.get_visible_rect().size.x * 0.5 - 20.0
    popup.set_item_tooltip(row, TOOLTIP_TEXT.wrap(description, font, size, width))
