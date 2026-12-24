extends "save_fixture.gd"

# A party member's character sheet under the original rules (issue 862), on
# the exploration screen as a player opens it: opengold_character_sheet_tests
# writes a party led by the issue's illustrated Pool of Radiance character,
# and a fresh game loads it. The sheet shows the issue's numbers, pairs its
# sections while wide and stacks them at 1120 x 800, splits the attack chart
# and turns the weapon rows into blocks at 200% text, heads a bow's range in
# squares, and scrolls by keyboard. Its inventory is a strip pinned under
# the sheet while the sections pair
# up and a section after combat when they stack; its heading has the hint
# and, while the Options turn auto-equip on, the member's strategy on its
# line (issue 884).
# A click, Enter or Space on an item readies it, in place of the readied one
# that holds its place, or puts it away, and the sheet's numbers follow; an
# item the party refuses, such as a sword beside a cursed one, says why. The
# portrait opens the portraits, the record can make a leader, and
# Escape or Close returns to the member's row.
const SLOT = "Sheet fixture"
const TWO_HANDED = "Two-handed sword"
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

# A click of the mouse on a control of the sheet's page. Press and release go
# in together: in a frame between them a real mouse move, which Windows sends
# when another window opens under the cursor, would cancel the click.
func click(control: Control) -> void:
	for pressed in [true, false]:
		var event := InputEventMouseButton.new()
		event.button_index = MOUSE_BUTTON_LEFT
		event.pressed = pressed
		event.position = root.get_final_transform() * (Vector2(dialog().position) + control.get_global_rect().get_center())
		event.global_position = event.position
		root.push_input(event)
	await settle()

func focused() -> Control:
	return dialog().gui_get_focus_owner()

func portrait() -> BaseButton:
	return section("Identity").find_child("Portrait", true, false)

# A number at a glance, such as the Armor Class.
func glance(label: String) -> String:
	for line in page().sheet_text().split("\n"):
		if line.begins_with(label + " "): return line.trim_prefix(label + " ")
	return ""

# Whether a heading or label with this text is in view on the sheet.
func shows_label(text: String) -> bool:
	return page().find_children("*", "Label", true, false).any(func(label: Label): return label.text == text and label.is_visible_in_tree())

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
	for shown in ["Inventory", "Click an item to ready or unready it", "Auto-equip Maximize defense", "Leather armor Readied",
			"Short sword Readied", "Long sword Carried", "Dagger Carried"]:
		require(lines.has(shown), "The sheet's inventory shows " + shown + ":\n" + sheet)
	for excluded in ["henchmen", "Magic defense", "Loyalty", "System shock", "Training"]:
		require(not sheet.contains(excluded), "The sheet leaves out " + excluded + ":\n" + sheet)

func beside(left: Control, right: Control) -> bool:
	return absf(left.global_position.y - right.global_position.y) <= 1 and right.global_position.x >= left.get_global_rect().end.x - 1

# The sheet fills the view: no title bar, its panels on the page inside the
# mock-ups' margins, and the actions below the sheet. Lengths are in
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
	var leader: Button = dialog().get_node("MakeLeader")
	var inventory: Button = dialog().get_node("Inventory")
	require(leader.visible and inventory.visible and beside(leader, inventory)
		and beside(inventory, close_button) and absf(leader.position.x - sheet.position.x) <= 1,
		label + ": Make Leader is on the left and Inventory is beside Close: %s / %s / %s below %s"
		% [leader.get_rect(), inventory.get_rect(), close_rect, sheet])
	for moved in ["ChangePortrait", "GearPreferenceLabel", "GearPreference", "CrewGear", "TradeCredits", "Text"]:
		require(not (dialog().get_node(moved) as Control).visible, label + ": the page has no " + moved)

# The inventory pinned under the sheet in its own scroll, about five items
# tall now that its hint is on the heading's line, or a section after combat
# in the sheet's one scroll.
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
		require(items.is_ancestor_of(first) and absf(items.size.y / first.size.y - 5.0) <= 0.6,
			label + ": the strip shows about five items and scrolls the rest: %.1f" % (items.size.y / first.size.y))
	else:
		var inventory := section("Inventory")
		require(inventory != null and scroll.is_ancestor_of(first) and not page().get_node("%StripFrame").visible
			and inventory.get_parent().get_child(inventory.get_index() - 1) == section("Combat"),
			label + ": the inventory comes directly after combat in the sheet's one scroll")

