extends SceneTree

# The cheat dialog (docs/CONFIGURATION.md, Cheats), played as a player does:
# F12 does nothing without OPENGOLD_CHEATS=1; with it, F12 opens the dialog
# on the exploration screen, a bad number is refused with nothing changed, and
# Apply changes a member's name, experience, rolled score and the party's gold,
# which the dialog then shows again from the party loaded anew. Run by
# tests/settings_check.cmake with --game=<folder>, --rules=srd and
# --default-party; skipped without the game's files.

var folder := ""
var rules := ""

func _initialize() -> void:
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--game="): folder = arg.trim_prefix("--game=")
		if arg.begins_with("--rules="): rules = arg.trim_prefix("--rules=")
	OS.set_environment("OPENGOLD_CHEATS", "0")
	call_deferred("run_checks")

func require(condition: bool, message: String) -> void:
	if not condition:
		push_error(folder + ": " + message)
		quit(1)

func settle() -> void:
	for frame in range(8): await process_frame

func town() -> Control:
	return current_scene.get_node_or_null("CampaignTown") if current_scene else null

func game_files_here() -> bool:
	if folder == "POOLRAD": return true
	var here := StartupView.game_folder(folder)
	return not here.is_empty() and (FileAccess.file_exists(here.path_join("ITEMS")) or FileAccess.file_exists(here.path_join("ITEMS.1")))

func key(code: Key) -> void:
	var event := InputEventKey.new()
	event.keycode = code
	event.pressed = true
	Input.parse_input_event(event)
	await settle()

func press(path: String) -> void:
	var button: Button = current_scene.get_node(path)
	require(button.visible and not button.disabled, path + " must be there to press")
	button.pressed.emit()
	await settle()

# Opens the in-game menu with the exploring screen's Menu button.
func open_menu() -> Control:
	await press("CampaignTown/%Menu")
	var menu: Control = current_scene.get_node("GameMenu")
	require(menu.visible, "The Menu button must open the in-game menu")
	return menu

func reach_exploring() -> void:
	for wait in range(600):
		await process_frame
		if town() and town().visible: break
	require(town() != null and town().visible, "The game must begin exploring")

# The opening's text plays on until the game may be saved, which is also
# where the cheats may open.
func reach_saving() -> void:
	for attempt in range(400):
		var menu := await open_menu()
		var may_save: bool = not menu.get_node("Menu/Save").disabled
		await press("GameMenu/Menu/Resume")
		if may_save: return
		var continue_button: Button = town().get_node("%Continue")
		if continue_button.visible and not continue_button.disabled:
			continue_button.pressed.emit()
			await settle()
		else:
			# Pool of Radiance's opening walks behind Rolf for some seconds.
			await create_timer(0.25).timeout
	require(false, "The game never allowed saving")

func field(name: String) -> LineEdit:
	return current_scene.get_node("Cheats").find_child(name, true, false)

func type_into(name: String, text: String) -> void:
	field(name).text = text

func apply() -> void:
	var button: Button = current_scene.get_node("Cheats").find_child("Apply", true, false)
	button.pressed.emit()
	await settle()

func message() -> String:
	return current_scene.get_node("Cheats").find_child("Message", true, false).text

func run_checks() -> void:
	if not game_files_here():
		print("Skipped: " + folder + "'s files are not here.")
		quit(0)
		return
	change_scene_to_file("res://scenes/startup.tscn")
	await settle()
	await reach_exploring()
	await reach_saving()
	# Without the variable F12 does nothing.
	await key(KEY_F12)
	require(current_scene.get_node_or_null("Cheats") == null, "F12 must do nothing without OPENGOLD_CHEATS=1")
	OS.set_environment("OPENGOLD_CHEATS", "1")
	# The party roster opens it too: the menu's Exit to main menu goes there.
	await open_menu()
	await press("GameMenu/Menu/MainMenu")
	require(not town().visible, "Exit to main menu must leave the exploration screen")
	await key(KEY_F12)
	require(current_scene.get_node("Cheats").visible, "F12 must open the cheat dialog on the party roster")
	current_scene.get_node("Cheats").find_child("Close", true, false).pressed.emit()
	await settle()
	require(not current_scene.get_node("Cheats").visible, "Close must close the cheat dialog")
	await press("PartyPanel/ActionRow2/Explore")
	require(town().visible, "Explore must go back to exploring")
	await key(KEY_F12)
	var dialog: Window = current_scene.get_node("Cheats")
	require(dialog.visible, "F12 must open the cheat dialog")
	var original_name := field("Name").text
	require(not original_name.is_empty(), "The dialog must show the member's name")
	var original_strength := int(field("Strength").text)
	# A bad number is refused, and nothing changes.
	type_into("Experience", "plenty")
	await apply()
	require(message().begins_with("Experience must be"), "A bad number must be refused: " + message())
	require(field("Name").text == original_name, "A refused change must change nothing")
	# Apply changes them all; the dialog shows what the loaded party holds.
	var stronger := 17 if original_strength != 17 else 16
	type_into("Name", "Cheater")
	type_into("Experience", "900")
	type_into("Gold", "12345")
	type_into("Strength", str(stronger))
	await apply()
	require(message() == "Applied", "Apply must say so: " + message())
	require(field("Name").text == "Cheater", "The name must change: " + field("Name").text)
	require(field("Experience").text == "900", "The experience must change: " + field("Experience").text)
	require(field("Gold").text == "12345", "The gold must change: " + field("Gold").text)
	require(field("Strength").text == str(stronger), "The score must change: " + field("Strength").text)
	# A score outside 3 to 18 is refused too.
	type_into("Strength", "19")
	await apply()
	require(message().begins_with("Strength must be"), "A score above 18 must be refused: " + message())
	print("Cheat dialog passed: F12 needs OPENGOLD_CHEATS=1, opens on the roster and while exploring; name, experience, score and gold change.")
	quit(0)
