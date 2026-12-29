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


func select_item(list: ItemList, name: String) -> void:
    for index in list.item_count:
        if list.get_item_text(index).to_lower().contains(name):
            await click(list, list.get_item_rect(index).get_center())
            require(list.is_selected(index), "The player selected " + name)
            return
    require(false, "The pile contains " + name)


func inventory_count(slot: int, name: String) -> int:
    town().get_node("%PartyList/Rows/Member" + str(slot)).inventory_requested.emit()
    await settle()
    var inventory: Control = town().get_node("InventoryPanel")
    require(inventory.is_visible_in_tree(), "The recipient's inventory opens")
    var matches := 0
    for row in inventory.get_node("%Items").get("_rows"):
        if str(row[0]).to_lower().contains(name):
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
    await enter_room()

    var list: ItemList = town().get_node("%Choices")
    var take: Button = town().get_node("%Continue")
    require(list.item_count == 2, "The original cache contains a short bow and arrows")
    require(take.tooltip_text.contains("Enter"), "Take advertises Enter")
    for attempt in [[KEY_2, "Inventory is full"], [KEY_3, "Too heavy to carry"]]:
        INPUT.tap(root, attempt[0])
        await settle()
        await select_item(list, "short")
        await click(take, take.size / 2)
        require(list.item_count == 2, "A refused pickup leaves the pile intact")
        require(passage().contains(attempt[1]), "The reason is visible: " + passage())

    INPUT.tap(root, KEY_1)
    await settle()
    await select_item(list, "short")
    await click(take, take.size / 2)
    require(list.item_count == 1 and passage().contains("Arden takes"), "Take gives Arden the bow")
    await select_item(list, "arrow")
    INPUT.tap(root, KEY_ENTER)
    await settle()
    require(list.item_count == 0 and passage().contains("Arden takes"), "Enter gives Arden the arrows")
    await press("CampaignTown/%LeaveShop")
    require(not town().get_node("%Forward").disabled, "Leaving resumes the room's script and exploration")
    require(await inventory_count(0, "short") == 1, "Arden received one bow")
    require(await inventory_count(0, "arrow") == 1, "Arden received the arrows")
    require(await inventory_count(1, "short") == 0 and await inventory_count(2, "short") == 0,
        "The attempts left both refused recipients' packs unchanged")
    print("Slums treasure checks passed")
    quit(0)
