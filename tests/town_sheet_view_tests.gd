extends "save_fixture.gd"

# A party member's character sheet under the original rules (issue 862), on
# the exploration screen as a player opens it: opengold_character_sheet_tests
# writes a party led by the issue's illustrated Pool of Radiance character,
# and a fresh game loads it. The sheet shows the issue's numbers, pairs its
# sections while wide and stacks them at 1120 x 800, splits the attack chart
# and turns the weapon rows into blocks at 200% text, and scrolls by
# keyboard. It fills the view with Close alone under it. Its inventory is a
# strip pinned under the sheet while the sections pair up and a section
# after combat when they stack; a click, Enter or Space on an item readies it
# or puts it away and the sheet's numbers follow; an item the party refuses
# says why. The portrait opens the portraits, the town's party list makes a
# leader, and Escape or Close returns to the member's row.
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

# An item's row on the sheet: the button a party member's item is readied with.
func item(item_name: String) -> BaseButton:
	for row: BaseButton in page().item_rows():
		if str(row.get_parent().get_meta("sheet_text")).begins_with(item_name + " "): return row
	require(false, "The inventory lists " + item_name + ":\n" + page().sheet_text())
	return null

# What an item's row says: its name, Readied or Carried, and any reason.
func item_text(item_name: String) -> String:
	return item(item_name).get_parent().get_meta("sheet_text")

# A click of the mouse on a control of the sheet's page.
func click(control: Control) -> void:
	for pressed in [true, false]:
		var event := InputEventMouseButton.new()
		event.button_index = MOUSE_BUTTON_LEFT
		event.pressed = pressed
		event.position = root.get_final_transform() * (Vector2(dialog().position) + control.get_global_rect().get_center())
		event.global_position = event.position
		Input.parse_input_event(event)
		await process_frame
	await settle()

func focused() -> Control:
	return dialog().gui_get_focus_owner()

func portrait() -> BaseButton:
	return section("Identity").find_child("Portrait", true, false)

func town_leader() -> Button:
	return current_scene.get_node("CampaignTown/%MakeLeader")

# A number at a glance, such as the Armor Class.
func glance(label: String) -> String:
	for line in page().sheet_text().split("\n"):
		if line.begins_with(label + " "): return line.trim_prefix(label + " ")
	return ""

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
	for shown in ["Inventory", "Click an item to ready or unready it", "Leather armor Readied", "Short sword Readied",
			"Long sword Carried Already using another item there", "Dagger Carried Already using another item there"]:
		require(lines.has(shown), "The sheet's inventory shows " + shown + ":\n" + sheet)
	for excluded in ["henchmen", "Magic defense", "Loyalty", "System shock", "Training"]:
		require(not sheet.contains(excluded), "The sheet leaves out " + excluded + ":\n" + sheet)

func beside(left: Control, right: Control) -> bool:
	return absf(left.global_position.y - right.global_position.y) <= 1 and right.global_position.x >= left.get_global_rect().end.x - 1

# The sheet fills the view: no title bar, its panels on the page inside the
# mock-ups' margins, and Close alone under it at the right. Lengths are in
# pixels on screen.
func check_page(label: String, side: float, close_size: Vector2) -> void:
	var on_screen: float = root.get_final_transform().get_scale().x
	var view := Vector2(root.size)
	require(dialog().borderless and dialog().position == Vector2i.ZERO
		and (Vector2(dialog().size) * on_screen - view).abs() <= Vector2(2, 2),
		label + ": the sheet fills the view without a title bar: %s at %s" % [dialog().size, dialog().position])
	var sheet := page().get_rect()
	require(absf(sheet.position.x * on_screen - side) <= 1.5 and absf(sheet.position.y * on_screen - 22) <= 1.5
		and absf(view.x - sheet.end.x * on_screen - (side - 4)) <= 1.5,
		label + ": the sheet keeps the mock-ups' margins: %s" % [sheet])
	var close_button: Button = dialog().get_node("Close")
	var close_rect := close_button.get_rect()
	require((close_rect.size * on_screen - close_size).abs() <= Vector2(2, 2)
		and absf(view.y - close_rect.end.y * on_screen - 14) <= 1.5
		and absf((close_rect.end.x - section("Combat").get_global_rect().end.x) * on_screen - 2) <= 2.5
		and absf((close_rect.position.y - sheet.end.y) * on_screen - 14) <= 1.5,
		label + ": Close is placed and sized as in the mock-ups: %s" % [close_rect])
	for moved in ["MakeLeader", "ChangePortrait", "GearPreferenceLabel", "GearPreference", "CrewGear", "TradeCredits", "Text"]:
		require(not (dialog().get_node(moved) as Control).visible, label + ": the page has no " + moved)

