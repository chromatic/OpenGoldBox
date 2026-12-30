// Original rules combat, Pools of Darkness.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

void native_summoning_reserves()
{
    using rules::Side;
    for (const auto game : {GoldBoxGame::pools_of_darkness, GoldBoxGame::dark_queen_of_krynn,
                            GoldBoxGame::unlimited_adventures})
    {
        for (const unsigned count : {0U, 1U, 3U})
        {
            for (const bool blocked : {false, true})
            {
                const auto caster_side = count == 1 ? Side::opposition : Side::party;
                const auto other_side = caster_side == Side::party ? Side::opposition : Side::party;
                std::vector<Placed> placed{
                    {"Anchor", other_side, {0, 0}, creature(100)},
                    {"Conjurer",
                     caster_side,
                     {7, 7},
                     caster(original::ClassSlot::magic_user, 18, {326, 326})}};
                if (blocked)
                {
                    placed[1].cell = {1, 1};
                    placed.push_back({"East", other_side, {1, 0}, creature(100)});
                    placed.push_back({"South", other_side, {0, 1}, creature(100)});
                }
                const auto first_reserve = placed.size();
                for (unsigned n = 0; n < count; ++n)
                {
                    auto monster = creature(30);
                    monster.hit_points = 2;
                    placed.push_back({"Reserve" + std::to_string(n), other_side, {0, 0}, monster});
                }
                auto fight =
                    arrange(placed, 12, {}, 100, game, count == 1, false,
                            [&](rules::Encounter &encounter)
                            {
                                if (blocked)
                                {
                                    encounter.battlefield = {
                                        2, 2, std::vector<rules::Terrain>(4, rules::Terrain::open)};
                                }
                                encounter.summoning_ground.assign(
                                    encounter.battlefield.terrain.size(), blocked);
                                // Raw tile eligibility leaves just east, southeast and south of the
                                // head.
                                if (!blocked)
                                {
                                    for (const unsigned at : {1U, 9U, 8U})
                                    {
                                        encounter.summoning_ground[at] = true;
                                    }
                                }
                                for (std::size_t at = first_reserve;
                                     at < encounter.participants.size(); ++at)
                                {
                                    encounter.participants[at].summoning_reserve = true;
                                }
                            });
                auto &session = *fight.session;
                for (unsigned n = 0; n < count; ++n)
                {
                    check(view_of(session.snapshot(), "Reserve" + std::to_string(n)).status ==
                              "waiting",
                          "The native reserve starts off the board, outside initiative");
                }
                until_turn_of(session, "Conjurer");
                for (unsigned cast = 0; cast < 2; ++cast)
                {
                    auto replay = fight.module->restore(session.save());
                    const unsigned entered = blocked ? 0 : std::min(count, 2U * (cast + 1));
                    const unsigned before = blocked ? 0 : std::min(count, 2U * cast);
                    const auto play = [&](rules::CombatSession &battle)
                    {
                        until_turn_of(battle, "Conjurer");
                        const auto spell = cast_command(battle, 326);
                        check(spell && battle.submit(*spell),
                              "The prepared caster actually casts Monster Summoning");
                        const int old_failures = cast > 0 && (blocked || !count) ? 1 : 0;
                        play_until(
                            battle,
                            [&](const std::string &)
                            {
                                return order(battle, "end");
                            },
                            [&]
                            {
                                return entered > before
                                           ? logged(battle, "{name} gates in.") ==
                                                 static_cast<int>(entered)
                                           : logged(battle, "{name}'s summons is not answered.") >
                                                 old_failures;
                            });
                    };
                    play(session);
                    play(*replay);
                    check(session.save() == replay->save(),
                          "The saved reserve roster and eligible terrain replay identically");
                    static constexpr std::array<rules::Cell, 3> expected{{{1, 0}, {1, 1}, {0, 1}}};
                    for (unsigned n = 0; n < count; ++n)
                    {
                        const auto current = session.snapshot();
                        const auto &member = view_of(current, "Reserve" + std::to_string(n));
                        check(
                            n < entered ? member.side == caster_side && member.hit_points == 30 &&
                                              member.cell == expected[n] && !member.fled
                                        : member.status == "waiting",
                            "Exactly the next reserves enter on the caster's side, healed, in clockwise free terrain");
                    }
                }
                if (!blocked && count)
                {
                    until_turn_of(session, "Reserve0");
                    check(session.submit(order(session, "end")),
                          "A summoned creature receives its own legal combat turn");
                }
            }
        }
    }
}

