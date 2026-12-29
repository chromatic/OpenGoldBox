#include "opengold/map_catalog.h"
#include "opengold/dungeon_battlefield.h"
#include "opengold/encounter_formation.h"
#include "opengold/overland.h"
#include "opengold/por_sound.h"
#include "opengold/start_executable.h"
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <utility>

namespace
{
void print_cells(const std::vector<std::optional<opengold::rules::Cell>> &cells)
{
    std::cout << '[';
    for (std::size_t n = 0; n < cells.size(); ++n)
    {
        std::cout << (n ? "," : "");
        if (cells[n])
        {
            std::cout << '[' << cells[n]->x << ',' << cells[n]->y << ']';
        }
        else
        {
            std::cout << "null";
        }
    }
    std::cout << ']';
}

// The numbers of `values` with commas between, each as `shown` gives it.
template <typename Values, typename Shown> void print_list(const Values &values, const Shown &shown)
{
    for (std::size_t n = 0; n < values.size(); ++n)
    {
        std::cout << (n ? "," : "") << shown(values[n]);
    }
}

unsigned number(std::string_view text)
{
    unsigned n{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), n);
    if (error != std::errc{} || end != text.data() + text.size())
    {
        throw std::runtime_error("Expected unsigned integer");
    }
    return n;
}

// ENEMIES: a count, or a count and each one's footprint, as "3:1x2" for
// three creatures filling two squares one above the other (FOOT-1).
std::vector<opengold::rules::Footprint> enemy_footprints(std::string_view text)
{
    const auto colon = text.find(':');
    opengold::rules::Footprint footprint;
    if (colon != std::string_view::npos)
    {
        const auto size = text.substr(colon + 1);
        const auto by = size.find('x');
        if (by == std::string_view::npos)
        {
            throw std::runtime_error("Expected a footprint as WIDTHxHEIGHT");
        }
        footprint = {static_cast<int>(number(size.substr(0, by))),
                     static_cast<int>(number(size.substr(by + 1)))};
    }
    return std::vector<opengold::rules::Footprint>(number(text.substr(0, colon)), footprint);
}

std::vector<std::uint8_t> read_file(const std::filesystem::path &path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("Cannot read " + path.string());
    }
    return {std::istreambuf_iterator<char>(in), {}};
}

// The game directory's START.EXE, whatever the case of its name.
std::filesystem::path start_exe(const std::filesystem::path &directory)
{
    if (auto start = opengold::format::find_start_executable(directory))
    {
        return *start;
    }
    throw std::runtime_error("START.EXE not found");
}

opengold::por::OverlandWorld overland_world(const std::filesystem::path &directory)
{
    auto world = opengold::por::read_overland_world(
        opengold::por::unpack_sound_executable(read_file(start_exe(directory))));
    if (!world)
    {
        throw std::runtime_error("START.EXE has no wilderness");
    }
    return *std::move(world);
}

// Prints where a fight's two sides start, from the arguments FACING DISTANCE
// PARTY ENEMIES.
int print_formation(const opengold::por::DungeonBattlefield &field, char **arguments)
{
    const auto facing = number(arguments[0]);
    if (facing > 3)
    {
        throw std::runtime_error("Facing exceeds 3");
    }
    const auto starts = opengold::por::encounter_formation(
        field, static_cast<opengold::por::MapDirection>(facing), number(arguments[1]),
        number(arguments[2]), enemy_footprints(arguments[3]));
    std::cout << "{\"party\":";
    print_cells(starts.party);
    std::cout << ",\"enemies\":";
    print_cells(starts.enemies);
    std::cout << "}\n";
    return std::cout ? 0 : 1;
}

