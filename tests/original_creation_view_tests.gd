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

func canvas_page() -> Rect2:
	return current_scene.get_node("CreationCanvas")._page()

# The stacked page (used at 1600 wide and narrower) places this art in its own
# row, inside the page's panel, where the canvas draws it.
func require_placed_in_page(bounds: String) -> void:
	var control: Control = current_scene.get_node(bounds)
	require(control.visible and control.has_meta("scrollable_form_field") and canvas_page().encloses(control.get_rect()),
		"The stacked page places " + bounds + " inside its panel: " + str(control.get_rect()) + " in " + str(canvas_page()))

# At 1120 wide the page stacks its rows. Its panel encloses the title and
# instruction, and the race's portrait has a row of its own inside it.
func check_stacked_panel() -> void:
	for text in ["PageTitle", "Instructions"]:
		require(canvas_page().encloses(current_scene.get_node(text).get_rect()),
			"The stacked page's panel encloses its " + text)
	require_placed_in_page("RacePortraitBounds")

# At 1120 wide the title stays as much bigger than the instruction as at
# 1920 x 1080 (25 and 16 px), and the instruction is not under 16 px.
func check_stacked_text_sizes() -> void:
	var title_size: int = current_scene.get_node("PageTitle").get_theme_font_size("font_size")
	var instruction_size: int = current_scene.get_node("Instructions").get_theme_font_size("font_size")
	var scale := root.get_final_transform().get_scale().x
	require(absf(float(title_size) / instruction_size - 25.0 / 16.0) < 0.05 and instruction_size * scale >= 15.5,
		"Text keeps its ratios at 1120 wide: title %d, instruction %d at scale %.3f" % [title_size, instruction_size, scale])

# Below 1920 x 1080 text, rich text included, draws with a distance-field copy
# of the default font, so the scaled-down canvas opens no gaps inside words;
# at 1920 x 1080 it keeps the default font. The theme's bold text always keeps
# the default font, as emboldened distance fields show holes.
func check_distance_field_text() -> void:
	var title: Control = current_scene.get_node("PageTitle")
	var description: Control = current_scene.get_node("Description")
	var bold := title.get_theme_font("font", "CreationStepsTitle") as FontVariation
	for font: Font in [title.get_theme_font("font"), description.get_theme_font("bold_font")]:
		require(font is FontFile and (font as FontFile).multichannel_signed_distance_field,
			"Text draws as distance fields at 1120 wide: " + str(font))
	require(bold.base_font == null, "Bold text keeps the default font at 1120 wide")
	root.size = Vector2i(1920, 1080)
	await settle()
	require(title.get_theme_font("font") == ThemeDB.fallback_font and description.get_theme_font("bold_font") == ThemeDB.fallback_font
		and not ThemeDB.fallback_font.multichannel_signed_distance_field, "Text keeps the default font at 1920 x 1080")
	root.size = Vector2i(1120, 800)
	await settle()

# In the stacked layout the forward button (Next, or Add to party on the
# sheet) follows Back on its row, and Start over is set apart, after the steps.
func check_stacked_buttons(forward: String) -> void:
	var back: Control = current_scene.get_node("Back")
	var next: Control = current_scene.get_node(forward)
	require(is_equal_approx(next.position.y, back.position.y) and next.position.x > back.position.x \
		and next.position.x - back.get_rect().end.x <= 12.5, forward + " follows Back")
	var restart: Control = current_scene.get_node("Restart")
	require(restart.position.y > (current_scene.get_node("StepList") as Control).position.y,
		"Start over is set apart from Back and " + forward + ", after the steps")

# The status line explains Next: in the wide layout it ends by Next; stacked, it
# starts its own row, above Back and Next.
func check_status_by_next() -> void:
	var status: Label = current_scene.get_node("Status")
	var next: Control = current_scene.get_node("Next")
	require(not status.text.is_empty() and status.horizontal_alignment == HORIZONTAL_ALIGNMENT_LEFT,
		"The stacked status starts its row")
	root.size = Vector2i(1920, 1080)
	await settle()
	require(status.horizontal_alignment == HORIZONTAL_ALIGNMENT_RIGHT and status.get_rect().end.x <= next.position.x \
		and next.position.x - status.get_rect().end.x <= 24, "The status ends by Next")
	root.size = Vector2i(1120, 800)
	await settle()

