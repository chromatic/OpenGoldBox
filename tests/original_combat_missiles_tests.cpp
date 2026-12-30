// Original rules combat, missiles and flight: ammunition, morale, fleeing.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

// A missile weapon shoots what it sees within its range, with no penalty for
// distance (the user, 2026-11-12), but not with an enemy next to it; it cannot
// guard (cbtacts.pas, AimTargetMenu; combat.pas, DoneMenu).
void missiles_shoot_what_they_see()
{
    const auto can_shoot = [](rules::Cell target, const std::vector<rules::Cell> &walls)
    {
        auto fight = arrange({{"Archer", rules::Side::party, {0, 3}, archer(10)},
                              {"Ogre", rules::Side::opposition, target, creature(1000, 0)}},
                             21, walls);
        until_turn_of(*fight.session, "Archer");
        check(!offered(*fight.session, "guard"), "An archer cannot guard");
        return offered(*fight.session, "ranged", "Ogre").has_value();
    };
    check(can_shoot({7, 3}, {}), "7 squares away is within a range of 7");
    check(can_shoot({6, 6}, {}), "6 across and 3 down counts 7");
    check(!can_shoot({7, 6}, {}), "7 across and 3 down counts 8, out of range");
    check(!can_shoot({7, 3}, {{3, 3}}), "A wall between blocks the shot");
    auto fight = arrange({{"Archer", rules::Side::party, {0, 3}, archer(10)},
                          {"Kobold", rules::Side::opposition, {1, 3}, creature(1000, 0)},
                          {"Ogre", rules::Side::opposition, {5, 3}, creature(1000, 0)}},
                         21);
    until_turn_of(*fight.session, "Archer");
    check(!offered(*fight.session, "ranged") && !offered(*fight.session, "melee"),
          "With a kobold next to it the archer neither shoots nor strikes");
}

void installed_launchers_fire_without_ammunition(GoldBoxGame game)
{
    namespace bit = por::item_property;
    const auto folder = test::installed_game_folder(game);
    if (folder.empty())
    {
        return;
    }
    const auto content = load_original_content(folder, game);
    // Use actual shop, treasure and monster item records, with each game's
    // native item templates and its independently numbered ammunition slots.
    std::map<unsigned, por::ItemRecord> items;
    for (const auto &file : std::filesystem::directory_iterator(folder))
    {
        const auto name = file.path().filename().string();
        if (!name.ends_with(".DAX") || !(name.starts_with("ITEM") || name.ends_with("ITM.DAX")))
        {
            continue;
        }
        std::ifstream stream(file.path(), std::ios::binary);
        const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(stream), {}};
        for (const auto &record : decode_dax_archive(bytes).records)
        {
            if (const auto decoded = por::decode_items(record.bytes, game))
            {
                for (const auto &item : *decoded)
                {
                    items.try_emplace(item.type, item);
                }
            }
        }
    }
    if (game == GoldBoxGame::death_knights_of_krynn || game == GoldBoxGame::dark_queen_of_krynn)
    {
        for (const auto &[id, equipment] : load_item_definitions(folder, game))
        {
            items.try_emplace(equipment.stored.type, equipment.stored);
        }
    }
    if (game == GoldBoxGame::champions_of_krynn || game == GoldBoxGame::death_knights_of_krynn)
    {
        // Both games' treasure and monster lists carry bows and arrows.
        // Where a crossbow or quarrel has no reward record, build its plain
        // inventory record against that game's installed ITEMS definition.
        for (const std::uint8_t type : {std::uint8_t{12}, std::uint8_t{27}})
        {
            por::ItemRecord item;
            item.type = item.raw[46] = type;
            items.try_emplace(type, item);
        }
    }
    const bool early = game == GoldBoxGame::pool_of_radiance ||
                       game == GoldBoxGame::gateway_to_the_savage_frontier;
    const unsigned arrows = early ? 73 : 30, bolts = early ? 28 : 12;
    std::vector<unsigned> missiles{arrows, bolts};
    if (game == GoldBoxGame::treasures_of_the_savage_frontier ||
        (game == GoldBoxGame::dark_queen_of_krynn && items.contains(74)))
    {
        missiles.push_back(74);
    }
    for (const auto kind : missiles)
    {
        const auto matches = [&](const auto &entry)
        {
            const auto &type = content.item_types.at(entry.first);
            return type.worn_location == 0 && type.range > 1 && type.has(bit::fires_ammunition) &&
                   type.has(kind == arrows ? bit::fires_arrows : bit::fires_quarrels);
        };
        const auto launcher = std::ranges::find_if(items, matches);
        check(launcher != items.end() && items.contains(kind) &&
                  items.contains(kind == arrows ? bolts : arrows),
              std::string(game_title(game)) + " native launcher and ammunition type " +
                  std::to_string(kind));
        auto weapon = launcher->second;
        weapon.readied_raw = 1;
        auto record = kobold_record();
        record.game = game;
        record.max_hit_points = 40;
        const std::array gear{original::CarriedItem{weapon, content.item_types.at(weapon.type)}};
        const auto loaded = original::combatant_from_record(record, gear);
        check(loaded.missile && loaded.missile->loaded && loaded.missile->needs_no_ammunition,
              "The launcher is legal with only the weapon in the pack");
        auto supply = [&](rules::Encounter &encounter)
        {
            encounter.participants.front().inventory = {
                {101, por::original_item_key(weapon), 1, 0, "Launcher"}};
        };
        auto fight = arrange({{"Archer", rules::Side::party, {0, 3}, loaded},
                              {"Ogre", rules::Side::opposition, {2, 3}, creature(999, 0)}},
                             23, {}, 100, game, false, false, supply, content.item_types);
        auto &session = *fight.session;
        for (int round = 0; round < 3; ++round)
        {
            until_turn_of(session, "Archer");
            const auto shot = offered(session, "ranged", "Ogre");
            check(shot && session.submit(*shot), "Each round the native launcher can shoot");
            if (actor_name(session) == "Archer")
            {
                check(session.submit(order(session, "end")), "The archer can end the turn");
            }
        }
        check(view_of(session.snapshot(), "Archer").item_uses_left.empty(),
              "The weapon stays in hand and no equipment is spent");
    }
}

