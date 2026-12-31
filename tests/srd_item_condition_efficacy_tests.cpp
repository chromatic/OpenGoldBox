// What the SRD 5 rules' magic items, curses, conditions and monster abilities
// do to the numbers of a fight or a campaign, beyond the lines they log.
#include "beast_forms.h"
#include "combat_fixture.h"
#include "opengold/campaign_party.h"
#include "opengold/srd5.h"
#include "status_effects.h"
#include "support/member_conditions.h"
#include "test_support.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace opengold;
using namespace opengold::rules;
namespace fx = opengold::srd5::detail;

namespace
{
using opengold::test::check;
using opengold::test::logged;

constexpr EntityId hero_id = 1, foe_id = 2, other_id = 3;
constexpr unsigned minute_ms = 60000;
// How many fights, each with dice of its own, a comparison runs.
constexpr std::uint64_t trials = 60;

// The shipped rules with creatures whose attacks and saves have one outcome:
// every attack but a natural 1 hits any of them, the frail one fails every
// save, the stout one makes every save and the quick one acts first.
std::unique_ptr<RulesModule> rules(const std::string &extra = {})
{
    std::ifstream in(std::filesystem::path{OPENGOLD_SOURCE_DIR} /
                         "data/rules/srd-5.2.1/combat.rules",
                     std::ios::binary);
    check(bool(in), "Read the shipped rules");
    const std::string shipped{std::istreambuf_iterator<char>(in), {}};
    return srd5::parse_content(shipped +
                               "\n"
                               "creature dummy 1 1000 0 30 5 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "creature frail 1 1000 0 30 5 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "saves frail -10 -10 -10 -10 -10 -10\n"
                               "creature stout 1 1000 0 30 5 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "saves stout 30 30 30 30 30 30\n"
                               "creature quick 1 1000 20 30 5 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n" +
                               extra);
}

CharacterDraft drafted(const std::string &character_class, const std::string &race = "human")
{
    CharacterDraft d;
    d.race = race;
    d.gender = "female";
    d.character_class = character_class;
    d.background = character_class == "cleric"   ? "acolyte"
                   : character_class == "wizard" ? "sage"
                                                 : "soldier";
    d.alignment = "neutral_good";
    d.name = "Hero";
    d.rolled = true;
    for (auto &r : d.rolls)
    {
        r = {{6, 5, 4, 1}, 3};
    }
    return d;
}

Character raised(const CharacterDraft &d, int level)
{
    Character character(*srd5::character_rules(), d, {});
    const auto module = rules();
    VitalState life;
    while (character.sheet().level < level)
    {
        check(character.advance(*module, life), "An ordinary level-up");
    }
    return character;
}

Character made(const std::string &character_class, int level = 1, const std::string &race = "human")
{
    return raised(drafted(character_class, race), level);
}

// A fighter whose Strength modifier is 3, wearing no armor.
const Character &fighter()
{
    static const auto character = made("fighter");
    return character;
}

CharacterSheet preparing(CharacterSheet sheet, const std::string &spell)
{
    auto &prepared = sheet.prepared_spells;
    if (std::find(prepared.begin(), prepared.end(), spell) == prepared.end())
    {
        prepared.front() = spell;
    }
    return sheet;
}

struct Carried
{
    std::string definition;
    unsigned quantity{1};
};

Participant member(const RulesModule &module, EntityId id, const CharacterSheet &sheet, Cell cell,
                   const std::vector<std::string> &readied,
                   const std::vector<Carried> &carried = {}, Side side = Side::party)
{
    Participant p{id,
                  "campaign-character",
                  "Hero" + std::to_string(id),
                  side,
                  cell,
                  module.character_profile(sheet, readied).data};
    std::uint64_t item = 7;
    for (const auto &[definition, quantity] : carried)
    {
        p.inventory.push_back({item++, definition, quantity});
    }
    return p;
}

struct Affliction
{
    fx::EffectKind kind;
    EntityId source;
    int value{};
    unsigned remaining_ms{minute_ms};
    unsigned save_in_ms{};
};

constexpr int board_width = 12, board_height = 6;

std::unique_ptr<CombatSession> begin(const RulesModule &module,
                                     std::vector<Participant> participants, std::uint64_t seed = 5,
                                     std::optional<int> wall_column = {})
{
    std::vector<Terrain> terrain(board_width * board_height);
    for (int y = 0; wall_column && y < board_height; ++y)
    {
        terrain[static_cast<std::size_t>(y * board_width + *wall_column)] = Terrain::obstacle;
    }
    auto c = module.create(
        {{board_width, board_height, std::move(terrain)}, std::move(participants)}, seed);
    test::keep_initiative(*c);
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
    throw std::runtime_error("No such combatant");
}

int lost(const CombatSession &c, EntityId id)
{
    const auto u = unit(c, id);
    return u.max_hit_points - u.hit_points;
}

bool shows(const CombatSession &c, EntityId id, std::string_view status)
{
    return unit(c, id).status.find(status) != std::string::npos;
}

// The combatant in the state it would begin the fight in, afflicted too.
Participant afflicted(const RulesModule &module, Participant who,
                      const std::vector<Affliction> &afflictions, int hit_points = 0)
{
    const Participant opponent{99, "dummy", "Opponent",
                               who.side == Side::party ? Side::opposition : Side::party,
                               Cell{board_width - 1, board_height - 1}};
    auto state = unit(*begin(module, {who, opponent}), who.id).persistent;
    const auto tail = state.resources.find("FX9");
    check(tail != std::string::npos, "A vital record holds its effects");
    fx::EffectState effects;
    for (const auto &a : afflictions)
    {
        effects.active.push_back({effects.next_id++, 1, a.source, "Source", a.kind, a.value,
                                  a.remaining_ms, a.save_in_ms, 0});
    }
    std::ostringstream out;
    fx::write_effects(out, effects);
    state.resources.replace(tail, std::string::npos, out.str());
    if (hit_points)
    {
        state.hit_points = hit_points;
    }
    who.state = std::move(state);
    return who;
}

bool offered(const CombatSession &c, std::string_view verb)
{
    const auto commands = c.legal_commands();
    return std::any_of(commands.begin(), commands.end(),
                       [&](const auto &command)
                       {
                           return command.verb == verb;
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

bool submit_at(CombatSession &c, std::string_view verb, Cell cell)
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

void cast_at(CombatSession &c, std::string_view verb, Cell cell)
{
    check(submit(c, verb), "Begin " + std::string(verb));
    (void)submit_at(c, "area_move", cell); // It may be aimed there already.
    check(submit(c, "area_cast"), "Finish " + std::string(verb));
}

void turn_of(CombatSession &c, EntityId id)
{
    for (unsigned turns = 0; c.snapshot().actor != id; ++turns)
    {
        check(turns < 12 && submit(c, "end"), "Reach the wanted turn");
    }
}

void next_turn_of(CombatSession &c, EntityId id)
{
    turn_of(c, id);
    check(submit(c, "end"), "End its turn");
    turn_of(c, id);
}

// Nothing but the end of its turn is left to it.
bool helpless_turn(const CombatSession &c)
{
    const auto commands = c.legal_commands();
    return commands.size() == 1 && commands.front().verb == "end";
}

struct Roll
{
    int natural{}, bonus{}, against{};

    [[nodiscard]] bool succeeds() const
    {
        return natural + bonus >= against;
    }
};

// The last d20 the log shows on a line that begins with `start`.
Roll last_roll(const CombatSession &c, const std::string &start)
{
    const auto log = c.snapshot().log();
    for (auto line = log.rbegin(); line != log.rend(); ++line)
    {
        const auto at = line->find("d20 ");
        if (line->starts_with(start) && at != std::string::npos)
        {
            std::istringstream in(line->substr(at + 4));
            Roll roll;
            std::string plus, versus, kind;
            in >> roll.natural >> plus;
            if (plus.starts_with('('))
            {
                in >> plus; // A check names its Advantage before its bonus.
            }
            check(bool(in >> roll.bonus >> versus), "Read " + *line);
            if (versus == "=")
            {
                int total{};
                check(bool(in >> total >> versus) && total == roll.natural + roll.bonus,
                      "The log shows the correct total: " + *line);
            }
            check(versus == "vs" && bool(in >> kind >> roll.against), "Read " + *line);
            return roll;
        }
    }
    throw test::CheckFailure("No roll logged for " + start);
}

// The last "takes N <type> damage" the log shows for `name`; 0 for none.
int damage_logged(const CombatSession &c, const std::string &name, std::string_view type)
{
    const auto start = name + " takes ";
    const auto log = c.snapshot().log();
    for (auto line = log.rbegin(); line != log.rend(); ++line)
    {
        if (line->starts_with(start) && line->find(type) != std::string::npos)
        {
            return std::stoi(line->substr(start.size()));
        }
    }
    return 0;
}

struct Strike
{
    Roll attack;
    int damage{};
};

Strike strike(CombatSession &c, std::string_view verb, EntityId target)
{
    const auto attacker = unit(c, c.snapshot().actor).name;
    const int before = unit(c, target).hit_points;
    check(submit(c, verb, target), "Attack with " + std::string(verb));
    return {last_roll(c, attacker + " -> "), before - unit(c, target).hit_points};
}

// --- Enchanted weapons ------------------------------------------------------

Strike fighter_strikes(const RulesModule &module, const std::string &weapon, const std::string &foe,
                       std::string_view verb, std::uint64_t seed)
{
    const Cell beside{2, 1}, far{6, 1};
    auto c = begin(module,
                   {member(module, hero_id, fighter().sheet(), {1, 1}, {weapon}),
                    {foe_id, foe, "Foe", Side::opposition, verb == "melee" ? beside : far}},
                   seed);
    turn_of(*c, hero_id);
    return strike(*c, verb, foe_id);
}

// A weapon's bonus or penalty counts on its attack rolls and on its damage; a
// weapon of bane's is larger against the Undead.
void weapon_bonuses()
{
    struct Case
    {
        std::string weapon, mundane, foe;
        std::string_view verb;
        int bonus;
    };

    const auto module = rules("creature corpse 1 1000 0 30 5 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                              "type corpse undead\n");
    const std::array cases{Case{"longbow+1", "longbow", "dummy", "ranged", 1},
                           Case{"longsword+1:undead", "longsword", "dummy", "melee", 1},
                           Case{"longsword+1:undead", "longsword", "corpse", "melee", 3},
                           Case{"longsword-2:cursed", "longsword", "dummy", "melee", -2}};
    for (const auto &[weapon, mundane, foe, verb, bonus] : cases)
    {
        for (std::uint64_t seed = 1; seed <= 20; ++seed)
        {
            const auto plain = fighter_strikes(*module, mundane, foe, verb, seed);
            const auto magic = fighter_strikes(*module, weapon, foe, verb, seed);
            const bool hit = plain.attack.natural != 1;
            check(magic.attack.natural == plain.attack.natural &&
                      magic.attack.bonus == plain.attack.bonus + bonus,
                  weapon + " adds its bonus to the attack roll against a " + foe);
            check(magic.damage == (hit ? plain.damage + bonus : 0),
                  weapon + " adds its bonus to the damage against a " + foe);
        }
    }
}

// A lit Flame Tongue deals 2d6 more Fire damage on a hit, a doused one none.
void flame_tongue_fire()
{
    const auto module = rules();
    const auto second_turn_damage = [&](bool lit, bool doused, std::uint64_t seed)
    {
        auto c = begin(
            *module,
            {member(*module, hero_id, fighter().sheet(), {1, 1}, {"longsword+1:flame_tongue"}),
             {foe_id, "dummy", "Foe", Side::opposition, {2, 1}}},
            seed);
        turn_of(*c, hero_id);
        check(!lit || submit(*c, "ignite_flame_tongue"), "Light the blade");
        next_turn_of(*c, hero_id);
        check(!doused || submit(*c, "douse_flame_tongue"), "Douse the blade");
        return strike(*c, "melee", foe_id);
    };
    int least = 99, most = 0;
    for (std::uint64_t seed = 1; seed <= trials; ++seed)
    {
        const auto cold = second_turn_damage(false, false, seed);
        check(second_turn_damage(true, true, seed).damage == cold.damage,
              "A doused blade deals no Fire damage");
        if (cold.attack.natural == 1 || cold.attack.natural == 20)
        {
            continue; // A miss burns nothing and a Critical Hit doubles the dice.
        }
        const int fire = second_turn_damage(true, false, seed).damage - cold.damage;
        least = std::min(least, fire);
        most = std::max(most, fire);
    }
    check(least >= 2 && most <= 12 && most > 6, "A lit blade's hit deals 2d6 Fire damage more");
}

// A cursed sword cannot be put away in a fight for a Torch or a bow, until
// Remove Curse lifts its hold.
void cursed_sword_binds_in_a_fight()
{
    const auto module = rules();
    const auto priest = preparing(made("cleric", 5).sheet(), "remove_curse");
    for (const bool cursed : {false, true})
    {
        auto c = begin(*module, {member(*module, hero_id, fighter().sheet(), {1, 1},
                                        {cursed ? "longsword-2:cursed" : "longsword"},
                                        {{"torch"}, {"longbow"}}),
                                 member(*module, other_id, priest, {1, 2}, {}),
                                 {foe_id, "dummy", "Foe", Side::opposition, {2, 1}}});
        turn_of(*c, hero_id);
        check(offered(*c, "melee") && offered(*c, "torch") == !cursed &&
                  offered(*c, "shoot") == !cursed,
              "Only a cursed sword keeps its wielder from the Torch and the bow");
        if (cursed)
        {
            turn_of(*c, other_id);
            check(submit(*c, "remove_curse", hero_id), "Cast Remove Curse on the wielder");
            turn_of(*c, hero_id);
            check(offered(*c, "torch") && offered(*c, "shoot"),
                  "Remove Curse frees the wielder's hand");
        }
    }
}

// --- Charged and used items ---------------------------------------------------

// The Wand of Lightning Bolts and the Necklace of Missiles deal 8d6 to each
// creature in their area, half to one that saves against DC 15.
void eight_dice_items()
{
    struct Case
    {
        std::string item;
        std::vector<std::string> readied;
        std::string_view verb;
        std::string type;
        Cell outside;
    };

    const auto module = rules();
    const std::array cases{Case{"wand:lightning_bolts",
                                {"wand:lightning_bolts"},
                                "lightning_bolt_item",
                                "Lightning",
                                {4, 3}},
                           Case{"necklace_of_missiles", {}, "fireball_item", "Fire", {11, 1}}};
    for (const auto &item : cases)
    {
        int most = 0;
        for (std::uint64_t seed = 1; seed <= trials; ++seed)
        {
            auto c = begin(*module,
                           {member(*module, hero_id, fighter().sheet(), {1, 1}, item.readied,
                                   {{item.item, 3}}),
                            {foe_id, "frail", "Frail", Side::opposition, {6, 1}},
                            {other_id, "stout", "Stout", Side::opposition, {7, 1}},
                            {4, "frail", "Outside", Side::opposition, item.outside}},
                           seed);
            turn_of(*c, hero_id);
            cast_at(*c, item.verb, {6, 1});
            const int full = lost(*c, foe_id);
            most = std::max(most, full);
            check(full >= 8 && full <= 48 && damage_logged(*c, "Frail", item.type) == full,
                  item.item + " deals 8d6 " + item.type + " damage");
            check(last_roll(*c, "Stout Dexterity save").against == 15 &&
                      lost(*c, other_id) == full / 2,
                  item.item + " deals half on a Dexterity save against DC 15");
            check(lost(*c, 4) == 0, item.item + " spares a creature outside its area");
        }
        check(most > 30, item.item + " rolls more than five dice");
    }
}

// The Javelin of Lightning's bolt deals 4d6 to a creature in its line, half on
// a save, and its hit adds 4d6 to the javelin's 1d6 + 3.
void javelin_damage()
{
    const auto module = rules();
    const auto thrown = [&](const std::string &between, std::uint64_t seed)
    {
        auto c =
            begin(*module,
                  {member(*module, hero_id, fighter().sheet(), {1, 1}, {}, {{"javelin:lightning"}}),
                   {foe_id, "dummy", "Target", Side::opposition, {6, 1}},
                   {other_id, between, "Between", Side::opposition, {3, 1}}},
                  seed);
        turn_of(*c, hero_id);
        check(submit(*c, "javelin_lightning", foe_id), "Throw the javelin's bolt");
        return c;
    };
    int hits = 0;
    for (std::uint64_t seed = 1; seed <= trials; ++seed)
    {
        auto failed = thrown("frail", seed);
        auto saved = thrown("stout", seed);
        const int full = lost(*failed, other_id);
        check(full >= 4 && full <= 24 && last_roll(*failed, "Between Dexterity save").against == 13,
              "The bolt deals 4d6 on a failed Dexterity save against DC 13");
        check(lost(*saved, other_id) == full / 2, "The bolt deals half on a save");
        const int natural = last_roll(*failed, "Hero1 -> Target").natural;
        const int struck = lost(*failed, foe_id);
        const int lightning = damage_logged(*failed, "Target", "Lightning");
        if (natural != 1 && natural != 20)
        {
            ++hits;
            check(lightning >= 4 && lightning <= 24 && struck - lightning >= 4 &&
                      struck - lightning <= 9,
                  "A hit deals the javelin's damage and 4d6 Lightning");
        }
        check(natural != 1 || struck == 0, "A miss deals nothing");
        next_turn_of(*failed, hero_id);
        check(!offered(*failed, "javelin_lightning"), "The bolt is not to be had twice");
    }
    check(hits > 0, "Some javelins hit");
}

por::Equipment original_item(std::uint8_t type, std::array<std::uint8_t, 3> effects, int bonus = 0,
                             bool cursed = false)
{
    por::Equipment item;
    item.stored.type = type;
    item.stored.magic_bonus = static_cast<std::int8_t>(bonus);
    item.stored.effect_codes = effects;
    item.stored.cursed_raw = cursed ? 1 : 0;
    item.stored.stack_size = 1;
    return item;
}

// The ID of the item the party is awarded, as its first member carries it.
std::uint64_t awarded(CampaignParty &party, MemberId id, const por::Equipment &item)
{
    check(party.award_loot({}, {item}, "test:item"), "Collect the item");
    return party.member(id).character.inventory().items().back().id;
}

// A fight of the whole party, its members in a column, against a foe beside the
// first; finish() brings the party back to the campaign.
std::unique_ptr<CombatSession> campaign_fight(CampaignParty &party, const std::string &foe,
                                              std::uint64_t seed = 5)
{
    auto participants = party.participants();
    for (std::size_t n = 0; n < participants.size(); ++n)
    {
        participants[n].cell = {1, 1 + static_cast<int>(n)};
    }
    participants.push_back({98, foe, "Foe", Side::opposition, {2, 1}});
    party.begin_combat();
    auto c = party.rule_module().create(
        {{board_width, board_height, std::vector<Terrain>(board_width * board_height)},
         std::move(participants),
         party.state().next_combat_scope},
        seed);
    test::keep_initiative(*c);
    return c;
}

void finish(CampaignParty &party, const CombatSession &c)
{
    party.apply_combat(c.snapshot());
    party.end_combat();
}

// The bolt stays spent into the next fight, and a Long Rest gives it back.
void javelin_returns_with_a_long_rest()
{
    CampaignParty party(rules(), GoldBoxGame::pool_of_radiance);
    const auto id = party.add_pc(fighter());
    (void)awarded(party, id, original_item(21, {1, 83, 0}));
    const auto bolt_offered = [&](bool throw_it)
    {
        auto c = campaign_fight(party, "dummy");
        turn_of(*c, id);
        const bool found = offered(*c, "javelin_lightning");
        check(!throw_it || submit(*c, "javelin_lightning", 98), "Throw the bolt");
        finish(party, *c);
        return found;
    };
    check(bolt_offered(true), "The javelin has its bolt");
    check(!bolt_offered(false), "The bolt is spent in the next fight too");
    check(party.rest(RestKind::long_rest).has_value(), "Take a Long Rest");
    check(bolt_offered(false), "A Long Rest gives the bolt back");
}

// A Potion of Speed: +2 AC, doubled Speed and a second action for ten rounds,
// with no Concentration.
void potion_of_speed()
{
    const auto module = rules();
    auto c = begin(*module, {member(*module, hero_id, fighter().sheet(), {1, 1}, {"longsword"},
                                    {{"potion_of_speed"}}),
                             {foe_id, "dummy", "Foe", Side::opposition, {2, 1}}});
    turn_of(*c, hero_id);
    const auto before = unit(*c, hero_id);
    check(submit(*c, "potion_of_speed_item", hero_id), "Drink the potion");
    for (int round = 1; round <= 9; ++round)
    {
        next_turn_of(*c, hero_id);
        const auto now = unit(*c, hero_id);
        check(now.armor_class == before.armor_class + 2 &&
                  now.movement_feet == 2 * before.movement_feet,
              "The drinker has 2 more AC and twice the Speed for a minute");
        check(!shows(*c, hero_id, "Concentrating"), "The potion needs no Concentration");
        check(submit(*c, "melee", foe_id) && offered(*c, "dash"),
              "The drinker has an action left after the first");
    }
    next_turn_of(*c, hero_id);
    check(unit(*c, hero_id).armor_class == before.armor_class && !shows(*c, hero_id, "Haste"),
          "The potion wears off after ten rounds");
}

// A Potion of Speed ends without Haste's wave of lethargy, and losing
// Concentration on another spell does not end it.
void speed_ends_without_lethargy()
{
    const auto module = rules();
    auto c = begin(*module, {member(*module, hero_id, fighter().sheet(), {1, 1}, {"longsword"},
                                    {{"potion_of_speed"}}),
                             {foe_id, "dummy", "Foe", Side::opposition, {2, 1}}});
    turn_of(*c, hero_id);
    check(submit(*c, "potion_of_speed_item", hero_id), "Drink the potion");
    for (int round = 1; round <= 10; ++round)
    {
        next_turn_of(*c, hero_id);
    }
    check(!shows(*c, hero_id, "Haste") && offered(*c, "melee"),
          "The drinker acts as usual once the potion wears off");

    auto priest = made("cleric", 5).sheet();
    for (const std::string spell : {"bless", "shield_of_faith"})
    {
        auto &prepared = priest.prepared_spells;
        if (std::find(prepared.begin(), prepared.end(), spell) == prepared.end())
        {
            *std::find_if(prepared.begin(), prepared.end(),
                          [](const auto &other)
                          {
                              return other != "bless";
                          }) = spell;
        }
    }
    auto held = begin(*module, {member(*module, hero_id, priest, {1, 1}, {"mace"},
                                       {{"potion_of_speed"}, {"dust_of_disappearance"}}),
                                {other_id, "dummy", "Ally", Side::party, {1, 2}},
                                {foe_id, "dummy", "Foe", Side::opposition, {8, 1}}});
    turn_of(*held, hero_id);
    check(submit(*held, "bless", hero_id), "Begin Bless");
    (void)submit(*held, "spell_cast");
    check(shows(*held, hero_id, "Concentrating") && submit(*held, "potion_of_speed_item", hero_id),
          "Drink the potion while concentrating");
    next_turn_of(*held, hero_id);
    check(submit(*held, "dust_of_disappearance_item") && shows(*held, other_id, "Invisible"),
          "Throw the dust");
    check(submit(*held, "shield_of_faith", hero_id) && logged(*held, "Hero1 loses Concentration."),
          "Another spell ends the Concentration on Bless");
    check(shows(*held, hero_id, "Haste") && shows(*held, other_id, "Invisible") &&
              !shows(*held, hero_id, "lethargy"),
          "The potion and the dust need no Concentration");
}

// A Potion of Giant Strength drunk in camp makes Strength 21 (a modifier of 5
// for the fighter's 3) for an hour, into the next fight.
void potion_of_giant_strength()
{
    CampaignParty party(rules(), GoldBoxGame::pool_of_radiance);
    auto armed = fighter();
    const auto sword = armed.add_item({.definition_id = "longsword", .name = "Longsword"});
    const auto id = party.add_pc(std::move(armed));
    party.equip(id, sword);
    const auto potion = awarded(party, id, original_item(84, {1, 82, 0}, 1));
    const auto attack = [&]
    {
        auto c = campaign_fight(party, "dummy");
        turn_of(*c, id);
        const auto result = strike(*c, "melee", 98);
        finish(party, *c);
        return result;
    };
    const auto usual = attack();
    check(usual.damage > 0, "The compared attack hits");
    const auto strengthened_by = [&](int gain, const std::string &when)
    {
        const auto now = attack();
        check(now.attack.bonus == usual.attack.bonus + gain && now.damage == usual.damage + gain,
              when);
    };
    party.drink_potion(id, potion);
    check(!party.member(id).character.inventory().find(potion), "The potion is drunk up");
    strengthened_by(2, "Strength 21 adds 2 to the attack roll and the damage");
    party.advance_time(std::chrono::minutes{58});
    strengthened_by(2, "The Strength lasts most of an hour");
    party.advance_time(std::chrono::minutes{3});
    strengthened_by(0, "An hour later the Strength is the fighter's own");
}

// Strength 21, or 19 from the Gauntlets of Ogre Power, counts on an Unarmed
// Strike as on a weapon: the fighter's modifier is 3. A Monk's uses it when it
// is better than the Dexterity its Martial Arts would use, the Bonus Action's
// strike too.
void great_strength_barehanded()
{
    const auto module = rules();
    const auto blow = [&](const CharacterSheet &sheet, std::string_view verb,
                          const std::vector<std::string> &worn, bool drinks)
    {
        auto c = begin(
            *module, {member(*module, hero_id, sheet, {1, 1}, worn, {{"potion_of_giant_strength"}}),
                      {foe_id, "dummy", "Foe", Side::opposition, {2, 1}}});
        turn_of(*c, hero_id);
        if (drinks)
        {
            check(submit(*c, "potion_of_giant_strength_item", hero_id), "Drink the potion");
            next_turn_of(*c, hero_id);
        }
        return strike(*c, verb, foe_id);
    };
    for (const auto &[klass, verb] :
         {std::pair{"fighter", "melee"}, {"monk", "melee"}, {"monk", "martial_arts"}})
    {
        const auto sheet = made(klass).sheet();
        const auto usual = blow(sheet, verb, {}, false), giant = blow(sheet, verb, {}, true);
        const auto ogre = blow(sheet, verb, {"gauntlets_of_ogre_power"}, false);
        const auto what = std::string(klass) + "'s " + verb;
        check(usual.damage > 0 && giant.damage > 0, "The compared strikes hit");
        check(giant.attack.bonus == usual.attack.bonus + 2 &&
                  ogre.attack.bonus == usual.attack.bonus + 1,
              "Great Strength adds to the attack roll of a " + what);
        check(ogre.damage == usual.damage + 1, "And to its damage");
    }
    const auto brawler = fighter().sheet();
    check(blow(brawler, "melee", {}, true).damage == 1 + 5, "An Unarmed Strike deals 1 + Strength");
}

// A creature's sheet with the ability scores' modifiers its weapons use.
int modifier_of(const CharacterSheet &sheet, Ability ability)
{
    return sheet.modifiers[ability];
}

// The hero in the fight's first turn, or its second after a Potion of Giant
// Strength.
std::unique_ptr<CombatSession> armed_hero(const RulesModule &module, const CharacterSheet &sheet,
                                          const std::vector<std::string> &readied, bool drinks,
                                          std::vector<Carried> carried = {}, Cell foe = {2, 1})
{
    carried.push_back({"potion_of_giant_strength"});
    auto c = begin(module, {member(module, hero_id, sheet, {1, 1}, readied, carried),
                            {foe_id, "dummy", "Foe", Side::opposition, foe}});
    turn_of(*c, hero_id);
    if (drinks)
    {
        check(submit(*c, "potion_of_giant_strength_item", hero_id), "Drink the potion");
        next_turn_of(*c, hero_id);
    }
    return c;
}

// The attack bonus and the damage bonus: the least damage of many hits, less the
// least the weapon's die rolls.
struct Accuracy
{
    int attack{}, damage{};
};

// A Finesse or thrown weapon, an off-hand attack and a Monk's Unarmed Strike with
// a weapon in hand each use great Strength when it beats the ability they had.
void great_strength_with_weapons()
{
    const auto module = rules();
    auto weak = drafted("rogue");
    weak.rolls[0] = {{4, 4, 2, 1}, 3}; // Strength 10 before the background's
    const auto rogue = raised(weak, 1).sheet(), monk = made("monk").sheet();
    const int usual =
        std::max(modifier_of(rogue, Ability::strength), modifier_of(rogue, Ability::dexterity));
    check(modifier_of(rogue, Ability::dexterity) > modifier_of(rogue, Ability::strength) &&
              usual < 4,
          "The rogue's Dexterity is its better ability");

    // The least damage a plain hit deals over many fights: 1 on the die and the bonus.
    const auto measure = [&](const CharacterSheet &sheet, const std::vector<std::string> &readied,
                             std::string_view verb, bool drinks, Cell foe)
    {
        Accuracy result{0, 99};
        for (std::uint64_t seed = 1; seed <= 60; ++seed)
        {
            auto worn = readied;
            auto c = begin(
                *module,
                {member(*module, hero_id, sheet, {1, 1}, worn, {{"potion_of_giant_strength"}}),
                 {foe_id, "dummy", "Foe", Side::opposition, foe}},
                seed);
            turn_of(*c, hero_id);
            if (drinks)
            {
                check(submit(*c, "potion_of_giant_strength_item", hero_id), "Drink the potion");
                next_turn_of(*c, hero_id);
            }
            if (verb == "light_melee")
            {
                (void)strike(*c, "melee", foe_id);
            }
            const auto blow = strike(*c, verb, foe_id);
            result.attack = blow.attack.bonus;
            if (blow.damage > 0 && blow.attack.natural < 20)
            {
                result.damage = std::min(result.damage, blow.damage - 1);
            }
        }
        return result;
    };
    const std::string gauntlets = "gauntlets_of_ogre_power";
    const auto compare = [&](const CharacterSheet &sheet, std::vector<std::string> readied,
                             std::string_view verb, int before, bool adds_damage, Cell foe)
    {
        const auto what = std::string(verb) + " with a " + readied.front();
        const auto plain = measure(sheet, readied, verb, false, foe);
        const auto giant = measure(sheet, readied, verb, true, foe);
        readied.push_back(gauntlets);
        const auto ogre = measure(sheet, readied, verb, false, foe);
        check(giant.attack == plain.attack + 5 - before && ogre.attack == plain.attack + 4 - before,
              "Great Strength adds to the attack roll of a " + what);
        check(giant.damage == plain.damage + (adds_damage ? 5 - before : 0) &&
                  ogre.damage == plain.damage + (adds_damage ? 4 - before : 0),
              "And to its damage, where its ability counts: " + what);
    };
    compare(rogue, {"rapier"}, "melee", usual, true, {2, 1});
    compare(rogue, {"dagger"}, "ranged", usual, true, {4, 1});
    // The extra attack of the Light property adds no ability modifier to damage.
    compare(rogue, {"dagger", "dagger"}, "light_melee", usual, false, {2, 1});
    const auto brawn = fighter().sheet();
    compare(brawn, {"javelin"}, "ranged", modifier_of(brawn, Ability::strength), true, {4, 1});
    const int nimble =
        std::max(modifier_of(monk, Ability::strength), modifier_of(monk, Ability::dexterity));
    compare(monk, {"quarterstaff"}, "martial_arts", nimble, true, {2, 1});
    check(measure(rogue, {"shortbow"}, "ranged", true, {4, 1}).attack ==
              measure(rogue, {"shortbow"}, "ranged", false, {4, 1}).attack,
          "A bow keeps to Dexterity");

    // The staff's enchantment is the staff's alone.
    check(measure(monk, {"quarterstaff+2"}, "martial_arts", false, {2, 1}).attack ==
              measure(monk, {"quarterstaff"}, "martial_arts", false, {2, 1}).attack,
          "An Unarmed Strike has no bonus from the magic staff in hand");
}

// Shillelagh may use the spellcasting ability in place of Strength, so a Druid
// with great Strength keeps the better of the two.
void great_strength_with_shillelagh()
{
    const auto module = rules();
    auto d = drafted("druid");
    d.cantrips = std::vector<std::string>{"shillelagh", "produce_flame"};
    const auto druid = raised(d, 1).sheet();
    const auto blow = [&](std::vector<std::string> readied)
    {
        auto c = armed_hero(*module, druid, readied, false);
        check(submit(*c, "shillelagh"), "Cast Shillelagh");
        return strike(*c, "melee", foe_id);
    };
    const auto wise = blow({"quarterstaff"});
    const auto strong = blow({"quarterstaff", "gauntlets_of_ogre_power"});
    const int gain =
        4 - std::max(modifier_of(druid, Ability::wisdom), modifier_of(druid, Ability::strength));
    check(gain > 0 && strong.attack.bonus == wise.attack.bonus + gain &&
              strong.damage == wise.damage + gain,
          "The gauntlets' Strength counts where it is the better ability");
}

// A Potion of Giant Strength changes no shape: its drinker still draws a bow and
// a Torch and throws a javelin, has no Wild Shape to leave, and keeps the
// Strength while Incapacitated.
void giant_strength_is_no_shape()
{
    const auto module = rules();
    auto c = armed_hero(*module, fighter().sheet(), {"longsword"}, true,
                        {{"torch"}, {"longbow"}, {"javelin", 2}});
    check(offered(*c, "torch") && offered(*c, "shoot") && offered(*c, "throw"),
          "The drinker still uses what it carries");
    const auto druid = armed_hero(*module, made("druid", 2).sheet(), {"quarterstaff"}, true);
    check(offered(*druid, "wild_shape_wolf") && !offered(*druid, "leave_wild_shape"),
          "The drinker has no shape to leave");

    auto stunned = begin(
        *module,
        {afflicted(*module, member(*module, hero_id, fighter().sheet(), {1, 1}, {"longsword"}),
                   {{fx::EffectKind::giant_strength, hero_id, 0, 60 * minute_ms},
                    {fx::EffectKind::stunned, hero_id, 0, 6000}}),
         {foe_id, "dummy", "Foe", Side::opposition, {2, 1}}});
    turn_of(*stunned, hero_id);
    check(!logged(*stunned, "leaves Wild Shape"), "The drinker leaves no Wild Shape");
}

// True Strike uses the spellcasting ability whatever the Strength, and keeps its
// own Radiant die beside a giant's Strength.
void true_strike_with_giant_strength()
{
    const auto module = rules();
    auto d = drafted("wizard");
    d.cantrips = std::vector<std::string>{"true_strike", "fire_bolt", "ray_of_frost"};
    const auto mage = raised(d, 5).sheet();
    const auto blow = [&](bool drinks)
    {
        auto c = armed_hero(*module, mage, {"dagger"}, drinks);
        const auto line = strike(*c, "true_strike", foe_id);
        check(line.damage == 0 || logged(*c, "Radiant"), "The strike has its Radiant die");
        return line.attack.bonus;
    };
    check(blow(true) == blow(false), "True Strike keeps to the spellcasting ability");
}

// Dust of Disappearance turns its user and the allies within 10 feet Invisible:
// attacks on them have Disadvantage, and one that attacks is seen again.
void dust_of_disappearance()
{
    const auto module = rules();
    const auto sheet = fighter().sheet();
    auto c =
        begin(*module,
              {member(*module, hero_id, sheet, {3, 3}, {"longsword"}, {{"dust_of_disappearance"}}),
               member(*module, 4, sheet, {5, 3}, {}),
               member(*module, 5, sheet, {6, 3}, {}),
               {foe_id, "dummy", "Foe", Side::opposition, {3, 2}}});
    turn_of(*c, hero_id);
    check(submit(*c, "dust_of_disappearance_item"), "Throw the dust");
    check(shows(*c, hero_id, "Invisible") && shows(*c, 4, "Invisible") &&
              !shows(*c, 5, "Invisible"),
          "The dust hides its user and the ally 10 feet away, not the one 15 feet away");
    turn_of(*c, foe_id);
    check(submit(*c, "melee", hero_id) && logged(*c, "(disadvantage)"),
          "An attack on an Invisible creature has Disadvantage");
    turn_of(*c, hero_id);
    check(submit(*c, "melee", foe_id) && !shows(*c, hero_id, "Invisible") &&
              shows(*c, 4, "Invisible"),
          "Attacking ends the attacker's Invisible condition alone");
}

// The dust lasts 2d4 minutes, the same for everyone it hides.
void dust_lasts_minutes()
{
    unsigned shortest = 99, longest = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        CampaignParty party(rules(), GoldBoxGame::pool_of_radiance);
        const auto id = party.add_pc(fighter()), friend_id = party.add_pc(fighter());
        (void)awarded(party, id, original_item(84, {1, 86, 0}, 1));
        auto c = campaign_fight(party, "dummy", seed);
        turn_of(*c, id);
        check(submit(*c, "dust_of_disappearance_item"), "Throw the dust");
        finish(party, *c);
        const auto hidden = [&](MemberId who)
        {
            const auto effects = party.status_effects(who);
            return std::any_of(effects.begin(), effects.end(),
                               [](const auto &effect)
                               {
                                   return effect.name.source == "Invisible";
                               });
        };
        unsigned minutes = 0;
        for (; hidden(id) && minutes < 60; ++minutes)
        {
            check(hidden(friend_id), "The dust lasts as long on an ally");
            party.advance_time(std::chrono::minutes{1});
        }
        check(!hidden(friend_id), "The dust wears off everyone at once");
        shortest = std::min(shortest, minutes);
        longest = std::max(longest, minutes);
    }
    check(shortest >= 1 && shortest <= 3 && longest >= 7 && longest <= 8,
          "The dust lasts 2d4 minutes");
}

// --- Worn items ---------------------------------------------------------------

struct Blast
{
    Roll save;
    int damage{};
};

// A Fireball (DC 15) from a foe's Necklace of Missiles at the fighter.
Blast fireball_on(const RulesModule &module, const std::vector<std::string> &worn,
                  std::uint64_t seed)
{
    auto c = begin(module,
                   {member(module, hero_id, fighter().sheet(), {7, 1}, worn),
                    member(module, foe_id, fighter().sheet(), {1, 1}, {},
                           {{"necklace_of_missiles", 1}}, Side::opposition)},
                   seed);
    turn_of(*c, foe_id);
    cast_at(*c, "fireball_item", {7, 1});
    return {last_roll(*c, "Hero1 Dexterity save"), damage_logged(*c, "Hero1", "Fire")};
}

// What an item adds to saving throws counts on every ability's save out of a
// fight, and in one it can turn a failure into a success, or the reverse.
void worn_save_bonuses()
{
    struct Case
    {
        std::string item;
        int bonus;
    };

    const auto module = rules();
    const auto sheet = fighter().sheet();
    const std::array cases{Case{"ring_of_protection+2", 2}, Case{"stone_of_good_luck", 1},
                           Case{"necklace-5:cursed", -5}};
    for (const auto &[item, bonus] : cases)
    {
        const std::vector<std::string> worn{item};
        for (const auto ability : {Ability::strength, Ability::dexterity, Ability::constitution,
                                   Ability::intelligence, Ability::wisdom, Ability::charisma})
        {
            check(module->saving_throw_bonus(sheet, worn, ability) ==
                      *module->saving_throw_bonus(sheet, {}, ability) + bonus,
                  item + " changes every saving throw");
        }
        int changed = 0;
        for (std::uint64_t seed = 1; seed <= 2 * trials; ++seed)
        {
            const auto bare = fireball_on(*module, {}, seed);
            const auto with = fireball_on(*module, worn, seed);
            check(with.save.natural == bare.save.natural &&
                      with.save.bonus == bare.save.bonus + bonus && with.save.against == 15,
                  item + " counts on a save in a fight");
            if (with.save.succeeds() != bare.save.succeeds())
            {
                ++changed;
                check(bonus > 0 ? with.damage == bare.damage / 2 : with.damage / 2 == bare.damage,
                      item + " decides whether the Fireball deals half");
            }
        }
        check(changed > 0, item + " decides some saves");
    }
}

// The Ring of Fire Resistance adds 4 to saves against fire, and to no other.
void fire_resistance_saves()
{
    const auto module = rules();
    const std::vector<std::string> ring{"ring_of_fire_resistance"};
    check(fireball_on(*module, ring, 5).save.bonus == fireball_on(*module, {}, 5).save.bonus + 4,
          "The ring adds 4 to the save against a Fireball");
    const auto against_lightning = [&](const std::vector<std::string> &worn)
    {
        auto c = begin(*module,
                       {member(*module, hero_id, fighter().sheet(), {7, 1}, worn),
                        member(*module, foe_id, fighter().sheet(), {1, 1}, {"wand:lightning_bolts"},
                               {{"wand:lightning_bolts", 1}}, Side::opposition)});
        turn_of(*c, foe_id);
        cast_at(*c, "lightning_bolt_item", {7, 1});
        return last_roll(*c, "Hero1 Dexterity save").bonus;
    };
    check(against_lightning(ring) == against_lightning({}),
          "The ring adds nothing against lightning");
}

// Remove Curse, cast in camp or bought at a temple, takes the cursed Necklace
// off its wearer, and the AC and the saves come back.
void cursed_necklace_is_removed()
{
    for (const bool temple : {false, true})
    {
        CampaignParty party(rules(), GoldBoxGame::pool_of_radiance);
        const auto id = party.add_pc(fighter());
        const auto priest = party.add_pc(made("cleric", 5));
        const auto necklace = awarded(party, id, original_item(76, {}, -5, true));
        const auto armor_class = party.profile(id).armor_class;
        const auto save = party.saving_throw_bonus(id, Ability::wisdom);
        party.equip(id, necklace);
        check(party.profile(id).armor_class == armor_class - 5 &&
                  party.saving_throw_bonus(id, Ability::wisdom) == *save - 5,
              "The necklace lowers AC and saves by 5");
        check(test::throws(
                  [&]
                  {
                      party.unequip(id, necklace);
                  }),
              "The cursed necklace cannot be taken off");
        if (temple)
        {
            check(party.temple_service_helps(id, TempleService::remove_curse),
                  "The temple can free the wearer");
            party.temple_service(id, TempleService::remove_curse, 0);
        }
        else
        {
            check(party.rest(RestKind::long_rest).has_value(), "Rest to prepare spells");
            const auto sheet = preparing(party.member(priest).character.sheet(), "remove_curse");
            party.choose_spells(priest, SpellChoices{{}, sheet.prepared_spells, {}, {}});
            party.use_camp_action(priest, id, "remove_curse");
        }
        check(party.member(id).equipped.empty() && party.profile(id).armor_class == armor_class &&
                  party.saving_throw_bonus(id, Ability::wisdom) == save,
              "Remove Curse takes the necklace off");
    }
}

// --- Ability checks -----------------------------------------------------------

// The natural roll, on a creature's second turn, of its Athletics check against
// vines no check can break.
int escape_roll(const RulesModule &module, Participant who, std::vector<Affliction> afflictions,
                std::uint64_t seed, std::optional<int> wall_column = {},
                std::string_view first_action = {})
{
    const auto name = who.name;
    afflictions.push_back({fx::EffectKind::entangle, foe_id, 30});
    auto c = begin(module,
                   {afflicted(module, std::move(who), afflictions),
                    {foe_id, "dummy", "Source", Side::opposition, {6, 1}}},
                   seed, wall_column);
    turn_of(*c, hero_id);
    check(first_action.empty() || submit(*c, first_action), "Act on the first turn");
    next_turn_of(*c, hero_id);
    check(submit(*c, "escape"), "Struggle against the vines");
    return last_roll(*c, name + " Athletics check").natural;
}

// Enhance Ability read from a scroll (the original's Strength) gives Athletics
// checks Advantage while it lasts, under Concentration.
void enhance_ability_scroll()
{
    const auto module = rules();
    const auto wizard = member(*module, hero_id, made("wizard").sheet(), {1, 1}, {},
                               {{"scroll:arcane:enhance_ability"}});
    int better = 0;
    for (std::uint64_t seed = 1; seed <= trials; ++seed)
    {
        const int plain = escape_roll(*module, wizard, {}, seed);
        const int enhanced = escape_roll(*module, wizard, {}, seed, {}, "enhance_ability_scroll");
        check(enhanced >= plain, "Advantage never keeps the lower die");
        better += enhanced > plain ? 1 : 0;
        const Affliction ending{fx::EffectKind::enhance_ability, hero_id, 0, 3000};
        check(escape_roll(*module, wizard, {ending}, seed) == plain,
              "Once the spell has ended the check is an ordinary one");
    }
    check(better > 0, "The scroll gives Athletics checks Advantage");
    auto c = begin(*module, {wizard, {foe_id, "dummy", "Foe", Side::opposition, {6, 1}}});
    turn_of(*c, hero_id);
    check(submit(*c, "enhance_ability_scroll", hero_id) && shows(*c, hero_id, "Concentrating"),
          "The scroll's spell needs Concentration");
}

// How many of many Athletics checks roll 11 or more: half of ordinary checks, a
// quarter of those with Disadvantage.
int high_rolls(const RulesModule &module, const std::vector<Affliction> &afflictions,
               std::optional<int> wall_column = {})
{
    int high = 0;
    for (std::uint64_t seed = 1; seed <= 400; ++seed)
    {
        const Participant dummy{hero_id, "dummy", "Hero1", Side::party, {1, 1}};
        high += escape_roll(module, dummy, afflictions, seed, wall_column) >= 11 ? 1 : 0;
    }
    return high;
}

constexpr Affliction fear{fx::EffectKind::frightened, foe_id, 30, minute_ms, 6000};
constexpr Affliction poison{fx::EffectKind::poisoned, foe_id, 0, 12000};

// Frightened, while the source is in sight, and Poisoned give ability checks
// Disadvantage.
void condition_checks()
{
    constexpr int fair = 170, poor = 130; // Of 400: half is 200, a quarter 100.
    const auto module = rules();
    check(high_rolls(*module, {}) > fair, "An ordinary check is one d20");
    check(high_rolls(*module, {poison}) < poor, "Poisoned gives ability checks Disadvantage");
    check(high_rolls(*module, {fear}) < poor, "Frightened gives ability checks Disadvantage");
    check(high_rolls(*module, {fear}, 4) > fair,
          "Frightened leaves checks alone while its source is out of sight");
}

// --- Conditions -----------------------------------------------------------------

// Frightened gives attack rolls Disadvantage only while the source is in sight.
void frightened_attacks()
{
    const auto module = rules();
    for (const bool hidden : {false, true})
    {
        const Participant attacker{hero_id, "dummy", "Hero1", Side::party, {1, 1}};
        auto c = begin(*module,
                       {afflicted(*module, attacker, {fear}),
                        {foe_id, "dummy", "Source", Side::opposition, {6, 1}},
                        {other_id, "dummy", "Beside", Side::opposition, {2, 1}}},
                       5, hidden ? std::optional{4} : std::nullopt);
        turn_of(*c, hero_id);
        check(submit(*c, "melee", other_id) && logged(*c, "(disadvantage)") == !hidden,
              "Fear hampers attacks exactly while its source is in sight");
    }
}

// What an 8d6 Lightning Bolt does to a creature with this condition.
std::unique_ptr<CombatSession> bolt_strikes(const RulesModule &module, const std::string &target,
                                            const std::vector<Affliction> &afflictions,
                                            std::uint64_t seed)
{
    auto c =
        begin(module,
              {member(module, hero_id, fighter().sheet(), {1, 1}, {"wand:lightning_bolts"},
                      {{"wand:lightning_bolts", 3}}),
               afflicted(module, {foe_id, target, "Foe", Side::opposition, {4, 1}}, afflictions)},
              seed);
    turn_of(*c, hero_id);
    cast_at(*c, "lightning_bolt_item", {4, 1});
    return c;
}

// Stunned and Petrified: no save against Dexterity, however good; attacks have
// Advantage; the turn is lost. Stone also halves all damage.
void stunned_and_petrified()
{
    struct Case
    {
        Affliction condition;
        int damage_divisor;
    };

    const auto module = rules();
    const std::array cases{Case{{fx::EffectKind::stunned, hero_id, 0, 6000}, 1},
                           Case{{fx::EffectKind::petrified, hero_id, 0, 4000000000u}, 2}};
    for (const auto &[condition, damage_divisor] : cases)
    {
        for (std::uint64_t seed = 1; seed <= 20; ++seed)
        {
            const int full = lost(*bolt_strikes(*module, "frail", {}, seed), foe_id);
            check(lost(*bolt_strikes(*module, "stout", {}, seed), foe_id) == full / 2,
                  "The stout creature saves when it can");
            auto c = bolt_strikes(*module, "stout", {condition}, seed);
            check(lost(*c, foe_id) == full / damage_divisor,
                  "It fails the Dexterity save, and stone halves the damage");
        }
        auto c = begin(
            *module,
            {{hero_id, "quick", "Hero1", Side::party, {1, 1}},
             afflicted(*module, {foe_id, "stout", "Foe", Side::opposition, {2, 1}}, {condition})});
        turn_of(*c, hero_id);
        check(submit(*c, "melee", foe_id) && logged(*c, "(advantage)"),
              "Attacks against it have Advantage");
        turn_of(*c, foe_id);
        check(helpless_turn(*c), "It can only end its turn");
        next_turn_of(*c, foe_id);
        const bool lasting = condition.kind == fx::EffectKind::petrified;
        check(helpless_turn(*c) == lasting, "Stunned ends on time; stone lasts");
    }
}

// A member a script turned to stone stays stone through a fight and the days
// after it.
void petrified_outlasts_the_fight()
{
    CampaignParty party(rules(), GoldBoxGame::pool_of_radiance);
    const auto statue = party.add_pc(fighter());
    const auto companion = party.add_pc(fighter());
    party.turn_to_stone(statue);
    const auto petrified = [&]
    {
        const auto effects = party.status_effects(statue);
        return std::any_of(effects.begin(), effects.end(),
                           [](const auto &e)
                           {
                               return e.name.source == "Petrified";
                           });
    };
    auto c = campaign_fight(party, "dummy");
    turn_of(*c, statue);
    check(helpless_turn(*c), "The statue does nothing in the fight");
    turn_of(*c, companion);
    finish(party, *c);
    check(petrified(), "The statue is stone after the fight");
    party.advance_time(std::chrono::hours{240});
    check(petrified(), "The statue is stone ten days later");
}

// --- Curses and lowered Hit Point maximums ----------------------------------------

constexpr unsigned day_ms = 86400000;

std::unique_ptr<CombatSession> priest_and_ally(const RulesModule &module, int cleric_level,
                                               const Affliction &harm)
{
    const auto priest = preparing(made("cleric", cleric_level).sheet(), "remove_curse");
    auto c = begin(
        module, {member(module, hero_id, priest, {1, 2}, {"mace"}),
                 afflicted(module, {other_id, "dummy", "Ally", Side::party, {1, 1}}, {harm}, 500),
                 {foe_id, "dummy", "Foe", Side::opposition, {8, 2}}});
    turn_of(*c, hero_id);
    return c;
}

// The Mummy's curse lets its victim regain no Hit Points, until Remove Curse or
// Greater Restoration ends it and gives back the maximum it took.
void rotting_curse_blocks_healing()
{
    const auto module = rules();
    const Affliction curse{fx::EffectKind::rotting_curse, 98, 40, day_ms};
    for (const auto &[level, cure] :
         {std::pair{5, "remove_curse"}, std::pair{9, "greater_restoration_curse"}})
    {
        auto c = priest_and_ally(*module, level, curse);
        check(unit(*c, other_id).max_hit_points == 960, "The curse has lowered the maximum");
        check(submit(*c, "cure_wounds", other_id) && unit(*c, other_id).hit_points == 500,
              "Healing does nothing for the cursed");
        next_turn_of(*c, hero_id);
        check(submit(*c, cure, other_id) && !shows(*c, other_id, "Cursed") &&
                  unit(*c, other_id).max_hit_points == 1000,
              std::string(cure) + " ends the curse and restores the maximum");
        next_turn_of(*c, hero_id);
        check(submit(*c, "cure_wounds", other_id) && unit(*c, other_id).hit_points > 500,
              "Healing works again");
    }
}

// Each day the curse takes 3d6 from the Hit Point maximum, which no Long Rest
// gives back; at 0 the victim is dust, beyond Raise Dead.
void rotting_curse_turns_to_dust()
{
    CampaignParty party(rules(), GoldBoxGame::pool_of_radiance);
    const auto id = party.add_pc(made("fighter", 5));
    auto state = party.checkpoint();
    test::set_condition(party.rule_module(), state.roster.front(), 10, false,
                        [](auto &effects)
                        {
                            fx::apply_spell_benefit(effects, {.scope = 1, .actor = 98}, "Mummy",
                                                    fx::EffectKind::rotting_curse, 0);
                        });
    party.restore(std::move(state));
    int maximum = party.hit_point_maximum(id);
    for (int day = 1; !party.member(id).vitals.dead; ++day)
    {
        check(day <= 20, "The curse kills in the end");
        party.advance_time(std::chrono::hours{24});
        if (party.member(id).vitals.dead)
        {
            break;
        }
        const int lowered = maximum - party.hit_point_maximum(id);
        check(lowered >= 3 && lowered <= 18, "A day of the curse takes 3d6");
        maximum -= lowered;
        if (day == 1)
        {
            const int hit_points = party.member(id).vitals.hit_points;
            check(party.rest(RestKind::long_rest).has_value(), "Take a Long Rest");
            check(party.hit_point_maximum(id) == maximum &&
                      party.member(id).vitals.hit_points == hit_points,
                  "A Long Rest restores neither the maximum nor Hit Points");
        }
    }
    check(maximum <= 18, "The victim dies only as its maximum reaches 0");
    check(!party.temple_service_helps(id, TempleService::raise_dead) &&
              party.temple_service_helps(id, TempleService::resurrection),
          "Only Resurrection helps the dust");
}

// Greater Restoration turns stone to flesh, or gives back a drained maximum.
void greater_restoration()
{
    const auto module = rules();
    auto c = priest_and_ally(*module, 9, {fx::EffectKind::petrified, 98, 1, 4000000000u});
    check(submit(*c, "greater_restoration_petrified", other_id) &&
              !shows(*c, other_id, "Petrified"),
          "Greater Restoration ends Petrified");
    turn_of(*c, other_id);
    check(offered(*c, "dash"), "The restored creature acts again");
    auto drained = priest_and_ally(*module, 9, {fx::EffectKind::life_drained, 98, 70, 4000000000u});
    check(unit(*drained, other_id).max_hit_points == 930, "The maximum was drained");
    check(submit(*drained, "greater_restoration_drained", other_id) &&
              unit(*drained, other_id).max_hit_points == 1000,
          "Greater Restoration restores the Hit Point maximum");
}

// A Wight's Life Drain lowers the Hit Point maximum until a Long Rest.
void life_drain_lasts_until_a_long_rest()
{
    CampaignParty party(rules(), GoldBoxGame::pool_of_radiance);
    const auto id = party.add_pc(made("fighter", 5));
    const int whole = party.hit_point_maximum(id);
    for (std::uint64_t seed = 1; party.hit_point_maximum(id) == whole; ++seed)
    {
        check(seed < 40, "A save against Life Drain fails in the end");
        auto c = campaign_fight(party, "wight", seed);
        turn_of(*c, 98);
        check(submit(*c, "melee", id), "The Wight attacks");
        finish(party, *c);
    }
    const int lowered = party.hit_point_maximum(id);
    party.advance_time(std::chrono::hours{1});
    check(lowered < whole && party.hit_point_maximum(id) == lowered,
          "The maximum stays lowered after the fight");
    check(party.rest(RestKind::long_rest).has_value(), "Take a Long Rest");
    check(party.hit_point_maximum(id) == whole, "A Long Rest restores the maximum");
    check(party.member(id).vitals.hit_points == whole, "A Long Rest restores every Hit Point");
}

// A Petrified creature is Immune to the Poisoned condition: a wyvern's sting
// leaves none, though it does its damage.
void petrified_shrugs_off_poison()
{
    const auto module = rules();
    for (const bool stone : {false, true})
    {
        std::vector<Affliction> afflictions;
        if (stone)
        {
            afflictions.push_back({fx::EffectKind::petrified, foe_id, 1, 4000000000u});
        }
        auto c = begin(
            *module,
            {afflicted(*module, {hero_id, "dummy", "Hero1", Side::party, {2, 1}}, afflictions),
             {other_id, "dummy", "Ally", Side::party, {8, 1}},
             {foe_id, "wyvern", "Wyvern", Side::opposition, {1, 1}}});
        turn_of(*c, foe_id);
        check(submit(*c, "melee", hero_id) && lost(*c, hero_id) > 0, "The wyvern stings");
        check(shows(*c, hero_id, "Poisoned") == !stone, "Only flesh is Poisoned");
    }
}

// --- Monsters --------------------------------------------------------------------

// A zombie dropped to 0 Hit Points saves (DC 5 + the damage) to keep 1, but not
// against Radiant damage or a Critical Hit.
void undead_fortitude()
{
    const auto module = rules("creature smiter 10 1000 0 30 30 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                              "damage_types smiter radiant radiant\n"
                              "creature crusher 10 1000 0 30 30 1 4 8 0 0 0 0 0 0 0 0 0 1 0\n");
    for (const std::string zombie : {"zombie", "juju-zombie"})
    {
        const auto felled = [&](const std::string &attacker, std::uint64_t seed)
        {
            auto c = begin(*module,
                           {{hero_id, attacker, "Hero1", Side::party, {1, 1}},
                            {foe_id,
                             zombie,
                             "Zombie",
                             Side::opposition,
                             {2, 1},
                             {},
                             VitalState{1, false, {}}}},
                           seed);
            turn_of(*c, hero_id);
            check(submit(*c, "melee", foe_id), "Strike the zombie");
            return c;
        };
        int stood = 0, fell = 0, critical = 0;
        for (std::uint64_t seed = 1; seed <= 2 * trials; ++seed)
        {
            auto c = felled("crusher", seed);
            const int natural = last_roll(*c, "Hero1 -> Zombie").natural;
            const auto after = unit(*c, foe_id);
            if (natural == 1)
            {
                continue;
            }
            check(unit(*felled("smiter", seed), foe_id).dead, "Radiant damage allows no save");
            if (natural == 20)
            {
                ++critical;
                check(after.dead, "A Critical Hit allows no save");
                continue;
            }
            const auto save = last_roll(*c, "Zombie Constitution save");
            check(save.against >= 14 && save.against <= 17, "The DC is 5 plus the 1d4 + 8 damage");
            check(save.succeeds() ? after.hit_points == 1 && !after.dead : after.dead,
                  "Exactly a made save leaves the zombie 1 Hit Point");
            ++(save.succeeds() ? stood : fell);
        }
        check(stood > 0 && fell > 0 && critical > 0, "A " + zombie + " meets every outcome");
    }
}

// A boar, or a creature in a Boar's form, attacks with Advantage at half its Hit
// Points or fewer.
void bloodied_fury()
{
    const auto module = rules();
    const auto attacks_with_advantage = [&](const Participant &boar)
    {
        auto c = begin(*module, {boar, {foe_id, "dummy", "Foe", Side::opposition, {2, 1}}});
        turn_of(*c, hero_id);
        check(submit(*c, "melee", foe_id), "The boar gores");
        return logged(*c, "(advantage)");
    };
    const auto form = std::find_if(fx::beast_forms.begin(), fx::beast_forms.end(),
                                   [](const auto &f)
                                   {
                                       return f.key == "boar";
                                   });
    check(form != fx::beast_forms.end(), "There is a Boar form");
    const Affliction shape{fx::EffectKind::wild_shape, hero_id,
                           static_cast<int>(form - fx::beast_forms.begin()) + 1, 3600000};
    for (const bool bloodied : {false, true})
    {
        check(attacks_with_advantage({hero_id,
                                      "wild-boar",
                                      "Boar",
                                      Side::party,
                                      {1, 1},
                                      {},
                                      VitalState{bloodied ? 9 : 10, false, {}}}) == bloodied,
              "A wild boar of 18 Hit Points is furious at 9");
        check(attacks_with_advantage(afflicted(*module,
                                               {hero_id, "dummy", "Druid", Side::party, {1, 1}},
                                               {shape}, bloodied ? 500 : 501)) == bloodied,
              "A Boar's form is furious at half Hit Points");
    }
}

// Web Walkers cross a Web unhindered; others are Restrained, or slowed if they
// save.
void web_walkers()
{
    const auto module = rules();
    const auto crosses = [&](const std::string &walker)
    {
        auto c = begin(*module, {{hero_id, "dummy", "Hero1", Side::party, {11, 5}},
                                 {foe_id, "drider", "Spinner", Side::opposition, {1, 1}},
                                 {other_id, walker, "Walker", Side::opposition, {3, 1}}});
        turn_of(*c, foe_id);
        cast_at(*c, "web_innate_bonus", {6, 1});
        turn_of(*c, other_id);
        const int before = unit(*c, other_id).movement_feet;
        check(submit_at(*c, "move", {6, 1}), "Walk into the web");
        return std::pair{shows(*c, other_id, "Restrained"),
                         before - unit(*c, other_id).movement_feet};
    };
    for (const std::string walker : {"drider", "phase-spider"})
    {
        check(crosses(walker) == std::pair{false, 15}, "A " + walker + " walks freely in a web");
    }
    check(crosses("frail").first, "A creature that fails its save is Restrained");
    const auto [restrained, spent] = crosses("stout");
    check(!restrained && spent > 15, "The web slows a creature that saves");
}

// An evil priest's Spirit Guardians deal 3d8 Necrotic damage, not Radiant.
void evil_spirit_guardians()
{
    const auto module = rules("creature shade 1 1000 0 30 5 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                              "saves shade -10 -10 -10 -10 -10 -10\n"
                              "affinity shade test immunity necrotic\n"
                              "creature glow 1 1000 0 30 5 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                              "saves glow -10 -10 -10 -10 -10 -10\n"
                              "affinity glow test immunity radiant\n");
    for (const std::string priest : {"grishnak", "bane-cleric", "bane-priest"})
    {
        const auto suffered = [&](const std::string &victim)
        {
            auto c = begin(*module, {{hero_id, victim, "Hero1", Side::party, {2, 1}},
                                     {foe_id, priest, "Priest", Side::opposition, {1, 1}}});
            turn_of(*c, foe_id);
            check(submit(*c, "spirit_guardians_innate"), "Call the guardians");
            next_turn_of(*c, foe_id);
            return lost(*c, hero_id);
        };
        const int harm = suffered("glow");
        check(harm >= 3 && harm <= 24, "The guardians harm a creature immune to Radiant damage");
        check(suffered("shade") == 0, "They do nothing to one immune to Necrotic damage");
    }
}

// A wounded troll regains 15 Hit Points as its turn starts, to its maximum.
void troll_regenerates()
{
    const auto module = rules();
    for (const auto &[wounded, healed] : {std::pair{30, 45}, std::pair{90, 94}})
    {
        auto c = begin(*module, {{hero_id, "dummy", "Hero1", Side::party, {8, 1}},
                                 {foe_id,
                                  "troll",
                                  "Troll",
                                  Side::opposition,
                                  {1, 1},
                                  {},
                                  VitalState{wounded, false, {}}}});
        turn_of(*c, foe_id);
        check(unit(*c, foe_id).hit_points == healed, "The troll regenerates 15 Hit Points");
    }
}

// A Wyvern's Sting leaves its victim Poisoned until the wyvern's next turn.
void wyvern_poison()
{
    const auto module = rules();
    auto c = begin(*module, {{hero_id, "dummy", "Hero1", Side::party, {2, 1}},
                             {foe_id, "wyvern", "Wyvern", Side::opposition, {1, 1}}});
    turn_of(*c, foe_id);
    check(submit(*c, "melee", hero_id) && shows(*c, hero_id, "Poisoned"), "The wyvern stings");
    turn_of(*c, hero_id);
    check(shows(*c, hero_id, "Poisoned") && submit(*c, "melee", foe_id) &&
              logged(*c, "(disadvantage)"),
          "The victim attacks with Disadvantage on its own turn");
    turn_of(*c, foe_id);
    check(!shows(*c, hero_id, "Poisoned"), "The poison ends as the wyvern's turn starts");
}

// A Mummy's Dreadful Glare frightens until the end of the mummy's next turn.
void dreadful_glare_ends()
{
    const auto module = rules();
    auto c = begin(*module, {{hero_id, "frail", "Hero1", Side::party, {2, 1}},
                             {foe_id, "mummy", "Mummy", Side::opposition, {1, 1}}});
    turn_of(*c, foe_id);
    check(submit(*c, "melee", hero_id) && shows(*c, hero_id, "Frightened"), "The mummy glares");
    turn_of(*c, hero_id);
    check(submit(*c, "melee", foe_id) && logged(*c, "(disadvantage)"),
          "The victim attacks with Disadvantage");
    turn_of(*c, foe_id);
    check(shows(*c, hero_id, "Frightened"), "The fear lasts into the mummy's next turn");
    check(submit(*c, "end") && !shows(*c, hero_id, "Frightened"),
          "The fear ends as that turn does");
}

// A Vampire bites an Incapacitated creature: unless it saves, the 3d8 Necrotic
// damage lowers its Hit Point maximum and heals the vampire by as much.
void vampire_bite_heals()
{
    const auto module = rules();
    const Affliction held{fx::EffectKind::hold_person, foe_id, 30, minute_ms, 6000};
    const auto bites = [&](const std::string &victim, const std::vector<Affliction> &afflictions,
                           std::uint64_t seed)
    {
        auto c =
            begin(*module,
                  {afflicted(*module, {hero_id, victim, "Hero1", Side::party, {2, 1}}, afflictions),
                   {foe_id,
                    "vampire",
                    "Vampire",
                    Side::opposition,
                    {1, 1},
                    {},
                    VitalState{10, false, {}}}},
                  seed);
        turn_of(*c, foe_id);
        check(submit(*c, "melee", hero_id), "The vampire attacks");
        return c;
    };
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        auto c = bites("frail", {held}, seed);
        const int drained = 1000 - unit(*c, hero_id).max_hit_points;
        check(drained >= 3 && drained <= 24, "The bite lowers the maximum by 3d8");
        check(unit(*c, foe_id).hit_points == 10 + drained,
              "The vampire regains the Necrotic damage it dealt");
        auto saved = bites("stout", {held}, seed);
        check(logged(*saved, "Vampire uses Bite on Hero1.") &&
                  unit(*saved, hero_id).max_hit_points == 1000 &&
                  unit(*saved, foe_id).hit_points == 10,
              "A save avoids the whole bite");
        check(!logged(*bites("frail", {}, seed), "uses Bite"),
              "The vampire cannot bite a creature free to resist");
    }
}

// A Vampire may bite a Restrained creature, not one that is only Poisoned.
void vampire_bites_the_restrained()
{
    const auto module = rules();
    const auto bitten = [&](const Affliction &affliction)
    {
        auto c = begin(
            *module,
            {afflicted(*module, {hero_id, "frail", "Hero1", Side::party, {2, 1}}, {affliction}),
             {foe_id, "vampire", "Vampire", Side::opposition, {1, 1}}});
        turn_of(*c, foe_id);
        check(submit(*c, "melee", hero_id), "The vampire attacks");
        return logged(*c, "Vampire uses Bite on Hero1.");
    };
    check(bitten({fx::EffectKind::entangle, foe_id, 30}), "The vampire bites the Restrained");
    check(!bitten(poison), "A Poisoned creature can resist the bite");
}

// A master thief's and a tiger's Bonus Action: Disengage leaves without an
// Opportunity Attack, Dash doubles the movement, and the Action is kept.
void bonus_action_escapes()
{
    const auto module = rules();
    for (const std::string monster : {"kovel-master-thief", "tiger"})
    {
        const auto fight = [&]
        {
            auto c = begin(*module, {{hero_id, "dummy", "Hero1", Side::party, {2, 1}},
                                     {foe_id, monster, "Monster", Side::opposition, {1, 1}}});
            turn_of(*c, foe_id);
            return c;
        };
        auto careless = fight();
        check(submit_at(*careless, "move", {1, 4}) && careless->snapshot().reaction_pending,
              "Walking away provokes an Opportunity Attack");
        auto careful = fight();
        check(submit(*careful, "cunning_disengage") && offered(*careful, "melee") &&
                  submit_at(*careful, "move", {1, 4}) && !careful->snapshot().reaction_pending &&
                  unit(*careful, foe_id).cell == Cell{1, 4},
              "A Bonus Action Disengage provokes none and keeps the Action");
    }
    auto c = begin(*module, {{hero_id, "dummy", "Hero1", Side::party, {2, 1}},
                             {foe_id, "kovel-master-thief", "Thief", Side::opposition, {1, 1}}});
    turn_of(*c, foe_id);
    const int speed = unit(*c, foe_id).movement_feet;
    check(submit(*c, "cunning_dash") && unit(*c, foe_id).movement_feet == 2 * speed &&
              offered(*c, "melee"),
          "A Bonus Action Dash doubles the movement and keeps the Action");
}

// Divine Aid's other spells do for a monster what they do for a Cleric.
void divine_aid()
{
    const auto module = rules();
    const Affliction ward{fx::EffectKind::shield_of_faith, hero_id};
    auto dispelling = begin(
        *module, {afflicted(*module, {hero_id, "dummy", "Hero1", Side::party, {3, 1}}, {ward}),
                  {foe_id, "bane-priest", "Priest", Side::opposition, {1, 1}}});
    check(unit(*dispelling, hero_id).armor_class == 3, "Shield of Faith gives 2 AC");
    turn_of(*dispelling, foe_id);
    cast_at(*dispelling, "dispel_magic_innate_bonus", {3, 1});
    check(unit(*dispelling, hero_id).armor_class == 1, "The priest's Dispel Magic ends it");

    auto curing = begin(
        *module,
        {{hero_id, "dummy", "Hero1", Side::party, {8, 1}},
         {foe_id, "bane-priest", "Priest", Side::opposition, {1, 1}},
         afflicted(*module, {other_id, "dummy", "Ally", Side::opposition, {1, 2}}, {poison})});
    turn_of(*curing, foe_id);
    check(shows(*curing, other_id, "Poisoned") &&
              submit(*curing, "lesser_restoration_poisoned_innate_bonus", other_id) &&
              !shows(*curing, other_id, "Poisoned"),
          "The priest's Lesser Restoration ends Poisoned");

    for (const std::string attacker : {"frail", "stout"})
    {
        auto c = begin(*module, {{hero_id, attacker, "Hero1", Side::party, {2, 1}},
                                 {foe_id, "trapped-acolyte", "Acolyte", Side::opposition, {1, 1}}});
        turn_of(*c, foe_id);
        check(submit(*c, "sanctuary_innate_bonus", foe_id), "The acolyte casts Sanctuary");
        turn_of(*c, hero_id);
        check(submit(*c, "melee", foe_id) &&
                  logged(*c, "is lost to Sanctuary") == (attacker == "frail"),
              "Sanctuary stops the attacker that fails its Wisdom save");
    }
}

// Yarash's Cone of Cold (8d8, half on a Constitution save), Misty Step (30 feet
// without a step) and Invisibility.
void yarash_spells()
{
    const auto module = rules();
    const auto fight = [&](std::uint64_t seed)
    {
        auto c = begin(*module,
                       {{hero_id, "frail", "Hero1", Side::party, {4, 1}},
                        {other_id, "stout", "Stout", Side::party, {5, 1}},
                        {4, "frail", "Behind", Side::party, {1, 5}},
                        {foe_id, "yarash", "Yarash", Side::opposition, {1, 1}}},
                       seed);
        turn_of(*c, foe_id);
        return c;
    };
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        auto c = fight(seed);
        cast_at(*c, "cone_of_cold_innate", {4, 1});
        const int full = lost(*c, hero_id);
        check(full >= 8 && full <= 64 && lost(*c, other_id) == full / 2 && lost(*c, 4) == 0,
              "The cone deals 8d8 Cold, half on a save, to those within it");
        check(!offered(*c, "cone_of_cold_innate"), "The cone is spent");
    }
    auto stepping = fight(5);
    const int movement = unit(*stepping, foe_id).movement_feet;
    cast_at(*stepping, "misty_step_innate_bonus", {7, 1});
    check(unit(*stepping, foe_id).cell == Cell{7, 1} &&
              unit(*stepping, foe_id).movement_feet == movement && offered(*stepping, "dash"),
          "Misty Step takes Yarash 30 feet without movement or Action");

    auto fading = begin(*module, {{hero_id, "dummy", "Hero1", Side::party, {2, 1}},
                                  {foe_id, "yarash", "Yarash", Side::opposition, {1, 1}}});
    turn_of(*fading, foe_id);
    check(submit(*fading, "invisibility_innate", foe_id) && shows(*fading, foe_id, "Invisible"),
          "Yarash turns Invisible");
    turn_of(*fading, hero_id);
    check(submit(*fading, "melee", foe_id) && logged(*fading, "(disadvantage)"),
          "Attacks on the Invisible Yarash have Disadvantage");
}

// --- Scripted harm -------------------------------------------------------------------

// A script's trap (ECL DAMAGE) meets the member's readied gear and resistances:
// a Ring of Protection can make its save, and a Dwarf takes half the poison.
void scripted_traps()
{
    const auto module = rules();
    const auto human = fighter().sheet();
    HazardAttack trap{0, 1, 4, 0, "acid"};
    trap.automatic = true;
    trap.save_ability = Ability::dexterity;
    trap.save_dc = 13;
    const std::vector<std::string> ring{"ring_of_protection+2"};
    int spared = 0;
    for (std::uint64_t seed = 1; seed <= 100; ++seed)
    {
        VitalState bare_life{human.hit_points, false, {}}, ringed_life = bare_life;
        RandomState bare_dice{seed}, ringed_dice{seed};
        const auto bare = module->hazard_attack(bare_life, human, {}, trap, bare_dice);
        const auto ringed = module->hazard_attack(ringed_life, human, ring, trap, ringed_dice);
        check(ringed.save_total == bare.save_total + 2, "The ring adds 2 to the save");
        if (ringed.saved && !bare.saved)
        {
            ++spared;
            check(bare_life.hit_points < human.hit_points &&
                      ringed_life.hit_points == human.hit_points,
                  "The ring spares its wearer the damage");
        }
    }
    check(spared > 0, "The ring makes some saves");

    HazardAttack gas{0, 0, 0, 9, "poison"};
    gas.automatic = true;
    const auto suffered = [&](const CharacterSheet &sheet)
    {
        VitalState life{sheet.hit_points, false, {}};
        RandomState dice{1};
        return module->hazard_attack(life, sheet, {}, gas, dice).damage;
    };
    check(suffered(human) == 9 && suffered(made("fighter", 1, "dwarf").sheet()) == 4,
          "A Dwarf's Resistance halves a trap's poison");
}

// A script's trap whose save halves its damage: a made save still takes half,
// and Evasion turns that into nothing, and a failure into half.
void scripted_traps_halved_by_a_save()
{
    const auto module = rules();
    HazardAttack trap{0, 6, 6, 0, "fire"};
    trap.automatic = true;
    trap.save_ability = Ability::dexterity;
    trap.save_dc = 13;
    trap.half_on_save = true;
    for (const bool evades : {false, true})
    {
        const auto sheet = made(evades ? "monk" : "fighter", 7).sheet();
        unsigned saved = 0, failed = 0;
        for (std::uint64_t seed = 1; seed <= 60; ++seed)
        {
            VitalState life{sheet.hit_points, false, {}};
            RandomState dice{seed};
            const auto hit = module->hazard_attack(life, sheet, {}, trap, dice);
            ++(hit.saved ? saved : failed);
            const int shares = (hit.saved ? 0 : 1) + (evades ? 0 : 1);
            check(hit.damage_rolled >= 6 && hit.damage == hit.damage_rolled * shares / 2,
                  evades ? "Evasion answers the trap" : "A made save takes half the trap's harm");
        }
        check(saved && failed, "Some saves are made and some fail");
    }
}
} // namespace

int main()
{
    try
    {
        weapon_bonuses();
        flame_tongue_fire();
        cursed_sword_binds_in_a_fight();
        eight_dice_items();
        javelin_damage();
        javelin_returns_with_a_long_rest();
        potion_of_speed();
        speed_ends_without_lethargy();
        potion_of_giant_strength();
        great_strength_barehanded();
        great_strength_with_weapons();
        great_strength_with_shillelagh();
        giant_strength_is_no_shape();
        true_strike_with_giant_strength();
        dust_of_disappearance();
        dust_lasts_minutes();
        worn_save_bonuses();
        fire_resistance_saves();
        cursed_necklace_is_removed();
        enhance_ability_scroll();
        condition_checks();
        frightened_attacks();
        stunned_and_petrified();
        petrified_outlasts_the_fight();
        petrified_shrugs_off_poison();
        rotting_curse_blocks_healing();
        rotting_curse_turns_to_dust();
        greater_restoration();
        life_drain_lasts_until_a_long_rest();
        undead_fortitude();
        bloodied_fury();
        web_walkers();
        evil_spirit_guardians();
        troll_regenerates();
        wyvern_poison();
        dreadful_glare_ends();
        vampire_bite_heals();
        vampire_bites_the_restrained();
        bonus_action_escapes();
        divine_aid();
        yarash_spells();
        scripted_traps();
        scripted_traps_halved_by_a_save();
        std::cout << "SRD item, condition and monster efficacy tests passed\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
