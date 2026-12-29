#include "ally_attack_controls.h"
#include "godot_nodes.h"
#include "localization.h"
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/window.hpp>

namespace presentation
{
void setup_ally_attack(godot::Node &root, const godot::Callable &attack,
                       const godot::Callable &spare, const godot::Callable &input)
{
    using namespace godot;
    auto *w = attach_modal_dialog(root, "AttackAlly");
    w->set_title(i18n::text(N_("Attack Ally")));
    w->connect("close_requested", spare);
    w->connect("window_input", input);
    dialog_control<Label>(*w, "Text");
    dialog_button(*w, "Spare", i18n::text(N_("Cancel")), spare);
    dialog_button(*w, "Attack", i18n::text(N_("Attack")), attack);
}
} // namespace presentation
