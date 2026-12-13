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

func press(path: String) -> void:
	var button: Button = current_scene.get_node(path)
	require(button.visible and not button.disabled, "Unavailable control: " + path)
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
	list.select(found)
	list.item_selected.emit(found)
	await settle()

func page_title() -> String:
	return current_scene.get_node("PageTitle").text

func palette(key: String) -> Color:
	return current_scene.get_theme_color(key, "OpenGoldPalette")

# A modifier is yellow when it helps the character and red when it hurts,
# signed either way; no change stays plain (#822, UI style guide 6.2).
func require_tint(label: Label, benefit: int, what: String) -> void:
	if benefit == 0:
		require(not label.has_theme_color_override("font_color"), what + " is plain")
	else:
		require(label.get_theme_color("font_color") == palette("score_positive" if benefit > 0 else "score_negative"), what + " shows whether it helps")
		require(label.text.begins_with("+") or label.text.begins_with("-"), what + " keeps its sign")

func require_effect_tints(page) -> void:
	for entry in page._data.effects:
		var helps: int = -1 if entry[2].begins_with("-") else 1
		if String(entry[1]).begins_with("Armor Class"):
			helps = -helps
		require(entry[3] == helps, "An effect helps by what it does, not its sign: " + str(entry))
	for label in page.get_node("%Effects").find_children("*", "Label", true, false):
		if label.text.begins_with("+") or (label.text.begins_with("-") and label.text.length() > 1):
			require(label.has_theme_color_override("font_color"), "Every modifier is coloured: " + label.text)

# Lowering a score frees a point, counted beside the budget (#822).
func check_moved_point(page) -> void:
	require_tint(page._rows[0].get_child(2), 1, "A spent point")
	require_effect_tints(page)
	var lowered := -1
	for i in [4, 3, 5]:
		if not page._arrow(i, false).disabled:
			lowered = i
			break
	require(lowered >= 0, "A score can be lowered")
	page._arrow(lowered, false).pressed.emit()
	await settle()
	require(page._data.remaining == "3" and page._data.remaining_of == "of 3 + 1 reclaimed", "A freed point is counted beside the budget: " + page._data.remaining_of)
	require_tint(page._rows[lowered].get_child(2), -1, "A reclaimed point")
	page._arrow(lowered, true).pressed.emit()
	await settle()
	require(page._data.remaining_of == "of 3", "Raising it again uses the freed point")
	require_tint(page._rows[lowered].get_child(2), 0, "No points")

func hit_point_bonus(page) -> int:
	for entry in page._data.effects:
		if entry[1] == "Hit point bonus":
			return int(entry[2])
	return 0

# The budget row sits under the scores, before the effects even when the
# tables stack, and shows the hit points, which follow Constitution (#825).
func check_budget_row(page) -> void:
	page._buttons.Roll.grab_focus()
	await settle()
	var budget: Control = page._budget
	var charisma: Control = page._rows[5].get_parent()
	require(page._hit_points.visible and page._hit_points.get_child(1).text == page._data.hp and page._data.hp.is_valid_int(), "The hit points show beside the budget: " + page._data.hp)
	for percent in [100, 200]:
		root.get_node("DisplayLayout").set_text_size(percent)
		await settle()
		var below := charisma.get_global_rect().end.y
		require(budget.get_global_rect().position.y >= below and budget.get_global_rect().position.y - below < 40, "The budget row follows Charisma at %d%%" % percent)
		require(is_equal_approx(budget.get_global_rect().position.x, page.get_node("%ScoresColumn").get_global_rect().position.x), "The budget row starts under the scores")
		require(page._roll_note.get_global_rect().position.y >= budget.get_global_rect().end.y, "Roll again's note is under its row")
		require(page.get_node("%EffectsPanel").get_global_rect().position.y >= page._roll_note.get_global_rect().end.y or percent == 100, "The effects follow the budget when the tables stack")
	root.get_node("DisplayLayout").set_text_size(100)
	await settle()
	for tries in 400:
		if page._data.rows[2][3] == "15" and not page._arrow(2, true).disabled:
			break
		page._buttons.Roll.pressed.emit()
	require(page._data.rows[2][3] == "15", "No Constitution 15 rolled")
	var hit_points := int(page._data.hp)
	var bonus := hit_point_bonus(page)
	page._arrow(2, true).pressed.emit()
	await settle()
	require(hit_point_bonus(page) != bonus, "Constitution 16 changes the hit point bonus")
	require(int(page._data.hp) - hit_points == hit_point_bonus(page) - bonus and page._hit_points.get_child(1).text == page._data.hp, "The hit points follow Constitution")
	page._arrow(2, false).pressed.emit()
	await settle()

