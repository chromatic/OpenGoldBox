extends "quick_save_tests.gd"

const SLOT := "Distinct loadouts"
const BEFORE := "user://expected-loadouts.json"


func observe_member(slot: int, remove := "") -> Dictionary:
    var card: Button = town().get_node("%%PartyList/Rows/Member%d" % slot)
    var panel: Control = town().get_node("InventoryPanel")
    var items: ItemList = panel.get_node("%Items")
    card.emit_signal("inventory_requested")
    await settle()
    require(panel.visible, "Open each character's inventory through the exploration roster")
    if not remove.is_empty():
        var worn: Array = items.get("_rows")
        var index := worn.find_custom(func(item: PackedStringArray) -> bool:
            return item[0].begins_with(remove) and item[2] == "Equipped")
        require(index >= 0, "%s starts equipped on %s" % [remove, card.get_node("Name").text])
        items.select(index)
        items.item_selected.emit(index)
        await press("CampaignTown/InventoryPanel/%Unequip")
    var loadout := {}
    for row: PackedStringArray in items.get("_rows"):
        loadout[row[0]] = row[2]
    require("Equipped" in loadout.values() and "Not equipped" in loadout.values(),
        "The test character has both readied and packed gear")
    await press("CampaignTown/InventoryPanel/%Close")
    var ac: String = card.get_node("ArmorClass").text
    card.emit_signal("opened")
    await settle()
    var sheet: Window = current_scene.get_node("TownSheet")
    require(sheet.visible, "Open the same character's record through the roster")
    var page: Control = sheet.get_node("Sheet")
    var shown: String = page.sheet_text() if page.visible else sheet.get_node("Text").get_parsed_text()
    await press("TownSheet/Close")
    return {"name": card.get_node("Name").text, "items": loadout, "ac": ac, "sheet": shown}


func run_checks() -> void:
    root.gui_embed_subwindows = true
    Engine.time_scale = 8
    change_scene_to_file("res://scenes/startup.tscn")
    await settle()
    if OS.get_cmdline_user_args().has("--verify-equipment-reload"):
        var main: Window = current_scene.get_node("MainMenu")
        for frame in range(300):
            if main.visible:
                break
            await process_frame
        var next: Button = main.get_node("Buttons/Continue")
        require(main.visible and not next.disabled, "Continue offers the named campaign save")
        next.pressed.emit()
        for frame in range(300):
            if current_scene.name == "CharacterCreation":
                break
            await process_frame
        if not town() or not town().visible:
            await press("PartyPanel/ActionRow2/Explore")
        await reach_exploring()
        var before: Array = JSON.parse_string(FileAccess.get_file_as_string(BEFORE))
        for slot in 2:
            var restored := await observe_member(slot)
            require(restored == before[slot],
                "Continue restores member %d's readied gear, spares, AC, and sheet" % (slot + 1))
        print("Equipment reload restored both loadouts")
        quit(0)
        return

    await reach_exploring()
    await reach_saving()
    var first := await observe_member(0, "Chain Mail")
    var second := await observe_member(1, "Shield")
    require(first["items"] != second["items"] and first["ac"] != second["ac"], "Save two distinct loadouts")
    var expected := FileAccess.open(BEFORE, FileAccess.WRITE)
    expected.store_string(JSON.stringify([first, second]))
    expected.close()

    await open_menu()
    await press("GameMenu/Menu/Save")
    var dialog: Window = current_scene.get_node("SaveSlots")
    dialog.get_node("Name").text = SLOT
    dialog.get_node("Name").text_changed.emit(SLOT)
    await press("SaveSlots/Action")
    var save_path := "user://saves/" + SLOT.to_utf8_buffer().hex_encode() + ".ogs"
    require(not dialog.visible and await SAVE_COMPLETION.wait_for_write(self, save_path),
        "Save game writes the campaign")
    print("Saved two distinct loadouts")
    quit(0)