// Where a wilderness fight's two sides start on a field of the original's
// combat tiles (50 by 25 bytes, row by row, as read from the running game),
// every square side open, as OpenGoldBox places them.
int wild_formation(const std::filesystem::path &directory, char **argv)
{
    const auto world = overland_world(directory);
    const auto grid = read_file(argv[3]);
    constexpr int columns = 50, rows = 25;
    if (grid.size() != static_cast<std::size_t>(columns * rows))
    {
        throw std::runtime_error("A field has 50 by 25 tiles");
    }
    opengold::rules::Battlefield geometry{columns, rows,
                                          std::vector<opengold::rules::Terrain>(grid.size()),
                                          std::vector<bool>(grid.size(), true)};
    opengold::por::DungeonBattlefield field{std::move(geometry),
                                            std::vector<std::uint8_t>(grid.size())};
    for (std::size_t n = 0; n < grid.size(); ++n)
    {
        const auto &tile = world.combat_tiles.at(grid[n]);
        field.tiles[n] = tile.frame;
        field.geometry.terrain[n] =
            tile.cost == 255 ? opengold::rules::Terrain::obstacle : opengold::rules::Terrain::open;
    }
    return print_formation(field, argv + 4);
}

// The field OpenGoldBox grows for a wilderness fight on overland tile `TILE`
// with the original's dice: the numbers in DICE_FILE, one per line, from the
// START-th (counting from 0). It prints each square's art frame and whether it
// blocks, row by row, and the sides of every die it asked for, for comparing
// with the original's field (dev_tools/dos_probe/experiments).
int wild_field(const std::filesystem::path &directory, char **argv)
{
    const auto world = overland_world(directory);
    const auto tile = number(argv[3]);
    if (tile > 255)
    {
        throw std::runtime_error("A tile is 0 to 255");
    }
    std::vector<int> dice;
    std::ifstream in(argv[4]);
    for (int die; in >> die;)
    {
        dice.push_back(die);
    }
    std::size_t next = number(argv[5]);
    std::vector<int> sides;
    // Each call is one call of the original's dice routine: COUNT dice of
    // SIDES, summed.
    const auto roll = [&](int count, int asked)
    {
        sides.push_back(asked);
        if (next >= dice.size())
        {
            throw std::runtime_error("The original's dice ran out");
        }
        // A number no such roll gives means the two have parted.
        if (dice[next] < count || dice[next] > count * asked)
        {
            std::string last;
            for (std::size_t n = sides.size() > 25 ? sides.size() - 25 : 0; n < sides.size(); ++n)
            {
                last += " d" + std::to_string(sides[n]);
            }
            throw std::runtime_error("Die " + std::to_string(next) + " is " +
                                     std::to_string(dice[next]) + ", but " + std::to_string(count) +
                                     "d" + std::to_string(asked) + " was rolled; the last were" +
                                     last);
        }
        return dice[next++];
    };
    const auto field =
        opengold::por::wilderness_battlefield(world, static_cast<std::uint8_t>(tile), roll);
    std::cout << "{\"frames\":[";
    print_list(field.tiles,
               [&](auto value)
               {
                   return int(value);
               });
    std::cout << "],\"blocked\":[";
    print_list(field.geometry.terrain,
               [&](auto value)
               {
                   return (value == opengold::rules::Terrain::obstacle ? 1 : 0);
               });
    std::cout << "],\"sides\":[";
    print_list(sides,
               [&](auto value)
               {
                   return value;
               });
    std::cout << "]}\n";
    return std::cout ? 0 : 1;
}

// The art frame and whether it blocks of each square of a field of the
// original's combat tiles (50 by 25 bytes, as read from the running game).
int wild_frames(const std::filesystem::path &directory, char **argv)
{
    const auto world = overland_world(directory);
    const auto grid = read_file(argv[3]);
    std::cout << "{\"frames\":[";
    print_list(grid,
               [&](auto value)
               {
                   return int(world.combat_tiles.at(value).frame);
               });
    std::cout << "],\"blocked\":[";
    print_list(grid,
               [&](auto value)
               {
                   return (world.combat_tiles.at(value).cost == 255 ? 1 : 0);
               });
    std::cout << "]}\n";
    return std::cout ? 0 : 1;
}

// The overland tile under world square (X, Y).
int wild_tile(const std::filesystem::path &directory, char **argv)
{
    const auto world = overland_world(directory);
    std::cout << int(world.at(number(argv[3]), number(argv[4]))) << '\n';
    return std::cout ? 0 : 1;
}
} // namespace

