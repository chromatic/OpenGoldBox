extends "volume_options_tests.gd"

# Exercise the real menu in a live fight, including text which the combat
# scene translated only once on entry.
const CHOICES := "Options/Interface/Page/Choices/"

func pick(menu: Node, index: int, value: String) -> void:
	var picker: OptionButton = menu.get_node(CHOICES + "Units")
	picker.select(index)
	picker.item_selected.emit(index)
	await settle()
	var config := ConfigFile.new()
	require(config.load(OS.get_environment("OPENGOLD_SETTINGS_FILE")) == OK and
		config.get_value("interface", "units") == value, "Options saved " + value)

func run_checks() -> void:
	change_scene_to_file("res://scenes/character_creation.tscn")
	await settle()
	var creation := current_scene as Control
	creation.get_node("Party").pressed.emit()
	add_fighter(creation)
	creation.call("start_check_fight")
	await settle()
	var combat := creation.get_node("CampaignCombat")
	var menu: Node = await open_options(creation)
	menu.get_node("Options/Tabs/Row/InterfaceTab").pressed.emit()
	await settle()
	var picker: OptionButton = menu.get_node(CHOICES + "Units")
	var moves: CheckBox = menu.get_node(CHOICES + "ShowMoves")
	if "--units-restart" in OS.get_cmdline_user_args():
		require(not moves.button_pressed, "A new game restores the disabled movement dots")
		require(picker.selected == 2 and "18.3 metres" in combat.get_node("HealingWord").tooltip_text,
			"Opening a new game restores the saved system and applies it before entering a fight")
		print("Unit preferences restored")
		quit(0)
		return
	require(picker.selected == 0 and picker.item_count == 3 and picker.text.begins_with("Automatic (")
		and picker.get_item_text(1) == "Imperial" and picker.get_item_text(2) == "Metric",
		"The new game follows the system and offers both overrides")
	var regional := combat.get_node("HealingWord").tooltip_text as String
	require(("Imperial" in picker.text) == ("60 feet" in regional), "Automatic shows the system in use")
	await pick(menu, 1, "imperial")
	var header: Label = combat.get_node("%LogHeader")
	var original := header.text
	require(" ft" in original and "60 feet" in combat.get_node("HealingWord").tooltip_text,
		"The original remaining movement and spell range use feet")
	await pick(menu, 2, "metric")
	require(" m" in header.text and not " ft" in header.text, "Remaining movement changes in place")
	require("18.3 metres" in combat.get_node("HealingWord").tooltip_text and
		"36.6 metres" in combat.get_node("ScorchingRay").tooltip_text, "Spell ranges round to one decimal")
	var log_text: String = combat.get_node("%Log").text
	require("1.5 metres" in log_text and not "5 feet" in log_text, "Existing log entries are redisplayed")
	await pick(menu, 1, "imperial")
	require(header.text == original, "Changing display units does not spend movement")
	await pick(menu, 0, "automatic")
	require(combat.get_node("HealingWord").tooltip_text == regional, "Automatic restores the regional default")
	await pick(menu, 2, "metric")
	require(moves.button_pressed, "Movement dots default to on")
	moves.button_pressed = false
	await close_options(menu)
	for overlay in combat.battlefield_visuals()["overlays"]:
		require(overlay["kind"] not in ["move_attack", "move_only"], "Closing options hides movement dots")
	for locale in ["es", "fr"]:
		TranslationServer.set_locale(locale)
		change_scene_to_file("res://scenes/combat_demo.tscn")
		await settle()
		var hint: String = current_scene.get_node("HealingWord").tooltip_text
		require(("18,3 metros" if locale == "es" else "18,3 mètres") in hint, "Translated length: " + hint)
	print("Unit options passed")
	quit(0)
