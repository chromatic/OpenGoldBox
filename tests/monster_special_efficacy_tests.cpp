// What monsters' special attacks do to their victims under the original
// rules: each test has the special fire in a fight and checks its mechanical
// result (the damage, the saving throw, the condition and what the condition
// then does), not the line the fight logs.
#include "opengold/gold_box_game.h"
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

// The effects' numbers as a fight knows them (original::canonical_effect).
namespace code
{
constexpr int charm = 11, diseased = 34, slowed = 42, wasting_strength = 43,
              wasting_hit_points = 44, rot = 50, paralysis = 52, sleep = 53, mummy_rot = 57,
              immobile = 58, held_still = 336, fear = 342, hugging = 344;
constexpr int paralysis_proof = 109, no_cold = 310, no_fire = 112, half_cold = 118,
              paralysis_poison_proof = 125, resist_fire = 20, no_electricity = 335, fearless = 492,
              gaze_proof = 726;
constexpr int drinking_blood = 1150, constricting = 1156, squeezing = 1401;
} // namespace code

constexpr auto curse = GoldBoxGame::curse_of_the_azure_bonds;
constexpr auto secret = GoldBoxGame::secret_of_the_silver_blades;
constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
constexpr auto darkness = GoldBoxGame::pools_of_darkness;
constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
constexpr auto champions = GoldBoxGame::champions_of_krynn;
constexpr auto death_knights = GoldBoxGame::death_knights_of_krynn;

struct Fight
{
    std::unique_ptr<rules::RulesModule> module;
    std::unique_ptr<rules::CombatSession> session;
    // The round of the monster's last order to attack (attack_until).
    unsigned attack_round{};
};

// A creature of hand-made numbers placed on the field.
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

