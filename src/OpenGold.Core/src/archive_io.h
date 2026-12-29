#ifndef OPENGOLD_ARCHIVE_IO_H
#define OPENGOLD_ARCHIVE_IO_H

#include "archive_loader.h"

#include <algorithm>
#include <cstdint>
#include "opengold/path_text.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace opengold::por::detail
{
// DAX has at most 256 records of at most 65535 bytes each. Bound allocations.
inline constexpr std::uintmax_t archive_size_limit = 32 * 1024 * 1024;

inline std::string upper_ascii(std::string_view text)
{
    std::string value(text);
    for (auto &c : value)
    {
        if (c >= 'a' && c <= 'z')
        {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return value;
}

template <class Error>
std::vector<std::uint8_t>
read_archive_bytes(const std::filesystem::path &path, const std::string &too_large,
                   const std::string &cannot_open, const std::string &cannot_read)
{
    const auto size = std::filesystem::file_size(path);
    if (size > archive_size_limit)
    {
        throw Error(too_large);
    }
    std::ifstream input(path, std::ios::binary);
    if (!input)
    {
        throw Error(cannot_open);
    }
    // One read of the whole file: an iterator over the stream takes it a byte
    // at a time.
    std::vector<std::uint8_t> bytes(size);
    input.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(size));
    if (input.gcount() != static_cast<std::streamsize>(size) ||
        input.peek() != std::ifstream::traits_type::eof() || input.bad())
    {
        throw Error(cannot_read);
    }
    return bytes;
}

// A whole file, a failure to read it told by the name the caller knows it by.
inline std::vector<std::uint8_t> read_named_file(const std::filesystem::path &path,
                                                 const std::string &name)
{
    return read_archive_bytes<std::runtime_error>(path, name + " is too large",
                                                  "Cannot open " + name, "Cannot read " + name);
}

template <class Error>
std::filesystem::path find_archive(const std::filesystem::path &directory, std::string_view name,
                                   const std::string &ambiguous, const std::string &missing)
{
    std::optional<std::filesystem::path> match;
    const auto entries = archive_loader().entries(directory);

    for (const auto &file : *entries)
    {
        if (upper_ascii(path_text(file.path().filename())) != name || !file.is_regular_file())
        {
            continue;
        }
        if (match)
        {
            throw Error(ambiguous);
        }
        match = file.path();
    }
    if (!match)
    {
        throw Error(missing);
    }
    return *match;
}

// The folder's archives of a kind by name: `kind` and a number, as GEO1.DAX.
// `what` names one in the error for two of the same name.
template <class Error>
std::map<std::string, std::filesystem::path>
numbered_archives(const std::filesystem::path &directory, std::string_view kind,
                  const std::string &what)
{
    constexpr std::string_view suffix = ".DAX";
    std::map<std::string, std::filesystem::path> archives;
    for (const auto &entry : std::filesystem::directory_iterator(directory))
    {
        if (!entry.is_regular_file())
        {
            continue;
        }
        const auto name = upper_ascii(path_text(entry.path().filename()));
        if (!name.starts_with(kind) || !name.ends_with(suffix) ||
            name.size() < kind.size() + suffix.size())
        {
            continue;
        }
        const auto number =
            std::string_view(name).substr(kind.size(), name.size() - kind.size() - suffix.size());
        if (number.find_first_not_of("0123456789") != std::string_view::npos)
        {
            continue;
        }
        if (!archives.emplace(name, entry.path()).second)
        {
            throw Error("Ambiguous " + what + " " + name);
        }
    }
    return archives;
}

// A Pascal string of printable characters at `at`, which moves past it;
// nothing when the bytes there hold none.
inline std::optional<std::string> read_printable_line(std::span<const std::uint8_t> bytes,
                                                      std::size_t &at)
{
    const std::size_t length = bytes[at];
    if (length == 0 || at + 1 + length > bytes.size())
    {
        return std::nullopt;
    }
    const auto text = bytes.subspan(at + 1, length);
    if (!std::ranges::all_of(text,
                             [](std::uint8_t c)
                             {
                                 return c >= ' ' && c <= '~';
                             }))
    {
        return std::nullopt;
    }
    at += 1 + length;
    return std::string(text.begin(), text.end());
}
} // namespace opengold::por::detail
#endif
