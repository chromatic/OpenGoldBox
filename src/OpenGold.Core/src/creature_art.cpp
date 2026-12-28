#include "opengold/creature_art.h"
#include "opengold/bow_pose_art.h"
#include "opengold/campaign_party.h"
#include "opengold/scroll_key.h"
#include "opengold/formats.h"
#include "opengold/game_traits.h"
#include "opengold/gateway_formats.h"
#include "opengold/vga_picture.h"
#include <algorithm>
#include <utility>

namespace opengold::por
{
namespace
{
// The item key of the item a creature fights with: its original item, or a
// plain item of the type the catalog added. Empty for none.
std::string wielded_key(const Creature &creature, const MonsterItem *item, GoldBoxGame game)
{
    if (!item || (item->source_index < 0 && item->source_type < 0))
    {
        return {};
    }
    if (item->source_index < 0)
    {
        Equipment added;
        added.stored.type = static_cast<std::uint8_t>(item->source_type);
        return equipment_conversion(added, game);
    }
    if (static_cast<std::size_t>(item->source_index) >= creature.equipment.size())
    {
        return {};
    }
    const auto &original = creature.equipment[static_cast<std::size_t>(item->source_index)];
    return original.stored.type == item->source_type ? equipment_conversion(original, game)
                                                     : std::string{};
}
} // namespace

std::vector<std::optional<Equipment>> carried_gear(const Creature &creature,
                                                   const ExportedMonster *exported)
{
    std::vector<std::optional<Equipment>> gear(creature.equipment.begin(),
                                               creature.equipment.end());
    if (!exported)
    {
        return gear;
    }
    for (std::size_t n = 0; n < gear.size(); ++n)
    {
        const bool kept = std::ranges::any_of(exported->equipment,
                                              [&](const auto &item)
                                              {
                                                  return item.source_index == static_cast<int>(n) &&
                                                         item.source_type == gear[n]->stored.type;
                                              });
        if (!kept)
        {
            gear[n].reset();
        }
    }
    return gear;
}

std::optional<CombatArt> creature_art(const std::vector<std::uint8_t> &archive, unsigned icon,
                                      const ExportedMonster *exported, bool archer,
                                      GoldBoxGame game)
{
    const auto decode = [&](unsigned record)
    {
        const auto id = static_cast<std::uint8_t>(record);
        switch (traits(game).combat_icons)
        {
        case CombatIconFormat::gateway:
            return gateway::decode_combat_icon(archive, id);
        case CombatIconFormat::vga:
            return decode_vga_combat_icon(archive, id);
        case CombatIconFormat::ega:
            break;
        }
        return decode_ega_combat_icon(archive, id, 0);
    };
    auto ready = decode(icon);
    if (!ready)
    {
        return std::nullopt;
    }
    CombatArt art{0, std::move(ready.image), {}, {}, {}, {}};
    art.ranged = original_bow_art(art.image);
    if (icon < 128)
    {
        if (auto action = decode(icon + 128))
        {
            art.action = std::move(action.image);
        }
    }
    const auto *variant = exported ? readied_variant(*exported, archer) : nullptr;
    if (!variant)
    {
        return art;
    }
    const auto planted = [&](const MonsterVariant &set)
    {
        return PlantedArt{art_scale(*exported), planted_ground(set.ready)};
    };
    const auto weapon_set = [&](const MonsterVariant *set) -> std::optional<WeaponSetArt>
    {
        if (!set)
        {
            return std::nullopt;
        }
        return WeaponSetArt{set->ready, set->action, planted(*set)};
    };
    const auto attacks = attack_variants(*exported);
    return CombatArt{
        0,
        variant->ready,
        variant->action,
        {},
        planted(*variant),
        OriginalArt{std::move(art.image), std::move(art.action), std::move(art.ranged)},
        weapon_set(attacks.melee),
        weapon_set(attacks.ranged),
        weapon_set(attacks.melee_without_shield)};
}

std::vector<rules::CarriedEquipment>
fighting_gear(const Creature &creature, const ExportedMonster *exported, GoldBoxGame game)
{
    std::vector<rules::CarriedEquipment> gear;
    const auto carried = carried_gear(creature, exported);
    for (std::size_t n = 0; n < carried.size(); ++n)
    {
        if (!carried[n])
        {
            continue;
        }
        const auto &item = *carried[n];
        const auto key = equipment_conversion(item, game);
        if (key.starts_with("potion_") || key.starts_with("wand:") || rules::parse_scroll_key(key))
        {
            gear.push_back({n + 1, key, carried_quantity(item, game), static_cast<int>(n)});
        }
    }
    return gear;
}

unsigned npc_byte_morale(std::uint8_t npc_byte) noexcept
{
    const unsigned own = npc_byte >= 0x80 ? (npc_byte & 0x7Fu) * 2 : 0;
    return own > 102 ? 0 : std::min(own, 100u);
}

rules::Participant staged_fighter(rules::EntityId id, std::string definition, std::string name,
                                  rules::Side side, const Creature &creature,
                                  const ExportedMonster *exported, Difficulty difficulty,
                                  GoldBoxGame game)
{
    rules::Participant fighter{id, std::move(definition), std::move(name), side, {}};
    fighter.footprint = combat_footprint(creature.stored);
    // Most monsters have no morale of their own; a few never break.
    fighter.morale = npc_byte_morale(creature.stored.npc_flag);
    fighter.intelligence = std::min<unsigned>(creature.stored.abilities.intelligence, 30);
    if (exported && human_shaped(*exported))
    {
        const auto wielded = wielded_items(*exported);
        fighter.melee_weapon = wielded_key(creature, wielded.melee, game);
        fighter.ranged_weapon = wielded_key(creature, wielded.ranged, game);
        if (fighter.ranged_weapon.empty())
        {
            fighter.ranged_weapon = rules::no_ranged_weapon;
        }
        fighter.holds_shield = std::ranges::any_of(exported->equipment,
                                                   [](const MonsterItem &item)
                                                   {
                                                       return item.kind == "shield" && item.readied;
                                                   });
    }
    if (monsters_use_items(difficulty))
    {
        fighter.inventory = fighting_gear(creature, exported, game);
    }
    return fighter;
}
} // namespace opengold::por