# In French, the effects' Modifier heading ("Modificateur") and an aside such
# as "(lb)" are never narrower than their longest word, so no word breaks.
func check_whole_words(page: Node, path: String) -> void:
	TranslationServer.set_locale("fr")
	for attempt in 300:
		await press(path + "Budget/Roll")
		if page._data.effects.any(func(effect: Array) -> bool: return str(effect[1]).ends_with(")")):
			break
	require(page._whole_words.size() >= 2 and page._whole_words[0].text == "Modificateur",
		"French effects with an aside: " + str(page._data.effects))
	for label: Label in page._whole_words:
		var font := label.get_theme_font("font")
		var font_size := label.get_theme_font_size("font_size")
		for word in label.text.split(" ", false):
			require(label.get_combined_minimum_size().x + 1 >= font.get_string_size(word, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x,
				"The column keeps room for '%s': at least %d px" % [word, label.get_combined_minimum_size().x])
	TranslationServer.set_locale("en")
	await press(path + "Budget/Roll")

func run_checks() -> void:
	change_scene_to_file("res://scenes/character_creation.tscn")
	await settle()
	root.size = Vector2i(1120, 800)
	await settle()
	var steps: String = current_scene.get_node("Steps").text
	require(steps.find("2. Class") >= 0 and steps.find("3. Alignment") >= 0 and steps.find("4. Attributes") >= 0 and steps.find("Training") < 0, "The original's pages in its order: " + steps)
	var choices: ItemList = current_scene.get_node("Choices")
	require(choices.item_count == 6 and item("Half-Elf") >= 0, "The original's six races")
	check_stacked_panel()
	check_stacked_text_sizes()
	await check_distance_field_text()
	check_stacked_buttons("Next")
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
	await press(path + "Budget/Roll")
	var strength: Control = page._rows[0].get_child(3)
	require(strength.get_node("Field/Value").text != "—", "The roll shows a final score")
	require(page._buttons.Roll.text == "Roll again", "The character can be rolled again")
	require(not page._buttons.Next.disabled and page._prompt.text == "3 unspent points will be lost.", "Normal points are optional: " + page._prompt.text)
	require(page._roll_note.text.contains("starting money"), "Roll again says what it rerolls")
	require(page._data.effect_header[1] == "Effect", "The effects cover more than combat")
	for entry in page._data.effects:
		require(entry[2] != "0" and entry[2] != "+0", "Only modifiers that change something are listed: " + str(entry))
	var up: Button = strength.get_node("Buttons/Raise")
	require(not up.disabled, "A fighter can spend a point on Strength")
	up.pressed.emit()
	await settle()
	require(page._data.remaining == "2" and page._data.remaining_of == "of 3", "One point spent")
	strength.grab_focus()
	var down := InputEventKey.new()
	down.keycode = KEY_DOWN
	down.pressed = true
	root.push_input(down)
	await settle()
	require(page._data.remaining == "3", "Down returns the point")
	up.pressed.emit()
	await press(path + "Budget/Roll")
	require(page._data.remaining == "3", "Reroll restores the budget")
	await check_status_by_next()
	await check_whole_words(page, path)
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
	for bounds in ["ReadyBounds", "ActionBounds"]:
		require_placed_in_page(bounds)
	await press("Next")
	await press("Next")
	await capture("sheet")
	check_stacked_buttons("AddParty")
	var sheet: String = current_scene.get_node("Description").get_parsed_text()
	for shown in ["Tordek", "Fighter/Thief", "THAC0", "Saving throws", "Breath weapon", "Thief skills", "Age"]:
		require(sheet.contains(shown), "The sheet shows the original's " + shown + ":\n" + sheet)
	await press("AddParty")
	var roster: ItemList = current_scene.get_node("PartyPanel/Roster")
	require(roster.item_count == 1, "The character joins the party")
	print("Original creation view passed")
	quit(0)
