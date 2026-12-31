extends "town_sheet_view_tests.gd"

const PROFILE := preload("asset_pack_test_support.gd")
const OUTLINE := "choose-portrait"
var pack_folder := ""


func test_pack() -> String:
    var published := OS.get_environment("OPENGOLD_TEST_PORTRAIT_PACK")
    if not published.is_empty():
        return published
    var folder := OS.get_environment("OPENGOLD_SETTINGS_FILE").get_base_dir().path_join("test-portraits")
    var art := folder.path_join("portraits")
    require(DirAccess.make_dir_recursive_absolute(art) == OK, "Create a local portrait pack")
    var manifest := {"format": "opengold-asset-pack-v1", "name": "Test portraits",
        "id": "test-portraits", "games": ["POOLRAD"]}
    var index := {}
    for entry in [["man.png", "Male", Color.DARK_CYAN], ["woman.png", "Female", Color.ORANGE_RED]]:
        var image := Image.create_empty(64, 64, false, Image.FORMAT_RGB8)
        image.fill(entry[2])
        require(image.save_png(art.path_join(entry[0])) == OK, "Write the test portrait")
        index[entry[0]] = {"Race": "Human", "Class": "Fighter", "Gender": entry[1]}
    require(FileAccess.open(folder.path_join("asset-pack.json"), FileAccess.WRITE)
        .store_string(JSON.stringify(manifest)), "Write the pack manifest")
    require(FileAccess.open(art.path_join("portraits.json"), FileAccess.WRITE)
        .store_string(JSON.stringify(index)), "Write the portrait index with no half-elf")
    return folder


func switch_pack(enabled: bool) -> void:
    require(PROFILE.set_enabled(pack_folder, enabled), "Change the enabled pack")
    current_scene.asset_pack_enabled("POOLRAD")
    await settle(20)


func load_party(slot: String, source := "") -> void:
    var file := save_path(slot)
    if not source.is_empty():
        DirAccess.make_dir_recursive_absolute(file.get_base_dir())
        remember(file)
        require(FileAccess.open(file, FileAccess.WRITE)
            .store_buffer(FileAccess.get_file_as_bytes(source)), "Write the existing party's save")
    change_scene_to_file("res://scenes/character_creation.tscn")
    await settle()
    await press("Party")
    await load_fixture_slot(slot)
    await press("PartyPanel/ActionRow2/Explore")
    await settle(20)
    # The player can change packs after dismissing Rolf's arrival event.
    var town := current_scene.get_node("CampaignTown")
    var proceed: Button = town.get_node("%Continue")
    var choices: ItemList = town.get_node("%Choices")
    var save: Button = current_scene.get_node("GameMenu/Menu/QuickSave")
    var deadline := Engine.get_process_frames() + 5 * 60 * 60
    await press("CampaignTown/%Menu")
    while save.disabled and Engine.get_process_frames() < deadline:
        await press("GameMenu/Menu/Resume")
        if proceed.is_visible_in_tree() and not proceed.disabled:
            if choices.is_visible_in_tree() and choices.item_count == 2:
                choices.select(1)
                choices.item_selected.emit(1)
            proceed.pressed.emit()
        await settle()
        await press("CampaignTown/%Menu")
    require(not save.disabled, "The arrival event finishes")
    await press("GameMenu/Menu/Resume")


func save_path(slot: String) -> String:
    return ProjectSettings.globalize_path("user://saves/" + slot.to_utf8_buffer().hex_encode() + ".ogs")


func remember(file: String) -> void:
    for suffix in ["", ".bak"]:
        if not originals.has(file + suffix):
            originals[file + suffix] = FileAccess.get_file_as_bytes(file + suffix) \
                if FileAccess.file_exists(file + suffix) else null


func shown() -> String:
    return (portrait() as TextureButton).texture_normal.resource_name


func open_picker(using_pack: bool) -> void:
    await click(portrait())
    require(not dialog().visible and not current_scene.get_node("CampaignTown").visible,
        "The shared picker opens over the game and the record")
    var back: Button = current_scene.get_node("Back")
    require(back.is_visible_in_tree() and not current_scene.get_node("Next").is_visible_in_tree()
        and not current_scene.get_node("Restart").is_visible_in_tree(),
        "The record picker offers Back without wizard navigation")
    require(current_scene.get_node("PortraitScroll").is_visible_in_tree() == using_pack
        and current_scene.get_node("OriginalParts").is_visible_in_tree() != using_pack,
        "The shared page shows the expected portrait choices")