# The inventory pinned under the sheet in its own scroll, about four items
# tall, or a section after combat in the sheet's one scroll.
func check_inventory_place(label: String, pinned: bool) -> void:
	require(page().inventory_pinned() == pinned, label + ": the inventory is " + ("pinned" if pinned else "in the sheet's scroll"))
	var scroll: ScrollContainer = page().get_node("%Scroll")
	var first: BaseButton = page().item_rows()[0]
	if pinned:
		var strip: Control = page().get_node("%Strip")
		var items: ScrollContainer = page().get_node("%StripScroll")
		require(section("Inventory") == null and strip.global_position.y >= scroll.get_global_rect().end.y
			and strip.get_global_rect().end.y <= page().get_global_rect().end.y + 1
			and absf(strip.get_global_rect().end.x - section("Combat").get_global_rect().end.x) <= 1,
			label + ": the strip is under the scrolling sheet and as wide as its sections")
		require(items.is_ancestor_of(first) and absf(items.size.y / first.size.y - 4.0) <= 0.6,
			label + ": the strip shows about four items and scrolls the rest: %.1f" % (items.size.y / first.size.y))
	else:
		var inventory := section("Inventory")
		require(inventory != null and scroll.is_ancestor_of(first) and not page().get_node("%StripFrame").visible
			and inventory.get_parent().get_child(inventory.get_index() - 1) == section("Combat"),
			label + ": the inventory comes directly after combat in the sheet's one scroll")

# The sheet never scrolls sideways, with Close alone under it, inside the
# window.
func check_frame(label: String) -> void:
	var scroll: ScrollContainer = page().get_node("%Scroll")
	require(not scroll.get_h_scroll_bar().visible and body().get_combined_minimum_size().x <= scroll.size.x + 1,
		label + ": the sheet never scrolls sideways: %d in %d" % [body().get_combined_minimum_size().x, scroll.size.x])
	var scrolls := 0
	for area: ScrollContainer in page().find_children("*", "ScrollContainer", true, false):
		if area.is_visible_in_tree(): scrolls += 1
	require(scrolls == (2 if page().inventory_pinned() else 1), label + ": the sheet has one scroll area, and the pinned inventory its own: %d" % scrolls)
	for text: Label in page().find_children("*", "Label", true, false):
		require(text.get_global_rect().end.x <= scroll.get_global_rect().end.x + 1, label + ": a label runs past the sheet: " + text.text)
		require(text.autowrap_mode == TextServer.AUTOWRAP_OFF or text.autowrap_mode == TextServer.AUTOWRAP_WORD,
			label + ": a number could split: " + text.text)
		require(text.get_theme_font_size("font_size") * root.get_final_transform().get_scale().x >= 15.5,
			label + ": text is drawn under 16 pixels: " + text.text)
	var window := Rect2(Vector2.ZERO, dialog().size)
	var action: Control = dialog().get_node("Close")
	require(action.visible and window.encloses(action.get_rect()) and action.position.y >= page().get_rect().end.y,
		label + ": Close stays in the window under the sheet: " + str(action.get_rect()))
	require(action.size.x >= action.get_combined_minimum_size().x and action.size.y >= action.get_combined_minimum_size().y,
		label + ": Close has room for its text")
	# Nothing else is under the sheet: the portrait, the party list and the
	# Options have the other actions.
	for child in dialog().get_children():
		if child is Control and child.visible and child != action and child.name != "Background":
			require(child.get_rect().end.y <= page().get_rect().end.y + 1, label + ": only Close is under the sheet, not " + child.name)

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

