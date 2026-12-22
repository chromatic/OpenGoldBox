// What a creature's innate and racial effect codes do for it in a fight under
// the original rules: the weapons that cannot harm it, the elements it
// resists or suffers more from, its magic resistance, the conditions it
// refuses, its racial bonuses to hit and to save, and its regeneration. Each
// code is laid on a hand-made creature, so no installed game is needed.
#include "combat_session.h"
#include "opengold/original.h"
#include "opengold/original_combat.h"
#include "opengold/original_content.h"
#include "opengold/original_rules.h"
#include "opengold/rules.h"
#include "test_support.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using namespace opengold;
using opengold::test::check;
using original::ClassSlot;
using original::Save;

constexpr auto pool = GoldBoxGame::pool_of_radiance;
constexpr auto curse = GoldBoxGame::curse_of_the_azure_bonds;
constexpr auto secret = GoldBoxGame::secret_of_the_silver_blades;
constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
constexpr auto darkness = GoldBoxGame::pools_of_darkness;
constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
constexpr auto champions = GoldBoxGame::champions_of_krynn;
constexpr auto death_knights = GoldBoxGame::death_knights_of_krynn;
constexpr auto dark_queen = GoldBoxGame::dark_queen_of_krynn;
constexpr auto adventures = GoldBoxGame::unlimited_adventures;

// The spells the tests cast, by the rules' numbers (original_spells.h).
namespace spell
{
constexpr int charm_person = 10, magic_missile = 15, sleep = 21, hold_person = 23,
              ray_of_enfeeblement = 33, fireball = 47, lightning_bolt = 51, confusion = 182,
              fear = 184, ice_storm = 187, cone_of_cold = 192, feeblemind = 193,
              stone_to_flesh = 313;
} // namespace spell

// The conditions those spells lay (combat_session_impl.h, namespace effect).
namespace condition
{
constexpr int enfeebled = 29, slowed = 42, confusion = 235, feeblemind = 268, fear = 342;
} // namespace condition

struct Fight
{
    std::unique_ptr<rules::RulesModule> module;
    std::unique_ptr<rules::CombatSession> session;
};

// A creature of hand-made numbers placed on an open field.
struct Placed
{
    std::string name;
    rules::Side side;
    rules::Cell cell;
    original::Combatant numbers;
};

original::Combatant creature(int hit_points, int level = 1)
{
    original::Combatant c;
    c.hit_points = c.max_hit_points = hit_points;
    c.attacks[0] = {2, 1, 2, 0};
    c.level = level;
    return c;
}

// The creature with a lasting effect of this code added.
original::Combatant with(original::Combatant c, int code, int strength = 0)
{
    c.effects.push_back({code, 0, strength, false});
    return c;
}

// A fight of these creatures on an open field of 8 by 8 squares.
Fight arrange(const std::vector<Placed> &placed, std::uint64_t seed, GoldBoxGame title = pool,
              const std::function<void(rules::Encounter &)> &adjust = nullptr,
              std::vector<por::ItemTemplate> item_types = {})
{
    original::Content content;
    content.game = title;
    content.item_types = std::move(item_types);
    Fight fight{original::rules_module(std::move(content)), nullptr};
    rules::Encounter encounter;
    encounter.morale = 100;
    encounter.battlefield = {8, 8, std::vector<rules::Terrain>(64, rules::Terrain::open)};
    rules::EntityId id = 1;
    for (const auto &p : placed)
    {
        rules::Participant participant;
        participant.id = id++;
        participant.name = p.name;
        participant.definition = p.side == rules::Side::party ? "member" : "monster";
        participant.side = p.side;
        participant.cell = p.cell;
        participant.character_profile = p.numbers.encode();
        encounter.participants.push_back(participant);
    }
    if (adjust)
    {
        adjust(encounter);
    }
    fight.session = fight.module->create(std::move(encounter), seed);
    return fight;
}

rules::CombatantView view_of(const rules::Snapshot &state, std::string_view name)
{
    const auto found = std::find_if(state.combatants.begin(), state.combatants.end(),
                                    [name](const rules::CombatantView &v)
                                    {
                                        return v.name == name;
                                    });
    check(found != state.combatants.end(), std::string(name) + " is in the fight");
    return *found;
}

std::string actor_name(const rules::CombatSession &session)
{
    const auto state = session.snapshot();
    for (const auto &v : state.combatants)
    {
        if (v.id == state.actor)
        {
            return v.name;
        }
    }
    return {};
}

// The legal command of this verb, at this target or destination when given.
std::optional<rules::Command> offered(const rules::CombatSession &session, std::string_view verb,
                                      std::string_view target = {},
                                      std::optional<rules::Cell> destination = {})
{
    const auto state = session.snapshot();
    for (const auto &c : session.legal_commands())
    {
        if (c.verb == verb && (target.empty() || c.target == view_of(state, target).id) &&
            (!destination || c.destination == *destination))
        {
            return c;
        }
    }
    return std::nullopt;
}

rules::Command order(const rules::CombatSession &session, std::string_view verb,
                     std::string_view target = {}, std::optional<rules::Cell> destination = {})
{
    const auto command = offered(session, verb, target, destination);
    check(command.has_value(), actor_name(session) + " is offered " + std::string(verb));
    return *command;
}

// Whether a log entry has this argument with this value.
bool names(const rules::LogEntry &entry, std::string_view argument, std::string_view value)
{
    return std::any_of(entry.message.arguments.begin(), entry.message.arguments.end(),
                       [&](const rules::MessageArgument &a)
                       {
                           return a.name == argument && a.value == value;
                       });
}

// How many log entries have this template, about this creature when given.
int logged(const rules::CombatSession &session, std::string_view source, std::string_view name = {})
{
    int count = 0;
    for (const auto &entry : session.snapshot().log_entries)
    {
        count +=
            entry.message.source == source && (name.empty() || names(entry, "name", name)) ? 1 : 0;
    }
    return count;
}

// Each creature does what the policy gives it until the condition holds.
void play_until(rules::CombatSession &session,
                const std::function<rules::Command(const std::string &actor)> &policy,
                const std::function<bool()> &done, unsigned steps = 400)
{
    for (unsigned step = 0;
         step < steps && !done() && session.snapshot().outcome == rules::Outcome::ongoing; ++step)
    {
        check(session.submit(policy(actor_name(session))), "Every chosen command is legal");
    }
}

// The named creature's turn, the others ending theirs until it comes.
void until_turn_of(rules::CombatSession &session, std::string_view name)
{
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return actor_name(session) == name;
        });
}

// A monster that always hits, with this first attack.
original::Combatant hitter(original::AttackForm attack)
{
    auto c = creature(1000, 1);
    c.thac0 = -20;
    c.attacks = {attack, original::AttackForm{}};
    return c;
}

// A creature that fails every saving throw but on a natural 20.
original::Combatant victim(int hit_points = 1000)
{
    auto c = creature(hit_points);
    c.saving_throws.fill(100);
    return c;
}

// A creature that makes every saving throw but on a natural 1.
original::Combatant saver(int hit_points = 1000)
{
    auto c = creature(hit_points);
    c.saving_throws.fill(0);
    return c;
}

// The creature's numbers as the fight has them now (CombatantView::persistent).
original::Combatant numbers_of(const rules::CombatSession &session, std::string_view name)
{
    const auto numbers =
        original::Combatant::decode(view_of(session.snapshot(), name).persistent.resources);
    check(numbers.has_value(), std::string(name) + "'s numbers can be read");
    return *numbers;
}

// The effect of this code the creature carries now, if any.
std::optional<original::Effect> effect_on(const rules::CombatSession &session,
                                          std::string_view name, int code)
{
    const auto numbers = numbers_of(session, name);
    const auto found = std::ranges::find(numbers.effects, code, &original::Effect::code);
    if (found == numbers.effects.end())
    {
        return std::nullopt;
    }
    return *found;
}

// The party's attacker strikes or shoots the target at each of its turns for
// these rounds; a far-off ogre keeps the fight going.
Fight attack_for(const original::Combatant &attacker, const original::Combatant &target,
                 unsigned rounds, GoldBoxGame title = pool, rules::Cell target_cell = {4, 3},
                 std::uint64_t seed = 53,
                 const std::function<void(rules::Encounter &)> &adjust = nullptr,
                 std::vector<por::ItemTemplate> item_types = {})
{
    auto ogre = creature(1000, 0);
    ogre.movement = 0;
    auto fight = arrange({{"Attacker", rules::Side::party, {3, 3}, attacker},
                          {"Target", rules::Side::opposition, target_cell, target},
                          {"Ogre", rules::Side::opposition, {7, 7}, ogre}},
                         seed, title, adjust, std::move(item_types));
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Attacker")
            {
                for (const auto verb : {"melee", "ranged"})
                {
                    if (const auto attack = offered(session, verb, "Target"))
                    {
                        return *attack;
                    }
                }
            }
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round > rounds;
        },
        rounds * 20);
    return fight;
}

