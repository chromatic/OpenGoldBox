// What a condition does to the creature that has it under the original rules:
// to its attacks, its Armor Class, its movement and its turns, when it ends,
// and what of it a fight hands back to the campaign. Each condition is laid
// on a hand-made creature, so no installed game is needed. The codes a
// creature is born with are in creature_defense_efficacy_tests.cpp, and the
// monsters' touches and holds in monster_special_efficacy_tests.cpp.
#include "combat_session.h"
#include "opengold/original.h"
#include "opengold/original_combat.h"
#include "opengold/original_content.h"
#include "opengold/original_rules.h"
#include "opengold/rules.h"
#include "test_support.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <iostream>
#include <memory>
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

// The conditions, by the fight's own numbers (combat_session_impl.h,
// namespace effect).
namespace condition
{
constexpr int detects_magic = 5, charmed = 11, read_magic = 16, coughing = 30, nausea = 31,
              blind = 33, diseased = 34, cursed = 36, snake_charmed = 51, paralyzed = 52,
              asleep = 53, immobile = 58, holding_bite = 74, drinking = 75, revival = 78,
              suffocating = 213, confused = 235, feebleminded = 268, held_still = 336,
              engulfing = 339, afraid = 342, hugging = 344, barkskin = 413, boots_of_speed = 474,
              fearless = 492, stunned = 506, dancing = 518, dragon_feared = 520, stench = 737,
              sickened = 748, frenzied = 1457, death_knight_fear = 1472, champions_stench = 1479,
              paralyzing_strike = 1481, champions_dragon_fear = 1482, champions_sickened = 1518,
              champions_afraid = 1519, venomed = 2207;
} // namespace condition

