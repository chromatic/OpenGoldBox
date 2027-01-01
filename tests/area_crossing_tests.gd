extends "save_fixture.gd"

const SAVE_COMPLETION := preload("save_completion.gd")

const EXPLORATION_INPUT = preload("exploration_test_input.gd")

# Original-data integration: OPENGOLD_GAME_DIR must point at the installed game the
# fixture was written for. The fixture is the campaign saved at New Phlan's west
# gate after the four orcs (OPENGOLD_GATE_FIXTURE from opengold_expedition_tests).
# Through the game's own controls this loads it, walks west into the Slums and
# back, checking the district, square and facing after each crossing, and saves.
# opengold_expedition_tests --verify-gate-crossing checks the written save.
const FIXTURE_SLOT = "Gate crossing fixture"
const FORTUNE_SLOT = "Slums fortune-teller fixture"
const CROSSED_SLOT = "Gate crossing returned"
var fixture := ""
var output := ""
var fortune_fixture := ""

func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--gate-fixture="): fixture = arg.trim_prefix("--gate-fixture=")
        if arg.begins_with("--fortune-fixture="): fortune_fixture = arg.trim_prefix("--fortune-fixture=")
        if arg.begins_with("--gate-output="): output = arg.trim_prefix("--gate-output=")
    call_deferred("run_checks")

func slot_path(slot: String) -> String:
    return ProjectSettings.globalize_path("user://saves/" + slot.to_utf8_buffer().hex_encode() + ".ogs")

func settle() -> void:
    for frame in range(5): await process_frame

func press(path: String) -> void:
    var b: Button = current_scene.get_node(path)
    require(not b.disabled, "Disabled control: " + path)
    if b.is_visible_in_tree():
        b.pressed.emit()
    else:
        require(EXPLORATION_INPUT.move(root, b.name), "Unavailable control: " + path)
    await settle()

func town() -> Control:
    return current_scene.get_node("CampaignTown")

func legend_labels() -> Array[String]:
    var legend: Control = town().get_node("%MinimapLegend")
    var labels: Array[String] = []
    if legend.is_visible_in_tree():
        for entry in legend.get_children():
            labels.append((entry.get_child(1) as Label).text)
    return labels

func label(name: String) -> String:
    return town().get_node("%" + name).text

func save_as(slot: String, copy: String) -> void:
    await press("CampaignTown/%Menu"); await press("GameMenu/Menu/Save")
    var saves: Window = current_scene.get_node("SaveSlots")
    require(saves.visible, "Save game opens the save slots")
    saves.get_node("Name").text = slot
    await press("SaveSlots/Action")
    require(not saves.visible, "The campaign is saved: " + slot)
    require(await SAVE_COMPLETION.wait_for_write(self, slot_path(slot)), "The campaign save completes")
    var bytes := FileAccess.get_file_as_bytes(slot_path(slot))
    require(not bytes.is_empty(), "The save file exists: " + slot)
    var f := FileAccess.open(output.path_join(copy), FileAccess.WRITE); f.store_buffer(bytes); f.close()

func face(direction: String) -> void:
    for turn in range(4):
        if label("Coordinates").ends_with(direction): return
        await press("CampaignTown/%Right")
    require(false, "The party faces " + direction)

# Steps forward and continues through any message the step shows. True once
# the party may move again; false when a wandering fight starts instead. While
# the step's script still runs, Continue and the movement buttons are both
# disabled, so a disabled Continue alone does not mean the messages have ended.
# The script runs on the game's clock, which --fixed-fps moves on a sixtieth of
# a second each frame: a minute of it, on any machine.
func step_forward() -> bool:
    await press("CampaignTown/%Forward")
    var give_up := Engine.get_process_frames() + 60 * 60
    while Engine.get_process_frames() < give_up:
        if in_combat(): return false
        if not town().get_node("%Forward").disabled: return true
        if EXPLORATION_INPUT.end_close_up(root, town()): return false
        if town().get_node("%Continue").disabled:
            await process_frame
        else:
            await press("CampaignTown/%Continue")
    require(false, "The step's messages end")
    return false

func check_turn_around() -> void:
    var back: Button = town().get_node("%TurnAround")
    require(back.is_visible_in_tree() and not back.disabled, "The town offers Turn Around on screen")
    back.pressed.emit()
    await settle()
    require_at("New Phlan", "0, 4", "West")
    EXPLORATION_INPUT.tap(root, KEY_DOWN)
    await settle()
    require_at("New Phlan", "0, 4", "East")

func in_combat() -> bool:
    return current_scene.has_node("CampaignCombat") and current_scene.get_node("CampaignCombat").is_visible_in_tree()

func explore_fixture(slot := FIXTURE_SLOT) -> void:
    change_scene_to_file("res://scenes/character_creation.tscn"); await settle()
    await press("Party")
    await press("PartyPanel/Load"); await open_slot(slot)
    await press("PartyPanel/ActionRow2/Explore")
    require(town().visible, "Explore shows the saved town")
    if slot == FIXTURE_SLOT:
        require_at("New Phlan", "0, 4", "East")

