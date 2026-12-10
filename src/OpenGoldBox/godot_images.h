#ifndef OPENGOLDBOX_GODOT_IMAGES_H
#define OPENGOLDBOX_GODOT_IMAGES_H

#include "opengold/character_art.h"
#include "opengold/formats.h"
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/image_texture.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <algorithm>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace presentation
{
// A decoded image kept by the checks, so a portrait is decoded once for the whole
// run and not once by every check that shows it. The folder is named by
// OPENGOLD_DECODED_IMAGE_CACHE, which only the test harness sets. A file is named
// for the SHA-256 of the image file it came from, so an edited image is never
// found under its old name.
namespace decoded_cache
{
constexpr std::uint64_t header_bytes = 20;

// A file's SHA-256, worked out once in a process: the engine reads it 1 KB at a
// time, and the same picture is loaded again by every screen that shows it. Not
// kept for a file that cannot be read, so it is tried again next time.
[[nodiscard]] inline godot::String file_sha256(const godot::String &path)
{
    static std::map<std::string, godot::String> hashes;
    const std::string key = path.utf8().get_data();
    if (const auto found = hashes.find(key); found != hashes.end())
    {
        return found->second;
    }
    const auto hash = godot::FileAccess::get_sha256(path);
    if (!hash.is_empty())
    {
        hashes.emplace(key, hash);
    }
    return hash;
}

[[nodiscard]] inline godot::Ref<godot::Image> read(const godot::String &cache_file)
{
    const auto file = godot::FileAccess::open(cache_file, godot::FileAccess::READ);
    if (file.is_null() || file->get_length() < header_bytes)
    {
        return {};
    }
    const auto width = static_cast<std::int32_t>(file->get_32());
    const auto height = static_cast<std::int32_t>(file->get_32());
    const auto format = static_cast<std::int32_t>(file->get_32());
    const auto size = file->get_64();
    if (width <= 0 || height <= 0 || size != file->get_length() - header_bytes)
    {
        return {};
    }
    return godot::Image::create_from_data(width, height, false,
                                          static_cast<godot::Image::Format>(format),
                                          file->get_buffer(size));
}

inline void write(const godot::String &cache_file, const godot::Ref<godot::Image> &image)
{
    // Tests run side by side: a half-written file is never named for its image.
    const auto temporary = cache_file + godot::String(".") +
                           godot::String::num_int64(godot::OS::get_singleton()->get_process_id()) +
                           godot::String(".tmp");
    const auto file = godot::FileAccess::open(temporary, godot::FileAccess::WRITE);
    if (file.is_null())
    {
        return;
    }
    const auto pixels = image->get_data();
    file->store_32(static_cast<std::uint32_t>(image->get_width()));
    file->store_32(static_cast<std::uint32_t>(image->get_height()));
    file->store_32(static_cast<std::uint32_t>(image->get_format()));
    file->store_64(static_cast<std::uint64_t>(pixels.size()));
    file->store_buffer(pixels);
    file->close();
    godot::DirAccess::rename_absolute(temporary, cache_file);
}
} // namespace decoded_cache

// Image::load_from_file, through the checks' decoded-image cache when there is one.
[[nodiscard]] inline godot::Ref<godot::Image> load_image(const godot::String &path)
{
    const auto folder =
        godot::OS::get_singleton()->get_environment("OPENGOLD_DECODED_IMAGE_CACHE").strip_edges();
    if (folder.is_empty())
    {
        return godot::Image::load_from_file(path);
    }
    const auto hash = decoded_cache::file_sha256(path);
    if (hash.is_empty())
    {
        return godot::Image::load_from_file(path);
    }
    const auto cache_file = folder.path_join(hash + godot::String(".image"));
    if (auto cached = decoded_cache::read(cache_file); cached.is_valid())
    {
        return cached;
    }
    auto image = godot::Image::load_from_file(path);
    if (image.is_valid())
    {
        godot::DirAccess::make_dir_recursive_absolute(folder);
        decoded_cache::write(cache_file, image);
    }
    return image;
}

// Keep the engine's RGBA image representation independent of Godot resources.
[[nodiscard]] inline godot::Ref<godot::Image> rgba_image(const opengold::Image &source)
{
    if (!opengold::consistent(source))
    {
        throw std::runtime_error("Image pixels do not match its size");
    }
    godot::PackedByteArray pixels;
    pixels.resize(source.rgba.size());
    std::copy(source.rgba.begin(), source.rgba.end(), pixels.ptrw());
    return godot::Image::create_from_data(source.width, source.height, false,
                                          godot::Image::FORMAT_RGBA8, pixels);
}

[[nodiscard]] inline godot::Ref<godot::ImageTexture> image_texture(const opengold::Image &source)
{
    return godot::ImageTexture::create_from_image(rgba_image(source));
}

// Newer race heads are packaged PNGs, not DAX records, fitted here to the size of
// a portrait panel.
[[nodiscard]] inline opengold::Image
decode_additional_portrait_head(const opengold::por::AdditionalPortraitHead &head,
                                const godot::String &path)
{
    godot::Ref<godot::Texture2D> texture = godot::ResourceLoader::get_singleton()->load(path);
    if (texture.is_null())
    {
        throw std::runtime_error("Missing portrait: " + std::string(head.filename) +
                                 ". Run build-opengoldbox.cmd and opengoldbox.exe.");
    }
    auto source = texture->get_image();
    if (source.is_null() || (source->is_compressed() && source->decompress() != godot::OK))
    {
        throw std::runtime_error("Cannot decode portrait: " + std::string(head.filename));
    }
    source->convert(godot::Image::FORMAT_RGBA8);
    const auto pixels = source->get_data();
    opengold::Image decoded;
    decoded.width = static_cast<uint16_t>(source->get_width());
    decoded.height = static_cast<uint16_t>(source->get_height());
    decoded.rgba = std::vector<std::uint8_t>(pixels.ptr(), pixels.ptr() + pixels.size());
    return opengold::por::prepare_portrait_head(decoded, head.id);
}

// The checks keep each fitted panel (88 by 40) in their decoded-image cache, named
// for the packaged picture's SHA-256 and the head, so the large picture is decoded
// once for the whole run and not once by every check that makes a character.
[[nodiscard]] inline opengold::Image
read_additional_portrait_head(const opengold::por::AdditionalPortraitHead &head)
{
    const auto path =
        godot::String::utf8(("res://bin/portraits/" + std::string(head.filename)).c_str());
    const auto folder =
        godot::OS::get_singleton()->get_environment("OPENGOLD_DECODED_IMAGE_CACHE").strip_edges();
    const auto hash = folder.is_empty() ? godot::String() : decoded_cache::file_sha256(path);
    if (hash.is_empty())
    {
        return decode_additional_portrait_head(head, path);
    }
    const auto cache_file =
        folder.path_join(hash + godot::String("-head") + godot::String::num_uint64(head.id) +
                         godot::String(".image"));
    if (const auto cached = decoded_cache::read(cache_file);
        cached.is_valid() && cached->get_format() == godot::Image::FORMAT_RGBA8)
    {
        const auto pixels = cached->get_data();
        opengold::Image panel;
        panel.width = static_cast<std::uint16_t>(cached->get_width());
        panel.height = static_cast<std::uint16_t>(cached->get_height());
        panel.rgba = std::vector<std::uint8_t>(pixels.ptr(), pixels.ptr() + pixels.size());
        if (opengold::consistent(panel))
        {
            return panel;
        }
    }
    auto panel = decode_additional_portrait_head(head, path);
    godot::DirAccess::make_dir_recursive_absolute(folder);
    decoded_cache::write(cache_file, rgba_image(panel));
    return panel;
}

// Each head's panel by its ID. The source pictures are large and a game screen
// composes portraits from art it loads in more than one place, so they are read
// and fitted once in a process. A failure is thrown and tried again next time.
[[nodiscard]] inline const std::vector<std::pair<unsigned, opengold::Image>> &
additional_portrait_panels()
{
    static const auto panels = []
    {
        std::vector<std::pair<unsigned, opengold::Image>> read;
        for (const auto &head : opengold::por::additional_portrait_heads())
        {
            read.emplace_back(head.id, read_additional_portrait_head(head));
        }
        return read;
    }();
    return panels;
}

// Art loaded from the game files needs the packaged heads before it can compose
// those characters' portraits.
inline void load_additional_portrait_heads(opengold::por::CharacterArt &art)
{
    for (const auto &[id, panel] : additional_portrait_panels())
    {
        art.add_portrait_head(id, panel);
    }
}
} // namespace presentation
#endif
