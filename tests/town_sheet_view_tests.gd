extends "save_fixture.gd"

# A party member's character sheet under the original rules (issue 862), on
# the exploration screen as a player opens it: opengold_character_sheet_tests
# writes a party led by the issue's illustrated Pool of Radiance character,
# and a fresh game loads it. The sheet shows the issue's numbers, pairs its
# sections while wide and stacks them at 1120 x 800, splits the attack chart
# and turns the weapon rows into blocks at 200% text, scrolls in one area by
# keyboard with the dialog's actions outside it, and closes back to the
# member's row.
const SLOT = "Sheet fixture"
var fixture := ""

func _initialize() -> void:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--sheet-fixture="): fixture = arg.trim_prefix("--sheet-fixture=")
	call_deferred("run_checks")

func settle(frames := 8) -> void:
	for frame in range(frames): await process_frame

func press(path: String) -> void:
	var b: Button = current_scene.get_node(path)
	require(not b.disabled, "Disabled control: " + path)
	b.pressed.emit(); await settle()

func tap(key: Key) -> void:
	for pressed in [true, false]:
		var event := InputEventKey.new()
		event.keycode = key
		event.physical_keycode = key
		event.pressed = pressed
		Input.parse_input_event(event)
		await process_frame
	await settle()

func member(slot: int) -> Button:
	return current_scene.get_node("CampaignTown/%PartyList/Rows/Member" + str(slot))

func dialog() -> Window:
	return current_scene.get_node("TownSheet")

func page() -> Control:
	return dialog().get_node("Sheet")

func body() -> Control:
	return page().get_node("%Body")

func section(section_name: String) -> Control:
	return body().find_child(section_name, true, false)

func open(slot: int) -> String:
	member(slot).grab_focus()
	member(slot).emit_signal("opened"); await settle()
	require(dialog().visible and page().visible and not dialog().get_node("Text").visible,
		"A member under the original rules opens the character sheet, not the text sheet")
	return page().sheet_text()

func close() -> void:
	dialog().get_node("Close").pressed.emit(); await settle()

func resize(width: int, height: int, percent := 100) -> void:
	root.size = Vector2i(width, height)
	require(root.get_node("DisplayLayout").set_text_size(percent), "The text size is set")
	await settle(12)

# The issue's illustrated character, every number from the rules.
func check_numbers(sheet: String) -> void:
	var lines := sheet.split("\n")
	var at := 0
	for shown in ["Mira Nightfall", "Elf · Female · Age 180 · Chaotic Good", "Hit points 20 / 24", "Armor Class 4", "THAC0 15",
			"Movement 12", "Party funds 42 gp", "Advancement", "11,250 XP per class",
			"Fighter 4 18,001 6,751", "Magic-User 4 22,501 11,251", "Thief 5 20,001 8,751", "Ability scores",
			"Strength 16 Melee hit 0 Damage +1 Load allowance +35 lb", "Dexterity 18 Missile hit +3 Initiative +3 Armor Class -4",
			"Constitution 14 Hit point bonus 0", "Intelligence 17", "Wisdom 12", "Charisma 16 Parley (leader) +25",
			"Saving throws", "Paralysis, poison or death 12 0 12", "Rod, staff or wand 11 0 11",
			"Petrification or polymorph 11 0 11", "Breath weapon 15 0 15", "Spells 12 0 12", "Combat",
			"Leather armor 8 Dexterity -4 = Armor Class 4", "No shield", "THAC0 Short sword",
			"Base 17 - 1 for elven sword skill - 1 for enchantment = 15",
			"Target AC 10 9 8 7 6 5 4 3 2 1 0 -1 -2 -3 -4 -5 -6 -7 -8 -9 -10",
			"Roll to hit 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 20 20 20 20 20", "Melee weapons",
			"Short sword Readied 1 +2 +2 15 1d6 + 2 1d8 + 2", "Long sword Carried 1 +1 +1 16 1d8 + 1 1d12 + 1",
			"Dagger Carried 1 0 +1 17 1d4 + 1 1d3 + 1", "Thief skills", "Pick pockets 65%", "Open locks 52%",
			"Find / remove traps 45%", "Move silently 55%", "Hide in shadows 51%", "Hear noise 25%", "Climb walls 90%",
			"Read languages 25%", "Magic-user spells", "1st Magic Missile 2 3 / 3", "Sleep 1", "2nd Mirror Image 1 2 / 2",
			"Stinking Cloud 1"]:
		while at < lines.size() and not lines[at].begins_with(shown):
			at += 1
		require(at < lines.size(), "The sheet shows, in order, " + shown + ":\n" + sheet)
	for excluded in ["henchmen", "Magic defense", "Loyalty", "System shock", "Training", "Inventory"]:
		require(not sheet.contains(excluded), "The sheet leaves out " + excluded + ":\n" + sheet)

