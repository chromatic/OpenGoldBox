// What Pool of Radiance's spells and item powers (numbers 1 to 67 of the
// original rules' table, original_spells.h) do once cast: each test casts one
// through a fight or a camp and checks the numbers it changes, both ways where
// a saving throw decides.
#include "opengold/campaign_party.h"
#include "opengold/original.h"
#include "opengold/original_combat.h"
#include "opengold/original_content.h"
#include "opengold/original_rules.h"
#include "opengold/original_spells.h"
#include "opengold/rules.h"
#include "sheet_fixture.h"
#include "test_support.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace
{

using namespace opengold;
using opengold::test::check;
using original::ClassSlot;
using rules::Side;

constexpr std::string_view hit_line = "{attacker} hits {name} for {damage}.";
constexpr std::string_view cast_line = "{name} casts {spell}.";
constexpr std::string_view miss_line = "{attacker} misses {name}.";

struct Fight
{
    std::unique_ptr<rules::RulesModule> module;
    std::unique_ptr<rules::CombatSession> session;
};

struct Placed
{
    std::string name;
    Side side;
    rules::Cell cell;
    original::Combatant numbers;
};

// A creature of Armor Class 10 and THAC0 20 with one blow a round for 1 or 2.
original::Combatant creature(int hit_points, int level = 1)
{
    original::Combatant c;
    c.hit_points = c.max_hit_points = hit_points;
    c.attacks[0] = {2, 1, 2, 0};
    c.level = level;
    return c;
}

// One that fails every saving throw but on a natural 20.
original::Combatant victim(int hit_points = 500)
{
    auto c = creature(hit_points);
    c.saving_throws.fill(21);
    return c;
}

// One that makes every saving throw but on a natural 1.
original::Combatant resolute(int hit_points = 500)
{
    auto c = creature(hit_points);
    c.saving_throws.fill(-20);
    return c;
}

original::Combatant caster(ClassSlot slot, int level, std::vector<int> spells)
{
    auto c = creature(30, level);
    c.class_levels[static_cast<std::size_t>(slot)] = level;
    c.spells = std::move(spells);
    return c;
}

std::unique_ptr<rules::RulesModule> module_for(GoldBoxGame game)
{
    original::Content content;
    content.game = game;
    return original::rules_module(std::move(content));
}

// A fight on an open field of 8 by 8 squares. An encounter morale of 100 never
// breaks; 0 leaves each creature to its own.
Fight arrange(const std::vector<Placed> &placed, std::uint64_t seed,
              GoldBoxGame game = GoldBoxGame::pool_of_radiance, unsigned morale = 100)
{
    Fight fight{module_for(game), nullptr};
    rules::Encounter encounter;
    encounter.morale = morale;
    encounter.battlefield = {8, 8, std::vector<rules::Terrain>(64, rules::Terrain::open)};
    rules::EntityId id = 1;
    for (const auto &p : placed)
    {
        rules::Participant participant;
        participant.id = id++;
        participant.name = p.name;
        participant.definition = p.side == Side::party ? "member" : "monster";
        participant.side = p.side;
        participant.cell = p.cell;
        participant.character_profile = p.numbers.encode();
        encounter.participants.push_back(participant);
    }
    fight.session = fight.module->create(std::move(encounter), seed);
    return fight;
}

rules::CombatantView view_of(const rules::CombatSession &session, std::string_view name)
{
    const auto state = session.snapshot();
    const auto found = std::ranges::find(state.combatants, name, &rules::CombatantView::name);
    check(found != state.combatants.end(), std::string(name) + " is in the fight");
    return *found;
}

std::string actor_name(const rules::CombatSession &session)
{
    const auto state = session.snapshot();
    const auto actor = std::ranges::find(state.combatants, state.actor, &rules::CombatantView::id);
    return actor == state.combatants.end() ? std::string{} : actor->name;
}

// The legal command of this verb, at this target or destination when given.
std::optional<rules::Command> offered(const rules::CombatSession &session, std::string_view verb,
                                      std::string_view target = {},
                                      std::optional<rules::Cell> destination = {})
{
    const auto target_id = target.empty() ? rules::EntityId{} : view_of(session, target).id;
    for (const auto &c : session.legal_commands())
    {
        if (c.verb == verb && (target.empty() || c.target == target_id) &&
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
    check(command.has_value(), actor_name(session) + " is offered " + std::string(verb) +
                                   (target.empty() ? "" : " at " + std::string(target)));
    return *command;
}

void submit(rules::CombatSession &session, const rules::Command &command)
{
    check(session.submit(command), actor_name(session) + " may " + command.verb);
}

// How many log entries have this template, from this attacker when given.
int logged(const rules::CombatSession &session, std::string_view source,
           std::string_view attacker = {})
{
    int count = 0;
    for (const auto &entry : session.snapshot().log_entries)
    {
        const bool by = attacker.empty() ||
                        std::ranges::any_of(entry.message.arguments,
                                            [attacker](const rules::MessageArgument &a)
                                            {
                                                return a.name == "attacker" && a.value == attacker;
                                            });
        count += entry.message.source == source && by ? 1 : 0;
    }
    return count;
}

// Everyone ends its turn until this one's comes. The tests give every command,
// the monsters' too, so nothing but the dice is left to chance.
void until_turn_of(rules::CombatSession &session, std::string_view name)
{
    for (unsigned step = 0; step < 200 && actor_name(session) != name; ++step)
    {
        check(session.snapshot().outcome == rules::Outcome::ongoing,
              "The fight lasts until " + std::string(name) + "'s turn");
        submit(session, order(session, "end"));
    }
    check(actor_name(session) == name, std::string(name) + "'s turn comes");
}

rules::Command cast_command(const rules::CombatSession &session, int spell)
{
    for (const auto &c : session.legal_commands())
    {
        if (c.verb == "cast" && c.item == static_cast<unsigned>(spell))
        {
            return c;
        }
    }
    throw test::CheckFailure(actor_name(session) + " is offered spell " + std::to_string(spell));
}

// The caster begins the spell at its turn and comes to aim it later in the
// round, the others ending their turns meanwhile.
void cast_up_to_the_aim(rules::CombatSession &session, std::string_view caster_name, int spell)
{
    until_turn_of(session, caster_name);
    submit(session, cast_command(session, spell));
    until_turn_of(session, caster_name);
}

// Casts it at a creature and returns the round in which it went off.
unsigned cast_at(rules::CombatSession &session, std::string_view caster_name, int spell,
                 std::string_view target)
{
    cast_up_to_the_aim(session, caster_name, spell);
    const auto round = session.snapshot().round;
    submit(session, order(session, "aim", target));
    return round;
}

// The same at a square.
unsigned cast_at_cell(rules::CombatSession &session, std::string_view caster_name, int spell,
                      rules::Cell cell)
{
    cast_up_to_the_aim(session, caster_name, spell);
    const auto round = session.snapshot().round;
    submit(session, order(session, "aim", {}, cell));
    return round;
}

// The creature's numbers as the fight leaves them (CombatantView::persistent).
original::Combatant left_by_fight(const rules::CombatSession &session, std::string_view name)
{
    const auto numbers = original::Combatant::decode(view_of(session, name).persistent.resources);
    check(numbers.has_value(), std::string(name) + "'s numbers outlast the fight");
    return *numbers;
}

std::optional<original::Effect> effect_on(const rules::CombatSession &session,
                                          std::string_view name, int code)
{
    const auto numbers = left_by_fight(session, name);
    const auto found = std::ranges::find(numbers.effects, code, &original::Effect::code);
    return found == numbers.effects.end() ? std::nullopt : std::optional{*found};
}

// How many rounds an effect was laid for in this round: those it has left and
// those that ended since, since the cast may have been the round's last act.
int rounds_laid(const rules::CombatSession &session, std::string_view name, int code,
                unsigned cast_round)
{
    const auto effect = effect_on(session, name, code);
    check(effect.has_value(), std::string(name) + " carries effect " + std::to_string(code));
    return effect->minutes + static_cast<int>(session.snapshot().round - cast_round);
}

int hit_points(const rules::CombatSession &session, std::string_view name)
{
    return view_of(session, name).hit_points;
}

// Everyone ends its turn until this round begins.
void until_round(rules::CombatSession &session, unsigned round)
{
    for (unsigned step = 0; step < 400 && session.snapshot().round < round; ++step)
    {
        submit(session, order(session, "end"));
    }
    check(session.snapshot().round == round, "Round " + std::to_string(round) + " comes");
}

// The round in which a spell's work is measured: one cast in the first two
// rounds has gone off by then, and the same dice have been rolled whoever it
// touched (each round every creature rolls its initiative, and nothing else
// is rolled while every turn is ended).
constexpr unsigned measured_round = 3;

// Whether the attacker's one blow of the measured round lands.
bool blow_lands(rules::CombatSession &session, std::string_view attacker, std::string_view target,
                std::string_view verb = "melee")
{
    until_round(session, measured_round);
    until_turn_of(session, attacker);
    const int hits = logged(session, hit_line, attacker);
    const int misses = logged(session, miss_line, attacker);
    submit(session, order(session, verb, target));
    const int landed = logged(session, hit_line, attacker) - hits;
    check(landed + logged(session, miss_line, attacker) - misses == 1,
          std::string(attacker) + " strikes once");
    return landed == 1;
}

// Ray of Enfeeblement (33), which a saving throw against spells negates,
// tells whether its target saves: it lays effect 29 on one that does not.
constexpr int ray_of_enfeeblement = 33, enfeebled = 29;

// Whether the target saves against the prober's ray in the measured round.
bool saves_against_ray(rules::CombatSession &session, std::string_view prober,
                       std::string_view target)
{
    until_round(session, measured_round);
    cast_at(session, prober, ray_of_enfeeblement, target);
    return !effect_on(session, target, enfeebled);
}

// The highest number from `low` to `high` at which `holds`; it must hold at
// every number up to that one and at none above.
int highest_holding(int low, int high, const std::function<bool(int)> &holds)
{
    check(holds(low) && !holds(high), "The die shows neither a 1 nor a 20");
    while (high - low > 1)
    {
        const int middle = low + (high - low) / 2;
        (holds(middle) ? low : high) = middle;
    }
    return low;
}

// The worst THAC0 with which a blow still lands: the attacker's natural roll
// and the target's Armor Class, with every modifier to the roll. A fight's
// dice follow from its seed alone, so two fights of one seed that differ only
// in who a spell touched roll the same, and the difference between their two
// numbers is exactly what the spell adds to or takes from the roll.
int worst_thac0_that_hits(const std::function<bool(int thac0)> &lands)
{
    return highest_holding(-30, 60, lands);
}

// The hardest saving throw number a creature still makes: its natural roll
// with every modifier. Two fights of one seed compare as above.
int hardest_save_made(const std::function<bool(int number)> &saves)
{
    return highest_holding(0, 45, saves);
}

std::string compared(int with, int without)
{
    return ": " + std::to_string(with) + " against " + std::to_string(without);
}

// An archer with one shot a round, which strikes from afar.
original::Combatant archer(int thac0)
{
    auto c = creature(50);
    original::Missile bow;
    bow.range = 7;
    bow.rate_per_two_rounds = 2;
    bow.loaded = true;
    bow.quantity = 20;
    c.missile = bow;
    c.thac0 = thac0;
    return c;
}

// A wounded creature of 100 Hit Points that checks its own morale at each of
// its turns (its record's NPC byte holds half the morale). Too slow to run
// from the party and clever enough to give up, it surrenders when it breaks
// (combatai.pas, CheckMorale).
original::Combatant shaken(int hit_points_left, int morale)
{
    auto c = creature(100);
    c.hit_points = hit_points_left;
    c.morale = 0x80U + static_cast<unsigned>(morale) / 2;
    c.movement = 3;
    return c;
}

// Bless (1): the caster's side within 2 squares of the aim strikes 1 better
// for 6 rounds (magic.pas, SpellBless; effhndlr.pas, EffBless).
void bless_adds_one_to_attack_rolls()
{
    const auto shot_lands = [](rules::Cell aim, int thac0)
    {
        auto fight = arrange({{"Cleric", Side::party, {0, 1}, caster(ClassSlot::cleric, 3, {1})},
                              {"Archer", Side::party, {0, 3}, archer(thac0)},
                              {"Ogre", Side::opposition, {5, 3}, creature(1000, 0)}},
                             71);
        auto &session = *fight.session;
        const auto round = cast_at_cell(session, "Cleric", 1, aim);
        const auto bless = effect_on(session, "Archer", 1);
        check(bless.has_value() == (aim == rules::Cell{0, 2}),
              "Bless takes the archer within 2 squares of its aim, and not one 3 away");
        check(!bless || rounds_laid(session, "Archer", 1, round) == 6, "Bless lasts 6 rounds");
        check(!effect_on(session, "Ogre", 1), "Bless leaves the enemy alone");
        return blow_lands(session, "Archer", "Ogre", "ranged");
    };
    const int blessed = worst_thac0_that_hits(
        [&](int thac0)
        {
            return shot_lands({0, 2}, thac0);
        });
    const int unblessed = worst_thac0_that_hits(
        [&](int thac0)
        {
            return shot_lands({0, 0}, thac0);
        });
    check(blessed == unblessed + 1,
          "A blessed archer hits with a THAC0 1 worse" + compared(blessed, unblessed));
}

// Bless adds 5 to a creature's morale (effhndlr.pas, EffBless at the morale
// check): a morale of 60 holds with 65 in 100 Hit Points lost, and no more.
void bless_adds_five_to_morale()
{
    const auto gives_up = [](int hit_points_left, rules::Cell aim)
    {
        // The shaman acts first, so that its Bless comes before the orc's turn.
        auto shaman = caster(ClassSlot::cleric, 3, {1});
        shaman.initiative_bonus = 20;
        auto fight = arrange({{"Fighter", Side::party, {0, 7}, creature(50)},
                              {"Shaman", Side::opposition, {7, 1}, shaman},
                              {"Orc", Side::opposition, {7, 3}, shaken(hit_points_left, 60)}},
                             71, GoldBoxGame::pool_of_radiance, 0);
        auto &session = *fight.session;
        cast_at_cell(session, "Shaman", 1, aim);
        until_round(session, 2);
        return view_of(session, "Orc").surrendered;
    };
    const rules::Cell on_the_orc{7, 2}, away_from_it{7, 0};
    check(!gives_up(35, on_the_orc), "Blessed, a morale of 60 holds with 65 Hit Points lost");
    check(gives_up(34, on_the_orc), "Blessed, it breaks with 66 lost");
    check(gives_up(35, away_from_it), "Unblessed, it breaks with 65 lost");
}

// Curse (2): the caster's enemies within 2 squares of the aim strike 1 worse
// for 6 rounds; its own side is spared (magic.pas, SpellCurse; effhndlr.pas,
// EffCurse).
void curse_takes_one_from_enemy_attack_rolls()
{
    const auto blow_from_orc_lands = [](rules::Cell aim, int thac0)
    {
        auto orc = creature(50);
        orc.thac0 = thac0;
        auto fight = arrange({{"Cleric", Side::party, {0, 0}, caster(ClassSlot::cleric, 3, {2})},
                              {"Guard", Side::party, {3, 3}, creature(500)},
                              {"Orc", Side::opposition, {4, 3}, orc}},
                             74);
        auto &session = *fight.session;
        const auto round = cast_at_cell(session, "Cleric", 2, aim);
        const auto curse = effect_on(session, "Orc", 2);
        check(curse.has_value() == (aim == rules::Cell{4, 3}),
              "Curse takes the orc within 2 squares of its aim, and not one farther off");
        check(!curse || rounds_laid(session, "Orc", 2, round) == 6, "Curse lasts 6 rounds");
        check(!effect_on(session, "Guard", 2) && !effect_on(session, "Cleric", 2),
              "Curse spares the caster's side, in its area or not");
        return blow_lands(session, "Orc", "Guard");
    };
    const int cursed = worst_thac0_that_hits(
        [&](int thac0)
        {
            return blow_from_orc_lands({4, 3}, thac0);
        });
    const int uncursed = worst_thac0_that_hits(
        [&](int thac0)
        {
            return blow_from_orc_lands({0, 6}, thac0);
        });
    check(cursed == uncursed - 1,
          "A cursed orc needs a THAC0 1 better to hit" + compared(cursed, uncursed));
}

// Curse takes 5 from a creature's morale (effhndlr.pas, EffCurse at the
// morale check): a morale of 60 then holds with 55 in 100 Hit Points lost,
// and no more.
void curse_takes_five_from_morale()
{
    const auto gives_up = [](int hit_points_left, rules::Cell aim)
    {
        // The ogre, which checks no morale, keeps the fight going.
        auto fight = arrange({{"Cleric", Side::party, {0, 0}, caster(ClassSlot::cleric, 3, {2})},
                              {"Orc", Side::opposition, {4, 3}, shaken(hit_points_left, 60)},
                              {"Ogre", Side::opposition, {7, 7}, creature(100)}},
                             73, GoldBoxGame::pool_of_radiance, 0);
        auto &session = *fight.session;
        cast_at_cell(session, "Cleric", 2, aim);
        until_round(session, 3);
        return view_of(session, "Orc").surrendered;
    };
    const rules::Cell on_the_orc{4, 3}, away_from_it{0, 6};
    check(!gives_up(45, on_the_orc), "Cursed, a morale of 60 holds with 55 Hit Points lost");
    check(gives_up(44, on_the_orc), "Cursed, it breaks with 56 lost");
    check(!gives_up(44, away_from_it), "Uncursed, it holds with 56 lost");
}

struct Touch
{
    int damage{};
    bool missed{};
};

// One cast of a touch spell at a creature of 100 Hit Points that makes every
// saving throw, by a caster of this THAC0.
Touch touch(int spell, ClassSlot slot, int level, int thac0, std::uint64_t seed)
{
    auto toucher = caster(slot, level, {spell});
    toucher.thac0 = thac0;
    auto fight = arrange({{"Caster", Side::party, {3, 3}, toucher},
                          {"Orc", Side::opposition, {4, 3}, resolute(100)}},
                         seed);
    auto &session = *fight.session;
    cast_at(session, "Caster", spell, "Orc");
    return {100 - hit_points(session, "Orc"), logged(session, miss_line, "Caster") == 1};
}

// A harming touch over 80 fights: one that lands does from `least` to `most`,
// both of which come up, with no saving throw; one that misses does nothing
// (magic.pas, ResolveSpell, the touch's attack roll).
void check_harming_touch(const std::string &name, int spell, ClassSlot slot, int level, int least,
                         int most)
{
    int lowest = most, highest = least, misses = 0;
    for (std::uint64_t seed = 1; seed <= 80; ++seed)
    {
        // A THAC0 of -20 misses only on a natural 1.
        const auto sure = touch(spell, slot, level, -20, seed);
        check(sure.missed ? sure.damage == 0 : sure.damage >= least && sure.damage <= most,
              name + " does " + std::to_string(least) + " to " + std::to_string(most) +
                  " at a touch that lands: " + std::to_string(sure.damage));
        if (!sure.missed)
        {
            lowest = std::min(lowest, sure.damage);
            highest = std::max(highest, sure.damage);
        }
        // A THAC0 of 60 hits only on a natural 20.
        const auto clumsy = touch(spell, slot, level, 60, seed);
        check(clumsy.missed == (clumsy.damage == 0), name + " does nothing when the touch misses");
        misses += clumsy.missed ? 1 : 0;
    }
    check(lowest == least && highest == most, name + " rolls its whole range");
    check(misses >= 70 && misses < 80, name + " needs its attack roll: a poor THAC0 mostly misses");
}

// Cause Light Wounds (4): 1d8 at a touch (magic.pas, SpellCauseLightWounds).
void cause_light_wounds_wounds_at_a_touch()
{
    check_harming_touch("Cause Light Wounds", 4, ClassSlot::cleric, 3, 1, 8);
}

// Shocking Grasp (20): 1d8 and the caster's level at a touch (magic.pas,
// SpellShockingGrasp).
void shocking_grasp_shocks_at_a_touch()
{
    check_harming_touch("Shocking Grasp at level 1", 20, ClassSlot::magic_user, 1, 2, 9);
    check_harming_touch("Shocking Grasp at level 5", 20, ClassSlot::magic_user, 5, 6, 13);
}

// Burning Hands (9): the caster's level in fire on one next to it, with no
// attack roll and no saving throw (magic.pas, SpellBurningHands).
void burning_hands_burns_for_the_casters_level()
{
    for (const int level : {1, 4, 9})
    {
        auto fight =
            arrange({{"Mage", Side::party, {3, 3}, caster(ClassSlot::magic_user, level, {9})},
                     {"Orc", Side::opposition, {4, 3}, resolute(100)}},
                    79);
        auto &session = *fight.session;
        cast_at(session, "Mage", 9, "Orc");
        check(100 - hit_points(session, "Orc") == level,
              "Burning Hands burns for the caster's level, " + std::to_string(level));
    }
}

// Resist Fire (24): fire does half harm for 10 rounds a level (effhndlr.pas,
// EffResistFire); Burning Hands at level 7 burns its bearer for 3.
void resist_fire_halves_fire()
{
    auto fight = arrange({{"Mage", Side::party, {3, 3}, caster(ClassSlot::magic_user, 7, {9, 9})},
                          {"Shaman", Side::opposition, {5, 3}, caster(ClassSlot::cleric, 3, {24})},
                          {"Warded", Side::opposition, {4, 3}, creature(100)},
                          {"Bare", Side::opposition, {4, 4}, creature(100)}},
                         79);
    auto &session = *fight.session;
    const auto round = cast_at(session, "Shaman", 24, "Warded");
    check(rounds_laid(session, "Warded", 20, round) == 30 && !effect_on(session, "Bare", 20),
          "Resist Fire wards the one touched for 10 rounds a level");
    cast_at(session, "Mage", 9, "Warded");
    cast_at(session, "Mage", 9, "Bare");
    check(100 - hit_points(session, "Warded") == 3 && 100 - hit_points(session, "Bare") == 7,
          "Fire does the warded half harm, rounded down, and the other all of it");
}

// What an area spell's one roll does to the orc, with what it does to its
// twin, which never saves and has no ward.
struct Burst
{
    int orc{}, twin{};
};

// Whether the orc saved for half: its ward against the element, if it has
// one, halves the harm first.
bool saved_for_half(Burst burst, bool warded)
{
    const int unsaved = warded ? burst.twin / 2 : burst.twin;
    check(unsaved >= 2 && (burst.orc == unsaved || burst.orc == unsaved / 2),
          "The orc takes what the twin takes, halved by its ward and again by its save");
    return burst.orc != unsaved;
}

// Resist Fire adds 3 to saving throws against fire (effhndlr.pas,
// EffResistFire): the shaman wards the orc, or itself, before a Fireball.
void resist_fire_adds_three_to_saves_against_fire()
{
    const auto saves = [](std::string_view warded, int number)
    {
        auto orc = creature(500);
        orc.saving_throws.fill(number);
        auto fight =
            arrange({{"Mage", Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {47})},
                     {"Shaman", Side::opposition, {7, 6}, caster(ClassSlot::cleric, 3, {24})},
                     {"Orc", Side::opposition, {6, 6}, orc},
                     {"Twin", Side::opposition, {6, 7}, victim()}},
                    83);
        auto &session = *fight.session;
        cast_at(session, "Shaman", 24, warded);
        until_round(session, measured_round);
        cast_at_cell(session, "Mage", 47, {6, 6});
        return saved_for_half({500 - hit_points(session, "Orc"), 500 - hit_points(session, "Twin")},
                              warded == "Orc");
    };
    const int warded = hardest_save_made(
        [&](int number)
        {
            return saves("Orc", number);
        });
    const int bare = hardest_save_made(
        [&](int number)
        {
            return saves("Shaman", number);
        });
    check(warded == bare + 3,
          "Resist Fire makes a save against fire 3 harder" + compared(warded, bare));
}

// Resist Cold (8): cold does half harm for 10 rounds a level (effhndlr.pas,
// EffResistCold). Pool of Radiance has no cold to resist; Curse of the Azure
// Bonds' Ice Storm (187) is 3d10 of it for all within 2 squares, with no save.
void resist_cold_halves_cold()
{
    auto fight = arrange({{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 7, {187})},
                          {"Shaman", Side::opposition, {5, 3}, caster(ClassSlot::cleric, 3, {8})},
                          {"Warded", Side::opposition, {4, 3}, creature(100)},
                          {"Bare", Side::opposition, {4, 4}, creature(100)}},
                         89, GoldBoxGame::curse_of_the_azure_bonds);
    auto &session = *fight.session;
    const auto round = cast_at(session, "Shaman", 8, "Warded");
    check(rounds_laid(session, "Warded", 10, round) == 30 && !effect_on(session, "Bare", 10),
          "Resist Cold wards the one touched for 10 rounds a level");
    cast_at_cell(session, "Mage", 187, {4, 3});
    const int whole = 100 - hit_points(session, "Bare");
    check(whole >= 3 && whole <= 30, "The Ice Storm does the other its 3d10");
    check(100 - hit_points(session, "Warded") == whole / 2,
          "Cold does the warded half harm, rounded down");
}

// Resist Cold adds 3 to saving throws against cold (effhndlr.pas,
// EffResistCold): the shaman wards the orc, or itself, before Curse's Cone of
// Cold (192), which a save halves.
void resist_cold_adds_three_to_saves_against_cold()
{
    const auto saves = [](std::string_view warded, int number)
    {
        auto orc = creature(500);
        orc.saving_throws.fill(number);
        auto fight =
            arrange({{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {192})},
                     {"Shaman", Side::opposition, {2, 5}, caster(ClassSlot::cleric, 3, {8})},
                     {"Orc", Side::opposition, {2, 4}, orc},
                     {"Twin", Side::opposition, {3, 4}, victim()}},
                    97, GoldBoxGame::curse_of_the_azure_bonds);
        auto &session = *fight.session;
        cast_at(session, "Shaman", 8, warded);
        until_round(session, measured_round);
        cast_at_cell(session, "Mage", 192, {2, 4});
        return saved_for_half({500 - hit_points(session, "Orc"), 500 - hit_points(session, "Twin")},
                              warded == "Orc");
    };
    const int warded = hardest_save_made(
        [&](int number)
        {
            return saves("Orc", number);
        });
    const int bare = hardest_save_made(
        [&](int number)
        {
            return saves("Shaman", number);
        });
    check(warded == bare + 3,
          "Resist Cold makes a save against cold 3 harder" + compared(warded, bare));
}

