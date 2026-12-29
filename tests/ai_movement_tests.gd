extends "weapon_set_tests.gd"

const OPTIONS := "GameMenu/Options"
const MOVEMENT_PAUSE := OPTIONS + "/Gameplay/Scroll/Page/Choices/AIMovementPause"
const DEFAULT_MS := 150
const CUSTOM_MS := 80

func check_steps(combat: Control, pause_ms: int) -> bool:
    var visuals: Dictionary = combat.battlefield_visuals()
    var width: int = visuals["width"]
    var terrain: Array = visuals["terrain"]
    var cells := {}
    var hp := {}
    for actor in visuals["actors"]:
        cells[actor["id"]] = actor["cell"]
        hp[actor["id"]] = actor["hit_points"]
    var last_step := {}
    var intervals := {true: {}, false: {}}
    var paced := {true: false, false: false}
    var party_on_quick := false
    var frames_between_squares := ceili(pause_ms * 60.0 / 1000.0)
    for frame in range(60 * 45):
        await process_frame
        if not is_instance_valid(combat):
            break
        visuals = combat.battlefield_visuals()
        var moved := false
        var hp_changed := false
        for actor in visuals["actors"]:
            var id: int = actor["id"]
            var current_hp: int = actor["hit_points"]
            hp_changed = hp_changed or hp.get(id, current_hp) != current_hp
            hp[id] = current_hp
            var cell: Vector2i = actor["cell"]
            var previous: Vector2i = cells.get(id, cell)
            if previous == cell:
                continue
            moved = true
            var distance := (cell - previous).abs()
            require(maxi(distance.x, distance.y) == 1, "The sprite visits every square: %s to %s" % [previous, cell])
            require(terrain[cell.y * width + cell.x] != 2, "The shown route avoids walls")
            if last_step.has(id):
                var interval := frame - int(last_step[id])
                intervals[actor["party"]][interval] = int(intervals[actor["party"]].get(interval, 0)) + 1
                if interval == frames_between_squares:
                    paced[actor["party"]] = true
            cells[id] = cell
            last_step[id] = frame
        if moved:
            require(not hp_changed and visuals["missiles"].is_empty(),
                "The walk is shown before impact or projectile feedback")
        if paced[true] and paced[false]:
            return true
        var quick_all: Button = combat.get_node("%QuickAll")
        if paced[false] and not party_on_quick and quick_all.is_visible_in_tree() and not quick_all.disabled:
            quick_all.pressed.emit()
            party_on_quick = true
        elif not party_on_quick:
            # Let the trolls approach before Quick fighters close the distance.
            for name in ["%Decline", "%End"]:
                var button: Button = combat.get_node(name)
                if button.is_visible_in_tree() and not button.disabled:
                    button.pressed.emit()
                    break
    print("Movement intervals by side (party/enemy): ", intervals)
    return false

func run_checks() -> void:
    require(not fixture.is_empty(), "--slums-fixture required")
    var restart := OS.get_cmdline_user_args().has("--movement-pause-restart")
    var expected_ms := CUSTOM_MS if restart else DEFAULT_MS
    var path := slot_path(SLOT)
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    var save := FileAccess.open(path, FileAccess.WRITE)
    save.store_buffer(FileAccess.get_file_as_bytes(fixture))
    save.close()

    root.gui_embed_subwindows = true
    RenderingServer.render_loop_enabled = false
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    await press("Party")
    await press("PartyPanel/Load")
    await open_slot(SLOT)
    if not town().visible:
        await press("PartyPanel/ActionRow2/Explore")
    await press("CampaignTown/%Menu")
    await press("GameMenu/Menu/Options")
    var control: SpinBox = current_scene.get_node(MOVEMENT_PAUSE)
    require(int(control.value) == expected_ms, "Gameplay shows %d ms, got %s" % [expected_ms, control.value])
    await press(OPTIONS + "/Close")
    await press("GameMenu/Menu/Resume")

    await start_the_fight()
    var combat: Control = current_scene.get_node("CampaignCombat")
    combat.set_process(true)
    if not await check_steps(combat, expected_ms):
        require(false, "Quick party members and enemies both show intermediate squares at %d ms" % expected_ms)
        return
    if not restart:
        # Exercise the actual settings control. The next process must read it.
        control.value = CUSTOM_MS
    RenderingServer.render_loop_enabled = true
    print("AI movement passed at %d ms" % expected_ms)
    quit(0)