void enchanted_ammunition_runs_out_without_disabling_the_launcher()
{
    namespace bit = por::item_property;
    constexpr auto game = GoldBoxGame::pool_of_radiance;
    for (const bool crossbow : {false, true})
    {
        auto record = kobold_record();
        record.game = game;
        record.max_hit_points = 40;
        por::ItemRecord launcher;
        launcher.type = crossbow ? std::uint8_t{45} : std::uint8_t{42};
        launcher.magic_bonus = 1;
        launcher.readied_raw = 1;
        launcher.write_item_fields();
        por::ItemRecord ammo;
        ammo.type = crossbow ? std::uint8_t{28} : std::uint8_t{73};
        ammo.magic_bonus = 3;
        ammo.stack_size = 3;
        ammo.readied_raw = 1;
        ammo.write_item_fields();

        std::vector<por::ItemTemplate> types(74);
        auto &launcher_type = types[launcher.type];
        launcher_type.range = 8;
        launcher_type.rate_of_fire = 4;
        launcher_type.properties =
            static_cast<std::uint8_t>(bit::dexterity_missile | bit::fires_ammunition |
                                      (crossbow ? bit::fires_quarrels : bit::fires_arrows));
        launcher_type.small_medium_damage = {1, 6, 0};
        types[ammo.type].worn_location = 10;
        types[ammo.type].damage_type = 0x01;

        const std::array equipped{original::CarriedItem{launcher, launcher_type},
                                  original::CarriedItem{ammo, types[ammo.type]}};
        const auto enchanted = original::combatant_from_record(record, equipped);
        const auto ordinary = original::combatant_from_record(record, std::span(equipped).first(1));
        check(enchanted.missile && enchanted.missile->loaded &&
                  !enchanted.missile->needs_no_ammunition && enchanted.striker->plus == 3 &&
                  enchanted.thac0 == ordinary.thac0 - 3 &&
                  enchanted.attacks[0].modifier == ordinary.attacks[0].modifier + 3,
              "Readied enchanted shots add their bonus to the launcher");

        auto fight = arrange(
            {{"Archer", rules::Side::party, {0, 3}, enchanted},
             {"Ogre", rules::Side::opposition, {2, 3}, creature(999, 0)}},
            23, {}, 100, game, false, false,
            [&](rules::Encounter &encounter)
            {
                auto &participant = encounter.participants.front();
                participant.character_record = original::encode_fight_record(record);
                participant.inventory = {
                    {101, por::original_item_key(launcher), 1, 0, "Launcher"},
                    {102, por::original_item_key(ammo), 3, 1, "Enchanted shots"}};
            },
            types);
        auto &session = *fight.session;
        for (const unsigned remaining : {1U, 0U})
        {
            until_turn_of(session, "Archer");
            const auto shot = offered(session, "ranged", "Ogre");
            check(shot && session.submit(*shot), "The archer can fire the enchanted ammunition");
            const auto view = view_of(session.snapshot(), "Archer");
            check(
                std::ranges::find(view.item_uses_left, std::pair{std::uint64_t{102}, remaining}) !=
                    view.item_uses_left.end(),
                "Combat accounts for every enchanted shot by inventory ID");
        }
        until_turn_of(session, "Archer");
        const auto numbers = left_by_fight(session, "Archer");
        check(numbers.missile && numbers.missile->loaded && numbers.missile->needs_no_ammunition &&
                  numbers.striker == ordinary.striker && numbers.thac0 == ordinary.thac0 &&
                  numbers.attacks[0].modifier == ordinary.attacks[0].modifier,
              "The spent stack leaves the weapon's ordinary range and damage");
        const auto shot = offered(session, "ranged", "Ogre");
        check(shot && session.submit(*shot), "The same launcher still fires without a stack");
    }
}

