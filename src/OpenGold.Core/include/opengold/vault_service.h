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

// A vault's money, by Coin, and the items left in it.
struct VaultContents
{
    std::array<std::uint32_t, 7> money{};
    std::vector<Equipment> items;
};

// A vault kept in a file of its own, as written and read (campaign_save.cpp).
// decode_vault throws on bytes that are not a vault.
[[nodiscard]] std::string encode_vault(const VaultContents &vault);
[[nodiscard]] VaultContents decode_vault(std::string_view bytes);

// The vaults of the games whose scripts open their original's vault
// (game_vault.cpp): Secret's, Gateway's, Pools of Darkness's and Treasures'
// PoolVault, Death Knights' PoolVault and The Dark Queen's vault_menu. Each is
// kept as its original keeps it: Secret's one vault for all its saved games in
// a file of OpenGoldBox's own, the others' with each saved game; never in the
// user's original vault files.
class VaultService
{
  public:
    // The cell a game's scripts set to 1 before the COMBAT that opens its
    // vault (eclvm.pas, EclCombat; Dark Queen's eclrun.c): Secret's and
    // Gateway's 4CFCh, Pools of Darkness's, Treasures' and The Dark Queen's
    // 31h, Death Knights' 4D00h; none for a game without that vault.
    [[nodiscard]] static std::optional<EclAddress> vault_cell(GoldBoxGame game) noexcept;
    // Whether the game's original keeps a vault with each saved game, as
    // all but Secret's do.
    [[nodiscard]] static bool vault_with_saved_game(GoldBoxGame game) noexcept;
    // The vault opens with what it holds; the script's `request` is answered,
    // and the cell cleared, when the party leaves, which writes the vault
    // back. `vault_folder` holds the file of a vault kept outside the saved
    // game.
    void open_vault(TownServiceHost &host, std::uint64_t request, EclAddress cell,
                    std::filesystem::path vault_folder);
    // The party chose the vault menu's `choice`.
    bool choose_at_vault(TownServiceHost &host, std::size_t choice);

    [[nodiscard]] bool visiting() const noexcept
    {
        return vault_visit_.has_value();
    }

    // A new game's vault kept with the saved game starts with `steel`, as
    // Death Knights' does with a Champions save's bank (saveload.pas,
    // LoadVault: 100 steel for each lot of its 4C33h).
    void start_with_steel(std::uint32_t steel) noexcept
    {
        saved_vault_.money[static_cast<std::size_t>(Coin::platinum)] = steel;
    }

    // Forgets the visit, as a new run of the tour or a loaded save does.
    void close() noexcept
    {
        vault_visit_.reset();
    }

    // Reads the vault kept with the saved game from a campaign save, or
    // writes a const one (campaign_save.cpp).
    template <class Codec, class Vault> static void save_vault(Codec &codec, Vault &vault);

  private:
    // Each original's menu (game_vault.cpp, home_choices) and what its
    // choices open: View's (Gateway's Deposit's) items and money to leave,
    // Items' (Gateway's Vault's) items, Money's kinds of coin, Take's
    // (Withdraw's) money and items, and who takes an item.
    enum class PoolMenu
    {
        home,
        view,
        items,
        money,
        take,
        recipient
    };
    enum class PoolAction
    {
        view,
        items,
        money,
        take,
        pool,
        share,
        leave,
        deposit_item,
        deposit_coin,
        take_coin,
        take_item,
        recipient,
        back
    };

    struct PoolChoice
    {
        PoolAction action{};
        opengold::MemberId member{};
        // The item's id or its place in the vault, or the Coin chosen.
        std::uint64_t item{};
    };

    struct PoolVisit
    {
        std::uint64_t request{};
        EclAddress cell{0};
        std::filesystem::path vault_folder;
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
    // Carries out a choice that changes what the party or the vault holds.
    void act_at_vault(TownServiceHost &host, const PoolChoice &picked);
};
} // namespace opengold::por
#endif