# A click, Enter or Space on an item readies it or puts it away with the
# party's own equip and unequip; the whole sheet follows, the keyboard stays
# on the item and neither scroll moves. An item the party refuses is
# disabled and says why.
func check_inventory() -> void:
	var before: String = page().sheet_text()
	var refused := item("Long sword")
	var reasons := refused.get_parent().find_children("*", "Label", true, false).filter(
		func(text: Label): return text.text == "Already using another item there" and text.is_visible_in_tree())
	require(refused.disabled and reasons.size() == 1 and item_text("Long sword") == "Long sword Carried Already using another item there",
		"A second weapon is disabled and says why on its row: " + item_text("Long sword"))
	for row: BaseButton in page().item_rows():
		require(row.focus_mode == Control.FOCUS_ALL and row.tooltip_text == "Click an item to ready or unready it",
			"Each item is a control with the hint as its tooltip")
	await click(refused)
	require(page().sheet_text() == before, "A click on a refused item changes nothing")
	# The mouse puts the armor away: the Armor Class follows everywhere.
	await click(item("Leather armor"))
	var without: String = page().sheet_text()
	require(glance("Armor Class") == "6" and item_text("Leather armor") == "Leather armor Carried"
		and without.contains("= Armor Class 6") and not without.contains("Leather armor 8"),
		"A click puts the armor away and the Armor Class becomes 6:\n" + without)
	require(focused() == item("Leather armor"), "The keyboard stays on the item clicked")
	await tap(KEY_ENTER)
	require(page().sheet_text() == before and focused() == item("Leather armor"), "Enter readies the armor again; the sheet is as it was")
	# Space puts the sword away, which frees the hand for another.
	item("Short sword").grab_focus(); await settle()
	await tap(KEY_SPACE)
	require(item_text("Short sword") == "Short sword Carried" and glance("THAC0") != "15" and not item("Long sword").disabled
		and item_text("Long sword") == "Long sword Carried",
		"Space puts the sword away; the THAC0 changes and the long sword may be readied:\n" + page().sheet_text())
	# Neither scroll moves when an item changes.
	var sheet_scroll: ScrollContainer = page().get_node("%Scroll")
	var strip_scroll: ScrollContainer = page().get_node("%StripScroll")
	sheet_scroll.scroll_vertical = 120
	item("Long sword").grab_focus(); await settle()
	var places := [sheet_scroll.scroll_vertical, strip_scroll.scroll_vertical]
	require(places[0] == 120, "The sheet scrolls under the pinned inventory")
	await tap(KEY_ENTER)
	require(glance("THAC0") == "16" and item_text("Long sword") == "Long sword Readied"
		and page().sheet_text().contains("THAC0 Long sword") and page().sheet_text().contains("Long sword Readied 1 +1 +1 16"),
		"Enter readies the long sword: THAC0 16 at a glance, in combat and in the weapons:\n" + page().sheet_text())
	require(focused() == item("Long sword") and [sheet_scroll.scroll_vertical, strip_scroll.scroll_vertical] == places,
		"The keyboard stays on the item and both scrolls stay: %s, were %s" % [[sheet_scroll.scroll_vertical, strip_scroll.scroll_vertical], places])
	require(item("Short sword").disabled and item_text("Short sword").ends_with("Already using another item there"),
		"With the long sword in hand the short sword is refused in turn")
	# The arrow keys move among the items; they do not scroll the sheet.
	await tap(KEY_UP)
	require(focused() != item("Long sword") and focused().has_meta("item") and sheet_scroll.scroll_vertical == places[0],
		"Up moves the keyboard to another item")
	# Back as it was.
	item("Long sword").grab_focus(); await settle()
	await tap(KEY_SPACE)
	item("Short sword").grab_focus(); await settle()
	await tap(KEY_ENTER)
	sheet_scroll.scroll_vertical = 0
	await settle()
	require(page().sheet_text() == before, "The gear is as it was:\n" + page().sheet_text())

