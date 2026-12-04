#include "archive_loader.h"
#include "content_fingerprint.h"

#include <chrono>

namespace opengold::por::detail
{
template <class Stamp, class Value, class Make>
std::shared_ptr<const Value>
ArchiveLoader::keep(Shelf<Stamp, Value> &shelf, const std::filesystem::path &path,
                    const Stamp &stamp, bool keepable, const Make &make)
{
    {
        const std::scoped_lock lock(mutex_);

        if (const auto found = shelf.find(path);
            found != shelf.end() && found->second.stamp == stamp)
        {
            return found->second.value;
        }
    }

    auto value = std::make_shared<const Value>(make());

    if (keepable)
    {
        const std::scoped_lock lock(mutex_);
        shelf.insert_or_assign(path, Kept<Stamp, Value>{stamp, value});
    }

    return value;
}

std::shared_ptr<const DaxDecodeResult> ArchiveLoader::dax(const std::filesystem::path &file,
                                                          const Reader &read)
{
    const auto bytes = read(file);
    const Contents contents{
        bytes.size(), fingerprint({reinterpret_cast<const char *>(bytes.data()), bytes.size()})};

    return keep(archives_, file, contents, true,
                [&]
                {
                    return decode_dax_archive(bytes);
                });
}

std::shared_ptr<const std::vector<std::filesystem::directory_entry>>
ArchiveLoader::entries(const std::filesystem::path &folder)
{
    // Adding, removing, or renaming an entry changes the folder's time.
    const ChangeTime changed = std::filesystem::last_write_time(folder);
    const bool settled = ChangeTime::clock::now() - changed > std::chrono::seconds(1);

    return keep(folders_, folder, changed, settled,
                [&]
                {
                    return std::vector<std::filesystem::directory_entry>(
                        std::filesystem::directory_iterator(folder),
                        std::filesystem::directory_iterator{});
                });
}

ArchiveLoader &archive_loader()
{
    static ArchiveLoader loader;
    return loader;
}

} // namespace opengold::por::detail
