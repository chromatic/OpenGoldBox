extends SceneTree

# Graphical integration using the real character pool and campaign handoff,
# with the new art folder chosen on the Options screen as a player does.
# Requires OPENGOLD_GAME_DIR, and OPENGOLD_NEW_ART_DIR naming the repository's
# new art (the check clears it so the Options screen's choice counts).
var real_art := OS.get_environment("OPENGOLD_NEW_ART_DIR")
var broken_art := ProjectSettings.globalize_path("user://broken-new-art")
var not_art := ProjectSettings.globalize_path("user://not-new-art")

func _initialize() -> void:
    call_deferred("run_checks")

func require(ok: bool, message: String) -> void:
    if not ok:
        push_error(message)
        quit(1)
        assert(ok, message)

func settle() -> void:
    for frame in range(4):
        await process_frame

# A new art folder whose Goliath portraits are listed but cannot be read.
func make_broken_art() -> void:
    DirAccess.make_dir_recursive_absolute(broken_art.path_join("portraits"))
    DirAccess.make_dir_recursive_absolute(not_art)
    var manifest := FileAccess.open(broken_art.path_join("asset-pack.json"), FileAccess.WRITE)
    manifest.store_string(FileAccess.get_file_as_string(real_art.path_join("asset-pack.json")))
    manifest.close()
    var catalog: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(real_art.path_join("portraits/portraits.json")))
    var goliaths := {}
    for file in catalog:
        if String(file).begins_with("goliath-"):
            goliaths[file] = catalog[file]
            var junk := FileAccess.open(broken_art.path_join("portraits").path_join(file), FileAccess.WRITE)
            junk.store_string("not a png")
            junk.close()
    require(not goliaths.is_empty(), "The new art has Goliath portraits")
    var listed := FileAccess.open(broken_art.path_join("portraits/portraits.json"), FileAccess.WRITE)
    listed.store_string(JSON.stringify(goliaths))
    listed.close()

func open_asset_packs(creation: Control) -> Control:
    var escape := InputEventKey.new()
    escape.keycode = KEY_ESCAPE
    escape.pressed = true
    Input.parse_input_event(escape)
    await settle()
    creation.get_node("GameMenu/Menu/Options").pressed.emit()
    await settle()
    var choose: Button = creation.get_node("GameMenu/Options/Interface/Page/Choices/NewArtChoose")
    require(not choose.disabled, "The new art folder can be chosen on the party screen")
    # The background installer asks the same question before it enables a pack.
    require(creation.is_in_group("asset_pack_hosts") and creation.may_change_art(),
        "The art may change on the party screen")
    creation.asset_pack_enabled("POOLRAD")
    creation.get_node("GameMenu/Options/Tabs/Row/InterfaceTab").pressed.emit()
    await settle()
    var interface := creation.get_node("GameMenu/Options/Interface/Page/Choices")
    require(not interface.has_node("PortraitArt") and not interface.has_node("CombatArt")
        and not interface.has_node("WallArt"), "Asset Packs is the only artwork selector")
    var description := interface.get_node_or_null("NewArtDescription") as Label
    var status := interface.get_node_or_null("../NewArtStatus") as Label
    require(description != null and description.text.contains("optional artwork")
        and status != null and status.text.contains(" enabled"),
        "Interface always shows the pack description and the separate status")
    var button_bounds := choose.get_global_rect()
    var description_bounds := description.get_global_rect()
    var status_top := status.get_global_rect().position.y
    require(description_bounds.position.x >= button_bounds.end.x
        and description_bounds.position.y <= button_bounds.end.y
        and description_bounds.end.y >= button_bounds.position.y
        and status_top > maxf(button_bounds.end.y, description_bounds.end.y),
        "Pack status sits below the description row: %s, %s, %s" %
        [button_bounds, description_bounds, status.get_global_rect()])
    var packs := creation.get_node("GameMenu/AssetPacks")
    packs.set("_next_refresh", int(Time.get_unix_time_from_system()) + 86400)
    choose.pressed.emit()
    require(packs.is_visible_in_tree(), "Manage asset packs opens from Interface")
    return packs


func close_asset_packs(creation: Control, packs: Control) -> void:
    packs.get_node("%Back").pressed.emit()
    require(creation.get_node("GameMenu/Options/Interface/Page/Choices/NewArtChoose").has_focus(),
        "Back restores focus")
    await settle()
    creation.get_node("GameMenu/Options/Close").pressed.emit()
    creation.get_node("GameMenu/Menu/Resume").pressed.emit()
    await settle()


func choose_new_art(creation: Control, folder: String) -> void:
    var packs := await open_asset_packs(creation)
    packs.get_node("%File").dir_selected.emit(folder)
    if folder == not_art:
        require(packs.get_node("%Status").text.contains("asset-pack.json"), "Invalid folder explained")
    await close_asset_packs(creation, packs)

func shown_portrait(creation: Control) -> String:
    var shown: Texture2D = creation.get_node("PartyPanel/Portrait").texture
    return "none" if shown == null else shown.resource_name

func run_checks() -> void:
    require(not real_art.is_empty(), "OPENGOLD_NEW_ART_DIR names the new art")
    make_broken_art()
    OS.set_environment("OPENGOLD_NEW_ART_DIR", "")
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    var creation := current_scene as Control
    require(creation.has_node("PartyPanel"), "Original character assets load")
    await choose_new_art(creation, broken_art)
    var folder: Label = creation.get_node("GameMenu/Options/Interface/Page/NewArtStatus")
    require(folder.text.begins_with("1 enabled"), "Options shows the enabled count: " + folder.text)
    creation.get_node("Party").pressed.emit()
    creation.get_node("PartyPanel/Pool").pressed.emit()
    var choices: ItemList = creation.get_node("PoolModal/List")
    var selected := false
    for index in range(choices.item_count):
        choices.select(index)
        choices.item_selected.emit(index)
        if creation.get_node("PoolModal/Text").text.contains("Goliath"):
            selected = true
            break
    require(selected, "Pool supplies a Goliath")
    creation.get_node("PoolModal/Add").pressed.emit()
    creation.get_node("PoolModal/Close").pressed.emit()
    # A Goliath portrait that cannot load shows the original head and body,
    # composed with the Goliath's own head, on the party panel and in a fight.
    creation.get_node("PartyPanel/Roster").item_selected.emit(creation.get_node("PartyPanel/Roster").item_count - 1)
    await settle()
    require(shown_portrait(creation).begins_with("original-head-"),
            "A portrait that cannot load shows the original head and body: " + shown_portrait(creation))
    creation.call("start_check_fight")
    await settle()
    require(creation.has_node("CampaignCombat"), "Combat opens when a Goliath portrait must be composed")
    creation.get_node("CampaignCombat").queue_free()
    await settle()
    # A folder that is not the new art is refused with its reason.
    await choose_new_art(creation, not_art)
    require(folder.text.begins_with("1 enabled"), "Invalid folder preserves the previous order")
    # The real new art shows the new portrait at once.
    await choose_new_art(creation, real_art)
    require(shown_portrait(creation).ends_with(".png"),
            "Choosing the new art folder shows its portrait at once: " + shown_portrait(creation))
    var packs := await open_asset_packs(creation)
    packs.call("_tab", false, real_art)
    packs.get_node("%Disable").pressed.emit()
    await close_asset_packs(creation, packs)
    require(shown_portrait(creation).begins_with("original-head-"),
        "Disabling the working pack restores the original portrait: " + shown_portrait(creation))
    print("Portrait fallback checks passed: original portraits for art that cannot load, the new art folder chosen in Options")
    quit(0)
