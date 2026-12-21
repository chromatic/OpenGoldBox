extends Node

# The one asset pack installation in progress. The application owns it, not the
# Manage asset packs screen, so it carries on when that screen closes and
# starts again after the game was closed or crashed. pending.json in the pack
# folder records it: the game, the catalog entry or the player's ZIP, and
# the folder the pack is installed to. That folder exists only when the
# installation is complete.
#
# Checking a pack decodes every image in it, which is far too slow for the
# main thread while the player plays, so a worker thread does it, and then
# reads the game's load order and the new pack, which is slow as well. The
# download runs on the worker too: a connection's handshake and a write of
# what arrived each take longer than a frame now and then. The rule that
# keeps this safe: from the worker's start until it is joined, only the
# worker touches the download or the installer and what it prepares. The two
# threads share four values, the progress and the request to stop, and both
# reach them through _lock.
#
# Deleting a pack's files, or its download, is slow too. Whatever is to be
# deleted is first renamed to .remove-<token>, which takes no time, and a
# second worker (the sweeper) deletes what has that name. It touches nothing
# else, and nothing else touches them.
signal ended(game: String, folder: String)

const Pack := preload("res://scenes/asset_pack.gd")
const Library := preload("res://scenes/asset_library.gd")
const Installer := preload("res://scenes/asset_install.gd")
const Download := preload("res://scenes/asset_download.gd")
const RETRY_MSEC := 30000
# How long the worker downloads before it looks at the request to stop, and
# how long it waits when the connection has nothing for it.
const SLICE_MSEC := 5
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
var _worker: Thread
var _lock := Mutex.new()
# Behind _lock while the worker runs.
var _stop := false
var _received := 0
var _files_done := 0
var _files := 0
# What the worker read for enabling the pack: the game's load order
# ("library") and the pack ("info"). The main thread's once the worker is
# joined.
var _prepared := {}
var _sweeper: Thread
# Behind _lock: whether the sweeper is at work, and whether more arrived.
var _sweeping := false
var _sweep_again := false
var _retry_at := 0


func _ready() -> void:
    start(GameLifecycle.asset_pack_root(), GameLifecycle.new_art_directory())


func _record() -> String:
    return root.path_join("pending.json")


func _part() -> String:
    return root.path_join("pack.part")


func _installed() -> bool:
    return job.has("folder") and DirAccess.dir_exists_absolute(job.folder)


func _join_sweeper() -> void:
    if _sweeper:
        _sweeper.wait_to_finish()
        _sweeper = null


func _valid(record: Dictionary) -> bool:
    # The folder is deleted when the installation is dropped, so it must be
    # one the game makes. An empty path would be the folder the game runs in.
    if not record.get("game") is String \
            or (record.has("folder") and not (record.folder is String and Library.owned(root, record.folder))):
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
    _join_worker()
    _join_sweeper()
    _download = null
    _installer = null
    _prepared = {}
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
                Library.discard(root, root.path_join(name))
    if _valid(job):
        _next()
    else:
        job = {}
        DirAccess.remove_absolute(_record())
        _discard_part()
        set_process(false)
    sweep()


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
            _received = have
            _download = Download.new()
            _worker = Thread.new()
            _worker.start(_fetch.bind(_download, Library.download_url(job.entry, releases), _part(), bytes))
            return
    _installer = Installer.new()
    if not _installer.start(_part() if job.has("entry") else job.zip, root, job.game, job.get("entry", {})):
        _end(_installer.reason())
        return
    job.folder = _installer.installed
    if _save():
        _start_worker()


# With an installer, installs the pack; then, or at once when the pack was
# installed before a restart, reads what enabling it needs.
func _start_worker() -> void:
    _files_done = 0
    _files = 0
    _prepared = {}
    _worker = Thread.new()
    _worker.start(_work.bind(_installer, _prepared, root, legacy, job.game, job.folder))


# The download is as large as the pack, so the sweeper deletes it. Call
# sweep afterwards.
func _discard_part() -> void:
    var doomed := root.path_join(".remove-" + Crypto.new().generate_random_bytes(12).hex_encode())
    if DirAccess.rename_absolute(_part(), doomed) != OK:
        DirAccess.remove_absolute(_part())


# The worker thread while it downloads. It may use its arguments and what is
# behind _lock, and nothing else of this node.
func _fetch(download: Download, url: String, path: String, bytes: int) -> void:
    download.start(url, path, bytes)
    var stop := false
    while not stop and not download.poll(SLICE_MSEC):
        _lock.lock()
        var waiting := _received == download.received
        _received = download.received
        stop = _stop
        _lock.unlock()
        if waiting:
            OS.delay_msec(SLICE_MSEC)


