#include "opengold/item_conversion.h"
#include "opengold/authored_items.h"
#include "opengold/item_key.h"
#include "opengold/magic_item_catalog.h"
#include "opengold/original_spells.h"
#include "opengold/scroll_key.h"
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

namespace opengold
{
namespace
{
// The item types the conversion names, by each of the two numberings
// (renumbers_item_types): Pool of Radiance's, which Curse and Gateway keep, and
// Champions of Krynn's, which Secret, Death Knights, Pools of Darkness and
// Treasures keep. Each game's gdconsts.pas names its types by the words of its
// nameParts or itemNames.
struct TypeNumbers
{
    // Scrolls, which hold spells for charges (MAGIC-6).
    std::uint8_t magic_user_scroll, cleric_scroll;
    // Scrolls anyone reads; Pool of Radiance has none.
    std::uint8_t protection_scroll;
    std::uint8_t javelin;
    // Wands: the second is of magic missiles, ice storm and the like.
    std::uint8_t wand, second_wand;
    std::uint8_t ring, protection_ring, bracers;
};

constexpr TypeNumbers pool_numbers{.magic_user_scroll = 61,
                                   .cleric_scroll = 62,
                                   .protection_scroll = 60,
                                   .javelin = 21,
                                   .wand = 78,
                                   .second_wand = 79,
                                   .ring = 69,
                                   .protection_ring = 93,
                                   .bracers = 77};
constexpr TypeNumbers later_numbers{.magic_user_scroll = 39,
                                    .cleric_scroll = 40,
                                    .protection_scroll = 38,
                                    .javelin = 7,
                                    .wand = 51,
                                    .second_wand = 52,
                                    .ring = 46,
                                    .protection_ring = 59,
                                    .bracers = 50};

const TypeNumbers &type_numbers(GoldBoxGame game)
{
    return renumbers_item_types(game) ? later_numbers : pool_numbers;
}

bool is_scroll(std::uint8_t type, const TypeNumbers &types)
{
    return type == types.magic_user_scroll || type == types.cleric_scroll;
}

// Types by Champions of Krynn's numbers, and the elfin and drow chain mail by
// Curse's.
constexpr int elfin_chain = 61, drow_chain = 62, dragonlance = 69, staff_of_striking = 92,
              curse_elfin_chain = 95, curse_drow_chain = 96;

// The catalog key of an original weapon, armor or shield type by Champions of
// Krynn's numbers, the items that can be enchanted; empty for any other type.
// SRD 5.2.1 has no composite or fine bows, no Broad or Bastard Sword and no
// Banded Mail: they are what Pool's are below.
std::string_view later_enchantable(int type)
{
    static constexpr std::array<std::string_view, 38> types{
        "",          "battleaxe",  "handaxe",    "club",           "dagger",     "dart",
        "warhammer", "javelin",    "mace",       "morningstar",    "war_pick",   "pike",
        "",          "scimitar",   "spear",      "quarterstaff",   "longsword",  "longsword",
        "longsword", "shortsword", "greatsword", "trident",        "longbow",    "shortbow",
        "longbow",   "shortbow",   "longbow",    "light_crossbow", "sling",      "sling",
        "",          "leather",    "ring_mail",  "scale_mail",     "chain_mail", "splint",
        "plate",     "shield"};
    if (type >= 0 && static_cast<std::size_t>(type) < types.size())
    {
        return types[static_cast<std::size_t>(type)];
    }
    switch (type)
    {
    case 60: // Champions' Mace of Disruption.
        return "mace";
    case elfin_chain:
    case drow_chain:
        return "chain_mail";
    case 63: // A drow's, and Champions' own.
    case 73: // The vorpal one.
        return "longsword";
    case 66: // The Dart of the Hornet's Nest.
        return "dart";
    case 67: // A kender's hoopak, a staff with a sling at one end.
    case staff_of_striking:
        return "quarterstaff";
    case 68: // Solamnic Plate.
        return "plate";
    case dragonlance:
        return "pike";
    case 70:
        return "flail";
    case 71:
        return "halberd";
    default:
        return {};
    }
}

// The same by Pool of Radiance's numbers.
std::string_view pool_enchantable(int type)
{
    switch (type)
    {
    case 1:
        return "battleaxe";
    case 2:
        return "handaxe";
    case 3:
    case 5:
    case 10:
    case 11:
    case 14:
    case 15:
    case 16:
    case 17:
    case 40:
        return "glaive";
    case 4:
    case 18:
    case 19:
        return "halberd";
    case 6:
    case 22:
    case 33:
        return "quarterstaff";
    case 7:
        return "club";
    case 8:
        return "dagger";
    case 9:
        return "dart";
    case 12:
        return "flail";
    case 13:
    case 25:
    case 27:
    case 29:
    case 32:
        return "pike";
    case 20:
        return "warhammer";
    case 21:
        return "javelin";
    case 23:
        return "mace";
    case 24:
        return "morningstar";
    case 26:
        return "war_pick";
    case 30:
        return "scimitar";
    case 31:
        return "spear";
    case 34:
    case 35:
    case 36:
        return "longsword";
    case 37:
        return "shortsword";
    case 38:
        return "greatsword";
    case 39:
        return "trident";
    case 41:
    case 43:
    case 45:
        return "longbow";
    case 42:
    case 44:
        return "shortbow";
    case 46:
        return "light_crossbow";
    case 47:
        return "sling";
    case 50:
        return "leather";
    case 51:
        return "padded";
    case 52:
        return "studded_leather";
    case 53:
        return "ring_mail";
    case 54:
        return "scale_mail";
    case 55:
        return "chain_mail";
    // SRD 5.2.1 has no Banded Mail; Splint is its heavy armor with the same AD&D AC 4.
    case 56:
    case 57:
        return "splint";
    case 58:
        return "plate";
    case 59:
        return "shield";
    default:
        return {};
    }
}

// Curse's and Gateway's own types, past Pool's.
std::string_view curse_enchantable(int type)
{
    switch (type)
    {
    case 94: // A drow's.
        return "mace";
    case curse_elfin_chain:
    case curse_drow_chain:
        return "chain_mail";
    case 97: // A drow's.
        return "longsword";
    case 100: // The Dart of the Hornet's Nest.
        return "dart";
    case 101: // The Staff Sling.
        return "sling";
    default:
        return {};
    }
}

std::string_view enchantable_conversion(int type, GoldBoxGame game)
{
    if (renumbers_item_types(game))
    {
        return later_enchantable(type);
    }
    const auto shared = pool_enchantable(type);
    return shared.empty() && game != GoldBoxGame::pool_of_radiance ? curse_enchantable(type)
                                                                   : shared;
}

// SRD 5.2.1's Elven Chain, which the original's elfin and drow chain mail is.
bool elven_chain(int type, GoldBoxGame game)
{
    return renumbers_item_types(game) ? type == elfin_chain || type == drow_chain
                                      : game != GoldBoxGame::pool_of_radiance &&
                                            (type == curse_elfin_chain || type == curse_drow_chain);
}

// The original's special weapons, known by the name word their game gives them:
// Pool, Curse and Gateway number these two alike, and the games that renumber
// their words have no such weapon.
constexpr std::uint8_t flame_tongue_word = 241, bane_undead_word = 253;
// Byte 62 of a sword bound to an alignment (#267).
constexpr std::uint8_t bound_to_alignment = 0x84;

rules::ItemPower item_power(const por::ItemRecord &raw, GoldBoxGame game)
{
    const auto named = [&](std::uint8_t word)
    {
        return !renumbers_item_types(game) &&
               std::find(raw.name_components.begin(), raw.name_components.end(), word) !=
                   raw.name_components.end();
    };
    if (raw.cursed_raw)
    {
        return rules::ItemPower::cursed;
    }
    if (named(flame_tongue_word))
    {
        return rules::ItemPower::flame_tongue;
    }
    if (named(bane_undead_word))
    {
        return rules::ItemPower::bane_undead;
    }
    if (elven_chain(raw.type, game))
    {
        return rules::ItemPower::elven;
    }
    if (renumbers_item_types(game) && raw.type == dragonlance)
    {
        return rules::ItemPower::bane_dragons;
    }
    // The original's alignment-bound swords (#267): byte 62 is 0x84 and byte
    // 61's low four bits the alignment, in the original's order Lawful Good,
    // Lawful Neutral, Lawful Evil, Neutral Good and so on: a remainder of 0 by
    // 3 is Good, 2 Evil. Only the good-evil half binds (the user, 2026-10-22).
    if (raw.effect_codes[2] == bound_to_alignment)
    {
        switch ((raw.effect_codes[1] & 0x0F) % 3)
        {
        case 0:
            return rules::ItemPower::good;
        case 2:
            return rules::ItemPower::evil;
        default:
            break;
        }
    }
    return rules::ItemPower::none;
}

// The original's charged and single-use items, known by their spell or item
// power (byte 61), become their SRD counterparts (MAGIC-3); empty for any other
// record. Byte 62's bit 0x80 marks an effect applied when readied, not a use.
std::string_view charged_conversion(const por::ItemRecord &raw, GoldBoxGame game)
{
    // Powers by the rules' numbers (original::canonical_item_power): Pool keeps
    // its items' own at 80 to 90, the later games at 57 to 65 and 99.
    constexpr int cure_light_wounds = 3, magic_missile = 15, fireball = 47, lightning_bolt = 51,
                  speed = 57, ointment = 58, giant_strength = 59, javelin_lightning = 60,
                  paralysis = 61, healing = 62, disappearance = 63, missiles = 64,
                  magic_missiles = 65, bodily_health = 67, ice_storm = 187, cone_of_cold = 192,
                  invisibility = 197, defoliation = 198, extra_healing = 199, stone_to_flesh = 313;
    constexpr std::uint8_t last_pool_spell = 56, first_pool_power = 80, last_pool_power = 90,
                           pool_wonders = 70;
    const auto &types = type_numbers(game);
    const auto [charges, code, flags] = raw.effect_codes;
    const bool pool = game == GoldBoxGame::pool_of_radiance;
    // The scrolls of protection, known by their type: Pools of Darkness and
    // Treasures give theirs no charge, and Death Knights another item one of
    // these numbers.
    if (!pool && raw.type == types.protection_scroll)
    {
        constexpr std::uint8_t dragon_breath = 95, paralyzation = 96;
        return code == dragon_breath  ? "scroll_of_protection_from_dragon_breath"
               : code == paralyzation ? "scroll_of_protection_from_paralyzation"
                                      : "";
    }
    // A scroll's bytes are its spells (scroll_conversion).
    if (!charges || (flags & 0x80) || is_scroll(raw.type, types) ||
        (pool && code > last_pool_spell && (code < first_pool_power || code > last_pool_power)))
    {
        return {};
    }
    const bool wand = raw.type == types.wand || raw.type == types.second_wand;
    switch (original::canonical_item_power(code, game))
    {
    case magic_missiles:
        return "wand:magic_missiles";
    // Curse's random treasure makes its wand of the spell itself (money.pas,
    // GenerateRandomItem).
    case magic_missile:
        return !pool && wand ? "wand:magic_missiles" : "";
    // Pool's second wand type casts no lightning; the later games' does.
    case lightning_bolt:
        if (!pool && raw.type == types.javelin)
        {
            return "javelin:lightning";
        }
        return raw.type == types.wand || (!pool && wand) ? "wand:lightning_bolts" : "";
    case paralysis:
        return "wand:paralysis";
    case healing:
        return "potion_of_healing";
    // Pool's Potion Extra Healing cures light wounds with each of its three
    // doses, Potions of Greater Healing; the later games' Potion of Healing
    // does with its one, and their extra healing has a power of its own.
    case cure_light_wounds:
        return pool ? "potion_of_greater_healing" : "potion_of_healing";
    case extra_healing:
        return "potion_of_greater_healing";
    case speed:
        return "potion_of_speed";
    case giant_strength:
        return "potion_of_giant_strength";
    // Secret and the games after it give this number to their Elixir of Youth
    // and Globe of Invulnerability.
    case disappearance:
        return "dust_of_disappearance";
    case missiles:
        return "necklace_of_missiles";
    // Gateway's Necklace of Missiles casts the spell itself.
    case fireball:
        return wand ? "wand:fireballs"
               : !pool && raw.type == pool_wonders && !renumbers_item_types(game)
                   ? "necklace_of_missiles"
                   : "";
    case ice_storm:
        return wand ? "wand:ice_storm" : "";
    case cone_of_cold:
        return wand ? "wand:cold" : "";
    case stone_to_flesh:
        return wand ? "wand:stone_to_flesh" : "";
    case defoliation:
        return wand ? "wand:defoliation" : "";
    case ointment:
        return "restorative_ointment";
    case invisibility:
        return "potion_of_invisibility";
    case javelin_lightning:
        return "javelin:lightning";
    case bodily_health:
        return "manual_of_bodily_health";
    default:
        return {};
    }
}

// The original's spells, by the rules' numbers (original::canonical_spell), as
// SRD 5.2.1 spells or stand-ins (MAGIC-6): "invisibility@3" is cast from a
// 3rd-level slot. Empty for a spell the SRD has nothing like.
std::string_view srd_spell(int number)
{
    static constexpr std::array<std::string_view, 57> pool_spells{
        "",
        "bless",
        "bane",                          // Curse
        "cure_wounds",                   // Cure Light Wounds
        "inflict_wounds",                // Cause Light Wounds
        "detect_magic",                  // cleric
        "protection_from_evil_and_good", // Protection From Evil, cleric
        "protection_from_evil_and_good", // Protection From Good, cleric
        "protection_from_energy",        // Resist Cold
        "burning_hands",
        "charm_person",
        "detect_magic", // magic-user
        "enlarge_reduce",
        "enlarge_reduce", // Reduce
        "friends",
        "magic_missile",
        "protection_from_evil_and_good",
        "protection_from_evil_and_good",
        "read_magic",
        "shield",
        "shocking_grasp",
        "sleep",
        "find_traps",
        "hold_person",            // cleric
        "protection_from_energy", // Resist Fire
        "silence",
        "protection_from_poison", // Slow Poison
        "snake_charm",
        "spiritual_weapon", // Spiritual Hammer
        "see_invisibility", // Detect Invisibility
        "invisibility",
        "knock",
        "mirror_image",
        "ray_of_enfeeblement",
        "stinking_cloud",
        "enhance_ability", // Strength
        "animate_dead",
        "lesser_restoration", // Cure Blindness
        "blindness",          // Cause Blindness
        "lesser_restoration", // Cure Disease
        "contagion",          // Cause Disease
        "dispel_magic",       // cleric
        "bless",              // Prayer
        "remove_curse",
        "bestow_curse",
        "blink",
        "dispel_magic", // magic-user
        "fireball",
        "haste",
        "hold_person",    // magic-user
        "invisibility@3", // Invisibility, 10' Radius: two creatures
        "lightning_bolt",
        "magic_circle", // Protection From Evil, 10' Radius
        "magic_circle", // Protection From Good, 10' Radius
        "protection_from_normal_missiles",
        "slow",
        "greater_restoration"}; // Restoration
    // The spells of Curse and the games after it. The stronger cures, Neutralize
    // Poison and Stone to Flesh are what a temple casts for them (TEMPLE-1).
    static constexpr auto later_spells = std::to_array<std::pair<int, std::string_view>>(
        {{158, "cure_wounds@3"},    // Cure Serious Wounds
         {166, "inflict_wounds@3"}, // Cause Serious Wounds
         {167, "lesser_restoration"},
         {169, "magic_circle"},     // Protection From Evil, 10' Radius
         {171, "cure_wounds@5"},    // Cure Critical Wounds
         {172, "inflict_wounds@5"}, // Cause Critical Wounds
         {173, "dispel_evil_and_good"},
         {174, "flame_strike"},
         {175, "raise_dead"},
         {177, "detect_magic"}, // druid
         {178, "entangle"},
         {179, "faerie_fire"},
         {181, "charm_monster"},
         {182, "confusion"},
         {183, "dimension_door"},
         {184, "fear"},
         {185, "fire_shield"},
         {187, "ice_storm"},
         {188, "globe_of_invulnerability"}, // Minor Globe
         {189, "remove_curse"},             // magic-user
         {190, "animate_dead"},             // magic-user
         {191, "cloudkill"},
         {192, "cone_of_cold"},
         {193, "befuddlement"}, // Feeblemind
         {194, "hold_monster"},
         {200, "bestow_curse"}, // magic-user
         {236, "heal"},
         {256, "harm"},
         {290, "barkskin"},
         {296, "charm_person"}, // Charm Person or Mammal
         {298, "cure_wounds"},  // druid
         {301, "blade_barrier"},
         {302, "greater_restoration"},
         {305, "resurrection"},
         {306, "lesser_restoration"},     // Cure Disease, druid
         {307, "lesser_restoration"},     // Neutralize Poison, druid
         {309, "protection_from_energy"}, // Protection from Fire, druid
         {310, "circle_of_death"},        // Death Spell
         {311, "disintegrate"},
         {312, "globe_of_invulnerability"},
         {313, "greater_restoration"}, // Stone to Flesh
         {314, "flesh_to_stone"},
         {315, "delayed_blast_fireball"},
         {316, "invisibility@7"}, // Mass Invisibility: six creatures
         {317, "power_word_stun"},
         {320, "charm_monster@8"}, // Mass Charm: five creatures
         {321, "irresistible_dance"},
         {322, "mind_blank"},
         {323, "blindness@8"}, // Power Word Blind
         // The Krynn games' gifts of the gods.
         {501, "magic_circle"},
         {502, "silence"},
         {503, "detect_magic"},
         {504, "remove_curse"},
         {505, "bless"},
         {506, "charm_person"},
         {507, "burning_hands"}});
    if (number >= 0 && static_cast<std::size_t>(number) < pool_spells.size())
    {
        return pool_spells[static_cast<std::size_t>(number)];
    }
    const auto found =
        std::ranges::find(later_spells, number, &std::pair<int, std::string_view>::first);
    return found == later_spells.end() ? std::string_view{} : found->second;
}

// How many spells the game's table has (spellNames in its gdconsts.pas). Random
// treasure can roll a number past Pool's.
unsigned spell_count(GoldBoxGame game)
{
    switch (game)
    {
    case GoldBoxGame::curse_of_the_azure_bonds:
    case GoldBoxGame::gateway_to_the_savage_frontier:
        return 100;
    case GoldBoxGame::champions_of_krynn:
        return 107;
    case GoldBoxGame::death_knights_of_krynn:
        return 114;
    case GoldBoxGame::secret_of_the_silver_blades:
        return 117;
    case GoldBoxGame::pools_of_darkness:
    case GoldBoxGame::treasures_of_the_savage_frontier:
        return 126;
    default:
        return 56;
    }
}

// The SRD spell a scroll's byte names by its game's numbers; empty for a number
// no spell has, or whose spell the SRD has nothing like.
std::string_view scroll_spell(std::uint8_t number, GoldBoxGame game)
{
    // Secret's table leaves these empty.
    const bool unused =
        game == GoldBoxGame::secret_of_the_silver_blades && number > 100 && number < 110;
    return number <= spell_count(game) && !unused
               ? srd_spell(original::canonical_spell(number, game))
               : std::string_view{};
}

// The original's magic-user and cleric scrolls (MAGIC-6): bytes 60-62 are the
// spells on it, and an arcane scroll is a magic-user's. Empty for another
// record; "por:unsupported" for a scroll with no spell left.
std::string scroll_conversion(const por::ItemRecord &raw, GoldBoxGame game)
{
    const auto &types = type_numbers(game);
    if (!is_scroll(raw.type, types))
    {
        return {};
    }
    std::vector<std::string> spells;
    for (const auto number : raw.effect_codes)
    {
        if (const auto spell = scroll_spell(number, game); !spell.empty())
        {
            spells.emplace_back(spell);
        }
    }
    return spells.empty() ? "por:unsupported:" + std::to_string(raw.type)
                          : rules::scroll_key(raw.type == types.magic_user_scroll, spells);
}

bool has_effects(const por::ItemRecord &raw)
{
    return std::any_of(raw.effect_codes.begin(), raw.effect_codes.end(),
                       [](auto n)
                       {
                           return n != 0;
                       });
}

// Byte 62 of a worn item: the effect readying it applies, with byte 61 its
// argument. Its bit 0x80 is set on every such item.
constexpr std::uint8_t readied_effect = 0x80, grants_effect = 0x81, ogre_power = 0x83,
                       cloak_effect = 0x85, elvenkind_effect = 0x86;
constexpr std::uint8_t feather_falling = 27, fire_resistance = 61, elvenkind = 72, luck = 78,
                       displacement = 89;
// Pool's worn items with a type of their own.
constexpr std::uint8_t pool_necklace = 76, pool_feather_falling = 90;

// The items of the games after Pool of Radiance that a power of byte 62 alone
// makes what they are, whatever their type (charitem.pas, ToggleItemEffect).
std::string powered_conversion(const por::ItemRecord &raw, GoldBoxGame game)
{
    const auto [charges, argument, effect] = raw.effect_codes;
    const auto curse = raw.cursed_raw ? rules::ItemPower::cursed : rules::ItemPower::none;
    switch (effect)
    {
    case 0x81:
    {
        // Magic-user spells of levels 1 to 3, or of level 5 from Secret on.
        const bool low_levels =
            !renumbers_item_types(game) || game == GoldBoxGame::champions_of_krynn;
        return rules::item_key("ring_of_wizardry", low_levels ? 3 : 5);
    }
    case 0x82:
        return "gauntlets_of_dexterity";
    case 0x85:
        // 18 and this much more; 0 is 18/00, as Gauntlets of Ogre Power give.
        return rules::item_key("girdle_of_giant_strength", std::clamp<int>(argument, 1, 9));
    case 0x86:
        return "girdle_of_the_dwarves";
    case 0x88:
        return argument == 1   ? "ioun_stone_of_intellect"
               : argument == 2 ? "ioun_stone_of_insight"
               : argument == 3 ? "ioun_stone_of_agility"
               : argument == 5 ? "ioun_stone_of_leadership"
                               : "";
    case 0x8A:
        return rules::item_key("gauntlets_of_fumbling", 0, curse);
    case 0x8B:
        return "gloves_of_thievery";
    case 0x8C:
        return rules::item_key("hat_of_stupidity", 0, curse);
    case 0x8D:
        return rules::item_key("robe_of_powerlessness", 0, curse);
    default:
        return {};
    }
}

// The effect an item of the later numbering applies while readied: by its type
// and byte 61. Empty for any other record.
std::string later_effect_conversion(const por::ItemRecord &raw)
{
    constexpr std::uint8_t helm = 41, boots = 45, ring = 46, wonders = 47, mirror = 48;
    const auto argument = raw.effect_codes[1];
    const auto curse = raw.cursed_raw ? rules::ItemPower::cursed : rules::ItemPower::none;
    // The Eyes of Charming hold their spell without a power; Treasures marks
    // its papers in byte 62.
    if (raw.type == wonders && argument == 10 && !raw.effect_codes[2])
    {
        return "eyes_of_charming";
    }
    if (!(raw.effect_codes[2] & readied_effect))
    {
        return {};
    }
    if (raw.type == ring)
    {
        switch (argument)
        {
        case 6:
            return "ring_of_electrical_immunity";
        case 10:
            return "ring_of_cold_resistance";
        case 36:
            return rules::item_key("ring_of_vulnerability", raw.magic_bonus, curse);
        case 37:
            return "ring_of_blinking";
        case 45:
            return "ring_of_protection_from_evil";
        default:
            return {};
        }
    }
    if (raw.type == wonders)
    {
        return argument == 76    ? "periapt_of_health"
               : argument == 116 ? "periapt_of_proof_against_poison"
                                 : "";
    }
    // Death Knights numbers the boots' power 9, the other games 74.
    if (raw.type == boots && (argument == 9 || argument == 74))
    {
        return "boots_of_speed";
    }
    if (raw.type == helm && argument == 10)
    {
        return rules::item_key("helm_of_cold_resistance", raw.magic_bonus, curse);
    }
    return raw.type == mirror && argument == 72 ? "mirror" : "";
}

// The original's rings, bracers, cloaks, gauntlets and necklace (MAGIC-4), and
// its luck stone, which works from the pack (SECRET-1), known by their item type
// or by the effect they apply when readied; empty for any other record.
std::string worn_conversion(const por::ItemRecord &raw, GoldBoxGame game)
{
    constexpr std::uint8_t later_wonders = 47, invisibility = 56, vermin = 74;
    constexpr std::uint8_t curse_robe = 66, curse_cloak = 67, later_cloak = 75, later_belt = 77;
    const auto &types = type_numbers(game);
    const bool later = renumbers_item_types(game);
    const auto [charges, argument, effect] = raw.effect_codes;
    const bool readied = effect & readied_effect;
    const auto curse = raw.cursed_raw ? rules::ItemPower::cursed : rules::ItemPower::none;
    if (effect == ogre_power)
    {
        return "gauntlets_of_ogre_power";
    }
    // By the ring's type: the later games' Redflame armor has the same effect.
    if (raw.type == types.ring && readied && argument == fire_resistance)
    {
        return "ring_of_fire_resistance";
    }
    if ((raw.type == types.ring && readied && argument == feather_falling) ||
        (!later && raw.type == pool_feather_falling))
    {
        return "ring_of_feather_falling";
    }
    if (readied && argument == displacement)
    {
        return "cloak_of_displacement";
    }
    if (effect == elvenkind_effect && argument == elvenkind)
    {
        return "cloak_of_elvenkind";
    }
    if (later && raw.type == later_wonders && readied && argument == luck)
    {
        return "stone_of_good_luck";
    }
    // Gateway has a Ring of Protection of the plain rings' type.
    if (raw.type == types.protection_ring ||
        (!later && raw.type == types.ring && raw.magic_bonus && !charges && !argument && !effect))
    {
        return rules::item_key("ring_of_protection", raw.magic_bonus);
    }
    if (raw.type == types.bracers)
    {
        return rules::item_key("bracers", raw.magic_bonus, curse);
    }
    if (!later && raw.type == pool_necklace)
    {
        return rules::item_key("necklace", raw.magic_bonus, curse);
    }
    if (raw.type == types.ring && readied && argument == invisibility)
    {
        return "ring_of_invisibility";
    }
    if (game == GoldBoxGame::pool_of_radiance)
    {
        return {};
    }
    // A weapon's byte 62 means something else: a berserker's sword shares the
    // gauntlets' number.
    if (enchantable_conversion(raw.type, game).empty())
    {
        if (auto powered = powered_conversion(raw, game); !powered.empty())
        {
            return powered;
        }
    }
    if (later)
    {
        if (auto applied = later_effect_conversion(raw); !applied.empty())
        {
            return applied;
        }
    }
    if (!later && raw.type == curse_robe && readied && argument == vermin)
    {
        return rules::item_key("robe_of_vermin", 0, curse);
    }
    if (raw.type == (later ? later_cloak : curse_cloak) && raw.magic_bonus && !has_effects(raw))
    {
        return rules::item_key("cloak_of_protection", raw.magic_bonus, curse);
    }
    if (later && raw.type == later_belt && raw.magic_bonus && !has_effects(raw))
    {
        return rules::item_key("belt_of_protection", raw.magic_bonus, curse);
    }
    return {};
}

// What every game's worn items became before each was read by its own game's
// numbers (earlier_conversion).
std::string earlier_worn_conversion(const por::ItemRecord &raw)
{
    constexpr std::uint8_t pool_gauntlets = 63, pool_cloak = 92;
    const auto [charges, argument, effect] = raw.effect_codes;
    if (effect == ogre_power || raw.type == pool_gauntlets)
    {
        return "gauntlets_of_ogre_power";
    }
    if ((effect == grants_effect && argument == fire_resistance) || raw.type == pool_numbers.ring)
    {
        return "ring_of_fire_resistance";
    }
    if ((effect == cloak_effect && argument == displacement) || raw.type == pool_cloak)
    {
        return "cloak_of_displacement";
    }
    switch (raw.type)
    {
    case pool_numbers.protection_ring:
        return rules::item_key("ring_of_protection", raw.magic_bonus);
    case pool_numbers.bracers:
        return rules::item_key("bracers", raw.magic_bonus);
    case pool_feather_falling:
        return "ring_of_feather_falling";
    case pool_necklace:
        return rules::item_key("necklace", raw.magic_bonus,
                               raw.cursed_raw ? rules::ItemPower::cursed : rules::ItemPower::none);
    default:
        return {};
    }
}

} // namespace

std::string rules_key(std::string definition, const por::Equipment &source)
{
    if (source.identified())
    {
        return definition;
    }
    const auto enchantment = rules::parse_item_key(definition);
    const auto &raw = source.stored;
    const bool worn_magic = por::is_magic(raw) && !raw.effect_codes[0];
    const bool scroll = rules::parse_scroll_key(definition).has_value();
    if (enchantment.bonus || enchantment.power != rules::ItemPower::none || worn_magic || scroll)
    {
        definition += ":unidentified";
    }
    return definition;
}

unsigned carried_quantity(const por::Equipment &item, GoldBoxGame game)
{
    // A stack counts its items; a single charged item, its charges or doses.
    const unsigned stack = item.stored.stack_size;
    return stack > 1 ? stack
           : charged_conversion(item.stored, game).empty()
               ? 1u
               // Without a charge it is one use.
               : std::max<unsigned>(1, item.stored.effect_codes[0]);
}

unsigned carried_quantity(const rules::EquipmentRules &rules, const por::Equipment &item,
                          GoldBoxGame game)
{
    if (!rules.plays_original_records())
    {
        return carried_quantity(item, game);
    }
    // The original's charged items: an item, not a scroll, with a spell or
    // power and its charges (viewchar.pas, UseItem); 0 charges never run out.
    const auto &raw = item.stored;
    const auto &codes = raw.effect_codes;
    const bool scroll = rules.original_scroll_item(raw.type, item.base.worn_location);
    const bool charged = !scroll && codes[1] > 0 && codes[2] < 0x80 && codes[0] > 0;
    return raw.stack_size > 1 ? raw.stack_size : charged ? codes[0] : 1u;
}

std::optional<por::Equipment> item_after_uses(por::Equipment item, unsigned left, GoldBoxGame game)
{
    auto &raw = item.stored;
    if (!scroll_conversion(raw, game).empty())
    {
        unsigned entry = 0;
        for (std::size_t n = 0; n < raw.effect_codes.size(); ++n)
        {
            // A number no spell has is no entry on the scroll.
            if (scroll_spell(raw.effect_codes[n], game).empty())
            {
                continue;
            }
            if (!(left & (1U << entry)))
            {
                raw.effect_codes[n] = 0;
                raw.raw[60 + n] = 0;
            }
            ++entry;
        }
        return rules::parse_scroll_key(scroll_conversion(raw, game))
                   ? std::optional{std::move(item)}
                   : std::nullopt;
    }
    if (!left)
    {
        return std::nullopt;
    }
    if (raw.stack_size > 1)
    {
        raw.stack_size = static_cast<std::uint8_t>(left);
    }
    else
    {
        raw.effect_codes[0] = static_cast<std::uint8_t>(left);
        raw.raw[60] = static_cast<std::uint8_t>(left);
    }
    return item;
}

std::string item_definition(const rules::EquipmentRules &rules, const por::Equipment &item,
                            GoldBoxGame game)
{
    return rules.plays_original_records() ? por::original_item_key(item.stored)
                                          : equipment_conversion(item, game);
}

namespace
{
// A weapon, armor or shield with its enchantment, or a piece of gear without
// magic; "por:unsupported" for any other record.
std::string plain_conversion(const por::ItemRecord &raw, GoldBoxGame game)
{
    auto unsupported = "por:unsupported:" + std::to_string(raw.type);
    if (const auto base = enchantable_conversion(raw.type, game); !base.empty())
    {
        const auto power = item_power(raw, game);
        // Charges (the Javelin of Lightning) are a power of their own, not an
        // enchantment. Flame Tongue's byte 61 and the bit-0x80 effects in byte
        // 62 are not decoded; the name word says what the weapon does.
        // Champions' Mace of Disruption and Treasures' Staff of Striking hold
        // charges too, and are the weapon beneath the power.
        constexpr int mace_of_disruption = 60;
        const bool beneath = renumbers_item_types(game) &&
                             (raw.type == mace_of_disruption || raw.type == staff_of_striking);
        const bool decoded = !has_effects(raw) || power == rules::ItemPower::flame_tongue ||
                             beneath || (raw.effect_codes[0] == 0 && (raw.effect_codes[2] & 0x80));
        // Elven Chain is at least +1.
        const int bonus =
            power == rules::ItemPower::elven ? std::max<int>(1, raw.magic_bonus) : raw.magic_bonus;
        return decoded ? rules::item_key(base, bonus, power) : unsupported;
    }
    if (raw.magic_bonus || raw.cursed_raw || has_effects(raw))
    {
        return unsupported;
    }
    if (const auto ink = authored_item::magic_ink_level(raw.type))
    {
        return rules::magic_ink_key(ink);
    }
    // Its firepot and its flask of oil share a type; the last word tells.
    if (game == GoldBoxGame::treasures_of_the_savage_frontier &&
        raw.type == original_item::treasures_fire_flask)
    {
        return raw.name_components[2] == original_item::treasures_oil_word ? "oil"
                                                                           : "alchemists_fire";
    }
    if (!renumbers_item_types(game))
    {
        switch (raw.type)
        {
        case 79:
            return "wand";
        case original_item::flask_of_oil:
            return "oil";
        default:
            break;
        }
    }
    // OpenGoldBox's own types are the same in every game.
    switch (raw.type)
    {
    case authored_item::torch:
        return "torch";
    case authored_item::acid:
        return "acid";
    case authored_item::alchemists_fire:
        return "alchemists_fire";
    case authored_item::poisoners_kit:
        return "poisoners_kit";
    case authored_item::basic_poison:
        return "basic_poison";
    case authored_item::thieves_tools:
        return "thieves_tools";
    case authored_item::magic_lock_picks:
        return "magic_lock_picks";
    case authored_item::boots_of_elvenkind:
        return "boots_of_elvenkind";
    case authored_item::cloak_of_elvenkind:
        return "cloak_of_elvenkind";
    case authored_item::stone_of_good_luck:
        return "stone_of_good_luck";
    case authored_item::wand_of_secrets:
        return "wand_of_secrets";
    default:
        return unsupported;
    }
}
} // namespace

std::string equipment_conversion(const por::Equipment &item, GoldBoxGame game)
{
    const auto &raw = item.stored;
    if (auto scroll = scroll_conversion(raw, game); !scroll.empty())
    {
        return scroll;
    }
    if (const auto charged = charged_conversion(raw, game); !charged.empty())
    {
        return std::string(charged);
    }
    if (auto worn = worn_conversion(raw, game); !worn.empty())
    {
        return worn;
    }
    return plain_conversion(raw, game);
}

bool is_dart(const por::Equipment &item, GoldBoxGame game)
{
    return rules::parse_item_key(equipment_conversion(item, game)).base == "dart";
}

EarlierConversion earlier_conversion(const por::Equipment &item)
{
    constexpr auto pool = GoldBoxGame::pool_of_radiance;
    const auto &raw = item.stored;
    const auto quantity = carried_quantity(item, pool);
    if (auto scroll = scroll_conversion(raw, pool); !scroll.empty())
    {
        return {std::move(scroll), quantity};
    }
    if (const auto charged = charged_conversion(raw, pool); !charged.empty())
    {
        return {std::string(charged), quantity};
    }
    if (auto worn = earlier_worn_conversion(raw); !worn.empty())
    {
        return {std::move(worn), quantity};
    }
    return {plain_conversion(raw, pool), quantity};
}
} // namespace opengold