# The portrait is the way to another: a control with the keyboard's focus
# style, which a click, Enter or Space opens the portraits from.
func check_portrait() -> void:
	var picture := portrait()
	var portraits: Window = dialog().get_node("PortraitDialog")
	require(picture != null and picture.focus_mode == Control.FOCUS_ALL and picture.tooltip_text == "Change portrait",
		"The portrait is a control named by its tooltip")
	await click(picture)
	require(portraits.visible, "A click on the portrait opens the portraits")
	portraits.hide(); await settle()
	for key in [KEY_ENTER, KEY_SPACE]:
		portrait().grab_focus(); await settle()
		require(focused() == portrait(), "The portrait takes the keyboard")
		await tap(key)
		require(portraits.visible, OS.get_keycode_string(key) + " on the portrait opens the portraits")
		portraits.hide(); await settle()
	dialog().get_node("Close").grab_focus(); await settle()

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
	# The second member leads for a moment, so the town has a leader to make.
	var roster: ItemList = current_scene.get_node("PartyPanel/Roster")
	roster.select(1); roster.item_selected.emit(1); await settle()
	await press("PartyPanel/MakeLeader")
	roster.select(0); roster.item_selected.emit(0); await settle()
	await press("PartyPanel/ActionRow2/Explore")
	await settle(20)
	# Make leader is on the town's party list, for the selected member, who
	# is the first; the guide's talk keeps the selection where it is.
	var make := town_leader()
	require(member(1).tooltip_text.begins_with("★ ") and make.is_visible_in_tree() and not make.disabled,
		"The party list offers Make leader for the selected member, who is not the leader: %s / %s / %s %s" % [member(0).tooltip_text.left(8), member(1).tooltip_text.left(8), make.is_visible_in_tree(), make.disabled])
	make.pressed.emit(); await settle()
	require(make.disabled and member(0).tooltip_text.begins_with("★ ") and not member(1).tooltip_text.begins_with("★ ")
		and roster.get_item_text(0).begins_with("★ ") and not roster.get_item_text(1).begins_with("★ "),
		"Make leader moves the star in the town and on the party roster, and is then unavailable")
	var order := [roster.get_item_text(0), roster.get_item_text(1)]
	var rows := [member(0).tooltip_text, member(1).tooltip_text]

	await resize(1920, 1080)
	check_numbers(await open(0))
	check_wide("1920 x 1080")
	check_page("1920 x 1080", 64, Vector2(136, 48))
	check_inventory_place("1920 x 1080", true)
	require(focused() == dialog().get_node("Close"), "The sheet opens with the keyboard on Close")
	await check_keys()
	await check_inventory()
	await check_portrait()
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
	require(item_text("Shield") == "Shield Readied" and item_text("Long sword") == "Long sword Readied"
		and page().item_rows().size() == 2, "The second member's inventory is its own:\n" + second)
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
	check_page("1600 x 1000", 36, Vector2(136, 48))
	check_inventory_place("1600 x 1000", true)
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
	check_page("1120 x 800", 22, Vector2(136, 48))
	check_inventory_place("1120 x 800", false)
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
	check_page("1120 x 800 at 200%", 22, Vector2(268, 88))
	check_inventory_place("1120 x 800 at 200%", false)
	await check_keys()
	# Stacked, an item is readied the same way and the sheet stays put.
	var armor := item("Leather armor")
	armor.grab_focus(); await settle()
	var place: int = page().get_node("%Scroll").scroll_vertical
	await tap(KEY_ENTER)
	require(glance("Armor Class") == "6" and focused() == item("Leather armor")
		and absi(page().get_node("%Scroll").scroll_vertical - place) <= 2,
		"At 200%% Enter puts the armor away, the keyboard and the place kept: %d, was %d (Armor Class %s)" % [page().get_node("%Scroll").scroll_vertical, place, glance("Armor Class")])
	await tap(KEY_ENTER)
	require(glance("Armor Class") == "4", "Enter readies the armor again")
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
