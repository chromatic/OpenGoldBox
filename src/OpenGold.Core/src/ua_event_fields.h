#ifndef OPENGOLD_CORE_UA_EVENT_FIELDS_H
#define OPENGOLD_CORE_UA_EVENT_FIELDS_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "opengold/ua_session.h"

// The fields of an Unlimited Adventures event record and area header that
// more than one part of the session reads (ua_events.cpp, ua_services.cpp and
// ua_session.cpp).
namespace opengold::ua::detail
{

// The area header's entry points: eight of y, x, facing and a spare byte.
inline constexpr std::size_t header_spots = 0xE;

[[nodiscard]] inline unsigned word_at(const EventRecord &event, std::size_t at)
{
    return event[at] | event[at + 1] << 8;
}

[[nodiscard]] inline std::uint32_t long_at(const EventRecord &event, std::size_t at)
{
    return static_cast<std::uint32_t>(word_at(event, at)) | word_at(event, at + 2) << 16;
}

// A facing as the kit keeps it, 0 north and on clockwise by twos to 6 west.
[[nodiscard]] inline por::MapDirection kit_facing(unsigned facing)
{
    return por::MapDirection{(facing & 7) / 2 % 4};
}

// The options of a menu text: each starts at a ~ or ^ mark, the letter after
// it being its key.
[[nodiscard]] inline std::vector<std::string> menu_options(const std::string &menu)
{
    std::vector<std::string> options;
    for (const char character : menu)
    {
        if (character == '~' || character == '^')
        {
            options.emplace_back();
        }
        else if (!options.empty())
        {
            options.back() += character;
        }
    }

    for (auto &option : options)
    {
        const auto first = option.find_first_not_of(' ');
        const auto last = option.find_last_not_of(' ');
        option =
            first == std::string::npos ? std::string{} : option.substr(first, last - first + 1);
    }

    return options;
}

} // namespace opengold::ua::detail

#endif