// Each shot spends an arrow: 2 a round from 3 arrows, then 1, then none
// (cbtacts.pas, RecalcAttacksLeft and MakeAttack).
void shots_spend_ammunition()
{
    auto fight = arrange({{"Archer", rules::Side::party, {0, 3}, archer(3)},
                          {"Ogre", rules::Side::opposition, {5, 3}, creature(1000, 0)}},
                         23);
    auto &session = *fight.session;
    std::vector<int> volleys;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Archer")
            {
                if (const auto shot = offered(session, "ranged", "Ogre"))
                {
                    const int before =
                        logged(session, "{attacker} hits {name} for {damage}.", "Archer") +
                        logged(session, "{attacker} misses {name}.", "Archer");
                    session.submit(*shot);
                    volleys.push_back(
                        logged(session, "{attacker} hits {name} for {damage}.", "Archer") +
                        logged(session, "{attacker} misses {name}.", "Archer") - before);
                    return order(session, "end");
                }
                volleys.push_back(0);
            }
            return order(session, "end");
        },
        [&]
        {
            return !volleys.empty() && volleys.back() == 0;
        },
        60);
    check(volleys == std::vector<int>{2, 1, 0}, "Two arrows, then the last, then none");
}

// A thrown dagger strikes next to an enemy as in melee and keeps it; thrown,
// its single dagger is gone and its thrower fights empty-handed.
void a_thrown_weapon_leaves_the_hand()
{
    auto thrower = creature(50);
    thrower.thac0 = 15;
    thrower.attacks[0] = {2, 1, 4, 1};
    original::Missile dagger;
    dagger.range = 3;
    dagger.thrown = dagger.throwable = dagger.loaded = true;
    dagger.empty_handed_thac0 = 16;
    dagger.empty_handed_attack = {2, 1, 2, 0};
    thrower.missile = dagger;
    auto fight = arrange({{"Thrower", rules::Side::party, {0, 3}, thrower},
                          {"Kobold", rules::Side::opposition, {1, 3}, creature(1000, 0)},
                          {"Ogre", rules::Side::opposition, {3, 3}, creature(1000, 0)}},
                         29);
    auto &session = *fight.session;
    until_turn_of(session, "Thrower");
    check(offered(session, "melee", "Kobold").has_value() &&
              offered(session, "throw", "Ogre").has_value() && offered(session, "guard"),
          "A dagger strikes the kobold next to it, can be thrown at the ogre, and guards");
    session.submit(order(session, "throw", "Ogre"));
    until_turn_of(session, "Thrower");
    check(!offered(session, "throw", "Ogre") && offered(session, "melee", "Kobold"),
          "Thrown, the dagger is gone; empty-handed, its thrower still strikes in melee");
    const auto restored = fight.module->restore(session.save());
    check(!offered(*restored, "throw", "Ogre"), "A saved fight remembers the dagger is gone");
}

