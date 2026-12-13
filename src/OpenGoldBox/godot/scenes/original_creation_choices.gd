extends ColorRect

# Keep the existing editor, drop-downs and navigation buttons at their
# original paths. Slots let the containers measure and position them without
# replacing their signals, popups, validation, or the name editor's caret.
var _slots := {}
var _saved := {}
var _rows := {}
var _data := {}
var _current := -1
var _preview_key := []
var _display: Node

const HIDDEN := ["CreationCanvas", "LargeTextForm", "PageTitle", "Instructions", "Steps",
    "RaceSelection", "NameLabel", "GenderLabel", "BackgroundLabel", "Description", "Choices", "Footer"]


func _ready() -> void:
    color = get_theme_color("background", "OpenGoldPalette")
    _display = get_node("/root/DisplayLayout")
    _caption(%Identity, "NameLabel")
    _slot(%Identity, "Name", "CreationFieldText", 1.6)
    _caption(%Identity, "GenderLabel")
    _slot(%Identity, "Gender", "CreationOption", 1.0)
    _caption(%Faith, "BackgroundLabel")
    _slot(%Faith, "Background", "CreationOption", 0.8)
    _label(%Faith, "", "LabelText22", 1.2)
    _slot(%Navigation, "Party", "AttributeAction")
    _slot(%Navigation, "Restart", "AttributeAction")
    _slot(%Navigation, "Status", "LabelText22", 1)
    _slot(%Navigation, "Back", "AttributeAction")
    _slot(%Navigation, "Next", "AttributeAction")
    _display.text_size_changed.connect(func(_percent): arrange())
    resized.connect(arrange)
    %Details.resized.connect(_fit_preview)
    %Details.gui_input.connect(_scroll.bind(%Details))
    %Details.get_v_scroll_bar().visibility_changed.connect(_focus_order, CONNECT_DEFERRED)


func _label(parent: Control, value: String, style: String, weight := 0.0) -> Label:
    var label := Label.new()
    label.auto_translate_mode = AUTO_TRANSLATE_MODE_DISABLED
    label.theme_type_variation = style
    label.text = value
    label.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
    label.mouse_filter = MOUSE_FILTER_IGNORE
    if weight > 0:
        label.size_flags_horizontal = SIZE_EXPAND_FILL
        label.size_flags_stretch_ratio = weight
        label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    parent.add_child(label)
    return label


func _caption(parent: Control, source: String) -> void:
    _label(parent, "", "LabelText24").name = source


func _slot(parent: Control, path: String, style: String, weight := 0.0) -> void:
    var field: Control = get_parent().get_node(path)
    var slot := Control.new()
    slot.name = path
    slot.mouse_filter = MOUSE_FILTER_IGNORE
    if weight > 0:
        slot.size_flags_horizontal = SIZE_EXPAND_FILL
        slot.size_flags_stretch_ratio = weight
    parent.add_child(slot)
    _slots[field] = slot
    slot.set_meta("style", style)
    field.minimum_size_changed.connect(_measure.bind(field))
    slot.item_rect_changed.connect(_place.bind(field))
    parent.item_rect_changed.connect(func(): _place(field))


func _measure(field: Control) -> void:
    var slot: Control = _slots[field]
    if visible and slot.is_visible_in_tree():
        var minimum := field.get_combined_minimum_size()
        var fixed := slot.size_flags_horizontal != SIZE_EXPAND_FILL
        slot.custom_minimum_size = Vector2(maxf(180, minimum.x) if fixed else 0, maxf(64, minimum.y))
        _place(field)


func _place(field: Control) -> void:
    var slot: Control = _slots[field]
    if visible and slot.is_visible_in_tree():
        field.position = slot.global_position - global_position
        field.size = slot.size


func _save(field: Control) -> void:
    if not _saved.has(field):
        _saved[field] = [field.visible, field.theme_type_variation, field.focus_next,
            field.focus_previous, field.get_rect(), field.anchor_left, field.anchor_top,
            field.anchor_right, field.anchor_bottom]


func leave() -> void:
    hide()
    for field: Control in _saved:
        var old: Array = _saved[field]
        field.visible = old[0]
        field.theme_type_variation = old[1]
        field.focus_next = old[2]
        field.focus_previous = old[3]
        if field in _slots:
            for side in 4:
                field.set_anchor(side, old[5 + side])
            field.position = old[4].position
            field.size = old[4].size
    _saved.clear()
    _data.clear()


func _clear(parent: Control) -> void:
    for node in parent.get_children():
        parent.remove_child(node)
        node.queue_free()


