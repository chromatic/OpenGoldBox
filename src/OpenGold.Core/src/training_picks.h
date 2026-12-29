#ifndef OPENGOLD_TRAINING_PICKS_H
#define OPENGOLD_TRAINING_PICKS_H

#include "opengold/character_rules.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>

namespace opengold::detail
{
// Fills each of the draft's training groups with its offered choices from the
// `first`-th on, going around. The options are read again before each group,
// so a later one (Expertise) sees the skills chosen before it. `whose` names
// the character in the error for a group that offers too few.
inline void pick_training(const rules::CharacterRules &creation, rules::CharacterDraft &draft,
                          std::size_t first, const std::string &whose)
{
    for (const auto &requested : creation.training_options(draft))
    {
        const auto current = creation.training_options(draft);
        const auto group =
            std::ranges::find(current, requested.id, &rules::TrainingChoiceGroup::id);
        if (group == current.end() || group->options.size() < group->count)
        {
            throw std::runtime_error("Incomplete " + whose + " training options");
        }
        for (unsigned n = 0; n < group->count; ++n)
        {
            draft.training[group->id].push_back(
                group->options[(first + n) % group->options.size()].id);
        }
    }
}
} // namespace opengold::detail
#endif