// The damage of each of the attacker's hits on the target, in order.
std::vector<int> hits_in(const rules::CombatSession &session)
{
    std::vector<int> damages;
    for (const auto &entry : session.snapshot().log_entries)
    {
        if (entry.message.source == "{attacker} hits {name} for {damage}." &&
            names(entry, "attacker", "Attacker"))
        {
            damages.push_back(std::stoi(entry.message.arguments[2].value));
        }
    }
    return damages;
}

// The damage of the attacker's first hit on the target.
int first_hit(const original::Combatant &attacker, const original::Combatant &target,
              GoldBoxGame title = pool)
{
    const auto fight = attack_for(attacker, target, 1, title);
    const auto damages = hits_in(*fight.session);
    check(!damages.empty(), "An attacker that cannot miss hits in the first round");
    return damages.front();
}

// The attacker's blows at the target over these rounds, hit (H) or miss (M)
// in order. Two attackers given the same dice differ only where the number
// each needs to hit differs, so a penalty of N to hit shows as the blows of
// an attacker whose THAC0 is N worse.
std::string blows(const original::Combatant &attacker, const original::Combatant &target,
                  GoldBoxGame title = pool, unsigned rounds = 60)
{
    const auto fight = attack_for(attacker, target, rounds, title);
    std::string pattern;
    for (const auto &entry : fight.session->snapshot().log_entries)
    {
        if (!names(entry, "attacker", "Attacker"))
        {
            continue;
        }
        if (entry.message.source == "{attacker} hits {name} for {damage}.")
        {
            pattern += 'H';
        }
        else if (entry.message.source == "{attacker} misses {name}.")
        {
            pattern += 'M';
        }
    }
    check(pattern.size() >= rounds, "The attacker strikes every round");
    return pattern;
}

// An attacker that needs an 11 to hit Armor Class 10 with a blow of 1.
original::Combatant swordsman(int thac0 = 21)
{
    auto c = creature(1000);
    c.thac0 = thac0;
    c.attacks[0] = {2, 1, 1, 0};
    return c;
}

original::Combatant caster(ClassSlot slot, int level, std::vector<int> spells)
{
    auto c = creature(30, level);
    c.class_levels[static_cast<std::size_t>(slot)] = level;
    c.spells = std::move(spells);
    return c;
}

std::optional<rules::Command> cast_command(const rules::CombatSession &session, int number)
{
    for (const auto &c : session.legal_commands())
    {
        if (c.verb == "cast" && c.item == static_cast<unsigned>(number))
        {
            return c;
        }
    }
    return std::nullopt;
}

// The caster casts the spell from its turn, at the named creature when the
// spell picks creatures and else at the square; a spell that takes time goes
// off when its caster's turn comes again.
void cast_now(rules::CombatSession &session, std::string_view caster_name, int number,
              std::string_view target, rules::Cell cell)
{
    until_turn_of(session, caster_name);
    const auto cast = cast_command(session, number);
    check(cast.has_value(), std::string(caster_name) + " can cast the spell");
    check(session.submit(*cast), "The spell is cast");
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return actor_name(session) == caster_name;
        });
    auto aim = target.empty() ? std::nullopt : offered(session, "aim", target);
    if (!aim)
    {
        aim = offered(session, "aim", {}, cell);
    }
    check(aim.has_value(), "The spell's aim is offered");
    check(session.submit(*aim), "The spell is aimed");
    if (const auto done = offered(session, "aim_done"))
    {
        check(session.submit(*done), "The aiming ends");
    }
}

// A caster of this class and level casts the spell at a lone target three
// squares away; the fight as the spell leaves it.
Fight cast_at(GoldBoxGame title, ClassSlot slot, int level, int number,
              const original::Combatant &target, std::uint64_t seed = 101)
{
    auto fight = arrange({{"Caster", rules::Side::party, {0, 3}, caster(slot, level, {number})},
                          {"Target", rules::Side::opposition, {3, 3}, target}},
                         seed, title);
    cast_now(*fight.session, "Caster", number, "Target", {3, 3});
    return fight;
}

// The Hit Points a lone target of 1000 loses to the spell.
int harm_from(GoldBoxGame title, int level, int number, const original::Combatant &target,
              std::uint64_t seed = 101)
{
    const auto fight = cast_at(title, ClassSlot::magic_user, level, number, target, seed);
    return target.hit_points - view_of(fight.session->snapshot(), "Target").hit_points;
}

// What one damaging spell did to a plain creature and to a defended one that
// stood in it together: each harm the plain one took, and the Hit Points the
// defended one lost (fewer than 0 when it gained).
struct Blast
{
    Fight fight;
    std::vector<int> plain_harms;
    int plain_loss{}, defended_loss{};
};

// A mage casts the spell along the row both stand in. Both start with 500 of
// 1000 Hit Points, so healing shows too.
Blast blast(GoldBoxGame title, int number, const original::Combatant &plain,
            const original::Combatant &defended, int level = 12, std::uint64_t seed = 105)
{
    const auto wounded = [](original::Combatant c)
    {
        c.max_hit_points = 1000;
        c.hit_points = 500;
        return c;
    };
    Blast result{
        arrange(
            {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, level, {number})},
             {"Plain", rules::Side::opposition, {6, 3}, wounded(plain)},
             {"Defended", rules::Side::opposition, {5, 3}, wounded(defended)}},
            seed, title),
        {}};
    auto &session = *result.fight.session;
    cast_now(session, "Mage", number, {}, {5, 3});
    const auto state = session.snapshot();
    for (const auto &entry : state.log_entries)
    {
        if (entry.message.source == "{name} takes {damage}." && names(entry, "name", "Plain"))
        {
            result.plain_harms.push_back(std::stoi(entry.message.arguments[1].value));
        }
    }
    result.plain_loss = 500 - view_of(state, "Plain").hit_points;
    result.defended_loss = 500 - view_of(state, "Defended").hit_points;
    check(!result.plain_harms.empty() &&
              result.plain_loss ==
                  std::accumulate(result.plain_harms.begin(), result.plain_harms.end(), 0),
          "The spell harms the plain creature");
    return result;
}

// What the plain creature's harms come to once each is weighed this way.
int weighed(const Blast &result, const std::function<int(int)> &weigh)
{
    int total = 0;
    for (const int harm : result.plain_harms)
    {
        total += weigh(harm);
    }
    return total;
}

int halved(int harm)
{
    return harm / 2;
}

// A game's own effect number as the fight knows it.
int native(GoldBoxGame title, int code)
{
    return original::canonical_effect(code, title);
}

// A creature's blows by its weapon: a character (race 7) of level 1 unless
// said otherwise, striking for exactly 10.
original::Combatant armed(std::optional<original::StrikingItem> striker, int race = 7,
                          int level = 1)
{
    auto c = hitter({2, 1, 1, 9});
    c.striker = striker;
    c.race = race;
    c.level = level;
    return c;
}

constexpr original::StrikingItem sword{0, false, 0}, sword_plus_1{1, false, 0},
    sword_plus_2{2, false, 0}, sword_plus_3{3, false, 0}, spear{0, false, 0x01},
    mace{0, false, 0x80};

// Curse's weapon defenses (ovr013): normal weapons do nothing and +1 or +2
// half (its 60); every blow does half (its 81); a piercing one does 1 (its 85).
void curse_defenses_weigh_the_weapon()
{
    const auto defended = [](int code)
    {
        return with(creature(1000, 0), code);
    };
    check(first_hit(armed(sword), defended(260), curse) == 0 &&
              first_hit(armed(std::nullopt, 0, 9), defended(260), curse) == 0,
          "A plain sword and bare claws do nothing to what needs magic (260)");
    check(first_hit(armed(sword_plus_1), defended(260), curse) == 5 &&
              first_hit(armed(sword_plus_2), defended(260), curse) == 5,
          "A +1 or +2 weapon does half (260)");
    check(first_hit(armed(sword_plus_3), defended(260), curse) == 10,
          "A +3 weapon harms it in full (260)");
    check(first_hit(armed(sword), defended(281), curse) == 5 &&
              first_hit(armed(sword_plus_3), defended(281), curse) == 5 &&
              first_hit(armed(std::nullopt, 0, 9), defended(281), curse) == 5,
          "Every blow does half, whatever strikes (281)");
    check(first_hit(armed(spear), defended(285), curse) == 1,
          "A piercing weapon does 1 to a skeleton warrior (285)");
    check(first_hit(armed(sword), defended(285), curse) == 10 &&
              first_hit(armed(mace), defended(285), curse) == 10,
          "An edge or a mace harms it in full (285)");
}

