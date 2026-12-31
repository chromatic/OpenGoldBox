extends Container

const EDGES := preload("minimap_edges.gd")
const SYMBOLS := ["S", "T", "C", "I", "V", "H", "G", "F", "O"]
const DOOR := 9
const PORTAL := 10
const RUBBLE := 11
const MAX_ENTRIES := 9
# Navigation and services precede destinations with optional encounters.
const PRIORITY := [PORTAL, DOOR, RUBBLE, 6, 1, 0, 3, 5, 2, 7, 8, 4]

var _categories: Array[int] = []
var _layout_height := 0.0

@onready var _viewport: ScrollContainer = get_parent()
@onready var _map: Control = %MapBounds


func _ready() -> void:
    var view := owner
    if view.has_signal("exploration_refreshed"):
        view.connect("exploration_refreshed", _refresh)
    _map.resized.connect(queue_sort)
    _reserve_height()


func _notification(what: int) -> void:
    if what == NOTIFICATION_SORT_CHILDREN:
        _place_entries()
    elif is_node_ready():
        if what == NOTIFICATION_TRANSLATION_CHANGED:
            _update_labels()
        elif what == NOTIFICATION_THEME_CHANGED:
            _reserve_height.call_deferred()


func _refresh() -> void:
    set_discoveries(owner.tour_visuals())


func set_discoveries(data: Dictionary) -> void:
    var known := {}
    var known_edges: int = data.get("known_edges", 0)
    if known_edges & EDGES.DOOR_MASK:
        known[DOOR] = true
    if known_edges & EDGES.PORTAL_MASK:
        known[PORTAL] = true
    if known_edges & EDGES.RUBBLE_MASK:
        known[RUBBLE] = true
    for marker: Dictionary in data.get("landmarks", {}).values():
        if marker.get("show_symbol", true):
            known[marker["category"]] = true
    var categories: Array[int] = []
    for category: int in PRIORITY:
        if known.has(category):
            categories.append(category)
            if categories.size() == MAX_ENTRIES:
                break
    if categories == _categories:
        return
    _categories = categories
    for entry in get_children():
        remove_child(entry)
        entry.queue_free()
    for category: int in _categories:
        _add_entry(category)
    _update_labels()
    _viewport.scroll_vertical = 0


func _add_entry(category: int) -> void:
    var entry := HBoxContainer.new()
    entry.mouse_filter = MOUSE_FILTER_PASS
    entry.theme_type_variation = &"HBoxContainerGap6"
    entry.set_meta("category", category)
    var swatch: Control
    if category in [DOOR, PORTAL, RUBBLE]:
        var marker := EDGES.Kind.DOOR
        if category == PORTAL:
            marker = EDGES.Kind.PORTAL
        elif category == RUBBLE:
            marker = EDGES.Kind.RUBBLE
        swatch = Control.new()
        swatch.custom_minimum_size = Vector2(16, 10)
        swatch.draw.connect(func() -> void:
            var center := swatch.size.y * 0.5
            EDGES.draw_edge(swatch, Vector2(0, center), Vector2(swatch.size.x, center), marker))
    else:
        var fill := ColorRect.new()
        fill.color = get_theme_color("map_landmark_%d" % category, "OpenGoldPalette")
        fill.custom_minimum_size = Vector2(10, 10)
        swatch = fill
    swatch.mouse_filter = MOUSE_FILTER_IGNORE
    swatch.size_flags_vertical = SIZE_SHRINK_CENTER
    entry.add_child(swatch)
    var caption := Label.new()
    caption.theme_type_variation = &"LabelText16"
    caption.size_flags_horizontal = SIZE_EXPAND_FILL
    caption.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
    entry.add_child(caption)
    add_child(entry)


func _update_labels() -> void:
    var names := [tr("Shops"), tr("Temples"), tr("Civic"), tr("Inns"), tr("Taverns"),
        tr("Training"), tr("Travel"), tr("Fortune-teller"), tr("Ohlo"), tr("Door"), tr("Portal"), tr("Rubble")]
    for index in _categories.size():
        var category := _categories[index]
        var caption := get_child(index).get_child(1) as Label
        caption.text = "%s %s" % [SYMBOLS[category], names[category]] if category < SYMBOLS.size() else names[category]
    queue_sort()


func _reserve_height() -> void:
    if not is_inside_tree():
        return
    # Key height follows text scale and stays steady as categories change.
    var font := get_theme_font("font", "LabelText16")
    var font_size := get_theme_font_size("font_size", "LabelText16")
    var display := get_node_or_null("/root/DisplayLayout")
    var lines := 2 if display != null and display.percent > 125 else 3
    _viewport.custom_minimum_size.y = ceilf(font.get_height(font_size)) * lines
    queue_sort()


func _get_minimum_size() -> Vector2:
    return Vector2(0, _layout_height)


func _place_entries() -> void:
    var available := minf(size.x, _map.size.x)
    var h_gap := float(get_theme_constant("h_separation"))
    var widest := 0.0
    var entries: Array[Control] = []
    var natural_widths: Array[float] = []
    for entry: Control in get_children():
        var caption := entry.get_child(1) as Label
        var font := caption.get_theme_font("font")
        var font_size := caption.get_theme_font_size("font_size")
        var width := _swatch_span(entry) + ceilf(font.get_string_size(caption.text,
            HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x)
        widest = maxf(widest, width)
        natural_widths.append(width)
        entries.append(entry)
    var columns := clampi(floori((available + h_gap) / maxf(1.0, widest + h_gap)), 1, 3)
    if columns == 1:
        available = size.x
    var widths: Array[float] = []
    widths.resize(columns)
    for index in entries.size():
        var column := index % columns
        widths[column] = maxf(widths[column], minf(available, natural_widths[index]))
    var top := 0.0
    var row_height := 0.0
    for index in entries.size():
        var column := index % columns
        if column == 0:
            top += row_height
            row_height = 0.0
        var at := 0.0
        if columns == 3 and column == 1:
            at = (available - widths[column]) * 0.5
        elif column > 0:
            at = available - widths[column]
        var entry := entries[index]
        var width := minf(available, natural_widths[index])
        var caption := entry.get_child(1) as Label
        var wrap := width < natural_widths[index]
        caption.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART if wrap else TextServer.AUTOWRAP_OFF
        var text_width := maxf(1.0, width - _swatch_span(entry))
        var font := caption.get_theme_font("font")
        var line_bounds := font.get_multiline_string_size(caption.text, HORIZONTAL_ALIGNMENT_LEFT,
            text_width, caption.get_theme_font_size("font_size"),
            TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_ADAPTIVE)
        var height := ceilf(line_bounds.y if wrap else font.get_height(caption.get_theme_font_size("font_size")))
        fit_child_in_rect(entry, Rect2(Vector2(at, top), Vector2(width, height)))
        row_height = maxf(row_height, height)
    var height := top + row_height
    if not is_equal_approx(height, _layout_height):
        _layout_height = height
        update_minimum_size()


func _swatch_span(entry: Control) -> float:
    var swatch := entry.get_child(0) as Control
    return swatch.get_combined_minimum_size().x + entry.get_theme_constant("separation")
