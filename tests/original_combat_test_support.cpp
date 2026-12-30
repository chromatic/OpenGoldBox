#include "original_combat_test_support.h"

namespace combat_tests
{

// A checkpoint as formats 27 to 31 wrote it: without the ending of 32 and 33,
// no Attack Ally and no member a win woke.
std::string without_ally_ending(std::string checkpoint)
{
    check(checkpoint.ends_with("0 0 "), "The checkpoint ends with no ally attacked or woken");
    checkpoint.erase(checkpoint.size() - 4);
    return checkpoint;
}

rules::CharacterSheet fighter(int strength, int hit_points)
{
    rules::CharacterSheet sheet;
    sheet.identity = original::identity();
    sheet.name = "Fighter " + std::to_string(strength);
    sheet.scores = {};
    sheet.scores[Ability::strength] = strength;
    sheet.scores[Ability::dexterity] = 12;
    sheet.scores[Ability::constitution] = 14;
    sheet.scores[Ability::intelligence] = 10;
    sheet.scores[Ability::wisdom] = 10;
    sheet.scores[Ability::charisma] = 10;
    sheet.hit_points = hit_points;
    rules::CharacterSheet::Original numbers;
    numbers.class_levels[static_cast<std::size_t>(original::ClassSlot::fighter)] = 1;
    numbers.thac0 = original::thac0(numbers.class_levels, opengold::GoldBoxGame::pool_of_radiance);
    numbers.saving_throws =
        original::saving_throws(numbers.class_levels, opengold::GoldBoxGame::pool_of_radiance);
    sheet.original = numbers;
    return sheet;
}

// A kobold as its record holds it: THAC0 20, Armor Class 7, 4 Hit Points,
// movement 6 and a 1d4 attack each round.
por::CharacterRecord kobold_record()
{
    por::CharacterRecord record;
    record.name = "KOBOLD";
    record.base_thac0 = 20;
    record.base_armor_class = 7;
    record.max_hit_points = 4;
    record.base_movement = 6;
    record.base_attacks[0] = {2, {1, 4, 0}};
    record.current_abilities = {10, 8, 10, 10, 10, 10, 0};
    record.abilities = record.current_abilities;
    return record;
}

Fight start(std::uint64_t seed)
{
    original::Content content;
    content.bestiary.emplace(std::string(kobold_key),
                             original::combatant_from_record(kobold_record()));
    Fight fight{original::rules_module(std::move(content)), nullptr};
    rules::Encounter encounter;
    encounter.battlefield = {8, 6, std::vector<rules::Terrain>(48, rules::Terrain::open)};
    rules::EntityId id = 1;
    for (const auto &sheet : {fighter(17, 10), fighter(12, 8)})
    {
        rules::Participant member;
        member.id = id++;
        member.name = sheet.name;
        member.definition = "member";
        member.side = rules::Side::party;
        member.cell = {0, static_cast<int>(id)};
        member.character_profile = fight.module->character_profile(sheet, {}).data;
        encounter.participants.push_back(member);
    }
    for (int n = 0; n < 3; ++n)
    {
        rules::Participant kobold;
        kobold.id = id++;
        kobold.name = "Kobold " + std::to_string(n + 1);
        kobold.definition = std::string(kobold_key);
        kobold.side = rules::Side::opposition;
        kobold.cell = {7, 1 + n * 2};
        encounter.participants.push_back(kobold);
    }
    fight.session = fight.module->create(std::move(encounter), seed);
    return fight;
}

// Attack an enemy in reach, else step to the square nearest an enemy, else end.
rules::Command choose(const rules::CombatSession &session)
{
    const auto commands = session.legal_commands();
    const auto melee = std::find_if(commands.begin(), commands.end(),
                                    [](const rules::Command &c)
                                    {
                                        return c.verb == "melee";
                                    });
    if (melee != commands.end())
    {
        return *melee;
    }
    const auto state = session.snapshot();
    const auto &actor = *std::find_if(state.combatants.begin(), state.combatants.end(),
                                      [&state](const rules::CombatantView &v)
                                      {
                                          return v.id == state.actor;
                                      });
    const auto distance = [&](rules::Cell cell)
    {
        int best = 1000;
        for (const auto &v : state.combatants)
        {
            if (v.side != actor.side && v.conscious)
            {
                best = std::min(best,
                                std::max(std::abs(v.cell.x - cell.x), std::abs(v.cell.y - cell.y)));
            }
        }
        return best;
    };
    const rules::Command *best = nullptr;
    for (const auto &c : commands)
    {
        if (c.verb == "move" && distance(c.destination) < distance(actor.cell) &&
            (!best || distance(c.destination) < distance(best->destination)))
        {
            best = &c;
        }
    }
    if (best)
    {
        return *best;
    }
    return *std::find_if(commands.begin(), commands.end(),
                         [](const rules::Command &c)
                         {
                             return c.verb == "end";
                         });
}

std::vector<std::string> play(rules::CombatSession &session, unsigned steps)
{
    for (unsigned step = 0; step < steps && session.snapshot().outcome == rules::Outcome::ongoing;
         ++step)
    {
        check(session.submit(choose(session)), "Every chosen command is legal");
    }
    return session.snapshot().log();
}

original::Combatant creature(int hit_points, int level)
{
    original::Combatant c;
    c.hit_points = c.max_hit_points = hit_points;
    c.attacks[0] = {2, 1, 2, 0};
    c.level = level;
    return c;
}

Fight arrange(const std::vector<Placed> &placed, std::uint64_t seed,
              const std::vector<rules::Cell> &walls, unsigned morale, GoldBoxGame game,
              bool outdoors, bool no_magic, const std::function<void(rules::Encounter &)> &adjust,
              std::vector<por::ItemTemplate> item_types, bool gazes_played)
{
    original::Content content;
    content.game = game;
    content.item_types = std::move(item_types);
    Fight fight{original::rules_module(std::move(content)), nullptr};
    fight.module->play_unplayed_gazes(gazes_played);
    rules::Encounter encounter;
    encounter.morale = morale;
    encounter.outdoors = outdoors;
    encounter.no_magic = no_magic;
    encounter.battlefield = {8, 8, std::vector<rules::Terrain>(64, rules::Terrain::open)};
    for (const auto wall : walls)
    {
        encounter.battlefield.terrain[static_cast<std::size_t>(wall.y * 8 + wall.x)] =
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
    if (adjust)
    {
        adjust(encounter);
    }
    fight.session = fight.module->create(std::move(encounter), seed);
    return fight;
}

const rules::CombatantView &view_of(const rules::Snapshot &state, std::string_view name)
{
    return *std::find_if(state.combatants.begin(), state.combatants.end(),
                         [name](const rules::CombatantView &v)
                         {
                             return v.name == name;
                         });
}

// A temporary snapshot cannot own a borrowed view after this call returns.
rules::CombatantView view_of(rules::Snapshot &&state, std::string_view name)
{
    return view_of(static_cast<const rules::Snapshot &>(state), name);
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
                                      std::string_view target,
                                      std::optional<rules::Cell> destination)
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
                     std::string_view target, std::optional<rules::Cell> destination)
{
    const auto command = offered(session, verb, target, destination);
    check(command.has_value(), actor_name(session) + " is offered " + std::string(verb));
    return *command;
}

// How many log entries have this template, from this attacker when given.
int logged(const rules::CombatSession &session, std::string_view source, std::string_view attacker)
{
    int count = 0;
    for (const auto &entry : session.snapshot().log_entries)
    {
        const bool by = attacker.empty() ||
                        std::any_of(entry.message.arguments.begin(), entry.message.arguments.end(),
                                    [attacker](const rules::MessageArgument &a)
                                    {
                                        return a.name == "attacker" && a.value == attacker;
                                    });
        count += entry.message.source == source && by ? 1 : 0;
    }
    return count;
}

// Each creature does what the policy gives it until the condition holds.
void play_until(rules::CombatSession &session,
                const std::function<rules::Command(const std::string &actor)> &policy,
                const std::function<bool()> &done, unsigned steps)
{
    for (unsigned step = 0;
         step < steps && !done() && session.snapshot().outcome == rules::Outcome::ongoing; ++step)
    {
        check(session.submit(policy(actor_name(session))), "Every chosen command is legal");
    }
}

// Read the stored cost as a number, rather than letting an out-of-range
// number wrap to a different, valid cost. Exercise both cost-bearing layouts.
void checkpoint_square_cost_values(const Fight &fight, std::size_t costs_at)
{
    const auto checkpoint = fight.session->save();
    const auto first_cost = checkpoint.find(' ', costs_at) + 1;
    const auto cost_end = checkpoint.find(' ', first_cost);
    check(first_cost > costs_at && cost_end != std::string::npos,
          "The checkpoint fixture contains a square cost");
    const auto with_cost = [&](std::string_view cost)
    {
        auto changed = checkpoint;
        changed.replace(first_cost, cost_end - first_cost, cost);
        return changed;
    };
    for (unsigned cost = 1; cost <= 255; ++cost)
    {
        const auto changed = with_cost(std::to_string(cost));
        const auto restored = fight.module->restore(changed);
        check(restored->snapshot().battlefield.move_cost.front() == cost &&
                  restored->save() == changed,
              "A checkpoint preserves every valid square cost: " + std::to_string(cost));
    }
    for (const auto cost : {"0", "256", "257", "4294967297", "18446744073709551616"})
    {
        test::rejects(
            [&]
            {
                (void)fight.module->restore(with_cost(cost));
            },
            "A checkpoint rejects an out-of-range square cost without narrowing it: " +
                std::string(cost));
    }
}

original::Combatant archer(int arrows)
{
    auto c = creature(50);
    original::Missile bow;
    bow.range = 7;
    bow.rate_per_two_rounds = 4;
    bow.loaded = true;
    bow.quantity = arrows;
    c.missile = bow;
    return c;
}

// The archer's turn, the others ending theirs until it comes.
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

// A monster with morale 50 (its NPC byte 0x80 + 25) that has lost three
// quarters of its Hit Points, in an encounter of morale 50.
original::Combatant shaken(int movement, int intelligence)
{
    auto c = creature(20, 0);
    c.hit_points = 5;
    c.morale = 0x80 + 25;
    c.movement = movement;
    c.intelligence = intelligence;
    return c;
}

// A monster that always hits, with these attack forms and effects.
original::Combatant monster(original::AttackForm primary, original::AttackForm secondary,
                            std::vector<original::Effect> effects)
{
    auto c = creature(1000, 1);
    c.thac0 = -20;
    c.attacks = {primary, secondary};
    c.effects = std::move(effects);
    return c;
}

// A victim that fails every saving throw but on a natural 20.
original::Combatant victim(int hit_points)
{
    auto c = creature(hit_points);
    c.saving_throws = {21, 21, 21, 21, 21};
    return c;
}

// The monster attacks the victim at each of its turns, the victim ending its
// own, until the condition holds or 20 rounds pass.
Fight attack_until(const original::Combatant &attacker, const original::Combatant &target,
                   const std::function<bool(const rules::CombatSession &)> &done,
                   std::uint64_t seed, GoldBoxGame game)
{
    auto fight = arrange({{"Victim", rules::Side::party, {3, 3}, target},
                          {"Monster", rules::Side::opposition, {4, 3}, attacker}},
                         seed, {}, 100, game);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Monster")
            {
                if (const auto melee = offered(session, "melee", "Victim"))
                {
                    return *melee;
                }
            }
            return order(session, "end");
        },
        [&]
        {
            return done(session) || session.snapshot().round > 20;
        },
        400);
    return fight;
}

