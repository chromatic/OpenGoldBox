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
    for row: TreeItem in tree.get_root().get_children():
        var item: Dictionary = row.get_metadata(1)
        if item.name.to_lower().trim_suffix(" x1") == name:
            gear.select_inventory_id(item.id)
            found = true
            break
    require(found, "The fighter carries %s among %s" % [name, INVENTORY.rows(gear)])
    var action: Button = gear.get_node("%Action")
    require(not action.disabled, "The fighter can ready " + name)
    if not tree.get_selected().get_metadata(1).readied:
        action.pressed.emit()
        await settle()
    var item: Dictionary = tree.get_selected().get_metadata(1)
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