# The Inventory heading's parts: its title, hint, strategy label and choice.
func heading_parts() -> Dictionary:
	var holder: Control = page().get_node("%StripHead") if page().inventory_pinned() else section("Inventory")
	var parts := {"choice": holder.find_child("AutoEquip", true, false)}
	for text: Label in holder.find_children("*", "Label", true, false):
		if text.text in ["Inventory", "Click an item to ready or unready it", "Auto-equip"]: parts[text.text] = text
	return parts

func on_one_line(first: Control, second: Control) -> bool:
	return absf(first.get_global_rect().get_center().y - second.get_global_rect().get_center().y) <= 2

# The hint follows the title on the heading's line, which gives the items
# the line the hint had (issue 884); while auto-equip is on, the member's
# strategy is at the line's right, inside the panel.
func check_heading(label: String, strategy: bool) -> void:
	var parts := heading_parts()
	var title: Control = parts["Inventory"]
	var hint: Control = parts["Click an item to ready or unready it"]
	require(on_one_line(title, hint) and hint.global_position.x > title.get_global_rect().end.x,
		label + ": the hint is on the heading's line, after the title")
	require((page().item_rows()[0] as Control).global_position.y >= hint.get_global_rect().end.y,
		label + ": the items start under the heading")
	var choice: OptionButton = parts["choice"]
	if not strategy:
		require(choice == null and not parts.has("Auto-equip"), label + ": with auto-equip off the heading has no strategy")
		return
	var panel: Control = page().get_node("%Strip") if page().inventory_pinned() else section("Inventory")
	require(choice != null and choice.is_visible_in_tree() and on_one_line(title, choice) and on_one_line(parts["Auto-equip"], choice)
		and parts["Auto-equip"].global_position.x > hint.get_global_rect().end.x
		and choice.get_global_rect().end.x <= panel.get_global_rect().end.x
		and choice.get_global_rect().end.x >= panel.get_global_rect().end.x - 60,
		label + ": the strategy is at the right of the heading's line: %s in %s" % [choice.get_global_rect(), panel.get_global_rect()])

# The member's auto-equip strategy (issue 884): Enter, Space or a click opens
# its two choices; the one chosen is the member's own and stays when the
# sheet opens again, while another member keeps its own.
func check_strategy() -> void:
	var choice: OptionButton = heading_parts()["choice"]
	require(choice.focus_mode == Control.FOCUS_ALL and choice.item_count == 2 and choice.get_item_text(0) == "Maximize defense"
		and choice.get_item_text(1) == "Maximize damage" and choice.selected == 0, "A member starts on Maximize defense")
	for key in [KEY_ENTER, KEY_SPACE]:
		choice.grab_focus(); await settle()
		await tap(key)
		require(choice.get_popup().visible, OS.get_keycode_string(key) + " opens the strategies")
		choice.get_popup().hide(); await settle()
	await click(choice)
	require(choice.get_popup().visible, "A click opens the strategies")
	choice.get_popup().hide(); await settle()
	# The keyboard opens the list and picks the other strategy in it.
	choice.grab_focus(); await settle()
	await tap(KEY_ENTER)
	for step in 3:
		if choice.get_popup().get_focused_item() != 1: await tap(KEY_DOWN)
	await tap(KEY_ENTER)
	require(not choice.get_popup().visible and choice.selected == 1 and page().sheet_text().split("\n").has("Auto-equip Maximize damage"),
		"Down and Enter choose Maximize damage:\n" + page().sheet_text())
	await close()
	await open(1)
	require(heading_parts()["choice"].selected == 0, "Another member keeps its own strategy")
	await close()
	await open(0)
	choice = heading_parts()["choice"]
	require(choice.selected == 1, "The member keeps the strategy chosen")
	choice.select(0); choice.item_selected.emit(0); await settle()

# The Options turn auto-equip on or off; the strategy shows only while on.
func set_auto_equip(on: bool) -> void:
	var options: OptionButton = current_scene.get_node("GameMenu/Options/Gameplay/Scroll/Page/Choices/AutoEquip")
	options.select(0 if on else 1); options.item_selected.emit(0 if on else 1); await settle()

