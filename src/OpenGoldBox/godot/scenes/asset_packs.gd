extends Panel

signal closed(changed: bool)

const Library := preload("res://scenes/asset_library.gd")
const Pack := preload("res://scenes/asset_pack.gd")
var library := Library.new()
var catalog := {}
var selected := {}
var browsing := true
var overlaps := []
var page := 0
var _legacy := ""
var _active := ""
var _changed := false
var _locked := false
var _refreshing := false
var _next_refresh := 0
var _cache := {}
var _selected_row: Button
var _original := ""
# The installation in progress belongs to the application (asset_jobs.gd), so
# it carries on when this screen closes.
@onready var jobs := get_node("/root/ApplicationLifecycle/AssetPackJobs")


class PackRow extends Button:
    var manager: Panel
    var path: String

    func _get_drag_data(_position: Vector2) -> Variant:
        if path.is_empty() or disabled:
            return null
        var preview := Label.new()
        preview.text = text.get_slice("\n", 0)
        preview.theme_type_variation = &"LabelText16"
        set_drag_preview(preview)
        return {"manager": manager, "pack": path}

    func _can_drop_data(position: Vector2, data: Variant) -> bool:
        return not path.is_empty() and not disabled and data is Dictionary \
            and data.get("manager") == manager \
            and manager.drop_delta(data["pack"], path, position.y >= size.y * 0.5) != 0

    func _drop_data(position: Vector2, data: Variant) -> void:
        var source: String = data["pack"]
        manager.change_order(source, manager.drop_delta(source, path, position.y >= size.y * 0.5))


func _ready() -> void:
    set_process(false)
    %Back.pressed.connect(back)
    %Browse.pressed.connect(_tab.bind(true))
    %Order.pressed.connect(_tab.bind(false))
    %Refresh.pressed.connect(refresh)
    %Local.pressed.connect(func(): %File.popup_centered_ratio(0.8))
    %File.dir_selected.connect(add_folder)
    %File.file_selected.connect(_install_zip)
    %Game.item_selected.connect(_game)
    %Up.pressed.connect(change.bind(-1))
    %Down.pressed.connect(change.bind(1))
    %Disable.pressed.connect(change.bind(0))
    %Remove.pressed.connect(_remove)
    %Confirm.confirmed.connect(_uninstall)
    %Previous.pressed.connect(_step.bind(-1))
    %Next.pressed.connect(_step.bind(1))
    %Download.pressed.connect(_download)
    %Request.request_completed.connect(_completed)
    %Cancel.pressed.connect(jobs.cancel)
    jobs.ended.connect(_job_ended)
    resized.connect(_layout)
    get_window().size_changed.connect(_layout)
    theme_changed.connect(_layout, CONNECT_DEFERRED)


func _layout() -> void:
    if is_visible_in_tree():
        var compact := get_window().size.x <= 1200
        %Body.vertical = compact or get_theme_default_font_size() >= 32
        %Pictures.custom_minimum_size.y = 250 if %Body.vertical else 340


func summary(root: String, game: String, legacy: String) -> String:
    var state := Library.profile(root, game, legacy)
    var text := tr("%d enabled · %d disabled") % [state.get("enabled", []).size(), state.get("disabled", []).size()]
    return text + " · " + tr("Installing…") if jobs.job else text


func open_packs(root: String, legacy: String, games: Dictionary, active: String,
        portraits: bool, walls: bool, combat: bool) -> void:
    _legacy = legacy
    _active = active
    _changed = false
    browsing = true
    library.root = root
    library.hidden = []
    var labels := PackedStringArray()
    if portraits:
        library.hidden.append("portraits")
        labels.append(tr("Portraits"))
    if walls:
        library.hidden.append_array(["walls", "closeups"])
        labels.append(tr("3D view"))
    if combat:
        library.hidden.append_array(["monsters", "missiles"])
        labels.append(tr("Combat"))
    _original = tr("Original") + " · " + ", ".join(labels) if labels else ""
    DirAccess.make_dir_recursive_absolute(root)
    catalog = Library.verify(Pack.read_dict(root.path_join("catalog.json"), Library.MAX_CATALOG))
    %Game.clear()
    for game in games:
        %Game.add_item(games[game])
        %Game.set_item_metadata(%Game.item_count - 1, game)
    show()
    _layout()
    _game(games.keys().find(active))
    _report()
    %Browse.grab_focus()
    var cached := root.path_join("catalog.json")
    if Time.get_unix_time_from_system() >= _next_refresh and (not catalog or
            Time.get_unix_time_from_system() - FileAccess.get_modified_time(cached) > 21600):
        refresh()


