extends MarginContainer

# Services keep their item list beside the live dialogue. A scripted decision
# borrows the same choice list and button inside its own modal.
@export var height := 232.0
@export var shop_height := 312.0

const INSET := 14.0
const CHOICE_MARGIN := 24.0

var _reading := false
var _shopping := false
var _choosing := false
var _reading_height_limit := INF

@onready var _dialogue: RichTextLabel = %Dialogue
@onready var _choices: ItemList = %Choices
@onready var _continue: Button = %Continue
@onready var _modal: Window = %ChoiceModal
@onready var _contents: VBoxContainer = %ChoiceContents
@onready var _prompt: RichTextLabel = %ChoicePassage
@onready var _keep_list_here: Control = %DialogueBottom
@onready var _keep_button_here: Control = _continue.get_parent()
@onready var _continue_position := _continue.get_index()


func _ready() -> void:
    theme_changed.connect(_fit_text)
    resized.connect(_fit_modal, CONNECT_DEFERRED)
    visibility_changed.connect(_fit_modal, CONNECT_DEFERRED)
    _modal.window_input.connect(_modal_input)
    _fit_text()


func show_mode(mode: String) -> void:
    var shopping := mode == "shopping"
    for control: Control in [%Heading, _dialogue]:
        control.size_flags_vertical = SIZE_FILL if shopping else SIZE_EXPAND_FILL
    for control: Control in [_keep_list_here, _choices]:
        control.size_flags_vertical = SIZE_EXPAND_FILL if shopping else SIZE_FILL
    var choosing := mode == "multiple"
    if choosing != _choosing:
        _choosing = choosing
        if choosing:
            _choices.reparent(_contents, false)
            _continue.reparent(_contents, false)
        else:
            _modal.hide()
            _choices.reparent(_keep_list_here, false)
            _keep_list_here.move_child(_choices, 0)
            _continue.reparent(_keep_button_here, false)
            _keep_button_here.move_child(_continue, _continue_position)
            _choices.custom_minimum_size.y = 0
    _fit_text()
    _fit_modal.call_deferred()


func _fit_text() -> void:
    var font := _dialogue.get_theme_font("normal_font")
    var line_height := font.get_height(_dialogue.get_theme_font_size("normal_font_size"))
    _dialogue.custom_minimum_size.y = maxf(36 if _shopping else 0, ceilf(line_height) + 4)
    _fit_height()


func fit_shop(shopping: bool) -> void:
    _shopping = shopping
    _fit_height()


func read_passage(reading: bool) -> void:
    _reading = reading
    _dialogue.focus_mode = FOCUS_ALL
    _fit_height()
    _fit_modal.call_deferred()


func limit_reading_height(limit: float) -> void:
    if not is_equal_approx(_reading_height_limit, limit):
        _reading_height_limit = limit
        if _reading:
            _fit_height()


func _fit_height() -> void:
    var preferred := shop_height if _shopping else height
    if _reading and not (_shopping or _choosing):
        var rows: Control = $DialogueRows
        var surrounding := rows.get_combined_minimum_size().y - _dialogue.get_combined_minimum_size().y
        surrounding += get_theme_constant("margin_top") + get_theme_constant("margin_bottom")
        var font := _dialogue.get_theme_font("normal_font")
        var current := str(_dialogue.call("current_passage"))
        var text_size := _dialogue.get_theme_font_size("normal_font_size")
        var text_height := font.get_multiline_string_size(current, HORIZONTAL_ALIGNMENT_LEFT,
            maxf(1, _dialogue.size.x), text_size, -1,
            TextServer.BREAK_MANDATORY | TextServer.BREAK_WORD_BOUND | TextServer.BREAK_ADAPTIVE).y
        var ceiling := minf(get_viewport_rect().size.y * 0.55, _reading_height_limit)
        preferred = maxf(preferred, minf(surrounding + text_height + 4, ceiling))
    custom_minimum_size.y = ceilf(preferred)


func show_passage(passage: String) -> void:
    _dialogue.call("show_passage", passage)
    if _choosing:
        _prompt.text = passage


func _fit_modal() -> void:
    if not _choosing or not is_visible_in_tree() or not _choices.visible or _choices.item_count == 0:
        _modal.hide()
        return
    var pane := get_global_rect()
    var viewport := get_viewport_rect()
    var maximum := viewport.size - Vector2.ONE * CHOICE_MARGIN
    var width := clampf(pane.size.x * 0.76, minf(300, maximum.x), maximum.x)
    var inner_width := width - INSET * 2
    var font_size := _choices.get_theme_font_size("font_size")
    var line := _choices.get_theme_font("font").get_height(font_size)
    var available := maximum.y * 0.65
    _prompt.size.x = inner_width
    _prompt.visible = not _prompt.text.is_empty()
    _prompt.custom_minimum_size.y = minf(ceilf(_prompt.get_content_height()) + 4, available * 0.42)
    _choices.force_update_list_size()
    var first := _choices.get_item_rect(0)
    var last := _choices.get_item_rect(mini(_choices.item_count, 5) - 1)
    var frame := _choices.get_theme_stylebox("panel").get_minimum_size().y
    _choices.custom_minimum_size.y = minf(ceilf(maxf(line, last.end.y - first.position.y) + frame) + 2,
        available * 0.42)
    var popup_size := Vector2(width, _contents.get_combined_minimum_size().y + INSET * 2)
    _modal.size = Vector2i(popup_size.ceil())
    var origin := pane.get_center() - popup_size * 0.5
    origin = origin.clamp(viewport.position + Vector2.ONE * 2, viewport.end - popup_size - Vector2.ONE * 2)
    _modal.position = Vector2i(origin.round())
    if not _modal.visible:
        _modal.popup()
        _choices.grab_focus()


func _modal_input(event: InputEvent) -> void:
    if event.is_action_pressed("ui_accept") and _choices.has_focus() and not _continue.disabled:
        _modal.set_input_as_handled()
        _continue.pressed.emit()
