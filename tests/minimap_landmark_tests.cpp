#include "opengold/minimap_landmarks.h"
#include "test_support.h"
#include <algorithm>
#include <filesystem>
#include <iostream>

using namespace opengold;

namespace
{
using opengold::test::check;

LandmarkServices services(bool sokal_keep_free = false)
{
    return {.classes_trained =
                [](TrainingHall hall)
            {
                const auto classes = hall_classes(hall);
                return std::vector<std::string>(classes.begin(), classes.end());
            },
            .sokal_keep_free = sokal_keep_free};
}

// Each kind of place tells what helps a player choose it (#1262), on its
// entrance and on the floor inside alike, and nothing before its discovery.
void landmarks_tell_their_services()
{
    const auto catalog = load_shop_data(std::filesystem::path(OPENGOLD_SOURCE_DIR) / "data/shops");
    const por::GeoMap map;
    por::MapKnowledge visited, seen;
    const auto tell = [&](unsigned area, unsigned x, unsigned y, bool sokal_keep_free = false)
    {
        return minimap_landmarks(area, map, visited, seen, catalog.shops, catalog.temples,
                                 services(sokal_keep_free))[y * 16 + x];
    };
    seen.set();
    check(!tell(0, 9, 13) && !tell(0, 6, 1) && !tell(0, 11, 1) && !tell(0, 0, 4) && !tell(0, 5, 0),
          "Places the party has only seen from outside tell nothing");

    visited.set(5);
    const auto clerics = tell(0, 5, 0);
    check(clerics && clerics->name == "Clerics' Hall" &&
              clerics->classes_trained == std::vector<std::string>{"cleric", "druid"},
          "A visited hall tells the classes it trains");
    check(!tell(0, 8, 0), "A hall not yet visited tells nothing");

    visited.set();
    check(tell(0, 9, 13)->shop_type == "Arms & Armor" &&
              tell(0, 4, 13)->name == "The Wayfarer's Rest",
          "A shop tells its type, and an inn its name");
    check(tell(0, 11, 3)->name == "Temple of Tyr" && tell(0, 10, 4)->name == "Temple of Tyr" &&
              tell(0, 1, 2)->name == "Temple of Sune",
          "A temple has its own name at the door and inside");
    check(tell(0, 7, 0)->name == "Magic-Users' Hall" && tell(0, 8, 0)->name == "Fighters' Hall" &&
              tell(0, 9, 0)->name == "Thieves' Hall" &&
              tell(0, 9, 0)->classes_trained == std::vector<std::string>{"rogue", "bard", "monk"},
          "Each hall has its own classes");
    check(tell(0, 6, 1)->classes_trained.size() == 12 &&
              tell(0, 6, 0)->classes_trained == tell(0, 6, 1)->classes_trained &&
              tell(0, 8, 1)->classes_trained == tell(0, 6, 1)->classes_trained,
          "The shared entrance and lobby tell what all four halls train");
    check(tell(0, 0, 4)->destinations == std::vector<std::string>{"Slums"},
          "The gate leads to one place");
    check(tell(0, 11, 2)->destinations == std::vector<std::string>{"Sokal Keep"} &&
              tell(0, 11, 2, true)->destinations.size() == 4 &&
              tell(0, 12, 1, true)->destinations == tell(0, 11, 1, true)->destinations,
          "The docks tell the boats that leave now, on the pier too");
}

void landmarks_respect_discovery()
{
    const auto catalog = load_shop_data(std::filesystem::path(OPENGOLD_SOURCE_DIR) / "data/shops");
    por::GeoMap map;
    map.cells[5 * 16 + 3].event_raw = 0x88;
    por::MapKnowledge visited, seen;
    const auto cell = [](unsigned x, unsigned y)
    {
        return y * 16 + x;
    };
    const auto landmarks = [&](unsigned area)
    {
        return minimap_landmarks(area, map, visited, seen, catalog.shops, catalog.temples,
                                 services());
    };
    check(std::ranges::none_of(landmarks(0),
                               [](const auto &tile)
                               {
                                   return tile.has_value();
                               }),
          "An undiscovered map shows no names or categories");

    visited.set(cell(9, 13));
    visited.set(cell(8, 12));
    auto found = landmarks(0);
    const auto primary = found[cell(9, 13)];
    check(primary && primary->category == LandmarkCategory::shop &&
              primary->name == "Tessic Arms" && primary->proprietor == "Ilvaran Tessic",
          "The visited armory tile has its stable name and known proprietor");
    check(!found[cell(8, 13)] && !found[cell(8, 12)],
          "Discovering one entrance does not expose another entrance or tint a neighboring room");
    visited.set(cell(8, 13));
    found = landmarks(0);
    check(found[cell(8, 13)] == primary, "Two visited entrances to one shop use the same entry");

    seen.set(cell(9, 4));
    seen.set(cell(9, 5));
    check(!landmarks(0)[cell(9, 4)],
          "A room seen through its doorway does not disclose its service");
    visited.set(cell(8, 4));
    found = landmarks(0);
    const auto &temple_floor = found[cell(9, 4)];
    check(temple_floor && temple_floor->name == "Temple of Tyr" && !temple_floor->show_symbol &&
              !temple_floor->entrance,
          "The visited temple reveals a floor tile without a trigger or duplicated marker");
    check(!found[cell(10, 4)] && !found[cell(9, 5)],
          "Unknown temple tiles and the adjacent street are not highlighted");

    check(!landmarks(20)[cell(3, 5)], "A Slums fortune-teller does not appear before the visit");
    visited.set(cell(3, 5));
    const auto fortune = landmarks(20)[cell(3, 5)];
    check(fortune && fortune->name == "Fortune-teller",
          "Entering the fortune-teller's room discloses a Slums landmark");
    check(!landmarks(0)[cell(3, 5)], "The Slums discovery does not carry into New Phlan");

    seen.set(cell(1, 15));
    check(!landmarks(18)[cell(1, 15)],
          "Podol's hidden temple is absent from the key until its room is visited");
    visited.set(cell(1, 15));
    const auto temple = landmarks(18)[cell(1, 15)];
    check(temple && temple->name == "Hidden Temple of Ilmater" &&
              temple->category == LandmarkCategory::temple,
          "Entering Podol's hidden temple discloses the Temple category on that map");
    check(!landmarks(20)[cell(1, 15)], "The Podol landmark does not appear in the Slums");

    visited.set();
    found = landmarks(0);
    check(found[cell(11, 3)]->category == LandmarkCategory::temple &&
              found[cell(11, 3)]->name == "Temple of Tyr" &&
              found[cell(4, 4)]->category == LandmarkCategory::civic &&
              found[cell(6, 1)]->category == LandmarkCategory::training &&
              found[cell(0, 4)]->category == LandmarkCategory::travel,
          "Temple, civic, training and travel categories use their own tiles");
    check(found[cell(4, 12)]->category == LandmarkCategory::inn &&
              found[cell(4, 13)] == found[cell(4, 12)] &&
              found[cell(6, 12)]->name != found[cell(4, 12)]->name &&
              found[cell(15, 14)]->category == LandmarkCategory::tavern,
          "Taverns and inns have separate categories, with rooms grouped within each location");
    check(!landmarks(20)[cell(9, 13)],
          "Changing districts does not carry New Phlan landmarks into the new map");
    check(
        in_new_phlan_tavern(0, 10, 8) && in_new_phlan_tavern(0, 9, 8) &&
            !in_new_phlan_tavern(0, 4, 12) && !in_new_phlan_tavern(20, 10, 8),
        "The tavern view covers its whole room and excludes inns and matching coordinates in other districts");
}
} // namespace

int main()
{
    try
    {
        landmarks_respect_discovery();
        landmarks_tell_their_services();
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
