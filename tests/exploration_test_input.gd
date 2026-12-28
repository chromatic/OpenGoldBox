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


# Whether a monster close-up waits for a key before its fight.
static func close_up_waits(town: Control) -> bool:
    return town != null and town.is_visible_in_tree() and town.tour_visuals().get("fight_waits", false)


# Presses a key when a close-up waits for one, as the player does to start the
# fight. True when it did.
static func end_close_up(viewport: Viewport, town: Control) -> bool:
    if not close_up_waits(town):
        return false
    tap(viewport, KEY_SPACE)
    return true
