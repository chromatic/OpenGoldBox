// What the original rules' later spells and powers do when cast: those
// numbered above 67 (Curse of the Azure Bonds', Secret of the Silver Blades'
// and Pools of Darkness's own, by the rules' numbers in original_spells.h) and
// the Krynn games' deity gifts (501 to 507). Each is cast or used through the
// rules and its outcome measured: the damage against the dice rolled, the
// effect laid and what that effect then changes, with the saving throw forced
// each way.
#include "opengold/dice.h"
#include "opengold/original.h"
#include "opengold/original_combat.h"
#include "opengold/original_content.h"
#include "opengold/original_rules.h"
#include "opengold/original_spells.h"
#include "death_knights_effects.h"
#include "test_support.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <iterator>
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

constexpr auto curse = GoldBoxGame::curse_of_the_azure_bonds;
constexpr auto secret = GoldBoxGame::secret_of_the_silver_blades;
constexpr auto darkness = GoldBoxGame::pools_of_darkness;
constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
constexpr auto champions = GoldBoxGame::champions_of_krynn;
constexpr auto dark_queen = GoldBoxGame::dark_queen_of_krynn;
constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
constexpr auto death_knights = GoldBoxGame::death_knights_of_krynn;
constexpr auto kit = GoldBoxGame::unlimited_adventures;

void check_equal(int actual, int expected, const std::string &what)
{
    check(actual == expected,
          what + ": expected " + std::to_string(expected) + ", got " + std::to_string(actual));
}

struct Fight
{
    std::unique_ptr<rules::RulesModule> module;
    std::unique_ptr<rules::CombatSession> session;
};

// A creature of hand-made numbers placed on an open field of 8 by 8 squares.
struct Placed
{
    std::string name;
    Side side;
    rules::Cell cell;
    original::Combatant numbers;
};

// One attack a round for 1d2, THAC0 20 and Armor Class 10.
original::Combatant creature(int hit_points, int level = 1)
{
    original::Combatant c;
    c.hit_points = c.max_hit_points = hit_points;
    c.attacks[0] = {2, 1, 2, 0};
    c.level = level;
    return c;
}

// One that fails every saving throw but on a natural 20.
original::Combatant victim(int hit_points = 100, int level = 1)
{
    auto c = creature(hit_points, level);
    c.saving_throws.fill(21);
    return c;
}

// One that makes every saving throw but on a natural 1.
original::Combatant resolute(int hit_points = 100, int level = 1)
{
    auto c = creature(hit_points, level);
    c.saving_throws.fill(-20);
    return c;
}

// A caster of this class and level with these spells memorized. It acts
// first in each round, so that a spell's fresh duration can be read before the
// round's end takes a minute off it.
original::Combatant caster(ClassSlot slot, int level, std::vector<int> spells)
{
    auto c = creature(30, level);
    c.initiative_bonus = 10;
    c.class_levels[static_cast<std::size_t>(slot)] = level;
    c.spells = std::move(spells);
    return c;
}

