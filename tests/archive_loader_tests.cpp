#include "archive_loader.h"
#include "test_support.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string_view>

using opengold::por::detail::ArchiveLoader;
using opengold::test::check;

namespace
{
// The loader keeps a folder's listing only once the folder has stayed unchanged
// for a while, so one written here is dated back to count as one that has.
void date_back(const std::filesystem::path &path, std::chrono::hours age)
{
    std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now() - age);
}

void write(const std::filesystem::path &file, std::string_view text)
{
    std::ofstream(file, std::ios::binary) << text;
}

void archives_are_decoded_again_only_when_their_contents_change(const std::filesystem::path &folder)
{
    ArchiveLoader loader;
    const auto read = [](const std::filesystem::path &path)
    {
        std::ifstream in(path, std::ios::binary);
        return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(in),
                                         std::istreambuf_iterator<char>{});
    };
    const auto file = folder / "PIC1.DAX";
    write(file, "first");

    const auto first = loader.dax(file, read);
    check(loader.dax(file, read) == first, "An unchanged file is decoded once");

    date_back(file, std::chrono::hours(2));
    check(loader.dax(file, read) == first, "A new time of change alone decodes nothing again");

    const auto written = std::filesystem::last_write_time(file);
    write(file, "other");
    std::filesystem::last_write_time(file, written);
    check(loader.dax(file, read) != first,
          "New contents are decoded, whatever the file's size and time say");
}

void folders_are_listed_again_when_they_change(const std::filesystem::path &folder)
{
    ArchiveLoader loader;
    const auto games = folder / "games";
    std::filesystem::create_directory(games);
    write(games / "ONE.DAX", "");
    date_back(games, std::chrono::hours(2));

    const auto first = loader.entries(games);
    check(first->size() == 1 && loader.entries(games) == first,
          "An unchanged folder is listed once");

    write(games / "TWO.DAX", "");
    date_back(games, std::chrono::hours(1));
    check(loader.entries(games)->size() == 2 && first->size() == 1,
          "A changed folder is listed again, and the old list stays as it was");
}

} // namespace

int main()
{
    const auto folder =
        std::filesystem::temp_directory_path() /
        ("opengold-archive-loader-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));

    try
    {
        std::filesystem::create_directories(folder);
        archives_are_decoded_again_only_when_their_contents_change(folder);
        folders_are_listed_again_when_they_change(folder);
        std::filesystem::remove_all(folder);
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        std::filesystem::remove_all(folder);
        return 1;
    }

    std::cout << "Archive loader tests passed.\n";
}
