#ifndef OPENGOLD_LOOT_KNAPSACK_H
#define OPENGOLD_LOOT_KNAPSACK_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace opengold
{
// The weight and the records a carrier still has room for, and the weight it
// carries already. The first and the last make its carrying limit.
struct LootCarrier
{
    unsigned weight;
    unsigned pack_slots;
    unsigned carried{};
};

enum class LootPriority
{
    ordinary,
    unidentified_magic,
    identified_magic,
    valuables,
};

struct LootCandidate
{
    unsigned weight;
    unsigned sale_value;
    // One bit per carrier. Unknown restrictions do not set class_restricted.
    std::uint8_t eligible;
    bool class_restricted;
    LootPriority priority{LootPriority::ordinary};
};

struct LootPlacement
{
    std::size_t item;
    std::size_t carrier;
};

// Native packs that combine stacks use their normal pickup logic against a
// copy of the pack. Undo one successful placement on each backtrack.
struct LootPacking
{
    std::function<bool(LootPlacement)> place;
    std::function<void()> undo;
};

// Pickups in executable order. Prefer higher loot tiers. When comparing price
// per pound, prefer more items of each ratio in descending order. Break ties
// by sale value, class matches and items, then even out the carried loads. If the search limit is
// reached, return the best feasible plan so far. The default packs use additive
// weight and record limits. A custom pack tests admission against its own rules.
// Cancellation discards the plan. The optional flag must outlive the search.
[[nodiscard]] std::vector<LootPlacement>
assign_loot(std::span<const LootCandidate> items, std::span<const LootCarrier> carriers,
            bool eligible_only, const LootPacking *packing = nullptr,
            const std::atomic_bool *stop = nullptr, bool prefer_value_density = false);
} // namespace opengold

#endif
