extends ItemList

# ItemList owns selection, focus, scrolling, and accessible item names. Draw
# the inventory cells over its rows using the shared column definitions.
const COLUMNS := preload("res://scenes/inventory_columns.gd")
const GAP := 12.0
var _entries: Array = []
var _rows: Array = []
var _fields: Array = COLUMNS.FIELDS
var _item_colors := PackedColorArray()
var _cells: Array = []
var _widths := PackedFloat32Array()
var _spacer := PlaceholderTexture2D.new()
@export var column_titles: NodePath = NodePath("%ColumnTitles")
@onready var _headings: Control = get_node(column_titles)


func _ready() -> void:
    _spacer.size = Vector2.ONE
    resized.connect(_fit)
    theme_changed.connect(_fit, CONNECT_DEFERRED)
    get_v_scroll_bar().value_changed.connect(func(_value): queue_redraw())
    _headings.draw.connect(_draw_headings)


func present(entries: Array, item_colors := PackedColorArray()) -> void:
    _entries = entries
    _item_colors = item_colors
    _headings.visible = not entries.is_empty()
    for index in mini(item_count, entries.size()):
        set_item_icon(index, _spacer)
        set_item_custom_fg_color(index, Color.TRANSPARENT)
        set_item_tooltip(index, COLUMNS.tooltip(entries[index]))
    _fit()


func set_inventory_columns(requested: Array) -> void:
    _fields = COLUMNS.columns(requested)
    _fit()


func _fit() -> void:
    if _entries.is_empty():
        _rows.clear()
        _cells.clear()
        _widths.clear()
        fixed_icon_size = Vector2i.ZERO
        queue_redraw()
        return
    var style := get_theme_stylebox("panel")
    var inset := style.get_margin(SIDE_LEFT) + style.get_margin(SIDE_RIGHT)
    var available := maxf(1.0, size.x - inset - 12.0 - GAP * (_fields.size() - 1)
        - get_v_scroll_bar().get_combined_minimum_size().x)
    var font := get_theme_font("font")
    var font_size := get_theme_font_size("font_size")
    var ratio_sum := 0
    var minimum := 0.0
    var measured := PackedFloat32Array()
    for field: StringName in _fields:
        ratio_sum += COLUMNS.ratio(field)
        var width := font.get_string_size(COLUMNS.heading(self, field),
            HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x
        measured.append(width)
        minimum += width
    _widths.clear()
    for column in _fields.size():
        var share := float(COLUMNS.ratio(_fields[column])) / ratio_sum
        _widths.append(measured[column] + (available - minimum) * share
            if available >= minimum else available * share)
    _rows.clear()
    _cells.clear()
    var tallest := font.get_height(font_size)
    for entry: Dictionary in _entries:
        var row := COLUMNS.text_row(entry, _fields)
        _rows.append(row)
        var cells: Array[TextParagraph] = []
        for column in _fields.size():
            var paragraph := TextParagraph.new()
            paragraph.width = _widths[column]
            paragraph.break_flags = TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND \
                | TextServer.BREAK_ADAPTIVE
            paragraph.add_string(row[column], font, font_size)
            tallest = maxf(tallest, paragraph.get_size().y)
            cells.append(paragraph)
        _cells.append(cells)
    fixed_icon_size = Vector2i(1, ceili(tallest))
    _headings.custom_minimum_size.y = ceilf(font.get_height(font_size))
    _headings.queue_redraw()
    queue_redraw()


func _draw_headings() -> void:
    var font := get_theme_font("font")
    var font_size := get_theme_font_size("font_size")
    var baseline := font.get_ascent(font_size)
    var x := get_theme_stylebox("panel").get_margin(SIDE_LEFT) + 6.0
    for column in _widths.size():
        _headings.draw_string(font, Vector2(x, baseline), COLUMNS.heading(self, _fields[column]),
            HORIZONTAL_ALIGNMENT_LEFT, _widths[column], font_size, get_theme_color("font_color"))
        x += _widths[column] + GAP


func _draw() -> void:
    var scroll := get_v_scroll_bar().value
    for index in mini(_cells.size(), item_count):
        var area := get_item_rect(index)
        var y := area.position.y - scroll
        if y + area.size.y <= 0 or y >= size.y:
            continue
        var point := Vector2(area.position.x + 6.0, y)
        var color := get_theme_color("font_selected_color" if is_selected(index) else "font_color")
        for column in _cells[index].size():
            var paragraph: TextParagraph = _cells[index][column]
            var text_color := color
            if _fields[column] == &"name" and index < _item_colors.size() and _item_colors[index].a > 0.0:
                text_color = _item_colors[index]
            paragraph.draw(get_canvas_item(),
                point + Vector2(0, maxf(0.0, (area.size.y - paragraph.get_size().y) / 2)), text_color)
            point.x += _widths[column] + GAP