Fight arrange(const std::vector<Placed> &placed, GoldBoxGame title, std::uint64_t seed,
              const std::function<void(rules::Encounter &)> &adjust = nullptr)
{
    original::Content content;
    content.game = title;
    Fight fight{original::rules_module(std::move(content)), nullptr};
    rules::Encounter encounter;
    encounter.battlefield.width = 8;
    encounter.battlefield.height = 8;
    encounter.battlefield.terrain.assign(64, rules::Terrain::open);
    rules::EntityId id = 1;
    for (const auto &p : placed)
    {
        rules::Participant participant;
        participant.id = id++;
        participant.name = p.name;
        participant.definition = p.side == Side::party ? "member" : "monster";
        participant.side = p.side;
        participant.cell = p.cell;
        // The kit's own numbers for its spells are the ones encoded for it.
        auto numbers = p.numbers;
        numbers.kit_spell_table = title == GoldBoxGame::unlimited_adventures;
        participant.character_profile = numbers.encode();
        encounter.participants.push_back(participant);
    }
    if (adjust)
    {
        adjust(encounter);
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

int hit_points_of(const rules::CombatSession &session, std::string_view name)
{
    return view_of(session, name).hit_points;
}

std::string actor_name(const rules::CombatSession &session)
{
    const auto state = session.snapshot();
    const auto found = std::ranges::find(state.combatants, state.actor, &rules::CombatantView::id);
    return found == state.combatants.end() ? std::string{} : found->name;
}

// The legal command of this verb, at this target or destination when given.
std::optional<rules::Command> offered(const rules::CombatSession &session, std::string_view verb,
                                      std::string_view target = {},
                                      std::optional<rules::Cell> destination = {})
{
    const auto aimed_at = target.empty() ? rules::EntityId{} : view_of(session, target).id;
    for (const auto &c : session.legal_commands())
    {
        if (c.verb == verb && (target.empty() || c.target == aimed_at) &&
            (!destination || c.destination == *destination))
        {
            return c;
        }
    }
    return std::nullopt;
}

rules::Command order(const rules::CombatSession &session, std::string_view verb,
                     std::string_view target = {})
{
    const auto command = offered(session, verb, target);
    check(command.has_value(), actor_name(session) + " is offered " + std::string(verb));
    return *command;
}

// How many log entries have this template, about this creature when given.
int logged(const rules::CombatSession &session, std::string_view source,
           std::string_view about = {})
{
    int count = 0;
    for (const auto &entry : session.snapshot().log_entries)
    {
        const bool named =
            about.empty() || std::ranges::any_of(entry.message.arguments,
                                                 [about](const rules::MessageArgument &a)
                                                 {
                                                     return a.value == about;
                                                 });
        count += entry.message.source == source && named ? 1 : 0;
    }
    return count;
}

// Everyone ends its turn until this creature's comes. A creature that loses
// its turns never becomes the actor, so the wait gives up after some rounds.
void until_turn_of(rules::CombatSession &session, std::string_view name, unsigned last_round = 30)
{
    for (unsigned step = 0;
         step < 400 && actor_name(session) != name && session.snapshot().round <= last_round &&
         session.snapshot().outcome == rules::Outcome::ongoing;
         ++step)
    {
        check(session.submit(order(session, "end")), "A turn can be ended");
    }
}

// The creature's numbers and effects as the fight holds them now.
original::Combatant numbers_of(const rules::CombatSession &session, std::string_view name)
{
    const auto numbers = original::Combatant::decode(view_of(session, name).persistent.resources);
    check(numbers.has_value(), std::string(name) + "'s numbers can be read");
    return *numbers;
}

std::optional<original::Effect> effect_on(const rules::CombatSession &session,
                                          std::string_view name, int code)
{
    const auto numbers = numbers_of(session, name);
    const auto found = std::ranges::find(numbers.effects, code, &original::Effect::code);
    return found == numbers.effects.end() ? std::nullopt : std::optional{*found};
}

bool has_effect(const rules::CombatSession &session, std::string_view name, int code)
{
    return effect_on(session, name, code).has_value();
}

std::optional<rules::Command> cast_command(const rules::CombatSession &session, int spell)
{
    for (const auto &c : session.legal_commands())
    {
        if (c.verb == "cast" && c.item == static_cast<unsigned>(spell))
        {
            return c;
        }
    }
    return std::nullopt;
}

// The dice of this many sides among those rolled, in the order rolled.
std::vector<int> rolls_of(const std::vector<RolledDie> &rolled, int sides)
{
    std::vector<int> results;
    for (const auto &die : rolled)
    {
        if (die.sides == sides)
        {
            results.push_back(die.result);
        }
    }
    return results;
}

// The sum of the first `count` dice of this many sides that were rolled.
int sum_of_first(const std::vector<RolledDie> &rolled, int count, int sides)
{
    const auto results = rolls_of(rolled, sides);
    check(results.size() >= static_cast<std::size_t>(count),
          "The spell rolls " + std::to_string(count) + "d" + std::to_string(sides));
    int sum = 0;
    for (int n = 0; n < count; ++n)
    {
        sum += results[static_cast<std::size_t>(n)];
    }
    return sum;
}

// The caster's turn comes and it casts the spell. A spell with a casting time
// goes off later in the round (combat.pas, CastSpellCombat): the others end
// their turns until it has gone off or waits for its aim.
void start_spell(rules::CombatSession &session, std::string_view caster_name, int spell)
{
    constexpr std::string_view goes_off = "{name} casts {spell}.";
    until_turn_of(session, caster_name);
    const auto cast = cast_command(session, spell);
    check(cast.has_value(), std::string(caster_name) + " may cast spell " + std::to_string(spell));
    const int cast_before = logged(session, goes_off, caster_name);
    check(session.submit(*cast), "The spell is cast");
    for (unsigned step = 0; step < 50 && actor_name(session) != caster_name &&
                            logged(session, goes_off, caster_name) == cast_before;
         ++step)
    {
        check(session.submit(order(session, "end")), "A turn can be ended");
    }
}

// A spell that takes no aim. Returns the dice rolled once it was cast.
std::vector<RolledDie> cast_unaimed(rules::CombatSession &session, std::string_view caster_name,
                                    int spell)
{
    std::vector<RolledDie> rolled;
    const DiceTally tally{rolled};
    start_spell(session, caster_name, spell);
    return rolled;
}

// A spell aimed at creatures, each in turn, the aim closed when the spell
// would take more of them. Returns the dice rolled once it was cast.
std::vector<RolledDie> cast_at(rules::CombatSession &session, std::string_view caster_name,
                               int spell, const std::vector<std::string_view> &targets)
{
    std::vector<RolledDie> rolled;
    const DiceTally tally{rolled};
    start_spell(session, caster_name, spell);
    for (const auto target : targets)
    {
        const auto aim = offered(session, "aim", target);
        check(aim.has_value(), "The spell can be aimed at " + std::string(target));
        check(session.submit(*aim), "The aim is taken");
    }
    if (const auto done = offered(session, "aim_done"))
    {
        check(session.submit(*done), "The aim is closed");
    }
    return rolled;
}

// A spell aimed at a square. Returns the dice rolled once it was cast.
std::vector<RolledDie> cast_at_cell(rules::CombatSession &session, std::string_view caster_name,
                                    int spell, rules::Cell cell)
{
    std::vector<RolledDie> rolled;
    const DiceTally tally{rolled};
    start_spell(session, caster_name, spell);
    const auto aim = offered(session, "aim", {}, cell);
    check(aim.has_value(), "The spell can be aimed at the square");
    check(session.submit(*aim), "The aim is taken");
    return rolled;
}

// The worst THAC0 with which a blow still lands, the fight played afresh from
// the same seed for each THAC0 so that the same natural roll is judged each
// time. It is that roll plus the Armor Class struck plus the attack's
// modifier, so it moves by exactly what an effect adds to or takes from them.
int worst_thac0_that_hits(const std::function<bool(int thac0)> &blow_lands)
{
    constexpr int best = -20, worst = 45;
    int found = best - 1;
    for (int thac0 = best; thac0 <= worst; ++thac0)
    {
        if (blow_lands(thac0))
        {
            found = thac0;
        }
    }
    check(found >= best && found < worst, "The natural roll is neither a 1 nor a 20");
    return found;
}

// The hardest saving throw number a creature still makes, the fight played
// afresh from the same seed for each number: the natural roll plus whatever
// the spell adds to or takes from it.
int hardest_save_made(const std::function<bool(int save_number)> &saves)
{
    constexpr int easiest = -10, hardest = 35;
    int found = easiest - 1;
    for (int number = easiest; number <= hardest; ++number)
    {
        if (saves(number))
        {
            found = number;
        }
    }
    check(found >= easiest && found < hardest, "The natural roll is neither a 1 nor a 20");
    return found;
}

// Cause Serious Wounds (166): 2d8+1 at a touch, with no attack roll and no
// saving throw (Curse's spell table: no save; magic.pas, SpellCauseSeriousWounds).
void cause_serious_wounds_takes_2d8_plus_1_with_no_save()
{
    for (const bool saves : {false, true})
    {
        auto fight = arrange({{"Priest", Side::party, {3, 3}, caster(ClassSlot::cleric, 7, {166})},
                              {"Orc", Side::opposition, {4, 3}, saves ? resolute() : victim()}},
                             curse, 501);
        const auto rolled = cast_at(*fight.session, "Priest", 166, {"Orc"});
        const int wound = 100 - hit_points_of(*fight.session, "Orc");
        check(wound >= 3 && wound <= 17, "Cause Serious Wounds takes 3 to 17");
        check_equal(wound, sum_of_first(rolled, 2, 8) + 1,
                    "Cause Serious Wounds takes its two d8 and 1, whatever the saving throws");
        check(numbers_of(*fight.session, "Priest").spells.empty(), "The spell is spent");
    }
}

// Cause Critical Wounds (172): a touch that must hit, for 3d8+3; a saving
// throw against spells negates it (Curse's spell table; SpellCauseCriticalWounds).
void cause_critical_wounds_must_hit_and_a_save_negates()
{
    const auto wound_of = [](int thac0, bool saves, std::vector<RolledDie> &rolled)
    {
        auto priest = caster(ClassSlot::cleric, 9, {172});
        priest.thac0 = thac0;
        auto fight = arrange({{"Priest", Side::party, {3, 3}, priest},
                              {"Orc", Side::opposition, {4, 3}, saves ? resolute() : victim()}},
                             curse, 523);
        rolled = cast_at(*fight.session, "Priest", 172, {"Orc"});
        return 100 - hit_points_of(*fight.session, "Orc");
    };
    constexpr int never_misses = -20, never_hits = 60;
    std::vector<RolledDie> rolled;
    const int wound = wound_of(never_misses, false, rolled);
    check(wound >= 6 && wound <= 27, "A touch that hits takes 6 to 27");
    check_equal(wound, sum_of_first(rolled, 3, 8) + 3,
                "A touch that hits takes its three d8 and 3");
    check_equal(wound_of(never_misses, true, rolled), 0, "A saving throw negates the wound");
    check_equal(wound_of(never_hits, false, rolled), 0, "A touch that misses takes nothing");
}

// Flame Strike (174): 6d8 of fire on one creature within 6 squares, halved by
// a saving throw (Curse's spell table; SpellFlameStrike).
void flame_strike_burns_for_6d8_halved_by_a_save()
{
    const auto burn_of = [](bool saves, std::vector<RolledDie> &rolled)
    {
        auto fight = arrange({{"Priest", Side::party, {0, 3}, caster(ClassSlot::cleric, 9, {174})},
                              {"Orc", Side::opposition, {6, 3}, saves ? resolute() : victim()}},
                             curse, 525);
        rolled = cast_at(*fight.session, "Priest", 174, {"Orc"});
        check(numbers_of(*fight.session, "Priest").spells.empty(), "The spell is spent");
        return 100 - hit_points_of(*fight.session, "Orc");
    };
    std::vector<RolledDie> rolled;
    const int full = burn_of(false, rolled);
    check(full >= 6 && full <= 48, "Flame Strike burns for 6 to 48");
    check_equal(full, sum_of_first(rolled, 6, 8), "Flame Strike burns for its six d8");
    check_equal(burn_of(true, rolled), full / 2, "A saving throw halves the fire");
}

// Sticks to Snakes (170): a creature of fewer than 6 Hit Dice fights snakes
// instead of acting, the snakes' strength (the caster's level) falling by its
// attacks each time until none are left; one of 6 or more smashes them flat
// (Curse's magic.pas, SpellSticksToSnakes; effhndlr.pas, EffSticksToSnakes).
void sticks_to_snakes_costs_the_weak_their_turns()
{
    constexpr int caster_level = 7;
    // The orc acts before the priest and a witness after it, so the snakes
    // are read before the orc's next turn.
    auto orc = victim(100, 5);
    orc.initiative_bonus = 20;
    auto fight =
        arrange({{"Priest", Side::party, {0, 3}, caster(ClassSlot::cleric, caster_level, {170})},
                 {"Orc", Side::opposition, {3, 3}, orc},
                 {"Witness", Side::opposition, {7, 7}, victim()}},
                curse, 507);
    auto &session = *fight.session;
    cast_at(session, "Priest", 170, {"Orc"});
    const auto snakes = effect_on(session, "Orc", 203);
    check(snakes.has_value(), "A creature of 5 Hit Dice gets the snakes");
    check_equal(snakes->strength, caster_level, "The snakes are as strong as the caster's level");

    // One attack a round: the snakes take as many of its turns as their strength.
    until_turn_of(session, "Orc");
    check(actor_name(session) == "Orc", "The orc acts again once the snakes are gone");
    check_equal(logged(session, "{name} is fighting with snakes.", "Orc"), caster_level,
                "The orc lost a turn for each point of the snakes' strength");
    check(!has_effect(session, "Orc", 203), "The snakes are gone");

    auto strong =
        arrange({{"Priest", Side::party, {0, 3}, caster(ClassSlot::cleric, caster_level, {170})},
                 {"Ogre", Side::opposition, {3, 3}, victim(100, 6)}},
                curse, 507);
    cast_at(*strong.session, "Priest", 170, {"Ogre"});
    check(!has_effect(*strong.session, "Ogre", 203) &&
              logged(*strong.session, "{name} smashes them flat.", "Ogre") == 1,
          "A creature of 6 Hit Dice smashes the snakes flat");
    const unsigned round_cast = strong.session->snapshot().round;
    until_turn_of(*strong.session, "Ogre");
    check(actor_name(*strong.session) == "Ogre" &&
              strong.session->snapshot().round <= round_cast + 1,
          "It loses no turn");
}

// What stands between the striker's natural roll and its blow landing on the
// target, beyond its THAC0 and the target's Armor Class of 10: what the spell
// cast by `prepare` adds to the roll or takes from it.
int attack_modifier(const std::vector<Placed> &placed, GoldBoxGame title, std::string_view striker,
                    std::string_view target,
                    const std::function<void(rules::CombatSession &)> &prepare)
{
    constexpr int armor_class = 10;
    int natural = 0;
    const int worst = worst_thac0_that_hits(
        [&](int thac0)
        {
            auto now = placed;
            std::ranges::find(now, striker, &Placed::name)->numbers.thac0 = thac0;
            auto fight = arrange(now, title, 542);
            auto &session = *fight.session;
            prepare(session);
            until_turn_of(session, striker);
            const int before = hit_points_of(session, target);
            std::vector<RolledDie> rolled;
            {
                const DiceTally tally{rolled};
                check(session.submit(order(session, "melee", target)), "The blow is struck");
            }
            natural = rolls_of(rolled, 20).front();
            return hit_points_of(session, target) < before;
        });
    return worst - natural - armor_class;
}

// What a spell adds to its target's saving throw or takes from it. `saves`
// casts it at a creature of this saving throw number, tells whether the
// creature saved, and leaves the dice rolled, its save the first d20.
int save_modifier(const std::function<bool(int save_number, std::vector<RolledDie> &)> &saves)
{
    std::vector<RolledDie> rolled;
    const int hardest = hardest_save_made(
        [&](int save_number)
        {
            return saves(save_number, rolled);
        });
    return hardest - rolls_of(rolled, 20).front();
}

// How many rounds pass from now until the creature next acts.
unsigned rounds_until_it_acts(rules::CombatSession &session, std::string_view name)
{
    const unsigned now = session.snapshot().round;
    until_turn_of(session, name, now + 30);
    check(actor_name(session) == name, std::string(name) + " acts again");
    return session.snapshot().round - now;
}

// One attack a round for 1d2 that never misses.
original::Combatant sure_striker()
{
    auto c = creature(100);
    c.thac0 = -20;
    return c;
}

// The hit points a blow of the attacker's takes from the target at its turn.
int blow_takes(rules::CombatSession &session, std::string_view attacker, std::string_view target)
{
    until_turn_of(session, attacker);
    const int before = hit_points_of(session, target);
    check(session.submit(order(session, "melee", target)), "The blow is struck");
    return before - hit_points_of(session, target);
}

// Its user reads or drinks the item of this power, which it holds.
void use_item(rules::CombatSession &session, std::string_view user, int power)
{
    until_turn_of(session, user);
    for (const auto &command : session.legal_commands())
    {
        if (command.verb == "use" &&
            original::decode_item_use(command.item).power == static_cast<unsigned>(power))
        {
            check(session.submit(command), "The item is used");
            return;
        }
    }
    check(false, std::string(user) + " may use item power " + std::to_string(power));
}

// One that acts first and holds an item of this power with a single charge.
original::Combatant holder_of(int power)
{
    auto c = caster(ClassSlot::cleric, 5, {});
    original::UsableItem item;
    item.readied = item.identified = true;
    item.spells = {power, 0, 0};
    item.charges = 1;
    c.items.assign(1, item);
    return c;
}

// Dark Queen's fights under water offer none of the spells of fire, which the
// water would put out (its cbaction.c, 4Ah, 73h, 76h and 7Ch); on dry land
// they can be cast.
void fire_cannot_be_cast_under_water()
{
    constexpr int flame_strike = 174, delayed_blast = 315, fire_touch = 318, meteor_swarm = 324;
    for (const int spell : {flame_strike, delayed_blast, fire_touch, meteor_swarm})
    {
        const auto slot = spell == flame_strike ? ClassSlot::cleric : ClassSlot::magic_user;
        for (const bool underwater : {false, true})
        {
            auto fight = arrange({{"Caster", Side::party, {0, 3}, caster(slot, 18, {spell})},
                                  {"Orc", Side::opposition, {6, 3}, victim()}},
                                 dark_queen, 505,
                                 [underwater](rules::Encounter &encounter)
                                 {
                                     encounter.underwater = underwater;
                                 });
            until_turn_of(*fight.session, "Caster");
            check(cast_command(*fight.session, spell).has_value() == !underwater,
                  "Spell " + std::to_string(spell) + " is offered on dry land only");
        }
    }
}

// Faerie Fire (179): a saving throw negates it; one outlined is 2 easier to
// hit, for 4 rounds a caster level (Curse's spell table; its own handler made
// the Armor Class better, which docs/CAMPAIGN-GUIDE.md lists under Bugs as
// fixed). Curse's druid spells are a ranger's, cast at 7 below its level
// (charhlp.pas, GetCasterLevel).
void faerie_fire_makes_its_target_2_easier_to_hit()
{
    constexpr int faerie_fire = 179, outline = 207, ranger_level = 12, minutes = 4 * 5;
    for (const bool saves : {false, true})
    {
        const std::vector<Placed> placed{
            {"Druid", Side::party, {0, 3}, caster(ClassSlot::ranger, ranger_level, {faerie_fire})},
            {"Fighter", Side::party, {3, 3}, creature(30)},
            {"Orc", Side::opposition, {4, 3}, saves ? resolute() : victim()}};
        const auto cast = [&](rules::CombatSession &session)
        {
            cast_at(session, "Druid", faerie_fire, {"Orc"});
            const auto effect = effect_on(session, "Orc", outline);
            check(effect.has_value() == !saves, "A saving throw negates Faerie Fire");
            check(!effect || effect->minutes == minutes, "Faerie Fire lasts 4 rounds a level");
        };
        check_equal(attack_modifier(placed, curse, "Fighter", "Orc", cast), saves ? 0 : 2,
                    "Faerie Fire makes the one it outlines easier to hit");
    }
}

// Confusion (182): those within 3 squares of its aim, but no more than 2d8 of
// them, each for 2 rounds and 1 more a caster level unless it saves (Curse's
// spell table; magic.pas, SpellConfusion).
void confusion_takes_at_most_2d8_of_those_in_its_area()
{
    constexpr int confusion = 182, confused = 235, caster_level = 9, crowd = 20;
    std::vector<Placed> placed{
        {"Mage", Side::party, {0, 7}, caster(ClassSlot::magic_user, caster_level, {confusion})}};
    // More creatures than these two d8 take, all within 2 squares of the aim.
    for (int n = 0; n < crowd; ++n)
    {
        placed.push_back(
            {"Orc " + std::to_string(n), Side::opposition, {2 + n % 5, 1 + n / 5}, victim()});
    }
    auto fight = arrange(placed, curse, 511);
    const auto rolled = cast_at_cell(*fight.session, "Mage", confusion, {4, 3});
    int taken = 0;
    for (int n = 0; n < crowd; ++n)
    {
        if (const auto effect = effect_on(*fight.session, "Orc " + std::to_string(n), confused))
        {
            ++taken;
            check_equal(effect->minutes, 2 + caster_level,
                        "Confusion lasts 2 rounds and 1 more a caster level");
        }
    }
    const int limit = sum_of_first(rolled, 2, 8);
    check(limit < crowd, "The crowd is larger than the two d8");
    check_equal(taken, limit, "Confusion takes as many as its two d8");

    auto few =
        arrange({{"Mage", Side::party, {0, 7}, caster(ClassSlot::magic_user, 9, {confusion})},
                 {"Orc", Side::opposition, {4, 3}, victim()},
                 {"Sage", Side::opposition, {4, 4}, resolute()},
                 {"Far", Side::opposition, {4, 7}, victim()}},
                curse, 515);
    cast_at_cell(*few.session, "Mage", confusion, {4, 3});
    check(has_effect(*few.session, "Orc", confused), "One that fails its save is confused");
    check(!has_effect(*few.session, "Sage", confused), "A saving throw negates Confusion");
    check(!has_effect(*few.session, "Far", confused), "One 4 squares away is spared");
}

// What Confusion makes of a turn, by the d100 rolled at its start (Curse's
// effhndlr.pas, EffConfusion): to 10 it runs away, afraid for 10 rounds, the
// confusion over; to 60 it stands confused and loses the turn; to 80 it goes
// berserk for the round; above that it is only enraged and keeps its turn.
// But for one that ran, a saving throw at -2 then ends the confusion.
void confusion_rules_each_turn_by_a_d100()
{
    constexpr int confusion = 182, confused = 235, afraid = 342, berserk = 337;
    constexpr int save_number = 14;
    std::vector<int> times_seen(4);
    for (std::uint64_t seed = 600; seed < 660; ++seed)
    {
        // The hero is the party's, as a monster's own morale takes a d100 too.
        auto hero = creature(100);
        hero.saving_throws.fill(save_number);
        auto fight = arrange(
            {{"Mage", Side::opposition, {0, 3}, caster(ClassSlot::magic_user, 9, {confusion})},
             {"Hero", Side::party, {5, 3}, hero}},
            curse, seed);
        auto &session = *fight.session;
        const auto rolled = cast_at_cell(session, "Mage", confusion, {5, 3});
        if (logged(session, "{name} is unaffected.", "Hero") > 0)
        {
            continue;
        }
        // The dice after the spell's two d8 are the hero's save, the d100 that
        // orders the next turn, and, the hero's turn begun, the d100 of its
        // confusion and the save that may end it.
        const auto spell_dice = std::ranges::find(rolled, 8, &RolledDie::sides);
        const std::vector<RolledDie> after(spell_dice, rolled.end());
        const int roll = rolls_of(after, 100).at(1);
        const std::size_t band = roll <= 10 ? 0 : roll <= 60 ? 1 : roll <= 80 ? 2 : 3;
        ++times_seen[band];
        const std::string at = " on a " + std::to_string(roll);
        check(has_effect(session, "Hero", afraid) == (band == 0), "It runs away to 10 only" + at);
        check((actor_name(session) == "Hero") == (band != 1),
              "It loses its turn from 11 to 60 only" + at);
        check(has_effect(session, "Hero", berserk) == (band == 2),
              "It goes berserk from 61 to 80 only" + at);
        check(logged(session, "{name} is enraged.", "Hero") == (band == 3 ? 1 : 0),
              "It is enraged from 81 only" + at);
        if (band != 0)
        {
            const int save = rolls_of(after, 20).at(1);
            const bool shaken_off = save == 20 || (save != 1 && save - 2 >= save_number);
            check(has_effect(session, "Hero", confused) == !shaken_off,
                  "A saving throw at -2 ends the confusion" + at);
        }
        else
        {
            check(!has_effect(session, "Hero", confused), "Running, it is confused no more" + at);
        }
    }
    check(std::ranges::none_of(times_seen,
                               [](int times)
                               {
                                   return times == 0;
                               }),
          "Every part of the d100 was seen");
}

// Feeblemind (193): a cleric saves 1 better, a magic-user 4 worse and anyone
// else 2 worse; one feebleminded casts nothing for the fight (Curse's
// magic.pas, SpellFeeblemind; effhndlr.pas, EffFeeblemind).
void feeblemind_saves_by_class_and_stops_all_casting()
{
    constexpr int feeblemind = 193, feebleminded = 268, magic_missile = 15;
    const auto modifier_for = [](std::optional<ClassSlot> profession)
    {
        return save_modifier(
            [profession](int save_number, std::vector<RolledDie> &rolled)
            {
                auto target = profession ? caster(*profession, 5, {}) : creature(100, 5);
                target.initiative_bonus = 0;
                target.saving_throws.fill(save_number);
                auto fight = arrange(
                    {{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {feeblemind})},
                     {"Target", Side::opposition, {5, 3}, target}},
                    curse, 513);
                rolled = cast_at(*fight.session, "Mage", feeblemind, {"Target"});
                return !has_effect(*fight.session, "Target", feebleminded);
            });
    };
    check_equal(modifier_for(ClassSlot::cleric), 1, "A cleric's save against Feeblemind");
    check_equal(modifier_for(ClassSlot::magic_user), -4, "A magic-user's save against Feeblemind");
    check_equal(modifier_for(ClassSlot::fighter), -2, "A fighter's save against Feeblemind");
    check_equal(modifier_for(std::nullopt), -2, "A monster's save against Feeblemind");

    for (const bool saves : {false, true})
    {
        auto wizard = caster(ClassSlot::magic_user, 5, {magic_missile});
        wizard.initiative_bonus = 0;
        wizard.saving_throws.fill(saves ? -20 : 40);
        auto fight =
            arrange({{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {feeblemind})},
                     {"Wizard", Side::opposition, {5, 3}, wizard}},
                    curse, 513);
        auto &session = *fight.session;
        cast_at(session, "Mage", feeblemind, {"Wizard"});
        until_turn_of(session, "Wizard");
        check(cast_command(session, magic_missile).has_value() == saves,
              "Only one that saved can still cast its Magic Missile");
    }
}

