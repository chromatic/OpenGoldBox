#ifndef OPENGOLD_COMBAT_GEOMETRY_H
#define OPENGOLD_COMBAT_GEOMETRY_H
#include "opengold/rules.h"
#include <vector>

// Square arithmetic over a fight's public state, shared by the combat adapter
// (combat_demo.cpp) and the computer player (combat_player.cpp). Nothing here
// rolls dice or changes a fight.
namespace opengold::combat_geometry
{
// The squares a combatant fills.
[[nodiscard]] std::vector<rules::Cell> squares_of(const rules::CombatantView &a);

// The fight's combatant of that id; null when it has none.
[[nodiscard]] const rules::CombatantView *find_combatant(const rules::Snapshot &state,
                                                         rules::EntityId id);

// Whether a creature can step from one square to the other: they touch, and no
// obstacle stands at the corner a diagonal step cuts.
[[nodiscard]] bool steps_between(const rules::Battlefield &board, rules::Cell from, rules::Cell to);

// The open squares that can be walked to, nearest first, and each square's
// steps from the nearest start (`unreached` where no way leads).
struct Reach
{
    static constexpr int unreached = 10000;
    std::vector<rules::Cell> squares;
    std::vector<int> steps;
};

// `blocked` are squares no way leads through; empty for none.
[[nodiscard]] Reach reach_from(const rules::Battlefield &board,
                               const std::vector<rules::Cell> &starts,
                               const std::vector<bool> &blocked = {});

// Squares from `cell` to the nearest square `a` fills: 1 when beside it.
[[nodiscard]] int squares_from(rules::Cell cell, const rules::CombatantView &a);

// Squares between the nearest squares two combatants fill: 1 when beside.
[[nodiscard]] int squares_apart(const rules::CombatantView &a, const rules::CombatantView &b);

// Whether any square `a` fills is one of `cells`.
[[nodiscard]] bool in_cells(const std::vector<rules::Cell> &cells, const rules::CombatantView &a);

// Whether any of `viewer`'s squares has a line of sight to any of `seen`'s.
[[nodiscard]] bool sees(const rules::Battlefield &board, const rules::CombatantView &viewer,
                        const rules::CombatantView &seen);
} // namespace opengold::combat_geometry
#endif
