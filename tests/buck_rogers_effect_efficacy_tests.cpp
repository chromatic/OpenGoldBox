// What the Buck Rogers games' special items and creature effects do, in
// Countdown to Doomsday and Matrix Cubed: each is driven through the rules
// and its outcome asserted (the grenades and their clouds, the Sonic Stunner,
// goggles and masks, the jetpack, what a creature is proof against, poison,
// blindness, stuns, helplessness and fear, the treatments, the scripts that
// hurt, and what enemy fire does to a ship and its crew). The checks need no
// game files. Each names the routine of the original it follows.
#include "opengold/buck_rogers_characters.h"
#include "opengold/buck_rogers_combat.h"
#include "opengold/buck_rogers_records.h"
#include "opengold/buck_rogers_rules.h"
#include "opengold/buck_rogers_ship_combat.h"
#include "opengold/buck_rogers_upkeep.h"
#include "opengold/campaign_session.h"
#include "opengold/ecl.h"
#include "opengold/original.h"
#include "opengold/random_state.h"
#include "opengold/rolf_tour.h"
#include "opengold/rules.h"
#include "test_support.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <exception>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
namespace br = opengold::buck_rogers;
namespace og = opengold::original;
using og::BuckRogersStatus;
using og::Profession;
using og::Skill;
using opengold::GoldBoxGame;
using opengold::RandomState;
using opengold::rules::Cell;
using opengold::rules::CombatSession;
using opengold::rules::EntityId;
using opengold::rules::Participant;
using opengold::rules::Side;
using opengold::test::check;

// A d20 never settles a roll: a natural 1 always misses or fails and a
// natural 20 always hits or saves. A case that hangs on one is played with a
// number that settles nineteen rolls in twenty (a saving throw of 21 or of
// 2), once for each of these seeds, and must come out its way in most.
constexpr std::uint64_t trials = 24;
constexpr std::uint8_t fails_the_save = 21, makes_the_save = 2;

[[nodiscard]] bool nearly_always(int times)
{
    return times >= 18;
}

[[nodiscard]] bool hardly_ever(int times)
{
    return times <= 6;
}

// ITEMS' rows the checks use, as the games' file has them (countdown_tests.cpp
// checks the same rows against the file).
std::vector<br::ItemType> ground_types()
{
    std::vector<br::ItemType> types(39);
    const auto row = [&types](std::size_t type, br::ItemType values)
    {
        types[type] = values;
    };
    // slot, attacks doubled, class or armor, heavy, dice, sides, bonus, range, consumable
    row(7, {0, 8, 1, 0, 1, 4, 0, 16, 0});
    row(9, {0, 6, 3, 0, 1, 8, 0, 32, 0});
    row(10, {0, 8, 2, 0, 1, 10, 0, 16, 0});
    row(12, {0, 8, 4, 0, 1, 10, 0, 16, 0});
    row(15, {0, 4, 6, 0, 0, 0, 0, 4, 0});
    row(17, {0, 2, 9, 1, 4, 10, 0, 20, 0});
    row(18, {0, 2, 7, 1, 5, 10, 0, 40, 0});
    row(24, {1, 0, 62, 0, 0, 0, 0, 0, 0});
    row(27, {3, 0, 0, 0, 0, 0, 0, 0, 0});
    row(28, {4, 0, 0, 0, 0, 0, 0, 0, 0});
    row(30, {2, 0, 0, 0, 0, 0, 0, 0, 0});
    row(34, {0, 2, 8, 0, 0, 0, 0, 3, 1});
    row(35, {0, 2, 8, 0, 1, 4, 2, 3, 1});
    row(36, {0, 2, 8, 0, 1, 3, 0, 3, 1});
    row(37, {0, 2, 8, 0, 0, 0, 0, 3, 1});
    return types;
}

// The item types and the projectiles their grenades and heavy weapons fire.
namespace item
{
constexpr std::uint8_t needle_gun = 7, laser_pistol = 9, rocket_pistol = 10, microwave_gun = 12,
                       sonic_stunner = 15, plasma_thrower = 17, rocket_launcher = 18,
                       battle_armor = 24, goggles = 27, breathing_mask = 28, jetpack = 30,
                       gas_grenade = 34, stun_grenade = 35, dazzle_grenade = 36, chaff_grenade = 37;
} // namespace item

namespace projectile
{
constexpr int dazzle = 5, gas = 7, chaff = 8, mist = 9, plasma = 10, rocket = 11, stun = 12;
} // namespace projectile

// A readied item of a type with its rounds, and the projectile it fires (its
// special bytes).
br::Item readied(std::uint8_t type, int quantity = 0, int kind = 0)
{
    br::Item made;
    made.type = type;
    made.quantity = static_cast<std::uint8_t>(quantity);
    // Grenades come in bundles; the rest are not joined (C_Item.NOT_JOINABLE).
    const bool grenade = type >= 32 && type <= 38;
    made.flags = static_cast<std::uint8_t>(br::Item::readied | (grenade ? 0 : 0x20));
    if (kind != 0)
    {
        made.special = {0, static_cast<std::uint8_t>(kind), 128};
    }
    return made;
}

// A made fighter of a career: combat value 40, Armor Class 50, 20 Hit
// Points, one unarmed attack a round for 1d3 and no second attack slot.
br::Creature made_fighter(Profession career = Profession::warrior)
{
    br::Creature made;
    made.race = static_cast<std::uint8_t>(
        og::record_race(og::Race::terran, GoldBoxGame::countdown_to_doomsday));
    made.career = og::record_career(career);
    made.level = 2;
    made.enabled = 1;
    made.status = 1;
    made.abilities = {12, 14, 12, 13, 11, 10, 15};
    made.base_combat = 40;
    made.base_armor_class = 50;
    made.base_movement = 12;
    made.hit_points = made.hit_point_maximum = 20;
    made.unarmed_attacks_doubled = 2;
    made.unarmed_dice_count = {1, 0};
    made.unarmed_dice_sides = {3, 0};
    made.saves = {15, 14, 14, 13, 13, 16, 13, 13};
    return made;
}

// A fighter whose blows and shots land on every roll but a natural 1.
br::Creature sure_shot(Profession career = Profession::warrior)
{
    auto made = made_fighter(career);
    made.base_combat = 100;
    return made;
}

// A trooper with this number to roll for one kind of saving throw.
br::Creature trooper_saving(int category, std::uint8_t needed)
{
    auto made = made_fighter();
    made.saves[static_cast<std::size_t>(category)] = needed;
    return made;
}

// A creature in a fight with its gear and the effects it is under as the
// fight begins: BUCK, his teammates, or RAM's troopers.
Participant fighter(EntityId id, Side side, Cell cell, const br::Creature &creature,
                    std::vector<br::Item> items = {}, std::vector<og::GroundEffect> effects = {})
{
    Participant made;
    made.id = id;
    made.name = id == 1               ? "BUCK"
                : side == Side::party ? "TEAMMATE " + std::to_string(id)
                                      : "RAM TROOPER " + std::to_string(id);
    made.definition = made.name;
    made.side = side;
    made.cell = cell;
    og::GroundRecord record{creature, std::move(items), ground_types()};
    record.effects = std::move(effects);
    made.character_profile = og::encode_ground_record(record);
    return made;
}

// The games share these rules: odd trials are played in Countdown to Doomsday,
// even ones in Matrix Cubed.
[[nodiscard]] GoldBoxGame game_of(std::uint64_t trial)
{
    return trial % 2 == 1 ? GoldBoxGame::countdown_to_doomsday : GoldBoxGame::matrix_cubed;
}

// Where a fight is: an open field, indoors and with gravity unless a test
// needs otherwise.
struct Field
{
    int width{12}, height{8};
    bool outdoors{}, zero_gravity{};
};

// A Buck Rogers fight through the rules module, as the game runs one. The
// test plays every creature's turn.
struct GroundFight
{
    std::unique_ptr<opengold::rules::RulesModule> module;
    std::unique_ptr<CombatSession> session;
};

GroundFight ground_fight(std::uint64_t trial, std::vector<Participant> participants,
                         const Field &field = {})
{
    opengold::rules::Encounter encounter;
    encounter.morale = 100;
    encounter.battlefield.width = field.width;
    encounter.battlefield.height = field.height;
    encounter.battlefield.terrain = std::vector(
        static_cast<std::size_t>(field.width * field.height), opengold::rules::Terrain::open);
    encounter.participants = std::move(participants);
    encounter.outdoors = field.outdoors;
    encounter.zero_gravity = field.zero_gravity;
    og::Content content;
    content.game = game_of(trial);
    GroundFight fight{og::rules_module(std::move(content)), nullptr};
    fight.session = fight.module->create(std::move(encounter), trial);
    return fight;
}

const opengold::rules::CombatantView &view_of(const opengold::rules::Snapshot &snapshot,
                                              EntityId id)
{
    return *std::ranges::find(snapshot.combatants, id, &opengold::rules::CombatantView::id);
}

std::optional<opengold::rules::Command> offered(const CombatSession &session, std::string_view verb,
                                                EntityId target = 0)
{
    for (const auto &command : session.legal_commands())
    {
        if (command.verb == verb && (target == 0 || command.target == target))
        {
            return command;
        }
    }
    return std::nullopt;
}

// Gives the creature whose turn it is a command the fight offers it.
void order(CombatSession &session, std::string_view verb, EntityId target = 0)
{
    const auto command = offered(session, verb, target);
    check(command && session.submit(*command),
          "The fight offers and takes the command: " + std::string(verb));
}

// The same for a command aimed at a square: a move, a launch or a landing.
void order_at(CombatSession &session, std::string_view verb, Cell square)
{
    for (const auto &command : session.legal_commands())
    {
        if (command.verb == verb && command.destination == square)
        {
            check(session.submit(command), "The fight takes the command: " + std::string(verb));
            return;
        }
    }
    check(false, "The fight offers the command at that square: " + std::string(verb));
}

[[nodiscard]] bool fight_goes_on(const CombatSession &session)
{
    return session.snapshot().outcome == opengold::rules::Outcome::ongoing;
}

// Ends every turn that is not the creature's until it has one. False when
// the fight ends first or it gets no turn in 40.
bool to_turn_of(CombatSession &session, EntityId id)
{
    for (int turns = 0; turns < 40 && fight_goes_on(session); ++turns)
    {
        if (session.snapshot().actor == id)
        {
            return true;
        }
        order(session, "end");
    }
    return false;
}

// Ends every turn, in the fight's order, through the end of a round; the
// rounds in which the creature had a turn.
std::set<unsigned> rounds_it_acts(CombatSession &session, EntityId id, unsigned last_round)
{
    std::set<unsigned> rounds;
    for (int turns = 0; turns < 400 && fight_goes_on(session); ++turns)
    {
        const auto snapshot = session.snapshot();
        if (snapshot.round > last_round)
        {
            break;
        }
        if (snapshot.actor == id)
        {
            rounds.insert(snapshot.round);
        }
        order(session, "end");
    }
    return rounds;
}

// The first round, from now, in which a creature that has lost its turns has
// one again.
unsigned first_round_back(CombatSession &session, EntityId id)
{
    const auto rounds = rounds_it_acts(session, id, session.snapshot().round + 9);
    check(!rounds.empty(), "The creature gets a turn again");
    return *rounds.begin();
}

// The rounds an effect was given for, in a round now past or still going: the
// round it was given in may have ended since and taken its minute.
int rounds_given(const CombatSession &session, const og::GroundEffect &effect, unsigned given_in)
{
    return effect.minutes + static_cast<int>(session.snapshot().round - given_in);
}

// Ends every turn until the creature has one in this round.
void to_turn_in_round(CombatSession &session, EntityId id, unsigned round)
{
    while (to_turn_of(session, id) && session.snapshot().round < round)
    {
        order(session, "end");
    }
    check(session.snapshot().actor == id && session.snapshot().round == round,
          "The creature has a turn in the round");
}

// The record a fighter carries at this moment of the fight.
og::GroundRecord record_of(const CombatSession &session, EntityId id)
{
    auto record = og::decode_ground_record(view_of(session.snapshot(), id).persistent.resources);
    check(record.has_value(), "A Buck Rogers fighter keeps its record");
    return std::move(*record);
}

// The effect of a kind a fighter is under, if it is under one.
std::optional<og::GroundEffect> effect_on(const CombatSession &session, EntityId id, int code)
{
    const auto effects = record_of(session, id).effects;
    const auto found = std::ranges::find(effects, code, &og::GroundEffect::code);
    return found == effects.end() ? std::nullopt : std::optional{*found};
}