// What happens at the shaken monster's first turn, the fighter ending its own.
std::string monster_turn(const original::Combatant &monster, unsigned morale = 50,
                         GoldBoxGame game = GoldBoxGame::pool_of_radiance, int enemy_speed = 12)
{
    auto fighter = creature(50);
    fighter.movement = enemy_speed;
    auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, fighter},
                          {"Monster", rules::Side::opposition, {5, 3}, monster}},
                         31, {}, morale, game);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return actor_name(session) == "Monster" ||
                   session.snapshot().outcome != rules::Outcome::ongoing;
        });
    const auto state = session.snapshot();
    const auto &view = view_of(state, "Monster");
    if (view.panicked)
    {
        return "flees";
    }
    if (view.surrendered)
    {
        check(view.hit_points == 0, "One that gives up has no Hit Points left");
        play_until(
            session,
            [&](const std::string &)
            {
                return order(session, "end");
            },
            [&]
            {
                return session.snapshot().outcome != rules::Outcome::ongoing;
            });
        check(session.snapshot().outcome == rules::Outcome::victory,
              "As the round ends, its side has lost");
        return "surrenders";
    }
    const auto copy = fight.module->restore(session.save());
    const auto commands = session.legal_commands();
    check(!commands.empty() && session.submit(commands.front()) && copy->submit(commands.front()) &&
              session.save() == copy->save(),
          "A fighter that held morale has the same next action and random state after reloading");
    return "fights";
}

// Morale (combatai.pas, CheckMorale): a monster holds while its morale is at
// least the share of Hit Points it has lost, or its side's Hit Points left are
// at least 100 less the encounter's morale. Broken, it runs when no enemy is
// faster, gives up when its Intelligence is 6 or more, and fights on otherwise.
void morale_breaks()
{
    check(monster_turn(shaken(12, 10)) == "flees", "No enemy faster: it flees in panic");
    check(monster_turn(shaken(6, 10)) == "surrenders", "Slower and clever: it surrenders");
    check(monster_turn(shaken(6, 3)) == "fights", "Slower and dull: it fights on");
    check(monster_turn(shaken(6, 10), 100) == "fights", "An encounter of morale 100 never breaks");
    constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
    for (const int intelligence : {1, 2, 3})
    {
        check(monster_turn(shaken(12, intelligence), 50, gateway) ==
                  (intelligence >= 3 ? "flees" : "fights"),
              "Gateway requires Intelligence 3 for ordinary panic even at sufficient speed");
        check(monster_turn(shaken(6, intelligence), 50, gateway) == "fights",
              "A slower Gateway creature with Intelligence 1–3 keeps fighting");
    }
    check(monster_turn(shaken(12, 2)) == "flees", "Pool permits ordinary flight at Intelligence 2");
    check(monster_turn(shaken(6, 6), 50, gateway) == "surrenders",
          "A slower, intelligent Gateway opponent can still surrender");
    const auto folder = opengold::test::installed_game_folder(gateway);
    if (!folder.empty())
    {
        const auto content = load_original_content(folder, gateway);
        for (const auto &[key, intelligence] :
             {std::pair{"MON3CHA.DAX:12", 2}, {"MON3CHA.DAX:18", 1}})
        {
            auto native = content.bestiary.at(key);
            check(
                native.intelligence == intelligence && native.movement > 0,
                "The installed skeletal fighter and zombie have their native Intelligence and movement");
            native.morale = 0x80;
            native.hit_points = 1;
            check(monster_turn(native, 0, gateway, native.movement) == "fights",
                  "Gateway's low-Intelligence undead hold their ground after an ordinary failure");
        }
    }
    auto steady = shaken(6, 10);
    steady.morale = 0x80 + 40;
    check(monster_turn(steady) == "fights", "Morale 80 holds with 75 lost");
    auto character = shaken(6, 10);
    character.morale = 0;
    check(monster_turn(character) == "fights", "A player's character never checks");
}

