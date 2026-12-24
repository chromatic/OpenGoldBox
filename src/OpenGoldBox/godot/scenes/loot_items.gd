extends Tree


func _ready() -> void:
    set_column_expand_ratio(0, 4)
    set_column_expand_ratio(1, 3)
    set_column_expand_ratio(2, 3)
    item_activated.connect(_take)


func show_items(entries: Array, keep_selected: bool) -> void:
    var previous := selected_index() if keep_selected else 0
    clear()
    set_column_titles_visible(true)
    set_column_title(0, tr("Item"))
    set_column_title(1, tr("Estimated Sale Value"))
    set_column_title(2, tr("Usable by"))
    for column in columns:
        set_column_title_alignment(column, HORIZONTAL_ALIGNMENT_LEFT)
    var top := create_item()
    for index in entries.size():
        var row := create_item(top)
        row.set_metadata(0, index)
        for column in columns:
            row.set_text(column, entries[index][column])
            row.set_autowrap_mode(column, TextServer.AUTOWRAP_WORD_SMART)
    if not entries.is_empty():
        select_row(clampi(previous, 0, entries.size() - 1))


func select_row(index: int) -> void:
    var row := get_root().get_child(index)
    set_selected(row, 0)
    scroll_to_item(row)


func selected_index() -> int:
    var row := get_selected()
    return int(row.get_metadata(0)) if row else -1


func item_count() -> int:
    return get_root().get_child_count() if get_root() else 0


func _take() -> void:
    var take: Button = %Continue
    if is_visible_in_tree() and not take.disabled:
        take.pressed.emit()
