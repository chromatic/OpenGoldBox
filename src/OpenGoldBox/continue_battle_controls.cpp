#include "continue_battle_controls.h"
#include "godot_nodes.h"
#include "localization.h"
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/window.hpp>

namespace presentation
{
void setup_continue_battle(godot::Node &root, const godot::Callable &fight_on,
                           const godot::Callable &end, const godot::Callable &input)
{
    using namespace godot;
    auto *w = attach_modal_dialog(root, "ContinueBattle");
    w->set_title(i18n::text(N_("Continue Battle")));
    w->connect("close_requested", end);
    w->connect("window_input", input);
    dialog_control<Label>(*w, "Text")
        ->set_text(i18n::text(N_(
            "No enemy is left standing. Continue the battle to tend the wounded, pick up what lies on the field or move, or end it now?")));
    auto *no = dialog_control<Button>(*w, "End");
    no->set_text(i18n::text(N_("End battle")));
    no->connect("pressed", end);
    auto *yes = dialog_control<Button>(*w, "Continue");
    yes->set_text(i18n::text(N_("Continue battle")));
    yes->connect("pressed", fight_on);
}
} // namespace presentation