func enter_pack_options() -> void:
    await tap(KEY_ESCAPE)
    await press("GameMenu/Menu/Options")
    await press("GameMenu/Options/Tabs/Row/InterfaceTab")
    var packs: Control = current_scene.get_node("GameMenu/AssetPacks")
    packs.set("_next_refresh", int(Time.get_unix_time_from_system()) + 86400)
    await press("GameMenu/Options/Interface/Page/Choices/NewArtChoose")
    require(packs.visible, "Manage asset packs opens from Interface")
    packs.get_node("%Local").pressed.emit()
    await settle()
    packs.get_node("%File").dir_selected.emit(pack_folder)
    packs.get_node("%File").hide()
    await settle()
    packs.get_node("%Back").pressed.emit()
    await settle()
    await press("GameMenu/Options/Close")
    await press("GameMenu/Menu/Resume")


func run_checks() -> void:
    require(not fixture.is_empty(), "--sheet-fixture required")
    OS.set_environment("OPENGOLD_NEW_ART_DIR", "")
    root.gui_embed_subwindows = true
    pack_folder = test_pack()
    await load_party("Portrait fixture", fixture)
    require((await open(0)).contains("Half-Elf"), "The saved member is a half-elf")
    var original := shown()
    require(original.begins_with("original-head-"), "The half-elf starts with their saved original art")
    await close()
    await open(1)
    require(shown() == OUTLINE, "A missing saved original shows the outline with no pack")
    var silhouette := (portrait() as TextureButton).texture_normal.get_image()
    var center := Vector2i(Vector2(silhouette.get_size()) * 0.5)
    require(silhouette.get_pixel(0, 0).a == 0.0
        and silhouette.get_pixelv(center).a > 0.9,
        "The fallback portrait has a silhouette on a transparent background")
    await close()

    await enter_pack_options()
    await open(0)
    require(shown() == OUTLINE, "Activating a pack must not assign a half-elf a portrait")
    require(shows_label("Select new character portrait"), "The record shows the outline's invitation")
    var hover: String = portrait().get_tooltip(Vector2.ONE)
    require(hover.contains("Open the Character Record to choose a portrait.")
        and hover.begins_with(member(0).get("_card")["vitals"]),
        "The outline explains the next step and keeps the character status")
    await open_picker(true)
    for name in ["PortraitGender", "PortraitClass", "PortraitRace"]:
        var filter: OptionButton = current_scene.get_node(name)
        filter.select(0)
        filter.item_selected.emit(0)
    await settle()
    var grid := current_scene.get_node("PortraitScroll/PortraitSheet")
    var count := 2 if OS.get_environment("OPENGOLD_TEST_PORTRAIT_PACK").is_empty() else 972
    require(grid.get("_files").size() == count, "The shared grid browses every available portrait")
    await press("Back")
    require(dialog().visible and shown() == OUTLINE, "Back returns to the same outline after filtering")
    await open_picker(true)
    for name in ["PortraitGender", "PortraitRace"]:
        var filter: OptionButton = current_scene.get_node(name)
        filter.select(0)
        filter.item_selected.emit(0)
    await settle()
    var file: String = grid.get("_files")[0]
    grid.portrait_chosen.emit(0)
    await settle()
    await tap(KEY_ESCAPE)
    require(dialog().visible and shown() == file.get_file(), "Escape keeps the explicitly chosen portrait")
    await close()
    await open(1)
    require(shown() == OUTLINE, "The other member has not selected a pack portrait")
    await close()

    await switch_pack(false)
    await open(0)
    require(shown() == original, "Disabling the pack restores the half-elf's own DOS portrait")
    await open_picker(false)
    await press("OriginalParts/BodyNext")
    await tap(KEY_ESCAPE)
    require(dialog().visible and shown().begins_with("original-head-") and shown() != original,
        "Original head/body changes use the shared picker")
    original = shown()
    await close()
    await open(1)
    require(shown() == OUTLINE, "An unavailable original falls back to the outline")
    await open_picker(false)
    require(current_scene.get_node("PortraitIdentity").text == "Morgan - Human - Fighter",
        "The portrait picker heading shows one class for a single-class character")
    await press("Back")
    require(dialog().visible and shown() == OUTLINE, "Closing the original picker leaves the outline")
    await close()

    await switch_pack(true)
    await open(0)
    require(shown() == file.get_file(), "Re-enabling restores the chosen pack portrait")
    await close()
    var quick := save_path("Quick save")
    remember(quick)
    var previous := FileAccess.get_file_as_bytes(quick) if FileAccess.file_exists(quick) else PackedByteArray()
    await tap(KEY_F5)
    require(await SAVE_COMPLETION.wait_for_write(self, quick, previous), "The campaign saves both choices")
    await load_party("Quick save")
    await open(0)
    require(shown() == file.get_file(), "The pack portrait survived reload")
    await close()
    await switch_pack(false)
    await open(0)
    require(shown() == original, "The updated original portrait also survived reload")
    await close()
    restore_files()
    print("Portrait fallback checks passed")
    quit(0)
