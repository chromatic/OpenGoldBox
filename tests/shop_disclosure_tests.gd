extends "save_fixture.gd"

const INPUT := preload("exploration_test_input.gd")

# Original-data integration: OPENGOLD_GAME_DIR must point at the installed game the
# fixture was written for. The fixture is a created party outside the New Phlan
# jeweler at (8,10) (OPENGOLD_SHOP_FIXTURE from opengold_expedition_tests). The
# item's tooltip must say who cannot use it, while the shared stock list shows
# the item's name and price.
const SLOT = "Shop disclosure fixture"
var fixture := ""

func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--shop-fixture="): fixture = arg.trim_prefix("--shop-fixture=")
    call_deferred("run_checks")

func slot_path(slot: String) -> String:
    return ProjectSettings.globalize_path("user://saves/" + slot.to_utf8_buffer().hex_encode() + ".ogs")

func settle() -> void:
    for frame in range(5): await process_frame

func press(path: String) -> void:
    var b: Button = current_scene.get_node(path)
    require(not b.disabled, "Disabled control: " + path)
    b.pressed.emit(); await settle()

func town() -> Control:
    return current_scene.get_node("CampaignTown")

func label(name: String) -> String:
    return town().get_node("%" + name).text

func open_shop() -> void:
    await press("CampaignTown/%Forward")
    for prompt in range(40):
        if town().get_node("%LeaveShop").visible: return
        var choices: ItemList = town().get_node("%Choices")
        # As the native route does: accept the shopkeeper's offer, otherwise take the last choice.
        var selection := 0 if str(town().get_node("%Dialogue").call("current_passage")).contains("SHOP") else choices.item_count - 1
        if choices.item_count: choices.select(selection)
        await press("CampaignTown/%Continue")
    require(false, "The jeweler's shop opens")

func click(control: Control) -> void:
    for pressed in [true, false]:
        var event := InputEventMouseButton.new()
        event.button_index = MOUSE_BUTTON_LEFT
        event.position = control.get_global_rect().get_center()
        event.global_position = event.position
        event.pressed = pressed
        root.push_input(event, true)
    await settle()

func check_shopper_record(stock: ItemList) -> void:
    var display := root.get_node("DisplayLayout")
    var original_size := root.size
    var original_text_size: int = display.percent
    var buyer: Button = town().get_node("%PartyList/Rows/Member1")
    var sheet: Window = current_scene.get_node("TownSheet")
    var wealth := label("MapGold")
    var shop := label("Coordinates")
    for view in [[Vector2i(1920, 1080), 100], [Vector2i(1120, 800), 200]]:
        root.size = view[0]
        require(display.set_text_size(view[1]), "Set the text size for the shop Record check")
        await settle()
        await click(buyer)
        require(buyer.theme_type_variation == &"SelectedMemberRow" and not sheet.visible,
            "Left-click changes the shopper and keeps the shop open")
        var row := stock.item_count - 1
        stock.select(row)
        stock.ensure_current_is_visible()
        stock.grab_focus()
        await settle()
        var scroll := stock.get_v_scroll_bar().value
        require(view[1] != 200 or scroll > 0.0, "The enlarged shop test scrolls to the selected stock")
        var item := stock.get_item_text(row)
        INPUT.tap(root, KEY_V)
        await settle()
        require(sheet.visible and sheet.get_node("Text").get_parsed_text().begins_with(buyer.accessibility_name),
            "V opens the selected shopper's Character Record with focus on stock")
        await press("TownSheet/Close")
        require(stock.has_focus(), "Closing the record from V returns focus to the stock list")
        var record := town().get_node_or_null("%ShopRecord") as Button
        require(record != null and record.is_visible_in_tree() and not record.disabled and
            root.get_visible_rect().grow(1).encloses(record.get_global_rect()) and
            record.get_index() > town().get_node("%Continue").get_index() and "V" in record.tooltip_text,
            "The fixed shop footer includes Record and its V tooltip at %d%% text (%s in %s)" %
                [view[1], record.get_global_rect() if record else Rect2(), root.get_visible_rect()])
        await click(record)
        require(sheet.visible and sheet.get_node("Text").get_parsed_text().begins_with(buyer.accessibility_name),
            "Clicking Record opens the same shopper")
        await press("TownSheet/Close")
        require(record.has_focus() and stock.get_selected_items() == PackedInt32Array([row]) and
            is_equal_approx(stock.get_v_scroll_bar().value, scroll) and stock.get_item_text(row) == item and
            buyer.theme_type_variation == &"SelectedMemberRow" and label("Coordinates") == shop and
            label("MapGold") == wealth, "Closing Record restores the shop and makes no purchase or sale")
    root.size = original_size
    display.set_text_size(original_text_size)
    await settle()

