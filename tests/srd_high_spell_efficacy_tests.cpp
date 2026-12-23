#include "combat_fixture.h"
#include "opengold/campaign_party.h"
#include "opengold/character.h"
#include "opengold/dice.h"
#include "opengold/ecl_party_host.h"
#include "opengold/scroll_key.h"
#include "opengold/srd5.h"
#include "spell_table.h"
#include "status_effects.h"
#include "test_support.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

using namespace opengold;
using namespace opengold::rules;
namespace fx = opengold::srd5::detail;

// Efficacy tests for the SRD 5.2.1 spells of level two and higher: each casts
// the spell through the rules and checks what it does to the numbers of the
// fight. The expected numbers are the SRD's, with the adaptations that
// docs/FEATS-GUIDE.md records.
namespace
{
const auto root = std::filesystem::path(OPENGOLD_SOURCE_DIR);

using opengold::test::check;
using opengold::test::logged;

constexpr std::array<std::string_view, 6> ability_names{"Strength",     "Dexterity", "Constitution",
                                                        "Intelligence", "Wisdom",    "Charisma"};

// The spells the test casters know, in the pools a creature row allows. A
// creature casts at the spell's own level and adds nothing to its damage.
constexpr std::string_view innate_spells =
    "innate {} A 15 action shatter moonbeam flaming_sphere fireball lightning_bolt call_lightning "
    "wind_wall spirit_guardians blight ice_storm vitriolic_sphere wall_of_fire flame_strike web\n"
    "innate {} B 15 action insect_plague cone_of_cold cloudkill blade_barrier harm sunbeam "
    "chain_lightning circle_of_death freezing_sphere wall_of_ice wall_of_thorns invisibility\n"
    "innate {} C 15 action fire_storm finger_of_death conjure_celestial sunburst incendiary_cloud "
    "tsunami befuddlement mind_spike conjure_woodland_beings phantasmal_killer disintegrate "
    "guardian_of_faith\n"
    "innate {} D 15 action banishment sleet_storm charm_monster flesh_to_stone fear "
    "ray_of_sickness hold_monster\n";

// The rows of a creature that knows them all, its spell save DC 8 + `casting`.
std::string caster_rows(const std::string &name, int casting, int save_bonus)
{
    const std::string bonus = " " + std::to_string(save_bonus);
    std::string rows = "creature " + name + " 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 " +
                       std::to_string(casting) + " 3 0\nsaves " + name;
    for (std::size_t ability = 0; ability < ability_names.size(); ++ability)
    {
        rows += bonus;
    }
    rows += "\n" + std::string(innate_spells);
    for (auto at = rows.find("{}"); at != std::string::npos; at = rows.find("{}"))
    {
        rows.replace(at, 2, name);
    }
    return rows;
}

// A creature whose save bonus is `chosen` for one ability and -10, which never
// reaches DC 18, for the rest: "<prefix>_0" for Strength to "<prefix>_5".
std::string one_save_rows(const std::string &prefix, int chosen)
{
    std::string rows;
    for (std::size_t able = 0; able < ability_names.size(); ++able)
    {
        const auto name = prefix + "_" + std::to_string(able);
        rows +=
            "creature " + name + " 1 1000 -10 30 30 1 2 30 0 0 0 0 0 0 0 0 0 1 0\nsaves " + name;
        for (std::size_t ability = 0; ability < ability_names.size(); ++ability)
        {
            rows += " " + std::to_string(ability == able ? chosen : -10);
        }
        rows += "\n";
    }
    return rows;
}

// The SRD rules plus the test creatures, all with AC 1 and 1000 Hit Points so
// that every attack but a natural 1 hits and nothing dies:
// - weak fails every saving throw, and strong succeeds on every one;
// - brute, clubber and archer hit for 31 or 32 (1d2 + 30) Slashing,
//   Bludgeoning and Piercing, the archer at range too;
// - plated and firm_plated wear metal armor, and only firm_plated saves;
// - caster's spells have DC 18, a hero's at level 15; rival's DC 38 beats
//   every hero; firm_caster is a caster that succeeds on every save;
// - apt_N succeeds only on ability N's saves, and even_N on half of them.
const RulesModule &test_rules()
{
    static const std::unique_ptr<RulesModule> rules = []
    {
        std::ifstream in(root / "data/rules/srd-5.2.1/combat.rules");
        return srd5::parse_content(
            std::string{std::istreambuf_iterator<char>(in), {}} +
            "\ncreature weak 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
            "saves weak -10 -10 -10 -10 -10 -10\n"
            "creature strong 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
            "saves strong 30 30 30 30 30 30\n"
            "creature brute 1 1000 -10 30 30 1 2 30 0 0 0 0 0 0 0 0 0 1 0\n"
            "saves brute -10 -10 -10 -10 -10 -10\n"
            "damage_types brute slashing piercing\n"
            "creature clubber 1 1000 -10 30 30 1 2 30 0 0 0 0 0 0 0 0 0 1 0\n"
            "damage_types clubber bludgeoning piercing\n"
            "creature archer 1 1000 -10 30 30 1 2 30 30 1 2 30 80 320 0 0 0 1 0\n"
            "damage_types archer piercing piercing\n"
            "creature plated 1 1000 -10 30 30 1 2 30 0 0 0 0 0 0 0 0 0 1 0\n"
            "saves plated -10 -10 -10 -10 -10 -10\n"
            "equipment plated metal_armor test plate\n"
            "creature firm_plated 1 1000 -10 30 30 1 2 30 0 0 0 0 0 0 0 0 0 1 0\n"
            "saves firm_plated 30 30 30 30 30 30\n"
            "equipment firm_plated metal_armor test plate\n" +
            caster_rows("caster", 10, -10) + caster_rows("firm_caster", 10, 30) +
            caster_rows("rival", 30, -10) + one_save_rows("apt", 30) + one_save_rows("even", 7));
    }();
    return *rules;
}

CharacterDraft draft(const std::string &klass)
{
    CharacterDraft d;
    d.race = "human";
    d.gender = "female";
    d.character_class = klass;
    d.background = "sage";
    d.alignment = "neutral_good";
    d.name = klass;
    d.rolled = true;
    for (auto &roll : d.rolls)
    {
        roll = {{6, 5, 4, 1}, 3};
    }
    if (klass == "wizard")
    {
        d.rolls[3] = {{6, 6, 6, 1}, 3};
        d.cantrips = std::vector<std::string>{"fire_bolt", "ray_of_frost", "chill_touch"};
        const std::vector<std::string> book{"magic_missile", "burning_hands", "shield",
                                            "mage_armor",    "false_life",    "thunderwave"};
        d.spells = SpellChoices{
            {{"spellbook:1", book}}, std::vector<std::string>{"magic_missile"}, {}, {}};
        d.training = {{"class:wizard", {"medicine", "nature"}}};
    }
    else if (klass == "cleric")
    {
        d.background = "acolyte";
        d.rolls[4] = {{6, 6, 6, 1}, 3};
        d.cantrips = std::vector<std::string>{"sacred_flame", "spare_the_dying", "resistance"};
        d.spells = SpellChoices{{}, std::vector<std::string>{"cure_wounds"}, {}, {}};
        d.training = {{"class:cleric", {"medicine", "persuasion"}},
                      {"class:cleric:divine_order", {"protector"}}};
    }
    else if (klass == "druid")
    {
        d.rolls[4] = {{6, 6, 6, 1}, 3};
        d.cantrips = std::vector<std::string>{"produce_flame", "shillelagh"};
        d.spells = SpellChoices{
            {},
            std::vector<std::string>{"cure_wounds", "entangle", "faerie_fire", "thunderwave"},
            {},
            {}};
        d.training = {{"class:druid", {"nature", "medicine"}},
                      {"class:druid:primal_order", {"warden"}}};
    }
    else
    {
        d.background = "acolyte";
        d.alignment = "lawful_good";
        d.rolls[0] = {{6, 6, 6, 1}, 3};
        d.spells =
            SpellChoices{{}, std::vector<std::string>{"cure_wounds", "searing_smite"}, {}, {}};
    }
    return d;
}

// A Wizard, Cleric, Druid or Paladin of the level, through the rules' default
// level-ups. Built once for each class and level: a fight needs only its sheet.
const Character &hero(const std::string &klass, unsigned level)
{
    static std::map<std::pair<std::string, unsigned>, Character> built;
    const auto key = std::pair{klass, level};
    if (const auto found = built.find(key); found != built.end())
    {
        return found->second;
    }
    Character made(*srd5::character_rules(), draft(klass), {});
    VitalState life{made.sheet().hit_points, false, {}};
    while (made.sheet().level < static_cast<int>(level))
    {
        check(made.advance(test_rules(), life, test_rules().default_advancement(made.sheet())),
              "An ordinary level-up");
    }
    return built.emplace(key, std::move(made)).first->second;
}

// A Wizard casts only what its book holds: each spell not in it replaces one
// of the latest the Wizard learned, the first spell the latest of all, so the
// highest spell goes first.
void write_in_book(CharacterSheet &sheet, const std::vector<std::string> &spells)
{
    const auto holds = [&](const std::string &spell)
    {
        return std::any_of(sheet.grants.begin(), sheet.grants.end(),
                           [&](const auto &grant)
                           {
                               return grant.id == "spell:" + spell;
                           });
    };
    auto entry = sheet.grants.rbegin();
    for (const auto &spell : spells)
    {
        if (holds(spell))
        {
            continue;
        }
        const auto replaceable = [&](const auto &grant)
        {
            return grant.id.starts_with("spell:") &&
                   grant.source_id == "class:wizard:spellcasting" &&
                   grant.choices.contains("access") && grant.choices.at("access") == "spellbook" &&
                   std::find(spells.begin(), spells.end(), grant.id.substr(6)) == spells.end();
        };
        entry = std::find_if(entry, sheet.grants.rend(), replaceable);
        check(entry != sheet.grants.rend(), "A book entry to replace");
        std::erase(sheet.prepared_spells, entry->id.substr(6));
        entry->id = "spell:" + spell;
    }
}

// The hero's sheet with `spells` prepared in place of its first ones.
CharacterSheet preparing(const std::string &klass, unsigned level,
                         const std::vector<std::string> &spells)
{
    auto sheet = hero(klass, level).sheet();
    if (klass == "wizard")
    {
        write_in_book(sheet, spells);
    }
    auto &prepared = sheet.prepared_spells;
    for (const auto &spell : spells)
    {
        std::erase(prepared, spell);
    }
    for (std::size_t next = 0; next < spells.size(); ++next)
    {
        if (next < prepared.size())
        {
            prepared[next] = spells[next];
        }
        else
        {
            prepared.push_back(spells[next]);
        }
    }
    return sheet;
}

Participant party_member(EntityId id, const CharacterSheet &sheet, Cell cell,
                         std::optional<VitalState> state = {})
{
    const std::vector<std::string> gear{"quarterstaff"};
    return {id,
            "campaign-character",
            sheet.name,
            Side::party,
            cell,
            test_rules().character_profile(sheet, gear).data,
            std::move(state)};
}

Participant foe(EntityId id, std::string kind, Cell cell)
{
    return {id, std::move(kind), "Foe " + std::to_string(id), Side::opposition, cell};
}

// A creature of the rules' own on the party's side.
Participant ally(EntityId id, std::string kind, Cell cell)
{
    return {id, std::move(kind), "Ally " + std::to_string(id), Side::party, cell};
}

bool offered(const CombatSession &c, std::string_view verb, EntityId target = 0)
{
    const auto commands = c.legal_commands();
    return std::any_of(commands.begin(), commands.end(),
                       [&](const auto &command)
                       {
                           return command.verb == verb && (!target || command.target == target);
                       });
}

bool submit(CombatSession &c, std::string_view verb, EntityId target = 0)
{
    for (const auto &command : c.legal_commands())
    {
        if (command.verb == verb && (!target || command.target == target))
        {
            return c.submit(command);
        }
    }
    return false;
}

bool submit_cell(CombatSession &c, std::string_view verb, Cell cell)
{
    for (const auto &command : c.legal_commands())
    {
        if (command.verb == verb && command.destination == cell)
        {
            return c.submit(command);
        }
    }
    return false;
}

// Casts an area spell at a square.
bool cast_at(CombatSession &c, std::string_view verb, Cell center)
{
    return submit(c, verb) && submit_cell(c, "area_move", center) && submit(c, "area_cast");
}

void to_turn(CombatSession &c, EntityId id)
{
    for (unsigned turns = 0; c.snapshot().actor != id && turns < 24; ++turns)
    {
        check(submit(c, "end") || submit(c, "decline"), "End a turn");
    }
    check(c.snapshot().actor == id, "Reach the turn");
}

// A fight on an open 16 by 9 field, on the turn of combatant 1.
std::unique_ptr<CombatSession> fight(std::vector<Participant> participants, std::uint64_t seed = 1)
{
    const Encounter encounter{{16, 9, std::vector<Terrain>(144)}, std::move(participants)};
    auto c = test_rules().create(encounter, seed);
    to_turn(*c, 1);
    return c;
}

CombatantView unit(const CombatSession &c, EntityId id)
{
    for (const auto &combatant : c.snapshot().combatants)
    {
        if (combatant.id == id)
        {
            return combatant;
        }
    }
    throw std::runtime_error("Missing combatant");
}

int hit_points(const CombatSession &c, EntityId id)
{
    return unit(c, id).hit_points;
}

// The lasting effects on a combatant, as its saved state holds them.
fx::EffectState effects(const VitalState &state)
{
    const auto at = state.resources.find(fx::effects_magic);
    if (at == std::string::npos)
    {
        return {};
    }
    std::istringstream in(state.resources.substr(at));
    return fx::read_effects(in);
}

bool has_effect(const CombatSession &c, EntityId id, fx::EffectKind kind)
{
    return fx::has_effect(effects(unit(c, id).persistent), kind);
}

bool concentrating(const CombatSession &c, EntityId id)
{
    return unit(c, id).status.find("Concentrating") != std::string::npos;
}

// Spell slots of a level left: the saved state lists them after its tag and
// Second Winds.
unsigned slots(const VitalState &state, unsigned level)
{
    std::istringstream in(state.resources);
    std::string tag;
    unsigned winds{}, count{};
    in >> tag >> winds;
    for (unsigned n = 1; n <= level; ++n)
    {
        in >> count;
    }
    return count;
}

// How much damage of a type ("Fire", or any with "") the log says the
// combatant took, from log line `since` on.
int damage_logged(const CombatSession &c, EntityId id, std::string_view type, std::size_t since = 0)
{
    const auto taker = unit(c, id).name + " takes ";
    const auto ending = type.empty() ? std::string(" damage") : " " + std::string(type) + " damage";
    int total = 0;
    const auto log = c.snapshot().log();
    for (auto line = since; line < log.size(); ++line)
    {
        const auto at = log[line].find(taker);
        if (at != std::string::npos && log[line].find(ending, at) != std::string::npos)
        {
            total += std::stoi(log[line].substr(at + taker.size()));
        }
    }
    return total;
}

struct SaveRoll
{
    int natural{};
    bool success{};
};

// The combatant's latest save with the ability, from the log.
SaveRoll latest_save(const CombatSession &c, EntityId id, Ability ability)
{
    const std::string name(ability_names[static_cast<unsigned>(ability)]);
    const auto roll = unit(c, id).name + " " + name + " save: d20 ";
    const auto log = c.snapshot().log();
    const auto line = std::find_if(log.rbegin(), log.rend(),
                                   [&](const auto &entry)
                                   {
                                       return entry.starts_with(roll);
                                   });
    check(line != log.rend(), "A " + name + " save was rolled");
    return {std::stoi(line->substr(roll.size())), line->find("(success)") != std::string::npos};
}

// Attacks on the attacker's turn, or the next one once it has acted, the target
// declining any reaction, and returns the log's line of the attack roll.
std::string attack(CombatSession &c, EntityId attacker, EntityId target,
                   std::string_view verb = "melee")
{
    to_turn(c, attacker);
    if (!offered(c, verb, target))
    {
        check(submit(c, "end"), "End the attacker's turn");
        to_turn(c, attacker);
    }
    const auto before = c.snapshot().log().size();
    check(submit(c, verb, target), unit(c, attacker).name + " is offered the attack on " +
                                       unit(c, target).name + ": " + unit(c, attacker).status);
    while (submit(c, "decline"))
    {
    }
    const auto roll = " -> " + unit(c, target).name + ": d20 ";
    const auto log = c.snapshot().log();
    for (auto line = before; line < log.size(); ++line)
    {
        if (log[line].find(roll) != std::string::npos)
        {
            return log[line];
        }
    }
    throw std::runtime_error("No attack roll was logged");
}

bool with_advantage(const std::string &attack_line)
{
    return attack_line.find("(advantage)") != std::string::npos;
}

bool with_disadvantage(const std::string &attack_line)
{
    return attack_line.find("(disadvantage)") != std::string::npos;
}

// The Hit Points an attack on the attacker's next turn costs the target; none
// when it misses, as it does on a natural 1.
std::optional<int> hit(CombatSession &c, EntityId attacker, EntityId target,
                       std::string_view verb = "melee")
{
    to_turn(c, attacker);
    const int before = hit_points(c, target);
    const auto line = attack(c, attacker, target, verb);
    if (line.find(" hits ") == std::string::npos)
    {
        return std::nullopt;
    }
    return before - hit_points(c, target);
}

// Dice as a rules text writes them, for checking many rolls of them.
struct ExpectedDice
{
    int count{}, sides{}, bonus{};
};

// Checks that the rolls stay within the dice's bounds and average what the
// dice do, within four standard deviations: enough to tell 8d6 from 9d6.
void check_rolls(const std::vector<int> &rolls, const ExpectedDice &dice, const std::string &what)
{
    check(!rolls.empty(), what + " was rolled");
    double sum = 0;
    for (const int roll : rolls)
    {
        check(roll >= dice.count + dice.bonus && roll <= dice.count * dice.sides + dice.bonus,
              what + " rolled " + std::to_string(roll) + ", outside its dice");
        sum += roll;
    }
    const auto count = static_cast<double>(rolls.size());
    const double mean = dice.count * (dice.sides + 1) / 2.0 + dice.bonus;
    const double variance = dice.count * (dice.sides * dice.sides - 1) / 12.0;
    check(std::abs(sum / count - mean) <= 4 * std::sqrt(variance / count),
          what + " averaged " + std::to_string(sum / count) + ", not " + std::to_string(mean));
}

// How a spell of the damage tables reaches the creature at `target_cell`.
enum class Cast
{
    on_square,   // aimed at the creature's square
    on_creature, // cast at the creature
    around,      // cast on the caster; it strikes as the creature's turn ends
    beside       // appears beside the creature; it strikes as its turn ends
};

constexpr Cell target_cell{6, 4};
constexpr std::uint64_t damage_seeds = 60;

// Where the caster stands: outside every area aimed at the creature, or near
// enough for the spirits around it to reach the creature.
constexpr Cell caster_cell(Cast how)
{
    if (how == Cast::around)
    {
        return {4, 4};
    }
    return {0, 4};
}

void cast_damage(CombatSession &c, const std::string &verb, Cast how)
{
    bool cast = false;
    switch (how)
    {
    case Cast::on_square:
        cast = cast_at(c, verb, target_cell);
        break;
    case Cast::on_creature:
        cast = submit(c, verb, 2) && (!c.snapshot().spell_targeting || submit(c, "spell_cast"));
        break;
    case Cast::around:
        cast = submit(c, verb, 1);
        break;
    case Cast::beside:
        // On the creature's far side, clear of the caster.
        cast = cast_at(c, verb, {target_cell.x + 1, target_cell.y});
        break;
    }
    check(cast, "Cast " + verb);
    if (how == Cast::around || how == Cast::beside)
    {
        to_turn(c, 2);
        check(submit(c, "end"), "End the creature's turn");
    }
}

// SRD 5.2.1's spells of level two and higher that deal damage on a failed save
// and half as much on a successful one, at their own level.
struct SavedDamage
{
    std::string_view spell, damage_type;
    ExpectedDice dice;
    Ability save;
    Cast how{Cast::on_square};
};

constexpr std::array saved_damage{
    SavedDamage{"shatter", "Thunder", {3, 8}, Ability::constitution},
    SavedDamage{"moonbeam", "Radiant", {2, 10}, Ability::constitution},
    SavedDamage{"flaming_sphere", "Fire", {2, 6}, Ability::dexterity, Cast::beside},
    SavedDamage{"mind_spike", "Psychic", {3, 8}, Ability::wisdom, Cast::on_creature},
    SavedDamage{"fireball", "Fire", {8, 6}, Ability::dexterity},
    SavedDamage{"lightning_bolt", "Lightning", {8, 6}, Ability::dexterity},
    SavedDamage{"call_lightning", "Lightning", {3, 10}, Ability::dexterity},
    SavedDamage{"wind_wall_vertical", "Bludgeoning", {4, 8}, Ability::strength},
    SavedDamage{"spirit_guardians", "Radiant", {3, 8}, Ability::wisdom, Cast::around},
    SavedDamage{"blight", "Necrotic", {8, 8}, Ability::constitution, Cast::on_creature},
    SavedDamage{"ice_storm", "Bludgeoning", {2, 10}, Ability::dexterity},
    SavedDamage{"ice_storm", "Cold", {4, 6}, Ability::dexterity},
    SavedDamage{"vitriolic_sphere", "Acid", {10, 4}, Ability::dexterity},
    SavedDamage{"wall_of_fire_vertical_east", "Fire", {5, 8}, Ability::dexterity},
    SavedDamage{"phantasmal_killer", "Psychic", {4, 10}, Ability::wisdom, Cast::on_creature},
    SavedDamage{"conjure_woodland_beings", "Force", {5, 8}, Ability::wisdom, Cast::around},
    SavedDamage{"flame_strike", "Fire", {5, 6}, Ability::dexterity},
    SavedDamage{"flame_strike", "Radiant", {5, 6}, Ability::dexterity},
    SavedDamage{"insect_plague", "Piercing", {4, 10}, Ability::constitution},
    SavedDamage{"cone_of_cold", "Cold", {8, 8}, Ability::constitution},
    SavedDamage{"cloudkill", "Poison", {5, 8}, Ability::constitution},
    SavedDamage{"blade_barrier_vertical", "Force", {6, 10}, Ability::dexterity},
    SavedDamage{"harm", "Necrotic", {14, 6}, Ability::constitution, Cast::on_creature},
    SavedDamage{"sunbeam", "Radiant", {6, 8}, Ability::constitution},
    SavedDamage{"chain_lightning", "Lightning", {10, 8}, Ability::dexterity, Cast::on_creature},
    SavedDamage{"circle_of_death", "Necrotic", {8, 8}, Ability::constitution},
    SavedDamage{"freezing_sphere", "Cold", {10, 6}, Ability::constitution},
    SavedDamage{"wall_of_ice_vertical", "Cold", {10, 6}, Ability::dexterity},
    SavedDamage{"wall_of_thorns_vertical", "Piercing", {7, 8}, Ability::dexterity},
    SavedDamage{"fire_storm", "Fire", {7, 10}, Ability::dexterity},
    SavedDamage{
        "finger_of_death", "Necrotic", {7, 8, 30}, Ability::constitution, Cast::on_creature},
    SavedDamage{"conjure_celestial", "Radiant", {6, 12}, Ability::dexterity},
    SavedDamage{"sunburst", "Radiant", {12, 6}, Ability::constitution},
    SavedDamage{"incendiary_cloud", "Fire", {10, 8}, Ability::dexterity},
    SavedDamage{"tsunami_vertical", "Bludgeoning", {6, 10}, Ability::strength},
    SavedDamage{"befuddlement", "Psychic", {10, 12}, Ability::intelligence, Cast::on_creature}};

void save_for_half_damage()
{
    for (const auto &row : saved_damage)
    {
        const std::string spell(row.spell);
        // Succeeds on the named save only, so a save with another ability shows.
        const auto apt = "apt_" + std::to_string(static_cast<unsigned>(row.save));
        std::vector<int> rolls;
        for (std::uint64_t seed = 1; seed <= damage_seeds; ++seed)
        {
            const auto taken = [&](const std::string &kind)
            {
                auto c = fight({ally(1, "caster", caster_cell(row.how)), foe(2, kind, target_cell)},
                               seed);
                cast_damage(*c, spell + "_innate", row.how);
                check(1000 - hit_points(*c, 2) == damage_logged(*c, 2, ""),
                      spell + "'s damage comes off the Hit Points");
                return damage_logged(*c, 2, row.damage_type);
            };
            rolls.push_back(taken("weak"));
            // The dice's average needs all the seeds, the exact half only a few.
            check(seed > 10 || taken(apt) == rolls.back() / 2,
                  spell + " deals half the same roll on a successful " +
                      std::string(ability_names[static_cast<unsigned>(row.save)]) + " save");
        }
        check_rolls(rolls, row.dice, spell + "'s " + std::string(row.damage_type) + " damage");
    }
}

// The dice a slot above the spell's level adds. A Wizard of level 10 or more
// here is an Evoker, whose Empowered Evocation adds its Intelligence modifier
// (5) to an Evocation's damage.
struct HigherSlot
{
    std::string_view klass;
    unsigned level{};
    std::string_view spell;
    char slot{};
    std::string_view damage_type;
    ExpectedDice dice;
    Cast how{Cast::on_square};
    std::string_view form{}; // a wall's direction in the verb
};

constexpr std::array higher_slots{
    HigherSlot{"wizard", 9, "shatter", '4', "Thunder", {5, 8}},
    HigherSlot{"wizard", 9, "mind_spike", '3', "Psychic", {4, 8}, Cast::on_creature},
    HigherSlot{"wizard", 9, "fireball", '4', "Fire", {9, 6}},
    HigherSlot{"wizard", 9, "lightning_bolt", '5', "Lightning", {10, 6}},
    HigherSlot{"wizard", 9, "blight", '5', "Necrotic", {9, 8}, Cast::on_creature},
    HigherSlot{"wizard", 9, "ice_storm", '5', "Bludgeoning", {3, 10}},
    HigherSlot{"wizard", 9, "ice_storm", '5', "Cold", {4, 6}}, // does not grow
    HigherSlot{"wizard", 9, "vitriolic_sphere", '5', "Acid", {12, 4}},
    HigherSlot{"wizard", 9, "wall_of_fire", '5', "Fire", {6, 8}, Cast::on_square, "_vertical_east"},
    HigherSlot{"wizard", 9, "phantasmal_killer", '5', "Psychic", {5, 10}, Cast::on_creature},
    HigherSlot{"wizard", 15, "cloudkill", '6', "Poison", {6, 8}},
    HigherSlot{"wizard", 15, "circle_of_death", '7', "Necrotic", {10, 8}},
    HigherSlot{"wizard", 15, "freezing_sphere", '7', "Cold", {11, 6, 5}},
    HigherSlot{"wizard", 15, "wall_of_ice", '7', "Cold", {12, 6, 5}, Cast::on_square, "_vertical"},
    HigherSlot{"druid", 15, "call_lightning", '4', "Lightning", {4, 10}},
    HigherSlot{"druid", 15, "cone_of_cold", '6', "Cold", {9, 8}},
    HigherSlot{"druid", 15, "insect_plague", '6', "Piercing", {5, 10}},
    HigherSlot{
        "druid", 15, "wall_of_thorns", '7', "Piercing", {8, 8}, Cast::on_square, "_vertical"},
    HigherSlot{"cleric", 15, "spirit_guardians", '4', "Radiant", {4, 8}, Cast::around},
    HigherSlot{"cleric", 15, "flame_strike", '6', "Fire", {6, 6}},
    HigherSlot{"cleric", 15, "flame_strike", '6', "Radiant", {6, 6}},
    HigherSlot{"cleric", 15, "conjure_celestial", '8', "Radiant", {7, 12}}};

void higher_slots_add_dice()
{
    for (const auto &row : higher_slots)
    {
        const std::string spell(row.spell);
        const auto sheet = preparing(std::string(row.klass), row.level, {spell});
        const auto slot = static_cast<unsigned>(row.slot - '0');
        std::vector<int> rolls;
        for (std::uint64_t seed = 1; seed <= damage_seeds; ++seed)
        {
            auto c = fight(
                {party_member(1, sheet, caster_cell(row.how)), foe(2, "weak", target_cell)}, seed);
            const auto before = slots(unit(*c, 1).persistent, slot);
            cast_damage(*c, spell + std::string(row.form) + "_" + row.slot, row.how);
            check(slots(unit(*c, 1).persistent, slot) == before - 1, spell + " spends that slot");
            rolls.push_back(damage_logged(*c, 2, row.damage_type));
        }
        check_rolls(rolls, row.dice,
                    spell + "'s " + std::string(row.damage_type) + " damage from a level-" +
                        std::string(1, row.slot) + " slot");
    }
}

// Casts on a creature, letting the caster stop at one when it could take more.
void cast_on(CombatSession &c, const std::string &verb, EntityId target)
{
    check(submit(c, verb, target) && (!c.snapshot().spell_targeting || submit(c, "spell_cast")),
          "Cast " + verb);
}

// Shining Smite: 2d6 Radiant, one more die for each slot level above 2, and
// attack rolls against the creature have Advantage.
void shining_smite()
{
    const auto sheet = preparing("paladin", 9, {"shining_smite"});
    for (const auto &[verb, dice] :
         {std::pair{"shining_smite", ExpectedDice{2, 6}}, {"shining_smite_3", {3, 6}}})
    {
        std::vector<int> rolls;
        for (std::uint64_t seed = 1; seed <= damage_seeds; ++seed)
        {
            auto c = fight(
                {party_member(1, sheet, {4, 4}), foe(2, "weak", {5, 4}), ally(3, "brute", {6, 4})},
                seed);
            const auto line = attack(*c, 1, 2);
            // A Critical Hit doubles the smite's dice too.
            if (line.find(" hits ") == std::string::npos ||
                line.find("d20 20 ") != std::string::npos)
            {
                continue;
            }
            check(submit(*c, verb, 2), "Smite after the hit");
            rolls.push_back(damage_logged(*c, 2, "Radiant"));
            check(with_advantage(attack(*c, 3, 2)),
                  "Attack rolls against the shining creature have Advantage");
        }
        check_rolls(rolls, dice, std::string(verb) + "'s Radiant damage");
    }
}

void warding_bond_replaces_previous_links()
{
    const auto priest = preparing("cleric", 5, {"warding_bond"});
    auto c =
        fight({party_member(1, priest, {4, 4}), ally(2, "brute", {4, 5}), ally(3, "brute", {5, 4}),
               party_member(4, priest, {5, 5}), foe(5, "weak", {14, 4})});
    const auto bond = [&](EntityId who)
    {
        return has_effect(*c, who, fx::EffectKind::warding_bond);
    };
    const auto first_slots = slots(unit(*c, 1).persistent, 2);
    cast_on(*c, "warding_bond", 2);
    check(bond(2) && !bond(3), "The first bond belongs to the chosen ally");
    check(submit(*c, "end"), "Finish the first cast's turn");
    to_turn(*c, 1);
    cast_on(*c, "warding_bond", 3);
    check(!bond(2) && bond(3) && slots(unit(*c, 1).persistent, 2) == first_slots - 2,
          "Recasting moves the bond and spends exactly one slot each time");
    to_turn(*c, 4);
    const auto second_slots = slots(unit(*c, 4).persistent, 2);
    cast_on(*c, "warding_bond", 3);
    const auto held = effects(unit(*c, 3).persistent);
    const auto links = std::ranges::count_if(held.active,
                                             [](const auto &effect)
                                             {
                                                 return effect.kind == fx::EffectKind::warding_bond;
                                             });
    check(links == 1 &&
              std::ranges::any_of(held.active,
                                  [](const auto &effect)
                                  {
                                      return effect.kind == fx::EffectKind::warding_bond &&
                                             effect.source_actor == 4;
                                  }) &&
              slots(unit(*c, 4).persistent, 2) == second_slots - 1,
          "A second caster replaces the existing bond on the same ally");
}

// Protection from Poison ends the Poisoned condition of the creature touched.
void protection_from_poison()
{
    const auto sheet = preparing("cleric", 5, {"protection_from_poison"});
    const auto poisoned = [&]
    {
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "rival", {5, 4})});
        to_turn(*c, 2);
        cast_on(*c, "ray_of_sickness_innate", 1);
        check(has_effect(*c, 1, fx::EffectKind::poisoned), "The Cleric is Poisoned");
        to_turn(*c, 1);
        return c;
    };
    check(with_disadvantage(attack(*poisoned(), 1, 2)), "A Poisoned Cleric attacks poorly");
    const auto c = poisoned();
    cast_on(*c, "protection_from_poison", 1);
    check(!has_effect(*c, 1, fx::EffectKind::poisoned) &&
              unit(*c, 1).status.find("Poisoned") == std::string::npos,
          "Protection from Poison ends Poisoned");
}