namespace spell
{
constexpr int magic_missile = 15, hold_person = 23, dispel = 46, fear = 184;
} // namespace spell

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
Fight arrange(const std::vector<Placed> &placed, std::uint64_t seed, GoldBoxGame title = pool)
{
    original::Content content;
    content.game = title;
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
                 std::uint64_t seed = 53)
{
    auto ogre = creature(1000, 0);
    ogre.movement = 0;
    auto fight = arrange({{"Attacker", rules::Side::party, {3, 3}, attacker},
                          {"Target", rules::Side::opposition, target_cell, target},
                          {"Ogre", rules::Side::opposition, {7, 7}, ogre}},
                         seed, title);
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

// Dice whose first saving throw is neither a natural 1 nor a natural 20.
constexpr std::uint64_t save_on_its_numbers = 63;

bool has(const rules::CombatSession &session, std::string_view name, int code)
{
    return effect_on(session, name, code).has_value();
}

int hit_points_of(const rules::CombatSession &session, std::string_view name)
{
    return view_of(session.snapshot(), name).hit_points;
}

// Everyone ends its turns until this round begins.
void until_round(rules::CombatSession &session, unsigned round)
{
    play_until(
        session,
        [&](const std::string &)
        {
            return offered(session, "end") ? order(session, "end") : order(session, "quick");
        },
        [&]
        {
            return session.snapshot().round >= round;
        });
    check(session.snapshot().round == round, "The fight goes on to the round");
}

// The rounds, of these first ones, in which the creature is given a turn.
std::vector<unsigned> rounds_acted_in(rules::CombatSession &session, std::string_view name,
                                      unsigned rounds)
{
    std::vector<unsigned> acted;
    play_until(
        session,
        [&](const std::string &actor)
        {
            const auto round = session.snapshot().round;
            if (actor == name && (acted.empty() || acted.back() != round))
            {
                acted.push_back(round);
            }
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round > rounds;
        });
    return acted;
}

// Conditions that change an attack roll: each makes the blows land as those of
// an attacker whose THAC0 is that much worse, die for die.
void conditions_change_attack_rolls()
{
    struct Change
    {
        std::string_view what;
        GoldBoxGame title;
        int on_attacker, on_defender, penalty;
    };

    for (const auto &change : {
             // Pools of Darkness, EffDragonFeared.
             Change{"A dragon's terror", darkness, condition::dragon_feared, 0, 2},
             // The kit's and Dark Queen's fx_attack_penalty_two (148).
             Change{"A ghast's stench", adventures, condition::sickened, 0, 2},
             Change{"Dark Queen's stench", dark_queen, condition::sickened, 0, 2},
             // Champions, EffAttackPenaltyTwo and EffAttackPenaltyOne.
             Change{"Champions' stench", champions, condition::champions_sickened, 0, 2},
             Change{"Champions' lesser fear", champions, condition::champions_afraid, 0, 1},
             // Death Knights, EffEvilStenchPenalty.
             Change{"Death Knights' stench", death_knights, condition::champions_sickened, 0, 2},
             // Dark Queen, fx_venom_attack_penalty.
             Change{"Venom", dark_queen, condition::venomed, 0, 1},
             // Pools of Darkness, EffBarkskin.
             Change{"Barkskin", darkness, 0, condition::barkskin, 1},
             // Champions, EffCombatBonus: 2 better to hit, and 2 harder to be hit.
             Change{"An aurak's frenzy", champions, condition::frenzied, 0, -2},
             Change{"A frenzied aurak's Armor Class", champions, 0, condition::frenzied, 2},
         })
    {
        const auto attacker =
            change.on_attacker ? with(swordsman(), change.on_attacker) : swordsman();
        const auto defender =
            change.on_defender ? with(creature(1000), change.on_defender) : creature(1000);
        const auto what = std::string(change.what);
        const auto changed = blows(attacker, defender, change.title);
        check(changed == blows(swordsman(21 + change.penalty), creature(1000), change.title),
              what + " changes the attack roll by " + std::to_string(-change.penalty));
        check(changed != blows(swordsman(), creature(1000), change.title),
              what + " tells in the blows");
    }
}

// Pools of Darkness's dragon fear takes 2 from a blow too, to no less than 0
// (EffDragonFeared).
void dragon_fear_weakens_blows()
{
    const auto harm = [](int damage, bool afraid)
    {
        auto attacker = hitter({2, 1, 1, damage - 1});
        if (afraid)
        {
            attacker = with(attacker, condition::dragon_feared);
        }
        const auto fight = attack_for(attacker, creature(1000), 1, darkness);
        return 1000 - hit_points_of(*fight.session, "Target");
    };
    check(harm(10, false) == 10 && harm(10, true) == 8, "A terrified creature's 10 is 8");
    check(harm(2, true) == 0, "A terrified creature's 2 is nothing");
}

// A stun ends its bearer's turn as it starts until its rounds are out
// (Secret, EffHelpless on 106; Pools of Darkness, EffStunned; Champions,
// EffEndActions; Dark Queen, fx_stunned), though the stunned are not among the
// helpless a single blow slays (charhlp.pas, IsHelpless).
void a_stun_takes_turns_until_it_ends()
{
    for (const auto title : {secret, darkness, champions, dark_queen, treasures})
    {
        const auto acted_in = [title](int minutes)
        {
            auto stunned = creature(1000);
            stunned.effects.assign(1, {condition::stunned, minutes, 12, false});
            auto fight = arrange({{"Stunned", rules::Side::party, {1, 1}, stunned},
                                  {"Ogre", rules::Side::opposition, {6, 6}, creature(100)}},
                                 61, title);
            return rounds_acted_in(*fight.session, "Stunned", 6);
        };
        check(acted_in(3) == std::vector<unsigned>{4, 5, 6},
              "A stun of 3 rounds takes three turns, no more");
        check(acted_in(0).empty(), "A stun of no set time takes every turn of the fight");

        const auto struck =
            attack_for(hitter({2, 1, 1, 9}), with(creature(1000), condition::stunned), 1, title);
        check(hit_points_of(*struck.session, "Target") == 990 &&
                  logged(*struck.session, "{attacker} slays the helpless {name}.") == 0,
              "A blow at one stunned harms it and does not slay it");
    }
}

// Curse's Entangle (136, EffEntangle) and Gateway's (EffNoMovement) take only
// movement: one held still strikes a foe beside it.
void one_held_still_can_strike()
{
    for (const auto title : {curse, gateway})
    {
        auto fight = arrange(
            {{"Held", rules::Side::party, {3, 3}, with(creature(100), condition::held_still)},
             {"Ogre", rules::Side::opposition, {4, 3}, creature(100)}},
            61, title);
        until_turn_of(*fight.session, "Held");
        check(!offered(*fight.session, "move"), "One held still cannot move");
        check(offered(*fight.session, "melee", "Ogre").has_value(), "One held still can strike");
    }
}

// Death Knights' and Dark Queen's entangled and stunned (their 6 and 130:
// effhndlr.pas, EffEndActions; effects.c, fx_entangled) lose their turns, not
// their movement alone, and strike no one who leaves them (cbtacts.pas,
// AttacksOfOpportunity; cbaction.c).
void the_krynn_sequels_entangled_lose_their_turns()
{
    for (const auto title : {death_knights, dark_queen})
    {
        auto held = creature(1000);
        held.effects.assign(1, {condition::held_still, 3, 0, false});
        auto fight = arrange({{"Held", rules::Side::party, {1, 1}, held},
                              {"Ogre", rules::Side::opposition, {6, 6}, creature(100)}},
                             61, title);
        check(rounds_acted_in(*fight.session, "Held", 6) == std::vector<unsigned>{4, 5, 6},
              "One entangled for 3 rounds loses three turns");
    }

    const auto parting_blows = [](GoldBoxGame title, const original::Combatant &enemy)
    {
        auto fight = arrange({{"Leaver", rules::Side::party, {3, 3}, creature(1000)},
                              {"Enemy", rules::Side::opposition, {4, 3}, enemy}},
                             61, title);
        auto &session = *fight.session;
        until_turn_of(session, "Leaver");
        check(session.submit(order(session, "move", {}, rules::Cell{2, 3})), "It steps away");
        return logged(session, "{attacker} hits {name} for {damage}.") +
               logged(session, "{attacker} misses {name}.");
    };

    for (const auto title : {death_knights, dark_queen})
    {
        check(parting_blows(title, creature(100)) > 0, "A free enemy strikes one who leaves it");
        check(parting_blows(title, with(creature(100), condition::held_still)) == 0,
              "One entangled does not");
    }
}

// A hold's victim can move again as soon as its holder falls: Pool of
// Radiance's holding bite and drinking stirge (EffBiteHold, EffBloodDrain),
// and Curse's and Gateway's hug and Curse's engulfing mound (BiteAndHold, as
// RemoveEffectsHp0 removes the hold).
void a_fallen_holder_lets_its_victim_go()
{
    struct Hold
    {
        GoldBoxGame title;
        int hold, on_victim;
    };

    for (const auto &[title, hold, on_victim] :
         {Hold{pool, condition::holding_bite, condition::immobile},
          Hold{pool, condition::drinking, condition::immobile},
          Hold{curse, condition::hugging, condition::immobile},
          Hold{curse, condition::engulfing, condition::suffocating},
          Hold{gateway, condition::hugging, condition::immobile}})
    {
        const auto what = "Hold " + std::to_string(hold);
        // Suffocating counts down its strength, so it starts far from its end.
        auto held = with(creature(1000), on_victim, 100);
        if (on_victim != condition::immobile)
        {
            held = with(held, condition::immobile);
        }
        constexpr int victim_id = 1;
        auto fight = arrange(
            {{"Victim", rules::Side::party, {4, 4}, held},
             {"Attacker", rules::Side::party, {3, 3}, hitter({2, 1, 1, 9})},
             {"Holder", rules::Side::opposition, {4, 3}, with(creature(1), hold, victim_id)},
             {"Ogre", rules::Side::opposition, {7, 7}, creature(100)}},
            61, title);
        auto &session = *fight.session;
        until_turn_of(session, "Attacker");
        check(has(session, "Victim", on_victim), what + " keeps its victim");
        check(session.submit(order(session, "melee", "Holder")), "The holder is struck down");
        check(!has(session, "Victim", on_victim) && !has(session, "Victim", condition::immobile),
              what + " ends as its holder falls");
        until_round(session, 2);
        until_turn_of(session, "Victim");
        check(offered(session, "move").has_value(), what + "'s victim can move again");
    }
}

// Gateway's stirge and squid (BiteAndHold, as RemoveEffectsHp0 removes 150 and
// 156) and Treasures' yetis and kampfult (T20GrabHelper and EffCrush at 0 Hit
// Points) let their victims go as they fall.
void later_fallen_holders_let_their_victims_go()
{
    struct Hold
    {
        GoldBoxGame title;
        int hold, on_victim;
    };

    for (const auto &[title, hold, on_victim] :
         {Hold{gateway, 1150, condition::immobile}, Hold{gateway, 1156, condition::immobile},
          Hold{treasures, 1401, condition::held_still}})
    {
        constexpr int victim_id = 1;
        auto fight = arrange(
            {{"Victim", rules::Side::party, {4, 4}, with(creature(1000), on_victim)},
             {"Attacker", rules::Side::party, {3, 3}, hitter({2, 1, 1, 9})},
             {"Holder", rules::Side::opposition, {4, 3}, with(creature(1), hold, victim_id)},
             {"Ogre", rules::Side::opposition, {7, 7}, creature(100)}},
            61, title);
        auto &session = *fight.session;
        until_turn_of(session, "Attacker");
        check(session.submit(order(session, "melee", "Holder")), "The holder is struck down");
        until_round(session, 2);
        until_turn_of(session, "Victim");
        check(offered(session, "move").has_value(),
              "Hold " + std::to_string(hold) + "'s victim can move again");
    }
}

// The effects a creature loses as it goes down (fxengine.pas,
// RemoveEffectsHp0, by gdconsts.pas, hpZeroEffects), while the others stay.
void falling_ends_what_the_original_lists()
{
    for (const int code : {condition::coughing, condition::nausea, condition::snake_charmed,
                           condition::paralyzed, condition::asleep, condition::immobile, 59, 98})
    {
        const auto fallen = with(with(creature(1), code), condition::blind);
        const auto fight = attack_for(hitter({2, 1, 1, 0}), fallen, 1);
        check(view_of(fight.session->snapshot(), "Target").status != "",
              "The blow fells its target");
        check(!has(*fight.session, "Target", code), "Falling ends effect " + std::to_string(code));
        check(has(*fight.session, "Target", condition::blind), "Falling does not cure blindness");
    }
}

// A charmed creature that falls is its own side's again (EffCharm, as
// RemoveEffectsHp0 removes the charm).
void falling_breaks_a_charm()
{
    auto harpy = with(hitter({2, 1, 1, 0}), 1154);
    auto fight = arrange({{"Victim", rules::Side::party, {3, 3}, victim(2)},
                          {"Friend", rules::Side::party, {2, 3}, hitter({2, 1, 1, 9})},
                          {"Harpy", rules::Side::opposition, {4, 3}, harpy}},
                         61, gateway);
    auto &session = *fight.session;
    until_turn_of(session, "Harpy");
    check(session.submit(order(session, "melee", "Victim")), "The harpy touches its victim");
    check(has(session, "Victim", condition::charmed) &&
              view_of(session.snapshot(), "Victim").side == rules::Side::opposition,
          "The charmed fights for the harpy");
    until_round(session, session.snapshot().round + 1);
    until_turn_of(session, "Friend");
    check(session.submit(order(session, "melee", "Victim")), "A friend strikes the charmed down");
    check(!has(session, "Victim", condition::charmed) &&
              view_of(session.snapshot(), "Victim").side == rules::Side::party,
          "Fallen, it is no longer the harpy's");
}

// A spell's effect takes the place of one its target has already only when it
// lasts longer (fxengine.pas, AddEffectWithMessage); a longer one is not cut
// short by it.
void only_a_longer_effect_replaces_one_there()
{
    const auto minutes_after_holding = [](std::optional<int> minutes_before)
    {
        auto target = victim();
        if (minutes_before)
        {
            target.effects.assign(1, {condition::paralyzed, *minutes_before, 12, false});
        }
        auto fight = arrange({{"Priest",
                               rules::Side::party,
                               {1, 3},
                               caster(ClassSlot::cleric, 6, {spell::hold_person})},
                              {"Target", rules::Side::opposition, {4, 3}, target}},
                             61);
        auto &session = *fight.session;
        cast_now(session, "Priest", spell::hold_person, "Target", {4, 3});
        std::vector<int> minutes;
        for (const auto &effect : numbers_of(session, "Target").effects)
        {
            if (effect.code == condition::paralyzed)
            {
                minutes.push_back(effect.minutes);
            }
        }
        return minutes;
    };
    const auto fresh = minutes_after_holding(std::nullopt);
    check(fresh.size() == 1 && fresh.front() > 2, "The spell holds its target for some rounds");
    check(minutes_after_holding(fresh.front() - 1) == fresh,
          "The spell's longer hold replaces a shorter one");
    const auto kept = minutes_after_holding(100);
    check(!kept.empty() && std::ranges::max(kept) >= 99, "It does not cut a longer one short");
}

// A Champions dragon's fear as the fight starts (EffFrightenAllEnemies): those
// of level 3 and below flee, save or no; one above that fails its save
// against spells is only 1 worse to hit; the fearless and those that save are
// spared.
void champions_dragon_fear_weighs_the_level()
{
    const auto faced = [](original::Combatant member, int level)
    {
        member.level = level;
        return arrange({{"Member", rules::Side::party, {3, 3}, member},
                        {"Dragon",
                         rules::Side::opposition,
                         {5, 3},
                         with(creature(1000, 10), condition::champions_dragon_fear)}},
                       61, champions);
    };
    const auto fears = [](const Fight &fight)
    {
        return std::pair{has(*fight.session, "Member", condition::afraid),
                         has(*fight.session, "Member", condition::champions_afraid)};
    };
    check(fears(faced(saver(), 3)) == std::pair{true, false},
          "One of level 3 is terrified, save or no");
    check(fears(faced(victim(), 4)) == std::pair{false, true},
          "One of level 4 that fails its save is only afraid");
    check(fears(faced(saver(), 4)) == std::pair{false, false}, "One of level 4 that saves is not");
    check(fears(faced(with(victim(), condition::fearless), 3)) == std::pair{false, false} &&
              fears(faced(with(victim(), condition::fearless), 4)) == std::pair{false, false},
          "The fearless fear no dragon");
}

// A death knight's fear at its turn (Champions and Death Knights,
// EffDragonFear, 72): each foe beside it that fails a save against spells
// flees; not one further off, nor one that saves, nor the fearless.
void a_death_knights_fear_takes_those_beside_it()
{
    for (const auto title : {champions, death_knights})
    {
        const auto frightened = [title](const original::Combatant &member, rules::Cell cell)
        {
            auto fight = arrange({{"Knight",
                                   rules::Side::opposition,
                                   {3, 3},
                                   with(creature(1000, 9), condition::death_knight_fear)},
                                  {"Member", rules::Side::party, cell, member}},
                                 save_on_its_numbers, title);
            until_turn_of(*fight.session, "Knight");
            return has(*fight.session, "Member", condition::afraid);
        };
        check(frightened(victim(), {4, 3}), "One beside a death knight that fails its save flees");
        check(!frightened(victim(), {5, 3}), "One two squares away does not");
        check(!frightened(saver(), {4, 3}), "One that saves does not");
        check(!frightened(with(victim(), condition::fearless), {4, 3}), "The fearless do not");
    }
}

// A member that fear takes is the computer's until it ends (npc := $B3 and
// quickFight := 1), so it runs whatever its player would have it do.
void a_terrified_member_runs()
{
    auto member = saver();
    member.level = 3;
    auto fight = arrange({{"Member", rules::Side::party, {3, 3}, member},
                          {"Dragon",
                           rules::Side::opposition,
                           {5, 3},
                           with(creature(1000, 10), condition::champions_dragon_fear)}},
                         61, champions);
    until_turn_of(*fight.session, "Member");
    check(view_of(fight.session->snapshot(), "Member").computer_plays &&
              !offered(*fight.session, "end"),
          "The computer plays a terrified member");
}

// Fear does so in every game that has it, as long as the fright lasts, at each
// of the frightened member's turns (magic.pas, SpellFear; effhndlr.pas,
// EffFear, which gives the player the member back as it is removed).
void fear_takes_and_gives_back_a_member()
{
    for (const auto title : {curse, secret, darkness, gateway, treasures, champions, death_knights,
                             dark_queen, adventures})
    {
        const auto game_name = "Game " + std::to_string(static_cast<int>(title)) + ": ";
        auto mage = caster(ClassSlot::magic_user, 9, {spell::fear});
        auto fight = arrange({{"Mage", rules::Side::opposition, {3, 3}, mage},
                              {"Member", rules::Side::party, {6, 3}, victim()}},
                             61, title);
        auto &session = *fight.session;
        cast_now(session, "Mage", spell::fear, {}, {6, 3});
        check(has(session, "Member", condition::afraid), game_name + "Fear takes the member");
        check(view_of(session.snapshot(), "Member").computer_plays,
              game_name + "The computer plays the member while it is afraid");
    }

    auto afraid = creature(1000);
    afraid.movement = 0;
    afraid.effects.assign(1, {condition::afraid, 2, 1, true});
    auto fight = arrange({{"Member", rules::Side::party, {3, 3}, afraid},
                          {"Ogre", rules::Side::opposition, {6, 6}, creature(1000)}},
                         61, curse);
    auto &session = *fight.session;
    until_round(session, 3);
    until_turn_of(session, "Member");
    check(!view_of(session.snapshot(), "Member").computer_plays && offered(session, "end"),
          "The fright over, the member obeys its player again");
}

// A ghast's stench at its turn sickens each foe beside it that fails a save
// against spells: for the round in Unlimited Adventures (137, its 148 for 1
// minute), for the fight in Champions and Death Knights (EffEvilStench).
void a_stench_sickens_those_beside_it()
{
    struct Stench
    {
        GoldBoxGame title;
        int on_ghast, on_victim, minutes;
    };

    for (const auto &[title, on_ghast, on_victim, minutes] :
         {Stench{adventures, condition::stench, condition::sickened, 1},
          Stench{champions, condition::champions_stench, condition::champions_sickened, 0},
          Stench{death_knights, condition::champions_stench, condition::champions_sickened, 0}})
    {
        const auto sicken = [&](const original::Combatant &member, rules::Cell cell)
        {
            auto fight =
                arrange({{"Ghast", rules::Side::opposition, {3, 3}, with(creature(1000), on_ghast)},
                         {"Member", rules::Side::party, cell, member}},
                        save_on_its_numbers, title);
            until_turn_of(*fight.session, "Ghast");
            return fight;
        };
        const auto beside = sicken(victim(), {4, 3});
        check(has(*beside.session, "Member", on_victim), "The stench sickens one beside the ghast");
        check(!has(*sicken(victim(), {5, 3}).session, "Member", on_victim),
              "It does not reach two squares");
        check(!has(*sicken(saver(), {4, 3}).session, "Member", on_victim),
              "One that saves is not sickened");
        check(!has(*beside.session, "Ghast", on_victim), "The ghast bears its own stench");
        check(effect_on(*beside.session, "Member", on_victim)->minutes == minutes,
              "The sickness lasts its time");
    }

    // The kit's minute is the round's.
    auto sick = creature(100);
    sick.effects.assign(1, {condition::sickened, 1, 0, false});
    auto fight = arrange({{"Sick", rules::Side::party, {1, 1}, sick},
                          {"Ogre", rules::Side::opposition, {6, 6}, creature(100)}},
                         61, adventures);
    until_round(*fight.session, 2);
    check(!has(*fight.session, "Sick", condition::sickened),
          "The kit's sickness ends with its round");
}

// Champions' paralyzing strike does no harm and paralyzes for 100 minutes
// unless saved against (EffParalyzingStrike).
void a_paralyzing_strike_does_no_harm()
{
    const auto striker = with(hitter({2, 1, 1, 9}), condition::paralyzing_strike);
    const auto struck = attack_for(striker, victim(), 1, champions);
    const auto paralysis = effect_on(*struck.session, "Target", condition::paralyzed);
    check(hit_points_of(*struck.session, "Target") == 1000, "The strike does no harm");
    check(paralysis && paralysis->minutes == 99,
          "One that fails its save is paralyzed for 100 minutes, one of them past");
    const auto spared = attack_for(striker, saver(), 1, champions);
    check(!has(*spared.session, "Target", condition::paralyzed) &&
              hit_points_of(*spared.session, "Target") == 1000,
          "One that saves is not, and takes no harm either");
}

// The fallen that is to stand again waits while its square is taken, and tries
// again each minute (EffDelayedRevival, 78).
void a_revival_waits_for_its_square()
{
    constexpr rules::Cell its_square{3, 3}, beside{2, 3};
    constexpr unsigned friend_leaves = 5;
    const auto round_it_stands = [&](bool square_taken)
    {
        auto fallen = creature(1);
        fallen.effects.assign(1, {condition::revival, 2, 255, true});
        auto fight = arrange({{"Fallen", rules::Side::party, its_square, fallen},
                              {"Friend", rules::Side::party, beside, creature(1000)},
                              {"Ogre", rules::Side::opposition, {4, 3}, hitter({2, 1, 1, 0})}},
                             61);
        auto &session = *fight.session;
        const auto is_down = [&]
        {
            return hit_points_of(session, "Fallen") <= 0;
        };
        const auto choose = [&](const std::string &actor)
        {
            std::optional<rules::Command> chosen;
            if (actor == "Ogre")
            {
                chosen = offered(session, "melee", "Fallen");
            }
            if (actor == "Friend" && square_taken && is_down())
            {
                const bool leaves = session.snapshot().round >= friend_leaves;
                chosen = offered(session, "move", {}, leaves ? beside : its_square);
            }
            return chosen ? *chosen : order(session, "end");
        };
        play_until(
            session, choose,
            [&]
            {
                return session.snapshot().round > 2 && !is_down();
            },
            60);
        check(!is_down(), "The fallen stands again");
        return session.snapshot().round;
    };
    check(round_it_stands(false) == 3, "Its 2 minutes past, the fallen stands");
    check(round_it_stands(true) == friend_leaves + 1,
          "With its square taken, it stands the round after the square is free");
}

// Secret's boots of speed double their wearer's movement (EffBootsOfSpeed).
void boots_of_speed_double_movement()
{
    auto fight = arrange(
        {{"Booted", rules::Side::party, {1, 1}, with(creature(100), condition::boots_of_speed)},
         {"Plain", rules::Side::opposition, {6, 6}, creature(100)}},
        61, secret);
    const auto state = fight.session->snapshot();
    check(view_of(state, "Plain").movement_feet > 0 &&
              view_of(state, "Booted").movement_feet == 2 * view_of(state, "Plain").movement_feet,
          "Boots of speed double movement");
}

// Read Magic lets its bearer use a scroll it does not know, in a fight too
// (viewchar.pas, UseItemMenu).
void read_magic_opens_an_unknown_scroll()
{
    const auto offers_scroll = [](bool identified, bool reads_magic)
    {
        constexpr int magic_user_scroll = 11;
        auto mage = caster(ClassSlot::magic_user, 5, {});
        mage.items = {
            {0, true, true, magic_user_scroll, identified, {spell::magic_missile, 0, 0}, 0, 1}};
        if (reads_magic)
        {
            mage = with(mage, condition::read_magic);
        }
        auto fight = arrange({{"Mage", rules::Side::party, {1, 3}, mage},
                              {"Ogre", rules::Side::opposition, {5, 3}, creature(100)}},
                             61);
        until_turn_of(*fight.session, "Mage");
        return offered(*fight.session, "use").has_value();
    };
    check(offers_scroll(true, false), "A known scroll can be used");
    check(!offers_scroll(false, false), "An unknown one cannot");
    check(offers_scroll(false, true), "Under Read Magic it can");
}

// What a fight hands back to the campaign. A fight's end strips the conditions
// of the fight alone (postcbt.pas and postcmbt.c, by each game's list:
// gdconsts.pas's postCombatRemovalEffects, animTable and clearEffects,
// combtab.c's fx_clear); blindness, disease, a curse and a lost mind go home
// with their bearer, as Dark Queen's venom and the kit's Detect Magic do.
void only_lasting_conditions_leave_the_fight()
{
    struct Carried
    {
        GoldBoxGame title;
        std::vector<int> ends, stays;
    };

    const std::vector<int> ailments{condition::blind, condition::diseased, condition::cursed,
                                    condition::feebleminded};
    for (const auto &[title, ends, stays] :
         {Carried{curse,
                  {condition::charmed, condition::snake_charmed, condition::paralyzed,
                   condition::asleep, condition::immobile, condition::confused,
                   condition::held_still, condition::afraid, condition::hugging},
                  {}},
          Carried{secret, {condition::charmed, condition::paralyzed, condition::confused}, {}},
          Carried{darkness,
                  {condition::dragon_feared, condition::dancing, condition::afraid,
                   condition::stunned, condition::confused},
                  {}},
          Carried{death_knights,
                  {condition::held_still, condition::stunned, condition::dancing, condition::afraid,
                   condition::champions_sickened},
                  {}},
          Carried{adventures,
                  {condition::afraid, condition::stunned, condition::dancing},
                  {condition::detects_magic}},
          Carried{dark_queen,
                  {condition::afraid, condition::stunned, condition::dancing},
                  {condition::venomed}}})
    {
        auto member = creature(100);
        auto kept = ailments;
        kept.insert(kept.end(), stays.begin(), stays.end());
        for (const auto &codes : {ends, kept})
        {
            for (const int code : codes)
            {
                member = with(member, code);
            }
        }
        const auto fight = arrange({{"Member", rules::Side::party, {1, 1}, member},
                                    {"Ogre", rules::Side::opposition, {6, 6}, creature(100)}},
                                   61, title);
        const auto left = view_of(fight.session->snapshot(), "Member").persistent.resources;
        const auto home = original::carried_state(left, title).conditions;
        const auto carries = [&home](int code)
        {
            return std::ranges::find(home, code, &original::Effect::code) != home.end();
        };
        for (const int code : ends)
        {
            check(has(*fight.session, "Member", code) && !carries(code),
                  "Condition " + std::to_string(code) + " ends with the fight");
        }
        for (const int code : kept)
        {
            check(carries(code), "Condition " + std::to_string(code) + " outlasts the fight");
        }
    }
}

rules::CharacterSheet made_fighter(GoldBoxGame title)
{
    const auto creation = original::character_rules(original::default_aging, title);
    RandomState random{31};
    rules::CharacterDraft draft;
    draft.race = krynn_game(title) ? "krynn_human" : "human";
    draft.gender = "male";
    draft.character_class = "fighter";
    draft.alignment = "lawful_good";
    draft.name = "Aldo";
    creation->roll_in_place(draft, random);
    return creation->evaluate(draft, rules::NameRequirement::required);
}

constexpr int day = 1440, healing_stopped = 50, renewed_every = 10 * day, month = 30 * day;

// What a game calls the rot that counts the months, and by how much of its
// strength it counts each.
struct Rot
{
    GoldBoxGame title;
    int code, month_strength;
};

constexpr std::array<Rot, 3> rots{{{pool, 57, 16},
                                   {adventures, original::kit_rotting, 32},
                                   {dark_queen, original::kit_rotting, 32}}};

// Mummy rot (Pool of Radiance's EffMummyRot, 57; the kit's and Dark Queen's
// fx_rotting) takes 2 Charisma a month, to 3 at the lowest, and at its last
// its victim's life, for good.
void mummy_rot_kills_at_its_last_month()
{
    for (const auto &[title, code, month_strength] : rots)
    {
        const auto what = "Rot " + std::to_string(code) + ": ";
        const auto module = original::rules_module({{}, {}, title});
        auto sheet = made_fighter(title);
        sheet.scores[rules::Ability::charisma] = sheet.base[rules::Ability::charisma] = 8;
        original::Combatant numbers;
        const int two_months = 2 * month_strength + month_strength - 1;
        numbers.effects.assign(1, {code, month, two_months, true});
        rules::VitalState state{sheet.hit_points, false, numbers.encode(), {}};
        const auto pass = [&](std::uint64_t from, std::uint64_t to)
        {
            module->pass_time(state, sheet, from, to);
            for (const auto &change : module->clock_changes(sheet, state, from, to))
            {
                check(module->advance_character(sheet, state, change), what + "it takes hold");
            }
        };
        const auto charisma = [&]
        {
            return sheet.scores[rules::Ability::charisma];
        };
        pass(0, month - 1);
        check(!state.dead && charisma() == 8, what + "nothing before its first month");
        pass(month - 1, month);
        check(!state.dead && charisma() == 6, what + "2 Charisma at its first month");
        pass(month, 2 * month);
        check(state.dead && charisma() == 4, what + "2 more and its victim's life at its last");
        check(state.description == original::gone_description, what + "one that rots away is gone");
    }
}

// What stops a rotting member's healing never ends by itself: it renews every
// 10 days and gives back a single Hit Point as it does (EffRotNoHeal; the
// kit's fx_rot_touch, its 215).
void rot_stops_healing_until_cured()
{
    for (const auto title : {pool, adventures})
    {
        const auto module = original::rules_module({{}, {}, title});
        const auto sheet = made_fighter(title);
        original::Combatant numbers;
        numbers.effects.assign(1, {healing_stopped, renewed_every, 255, true});
        rules::VitalState state{1, false, numbers.encode(), {}};
        module->pass_time(state, sheet, 0, renewed_every - 1);
        check(state.hit_points == 1, "No Hit Point before the 10 days are out");
        module->pass_time(state, sheet, renewed_every - 1, 2 * renewed_every);
        const auto carried = original::carried_state(state.resources, title).conditions;
        check(state.hit_points == 3, "One Hit Point each 10 days");
        check(std::ranges::find(carried, healing_stopped, &original::Effect::code) != carried.end(),
              "And the rot still stops healing");
    }
}

// The same as a round's minute ends inside a fight.
void mummy_rot_runs_on_in_a_fight()
{
    for (const auto &[title, code, month_strength] : rots)
    {
        const auto what = "Rot " + std::to_string(code) + " in a fight: ";
        const auto after_a_round = [&](int strength)
        {
            auto rotting = creature(1000);
            rotting.effects.assign(1, {code, 1, strength, true});
            auto fight = arrange({{"Rotting", rules::Side::party, {1, 1}, rotting},
                                  {"Fighter", rules::Side::party, {1, 3}, creature(1000)},
                                  {"Ogre", rules::Side::opposition, {6, 6}, creature(100)}},
                                 61, title);
            until_round(*fight.session, 2);
            return fight;
        };
        const auto wasted = after_a_round(3 * month_strength - 1);
        const auto rot = effect_on(*wasted.session, "Rotting", code);
        const auto taken = effect_on(*wasted.session, "Rotting", original::charisma_rotted);
        check(rot && rot->minutes == month && rot->strength == 2 * month_strength - 1,
              what + "it goes on for its last month");
        check(taken && taken->strength == 2, what + "it takes 2 Charisma");
        check(
            view_of(after_a_round(2 * month_strength - 1).session->snapshot(), "Rotting").status ==
                "gone",
            what + "its last month kills");
    }

    // Dispel Magic does not cure it: taken away, it runs on by a month
    // (SpellDispelMagic removes it with its handler unlocked).
    constexpr int two_months = 32;
    auto dispelled = creature(1000);
    dispelled.effects = {{healing_stopped, renewed_every, 0, true}, {57, month, two_months, true}};
    auto dispelling = arrange(
        {{"Mage", rules::Side::party, {1, 1}, caster(ClassSlot::magic_user, 12, {spell::dispel})},
         {"Rotting", rules::Side::party, {3, 1}, dispelled},
         {"Ogre", rules::Side::opposition, {6, 6}, creature(100)}},
        61);
    cast_now(*dispelling.session, "Mage", spell::dispel, "Rotting", {3, 1});
    const auto rot_after = effect_on(*dispelling.session, "Rotting", 57);
    const auto charisma_taken =
        effect_on(*dispelling.session, "Rotting", original::charisma_rotted);
    check(has(*dispelling.session, "Rotting", healing_stopped) && rot_after &&
              rot_after->strength == two_months - 16 && charisma_taken &&
              charisma_taken->strength == 2,
          "Dispelled, the rot goes on a month nearer its end");

    for (const auto title : {pool, adventures})
    {
        auto rotting = creature(1000);
        rotting.hit_points = 500;
        rotting.effects.assign(1, {healing_stopped, 1, 255, true});
        auto fight = arrange({{"Rotting", rules::Side::party, {1, 1}, rotting},
                              {"Ogre", rules::Side::opposition, {6, 6}, creature(100)}},
                             61, title);
        until_round(*fight.session, 2);
        const auto renewed = effect_on(*fight.session, "Rotting", healing_stopped);
        check(renewed && renewed->minutes == renewed_every &&
                  hit_points_of(*fight.session, "Rotting") == 501,
              "The stop to healing renews with a single Hit Point");
    }
}

// Nor does Dispel Magic in camp cure it: its next month comes at once.
void a_camp_dispel_does_not_cure_the_rot()
{
    const auto module = original::rules_module({{}, {}, pool});
    auto caster_sheet = made_fighter(pool);
    caster_sheet.prepared_spells.assign(1, "magic_user:dispel_magic");
    const auto sheet = made_fighter(pool);
    constexpr int rotting = 57, two_months = 32;
    int brought_on = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        original::Combatant numbers;
        numbers.effects.assign(1, {rotting, month, two_months, true});
        rules::VitalState own{caster_sheet.hit_points},
            state{sheet.hit_points, false, numbers.encode(), {}};
        RandomState random{seed};
        module->use_camp_action(caster_sheet, own, sheet, state, "cast:magic_user:dispel_magic",
                                random);
        module->pass_time(state, sheet, 0, 1);
        const auto carried = original::carried_state(state.resources, pool).conditions;
        const auto rot = std::ranges::find(carried, rotting, &original::Effect::code);
        check(rot != carried.end(), "A dispelled rot is not cured");
        brought_on += rot->strength < two_months ? 1 : 0;
    }
    check(brought_on > 0 && brought_on < 20, "Dispelled, it is a month nearer its end");
}