# The sheet never scrolls sideways, with the footer controls inside the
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
	var choice: Control = page().find_child("AutoEquip", true, false)
	require(choice == null or choice.get_global_rect().end.x <= scroll.get_global_rect().end.x + 1,
		label + ": the strategy runs past the sheet")
	var window := Rect2(Vector2.ZERO, dialog().size)
	var actions := [&"MakeLeader", &"Inventory", &"Close"]
	for child in dialog().get_children():
		if not (child is Control and child.visible) or child.name == "Background":
			continue
		var area: Rect2 = child.get_rect()
		if child.name in actions:
			require(window.encloses(area) and area.position.y >= page().get_rect().end.y
				and area.size.x >= child.get_combined_minimum_size().x
				and area.size.y >= child.get_combined_minimum_size().y,
				label + ": " + child.name + " fits under the sheet: " + str(area))
		else:
			require(area.end.y <= page().get_rect().end.y + 1, label + ": unrelated control below the sheet: " + child.name)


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

# A purse of every coin is too long for one line at 200% text in the
# smallest window: it wraps in its column, and the numbers at a glance stay
# in the window beside their labels (#862).
func check_long_money(label: String) -> void:
	var data: Dictionary = page()._data.duplicate(true)
	for entry in data.glance:
		if entry[0] == "Party funds":
			entry[1] = "7,992 steel, 10,681 platinum, 20,000 bronze, 60,000 copper, Gems 106, Jewelry 18"
	page().present(data); await settle()
	var scroll: ScrollContainer = page().get_node("%Scroll")
	var identity := section("Identity")
	for name in ["Hit points", "Armor Class", "THAC0", "Movement", "Party funds"]:
		var value: Label = null
		for text: Label in identity.find_children("*", "Label", true, false):
			if text.text == name: value = text.get_parent().get_child(text.get_index() + 1)
		require(value != null and value.is_visible_in_tree() and value.size.x > 0
			and value.get_global_rect().end.x <= scroll.get_global_rect().end.x + 1
			and value.global_position.x >= scroll.global_position.x,
			label + ": %s's value stays in the window: %s in %s" % [name, value.get_global_rect() if value else null, scroll.get_global_rect()])
		if name == "Party funds":
			require(value.get_line_count() > 1, label + ": the long purse wraps: %d lines" % value.get_line_count())
	check_frame(label + " with a long purse")

# A list of one spell level beside a taller section starts under its heading
# and does not stretch to the panel's height (#862).
func check_lone_spell_level(label: String) -> void:
	var data: Dictionary = page()._data.duplicate(true)
	data.spells = [{"title": "Druid spells", "headers": data.spells[0].headers,
		"levels": [{"level": "1st", "slots": "0 / 2", "spells": [["None memorized", "—", true]]}]}]
	page().present(data); await settle()
	require(beside(section("Group0"), section("Group1")), label + ": the druid's spells sit beside the thief skills")
	var none: Label = null
	for text: Label in section("Group1").find_children("*", "Label", true, false):
		if text.text == "None memorized": none = text
	var row: Control = none.get_parent()
	var panel: Control = section("Group1").get_parent()
	require(section("Group0").get_parent().size.y > row.get_combined_minimum_size().y * 4 and panel.size.y == section("Group0").get_parent().size.y,
		label + ": the druid's panel is as tall as the thief skills'")
	require(row.size.y <= row.get_combined_minimum_size().y + 1 and row.get_global_rect().end.y < panel.get_global_rect().get_center().y,
		label + ": the lone level sits at the top of its panel: row %s in panel %s" % [row.get_global_rect(), panel.get_global_rect()])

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

# A click, Enter or Space on an item readies it, in place of the readied one
# that holds its place, or puts it away with the party's own equip and
# unequip; the whole sheet follows, the keyboard stays on the item and
# neither scroll moves.
func check_inventory() -> void:
	var before: String = page().sheet_text()
	for row: BaseButton in page().item_rows():
		require(row.focus_mode == Control.FOCUS_ALL and row.tooltip_text == "Click an item to ready or unready it"
			and not row.disabled, "Each item is a control with the hint as its tooltip")
	# One click swaps the carried long sword for the readied short sword.
	await click(item("Long sword"))
	require(item_text("Long sword") == "Long sword Readied" and item_text("Short sword") == "Short sword Carried"
		and glance("THAC0") == "16" and page().sheet_text().contains("THAC0 Long sword"),
		"A click on the long sword swaps it for the short sword:\n" + page().sheet_text())
	require(focused() == item("Long sword"), "The keyboard stays on the item clicked")
	item("Short sword").grab_focus(); await settle()
	await tap(KEY_ENTER)
	require(page().sheet_text() == before, "Enter on the short sword swaps it back; the sheet is as it was")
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
	require(not item("Short sword").disabled and item_text("Short sword") == "Short sword Carried",
		"With the long sword in hand the short sword may be swapped back")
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