// Silence: Immunity to Thunder damage inside its 20-foot sphere, while the
// Cleric concentrates.
void silence()
{
    const auto sheet = preparing("cleric", 5, {"silence", "bless"});
    auto c = fight({party_member(1, sheet, {0, 0}), ally(3, "weak", {4, 4}),
                    ally(4, "weak", {13, 4}), foe(2, "rival", {9, 8})},
                   1);
    check(cast_at(*c, "silence", {4, 4}), "Cast Silence");
    const auto shatter_costs = [&](EntityId id)
    {
        const int before = hit_points(*c, id);
        to_turn(*c, 2);
        check(cast_at(*c, "shatter_innate", unit(*c, id).cell), "The foe casts Shatter");
        return before - hit_points(*c, id);
    };
    check(shatter_costs(3) == 0, "Shatter does nothing inside the silence");
    to_turn(*c, 1);
    check(shatter_costs(4) >= 3, "Shatter hurts outside the silence");
    to_turn(*c, 1);
    cast_on(*c, "bless", 1);
    check(shatter_costs(3) >= 3, "Another Concentration spell ends the silence");
}

// The spells of `caster` that ask for each ability's save, one d20 each.
constexpr std::array<std::string_view, 6> saves_asked{
    "wind_wall_vertical_innate", "fireball_innate",   "shatter_innate",
    "befuddlement_innate",       "mind_spike_innate", "banishment_innate"};

