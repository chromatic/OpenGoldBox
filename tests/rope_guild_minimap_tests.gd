extends "town_screen_check.gd"

const POSITION := "GameMenu/Options/Gameplay/Scroll/Page/Choices/AlwaysShowPosition"


func _initialize() -> void:
	call_deferred("run_checks")


func require(ok: bool, message: String) -> void:
	if not ok:
		push_error(message)
		quit(1)
		assert(ok, message)


func coordinates() -> String:
	return town().get_node("%Coordinates").text


func minimap_hidden() -> bool:
	var title: Label = town().get_node("%MapTitle")
	return title.is_visible_in_tree() and title.text == "No map here"


func run_checks() -> void:
	root.gui_embed_subwindows = true
	var opted_out := OS.get_cmdline_user_args().has("--position-off")
	change_scene_to_file("res://scenes/startup.tscn")
	for frame in range(600):
		if current_scene and town() and town().is_visible_in_tree():
			break
		await process_frame
	require(current_scene and town() and town().is_visible_in_tree(), "Load the Slums door fixture")
	require(coordinates().begins_with("Slums 6, 10 South") and not minimap_hidden(),
		"The party is outside the Old Rope Guild: " + coordinates())
	EXPLORATION_INPUT.tap(root, KEY_UP)
	for frame in range(300):
		if not coordinates().begins_with("Slums 6, 10 South") and town_is_idle():
			break
		await process_frame
	if opted_out:
		require(coordinates().begins_with("Slums, facing South") and minimap_hidden(),
			"After restart the saved Off hides the minimap in the Guild: " + coordinates())
		print("Rope Guild minimap off preference restored")
		quit(0)
		return

	require(coordinates().begins_with("Slums 6, 11 South") and not minimap_hidden(),
		"Stepping into the Guild leaves the minimap and coordinates visible by default: " + coordinates())
	require(await press("CampaignTown/%Menu") and await press("GameMenu/Menu/Options"), "Open Gameplay Options")
	var position: OptionButton = node(POSITION)
	require(position.selected == 0, "Always show the position defaults to On")
	position.select(1)
	position.item_selected.emit(1)
	await press("GameMenu/Options/Close")
	await press("GameMenu/Menu/Resume")
	require(coordinates().begins_with("Slums, facing South") and minimap_hidden(),
		"Turning the option off hides the minimap in the Guild immediately")
	print("Rope Guild minimap defaults on")
	quit(0)
