#include "opengold/town_service_host.h"
#include "host_services.h"

#include <utility>

namespace opengold::por
{
using namespace host_services;

void TownServiceHost::show_host_menu(std::vector<Message> dialogue, std::vector<Message> choices)
{
    auto &shown = screen();
    shown.dialogue = english(dialogue);
    shown.host_dialogue = std::move(dialogue);
    shown.choices.clear();
    for (const auto &choice : choices)
    {
        shown.choices.push_back(english(choice));
    }
    shown.host_choices = std::move(choices);
    shown.diagnostic.clear();
    shown.phase = TourPhase::awaiting_continue;
    shown.continue_ticket = new_ticket();
    ++shown.revision;
}
} // namespace opengold::por