// Pools of Darkness's new spells in fights (its reconstruction's magic.pas):
// the power words by Hit Points, Destruction and Energy Drain, Blade Barrier's
// blades, Otto's Irresistible Dance, Meteor Swarm and a summons no one answers.
void darkness_spells_fight()
{
    using original::ClassSlot;
    constexpr auto darkness = GoldBoxGame::pools_of_darkness;
    const auto arrange_darkness = [](const std::vector<Placed> &placed, std::uint64_t seed)
    {
        return arrange(placed, seed, {}, 100, darkness);
    };
    auto words = arrange_darkness(
        {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 20, {325, 325, 323})},
         {"Ogre", rules::Side::opposition, {5, 3}, victim(100)},
         {"Kobold", rules::Side::opposition, {5, 4}, victim(8)},
         {"Goblin", rules::Side::opposition, {6, 4}, victim(9)},
         {"Orc", rules::Side::opposition, {2, 6}, victim(40)},
         {"Troll", rules::Side::opposition, {7, 7}, victim(30)},
         {"Gnoll", rules::Side::opposition, {6, 7}, victim(30)},
         {"Giant", rules::Side::opposition, {7, 6}, victim(50)}},
        301);
    auto &session = *words.session;
    cast_now(session, "Mage", 325,
             [&]
             {
                 return aim_at_cell(session, {5, 3});
             });
    check(logged(session, "{name} is slain.") == 2 &&
              view_of(session.snapshot(), "Ogre").hit_points == 100,
          "Power Word Kill slays those of 10 Hit Points or fewer past a stronger first target");
    cast_now(session, "Mage", 325,
             [&]
             {
                 return aim_at_cell(session, {2, 6});
             });
    check(logged(session, "{name} is slain.") == 3, "or its first target of 11 to 60");
    cast_now(session, "Mage", 323,
             [&]
             {
                 return aim_at_cell(session, {7, 7});
             });
    check(logged(session, "{name} is affected by {spell}.") == 2,
          "Power Word Blind blinds up to 100 Hit Points of them");

    auto priest = arrange_darkness(
        {{"Priest", rules::Side::party, {0, 3}, caster(ClassSlot::cleric, 18, {304, 303, 301})},
         {"Wight", rules::Side::opposition, {1, 3}, victim(60)},
         {"Fighter", rules::Side::opposition, {0, 4}, caster(ClassSlot::fighter, 9, {})},
         {"Hobgoblin", rules::Side::opposition, {3, 4}, victim(200)}},
        303);
    auto &holy = *priest.session;
    cast_now(holy, "Priest", 304,
             [&]
             {
                 return aim_at(holy, "Wight");
             });
    check(logged(holy, "{name} is destroyed.") == 1, "Destruction destroys");
    cast_now(holy, "Priest", 303,
             [&]
             {
                 return aim_at(holy, "Fighter");
             });
    check(logged(holy, "{name} is drained a level.") == 1, "Energy Drain drains a level");
    cast_now(holy, "Priest", 301,
             [&]
             {
                 return aim_at_cell(holy, {3, 4});
             });
    const int cut = 200 - view_of(holy.snapshot(), "Hobgoblin").hit_points;
    // Secret's order of the round lets the hobgoblin take its turn in the
    // blades too before the check.
    const int cuts = logged(holy, "{name} is cut by the blades.");
    check(cuts >= 1 && cut >= 8 * cuts && cut <= 64 * cuts, "Blade Barrier cuts one in it for 8d8");

    auto dance = arrange_darkness(
        {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 20, {321, 324, 326})},
         {"Dancer", rules::Side::opposition, {1, 3}, creature(200)},
         {"Far", rules::Side::opposition, {6, 6}, creature(200)}},
        307);
    auto &ball = *dance.session;
    cast_now(ball, "Mage", 321,
             [&]
             {
                 return aim_at(ball, "Dancer");
             });
    check(logged(ball, "{name} is affected by {spell}.") == 1, "Otto's dance takes its target");
    cast_now(ball, "Mage", 324,
             [&]
             {
                 return aim_at_cell(ball, {6, 6});
             });
    const int burned = 200 - view_of(ball.snapshot(), "Far").hit_points;
    check(burned >= 20, "Meteor Swarm's four meteors burst around its aim");
    until_turn_of(ball, "Mage");
    check(ball.submit(*cast_command(ball, 326)), "Monster Summoning is cast");
    play_until(
        ball,
        [&](const std::string &)
        {
            return order(ball, "end");
        },
        [&]
        {
            return logged(ball, "{name}'s summons is not answered.") > 0;
        });
    check(logged(ball, "{name}'s summons is not answered.") == 1,
          "Monster Summoning finds no one waiting");

    // Mass Charm charms enemies its records call persons (SpellMassCharm),
    // but not one Mind Blank shields, nor a monster its record does not call
    // a person.
    auto person = victim(30);
    person.traits = original::trait::person;
    auto blank = person;
    blank.effects = {{523, 0, 0, false}};
    auto charm = arrange_darkness(
        {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 16, {320})},
         {"Orc", rules::Side::opposition, {4, 3}, person},
         {"Shielded", rules::Side::opposition, {4, 4}, blank},
         {"Ooze", rules::Side::opposition, {4, 2}, victim(30)}},
        311);
    cast_now(*charm.session, "Mage", 320,
             [&]
             {
                 return aim_at_cell(*charm.session, {4, 3});
             });
    const auto charmed = charm.session->snapshot();
    check(view_of(charmed, "Orc").side == rules::Side::party &&
              view_of(charmed, "Shielded").side == rules::Side::opposition,
          "Mass Charm charms an enemy; Mind Blank turns it away");
    const bool ooze_unaffected = std::ranges::any_of(
        charmed.log_entries,
        [](const auto &entry)
        {
            return entry.message.source == "{name} is unaffected." &&
                   std::ranges::any_of(entry.message.arguments,
                                       [](const rules::MessageArgument &a)
                                       {
                                           return a.name == "name" && a.value == "Ooze";
                                       });
        });
    check(view_of(charmed, "Ooze").side == rules::Side::opposition && ooze_unaffected,
          "Mass Charm passes over a monster its record does not call a person");
}

