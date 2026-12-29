extends Node

# The frame of the member's character sheet under the original rules
# (character_sheet.tscn, issue 862), which fills the view: the sheet's panels
# on the page's background inside the margins of the issue's mock-ups, and
# the member actions and Close under it, in line with the panels' edges.
# Every length is in pixels on screen, as the mock-ups give them, so it is
# the same in each window; Close grows with the player's text size. The
# SRD's and Buck Rogers's text sheets keep the scene's margins and spacing:
# their controls stand in a row under the text, wrapping into more rows
# when large text makes them wider than the dialog.
const TOP := 22.0
# The room at each side: SIDE_NARROW up to a window NARROW wide, growing to
# SIDE_WIDE at WIDE; a wider window centres a page PAGE_WIDTH wide.
const NARROW := 1120.0
const WIDE := 1600.0
const SIDE_NARROW := 22.0
const SIDE_WIDE := 36.0
const PAGE_WIDTH := 1796.0
# The page ends this much nearer the window's right edge than its left: the
# scroll bar stands in the difference.
const BAR_INSET := 4.0
# Close ends this far inside the page's right edge, by the panels' edge.
const CLOSE_INSET := 22.0
# Above Close, between the line that ends the sheet and Close, and under it.
const CLOSE_GAP := 14.0
# Close at 100% text and what each further 100% adds.
const CLOSE_SIZE := Vector2(136, 48)
const CLOSE_GROWTH := Vector2(132, 40)
const CONTROLS := ["Sheet"]
# The text sheet's footer: the choices at the left, the buttons at the right
# ending with Close at the bottom right, and the room around them.
const TEXT_LEFT := ["MakeLeader", "GearPreferenceLabel", "GearPreference", "CrewGear", "TradeCredits"]
const TEXT_RIGHT := ["LevelUp", "ChangePortrait", "Spells", "Inventory", "Close"]
const TEXT_MARGIN := 24.0
const TEXT_BOTTOM := 20.0
const TEXT_GAP := 10.0
const TEXT_ABOVE_FOOTER := 20.0

var _authored := {}
var _active := false
var _queued := false


func _ready() -> void:
    var window := get_parent() as Window
    for control_name in CONTROLS + TEXT_LEFT + TEXT_RIGHT:
        var control: Control = window.get_node(control_name)
        _authored[control_name] = [control.offset_left, control.offset_top, control.offset_right,
            control.offset_bottom]
        if control_name != "Sheet":
            control.minimum_size_changed.connect(_queue)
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
        _arrange_text_footer(window)
        return
    var percent: float = get_node("/root/DisplayLayout").percent / 100.0
    # A pixel on screen in the window's units: the canvas is drawn smaller in
    # a window under the reference size, where text keeps its size on screen;
    # in a larger one the page grows with the canvas.
    var unit := maxf(1.0, 1.0 / get_tree().root.get_final_transform().get_scale().x)
    var width := window.size.x / unit
    var side := clampf(remap(width, NARROW, WIDE, SIDE_NARROW, SIDE_WIDE), SIDE_NARROW, SIDE_WIDE)
    var page := minf(width - 2 * side + BAR_INSET, PAGE_WIDTH)
    var left := (width - page + BAR_INSET) / 2
    var right := left + page
    var sheet: Control = window.get_node("Sheet")
    var close: Button = window.get_node("Close")
    var close_size := (CLOSE_SIZE + CLOSE_GROWTH * (percent - 1.0)) * unit
    close_size = close_size.max(close.get_combined_minimum_size())
    var bottom := window.size.y - CLOSE_GAP * unit
    close.position = Vector2((right - CLOSE_INSET) * unit - close_size.x, bottom - close_size.y)
    close.size = close_size
    var leader: Button = window.get_node("MakeLeader")
    if leader.visible:
        var leader_width := maxf(_footer_size(leader).x, CLOSE_SIZE.x * unit)
        leader.position = Vector2(left * unit, close.position.y)
        leader.size = Vector2(leader_width, close_size.y)
    var edge := close.position.x
    for key in ["Inventory", "Spells"]:
        var action: Button = window.get_node(key)
        if action.visible:
            var action_width := maxf(_footer_size(action).x, CLOSE_SIZE.x * unit)
            edge -= CLOSE_GAP * unit + action_width
            action.position = Vector2(edge, close.position.y)
            action.size = Vector2(action_width, close_size.y)
    sheet.position = Vector2(left * unit, TOP * unit)
    sheet.size = Vector2(page * unit, close.position.y - CLOSE_GAP * unit - TOP * unit)


# Places the text sheet's controls at their authored sizes, or wider when
# their text needs it, and ends the text above them. When one row cannot
# hold them all, the choices take the rows above the buttons.
func _arrange_text_footer(window: Window) -> void:
    var width := window.size.x - 2 * TEXT_MARGIN
    var left := _shown(window, TEXT_LEFT)
    var right := _shown(window, TEXT_RIGHT)
    var rows: Array
    if _row_width(left + right) + (TEXT_GAP if left and right else 0.0) <= width:
        rows = [[left, right]]
    else:
        rows = []
        for row in _wrap(left, width):
            rows.append([row, []])
        for row in _wrap(right, width):
            rows.append([[], row])
    var bottom := window.size.y - TEXT_BOTTOM
    rows.reverse()
    for row in rows:
        var height := 0.0
        for control in row[0] + row[1]:
            height = maxf(height, _footer_size(control).y)
        var top := bottom - height
        var x := TEXT_MARGIN
        for control in row[0]:
            x = _place(control, x, top, height) + TEXT_GAP
        x = window.size.x - TEXT_MARGIN - _row_width(row[1])
        for control in row[1]:
            x = _place(control, x, top, height) + TEXT_GAP
        bottom = top - TEXT_GAP
    var text: Control = window.get_node("Text")
    text.offset_bottom = bottom + TEXT_GAP - TEXT_ABOVE_FOOTER - window.size.y


func _shown(window: Window, names: Array) -> Array:
    var controls := []
    for control_name in names:
        var control: Control = window.get_node(control_name)
        if control.visible:
            controls.append(control)
    return controls


func _footer_size(control: Control) -> Vector2:
    var offsets: Array = _authored[String(control.name)]
    var authored := Vector2(offsets[2] - offsets[0], offsets[3] - offsets[1])
    return authored.max(control.get_combined_minimum_size())


func _row_width(controls: Array) -> float:
    var total := 0.0
    for control in controls:
        total += _footer_size(control).x
    return total + TEXT_GAP * maxf(0, controls.size() - 1)


func _wrap(controls: Array, width: float) -> Array:
    var rows := []
    var row := []
    for control in controls:
        if row and _row_width(row + [control]) > width:
            rows.append(row)
            row = []
        row.append(control)
    if row:
        rows.append(row)
    return rows


# Puts a control in its row, centred in the row's height, and returns where
# it ends.
func _place(control: Control, x: float, top: float, height: float) -> float:
    var size := _footer_size(control)
    control.position = Vector2(x, top + (height - size.y) / 2)
    control.size = size
    return x + size.x


func _queue() -> void:
    if get_parent().visible and not _queued:
        _queued = true
        _arrange_again.call_deferred()


func _arrange_again() -> void:
    _queued = false
    arrange(_active)
