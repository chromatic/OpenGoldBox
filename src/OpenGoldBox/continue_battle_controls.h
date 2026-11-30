#ifndef OPENGOLDBOX_CONTINUE_BATTLE_CONTROLS_H
#define OPENGOLDBOX_CONTINUE_BATTLE_CONTROLS_H
#include <godot_cpp/variant/callable.hpp>

namespace godot
{
class Node;
}

namespace presentation
{
// The original's "Continue Battle" question, asked when a round ends with no
// enemy left standing: continue and the party fights on (to bandage, pick up
// or move), end and the fight is won.
void setup_continue_battle(godot::Node &root, const godot::Callable &fight_on,
                           const godot::Callable &end, const godot::Callable &input);
} // namespace presentation
#endif
