#include "opengold/loot_knapsack.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <numeric>
#include <tuple>
#include <utility>

namespace opengold
{
namespace
{
struct Score
{
    std::array<std::size_t, 3> priorities{};
    std::uint64_t value{};
    std::size_t eligible{};
    std::size_t count{};

    auto rank(std::size_t total) const
    {
        return std::tuple{priorities, value, count == total, eligible, count};
    }

    Score with(const LootCandidate &item, bool matches) const
    {
        auto next = *this;
        if (item.priority != LootPriority::ordinary)
        {
            ++next.priorities[static_cast<std::size_t>(LootPriority::valuables) -
                              static_cast<std::size_t>(item.priority)];
        }
        next.value += item.sale_value;
        next.eligible += matches;
        ++next.count;
        return next;
    }
};

class LootSearch
{
  public:
    LootSearch(std::span<const LootCandidate> items, std::span<const LootCarrier> carriers,
               bool eligible_only, const LootPacking *packing, const std::atomic_bool *stop,
               bool prefer_density)
        : items_(items), remaining_(carriers.begin(), carriers.end()), order_(items.size()),
          bounds_(items.size() + 1),
          density_group_(prefer_density ? items.size() : 0, items.size()), strict_(eligible_only),
          prefer_density_(prefer_density), packing_(packing), stop_(stop)
    {
        assert(carriers.size() <= 8);
        std::iota(order_.begin(), order_.end(), std::size_t{});
        if (!packing_)
        {
            // An item that fits no eligible pack now cannot fit after any pickup.
            // Keep it in items_ so the score still measures the whole loot pile.
            std::erase_if(
                order_,
                [&](std::size_t index)
                {
                    const auto &item = items_[index];
                    for (std::size_t carrier = 0; carrier < remaining_.size(); ++carrier)
                    {
                        const auto &space = remaining_[carrier];
                        if (space.pack_slots && item.weight <= space.weight &&
                            (!strict_ || !item.class_restricted || eligible(item, carrier)))
                        {
                            return false;
                        }
                    }
                    return true;
                });
        }
        const auto denser = [items, prefer_density](std::size_t left, std::size_t right)
        {
            const auto &a = items[left], &b = items[right];
            if (prefer_density && (!a.sale_value || !b.sale_value))
            {
                return a.sale_value > b.sale_value;
            }
            if ((a.weight == 0) != (b.weight == 0))
            {
                return a.weight == 0;
            }
            return std::uint64_t{a.sale_value} * b.weight > std::uint64_t{b.sale_value} * a.weight;
        };
        std::ranges::stable_sort(order_,
                                 [&](std::size_t left, std::size_t right)
                                 {
                                     const auto a = items[left].priority, b = items[right].priority;
                                     return a != b ? a > b : denser(left, right);
                                 });
        if (prefer_density_)
        {
            // Count each exact ratio separately, starting with the densest.
            // Adding together the ratio ranks would let several lesser items
            // outweigh one that is more valuable per pound.
            auto previous = items_.size();
            for (const auto index : order_)
            {
                if (items_[index].priority != LootPriority::ordinary || !items_[index].sale_value)
                {
                    continue;
                }
                if (previous == items_.size() || denser(previous, index))
                {
                    remaining_density_.push_back(0);
                }
                density_group_[index] = remaining_density_.size() - 1;
                ++remaining_density_.back();
                previous = index;
            }
            picked_density_.resize(remaining_density_.size());
            best_density_.resize(remaining_density_.size());
        }
        for (auto i = order_.size(); i > 0; --i)
        {
            const auto &item = items_[order_[i - 1]];
            bounds_[i - 1] = bounds_[i].with(item, item.class_restricted);
        }
    }

    std::vector<LootPlacement> solve()
    {
        if (stop_requested())
        {
            return {};
        }
        if (!packing_ && prove_relaxed_optimum())
        {
            return balanced(std::move(assignment_));
        }
        search(0, {});
        if (stop_requested())
        {
            return {};
        }
        return balanced(std::move(best_));
    }

  private:
    struct Load
    {
        std::uint64_t carried;
        std::uint64_t limit;
        unsigned pack_slots;
    };

    // Whether moving this weight brings the two shares of their limits closer
    // to the party's. The measure is the sum of carried² / limit, least when
    // every share is the same; both sides are whole numbers, so that equal
    // inputs always give equal results.
    static bool evens_out(const Load &from, const Load &to, std::uint64_t weight)
    {
        return weight && to.carried + weight <= to.limit &&
               (2 * to.carried + weight) * from.limit < (2 * from.carried - weight) * to.limit;
    }

