extends "startup_menu_tests.gd"

const PALADINS := "Options/Options/Gameplay/Scroll/Page/Choices/PoolPaladins"


func has_choice(label: String) -> bool:
	var choices: ItemList = current_scene.get_node("Choices")
	for index in choices.item_count:
		if choices.get_item_text(index) == label:
			return not choices.is_item_disabled(index)
	return false


func run_checks() -> void:
	var restart := OS.get_cmdline_user_args().has("--pool-paladins-off")
	await open_main_menu()
	await pick("POOLRAD")
	await press_key()
	await press("GameMenu/Buttons/Options")
	await press_option_tab(current_scene.get_node("Options"), "POOLRAD")
	var option: OptionButton = current_scene.get_node(PALADINS)
	require(option.is_visible_in_tree() and option.selected == int(restart),
		"Pool enables the Paladin by default and retains an explicit Off on restart")
	await press("Options/Options/Close")
	await create_new_party(true)
	var name: LineEdit = current_scene.get_node("Name")
	name.text = "Rowan"
	name.text_changed.emit(name.text)
	await choose("Dwarf")
	await press("Next")
	require(not has_choice("Paladin"), "Dwarves cannot become Paladins")
	await press("Back")
	await choose("Human")
	await press("Next")
	require(has_choice("Paladin") != restart, "The Pool class list follows the switch")
	if restart:
		print("Pool Paladin Off restored")
		quit(0)
		return
	await choose("Paladin")
	var preview: String = current_scene.get_node("Description").get_parsed_text()
	var numbers := preview.replace(",", "")
	require(numbers.contains("2751") and numbers.contains("175001") and not numbers.contains("350001"),
		"The preview includes the first advancement and Pool's eighth-level cap")
	require(preview.contains("Detect Evil") and preview.contains("two levels lower"),
		"The class preview explains the Paladin's combat abilities")
	await press("Next")
	require(has_choice("Lawful Good") and not has_choice("Neutral Good") and not has_choice("Lawful Evil"),
		"Only lawful good is available for a Paladin")
	await open_main_menu()
	await pick("POOLRAD")
	await press_key()
	await press("GameMenu/Buttons/Options")
	await press_option_tab(current_scene.get_node("Options"), "POOLRAD")
	var gameplay: OptionButton = current_scene.get_node(PALADINS)
	gameplay.select(1)
	gameplay.item_selected.emit(1)
	await press("Options/Options/Close")
	print("Pool Paladin default passed")
	quit(0)
