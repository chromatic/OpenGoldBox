extends "save_fixture.gd"

const INPUT = preload("exploration_test_input.gd")
const SAVE_NAME := "Slums treasure"
var fixture := ""


func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--fixture="):
            fixture = arg.trim_prefix("--fixture=")
    call_deferred("run_checks")


func settle(frames := 8) -> void:
    for frame in frames:
        await process_frame


func town() -> Control:
    return current_scene.get_node("CampaignTown")


func passage() -> String:
    return str(town().get_node("%Dialogue").call("current_passage"))


func click(control: Control, local: Vector2) -> void:
    var at := control.get_global_transform_with_canvas() * local
    for pressed in [true, false]:
        var event := InputEventMouseButton.new()
        event.position = at
        event.global_position = at
        event.button_index = MOUSE_BUTTON_LEFT
        event.pressed = pressed
        control.get_viewport().push_input(event, true)
    await settle()


func press(path: String) -> void:
    var button: Button = current_scene.get_node(path)
    require(not button.disabled and button.is_visible_in_tree(), "Unavailable button: " + path)
    button.pressed.emit()
    await settle()


func enter_room() -> void:
    INPUT.tap(root, KEY_UP)
    for frame in 180:
        var take: Button = town().get_node("%Continue")
        if take.visible and take.text == "Take":
            return
        var options: ItemList = town().get_node("%Choices")
        if take.is_visible_in_tree() and not take.disabled and options.visible:
            for index in options.item_count:
                if options.get_item_text(index) == "Bash":
                    options.select(index)
                    take.pressed.emit()
                    break
        await process_frame
    require(false, "Stepping into the north-west room opens its treasure: " + passage())


func select_item(grid: Tree, name: String) -> void:
    for row in grid.get_root().get_children():
        for column in range(0, grid.columns, 2):
            if row.get_text(column).to_lower().contains(name):
                var area := grid.get_item_area_rect(row, column + 1)
                require(Rect2(Vector2.ZERO, grid.size).has_point(area.get_center()),
                    "The value is clickable: %s within %s" % [area, grid.size])
                await click(grid, area.get_center())
                require(is_instance_valid(row) and grid.get_selected() == row and grid.get_selected_column() == column,
                    "Clicking the value selects the associated item")
                return
    require(false, "The pile contains " + name)


func count(grid: Tree) -> int:
    return grid.call("item_count")


func check_layout(grid: Tree, take: Button) -> void:
    var description := town().get_node("%LootDescription") as RichTextLabel
    require(description != null and description.is_visible_in_tree()
        and description.text.to_lower().contains("treasure room"),
        "The description from the room is visible above the shared grid")
    require(description.size.y >= description.get_content_height(), "The room description fits: %d px in %s"
        % [description.get_content_height(), description.size])
    require(grid.is_visible_in_tree() and grid.get_root().get_child_count() <= 2,
        "The two-item pile uses the shared item and value grid")
    var viewport := root.get_visible_rect()
    require(viewport.encloses(take.get_global_rect()), "Take stays in reach")
    require(not town().get_node("%TakeAll").is_visible_in_tree(),
        "The room keeps its single-item pickup controls")


func check_pairs_fill_width(grid: Tree, pairs: int) -> void:
    require(grid.columns == pairs * 2, "The grid shows %d Item/Value pairs for this pile" % pairs)
    var row := grid.get_root().get_first_child()
    var last := grid.get_item_area_rect(row, grid.columns - 1)
    var edge := grid.size.x - grid.get_theme_stylebox("panel").get_margin(SIDE_RIGHT)
    for child in grid.get_children(true):
        if child is VScrollBar and child.visible:
            edge = child.position.x - grid.get_theme_constant("h_separation")
            break
    require(absf(last.end.x - edge) <= 2.0,
            "The last Value cell reaches the usable right edge (%s): %s in %s" % [edge, last, grid.size])
    if pairs == 2:
        var first_group := grid.get_column_width(0) + grid.get_column_width(1)
        var last_group := grid.get_column_width(2) + grid.get_column_width(3)
        var selection := grid.get_theme_stylebox("selected") as StyleBoxFlat
        var gutter := grid.get_column_width(1) - selection.expand_margin_right
        require(gutter >= 12 and absf(first_group - gutter - last_group) <= 2.0,
                "The two item groups are equal with a visible gutter between them")


func check_layout_after_pickup() -> void:
    var description: RichTextLabel = town().get_node("%LootDescription")
    require(description.is_visible_in_tree() and description.text.to_lower().contains("treasure room"),
        "Pickup feedback leaves the room description readable")


func exploration_rects() -> Dictionary:
    var rects := {}
    for node_name in ["SceneBounds", "MapBounds", "PartyList", "DialogueBounds"]:
        rects[node_name] = town().get_node("%" + node_name).get_global_rect()
    return rects


