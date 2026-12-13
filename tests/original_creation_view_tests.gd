extends SceneTree

# Making a character under the original rules on the real creation screen, as
# a player clicks it: the original's pages in its order, a class its race
# allows, an alignment its class allows, the roll kept or rolled again, and the
# sheet with the original's numbers. Run with --original-rules.

var captures := ""

func _initialize() -> void:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--capture-to="):
			captures = arg.trim_prefix("--capture-to=")
	call_deferred("run_checks")

# Saves the screen when run by hand with --capture-to=<folder>.
func capture(name: String) -> void:
	if captures.is_empty(): return
	DirAccess.make_dir_recursive_absolute(captures)
	await RenderingServer.frame_post_draw
	require(root.get_texture().get_image().save_png(captures.path_join(name + ".png")) == OK, "Cannot save screenshot")

func require(condition: bool, message: String) -> void:
	if not condition:
		push_error(message)
		quit(1)
		assert(condition, message)

func settle() -> void:
	for frame in range(6):
		await process_frame

func click(control: Control) -> void:
	require(control.is_visible_in_tree(), "Hidden control: " + control.name)
	var point := control.get_global_rect().get_center()
	var motion := InputEventMouseMotion.new()
	motion.position = point
	root.push_input(motion, true)
	for down in [true, false]:
		var event := InputEventMouseButton.new()
		event.button_index = MOUSE_BUTTON_LEFT
		event.position = point
		event.pressed = down
		root.push_input(event, true)
		await process_frame
	await settle()

func key(code: Key) -> void:
	for pressed in [true, false]:
		var event := InputEventKey.new()
		event.keycode = code
		event.pressed = pressed
		root.push_input(event)
		await process_frame
	await settle()

func press(path: String) -> void:
	var button: Button = current_scene.get_node(path)
	require(button.visible and not button.disabled, "Unavailable control: " + path)
	if current_scene.get_node("OriginalChoices").visible:
		await click(button)
	else:
		button.pressed.emit()
		await settle()

func item(text: String) -> int:
	var list: ItemList = current_scene.get_node("Choices")
	for i in range(list.item_count):
		if list.get_item_text(i) == text:
			return i
	return -1

func choose(text: String) -> void:
	var list: ItemList = current_scene.get_node("Choices")
	var found := item(text)
	require(found >= 0 and not list.is_item_disabled(found), "Missing choice: " + text)
	var panel = current_scene.get_node("OriginalChoices")
	var row: Button = panel._rows[found]
	panel.get_node("%List").ensure_control_visible(row)
	await settle()
	await click(row)
	require(list.is_selected(found) and row.button_pressed and panel._current == found, "Select " + text)

func page_title() -> String:
	return current_scene.get_node("PageTitle").text