[[nodiscard]] int hit_points_of(const CombatSession &session, EntityId id)
{
    return view_of(session.snapshot(), id).hit_points;
}

[[nodiscard]] BuckRogersStatus status_in_fight(const CombatSession &session, EntityId id)
{
    return og::status_of(record_of(session, id).creature);
}

// How many lines of the fight's log begin with these words.
int lines_beginning(const CombatSession &session, std::string_view words)
{
    const auto log = session.snapshot().log_entries;
    return static_cast<int>(std::ranges::count_if(log,
                                                  [words](const opengold::rules::LogEntry &entry)
                                                  {
                                                      return entry.english.starts_with(words);
                                                  }));
}

// The codes of the effects a fighter is under, in order.
std::vector<int> effect_codes(const CombatSession &session, EntityId id)
{
    std::vector<int> codes;
    for (const auto &effect : record_of(session, id).effects)
    {
        codes.push_back(effect.code);
    }
    return codes;
}

// The rules' functions (buck_rogers_combat.h).

void an_items_plus_adds_to_its_numbers()
{
    // charhlp.pas WeaponAdjust and AdjustEquippedItem: a weapon's plus adds to
    // the attack and the damage, armor's to the Armor Class.
    const auto types = ground_types();
    const auto shooter = made_fighter();
    auto laser = readied(item::laser_pistol, 10);
    const auto plain = og::ground_numbers(shooter, std::vector{laser}, types, false);
    laser.plus = 2;
    const auto fine = og::ground_numbers(shooter, std::vector{laser}, types, false);
    check(plain.damage[0] == og::DamageDice{1, 8, 0} && fine.damage[0] == og::DamageDice{1, 8, 2} &&
              fine.attack_bonus == plain.attack_bonus + 2,
          "A laser pistol +2 is 2 better to hit and does 1d8 + 2");

    auto stunner = readied(item::sonic_stunner, 10);
    const auto plain_stunner = og::ground_numbers(shooter, std::vector{stunner}, types, false);
    stunner.plus = 3;
    const auto fine_stunner = og::ground_numbers(shooter, std::vector{stunner}, types, false);
    check(fine_stunner.attack_bonus == plain_stunner.attack_bonus + 3 &&
              fine_stunner.damage[0].bonus == 0,
          "A Sonic Stunner's plus adds to hit only: it does no damage");

    auto armor = readied(item::battle_armor);
    const auto armored = og::ground_numbers(shooter, std::vector{armor}, types, false);
    armor.plus = 3;
    const auto better = og::ground_numbers(shooter, std::vector{armor}, types, false);
    check(armored.armor_class[0] ==
                  og::ground_numbers(shooter, {}, types, false).armor_class[0] + 12 &&
              better.armor_class[0] == armored.armor_class[0] + 3 &&
              better.armor_class[1] == armored.armor_class[1] + 3,
          "Battle armor +3 adds 3 to the Armor Class, front and rear, on top of its 12");
}

// How many of 400 hits of 10 with a weapon, from a distance, do nothing to a
// creature under these effects. The rest must do all 10.
int hits_stopped(std::optional<og::WeaponClass> weapon, int distance,
                 const std::vector<og::GroundEffect> &effects)
{
    RandomState random{11};
    const og::GroundLine line{distance, false, false, false};
    int stopped = 0;
    for (int hit = 0; hit < 400; ++hit)
    {
        const int damage =
            og::damage_after_defenses(10, {weapon, distance, line, 0, 30}, effects, random);
        check(damage == 0 || damage == 10, "A hit is stopped whole or not at all");
        stopped += damage == 0 ? 1 : 0;
    }
    return stopped;
}

[[nodiscard]] bool about_half(int stopped)
{
    return stopped > 160 && stopped < 240;
}

void immunities_stop_their_own_weapons_only()
{
    // effhndlr.pas, the immunity handlers at WEAPON_DAMAGE_DEFENDER.
    using og::WeaponClass;
    const std::vector<og::GroundEffect> rocket_proof{{og::ground_effect::immune_to_rocket, 0, 0}};
    check(hits_stopped(WeaponClass::rocket, 4, rocket_proof) == 400 &&
              hits_stopped(WeaponClass::laser, 4, rocket_proof) == 0 &&
              hits_stopped(WeaponClass::microwave, 4, rocket_proof) == 0,
          "A creature immune to rockets takes nothing from them and all from other weapons");
    const std::vector<og::GroundEffect> microwave_proof{
        {og::ground_effect::immune_to_microwave, 0, 0}};
    check(hits_stopped(WeaponClass::microwave, 4, microwave_proof) == 400 &&
              hits_stopped(WeaponClass::rocket, 4, microwave_proof) == 0 &&
              hits_stopped(WeaponClass::heat, 4, microwave_proof) == 0,
          "A creature immune to microwaves takes nothing from them and all from other weapons");
}

void a_slug_dodger_dodges_half_the_slugs_from_afar()
{
    // effhndlr.pas EffDodgeSlugs: 50 percent, slug weapons, beyond the next square.
    using og::WeaponClass;
    const std::vector<og::GroundEffect> dodger{{og::ground_effect::dodges_slugs, 0, 0}};
    check(about_half(hits_stopped(WeaponClass::slug, 2, dodger)),
          "Half the slugs fired from two squares away miss a slug dodger");
    check(hits_stopped(WeaponClass::slug, 1, dodger) == 0,
          "It dodges none fired from the next square");
    check(hits_stopped(WeaponClass::laser, 2, dodger) == 0 &&
              hits_stopped(WeaponClass::rocket, 2, dodger) == 0 &&
              hits_stopped(WeaponClass::melee, 1, dodger) == 0,
          "It dodges slugs only");
}

void a_ranged_resister_shrugs_off_half_the_shots_from_afar()
{
    // effhndlr.pas EffResistRanged: 50 percent, slug to heat weapons, beyond
    // the next square.
    using og::WeaponClass;
    const std::vector<og::GroundEffect> resister{{og::ground_effect::resists_ranged, 0, 0}};
    for (const auto weapon : {WeaponClass::slug, WeaponClass::rocket, WeaponClass::laser,
                              WeaponClass::microwave, WeaponClass::heat})
    {
        check(about_half(hits_stopped(weapon, 2, resister)),
              "Half the shots from two squares away do nothing to a ranged resister");
        check(hits_stopped(weapon, 1, resister) == 0, "It resists none from the next square");
    }
    check(hits_stopped(WeaponClass::sonic, 2, resister) == 0 &&
              hits_stopped(WeaponClass::melee, 2, resister) == 0,
          "It resists neither a sonic weapon nor a blow");
}

void a_melee_resister_shrugs_off_half_the_weapon_blows()
{
    // effhndlr.pas EffResistMelee: 50 percent, melee weapons.
    using og::WeaponClass;
    const std::vector<og::GroundEffect> resister{{og::ground_effect::resists_melee, 0, 0}};
    check(about_half(hits_stopped(WeaponClass::melee, 1, resister)),
          "Half the blows of a melee weapon do nothing to a melee resister");
    check(hits_stopped(std::nullopt, 1, resister) == 0, "An unarmed blow is never resisted");
    check(hits_stopped(WeaponClass::slug, 1, resister) == 0 &&
              hits_stopped(WeaponClass::laser, 2, resister) == 0,
          "It resists no shot");
}

void an_unkillable_creature_takes_no_new_effect()
{
    // effhndlr.pas EffUnkillable at COND_EFFECT_IMMUNITY.
    using namespace og::ground_effect;
    for (const int code : {helpless, scared, blind, stunned, dizzy})
    {
        std::vector<og::GroundEffect> lucky{{unkillable, 0, 0}};
        check(!og::give_ground_effect(lucky, {code, 5, 0}, false, false, false) &&
                  lucky.size() == 1,
              "No effect lands on an unkillable creature");
        std::vector<og::GroundEffect> ordinary;
        check(og::give_ground_effect(ordinary, {code, 5, 0}, false, false, false) &&
                  ordinary.size() == 1 && ordinary[0].code == code && ordinary[0].minutes == 5,
              "The same effect lands on anyone else");
    }
}

void blindness_makes_saving_throws_four_worse()
{
    // effhndlr.pas EffBlind at SAVING_THROW: 4 from the roll.
    auto sighted = made_fighter();
    sighted.saves[og::ground_save::stun] = 12;
    auto four_harder = sighted;
    four_harder.saves[og::ground_save::stun] = 16;
    int lost_to_blindness = 0;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        RandomState clear{seed}, dark{seed}, harder{seed};
        const bool made = og::roll_ground_save(sighted, og::ground_save::stun, 0, false, clear);
        const bool made_blind = og::roll_ground_save(sighted, og::ground_save::stun, 0, true, dark);
        check(made_blind ==
                  og::roll_ground_save(four_harder, og::ground_save::stun, 0, false, harder),
              "A blind creature's save is the same roll against a number 4 higher");
        lost_to_blindness += made && !made_blind ? 1 : 0;
    }
    check(lost_to_blindness > 20 && lost_to_blindness < 60,
          "Four rolls in twenty are made with sight and failed without");
}

void a_timed_effect_runs_out_and_an_untimed_one_stays()
{
    // fxengine.pas, the effects' minutes counted down; 0 minutes is untimed.
    using namespace og::ground_effect;
    std::vector<og::GroundEffect> effects{{stunned, 3, 0}, {immune_to_laser, 0, 0}, {blind, 5, 0}};
    og::age_ground_effects(effects);
    og::age_ground_effects(effects);
    check(effects.size() == 3 && effects[0].minutes == 1 && effects[2].minutes == 3,
          "Two minutes on, a 3-minute stun has a minute left");
    og::age_ground_effects(effects);
    check(effects.size() == 2 && effects[0].code == immune_to_laser && effects[0].minutes == 0 &&
              effects[1].code == blind && effects[1].minutes == 2,
          "The third minute ends it; the untimed effect and the longer one stay");
    og::age_ground_effects(effects, 60);
    check(effects.size() == 1 && effects[0].code == immune_to_laser,
          "An hour ends every timed effect and no untimed one");
}

void the_campaign_clock_runs_effects_out(GoldBoxGame game)
{
    // Outside a fight the campaign's minutes age a member's effects (gametime.pas).
    og::Content content;
    content.game = game;
    const auto module = og::rules_module(std::move(content));
    og::GroundRecord member{made_fighter(), {}, ground_types()};
    const auto sheet =
        og::buck_rogers_sheet(og::buck_rogers_draft(member), member, module->identity());
    member.effects = {{og::ground_effect::blind, 3, 0}, {og::ground_effect::block_stun, 0, 0}};
    opengold::rules::VitalState state{member.creature.hit_points, false,
                                      og::encode_ground_record(member)};
    module->pass_time(state, sheet, 100, 102);
    auto later = og::buck_rogers_record_of(state.resources);
    check(later && later->effects.size() == 2 && later->effects[0].minutes == 1,
          "Two minutes of travel leave a 3-minute blindness one minute");
    module->pass_time(state, sheet, 102, 103);
    later = og::buck_rogers_record_of(state.resources);
    check(later && later->effects.size() == 1 &&
              later->effects[0].code == og::ground_effect::block_stun,
          "The third minute ends it and leaves the untimed effect");
}

// The fight (ground_combat.cpp).

// A creature of 200 Hit Points, which no attack of a test puts down.
br::Creature sturdy(br::Creature creature)
{
    creature.hit_points = creature.hit_point_maximum = 200;
    return creature;
}

