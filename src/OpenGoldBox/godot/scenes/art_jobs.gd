extends Node

# The one art pack installation in progress. The application owns it, not the
# Manage art packs screen, so it carries on when that screen closes and
# starts again after the game was closed or crashed. pending.json in the pack
# folder records it: the game, the catalog entry or the player's ZIP, and
# the folder the pack is installed to. That folder exists only when the
# installation is complete.
signal ended(game: String, folder: String)

const Pack := preload("res://scenes/art_pack.gd")
const Library := preload("res://scenes/art_library.gd")
const Installer := preload("res://scenes/art_install.gd")
const Download := preload("res://scenes/art_download.gd")
const RETRY_MSEC := 30000
# The player may be in a fight meanwhile: leave most of each frame to the game.
const STEP_MSEC := 4
var root := ""
var legacy := ""
var job := {}
# How the last installation ended, for the screen's status line.
var message := ""
# The tests stand in their own releases and signing key.
var releases := Library.URL
var public_key := Library.PUBLIC_KEY
var _download: Download
var _installer: Installer
var _retry_at := 0


func _ready() -> void:
    start(GameLifecycle.art_pack_root(), GameLifecycle.new_art_directory())


func _record() -> String:
    return root.path_join("pending.json")


func _part() -> String:
    return root.path_join("pack.part")


func _installed() -> bool:
    return job.has("folder") and DirAccess.dir_exists_absolute(job.folder)


func _valid(record: Dictionary) -> bool:
    if not record.get("game") is String or not record.get("folder", "") is String \
            or not (record.get("folder", "").is_empty() or Library.owned(root, record.folder)):
        return false
    if not record.get("entry") is Dictionary:
        return record.get("zip") is String
    # A pack that is installed already was checked in full.
    if record.has("folder") and DirAccess.dir_exists_absolute(record.folder):
        return true
    # A download must still be one the signed catalog names.
    var catalog := Library.verify(Pack.read_dict(root.path_join("catalog.json"), Library.MAX_CATALOG), public_key)
    return record.entry in catalog.get("packs", [])


# Picks up the installation the last run left, if any.
func start(folder: String, legacy_folder: String) -> void:
    _download = null
    _installer = null
    root = folder
    legacy = legacy_folder
    message = ""
    job = Pack.read_dict(_record())
    var dir := DirAccess.open(root)
    if dir:
        # No installation is running yet, so every staging folder is a leftover.
        dir.include_hidden = true
        for name in dir.get_directories():
            if name.begins_with(".install-"):
                Installer.remove_tree(root.path_join(name))
    if _valid(job):
        _next()
    else:
        job = {}
        DirAccess.remove_absolute(_record())
        DirAccess.remove_absolute(_part())
        set_process(false)


func download(game: String, entry: Dictionary) -> void:
    _begin({"game": game, "entry": entry})


func install_zip(game: String, path: String) -> void:
    _begin({"game": game, "zip": path})


func _begin(record: Dictionary) -> void:
    if job:
        return
    job = record
    message = ""
    DirAccess.make_dir_recursive_absolute(root)
    if _save():
        _next()


func _save() -> bool:
    if Pack.save(_record(), JSON.stringify(job).to_utf8_buffer()):
        return true
    _end(tr("Check free space and write access."))
    return false


# Starts the step the record and the files on disk call for.
func _next() -> void:
    set_process(true)
    if _installed():
        return
    if job.has("entry"):
        var bytes := int(job.entry.bytes)
        var file := FileAccess.open(_part(), FileAccess.READ)
        var have := file.get_length() if file else 0
        file = null
        if have != bytes:
            if not Installer.space(root, bytes * 2 - have):
                _end(tr("Check free space and write access."))
                return
            _download = Download.new()
            _download.start(Library.download_url(job.entry, releases), _part(), bytes)
            return
    _installer = Installer.new()
    if not _installer.start(_part() if job.has("entry") else job.zip, root, job.game, job.get("entry", {})):
        _end(_installer.failure)
        return
    job.folder = _installer.installed
    _save()


func _process(_delta: float) -> void:
    if _download:
        if _download.poll(STEP_MSEC):
            var finished := _download
            # Windows keeps an open file from being read or deleted.
            _download = null
            if not finished.failed:
                _next()
            elif finished.temporary:
                _retry_at = Time.get_ticks_msec() + RETRY_MSEC
            else:
                _end(tr("Download failed. Try again."))
    elif _installer:
        if _installer.advance(STEP_MSEC):
            if _installer.failure:
                _end(_installer.failure)
            else:
                _installer = null
                if job.has("entry"):
                    DirAccess.remove_absolute(_part())
    elif _installed():
        if _may_change_art():
            _enable()
    elif Time.get_ticks_msec() >= _retry_at:
        _next()


# The art must not change under a fight or an event: the hosts say when it may.
func _may_change_art() -> bool:
    for host in get_tree().get_nodes_in_group("art_pack_hosts"):
        if not host.may_change_art():
            return false
    return true


func _enable() -> void:
    var info := Pack.local(job.folder, job.game)
    var library := Library.new()
    if not info or not library.select(root, job.game, legacy) or not library.add(info):
        _end(tr("Cannot save the load order."))
        return
    var game: String = job.game
    _end(tr("Installed") + " · " + str(info.name), job.folder)
    get_tree().call_group("art_pack_hosts", "art_pack_enabled", game)


# Forgets the installation. Without `folder`, the pack it had installed but
# not yet enabled is deleted with everything else it left.
func _end(text: String, folder := "") -> void:
    _download = null
    if _installer:
        _installer.cancel()
        _installer = null
    if job.has("entry"):
        DirAccess.remove_absolute(_part())
    if folder.is_empty() and job.has("folder"):
        Installer.remove_tree(job.folder)
    var game: String = job.game
    job = {}
    DirAccess.remove_absolute(_record())
    message = text
    set_process(false)
    ended.emit(game, folder)


func cancel() -> void:
    if job:
        _end("")


func status() -> String:
    if not job:
        return message
    var name := str(job.entry.name) if job.has("entry") else str(job.zip).get_file()
    if _download:
        return "%s · %s / %s" % [name, String.humanize_size(_download.received),
            String.humanize_size(_download.total)]
    if _installer:
        return name + " · " + tr("Verifying and installing") + "   %d / %d" % [
            _installer.index, _installer.paths.size()]
    if _installed():
        return name + " · " + tr("Installed. Finish the fight or event to use it.")
    return name + " · " + tr("Download interrupted. Retrying…")
