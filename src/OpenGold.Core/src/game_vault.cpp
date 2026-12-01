#include "opengold/darkness_import.h"
#include "opengold/town_service_host.h"
#include "opengold/treasures_import.h"
#include "opengold/vault_service.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>

// The vault of the games whose scripts open the original's PoolVault (its
// vault.pas): Secret of the Silver Blades', Gateway's, Pools of Darkness's
// and Treasures' (docs/games/secret.md, The vault).
namespace opengold::por
{
namespace
{
constexpr GoldBoxGame secret = GoldBoxGame::secret_of_the_silver_blades;

// The file a vault kept outside the saved game lives in, or none for one kept
// with it: Secret's original keeps one vault.dat for all its saved games.
std::optional<std::filesystem::path> vault_file(const VaultStore &store, GoldBoxGame game)
{
    switch (store.place)
    {
    case VaultPlace::as_the_original:
        if (game == secret)
        {
            return store.vault_folder / (std::string(game_folder(game)) + ".vault");
        }
        return std::nullopt;
    case VaultPlace::saved_game:
        return std::nullopt;
    case VaultPlace::all_games:
        return store.vault_folder / "all-games.vault";
    }
    return std::nullopt;
}

VaultContents read_vault_file(const std::filesystem::path &file)
{
    if (!std::filesystem::exists(file))
    {
        return {};
    }
    std::ifstream in(file, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad())
    {
        throw std::runtime_error("The vault's file cannot be read.");
    }
    return decode_vault(bytes);
}

// Written whole beside the old file and then put in its place, so a vault is
// never left half written.
void write_vault_file(const std::filesystem::path &file, const VaultContents &vault)
{
    std::filesystem::create_directories(file.parent_path());
    const auto written = std::filesystem::path(file).concat(".new");
    {
        std::ofstream out(written, std::ios::binary | std::ios::trunc);
        out << encode_vault(vault);
        if (!out.good())
        {
            throw std::runtime_error("The vault's file cannot be written.");
        }
    }
    std::filesystem::rename(written, file);
}

// Another game's item as this game takes it in, by the conversion that brings
// that game's characters across (winner_bank.cpp), or none where there is none.
std::optional<Equipment> taken_here(const VaultItem &left, GoldBoxGame game,
                                    const std::filesystem::path &game_folder)
{
    if (left.game == game)
    {
        return left.item;
    }
    std::optional<Equipment> converted;
    if (left.game == secret && game == GoldBoxGame::pools_of_darkness)
    {
        converted = secret_items_for_darkness(game_folder)(left.item);
    }
    else if (left.game == GoldBoxGame::gateway_to_the_savage_frontier &&
             game == GoldBoxGame::treasures_of_the_savage_frontier)
    {
        converted = gateway_items_for_treasures(game_folder)(left.item);
    }
    if (converted)
    {
        converted->stored.readied_raw = 0;
    }
    return converted;
}

std::uint32_t combined(std::uint32_t first, std::uint32_t second)
{
    if (second > std::numeric_limits<std::uint32_t>::max() - first)
    {
        throw std::runtime_error("There is no room for that money.");
    }
    return first + second;
}
} // namespace

std::optional<EclAddress> VaultService::vault_cell(GoldBoxGame game) noexcept
{
    switch (game)
    {
    case GoldBoxGame::secret_of_the_silver_blades:
    case GoldBoxGame::gateway_to_the_savage_frontier:
        return EclAddress{0x4CFC};
    case GoldBoxGame::pools_of_darkness:
    case GoldBoxGame::treasures_of_the_savage_frontier:
        return EclAddress{0x31};
    default:
        return std::nullopt;
    }
}

void VaultService::open_vault(TownServiceHost &host, std::uint64_t request, EclAddress cell,
                              VaultStore store)
{
    vault_visit_ = PoolVisit{request, cell, std::move(store)};
    const auto file = vault_file(vault_visit_->store, host.game());
    try
    {
        vault_visit_->contents = file ? read_vault_file(*file) : saved_vault_;
    }
    catch (const std::exception &error)
    {
        // Nothing is offered, and nothing written back over the file.
        vault_visit_->unreadable = true;
        show_vault(host, PoolMenu::home, {{"{reason}", {{"reason", error.what()}}}});
        return;
    }
    show_vault(host, PoolMenu::home);
}

void VaultService::show_vault(TownServiceHost &host, PoolMenu menu,
                              std::vector<rules::Message> notice)
{
    auto &visit = *vault_visit_;
    const auto &held = visit.contents;
    const auto game = host.game();
    visit.choices.clear();
    std::vector<rules::Message> choices;
    const auto add = [&](rules::Message label, PoolChoice choice)
    {
        choices.push_back(std::move(label));
        visit.choices.push_back(choice);
    };
    const auto carried = host.campaign()->state().wealth;
    const bool party_has_money = std::ranges::any_of(carried,
                                                     [](std::uint32_t coins)
                                                     {
                                                         return coins > 0;
                                                     });
    const bool vault_has_money = std::ranges::any_of(held.money,
                                                     [](std::uint32_t coins)
                                                     {
                                                         return coins > 0;
                                                     });
    if (visit.unreadable)
    {
        add({"Exit", {}}, {PoolAction::leave});
    }
    else if (menu == PoolMenu::home)
    {
        const auto coins = [&](Coin coin)
        {
            return std::to_string(held.money[static_cast<std::size_t>(coin)]);
        };
        notice.push_back({"The vault holds {copper} copper, {silver} silver, {electrum} electrum, "
                          "{gold} gold, {platinum} platinum, {gems} gems, {jewelry} jewelry and "
                          "{items} items.",
                          {{"copper", coins(Coin::copper)},
                           {"silver", coins(Coin::silver)},
                           {"electrum", coins(Coin::electrum)},
                           {"gold", coins(Coin::gold)},
                           {"platinum", coins(Coin::platinum)},
                           {"gems", coins(Coin::gems)},
                           {"jewelry", coins(Coin::jewelry)},
                           {"items", std::to_string(held.items.size())}}});
        if (party_has_money)
        {
            add({"Pool", {}}, {PoolAction::pool});
        }
        add({"Deposit", {}}, {PoolAction::deposit});
        if (vault_has_money || !held.items.empty())
        {
            add({"Take", {}}, {PoolAction::take});
        }
        add({"Exit", {}}, {PoolAction::leave});
    }
    else if (menu == PoolMenu::deposit)
    {
        notice.push_back({"Choose an item to leave in the vault.", {}});
        for (const auto id : host.campaign()->state().slots)
        {
            if (!id)
            {
                continue;
            }
            const auto &member = host.campaign()->member(id);
            for (const auto &item : member.character.inventory().items())
            {
                if (member.item_sources.contains(item.id))
                {
                    add({"{name}: {item}",
                         {{"name", member.character.sheet().name}, {"item", item.name}}},
                        {PoolAction::deposit_item, id, item.id});
                }
            }
        }
        add({"Back", {}}, {PoolAction::back});
    }
    else if (menu == PoolMenu::take)
    {
        notice.push_back({"Choose what to take from the vault.", {}});
        if (vault_has_money)
        {
            add({"Money", {}}, {PoolAction::take_money});
        }
        for (std::size_t item = 0; item < held.items.size(); ++item)
        {
            const auto &left = held.items[item];
            if (left.game == game)
            {
                add({"{item}", {{"item", left.item.label()}}}, {PoolAction::take_item, 0, item});
            }
            else
            {
                add({"{item} ({game})",
                     {{"item", left.item.label()}, {"game", std::string(game_title(left.game))}}},
                    {PoolAction::take_item, 0, item});
            }
        }
        add({"Back", {}}, {PoolAction::back});
    }
    else
    {
        notice.push_back(
            {"Who will take {item}?", {{"item", held.items.at(visit.item).item.label()}}});
        for (const auto id : host.campaign()->state().slots)
        {
            if (id)
            {
                add({"{name}", {{"name", host.campaign()->member(id).character.sheet().name}}},
                    {PoolAction::recipient, id});
            }
        }
        add({"Back", {}}, {PoolAction::back});
    }
    host.show_host_menu(std::move(notice), std::move(choices));
}

void VaultService::leave_vault(TownServiceHost &host)
{
    auto &visit = *vault_visit_;
    if (!visit.unreadable)
    {
        if (const auto file = vault_file(visit.store, host.game()))
        {
            write_vault_file(*file, visit.contents);
        }
        else
        {
            saved_vault_ = visit.contents;
        }
    }
    // The original clears the cell as the vault opens (eclvm.pas, EclCombat).
    auto reply = host.character_reply(host.selected_character());
    reply.writes.push_back({visit.cell, 0});
    if (!host.script_machine().resume_host(visit.request, reply))
    {
        throw EclError("Vault reply rejected");
    }
    vault_visit_.reset();
    host.screen().host_dialogue.clear();
    host.screen().host_choices.clear();
    host.screen().choices.clear();
    host.screen().dialogue.clear();
    host.screen().phase = TourPhase::running;
    ++host.screen().revision;
}

bool VaultService::choose_at_vault(TownServiceHost &host, std::size_t choice)
{
    auto &visit = *vault_visit_;
    if (choice >= visit.choices.size())
    {
        return false;
    }
    const auto picked = visit.choices[choice];
    auto &held = visit.contents;
    if (picked.action == PoolAction::leave)
    {
        // A vault that cannot be written keeps the party in it, told why.
        try
        {
            leave_vault(host);
        }
        catch (const std::runtime_error &error)
        {
            if (!vault_visit_)
            {
                throw;
            }
            show_vault(host, PoolMenu::home, {{"{reason}", {{"reason", error.what()}}}});
        }
        return true;
    }
    auto &party = *host.campaign();
    try
    {
        switch (picked.action)
        {
        case PoolAction::pool:
        {
            // The original's Pool puts every member's money in the vault
            // (money.pas, PoolMoney); OpenGoldBox's party has one purse.
            auto wealth = party.state().wealth;
            auto money = held.money;
            for (std::size_t coin = 0; coin < money.size(); ++coin)
            {
                money[coin] = combined(money[coin], wealth[coin]);
                wealth[coin] = 0;
            }
            party.set_wealth(wealth);
            held.money = money;
            host.log_player("pools the party's money in the vault");
            break;
        }
        case PoolAction::deposit:
            show_vault(host, PoolMenu::deposit);
            return true;
        case PoolAction::take:
            show_vault(host, PoolMenu::take);
            return true;
        case PoolAction::deposit_item:
        {
            auto item = party.member(picked.member).item_sources.at(picked.item);
            item.stored.readied_raw = 0;
            party.drop(picked.member, picked.item);
            host.log_player("leaves " + item.label() + " in the vault");
            held.items.push_back({host.game(), std::move(item)});
            break;
        }
        case PoolAction::take_money:
        {
            auto wealth = party.state().wealth;
            for (std::size_t coin = 0; coin < wealth.size(); ++coin)
            {
                wealth[coin] = combined(wealth[coin], held.money[coin]);
            }
            party.set_wealth(wealth);
            held.money = {};
            host.log_player("takes the vault's money");
            break;
        }
        case PoolAction::take_item:
        {
            const auto &left = held.items.at(static_cast<std::size_t>(picked.item));
            if (!taken_here(left, host.game(), visit.store.game_folder))
            {
                show_vault(host, PoolMenu::take,
                           {{"{item} is an item of {game}, which this game cannot take.",
                             {{"item", left.item.label()},
                              {"game", std::string(game_title(left.game))}}}});
                return true;
            }
            visit.item = static_cast<std::size_t>(picked.item);
            show_vault(host, PoolMenu::recipient);
            return true;
        }
        case PoolAction::recipient:
        {
            const auto &left = held.items.at(visit.item);
            const auto item = taken_here(left, host.game(), visit.store.game_folder);
            party.take_item(picked.member, *item);
            host.log_player("takes " + item->label() + " from the vault");
            held.items.erase(held.items.begin() + static_cast<std::ptrdiff_t>(visit.item));
            break;
        }
        case PoolAction::back:
        case PoolAction::leave:
            break;
        }
    }
    catch (const std::runtime_error &error)
    {
        show_vault(host, PoolMenu::home, {{"{reason}", {{"reason", error.what()}}}});
        return true;
    }
    show_vault(host, PoolMenu::home);
    return true;
}
} // namespace opengold::por
