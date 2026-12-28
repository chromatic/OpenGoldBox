#include "party_card.h"
#include "character_sheet_model.h"
#include "character_sheet_text.h"
#include "class_text.h"
#include "godot_text.h"
#include "localization.h"
#include "status_effect_text.h"
#include <godot_cpp/variant/packed_string_array.hpp>
#include <vector>

using namespace godot;
using namespace opengold;

namespace
{
using presentation::gs;

struct Vitals
{
    int hit_points{}, maximum{}, armor_class{};
    rules::TemporaryHitPoints temporary;
    std::vector<rules::Message> conditions;
    std::vector<rules::StatusEffectView> effects;
};

Vitals vitals_of(const CampaignParty &party, const PartyMember &member,
                 const rules::CombatantView *combatant)
{
    using presentation::character_sheet::vital_conditions;
    if (!combatant)
    {
        return {member.vitals.hit_points,
                party.hit_point_maximum(member.id),
                party.profile(member.id).armor_class,
                {},
                vital_conditions(member.vitals),
                party.status_effects(member.id)};
    }
    auto conditions = vital_conditions({.hit_points = combatant->hit_points,
                                        .dead = combatant->dead,
                                        .resources = {},
                                        .description = combatant->persistent.description});
    conditions.insert(conditions.end(), combatant->conditions.begin(), combatant->conditions.end());
    return {combatant->hit_points,   combatant->max_hit_points, combatant->armor_class,
            combatant->temporary_hp, std::move(conditions),     combatant->status_effects};
}

// The portrait's tooltip: exact hit points, then each condition and effect
// once. A fight can list an effect among the conditions too; the effect's own
// line also tells its source and the time left.
String vitals_text(const Vitals &vitals)
{
    PackedStringArray lines{i18n::format(
        "HP {current} / {maximum}", {{"current", vitals.hit_points}, {"maximum", vitals.maximum}})};
    if (vitals.temporary.amount)
    {
        lines.push_back(i18n::format("Temp HP {amount}", {{"amount", vitals.temporary.amount}}));
    }
    PackedStringArray effect_names;
    for (const auto &effect : vitals.effects)
    {
        effect_names.push_back(i18n::render(effect.name));
    }
    for (const auto &condition : vitals.conditions)
    {
        const auto name = i18n::render(condition);
        if (!name.is_empty() && !effect_names.has(name) && !lines.has(name))
        {
            lines.push_back(name);
        }
    }
    for (const auto &effect : vitals.effects)
    {
        const auto line = presentation::status_effect_text(effect, false);
        if (!lines.has(line))
        {
            lines.push_back(line);
        }
    }
    return String("\n").join(lines);
}
} // namespace

namespace presentation
{
Dictionary party_card(const CampaignParty &party, MemberId id, const Ref<Texture2D> &portrait,
                      const rules::CombatantView *combatant)
{
    const auto &member = party.member(id);
    const auto &sheet = member.character.sheet();
    const auto vitals = vitals_of(party, member, combatant);
    const auto gear = party_gear(party, member, combatant);
    const auto weapon = i18n::format(N_("Weapon: {weapon}"), {{"weapon", gear.weapons}});

    Dictionary card;
    card["name"] = gs(sheet.name);
    card["portrait"] = portrait;
    card["armor_class"] = i18n::format("AC {ac}", {{"ac", vitals.armor_class}});
    card["hp"] = vitals.hit_points;
    card["maximum"] = vitals.maximum;
    card["identity"] = i18n::text(sheet.race) + "   " + i18n::class_summary(sheet, true);
    card["gear"] =
        weapon + String("\n") + i18n::format(N_("Armor: {armor}"), {{"armor", gear.compact_armor}});
    card["vitals"] = vitals_text(vitals);
    card["details"] = String("\n").join(
        PackedStringArray{card["name"], card["identity"], card["armor_class"], weapon,
                          i18n::format(N_("Armor: {armor}"), {{"armor", gear.armor}})});
    return card;
}
} // namespace presentation
