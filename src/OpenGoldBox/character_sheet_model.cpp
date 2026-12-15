#include "character_sheet_model.h"
#include "krynn_sheet_names.h"
#include "message_id.h"
#include "opengold/coin_purse.h"
#include "opengold/ecl_party_host.h"
#include "opengold/krynn_calendar.h"
#include "opengold/original.h"
#include "opengold/original_rules.h"
#include "opengold/sheet_display.h"
#include <algorithm>
#include <array>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace presentation::character_sheet
{
using namespace opengold;
using creation_sheet::literal;
using rules::Ability;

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

// A number with its thousands grouped, which the view groups for its
// language: 11,250.
std::string grouped_text(long long value)
{
    auto digits = std::to_string(value < 0 ? -value : value);
    for (auto at = static_cast<std::ptrdiff_t>(digits.size()) - 3; at > 0; at -= 3)
    {
        digits.insert(static_cast<std::size_t>(at), ",");
    }
    return (value < 0 ? "-" : "") + digits;
}

Message grouped(long long value)
{
    return literal(grouped_text(value));
}

std::string signed_text(int value)
{
    return value > 0 ? "+" + std::to_string(value) : std::to_string(value);
}

// A modifier helps the character when it is above 0, or, for a value that
// is better lower, below 0. A zero is plain.
Effect effect_of(int modifier, bool lower_is_better = false)
{
    const int benefit = lower_is_better ? -modifier : modifier;
    return benefit > 0 ? Effect::helps : benefit < 0 ? Effect::hurts : Effect::plain;
}

Fact fact(const char *label, Message value, Effect effect = Effect::plain)
{
    return {text(label), std::move(value), effect, {}};
}

Fact signed_fact(const char *label, int value, bool lower_is_better = false)
{
    return fact(label, literal(signed_text(value)), effect_of(value, lower_is_better));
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

// What the sheet is of: a party member with its gear, or a character alone.
struct Subject
{
    const rules::RulesModule &rules;
    const rules::SheetDisplayRules &display;
    // The character's own sheet, which the rules read with `gear`, and the
    // sheet as that gear makes it, whose scores the sheet shows.
    const rules::CharacterSheet &sheet;
    rules::CharacterSheet worn;
    // The keys of the gear readied and each one's name, in the same order.
    std::vector<std::string> gear;
    std::vector<Message> gear_names;
    rules::VitalState vitals;
    unsigned experience{};
    std::vector<std::string> memorized;

    // A weapon carried and not readied: its name and the gear with it in
    // place of the weapon held, the weapon last.
    struct Comparison
    {
        Message name;
        std::vector<std::string> gear;
    };

    std::vector<Comparison> carried_weapons;
};

const rules::SheetDisplayRules &display_of(const rules::RulesModule &rules)
{
    const auto *display = rules.sheet_display();
    if (!display)
    {
        throw std::invalid_argument("These rules explain no sheet numbers");
    }
    return *display;
}

const rules::CharacterSheet::Original &numbers_of(const rules::CharacterSheet &sheet)
{
    if (!sheet.original)
    {
        throw std::invalid_argument("This sheet is for characters under the original rules");
    }
    return *sheet.original;
}

std::vector<Message> identity_of(const rules::CharacterSheet &sheet)
{
    return {translated(sheet.race),
            translated(sheet.gender),
            {N_("Age {age}"), {{"age", std::to_string(numbers_of(sheet).age), false}}, {}, {}},
            translated(sheet.alignment)};
}

Message money(long long amount, GoldBoxGame game)
{
    return {krynn_game(game) ? N_("{amount} steel") : N_("{amount} gp"),
            {{"amount", grouped_text(amount), false}},
            {},
            {}};
}

int spell_slot_total(const original::SpellSlots &slots)
{
    return std::accumulate(slots.begin(), slots.end(), 0);
}

// The effects of a score the game applies to this character, as the
// Attributes step lists them (creation_attributes.cpp), a real zero shown.
std::vector<Fact> ability_effects(const rules::CharacterSheet &sheet, Ability ability)
{
    using namespace opengold::original;
    const auto &numbers = numbers_of(sheet);
    const auto game = game_of(sheet.identity);
    const auto profession = static_cast<Profession>(numbers.profession);
    const int score = sheet.scores[ability];
    // Wisdom 12 and Charisma 10 are the scores with no bonus.
    constexpr int plain_wisdom = 12, plain_charisma = 10;
    std::vector<Fact> effects;
    switch (ability)
    {
    case Ability::strength:
    {
        const int percentile = numbers.exceptional_strength;
        effects.push_back(signed_fact(N_("Melee hit"), strength_to_hit_bonus(score, percentile)));
        effects.push_back(signed_fact(N_("Damage"), strength_damage_bonus(score, percentile)));
        // The game's allowance is in coins; ten weigh a pound.
        const int pounds = weight_allowance(score, percentile) / 10;
        effects.push_back(
            fact(N_("Load allowance"),
                 {N_("{pounds} lb"), {{"pounds", signed_text(pounds), false}}, {}, {}},
                 effect_of(pounds)));
        break;
    }
    case Ability::dexterity:
        effects.push_back(signed_fact(N_("Missile hit"), dexterity_missile_bonus(score)));
        effects.push_back(signed_fact(N_("Initiative"), dexterity_missile_bonus(score)));
        effects.push_back(
            signed_fact(N_("Armor Class"), -dexterity_armor_class_bonus(score), true));
        break;
    case Ability::constitution:
        effects.push_back(
            signed_fact(N_("Hit point bonus"), sheet.hit_points - numbers.rolled_hit_points));
        break;
    case Ability::wisdom:
        if (const int level = level_in(numbers.class_levels, ClassSlot::cleric))
        {
            const int intelligence = sheet.scores[Ability::intelligence];
            effects.push_back(signed_fact(
                N_("Cleric bonus spells"),
                spell_slot_total(spell_slots(ClassSlot::cleric, level, score, intelligence, game)) -
                    spell_slot_total(
                        spell_slots(ClassSlot::cleric, level, plain_wisdom, intelligence, game))));
        }
        break;
    case Ability::charisma:
        // Only these games' parley scripts read the leader's reaction.
        if (game == GoldBoxGame::pool_of_radiance ||
            game == GoldBoxGame::curse_of_the_azure_bonds ||
            game == GoldBoxGame::secret_of_the_silver_blades ||
            game == GoldBoxGame::gateway_to_the_savage_frontier ||
            game == GoldBoxGame::champions_of_krynn)
        {
            effects.push_back(signed_fact(
                N_("Parley (leader)"), static_cast<int>(por::reaction_score(score)) -
                                           static_cast<int>(por::reaction_score(plain_charisma))));
        }
        break;
    default:
        break;
    }
    // A single-class character's prime abilities also carry its experience bonus.
    if (experience_bonus_ability(profession, ability, game))
    {
        constexpr int award = 100;
        const int bonus = experience_share(profession, sheet.scores, award, game) - award;
        effects.push_back(fact(N_("Experience bonus"),
                               {N_("{percent}%"), {{"percent", signed_text(bonus), false}}, {}, {}},
                               effect_of(bonus)));
    }
    return effects;
}

std::vector<AbilityRow> abilities_of(const rules::CharacterSheet &sheet)
{
    static constexpr std::array<const char *, 6> names{N_("Strength"),     N_("Dexterity"),
                                                       N_("Constitution"), N_("Intelligence"),
                                                       N_("Wisdom"),       N_("Charisma")};
    std::vector<AbilityRow> rows;
    for (std::size_t at = 0; at < rules::all_abilities.size(); ++at)
    {
        const auto ability = rules::all_abilities[at];
        const int exceptional =
            ability == Ability::strength ? numbers_of(sheet).exceptional_strength : 0;
        rows.push_back({text(names[at]),
                        literal(original_score(sheet.scores[ability], exceptional)), Effect::plain,
                        ability_effects(sheet, ability)});
    }
    return rows;
}

Advancement advancement_of(const Subject &subject)
{
    using rules::AdvancementState;
    const auto rows = subject.display.advancement(subject.sheet, subject.experience);
    const auto shared =
        std::ranges::count_if(rows,
                              [](const rules::AdvancementRow &row)
                              {
                                  return row.state != AdvancementState::earlier_class;
                              }) > 1;
    Advancement advancement;
    advancement.experience = {shared ? N_("{experience} XP per class") : N_("{experience} XP"),
                              {{"experience", grouped_text(subject.experience), false}},
                              {},
                              {}};
    for (const auto &row : rows)
    {
        AdvancementLine line{row.label, number(row.level), literal(no_value), literal(no_value),
                             row.state == AdvancementState::ready};
        if (row.next_level_experience)
        {
            line.next_level_experience = grouped(*row.next_level_experience);
        }
        switch (row.state)
        {
        case AdvancementState::needs_experience:
            line.experience_needed = grouped(row.experience_needed.value_or(0));
            break;
        case AdvancementState::ready:
            line.experience_needed = text(N_("Ready to advance"));
            break;
        case AdvancementState::race_limit:
            line.experience_needed = text(N_("Race limit reached"));
            break;
        case AdvancementState::game_cap:
            line.experience_needed = text(N_("Level cap reached"));
            break;
        case AdvancementState::table_end:
            line.experience_needed = text(N_("Highest level"));
            break;
        case AdvancementState::earlier_class:
            line.experience_needed = text(N_("Earlier class"));
            break;
        }
        advancement.lines.push_back(std::move(line));
    }
    return advancement;
}

std::vector<SavingThrowLine> saving_throws_of(const Subject &subject)
{
    // In the order of rules::SavingThrow.
    static constexpr std::array<const char *, 5> names{
        N_("Paralysis, poison or death"), N_("Rod, staff or wand"),
        N_("Petrification or polymorph"), N_("Breath weapon"), N_("Spells")};
    std::vector<SavingThrowLine> lines;
    for (const auto &row :
         subject.display.saving_throws(subject.sheet, subject.gear, subject.vitals))
    {
        // The target falls by what is added to the die, so the modifier
        // reads as what it does to the target: -1 helps.
        const int modifier = -row.roll_bonus;
        lines.push_back({text(names[static_cast<std::size_t>(row.kind)]), number(row.base),
                         literal(signed_text(modifier)), number(row.target),
                         effect_of(modifier, true)});
    }
    return lines;
}

Message gear_name(const Subject &subject, std::optional<std::size_t> item, const char *none)
{
    return item && *item < subject.gear_names.size() ? subject.gear_names[*item] : text(none);
}

Defense defense_of(const Subject &subject)
{
    const auto parts = subject.display.armor_class_parts(subject.sheet, subject.gear);
    Defense defense;
    defense.parts.push_back(
        {gear_name(subject, parts.armor_item, N_("No armor")), number(parts.armor), {}, {}});
    const auto adjustment = [&defense](Message label, int value)
    {
        defense.parts.push_back(
            {std::move(label), literal(signed_text(value)), effect_of(value, true), {}});
    };
    if (parts.shield_item)
    {
        adjustment(gear_name(subject, parts.shield_item, N_("Shield")), parts.shield);
    }
    adjustment(text(N_("Dexterity")), parts.dexterity);
    if (parts.ring != 0)
    {
        adjustment(text(N_("Ring")), parts.ring);
    }
    if (parts.other_items != 0)
    {
        adjustment(text(N_("Other items")), parts.other_items);
    }
    defense.armor_class = number(parts.armor_class);
    defense.shield_state = text(parts.shield_item ? N_("Shield readied") : N_("No shield"));
    return defense;
}

// One term of the THAC0's sum, such as "- 1 for enchantment": a bonus to the
// roll lowers the THAC0, a penalty raises it.
Message thac0_term(const rules::AttackBonus &bonus, bool missile)
{
    using Source = rules::AttackBonusSource;
    const bool lowers = bonus.amount > 0;
    const char *source = "";
    switch (bonus.source)
    {
    case Source::strength:
        source = lowers ? N_("- {amount} for Strength") : N_("+ {amount} for Strength");
        break;
    case Source::dexterity:
        source = lowers ? N_("- {amount} for Dexterity") : N_("+ {amount} for Dexterity");
        break;
    case Source::enchantment:
        source = lowers ? N_("- {amount} for enchantment") : N_("+ {amount} for enchantment");
        break;
    case Source::ammunition:
        source = lowers ? N_("- {amount} for ammunition") : N_("+ {amount} for ammunition");
        break;
    case Source::race_weapon_skill:
        source =
            missile ? N_("- {amount} for elven bow skill") : N_("- {amount} for elven sword skill");
        break;
    case Source::kender_hoopak:
        source = N_("- {amount} for a kender's hoopak");
        break;
    }
    return {source, {{"amount", std::to_string(std::abs(bonus.amount)), false}}, {}, {}};
}

AttackChart chart_of(const rules::AttackDisplay &attack, Message name)
{
    AttackChart chart;
    chart.attack_name = std::move(name);
    chart.thac0_terms.push_back(
        {N_("Base {thac0}"), {{"thac0", std::to_string(attack.base_thac0), false}}, {}, {}});
    for (const auto &bonus : attack.hit_bonuses)
    {
        chart.thac0_terms.push_back(thac0_term(bonus, attack.missile_only));
    }
    chart.thac0_terms.push_back(
        {N_("= {thac0}"), {{"thac0", std::to_string(attack.thac0), false}}, {}, {}});
    for (int armor_class = 10; armor_class >= -10; --armor_class)
    {
        chart.chart.push_back(
            {armor_class, original::minimum_attack_roll(attack.thac0, armor_class, 0)});
    }
    return chart;
}

// Dice as players write them: 1d8, 1d6 + 2, 1d4 - 1.
Message dice_text(const rules::DamageDice &dice)
{
    auto shown = std::to_string(dice.count) + "d" + std::to_string(dice.sides);
    if (dice.modifier != 0)
    {
        shown += (dice.modifier > 0 ? " + " : " - ") + std::to_string(std::abs(dice.modifier));
    }
    return literal(std::move(shown));
}

// Attacks a round from attacks in two rounds: 1, 3/2, 2.
Message attacks_text(int per_two_rounds)
{
    return literal(per_two_rounds % 2 == 0 ? std::to_string(per_two_rounds / 2)
                                           : std::to_string(per_two_rounds) + "/2");
}

WeaponLine weapon_line(const rules::AttackDisplay &attack, Message name, bool readied)
{
    const int to_hit = attack.base_thac0 - attack.thac0;
    return {std::move(name),
            text(readied ? N_("Readied") : N_("Carried")),
            attacks_text(attack.attacks_per_two_rounds),
            literal(signed_text(to_hit)),
            literal(signed_text(attack.damage_bonus)),
            number(attack.thac0),
            dice_text(attack.small_medium),
            dice_text(attack.large),
            attack.range ? number(*attack.range) : literal(no_value),
            effect_of(to_hit),
            effect_of(attack.damage_bonus),
            readied};
}

int strength_damage(const rules::AttackDisplay &attack)
{
    const auto strength = std::ranges::find(
        attack.damage_bonuses, rules::AttackBonusSource::strength, &rules::AttackBonus::source);
    return strength == attack.damage_bonuses.end() ? 0 : strength->amount;
}

void add_attacks(CharacterSheet &result, const Subject &subject)
{
    const auto readied = subject.display.attack_display(subject.sheet, subject.gear);
    const auto name = gear_name(subject, readied.weapon, N_("Unarmed"));
    result.attack = chart_of(readied, name);
    bool shoots = readied.missile_only;
    result.weapons.lines.push_back(weapon_line(readied, name, true));
    for (const auto &carried : subject.carried_weapons)
    {
        const auto attack = subject.display.attack_display(subject.sheet, carried.gear);
        shoots = shoots || attack.missile_only;
        result.weapons.lines.push_back(weapon_line(attack, carried.name, false));
    }
    result.weapons.shows_range = shoots;
    result.weapons.title = text(shoots ? N_("Weapons") : N_("Melee weapons"));
    const int strength = strength_damage(readied);
    result.weapons.note =
        strength == 0
            ? text(N_("Damage rolls include the weapon bonus"))
            : Message{N_("Damage rolls include the weapon bonus and {bonus} from Strength"),
                      {{"bonus", signed_text(strength), false}},
                      {},
                      {}};
}

std::vector<Fact> thief_skills_of(const Subject &subject)
{
    static constexpr std::array<const char *, 8> names{
        N_("Pick pockets"),    N_("Open locks"), N_("Find / remove traps"), N_("Move silently"),
        N_("Hide in shadows"), N_("Hear noise"), N_("Climb walls"),         N_("Read languages")};
    std::vector<Fact> skills;
    if (const auto chances = subject.display.thief_skills(subject.sheet, subject.gear))
    {
        for (std::size_t at = 0; at < names.size(); ++at)
        {
            skills.push_back(fact(
                names[at],
                {N_("{percent}%"), {{"percent", std::to_string((*chances)[at]), false}}, {}, {}}));
        }
    }
    return skills;
}

std::vector<SpellList> spells_of(const Subject &subject)
{
    static constexpr std::array<const char *, 9> ordinals{N_("1st"), N_("2nd"), N_("3rd"),
                                                          N_("4th"), N_("5th"), N_("6th"),
                                                          N_("7th"), N_("8th"), N_("9th")};
    std::vector<SpellList> lists;
    for (const auto &list :
         subject.display.spell_lists(subject.sheet, subject.gear, subject.memorized))
    {
        SpellList shown{text(list.class_id == "cleric"  ? N_("Cleric spells")
                             : list.class_id == "druid" ? N_("Druid spells")
                                                        : N_("Magic-user spells")),
                        {}};
        for (const auto &level : list.levels)
        {
            SpellLevel row{text(ordinals.at(static_cast<std::size_t>(level.level - 1))),
                           {N_("{used} / {capacity}"),
                            {{"used", std::to_string(level.used), false},
                             {"capacity", std::to_string(level.capacity), false}},
                            {},
                            {}},
                           {}};
            for (const auto &spell : level.spells)
            {
                row.spells.push_back({spell.name, number(spell.copies), false});
            }
            if (row.spells.empty())
            {
                row.spells.push_back({text(N_("None memorized")), literal(no_value), true});
            }
            shown.levels.push_back(std::move(row));
        }
        lists.push_back(std::move(shown));
    }
    return lists;
}

template <std::size_t Count>
void add_named(std::vector<Message> &lines, const char *label, int value,
               const std::array<const char *, Count> &names)
{
    if (value > 0 && static_cast<std::size_t>(value) < names.size())
    {
        lines.push_back(
            {N_("{label}: {value}"),
             {{"label", label, true}, {"value", names[static_cast<std::size_t>(value)], true}},
             {},
             {}});
    }
}

// Krynn's moons at these phases, and in Dark Queen of Krynn the orders and
// the deity the character's record names; nothing in the other games.
std::vector<Message> campaign_details(const rules::CharacterSheet &sheet,
                                      const std::array<int, 3> &moon_phases)
{
    const auto &numbers = numbers_of(sheet);
    const auto game = original::game_of(sheet.identity);
    std::vector<Message> lines;
    if (krynn_game(game))
    {
        lines.push_back(
            {N_("Solinari: {white}   Lunitari: {red}   Nuitari: {black}"),
             {{"white", krynn_moon_names.at(static_cast<std::size_t>(moon_phases[0])), true},
              {"red", krynn_moon_names.at(static_cast<std::size_t>(moon_phases[1])), true},
              {"black", krynn_moon_names.at(static_cast<std::size_t>(moon_phases[2])), true}},
             {},
             {}});
    }
    if (game == GoldBoxGame::dark_queen_of_krynn)
    {
        add_named(lines, N_("Knight order"), numbers.knight_order, knight_orders);
        add_named(lines, N_("Robe order"), numbers.robe_order, robe_orders);
        add_named(lines, N_("Deity"), numbers.deity, deities);
    }
    return lines;
}

// The sections both sheets share. The caller adds the Hit Points, the
// conditions, the money and the campaign's details, which differ.
CharacterSheet sections(const Subject &subject)
{
    CharacterSheet result;
    result.name = subject.sheet.name;
    result.identity = identity_of(subject.sheet);
    const auto readied = subject.display.attack_display(subject.sheet, subject.gear);
    result.glance = {
        fact(N_("Armor Class"),
             number(subject.display.armor_class_parts(subject.sheet, subject.gear).armor_class)),
        fact(N_("THAC0"), number(readied.thac0)),
        fact(N_("Movement"), number(subject.display.movement(subject.sheet, subject.gear)))};
    result.advancement = advancement_of(subject);
    result.abilities = abilities_of(subject.worn);
    result.saving_throws = saving_throws_of(subject);
    result.saving_throw_note = text(N_("Roll the target or higher on a d20"));
    result.defense = defense_of(subject);
    add_attacks(result, subject);
    result.thief_skills = thief_skills_of(subject);
    result.spells = spells_of(subject);
    return result;
}

bool is_usable_weapon(const rules::RulesModule &rules, const rules::CharacterSheet &sheet,
                      const std::string &key)
{
    return rules.equipment_info(key).slot == rules::EquipmentSlot::weapon &&
           rules.can_use_item(sheet, key);
}
} // namespace

CharacterSheet member_sheet(const CampaignParty &party, const PartyMember &member)
{
    const auto &rules = party.rule_module();
    const auto &sheet = member.character.sheet();
    const auto game = original::game_of(sheet.identity);
    Subject subject{rules,
                    display_of(rules),
                    sheet,
                    party.sheet_as_worn(member),
                    party.readied_gear(member.id),
                    {},
                    member.vitals,
                    member.experience,
                    party.memorized_spells(member.id),
                    {}};
    const auto &inventory = member.character.inventory();
    for (const auto equipped : member.equipped)
    {
        const auto item = inventory.find(equipped);
        subject.gear_names.push_back(item ? translated(item->get().name) : Message{});
    }
    for (const auto &item : inventory.items())
    {
        if (std::ranges::find(member.equipped, item.id) != member.equipped.end())
        {
            continue;
        }
        auto gear = party.gear_with_weapon(member.id, item.id);
        if (!gear.empty() && rules.can_use_item(sheet, gear.back()))
        {
            subject.carried_weapons.push_back({translated(item.name), std::move(gear)});
        }
    }
    auto result = sections(subject);
    result.hit_points = {member.vitals.hit_points, party.hit_point_maximum(member.id),
                         member.vitals.dead};
    if (member.vitals.dead)
    {
        result.conditions.push_back(text(N_("Dead")));
    }
    else if (member.vitals.hit_points <= 0)
    {
        result.conditions.push_back(text(N_("Unconscious")));
    }
    if (!member.vitals.description.empty())
    {
        result.conditions.push_back(translated(member.vitals.description));
    }
    for (const auto &effect : party.status_effects(member.id))
    {
        result.conditions.push_back(effect.name);
    }
    result.glance.push_back(fact(N_("Party funds"), money(party.purse_gold(), game)));
    if (party.uses_personal_wealth())
    {
        result.glance.push_back(
            fact(N_("Personal money"),
                 money(gold_value(member.personal_wealth, party.coin_rates()), game)));
    }
    const auto phases =
        krynn_game(game)
            ? original::krynn_moons(original::krynn_calendar_day(party.state().time_minutes)).phases
            : numbers_of(sheet).krynn_moon_phases;
    result.campaign = campaign_details(sheet, phases);
    return result;
}

CharacterSheet character_sheet(const rules::RulesModule &rules, const Character &character)
{
    const auto &sheet = character.sheet();
    const auto &numbers = numbers_of(sheet);
    const auto game = original::game_of(sheet.identity);
    rules::VitalState vitals;
    vitals.hit_points = sheet.hit_points;
    Subject subject{rules,
                    display_of(rules),
                    sheet,
                    sheet,
                    {},
                    {},
                    vitals,
                    static_cast<unsigned>(std::max(numbers.experience, 0)),
                    rules.memorized_spells(sheet, vitals),
                    {}};
    for (const auto &item : character.inventory().items())
    {
        if (is_usable_weapon(rules, sheet, item.definition_id))
        {
            subject.carried_weapons.push_back({translated(item.name), {item.definition_id}});
        }
    }
    auto result = sections(subject);
    result.hit_points = {sheet.hit_points, sheet.hit_points, false};
    result.glance.push_back(fact(N_("Money"), money(numbers.gold, game)));
    if (numbers.platinum > 0)
    {
        result.glance.push_back(fact(N_("Platinum"), grouped(numbers.platinum)));
    }
    result.campaign = campaign_details(sheet, numbers.krynn_moon_phases);
    return result;
}
} // namespace presentation::character_sheet