    // Whether the item can change hands without losing a class match.
    bool keeps_match(const LootPlacement &held, std::size_t carrier) const
    {
        const auto &item = items_[held.item];
        return !item.class_restricted || eligible(item, carrier) || !eligible(item, held.carrier);
    }

    // Whether packs with rules of their own accept these pickups in order.
    bool packs_accept(const std::vector<LootPlacement> &pickups) const
    {
        if (!packing_)
        {
            return true;
        }
        const auto refused = std::ranges::find_if_not(pickups, packing_->place);
        for (auto placed = pickups.begin(); placed != refused; ++placed)
        {
            packing_->undo();
        }
        return refused == pickups.end();
    }

    std::vector<Load> starting_loads() const
    {
        std::vector<Load> loads;
        loads.reserve(remaining_.size());
        for (const auto &space : remaining_)
        {
            loads.push_back(
                {space.carried, std::uint64_t{space.carried} + space.weight, space.pack_slots});
        }
        return loads;
    }

    // Squared load divided by capacity, using the load share in basis points
    // to compare two assignments deterministically without rounding to pounds.
    static std::uint64_t imbalance(const std::vector<Load> &loads)
    {
        std::uint64_t score = 0;
        for (const auto &load : loads)
        {
            if (load.limit)
            {
                score += load.carried * (10'000 * load.carried / load.limit);
            }
        }
        return score;
    }

    // A single move or pair swap can get stuck if several pieces must move
    // together. Try packing the same choices heaviest first into the lightest
    // feasible load shares. Keep the incumbent if any item cannot be placed
    // or the complete reassignment gives a worse balance.
    bool repack_for_balance(std::vector<LootPlacement> &pickups, std::vector<Load> &loads) const
    {
        auto alternate = pickups;
        auto alternate_loads = starting_loads();
        std::ranges::stable_sort(alternate,
                                 [this](auto left, auto right)
                                 {
                                     return items_[left.item].weight > items_[right.item].weight;
                                 });
        for (auto &pickup : alternate)
        {
            if (stop_requested())
            {
                return false;
            }
            const auto weight = items_[pickup.item].weight;
            auto best = alternate_loads.size();
            for (std::size_t carrier = 0; carrier < alternate_loads.size(); ++carrier)
            {
                const auto &load = alternate_loads[carrier];
                if (!load.limit || !load.pack_slots || load.carried + weight > load.limit ||
                    !keeps_match(pickup, carrier))
                {
                    continue;
                }
                if (best == alternate_loads.size() ||
                    (load.carried + weight) * alternate_loads[best].limit <
                        (alternate_loads[best].carried + weight) * load.limit)
                {
                    best = carrier;
                }
            }
            if (best == alternate_loads.size())
            {
                return false;
            }
            pickup.carrier = best;
            alternate_loads[best].carried += weight;
            --alternate_loads[best].pack_slots;
        }
        if (imbalance(alternate_loads) >= imbalance(loads))
        {
            return false;
        }
        pickups = std::move(alternate);
        loads = std::move(alternate_loads);
        return true;
    }

    // Hands the chosen items round until no move of one item and no swap of
    // two makes the loads more even. Each step evens them out, so this ends.
    void refine_balance(std::vector<LootPlacement> &pickups, std::vector<Load> &loads) const
    {
        bool changed = true;
        while (changed)
        {
            changed = false;
            for (std::size_t index = 0; index < pickups.size(); ++index)
            {
                if (stop_requested())
                {
                    return;
                }
                const bool moved = move_to_even(pickups, index, loads);
                const bool swapped = swap_to_even(pickups, index, loads);
                changed = changed || moved || swapped;
            }
        }
    }

    std::vector<LootPlacement> balanced(std::vector<LootPlacement> pickups) const
    {
        auto loads = starting_loads();
        for (const auto &pickup : pickups)
        {
            loads[pickup.carrier].carried += items_[pickup.item].weight;
            --loads[pickup.carrier].pack_slots;
        }
        refine_balance(pickups, loads);
        // Pack rules such as native stack merging are stateful and already
        // checked by the ordinary reassignment pass.
        if (!packing_ && repack_for_balance(pickups, loads))
        {
            refine_balance(pickups, loads);
        }
        return stop_requested() ? std::vector<LootPlacement>{} : std::move(pickups);
    }

    bool move_to_even(std::vector<LootPlacement> &pickups, std::size_t index,
                      std::vector<Load> &loads) const
    {
        auto &pickup = pickups[index];
        const auto weight = items_[pickup.item].weight;
        bool moved = false;
        for (std::size_t to = 0; to < loads.size(); ++to)
        {
            const auto from = pickup.carrier;
            // Packs with rules of their own count their own records.
            if (to == from || !(packing_ || loads[to].pack_slots) || !keeps_match(pickup, to) ||
                !evens_out(loads[from], loads[to], weight))
            {
                continue;
            }
            pickup.carrier = to;
            if (!packs_accept(pickups))
            {
                pickup.carrier = from;
                continue;
            }
            loads[from].carried -= weight;
            ++loads[from].pack_slots;
            loads[to].carried += weight;
            --loads[to].pack_slots;
            moved = true;
        }
        return moved;
    }

    bool swap_to_even(std::vector<LootPlacement> &pickups, std::size_t index,
                      std::vector<Load> &loads) const
    {
        bool swapped = false;
        for (std::size_t other = index + 1; other < pickups.size(); ++other)
        {
            const bool first_is_heavier =
                items_[pickups[index].item].weight > items_[pickups[other].item].weight;
            auto &heavy = pickups[first_is_heavier ? index : other];
            auto &light = pickups[first_is_heavier ? other : index];
            const auto difference = items_[heavy.item].weight - items_[light.item].weight;
            auto &from = loads[heavy.carrier];
            auto &to = loads[light.carrier];
            if (heavy.carrier == light.carrier || !keeps_match(heavy, light.carrier) ||
                !keeps_match(light, heavy.carrier) || !evens_out(from, to, difference))
            {
                continue;
            }
            std::swap(heavy.carrier, light.carrier);
            if (!packs_accept(pickups))
            {
                std::swap(heavy.carrier, light.carrier);
                continue;
            }
            from.carried -= difference;
            to.carried += difference;
            swapped = true;
        }
        return swapped;
    }

    // Select the optimum for a shared weight limit first. If those exact
    // items can be assigned to real carriers with every eligible match the
    // relaxation assumed, the relaxed upper bound proves the assignment.
    // Limit the cost of this shortcut and fall back to the exact search.
    bool prove_relaxed_optimum()
    {
        std::vector<std::uint8_t> recipients(items_.size());
        std::uint64_t item_weight = 0, capacity = 0, pack_slots = 0;
        unsigned weight_unit = 0;
        for (const auto &space : remaining_)
        {
            capacity += space.pack_slots ? space.weight : 0;
            pack_slots += space.pack_slots;
        }
        for (std::size_t index = 0; index < items_.size(); ++index)
        {
            const auto &item = items_[index];
            std::uint8_t fits = 0;
            for (std::size_t carrier = 0; carrier < remaining_.size(); ++carrier)
            {
                const auto &space = remaining_[carrier];
                if (space.pack_slots && item.weight <= space.weight)
                {
                    fits = static_cast<std::uint8_t>(fits | (1U << carrier));
                }
            }
            const auto eligible_fits = static_cast<std::uint8_t>(fits & item.eligible);
            recipients[index] =
                item.class_restricted && (strict_ || eligible_fits) ? eligible_fits : fits;
            if (recipients[index])
            {
                item_weight += item.weight;
                weight_unit = std::gcd(weight_unit, item.weight);
            }
        }
        if (prefer_density_)
        {
            // The scalar price table below cannot prove a density ordering.
            // Taking every individually admissible item is optimal if we
            // can fit them all in the real packs with their preferred users.
            std::vector<std::size_t> selected;
            for (const auto index : order_)
            {
                if (recipients[index])
                {
                    selected.push_back(index);
                }
            }
            return item_weight <= capacity && selected.size() <= pack_slots &&
                   fit_heaviest_first(selected, recipients);
        }
        // Items in these records usually weigh whole pounds or tenths of a
        // pound. Only exact multiples of their common unit are attainable.
        weight_unit = std::max(weight_unit, 1U);
        const auto width = std::min(item_weight, capacity) / weight_unit + 1;
        if (width > 1'000'000 / (items_.size() + 1))
        {
            return false;
        }
        // Each row is the best possible score using its suffix of the item
        // list. A separate row prevents selecting the same item twice.
        const auto stride = static_cast<std::size_t>(width);
        std::vector<Score> table(stride * (items_.size() + 1));
        const auto matches = [&](std::size_t item)
        {
            return items_[item].class_restricted && (recipients[item] & items_[item].eligible);
        };
        for (auto row = items_.size(); row > 0; --row)
        {
            if (stop_requested())
            {
                return false;
            }
            const auto index = row - 1;
            const auto &item = items_[index];
            const auto scaled = item.weight / weight_unit;
            for (std::size_t weight = 0; weight < stride; ++weight)
            {
                const auto suffix = row * stride;
                auto score = table[suffix + weight];
                if (recipients[index] && scaled <= weight)
                {
                    const auto taken = table[suffix + weight - scaled].with(item, matches(index));
                    if (taken.rank(items_.size()) > score.rank(items_.size()))
                    {
                        score = taken;
                    }
                }
                table[suffix - stride + weight] = score;
            }
        }

        std::vector<std::size_t> selected;
        auto weight = stride - 1;
        for (std::size_t index = 0; index < items_.size(); ++index)
        {
            const auto &item = items_[index];
            const auto scaled = item.weight / weight_unit;
            if (recipients[index] && scaled <= weight &&
                table[(index + 1) * stride + weight - scaled]
                        .with(item, matches(index))
                        .rank(items_.size()) == table[index * stride + weight].rank(items_.size()))
            {
                selected.push_back(index);
                weight -= scaled;
            }
        }
        return fit_heaviest_first(selected, recipients);
    }

    bool fit_heaviest_first(std::vector<std::size_t> &selected,
                            const std::vector<std::uint8_t> &recipients)
    {
        std::ranges::stable_sort(selected,
                                 [this](auto left, auto right)
                                 {
                                     return items_[left].weight > items_[right].weight;
                                 });
        unsigned probes = 20'000;
        return fit_selected(selected, recipients, 0, probes);
    }

    bool fit_selected(const std::vector<std::size_t> &selected,
                      const std::vector<std::uint8_t> &recipients, std::size_t next,
                      unsigned &probes)
    {
        if (next == selected.size())
        {
            return true;
        }
        if (!probes || stop_requested())
        {
            return false;
        }
        --probes;
        const auto index = selected[next];
        const auto &item = items_[index];
        for (std::size_t carrier = 0; carrier < remaining_.size(); ++carrier)
        {
            auto &space = remaining_[carrier];
            if (!(recipients[index] & (1U << carrier)) || !space.pack_slots ||
                item.weight > space.weight)
            {
                continue;
            }
            space.weight -= item.weight;
            --space.pack_slots;
            assignment_.push_back({index, carrier});
            const bool fits = fit_selected(selected, recipients, next + 1, probes);
            space.weight += item.weight;
            ++space.pack_slots;
            if (fits)
            {
                return true;
            }
            assignment_.pop_back();
        }
        return false;
    }

    // Relax the separate bins to one shared pool and allow the last item to be
    // fractional. This can only raise the value of what remains attainable.
    std::uint64_t upper_value(std::size_t next) const
    {
        if (packing_ || bounds_[next].priorities != Score{}.priorities)
        {
            // Fractional weight is only a valid bound when the traversal is
            // ordered by the density of the score, and weights are additive.
            return bounds_[next].value;
        }
        std::uint64_t weight = 0, bound = 0;
        for (const auto &carrier : remaining_)
        {
            if (carrier.pack_slots)
            {
                weight += carrier.weight;
            }
        }
        for (std::size_t n = next; n < order_.size(); ++n)
        {
            const auto &item = items_[order_[n]];
            if (item.weight > weight)
            {
                return bound + weight * item.sale_value / item.weight;
            }
            weight -= item.weight;
            bound += item.sale_value;
        }
        return bound;
    }

    bool eligible(const LootCandidate &item, std::size_t carrier) const
    {
        return item.eligible & (1U << carrier);
    }

    // Equal remaining space and identical class restrictions make two
    // recipients interchangeable for the rest of the search.
    bool interchangeable(std::size_t first, std::size_t other, std::size_t next) const
    {
        if (packing_ || remaining_[first].weight != remaining_[other].weight ||
            remaining_[first].pack_slots != remaining_[other].pack_slots)
        {
            return false;
        }
        return std::ranges::none_of(std::span{order_}.subspan(next),
                                    [&](std::size_t index)
                                    {
                                        const auto &item = items_[index];
                                        return item.class_restricted &&
                                               eligible(item, first) != eligible(item, other);
                                    });
    }

    bool beats_best(const Score &score, bool optimistic = false) const
    {
        if (score.priorities != best_score_.priorities)
        {
            return score.priorities > best_score_.priorities;
        }
        for (std::size_t group = 0; group < picked_density_.size(); ++group)
        {
            const auto count =
                picked_density_[group] + (optimistic ? remaining_density_[group] : 0);
            if (count != best_density_[group])
            {
                return count > best_density_[group];
            }
        }
        return score.rank(items_.size()) > best_score_.rank(items_.size());
    }

    void search(std::size_t next, Score score)
    {
        if (search_done())
        {
            return;
        }
        --probes_left_;
        // Every visited assignment already fits. Keep the best one in case
        // the search runs out of probes before it can prove an optimum.
        if (beats_best(score))
        {
            best_score_ = score;
            best_density_ = picked_density_;
            best_ = assignment_;
        }
        // Optimistically everything remaining can be taken by a user.
        auto bound = bounds_[next];
        for (std::size_t tier = 0; tier < bound.priorities.size(); ++tier)
        {
            bound.priorities[tier] += score.priorities[tier];
        }
        bound.value = score.value + upper_value(next);
        bound.eligible += score.eligible;
        bound.count += score.count;
        if (next == order_.size() || !beats_best(bound, true))
        {
            return;
        }
        const auto item_index = order_[next];
        const auto &item = items_[item_index];
        const auto group = prefer_density_ ? density_group_[item_index] : items_.size();
        const bool has_density_group = group != items_.size();
        if (has_density_group)
        {
            --remaining_density_[group];
        }
        for (std::size_t carrier = 0; carrier < remaining_.size() && !search_done(); ++carrier)
        {
            auto &space = remaining_[carrier];
            const bool match = !item.class_restricted || eligible(item, carrier);
            if ((!match && strict_) ||
                (!packing_ && (item.weight > space.weight || space.pack_slots == 0)))
            {
                continue;
            }
            bool symmetric = false;
            for (std::size_t earlier = 0; earlier < carrier; ++earlier)
            {
                symmetric = symmetric || interchangeable(carrier, earlier, next);
            }
            const LootPlacement placement{item_index, carrier};
            if (symmetric || (packing_ && !packing_->place(placement)))
            {
                continue;
            }
            assignment_.push_back(placement);
            if (!packing_)
            {
                space.weight -= item.weight;
                --space.pack_slots;
            }
            if (has_density_group)
            {
                ++picked_density_[group];
            }
            search(next + 1, score.with(item, match && item.class_restricted));
            if (has_density_group)
            {
                --picked_density_[group];
            }
            if (packing_)
            {
                packing_->undo();
            }
            else
            {
                ++space.pack_slots;
                space.weight += item.weight;
            }
            assignment_.pop_back();
        }
        search(next + 1, score);
        if (has_density_group)
        {
            ++remaining_density_[group];
        }
    }

    bool search_done() const noexcept
    {
        return probes_left_ == 0 || stop_requested();
    }

    bool stop_requested() const noexcept
    {
        return stop_ && stop_->load(std::memory_order_relaxed);
    }

    std::span<const LootCandidate> items_;
    std::vector<LootCarrier> remaining_;
    std::vector<std::size_t> order_;
    std::vector<LootPlacement> best_, assignment_;
    std::vector<Score> bounds_;
    std::vector<std::size_t> density_group_, remaining_density_, picked_density_, best_density_;
    Score best_score_{};
    // Bound the fallback by work rather than elapsed time so all machines
    // choose the same loot. The relaxed solver has its own search limit.
    unsigned probes_left_{50'000};
    bool strict_;
    bool prefer_density_;
    const LootPacking *packing_;
    const std::atomic_bool *stop_;
};
} // namespace

std::vector<LootPlacement> assign_loot(std::span<const LootCandidate> items,
                                       std::span<const LootCarrier> carriers, bool eligible_only,
                                       const LootPacking *packing, const std::atomic_bool *stop,
                                       bool prefer_value_density)
{
    return LootSearch(items, carriers, eligible_only, packing, stop, prefer_value_density).solve();
}
} // namespace opengold
