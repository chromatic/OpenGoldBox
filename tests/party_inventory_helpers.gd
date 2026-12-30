extends RefCounted

# Exercise the actual roster entry point and inspect the modal's item list.
static func open(scene: Node) -> Window:
    scene.get_node("PartyPanel/InventoryAction").pressed.emit()
    return scene.get_node("PartyPanel/InventoryModal")


static func items(dialog: Window) -> ItemList:
    return dialog.get_node("Panel/%Items")


static func rows(dialog: Window) -> Array:
    var result := []
    var list := items(dialog)
    for row in list.item_count:
        var line: Dictionary = list.get_item_metadata(row)
        var prefix: String = line.status + " / " if line.readied else ""
        result.append(prefix + line.name)
    return result


static func read(scene: Node) -> Array:
    var dialog := open(scene)
    var result := rows(dialog)
    dialog.close()
    return result


static func sort_button(list: ItemList, field: String) -> Button:
    return list.get_parent().get_node("ColumnTitles/Sort_" + field)


static func click_sort(list: ItemList, field: String, keyboard := false) -> void:
    var button := sort_button(list, field)
    if keyboard:
        button.grab_focus()
        preload("exploration_test_input.gd").tap(button.get_viewport(), KEY_SPACE)
    else:
        var at := button.get_global_transform_with_canvas() * (button.size / 2.0)
        var viewport := button.get_viewport()
        var main := button.get_tree().root
        if viewport != main and viewport is Window and main.gui_embed_subwindows:
            at += Vector2(viewport.position)
            viewport = main
        var motion := InputEventMouseMotion.new()
        motion.position = at
        motion.global_position = at
        viewport.push_input(motion, true)
        await button.get_tree().process_frame
        for down in [true, false]:
            var event := InputEventMouseButton.new()
            event.button_index = MOUSE_BUTTON_LEFT
            event.button_mask = MOUSE_BUTTON_MASK_LEFT if down else 0
            event.position = at
            event.global_position = at
            event.pressed = down
            viewport.push_input(event, true)
    await button.get_tree().process_frame


static func column_values(list: ItemList, field: String) -> Array:
    var values := []
    for row in list.item_count:
        var entry: Dictionary = list.get_item_metadata(row)
        values.append(entry.get(field, -1))
    return values


static func check_sort(list: ItemList, check: Callable, test_numeric_order := false, keyboard := false) -> void:
    var item_button := sort_button(list, "name")
    var names := column_values(list, "name")
    var alphabetized := names.duplicate()
    alphabetized.sort_custom(func(a: String, b: String) -> bool: return a.naturalnocasecmp_to(b) < 0)
    check.call(names.size() > 1 and names == alphabetized and item_button.button_pressed and item_button.text == "↑",
        "The inventory opens in Item ascending order with its control active")
    list.select(0)
    var retained: int = list.selected_entry().id
    await click_sort(list, "name", keyboard)
    alphabetized.reverse()
    check.call(item_button.text == "↓" and column_values(list, "name") == alphabetized and
        list.selected_entry().id == retained and list.get_selected_items()[0] != 0,
        "Activating Item reverses its order and retains selection: %s %s %s" %
        [item_button.text, column_values(list, "name"), list.get_selected_items()])
    await click_sort(list, "name", keyboard)
    for column in [["value", "value_amount"], ["status", "readied"], ["weight", "weight_amount"]]:
        var field: String = column[0]
        var data: String = column[1]
        var button := sort_button(list, field)
        var ascending := column_values(list, data)
        if field == "status":
            ascending.sort_custom(func(a, b): return int(a) < int(b))
        else:
            ascending.sort()
        if test_numeric_order and field != "status":
            var lexical := ascending.duplicate()
            lexical.sort_custom(func(a, b): return str(a) < str(b))
            check.call(ascending != lexical, "The fixture distinguishes numeric and text order for %s: %s" % [field, ascending])
        if field == "status":
            check.call(true in ascending and false in ascending, "The fixture has equipped and packed gear")
        await click_sort(list, field, keyboard)
        check.call(button.button_pressed and button.text == "↑" and not item_button.button_pressed and
            column_values(list, data) == ascending and list.selected_entry().id == retained,
            "Switching to " + field + " sorts ascending and preserves the selected item")
        await click_sort(list, field, keyboard)
        ascending.reverse()
        check.call(button.text == "↓" and column_values(list, data) == ascending and
            list.selected_entry().id == retained, "Activating " + field + " again reverses its order")
