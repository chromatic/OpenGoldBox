// Original rules combat, Pool of Radiance's spells.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

// An Unlimited Adventures design's "no magic" fight: no one casts, its spells
// kept, and the bar lasts through a saved fight (rules::Encounter::no_magic).
void no_one_casts_in_a_no_magic_fight()
{
    using original::ClassSlot;
    const std::vector<Placed> placed{
        {"Cleric", rules::Side::party, {1, 3}, caster(ClassSlot::cleric, 3, {1})},
        {"Kobold", rules::Side::opposition, {3, 1}, creature(20, 0)}};
    auto fight = arrange(placed, 71, {}, 100, GoldBoxGame::unlimited_adventures, false, true);
    auto &session = *fight.session;
    until_turn_of(session, "Cleric");
    check(!cast_command(session, 1), "No one casts in a no-magic fight");
    auto restored = fight.module->restore(session.save());
    check(!cast_command(*restored, 1), "The bar lasts through a saved fight");
    auto open = arrange(placed, 71, {}, 100, GoldBoxGame::unlimited_adventures);
    until_turn_of(*open.session, "Cleric");
    check(cast_command(*open.session, 1).has_value(), "Another fight lets the cleric cast");
}

// Bless takes 3 off the caster's initiative and goes off later in the round,
// aimed then: the caster's side within 2 of the aim, but not one with an enemy
// next to it (magic.pas; combat.pas, CastSpellCombat).
void bless_waits_for_its_turn()
{
    using original::ClassSlot;
    auto fight = arrange({{"Cleric", rules::Side::party, {1, 3}, caster(ClassSlot::cleric, 3, {1})},
                          {"Ally", rules::Side::party, {1, 4}, creature(20)},
                          {"Engaged", rules::Side::party, {2, 2}, creature(20)},
                          {"Kobold", rules::Side::opposition, {3, 1}, creature(20, 0)}},
                         71);
    auto &session = *fight.session;
    until_turn_of(session, "Cleric");
    const auto round = session.snapshot().round;
    check(session.submit(*cast_command(session, 1)), "The cleric casts Bless");
    check(logged(session, "{name} begins casting {spell}.") == 1 && actor_name(session) != "Cleric",
          "It begins casting, and its turn passes");
    check(left_by_fight(session, "Cleric").spells == std::vector<int>{1},
          "A pending spell remains memorized until it resolves");
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return actor_name(session) == "Cleric";
        });
    check(session.snapshot().round == round && aim_at_cell(session, {1, 3}).has_value(),
          "Later in the round it aims Bless");
    check(!offered(session, "move") && !offered(session, "melee") && !offered(session, "end"),
          "Returning at the reduced initiative only allows spell targeting");
    check(left_by_fight(session, "Cleric").spells == std::vector<int>{1} &&
              logged(session, "{name} casts {spell}.") == 0 &&
              logged(session, "{name} loses a spell.") == 0,
          "The spell is still memorized when the unharmed caster begins aiming");
    check(session.submit(*aim_at_cell(session, {1, 3})), "The cleric finishes casting Bless");
    check(logged(session, "{name} casts {spell}.") == 1 &&
              (actor_name(session) != "Cleric" || session.snapshot().round != round),
          "The cast is logged and ends the caster's actions in that round");
    const auto blessed = [&](std::string_view name)
    {
        const auto numbers = left_by_fight(session, name);
        return std::any_of(numbers.effects.begin(), numbers.effects.end(),
                           [](const original::Effect &e)
                           {
                               return e.code == 1;
                           });
    };
    check(blessed("Cleric") && blessed("Ally") && !blessed("Engaged") && !blessed("Kobold"),
          "Its side is blessed, but not one beside an enemy, nor the enemy");
    check(left_by_fight(session, "Cleric").spells.empty(), "The memorized Bless is spent");
}

// A spell being cast is lost to damage before it goes off, and its memorized
// copy with it (cbtacts.pas, ProcessAttackResult).
void damage_loses_a_spell()
{
    using original::ClassSlot;
    int lost = 0;
    for (std::uint64_t seed = 1; seed <= 30 && lost == 0; ++seed)
    {
        auto fight = arrange(
            {{"Cleric", rules::Side::party, {1, 3}, caster(ClassSlot::cleric, 3, {2})},
             {"Ogre", rules::Side::opposition, {2, 3}, monster({2, 1, 1, 3}, {0, 0, 0, 0}, {})}},
            seed);
        auto &session = *fight.session;
        play_until(
            session,
            [&](const std::string &actor)
            {
                if (actor == "Cleric")
                {
                    if (const auto cast = cast_command(session, 2))
                    {
                        return *cast;
                    }
                    if (const auto aim = aim_at_cell(session, {2, 3}))
                    {
                        return *aim;
                    }
                }
                if (actor == "Ogre")
                {
                    if (const auto melee = offered(session, "melee", "Cleric"))
                    {
                        return *melee;
                    }
                }
                return order(session, "end");
            },
            [&]
            {
                return session.snapshot().round > 1;
            });
        if (logged(session, "{name} loses a spell.") > 0)
        {
            ++lost;
            check(left_by_fight(session, "Cleric").spells.empty() &&
                      logged(session, "{name} casts {spell}.") == 0,
                  "The lost Curse is gone from memory and never cast");
        }
    }
    check(lost > 0, "An ogre's blow between beginning and casting loses the spell");
}

// Pool rolls level / 2 missiles. The sequels add one before dividing.
void magic_missiles()
{
    using original::ClassSlot;
    for (const auto game : gold_box_games)
    {
        if (is_buck_rogers(game))
        {
            continue;
        }
        const bool pool = game == GoldBoxGame::pool_of_radiance;
        for (const int level : {1, 2, 3, 4, 5})
        {
            const int missiles = (level + (pool ? 0 : 1)) / 2;
            int highest = 0;
            for (int seed = 1; seed <= 16; ++seed)
            {
                auto fight = arrange({{"Mage",
                                       rules::Side::party,
                                       {1, 3},
                                       caster(ClassSlot::magic_user, level, {15})},
                                      {"Target", rules::Side::opposition, {5, 3}, victim(80)}},
                                     seed, {}, 100, game);
                auto &session = *fight.session;
                until_turn_of(session, "Mage");
                auto cast = cast_command(session, 15);
                check(cast && session.submit(*cast),
                      "Magic Missile is cast even with zero missiles");
                until_turn_of(session, "Mage");
                check(session.submit(*aim_at(session, "Target")), "The mage chooses a target");
                const auto state = session.snapshot();
                const int damage = 80 - view_of(state, "Target").hit_points;
                const auto mage =
                    original::Combatant::decode(view_of(state, "Mage").persistent.resources);
                check(mage && mage->spells.empty() && damage >= missiles * 2 &&
                          damage <= missiles * 5,
                      "A prepared spell is spent and each native missile deals 1d4+1");
                highest = std::max(highest, damage);
            }
            check(highest > (missiles - 1) * 5, "All the missiles at this level contribute damage");
        }
    }
    auto shielded = creature(50);
    shielded.effects = {{17, 5, 1, false}};
    auto fight =
        arrange({{"Mage", rules::Side::party, {1, 3}, caster(ClassSlot::magic_user, 2, {15})},
                 {"Shielded", rules::Side::opposition, {5, 3}, shielded}},
                73);
    auto &session = *fight.session;
    until_turn_of(session, "Mage");
    check(session.submit(*cast_command(session, 15)) &&
              session.submit(*aim_at(session, "Shielded")) &&
              view_of(session.snapshot(), "Shielded").hit_points == 50,
          "Shield stops Pool's missile");
}

