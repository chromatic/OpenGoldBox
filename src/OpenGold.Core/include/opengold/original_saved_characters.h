#ifndef OPENGOLD_ORIGINAL_SAVED_CHARACTERS_H
#define OPENGOLD_ORIGINAL_SAVED_CHARACTERS_H

#include "opengold/campaign_party.h"
#include "opengold/character_art.h"
#include "opengold/creature_catalog.h"
#include "opengold/gold_box_game.h"

#include <filesystem>
#include <optional>
#include <vector>

// The characters the original games saved, which Curse's Add Character
// brings in (its LoadCharlist and LoadChar; docs/games/curse.md, Characters
// from the original games).
namespace opengold
{

// A player character an original game saved: alone, as NAME.CHA (Pool of
// Radiance) or NAME.GUY (Curse), or as a member of a saved game, A to J, as
// CHRDATA1.SAV to CHRDATJ8.SAV; its items beside it in the same name's .ITM
// (Pool of Radiance) or .SWG (Curse), and its effects in .SPC or .FX.
struct OriginalSavedCharacter
{
    std::filesystem::path record_file;
    // The saved game's letter for a saved game's member; none for a
    // character saved alone.
    std::optional<char> saved_game;
    // Its record, its items named as its game names them, and its effects.
    por::Creature creature;
    // Its portrait and combat icon as its record has them.
    por::CharacterAppearance appearance;
};

// Where an original game keeps its saves in its folder: SAVE, as each
// game's installer sets it in its CFG file. Empty when there is no such
// game folder.
[[nodiscard]] std::filesystem::path original_save_folder(const std::filesystem::path &game_folder);

// The player characters `game` saved in `save_folder`, as the original lists
// them: each record file of its game's record size whose record is no NPC's;
// those saved alone first, then the saved games' members, each by file name.
// Their items are named from `game_folder`. Throws when a listed
// character's items or effects, or the game folder's items, cannot be read.
[[nodiscard]] std::vector<OriginalSavedCharacter>
read_original_saved_characters(const std::filesystem::path &save_folder,
                               const std::filesystem::path &game_folder, GoldBoxGame game);

// Adds the character to `party`, whose rules are its game's original rules,
// as the original loads it into its party: its record whole, with its
// experience, its items, readied as they were, and its money into the
// party's purse. Its effects stay behind: the rules give a character the
// powers of its race and class. Throws, adding no one, when the six PC
// positions are taken.
MemberId add_original_saved_character(CampaignParty &party, const OriginalSavedCharacter &saved);

} // namespace opengold

#endif