func require_at(district: String, coordinates: String, direction: String) -> void:
    if town().get_node("%Speaker").is_visible_in_tree():
        require(label("Speaker") != district, "The dialogue does not repeat the current district")
    require(label("Coordinates").begins_with(district + " " + coordinates + " " + direction),
        "The party stands at (" + coordinates + "): " + label("Coordinates"))

func run_checks() -> void:
    require(not fixture.is_empty() and not output.is_empty(), "--gate-fixture and --gate-output required")
    DirAccess.make_dir_recursive_absolute(output)
    for slot in [FIXTURE_SLOT, FORTUNE_SLOT, CROSSED_SLOT]:
        var path := slot_path(slot)
        DirAccess.make_dir_recursive_absolute(path.get_base_dir())
        for suffix in ["", ".bak"]:
            originals[path + suffix] = FileAccess.get_file_as_bytes(path + suffix) if FileAccess.file_exists(path + suffix) else null
            if FileAccess.file_exists(path + suffix): DirAccess.remove_absolute(path + suffix)
    for source in [[FIXTURE_SLOT, fixture], [FORTUNE_SLOT, fortune_fixture]]:
        var bytes := FileAccess.get_file_as_bytes(source[1])
        require(not bytes.is_empty(), "The campaign fixture exists for " + source[0])
        var file := FileAccess.open(slot_path(source[0]), FileAccess.WRITE)
        file.store_buffer(bytes)
        file.close()
    root.gui_embed_subwindows = true
    TranslationServer.set_locale("en")
    # Entering the Slums may meet wandering monsters. That fight is not what
    # this check is about, so it loads the fixture again, with new dice.
    var town_key: Array[String]
    var map_bounds: Rect2
    var crossed := false
    for attempt in range(8):
        await explore_fixture()
        if attempt == 0: await check_turn_around()
        await face("West")
        town_key = legend_labels()
        require(town_key.has("Portal"), "The New Phlan west gate has a Portal legend entry: " + str(town_key))
        map_bounds = (town().get_node("%MapBounds") as Control).get_global_rect()
        crossed = await step_forward()
        if crossed: break
        print("Wandering monsters met the party in the Slums; loading the fixture again")
    require(crossed, "The party enters the Slums without a wandering fight")
    require_at("Slums", "15, 4", "West")
    require(not town().get_node("%MapTitle").visible, "The Slums map shares the main location heading")

    var slums_key := legend_labels()
    require(slums_key.has("Portal") and not slums_key.has("G Travel"),
        "The Slums east gate has a Portal entry and the key drops New Phlan's landmark categories: " + str(slums_key))
    require((town().get_node("%MapBounds") as Control).get_global_rect().is_equal_approx(map_bounds),
        "Crossing into the Slums leaves the square minimap in place")

    # No fight can start on the way back, so it needs no second try: a turn runs
    # no script, the Slums' step off the map goes straight to New Phlan's script,
    # and the gate's square there only has the City Watch eye the party.
    await face("East")
    require(await step_forward(), "The party walks back to New Phlan")
    require_at("New Phlan", "0, 4", "East")
    require(not town().get_node("%MapTitle").visible, "The town map shares the main location heading")
    require(legend_labels() == town_key, "Returning to New Phlan restores its own key")
    await save_as(CROSSED_SLOT, "crossed.ogs")
    await check_fortune_teller()
    restore_files()
    print("Area crossing route passed")
    quit(0)


func check_fortune_teller() -> void:
    root.size = Vector2i(1920, 1080)
    root.get_node("DisplayLayout").set_text_size(200)
    await explore_fixture(FORTUNE_SLOT)
    require_at("Slums", "3, 4", "South")
    require(not legend_labels().has("F Fortune-teller"), "An unvisited fortune-teller stays out of the key")
    var map := town().get_node("%MapBounds") as Control
    var bounds := map.get_global_rect()
    for attempt in 8:
        await press("CampaignTown/%Forward")
        for frame in 900:
            var choices := town().get_node("%Choices") as ItemList
            var go := town().get_node("%Continue") as Button
            if not go.disabled:
                var passage: String = town().get_node("%Dialogue").call("current_passage")
                if passage.to_upper().contains("RAGGED OLD WOMAN"):
                    require(legend_labels().has("F Fortune-teller"), "The paid encounter adds Fortune-teller to the key")
                    require(map.get_global_rect().is_equal_approx(bounds),
                        "Discovering a landmark keeps the minimap in place at 200%% text: %s -> %s" % [
                            bounds, map.get_global_rect()])
                    return
                for option in choices.item_count:
                    if choices.get_item_text(option) == "Bash":
                        choices.select(option)
                        break
                await press("CampaignTown/%Continue")
            elif not town().get_node("%Forward").disabled:
                break
            else:
                await process_frame
    require(false, "Entering the fortune-teller's room reaches the original scripted encounter")