func _game(i: int) -> void:
    %Game.select(i)
    _locked = not library.select(library.root, %Game.get_item_metadata(i), _legacy)
    if _locked:
        %Status.text = tr("Cannot read the saved load order.")
    elif OS.get_environment("OPENGOLD_NEW_ART_DIR"):
        %Status.text = tr("OPENGOLD_NEW_ART_DIR overrides these choices.")
    else:
        %Status.text = _original
    _tab(browsing)


func _tab(browse: bool, keep := "") -> void:
    browsing = browse
    %Browse.set_pressed_no_signal(browse)
    %Order.set_pressed_no_signal(not browse)
    %Refresh.visible = browse
    %Heading.text = tr("Available packs") if browse else tr("Enabled")
    %Hint.text = _original if browse else tr("Priority 1 wins. Drag packs to reorder.")
    %Hint.visible = not %Hint.text.is_empty()
    %Scroll.scroll_vertical = 0
    _rows(keep)


func _clear(box: Container) -> void:
    for child in box.get_children():
        box.remove_child(child)
        child.queue_free()


func _rows(keep := "") -> void:
    _clear(%Rows)
    _clear(%Disabled)
    _selected_row = null
    selected = {}
    if browsing:
        for entry in catalog.get("packs", []):
            if library.game in entry.games:
                _row(entry, entry.id == keep)
    else:
        for path in library.enabled + library.disabled:
            _row(library.packs[path], path == keep)
    %DisabledTitle.visible = not browsing and not library.disabled.is_empty()
    if not %Rows.get_child_count():
        var empty := Label.new()
        empty.text = tr("No packs enabled.")
        if browsing:
            empty.text = tr("Refreshing catalog…") if _refreshing else tr("No packs available for this game.")
        empty.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
        %Rows.add_child(empty)
    if _selected_row:
        _selected_row.set_pressed_no_signal(true)
    _details()
    _busy()


func _row(info: Dictionary, choose: bool) -> void:
    var row := PackRow.new()
    var enabled: bool = not browsing and info.folder in library.enabled
    if enabled:
        row.manager = self
        row.path = info.folder
    var box: VBoxContainer = %Rows if browsing or enabled else %Disabled
    box.add_child(row)
    row.custom_minimum_size.y = 96
    row.alignment = HORIZONTAL_ALIGNMENT_LEFT
    row.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    row.toggle_mode = true
    row.expand_icon = true
    row.add_theme_constant_override("icon_max_width", 88)
    var title := str(info.name)
    if enabled:
        title = "%d   %s" % [library.enabled.find(info.folder) + 1, title]
    var note := ""
    if browsing:
        var path := library.find_id(info.id)
        note = String.humanize_size(int(info.bytes))
        if path:
            note = tr("Enabled") if path in library.enabled else tr("Disabled")
            if library.packs[path].get("version") != info.version:
                note += " · " + tr("Update")
        if info.previews:
            row.icon = _preview(info.previews[0])
    else:
        if info.get("missing", false):
            note = tr("Folder missing or incompatible")
        elif info.groups:
            note = tr("%d of %d in use") % [library.visible_count(info.folder), info.groups.size()]
            var samples: Array = info.previews if info.get("previews") is Array else []
            var key: String = samples[0] if samples and info.groups.has(samples[0]) else info.groups.keys()[0]
            row.icon = _picture(info.folder, key)
        if not info.folder.begins_with(library.root.path_join("github-")):
            note += " · " + tr("Local")
    row.text = title + "\n" + note
    row.pressed.connect(_select.bind(row, info))
    if choose or not selected:
        selected = info
        _selected_row = row


func _select(row: Button, info: Dictionary) -> void:
    if _selected_row:
        _selected_row.set_pressed_no_signal(false)
    _selected_row = row
    row.set_pressed_no_signal(true)
    selected = info
    _details()
    _busy()


func _details() -> void:
    %Download.visible = browsing and not selected.is_empty()
    %Details.visible = not selected.is_empty()
    %Actions.visible = not browsing and not selected.is_empty()
    if not selected:
        return
    %Name.text = str(selected.name) + "   " + str(selected.get("version", ""))
    var author := str(selected.get("author", ""))
    %Source.text = " · ".join(PackedStringArray([author, str(selected.get("license", "")),
        str(selected.get("source", "")) if browsing else ""].filter(func(v): return v != "")))
    %Source.visible = not %Source.text.is_empty()
    %Install.visible = browsing
    %Pager.visible = not browsing and not selected.groups.is_empty()
    _clear(%Pictures)
    var description := str(selected.get("description", ""))
    %About.visible = browsing or not description.is_empty()
    if browsing:
        var coverage := PackedStringArray()
        for key in selected.coverage:
            var category: String = {"portraits": tr("Portraits"), "walls": tr("Walls"),
                "monsters": tr("Monster poses"), "missiles": tr("Projectiles"),
                "closeups": tr("Close-ups")}.get(key, key)
            coverage.append("%s %d" % [category, selected.coverage[key]])
        %About.text = description + "\n" + " · ".join(coverage)
        for sample in selected.previews:
            _show(_preview(sample), _label(sample.key), sample.artist)
        %Size.text = tr("Download size") + "   " + String.humanize_size(int(selected.bytes))
        var path := library.find_id(selected.id)
        %Download.text = tr("Download and install") if not path else (
            tr("Installed") if library.packs[path].get("version") == selected.version else tr("Update"))
        return
    var path: String = selected.folder
    var count := library.visible_count(path)
    %About.text = description
    if path in library.enabled and not count and selected.groups:
        %About.visible = true
        %About.text = tr("All artwork is hidden by higher priorities or Original settings.")
    overlaps = []
    var others := []
    for key in selected.groups:
        if library.providers.get(key, []).size() > int(path in library.enabled):
            overlaps.append(key)
        else:
            others.append(key)
    overlaps.append_array(others)
    page = 0
    _step(0)