# On the stacked page at 200% text, adjusting a score pins the budget row and
# that score's effects to the bottom of the window, below the score (#824).
func check_pinned_strip(page) -> void:
	root.get_node("DisplayLayout").set_text_size(200)
	await settle()
	var strength: Control = page._rows[0].get_child(3)
	strength.grab_focus()
	await settle()
	var strip: Control = page._pinned
	var window: Rect2 = current_scene.get_global_rect()
	require(strip.visible and strip.is_ancestor_of(page._budget), "Adjusting Strength pins the budget row")
	require(is_equal_approx(strip.get_global_rect().end.y, window.end.y), "The strip sits at the bottom of the window")
	require(strength.get_global_rect().end.y <= strip.get_global_rect().position.y and strength.get_global_rect().position.y >= window.position.y, "The score being adjusted stays in view above the strip")
	var effects: Array = page._effects_by_ability().get(0, [])
	require(page._pinned_effects.get_parent().visible == not effects.is_empty(), "The strip shows Strength's effects when it has any")
	if not effects.is_empty():
		require(page._pinned_effects.get_child(1).get_meta("ability") == 0, "The strip's effects are Strength's")
	page._buttons.Roll.grab_focus()
	await settle()
	require(strip.visible, "Roll again in the strip keeps it pinned")
	page._buttons.Back.grab_focus()
	await settle()
	require(not strip.visible and page._budget.get_parent() == page.get_node("%ScoresColumn") and page._budget.get_index() == 1, "Leaving the scores puts the budget row back under them")
	root.get_node("DisplayLayout").set_text_size(100)
	await settle()

func set_difficulty(value: String) -> void:
	var path := OS.get_environment("OPENGOLD_SETTINGS_FILE")
	var settings := ConfigFile.new()
	settings.load(path)
	settings.set_value("game", "difficulty", value)
	require(settings.save(path) == OK, "Cannot set the difficulty")

# A human fighter on a fresh creation screen, rolled at a difficulty.
func roll_fighter(difficulty: String):
	set_difficulty(difficulty)
	change_scene_to_file("res://scenes/character_creation.tscn")
	await settle()
	var name: LineEdit = current_scene.get_node("Name")
	name.text = "Rowan"
	name.text_changed.emit(name.text)
	await choose("Human")
	await press("Next")
	await choose("Fighter")
	await press("Next")
	await choose("Lawful Good")
	await press("Next")
	var page = current_scene.get_node("Attributes")
	await press("Attributes/Main/Scroll/Body/Tables/ScoresColumn/Budget/Roll")
	return page

# Hard gives no points: the budget says how to free one (#822).
func check_hard() -> void:
	var page = await roll_fighter("hard")
	require(page._data.remaining == "0" and page._data.remaining_of == "(lower a score to free a point)", "Hard says how to get a point: " + page._data.remaining_of)
	var lowered := -1
	for i in 6:
		require(page._arrow(i, true).disabled, "Nothing to spend on Hard yet")
		if lowered < 0 and not page._arrow(i, false).disabled:
			lowered = i
	page._arrow(lowered, false).pressed.emit()
	await settle()
	require(page._data.remaining == "1" and page._data.remaining_of == "of 1 reclaimed", "The freed point can be spent: " + page._data.remaining_of)

