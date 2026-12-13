#include "character_creation_view.h"
#include "character_text.h"
#include "game_lifecycle.h"
#include "godot_nodes.h"
#include "godot_text.h"
#include "monster_ability_options.h"
#include "opengold/original.h"
#include "opengold/original_rules.h"
#include <godot_cpp/classes/label.hpp>
#include <algorithm>
#include <numeric>

using namespace godot;
using namespace opengold;
using namespace opengold::rules;
using presentation::required_node;

namespace
{
using i18n::text;

String number(int value)
{
    return String::num_int64(value);
}

String delta(int value)
{
    return (value > 0 ? String("+") : String()) + number(value);
}

void original_effects(Dictionary &data, const CharacterSheet &sheet,
                      const CharacterCreator &creator)
{
    using namespace opengold::original;
    const auto &o = *sheet.original;
    const auto game = game_of(sheet.identity);
    const auto strength = sheet.scores[Ability::strength], dex = sheet.scores[Ability::dexterity];
    const auto percentile = o.exceptional_strength;
    const auto race = static_cast<Race>(o.race);
    data["effects"] = Array::make(
        Array::make(0, text(N_("Melee attack roll")),
                    delta(strength_to_hit_bonus(strength, percentile))),
        Array::make(0, text(N_("Melee damage")),
                    delta(strength_damage_bonus(strength, percentile))),
        Array::make(1, text(N_("Missile attack roll")), delta(dexterity_missile_bonus(dex))),
        Array::make(1, text(N_("Armor Class (lower is better)")),
                    delta(-dexterity_armor_class_bonus(dex))),
        Array::make(1, text(N_("Initiative")), delta(dexterity_missile_bonus(dex))),
        Array::make(2, text(N_("Hit point bonus")), delta(sheet.hit_points - o.rolled_hit_points)));

    Array comparisons;
    const auto preview = [&](const String &label, const CharacterSheet &result, int left)
    {
        const int score = result.scores[Ability::strength],
                  exceptional = result.original->exceptional_strength;
        comparisons.push_back(Array::make(label, number(std::abs(left)),
                                          i18n::original_score(result, Ability::strength),
                                          delta(strength_to_hit_bonus(score, exceptional)),
                                          delta(strength_damage_bonus(score, exceptional))));
    };
    const auto projected = [&](ModifyStep direction) -> std::optional<CharacterSheet>
    {
        if (const auto next = creator.preview_point(Ability::strength, direction))
            return creator.rules().evaluate(*next, NameRequirement::optional);
        return std::nullopt;
    };
    const auto higher = strength == 18 ? projected(ModifyStep::raise) : std::nullopt;
    if (percentile || (higher && higher->original->exceptional_strength))
    {
        data["compare_header"] = Array::make(
            text(N_("Exceptional Strength")),
            text(creator.point_budget() < 0 ? N_("Points to deduct") : N_("Points left")),
            text(N_("Strength")), text(N_("Melee attack roll")), text(N_("Melee damage")));
        if (higher)
            preview(text(N_("After spending 1 point")), *higher, creator.points_left() - 1);
        preview(text(N_("Current")), sheet, creator.points_left());
        if (const auto lower = projected(ModifyStep::lower))
            preview(text(creator.point_budget() < 0 ? N_("After deducting 1 point")
                                                    : N_("After reclaiming 1 point")),
                    *lower, creator.points_left() + 1);
        data["note"] =
            creator.point_budget() < 0
                ? text(N_(
                      "Each point removes up to 20 percentile ranks. Strength counts as 18 in the attribute total."))
                : text(N_(
                      "Each point raises the percentile by up to 20. Strength counts as 18 in the attribute total."));
    }
    data["compare"] = comparisons;
    const int thief = level_in(o.class_levels, ClassSlot::thief);
    if (thief)
    {
        const auto base = thief_skills(Race::human, thief, 15, game);
        const auto racial = thief_skills(race, thief, 15, game);
        static constexpr std::array names{N_("Pick pockets"), N_("Open locks"),
                                          N_("Find and remove traps"), N_("Move silently"),
                                          N_("Hide in shadows")};
        Array skills;
        for (std::size_t i = 0; i < names.size(); ++i)
            skills.push_back(
                Array::make(text(names[i]), number(base[i]) + "%", delta(racial[i] - base[i]),
                            delta(o.thief_skills[i] - racial[i]), number(o.thief_skills[i]) + "%"));
        data["skill_header"] =
            Array::make(text(N_("Thief skills")), text(N_("Base")), text(sheet.race),
                        text(N_("Dexterity")) + " " + number(dex), text(N_("Total")));
        data["skills"] = skills;
    }
}
} // namespace

