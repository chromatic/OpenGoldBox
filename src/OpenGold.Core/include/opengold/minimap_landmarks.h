#ifndef OPENGOLD_MINIMAP_LANDMARKS_H
#define OPENGOLD_MINIMAP_LANDMARKS_H

#include "opengold/exploration_view.h"
#include "opengold/shop_data.h"
#include "opengold/training_hall.h"
#include <functional>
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
    travel,
    fortune_teller,
    ohlo
};

struct Landmark
{
    LandmarkCategory category;
    std::string name;
    std::string proprietor;
    bool entrance{};
    bool show_symbol{true};
    std::string shop_type{};                    // "Arms & Armor"
    std::vector<std::string> classes_trained{}; // by their stable IDs
    std::vector<std::string> destinations{};
    bool operator==(const Landmark &) const = default;
};

// What New Phlan's services offer this party now.
struct LandmarkServices
{
    std::function<std::vector<std::string>(TrainingHall)> classes_trained;
    bool sokal_keep_free{};
};

// The room footprint includes its service tiles and the floor between them.
[[nodiscard]] bool in_new_phlan_tavern(unsigned area, unsigned x, unsigned y);

// Discovered landmarks and their revealed interior squares.
// Map knowledge already belongs to the campaign save.
[[nodiscard]] std::vector<std::optional<Landmark>>
minimap_landmarks(unsigned area, const por::GeoMap &map, const por::MapKnowledge &visited,
                  const por::MapKnowledge &seen, std::span<const ShopSite> shops,
                  std::span<const TempleSite> temples, const LandmarkServices &services);
} // namespace opengold

#endif