// Dispel Evil (173) lays both its effects on the caster. While it lasts one of
// evil's own strikes the caster 7 worse, and the caster's blow sends such a
// creature away for good unless it saves, which ends the spell (Secret's
// magic.pas, SpellDispelEvil; Curse's effhndlr.pas, EffDispelEvil and
// EffDispelEvilTouch).
void dispel_evil_wards_the_caster_and_sends_evil_away()
{
    constexpr int dispel_evil = 173, ward = 204, touch = 345;
    const auto fiend_of = [](original::Combatant numbers, bool evil)
    {
        numbers.traits = evil ? original::trait::dispel_evil : 0;
        return numbers;
    };
    const auto placed = [&](const original::Combatant &fiend)
    {
        auto priest = caster(ClassSlot::cleric, 9, {dispel_evil});
        priest.thac0 = -20;
        return std::vector<Placed>{{"Priest", Side::party, {3, 3}, priest},
                                   {"Fiend", Side::opposition, {4, 3}, fiend}};
    };
    const auto cast = [&](rules::CombatSession &session)
    {
        cast_unaimed(session, "Priest", dispel_evil);
        check(has_effect(session, "Priest", ward) && has_effect(session, "Priest", touch),
              "The caster gains the ward and the touch");
    };
    check_equal(attack_modifier(placed(fiend_of(victim(), true)), secret, "Fiend", "Priest", cast),
                -7, "Evil strikes the caster 7 worse");
    check_equal(attack_modifier(placed(fiend_of(victim(), false)), secret, "Fiend", "Priest", cast),
                0, "Another creature strikes the caster as well as ever");

    const auto after_a_blow = [&](const original::Combatant &fiend)
    {
        auto fight = arrange(placed(fiend), secret, 518);
        cast(*fight.session);
        check(fight.session->submit(order(*fight.session, "end")), "The spell's turn ends");
        blow_takes(*fight.session, "Priest", "Fiend");
        return fight;
    };
    const auto dispelled = after_a_blow(fiend_of(victim(), true));
    check(logged(*dispelled.session, "{name} is dispelled.", "Fiend") == 1 &&
              hit_points_of(*dispelled.session, "Fiend") == 0,
          "Evil that fails its save is gone for good");
    check(!has_effect(*dispelled.session, "Priest", ward) &&
              !has_effect(*dispelled.session, "Priest", touch),
          "Sending it away ends the spell");
    const auto resisted = after_a_blow(fiend_of(resolute(), true));
    check(hit_points_of(*resisted.session, "Fiend") > 0 &&
              has_effect(*resisted.session, "Priest", touch),
          "Evil that saves stays, and so does the spell");
}

// Protection from Evil, 10' Radius (169) and Champions' deity gift of it (501):
// the evil strike everyone within a square of the one it is cast on 2 worse,
// for 10 and for 2 rounds a caster level (their spell tables; effhndlr.pas,
// effect 45).
void protection_from_evil_guards_those_around_its_bearer()
{
    constexpr int aura = 45, level = 7, neutral = 4, chaotic_evil = 8;
    for (const auto &[game, spell, minutes_a_level] :
         {std::tuple{curse, 169, 10}, std::tuple{champions, 501, 2},
          std::tuple{GoldBoxGame::death_knights_of_krynn, 501, 2}, std::tuple{dark_queen, 501, 2},
          std::tuple{GoldBoxGame::unlimited_adventures, 501, 2}})
    {
        for (const int alignment : {neutral, chaotic_evil})
        {
            auto orc = creature(100);
            orc.alignment = alignment;
            const std::vector<Placed> placed{
                {"Priest", Side::party, {2, 3}, caster(ClassSlot::cleric, level, {spell})},
                {"Bearer", Side::party, {3, 3}, creature(100)},
                {"Neighbor", Side::party, {3, 4}, creature(100)},
                {"Orc", Side::opposition, {4, 4}, orc}};
            const auto cast = [&](rules::CombatSession &session)
            {
                cast_at(session, "Priest", spell, {"Bearer"});
                check_equal(effect_on(session, "Bearer", aura).value().minutes,
                            minutes_a_level * level, "The protection's rounds");
                check(!has_effect(session, "Neighbor", aura), "Only one creature bears it");
            };
            check_equal(attack_modifier(placed, game, "Orc", "Neighbor", cast),
                        alignment == chaotic_evil ? -2 : 0,
                        "What the protection takes from a blow at the bearer's neighbor");
        }
    }
}

// Invisibility to Animals (180): for 10 rounds and 1 more a caster level an
// animal cannot single its bearer out, and strikes it 4 worse if it sees the
// invisible (Curse's effhndlr.pas, EffInvisibleToAnimals, creature type 19).
// Champions' casts nothing: its handler is empty (magic.pas,
// SpellInvisibilityToAnimals).
void invisibility_to_animals_foils_an_animals_blows()
{
    constexpr int spell = 180, unseen = 269, animal = 19, sees_invisible = 24, ranger_level = 12;
    const auto cast = [](rules::CombatSession &session)
    {
        cast_at(session, "Druid", spell, {"Friend"});
        check_equal(effect_on(session, "Friend", unseen).value().minutes, 10 + 5,
                    "Invisibility to Animals' rounds");
    };
    for (const int type : {0, animal})
    {
        auto beast = creature(100);
        beast.creature_type = type;
        std::vector<Placed> placed{
            {"Druid", Side::party, {2, 3}, caster(ClassSlot::ranger, ranger_level, {spell})},
            {"Friend", Side::party, {3, 3}, creature(100)},
            {"Beast", Side::opposition, {4, 3}, beast}};
        auto blind_to_it = arrange(placed, curse, 541);
        cast(*blind_to_it.session);
        until_turn_of(*blind_to_it.session, "Beast");
        check(offered(*blind_to_it.session, "melee", "Friend").has_value() == (type != animal),
              "An animal cannot single out the one invisible to it");
        placed.back().numbers.effects.push_back({sees_invisible, 0, 0, false});
        check_equal(attack_modifier(placed, curse, "Beast", "Friend", cast),
                    type == animal ? -4 : 0,
                    "What Invisibility to Animals takes from the blow of one that sees it");
    }

    auto fight = arrange({{"Druid", Side::party, {2, 3}, caster(ClassSlot::ranger, 12, {spell})},
                          {"Friend", Side::party, {3, 3}, creature(100)},
                          {"Orc", Side::opposition, {7, 7}, creature(100)}},
                         champions, 543);
    cast_at(*fight.session, "Druid", spell, {"Friend"});
    check(numbers_of(*fight.session, "Friend").effects.empty() &&
              numbers_of(*fight.session, "Druid").spells.empty(),
          "Champions' Invisibility to Animals is spent for nothing");
}

// The side the target fights on once the spell has been cast at it.
Side side_after(GoldBoxGame game, int spell, ClassSlot slot, const original::Combatant &target)
{
    auto fight = arrange({{"Caster", Side::party, {2, 3}, caster(slot, 9, {spell})},
                          {"Target", Side::opposition, {5, 3}, target},
                          {"Witness", Side::opposition, {7, 7}, creature(100)}},
                         game, 547);
    cast_at(*fight.session, "Caster", spell, {"Target"});
    const auto side = view_of(*fight.session, "Target").side;
    check(has_effect(*fight.session, "Target", 11) == (side == Side::party),
          "The charm is on the one that changed sides");
    return side;
}

// Charm Monsters (181): any creature that fails its saving throw fights for
// the caster (the games' magic.pas, SpellCharmMonsters; Curse's took only what
// Charm Person can, docs/CAMPAIGN-GUIDE.md, Bugs). Treasures' takes no monster
// its record does not call a person.
void charm_monsters_turns_a_creatures_coat()
{
    constexpr int charm_monsters = 181;
    auto beast = victim();
    beast.creature_type = 5;
    auto wary_beast = resolute();
    wary_beast.creature_type = 5;
    for (const auto game : {curse, secret, darkness})
    {
        check(side_after(game, charm_monsters, ClassSlot::magic_user, beast) == Side::party,
              "A charmed monster fights for the caster");
        check(side_after(game, charm_monsters, ClassSlot::magic_user, wary_beast) ==
                  Side::opposition,
              "A saving throw negates the charm");
    }
    auto person = beast;
    person.traits = original::trait::person;
    check(side_after(treasures, charm_monsters, ClassSlot::magic_user, person) == Side::party,
          "Treasures' takes a monster that is a person");
    check(side_after(treasures, charm_monsters, ClassSlot::magic_user, beast) == Side::opposition,
          "Treasures' refuses one that is not");
}

// Hold Monster (194): the fewer it is aimed at, the harder they save: 3 worse
// for one, 1 worse for two, and no worse for three (the games' magic.pas,
// SpellHold). One that fails is helpless for a round a caster level.
void hold_monster_is_harder_to_save_against_alone()
{
    constexpr int hold_monster = 194, held = 52, level = 9;
    static constexpr std::array<std::string_view, 3> names{"Orc", "Ogre", "Troll"};
    for (const auto game : {curse, secret, darkness})
    {
        for (const auto &[count, modifier] :
             {std::pair<std::size_t, int>{1, -3}, std::pair<std::size_t, int>{2, -1},
              std::pair<std::size_t, int>{3, 0}})
        {
            const int found = save_modifier(
                [&](int save_number, std::vector<RolledDie> &rolled)
                {
                    std::vector<Placed> placed{
                        {"Mage",
                         Side::party,
                         {1, 3},
                         caster(ClassSlot::magic_user, level, {hold_monster})}};
                    std::vector<std::string_view> targets;
                    for (std::size_t n = 0; n < count; ++n)
                    {
                        auto numbers = creature(100);
                        numbers.saving_throws.fill(save_number);
                        placed.push_back({std::string(names[n]),
                                          Side::opposition,
                                          {4, 2 + static_cast<int>(n)},
                                          numbers});
                        targets.push_back(names[n]);
                    }
                    auto fight = arrange(placed, game, 549);
                    rolled = cast_at(*fight.session, "Mage", hold_monster, targets);
                    // The last one aimed at saves first.
                    return !has_effect(*fight.session, targets.back(), held);
                });
            check_equal(found, modifier,
                        "The save against Hold Monster on " + std::to_string(count));
        }
        auto fight = arrange(
            {{"Mage", Side::party, {1, 3}, caster(ClassSlot::magic_user, level, {hold_monster})},
             {"Orc", Side::opposition, {4, 3}, victim()},
             {"Witness", Side::opposition, {7, 7}, creature(100)}},
            game, 551);
        cast_at(*fight.session, "Mage", hold_monster, {"Orc"});
        check_equal(static_cast<int>(rounds_until_it_acts(*fight.session, "Orc")), level,
                    "The rounds one held loses");
    }
}

// Treasures' Hold Monster takes no monster its record does not call a person
// (its magic.pas, ApplyEffectToTargets).
void treasures_hold_monster_holds_persons_only()
{
    constexpr int hold_monster = 194, held = 52;
    for (const bool person : {false, true})
    {
        auto target = victim();
        target.traits = person ? original::trait::person : 0;
        auto fight = arrange(
            {{"Mage", Side::party, {1, 3}, caster(ClassSlot::magic_user, 9, {hold_monster})},
             {"Target", Side::opposition, {4, 3}, target}},
            treasures, 553);
        cast_at(*fight.session, "Mage", hold_monster, {"Target"});
        check(has_effect(*fight.session, "Target", held) == person,
              "Treasures' Hold Monster holds a person only");
    }
}