int main(int argc, char **argv)
{
    const bool formation = argc == 11 && std::string_view(argv[2]) == "--formation";
    const bool wild = argc == 8 && std::string_view(argv[2]) == "--wild-formation";
    const bool wild_dice = argc == 6 && std::string_view(argv[2]) == "--wild-field";
    const bool wild_art = argc == 4 && std::string_view(argv[2]) == "--wild-frames";
    const bool wild_square = argc == 5 && std::string_view(argv[2]) == "--wild-tile";
    if (argc != 2 && argc != 7 && !formation && !wild && !wild_dice && !wild_art && !wild_square)
    {
        std::cerr << "Usage: opengold_maps GAME_DIRECTORY [--battlefield GEO_ARCHIVE RECORD X Y]\n"
                     "       opengold_maps GAME_DIRECTORY --formation GEO_ARCHIVE RECORD X Y "
                     "FACING DISTANCE PARTY ENEMIES\n"
                     "       opengold_maps GAME_DIRECTORY --wild-formation FIELD_FILE FACING "
                     "DISTANCE PARTY ENEMIES\n"
                     "       opengold_maps GAME_DIRECTORY --wild-field TILE DICE_FILE START\n"
                     "       opengold_maps GAME_DIRECTORY --wild-frames FIELD_FILE\n"
                     "       opengold_maps GAME_DIRECTORY --wild-tile X Y\n"
                     "FACING is 0 (north) to 3 (west); --formation prints where a fight's "
                     "two sides start (PLACE-1); --wild-formation does it on a wilderness "
                     "field of 50 by 25 combat tiles. ENEMIES is a count, or COUNT:WxH for "
                     "creatures filling W by H squares.\n";
        return 2;
    }
    try
    {
        if (wild)
        {
            return wild_formation(argv[1], argv);
        }
        if (wild_dice)
        {
            return wild_field(argv[1], argv);
        }
        if (wild_art)
        {
            return wild_frames(argv[1], argv);
        }
        if (wild_square)
        {
            return wild_tile(argv[1], argv);
        }
        const auto catalog = opengold::por::MapCatalog::load(argv[1]);
        if (argc == 7 || formation)
        {
            if (!formation && std::string_view(argv[2]) != "--battlefield")
            {
                throw std::runtime_error("Unknown map command");
            }
            const auto record = number(argv[4]);
            if (record > 255)
            {
                throw std::runtime_error("Map record exceeds 255");
            }
            const auto map = catalog.find({argv[3], static_cast<std::uint8_t>(record)});
            if (!map)
            {
                throw std::runtime_error("Map not found");
            }
            const auto field =
                opengold::por::dungeon_battlefield(map->get(), number(argv[5]), number(argv[6]));
            if (formation)
            {
                return print_formation(field, argv + 7);
            }
            std::cout << "{\"width\":50,\"height\":25,\"tiles\":[";
            print_list(field.tiles,
                       [](auto value)
                       {
                           return static_cast<unsigned>(value);
                       });
            std::cout << "],\"terrain\":[";
            print_list(field.geometry.terrain,
                       [](auto value)
                       {
                           return static_cast<unsigned>(value);
                       });
            std::cout << "]}\n";
            return std::cout ? 0 : 1;
        }
        std::cout << "{\"version\":1,\"maps\":[";
        bool first = true;
        for (const auto &[id, map] : catalog.all())
        {
            if (!first)
            {
                std::cout << ',';
            }
            first = false;
            // Archive names are restricted to GEO + digits + .DAX by the loader.
            std::cout << "{\"archive\":\"" << id.archive
                      << "\",\"id\":" << static_cast<unsigned>(id.record)
                      << ",\"bytes\":" << map.raw.size() << ",\"cells\":[";
            for (std::size_t i = 0; i < map.cells.size(); ++i)
            {
                if (i)
                {
                    std::cout << ',';
                }
                const auto &c = map.cells[i];
                std::cout << "{\"walls\":[";
                print_list(c.walls,
                           [](auto value)
                           {
                               return static_cast<unsigned>(value);
                           });
                std::cout << "],\"doors\":[";
                print_list(c.doors,
                           [](auto value)
                           {
                               return static_cast<unsigned>(value);
                           });
                std::cout << "],\"event\":" << static_cast<unsigned>(c.event_raw) << '}';
            }
            std::cout << "]}";
        }
        std::cout << "]}\n";
        return std::cout ? 0 : 1;
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
