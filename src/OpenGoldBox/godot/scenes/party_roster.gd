extends ItemList

# The party screen's roster, at the end of character creation and in the game:
# the exploration screen's own cards (party_member_row.gd) in one column. The
# native list underneath keeps the hit testing, the selection, the keyboard
# search and the dragging; each card lies over its row and only shows.
const CARD := preload("res://scenes/party_member_row.gd")
const MemberTooltip := preload("res://scenes/member_tooltip.gd")
# The exploration list's tallest card.
const CARD_HEIGHT := 128.0
# The list has room for the six starting members; the two who may join them
# scroll into view.
const ROOM_FOR := 6

# The cards by row.
var _cards: Array[Button] = []
# The height each was given.
var _heights := {}
var _fit_pending := false
var _hovered: Button


func _ready() -> void:
    theme_changed.connect(_format_cards, CONNECT_DEFERRED)
    resized.connect(_fit_later)
    get_v_scroll_bar().value_changed.connect(func(_value: float) -> void: _place_cards())
    mouse_exited.connect(_hover.bind(-1))


# The members by row, each a card's facts (presentation::party_card) with its
# id. The host has added the rows, which keep the names for the search.
func show_members(members: Array) -> void:
    var before := _cards.duplicate()
    _cards.clear()
    for index in members.size():
        var card := _card_of(members[index]["id"])
        card.show_member(members[index])
        _cards.append(card)
        set_item_custom_fg_color(index, Color.TRANSPARENT)
    for card: Button in before:
        if card not in _cards:
            if card == _hovered:
                _hovered = null
            remove_child(card)
            card.queue_free()
    fit_cards()


func _card_of(member: int) -> Button:
    var card := get_node_or_null("Member%d" % member) as Button
    if card == null:
        card = CARD.new()
        card.name = "Member%d" % member
        card.mouse_filter = MOUSE_FILTER_IGNORE
        card.focus_mode = FOCUS_NONE
        add_child(card)
        card.minimum_size_changed.connect(_refit.bind(card))
    return card


func card_at(row: int) -> Button:
    return _cards[row]


func portrait_size(row: int) -> Vector2:
    return _cards[row].portrait_rect().size


func _format_cards() -> void:
    for card in _cards:
        card.format_card()
    _fit_later()


# A card that has laid itself out again, as for a new font, may need another
# height than the row it was given.
func _refit(card: Button) -> void:
    var row := _cards.find(card)
    if row >= 0 and card.custom_minimum_size.y != _heights.get(row):
        _fit_later()


func _fit_later() -> void:
    if not _fit_pending:
        _fit_pending = true
        fit_cards.call_deferred()


# Gives each row its card's height. As in a fight's sidebar, every portrait
# narrows alike, by up to a line of text, when long names or classes would
# keep six members from fitting.
func fit_cards() -> void:
    _fit_pending = false
    if _cards.is_empty() or _cards.size() != item_count:
        return
    var frame := get_theme_stylebox("panel").get_minimum_size()
    # The scroll bar's room is always kept, so its coming changes no line.
    var width := maxf(1.0, size.x - frame.x - get_v_scroll_bar().get_combined_minimum_size().x )
    var room := size.y - frame.y
    var between := get_theme_constant("v_separation")
    var least: float = _cards[0].narrowest_height()
    var height := clampf(floorf(room / ROOM_FOR - between), least, CARD_HEIGHT)
    while _size_cards(width, height, between) > room:
        if height <= least:
            # The list scrolls however narrow the portraits are.
            _size_cards(width, maxf(least, _cards[0].compact_height()), between)
            break
        height = maxf(least, height - 2)
    for index in _cards.size():
        # An empty icon gives the native row its height.
        var row := Image.create_empty(1, ceili(_cards[index].size.y), false, Image.FORMAT_RGBA8)
        set_item_icon(index, ImageTexture.create_from_image(row))
        _heights[index] = _cards[index].custom_minimum_size.y
    force_update_list_size()
    _place_cards()
    queue_redraw()


# Returns the height of them all.
func _size_cards(width: float, height: float, between: float) -> float:
    var total := 0.0
    for card in _cards:
        card.size.x = width
        card.set_preferred_height(height)
        card.size.y = card.custom_minimum_size.y
        total += card.size.y + between
    return total


func _place_cards() -> void:
    if _cards.size() != item_count:
        return
    for index in _cards.size():
        _cards[index].position = get_item_rect(index).position - Vector2(0, get_v_scroll_bar().value)
        _cards[index].mark_selected(is_selected(index))


func _gui_input(event: InputEvent) -> void:
    if event is InputEventMouseMotion:
        _hover(get_item_at_position(event.position, true))


func _hover(row: int) -> void:
    var card := _cards[row] if row >= 0 and row < _cards.size() else null
    if card == _hovered:
        return
    if is_instance_valid(_hovered):
        _hovered.mark_hovered(false)
    _hovered = card
    if card:
        card.mark_hovered(true)


# Over a member, its hit points and conditions; past the last one, how to
# change the order.
func _get_tooltip(at_position: Vector2) -> String:
    var index := get_item_at_position(at_position, true)
    return _cards[index].get_tooltip(Vector2.ZERO) if index >= 0 and index < _cards.size() else tooltip_text


func _make_custom_tooltip(for_text: String) -> Object:
    if for_text == tooltip_text:
        return null
    return MemberTooltip.telling(func() -> String: return _get_tooltip(get_local_mouse_position()))


# While a member is dragged: the row the line marks (-1 for none), and whether
# the line runs below it rather than above.
func show_drop(row: int, below: bool) -> void:
    for index in _cards.size():
        _cards[index].mark_drop(0 if index != row else 1 if below else -1)


func _notification(what: int) -> void:
    if what == NOTIFICATION_DRAG_END:
        show_drop(-1, false)


func set_advancement(active: bool) -> void:
    theme_type_variation = &"LevelUpRoster" if active else &"ItemList"


# The list draws itself again when a row is selected.
func _draw() -> void:
    _place_cards()
