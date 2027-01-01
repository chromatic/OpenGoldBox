extends SceneTree

const INVENTORY := preload("party_inventory_helpers.gd")

func _initialize() -> void:
    call_deferred("run_checks")


func require(ok: bool, message: String) -> void:
    if not ok:
        push_error(message)
        quit(1)
        assert(ok, message)


func settle() -> void:
    for frame in 6:
        await process_frame


func key(code: Key) -> void:
    for down in [true, false]:
        var event := InputEventKey.new()
        event.keycode = code
        event.physical_keycode = code
        event.pressed = down
        Input.parse_input_event(event)
        await process_frame
    await settle()


func click_row(dialog: Window, items: ItemList, row: int) -> void:
    items.select(row)
    items.ensure_current_is_visible()
    await settle()
    var local := items.get_item_rect(row).get_center() - Vector2(0, items.get_v_scroll_bar().value)
    for down in [true, false]:
        var event := InputEventMouseButton.new()
        event.position = items.get_global_transform_with_canvas() * local
        event.global_position = event.position
        event.button_mask = MOUSE_BUTTON_MASK_LEFT if down else 0
        event.button_index = MOUSE_BUTTON_LEFT
        event.pressed = down
        dialog.push_input(event, true)
    await settle()


func run_checks() -> void:
    root.size = Vector2i(1920, 1080)
    root.gui_embed_subwindows = true
    root.get_node("DisplayLayout").set_text_size(200)
    var host := Control.new()
    root.add_child(host)
    host.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
    var dialog := preload("res://scenes/party_inventory.tscn").instantiate() as Window
    host.add_child(dialog)
    var requested: Array[int] = []
    dialog.equipment_requested.connect(func(id: int): requested.append(id))
    var records: Array = []
    for index in range(24):
        records.append({
            "id": index + 1,
            "name": "Arming sword" if index == 0 else "Dagger " + str(index),
            "status": "Weapon" if index == 0 else "Carried",
            "value": "15 gp" if index == 0 else "2 gp",
            "weight": "3 lb" if index == 0 else "1 lb",
            "readied": index == 0,
            "reason": "This character cannot equip that item" if index == 2 else "",
        })
    records[23].name = "Unusually long magic item name with several words and a rule-specific qualifier"
    dialog.show_inventory(1, "Bartholomew Ironhand of Phlan · Inventory", records, {})
    dialog.open_inventory()
    await settle()

    var items: ItemList = dialog.get_node("Panel/%Items")
    var action: Button = dialog.get_node("Panel/%Equip")
    var close_button: Button = dialog.get_node("Panel/%Close")
    require(items.has_focus() and action.text == "Unequip selected" and items.selected_entry().id == 1,
        "The item list has focus, and the equipped item offers Unequip")
    require(items.column_headings() == PackedStringArray(["Item", "Value", "Equipped", "Weight"])
        and items.get("_rows")[0][3] == "3 lb",
        "The inventory renderer shows Item, Value, Equipped and Weight")
    await INVENTORY.click_sort(items, "name")
    require(INVENTORY.sort_button(items, "name").text == "↓" and items.selected_entry().id == 1,
        "Clicking the modal header at 200 percent reverses the order and retains the item: %s, %s" %
            [INVENTORY.sort_button(items, "name").text, dialog.gui_get_hovered_control()])
    await INVENTORY.click_sort(items, "name")
    items.grab_focus()
    dialog.set_inventory_columns([&"weight", &"name"])
    await settle()
    require(items.column_headings() == PackedStringArray(["Item", "Weight"])
        and items.selected_entry().id == 1 and items.get("_rows")[0][1] == "3 lb"
        and not dialog.get_node("Panel/%ColumnTitles/Sort_value").visible
        and not dialog.get_node("Panel/%ColumnTitles/Sort_status").visible,
        "Omitting columns retains the item and aligns the remaining headers and cells")
    dialog.set_inventory_columns([&"name", &"value", &"status", &"weight"])
    await settle()
    var first_row_height := items.get_item_rect(0).size.y
    require(first_row_height > 0 and items.size.y >= first_row_height * 4,
        "At 200% text size the inventory displays several rows below the heading")
    require(Rect2(Vector2.ZERO, Vector2(dialog.size)).encloses(action.get_global_rect())
        and Rect2(Vector2.ZERO, Vector2(dialog.size)).encloses(close_button.get_global_rect()),
        "The actions remain reachable inside the modal")
    var fixed := action.global_position
    var close_position := close_button.global_position
    await key(KEY_DOWN)
    require(items.selected_entry().id == 2 and action.text == "Equip selected" and requested.is_empty(),
        "Down selects a carried item without applying it")
    require(action.global_position == fixed and close_button.global_position == close_position,
        "Changing the contextual label leaves the header actions fixed")
    await key(KEY_DOWN)
    require(items.selected_entry().id == 3 and action.disabled
        and not action.tooltip_text.is_empty(), "An ineligible item explains why Equip is disabled")
    await key(KEY_UP)
    require(not action.disabled, "Up selects an equippable item")
    require(action.shortcut != null and action.tooltip_text.get_slice("\n", 0) == "Key: E",
        "Equip advertises its shortcut when the item list has focus")
    for down in [true, false]:
        var shortcut := action.shortcut.events[0].duplicate() as InputEventKey
        shortcut.pressed = down
        dialog.push_input(shortcut, true)
    require(requested == [2], "The Equip shortcut applies only to the selected item")
    records[1].readied = true
    dialog.show_inventory(1, "Bartholomew Ironhand of Phlan · Inventory", records, {})
    await settle()
    require(items.selected_entry().id == 2 and action.text == "Unequip selected",
        "Refreshing the inventory retains the item and updates its action")
    await click_row(dialog, items, 0)
    require(items.selected_entry().id == 1 and requested == [2],
        "A mouse click selects a row without applying it")
    items.grab_focus()
    for index in range(23):
        await key(KEY_DOWN)
    require(items.selected_entry().id == 24 and items.get_v_scroll_bar().value > 0,
        "Arrow keys scroll a long list to the selected row")
    require(items.get_item_rect(23).size.y > items.get_item_rect(0).size.y,
        "A long item name wraps inside its column")
    require(action.global_position == fixed and close_button.global_position == close_position,
        "Scrolling and changing the selected item leave the header actions fixed")
    await key(KEY_ESCAPE)
    require(not dialog.visible, "Escape closes the inventory")
    var actions: Array[Array] = []
    dialog.combat_action_requested.connect(func(member: int, item: int, action_index: int):
        actions.append([member, item, action_index]))
    records[0].ready_command = 4
    records[1].uses = [{"index": 7, "label": "Potion of Healing"}]
    dialog.show_inventory(2, "Combat Inventory", records, {}, true)
    dialog.open_inventory()
    await settle()
    require(not action.disabled and dialog.get_node("Panel/%UseItem").disabled,
        "A readied weapon offers Unequip and has no Use action")
    action.pressed.emit()
    await key(KEY_DOWN)
    require(action.disabled and not dialog.get_node("Panel/%UseItem").disabled,
        "A consumable offers Use independently of readying")
    dialog.get_node("Panel/%UseItem").pressed.emit()
    require(actions == [[2, 1, 4], [2, 2, 7]] and requested == [2],
        "Combat actions identify the exact member, item and command")
    dialog.call("close")
    print("Party inventory modal checks passed")
    quit()