// Fleeing off the field (cbtacts.pas, AttemptFlee): it gets away with more
// movement than the fastest enemy and is blocked with less; with no one of its
// party left, the party has fled (postcbt.pas, DetermineCombatResults).
void fleeing_off_the_field()
{
    const auto flee = [](int enemy_movement)
    {
        auto runner = creature(20);
        auto ogre = creature(1000, 0);
        ogre.movement = enemy_movement;
        auto fallen = creature(5);
        fallen.hit_points = 0;
        auto fight = arrange({{"Runner", rules::Side::party, {0, 3}, runner},
                              {"Fallen", rules::Side::party, {0, 5}, fallen},
                              {"Ogre", rules::Side::opposition, {6, 3}, ogre}},
                             37);
        auto &session = *fight.session;
        until_turn_of(session, "Runner");
        const auto step = offered(session, "flee");
        check(step && !session.snapshot().battlefield.contains(step->destination),
              "On the edge it is offered a step off the field");
        session.submit(*step);
        // A fight ends as its round ends (combat.pas, EndOfRound).
        const auto round = session.snapshot().round;
        play_until(
            session,
            [&](const std::string &)
            {
                return order(session, "end");
            },
            [&]
            {
                return session.snapshot().round > round;
            });
        return session.snapshot();
    };
    const auto away = flee(6);
    check(view_of(away, "Runner").fled && away.outcome == rules::Outcome::fled,
          "Faster than the ogre it gets away, and the party has fled");
    const auto blocked = flee(15);
    check(!view_of(blocked, "Runner").fled && blocked.outcome == rules::Outcome::ongoing,
          "Slower than the ogre its escape is blocked");
    // A hired NPC, which the computer commands, runs off when its morale
    // breaks; its getting away does not save a party whose own are down.
    auto hired = creature(20);
    hired.hit_points = 2;
    hired.morale = 0x80 + 30;
    hired.movement = 12;
    auto slow_ogre = creature(1000, 0);
    slow_ogre.movement = 3;
    auto fallen = creature(5);
    fallen.hit_points = 0;
    auto routed = arrange({{"Runner", rules::Side::party, {0, 3}, hired},
                           {"Fallen", rules::Side::party, {0, 5}, fallen},
                           {"Ogre", rules::Side::opposition, {6, 3}, slow_ogre}},
                          37);
    all_quick(
        *routed.session,
        [&]
        {
            return routed.session->snapshot().outcome != rules::Outcome::ongoing;
        },
        10);
    check(view_of(routed.session->snapshot(), "Runner").fled &&
              routed.session->snapshot().outcome == rules::Outcome::defeat,
          "A hired NPC whose morale breaks runs off, and does not save the party");
    auto fight = arrange({{"Runner", rules::Side::party, {3, 3}, creature(20)},
                          {"Ogre", rules::Side::opposition, {6, 3}, creature(1000, 0)}},
                         37);
    until_turn_of(*fight.session, "Runner");
    check(!offered(*fight.session, "flee"), "Away from the edge there is no fleeing");
}

void gateway_escape_records_the_exit()
{
    const std::array edges{rules::Cell{3, 0}, rules::Cell{7, 3}, rules::Cell{3, 7},
                           rules::Cell{0, 3}};
    for (unsigned side = 0; side < edges.size(); ++side)
    {
        auto runner = creature(30);
        runner.movement = 12;
        auto sentry = creature(100, 0);
        sentry.movement = 0;
        auto fight = arrange({{"Runner", rules::Side::party, edges[side], runner},
                              {"Sentry", rules::Side::opposition, {4, 4}, sentry}},
                             37, {}, 100, GoldBoxGame::gateway_to_the_savage_frontier, false, false,
                             [](rules::Encounter &encounter)
                             {
                                 encounter.escape_ends_fight = true;
                             });
        auto &session = *fight.session;
        until_turn_of(session, "Runner");
        const auto leave = offered(session, "flee");
        check(leave && session.submit(*leave), "Gateway offers escape from this edge");
        const auto result = session.snapshot();
        check(result.outcome == rules::Outcome::fled && result.escape_side == side &&
                  view_of(result, "Sentry").fled && view_of(result, "Sentry").hit_points == 100,
              "Escape records the actual exit and leaves the living sentry behind");
    }
}

void movement_previews_use_actual_attack_offers()
{
    auto fight = arrange({{"Walker", rules::Side::party, {1, 3}, creature(30)},
                          {"Sentry", rules::Side::opposition, {3, 3}, creature(100, 0)}},
                         37);
    auto &session = *fight.session;
    until_turn_of(session, "Walker");
    const auto saved = session.save();
    const auto moves = session.move_previews();
    const auto near = std::ranges::find(moves, rules::Cell{2, 3}, &rules::MovePreview::destination);
    const auto far = std::ranges::find(moves, rules::Cell{0, 3}, &rules::MovePreview::destination);
    check(near != moves.end() && far != moves.end() && near->can_attack && !far->can_attack,
          "A preview predicts the melee offer from the adjacent square only");
    check(session.save() == saved, "Previewing does not move the fighter or spend an action");
    const auto step = offered(session, "move", {}, near->destination);
    check(step && session.submit(*step) && offered(session, "melee", "Sentry").has_value(),
          "Taking the previewed move offers melee against the sentry");
}

