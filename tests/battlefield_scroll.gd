extends Object

# The battlefield stays where the player leaves it, so a check scrolls to the
# square it looks at, as a player would.


static func show_cell(combat: Control, cell: Vector2) -> void:
    var scroll: ScrollContainer = combat.get_node("BattlefieldScroll")
    var corner: Vector2 = (cell + Vector2(0.5, 0.5)) * combat.cell_pixels() - scroll.size * 0.5
    scroll.scroll_horizontal = roundi(corner.x)
    scroll.scroll_vertical = roundi(corner.y)
