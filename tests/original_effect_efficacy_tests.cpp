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
constexpr int magic_missile = 15, hold_person = 23;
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
            stunned.effects = {{condition::stunned, minutes, 12, false}};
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
            target.effects = {{condition::paralyzed, *minutes_before, 12, false}};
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
    sick.effects = {{condition::sickened, 1, 0, false}};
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
        fallen.effects = {{condition::revival, 2, 255, true}};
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

// Treasures' temple cures a lost mind, and blindness with it (temple.pas,
// RemoveEffect of FEEBLEMIND and BLIND).
void a_temple_cures_a_lost_mind()
{
    const auto creation = original::character_rules(original::default_aging, treasures);
    RandomState random{31};
    rules::CharacterDraft draft;
    draft.race = "human";
    draft.gender = "male";
    draft.character_class = "fighter";
    draft.alignment = "lawful_good";
    draft.name = "Aldo";
    creation->roll_in_place(draft, random);
    const auto sheet = creation->evaluate(draft, rules::NameRequirement::required);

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

} // namespace

int main()
{
    try
    {
        conditions_change_attack_rolls();
        dragon_fear_weakens_blows();
        a_stun_takes_turns_until_it_ends();
        one_held_still_can_strike();
        a_fallen_holder_lets_its_victim_go();
        falling_ends_what_the_original_lists();
        falling_breaks_a_charm();
        only_a_longer_effect_replaces_one_there();
        champions_dragon_fear_weighs_the_level();
        a_death_knights_fear_takes_those_beside_it();
        a_stench_sickens_those_beside_it();
        a_paralyzing_strike_does_no_harm();
        a_revival_waits_for_its_square();
        boots_of_speed_double_movement();
        read_magic_opens_an_unknown_scroll();
        only_lasting_conditions_leave_the_fight();
        a_temple_cures_a_lost_mind();
        std::cout << "Original effect efficacy passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
