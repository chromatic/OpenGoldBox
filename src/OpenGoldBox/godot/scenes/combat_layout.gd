extends Node

var base_tile := 0.0
var _board := Vector2i.ZERO
var _zoom := 1.0
var _page := Vector2.ZERO
var _resize_center := Vector2.ZERO
var _restore_pending := false
const CHOICES := [&"InitiativeChoice", &"OptionalEffect", &"NickAttack", &"AttackAlly", &"TemporaryHP", &"TacticalMind", &"ContinueBattle"]


func _ready() -> void:
    var battlefield := _scroll()
    var hbar := battlefield.get_h_scroll_bar()
    var vbar := battlefield.get_v_scroll_bar()
    var thickness := _view().get_theme_constant("combat_scrollbar_thickness", "OpenGoldMetrics")
    hbar.theme_type_variation = &"CombatHorizontalScrollBar"
    hbar.custom_minimum_size.y = thickness
    vbar.custom_minimum_size.x = thickness
    var log_view := _view().get_node("%Log") as RichTextLabel
    var log_frame := log_view.get_parent() as PanelContainer
    var fit_log := func() -> void:
        var font := log_view.get_theme_font("normal_font")
        var history_height := ceilf(font.get_height(log_view.get_theme_font_size("normal_font_size")) * 4)
        # Count the border within the history's height budget so it cannot push the battlefield up.
        var border_height := log_frame.get_theme_stylebox("panel").get_minimum_size().y
        log_view.custom_minimum_size.y = maxf(0.0, history_height - border_height)
    log_view.theme_changed.connect(fit_log)
    fit_log.call()
    var status := _view().get_node("LogStack/Content") as Control
    var commands := _view().get_node("CommandScroll/Rows") as Control
    for child: Node in _view().get_children():
        _watch_choice(child)
    _view().child_entered_tree.connect(_watch_choice)
    status.minimum_size_changed.connect(fit_decision_area, CONNECT_DEFERRED)
    commands.minimum_size_changed.connect(fit_decision_area, CONNECT_DEFERRED)
    _view().resized.connect(fit_decision_area, CONNECT_DEFERRED)
    battlefield.resized.connect(_resize, CONNECT_DEFERRED)
    fit_decision_area.call_deferred()
    get_window().size_changed.connect(_resize, CONNECT_DEFERRED)
    get_window().dpi_changed.connect(_resize, CONNECT_DEFERRED)
    _view().add_to_group("tactical_maps")
    _view().visibility_changed.connect(get_node("/root/DisplayLayout").update_aspect)
    tree_exited.connect(get_node("/root/DisplayLayout").update_aspect, CONNECT_DEFERRED)
    get_node("/root/DisplayLayout").update_aspect()


func _watch_choice(child: Node) -> void:
    var choice := child as Window
    if choice and choice.name in CHOICES:
        choice.visibility_changed.connect(_place_choice.bind(choice), CONNECT_DEFERRED)


func _place_choice(choice: Window) -> void:
    if not choice.visible:
        return
    var bounds := _view().get_viewport_rect()
    var pane := (_view().get_node("LogStack") as Control).get_global_rect()
    var window_size := Vector2(choice.size)
    var origin := pane.get_center() - window_size * 0.5
    choice.position = Vector2i(origin.clamp(bounds.position, bounds.end - window_size).round())


func _view() -> Control:
    return get_parent() as Control


func _scroll() -> ScrollContainer:
    return _view().get_node("BattlefieldScroll")


func _resize() -> void:
    if is_inside_tree() and _board != Vector2i.ZERO:
        apply_layout(_board, _zoom)


func fit_decision_area() -> void:
    var height := _view().size.y
    if height <= 0:
        return
    var log_stack := _view().get_node("LogStack") as ScrollContainer
    var command_scroll := _view().get_node("CommandScroll") as ScrollContainer
    var commands := command_scroll.get_node("Rows") as VBoxContainer
    var content := log_stack.get_node("Content") as Control
    var log_height := content.get_combined_minimum_size().y
    var command_height := 0.0
    for name in ["TurnCommands", "ActionChoices"]:
        var row := commands.get_node(name) as Control
        if row.visible:
            command_height += row.get_combined_minimum_size().y + commands.get_theme_constant("separation")
    # Reserve room to read the combat history, with more space for wrapped
    # prompts and commands when large text or a narrow window requires it.
    var command_share := clampf((command_height + 10) / height, 0.116851852, 0.25)
    var status_share := clampf(log_height / height, 0.22, minf(0.56, 0.79 - command_share))
    var status_top := 0.99 - status_share
    var map_bottom := status_top - command_share
    log_stack.anchor_top = status_top
    command_scroll.anchor_top = map_bottom
    command_scroll.anchor_bottom = status_top
    _scroll().anchor_bottom = map_bottom
    for name in CHOICES:
        var choice := _view().get_node_or_null(NodePath(name)) as Window
        if choice and choice.visible:
            _place_choice.call_deferred(choice)


