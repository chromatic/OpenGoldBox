#include "script_damage.h"
#include "opengold/tour_snapshot.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace opengold::por
{
namespace
{
// " (2d6: 3 + 4, + 1 = 8)": the dice behind a hazard's damage, before resistance.
std::string damage_dice_shown(const rules::HazardAttackResult &result, unsigned sides)
{
    if (result.damage_dice.empty())
    {
        return {};
    }
    std::string text =
        " (" + std::to_string(result.damage_dice.size()) + "d" + std::to_string(sides) + ":";
    int sum = 0;
    for (std::size_t n = 0; n < result.damage_dice.size(); ++n)
    {
        text += (n ? " + " : " ") + std::to_string(result.damage_dice[n]);
        sum += result.damage_dice[n];
    }
    if (const int added = result.damage_rolled - sum)
    {
        text += std::string(added > 0 ? ", + " : ", - ") + std::to_string(std::abs(added));
    }
    return text + " = " + std::to_string(result.damage_rolled) + ")";
}

struct Listed
{
    unsigned script;
    std::uint16_t address;
    ScriptDamage damage;
};

constexpr std::array pool_damage{
    Listed{2, 0xADB1, {"bludgeoning"}}, // the Cadorna well's fall
    Listed{15, 0x9D31, {"acid"}},       // Mendor's green slime
    // Stojanow Gate (GATE-1).
    Listed{9, 0xA155, {"bludgeoning", "rock"}}, // from the gate
    Listed{9, 0xA94E, {"bludgeoning"}},         // a bugbear's punch
    // The western wilderness's sites (SITES-1).
    Listed{19, 0xA0DF, {"fire"}}, // Diogenes's fireball
    Listed{28, 0xA4B1, {"slashing", "sword stroke"}},
    // Valjevo Castle (CASTLE-1).
    Listed{3, 0xA597, {"bludgeoning", "bucket of sand"}},
    Listed{3, 0xA9C0, {"bludgeoning", "boulder"}},
    Listed{3, 0xAB76, {"bludgeoning", "falling stone"}},
    Listed{3, 0xAF93, {"bludgeoning"}},                                         // drowning
    Listed{4, 0xAAD4, {"fire", "scalding pot"}}, Listed{5, 0x9BC3, {"poison"}}, // a poisonous thorn
    Listed{5, 0xA190, {"bludgeoning", "boulder"}},
    Listed{7, 0x9D4F, {"bludgeoning"}}, // the trap door's fall
    // Valjevo's Temple of Bane (TOWN-1).
    Listed{6, 0xA579, {"necrotic"}},                              // Bane's blessing
    Listed{6, 0xA62F, {"fire"}},                                  // the priest's fireball
    Listed{6, 0xA63A, {"fire"}}, Listed{6, 0xA809, {"necrotic"}}, // the evil gaze
    // Valhingen Graveyard's towers (GRAVE-1).
    Listed{10, 0xA53E, {"poison"}},    // noxious fumes
    Listed{10, 0xAA5F, {"lightning"}}, // a sharp crack
    // The kobold caves' traps and rocks (KOBOLD-1).
    Listed{13, 0x9CF3, {"bludgeoning"}}, // the roof
    Listed{13, 0x9E73, {"piercing"}},    // spikes
    Listed{13, 0xA1A4, {"piercing", "ballista bolt"}}, Listed{13, 0xB48A, {"bludgeoning", "rock"}},
    // Kovel Mansion's traps and thieves (KOVEL-1).
    Listed{14, 0x9A98, {"slashing"}}, // a scything blade
    Listed{14, 0x9ADD, {"poison"}},   // poison gas
    Listed{14, 0x9B2A, {"slashing"}}, // a net of blades
    Listed{14, 0x9C64, {"piercing"}}, // a backstab
    Listed{14, 0xA239, {"piercing"}}, // a needle
    Listed{14, 0xA450, {"poison"}},   // yellow gas
    Listed{14, 0xA5F7, {"poison"}},   // a poisoned needle
    Listed{14, 0xA708, {"piercing"}}, // a dart
    Listed{14, 0xA7EA, {"poison"}},   // noxious powder
    Listed{14, 0xA8D4, {"piercing"}}, // a shower of darts
    Listed{14, 0xB566, {"bludgeoning", "sling bullet"}},
    // The lizard men's javelins (LIZARD-1).
    Listed{16, 0xA837, {"piercing", "javelin"}}, Listed{16, 0xAAB8, {"piercing", "javelin"}},
    Listed{16, 0xAD0C, {"piercing", "javelin"}}, Listed{16, 0xAD17, {"piercing", "javelin"}},
    // The Pyramid's pumping equipment blowing up, the password door's clawed
    // monster, and the enraged slaves' barrels of the black contaminant.
    Listed{23, 0xA8E0, {"bludgeoning"}}, Listed{23, 0xA559, {"slashing"}},
    Listed{23, 0xAB0A, {"poison"}}, Listed{23, 0xAB15, {"poison"}}};

constexpr std::array curse_damage{
    Listed{3, 0x9599, {"bludgeoning"}},                              // a fall from slimy walls
    Listed{4, 0x8D16, {"slashing"}},                                 // the whirling blades
    Listed{16, 0x9721, {"bludgeoning"}},                             // Yulash's ground collapses
    Listed{16, 0x981F, {"bludgeoning"}},                             // and a wall
    Listed{16, 0x9B4B, {"bludgeoning"}},                             // run down by a horse
    Listed{32, 0x8D12, {"piercing"}},                                // a guard's dagger
    Listed{33, 0x8E1B, {"poison"}},                                  // a cloud of gas
    Listed{34, 0x860C, {"bludgeoning"}},                             // slammed against a wall
    Listed{34, 0x89A1, {"poison"}},                                  // a gas trap
    Listed{34, 0x92EE, {"poison"}},                                  // a gas spore
    Listed{37, 0x892F, {"piercing"}},                                // an arrow trap
    Listed{37, 0x8B7B, {"poison"}},                                  // a gas spore
    Listed{50, 0x8251, {"fire"}},                                    // the salamanders' heat
    Listed{50, 0x83C2, {"fire"}}, Listed{51, 0x8752, {"acid"}},      // the dragon's vitals
    Listed{51, 0x8D29, {"force"}},                                   // explosive runes
    Listed{51, 0x8D55, {"force"}}, Listed{51, 0x8E31, {"piercing"}}, // the stairs' spikes
    Listed{64, 0x9129, {"bludgeoning"}},                             // whirling tombstones
    Listed{64, 0x94EA, {"bludgeoning"}},                             // the tower collapses
    // Margoyles pelting the party from Myth Drannor's roofs.
    Listed{66, 0x915A, {"bludgeoning", "rock"}},
    Listed{66, 0x942B, {"bludgeoning"}}, // a doorway collapses
    Listed{67, 0x8FCF, {"lightning"}}};  // Bane's magic circle

constexpr std::array secret_damage{Listed{16, 0x948B, {"necrotic"}}, // a symbol
                                   Listed{32, 0x8C84, {"bludgeoning", "rock"}},
                                   Listed{34, 0x8F9A, {"fire"}},        // the flame sphere
                                   Listed{34, 0x96E1, {"psychic"}},     // illusionary beasts
                                   Listed{49, 0x8794, {"bludgeoning"}}, // a trapdoor's fall
                                   Listed{49, 0x8A73, {"fire"}},        // the chests explode
                                   Listed{50, 0x8797, {"force"}}, // the shimmering wall explodes
                                   Listed{50, 0x8B06, {"piercing", "javelin"}},
                                   Listed{51, 0x827A, {"bludgeoning"}}, // flattened against a wall
                                   Listed{51, 0x9752, {"poison"}},      // tainted air
                                   Listed{64, 0x8E4F, {"poison"}},      // a gas trap
                                   Listed{64, 0x9145, {"bludgeoning"}}, // the well's trapdoors
                                   Listed{64, 0x91DA, {"bludgeoning"}},
                                   Listed{65, 0x85FF, {"bludgeoning"}}, // the ceiling collapses
                                   Listed{65, 0x8FF5, {"bludgeoning"}}, // a pit
                                   Listed{66, 0x86D1, {"bludgeoning"}}, // the walls fall
                                   Listed{66, 0x8F3C, {"thunder"}},     // the screaming image
                                   Listed{66, 0x8FCF, {"thunder"}},
                                   Listed{80, 0x891A, {"bludgeoning", "chunk of ice"}},
                                   Listed{81, 0x9B3E, {"bludgeoning", "boulder"}},
                                   Listed{82, 0x87A7, {"bludgeoning", "chunk of ice"}},
                                   Listed{96, 0x8580, {"fire"}},     // the scroll explodes
                                   Listed{96, 0x9591, {"piercing"}}, // a spiked pit
                                   Listed{96, 0x9602, {"slashing", "scimitar"}},
                                   Listed{96, 0x968A, {"bludgeoning"}}, // the ceiling slams down
                                   Listed{96, 0x96F5, {"piercing", "spear"}},
                                   Listed{97, 0x83BF, {"bludgeoning"}}, // the ceiling collapses
                                   Listed{97, 0x8456, {"bludgeoning"}}, // the floor caves in
                                   Listed{97, 0x87E4, {"piercing"}},    // ballista bolts
                                   Listed{97, 0x883C, {"piercing"}},
                                   Listed{97, 0x90DF, {"piercing"}},  // spikes
                                   Listed{97, 0x9272, {"lightning"}}, // the metal floor
                                   Listed{98, 0x85EA, {"piercing"}},  // the hydra's mouth
                                   Listed{98, 0x8779, {"piercing"}},  // the medusa's serpents
                                   Listed{98, 0x88C7, {"piercing"}},  // the mandibles
                                   Listed{98, 0x8AB4, {"piercing", "spike"}},
                                   Listed{98, 0x8B78, {"bludgeoning", "iron fist"}},
                                   Listed{98, 0x8FB5, {"lightning"}}, // the picked lock
                                   Listed{98, 0x93AD, {"force"}},     // a sheet of energy
                                   Listed{98, 0x9463, {"fire"}},      // the runes' fiery explosion
                                   Listed{98, 0x9667, {"force", "beam"}}};

constexpr std::array gateway_damage{Listed{2, 0x88B4, {"bludgeoning"}},   // a climber's fall
                                    Listed{20, 0x873D, {"bludgeoning"}},  // bashing the chest
                                    Listed{20, 0x9B7A, {"bludgeoning"}}}; // a hidden pit

constexpr std::array champions_damage{
    Listed{32, 0x924C, {"poison"}},      // a gas trap
    Listed{32, 0x98AD, {"bludgeoning"}}, // a pit
    Listed{32, 0x9949, {"bludgeoning"}}, // rocks fall
    Listed{48, 0x8B8F, {"bludgeoning", "rock"}},
    Listed{66, 0x90B4, {"bludgeoning"}}, // slabs fall
    Listed{67, 0x8BA9, {"fire"}},        // the rings of fire
    Listed{67, 0x8C4E, {"fire"}},
    Listed{67, 0x8E1B, {"fire"}},
    Listed{67, 0x9017, {"necrotic"}},    // a life given for honor
    Listed{67, 0x965E, {"poison"}},      // the jewelled serpent
    Listed{67, 0x97F6, {"piercing"}},    // a spiked pit
    Listed{67, 0x999C, {"bludgeoning"}}, // the roof collapses
    Listed{81, 0x8979, {"poison"}},      // a cloud of gas
    Listed{82, 0x8A90, {"piercing", "knife"}},
    Listed{96, 0x8B19, {"bludgeoning"}}, // the castle's rocks
    Listed{96, 0x931A, {"bludgeoning"}}, // the tower pitches forward
    Listed{96, 0x996A, {"bludgeoning"}}, // the caverns shudder
    Listed{96, 0x9A60, {"bludgeoning"}}, // the citadel falls
    Listed{97, 0x88D0, {"bludgeoning", "rock"}},
    Listed{98, 0x940A, {"force"}}}; // bolts of energy

constexpr std::array death_knights_damage{
    Listed{34, 0x9556, {"poison"}},   // a poisoned drink
    Listed{34, 0x9780, {"fire"}},     // the magician's fireball
    Listed{36, 0x9731, {"piercing"}}, // carrion snakes
    Listed{36, 0x97BC, {"piercing", "snake bite"}},
    Listed{49, 0x8B8F, {"slashing", "sword stroke"}},
    Listed{49, 0x8DE4, {"fire"}},     // Lord Soth's blast
    Listed{50, 0x8F84, {"force"}},    // the magical ward
    Listed{51, 0x82A0, {"fire"}},     // the door's fireball
    Listed{65, 0x93A4, {"fire"}},     // the burning closet
    Listed{66, 0x87CE, {"poison"}},   // poisonous gas
    Listed{66, 0x8C2F, {"fire"}},     // the weapon explodes
    Listed{66, 0x8F1E, {"slashing"}}, // the machine's sharp piece
    Listed{67, 0x81CB, {"slashing"}}, // the dwarves hacking Skomp
    Listed{67, 0x8D2F, {"slashing", "axe stroke"}},
    Listed{67, 0x9AF7, {"slashing"}},
    Listed{67, 0x9D37, {"piercing"}}, // the traps
    Listed{81, 0x8E0B, {"acid"}},     // the tavern's drinks
    Listed{81, 0x8EF2, {"poison"}},
    Listed{82, 0x8780, {"bludgeoning"}}, // binding vines
    Listed{83, 0x80F1, {"bludgeoning"}}, // the rotten planks
    Listed{83, 0x8A16, {"piercing"}},    // crossbow bolts
    Listed{96, 0x8243, {"piercing"}},    // arrows
    Listed{98, 0x9417, {"force"}},       // the false door
    Listed{98, 0x956A, {"slashing"}},    // hidden razors
    Listed{99, 0x89F0, {"force"}},       // the trapped lever
    Listed{99, 0x8AA4, {"force"}},       // the sigils
    Listed{99, 0x8CD2, {"necrotic"}},    // the pit's deadly sound
    Listed{99, 0x90B8, {"force"}},       // the altar's bolts
    Listed{99, 0x96D6, {"force"}},       // the chest explodes
    Listed{99, 0x9716, {"piercing"}},    // its flechettes
    Listed{99, 0x974C, {"slashing", "shard"}},
    Listed{99, 0x977D, {"acid"}},      // the spraying walls
    Listed{99, 0x9BA6, {"force"}},     // the door's energy
    Listed{99, 0x9D1A, {"necrotic"}}}; // the wailing shape

constexpr std::array treasures_damage{Listed{22, 0x85BD, {"bludgeoning"}},  // a fall into the pit
                                      Listed{30, 0x998C, {"bludgeoning"}},  // the mine shaft
                                      Listed{37, 0x9492, {"bludgeoning"}}}; // the flat of a sword

constexpr std::array darkness_damage{
    Listed{20, 0x8A73, {"slashing"}},            // the huntsman's dagger
    Listed{21, 0x8121, {"bludgeoning"}},         // the giants' boulders
    Listed{21, 0x9B73, {"lightning"}},           // the shaman's crackling spell
    Listed{22, 0x8D33, {"fire"}},                // green flame
    Listed{32, 0x8D19, {"bludgeoning", "rock"}}, // a wall collapses
    Listed{35, 0x83C7, {"piercing", "arrow"}},
    Listed{35, 0x857B, {"piercing"}}, // arrows at the door
    Listed{35, 0x86C0, {"piercing"}},
    Listed{35, 0x8B2A, {"bludgeoning"}}, // the coach's wreck
    Listed{39, 0x82FE, {"force"}},       // the domain's magical traps
    Listed{39, 0x8449, {"force"}},
    Listed{39, 0x8A3E, {"force"}},
    Listed{39, 0x914A, {"force"}},
    Listed{39, 0x937F, {"force"}},
    Listed{39, 0x9498, {"force"}},
    Listed{48, 0x8EA9, {"psychic"}}, // the gelt's painful gaze
    Listed{48, 0x8EB5, {"psychic"}},
    Listed{48, 0x8EC1, {"psychic"}},
    Listed{48, 0x926F, {"bludgeoning", "falling stone"}}, // the roof
    Listed{50, 0x8EAE, {"force"}},                        // a Blade Barrier
    Listed{50, 0x93AA, {"necrotic"}},                     // the ghost's shriek
    Listed{52, 0x8A68, {"lightning"}},                    // the device explodes
    Listed{52, 0x94D7, {"acid"}},                         // green ooze
    Listed{53, 0x85FF, {"piercing"}},                     // pried loose
    Listed{53, 0x87B2, {"poison"}},                       // stinging tendrils
    Listed{55, 0x8DB3, {"bludgeoning"}},                  // Moander's muscles
    Listed{55, 0x97D2, {"piercing"}},                     // the nipping mouth
    Listed{66, 0x88B2, {"bludgeoning"}},                  // dislodged rocks
    Listed{67, 0x8507, {"piercing", "hound's bite"}},
    Listed{67, 0x9905, {"bludgeoning"}}, // the tower crumbles
    Listed{68, 0x9073, {"necrotic"}},    // the fountain's evil energy
    Listed{68, 0x98D8, {"piercing"}},    // a missile
    Listed{68, 0x9AF9, {"piercing"}},    // a spike filled pit
    Listed{68, 0x9B95, {"lightning"}},
    Listed{69, 0x8873, {"force"}},    // the drow's magical trap
    Listed{73, 0x82BE, {"necrotic"}}, // the water that is death itself
    Listed{74, 0x8605, {"necrotic"}},
    Listed{73, 0x865E, {"necrotic"}},    // the Crystal of Bane
    Listed{75, 0x827C, {"bludgeoning"}}, // the tower's ruin
    Listed{75, 0x8834, {"necrotic"}},    // countermanding the crystal
    Listed{75, 0x90EC, {"necrotic"}},
    Listed{76, 0x820B, {"radiant"}},   // searing light
    Listed{76, 0x83B4, {"cold"}},      // the biting cold
    Listed{81, 0x936B, {"fire"}},      // the altar's flames
    Listed{82, 0x81FE, {"piercing"}},  // nipping spiders
    Listed{82, 0x8F9D, {"poison"}},    // poisoned food
    Listed{83, 0x8B1F, {"slashing"}},  // capturing the drow
    Listed{83, 0x92C6, {"piercing"}}}; // the funnel web's spiders

std::span<const Listed> damage_of(GoldBoxGame game)
{
    switch (game)
    {
    case GoldBoxGame::pool_of_radiance:
        return pool_damage;
    case GoldBoxGame::curse_of_the_azure_bonds:
        return curse_damage;
    case GoldBoxGame::secret_of_the_silver_blades:
        return secret_damage;
    case GoldBoxGame::gateway_to_the_savage_frontier:
        return gateway_damage;
    case GoldBoxGame::champions_of_krynn:
        return champions_damage;
    case GoldBoxGame::death_knights_of_krynn:
        return death_knights_damage;
    case GoldBoxGame::treasures_of_the_savage_frontier:
        return treasures_damage;
    case GoldBoxGame::pools_of_darkness:
        return darkness_damage;
    default:
        // The other games are played under their own rules alone.
        return {};
    }
}
} // namespace

std::optional<ScriptDamage> listed_damage(GoldBoxGame game, unsigned script, std::uint16_t address)
{
    const auto listed = damage_of(game);
    const auto found =
        std::ranges::find_if(listed,
                             [&](const Listed &call)
                             {
                                 return call.script == script && call.address == address;
                             });
    return found == listed.end() ? std::nullopt : std::optional{found->damage};
}

void log_hazard_rolls(TourSnapshot &snapshot, bool original,
                      const rules::HazardAttackResult &result, const rules::HazardAttack &hazard,
                      const std::string &name)
{
    if (result.natural)
    {
        snapshot.exploration_rolls.push_back(
            {"Hazard attack against {name}: d20 {die}, modifier {modifier}, total {total}, needs {target} or higher — {outcome}.",
             {{"name", name},
              {"die", std::to_string(result.natural)},
              {"modifier", std::to_string(result.total - result.natural)},
              {"total", std::to_string(result.total)},
              {"target", std::to_string(original ? 61 - result.armor_class : result.armor_class)},
              {"outcome",
               result.critical ? "critical hit"
               : result.hit    ? "hit"
                               : "miss",
               true}}});
    }
    if (result.save_natural)
    {
        static constexpr std::array original_types{"Paralysis, Poison or Death",
                                                   "Petrification or Polymorph",
                                                   "Rod, Staff or Wand", "Breath Weapon", "Spell"};
        static constexpr std::array abilities{"Strength",     "Dexterity", "Constitution",
                                              "Intelligence", "Wisdom",    "Charisma"};
        const auto *type =
            original && hazard.original_save >= 0 &&
                    static_cast<std::size_t>(hazard.original_save) < original_types.size()
                ? original_types[hazard.original_save]
                : abilities.at(static_cast<std::size_t>(hazard.save_ability));
        snapshot.exploration_rolls.push_back(
            {"{name}, {type} saving throw: d20 {die}, modifier {modifier}, total {total} vs {target} — {outcome}.",
             {{"name", name},
              {"type", type, true},
              {"die", std::to_string(result.save_natural)},
              {"modifier", std::to_string(result.save_total - result.save_natural)},
              {"total", std::to_string(result.save_total)},
              {"target", std::to_string(result.save_target)},
              {"outcome", result.saved ? "success" : "failure", true}}});
    }
    if (!result.damage_dice.empty())
    {
        snapshot.exploration_rolls.push_back({"Hazard damage against {name}",
                                              {{"name", name}},
                                              damage_dice_shown(result, hazard.sides)});
    }
    for (const int die : result.death_saves)
    {
        snapshot.exploration_rolls.push_back(
            {"{name}, death saving throw: d20 {die}, needs 10 or higher — {outcome}.",
             {{"name", name},
              {"die", std::to_string(die)},
              {"outcome", die >= 10 ? "success" : "failure", true}}});
    }
}

} // namespace opengold::por