// Curse's caster levels (charhlp.pas, GetCasterLevel): a ranger casts a
// magic-user's spell at its level less 8, and one with no caster's levels
// at level 6.
void curse_caster_levels()
{
    using original::ClassSlot;
    const auto missile = [](const original::Combatant &mage, std::uint64_t seed)
    {
        auto fight = arrange({{"Mage", rules::Side::party, {1, 3}, mage},
                              {"Target", rules::Side::opposition, {6, 3}, creature(50, 0)}},
                             seed, {}, 100, GoldBoxGame::curse_of_the_azure_bonds);
        auto &session = *fight.session;
        until_turn_of(session, "Mage");
        session.submit(*cast_command(session, 15));
        session.submit(*aim_at(session, "Target"));
        return 50 - view_of(session.snapshot(), "Target").hit_points;
    };
    int ranger_most = 0, unlevelled_least = 100;
    for (std::uint64_t seed = 301; seed < 311; ++seed)
    {
        ranger_most = std::max(ranger_most, missile(caster(ClassSlot::ranger, 12, {15}), seed));
        auto monster = creature(30, 4);
        monster.spells = {15};
        unlevelled_least = std::min(unlevelled_least, missile(monster, seed));
    }
    check(ranger_most >= 4 && ranger_most <= 10, "A ranger of level 12 throws two missiles");
    check(unlevelled_least >= 6, "One without a caster's levels throws three");
}

// Sleep: 4d4 levels' worth within 1 of the aim, the nearest first; anything
// of level 6 or more never sleeps (magic.pas, the sleep).
void sleep_takes_the_weak()
{
    using original::ClassSlot;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 1, {21})},
                 {"Kobold 1", rules::Side::opposition, {4, 3}, creature(5, 0)},
                 {"Kobold 2", rules::Side::opposition, {5, 3}, creature(5, 0)},
                 {"Ogre", rules::Side::opposition, {4, 4}, creature(50, 6)}},
                79);
    auto &session = *fight.session;
    until_turn_of(session, "Mage");
    session.submit(*cast_command(session, 21));
    session.submit(*aim_at_cell(session, {4, 3}));
    const auto state = session.snapshot();
    check(view_of(state, "Kobold 1").status == "helpless" &&
              view_of(state, "Kobold 2").status == "helpless",
          "The kobolds fall asleep");
    check(view_of(state, "Ogre").status.empty(), "A level-6 ogre does not");
}

// SpellSleep / spell_sleep process the ordered list once, before resistance.
void sleep_follows_the_native_budget_and_target_order()
{
    for (const auto game : gold_box_games)
    {
        if (is_buck_rogers(game))
        {
            continue;
        }
        for (const bool two_fours : {false, true})
        {
            std::set<int> covered;
            for (unsigned seed = 1; seed <= 100 && covered.size() < 4; ++seed)
            {
                auto first = creature(50, two_fours ? 4 : 5);
                first.race = 0;
                auto nonmonster = creature(50, 5);
                nonmonster.race = 7;
                auto animated = creature(50, 4);
                animated.effects.push_back({32, 255, 1, false});
                auto asleep = creature(50, 4);
                asleep.effects.push_back({53, 255, 1, false});
                auto fight =
                    arrange({{"Mage",
                              rules::Side::party,
                              {0, 3},
                              caster(original::ClassSlot::magic_user, 5, {21})},
                             {"West", rules::Side::opposition, {3, 3}, creature(50, 1)},
                             {"North", rules::Side::party, {4, 2}, creature(50, two_fours ? 4 : 1)},
                             {"Center", rules::Side::opposition, {4, 3}, first},
                             {"Humanoid", rules::Side::opposition, {4, 4}, nonmonster},
                             {"Animated", rules::Side::opposition, {5, 2}, animated},
                             {"Already asleep", rules::Side::opposition, {5, 4}, asleep},
                             {"Outside", rules::Side::opposition, {6, 3}, creature(50, 1)}},
                            seed, {}, 100, game);
                auto &session = *fight.session;
                until_turn_of(session, "Mage");
                check(session.submit(*cast_command(session, 21)), "The mage starts Sleep");
                const auto aim = aim_at_cell(session, {4, 3});
                check(aim.has_value(), "Sleep can be aimed at a square");
                auto restored = fight.module->restore(session.save());
                std::vector<RolledDie> rolls;
                {
                    DiceTally tally(rolls);
                    check(session.submit(*aim), "The aimed Sleep resolves");
                }
                check(restored->submit(*aim) && restored->save() == session.save(),
                      "A restored Sleep spends the same budget and resumes with the same dice");
                check(rolls.size() >= 4, "Sleep rolls four dice");
                int pool = 0;
                for (unsigned i = 0; i < 4; ++i)
                {
                    check(rolls[i].sides == 4, "The Sleep budget is 4d4");
                    pool += rolls[i].result;
                }
                if (pool >= 9 && pool <= 12)
                {
                    covered.insert(pool);
                }
                const auto state = session.snapshot();
                const auto slept = [&](std::string_view name)
                {
                    return view_of(state, name).status == "helpless";
                };
                int left = pool;
                const auto takes = [&](int cost)
                {
                    if (left < cost)
                    {
                        return false;
                    }
                    left -= cost;
                    return true;
                };
                check(slept("Center") == takes(two_fours ? 6 : 10),
                      "Nearest 4-HD or monster 5-HD takes its native cost");
                check(slept("North") == takes(two_fours ? 6 : 1), "North ally wins the facing tie");
                check(slept("West") == takes(1),
                      "West follows north even when earlier in the roster");
                check(!slept("Humanoid") && !slept("Outside") && slept("Already asleep") &&
                          !slept("Animated"),
                      "5-HD nonmonsters, out-of-range and animated targets stay unaffected");
            }
            check(covered.size() == 4,
                  "Sleep exercises budgets nine through twelve in every title");
        }
    }
}

// Charm Person takes a creature over unless it saves (magic.pas, the charm).
void charm_person_turns_a_foe()
{
    using original::ClassSlot;
    auto foe = victim(20);
    foe.creature_type = 0;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 1, {10})},
                 {"Bandit", rules::Side::opposition, {4, 3}, foe}},
                83);
    auto &session = *fight.session;
    until_turn_of(session, "Mage");
    session.submit(*cast_command(session, 10));
    session.submit(*aim_at(session, "Bandit"));
    check(view_of(session.snapshot(), "Bandit").side == rules::Side::party,
          "The charmed bandit fights for the party");
}

// Cure Light Wounds reaches a downed member next to the cleric and heals it,
// though it stays down in the fight (magic.pas, the cure).
void cure_light_wounds_stops_bleeding()
{
    using original::ClassSlot;
    auto downed = creature(10);
    downed.hit_points = 0;
    auto fight = arrange({{"Cleric", rules::Side::party, {1, 3}, caster(ClassSlot::cleric, 1, {3})},
                          {"Wounded", rules::Side::party, {2, 3}, downed},
                          {"Kobold", rules::Side::opposition, {7, 7}, creature(5, 0)}},
                         89);
    auto &session = *fight.session;
    until_turn_of(session, "Cleric");
    session.submit(*cast_command(session, 3));
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return actor_name(session) == "Cleric";
        });
    check(aim_at(session, "Wounded").has_value(), "Within a touch, the wounded can be healed");
    const auto checkpoint = session.save();
    const auto restored = fight.module->restore(checkpoint);
    check(restored->save() == checkpoint && aim_at(*restored, "Wounded").has_value(),
          "A fight saved while aiming goes on aiming");
    session.submit(*aim_at(session, "Wounded"));
    const auto &healed = view_of(session.snapshot(), "Wounded");
    check(logged(session, "{name} is healed.") == 1 && healed.status == "unconscious",
          "The cure lands, and the healed member stays down");
}

// The kinds of foe the races know, from a monster's record name (gdconsts.pas).
void races_know_their_foes()
{
    auto orc = kobold_record();
    orc.name = "ORC";
    orc.type = 1;
    orc.icon_size_raw = 1;
    auto giant = orc;
    giant.name = "HILL GIANT";
    giant.icon_size_raw = 2;
    check(original::combatant_from_record(orc).kin == original::kin::dwarf_foe &&
              original::combatant_from_record(giant).kin == original::kin::giant,
          "An orc is a dwarf's foe, a hill giant a giant");

    // A giant hitting on 11 or better strikes a gnome, 4 harder to hit, less often.
    const auto hits_on = [](int race)
    {
        auto target = creature(10000);
        target.race = race;
        if (race == 3)
        {
            target.effects = {{47, 0, 255, false}};
        }
        auto ogre = creature(10000, 6);
        ogre.thac0 = 21;
        ogre.kin = original::kin::giant;
        auto fight = arrange({{"Target", rules::Side::party, {3, 3}, target},
                              {"Ogre", rules::Side::opposition, {4, 3}, ogre}},
                             97);
        auto &session = *fight.session;
        play_until(
            session,
            [&](const std::string &actor)
            {
                if (actor == "Ogre")
                {
                    return order(session, "melee", "Target");
                }
                return order(session, "end");
            },
            [&]
            {
                return session.snapshot().round > 200;
            },
            1000);
        return logged(session, "{attacker} hits {name} for {damage}.", "Ogre");
    };
    const int human = hits_on(7), gnome = hits_on(3);
    check(gnome + 25 < human, "A giant hits a gnome far less often than a human");
}

