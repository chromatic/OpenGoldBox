#ifndef OPENGOLD_BOW_POSE_ART_H
#define OPENGOLD_BOW_POSE_ART_H

#include "opengold/campaign_encounter.h"
#include "opengold/formats.h"
#include <optional>

namespace opengold::por
{
// Pool of Radiance draws both its Goblin Leaders, the one with a short sword
// and the one with a long bow, as the same swordsman (combat icon 3). These are
// the bow poses it lacks: ready with an arrow nocked, and the shot with the
// arrow gone, which flies as a missile of its own. They are the game's own
// swordsman with the sword, shield and arms redrawn, so they keep its colors,
// size and footing.
[[nodiscard]] WeaponSetArt draw_goblin_bow(const Image &swordsman);

// Those poses for a creature's original ready pose, if it is that swordsman.
[[nodiscard]] std::optional<WeaponSetArt> original_bow_art(const Image &ready);
} // namespace opengold::por

#endif
