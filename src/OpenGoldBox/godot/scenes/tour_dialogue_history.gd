extends RichTextLabel

# The active passage belongs to the current prompt. The retained lines also
# serve as the player-readable transcript in a campaign snapshot.
var _current := ""
var _lines: Array[String] = []
var _line_sizes := PackedInt32Array()
var _line_styles: Array[Array] = []
var _visible_count := 0
var _show_rolls := true
var _colors := [Color.WHITE, Color.YELLOW, Color.DODGER_BLUE]

const ROLL := 2
# Line-local annotations are compressed with the rest of the save's transcript.
# Old saved transcripts contain plain text and need no conversion.
const ANNOTATION := "\u001eOGB:"
var _first := 0
var _bytes := 0
var _limit := 512 * 1024


func _ready() -> void:
    _limit = GameLifecycle.dialogue_history_limit_bytes()
    add_to_group("exploration_dialogue")
    refresh_display_settings()


func current_passage() -> String:
    return _current


func history_text() -> String:
    return "\n".join(_lines.slice(_first))


func history_for_save() -> String:
    var lines := PackedStringArray()
    for index in range(_first, _lines.size()):
        lines.append(_serialized_line(_lines[index], _line_styles[index]))
    return "\n".join(lines)


func refresh_display_settings() -> void:
    _show_rolls = GameLifecycle.show_exploration_rolls()
    for kind in _colors.size():
        _colors[kind] = GameLifecycle.exploration_text_color(kind)
    var scroll := get_v_scroll_bar()
    var at_end := scroll.value >= scroll.max_value - scroll.page - 2
    var previous := scroll.value
    clear()
    _visible_count = 0
    for index in range(_first, _lines.size()):
        if _line_visible(_line_styles[index]):
            _paint_line(index, _visible_count > 0)
            _visible_count += 1
    get_content_height()
    scroll.value = scroll.max_value - scroll.page if at_end else previous


func reset_history() -> void:
    _current = ""
    _clear_history()


func _clear_history() -> void:
    _lines.clear()
    _line_sizes.clear()
    _line_styles.clear()
    _visible_count = 0
    _first = 0
    _bytes = 0
    clear()


func restore_history(transcript: String, passage: Variant = null) -> void:
    if passage != null:
        _current = str(passage)
    _clear_history()
    if not transcript.is_empty():
        for line in transcript.split("\n"):
            var decoded := _decode_line(line)
            _keep_line(decoded[0], decoded[1])
        _evict_old_lines()
        refresh_display_settings()
        get_v_scroll_bar().value = get_v_scroll_bar().max_value


func set_history_limit(bytes: int) -> void:
    _limit = maxi(1, bytes)
    var previous_count := _visible_count
    var removed := _evict_old_lines()
    _remove_paragraphs(removed, previous_count)


func show_passage(passage: String, new_entry := false, styles: Array = []) -> void:
    if passage == _current and not new_entry:
        return
    var skip := 0
    if not new_entry and not _current.is_empty() and passage.begins_with(_current + "\n"):
        skip = _current.length() + 1
    var addition := passage.substr(skip)
    _current = passage
    if addition.is_empty():
        return
    var old_height := get_content_height()
    var scroll := get_v_scroll_bar()
    var previous := scroll.value
    var reading_earlier := previous < scroll.max_value - scroll.page - 2
    var previous_count := _visible_count
    var appended := addition.split("\n")
    for line in appended:
        var line_styles: Array = []
        for span: Vector3i in styles:
            var start := maxi(skip, span.x)
            var end := mini(skip + line.length(), span.x + span.y)
            if start < end:
                line_styles.append(Vector3i(start - skip, end - start, span.z))
        _keep_line(line, line_styles)
        skip += line.length() + 1
    var removed := _evict_old_lines()
    _remove_paragraphs(removed, previous_count)
    var scroll_offset := get_content_height() - old_height
    var still_visible := maxi(0, previous_count - removed)
    for index in range(maxi(_first, _lines.size() - appended.size()), _lines.size()):
        if _line_visible(_line_styles[index]):
            _paint_line(index, still_visible > 0)
            still_visible += 1
    get_content_height()
    if reading_earlier:
        scroll.value = maxf(0.0, previous + scroll_offset)
    else:
        scroll.value = scroll.max_value - scroll.page