Fight arrange_darkness(const std::vector<Placed> &placed, std::uint64_t seed)
{
    return arrange(placed, seed, {}, 100, darkness_game);
}

// Pools of Darkness's effects by the fight's numbers (canonical_effect):
// Secret's where its handler does as Secret's, the earlier games' where it
// does as theirs, and its own 400 up, or 470 where Secret's own take that.
void darkness_effects_take_their_own_numbers()
{
    const auto mapped = [](int code)
    {
        return original::canonical_effect(code, darkness_game);
    };
    check(mapped(6) == 335 && mapped(57) == 457 && mapped(58) == 458 && mapped(60) == 460 &&
              mapped(64) == 464 && mapped(70) == 470 && mapped(93) == 112 && mapped(103) == 119,
          "An effect that works as Secret's takes Secret's number");
    check(mapped(66) == 115 && mapped(84) == 504 && mapped(85) == 483 && mapped(101) == 85 &&
              mapped(102) == 86 && mapped(108) == 521,
          "One that works as another's takes that one's number");
    check(mapped(40) == 640 && mapped(80) == 680 && mapped(81) == 681 && mapped(125) == 725 &&
              mapped(126) == 726,
          "The Rakshasa's protection, weapons below +3 and +4, the +2 weapon and gaze immunity "
          "take the kit's numbers, which play them alike");
    check(mapped(118) == 518 && mapped(67) == 537 && mapped(100) == 570 && mapped(104) == 574,
          "Its own are 400 up, or 470 where one of Secret's has that number");
}

// Pools of Darkness's creatures as its files make them (installed_games.h):
// their effects by the fight's numbers, their flags and magic resistance.
void darkness_records_fight_by_their_effects()
{
    const auto darkness = opengold::test::installed_game_folder(darkness_game);
    if (darkness.empty())
    {
        std::cout << "Pools of Darkness's files are not here; its records are not checked.\n";
        return;
    }
    const auto content = load_original_content(darkness, darkness_game);
    const auto creature_at = [&content](int record) -> const original::Combatant &
    {
        return content.bestiary.at("MON1CHA.DAX:" + std::to_string(record));
    };
    const auto has = [](const original::Combatant &c, int code)
    {
        return std::ranges::any_of(c.effects,
                                   [code](const original::Effect &e)
                                   {
                                       return e.code == code;
                                   });
    };
    check(has(creature_at(55), 85) && has(creature_at(55), 119),
          "A wight's touch drains a level, and only magic harms it");
    check(has(creature_at(26), 504) && has(creature_at(26), 570) && has(creature_at(26), 273),
          "A red dragon breathes fire, frightens and shrugs off breath");
    check(has(creature_at(70), 640) && has(creature_at(70), 680),
          "A rakshasa takes no spell below the eighth level and half from weapons below +3");
    check(creature_at(40).magic_resistance == 80, "A drow wizard resists magic");
    check((creature_at(15).traits & original::trait::ranger_foe) &&
              (creature_at(15).traits & original::trait::giant_bane) &&
              (creature_at(55).traits & original::trait::unliving),
          "A hill giant is a ranger's foe and a giant-bane weapon's; a wight is unliving");
    check(has(creature_at(78), 457), "Marcus is in a Globe of Invulnerability");
    check(has(creature_at(13), 516), "Kalistes strikes with six weapons");
    check(creature_at(75).traits & original::trait::snake, "A poisonous snake is a snake");
}

