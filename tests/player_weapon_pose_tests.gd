extends "goblin_bow_view_tests.gd"

const INVENTORY = preload("party_inventory_helpers.gd")


func player(combat: Control) -> Dictionary:
    for actor: Dictionary in combat.battlefield_visuals()["actors"]:
        if actor.party:
            return actor
    return {}


func expect_pose(combat: Control, name: String, acting: bool) -> void:
    var actor := player(combat)
    require(actor.has("texture") and actor.acting == acting,
        "The fighter's %s pose is displayed" % name)
    var actual: Image = actor.texture.get_image()
    var expected := FileAccess.get_file_as_bytes(fixtures.path_join(name + ".rgba"))
    require(not expected.is_empty(), "The original %s frame is available" % name)
    if actual.get_data() != expected:
        actual.flip_x()
    require(actual.get_data() == expected,
        "The rendered %s pose uses the original frame for that weapon" % name)


func ready_weapon(combat: Control, name: String) -> void:
    await press("CampaignCombat/%Inventory")
    var gear: Window = combat.get_node("CombatInventory")
    require(gear.visible, "Open the acting fighter's combat inventory")
    var tree := INVENTORY.items(gear)
    var found := false
    for index in tree.item_count:
        var item: Dictionary = tree.get_item_metadata(index)
        if item.name.to_lower().trim_suffix(" x1") == name:
            gear.select_inventory_id(item.id)
            found = true
            break
    require(found, "The fighter carries %s among %s" % [name, INVENTORY.rows(gear)])
    var action: Button = gear.get_node("Panel/%Equip")
    require(not action.disabled, "The fighter can ready " + name)
    if not tree.selected_entry().readied:
        action.pressed.emit()
        await settle()
    var item: Dictionary = tree.selected_entry()
    require(item.readied and item.name.to_lower().trim_suffix(" x1") == name,
        "Combat inventory confirms the readied " + name)
    gear.close()
    await settle()
    var card: Button = combat.get_node("PartyRowsBounds/Cards/Member0")
    var weapon: Label = card.get_node("Weapon")
    var armor: Label = card.get_node("Armor")
    var status: Label = card.get_node("Status")
    require(weapon.text.to_lower().ends_with(name) and weapon.get_visible_line_count() == 1,
        "The combat roster immediately shows the weapon just readied")
    require(armor.position.y >= weapon.get_rect().end.y - 0.5 and
        status.position.y >= armor.get_rect().end.y - 0.5 and card.portrait_rect().size == Vector2(120, 120),
        "Readying a different weapon keeps the armor and status below it and the same portrait size")



func arrow_stacks(items: ItemList) -> Array[Dictionary]:
    var stacks: Array[Dictionary] = []
    for index in items.item_count:
        var entry: Dictionary = items.get_item_metadata(index)
        if String(entry.name).to_lower().contains("arrow"):
            stacks.append(entry)
    return stacks