// Gateway's holy water harms a mummy that needs magic in full
// (EffRequirePlusThreeWeapon); Curse's does not.
void gateway_holy_water_passes_the_need_of_magic()
{
    auto vial = armed(sword);
    vial.weapon_type = 85;
    const auto mummy = with(creature(1000, 0), 260);
    check(first_hit(vial, mummy, gateway) == 10, "Gateway's holy water harms the mummy");
    check(first_hit(vial, mummy, curse) == 0, "Curse's is a plain weapon to it");
}

// Pools of Darkness's crushing weapon does half (EffHalfDmgCrush, 537).
void darkness_halves_a_crushing_blow()
{
    const auto defended = with(creature(1000, 0), 537);
    check(first_hit(armed(mace), defended, darkness) == 5, "A mace does half");
    check(first_hit(armed(sword), defended, darkness) == 10 &&
              first_hit(armed(spear), defended, darkness) == 10 &&
              first_hit(armed(std::nullopt, 0, 9), defended, darkness) == 10,
          "An edge, a point and a claw harm it in full");
}

// Death Knights' need of a +3 weapon (its 66): a weaker weapon and a
// character's bare hand do nothing, but a monster of level 4 or more harms it.
void death_knights_need_of_plus_three()
{
    const int code = original::canonical_effect(66, death_knights);
    const auto defended = with(creature(1000, 0), code);
    check(code == 1766, "Death Knights' 66 is its own need of a +3 weapon");
    check(first_hit(armed(sword_plus_2), defended, death_knights) == 0 &&
              first_hit(armed(std::nullopt), defended, death_knights) == 0,
          "A +2 weapon and a character's fist do nothing");
    check(first_hit(armed(sword_plus_3), defended, death_knights) == 10, "A +3 weapon harms it");
    check(first_hit(armed(std::nullopt, 0, 3), defended, death_knights) == 0 &&
              first_hit(armed(std::nullopt, 0, 4), defended, death_knights) == 10,
          "A monster's blow harms it from level 4");
}

// A flask of oil (item type 86) burns a mummy for 3d8 in place of the blow's
// own damage (effhndlr.pas, EffMummyFire, 122).
void oil_burns_a_mummy()
{
    auto flask = hitter({2, 1, 1, 99});
    flask.striker = sword;
    flask.weapon_type = 86;
    const auto mummy = with(creature(1000, 0), 122);
    const int burn = first_hit(flask, mummy);
    check(burn >= 3 && burn <= 24,
          "Oil burns a mummy for 3d8, not the blow's 100: " + std::to_string(burn));
    check(first_hit(flask, creature(1000, 0)) == 100, "On anything else the flask is the blow");
    auto club = flask;
    club.weapon_type = 0;
    check(first_hit(club, mummy) == 100, "Another weapon does its own damage to the mummy");
}

// A salamander's heat adds 1d6 to its blow unless the target resists fire
// (Curse's 103): Resist Fire, the hot Fire Shield and a ring of fire
// resistance keep it off.
void a_salamanders_heat_burns_the_unprotected()
{
    const auto salamander = with(hitter({2, 1, 1, 9}), 303);
    const int burned = first_hit(salamander, creature(1000, 0), curse);
    check(burned >= 11 && burned <= 16,
          "The heat adds 1d6 to the blow of 10: " + std::to_string(burned));
    for (const int resistance : {20, 254, 61, 661})
    {
        check(first_hit(salamander, with(creature(1000, 0), resistance), curse) == 10,
              "Resistance to fire keeps the heat off: " + std::to_string(resistance));
    }
    check(first_hit(hitter({2, 1, 1, 9}), creature(1000, 0), curse) == 10,
          "Without the heat the blow is 10");
}

// The first blow of an attacker whose weapon carries this name word at a
// target whose armor carries that one, 0 for none; both are built from
// records, as only a record's items have names.
int blow_with_named_gear(GoldBoxGame title, int weapon_word, int armor_word, int attacker_effect,
                         int target_effect)
{
    constexpr std::uint8_t weapon_type = 36, armor_type = 37;
    std::vector<por::ItemTemplate> item_types(armor_type + 1);
    auto &weapon = item_types[weapon_type];
    weapon.worn_location = 0;
    weapon.hands = 1;
    weapon.class_restrictions = 255;
    weapon.small_medium_damage = weapon.large_damage = {1, 1, 9};
    auto &armor = item_types[armor_type];
    armor.worn_location = 2;
    armor.class_restrictions = 255;

    const auto wearer = []
    {
        por::CharacterRecord record;
        record.race = 7;
        record.max_hit_points = record.current.hit_points_raw = 100;
        record.item_limit = 255;
        record.base_attacks[0] = {2, {1, 1, 0}};
        record.current_abilities = record.abilities = {10, 10, 10, 10, 10, 10, 0};
        return record;
    };
    const auto readied = [](std::uint8_t type, int word)
    {
        std::vector<std::uint8_t> raw(63);
        raw[46] = type;
        raw[47] = static_cast<std::uint8_t>(word);
        raw[52] = raw[57] = 1;
        return por::decode_items(raw)->front();
    };
    const auto fighter = [&](const por::ItemRecord &item, int code)
    {
        const std::array<original::CarriedItem, 1> gear{{{item, item_types[item.type]}}};
        auto record = wearer();
        record.game = title;
        auto c = original::combatant_from_record(record, gear);
        c.thac0 = -20;
        return code == 0 ? c : with(c, code);
    };
    const auto blade = readied(weapon_type, weapon_word), mail = readied(armor_type, armor_word);
    const auto carry = [&](rules::Encounter &encounter)
    {
        auto record = wearer();
        record.game = title;
        const std::array<const por::ItemRecord *, 2> gear{&blade, &mail};
        for (std::size_t at = 0; at < gear.size(); ++at)
        {
            auto &bearer = encounter.participants[at];
            bearer.character_record = original::encode_fight_record(record);
            bearer.inventory.push_back(
                {at + 1, por::original_item_key(*gear[at]), 1, 0, "Named gear"});
        }
    };
    const auto fight = attack_for(fighter(blade, attacker_effect), fighter(mail, target_effect), 1,
                                  title, {4, 3}, 53, carry, item_types);
    const auto damages = hits_in(*fight.session);
    check(!damages.empty(), "The named weapon hits in the first round");
    return damages.front();
}

// The frontier games' weapons of Icewind Dale and of stonecutting do double to
// what they bane, and glacier armor halves a fire creature's blow; each is
// known by a word of its name (effhndlr.pas, EffVulnerableToIcewindDale,
// EffVulnerableToStonecutting, EffGlacierArmor).
void the_frontier_games_named_gear_works_by_its_name()
{
    struct Words
    {
        GoldBoxGame title;
        int icewind_dale, stonecutting, glacier;
        int icewind_dale_effect, stonecutting_effect, glacier_effect;
    };

    for (const auto &words : {Words{gateway, 144, 250, 137, 151, 153, 152},
                              Words{treasures, 127, 129, 128, 136, 139, 135}})
    {
        const auto title = words.title;
        const int ice_bane = native(title, words.icewind_dale_effect),
                  stone_bane = native(title, words.stonecutting_effect),
                  fire_creature = native(title, words.glacier_effect);
        check(blow_with_named_gear(title, 1, 1, 0, 0) == 10, "A plain blow does 10");
        check(blow_with_named_gear(title, words.icewind_dale, 1, 0, ice_bane) == 20,
              "An Icewind Dale weapon does double to what it banes");
        check(blow_with_named_gear(title, words.stonecutting, 1, 0, stone_bane) == 20,
              "A stonecutting weapon does double to a creature of stone");
        check(blow_with_named_gear(title, words.stonecutting, 1, 0, ice_bane) == 10 &&
                  blow_with_named_gear(title, words.icewind_dale, 1, 0, stone_bane) == 10 &&
                  blow_with_named_gear(title, words.icewind_dale, 1, 0, 0) == 10,
              "Neither does more to the other's quarry or to anyone else");
        check(blow_with_named_gear(title, 1, words.glacier, fire_creature, 0) == 5,
              "Glacier armor halves a fire creature's blow");
        check(blow_with_named_gear(title, 1, 1, fire_creature, 0) == 10 &&
                  blow_with_named_gear(title, 1, words.glacier, 0, 0) == 10,
              "Other armor does not, nor does glacier armor halve another's blow");
    }
}

