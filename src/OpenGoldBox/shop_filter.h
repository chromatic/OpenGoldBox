#ifndef OPENGOLDBOX_SHOP_FILTER_H
#define OPENGOLDBOX_SHOP_FILTER_H
#include "localization.h"
#include "opengold/campaign_party.h"
#include <array>

namespace presentation
{
inline constexpr std::array shop_filters{N_("All Armor"), N_("All Weapons"),  N_("Other"),
                                         N_("All"),       N_("Usable Armor"), N_("Usable Weapons")};
inline constexpr std::int64_t all_items_filter = 3;
inline constexpr std::int64_t usable_armor_filter = 4, usable_weapons_filter = 5;

inline bool filters_by_shopper(std::int64_t filter)
{
    return filter == usable_armor_filter || filter == usable_weapons_filter;
}

inline bool shop_filter_matches(const opengold::CampaignParty &party, opengold::MemberId recipient,
                                std::int64_t filter, const opengold::por::Equipment &item)
{
    if (filter == all_items_filter)
    {
        return true;
    }
    using opengold::rules::EquipmentSlot;
    const auto slot = party.equipment_slot(item);
    const bool armor = slot == EquipmentSlot::armor || slot == EquipmentSlot::shield;
    const bool weapon = slot == EquipmentSlot::weapon;
    if (filters_by_shopper(filter))
    {
        const bool matches = filter == usable_armor_filter ? armor : weapon;
        return matches && recipient && party.can_use(recipient, item);
    }
    return filter == 0 ? armor : filter == 1 ? weapon : !armor && !weapon;
}
} // namespace presentation
#endif
