#pragma once

#include <charconv>
#include <string>
#include <string_view>
#include <type_traits>

// Writes the space-separated records vitals() and the checkpoint keep. A
// string and std::to_chars stand in for an ostringstream here because a fight
// writes one record per creature after every command.
namespace opengold::srd5::detail
{
template <typename Integer>
void append_number(std::string &out, Integer value)
{
    static_assert(std::is_integral_v<Integer>);
    if constexpr (std::is_same_v<Integer, bool>)
    {
        out += value ? '1' : '0';
        return;
    }
    char digits[24];
    if constexpr (!std::is_same_v<Integer, bool>)
    {
        const auto end = std::to_chars(digits, digits + sizeof digits, value).ptr;
        out.append(digits, end);
    }
}

// The text std::quoted writes: the quotes around it, a backslash before any
// quote or backslash inside it.
inline void append_quoted(std::string &out, std::string_view text)
{
    out += '"';
    for (const char c : text)
    {
        if (c == '"' || c == '\\')
        {
            out += '\\';
        }
        out += c;
    }
    out += '"';
}
} // namespace opengold::srd5::detail
