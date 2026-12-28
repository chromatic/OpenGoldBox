extends Container

# The minimap's key: a color swatch, a letter and a name for each kind of
# place, in three columns as wide as their names need. A name of several words
# breaks between them when that makes room, and the key may widen the map's
# column. Where three columns still do not fit, as with large text in a small
# window, the entries fill each line in turn.
const SYMBOLS := ["S", "T", "C", "I", "V", "H", "G"]
const COLUMNS := 3
# The widest the key makes the map's column: enough for English in the smallest
# window, and little enough that the party's cards still stand two to a row.
const MOST_WIDTH := 455.0

var _names: Array[String] = []
var _in_columns := true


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
    _update_labels()


func _notification(what: int) -> void:
    if what == NOTIFICATION_TRANSLATION_CHANGED and is_node_ready():
        _update_labels()
    elif what == NOTIFICATION_SORT_CHILDREN:
        _place_entries()
    elif (what == NOTIFICATION_RESIZED or what == NOTIFICATION_THEME_CHANGED) and is_node_ready():
        _fit()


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
    var width := _gap("h_separation") * (COLUMNS - 1)
    for column: float in _column_widths():
        width += column
    return width


func _get_minimum_size() -> Vector2:
    var width := 0.0
    var height := 0.0
    for place: Rect2 in _places():
        width = maxf(width, place.size.x)
        height = maxf(height, place.end.y)
    return Vector2(_columns_width() if _in_columns else width, height)


# Where each entry stands.
func _places() -> Array[Rect2]:
    var places: Array[Rect2] = []
    var widths := _column_widths()
    var at := Vector2.ZERO
    var row_height := 0.0
    for index in get_child_count():
        var entry := _entry_size(index)
        var ends_row := index % COLUMNS == 0 if _in_columns else at.x + entry.x > size.x
        if ends_row and index > 0:
            at = Vector2(0.0, at.y + row_height + _gap("v_separation"))
            row_height = 0.0
        places.append(Rect2(at, entry))
        row_height = maxf(row_height, entry.y)
        at.x += (widths[index % COLUMNS] if _in_columns else entry.x) + _gap("h_separation")
    return places


func _place_entries() -> void:
    var places := _places()
    for index in places.size():
        fit_child_in_rect(get_child(index) as Control, places[index])