func run_checks() -> void:
	change_scene_to_file("res://scenes/character_creation.tscn")
	await settle()
	root.size = Vector2i(1120, 800)
	await settle()
	var steps: String = current_scene.get_node("Steps").text
	require(steps.find("2. Class") >= 0 and steps.find("3. Alignment") >= 0 and steps.find("4. Attributes") >= 0 and steps.find("Training") < 0, "The original's pages in its order: " + steps)
	var choices: ItemList = current_scene.get_node("Choices")
	require(choices.item_count == 6 and item("Half-Elf") >= 0, "The original's six races")
	var name: LineEdit = current_scene.get_node("Name")
	var panel = current_scene.get_node("OriginalChoices")
	require(name.has_focus() and current_scene.get_node("Next").disabled, "Start by entering a name")
	name.text = "Tordek"
	name.text_changed.emit(name.text)
	await settle()
	var dwarf: Button = panel._rows[item("Dwarf")]
	var adjustment: String = panel._data.options[item("Dwarf")].adjustment
	require(adjustment.contains("CON +1") and adjustment.contains("CHA -1"), "Dwarf roll adjustments")
	dwarf.grab_focus()
	await key(KEY_DOWN)
	require(choices.is_selected(item("Elf")) and panel._data.preview.has("Magic-User"), "Arrow selects Elf and updates classes")
	await choose("Dwarf")
	require(panel._data.preview.has("Fighter/Thief") and not panel._data.preview.has("Magic-User"), "Dwarf previews legal classes")
	await press("Next")
	require(page_title() == "Class", "The class follows the race")
	await capture("class")
	require(choices.is_item_disabled(item("Magic-User")) and not choices.is_item_disabled(item("Fighter/Thief")), "A dwarf may not be a magic-user, but may be a fighter/thief")
	var mage := item("Magic-User")
	var alternatives: PackedStringArray = panel._data.options[mage].alternatives
	require(not panel._rows.has(mage) and alternatives.has("Elf") and not alternatives.has("Dwarf"), "Blocked classes show eligible races")
	await choose("Fighter/Thief")
	require(panel._data.components.size() == 2 and panel._data.preview.has("Chaotic Neutral") and not panel._data.preview.has("Lawful Good"), "Both classes and allowed alignments")
	await press("Back")
	require(name.text == "Tordek" and choices.is_selected(item("Dwarf")), "Back preserves identity")
	await press("Next")
	require(choices.is_selected(item("Fighter/Thief")), "Class retained on return")
	var display = root.get_node("DisplayLayout")
	display.set_text_size(200)
	await settle()
	var nav: Control = panel.get_node("%Navigation")
	for path in ["Party", "Restart", "Back", "Next"]:
		var bounds: Rect2 = current_scene.get_node(path).get_global_rect()
		require(nav.get_global_rect().grow(1).encloses(bounds), path + " stays in footer at 200%")
	var details: ScrollContainer = panel.get_node("%Details")
	await key(KEY_TAB)
	require(details.has_focus(), "Tab reaches scrollable class details")
	await key(KEY_PAGEDOWN)
	require(details.scroll_vertical > 0, "Keyboard can read the rest of the class preview")
	display.set_text_size(100)
	await settle()
	await press("Next")
	require(page_title() == "Alignment", "The alignment follows the class")
	require(choices.is_item_disabled(item("Lawful Good")) and choices.is_item_disabled(item("Chaotic Good")), "A thief is never lawful or chaotic good")
	await choose("Chaotic Neutral")
	await press("Next")
	require(page_title() == "Attributes", "The roll follows the alignment")
	var next: Button = current_scene.get_node("Next")
	require(next.disabled, "The character must be rolled first")
	require(not current_scene.get_node("Background").visible and not current_scene.get_node("Dice0").visible, "No background or dice to assign")
	var page = current_scene.get_node("Attributes")
	var path := "Attributes/Columns/Main/"
	await press(path + "Budget/Roll")
	var strength: Control = page._rows[0].get_child(3)
	require(strength.get_node("Field/Value").text != "—", "The roll shows a final score")
	require(page._buttons.Roll.text == "Roll again", "The character can be rolled again")
	require(page._buttons.Next.disabled, "Spend the Normal budget before leaving")
	var up: Button = strength.get_node("Buttons/Raise")
	require(not up.disabled, "A fighter can spend a point on Strength")
	up.pressed.emit()
	await settle()
	require(page._data.remaining == "2 of 3", "One point spent")
	strength.grab_focus()
	var down := InputEventKey.new()
	down.keycode = KEY_DOWN
	down.pressed = true
	root.push_input(down)
	await settle()
	require(page._data.remaining == "3 of 3", "Down returns the point")
	up.pressed.emit()
	await press(path + "Budget/Roll")
	require(page._data.remaining == "3 of 3", "Reroll restores the budget")
	await capture("roll")
	if not captures.is_empty():
		root.size = Vector2i(1920,1080)
		await settle()
		await capture("wide")
		root.size = Vector2i(1120,800)
		await settle()
	for i in 3:
		up.pressed.emit()
		await settle()
	require(not page._buttons.Next.disabled and up.disabled, "Normal uses three points")
	await press(path + "Actions/Next")
	require(page_title() == "Combat appearance", "No training or spells: the icon follows the roll, not " + page_title())
	await press("Next")
	await press("Next")
	await capture("sheet")
	var sheet: String = current_scene.get_node("Description").get_parsed_text()
	for shown in ["Tordek", "Fighter/Thief", "THAC0", "Saving throws", "Breath weapon", "Thief skills", "Age"]:
		require(sheet.contains(shown), "The sheet shows the original's " + shown + ":\n" + sheet)
	await press("AddParty")
	var roster: ItemList = current_scene.get_node("PartyPanel/Roster")
	require(roster.item_count == 1, "The character joins the party")
	print("Original creation view passed")
	quit(0)