// The creature's save against a spell the ally casts at it on its next turn.
SaveRoll save_against_ally(CombatSession &c, EntityId ally_id, EntityId target, Ability ability)
{
    to_turn(c, ally_id);
    const std::string verb(saves_asked[static_cast<unsigned>(ability)]);
    if (ability <= Ability::constitution)
    {
        check(cast_at(c, verb, unit(c, target).cell), "Cast " + verb);
    }
    else
    {
        cast_on(c, verb, target);
    }
    return latest_save(c, target, ability);
}

// Checks that `hindrance` gives Disadvantage on the ability's saves. The same
// seed rolls the same d20s after `other`, a hindrance that costs the same dice
// but leaves this save alone, so Disadvantage keeps the lower of that roll and
// one more: never above it, and often below.
void check_hinders_saves(const CharacterSheet &sheet, const std::string &hindrance,
                         const std::string &other, Ability ability)
{
    unsigned compared = 0, lower = 0;
    for (std::uint64_t seed = 1; seed <= 48; ++seed)
    {
        // None when the creature acts, and rolls, between the two casters.
        const auto natural_after = [&](const std::string &verb) -> std::optional<int>
        {
            auto c = fight(
                {party_member(1, sheet, {4, 4}), foe(2, "weak", {5, 4}), ally(3, "caster", {0, 8})},
                seed);
            cast_on(*c, verb, 2);
            check(submit(*c, "end"), "End the caster's turn");
            if (c->snapshot().actor != 3)
            {
                return std::nullopt;
            }
            return save_against_ally(*c, 3, 2, ability).natural;
        };
        const auto hindered = natural_after(hindrance), free = natural_after(other);
        if (hindered && free)
        {
            check(*hindered <= *free, hindrance + " gives Disadvantage on the save");
            ++compared;
            lower += *hindered < *free ? 1U : 0U;
        }
    }
    check(compared >= 8 && lower >= compared / 4,
          hindrance + " lowers the " + std::string(ability_names[static_cast<unsigned>(ability)]) +
              " saves");
}

