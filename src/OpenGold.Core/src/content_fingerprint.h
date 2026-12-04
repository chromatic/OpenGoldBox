#ifndef OPENGOLD_CONTENT_FINGERPRINT_H
#define OPENGOLD_CONTENT_FINGERPRINT_H

#include <cstdint>
#include <string_view>

namespace opengold::por::detail
{
// FNV-1a over a file's or a text's bytes. Saves record it, so it must not change.
[[nodiscard]] inline std::uint64_t fingerprint(std::string_view data)
{
    std::uint64_t n = 14695981039346656037ULL;

    for (unsigned char c : data)
    {
        n ^= c;
        n *= 1099511628211ULL;
    }

    return n;
}

} // namespace opengold::por::detail

#endif