void a_sonic_stunner_stuns_and_does_no_damage()
{
    // cbtacts.pas RollAttacks: 1d4 + 4 rounds, saving throw 0 cancels; a
    // creature proof against stun weapons is unaffected (EffBlockStunWeapons).
    int fail = 0, save = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        for (const bool proof : {false, true})
        {
            for (const auto needed : {fails_the_save, makes_the_save})
            {
                std::vector<og::GroundEffect> effects;
                if (proof)
                {
                    effects.push_back({og::ground_effect::block_stun, 0, 0});
                }
                auto fight = ground_fight(
                    trial, {fighter(1, Side::party, {2, 3}, sure_shot(),
                                    {readied(item::sonic_stunner, 10)}),
                            fighter(2, Side::opposition, {5, 3},
                                    trooper_saving(og::ground_save::stun, needed), {}, effects)});
                auto &session = *fight.session;
                check(to_turn_of(session, 1), "The stunner's owner gets a turn");
                const auto round = session.snapshot().round;
                order(session, "ranged", 2);
                check(hit_points_of(session, 2) == 20, "A Sonic Stunner does no damage");
                const auto stun = effect_on(session, 2, og::ground_effect::stunned);
                check(!proof || !stun, "A creature proof against stun weapons is never stunned");
                if (!stun)
                {
                    continue;
                }
                ++(needed == fails_the_save ? fail : save);
                const int rounds = rounds_given(session, *stun, round);
                check(rounds >= 5 && rounds <= 8, "It stuns for 1d4 + 4 rounds");
                check(first_round_back(session, 2) == round + static_cast<unsigned>(rounds),
                      "The stunned creature loses its turn in each of those rounds and no more");
                check(!effect_on(session, 2, og::ground_effect::stunned), "The stun is over");
            }
        }
    }
    check(nearly_always(fail), "Its hit stuns a creature that fails its saving throw");
    check(hardly_ever(save), "A made saving throw leaves the creature unaffected");
}

// BUCK throws a grenade three squares, at (5, 3), among these creatures, in
// the first round.
GroundFight grenade_among(std::uint64_t trial, std::uint8_t grenade, int kind,
                          std::vector<Participant> victims)
{
    victims.push_back(fighter(1, Side::party, {2, 3}, sure_shot(), {readied(grenade, 1, kind)}));
    auto fight = ground_fight(trial, std::move(victims));
    to_turn_in_round(*fight.session, 1, 1);
    order_at(*fight.session, "launch", {5, 3});
    return fight;
}

void a_stun_grenade_stuns_everyone_near_who_fails_the_save()
{
    // cbtacts.pas CombatLaunchProjectile, kind 12: 1d4 + 2 rounds, rolled
    // once, for each creature within a square that fails saving throw 0.
    using og::ground_effect::stunned;
    const auto failing = trooper_saving(og::ground_save::stun, fails_the_save);
    const auto saving = trooper_saving(og::ground_save::stun, makes_the_save);
    int fail = 0, neighbor = 0, save = 0;
    std::set<int> rounds;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto fight = grenade_among(trial, item::stun_grenade, projectile::stun,
                                   {fighter(2, Side::opposition, {5, 3}, failing),
                                    fighter(3, Side::opposition, {6, 4}, failing),
                                    fighter(4, Side::opposition, {6, 3}, saving),
                                    fighter(5, Side::opposition, {5, 2}, failing, {},
                                            {{og::ground_effect::block_stun, 0, 0}}),
                                    fighter(6, Side::opposition, {8, 3}, failing)});
        const auto &session = *fight.session;
        for (EntityId id = 1; id <= 6; ++id)
        {
            check(hit_points_of(session, id) == 20, "A stun grenade does no damage");
        }
        const auto stun = effect_on(session, 2, stunned), beside = effect_on(session, 3, stunned);
        fail += stun ? 1 : 0;
        neighbor += beside ? 1 : 0;
        save += effect_on(session, 4, stunned) ? 1 : 0;
        check(!effect_on(session, 5, stunned), "One proof against stun weapons is unaffected");
        check(!effect_on(session, 6, stunned), "One three squares away is out of its reach");
        if (stun && beside)
        {
            check(stun->minutes == beside->minutes, "The rounds are rolled once for the blast");
            rounds.insert(rounds_given(session, *stun, 1));
        }
    }
    check(nearly_always(fail) && nearly_always(neighbor),
          "The grenade stuns those who fail the save");
    check(hardly_ever(save), "A made saving throw cancels the stun");
    check(rounds == std::set<int>{3, 4, 5, 6}, "It stuns for 1d4 + 2 rounds");
}

void a_dazzle_grenade_blinds_and_hurts_all_but_the_goggled()
{
    // CombatLaunchProjectile, kind 5: 1d3 damage and 1d6 + 1 rounds blind;
    // goggles count as a made saving throw 3, which cancels both. A creature
    // proof against dazzle grenades still takes the damage (EffBlockDazzleGrenade).
    using og::ground_effect::blind;
    const auto failing = trooper_saving(og::ground_save::dazzle, fails_the_save);
    const auto saving = trooper_saving(og::ground_save::dazzle, makes_the_save);
    int fail = 0, save = 0, proof_hurt = 0;
    std::set<int> rounds, damage;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto fight =
            grenade_among(trial, item::dazzle_grenade, projectile::dazzle,
                          {fighter(2, Side::opposition, {5, 3}, failing),
                           fighter(3, Side::opposition, {6, 3}, saving),
                           fighter(4, Side::opposition, {5, 4}, failing, {readied(item::goggles)}),
                           fighter(5, Side::opposition, {5, 2}, failing, {},
                                   {{og::ground_effect::block_dazzle, 0, 0}}),
                           fighter(6, Side::opposition, {8, 3}, failing)});
        const auto &session = *fight.session;
        const auto dazzled = effect_on(session, 2, blind);
        const int lost = 20 - hit_points_of(session, 2);
        check((lost > 0) == dazzled.has_value(), "The blindness and the damage come together");
        if (dazzled)
        {
            ++fail;
            rounds.insert(rounds_given(session, *dazzled, 1));
            damage.insert(lost);
        }
        const bool other = effect_on(session, 3, blind).has_value();
        save += other ? 1 : 0;
        check(other == (hit_points_of(session, 3) < 20), "A made save cancels both");
        for (const EntityId spared : {4U, 6U})
        {
            check(!effect_on(session, spared, blind) && hit_points_of(session, spared) == 20,
                  "Goggles, and three squares, spare a creature the light and the damage");
        }
        check(!effect_on(session, 5, blind), "One proof against dazzle grenades is never blinded");
        proof_hurt += hit_points_of(session, 5) < 20 ? 1 : 0;
    }
    check(nearly_always(fail), "The grenade blinds a creature that fails its saving throw");
    check(hardly_ever(save), "One that makes it is unaffected");
    check(nearly_always(proof_hurt), "One proof against the light still takes the damage");
    check(damage == std::set<int>{1, 2, 3}, "It does 1d3 damage");
    check(*rounds.begin() >= 2 && *rounds.rbegin() <= 7 && rounds.size() >= 4,
          "It blinds for 1d6 + 1 rounds");
}

// The Hit Points a creature loses to one round of blows from another.
int lost_to_blows(std::uint64_t trial, const br::Creature &attacker,
                  std::vector<og::GroundEffect> attacker_effects, const br::Creature &target,
                  std::vector<og::GroundEffect> target_effects)
{
    auto fight = ground_fight(
        trial, {fighter(1, Side::party, {4, 3}, attacker, {}, std::move(attacker_effects)),
                fighter(2, Side::opposition, {5, 3}, target, {}, std::move(target_effects))});
    check(to_turn_of(*fight.session, 1), "The attacker gets a turn");
    order(*fight.session, "melee", 2);
    return 20 - hit_points_of(*fight.session, 2);
}

void blindness_costs_four_to_hit_and_four_armor_class()
{
    // effhndlr.pas EffBlind: 4 from the attack roll and both Armor Classes.
    const std::vector<og::GroundEffect> blind{{og::ground_effect::blind, 0, 0}};
    const auto sighted = made_fighter();
    auto clumsy = sighted;
    clumsy.base_combat = static_cast<std::uint8_t>(sighted.base_combat - 4);
    auto exposed = sighted;
    exposed.base_armor_class -= 4;
    int plain = 0, blind_attacker = 0, blind_target = 0;
    for (std::uint64_t trial = 1; trial <= 100; ++trial)
    {
        const int by_blind = lost_to_blows(trial, sighted, blind, sighted, {});
        const int on_blind = lost_to_blows(trial, sighted, {}, sighted, blind);
        check(by_blind == lost_to_blows(trial, clumsy, {}, sighted, {}),
              "A blind attacker strikes as one with 4 less combat value");
        check(on_blind == lost_to_blows(trial, sighted, {}, exposed, {}),
              "A blind creature is struck as one with 4 less Armor Class");
        plain += lost_to_blows(trial, sighted, {}, sighted, {}) > 0 ? 1 : 0;
        blind_attacker += by_blind > 0 ? 1 : 0;
        blind_target += on_blind > 0 ? 1 : 0;
    }
    check(blind_attacker < plain && blind_target > plain,
          "Blindness costs the attacker hits and the defender blows");

    const auto armor_class = [&sighted](std::vector<og::GroundEffect> effects)
    {
        auto fight =
            ground_fight(1, {fighter(1, Side::party, {4, 3}, sighted, {}, std::move(effects)),
                             fighter(2, Side::opposition, {9, 3}, sighted)});
        return record_of(*fight.session, 1).creature.armor_class;
    };
    const auto seeing = armor_class({}), unseeing = armor_class(blind);
    check(unseeing[0] == seeing[0] - 4 && unseeing[1] == seeing[1] - 4,
          "Its Armor Class is 4 less from the front and from behind");
}

// BUCK gasses the squares around (5, 3), and RAM TROOPER 2, at (7, 3) beside
// the cloud, waits for its turn this many rounds after.
GroundFight beside_a_gas_cloud(std::uint64_t trial, unsigned rounds_later,
                               std::vector<br::Item> items, std::vector<og::GroundEffect> effects,
                               std::uint8_t needed, bool zero_gravity = false)
{
    auto fight = ground_fight(
        trial,
        {fighter(1, Side::party, {2, 3}, sure_shot(),
                 {readied(item::gas_grenade, 1, projectile::gas)}),
         fighter(2, Side::opposition, {7, 3}, trooper_saving(og::ground_save::gas, needed),
                 std::move(items), std::move(effects))},
        {.zero_gravity = zero_gravity});
    auto &session = *fight.session;
    check(to_turn_of(session, 1), "BUCK gets a turn");
    const auto thrown = session.snapshot().round;
    order_at(session, "launch", {5, 3});
    check(!effect_on(session, 2, og::ground_effect::helpless), "The cloud stops short of it");
    if (rounds_later == 0)
    {
        check(to_turn_of(session, 2), "The trooper gets a turn");
    }
    else
    {
        to_turn_in_round(session, 2, thrown + rounds_later);
    }
    return fight;
}

void walking_into_gas_leaves_a_creature_helpless()
{
    // fxengine.pas ConsiderTerrainEffects: saving throw 1 or helpless for
    // 1d6 + 1 rounds, which ends its turn; a breathing mask, and proof
    // against helplessness, spare it.
    using og::ground_effect::helpless;
    int fail = 0, save = 0;
    std::set<int> rounds;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto gassed = beside_a_gas_cloud(trial, 0, {}, {}, fails_the_save);
        auto &session = *gassed.session;
        const auto round = session.snapshot().round;
        order_at(session, "move", {6, 3});
        if (const auto effect = effect_on(session, 2, helpless))
        {
            ++fail;
            const int given = rounds_given(session, *effect, round);
            rounds.insert(given);
            check(session.snapshot().actor != 2, "Its turn ends in the gas");
            check(first_round_back(session, 2) == round + static_cast<unsigned>(given),
                  "The helpless creature loses its turn in each of its rounds and no more");
        }

        auto lucky = beside_a_gas_cloud(trial, 0, {}, {}, makes_the_save);
        order_at(*lucky.session, "move", {6, 3});
        save += effect_on(*lucky.session, 2, helpless) ? 1 : 0;

        for (const bool masked : {true, false})
        {
            std::vector<br::Item> worn;
            std::vector<og::GroundEffect> carried;
            if (masked)
            {
                worn.push_back(readied(item::breathing_mask));
            }
            else
            {
                carried.push_back({og::ground_effect::block_helpless, 0, 0});
            }
            auto spared = beside_a_gas_cloud(trial, 0, worn, carried, fails_the_save);
            order_at(*spared.session, "move", {6, 3});
            check(!effect_on(*spared.session, 2, helpless) &&
                      spared.session->snapshot().actor == 2 && offered(*spared.session, "move"),
                  "A masked creature, and one proof against helplessness, walk on through gas");
        }
    }
    check(nearly_always(fail), "Gas overcomes a creature that fails its saving throw");
    check(hardly_ever(save), "One that makes it is unaffected");
    check(*rounds.begin() >= 2 && *rounds.rbegin() <= 7 && rounds.size() >= 4,
          "It is helpless for 1d6 + 1 rounds");
}