// Ray of Enfeeblement on a creature that fails: each of its hits deals 1d8
// less, it has Disadvantage on Strength saves, and a successful save at the
// end of one of its turns ends the spell.
void ray_of_enfeeblement()
{
    const auto sheet = preparing("wizard", 5, {"bestow_curse", "ray_of_enfeeblement"});
    std::vector<int> reductions;
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        auto c = fight(
            {party_member(1, sheet, {4, 4}), ally(3, "weak", {6, 4}), foe(2, "brute", {5, 4})},
            seed);
        cast_on(*c, "ray_of_enfeeblement", 2);
        if (const auto dealt = hit(*c, 2, 3))
        {
            check(*dealt >= 31 - 8 && *dealt <= 32 - 1, "An enfeebled hit deals 1d8 less");
            reductions.push_back(32 - *dealt);
        }
    }
    check(*std::max_element(reductions.begin(), reductions.end()) >= 7 &&
              *std::min_element(reductions.begin(), reductions.end()) <= 2,
          "The reduction is rolled");

    check_hinders_saves(sheet, "ray_of_enfeeblement", "bestow_curse_dexterity", Ability::strength);

    unsigned ended = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "even_2", {5, 4})}, seed);
        cast_on(*c, "ray_of_enfeeblement", 2);
        if (!has_effect(*c, 2, fx::EffectKind::enfeebled))
        {
            continue;
        }
        to_turn(*c, 2);
        check(submit(*c, "end"), "End the enfeebled creature's turn");
        const bool saved = latest_save(*c, 2, Ability::constitution).success;
        check(has_effect(*c, 2, fx::EffectKind::enfeebled) != saved,
              "The save at the end of its turn decides whether it stays enfeebled");
        ended += saved ? 1U : 0U;
    }
    check(ended > 0, "A creature shakes off the ray");
}

// Heat Metal: a failed Constitution save gives Disadvantage on attack rolls
// until the start of the caster's next turn; the worn armor cannot be dropped.
void heat_metal()
{
    const auto sheet = preparing("druid", 5, {"heat_metal"});
    for (const auto &[kind, fails] : {std::pair{"plated", true}, {"firm_plated", false}})
    {
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, kind, {5, 4})});
        cast_on(*c, "heat_metal", 2);
        const int burn = damage_logged(*c, 2, "Fire");
        check(burn >= 2 && burn <= 16, "The metal deals 2d8 Fire whatever the save");
        check(with_disadvantage(attack(*c, 2, 1)) == fails,
              "Only a failed save gives Disadvantage on attack rolls");
        to_turn(*c, 1);
        check(!with_disadvantage(attack(*c, 2, 1)), "It ends as the Druid's next turn starts");
    }
}

// Enhance Ability, on the original's Strength scrolls: Advantage on Strength
// checks, for one more creature from a slot one level higher.
void enhance_ability()
{
    const auto webbed = [](const std::string &scroll)
    {
        auto reader = party_member(1, hero("wizard", 5).sheet(), {4, 4});
        if (!scroll.empty())
        {
            reader.inventory.push_back({7, scroll, 1});
        }
        auto c = fight({std::move(reader), party_member(3, hero("cleric", 5).sheet(), {4, 5}),
                        foe(2, "rival", {12, 4})});
        return c;
    };
    const auto escape_has_advantage = [](CombatSession &c, EntityId id)
    {
        to_turn(c, 2);
        check(cast_at(c, "web_innate", {4, 4}), "The foe casts Web");
        to_turn(c, id);
        check(submit(c, "escape"), "Try to break free");
        const auto log = c.snapshot().log();
        return std::any_of(log.begin(), log.end(),
                           [](const auto &line)
                           {
                               return line.find("Athletics check") != std::string::npos &&
                                      line.find("(advantage)") != std::string::npos;
                           });
    };
    const auto plain = webbed("");
    check(!escape_has_advantage(*plain, 1), "A plain Strength check has no Advantage");

    const auto enhanced = webbed("scroll:arcane:enhance_ability");
    cast_on(*enhanced, "enhance_ability_scroll", 1);
    check(escape_has_advantage(*enhanced, 1), "Enhance Ability gives Advantage on it");

    const auto both = webbed("scroll:arcane:enhance_ability@3");
    check(submit(*both, "enhance_ability_scroll_3", 1) &&
              submit(*both, "enhance_ability_scroll_3", 3),
          "A level-3 slot takes a second creature");
    check(escape_has_advantage(*both, 3), "The second creature is enhanced too");
}

// Find Traps prepared by a Cleric spends its level-2 slot.
void find_traps_spends_its_slot()
{
    Character priest = hero("cleric", 2);
    VitalState life{priest.sheet().hit_points, false, {}};
    auto choice = test_rules().default_advancement(priest.sheet());
    choice.spells.back() = "find_traps";
    check(priest.advance(test_rules(), life, choice), "The Cleric prepares Find Traps");
    CampaignParty party(srd5::load(root / "data/rules/srd-5.2.1/combat.rules"),
                        GoldBoxGame::pool_of_radiance);
    const auto id = party.add_pc(priest);
    party.use_camp_action(id, id, "find_traps");
    check(slots(party.member(id).vitals, 2) == 1 && slots(party.member(id).vitals, 1) == 4,
          "Find Traps spends one level-2 slot");
}

// A prepared Find Traps lasts 30 minutes, as one read from a scroll does.
void prepared_find_traps()
{
    Character priest = hero("cleric", 2);
    VitalState life{priest.sheet().hit_points, false, {}};
    auto choice = test_rules().default_advancement(priest.sheet());
    choice.spells.back() = "find_traps";
    check(priest.advance(test_rules(), life, choice), "The Cleric prepares Find Traps");
    CampaignParty party(srd5::load(root / "data/rules/srd-5.2.1/combat.rules"),
                        GoldBoxGame::pool_of_radiance);
    const auto id = party.add_pc(priest);
    party.use_camp_action(id, id, "find_traps");
    party.advance_time(std::chrono::minutes{29});
    check(party.finding_traps(), "The party finds traps");
    party.advance_time(std::chrono::minutes{1});
    check(!party.finding_traps(), "Find Traps ends after 30 minutes");
}

// A Wizard with Friends, Read Magic and a level-2 slot casts them in camp:
// Friends raises the caster's Charisma by 2d4, to at most 25, for six minutes,
// and Read Magic reveals the caster's scrolls.
void prepared_friends_and_read_magic()
{
    auto choices = draft("wizard");
    choices.spells = SpellChoices{
        {{"spellbook:1",
          {"friends", "read_magic", "shield", "mage_armor", "false_life", "thunderwave"}}},
        std::vector<std::string>{"friends", "read_magic"},
        {},
        {}};
    Character mage(*srd5::character_rules(), choices, {});
    VitalState life{mage.sheet().hit_points, false, {}};
    while (mage.sheet().level < 3)
    {
        check(mage.advance(test_rules(), life, test_rules().default_advancement(mage.sheet())),
              "An ordinary level-up");
    }
    for (const std::string slot : {"", "_2"})
    {
        CampaignParty party(srd5::load(root / "data/rules/srd-5.2.1/combat.rules"),
                            GoldBoxGame::pool_of_radiance);
        const auto id = party.add_pc(mage);
        // A level-2 slot casts them once the four of level 1 are gone.
        for (unsigned spent = 0; !slot.empty() && spent < 4; ++spent)
        {
            party.use_camp_action(id, id, "read_magic");
        }
        const int charisma = party.reaction_charisma(id);
        party.use_camp_action(id, id, "friends" + slot);
        const int raised = party.reaction_charisma(id) - charisma;
        check(raised >= 2 && raised <= 8, "Friends" + slot + " raises Charisma by 2d4");
        party.advance_time(std::chrono::minutes{6});
        check(party.reaction_charisma(id) == charisma, "Friends ends after six minutes");

        por::Equipment scroll;
        scroll.stored.type = 61; // a magic-user's scroll
        scroll.stored.magic_bonus = 1;
        scroll.stored.effect_codes = {47, 0, 0}; // the original's Fireball
        scroll.stored.stack_size = 1;
        scroll.stored.name_components = {0, 1, 2};
        scroll.stored.hidden_name_words = 6;
        check(party.award_loot({}, {scroll}, "test:read-magic"), "Collect the scroll");
        const auto unread = [&]
        {
            const auto &reader = party.member(id);
            const auto key = rules_definition(reader, reader.character.inventory().items().back());
            return rules::parse_scroll_key(key)->unidentified;
        };
        check(unread(), "The scroll is hidden");
        party.use_camp_action(id, id, "read_magic" + slot);
        check(!unread(), "Read Magic" + slot + " reveals the scroll");
    }
}

// Find Traps read from a scroll: for 30 minutes the scripts' check for the
// original's effect 19 finds it on the party.
void find_traps()
{
    CampaignParty party(srd5::load(root / "data/rules/srd-5.2.1/combat.rules"),
                        GoldBoxGame::pool_of_radiance);
    const auto id = party.add_pc(hero("cleric", 3));
    por::Equipment scroll;
    scroll.stored.type = 62; // a clerical scroll
    scroll.stored.magic_bonus = 1;
    scroll.stored.effect_codes = {22, 0, 0}; // the original's Find Traps
    scroll.stored.stack_size = 1;
    check(party.award_loot({}, {scroll}, "test:find-traps"), "Collect the scroll");
    const auto script_finds_traps = [&]
    {
        constexpr unsigned find_traps_effect = 19;
        return por::check_party(party, por::EclAddress{0}, find_traps_effect)[3] == 1;
    };
    check(!script_finds_traps(), "No Find Traps yet");
    party.read_scroll(id, party.member(id).character.inventory().items().back().id, id,
                      "0:find_traps");
    party.advance_time(std::chrono::minutes{29});
    check(script_finds_traps(), "The scripts see Find Traps");
    party.advance_time(std::chrono::minutes{1});
    check(!script_finds_traps(), "Find Traps ends after 30 minutes");
}

// The Hit Points a spell the rival casts at the first combatant costs it.
int rivals_spell_costs(CombatSession &c, std::string_view spell)
{
    const auto verb = std::string(spell) + "_innate";
    const int before = hit_points(c, 1);
    to_turn(c, 2);
    if (offered(c, verb, 1))
    {
        cast_on(c, verb, 1);
    }
    else
    {
        check(cast_at(c, verb, unit(c, 1).cell), "The rival casts " + verb);
    }
    return before - hit_points(c, 1);
}

// Protection from Energy: damage of the chosen type is halved, and of no other.
void protection_from_energy()
{
    // Each type with a spell that deals it.
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 5> attacks{
        {{"acid", "vitriolic_sphere"},
         {"cold", "cone_of_cold"},
         {"fire", "fireball"},
         {"lightning", "lightning_bolt"},
         {"thunder", "shatter"}}};
    const auto sheet = preparing("cleric", 15, {"protection_from_energy"});
    for (std::size_t n = 0; n < attacks.size(); ++n)
    {
        const auto damage_under = [&](std::string_view ward)
        {
            auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "rival", {12, 4})}, 2);
            cast_on(*c, "protection_from_energy_" + std::string(ward), 1);
            return rivals_spell_costs(*c, attacks[n].second);
        };
        const int full = damage_under(attacks[(n + 1) % attacks.size()].first);
        check(full > 1 && damage_under(attacks[n].first) == full / 2,
              "Protection from Energy halves " + std::string(attacks[n].first) + " damage alone");
    }
}

// Stoneskin halves Bludgeoning, Piercing and Slashing damage, and no other.
void stoneskin()
{
    const auto sheet = preparing("wizard", 15, {"stoneskin"});
    for (const auto *kind : {"clubber", "archer", "brute"})
    {
        unsigned hits = 0;
        for (std::uint64_t seed = 1; seed <= 4; ++seed)
        {
            auto c = fight({party_member(1, sheet, {4, 4}), foe(2, kind, {5, 4})}, seed);
            cast_on(*c, "stoneskin", 1);
            if (const auto dealt = hit(*c, 2, 1))
            {
                check(*dealt == 31 / 2 || *dealt == 32 / 2,
                      std::string("Stoneskin halves the hit of the ") + kind);
                ++hits;
            }
        }
        check(hits > 0, "An attack hits");
    }
    const auto fireball_costs = [&](bool stony)
    {
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "rival", {12, 4})}, 2);
        if (stony)
        {
            cast_on(*c, "stoneskin", 1);
        }
        return rivals_spell_costs(*c, "fireball");
    };
    check(fireball_costs(true) == fireball_costs(false), "Stoneskin does not resist Fire");
}

