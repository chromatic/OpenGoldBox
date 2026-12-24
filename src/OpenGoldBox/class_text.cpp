#include "class_text.h"
#include "opengold/original.h"
#include "opengold/srd5.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace i18n
{
namespace
{
using opengold::GoldBoxGame;
using opengold::rules::CreationChoice;

godot::String label_in(const std::vector<CreationChoice> &choices, std::string_view id)
{
    for (const auto &choice : choices)
    {
        if (choice.id == id)
        {
            return text(choice.label);
        }
    }
    return {};
}

// Each game's own classes under the original rules, by the game's number.
const std::vector<CreationChoice> &game_classes(GoldBoxGame game)
{
    static const auto all = []
    {
        std::array<std::vector<CreationChoice>, opengold::gold_box_games.size()> classes;
        for (const auto each : opengold::gold_box_games)
        {
            classes.at(static_cast<std::size_t>(each)) =
                opengold::original::character_rules(opengold::original::default_aging, each)
                    ->choices(opengold::rules::CreationField::character_class);
        }
        return classes;
    }();
    return all.at(static_cast<std::size_t>(game));
}

// An original character's classes in the rules' order, each with its level:
// the levels the sheet's advancement shows (CharacterSheet::Original), which
// level_classes does not count for a character made with several classes.
std::vector<std::pair<std::string, int>>
original_levels(const opengold::rules::CharacterSheet &sheet)
{
    using opengold::original::ClassSlot;
    const auto game = opengold::original::game_of(sheet.identity);
    std::vector<std::pair<std::string, int>> held;
    for (std::size_t at = 0; at < sheet.original->class_levels.size(); ++at)
    {
        if (const int level = sheet.original->class_levels[at]; level > 0)
        {
            held.emplace_back(opengold::original::class_slot_id(static_cast<ClassSlot>(at), game),
                              level);
        }
    }
    return held;
}

// "Fighter 3 / Thief 4", or the class's label alone for one.
godot::String summary_of(const std::vector<std::pair<std::string, int>> &held,
                         const std::function<godot::String(std::string_view)> &label,
                         const godot::String &separator, bool show_levels = true)
{
    if (held.size() == 1)
    {
        return label(held.front().first);
    }
    godot::String result;
    for (const auto &[id, levels] : held)
    {
        if (!result.is_empty())
        {
            result += separator;
        }
        result += label(id);
        if (show_levels)
        {
            result += " " + godot::String::num_int64(levels);
        }
    }
    return result;
}
} // namespace

godot::String class_label(std::string_view id)
{
    // The SRD's classes, then the original rules' classes and multi-classes,
    // Curse's (which add the paladin and ranger) holding all of them.
    static const auto choices = []
    {
        auto all = opengold::srd5::character_rules()->choices(
            opengold::rules::CreationField::character_class);
        for (auto &choice :
             opengold::original::character_rules(opengold::original::default_aging,
                                                 opengold::GoldBoxGame::curse_of_the_azure_bonds)
                 ->choices(opengold::rules::CreationField::character_class))
        {
            all.push_back(std::move(choice));
        }
        return all;
    }();
    const auto label = label_in(choices, id);
    return label.is_empty() ? godot::String::utf8(std::string(id).c_str()) : label;
}

godot::String class_label(std::string_view id, GoldBoxGame game)
{
    const auto label = label_in(game_classes(game), id);
    return label.is_empty() ? class_label(id) : label;
}

namespace
{
// Each class once, in the order taken, with the levels taken in it.
std::vector<std::pair<std::string, int>> counted(std::span<const std::string> level_classes)
{
    std::vector<std::pair<std::string, int>> held;
    for (const auto &id : level_classes)
    {
        auto found = std::find_if(held.begin(), held.end(),
                                  [&](const auto &entry)
                                  {
                                      return entry.first == id;
                                  });
        if (found == held.end())
        {
            held.emplace_back(id, 1);
        }
        else
        {
            ++found->second;
        }
    }
    return held;
}
} // namespace

godot::String class_summary(std::span<const std::string> level_classes,
                            const godot::String &separator)
{
    const auto held = counted(level_classes);
    return summary_of(
        held,
        [](std::string_view id)
        {
            return class_label(id);
        },
        separator);
}

godot::String class_summary(const opengold::rules::CharacterSheet &sheet, bool compact)
{
    const auto game = opengold::original::game_of(sheet.identity);
    const auto label = [game, &sheet](std::string_view id)
    {
        return sheet.original ? class_label(id, game) : class_label(id);
    };
    // A Buck Rogers character's career keeps no AD&D class levels.
    if (sheet.original && !opengold::is_buck_rogers(game))
    {
        if (const auto held = original_levels(sheet); !held.empty())
        {
            return summary_of(held, label, compact ? "/" : " / ", !compact);
        }
    }
    return sheet.level_classes.empty()
               ? text(sheet.character_class)
               : summary_of(counted(sheet.level_classes), label, compact ? "/" : " / ", !compact);
}
} // namespace i18n