// Fumble (186): one that fails its saving throw loses its turns for a round a
// caster level; one that makes it is slowed as long, moving half as far
// (Curse's magic.pas, SpellFumble).
void fumble_costs_turns_or_slows()
{
    constexpr int fumble = 186, clumsy = 31, slowed = 42, level = 7;
    for (const bool saves : {false, true})
    {
        auto fight =
            arrange({{"Mage", Side::party, {1, 3}, caster(ClassSlot::magic_user, level, {fumble})},
                     {"Orc", Side::opposition, {4, 3}, saves ? resolute() : victim()},
                     {"Witness", Side::opposition, {7, 7}, creature(100)}},
                    curse, 555);
        auto &session = *fight.session;
        const int feet_before = view_of(session, "Orc").movement_feet;
        cast_at(session, "Mage", fumble, {"Orc"});
        const auto effect = effect_on(session, "Orc", saves ? slowed : clumsy);
        check(effect && effect->minutes == level, "Fumble's effect lasts a round a level");
        check(!has_effect(session, "Orc", saves ? clumsy : slowed), "Only one effect is laid");
        check_equal(static_cast<int>(rounds_until_it_acts(session, "Orc")), saves ? 0 : level,
                    "The rounds lost to Fumble");
        if (saves)
        {
            until_turn_of(session, "Mage");
            check_equal(session.snapshot().round, 2U, "The next round begins");
            check_equal(view_of(session, "Orc").movement_feet, feet_before / 2,
                        "One slowed moves half as far");
        }
    }
}

// Ice Storm (187): 3d10 of cold, no saving throw, on everyone within 2
// squares of its aim (Curse's spell table; magic.pas, SpellIceStorm).
void ice_storm_takes_3d10_from_all_in_its_area()
{
    constexpr int ice_storm = 187;
    auto fight =
        arrange({{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 7, {ice_storm})},
                 {"Center", Side::opposition, {4, 3}, victim()},
                 {"Edge", Side::opposition, {6, 3}, resolute()},
                 {"Beyond", Side::opposition, {7, 3}, victim()}},
                curse, 557);
    const auto rolled = cast_at_cell(*fight.session, "Mage", ice_storm, {4, 3});
    const int storm = sum_of_first(rolled, 3, 10);
    check(storm >= 3 && storm <= 30, "Ice Storm takes 3 to 30");
    check_equal(100 - hit_points_of(*fight.session, "Center"), storm, "The storm at its center");
    check_equal(100 - hit_points_of(*fight.session, "Edge"), storm,
                "The storm 2 squares away, whatever the saving throws");
    check_equal(100 - hit_points_of(*fight.session, "Beyond"), 0, "The storm 3 squares away");
}

// Minor Globe of Invulnerability (188), cast in a fight: a round a level, on
// the caster, no spell below the fourth level harms it, and one of the
// fourth still does (Curse's spell table; effhndlr.pas, effect 63).
void a_minor_globe_stops_spells_below_the_fourth_level()
{
    constexpr int globe = 188, globe_effect = 263, level = 7, fireball = 47, cause_serious = 166;
    auto wizard = caster(ClassSlot::magic_user, 5, {fireball});
    auto priest = caster(ClassSlot::cleric, 7, {cause_serious});
    wizard.initiative_bonus = priest.initiative_bonus = 0;
    auto mage = caster(ClassSlot::magic_user, level, {globe});
    mage.hit_points = mage.max_hit_points = 100;
    mage.saving_throws.fill(21);
    auto fight = arrange({{"Mage", Side::party, {3, 3}, mage},
                          {"Ally", Side::party, {3, 4}, victim()},
                          {"Wizard", Side::opposition, {7, 3}, wizard},
                          {"Priest", Side::opposition, {2, 3}, priest}},
                         curse, 559);
    auto &session = *fight.session;
    cast_unaimed(session, "Mage", globe);
    check_equal(effect_on(session, "Mage", globe_effect).value().minutes, level,
                "The globe's rounds");
    cast_at_cell(session, "Wizard", fireball, {4, 4});
    check(hit_points_of(session, "Ally") < 100, "The Fireball burns those beside the caster");
    check_equal(hit_points_of(session, "Mage"), 100, "It does not burn the one in the globe");
    cast_at(session, "Priest", cause_serious, {"Mage"});
    check(hit_points_of(session, "Mage") < 100, "A fourth-level spell goes through the globe");
}

// The item power of Animate Dead (190) raises a slain human for its user,
// whole (Curse's magic.pas, SpellAnimateDead, which its row 90 shares).
void an_item_animates_the_dead()
{
    constexpr int animate_dead = 190;
    auto killer = sure_striker();
    killer.attacks[0] = {2, 1, 1, 50};
    auto fight = arrange({{"Killer", Side::party, {2, 3}, killer},
                          {"Priest", Side::party, {0, 3}, holder_of(animate_dead)},
                          {"Bandit", Side::opposition, {3, 3}, creature(10, 0)},
                          {"Ogre", Side::opposition, {7, 7}, creature(1000)}},
                         curse, 561);
    auto &session = *fight.session;
    blow_takes(session, "Killer", "Bandit");
    check(view_of(session, "Bandit").dead, "The bandit is slain");
    use_item(session, "Priest", animate_dead);
    const auto risen = view_of(session, "Bandit");
    check(risen.side == Side::party && !risen.dead && risen.hit_points == 10,
          "The slain bandit rises whole for the item's user");
    check(numbers_of(session, "Priest").items.empty(), "The item's only charge is spent");
}

// The scroll of Protection from Dragon Breath (195) read in a fight: a
// dragon's breath does its reader nothing. Secret's and the 256-color games'
// lasts 12 rounds, at an item's level 12, and Curse's, whose row gives it no time, the whole fight
// (their spell tables, row 95).
void protection_from_dragon_breath_stops_the_breath()
{
    constexpr int power = 195, breath_proof = 273, breathes_acid = 290;
    for (const bool reads : {false, true})
    {
        auto reader = holder_of(power);
        reader.hit_points = reader.max_hit_points = 500;
        reader.saving_throws.fill(21);
        auto dragon = creature(40, 4);
        dragon.movement = 0;
        dragon.effects.push_back({breathes_acid, 0, 0, false});
        auto fight = arrange(
            {{"Reader", Side::party, {2, 3}, reader}, {"Dragon", Side::opposition, {5, 3}, dragon}},
            curse, 563);
        auto &session = *fight.session;
        if (reads)
        {
            use_item(session, "Reader", power);
            check_equal(effect_on(session, "Reader", breath_proof).value().minutes, 0,
                        "Curse's protection has no end");
        }
        for (int turn = 0; turn < 3; ++turn)
        {
            until_turn_of(session, "Dragon");
            check(session.submit(order(session, "quick")), "The computer plays the dragon");
            if (const auto manual = offered(session, "manual"))
            {
                check(session.submit(*manual), "And hands it back");
            }
        }
        check(logged(session, "{name} breathes.") > 0, "The dragon breathes");
        check((hit_points_of(session, "Reader") == 500) == reads,
              "The breath harms one that has not read the scroll");
    }
    for (const auto game : {secret, darkness, treasures})
    {
        auto fight = arrange({{"Reader", Side::party, {2, 3}, holder_of(power)},
                              {"Orc", Side::opposition, {5, 3}, creature(40)}},
                             game, 563);
        use_item(*fight.session, "Reader", power);
        check_equal(effect_on(*fight.session, "Reader", breath_proof).value().minutes, 12,
                    "The later games' protection lasts 12 rounds");
    }
}

// The item power of Resist Paralysis (196) guards its user against a hold
// (Curse's spell table, row 96: effect 109).
void resist_paralysis_stops_a_hold()
{
    constexpr int power = 196, hold_monster = 194, held = 52;
    for (const bool guarded : {false, true})
    {
        auto user = holder_of(power);
        user.saving_throws.fill(40);
        auto mage = caster(ClassSlot::magic_user, 9, {hold_monster});
        mage.initiative_bonus = 0;
        auto fight =
            arrange({{"User", Side::party, {2, 3}, user}, {"Mage", Side::opposition, {5, 3}, mage}},
                    curse, 565);
        if (guarded)
        {
            use_item(*fight.session, "User", power);
        }
        cast_at(*fight.session, "Mage", hold_monster, {"User"});
        check(has_effect(*fight.session, "User", held) == !guarded,
              "Resist Paralysis keeps its user from being held");
    }
}

// The magic-user's Bestow Curse (200): a saving throw negates it; one cursed
// strikes 4 worse (effhndlr.pas, EffBestowCurse). Curse's touches one beside
// the caster for 10 rounds a level; Pools of Darkness's and Treasures' reaches
// 3 squares for 3 rounds a level (their spell tables, row 100).
void bestow_curse_takes_4_from_its_targets_blows()
{
    constexpr int bestow_curse = 200, cursed = 36, level = 7;
    for (const bool saves : {false, true})
    {
        const std::vector<Placed> placed{
            {"Mage", Side::party, {3, 3}, caster(ClassSlot::magic_user, level, {bestow_curse})},
            {"Orc", Side::opposition, {4, 3}, saves ? resolute() : victim()}};
        const auto cast = [&](rules::CombatSession &session)
        {
            cast_at(session, "Mage", bestow_curse, {"Orc"});
            check(has_effect(session, "Orc", cursed) == !saves, "A saving throw negates the curse");
        };
        check_equal(attack_modifier(placed, curse, "Orc", "Mage", cast), saves ? 0 : -4,
                    "What the curse takes from the blow");
    }
    for (const auto &[game, reach, minutes_a_level] :
         {std::tuple{curse, 1, 10}, std::tuple{darkness, 3, 3}, std::tuple{treasures, 3, 3}})
    {
        auto fight = arrange(
            {{"Mage", Side::party, {1, 3}, caster(ClassSlot::magic_user, level, {bestow_curse})},
             {"Near", Side::opposition, {1 + reach, 3}, victim()},
             {"Far", Side::opposition, {2 + reach, 3}, victim()}},
            game, 567);
        start_spell(*fight.session, "Mage", bestow_curse);
        check(!offered(*fight.session, "aim", "Far"), "The curse reaches no farther");
        const auto aim = offered(*fight.session, "aim", "Near");
        check(aim && fight.session->submit(*aim), "The curse reaches the nearer one");
        if (const auto done = offered(*fight.session, "aim_done"))
        {
            check(fight.session->submit(*done), "The aim is closed");
        }
        check_equal(effect_on(*fight.session, "Near", cursed).value().minutes,
                    minutes_a_level * level, "Bestow Curse's rounds");
    }
}

// The druid's Cure Light Wounds (298) heals one beside the caster 1d8, and no
// more than its wounds (Secret's magic.pas, SpellCureLightWounds).
void a_druid_cures_light_wounds_by_touch()
{
    constexpr int cure = 298;
    for (const int hit_points : {10, 100})
    {
        auto wounded = creature(100);
        wounded.hit_points = hit_points;
        auto fight = arrange({{"Druid", Side::party, {2, 3}, caster(ClassSlot::ranger, 9, {cure})},
                              {"Wounded", Side::party, {3, 3}, wounded},
                              {"Distant", Side::party, {5, 3}, wounded},
                              {"Orc", Side::opposition, {7, 7}, creature(100)}},
                             secret, 569);
        start_spell(*fight.session, "Druid", cure);
        check(!offered(*fight.session, "aim", "Distant"), "The cure needs a touch");
        std::vector<RolledDie> rolled;
        {
            const DiceTally tally{rolled};
            check(fight.session->submit(order(*fight.session, "aim", "Wounded")), "The touch");
            if (const auto done = offered(*fight.session, "aim_done"))
            {
                check(fight.session->submit(*done), "The aim is closed");
            }
        }
        check_equal(hit_points_of(*fight.session, "Wounded"),
                    std::min(hit_points + sum_of_first(rolled, 1, 8), 100),
                    "Hit Points after the druid's cure");
    }
}

// Stone to Flesh (313) in Treasures slays its stone guardian, and turns its
// stone golem to flesh for two of its turns, when plain weapons harm it (its
// magic.pas, SpellStoneToFlesh; effhndlr.pas, EffSlowAura).
void stone_to_flesh_undoes_treasures_creatures_of_stone()
{
    constexpr int stone_to_flesh = 313, never_ends = 255;
    const int dies_by_it = original::canonical_effect(134, treasures);
    const int golem_stone = original::canonical_effect(147, treasures);
    const auto mage = caster(ClassSlot::magic_user, 12, {stone_to_flesh});
    auto guardian = creature(100);
    guardian.effects.push_back({dies_by_it, 0, never_ends, false});
    auto slain = arrange({{"Mage", Side::party, {1, 3}, mage},
                          {"Guardian", Side::opposition, {4, 3}, guardian},
                          {"Orc", Side::opposition, {7, 7}, creature(100)}},
                         treasures, 571);
    cast_at(*slain.session, "Mage", stone_to_flesh, {"Guardian"});
    check(view_of(*slain.session, "Guardian").dead, "Stone to Flesh slays the stone guardian");

    auto golem = creature(100);
    golem.effects.push_back({golem_stone, 0, never_ends, false});
    for (const bool made_flesh : {false, true})
    {
        auto fight = arrange({{"Mage", Side::party, {1, 3}, mage},
                              {"Fighter", Side::party, {3, 3}, sure_striker()},
                              {"Golem", Side::opposition, {4, 3}, golem}},
                             treasures, 573);
        auto &session = *fight.session;
        if (made_flesh)
        {
            cast_at(session, "Mage", stone_to_flesh, {"Golem"});
        }
        const int strength = made_flesh ? 1 : never_ends;
        check_equal(effect_on(session, "Golem", golem_stone).value().strength, strength,
                    "The turns of flesh left");
        check((blow_takes(session, "Fighter", "Golem") > 0) == made_flesh,
              "A plain weapon harms the golem of flesh only");
    }
}