// Bestow Curse on one ability: Disadvantage on that ability's saves.
void bestow_curse_on_an_ability()
{
    const auto sheet = preparing("cleric", 5, {"bestow_curse"});
    static constexpr std::array<std::string_view, 6> abilities{
        "strength", "dexterity", "constitution", "intelligence", "wisdom", "charisma"};
    for (std::size_t n = 0; n < abilities.size(); ++n)
    {
        check_hinders_saves(sheet, "bestow_curse_" + std::string(abilities[n]),
                            "bestow_curse_" + std::string(abilities[(n + 1) % abilities.size()]),
                            static_cast<Ability>(n));
    }
}

// Bestow Curse's other two curses: Disadvantage on attacks against the caster
// alone, and a Wisdom save each turn or only the Dodge action.
void bestow_curse_on_the_turn()
{
    const auto sheet = preparing("cleric", 5, {"bestow_curse"});
    for (const EntityId target : {1U, 3U})
    {
        auto c = fight(
            {party_member(1, sheet, {4, 4}), foe(2, "brute", {5, 4}), ally(3, "weak", {6, 4})});
        cast_on(*c, "bestow_curse_attacks", 2);
        check(with_disadvantage(attack(*c, 2, target)) == (target == 1),
              "The cursed creature attacks only the Cleric with Disadvantage");
    }

    unsigned forced = 0, free = 0;
    for (std::uint64_t seed = 1; seed <= 30; ++seed)
    {
        auto c = fight(
            {party_member(1, sheet, {4, 4}), foe(2, "even_4", {5, 4}), ally(3, "brute", {6, 4})},
            seed);
        cast_on(*c, "bestow_curse_dodge", 2);
        if (!has_effect(*c, 2, fx::EffectKind::cursed))
        {
            continue;
        }
        to_turn(*c, 2);
        const bool saved = latest_save(*c, 2, Ability::wisdom).success;
        check(offered(*c, "melee", 1) == saved,
              "The curse's save decides whether it may do more than Dodge");
        check(with_disadvantage(attack(*c, 3, 2)) != saved, "Forced to Dodge, it is hard to hit");
        (saved ? free : forced) += 1;
    }
    check(forced > 0 && free > 0, "The curse's save goes both ways");
}

// Sleet Storm: a creature starting its turn in it that fails a Dexterity save
// falls Prone and loses Concentration.
void sleet_storm()
{
    for (const auto &[kind, fails] : {std::pair{"rival", true}, {"firm_caster", false}})
    {
        auto c = fight({ally(1, "caster", {0, 0}), ally(3, "weak", {4, 7}), foe(2, kind, {10, 4})});
        to_turn(*c, 2);
        cast_on(*c, "hold_monster_innate", 3);
        check(has_effect(*c, 3, fx::EffectKind::hold_person) && concentrating(*c, 2),
              "The foe holds the ally");
        to_turn(*c, 1);
        check(cast_at(*c, "sleet_storm_innate", {10, 4}), "Cast Sleet Storm");
        to_turn(*c, 2);
        check(unit(*c, 2).prone == fails && concentrating(*c, 2) != fails &&
                  has_effect(*c, 3, fx::EffectKind::hold_person) != fails,
              "A failed save knocks it Prone and frees the ally it held");
    }
}

// Protection From Normal Missiles: a missile without magic from more than 5
// feet away misses; a magic one, a shot from beside and a blow still land.
void protection_from_normal_missiles()
{
    const auto sheet = preparing("wizard", 5, {"protection_from_normal_missiles"});

    struct Shot
    {
        std::string_view verb, bow;
        Cell from;
        bool stopped;
    };

    for (const auto &shot :
         {Shot{"ranged", "", {12, 4}, true}, Shot{"ranged", "", {5, 4}, false},
          Shot{"melee", "", {5, 4}, false}, Shot{"ranged", "longbow", {12, 4}, true},
          Shot{"ranged", "longbow+1", {12, 4}, false}})
    {
        unsigned hurt = 0;
        constexpr std::uint64_t seeds = 8;
        for (std::uint64_t seed = 1; seed <= seeds; ++seed)
        {
            auto shooter = foe(2, "archer", shot.from);
            if (!shot.bow.empty())
            {
                const std::vector<std::string> gear{std::string(shot.bow)};
                shooter.definition = "campaign-character";
                shooter.character_profile =
                    test_rules().character_profile(hero("paladin", 5).sheet(), gear).data;
            }
            auto c = fight({party_member(1, sheet, {4, 4}), std::move(shooter)}, seed);
            cast_on(*c, "protection_from_normal_missiles", 1);
            const int before = hit_points(*c, 1);
            (void)attack(*c, 2, 1, shot.verb);
            hurt += hit_points(*c, 1) < before ? 1U : 0U;
        }
        check(shot.stopped ? hurt == 0 : hurt > 0,
              "The ward stops only a distant missile without magic: " + std::string(shot.verb) +
                  " " + std::string(shot.bow));
    }

    // Cast in camp, it lasts into the next fight.
    VitalState warded{sheet.hit_points, false, {}};
    RandomState random{1};
    test_rules().use_camp_action(sheet, warded, sheet, warded, "protection_from_normal_missiles",
                                 random);
    check(slots(warded, 3) == 1, "The camp cast spends one of two level-3 slots");
    for (std::uint64_t seed = 1; seed <= 8; ++seed)
    {
        auto c = fight({party_member(1, sheet, {4, 4}, warded), foe(2, "archer", {12, 4})}, seed);
        const int before = hit_points(*c, 1);
        (void)attack(*c, 2, 1, "ranged");
        check(hit_points(*c, 1) == before, "The ward cast in camp stops the missile");
    }
}

// Fire Shield: the warm shield resists Cold and burns a melee attacker with
// 2d8 Fire, the chill one resists Fire and answers with 2d8 Cold.
void fire_shield()
{
    const auto sheet = preparing("wizard", 15, {"fire_shield"});
    const auto spell_costs = [&](const std::string &shield, const std::string &spell)
    {
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "rival", {12, 4})}, 2);
        cast_on(*c, shield, 1);
        return rivals_spell_costs(*c, spell);
    };
    const int burned = spell_costs("fire_shield_warm", "fireball");
    const int frozen = spell_costs("fire_shield_chill", "cone_of_cold");
    check(spell_costs("fire_shield_chill", "fireball") == burned / 2, "Chill resists Fire alone");
    check(spell_costs("fire_shield_warm", "cone_of_cold") == frozen / 2, "Warm resists Cold alone");

    for (const auto &[shield, type] :
         {std::pair{"fire_shield_warm", "Fire"}, {"fire_shield_chill", "Cold"}})
    {
        std::vector<int> answers;
        for (std::uint64_t seed = 1; seed <= 30; ++seed)
        {
            auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "brute", {5, 4})}, seed);
            cast_on(*c, shield, 1);
            if (hit(*c, 2, 1))
            {
                answers.push_back(damage_logged(*c, 2, type));
                check(1000 - hit_points(*c, 2) == answers.back(), "The attacker takes it");
            }
        }
        check_rolls(answers, {2, 8}, std::string(shield) + "'s answer");
    }
}

// Phantasmal Killer after the cast: Disadvantage on attack rolls, and at the
// end of each turn the damage again on a failed save, or the spell's end.
void phantasmal_killer()
{
    std::vector<int> nightmares;
    unsigned ended = 0;
    for (std::uint64_t seed = 1; seed <= 2 * damage_seeds; ++seed)
    {
        // Every other creature never saves, for enough rolls to average.
        const auto *kind = seed % 2 == 0 ? "weak" : "even_4";
        // It strikes the bystander: a blow could break the caster's Concentration.
        auto c =
            fight({ally(1, "caster", {4, 4}), ally(3, "weak", {6, 4}), foe(2, kind, {5, 4})}, seed);
        cast_on(*c, "phantasmal_killer_innate", 2);
        if (latest_save(*c, 2, Ability::wisdom).success)
        {
            check(!has_effect(*c, 2, fx::EffectKind::haunted), "A save at once ends the spell");
            continue;
        }
        check(with_disadvantage(attack(*c, 2, 3)), "The haunted creature attacks poorly");
        const auto turn_end = c->snapshot().log().size();
        check(submit(*c, "end"), "End the haunted creature's turn");
        const bool saved = latest_save(*c, 2, Ability::wisdom).success;
        check(has_effect(*c, 2, fx::EffectKind::haunted) != saved, "The save ends the spell");
        const int again = damage_logged(*c, 2, "Psychic", turn_end);
        if (saved)
        {
            check(again == 0, "A successful later save costs nothing");
            ++ended;
        }
        else
        {
            nightmares.push_back(again);
        }
    }
    check(ended > 0, "A creature wakes from its nightmares");
    check_rolls(nightmares, {4, 10}, "Phantasmal Killer's later damage");
}

// Giant Insect: it acts right after the Druid on the party's side, with half
// the slot's level in Poison Jabs of 1d6 + 3 + the level Piercing and 1d4
// Poison; the spider alone also has Web Bolt, 1d10 + 3 + the level.
void giant_insect()
{
    const auto sheet = preparing("druid", 15, {"giant_insect"});
    const auto summoned = [&](const std::string &verb, std::uint64_t seed)
    {
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "weak", {8, 4})}, seed);
        check(cast_at(*c, verb, {9, 4}) && submit(*c, "end"), "Summon the insect");
        check(c->snapshot().actor == 3 && unit(*c, 3).side == Side::party,
              "The insect acts right after the Druid, for the party");
        return c;
    };
    for (const auto &[verb, level] :
         {std::pair{"giant_insect_spider", 4}, {"giant_insect_wasp_6", 6}})
    {
        std::vector<int> jabs, venom;
        for (std::uint64_t seed = 1; seed <= 20; ++seed)
        {
            auto c = summoned(verb, seed);
            const int vigor = 30 + 10 * (level - 4);
            check(unit(*c, 3).hit_points == vigor && unit(*c, 3).armor_class == 11 + level,
                  "The insect grows with the slot");
            const auto before = c->snapshot().log().size();
            check(submit(*c, "melee", 2), "The insect attacks");
            const auto log = c->snapshot().log();
            int attacks = 0;
            for (auto line = before; line < log.size(); ++line)
            {
                const auto dealt = log[line].find(" hits for ");
                attacks += log[line].find(" -> ") != std::string::npos ? 1 : 0;
                if (dealt != std::string::npos && log[line].find("d20 20 ") == std::string::npos)
                {
                    jabs.push_back(std::stoi(log[line].substr(dealt + 10)));
                    venom.push_back(
                        damage_logged(*c, 2, "Poison", line + 1) -
                        (line + 2 < log.size() ? damage_logged(*c, 2, "Poison", line + 2) : 0));
                }
            }
            check(attacks == level / 2, "It makes half the slot's level in attacks");
        }
        check_rolls(jabs, {1, 6, 3 + level}, "A Poison Jab");
        check_rolls(venom, {1, 4}, "A Poison Jab's venom");
    }
    check(!offered(*summoned("giant_insect_wasp", 1), "ranged"), "Only a spider has a Web Bolt");
    std::vector<int> bolts;
    for (std::uint64_t seed = 1; seed <= 30; ++seed)
    {
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "weak", {8, 4})}, seed);
        check(cast_at(*c, "giant_insect_spider", {4, 5}), "Summon a spider far off");
        const auto line = attack(*c, 3, 2, "ranged");
        const auto dealt = line.find(" hits for ");
        if (dealt != std::string::npos && line.find("d20 20 ") == std::string::npos)
        {
            bolts.push_back(std::stoi(line.substr(dealt + 10)));
        }
    }
    check_rolls(bolts, {1, 10, 3 + 4}, "A Web Bolt");
}

