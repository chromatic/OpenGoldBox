#ifndef OPENGOLD_SRD5_CATALOG_H
#define OPENGOLD_SRD5_CATALOG_H
#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace opengold::srd5::detail
{
// The entry of a fixed catalog whose `field` is `value`, or null. The entry
// belongs to the catalog.
template <typename Entry, std::size_t Size>
[[nodiscard]] constexpr const Entry *find_entry(const std::array<Entry, Size> &catalog,
                                                std::string_view Entry::*field,
                                                std::string_view value)
{
    const auto found = std::ranges::find(catalog, value, field);
    return found == catalog.end() ? nullptr : &*found;
}
} // namespace opengold::srd5::detail
#endif
