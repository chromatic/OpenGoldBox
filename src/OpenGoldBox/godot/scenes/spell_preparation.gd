extends Window

var _data: Dictionary
var _save: Callable
var _plan := PackedStringArray()
var _selected := ""
var _opener: Control

@onready var _level: OptionButton = %Level
@onready var _rows: GridContainer = %Rows
@onready var _details: Label = %Details
@onready var _budget: Label = %Budget
@onready var _error: Label = %Error


func _ready() -> void:
    close_requested.connect(_close)
    %Close.pressed.connect(_close)
    _level.item_selected.connect(_change_level)


func present(data: Dictionary, save: Callable) -> void:
    _data = data
    _save = save
    _plan = _data.plan.duplicate()
    _selected = ""
    _error.hide()
    _opener = get_parent().get_viewport().gui_get_focus_owner()
    %Title.text = _data.title + " · " + tr("Spells")
    var levels: Array[int] = []
    for row: Dictionary in _data.rows:
        if row.level not in levels:
            levels.append(row.level)
    levels.sort()
    _level.clear()
    for level in levels:
        var label := tr("Cantrips") if level == 0 else tr("Level {number}").format({"number": level})
        _level.add_item(label, level)
    _level.select(0)
    _refresh()
    popup_centered()
    _level.grab_focus()


func _unhandled_input(event: InputEvent) -> void:
    if is_visible() and event.is_action_pressed("ui_cancel"):
        set_input_as_handled()
        _close()


func _close() -> void:
    if _plan != _data.plan:
        var failure: String = _save.call(_plan)
        if not failure.is_empty():
            _error.text = failure
            _error.show()
            return
    hide()
    if is_instance_valid(_opener) and _opener.is_visible_in_tree():
        _opener.grab_focus()


func _change_level(_index: int) -> void:
    _selected = ""
    _refresh()


func _count(row: Dictionary) -> int:
    var count := 0
    for id: String in row.options:
        count += int(id in _plan)
    return count


func _group_count(group: String) -> int:
    var count := 0
    for row: Dictionary in _data.rows:
        if row.group == group:
            count += _count(row)
    return count


func _refresh() -> void:
    for child in _rows.get_children():
        _rows.remove_child(child)
        child.queue_free()
    for heading in [tr("Spell"), tr("Memorized now"), tr("Planned")]:
        _label(heading, heading == tr("Spell"))
    _label("")
    var groups: Array[String] = []
    var visible_rows: Array = _data.rows.filter(
        func(row: Dictionary): return row.level == _level.get_selected_id())
    visible_rows.sort_custom(func(left: Dictionary, right: Dictionary): return left.label < right.label)
    for row: Dictionary in visible_rows:
        if _selected.is_empty():
            _selected = row.key
        _row(row)
        if not row.group.is_empty() and row.group not in groups:
            groups.append(row.group)
    var capacity := 0
    var planned := 0
    for group in groups:
        capacity += int(_data.budgets.get(group, 0))
        planned += _group_count(group)
    _budget.text = tr("Preparation slots {used} / {maximum}").format(
        {"used": planned, "maximum": capacity})
    _budget.visible = capacity > 0
    _select(_selected)


func _label(text: String, wide := false) -> void:
    var label := Label.new()
    label.text = text
    label.horizontal_alignment = HORIZONTAL_ALIGNMENT_LEFT if wide else HORIZONTAL_ALIGNMENT_CENTER
    label.size_flags_horizontal = Control.SIZE_EXPAND_FILL if wide else Control.SIZE_FILL
    _rows.add_child(label)


func _row(row: Dictionary) -> void:
    var name_button := Button.new()
    name_button.name = "Spell_" + row.key.validate_node_name()
    name_button.text = row.label
    name_button.alignment = HORIZONTAL_ALIGNMENT_LEFT
    name_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
    name_button.pressed.connect(_select.bind(row.key))
    _rows.add_child(name_button)
    _label(str(row.now))
    var count := _count(row)
    _label(str(count) if not row.options.is_empty() else "—")
    var controls := HBoxContainer.new()
    controls.name = "Copies_" + row.key.validate_node_name()
    _rows.add_child(controls)
    if row.options.is_empty() or not _save.is_valid():
        return
    var less := Button.new()
    less.name = "Less"
    less.text = "−"
    less.disabled = count == 0
    less.pressed.connect(_change.bind(row, -1), CONNECT_DEFERRED)
    controls.add_child(less)
    var more := Button.new()
    more.name = "More"
    more.text = "+"
    more.disabled = (count == row.options.size()
        or _group_count(row.group) >= int(_data.budgets.get(row.group, 0)))
    more.pressed.connect(_change.bind(row, 1), CONNECT_DEFERRED)
    controls.add_child(more)


func _change(row: Dictionary, direction: int) -> void:
    var choices := Array(row.options)
    if direction < 0:
        choices.reverse()
    for id: String in choices:
        if direction > 0 and id not in _plan:
            _plan.append(id)
            break
        if direction < 0 and id in _plan:
            _plan.remove_at(_plan.find(id))
            break
    _selected = row.key
    _error.hide()
    _refresh()
    var controls := _rows.get_node_or_null("Copies_" + row.key.validate_node_name())
    var button: Button = controls.get_node("More" if direction > 0 else "Less")
    if button.disabled:
        button = controls.get_node("Less" if direction > 0 else "More")
    button.grab_focus()


func _select(key: String) -> void:
    _selected = key
    for row: Dictionary in _data.rows:
        if row.key == key:
            _details.text = row.label + "\n" + row.detail
            return
    _details.text = ""
