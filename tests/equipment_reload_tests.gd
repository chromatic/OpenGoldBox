extends "quick_save_tests.gd"

const SLOT := "Distinct loadouts"
const BEFORE := "user://expected-loadouts.json"


func inventory_state(items: ItemList) -> Dictionary:
    var worn := {}
    for row: PackedStringArray in items.get("_rows"):
        worn[row[0]] = row[2]
    return worn


func select_item(items: ItemList, name_start: String) -> String:
    var rows: Array = items.get("_rows")
    var row := rows.find_custom(func(item: PackedStringArray) -> bool: return item[0].begins_with(name_start))
    require(row >= 0, "Select the carried " + name_start)
    items.select(row)
    items.item_selected.emit(row)
    await settle()
    return rows[row][0]


func observe_member(slot: int, change := "", expected := {}) -> Dictionary:
    var card: Button = town().get_node("%%PartyList/Rows/Member%d" % slot)
    var panel: Control = town().get_node("InventoryPanel")
    var items: ItemList = panel.get_node("%Items")
    card.emit_signal("inventory_requested")
    await settle()
    require(panel.visible, "Open each character's inventory through the exploration roster")
    for control in ["SaveSet1", "LoadSet1", "SaveSet2", "LoadSet2"]:
        var button: Button = panel.get_node_or_null("%" + control)
        require(button != null and button.visible, "The character inventory offers " + control)
    var set_one := inventory_state(items)
    var set_two := set_one
    const CONTROL := "CampaignTown/InventoryPanel/%"
    if not change.is_empty():
        await press(CONTROL + "LoadSet1")
        require("not been saved" in panel.get_node("%Status").text,
            "The selected character starts with independent, empty slots")
        await press(CONTROL + "SaveSet1")
        var changed := await select_item(items, change)
        await press(CONTROL + ("Unequip" if set_one[changed] == "Equipped" else "Equip"))
        set_two = inventory_state(items)
        require(set_two[changed] != set_one[changed], "Set 2 changes " + changed)
        await press(CONTROL + "SaveSet2")
        await press(CONTROL + "LoadSet1")
        require(inventory_state(items) == set_one, "Load Set 1 restores that exact equipment")
        await press(CONTROL + "LoadSet1")
        require(inventory_state(items) == set_one, "Load Set 1 can be repeated")
        await press(CONTROL + "LoadSet2")
        require(inventory_state(items) == set_two, "Load Set 2 restores the alternate equipment")
    else:
        require(set_two == expected["items"], "The campaign restores the most recently equipped set")
        await press(CONTROL + "LoadSet1")
        set_one = inventory_state(items)
        require(set_one == expected["set_one"], "Continue restores the saved Set 1")
        await press(CONTROL + "LoadSet2")
        require(inventory_state(items) == set_two, "Continue restores the saved Set 2")
        if slot == 0:
            await select_item(items, "Chain Mail")
            await press(CONTROL + "Drop")
            await press(CONTROL + "Drop")
            var without := inventory_state(items)
            await press(CONTROL + "LoadSet1")
            require("no longer carries" in panel.get_node("%Status").text and inventory_state(items) == without,
                "Loading a set with a missing item explains the refusal and preserves equipment")
    await press("CampaignTown/InventoryPanel/%Close")
    var ac: String = card.get_node("ArmorClass").text
    card.emit_signal("opened")
    await settle()
    var sheet: Window = current_scene.get_node("TownSheet")
    require(sheet.visible, "Open the same character's record through the roster")
    var page: Control = sheet.get_node("Sheet")
    var shown: String = page.sheet_text() if page.visible else sheet.get_node("Text").get_parsed_text()
    await press("TownSheet/Close")
    return {"name": card.get_node("Name").text, "items": set_two, "set_one": set_one, "ac": ac, "sheet": shown}


