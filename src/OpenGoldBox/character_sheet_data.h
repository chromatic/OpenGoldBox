#ifndef OPENGOLDBOX_CHARACTER_SHEET_DATA_H
#define OPENGOLDBOX_CHARACTER_SHEET_DATA_H
#include "character_sheet_model.h"
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <string_view>

namespace presentation
{
// An original-rules character sheet (character_sheet_model.h) in the player's
// language, with its section titles and column headings, as
// character_sheet.gd draws it. `portrait` and `combat_icon` may be null: the
// sheet then keeps its text and leaves the art out.
[[nodiscard]] godot::Dictionary
character_sheet_data(const character_sheet::CharacterSheet &sheet,
                     const godot::Ref<godot::Texture2D> &portrait,
                     const godot::Ref<godot::Texture2D> &combat_icon);

// Whether a character has this sheet: a D&D character under the original
// rules. The SRD's characters and Buck Rogers's, whose `game_record` holds
// their record (the party's, or a draft's rules data), keep their text sheets.
[[nodiscard]] bool has_character_sheet(const opengold::rules::RulesModule &rules,
                                       const opengold::Character &character,
                                       std::string_view game_record);
} // namespace presentation
#endif
