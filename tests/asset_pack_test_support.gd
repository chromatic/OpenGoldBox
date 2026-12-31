extends RefCounted

const Library := preload("res://scenes/asset_library.gd")
const Pack := preload("res://scenes/asset_pack.gd")


static func set_enabled(folder: String, enabled: bool, game := "POOLRAD") -> bool:
    var library := Library.new()
    var root := GameLifecycle.asset_pack_root()
    if DirAccess.make_dir_recursive_absolute(root) != OK or not library.select(root, game, ""):
        return false
    if folder not in library.enabled and folder not in library.disabled:
        var pack := Pack.local(folder, game)
        if pack.is_empty() or not library.add(pack):
            return false
    return (folder in library.enabled) == enabled or library.change(folder, 0)


static func remove(folder: String, game := "POOLRAD") -> bool:
    var library := Library.new()
    if not library.select(GameLifecycle.asset_pack_root(), game, ""):
        return false
    return library.remove(folder)