func acting_inventory(fight: Control) -> Dictionary:
    for down in [true, false]:
        var event := InputEventKey.new()
        event.keycode = KEY_U
        event.pressed = down
        root.push_input(event, true)
    await settle()
    var window: Window = fight.get_node("CombatInventory")
    require(window.visible and "Hilde Varrow" in window.title, "U opens the acting fighter's inventory")
    var items: ItemList = window.get_node("Panel/%Items")
    var seen := {}
    for row in range(items.item_count):
        var entry: Dictionary = items.get_item_metadata(row)
        seen[entry.name] = entry.get("readied", false)
    window.call("close")
    await settle()
    return seen


func check_combat_sets() -> void:
    current_scene.call("start_check_fight")
    await settle()
    var fight: Control = current_scene.get_node("CampaignCombat")
    var loadout: OptionButton = fight.get_node("%Loadout")
    var initiative: Window = fight.get_node("InitiativeChoice")
    var end_turn: Button = fight.get_node("%End")
    var decline: Button = fight.get_node("%Decline")
    for frame in range(900):
        if initiative.visible:
            initiative.get_node("Keep").pressed.emit()
        elif decline.is_visible_in_tree() and not decline.disabled:
            decline.pressed.emit()
        elif end_turn.is_visible_in_tree() and not end_turn.disabled:
            if loadout.visible and loadout.item_count == 2 and "Hilde Varrow" in loadout.get_item_text(0):
                break
            end_turn.pressed.emit()
        await settle()
    require(loadout.is_visible_in_tree() and not loadout.disabled and
        loadout.get_item_text(0) == "Load Set 1 for Hilde Varrow" and
        loadout.get_item_text(1) == "Load Set 2 for Hilde Varrow",
        "The combat dropdown names the acting fighter in each of its two choices")
    var before := await acting_inventory(fight)
    require(before.get("Long Bow") == true and before.get("Shield") == false,
        "The acting fighter enters with her two-handed set")
    var cards: Array = fight.get_node("PartyRowsBounds/Cards").get_children()
    var other := cards.find_custom(func(card): return card is Button and card.visible and "Brannoc" in card.accessibility_name)
    require(other >= 0, "The other fighter is selectable for inspection")
    cards[other].pressed.emit()
    await settle()
    var inspected: int = fight.selected_character_id()
    var placement := loadout.get_global_rect()
    var grid: Control = fight.get_node("BattlefieldScroll")
    var battlefield := grid.get_global_rect()
    loadout.show_popup()
    await settle()
    var popup := loadout.get_popup()
    require(popup.visible and loadout.get_global_rect() == placement and grid.get_global_rect() == battlefield,
        "The dropdown overlays the fight without moving the battlefield or command row")
    popup.hide()
    await settle()
    require(await acting_inventory(fight) == before, "Dismissing the list leaves equipment alone")
    cards[other].pressed.emit()
    await settle()
    loadout.item_selected.emit(0)
    await settle()
    require(fight.selected_character_id() == inspected, "Loading changes the acting fighter while inspecting another")
    var sword_set := await acting_inventory(fight)
    require(sword_set.get("Long Sword") == true and sword_set.get("Shield") == true and
        sword_set.get("Long Bow") == false, "Load Set 1 readies Hilde's sword and shield")
    loadout.item_selected.emit(0)
    await settle()
    require(await acting_inventory(fight) == sword_set, "The same combat set can be loaded again")
    loadout.item_selected.emit(1)
    await settle()
    require(await acting_inventory(fight) == before, "Load Set 2 restores Hilde's bow")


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
            var restored := await observe_member(slot, "", before[slot])
            require(restored["name"] == before[slot]["name"], "Continue restores the same member")
        print("Equipment reload restored both loadouts")
        quit(0)
        return

    await reach_exploring()
    await reach_saving()
    var first := await observe_member(0, "Chain Mail")
    var second := await observe_member(1, "Long Bow" if rules == "original" else "Shield")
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
    if rules == "original":
        await check_combat_sets()
    print("Saved two distinct loadouts")
    quit(0)