# Both hands (issue 884): a click on the two-handed sword readies it and puts
# away the long sword and the shield; Enter on the shield readies it and puts
# the two-handed sword away; Space on the long sword readies it beside the
# shield again.
func check_hands() -> void:
	await open(1)
	var before: String = page().sheet_text()
	await click(item(TWO_HANDED))
	require(item_text(TWO_HANDED) == TWO_HANDED + " Readied" and item_text("Shield") == "Shield Carried"
		and item_text("Long sword") == "Long sword Carried" and page().sheet_text().contains("THAC0 " + TWO_HANDED),
		"A click on the two-handed sword puts the long sword and the shield away:\n" + page().sheet_text())
	require(focused() == item(TWO_HANDED), "The keyboard stays on the two-handed sword")
	item("Shield").grab_focus(); await settle()
	await tap(KEY_ENTER)
	require(item_text("Shield") == "Shield Readied" and item_text(TWO_HANDED) == TWO_HANDED + " Carried"
		and item_text("Long sword") == "Long sword Carried" and not item("Long sword").disabled,
		"Enter on the shield puts the two-handed sword away:\n" + page().sheet_text())
	item("Long sword").grab_focus(); await settle()
	await tap(KEY_SPACE)
	require(page().sheet_text() == before, "Space readies the long sword beside the shield; the sheet is as it was:\n" + page().sheet_text())
	await close()

# A carried cursed sword swaps in with a click like any other; once readied
# it stays, so the long sword it put away is refused in the original's words
# rather than swapped back, the two-handed sword is refused rather than
# putting it away, and the cursed sword's row says why it stays.
func check_cursed() -> void:
	await open(1)
	await click(item("Short sword"))
	require(item_text("Short sword") == "Short sword Readied It's cursed" and item("Short sword").disabled
		and item_text("Long sword") == "Long sword Carried Already using another item there" and item("Long sword").disabled
		and item_text(TWO_HANDED) == TWO_HANDED + " Carried Already using another item there" and item(TWO_HANDED).disabled,
		"The cursed sword swapped in stays; the long and two-handed swords are refused:\n" + page().sheet_text())
	var held: String = page().sheet_text()
	for refused in ["Long sword", TWO_HANDED]:
		await click(item(refused))
		require(page().sheet_text() == held and page().sheet_text().contains("THAC0 Short sword") and item_text("Shield") == "Shield Readied",
			"A click on the refused " + refused + " changes nothing")
	await close()

# The portrait is the way to another: a control with the keyboard's focus
# style, which a click, Enter or Space opens the portraits from.
func check_portrait() -> void:
	var picture := portrait()
	var portraits: Window = dialog().get_node("PortraitDialog")
	require(picture != null and picture.focus_mode == Control.FOCUS_ALL and picture.tooltip_text == "Change portrait",
		"The portrait is a control named by its tooltip")
	await click(picture)
	require(portraits.visible, "A click on the portrait opens the portraits")
	# An asset pack enabled while the portraits are open reads their catalog
	# again: the dialog stays open, lists the same portraits and reports nothing.
	var choice: OptionButton = portraits.get_node("%Choice")
	var offered := choice.item_count
	current_scene.asset_pack_enabled("POOLRAD"); await settle()
	require(portraits.visible and choice.item_count == offered and portraits.get_node("%Problem").text.is_empty(),
		"The portraits stay open and listed when the art changes under them")
	portraits.hide(); await settle()
	for key in [KEY_ENTER, KEY_SPACE]:
		portrait().grab_focus(); await settle()
		require(focused() == portrait(), "The portrait takes the keyboard")
		await tap(key)
		require(portraits.visible, OS.get_keycode_string(key) + " on the portrait opens the portraits")
		portraits.hide(); await settle()
	dialog().get_node("Close").grab_focus(); await settle()

func check_town_card_health() -> void:
	for slot in [0, 1]:
		var text: RichTextLabel = member(slot).get("_large_text")
		var health := "AC 4 / HP 20/24" if slot == 0 else "HP 27/27"
		require(text.get_parsed_text().contains(health),
			"The exploration card includes the exact health: " + text.get_parsed_text())
		require(text.size.y + 1 >= text.get_content_height() and
			member(slot).get_rect().size.y >= text.get_rect().end.y - 1,
			"The exploration card contains its full wrapped text")