// An open field but for the walls, wide enough for the longest breath.
Fight arrange(const std::vector<Placed> &placed, std::uint64_t seed,
              GoldBoxGame game = GoldBoxGame::pool_of_radiance,
              const std::vector<rules::Cell> &walls = {})
{
    constexpr int width = 24, height = 8;
    original::Content content;
    content.game = game;
    Fight fight{original::rules_module(std::move(content)), nullptr, 0};
    rules::Encounter encounter;
    encounter.morale = 100;
    encounter.battlefield = {width, height,
                             std::vector<rules::Terrain>(width * height, rules::Terrain::open)};

    for (const auto &wall : walls)
    {
        encounter.battlefield.terrain[static_cast<std::size_t>(wall.y * width + wall.x)] =
            rules::Terrain::obstacle;
    }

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

rules::CombatantView view_of(const rules::CombatSession &session, std::string_view name)
{
    const auto state = session.snapshot();
    const auto found = std::find_if(state.combatants.begin(), state.combatants.end(),
                                    [name](const rules::CombatantView &v)
                                    {
                                        return v.name == name;
                                    });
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

    for (const auto &v : state.combatants)
    {
        if (v.id == state.actor)
        {
            return v.name;
        }
    }

    return {};
}

// The legal command of this verb, at this target when given.
std::optional<rules::Command> offered(const rules::CombatSession &session, std::string_view verb,
                                      std::string_view target = {})
{
    const auto target_id = target.empty() ? rules::EntityId{} : view_of(session, target).id;

    for (const auto &c : session.legal_commands())
    {
        if (c.verb == verb && (target.empty() || c.target == target_id))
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

// How many log entries have this template.
int logged(const rules::CombatSession &session, std::string_view source)
{
    int count = 0;

    for (const auto &entry : session.snapshot().log_entries)
    {
        count += entry.message.source == source ? 1 : 0;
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

// Every creature ends its turn until the named one's comes.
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

// The named creature plays its turns by the original's AI and the others end
// theirs, until the condition holds or the rounds pass.
void ai_plays(rules::CombatSession &session, std::string_view name,
              const std::function<bool()> &done, unsigned rounds)
{
    play_until(
        session,
        [&](const std::string &actor)
        {
            return order(session, actor == name ? "quick" : "end");
        },
        [&]
        {
            return done() || session.snapshot().round > rounds;
        });
}

// A creature's numbers as the fight has them now, its effects among them.
original::Combatant numbers_of(const rules::CombatSession &session, std::string_view name)
{
    const auto numbers = original::Combatant::decode(view_of(session, name).persistent.resources);
    check(numbers.has_value(), std::string(name) + "'s numbers can be read");
    return *numbers;
}

const original::Effect *effect_of(const original::Combatant &numbers, int effect_code)
{
    const auto found = std::ranges::find(numbers.effects, effect_code, &original::Effect::code);
    return found == numbers.effects.end() ? nullptr : &*found;
}

bool has_effect(const rules::CombatSession &session, std::string_view name, int effect_code)
{
    return effect_of(numbers_of(session, name), effect_code) != nullptr;
}

constexpr std::string_view hit_line = "{attacker} hits {name} for {damage}.";

// A monster that hits with every roll but a natural 1, each blow for 1: what
// its touch adds shows in its victim's Hit Points. `second_form` gives it the
// second attack form that some touches ride.
original::Combatant toucher(std::vector<original::Effect> effects, bool second_form = false)
{
    auto c = creature(1000, 1);
    c.thac0 = -20;
    c.attacks = {original::AttackForm{2, 1, 1, 0}, original::AttackForm{}};
    if (second_form)
    {
        c.attacks[1] = c.attacks[0];
    }
    c.effects = std::move(effects);
    return c;
}

// A human whose every saving throw needs this number: 21 fails all but a
// natural 20, 0 makes all but a natural 1.
original::Combatant sufferer(int save_number = 21, int hit_points = 500)
{
    constexpr int human = 7;
    auto c = creature(hit_points);
    c.race = human;
    c.saving_throws.fill(save_number);
    return c;
}

constexpr int never_saves = 21, always_saves = 0;

// "Monster" attacks "Victim" beside it at each of its turns, the victim
// ending its own, until the condition holds or 20 rounds pass.
Fight attack_until(const original::Combatant &attacker, const original::Combatant &target,
                   const std::function<bool(const rules::CombatSession &)> &done,
                   std::uint64_t seed = 47, GoldBoxGame game = GoldBoxGame::pool_of_radiance)
{
    auto fight = arrange({{"Victim", rules::Side::party, {3, 3}, target},
                          {"Monster", rules::Side::opposition, {4, 3}, attacker}},
                         seed, game);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Monster")
            {
                if (const auto melee = offered(session, "melee", "Victim"))
                {
                    fight.attack_round = session.snapshot().round;
                    return *melee;
                }
            }

            return order(session, "end");
        },
        [&]
        {
            return done(session) || session.snapshot().round > 20;
        });
    return fight;
}

// The fight as the monster's first turn of blows that hit leaves it.
Fight first_touch(const original::Combatant &attacker, const original::Combatant &target,
                  GoldBoxGame game = GoldBoxGame::pool_of_radiance, std::uint64_t seed = 47)
{
    auto fight = attack_until(
        attacker, target,
        [](const rules::CombatSession &session)
        {
            return logged(session, hit_line) > 0;
        },
        seed, game);
    check(logged(*fight.session, hit_line) > 0, "The monster hits its victim");
    return fight;
}

// What the first turn of blows that hit took from a 500 Hit Point victim
// beyond the blows' own 1 each: the touch's damage.
int touch_damage(const original::Combatant &attacker, const original::Combatant &target,
                 GoldBoxGame game = GoldBoxGame::pool_of_radiance, std::uint64_t seed = 47)
{
    const auto fight = first_touch(attacker, target, game, seed);
    return 500 - hit_points_of(*fight.session, "Victim") - logged(*fight.session, hit_line);
}

// Whether the named creature gets a turn in the two rounds that follow.
bool acts_within_two_rounds(rules::CombatSession &session, std::string_view name)
{
    const auto last_round = session.snapshot().round + 2;
    bool acted = false;
    play_until(
        session,
        [&](const std::string &actor)
        {
            acted = acted || actor == name;
            return order(session, "end");
        },
        [&]
        {
            return acted || session.snapshot().round > last_round;
        });
    return acted;
}

// The modifier a special gives its victim's saving throw. `fails(number,
// seed)` plays the special, with these dice, on a victim whose save needs
// `number`, and says whether the save failed. A roll that neither a natural 1
// nor a natural 20 decides is 2 to 19, so dice with which the victim saves
// needing 2 + modifier and fails needing 3 + modifier show the modifier is no
// greater, and dice with which it saves needing 19 + modifier and fails
// needing 20 + modifier show it is no less.
void check_save_modifier(int modifier, const std::function<bool(int, std::uint64_t)> &fails,
                         const std::string &what)
{
    const auto turns_at = [&fails](int total)
    {
        for (std::uint64_t seed = 1; seed <= 400; ++seed)
        {
            if (!fails(total, seed) && fails(total + 1, seed))
            {
                return true;
            }
        }

        return false;
    };
    check(turns_at(2 + modifier),
          what + ": a natural 2 saves at " + std::to_string(2 + modifier) + " and no higher");
    check(turns_at(19 + modifier),
          what + ": a natural 19 saves at " + std::to_string(19 + modifier) + " and no higher");
}

// Whether the first turn of blows that hit leaves the victim with the effect.
bool touch_leaves(const original::Combatant &attacker, const original::Combatant &target,
                  int effect_code, GoldBoxGame game = GoldBoxGame::pool_of_radiance,
                  std::uint64_t seed = 47)
{
    const auto fight = first_touch(attacker, target, game, seed);
    return has_effect(*fight.session, "Victim", effect_code);
}

// Whether the first turn of blows that hit kills the victim.
bool touch_kills(const original::Combatant &attacker, const original::Combatant &target,
                 GoldBoxGame game = GoldBoxGame::pool_of_radiance, std::uint64_t seed = 47)
{
    const auto fight = first_touch(attacker, target, game, seed);
    return view_of(*fight.session, "Victim").dead;
}

original::Combatant with_effect(original::Combatant numbers, int effect_code)
{
    numbers.effects.push_back({effect_code, 0, 0, false});
    return numbers;
}

// Effect 79 (effhndlr.pas, EffFireTouch): a hit burns for 2d10 more, of
// magical fire, with no saving throw.
void fire_touch_burns_for_2d10()
{
    const auto burner = toucher({{79, 0, 0, false}});
    const int burn = touch_damage(burner, sufferer(never_saves));
    check(burn >= 2 && burn <= 20, "A fire touch adds 2d10: " + std::to_string(burn));
    check(touch_damage(burner, sufferer(always_saves)) == burn,
          "No saving throw lessens a fire touch");
    check(touch_damage(burner, with_effect(sufferer(never_saves), code::no_fire)) == 0,
          "One that fire cannot harm takes the blow alone");
    check(touch_damage(toucher({}), sufferer(never_saves)) == 0,
          "Without the touch a blow does its own damage alone");
}

// Effect 80 (EffAcidTouch): a hit burns for 1d4 more, of acid.
void acid_touch_burns_for_1d4()
{
    const auto spitter = toucher({{80, 0, 0, false}});
    const int burn = touch_damage(spitter, sufferer(never_saves));
    check(burn >= 1 && burn <= 4, "An acid touch adds 1d4: " + std::to_string(burn));
    check(touch_damage(spitter, sufferer(always_saves)) == burn,
          "No saving throw lessens an acid touch");
    check(touch_damage(spitter, with_effect(sufferer(never_saves), code::no_fire)) == burn,
          "Acid is not fire");
}

// Curse's effect 323 (ovr013): a hit chills for 2d8 more, of magical cold,
// which one that takes half from cold takes half of.
void cold_touch_chills_for_2d8()
{
    const auto chiller = toucher({{323, 0, 0, false}});
    const int chill = touch_damage(chiller, sufferer(never_saves), curse);
    check(chill >= 2 && chill <= 16, "A cold touch adds 2d8: " + std::to_string(chill));
    check(touch_damage(chiller, sufferer(always_saves), curse) == chill,
          "No saving throw lessens a cold touch");
    check(touch_damage(chiller, with_effect(sufferer(never_saves), code::half_cold), curse) ==
              chill / 2,
          "One that takes half from cold takes half of a cold touch");
}

// A harm a saving throw halves: the same dice take the whole roll, within
// these bounds, from one that fails and half of it from one that saves.
// `harm` says what the special takes from a victim.
void check_halved_by_a_save(const std::function<int(const original::Combatant &)> &harm, int least,
                            int most, const std::string &what)
{
    const int whole = harm(sufferer(never_saves));
    check(whole >= least && whole <= most,
          what + " harms by its own dice: " + std::to_string(whole));
    check(whole >= 2, what + " rolled enough to show a half");
    const int saved = harm(sufferer(always_saves));
    check(saved == whole / 2, what + " takes half from one that saves: " + std::to_string(saved) +
                                  " of " + std::to_string(whole));
}

// Pools of Darkness's effect 104 (effhndlr.pas, EffFireDmg4d6): every hit
// burns for 4d6 more, halved by a save against spells.
void darkness_fire_hit_burns_for_4d6()
{
    const auto burner = toucher({{574, 0, 0, false}});
    const auto burn = [&burner](const original::Combatant &target)
    {
        return touch_damage(burner, target, darkness);
    };
    check_halved_by_a_save(burn, 4, 24, "Pools of Darkness's fire with a hit");
    check(burn(with_effect(sufferer(never_saves), code::no_fire)) == 0,
          "Pools of Darkness's fire with a hit is fire");
}

// Death Knights' effect 74 (effhndlr.pas, EffFireTouch): a hit burns for 2d6
// more, halved by a save against spells.
void death_knights_fire_touch_burns_for_2d6()
{
    const auto burner = toucher({{1774, 0, 0, false}});
    check_halved_by_a_save(
        [&burner](const original::Combatant &target)
        {
            return touch_damage(burner, target, death_knights);
        },
        2, 12, "Death Knights' fire touch");
}

// Curse's effect 303: a salamander's blow that does damage adds 1d6 of heat,
// unless its target resists fire.
void salamander_heat_adds_1d6()
{
    const auto salamander = toucher({{303, 0, 0, false}});
    const int heat = touch_damage(salamander, sufferer(never_saves), curse);
    check(heat >= 1 && heat <= 6, "A salamander's heat adds 1d6: " + std::to_string(heat));
    check(touch_damage(salamander, with_effect(sufferer(never_saves), code::resist_fire), curse) ==
              0,
          "One that resists fire takes the blow alone");
}

// A paralysis as the touches give it: helpless, and without a turn.
void check_paralyzed(Fight &fight, int least_minutes, int most_minutes, const std::string &what)
{
    auto &session = *fight.session;
    const auto held = numbers_of(session, "Victim");
    const auto *paralysis = effect_of(held, code::paralysis);
    check(paralysis != nullptr, what + " paralyzes one that fails its save");
    // A round's end takes a minute from it.
    const int minutes =
        paralysis->minutes + static_cast<int>(session.snapshot().round - fight.attack_round);
    check(minutes >= least_minutes && minutes <= most_minutes && paralysis->strength == 12,
          what + " paralyzes for its time: " + std::to_string(minutes));
    check(view_of(session, "Victim").status == "helpless", what + " leaves its victim helpless");
    check(!acts_within_two_rounds(session, "Victim"), what + " takes its victim's turns");
}

// Effect 69 (effhndlr.pas, EffDriderPara): the second attack form's hit
// paralyzes for 1d9+10 minutes unless saved against at -2.
void paralyzing_hit_holds_for_1d9_plus_10()
{
    const auto drider = toucher({{69, 0, 0, false}}, true);
    auto fight = first_touch(drider, sufferer(never_saves));
    check_paralyzed(fight, 11, 19, "A paralyzing hit");
    check(!touch_leaves(drider, sufferer(always_saves), code::paralysis),
          "A paralyzing hit spares one that saves");
    check(!touch_leaves(toucher({{69, 0, 0, false}}), sufferer(never_saves), code::paralysis),
          "The first attack form does not carry the paralyzing hit");
    check_save_modifier(
        -2,
        [&drider](int save_number, std::uint64_t seed)
        {
            return touch_leaves(drider, sufferer(save_number), code::paralysis,
                                GoldBoxGame::pool_of_radiance, seed);
        },
        "A paralyzing hit's save");
}

// Effect 68 (EffGhoulPara): a ghoul's hit paralyzes for 63 minutes unless
// saved against, an elf never. The touch adds the paralysis itself after the
// saving throw (ParalyzeTarget, AddEffect), so immunity to paralysis and
// poison (125), which makes the save, spares its bearer, and immunity to
// paralysis alone (109), which only turns away a spell's, does not.
void ghoul_touch_paralyzes_for_63_minutes()
{
    const auto ghoul = toucher({{68, 0, 0, false}});
    auto fight = first_touch(ghoul, sufferer(never_saves));
    check_paralyzed(fight, 63, 63, "A ghoul's touch");
    check(!touch_leaves(ghoul, sufferer(always_saves), code::paralysis),
          "A ghoul's touch spares one that saves");

    auto elf = sufferer(never_saves);
    elf.race = 2;
    check(!touch_leaves(ghoul, elf, code::paralysis), "A ghoul's touch spares an elf");

    auto half_elf = sufferer(never_saves);
    half_elf.race = 4;
    check(touch_leaves(ghoul, half_elf, code::paralysis), "A ghoul's touch holds a half-elf");
    check(!touch_leaves(ghoul, with_effect(sufferer(never_saves), code::paralysis_poison_proof),
                        code::paralysis),
          "One immune to paralysis and poison makes the save");
    check(touch_leaves(ghoul, with_effect(sufferer(never_saves), code::paralysis_proof),
                       code::paralysis),
          "Immunity to a spell's paralysis does not turn a ghoul's touch away");
}

// Effects 65, 66 and 70 (effhndlr.pas, EffWeakPoisonAttack, EffMildPoisonAttack
// and EffStrongPoisonAttack): the second attack form's hit kills unless saved
// against, at +4, +2 and -2.
void poisons_save_by_their_strength()
{
    struct Poison
    {
        int code, modifier;
    };

    for (const auto &[poison_code, modifier] : {Poison{65, 4}, Poison{66, 2}, Poison{70, -2}})
    {
        const auto what = "Poison " + std::to_string(poison_code);
        const auto biter = toucher({{poison_code, 0, 0, false}}, true);

        for (const auto game : {GoldBoxGame::pool_of_radiance, curse})
        {
            check(touch_kills(biter, sufferer(never_saves), game),
                  what + " kills one that fails its save");
            check(!touch_kills(biter, sufferer(always_saves), game),
                  what + " spares one that saves");
        }

        check_save_modifier(
            modifier,
            [&biter](int save_number, std::uint64_t seed)
            {
                return touch_kills(biter, sufferer(save_number), GoldBoxGame::pool_of_radiance,
                                   seed);
            },
            what + "'s save");
    }
}

// Champions' effect 65 poisons with the first attack form's hit too
// (on_hit), saved against at +4; in Pool of Radiance it rides the second only.
void champions_poison_rides_the_first_attack()
{
    const auto spider = toucher({{65, 0, 0, false}});
    check(touch_kills(spider, sufferer(never_saves), champions),
          "Champions' weak poison kills with the first attack's hit");
    check(!touch_kills(spider, sufferer(always_saves), champions),
          "Champions' weak poison spares one that saves");
    check(!touch_kills(spider, sufferer(never_saves)),
          "Pool of Radiance's weak poison does not ride the first attack");
    check_save_modifier(
        4,
        [&spider](int save_number, std::uint64_t seed)
        {
            return touch_kills(spider, sufferer(save_number), champions, seed);
        },
        "Champions' weak poison's save");
}

// Champions' effect 87: a slight poison, deadly unless saved against at +1.
void champions_slight_poison_saves_at_plus_1()
{
    const auto centipede = toucher({{1487, 0, 0, false}});
    check(touch_kills(centipede, sufferer(never_saves), champions),
          "Champions' slight poison kills one that fails its save");
    check(!touch_kills(centipede, sufferer(always_saves), champions),
          "Champions' slight poison spares one that saves");
    check_save_modifier(
        1,
        [&centipede](int save_number, std::uint64_t seed)
        {
            return touch_kills(centipede, sufferer(save_number), champions, seed);
        },
        "Champions' slight poison's save");
}

// Secret's effect 86 (its effhndlr.pas, PoisonTarget): strong poison kills
// unless saved against at -2; a victim poisonous itself (its 64) saves
// without the penalty.
void secret_strong_poison_saves_at_minus_2()
{
    constexpr int poison_touch = 464;
    const auto snake = toucher({{486, 0, 0, false}});
    check(touch_kills(snake, sufferer(never_saves), secret),
          "Secret's strong poison kills one that fails its save");
    check(!touch_kills(snake, sufferer(always_saves), secret),
          "Secret's strong poison spares one that saves");
    check_save_modifier(
        -2,
        [&snake](int save_number, std::uint64_t seed)
        {
            return touch_kills(snake, sufferer(save_number), secret, seed);
        },
        "Secret's strong poison's save");
    check_save_modifier(
        0,
        [&snake](int save_number, std::uint64_t seed)
        {
            return touch_kills(snake, with_effect(sufferer(save_number), poison_touch), secret,
                               seed);
        },
        "A poisonous victim's save against Secret's strong poison");
}

// Death Knights' effect 2: a hit stuns for 3 rounds unless saved against as
// petrification; one stunned gets no turn (effhndlr.pas, EffStunOnHit and
// EffEndActions, which fxengine.pas runs at TURN_START).
void death_knights_stunning_hit_stops_for_3_rounds()
{
    const auto stunner = toucher({{1702, 0, 0, false}});
    auto fight = first_touch(stunner, sufferer(never_saves), death_knights);
    auto &session = *fight.session;
    const auto stunned = numbers_of(session, "Victim");
    const auto *stun = effect_of(stunned, code::held_still);
    check(stun != nullptr &&
              stun->minutes + static_cast<int>(session.snapshot().round - fight.attack_round) == 3,
          "A stunning hit stuns for 3 rounds");
    play_until(
        session,
        [&](const std::string &actor)
        {
            check(actor != "Victim", "One stunned gets no turn");
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round >= fight.attack_round + 3;
        });
    check(acts_within_two_rounds(session, "Victim"), "The stun over, it has its turns again");
    check(!touch_leaves(stunner, sufferer(always_saves), code::held_still, death_knights),
          "A stunning hit spares one that saves");

    auto hardy = sufferer(always_saves);
    hardy.saving_throws[static_cast<std::size_t>(original::Save::paralysis_poison_death)] =
        never_saves;
    hardy.saving_throws[static_cast<std::size_t>(original::Save::spell)] = never_saves;
    check(!touch_leaves(stunner, hardy, code::held_still, death_knights),
          "The stunning hit's save is the one against petrification");
}

// Effect 87 (EffRotTouch): a mummy's hit rots, with no saving throw: no
// healing for 10 days (50) and death in 1d6 months (57, its strength the
// months by 16s), once.
void mummy_rot_takes_hold_once()
{
    const auto mummy = toucher({{87, 0, 0, false}});
    const auto fight = attack_until(mummy, sufferer(always_saves),
                                    [](const rules::CombatSession &session)
                                    {
                                        return logged(session, hit_line) >= 3;
                                    });
    const auto rotting = numbers_of(*fight.session, "Victim");
    check(logged(*fight.session, hit_line) >= 3, "The mummy hits three times");
    check(std::ranges::count(rotting.effects, code::rot, &original::Effect::code) == 1 &&
              std::ranges::count(rotting.effects, code::mummy_rot, &original::Effect::code) == 1,
          "Three hits rot their victim once, save or no");

    const auto first = first_touch(mummy, sufferer(always_saves));
    const auto touched = numbers_of(*first.session, "Victim");
    // A round's end takes a minute from each.
    const int passed = static_cast<int>(first.session->snapshot().round - first.attack_round);
    const auto *healing_stopped = effect_of(touched, code::rot);
    const auto *months = effect_of(touched, code::mummy_rot);
    check(healing_stopped != nullptr && months != nullptr, "A mummy's first hit rots");
    check(healing_stopped->minutes + passed == 14400, "Mummy rot stops healing for 10 days");
    check(months->minutes + passed == 43200 && months->strength >= 31 && months->strength <= 111 &&
              (months->strength - 15) % 16 == 0,
          "Mummy rot kills in 1d6 months: " + std::to_string(months->strength));
}

// Gateway's effect 159 (EffDiseaseTouch): a mummy's hit wastes Strength and
// Hit Points (43 and 44, by the mummy's level) unless saved against.
void gateway_disease_touch_wastes()
{
    auto mummy = toucher({{1159, 0, 0, false}});
    mummy.level = 6;
    const auto fight = first_touch(mummy, sufferer(never_saves), gateway);
    const auto diseased = numbers_of(*fight.session, "Victim");
    const auto *strength = effect_of(diseased, code::wasting_strength);
    const auto *hit_points = effect_of(diseased, code::wasting_hit_points);
    check(strength != nullptr && hit_points != nullptr && strength->strength == 6 &&
              hit_points->strength == 6 && strength->minutes == 0 && hit_points->minutes == 0,
          "A Gateway mummy's touch wastes Strength and Hit Points by its level, for good");
    check(effect_of(diseased, code::diseased) == nullptr,
          "A Gateway mummy's disease is not a rat's lasting one");
    check(!touch_leaves(mummy, sufferer(always_saves), code::wasting_strength, gateway) &&
              !touch_leaves(mummy, sufferer(always_saves), code::wasting_hit_points, gateway),
          "A Gateway mummy's touch spares one that saves");
}

// Treasures' effect 145 (EffRatDisease): a rat's bite diseases one time in
// 20, unless saved against, and never one diseased already.
void treasures_rat_bite_diseases()
{
    auto rat = toucher({{1345, 0, 0, false}});
    rat.level = 2;
    std::optional<std::uint64_t> diseasing, harmless;

    for (std::uint64_t seed = 1; seed <= 200 && !(diseasing && harmless); ++seed)
    {
        auto &found = touch_leaves(rat, sufferer(never_saves), code::diseased, treasures, seed)
                          ? diseasing
                          : harmless;
        found = found ? found : seed;
    }

    check(diseasing.has_value() && harmless.has_value(),
          "A rat's bite diseases one that fails its save with some dice and not with others");
    const auto fight = first_touch(rat, sufferer(never_saves), treasures, *diseasing);
    const auto bitten = numbers_of(*fight.session, "Victim");

    for (const int effect_code : {code::diseased, code::wasting_strength, code::wasting_hit_points})
    {
        const auto *effect = effect_of(bitten, effect_code);
        check(effect != nullptr && effect->strength == 2 && effect->minutes == 0,
              "A rat's disease lasts and wastes by the rat's level: " +
                  std::to_string(effect_code));
    }

    check(!touch_leaves(rat, sufferer(always_saves), code::diseased, treasures, *diseasing),
          "The dice that disease spare one that saves");
    check(!touch_leaves(rat, with_effect(sufferer(never_saves), code::diseased),
                        code::wasting_strength, treasures, *diseasing),
          "A rat's bite does not disease one diseased already");
}

// Gateway's effect 154 (EffCharmGaze): a harpy's touch charms to its side
// unless saved against as a spell.
void charming_touch_takes_its_victim()
{
    const auto harpy = toucher({{1154, 0, 0, false}});
    const auto fight = first_touch(harpy, sufferer(never_saves), gateway);
    const auto charmed = numbers_of(*fight.session, "Victim");
    const auto *charm = effect_of(charmed, code::charm);
    check(charm != nullptr && charm->strength == 128 + 3 && charm->minutes == 0,
          "A harpy's touch charms for the opposition, for good");
    check(view_of(*fight.session, "Victim").side == rules::Side::opposition,
          "One a harpy charmed fights on the harpy's side");

    const auto spared = first_touch(harpy, sufferer(always_saves), gateway);
    check(!has_effect(*spared.session, "Victim", code::charm) &&
              view_of(*spared.session, "Victim").side == rules::Side::party,
          "A harpy's touch spares one that saves");

    auto spell_wise = sufferer(never_saves);
    spell_wise.saving_throws[static_cast<std::size_t>(original::Save::spell)] = always_saves;
    check(!touch_leaves(harpy, spell_wise, code::charm, gateway),
          "The harpy's touch is saved against as a spell");
}

// Whether the creature can step anywhere at its turn.
bool can_move_at_its_turn(rules::CombatSession &session, std::string_view name)
{
    until_turn_of(session, name);
    check(actor_name(session) == name, std::string(name) + " gets a turn");
    return offered(session, "move").has_value();
}

// What the holder's next turn takes from its held victim, and with how many
// blows or squeezes.
struct Squeezed
{
    int damage{};
    int blows{};
};

int squeezes_logged(const rules::CombatSession &session)
{
    return logged(session, hit_line) + logged(session, "{attacker} squeezes {name} for {damage}.");
}

// Plays the round after the one the hold began in, in which the holder's turn
// comes once. Its start squeezes, bites or drinks and spends it, so the
// holder never gets to act. (When the holder also comes first in the round
// after, that turn's blows are counted too.)
Squeezed next_turn_of_holder(rules::CombatSession &session)
{
    const int hit_points = hit_points_of(session, "Victim");
    const int blows = squeezes_logged(session);
    const auto hold_round = session.snapshot().round;
    bool acted = false;
    play_until(
        session,
        [&](const std::string &actor)
        {
            acted = acted || (actor == "Monster" && session.snapshot().round > hold_round);
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round >= hold_round + 2;
        });
    check(!acted, "Holding its victim spends the holder's turn");
    return {hit_points - hit_points_of(session, "Victim"), squeezes_logged(session) - blows};
}

// The fight when the monster first takes hold of its victim, with the dice
// (of seeds 1 to 60) that make each blow of the hold's next turn hit and give
// the holder no second turn while it is watched.
Fight held_fight(const original::Combatant &holder, const original::Combatant &target,
                 int hold_code, GoldBoxGame game, int blows, Squeezed &squeezed)
{
    for (std::uint64_t seed = 1; seed <= 60; ++seed)
    {
        auto fight = attack_until(
            holder, target,
            [hold_code](const rules::CombatSession &session)
            {
                return has_effect(session, "Monster", hold_code);
            },
            seed, game);

        if (!has_effect(*fight.session, "Monster", hold_code))
        {
            continue;
        }

        auto probe = fight.module->restore(fight.session->save());
        squeezed = next_turn_of_holder(*probe);

        if (squeezed.blows == blows)
        {
            return fight;
        }
    }

    check(false, "The monster takes hold with some dice");
    return {};
}

// Curse's effect 296 (AffectOwlbearHugAttackCheck): an owlbear's hit on a
// natural 18 or more hugs: its victim cannot move, and the owlbear's next
// turn squeezes it with one blow of 2d8.
void owlbear_hug_holds_and_squeezes()
{
    Squeezed squeezed;
    auto fight = held_fight(toucher({{296, 0, 0, false}}), sufferer(never_saves), code::hugging,
                            curse, 1, squeezed);
    auto &session = *fight.session;
    const auto victim_id = static_cast<int>(view_of(session, "Victim").id);
    check(effect_of(numbers_of(session, "Monster"), code::hugging)->strength == victim_id,
          "The owlbear's hug names its victim");
    check(has_effect(session, "Victim", code::immobile), "One hugged is held");
    check(!can_move_at_its_turn(session, "Victim"), "One hugged cannot move");
    check(squeezed.damage >= 2 && squeezed.damage <= 16,
          "An owlbear squeezes for 2d8: " + std::to_string(squeezed.damage));
}

// Gateway's owlbear (its BiteAndHold, AttackHug) squeezes with two blows of
// 2d8, and never hugs one held already.
void gateway_owlbear_squeezes_twice()
{
    Squeezed squeezed;
    const auto owlbear = toucher({{296, 0, 0, false}});
    auto fight = held_fight(owlbear, sufferer(never_saves), code::hugging, gateway, 2, squeezed);
    check(squeezed.damage >= 4 && squeezed.damage <= 32,
          "A Gateway owlbear squeezes for two blows of 2d8: " + std::to_string(squeezed.damage));

    const auto held_already = attack_until(
        owlbear, with_effect(sufferer(never_saves), code::immobile),
        [](const rules::CombatSession &session)
        {
            return has_effect(session, "Monster", code::hugging);
        },
        1, gateway);
    check(held_already.session->snapshot().round > 20 &&
              !has_effect(*held_already.session, "Monster", code::hugging),
          "A Gateway owlbear does not hug one held already in 20 rounds of blows");
}

// Gateway's effect 149 (cbtacts.pas, AttackDrainBlood): a stirge's hit
// attaches on 1 to 4 of a d10; its victim cannot move, and the stirge's next
// turn drinks with two blows of 1d4.
void gateway_stirge_attaches_and_drinks()
{
    Squeezed drunk;
    auto fight = held_fight(toucher({{1149, 0, 0, false}}), sufferer(never_saves),
                            code::drinking_blood, gateway, 2, drunk);
    auto &session = *fight.session;
    check(logged(session, hit_line) >= 1, "The stirge attaches with a hit");
    check(has_effect(session, "Victim", code::immobile), "One a stirge drinks from is held");
    check(!can_move_at_its_turn(session, "Victim"), "One a stirge drinks from cannot move");
    check(drunk.damage >= 2 && drunk.damage <= 8,
          "A Gateway stirge drinks for two blows of 1d4: " + std::to_string(drunk.damage));

    bool missed_its_hold = false;

    for (std::uint64_t seed = 1; seed <= 60 && !missed_its_hold; ++seed)
    {
        const auto first =
            first_touch(toucher({{1149, 0, 0, false}}), sufferer(never_saves), gateway, seed);
        missed_its_hold = !has_effect(*first.session, "Monster", code::drinking_blood) &&
                          !has_effect(*first.session, "Victim", code::immobile);
    }

    check(missed_its_hold, "Not every hit of a stirge attaches");
}

// Gateway's effect 155 (AttackConstrict): a squid's hit constricts on 1 to 4
// of a d10; its victim cannot move, and the squid's next turn squeezes with
// two blows of 1d2.
void gateway_squid_constricts_and_squeezes()
{
    Squeezed squeezed;
    auto fight = held_fight(toucher({{1155, 0, 0, false}}), sufferer(never_saves),
                            code::constricting, gateway, 2, squeezed);
    auto &session = *fight.session;
    check(has_effect(session, "Victim", code::immobile), "One a squid constricts is held");
    check(!can_move_at_its_turn(session, "Victim"), "One a squid constricts cannot move");
    check(squeezed.damage >= 2 && squeezed.damage <= 4,
          "A Gateway squid squeezes for two blows of 1d2: " + std::to_string(squeezed.damage));
}

// Treasures' effects 149 to 151 (T20GrabHelper): a yeti's hit on an attack
// roll of 20 or more grabs; its victim cannot move, and the yeti's next turn
// squeezes for 2d8, 4d5 or 6d4 without a blow.
void treasures_yeti_grabs_and_squeezes()
{
    struct Grab
    {
        int code, dice, sides;
    };

    for (const auto &[grab_code, dice, sides] :
         {Grab{1349, 2, 8}, Grab{1350, 4, 5}, Grab{1351, 6, 4}})
    {
        Squeezed squeezed;
        auto fight = held_fight(toucher({{grab_code, 0, 0, false}}), sufferer(never_saves),
                                code::squeezing, treasures, 1, squeezed);
        auto &session = *fight.session;
        const auto what = "A yeti's grab " + std::to_string(grab_code);
        check(has_effect(session, "Victim", code::held_still), what + " holds its victim still");
        check(!can_move_at_its_turn(session, "Victim"), what + " keeps its victim from moving");
        check(squeezed.damage >= dice && squeezed.damage <= dice * sides,
              what + " squeezes for its dice: " + std::to_string(squeezed.damage));
    }
}

// A yeti (T20GrabHelper) and a kampfult (EffKampfultCrush) take hold only of
// one that nothing holds still already.
void treasures_holders_spare_one_held_already()
{
    constexpr int crushes = 1344;

    for (const int hold_code : {1349, crushes})
    {
        const auto holds = [hold_code](const original::Combatant &target, std::uint64_t seed)
        {
            const auto fight = attack_until(
                toucher({{hold_code, 0, 0, false}}), target,
                [](const rules::CombatSession &session)
                {
                    return has_effect(session, "Monster", code::squeezing);
                },
                seed, treasures);
            return has_effect(*fight.session, "Monster", code::squeezing);
        };
        const auto held = with_effect(sufferer(never_saves), code::held_still);
        int free_held = 0;

        for (std::uint64_t fight_number = 1; fight_number <= 10; ++fight_number)
        {
            const auto seed = fight_number * 1009;
            free_held += holds(sufferer(never_saves), seed) ? 1 : 0;
            check(!holds(held, seed),
                  "Hold " + std::to_string(hold_code) + " spares one held already");
        }

        check(free_held > 0, "Hold " + std::to_string(hold_code) + " takes one that is free");
    }
}

// Effect 73 (cbtacts.pas, RearClawRake): when both claws hit, the rear claws
// rake with two more blows of 2d4, and never when the monster has one claw.
void rake_follows_two_claw_hits()
{
    constexpr std::string_view rake_line = "{attacker} rakes {name}.";
    auto cat = toucher({{73, 0, 0, false}});
    cat.attacks[0].rate_per_two_rounds = 4;
    std::optional<Fight> raked;

    for (std::uint64_t seed = 1; seed <= 60 && !raked; ++seed)
    {
        auto fight = attack_until(
            cat, sufferer(never_saves),
            [rake_line](const rules::CombatSession &session)
            {
                return logged(session, rake_line) > 0;
            },
            seed);

        // Both rear claws hitting shows the whole of the rake.
        if (logged(*fight.session, rake_line) == 1 && logged(*fight.session, hit_line) == 4)
        {
            raked = std::move(fight);
        }
    }

    check(raked.has_value(), "Two claw hits in the first round rake with both rear claws");
    const int raking = 500 - hit_points_of(*raked->session, "Victim") - 2;
    check(raking >= 4 && raking <= 16,
          "The rear claws rake for two blows of 2d4: " + std::to_string(raking));

    const auto one_claw = attack_until(toucher({{73, 0, 0, false}}), sufferer(never_saves),
                                       [](const rules::CombatSession &session)
                                       {
                                           return logged(session, hit_line) >= 5;
                                       });
    check(logged(*one_claw.session, rake_line) == 0 &&
              500 - hit_points_of(*one_claw.session, "Victim") ==
                  logged(*one_claw.session, hit_line),
          "One claw's hits never rake");
}

// A monster whose power goes off at its turn and that never moves from its
// square: hurt, so that a breath of its Hit Points shows it is the maximum.
original::Combatant powerful(int power, int strength = 0)
{
    auto c = toucher({{power, 0, strength, false}, {code::immobile, 0, 0, false}});
    c.hit_points = 25;
    c.max_hit_points = 37;
    return c;
}

// "Monster" at the field's west edge plays its turns by its own AI, "Victim"
// so many squares east of it, until the condition holds or the rounds pass.
Fight power_plays(const original::Combatant &monster, const original::Combatant &target,
                  int distance, GoldBoxGame game,
                  const std::function<bool(const rules::CombatSession &)> &done,
                  unsigned rounds = 20, std::uint64_t seed = 47)
{
    auto fight = arrange({{"Victim", rules::Side::party, {distance, 3}, target},
                          {"Monster", rules::Side::opposition, {0, 3}, monster}},
                         seed, game);
    auto &session = *fight.session;
    ai_plays(
        session, "Monster",
        [&]
        {
            return done(session);
        },
        rounds);
    return fight;
}

// The fight as the first use of the power, which logs this line, leaves it.
Fight first_power(const original::Combatant &monster, const original::Combatant &target,
                  int distance, GoldBoxGame game, std::string_view line, std::uint64_t seed = 47)
{
    auto fight = power_plays(
        monster, target, distance, game,
        [line](const rules::CombatSession &session)
        {
            return logged(session, line) > 0;
        },
        20, seed);
    check(logged(*fight.session, line) > 0, "The monster uses its power: " + std::string(line));
    return fight;
}

// How often the power is used in this many rounds.
int uses_of_power(const original::Combatant &monster, int distance, GoldBoxGame game,
                  std::string_view line, unsigned rounds)
{
    const auto fight = power_plays(
        monster, sufferer(always_saves, 5000), distance, game,
        [](const rules::CombatSession &)
        {
            return false;
        },
        rounds);
    return logged(*fight.session, line);
}

// What the fight took from a 500 Hit Point creature beyond the monster's own
// blows, which do 1 each.
int harm_beyond_blows(const rules::CombatSession &session)
{
    return 500 - hit_points_of(session, "Victim") - logged(session, hit_line);
}

// Dice with which no victim of the breaths, spits and bolts below rolls a save
// that a natural 1 or 20 decides.
constexpr std::uint64_t plain_saves = 1009;

// The breaths and spits that strike one victim: its harm, halved by a save
// against breath, what is proof against it, and how far it reaches.
void single_breaths_harm_their_victim()
{
    constexpr std::string_view spits = "{name} spits acid.", fire = "{name} breathes fire.",
                               ice = "{name} breathes ice.";

    struct Breath
    {
        std::string_view what;
        GoldBoxGame game;
        int code;
        std::string_view line;
        int least, most, reach, proof;
    };

    for (const auto &breath : {
             // effhndlr.pas, EffSpitAcid: 8d4 at less than 4 squares.
             Breath{"An ankheg's acid", GoldBoxGame::pool_of_radiance, 121, spits, 8, 32, 3, 0},
             // magic.pas, EffSpitAcidBreath: its maximum Hit Points; Gateway's 1d12.
             Breath{"Curse's giant slug's acid", curse, 286, spits, 37, 37, 6, 0},
             Breath{"Gateway's giant slug's acid", gateway, 286, spits, 1, 12, 6, 0},
             // effhndlr.pas, EffSpitAcid: 1d13+3.
             Breath{"Treasures' giant slug's acid", treasures, 1337, spits, 4, 16, 6, 0},
             // effhndlr.pas, EffSpitAtTarget and EffBreatheFireAdjacent.
             Breath{"Secret's giant slug's acid", secret, 481, spits, 4, 32, 6, 0},
             Breath{"A pyrohydra's fire", secret, 467, fire, 8, 8, 1, code::no_fire},
             // effhndlr.pas, EffBreatheFireAdjacent and EffBreatheIce.
             Breath{"A hell hound's fire", treasures, 1338, fire, 7, 7, 1, code::no_fire},
             Breath{"An ice hound's cold", treasures, 1354, ice, 7, 7, 1, code::no_cold},
         })
    {
        const std::string what{breath.what};
        const auto monster = powerful(breath.code);
        const auto harm = [&](const original::Combatant &target)
        {
            return harm_beyond_blows(
                *first_power(monster, target, breath.reach, breath.game, breath.line, plain_saves)
                     .session);
        };
        check_halved_by_a_save(harm, breath.least, breath.most, what);

        if (breath.proof != 0)
        {
            check(harm(with_effect(sufferer(never_saves), breath.proof)) == 0,
                  what + " spares one proof against it");
        }

        auto wary = sufferer(never_saves);
        wary.saving_throws[static_cast<std::size_t>(original::Save::breath_weapon)] = always_saves;
        check(harm(wary) == harm(sufferer(always_saves)), what + " is saved against as breath");
        check(uses_of_power(monster, breath.reach + 1, breath.game, breath.line, 12) == 0,
              what + " reaches no farther than " + std::to_string(breath.reach) + " squares");
    }
}

// The hounds' fire and cold are not a dragon's breath: proof against that
// (effect 273, EffImmuneBreath, which looks for the breath's own bit) does not
// stop them (EffBreatheFireAdjacent, EffBreatheIce).
void breath_proof_does_not_stop_treasures_hounds()
{
    constexpr int breath_proof = 273;

    for (const auto &[hound, line] : {std::pair{1338, std::string_view{"{name} breathes fire."}},
                                      std::pair{1354, std::string_view{"{name} breathes ice."}}})
    {
        const auto breathed =
            first_power(powerful(hound), with_effect(sufferer(never_saves), breath_proof), 1,
                        treasures, line, plain_saves);
        check(harm_beyond_blows(*breathed.session) == 7,
              "Hound " + std::to_string(hound) + "'s breath harms one proof against a dragon's");
    }
}

// The ankheg's acid is spent with its first use, and its acid touch with it
// (effhndlr.pas, EffSpitAcid).
void an_ankhegs_spit_spends_its_acid()
{
    auto ankheg = powerful(121);
    ankheg.effects.push_back({80, 0, 0, false});
    const auto fight = first_power(ankheg, sufferer(never_saves), 3, GoldBoxGame::pool_of_radiance,
                                   "{name} spits acid.");
    check(!has_effect(*fight.session, "Monster", 121) && !has_effect(*fight.session, "Monster", 80),
          "An ankheg that spat has neither its spit nor its acid touch left");
}

// A pyrohydra breathes from the second round, for as many rounds as its first
// attack's rate (Secret's effhndlr.pas, EffBreatheFireAdjacent).
void a_pyrohydra_breathes_as_often_as_it_has_heads()
{
    constexpr std::string_view line = "{name} breathes fire.";
    auto hydra = powerful(467);
    hydra.attacks[0].rate_per_two_rounds = 5;
    check(uses_of_power(hydra, 1, secret, line, 1) == 0, "No fire in the first round");
    check(uses_of_power(hydra, 1, secret, line, 12) == 5, "Five rounds of fire from five heads");
}

// Secret's giant slug (EffSpitAtTarget) hits 1 time in 10 in the first round,
// then 1 in 10 for each square nearer than 11: always from beside its victim,
// and half the time from 6 squares.
void secrets_slug_spits_truer_from_near()
{
    constexpr std::string_view hits = "{name} spits acid.",
                               misses = "{name} spits acid and misses.";
    const auto slug = powerful(481);
    const auto spits_in = [&](int distance, unsigned rounds, std::uint64_t seed)
    {
        const auto fight = power_plays(
            slug, sufferer(always_saves, 5000), distance, secret,
            [](const rules::CombatSession &)
            {
                return false;
            },
            rounds, seed);
        return std::pair{logged(*fight.session, hits), logged(*fight.session, misses)};
    };
    int first_round_hits = 0, later_hits = 0;

    for (std::uint64_t seed = 1; seed <= 200; ++seed)
    {
        const auto [first_hits, first_misses] = spits_in(6, 1, seed);
        check(first_hits + first_misses == 1, "The slug spits in the first round");
        const auto [both_hits, both_misses] = spits_in(6, 2, seed);
        check(both_hits + both_misses == 2, "The slug spits in the second round");
        first_round_hits += first_hits;
        later_hits += both_hits - first_hits;
    }

    // 200 throws at 10% and at 50%, each within five standard deviations.
    check(first_round_hits >= 1 && first_round_hits <= 41,
          "First round spits hit 1 in 10: " + std::to_string(first_round_hits) + " of 200");
    check(later_hits >= 65 && later_hits <= 135, "Later spits from 6 squares hit half the time: " +
                                                     std::to_string(later_hits) + " of 200");
    check(spits_in(1, 10, 47).second <= 1 && spits_in(1, 10, 47).first >= 9,
          "From beside its victim only the first round's spit can miss");
}

// The dragons' breath along a path from their square (magic.pas,
// EffBreatheFire; Secret's and Death Knights' EffDragonBreath).
struct PathBreath
{
    std::string what;
    GoldBoxGame game;
    int code, length;
    bool three_wide, through_friends;
};

const std::array<PathBreath, 3> &path_breaths()
{
    static const std::array<PathBreath, 3> breaths{{
        {"Curse's red dragon's fire", curse, 328, 9, true, true},
        {"Death Knights' death breath", death_knights, 1800, 8, false, false},
        {"Secret's white dragon's cold", secret, 483, 7, true, false},
    }};
    return breaths;
}

constexpr std::string_view breathes = "{name} breathes.";

// The fight after the dragon's first turn, "Victim" 3 squares from it, and
// these others placed too.
Fight dragon_turn(const PathBreath &breath, const original::Combatant &target,
                  std::vector<Placed> others = {})
{
    others.push_back({"Victim", rules::Side::party, {3, 3}, target});
    others.push_back({"Monster", rules::Side::opposition, {0, 3}, powerful(breath.code)});
    auto fight = arrange(others, plain_saves, breath.game);
    until_turn_of(*fight.session, "Monster");
    check(fight.session->submit(order(*fight.session, "quick")), "The dragon plays its turn");
    return fight;
}

void path_breaths_burn_all_in_their_path()
{
    for (const auto &breath : path_breaths())
    {
        check_halved_by_a_save(
            [&breath](const original::Combatant &target)
            {
                return harm_beyond_blows(*dragon_turn(breath, target).session);
            },
            37, 37, breath.what);

        // Only the victim is within the 6 squares it aims at.
        const auto fight = dragon_turn(
            breath, sufferer(never_saves),
            {{"Last", rules::Side::party, {breath.length, 3}, sufferer(never_saves)},
             {"Beyond", rules::Side::party, {breath.length + 1, 3}, sufferer(never_saves)},
             {"Beside", rules::Side::party, {breath.length, 4}, sufferer(never_saves)}});
        const auto &session = *fight.session;
        check(hit_points_of(session, "Victim") == 500 - 37 &&
                  hit_points_of(session, "Last") == 500 - 37,
              breath.what + " takes its breather's maximum Hit Points from each to its length");
        check(hit_points_of(session, "Beyond") == 500, breath.what + " ends at its length");
        check(hit_points_of(session, "Beside") == (breath.three_wide ? 500 - 37 : 500),
              breath.what + " is as wide as it should be");
        check(uses_of_power(powerful(breath.code), 3, breath.game, breathes, 10) == 3,
              breath.what + " comes three times a fight");
    }

    check(hit_points_of(
              *dragon_turn(path_breaths()[0], with_effect(sufferer(never_saves), code::no_fire))
                   .session,
              "Victim") == 500,
          "A red dragon's breath is fire");
    check(hit_points_of(
              *dragon_turn(path_breaths()[2], with_effect(sufferer(never_saves), code::no_cold))
                   .session,
              "Victim") == 500,
          "A white dragon's breath is cold");
}

// Dark Queen's effect 204 (fxcombat.c, fx_poison_steam_breath): steam for the
// breather's maximum Hit Points, halved by a save, three squares from it.
void dark_queen_steam_scalds_to_three_squares()
{
    constexpr auto game = GoldBoxGame::dark_queen_of_krynn;
    constexpr std::string_view steams = "{name} breathes steam.";
    const auto dragon = powerful(original::canonical_effect(204, game), 3);
    check_halved_by_a_save(
        [&](const original::Combatant &target)
        {
            return harm_beyond_blows(
                *first_power(dragon, target, 3, game, steams, plain_saves).session);
        },
        37, 37, "Dark Queen's steam");
    check(uses_of_power(dragon, 4, game, steams, 12) == 0,
          "Dark Queen's steam reaches no farther than 3 squares");
}

// Curse's red dragon breathes through its own side, as its EffBreatheFire
// never looks for them; Death Knights' holds its breath.
void only_curses_red_dragon_burns_its_friends()
{
    for (const auto &breath : path_breaths())
    {
        const auto fight =
            dragon_turn(breath, sufferer(never_saves),
                        {{"Friend", rules::Side::opposition, {5, 3}, sufferer(never_saves)}});
        const int lost = breath.through_friends ? 37 : 0;
        check(hit_points_of(*fight.session, "Friend") == 500 - lost &&
                  hit_points_of(*fight.session, "Victim") == 500 - lost &&
                  logged(*fight.session, breathes) == (breath.through_friends ? 1 : 0),
              breath.what + (breath.through_friends ? " burns a friend in its path"
                                                    : " is held for a friend in its path"));
    }
}

// Curse's effect 132 (magic.pas, EffThrowLightning): in the first four rounds
// Tyranthraxus throws lightning, 16d6 where it aims and 16d6 to each further
// along the bolt, halved by a save; a wall turns it back through its victim.
void tyranthraxus_throws_lightning_for_four_rounds()
{
    constexpr std::string_view throws = "{name} throws lightning.";
    const auto monster = powerful(332);
    const auto bolt = [&](const original::Combatant &target, const std::vector<rules::Cell> &walls)
    {
        // "Farther" stands beyond the 12 squares he aims within.
        auto fight = arrange({{"Victim", rules::Side::party, {6, 3}, target},
                              {"Farther", rules::Side::party, {13, 3}, sufferer(never_saves)},
                              {"Monster", rules::Side::opposition, {0, 3}, monster}},
                             plain_saves, curse, walls);
        until_turn_of(*fight.session, "Monster");
        check(fight.session->submit(order(*fight.session, "quick")), "He plays his turn");
        check(logged(*fight.session, throws) == 1, "He throws lightning in the first round");
        return fight;
    };
    const auto harm = [&bolt](const original::Combatant &target)
    {
        return harm_beyond_blows(*bolt(target, {}).session);
    };
    check_halved_by_a_save(harm, 16, 96, "Tyranthraxus's lightning");
    check(harm(with_effect(sufferer(never_saves), code::no_electricity)) == 0,
          "Lightning spares one proof against electricity");
    const int beyond = 500 - hit_points_of(*bolt(sufferer(never_saves), {}).session, "Farther");
    check(beyond >= 16 && beyond <= 96,
          "The bolt runs on for 16d6 more: " + std::to_string(beyond));

    const int there_and_back = harm_beyond_blows(*bolt(sufferer(never_saves), {{8, 3}}).session);
    check(there_and_back >= harm(sufferer(never_saves)) + 16,
          "A bolt a wall turns back strikes its victim twice");
    check(uses_of_power(monster, 6, curse, throws, 4) == 4 &&
              uses_of_power(monster, 6, curse, throws, 10) == 4,
          "He throws lightning in each of the first four rounds and no more");
}

// His bolt runs 10 squares past its aim (LightningPath's 10).
void tyranthraxus_bolt_runs_ten_squares()
{
    const auto struck_at = [](int column)
    {
        auto fight = arrange({{"Victim", rules::Side::party, {6, 3}, sufferer(never_saves)},
                              {"Farthest", rules::Side::party, {column, 3}, sufferer(never_saves)},
                              {"Monster", rules::Side::opposition, {0, 3}, powerful(332)}},
                             47, curse);
        auto &session = *fight.session;
        until_turn_of(session, "Monster");
        check(session.submit(order(session, "quick")), "He plays his turn");
        return hit_points_of(session, "Farthest") < 500;
    };
    check(struck_at(15), "The bolt strikes one 9 squares past its aim");
    check(!struck_at(18), "It strikes none 12 squares past it");
}

// The charming gazes: Pool of Radiance's effect 84 (effhndlr.pas,
// EffCharmGaze), saved against as a spell at -2, and the kit's and Death
// Knights' (their 124, fx_spell_gaze and EffGazeCharm), which cast Charm
// Person. The kit's vampires' takes the fight's number 84 too.
void charming_gazes_take_their_victim()
{
    struct Gaze
    {
        std::string_view what;
        GoldBoxGame game;
        int code, modifier;
    };

    for (const auto &gaze :
         {Gaze{"Pool of Radiance's charming gaze", GoldBoxGame::pool_of_radiance, 84, -2},
          Gaze{"The kit's charming gaze", GoldBoxGame::unlimited_adventures, 84, 0},
          Gaze{"Death Knights' charming gaze", death_knights, 524, 0}})
    {
        const std::string what{gaze.what};
        const auto gazed_at = [&gaze](const original::Combatant &target, std::uint64_t seed = 47)
        {
            return first_power(powerful(gaze.code), target, 5, gaze.game, "{name} gazes.", seed);
        };
        const auto taken = gazed_at(sufferer(never_saves));
        const auto charmed = numbers_of(*taken.session, "Victim");
        const auto *charm = effect_of(charmed, code::charm);
        check(charm != nullptr && charm->minutes == 0 && charm->strength >= 128,
              what + " charms for the opposition, for good");
        check(view_of(*taken.session, "Victim").side == rules::Side::opposition,
              what + " brings its victim to the gazer's side");

        const auto spared = gazed_at(sufferer(always_saves));
        check(view_of(*spared.session, "Victim").side == rules::Side::party &&
                  !has_effect(*spared.session, "Victim", code::charm),
              what + " spares one that saves");
        auto spell_wise = sufferer(never_saves);
        spell_wise.saving_throws[static_cast<std::size_t>(original::Save::spell)] = always_saves;
        check(!has_effect(*gazed_at(spell_wise).session, "Victim", code::charm),
              what + " is saved against as a spell");
        check_save_modifier(
            gaze.modifier,
            [&gazed_at](int save_number, std::uint64_t seed)
            {
                return has_effect(*gazed_at(sufferer(save_number), seed).session, "Victim",
                                  code::charm);
            },
            what + "'s save");
    }

    check(
        !has_effect(*first_power(powerful(84), with_effect(sufferer(never_saves), code::gaze_proof),
                                 5, GoldBoxGame::unlimited_adventures, "{name} gazes.")
                         .session,
                    "Victim", code::charm),
        "One that meets gazes unharmed is not charmed");
}

// A victim that saves against everything but petrification.
original::Combatant brittle()
{
    auto c = sufferer(always_saves);
    c.saving_throws[static_cast<std::size_t>(original::Save::petrification_polymorph)] =
        never_saves;
    return c;
}

// Curse's effect 126 (magic.pas, EffAimedParalyzingGaze) holds for an hour,
// Gateway's (effhndlr.pas, EffParalyzingGaze) for good, each unless saved
// against as petrification.
void paralyzing_gazes_hold_their_victim()
{
    struct Gaze
    {
        std::string_view what;
        GoldBoxGame game;
        int code, minutes;
    };

    for (const auto &gaze : {Gaze{"Curse's paralyzing gaze", curse, 326, 60},
                             Gaze{"Gateway's paralyzing gaze", gateway, 1126, 0}})
    {
        const std::string what{gaze.what};
        auto fight = first_power(powerful(gaze.code), brittle(), 5, gaze.game, "{name} gazes.");
        auto &session = *fight.session;
        const auto held = numbers_of(session, "Victim");
        const auto *paralysis = effect_of(held, code::paralysis);
        // The round's end takes a minute from one that has any.
        const int passed = gaze.minutes == 0 ? 0 : static_cast<int>(session.snapshot().round) - 1;
        check(paralysis != nullptr && paralysis->minutes + passed == gaze.minutes,
              what + " paralyzes one that fails its save, for its time");
        check(view_of(session, "Victim").status == "helpless",
              what + " leaves its victim helpless");
        check(!acts_within_two_rounds(session, "Victim"), what + " takes its victim's turns");
        check(!has_effect(*first_power(powerful(gaze.code), sufferer(always_saves), 5, gaze.game,
                                       "{name} gazes.")
                               .session,
                          "Victim", code::paralysis),
              what + " spares one that saves");
    }
}

// Treasures' effect 148 (effhndlr.pas, EffBreatheStone): twice a fight, at one
// within 2 squares, which turns to stone unless it saves against
// petrification or meets gazes unharmed.
void a_gorgimera_breathes_stone_twice()
{
    const auto gorgimera = powerful(1348);
    const auto status_of = [&gorgimera](const original::Combatant &target)
    {
        return view_of(*first_power(gorgimera, target, 2, treasures, breathes).session, "Victim")
            .status;
    };
    check(status_of(brittle()) == "stoned", "A gorgimera's breath turns to stone");
    check(status_of(sufferer(always_saves)).empty(), "Its breath spares one that saves");
    check(status_of(with_effect(brittle(), code::gaze_proof)).empty(),
          "Its breath spares one that meets gazes unharmed");
    check(uses_of_power(gorgimera, 2, treasures, breathes, 12) == 2, "It breathes twice a fight");
    check(uses_of_power(gorgimera, 3, treasures, breathes, 12) == 0,
          "Its breath reaches 2 squares");
}

// Treasures' effect 143 (effhndlr.pas, EffThrowSpines): six spines, each with
// an attack roll of its own and 1d6, at one it sees within 10 squares.
void a_manticore_fires_six_spines()
{
    constexpr std::string_view fires = "{name} fires its spines.";
    const auto manticore = powerful(1343);
    std::optional<int> six_hits;

    for (std::uint64_t seed = 1; seed <= 20 && !six_hits; ++seed)
    {
        const auto fight = first_power(manticore, sufferer(), 10, treasures, fires, seed);
        const int hits = logged(*fight.session, hit_line);
        const int lost = 500 - hit_points_of(*fight.session, "Victim");
        check(hits <= 6 && lost >= hits && lost <= 6 * hits, "Each spine that hits does 1d6");

        if (hits == 6)
        {
            six_hits = lost;
        }
    }

    check(six_hits.has_value() && *six_hits > 6, "All six spines hit with some dice, for 1d6 each");
    auto clumsy = manticore;
    clumsy.thac0 = 60;
    const auto wide = first_power(clumsy, sufferer(), 10, treasures, fires);
    check(hit_points_of(*wide.session, "Victim") == 500, "A spine that misses does nothing");
    check(uses_of_power(manticore, 11, treasures, fires, 5) == 0, "Spines reach 10 squares");
}

// Its spines leave the manticore its turn and its claws (EffThrowSpines never
// ends its actions): beside its victim it goes on to strike.
void a_manticore_claws_after_its_spines()
{
    auto manticore = powerful(1343);
    manticore.attacks[0] = {2, 1, 1, 50};
    const auto fight =
        first_power(manticore, sufferer(never_saves), 1, treasures, "{name} fires its spines.", 3);
    check(500 - hit_points_of(*fight.session, "Victim") > 50, "It claws for 51 after its spines");
}

// Treasures' effect 147 (effhndlr.pas, EffSlowAura): a stone golem slows one
// it picks for 6 rounds, one not slowed already; the slowed move half as far.
void a_stone_golem_slows_for_six_rounds()
{
    constexpr int stone = 255;
    constexpr std::string_view slows = "{name} slows {target}.";
    const auto golem = powerful(1347, stone);
    auto fight = first_power(golem, sufferer(always_saves), 5, treasures, slows);
    auto &session = *fight.session;
    const auto slowed_numbers = numbers_of(session, "Victim");
    const auto *slowed = effect_of(slowed_numbers, code::slowed);
    check(slowed != nullptr &&
              slowed->minutes + static_cast<int>(session.snapshot().round) - 1 == 6,
          "A stone golem slows for 6 rounds, with no saving throw");

    const auto movement_at_turn = [](rules::CombatSession &played)
    {
        until_turn_of(played, "Victim");
        return view_of(played, "Victim").movement_feet;
    };
    // The round after, in which the slowed creature's movement is counted anew.
    const auto next_round = [](rules::CombatSession &played)
    {
        const auto round = played.snapshot().round;
        play_until(
            played,
            [&played](const std::string &)
            {
                return order(played, "end");
            },
            [&played, round]
            {
                return played.snapshot().round > round;
            });
    };
    auto unslowed = power_plays(toucher({}), sufferer(always_saves), 5, treasures,
                                [](const rules::CombatSession &)
                                {
                                    return true;
                                });
    next_round(session);
    check(movement_at_turn(session) * 2 == movement_at_turn(*unslowed.session),
          "One slowed moves half as far");
    check(uses_of_power(golem, 5, treasures, slows, 5) == 1,
          "One slowed already is not slowed again");
    check(uses_of_power(golem, 5, treasures, slows, 8) == 2,
          "One slowed no longer is slowed again");
}

// Death Knights' effect 70 (effhndlr.pas, EffImmolate): at each of its turns
// it burns everyone beside it, friend or foe, for 1d6 with no saving throw.
void death_knights_immolation_burns_all_beside_it()
{
    const auto burned = [](const original::Combatant &target)
    {
        auto fight =
            arrange({{"Victim", rules::Side::party, {3, 3}, target},
                     {"Distant", rules::Side::party, {2, 3}, sufferer(never_saves)},
                     {"Friend", rules::Side::opposition, {5, 3}, sufferer(never_saves)},
                     {"Monster", rules::Side::opposition, {4, 3}, toucher({{1770, 0, 0, false}})}},
                    47, death_knights);
        until_turn_of(*fight.session, "Monster");
        return fight;
    };
    auto fight = burned(sufferer(never_saves));
    auto &session = *fight.session;
    const int first = 500 - hit_points_of(session, "Victim");
    const int friendly = 500 - hit_points_of(session, "Friend");
    check(first >= 1 && first <= 6 && friendly >= 1 && friendly <= 6,
          "Immolation burns foe and friend beside it for 1d6 each");
    check(hit_points_of(session, "Distant") == 500 && hit_points_of(session, "Monster") == 1000,
          "Immolation burns neither its bearer nor one 2 squares off");
    check(hit_points_of(*burned(sufferer(always_saves)).session, "Victim") == 500 - first,
          "No saving throw lessens immolation");
    check(hit_points_of(*burned(with_effect(sufferer(never_saves), code::no_fire)).session,
                        "Victim") == 500,
          "Immolation is fire");

    check(session.submit(order(session, "end")), "The burning creature ends its turn");
    until_turn_of(session, "Monster");
    const int second = 500 - hit_points_of(session, "Victim") - first;
    check(second >= 1 && second <= 6, "Immolation burns again at the next turn");
}

// Champions' and Death Knights' effect 72 (effhndlr.pas, EffDragonFear): one
// of the other side beside it flees unless it saves against spells or knows
// no fear.
void a_death_knights_aura_frightens_those_beside_it()
{
    for (const auto game : {champions, death_knights})
    {
        const auto beside = [game](const original::Combatant &target, int distance)
        {
            return power_plays(powerful(1472), target, distance, game,
                               [](const rules::CombatSession &session)
                               {
                                   return actor_name(session) == "Monster";
                               });
        };
        auto fight = beside(sufferer(never_saves), 1);
        auto &session = *fight.session;
        check(has_effect(session, "Victim", code::fear), "Its aura frightens one beside it");
        until_turn_of(session, "Victim");
        check(session.submit(order(session, "quick")), "The frightened creature plays its turn");
        const auto fled = view_of(session, "Victim");
        check(fled.cell.x > 1 || fled.fled, "One frightened runs from it");

        check(!has_effect(*beside(sufferer(always_saves), 1).session, "Victim", code::fear),
              "Its aura spares one that saves");
        check(!has_effect(*beside(with_effect(sufferer(never_saves), code::fearless), 1).session,
                          "Victim", code::fear),
              "Its aura spares the fearless");
        check(!has_effect(*beside(sufferer(never_saves), 2).session, "Victim", code::fear),
              "Its aura reaches only one beside it");
    }
}

// A power is used once a turn even by one that cannot move: it stays in its
// move and attack until its round is finished (combatai.pas, AiMoveAttack), so
// the powers at its top go off once.
void a_boxed_in_monster_uses_its_power_once_a_turn()
{
    auto slug = toucher({{481, 0, 0, false}});
    slug.movement = 6;
    auto fight = arrange({{"Victim", rules::Side::party, {6, 3}, sufferer(always_saves, 5000)},
                          {"Monster", rules::Side::opposition, {0, 3}, slug},
                          {"North", rules::Side::opposition, {0, 2}, creature(50)},
                          {"Northeast", rules::Side::opposition, {1, 2}, creature(50)},
                          {"East", rules::Side::opposition, {1, 3}, creature(50)},
                          {"Southeast", rules::Side::opposition, {1, 4}, creature(50)},
                          {"South", rules::Side::opposition, {0, 4}, creature(50)}},
                         1, secret);
    auto &session = *fight.session;
    ai_plays(
        session, "Monster",
        []
        {
            return false;
        },
        1);
    check(logged(session, "{name} spits acid.") +
                  logged(session, "{name} spits acid and misses.") ==
              1,
          "A boxed in slug spits once in a round");
}

// The beholders' eyes (cbtacts.pas, AttackEyeRays; the kit's cbaction.c,
// eye_rays): each ray slays its own way within its own distance, a save
// sparing its victim, and past them Fear, Slow and Sleep are cast. Each power
// is used once a turn, and at every turn.
struct Beholder
{
    std::string what;
    GoldBoxGame game;
    int code;
};

const std::array<Beholder, 5> &beholders()
{
    static const std::array<Beholder, 5> all{{
        {"Curse's beholder", curse, 287},
        {"Gateway's beholder", gateway, 287},
        {"Pools of Darkness's beholder", darkness, 717},
        {"Treasures' beholder", treasures, 717},
        {"The kit's beholder", GoldBoxGame::unlimited_adventures, 717},
    }};
    return all;
}

// How many of its four rays a beholder has fired.
int rays_fired(const rules::CombatSession &session)
{
    return logged(session, "{name} fires a disintegrating ray.") +
           logged(session, "{name} fires a petrifying ray.") +
           logged(session, "{name} fires a death ray.") +
           logged(session, "{name} fires a wounding ray.");
}

// The fight after the beholder's first turn.
Fight beholder_turn(const Beholder &beholder, const original::Combatant &target, int distance)
{
    return power_plays(powerful(beholder.code), target, distance, beholder.game,
                       [](const rules::CombatSession &session)
                       {
                           return rays_fired(session) > 0 ||
                                  has_effect(session, "Victim", code::slowed);
                       });
}

// A victim that saves against everything but this.
original::Combatant weak_to(original::Save save)
{
    auto c = sufferer(always_saves);
    c.saving_throws[static_cast<std::size_t>(save)] = never_saves;
    return c;
}

void beholders_rays_slay_by_distance()
{
    struct Ray
    {
        int distance;
        original::Save save;
        std::string_view status;
    };

    for (const auto &beholder : beholders())
    {
        for (const auto &[distance, save, status] :
             {Ray{2, original::Save::breath_weapon, "gone"},
              Ray{3, original::Save::petrification_polymorph, "stoned"},
              Ray{4, original::Save::paralysis_poison_death, "dead"}})
        {
            const auto what = beholder.what + "'s ray at " + std::to_string(distance) + " squares";
            const auto struck = beholder_turn(beholder, weak_to(save), distance);
            check(view_of(*struck.session, "Victim").status == status,
                  what + " leaves its victim " + std::string(status));
            const auto spared = view_of(
                *beholder_turn(beholder, sufferer(always_saves), distance).session, "Victim");
            check(spared.status != status && !spared.dead, what + " spares one that saves");
        }

        const auto wounded = beholder_turn(beholder, sufferer(always_saves), 5);
        const int wound = 500 - hit_points_of(*wounded.session, "Victim");
        check(wound >= 3 && wound <= 17,
              beholder.what + " wounds for 2d8+1 at 5 squares: " + std::to_string(wound));
    }
}

void beholders_fire_four_rays_from_near()
{
    for (const auto &beholder : beholders())
    {
        const auto fight = beholder_turn(beholder, sufferer(always_saves), 2);
        check(rays_fired(*fight.session) == 4, beholder.what + " fires four rays at 2 squares");
        check(uses_of_power(powerful(beholder.code), 5, beholder.game,
                            "{name} fires a wounding ray.", 3) >= 2,
              beholder.what + " wounds again at its next turn");
    }
}

void beholders_cast_fear_slow_and_sleep_past_their_rays()
{
    for (const auto &beholder : beholders())
    {
        const auto struck = beholder_turn(beholder, sufferer(never_saves), 6);
        const auto &session = *struck.session;
        check(hit_points_of(session, "Victim") == 500, beholder.what + "'s rays reach 5 squares");
        check(has_effect(session, "Victim", code::fear), beholder.what + " casts Fear");
        check(has_effect(session, "Victim", code::slowed), beholder.what + " casts Slow");
        check(has_effect(session, "Victim", code::sleep) &&
                  view_of(session, "Victim").status == "helpless",
              beholder.what + " casts Sleep, which leaves its victim helpless");
        check(!has_effect(*beholder_turn(beholder, sufferer(always_saves), 6).session, "Victim",
                          code::fear),
              beholder.what + "'s Fear is saved against");
    }
}

} // namespace

int main()
{
    try
    {
        fire_touch_burns_for_2d10();
        acid_touch_burns_for_1d4();
        cold_touch_chills_for_2d8();
        darkness_fire_hit_burns_for_4d6();
        death_knights_fire_touch_burns_for_2d6();
        salamander_heat_adds_1d6();
        paralyzing_hit_holds_for_1d9_plus_10();
        ghoul_touch_paralyzes_for_63_minutes();
        poisons_save_by_their_strength();
        champions_poison_rides_the_first_attack();
        champions_slight_poison_saves_at_plus_1();
        secret_strong_poison_saves_at_minus_2();
        death_knights_stunning_hit_stops_for_3_rounds();
        mummy_rot_takes_hold_once();
        gateway_disease_touch_wastes();
        treasures_rat_bite_diseases();
        charming_touch_takes_its_victim();
        owlbear_hug_holds_and_squeezes();
        gateway_owlbear_squeezes_twice();
        gateway_stirge_attaches_and_drinks();
        gateway_squid_constricts_and_squeezes();
        treasures_yeti_grabs_and_squeezes();
        treasures_holders_spare_one_held_already();
        rake_follows_two_claw_hits();
        single_breaths_harm_their_victim();
        breath_proof_does_not_stop_treasures_hounds();
        an_ankhegs_spit_spends_its_acid();
        a_pyrohydra_breathes_as_often_as_it_has_heads();
        secrets_slug_spits_truer_from_near();
        path_breaths_burn_all_in_their_path();
        dark_queen_steam_scalds_to_three_squares();
        only_curses_red_dragon_burns_its_friends();
        tyranthraxus_throws_lightning_for_four_rounds();
        tyranthraxus_bolt_runs_ten_squares();
        charming_gazes_take_their_victim();
        paralyzing_gazes_hold_their_victim();
        a_gorgimera_breathes_stone_twice();
        a_manticore_fires_six_spines();
        a_manticore_claws_after_its_spines();
        a_stone_golem_slows_for_six_rounds();
        death_knights_immolation_burns_all_beside_it();
        a_death_knights_aura_frightens_those_beside_it();
        a_boxed_in_monster_uses_its_power_once_a_turn();
        beholders_rays_slay_by_distance();
        beholders_fire_four_rays_from_near();
        beholders_cast_fear_slow_and_sleep_past_their_rays();
        std::cout << "Monsters' special attacks under the original rules passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