func check_admin_purchase(stock: ItemList) -> void:
    var amount_in := RegEx.create_from_string(r"([0-9][0-9,]*)")
    var before := int(amount_in.search(label("MapGold")).get_string(1).replace(",", ""))
    for code in [KEY_ASCIITILDE, KEY_3, KEY_X, KEY_Q]:
        INPUT.tap(root, code)
    await settle()
    var panel: Window = current_scene.get_node("AdminPanel")
    require(panel != null and panel.visible, "The test shortcut also works while the store is open")
    panel.get_node("Body/Rows/Gold/Amount").text = "1000"
    await press("AdminPanel/Body/Rows/Gold/AddGold")
    await press("AdminPanel/Body/Rows/Actions/Close")
    var credited := int(amount_in.search(label("MapGold")).get_string(1).replace(",", ""))
    require(credited == before + 1000, "The shop immediately sees the gold credit")
    stock.select(0)
    stock.item_selected.emit(0)
    await press("CampaignTown/%Continue")
    var after := int(amount_in.search(label("MapGold")).get_string(1).replace(",", ""))
    require(after < credited, "The ordinary shop buys the selected item with shared gold")


func run_checks() -> void:
    require(not fixture.is_empty(), "--shop-fixture required")
    var path := slot_path(SLOT)
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    for suffix in ["", ".bak"]:
        originals[path + suffix] = FileAccess.get_file_as_bytes(path + suffix) if FileAccess.file_exists(path + suffix) else null
    var f := FileAccess.open(path, FileAccess.WRITE); f.store_buffer(FileAccess.get_file_as_bytes(fixture)); f.close()
    root.gui_embed_subwindows = true
    for locale in ["en", "es"]:
        TranslationServer.set_locale(locale)
        change_scene_to_file("res://scenes/character_creation.tscn"); await settle()
        await press("Party")
        await press("PartyPanel/Load"); await open_slot(SLOT)
        await press("PartyPanel/ActionRow2/Explore")
        require(label("Coordinates").contains(" 9, 10 "), "The party stands outside the jeweler")
        await open_shop()
        var stock: ItemList = town().get_node("%Choices")
        if locale == "en":
            await check_shopper_record(stock)
            if OS.get_cmdline_user_args().has("--check-admin-credit"):
                await check_admin_purchase(stock)
        var marker := "is not usable by" if locale == "en" else "no puede usar este objeto"
        require(stock.item_count == 11, "The jeweler lists its eleven original items")
        require(stock.max_columns == 3, "The jeweler uses the shared three-column stock list")
        for i in range(stock.item_count):
            require(stock.get_item_text(i).count(" / ") == 1, "Jewelry shows its name and price: " + stock.get_item_text(i))
            stock.select(i)
            stock.item_selected.emit(i)
            await settle()
            require(stock.get_item_tooltip(i).split("\n")[-1].contains(marker),
                "Jewelry's tooltip ends with the translated buyer warning")
    restore_files()
    print("Shop disclosure checks passed")
    quit(0)