// Contagion: Disadvantage on the chosen ability's saves.
void contagion_hinders_an_ability()
{
    const auto sheet = preparing("cleric", 9, {"contagion"});
    static constexpr std::array<std::string_view, 6> abilities{
        "strength", "dexterity", "constitution", "intelligence", "wisdom", "charisma"};
    for (std::size_t n = 0; n < abilities.size(); ++n)
    {
        check_hinders_saves(sheet, "contagion_" + std::string(abilities[n]),
                            "contagion_" + std::string(abilities[(n + 1) % abilities.size()]),
                            static_cast<Ability>(n));
    }
}

// Contagion runs until three successful saves at the ends of the creature's
// turns end it, or three failed ones make it last seven days, with no more
// saves. A failed save at the cast costs 11d8 Necrotic.
void contagion_runs_its_course()
{
    const auto sheet = preparing("cleric", 9, {"contagion"});
    std::vector<int> rolls;
    unsigned shaken = 0, lasting = 0;
    for (std::uint64_t seed = 1; seed <= 2 * damage_seeds; ++seed)
    {
        // Every other creature never saves, for enough rolls to average.
        const auto *kind = seed % 2 == 0 ? "weak" : "even_2";
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, kind, {5, 4})}, seed);
        cast_on(*c, "contagion_strength", 2);
        if (latest_save(*c, 2, Ability::constitution).success)
        {
            check(hit_points(*c, 2) == 1000 && !has_effect(*c, 2, fx::EffectKind::contagion),
                  "A successful save avoids the contagion");
            continue;
        }
        rolls.push_back(damage_logged(*c, 2, "Necrotic"));
        int successes = 0, failures = 0;
        while (successes < 3 && failures < 3)
        {
            check(has_effect(*c, 2, fx::EffectKind::contagion), "The contagion runs on");
            to_turn(*c, 2);
            check(submit(*c, "end"), "End the sick creature's turn");
            (latest_save(*c, 2, Ability::constitution).success ? successes : failures) += 1;
        }
        const auto sick = effects(unit(*c, 2).persistent);
        if (successes == 3)
        {
            check(!fx::has_effect(sick, fx::EffectKind::contagion), "Three successes end it");
            ++shaken;
            continue;
        }
        check(fx::has_effect(sick, fx::EffectKind::contagion) &&
                  sick.active.front().remaining_ms > 6U * 24 * 3600 * 1000,
              "Three failures make it last for days");
        const auto rolled = c->snapshot().log().size();
        to_turn(*c, 2);
        check(submit(*c, "end"), "End another turn");
        const auto log = c->snapshot().log();
        check(std::none_of(log.begin() + static_cast<std::ptrdiff_t>(rolled), log.end(),
                           [](const auto &line)
                           {
                               return line.find(" save:") != std::string::npos;
                           }),
              "No more saves once it has taken hold");
        ++lasting;
    }
    check(shaken > 0 && lasting > 0, "The contagion goes both ways");
    check_rolls(rolls, {11, 8}, "Contagion's damage");
}

// Greater Restoration ends each of the harms it names, and what they did.
void greater_restoration()
{
    const auto healer = preparing("cleric", 15, {"greater_restoration"});
    const auto patient = preparing("wizard", 15, {"mind_spike"});
    // The rival (combatant 2) harms the Wizard (3), whom the Cleric (1) heals.
    const auto afflicted = [&](const std::string &spell)
    {
        auto c = fight({party_member(1, healer, {4, 4}), party_member(3, patient, {4, 5}),
                        foe(2, "rival", {9, 4})});
        to_turn(*c, 2);
        cast_on(*c, spell, 3);
        return c;
    };
    const auto restore = [](CombatSession &c, const std::string &harm)
    {
        to_turn(c, 1);
        cast_on(c, "greater_restoration_" + harm, 3);
    };

    auto c = afflicted("charm_monster_innate");
    to_turn(*c, 3);
    check(!offered(*c, "mind_spike", 2), "The Charmed Wizard cannot harm its charmer");
    restore(*c, "charmed");
    to_turn(*c, 3);
    check(offered(*c, "mind_spike", 2), "Greater Restoration ends Charmed");

    c = afflicted("harm_innate");
    const int lowered = unit(*c, 3).max_hit_points;
    check(lowered < patient.hit_points, "Harm lowers the Hit Point maximum");
    restore(*c, "drained");
    check(unit(*c, 3).max_hit_points == patient.hit_points && hit_points(*c, 3) == lowered,
          "Greater Restoration restores the maximum, not the Hit Points");

    c = afflicted("befuddlement_innate");
    to_turn(*c, 3);
    check(!offered(*c, "mind_spike"), "The befuddled Wizard cannot cast");
    restore(*c, "befuddled");
    to_turn(*c, 3);
    check(offered(*c, "mind_spike"), "Greater Restoration ends Befuddlement");

    c = afflicted("flesh_to_stone_innate");
    for (int turn = 0; turn < 3; ++turn)
    {
        to_turn(*c, 3);
        check(submit(*c, "end"), "End the Wizard's turn");
    }
    check(has_effect(*c, 3, fx::EffectKind::petrified), "Three failed saves petrify the Wizard");
    restore(*c, "petrified");
    to_turn(*c, 3);
    check(offered(*c, "mind_spike", 2) && offered(*c, "move"),
          "Greater Restoration turns stone to flesh");
}

// Raise Dead: 1 Hit Point, and -4 on attack rolls and saves, one less after
// each Long Rest.
void raise_dead()
{
    const auto priest = preparing("cleric", 9, {"raise_dead"});
    const auto fallen = hero("paladin", 1).sheet();

    // A brute's blow of 31 or 32 kills a level-1 Paladin outright.
    std::optional<VitalState> body;
    for (std::uint64_t seed = 1; seed <= 20 && !body; ++seed)
    {
        auto c = fight(
            {ally(1, "weak", {0, 0}), party_member(3, fallen, {4, 4}), foe(2, "brute", {5, 4})},
            seed);
        (void)attack(*c, 2, 3);
        if (unit(*c, 3).dead)
        {
            body = unit(*c, 3).persistent;
        }
    }
    check(body.has_value(), "The Paladin dies");
    VitalState priest_state{priest.hit_points, false, {}};
    RandomState random{1};
    test_rules().use_camp_action(priest, priest_state, fallen, *body, "raise_dead", random);
    check(!body->dead && body->hit_points == 1 && slots(priest_state, 5) == 0,
          "Raise Dead returns the Paladin with 1 Hit Point for a level-5 slot");

    // The bonuses the Paladin adds to an attack roll and to a Dexterity save.
    const auto bonuses = [&](const VitalState &state)
    {
        auto c = fight({party_member(1, fallen, {4, 4}, state), foe(2, "rival", {5, 4})}, 1);
        const auto bonus = [&](const std::string &roll)
        {
            const auto log = c->snapshot().log();
            for (const auto &line : log)
            {
                if (const auto at = line.find(roll); at != std::string::npos)
                {
                    return std::stoi(line.substr(line.find(" + ", at) + 3));
                }
            }
            throw std::runtime_error("No roll of " + roll);
        };
        const auto line = attack(*c, 1, 2);
        const int attack_bonus = bonus(" -> Foe 2: d20 ");
        (void)rivals_spell_costs(*c, "fireball");
        return std::pair{attack_bonus, bonus("Dexterity save: d20 ")};
    };
    const auto whole = bonuses({fallen.hit_points, false, {}});
    int penalty = 4;
    for (; penalty >= 0; --penalty)
    {
        check(bonuses(*body) == std::pair{whole.first - penalty, whole.second - penalty},
              "The raised Paladin's penalty is " + std::to_string(penalty));
        test_rules().recover(*body, fallen);
    }
}

// Arcane Hand: the fist deals 5d8 Force and 2d8 more per slot level above 5;
// Forceful Hand pushes 5 feet and 5 more per point of Intelligence modifier
// unless the creature makes a Strength save.
void arcane_hand()
{
    // At level 9 the Wizard is not yet an Evoker with Empowered Evocation.
    const auto sheet = preparing("wizard", 9, {"arcane_hand"});
    const auto hand_beside = [](const CharacterSheet &caster, const std::string &verb,
                                const std::string &kind, std::uint64_t seed)
    {
        auto c = fight({party_member(1, caster, {0, 4}), foe(2, kind, {6, 4})}, seed);
        check(cast_at(*c, verb, {5, 4}), "Cast Arcane Hand");
        return c;
    };
    // The fist's damage; nothing on a miss or a critical hit.
    const auto fist = [&](const CharacterSheet &caster, const std::string &verb,
                          std::uint64_t seed) -> std::optional<int>
    {
        auto c = hand_beside(caster, verb, "weak", seed);
        const auto line = attack(*c, 1, 2, "hand_fist");
        if (line.find(" hits ") == std::string::npos || line.find("d20 20 ") != std::string::npos)
        {
            return {};
        }
        return 1000 - hit_points(*c, 2);
    };
    const auto higher = preparing("wizard", 11, {"arcane_hand"});
    std::vector<int> blows, added;
    for (std::uint64_t seed = 1; seed <= damage_seeds; ++seed)
    {
        if (const auto blow = fist(sheet, "arcane_hand", seed))
        {
            blows.push_back(*blow);
        }
        // The same seed rolls the same first five dice.
        const auto low = fist(higher, "arcane_hand", seed);
        const auto high = fist(higher, "arcane_hand_6", seed);
        if (low && high)
        {
            added.push_back(*high - *low);
        }
    }
    check_rolls(blows, {5, 8}, "The fist");
    check_rolls(added, {2, 8}, "A level-6 slot's addition to the fist");
    const auto pushed = hand_beside(sheet, "arcane_hand", "weak", 1);
    check(submit(*pushed, "hand_push", 2) && unit(*pushed, 2).cell == Cell{12, 4},
          "Forceful Hand pushes a creature 30 feet away from it");
    const auto firm = hand_beside(sheet, "arcane_hand", "apt_0", 1);
    check(submit(*firm, "hand_push", 2) && unit(*firm, 2).cell == Cell{6, 4},
          "A successful Strength save holds its ground");
}

// Heroes' Feast: 2d10 more Hit Points, Poison Resistance and Immunity to
// Frightened and Poisoned, for a day.
void heroes_feast()
{
    const auto cook = preparing("cleric", 15, {"heroes_feast"});
    VitalState fed{cook.hit_points, false, {}};
    const VitalState hungry = fed;
    RandomState random{3};
    std::vector<CampTarget> party{{cook, fed}};
    test_rules().use_party_camp_action(cook, fed, party, "heroes_feast", random);
    const int raise = test_rules().hit_point_maximum(cook, fed) - cook.hit_points;
    check(raise >= 2 && raise <= 20 && fed.hit_points == cook.hit_points + raise,
          "The feast raises the maximum by 2d10 and heals as much");

    const auto under_attack = [&](const VitalState &state)
    {
        return fight({party_member(1, cook, {4, 4}, state), foe(2, "rival", {5, 4})}, 2);
    };
    const int poison = rivals_spell_costs(*under_attack(hungry), "cloudkill");
    check(poison > 1 && rivals_spell_costs(*under_attack(fed), "cloudkill") == poison / 2,
          "The feast halves Poison damage");

    for (const bool feasted : {false, true})
    {
        auto c = under_attack(feasted ? fed : hungry);
        to_turn(*c, 2);
        check(cast_at(*c, "fear_innate", {4, 4}), "The rival casts Fear");
        to_turn(*c, 1);
        check(offered(*c, "melee", 2) == feasted, "Only the unfed must flee from Fear");

        c = under_attack(feasted ? fed : hungry);
        to_turn(*c, 2);
        cast_on(*c, "ray_of_sickness_innate", 1);
        check(with_disadvantage(attack(*c, 1, 2)) != feasted, "Only the unfed suffer Poisoned");
    }

    std::vector<Participant> later{party_member(1, cook, {0, 0}, fed)};
    test_rules().elapse(later, std::chrono::hours{24}, random);
    check(test_rules().hit_point_maximum(cook, *later.front().state) == cook.hit_points,
          "The feast ends after a day");
}

// Sunbeam: a failed save also Blinds until the caster's next turn.
void sunbeam()
{
    for (const auto &[kind, fails] : {std::pair{"brute", true}, {"firm_plated", false}})
    {
        auto c = fight({ally(1, "firm_caster", {4, 4}), foe(2, kind, {5, 4})});
        check(cast_at(*c, "sunbeam_innate", {5, 4}), "Cast Sunbeam");
        check(with_disadvantage(attack(*c, 2, 1)) == fails, "Only a failed save Blinds");
        to_turn(*c, 1);
        check(!with_disadvantage(attack(*c, 2, 1)), "It sees again on the caster's next turn");
    }
}

