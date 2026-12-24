extends ScrollContainer

signal member_selected(slot: int)
signal member_opened(slot: int)

# The eight party slots keep their share of the sidebar until wrapped names
# and statistics need taller cards. Then the list scrolls within that region.
const WRAP := TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_ADAPTIVE

var _rows: Array = []
var _stats := PackedStringArray()
var _buttons: Array[Button] = []
var _shortcut_slots: Array[int] = []
var _acting_slot := -1
var _actor_scroll_pending := false
var _front_rank: Label
var _rear_rank: Label
@onready var cards: Control = $Cards


func _ready() -> void:
    _front_rank = _rank_label("Front Rank")
    _rear_rank = _rank_label("Rear Rank")
    for slot in 8:
        var button := Button.new()
        button.name = "Member%d" % slot
        button.theme_type_variation = &"ButtonText16"
        button.pressed.connect(member_selected.emit.bind(slot))
        button.gui_input.connect(_card_input.bind(slot))
        cards.add_child(button)
        cards.move_child(button, slot)
        cards.get_node("PartyHP%d" % slot).reparent(button, false)
        for label_name in ["Name", "Detail", "Shortcut"]:
            var label := Label.new()
            label.name = label_name
            label.mouse_filter = Control.MOUSE_FILTER_IGNORE
            if label_name == "Shortcut":
                label.theme_type_variation = &"LabelText16"
            else:
                label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
                label.add_theme_constant_override("line_spacing", 0)
            button.add_child(label)
        var portrait := TextureRect.new()
        portrait.name = "Portrait"
        portrait.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
        portrait.stretch_mode = TextureRect.STRETCH_KEEP_ASPECT_CENTERED
        portrait.mouse_filter = Control.MOUSE_FILTER_IGNORE
        button.add_child(portrait)
        var track := ColorRect.new()
        track.name = "HealthBar"
        track.mouse_filter = Control.MOUSE_FILTER_IGNORE
        button.add_child(track)
        var fill := ColorRect.new()
        fill.name = "Fill"
        fill.mouse_filter = Control.MOUSE_FILTER_IGNORE
        track.add_child(fill)
        _buttons.append(button)
    cards.resized.connect(_resize)
    resized.connect(_resize)
    theme_changed.connect(_measure)
    var zoom: Control = get_parent().get_node("ZoomButtons")
    zoom.resized.connect(_fit_below.bind(zoom))
    _fit_below(zoom)
    _measure()


func _card_input(event: InputEvent, slot: int) -> void:
    var click := event as InputEventMouseButton
    if click and click.button_index == MOUSE_BUTTON_LEFT and click.pressed and click.double_click:
        _buttons[slot].accept_event()
        member_selected.emit(slot)
        member_opened.emit(slot)


func select_number(number: int) -> bool:
    if number < 1 or number > _shortcut_slots.size():
        return false
    member_selected.emit(_shortcut_slots[number - 1])
    return true


func _rank_label(heading: String) -> Label:
    var label := Label.new()
    label.theme_type_variation = &"LabelGoldText16"
    label.text = heading
    label.mouse_filter = Control.MOUSE_FILTER_IGNORE
    cards.add_child(label)
    return label


func _fit_below(zoom: Control) -> void:
    offset_top = zoom.get_rect().end.y + 10


# The combat view writes each card's statistics line, with its conditions,
# before it sends the rows, which do not hold the conditions. A condition that
# ends changes only that line; the card's height and tooltip follow it.
func set_rows(rows: Array) -> void:
    var stats := _stats_lines()
    if rows != _rows or stats != _stats:
        _rows = rows
        _stats = stats
        _measure()
        var acting_slot := -1
        for slot in _rows.size():
            if not _rows[slot].get("acting", "").is_empty():
                acting_slot = slot
                break
        if acting_slot != _acting_slot:
            _acting_slot = acting_slot
            _show_actor()


func _stats_lines() -> PackedStringArray:
    var lines := PackedStringArray()
    for button in _buttons:
        lines.append((button.get_child(0) as RichTextLabel).text)
    return lines


func _resize() -> void:
    _measure()
    _show_actor()


func _show_actor() -> void:
    if _acting_slot < 0 or _actor_scroll_pending:
        return
    _actor_scroll_pending = true
    await get_tree().process_frame
    _actor_scroll_pending = false
    if _acting_slot < 0 or not is_visible_in_tree():
        return
    var actor := _buttons[_acting_slot]
    var top := actor.position.y
    var bottom := top + minf(actor.size.y, size.y)
    if top < scroll_vertical or bottom > scroll_vertical + size.y:
        scroll_vertical = roundi(actor.position.y)


func _metric(name: String) -> float:
    return get_theme_constant(name, "OpenGoldMetrics")


func _color(name: String) -> Color:
    return get_theme_color(name, "OpenGoldPalette")


func _name(entry: Dictionary) -> String:
    var title: String = entry.get("name", "")
    var acting: String = entry.get("acting", "")
    if not acting.is_empty():
        title += "  ·  " + acting
    return title


