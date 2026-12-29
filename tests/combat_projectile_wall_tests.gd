extends "weapon_set_tests.gd"

# Independently intersect the ray with each solid tile's rectangle. The
# combat renderer traverses grid boundaries instead of testing rectangles.
func first_wall_on_ray(board: Dictionary, origin: Vector2, tip: Vector2) -> Vector2:
    var direction := tip - origin
    var first := 1.0
    for y in range(board["height"]):
        for x in range(board["width"]):
            if board["terrain"][x + y * board["width"]] != 2: continue
            var enter := 0.0
            var exit := 1.0
            var square := Vector2(x, y)
            for axis in [0, 1]:
                if is_zero_approx(direction[axis]):
                    if origin[axis] < square[axis] or origin[axis] > square[axis] + 1.0:
                        enter = 2.0
                    continue
                var a: float = (square[axis] - origin[axis]) / direction[axis]
                var b: float = (square[axis] + 1.0 - origin[axis]) / direction[axis]
                enter = maxf(enter, minf(a, b))
                exit = minf(exit, maxf(a, b))
            if enter <= exit + 0.00001:
                first = minf(first, enter)
    return origin + first * direction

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
    var saw_clear_hit := false
    var saw_wall_miss := false
    for frame in range(3600):
        for flight: Dictionary in combat.missiles_in_flight():
            if flight["missile"] != "arrow" or flight["actor"] < 1000:
                continue
            if flight["to"] == flight["target"]:
                saw_clear_hit = true
                continue
            var from: Vector2 = flight["from"]
            var aim: Vector2 = flight["target"]
            var unobstructed := aim + (aim - from).normalized() * 4.0
            var board: Dictionary = combat.battlefield_visuals()
            var endpoint := first_wall_on_ray(board, from, unobstructed)
            # Ignore only paths where the map edge precedes any wall.
            if endpoint.is_equal_approx(unobstructed) and not Rect2(
                    Vector2.ZERO, Vector2(board["width"], board["height"])).has_point(endpoint):
                continue
            require(endpoint.distance_to(flight["to"]) < 0.001,
                    "An enemy arrow must stop at the first wall: expected %s, shot %s" %
                    [endpoint, flight])
            saw_wall_miss = saw_wall_miss or endpoint.distance_to(unobstructed) > 0.001
        if saw_clear_hit and saw_wall_miss:
            break
        for name in ["%Decline", "%End"]:
            var button: Button = combat.get_node(name)
            if button.is_visible_in_tree() and not button.disabled:
                button.pressed.emit()
                break
        await process_frame
    require(saw_clear_hit and saw_wall_miss,
            "The Slums fight includes a clear hit and a missed shot that actually meets a wall")
    restore_files()
    print("Campaign projectile wall checks passed")
    quit(0)
