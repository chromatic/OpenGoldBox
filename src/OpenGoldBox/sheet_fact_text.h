#ifndef OPENGOLD_SHEET_FACT_TEXT_H
#define OPENGOLD_SHEET_FACT_TEXT_H

#include "creation_sheet_model.h"
#include "localization.h"

#include <vector>

// How the character sheet and the creation sheet hand a value to their scenes.
namespace presentation
{
// Whether a value helps (1) or hurts (-1) the character, or is plain (0).
[[nodiscard]] inline int benefit(creation_sheet::Effect effect)
{
    using creation_sheet::Effect;
    return effect == Effect::helps ? 1 : effect == Effect::hurts ? -1 : 0;
}

[[nodiscard]] inline godot::String shown(const opengold::rules::Message &message)
{
    return message.source.empty() ? godot::String() : i18n::render(message);
}

[[nodiscard]] inline godot::Array shown(const std::vector<opengold::rules::Message> &messages)
{
    godot::Array result;
    for (const auto &message : messages)
    {
        result.push_back(shown(message));
    }
    return result;
}
} // namespace presentation

#endif
