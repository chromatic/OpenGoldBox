extends Container

# The minimap's key: a color swatch, a letter and a name for each kind of
# place, in three equal columns across the map. A name of several words
# breaks between them when that makes room. If the map is too narrow for
# three equal columns, the entries fill each line in turn.
const SYMBOLS := ["S", "T", "C", "I", "V", "H", "G"]
const COLUMNS := 3
# Limit how wide the legend can make the sidebar so party cards can stay two to a row.
const MOST_WIDTH := 475.0

var _names: Array[String] = []
var _in_columns := true
@onready var _map: Control = %MapBounds


func _ready() -> void:
    for index in SYMBOLS.size():
        var entry := HBoxContainer.new()
        entry.mouse_filter = MOUSE_FILTER_IGNORE
        entry.theme_type_variation = &"HBoxContainerGap6"
        var swatch := ColorRect.new()
        swatch.color = get_theme_color("map_landmark_%d" % index, "OpenGoldPalette")
        swatch.custom_minimum_size = Vector2(10, 10)
        swatch.size_flags_vertical = SIZE_SHRINK_CENTER
        swatch.mouse_filter = MOUSE_FILTER_IGNORE
        entry.add_child(swatch)
        var caption := Label.new()
        caption.theme_type_variation = &"LabelText16"
        # The names are translated already.
        caption.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
        entry.add_child(caption)
        add_child(entry)
    _map.resized.connect(queue_sort)
    _update_labels()


func _notification(what: int) -> void:
    if what == NOTIFICATION_TRANSLATION_CHANGED and is_node_ready():
        _update_labels()
    elif what == NOTIFICATION_SORT_CHILDREN:
        _place_entries()
    elif is_node_ready():
        if what == NOTIFICATION_THEME_CHANGED:
            _fit.call_deferred()
        elif what == NOTIFICATION_RESIZED:
            _update_layout()


func _update_labels() -> void:
    _names = [tr("Shops"), tr("Temples"), tr("Civic"), tr("Inns"), tr("Taverns"),
        tr("Training"), tr("Travel")]
    _fit()


# Three columns of whole names, or else of broken ones, or else lines.
func _fit() -> void:
    _in_columns = true
    for broken: bool in [false, true]:
        _write_names(broken)
        if _columns_width() <= MOST_WIDTH:
            break
    if _columns_width() > MOST_WIDTH:
        _in_columns = false
        _write_names(false)
    _update_layout()


func _update_layout() -> void:
    update_minimum_size()
    queue_sort()


func _write_names(broken: bool) -> void:
    for index in _names.size():
        var name := _names[index].replace(" ", "\n") if broken else _names[index]
        (get_child(index).get_child(1) as Label).text = "%s %s" % [SYMBOLS[index], name]


func _gap(axis: String) -> float:
    return get_theme_constant(axis)


func _entry_size(index: int) -> Vector2:
    return (get_child(index) as Control).get_combined_minimum_size()


func _column_widths() -> Array[float]:
    var widths: Array[float] = [0.0, 0.0, 0.0]
    for index in get_child_count():
        widths[index % COLUMNS] = maxf(widths[index % COLUMNS], _entry_size(index).x)
    return widths


func _columns_width() -> float:
    var widest: float = _column_widths().max()
    return widest * COLUMNS + _gap("h_separation") * (COLUMNS - 1)


func _get_minimum_size() -> Vector2:
    var width := 0.0
    var height := 0.0
    # The sidebar uses this height to size the map. Measure using the
    # legend's width so the map's height cannot feed back into its own layout.
    for place: Rect2 in _places(size.x):
        width = maxf(width, place.size.x)
        height = maxf(height, place.end.y)
    return Vector2(_columns_width() if _in_columns else width, height)


func _places(available: float) -> Array[Rect2]:
    var places: Array[Rect2] = []
    var widths := _column_widths()
    var gap := _gap("h_separation")
    var column_width := (available - gap * (COLUMNS - 1)) / COLUMNS
    var column_starts := [0.0, gap + column_width + (column_width - widths[1]) * 0.5,
        available - widths[2]]
    var at := Vector2.ZERO
    var row_height := 0.0
    var row_count := 0
    for index in get_child_count():
        var entry := _entry_size(index)
        var column := index % COLUMNS
        var ends_row := column == 0 if _in_columns else (
            row_count == 2 or at.x + entry.x > available)
        if ends_row and index > 0:
            at = Vector2(0.0, at.y + row_height + _gap("v_separation"))
            row_height = 0.0
            row_count = 0
        if _in_columns:
            at.x = column_starts[column]
        places.append(Rect2(at, entry))
        row_height = maxf(row_height, entry.y)
        at.x += entry.x + gap
        row_count += 1
    return places


func _place_entries() -> void:
    var available := size.x
    if _in_columns and is_instance_valid(_map):
        available = maxf(_columns_width(), minf(available, _map.size.x))
    var places := _places(available)
    for index in places.size():
        fit_child_in_rect(get_child(index) as Control, places[index])