// A spell that wards the one it touches against evil or against good
// creatures (effhndlr.pas, EffProtEvil and EffProtGood).
struct WardSpell
{
    std::string_view name;
    int number{};
    ClassSlot caster{};
    int effect{}, rounds_per_level{};
    bool against_evil{};
};

constexpr std::array<WardSpell, 4> ward_spells{{
    {"The cleric's Protection from Evil", 6, ClassSlot::cleric, 8, 3, true},
    {"The cleric's Protection from Good", 7, ClassSlot::cleric, 9, 3, false},
    {"The magic-user's Protection from Evil", 16, ClassSlot::magic_user, 8, 2, true},
    {"The magic-user's Protection from Good", 17, ClassSlot::magic_user, 9, 2, false},
}};

// The nine alignments in the original's order, lawful good (0) to chaotic
// evil (8): every third from 0 is good, every third from 2 evil.
constexpr int alignments = 9, true_neutral = 4;

bool warded_against(bool against_evil, int alignment)
{
    return alignment % 3 == (against_evil ? 2 : 0);
}

// A priest of level 4 wards the one beside it, which a foe then strikes or
// enfeebles in the measured round.
Fight ward_fight(const WardSpell &ward, const original::Combatant &warded,
                 const original::Combatant &foe)
{
    constexpr int level = 4;
    auto fight =
        arrange({{"Priest", Side::party, {2, 3}, caster(ward.caster, level, {ward.number})},
                 {"Warded", Side::party, {3, 3}, warded},
                 {"Foe", Side::opposition, {4, 3}, foe}},
                101);
    auto &session = *fight.session;
    const auto round = cast_at(session, "Priest", ward.number, "Warded");
    check(rounds_laid(session, "Warded", ward.effect, round) == level * ward.rounds_per_level &&
              !effect_on(session, "Priest", ward.effect),
          std::string(ward.name) + " wards the one touched for " +
              std::to_string(ward.rounds_per_level) + " rounds a level");
    return fight;
}

