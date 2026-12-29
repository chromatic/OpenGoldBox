extends PanelContainer

var _actions: Array[Button] = []


func _ready() -> void:
    for row in [%OriginalActions, %Buttons]:
        for child in row.get_children():
            if child is Button:
                _actions.append(child)
                child.minimum_size_changed.connect(_fit_actions, CONNECT_DEFERRED)
    theme_changed.connect(_fit_actions, CONNECT_DEFERRED)
    _fit_actions()


func _fit_actions() -> void:
    var shared := Vector2(get_theme_constant("inventory_action_width", "OpenGoldMetrics"),
        get_theme_constant("inventory_action_height", "OpenGoldMetrics"))
    for action in _actions:
        shared = shared.max(action.get_minimum_size())
    for action in _actions:
        action.custom_minimum_size = shared
