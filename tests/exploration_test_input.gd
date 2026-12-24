extends RefCounted

const MOVEMENT_KEYS := {
    &"Forward": KEY_UP,
    &"TurnAround": KEY_DOWN,
    &"Left": KEY_LEFT,
    &"Right": KEY_RIGHT,
}


static func move(viewport: Viewport, button_name: StringName) -> bool:
    if not MOVEMENT_KEYS.has(button_name):
        return false
    tap(viewport, MOVEMENT_KEYS[button_name])
    return true


static func tap(viewport: Viewport, keycode: Key) -> void:
    for pressed in [true, false]:
        var event := InputEventKey.new()
        event.keycode = keycode
        event.physical_keycode = keycode
        event.pressed = pressed
        viewport.push_input(event, true)