void friends_stays_prepared_in_combat()
{
    for (const auto game : gold_box_games)
    {
        if (is_buck_rogers(game))
        {
            continue;
        }
        auto fight = arrange({{"Mage",
                               rules::Side::party,
                               {0, 3},
                               caster(original::ClassSlot::magic_user, 5, {14, 15})},
                              {"Foe", rules::Side::opposition, {5, 3}, victim(100)}},
                             347, {}, 100, game);
        auto &session = *fight.session;
        until_turn_of(session, "Mage");
        const auto before = session.save();
        auto direct = cast_command(session, 15).value();
        direct.item = 14;
        check(!cast_command(session, 14) && !session.submit(direct) && before == session.save(),
              "Friends is refused without spending the prepared spell or changing the encounter");
    }
}

void mishakals_priests_roll_another_healing_die()
{
    using original::ClassSlot;
    for (const auto game : {GoldBoxGame::champions_of_krynn, GoldBoxGame::death_knights_of_krynn,
                            GoldBoxGame::dark_queen_of_krynn})
    {
        original::Content content;
        content.game = game;
        const auto module = original::rules_module(content);
        const auto creation = original::character_rules(original::default_aging, game);
        RandomState random{498};
        rules::CharacterDraft draft;
        draft.name = "Priest";
        draft.race = "krynn_human";
        draft.gender = "male";
        draft.character_class = "cleric";
        draft.background = "mishakal";
        draft.alignment = "lawful_good";
        creation->roll_in_place(draft, random);
        const auto baseline = creation->evaluate(draft, rules::NameRequirement::required);
        for (const int deity : {1, 4})
        {
            for (const int number : {3, 158, 171})
            {
                auto priest = baseline;
                priest.original->deity = deity;
                priest.hit_points = 100;
                priest.prepared_spells = {original::spell_id(number)};
                auto patient = priest;
                patient.original->deity = deity == 1 ? 4 : 1;
                const bool inert = number == 171 && game == GoldBoxGame::champions_of_krynn;
                const int dice = inert ? 0
                                       : (number == 3     ? 1
                                          : number == 158 ? 2
                                                          : 3) +
                                             (deity == 4);
                const int bonus = inert || number == 3 ? 0 : number == 158 ? 1 : 3;
                const auto verify = [&](std::vector<RolledDie> rolls, int hp, int initial)
                {
                    std::erase_if(rolls,
                                  [](const RolledDie &r)
                                  {
                                      return r.sides != 8;
                                  });
                    int healed = bonus;
                    for (const auto &roll : rolls)
                    {
                        healed += roll.result;
                    }
                    check(rolls.size() == static_cast<std::size_t>(dice) &&
                              hp == std::min(100, initial + healed),
                          "Cure rolls the native dice for the caster's deity and caps actual HP");
                };
                for (const bool self : {false, true})
                {
                    rules::VitalState own{self ? 99 : 100}, other{2};
                    std::vector<RolledDie> rolls;
                    {
                        DiceTally tally(rolls);
                        module->use_camp_action(priest, own, self ? priest : patient,
                                                self ? own : other,
                                                "cast:" + original::spell_id(number), random);
                    }
                    verify(rolls, self ? own.hit_points : other.hit_points, self ? 99 : 2);
                }

                auto caster_numbers = caster(ClassSlot::cleric, 12, {number});
                const auto injured = creature(100);
                auto fight = arrange({{"Priest", rules::Side::party, {1, 3}, caster_numbers},
                                      {"Wounded", rules::Side::party, {2, 3}, injured},
                                      {"Foe", rules::Side::opposition, {7, 7}, creature(90)}},
                                     498, {}, 100, game, false, false,
                                     [&](rules::Encounter &encounter)
                                     {
                                         encounter.participants[0].character_record =
                                             module->character_profile(priest, {}).record;
                                         auto wounded = injured;
                                         wounded.hit_points = 2;
                                         encounter.participants[1].character_profile =
                                             wounded.encode();
                                         encounter.participants[1].character_record =
                                             module->character_profile(patient, {}).record;
                                     });
                auto &session = *fight.session;
                until_turn_of(session, "Priest");
                const auto command = cast_command(session, number);
                check(command && session.submit(*command),
                      "A prepared cleric selects the cure in battle");
                play_until(
                    session,
                    [&](const std::string &)
                    {
                        return order(session, "end");
                    },
                    [&]
                    {
                        return actor_name(session) == "Priest";
                    });
                auto restored = fight.module->restore(session.save());
                auto target = aim_at(*restored, "Wounded");
                check(target.has_value(), "The fight keeps the intended cure across a save");
                std::vector<RolledDie> rolls;
                {
                    DiceTally tally(rolls);
                    check(restored->submit(*target), "The adjacent patient receives the spell");
                }
                verify(rolls, view_of(restored->snapshot(), "Wounded").hit_points, 2);
            }
        }
        if (game != GoldBoxGame::dark_queen_of_krynn)
        {
            por::CharacterRecord changed;
            changed.game = game;
            changed.deity = 4;
            changed.levels_before_class_change.fighter = 2;
            const auto recovered =
                original::decode_fight_record(original::encode_fight_record(changed));
            check(recovered && recovered->deity == 4 &&
                      recovered->levels_before_class_change.fighter == 2,
                  "The caster's god and earlier levels both survive the combat record");
        }
        auto recipient = baseline;
        recipient.hit_points = 100;
        rules::VitalState treated{1};
        std::vector<RolledDie> rolls;
        {
            DiceTally tally(rolls);
            module->temple_service(treated, recipient, rules::TempleService::cure_critical_wounds,
                                   random);
        }
        check(rolls.size() == 3 && std::ranges::all_of(rolls,
                                                       [](const RolledDie &r)
                                                       {
                                                           return r.sides == 8;
                                                       }),
              "A temple still sells its ordinary critical cure to a priest of Mishakal");
    }
}

// Treasures' Charm Person frees a creature charmed already, with no save
// (its SpellCharmPerson). It takes a monster its flags call a person, of
// whatever type; a guard keeps the fight going.
void treasures_charm_person_frees_the_charmed()
{
    using original::ClassSlot;
    auto foe = victim(20);
    foe.creature_type = 5;
    foe.traits = original::trait::person;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 1, {10, 10})},
                 {"Bandit", rules::Side::opposition, {4, 3}, foe},
                 {"Guard", rules::Side::opposition, {7, 6}, victim(20)}},
                83, {}, 100, GoldBoxGame::treasures_of_the_savage_frontier);
    auto &session = *fight.session;
    const auto cast_at_bandit = [&]
    {
        until_turn_of(session, "Mage");
        check(session.submit(*cast_command(session, 10)), "Charm Person is cast");
        check(session.submit(*aim_at(session, "Bandit")), "It is aimed at the bandit");
    };
    cast_at_bandit();
    check(view_of(session.snapshot(), "Bandit").side == rules::Side::party,
          "The bandit is charmed");
    cast_at_bandit();
    check(view_of(session.snapshot(), "Bandit").side == rules::Side::opposition &&
              logged(session, "{name} is uncharmed.") == 1,
          "A second Charm Person frees it");
}

