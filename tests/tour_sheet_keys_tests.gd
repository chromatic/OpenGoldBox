extends SceneTree

# The exploration screen's own member sheet, on the town played on its own
# (its SRD fighter): Enter on the selected member's row opens it, as V does,
# and Escape closes it and gives the keyboard back to the control that had it.
# A click on a row leaves Enter to the text, as it was.

func _initialize() -> void:
	call_deferred("run_checks")

func require(condition: bool, message: String) -> void:
	if not condition:
		push_error(message)
		quit(1)
		assert(condition, message)

func settle(frames := 8) -> void:
	for frame in range(frames): await process_frame

func tap(key: Key) -> void:
	for pressed in [true, false]:
		var event := InputEventKey.new()
		event.keycode = key
		event.physical_keycode = key
		event.pressed = pressed
		Input.parse_input_event(event)
		await process_frame
	await settle()

func town() -> Control:
	return current_scene

func row() -> Button:
	return town().get_node("%PartyList/Rows/Member0")

func sheet() -> Window:
	return town().get_node("MemberSheet")

func run_checks() -> void:
	root.gui_embed_subwindows = true
	root.size = Vector2i(1920, 1080)
	TranslationServer.set_locale("en")
	change_scene_to_file("res://scenes/rolf_tour.tscn")
	await settle(30)
	require(row().visible and row().theme_type_variation == &"SelectedMemberRow",
		"The town on its own shows its fighter, selected")

	# Enter on the selected member's row, reached by the keyboard.
	row().grab_focus(); await settle()
	await tap(KEY_ENTER)
	require(sheet().visible and sheet().get_node("%Text").get_parsed_text().begins_with("Adventurer"),
		"Enter on the selected member's row opens the member's sheet: %s %s, focus %s" % [sheet().visible, sheet().get_node("%Text").get_parsed_text().left(40), root.gui_get_focus_owner()])
	await tap(KEY_ESCAPE)
	require(not sheet().visible, "Escape closes the town's own sheet")
	require(root.gui_get_focus_owner() == row(), "Escape gives the keyboard back to the member's row")

	# Space does the same.
	await tap(KEY_SPACE)
	require(sheet().visible, "Space on the selected member's row opens the member's sheet")
	await tap(KEY_ESCAPE)
	require(not sheet().visible and root.gui_get_focus_owner() == row(), "Escape closes it again")

	# V opens the selected member's sheet wherever the keyboard is.
	var replay: Button = town().get_node("%Restart")
	replay.grab_focus(); await settle()
	require(root.gui_get_focus_owner() == replay, "Replay tour takes the keyboard")
	await tap(KEY_V)
	require(sheet().visible, "V opens the selected member's sheet")
	await tap(KEY_ESCAPE)
	require(not sheet().visible and root.gui_get_focus_owner() == replay, "Escape returns the keyboard to Replay tour")

	# A click focuses the row without showing it: Enter then goes on with the
	# text, as before.
	var click_at := root.get_final_transform() * row().get_global_rect().get_center()
	for pressed in [true, false]:
		var click := InputEventMouseButton.new()
		click.button_index = MOUSE_BUTTON_LEFT
		click.pressed = pressed
		click.position = click_at
		click.global_position = click_at
		root.push_input(click)
	await settle()
	require(row().has_focus() and not row().has_focus(true), "A click focuses the row without showing the focus")
	await tap(KEY_ENTER)
	require(not sheet().visible, "Enter after a click on the row does not open the sheet")
	print("Tour sheet keys passed")
	quit(0)