// Under water a Dark Queen party's launcher does nothing and its weapons that
// are not edges do at most 1 more than their bonus, unless it moves freely
// (effects.c, fx_cap_nonranged_weapon_damage, its 149 and 150).
void dark_queen_water_hampers_weapons()
{
    const auto blow = [](const original::StrikingItem &striker, bool under_water, bool launcher,
                         bool moves_freely)
    {
        auto attacker = hitter({2, 10, 1, 2});
        attacker.striker = striker;
        attacker.race = 7;
        if (launcher)
        {
            original::Missile dart;
            dart.range = 3;
            dart.rate_per_two_rounds = 2;
            dart.loaded = dart.thrown = dart.throwable = true;
            dart.quantity = 20;
            attacker.missile = dart;
        }
        if (moves_freely)
        {
            attacker = with(attacker, native(dark_queen, 150));
        }
        const auto fight = attack_for(attacker, creature(1000, 0), 1, dark_queen, {4, 3}, 53,
                                      [under_water](rules::Encounter &encounter)
                                      {
                                          encounter.underwater = under_water;
                                      });
        const auto damages = hits_in(*fight.session);
        check(!damages.empty(), "The attacker hits in the first round");
        return damages.front();
    };
    check(blow(mace, false, false, false) == 12 && blow(mace, true, false, false) == 3,
          "Under water a mace of bonus 2 does at most 3");
    check(blow(spear, true, false, false) == 3, "So does a spear");
    check(blow(sword, true, false, false) == 12, "An edge does its own damage");
    check(blow(sword, false, true, false) == 12 && blow(sword, true, true, false) == 0,
          "A missile weapon does nothing");
    check(blow(mace, true, false, true) == 12 && blow(sword, true, true, true) == 12,
          "Free action frees both");
}

// Dark Queen's mace of disruption destroys the undead it strikes
// (fxcombat.c, fx_disruption_attack, its 147).
void dark_queen_disruption_destroys_the_undead()
{
    auto wielder = with(armed(mace), native(dark_queen, 147));
    auto undead = creature(1000, 0);
    undead.undead_level = 5;
    const auto struck = [&](const original::Combatant &attacker, const original::Combatant &target)
    {
        const auto fight = attack_for(attacker, target, 1, dark_queen);
        return view_of(fight.session->snapshot(), "Target").hit_points;
    };
    check(struck(wielder, undead) == 0, "The mace destroys the undead at one blow");
    check(struck(wielder, creature(1000, 0)) == 990, "The living take its 10");
    check(struck(armed(mace), undead) == 990, "Another mace does its 10 to the undead");
}

// Dark Queen's dragon slayer does 3d12, 6 and the Strength bonus to a dragon,
// and 6 more than its own damage to one that breathes fire (fxcombat.c,
// fx_attack_vs_immunity80, its 214).
void dark_queen_dragon_slayer_bites_dragons()
{
    auto wielder = hitter({2, 1, 1, 99});
    wielder.striker = sword;
    wielder.race = 7;
    wielder.strength = 10;
    wielder = with(wielder, native(dark_queen, 214));
    auto dragon_record = por::CharacterRecord{};
    dragon_record.game = dark_queen;
    dragon_record.max_hit_points = 100;
    dragon_record.target_flags = 0x80;
    auto dragon = creature(1000, 0);
    dragon.traits = original::combatant_from_record(dragon_record).traits;

    const int bite = first_hit(wielder, dragon, dark_queen);
    check(bite >= 9 && bite <= 42,
          "A dragon takes 3d12 and 6, not the blow's 100: " + std::to_string(bite));
    check(first_hit(wielder, with(dragon, native(dark_queen, 84)), dark_queen) == 106,
          "One that breathes fire takes the blow and 6");
    check(first_hit(wielder, creature(1000, 0), dark_queen) == 100,
          "Anything else takes the blow alone");
}

// What 40 rounds of attacks did: how many hit (all but a natural 1's), how many
// of those the target avoided, and whether each avoided one did nothing and
// each other its 10.
struct Volley
{
    int avoided{}, hits{};
    bool avoided_do_nothing{};
};

Volley volley(const original::Combatant &shooter, const original::Combatant &target,
              rules::Cell target_cell, GoldBoxGame title = pool)
{
    const auto fight = attack_for(shooter, target, 40, title, target_cell);
    const auto damages = hits_in(*fight.session);
    Volley result;
    result.hits = static_cast<int>(damages.size());
    result.avoided = logged(*fight.session, "{name} avoids it.", "Target");
    const auto nothing = std::count(damages.begin(), damages.end(), 0);
    const auto whole = std::count(damages.begin(), damages.end(), 10);
    result.avoided_do_nothing =
        nothing == result.avoided && nothing + whole == static_cast<std::ptrdiff_t>(damages.size());
    return result;
}

// A thri-kreen dodges 60 in 100 of the weapon blows that come from afar
// (effhndlr.pas, EffKreenDodge, 104); a giant's boulders are dodged 50 in
// 100 (EffBoulderDodge, 120; Curse's and Gateway's EffDodgeBoulders). Neither
// dodges a blow from the next square.
void some_dodge_what_is_thrown_from_afar()
{
    auto archer = hitter({2, 1, 1, 9});
    archer.striker = sword;
    archer.weapon_type = 40;
    original::Missile bow;
    bow.range = 7;
    bow.rate_per_two_rounds = 2;
    bow.loaded = true;
    bow.quantity = 200;
    archer.missile = bow;
    const rules::Cell afar{6, 3}, beside{4, 3};

    const auto dodger = with(creature(100000, 0), 104);
    const auto arrows = volley(archer, dodger, afar);
    check(arrows.hits >= 35 && arrows.avoided_do_nothing,
          "Each arrow a thri-kreen avoids does nothing, each other its 10");
    check(arrows.avoided >= 16 && arrows.avoided <= 32,
          "It avoids about 60 in 100: " + std::to_string(arrows.avoided) + " of " +
              std::to_string(arrows.hits));
    const auto plain = volley(archer, creature(100000, 0), afar);
    check(plain.hits >= 35 && plain.avoided == 0, "A creature without the dodge avoids none");
    auto swordsman_beside = hitter({2, 1, 1, 9});
    swordsman_beside.striker = sword;
    swordsman_beside.weapon_type = 1;
    const auto close = volley(swordsman_beside, dodger, beside);
    check(close.hits >= 35 && close.avoided == 0, "Nor does it dodge a blow from beside it");

    auto giant = archer;
    giant.weapon_type = 87;
    for (const auto title : {pool, curse, gateway})
    {
        const auto dodging = with(creature(100000, 0), native(title, 120));
        const auto boulders = volley(giant, dodging, afar, title);
        check(boulders.hits >= 35 && boulders.avoided_do_nothing,
              "Each boulder avoided does nothing, each other its 10");
        check(boulders.avoided >= 12 && boulders.avoided <= 28,
              "It avoids about 50 in 100 boulders: " + std::to_string(boulders.avoided) + " of " +
                  std::to_string(boulders.hits));
    }
    const auto boulder_dodger = with(creature(100000, 0), 120);
    const auto arrows_at_it = volley(archer, boulder_dodger, afar);
    check(arrows_at_it.hits >= 35 && arrows_at_it.avoided == 0,
          "The boulder dodge avoids no arrow");
}

// Pool of Radiance's elemental defenses (effhndlr.pas): no harm from Magic
// Missile or electricity (EffImmuneMagicMissile, 91), and half from fire
// (93), electricity (114) or cold (118).
void pool_defenses_weigh_the_element()
{
    const auto bolt = blast(pool, spell::lightning_bolt, victim(), with(victim(), 91));
    check(bolt.defended_loss == 0, "Lightning does nothing to it (91)");
    check(harm_from(pool, 5, spell::magic_missile, victim()) > 0 &&
              harm_from(pool, 5, spell::magic_missile, with(victim(), 91)) == 0,
          "Nor does Magic Missile, which harms another (91)");
    const auto burned = blast(pool, spell::fireball, victim(), with(victim(), 91));
    check(burned.defended_loss == burned.plain_loss, "Fire harms it in full (91)");

    const auto half_fire = blast(pool, spell::fireball, victim(), with(victim(), 93));
    check(half_fire.defended_loss == weighed(half_fire, halved), "Fire does half (93)");
    const auto fire_kin_bolt = blast(pool, spell::lightning_bolt, victim(), with(victim(), 93));
    check(fire_kin_bolt.defended_loss == fire_kin_bolt.plain_loss,
          "Lightning harms it in full (93)");

    const auto half_bolt = blast(pool, spell::lightning_bolt, victim(), with(victim(), 114));
    check(half_bolt.defended_loss == weighed(half_bolt, halved), "Lightning does half (114)");
    const auto bolt_kin_fire = blast(pool, spell::fireball, victim(), with(victim(), 114));
    check(bolt_kin_fire.defended_loss == bolt_kin_fire.plain_loss, "Fire harms it in full (114)");

    const auto half_cold = blast(curse, spell::cone_of_cold, victim(), with(victim(), 118));
    check(half_cold.defended_loss == weighed(half_cold, halved), "Cold does half (118)");
    const auto cold_kin_fire = blast(curse, spell::fireball, victim(), with(victim(), 118));
    check(cold_kin_fire.defended_loss == cold_kin_fire.plain_loss, "Fire harms it in full (118)");
}