func beside(left: Control, right: Control) -> bool:
	return absf(left.global_position.y - right.global_position.y) <= 1 and right.global_position.x >= left.get_global_rect().end.x - 1

# One scroll area that never scrolls sideways, with the dialog's actions
# under it, inside the window and clear of each other.
func check_frame(label: String) -> void:
	var scroll: ScrollContainer = page().get_node("%Scroll")
	require(not scroll.get_h_scroll_bar().visible and body().get_combined_minimum_size().x <= scroll.size.x + 1,
		label + ": the sheet never scrolls sideways: %d in %d" % [body().get_combined_minimum_size().x, scroll.size.x])
	require(page().find_children("*", "ScrollContainer", true, false).size() == 1, label + ": the sheet has one scroll area")
	for text: Label in page().find_children("*", "Label", true, false):
		require(text.get_global_rect().end.x <= scroll.get_global_rect().end.x + 1, label + ": a label runs past the sheet: " + text.text)
		require(text.autowrap_mode == TextServer.AUTOWRAP_OFF or text.autowrap_mode == TextServer.AUTOWRAP_WORD,
			label + ": a number could split: " + text.text)
		require(text.get_theme_font_size("font_size") * root.get_final_transform().get_scale().x >= 15.5,
			label + ": text is drawn under 16 pixels: " + text.text)
	var window := Rect2(Vector2.ZERO, dialog().size)
	var actions: Array[Control] = []
	for action_name in ["GearPreferenceLabel", "GearPreference", "ChangePortrait", "MakeLeader", "Close"]:
		var action: Control = dialog().get_node(action_name)
		require(action.visible and window.encloses(action.get_rect()) and action.position.y >= page().get_rect().end.y,
			label + ": " + action_name + " stays in the window under the sheet: " + str(action.get_rect()))
		require(action.size.x >= action.get_combined_minimum_size().x and action.size.y >= action.get_combined_minimum_size().y,
			label + ": " + action_name + " has room for its text")
		for other in actions:
			require(not other.get_rect().intersects(action.get_rect()), label + ": " + action_name + " overlaps " + other.name)
		actions.append(action)

func check_wide(label: String) -> void:
	require(beside(section("Abilities"), section("SavingThrows")), label + ": the saving throws sit beside the ability scores")
	require(beside(section("Group0"), section("Group1")), label + ": the spells sit beside the thief skills")
	var combat := section("Combat")
	require(combat.size.x >= section("Abilities").size.x + section("SavingThrows").size.x, label + ": combat takes the full width")
	var identity := section("Identity")
	var portrait: Control = identity.find_child("Portrait", true, false)
	var icon: Control = identity.find_child("CombatIcon", true, false)
	require(portrait != null and icon != null and icon.get_global_rect().end.x <= portrait.global_position.x
		and portrait.get_global_rect().end.x >= identity.get_global_rect().end.x - 80
		and absf(portrait.size.x - portrait.size.y) <= 1, label + ": the portrait is at the upper right, the combat icon at its left")
	var advancement: Control = null
	for text: Label in identity.find_children("*", "Label", true, false):
		if text.text == "Advancement": advancement = text
	require(advancement != null and advancement.global_position.x > identity.global_position.x + identity.size.x * 0.3
		and advancement.global_position.y < portrait.get_global_rect().end.y, label + ": advancement is beside the identity")
	require(page().sheet_text().count("Target AC") == 1, label + ": the attack chart is whole")
	check_frame(label)

