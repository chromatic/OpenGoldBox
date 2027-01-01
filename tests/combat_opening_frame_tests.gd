extends "weapon_set_tests.gd"

func start_at_zoom(zoom: int) -> Control:
    var preferences := ConfigFile.new()
    var path := OS.get_environment("OPENGOLD_SETTINGS_FILE")
    preferences.load(path)
    preferences.set_value("combat", "combat_zoom", zoom)
    preferences.set_value("combat", "combat_speed", 10)
    require(preferences.save(path) == OK, "Set the opening combat zoom")
    require(change_scene_to_file("res://scenes/character_creation.tscn") == OK,
            "Open the campaign")
    await scene_changed
    await press("Party")
    await load_fixture_slot(SLOT)
    if not town().visible:
        await press("PartyPanel/ActionRow2/Explore")
    await start_the_fight()
    var combat: Control = current_scene.get_node("CampaignCombat")
    combat.set_process(true)
    var canvas: Control = combat.get_node("BattlefieldScroll/Canvas")
    for frame in range(8):
        if canvas.self_modulate.a > 0.0:
            return combat
        await process_frame
    require(false, "The framed battlefield becomes visible")
    return combat

func check_frame(combat: Control, zoom: int, frame_both: bool) -> void:
    var board: Dictionary = combat.battlefield_visuals()
    require(is_equal_approx(board["zoom"], zoom / 100.0), "Keep the configured zoom")
    var tile: float = combat.cell_pixels()
    var party := Rect2()
    var everyone := Rect2()
    for actor: Dictionary in board["actors"]:
        var occupied := Rect2(Vector2(actor["cell"]) * tile, Vector2(actor["footprint"]) * tile)
        everyone = everyone.merge(occupied) if everyone.has_area() else occupied
        if actor["party"]:
            party = party.merge(occupied) if party.has_area() else occupied
    var scroll: ScrollContainer = combat.get_node("BattlefieldScroll")
    var hbar := scroll.get_h_scroll_bar()
    var vbar := scroll.get_v_scroll_bar()
    var page := Vector2(hbar.page, vbar.page)
    require(party.has_area() and everyone != party, "Fight contains both formations")
    var fits := everyone.size.x <= page.x and everyone.size.y <= page.y
    require(fits == frame_both,
            "At zoom %d, both sides fit: %s; formation %s, page %s" %
            [zoom, fits, everyone, page])
    var formation := everyone if frame_both else party
    var limit := (Vector2(hbar.max_value, vbar.max_value) - page).max(Vector2.ZERO)
    var expected := (formation.get_center() - page * 0.5).clamp(Vector2.ZERO, limit)
    var actual := Vector2(hbar.value, vbar.value)
    require(actual.distance_to(expected) <= 1.5,
            "Fresh campaign combat opens at %s, expected %s" % [actual, expected])
    require(Rect2(actual, page).grow(1.5).encloses(formation),
            "Every tile of the chosen formation is visible at zoom %d: %s within %s" %
                [zoom, formation, Rect2(actual, page)])
    if not frame_both:
        require(not Rect2(Vector2.ZERO, page).encloses(party),
                "The party would be clipped at the default scroll position")

func run_checks() -> void:
    root.size = Vector2i(1920, 1080)
    root.gui_embed_subwindows = true
    TranslationServer.set_locale("en")
    require(FileAccess.file_exists(fixture), "The Slums campaign fixture exists")
    var path := slot_path(SLOT)
    originals[path] = FileAccess.get_file_as_bytes(path) if FileAccess.file_exists(path) else null
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    require(DirAccess.copy_absolute(fixture, path) == OK, "Install the isolated campaign save")
    for zoom in [60, 710]:
        var combat := await start_at_zoom(zoom)
        check_frame(combat, zoom, zoom == 60)
    restore_files()
    print("Campaign combat opening frame passed")
    quit(0)
