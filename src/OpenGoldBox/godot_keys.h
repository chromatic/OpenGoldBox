#ifndef OPENGOLDBOX_GODOT_KEYS_H
#define OPENGOLDBOX_GODOT_KEYS_H

#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/viewport.hpp>

namespace presentation
{
// True for the first press of `keycode`, not a held key's repeats and not its
// release: what a dialog's Escape handler answers to.
[[nodiscard]] inline bool key_pressed(const godot::Ref<godot::InputEvent> &event,
                                      godot::Key keycode)
{
    const godot::Ref<godot::InputEventKey> key = event;
    return key.is_valid() && key->is_pressed() && !key->is_echo() && key->get_keycode() == keycode;
}

// A press or release of `keycode`, for the checks that play as a player does.
[[nodiscard]] inline godot::Ref<godot::InputEventKey> key_event(godot::Key keycode, bool pressed)
{
    godot::Ref<godot::InputEventKey> event;
    event.instantiate();
    event->set_keycode(keycode);
    event->set_pressed(pressed);
    return event;
}

inline void tap_key(godot::Viewport &viewport, godot::Key keycode)
{
    viewport.push_input(key_event(keycode, true), true);
    viewport.push_input(key_event(keycode, false), true);
}

[[nodiscard]] inline bool escape_pressed(const godot::Ref<godot::InputEvent> &event)
{
    return key_pressed(event, godot::KEY_ESCAPE);
}
} // namespace presentation
#endif