// Protection from Evil (6, 16) and from Good (7, 17): the creatures warded
// against strike 2 worse at the one warded, and no others do.
void protections_take_two_from_attack_rolls()
{
    for (const auto &ward : ward_spells)
    {
        const auto worst_thac0 = [&ward](int alignment)
        {
            return worst_thac0_that_hits(
                [&](int thac0)
                {
                    auto foe = creature(50);
                    foe.alignment = alignment;
                    foe.thac0 = thac0;
                    auto fight = ward_fight(ward, creature(500), foe);
                    return blow_lands(*fight.session, "Foe", "Warded");
                });
        };
        const int neutral = worst_thac0(true_neutral);
        for (int alignment = 0; alignment < alignments; ++alignment)
        {
            const int expected =
                warded_against(ward.against_evil, alignment) ? neutral - 2 : neutral;
            check(worst_thac0(alignment) == expected,
                  std::string(ward.name) + " takes 2 from the blows of those it wards against " +
                      "and of no others: alignment " + std::to_string(alignment));
        }
    }
}

// The same four: the one warded saves 2 better against the spells of the
// creatures warded against, and of no others.
void protections_add_two_to_saves()
{
    for (const auto &ward : ward_spells)
    {
        const auto hardest_save = [&ward](int alignment)
        {
            return hardest_save_made(
                [&](int number)
                {
                    auto warded = creature(500);
                    warded.saving_throws.fill(number);
                    auto foe = caster(ClassSlot::magic_user, 5, {ray_of_enfeeblement});
                    foe.alignment = alignment;
                    auto fight = ward_fight(ward, warded, foe);
                    return saves_against_ray(*fight.session, "Foe", "Warded");
                });
        };
        const int neutral = hardest_save(true_neutral);
        for (int alignment = 0; alignment < alignments; ++alignment)
        {
            const int expected =
                warded_against(ward.against_evil, alignment) ? neutral + 2 : neutral;
            check(hardest_save(alignment) == expected,
                  std::string(ward.name) + " adds 2 to saves against the spells of those it " +
                      "wards against and of no others: alignment " + std::to_string(alignment));
        }
    }
}

// Protection from Evil, 10' Radius (52) and from Good (53): the ward of the
// single spells for the one touched and for all within a square of it
// (effhndlr.pas, effects 45 and 46).
struct AuraSpell
{
    std::string_view name;
    int number{}, effect{};
    // An alignment it wards against.
    int foe_alignment{};
};

constexpr std::array<AuraSpell, 2> aura_spells{{
    {"Protection from Evil, 10' Radius", 52, 45, 5},
    {"Protection from Good, 10' Radius", 53, 46, 3},
}};

// A mage of level 5 lays the aura on the bearer. A neighbour stands next to
// the bearer and an outsider 2 squares from it; the foe is next to all three.
Fight aura_fight(const AuraSpell &aura, const original::Combatant &member,
                 const original::Combatant &foe)
{
    constexpr int level = 5;
    auto fight =
        arrange({{"Mage", Side::party, {2, 2}, caster(ClassSlot::magic_user, level, {aura.number})},
                 {"Bearer", Side::party, {3, 3}, member},
                 {"Neighbour", Side::party, {3, 4}, member},
                 {"Outsider", Side::party, {3, 5}, member},
                 {"Foe", Side::opposition, {4, 4}, foe}},
                107);
    auto &session = *fight.session;
    const auto round = cast_at(session, "Mage", aura.number, "Bearer");
    check(rounds_laid(session, "Bearer", aura.effect, round) == 2 * level &&
              !effect_on(session, "Neighbour", aura.effect),
          std::string(aura.name) + " is laid on the one touched for 2 rounds a level");
    return fight;
}

void radius_protections_ward_those_within_a_square()
{
    for (const auto &aura : aura_spells)
    {
        const auto worst_thac0 = [&aura](std::string_view target, int alignment)
        {
            return worst_thac0_that_hits(
                [&](int thac0)
                {
                    auto foe = creature(50);
                    foe.alignment = alignment;
                    foe.thac0 = thac0;
                    auto fight = aura_fight(aura, creature(500), foe);
                    return blow_lands(*fight.session, "Foe", target);
                });
        };
        const auto hardest_save = [&aura](std::string_view target, int alignment)
        {
            return hardest_save_made(
                [&](int number)
                {
                    auto member = creature(500);
                    member.saving_throws.fill(number);
                    auto foe = caster(ClassSlot::magic_user, 5, {ray_of_enfeeblement});
                    foe.alignment = alignment;
                    auto fight = aura_fight(aura, member, foe);
                    return saves_against_ray(*fight.session, "Foe", target);
                });
        };
        const std::string name{aura.name};
        for (const std::string_view within : {"Bearer", "Neighbour"})
        {
            check(worst_thac0(within, aura.foe_alignment) == worst_thac0(within, true_neutral) - 2,
                  name + " takes 2 from blows at its bearer and at one beside it");
            check(hardest_save(within, aura.foe_alignment) ==
                      hardest_save(within, true_neutral) + 2,
                  name + " adds 2 to the saves of its bearer and of one beside it");
        }
        check(worst_thac0("Outsider", aura.foe_alignment) ==
                      worst_thac0("Outsider", true_neutral) &&
                  hardest_save("Outsider", aura.foe_alignment) ==
                      hardest_save("Outsider", true_neutral),
              name + " does nothing for one 2 squares from its bearer");
    }
}

// The mage casts Shield (19) on itself at its first turn, or ends that turn.
// Shield takes no time to cast, so either way the mage's turn is over.
Fight shield_fight(bool shielded, int armor_class, int saving_throw, const original::Combatant &orc)
{
    constexpr int level = 3;
    auto mage = caster(ClassSlot::magic_user, level, {19});
    mage.hit_points = mage.max_hit_points = 500;
    mage.armor_class = armor_class;
    mage.saving_throws.fill(saving_throw);
    auto fight =
        arrange({{"Mage", Side::party, {3, 3}, mage}, {"Orc", Side::opposition, {4, 3}, orc}}, 109);
    auto &session = *fight.session;
    until_turn_of(session, "Mage");
    const auto round = session.snapshot().round;
    submit(session, shielded ? cast_command(session, 19) : order(session, "end"));
    check(effect_on(session, "Mage", 17).has_value() == shielded &&
              (!shielded || rounds_laid(session, "Mage", 17, round) == 5 * level),
          "Shield is on its caster for 5 rounds a level");
    return fight;
}

// Shield (19): an Armor Class of 3 against blows from the front, unless the
// caster's own is better, and saves 1 better (effhndlr.pas, EffShield).
void shield_gives_armor_class_three_and_a_better_save()
{
    const auto worst_thac0 = [](bool shielded, int armor_class)
    {
        return worst_thac0_that_hits(
            [&](int thac0)
            {
                auto orc = creature(50);
                orc.thac0 = thac0;
                auto fight = shield_fight(shielded, armor_class, 20, orc);
                return blow_lands(*fight.session, "Orc", "Mage");
            });
    };
    check(worst_thac0(true, 10) == worst_thac0(false, 10) - 7,
          "Shield makes an Armor Class of 10 one of 3");
    check(worst_thac0(true, 1) == worst_thac0(false, 1),
          "Shield leaves an Armor Class better than 3 as it is");
    const auto hardest_save = [](bool shielded)
    {
        return hardest_save_made(
            [&](int number)
            {
                const auto orc = caster(ClassSlot::magic_user, 5, {ray_of_enfeeblement});
                auto fight = shield_fight(shielded, 10, number, orc);
                return saves_against_ray(*fight.session, "Orc", "Mage");
            });
    };
    check(hardest_save(true) == hardest_save(false) + 1, "Shield adds 1 to its caster's saves");
}

