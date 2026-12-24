extends "weapon_set_tests.gd"

const BEFORE = "Before taking loot"
const AFTER = "After taking loot"

func save_at_loot(label: String) -> void:
    await press("CampaignTown/%Menu")
    await press("GameMenu/Menu/Save")
    var dialog: Window = current_scene.get_node("SaveSlots")
    require(dialog.visible, "The normal Save game action opens at the loot pile")
    dialog.get_node("Name").text = label
    await press("SaveSlots/Action")
    require(FileAccess.file_exists(slot_path(label)), "Loot save was written: " + label)

func run_checks() -> void:
    require(not fixture.is_empty(), "--slums-fixture required")
    var path := slot_path(SLOT)
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    for slot in [SLOT, BEFORE, AFTER, "Quick save"]:
        for suffix in ["", ".bak"]:
            var saved: String = slot_path(slot) + suffix
            originals[saved] = FileAccess.get_file_as_bytes(saved) if FileAccess.file_exists(saved) else null
            if FileAccess.file_exists(saved):
                DirAccess.remove_absolute(saved)
    var file := FileAccess.open(path, FileAccess.WRITE)
    file.store_buffer(FileAccess.get_file_as_bytes(fixture))
    file.close()
    root.gui_embed_subwindows = true
    TranslationServer.set_locale("en")
    Engine.time_scale = 8.0
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    await press("Party")
    await load_fixture_slot(SLOT)
    if not town().visible:
        await press("PartyPanel/ActionRow2/Explore")
    await start_the_fight()
    var combat := current_scene.get_node("CampaignCombat")
    combat.set_process(false)
    var quick_save := InputEventKey.new()
    quick_save.pressed = true
    quick_save.keycode = KEY_F5
    root.push_input(quick_save, true)
    await settle()
    require(not FileAccess.file_exists(slot_path("Quick save")), "F5 cannot save during combat")
    combat.set_process(true)
    var quick := InputEventKey.new()
    quick.pressed = true
    quick.keycode = KEY_Q
    quick.shift_pressed = true
    root.push_input(quick, true)
    var leave := town().get_node("%LeaveShop") as Button
    var deadline := Time.get_ticks_msec() + 60000
    while not leave.is_visible_in_tree() and Time.get_ticks_msec() < deadline:
        if in_combat():
            for control in ["InitiativeChoice/Keep", "StatusStack/Continue", "%Decline", "Continue"]:
                var button := combat.get_node_or_null(control) as Button
                if button and button.is_visible_in_tree() and not button.disabled:
                    button.pressed.emit()
                    break
        await settle()
    require(leave.is_visible_in_tree() and not in_combat(), "The party reaches its post-battle loot")
    var loot: Tree = town().get_node("%LootItems")
    require(loot.call("item_count") > 0, "A defeated orc leaves equipment")
    require(loot.columns == 3 and loot.get_column_title(1) == "Estimated Sale Value" and
            loot.get_column_title(2) == "Usable by", "The loot table has the approved columns")
    var strict: CheckBox = town().get_node("%LootEligibleOnly")
    require(not strict.button_pressed and leave.text == "Finish Looting", "The class restriction starts unchecked")
    await save_at_loot(BEFORE)
    var total: int = loot.call("item_count")
    await press("CampaignTown/%LeaveShop")
    require(leave.is_visible_in_tree() and leave.text == "Leave it behind", "Finish Looting warns about remaining items")
    loot.call("select_row", 0)
    await press("CampaignTown/%Continue")
    require(loot.call("item_count") == total - 1, "The party collected an item")
    await save_at_loot(AFTER)
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    await press("Party")
    await load_fixture_slot(AFTER)
    if not town().visible:
        await press("PartyPanel/ActionRow2/Explore")
    loot = town().get_node("%LootItems")
    require(not in_combat() and loot.call("item_count") == total - 1, "Reloading restores exactly the remaining loot")
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    await press("Party")
    await load_fixture_slot(BEFORE)
    if not town().visible:
        await press("PartyPanel/ActionRow2/Explore")
    loot = town().get_node("%LootItems")
    require(loot.call("item_count") == total, "The original post-combat pile reloads")
    await press("CampaignTown/%TakeAll")
    require(loot.call("item_count") < total and town().get_node("%LeaveShop").is_visible_in_tree(),
            "Take All collects items and leaves the loot screen open")
    restore_files()
    print("Loot save UI passed")
    quit(0)
