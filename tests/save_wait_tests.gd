extends "quick_save_tests.gd"

# The checks' save wait (save_completion.gd) ends when the game has finished a
# save, not when the save's file changes. The worker replaces the file, then
# flushes its folder and reports the result; until then the game still says
# "Saving campaign..." and refuses a load of that file. A wait that went by the
# file alone made the checks after it fail on a disk slow to flush (pull
# request 1406). Here the worker is held with a quick save queued, and the
# check changes the file itself, as the worker's replacement would. Run by
# tests/settings_check.cmake with --game=POOLRAD, --rules=srd, --default-party
# and --save-worker-check.

const STAND_IN := "not a save yet"


func run_checks() -> void:
    change_scene_to_file("res://scenes/startup.tscn")
    await settle()
    await reach_exploring()
    await reach_saving()
    var lifecycle := root.get_node("ApplicationLifecycle") as GameLifecycle
    var path := quick_save_file()
    lifecycle.hold_save_worker_for_check(true)
    await key(KEY_F5)
    require(lifecycle.saving_campaigns() and note() == "Saving campaign...",
        "A queued quick save counts as saving: " + note())
    require(DirAccess.make_dir_recursive_absolute(path.get_base_dir()) == OK, "The saves folder is there")
    var early := FileAccess.open(path, FileAccess.WRITE)
    early.store_string(STAND_IN)
    early.close()

    var wait := {"over": false, "written": false}
    var waiting := func() -> void:
        wait.written = await SAVE_COMPLETION.wait_for_write(self, path)
        wait.over = true
    waiting.call()
    for frame in 30:
        await process_frame
    require(not wait.over, "The wait goes on while the game is saving, though the file has changed")

    lifecycle.hold_save_worker_for_check(false)
    # The wait gives up by itself after 30 seconds.
    while not wait.over:
        await process_frame
    require(wait.written, "The wait ends once the game has finished the save")
    require(not lifecycle.saving_campaigns(), "The game has finished saving when the wait ends")
    require(note() == "Quick saved.", "The game has shown the save's result when the wait ends: " + note())
    require(FileAccess.get_file_as_string(path) != STAND_IN, "The save has replaced the stand-in file")
    print("Save wait passed")
    quit(0)
