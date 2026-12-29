extends Tree

const ITEMS_PER_ROW := 2
const COLUMNS_PER_ITEM := 2

var _item_count := 0


func _ready() -> void:
    for column in columns:
        set_column_expand(column, false)
        set_column_title_alignment(column, HORIZONTAL_ALIGNMENT_LEFT)
    item_activated.connect(_take)
    theme_changed.connect(_fit_columns, CONNECT_DEFERRED)
    resized.connect(_fit_columns, CONNECT_DEFERRED)


func show_items(entries: Array, keep_selected: bool) -> void:
    var previous := selected_index() if keep_selected else -1
    clear()
    _item_count = entries.size()
    set_column_titles_visible(true)
    var order: Array[int] = []
    for index in entries.size():
        order.append(index)
    order.sort_custom(func(a: int, b: int) -> bool:
        var comparison: int = entries[a][2].naturalnocasecmp_to(entries[b][2])
        return a < b if comparison == 0 else comparison < 0)

    for column in range(0, columns, COLUMNS_PER_ITEM):
        set_column_title(column, tr("Item"))
        set_column_title(column + 1, tr("Value"))

    var top := create_item()
    var row: TreeItem
    for position in order.size():
        var item_index := order[position]
        var column := (position % ITEMS_PER_ROW) * COLUMNS_PER_ITEM
        if column == 0:
            row = create_item(top)
            for cell in columns:
                row.set_selectable(cell, false)
        for offset in COLUMNS_PER_ITEM:
            var cell := column + offset
            row.set_selectable(cell, true)
            row.set_metadata(cell, item_index)
            row.set_text(cell, entries[item_index][offset])
        row.set_autowrap_mode(column, TextServer.AUTOWRAP_WORD_SMART)

    _fit_columns()
    if not order.is_empty():
        select_row(maxi(0, order.find(previous)))


func _fit_columns() -> void:
    var top := get_root()
    if not top:
        return
    var font := get_theme_font("font")
    var font_size := get_theme_font_size("font_size")
    var title_font := get_theme_font("title_button_font")
    var title_size := get_theme_font_size("title_button_font_size")
    var padding := 18.0
    var name_width := title_font.get_string_size(tr("Item"), HORIZONTAL_ALIGNMENT_LEFT, -1, title_size).x
    var value_width := title_font.get_string_size(tr("Value"), HORIZONTAL_ALIGNMENT_LEFT, -1, title_size).x

    for row in top.get_children():
        for column in range(0, columns, COLUMNS_PER_ITEM):
            name_width = maxf(name_width, font.get_string_size(row.get_text(column),
                HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x)
            value_width = maxf(value_width, font.get_string_size(row.get_text(column + 1),
                HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x)

    var scrollbar_width := get_theme_stylebox("scroll", "VScrollBar").get_minimum_size().x
    var frame := get_theme_stylebox("panel").get_minimum_size().x
    var gap := get_theme_constant("h_separation") * (columns - 1)
    var pair_width := (size.x - frame - gap - scrollbar_width) / ITEMS_PER_ROW
    for column in range(0, columns, COLUMNS_PER_ITEM):
        set_column_custom_minimum_width(column, ceili(clampf(name_width + padding, 48,
            maxf(48, pair_width - value_width - padding))))
        set_column_custom_minimum_width(column + 1, ceili(value_width + padding))


func select_row(position: int) -> void:
    @warning_ignore("integer_division")
    var row := get_root().get_child(position / ITEMS_PER_ROW)
    set_selected(row, (position % ITEMS_PER_ROW) * COLUMNS_PER_ITEM)
    scroll_to_item(row)


func selected_index() -> int:
    var row := get_selected()
    var column := get_selected_column()
    return int(row.get_metadata(column)) if row and row.is_selectable(column) else -1


func item_count() -> int:
    return _item_count


func _take() -> void:
    var take: Button = %Continue
    if is_visible_in_tree() and not take.disabled:
        take.pressed.emit()