// Casts a spell that needs no aim and returns the round in which it went off.
unsigned cast_unaimed(rules::CombatSession &session, std::string_view caster_name, int spell)
{
    until_turn_of(session, caster_name);
    const int casts = logged(session, cast_line);
    auto round = session.snapshot().round;
    submit(session, cast_command(session, spell));
    while (logged(session, cast_line) == casts)
    {
        check(session.snapshot().round == round, "The spell goes off in the round it is begun");
        submit(session, order(session, "end"));
    }
    return round;
}

// The harm of the attacker's one blow at its next turn, which it then ends.
int blow(rules::CombatSession &session, std::string_view attacker, std::string_view target,
         std::string_view verb = "melee")
{
    until_turn_of(session, attacker);
    const int before = hit_points(session, target);
    submit(session, order(session, verb, target));
    if (actor_name(session) == attacker)
    {
        submit(session, order(session, "end"));
    }
    return before - hit_points(session, target);
}

// One whose blow always does this much, and lands but on a natural 1.
original::Combatant striker(int damage)
{
    auto c = victim(100);
    c.thac0 = -20;
    c.attacks[0] = {2, 1, 1, damage - 1};
    return c;
}

// Ray of Enfeeblement (33): a quarter off the damage of its target's blows for
// a round a level, unless it saves (effhndlr.pas, EffEnfeeble).
void ray_of_enfeeblement_takes_a_quarter_of_the_damage()
{
    constexpr int level = 3;
    const auto blows = [](const original::Combatant &orc)
    {
        // The mage acts first, so the ray weakens the first round's blow too.
        auto mage = caster(ClassSlot::magic_user, level, {ray_of_enfeeblement});
        mage.initiative_bonus = 10;
        auto fight = arrange({{"Mage", Side::party, {2, 3}, mage},
                              {"Orc", Side::opposition, {4, 3}, orc},
                              {"Guard", Side::party, {5, 3}, creature(500)}},
                             113);
        auto &session = *fight.session;
        cast_at(session, "Mage", ray_of_enfeeblement, "Orc");
        std::array<int, level + 1> damage{};
        for (auto &one : damage)
        {
            one = blow(session, "Orc", "Guard");
        }
        return damage;
    };
    check(blows(striker(12)) == std::array{9, 9, 9, 12},
          "Blows of 12 do 9 for a round a level, then 12 again");
    check(blows(striker(7)) == std::array{6, 6, 6, 7}, "The quarter of 7 taken off is 1");
    auto strong_willed = striker(12);
    strong_willed.saving_throws.fill(-20);
    check(blows(strong_willed) == std::array{12, 12, 12, 12}, "A save keeps the whole damage");
}

// What Cause Blindness (38) and Bestow Curse (44) do to the one touched
// (effhndlr.pas, EffBlind and EffBestowCurse).
struct Affliction
{
    std::string_view name;
    int number{}, effect{};
    // 0 for one that lasts until it is cured.
    int rounds_per_level{};
    int armor_class_worse{};
};

constexpr std::array<Affliction, 2> afflictions{{
    {"Cause Blindness", 38, 33, 0, 4},
    {"Bestow Curse", 44, 36, 10, 0},
}};

// The one a priest of level 5 touched with the affliction, as the fight
// leaves it.
original::Combatant touched_by(const Affliction &affliction, const original::Combatant &touched)
{
    constexpr int level = 5;
    auto priest = caster(ClassSlot::cleric, level, {affliction.number});
    priest.thac0 = -20;
    auto fight = arrange(
        {{"Priest", Side::party, {3, 3}, priest}, {"Orc", Side::opposition, {4, 3}, touched}}, 127);
    auto &session = *fight.session;
    const auto round = cast_at(session, "Priest", affliction.number, "Orc");
    if (effect_on(session, "Orc", affliction.effect))
    {
        const int laid = rounds_laid(session, "Orc", affliction.effect, round);
        check(affliction.rounds_per_level == 0
                  ? effect_on(session, "Orc", affliction.effect)->minutes == 0
                  : laid == level * affliction.rounds_per_level,
              std::string(affliction.name) + " lasts its time");
    }
    return left_by_fight(session, "Orc");
}

// A fight between the orc and a guard next to it, watched by a mage.
Fight duel(const original::Combatant &orc, const original::Combatant &guard)
{
    return arrange({{"Orc", Side::opposition, {4, 3}, orc},
                    {"Guard", Side::party, {5, 3}, guard},
                    {"Mage", Side::party, {4, 5}, caster(ClassSlot::magic_user, 5, {33})}},
                   135);
}

int worst_thac0_of_orc(original::Combatant orc)
{
    return worst_thac0_that_hits(
        [&orc](int thac0)
        {
            orc.thac0 = thac0;
            return blow_lands(*duel(orc, creature(500)).session, "Orc", "Guard");
        });
}

int worst_thac0_against_orc(const original::Combatant &orc)
{
    return worst_thac0_that_hits(
        [&orc](int thac0)
        {
            auto guard = creature(500);
            guard.thac0 = thac0;
            return blow_lands(*duel(orc, guard).session, "Guard", "Orc");
        });
}

int hardest_save_of_orc(original::Combatant orc)
{
    return hardest_save_made(
        [&orc](int number)
        {
            orc.saving_throws.fill(number);
            return saves_against_ray(*duel(orc, creature(500)).session, "Mage", "Orc");
        });
}

void blindness_and_curses_take_four()
{
    for (const auto &affliction : afflictions)
    {
        const std::string name{affliction.name};
        const auto afflicted = touched_by(affliction, victim());
        const auto spared = touched_by(affliction, resolute());
        check(std::ranges::find(afflicted.effects, affliction.effect, &original::Effect::code) !=
                  afflicted.effects.end(),
              name + " takes hold on a failed save, and outlasts the fight");
        check(spared.effects.empty(), "A save keeps " + name + " off");
        check(worst_thac0_of_orc(afflicted) == worst_thac0_of_orc(victim()) - 4,
              name + " takes 4 from attack rolls");
        check(worst_thac0_against_orc(afflicted) ==
                  worst_thac0_against_orc(victim()) + affliction.armor_class_worse,
              name + " worsens Armor Class by " + std::to_string(affliction.armor_class_worse));
        check(hardest_save_of_orc(afflicted) == hardest_save_of_orc(victim()) - 4,
              name + " takes 4 from saving throws");
    }
}

// Prayer (42): within 6 squares of the priest, its own side's attacks and
// saves are 1 better and the other side's 1 worse (effhndlr.pas, EffPrayer).
// The friend is of the priest's side and the foe of the other.
struct PrayerScene
{
    bool prays{};
    Side priests_side{};
    // The column the friend and the foe stand in, the priest being in the first.
    int column{};
};

Fight prayer_fight(const PrayerScene &scene, const original::Combatant &member,
                   const original::Combatant &foe)
{
    constexpr int level = 5, prayer = 42, remove_curse = 43, prayer_effect = 49;
    const auto other_side = scene.priests_side == Side::party ? Side::opposition : Side::party;
    auto fight = arrange({{"Priest",
                           scene.priests_side,
                           {0, 3},
                           caster(ClassSlot::cleric, level, {prayer, remove_curse})},
                          {"Friend", scene.priests_side, {scene.column, 3}, member},
                          {"Foe", other_side, {scene.column, 4}, foe}},
                         137);
    auto &session = *fight.session;
    if (scene.prays)
    {
        const auto round = cast_unaimed(session, "Priest", prayer);
        check(rounds_laid(session, "Priest", prayer_effect, round) == level,
              "Prayer lasts a round a level");
    }
    else
    {
        // As long to cast, and nothing to lift.
        cast_at(session, "Priest", remove_curse, "Priest");
    }
    return fight;
}

int worst_thac0_in_prayer(const PrayerScene &scene, bool friend_attacks)
{
    return worst_thac0_that_hits(
        [&](int thac0)
        {
            auto attacker = creature(500);
            attacker.thac0 = thac0;
            const auto defender = creature(500);
            auto fight = friend_attacks ? prayer_fight(scene, attacker, defender)
                                        : prayer_fight(scene, defender, attacker);
            return friend_attacks ? blow_lands(*fight.session, "Friend", "Foe")
                                  : blow_lands(*fight.session, "Foe", "Friend");
        });
}

int hardest_save_in_prayer(const PrayerScene &scene, bool friend_saves)
{
    return hardest_save_made(
        [&](int number)
        {
            auto saver = creature(500);
            saver.saving_throws.fill(number);
            const auto prober = caster(ClassSlot::magic_user, 5, {ray_of_enfeeblement});
            auto fight = friend_saves ? prayer_fight(scene, saver, prober)
                                      : prayer_fight(scene, prober, saver);
            return friend_saves ? saves_against_ray(*fight.session, "Foe", "Friend")
                                : saves_against_ray(*fight.session, "Friend", "Foe");
        });
}

void prayer_helps_its_side_and_hinders_the_other()
{
    constexpr int near = 4, too_far = 7;
    for (const auto side : {Side::party, Side::opposition})
    {
        for (const int column : {near, too_far})
        {
            const PrayerScene praying{true, side, column}, silent{false, side, column};
            const int help = column == near ? 1 : 0;
            check(worst_thac0_in_prayer(praying, true) ==
                          worst_thac0_in_prayer(silent, true) + help &&
                      hardest_save_in_prayer(praying, true) ==
                          hardest_save_in_prayer(silent, true) + help,
                  "Prayer adds 1 to its own side's attacks and saves within 6 squares");
            check(worst_thac0_in_prayer(praying, false) ==
                          worst_thac0_in_prayer(silent, false) - help &&
                      hardest_save_in_prayer(praying, false) ==
                          hardest_save_in_prayer(silent, false) - help,
                  "Prayer takes 1 from the other side's attacks and saves within 6 squares");
        }
    }
}

// Blink (45): its caster cannot be singled out before it has acted in the
// round, for a round a level (effhndlr.pas, EffBlinking). The early orc always
// acts before the mage and the late one after it.
void blink_hides_its_caster_until_it_acts()
{
    constexpr int level = 3, blink = 45, blinking = 37;
    auto early = striker(1);
    early.initiative_bonus = 14;
    auto mage = caster(ClassSlot::magic_user, level, {blink});
    mage.initiative_bonus = 7;
    auto fight = arrange({{"Mage", Side::party, {3, 3}, mage},
                          {"Early orc", Side::opposition, {4, 2}, early},
                          {"Late orc", Side::opposition, {4, 4}, striker(1)}},
                         139);
    auto &session = *fight.session;
    until_turn_of(session, "Early orc");
    check(offered(session, "melee", "Mage").has_value(), "The mage can be struck at first");
    const auto round = cast_unaimed(session, "Mage", blink);
    check(rounds_laid(session, "Mage", blinking, round) == level, "Blink lasts a round a level");
    for (unsigned later = 1; later < level; ++later)
    {
        until_round(session, round + later);
        until_turn_of(session, "Early orc");
        check(!offered(session, "melee", "Mage"), "Blinking, it cannot be struck before it acts");
        until_turn_of(session, "Mage");
        if (later == 1)
        {
            // Still acting, it steps away from both orcs unharmed.
            const int before = hit_points(session, "Mage");
            submit(session, order(session, "move", {}, rules::Cell{2, 3}));
            check(hit_points(session, "Mage") == before, "No one strikes it as it leaves");
            submit(session, order(session, "move", {}, rules::Cell{3, 3}));
        }
        until_turn_of(session, "Late orc");
        check(offered(session, "melee", "Mage").has_value(), "It can once it has acted");
    }
    until_round(session, round + level);
    until_turn_of(session, "Early orc");
    check(offered(session, "melee", "Mage").has_value(), "Blink over, it can be struck at once");
}

