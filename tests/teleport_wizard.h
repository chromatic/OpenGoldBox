#ifndef OPENGOLD_TESTS_TELEPORT_WIZARD_H
#define OPENGOLD_TESTS_TELEPORT_WIZARD_H
#include "opengold/campaign_party.h"
#include "opengold/srd5.h"
#include <algorithm>
#include <memory>
#include <utility>

namespace opengold::test
{
// A level-13 Wizard with Teleport prepared.
inline Character teleport_wizard(std::unique_ptr<rules::RulesModule> rules_module)
{
    rules::CharacterDraft d;
    d.race = "human";
    d.gender = "female";
    d.character_class = "wizard";
    d.background = "sage";
    d.alignment = "neutral_good";
    d.name = "Tamsin";
    d.rolled = true;
    for (auto &r : d.rolls)
    {
        r = {{6, 5, 4, 1}, 3};
    }
    d.cantrips = std::vector<std::string>{"fire_bolt", "ray_of_frost", "chill_touch"};
    const std::vector<std::string> spells{"magic_missile"};
    d.spells = rules::SpellChoices{{{"spellbook:1", spells}}, spells, {}, {}};
    d.training = {{"class:wizard", {"medicine", "nature"}}};
    CampaignParty party(std::move(rules_module));
    const auto id = party.add_pc(Character(*srd5::character_rules(), d, {}));
    party.award_experience(120000, "wizard-xp");
    while (party.member(id).character.sheet().level < 13)
    {
        auto choice = party.default_advancement(id);
        if (party.member(id).character.sheet().level == 12)
        {
            (*choice.spell_learning)["spellbook:13"] = {"teleport", "finger_of_death"};
            if (std::find(choice.spells.begin(), choice.spells.end(), "teleport") ==
                choice.spells.end())
            {
                choice.spells.back() = "teleport";
            }
        }
        party.advance(id, choice);
    }
    return party.member(id).character;
}
} // namespace opengold::test
#endif