// Empowered Evocation adds the Intelligence modifier (5) to one damage roll of
// the spell: the first fist that hits, whenever it does, and none after it.
void empowered_fist()
{
    const auto sheet = preparing("wizard", 11, {"arcane_hand"});
    std::vector<int> first, later;
    for (std::uint64_t seed = 1; seed <= damage_seeds; ++seed)
    {
        auto c = fight({party_member(1, sheet, {0, 4}), foe(2, "weak", {6, 4})}, seed);
        check(cast_at(*c, "arcane_hand", {5, 4}), "Cast Arcane Hand");
        for (unsigned hits = 0; hits < 2;)
        {
            const int before = hit_points(*c, 2);
            const auto line = attack(*c, 1, 2, "hand_fist");
            const int dealt = before - hit_points(*c, 2);
            if (!dealt)
            {
                continue; // A miss leaves the bonus to the next fist.
            }
            // A Critical Hit doubles the dice, so it is not compared.
            if (line.find("d20 20 ") == std::string::npos)
            {
                (hits ? later : first).push_back(dealt);
            }
            ++hits;
        }
    }
    check_rolls(first, {5, 8, 5}, "An Evoker's first fist to hit");
    check_rolls(later, {5, 8}, "An Evoker's next fist");
}

// Contingency: a level-6 slot and the stored spell's own; the spell waits for
// its trigger, half the Hit Points gone or all of them.
void contingency()
{
    const auto sheet = preparing("wizard", 11, {"contingency", "false_life", "mirror_image"});
    const auto stored = [&](const std::string &action)
    {
        VitalState state{sheet.hit_points, false, {}};
        RandomState random{1};
        std::vector<CampTarget> party{{sheet, state}};
        test_rules().use_party_camp_action(sheet, state, party, action, random);
        return state;
    };
    const auto bloodied = stored("contingency_false_life_bloodied");
    check(slots(bloodied, 6) == 0 && slots(bloodied, 1) == 3 && slots(bloodied, 2) == 3,
          "Contingency spends its slot and a level-1 slot for False Life");
    check(slots(stored("contingency_mirror_image_bloodied"), 2) == 2,
          "Mirror Image spends a level-2 slot");

    // Each trigger with the Hit Points at which it goes off.
    for (const auto &[trigger, threshold] :
         {std::pair{"bloodied", sheet.hit_points / 2}, {"fallen", 0}})
    {
        auto waiting = stored(std::string("contingency_mirror_image_") + trigger);
        for (std::uint64_t seed = 1; seed <= 10; ++seed)
        {
            // The brute's blow of 31 or 32 ends a little below half, or above it.
            waiting.hit_points = sheet.hit_points / 2 + 29 + static_cast<int>(seed);
            auto c = fight({party_member(1, sheet, {4, 4}, waiting), ally(3, "weak", {0, 0}),
                            foe(2, "brute", {5, 4})},
                           seed);
            while (hit_points(*c, 1) > threshold)
            {
                check(!logged(*c, "Contingency:"), "The stored spell waits");
                (void)attack(*c, 2, 1);
            }
            check(logged(*c, "Contingency: Mirror Image takes effect"),
                  std::string("The stored spell goes off when ") + trigger);
            check(!has_effect(*c, 1, fx::EffectKind::contingency), "It goes off once");
            check(hit_points(*c, 1) == 0 || has_effect(*c, 1, fx::EffectKind::mirror_image),
                  "The stored spell works");
        }
    }
}

// The blow that sets off a stored spell is over before the spell takes effect,
// so it tests no Concentration the spell begins.
void stored_blur_survives_its_trigger()
{
    const auto sheet = preparing("wizard", 11, {"contingency", "blur"});
    VitalState waiting{sheet.hit_points, false, {}};
    RandomState random{1};
    std::vector<CampTarget> party{{sheet, waiting}};
    test_rules().use_party_camp_action(sheet, waiting, party, "contingency_blur_bloodied", random);
    waiting.hit_points = sheet.hit_points / 2 + 31;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        auto c = fight({party_member(1, sheet, {4, 4}, waiting), foe(2, "archer", {5, 4})}, seed);
        while (hit_points(*c, 1) * 2 > sheet.hit_points)
        {
            (void)attack(*c, 2, 1);
        }
        check(has_effect(*c, 1, fx::EffectKind::blur) && concentrating(*c, 1),
              "The stored Blur protects the Wizard");
    }
}

// Conjure Fey: 3d12 + the Wisdom modifier Psychic, 1d12 more per slot level
// above 6; the struck creature is Frightened until the Druid's next turn.
void conjure_fey()
{
    const auto sheet = preparing("druid", 15, {"conjure_fey"});
    for (const auto &[verb, dice] :
         {std::pair{"conjure_fey", ExpectedDice{3, 12, 5}}, {"conjure_fey_7", {4, 12, 5}}})
    {
        std::vector<int> blows;
        for (std::uint64_t seed = 1; seed <= damage_seeds; ++seed)
        {
            auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "brute", {5, 4})}, seed);
            cast_on(*c, verb, 2);
            const int dealt = 1000 - hit_points(*c, 2);
            const bool critical = logged(*c, "d20 20 ");
            if (dealt && !critical)
            {
                blows.push_back(dealt);
            }
            check(with_disadvantage(attack(*c, 2, 1)) == (dealt > 0),
                  "A creature the fey struck is Frightened");
            to_turn(*c, 1);
            check(!has_effect(*c, 2, fx::EffectKind::fey_fright), "Until the Druid's next turn");
        }
        check_rolls(blows, dice, std::string(verb) + "'s blow");
    }
}

// Wall of Thorns: a foot in it costs 4 feet of movement, and ending a turn in
// it 7d8 Slashing, half as much on a successful save.
void wall_of_thorns()
{
    std::vector<int> rolls;
    for (std::uint64_t seed = 1; seed <= damage_seeds; ++seed)
    {
        const auto scratched = [&](const std::string &kind)
        {
            auto c = fight({ally(1, "caster", {0, 4}), foe(2, kind, target_cell)}, seed);
            check(cast_at(*c, "wall_of_thorns_vertical_innate", target_cell), "Grow the wall");
            to_turn(*c, 2);
            check(submit(*c, "end"), "End a turn in the thorns");
            return damage_logged(*c, 2, "Slashing");
        };
        rolls.push_back(scratched("weak"));
        check(scratched("apt_1") == rolls.back() / 2, "A Dexterity save halves the scratches");
    }
    check_rolls(rolls, {7, 8}, "The thorns' damage");

    // 30 feet of movement: 5 to reach the wall, 20 to enter it, 5 to leave it.
    auto c = fight({ally(1, "caster", {0, 4}), foe(2, "weak", {4, 4})});
    check(cast_at(*c, "wall_of_thorns_vertical_innate", {6, 4}), "Grow a wall before it");
    to_turn(*c, 2);
    const auto reach = c->movement_reach(2);
    const auto reaches = [&](Cell cell)
    {
        return std::find(reach.begin(), reach.end(), cell) != reach.end();
    };
    check(reaches({7, 4}) && !reaches({8, 4}) && reaches({0, 3}),
          "Entering a square of thorns costs 20 feet");
}

// Entering a square of the wall costs a save against 7d8 Slashing damage, once
// a turn: crossing it, stopping in it and moving on through it alike.
void thorns_scratch_on_entry()
{
    std::vector<int> rolls;
    for (std::uint64_t seed = 1; seed <= damage_seeds; ++seed)
    {
        const auto crossing = [&](const std::string &kind)
        {
            auto c = fight({ally(1, "caster", {0, 4}), foe(2, kind, {4, 4})}, seed);
            check(cast_at(*c, "wall_of_thorns_vertical_innate", {6, 4}), "Grow the wall");
            to_turn(*c, 2);
            check(submit_cell(*c, "move", {7, 4}) && unit(*c, 2).cell == Cell{7, 4},
                  "Walk through the wall");
            return damage_logged(*c, 2, "Slashing");
        };
        rolls.push_back(crossing("weak"));
        check(crossing("apt_1") == rolls.back() / 2, "A Dexterity save halves the scratches");
    }
    check_rolls(rolls, {7, 8}, "The thorns' damage to a creature crossing them");

    auto c = fight({ally(1, "caster", {0, 4}), foe(2, "weak", {5, 4})});
    check(cast_at(*c, "wall_of_thorns_vertical_innate", {6, 4}), "Grow the wall");
    to_turn(*c, 2);
    check(submit_cell(*c, "move", {6, 4}), "Walk into the wall");
    const int entering = damage_logged(*c, 2, "Slashing");
    check(submit(*c, "end") && damage_logged(*c, 2, "Slashing") == entering,
          "Ending the turn there scratches no second time");
    to_turn(*c, 2);
    check(submit_cell(*c, "move", {6, 5}) && damage_logged(*c, 2, "Slashing") > entering,
          "Entering another square of the wall on a later turn scratches again");
}

// The dice rolled while an action runs, by their sides.
std::vector<RolledDie> observed_dice;

template <class Action> int dice_total(int sides, Action &&act)
{
    observed_dice.clear();
    dice_observer.store(
        [](int die, int result)
        {
            observed_dice.push_back({die, result});
        });
    act();
    dice_observer.store(nullptr);
    int total = 0;
    for (const auto &die : observed_dice)
    {
        total += die.sides == sides ? die.result : 0;
    }
    return total;
}

// Evasion (Monk 7): each Dexterity save for half damage that a lasting spell
// asks for costs nothing when made and half when failed.
void evasion_against_lasting_spells()
{
    struct Case
    {
        std::string spell;
        Cell center;
        int sides; // of its dice; 0 for the Guardian of Faith's flat 20
    };

    static const std::array cases{Case{"flaming_sphere_innate", {7, 4}, 6},
                                  Case{"wall_of_thorns_vertical_innate", {6, 4}, 8},
                                  Case{"blade_barrier_vertical_innate", {6, 4}, 10},
                                  Case{"conjure_celestial_innate", {6, 4}, 12},
                                  Case{"incendiary_cloud_innate", {6, 4}, 8},
                                  Case{"guardian_of_faith_innate", {6, 5}, 0}};
    static const auto monk = []
    {
        auto d = draft("paladin");
        d.character_class = "monk";
        d.background = "soldier";
        d.spells = {};
        d.rolls[1] = {{6, 6, 6, 1}, 3};
        Character made(*srd5::character_rules(), d, {});
        VitalState life{made.sheet().hit_points, false, {}};
        while (made.sheet().level < 7)
        {
            check(made.advance(test_rules(), life, test_rules().default_advancement(made.sheet())),
                  "An ordinary level-up");
        }
        return made.sheet();
    }();
    for (const auto &[spell, center, sides] : cases)
    {
        unsigned made = 0, failed = 0;
        for (std::uint64_t seed = 1; seed <= 40; ++seed)
        {
            auto evader = party_member(2, monk, target_cell);
            evader.name = "Evader";
            evader.side = Side::opposition;
            auto c = fight({ally(1, "caster", {0, 4}), std::move(evader)}, seed);
            // Asked for one save at most in each step: as the spell is cast, as
            // the monk's turn begins or, in the area still, as it ends.
            const auto step = [&](auto &&act)
            {
                const int before = hit_points(*c, 2);
                const auto since = c->snapshot().log().size();
                const int total = sides ? dice_total(sides, act) : (act(), 20);
                const auto log = c->snapshot().log();
                const auto save =
                    std::find_if(log.begin() + static_cast<std::ptrdiff_t>(since), log.end(),
                                 [](const auto &line)
                                 {
                                     return line.starts_with("Evader Dexterity save");
                                 });
                if (save == log.end())
                {
                    return;
                }
                const bool saved = save->find("(success)") != std::string::npos;
                ++(saved ? made : failed);
                check(before - hit_points(*c, 2) == std::min(before, saved ? 0 : total / 2),
                      "Evasion answers " + spell + (saved ? " on a save" : " on a failure"));
            };
            step(
                [&]
                {
                    check(cast_at(*c, spell, center), "Cast " + spell);
                });
            step(
                [&]
                {
                    to_turn(*c, 2);
                });
            if (hit_points(*c, 2) > 0)
            {
                step(
                    [&]
                    {
                        check(submit(*c, "end"), "End the monk's turn");
                    });
            }
        }
        check(made && failed, "The monk makes some saves and fails others: " + spell);
    }
}

