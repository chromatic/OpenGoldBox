#pragma once

#include "opengold/gold_box_game.h"
#include "opengold/rules.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

namespace opengold::por
{
struct TourSnapshot;

void log_hazard_rolls(TourSnapshot &snapshot, bool original,
                      const rules::HazardAttackResult &result, const rules::HazardAttack &hazard,
                      const std::string &name);

// The original's saving throws (paralysis, poison or death; petrification or
// polymorph; rod, staff or wand; breath weapon; spell) as SRD abilities, and
// the DC of one with no bonus (MENDOR-1).
inline constexpr std::array original_save_abilities{
    rules::Ability::constitution, rules::Ability::constitution, rules::Ability::dexterity,
    rules::Ability::dexterity, rules::Ability::wisdom};
inline constexpr int original_save_dc = 13;

// Arrow volleys come from Norris the Gray's hidden kobold archers: each arrow is
// an attack roll with the SRD 5.2.1 Kobold Warrior's +4 ranged bonus.
inline constexpr int hidden_archer_attack_bonus = 4;

// What a script's DAMAGE deals: the original names no damage type, which only
// the SRD's resistances need, nor what a volley throws.
struct ScriptDamage
{
    std::string_view type;
    std::string_view missile = "arrow";
};

// A call the list does not know: a volley's arrows, or a plain blow.
inline constexpr ScriptDamage unlisted_volley{"piercing"}, unlisted_blow{"bludgeoning"};

// What the DAMAGE at `address` of a game's script deals, by its story text.
[[nodiscard]] std::optional<ScriptDamage> listed_damage(GoldBoxGame game, unsigned script,
                                                        std::uint16_t address);
} // namespace opengold::por
