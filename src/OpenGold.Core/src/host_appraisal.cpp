#include "opengold/appraisal_service.h"
#include "opengold/campaign_party.h"
#include "opengold/equipment.h"
#include "opengold/phlan_resources.h"
#include "opengold/pool_radiance.h"
#include "opengold/town_service_host.h"

#include <stdexcept>
#include <string>

namespace opengold::por
{
using opengold::rules::Message;

namespace
{
// A kept gem or piece of jewelry is an item of type 70 named by the word
// "Gem" or "Jewelry", weighing one coin and worth its value (money.pas).
constexpr std::uint8_t kept_gem_type = 70, gem_word = 101, jewelry_word = 214;
// Platinum is worth five gold; a sale pays the value in platinum, the
// remainder lost.
constexpr unsigned gold_per_platinum = 5;
// The most items a character carries (C_Item.MAX_CARRIED_ITEMS).
constexpr std::size_t most_carried_items = 16;

[[nodiscard]] Equipment kept_gem(const TownServiceHost &host, Coin kind, unsigned value_gp)
{
    const auto &resources = host.town_resources();
    if (kept_gem_type >= resources.item_templates.size())
    {
        throw std::runtime_error("The game has no item type for a kept gem");
    }
    Equipment item;
    item.stored.type = kept_gem_type;
    item.stored.name_components = {0, 0, kind == Coin::gems ? gem_word : jewelry_word};
    item.stored.weight = 1;
    item.stored.value = static_cast<std::uint16_t>(value_gp);
    item.base = resources.item_templates[kept_gem_type];
    item.bonuses = equipment_bonuses(item.stored, item.base);
    item.decoded_name = item_name(item.stored, resources.item_words);
    item.unidentified_name = item.decoded_name;
    return item;
}

// Whether the member can carry one more item weighing a coin.
[[nodiscard]] bool can_keep(const CampaignParty &party, MemberId keeper)
{
    constexpr unsigned coin_hundredths = 10; // ten coins to the pound
    return keeper &&
           party.member(keeper).character.inventory().items().size() < most_carried_items &&
           party.carried_weight(keeper) + coin_hundredths <= party.carrying_capacity(keeper) * 100;
}
} // namespace

void AppraisalService::open(TownServiceHost &host)
{
    open_ = true;
    appraised_.reset();
    show(host, {});
}

void AppraisalService::show(TownServiceHost &host, std::vector<Message> notice)
{
    auto &party = *host.campaign();
    auto dialogue = std::move(notice);
    choices_.clear();
    std::vector<Message> labels;
    if (appraised_)
    {
        const auto value = std::to_string(appraised_->value_gp);
        dialogue.push_back({appraised_->kind == Coin::gems ? "The gem is valued at {value} gp."
                                                           : "The jewelry is valued at {value} gp.",
                            {{"value", value}}});
        labels.push_back(
            {"Sell for {platinum} pp",
             {{"platinum", std::to_string(appraised_->value_gp / gold_per_platinum)}}});
        choices_.push_back(Choice::sell);
        const auto keeper = party.selected();
        if (can_keep(party, keeper))
        {
            labels.push_back({"Keep", {}});
            choices_.push_back(Choice::keep);
        }
        host.show_host_menu(std::move(dialogue), std::move(labels));
        return;
    }
    const auto gems = coins(party.state().wealth, Coin::gems);
    const auto jewelry = coins(party.state().wealth, Coin::jewelry);
    if (gems == 0 && jewelry == 0)
    {
        dialogue.push_back({"The party has no gems or jewelry.", {}});
    }
    else
    {
        dialogue.push_back({"The party has a fine collection of:", {}});
    }
    if (gems != 0)
    {
        dialogue.push_back(
            {gems == 1 ? "1 gem" : "{count} gems", {{"count", std::to_string(gems)}}});
        labels.push_back({"Appraise a gem", {}});
        choices_.push_back(Choice::gem);
    }
    if (jewelry != 0)
    {
        dialogue.push_back({jewelry == 1 ? "1 piece of jewelry" : "{count} pieces of jewelry",
                            {{"count", std::to_string(jewelry)}}});
        labels.push_back({"Appraise a piece of jewelry", {}});
        choices_.push_back(Choice::jewelry);
    }
    labels.push_back({"Back", {}});
    choices_.push_back(Choice::back);
    host.show_host_menu(std::move(dialogue), std::move(labels));
}

bool AppraisalService::choose(TownServiceHost &host, std::size_t choice)
{
    auto &party = *host.campaign();
    switch (choices_.at(choice))
    {
    case Choice::gem:
    case Choice::jewelry:
    {
        const auto kind = choices_.at(choice) == Choice::gem ? Coin::gems : Coin::jewelry;
        appraised_ = Appraised{kind, party.appraise_gem(kind)};
        host.log_player("has " + std::string(kind == Coin::gems ? "a gem" : "a piece of jewelry") +
                        " appraised at " + std::to_string(appraised_->value_gp) + " gp");
        show(host, {});
        return true;
    }
    case Choice::sell:
    {
        const auto platinum = appraised_->value_gp / gold_per_platinum;
        party.add_coins(Coin::platinum, platinum);
        appraised_.reset();
        show(host, {{"Sold for {platinum} pp.", {{"platinum", std::to_string(platinum)}}}});
        return true;
    }
    case Choice::keep:
    {
        const auto keeper = party.selected();
        party.take_item(keeper, kept_gem(host, appraised_->kind, appraised_->value_gp));
        appraised_.reset();
        show(host, {{"{name} keeps it.", {{"name", party.member(keeper).character.sheet().name}}}});
        return true;
    }
    case Choice::back:
        close();
        return false;
    }
    return false;
}
} // namespace opengold::por