func _label(key: String) -> String:
    if key.begins_with("walls/"):
        return tr("Walls") + " · " + key.get_file().trim_prefix("WALLDEF").replace("_DAX_", " / ").replace("_", " / ")
    if key.begins_with("monsters/"):
        return key.get_base_dir().get_file().replace("_dax_", " / ").capitalize() + " · " + key.get_file().capitalize()
    return key.get_file().get_basename().capitalize() if key.ends_with(".png") else key


func _step(delta: int) -> void:
    _clear(%Pictures)
    if not overlaps:
        return
    page = posmod(page + delta, overlaps.size())
    var key: String = overlaps[page]
    %Key.text = _label(key)
    %Position.text = "%d / %d" % [page + 1, overlaps.size()]
    %Next.disabled = overlaps.size() == 1
    %Previous.disabled = %Next.disabled
    var paths: Array = library.providers.get(key, []).duplicate()
    if selected.folder not in paths:
        paths.append(selected.folder)
    if paths.size() > 2:
        paths = [paths[0], selected.folder if selected.folder != paths[0] else paths[1]]
    for path in paths:
        var info: Dictionary = library.packs[path]
        var pos := library.enabled.find(path)
        var status := tr("In use") if path == library.in_use(key) else (
            tr("Disabled") if pos < 0 else tr("Overridden"))
        var title := "%d · %s" % [pos + 1, info.name] if pos >= 0 else str(info.name)
        _show(_picture(path, key), title + " · " + status, Pack.artist(info, key))


func _picture(path: String, key: String) -> Texture2D:
    var filename := path.path_join(Pack.sample(key))
    if not _cache.has(filename):
        var file := FileAccess.open(filename, FileAccess.READ)
        if not file or file.get_length() > Pack.MAX_FILE:
            return null
        _cache_image(filename, Pack.image(file.get_buffer(file.get_length()), Pack.sample(key)))
    return _cache.get(filename)


func _preview(sample: Dictionary) -> Texture2D:
    if not _cache.has(sample.png):
        _cache_image(sample.png, Pack.image(Marshalls.base64_to_raw(sample.png)))
    return _cache.get(sample.png)


func _cache_image(key: String, png: Image) -> void:
    if png:
        if _cache.size() >= 16:
            _cache.erase(_cache.keys()[0])
        _cache[key] = ImageTexture.create_from_image(png)


func _show(texture: Texture2D, title: String, artist: String) -> void:
    var box := VBoxContainer.new()
    box.size_flags_horizontal = SIZE_EXPAND_FILL
    %Pictures.add_child(box)
    var picture := TextureRect.new()
    picture.texture = texture
    picture.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
    picture.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
    picture.size_flags_vertical = SIZE_EXPAND_FILL
    picture.custom_minimum_size.y = 180
    box.add_child(picture)
    var label := Label.new()
    label.text = title + ("\n" + artist if artist else "")
    label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
    label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    box.add_child(label)


func _busy() -> void:
    var busy: bool = not jobs.job.is_empty()
    set_process(busy)
    %Local.disabled = busy or _locked
    %Refresh.disabled = busy or _refreshing
    %Game.disabled = busy
    %Browse.disabled = busy
    %Order.disabled = busy
    %Cancel.visible = busy
    for row in %Rows.get_children() + %Disabled.get_children():
        if row is Button:
            row.disabled = busy
    if not selected:
        return
    if browsing:
        var existing := library.find_id(selected.id)
        %Download.disabled = busy or _locked or (
            existing and library.packs[existing].get("version") == selected.version)
    else:
        var i := library.enabled.find(selected.folder)
        %Up.disabled = busy or i <= 0
        %Down.disabled = busy or i < 0 or i + 1 >= library.enabled.size()
        %Disable.text = tr("Enable") if i < 0 else tr("Disable")
        %Disable.disabled = busy or (i < 0 and selected.get("missing", false))
        %Remove.text = tr("Uninstall") if Library.owned(library.root, selected.folder) else tr("Remove")
        %Remove.disabled = busy