void proof_against_helplessness_holds_in_the_grenades_blast()
{
    // effhndlr.pas EffBlockHelpless.
    using og::ground_effect::helpless;
    const auto failing = trooper_saving(og::ground_save::gas, fails_the_save);
    int neighbor = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto fight = grenade_among(trial, item::gas_grenade, projectile::gas,
                                   {fighter(2, Side::opposition, {5, 3}, failing, {},
                                            {{og::ground_effect::block_helpless, 0, 0}}),
                                    fighter(3, Side::opposition, {6, 3}, failing)});
        check(!effect_on(*fight.session, 2, helpless), "Its holder is not overcome by the gas");
        neighbor += effect_on(*fight.session, 3, helpless) ? 1 : 0;
    }
    check(nearly_always(neighbor), "The creature beside it is");
}

void a_gas_cloud_lasts_four_rounds_or_one_in_zero_gravity()
{
    // CombatLaunchProjectile's countdown, 4 or 1, and fxengine.pas
    // CountDownAreaEffects.
    struct Walk
    {
        bool zero_gravity;
        unsigned rounds_later;
        bool gas;
    };

    static constexpr std::array<Walk, 4> walks{
        {{false, 1, true}, {false, 3, true}, {false, 4, false}, {true, 1, false}}};
    for (const auto &walk : walks)
    {
        int gassed = 0;
        for (std::uint64_t trial = 1; trial <= trials; ++trial)
        {
            auto fight = beside_a_gas_cloud(trial, walk.rounds_later, {}, {}, fails_the_save,
                                            walk.zero_gravity);
            order_at(*fight.session, "move", {6, 3});
            gassed += effect_on(*fight.session, 2, og::ground_effect::helpless) ? 1 : 0;
        }
        check(walk.gas ? nearly_always(gassed) : gassed == 0,
              std::string(walk.zero_gravity ? "In zero gravity" : "With gravity") + ", " +
                  std::to_string(walk.rounds_later) + " rounds after the grenade, the gas is " +
                  (walk.gas ? "still there" : "gone"));
    }
}

void a_cloud_stops_the_shots_it_is_made_for()
{
    // cbtacts.pas CalcWeaponDamage: chaff on the line stops a rocket and
    // aerosol mist a laser beam; neither stops the other. The mist is thrown
    // as a chaff grenade that fires projectile 9.
    struct Shot
    {
        int cloud;
        std::uint8_t weapon;
        bool stopped;
    };

    static constexpr std::array<Shot, 4> shots{{{projectile::chaff, item::rocket_pistol, true},
                                                {projectile::chaff, item::laser_pistol, false},
                                                {projectile::mist, item::laser_pistol, true},
                                                {projectile::mist, item::rocket_pistol, false}}};
    for (const auto &shot : shots)
    {
        int hurt = 0, hits_for_nothing = 0;
        for (std::uint64_t trial = 1; trial <= trials; ++trial)
        {
            auto fight = ground_fight(
                trial, {fighter(1, Side::party, {1, 3}, sure_shot(),
                                {readied(item::chaff_grenade, 1, shot.cloud)}),
                        fighter(3, Side::party, {1, 4}, sure_shot(), {readied(shot.weapon, 40)}),
                        fighter(2, Side::opposition, {9, 4}, sturdy(made_fighter()))});
            auto &session = *fight.session;
            check(to_turn_of(session, 1), "BUCK gets a turn");
            order_at(session, "launch", {4, 3});
            check(to_turn_of(session, 3), "The shooter gets a turn");
            order(session, "ranged", 2);
            hurt += hit_points_of(session, 2) < 200 ? 1 : 0;
            hits_for_nothing +=
                lines_beginning(session, "TEAMMATE 3 hits RAM TROOPER 2 for 0.") > 0 ? 1 : 0;
        }
        check(shot.stopped ? hurt == 0 && nearly_always(hits_for_nothing) : nearly_always(hurt),
              "Projectile " + std::to_string(shot.cloud) + "'s cloud and weapon type " +
                  std::to_string(shot.weapon));
    }
}

void a_launched_missile_bursts_at_a_chaff_cloud()
{
    // CombatLaunchProjectile with stopsAtChaff: the missile goes off on the
    // first square of chaff on its way, five squares short of its mark here.
    for (const bool chaff : {true, false})
    {
        int near_cloud = 0, at_mark = 0, lines = 0;
        for (std::uint64_t trial = 1; trial <= trials; ++trial)
        {
            auto fight = ground_fight(
                trial, {fighter(1, Side::party, {0, 3}, sure_shot(),
                                {readied(item::rocket_launcher, 1, projectile::rocket)}),
                        fighter(4, Side::party, {6, 6}, sure_shot(),
                                {readied(item::chaff_grenade, 1, projectile::chaff)}),
                        fighter(2, Side::opposition, {4, 3}, sturdy(made_fighter())),
                        fighter(3, Side::opposition, {10, 3}, sturdy(made_fighter()))});
            auto &session = *fight.session;
            if (chaff)
            {
                check(to_turn_of(session, 4), "The teammate gets a turn");
                order_at(session, "launch", {6, 3});
            }
            check(to_turn_of(session, 1), "BUCK gets a turn");
            order_at(session, "launch", {10, 3});
            near_cloud += hit_points_of(session, 2) < 200 ? 1 : 0;
            at_mark += hit_points_of(session, 3) < 200 ? 1 : 0;
            lines += lines_beginning(session, "It hits chaff.");
        }
        const int all = static_cast<int>(trials);
        check(near_cloud == (chaff ? all : 0) && at_mark == (chaff ? 0 : all) &&
                  lines == (chaff ? all : 0),
              chaff ? "The rocket bursts at the chaff, on the creature beside it"
                    : "Without chaff the rocket bursts at its mark");
    }
}

void a_failed_jetpack_flight_lurches_and_ends_the_turn()
{
    // cbtacts.pas CombatUseJetpack: eleven steps of up to two squares, which
    // never leave a field this large.
    static constexpr Cell start{24, 24};
    static constexpr Cell trooper{25, 24};
    auto novice = sturdy(made_fighter());
    og::level_of(novice.skills, Skill::use_jetpack) = 0;
    int moved = 0, guarded = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto fight = ground_fight(
            trial,
            {fighter(1, Side::party, start, novice, {readied(item::jetpack)}),
             fighter(2, Side::opposition, trooper, sure_shot(), {readied(item::laser_pistol, 9)})},
            {.width = 49, .height = 49, .outdoors = true});
        auto &session = *fight.session;
        check(to_turn_of(session, 2), "The trooper gets a turn");
        order(session, "guard");
        const bool still_guarding = session.snapshot().actor == 1;
        check(to_turn_of(session, 1), "BUCK gets a turn");
        order(session, "jetpack");
        const auto landing = view_of(session.snapshot(), 1).cell;
        check(std::abs(landing.x - start.x) <= 22 && std::abs(landing.y - start.y) <= 22 &&
                  landing != trooper,
              "It comes down on a free square within eleven steps");
        moved += landing != start ? 1 : 0;
        check(lines_beginning(session, "BUCK fails at use jetpack.") == 1 &&
                  !offered(session, "land"),
              "It never takes flight");
        if (still_guarding)
        {
            ++guarded;
            check(lines_beginning(session, "RAM TROOPER 2 strikes from guard.") == 1,
                  "A guard strikes as it comes down");
        }
        check(session.snapshot().actor != 1 || session.snapshot().round > 1, "Its turn is over");
    }
    check(nearly_always(moved), "The lurch leaves it somewhere else");
    check(guarded > 0, "In some trials the trooper is on guard as it lurches");
}

void a_failed_flight_near_the_edge_comes_down()
{
    // cbtacts.pas CombatUseJetpack: a lurch off the field is rolled again from
    // the last square on it. Rolled from the square off it, the walk may never
    // come back, and the fight hangs.
    auto novice = sturdy(made_fighter());
    og::level_of(novice.skills, Skill::use_jetpack) = 0;
    for (const Cell start : {Cell{0, 0}, Cell{1, 1}, Cell{11, 7}, Cell{5, 3}})
    {
        for (std::uint64_t trial = 1; trial <= trials; ++trial)
        {
            auto fight =
                ground_fight(trial,
                             {fighter(1, Side::party, start, novice, {readied(item::jetpack)}),
                              fighter(2, Side::opposition, {10, 6}, made_fighter())},
                             {.outdoors = true});
            check(to_turn_of(*fight.session, 1), "BUCK gets a turn");
            order(*fight.session, "jetpack");
            const auto landing = view_of(fight.session->snapshot(), 1).cell;
            check(landing.x >= 0 && landing.x < 12 && landing.y >= 0 && landing.y < 8 &&
                      landing != Cell{10, 6},
                  "It comes down on a free square of the field");
        }
    }
}

void a_flight_is_the_rounds_only_move()
{
    // combat.pas CombatMenu: no Sprint and no second flight for one that has
    // used its jetpack this round (StUsedJetpack), and no movement left.
    auto flier = made_fighter();
    og::level_of(flier.skills, Skill::use_jetpack) = 100;
    auto fight = ground_fight(3,
                              {fighter(1, Side::party, {2, 2}, flier, {readied(item::jetpack)}),
                               fighter(2, Side::opposition, {10, 6}, made_fighter())},
                              {.outdoors = true});
    auto &session = *fight.session;
    check(to_turn_of(session, 1) && offered(session, "sprint"), "BUCK may sprint before he flies");
    const auto round = session.snapshot().round;
    order(session, "jetpack");
    order_at(session, "land", {9, 6});
    check(status_in_fight(session, 1) == BuckRogersStatus::used_jetpack, "His flight is noted");
    check(!offered(session, "jetpack") && !offered(session, "sprint") && !offered(session, "move"),
          "He neither flies again, sprints nor walks this round");
    check(offered(session, "melee", 2).has_value(), "He may still strike");
    to_turn_in_round(session, 1, round + 1);
    check(status_in_fight(session, 1) == BuckRogersStatus::okay && offered(session, "jetpack") &&
              offered(session, "sprint"),
          "The next round he may do either again");
}

void a_helpless_creature_is_always_hit_and_never_acts()
{
    // RollAttacks: IsHelpless stands for a hit; EffHelpless at TURN_START.
    auto clumsy = made_fighter();
    clumsy.base_combat = 0;
    auto armored = sturdy(made_fighter());
    armored.base_armor_class = 70;
    int upright_hit = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        for (const bool helpless : {true, false})
        {
            std::vector<og::GroundEffect> effects;
            if (helpless)
            {
                effects.push_back({og::ground_effect::helpless, 0, 0});
            }
            auto fight =
                ground_fight(trial, {fighter(1, Side::party, {4, 3}, clumsy),
                                     fighter(2, Side::opposition, {5, 3}, armored, {}, effects)});
            auto &session = *fight.session;
            check(to_turn_of(session, 1), "BUCK gets a turn");
            order(session, "melee", 2);
            const bool hit = hit_points_of(session, 2) < 200;
            check(!helpless || hit, "A blow that would miss lands on a helpless creature");
            upright_hit += !helpless && hit ? 1 : 0;
            check(rounds_it_acts(session, 2, 4).empty() == helpless,
                  "The helpless creature has no turn; the other has");
        }
    }
    check(hardly_ever(upright_hit), "The same blow misses anyone else but on a natural 20");
}

void going_down_ends_the_effects_that_disable()
{
    // fxengine.pas RemoveIncapacitatingEffects (gdconsts.pas
    // incapacitatingEffects): scared, helpless, stunned and dizzy.
    using namespace og::ground_effect;
    auto frail = made_fighter();
    frail.hit_points = 1;
    auto fight = ground_fight(5, {fighter(1, Side::party, {4, 3}, sure_shot()),
                                  fighter(2, Side::opposition, {5, 3}, frail, {},
                                          {{scared, 10, 12},
                                           {helpless, 0, 0},
                                           {stunned, 9, 0},
                                           {dizzy, 0, 0},
                                           {blind, 0, 0},
                                           {block_stun, 0, 0}}),
                                  fighter(3, Side::opposition, {10, 6}, made_fighter())});
    auto &session = *fight.session;
    check(to_turn_of(session, 1), "BUCK gets a turn");
    order(session, "melee", 2);
    check(hit_points_of(session, 2) == 0 && fight_goes_on(session), "The trooper goes down");
    check(effect_codes(session, 2) == std::vector<int>{blind, block_stun},
          "Down, it is no longer scared, helpless, stunned or dizzy; the rest stay");
}

