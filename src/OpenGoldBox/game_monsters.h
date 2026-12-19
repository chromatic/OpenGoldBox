#ifndef OPENGOLDBOX_GAME_MONSTERS_H
#define OPENGOLDBOX_GAME_MONSTERS_H

#include "game_resources.h"
#include "godot_path.h"
#include "opengold/monster_bundle.h"
#include "unloadable_art.h"
#include "wall_art_files.h"
#include <memory>
#include <vector>

// The Combat Sprite Catalog's export (#274): the creatures' names, gear and
// sizes from data/monsters. Decode again when the ordered art roots change.
// Each complete weapon set comes from a single pack.
inline std::shared_ptr<const opengold::por::MonsterBundle>
game_monsters(opengold::GoldBoxGame game = opengold::GoldBoxGame::pool_of_radiance)
{
    static std::vector<godot::String> loaded_from;
    static std::shared_ptr<const opengold::por::MonsterBundle> monsters;
    const auto art = settings::art_directories(game, "monsters");
    if (!monsters || loaded_from != art)
    {
        std::vector<std::filesystem::path> roots;
        for (const auto &folder : art)
        {
            roots.push_back(presentation::path_from_godot(folder));
        }
        auto loaded = opengold::por::load_monster_packs(
            presentation::path_from_godot(game_data_path("data/monsters")), roots, decode_wall_png);
        log_unloadable_art(loaded.problems);
        monsters = std::make_shared<const opengold::por::MonsterBundle>(std::move(loaded));
        loaded_from = art;
    }
    return monsters;
}

#endif
