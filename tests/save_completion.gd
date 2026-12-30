extends RefCounted

# A save completes on the worker's wall clock, including in fixed-FPS checks.
static func wait_for_write(tree: SceneTree, path: String, previous := PackedByteArray()) -> bool:
    var deadline := Time.get_ticks_msec() + 30000
    while Time.get_ticks_msec() < deadline:
        if FileAccess.file_exists(path) and FileAccess.get_file_as_bytes(path) != previous:
            await tree.process_frame
            return true
        await tree.process_frame
    return false