void intimidation_costs_each_enemy_beside_it_a_turn()
{
    // cbtacts.pas IntimidateTarget and effhndlr.pas EffScared.
    const auto failing = trooper_saving(og::ground_save::stun, fails_the_save);
    const auto saving = trooper_saving(og::ground_save::stun, makes_the_save);
    int fail = 0, save = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto menacing = made_fighter();
        og::level_of(menacing.skills, Skill::intimidate) = 100;
        auto fight = ground_fight(trial, {fighter(1, Side::party, {5, 3}, menacing),
                                          fighter(2, Side::opposition, {6, 3}, failing),
                                          fighter(3, Side::opposition, {4, 3}, saving),
                                          fighter(4, Side::opposition, {5, 4}, failing, {},
                                                  {{og::ground_effect::block_scared, 0, 0}}),
                                          fighter(5, Side::opposition, {5, 2}, failing, {},
                                                  {{og::ground_effect::helpless, 0, 0}}),
                                          fighter(6, Side::opposition, {7, 3}, failing)});
        auto &session = *fight.session;
        check(to_turn_of(session, 1), "BUCK gets a turn");
        const auto round = session.snapshot().round;
        order(session, "intimidate");
        check(lines_beginning(session, "BUCK looks real menacing.") == 1, "A sure skill succeeds");
        // One line as it is given the fear and one as the fear costs it a turn.
        const auto rounds = rounds_it_acts(session, 2, round + 3);
        const int scared = lines_beginning(session, "RAM TROOPER 2 is intimidated.");
        if (scared > 0)
        {
            ++fail;
            check(scared == 2 && rounds.contains(round + 2) && rounds.contains(round + 3) &&
                      !effect_on(session, 2, og::ground_effect::scared),
                  "It loses one turn, and is then over its fear");
        }
        save += lines_beginning(session, "RAM TROOPER 3 is intimidated.") > 0 ? 1 : 0;
        check(lines_beginning(session, "RAM TROOPER 4 is unaffected.") == 1 &&
                  lines_beginning(session, "RAM TROOPER 4 is intimidated.") == 0,
              "One proof against fear is unaffected");
        for (const std::string name : {"RAM TROOPER 5", "RAM TROOPER 6"})
        {
            check(lines_beginning(session, name + " is unaffected.") == 0 &&
                      lines_beginning(session, name + " is intimidated.") == 0,
                  "A helpless enemy, and one two squares away, are left alone");
        }
    }
    check(nearly_always(fail), "It scares an enemy that fails its saving throw");
    check(hardly_ever(save), "One that makes it is unaffected");
}

void a_failed_intimidation_scares_no_one()
{
    // IntimidateTarget: without the skill check there is no saving throw.
    auto meek = made_fighter();
    meek.abilities.fill(0);
    og::level_of(meek.skills, Skill::intimidate) = 1;
    int failed = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto fight =
            ground_fight(trial, {fighter(1, Side::party, {5, 3}, meek),
                                 fighter(2, Side::opposition, {6, 3},
                                         trooper_saving(og::ground_save::stun, fails_the_save))});
        auto &session = *fight.session;
        check(to_turn_of(session, 1), "BUCK gets a turn");
        order(session, "intimidate");
        if (lines_beginning(session, "BUCK fails to intimidate.") == 1)
        {
            ++failed;
            check(lines_beginning(session, "RAM TROOPER 2 is") == 0, "The trooper is not scared");
        }
    }
    check(nearly_always(failed), "A skill of 1 nearly always fails");
}

void a_blast_never_takes_an_unkillable_creature_below_zero()
{
    // fxengine.pas InflictNonWeaponDamage, EffUnkillable. Only the first such
    // creature leaps clear, so the one in the way is another.
    const std::vector<og::GroundEffect> unkillable{{og::ground_effect::unkillable, 0, 0}};
    auto frail = trooper_saving(og::ground_save::blast, fails_the_save);
    frail.hit_points = 3;
    int fell = 0, worse = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto fight =
            ground_fight(trial, {fighter(1, Side::party, {0, 3}, sure_shot(),
                                         {readied(item::rocket_launcher, 1, projectile::rocket)}),
                                 fighter(4, Side::party, {0, 6}, made_fighter(), {}, unkillable),
                                 fighter(2, Side::opposition, {8, 3}, frail, {}, unkillable),
                                 fighter(3, Side::opposition, {9, 3}, frail),
                                 fighter(5, Side::opposition, {2, 0}, made_fighter())});
        auto &session = *fight.session;
        check(to_turn_of(session, 1), "BUCK gets a turn");
        order_at(session, "launch", {8, 3});
        const auto status = status_in_fight(session, 2);
        check(status == BuckRogersStatus::okay || status == BuckRogersStatus::unconscious,
              "The blast takes an unkillable creature's Hit Points and no more: unconscious");
        fell += status == BuckRogersStatus::unconscious ? 1 : 0;
        const auto other = status_in_fight(session, 3);
        worse += other == BuckRogersStatus::dying || other == BuckRogersStatus::comatose ||
                         other == BuckRogersStatus::dead
                     ? 1
                     : 0;
    }
    check(nearly_always(fell), "The rocket does take it down");
    check(nearly_always(worse), "It leaves the creature beside it dying or worse");
}

void proof_against_plasma_stops_the_plasma_throwers_blast()
{
    // InflictNonWeaponDamage, EffImmuneToHeatAndPlasma: plasma, not rockets.
    const std::vector<og::GroundEffect> proof{{og::ground_effect::immune_to_heat_and_plasma, 0, 0}};
    for (const bool plasma : {true, false})
    {
        for (std::uint64_t trial = 1; trial <= trials; ++trial)
        {
            auto fight = ground_fight(
                trial, {fighter(1, Side::party, {0, 3}, sure_shot(),
                                {plasma ? readied(item::plasma_thrower, 1, projectile::plasma)
                                        : readied(item::rocket_launcher, 1, projectile::rocket)}),
                        fighter(2, Side::opposition, {8, 3}, sturdy(made_fighter()), {}, proof),
                        fighter(3, Side::opposition, {9, 3}, sturdy(made_fighter()))});
            auto &session = *fight.session;
            check(to_turn_of(session, 1), "BUCK gets a turn");
            order_at(session, "launch", {8, 3});
            check(hit_points_of(session, 3) < 200, "The blast burns the creature beside it");
            check((hit_points_of(session, 2) == 200) == plasma,
                  "The proof creature takes nothing from plasma and is hurt by a rocket");
        }
    }
}

void weapon_immunities_hold_in_a_fight()
{
    // CalcWeaponDamage, EffImmuneToRocket and EffImmuneToMicrowave.
    struct Immunity
    {
        std::uint8_t weapon;
        int effect;
    };

    static constexpr std::array<Immunity, 2> immunities{
        {{item::rocket_pistol, og::ground_effect::immune_to_rocket},
         {item::microwave_gun, og::ground_effect::immune_to_microwave}}};
    for (const auto &immunity : immunities)
    {
        int hurt = 0;
        for (std::uint64_t trial = 1; trial <= trials; ++trial)
        {
            for (const bool immune : {true, false})
            {
                std::vector<og::GroundEffect> effects;
                if (immune)
                {
                    effects.push_back({immunity.effect, 0, 0});
                }
                auto fight = ground_fight(
                    trial,
                    {fighter(1, Side::party, {1, 3}, sure_shot(), {readied(immunity.weapon, 40)}),
                     fighter(2, Side::opposition, {4, 3}, sturdy(made_fighter()), {}, effects)});
                auto &session = *fight.session;
                check(to_turn_of(session, 1), "BUCK gets a turn");
                order(session, "ranged", 2);
                check(!immune || hit_points_of(session, 2) == 200,
                      "The immune creature takes nothing from the weapon");
                hurt += !immune && hit_points_of(session, 2) < 200 ? 1 : 0;
            }
        }
        check(nearly_always(hurt), "The weapon hurts anyone else");
    }
}

// A creature whose sure blows carry a poison: one a round from its second
// attack slot, as the poisonous creatures', for this many sides of damage, or
// one from its first slot.
br::Creature poisonous(bool second_slot, std::uint8_t damage_sides = 4)
{
    auto made = sure_shot();
    made.unarmed_attacks_doubled = static_cast<std::uint8_t>(second_slot ? 0 : 2);
    made.attacks_doubled = static_cast<std::uint8_t>(second_slot ? 2 : 0);
    made.unarmed_dice_count = {1, static_cast<std::uint8_t>(damage_sides > 0 ? 1 : 0)};
    made.unarmed_dice_sides = {4, damage_sides};
    return made;
}

// A creature the poison's owner has struck, with saving throw 1 at a number;
// a bystander keeps the fight going when it goes down.
GroundFight poisoned_by(std::uint64_t trial, const br::Creature &owner, og::GroundEffect poison,
                        std::uint8_t needed)
{
    auto fight = ground_fight(trial, {fighter(1, Side::party, {5, 3},
                                              sturdy(trooper_saving(og::ground_save::gas, needed))),
                                      fighter(3, Side::party, {0, 7}, made_fighter()),
                                      fighter(2, Side::opposition, {6, 3}, owner, {}, {poison})});
    check(to_turn_of(*fight.session, 2), "The poisonous creature gets a turn");
    order(*fight.session, "melee", 1);
    return fight;
}

[[nodiscard]] bool is_poisoned(const CombatSession &session, int poison)
{
    return poison == og::ground_effect::dizzying_poison
               ? effect_on(session, 1, og::ground_effect::dizzy).has_value()
               : status_in_fight(session, 1) == BuckRogersStatus::poisoned;
}

void poison_takes_hold_through_the_second_attack_slot()
{
    // fxengine.pas HIT_PHASE_2; effhndlr.pas EffDizzyingPoison and
    // EffLethalPoison: saving throw 1, after a hit that does damage.
    for (const int code : {og::ground_effect::dizzying_poison, og::ground_effect::lethal_poison})
    {
        int fail = 0, save = 0;
        for (std::uint64_t trial = 1; trial <= trials; ++trial)
        {
            auto bitten = poisoned_by(trial, poisonous(true), {code, 0, 0}, fails_the_save);
            if (is_poisoned(*bitten.session, code))
            {
                ++fail;
                const bool lethal = code == og::ground_effect::lethal_poison;
                check((hit_points_of(*bitten.session, 1) == 0) == lethal,
                      "The lethal poison leaves its victim at 0 Hit Points, the other does not");
                const auto dizzy = effect_on(*bitten.session, 1, og::ground_effect::dizzy);
                check(lethal || dizzy->minutes == 0, "The dizziness has no time limit");
            }
            auto resisted = poisoned_by(trial, poisonous(true), {code, 0, 0}, makes_the_save);
            save += is_poisoned(*resisted.session, code) ? 1 : 0;

            auto first_slot = poisoned_by(trial, poisonous(false), {code, 0, 0}, fails_the_save);
            check(!is_poisoned(*first_slot.session, code), "A first-slot hit does not poison");
            auto harmless = poisoned_by(trial, poisonous(true, 0), {code, 0, 0}, fails_the_save);
            check(!is_poisoned(*harmless.session, code) &&
                      hit_points_of(*harmless.session, 1) == 200,
                  "Nor does a hit that does no damage");
        }
        check(nearly_always(fail), "The poison takes hold on a failed saving throw");
        check(hardly_ever(save), "A made saving throw resists it");
    }
}

void a_poisons_strength_is_the_saves_modifier()
{
    // RollSavingThrow(target, 1, effect^.strength).
    for (const int code : {og::ground_effect::dizzying_poison, og::ground_effect::lethal_poison})
    {
        int spared = 0;
        for (std::uint64_t trial = 1; trial <= 100; ++trial)
        {
            const auto poisoned = [&](int strength, std::uint8_t needed)
            {
                return is_poisoned(
                    *poisoned_by(trial, poisonous(true), {code, 0, strength}, needed).session,
                    code);
            };
            const bool weak = poisoned(5, 15);
            check(weak == poisoned(0, 10), "A strength of 5 adds 5 to the saving throw");
            spared += !weak && poisoned(0, 15) ? 1 : 0;
        }
        check(spared > 10 && spared < 40, "Five rolls in twenty are saved by it");
    }
}

void a_shipped_poisons_strength_worsens_the_save()
{
    // fxengine.pas RollSavingThrow reads the strength as a signed byte: the
    // 255 of every shipped poison is -1.
    for (const int code : {og::ground_effect::dizzying_poison, og::ground_effect::lethal_poison})
    {
        int poisoned = 0;
        for (std::uint64_t trial = 1; trial <= trials; ++trial)
        {
            auto bitten = poisoned_by(trial, poisonous(true), {code, 0, 255}, fails_the_save);
            poisoned += is_poisoned(*bitten.session, code) ? 1 : 0;
        }
        check(nearly_always(poisoned), "A poison of strength 255 takes 1 from the save");
    }
}

