extends "original_creation_view_tests.gd"

const HERO := "Pool Hero"
const EXPECTED := "user://pool-expected.json"

func names(list: ItemList) -> Array[String]:
	var result: Array[String] = []
	for index in list.item_count:
		result.append(list.get_item_text(index))
	return result

func choose_pool(index: int) -> void:
	var list: ItemList = current_scene.get_node("PoolModal/List")
	list.select(index)
	list.item_selected.emit(index)
	await settle()

func art_fingerprint(sheet: Control, name: String) -> String:
	var art: Control = sheet.find_child(name, true, false)
	var texture: Texture2D = art.texture_normal if art is TextureButton else art.texture
	return texture.get_image().get_data().hex_encode().sha256_text()

func create_character() -> void:
	var name: LineEdit = current_scene.get_node("Name")
	name.text = HERO
	name.text_changed.emit(HERO)
	await choose("Dwarf")
	await press("Next")
	await choose("Fighter")
	await press("Next")
	await choose("Chaotic Neutral")
	await press("Next")
	var attributes = current_scene.get_node("Attributes")
	await press(str(current_scene.get_path_to(attributes._buttons.Roll)))
	for step in range(3):
		await press("Next")

func save_from_full_party() -> void:
	await press("PartyPanel/Pool")
	var templates: int = current_scene.get_node("PoolModal/List").item_count
	for index in range(6):
		await choose_pool(index)
		await press("PoolModal/Add")
	await press("PoolModal/Close")
	var roster: ItemList = current_scene.get_node("PartyPanel/Roster")
	var previous := names(roster)
	require(previous.size() == 6, "Fill all six player-character slots")
	var exported := previous.back() as String
	var menu: MenuButton = current_scene.get_node("PartyPanel/MemberMenu")
	var popup := menu.get_popup()
	popup.about_to_popup.emit()
	for index in popup.item_count:
		if popup.get_item_text(index) == "Export character":
			require(not popup.is_item_disabled(index), "The selected Player Character can be exported")
			popup.id_pressed.emit(popup.get_item_id(index))
			await settle()
			break
	await press("PartyPanel/ActionRow1/Create")
	await create_character()
	var sheet: Control = current_scene.get_node("OriginalSheet")
	require(sheet.visible and sheet.sheet_text().contains(HERO), "Open the completed character's review")
	var appearance := {"portrait": art_fingerprint(sheet, "Portrait"),
		"combat": art_fingerprint(sheet, "CombatIcon"), "exported": exported, "templates": templates}
	var add: Button = current_scene.get_node("AddParty")
	require(add.disabled or not add.visible, "Adding to a full party is unavailable")
	var save := current_scene.get_node_or_null("AddPool") as Button
	require(save != null and save.is_visible_in_tree() and not save.disabled,
		"Saving the completed character to the pool is available with a full party")
	require(save.tooltip_text.contains("Key: P") and save.tooltip_text.contains("new party"),
		"The Save button explains the pool and its screen-local shortcut")
	root.gui_release_focus()
	await tap(KEY_P)
	require(save.disabled and names(roster) == previous,
		"Saving the draft leaves all six original party members in place")
	require(DirAccess.get_directories_at("user://character-pool").size() == 2,
		"The draft and the export were written as two independent records")
	var expected := FileAccess.open(EXPECTED, FileAccess.WRITE)
	require(expected != null, "Remember what another launch should recover")
	expected.store_string(JSON.stringify(appearance))
	expected.close()

func retrieve_after_restart() -> void:
	var expected: Dictionary = JSON.parse_string(FileAccess.get_file_as_string(EXPECTED))
	var roster: ItemList = current_scene.get_node("PartyPanel/Roster")
	require(roster.item_count == 0, "Start a new party in a fresh process")
	await press("PartyPanel/Pool")
	var list: ItemList = current_scene.get_node("PoolModal/List")
	var templates := int(expected["templates"])
	require(list.item_count == templates + 2, "One pool contains both saved characters and the original templates")
	for character in [HERO, expected["exported"]]:
		var saved_index := -1
		for index in range(templates, list.item_count):
			if list.get_item_text(index).ends_with(" / " + character):
				saved_index = index
		require(saved_index >= templates, "The saved entry is available to import: " + character)
		if character == HERO:
			require(list.get_item_text(saved_index).begins_with("Fighter"),
				"The record keeps the draft's original class")
		await choose_pool(saved_index)
		if character == HERO:
			require(current_scene.get_node("PoolModal/Sheet").sheet_text().contains("Dwarf"),
				"The saved character keeps the draft's original race")
		var add: Button = current_scene.get_node("PoolModal/Add")
		require(not add.disabled and add.text == "Import character", "Import the saved entry")
		await press("PoolModal/Add")
		require(add.disabled, "The same pool entry cannot be added twice")
	require(roster.item_count == 2 and roster.get_item_text(0).contains(HERO) and
		roster.get_item_text(1).contains(expected["exported"]),
		"Both characters join the new compatible party")
	await press("PoolModal/Close")
	roster.select(0)
	roster.item_selected.emit(0)
	await settle()
	var sheet: Control = current_scene.get_node("PartyPanel/CharacterSheet")
	require(sheet.sheet_text().contains("Fighter 1") and sheet.sheet_text().contains("Chaotic Neutral"),
		"The imported character keeps the draft's level, class and alignment")
	require(art_fingerprint(sheet, "Portrait") == expected["portrait"] and
		art_fingerprint(sheet, "CombatIcon") == expected["combat"],
		"The imported draft uses the exact portrait and combat art from the review page")

func run_checks() -> void:
	root.size = Vector2i(1600, 1000)
	root.gui_embed_subwindows = true
	TranslationServer.set_locale("en")
	require(change_scene_to_file("res://scenes/character_creation.tscn") == OK, "Open character creation")
	await scene_changed
	await press("Party")
	if OS.get_cmdline_user_args().has("--restore-pool"):
		await retrieve_after_restart()
		print("Character Pool restart passed")
	else:
		await save_from_full_party()
		print("Character Pool save passed")
	quit(0)
