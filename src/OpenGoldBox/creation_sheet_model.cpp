#include "creation_sheet_model.h"
#include "krynn_sheet_names.h"
#include "message_id.h"
#include "opengold/ability_tables.h"
#include "opengold/ecl_party_host.h"
#include "opengold/original.h"
#include "opengold/original_rules.h"
#include <algorithm>
#include <array>
#include <exception>
#include <utility>

namespace presentation::creation_sheet
{
using namespace opengold;
using rules::Ability;
using rules::MessageArgument;

Message literal(std::string value)
{
    return {"{value}", {{"value", std::move(value), false}}, {}, {}};
}

namespace
{
constexpr const char *no_value = "—";

Message text(const char *source)
{
    return {source, {}, {}, {}};
}

// An English label the catalog translates, such as a race the rules name.
Message translated(std::string label)
{
    return {"{value}", {{"value", std::move(label), true}}, {}, {}};
}

Message number(long long value)
{
    return literal(std::to_string(value));
}

// A number as the rules write one, thousands grouped, which the view
// groups for its language: 25,000.
Message grouped(long long value)
{
    auto digits = std::to_string(value < 0 ? -value : value);
    for (auto at = static_cast<std::ptrdiff_t>(digits.size()) - 3; at > 0; at -= 3)
    {
        digits.insert(static_cast<std::size_t>(at), ",");
    }
    return literal((value < 0 ? "-" : "") + digits);
}

std::string signed_text(int value)
{
    return value > 0 ? "+" + std::to_string(value) : std::to_string(value);
}

Message signed_number(int value)
{
    return literal(signed_text(value));
}

Message percent(int value)
{
    return {N_("{percent}%"), {{"percent", std::to_string(value), false}}, {}, {}};
}

Message signed_percent(int value)
{
    return {N_("{percent}%"), {{"percent", signed_text(value), false}}, {}, {}};
}

// A modifier helps the character when it is above 0, or, for a value that
// is better lower, below 0.
Effect effect_of(int modifier, bool lower_is_better = false)
{
    const int benefit = lower_is_better ? -modifier : modifier;
    return benefit > 0 ? Effect::helps : benefit < 0 ? Effect::hurts : Effect::plain;
}

Fact fact(const char *label, Message value, Effect effect = Effect::plain)
{
    return {text(label), std::move(value), effect, {}};
}

// A message made of translated parts, such as "Fighter 3 / Wizard 2": a
// template the catalog has no entry for, so only its parts are translated.
Message joined(const std::vector<std::pair<std::string, std::string>> &parts,
               std::string_view separator)
{
    Message message;
    for (std::size_t at = 0; at < parts.size(); ++at)
    {
        const auto name = "part" + std::to_string(at);
        message.source += (at == 0 ? "" : std::string(separator)) + "{" + name + "}";
        message.arguments.push_back({name, parts[at].first, true});
        if (!parts[at].second.empty())
        {
            message.source += " {" + name + "_level}";
            message.arguments.push_back({name + "_level", parts[at].second, false});
        }
    }
    return message;
}

const std::array<const char *, 6> &ability_names()
{
    static constexpr std::array<const char *, 6> names{N_("Strength"),     N_("Dexterity"),
                                                       N_("Constitution"), N_("Intelligence"),
                                                       N_("Wisdom"),       N_("Charisma")};
    return names;
}

// A score as the original rules write it: Strength 18 with its percentile,
// such as 18/52, and 18/00 for the hundredth.
std::string original_score(int score, int exceptional_strength)
{
    if (score != 18 || exceptional_strength == 0)
    {
        return std::to_string(score);
    }
    const int percentile = exceptional_strength % 100;
    return "18/" + std::string(percentile < 10 ? "0" : "") + std::to_string(percentile);
}

template <typename Value, typename Show>
Message optional_value(const std::optional<Value> &value, Show show)
{
    return value ? show(*value) : literal(no_value);
}

// Strength's classic columns: to hit, damage, weight allowance, doors and bars.
std::vector<Fact> strength_columns(int strength, int exceptional)
{
    const int to_hit = original::strength_to_hit_bonus(strength, exceptional);
    const int damage = original::strength_damage_bonus(strength, exceptional);
    // The game's allowance is in coins; ten weigh a pound, as on Attributes.
    const int weight = original::weight_allowance(strength, exceptional) / 10;
    const auto feats = original::strength_feats(strength, exceptional);
    return {fact(N_("Hit probability"), signed_number(to_hit), effect_of(to_hit)),
            fact(N_("Damage adjustment"), signed_number(damage), effect_of(damage)),
            fact(N_("Weight allowance (lb)"), signed_number(weight), effect_of(weight)),
            fact(N_("Open doors"),
                 optional_value(feats,
                                [](const auto &row)
                                {
                                    return Message{N_("{chance} in 6"),
                                                   {{"chance", std::to_string(row.open_doors),
                                                     false}},
                                                   {},
                                                   {}};
                                })),
            fact(N_("Bend bars/lift gates"), optional_value(feats,
                                                            [](const auto &row)
                                                            {
                                                                return percent(
                                                                    row.bend_bars_percent);
                                                            }))};
}

std::vector<Fact> dexterity_columns(int dexterity)
{
    const int reaction = original::dexterity_missile_bonus(dexterity);
    // The Players Handbook writes the defensive adjustment as a change to
    // Armor Class, which is better lower.
    const int defense = -original::dexterity_armor_class_bonus(dexterity);
    return {fact(N_("Reaction/attacking adjustment"), signed_number(reaction), effect_of(reaction)),
            fact(N_("Defensive adjustment"), signed_number(defense), effect_of(defense, true))};
}

std::vector<Fact> constitution_columns(original::Profession profession, int constitution,
                                       GoldBoxGame game)
{
    // A multi-class character's adjustment by class, as its levels read: +3/+2.
    const auto shares = original::constitution_hit_point_adjustments(profession, constitution, game);
    std::string adjustment;
    int total = 0;
    for (const int share : shares)
    {
        adjustment += (adjustment.empty() ? "" : "/") + signed_text(share);
        total += share;
    }
    const auto survival = original::constitution_survival(constitution);
    return {fact(N_("Hit point adjustment"), literal(adjustment), effect_of(total)),
            fact(N_("System shock survival"), optional_value(survival,
                                                             [](const auto &row)
                                                             {
                                                                 return percent(
                                                                     row.system_shock_percent);
                                                             })),
            fact(N_("Resurrection survival"), optional_value(survival,
                                                             [](const auto &row)
                                                             {
                                                                 return percent(
                                                                     row.resurrection_percent);
                                                             }))};
}

std::vector<Fact> intelligence_columns(int intelligence)
{
    const auto learning = original::spell_learning(intelligence);
    return {fact(N_("Additional languages"),
                 optional_value(original::additional_languages(intelligence),
                                [](int count)
                                {
                                    return number(count);
                                })),
            fact(N_("Chance to know a spell"), optional_value(learning,
                                                              [](const auto &row)
                                                              {
                                                                  return percent(row.know_percent);
                                                              })),
            fact(N_("Minimum spells per level"), optional_value(learning,
                                                                [](const auto &row)
                                                                {
                                                                    return number(row.minimum);
                                                                })),
            fact(N_("Maximum spells per level"), optional_value(learning,
                                                                [](const auto &row)
                                                                {
                                                                    return number(row.maximum);
                                                                }))};
}

// The bonus spells by spell level, as the classic tables write them: 2/1
// for two of the first level and one of the second; 0 for none.
std::string bonus_spells_text(const std::array<int, 4> &bonus)
{
    const auto last = std::find_if(bonus.rbegin(), bonus.rend(),
                                   [](int count)
                                   {
                                       return count > 0;
                                   });
    if (last == bonus.rend())
    {
        return "0";
    }
    std::string text;
    for (auto at = bonus.begin(); at != last.base(); ++at)
    {
        text += (text.empty() ? "" : "/") + std::to_string(*at);
    }
    return text;
}

std::vector<Fact> wisdom_columns(int wisdom)
{
    const auto defense = original::magic_defense_adjustment(wisdom);
    return {fact(N_("Magic defense adjustment"),
                 optional_value(defense,
                                [](int value)
                                {
                                    return signed_number(value);
                                }),
                 effect_of(defense.value_or(0))),
            fact(N_("Cleric bonus spells (by level)"),
                 literal(bonus_spells_text(original::wisdom_bonus_spells(wisdom)))),
            fact(N_("Spell failure"), optional_value(original::spell_failure_percent(wisdom),
                                                     [](int value)
                                                     {
                                                         return percent(value);
                                                     }))};
}

std::vector<Fact> charisma_columns(int charisma)
{
    const auto following = original::charisma_following(charisma);
    // The game's parley reaction, by which 8 to 12 change nothing: the
    // Players Handbook's reaction adjustment.
    constexpr int plain_charisma = 10;
    const int reaction = static_cast<int>(por::reaction_score(charisma)) -
                         static_cast<int>(por::reaction_score(plain_charisma));
    const int loyalty = following ? following->loyalty_percent : 0;
    return {fact(N_("Maximum henchmen"), optional_value(following,
                                                        [](const auto &row)
                                                        {
                                                            return number(row.henchmen);
                                                        })),
            fact(N_("Loyalty base"), optional_value(following,
                                                    [](const auto &row)
                                                    {
                                                        return signed_percent(row.loyalty_percent);
                                                    }),
                 effect_of(loyalty)),
            fact(N_("Reaction adjustment"), signed_percent(reaction), effect_of(reaction))};
}

// The levels of each class, as the original's sheet shows them: a dual-class
// human's earlier class shows too once its new class has passed it
// (chargen.pas, the sheet's levels).
std::string original_levels(const rules::CharacterSheet::Original &original)
{
    std::string levels;
    const int current = *std::ranges::max_element(original.class_levels);
    for (std::size_t at = 0; at < original.class_levels.size(); ++at)
    {
        const int level = original.class_levels[at], earlier = original.earlier_class_levels[at];
        if (level > 0 || (earlier > 0 && earlier < current))
        {
            levels += (levels.empty() ? "" : "/") + std::to_string(level + earlier);
        }
    }
    return levels;
}

template <std::size_t Count>
void add_named(std::vector<Message> &remarks, const char *label, int value,
               const std::array<const char *, Count> &names)
{
    if (value > 0 && static_cast<std::size_t>(value) < names.size())
    {
        remarks.push_back({N_("{label}: {value}"),
                           {{"label", label, true},
                            {"value", names[static_cast<std::size_t>(value)], true}},
                           {},
                           {}});
    }
}

std::vector<Message> original_remarks(const rules::CharacterSheet &sheet)
{
    const auto &original = *sheet.original;
    const auto game = original::game_of(sheet.identity);
    std::vector<Message> remarks;
    if (krynn_game(game))
    {
        const auto &phases = original.krynn_moon_phases;
        remarks.push_back(
            {N_("Solinari: {white}   Lunitari: {red}   Nuitari: {black}"),
             {{"white", krynn_moon_names.at(static_cast<std::size_t>(phases[0])), true},
              {"red", krynn_moon_names.at(static_cast<std::size_t>(phases[1])), true},
              {"black", krynn_moon_names.at(static_cast<std::size_t>(phases[2])), true}},
             {},
             {}});
    }
    if (game == GoldBoxGame::dark_queen_of_krynn)
    {
        add_named(remarks, N_("Knight order"), original.knight_order, knight_orders);
        add_named(remarks, N_("Robe order"), original.robe_order, robe_orders);
        add_named(remarks, N_("Deity"), original.deity, deities);
    }
    return remarks;
}

// Armor Class and speed as `rules` gives them with nothing readied, or why
// it cannot.
void add_armor_and_speed(CreationSheet &result, const rules::RulesModule &rules,
                         const rules::CharacterSheet &sheet, bool srd)
{
    try
    {
        const auto profile = rules.character_profile(sheet, {});
        result.combat.insert(result.combat.begin(),
                             fact(N_("Armor Class"), number(profile.armor_class)));
        if (srd)
        {
            const int initiative = srd5::initiative_bonus(profile);
            result.combat.push_back(fact(N_("Initiative"), signed_number(initiative)));
        }
        result.combat.push_back(
            fact(N_("Speed"),
                 {N_("{feet} ft"), {{"feet", std::to_string(profile.movement_feet), false}}, {}, {}}));
    }
    catch (const std::exception &error)
    {
        result.combat.insert(result.combat.begin(), fact(N_("Armor Class"), literal(error.what())));
    }
}

Fact hit_points(const rules::CharacterSheet &sheet)
{
    return fact(N_("Hit points"), {N_("{current} / {maximum}"),
                                   {{"current", std::to_string(sheet.hit_points), false},
                                    {"maximum", std::to_string(sheet.hit_points), false}},
                                   {},
                                   {}});
}

Group number_group(const char *title, std::span<const char *const> labels,
                   std::span<const int> values, bool percents)
{
    Group group{text(title), {}};
    for (std::size_t at = 0; at < labels.size(); ++at)
    {
        group.rows.push_back(
            fact(labels[at], percents ? percent(values[at]) : number(values[at])));
    }
    return group;
}

void add_original(CreationSheet &result, const rules::RulesModule &rules,
                  const rules::CharacterSheet &sheet)
{
    const auto &original = *sheet.original;
    const auto game = original::game_of(sheet.identity);
    const auto profession = static_cast<original::Profession>(original.profession);
    result.identity = {fact(N_("Race"), translated(sheet.race)),
                       fact(N_("Class"), translated(sheet.character_class)),
                       fact(N_("Level"), literal(original_levels(original))),
                       fact(N_("Alignment"), translated(sheet.alignment)),
                       fact(N_("Age"), number(original.age)),
                       fact(N_("Gender"), translated(sheet.gender))};
    result.standing.push_back(fact(N_("Experience"), grouped(original.experience)));
    result.standing.push_back(
        fact(krynn_game(game) ? N_("Steel") : N_("Gold"), grouped(original.gold)));
    if (original.platinum > 0)
    {
        result.standing.push_back(fact(N_("Platinum"), grouped(original.platinum)));
    }
    result.remarks = original_remarks(sheet);
    for (std::size_t at = 0; at < rules::all_abilities.size(); ++at)
    {
        const auto ability = rules::all_abilities[at];
        const int score = sheet.scores[ability];
        AbilityRow row{text(ability_names()[at]),
                       literal(original_score(score, ability == Ability::strength
                                                         ? original.exceptional_strength
                                                         : 0)),
                       Effect::plain,
                       {}};
        switch (ability)
        {
        case Ability::strength:
            row.columns = strength_columns(score, original.exceptional_strength);
            break;
        case Ability::dexterity:
            row.columns = dexterity_columns(score);
            break;
        case Ability::constitution:
            row.columns = constitution_columns(profession, score, game);
            break;
        case Ability::intelligence:
            row.columns = intelligence_columns(score);
            break;
        case Ability::wisdom:
            row.columns = wisdom_columns(score);
            break;
        case Ability::charisma:
            row.columns = charisma_columns(score);
            break;
        }
        // A single-class character's prime abilities also carry its
        // experience bonus, as on the Attributes step.
        if (original::experience_bonus_ability(profession, ability, game))
        {
            constexpr int award = 100;
            const int bonus =
                original::experience_share(profession, sheet.scores, award, game) - award;
            row.columns.push_back(
                fact(N_("Experience bonus"), signed_percent(bonus), effect_of(bonus)));
        }
        result.abilities.push_back(std::move(row));
    }
    result.combat = {hit_points(sheet), fact(N_("THAC0"), number(original.thac0))};
    add_armor_and_speed(result, rules, sheet, false);
    // The original rules explain the Hit Points in a hint, as on the party's sheet.
    result.hit_point_notes = sheet.hp_messages;
    static constexpr std::array<const char *, 5> saves{
        N_("Paralysis, poison or death magic"), N_("Petrification or polymorph"),
        N_("Rod, staff or wand"), N_("Breath weapon"), N_("Spell")};
    result.centre.push_back(number_group(N_("Saving throws"), saves, original.saving_throws, false));
    if (std::ranges::any_of(original.thief_skills,
                            [](int chance)
                            {
                                return chance > 0;
                            }))
    {
        static constexpr std::array<const char *, 8> skills{
            N_("Pick pockets"),  N_("Open locks"),      N_("Find and remove traps"),
            N_("Move silently"), N_("Hide in shadows"), N_("Hear noise"),
            N_("Climb walls"),   N_("Read languages")};
        result.side.push_back(number_group(N_("Thief skills"), skills, original.thief_skills, true));
    }
    static constexpr std::array<const char *, 9> spell_levels{
        N_("First level"),   N_("Second level"), N_("Third level"),
        N_("Fourth level"),  N_("Fifth level"),  N_("Sixth level"),
        N_("Seventh level"), N_("Eighth level"), N_("Ninth level")};
    for (const auto &[title, slots] :
         {std::pair{N_("Cleric spells a day"), original.cleric_slots},
          std::pair{N_("Druid spells a day"), original.druid_slots},
          std::pair{N_("Magic-user spells a day"), original.magic_user_slots}})
    {
        if (slots[0] > 0)
        {
            // The levels it casts: Pool of Radiance's three, Curse's up to
            // five, Secret's up to seven, Pools of Darkness's up to nine.
            const auto shown = static_cast<std::size_t>(
                std::max<std::ptrdiff_t>(3, std::ranges::find(slots, 0) - slots.begin()));
            result.side.push_back(number_group(title, std::span(spell_levels).first(shown),
                                               std::span(slots).first(shown), false));
        }
    }
}

// The SRD class as the sheet names it: "Fighter", or a multiclass
// character's classes with their levels, "Fighter 3 / Wizard 2".
Message srd_classes(const rules::CharacterSheet &sheet, const rules::CharacterRules &creation)
{
    std::vector<std::pair<std::string, int>> held;
    for (const auto &id : sheet.level_classes)
    {
        const auto found = std::ranges::find(held, id, &std::pair<std::string, int>::first);
        if (found == held.end())
        {
            held.emplace_back(id, 1);
        }
        else
        {
            ++found->second;
        }
    }
    if (held.size() <= 1)
    {
        return translated(sheet.character_class);
    }
    const auto options = creation.choices(rules::CreationField::character_class);
    std::vector<std::pair<std::string, std::string>> parts;
    for (const auto &[id, levels] : held)
    {
        const auto option = std::ranges::find(options, id, &rules::CreationChoice::id);
        parts.emplace_back(option == options.end() ? id : option->label, std::to_string(levels));
    }
    return joined(parts, " / ");
}

void add_srd(CreationSheet &result, const rules::RulesModule &rules,
             const opengold::Character &character)
{
    const auto &sheet = character.sheet();
    const auto creation = srd5::character_rules();
    result.identity = {fact(N_("Race"), translated(sheet.race)),
                       fact(N_("Class"), srd_classes(sheet, *creation)),
                       fact(N_("Level"), number(sheet.level)),
                       fact(N_("Alignment"), translated(sheet.alignment)),
                       fact(N_("Background"), translated(sheet.background)),
                       fact(N_("Gender"), translated(sheet.gender))};
    // The current class is not a future goal.
    const auto &draft = character.creation_data();
    const auto options = creation->choices(rules::CreationField::character_class);
    std::vector<std::pair<std::string, std::string>> goals;
    for (const auto &id : draft.target_classes)
    {
        const auto option = std::ranges::find(options, id, &rules::CreationChoice::id);
        if (option != options.end() && id != draft.character_class)
        {
            goals.emplace_back(option->label, "");
        }
    }
    if (!goals.empty())
    {
        result.identity.push_back({text(N_("Future class goals")), joined(goals, ", "), {}, {}});
    }
    for (std::size_t at = 0; at < rules::all_abilities.size(); ++at)
    {
        const auto ability = rules::all_abilities[at];
        const int modifier = sheet.modifiers[ability];
        const int save = sheet.saving_throws[ability];
        result.abilities.push_back(
            {text(ability_names()[at]),
             number(sheet.scores[ability]),
             effect_of(modifier),
             {fact(N_("Modifier"), signed_number(modifier), effect_of(modifier)),
              fact(N_("Saving throw"),
                   literal(signed_text(save) + (sheet.save_proficiencies[ability] ? " *" : "")),
                   effect_of(save))}});
    }
    result.ability_notes.push_back(text(N_("* Proficient saving throw")));
    result.combat = {hit_points(sheet)};
    add_armor_and_speed(result, rules, sheet, true);
    result.combat.push_back(
        fact(N_("Proficiency bonus"), signed_number(srd5::proficiency_bonus(sheet.level))));
    result.hit_point_notes = sheet.hp_messages;
    // A multiclass character's dice by size, such as "3d10 + 2d6".
    std::string dice;
    for (const auto &held : srd5::hit_dice(sheet))
    {
        dice += (dice.empty() ? "" : " + ") + std::to_string(held.count) + "d" +
                std::to_string(held.die);
    }
    int perception = 0;
    for (const auto &skill : sheet.training.skills)
    {
        if (skill.id == "perception")
        {
            perception = skill.bonus;
        }
        result.skills.push_back({{translated(skill.label), signed_number(skill.bonus),
                                  effect_of(skill.bonus), {}},
                                 skill.proficient,
                                 skill.expertise,
                                 skill.sources});
    }
    // SRD 5.2.1 p. 22: 10 + the Wisdom (Perception) check modifier.
    constexpr int passive_base = 10;
    result.centre.push_back(
        {{},
         {fact(N_("Hit Dice"), literal(dice)),
          fact(N_("Passive Perception"), number(passive_base + perception))}});
    // The species' and class's features and choices, feats, cantrips and spells.
    Group features{text(N_("Features and choices")), {}};
    for (const auto &detail : srd5::sheet_details(sheet, draft))
    {
        std::vector<std::pair<std::string, std::string>> names;
        for (const auto &name : detail.names)
        {
            names.emplace_back(name, "");
        }
        features.rows.push_back({translated(detail.heading), joined(names, ", "), Effect::plain, {}});
    }
    if (!features.rows.empty())
    {
        result.details.push_back(std::move(features));
    }
    if (!sheet.prepared_spells.empty())
    {
        std::vector<std::pair<std::string, std::string>> spells;
        for (const auto &spell : sheet.prepared_spells)
        {
            const auto label = srd5::spell_label(spell);
            auto shown = label.empty() ? spell : std::string(label);
            if (label.empty())
            {
                std::ranges::replace(shown, '_', ' ');
            }
            spells.emplace_back(shown, "");
        }
        result.details.push_back(
            {text(N_("Prepared spells")), {{{}, joined(spells, ", "), Effect::plain, {}}}});
    }
    result.training_complete = sheet.training.complete;
    result.masteries = sheet.training.masteries;
}
} // namespace

CreationSheet creation_sheet(const rules::RulesModule &rules, const opengold::Character &character)
{
    const auto &sheet = character.sheet();
    CreationSheet result;
    result.name = sheet.name;
    if (sheet.original)
    {
        add_original(result, rules, sheet);
    }
    else
    {
        add_srd(result, rules, character);
    }
    const auto items = character.inventory().items();
    result.inventory.assign(items.begin(), items.end());
    return result;
}
} // namespace presentation::creation_sheet