// A Pools of Darkness monster's effects in a fight: its Globe of
// Invulnerability (57) turns a spell of the fourth level or below, a wight's
// touch (101) drains a level, and a dragon's fear (100) terrifies each enemy
// that fails a save at -4, without the run Secret's sends them on.
void darkness_monsters_fight_by_their_effects()
{
    using original::ClassSlot;
    por::CharacterRecord record;
    record.game = darkness_game;
    record.name = "LICH";
    record.max_hit_points = 60;
    record.base_thac0 = 10;
    record.base_armor_class = 0;
    por::EffectRecord globe;
    globe.code = 57;
    const auto lich = original::combatant_from_record(record, {}, std::array{globe});
    auto shielded = arrange_darkness(
        {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 5, {15})},
         {"Lich", rules::Side::opposition, {5, 3}, lich}},
        307);
    cast_now(*shielded.session, "Mage", 15,
             [&]
             {
                 return aim_at(*shielded.session, "Lich");
             });
    check(logged(*shielded.session, "{name} is unaffected.") == 1 &&
              view_of(shielded.session->snapshot(), "Lich").hit_points == 60,
          "Its Globe of Invulnerability turns Magic Missile");

    const auto drain_touch = original::canonical_effect(101, darkness_game);
    auto fighter = victim(30);
    fighter.class_levels[static_cast<std::size_t>(ClassSlot::fighter)] = 3;
    fighter.level = 3;
    const auto drained = attack_until(
        monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{drain_touch, 0, 255, false}}), fighter,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is drained a level.") > 0;
        },
        47, darkness_game);
    check(logged(*drained.session, "{name} is drained a level.") == 1,
          "A wight's touch drains a level");

    const auto fear = original::canonical_effect(100, darkness_game);
    auto feared = arrange_darkness(
        {{"Squire", rules::Side::party, {1, 3}, victim(50)},
         {"Knight", rules::Side::party, {1, 5}, victim(50)},
         {"Dragon", rules::Side::opposition, {6, 3}, special({{fear, 0, 255, false}}, 60)}},
        263);
    check(logged(*feared.session, "{name} is terrified.") == 2,
          "A dragon's fear terrifies each enemy that fails its save");
    until_turn_of(*feared.session, "Squire");
    check(!view_of(feared.session->snapshot(), "Squire").panicked,
          "The terrified fight on, worse off");
}

// Kalistes' six weapons (Pools of Darkness's effect 116): each of her first
// six blows at a defender lands with the next weapon, its dice and 4 more
// with her Strength's bonus, whatever her record's dice (effhndlr.pas,
// EffMultiAttackNewWeapons).
void darkness_kalistes_strikes_with_six_weapons()
{
    const auto six_weapons = original::canonical_effect(116, darkness_game);
    const auto struck = [](const rules::CombatSession &session)
    {
        return logged(session, "{attacker} strikes with a {weapon}.") >= 6;
    };
    const auto fight =
        attack_until(monster({12, 1, 1, 0}, {0, 0, 0, 0}, {{six_weapons, 0, 0, false}}),
                     victim(500), struck, 47, darkness_game);
    const auto &session = *fight.session;
    std::vector<std::string> weapons;
    for (const auto &entry : session.snapshot().log_entries)
    {
        for (const auto &argument : entry.message.arguments)
        {
            if (argument.name == "weapon")
            {
                weapons.push_back(argument.value);
            }
        }
    }
    check(weapons == std::vector<std::string>{"Two-Handed Sword +4", "Bastard Sword +4",
                                              "Long Sword +4", "Scimitar +4", "Dagger +4",
                                              "Spear +4"},
          "Her six blows land with her six weapons in turn");
    const int harm = 500 - view_of(session.snapshot(), "Victim").hit_points;
    check(harm >= 31 && harm <= 68, "Each does its weapon's dice and 4 more, not her 1d1");
}

// Pools of Darkness's dragons breathe three times a fight (magic.pas,
// EffDragonBreath, EffBreatheLightning): the biggest red fire for 24d10+12, a
// black acid along a path one square wide, a blue lightning; the gaze
// spider's and the vampires' gazes, which the original never runs, stay still.
void darkness_dragons_breathe_and_spiders_gaze()
{
    const auto breathing = [](int code, std::uint64_t seed)
    {
        auto fight = arrange_darkness(
            {{"Fighter", rules::Side::party, {2, 3}, victim(5000)},
             {"Dragon",
              rules::Side::opposition,
              {5, 3},
              special({{original::canonical_effect(code, darkness_game), 0, 0, false}}, 40)}},
            seed);
        ai_plays(
            *fight.session, "Dragon",
            []
            {
                return false;
            },
            8);
        return fight;
    };
    const auto big_red = breathing(83, 251);
    const int burnt = 5000 - view_of(big_red.session->snapshot(), "Fighter").hit_points;
    check(logged(*big_red.session, "{name} breathes.") == 3 && burnt >= 3 * 18 && burnt > 3 * 40,
          "The biggest red dragon breathes 24d10+12 three times a fight");
    check(logged(*breathing(91, 251).session, "{name} breathes.") == 3,
          "A blue dragon breathes lightning three times a fight");
    check(logged(*breathing(96, 251).session, "{name} breathes.") == 3,
          "A black dragon breathes acid three times a fight");
    auto beside = arrange_darkness(
        {{"Fighter", rules::Side::party, {2, 3}, victim(500)},
         {"Squire", rules::Side::party, {2, 4}, victim(500)},
         {"Dragon",
          rules::Side::opposition,
          {5, 3},
          special({{original::canonical_effect(96, darkness_game), 0, 0, false}}, 40)}},
        251);
    until_turn_of(*beside.session, "Dragon");
    beside.session->submit(order(*beside.session, "quick"));
    const int burnt_members = (view_of(beside.session->snapshot(), "Squire").hit_points < 500) +
                              (view_of(beside.session->snapshot(), "Fighter").hit_points < 500);
    check(logged(*beside.session, "{name} breathes.") == 1 && burnt_members == 1,
          "The black dragon's acid is one square wide");

    // The gazes the original registers but never runs stay still, the
    // game's option off.
    auto spider =
        arrange_darkness({{"Fighter", rules::Side::party, {2, 3}, victim(50)},
                          {"Gazer",
                           rules::Side::opposition,
                           {5, 3},
                           special({{original::canonical_effect(114, darkness_game), 0, 0, false},
                                    {original::canonical_effect(124, darkness_game), 0, 0, false}},
                                   40)}},
                         257);
    until_turn_of(*spider.session, "Gazer");
    spider.session->submit(order(*spider.session, "quick"));
    check(logged(*spider.session, "{name} gazes.") == 0,
          "A gaze spider and a vampire never gaze, as in the original");
}

