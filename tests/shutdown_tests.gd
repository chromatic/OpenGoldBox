extends SceneTree

# Use --shutdown-close or --shutdown-key; optional --shutdown-second,
# --shutdown-dialog, and --shutdown-paused exercise different active views.
func _initialize() -> void:
	call_deferred("run_check")

func settle() -> void:
	for frame in range(6):
		await process_frame

func splash_texture() -> Texture2D:
	if current_scene.name != "Startup":
		return null
	return current_scene.get_node("ImageFit/Image").texture

# Keep a sound active through teardown without depending on installed game files.
func play_sound() -> bool:
	var pcm := PackedByteArray()
	pcm.resize(44100)
	var sound := AudioStreamWAV.new()
	sound.format = AudioStreamWAV.FORMAT_16_BITS
	sound.mix_rate = 22050
	sound.data = pcm
	var player := AudioStreamPlayer.new()
	current_scene.add_child(player)
	player.stream = sound
	player.play()
	return player.has_stream_playback()

func run_check() -> void:
	var args := OS.get_cmdline_user_args()
	change_scene_to_file("res://scenes/startup.tscn")
	await settle()
	if current_scene == null or not root.has_node("ApplicationLifecycle"):
		push_error("Application startup/lifecycle missing")
		quit(1)
		return
	if args.has("--shutdown-second"):
		var advance := InputEventKey.new()
		advance.keycode = KEY_SPACE
		advance.pressed = true
		Input.parse_input_event(advance)
		await settle()
	var original_scene := current_scene.name
	# First-run setup has no splash texture yet.
	var original_texture := splash_texture()
	var window: Window = root
	if args.has("--shutdown-dialog"):
		window = Window.new()
		current_scene.add_child(window)
		var field := LineEdit.new()
		window.add_child(field)
		window.show()
		field.grab_focus()
	current_scene.tree_exiting.connect(func():
		print("Shutdown check passed: scene teardown after ", "close" if args.has("--shutdown-close") else "Ctrl+X", " from ", original_scene))
	if not play_sound():
		push_error("Shutdown check needs an active sound")
		quit(1)
		return
	if args.has("--shutdown-paused"):
		paused = true
	if args.has("--shutdown-close"):
		root.close_requested.emit()
		root.close_requested.emit() # repeated requests must be harmless
	else:
		var event := InputEventKey.new()
		event.keycode = KEY_X
		event.ctrl_pressed = true
		event.pressed = true
		if args.has("--shutdown-dialog"):
			window.window_input.emit(event)
		else:
			Input.parse_input_event(event)
		if original_scene == "Startup" and splash_texture() != original_texture:
			push_error("Ctrl+X advanced the splash")
			quit(1)
			return
	await settle()
	push_error("Shutdown request did not exit")
	quit(1)
