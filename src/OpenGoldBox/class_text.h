#ifndef OPENGOLDBOX_CLASS_TEXT_H
#define OPENGOLDBOX_CLASS_TEXT_H
#include "localization.h"
#include "opengold/character_rules.h"
#include "opengold/gold_box_game.h"
#include <span>
#include <string>
#include <string_view>

namespace i18n
{
// A class's label by its stable ID ("rogue"), translated.
[[nodiscard]] godot::String class_label(std::string_view id);
// A class's label as the game's own creation names it: Krynn's "knight" is
// a Knight of Solamnia.
[[nodiscard]] godot::String class_label(std::string_view id, opengold::GoldBoxGame game);

// A character's classes as the sheet names them (MULTI-1): "Fighter 3 /
// Rogue 1" for several, in the order taken; the class's label alone for one.
// Under the original rules the levels are the classes' own, in the rules'
// order, and the labels the character's game's.
[[nodiscard]] godot::String class_summary(std::span<const std::string> level_classes,
                                          const godot::String &separator = " / ");

// The party's cards and roster name the classes without levels ("Fighter/Rogue"),
// which `compact` asks for.
[[nodiscard]] godot::String class_summary(const opengold::rules::CharacterSheet &sheet,
                                          bool compact = false);
} // namespace i18n
#endif
