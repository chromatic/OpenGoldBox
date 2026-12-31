#include "spell_preparation.h"
#include "godot_nodes.h"
#include "godot_text.h"
#include "localization.h"
#include "opengold/original.h"
#include "opengold/original_spells.h"
#include "opengold/srd5.h"
#include <godot_cpp/classes/window.hpp>
#include <algorithm>
#include <map>

namespace presentation
{
using namespace godot;
using namespace opengold;
using namespace opengold::rules;

namespace
{
struct SpellText
{
    int level{};
    String details;
    std::string group;
};

SpellText original_details(GoldBoxGame game, int number, int deity)
{
    const auto *spell = original::spell(number, game);
    if (!spell)
    {
        return {};
    }
    PackedStringArray notes;
    if (const auto effect = original::spell_effect_description(number, game); !effect.empty())
    {
        notes.push_back(i18n::text(effect));
    }
    if (const auto dice = original::wound_cure_dice(number, game, deity))
    {
        const auto roll = std::to_string(dice->count) + "d8" +
                          (dice->bonus ? "+" + std::to_string(dice->bonus) : "");
        notes.push_back(dice->count
                            ? i18n::format(N_("Heals {dice} hit points."), {{"dice", gs(roll)}})
                            : i18n::text(N_("This spell has no healing effect in this game.")));
    }
    else if (number == 166 && game == GoldBoxGame::champions_of_krynn && deity == 4)
    {
        notes.push_back(i18n::text(N_("Mishakal's clerics deal 2 additional damage.")));
    }
    else if (number == 12 && game != GoldBoxGame::pool_of_radiance)
    {
        notes.push_back(i18n::text(N_("From levels 7–10, grants Strength 19–22, respectively.")));
        if (game == GoldBoxGame::secret_of_the_silver_blades)
        {
            notes.push_back(i18n::text(N_("From caster level 12, grants Strength 23.")));
        }
    }
    else if (number == 15)
    {
        notes.push_back(i18n::text(
            game == GoldBoxGame::pool_of_radiance
                ? N_("Deals 1d4+1 damage per two caster levels, rounded down.")
                : N_("Each missile deals 1d4+1 damage. The number of missiles is half the caster level, rounded up.")));
    }
    const int area = spell->area & 15;
    if (area >= 8 && area <= 14)
    {
        const int radius = area & 7;
        notes.push_back(i18n::format(N_("Area radius in squares {count}"),
                                     {{"count", String::num_int64(radius)}}));
    }
    else if (area)
    {
        notes.push_back(
            i18n::format(N_("Targets {count}"),
                         {{"count", String::num_int64(area == 15 ? 1 : (area & 3) + 1)}}));
    }
    if (spell->range_fixed == 255 || (!spell->range_fixed && !spell->range_per_level && area))
    {
        notes.push_back(i18n::text(N_("Touch range.")));
    }
    else if (spell->range_divisor > 1)
    {
        notes.push_back(
            i18n::format(N_("Range in squares is ({base} + {extra} per caster level) ÷ {divisor}."),
                         {{"base", String::num_int64(spell->range_fixed)},
                          {"extra", String::num_int64(spell->range_per_level)},
                          {"divisor", String::num_int64(spell->range_divisor)}}));
    }
    else if (spell->range_per_level && !spell->range_fixed)
    {
        notes.push_back(i18n::plural("Range is {count} square per caster level.",
                                     "Range is {count} squares per caster level.",
                                     spell->range_per_level));
    }
    else if (spell->range_fixed || spell->range_per_level)
    {
        notes.push_back(i18n::format(
            spell->range_per_level ? N_("Range {base} squares plus {extra} per caster level.")
                                   : N_("Range {base} squares."),
            {{"base", String::num_int64(spell->range_fixed / spell->range_divisor)},
             {"extra", String::num_int64(spell->range_per_level / spell->range_divisor)}}));
    }
    if (spell->minutes_per_level && !spell->minutes_fixed)
    {
        notes.push_back(i18n::plural("Lasts {count} minute per caster level.",
                                     "Lasts {count} minutes per caster level.",
                                     spell->minutes_per_level));
    }
    else if (spell->minutes_fixed)
    {
        notes.push_back(i18n::format(
            spell->minutes_per_level ? N_("Duration {base} minutes plus {extra} per caster level.")
                                     : N_("Duration {base} minutes."),
            {{"base", String::num_int64(spell->minutes_fixed)},
             {"extra", String::num_int64(spell->minutes_per_level)}}));
    }
    // Fumble and Slay Living both have a different effect on a successful save.
    if ((spell->save_result == 1 || spell->save_result == 2) && number != 176 && number != 186)
    {
        notes.push_back(i18n::text(spell->save_result == 1
                                       ? N_("A successful save negates the spell.")
                                       : N_("A successful save halves damage.")));
    }
    return {spell->level, String("\n").join(notes),
            std::to_string(static_cast<int>(spell->caster_class)) + ":" +
                std::to_string(spell->level)};
}

SpellText srd_details(std::string_view id)
{
    if (const auto description = srd5::spell_reference(id))
    {
        PackedStringArray notes;
        for (const auto &line : description->second)
        {
            notes.push_back(i18n::render(line));
        }
        return {static_cast<int>(description->first), String("\n").join(notes), {}};
    }
    return {};
}

SpellText spell_text(const CharacterSheet &sheet, std::string_view id)
{
    if (!sheet.original)
    {
        return srd_details(id);
    }
    const auto game = original::game_of(sheet.identity);
    const auto number = original::spell_number(id, game);
    return number ? original_details(game, *number, sheet.original->deity) : SpellText{};
}

std::string spell_key(std::string_view id)
{
    return std::string(id.substr(0, id.find_first_of("#@")));
}
} // namespace

String original_cast_description(GoldBoxGame game, int number, int deity)
{
    return original_details(game, number, deity).details;
}

String srd_cast_description(std::string_view spell)
{
    return srd_details(spell).details;
}

String camp_cast_description(const CharacterSheet &sheet, std::string_view action)
{
    if (sheet.original)
    {
        constexpr std::string_view prefix = "cast:";
        if (const auto start = action.find(prefix); start != action.npos)
        {
            action.remove_prefix(start + prefix.size());
        }
        return spell_text(sheet, action).details;
    }
    return srd_cast_description(action);
}

bool has_spell_preparation(const RulesModule &rules, const CharacterSheet &sheet)
{
    const auto options = rules.spell_choice_options(sheet, SpellChoiceContext::long_rest);
    const auto access = rules.spell_access(sheet);
    return options.may_prepare || !access.cantrips.empty() || !access.spellbook.empty() ||
           !access.always_prepared.empty() || !access.initiate.empty() || !access.prepared.empty();
}

Dictionary spell_preparation_data(const RulesModule &rules, const CharacterSheet &sheet,
                                  const VitalState &vitals, std::span<const std::string> plan)
{
    const auto options = rules.spell_choice_options(sheet, SpellChoiceContext::long_rest);
    const auto access = rules.spell_access(sheet);
    auto ready = sheet.original ? rules.memorized_spells(sheet, vitals) : access.prepared;
    if (!sheet.original)
    {
        ready.insert(ready.end(), access.always_prepared.begin(), access.always_prepared.end());
    }
    std::map<std::string, Dictionary> keyed_rows;
    Dictionary budgets;
    const auto row = [&](const std::string &base, const std::string &tag, std::string_view label,
                         const std::string &group) -> Dictionary &
    {
        auto &entry = keyed_rows[base + tag];
        if (entry.is_empty())
        {
            const auto text = spell_text(sheet, base);
            entry["key"] = gs(base + tag);
            entry["label"] = i18n::text(label);
            entry["level"] = text.level;
            entry["detail"] = text.details;
            entry["group"] = gs(group);
            entry["options"] = PackedStringArray();
            entry["now"] = static_cast<int>(std::ranges::count_if(ready,
                                                                  [&](const std::string &id)
                                                                  {
                                                                      return spell_key(id) == base;
                                                                  }));
        }
        return entry;
    };
    const auto add_options = [&](const std::vector<CreationChoice> &choices, const std::string &tag,
                                 const std::string &class_group, unsigned capacity)
    {
        for (const auto &option : choices)
        {
            const auto base = spell_key(option.id);
            auto group = class_group;
            if (sheet.original)
            {
                const auto text = spell_text(sheet, base);
                group = text.group;
            }
            auto &entry = row(base, tag, option.label, group);
            PackedStringArray copies = entry["options"];
            copies.push_back(gs(option.id + tag));
            entry["options"] = copies;
            const auto key = gs(group);
            budgets[key] = sheet.original ? std::max(static_cast<int>(copies.size()),
                                                     static_cast<int>(budgets.get(key, 0)))
                                          : static_cast<int>(capacity);
        }
    };
    add_options(options.preparation, {}, "prepared", options.prepared_count);
    for (const auto &group : options.class_preparation)
    {
        add_options(group.preparation, group.tag, group.character_class, group.count);
    }
    for (const auto *list : {&access.cantrips, &access.spellbook, &access.initiate})
    {
        for (const auto &spell : *list)
        {
            if (!keyed_rows.contains(spell.id))
            {
                auto &entry = row(spell.id, {}, spell.label, {});
                if (list == &access.cantrips)
                {
                    entry["now"] = 1;
                }
            }
        }
    }
    for (const auto &id : access.always_prepared)
    {
        row(spell_key(id), {}, srd5::spell_label(id), {});
    }
    Array rows;
    for (const auto &[key, entry] : keyed_rows)
    {
        rows.push_back(entry);
    }
    PackedStringArray planned;
    for (const auto &id : plan)
    {
        planned.push_back(gs(id));
    }
    Dictionary data;
    data["title"] = gs(sheet.name);
    data["rows"] = rows;
    data["budgets"] = budgets;
    data["plan"] = planned;
    return data;
}

std::vector<std::string> spell_preparation_ids(const PackedStringArray &ids)
{
    std::vector<std::string> result;
    for (const auto &id : ids)
    {
        result.emplace_back(id.utf8().get_data());
    }
    return result;
}

void show_spell_preparation(Node &host, const Dictionary &data, const Callable &save)
{
    auto *modal = Object::cast_to<Window>(host.get_node_or_null("SpellPreparation"));
    if (!modal)
    {
        auto owned = instantiate_scene("res://scenes/spell_preparation.tscn");
        i18n::prepare_ui(*owned);
        modal = Object::cast_to<Window>(attach_child(host, std::move(owned)));
    }
    modal->call("present", data, save);
}
} // namespace presentation