// Treasures' temple cures a lost mind, and blindness with it (temple.pas,
// RemoveEffect of FEEBLEMIND and BLIND).
void a_temple_cures_a_lost_mind()
{
    const auto sheet = made_fighter(treasures);
    RandomState random{31};

    original::Combatant numbers;
    numbers.effects = {{condition::feebleminded, 0, 9, false},
                       {condition::blind, 0, 9, false},
                       {condition::cursed, 0, 9, false}};
    rules::VitalState state{sheet.hit_points, false, numbers.encode(), {}};
    const auto module = original::rules_module({{}, {}, treasures});
    constexpr auto cure = rules::TempleService::cure_feeblemind;
    check(module->temple_service_helps(sheet, state, cure), "The temple can help the feebleminded");
    module->temple_service(state, sheet, cure, random);
    const auto left = original::carried_state(state.resources, treasures).conditions;
    check(left.size() == 1 && left.front().code == condition::cursed,
          "The lost mind and the blindness are cured, the curse is not");
    check(!module->temple_service_helps(sheet, state, cure), "Cured, it needs no more");
}

// The effects' names in the order shown.
std::vector<std::string> names_of(const std::vector<rules::StatusEffectView> &effects)
{
    std::vector<std::string> names;
    for (const auto &effect : effects)
    {
        names.push_back(effect.name.source);
    }
    return names;
}