# Check the actual viewport. sheet_text() includes rows below the fold.
func in_view(words: String) -> bool:
	var frame: Rect2 = page().get_node("%Scroll").get_global_rect()
	for label: Label in body().find_children("*", "Label", true, false):
		if label.is_visible_in_tree() and label.text == words and frame.grow(1).encloses(label.get_global_rect()):
			return true
	return false

func check_opening_matrix() -> void:
	for language in ["en", "es", "fr"]:
		TranslationServer.set_locale(language)
		for dimensions in [Vector2i(1920, 1080), Vector2i(1600, 1000), Vector2i(1120, 800)]:
			for percent in [100, 125, 150, 175, 200]:
				await resize(dimensions.x, dimensions.y, percent)
				await open(0)
				var context := "%s %s at %d%%" % [language, dimensions, percent]
				var scroll: ScrollContainer = page().get_node("%Scroll")
				require(scroll.scroll_vertical == 0 and in_view("Mira Nightfall")
					and in_view(TranslationServer.translate("Elf")), context + ": name and race start in view")
				require(shows_label(TranslationServer.translate("Strength")), context + ": translated scores")
				require(root.get_node("DisplayLayout").percent == percent, context + ": requested text size")
				check_frame(context)
				# Reopening must reset a real previous reading position.
				scroll.scroll_vertical = 200
				await close()
	TranslationServer.set_locale("en")

# Exercise the shared sheet's input contract with sparse presentation data.
func check_sparse_sheet() -> void:
	var original: Dictionary = page()._data
	var data := original.duplicate(true)
	data.portrait = null
	data.conditions = ["Poisoned", "Haste"]
	data.spells[0].levels = []
	page().present(data)
	await settle()
	require(in_view("Poisoned") and in_view("Haste"), "Condition and active effect appear under the name")
	require(section("Identity").find_child("Portrait", true, false) == null and in_view("Mira Nightfall"),
		"Missing art leaves the identity readable without a stale portrait")
	require(shows_label("Magic-user spells") and not shows_label("Magic Missile") and not shows_label("Sleep"),
		"The caster with no levels keeps the heading and no stale spells")
	data.conditions = ["Dead"]
	data.hit_points.value = "0 / 24"
	page().present(data)
	await settle()
	require(in_view("Dead") and in_view("0 / 24") and not shows_label("Haste") and not shows_label("Poisoned"),
		"The dead member shows zero hit points and no previous conditions")
	page().present(original)
	await settle()
	require(not shows_label("Dead") and shows_label("Magic Missile"), "The original member replaces the sparse sheet")

func mouse_button_at(point: Vector2, button: MouseButton, down: bool) -> void:
	var event := InputEventMouseButton.new()
	event.button_index = button
	event.pressed = down
	event.position = point
	event.global_position = point
	event.button_mask = MOUSE_BUTTON_MASK_LEFT if down and button == MOUSE_BUTTON_LEFT else 0
	dialog().push_input(event, true)

func check_pointer_scroll() -> void:
	var scroll: ScrollContainer = page().get_node("%Scroll")
	var bar := scroll.get_v_scroll_bar()
	var center := scroll.get_global_rect().get_center()
	for down in [true, false]:
		mouse_button_at(center, MOUSE_BUTTON_WHEEL_DOWN, down)
	await settle()
	require(bar.value > 0, "The mouse wheel scrolls down inside the sheet")
	for down in [true, false]:
		mouse_button_at(center, MOUSE_BUTTON_WHEEL_UP, down)
	await settle()
	require(bar.value == 0, "Reversing the wheel returns to the opening")
	var start := bar.get_global_rect().get_center()
	start.y = bar.global_position.y + bar.size.y * bar.page / bar.max_value * 0.5
	var motion := InputEventMouseMotion.new()
	motion.relative = Vector2(0, bar.size.y * 0.25)
	motion.position = start + motion.relative
	motion.global_position = motion.position
	motion.button_mask = MOUSE_BUTTON_MASK_LEFT
	mouse_button_at(start, MOUSE_BUTTON_LEFT, true)
	dialog().push_input(motion, true)
	mouse_button_at(motion.position, MOUSE_BUTTON_LEFT, false)
	await settle()
	require(bar.value > 0, "Dragging the scrollbar thumb moves the sheet")
	await tap(KEY_HOME)