func check_pack_actions(combat: Control) -> void:
    const PATH := "CampaignCombat/CombatInventory/Panel/"
    await press("CampaignCombat/%Inventory")
    var gear: Window = combat.get_node("CombatInventory")
    var items := INVENTORY.items(gear)
    await INVENTORY.check_sort(items, require)
    await INVENTORY.click_sort(items, "weight", true)
    require(INVENTORY.sort_button(items, "weight").text == "↑",
        "Space activates the focused combat inventory sort control")
    var arrows := arrow_stacks(items)
    require(arrows.size() == 1 and arrows[0].quantity == 12 and arrows[0].readied,
        "The combat inventory shows twelve readied arrows")
    var first_id: int = arrows[0].id
    gear.select_inventory_id(first_id)
    require(not gear.get_node("Panel/%Trade").is_visible_in_tree()
        and not gear.get_node("Panel/%Sell").is_visible_in_tree()
        and not gear.get_node("Panel/%AutoEquipRow").is_visible_in_tree(),
        "Combat exposes no trade, commerce or auto-equip controls")
    await press(PATH + "%Split")
    var split: ConfirmationDialog = gear.get_node("Panel/%SplitConfirmation")
    var slider: HSlider = gear.get_node("Panel/%SplitQuantity")
    require(split.visible and slider.value == 12, "Combat uses the shared split dialog")
    slider.value = 7
    split.get_ok_button().pressed.emit()
    await settle()
    arrows = arrow_stacks(items)
    var readied := arrows.filter(func(row: Dictionary) -> bool: return row.id == first_id)
    var loose := arrows.filter(func(row: Dictionary) -> bool: return row.id != first_id)
    require(readied.size() == 1 and readied[0].readied and readied[0].quantity == 7 and
        loose.size() == 1 and not loose[0].readied and loose[0].quantity == 5,
        "The live combat pack retains seven readied arrows and five loose ones")
    require(gear.get_node("Panel/%Join").disabled, "A readied stack cannot be joined in combat")
    var loose_id: int = loose[0].id
    gear.select_inventory_id(loose_id)
    require(gear.get_node("Panel/%Join").disabled, "Loose arrows cannot absorb the readied stack")
    await press(PATH + "%Drop")
    var confirmation: ConfirmationDialog = gear.get_node("Panel/%DropConfirmation")
    require(confirmation.visible and arrow_stacks(items).size() == 2,
        "Drop asks before discarding anything")
    confirmation.get_cancel_button().pressed.emit()
    await settle()
    require(not confirmation.visible and arrow_stacks(items).size() == 2,
        "Cancel leaves the pack intact")
    await press(PATH + "%Drop")
    confirmation.get_ok_button().pressed.emit()
    await settle()
    arrows = arrow_stacks(items)
    require(not confirmation.visible and arrows.size() == 1 and arrows[0].id == first_id
        and arrows[0].quantity == 7 and arrows[0].readied,
        "Confirm removes only the selected stack from the live pack")
    gear.close()
    await settle()

    await press("CampaignCombat/%Quick")
    await press("CampaignCombat/%Inventory")
    gear.select_inventory_id(first_id)
    var halve: Button = gear.get_node("Panel/%Halve")
    require(halve.disabled and gear.get_node("Panel/%Split").disabled and halve.tooltip_text.contains("Take control of the party"),
        "Quick leaves the inventory inspectable and explains why Halve is disabled")
    gear.close()
    await settle()
    await press("CampaignCombat/%TakeControl")


func click_cell(combat: Control, cell: Vector2i) -> void:
    BATTLEFIELD_SCROLL.show_cell(combat, cell)
    await settle()
    var canvas: Control = combat.get_node("BattlefieldScroll/Canvas")
    var point: Vector2 = canvas.get_global_transform_with_canvas() * (
        (Vector2(cell) + Vector2(0.5, 0.5)) * combat.cell_pixels())
    for down in [true, false]:
        var mouse := InputEventMouseButton.new()
        mouse.button_index = MOUSE_BUTTON_LEFT
        mouse.position = point
        mouse.pressed = down
        root.push_input(mouse, true)
    await settle()


func distance(a: Vector2i, b: Vector2i) -> int:
    return maxi(absi(a.x - b.x), absi(a.y - b.y))


func wait_for_input(combat: Control) -> void:
    combat.set_process(true)
    var end: Button = combat.get_node("%End")
    for frame in range(600):
        if end.is_visible_in_tree() and not end.disabled:
            combat.set_process(false)
            return
        await process_frame
    require(false, "The fighter's turn begins")


func swing_at_enemy(combat: Control) -> void:
    for attempt in 10:
        var here: Vector2i = player(combat).cell
        var targets: Array = combat.battlefield_visuals()["actors"].filter(
            func(actor: Dictionary) -> bool: return not actor.party and actor.conscious)
        targets.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
            return distance(a.cell, here) < distance(b.cell, here))
        require(not targets.is_empty(), "A standing enemy remains")
        var target: Vector2i = targets[0].cell
        if distance(target, here) == 1:
            combat.get_node("Melee").pressed.emit()
            await click_cell(combat, target)
            return
        var step := here
        for marker: Dictionary in combat.battlefield_visuals()["overlays"]:
            if marker.kind in ["move_only", "move_attack"] and distance(marker.cell, target) < distance(step, target):
                step = marker.cell
        if here == step:
            combat.get_node("%End").pressed.emit()
        else:
            await click_cell(combat, step)
        if player(combat).get("acting", false):
            return
        await wait_for_input(combat)
    require(false, "The fighter reaches an enemy and attacks")


func run_checks() -> void:
    root.size = Vector2i(1600, 1000)
    root.gui_embed_subwindows = true
    RenderingServer.render_loop_enabled = false
    var combat := await enter_room("player_weapons")
    await wait_for_input(combat)
    await ready_weapon(combat, "long bow")
    await check_pack_actions(combat)
    expect_pose(combat, "bow-ready", false)
    await ready_weapon(combat, "long sword")
    expect_pose(combat, "sword-ready", false)
    await ready_weapon(combat, "mace")
    expect_pose(combat, "mace-ready", false)
    await ready_weapon(combat, "long sword")
    await swing_at_enemy(combat)
    expect_pose(combat, "sword-action", true)
    print("Player weapon pose passed")
    quit(0)