// With the game's option Darkness's gazes on (the user, 2026-11-15), the
// gaze spider's paralyzing gaze (its 114) holds the enemy it locks onto
// unless it saves (effhndlr.pas, EffParalyzeGaze), and the vampire's
// charming gaze (its 124) casts Charm Person at it (magic.pas,
// EffGazeCharm); with it off they do nothing, as in the original.
void darkness_gazes_work_with_the_option_on()
{
    const auto gazing = [](int code, bool played, std::uint64_t seed)
    {
        auto fight = arrange(
            {{"Fighter", rules::Side::party, {2, 3}, victim(500)},
             {"Gazer",
              rules::Side::opposition,
              {4, 3},
              special({{original::canonical_effect(code, darkness_game), 0, 0, false}}, 40)}},
            seed, {}, 100, darkness_game, false, false, nullptr, {}, played);
        ai_plays(
            *fight.session, "Gazer",
            []
            {
                return false;
            },
            6);
        return fight;
    };
    int paralyzed = 0, charmed = 0, gazed_off = 0;
    for (std::uint64_t seed = 1; seed <= 12; ++seed)
    {
        const auto spider = gazing(114, true, seed);
        paralyzed += logged(*spider.session, "{name} is paralyzed.");
        const auto vampire = gazing(124, true, seed);
        charmed += view_of(vampire.session->snapshot(), "Fighter").side == rules::Side::opposition;
        gazed_off += logged(*gazing(114, false, seed).session, "{name} gazes.") +
                     logged(*gazing(124, false, seed).session, "{name} gazes.");
    }
    check(paralyzed > 0, "With the option on, the gaze spider's gaze paralyzes");
    check(charmed > 0, "With the option on, the vampire's gaze charms");
    check(gazed_off == 0, "With the option off, neither gazes, as in the original");
}

// Pools of Darkness plays Secret's rules where its reconstruction does as
// Secret's: Hold Person never holds a monster (magic.pas,
// ApplyEffectToTargets), however small.
void darkness_holds_no_monster()
{
    using original::ClassSlot;
    auto fight = arrange_darkness(
        {{"Cleric", rules::Side::party, {0, 3}, caster(ClassSlot::cleric, 3, {23})},
         {"Bandit", rules::Side::opposition, {4, 3}, victim(20)}},
        101);
    auto &session = *fight.session;
    cast_now(session, "Cleric", 23,
             [&]
             {
                 return aim_at(session, "Bandit");
             });
    session.submit(order(session, "aim_done"));
    check(view_of(session.snapshot(), "Bandit").status.empty() &&
              logged(session, "{name} is unaffected.") == 1,
          "Hold Person does not hold a monster");
}

