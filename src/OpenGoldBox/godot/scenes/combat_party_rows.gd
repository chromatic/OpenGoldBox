extends ScrollContainer

# The fight's party sidebar: the exploration screen's own cards
# (party_member_row.gd) in one column, front rank first, with room for six
# characters and two hirelings. When taller cards need more room than the
# sidebar has, the list scrolls and keeps the acting member in view.
signal member_selected(slot: int)
signal member_opened(slot: int)

const CARD := preload("res://scenes/party_member_row.gd")
const SLOTS := 8

var _rows: Array = []
var _cards: Array[Button] = []
# The slots of the cards in view, from the top: the number keys count them.
var _order: Array[int] = []
var _acting_slot := -1
var _actor_scroll_pending := false
var _fit_pending := false
@onready var cards: VBoxContainer = $Cards


func _ready() -> void:
    for slot in SLOTS:
        var card := CARD.new()
        card.name = "Member%d" % slot
        card.accept_opens_sheet = false
        card.pressed.connect(member_selected.emit.bind(slot))
        card.opened.connect(_open.bind(slot))
        card.resized.connect(_fit_later)
        card.hide()
        cards.add_child(card)
        _cards.append(card)
    resized.connect(_resize)
    theme_changed.connect(_fit_later)
    var zoom: Control = get_parent().get_node("ZoomButtons")
    zoom.resized.connect(_fit_below.bind(zoom))
    _fit_below(zoom)


func _open(slot: int) -> void:
    member_selected.emit(slot)
    member_opened.emit(slot)


func select_number(number: int) -> bool:
    if number < 1 or number > _order.size():
        return false
    member_selected.emit(_order[number - 1])
    return true


func _fit_below(zoom: Control) -> void:
    offset_top = zoom.get_rect().end.y + 10


func set_rows(rows: Array) -> void:
    if rows == _rows:
        return
    _rows = rows
    _order.clear()
    var acting_slot := -1
    for slot in SLOTS:
        var shown: bool = slot < rows.size() and not rows[slot].is_empty()
        _cards[slot].visible = shown
        if shown:
            _order.append(slot)
            _cards[slot].show_member(rows[slot])
            if rows[slot].has("acting"):
                acting_slot = slot
    _order.sort_custom(func(first: int, second: int) -> bool:
        return rows[first].get("rank_order", first) < rows[second].get("rank_order", second))
    for index in _order.size():
        var card := _cards[_order[index]]
        cards.move_child(card, index)
        card.focus_previous = card.get_path_to(_cards[_order[index - 1]]) if index > 0 else NodePath()
        card.focus_next = card.get_path_to(_cards[_order[index + 1]]) if index + 1 < _order.size() else NodePath()
    # An empty list that stays visible can keep its scroll bar up.
    cards.visible = not _order.is_empty()
    if _order.is_empty():
        scroll_vertical = 0
        queue_sort()
    _fit_later()
    if acting_slot != _acting_slot:
        _acting_slot = acting_slot
        _show_actor()


func _resize() -> void:
    _fit_later()
    _show_actor()


func _fit_later() -> void:
    if not _fit_pending:
        _fit_pending = true
        _fit.call_deferred()


# Shares the height among eight cards, whoever is in the party, so that
# hirelings who join find room. A long name or class makes its card taller;
# every portrait then narrows alike, by up to a line of text, so that fewer
# lines wrap.
func _fit() -> void:
    _fit_pending = false
    if _order.is_empty():
        return
    var gaps := cards.get_theme_constant("separation") * (SLOTS - 1)
    var least: float = _cards[_order[0]].narrowest_height()
    var height := maxf(least, floorf((size.y - gaps) / SLOTS))
    while true:
        var total := gaps + height * (SLOTS - _order.size())
        for slot in _order:
            _cards[slot].set_preferred_height(height)
            total += _cards[slot].custom_minimum_size.y
        if total <= size.y or height <= least:
            return
        height = maxf(least, height - 2)


func _show_actor() -> void:
    if _acting_slot < 0 or _actor_scroll_pending:
        return
    _actor_scroll_pending = true
    await get_tree().process_frame
    _actor_scroll_pending = false
    if _acting_slot < 0 or not is_visible_in_tree():
        return
    var actor := _cards[_acting_slot]
    var top := actor.position.y
    var bottom := top + minf(actor.size.y, size.y)
    if top < scroll_vertical or bottom > scroll_vertical + size.y:
        scroll_vertical = roundi(actor.position.y)


func member_has_focus() -> bool:
    var focused := get_viewport().gui_get_focus_owner() as Button
    return focused != null and focused.get_parent() == cards