// Destruction (304): one beside the caster is gone for good, with no saving
// throw; magic resistance can turn it, and an iron golem takes no spell
// (Pools of Darkness's magic.pas, SpellDestruction).
void destruction_leaves_nothing_behind()
{
    constexpr int destruction = 304, iron_golem = 479, level = 11;
    const auto destroyed = [](const original::Combatant &target)
    {
        auto fight = arrange(
            {{"Priest", Side::party, {3, 3}, caster(ClassSlot::cleric, level, {destruction})},
             {"Target", Side::opposition, {4, 3}, target},
             {"Orc", Side::opposition, {7, 7}, creature(100)}},
            darkness, 575);
        cast_at(*fight.session, "Priest", destruction, {"Target"});
        const auto after = view_of(*fight.session, "Target");
        const bool gone = after.persistent.description == original::gone_description;
        check(gone == (after.hit_points == 0), "One destroyed has no Hit Points left");
        return gone;
    };
    check(destroyed(resolute()), "Destruction allows no saving throw");
    auto resistant = resolute();
    // Resisted on a d100 up to 100, as the caster is of level 11.
    resistant.magic_resistance = 100;
    check(!destroyed(resistant), "Magic resistance turns Destruction");
    auto golem = resolute();
    golem.effects.push_back({iron_golem, 0, 255, false});
    check(!destroyed(golem), "An iron golem takes no spell");
}

// Protection from Fire (309): on a ranger the druid's protection, which soaks
// 12 points of fire a caster level and wears away by what it took; on anyone
// else Resist Fire, which halves it (Pools of Darkness's magic.pas,
// SpellProtectionFromFire; effhndlr.pas, EffResistFireDruid).
void protection_from_fire_soaks_or_halves_it()
{
    constexpr int spell = 309, druids_ward = 519, resist_fire = 20, flame_strike = 174;
    constexpr int ranger_level = 16, caster_level = ranger_level - 7;
    for (const bool ranger : {false, true})
    {
        auto guarded = ranger ? caster(ClassSlot::ranger, 9, {}) : creature(200);
        guarded.initiative_bonus = 0;
        guarded.hit_points = guarded.max_hit_points = 200;
        guarded.saving_throws.fill(40);
        auto priest = caster(ClassSlot::cleric, 9, {flame_strike});
        priest.initiative_bonus = 0;
        auto fight = arrange(
            {{"Druid", Side::party, {2, 3}, caster(ClassSlot::ranger, ranger_level, {spell})},
             {"Guarded", Side::party, {3, 3}, guarded},
             {"Priest", Side::opposition, {7, 3}, priest}},
            darkness, 577);
        auto &session = *fight.session;
        cast_at(session, "Druid", spell, {"Guarded"});
        const auto ward = effect_on(session, "Guarded", ranger ? druids_ward : resist_fire);
        check(ward && ward->minutes == 0, "The protection has no end");
        const auto rolled = cast_at(session, "Priest", flame_strike, {"Guarded"});
        const int fire = sum_of_first(rolled, 6, 8);
        check_equal(200 - hit_points_of(session, "Guarded"), ranger ? 0 : fire / 2,
                    "The fire that reaches one protected");
        if (ranger)
        {
            // What is left of 12 points a level, in whole levels.
            check_equal(effect_on(session, "Guarded", druids_ward).value().strength,
                        (12 * caster_level - fire) / 12, "The protection wears away");
        }
    }
}

// Fire Touch (318): for a round a caster level each blow its bearer lands
// burns for 2d6 more, halved by a saving throw (Pools of Darkness's
// effhndlr.pas, EffFireTouch).
void fire_touch_burns_those_its_bearer_hits()
{
    constexpr int fire_touch = 318, burning = 521, level = 11;
    for (const bool saves : {false, true})
    {
        auto fight = arrange(
            {{"Mage", Side::party, {2, 3}, caster(ClassSlot::magic_user, level, {fire_touch})},
             {"Fighter", Side::party, {3, 3}, sure_striker()},
             {"Orc", Side::opposition, {4, 3}, saves ? resolute() : victim()}},
            darkness, 579);
        auto &session = *fight.session;
        cast_at(session, "Mage", fire_touch, {"Fighter"});
        check_equal(effect_on(session, "Fighter", burning).value().minutes, level,
                    "Fire Touch's rounds");
        until_turn_of(session, "Fighter");
        std::vector<RolledDie> rolled;
        {
            const DiceTally tally{rolled};
            check(session.submit(order(session, "melee", "Orc")), "The fighter strikes");
        }
        const int fire = sum_of_first(rolled, 2, 6);
        check_equal(100 - hit_points_of(session, "Orc"),
                    sum_of_first(rolled, 1, 2) + (saves ? fire / 2 : fire),
                    "The weapon's 1d2 and the fire");
    }
}

// Iron Skin (319): the caster is 4 harder to hit for a round a level (Pools of
// Darkness's effhndlr.pas, EffIronSkin).
void iron_skin_makes_the_caster_4_harder_to_hit()
{
    constexpr int iron_skin = 319, skin = 522, level = 11;
    const std::vector<Placed> placed{
        {"Mage", Side::party, {3, 3}, caster(ClassSlot::magic_user, level, {iron_skin})},
        {"Orc", Side::opposition, {4, 3}, creature(100)}};
    const auto cast = [](rules::CombatSession &session)
    {
        cast_unaimed(session, "Mage", iron_skin);
        check_equal(effect_on(session, "Mage", skin).value().minutes, level, "Iron Skin's rounds");
    };
    check_equal(attack_modifier(placed, darkness, "Orc", "Mage", cast), -4,
                "What Iron Skin takes from the blow");
}

// Otto's Irresistible Dance (321): a touch that must hit, with no saving
// throw; the dancer loses its turns for 1d4+1 rounds and is 4 easier to hit
// (Pools of Darkness's magic.pas, SpellIrresistibleDance and
// CalcSpellDuration; effhndlr.pas, EffDancing).
void ottos_dance_costs_turns_and_armor()
{
    constexpr int dance = 321, dancing = 518, level = 16;
    const auto placed = [](int thac0)
    {
        auto mage = caster(ClassSlot::magic_user, level, {dance});
        mage.thac0 = thac0;
        return std::vector<Placed>{{"Mage", Side::party, {3, 3}, mage},
                                   {"Fighter", Side::party, {5, 3}, creature(100)},
                                   {"Orc", Side::opposition, {4, 3}, resolute()},
                                   {"Witness", Side::opposition, {7, 7}, creature(100)}};
    };
    constexpr int never_misses = -20, never_hits = 60;
    auto missed = arrange(placed(never_hits), darkness, 581);
    cast_at(*missed.session, "Mage", dance, {"Orc"});
    check(!has_effect(*missed.session, "Orc", dancing), "A touch that misses starts no dance");

    auto fight = arrange(placed(never_misses), darkness, 581);
    const auto rolled = cast_at(*fight.session, "Mage", dance, {"Orc"});
    check_equal(static_cast<int>(rounds_until_it_acts(*fight.session, "Orc")),
                sum_of_first(rolled, 1, 4) + 1, "The dance's rounds");

    check_equal(attack_modifier(placed(never_misses), darkness, "Fighter", "Orc",
                                [](rules::CombatSession &session)
                                {
                                    cast_at(session, "Mage", dance, {"Orc"});
                                }),
                4, "The dancer is easier to hit");
}

// Dark Queen's ring of Free Action keeps its wearer from the dance.
void free_action_resists_ottos_dance()
{
    constexpr int dance = 321, dancing = 518;
    const int free_action = original::canonical_effect(150, dark_queen);
    for (const bool free : {false, true})
    {
        auto mage = caster(ClassSlot::magic_user, 16, {dance});
        mage.thac0 = -20;
        auto orc = resolute();
        if (free)
        {
            orc.effects.push_back({free_action, 0, 255, false});
        }
        auto fight =
            arrange({{"Mage", Side::party, {3, 3}, mage}, {"Orc", Side::opposition, {4, 3}, orc}},
                    dark_queen, 583);
        cast_at(*fight.session, "Mage", dance, {"Orc"});
        check(has_effect(*fight.session, "Orc", dancing) == !free, "Free Action stops the dance");
    }
}

// Mind Blank (322), cast in a fight: for a day no charm takes the one it is
// on (Pools of Darkness's magic.pas, CalcSpellDuration; effhndlr.pas,
// EffMindBlank).
void mind_blank_stops_a_charm()
{
    constexpr int mind_blank = 322, blank = 523, charm_monsters = 181, day = 1440;
    for (const bool guarded : {false, true})
    {
        auto wizard = caster(ClassSlot::magic_user, 9, {charm_monsters});
        wizard.initiative_bonus = 0;
        auto fight =
            arrange({{"Mage", Side::party, {1, 3}, caster(ClassSlot::magic_user, 16, {mind_blank})},
                     {"Fighter", Side::party, {3, 3}, victim()},
                     {"Wizard", Side::opposition, {6, 3}, wizard}},
                    darkness, 585);
        auto &session = *fight.session;
        if (guarded)
        {
            cast_at(session, "Mage", mind_blank, {"Fighter"});
            check_equal(effect_on(session, "Fighter", blank).value().minutes, day,
                        "Mind Blank's minutes");
        }
        cast_at(session, "Wizard", charm_monsters, {"Fighter"});
        check(view_of(session, "Fighter").side == (guarded ? Side::party : Side::opposition),
              "Mind Blank keeps the fighter on its side");
    }
}

// Meteor Swarm (324): four meteors land diagonally beside the aim. Each takes
// 10d4 from everyone on its way, with no saving throw, and as it bursts 10d4
// from everyone within a square of it, halved by a save (Pools of Darkness's
// magic.pas, SpellMeteorSwarm).
void meteor_swarm_bursts_four_times()
{
    constexpr int meteor_swarm = 324, meteors = 4, dice = 10;
    const auto losses = [](bool saves, std::vector<RolledDie> &rolled)
    {
        const auto numbers = saves ? resolute(500) : victim(500);
        auto fight = arrange(
            {{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 18, {meteor_swarm})},
             {"Aim", Side::opposition, {5, 3}, numbers},
             {"Beyond", Side::opposition, {5, 6}, numbers}},
            darkness, 587);
        rolled = cast_at_cell(*fight.session, "Mage", meteor_swarm, {5, 3});
        check_equal(hit_points_of(*fight.session, "Beyond"), 500, "2 squares from a burst is safe");
        return 500 - hit_points_of(*fight.session, "Aim");
    };
    std::vector<RolledDie> rolled;
    const int unsaved = losses(false, rolled);
    check_equal(unsaved, sum_of_first(rolled, meteors * dice, 4), "Four bursts of 10d4 at the aim");
    const int saved = losses(true, rolled);
    const auto fours = rolls_of(rolled, 4), naturals = rolls_of(rolled, 20);
    int halved = 0;
    for (std::size_t meteor = 0; meteor < meteors; ++meteor)
    {
        int burst = 0;
        for (std::size_t die = 0; die < dice; ++die)
        {
            burst += fours[meteor * dice + die];
        }
        halved += naturals[meteor] == 1 ? burst : burst / 2;
    }
    check_equal(saved, halved, "Each burst is halved by a save");

    // All four meteors pass over one beside the caster.
    auto fight =
        arrange({{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 18, {meteor_swarm})},
                 {"In the way", Side::opposition, {1, 3}, resolute(500)}},
                darkness, 587);
    rolled = cast_at_cell(*fight.session, "Mage", meteor_swarm, {5, 3});
    check_equal(500 - hit_points_of(*fight.session, "In the way"),
                sum_of_first(rolled, meteors * dice, 4), "One in the way takes each meteor whole");
}

// The rows Pools of Darkness and Treasures give other durations or a saving
// throw than the earlier games' (their gdconsts.pas, spellTable): each effect
// lasts its row's rounds on one that fails its save, and one that makes it is
// spared where the row says that a save negates.
void the_later_tables_durations_and_saves_hold()
{
    enum class Aim
    {
        target,
        square,
        itself
    };

    struct Row
    {
        int spell;
        ClassSlot slot;
        int effect, minutes, minutes_a_level;
        bool save_negates;
        Aim aim;
    };

    static constexpr std::array rows{
        Row{2, ClassSlot::cleric, 2, 6, 0, false, Aim::square},
        Row{7, ClassSlot::cleric, 9, 0, 3, false, Aim::target},
        Row{17, ClassSlot::magic_user, 9, 0, 2, false, Aim::target},
        Row{19, ClassSlot::magic_user, 17, 0, 5, false, Aim::itself},
        Row{21, ClassSlot::magic_user, 53, 0, 5, false, Aim::square},
        Row{24, ClassSlot::cleric, 20, 0, 10, false, Aim::target},
        Row{25, ClassSlot::cleric, 21, 0, 2, true, Aim::target},
        Row{33, ClassSlot::magic_user, 29, 0, 1, true, Aim::target},
        Row{44, ClassSlot::cleric, 36, 0, 10, true, Aim::target},
        Row{45, ClassSlot::magic_user, 37, 0, 1, false, Aim::itself},
        Row{169, ClassSlot::cleric, 45, 0, 10, false, Aim::target},
    };
    constexpr int level = 9;
    for (const auto game : {darkness, treasures})
    {
        for (const auto &row : rows)
        {
            for (const bool saves : {false, true})
            {
                const std::string what = "Spell " + std::to_string(row.spell);
                auto priest = caster(row.slot, level, {row.spell});
                priest.thac0 = -20;
                // Curse's row passes over one in contact with the other side.
                rules::Cell target{4, 3};
                if (row.aim == Aim::square)
                {
                    target.x = 6;
                }
                auto fight =
                    arrange({{"Caster", Side::party, {3, 3}, priest},
                             {"Target", Side::opposition, target, saves ? resolute() : victim()},
                             // Its turn keeps the round, and so the full time, going.
                             {"Witness", Side::opposition, {7, 7}, creature(1000, 20)}},
                            game, 589);
                auto &session = *fight.session;
                switch (row.aim)
                {
                case Aim::target:
                    cast_at(session, "Caster", row.spell, {"Target"});
                    break;
                case Aim::square:
                    cast_at_cell(session, "Caster", row.spell, {6, 3});
                    break;
                case Aim::itself:
                    cast_unaimed(session, "Caster", row.spell);
                    break;
                }
                const auto effect =
                    effect_on(session, row.aim == Aim::itself ? "Caster" : "Target", row.effect);
                check(effect.has_value() == !(saves && row.save_negates),
                      what + (saves ? " on one that saves" : " on one that fails its save"));
                if (effect)
                {
                    check_equal(effect->minutes, row.minutes + row.minutes_a_level * level,
                                what + "'s rounds");
                }
            }
        }
    }
}

