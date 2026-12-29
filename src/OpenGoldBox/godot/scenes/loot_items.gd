extends Tree

const MAX_ITEMS_PER_ROW := 3
const COLUMNS_PER_ITEM := 2

var _entries: Array = []
var _order: Array[int] = []
var _pair_highlight: StyleBoxFlat


func _ready() -> void:
    _pair_highlight = get_theme_stylebox("selected").duplicate() as StyleBoxFlat
    for state in ["selected", "selected_focus", "hovered_selected", "hovered_selected_focus"]:
        add_theme_stylebox_override(state, _pair_highlight)
    item_activated.connect(_take)
    theme_changed.connect(_fit_columns, CONNECT_DEFERRED)
    resized.connect(_fit_columns, CONNECT_DEFERRED)


func show_items(entries: Array, keep_selected: bool) -> void:
    var previous := selected_index() if keep_selected else -1
    _entries = entries
    _order.clear()
    for index in entries.size():
        _order.append(index)
    _order.sort_custom(func(a: int, b: int) -> bool:
        var comparison: int = entries[a][2].naturalnocasecmp_to(entries[b][2])
        return a < b if comparison == 0 else comparison < 0)
    _fit_columns(true, previous)


func _items_per_row() -> int:
    @warning_ignore("integer_division")
    return columns / COLUMNS_PER_ITEM


func _populate(previous: int) -> void:
    clear()
    set_column_titles_visible(true)
    for column in columns:
        set_column_expand(column, false)
        set_column_title_alignment(column, HORIZONTAL_ALIGNMENT_LEFT)
        set_column_title(column, tr("Item") if column % COLUMNS_PER_ITEM == 0 else tr("Value"))

    var top := create_item()
    var row: TreeItem
    for position in _order.size():
        var item_index := _order[position]
        var column := (position % _items_per_row()) * COLUMNS_PER_ITEM
        if column == 0:
            row = create_item(top)
            for cell in columns:
                row.set_selectable(cell, false)
        row.set_selectable(column, true)
        row.set_metadata(column, item_index)
        for offset in COLUMNS_PER_ITEM:
            row.set_text(column + offset, _entries[item_index][offset])
        row.set_autowrap_mode(column, TextServer.AUTOWRAP_WORD_SMART)
    if not _order.is_empty():
        select_row(maxi(0, _order.find(previous)))


func _fit_columns(repopulate := false, previous := -1) -> void:
    var font := get_theme_font("font")
    var font_size := get_theme_font_size("font_size")
    var title_font := get_theme_font("title_button_font")
    var title_size := get_theme_font_size("title_button_font_size")
    var name_width := title_font.get_string_size(tr("Item"), HORIZONTAL_ALIGNMENT_LEFT, -1, title_size).x
    var value_width := title_font.get_string_size(tr("Value"), HORIZONTAL_ALIGNMENT_LEFT, -1, title_size).x
    for entry in _entries:
        name_width = maxf(name_width, font.get_string_size(entry[0], HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x)
        value_width = maxf(value_width, font.get_string_size(entry[1], HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x)

    var scrollbar_width := get_theme_stylebox("scroll", "VScrollBar").get_minimum_size().x
    var available := size.x - get_theme_stylebox("panel").get_minimum_size().x - scrollbar_width
    var gap := float(get_theme_constant("h_separation"))
    var padding := float(get_theme_constant("inner_item_margin_left") +
        get_theme_constant("inner_item_margin_right")) + gap
    var first_cell_indent := float(get_theme_constant("item_margin"))
    var minimum_name_width := minf(name_width, font_size * 11.0) + padding + first_cell_indent
    var value_cell_width := ceili(value_width + padding)
    var minimum_pair_width := minimum_name_width + value_cell_width + gap * COLUMNS_PER_ITEM
    var display := get_node_or_null("/root/DisplayLayout") if is_inside_tree() else null
    var pairs := MAX_ITEMS_PER_ROW
    if display and display.percent > 125:
        pairs = clampi(floori(available / minimum_pair_width), 1, MAX_ITEMS_PER_ROW - 1)
    if pairs != _items_per_row():
        if not repopulate:
            previous = selected_index()
        columns = pairs * COLUMNS_PER_ITEM
        repopulate = true

    if repopulate:
        _populate(previous)
    var pair_width := (available - gap * (columns - 1)) / pairs
    var name_cell_width := ceili(minf(name_width + padding + first_cell_indent,
        maxf(48.0, pair_width - value_cell_width)))
    for column in range(0, columns, COLUMNS_PER_ITEM):
        set_column_custom_minimum_width(column, name_cell_width)
        set_column_custom_minimum_width(column + 1, value_cell_width)
    # The name owns selection. Its background spans the adjacent value cell.
    var extension := get_column_width(1)
    if not is_equal_approx(_pair_highlight.expand_margin_right, extension):
        _pair_highlight.expand_margin_right = extension


func _gui_input(event: InputEvent) -> void:
    if event is InputEventMouseButton and event.pressed and event.button_index == MOUSE_BUTTON_LEFT:
        var column := get_column_at_position(event.position)
        if column >= 0 and column % COLUMNS_PER_ITEM == 1:
            var row := get_item_at_position(event.position)
            if row and row.is_selectable(column - 1):
                grab_focus()
                set_selected(row, column - 1)
                if event.double_click:
                    _take.call_deferred()
            accept_event()
    elif event is InputEventKey and event.pressed and get_selected():
        var step := int(event.is_action_pressed("ui_right", true)) - int(event.is_action_pressed("ui_left", true))
        if step:
            @warning_ignore("integer_division")
            var position := get_selected().get_index() * _items_per_row() + get_selected_column() / COLUMNS_PER_ITEM
            select_row(position + step)
            accept_event()


func select_row(position: int) -> void:
    if position < 0 or position >= _order.size():
        return
    @warning_ignore("integer_division")
    var row := get_root().get_child(position / _items_per_row())
    set_selected(row, (position % _items_per_row()) * COLUMNS_PER_ITEM)
    scroll_to_item(row)


func select_item_index(index: int) -> void:
    select_row(_order.find(index))


func selected_index() -> int:
    var row := get_selected()
    var column := get_selected_column()
    return int(row.get_metadata(column)) if row and row.is_selectable(column) else -1


func item_count() -> int:
    return _order.size()


func _take() -> void:
    var take: Button = %Continue
    if is_visible_in_tree() and not take.disabled:
        take.pressed.emit()
