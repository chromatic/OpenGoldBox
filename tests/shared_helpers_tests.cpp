// The helpers that several games, rules and screens share, each with the cases
// their callers differ in.
#include "archive_io.h"
#include "combat_geometry.h"
#include "json_checks.h"
#include "opengold/dice.h"
#include "opengold/formats.h"
#include "test_support.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace opengold;
using rules::Cell;
using rules::Terrain;
using test::check;
using test::throws;

namespace
{
void check_dice()
{
    auto together = RandomState{7};
    auto apart = RandomState{7};
    int sum = 0;
    for (int die = 0; die < 5; ++die)
    {
        sum += roll_die(apart, 8);
    }
    check(roll_dice(together, 5, 8) == sum, "Several dice are single dice in turn");
    check(roll_die(together, 100) == roll_die(apart, 100), "They leave the same dice to roll");
    check(roll_dice(together, 0, 8) == 0 && roll_die(together, 100) == roll_die(apart, 100),
          "No dice roll nothing");
}

void check_palettes()
{
    static constexpr std::array<std::uint8_t, 3> black{0, 0, 0}, bright_magenta{255, 85, 255};
    check(ega_rgb(13) == black && ega_picture_rgb(13) == bright_magenta,
          "Color 13 is see-through in a sprite and drawn in a picture");
    for (std::uint8_t color = 0; color < 16; ++color)
    {
        check(color == 13 || ega_rgb(color) == ega_picture_rgb(color),
              "Sprites and pictures share every other color");
    }
}

// A field drawn as rows of text, '#' an obstacle.
rules::Battlefield field(const std::vector<std::string> &rows)
{
    rules::Battlefield board;
    board.width = static_cast<int>(rows.front().size());
    board.height = static_cast<int>(rows.size());
    for (const auto &row : rows)
    {
        for (const char square : row)
        {
            board.terrain.push_back(square == '#' ? Terrain::obstacle : Terrain::open);
        }
    }
    return board;
}

void check_reach()
{
    const auto board = field({"..#.", ".#..", "...."});
    check(!combat_geometry::steps_between(board, {0, 1}, {1, 2}) &&
              !combat_geometry::steps_between(board, {1, 0}, {2, 1}),
          "No diagonal step cuts an obstacle's corner");
    check(combat_geometry::steps_between(board, {2, 2}, {3, 1}) &&
              !combat_geometry::steps_between(board, {0, 0}, {0, 2}),
          "A step goes one square, straight or diagonal");
    const auto reach = combat_geometry::reach_from(board, {{1, 0}});
    const auto steps = [&](Cell cell)
    {
        return reach.steps[static_cast<std::size_t>(cell.y * board.width + cell.x)];
    };
    check(steps({1, 0}) == 0 && steps({0, 1}) == 2 && steps({1, 2}) == 4 && steps({3, 1}) == 6,
          "Each square's steps go around the obstacles");
    check(steps({2, 0}) == combat_geometry::Reach::unreached && reach.squares.size() == 10 &&
              reach.squares.front() == Cell{1, 0},
          "The open squares come nearest first, without the obstacles");
    std::vector<bool> blocked(board.terrain.size());
    blocked[static_cast<std::size_t>(2 * board.width)] = true;
    check(combat_geometry::reach_from(board, {{1, 0}}, blocked).squares.size() == 3,
          "A blocked square closes the only way");
}

void check_archives()
{
    const std::array<std::uint8_t, 8> bytes{3, 'A', 'n', 'd', 2, 'o', 7, 9};
    std::size_t at = 0;
    check(por::detail::read_printable_line(bytes, at) == "And" && at == 4,
          "A line is read and passed");
    check(!por::detail::read_printable_line(bytes, at) && at == 4, "Unprintable bytes are no line");
    at = 7;
    check(!por::detail::read_printable_line(bytes, at), "A line past the end is none");

    const auto folder = std::filesystem::temp_directory_path() / "opengold-shared-helpers-test";
    std::filesystem::remove_all(folder);
    std::filesystem::create_directories(folder);
    for (const char *name : {"geo2.dax", "GEO10.DAX", "GEOX.DAX", "ECL2.DAX", "GEO3.TXT"})
    {
        std::ofstream(folder / name) << 'x';
    }
    const auto archives =
        por::detail::numbered_archives<std::runtime_error>(folder, "GEO", "map archive");
    check(archives.size() == 2 && archives.contains("GEO2.DAX") && archives.contains("GEO10.DAX"),
          "Archives are found by kind and number, whatever the case of their names");
    std::filesystem::remove_all(folder);
}

void check_json()
{
    const auto entry = detail::parse_json(
        R"({"format": "one", "count": 3, "half": 1.5, "name": "", "inner": {"a": 1}})");
    const detail::JsonChecks checks("file.json");
    check(checks.whole_member(entry, "count", "entry", 0, 3) == 3 &&
              checks.optional_count(entry, "count", "entry", 0, 3) == 3U &&
              !checks.optional_count(entry, "absent", "entry", 0, 3) &&
              checks.object(entry, "inner", "entry").find("a"),
          "Members are read by kind");
    check(throws<std::runtime_error>(
              [&]
              {
                  (void)checks.whole_member(entry, "count", "entry", 0, 2);
              }) &&
              throws<std::runtime_error>(
                  [&]
                  {
                      (void)checks.whole_member(entry, "half", "entry", 0, 2);
                  }) &&
              throws<std::runtime_error>(
                  [&]
                  {
                      (void)checks.text(entry, "name", "entry");
                  }) &&
              throws<std::runtime_error>(
                  [&]
                  {
                      checks.expect_format(entry, "two");
                  }),
          "A number out of range, a fraction, an empty text and another format are refused");
    try
    {
        checks.reject("entry", "is wrong");
    }
    catch (const std::runtime_error &error)
    {
        check(std::string(error.what()) == "file.json: entry: is wrong",
              "An error names the file, the entry and the problem");
    }
}
} // namespace

int main()
{
    try
    {
        check_dice();
        check_palettes();
        check_reach();
        check_archives();
        check_json();
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "Shared helpers passed\n";
    return 0;
}