void CharacterCreationView::adjust_attribute(std::int64_t index, bool raise)
{
    if (index < 0 || index >= 6 || !required_node<Control>(*this, "Attributes").is_visible() ||
        party_open_)
        return;
    perform(
        [&]
        {
            creator_->adjust_point(static_cast<Ability>(index),
                                   raise ? ModifyStep::raise : ModifyStep::lower);
        });
}

void CharacterCreationView::show_attributes(const CharacterSheet *sheet)
{
    const bool original = rolls_in_place();
    const auto &creator = *creator_;
    Dictionary data;
    data["original"] = original;
    data["title"] = text(game_title(application_settings(*this).chosen_game()));
    data["rules"] = (original ? text(N_("Original rules")) : String("SRD")) + String::utf8(" · ") +
                    text(i18n::ability_from_names[static_cast<std::size_t>(creation_difficulty_)]);
    data["steps"] = required_node<Label>(*this, "Steps").get_text();
    data["name"] = presentation::gs(creator.draft().name);
    data["identity"] = String();
    data["deduct"] = creator.point_budget() < 0;
    data["hp"] = String();
    data["header"] =
        Array::make(text(N_("Attribute")), text(original ? N_("Rolled") : N_("Assigned")),
                    text(N_("Points")), text(N_("Final score")));
    data["effect_header"] =
        Array::make(text(N_("Source")), text(original ? N_("Combat effect") : N_("Background")),
                    text(N_("Modifier")));
    data["total_label"] = text(N_("Attribute total"));
    data["hp_label"] = text(N_("Hit points"));
    data["total"] = String::utf8("—");
    data["remaining"] = String::utf8("—");
    data["complete"] = creator.allocation_complete();
    data["rolled"] = sheet != nullptr;
    data["prompt"] = String();
    data["effects"] = Array();
    data["compare"] = Array();
    data["skills"] = Array();
    data["raise"] = text(N_("Spend 1 point"));
    data["lower"] = text(N_("Reclaim 1 point"));
    data["roll"] = text(sheet ? N_("Roll again") : N_("Roll"));
    const int left = creator.points_left();
    data["budget_label"] = text(left < 0 || creator.point_budget() < 0 ? N_("Points to deduct")
                                                                       : N_("Points to spend"));
    std::optional<CharacterSheet> before;
    if (sheet)
    {
        before = creator.rules().evaluate(creator.unadjusted_roll(), NameRequirement::optional);
        data["total"] = number(std::accumulate(sheet->scores.begin(), sheet->scores.end(), 0));
        data["remaining"] = creator.point_budget() > 0 && left <= creator.point_budget()
                                ? i18n::format("{left} of {budget}",
                                               {{"left", left}, {"budget", creator.point_budget()}})
                                : number(std::abs(left));
        data["identity"] = text(sheet->race) + String::utf8(" · ") + text(sheet->gender);
        if (creator.point_budget() < 0)
            data["lower"] = text(N_("Deduct 1 point"));
        if (!creator.allocation_complete())
            data["prompt"] = text(left < 0 ? N_("Deduct the remaining points to continue.")
                                           : N_("Spend the remaining points to continue."));
        if (original)
        {
            String levels;
            for (const int level : sheet->original->class_levels)
                if (level > 0)
                    levels += (levels.is_empty() ? String() : String("/")) + number(level);
            data["identity"] = text(sheet->race) + String::utf8(" · ") + text(sheet->gender) +
                               String::utf8(" · ") + text(sheet->character_class) + " " + levels;
            data["hp"] = number(sheet->hit_points);
            original_effects(data, *sheet, creator);
        }
        else
        {
            Array effects;
            for (const auto a : all_abilities)
                effects.push_back(Array::make(
                    static_cast<int>(a), text(sheet->background) + " " + delta(sheet->bonuses[a]),
                    delta(sheet->modifiers[a])));
            data["effects"] = effects;
        }
    }
    Array rows;
    for (const auto a : all_abilities)
    {
        const auto idx = ability_index(a);
        const auto value = sheet ? i18n::original_score(*sheet, a) : String::utf8("—");
        const auto raw = before ? i18n::original_score(*before, a) : String::utf8("—");
        rows.push_back(Array::make(text(i18n::ability_names[idx]), raw, delta(creator.points_on(a)),
                                   value, creator.preview_point(a, ModifyStep::raise).has_value(),
                                   creator.preview_point(a, ModifyStep::lower).has_value()));
    }
    data["rows"] = rows;
    required_node<Control>(*this, "Attributes").call("present", data);
}