// What a creature that strikes adjacent enemies takes from BUCK in a turn the
// computer plays, with his acid save at a number.
int lost_to_the_adjacent_strike(std::uint64_t trial, const br::Creature &striker, Cell from,
                                std::uint8_t needed)
{
    auto fight = ground_fight(
        trial,
        {fighter(1, Side::party, {5, 3}, sturdy(trooper_saving(og::ground_save::acid, needed))),
         fighter(2, Side::opposition, from, striker, {},
                 {{og::ground_effect::strikes_adjacent, 0, 0}})});
    check(to_turn_of(*fight.session, 2), "The striker gets a turn");
    order(*fight.session, "quick");
    return 200 - hit_points_of(*fight.session, 1);
}

void a_monsters_adjacent_strike_costs_eight_or_four_on_a_save()
{
    // effhndlr.pas EffStrikeAdjacent: its target, on the next square, loses 8,
    // or 4 on saving throw 6, before the monster moves and attacks.
    static constexpr Cell beside{6, 3}, apart{9, 3};
    auto unarmed = made_fighter();
    unarmed.unarmed_attacks_doubled = 0;
    int fail = 0, save = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        const int failed = lost_to_the_adjacent_strike(trial, unarmed, beside, fails_the_save);
        const int saved = lost_to_the_adjacent_strike(trial, unarmed, beside, makes_the_save);
        check((failed == 4 || failed == 8) && (saved == 4 || saved == 8), "It strikes once");
        fail += failed == 8 ? 1 : 0;
        save += saved == 4 ? 1 : 0;
        check(lost_to_the_adjacent_strike(trial, unarmed, apart, fails_the_save) == 0,
              "It strikes no one farther away");

        const int with_blow =
            lost_to_the_adjacent_strike(trial, sure_shot(), beside, fails_the_save);
        check(with_blow >= 4 && with_blow <= 11, "Its blow for 1d3 comes besides");
        fail += with_blow > 8 ? 1 : 0;
    }
    check(fail >= 36, "A failed save costs 8, and the monster still attacks");
    check(nearly_always(save), "A made one costs 4");
}

void a_dizzy_fighter_makes_half_its_attacks()
{
    // effhndlr.pas EffDizzy at MOVE_ATTACK_RATE: a needle gun's 4 shots a
    // round become 2.
    for (const bool dizzy : {false, true})
    {
        std::vector<og::GroundEffect> effects;
        if (dizzy)
        {
            effects.push_back({og::ground_effect::dizzy, 0, 0});
        }
        auto fight = ground_fight(
            7,
            {fighter(1, Side::party, {1, 3}, sure_shot(), {readied(item::needle_gun, 40)}, effects),
             fighter(2, Side::opposition, {5, 3}, sturdy(made_fighter()))});
        auto &session = *fight.session;
        check(to_turn_of(session, 1), "BUCK gets a turn");
        order(session, "ranged", 2);
        check(40 - record_of(session, 1).items.at(0).quantity == (dizzy ? 2 : 4),
              "BUCK fires 4 needles a round, or 2 when dizzy");
    }
}

void aid_ends_a_teammates_stun_and_dizziness()
{
    // viewchar.pas TreatPatients: Treat Stun/Paralysis.
    using namespace og::ground_effect;
    int treated_by_novice = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        for (const std::uint8_t skill : {std::uint8_t{100}, std::uint8_t{1}})
        {
            auto medic = made_fighter(Profession::medic);
            medic.abilities.fill(0);
            og::level_of(medic.skills, Skill::treat_stun) = skill;
            auto fight =
                ground_fight(trial, {fighter(1, Side::party, {2, 2}, medic),
                                     fighter(3, Side::party, {2, 3}, made_fighter(), {},
                                             {{stunned, 0, 0}, {dizzy, 0, 0}, {blind, 0, 0}}),
                                     fighter(2, Side::opposition, {10, 6}, made_fighter())});
            auto &session = *fight.session;
            check(to_turn_of(session, 1), "The medic gets a turn");
            order(session, "aid");
            const bool cured = effect_codes(session, 3) == std::vector<int>{blind};
            check(cured || effect_codes(session, 3) == std::vector<int>{stunned, dizzy, blind},
                  "The treatment ends the stun and the dizziness together, and nothing else");
            check(rounds_it_acts(session, 3, 4).empty() != cured,
                  "The teammate acts again only once treated");
            check(skill == 1 || cured, "A sure Treat Stun never fails");
            treated_by_novice += skill == 1 && cured ? 1 : 0;
        }
    }
    check(hardly_ever(treated_by_novice), "A skill of 1 nearly always fails");
}

void a_timed_effect_runs_out_in_a_fight()
{
    // combat.pas EndOfRound: each round takes a minute off.
    auto fight = ground_fight(
        9, {fighter(1, Side::party, {2, 2}, made_fighter()),
            fighter(2, Side::opposition, {10, 6}, made_fighter(), {},
                    {{og::ground_effect::blind, 3, 0}, {og::ground_effect::block_stun, 0, 0}})});
    auto &session = *fight.session;
    for (unsigned round = 1; round <= 3; ++round)
    {
        to_turn_in_round(session, 1, round);
        const auto blind = effect_on(session, 2, og::ground_effect::blind);
        check(blind && blind->minutes == 4 - static_cast<int>(round),
              "A minute goes with each round");
    }
    to_turn_in_round(session, 1, 4);
    check(effect_codes(session, 2) == std::vector<int>{og::ground_effect::block_stun},
          "After three rounds the blindness is over; the untimed effect stays");
}

void the_fights_end_clears_what_the_fight_did()
{
    // combat.pas CombatDoneCleanup. On this seed the dodger acts before BUCK,
    // whose blow is the round's last, so he still dodges as the fight ends.
    using namespace og::ground_effect;
    constexpr std::uint64_t dodger_first = 4;
    auto frail = made_fighter();
    frail.hit_points = 1;
    auto fight = ground_fight(
        dodger_first,
        {fighter(1, Side::party, {4, 3}, sure_shot(), {}, {{blind, 0, 0}, {resists_melee, 0, 0}}),
         fighter(3, Side::party, {0, 0}, made_fighter(), {},
                 {{helpless, 0, 0}, {stunned, 0, 0}, {dizzy, 0, 0}, {blind, 0, 0}}),
         fighter(4, Side::party, {0, 2}, made_fighter()),
         fighter(2, Side::opposition, {5, 3}, frail)});
    auto &session = *fight.session;
    to_turn_in_round(session, 4, 1);
    order(session, "dodge");
    check(status_in_fight(session, 4) == BuckRogersStatus::dodging, "The teammate dodges");
    to_turn_in_round(session, 1, 1);
    order(session, "melee", 2);
    check(session.snapshot().outcome == opengold::rules::Outcome::victory, "The fight is won");
    check(effect_codes(session, 1) == std::vector<int>{resists_melee},
          "BUCK is no longer blind, and keeps what the fight did not give him");
    check(effect_codes(session, 3).empty(),
          "His teammate is no longer helpless, stunned, dizzy or blind");
    check(status_in_fight(session, 4) == BuckRogersStatus::okay, "The dodger is okay");
}

// The treatments after a fight (buck_rogers_upkeep.cpp).

void treat_wounds_heals_by_the_skill_the_medic_has()
{
    // postcbt.pas TreatInjuries: twice 2d8 + 1 for Treat Serious Wounds, tried
    // first, or twice 1d8 for Treat Light Wounds.
    struct Treatment
    {
        std::uint8_t serious_level, light_level;
        Skill used;
        int least, most;
    };

    static constexpr std::array<Treatment, 3> treatments{
        {{100, 0, Skill::treat_serious_wounds, 6, 34},
         {0, 100, Skill::treat_light_wounds, 2, 16},
         {100, 100, Skill::treat_serious_wounds, 6, 34}}};
    for (const auto &treatment : treatments)
    {
        std::set<int> amounts;
        for (std::uint64_t seed = 0; seed < 200; ++seed)
        {
            og::TeamMember medic{made_fighter(Profession::medic)}, patient{made_fighter()};
            og::level_of(medic.character.skills, Skill::treat_serious_wounds) =
                treatment.serious_level;
            og::level_of(medic.character.skills, Skill::treat_light_wounds) = treatment.light_level;
            patient.character.hit_points = 10;
            patient.character.hit_point_maximum = 200;
            std::vector<og::TeamMember> team{medic, patient};
            RandomState random{seed};
            const auto report = og::treat_injuries(team, nullptr, random);
            const int healed = team[1].character.hit_points - 10;
            check(report.lines.size() == 1 && report.lines[0].skill == treatment.used &&
                      report.lines[0].hit_points == healed,
                  "One treatment, by the best skill the medic has, heals the patient");
            check(healed % 2 == 0, "It heals twice its dice");
            amounts.insert(healed);
        }
        check(*amounts.begin() >= treatment.least && *amounts.rbegin() <= treatment.most,
              "Treat Serious Wounds heals 6 to 34 Hit Points, Treat Light Wounds 2 to 16");
        check(*amounts.rbegin() - *amounts.begin() > (treatment.most - treatment.least) / 2,
              "The amount is rolled");
    }
}

// The campaign's scripts (buck_rogers_host.cpp).

using Bytes = std::vector<std::uint8_t>;

// Script commands of literal bytes: each operand is a 0 and its value.
Bytes command(std::uint8_t opcode, std::initializer_list<int> operands)
{
    Bytes bytes{opcode};
    for (const int operand : operands)
    {
        bytes.push_back(0);
        bytes.push_back(static_cast<std::uint8_t>(operand));
    }
    return bytes;
}

// DAMAGE's first operand (eclvm.pas EclDamage): a saving throw rather than a
// number of attacks, the whole team, no save, and damage even on a save.
constexpr int saved_against = 0x80, whole_team = 0x40, no_save = 0x20, hurts_anyway = 0x10;
// Its fifth: the current member rather than one at random.
constexpr int current_member = 0x80;

// `count` dice of one side and a bonus: `count` + `bonus` points exactly.
Bytes damage_command(int attack, int count, int bonus, int target)
{
    return command(0x2E, {attack, count, 1, bonus, target});
}

// LOAD CHARACTER: the member at this place becomes the current one.
Bytes make_current(int place)
{
    return command(0x0A, {place});
}

// A member of 200 Hit Points that makes every saving throw but on a natural 1.
br::Creature team_member(const std::string &name, std::uint8_t saves = makes_the_save)
{
    auto made = sturdy(made_fighter());
    made.name = name;
    made.saves.fill(saves);
    return made;
}

br::Creature downed(br::Creature creature, BuckRogersStatus status)
{
    og::set_status(creature, status);
    creature.hit_points = 0;
    return creature;
}

// A campaign team on which a script of these commands runs, with no game files.
struct ScriptedTeam
{
    std::shared_ptr<opengold::CampaignParty> party;
    std::unique_ptr<opengold::por::RolfTourSession> session;

    ScriptedTeam(std::uint64_t trial, const std::vector<br::Creature> &members,
                 std::initializer_list<Bytes> commands)
    {
        using namespace opengold::por;
        const auto game = game_of(trial);
        og::Content content;
        content.game = game;
        const std::shared_ptr<const opengold::rules::CharacterRules> creation =
            og::character_rules(og::default_aging, game);
        party = std::make_shared<opengold::CampaignParty>(og::rules_module(content), creation);
        for (const auto &member : members)
        {
            const og::GroundRecord record{member, {}, ground_types()};
            const auto id =
                party->add_pc(opengold::Character(*creation, og::buck_rogers_draft(record), {}));
            party->keep_game_record(id, og::encode_ground_record(record));
        }

        // Two bytes the game skips, five entry jumps to 8014h, then the
        // commands and an EXIT. A script's dice always start from the same
        // seed, so each trial first draws a number of its own of RANDOMs into
        // a cell nothing reads.
        Bytes script{0, 0};
        for (int entry = 0; entry < 5; ++entry)
        {
            script.insert(script.end(), {0x01, 0x02, 0x14, 0x80});
        }
        for (std::uint64_t draw = 0; draw < trial; ++draw)
        {
            script.insert(script.end(), {0x08, 0, 99, 1, 0x7F, 0x7F});
        }
        for (const auto &bytes : commands)
        {
            script.insert(script.end(), bytes.begin(), bytes.end());
        }
        script.push_back(0);
        const auto program =
            std::make_shared<EclProgram>(EclProgram::decode(script, "Buck effect fixture", game));
        auto town = std::make_shared<PhlanResources>();
        town->buck_rogers_item_types = ground_types();
        town->opening_script = 1;
        town->programs[1] = program;
        town->script_banks[1] = 1;
        session = std::make_unique<RolfTourSession>(
            GeoMap{}, program, std::array<opengold::Image, 3>{}, 0x8014, WallArtSet{}, town);
        session->campaign_party(party);
        session->advance(0);
        check(session->snapshot().phase != TourPhase::faulted,
              "The script runs: " + session->snapshot().diagnostic);
    }

