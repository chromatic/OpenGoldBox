// What the original combat tests in original_combat_*_tests.cpp share.
#pragma once

#include "opengold/dark_queen_records.h"
// Fights under the original rules (docs/CAMPAIGN-GUIDE.md, plan step 4).
#include "opengold/combat_demo.h"
#include "opengold/creature_catalog.h"
#include "opengold/formats.h"
#include "opengold/dice.h"
#include "opengold/original.h"
#include "opengold/original_combat.h"
#include "opengold/original_content.h"
#include "opengold/original_rules.h"
#include "opengold/original_spells.h"
#include "opengold/ua_session.h"
#include "installed_games.h"
#include "original_creation_support.h"
#include "test_support.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace combat_tests
{

using namespace opengold;

using opengold::test::check;

using rules::Ability;

// A checkpoint as formats 27 to 31 wrote it: without the ending of 32 and 33,
// no Attack Ally and no member a win woke.
std::string without_ally_ending(std::string checkpoint);

inline constexpr std::string_view kobold_key = "MON2CHA.DAX:0";

rules::CharacterSheet fighter(int strength, int hit_points);

// A kobold as its record holds it: THAC0 20, Armor Class 7, 4 Hit Points,
// movement 6 and a 1d4 attack each round.
por::CharacterRecord kobold_record();

struct Fight
{
    std::unique_ptr<rules::RulesModule> module;
    std::unique_ptr<rules::CombatSession> session;
};

Fight start(std::uint64_t seed);

void all_quick(rules::CombatSession &session, const std::function<bool()> &done,
               unsigned rounds = 30);

// Attack an enemy in reach, else step to the square nearest an enemy, else end.
rules::Command choose(const rules::CombatSession &session);

std::vector<std::string> play(rules::CombatSession &session, unsigned steps = 1000);

// A creature of hand-made numbers placed on an open field.
struct Placed
{
    std::string name;
    rules::Side side;
    rules::Cell cell;
    original::Combatant numbers;
};

original::Combatant creature(int hit_points, int level = 1);

Fight arrange(const std::vector<Placed> &placed, std::uint64_t seed,
              const std::vector<rules::Cell> &walls = {}, unsigned morale = 100,
              GoldBoxGame game = GoldBoxGame::pool_of_radiance, bool outdoors = false,
              bool no_magic = false,
              const std::function<void(rules::Encounter &)> &adjust = nullptr,
              std::vector<por::ItemTemplate> item_types = {}, bool gazes_played = false);

const rules::CombatantView &view_of(const rules::Snapshot &state, std::string_view name);

// A temporary snapshot cannot own a borrowed view after this call returns.
rules::CombatantView view_of(rules::Snapshot &&state, std::string_view name);

std::string actor_name(const rules::CombatSession &session);

// The legal command of this verb, at this target or destination when given.
std::optional<rules::Command> offered(const rules::CombatSession &session, std::string_view verb,
                                      std::string_view target = {},
                                      std::optional<rules::Cell> destination = {});

rules::Command order(const rules::CombatSession &session, std::string_view verb,
                     std::string_view target = {}, std::optional<rules::Cell> destination = {});

// How many log entries have this template, from this attacker when given.
int logged(const rules::CombatSession &session, std::string_view source,
           std::string_view attacker = {});

// Each creature does what the policy gives it until the condition holds.
void play_until(rules::CombatSession &session,
                const std::function<rules::Command(const std::string &actor)> &policy,
                const std::function<bool()> &done, unsigned steps = 200);

void until_turn_of(rules::CombatSession &session, std::string_view name);

// Read the stored cost as a number, rather than letting an out-of-range
// number wrap to a different, valid cost. Exercise both cost-bearing layouts.
void checkpoint_square_cost_values(const Fight &fight, std::size_t costs_at);

original::Combatant left_by_fight(const rules::CombatSession &session, std::string_view name);

std::optional<rules::Command> use_command(const rules::CombatSession &session, int ordinal,
                                          int spell);

original::Combatant archer(int arrows);

// A monster with morale 50 (its NPC byte 0x80 + 25) that has lost three
// quarters of its Hit Points, in an encounter of morale 50.
original::Combatant shaken(int movement, int intelligence);

// A monster that always hits, with these attack forms and effects.
original::Combatant monster(original::AttackForm primary, original::AttackForm secondary,
                            std::vector<original::Effect> effects);

// A victim that fails every saving throw but on a natural 20.
original::Combatant victim(int hit_points = 500);

// The monster attacks the victim at each of its turns, the victim ending its
// own, until the condition holds or 20 rounds pass.
Fight attack_until(const original::Combatant &attacker, const original::Combatant &target,
                   const std::function<bool(const rules::CombatSession &)> &done,
                   std::uint64_t seed = 47, GoldBoxGame game = GoldBoxGame::pool_of_radiance);

// The party's attacker strikes the target at each of its turns until the
// condition holds or 30 rounds pass; a far-off ogre keeps the fight going.
Fight strike_until(const original::Combatant &attacker, const original::Combatant &target,
                   const std::function<bool(const rules::CombatSession &)> &done,
                   std::uint64_t seed = 53, GoldBoxGame game = GoldBoxGame::pool_of_radiance);

// The damage of the attacker's first hit on the target.
int first_hit(const original::Combatant &attacker, const original::Combatant &target,
              GoldBoxGame game = GoldBoxGame::pool_of_radiance);

// A cleric of this level.
original::Combatant cleric(int level);

original::Combatant undead(int undead_level);

// A caster of this class and level with these spells memorized.
original::Combatant caster(original::ClassSlot slot, int level, std::vector<int> spells);

std::optional<rules::Command> cast_command(const rules::CombatSession &session, int spell);

std::optional<rules::Command> aim_at(const rules::CombatSession &session, std::string_view name);

std::optional<rules::Command> aim_at_cell(const rules::CombatSession &session, rules::Cell cell);

// The caster casts the spell at once at the creature or square, from its turn.
void cast_now(rules::CombatSession &session, std::string_view caster_name, int spell,
              const std::function<std::optional<rules::Command>()> &aim);

using original::ClassSlot;

inline constexpr int fireball_spell = 47, cure_light_wounds = 3;

// A spell with a casting time, its target chosen before it begins (#1251).
std::optional<rules::Command> planned_cast(const rules::CombatSession &session, int spell);

// The monsters fight and the party only waits, until the round or the fight is
// over or the condition holds.
void wait_out(rules::CombatSession &session, const std::function<bool()> &done);

// A Mage whose turn it is, about to cast its Fireball at the Orc's square.
Fight fight_before_a_fireball(rules::Cell orc, std::uint64_t seed, bool with_wall = false);

inline constexpr rules::Cell distant_orc{6, 2}, orc_beside_the_mage{2, 2};

void choose_the_fireballs_square(rules::CombatSession &session, rules::Cell square);

// The seed of a fight in which the Fireball goes off, or is lost to a blow.
std::uint64_t fireball_seed(rules::Cell orc, std::string_view outcome);

// A Cleric whose turn it is, about to cure the wounded Friend beside it.
Fight fight_before_a_cure(std::uint64_t seed);

void begin_the_cure(rules::CombatSession &session);

// Leave a manual turn on each side of the Cleric's spell completion.
std::uint64_t cure_seed();

// Plays the fight, `striker` meleeing `target` at each of its turns and the
// others ending theirs, until the fight ends or `done` holds.
void strike_until(
    rules::CombatSession &session, std::string_view striker, std::string_view target,
    const std::function<bool()> &done =
        []
    {
        return false;
    });

// A creature an outlook reaches.
const rules::CreatureOutlook &outlook_for(const rules::AreaOutlook &outlook, rules::EntityId id);

double expected_loss(const rules::CreatureOutlook &creature);

bool near(double first, double second);

rules::EntityId id_of(const rules::CombatSession &session, std::string_view name);

// A monster of the AI with these effects.
original::Combatant special(std::vector<original::Effect> effects, int hit_points = 30);

inline constexpr auto secret_game = GoldBoxGame::secret_of_the_silver_blades;

Fight arrange_secret(const std::vector<Placed> &placed, std::uint64_t seed);

// The named creature plays its turns by the original's AI and the others end
// theirs, until the condition holds or the rounds pass.
void ai_plays(rules::CombatSession &session, std::string_view name,
              const std::function<bool()> &done, unsigned rounds);

inline constexpr auto darkness_game = GoldBoxGame::pools_of_darkness;

original::Combatant paladin(int level);

void run_touches_tests();
void run_leadership_tests();
void run_turns_tests();
void run_missiles_tests();
void run_spells_tests();
void run_curse_tests();
void run_gear_tests();
void run_later_spells_tests();
void run_computer_tests();
void run_secret_tests();
void run_kit_tests();
void run_darkness_tests();

} // namespace combat_tests
