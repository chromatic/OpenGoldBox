#ifndef OPENGOLD_ORIGINAL_EFFECT_VIEWS_H
#define OPENGOLD_ORIGINAL_EFFECT_VIEWS_H
#include "opengold/original_combat.h"

namespace opengold::original
{
// The effects a player would notice on a party member, for its card and sheet:
// the spells, ailments and items' powers at work on it, each named once, with
// the time left. What a race always has and the engine's own marks are left
// out.
[[nodiscard]] std::vector<rules::StatusEffectView> effect_views(std::span<const Effect> effects);
// The same for what `carried` items lay on their bearer while readied.
[[nodiscard]] std::vector<rules::StatusEffectView>
item_effect_views(std::span<const CarriedItem> carried, GoldBoxGame game);
} // namespace opengold::original
#endif