// Treasures' Hold Person holds any character, whatever its size, and never
// a monster, though its flags call it a person (its ApplyEffectToTargets).
void treasures_hold_person_holds_characters_only()
{
    using original::ClassSlot;
    auto tall = victim(20);
    tall.race = 7;
    tall.large = true;
    auto brute = victim(20);
    brute.traits = original::trait::person;
    auto fight =
        arrange({{"Cleric", rules::Side::party, {0, 3}, caster(ClassSlot::cleric, 3, {23, 23})},
                 {"Fighter", rules::Side::opposition, {4, 3}, tall},
                 {"Brute", rules::Side::opposition, {4, 5}, brute}},
                101, {}, 100, GoldBoxGame::treasures_of_the_savage_frontier);
    auto &session = *fight.session;
    for (const auto *target : {"Fighter", "Brute"})
    {
        cast_now(session, "Cleric", 23,
                 [&]
                 {
                     return aim_at(session, target);
                 });
        session.submit(order(session, "aim_done"));
    }
    check(view_of(session.snapshot(), "Fighter").status == "helpless",
          "Treasures' Hold Person holds a tall character");
    check(view_of(session.snapshot(), "Brute").status.empty(), "It does not hold a monster");
}

// Treasures' scripts hold creatures back (its LOAD MONSTER, cell 44h): one
// joins the fight as its round ends, where it would have stood or beside it
// (its JoinDelayedCombatants).
void treasures_creatures_join_late()
{
    auto fight = arrange({{"Guard", rules::Side::party, {0, 0}, victim(50)},
                          {"Early", rules::Side::opposition, {7, 7}, victim(50)},
                          {"Late", rules::Side::opposition, {6, 7}, victim(50)},
                          {"Blocker", rules::Side::opposition, {6, 6}, victim(50)}},
                         61, {}, 100, GoldBoxGame::treasures_of_the_savage_frontier, false, false,
                         [](rules::Encounter &encounter)
                         {
                             encounter.participants[2].arrival_round = 1;
                         });
    auto &session = *fight.session;
    check(view_of(session.snapshot(), "Late").fled, "The late one is not there at first");
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round > 1;
        });
    const auto late = view_of(session.snapshot(), "Late");
    check(!late.fled && late.cell.x == 6 && late.cell.y == 7 &&
              logged(session, "{name} joins the battle.") == 1,
          "It joins the fight as the first round ends, where it would have stood");
}

// Treasures' own spell table: Charm Person lasts an hour and an hour a level
// and its AI weighs it 5 (its gdconsts.pas).
void treasures_spell_table()
{
    const auto *charm = original::spell(10, GoldBoxGame::treasures_of_the_savage_frontier);
    check(charm->minutes_fixed == 60 && charm->minutes_per_level == 60 && charm->ai_priority == 5,
          "Treasures' Charm Person lasts as its table says");
    check(original::spell(10, GoldBoxGame::pool_of_radiance)->minutes_fixed == 0,
          "Pool of Radiance's keeps its own");
}

// The target comes from a human PC's sheet, including its combat dimensions.
void a_human_fights_at_man_size()
{
    auto sheet = fighter(12, 40);
    sheet.original->race = static_cast<int>(original::Race::human);
    const auto profile = original::rules_module()->character_profile(sheet, {});
    auto human = original::Combatant::decode(profile.data).value();
    auto attacker = monster({2, 1, 1, 2}, {0, 0, 0, 0}, {});
    attacker.large_attack = original::AttackForm{2, 1, 1, 8};
    auto ogre = victim(50);
    ogre.large = true;
    check(first_hit(attacker, human) == 3 && first_hit(attacker, ogre) == 9,
          "A human PC takes the monster's man-sized damage, an ogre its large damage");

    human.saving_throws = {21, 21, 21, 21, 21};
    auto fight = arrange(
        {{"Cleric", rules::Side::party, {0, 3}, caster(original::ClassSlot::cleric, 3, {23})},
         {"Human", rules::Side::opposition, {4, 3}, human},
         {"Ogre", rules::Side::opposition, {4, 5}, ogre}},
        101);
    auto &session = *fight.session;
    cast_now(session, "Cleric", 23,
             [&]
             {
                 return aim_at(session, "Human");
             });
    session.submit(order(session, "aim_done"));
    check(view_of(session.snapshot(), "Human").status == "helpless",
          "A human PC who fails the save is held by Hold Person");
}

// Hold Person holds a man but not a large creature (magic.pas, the hold).
void hold_person_holds()
{
    using original::ClassSlot;
    auto ogre = victim(50);
    ogre.large = true;
    auto fight =
        arrange({{"Cleric", rules::Side::party, {0, 3}, caster(ClassSlot::cleric, 3, {23, 23})},
                 {"Bandit", rules::Side::opposition, {4, 3}, victim(20)},
                 {"Ogre", rules::Side::opposition, {4, 5}, ogre}},
                101);
    auto &session = *fight.session;
    cast_now(session, "Cleric", 23,
             [&]
             {
                 return aim_at(session, "Bandit");
             });
    // Two more picks are offered; the cleric stops at one.
    session.submit(order(session, "aim_done"));
    check(view_of(session.snapshot(), "Bandit").status == "helpless", "The bandit is held");
    cast_now(session, "Cleric", 23,
             [&]
             {
                 return aim_at(session, "Ogre");
             });
    session.submit(order(session, "aim_done"));
    check(view_of(session.snapshot(), "Ogre").status.empty(), "The ogre is not");
}

// Fireball: one roll of the caster's level in d6 for all within 3 of the aim,
// the caster's own side too (magic.pas, the fireball).
void fireball_burns_all_around()
{
    using original::ClassSlot;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {47})},
                 {"Friend", rules::Side::party, {5, 4}, victim(100)},
                 {"Foe", rules::Side::opposition, {6, 5}, victim(100)}},
                103);
    auto &session = *fight.session;
    cast_now(session, "Mage", 47,
             [&]
             {
                 const rules::Cell center{6, 5};
                 const auto aim = aim_at_cell(session, center);
                 check(aim.has_value(), "Fireball offers its center square");
                 const auto before = session.save();
                 const auto preview = session.preview_area(*aim, center);
                 check(preview && std::ranges::find(*preview, center) != preview->end() &&
                           std::ranges::find(*preview, rules::Cell{5, 4}) != preview->end() &&
                           std::ranges::find(*preview, rules::Cell{0, 0}) == preview->end(),
                       "The fireball preview includes both victims and excludes the distant mage");
                 auto stale = *aim;
                 --stale.revision;
                 check(!session.preview_area(stale, center) &&
                           !session.preview_area(*aim, {0, 0}) && session.save() == before,
                       "Invalid area requests have no preview and previewing preserves combat");
                 return aim;
             });
    const auto state = session.snapshot();
    const int friend_lost = 100 - view_of(state, "Friend").hit_points;
    const int foe_lost = 100 - view_of(state, "Foe").hit_points;
    check(friend_lost >= 5 && friend_lost <= 30 && friend_lost == foe_lost,
          "Friend and foe take the same 5d6, neither saving but on a 20");
}

void mage_returns_to_finish_its_spell()
{
    using original::ClassSlot;
    constexpr auto spell_number = 47;
    const std::vector<Placed> formation{
        {"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {spell_number})},
        {"Vanguard", rules::Side::party, {5, 4}, victim(100)},
        {"Second", rules::Side::party, {1, 0}, victim(100)},
        {"Third", rules::Side::party, {1, 1}, victim(100)},
        {"Orc", rules::Side::opposition, {6, 4}, creature(100, 5)}};
    auto fight = arrange(formation, 16);
    auto &session = *fight.session;
    check(actor_name(session) == "Mage", "The Mage begins the round");
    const auto round = session.snapshot().round;
    const auto cast = cast_command(session, spell_number);
    check(cast && session.submit(*cast), "The Mage begins Fireball");
    unsigned allies = 0;
    bool orc_attacked = false;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Orc")
            {
                const auto attack = offered(session, "melee", "Vanguard");
                if (attack)
                {
                    orc_attacked = true;
                    return *attack;
                }
            }
            else
            {
                ++allies;
            }
            return order(session, "end");
        },
        [&]
        {
            return actor_name(session) == "Mage" || session.snapshot().round != round;
        });
    check(orc_attacked && allies > 0 && allies < 3 && session.snapshot().round == round,
          "The Orc and some of the Mage's allies act during the casting delay");
    check(actor_name(session) == "Mage" && view_of(session.snapshot(), "Mage").hit_points == 30,
          "The unharmed Mage returns at its casting initiative before the party finishes");
    const auto aim = aim_at_cell(session, {6, 4});
    check(aim && !offered(session, "move") && !offered(session, "end"),
          "The pending Fireball only permits targeting");
    auto movement = *aim;
    movement.verb = "move";
    movement.item = 0;
    movement.destination = {0, 1};
    check(!session.submit(movement), "An explicit move command is rejected while aiming");
    check(left_by_fight(session, "Mage").spells == std::vector<int>{spell_number} &&
              logged(session, "{name} casts {spell}.") == 0 &&
              logged(session, "{name} loses a spell.") == 0,
          "An attack on an ally does not spend or interrupt Fireball");
    check(session.submit(*aim) && logged(session, "{name} casts {spell}.") == 1 &&
              left_by_fight(session, "Mage").spells.empty() && actor_name(session) != "Mage",
          "Only completing the cast spends the memorized Fireball and ends its turn");
}