// Fire and magic do a Pool of Radiance mummy 1 more a die (effhndlr.pas,
// EffMummyFire, 122, which looks for either in the harm's elements); lightning
// from a spell is magic too, and what is neither does no more.
void fire_and_magic_harm_a_pool_mummy_more()
{
    constexpr int caster_level = 6;
    const auto mummy = with(victim(), 122);
    const auto fire = blast(pool, spell::fireball, victim(), mummy, caster_level);
    check(fire.defended_loss == fire.plain_loss + caster_level,
          "Fire does a mummy 1 more a die: " + std::to_string(fire.defended_loss) + " for " +
              std::to_string(fire.plain_loss));
    const auto bolt = blast(pool, spell::lightning_bolt, victim(), mummy, caster_level);
    check(bolt.defended_loss ==
              bolt.plain_loss + caster_level * static_cast<int>(bolt.plain_harms.size()),
          "Magical lightning does a mummy 1 more a die: " + std::to_string(bolt.defended_loss) +
              " for " + std::to_string(bolt.plain_loss));
}

// Curse and Gateway number four of Pool of Radiance's defenses as it does
// (their EffHalfFire, 93, EffHalfPierceBash, 94, and EffHalfCold, 118).
void curse_and_gateway_defenses_halve_as_pools()
{
    for (const auto title : {curse, gateway})
    {
        const auto fire =
            blast(title, spell::fireball, victim(), with(victim(), native(title, 93)));
        check(fire.defended_loss == weighed(fire, halved), "Fire does half (93)");
        const auto cold =
            blast(title, spell::cone_of_cold, victim(), with(victim(), native(title, 118)));
        check(cold.defended_loss == weighed(cold, halved), "Cold does half (118)");

        check(first_hit(armed(spear), creature(1000, 0), title) == 10 &&
                  first_hit(armed(spear), with(creature(1000, 0), native(title, 94)), title) == 5,
              "A piercing or crushing blow does half (94)");
    }
}

// Cold does nothing to Champions' creatures immune to it (effhndlr.pas,
// EffImmuneCold, 98, which fxengine.pas runs on harm as on effects). Its Cone
// of Cold is an empty procedure, so an Ice Storm brings the cold.
void champions_cold_immunity_stops_the_harm()
{
    const auto immune = with(victim(), native(champions, 98));
    const auto cold = blast(champions, spell::ice_storm, victim(), immune);
    check(cold.defended_loss == 0, "Cold does nothing to it");
    const auto fire = blast(champions, spell::fireball, victim(), immune);
    check(fire.defended_loss == fire.plain_loss, "Fire harms it in full");
}

// Curse's elemental protections (ovr013): cold does nothing to one immune to
// it (its 110) nor electricity to one immune to that (its 135); one that
// resists fire and cold (its 82) takes none of a spell it saves against and
// half of one it does not.
void curse_defenses_weigh_the_element()
{
    const auto cold = blast(curse, spell::cone_of_cold, victim(), with(victim(), 310));
    check(cold.defended_loss == 0, "Cold does nothing to it (310)");
    const auto fire = blast(curse, spell::fireball, victim(), with(victim(), 310));
    check(fire.defended_loss == fire.plain_loss, "Fire harms it in full (310)");

    const auto bolt = blast(curse, spell::lightning_bolt, victim(), with(victim(), 335));
    check(bolt.defended_loss == 0, "Lightning does nothing to it (335)");
    const auto fire_on_it = blast(curse, spell::fireball, victim(), with(victim(), 335));
    check(fire_on_it.defended_loss == fire_on_it.plain_loss, "Fire harms it in full (335)");

    for (const int number : {spell::fireball, spell::cone_of_cold})
    {
        const auto unsaved = blast(curse, number, victim(), with(victim(), 282));
        check(unsaved.defended_loss == weighed(unsaved, halved),
              "Unsaved, fire or cold does half (282)");
        const auto saved = blast(curse, number, victim(), with(saver(), 282));
        check(saved.defended_loss == 0, "Saved against, it does nothing (282)");
    }
    const auto bolt_on_it = blast(curse, spell::lightning_bolt, victim(), with(victim(), 282));
    check(bolt_on_it.defended_loss == bolt_on_it.plain_loss, "Lightning harms it in full (282)");
}

// Gateway's fire harms more by 1d6, and by 1d6 again when not saved against
// (its 148); Treasures' by half (its 153, EffFireVulnerable), and a Treasures
// stone guardian takes half from every element (its 133, EffHalfElemental).
void the_frontier_games_weigh_fire()
{
    const int more = native(gateway, 148);
    const auto unsaved = blast(gateway, spell::fireball, victim(), with(victim(), more));
    const int whole = unsaved.plain_loss;
    check(unsaved.defended_loss >= whole + 2 && unsaved.defended_loss <= whole + 12,
          "Unsaved, fire does 2d6 more: " + std::to_string(unsaved.defended_loss) + " for " +
              std::to_string(whole));
    const auto saved = blast(gateway, spell::fireball, victim(), with(saver(), more));
    check(saved.plain_loss == whole && saved.defended_loss >= (whole + 1) / 2 &&
              saved.defended_loss <= (whole + 6) / 2,
          "Saved, half of the fire and 1d6: " + std::to_string(saved.defended_loss) + " for " +
              std::to_string(whole));
    const auto bolt = blast(gateway, spell::lightning_bolt, victim(), with(victim(), more));
    check(bolt.defended_loss == bolt.plain_loss, "Lightning harms it as anyone");

    const auto half_more =
        blast(treasures, spell::fireball, victim(), with(victim(), native(treasures, 153)));
    check(half_more.defended_loss == half_more.plain_loss + half_more.plain_loss / 2,
          "Treasures' fire harms it half as much again");
    const int guardian = native(treasures, 133);
    for (const int number : {spell::fireball, spell::lightning_bolt, spell::cone_of_cold})
    {
        const auto element = blast(treasures, number, victim(), with(victim(), guardian));
        check(element.defended_loss == weighed(element, halved),
              "A stone guardian takes half from fire, lightning and cold");
    }
}

// How many times the log says the defended creature was healed.
int healings(const Blast &result)
{
    return logged(*result.fight.session, "{name} is healed.", "Defended");
}

// Death Knights' elemental defenses (effhndlr.pas): cold harms double
// (EffColdVulnerable, its 75); cold and electricity half
// (EffResistColdAndElectricity, 83); magical fire heals by its damage
// (EffHealedByFire, 76); and a flesh golem is healed by lightning, a point
// for each die, and slowed by fire or cold (EffShockHealsFireSlows, 101).
void death_knights_defenses_weigh_the_element()
{
    const auto doubled = [](int harm)
    {
        return harm * 2;
    };
    const auto cold = blast(death_knights, spell::cone_of_cold, victim(),
                            with(victim(), native(death_knights, 75)));
    check(cold.defended_loss == weighed(cold, doubled), "Cold harms it double (75)");

    const int resists = native(death_knights, 83);
    for (const int number : {spell::cone_of_cold, spell::lightning_bolt})
    {
        const auto half = blast(death_knights, number, victim(), with(victim(), resists));
        check(half.defended_loss == weighed(half, halved), "Cold and lightning do half (83)");
    }
    const auto fire = blast(death_knights, spell::fireball, victim(), with(victim(), resists));
    check(fire.defended_loss == fire.plain_loss, "Fire harms it in full (83)");

    const int fire_heals = native(death_knights, 76);
    const auto healed = blast(death_knights, spell::fireball, victim(), with(victim(), fire_heals));
    check(healed.defended_loss == -healed.plain_loss && healings(healed) == 1,
          "A fireball heals it by the fire's damage (76)");
    const auto bolt =
        blast(death_knights, spell::lightning_bolt, victim(), with(victim(), fire_heals));
    check(bolt.defended_loss == bolt.plain_loss, "Lightning harms it as anyone (76)");

    constexpr int mage_level = 12;
    const int golem = native(death_knights, 101);
    const auto mended =
        blast(death_knights, spell::lightning_bolt, victim(), with(victim(), golem), mage_level);
    check(healings(mended) > 0 && mended.defended_loss == -mage_level * healings(mended),
          "Each bolt heals a flesh golem a point for each of its dice (101)");
    for (const int number : {spell::fireball, spell::cone_of_cold})
    {
        const auto slowed = blast(death_knights, number, victim(), with(victim(), golem));
        const auto slow = effect_on(*slowed.fight.session, "Defended", condition::slowed);
        check(slowed.defended_loss == 0 && slow && slow->minutes >= 2 && slow->minutes <= 12,
              "Fire or cold slows a flesh golem for 2d6 rounds and does no harm (101)");
    }
}