func _measure() -> void:
    if not cards or not is_inside_tree():
        return
    var display := get_node_or_null("/root/DisplayLayout")
    var large_text: bool = display != null and display.percent > 125
    var total := 0.0
    var order: Array[int] = []
    for slot in _buttons.size():
        if slot < _rows.size() and not _rows[slot].is_empty():
            order.append(slot)
        else:
            _buttons[slot].hide()
    order.sort_custom(func(first: int, second: int) -> bool:
        return _rows[first].get("rank_order", first) < _rows[second].get("rank_order", second))
    _shortcut_slots = order
    var front_count := ceili(order.size() / 2.0)
    _front_rank.visible = not order.is_empty()
    _rear_rank.visible = order.size() > front_count
    for placed in order.size():
        var slot := order[placed]
        var button := _buttons[slot]
        button.focus_previous = button.get_path_to(_buttons[order[placed - 1]]) if placed > 0 else NodePath()
        button.focus_next = button.get_path_to(_buttons[order[placed + 1]]) if placed + 1 < order.size() else NodePath()
        var heading := _front_rank if placed == 0 else _rear_rank if placed == front_count else null
        if heading:
            heading.position = Vector2(5, total)
            heading.size = Vector2(cards.size.x - 5, heading.get_minimum_size().y)
            total += heading.size.y + 4
        var entry: Dictionary = _rows[slot]
        var hp := button.get_child(0) as RichTextLabel
        var title := button.get_node("Name") as Label
        var detail := button.get_node("Detail") as Label
        var shortcut := button.get_node("Shortcut") as Label
        var portrait := button.get_node("Portrait") as TextureRect
        var bar := button.get_node("HealthBar") as ColorRect
        var fill := bar.get_node("Fill") as ColorRect
        var empty := entry.is_empty()
        var portrait_left := _metric("combat_party_portrait_left")
        var portrait_top := _metric("combat_party_portrait_top")
        var bar_gap := _metric("combat_party_hp_gap")
        var bar_height := _metric("combat_party_hp_height")
        var portrait_width := floorf(cards.size.x / 3)
        var x := portrait_left + portrait_width + 8
        shortcut.text = str(placed + 1)
        shortcut.size = shortcut.get_minimum_size()
        shortcut.position = Vector2(cards.size.x - shortcut.size.x - 5, 4)
        var title_width := maxf(1, shortcut.position.x - x - 6)
        var name_size := int(_metric("combat_name_font_size"))
        var detail_size := int(_metric("combat_detail_font_size"))
        title.text = _name(entry)
        var biography: String = entry.get("detail", "")
        var quick: String = entry.get("quick_text", "") if entry.get("quick", false) else ""
        var gear: String = entry.get("gear", "")
        var lines: Array[String] = [quick, gear, "" if large_text else biography]
        detail.text = "\n".join(lines.filter(func(line: String) -> bool: return not line.is_empty()))
        detail.visible = not detail.text.is_empty()
        title.add_theme_font_size_override("font_size", name_size)
        detail.add_theme_font_size_override("font_size", detail_size)
        title.add_theme_color_override("font_color", _color("combat_name" if entry.get("acting", "").is_empty() else "gold"))
        detail.add_theme_color_override("font_color", _color("combat_detail"))
        var name_height := ceilf(title.get_theme_font("font").get_multiline_string_size(
            title.text, HORIZONTAL_ALIGNMENT_LEFT, title_width, name_size, -1, WRAP).y)
        title.position = Vector2(x, 4)
        title.size = Vector2(title_width, name_height)
        var stats_left := 6.0 if large_text else x
        var stats_width := maxf(1, cards.size.x - stats_left - 5)
        var title_end := title.position.y + maxf(name_height, shortcut.size.y)
        var large_portrait_height := minf(portrait_width, size.y / 6)
        if large_text:
            title_end = maxf(title_end, portrait_top + large_portrait_height + bar_gap + bar_height)
        hp.position = Vector2(stats_left, title_end + 2)
        hp.size.x = stats_width
        var hp_font_height := hp.get_theme_font("normal_font").get_height(hp.get_theme_font_size("normal_font_size"))
        hp.size.y = ceilf(maxf(hp_font_height, hp.get_content_height())) if hp.visible else 0
        var detail_font := detail.get_theme_font("font")
        var detail_height := ceilf(detail_font.get_multiline_string_size(detail.text,
            HORIZONTAL_ALIGNMENT_LEFT, stats_width, detail_size, -1, WRAP).y) if detail.visible else 0.0
        detail.position = Vector2(stats_left, hp.position.y + hp.size.y + 2)
        detail.size = Vector2(stats_width, detail_height)
        var height := maxf(size.y / 8, detail.position.y + detail_height + 6)
        portrait.texture = entry.get("portrait")
        var card_height := height - _metric("combat_party_row_gap")
        var portrait_height := large_portrait_height if large_text else maxf(
            0, card_height - portrait_top - bar_gap - bar_height - 4)
        portrait.position = Vector2(portrait_left, portrait_top)
        portrait.size = Vector2(portrait_width, portrait_height)
        bar.visible = not empty
        if not empty:
            var ratio := clampf(float(entry["hp"]) / maxi(1, entry["maximum"]), 0, 1)
            bar.position = portrait.position + Vector2(0, portrait_height + bar_gap)
            bar.size = Vector2(portrait_width, bar_height)
            bar.color = _color("combat_hp_track")
            fill.size = Vector2(portrait_width * ratio, bar.size.y)
            fill.color = _color(entry["hp_color"])
        button.disabled = empty
        button.theme_type_variation = &"SelectedMemberRow" if entry.get("selected", false) else &"ButtonText16"
        button.accessibility_name = title.text
        button.accessibility_description = hp.get_parsed_text() if hp.visible else ""
        button.tooltip_text = "\n".join(PackedStringArray(
            [title.text, button.accessibility_description, quick, gear, biography])).strip_edges() if not empty else ""
        button.position = Vector2(0, total)
        button.size = Vector2(cards.size.x, card_height)
        button.show()
        total += height
    cards.custom_minimum_size.y = ceilf(total)
    cards.visible = not _rows.is_empty()
    if _rows.is_empty():
        scroll_vertical = 0
        queue_sort()


func member_has_focus() -> bool:
    var focused := get_viewport().gui_get_focus_owner() as Button
    return focused != null and focused.get_parent() == cards
