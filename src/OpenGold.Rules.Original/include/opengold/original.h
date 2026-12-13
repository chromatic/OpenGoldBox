#ifndef OPENGOLD_ORIGINAL_H
#define OPENGOLD_ORIGINAL_H
#include "opengold/character_rules.h"
#include "opengold/original_combat.h"
#include "opengold/original_game.h"
#include "opengold/original_rules.h"
#include <memory>
#include <span>
#include <string_view>

// The original rules as a rules module the game plays by
// (docs/CAMPAIGN-GUIDE.md). Core never includes this header: it reaches the
// module through the rules interface (docs/PROJECT-REFERENCE.md).
namespace opengold::original
{
// Character creation under a game's original rules, with this aging rule.
[[nodiscard]] std::unique_ptr<rules::CharacterRules>
character_rules(Aging aging = default_aging, GoldBoxGame game = GoldBoxGame::pool_of_radiance);

// Race-specific changes to the rolls, before age, limits and class minimums.
[[nodiscard]] rules::AbilityArray<int> creation_adjustments(std::string_view race_id);

// The individual classes of a D&D creation choice, in the game's order.
[[nodiscard]] std::span<const ClassSlot> creation_classes(std::string_view profession_id);

// Creation under Unlimited Adventures' rules for a design whose characters
// start with `start`.
[[nodiscard]] std::unique_ptr<rules::CharacterRules> design_character_rules(Aging aging,
                                                                            StartingStock start);

// The original rules as the module the game's fights and party run through.
[[nodiscard]] std::unique_ptr<rules::RulesModule> rules_module(Content content = {});
} // namespace opengold::original
#endif