// Whether magic resistance turned the spell from the defended creature. One
// let through does its whole harm, or half to whichever creature rolls a 20.
bool turned_whole(const Blast &result)
{
    check(result.defended_loss == 0 || result.defended_loss == result.plain_loss ||
              result.defended_loss == halved(result.plain_loss) ||
              halved(result.defended_loss) == result.plain_loss,
          "Magic resistance turns a spell whole or not at all");
    return result.defended_loss == 0;
}

// Pool of Radiance's magic resistance (effhndlr.pas, MagicResistance): 50 in
// 100 for the strong kind (105) and 15 for the weak (106) against a caster of
// level 11, 5 more for each level above and 5 fewer for each below. A chance
// below 0 wraps in the original's byte to one that always resists.
void pool_magic_resistance_grows_with_the_caster()
{
    const auto turned = [](int code, int level)
    {
        const auto result = blast(pool, spell::fireball, victim(), with(victim(), code), level);
        return turned_whole(result);
    };
    check(turned(105, 21), "The strong kind always turns a level-21 caster's spell (100 in 100)");
    check(harm_from(pool, 1, spell::magic_missile, with(victim(), 105)) ==
              harm_from(pool, 1, spell::magic_missile, victim()),
          "And never a level-1 caster's (0 in 100)");
    check(turned(106, 28), "The weak kind always turns a level-28 caster's spell (100 in 100)");
    check(!turned(106, 8), "Never a level-8 caster's (0 in 100)");
    check(turned(106, 7), "And always a level-7 caster's, whose chance wraps below 0");
}

// Curse's magic resistance lessens with the caster's level, as AD&D's does
// (its 105 and 106): 50 or 15 in 100 at level 11, 5 fewer for each level above.
void curse_magic_resistance_lessens_with_the_caster()
{
    const auto turned = [](int code, int level, std::uint64_t seed)
    {
        const auto result =
            blast(curse, spell::fireball, victim(), with(victim(), code), level, seed);
        return turned_whole(result);
    };
    check(harm_from(curse, 1, spell::magic_missile, with(victim(), 305)) == 0 &&
              harm_from(curse, 1, spell::magic_missile, victim()) > 0,
          "The strong kind always turns a level-1 caster's spell (100 in 100)");
    check(!turned(305, 21, 105), "And never a level-21 caster's (0 in 100)");
    check(!turned(306, 14, 105), "The weak kind never turns a level-14 caster's (0 in 100)");
    int turned_at_five = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        turned_at_five += turned(306, 5, seed) ? 1 : 0;
    }
    check(turned_at_five >= 10 && turned_at_five <= 26,
          "It turns about 45 in 100 of a level-5 caster's: " + std::to_string(turned_at_five) +
              " of 40");
}

bool held(const Fight &fight)
{
    return view_of(fight.session->snapshot(), "Target").status == "helpless";
}

bool charmed(const Fight &fight)
{
    return view_of(fight.session->snapshot(), "Target").side == rules::Side::party;
}

bool carries(const Fight &fight, int code)
{
    return effect_on(*fight.session, "Target", code).has_value();
}

// Immunities to conditions (effhndlr.pas): to charm and sleep (108), to
// paralysis and poison (111), and to all four (125).
void pool_immunities_refuse_the_condition()
{
    const auto charm = [](const original::Combatant &target)
    {
        return cast_at(pool, ClassSlot::magic_user, 1, spell::charm_person, target);
    };
    const auto hold = [](const original::Combatant &target)
    {
        return cast_at(pool, ClassSlot::cleric, 5, spell::hold_person, target);
    };
    const auto sleep = [](const original::Combatant &target)
    {
        return cast_at(pool, ClassSlot::magic_user, 1, spell::sleep, target);
    };
    const auto weak = []
    {
        auto c = victim(5);
        c.level = 0;
        return c;
    };
    check(charmed(charm(victim())) && held(hold(victim())) && held(sleep(weak())),
          "Charm Person, Hold Person and Sleep take one with no immunity");
    check(!charmed(charm(with(victim(), 108))) && !held(sleep(with(weak(), 108))),
          "Neither charm nor sleep takes one immune to them (108)");
    check(held(hold(with(victim(), 108))), "It can be held (108)");
    check(!held(hold(with(victim(), 111))), "Hold Person does not take one immune to it (111)");
    check(charmed(charm(with(victim(), 111))), "It can be charmed (111)");
    check(!charmed(charm(with(victim(), 125))) && !held(hold(with(victim(), 125))) &&
              !held(sleep(with(weak(), 125))),
          "Charm, sleep and paralysis all fail on one immune to them (125)");

    // The poison save of the immune is made on any roll but a natural 1.
    const auto saves_poison_on_a_two = [](const original::Combatant &target)
    {
        return original::detail::makes_saving_throw(target, pool, 2, Save::paralysis_poison_death,
                                                    0, {});
    };
    check(!saves_poison_on_a_two(victim()) && saves_poison_on_a_two(with(victim(), 111)) &&
              saves_poison_on_a_two(with(victim(), 125)),
          "Immunity to poison makes the save against it (111, 125)");
    check(
        !original::detail::makes_saving_throw(with(victim(), 111), pool, 1,
                                              Save::paralysis_poison_death, 0, {}) &&
            !original::detail::makes_saving_throw(with(victim(), 111), pool, 2, Save::spell, 0, {}),
        "But not on a natural 1, nor a save against spells");
}

// Dark Queen's paralyzing touch is added through the target's immunities
// (effects.c, fx_paralyze), so immunity to paralysis alone (its 142) refuses
// it. Pool's touch adds the paralysis past them (ParalyzeTarget, AddEffect),
// which monster_special_efficacy_tests.cpp holds it to.
void dark_queen_paralysis_immunity_stops_a_touch()
{
    const auto touched = [](const original::Combatant &target)
    {
        const auto ghoul = with(hitter({2, 1, 1, 0}), native(dark_queen, 132));
        return held(attack_for(ghoul, target, 1, dark_queen));
    };
    check(touched(victim()), "The touch holds one with no immunity");
    check(!touched(with(victim(), native(dark_queen, 142))), "It does not hold the immune");
}

// A paralyzing touch goes through the victim's immunities in the games whose
// ParalyzeTarget (fx_paralyze) adds it with a message: Mind Blank cancels it
// (EffMindBlank), and Secret's iron golem (its 79) and Treasures' stone
// guardian (its 142) take no effect at all. Pool of Radiance's, Curse's,
// Gateway's, Champions' and Death Knights' adds it past them (AddEffect).
void immunities_stop_a_later_paralyzing_touch()
{
    struct Touch
    {
        GoldBoxGame title;
        int touch, immunity;
        bool stopped;
    };

    for (const auto &[title, touch, immunity, stopped] :
         {Touch{secret, 88, 79, true}, Touch{darkness, 88, 123, true},
          Touch{treasures, 88, 123, true}, Touch{treasures, 88, 142, true},
          Touch{adventures, 224, 123, true}, Touch{dark_queen, 132, 123, true},
          Touch{gateway, 67, 109, false}, Touch{champions, 81, 97, false}})
    {
        const auto touched = [title = title, touch = touch](const original::Combatant &target)
        {
            const auto ghoul = with(hitter({2, 1, 1, 0}), native(title, touch));
            return held(attack_for(ghoul, target, 1, title));
        };
        const auto what = "Touch " + std::to_string(touch) + " on one with effect " +
                          std::to_string(immunity) + " of game " +
                          std::to_string(static_cast<int>(title));
        check(touched(victim()), what + ": it holds one without");
        check(touched(with(victim(), native(title, immunity))) != stopped, what);
    }
}