// The games whose clerics have the deity gifts, and the kit, which keeps them.
constexpr std::array gift_games{champions, GoldBoxGame::death_knights_of_krynn, dark_queen,
                                GoldBoxGame::unlimited_adventures};

// The gift of Silence 15' Radius (502): those in its area that fail to save
// are silenced for 2 rounds a level, and cast nothing (Champions' spell table,
// row 102; effhndlr.pas, EffSilence), nor does anyone a square from them.
void the_gift_of_silence_stops_casting()
{
    constexpr int silence = 502, silenced = 21, magic_missile = 15, level = 6;
    for (const auto game : gift_games)
    {
        for (const bool saves : {false, true})
        {
            auto mage = caster(ClassSlot::magic_user, 5, {magic_missile});
            mage.initiative_bonus = 0;
            mage.saving_throws.fill(saves ? -20 : 40);
            auto fight = arrange(
                {{"Priest", Side::party, {0, 3}, caster(ClassSlot::cleric, level, {silence})},
                 {"Mage", Side::opposition, {5, 3}, mage},
                 {"Neighbor", Side::opposition, {5, 4}, mage}},
                game, 592);
            auto &session = *fight.session;
            cast_at(session, "Priest", silence, {"Mage"});
            const auto effect = effect_on(session, "Mage", silenced);
            check(effect.has_value() == !saves, "A saving throw negates the gift of Silence");
            check(!effect || effect->minutes == 2 * level, "Silence lasts 2 rounds a level");
            for (const std::string_view name : {"Mage", "Neighbor"})
            {
                until_turn_of(session, name);
                check(cast_command(session, magic_missile).has_value() == saves,
                      std::string(name) + " casts nothing in the silence");
            }
        }
    }
}

// The gift of Remove Curse (504) in a fight lifts a curse and lays nothing,
// though Champions' row names the effect of Curse (its spell table, row 104;
// magic.pas, SpellRemoveCurse).
void the_gift_of_remove_curse_lifts_a_curse()
{
    constexpr int remove_curse = 504, cursed = 36;
    for (const auto game : gift_games)
    {
        auto fighter = creature(100);
        fighter.effects.push_back({cursed, 0, 4, false});
        auto fight =
            arrange({{"Priest", Side::party, {2, 3}, caster(ClassSlot::cleric, 5, {remove_curse})},
                     {"Fighter", Side::party, {3, 3}, fighter},
                     {"Orc", Side::opposition, {7, 7}, creature(100)}},
                    game, 593);
        cast_at(*fight.session, "Priest", remove_curse, {"Fighter"});
        check(numbers_of(*fight.session, "Fighter").effects.empty(),
              "The curse is lifted and no effect laid");
    }
}

// The gift of Bless (505) in a fight: for 6 rounds those of the caster's side
// with no enemy beside them strike 1 better (Champions' spell table, row 105;
// magic.pas, SpellBless).
void the_gift_of_bless_steadies_the_party()
{
    constexpr int bless = 505, blessed = 1;
    for (const auto game : gift_games)
    {
        const std::vector<Placed> placed{
            {"Priest", Side::party, {1, 3}, caster(ClassSlot::cleric, 5, {bless})},
            {"Fighter", Side::party, {2, 3}, creature(100)},
            {"Embattled", Side::party, {1, 5}, creature(100)},
            {"Foe", Side::opposition, {1, 6}, creature(100)},
            {"Orc", Side::opposition, {4, 3}, creature(100)}};
        auto fight = arrange(placed, game, 595);
        cast_at_cell(*fight.session, "Priest", bless, {2, 3});
        check_equal(effect_on(*fight.session, "Fighter", blessed).value().minutes, 6,
                    "Bless's rounds");
        check(!has_effect(*fight.session, "Embattled", blessed) &&
                  !has_effect(*fight.session, "Orc", blessed),
              "Bless passes over one beside an enemy, and the enemy");
        const auto step_up = [](rules::CombatSession &session)
        {
            cast_at_cell(session, "Priest", bless, {2, 3});
            until_turn_of(session, "Fighter");
            const auto step = offered(session, "move", {}, rules::Cell{3, 3});
            check(step && session.submit(*step), "The fighter steps up to the orc");
        };
        check_equal(attack_modifier(placed, game, "Fighter", "Orc", step_up), 1,
                    "What Bless adds to the blow");
    }
}

// The gift of Charm Person (506): one that fails its save fights for the
// caster. Champions' takes no monster its record does not call a person, such
// as a draconian or one of the undead, and no large one (its magic.pas,
// SpellCharmPerson).
void the_gift_of_charm_person_takes_a_person()
{
    constexpr int gift = 506, magic_users = 10;
    auto person = victim();
    person.traits = original::trait::person;
    auto steadfast = resolute();
    steadfast.traits = original::trait::person;
    for (const auto game : gift_games)
    {
        check(side_after(game, gift, ClassSlot::cleric, person) == Side::party,
              "A person that fails its save is charmed");
        check(side_after(game, gift, ClassSlot::cleric, steadfast) == Side::opposition,
              "A saving throw negates the charm");
    }
    auto giant = person;
    giant.large = true;
    for (const auto &[spell, slot] :
         {std::pair{gift, ClassSlot::cleric}, std::pair{magic_users, ClassSlot::magic_user}})
    {
        check(side_after(champions, spell, slot, victim()) == Side::opposition,
              "A draconian is no person to charm");
        check(side_after(champions, spell, slot, giant) == Side::opposition,
              "Nor is a large creature");
    }
}

// The gift of Burning Hands (507): the caster's level in fire on one beside
// it, with no saving throw (Champions' spell table, row 107; magic.pas,
// SpellBurningHands).
void the_gift_of_burning_hands_burns_by_the_level()
{
    constexpr int burning_hands = 507;
    for (const auto game : gift_games)
    {
        for (const int level : {3, 9})
        {
            auto fight = arrange(
                {{"Priest", Side::party, {3, 3}, caster(ClassSlot::cleric, level, {burning_hands})},
                 {"Orc", Side::opposition, {4, 3}, resolute()}},
                game, 597);
            cast_at(*fight.session, "Priest", burning_hands, {"Orc"});
            check_equal(100 - hit_points_of(*fight.session, "Orc"), level,
                        "Burning Hands' fire at level " + std::to_string(level));
        }
    }
}

// Dark Queen's robed magic-users cast a level lower while their moon is low
// and, above level 5, a level higher while it is full (its hero.c,
// caster_level): their Shield lasts 5 rounds a level cast.
void dark_queens_moons_move_the_caster_level()
{
    constexpr int shield = 19, shielded = 17, white_robe = 1;

    enum Phase
    {
        low = 0,
        waxing = 1,
        full = 2
    };

    for (const auto &[level, phase, cast_level] :
         {std::tuple{9, low, 8}, std::tuple{9, waxing, 9}, std::tuple{9, full, 10},
          std::tuple{5, low, 4}, std::tuple{5, full, 5}})
    {
        auto mage = caster(ClassSlot::magic_user, level, {shield});
        mage.effects.push_back(
            {original::death_knights_effect::casting_moon, 0, 4 * white_robe + phase, false});
        auto fight = arrange(
            {{"Mage", Side::party, {1, 3}, mage}, {"Orc", Side::opposition, {7, 7}, creature(100)}},
            dark_queen, 599);
        cast_unaimed(*fight.session, "Mage", shield);
        check_equal(effect_on(*fight.session, "Mage", shielded).value().minutes, 5 * cast_level,
                    "Shield's rounds at level " + std::to_string(level) + ", moon " +
                        std::to_string(phase));
    }
}

// A character of this game, its class level raised to `level`, with one spell
// prepared.
rules::CharacterSheet camp_caster(GoldBoxGame game, const std::string &profession, ClassSlot slot,
                                  int level, int spell)
{
    const auto creation = original::character_rules(original::default_aging, game);
    RandomState random{23};
    rules::CharacterDraft draft;
    draft.name = "Aldo";
    draft.race = krynn_game(game) ? "krynn_human" : "human";
    draft.gender = "male";
    draft.character_class = profession;
    // A god whose clerics roll no healing die of their own.
    draft.background = krynn_game(game) ? "paladine" : "";
    draft.alignment = "lawful_good";
    creation->roll_in_place(draft, random);
    auto sheet = creation->evaluate(draft, rules::NameRequirement::required);
    sheet.original->class_levels[static_cast<std::size_t>(slot)] = level;
    sheet.prepared_spells.assign(1, original::spell_id(spell));
    return sheet;
}

rules::VitalState whole(const rules::CharacterSheet &sheet)
{
    return {sheet.hit_points, false, {}, {}};
}

// A member's state as a fight left it, with these effects on it.
rules::VitalState left_with(const rules::CharacterSheet &sheet,
                            std::vector<original::Effect> effects, bool dead = false)
{
    original::Combatant numbers;
    numbers.effects = std::move(effects);
    return {dead ? 0 : sheet.hit_points, dead, numbers.encode(), {}};
}

std::optional<original::Effect> camp_effect(const rules::VitalState &state, GoldBoxGame game,
                                            int code)
{
    const auto conditions = original::carried_state(state.resources, game).conditions;
    const auto found = std::ranges::find(conditions, code, &original::Effect::code);
    return found == conditions.end() ? std::nullopt : std::optional{*found};
}

// The caster, in this state, casts its one spell in camp on the target, and has
// it no more.
// Returns the dice rolled.
std::vector<RolledDie> cast_in_camp(GoldBoxGame game, const rules::CharacterSheet &user,
                                    rules::VitalState &own, int spell,
                                    const rules::CharacterSheet &target,
                                    rules::VitalState &target_state)
{
    const auto module = original::rules_module({{}, {}, game});
    RandomState random{29};
    std::vector<RolledDie> rolled;
    const DiceTally tally{rolled};
    module->use_camp_action(user, own, target, target_state, "cast:" + original::spell_id(spell),
                            random);
    check(module->camp_actions(user, own).empty(), "The spell cast in camp is spent");
    return rolled;
}

// The wards cast in camp on a member, by its game's table: the effect lies on
// the chosen member until its last minute (their gdconsts.pas).
void wards_cast_in_camp_last_their_minutes()
{
    struct Ward
    {
        GoldBoxGame game;
        std::string profession;
        ClassSlot slot;
        int level, spell, effect, minutes;
    };

    const std::vector<Ward> wards{
        {curse, "cleric", ClassSlot::cleric, 7, 169, 45, 70},
        {darkness, "magic_user", ClassSlot::magic_user, 11, 318, 521, 11},
        {GoldBoxGame::unlimited_adventures, "cleric", ClassSlot::cleric, 7, 503, 5, 10},
        {champions, "cleric", ClassSlot::cleric, 7, 501, 45, 14},
        {GoldBoxGame::death_knights_of_krynn, "cleric", ClassSlot::cleric, 7, 501, 45, 14},
        {dark_queen, "cleric", ClassSlot::cleric, 7, 501, 45, 14},
        {GoldBoxGame::unlimited_adventures, "cleric", ClassSlot::cleric, 7, 501, 45, 14},
    };
    for (const auto &ward : wards)
    {
        const std::string what = "Camp spell " + std::to_string(ward.spell);
        const auto user =
            camp_caster(ward.game, ward.profession, ward.slot, ward.level, ward.spell);
        auto member = whole(user);
        cast_in_camp(ward.game, user, member, ward.spell, user, member);
        const auto laid = camp_effect(member, ward.game, ward.effect);
        check(laid.has_value(), what + " lies on the member");
        check_equal(laid->minutes, ward.minutes, what + "'s minutes");
        const auto module = original::rules_module({{}, {}, ward.game});
        const auto last = static_cast<std::uint64_t>(ward.minutes);
        module->pass_time(member, user, 0, last - 1);
        check(camp_effect(member, ward.game, ward.effect).has_value(),
              what + " lasts to its last minute");
        module->pass_time(member, user, last - 1, last);
        check(!camp_effect(member, ward.game, ward.effect), what + " then ends");
    }
}

// The druid's Cure Light Wounds (298) heals 1d8 in camp too.
void a_druid_cures_light_wounds_in_camp()
{
    constexpr int cure = 298;
    const auto druid = camp_caster(secret, "ranger", ClassSlot::ranger, 10, cure);
    auto patient = druid;
    patient.hit_points = 50;
    rules::VitalState wounded{1, false, {}, {}};
    auto own = whole(druid);
    const auto rolled = cast_in_camp(secret, druid, own, cure, patient, wounded);
    check_equal(wounded.hit_points, 1 + sum_of_first(rolled, 1, 8), "Hit Points after the cure");
}