    [[nodiscard]] br::Creature member(std::size_t place) const
    {
        const auto record =
            og::buck_rogers_record_of(party->game_record(party->state().slots[place]));
        check(record.has_value(), "A team member keeps its record");
        return record->creature;
    }

    // The Hit Points a member of 200 has lost.
    [[nodiscard]] int lost(std::size_t place) const
    {
        return 200 - member(place).hit_points;
    }

    [[nodiscard]] bool says(std::string_view words) const
    {
        return session->snapshot().dialogue.find(words) != std::string::npos;
    }
};

void script_damage_hurts_the_whole_team()
{
    // eclvm.pas EclDamage: one roll for everyone, each with its own saving
    // throw; eclmenu.pas EclInflictDamage: only a member who is okay.
    int failing = 0, saving = 0, resisted_anyway = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        const std::vector team{team_member("Buck", fails_the_save), team_member("Wilma"),
                               downed(team_member("Barney"), BuckRogersStatus::unconscious)};
        const ScriptedTeam saved(trial, team,
                                 {damage_command(saved_against | whole_team, 6, 5, 2)});
        check((saved.lost(0) == 0 || saved.lost(0) == 11) &&
                  (saved.lost(1) == 0 || saved.lost(1) == 11),
              "Each member takes the 6d1 + 5 whole or not at all");
        failing += saved.lost(0) == 11 ? 1 : 0;
        saving += saved.lost(1) == 11 ? 1 : 0;

        const ScriptedTeam unsaved(trial, team,
                                   {damage_command(saved_against | whole_team | no_save, 6, 5, 2)});
        check(unsaved.lost(0) == 11 && unsaved.lost(1) == 11, "Without a save all are hurt");
        check(unsaved.says("BUCK IS HIT FOR 11 POINTS OF DAMAGE.") && !unsaved.says("BARNEY"),
              "The script says who was hit, and leaves the fallen alone");
        check(og::status_of(unsaved.member(2)) == BuckRogersStatus::unconscious,
              "A fallen member is not hurt further");

        const ScriptedTeam anyway(
            trial, team, {damage_command(saved_against | whole_team | hurts_anyway, 6, 5, 2)});
        resisted_anyway += anyway.lost(0) != 11 || anyway.lost(1) != 11 ? 1 : 0;
    }
    check(nearly_always(failing) && hardly_ever(saving), "A made saving throw avoids the damage");
    check(resisted_anyway == 0, "With damage on a save, a save changes nothing");
}

void script_damage_rolls_the_save_it_names()
{
    // EclDamage: the fifth operand's low three bits are the saving throw's
    // category, one less for the current member, for whom 0 allows none; the
    // first's low five bits are added to the roll.
    int own = 0, other = 0, current = 0, previous = 0, helped = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto weak = team_member("Buck");
        weak.saves[3] = fails_the_save;
        const auto lost_to = [trial, &weak](int attack, int target)
        {
            return ScriptedTeam(trial, {weak}, {damage_command(attack, 1, 0, target)}).lost(0);
        };
        own += lost_to(saved_against | whole_team, 3);
        other += lost_to(saved_against | whole_team, 2);
        current += lost_to(saved_against, current_member | 4);
        previous += lost_to(saved_against, current_member | 3);
        check(lost_to(saved_against, current_member) == 1, "Category 0 allows no save");
        // 21 less 15: a roll of 6 saves, as against a number of 6.
        weak.saves[2] = 6;
        const int plain = lost_to(saved_against | whole_team, 2);
        check(lost_to(saved_against | whole_team | 15, 3) == plain,
              "The modifier is added to the saving throw");
        helped += plain;
    }
    check(nearly_always(own) && hardly_ever(other), "The save is of the category it names");
    check(nearly_always(current) && hardly_ever(previous),
          "For the current member it is of the category before");
    check(helped > 0 && helped < static_cast<int>(trials), "The modified save goes either way");
}

void script_damage_finds_the_current_member_or_one_at_random()
{
    std::set<std::size_t> found;
    int saving = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        const std::vector team{team_member("Buck", fails_the_save),
                               team_member("Wilma", fails_the_save),
                               team_member("Barney", fails_the_save)};
        const ScriptedTeam current(
            trial, team, {make_current(1), damage_command(saved_against, 2, 1, current_member)});
        check(current.lost(0) == 0 && current.lost(1) == 3 && current.lost(2) == 0,
              "Only the current member takes the damage");

        const ScriptedTeam random(trial, team,
                                  {damage_command(saved_against | hurts_anyway, 2, 1, 2)});
        int hurt = 0;
        for (std::size_t place = 0; place < team.size(); ++place)
        {
            if (random.lost(place) == 3)
            {
                ++hurt;
                found.insert(place);
            }
        }
        check(hurt == 1, "One member at random takes the damage");

        const std::vector wary{team_member("Buck"), team_member("Wilma")};
        const ScriptedTeam avoided(trial, wary, {damage_command(saved_against, 2, 1, 2)});
        saving += avoided.lost(0) + avoided.lost(1) > 0 ? 1 : 0;
    }
    check(found.size() == 3, "Any member may be the one");
    check(hardly_ever(saving), "A made saving throw spares the one found");
}

void script_damage_rolls_attacks_against_armor_class()
{
    // fxengine.pas AttackRollNoAttacker: d20 plus the operand over the front
    // Armor Class; a natural 1 misses and a natural 20 counts 100.
    int easy = 0, hard = 0;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        auto target = team_member("Buck");
        target.armor_class = {60, 20};
        const auto hits = [trial, &target](int attacks, int to_hit)
        {
            const int lost =
                ScriptedTeam(trial, {target}, {damage_command(attacks, 2, 1, to_hit)}).lost(0);
            check(lost % 3 == 0 && lost <= attacks * 3, "Each hit does its 2d1 + 1");
            return lost / 3;
        };
        easy += hits(5, 60);
        hard += hits(5, 40);
        // d20 + 50 > 60 needs an 11, and so does d20 + 45 > 55.
        const int at_sixty = hits(5, 50);
        target.armor_class = {55, 20};
        check(hits(5, 45) == at_sixty, "The front Armor Class is what counts");
    }
    check(easy > 100, "Nearly every attack of 120 hits when any roll but a 1 does");
    check(hard > 0 && hard < 20, "One attack in twenty hits when only a natural 20 does");
}

void script_damage_can_end_the_game()
{
    // EclDamage: when no member is left in play the team is killed.
    const auto frail = [](const std::string &name)
    {
        auto made = team_member(name);
        made.hit_points = 5;
        return made;
    };
    const auto blow = damage_command(saved_against | whole_team | no_save, 1, 15, 0);
    const ScriptedTeam lost(1, {frail("Buck"), frail("Wilma")}, {blow});
    check(og::status_of(lost.member(0)) == BuckRogersStatus::comatose &&
              lost.member(0).enabled == 0 && lost.says("BUCK DIES."),
          "More than 10 below 0, a member is said to die");
    check(lost.says("THE WHOLE TEAM IS KILLED!") &&
              lost.session->snapshot().phase == opengold::por::TourPhase::defeated,
          "With the whole team down the game is over");

    const ScriptedTeam standing(1, {frail("Buck"), team_member("Wilma")}, {blow});
    check(standing.lost(1) == 16 && !standing.says("KILLED") &&
              standing.session->snapshot().phase != opengold::por::TourPhase::defeated,
          "One member left standing goes on");
}

void a_failed_script_skill_check_hurts()
{
    // eclvm.pas EclSkillDamage: skill, whole team, difficulty, dice, sides
    // and bonus.
    constexpr int climb = static_cast<int>(Skill::climb);
    auto climber = team_member("Buck");
    og::level_of(climber.skills, Skill::climb) = 200;
    std::set<int> amounts;
    for (std::uint64_t trial = 1; trial <= trials; ++trial)
    {
        const std::vector team{climber, team_member("Wilma"), team_member("Barney"),
                               downed(team_member("Killer"), BuckRogersStatus::unconscious)};
        const ScriptedTeam all(trial, team, {command(0x49, {climb, 1, 2, 2, 6, 3})});
        check(all.lost(0) == 0, "A member sure of the skill takes nothing");
        check(!all.says("KILLER"), "A fallen member is left alone");
        for (const std::size_t place : {1U, 2U})
        {
            check(all.lost(place) >= 5 && all.lost(place) <= 15,
                  "Each member without the skill takes 2d6 + 3");
            amounts.insert(all.lost(place));
        }

        const ScriptedTeam one(trial, team,
                               {make_current(1), command(0x49, {climb, 0, 2, 1, 1, 6})});
        check(one.lost(0) == 0 && one.lost(1) == 7 && one.lost(2) == 0,
              "Without the whole team, only the current member is tried");
    }
    check(amounts.size() > 5, "The damage is rolled for each");
}

void a_failed_script_skill_check_that_kills_says_so()
{
    // eclmenu.pas EclInflictDamage, which SKILL CHECK WITH DAMAGE shares with
    // DAMAGE: damage more than 10 past the Hit Points kills.
    auto frail = team_member("Wilma");
    frail.hit_points = 5;
    constexpr int climb = static_cast<int>(Skill::climb);
    for (const std::uint64_t trial : {1U, 2U})
    {
        // 1d1 + 14 is exactly 10 past, 1d1 + 15 one more.
        const ScriptedTeam hurt(trial, {team_member("Buck"), frail},
                                {make_current(1), command(0x49, {climb, 0, 2, 1, 1, 14})});
        check(hurt.says("WILMA IS HIT FOR 15 POINTS OF DAMAGE."),
              "10 below 0, a member is said to be hit");
        const ScriptedTeam killed(trial, {team_member("Buck"), frail},
                                  {make_current(1), command(0x49, {climb, 0, 2, 1, 1, 15})});
        check(killed.says("WILMA DIES."), "More than 10 below 0, it is said to die");
    }
}

void a_script_heals_through_the_character_record()
{
    // eclmenu.pas SpecialWriteZ1: 7D00h is the status, which okay enables, and
    // 7D19h the Hit Points, as the hospitals write them.
    const auto write = [](std::uint8_t value, std::uint8_t low_address)
    {
        return Bytes{0x09, 0, value, 1, low_address, 0x7D};
    };
    for (const std::uint64_t trial : {1U, 2U})
    {
        const ScriptedTeam healed(
            trial, {team_member("Buck"), downed(team_member("Wilma"), BuckRogersStatus::comatose)},
            {make_current(1), write(1, 0x00), write(150, 0x19)});
        const auto patient = healed.member(1);
        check(og::status_of(patient) == BuckRogersStatus::okay && patient.enabled == 1 &&
                  patient.hit_points == 150,
              "A comatose member written okay can act again, with the Hit Points written");
        check(healed.lost(0) == 0, "The other member is unchanged");

        const ScriptedTeam felled(trial, {team_member("Buck"), team_member("Wilma")},
                                  {make_current(1), write(8, 0x00)});
        check(og::status_of(felled.member(1)) == BuckRogersStatus::comatose &&
                  felled.member(1).enabled == 0,
              "A member written comatose can no longer act");
    }
}

// Ship combat (buck_rogers_ship_combat.cpp).

constexpr std::size_t hull_system = 0, controls_system = 2;
constexpr int beam_laser = 1, k_cannon = 6;

// The dice of a ship fight laid out one by one; any after the last show 100,
// or their highest side.
class LaidDice
{
  public:
    LaidDice(std::initializer_list<int> rolls) : rolls_(std::make_shared<std::deque<int>>(rolls))
    {
    }