using Names = std::vector<std::string>;

// A member's card and sheet name the spells and ailments at work on it, each
// once, and leave out what its race always has.
void a_member_shows_its_effects()
{
    constexpr int bless = 1, protection = 8, protection_radius = 45, elf_sleep_resistance = 107;
    const auto sheet = made_fighter(pool);
    const auto module = original::rules_module({{}, {}, pool});
    const auto shown = [&](std::vector<original::Effect> effects)
    {
        original::Combatant numbers;
        numbers.effects = std::move(effects);
        return module->status_effects(sheet, {sheet.hit_points, false, numbers.encode(), {}});
    };
    check(module->status_effects(sheet, {sheet.hit_points, false, {}, {}}).empty(),
          "A member with nothing on it shows nothing");
    check(shown({{elf_sleep_resistance, 0, 0, false}}).empty(), "What a race has is not shown");

    const auto both = shown({{bless, 6, 0, false}, {condition::cursed, 0, 0, false}});
    check(names_of(both) == Names{"Bless", "Cursed"}, "A buff and an ailment both show");
    check(both[0].end == rules::EffectEnd::timed && both[0].remaining == std::chrono::minutes{6} &&
              both[0].round == std::chrono::minutes{1},
          "The buff tells its time, a round being a minute");
    check(both[1].end == rules::EffectEnd::untimed, "The curse lasts");

    const auto once = shown({{protection, 3, 0, false}, {protection_radius, 9, 0, false}});
    check(names_of(once) == Names{"Protection from Evil"} &&
              once[0].remaining == std::chrono::minutes{9},
          "One name shows once, for the longer time");
}

