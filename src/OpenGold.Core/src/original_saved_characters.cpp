#include "opengold/original_saved_characters.h"

#include "archive_io.h"
#include "area_loading.h"
#include "opengold/coin_purse.h"
#include "opengold/original_combat.h"
#include "opengold/path_text.h"

#include <algorithm>
#include <array>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>

namespace opengold
{
namespace
{

// The files a game saves a character in, by their extensions, and the size
// of its record (Curse's charFileSizes and SaveChar, Pool of Radiance's
// SaveChar).
struct SaveFiles
{
    std::string_view alone, saved_game, items, effects;
    std::uintmax_t record_size;
};

SaveFiles save_files_of(GoldBoxGame game)
{
    switch (game)
    {
    case GoldBoxGame::pool_of_radiance:
        return {"CHA", "SAV", "ITM", "SPC", 285};
    case GoldBoxGame::curse_of_the_azure_bonds:
        return {"GUY", "SAV", "SWG", "FX", 422};
    default:
        throw std::invalid_argument("No saved characters are read for this game");
    }
}

// The folder's files by their names in capitals: DOS names have no case.
std::map<std::string, std::filesystem::path> files_by_name(const std::filesystem::path &folder)
{
    std::map<std::string, std::filesystem::path> files;
    for (const auto &entry : std::filesystem::directory_iterator(folder))
    {
        if (entry.is_regular_file())
        {
            files.emplace(por::detail::upper_ascii(path_text(entry.path().filename())),
                          entry.path());
        }
    }
    return files;
}

// Where the record keeps its portrait and combat icon: portrait head and
// body, icon head and body, order, icon size, then the icon's six colors.
std::size_t appearance_offset(GoldBoxGame game)
{
    return game == GoldBoxGame::pool_of_radiance ? 187 : 319;
}

// The record's portrait and combat icon. Each of its icon colors colors the
// icon's pixels of one index (1, 2, 3, 4, 6 and 7: defaultIconColors) with
// its low nibble and those of that index + 8 with its high nibble; each
// index is one of the appearance's parts.
por::CharacterAppearance record_appearance(const por::CharacterRecord &record)
{
    const auto &raw = record.raw;
    const auto at = appearance_offset(record.game);
    por::CharacterAppearance look;
    look.portrait_head = raw[at];
    look.portrait_body = raw[at + 1];
    look.combat_head = raw[at + 2];
    look.combat_body = raw[at + 3];
    constexpr std::uint8_t short_icon = 1;
    look.icon_size = raw[at + 5] == short_icon ? por::IconSize::small : por::IconSize::regular;
    static constexpr std::array<std::size_t, 6> parts{1, 4, 5, 2, 3, 0};
    for (std::size_t color = 0; color < parts.size(); ++color)
    {
        const auto pair = raw[at + 6 + color];
        look.colors[0][parts[color]] = pair & 0x0F;
        look.colors[1][parts[color]] = pair >> 4;
    }
    try
    {
        por::validate_character_appearance(look);
    }
    catch (const std::runtime_error &)
    {
        // A record whose art the game does not have shows the default.
        return {};
    }
    return look;
}

// The saved game a record file belongs to: CHRDAT, its letter, its place.
std::optional<char> saved_game_of(std::string_view stem)
{
    constexpr std::string_view prefix = "CHRDAT";
    if (!stem.starts_with(prefix) || stem.size() <= prefix.size())
    {
        return std::nullopt;
    }
    return stem[prefix.size()];
}

} // namespace

std::filesystem::path original_save_folder(const std::filesystem::path &game_folder)
{
    if (!std::filesystem::is_directory(game_folder))
    {
        return {};
    }
    for (const auto &entry : std::filesystem::directory_iterator(game_folder))
    {
        if (entry.is_directory() &&
            por::detail::upper_ascii(path_text(entry.path().filename())) == "SAVE")
        {
            return entry.path();
        }
    }
    return game_folder / "SAVE";
}

std::vector<OriginalSavedCharacter>
read_original_saved_characters(const std::filesystem::path &save_folder,
                               const std::filesystem::path &game_folder, GoldBoxGame game)
{
    const auto kinds = save_files_of(game);
    if (!std::filesystem::is_directory(save_folder))
    {
        return {};
    }
    const auto files = files_by_name(save_folder);
    std::vector<OriginalSavedCharacter> found;
    std::optional<por::detail::AreaFiles> items;
    for (const auto &[name, path] : files)
    {
        const auto dot = name.rfind('.');
        if (dot == std::string::npos)
        {
            continue;
        }
        const auto stem = name.substr(0, dot);
        const auto extension = std::string_view(name).substr(dot + 1);
        if ((extension != kinds.alone && extension != kinds.saved_game) ||
            std::filesystem::file_size(path) != kinds.record_size)
        {
            continue;
        }
        auto record = por::decode_character(por::detail::read_archive(path), game);
        // A saved game's NPC is the computer's; the original lists only the
        // player's characters.
        constexpr std::uint8_t npc = 0x80;
        if (!record || record->npc_flag >= npc)
        {
            continue;
        }
        OriginalSavedCharacter saved;
        saved.record_file = path;
        if (extension == kinds.saved_game)
        {
            saved.saved_game = saved_game_of(stem);
        }
        saved.appearance = record_appearance(*record);
        saved.creature.stored = std::move(*record);
        if (const auto list = files.find(stem + "." + std::string(kinds.items));
            list != files.end())
        {
            if (!items)
            {
                auto naming = por::detail::read_item_naming(game_folder, game);
                items.emplace(game_folder, std::move(naming.templates), std::move(naming.words),
                              game);
            }
            saved.creature.equipment =
                items->equipment_list(por::detail::read_archive(list->second), list->first);
        }
        if (const auto list = files.find(stem + "." + std::string(kinds.effects));
            list != files.end())
        {
            const auto effects = por::decode_effects(por::detail::read_archive(list->second));
            if (!effects)
            {
                throw std::runtime_error("Invalid effects in " + list->first);
            }
            for (const auto &effect : *effects)
            {
                saved.creature.effects.push_back({effect, por::describe_effect(effect.code)});
            }
        }
        found.push_back(std::move(saved));
    }
    std::ranges::stable_sort(found,
                             [](const OriginalSavedCharacter &a, const OriginalSavedCharacter &b)
                             {
                                 return a.saved_game.has_value() < b.saved_game.has_value();
                             });
    return found;
}

MemberId add_original_saved_character(CampaignParty &party, const OriginalSavedCharacter &saved)
{
    const auto &rules = *party.character_rules();
    const auto &record = saved.creature.stored;
    const auto draft = rules.record_draft(record.raw);
    if (!draft)
    {
        throw std::runtime_error("These rules take in no character an original game saved");
    }
    // Pool and Curse use C_Status values 4..8 for disabled characters. In
    // those states DOS can store a negative current HP in the single HP byte.
    constexpr unsigned unconscious = 4, dying = 5, dead = 6, petrified = 7, gone = 8;
    rules::VitalState vitals;
    vitals.hit_points = std::min(record.current.hit_points_raw, record.max_hit_points);
    if (record.status == unconscious || record.status == dying || record.status == dead ||
        record.status == gone)
    {
        vitals.hit_points = 0;
    }
    vitals.dead = record.status == dead || record.status == gone;
    if (record.status == petrified)
    {
        vitals.description = original::stoned_description;
        vitals.hit_points = 0;
    }
    if (!saved.creature.effects.empty() &&
        (record.game == GoldBoxGame::champions_of_krynn ||
         record.game == GoldBoxGame::death_knights_of_krynn ||
         record.game == GoldBoxGame::secret_of_the_silver_blades ||
         record.game == GoldBoxGame::gateway_to_the_savage_frontier))
    {
        std::vector<por::EffectRecord> rows;
        for (const auto &effect : saved.creature.effects)
        {
            rows.push_back(effect.stored);
        }
        vitals.resources =
            original::rested_state(original::saved_character_effects(rows, record.game));
    }
    const auto id = party.add_pc(Character(rules, *draft, saved.appearance), std::move(vitals));
    for (const auto &item : saved.creature.equipment)
    {
        const auto before = party.member(id).character.inventory().items().size();
        party.take_item(id, item);
        const auto &now = party.member(id).character.inventory().items();
        if (!item.stored.readied() || now.size() == before)
        {
            continue;
        }
        try
        {
            (void)party.equip(id, now.back().id);
        }
        catch (const std::runtime_error &)
        {
            // The rules will not ready it with the others (its hands full,
            // its class refused): it stays in the pack.
        }
    }
    for (std::size_t coin = 0; coin < record.wealth.size(); ++coin)
    {
        party.add_coins(static_cast<Coin>(coin), record.wealth[coin]);
    }
    return id;
}

} // namespace opengold
