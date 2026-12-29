extends Node

# Keep navigation at the bottom of the left margin. At large text sizes,
# scroll the step list independently of the form and the navigation buttons.
const LEFT := 24.0
const WIDTH := 230.0
const GAP := 8.0

var _queued := false


func _ready() -> void:
    var view := get_parent() as Control
    for path in ["PlainSteps", "StepList", "Party", "Restart", "FooterScroll", "Back", "Next", "AddParty", "AddPool", "ReviewActions"]:
        var control: Control = view.get_node(path)
        control.minimum_size_changed.connect(request_layout)
        control.visibility_changed.connect(request_layout)
    view.get_node("FooterScroll/Footer").minimum_size_changed.connect(request_layout)
    view.get_node("PlainSteps/Steps").minimum_size_changed.connect(request_layout)
    view.get_node("PlainSteps").get_v_scroll_bar().focus_mode = Control.FOCUS_ALL
    view.get_node("StepList").get_v_scroll_bar().focus_mode = Control.FOCUS_ALL
    view.get_node("FooterScroll").get_v_scroll_bar().focus_mode = Control.FOCUS_ALL
    view.resized.connect(request_layout)


func request_layout() -> void:
    if not _queued:
        _queued = true
        apply_layout.call_deferred()


func apply_layout() -> void:
    _queued = false
    if not is_inside_tree():
        return
    var display := get_node_or_null("/root/DisplayLayout")
    if display == null:
        return
    var view := get_parent() as Control
    var back: Button = view.get_node("Back")
    var forward: Button = view.get_node("Next")
    if not forward.visible:
        forward = view.get_node("AddParty")
    var form := view.get_node("LargeTextForm")
    var plain_steps: ScrollContainer = view.get_node("PlainSteps")
    var width := WIDTH
    if plain_steps.visible and form.handles_layout() and display.percent > 100:
        # Leave room beside the plain list for Buck Rogers' four-column roll table.
        width = 304.0
    elif not plain_steps.visible and form.handles_layout():
        width = _width_for_words(view, 420.0 if display.percent > 100 else WIDTH)
    var inset := LEFT + width + 14.0
    if form.left_inset != inset:
        form.left_inset = inset
        form.request_layout()
    var half := (width - GAP) / 2
    var side_by_side := forward.visible and _caption_width(back) <= half and _caption_width(forward) <= half
    var button_width := half if side_by_side else width
    var navigation_height := _button_height(back, button_width)
    if forward.visible:
        navigation_height = maxf(navigation_height, _button_height(forward, button_width))
    var bottom := view.size.y - LEFT
    var pool: Button = view.get_node("AddPool")
    if pool.visible:
        var pool_height := _button_height(pool, width)
        _place(pool, LEFT, bottom - pool_height, width, pool_height)
        bottom -= pool_height + GAP
    var nav_top := bottom - navigation_height
    if side_by_side:
        _place(forward, LEFT + half + GAP, nav_top, half, navigation_height)
    elif forward.visible:
        _place(forward, LEFT, nav_top, width, navigation_height)
        nav_top -= navigation_height + GAP
    _place(back, LEFT, nav_top, button_width, navigation_height)
    var review: Control = view.get_node("ReviewActions")
    if review.visible:
        var height := review.get_combined_minimum_size().y
        nav_top -= height + GAP
        _place(review, LEFT, nav_top, width, height)

    var footer: ScrollContainer = view.get_node("FooterScroll")
    var footer_text: Label = footer.get_node("Footer")
    var font_size := footer_text.get_theme_font_size("font_size")
    var description_height := footer_text.get_theme_font("font").get_multiline_string_size(
        footer_text.text, HORIZONTAL_ALIGNMENT_LEFT, width, font_size).y
    var footer_height := minf(ceilf(maxf(description_height, footer_text.get_minimum_size().y)), view.size.y * 0.16)
    var actions: Array[Button] = [view.get_node("Party"), view.get_node("Restart")]
    var remaining := nav_top - LEFT - GAP - footer_height - GAP
    for action in actions:
        if action.visible:
            remaining -= _button_height(action, width) + GAP
    var y := LEFT
    var steps: Control = view.get_node("StepList")
    if steps.visible:
        var height := minf(maxf(0, remaining), steps.content_height())
        _place(steps, LEFT, y, width, height)
        y += height + GAP
    elif plain_steps.visible:
        var height := minf(maxf(0, remaining), plain_steps.get_node("Steps").get_minimum_size().y)
        _place(plain_steps, LEFT, y, width, height)
        y += height + GAP
    for action in actions:
        if action.visible:
            _place(action, LEFT, y, width, _button_height(action, width))
            y += action.size.y + GAP
    _place(footer, LEFT, y, width, footer_height)


# The column widens until no step's name or button's caption breaks inside a
# word, up to 36% of the window.
func _width_for_words(view: Control, least: float) -> float:
    var width := maxf(least, view.get_node("StepList").narrowest_width())
    for path in ["Back", "Next", "AddParty", "AddPool", "Party", "Restart"]:
        var button: Button = view.get_node(path)
        if button.visible:
            for word in button.text.split(" ", false):
                width = maxf(width, ceilf(_text_width(button, word)))
    return minf(width, view.size.x * 0.36)


func _caption_width(button: Button) -> float:
    return _text_width(button, button.text)


# One line of this text on the button, with the room its widest style takes.
func _text_width(button: Button, text: String) -> float:
    var font := button.get_theme_font("font")
    var font_size := button.get_theme_font_size("font_size")
    var margins := 0.0
    for state in ["normal", "hover", "pressed", "disabled"]:
        margins = maxf(margins, button.get_theme_stylebox(state).get_minimum_size().x)
    return font.get_string_size(text, HORIZONTAL_ALIGNMENT_LEFT, -1, font_size).x + margins


func _button_height(button: Button, width: float) -> float:
    button.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
    var style := button.get_theme_stylebox("normal").get_minimum_size()
    var font := button.get_theme_font("font")
    var font_size := button.get_theme_font_size("font_size")
    var text_height := font.get_multiline_string_size(button.text, HORIZONTAL_ALIGNMENT_LEFT,
        width - style.x, font_size, -1,
        TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_ADAPTIVE).y
    return maxf(38.0, ceilf(text_height + style.y))


func _height(control: Control) -> float:
    return maxf(36.0, control.get_combined_minimum_size().y)


func _place(control: Control, x: float, y: float, width: float, height: float) -> void:
    if control.anchor_right != 0.0 or control.anchor_bottom != 0.0:
        control.set_anchors_and_offsets_preset(Control.PRESET_TOP_LEFT)
    control.position = Vector2(x, y)
    control.size = Vector2(width, height)
