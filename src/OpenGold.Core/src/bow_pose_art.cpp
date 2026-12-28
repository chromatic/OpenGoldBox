#include "opengold/bow_pose_art.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace opengold::por
{
namespace
{
constexpr std::size_t pose_size = 24;

// Each pose over the swordsman's: '=' keeps the pixel, '.' clears it and a
// hexadecimal digit is an EGA color (13 is the icons' black outline).
// clang-format off
constexpr std::array<std::string_view, pose_size> bow_ready{
    "========================",
    "========================",
    "........................",
    "......=.========.6......",
    "......=.========D.6.....",
    ".......========D...6....",
    "......F.=======D...6....",
    ".......F======D.....6...",
    ".....F6D.====D......6...",
    "......6D======......6...",
    "....=.========4444CC6C..",
    ".....D444CCBBBBBBBBBBFF.",
    "......DDD=======44.C6C..",
    ".........=======....6...",
    ".........=======....6...",
    ".........======D....6...",
    "........========...6....",
    "........=========..6....",
    "================D.6.....",
    "=================6......",
    "========================",
    "========================",
    "========================",
    "========================",
};

constexpr std::array<std::string_view, pose_size> bow_shot{
    "========================",
    "========================",
    "........................",
    "......=.========.6......",
    "......=.========.D6.....",
    ".......=========.D.6....",
    "......F.========.D.6....",
    ".......F======...D..6...",
    ".....F6D.====....D..6...",
    ".....CCD======...D..6...",
    "....DC4=======4444CC6C..",
    ".....D44========44CC6C..",
    "......DD=======..D..6...",
    ".........======..D..6...",
    ".........======..D..6...",
    ".........======..D..6...",
    "........========.D.6....",
    "........=========D.6....",
    "=================D6.....",
    "=================6......",
    "========================",
    "========================",
    "========================",
    "========================",
};
// clang-format on

[[nodiscard]] Image draw_over(const Image &base,
                              const std::array<std::string_view, pose_size> &drawing)
{
    std::vector<std::uint8_t> pixels(base.rgba.begin(), base.rgba.end());
    for (std::size_t y = 0; y < pose_size; ++y)
    {
        for (std::size_t x = 0; x < pose_size; ++x)
        {
            const char mark = drawing[y][x];
            if (mark == '=')
            {
                continue;
            }
            const auto pixel =
                pixels.begin() + static_cast<std::ptrdiff_t>((y * pose_size + x) * 4);
            std::fill_n(pixel, 4, std::uint8_t{0});
            if (mark == '.')
            {
                continue;
            }
            std::uint8_t color = 0;
            std::from_chars(&mark, &mark + 1, color, 16);
            std::ranges::copy(ega_rgb(color), pixel);
            pixel[3] = 255;
        }
    }
    auto pose = base;
    pose.rgba = std::move(pixels);
    return pose;
}
} // namespace

WeaponSetArt draw_goblin_bow(const Image &swordsman)
{
    if (!consistent(swordsman) || swordsman.width != pose_size || swordsman.height != pose_size)
    {
        throw std::invalid_argument("The bow poses are drawn over a 24 by 24 icon");
    }
    return {draw_over(swordsman, bow_ready), draw_over(swordsman, bow_shot), {}};
}

std::optional<WeaponSetArt> original_bow_art(const Image &ready)
{
    // The checksum of CPIC1.DAX's and CPIC2.DAX's icon 3: other games and disks
    // give that number to other creatures.
    constexpr std::uint32_t goblin_swordsman = 0xc7e9e117;
    if (ready.width != pose_size || ready.height != pose_size ||
        formats_checksum(ready.rgba) != goblin_swordsman)
    {
        return std::nullopt;
    }
    return draw_goblin_bow(ready);
}
} // namespace opengold::por
