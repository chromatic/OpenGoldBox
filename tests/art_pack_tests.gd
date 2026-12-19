extends SceneTree

const Pack := preload("res://scenes/art_pack.gd")
const Library := preload("res://scenes/art_library.gd")
const Installer := preload("res://scenes/art_install.gd")
const ART := "missiles/boulder.png"
var fixtures := ""
var folder := ""


func _initialize() -> void:
    for arg in OS.get_cmdline_user_args():
        if arg.begins_with("--art-fixtures="):
            fixtures = arg.trim_prefix("--art-fixtures=")
    folder = OS.get_environment("OPENGOLD_SETTINGS_FILE").get_base_dir().path_join("Pôol")
    OS.set_environment("OPENGOLD_NEW_ART_DIR", "")
    run.call_deferred()


func check(ok: bool, message: String) -> void:
    if not ok:
        push_error(message)
        quit(1)
        assert(ok, message)


func install(pack: String, game := "POOLRAD", expected := {}) -> Dictionary:
    var job := Installer.new()
    if not job.start(fixtures.path_join(pack + ".zip"), folder, game, expected):
        return {}
    while not job.advance():
        pass
    return {} if job.failure else Pack.local(job.installed, game)


func run() -> void:
    var first := install("first")
    check(first.has("groups") and first.groups.has(ART), "Complete ZIP installs")
    check(Pack.artist(first, ART) == "Artist" and Pack.artist(first, "other") == "Team",
        "Per-image credit overrides the default")
    var library := Library.new()
    check(library.select(folder, "POOLRAD", "") and library.add(first), "First enabled")
    var second := install("second")
    check(library.add(second) and library.in_use(ART) == first.folder, "Priority one wins")
    check(library.change(second.folder, -1) and library.in_use(ART) == second.folder, "Move up")
    check(library.change(second.folder, 1) and library.in_use(ART) == first.folder, "Move down")
    check(library.change(first.folder, 0) and library.in_use(ART) == second.folder, "Disable")
    var update := install("update")
    check(library.add(update) and library.disabled == [update.folder], "Update preserves disabled")
    check(library.change(update.folder, 0) and library.enabled == [second.folder, update.folder],
        "Re-enable adds to the bottom")
    library.hidden = ["missiles"]
    check(not library.in_use(ART), "Original wins")
    var before := Library.profile(folder, "POOLRAD", "")
    for name in ["link", "escape", "script", "case", "broken", "partial", "truncated", "corrupt"]:
        check(install(name).is_empty(), "Rejected invalid ZIP " + name)
    check(install("first", "CURSE").is_empty(), "Incompatible title")
    var job := Installer.new()
    var source := fixtures.path_join("first.zip")
    check(job.start(source, folder, "POOLRAD"), "Start offline import")
    job.cancel()
    check(not job.stage and not FileAccess.file_exists(folder.path_join("outside.png")), "Canceled safely")
    var expected := Pack.read_dict(first.folder.path_join(Pack.MANIFEST))
    expected.bytes = FileAccess.open(source, FileAccess.READ).get_length()
    expected.sha256 = "0".repeat(64)
    check(install("first", "POOLRAD", expected).is_empty(), "Rejected wrong archive digest")
    check(Library.verify({"payload": "e30=", "signature": "AAAA"}).is_empty(), "Rejected bad catalog signature")
    check(Library.profile(folder, "POOLRAD", "") == before, "Failed updates preserve previous versions")
    for title in ["CURSE", "SECRET", "GATEWAY", "DARKNESS", "TREASURE", "UA", "COK", "DKK", "DQK",
            "buck-rogers-countdown-to-doomsday", "buck-rogers-matrix-cubed"]:
        check(library.select(folder, title, "") and library.enabled.is_empty(), title + " is isolated")
    check(library.select(folder, "POOLRAD", "") and library.enabled == before.enabled, "Order persists")

    var view := load("res://scenes/art_packs.tscn").instantiate() as Control
    root.add_child(view)
    # Local checks never depend on the network.
    view.set("_next_refresh", int(Time.get_unix_time_from_system()) + 60)
    view.call("open_packs", folder, "", {"POOLRAD": "Pool of Radiance", "COK": "Champions of Krynn"},
        "POOLRAD", false, false, false)
    await process_frame
    view.get_node("%Order").pressed.emit()
    view.get_node("%Rows").get_child(1).pressed.emit()
    view.get_node("%Up").pressed.emit()
    check(view.get("selected").folder == update.folder and view.get("library").in_use(ART) == update.folder,
        "Move keeps selection and changes provider")
    view.get_node("%Disable").pressed.emit()
    check(view.get("library").in_use(ART) == second.folder, "Disable shows next provider")
    view.get_node("%Game").item_selected.emit(1)
    check(view.get("library").enabled.is_empty(), "Switching game shows the correct profile")
    view.get_node("%Back").pressed.emit()
    check(not view.visible, "Back closes the manager")
    print("Art pack checks passed")
    quit(0)