// Pools of Darkness's monsters' and items' effects that play as the kit's of
// the same numbers (effhndlr.pas): a vorpal blade beheads with a primary
// blow of a natural 17 or more, never one whose record's "immunities" have
// bit 20h (EffVorpal, 115); a giant-slaying sword strikes its quarry for 6d6
// and the Strength bonus (EffGiantSlayingSword, 75); a bulette strikes 4
// times with its second attack, 8 one time in 4 (EffBulletRake, 99).
void darkness_blades_and_the_bulette_strike()
{
    const auto mapped = [](int code)
    {
        return original::canonical_effect(code, darkness_game);
    };
    check(
        mapped(75) == 675 && mapped(99) == 699 && mapped(115) == 715,
        "The giant-slaying sword, the bulette's rake and the vorpal blade take the kit's numbers");
    const auto wielder = [&](int code)
    {
        return monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{mapped(code), 0, 0, false}});
    };
    const auto target_of = [](int traits)
    {
        auto c = creature(1000, 0);
        c.traits = traits;
        return c;
    };
    const auto beheading = [&](int traits)
    {
        return strike_until(
            wielder(115), target_of(traits),
            [](const rules::CombatSession &session)
            {
                return logged(session, "{name} is beheaded.") > 0;
            },
            53, darkness_game);
    };
    const auto blade = beheading(0);
    check(logged(*blade.session, "{name} is beheaded.") == 1 &&
              logged(*blade.session, "{attacker} hits {name} for {damage}.", "Attacker") > 1,
          "A vorpal blade beheads with a blow of a natural 17 or more, not with every blow");
    const auto proof = beheading(original::trait::beheading_proof);
    check(logged(*proof.session, "{name} is beheaded.") == 0 &&
              logged(*proof.session, "{attacker} hits {name} for {damage}.", "Attacker") > 20,
          "Never one proof against it");
    const int bane = first_hit(wielder(75), target_of(original::trait::giant_bane), darkness_game);
    check(bane >= 6 && bane <= 36 && first_hit(wielder(75), target_of(0), darkness_game) == 1,
          "A giant-slaying sword strikes its quarry for 6d6, others as it would");

    auto flurry =
        arrange_darkness({{"Fighter", rules::Side::party, {3, 3}, victim()},
                          {"Bulette",
                           rules::Side::opposition,
                           {4, 3},
                           monster({0, 0, 0, 0}, {2, 1, 1, 0}, {{mapped(99), 0, 0, false}})}},
                         253);
    until_turn_of(*flurry.session, "Bulette");
    flurry.session->submit(order(*flurry.session, "melee", "Fighter"));
    const int attacks = logged(*flurry.session, "{attacker} hits {name} for {damage}.", "Bulette") +
                        logged(*flurry.session, "{attacker} misses {name}.", "Bulette");
    check(attacks == 4 || attacks == 8, "A bulette strikes 4 or 8 times with its second attack");

    // Its records' "immunities" (byte 421): the bulette rakes, a red dragon
    // (bit 20h) keeps its head, a spectre (bit 10h) is proof against poison.
    const auto darkness = opengold::test::installed_game_folder(darkness_game);
    if (darkness.empty())
    {
        return;
    }
    const auto content = load_original_content(darkness, darkness_game);
    const auto creature_at = [&content](int record) -> const original::Combatant &
    {
        return content.bestiary.at("MON1CHA.DAX:" + std::to_string(record));
    };
    check(std::ranges::find(creature_at(1).effects, 699, &original::Effect::code) !=
              creature_at(1).effects.end(),
          "The bulette rakes");
    check((creature_at(26).traits & original::trait::beheading_proof) &&
              (creature_at(53).traits & original::trait::poison_proof) &&
              !(creature_at(15).traits & original::trait::beheading_proof),
          "A red dragon keeps its head, a spectre is proof against poison, a hill giant neither");
}

// Pools of Darkness's AI never steps into a cloud that would harm it, with no
// save and whatever its movement (combatai.pas, AiCanStep): a fast monster
// keeps out of a cloudkill, one proof against poison walks into it.
void darkness_ai_shuns_clouds()
{
    using original::ClassSlot;
    const auto walks_in = [](int traits)
    {
        auto runner = victim(500);
        runner.level = 7;
        runner.movement = 12;
        runner.traits = traits;
        auto fight = arrange_darkness(
            {{"Mage", rules::Side::party, {1, 3}, caster(ClassSlot::magic_user, 9, {191})},
             {"Runner", rules::Side::opposition, {5, 3}, runner}},
            331);
        auto &session = *fight.session;
        cast_now(session, "Mage", 191,
                 [&]
                 {
                     return aim_at_cell(session, {3, 3});
                 });
        bool entered = false;
        play_until(
            session,
            [&](const std::string &actor)
            {
                return order(session, actor == "Runner" ? "quick" : "guard");
            },
            [&]
            {
                const auto cell = view_of(session.snapshot(), "Runner").cell;
                entered = entered || (cell.x >= 2 && cell.x <= 4 && cell.y >= 2 && cell.y <= 4);
                return entered || logged(session, "The air clears a little.") > 0 ||
                       session.snapshot().round > 8;
            });
        return entered;
    };
    check(!walks_in(0), "A monster of movement 12 never steps into the cloudkill");
    check(walks_in(original::trait::poison_proof), "One proof against poison walks into it");
}