// An elf resists sleep and charm 90 in 100 (EffElfResistance, 107) and a
// half-elf 30 in 100 (124). With the same dice a human falls to either spell
// but when it saves; the elf and half-elf fall in some of those fights only.
void elves_resist_sleep_and_charm()
{
    constexpr std::uint64_t fights = 60;
    const auto charm_takes = [](const original::Combatant &target, std::uint64_t seed)
    {
        return charmed(cast_at(pool, ClassSlot::magic_user, 1, spell::charm_person, target, seed));
    };
    const auto sleep_takes = [](const original::Combatant &target, std::uint64_t seed)
    {
        return held(cast_at(pool, ClassSlot::magic_user, 1, spell::sleep, target, seed));
    };
    const auto rates =
        [](const auto &takes, const original::Combatant &human, const std::string &spell_name)
    {
        int humans = 0, elves = 0, half_elves = 0;
        for (std::uint64_t seed = 1; seed <= fights; ++seed)
        {
            humans += takes(human, seed) ? 1 : 0;
            elves += takes(with(human, 107), seed) ? 1 : 0;
            half_elves += takes(with(human, 124), seed) ? 1 : 0;
        }
        const auto counts = std::to_string(humans) + " humans, " + std::to_string(elves) +
                            " elves, " + std::to_string(half_elves) + " half-elves of 60";
        check(humans >= 50, spell_name + " takes nearly every human: " + counts);
        check(elves >= 1 && elves <= 12, spell_name + " takes about 6 elves in 60: " + counts);
        check(half_elves >= 32 && half_elves <= 52,
              spell_name + " takes about 42 half-elves in 60: " + counts);
    };
    auto drowsy = victim(5);
    drowsy.level = 0;
    rates(charm_takes, victim(), "Charm Person");
    rates(sleep_takes, drowsy, "Sleep");
}

// A dracolich shrugs off fear, enfeeblement and feeblemind (Curse's 133); a Treasures
// stone guardian takes no effect at all (its 142, NullifyAttack); Death
// Knights' confusion-proof creatures are never confused (EffImmuneConfusion,
// its 80).
void later_immunities_refuse_the_condition()
{
    const auto fear = [](const original::Combatant &target)
    {
        return carries(cast_at(curse, ClassSlot::magic_user, 9, spell::fear, target),
                       condition::fear);
    };
    const auto feeblemind = [](const original::Combatant &target)
    {
        return carries(cast_at(curse, ClassSlot::magic_user, 9, spell::feeblemind, target),
                       condition::feeblemind);
    };
    const auto enfeeble = [](const original::Combatant &target)
    {
        return carries(cast_at(curse, ClassSlot::magic_user, 9, spell::ray_of_enfeeblement, target),
                       condition::enfeebled);
    };
    check(fear(victim()) && feeblemind(victim()) && enfeeble(victim()),
          "Fear, Feeblemind and enfeeblement take one with no immunity");
    check(!fear(with(victim(), 333)) && !feeblemind(with(victim(), 333)) &&
              !enfeeble(with(victim(), 333)),
          "None takes a dracolich (333)");
    check(held(cast_at(curse, ClassSlot::cleric, 5, spell::hold_person, with(victim(), 333))),
          "A dracolich's immunity is to those alone");

    // The later games' Hold and Charm Person take no monster but a person.
    auto person = victim();
    person.race = 7;
    const int guardian = native(treasures, 142);
    const auto hold = [](const original::Combatant &target)
    {
        return held(cast_at(treasures, ClassSlot::cleric, 5, spell::hold_person, target));
    };
    check(hold(person) && !hold(with(person, guardian)),
          "Hold Person does not take a stone guardian");
    const auto charm = [](const original::Combatant &target)
    {
        return charmed(cast_at(treasures, ClassSlot::magic_user, 1, spell::charm_person, target));
    };
    check(charm(person) && !charm(with(person, guardian)), "Nor does Charm Person");
    const auto burned = blast(treasures, spell::fireball, victim(), with(victim(), guardian));
    check(burned.defended_loss == burned.plain_loss, "A fireball still burns it");

    const int steady = native(death_knights, 80);
    const auto confuse = [](const original::Combatant &target)
    {
        return carries(cast_at(death_knights, ClassSlot::magic_user, 9, spell::confusion, target),
                       condition::confusion);
    };
    check(confuse(victim()) && !confuse(with(victim(), steady)),
          "Confusion does not take the confusion-proof");
    check(held(cast_at(death_knights, ClassSlot::cleric, 5, spell::hold_person,
                       with(person, steady))),
          "Which can still be held");
}

// A Treasures stone guardian dies by Stone to Flesh (its 134, SpellStoneToFlesh).
void stone_to_flesh_kills_a_stone_guardian()
{
    const auto cast = [](const original::Combatant &target)
    {
        return view_of(cast_at(treasures, ClassSlot::magic_user, 14, spell::stone_to_flesh, target)
                           .session->snapshot(),
                       "Target");
    };
    check(cast(with(creature(50), native(treasures, 134))).dead, "The spell kills the guardian");
    const auto other = cast(creature(50));
    check(!other.dead && other.hit_points == 50, "It does nothing to living flesh");
}

// A dwarf strikes its sworn foes 1 better (26) and a gnome its own (18);
// bugbears and their like strike a gnome 4 worse (48) (effhndlr.pas, 18, 26, 48).
void races_know_their_foes()
{
    const auto target = [](int kin_bits)
    {
        auto c = creature(100000, 0);
        c.kin = kin_bits;
        return c;
    };
    const auto orc = target(original::kin::dwarf_foe), kobold = target(original::kin::gnome_foe);
    const auto dwarf = blows(with(swordsman(21), 26), orc);
    check(dwarf == blows(swordsman(20), orc) && dwarf != blows(swordsman(21), orc),
          "A dwarf strikes its foe as one whose THAC0 is 1 better (26)");
    check(blows(with(swordsman(21), 26), kobold) == blows(swordsman(21), kobold),
          "And a gnome's foe no better");
    const auto gnome = blows(with(swordsman(21), 18), kobold);
    check(gnome == blows(swordsman(20), kobold) && gnome != blows(swordsman(21), kobold),
          "A gnome strikes its foe as one whose THAC0 is 1 better (18)");
    check(blows(with(swordsman(21), 18), orc) == blows(swordsman(21), orc),
          "And a dwarf's foe no better");

    const auto bugbear = [](int thac0)
    {
        auto c = swordsman(thac0);
        c.kin = original::kin::bugbear;
        return c;
    };
    const auto small = with(creature(100000, 0), 48), plain = creature(100000, 0);
    const auto at_a_gnome = blows(bugbear(21), small);
    check(at_a_gnome == blows(bugbear(25), plain) && at_a_gnome != blows(bugbear(21), plain),
          "A bugbear strikes a gnome as one whose THAC0 is 4 worse (48)");
    check(blows(swordsman(21), small) == blows(swordsman(21), plain),
          "Another creature strikes the gnome as it strikes anyone");
}

// Death Knights' ward against evil keeps what Dispel Evil would send away 7
// worse off to hit its bearer (EffDispelEvil, its 4).
void death_knights_ward_keeps_evil_off()
{
    const auto fiend = [](int thac0)
    {
        auto c = swordsman(thac0);
        c.traits = original::trait::dispel_evil;
        return c;
    };
    const auto plain = creature(100000, 0), warded = with(plain, native(death_knights, 4));
    const auto held_off = blows(fiend(16), warded, death_knights);
    check(held_off == blows(fiend(23), plain, death_knights) &&
              held_off != blows(fiend(16), plain, death_knights),
          "A fiend strikes the warded as one whose THAC0 is 7 worse");
    check(blows(swordsman(16), warded, death_knights) == blows(swordsman(16), plain, death_knights),
          "Another creature strikes it as it strikes anyone");
}

// A frenzied aurak strikes 2 better and is 2 harder to strike (Champions'
// EffCombatBonus, its 57).
void a_frenzied_aurak_fights_better()
{
    const int frenzy = native(champions, 57);
    const auto plain = creature(100000, 0);
    check(blows(with(swordsman(21), frenzy), plain, champions) ==
              blows(swordsman(19), plain, champions),
          "It strikes as one whose THAC0 is 2 better");
    check(blows(swordsman(21), with(plain, frenzy), champions) ==
              blows(swordsman(23), plain, champions),
          "It is struck as by one whose THAC0 is 2 worse");
    check(blows(swordsman(19), plain, champions) != blows(swordsman(21), plain, champions) &&
              blows(swordsman(23), plain, champions) != blows(swordsman(21), plain, champions),
          "Either 2 changes some of the blows");
}

// The lowest natural roll that makes the creature's save, 21 for none.
int lowest_saving_roll(const original::Combatant &target, GoldBoxGame title, Save save)
{
    for (int natural = 2; natural <= 20; ++natural)
    {
        if (original::detail::makes_saving_throw(target, title, natural, save, 0, {}))
        {
            return natural;
        }
    }
    return 21;
}

