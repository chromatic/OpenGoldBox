extends SceneTree

# Checks of the SRD character-creation pages around the scores, at the sizes
# and text scales the players use.

func _initialize() -> void:
	call_deferred("run_checks")

func require(condition: bool, message: String) -> void:
	if not condition:
		push_error(message)
		quit(1)
		assert(condition, message)

func settle(frames := 6) -> void:
	for frame in range(frames):
		await process_frame

func node(path: String) -> Node:
	return current_scene.get_node(path)

func press(path: String) -> void:
	var button: Button = node(path)
	require(not button.disabled, "Disabled control: " + path)
	button.pressed.emit()
	await settle()

func rect(path: String) -> Rect2:
	return (node(path) as Control).get_global_rect()

# At 1920 x 1080 and 100% text the dice page keeps the frame of the steps
# beside it: the step list, title, instruction, and Back and Next in place.
func check_frame(alignment: Dictionary) -> void:
	var form := node("LargeTextForm")
	require(not form.handles_layout(), "The dice page stacks its rows at 1920 x 1080")
	for path in ["StepList", "PageTitle", "Instructions", "Back", "Next"]:
		require((node(path) as Control).is_visible_in_tree(), "The dice page hides " + path)
		require(rect(path) == alignment[path], "%s moved between Alignment and the dice page" % path)
	require(not (node("Instructions") as Label).text.is_empty(), "The dice page has no instruction")
	var page := rect("PageBounds")
	for path in ["Background", "Bonus", "DiceHint", "Ability0", "Dice0", "Score5", "BonusScore5",
			"Roll", "SwapHint", "TargetsTitle", "Targets", "TargetHint"]:
		require(page.encloses(rect(path)), "%s lies outside the page" % path)
	for i in 6:
		require(not rect("Ability%d" % i).intersects(rect("DiceHint")), "The dice hint covers a row")
		if i < 5:
			require(not rect("BonusScore%d" % i).intersects(rect("Ability%d" % (i + 1))), "A bonus covers the next row")
	# Like every other step, it stacks in a narrow window and with large text.
	root.size = Vector2i(1600, 1000)
	await settle()
	require(form.handles_layout(), "The dice page does not stack at 1600 wide")
	root.size = Vector2i(1920, 1080)
	root.get_node("DisplayLayout").set_text_size(200)
	await settle()
	require(form.handles_layout(), "The dice page does not stack with large text")
	root.get_node("DisplayLayout").set_text_size(100)
	await settle()

func run_checks() -> void:
	change_scene_to_file("res://scenes/character_creation.tscn")
	await settle()
	root.size = Vector2i(1920, 1080)
	await settle()
	var name: LineEdit = node("Name")
	name.text = "Dicey"
	name.text_changed.emit(name.text)
	await settle()
	await press("Next")
	var alignment := {}
	for path in ["StepList", "PageTitle", "Instructions", "Back", "Next"]:
		alignment[path] = rect(path)
	await press("Next")
	require(node("DiceHint").is_visible_in_tree(), "The dice page did not open")
	await check_frame(alignment)
	print("SRD creation view passed")
	quit(0)
