extends "slums_take_all_tests.gd"


func select_filter(filter: OptionButton, index: int) -> void:
    filter.select(index)
    filter.item_selected.emit(index)
    await settle()


func loot_names(loot: Tree) -> Array[String]:
    var names: Array[String] = []
    for row in loot.get_root().get_children():
        for column in range(0, loot.columns, 2):
            var item := row.get_text(column)
            if not item.is_empty():
                names.append(item)
    return names


func run() -> void:
    root.size = Vector2i(1920, 1080)
    if not await prepare_fight():
        return
    var take: Button = town().get_node("%Continue")
    var take_all_button: Button = town().get_node("%TakeAll")
    var filter := town().get_node_or_null("%LootFilter") as OptionButton
    if not require(filter != null and filter.is_visible_in_tree(),
                   "A filter is available in the fixed Loot footer"):
        return
    if not require(filter.get_parent() == take.get_parent() and
                   filter.get_index() == take.get_index() + 1,
                   "The filter sits immediately after Take"):
        return
    var labels: Array[String] = []
    for index in range(filter.item_count):
        labels.append(filter.get_item_text(index))
    if not require(filter.selected == 0 and labels == ["All Items", "Gold, Gems and Jewelry",
                   "Identified Magic", "Unidentified Magic", "Armor", "Weapons"],
                   "Loot starts on All Items and offers each category"):
        return
    var tooltip := take_all_button.get_theme_stylebox("panel", "TooltipPanel") as StyleBoxFlat
    var tooltip_text := take_all_button.get_theme_color("font_color", "TooltipLabel")
    if not require(tooltip != null and is_equal_approx(tooltip.bg_color.a, 0.9) and
                   is_equal_approx(tooltip_text.a, 1.0) and
                   take_all_button.get_tooltip().contains("matching the current filter"),
                   "Loot tooltips have a translucent background, opaque text, and explain Take All"):
        return

    var loot: Tree = town().get_node("%LootItems")
    await select_filter(filter, 3)
    var unidentified := loot_names(loot)
    if not require(unidentified.has("Broad Sword (unidentified magic)"),
                   "The magic filter includes the unidentified broad sword"):
        return
    await select_filter(filter, 5)
    var weapons := loot_names(loot)
    var alphabetical := weapons.duplicate()
    alphabetical.sort_custom(func(a: String, b: String) -> bool: return a.naturalnocasecmp_to(b) < 0)
    if not require(loot.columns == 8 and weapons == alphabetical and
                   weapons.has("Broad Sword (unidentified magic)") and
                   not weapons.has("Gold pieces") and not weapons.has("Leather Armor"),
                   "The four-column grid keeps matching weapons alphabetical, including magic weapons"):
        return

    var footer := filter.get_global_rect()
    var rows := loot.get_root()
    var last := rows.get_child(rows.get_child_count() - 1)
    var last_cell := loot.get_item_area_rect(last, 0)
    if not require(last_cell.position.y >= loot.size.y,
                   "More matching weapons are below the visible rows"):
        return
    loot.scroll_to_item(last)
    await settle()
    if not require(filter.get_global_rect().is_equal_approx(footer),
                   "The filter stays in place while the loot list scrolls"):
        return
    loot.scroll_to_item(loot.get_root().get_first_child())
    if not await take_all():
        return
    await select_filter(filter, 0)
    var remaining := loot_names(loot)
    if not require(remaining.has("Gold pieces") and remaining.has("Leather Armor") and
                   not remaining.has("Short Bow") and not remaining.has("Broad Sword (unidentified magic)"),
                   "Taking all weapons includes off-screen weapons and leaves nonmatching loot"):
        return

    await select_filter(filter, 1)
    if not require(loot_names(loot) == ["Gold pieces"],
                   "The valuables filter still offers the gold"):
        return
    take.pressed.emit()
    await settle()
    await select_filter(filter, 0)
    if not require(not loot_names(loot).has("Gold pieces") and loot_names(loot).has("Leather Armor"),
                   "Take collects the gold at its original index in the filtered pile"):
        return

    root.size = Vector2i(1120, 800)
    var display := root.get_node("DisplayLayout")
    display.set_text_size(200)
    await select_filter(filter, 1)
    if not require(root.get_visible_rect().encloses(filter.get_global_rect()) and
                   take.get_global_rect().end.x <= filter.get_global_rect().position.x and
                   take_all_button.disabled,
                   "The compact footer keeps the empty filter accessible and disables Take All"):
        return
    for action: Control in [take_all_button, town().get_node("%LootEligibleOnly")]:
        var explanation := action.get_tooltip()
        var label := action.call("_make_custom_tooltip", explanation) as Label
        var wrapped := label.text == explanation and label.autowrap_mode == TextServer.AUTOWRAP_WORD_SMART
        var tip_width := label.custom_minimum_size.x + tooltip.get_minimum_size().x
        label.free()
        if not require(wrapped and tip_width <= root.get_visible_rect().size.x,
                       "The tooltip wraps its full explanation inside the compact window (%d px)" % tip_width):
            return
    print("Loot filter passed")
    quit(0)