// In a fight the party's members show theirs; an enemy's stay unknown.
void a_fight_shows_the_partys_effects()
{
    constexpr int bless = 1;
    const auto fight = arrange(
        {{"Hero", rules::Side::party, {1, 1}, with(with(creature(20), bless), condition::blind)},
         {"Plain", rules::Side::party, {1, 3}, creature(20)},
         {"Orc", rules::Side::opposition, {6, 6}, with(creature(20), condition::blind)}},
        7);
    const auto state = fight.session->snapshot();
    check(names_of(view_of(state, "Hero").status_effects) == Names{"Bless", "Blinded"},
          "The blessed and blinded member shows both");
    check(view_of(state, "Plain").status_effects.empty(), "A member with none shows none");
    check(view_of(state, "Orc").status_effects.empty(), "An enemy's are not told");
}

} // namespace

int main()
{
    try
    {
        conditions_change_attack_rolls();
        dragon_fear_weakens_blows();
        a_stun_takes_turns_until_it_ends();
        one_held_still_can_strike();
        the_krynn_sequels_entangled_lose_their_turns();
        a_fallen_holder_lets_its_victim_go();
        later_fallen_holders_let_their_victims_go();
        falling_ends_what_the_original_lists();
        falling_breaks_a_charm();
        only_a_longer_effect_replaces_one_there();
        champions_dragon_fear_weighs_the_level();
        a_death_knights_fear_takes_those_beside_it();
        a_terrified_member_runs();
        fear_takes_and_gives_back_a_member();
        a_stench_sickens_those_beside_it();
        a_paralyzing_strike_does_no_harm();
        a_revival_waits_for_its_square();
        boots_of_speed_double_movement();
        read_magic_opens_an_unknown_scroll();
        only_lasting_conditions_leave_the_fight();
        mummy_rot_kills_at_its_last_month();
        rot_stops_healing_until_cured();
        mummy_rot_runs_on_in_a_fight();
        a_camp_dispel_does_not_cure_the_rot();
        a_temple_cures_a_lost_mind();
        a_member_shows_its_effects();
        a_fight_shows_the_partys_effects();
        std::cout << "Original effect efficacy passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
