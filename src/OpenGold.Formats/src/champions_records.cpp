#include "opengold/champions_records.h"
#include "opengold/little_endian.h"
#include "record_fields.h"

#include <algorithm>

namespace opengold::champions
{

std::optional<por::CharacterRecord> decode_creature(std::span<const std::uint8_t> b)
{
    auto decoded =
        format::named_record_with_paired_abilities(b, 409, GoldBoxGame::champions_of_krynn);
    if (!decoded)
    {
        return std::nullopt;
    }
    auto &c = *decoded;
    c.memorized_spells.assign(b.begin() + 30, b.begin() + 88);
    c.spell_byte_44_raw = b[88];
    c.base_thac0 = 60 - b[89];
    c.race = b[90];
    c.character_class = b[91];
    c.knight_order = b[92];
    c.deity = b[93];
    c.robe_order = b[94];
    c.age = format::read_u16(b, 96);
    c.max_hit_points = b[98];
    c.spell_book.assign(b.begin() + 99, b.begin() + 206);
    c.attack_level = b[206];
    c.icon_size_raw = b[207];
    c.saves = format::saving_throws(b, 208);
    c.base_movement = b[213];
    c.highest_level_raw = b[214];
    c.level_at_class_change = b[215];
    c.drained_levels = b[216];
    c.drained_hit_points = b[217];
    c.undead_level = b[218];
    format::copy_bytes(b, 219, c.thief_skills);
    c.npc_flag = b[231];
    format::read_wealth(c, b, 235);
    c.levels = format::class_levels(b, 249);
    c.levels_before_class_change = format::class_levels(b, 257);
    c.gender = b[265];
    c.alignment = b[266];
    c.base_attacks = format::base_attacks(b, 267);
    c.base_armor_class = 60 - b[275];
    c.strength_bonus_flag_raw = b[276];
    c.experience = format::read_u32(b, 278);
    c.item_limit = b[282];
    c.rolled_hit_points = b[283];
    std::copy_n(b.begin() + 284, 5, c.spell_slots[0].begin());
    std::copy_n(b.begin() + 289, 5, c.spell_slots[1].begin());
    std::copy_n(b.begin() + 294, 5, c.deity_spell_slots.begin());
    std::copy_n(b.begin() + 299, 5, c.spell_slots[2].begin());
    c.base_xp_award = format::read_u16(b, 304);
    c.xp_per_hit_point = b[306];
    c.creature_type_flags = b[319];
    c.type = b[319]; // Champions uses the same byte for its type tests and flags.
    c.target_flags = b[320];
    c.item_count = b[322];
    c.hands_equipped = b[379];
    c.save_bonus = format::signed_byte(b[380]);
    c.encumbrance = format::read_u16(b, 381);
    c.magic_resistance = b[391];
    format::read_fight_state(c, b, 392);
    return decoded;
}
} // namespace opengold::champions
