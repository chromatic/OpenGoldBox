#include "archive_io.h"
#include "opengold/path_text.h"
#include "opengold/map_catalog.h"
#include "opengold/formats.h"
#include <algorithm>
#include <fstream>
#include <iterator>

namespace opengold::por
{
MapCatalog MapCatalog::load(const std::filesystem::path &directory)
{
    try
    {
        const auto archives = detail::numbered_archives<MapError>(directory, "GEO", "map archive");
        MapCatalog catalog;
        for (const auto &[name, path] : archives)
        {
            const auto decoded =
                detail::archive_loader().dax(path,
                                             [&name](const std::filesystem::path &file)
                                             {
                                                 return detail::read_archive_bytes<MapError>(
                                                     file, "Map archive too large: " + name,
                                                     "Cannot open " + name, "Cannot read " + name);
                                             });
            const auto &dax = *decoded;
            if (!dax)
            {
                throw MapError("Invalid DAX archive " + name);
            }
            for (const auto &record : dax.records)
            {
                auto map = decode_geo_map(record.bytes);
                if (!map)
                {
                    throw MapError("Truncated GEO map " + name + ":" + std::to_string(record.id));
                }
                catalog.maps_.emplace(MapId{name, record.id}, std::move(*map));
            }
        }
        if (catalog.maps_.empty())
        {
            throw MapError("No GEO maps found in " + path_text(directory));
        }
        return catalog;
    }
    catch (const std::filesystem::filesystem_error &e)
    {
        throw MapError(e.what());
    }
}

std::optional<std::reference_wrapper<const GeoMap>> MapCatalog::find(const MapId &id) const
{
    const auto it = maps_.find(id);
    if (it == maps_.end())
    {
        return std::nullopt;
    }
    return std::cref(it->second);
}
} // namespace opengold::por
