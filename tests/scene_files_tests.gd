extends SceneTree

# A scene file the game asks for is read once in a run (issue 1466). Godot alone
# forgets a loaded file as soon as the nodes are made from it, so the game read
# and parsed the same file again for the next screen, row or dialog. The game
# menu's scene stands for them all: character creation makes its menu from it.
# Run using Godot against src/OpenGoldBox/godot with --script.
const MENU := "res://scenes/game_menu.tscn"

func _initialize() -> void:
    call_deferred("run_checks")

func require(ok: bool, message: String) -> void:
    if not ok:
        push_error(message)
        quit(1)
        assert(ok, message)

func settle() -> void:
    for frame in range(4):
        await process_frame

func run_checks() -> void:
    require(not ResourceLoader.has_cached(MENU), "Nothing has read the menu's scene before a screen asks")
    require(change_scene_to_file("res://scenes/character_creation.tscn") == OK,
            "Character creation opens")
    await settle()
    require(current_scene.has_node("GameMenu"), "Character creation made its menu")
    require(ResourceLoader.has_cached(MENU), "The menu's scene stays loaded once the menu is made")
    unload_current_scene()
    await settle()
    require(ResourceLoader.has_cached(MENU), "It stays loaded when the screen that asked has gone")
    print("Scene files are read once")
    quit()
