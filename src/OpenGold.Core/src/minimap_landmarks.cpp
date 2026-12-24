#include "opengold/minimap_landmarks.h"
#include <initializer_list>
#include <utility>

namespace opengold
{
std::vector<std::optional<Landmark>> minimap_landmarks(unsigned area, const por::GeoMap &map,
                                                       const por::MapKnowledge &visited,
                                                       std::span<const ShopSite> shops,
                                                       std::span<const TempleSite> temples)
{
    std::vector<std::optional<Landmark>> tiles(map.cells.size());
    const auto put = [&](unsigned x, unsigned y, const Landmark &landmark)
    {
        if (x < map.width && y < map.height)
        {
            const auto at = y * map.width + x;
            if (visited.test(at))
            {
                tiles[at] = landmark;
            }
        }
    };
    using enum LandmarkCategory;
    if (area == 8 || area == 11)
    {
        const auto place = area == 8 ? Landmark{civic, "City Hall", {}, false}
                                     : Landmark{training, "Training Halls", {}, false};
        for (unsigned y = 0; y < map.height; ++y)
        {
            for (unsigned x = 0; x < map.width; ++x)
            {
                put(x, y, place);
            }
        }
        return tiles;
    }
    if (area != 0)
    {
        return tiles;
    }

    for (const auto &site : shops)
    {
        if (site.archive == "GEO3.DAX" && site.record == 0)
        {
            for (const auto &[x, y] : site.markers)
            {
                put(x, y, {shop, site.name, site.shopkeeper, false});
            }
        }
    }
    for (const auto &site : temples)
    {
        if (site.archive == "GEO3.DAX" && site.record == 0)
        {
            for (const auto &[x, y] : site.markers)
            {
                put(x, y, {temple, site.name, {}, false});
            }
        }
    }

    // The other services in GEO3:0 use common scripts. Group the cells
    // by the actual rooms in the map rather than by shared event IDs.
    const auto mark =
        [&](const Landmark &place, std::initializer_list<std::pair<unsigned, unsigned>> room)
    {
        for (const auto &[x, y] : room)
        {
            put(x, y, place);
        }
    };
    mark({civic, "City Hall", {}, true}, {{4, 4}});
    mark({training, "Training Halls", {}, true}, {{6, 1}, {6, 2}});
    mark({travel, "Passenger Docks", {}, true}, {{11, 1}, {11, 2}});
    mark({travel, "West Gate", {}, true}, {{0, 4}});
    mark({inn, "The Wayfarer's Rest", {}, false}, {{4, 12}, {4, 13}});
    mark({inn, "The Open Lantern", {}, false}, {{6, 12}, {6, 13}});
    mark({inn, "The Westward Inn", {}, false}, {{0, 14}, {1, 14}, {2, 14}});
    mark({tavern, "The Copper Cup", {}, false}, {{10, 8}});
    mark({tavern, "The Lantern and Cask", {}, false}, {{8, 9}});
    mark({tavern, "The Sailor's Table", {}, false}, {{14, 10}, {15, 10}});
    mark({tavern, "The Crooked Oar", {}, false}, {{15, 12}, {15, 13}, {15, 14}});
    return tiles;
}
} // namespace opengold
