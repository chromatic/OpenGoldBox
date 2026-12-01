#ifndef OPENGOLD_VAULT_SERVICE_H
#define OPENGOLD_VAULT_SERVICE_H

#include "opengold/campaign_party.h"
#include "opengold/ecl_address.h"
#include "opengold/equipment.h"
#include "opengold/gold_box_game.h"
#include "opengold/message.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opengold::por
{
class TownServiceHost;

// Where the vaults of Secret, Gateway, Pools of Darkness and Treasures keep
// what is left in them: the Options screen's Vaults (docs/CONFIGURATION.md).
enum class VaultPlace : std::uint8_t
{
    // As the game's original: Secret's one vault for all its saved games,
    // written as the party leaves it; the others' a vault with each saved
    // game.
    as_the_original,
    // A vault with each saved game, back as it was when the save is loaded.
    saved_game,
    // One vault for every OpenGoldBox game that has one.
    all_games
};

// A vault's place; the folder where a vault kept outside the saved game is
// written; and the game's own folder, whose files turn another game's item
// into this game's.
struct VaultStore
{
    VaultPlace place{VaultPlace::as_the_original};
    std::filesystem::path vault_folder, game_folder;
};

// An item left in a vault, with the game whose item it is.
struct VaultItem
{
    GoldBoxGame game{};
    Equipment item;
};

// A vault's money, by Coin, and the items left in it, which it holds without
// limit, as the original's list does.
struct VaultContents
{
    std::array<std::uint32_t, 7> money{};
    std::vector<VaultItem> items;
};

// A vault kept in a file of its own, as written and read (campaign_save.cpp).
// decode_vault throws on bytes that are not a vault.
[[nodiscard]] std::string encode_vault(const VaultContents &vault);
[[nodiscard]] VaultContents decode_vault(std::string_view bytes);

// The vaults. Dark Queen of Krynn's (dark_queen_vault.cpp): its contents
// belong to this campaign save, shared by its vault entrances, never to the
// user's original VAULT*.DAT files. And the original's PoolVault of Secret,
// Gateway, Pools of Darkness and Treasures (game_vault.cpp), kept where
// VaultStore says, never in the user's original vault files either.
class VaultService
{
  public:
    // The vault opens; the script's `request` is answered when the party
    // leaves.
    void open_dark_queen_vault(TownServiceHost &host, std::uint64_t request);
    // The party chose the menu's `choice`.
    bool choose_dark_queen_vault(TownServiceHost &host, std::size_t choice);

    // The cell a game's scripts set to 1 before the COMBAT that opens its
    // vault (eclvm.pas, EclCombat): Secret's and Gateway's 4CFCh, Pools of
    // Darkness's and Treasures' 31h; none for a game without that vault.
    [[nodiscard]] static std::optional<EclAddress> vault_cell(GoldBoxGame game) noexcept;
    // The vault opens with what `store` keeps in it; the script's `request`
    // is answered, and the cell cleared, when the party leaves, which writes
    // the vault back.
    void open_vault(TownServiceHost &host, std::uint64_t request, EclAddress cell,
                    VaultStore store);
    // The party chose the vault menu's `choice`.
    bool choose_at_vault(TownServiceHost &host, std::size_t choice);

    [[nodiscard]] bool visiting() const noexcept
    {
        return dark_queen_vault_visit_.has_value() || vault_visit_.has_value();
    }

    [[nodiscard]] bool visiting_vault() const noexcept
    {
        return vault_visit_.has_value();
    }

    // Forgets the visit, as a new run of the tour or a loaded save does.
    void close() noexcept
    {
        dark_queen_vault_visit_.reset();
        vault_visit_.reset();
    }

    // Reads `vault`'s contents from a campaign save, or writes a const one
    // (campaign_save.cpp): Dark Queen's vault, and the vault kept with the
    // saved game.
    template <class Codec, class Vault> static void save(Codec &codec, Vault &vault);
    template <class Codec, class Vault> static void save_vault(Codec &codec, Vault &vault);

  private:
    enum class VaultMenu
    {
        home,
        deposit,
        withdraw,
        recipient
    };
    enum class VaultAction
    {
        money,
        deposit,
        withdraw,
        leave,
        deposit_item,
        withdraw_money,
        withdraw_item,
        recipient,
        back
    };

    struct VaultChoice
    {
        VaultAction action{};
        opengold::MemberId member{};
        std::uint64_t item{};
    };

    struct VaultVisit
    {
        std::uint64_t request{};
        std::size_t item{};
        std::vector<VaultChoice> choices;
    };

    // The vault's steel, gems and jewelry, and its items, at most 50.
    std::array<unsigned, 3> dark_queen_vault_money_{};
    std::vector<Equipment> dark_queen_vault_items_;
    std::optional<VaultVisit> dark_queen_vault_visit_;
    void show_dark_queen_vault(TownServiceHost &host, VaultMenu menu,
                               std::vector<opengold::rules::Message> notice = {});

    // The original's PoolVault, its View's Deposit on the menu itself.
    enum class PoolMenu
    {
        home,
        deposit,
        take,
        recipient
    };
    enum class PoolAction
    {
        pool,
        deposit,
        take,
        leave,
        deposit_item,
        take_money,
        take_item,
        recipient,
        back
    };

    struct PoolChoice
    {
        PoolAction action{};
        opengold::MemberId member{};
        std::uint64_t item{};
    };

    struct PoolVisit
    {
        std::uint64_t request{};
        EclAddress cell{0};
        VaultStore store;
        VaultContents contents;
        // A vault file that cannot be read is neither offered nor written over.
        bool unreadable{};
        std::size_t item{};
        std::vector<PoolChoice> choices;
    };

    // The vault kept with this saved game.
    VaultContents saved_vault_;
    std::optional<PoolVisit> vault_visit_;
    void show_vault(TownServiceHost &host, PoolMenu menu,
                    std::vector<opengold::rules::Message> notice = {});
    void leave_vault(TownServiceHost &host);
};
} // namespace opengold::por
#endif
