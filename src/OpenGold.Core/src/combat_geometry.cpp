#include "combat_geometry.h"
#include <algorithm>
#include <cstdlib>
#include <limits>

namespace opengold::combat_geometry
{
using namespace rules;

std::vector<Cell> squares_of(const CombatantView &a)
{
    return squares_of(a.cell, a.footprint);
}

const CombatantView *find_combatant(const Snapshot &state, EntityId id)
{
    const auto found = std::ranges::find(state.combatants, id, &CombatantView::id);
    return found == state.combatants.end() ? nullptr : &*found;
}

bool steps_between(const Battlefield &board, Cell from, Cell to)
{
    return std::max(std::abs(from.x - to.x), std::abs(from.y - to.y)) == 1 &&
           (from.x == to.x || from.y == to.y ||
            (board.at({from.x, to.y}) != Terrain::obstacle &&
             board.at({to.x, from.y}) != Terrain::obstacle));
}

Reach reach_from(const Battlefield &board, const std::vector<Cell> &starts,
                 const std::vector<bool> &blocked)
{
    const auto index = [&](Cell p)
    {
        return static_cast<std::size_t>(p.y * board.width + p.x);
    };
    Reach reach{{}, std::vector<int>(board.terrain.size(), Reach::unreached)};
    for (const auto start : starts)
    {
        if (board.contains(start) && reach.steps[index(start)] != 0)
        {
            reach.steps[index(start)] = 0;
            reach.squares.push_back(start);
        }
    }
    // The squares found so far are also the ones still to walk on from.
    for (std::size_t n = 0; n < reach.squares.size(); ++n)
    {
        const auto from = reach.squares[n];
        for (int y = -1; y <= 1; ++y)
        {
            for (int x = -1; x <= 1; ++x)
            {
                const Cell next{from.x + x, from.y + y};
                if (board.at(next) == Terrain::obstacle || !steps_between(board, from, next) ||
                    (!blocked.empty() && blocked[index(next)]) ||
                    reach.steps[index(next)] != Reach::unreached)
                {
                    continue;
                }
                reach.steps[index(next)] = reach.steps[index(from)] + 1;
                reach.squares.push_back(next);
            }
        }
    }
    return reach;
}

// Squares from `cell` to the nearest square `a` fills: 1 when beside it.
int squares_from(Cell cell, const CombatantView &a)
{
    const int across =
        std::max({0, a.cell.x - cell.x, cell.x - (a.cell.x + a.footprint.width - 1)});
    const int down = std::max({0, a.cell.y - cell.y, cell.y - (a.cell.y + a.footprint.height - 1)});
    return std::max(across, down);
}

// Squares between the nearest squares two combatants fill: 1 when beside.
int squares_apart(const CombatantView &a, const CombatantView &b)
{
    int nearest = std::numeric_limits<int>::max();
    for (const auto square : squares_of(a))
    {
        nearest = std::min(nearest, squares_from(square, b));
    }
    return nearest;
}

// Whether any square `a` fills is one of `cells`.
bool in_cells(const std::vector<Cell> &cells, const CombatantView &a)
{
    const auto squares = squares_of(a);
    return std::any_of(squares.begin(), squares.end(),
                       [&](Cell square)
                       {
                           return std::find(cells.begin(), cells.end(), square) != cells.end();
                       });
}

// Whether any of `viewer`'s squares has a line of sight to any of `seen`'s.
bool sees(const Battlefield &board, const CombatantView &viewer, const CombatantView &seen)
{
    for (const auto from : squares_of(viewer))
    {
        for (const auto to : squares_of(seen))
        {
            if (rules::has_line_of_sight(board, from, to))
            {
                return true;
            }
        }
    }
    return false;
}
} // namespace opengold::combat_geometry