// The victim's numbers as the fight leaves them (CombatantView::persistent).
original::Combatant left_by_fight(const rules::CombatSession &session, std::string_view name)
{
    const auto numbers =
        original::Combatant::decode(view_of(session.snapshot(), name).persistent.resources);
    check(numbers.has_value(), std::string(name) + "'s numbers outlast the fight");
    return *numbers;
}

// The party's attacker strikes the target at each of its turns until the
// condition holds or 30 rounds pass; a far-off ogre keeps the fight going.
Fight strike_until(const original::Combatant &attacker, const original::Combatant &target,
                   const std::function<bool(const rules::CombatSession &)> &done,
                   std::uint64_t seed, GoldBoxGame game)
{
    auto ogre = creature(1000, 0);
    ogre.movement = 0;
    auto fight = arrange({{"Attacker", rules::Side::party, {3, 3}, attacker},
                          {"Target", rules::Side::opposition, {4, 3}, target},
                          {"Ogre", rules::Side::opposition, {7, 7}, ogre}},
                         seed, {}, 100, game);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Attacker")
            {
                if (const auto melee = offered(session, "melee", "Target"))
                {
                    return *melee;
                }
            }
            return order(session, "end");
        },
        [&]
        {
            return done(session) || session.snapshot().round > 30;
        },
        600);
    return fight;
}