// Its target chosen as it begins, a delayed spell goes off by itself when its
// caster's initiative comes up again: no second turn and no second choice.
void a_chosen_target_waits_for_the_spell()
{
    constexpr std::string_view casts = "{name} casts {spell}.";
    auto fight = fight_before_a_fireball(distant_orc, fireball_seed(distant_orc, casts));
    auto &session = *fight.session;
    const auto turn = session.snapshot();
    check(session.submit(*planned_cast(session, fireball_spell)) && aim_at_cell(session, {6, 2}) &&
              !offered(session, "guard") && !offered(session, "delay") && !offered(session, "end"),
          "Before it begins, only its target is asked for");
    check(fight.module->restore(session.save())->save() == session.save(),
          "A fight saves while the target is being chosen");
    check(session.submit(order(session, "cast_cancel")) && offered(session, "guard") &&
              session.snapshot().actor == turn.actor &&
              left_by_fight(session, "Mage").spells == std::vector{fireball_spell},
          "Not casting gives the turn back, nothing spent");

    choose_the_fireballs_square(session, distant_orc);
    check(actor_name(session) != "Mage" && logged(session, casts) == 0 &&
              logged(session, "{name} begins casting {spell}.") == 1 &&
              view_of(session.snapshot(), "Orc").hit_points == 100,
          "The Mage begins casting and others act");
    const auto restored = fight.module->restore(session.save());
    for (auto *played : {&session, restored.get()})
    {
        bool mage_asked = false;
        bool cued = false;
        wait_out(*played,
                 [&]
                 {
                     mage_asked |= actor_name(*played) == "Mage";
                     const auto cues = played->spell_cues();
                     cued |= cues.size() == 1 && cues[0].spell == "Fireball" &&
                             cues[0].caster == view_of(played->snapshot(), "Mage").id &&
                             cues[0].aim == distant_orc && !cues[0].area.empty();
                     return logged(*played, casts) > 0;
                 });
        check(!mage_asked && cued && logged(*played, casts) == 1 &&
                  view_of(played->snapshot(), "Orc").hit_points < 100 &&
                  left_by_fight(*played, "Mage").spells.empty() &&
                  played->snapshot().round == turn.round,
              "Fireball goes off once in the same round, asking nothing more");
        wait_out(*played,
                 [&]
                 {
                     mage_asked |= actor_name(*played) == "Mage";
                     return false;
                 });
        check(!mage_asked || played->snapshot().round != turn.round,
              "The Mage has no other turn that round");
    }
    check(restored->save() == session.save(), "A saved fight keeps the chosen target");
}

void a_due_spell_can_end_the_battle()
{
    auto mage = caster(ClassSlot::magic_user, 5, {fireball_spell});
    mage.initiative_bonus = 20;
    auto fight = arrange({{"Mage", rules::Side::party, {1, 2}, mage},
                          {"Follower", rules::Side::party, {1, 5}, creature(30)},
                          {"Orc", rules::Side::opposition, distant_orc, creature(1)}},
                         4);
    auto &session = *fight.session;
    session.offer_continue_immediately(true);
    check(actor_name(session) == "Mage", "The Mage begins before the Follower");
    const auto round = session.snapshot().round;
    choose_the_fireballs_square(session, distant_orc);
    const auto won = session.snapshot();
    check(logged(session, "{name} casts {spell}.") == 1 && !session.spell_cues().empty(),
          "The delayed spell resolves as initiative advances");
    check(won.outcome == rules::Outcome::victory && won.battle_may_continue && won.actor == 0 &&
              won.round == round,
          "A due spell dropping the last enemy settles combat before the Follower's turn");
}

void a_blow_still_loses_a_spell_with_a_chosen_target()
{
    constexpr std::string_view loses = "{name} loses a spell.";
    auto fight =
        fight_before_a_fireball(orc_beside_the_mage, fireball_seed(orc_beside_the_mage, loses));
    auto &session = *fight.session;
    choose_the_fireballs_square(session, orc_beside_the_mage);
    wait_out(session,
             []
             {
                 return false;
             });
    check(logged(session, loses) == 1 && logged(session, "{name} casts {spell}.") == 0 &&
              left_by_fight(session, "Mage").spells.empty() &&
              view_of(session.snapshot(), "Orc").hit_points == 100,
          "A blow before its initiative loses the spell and its memorized copy");
}

// A chosen target that has gone out of reach is asked for again as the spell
// goes off, as the original asks for every one.
void a_target_out_of_reach_is_chosen_again()
{
    auto fight = fight_before_a_cure(cure_seed());
    auto &played = *fight.session;
    begin_the_cure(played);
    check(played.submit(order(played, "move", {}, rules::Cell{4, 2})) &&
              played.submit(order(played, "end")),
          "The Friend walks out of the Cleric's reach");
    wait_out(played,
             [&]
             {
                 return actor_name(played) == "Cleric";
             });
    check(actor_name(played) == "Cleric" && offered(played, "aim", "Cleric") &&
              !offered(played, "aim", "Friend") && offered(played, "abort") &&
              !offered(played, "guard") && !offered(played, "end"),
          "The cure asks for another target and offers no ordinary turn");
    check(played.submit(order(played, "aim", "Cleric")) &&
              logged(played, "{name} casts {spell}.") == 1,
          "It goes off at the new one");
}

void a_target_can_be_left_for_later()
{
    auto fight =
        fight_before_a_fireball(distant_orc, fireball_seed(distant_orc, "{name} casts {spell}."));
    auto &session = *fight.session;
    check(session.submit(*planned_cast(session, fireball_spell)) &&
              session.submit(order(session, "cast_later")),
          "The Mage begins Fireball without a target");
    wait_out(session,
             [&]
             {
                 return actor_name(session) == "Mage";
             });
    check(aim_at_cell(session, distant_orc) && offered(session, "abort"),
          "It is aimed as it goes off, as in the original");
    constexpr int magic_missile = 15;
    auto instant = arrange(
        {{"Mage", rules::Side::party, {1, 1}, caster(ClassSlot::magic_user, 5, {magic_missile})},
         {"Orc", rules::Side::opposition, {5, 1}, creature(100)}},
        3);
    until_turn_of(*instant.session, "Mage");
    check(cast_command(*instant.session, magic_missile) &&
              !planned_cast(*instant.session, magic_missile),
          "An instant spell already goes off as its target is chosen");
}

void original_cast_completion_with_no_target_input()
{
    using original::ClassSlot;
    constexpr int shield = 19, magic_missile = 15;
    for (const bool no_target : {false, true})
    {
        const int spell = no_target ? magic_missile : shield;
        auto mage = caster(ClassSlot::magic_user, 5, {spell});
        mage.initiative_bonus = 20;
        auto orc = creature(100);
        if (no_target)
        {
            mage.effects.push_back({25, 10, 0, false});
            orc.effects.push_back({25, 10, 0, false});
        }
        auto fight = arrange({{"Mage", rules::Side::party, {1, 1}, mage},
                              {"Orc", rules::Side::opposition, {5, 1}, orc}},
                             3);
        auto &session = *fight.session;
        check(original::spell(spell, GoldBoxGame::pool_of_radiance)->casting_time / 3 == 0,
              "The original table marks Shield and Magic Missile as instant");
        const auto command = cast_command(session, spell);
        check(command && session.submit(*command) && actor_name(session) != "Mage",
              "An instant self-cast or an impossible cast ends the caster's turn");
        check(logged(session, no_target ? "{name} loses a spell." : "{name} casts {spell}.") == 1 &&
                  left_by_fight(session, "Mage").spells.empty(),
              "The spell resolves or aborts exactly once, spending its memorized copy");
    }
}

