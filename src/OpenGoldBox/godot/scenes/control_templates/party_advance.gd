extends Button

# A party row's Level up button. In the roster's list it stands at the lower
# right of the member's row, on its last line, which the roster ends short of
# it (party_roster.gd); the name above keeps its whole width. Returns whether
# the button lies wholly in view, beside the row's text.
func place_in_roster(index: int) -> bool:
    var list := get_parent() as ItemList
    var rect := list.get_item_rect(index)
    size = get_combined_minimum_size()
    var right := rect.end.x
    var bar := list.get_v_scroll_bar()
    if bar.visible:
        right = minf(right, list.size.x - list.get_theme_stylebox("panel").get_margin(SIDE_RIGHT) - bar.size.x)
    right -= list.get_theme_constant("party_arrow_right_inset", "OpenGoldMetrics")
    var center: float = list.call("last_line_center", index) - bar.value
    position = Vector2(right - size.x, center - size.y / 2)
    set_meta("roster_row", index)
    var text_left: float = list.call("text_left", index)
    var beside_text := position.x >= text_left + list.get_theme_constant("party_arrow_gap", "OpenGoldMetrics")
    return beside_text and position.y >= 0 and position.y + size.y <= list.size.y