// Constitution helps a dwarf or halfling against poison (90), a dwarf, gnome
// or halfling against spells, rods, staves and wands (97), and the hardy of
// Krynn against all of them (its 94): 1 for a Constitution of 4 to 6, 2 for 7
// to 10, 3 for 11 to 13, 4 for 14 to 17 and 5 for 18 to 20 (effhndlr.pas,
// EffConPoisonSave, EffConSpellSave).
void constitution_helps_the_small_folk_save()
{
    const auto folk = [](int code, int constitution)
    {
        auto c = creature(10);
        c.saving_throws.fill(15);
        c.constitution = constitution;
        if (code != 0)
        {
            c.effects.push_back({code, 0, 0, false});
        }
        return c;
    };
    static constexpr std::array<std::pair<int, int>, 12> bonus_by_constitution{{{3, 0},
                                                                                {4, 1},
                                                                                {6, 1},
                                                                                {7, 2},
                                                                                {10, 2},
                                                                                {11, 3},
                                                                                {13, 3},
                                                                                {14, 4},
                                                                                {17, 4},
                                                                                {18, 5},
                                                                                {20, 5},
                                                                                {21, 0}}};
    for (const auto &[constitution, bonus] : bonus_by_constitution)
    {
        check(lowest_saving_roll(folk(90, constitution), pool, Save::paralysis_poison_death) ==
                  15 - bonus,
              "Against poison, Constitution " + std::to_string(constitution) + " saves " +
                  std::to_string(bonus) + " better (90)");
        check(lowest_saving_roll(folk(97, constitution), pool, Save::spell) == 15 - bonus &&
                  lowest_saving_roll(folk(97, constitution), pool, Save::rod_staff_wand) ==
                      15 - bonus,
              "Against spells and wands, Constitution " + std::to_string(constitution) + " saves " +
                  std::to_string(bonus) + " better (97)");
    }
    check(lowest_saving_roll(folk(90, 14), pool, Save::spell) == 15 &&
              lowest_saving_roll(folk(97, 14), pool, Save::paralysis_poison_death) == 15 &&
              lowest_saving_roll(folk(97, 14), pool, Save::breath_weapon) == 15 &&
              lowest_saving_roll(folk(0, 14), pool, Save::paralysis_poison_death) == 15,
          "Each helps only its own saves, and a human has neither");

    const int hardy = native(champions, 94);
    for (const auto save : {Save::paralysis_poison_death, Save::rod_staff_wand, Save::spell})
    {
        check(lowest_saving_roll(folk(hardy, 14), champions, save) == 11,
              "Krynn's hardy folk save 4 better against poison, wands and spells");
    }
    check(lowest_saving_roll(folk(hardy, 14), champions, Save::breath_weapon) == 15 &&
              lowest_saving_roll(folk(hardy, 14), champions, Save::petrification_polymorph) == 15,
          "But not against breath or petrification");
}

// Death Knights' regeneration heals 3 Hit Points at each of the creature's
// turns, never past its maximum (EffRegenerateThree, its 84).
void death_knights_regeneration_heals_three_a_turn()
{
    const auto wounded = [](int hit_points, bool regenerates)
    {
        auto c = creature(1000, 5);
        c.hit_points = hit_points;
        if (regenerates)
        {
            c.effects.push_back({native(death_knights, 84), 0, 0, false});
        }
        return c;
    };
    auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, creature(100)},
                          {"Troll", rules::Side::opposition, {7, 1}, wounded(500, true)},
                          {"Nearly whole", rules::Side::opposition, {7, 3}, wounded(999, true)},
                          {"Plain", rules::Side::opposition, {7, 5}, wounded(500, false)}},
                         61, death_knights);
    auto &session = *fight.session;
    const auto hit_points = [&](std::string_view name)
    {
        return view_of(session.snapshot(), name).hit_points;
    };
    for (int turn = 1; turn <= 3; ++turn)
    {
        until_turn_of(session, "Troll");
        check(hit_points("Troll") == 500 + 3 * turn,
              "It has healed 3 at the start of turn " + std::to_string(turn));
        check(session.submit(order(session, "end")), "The troll ends its turn");
    }
    until_turn_of(session, "Fighter");
    check(hit_points("Nearly whole") == 1000, "It heals no further than its maximum");
    check(hit_points("Plain") == 500, "A creature without the effect does not heal");
}

// A Treasures vilstrak moves twice as far in the first round (its 146).
void a_vilstrak_starts_quickly()
{
    auto fight = arrange(
        {{"Fighter", rules::Side::party, {0, 3}, creature(100)},
         {"Vilstrak", rules::Side::opposition, {7, 1}, with(creature(100), native(treasures, 146))},
         {"Plain", rules::Side::opposition, {7, 5}, creature(100)}},
        61, treasures);
    auto &session = *fight.session;
    const auto reach = [&](std::string_view name)
    {
        return view_of(session.snapshot(), name).movement_feet;
    };
    check(session.snapshot().round == 1 && reach("Plain") > 0 &&
              reach("Vilstrak") == 2 * reach("Plain"),
          "In the first round it moves twice as far as its like");
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round == 2;
        });
    check(session.snapshot().round == 2 && reach("Vilstrak") == reach("Plain"),
          "From the second round it moves as far as they do");
}

// Curse's alias for invisibility starts every fight unseen (its 138): no one
// can single it out but one that detects the invisible (24).
void some_start_every_fight_unseen()
{
    const auto can_strike = [](std::string_view striker, const original::Combatant &lurker)
    {
        auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, creature(100)},
                              {"Seer", rules::Side::party, {3, 4}, with(creature(100), 24)},
                              {"Lurker", rules::Side::opposition, {4, 3}, lurker}},
                             67, curse);
        until_turn_of(*fight.session, striker);
        return offered(*fight.session, "melee", "Lurker").has_value();
    };
    const auto unseen = with(creature(100), native(curse, 138));
    check(!can_strike("Fighter", unseen), "A fighter cannot single out what starts unseen");
    check(can_strike("Seer", unseen), "One that detects the invisible can");
    check(can_strike("Fighter", creature(100)), "Anyone can strike a creature in plain sight");
}

// Camouflage hides its bearer again 95 times in 100 each round (effhndlr.pas,
// EffCamouflage, 72): a foe beside it can seldom single it out.
void camouflage_hides_most_rounds()
{
    const auto rounds_hidden = [](const original::Combatant &lurker)
    {
        auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, creature(100)},
                              {"Lurker", rules::Side::opposition, {4, 3}, lurker}},
                             67);
        auto &session = *fight.session;
        int hidden = 0;
        for (unsigned round = 1; round <= 40; ++round)
        {
            until_turn_of(session, "Fighter");
            check(session.snapshot().round == round, "The fighter acts once a round");
            hidden += offered(session, "melee", "Lurker") ? 0 : 1;
            check(session.submit(order(session, "end")), "The fighter ends its turn");
        }
        return hidden;
    };
    const int hidden = rounds_hidden(with(creature(100), 72));
    check(hidden >= 33 && hidden <= 40,
          "Camouflaged, it is hidden about 95 rounds in 100: " + std::to_string(hidden) + " of 40");
    check(rounds_hidden(creature(100)) == 0, "Without camouflage it is never hidden");
}

} // namespace

int main()
{
    try
    {
        curse_defenses_weigh_the_weapon();
        gateway_holy_water_passes_the_need_of_magic();
        darkness_halves_a_crushing_blow();
        death_knights_need_of_plus_three();
        oil_burns_a_mummy();
        a_salamanders_heat_burns_the_unprotected();
        the_frontier_games_named_gear_works_by_its_name();
        dark_queen_water_hampers_weapons();
        dark_queen_disruption_destroys_the_undead();
        dark_queen_dragon_slayer_bites_dragons();
        some_dodge_what_is_thrown_from_afar();
        pool_defenses_weigh_the_element();
        fire_and_magic_harm_a_pool_mummy_more();
        curse_and_gateway_defenses_halve_as_pools();
        champions_cold_immunity_stops_the_harm();
        curse_defenses_weigh_the_element();
        the_frontier_games_weigh_fire();
        death_knights_defenses_weigh_the_element();
        pool_magic_resistance_grows_with_the_caster();
        curse_magic_resistance_lessens_with_the_caster();
        pool_immunities_refuse_the_condition();
        dark_queen_paralysis_immunity_stops_a_touch();
        immunities_stop_a_later_paralyzing_touch();
        elves_resist_sleep_and_charm();
        later_immunities_refuse_the_condition();
        stone_to_flesh_kills_a_stone_guardian();
        races_know_their_foes();
        death_knights_ward_keeps_evil_off();
        a_frenzied_aurak_fights_better();
        constitution_helps_the_small_folk_save();
        death_knights_regeneration_heals_three_a_turn();
        a_vilstrak_starts_quickly();
        some_start_every_fight_unseen();
        camouflage_hides_most_rounds();
        std::cout << "Creature defense efficacy passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