// The Pools of Darkness ranger's Cure Disease (306) and Neutralize Poison
// (307), and the gift of Remove Curse (504), cast in camp: the first takes a
// disease and what it brought, the second stands one killed by poison up
// again, and the third lifts a curse (magic.pas, SpellCureDisease,
// SpellNeutralizePoison and SpellRemoveCurse).
void camp_cures_take_away_what_they_name()
{
    constexpr int cure_disease = 306, neutralize_poison = 307, remove_curse = 504;
    constexpr int blind = 33, diseased = 34, weakening = 43, wasting = 44, cursed = 36;
    constexpr int poisoned = 55, bane = 2;
    const auto healer = camp_caster(darkness, "ranger", ClassSlot::ranger, 16, cure_disease);
    auto sick = left_with(healer, {{diseased, 0, 5, false},
                                   {weakening, 0, 5, false},
                                   {wasting, 0, 5, false},
                                   {blind, 0, 5, false}});
    auto healers_own = whole(healer);
    cast_in_camp(darkness, healer, healers_own, cure_disease, healer, sick);
    check(!camp_effect(sick, darkness, diseased) && !camp_effect(sick, darkness, weakening) &&
              !camp_effect(sick, darkness, wasting),
          "Cure Disease takes the disease and what it brought");
    check(camp_effect(sick, darkness, blind).has_value(), "It leaves blindness");

    const auto purger = camp_caster(darkness, "ranger", ClassSlot::ranger, 16, neutralize_poison);
    auto dead = left_with(purger, {{poisoned, 0, 0, false}}, true);
    auto purgers_own = whole(purger);
    cast_in_camp(darkness, purger, purgers_own, neutralize_poison, purger, dead);
    check(!dead.dead && dead.hit_points == 1 && !camp_effect(dead, darkness, poisoned),
          "One killed by poison stands again with 1 Hit Point");

    for (const auto game : gift_games)
    {
        const auto priest = camp_caster(game, "cleric", ClassSlot::cleric, 5, remove_curse);
        auto hexed = left_with(priest, {{cursed, 0, 4, false}});
        auto own = whole(priest);
        cast_in_camp(game, priest, own, remove_curse, priest, hexed);
        check(!camp_effect(hexed, game, cursed) && !camp_effect(hexed, game, bane),
              "Remove Curse lifts the curse and lays none");
    }
}

// The gift of Bless (505) in camp blesses every living member for 6 minutes.
void the_gift_of_bless_in_camp_covers_the_living()
{
    constexpr int bless = 505, blessed = 1;
    for (const auto game : gift_games)
    {
        const auto priest = camp_caster(game, "cleric", ClassSlot::cleric, 5, bless);
        auto own = whole(priest), companion = whole(priest);
        rules::VitalState dead{0, true, {}, {}};
        std::vector<rules::CampTarget> party{{priest, own}, {priest, companion}, {priest, dead}};
        const auto module = original::rules_module({{}, {}, game});
        RandomState random{31};
        module->use_party_camp_action(priest, own, party, "cast:" + original::spell_id(bless),
                                      random);
        for (const auto &member : {own, companion})
        {
            const auto blessing = camp_effect(member, game, blessed);
            check(blessing && blessing->minutes == 6, "Each living member is blessed 6 minutes");
        }
        check(!camp_effect(dead, game, blessed), "The dead are not");
    }
}

// Gateway's Blink (45) can be cast in camp, on the caster for a minute a
// level (its spell table, row 45), and is still on it when a fight begins.
void gateways_blink_cast_in_camp_lasts_into_a_fight()
{
    constexpr int blink = 45, blinking = 37, level = 9;
    const auto mage = camp_caster(gateway, "magic_user", ClassSlot::magic_user, level, blink);
    const auto module = original::rules_module({{}, {}, gateway});
    auto own = whole(mage);
    RandomState random{37};
    module->use_camp_action(mage, own, mage, own, "cast:" + original::spell_id(blink), random);
    check_equal(camp_effect(own, gateway, blinking).value().minutes, level, "Blink's minutes");
    auto fight = arrange(
        {{"Mage", Side::party, {3, 3}, {}}, {"Orc", Side::opposition, {4, 3}, creature(100)}},
        gateway, 601,
        [&](rules::Encounter &encounter)
        {
            auto &member = encounter.participants.front();
            member.character_profile = module->character_profile(mage, {}).data;
            member.state = own;
        });
    check(has_effect(*fight.session, "Mage", blinking), "The mage blinks as the fight begins");
}

// Poison (168) strikes its target at once: it saves against poison or dies,
// and the caster gains nothing (every game's magic.pas, SpellPoison, or
// spellfx.c; effhndlr.pas, PoisonTarget).
void poison_slays_its_target()
{
    constexpr int poison = 168, poison_attack = 64;
    for (const auto game :
         {curse, secret, gateway, darkness, treasures, champions, death_knights, dark_queen, kit})
    {
        for (const bool saves : {false, true})
        {
            auto fight =
                arrange({{"Priest", Side::party, {3, 3}, caster(ClassSlot::cleric, 9, {poison})},
                         {"Orc", Side::opposition, {4, 3}, saves ? resolute() : victim()},
                         {"Witness", Side::opposition, {7, 7}, victim()}},
                        game, 1);
            cast_at(*fight.session, "Priest", poison, {"Orc"});
            check(view_of(*fight.session, "Orc").dead != saves,
                  "Only one that fails its save dies of the poison");
            check(!has_effect(*fight.session, "Priest", poison_attack), "The caster gains nothing");
        }
    }
}

// What turns a spell's effect away turns Poison (168) away before the save:
// an iron golem takes no spell (Secret's magic.pas, SpellPoison, condition 9),
// and Death Knights' poison spares one immune to death magic (its
// effhndlr.pas, PoisonTarget).
void poison_spares_the_immune()
{
    constexpr int poison = 168, iron_golem = 479;
    auto golem = victim();
    golem.effects.assign(1, {iron_golem, 0, 255, false});
    auto undying = victim();
    undying.traits = original::trait::immune_to_death_magic;
    for (const auto &[game, target] : {std::pair{secret, golem}, std::pair{death_knights, undying}})
    {
        auto fight =
            arrange({{"Priest", Side::party, {3, 3}, caster(ClassSlot::cleric, 9, {poison})},
                     {"Target", Side::opposition, {4, 3}, target}},
                    game, 1);
        cast_at(*fight.session, "Priest", poison, {"Target"});
        check_equal(hit_points_of(*fight.session, "Target"), 100, "Hit Points of one immune");
    }
}

// Dispel Evil (173) lasts a round a caster level (row 73: 0 and 1 a level).
void dispel_evil_ends_after_a_round_a_level()
{
    constexpr int dispel_evil = 173, ward = 204, touch = 345, level = 9;
    for (const auto game :
         {curse, secret, gateway, darkness, treasures, death_knights, dark_queen, kit})
    {
        auto fight = arrange(
            {{"Priest", Side::party, {1, 3}, caster(ClassSlot::cleric, level, {dispel_evil})},
             {"Orc", Side::opposition, {6, 3}, victim()}},
            game, 1);
        cast_unaimed(*fight.session, "Priest", dispel_evil);
        for (const int effect : {ward, touch})
        {
            check_equal(effect_on(*fight.session, "Priest", effect).value().minutes, level,
                        "Dispel Evil's rounds");
        }
    }
}

// The spells whose procedures are empty in Champions (its magic.pas, spells 72 to
// 74, 76, 78 to 80, 91 to 93 and 98): each is spent and nothing comes of it.
void champions_empty_spells_do_nothing()
{
    constexpr int cloudkill = 191;
    constexpr rules::Cell orcs_cell{4, 3};
    for (const int spell : {172, 173, 174, 176, 178, 179, 180, cloudkill, 192, 193, 198})
    {
        const auto named = "Champions' spell " + std::to_string(spell);
        auto priest = caster(ClassSlot::cleric, 9, {spell});
        priest.thac0 = -20;
        auto fight = arrange({{"Caster", Side::party, {3, 3}, priest},
                              {"Orc", Side::opposition, orcs_cell, victim()}},
                             champions, 1);
        auto &session = *fight.session;
        start_spell(session, "Caster", spell);
        auto aim = offered(session, "aim", "Orc");
        if (!aim)
        {
            aim = offered(session, "aim", {}, orcs_cell);
        }
        if (aim)
        {
            check(session.submit(*aim), named + " is aimed");
        }
        if (const auto done = offered(session, "aim_done"))
        {
            check(session.submit(*done), named + "'s aim is closed");
        }
        until_turn_of(session, "Orc");
        check(logged(session, "{name} casts {spell}.", "Caster") == 1 &&
                  numbers_of(session, "Caster").spells.empty(),
              named + " is spent");
        check(hit_points_of(session, "Orc") == 100 && numbers_of(session, "Orc").effects.empty() &&
                  numbers_of(session, "Caster").effects.empty(),
              named + " does nothing");
    }
}

// Invisibility to Animals (180) cast in a fight lays the effect its table names
// in the other two Krynn games (Death Knights' magic.pas,
// SpellInvisibilityToAnimals; Dark Queen's spellfx.c, spell_invis_animals): 69,
// which in Death Knights is a paralysing touch.
void krynns_later_games_cast_invisibility_to_animals()
{
    constexpr int spell = 180, unseen = 269, paralyzing_touch = 1469;
    for (const auto &[game, effect] :
         {std::pair{death_knights, paralyzing_touch}, std::pair{dark_queen, unseen}})
    {
        auto fight =
            arrange({{"Druid", Side::party, {2, 3}, caster(ClassSlot::ranger, 12, {spell})},
                     {"Friend", Side::party, {3, 3}, creature(100)},
                     {"Orc", Side::opposition, {7, 7}, creature(100)}},
                    game, 543);
        cast_at(*fight.session, "Druid", spell, {"Friend"});
        check(has_effect(*fight.session, "Friend", effect), "The spell lays its table's effect");
    }
}

// Raise Dead (175) cast in Champions' camp is spent and raises nobody: its
// procedure is empty (magic.pas, SpellRaiseDead).
void champions_raise_dead_raises_nobody()
{
    constexpr int raise_dead = 175;
    const auto priest = camp_caster(champions, "cleric", ClassSlot::cleric, 9, raise_dead);
    auto fallen = left_with(priest, {}, true);
    auto own = whole(priest);
    cast_in_camp(champions, priest, own, raise_dead, priest, fallen);
    check(fallen.dead, "Champions' Raise Dead raises nobody");
}

// The Krynn games' poison resistance (Champions' and Death Knights' effect 116,
// Dark Queen's 146) adds its strength to the save against a poisoned touch, and
// takes away a strong poison's penalty (their PoisonTarget; Dark Queen's
// fxcombat.c, fx_poison_attack).
void poison_resistance_helps_krynns_saves()
{
    constexpr int poison = 168, strong_poison = 486, strength = 3;
    for (const auto &[game, resistance] :
         {std::pair{champions, 1516}, std::pair{death_knights, 1816}, std::pair{dark_queen, 2146}})
    {
        const auto save_against = [&](const original::Effect &held, bool strong)
        {
            return save_modifier(
                [&](int save_number, std::vector<RolledDie> &rolled)
                {
                    auto target = creature(100);
                    target.saving_throws.fill(save_number);
                    target.effects.assign(1, held);
                    auto snake = sure_striker();
                    snake.effects.assign(1, {strong_poison, 0, 255, false});
                    auto fight = arrange({{"Striker",
                                           Side::party,
                                           {3, 3},
                                           strong ? snake : caster(ClassSlot::cleric, 9, {poison})},
                                          {"Target", Side::opposition, {4, 3}, target}},
                                         game, 1);
                    auto &session = *fight.session;
                    if (strong)
                    {
                        until_turn_of(session, "Striker");
                        std::vector<RolledDie> dice;
                        {
                            const DiceTally tally{dice};
                            (void)blow_takes(session, "Striker", "Target");
                        }
                        // The blow's own attack roll is the first d20.
                        const auto to_hit = std::ranges::find(dice, 20, &RolledDie::sides);
                        rolled.assign(std::next(to_hit), dice.end());
                    }
                    else
                    {
                        rolled = cast_at(session, "Striker", poison, {"Target"});
                    }
                    return !view_of(session, "Target").dead;
                });
        };
        constexpr original::Effect nothing_much{1, 0, 0, false};
        const original::Effect resists{resistance, 0, strength, false};
        const int plain = save_against(nothing_much, false);
        check_equal(save_against(resists, false) - plain, strength,
                    "What poison resistance adds to the save");
        check_equal(save_against(nothing_much, true) - plain, -2, "A strong poison's penalty");
        check_equal(save_against(resists, true) - plain, 0,
                    "A strong poison's penalty on one who resists poison");
    }
}

// A Periapt of Proof against Poison gives Champions' effect 116 at strength 255
// (effhndlr.pas, EffGrantItemEffect), which the original's signed byte wrapped
// to -1; it counts in full, so only a natural 1 fails.
void a_periapt_is_proof_against_poison()
{
    constexpr int poison = 168, resistance = 1516, items_strength = 255;
    auto wearer = victim();
    wearer.effects.assign(1, {resistance, 0, items_strength, true});
    auto fight = arrange({{"Priest", Side::party, {3, 3}, caster(ClassSlot::cleric, 9, {poison})},
                          {"Wearer", Side::opposition, {4, 3}, wearer}},
                         champions, 1);
    cast_at(*fight.session, "Priest", poison, {"Wearer"});
    check(!view_of(*fight.session, "Wearer").dead, "The periapt's wearer lives");
}

// The Elixir of Youth (263) can be drunk in a fight in Secret, Pools of
// Darkness and Treasures (their row 63).
void youth_is_drunk_in_a_fight()
{
    constexpr int youth = 263, age_in_years = original::age_in_years, years = 40;
    for (const auto game : {secret, darkness, treasures})
    {
        auto drinker = holder_of(youth);
        drinker.effects.assign(1, {age_in_years, 0, years, false});
        auto fight = arrange(
            {{"User", Side::party, {1, 3}, drinker}, {"Orc", Side::opposition, {6, 3}, victim()}},
            game, 1);
        use_item(*fight.session, "User", youth);
        const int younger =
            years - effect_on(*fight.session, "User", age_in_years).value().strength;
        check(younger >= 2 && younger <= 5, "The elixir takes 1d4+1 years");
    }
}

