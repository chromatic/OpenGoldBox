#ifndef OPENGOLDBOX_SPELL_PREPARATION_H
#define OPENGOLDBOX_SPELL_PREPARATION_H

#include "opengold/rules.h"
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

namespace godot
{
class Node;
}

namespace presentation
{
[[nodiscard]] bool has_spell_preparation(const opengold::rules::RulesModule &rules,
                                         const opengold::rules::CharacterSheet &sheet);
[[nodiscard]] godot::Dictionary spell_preparation_data(const opengold::rules::RulesModule &rules,
                                                       const opengold::rules::CharacterSheet &sheet,
                                                       const opengold::rules::VitalState &vitals,
                                                       std::span<const std::string> plan);
[[nodiscard]] std::vector<std::string> spell_preparation_ids(const godot::PackedStringArray &ids);
void show_spell_preparation(godot::Node &host, const godot::Dictionary &data,
                            const godot::Callable &save);
} // namespace presentation
#endif