func _select(index: int) -> void:
    if index == _current:
        return
    var source: ItemList = get_parent().get_node("Choices")
    if not source.is_item_disabled(index):
        source.select(index)
        source.item_selected.emit(index)


func _scroll(event: InputEvent, panel: ScrollContainer) -> void:
    if not event is InputEventKey or not event.pressed:
        return
    var page := int(panel.size.y * 0.85)
    match event.keycode:
        KEY_PAGEUP: panel.scroll_vertical -= page
        KEY_PAGEDOWN: panel.scroll_vertical += page
        _: return
    accept_event()


func _key(event: InputEvent, index: int) -> void:
    if not event is InputEventKey or not event.pressed:
        return
    var order := _rows.keys()
    var pos := order.find(index)
    match event.keycode:
        KEY_UP: pos -= 1
        KEY_DOWN: pos += 1
        KEY_HOME: pos = 0
        KEY_END: pos = order.size() - 1
        KEY_PAGEUP, KEY_PAGEDOWN:
            _scroll(event, %List)
            return
        _: return
    accept_event()
    if pos >= 0 and pos < order.size():
        var target: int = order[pos]
        _rows[target].grab_focus()
        _select(target)


func _choice(index: int, option: Dictionary, group: ButtonGroup) -> void:
    var row := Button.new()
    row.name = "Choice" + str(index)
    row.theme_type_variation = "CreationOptionRow"
    row.toggle_mode = true
    row.button_group = group
    row.pressed.connect(_select.bind(index))
    row.gui_input.connect(_key.bind(index))
    row.accessibility_name = option.title
    %Rows.add_child(row)
    _rows[index] = row
    var line := HBoxContainer.new()
    line.theme_type_variation = "HBoxContainerGap16"
    line.mouse_filter = MOUSE_FILTER_IGNORE
    row.add_child(line)
    line.set_anchors_and_offsets_preset(PRESET_FULL_RECT)
    line.offset_left = 20
    line.offset_right = -20
    _label(line, "", "LabelGoldText27").name = "Mark"
    if _data.page == "race":
        var race := VBoxContainer.new()
        race.mouse_filter = MOUSE_FILTER_IGNORE
        race.size_flags_horizontal = SIZE_EXPAND_FILL
        race.size_flags_vertical = SIZE_SHRINK_CENTER
        line.add_child(race)
        _label(race, option.title, "LabelText24", 1)
        _label(race, option.adjustment, "LabelText22", 1)
        row.accessibility_description = option.adjustment
    else:
        _label(line, option.title, "LabelText24", 1)
    if _data.page == "alignment":
        _label(line, option.description, "LabelText24", 2.35)
        row.accessibility_description = option.description
    var fit := func():
        row.custom_minimum_size.y = maxf(112 if option.has("adjustment") else 80, line.get_combined_minimum_size().y + 22)
    line.minimum_size_changed.connect(fit)
    fit.call()


func _fill_options() -> void:
    _clear(%Rows)
    _rows.clear()
    var group := ButtonGroup.new()
    var blocked := []
    for i in _data.options.size():
        var option: Dictionary = _data.options[i]
        if option.locked:
            blocked.append(option)
        else:
            _choice(i, option, group)
    if blocked.is_empty():
        return
    %Rows.add_child(HSeparator.new())
    _label(%Rows, _data.blocked, "LabelGoldText27", 1)
    if _data.page == "class":
        var heading := HBoxContainer.new()
        heading.theme_type_variation = "HBoxContainerGap16"
        %Rows.add_child(heading)
        _label(heading, _data.heading, "LabelText22", 1)
        _label(heading, _data.eligible, "LabelText22", 1.25)
    for option in blocked:
        var line := HBoxContainer.new()
        line.theme_type_variation = "HBoxContainerGap16"
        %Rows.add_child(line)
        _label(line, option.title, "CreationMuted", 1.0)
        if _data.page == "alignment":
            _label(line, option.description, "CreationMuted", 2.35)
        elif not option.alternatives.is_empty():
            _label(line, ", ".join(option.alternatives), "CreationMuted", 1.25)


func _fit_preview() -> void:
    if not visible or _data.is_empty() or not %Details.visible:
        return
    var font := get_theme_font_size("font_size", "LabelText24")
    var wide: bool = %Details.size.x >= font * 30
    %Profile.vertical = %Details.size.x < font * 22
    for line in %Components.get_children():
        line.vertical = %Details.size.x < font * 34
    var edge := clampf(%Details.size.x * 0.32, 184, 320)
    %Portrait.custom_minimum_size = Vector2(edge, edge)
    %Portrait.size_flags_horizontal = SIZE_SHRINK_BEGIN
    if not %Preview.visible:
        return
    var key := [wide, _data.preview]
    if _preview_key == key:
        return
    _preview_key = key
    _clear(%Options)
    for title in _data.preview:
        var line := BoxContainer.new()
        line.vertical = not wide
        line.theme_type_variation = "HBoxContainerGap16"
        %Options.add_child(line)
        _label(line, title, "LabelGoldText27", 1)
        _label(line, _data.preview[title], "LabelText24", 2.4)


