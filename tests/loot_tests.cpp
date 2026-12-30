#include "opengold/loot_knapsack.h"
#include "opengold/campaign_party.h"
#include "opengold/srd5.h"
#include "test_support.h"
#include <atomic>
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <optional>
#include <random>
#include <tuple>
using namespace opengold;
using namespace opengold::rules;

namespace
{
using opengold::test::check;

Character create(std::string name, bool wizard)
{
    CharacterDraft draft;
    draft.race = "human";
    draft.gender = "female";
    draft.character_class = wizard ? "wizard" : "fighter";
    draft.background = wizard ? "sage" : "soldier";
    draft.alignment = "neutral_good";
    draft.name = std::move(name);
    draft.rolled = true;
    draft.rolls.fill({{5, 5, 5, 1}, 3});
    draft.rolls[static_cast<std::size_t>(Ability::charisma)] =
        wizard ? AbilityRoll{{6, 6, 6, 1}, 3} : AbilityRoll{{3, 3, 2, 1}, 3};
    return Character(*srd5::character_rules(), draft, {});
}

void campaign_loot()
{
    std::ifstream rules(OPENGOLD_SOURCE_DIR "/data/rules/srd-5.2.1/combat.rules");
    check(static_cast<bool>(rules), "Load the SRD rules");
    const std::string content{std::istreambuf_iterator<char>(rules), {}};
    CampaignParty party(srd5::parse_content(content), GoldBoxGame::pool_of_radiance);
    const auto wizard = party.add_pc(create("Tess", true));
    const auto fighter = party.add_pc(create("Ida", false));

    por::Equipment sword;
    sword.stored.type = 36;
    sword.stored.name_components = {0, 0, 36};
    sword.stored.value = 100;
    sword.stored.stack_size = 1;
    const auto previous = party.checkpoint();
    party.make_leader(fighter);
    const auto offered = party.appraise_loot(sword, {});
    check(offered.known && offered.restricted && offered.eligible == std::vector{fighter},
          "The identified sword lists only the character trained to use it");
    party.make_leader(wizard);
    check(party.appraise_loot(sword, {}).value > offered.value,
          "Changing leaders changes the estimate through Charisma");
    auto hidden = sword;
    hidden.stored.name_components[1] = 0xa2;
    hidden.stored.hidden_name_words = 2;
    hidden.stored.value = 5000;
    const auto unseen = party.appraise_loot(hidden, {});
    check(!unseen.known && !unseen.restricted && unseen.value < offered.value,
          "The estimate and profile do not expose an unidentified enchantment");

    auto taken = party.take_all_loot(std::span{&sword, 1}, {}, false);
    check(taken == std::vector<std::size_t>{0} &&
              party.member(fighter).character.inventory().items().size() == 1 &&
              party.member(wizard).character.inventory().items().empty(),
          "Take All prefers the trained character when both can carry the loot");

    party.restore(previous);
    por::Equipment load;
    load.stored.type = 250;
    load.stored.weight = static_cast<std::uint16_t>(party.carrying_capacity(fighter) * 10);
    party.take_item(fighter, load);
    check(party.take_all_loot(std::span{&sword, 1}, {}, true).empty(),
          "A restricted item stays behind when the only eligible member is full");
    taken = party.take_all_loot(std::span{&sword, 1}, {}, false);
    check(taken == std::vector<std::size_t>{0} &&
              party.member(wizard).character.inventory().items().size() == 1 &&
              party.member(fighter).character.inventory().items().size() == 1,
          "With strict matching off, another member carries the loot without losing existing gear");

    // The fighter's own gear is half of what that character can carry, and
    // each crate a tenth of what the wizard can.
    party.restore(previous);
    load.stored.weight = static_cast<std::uint16_t>(party.carrying_capacity(fighter) * 5);
    party.take_item(fighter, load);
    por::Equipment crate = load;
    crate.stored.weight = static_cast<std::uint16_t>(party.carrying_capacity(wizard));
    const std::vector<por::Equipment> crates(7, crate);
    check(party.take_all_loot(crates, {}, false).size() == crates.size(), "The party takes it all");
    const auto share = [&](MemberId id)
    {
        return 1.0 * party.carried_weight(id) / party.carrying_capacity(id);
    };
    check(std::abs(share(fighter) - share(wizard)) < 2.0,
          "Take All counts the gear each character carries already: " +
              std::to_string(share(fighter)) + "% and " + std::to_string(share(wizard)) + "%");
}

void campaign_loot_priorities()
{
    std::ifstream rules(OPENGOLD_SOURCE_DIR "/data/rules/srd-5.2.1/combat.rules");
    const std::string content{std::istreambuf_iterator<char>(rules), {}};
    CampaignParty party(srd5::parse_content(content), GoldBoxGame::pool_of_radiance);
    const auto fighter = party.add_pc(create("Ida", false));

    const auto good = [](unsigned weight, unsigned value)
    {
        por::Equipment item;
        item.stored.type = 250;
        item.stored.weight = static_cast<std::uint16_t>(weight);
        item.stored.value = static_cast<std::uint16_t>(value);
        return item;
    };

    // Leave space for either item individually, with no room for both.
    party.take_item(fighter, good(party.carrying_capacity(fighter) * 10 - 100, 1));
    const auto before = party.checkpoint();
    const auto prefers = [&](const por::Equipment &first, const por::Equipment &second)
    {
        const std::array items{second, first};
        party.restore(before);
        return party.take_all_loot(items, {}, false) == std::vector<std::size_t>{1};
    };

    check(prefers(good(20, 8), good(100, 12)),
          "Take All prefers the higher ordinary sale value per pound");
    auto known = good(100, 1);
    known.stored.magic_bonus = 1;
    auto hidden = good(100, 1000);
    hidden.stored.magic_bonus = 1;
    hidden.stored.name_components[1] = 0xa2;
    hidden.stored.hidden_name_words = 2;
    check(prefers(known, hidden), "Identified magic goes ahead of unidentified magic");
    check(prefers(hidden, good(100, 1000)),
          "Unidentified magic goes ahead of higher-value ordinary gear");
    auto jewelry = good(100, 0);
    jewelry.stored.type = 70;
    jewelry.stored.name_components[2] = 214;
    check(prefers(jewelry, known), "Unappraised jewelry goes ahead of identified magic gear");
    auto too_heavy = known;
    too_heavy.stored.weight = 101;
    check(prefers(good(20, 8), too_heavy), "An item that cannot fit does not block later loot");
}

auto score(std::vector<LootCarrier> carriers, const std::vector<LootCandidate> &items,
           const std::vector<std::optional<std::size_t>> &choices, bool strict)
{
    unsigned val{}, count{}, elig{};
    for (std::size_t i = 0; i < items.size(); ++i)
    {
        if (!choices[i])
        {
            continue;
        }
        const auto id = *choices[i];
        auto &bin = carriers.at(id);
        const auto &item = items[i];
        const bool eligible = item.eligible & (1U << id);
        if (!bin.pack_slots || bin.weight < item.weight ||
            (strict && item.class_restricted && !eligible))
        {
            return std::tuple{false, 0U, false, 0U, 0U};
        }
        --bin.pack_slots;
        bin.weight -= item.weight;
        val += item.sale_value;
        elig += item.class_restricted && eligible;
        ++count;
    }
    return std::tuple{true, val, count == items.size(), elig, count};
}

void compare_to_exhaustive_search()
{
    std::mt19937 rng(56);
    for (int trial = 0; trial < 800; ++trial)
    {
        std::vector<LootCarrier> carriers(1 + rng() % 3);
        for (auto &bin : carriers)
        {
            bin = {unsigned(rng() % 12), unsigned(rng() % 6)};
        }
        std::vector<LootCandidate> items(1 + rng() % 7);
        for (auto &item : items)
        {
            item = {unsigned(rng() % 8), unsigned(rng() % 15), std::uint8_t(rng() % 8),
                    bool(rng() & 1)};
        }
        const bool strict = trial % 2;
        std::vector<std::optional<std::size_t>> chosen(items.size());
        for (const auto &pickup : assign_loot(items, carriers, strict))
        {
            if (chosen.at(pickup.item))
            {
                throw std::runtime_error("The same item was assigned twice");
            }
            chosen[pickup.item] = pickup.carrier;
        }
        const auto result = score(carriers, items, chosen, strict);
        std::vector<std::optional<std::size_t>> choices(items.size());
        auto best = score(carriers, items, choices, strict);
        std::function<void(std::size_t)> brute = [&](std::size_t i)
        {
            if (i == items.size())
            {
                best = std::max(best, score(carriers, items, choices, strict));
                return;
            }
            for (std::size_t holder = 0; holder < carriers.size(); ++holder)
            {
                choices[i] = holder;
                brute(i + 1);
            }
            choices[i].reset();
            brute(i + 1);
        };
        brute(0);
        if (result != best)
        {
            throw std::runtime_error("Take All differed from exhaustive search for pile " +
                                     std::to_string(trial));
        }
    }
}

void over_capacity_pile()
{
    std::mt19937 rng(17);
    std::vector<LootCandidate> items;
    for (unsigned index = 0; index < 36; ++index)
    {
        const auto weight = static_cast<unsigned>(1 + rng() % 180);
        const auto value = static_cast<unsigned>(5 + rng() % 300);
        items.push_back(
            {weight, value, static_cast<std::uint8_t>(index % 6 ? 14 : 0), index % 4 == 0});
    }
    std::vector<LootCarrier> carriers(6, {300, 16});
    const auto check_assignment = [&](bool strict, unsigned gold, unsigned count)
    {
        std::vector<std::optional<std::size_t>> chosen(items.size());
        for (const auto &placement : assign_loot(items, carriers, strict))
        {
            check(!chosen.at(placement.item),
                  "The over-capacity pile takes each item at most once");
            chosen[placement.item] = placement.carrier;
        }
        check(score(carriers, items, chosen, strict) ==
                  std::tuple{true, gold, false, strict ? 6U : 4U, count},
              "Take All reaches the expected optimum within the real weight and pack limits");
    };
    check_assignment(true, 4084, 24);
    items.resize(25);
    for (unsigned carrier = 0; carrier < carriers.size(); ++carrier)
    {
        carriers[carrier].weight += carrier * 13U;
    }
    check_assignment(false, 3813, 23);
}

void density_is_an_ordered_priority()
{
    const std::array items{LootCandidate{500, 40, 1, false}, LootCandidate{500, 40, 1, false},
                           LootCandidate{1000, 100, 1, false}};
    const std::array carriers{LootCarrier{1000, 2}};
    const auto taken = assign_loot(items, carriers, false, nullptr, nullptr, true);
    check(taken.size() == 1 && taken.front().item == 2,
          "Two lower-density items cannot displace one higher-density item");
}

void individually_uncollectable_loot()
{
    std::vector<LootCandidate> items(18, {2500, 100, 0xff, false});
    items.insert(items.end(), 14, {95000, 1, 0x1, true});
    const std::vector<LootCarrier> carriers = {{46000, 13}, {46100, 12}, {46300, 10},
                                               {46500, 9},  {46700, 8},  {47000, 7}};

    for (const bool strict : {false, true})
    {
        std::vector<std::optional<std::size_t>> chosen(items.size());
        for (const auto &placement : assign_loot(items, carriers, strict))
        {
            check(!chosen.at(placement.item), "Take All assigns each item at most once");
            chosen[placement.item] = placement.carrier;
        }
        check(score(carriers, items, chosen, strict) == std::tuple{true, 1800U, false, 0U, 18U},
              "Take All collects every item that fits and leaves items too heavy for any pack");
    }
}

// Each carrier's load after Take All, own gear included, in percent of its limit.
std::vector<double> loads_after(const std::vector<LootCandidate> &items,
                                const std::vector<LootCarrier> &carriers,
                                const std::vector<LootPlacement> &placements)
{
    std::vector<double> loads;
    for (std::size_t carrier = 0; carrier < carriers.size(); ++carrier)
    {
        auto carried = carriers[carrier].carried;
        for (const auto &placement : placements)
        {
            carried += placement.carrier == carrier ? items[placement.item].weight : 0;
        }
        loads.push_back(100.0 * carried / (carriers[carrier].carried + carriers[carrier].weight));
    }
    return loads;
}

double spread(const std::vector<double> &loads)
{
    const auto [least, most] = std::ranges::minmax(loads);
    return most - least;
}

void evens_out_the_loads()
{
    // Six empty packs of one size, any of which could take the whole pile.
    std::vector<LootCandidate> items;
    for (unsigned index = 0; index < 24; ++index)
    {
        items.push_back({50 + index * 10, 10, 0xff, false});
    }
    std::vector<LootCarrier> carriers(6, {10'000, 40});
    auto taken = assign_loot(items, carriers, false);
    check(taken.size() == items.size() && spread(loads_after(items, carriers, taken)) <= 1.0,
          "Comparable empty packs carry even loads");
    const auto again = assign_loot(items, carriers, false);
    check(std::ranges::equal(taken, again,
                             [](const auto &a, const auto &b)
                             {
                                 return a.item == b.item && a.carrier == b.carrier;
                             }),
          "The same pile and party always give the same result");

    // Own gear and carrying limits differ: the shares of the limits even out.
    carriers = {{9'000, 40, 1'000}, {20'000, 40}, {7'000, 40, 3'000}, {5'000, 40}};
    items.assign(60, {200, 10, 0xff, false});
    taken = assign_loot(items, carriers, false);
    check(taken.size() == items.size() && spread(loads_after(items, carriers, taken)) <= 4.0,
          "Uneven gear and limits end as even shares of each limit");

    // One who starts above the others' share gets nothing more.
    carriers = {{1'000, 40, 9'000}, {10'000, 40}, {10'000, 40}};
    items.assign(10, {200, 10, 0xff, false});
    taken = assign_loot(items, carriers, false);
    check(taken.size() == items.size() && std::ranges::none_of(taken,
                                                               [](const auto &placement)
                                                               {
                                                                   return placement.carrier == 0;
                                                               }),
          "A loaded character gets no loot while others have room");
}

void repacks_when_local_swaps_get_stuck()
{
    const std::vector<LootCarrier> carriers{{16, 15, 4}, {18, 15, 2}, {9, 15, 11}};
    const std::vector<LootCandidate> items{{12, 120, 0b111, false},
                                           {9, 90, 0b111, false},
                                           {8, 80, 0b111, false},
                                           {21, 1, 0b111, false}};
    const auto taken = assign_loot(items, carriers, false);
    check(taken.size() == 3 && std::ranges::any_of(taken,
                                                   [](const auto &pickup)
                                                   {
                                                       return pickup.item == 2 &&
                                                              pickup.carrier == 2;
                                                   }),
          "Repacking the same valuable items uses the third carrier");
    check(spread(loads_after(items, carriers, taken)) < 40.0,
          "The new assignment improves on the old 40-point spread");
}

void balance_keeps_the_priorities()
{
    // Only the second character can use the plate mail, heavy as it is.
    std::vector<LootCandidate> items{{4'000, 400, 0b010, true}};
    items.insert(items.end(), 12, {500, 10, 0xff, false});
    std::vector<LootCarrier> carriers(3, {10'000, 16});
    for (const bool strict : {false, true})
    {
        const auto taken = assign_loot(items, carriers, strict);
        const auto loads = loads_after(items, carriers, taken);
        check(std::ranges::any_of(taken,
                                  [](const auto &placement)
                                  {
                                      return placement.item == 0 && placement.carrier == 1;
                                  }) &&
                  taken.size() == items.size() && spread(loads) <= 10.0,
              "A restricted item stays with its user and the rest is shared around it");
    }

    // Leaving the heavy treasure would be even, and collect less.
    items = {{900, 1'000, 0xff, false}, {100, 10, 0xff, false}, {100, 10, 0xff, false}};
    carriers = {{1'000, 16}, {100, 16}};
    const auto taken = assign_loot(items, carriers, false);
    unsigned value = 0;
    for (const auto &placement : taken)
    {
        value += items[placement.item].sale_value;
    }
    check(value == 1'020, "Value comes before even loads");

    // A full pack has no records left, however light it is.
    items.assign(6, {100, 10, 0xff, false});
    carriers = {{1'000, 1}, {1'000, 16}};
    const auto limited = assign_loot(items, carriers, false);
    check(limited.size() == items.size() &&
              std::ranges::count(limited, std::size_t{0}, &LootPlacement::carrier) == 1,
          "Even loads respect the pack's records");
}

// Packs with rules of their own refuse a handover as they refuse a pickup.
void balance_asks_the_packs()
{
    const std::vector<LootCandidate> items(4, {100, 10, 0xff, false});
    const std::vector<LootCarrier> carriers(3, {1'000, 16});
    std::vector<LootPlacement> held;
    const LootPacking packing{.place =
                                  [&](LootPlacement placement)
                              {
                                  if (placement.carrier == 1)
                                  {
                                      return false;
                                  }
                                  held.push_back(placement);
                                  return true;
                              },
                              .undo =
                                  [&]
                              {
                                  held.pop_back();
                              }};
    const auto taken = assign_loot(items, carriers, false, &packing);
    check(held.empty() && taken.size() == 4 &&
              std::ranges::count(taken, std::size_t{0}, &LootPlacement::carrier) == 2 &&
              std::ranges::count(taken, std::size_t{2}, &LootPlacement::carrier) == 2,
          "Loads even out among the packs that accept the items");
}

void cancelled_packing_search()
{
    const std::array items{LootCandidate{100, 10, 0xff, false},
                           LootCandidate{200, 20, 0xff, false}};
    const std::array carriers{LootCarrier{300, 2}, LootCarrier{400, 2}};
    std::atomic_bool stop{false};
    unsigned tried = 0, held = 0;
    const LootPacking packing{.place =
                                  [&](LootPlacement)
                              {
                                  ++tried;
                                  ++held;
                                  stop.store(true, std::memory_order_relaxed);
                                  return true;
                              },
                              .undo =
                                  [&]
                              {
                                  --held;
                              }};
    check(assign_loot(items, carriers, false, &packing, &stop).empty() && tried == 1 && held == 0,
          "Stopping a running search undoes the trial pickup and returns no partial result");
}
} // namespace

int main()
{
    try
    {
        compare_to_exhaustive_search();
        over_capacity_pile();
        density_is_an_ordered_priority();
        individually_uncollectable_loot();
        evens_out_the_loads();
        repacks_when_local_swaps_get_stuck();
        balance_keeps_the_priorities();
        balance_asks_the_packs();
        cancelled_packing_search();
        campaign_loot();
        campaign_loot_priorities();
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