// Gateway's underwater fight, the squid tank's (its cell 4CF7h): no one
// shoots, the monsters' archers no more than the party's (charhlp.pas,
// FindDamagingRangedWeapon), and a Fireball does nothing (magic.pas,
// SpellFireball). The move is not slowed, as Dark Queen's is.
void gateway_water_stops_missiles_and_fireballs()
{
    using original::ClassSlot;
    constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
    const auto submerged = [](bool wet)
    {
        return [wet](rules::Encounter &encounter)
        {
            encounter.underwater = wet;
        };
    };
    // The monsters' archer stands where it is.
    auto bowman = archer(10);
    bowman.movement = 0;
    std::vector<int> archer_feet;
    for (const bool wet : {false, true})
    {
        auto fight = arrange({{"Archer", rules::Side::party, {0, 3}, archer(10)},
                              {"Bowman", rules::Side::opposition, {5, 3}, bowman}},
                             21, {}, 100, gateway, false, false, submerged(wet));
        auto &session = *fight.session;
        until_turn_of(session, "Archer");
        check(offered(session, "ranged", "Bowman").has_value() == !wet,
              wet ? "Under water the party cannot shoot" : "On dry land the party shoots");
        archer_feet.push_back(view_of(session.snapshot(), "Archer").movement_feet);
        until_turn_of(session, "Bowman");
        check(offered(session, "ranged", "Archer").has_value() == !wet,
              wet ? "Under water the monsters' archer cannot shoot either"
                  : "On dry land the monsters' archer shoots");
    }
    check(archer_feet.size() == 2 && archer_feet[0] > 0 && archer_feet[0] == archer_feet[1],
          "The water does not slow anyone");
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {47})},
                 {"Foe", rules::Side::opposition, {6, 5}, victim(100)}},
                103, {}, 100, gateway, false, false, submerged(true));
    auto &session = *fight.session;
    cast_now(session, "Mage", 47,
             [&]
             {
                 return aim_at_cell(session, {6, 5});
             });
    check(view_of(session.snapshot(), "Foe").hit_points == 100 &&
              logged(session, "Nothing happens.") == 1,
          "Under water the Fireball does nothing");
}

// Haste doubles a creature's attacks (effhndlr.pas, EffHasted).
void haste_doubles_attacks()
{
    using original::ClassSlot;
    auto fighter = creature(50);
    fighter.thac0 = -20;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {48})},
                 {"Fighter", rules::Side::party, {3, 3}, fighter},
                 {"Ogre", rules::Side::opposition, {4, 3}, creature(1000, 0)}},
                107);
    auto &session = *fight.session;
    cast_now(session, "Mage", 48,
             [&]
             {
                 return aim_at_cell(session, {2, 2});
             });
    const auto round = session.snapshot().round;
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round > round && actor_name(session) == "Fighter";
        });
    const int before = logged(session, "{attacker} hits {name} for {damage}.", "Fighter");
    session.submit(order(session, "melee", "Ogre"));
    check(logged(session, "{attacker} hits {name} for {damage}.", "Fighter") - before == 2,
          "Hasted, the fighter strikes twice a round");
}

void original_effect_strengths()
{
    for (const auto game : gold_box_games)
    {
        if (is_buck_rogers(game))
        {
            continue;
        }
        const bool pool = game == GoldBoxGame::pool_of_radiance;
        const bool five = vga_engine(game) || game == GoldBoxGame::unlimited_adventures;
        const int unit = pool ? 1 : five ? 32 : 16;
        const int packed = pool ? 4 : 4 * unit + 8;
        auto target = victim(200);
        target.effects = {{28, 20, packed, false}};
        auto fight = attack_until(
            monster({2, 1, 1, 0}, {0, 0, 0, 0}, {}), target,
            [](const rules::CombatSession &session)
            {
                return logged(session, "{name} loses an image.") > 0;
            },
            47, game);
        auto restored = fight.module->restore(fight.session->save());
        const auto remaining = left_by_fight(*restored, "Victim").effects;
        auto images = std::ranges::find(remaining, 28, &original::Effect::code);
        check(images != remaining.end() && images->strength == packed - unit,
              "A native image is spent without losing the remaining images or level");
        if (game != GoldBoxGame::dark_queen_of_krynn)
        {
            check(original::mirror_image_unit(game, 4) == 1,
                  "Existing raw-count saves remain usable");
        }
        auto mage = caster(original::ClassSlot::magic_user, 8, {32});
        auto cast = arrange({{"Mage", rules::Side::party, {0, 3}, mage},
                             {"Guard", rules::Side::opposition, {7, 7}, victim(200)}},
                            47, {}, 100, game);
        until_turn_of(*cast.session, "Mage");
        check(cast.session->submit(*cast_command(*cast.session, 32)), "Cast Mirror Image");
        all_quick(*cast.session,
                  [&]
                  {
                      const auto effects = left_by_fight(*cast.session, "Mage").effects;
                      return std::ranges::find(effects, 28, &original::Effect::code) !=
                             effects.end();
                  });
        const auto effects = left_by_fight(*cast.session, "Mage").effects;
        const auto mirror = std::ranges::find(effects, 28, &original::Effect::code);
        check(mirror != effects.end() && mirror->strength / unit >= 1 &&
                  mirror->strength / unit <= 4 && (pool || mirror->strength % unit == 8),
              "The native casting path packs the images and level");
        check(original::dispel_percent(game, 16, 16) == (five ? 50 : 130) &&
                  original::dispel_percent(game, 16, 16 + 64) == (five ? 50 : 130) &&
                  original::dispel_percent(game, 16, 15) == 55 &&
                  original::dispel_percent(game, 16, 31) == (five ? 20 : 55),
              "Dispel decodes the generation's level independently of the high flag bits");
    }
}

// Mirror images take blows (effhndlr.pas, EffMirrorImage).
void mirror_images_take_blows()
{
    por::CharacterRecord native;
    native.game = GoldBoxGame::dark_queen_of_krynn;
    por::EffectRecord packed;
    packed.code = 28;
    packed.duration_raw = 10;
    packed.data = 4 * 32 + 7;
    const auto decoded = original::combatant_from_record(native, {}, std::span{&packed, 1});
    const auto images = std::ranges::find(decoded.effects, 28, &original::Effect::code);
    check(images != decoded.effects.end() && images->strength == 4 * 32 + 7,
          "Dark Queen's Mirror Image retains its four images and level-seven caster");
    auto native_mage = victim(200);
    native_mage.effects = {{28, 100, 4 * 32 + 7, false}};
    auto native_fight = attack_until(
        monster({2, 1, 1, 0}, {0, 0, 0, 0}, {}), native_mage,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} loses an image.") > 0;
        },
        47, GoldBoxGame::dark_queen_of_krynn);
    const auto remaining = left_by_fight(*native_fight.session, "Victim").effects;
    const auto native_images = std::ranges::find(remaining, 28, &original::Effect::code);
    check(native_images != remaining.end() && native_images->strength == 3 * 32 + 7,
          "Losing one native image leaves three images and the same caster level");
    const auto saved_native = native_fight.session->save();
    check(native_fight.module->restore(saved_native)->save() == saved_native,
          "A combat save preserves both native mirror-image fields");
    auto native_cast = arrange(
        {{"Mage", rules::Side::party, {0, 3}, caster(original::ClassSlot::magic_user, 17, {32})},
         {"Foe", rules::Side::opposition, {7, 7}, creature(100)}},
        47, {}, 100, GoldBoxGame::dark_queen_of_krynn);
    until_turn_of(*native_cast.session, "Mage");
    check(native_cast.session->submit(*cast_command(*native_cast.session, 32)),
          "The native mage casts Mirror Image");
    all_quick(*native_cast.session,
              [&]
              {
                  const auto effects = left_by_fight(*native_cast.session, "Mage").effects;
                  return std::ranges::find(effects, 28, &original::Effect::code) != effects.end();
              });
    const auto cast_effects = left_by_fight(*native_cast.session, "Mage").effects;
    const auto cast_images = std::ranges::find(cast_effects, 28, &original::Effect::code);
    check(cast_images != cast_effects.end() && (cast_images->strength & 31) == 17 &&
              (cast_images->strength >> 5) >= 1 && (cast_images->strength >> 5) <= 4,
          "Casting native Mirror Image packs its one to four images above caster level seventeen");
    auto mage = victim(50);
    mage.effects = {{28, 10, 4, false}};
    auto fight = attack_until(monster({4, 1, 1, 0}, {0, 0, 0, 0}, {}), mage,
                              [](const rules::CombatSession &session)
                              {
                                  return logged(session, "{name} loses an image.") > 0;
                              });
    check(logged(*fight.session, "{name} loses an image.") > 0, "A blow takes an image");
}