# Nightmare deducts: raising Strength restores a deduction (#822).
func check_nightmare() -> void:
	var page = await roll_fighter("nightmare")
	require(page._data.remaining == "3" and page._data.remaining_of == "of 3", "Three points to deduct, of three")
	for tries in 3000:
		var strength: String = page._data.rows[0][3]
		if strength.begins_with("18/") and (strength == "18/00" or int(strength.split("/")[1]) > 20):
			break
		page._buttons.Roll.pressed.emit()
	require(String(page._data.rows[0][3]).begins_with("18/"), "No exceptional Strength rolled")
	page._arrow(0, false).pressed.emit()
	await settle()
	require(page._data.remaining_of == "of 3" and page._data.compare[0][0] == "After restoring 1 point", "Raising a deducted score restores it: " + str(page._data.compare))
	require_tint(page._rows[0].get_child(2), -1, "A deducted point")
	var better: Label = page.get_node("%Details").get_child(0).get_child(0).get_child(1).get_child(0).get_child(4)
	require(better.text == page._data.compare[0][4], "The comparison's damage cell")
	var current_damage := int(page._data.compare[1][4])
	require_tint(better, signi(int(better.text) - current_damage), "A better or worse result than the current one")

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
	name.text = "Tordek"
	name.text_changed.emit(name.text)
	await settle()
	await choose("Dwarf")
	await press("Next")
	require(page_title() == "Class", "The class follows the race")
	await capture("class")
	require(choices.is_item_disabled(item("Magic-User")) and not choices.is_item_disabled(item("Fighter/Thief")), "A dwarf may not be a magic-user, but may be a fighter/thief")
	await choose("Fighter/Thief")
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
	var path := "Attributes/Main/"
	# The Final score column keeps its place and width through the first roll (#837).
	var final_header: Control = page._score_header.get_child(3)
	var final_before := final_header.get_global_rect()
	await press(str(current_scene.get_path_to(page._buttons.Roll)))
	require(final_header.get_global_rect().is_equal_approx(final_before), "The Final score column moved on the first roll: %s, then %s" % [final_before, final_header.get_global_rect()])
	var strength: Control = page._rows[0].get_child(3)
	require(strength.get_node("Field/Value").text != "—", "The roll shows a final score")
	require(page._buttons.Roll.text == "Roll again", "The character can be rolled again")
	require(not page._buttons.Next.disabled and page._prompt.text == "3 unspent points will be lost.", "Normal points are optional: " + page._prompt.text)
	require(page._roll_note.text.contains("starting money"), "Roll again says what it rerolls")
	require(page._data.effect_header[1] == "Effect", "The effects cover more than combat")
	for entry in page._data.effects:
		require(entry[2] != "0" and entry[2] != "+0", "Only modifiers that change something are listed: " + str(entry))
	# The selected score is marked on its whole row, as a chosen list row is;
	# keyboard focus is a ring on the focused control only (#821).
	var strength_row: Control = page._rows[0].get_parent()
	page._buttons.Roll.grab_focus()
	await settle()
	require(strength_row.get_meta("selected") and not strength.has_focus(), "Strength stays selected while Roll again has focus")
	require(strength.get_node("Field").theme_type_variation == "AttributeField", "The selected field looks like any other field")
	require(strength.get_node("Field").show_behind_parent and strength.get_node("Buttons").show_behind_parent, "The focus ring shows over the field and arrows")
	page._rows[1].get_child(3).grab_focus()
	await settle()
	require(page._rows[1].get_parent().get_meta("selected") and not strength_row.get_meta("selected"), "Focusing Dexterity selects its row")
	var up: Button = strength.get_node("Buttons/Raise")
	require(not up.disabled, "A fighter can spend a point on Strength")
	up.pressed.emit()
	await settle()
	require(page._data.remaining == "2" and page._data.remaining_of == "of 3", "One point spent")
	await check_moved_point(page)
	strength.grab_focus()
	var down := InputEventKey.new()
	down.keycode = KEY_DOWN
	down.pressed = true
	root.push_input(down)
	await settle()
	require(page._data.remaining == "3", "Down returns the point")
	up.pressed.emit()
	await press(str(current_scene.get_path_to(page._buttons.Roll)))
	require(page._data.remaining == "3", "Reroll restores the budget")
	await check_budget_row(page)
	await check_pinned_strip(page)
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
	await press("Next")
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
	await check_hard()
	await check_nightmare()
	print("Original creation view passed")
	quit(0)
