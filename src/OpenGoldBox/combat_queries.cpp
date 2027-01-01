#include "combat_queries.h"

#include "command_verbs.h"
#include "message_id.h"
#include "opengold/original_game.h"
#include <algorithm>
#include <cstdlib>
#include <limits>

namespace presentation
{
using opengold::rules::Cell;
using opengold::rules::CombatantView;
using opengold::rules::Command;
using opengold::rules::EntityId;
using opengold::rules::Side;
using opengold::rules::Snapshot;

namespace
{
// The step off the battlefield, which flees the fight, as in the original.
ArrowKeyStep flight_step(std::span<const Command> offered, Cell destination)
{
    const auto flee = std::ranges::find_if(offered,
                                           [&](const Command &command)
                                           {
                                               return command.verb == "flee" &&
                                                      command.destination == destination;
                                           });

    if (flee != offered.end())
    {
        return {.command = &*flee};
    }

    return {
        .refusal = N_(
            "You cannot run off the battlefield now: an enemy is faster, you have no movement left, or you must stay.")};
}

// The step into an enemy's square, which attacks it.
ArrowKeyStep attack_step(std::span<const Command> offered, const CombatantView &mover,
                         EntityId enemy)
{
    const auto attack = std::ranges::find_if(offered,
                                             [&](const Command &command)
                                             {
                                                 return command.verb == "melee" &&
                                                        command.actor == mover.id &&
                                                        command.target == enemy;
                                             });

    if (attack != offered.end())
    {
        return {.command = &*attack};
    }

    return {.refusal = mover.action ? N_("That enemy cannot be attacked from this square.")
                                    : N_("This character has already used their action.")};
}

// Whether the screen shows a creature in the square.
bool shows_creature_at(const Snapshot &state, Cell cell, bool block_downed_monsters)
{
    return std::ranges::any_of(
        state.combatants,
        [&](const CombatantView &actor)
        {
            return !actor.dead && !hides_downed_monster(state, actor, block_downed_monsters) &&
                   opengold::rules::covers(actor.cell, actor.footprint, cell);
        });
}
} // namespace

const CombatantView *combatant_of(const Snapshot &snapshot, EntityId id)
{
    const auto found = std::ranges::find(snapshot.combatants, id, &CombatantView::id);
    return found == snapshot.combatants.end() ? nullptr : &*found;
}

bool pool_of_radiance_downed_enemy(const Snapshot &state, const CombatantView &actor)
{
    return actor.side == Side::opposition && !actor.conscious && actor.hit_points <= 0 &&
           state.identity.module == opengold::original::identity().module &&
           opengold::original::game_of(state.identity) == opengold::GoldBoxGame::pool_of_radiance;
}

bool hides_downed_monster(const Snapshot &state, const CombatantView &actor,
                          bool block_downed_monsters)
{
    return !block_downed_monsters && pool_of_radiance_downed_enemy(state, actor);
}

bool original_downed_member(const Snapshot &state, const CombatantView &actor)
{
    return actor.side == Side::party && !actor.conscious && actor.hit_points <= 0 &&
           state.identity.module == opengold::original::identity().module;
}

bool has_fallen(const Snapshot &before, const CombatantView &previous, const Snapshot &after,
                const CombatantView &actor)
{
    if (pool_of_radiance_downed_enemy(after, actor))
    {
        return !pool_of_radiance_downed_enemy(before, previous);
    }

    return (actor.dead && !previous.dead) ||
           (original_downed_member(after, actor) && !original_downed_member(before, previous));
}

bool fell_during(const Snapshot &before, const Snapshot &after)
{
    return std::ranges::any_of(after.combatants,
                               [&](const CombatantView &actor)
                               {
                                   const auto *previous = combatant_of(before, actor.id);
                                   return previous && has_fallen(before, *previous, after, actor);
                               });
}

ArrowKeyStep arrow_key_step(const Snapshot &state, std::span<const Command> offered,
                            EntityId selected, Cell direction, bool block_downed_monsters)
{
    if (state.outcome != opengold::rules::Outcome::ongoing)
    {
        return {};
    }

    if (state.reaction_pending)
    {
        return {.refusal =
                    N_("Resolve the opportunity attack or decline the reaction before moving.")};
    }

    if (state.actor != selected)
    {
        return {.refusal = N_("It is not the selected character's turn.")};
    }

    const auto *mover = combatant_of(state, selected);

    if (!mover || mover->side != Side::party)
    {
        return {};
    }

    const Cell destination{mover->cell.x + direction.x, mover->cell.y + direction.y};

    if (!state.battlefield.contains(destination))
    {
        return flight_step(offered, destination);
    }

    const auto enemy = std::ranges::find_if(
        state.combatants,
        [&](const CombatantView &actor)
        {
            // A downed body does not stop a step into its square in any game,
            // whether or not the screen still shows it.
            const bool passable_body =
                !block_downed_monsters && !actor.conscious && actor.hit_points <= 0;
            return actor.side != mover->side && !actor.dead && !passable_body &&
                   opengold::rules::covers(actor.cell, actor.footprint, destination);
        });

    if (enemy != state.combatants.end())
    {
        return attack_step(offered, *mover, enemy->id);
    }

    const auto move = std::ranges::find_if(offered,
                                           [&](const Command &command)
                                           {
                                               return command.verb == "move" &&
                                                      command.actor == selected &&
                                                      command.destination == destination;
                                           });

    if (move != offered.end())
    {
        return {.command = &*move};
    }

    if (shows_creature_at(state, destination, block_downed_monsters))
    {
        return {.refusal = N_("That square is occupied.")};
    }

    if (opengold::rules::blocks_movement(state.battlefield.at(destination)))
    {
        return {.refusal = N_("That square is blocked by terrain.")};
    }

    return {.refusal =
                N_("That square is out of movement range. End the turn or use Dash if available.")};
}

std::vector<Cell> offered_squares(std::span<const Command> offered, std::string_view mode)
{
    std::vector<Cell> cells;

    if (!aims_square(mode))
    {
        return cells;
    }

    for (const auto &command : offered)
    {
        if (command.verb == mode)
        {
            cells.push_back(command.destination);
        }
    }

    return cells;
}

const Command *square_command(std::span<const Command> offered, std::string_view mode, Cell cell)
{
    if (!aims_square(mode))
    {
        return nullptr;
    }

    const auto found =
        std::ranges::find_if(offered,
                             [&](const Command &command)
                             {
                                 return command.verb == mode && command.destination == cell;
                             });

    return found == offered.end() ? nullptr : &*found;
}

std::optional<Cell> first_square_cell(const Snapshot &state, std::span<const Cell> cells,
                                      std::string_view mode)
{
    if (cells.empty())
    {
        return std::nullopt;
    }

    const auto *actor = combatant_of(state, state.actor);

    if (!actor)
    {
        return cells.front();
    }

    const auto distance_from_actor = [&](Cell cell)
    {
        return std::max(std::abs(cell.x - actor->cell.x), std::abs(cell.y - actor->cell.y));
    };

    std::optional<Cell> nearest;
    int nearest_distance = std::numeric_limits<int>::max();

    for (const auto &enemy : state.combatants)
    {
        if (mode != "launch" || enemy.side == actor->side || enemy.dead || enemy.fled ||
            std::ranges::find(cells, enemy.cell) == cells.end())
        {
            continue;
        }

        if (const int distance = distance_from_actor(enemy.cell); distance < nearest_distance)
        {
            nearest = enemy.cell;
            nearest_distance = distance;
        }
    }

    return nearest ? *nearest : *std::ranges::min_element(cells, {}, distance_from_actor);
}

Cell next_square_cell(std::span<const Cell> cells, const opengold::rules::Battlefield &board,
                      Cell from, Cell direction)
{
    for (Cell at{from.x + direction.x, from.y + direction.y}; board.contains(at);
         at = {at.x + direction.x, at.y + direction.y})
    {
        if (std::ranges::find(cells, at) != cells.end())
        {
            return at;
        }
    }

    return from;
}
} // namespace presentation
