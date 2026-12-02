#include "opengold/town_service_host.h"
#include "opengold/vault_service.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <limits>
#include <span>
#include <stdexcept>

// The vaults of the games whose scripts open their original's vault: Secret
// of the Silver Blades', Gateway's, Pools of Darkness's and Treasures'
// PoolVault (docs/games/secret.md, The vault), Death Knights' PoolVault
// (docs/games/death-knights.md, The vault) and The Dark Queen's vault_menu
// (docs/games/dark-queen.md, The vault).
namespace opengold::por
{
namespace
{
constexpr std::array every_coin{Coin::copper,   Coin::silver, Coin::electrum, Coin::gold,
                                Coin::platinum, Coin::gems,   Coin::jewelry};
// The money the Krynn originals' vaults keep, steel, gems and jewelry
// (Death Knights' money.pas, coins 4 to 6; The Dark Queen's pool): steel is
// the purse's fifth coin, the Realms games' platinum.
constexpr std::array krynn_coins{Coin::platinum, Coin::gems, Coin::jewelry};
constexpr std::array<const char *, 3> krynn_coin_names{"Steel", "Gems", "Jewelry"};
// The Dark Queen's original vault holds 50 items (charview.c, Deposit);
// Death Knights' as many as the disk does.
constexpr std::size_t dark_queen_vault_capacity = 50;

// Death Knights' and The Dark Queen's vaults, whose originals share a menu
// (shop.c: "vault_menu is DKK's PoolVault").
bool krynn_vault(GoldBoxGame game) noexcept
{
    return game == GoldBoxGame::death_knights_of_krynn || game == GoldBoxGame::dark_queen_of_krynn;
}

// The file a vault kept outside the saved game lives in, or none for one kept
// with it.
std::optional<std::filesystem::path> vault_file(const std::filesystem::path &vault_folder,
                                                GoldBoxGame game)
{
    if (VaultService::vault_with_saved_game(game))
    {
        return std::nullopt;
    }
    return vault_folder / (std::string(game_folder(game)) + ".vault");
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

std::uint32_t combined(std::uint32_t first, std::uint32_t second)
{
    if (second > std::numeric_limits<std::uint32_t>::max() - first)
    {
        throw std::runtime_error("There is no room for that money.");
    }
    return first + second;
}

std::uint32_t &coins_of(Purse &purse, Coin coin)
{
    return purse[static_cast<std::size_t>(coin)];
}

bool holds_any(const Purse &purse, std::span<const Coin> kinds)
{
    return std::ranges::any_of(kinds,
                               [&](Coin coin)
                               {
                                   return purse[static_cast<std::size_t>(coin)] > 0;
                               });
}

// Moves all of `from`'s coins of `kinds` to `to`, or none when `to` has no
// room for them.
void move_coins(Purse &from, Purse &to, std::span<const Coin> kinds)
{
    auto moved_to = to;
    for (const auto coin : kinds)
    {
        coins_of(moved_to, coin) = combined(coins_of(moved_to, coin), coins_of(from, coin));
    }
    for (const auto coin : kinds)
    {
        coins_of(from, coin) = 0;
    }
    to = moved_to;
}

// What the vault's home menu says it holds.
rules::Message vault_notice(const VaultContents &held, GoldBoxGame game)
{
    const auto count = [&](Coin coin)
    {
        return std::to_string(held.money[static_cast<std::size_t>(coin)]);
    };
    const auto items = std::to_string(held.items.size());
    if (krynn_vault(game))
    {
        return {"The vault holds {steel} steel, {gems} gems, {jewelry} jewelry and {items} items.",
                {{"steel", count(Coin::platinum)},
                 {"gems", count(Coin::gems)},
                 {"jewelry", count(Coin::jewelry)},
                 {"items", items}}};
    }
    return {"The vault holds {copper} copper, {silver} silver, {electrum} electrum, {gold} gold, "
            "{platinum} platinum, {gems} gems, {jewelry} jewelry and {items} items.",
            {{"copper", count(Coin::copper)},
             {"silver", count(Coin::silver)},
             {"electrum", count(Coin::electrum)},
             {"gold", count(Coin::gold)},
             {"platinum", count(Coin::platinum)},
             {"gems", count(Coin::gems)},
             {"jewelry", count(Coin::jewelry)},
             {"items", items}}};
}

// The coins a game's vault keeps.
std::span<const Coin> kept_coins(GoldBoxGame game)
{
    if (krynn_vault(game))
    {
        return krynn_coins;
    }
    return every_coin;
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
    case GoldBoxGame::dark_queen_of_krynn:
        return EclAddress{0x31};
    case GoldBoxGame::death_knights_of_krynn:
        return EclAddress{0x4D00};
    default:
        return std::nullopt;
    }
}

bool VaultService::vault_with_saved_game(GoldBoxGame game) noexcept
{
    // Secret's original keeps one vault.dat for all its saved games (vault.pas);
    // Gateway's copies its vault.<letter> in and out as a game is loaded and
    // saved (saveload.pas, SyncVault), the others keep vault<letter>.dat.
    return vault_cell(game).has_value() && game != GoldBoxGame::secret_of_the_silver_blades;
}

void VaultService::open_vault(TownServiceHost &host, std::uint64_t request, EclAddress cell,
                              std::filesystem::path vault_folder)
{
    vault_visit_ = PoolVisit{request, cell, std::move(vault_folder)};
    const auto file = vault_file(vault_visit_->vault_folder, host.game());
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
    const auto &party = *host.campaign();
    const bool party_has_money = holds_any(party.state().wealth, kept_coins(game));
    const bool vault_has_money = holds_any(held.money, kept_coins(game));
    // Each member's items that can be left, as (owner, item).
    const auto deposits = [&]()
    {
        std::vector<std::pair<MemberId, const InventoryItem *>> offered;
        for (const auto id : party.state().slots)
        {
            if (!id)
            {
                continue;
            }
            const auto &member = party.member(id);
            for (const auto &item : member.character.inventory().items())
            {
                if (member.item_sources.contains(item.id))
                {
                    offered.emplace_back(id, &item);
                }
            }
        }
        return offered;
    };
    if (visit.unreadable)
    {
        add({"Exit", {}}, {PoolAction::leave});
    }
    else if (menu == PoolMenu::home && krynn_vault(game))
    {
        // The original's View, Take, Pool, Money, Items and Exit (shop.c,
        // vault_menu): View is the character sheet, whose Deposit is Items
        // and whose money is Money here.
        notice.push_back(vault_notice(held, game));
        if (vault_has_money || !held.items.empty())
        {
            add({"Take", {}}, {PoolAction::take});
        }
        add({"Pool", {}}, {PoolAction::pool});
        if (party_has_money)
        {
            add({"Money", {}}, {PoolAction::money});
        }
        if (!deposits().empty())
        {
            add({"Items", {}}, {PoolAction::deposit});
        }
        add({"Exit", {}}, {PoolAction::leave});
    }
    else if (menu == PoolMenu::home)
    {
        notice.push_back(vault_notice(held, game));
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
        for (const auto &[id, item] : deposits())
        {
            add({"{name}: {item}",
                 {{"name", party.member(id).character.sheet().name}, {"item", item->name}}},
                {PoolAction::deposit_item, id, item->id});
        }
        add({"Back", {}}, {PoolAction::back});
    }
    else if (menu == PoolMenu::money)
    {
        notice.push_back({"Choose the money to leave in the vault.", {}});
        for (std::size_t kind = 0; kind < krynn_coins.size(); ++kind)
        {
            if (party.state().wealth[static_cast<std::size_t>(krynn_coins[kind])] > 0)
            {
                add({krynn_coin_names[kind], {}},
                    {PoolAction::deposit_coin, 0, static_cast<std::uint64_t>(krynn_coins[kind])});
            }
        }
        add({"Back", {}}, {PoolAction::back});
    }
    else if (menu == PoolMenu::take)
    {
        notice.push_back({"Choose what to take from the vault.", {}});
        if (krynn_vault(game))
        {
            // The original's Take lists the money by kind (money.pas,
            // TakeMoneyMenu).
            for (std::size_t kind = 0; kind < krynn_coins.size(); ++kind)
            {
                if (held.money[static_cast<std::size_t>(krynn_coins[kind])] > 0)
                {
                    add({krynn_coin_names[kind], {}},
                        {PoolAction::take_coin, 0, static_cast<std::uint64_t>(krynn_coins[kind])});
                }
            }
        }
        else if (vault_has_money)
        {
            add({"Money", {}}, {PoolAction::take_money});
        }
        for (std::size_t item = 0; item < held.items.size(); ++item)
        {
            add({"{item}", {{"item", held.items[item].label()}}}, {PoolAction::take_item, 0, item});
        }
        add({"Back", {}}, {PoolAction::back});
    }
    else
    {
        notice.push_back({"Who will take {item}?", {{"item", held.items.at(visit.item).label()}}});
        for (const auto id : party.state().slots)
        {
            if (id)
            {
                add({"{name}", {{"name", party.member(id).character.sheet().name}}},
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
        if (const auto file = vault_file(visit.vault_folder, host.game()))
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
    switch (picked.action)
    {
    case PoolAction::deposit:
        show_vault(host, PoolMenu::deposit);
        return true;
    case PoolAction::take:
        show_vault(host, PoolMenu::take);
        return true;
    case PoolAction::money:
        show_vault(host, PoolMenu::money);
        return true;
    case PoolAction::take_item:
        visit.item = static_cast<std::size_t>(picked.item);
        show_vault(host, PoolMenu::recipient);
        return true;
    default:
        break;
    }
    try
    {
        act_at_vault(host, picked);
    }
    catch (const std::runtime_error &error)
    {
        show_vault(host, PoolMenu::home, {{"{reason}", {{"reason", error.what()}}}});
        return true;
    }
    show_vault(host, PoolMenu::home);
    return true;
}

void VaultService::act_at_vault(TownServiceHost &host, const PoolChoice &picked)
{
    auto &visit = *vault_visit_;
    auto &held = visit.contents;
    auto &party = *host.campaign();
    auto wealth = party.state().wealth;
    switch (picked.action)
    {
    case PoolAction::pool:
        // The original's Pool puts every member's money in the vault
        // (money.pas, PoolMoney); OpenGoldBox's party has one purse.
        move_coins(wealth, held.money, kept_coins(host.game()));
        party.set_wealth(wealth);
        host.log_player("pools the party's money in the vault");
        break;
    case PoolAction::deposit_coin:
    {
        // The Krynn original's Money leaves coins of one kind (viewchar.pas,
        // DropMoneyMenu): here all the party's coins of that kind.
        const std::array kind{static_cast<Coin>(picked.item)};
        move_coins(wealth, held.money, kind);
        party.set_wealth(wealth);
        host.log_player("leaves money in the vault");
        break;
    }
    case PoolAction::deposit_item:
    {
        if (host.game() == GoldBoxGame::dark_queen_of_krynn &&
            held.items.size() >= dark_queen_vault_capacity)
        {
            throw std::runtime_error("Vault is full!");
        }
        auto item = party.member(picked.member).item_sources.at(picked.item);
        item.stored.readied_raw = 0;
        party.drop(picked.member, picked.item);
        host.log_player("leaves " + item.label() + " in the vault");
        held.items.push_back(std::move(item));
        break;
    }
    case PoolAction::take_money:
        move_coins(held.money, wealth, every_coin);
        party.set_wealth(wealth);
        host.log_player("takes the vault's money");
        break;
    case PoolAction::take_coin:
    {
        // The original asks how many; here all of that kind.
        const std::array kind{static_cast<Coin>(picked.item)};
        move_coins(held.money, wealth, kind);
        party.set_wealth(wealth);
        host.log_player("takes money from the vault");
        break;
    }
    case PoolAction::recipient:
    {
        const auto &item = held.items.at(visit.item);
        party.take_item(picked.member, item);
        host.log_player("takes " + item.label() + " from the vault");
        held.items.erase(held.items.begin() + static_cast<std::ptrdiff_t>(visit.item));
        break;
    }
    default:
        break;
    }
}
} // namespace opengold::por