# The worker thread while it installs. It may use its arguments and what is
# behind _lock, and nothing else of this node.
func _work(installer: Installer, prepared: Dictionary, packs: String, legacy_folder: String,
        game: String, folder: String) -> void:
    var stop := false
    while installer and not stop and not installer.advance(0):
        _lock.lock()
        _files_done = installer.index
        _files = installer.paths.size()
        stop = _stop
        _lock.unlock()
    if stop or (installer and installer.failure):
        return
    # The screen offers no change to the load order while an installation
    # exists, so what is read here is still what is on disk when it is used.
    var library := Library.new()
    prepared.usable = library.select(packs, game, legacy_folder)
    prepared.library = library
    prepared.info = Pack.local(folder, game)


# Stops the worker after the file it is on, or the bytes it has, and waits
# for it. The download or the installer is the main thread's again afterwards.
func _join_worker() -> void:
    if not _worker:
        return
    _lock.lock()
    _stop = true
    _lock.unlock()
    _worker.wait_to_finish()
    _worker = null
    _stop = false


# The game is closing. The record stays, so the installation starts again
# at the next start; the staging folder is swept then.
func _exit_tree() -> void:
    _join_worker()
    _join_sweeper()


# Deletes what was discarded (Library.discard, _discard_part) on the sweeper
# thread. Call it on the main thread after anything was discarded.
func sweep() -> void:
    _lock.lock()
    var busy := _sweeping
    _sweep_again = busy
    _sweeping = true
    _lock.unlock()
    if busy:
        return
    _join_sweeper()
    _sweeper = Thread.new()
    _sweeper.start(_sweep.bind(root))


# The sweeper thread. It may use what is named .remove- in `folder` and
# what is behind _lock, and nothing else.
func _sweep(folder: String) -> void:
    while true:
        var dir := DirAccess.open(folder)
        if dir:
            dir.include_hidden = true
            for name in dir.get_directories():
                if name.begins_with(".remove-"):
                    Installer.remove_tree(folder.path_join(name))
            for name in dir.get_files():
                if name.begins_with(".remove-"):
                    dir.remove(name)
        _lock.lock()
        var again := _sweep_again
        _sweep_again = false
        _sweeping = again
        _lock.unlock()
        if not again:
            return


# Follows the worker: when its download ended, starts the installation or
# waits to try again; when its installation ended, lets go of the download.
# Then, or at once when the pack was installed before a restart, enables
# the pack as soon as the game allows it.
func _process(_delta: float) -> void:
    if _worker:
        if not _worker.is_alive():
            _join_worker()
            if _download:
                var finished := _download
                _download = null
                if not finished.failed:
                    _next()
                elif finished.temporary:
                    _retry_at = Time.get_ticks_msec() + RETRY_MSEC
                else:
                    _end(tr("Download failed. Try again."))
            elif _installer and _installer.failure:
                _end(_installer.reason())
            elif _installer:
                _installer = null
                if job.has("entry"):
                    _discard_part()
                    sweep()
    elif _installed():
        if _prepared.is_empty():
            # Installed before the game was last closed.
            _start_worker()
        elif _may_change_art():
            _enable()
    elif Time.get_ticks_msec() >= _retry_at:
        _next()


# The art must not change under a fight or an event: the hosts say when it may.
func _may_change_art() -> bool:
    for host in get_tree().get_nodes_in_group("asset_pack_hosts"):
        if not host.may_change_art():
            return false
    return true


func _enable() -> void:
    var info: Dictionary = _prepared.info
    var library: Library = _prepared.library
    if not info or not _prepared.usable or not library.add(info):
        _end(tr("Cannot save the load order."))
        return
    # An update's old version was discarded.
    sweep()
    var game: String = job.game
    _end(tr("Installed") + " · " + str(info.name), job.folder)
    get_tree().call_group("asset_pack_hosts", "asset_pack_enabled", game)


# Forgets the installation. Without `folder`, the pack it had installed but
# not yet enabled is deleted with everything else it left.
func _end(text: String, folder := "") -> void:
    _join_worker()
    # Windows keeps an open file from being renamed or deleted.
    _download = null
    _prepared = {}
    if _installer:
        Library.discard(root, _installer.abandon())
        _installer = null
    if job.has("entry"):
        _discard_part()
    if folder.is_empty() and job.has("folder"):
        Library.discard(root, job.folder)
    sweep()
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
        _lock.lock()
        var received := _received
        _lock.unlock()
        return "%s · %s / %s" % [name, String.humanize_size(received),
            String.humanize_size(int(job.entry.bytes))]
    if _worker and _installer:
        _lock.lock()
        var progress := "   %d / %d" % [_files_done, _files]
        _lock.unlock()
        return name + " · " + tr("Verifying and installing") + progress
    if _installed():
        return name + " · " + tr("Installed. Finish the fight or event to use it.")
    return name + " · " + tr("Download interrupted. Retrying…")
