#include "opengold/original_class_facts.h"
#include <algorithm>

namespace opengold::original
{
namespace
{
using rules::CreationField;

void widen(Range &range, int value, bool first)
{
    range.least = first ? value : std::min(range.least, value);
    range.most = first ? value : std::max(range.most, value);
}

// The deities the draft's class and alignment may take; one empty ID when
// its class takes none.
std::vector<std::string> deities_for(const rules::CharacterRules &rules,
                                     const rules::CharacterDraft &draft)
{
    std::vector<std::string> deities;
    for (const auto &deity : rules.choices(CreationField::background))
    {
        if (rules.allows(draft, CreationField::background, deity.id))
        {
            deities.push_back(deity.id);
        }
    }
    if (deities.empty())
    {
        deities.emplace_back();
    }
    return deities;
}
} // namespace

bool trains_one_class_a_visit(GoldBoxGame game) noexcept
{
    return game == GoldBoxGame::curse_of_the_azure_bonds ||
           game == GoldBoxGame::gateway_to_the_savage_frontier ||
           game == GoldBoxGame::treasures_of_the_savage_frontier;
}

bool armor_bars_human_magic(GoldBoxGame game) noexcept
{
    // Every game from Curse to Death Knights on the Gold Box engine (their
    // magic.pas, ClassCanCastSpell, and viewchar.pas, UseItem); Pool of
    // Radiance, Dark Queen and Unlimited Adventures have neither rule.
    switch (game)
    {
    case GoldBoxGame::curse_of_the_azure_bonds:
    case GoldBoxGame::gateway_to_the_savage_frontier:
    case GoldBoxGame::secret_of_the_silver_blades:
    case GoldBoxGame::pools_of_darkness:
    case GoldBoxGame::treasures_of_the_savage_frontier:
    case GoldBoxGame::champions_of_krynn:
    case GoldBoxGame::death_knights_of_krynn:
        return true;
    default:
        return false;
    }
}

TurningUndead turning_undead(GoldBoxGame game) noexcept
{
    // As the fight's own test reads the games (combat_session.cpp, may_turn):
    // Secret has no turning, and Pool, Curse and Champions no paladin's.
    switch (game)
    {
    case GoldBoxGame::secret_of_the_silver_blades:
        return {false, 0};
    case GoldBoxGame::pool_of_radiance:
    case GoldBoxGame::curse_of_the_azure_bonds:
    case GoldBoxGame::champions_of_krynn:
        return {true, 0};
    default:
        return {true, 3};
    }
}

int backstab_multiple(int thief_level, GoldBoxGame game) noexcept
{
    // (thief level - 1) div 4 + 2 (combat_session.cpp, make_attack); Pools of
    // Darkness, Treasures, Dark Queen and Unlimited Adventures by 5 at most.
    const int multiple = (thief_level - 1) / 4 + 2;
    const bool capped = vga_engine(game) || game == GoldBoxGame::unlimited_adventures;
    return capped ? std::min(multiple, 5) : multiple;
}

NewCharacterFacts new_character_facts(const rules::CharacterRules &rules,
                                      rules::CharacterDraft draft)
{
    // The lowest and the highest roll of every ability; creation raises and
    // lowers them to what the race and class allow.
    static constexpr std::array<int, 2> extreme_rolls{3, 18};
    NewCharacterFacts facts;
    bool first = true;
    for (const auto &alignment : rules.choices(CreationField::alignment))
    {
        draft.alignment = alignment.id;
        draft.background.clear();
        bool taken = false;
        for (const auto &deity : deities_for(rules, draft))
        {
            draft.background = deity;
            if (!rules.allows(draft, CreationField::alignment, alignment.id))
            {
                continue;
            }

            taken = true;
            RandomState random{1};
            rules.roll_in_place(draft, random);
            for (const int roll : extreme_rolls)
            {
                rules::AbilityArray<int> rolls{};
                for (const auto ability : rules::all_abilities)
                {
                    rolls[ability] = roll;
                }
                rules.set_rolled_scores(draft, rolls);
                const auto sheet = rules.evaluate(draft, rules::NameRequirement::optional);
                const auto &numbers = *sheet.original;
                for (std::size_t slot = 0; slot < class_slot_count; ++slot)
                {
                    widen(facts.levels[slot], numbers.class_levels[slot], first);
                }
                widen(facts.experience, numbers.experience, first);
                widen(facts.platinum, numbers.platinum, first);
                for (const auto ability : rules::all_abilities)
                {
                    facts.lowest_scores[ability] =
                        first ? sheet.scores[ability]
                              : std::min(facts.lowest_scores[ability], sheet.scores[ability]);
                }
                first = false;
            }
        }
        if (taken)
        {
            facts.alignments.push_back(alignment.id);
        }
    }
    return facts;
}
} // namespace opengold::original
