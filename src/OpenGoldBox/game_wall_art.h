#ifndef OPENGOLDBOX_GAME_WALL_ART_H
#define OPENGOLDBOX_GAME_WALL_ART_H

#include "game_resources.h"
#include "unloadable_art.h"
#include "wall_art_files.h"
#include <utility>
#include <vector>

// Merge whole, validated perspective sets. The first pack wins on duplicate keys.
inline const opengold::por::WallArtReplacements &game_wall_art(opengold::GoldBoxGame game)
{
    static std::vector<godot::String> loaded_from;
    static opengold::por::WallArtReplacements art;
    const auto folders = settings::art_directories(game, "walls");
    if (loaded_from != folders)
    {
        opengold::por::WallArtReplacements next;
        for (const auto &folder : folders)
        {
            auto pack = load_wall_art_files(folder);
            log_unloadable_art(pack.problems);
            next.sets.merge(pack.sets);
        }
        art = std::move(next);
        loaded_from = folders;
    }
    return art;
}

#endif