constexpr int invisibility = 30, invisible = 25, detect_invisibility = 29, sees_invisible = 24;

// Invisibility (30) hides the one touched from all but those who see the
// invisible, as Detect Invisibility (29) lets its caster for 5 rounds a level
// (effhndlr.pas, EffInvisible).
void invisibility_hides_from_all_but_the_seeing()
{
    constexpr int level = 3;
    auto fight = arrange(
        {{"Mage", Side::party, {3, 2}, caster(ClassSlot::magic_user, level, {invisibility})},
         {"Friend", Side::party, {3, 3}, creature(50)},
         {"Witch",
          Side::opposition,
          {4, 3},
          caster(ClassSlot::magic_user, level, {detect_invisibility})},
         {"Orc", Side::opposition, {4, 4}, creature(50)}},
        149);
    auto &session = *fight.session;
    until_turn_of(session, "Orc");
    check(offered(session, "melee", "Friend").has_value(), "The friend can be struck at first");
    cast_at(session, "Mage", invisibility, "Friend");
    check(effect_on(session, "Friend", invisible)->minutes == 0 &&
              !effect_on(session, "Mage", invisible),
          "Invisibility is on the one touched, until something ends it");
    until_round(session, measured_round);
    until_turn_of(session, "Witch");
    check(!offered(session, "melee", "Friend") && offered(session, "melee", "Mage"),
          "The witch cannot strike the invisible friend, but can the mage");
    const auto round = cast_unaimed(session, "Witch", detect_invisibility);
    check(rounds_laid(session, "Witch", sees_invisible, round) == 5 * level &&
              !effect_on(session, "Orc", sees_invisible),
          "Detect Invisibility is on its caster for 5 rounds a level");
    until_round(session, round + 1);
    until_turn_of(session, "Orc");
    check(!offered(session, "melee", "Friend"), "The orc still cannot strike the friend");
    until_turn_of(session, "Witch");
    check(offered(session, "melee", "Friend").has_value(), "The witch now can");
}

// An invisible creature is 4 harder to hit even for one that sees it.
void invisibility_takes_four_from_blows_at_it()
{
    const auto worst_thac0 = [](std::string_view hidden)
    {
        return worst_thac0_that_hits(
            [&](int thac0)
            {
                auto seer = creature(50);
                seer.thac0 = thac0;
                seer.effects.assign(1, {sees_invisible, 0, 5, false});
                auto fight = arrange({{"Mage",
                                       Side::party,
                                       {3, 3},
                                       caster(ClassSlot::magic_user, 3, {invisibility})},
                                      {"Friend", Side::party, {3, 4}, creature(500)},
                                      {"Bystander", Side::party, {3, 2}, creature(500)},
                                      {"Seer", Side::opposition, {4, 4}, seer}},
                                     151);
                auto &session = *fight.session;
                cast_at(session, "Mage", invisibility, hidden);
                return blow_lands(session, "Seer", "Friend");
            });
    };
    const int unseen = worst_thac0("Friend"), seen = worst_thac0("Bystander");
    check(unseen == seen - 4, "An invisible creature is 4 harder to hit" + compared(unseen, seen));
}

// Attacking or casting ends Invisibility (fxengine.pas, AttackRoll; magic.pas,
// CastSpell).
void acting_ends_invisibility()
{
    auto fight = arrange({{"Mage",
                           Side::party,
                           {3, 3},
                           caster(ClassSlot::magic_user, 3, {invisibility, invisibility, 19})},
                          {"Friend", Side::party, {3, 4}, creature(50)},
                          {"Orc", Side::opposition, {4, 4}, creature(500)}},
                         157);
    auto &session = *fight.session;
    cast_at(session, "Mage", invisibility, "Friend");
    check(effect_on(session, "Friend", invisible).has_value(), "The friend is invisible");
    blow(session, "Friend", "Orc");
    check(!effect_on(session, "Friend", invisible), "Its blow, landing or not, ends that");
    cast_at(session, "Mage", invisibility, "Mage");
    check(effect_on(session, "Mage", invisible).has_value(), "The mage is invisible");
    constexpr int shield = 19;
    cast_unaimed(session, "Mage", shield);
    check(!effect_on(session, "Mage", invisible), "Its next spell ends that");
}

// Invisibility, 10' Radius (50): all within a square of the caster, each of
// whom then has Invisibility of its own.
void invisibility_radius_hides_those_beside_the_caster()
{
    constexpr int radius_spell = 50;
    auto fight =
        arrange({{"Mage", Side::party, {3, 3}, caster(ClassSlot::magic_user, 5, {radius_spell})},
                 {"Friend", Side::party, {3, 4}, creature(50)},
                 {"Outsider", Side::party, {3, 5}, creature(50)},
                 {"Orc", Side::opposition, {4, 5}, creature(500)}},
                163);
    auto &session = *fight.session;
    cast_at_cell(session, "Mage", radius_spell, {3, 3});
    check(effect_on(session, "Mage", invisible) && effect_on(session, "Friend", invisible) &&
              !effect_on(session, "Outsider", invisible),
          "The caster and the one beside it are invisible, and not one 2 squares away");
    until_round(session, measured_round);
    until_turn_of(session, "Orc");
    check(!offered(session, "melee", "Friend") && offered(session, "melee", "Outsider"),
          "The orc can strike only the one left out");
    blow(session, "Friend", "Orc");
    check(!effect_on(session, "Friend", invisible) && effect_on(session, "Mage", invisible),
          "The friend's blow ends its own invisibility and not the mage's");
}

// Protection from Normal Missiles (54): no harm from a weapon without a plus
// shot from afar, and the whole of it from a magic one or a blow
// (effhndlr.pas, EffProtNormalMissiles).
void protection_from_normal_missiles_stops_plain_ones()
{
    constexpr int level = 5, spell = 54, warded_effect = 41;
    const auto harm = [](std::string_view warded, int plus, bool shoots)
    {
        auto orc = striker(5);
        orc.weapon_type = 42;
        if (shoots)
        {
            orc.missile = archer(0).missile;
            orc.striker = original::StrikingItem{.plus = plus};
        }
        rules::Cell stands{4, 3};
        if (shoots)
        {
            stands.x = 7;
        }
        auto fight =
            arrange({{"Mage", Side::party, {2, 3}, caster(ClassSlot::magic_user, level, {spell})},
                     {"Guard", Side::party, {3, 3}, creature(100)},
                     {"Orc", Side::opposition, stands, orc}},
                    167);
        auto &session = *fight.session;
        const auto round = cast_at(session, "Mage", spell, warded);
        check(rounds_laid(session, warded, warded_effect, round) == 10 * level,
              "Protection from Normal Missiles lasts 10 rounds a level");
        return blow(session, "Orc", "Guard", shoots ? "ranged" : "melee");
    };
    check(harm("Mage", 0, true) == 5, "An arrow harms one not warded");
    check(harm("Guard", 0, true) == 0, "A plain arrow does the warded no harm");
    check(harm("Guard", 1, true) == 5, "An arrow +1 does");
    check(harm("Guard", 0, false) == 5, "So does a blow");
}

// How often the attacker has struck, landing or not.
int strikes_by(const rules::CombatSession &session, std::string_view attacker)
{
    return logged(session, hit_line, attacker) + logged(session, miss_line, attacker);
}

constexpr int slow = 55, slowed = 42, hasted = 39;

// Slow (55): as many of the caster's enemies as it has levels, the nearest to
// the aim first, move and strike at half their rate for 3 rounds and one a
// level (magic.pas, HasteSlowLogic; effhndlr.pas, EffSlowed).
void slow_halves_the_nearest_enemies()
{
    constexpr int level = 2;
    auto double_striker = striker(1);
    double_striker.attacks[0].rate_per_two_rounds = 4;
    const auto single_striker = striker(1);
    auto fight =
        arrange({{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, level, {slow})},
                 {"Guard", Side::party, {4, 4}, creature(500)},
                 {"Near", Side::opposition, {5, 3}, double_striker},
                 {"Next", Side::opposition, {5, 4}, single_striker},
                 {"Third", Side::opposition, {5, 5}, double_striker}},
                173);
    auto &session = *fight.session;
    const auto round = cast_at_cell(session, "Mage", slow, {5, 3});
    check(rounds_laid(session, "Near", slowed, round) == 3 + level &&
              rounds_laid(session, "Next", slowed, round) == 3 + level,
          "Slow takes the two nearest enemies for 3 rounds and one a level");
    check(!effect_on(session, "Third", slowed) && !effect_on(session, "Guard", slowed),
          "It takes no more enemies than the caster's level, and none of its own side");
    until_round(session, measured_round);
    while (session.snapshot().round < measured_round + 2)
    {
        const auto actor = actor_name(session);
        const auto strike = offered(session, "melee", "Guard");
        submit(session, strike ? *strike : order(session, "end"));
        if (strike && actor_name(session) == actor && !offered(session, "melee", "Guard"))
        {
            submit(session, order(session, "end"));
        }
    }
    check(strikes_by(session, "Third") == 4, "One not slowed strikes twice a round");
    check(strikes_by(session, "Near") == 2, "Slowed, it strikes once a round");
    check(strikes_by(session, "Next") == 1,
          "One with a single blow a round strikes every other round");
    until_turn_of(session, "Near");
    const int slow_movement = view_of(session, "Near").movement_feet;
    until_turn_of(session, "Third");
    check(slow_movement * 2 == view_of(session, "Third").movement_feet,
          "Slowed, it moves half as far");
}

// Slow on a hasted creature only ends its Haste, and counts among those the
// caster's level lets it take (magic.pas, HasteSlowLogic).
void slow_only_ends_a_haste()
{
    constexpr int level = 1;
    auto quick = creature(100);
    quick.effects.assign(1, {hasted, 50, 5, false});
    auto fight =
        arrange({{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, level, {slow})},
                 {"Quick", Side::opposition, {5, 3}, quick},
                 {"Orc", Side::opposition, {5, 4}, creature(100)}},
                179);
    auto &session = *fight.session;
    cast_at_cell(session, "Mage", slow, {5, 3});
    check(!effect_on(session, "Quick", hasted) && !effect_on(session, "Quick", slowed),
          "The hasted creature loses its Haste and is not slowed");
    check(!effect_on(session, "Orc", slowed), "It was the one creature a level 1 caster takes");
}

constexpr int enlarge = 12, reduce = 13, enlarged = 12, strengthened = 38;

// Reduce (13) does nothing to one that saves or was never enlarged
// (magic.pas, SpellReduce).
void reduce_fails_on_a_save_or_with_no_enlarge()
{
    constexpr int level = 4;
    const auto strength_after = [](std::string_view target, const original::Combatant &member)
    {
        auto fighter = member;
        fighter.strength = fighter.natural_strength = 16;
        auto fight = arrange(
            {{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, level, {enlarge})},
             {"Fighter", Side::party, {1, 3}, fighter},
             {"Squire", Side::party, {1, 4}, fighter},
             {"Witch", Side::opposition, {4, 3}, caster(ClassSlot::magic_user, level, {reduce})}},
            181);
        auto &session = *fight.session;
        cast_at(session, "Mage", enlarge, "Fighter");
        const int unaffected = logged(session, "{name} is unaffected.");
        cast_at(session, "Witch", reduce, target);
        const bool refused = logged(session, "{name} is unaffected.") > unaffected;
        const auto numbers = left_by_fight(session, target);
        return std::tuple{refused, numbers.strength, numbers.exceptional_strength};
    };
    check(strength_after("Fighter", resolute()) == std::tuple{true, 18, 76},
          "One that saves keeps its Enlarge and its Strength of 18/76");
    check(strength_after("Fighter", victim()) == std::tuple{false, 16, 0},
          "One that fails goes back to its own Strength");
    check(strength_after("Squire", victim()) == std::tuple{true, 16, 0},
          "One never enlarged is unaffected");
}