// Silence stops casting within a square of the silenced (effhndlr.pas, EffSilence).
void silence_stops_casting()
{
    using original::ClassSlot;
    auto quiet = creature(20);
    quiet.effects = {{21, 10, 1, false}};
    auto fight =
        arrange({{"Mage", rules::Side::party, {3, 3}, caster(ClassSlot::magic_user, 1, {15})},
                 {"Quiet", rules::Side::party, {3, 4}, quiet},
                 {"Kobold", rules::Side::opposition, {7, 7}, creature(5, 0)}},
                109);
    until_turn_of(*fight.session, "Mage");
    check(!cast_command(*fight.session, 15), "Beside the silenced, the mage cannot cast");
}

// Dark Queen's case 15 calls choose_aim with the empty-square flag clear.
// Both the ordinary spell and its deity variant need a creature to carry the aura.
void native_silence_needs_a_carrier()
{
    using original::ClassSlot;
    constexpr auto game = GoldBoxGame::dark_queen_of_krynn;
    for (const int native : {25, 59})
    {
        const int spell = original::canonical_spell(native, game);
        auto priest = caster(ClassSlot::cleric, 6, {spell});
        priest.initiative_bonus = 100;
        auto mage = caster(ClassSlot::magic_user, 1, {15});
        mage.saving_throws.fill(100);
        auto fight = arrange({{"Priest", rules::Side::party, {1, 1}, priest},
                              {"Carrier", rules::Side::party, {3, 3}, mage},
                              {"Neighbor", rules::Side::party, {4, 4}, mage},
                              {"Guard", rules::Side::opposition, {7, 7}, victim(100)}},
                             123, {}, 100, game);
        auto &session = *fight.session;
        until_turn_of(session, "Priest");
        const auto cast = cast_command(session, spell);
        check(cast && session.submit(*cast), "The priest can cast the native Silence variant");
        until_turn_of(session, "Priest");
        const auto aim = aim_at(session, "Carrier");
        check(aim && !aim_at_cell(session, {4, 3}), "Only occupied squares offer a Silence target");
        const auto checkpoint = session.save();
        auto empty = *aim;
        empty.target = 0;
        empty.destination = {4, 3};
        check(!session.submit(empty) && session.save() == checkpoint,
              "An empty-square submission preserves the pending spell and turn");
        auto restored = fight.module->restore(checkpoint);
        check(restored->submit(*aim) && session.submit(*aim) && session.save() == restored->save(),
              "The carrier can be selected after reload with the same result");
        until_turn_of(session, "Neighbor");
        check(!cast_command(session, 15), "The adjacent mage cannot cast in the carrier's aura");
        const auto state = session.snapshot();
        const auto neighbor =
            original::Combatant::decode(view_of(state, "Neighbor").persistent.resources);
        check(neighbor && std::ranges::find(neighbor->effects, 21, &original::Effect::code) ==
                              neighbor->effects.end(),
              "The neighbor does not acquire a second carrier effect");
    }
}

void original_silence_saves_and_slow_poison_permissions()
{
    using original::ClassSlot;
    for (const auto game :
         {GoldBoxGame::secret_of_the_silver_blades, GoldBoxGame::champions_of_krynn,
          GoldBoxGame::unlimited_adventures, GoldBoxGame::pool_of_radiance})
    {
        const bool pool = game == GoldBoxGame::pool_of_radiance;
        auto priest = caster(ClassSlot::cleric, 6, {25, 26});
        priest.initiative_bonus = 100;
        priest.items.push_back({0, true, true, 12, true, {26, 0, 0}, 0, 1});
        for (const bool saved : {true, false})
        {
            auto carrier = caster(ClassSlot::magic_user, 1, {15});
            carrier.saving_throws.fill(saved ? -20 : 100);
            auto fight = arrange({{"Priest", rules::Side::party, {0, 1}, priest},
                                  {"Carrier", rules::Side::party, {3, 3}, carrier},
                                  {"Neighbor", rules::Side::party, {4, 3}, carrier},
                                  {"Guard", rules::Side::opposition, {7, 7}, victim(100)}},
                                 123, {}, 100, game);
            auto &session = *fight.session;
            until_turn_of(session, "Priest");
            check(cast_command(session, 26).has_value() == pool,
                  "Slow Poison follows the DOS combat context");
            const auto commands = session.legal_commands();
            check(std::ranges::any_of(commands,
                                      [](const auto &c)
                                      {
                                          return c.verb == "use" && c.item == 26;
                                      }) == pool,
                  "A readied clerical scroll uses the same combat permission");
            if (!pool)
            {
                const auto before = session.save();
                auto forged = *cast_command(session, 25);
                forged.item = 26;
                check(!session.submit(forged), "A direct combat Slow Poison is refused");
                forged.verb = "use";
                check(!session.submit(forged) && session.save() == before,
                      "Refusal preserves the spell, scroll and turn");
                const auto *slow = original::spell(26, game);
                check(slow && slow->camp_target == 2,
                      "Camp retains Slow Poison's single-member target");
            }
            cast_now(session, "Priest", 25,
                     [&]
                     {
                         return aim_at(session, "Carrier");
                     });
            until_turn_of(session, "Neighbor");
            check(cast_command(session, 15).has_value() == (saved && !pool),
                  "A negating save prevents the carrier's Silence aura");
        }
    }
}

// Protection from Normal Missiles turns away a mundane arrow from afar
// (effhndlr.pas, EffProtNormalMissiles).
void missiles_turned_away()
{
    auto shot = archer(20);
    shot.thac0 = -20;
    shot.striker = original::StrikingItem{0, false, 1};
    shot.weapon_type = 42;
    auto warded = creature(100, 0);
    warded.effects = {{41, 10, 1, false}};
    auto fight = arrange({{"Archer", rules::Side::party, {0, 3}, shot},
                          {"Warded", rules::Side::opposition, {5, 3}, warded}},
                         113);
    auto &session = *fight.session;
    until_turn_of(session, "Archer");
    session.submit(*offered(session, "ranged", "Warded"));
    check(logged(session, "{name} avoids it.") > 0 &&
              view_of(session.snapshot(), "Warded").hit_points == 100,
          "The arrows do nothing");
}

// Lightning Bolt: one roll at the aim and along the bolt beyond it, away
// from the caster (magic.pas, SpellLightningBolt and LightningPath).
void lightning_runs_on()
{
    using original::ClassSlot;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 5, {51})},
                 {"First", rules::Side::opposition, {2, 3}, victim(100)},
                 {"Second", rules::Side::opposition, {5, 3}, victim(100)},
                 {"Aside", rules::Side::opposition, {5, 6}, victim(100)}},
                127);
    auto &session = *fight.session;
    cast_now(session, "Mage", 51,
             [&]
             {
                 return aim_at_cell(session, {2, 3});
             });
    const auto state = session.snapshot();
    const int first = 100 - view_of(state, "First").hit_points;
    const int second = 100 - view_of(state, "Second").hit_points;
    check(first >= 5 && first <= 30 && first == second, "Both in line take the same 5d6");
    check(view_of(state, "Aside").hit_points == 100, "One off the line is spared");
}