func apply_layout(board: Vector2i, zoom: float) -> void:
    var scroll := _scroll()
    var previous_tile := base_tile * _zoom
    var reference: Rect2 = scroll.get_meta("layout_reference")
    var physical_scale := _view().get_viewport().get_stretch_transform().get_scale().x
    var density := maxf(1, DisplayServer.screen_get_scale(get_window().current_screen))
    base_tile = maxf(reference.size.x / board.x, reference.size.y / board.y) * density / physical_scale
    var tile := base_tile * zoom
    var canvas: Control = scroll.get_node("Canvas")
    canvas.custom_minimum_size = Vector2(board) * tile
    if board != _board or zoom != _zoom:
        _restore_pending = false
    elif not _restore_pending and previous_tile > 0 and (
        _page != scroll.size or not is_equal_approx(tile, previous_tile)):
        # Scroll offsets still belong to the last settled layout. Capture them
        # once, then restore against the final tile and page after layout.
        var offset := Vector2(scroll.scroll_horizontal, scroll.scroll_vertical)
        _resize_center = (offset + 0.5 * _page) / previous_tile
        _restore_pending = true
        _restore_center.call_deferred()
    _page = scroll.size
    _board = board
    _zoom = zoom
    canvas.queue_redraw()


func _restore_center() -> void:
    if not _restore_pending: return
    _restore_pending = false
    var scroll := _scroll()
    var position := _resize_center * cell_pixels(_zoom) - 0.5 * scroll.size
    scroll.scroll_horizontal = roundi(position.x)
    scroll.scroll_vertical = roundi(position.y)
    # The offsets now belong to this page. A stale page would make the next
    # layout pass capture the center again from offsets that are already right.
    _page = scroll.size


func center_on(cell: Vector2i, zoom: float) -> void:
    _restore_pending = false
    var scroll := _scroll()
    var position := canvas_center_of(cell, zoom) - 0.5 * scroll.size
    scroll.scroll_horizontal = roundi(position.x)
    scroll.scroll_vertical = roundi(position.y)

func frame_formations(everyone: Rect2, party: Rect2, zoom: float) -> void:
    _restore_pending = false
    var scroll := _scroll()
    var page := Vector2(scroll.get_h_scroll_bar().page, scroll.get_v_scroll_bar().page)
    if page.x <= 0 or page.y <= 0:
        page = scroll.size
    var tile := cell_pixels(zoom)
    var fits := everyone.size.x * tile <= page.x and everyone.size.y * tile <= page.y
    var position := (everyone if fits else party).get_center() * tile - page * 0.5
    scroll.scroll_horizontal = roundi(position.x)
    scroll.scroll_vertical = roundi(position.y)


func cell_pixels(zoom: float) -> float:
    return base_tile * zoom


func cell_at_canvas(point: Vector2, zoom: float) -> Vector2i:
    return Vector2i((point / cell_pixels(zoom)).floor())


func canvas_center_of(cell: Vector2i, zoom: float) -> Vector2:
    return (Vector2(cell) + Vector2(0.5, 0.5)) * cell_pixels(zoom)


func is_on_scrollbar(pointer: Vector2) -> bool:
    for child in _scroll().get_children(true):
        if child is ScrollBar and child.visible:
            var local: Vector2 = child.get_global_transform_with_canvas().affine_inverse() * pointer
            if Rect2(Vector2.ZERO, child.size).has_point(local):
                return true
    return false


func pan_by(delta: Vector2) -> void:
    _restore_pending = false
    var scroll := _scroll()
    scroll.scroll_horizontal -= int(delta.x)
    scroll.scroll_vertical -= int(delta.y)


func place_hover(local: Vector2) -> void:
    var view := _view()
    var panel: PanelContainer = view.get_node("HoverInfo")
    var offset := Vector2(view.get_theme_constant("combat_hover_offset_x", "OpenGoldMetrics"),
        view.get_theme_constant("combat_hover_offset_y", "OpenGoldMetrics"))
    panel.position = (local + offset).clamp(Vector2.ZERO, (view.size - panel.size).max(Vector2.ZERO))