constexpr int snake_charm = 27;

bool charmed(const rules::CombatSession &session, std::string_view name)
{
    constexpr int snake_charmed = 51;
    const bool carries = effect_on(session, name, snake_charmed).has_value();
    check(carries == (view_of(session, name).status == "helpless"),
          "A charmed snake is helpless, and no other");
    return carries;
}

// Snake Charm (27): the snakes of either side in the order of the field, each
// one the caster's Hit Points still pay for (magic.pas, SpellSnakeCharm).
void snake_charm_spends_the_casters_hit_points()
{
    const auto snake = [](int points)
    {
        auto c = creature(points);
        c.creature_type = 14;
        return c;
    };
    // The cleric has 30 Hit Points.
    auto fight =
        arrange({{"Cleric", Side::party, {0, 3}, caster(ClassSlot::cleric, 3, {snake_charm})},
                 {"Python", Side::opposition, {5, 1}, snake(20)},
                 {"Cobra", Side::opposition, {5, 3}, snake(15)},
                 {"Pet asp", Side::party, {1, 5}, snake(10)},
                 {"Viper", Side::opposition, {5, 5}, snake(1)},
                 {"Orc", Side::opposition, {5, 7}, creature(1)}},
                191);
    auto &session = *fight.session;
    cast_unaimed(session, "Cleric", snake_charm);
    check(charmed(session, "Python"), "The first snake costs 20 of the cleric's 30 Hit Points");
    check(!charmed(session, "Cobra"), "The 10 left do not pay for a snake of 15");
    check(charmed(session, "Pet asp"), "They pay for one of 10, of the cleric's own side");
    check(!charmed(session, "Viper"), "Nothing is left for the last");
    check(!charmed(session, "Orc"), "An orc is no snake");
}

// Secret of the Silver Blades knows a snake by its record's flags, not its
// creature type (its SpellSnakeCharm).
void secret_knows_snakes_by_their_flags()
{
    auto flagged = creature(5), typed = creature(5);
    flagged.traits = original::trait::snake;
    typed.creature_type = 14;
    auto fight =
        arrange({{"Cleric", Side::party, {0, 3}, caster(ClassSlot::cleric, 3, {snake_charm})},
                 {"Flagged", Side::opposition, {5, 1}, flagged},
                 {"Typed", Side::opposition, {5, 5}, typed}},
                193, GoldBoxGame::secret_of_the_silver_blades);
    auto &session = *fight.session;
    cast_unaimed(session, "Cleric", snake_charm);
    check(charmed(session, "Flagged") && !charmed(session, "Typed"),
          "Only the creature whose flags call it a snake is charmed");
}

constexpr int cure_blindness = 37, remove_curse = 43, blind = 33, cursed = 36;

// Cure Blindness (37) and Remove Curse (43) in a fight each take their own
// condition and leave the other.
void cures_in_a_fight_take_their_own_condition()
{
    struct Cure
    {
        int spell{}, takes{}, leaves{};
    };

    static constexpr std::array<Cure, 2> cures{
        {{cure_blindness, blind, cursed}, {remove_curse, cursed, blind}}};
    for (const auto &cure : cures)
    {
        auto sufferer = creature(50);
        sufferer.effects = {{blind, 0, 5, false}, {cursed, 100, 5, false}};
        auto fight =
            arrange({{"Cleric", Side::party, {3, 3}, caster(ClassSlot::cleric, 5, {cure.spell})},
                     {"Sufferer", Side::party, {3, 4}, sufferer},
                     {"Orc", Side::opposition, {7, 7}, creature(50)}},
                    197);
        auto &session = *fight.session;
        cast_at(session, "Cleric", cure.spell, "Sufferer");
        check(!effect_on(session, "Sufferer", cure.takes) &&
                  effect_on(session, "Sufferer", cure.leaves),
              "Spell " + std::to_string(cure.spell) + " cures its own condition only");
    }
}

// The drinker of a readied potion of this power uses it at its turn, among
// numbers it already fights with.
Fight drink_in_a_fight(int power, original::Combatant drinker, std::uint64_t seed)
{
    original::UsableItem potion;
    potion.readied = potion.identified = true;
    potion.slot = 14;
    potion.spells = {power, 0, 0};
    potion.charges = 1;
    drinker.items.assign(1, potion);
    auto fight = arrange({{"Drinker", Side::party, {3, 3}, drinker},
                          {"Orc", Side::opposition, {7, 7}, creature(50)}},
                         seed);
    auto &session = *fight.session;
    until_turn_of(session, "Drinker");
    submit(session, order(session, "use"));
    check(left_by_fight(session, "Drinker").items.empty(), "The potion is drunk");
    return fight;
}

// A Potion of Speed (57) hastes for 5d4 rounds, or only cures a Slow
// (magic.pas, SpellPotionOfSpeed and CalcSpellDuration).
void a_potion_of_speed_hastes_or_cures_slow()
{
    constexpr int speed = 57;
    // It drinks before the orc acts, so no round has ended since.
    auto drinker = creature(50);
    drinker.initiative_bonus = 10;
    int shortest = 20, longest = 5;
    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        const auto fight = drink_in_a_fight(speed, drinker, seed);
        const int rounds = rounds_laid(*fight.session, "Drinker", hasted, 1);
        check(rounds >= 5 && rounds <= 20, "Speed lasts 5d4 rounds: " + std::to_string(rounds));
        shortest = std::min(shortest, rounds);
        longest = std::max(longest, rounds);
    }
    check(shortest <= 7 && longest >= 18, "The five dice are rolled" + compared(longest, shortest));
    drinker.effects.assign(1, {slowed, 50, 5, false});
    const auto cured = drink_in_a_fight(speed, drinker, 1);
    check(!effect_on(*cured.session, "Drinker", slowed) &&
              !effect_on(*cured.session, "Drinker", hasted),
          "On one slowed it takes the Slow away and does not haste");
}

// A Potion of Giant Strength (59) gives a Strength of 21: 4 on attack rolls
// and 9 on damage for one of Strength 10 (charhlp.pas, StrToHitAdjust and
// StrDamageAdjust).
void a_potion_of_giant_strength_gives_21()
{
    constexpr int giant_strength = 59;
    auto drinker = creature(50);
    drinker.strength_counts = true;
    const auto fight = drink_in_a_fight(giant_strength, drinker, 199);
    const auto strong = left_by_fight(*fight.session, "Drinker");
    check(strong.strength == 21 && strong.thac0 == drinker.thac0 - 4 &&
              strong.attacks[0].modifier == drinker.attacks[0].modifier + 9,
          "Strength 21 hits 4 better and does 9 more");
}

// From here on, spells cast in camp and what the next fight starts with.

constexpr auto pool = GoldBoxGame::pool_of_radiance;
constexpr auto curse = GoldBoxGame::curse_of_the_azure_bonds;

// A human of this class with a Strength of 10, at this level of it, who has
// these spells prepared.
rules::CharacterSheet member_of(GoldBoxGame game, std::string profession, ClassSlot slot, int level,
                                const std::vector<int> &spells = {})
{
    const auto creation = original::character_rules(original::default_aging, game);
    RandomState random{211};
    rules::CharacterDraft draft;
    draft.race = "human";
    draft.gender = "male";
    draft.character_class = std::move(profession);
    draft.alignment = "neutral_good";
    draft.name = "Aldo";
    creation->roll_in_place(draft, random);
    auto sheet = creation->evaluate(draft, rules::NameRequirement::required);
    sheet.base[rules::Ability::strength] = sheet.scores[rules::Ability::strength] = 10;
    sheet.original->exceptional_strength = 0;
    sheet.original->class_levels[static_cast<std::size_t>(slot)] = sheet.level = level;
    for (const int spell : spells)
    {
        sheet.prepared_spells.push_back(original::spell_id(spell));
    }
    return sheet;
}

rules::VitalState unhurt(const rules::CharacterSheet &sheet)
{
    return {sheet.hit_points, false, {}, {}};
}

// A member's state as a fight left it, with these conditions.
rules::VitalState left_with(const rules::CharacterSheet &sheet,
                            std::vector<original::Effect> conditions)
{
    original::Combatant numbers;
    numbers.effects = std::move(conditions);
    return {sheet.hit_points, false, numbers.encode(), {}};
}

std::optional<original::Effect> condition_of(const rules::CharacterSheet &sheet,
                                             const rules::VitalState &state, int code)
{
    const auto carried =
        original::carried_state(state.resources, original::game_of(sheet.identity));
    const auto found = std::ranges::find(carried.conditions, code, &original::Effect::code);
    return found == carried.conditions.end() ? std::nullopt : std::optional{*found};
}

// The member's numbers as its next fight starts from this state.
original::Combatant next_fight_of(const rules::CharacterSheet &sheet,
                                  const rules::VitalState &state)
{
    const auto module = module_for(original::game_of(sheet.identity));
    rules::Participant member;
    member.id = 1;
    member.name = "Aldo";
    member.definition = "member";
    member.side = Side::party;
    member.cell = {1, 1};
    member.character_profile = module->character_profile(sheet, {}).data;
    member.state = state;
    rules::Participant foe;
    foe.id = 2;
    foe.name = "Kobold";
    foe.definition = "monster";
    foe.side = Side::opposition;
    foe.cell = {6, 6};
    foe.character_profile = creature(5).encode();
    rules::Encounter encounter;
    encounter.battlefield = {8, 8, std::vector<rules::Terrain>(64, rules::Terrain::open)};
    encounter.participants = {member, foe};
    return left_by_fight(*module->create(std::move(encounter), 71), "Aldo");
}

std::string cast_action(int spell)
{
    return "cast:" + original::spell_id(spell);
}

bool offers_in_camp(const rules::CharacterSheet &sheet, const rules::VitalState &state, int spell)
{
    const auto actions = module_for(original::game_of(sheet.identity))->camp_actions(sheet, state);
    return std::ranges::find(actions, cast_action(spell), &rules::CampAction::id) != actions.end();
}

// Casts the caster's only copy of the spell in camp, which is then spent.
void cast_in_camp(const rules::CharacterSheet &user, rules::VitalState &user_state,
                  const rules::CharacterSheet &target, rules::VitalState &target_state, int spell,
                  std::uint64_t seed = 223)
{
    const auto module = module_for(original::game_of(user.identity));
    RandomState random{seed};
    check(offers_in_camp(user, user_state, spell),
          "Camp offers spell " + std::to_string(spell) + " to one who has it prepared");
    module->use_camp_action(user, user_state, target, target_state, cast_action(spell), random);
    check(!offers_in_camp(user, user_state, spell), "The one copy is spent");
}

// A spell cast in camp for the next fight: its effect and how long that lasts
// at level 5 (0: until something ends it).
struct CampWard
{
    int number{};
    ClassSlot caster{};
    int effect{}, minutes{};
    bool on_caster{};
};

constexpr std::array<CampWard, 13> camp_wards{{
    {6, ClassSlot::cleric, 8, 15, false},
    {7, ClassSlot::cleric, 9, 15, false},
    {8, ClassSlot::cleric, 10, 50, false},
    {24, ClassSlot::cleric, 20, 50, false},
    {16, ClassSlot::magic_user, 8, 10, false},
    {17, ClassSlot::magic_user, 9, 10, false},
    {19, ClassSlot::magic_user, 17, 25, true},
    {29, ClassSlot::magic_user, sees_invisible, 25, true},
    {30, ClassSlot::magic_user, invisible, 0, false},
    {45, ClassSlot::magic_user, 37, 5, true},
    {52, ClassSlot::magic_user, 45, 10, false},
    {53, ClassSlot::magic_user, 46, 10, false},
    {54, ClassSlot::magic_user, 41, 50, false},
}};