func check_text_reflow() -> void:
	var scroll: ScrollContainer = page().get_node("%Scroll")
	scroll.scroll_vertical = roundi(section("Combat").global_position.y - body().global_position.y)
	await settle()
	for percent in [125, 150, 175, 200, 100]:
		await resize(1120, 800, percent)
		require(scroll.scroll_vertical > 0 and in_view("Combat"), "Text size %d keeps Combat in view" % percent)
	scroll.scroll_vertical = 0
	await settle()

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
	await make_roster_leader(); await settle()
	roster.select(0); roster.item_selected.emit(0); await settle()
	await press("PartyPanel/ActionRow2/Explore")
	await settle(20)
	await resize(1120, 800, 200)
	var passage := current_scene.get_node("CampaignTown/%Dialogue") as RichTextLabel
	var proceed := current_scene.get_node("CampaignTown/%Continue") as Button
	var deadline := Time.get_ticks_msec() + 8000
	while proceed.disabled and Time.get_ticks_msec() < deadline:
		await create_timer(0.05).timeout
	await settle()
	require(passage.get_parsed_text().to_upper().contains("GREETINGS, COURAGEOUS") and
		passage.get_visible_line_count() >= mini(3, passage.get_line_count()),
		"Rolf's welcome shows at least three lines at 200%: " + passage.get_parsed_text())
	require(not proceed.disabled and root.get_visible_rect().encloses(proceed.get_global_rect()) and
		not current_scene.get_node("CampaignTown/%Forward").is_visible_in_tree(),
		"Continue is reachable while movement is paused")
	var town := current_scene.get_node("CampaignTown")
	require(town.get_node("%Title").text == "New Phlan", "The arrival heading shows New Phlan")
	require(town.get_node_or_null("%MakeLeader") == null and not town.get_node("%Inventory").is_visible_in_tree(),
		"The exploration view leaves both actions to the record")
	await open(0)
	var make: Button = dialog().get_node("MakeLeader")
	require(member(1).tooltip_text.begins_with("★ ") and make.is_visible_in_tree() and not make.disabled,
		"The selected member's record offers Make Leader for a member who does not lead")
	make.pressed.emit(); await settle()
	require(make.disabled and member(0).tooltip_text.begins_with("★ ") and not member(1).tooltip_text.begins_with("★ ")
		and roster.get_item_text(0).begins_with("★ ") and not roster.get_item_text(1).begins_with("★ "),
		"Make Leader moves the star in town and on the party roster, and is then unavailable")
	await close()
	require(member(0).tooltip_text.split("\n")[1] == "Fighter 4 / Magic-User 4 / Thief 5",
		"The party list names each class's own level: " + member(0).tooltip_text)
	var order := [roster.get_item_text(0), roster.get_item_text(1)]
	var rows := [member(0).tooltip_text, member(1).tooltip_text]

	await resize(1920, 1080)
	# The same character's allowance changes units. Her movement stays in
	# the game's squares and returning to imperial restores the exact bonus.
	var units: OptionButton = current_scene.get_node("GameMenu/Options/Interface/Page/Choices/Units")
	units.select(2)
	units.item_selected.emit(2)
	await settle()
	var metric_sheet := await open(0)
	require(metric_sheet.contains("Load allowance +15.9 kg") and metric_sheet.contains("Movement 12")
		and not metric_sheet.contains(" lb"), "The original sheet converts the signed 35-pound allowance")
	await close()
	units.select(1)
	units.item_selected.emit(1)
	await settle()
	check_numbers(await open(0))
	await check_sparse_sheet()
	await check_pointer_scroll()
	check_wide("1920 x 1080")
	check_page("1920 x 1080", 64, Vector2(136, 48))
	check_inventory_place("1920 x 1080", true)
	check_heading("1920 x 1080", true)
	require(focused() == dialog().get_node("Close"), "The sheet opens with the keyboard on Close")
	await check_keys()
	await check_inventory()
	await check_portrait()
	await check_lone_spell_level("1920 x 1080")
	# Escape closes the sheet and the member's row has the keyboard again.
	await tap(KEY_ESCAPE)
	require(not dialog().visible and root.gui_get_focus_owner() == member(0), "Escape closes the sheet and returns focus to the member's row")
	await open(0)
	await close()
	require(not dialog().visible and root.gui_get_focus_owner() == member(0), "Close returns focus to the member's row")
	await open(0)
	await check_strategy()
	await close()
	# Auto-equip off in the Options: the heading keeps its hint and no strategy.
	await set_auto_equip(false)
	await open(0)
	check_heading("Auto-equip off", false)
	check_inventory_place("Auto-equip off", true)
	await close()
	await set_auto_equip(true)

	# Another member: every section is that member's; the sections it has
	# none of collapse.
	var second: String = await open(1)
	require(second.count("Experience bonus") == 1 and second.contains("Experience bonus +10%")
		and second.find("Advancement") < second.find("Experience bonus")
		and second.find("Experience bonus") < second.find("Ability scores"),
		"The fighter shows one XP bonus under Advancement")
	for shown in ["Bartholomew Ironhand of Phlan", "Human · Male", "Hit points 27 / 27", "4,001 XP", "Fighter 3 8,001 4,000",
			"Strength 18 ", "Shield -1", "Shield readied", "THAC0 Long sword", "Long sword Readied", "Long bow Carried 2 0 0 18 1d6 1d6 21"]:
		require(second.contains(shown), "The second member's sheet shows " + shown + ":\n" + second)
	for other in ["Mira", "Thief skills", "Magic-user spells", "Magic Missile", "per class", "Long sword Carried"]:
		require(not second.contains(other), "Nothing of the first member stays on the second's sheet: " + other + "\n" + second)
	require(section("Group0") == null, "A fighter's sheet has no thief skills or spells section")
	require(shows_label("Range (squares)"), "The bow's range is headed in squares")
	check_frame("Second member")
	require(item_text("Shield") == "Shield Readied" and item_text("Long sword") == "Long sword Readied"
		and item_text("Short sword") == "Short sword Carried" and item_text(TWO_HANDED) == TWO_HANDED + " Carried"
		and page().item_rows().size() == 6,
		"The second member's inventory is its own:\n" + second)
	# At 1120 x 800 the weapons stay a table, the range's heading on two lines.
	await resize(1120, 800)
	require(shows_label("Range\n(sq.)"), "At 1120 x 800 the bow's range is headed in squares in the table")
	check_frame("Second member at 1120 x 800")
	await resize(1920, 1080)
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
	check_heading("1600 x 1000", true)
	reading = section("Abilities").get_parent() as Control
	var bar := scroll.get_v_scroll_bar()
	require(absf(reading.global_position.y - scroll.global_position.y) <= 2 or bar.value >= bar.max_value - bar.page - 1,
		"The section being read stays at the top after a resize: %d" % (reading.global_position.y - scroll.global_position.y))
	check_numbers(page().sheet_text())

	# 1120 x 800 stacks the sections, advancement under the identity.
	await resize(1120, 800)
	check_town_card_health()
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
	check_heading("1120 x 800", true)
	check_numbers(page().sheet_text())

	await check_text_reflow()
	# At 200% the chart splits where the Armor Class turns negative and each
	# weapon is a labelled block; nothing is lost.
	await resize(1120, 800, 200)
	check_town_card_health()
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
	var strategy: Control = heading_parts()["choice"]
	require(strategy != null and strategy.is_visible_in_tree() and section("Inventory").get_global_rect().encloses(strategy.get_global_rect()),
		"At 200% the strategy stays in the inventory's heading")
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
	await check_long_money("1120 x 800 at 200%")
	await close()
	await resize(1920, 1080)

	# Reading the sheets changed nothing but the leader, put back above.
	require([roster.get_item_text(0), roster.get_item_text(1)] == order and [member(0).tooltip_text, member(1).tooltip_text] == rows,
		"Opening the sheets leaves the party as it was")

	await check_opening_matrix()
	# Longer words still fit: the tables' headings and names break between words.
	await resize(1120, 800, 200)
	for language in ["es", "fr"]:
		TranslationServer.set_locale(language)
		await open(0)
		check_frame("1120 x 800 at 200% in " + language)
		await close()
		# The second member's bow adds the range, in squares.
		await open(1)
		require(shows_label("Distancia (casillas)" if language == "es" else "Distance (cases)"),
			"The range is in squares in " + language)
		check_frame("Second member at 1120 x 800 at 200% in " + language)
		await close()
	TranslationServer.set_locale("en")
	await resize(1920, 1080)
	await check_hands()
	await check_cursed()
	restore_files()
	print("Town sheet view passed")
	quit(0)
