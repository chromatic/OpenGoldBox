#ifndef OPENGOLDBOX_CHARACTER_SHEET_TEXT_H
#define OPENGOLDBOX_CHARACTER_SHEET_TEXT_H
#include "opengold/campaign_party.h"
#include <godot_cpp/variant/string.hpp>
#include <array>
#include <string>

namespace settings
{
class Settings;
} // namespace settings

// A character sheet as BBCode. Shared by the creation view, the party panel,
// the character pool and the town's member sheet, so none of them needs
// another's class to show one (Effective C++ Item 31). The settings name the
// game whose files a Buck Rogers character's sheet reads.
namespace presentation
{
// Equipped weapon and armor for a roster card, with in-combat changes if
// present. The armor's name leaves out the word a card has no room for.
struct PartyGear
{
    godot::String weapons, armor;
};

[[nodiscard]] PartyGear party_gear(const opengold::CampaignParty &party,
                                   const opengold::PartyMember &member,
                                   const opengold::rules::CombatantView *combatant = nullptr);

// The three named phases beneath a Krynn view or on a character sheet.
[[nodiscard]] std::string krynn_moons_text(const std::array<int, 3> &phases);
// A created character on its own, with the Armor Class and speed `rules`,
// the rules of the game it is made for, give it with nothing readied.
[[nodiscard]] godot::String sheet_text(const settings::Settings &settings,
                                       const opengold::rules::RulesModule &rules,
                                       const opengold::Character &character);
// A party member, with what the party adds: current HP, gold, XP, AC, where
// each item is held and whether the member is ready to level up.
[[nodiscard]] godot::String sheet_text(const settings::Settings &settings,
                                       const opengold::CampaignParty &party,
                                       const opengold::PartyMember &member);

// The roster already supplies the member's identity and its inventory modal.
[[nodiscard]] godot::String roster_sheet_text(const settings::Settings &settings,
                                              const opengold::CampaignParty &party,
                                              const opengold::PartyMember &member);

// A party member's sheet in the town's two parts: the name, hit points and
// attributes beside the portrait, then the rest of the sheet below it. In a
// fight, `combatant` is the member there: its state and effects are the fight's.
struct SheetSections
{
    godot::String beside_portrait;
    godot::String below_portrait;
};

[[nodiscard]] SheetSections
sheet_sections(const settings::Settings &settings, const opengold::CampaignParty &party,
               const opengold::PartyMember &member, bool show_inventory = true,
               const opengold::rules::CombatantView *combatant = nullptr);
} // namespace presentation
#endif
