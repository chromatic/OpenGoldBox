extends "weapon_set_tests.gd"


func terrain_at(board: Dictionary, cell: Vector2i) -> int:
    return board["terrain"][cell.x + cell.y * board["width"]]


func blocked_route(board: Dictionary, origin: Vector2i) -> Array[Vector2i]:
    for overlay: Dictionary in board["overlays"]:
        if overlay["kind"] not in ["move_attack", "move_only"]:
            continue
        var destination: Vector2i = overlay["cell"]
        var distance := destination - origin
        if distance.x != 0 and distance.y != 0 and absi(distance.x) != absi(distance.y):
            continue
        var step := Vector2i(signi(distance.x), signi(distance.y))
        var cell := origin + step
        while cell != destination:
            if terrain_at(board, cell) == 2:
                return [destination, cell]
            cell += step
    return []


func click_square(combat: Control, cell: Vector2i) -> void:
    var scroll: ScrollContainer = combat.get_node("BattlefieldScroll")
    var canvas: Control = scroll.get_node("Canvas")
    var center := (Vector2(cell) + Vector2(0.5, 0.5)) * float(combat.cell_pixels())
    scroll.scroll_horizontal = roundi(center.x - scroll.size.x * 0.5)
    scroll.scroll_vertical = roundi(center.y - scroll.size.y * 0.5)
    await settle()
    var click := InputEventMouseButton.new()
    click.position = canvas.get_global_transform_with_canvas() * center
    click.global_position = click.position
    click.button_index = MOUSE_BUTTON_LEFT
    click.pressed = true
    root.push_input(click, true)
    click.pressed = false
    root.push_input(click, true)


func run_checks() -> void:
    root.gui_embed_subwindows = true
    TranslationServer.set_locale("en")
    require(FileAccess.file_exists(fixture), "The Slums campaign fixture exists")
    var path := slot_path(SLOT)
    originals[path] = FileAccess.get_file_as_bytes(path) if FileAccess.file_exists(path) else null
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    require(DirAccess.copy_absolute(fixture, path) == OK, "Install the isolated campaign save")
    require(change_scene_to_file("res://scenes/character_creation.tscn") == OK, "Open the campaign")
    await scene_changed
    await press("Party")
    await load_fixture_slot(SLOT)
    if not town().visible:
        await press("PartyPanel/ActionRow2/Explore")
    await start_the_fight()
    var combat: Control = current_scene.get_node("CampaignCombat")
    combat.set_process(true)
    var board: Dictionary
    var origin: Vector2i
    var blocked: Array[Vector2i]
    var move: Button = combat.get_node("%ConfirmMove")
    for frame in range(800):
        if move.is_visible_in_tree():
            board = combat.battlefield_visuals()
            origin = combat.selected_character_cell()
            blocked = blocked_route(board, origin)
            if not blocked.is_empty():
                break
        for name in ["%Decline", "%End"]:
            var button: Button = combat.get_node(name)
            if button.is_visible_in_tree() and not button.disabled:
                button.pressed.emit()
                break
        await process_frame
    require(not blocked.is_empty(), "A real Slums turn offers a reachable square beyond a wall")

    await click_square(combat, blocked[1])
    require(move.disabled and combat.selected_character_cell() == origin and
            combat.battlefield_visuals()["movement_route"].is_empty(),
            "Clicking a wall neither walks nor offers a route")
    await click_square(combat, blocked[0])
    var route: Array = combat.battlefield_visuals()["movement_route"]
    require(not move.disabled and route.size() >= 3 and route[0] == origin and
            route.back() == blocked[0] and combat.selected_character_cell() == origin,
            "The real combat move button is enabled only after choosing a reachable destination")
    for index in range(1, route.size()):
        var delta: Vector2i = route[index] - route[index - 1]
        require(maxi(absi(delta.x), absi(delta.y)) == 1 and terrain_at(board, route[index]) != 2,
                "Each green segment leads to an adjacent square clear of walls")

    var mover: int = combat.selected_character_id()
    move.pressed.emit()
    var visited := [origin]
    for frame in range(180):
        for actor: Dictionary in combat.battlefield_visuals()["actors"]:
            if actor["id"] == mover and actor["cell"] != visited.back():
                visited.append(actor["cell"])
        if visited.back() == blocked[0]:
            break
        await process_frame
    require(visited == route and move.disabled and combat.battlefield_visuals()["movement_route"].is_empty(),
            "Clicking Move follows the preview square by square: %s instead of %s" % [visited, route])
    restore_files()
    print("Campaign manual movement passed")
    quit(0)