// An item whose power is numbered past 255 casts that power in a fight, and
// spends its own charge: Secret's Disintegrate (311), not Slow (55).
void an_items_later_spell_is_the_one_cast()
{
    constexpr int disintegrate = 311;
    auto fight = arrange({{"User", Side::party, {1, 3}, holder_of(disintegrate)},
                          {"Orc", Side::opposition, {3, 3}, victim()}},
                         secret, 1);
    auto &session = *fight.session;
    use_item(session, "User", disintegrate);
    check(session.submit(order(session, "aim", "Orc")), "The item is aimed");
    check(hit_points_of(session, "Orc") == 0, "The orc is disintegrated");
    check(!offered(session, "use"), "The item's one charge is spent");
}

// Destruction (304) leaves one immune to death magic alone (Pools of
// Darkness's and Treasures' magic.pas, SpellDestruction; the C games' spellfx.c).
void destruction_spares_one_immune_to_death_magic()
{
    constexpr int destruction = 304;
    auto immune = resolute();
    immune.traits = original::trait::immune_to_death_magic;
    for (const auto game : {darkness, treasures, dark_queen, kit})
    {
        auto fight =
            arrange({{"Priest", Side::party, {3, 3}, caster(ClassSlot::cleric, 14, {destruction})},
                     {"Target", Side::opposition, {4, 3}, immune},
                     {"Orc", Side::opposition, {7, 7}, creature(100)}},
                    game, 1);
        cast_at(*fight.session, "Priest", destruction, {"Target"});
        check_equal(hit_points_of(*fight.session, "Target"), 100, "Hit Points of one immune");
    }
}

// One of these classes' levels.
original::Combatant classed(std::initializer_list<std::pair<ClassSlot, int>> levels, int race)
{
    auto c = creature(100);
    c.race = race;
    for (const auto &[slot, level] : levels)
    {
        c.class_levels[static_cast<std::size_t>(slot)] = level;
        c.level = std::max(c.level, level);
    }
    return c;
}

// The change a class makes to its save against Feeblemind.
int feeblemind_modifier(GoldBoxGame game, const original::Combatant &numbers)
{
    constexpr int feeblemind = 193, feebleminded = 268;
    return save_modifier(
        [&](int save_number, std::vector<RolledDie> &rolled)
        {
            auto target = numbers;
            target.saving_throws.fill(save_number);
            auto fight = arrange(
                {{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {feeblemind})},
                 {"Target", Side::opposition, {5, 3}, target}},
                game, 513);
            rolled = cast_at(*fight.session, "Mage", feeblemind, {"Target"});
            return !has_effect(*fight.session, "Target", feebleminded);
        });
}

// Outside Secret only a cleric or a magic-user of that class alone has its own
// change to the save against Feeblemind; one of several classes saves 2 worse
// as anyone else (Curse's magic.pas, SpellFeeblemind, which reads charClass).
void feeblemind_reads_the_whole_class()
{
    constexpr int elf = 2;
    for (const auto game : {curse, gateway, darkness, treasures, dark_queen, kit})
    {
        check_equal(feeblemind_modifier(
                        game, classed({{ClassSlot::cleric, 5}, {ClassSlot::fighter, 5}}, elf)),
                    -2, "A cleric/fighter's save against Feeblemind");
        check_equal(feeblemind_modifier(
                        game, classed({{ClassSlot::fighter, 5}, {ClassSlot::magic_user, 5}}, elf)),
                    -2, "A fighter/magic-user's save against Feeblemind");
    }
}

// Secret's Feeblemind (193) takes rangers, paladins and those with a cleric's
// or a magic-user's magic, each with its own change to the save, and leaves
// everyone else alone (its magic.pas, SpellFeeblemind).
void secrets_feeblemind_goes_by_class()
{
    constexpr int feeblemind = 193, feebleminded = 268, elf = 2, human = 7;
    using C = ClassSlot;
    for (const auto &[numbers, modifier] :
         {std::pair{classed({{C::cleric, 9}}, human), 1},
          std::pair{classed({{C::cleric, 5}, {C::fighter, 5}}, elf), 1},
          std::pair{classed({{C::ranger, 7}}, human), 0},
          std::pair{classed({{C::ranger, 8}}, human), -1},
          std::pair{classed({{C::ranger, 9}}, human), -2},
          std::pair{classed({{C::paladin, 8}}, human), 0},
          std::pair{classed({{C::paladin, 9}}, human), -4},
          std::pair{classed({{C::magic_user, 5}}, human), -4},
          std::pair{classed({{C::magic_user, 5}}, elf), -2},
          std::pair{classed({{C::fighter, 5}, {C::magic_user, 5}}, elf), -2},
          std::pair{classed({{C::cleric, 5}, {C::magic_user, 5}}, elf), -2}})
    {
        check_equal(feeblemind_modifier(secret, numbers), modifier,
                    "What Secret's Feeblemind changes the save by");
    }
    for (auto spared : {classed({{C::fighter, 9}}, human), classed({{C::thief, 9}}, human),
                        classed({{C::fighter, 5}, {C::thief, 5}}, elf), creature(100)})
    {
        spared.saving_throws.fill(40);
        auto fight = arrange({{"Mage", Side::party, {0, 3}, caster(C::magic_user, 9, {feeblemind})},
                              {"Target", Side::opposition, {5, 3}, spared}},
                             secret, 1);
        cast_at(*fight.session, "Mage", feeblemind, {"Target"});
        check(!has_effect(*fight.session, "Target", feebleminded),
              "A fighter, a thief or a monster is unaffected");
    }
}

// Feeblemind (193) stops its target casting and leaves its spells memorized,
// but for one it is casting, which is lost (Curse's effhndlr.pas,
// EffFeeblemind).
void feeblemind_leaves_spells_memorized()
{
    constexpr int feeblemind = 193, hold_monster = 194, magic_missile = 15;
    for (const auto game : {curse, secret, gateway, darkness, treasures, dark_queen, kit})
    {
        auto wizard = caster(ClassSlot::magic_user, 9, {magic_missile, hold_monster});
        wizard.saving_throws.fill(40);
        auto fight =
            arrange({{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {feeblemind})},
                     {"Wizard", Side::opposition, {5, 3}, wizard}},
                    game, 1);
        cast_at(*fight.session, "Mage", feeblemind, {"Wizard"});
        check_equal(static_cast<int>(numbers_of(*fight.session, "Wizard").spells.size()), 2,
                    "The spells still memorized");
    }

    // The dice of some fight let the mage begin first and the wizard's spell
    // still be under way as the mage's goes off.
    auto wizard = caster(ClassSlot::magic_user, 9, {magic_missile, hold_monster});
    wizard.saving_throws.fill(40);
    const std::vector<Placed> placed{
        {"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {feeblemind})},
        {"Wizard", Side::opposition, {5, 3}, wizard}};
    Fight fight;
    for (std::uint64_t seed = 1; seed < 100; ++seed)
    {
        fight = arrange(placed, curse, seed);
        if (actor_name(*fight.session) != "Mage")
        {
            continue;
        }
        check(fight.session->submit(cast_command(*fight.session, feeblemind).value()),
              "The mage begins to cast");
        if (actor_name(*fight.session) != "Wizard")
        {
            continue;
        }
        check(fight.session->submit(cast_command(*fight.session, hold_monster).value()),
              "The wizard begins to cast");
        if (actor_name(*fight.session) == "Mage")
        {
            break;
        }
    }
    check(fight.session->submit(offered(*fight.session, "aim", "Wizard").value()),
          "The mage's spell goes off first");
    check(numbers_of(*fight.session, "Wizard").spells == std::vector{magic_missile},
          "The spell it was casting is lost");
}

// A meteor whose square the caster cannot see lands on the square beside the
// aim on that side (Pools of Darkness's magic.pas, SpellMeteorSwarm, TryAim;
// the C games' spellfx.c, swarm_step): here (6, 3), not the aim.
void a_meteor_lands_beside_the_wall()
{
    constexpr int meteor_swarm = 324;
    for (const auto game : {darkness, treasures, dark_queen, kit})
    {
        auto fight = arrange(
            {{"Mage", Side::party, {0, 3}, caster(ClassSlot::magic_user, 18, {meteor_swarm})},
             {"Target", Side::opposition, {7, 2}, victim(500)},
             {"Orc", Side::opposition, {0, 7}, victim(500)}},
            game, 1,
            [](rules::Encounter &encounter)
            {
                encounter.battlefield.terrain[2 * 8 + 5] = rules::Terrain::obstacle;
            });
        cast_at_cell(*fight.session, "Mage", meteor_swarm, {5, 3});
        check(hit_points_of(*fight.session, "Target") < 500, "The meteor lands at (6, 3)");
    }
}

// Every game after Pool of Radiance hides one that blinks once it has acted,
// from the end of its turn to the end of the round (their effhndlr.pas,
// EffBlinking, and fxcombat.c, fx_blink: initiative = 0).
void blink_hides_one_that_has_acted()
{
    constexpr int blink = 45;
    for (const auto game :
         {curse, secret, gateway, darkness, treasures, champions, death_knights, dark_queen, kit})
    {
        auto early = creature(100);
        early.initiative_bonus = 14;
        auto fight =
            arrange({{"Mage", Side::party, {3, 3}, caster(ClassSlot::magic_user, 9, {blink})},
                     {"Early orc", Side::opposition, {4, 2}, early},
                     {"Late orc", Side::opposition, {4, 4}, creature(100)}},
                    game, 1);
        auto &session = *fight.session;
        cast_unaimed(session, "Mage", blink);
        until_turn_of(session, "Late orc");
        check(!offered(session, "melee", "Mage"), "The mage has acted and blinked out");
        until_turn_of(session, "Early orc");
        check(offered(session, "melee", "Mage").has_value(),
              "In the next round it can be struck until it acts");
    }
}

// Detect Magic cast in camp marks magic items in the Krynn games too (their
// charhlp.pas, or hero.c, look for effect 5 in the party): the deity's gift
// (503) and the magic-user's (11).
void detect_magic_works_in_krynns_camps()
{
    constexpr int gift = 503, mages = 11;
    for (const auto game : {champions, death_knights, dark_queen})
    {
        const auto module = original::rules_module({{}, {}, game});
        for (const auto &user : {camp_caster(game, "cleric", ClassSlot::cleric, 12, gift),
                                 camp_caster(game, "magic_user", ClassSlot::magic_user, 5, mages)})
        {
            const auto outcome =
                module->camp_spell_outcome(user, "cast:" + user.prepared_spells.front());
            check(outcome.detect_magic.count() > 0, "Detect Magic marks magic items for a while");
        }
    }
}

} // namespace

int main()
{
    try
    {
        cause_serious_wounds_takes_2d8_plus_1_with_no_save();
        cause_critical_wounds_must_hit_and_a_save_negates();
        flame_strike_burns_for_6d8_halved_by_a_save();
        fire_cannot_be_cast_under_water();
        sticks_to_snakes_costs_the_weak_their_turns();
        faerie_fire_makes_its_target_2_easier_to_hit();
        confusion_takes_at_most_2d8_of_those_in_its_area();
        confusion_rules_each_turn_by_a_d100();
        feeblemind_saves_by_class_and_stops_all_casting();
        dispel_evil_wards_the_caster_and_sends_evil_away();
        protection_from_evil_guards_those_around_its_bearer();
        invisibility_to_animals_foils_an_animals_blows();
        charm_monsters_turns_a_creatures_coat();
        hold_monster_is_harder_to_save_against_alone();
        treasures_hold_monster_holds_persons_only();
        fumble_costs_turns_or_slows();
        ice_storm_takes_3d10_from_all_in_its_area();
        a_minor_globe_stops_spells_below_the_fourth_level();
        an_item_animates_the_dead();
        protection_from_dragon_breath_stops_the_breath();
        resist_paralysis_stops_a_hold();
        bestow_curse_takes_4_from_its_targets_blows();
        a_druid_cures_light_wounds_by_touch();
        stone_to_flesh_undoes_treasures_creatures_of_stone();
        destruction_leaves_nothing_behind();
        protection_from_fire_soaks_or_halves_it();
        fire_touch_burns_those_its_bearer_hits();
        iron_skin_makes_the_caster_4_harder_to_hit();
        ottos_dance_costs_turns_and_armor();
        free_action_resists_ottos_dance();
        mind_blank_stops_a_charm();
        meteor_swarm_bursts_four_times();
        the_later_tables_durations_and_saves_hold();
        the_gift_of_silence_stops_casting();
        the_gift_of_remove_curse_lifts_a_curse();
        the_gift_of_bless_steadies_the_party();
        the_gift_of_charm_person_takes_a_person();
        the_gift_of_burning_hands_burns_by_the_level();
        dark_queens_moons_move_the_caster_level();
        wards_cast_in_camp_last_their_minutes();
        a_druid_cures_light_wounds_in_camp();
        camp_cures_take_away_what_they_name();
        the_gift_of_bless_in_camp_covers_the_living();
        gateways_blink_cast_in_camp_lasts_into_a_fight();
        poison_slays_its_target();
        poison_spares_the_immune();
        dispel_evil_ends_after_a_round_a_level();
        champions_empty_spells_do_nothing();
        krynns_later_games_cast_invisibility_to_animals();
        champions_raise_dead_raises_nobody();
        poison_resistance_helps_krynns_saves();
        a_periapt_is_proof_against_poison();
        youth_is_drunk_in_a_fight();
        an_items_later_spell_is_the_one_cast();
        destruction_spares_one_immune_to_death_magic();
        feeblemind_reads_the_whole_class();
        secrets_feeblemind_goes_by_class();
        feeblemind_leaves_spells_memorized();
        a_meteor_lands_beside_the_wall();
        blink_hides_one_that_has_acted();
        detect_magic_works_in_krynns_camps();
        std::cout << "Later spell efficacy passed.\n";
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