// The damage of the attacker's first hit on the target.
int first_hit(const original::Combatant &attacker, const original::Combatant &target,
              GoldBoxGame game)
{
    auto fight = strike_until(
        attacker, target,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{attacker} hits {name} for {damage}.", "Attacker") > 0;
        },
        53, game);
    for (const auto &entry : fight.session->snapshot().log_entries)
    {
        if (entry.message.source == "{attacker} hits {name} for {damage}.")
        {
            return std::stoi(entry.message.arguments[2].value);
        }
    }
    return -1;
}

// A cleric of this level.
original::Combatant cleric(int level)
{
    auto c = creature(30, level);
    c.class_levels[static_cast<std::size_t>(original::ClassSlot::cleric)] = level;
    return c;
}

original::Combatant undead(int undead_level)
{
    auto c = creature(30, 0);
    c.undead_level = undead_level;
    c.morale = 0x80 + 50;
    return c;
}

// A caster of this class and level with these spells memorized.
original::Combatant caster(original::ClassSlot slot, int level, std::vector<int> spells)
{
    auto c = creature(30, level);
    c.class_levels[static_cast<std::size_t>(slot)] = level;
    c.spells = std::move(spells);
    return c;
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

std::optional<rules::Command> aim_at(const rules::CombatSession &session, std::string_view name)
{
    return offered(session, "aim", name);
}

std::optional<rules::Command> aim_at_cell(const rules::CombatSession &session, rules::Cell cell)
{
    return offered(session, "aim", {}, cell);
}

// The caster casts the spell at once at the creature or square, from its turn.
void cast_now(rules::CombatSession &session, std::string_view caster_name, int spell,
              const std::function<std::optional<rules::Command>()> &aim)
{
    until_turn_of(session, caster_name);
    check(session.submit(*cast_command(session, spell)), "The spell is cast");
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
    const auto chosen = aim();
    check(chosen.has_value(), "Its aim is offered");
    session.submit(*chosen);
}

// A spell with a casting time, its target chosen before it begins (#1251).
std::optional<rules::Command> planned_cast(const rules::CombatSession &session, int spell)
{
    const auto commands = session.legal_commands();
    const auto cast = std::ranges::find_if(commands,
                                           [spell](const rules::Command &command)
                                           {
                                               return command.verb == "cast_at" &&
                                                      command.item == static_cast<unsigned>(spell);
                                           });
    return cast == commands.end() ? std::nullopt : std::optional{*cast};
}

// The monsters fight and the party only waits, until the round or the fight is
// over or the condition holds.
void wait_out(rules::CombatSession &session, const std::function<bool()> &done)
{
    const auto round = session.snapshot().round;
    play_until(
        session,
        [&](const std::string &)
        {
            const auto state = session.snapshot();
            const auto acting =
                std::ranges::find(state.combatants, state.actor, &rules::CombatantView::id);
            return order(session, acting->side == rules::Side::opposition ? "quick" : "end");
        },
        [&]
        {
            return done() || session.snapshot().round != round;
        });
}

// A Mage whose turn it is, about to cast its Fireball at the Orc's square.
Fight fight_before_a_fireball(rules::Cell orc, std::uint64_t seed, bool with_wall)
{
    auto fight =
        arrange({{"Mage", rules::Side::party, {1, 2}, caster(ClassSlot::magic_user, 5, {47})},
                 {"Vanguard", rules::Side::party, with_wall ? rules::Cell{3, 3} : rules::Cell{1, 5},
                  creature(100)},
                 {"Orc", rules::Side::opposition, orc, creature(100)}},
                seed, {}, 100, GoldBoxGame::pool_of_radiance, false, false,
                [&](rules::Encounter &encounter)
                {
                    if (with_wall)
                    {
                        auto &field = encounter.battlefield;
                        for (int y = 0; y < field.height; ++y)
                        {
                            field.terrain[y * field.width + 4] = rules::Terrain::obstacle;
                        }
                    }
                });
    until_turn_of(*fight.session, "Mage");
    return fight;
}

void choose_the_fireballs_square(rules::CombatSession &session, rules::Cell square)
{
    check(session.submit(*planned_cast(session, fireball_spell)), "The target is chosen first");
    check(session.submit(*aim_at_cell(session, square)), "The Mage aims Fireball and begins it");
}

// The seed of a fight in which the Fireball goes off, or is lost to a blow.
std::uint64_t fireball_seed(rules::Cell orc, std::string_view outcome)
{
    for (std::uint64_t seed = 1; seed < 400; ++seed)
    {
        auto fight = fight_before_a_fireball(orc, seed);
        auto &session = *fight.session;
        const auto round = session.snapshot().round;
        choose_the_fireballs_square(session, orc);
        bool vanguard_waited = false;
        wait_out(session,
                 [&]
                 {
                     const bool over = logged(session, outcome) > 0;
                     vanguard_waited |= !over && actor_name(session) == "Vanguard";
                     return over;
                 });
        if (logged(session, outcome) == 1 && session.snapshot().round == round && vanguard_waited)
        {
            return seed;
        }
    }
    check(false, "Some fight ends so: " + std::string(outcome));
    return 0;
}

// A Cleric whose turn it is, about to cure the wounded Friend beside it.
Fight fight_before_a_cure(std::uint64_t seed)
{
    auto wounded = creature(100);
    wounded.hit_points = 40;
    auto fight = arrange(
        {{"Cleric", rules::Side::party, {1, 2}, caster(ClassSlot::cleric, 5, {cure_light_wounds})},
         {"Friend", rules::Side::party, {2, 2}, wounded},
         {"Rear Guard", rules::Side::party, {1, 5}, creature(100)},
         {"Orc", rules::Side::opposition, {7, 7}, creature(100, 0)}},
        seed);
    until_turn_of(*fight.session, "Cleric");
    return fight;
}

void begin_the_cure(rules::CombatSession &session)
{
    check(session.submit(*planned_cast(session, cure_light_wounds)) &&
              session.submit(order(session, "aim", "Friend")),
          "The Cleric begins Cure Light Wounds on its Friend");
}

// Leave a manual turn on each side of the Cleric's spell completion.
std::uint64_t cure_seed()
{
    for (std::uint64_t seed = 1; seed < 400; ++seed)
    {
        auto fight = fight_before_a_cure(seed);
        auto &session = *fight.session;
        const auto round = session.snapshot().round;
        begin_the_cure(session);
        const bool friend_first =
            actor_name(session) == "Friend" && logged(session, "{name} casts {spell}.") == 0;
        wait_out(session,
                 [&]
                 {
                     return logged(session, "{name} casts {spell}.") > 0;
                 });
        if (friend_first && actor_name(session) == "Rear Guard" &&
            logged(session, "{name} casts {spell}.") == 1 && session.snapshot().round == round)
        {
            return seed;
        }
    }
    check(false, "The Friend acts before the cure and the Rear Guard acts after it");
    return 0;
}

// Plays the fight, `striker` meleeing `target` at each of its turns and the
// others ending theirs, until the fight ends or `done` holds.
void strike_until(rules::CombatSession &session, std::string_view striker, std::string_view target,
                  const std::function<bool()> &done)
{
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == striker)
            {
                if (const auto melee = offered(session, "melee", target))
                {
                    return *melee;
                }
            }
            // A lover in a frenzy is offered only the computer's play.
            if (const auto quick = offered(session, "quick"); quick && !offered(session, "end"))
            {
                return *quick;
            }
            return order(session, "end");
        },
        done, 400);
}