void movement_previews_include_legal_bow_shots()
{
    auto walker = archer(3);
    walker.movement = 1;
    const rules::Cell destination{2, 3};
    const auto run = [&](std::vector<rules::Cell> walls, bool can_shoot)
    {
        auto fight = arrange({{"Archer", rules::Side::party, {1, 3}, walker},
                              {"Sentry", rules::Side::opposition, {5, 3}, creature(100, 0)}},
                             37, walls);
        auto &session = *fight.session;
        until_turn_of(session, "Archer");
        const auto moves = session.move_previews();
        const auto marker = std::ranges::find(moves, destination, &rules::MovePreview::destination);
        check(marker != moves.end() && marker->can_attack == can_shoot,
              "The reachable non-adjacent square is green only with a clear shot");
        const auto step = offered(session, "move", {}, destination);
        check(step && session.submit(*step) &&
                  offered(session, "ranged", "Sentry").has_value() == can_shoot,
              "Spending the last step leaves the same bow offer promised by the marker");
    };
    run({}, true);
    run({{3, 3}}, false);
}

// A fight saved with a monster in panic goes on as it would have.
void a_panic_survives_a_save()
{
    auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, creature(50)},
                          {"Monster", rules::Side::opposition, {5, 3}, shaken(12, 10)}},
                         41, {}, 50);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return view_of(session.snapshot(), "Monster").panicked;
        });
    const auto checkpoint = session.save();
    const auto restored = fight.module->restore(checkpoint);
    check(restored->save() == checkpoint && view_of(restored->snapshot(), "Monster").panicked,
          "The panic and the encounter's morale are saved");
}

// A monster's effects come from its record (MONnSPC), code 0 being none, and
// a readied ring's save bonus adds to its saving throws (charhlp.pas, RecalcStats).
void effects_come_from_the_record()
{
    por::EffectRecord paralysis;
    paralysis.code = 68;
    por::EffectRecord none;
    por::EffectRecord timed;
    timed.code = 52;
    timed.duration_raw = 3;
    timed.data = 12;
    const std::vector<por::EffectRecord> effects{paralysis, none, timed};
    por::ItemTemplate ring_type;
    ring_type.worn_location = 9;
    ring_type.protection_raw = 0x80;
    por::ItemRecord ring;
    ring.readied_raw = 1;
    ring.magic_bonus = 1;
    ring.save_bonus = 1;
    const std::vector<original::CarriedItem> carried{{ring, ring_type}};
    const auto ghoul = original::combatant_from_record(kobold_record(), carried, effects);
    check(ghoul.effects == std::vector<original::Effect>{{68, 0, 0, false}, {52, 3, 12, false}},
          "The record's effects, without the empty one");
    check(ghoul.save_bonus == 1, "A ring of protection +1 adds 1 to saving throws");
    check(original::Combatant::decode(ghoul.encode()) == ghoul, "Effects survive the encoding");
}

} // namespace

void run_missiles_tests()
{
    for (auto title :
         {GoldBoxGame::champions_of_krynn, GoldBoxGame::death_knights_of_krynn,
          GoldBoxGame::treasures_of_the_savage_frontier, GoldBoxGame::pool_of_radiance,
          GoldBoxGame::gateway_to_the_savage_frontier, GoldBoxGame::dark_queen_of_krynn})
    {
        installed_launchers_fire_without_ammunition(title);
    }
    missiles_shoot_what_they_see();
    shots_spend_ammunition();
    enchanted_ammunition_runs_out_without_disabling_the_launcher();
    a_thrown_weapon_leaves_the_hand();
    morale_breaks();
    fleeing_off_the_field();
    gateway_escape_records_the_exit();
    movement_previews_use_actual_attack_offers();
    movement_previews_include_legal_bow_shots();
    a_panic_survives_a_save();
    effects_come_from_the_record();
}

} // namespace combat_tests