// Pools of Darkness's own clouds (fxengine.pas, ConsiderTerrainEffects): a
// cloudkill spares one proof against poison and harms one of more than 6 Hit
// Dice for 1d10; a stinking cloud spares one proof against poison, and one
// that saves coughs for 1d4+1 rounds.
void darkness_clouds_spare_the_poison_proof()
{
    using original::ClassSlot;
    const auto foe = [](int level, int traits)
    {
        auto c = victim(100);
        c.level = level;
        c.traits = traits;
        return c;
    };
    auto deadly = arrange_darkness(
        {{"Mage", rules::Side::party, {1, 3}, caster(ClassSlot::magic_user, 9, {191})},
         {"Weak", rules::Side::opposition, {4, 2}, foe(3, 0)},
         {"Proof", rules::Side::opposition, {4, 3}, foe(3, original::trait::poison_proof)},
         {"Strong", rules::Side::opposition, {4, 4}, foe(9, 0)}},
        337);
    auto &session = *deadly.session;
    cast_now(session, "Mage", 191,
             [&]
             {
                 return aim_at_cell(session, {3, 3});
             });
    const auto snapshot = session.snapshot();
    check(view_of(snapshot, "Weak").status == "dead", "A cloudkill kills one of 3 Hit Dice");
    check(view_of(snapshot, "Proof").status != "dead" &&
              view_of(snapshot, "Proof").hit_points == 100,
          "It spares one proof against poison");
    const int strong = view_of(snapshot, "Strong").hit_points;
    check(view_of(snapshot, "Strong").status != "dead" && strong < 100 && strong >= 90,
          "One of 9 Hit Dice takes 1d10");

    auto sure = foe(3, 0);
    sure.saving_throws = {2, 2, 2, 2, 2};
    auto stench = arrange_darkness(
        {{"Mage", rules::Side::party, {1, 3}, caster(ClassSlot::magic_user, 9, {34})},
         {"Saver", rules::Side::opposition, {4, 3}, sure},
         {"Proof", rules::Side::opposition, {4, 2}, foe(3, original::trait::poison_proof)}},
        339);
    auto &smelly = *stench.session;
    cast_now(smelly, "Mage", 34,
             [&]
             {
                 return aim_at_cell(smelly, {3, 2});
             });
    check(logged(smelly, "{name} is affected by {spell}.") == 1,
          "A stinking cloud takes only the one not proof against poison");
}

void later_cloudkill_uses_each_occupant_once()
{
    for (const auto game :
         {GoldBoxGame::pools_of_darkness, GoldBoxGame::treasures_of_the_savage_frontier,
          GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::unlimited_adventures})
    {
        const auto target = [&](int hd, bool proof)
        {
            por::CharacterRecord record;
            record.game = game;
            record.highest_level_raw = static_cast<std::uint8_t>(hd);
            record.target_flags = proof ? 0x10 : 0;
            auto creature = victim(100);
            const auto native = original::combatant_from_record(record);
            creature.traits = native.traits;
            creature.level = hd;
            creature.saving_throws[0] = 10;
            return creature;
        };
        std::set<std::pair<int, bool>> saves;
        for (unsigned seed = 1; seed <= 64 && saves.size() < 4; ++seed)
        {
            auto fight =
                arrange({{"Caster",
                          rules::Side::party,
                          {1, 3},
                          caster(original::ClassSlot::magic_user, 12, {191})},
                         {"Large", rules::Side::opposition, {3, 3}, target(7, false)},
                         {"Immune", rules::Side::opposition, {2, 2}, target(4, true)},
                         {"Five", rules::Side::opposition, {2, 3}, target(5, false)},
                         {"Six", rules::Side::opposition, {2, 4}, target(6, false)},
                         {"Outside", rules::Side::opposition, {5, 3}, target(4, false)},
                         {"Weak", rules::Side::opposition, {3, 2}, target(4, false)},
                         {"Immune giant", rules::Side::opposition, {4, 2}, target(7, true)}},
                        seed, {}, 100, game, false, false,
                        [](rules::Encounter &encounter)
                        {
                            encounter.participants[1].footprint = {2, 2};
                        });
            auto &session = *fight.session;
            until_turn_of(session, "Caster");
            auto forecast = session.area_outlook(id_of(session, "Caster"), 191, {3, 3});
            check(forecast &&
                      near(expected_loss(outlook_for(*forecast, id_of(session, "Large"))), 5.5),
                  "Forecast gives the whole large icon one 1d10 exposure");
            check(session.submit(*cast_command(session, 191)), "Cloudkill begins");
            auto aim = aim_at_cell(session, {3, 3});
            if (!aim)
            {
                until_turn_of(session, "Caster");
                aim = aim_at_cell(session, {3, 3});
            }
            check(aim.has_value(), "Cloudkill takes its aim in " + std::string(game_title(game)) +
                                       " seed " + std::to_string(seed));
            std::vector<RolledDie> rolls;
            {
                DiceTally tally(rolls);
                check(session.submit(*aim), "The cloud is placed");
            }
            const auto state = session.snapshot();
            const auto damage = std::ranges::find(rolls, 10, &RolledDie::sides);
            check(damage != rolls.end() && std::ranges::count(rolls, 10, &RolledDie::sides) == 1 &&
                      view_of(state, "Large").hit_points == 100 - damage->result,
                  "Four occupied cloud cells cause one exact damage roll");
            check(view_of(state, "Immune").hit_points == 100 &&
                      view_of(state, "Immune giant").hit_points == 100 &&
                      view_of(state, "Outside").hit_points == 100 && view_of(state, "Weak").dead,
                  "Native poison immunity applies before hit dice or saving throws");
            std::vector<int> save_rolls;
            for (const auto &roll : rolls)
            {
                if (roll.sides == 20)
                {
                    save_rolls.push_back(roll.result);
                }
            }
            check(save_rolls.size() >= 2 && view_of(state, "Six").dead == (save_rolls[0] < 10) &&
                      view_of(state, "Five").dead == (save_rolls[1] < 14),
                  "Clockwise first exposure gives the southwest six-HD target the first save");
            for (const auto &[name, hd] : {std::pair{"Five", 5}, std::pair{"Six", 6}})
            {
                saves.emplace(hd, view_of(state, name).dead);
            }
            auto restored = fight.module->restore(session.save());
            const auto wait = session.legal_commands().front();
            check(restored->submit(wait) == session.submit(wait) &&
                      restored->save() == session.save(),
                  "Cloud coverage and subsequent dice survive a mid-cloud save");
        }
        check(saves.size() == 4, "Both the five and six HD targets can save or die");
    }
}

