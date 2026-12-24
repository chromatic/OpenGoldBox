#include "opengold/npc_shares.h"

#include "opengold/gold_box_game.h"
#include "opengold/original_rules.h"

#include <algorithm>

namespace opengold
{
namespace
{
[[nodiscard]] bool is_npc_up(const PartyMember &member)
{
    return !member.npc_source.empty() && !member.vitals.dead && member.vitals.hit_points > 0;
}
} // namespace

std::vector<NpcTaking>
npc_takings(const CampaignParty &party, const WonCoins &won,
            const std::function<unsigned(const PartyMember &)> &record_weight)
{
    struct Sharer
    {
        MemberId member{};
        unsigned weight{};
    };

    std::vector<Sharer> npcs;
    unsigned total = 0;
    for (const auto id : party.state().slots)
    {
        if (!id)
        {
            continue;
        }
        const auto &member = party.member(id);
        if (!is_npc_up(member))
        {
            ++total;
            continue;
        }
        const unsigned weight = std::max(record_weight(member), 1U);
        npcs.push_back({id, weight});
        total += weight;
    }
    std::vector<NpcTaking> takings;
    if (npcs.empty())
    {
        return takings;
    }
    const auto leader = party.leader();
    const int charisma =
        leader ? party.member(leader).character.sheet().scores[rules::Ability::charisma] : 10;
    const auto percent = static_cast<unsigned>(original::npc_share_percent(charisma));
    for (const auto &npc : npcs)
    {
        NpcTaking taking{npc.member, {}};
        bool any = false;
        for (std::size_t coin = 0; coin < won.size(); ++coin)
        {
            taking.coins[coin] = won[coin] / total * npc.weight * percent / 100;
            any = any || taking.coins[coin] > 0;
        }
        if (any)
        {
            takings.push_back(taking);
        }
    }
    return takings;
}

std::string npc_taking_text(const CoinRates &rates, const std::string &name, const WonCoins &coins)
{
    const auto gold = gold_value(coins, rates);
    std::vector<std::string> parts;
    if (gold)
    {
        parts.push_back(
            std::to_string(gold) +
            (rates.price_coin == static_cast<std::size_t>(Coin::platinum) ? " steel" : " gp"));
    }
    if (const auto gems = opengold::coins(coins, Coin::gems); gems)
    {
        parts.push_back(std::to_string(gems) + (gems == 1 ? " gem" : " gems"));
    }
    if (const auto jewelry = opengold::coins(coins, Coin::jewelry); jewelry)
    {
        parts.push_back(std::to_string(jewelry) + " jewelry");
    }
    if (parts.empty())
    {
        return name + " takes a share of the treasure.";
    }
    std::string text = name + " takes ";
    for (std::size_t at = 0; at < parts.size(); ++at)
    {
        text += at == 0 ? "" : at + 1 == parts.size() ? " and " : ", ";
        text += parts[at];
    }
    return text + ".";
}
} // namespace opengold