std::optional<rules::Command> use_command(const rules::CombatSession &session, int ordinal,
                                          int spell)
{
    for (const auto &c : session.legal_commands())
    {
        if (c.verb == "use" && c.item == static_cast<unsigned>(ordinal * 256 + spell))
        {
            return c;
        }
    }
    return std::nullopt;
}

// Everyone plays by the original's AI (Quick) until the condition holds or
// the rounds run out.
void all_quick(rules::CombatSession &session, const std::function<bool()> &done, unsigned rounds)
{
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "quick");
        },
        [&]
        {
            return done() || session.snapshot().round > rounds;
        },
        2000);
}

// A creature an outlook reaches.
const rules::CreatureOutlook &outlook_for(const rules::AreaOutlook &outlook, rules::EntityId id)
{
    const auto found = std::ranges::find(outlook.creatures, id, &rules::CreatureOutlook::id);
    check(found != outlook.creatures.end(), "The outlook reaches " + std::to_string(id));
    return *found;
}

double expected_loss(const rules::CreatureOutlook &creature)
{
    double expected = 0;
    for (std::size_t lost = 0; lost < creature.loss.size(); ++lost)
    {
        expected += static_cast<double>(lost) * creature.loss[lost];
    }
    return expected;
}

bool near(double first, double second)
{
    return std::abs(first - second) < 1e-9;
}

rules::EntityId id_of(const rules::CombatSession &session, std::string_view name)
{
    return view_of(session.snapshot(), name).id;
}

// A monster of the AI with these effects.
original::Combatant special(std::vector<original::Effect> effects, int hit_points)
{
    auto c = creature(hit_points, 4);
    c.morale = 0x80 + 50;
    c.effects = std::move(effects);
    return c;
}

Fight arrange_secret(const std::vector<Placed> &placed, std::uint64_t seed)
{
    return arrange(placed, seed, {}, 100, secret_game);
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
        },
        400);
}

original::Combatant paladin(int level)
{
    auto c = creature(30, level);
    c.class_levels[static_cast<std::size_t>(original::ClassSlot::paladin)] = level;
    return c;
}

} // namespace combat_tests
