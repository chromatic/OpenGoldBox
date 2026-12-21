#ifndef OPENGOLDBOX_GAME_WALL_ART_H
#define OPENGOLDBOX_GAME_WALL_ART_H

#include "game_resources.h"
#include "opengold/diagnostic_log.h"
#include "wall_art_files.h"
#include <filesystem>
#include <vector>

// Try whole perspective sets in pack priority order on first use.
inline const opengold::por::WallArtReplacements &game_wall_art(opengold::GoldBoxGame game)
{
    static std::vector<godot::String> loaded_from;
    static opengold::por::WallArtReplacements art;
    const auto folders = settings::art_directories(game, "walls");
    if (loaded_from != folders)
    {
        std::vector<std::filesystem::path> roots;
        for (const auto &folder : folders)
        {
            roots.push_back(presentation::path_from_godot(folder));
        }
        const auto report = [](const std::string &problem)
        {
            opengold::log_diagnostic(opengold::LogPriority::warning, "art", problem);
        };
        art = opengold::por::load_wall_art_packs(roots, decode_wall_png, report);
        for (const auto &problem : art.problems)
        {
            report(problem);
        }
        loaded_from = folders;
    }
    return art;
}

#endif