rules::CharacterSheet camp_caster(GoldBoxGame game, ClassSlot slot, int level, int spell)
{
    return member_of(game, slot == ClassSlot::cleric ? "cleric" : "magic_user", slot, level,
                     {spell});
}

// The wards cast in camp are on their target, or on their caster, as the next
// fight starts (magic.pas, NoncombatCastTargetMenu).
void wards_cast_in_camp_start_the_next_fight()
{
    constexpr int level = 5;
    const auto fighter = member_of(pool, "fighter", ClassSlot::fighter, 1);
    for (const auto &ward : camp_wards)
    {
        const std::string name = "Spell " + std::to_string(ward.number);
        const auto user = camp_caster(pool, ward.caster, level, ward.number);
        auto own = unhurt(user), others = unhurt(fighter);
        cast_in_camp(user, own, fighter, others, ward.number);
        const auto on_user = condition_of(user, own, ward.effect);
        const auto on_other = condition_of(fighter, others, ward.effect);
        const auto &laid = ward.on_caster ? on_user : on_other;
        check(laid && laid->minutes == ward.minutes, name + " lasts its time");
        check(!(ward.on_caster ? on_other : on_user), name + " is on no one else");
        const auto numbers =
            ward.on_caster ? next_fight_of(user, own) : next_fight_of(fighter, others);
        check(std::ranges::find(numbers.effects, ward.effect, &original::Effect::code) !=
                  numbers.effects.end(),
              name + " starts the next fight");
    }
}

// Invisibility, 10' Radius (50) in camp takes the whole living party.
void invisibility_radius_in_camp_takes_the_party()
{
    constexpr int radius_spell = 50;
    const auto mage = camp_caster(pool, ClassSlot::magic_user, 5, radius_spell);
    const auto fighter = member_of(pool, "fighter", ClassSlot::fighter, 1);
    auto own = unhurt(mage), living = unhurt(fighter), dead = unhurt(fighter);
    dead.dead = true;
    dead.hit_points = 0;
    std::vector<rules::CampTarget> party{{mage, own}, {fighter, living}, {fighter, dead}};
    RandomState random{227};
    module_for(pool)->use_party_camp_action(mage, own, party, cast_action(radius_spell), random);
    check(condition_of(mage, own, invisible) && condition_of(fighter, living, invisible) &&
              !condition_of(fighter, dead, invisible),
          "The caster and the living are invisible");
    check(!offers_in_camp(mage, own, radius_spell), "The one copy is spent");
}

// Cure Disease (39) in camp takes the disease, what it wasted and the
// helplessness it brought, in Pool of Radiance rot too, and nothing else
// (magic.pas, RemoveDiseaseEffects).
void cure_disease_cures_in_camp()
{
    constexpr int cure_disease = 39, diseased = 34, wasting_strength = 43, wasting_hit_points = 44,
                  helpless = 31, rot = 50, mummy_rot = 57;
    for (const auto game : {pool, curse})
    {
        std::vector<int> taken{diseased, wasting_strength, wasting_hit_points, helpless};
        if (game == pool)
        {
            taken.insert(taken.end(), {rot, mummy_rot});
        }
        std::vector<original::Effect> conditions{{blind, 0, 5, false},
                                                 {original::strength_wasted, 0, 4, false}};
        for (const int code : taken)
        {
            conditions.push_back({code, 0, 5, false});
        }
        const auto cleric = camp_caster(game, ClassSlot::cleric, 5, cure_disease);
        const auto fighter = member_of(game, "fighter", ClassSlot::fighter, 1);
        auto own = unhurt(cleric), sick = left_with(fighter, conditions);
        check(next_fight_of(fighter, sick).strength == 6, "The disease has wasted 4 of Strength");
        cast_in_camp(cleric, own, fighter, sick, cure_disease);
        for (const int code : taken)
        {
            check(!condition_of(fighter, sick, code),
                  "Cure Disease takes condition " + std::to_string(code));
        }
        check(next_fight_of(fighter, sick).strength == 10, "The Strength it wasted comes back");
        check(condition_of(fighter, sick, blind).has_value(), "Blindness is no disease");
    }
}

// Remove Curse (43) in camp lifts a Bestow Curse and nothing else.
void remove_curse_lifts_a_bestowed_curse_in_camp()
{
    const auto cleric = camp_caster(pool, ClassSlot::cleric, 5, remove_curse);
    const auto fighter = member_of(pool, "fighter", ClassSlot::fighter, 1);
    auto own = unhurt(cleric);
    auto accursed = left_with(fighter, {{blind, 0, 5, false}, {cursed, 50, 5, false}});
    cast_in_camp(cleric, own, fighter, accursed, remove_curse);
    check(!condition_of(fighter, accursed, cursed) && condition_of(fighter, accursed, blind),
          "The curse is lifted, and the blindness stays");
}

// Strength (35) in camp adds a die by class to its target's Strength in the
// next fight, a fighter's past 18 by ten points of exceptional Strength each,
// and ends after an hour a level (magic.pas, SpellStrength).
void strength_cast_in_camp_lasts_an_hour_a_level()
{
    constexpr int strength_spell = 35, level = 3;

    struct Target
    {
        std::string_view profession;
        ClassSlot slot{};
        int own{}, die{};
    };

    static constexpr std::array<Target, 4> targets{{{"fighter", ClassSlot::fighter, 10, 8},
                                                    {"cleric", ClassSlot::cleric, 10, 6},
                                                    {"magic_user", ClassSlot::magic_user, 10, 4},
                                                    {"fighter", ClassSlot::fighter, 18, 8}}};
    const auto mage = camp_caster(pool, ClassSlot::magic_user, level, strength_spell);
    const auto module = module_for(pool);
    for (const auto &target : targets)
    {
        auto member = member_of(pool, std::string(target.profession), target.slot, 1);
        member.base[rules::Ability::strength] = member.scores[rules::Ability::strength] =
            target.own;
        int least = 100, most = 0;
        for (std::uint64_t seed = 1; seed <= 60; ++seed)
        {
            auto own = unhurt(mage), strong = unhurt(member);
            cast_in_camp(mage, own, member, strong, strength_spell, seed);
            const auto numbers = next_fight_of(member, strong);
            const int added = numbers.strength - target.own + numbers.exceptional_strength / 10;
            least = std::min(least, added);
            most = std::max(most, added);
        }
        check(least == 1 && most == target.die, "Strength adds a d" + std::to_string(target.die) +
                                                    " to a " + std::string(target.profession) +
                                                    compared(most, least));

        auto own = unhurt(mage), strong = unhurt(member);
        cast_in_camp(mage, own, member, strong, strength_spell);
        constexpr std::uint64_t lasting = 60 * level;
        module->pass_time(strong, member, 0, lasting - 1);
        check(condition_of(member, strong, strengthened).has_value(),
              "Strength lasts to its last minute");
        module->pass_time(strong, member, lasting - 1, lasting);
        const auto numbers = next_fight_of(member, strong);
        check(numbers.strength == target.own && numbers.exceptional_strength == 0,
              "The next fight has the member's own Strength again" +
                  compared(numbers.strength, target.own));
    }
}

// Reduce (13) in camp takes an Enlarge from one that fails its saving throw
// against spells (magic.pas, SpellReduce).
void reduce_in_camp_takes_an_enlarge_on_a_failed_save()
{
    const auto mage = camp_caster(pool, ClassSlot::magic_user, 4, reduce);
    const auto reduced = [&mage](int saving_throw)
    {
        auto fighter = member_of(pool, "fighter", ClassSlot::fighter, 1);
        fighter.original->saving_throws.fill(saving_throw);
        auto own = unhurt(mage);
        auto large = left_with(fighter, {{enlarged, 40, original::strength_code(18, 76), false}});
        check(next_fight_of(fighter, large).strength == 18, "Enlarged, the fighter is strong");
        cast_in_camp(mage, own, fighter, large, reduce);
        return next_fight_of(fighter, large).strength == 10;
    };
    check(reduced(21), "One that fails its save goes back to its own Strength");
    check(!reduced(1), "One that makes it keeps the Enlarge");
}

// A party of Pool of Radiance's or a later game's with a cleric of level 5 and
// a fighter, whose long sword and scrolls the tests make.
struct Camp
{
    CampaignParty party;
    MemberId cleric, fighter;
};

constexpr std::uint8_t long_sword = 36, cleric_scroll_type = 62;

por::Equipment item_of(std::uint8_t type, bool cursed_item, std::array<std::uint8_t, 3> spells)
{
    std::array<std::uint8_t, 63> raw{};
    raw[0] = 1;
    raw[46] = type;
    raw[54] = cursed_item ? 1 : 0;
    std::ranges::copy(spells, raw.begin() + 60);
    por::Equipment item;
    item.stored = por::decode_items(raw)->front();
    item.base.class_restrictions = 0xFF;
    constexpr std::uint8_t cleric_scroll_place = 12;
    item.base.worn_location = type == cleric_scroll_type ? cleric_scroll_place : 0;
    return item;
}

Camp make_camp(GoldBoxGame game)
{
    original::Content content;
    content.game = game;
    content.item_types.resize(256);
    content.item_types[long_sword] = item_of(long_sword, false, {}).base;
    content.item_types[cleric_scroll_type] = item_of(cleric_scroll_type, false, {}).base;
    std::shared_ptr<const rules::CharacterRules> creation =
        original::character_rules(original::default_aging, game);
    Camp camp{CampaignParty(original::rules_module(std::move(content)), creation), {}, {}};
    test::SheetCharacter cleric;
    cleric.name = "Tobin";
    cleric.profession = original::Profession::cleric;
    cleric.levels[static_cast<std::size_t>(ClassSlot::cleric)] = 5;
    cleric.scores[4] = 15;
    cleric.experience = 13001;
    test::SheetCharacter fighter;
    fighter.name = "Gareth";
    fighter.levels[static_cast<std::size_t>(ClassSlot::fighter)] = 1;
    camp.cleric = camp.party.add_pc(test::sheet_character(camp.party, cleric));
    camp.fighter = camp.party.add_pc(test::sheet_character(camp.party, fighter));
    return camp;
}

void prepare(Camp &camp, int spell)
{
    check(camp.party.rest(), "The party rests");
    camp.party.choose_spells(camp.cleric, {{}, std::vector{original::spell_id(spell)}});
}

// Remove Curse in camp, cast or read from a scroll, lets its target put a
// cursed item down (Pool of Radiance's manual, Remove Curse; magic.pas,
// SpellRemoveCurse): Pool of Radiance's lifts the curse off the item, which
// stays in hand, and Curse's puts it away.
void remove_curse_frees_from_a_cursed_item_in_camp(GoldBoxGame game)
{
    const auto cast = [](Camp &camp)
    {
        prepare(camp, remove_curse);
        camp.party.use_camp_action(camp.cleric, camp.fighter, cast_action(remove_curse));
    };
    const auto read = [](Camp &camp)
    {
        const auto scroll = test::give(camp.party, camp.cleric,
                                       item_of(cleric_scroll_type, false, {remove_curse, 0, 0}));
        camp.party.equip(camp.cleric, scroll, rules::EquipmentOperation::equip);
        check(camp.party
                  .read_scroll(camp.cleric, scroll, camp.fighter, "0:" + cast_action(remove_curse))
                  .worked,
              "The cleric reads Remove Curse");
    };

    for (const bool from_scroll : {false, true})
    {
        auto camp = make_camp(game);
        const auto sword = test::give(camp.party, camp.fighter, item_of(long_sword, true, {}));
        camp.party.equip(camp.fighter, sword, rules::EquipmentOperation::equip);
        test::rejects(
            [&]
            {
                camp.party.unequip(camp.fighter, sword);
            },
            "The cursed sword cannot be put down");
        if (from_scroll)
        {
            read(camp);
        }
        else
        {
            cast(camp);
        }
        if (game == pool)
        {
            camp.party.unequip(camp.fighter, sword);
        }
        const auto &fighter = camp.party.member(camp.fighter);
        check(fighter.equipped.empty() && fighter.character.inventory().find(sword),
              "Remove Curse frees the fighter from the sword, which stays in the pack");
    }
}

