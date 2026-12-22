#ifndef OPENGOLD_CORE_CENSUS_ROWS_H
#define OPENGOLD_CORE_CENSUS_ROWS_H

#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "archive_io.h"
#include "opengold/game_census.h"
#include "opengold/path_text.h"

// Building one census row: the files of a kind and each piece put through its
// decoder (game_census.cpp and ua_census.cpp).
namespace opengold::census_detail
{

// A file of the game and the name the census gives it: upper case, as the
// original names it, with its folder where the game keeps its data in
// folders ("DISK2/PICA.TLB").
struct GameFile
{
    std::string name;
    std::filesystem::path path;
};

inline std::string extension(std::string_view name)
{
    const auto dot = name.rfind('.');
    return dot == std::string_view::npos ? std::string{} : std::string(name.substr(dot + 1));
}

inline std::vector<std::uint8_t> read_bytes(const std::filesystem::path &path)
{
    return por::detail::read_named_file(path, path_text(path));
}

inline void require(bool decoded, const char *why)
{
    if (!decoded)
    {
        throw std::runtime_error(why);
    }
}

class RowBuilder
{
  public:
    explicit RowBuilder(std::string kind)
    {
        row_.kind = std::move(kind);
    }

    void add_file(const std::string &name)
    {
        row_.files.push_back(name);
    }

    // Counts one piece: decoded when the check returns without throwing.
    void check(const std::string &where, const std::function<void()> &decode)
    {
        ++row_.pieces;
        try
        {
            decode();
            ++row_.decoded;
        }
        catch (const std::exception &error)
        {
            fail(where, error.what());
        }
    }

    void fail(const std::string &where, const std::string &why)
    {
        if (row_.first_failure.empty())
        {
            row_.first_failure = where + ": " + why;
        }
    }

    [[nodiscard]] CensusRow take() &&
    {
        return std::move(row_);
    }

  private:
    CensusRow row_;
};

} // namespace opengold::census_detail

#endif