// Pools of Darkness's Fear (magic.pas, SpellFear) sends one that fails its
// save running only while the fright lasts, a round a caster level: its
// EffFear ends the flight as the effect goes (effhndlr.pas). Its dragons'
// fear makes no one run (darkness_monsters_fight_by_their_effects).
void darkness_fear_ends_with_the_fright()
{
    using original::ClassSlot;
    auto rooted = victim(500);
    rooted.saving_throws = {20, 20, 20, 20, 20};
    rooted.movement = 0;
    auto fight = arrange_darkness(
        {{"Mage", rules::Side::party, {1, 3}, caster(ClassSlot::magic_user, 7, {184})},
         {"Ogre", rules::Side::opposition, {3, 3}, rooted}},
        341);
    auto &session = *fight.session;
    cast_now(session, "Mage", 184,
             [&]
             {
                 return aim_at_cell(session, {3, 3});
             });
    check(view_of(session.snapshot(), "Ogre").panicked, "One that fails its save runs in terror");
    const auto cast_round = session.snapshot().round;
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round > cast_round + 1;
        });
    check(view_of(session.snapshot(), "Ogre").panicked,
          "It still runs at its next turn, the fright not over");
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round > cast_round + 9;
        });
    check(!view_of(session.snapshot(), "Ogre").panicked, "Its flight ends with the fright");
}

// Pools of Darkness's beholders fire their rays (its 117; cbtacts.pas,
// AttackEyeRays, which its AI runs as its move begins, combatai.pas,
// AiMoveAttack): as the kit's, up to four tries a turn at the enemy it locks
// onto, each power once a turn, a ray within its distance.
void darkness_beholder_fires_its_rays()
{
    const auto eyes = original::canonical_effect(117, darkness_game);
    check(eyes == 717, "Pools of Darkness's 117 is the kit's eye rays");
    const auto beholder = special({{eyes, 0, 255, false}}, 60);
    auto near = arrange_darkness({{"Fighter", rules::Side::party, {2, 3}, victim(500)},
                                  {"Beholder", rules::Side::opposition, {0, 3}, beholder}},
                                 265);
    until_turn_of(*near.session, "Beholder");
    near.session->submit(order(*near.session, "quick"));
    check(logged(*near.session, "{name} fires a disintegrating ray.") == 1,
          "Within 2 squares a beholder's first ray is the disintegrating one");

    auto sure = victim(500);
    sure.saving_throws = {2, 2, 2, 2, 2};
    auto far = arrange_darkness({{"Fighter", rules::Side::party, {3, 3}, sure},
                                 {"Beholder", rules::Side::opposition, {0, 3}, beholder}},
                                269);
    until_turn_of(*far.session, "Beholder");
    far.session->submit(order(*far.session, "quick"));
    const auto fired = [&](std::string_view ray)
    {
        return logged(*far.session, std::string("{name} fires a ") + std::string(ray) + " ray.");
    };
    check(fired("disintegrating") == 0 && fired("petrifying") == 1 && fired("death") == 1 &&
              fired("wounding") == 1 &&
              view_of(far.session->snapshot(), "Fighter").hit_points < 500,
          "At 3 squares a beholder fires the stone, death and wounding rays, each once a turn");
}

} // namespace

void run_darkness_tests()
{
    native_summoning_reserves();
    darkness_spells_fight();
    darkness_effects_take_their_own_numbers();
    darkness_records_fight_by_their_effects();
    darkness_monsters_fight_by_their_effects();
    darkness_kalistes_strikes_with_six_weapons();
    darkness_dragons_breathe_and_spiders_gaze();
    darkness_gazes_work_with_the_option_on();
    darkness_holds_no_monster();
    darkness_blades_and_the_bulette_strike();
    darkness_ai_shuns_clouds();
    darkness_clouds_spare_the_poison_proof();
    later_cloudkill_uses_each_occupant_once();
    darkness_beholder_fires_its_rays();
    darkness_fear_ends_with_the_fright();
}

} // namespace combat_tests
