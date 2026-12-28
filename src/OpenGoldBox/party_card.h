#ifndef OPENGOLDBOX_PARTY_CARD_H
#define OPENGOLDBOX_PARTY_CARD_H
#include "opengold/campaign_party.h"
#include "opengold/rules.h"
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/variant/dictionary.hpp>

namespace presentation
{
// What a member's card shows (party_member_row.gd), the same while exploring
// and in a fight: the name, Armor Class, hit points, race and classes, the
// weapon and armor in use, and the texts of its two tooltips. In a fight the
// combatant's live numbers replace the member's. The screens add only what
// they alone know: who is selected, leads or acts.
[[nodiscard]] godot::Dictionary
party_card(const opengold::CampaignParty &party, opengold::MemberId id,
           const godot::Ref<godot::Texture2D> &portrait,
           const opengold::rules::CombatantView *combatant = nullptr);
} // namespace presentation
#endif
