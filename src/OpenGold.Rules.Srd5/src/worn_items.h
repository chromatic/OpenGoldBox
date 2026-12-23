#ifndef OPENGOLD_SRD5_WORN_ITEMS_H
#define OPENGOLD_SRD5_WORN_ITEMS_H
#include "opengold/item_key.h"
#include <array>
#include <string_view>

namespace opengold::srd5::detail
{
// Where a worn item goes. A character wears two rings, as in the original
// (MAGIC-4), up to three Ioun Stones, as in the SRD (MAGIC-8), and one of each
// other kind.
enum class WornKind
{
    ring,
    bracers,
    cloak,
    gauntlets,
    necklace,
    boots,
    belt,
    head,
    robe,
    ioun_stone, // three may orbit one head
    eyes,
    mirror,
    count // how many kinds there are
};

// How many of the kind one character wears.
constexpr unsigned most_worn(WornKind kind)
{
    return kind == WornKind::ring ? 2U : kind == WornKind::ioun_stone ? 3U : 1U;
}

// The original's rings, bracers, cloak, gauntlets and necklaces (MAGIC-4), and
// the Rogue's Shop's boots and cloak (SECRET-1, SRD 5.2.1). A
// key's enchantment is the item's number: "ring_of_protection+2",
// "bracers+4" (the original's Bracers AC 6), "necklace-5:cursed". None needs
// attunement, and none needs a hand.
struct WornItem
{
    std::string_view key, label;
    WornKind kind;
    // What the rules call it before it is identified.
    std::string_view unidentified_label;
    // What it does, for the inventory and the character sheet.
    std::string_view note;
};

inline constexpr std::array worn_items{
    WornItem{"ring_of_protection", "Ring of Protection", WornKind::ring, "Ring",
             "Worn: adds its bonus to Armor Class and saving throws. Only the better of two "
             "Rings of Protection counts."},
    WornItem{"ring_of_fire_resistance", "Ring of Fire Resistance", WornKind::ring, "Ring",
             "Worn: ordinary fire deals no damage; magical fire deals 2 less per damage die (at "
             "least 1 per die), and saves against it gain +4."},
    WornItem{"ring_of_feather_falling", "Ring of Feather Falling", WornKind::ring, "Ring",
             "Worn: it would slow a fall, but no fall in this adventure needs it."},
    WornItem{"bracers", "Bracers", WornKind::bracers, "Bracers",
             "Worn: Armor Class is 10 + its bonus + the Dexterity modifier, or the armor's if "
             "better. A shield still adds."},
    WornItem{"cloak_of_displacement", "Cloak of Displacement", WornKind::cloak, "Cloak",
             "Worn: +2 to Armor Class, and the first attack roll against the wearer in each fight "
             "misses."},
    WornItem{"gauntlets_of_ogre_power", "Gauntlets of Ogre Power", WornKind::gauntlets, "Gauntlets",
             "Worn: Strength is 19 unless it is already higher."},
    WornItem{"necklace", "Necklace", WornKind::necklace, "Necklace",
             "Worn: its curse adds its penalty to Armor Class and saving throws."},
    WornItem{"boots_of_elvenkind", "Boots of Elvenkind", WornKind::boots, "Boots",
             "Worn: Advantage on Dexterity (Stealth) checks."},
    WornItem{"cloak_of_elvenkind", "Cloak of Elvenkind", WornKind::cloak, "Cloak",
             "Worn: Advantage on Dexterity (Stealth) checks, and Wisdom (Perception) checks to "
             "find the hidden wearer have Disadvantage."},
    // The games' after Pool of Radiance (MAGIC-8).
    WornItem{"cloak_of_protection", "Cloak of Protection", WornKind::cloak, "Cloak",
             "Worn: adds its bonus to Armor Class and saving throws."},
    WornItem{"belt_of_protection", "Belt of Protection", WornKind::belt, "Belt",
             "Worn: adds its bonus to Armor Class and saving throws."},
    WornItem{"girdle_of_giant_strength", "Girdle of Giant Strength", WornKind::belt, "Girdle",
             "Worn: Strength is 18 and its bonus more, unless it is already higher."},
    WornItem{"girdle_of_the_dwarves", "Girdle of the Dwarves", WornKind::belt, "Girdle",
             "Worn: Resistance to Poison damage and Advantage on saving throws to avoid or end "
             "the Poisoned condition."},
    WornItem{"gauntlets_of_dexterity", "Gauntlets of Dexterity", WornKind::gauntlets, "Gauntlets",
             "Worn: Dexterity is 4 higher up to 6, 2 higher up to 13 and 1 higher above, to at "
             "most 20."},
    WornItem{"gauntlets_of_fumbling", "Gauntlets of Fumbling", WornKind::gauntlets, "Gauntlets",
             "Worn: Dexterity is 2 lower."},
    WornItem{"gloves_of_thievery", "Gloves of Thievery", WornKind::gauntlets, "Gloves",
             "Worn: +5 to Dexterity (Sleight of Hand) checks, picking a lock included."},
    WornItem{"hat_of_stupidity", "Hat of Stupidity", WornKind::head, "Hat",
             "Worn: Intelligence is 7 unless it is already lower."},
    WornItem{"helm_of_cold_resistance", "Helm of Cold Resistance", WornKind::head, "Helm",
             "Worn: adds its bonus to Armor Class, and Resistance to Cold damage."},
    WornItem{"robe_of_powerlessness", "Robe of Powerlessness", WornKind::robe, "Robe",
             "Worn: Strength and Intelligence are 3."},
    WornItem{"robe_of_vermin", "Robe of Vermin", WornKind::robe, "Robe",
             "Worn: its biting insects let the wearer cast no spells."},
    WornItem{"ioun_stone_of_agility", "Ioun Stone of Agility", WornKind::ioun_stone, "Ioun Stone",
             "Worn: Dexterity is 2 higher, to at most 20."},
    WornItem{"ioun_stone_of_insight", "Ioun Stone of Insight", WornKind::ioun_stone, "Ioun Stone",
             "Worn: Wisdom is 2 higher, to at most 20."},
    WornItem{"ioun_stone_of_intellect", "Ioun Stone of Intellect", WornKind::ioun_stone,
             "Ioun Stone", "Worn: Intelligence is 2 higher, to at most 20."},
    WornItem{"ioun_stone_of_leadership", "Ioun Stone of Leadership", WornKind::ioun_stone,
             "Ioun Stone", "Worn: Charisma is 2 higher, to at most 20."},
    WornItem{"boots_of_speed", "Boots of Speed", WornKind::boots, "Boots",
             "Worn: Speed is doubled."},
    WornItem{"eyes_of_charming", "Eyes of Charming", WornKind::eyes, "Crystal Lenses",
             "Worn: once in each fight, a Magic action casts Charm Person (save DC 13)."},
    WornItem{"periapt_of_health", "Periapt of Health", WornKind::necklace, "Periapt",
             "Worn: once in each fight, a Bonus Action restores 2d4 + 2 Hit Points, and saving "
             "throws to avoid or end the Poisoned condition have Advantage."},
    WornItem{"periapt_of_proof_against_poison", "Periapt of Proof against Poison",
             WornKind::necklace, "Periapt",
             "Worn: Immunity to Poison damage and the Poisoned condition."},
    WornItem{"mirror", "Mirror", WornKind::mirror, "Mirror",
             "Ready it to be safe from a petrifying gaze."},
    WornItem{"ring_of_invisibility", "Ring of Invisibility", WornKind::ring, "Ring",
             "Worn: a Magic action turns you Invisible until you attack, deal damage or cast a "
             "spell."},
    WornItem{"ring_of_blinking", "Ring of Blinking", WornKind::ring, "Ring",
             "Worn: once in each fight, a Magic action casts Blink without a spell slot."},
    WornItem{"ring_of_cold_resistance", "Ring of Cold Resistance", WornKind::ring, "Ring",
             "Worn: Resistance to Cold damage."},
    WornItem{"ring_of_electrical_immunity", "Ring of Electrical Immunity", WornKind::ring, "Ring",
             "Worn: Immunity to Lightning damage."},
    WornItem{"ring_of_protection_from_evil", "Ring of Protection from Evil", WornKind::ring, "Ring",
             "Worn: Aberrations, Celestials, Elementals, Fey, Fiends and Undead have Disadvantage "
             "on attack rolls against you."},
    WornItem{"ring_of_vulnerability", "Ring of Vulnerability", WornKind::ring, "Ring",
             "Worn: its curse adds its penalty to Armor Class and saving throws."},
    WornItem{"ring_of_wizardry", "Ring of Wizardry", WornKind::ring, "Ring",
             "Worn: once in each fight, a Magic action casts a prepared Wizard spell without a "
             "spell slot: one of levels 1 to 3 with a Ring +3, of level 5 with a Ring +5."}};

// The worn item a key names, with or without its enchantment and flags.
inline constexpr const WornItem *worn_item(std::string_view key)
{
    const auto base = rules::base_item_key(key);
    for (const auto &item : worn_items)
    {
        if (item.key == base)
        {
            return &item;
        }
    }
    return nullptr;
}
} // namespace opengold::srd5::detail
#endif
