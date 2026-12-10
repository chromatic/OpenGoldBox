extends Node

var base_tile := 0.0
var _board := Vector2i.ZERO
var _zoom := 1.0
var _page := Vector2.ZERO
var _resize_center := Vector2.ZERO
var _restore_pending := false


func _ready() -> void:
    var log_view := _view().get_node("%Log") as RichTextLabel
    var fit_log := func() -> void:
        var font := log_view.get_theme_font("normal_font")
        log_view.custom_minimum_size.y = ceilf(font.get_height(log_view.get_theme_font_size("normal_font_size")) * 2)
    log_view.theme_changed.connect(fit_log)
    fit_log.call()
    get_window().size_changed.connect(_resize, CONNECT_DEFERRED)
    get_window().dpi_changed.connect(_resize, CONNECT_DEFERRED)
    _view().add_to_group("tactical_maps")
    _view().visibility_changed.connect(get_node("/root/DisplayLayout").update_aspect)
    tree_exited.connect(get_node("/root/DisplayLayout").update_aspect, CONNECT_DEFERRED)
    get_node("/root/DisplayLayout").update_aspect()


func _view() -> Control:
    return get_parent() as Control


func _scroll() -> ScrollContainer:
    return _view().get_node("BattlefieldScroll")


func _resize() -> void:
    if is_inside_tree() and _board != Vector2i.ZERO:
        apply_layout(_board, _zoom)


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


func center_on(cell: Vector2i, zoom: float) -> void:
    _restore_pending = false
    var scroll := _scroll()
    var position := canvas_center_of(cell, zoom) - 0.5 * scroll.size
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
