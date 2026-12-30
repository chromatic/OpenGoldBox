#ifndef OPENGOLDBOX_DISPLAY_UNITS_H
#define OPENGOLDBOX_DISPLAY_UNITS_H

#include <godot_cpp/variant/string.hpp>
#include <string_view>

namespace display_units
{
enum class Choice
{
    automatic,
    imperial,
    metric
};

// Automatic follows the system region. Only a locale without one needs
// the game's language as a fallback.
void initialize(Choice choice, const godot::String &language);
bool automatic_metric();
bool metric();

// Format the number separately where a label or column supplies the unit.
godot::String weight(double pounds, bool show_plus = false);
godot::String distance(int feet);
godot::String weight_unit();

// A combat square is five feet in the movement values exposed by Original Rules.
constexpr int original_movement_squares(int feet) noexcept
{
    return feet / 5;
}

// Only translate measurements in the message template. Player names, other
// inserted values and campaign text are never scanned for numbers or units.
godot::String template_text(std::string_view source, const godot::String &translated);
} // namespace display_units

#endif