// Restoration (56) does nothing to one no fight has drained (magic.pas,
// SpellRestoration).
void restoration_does_nothing_for_the_undrained()
{
    constexpr std::uint8_t restoration = 56;
    auto camp = make_camp(pool);
    const auto scroll = test::give(camp.party, camp.cleric,
                                   item_of(cleric_scroll_type, false, {restoration, 0, 0}));
    camp.party.equip(camp.cleric, scroll, rules::EquipmentOperation::equip);
    const auto before = camp.party.member(camp.fighter);
    check(camp.party.read_scroll(camp.cleric, scroll, camp.fighter, "0:" + cast_action(restoration))
              .worked,
          "The cleric reads Restoration");
    const auto &after = camp.party.member(camp.fighter);
    check(after.character.sheet().original->class_levels ==
                  before.character.sheet().original->class_levels &&
              after.character.sheet().hit_points == before.character.sheet().hit_points &&
              after.experience == before.experience &&
              after.vitals.resources == before.vitals.resources,
          "The fighter's level, Hit Points and experience stay as they were");
}

// Detect Magic (5) cast in camp marks magic items in every game (charhlp.pas:
// a member with effect 5 stars them; magic.pas, SpellDetection).
void detect_magic_in_camp_marks_magic_items()
{
    constexpr int detect_magic = 5;
    for (const auto game :
         {pool, curse, GoldBoxGame::secret_of_the_silver_blades,
          GoldBoxGame::gateway_to_the_savage_frontier, GoldBoxGame::pools_of_darkness,
          GoldBoxGame::treasures_of_the_savage_frontier})
    {
        auto camp = make_camp(game);
        prepare(camp, detect_magic);
        check(!camp.party.detecting_magic(), "Nothing is marked before the spell");
        camp.party.use_camp_action(camp.cleric, camp.cleric, cast_action(detect_magic));
        check(camp.party.detecting_magic(), "Detect Magic cast in camp marks magic items");
    }
}

// A fighter of level 3 joins the camp, and the cleric readies a scroll of
// Restoration.
constexpr int restoration_spell = 56;

// `drain` is a level drain the fighter has had already, as its history words it.
MemberId ready_for_restoration(Camp &camp, const std::string &drain = {})
{
    test::SheetCharacter veteran;
    veteran.name = "Brand";
    veteran.levels[static_cast<std::size_t>(ClassSlot::fighter)] = 3;
    veteran.hit_points = 24;
    veteran.experience = 4001;
    auto brand = test::sheet_character(camp.party, veteran);
    if (!drain.empty())
    {
        rules::AdvancementChoice change;
        change.rules_data = drain;
        rules::VitalState vitals{veteran.hit_points};
        check(brand.advance(camp.party.rule_module(), vitals, change), "Brand is drained");
    }
    const auto id = camp.party.add_pc(std::move(brand));
    const auto scroll =
        test::give(camp.party, camp.cleric,
                   item_of(cleric_scroll_type, false, {restoration_spell, restoration_spell, 0}));
    camp.party.equip(camp.cleric, scroll, rules::EquipmentOperation::equip);
    return id;
}

// The party's fight with a foe beside Brand, whose blows drain a level when it
// is a wight.
std::unique_ptr<rules::CombatSession> fight_of(CampaignParty &party, bool wight)
{
    constexpr int drains_a_level = 85;
    auto foe = creature(50);
    foe.thac0 = -20;
    foe.attacks[0] = {2, 1, 1, 0};
    foe.initiative_bonus = -10;
    if (wight)
    {
        foe.effects.assign(1, {drains_a_level, 0, 255, false});
    }
    rules::Encounter encounter;
    encounter.battlefield = {8, 8, std::vector<rules::Terrain>(64, rules::Terrain::open)};
    encounter.participants = party.participants();
    encounter.participants[0].cell = {3, 3};
    encounter.participants[1].cell = {1, 1};
    encounter.participants[2].cell = {4, 3};
    rules::Participant participant;
    participant.id = 99;
    participant.name = "Foe";
    participant.definition = "monster";
    participant.side = Side::opposition;
    participant.cell = {5, 3};
    participant.character_profile = foe.encode();
    encounter.participants.push_back(participant);
    return party.rule_module().create(std::move(encounter), 239);
}

void read_restoration(rules::CombatSession &session, std::string_view target)
{
    until_turn_of(session, "Tobin");
    submit(session, order(session, "use"));
    until_turn_of(session, "Tobin");
    submit(session, order(session, "aim", target));
}

// Restoration (56) can be cast in a fight in Pool of Radiance, Curse and
// Gateway (their gdconsts.pas, row 56: whenCast 2): a level drained in an
// earlier fight comes back with its Hit Points at once, and is the member's
// after the fight; one a foe drains in this fight comes back too; and one
// with every level gains nothing (magic.pas, SpellRestoration).
void restoration_in_a_fight_gives_a_level_back()
{
    constexpr auto fighter = static_cast<std::size_t>(ClassSlot::fighter);
    constexpr int share = 8;
    for (const auto game : {pool, curse, GoldBoxGame::gateway_to_the_savage_frontier})
    {
        auto camp = make_camp(game);
        const auto id = ready_for_restoration(camp);
        const auto whole = camp.party.member(id).character.sheet();

        const auto level_and_most_hit_points = [&camp, id]
        {
            const auto &sheet = camp.party.member(id).character.sheet();
            return std::pair{sheet.original->class_levels[fighter], sheet.hit_points};
        };
        const auto undrained = std::pair{whole.original->class_levels[fighter], whole.hit_points};

        camp.party.begin_combat();
        auto session = fight_of(camp.party, true);
        camp.party.apply_combat(session->snapshot());
        until_turn_of(*session, "Foe");
        submit(*session, order(*session, "melee", "Brand"));
        camp.party.apply_combat(session->snapshot());
        check(level_and_most_hit_points() == std::pair{2, whole.hit_points - share},
              "The wight drains a level and its Hit Points");
        camp.party.end_combat();

        const int hurt = camp.party.member(id).vitals.hit_points;
        camp.party.begin_combat();
        session = fight_of(camp.party, true);
        camp.party.apply_combat(session->snapshot());
        read_restoration(*session, "Brand");
        camp.party.apply_combat(session->snapshot());
        check(level_and_most_hit_points() == undrained, "Restoration gives the drained level back");
        check(view_of(*session, "Brand").hit_points == hurt + share &&
                  camp.party.member(id).vitals.hit_points == hurt + share,
              "and its share of the Hit Points");
        camp.party.apply_combat(session->snapshot());
        check(level_and_most_hit_points() == undrained, "The level is given back once");

        until_turn_of(*session, "Foe");
        submit(*session, order(*session, "melee", "Brand"));
        camp.party.apply_combat(session->snapshot());
        check(level_and_most_hit_points().first == 2, "The wight drains it again");
        read_restoration(*session, "Brand");
        camp.party.apply_combat(session->snapshot());
        check(level_and_most_hit_points() == undrained,
              "Restoration gives back a level drained in the same fight");
        camp.party.end_combat();

        camp = make_camp(game);
        const auto well = ready_for_restoration(camp);
        const auto before = camp.party.member(well);
        camp.party.begin_combat();
        session = fight_of(camp.party, false);
        camp.party.apply_combat(session->snapshot());
        read_restoration(*session, "Brand");
        camp.party.apply_combat(session->snapshot());
        const auto &after = camp.party.member(well);
        check(after.character.sheet().original->class_levels ==
                      before.character.sheet().original->class_levels &&
                  after.character.sheet().hit_points == before.character.sheet().hit_points,
              "One never drained gains nothing");
        camp.party.end_combat();
    }
}

// A level given back and drained again before the party takes the fight's
// changes, as when a foe acts within the command that cast Restoration: the
// class levels end where they were, but the Hit Points that came with the level
// need not be those the new drain takes (a level's share of the maximum).
void a_level_restored_and_drained_at_once_is_kept()
{
    constexpr auto fighter = static_cast<std::size_t>(ClassSlot::fighter);
    constexpr int most = 24, per_level = most / 3;
    for (const int lost_before : {3, per_level, 14})
    {
        auto camp = make_camp(curse);
        const auto id =
            ready_for_restoration(camp, "drain 0 0 1 0 0 0 0 0 " + std::to_string(lost_before));
        const auto &member = camp.party.member(id);
        check(member.character.sheet().hit_points == most - lost_before &&
                  member.character.sheet().original->class_levels[fighter] == 2,
              "Brand comes a level drained");

        camp.party.begin_combat();
        const auto session = fight_of(camp.party, true);
        camp.party.apply_combat(session->snapshot());
        read_restoration(*session, "Brand");
        until_turn_of(*session, "Foe");
        submit(*session, order(*session, "melee", "Brand"));
        for (int kept = 0; kept < 2; ++kept)
        {
            camp.party.apply_combat(session->snapshot());
            const auto &sheet = member.character.sheet();
            check(sheet.original->class_levels[fighter] == 2 &&
                      sheet.hit_points == most - per_level && sheet.original->drained_levels == 1 &&
                      sheet.original->drained_hit_points == per_level,
                  "The sheet keeps the new drain in the old one's place");
            check(member.vitals.hit_points == view_of(*session, "Brand").hit_points,
                  "The party keeps the fight's Hit Points");
        }
        camp.party.end_combat();
    }
}

} // namespace

int main()
{
    try
    {
        bless_adds_one_to_attack_rolls();
        bless_adds_five_to_morale();
        curse_takes_one_from_enemy_attack_rolls();
        curse_takes_five_from_morale();
        cause_light_wounds_wounds_at_a_touch();
        shocking_grasp_shocks_at_a_touch();
        burning_hands_burns_for_the_casters_level();
        resist_fire_halves_fire();
        resist_fire_adds_three_to_saves_against_fire();
        resist_cold_halves_cold();
        resist_cold_adds_three_to_saves_against_cold();
        protections_take_two_from_attack_rolls();
        protections_add_two_to_saves();
        radius_protections_ward_those_within_a_square();
        shield_gives_armor_class_three_and_a_better_save();
        ray_of_enfeeblement_takes_a_quarter_of_the_damage();
        blindness_and_curses_take_four();
        prayer_helps_its_side_and_hinders_the_other();
        blink_hides_its_caster_until_it_acts();
        invisibility_hides_from_all_but_the_seeing();
        invisibility_takes_four_from_blows_at_it();
        acting_ends_invisibility();
        invisibility_radius_hides_those_beside_the_caster();
        protection_from_normal_missiles_stops_plain_ones();
        slow_halves_the_nearest_enemies();
        slow_only_ends_a_haste();
        reduce_fails_on_a_save_or_with_no_enlarge();
        snake_charm_spends_the_casters_hit_points();
        secret_knows_snakes_by_their_flags();
        cures_in_a_fight_take_their_own_condition();
        a_potion_of_speed_hastes_or_cures_slow();
        a_potion_of_giant_strength_gives_21();
        wards_cast_in_camp_start_the_next_fight();
        invisibility_radius_in_camp_takes_the_party();
        cure_disease_cures_in_camp();
        remove_curse_lifts_a_bestowed_curse_in_camp();
        strength_cast_in_camp_lasts_an_hour_a_level();
        reduce_in_camp_takes_an_enlarge_on_a_failed_save();
        remove_curse_frees_from_a_cursed_item_in_camp(pool);
        remove_curse_frees_from_a_cursed_item_in_camp(curse);
        restoration_does_nothing_for_the_undrained();
        detect_magic_in_camp_marks_magic_items();
        restoration_in_a_fight_gives_a_level_back();
        a_level_restored_and_drained_at_once_is_kept();
        std::cout << "Original spell efficacy tests passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