func _keep_line(line: String, styles: Array) -> void:
    var utf8 := line.to_utf8_buffer()
    if utf8.size() >= _limit:
        # Keep the newest end of an oversized line at a UTF-8 boundary.
        var start := utf8.size() - _limit + 1
        while start < utf8.size() and (utf8[start] & 0xc0) == 0x80:
            start += 1
        var trimmed := utf8.slice(start).get_string_from_utf8()
        var shift := line.length() - trimmed.length()
        var clipped: Array = []
        for span: Vector3i in styles:
            if span.x + span.y > shift:
                var left := maxi(span.x, shift)
                clipped.append(Vector3i(left - shift, span.x + span.y - left, span.z))
        line = trimmed
        styles = clipped
    var line_bytes := _serialized_line(line, styles).to_utf8_buffer().size() + 1
    _lines.append(line)
    _line_styles.append(styles)
    _line_sizes.append(line_bytes)
    _bytes += line_bytes
    if _line_visible(styles):
        _visible_count += 1


func _line_visible(styles: Array) -> bool:
    return _show_rolls or styles.is_empty() or styles[0].z != ROLL


func _paint_line(index: int, newline: bool) -> void:
    if newline:
        add_text("\n")
    var line := _lines[index]
    var cursor := 0
    for span: Vector3i in _line_styles[index]:
        _paint(line.substr(cursor, span.x - cursor), 0)
        _paint(line.substr(span.x, span.y), span.z)
        cursor = span.x + span.y
    _paint(line.substr(cursor), 0)


func _paint(text: String, kind: int) -> void:
    if not text.is_empty():
        push_color(_colors[kind])
        add_text(text)
        pop()


func _serialized_line(line: String, styles: Array) -> String:
    if styles.is_empty():
        return line
    var spans := PackedStringArray()
    for span: Vector3i in styles:
        spans.append("%d,%d,%d" % [span.x, span.y, span.z])
    return ANNOTATION + ";".join(spans) + "\t" + line


func _decode_line(line: String) -> Array:
    var separator := line.find("\t")
    if not line.begins_with(ANNOTATION) or separator < ANNOTATION.length():
        return [line, []]
    var content := line.substr(separator + 1)
    var spans: Array = []
    var previous_end := 0
    for encoded in line.substr(ANNOTATION.length(), separator - ANNOTATION.length()).split(";"):
        var fields := encoded.split(",")
        if fields.size() != 3 or not fields[0].is_valid_int() or not fields[1].is_valid_int() or not fields[2].is_valid_int():
            return [line, []]
        var span := Vector3i(fields[0].to_int(), fields[1].to_int(), fields[2].to_int())
        if span.x < previous_end or span.y <= 0 or span.x + span.y > content.length() or span.z < 1 or span.z > ROLL:
            return [line, []]
        spans.append(span)
        previous_end = span.x + span.y
    return [content, spans]


func _evict_old_lines() -> int:
    var removed := 0
    while _bytes > _limit:
        _bytes -= _line_sizes[_first]
        if _line_visible(_line_styles[_first]):
            _visible_count -= 1
            removed += 1
        _lines[_first] = ""
        _line_styles[_first] = []
        _first += 1
    # Release space in the backing arrays occasionally rather than shifting
    # every retained line each time the FIFO advances.
    if _first >= 1024 and _first * 2 >= _lines.size():
        _lines = _lines.slice(_first)
        _line_sizes = _line_sizes.slice(_first)
        _line_styles = _line_styles.slice(_first)
        _first = 0
    return removed


func _remove_paragraphs(removed: int, previous_count: int) -> void:
    if removed == 0:
        return
    if removed >= previous_count:
        clear()
    else:
        for index in removed:
            remove_paragraph(0, index < removed - 1)