// Prismatic Spray: one ray for each creature, or two on an 8. Five deal 12d6
// of their own type, half on a successful save.
void prismatic_spray_damage()
{
    static constexpr std::array<std::pair<std::string_view, std::string_view>, 5> rays{
        {{"red", "Fire"},
         {"orange", "Acid"},
         {"yellow", "Lightning"},
         {"green", "Poison"},
         {"blue", "Cold"}}};
    const auto sheet = preparing("wizard", 13, {"prismatic_spray"});
    const auto struck_by = [](const CombatSession &c, std::string_view color)
    {
        return logged(c, "struck by the " + std::string(color) + " ray");
    };
    std::map<std::string_view, std::vector<int>> rolls;
    unsigned doubled = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        const auto sprayed = [&](const std::string &kind)
        {
            auto c = fight({party_member(1, sheet, {4, 4}), foe(2, kind, target_cell)}, seed);
            check(cast_at(*c, "prismatic_spray", target_cell), "Cast Prismatic Spray");
            return c;
        };
        const auto failed = sprayed("weak"), saved = sprayed("apt_1");
        const auto log = failed->snapshot().log();
        const auto struck =
            std::count_if(log.begin(), log.end(),
                          [](const auto &line)
                          {
                              return line.find("struck by the") != std::string::npos;
                          });
        check(struck == 1 || struck == 2, "One ray or two");
        doubled += struck == 2 ? 1U : 0U;
        int expected = 0;
        for (const auto &[color, type] : rays)
        {
            const int dealt = damage_logged(*failed, 2, type);
            check((dealt > 0) == struck_by(*failed, color), "Each ray deals its own type");
            expected += dealt;
            if (dealt && struck == 1)
            {
                rolls[color].push_back(dealt);
                check(damage_logged(*saved, 2, type) == dealt / 2, "A save halves the ray");
            }
        }
        check(1000 - hit_points(*failed, 2) == expected, "The other two rays deal no damage");
        check(has_effect(*failed, 2, fx::EffectKind::indigo) == struck_by(*failed, "indigo") &&
                  has_effect(*failed, 2, fx::EffectKind::violet) == struck_by(*failed, "violet"),
              "Indigo and violet afflict a creature that failed");
        check(!has_effect(*saved, 2, fx::EffectKind::indigo) &&
                  !has_effect(*saved, 2, fx::EffectKind::violet),
              "Indigo and violet spare a creature that saved");
    }
    check(doubled > 0, "An 8 strikes with two rays");
    for (const auto &[color, type] : rays)
    {
        // An Evoker adds its Intelligence modifier (5) to an Evocation's damage.
        check_rolls(rolls[color], {12, 6, 5},
                    "The " + std::string(color) + " ray's " + std::string(type) + " damage");
    }
}

// A fight in which Prismatic Spray struck the creature with that ray alone.
std::unique_ptr<CombatSession> struck_by_ray(const std::string &kind, fx::EffectKind ray)
{
    const auto sheet = preparing("wizard", 13, {"prismatic_spray"});
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, kind, {5, 4})}, seed);
        check(cast_at(*c, "prismatic_spray", {5, 4}), "Cast Prismatic Spray");
        const auto afflictions = effects(unit(*c, 2).persistent).active;
        if (afflictions.size() == 1 && afflictions.front().kind == ray)
        {
            return c;
        }
    }
    throw std::runtime_error("No seed strikes with that ray");
}

// Prismatic Spray's indigo ray Restrains: three failed Constitution saves turn
// the creature to stone and three successes free it. The violet ray Blinds
// until a Wisdom save on the caster's next turn; a failure sends it away.
void prismatic_spray_afflictions()
{
    for (const auto &[kind, petrified] : {std::pair{"weak", true}, {"apt_2", false}})
    {
        auto c = struck_by_ray(kind, fx::EffectKind::indigo);
        for (int turn = 1; turn <= 3; ++turn)
        {
            to_turn(*c, 2);
            check(!offered(*c, "move") && has_effect(*c, 2, fx::EffectKind::indigo),
                  "The indigo ray Restrains it");
            check(submit(*c, "end"), "End its turn");
        }
        check(!has_effect(*c, 2, fx::EffectKind::indigo) &&
                  has_effect(*c, 2, fx::EffectKind::petrified) == petrified,
              "Three saves decide between flesh and stone");
        if (!petrified)
        {
            to_turn(*c, 2);
            check(offered(*c, "move"), "It is free to move");
        }
    }
    for (const auto &[kind, sent_away] : {std::pair{"brute", true}, {"apt_4", false}})
    {
        auto c = struck_by_ray(kind, fx::EffectKind::violet);
        check(with_disadvantage(attack(*c, 2, 1)), "The violet ray Blinds it");
        check(submit(*c, "end"), "End its turn");
        check(!has_effect(*c, 2, fx::EffectKind::violet) && unit(*c, 2).dead == sent_away,
              "A Wisdom save as the caster's turn starts decides its fate");
    }
}

// Mind Blank: Immunity to Psychic damage and to being Charmed.
void mind_blank()
{
    const auto sheet = preparing("wizard", 15, {"mind_blank"});
    for (const bool warded : {false, true})
    {
        const auto fight_on = [&]
        {
            auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "rival", {5, 4})});
            if (warded)
            {
                cast_on(*c, "mind_blank", 1);
            }
            return c;
        };
        check((rivals_spell_costs(*fight_on(), "mind_spike") == 0) == warded,
              "Mind Blank is Immunity to Psychic damage");
        const auto c = fight_on();
        to_turn(*c, 2);
        cast_on(*c, "charm_monster_innate", 1);
        to_turn(*c, 1);
        check(offered(*c, "melee", 2) == warded, "Mind Blank is Immunity to Charmed");
    }
}

// A lasting benefit cast on its caster and how long the SRD gives it.
struct LastingBenefit
{
    std::string_view klass;
    unsigned level{};
    std::string_view verb;
    fx::EffectKind kind{};
    std::chrono::seconds lasts{};
};

// Benefits end on time, whether time passes at once or in steps.
void benefits_expire()
{
    using namespace std::chrono_literals;
    static constexpr std::array benefits{
        LastingBenefit{"wizard", 15, "blur", fx::EffectKind::blur, 1min},
        LastingBenefit{"wizard", 15, "mirror_image", fx::EffectKind::mirror_image, 1min},
        LastingBenefit{"wizard", 15, "greater_invisibility", fx::EffectKind::greater_invisible,
                       1min},
        LastingBenefit{"wizard", 15, "haste", fx::EffectKind::hasted, 1min},
        LastingBenefit{"wizard", 15, "fire_shield_warm", fx::EffectKind::fire_shield, 10min},
        LastingBenefit{"wizard", 15, "invisibility", fx::EffectKind::invisible, 1h},
        LastingBenefit{"wizard", 15, "see_invisibility", fx::EffectKind::see_invisibility, 1h},
        LastingBenefit{"wizard", 15, "stoneskin", fx::EffectKind::stoneskin, 1h},
        LastingBenefit{"wizard", 15, "protection_from_normal_missiles",
                       fx::EffectKind::missile_ward, 1h},
        LastingBenefit{"wizard", 15, "mind_blank", fx::EffectKind::mind_blank, 24h},
        LastingBenefit{"druid", 15, "barkskin", fx::EffectKind::barkskin, 1h},
        LastingBenefit{"cleric", 15, "protection_from_poison",
                       fx::EffectKind::protection_from_poison, 1h},
        LastingBenefit{"cleric", 15, "protection_from_energy_cold", fx::EffectKind::energy_ward,
                       1h},
        LastingBenefit{"cleric", 15, "freedom_of_movement", fx::EffectKind::free_moving, 1h},
        LastingBenefit{"cleric", 15, "death_ward", fx::EffectKind::death_ward, 8h},
        LastingBenefit{"cleric", 15, "true_seeing", fx::EffectKind::true_seeing, 1h}};
    for (const auto &benefit : benefits)
    {
        const std::string verb(benefit.verb);
        const auto *spell = fx::find_spell(verb);
        check(spell != nullptr, verb + " is a spell");
        const auto sheet =
            preparing(std::string(benefit.klass), benefit.level, {std::string(spell->id)});
        auto c = fight({party_member(1, sheet, {4, 4}), foe(2, "weak", {12, 4})});
        cast_on(*c, verb, 1);
        check(has_effect(*c, 1, benefit.kind), verb + " takes effect");

        std::vector<Participant> later{party_member(1, sheet, {4, 4}, unit(*c, 1).persistent)};
        RandomState random{1};
        const auto lasting = [&]
        {
            return fx::has_effect(effects(*later.front().state), benefit.kind);
        };
        test_rules().elapse(later, benefit.lasts - 1s, random);
        check(lasting(), verb + " still lasts a second before its end");
        test_rules().elapse(later, 1s, random);
        check(!lasting(), verb + " ends on time");
    }
}

// Conditions of a creature that fails every save end after their minute, ten
// rounds of the fight itself.
void conditions_expire()
{
    for (const auto &[spell, kind] : {std::pair{"hold_monster", fx::EffectKind::hold_person},
                                      {"phantasmal_killer", fx::EffectKind::haunted}})
    {
        auto c = fight({ally(1, "firm_caster", {4, 4}), foe(2, "weak", {5, 4})});
        cast_on(*c, std::string(spell) + "_innate", 2);
        for (int turn = 1; turn <= 10; ++turn)
        {
            check(has_effect(*c, 2, kind),
                  std::string(spell) + " lasts into round " + std::to_string(turn));
            check(submit(*c, "end"), "End the caster's turn");
            to_turn(*c, 1);
        }
        check(!has_effect(*c, 2, kind), std::string(spell) + " ends after a minute");
    }
}

// Teleport and Word of Recall spend their own slot in the rules, which leave
// the journey to the campaign (word_of_recall_tests.cpp makes both, without
// the original files, in travel_outside_pool).
void travel_spells_spend_their_slots()
{
    for (const auto &[klass, spell, level] :
         {std::tuple{"wizard", "teleport", 7U}, {"cleric", "word_of_recall", 6U}})
    {
        const auto sheet = preparing(klass, 13, {spell});
        VitalState state{sheet.hit_points, false, {}};
        std::vector<CampTarget> party{{sheet, state}};
        RandomState random{1};
        test_rules().use_party_camp_action(sheet, state, party, spell, random);
        check(slots(state, level) == 0 && slots(state, 13 - level) == 1,
              std::string(spell) + " spends its own level's one slot");
        opengold::test::rejects(
            [&]
            {
                test_rules().use_party_camp_action(sheet, state, party, spell, random);
            },
            std::string(spell) + " needs a slot");
    }
}
} // namespace

int main()
{
    try
    {
        save_for_half_damage();
        higher_slots_add_dice();
        shining_smite();
        warding_bond_replaces_previous_links();
        protection_from_poison();
        silence();
        ray_of_enfeeblement();
        heat_metal();
        enhance_ability();
        find_traps_spends_its_slot();
        find_traps();
        prepared_find_traps();
        prepared_friends_and_read_magic();
        protection_from_energy();
        stoneskin();
        bestow_curse_on_an_ability();
        bestow_curse_on_the_turn();
        sleet_storm();
        protection_from_normal_missiles();
        fire_shield();
        phantasmal_killer();
        giant_insect();
        contagion_hinders_an_ability();
        contagion_runs_its_course();
        greater_restoration();
        raise_dead();
        arcane_hand();
        empowered_fist();
        heroes_feast();
        sunbeam();
        contingency();
        stored_blur_survives_its_trigger();
        conjure_fey();
        wall_of_thorns();
        thorns_scratch_on_entry();
        evasion_against_lasting_spells();
        prismatic_spray_damage();
        prismatic_spray_afflictions();
        mind_blank();
        benefits_expire();
        conditions_expire();
        travel_spells_spend_their_slots();
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    std::cout << "SRD high-level spell efficacy checks passed\n";
    return 0;
}
