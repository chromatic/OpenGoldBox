extends Node

# The member sheet's actions under the original rules' character sheet
# (character_sheet.tscn): each control takes the room its text needs at the
# player's text size, the commands at the right and the auto-equip preference
# at the left, on a row of its own where one row cannot hold both; the sheet
# ends above them. The SRD's and Buck Rogers's text sheets keep the places
# the scene gives the controls.
const MARGIN := 24.0
const BOTTOM := 20.0
const GAP := 10.0
const LEFT := ["GearPreferenceLabel", "GearPreference"]
const RIGHT := ["ChangePortrait", "MakeLeader", "Close"]

var _authored := {}
var _active := false
var _queued := false


func _ready() -> void:
    var window := get_parent() as Window
    for control_name in LEFT + RIGHT + ["Sheet"]:
        var control: Control = window.get_node(control_name)
        _authored[control_name] = [control.offset_left, control.offset_top, control.offset_right,
            control.offset_bottom]
    window.size_changed.connect(_queue)
    get_node("/root/DisplayLayout").text_size_changed.connect(func(_percent): _queue())
    get_tree().root.size_changed.connect(_queue, CONNECT_DEFERRED)


# Called when a sheet is shown: `active` for the character sheet.
func arrange(active: bool) -> void:
    _active = active
    var window := get_parent() as Window
    if not active:
        for control_name in _authored:
            var control: Control = window.get_node(control_name)
            var offsets: Array = _authored[control_name]
            control.offset_left = offsets[0]
            control.offset_top = offsets[1]
            control.offset_right = offsets[2]
            control.offset_bottom = offsets[3]
        return
    var left := _shown(LEFT)
    var right := _shown(RIGHT)
    var width := float(window.size.x)
    var one_row := _width(left) + _width(right) + GAP + 2 * MARGIN <= width
    var bottom := float(window.size.y) - BOTTOM
    var top := _place(right, width - MARGIN - _width(right), bottom)
    if not left.is_empty():
        top = minf(top, _place(left, MARGIN, bottom if one_row else top - GAP))
    (window.get_node("Sheet") as Control).offset_bottom = top - GAP - float(window.size.y)


func _queue() -> void:
    if _active and not _queued:
        _queued = true
        _arrange_again.call_deferred()


func _arrange_again() -> void:
    _queued = false
    arrange(_active)


func _shown(names: Array) -> Array:
    var window := get_parent()
    return names.map(func(control_name): return window.get_node(control_name)).filter(
        func(control): return control.visible)


# A control is never smaller than the scene made it.
func _size(control: Control) -> Vector2:
    var offsets: Array = _authored[String(control.name)]
    return control.get_combined_minimum_size().max(
        Vector2(offsets[2] - offsets[0], offsets[3] - offsets[1]))


func _width(controls: Array) -> float:
    var width := maxf(0.0, GAP * (controls.size() - 1))
    for control in controls:
        width += _size(control).x
    return width


# Places a row from `x` with its foot at `bottom`; returns the row's top.
func _place(controls: Array, x: float, bottom: float) -> float:
    var height := 0.0
    for control in controls:
        height = maxf(height, _size(control).y)
    for control: Control in controls:
        control.position = Vector2(x, bottom - height)
        control.size = Vector2(_size(control).x, height)
        x += control.size.x + GAP
    return bottom - height
