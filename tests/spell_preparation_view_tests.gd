extends "original_creation_view_tests.gd"

func open_spell_plan(path: String) -> Window:
	await press(path)
	var modal := current_scene.get_node_or_null("SpellPreparation") as Window
	require(modal != null and modal.is_visible(), "The record opens its shared Spells dialog")
	return modal

func row_for(modal: Window, label: String) -> Button:
	for child in modal.get_node("%Rows").get_children():
		if child is Button and child.text == label:
			return child
	require(false, "The current spell level includes " + label)
	return null

func run_checks() -> void:
	root.gui_embed_subwindows = true
	root.size = Vector2i(1600, 1000)
	TranslationServer.set_locale("en")
	require(change_scene_to_file("res://scenes/character_creation.tscn") == OK, "Open character creation")
	await scene_changed
	var character_name: LineEdit = current_scene.get_node("Name")
	character_name.text = "Fara"
	character_name.text_changed.emit("Fara")
	await choose("Human")
	await press("Next")
	await choose("Cleric")
	await press("Next")
	await choose("Lawful Good")
	await press("Next")
	var attributes = current_scene.get_node("Attributes")
	await press(str(current_scene.get_path_to(attributes._buttons.Roll)))
	for step in range(3):
		await press("Next")
	var spells := current_scene.get_node_or_null("ReviewActions/Spells") as Button
	require(spells != null and spells.visible, "A cleric can plan spells from the character-creation review")
	var modal := await open_spell_plan("ReviewActions/Spells")
	var cure := row_for(modal, "Cure Light Wounds")
	cure.pressed.emit()
	var detail: Label = modal.get_node("%Details")
	require(detail.text.contains("1d8") and detail.custom_minimum_size.y >= 3 * detail.get_theme_font_size("font_size"),
		"The expanded detail pane shows the selected spell's actual healing dice")
	var rows: GridContainer = modal.get_node("%Rows")
	var at := cure.get_index()
	var ready: Label = rows.get_child(at + 1)
	var count: Label = rows.get_child(at + 2)
	require(ready.text == "0" and count.text == "0", "There are no memorized or planned copies before choosing")
	var options: HBoxContainer = rows.get_child(at + 3)
	options.get_node("More").pressed.emit()
	await settle()
	require(rows.get_child(at + 1).text == "0" and rows.get_child(at + 2).text == "1",
		"Plus changes planned copies while memorized copies stay the same")
	rows.get_child(at + 3).get_node("Less").pressed.emit()
	await settle()
	require(rows.get_child(at + 2).text == "0", "Minus takes a spell out of the next rest's plan")
	while not rows.get_child(at + 3).get_node("More").disabled:
		rows.get_child(at + 3).get_node("More").pressed.emit()
		await settle()
	var count_at_limit := int(rows.get_child(at + 2).text)
	require(count_at_limit >= 1, "The plan fills at least one Original Rules preparation slot")
	modal.get_node("%Close").pressed.emit()
	await settle()
	require(not modal.visible, "Closing keeps the planned preparation")
	await press("AddParty")
	modal = await open_spell_plan("PartyPanel/Spells")
	cure = row_for(modal, "Cure Light Wounds")
	rows = modal.get_node("%Rows")
	require(int(rows.get_child(cure.get_index() + 2).text) == count_at_limit,
		"Joining the party carries the plan forward to the roster's record")
	print("Shared spell preparation view passed")
	quit(0)