func drop_delta(source: String, target: String, after: bool) -> int:
    var from := library.enabled.find(source)
    var to := library.enabled.find(target)
    if from < 0 or to < 0:
        return 0
    var at := to + int(after)
    return at - int(from < at) - from


func change(delta: int) -> void:
    if not selected.is_empty():
        change_order(selected.folder, delta)


func change_order(path: String, delta: int) -> void:
    if not library.change(path, delta):
        %Status.text = tr("Cannot save the load order.")
        return
    _changed = _changed or library.game == _active
    _rows(path)
    if delta == 0:
        %Disable.grab_focus()
    elif %Up.disabled or %Down.disabled:
        _selected_row.grab_focus()
    %Status.text = _original


# The game deletes only what it installed. A folder the player added is
# taken out of the list and left alone, so it needs no question.
func _remove() -> void:
    if Library.owned(library.root, selected.folder):
        %Confirm.dialog_text = tr("Uninstall %s? Its files will be deleted.") % str(selected.name)
        %Confirm.popup_centered()
    else:
        _uninstall()


func _uninstall() -> void:
    var done := tr("Uninstalled") if Library.owned(library.root, selected.folder) else tr("Removed")
    var name := str(selected.name)
    if not library.remove(selected.folder):
        %Status.text = tr("Cannot save the load order.")
        return
    jobs.sweep()
    _changed = _changed or library.game == _active
    _cache.clear()
    _rows()
    if _selected_row:
        _selected_row.grab_focus()
    else:
        %Order.grab_focus()
    %Status.text = done + " · " + name


func add_folder(folder: String) -> void:
    var info := Pack.local(folder, library.game)
    if not info or not info.groups:
        %Status.text = tr("Choose a compatible folder containing asset-pack.json and artwork.")
        return
    _activate(info)


func _activate(info: Dictionary) -> bool:
    if _locked or not library.add(info):
        %Status.text = tr("Cannot save the load order.")
        return false
    # A folder with an installed pack's id replaced it.
    jobs.sweep()
    _changed = _changed or library.game == _active
    _cache.clear()
    _tab(false, info.folder)
    _selected_row.grab_focus()
    %Status.text = tr("Installed") + " · " + str(info.name)
    return true


func refresh() -> void:
    _next_refresh = int(Time.get_unix_time_from_system()) + 300
    _refreshing = true
    %Status.text = tr("Refreshing catalog…")
    %Request.body_size_limit = Library.MAX_CATALOG
    if browsing and catalog.is_empty():
        _rows()
    if %Request.request(Library.CATALOG) != OK:
        _completed(HTTPRequest.RESULT_CANT_CONNECT, 0, PackedStringArray(), PackedByteArray())
    _busy()


func _completed(result: int, code: int, _headers: PackedStringArray, body: PackedByteArray) -> void:
    _refreshing = false
    var checked := Library.verify(Pack.parse(body)) if result == HTTPRequest.RESULT_SUCCESS and code == 200 else {}
    if checked:
        catalog = checked
        %Status.text = _original if Pack.save(library.root.path_join("catalog.json"), body) \
            else tr("Cannot save the offline catalog.")
    else:
        %Status.text = tr("Could not verify the online catalog. Local packs still work.")
    if browsing:
        _rows(selected.get("id", ""))
    _busy()


func _download() -> void:
    jobs.download(library.game, selected)
    _started()


func _install_zip(path: String) -> void:
    jobs.install_zip(library.game, path)
    _started()


func _started() -> void:
    _busy()
    if %Cancel.visible:
        %Cancel.grab_focus()


func _process(_delta: float) -> void:
    %Status.text = jobs.status()


func _job_ended(game: String, folder: String) -> void:
    if not is_visible_in_tree():
        return
    var keep: String = selected.get("id" if browsing else "folder", "")
    _cache.clear()
    _game(%Game.selected)
    if folder and game == library.game:
        _tab(false, folder)
    elif keep:
        _rows(keep)
    if _selected_row:
        _selected_row.grab_focus()
    _report()


# Shows how the last installation ended, once.
func _report() -> void:
    if jobs.message and not jobs.job:
        %Status.text = jobs.message
        jobs.message = ""


func back() -> void:
    if _refreshing:
        %Request.cancel_request()
        _refreshing = false
    set_process(false)
    _cache.clear()
    _clear(%Rows)
    _clear(%Disabled)
    _clear(%Pictures)
    _selected_row = null
    hide()
    closed.emit(_changed)
