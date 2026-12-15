#include "sheet_display.h"
#include "camp_magic.h"
#include "combat_session.h"
#include "opengold/original.h"
#include "opengold/original_spells.h"
#include "rules_module.h"

#include <algorithm>
#include <iterator>

namespace opengold::original
{
using namespace rules;

namespace
{
// An item's place among `carried`, which the gear's keys share.
std::optional<std::size_t> position(std::span<const CarriedItem> carried, const CarriedItem *item)
{
    return item ? std::optional<std::size_t>{static_cast<std::size_t>(item - carried.data())}
                : std::nullopt;
}

void add_bonus(std::vector<AttackBonus> &bonuses, AttackBonusSource source, int amount)
{
    if (amount != 0)
    {
        bonuses.push_back({source, amount});
    }
}

DamageDice dice_of(const AttackForm &form)
{
    return {form.dice, form.sides, form.modifier};
}
} // namespace

// The original keeps each part as what it adds to 60 less the Armor Class
// (charhlp.pas, AddItemArmorAdjust), so a part here is its negative and the
// armor's is 60 less its own.
ArmorClassParts sheet_armor_class_parts(const CharacterSheet &sheet,
                                        std::span<const CarriedItem> carried)
{
    CombatantBreakdown breakdown;
    const auto combatant = character_combatant(sheet, carried, &breakdown);
    const auto &adjustments = breakdown.armor_adjustments;
    ArmorClassParts parts;
    parts.dexterity = -adjustments[0];
    parts.shield = -adjustments[1];
    parts.other_items = -adjustments[2];
    parts.ring = -adjustments[3];
    parts.armor = 60 - adjustments[4];
    parts.armor_item = position(carried, breakdown.armor);
    parts.shield_item = position(carried, breakdown.shield);
    parts.armor_class = combatant.armor_class;
    return parts;
}

AttackDisplay sheet_attack(const CharacterSheet &sheet, std::span<const CarriedItem> carried)
{
    CombatantBreakdown breakdown;
    const auto combatant = character_combatant(sheet, carried, &breakdown);
    AttackDisplay attack;
    attack.weapon = position(carried, breakdown.weapon);
    attack.base_thac0 = breakdown.base_thac0;
    attack.thac0 = combatant.thac0;
    using Source = AttackBonusSource;
    add_bonus(attack.hit_bonuses, Source::strength, breakdown.strength_to_hit);
    add_bonus(attack.hit_bonuses, Source::dexterity, breakdown.dexterity_to_hit);
    add_bonus(attack.hit_bonuses, Source::race_weapon_skill, breakdown.race_skill_to_hit);
    add_bonus(attack.hit_bonuses, Source::kender_hoopak, breakdown.hoopak_to_hit);
    add_bonus(attack.hit_bonuses, Source::enchantment, breakdown.enchantment_to_hit);
    add_bonus(attack.hit_bonuses, Source::ammunition, breakdown.ammunition_to_hit);
    add_bonus(attack.damage_bonuses, Source::strength, breakdown.strength_damage);
    add_bonus(attack.damage_bonuses, Source::enchantment, breakdown.enchantment_damage);
    add_bonus(attack.damage_bonuses, Source::ammunition, breakdown.ammunition_damage);
    attack.damage_bonus =
        breakdown.strength_damage + breakdown.enchantment_damage + breakdown.ammunition_damage;
    attack.small_medium = dice_of(combatant.attacks[0]);
    attack.large = dice_of(combatant.large_attack.value_or(combatant.attacks[0]));
    attack.attacks_per_two_rounds = combatant.attacks[0].rate_per_two_rounds;
    if (combatant.missile)
    {
        attack.range = combatant.missile->range;
        // A weapon that also strikes in melee keeps its melee rate there
        // (Missile::throwable); one that only shoots has its own.
        attack.missile_only = !combatant.missile->throwable;
        if (attack.missile_only)
        {
            attack.attacks_per_two_rounds = combatant.missile->rate_per_two_rounds;
        }
    }
    return attack;
}

// What a script's saving throw counts (RollSavingThrow): the save bonus of
// the items readied and the saver's own modifier, with no element, no caster
// and no Prayer, which belong to one harm and not to the character. A
// natural 1 fails and a natural 20 saves (makes_saving_throw), which bound
// the target.
std::array<SavingThrowDisplay, 5> sheet_saving_throws(const CharacterSheet &sheet,
                                                      std::span<const CarriedItem> carried,
                                                      const VitalState &state)
{
    auto saver = character_combatant(sheet, carried);
    std::ranges::copy(conditions_of(sheet, state), std::back_inserter(saver.effects));
    const auto game = game_of(sheet.identity);
    // In the sheet's order, by the place each is stored at (Save).
    static constexpr std::array<std::pair<SavingThrow, Save>, 5> order{
        {{SavingThrow::paralysis_poison_death, Save::paralysis_poison_death},
         {SavingThrow::rod_staff_wand, Save::rod_staff_wand},
         {SavingThrow::petrification_polymorph, Save::petrification_polymorph},
         {SavingThrow::breath_weapon, Save::breath_weapon},
         {SavingThrow::spell, Save::spell}}};
    std::array<SavingThrowDisplay, 5> rows{};
    for (std::size_t at = 0; at < order.size(); ++at)
    {
        const auto stored = static_cast<std::size_t>(order[at].second);
        auto &row = rows[at];
        row.kind = order[at].first;
        row.base = saver.saving_throws[stored];
        row.roll_bonus = saver.save_bonus + detail::saving_throw_modifier(
                                                saver, static_cast<int>(stored), 0, 0, game, false);
        row.target = std::clamp(row.base - row.roll_bonus, 2, 20);
    }
    return rows;
}

std::optional<ThiefSkillDisplay> sheet_thief_skills(const CharacterSheet &sheet,
                                                    std::span<const CarriedItem> carried)
{
    const auto worn = worn_sheet(sheet, carried);
    const auto &numbers = original_numbers(worn);
    const bool thief = level_in(active_class_levels(numbers), ClassSlot::thief) > 0 ||
                       std::ranges::any_of(numbers.thief_skills,
                                           [](int chance)
                                           {
                                               return chance > 0;
                                           });
    return thief ? std::optional<ThiefSkillDisplay>{numbers.thief_skills} : std::nullopt;
}

std::vector<SpellListDisplay> sheet_spell_lists(const CharacterSheet &sheet,
                                                std::span<const CarriedItem> carried,
                                                std::span<const std::string> memorized)
{
    const auto worn = worn_sheet(sheet, carried);
    const auto &numbers = original_numbers(worn);
    const auto game = game_of(sheet.identity);

    struct List
    {
        SpellClass caster;
        ClassSlot slot;
        const std::array<int, 9> &slots;
    };

    const std::array<List, 3> lists{
        {{SpellClass::cleric, ClassSlot::cleric, numbers.cleric_slots},
         {SpellClass::druid, ClassSlot::druid, numbers.druid_slots},
         {SpellClass::magic_user, ClassSlot::magic_user, numbers.magic_user_slots}}};
    std::vector<SpellListDisplay> shown;
    for (const auto &list : lists)
    {
        SpellListDisplay display{
            std::string(class_slot_id(list.slot)),
            {"{class}", {{"class", std::string(class_slot_label(list.slot)), true}}, {}, {}},
            {}};
        for (std::size_t at = 0; at < list.slots.size(); ++at)
        {
            SpellLevelDisplay level{static_cast<int>(at) + 1, 0, list.slots[at], {}};
            for (const auto &id : memorized)
            {
                const auto number = spell_number(id, game);
                const auto *known = number ? spell(*number, game) : nullptr;
                if (!known || known->caster_class != list.caster || known->level != level.level)
                {
                    continue;
                }
                ++level.used;
                const auto base = spell_id(*number);
                const auto same = std::ranges::find(level.spells, base, &MemorizedSpell::id);
                if (same != level.spells.end())
                {
                    ++same->copies;
                }
                else
                {
                    level.spells.push_back(
                        {base,
                         {"{spell}", {{"spell", std::string(known->name), true}}, {}, {}},
                         1});
                }
            }
            if (level.capacity > 0 || level.used > 0)
            {
                display.levels.push_back(std::move(level));
            }
        }
        if (!display.levels.empty())
        {
            shown.push_back(std::move(display));
        }
    }
    return shown;
}
} // namespace opengold::original