    int operator()(int sides) const
    {
        if (rolls_->empty())
        {
            return std::min(100, sides);
        }
        const int roll = rolls_->front();
        rolls_->pop_front();
        check(roll >= 1 && roll <= sides, "The die laid out fits the one rolled");
        return roll;
    }

    void check_all_rolled() const
    {
        check(rolls_->empty(), "Every die laid out was rolled");
    }

  private:
    std::shared_ptr<std::deque<int>> rolls_;
};

// A ship of speed 3 and Armor Class 6 with every system at 600 and no crew.
br::Ship made_ship(const std::string &name)
{
    br::Ship ship;
    ship.name = name;
    ship.tonnage = 100;
    ship.system_status.fill(600);
    ship.system_maximum.fill(600);
    ship.armor_class = 6;
    ship.speed = 3;
    ship.type = 6;
    ship.race = 1;
    return ship;
}

br::Ship::WeaponMount weapon_mount(int kind, int rounds = 0)
{
    return {static_cast<std::uint8_t>(kind), 1, 1, static_cast<std::uint8_t>(rounds), 0};
}

// A member of combat value 40, Dexterity 14 and a blast saving throw of 12.
og::TeamMember crew_member(const std::string &name, bool pilot)
{
    og::TeamMember made{made_fighter()};
    made.character.name = name;
    made.character.pilot = static_cast<std::uint8_t>(pilot ? 1 : 0);
    made.character.saves[og::ground_save::blast] = 12;
    return made;
}

// Buck flies the team's ship with Wilma aboard. The dice begin with the d10
// each side rolls for the first move.
og::ShipCombat ship_fight(GoldBoxGame game, br::Ship party, br::Ship enemy,
                          std::vector<og::TeamMember> crew, const LaidDice &dice)
{
    return og::ShipCombat({.game = game,
                           .party_ship = std::move(party),
                           .enemy_ship = std::move(enemy),
                           .enemy_ship_number = 1,
                           .enemy_pilot_skill = 50,
                           .enemy_to_hit = 18,
                           .crew = std::move(crew)},
                          og::ShipDice(dice));
}

void give_order(og::ShipCombat &combat, og::ShipAction action)
{
    combat.submit({.action = action});
}

int events_of(const std::vector<og::ShipEvent> &events, og::ShipEventKind kind, og::ShipSide side)
{
    return static_cast<int>(std::ranges::count_if(events,
                                                  [kind, side](const og::ShipEvent &event)
                                                  {
                                                      return event.kind == kind &&
                                                             event.side == side;
                                                  }));
}

void enemy_fire_hurts_a_member_who_does_not_leap_clear(GoldBoxGame game)
{
    // shipcbt.pas DamageCrew: a fifth of the burst's damage percent of the
    // time, saving throw 2 or d9 + 1 damage; charhlp.pas InflictDamage gives
    // the status.
    struct Burst
    {
        int hit_points, save, damage_die;
        BuckRogersStatus status;
        int left;
    };

    static constexpr std::array<Burst, 7> bursts{{{20, 12, 0, BuckRogersStatus::okay, 20},
                                                  {20, 20, 0, BuckRogersStatus::okay, 20},
                                                  {20, 11, 9, BuckRogersStatus::okay, 10},
                                                  {20, 1, 1, BuckRogersStatus::okay, 18},
                                                  {10, 11, 9, BuckRogersStatus::unconscious, 0},
                                                  {9, 11, 9, BuckRogersStatus::dying, 0},
                                                  {1, 11, 9, BuckRogersStatus::dying, 0}}};
    for (const auto &burst : bursts)
    {
        const bool clear = burst.damage_die == 0;
        auto buck = crew_member("Buck", true);
        buck.character.hit_points = static_cast<std::uint16_t>(burst.hit_points);
        auto enemy = made_ship("Enemy");
        enemy.weapons[0] = weapon_mount(k_cannon, 6);
        // The first move; the K-cannon's d20, its hit on the hull and the
        // d100 for the ship's own crew; Buck's 20 in 100 and his save.
        LaidDice dice{7, 3, 20, 1, 100, 20, burst.save, burst.damage_die};
        if (clear)
        {
            dice = LaidDice{7, 3, 20, 1, 100, 20, burst.save};
        }
        auto combat =
            ship_fight(game, made_ship("Party"), enemy, {buck, crew_member("Wilma", false)}, dice);
        give_order(combat, og::ShipAction::close);
        give_order(combat, og::ShipAction::quit);
        give_order(combat, og::ShipAction::quit);
        dice.check_all_rolled();
        const auto events = combat.take_events();
        const auto &hurt = combat.crew()[0].character;
        check(og::status_of(hurt) == burst.status && hurt.hit_points == burst.left,
              "A burst leaves a member of " + std::to_string(burst.hit_points) +
                  " Hit Points, saving on " + std::to_string(burst.save) + ", with " +
                  std::to_string(burst.left));
        check(events_of(events, og::ShipEventKind::member_leaps_clear, og::ShipSide::party) ==
                      (clear ? 1 : 0) &&
                  events_of(events, og::ShipEventKind::member_hurt, og::ShipSide::party) ==
                      (clear ? 0 : 1),
              "A member either leaps clear or is hurt");
        check(combat.pilot().has_value() == (burst.status == BuckRogersStatus::okay),
              "A fallen pilot leaves the helm");
        check(combat.crew()[1].character.hit_points == 20, "Wilma's d100 of 100 keeps her safe");
    }
}

void destroyed_controls_spoil_a_ships_aim_and_hold_it_still(GoldBoxGame game)
{
    // shipcbt.pas TargetValue: 60 - Armor Class 6 - combat value 40, the
    // team's 3 and the beam laser's 1, 5 worse past range 4: a d20 of 15 at
    // range 5. 5 worse again for the shooter's controls, 3 better for the
    // target's.
    struct Shot
    {
        bool party_controls, enemy_controls;
        int needed;
    };

    static constexpr std::array<Shot, 2> shots{{{false, true, 20}, {true, false, 12}}};
    for (const auto &shot : shots)
    {
        for (const bool hits : {false, true})
        {
            auto party = made_ship("Party"), enemy = made_ship("Enemy");
            party.weapons[0] = weapon_mount(beam_laser);
            party.system_status[controls_system] = shot.party_controls ? 600 : 0;
            enemy.system_status[controls_system] = shot.enemy_controls ? 600 : 0;
            check(og::ship_can_move(party) == shot.party_controls &&
                      og::ship_can_move(enemy) == shot.enemy_controls,
                  "A ship without controls cannot move");
            const LaidDice dice{3, 7, hits ? shot.needed : shot.needed - 1};
            auto combat = ship_fight(game, party, enemy, {crew_member("Buck", true)}, dice);
            const auto orders = combat.legal_orders();
            check(std::ranges::any_of(orders,
                                      [](const og::ShipOrder &legal)
                                      {
                                          return legal.action == og::ShipAction::close;
                                      }) == shot.party_controls,
                  "Without controls the pilot cannot close");
            give_order(combat, shot.party_controls ? og::ShipAction::close : og::ShipAction::quit);
            if (combat.range() != 5)
            {
                give_order(combat, og::ShipAction::quit);
            }
            check(combat.range() == 5, "Only the ship with controls closed, from 8 to 5");
            static_cast<void>(combat.take_events());
            give_order(combat, og::ShipAction::fire);
            dice.check_all_rolled();
            const auto events = combat.take_events();
            const auto fired =
                std::ranges::find(events, og::ShipEventKind::shot, &og::ShipEvent::kind);
            check(fired != events.end() && fired->success == hits,
                  "The shot needs a d20 of " + std::to_string(shot.needed));
        }
    }
}

void a_hit_may_cost_a_ship_one_of_its_crew(GoldBoxGame game)
{
    // shipcbt.pas DamageShip: half the damage percent of the time, 5 in 100
    // for a beam laser's 10. EnemyTurnBody: a tenth of the crew, rounded up,
    // repairs and the rest fire the crew's weapons, so with one left of two
    // no one fires.
    for (const bool lost : {true, false})
    {
        auto party = made_ship("Party"), enemy = made_ship("Enemy");
        party.weapons[0] = weapon_mount(beam_laser);
        enemy.weapons[0] = weapon_mount(beam_laser | og::ship_crew_mount);
        enemy.crew = 2;
        const LaidDice dice{3, 7, 20, 1, lost ? 5 : 6};
        auto combat = ship_fight(game, party, enemy, {crew_member("Buck", true)}, dice);
        give_order(combat, og::ShipAction::close);
        if (combat.range() == 8)
        {
            give_order(combat, og::ShipAction::quit);
        }
        static_cast<void>(combat.take_events());
        give_order(combat, og::ShipAction::fire);
        dice.check_all_rolled();
        if (combat.range() == 2)
        {
            give_order(combat, og::ShipAction::quit);
        }
        const auto events = combat.take_events();
        check(combat.ship(og::ShipSide::enemy).system_status[hull_system] == 590,
              "The laser takes 10 off the hull");
        check(combat.ship(og::ShipSide::enemy).crew == (lost ? 1 : 2) &&
                  events_of(events, og::ShipEventKind::ship_crew_lost, og::ShipSide::enemy) ==
                      (lost ? 1 : 0),
              "A d100 of 5 costs the enemy one of its crew, a 6 does not");
        check(events_of(events, og::ShipEventKind::shot, og::ShipSide::enemy) == (lost ? 0 : 1),
              "The crew's laser goes quiet with one of the two gunners lost");
    }
}

} // namespace

int main()
{
    try
    {
        an_items_plus_adds_to_its_numbers();
        immunities_stop_their_own_weapons_only();
        a_slug_dodger_dodges_half_the_slugs_from_afar();
        a_ranged_resister_shrugs_off_half_the_shots_from_afar();
        a_melee_resister_shrugs_off_half_the_weapon_blows();
        an_unkillable_creature_takes_no_new_effect();
        blindness_makes_saving_throws_four_worse();
        a_timed_effect_runs_out_and_an_untimed_one_stays();
        for (const auto game : {GoldBoxGame::countdown_to_doomsday, GoldBoxGame::matrix_cubed})
        {
            the_campaign_clock_runs_effects_out(game);
            enemy_fire_hurts_a_member_who_does_not_leap_clear(game);
            destroyed_controls_spoil_a_ships_aim_and_hold_it_still(game);
            a_hit_may_cost_a_ship_one_of_its_crew(game);
        }
        a_sonic_stunner_stuns_and_does_no_damage();
        a_stun_grenade_stuns_everyone_near_who_fails_the_save();
        a_dazzle_grenade_blinds_and_hurts_all_but_the_goggled();
        blindness_costs_four_to_hit_and_four_armor_class();
        walking_into_gas_leaves_a_creature_helpless();
        proof_against_helplessness_holds_in_the_grenades_blast();
        a_gas_cloud_lasts_four_rounds_or_one_in_zero_gravity();
        a_cloud_stops_the_shots_it_is_made_for();
        a_launched_missile_bursts_at_a_chaff_cloud();
        a_failed_jetpack_flight_lurches_and_ends_the_turn();
        a_failed_flight_near_the_edge_comes_down();
        a_flight_is_the_rounds_only_move();
        a_helpless_creature_is_always_hit_and_never_acts();
        going_down_ends_the_effects_that_disable();
        intimidation_costs_each_enemy_beside_it_a_turn();
        a_failed_intimidation_scares_no_one();
        a_blast_never_takes_an_unkillable_creature_below_zero();
        proof_against_plasma_stops_the_plasma_throwers_blast();
        weapon_immunities_hold_in_a_fight();
        poison_takes_hold_through_the_second_attack_slot();
        a_poisons_strength_is_the_saves_modifier();
        a_shipped_poisons_strength_worsens_the_save();
        a_monsters_adjacent_strike_costs_eight_or_four_on_a_save();
        a_dizzy_fighter_makes_half_its_attacks();
        aid_ends_a_teammates_stun_and_dizziness();
        a_timed_effect_runs_out_in_a_fight();
        the_fights_end_clears_what_the_fight_did();
        treat_wounds_heals_by_the_skill_the_medic_has();
        script_damage_hurts_the_whole_team();
        script_damage_rolls_the_save_it_names();
        script_damage_finds_the_current_member_or_one_at_random();
        script_damage_rolls_attacks_against_armor_class();
        script_damage_can_end_the_game();
        a_failed_script_skill_check_hurts();
        a_failed_script_skill_check_that_kills_says_so();
        a_script_heals_through_the_character_record();
        std::cout << "Buck Rogers effect efficacy passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
