extends PanelContainer

# The one tooltip over a character's portrait and card: hit points, then each
# condition and effect at work on the character (presentation::member_vitals).
# A control returns it from _make_custom_tooltip, naming where its words come
# from, and it follows them while it stands.
var _source: Callable
var _label := Label.new()


static func telling(source: Callable) -> PanelContainer:
    var tooltip: PanelContainer = load("res://scenes/member_tooltip.gd").new()
    tooltip._source = source
    tooltip._label.text = source.call()
    return tooltip


func _init() -> void:
    theme_type_variation = &"MemberTooltip"
    # The words are translated already, and a name in them is the player's own.
    _label.auto_translate_mode = Node.AUTO_TRANSLATE_MODE_DISABLED
    add_child(_label)


# Godot draws its own tooltip panel behind this one, which would darken it.
func _enter_tree() -> void:
    var popup := get_parent() as PopupPanel
    if popup:
        popup.add_theme_stylebox_override("panel", StyleBoxEmpty.new())


func _process(_delta: float) -> void:
    var words: String = _source.call() if _source.is_valid() else ""
    if words != _label.text and not words.is_empty():
        _label.text = words
        var popup := get_parent() as PopupPanel
        if popup:
            popup.reset_size()