func check_keys() -> void:
	var bar: VScrollBar = page().get_node("%Scroll").get_v_scroll_bar()
	require(bar.visible, "The sheet scrolls")
	var bottom: float = bar.max_value - bar.page
	for step in [[KEY_DOWN, 1.0, bottom], [KEY_HOME, 0.0, 0.0], [KEY_PAGEDOWN, 1.0, bottom], [KEY_END, bottom, bottom],
			[KEY_PAGEUP, 0.0, bottom - 1.0], [KEY_UP, 0.0, bottom - 1.0], [KEY_HOME, 0.0, 0.0]]:
		await tap(step[0])
		require(bar.value >= step[1] and bar.value <= step[2], "%s scrolls the sheet: at %d of %d" % [
			OS.get_keycode_string(step[0]), bar.value, bottom])
	# The last row is reached.
	await tap(KEY_END)
	var last: Control = body().get_child(body().get_child_count() - 1)
	require(last.get_global_rect().end.y <= page().get_node("%Scroll").get_global_rect().end.y + 1, "End shows the sheet's last row")
	await tap(KEY_HOME)

func run_checks() -> void:
	require(not fixture.is_empty(), "--sheet-fixture required")
	var path := ProjectSettings.globalize_path("user://saves/" + SLOT.to_utf8_buffer().hex_encode() + ".ogs")
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	var f := FileAccess.open(path, FileAccess.WRITE); f.store_buffer(FileAccess.get_file_as_bytes(fixture)); f.close()
	root.gui_embed_subwindows = true
	TranslationServer.set_locale("en")
	change_scene_to_file("res://scenes/character_creation.tscn"); await settle()
	await press("Party")
	await press("PartyPanel/Load"); await open_slot(SLOT)
	await press("PartyPanel/ActionRow2/Explore")
	await settle(20)
	var roster: ItemList = current_scene.get_node("PartyPanel/Roster")
	var order := [roster.get_item_text(0), roster.get_item_text(1)]
	var rows := [member(0).tooltip_text, member(1).tooltip_text]

	await resize(1920, 1080)
	check_numbers(await open(0))
	check_wide("1920 x 1080")
	require(dialog().get_node("MakeLeader").disabled, "The leader's sheet does not offer Make leader")
	await check_keys()
	# Escape closes the sheet and the member's row has the keyboard again.
	await tap(KEY_ESCAPE)
	require(not dialog().visible and root.gui_get_focus_owner() == member(0), "Escape closes the sheet and returns focus to the member's row")
	await open(0)
	await close()
	require(not dialog().visible and root.gui_get_focus_owner() == member(0), "Close returns focus to the member's row")

	# Another member: every section is that member's; the sections it has
	# none of collapse.
	var second: String = await open(1)
	for shown in ["Bartholomew Ironhand of Phlan", "Human · Male", "Hit points 27 / 27", "4,001 XP", "Fighter 3 8,001 4,000",
			"Strength 18 ", "Shield -1", "Shield readied", "THAC0 Long sword", "Long sword Readied"]:
		require(second.contains(shown), "The second member's sheet shows " + shown + ":\n" + second)
	for other in ["Mira", "Thief skills", "Magic-user spells", "Magic Missile", "per class", "Carried"]:
		require(not second.contains(other), "Nothing of the first member stays on the second's sheet: " + other + "\n" + second)
	require(section("Group0") == null, "A fighter's sheet has no thief skills or spells section")
	check_frame("Second member")
	# The dialog's actions work as before.
	var make: Button = dialog().get_node("MakeLeader")
	require(not make.disabled, "A member's sheet offers Make leader")
	make.pressed.emit(); await settle()
	require(make.disabled and member(1).tooltip_text.begins_with("★ "), "Make leader moves the star")
	dialog().get_node("ChangePortrait").pressed.emit(); await settle()
	var portraits: Window = dialog().get_node("PortraitDialog")
	require(portraits.visible, "Change portrait opens the portraits")
	portraits.hide(); await settle()
	await close()
	await open(0)
	dialog().get_node("MakeLeader").pressed.emit(); await settle()
	await close()

	# 1600 x 1000 keeps the pairs; the section being read stays in view when
	# the window changes.
	await open(0)
	var scroll: ScrollContainer = page().get_node("%Scroll")
	var reading := section("Abilities").get_parent() as Control
	scroll.scroll_vertical = int(reading.position.y)
	await settle()
	await resize(1600, 1000)
	check_wide("1600 x 1000")
	reading = section("Abilities").get_parent() as Control
	var bar := scroll.get_v_scroll_bar()
	require(absf(reading.global_position.y - scroll.global_position.y) <= 2 or bar.value >= bar.max_value - bar.page - 1,
		"The section being read stays at the top after a resize: %d" % (reading.global_position.y - scroll.global_position.y))
	check_numbers(page().sheet_text())

	# 1120 x 800 stacks the sections, advancement under the identity.
	await resize(1120, 800)
	require(section("SavingThrows").global_position.y >= section("Abilities").get_global_rect().end.y, "At 1120 x 800 the sections stack")
	require(section("Group1").global_position.y >= section("Group0").get_global_rect().end.y, "At 1120 x 800 the spells follow the thief skills")
	var identity := section("Identity")
	for text: Label in identity.find_children("*", "Label", true, false):
		if text.text == "Advancement":
			require(text.global_position.y >= (identity.find_child("Portrait", true, false) as Control).get_global_rect().end.y,
				"At 1120 x 800 advancement is under the identity")
	require(page().sheet_text().count("Target AC") == 1 and page().sheet_text().contains("Short sword Readied 1 +2 +2 15 1d6 + 2 1d8 + 2"),
		"At 1120 x 800 and 100% the chart and the weapon table are whole")
	check_frame("1120 x 800")
	check_numbers(page().sheet_text())

	# At 200% the chart splits where the Armor Class turns negative and each
	# weapon is a labelled block; nothing is lost.
	await resize(1120, 800, 200)
	var large: String = page().sheet_text()
	require(large.contains("Target AC 10 9 8 7 6 5 4 3 2 1 0\n") and large.contains("Target AC -1 -2 -3 -4 -5 -6 -7 -8 -9 -10")
		and large.count("Roll to hit") == 2, "At 200% the attack chart splits into 10..0 and -1..-10, its labels repeated:\n" + large)
	var blocks := 0
	for text: Label in section("Combat").find_children("*", "Label", true, false):
		if text.text == "Attacks / round": blocks += 1
	require(blocks == 3, "At 200%% each weapon is a block of labelled values: %d" % blocks)
	check_frame("1120 x 800 at 200%")
	await check_keys()
	await close()
	await resize(1920, 1080)

	# Reading the sheets changed nothing but the leader, put back above.
	require([roster.get_item_text(0), roster.get_item_text(1)] == order and [member(0).tooltip_text, member(1).tooltip_text] == rows,
		"Opening the sheets leaves the party as it was")

	# Longer words still fit: the tables' headings and names break between words.
	await resize(1120, 800, 200)
	for language in ["es", "fr"]:
		TranslationServer.set_locale(language)
		await open(0)
		check_frame("1120 x 800 at 200% in " + language)
		await close()
	TranslationServer.set_locale("en")
	await resize(1920, 1080)
	restore_files()
	print("Town sheet view passed")
	quit(0)