func require_same_layout(expected: Dictionary) -> void:
    var actual := exploration_rects()
    for node_name in expected:
        require(actual[node_name].is_equal_approx(expected[node_name]),
                "%s keeps its position and size: %s → %s" % [node_name, expected[node_name], actual[node_name]])


func inventory_count(slot: int, name: String, quantity := 0) -> int:
    town().get_node("%PartyList/Rows/Member" + str(slot)).inventory_requested.emit()
    await settle()
    var inventory: Control = town().get_node("InventoryPanel")
    require(inventory.is_visible_in_tree(), "The recipient's inventory opens")
    var matches := 0
    var items: ItemList = inventory.get_node("%Items")
    for index in items.item_count:
        var item: Dictionary = items.get_item_metadata(index)
        if str(item.name).to_lower().contains(name) and (quantity == 0 or item.quantity == quantity):
            matches += 1
    await press("CampaignTown/InventoryPanel/%Close")
    return matches


func run_checks() -> void:
    var path := ProjectSettings.globalize_path("user://saves/" + SAVE_NAME.to_utf8_buffer().hex_encode() + ".ogs")
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    require(DirAccess.copy_absolute(fixture, path) == OK, "The Slums treasure fixture exists")
    root.gui_embed_subwindows = true
    TranslationServer.set_locale("en")
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    await press("Party")
    await load_fixture_slot(SAVE_NAME)
    await press("PartyPanel/ActionRow2/Explore")
    var display := root.get_node("DisplayLayout")
    var baseline := {}
    for percent in [100, 200]:
        require(display.set_text_size(percent), "Set the exploration text size")
        await settle(12)
        baseline[percent] = exploration_rects()
    await enter_room()
    await settle(12)
    require_same_layout(baseline[200])
    var overlay: Control = town().get_node("%LootOverlay")
    require(overlay.is_visible_in_tree(), "Entering the room opens the Loot overlay")

    var grid: Tree = town().get_node("%LootItems")
    var take: Button = town().get_node("%Continue")
    require(grid.is_visible_in_tree() and not town().get_node("%Choices").is_visible_in_tree(),
        "Exploration treasure uses the same grid as post-combat loot")
    require(count(grid) == 2, "The original cache contains a short bow and arrows")
    require(take.tooltip_text.contains("Enter"), "Take advertises Enter")
    for percent in [100, 200]:
        require(display.set_text_size(percent), "Set the loot text size")
        await settle(12)
        check_layout(grid, take)
        check_pairs_fill_width(grid, 2)
        require_same_layout(baseline[percent])
    var overlay_rect := overlay.get_global_rect()
    var grid_rect := grid.get_global_rect()
    grid.call("select_row", 0)
    grid.grab_focus()
    var first: int = grid.call("selected_index")
    INPUT.tap(root, KEY_RIGHT)
    await settle()
    require(grid.call("selected_index") != first, "Right selects the next item across the row")
    for attempt in [[KEY_2, "Inventory is full"], [KEY_3, "Too heavy to carry"]]:
        INPUT.tap(root, attempt[0])
        await settle()
        await select_item(grid, "short")
        await click(take, take.size / 2)
        require(count(grid) == 2, "A refused pickup leaves the pile intact")
        require(passage().contains(attempt[1]), "The reason is visible: " + passage())

    INPUT.tap(root, KEY_1)
    await settle()
    await select_item(grid, "short")
    await click(take, take.size / 2)
    require(count(grid) == 1 and passage().contains("Arden takes"), "Take gives Arden the bow")
    check_pairs_fill_width(grid, 1)
    require(overlay.get_global_rect().is_equal_approx(overlay_rect) and
            grid.get_global_rect().is_equal_approx(grid_rect),
            "Changing from two item pairs to one retains the overlay and list bounds")
    await select_item(grid, "arrow")
    var ammunition := grid.get_selected().get_text(grid.get_selected_column())
    require(ammunition.begins_with("20 ") and ammunition.contains("+1"),
            "The Slums cache offers twenty Arrows +1: " + ammunition)
    INPUT.tap(root, KEY_ENTER)
    await settle()
    require(count(grid) == 0 and passage().contains("Arden takes"), "Enter gives Arden the arrows")
    check_layout_after_pickup()
    require(overlay.get_global_rect().is_equal_approx(overlay_rect) and
            grid.get_global_rect().is_equal_approx(grid_rect),
            "The Loot overlay and item list keep their sizes as the pile becomes empty")
    await press("CampaignTown/%LeaveShop")
    require(not overlay.visible and not town().get_node("%Forward").disabled,
            "Leaving dismisses Loot and resumes exploration")
    require_same_layout(baseline[200])
    require(await inventory_count(0, "short") == 1, "Arden received one bow")
    require(await inventory_count(0, "arrow") == 1 and await inventory_count(0, "+1", 20) == 1,
            "Arden received one bundle of twenty Arrows +1")
    require(await inventory_count(1, "short") == 0 and await inventory_count(2, "short") == 0,
        "The attempts left both refused recipients' packs unchanged")
    print("Slums treasure checks passed")
    quit(0)
