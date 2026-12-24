extends RichTextLabel

# The latest passage is used for the active prompt; the label itself holds the
# complete transcript. Refreshes of an unchanged passage add nothing.
var _current := ""


func current_passage() -> String:
    return _current


func reset_history() -> void:
    _current = ""
    clear()


func show_passage(passage: String) -> void:
    if passage == _current:
        return
    var addition := passage
    if not _current.is_empty() and passage.begins_with(_current + "\n"):
        addition = passage.substr(_current.length() + 1)
    _current = passage
    if addition.is_empty():
        return
    get_content_height()
    var scroll := get_v_scroll_bar()
    var previous := scroll.value
    var reading_earlier := previous < scroll.max_value - scroll.page - 2
    if get_total_character_count() > 0:
        add_text("\n")
    add_text(addition)
    get_content_height()
    if reading_earlier:
        scroll.value = previous
    else:
        scroll.value = scroll.max_value - scroll.page
