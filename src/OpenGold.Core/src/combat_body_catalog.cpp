#include "opengold/combat_body_catalog.h"
#include "opengold/path_text.h"
#include "opengold/campaign_party.h"
#include "opengold/item_key.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <set>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>

namespace opengold::por
{
namespace
{
unsigned index_field(std::string_view field, unsigned limit)
{
    // from_chars parses in place, with this module's errors and the same range
    // everywhere (Effective C++ Item 54).
    unsigned value{};
    const auto end = field.data() + field.size();
    const auto [stop, error] = std::from_chars(field.data(), end, value);
    if (field.empty() || stop != end || error == std::errc::invalid_argument)
    {
        throw std::runtime_error("Invalid combat catalog number");
    }
    if (error != std::errc{} || value >= limit)
    {
        throw std::runtime_error("Combat catalog number out of range");
    }
    return value;
}

std::string strip_cr(std::string text)
{
    if (!text.empty() && text.back() == '\r')
    {
        text.pop_back();
    }
    return text;
}

} // namespace

CombatBodyCatalog CombatBodyCatalog::load(const std::filesystem::path &assignments,
                                          const std::filesystem::path &options_file)
{
    CombatBodyCatalog result;
    std::ifstream options(options_file);
    if (!options)
    {
        throw std::runtime_error("Cannot open combat look options: " + path_text(options_file));
    }
    std::set<std::string> keys{"unreviewed"};
    std::string line;
    std::set<int> item_types;
    while (std::getline(options, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        const auto first = line.find('\t'), second = line.find('\t', first + 1),
                   third = line.find('\t', second + 1);
        if (first == std::string::npos || second == std::string::npos ||
            third == std::string::npos || line.find('\t', third + 1) != std::string::npos)
        {
            throw std::runtime_error("Invalid combat look option row");
        }
        const auto variant = strip_cr(line.substr(third + 1));
        CombatLookOption option{
            line.substr(0, first), line.substr(first + 1, second - first - 1),
            static_cast<int>(
                index_field(std::string_view(line).substr(second + 1, third - second - 1), 256))};
        if (variant != "ordinary" || option.id.empty() || option.label.empty() ||
            !keys.insert(option.id).second || !keys.insert(option.id + "_shield").second ||
            !item_types.emplace(option.original_type).second)
        {
            throw std::runtime_error("Duplicate or invalid combat look option");
        }
        result.options_.push_back(std::move(option));
    }
    if (!options.eof() || result.options_.empty())
    {
        throw std::runtime_error("Invalid combat look options file");
    }
    std::ifstream in(assignments);
    if (!in)
    {
        throw std::runtime_error("Cannot open combat body catalog: " + path_text(assignments));
    }
    std::array<bool, 35> seen{};
    unsigned count = 0;
    while (std::getline(in, line))
    {
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        const auto tab = line.find('\t');
        if (tab == std::string::npos || line.find('\t', tab + 1) != std::string::npos)
        {
            throw std::runtime_error("Invalid combat body catalog row");
        }
        if (line.substr(0, tab) == "deleted")
        {
            const auto key = strip_cr(line.substr(tab + 1));
            if (key == "unreviewed" || !keys.contains(key) || !result.deleted_.insert(key).second)
            {
                throw std::runtime_error("Invalid deleted combat combination");
            }
            continue;
        }
        const auto index = index_field(std::string_view(line).substr(0, tab), 35);
        auto values = strip_cr(line.substr(tab + 1));
        if (seen[index] || values.empty())
        {
            throw std::runtime_error("Invalid or duplicate combat body assignment");
        }
        if (values != "unreviewed")
        {
            for (std::size_t begin = 0;;)
            {
                const auto end = values.find(',', begin);
                auto key = values.substr(begin, end == std::string::npos ? end : end - begin);
                if (key.starts_with("silver_"))
                {
                    key = "type_" + key.substr(7);
                }
                if (key == "unreviewed" || !keys.contains(key))
                {
                    throw std::runtime_error("Unknown combat body assignment");
                }
                result.bodies_[index].insert(std::move(key));
                if (end == std::string::npos)
                {
                    break;
                }
                begin = end + 1;
            }
        }
        seen[index] = true;
        ++count;
    }
    if (!in.eof() || count < 33 ||
        !std::all_of(
            seen.begin(), seen.begin() + 33,
            [](bool present)
            {
                return present;
            }))
    {
        throw std::runtime_error("Combat body catalog must contain all original 33 bodies");
    }
    for (auto &body : result.bodies_)
    {
        for (const auto &key : result.deleted_)
        {
            body.erase(key);
        }
    }
    return result;
}

void CombatBodyCatalog::assign_body(unsigned body, std::set<std::string> combinations)
{
    if (body >= bodies_.size())
    {
        throw std::out_of_range("Combat body out of range");
    }
    for (const auto &combination : combinations)
    {
        if (!names_option(combination) || deleted_.contains(combination))
        {
            throw std::invalid_argument("Unknown or deleted combat combination: " + combination);
        }
    }
    bodies_[body] = std::move(combinations);
}

// As a "deleted" row in the file does: no body keeps the combination.
void CombatBodyCatalog::delete_combination(const std::string &combination)
{
    if (!names_option(combination))
    {
        throw std::invalid_argument("Unknown combat combination: " + combination);
    }
    deleted_.insert(combination);
    for (auto &body : bodies_)
    {
        body.erase(combination);
    }
}

void CombatBodyCatalog::clear_assignments()
{
    for (auto &body : bodies_)
    {
        body.clear();
    }
    deleted_.clear();
}

bool CombatBodyCatalog::names_option(const std::string &combination) const
{
    return std::any_of(options_.begin(), options_.end(),
                       [&](const auto &option)
                       {
                           return combination == option.id || combination == option.id + "_shield";
                       });
}

namespace
{
// The looks are known by Pool of Radiance's item types (combat-body-options).
constexpr int shield_type = 59;

// What an SRD item is, without its enchantment or power: "javelin" for a
// Javelin of Lightning.
std::string item_kind(std::string_view definition)
{
    const auto base = rules::base_item_key(definition);
    return std::string(base.substr(0, base.find(':')));
}

std::string pool_kind(int type)
{
    Equipment plain;
    plain.stored.type = static_cast<std::uint8_t>(type);
    return item_kind(equipment_conversion(plain, GoldBoxGame::pool_of_radiance));
}

// The type an item looks like. An SRD item goes by what it is: its record's type
// is a number of its own game, where 36 may be plate armor and not a long sword.
int look_type(const CombatEquipment &item)
{
    if (item.definition_id.empty() || item_of_original_key(item.definition_id))
    {
        return item.original_type;
    }
    const auto kind = item_kind(item.definition_id);
    if (item.original_type >= 0 && pool_kind(item.original_type) == kind)
    {
        return item.original_type;
    }
    // The first choice of those that several types are.
    static constexpr std::array<std::pair<std::string_view, int>, 7> chosen{
        {{"dagger", 8},
         {"mace", 23},
         {"quarterstaff", 33},
         {"longsword", 36},
         {"longbow", 43},
         {"shortbow", 44},
         {"shield", shield_type}}};
    if (const auto found =
            std::ranges::find(chosen, kind, &std::pair<std::string_view, int>::first);
        found != chosen.end())
    {
        return found->second;
    }
    for (int type = 1; item.original_type >= 0 && type < shield_type; ++type)
    {
        if (pool_kind(type) == kind)
        {
            return type;
        }
    }
    return -1;
}
} // namespace

ResolvedCombatAppearance resolve_combat_appearance(const PartyMember &member,
                                                   const CombatBodyCatalog &catalog)
{
    std::vector<CombatEquipment> equipped;
    equipped.reserve(member.equipped.size());
    for (const auto id : member.equipped)
    {
        const auto item = member.character.inventory().find(id);
        if (!item)
        {
            throw std::runtime_error("Equipped item is missing");
        }
        equipped.push_back(
            {item->get().original_type, item->get().name, item->get().definition_id});
    }
    auto appearance = member.character.appearance();
    auto selection = catalog.choose(equipped, appearance.combat_body);
    return {std::move(appearance), std::move(selection)};
}

ResolvedCombatAppearance resolve_wielded_appearance(const PartyMember &member,
                                                    const CombatBodyCatalog &catalog,
                                                    std::string_view weapon_definition,
                                                    bool shield_on)
{
    std::vector<CombatEquipment> held;
    for (const auto &item : member.character.inventory().items())
    {
        if (!weapon_definition.empty() && item.definition_id == weapon_definition)
        {
            held.push_back({item.original_type, item.name, item.definition_id});
            break;
        }
    }
    for (const auto id : member.equipped)
    {
        const auto item = member.character.inventory().find(id);
        if (!item)
        {
            throw std::runtime_error("Equipped item is missing");
        }
        CombatEquipment worn{item->get().original_type, item->get().name,
                             item->get().definition_id};
        if (shield_on && look_type(worn) == shield_type)
        {
            held.push_back(std::move(worn));
        }
    }
    auto appearance = member.character.appearance();
    auto selection = catalog.choose(held, appearance.combat_body);
    return {std::move(appearance), std::move(selection)};
}

PartyCombatIcons party_combat_icons(const PartyMember &member, const CharacterArt &art,
                                    const CombatBodyCatalog *looks)
{
    if (!looks)
    {
        const auto appearance = member.character.appearance();
        return {art.icon(appearance, IconPose::ready), art.icon(appearance, IconPose::action), {}};
    }
    const auto resolved = resolve_combat_appearance(member, *looks);
    return {resolved.icon(art, IconPose::ready), resolved.icon(art, IconPose::action),
            resolved.selection.matched ? std::string{} : resolved.selection.label};
}

CombatLooksLoad load_combat_looks(const std::filesystem::path &assignments,
                                  const std::filesystem::path &options_file)
{
    try
    {
        return {CombatBodyCatalog::load(assignments, options_file), {}};
    }
    catch (const std::exception &error)
    {
        return {std::nullopt, "Cannot load the party's combat looks " + path_text(assignments) +
                                  " and " + path_text(options_file) + ": " + error.what()};
    }
}

Image ResolvedCombatAppearance::icon(const CharacterArt &art, IconPose pose) const
{
    // Missing artwork must not falsely show the weapon baked into the saved body.
    return art.equipped_icon(appearance, selection.matched ? selection.body : 0, pose);
}

CombatBodySelection CombatBodyCatalog::choose(std::span<const CombatEquipment> equipped,
                                              unsigned fallback) const
{
    bool shield = false;
    const CombatEquipment *weapon = nullptr;
    int weapon_type = -1;
    for (const auto &item : equipped)
    {
        const int type = look_type(item);
        if (type == shield_type)
        {
            shield = true;
        }
        else
        {
            if (!weapon && std::any_of(options_.begin(), options_.end(),
                                       [&](const auto &option)
                                       {
                                           return option.original_type == type;
                                       }))
            {
                weapon = &item;
                weapon_type = type;
            }
        }
    }
    const auto type = weapon ? weapon_type : 0;
    const auto option = std::find_if(options_.begin(), options_.end(),
                                     [&](const auto &value)
                                     {
                                         return value.original_type == type;
                                     });
    const auto key = (option == options_.end() ? "type_" + std::to_string(type) : option->id) +
                     (shield ? "_shield" : "");
    const auto label =
        (option == options_.end() ? "Unknown weapon" : option->label) + (shield ? " & Shield" : "");
    if (deleted_.contains(key))
    {
        return {fallback, false, key, label};
    }
    if (fallback < bodies_.size() && bodies_[fallback].contains(key))
    {
        return {fallback, true, key, label};
    }
    for (unsigned id = 0; id < bodies_.size(); ++id)
    {
        if (bodies_[id].contains(key))
        {
            return {id, true, key, label};
        }
    }
    return {fallback, false, key, label};
}
} // namespace opengold::por
