#include "opengold/original_game.h"
#include "history_entries.h"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

namespace opengold::original
{
namespace
{
struct Edition
{
    GoldBoxGame game{};
    std::string_view name;
};

// Each game and the name its identity carries: one table, read both ways.
// Pool of Radiance comes first, as what any other game or name falls back to.
constexpr std::array<Edition, 12> editions{{
    {GoldBoxGame::pool_of_radiance, "pool-of-radiance-1.3"},
    {GoldBoxGame::curse_of_the_azure_bonds, "curse-of-the-azure-bonds"},
    {GoldBoxGame::secret_of_the_silver_blades, "secret-of-the-silver-blades"},
    {GoldBoxGame::gateway_to_the_savage_frontier, "gateway-to-the-savage-frontier"},
    {GoldBoxGame::pools_of_darkness, "pools-of-darkness"},
    {GoldBoxGame::treasures_of_the_savage_frontier, "treasures-of-the-savage-frontier"},
    {GoldBoxGame::unlimited_adventures, "unlimited-adventures"},
    {GoldBoxGame::champions_of_krynn, "champions-of-krynn"},
    {GoldBoxGame::death_knights_of_krynn, "death-knights-of-krynn"},
    {GoldBoxGame::dark_queen_of_krynn, "dark-queen-of-krynn"},
    {GoldBoxGame::countdown_to_doomsday, "countdown-to-doomsday"},
    {GoldBoxGame::matrix_cubed, "matrix-cubed"},
}};
} // namespace

rules::Identity identity(GoldBoxGame game)
{
    const auto found = std::ranges::find(editions, game, &Edition::game);
    const auto name = found != editions.end() ? found->name : editions.front().name;
    return {"opengold.original", "0.1.0", std::string(name)};
}

GoldBoxGame game_of(const rules::Identity &identity)
{
    const auto found =
        std::ranges::find(editions, std::string_view(identity.content), &Edition::name);
    return found != editions.end() ? found->game : editions.front().game;
}

rules::AdvancementChoice romance_refused()
{
    rules::AdvancementChoice change;
    change.rules_data = std::string(history::romance_refused_entry);
    return change;
}
} // namespace opengold::original
