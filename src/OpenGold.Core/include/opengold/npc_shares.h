#ifndef OPENGOLD_NPC_SHARES_H
#define OPENGOLD_NPC_SHARES_H

#include "opengold/campaign_party.h"

#include <array>
#include <functional>
#include <string>
#include <vector>

namespace opengold
{
// A won fight's coins, copper to platinum, then gems and jewelry.
using WonCoins = std::array<unsigned, 7>;

// What one NPC takes of a won fight's coins.
struct NpcTaking
{
    MemberId member{};
    WonCoins coins{};
};

// The NPCs' shares of a won fight's coins (the owner, 2026-12-20). Each NPC
// who is up counts its weight, `record_weight` or 1 where that gives 0, and
// every other member one; each kind of coin is cut into that many shares,
// and an NPC takes its weight's shares scaled by the party leader's Charisma
// (original::npc_share_percent). An NPC whose part comes to nothing is left
// out.
[[nodiscard]] std::vector<NpcTaking>
npc_takings(const CampaignParty &party, const WonCoins &won,
            const std::function<unsigned(const PartyMember &)> &record_weight);

// "Krevish takes 12 gold and 3 gems.", by the coins' names in the game.
[[nodiscard]] std::string npc_taking_text(const CoinRates &rates, const std::string &name,
                                          const WonCoins &coins);
} // namespace opengold
#endif
