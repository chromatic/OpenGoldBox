#ifndef OPENGOLD_MINIMAP_LANDMARKS_H
#define OPENGOLD_MINIMAP_LANDMARKS_H

#include "opengold/exploration_view.h"
#include "opengold/shop_data.h"
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace opengold
{
enum class LandmarkCategory
{
    shop,
    temple,
    civic,
    inn,
    tavern,
    training,
    travel
};

struct Landmark
{
    LandmarkCategory category;
    std::string name;
    std::string proprietor;
    bool entrance{};
    bool operator==(const Landmark &) const = default;
};

// The visited squares in New Phlan and its service interiors. Map knowledge
// already belongs to the campaign save; seeing a square through a door does
// not reveal its service.
[[nodiscard]] std::vector<std::optional<Landmark>>
minimap_landmarks(unsigned area, const por::GeoMap &map, const por::MapKnowledge &visited,
                  std::span<const ShopSite> shops, std::span<const TempleSite> temples);
} // namespace opengold

#endif