// Each game's Lightning Bolt (its magic.pas, SpellLightningBolt, and spell
// table): Pool of Radiance's bolt runs 8 squares, Treasures' 9 and the
// others' 7; it reaches 4 squares and 1 a level, from Secret on (and in the
// kit) 4 a level.
void each_game_bolts_its_own_length()
{
    using original::ClassSlot;
    const auto far_hit = [](GoldBoxGame game)
    {
        auto fight =
            arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 5, {51})},
                     {"Near", rules::Side::opposition, {1, 3}, victim(100)},
                     {"Far", rules::Side::opposition, {9, 3}, victim(100)}},
                    127, {}, 100, game, false, false,
                    [](rules::Encounter &encounter)
                    {
                        encounter.battlefield = {
                            16, 8, std::vector<rules::Terrain>(128, rules::Terrain::open)};
                    });
        auto &session = *fight.session;
        cast_now(session, "Mage", 51,
                 [&]
                 {
                     return aim_at_cell(session, {1, 3});
                 });
        return view_of(session.snapshot(), "Far").hit_points < 100;
    };
    check(far_hit(GoldBoxGame::pool_of_radiance) &&
              far_hit(GoldBoxGame::treasures_of_the_savage_frontier) &&
              !far_hit(GoldBoxGame::curse_of_the_azure_bonds) &&
              !far_hit(GoldBoxGame::gateway_to_the_savage_frontier),
          "Pool of Radiance's and Treasures' bolts reach 8 squares past the aim, Curse's and "
          "Gateway's do not");
    check(original::spell(51, GoldBoxGame::curse_of_the_azure_bonds)->range_per_level == 1 &&
              original::spell(51, GoldBoxGame::gateway_to_the_savage_frontier)->range_per_level ==
                  1 &&
              original::spell(51, GoldBoxGame::secret_of_the_silver_blades)->range_per_level == 4 &&
              original::spell(51, GoldBoxGame::pools_of_darkness)->range_per_level == 4 &&
              original::spell(51, GoldBoxGame::unlimited_adventures)->range_per_level == 4,
          "Lightning Bolt reaches 1 square a level to Gateway, 4 from Secret on");
}

// Treasures' bolt (its magic.pas, LightningPath) counts each step once: a
// leg costs what it walked, so creatures on its way do not shorten it. Pool
// of Radiance's takes the whole distance walked at each, and ends sooner.
void treasures_bolt_counts_each_step_once()
{
    using original::ClassSlot;
    const auto far_hit = [](GoldBoxGame game)
    {
        auto fight =
            arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 5, {51})},
                     {"Near", rules::Side::opposition, {1, 3}, victim(100)},
                     {"Second", rules::Side::opposition, {2, 3}, victim(100)},
                     {"Third", rules::Side::opposition, {3, 3}, victim(100)},
                     {"Fourth", rules::Side::opposition, {4, 3}, victim(100)},
                     {"Far", rules::Side::opposition, {9, 3}, victim(100)}},
                    127, {}, 100, game, false, false,
                    [](rules::Encounter &encounter)
                    {
                        encounter.battlefield = {
                            16, 8, std::vector<rules::Terrain>(128, rules::Terrain::open)};
                    });
        auto &session = *fight.session;
        cast_now(session, "Mage", 51,
                 [&]
                 {
                     return aim_at_cell(session, {1, 3});
                 });
        return view_of(session.snapshot(), "Far").hit_points < 100;
    };
    check(far_hit(GoldBoxGame::treasures_of_the_savage_frontier),
          "Treasures' bolt runs on past four creatures to one 8 squares beyond its aim");
    check(!far_hit(GoldBoxGame::pool_of_radiance),
          "Pool of Radiance's bolt, its length taken at each creature, ends before it");
}

// Curse's, Secret's, Gateway's and Champions' bolts (their magic.pas,
// LightningPath) take only each leg's own walk from what is left, so
// creatures on the way do not shorten them; Pool of Radiance's, the whole
// distance walked at each, ends before the far creature.
void later_bolts_count_each_leg_apart()
{
    using original::ClassSlot;
    const auto far_hit = [](GoldBoxGame game)
    {
        auto fight =
            arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 5, {51})},
                     {"Near", rules::Side::opposition, {1, 3}, victim(100)},
                     {"Second", rules::Side::opposition, {2, 3}, victim(100)},
                     {"Third", rules::Side::opposition, {3, 3}, victim(100)},
                     {"Fourth", rules::Side::opposition, {4, 3}, victim(100)},
                     {"Far", rules::Side::opposition, {8, 3}, victim(100)}},
                    127, {}, 100, game, false, false,
                    [](rules::Encounter &encounter)
                    {
                        encounter.battlefield = {
                            16, 8, std::vector<rules::Terrain>(128, rules::Terrain::open)};
                    });
        auto &session = *fight.session;
        cast_now(session, "Mage", 51,
                 [&]
                 {
                     return aim_at_cell(session, {1, 3});
                 });
        return view_of(session.snapshot(), "Far").hit_points < 100;
    };
    for (const auto game :
         {GoldBoxGame::curse_of_the_azure_bonds, GoldBoxGame::secret_of_the_silver_blades,
          GoldBoxGame::gateway_to_the_savage_frontier, GoldBoxGame::champions_of_krynn})
    {
        check(far_hit(game), std::string(game_title(game)) +
                                 "'s bolt runs on past four creatures to one 7 squares beyond "
                                 "its aim");
    }
    check(!far_hit(GoldBoxGame::pool_of_radiance),
          "Pool of Radiance's bolt, its length taken at each creature, ends before it");
}

// Treasures' bolt turns at a wall only indoors (its magic.pas, LightningPath:
// location 1, not overMap); out of doors it runs on through the wall. Turned,
// it strikes the creature it struck before again.
void treasures_bolt_turns_only_indoors()
{
    using original::ClassSlot;

    struct Struck
    {
        int aim_damage, beyond_damage;
    };

    const auto bolt = [](bool outdoors)
    {
        auto fight =
            arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 5, {51})},
                     {"Aim", rules::Side::opposition, {2, 3}, victim(100)},
                     {"Beyond", rules::Side::opposition, {6, 3}, victim(100)}},
                    127, {{4, 3}}, 100, GoldBoxGame::treasures_of_the_savage_frontier, outdoors);
        auto &session = *fight.session;
        cast_now(session, "Mage", 51,
                 [&]
                 {
                     return aim_at_cell(session, {2, 3});
                 });
        const auto state = session.snapshot();
        return Struck{100 - view_of(state, "Aim").hit_points,
                      100 - view_of(state, "Beyond").hit_points};
    };
    const auto inside = bolt(false), outside = bolt(true);
    check(inside.beyond_damage == 0 && outside.beyond_damage > 0,
          "Out of doors the bolt runs on through the wall; indoors it turns there");
    check(inside.aim_damage > outside.aim_damage,
          "Turned by the wall, it strikes its aim again on the way back");
}

} // namespace

void run_spells_tests()
{
    bless_waits_for_its_turn();
    no_one_casts_in_a_no_magic_fight();
    damage_loses_a_spell();
    magic_missiles();
    curse_caster_levels();
    each_game_bolts_its_own_length();
    sleep_takes_the_weak();
    sleep_follows_the_native_budget_and_target_order();
    charm_person_turns_a_foe();
    friends_stays_prepared_in_combat();
    treasures_charm_person_frees_the_charmed();
    cure_light_wounds_stops_bleeding();
    mishakals_priests_roll_another_healing_die();
    races_know_their_foes();
    a_human_fights_at_man_size();
    hold_person_holds();
    treasures_hold_person_holds_characters_only();
    treasures_spell_table();
    treasures_creatures_join_late();
    fireball_burns_all_around();
    mage_returns_to_finish_its_spell();
    a_chosen_target_waits_for_the_spell();
    a_due_spell_can_end_the_battle();
    a_blow_still_loses_a_spell_with_a_chosen_target();
    a_target_out_of_reach_is_chosen_again();
    a_target_can_be_left_for_later();
    original_cast_completion_with_no_target_input();
    gateway_water_stops_missiles_and_fireballs();
    haste_doubles_attacks();
    original_effect_strengths();
    mirror_images_take_blows();
    silence_stops_casting();
    native_silence_needs_a_carrier();
    original_silence_saves_and_slow_poison_permissions();
    missiles_turned_away();
    lightning_runs_on();
    treasures_bolt_counts_each_step_once();
    later_bolts_count_each_leg_apart();
    treasures_bolt_turns_only_indoors();
}

} // namespace combat_tests