func _focus_order() -> void:
    if not visible or _data.is_empty():
        return
    var order: Array[Control] = []
    for path in ["Name", "Gender", "Background"]:
        var field: Control = get_parent().get_node(path)
        if field.visible:
            order.append(field)
    if _current in _rows:
        order.append(_rows[_current])
    if %Details.visible and %Details.get_v_scroll_bar().visible:
        order.append(%Details)
    for path in ["Next", "Back", "Party", "Restart"]:
        var field: Button = get_parent().get_node(path)
        if field.visible and not field.disabled:
            order.append(field)
    for i in order.size():
        var field := order[i]
        field.focus_next = field.get_path_to(order[(i+1) % order.size()])
        field.focus_previous = field.get_path_to(order[i-1])


func arrange() -> void:
    if not visible or _data.is_empty():
        return
    for field: Control in _slots:
        _measure(field)
    _fit_preview()
    _focus_order.call_deferred()


func present(data: Dictionary) -> void:
    var entering: bool = _data.get("page", "") != data.page
    var rebuild: bool = entering or _data.options != data.options or _data.blocked != data.blocked
    var parent := get_parent()
    for path in HIDDEN:
        var field: Control = parent.get_node(path)
        _save(field)
        field.hide()
    for field: Control in _slots:
        if not _saved.has(field):
            _save(field)
            field.set_anchors_preset(PRESET_TOP_LEFT, true)
            field.theme_type_variation = _slots[field].get_meta("style")
    var previous := _current
    _data = data
    show()
    %Identity.visible = data.page == "race"
    %Faith.visible = parent.get_node("Background").visible
    %Faith.get_child(2).text = data.deity
    for path in ["NameLabel", "GenderLabel", "BackgroundLabel"]:
        var caption: Label = (%Faith if path == "BackgroundLabel" else %Identity).get_node(path)
        caption.text = tr(parent.get_node(path).text)
    %Details.visible = data.page != "alignment"
    %Portrait.visible = data.page == "race" and data.portrait != null
    %Portrait.texture = data.portrait
    %Selected.text = data.selection
    _clear(%Components)
    %Components.visible = not data.components.is_empty()
    for part in data.components:
        var line := BoxContainer.new()
        line.theme_type_variation = "HBoxContainerGap16"
        %Components.add_child(line)
        _label(line, part[0], "LabelGoldText27", 1)
        _label(line, part[1], "LabelText24", 2.4)
    %Preview.visible = not data.preview.is_empty()
    %PreviewTitle.text = data.get("preview_title", "")
    %Context.text = "" if %Identity.visible else data.name + "   ·   " + data.identity
    if data.page == "alignment":
        %Context.text += "   ·   " + data.profession
    var steps := String(parent.get_node("Steps").text).split("\n", false)
    _clear(%Progress)
    for i in steps.size():
        var marker := ColorRect.new()
        var selected := steps[i].begins_with(">")
        if selected:
            %Title.text = str(i + 1) + " / " + str(steps.size()) + "    " + data.heading
        marker.color = get_theme_color("gold" if selected else "line", "OpenGoldPalette")
        marker.custom_minimum_size.y = 5
        marker.size_flags_horizontal = SIZE_EXPAND_FILL
        marker.mouse_filter = MOUSE_FILTER_IGNORE
        %Progress.add_child(marker)
    if rebuild:
        _fill_options()
    _current = data.get("current", -1)
    for i in _rows:
        var selected: bool = i == _current
        var row: Button = _rows[i]
        row.set_pressed_no_signal(selected)
        row.get_child(0).get_child(0).text = "●" if selected else "○"
        if selected:
            %Description.text = data.get("sharing", data.options[i].description)
    if entering or previous != _current:
        %Details.scroll_vertical = 0
    if rebuild:
        %List.scroll_vertical = 0
    if entering:
        if %Identity.visible:
            parent.get_node("Name").grab_focus()
        elif _current in _rows:
            _rows[_current].grab_focus()
    if rebuild and _current in _rows and _current != _rows.keys()[0]:
        %List.ensure_control_visible.call_deferred(_rows[_current])
    arrange()
