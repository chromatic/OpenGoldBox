extends "town_screen_check.gd"

const SLOT := "Slums Take All"
var fixture := ""


func _initialize() -> void:
    for argument in OS.get_cmdline_user_args():
        if argument.begins_with("--fixture="):
            fixture = argument.trim_prefix("--fixture=")
    call_deferred("run")


func require(condition: bool, message: String) -> bool:
    if not condition:
        push_error(message)
        quit(1)
        assert(condition, message)
    return condition


func start_fight() -> bool:
    if not require(await press("CampaignTown/%Forward"), "Enter the locked room north of the party"):
        return false
    var deadline := Engine.get_process_frames() + 60 * 60
    while not showing("CampaignCombat") and Engine.get_process_frames() < deadline:
        if not EXPLORATION_INPUT.end_close_up(root, town()):
            var advance: Button = town().get_node("%Continue")
            var choices: ItemList = town().get_node("%Choices")
            if advance.is_visible_in_tree() and not advance.disabled:
                if choices.is_visible_in_tree():
                    for index in range(choices.item_count):
                        if choices.get_item_text(index) == "Bash":
                            choices.select(index)
                            choices.item_selected.emit(index)
                            advance.pressed.emit()
                            break
                else:
                    advance.pressed.emit()
        await settle()
    return require(showing("CampaignCombat"), "Bashing the door at Slums (3, 3) starts the fight")


func win_fight() -> bool:
    Engine.time_scale = 8.0
    var deadline := Engine.get_process_frames() + 60000
    while showing("CampaignCombat") and Engine.get_process_frames() < deadline:
        var combat := node("CampaignCombat")
        var quick_all: Button = combat.get_node("%QuickAll")
        if quick_all.is_visible_in_tree() and not quick_all.disabled and quick_all.text == "Quick All":
            quick_all.pressed.emit()
        for name in ["ContinueBattle/End", "InitiativeChoice/Keep", "%Decline", "Continue"]:
            var button := combat.get_node_or_null(name) as Button
            if button and button.is_visible_in_tree() and not button.disabled:
                button.pressed.emit()
                break
        await settle(2)
    Engine.time_scale = 1.0
    return require(town().get_node("%LootOverlay").is_visible_in_tree(),
                   "Winning the Original Rules fight opens post-battle Loot")


func take_all() -> bool:
    var take_all_button: Button = town().get_node("%TakeAll")
    if not require(not take_all_button.disabled, "Take All is available"):
        return false
    var position := take_all_button.get_global_rect().get_center()
    for pressed in [true, false]:
        var event := InputEventMouseButton.new()
        event.button_index = MOUSE_BUTTON_LEFT
        event.position = position
        event.global_position = position
        event.pressed = pressed
        root.push_input(event, true)
    if not require(take_all_button.disabled, "Clicking Take All starts planning"):
        return false
    # The worker uses wall time. The normal result arrives far sooner, but
    # allow a slow machine running the full suite to finish its search.
    var started := Time.get_ticks_msec()
    var restrictions: CheckBox = town().get_node("%LootEligibleOnly")
    while restrictions.disabled and Time.get_ticks_msec() - started < 10000:
        await process_frame
    if not require(not restrictions.disabled, "Take All finishes its search and restores the controls"):
        return false
    print("Slums Take All finished in %d ms" % (Time.get_ticks_msec() - started))
    return true


func check_take_all() -> bool:
    var loot: Tree = town().get_node("%LootItems")
    var count: int = loot.call("item_count")
    if not require(count >= 70, "The reported fight leaves a large pile (%d entries)" % count):
        return false
    if not await take_all():
        return false
    var left: int = loot.call("item_count")
    if not require(left > 0 and left < count and not town().get_node("%TakeAll").disabled,
                   "Take All collects what fits and restores controls for the remaining loot"):
        return false
    print("Slums Take All collected %d of %d" % [count - left, count])
    return true


func prepare_fight() -> bool:
    root.gui_embed_subwindows = true
    var settings := OS.get_environment("OPENGOLD_SETTINGS_FILE")
    if not require(FileAccess.file_exists(fixture) and not settings.is_empty(),
                   "Run the Slums encounter fixture with isolated game settings"):
        return false
    var preferences := ConfigFile.new()
    preferences.set_value("game", "difficulty", "easy")
    if not require(preferences.save(settings) == OK, "Use Easy to preserve the saved dice"):
        return false
    var path := slot_path(SLOT)
    DirAccess.make_dir_recursive_absolute(path.get_base_dir())
    if not require(DirAccess.copy_absolute(fixture, path) == OK,
                   "Install the fixture in the isolated test home"):
        return false
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle(8)
    if not require(await press("Party") and await press("PartyPanel/Load") and await explore_slot(SLOT),
                   "Load the Original Rules party before the encounter"):
        return false
    var map: Dictionary = town().tour_visuals()
    if not require(map["pose"] == Vector2i(3, 4) and map["facing"] == 0,
                   "The party is south of Slums (3, 3) and faces the door"):
        return false
    return await start_fight() and await win_fight()


func run() -> void:
    if not (await prepare_fight() and await check_take_all()):
        return
    print("Slums Take All passed")
    quit(0)
