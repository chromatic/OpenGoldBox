// Original rules combat, turning undead and leading allied creatures.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

void dark_queen_stone_to_flesh_checks_the_targets_live_equipment()
{
    const auto game = GoldBoxGame::dark_queen_of_krynn;
    const auto folder = test::installed_game_folder(game);
    if (folder.empty())
    {
        return;
    }
    std::ifstream file(folder / "DISK1/ITEM.DAT", std::ios::binary);
    const std::vector<std::uint8_t> data{std::istreambuf_iterator<char>(file), {}};
    const auto item = dark_queen::decode_items(data)->at(218);
    const auto content = load_original_content(folder, game);
    for (const int equipped : {-1, 0})
    {
        auto record = kobold_record();
        record.game = game;
        record.item_limit = 255;
        record.max_hit_points = 100;
        auto fight = arrange(
            {{"Mage",
              rules::Side::party,
              {0, 3},
              caster(original::ClassSlot::magic_user, 17, {313})},
             {"Statue", rules::Side::party, {1, 3}, victim(100)},
             {"Ogre", rules::Side::opposition, {6, 3}, victim(100)}},
            282, {}, 100, game, false, false,
            [&](rules::Encounter &encounter)
            {
                auto &target = encounter.participants[1];
                target.character_record = original::encode_fight_record(record);
                target.inventory.push_back(
                    {7, por::original_item_key(item), 1, equipped, "Eyes of Petrification"});
                target.state =
                    rules::VitalState{0, false, {}, std::string(original::stoned_description)};
            },
            content.item_types);
        fight.session = fight.module->restore(fight.session->save());
        cast_now(*fight.session, "Mage", 313,
                 [&]
                 {
                     return aim_at(*fight.session, "Statue");
                 });
        const auto statue = view_of(fight.session->snapshot(), "Statue");
        check((statue.status == "stoned") == (equipped >= 0) &&
                  statue.hit_points == (equipped >= 0 ? 0 : 1) &&
                  logged(*fight.session, equipped >= 0 ? "{name} is unaffected."
                                                       : "{name} is no longer a statue.") == 1,
              "Restored combat checks the target's actual ready slot for the Eyes");
    }
}

// Pools of Darkness's turning (cbtacts.pas, CombatTurnUndead; combat.pas,
// CombatMenu; combatai.pas, TurnUndeadAi): a paladin turns from level 3; each
// member tries as often as the fight's LOAD MONSTERs brought undead; the
// highest undead in sight comes first and a failure goes on to the levels
// below; one turned leaves the field at once; the area's penalty takes off
// the turning column (rules::Encounter::turning_tries, turning_penalty).
void later_games_turn_undead_their_own_way(GoldBoxGame game)
{
    using original::ClassSlot;
    const auto turning =
        [game](const std::vector<Placed> &placed, std::uint64_t seed, int tries, int penalty = 0)
    {
        return arrange(placed, seed, {}, 100, game, false, false,
                       [tries, penalty](rules::Encounter &encounter)
                       {
                           encounter.turning_tries = tries;
                           encounter.turning_penalty = penalty;
                       });
    };
    auto young = turning({{"Squire", rules::Side::party, {1, 3}, paladin(2)},
                          {"Skeleton", rules::Side::opposition, {5, 3}, undead(1)}},
                         67, 1);
    until_turn_of(*young.session, "Squire");
    check(!offered(*young.session, "turn"), "A paladin of level 2 cannot turn undead");

    // A paladin of level 5 turns at a cleric's level 3; the fight loaded
    // undead twice, so it tries twice.
    auto knight = turning({{"Knight", rules::Side::party, {1, 3}, paladin(5)},
                           {"Wight", rules::Side::opposition, {5, 3}, undead(9)},
                           {"Wight 2", rules::Side::opposition, {5, 5}, undead(9)}},
                          67, 2);
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        knight.session = knight.module->restore(knight.session->save());
        auto &tries = *knight.session;
        until_turn_of(tries, "Knight");
        check(offered(tries, "turn").has_value(), "A paladin of level 5 may turn undead twice");
        tries.submit(order(tries, "turn"));
    }
    auto &tries = *knight.session;
    until_turn_of(tries, "Knight");
    check(!offered(tries, "turn"), "Each member tries as often as the fight loaded undead");
    check(logged(tries, "{name} turns undead.") == 2, "The knight tried twice");

    // A skeleton turned leaves the field at once.
    auto rout = turning({{"Cleric", rules::Side::party, {1, 3}, cleric(4)},
                         {"Skeleton", rules::Side::opposition, {5, 3}, undead(1)}},
                        67, 1);
    until_turn_of(*rout.session, "Cleric");
    rout.session->submit(order(*rout.session, "turn"));
    check(logged(*rout.session, "{name} is turned.") == 1 &&
              view_of(rout.session->snapshot(), "Skeleton").fled,
          "A turned skeleton leaves the field at once");

    // The vampire, the highest, is tried before the skeleton; failing it,
    // the attempt goes on to the skeleton, which a level-8 cleric destroys.
    bool vampire_first = false, failure_goes_on = false;
    for (std::uint64_t seed = 1; seed < 80 && !(vampire_first && failure_goes_on); ++seed)
    {
        auto fight = turning({{"Cleric", rules::Side::party, {1, 3}, cleric(8)},
                              {"Skeleton", rules::Side::opposition, {5, 2}, undead(1)},
                              {"Vampire", rules::Side::opposition, {5, 4}, undead(10)}},
                             seed, 1);
        auto &session = *fight.session;
        until_turn_of(session, "Cleric");
        session.submit(order(session, "turn"));
        std::vector<std::string> affected;
        for (const auto &entry : session.snapshot().log_entries)
        {
            const auto &source = entry.message.source;
            if (source == "{name} is turned." || source == "{name} is destroyed.")
            {
                affected.push_back(entry.message.arguments.front().value);
            }
        }
        vampire_first =
            vampire_first || affected == std::vector<std::string>{"Vampire", "Skeleton"};
        failure_goes_on = failure_goes_on || affected == std::vector<std::string>{"Skeleton"};
    }
    check(vampire_first, "The highest undead comes first");
    check(failure_goes_on, "A failure goes on to the undead below");

    // The area's penalty can leave no column to turn with.
    auto cursed = turning({{"Cleric", rules::Side::party, {1, 3}, cleric(8)},
                           {"Skeleton", rules::Side::opposition, {5, 3}, undead(1)}},
                          67, 1, 20);
    until_turn_of(*cursed.session, "Cleric");
    cursed.session->submit(order(*cursed.session, "turn"));
    check(logged(*cursed.session, "Nothing happens.") == 1 &&
              view_of(cursed.session->snapshot(), "Skeleton").status.empty(),
          "Where the area's penalty passes the column, no undead turns");

    // With no undead loaded no one may turn; a paladin on Quick turns them.
    auto none = turning({{"Cleric", rules::Side::party, {1, 3}, cleric(8)},
                         {"Skeleton", rules::Side::opposition, {5, 3}, undead(1)}},
                        67, 0);
    until_turn_of(*none.session, "Cleric");
    check(!offered(*none.session, "turn"), "A fight that loaded no undead offers no turning");
    auto quick = turning({{"Knight", rules::Side::party, {1, 3}, paladin(10)},
                          {"Skeleton", rules::Side::opposition, {5, 3}, undead(1)}},
                         193, 1);
    until_turn_of(*quick.session, "Knight");
    quick.session->submit(order(*quick.session, "quick"));
    check(logged(*quick.session, "{name} turns undead.") == 1,
          "A paladin on Quick turns undead in sight");
}

void gateway_turning_uses_the_active_cleric_or_paladin()
{
    const auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
    auto encounter = [&](original::Combatant pc, unsigned seed, GoldBoxGame title)
    {
        auto fight = arrange({{"Hero", rules::Side::party, {1, 3}, pc},
                              {"Skeleton", rules::Side::opposition, {5, 3}, undead(1)},
                              {"Guard", rules::Side::opposition, {6, 5}, victim()}},
                             seed, {}, 100, title);
        until_turn_of(*fight.session, "Hero");
        return fight;
    };
    for (const auto &pc : {victim(), paladin(2)})
    {
        check(!offered(*encounter(pc, 42, gateway).session, "turn"),
              "Gateway requires an active cleric or at least a third-level paladin");
    }
    const auto pool = GoldBoxGame::pool_of_radiance;
    check(!offered(*encounter(paladin(2), 42, pool).session, "turn") &&
              offered(*encounter(paladin(3), 42, pool).session, "turn"),
          "Pool offers Turn when a Paladin advances to level three");
    for (int level : {1, 8})
    {
        for (unsigned seed : {1, 2, 3, 4, 5, 6, 7, 8})
        {
            for (const auto &pc : {cleric(level), paladin(level + 2)})
            {
                auto fight = encounter(pc, seed, gateway);
                std::vector<RolledDie> rolls;
                {
                    DiceTally tally(rolls);
                    check(fight.session->submit(order(*fight.session, "turn")),
                          "Gateway offers Turn");
                }
                check(rolls.size() >= 2 && rolls[0].sides == 12 && rolls[1].sides == 20,
                      "Gateway rolls the headcount before the threshold");
                const auto skel = view_of(fight.session->snapshot(), "Skeleton");
                check(skel.fled == (level == 1 && rolls[1].result >= 10) &&
                          (logged(*fight.session, "{name} is destroyed.") == 1) == (level == 8),
                      "Cleric and paladin apply the same native table threshold and outcome");
                fight.session = fight.module->restore(fight.session->save());
                until_turn_of(*fight.session, "Hero");
                check(!offered(*fight.session, "turn"), "Gateway saves the spent attempt");
            }
        }
    }
    auto human = kobold_record();
    human.game = gateway;
    human.race = 7;
    human.max_hit_points = 50;
    human.levels = {};
    human.levels_before_class_change.paladin = 5;
    human.level_at_class_change = 5;
    human.levels.fighter = 5;
    check(!offered(*encounter(original::combatant_from_record(human, {}), 41, gateway).session,
                   "turn"),
          "An earlier paladin stays inactive at the class change level");
    human.levels.fighter = 6;
    auto prior = encounter(original::combatant_from_record(human, {}), 41, gateway);
    check(prior.session->submit(order(*prior.session, "quick")) &&
              logged(*prior.session, "{name} turns undead.") == 1,
          "Quick uses a reactivated earlier Gateway paladin");
}

void ega_krynn_undead_turning_follows_the_native_encounter_and_tables()
{
    const auto champions = GoldBoxGame::champions_of_krynn;
    const auto knights = GoldBoxGame::death_knights_of_krynn;
    const auto encounter = [](GoldBoxGame title, original::Combatant priest,
                              por::CharacterRecord record, int tries, int penalty, unsigned seed,
                              std::vector<Placed> foes)
    {
        record.game = title;
        record.race = 6; // the native human byte, in both EGA games
        foes.insert(foes.begin(), {"Priest", rules::Side::party, {2, 3}, priest});
        auto fight = arrange(foes, seed, {}, 100, title, false, false,
                             [&](rules::Encounter &e)
                             {
                                 e.turning_tries = tries;
                                 e.turning_penalty = penalty;
                                 e.participants.front().character_record =
                                     original::encode_fight_record(record);
                             });
        until_turn_of(*fight.session, "Priest");
        return fight;
    };
    const std::vector<Placed> foes{{"Lich", rules::Side::opposition, {7, 4}, undead(12)},
                                   {"Skeleton", rules::Side::opposition, {5, 3}, undead(1)},
                                   {"Guard", rules::Side::opposition, {5, 4}, victim()}};
    for (const auto title : {champions, knights})
    {
        auto zero = encounter(title, cleric(1), {}, 0, 0, 42, foes);
        check(!offered(*zero.session, "turn"), "Zero undead loads grant no Turn command");
        const auto paladin2 = encounter(title, paladin(2), {}, 1, 0, 42, foes);
        const auto paladin3 = encounter(title, paladin(3), {}, 1, 0, 42, foes);
        check(!offered(*paladin2.session, "turn") &&
                  offered(*paladin3.session, "turn").has_value() == (title == knights),
              "Only Death Knights admits the third-level paladin");
        auto repeated = encounter(title, cleric(1), {}, 2, 0, 42, foes);
        for (int attempt = 0; attempt < 2; ++attempt)
        {
            check(repeated.session->submit(order(*repeated.session, "turn")),
                  "The cleric may try once per undead load even after a failed check");
            repeated.session = repeated.module->restore(repeated.session->save());
            until_turn_of(*repeated.session, "Priest");
        }
        check(!offered(*repeated.session, "turn"),
              "Restoring each attempt preserves the native limit");

        bool separated = false;
        for (unsigned seed = 1; seed <= 100 && !separated; ++seed)
        {
            std::array<bool, 2> results{};
            for (int gift = 0; gift < 2; ++gift)
            {
                por::CharacterRecord record;
                record.deity = gift ? 2 : 1;
                auto fight = encounter(title, cleric(1), record, 1, 0, seed, foes);
                std::vector<RolledDie> rolls;
                {
                    DiceTally tally(rolls);
                    check(fight.session->submit(order(*fight.session, "turn")), "Cleric turns");
                }
                const bool first_budget = title == champions;
                check(
                    rolls.size() >= 2 && rolls[0].sides == (first_budget ? 12 : 20) &&
                        rolls[1].sides == (first_budget ? 20 : 12),
                    "Champions rolls the headcount before the d20; Death Knights rolls the d20 first");
                const auto state = fight.session->snapshot();
                results[gift] = view_of(state, "Skeleton").fled;
                check(
                    !view_of(state, "Lich").fled &&
                        results[gift] == (rolls[first_budget ? 1 : 0].result >= (gift ? 4 : 10)),
                    "After failing against rank twelve, the same die checks rank one in the patron's column");
            }
            separated = !results[0] && results[1];
        }
        check(separated, "At a marginal roll only Majere's two-level gift turns the skeleton");
        const auto high = encounter(title, cleric(8), {}, 1, 0, 71,
                                    {{"Skeleton", rules::Side::opposition, {5, 3}, undead(1)},
                                     {"Guard", rules::Side::opposition, {6, 4}, victim()}});
        std::vector<RolledDie> rolls;
        {
            DiceTally tally(rolls);
            check(high.session->submit(order(*high.session, "turn")), "High priest turns");
        }
        check(rolls.size() >= 2 &&
                  (title == champions ? rolls[0].sides == 12 : rolls[1].sides == 6) &&
                  logged(*high.session, "{name} is destroyed.") == 1,
              "A negative first result uses d6+6 only in Death Knights");
    }
    por::CharacterRecord prior;
    prior.levels_before_class_change.cleric = 6;
    prior.level_at_class_change = 6;
    auto fighter_level = [](int level)
    {
        auto c = victim();
        c.class_levels[static_cast<std::size_t>(original::ClassSlot::fighter)] = level;
        return c;
    };
    auto inactive = encounter(champions, fighter_level(6), prior, 1, 0, 42, foes);
    check(!offered(*inactive.session, "turn"),
          "A previous Champions cleric stays inactive at the old level");
    auto active = encounter(champions, fighter_level(7), prior, 1, 0, 42, foes);
    active.session = active.module->restore(active.session->save());
    check(
        active.session->submit(order(*active.session, "turn")) &&
            logged(*active.session, "{name} is destroyed.") == 1,
        "Surpassing an earlier cleric restores its actual sixth-level column across a checkpoint");
    auto penalized = encounter(knights, cleric(8), {}, 1, 9, 42, foes);
    check(penalized.session->submit(order(*penalized.session, "turn")) &&
              logged(*penalized.session, "Nothing happens.") == 1,
          "An area penalty can take away all of the Death Knights turning column");
    for (const auto title : {champions, knights})
    {
        auto quick =
            encounter(title, title == champions ? cleric(4) : paladin(6), {}, 1, 0, 42, foes);
        check(quick.session->submit(order(*quick.session, "quick")) &&
                  logged(*quick.session, "{name} turns undead.") == 1,
              "Quick takes the native cleric or paladin action");
    }
}

void native_knights_can_lead_allied_creatures()
{
    const auto make = [](int rank, int charisma, int npc, int intelligence, bool knight,
                         int leader_hp, int follower_hp, std::uint64_t seed,
                         GoldBoxGame game = GoldBoxGame::dark_queen_of_krynn,
                         bool npc_leader = false, bool second_leader = false, int leader_status = 0,
                         int follower_status = 0)
    {
        auto leader = creature(100, 10);
        leader.hit_points = leader_hp;
        leader.class_levels[static_cast<std::size_t>(original::ClassSlot::monk)] = knight ? 10 : 0;
        auto follower = creature(100, 10);
        follower.hit_points = follower_hp;
        follower.morale = static_cast<unsigned>(npc);
        follower.intelligence = intelligence;
        original::Content content;
        content.game = game;
        content.bestiary = {{"Knight", leader}, {"Ally", follower}, {"Foe", creature(100)}};
        auto record = kobold_record();
        record.game = game;
        record.knight_order = static_cast<std::uint8_t>(rank);
        record.npc_flag = npc_leader ? 128 : 0;
        record.status = static_cast<std::uint8_t>(leader_status);
        record.current_abilities.charisma = static_cast<std::uint8_t>(charisma);
        // The native MON-record path retains status; FIGHTRECORD2 intentionally
        // omits it, so a serialized character fixture would lose this case.
        content.gear["Knight"] = {record, {}};
        auto ally_record = record;
        ally_record.knight_order = 0;
        ally_record.npc_flag = static_cast<std::uint8_t>(npc);
        ally_record.status = static_cast<std::uint8_t>(follower_status);
        ally_record.current_abilities.intelligence = static_cast<std::uint8_t>(intelligence);
        content.gear["Ally"] = {ally_record, {}};
        rules::Encounter encounter;
        encounter.morale = 100;
        encounter.battlefield = {8, 8, std::vector<rules::Terrain>(64, rules::Terrain::open)};
        const auto add =
            [&](rules::EntityId id, std::string name, rules::Side side, rules::Cell cell)
        {
            rules::Participant p;
            p.id = id;
            p.name = p.definition = std::move(name);
            p.side = side;
            p.cell = cell;
            encounter.participants.push_back(std::move(p));
        };
        add(1, "Knight", rules::Side::party, {1, 2});
        add(2, "Ally", rules::Side::party, {3, 2});
        add(3, "Foe", rules::Side::opposition, {6, 5});
        if (second_leader)
        {
            record.knight_order = 3;
            record.current_abilities.charisma = 25;
            content.gear["Second knight"] = {record, {}};
            content.bestiary["Second knight"] = leader;
            add(4, "Second knight", rules::Side::party, {1, 5});
        }
        Fight fight{original::rules_module(std::move(content)), nullptr};
        fight.session = fight.module->create(std::move(encounter), seed);
        return fight;
    };
    auto led = make(3, 25, 128, 10, true, 100, 100, 37);
    check(view_of(led.session->snapshot(), "Ally").player_controls_ally,
          "A Native knight's successful leadership gives the player its living NPC ally");
    const auto checkpoint = led.session->save();
    auto restored = led.module->restore(checkpoint);
    check(restored->save() == checkpoint &&
              view_of(restored->snapshot(), "Ally").player_controls_ally,
          "A combat checkpoint retains leadership without rolling it again");
    until_turn_of(*led.session, "Ally");
    check(led.session->submit(order(*led.session, "end")),
          "The controlled ally accepts the ordinary manual combat commands");
    for (const auto &refused :
         {make(0, 25, 128, 10, true, 100, 100, 37), make(3, 25, 128, 3, true, 100, 100, 37),
          make(3, 25, 0, 10, true, 100, 100, 37), make(3, 25, 128, 10, false, 100, 100, 37),
          make(3, 25, 128, 10, true, 0, 100, 37), make(3, 25, 128, 10, true, 100, 0, 37),
          make(3, 25, 128, 10, true, 100, 100, 37, GoldBoxGame::dark_queen_of_krynn, true),
          make(3, 25, 128, 10, true, 100, 100, 37, GoldBoxGame::pool_of_radiance),
          make(3, 25, 128, 10, true, 100, 100, 37, GoldBoxGame::dark_queen_of_krynn, false, false,
               1, 0),
          make(3, 25, 128, 10, true, 100, 100, 37, GoldBoxGame::dark_queen_of_krynn, false, false,
               0, 1)})
    {
        check(
            !view_of(refused.session->snapshot(), "Ally").player_controls_ally,
            "Leadership excludes invalid ranks, dull/non-NPC/downed allies, non-knights, downed leaders and other games");
    }
    // These seeds' first d100 rolls are exactly20,40,80. Equality fails,
    // while one extra point of current Charisma adds the source's five.
    for (const auto &[rank, seed] :
         {std::pair{1, 119ULL}, std::pair{2, 50ULL}, std::pair{3, 17ULL}})
    {
        auto boundary = make(rank, 13, 128, 10, true, 100, 100, seed);
        auto bonus = make(rank, 14, 128, 10, true, 100, 100, seed);
        check(!view_of(boundary.session->snapshot(), "Ally").player_controls_ally &&
                  view_of(bonus.session->snapshot(), "Ally").player_controls_ally,
              "Each native rank uses a strict roll comparison and current Charisma's bonus");
        const auto unled = boundary.session->save();
        auto unled_restored = boundary.module->restore(unled);
        check(unled.find("OGORIGINALCOMBAT 33") != std::string::npos &&
                  unled_restored->save() == unled &&
                  !view_of(unled_restored->snapshot(), "Ally").player_controls_ally &&
                  view_of(unled_restored->snapshot(), "Ally").computer_plays,
              "Unmarked combat checkpoints stay automatic without rerolling");
    }
    auto later =
        make(1, 13, 128, 10, true, 100, 100, 119, GoldBoxGame::dark_queen_of_krynn, false, true);
    check(view_of(later.session->snapshot(), "Ally").player_controls_ally &&
              logged(*later.session, "{leader} leads {name}.") == 1,
          "A later eligible knight can lead an ally after the first knight fails");
}

// A party of a leader, its NPC allies ("Ally", "Ally 2", ...) and a foe, for
// leadership's checks in any game (cbtacts.pas UseLeadership).
struct LeadershipSetup
{
    GoldBoxGame game{};
    // A paladin's level, or a knight's order (a knight of level 10).
    int paladin_level{}, knight_order{}, charisma{13};
    // A human who was a paladin before changing to fighter at this level.
    int earlier_paladin_level{}, fighter_level{}, level_at_change{};
    bool leader_is_npc{};
    int leader_hit_points{100}, leader_status{};
    int ally_npc_byte{128}, ally_intelligence{10}, ally_hit_points{100}, ally_status{};
    // Treasures' love (effect 1331) on the allies, at this strength.
    std::optional<int> ally_love;
    int allies{1};
};

Fight leadership_fight(const LeadershipSetup &setup, std::uint64_t seed)
{
    using original::ClassSlot;
    auto leader = creature(100, 10);
    leader.hit_points = setup.leader_hit_points;
    leader.class_levels[static_cast<std::size_t>(ClassSlot::monk)] =
        setup.knight_order > 0 ? 10 : 0;
    leader.class_levels[static_cast<std::size_t>(ClassSlot::paladin)] = setup.paladin_level;
    auto ally = creature(100, 10);
    ally.hit_points = setup.ally_hit_points;
    ally.morale = static_cast<unsigned>(setup.ally_npc_byte);
    ally.intelligence = setup.ally_intelligence;
    if (setup.ally_love)
    {
        ally.effects.push_back({1331, 0, *setup.ally_love, false});
    }
    original::Content content;
    content.game = setup.game;
    content.bestiary = {{"Leader", leader}, {"Foe", creature(100)}};
    auto record = kobold_record();
    record.game = setup.game;
    record.race = 7;
    record.knight_order = static_cast<std::uint8_t>(setup.knight_order);
    record.levels.paladin = static_cast<std::uint8_t>(setup.paladin_level);
    record.levels.fighter = static_cast<std::uint8_t>(setup.fighter_level);
    record.levels_before_class_change.paladin =
        static_cast<std::uint8_t>(setup.earlier_paladin_level);
    record.level_at_class_change = static_cast<std::uint8_t>(setup.level_at_change);
    record.npc_flag = static_cast<std::uint8_t>(setup.leader_is_npc ? 128 : 0);
    record.status = static_cast<std::uint8_t>(setup.leader_status);
    record.current_abilities.charisma = static_cast<std::uint8_t>(setup.charisma);
    content.gear["Leader"] = {record, {}};
    auto ally_record = kobold_record();
    ally_record.game = setup.game;
    ally_record.npc_flag = static_cast<std::uint8_t>(setup.ally_npc_byte);
    ally_record.status = static_cast<std::uint8_t>(setup.ally_status);
    ally_record.current_abilities.intelligence = static_cast<std::uint8_t>(setup.ally_intelligence);
    rules::Encounter encounter;
    encounter.morale = 100;
    encounter.battlefield = {8, 8, std::vector<rules::Terrain>(64, rules::Terrain::open)};
    const auto add = [&](rules::EntityId id, std::string name, rules::Side side, rules::Cell cell)
    {
        rules::Participant p;
        p.id = id;
        p.name = p.definition = std::move(name);
        p.side = side;
        p.cell = cell;
        encounter.participants.push_back(std::move(p));
    };
    add(1, "Leader", rules::Side::party, {1, 2});
    for (int at = 0; at < setup.allies; ++at)
    {
        const std::string name = at == 0 ? "Ally" : "Ally " + std::to_string(at + 1);
        content.bestiary[name] = ally;
        content.gear[name] = {ally_record, {}};
        add(static_cast<rules::EntityId>(2 + at), name, rules::Side::party, {3, 2 + at});
    }
    add(9, "Foe", rules::Side::opposition, {6, 6});
    Fight fight{original::rules_module(std::move(content)), nullptr};
    fight.session = fight.module->create(std::move(encounter), seed);
    return fight;
}

bool ally_led(const Fight &fight, std::string_view name = "Ally")
{
    const auto view = view_of(fight.session->snapshot(), name);
    return view.player_controls_ally && !view.computer_plays;
}

bool ally_computer_played(const Fight &fight)
{
    const auto view = view_of(fight.session->snapshot(), "Ally");
    return !view.player_controls_ally && view.computer_plays;
}

// The seeds whose first d100 rolls are 20, 40 and 80
// (native_knights_can_lead_allied_creatures).
constexpr std::uint64_t first_roll_20 = 119, first_roll_40 = 50, first_roll_80 = 17;

// Pools of Darkness, Treasures and the kit: a paladin of level 1, 2 and 3 or
// more leads at 20, 40 and 80 (classcal.pas EffectiveClassLevel), 5 more for
// each point of Charisma above 13, and says nothing.
void paladins_lead_npc_allies(GoldBoxGame game)
{
    const std::string title(game_title(game));
    for (const auto &[level, seed] : {std::pair{1, first_roll_20}, std::pair{2, first_roll_40},
                                      std::pair{3, first_roll_80}, std::pair{9, first_roll_80}})
    {
        const auto boundary =
            leadership_fight({.game = game, .paladin_level = level, .charisma = 13}, seed);
        const auto bonus =
            leadership_fight({.game = game, .paladin_level = level, .charisma = 14}, seed);
        check(ally_computer_played(boundary) && ally_led(bonus) &&
                  logged(*bonus.session, "{leader} leads {name}.") == 0,
              title + ": a paladin's level sets its odds, which a roll must pass, and Charisma "
                      "above 13 adds 5 a point, in silence");
    }
    const LeadershipSetup sure{.game = game, .paladin_level = 3, .charisma = 25};
    check(ally_led(leadership_fight(sure, first_roll_80)),
          title + ": 80 and Charisma 25's 60 pass any roll");
    auto refused = std::vector<LeadershipSetup>(8, sure);
    refused[0].paladin_level = 0;
    refused[1].leader_is_npc = true;
    refused[2].leader_hit_points = 0;
    refused[3].leader_status = 1;
    refused[4].ally_npc_byte = 0;
    refused[5].ally_intelligence = 3;
    refused[6].ally_hit_points = 0;
    refused[7].ally_status = 1;
    for (const auto &setup : refused)
    {
        check(!view_of(leadership_fight(setup, first_roll_80).session->snapshot(), "Ally")
                   .player_controls_ally,
              title + ": no leading by a non-paladin, an NPC or a downed paladin, nor of a "
                      "player character, a dull or a downed ally");
    }
    // A human paladin who became a fighter leads again once its fighter
    // levels pass the level it changed at.
    LeadershipSetup changed{.game = game,
                            .charisma = 25,
                            .earlier_paladin_level = 3,
                            .fighter_level = 4,
                            .level_at_change = 3};
    check(ally_led(leadership_fight(changed, first_roll_80)),
          title + ": a former paladin leads once its earlier class counts again");
    changed.fighter_level = 3;
    check(ally_computer_played(leadership_fight(changed, first_roll_80)),
          title + ": a former paladin whose earlier class is dormant cannot lead");
    const auto two = leadership_fight(
        {.game = game, .paladin_level = 3, .charisma = 25, .allies = 2}, first_roll_80);
    check(ally_led(two) && ally_led(two, "Ally 2") &&
              logged(*two.session, "{leader} leads {name}.") == 0,
          title + ": a paladin rolls for each ally and shows no message");
}

// Treasures' paladin passes over a lover in a frenzy (its love's strength 2)
// before rolling; a calm lover may be led.
void treasures_leaves_a_frenzied_lover_alone()
{
    constexpr auto game = GoldBoxGame::treasures_of_the_savage_frontier;
    const LeadershipSetup calm{.game = game, .paladin_level = 3, .charisma = 25, .ally_love = 0};
    auto frenzied = calm;
    frenzied.ally_love = 2;
    check(ally_led(leadership_fight(calm, first_roll_80)) &&
              !view_of(leadership_fight(frenzied, first_roll_80).session->snapshot(), "Ally")
                   .player_controls_ally,
          "Treasures' paladin leads a calm lover but not one in a frenzy");
}

// Death Knights: a knight of order 1, 2 and 3 leads at 20, 40 and 80, as in
// Dark Queen, and its message shows the first ally led alone.
void death_knights_knights_lead_npc_allies()
{
    constexpr auto game = GoldBoxGame::death_knights_of_krynn;
    for (const auto &[order, seed] :
         {std::pair{1, first_roll_20}, std::pair{2, first_roll_40}, std::pair{3, first_roll_80}})
    {
        const auto boundary =
            leadership_fight({.game = game, .knight_order = order, .charisma = 13}, seed);
        const auto bonus =
            leadership_fight({.game = game, .knight_order = order, .charisma = 14}, seed);
        check(ally_computer_played(boundary) && ally_led(bonus),
              "A Death Knights knight's order sets its odds, and Charisma adds 5 a point");
    }
    check(ally_computer_played(
              leadership_fight({.game = game, .knight_order = 0, .charisma = 25}, first_roll_80)),
          "A Death Knights knight of no order leads no one");
    const auto two = leadership_fight(
        {.game = game, .knight_order = 3, .charisma = 25, .allies = 2}, first_roll_80);
    check(ally_led(two) && ally_led(two, "Ally 2") &&
              logged(*two.session, "{leader} leads {name}.") == 1,
          "Death Knights shows only the first ally its knights lead");
    const auto dark_queen = leadership_fight(
        {.game = GoldBoxGame::dark_queen_of_krynn, .knight_order = 3, .charisma = 25, .allies = 2},
        first_roll_80);
    check(logged(*dark_queen.session, "{leader} leads {name}.") == 2,
          "Dark Queen still logs each ally led");
}

// Whether the actor is offered Quick alone: the computer plays its turn.
bool takes_only_quick(const rules::CombatSession &session)
{
    const auto commands = session.legal_commands();
    return !commands.empty() && std::ranges::all_of(commands,
                                                    [](const rules::Command &command)
                                                    {
                                                        return command.verb == "quick";
                                                    });
}

// "The computer commands NPCs in battle" (the Pool, Curse, Champions and
// Pools of Darkness manuals): Space hands every creature back to the player
// but an NPC, which stays on Quick (combat.pas, ManualControl), so an NPC
// ally takes no orders. Pool, Curse, Secret, Gateway and Champions have no
// leadership, and no paladin or knight takes one; in the games with
// leadership an ally no leader took is the computer's as well, and one led
// is the player's. The party's own characters stay the player's.
void the_computer_commands_npc_allies()
{
    for (const auto game :
         {GoldBoxGame::pool_of_radiance, GoldBoxGame::curse_of_the_azure_bonds,
          GoldBoxGame::secret_of_the_silver_blades, GoldBoxGame::gateway_to_the_savage_frontier,
          GoldBoxGame::champions_of_krynn})
    {
        const std::string title(game_title(game));
        auto fight = leadership_fight(
            {.game = game, .paladin_level = 9, .knight_order = 3, .charisma = 25}, first_roll_80);
        check(ally_computer_played(fight) && logged(*fight.session, "{leader} leads {name}.") == 0,
              title + " has no leadership, and the computer commands its NPC ally");
        check(!view_of(fight.session->snapshot(), "Leader").computer_plays,
              title + ": the player commands the party's own characters");
        until_turn_of(*fight.session, "Ally");
        check(takes_only_quick(*fight.session), title + ": the NPC ally takes no orders");
    }
    for (const auto game :
         {GoldBoxGame::death_knights_of_krynn, GoldBoxGame::dark_queen_of_krynn,
          GoldBoxGame::pools_of_darkness, GoldBoxGame::treasures_of_the_savage_frontier,
          GoldBoxGame::unlimited_adventures})
    {
        const std::string title(game_title(game));
        const bool knights =
            game == GoldBoxGame::death_knights_of_krynn || game == GoldBoxGame::dark_queen_of_krynn;
        auto unled = leadership_fight({.game = game}, first_roll_80);
        until_turn_of(*unled.session, "Ally");
        check(ally_computer_played(unled) && takes_only_quick(*unled.session),
              title + ": with no one to lead it, the NPC ally takes no orders");
        auto led = leadership_fight({.game = game,
                                     .paladin_level = knights ? 0 : 3,
                                     .knight_order = knights ? 3 : 0,
                                     .charisma = 25},
                                    first_roll_80);
        until_turn_of(*led.session, "Ally");
        check(ally_led(led) && offered(*led.session, "end").has_value(),
              title + ": a led NPC ally takes the player's orders");
    }
}

// A party member the game marks as an NPC (Participant::npc_byte: the flag
// and half its morale, as ADD NPC writes them, eclvm.pas EclAddNpc) fights
// as one: the computer commands it, its morale may break, and in a game
// with leadership a paladin may lead it (cbtacts.pas UseLeadership reads the
// record's flag).
void a_member_marked_as_an_npc_fights_as_one()
{
    const auto fight_with = [](std::optional<std::uint8_t> npc_byte)
    {
        auto hurt = creature(20);
        hurt.hit_points = 4;
        hurt.movement = 12;
        auto ogre = creature(1000, 0);
        ogre.movement = 3;
        return arrange({{"Hireling", rules::Side::party, {3, 3}, hurt},
                        {"Ogre", rules::Side::opposition, {6, 3}, ogre}},
                       37, {}, 100, GoldBoxGame::pool_of_radiance, false, false,
                       [npc_byte](rules::Encounter &encounter)
                       {
                           encounter.participants[0].npc_byte = npc_byte;
                       });
    };
    auto hired = fight_with(static_cast<std::uint8_t>(0x80 + 10));
    check(view_of(hired.session->snapshot(), "Hireling").computer_plays,
          "The computer commands a member marked as an NPC");
    until_turn_of(*hired.session, "Hireling");
    check(hired.session->submit(order(*hired.session, "quick")) &&
              logged(*hired.session, "{name} flees in panic.") == 1,
          "Its morale of 20 breaks with four fifths of its Hit Points lost, and it runs");
    auto own = fight_with(std::nullopt);
    check(!view_of(own.session->snapshot(), "Hireling").computer_plays,
          "The player commands a member not marked as an NPC");
    until_turn_of(*own.session, "Hireling");
    check(own.session->submit(order(*own.session, "quick")) &&
              logged(*own.session, "{name} flees in panic.") == 0,
          "A player character never checks its morale");

    constexpr auto game = GoldBoxGame::pools_of_darkness;
    auto paladin = kobold_record();
    paladin.game = game;
    paladin.race = 7;
    paladin.levels.paladin = 3;
    paladin.current_abilities.charisma = 25;
    auto hireling = kobold_record();
    hireling.game = game;
    auto led = arrange(
        {{"Paladin", rules::Side::party, {1, 2}, creature(100, 10)},
         {"Ally", rules::Side::party, {3, 3}, creature(100)},
         {"Ogre", rules::Side::opposition, {6, 6}, creature(100)}},
        first_roll_80, {}, 100, game, false, false,
        [&](rules::Encounter &encounter)
        {
            encounter.participants[0].character_record = original::encode_fight_record(paladin);
            encounter.participants[1].character_record = original::encode_fight_record(hireling);
            encounter.participants[1].npc_byte = static_cast<std::uint8_t>(0x80 + 50);
        });
    check(ally_led(led), "A paladin may lead a member marked as an NPC");
}

// A led NPC is the player's, and its turns check no morale (only
// combatai.pas CombatAiControl calls CheckMorale). Put on Quick, it checks
// its morale and stays the computer's to the fight's end, as Space hands
// back only those without the NPC flag.
void a_led_npc_checks_morale_only_under_the_computer()
{
    const LeadershipSetup shaken{.game = GoldBoxGame::pools_of_darkness,
                                 .paladin_level = 3,
                                 .charisma = 25,
                                 .ally_npc_byte = 0x80 + 10,
                                 .ally_hit_points = 10};
    auto fight = leadership_fight(shaken, first_roll_80);
    until_turn_of(*fight.session, "Ally");
    check(ally_led(fight) && logged(*fight.session, "{name} flees in panic.") == 0 &&
              offered(*fight.session, "end").has_value(),
          "A led NPC whose morale would break takes the player's orders");
    check(fight.session->submit(order(*fight.session, "quick")) &&
              logged(*fight.session, "{name} flees in panic.") == 1 && ally_computer_played(fight),
          "Put on Quick, it checks its morale and is the computer's from then on");
}

// The party's NPCs keep their own morale, even 0, which always fails;
// only a creature beside the party, not in it, takes the encounter's
// (combatst.pas, InitCreatureCombatData, notPcNpc).
void party_npcs_keep_their_own_morale()
{
    auto hireling = creature(20);
    hireling.morale = 0x80;
    hireling.movement = 12;
    auto ogre = creature(1000, 0);
    ogre.movement = 3;
    auto member = arrange({{"Hireling", rules::Side::party, {3, 3}, hireling},
                           {"Ogre", rules::Side::opposition, {6, 3}, ogre}},
                          37);
    until_turn_of(*member.session, "Hireling");
    check(member.session->submit(order(*member.session, "quick")) &&
              logged(*member.session, "{name} flees in panic.") == 1,
          "A party NPC of morale 0 breaks unhurt");
    auto ally = leadership_fight({.game = GoldBoxGame::pool_of_radiance}, first_roll_80);
    until_turn_of(*ally.session, "Ally");
    check(ally.session->submit(order(*ally.session, "quick")) &&
              logged(*ally.session, "{name} flees in panic.") == 0,
          "A creature beside the party of morale 0 takes the encounter's 100");
}

// The party's NPCs cannot keep it from defeat: with none of its own
// characters standing or got away it is defeated, though its NPCs beat the
// enemy (postcbt.pas, DetermineCombatResults). Gateway ends the fight as
// soon as none of its own stands (combat.pas, CountTeams).
void npcs_alone_cannot_save_the_party()
{
    const auto fight_in = [](GoldBoxGame game, int hero_hit_points, int kobold_hit_points)
    {
        auto hero = creature(20);
        hero.hit_points = hero_hit_points;
        auto hireling = creature(50, 5);
        hireling.morale = 0x80 + 50;
        auto kobold = creature(kobold_hit_points, 0);
        kobold.morale = 0x80 + 50;
        auto fight = arrange({{"Hero", rules::Side::party, {1, 3}, hero},
                              {"Hireling", rules::Side::party, {2, 3}, hireling},
                              {"Kobold", rules::Side::opposition, {3, 3}, kobold}},
                             37, {}, 100, game);
        all_quick(
            *fight.session,
            [&]
            {
                return fight.session->snapshot().outcome != rules::Outcome::ongoing;
            },
            20);
        return fight;
    };
    check(fight_in(GoldBoxGame::pool_of_radiance, 20, 1).session->snapshot().outcome ==
              rules::Outcome::victory,
          "With a player character standing the party wins");
    const auto alone = fight_in(GoldBoxGame::pool_of_radiance, 0, 1).session->snapshot();
    check(alone.outcome == rules::Outcome::defeat && !view_of(alone, "Kobold").conscious,
          "NPCs who beat the enemy alone leave the party defeated");
    const auto gateway =
        fight_in(GoldBoxGame::gateway_to_the_savage_frontier, 0, 1000).session->snapshot();
    check(gateway.outcome == rules::Outcome::defeat && view_of(gateway, "Kobold").conscious,
          "Gateway's fight ends at once with no player character standing");
}

// An NPC ally the computer plays steps only while its morale and a d100
// together reach the opposition's Hit Points left (combatai.pas,
// AiMoveStep), in every game but Pool of Radiance; the party's own
// characters step freely.
void timid_npcs_hold_back()
{
    const auto steps_taken = [](GoldBoxGame game, unsigned morale_byte)
    {
        auto walker = creature(20);
        walker.morale = morale_byte;
        walker.movement = 12;
        auto ogre = creature(1000, 0);
        auto fight = arrange({{"Walker", rules::Side::party, {0, 3}, walker},
                              {"Ogre", rules::Side::opposition, {7, 3}, ogre}},
                             37, {}, 100, game);
        until_turn_of(*fight.session, "Walker");
        fight.session->submit(order(*fight.session, "quick"));
        return view_of(fight.session->snapshot(), "Walker").cell.x;
    };
    // Morale 2: 100 against 2 and a d100 passes on 98 or more.
    check(steps_taken(GoldBoxGame::curse_of_the_azure_bonds, 0x80 + 1) == 0,
          "Curse's timid NPC holds back from a fresh enemy");
    check(steps_taken(GoldBoxGame::curse_of_the_azure_bonds, 0) > 0,
          "Curse's player character on Quick steps up");
    check(steps_taken(GoldBoxGame::pool_of_radiance, 0x80 + 1) > 0,
          "Pool's timid NPC steps up all the same");
}

void dark_queen_turning_honors_the_native_deity()
{
    constexpr auto game = GoldBoxGame::dark_queen_of_krynn;
    bool turned_strongest = false;
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        for (const int deity : {0, 2})
        {
            auto fight = arrange({{"Cleric", rules::Side::party, {1, 3}, cleric(7)},
                                  {"Greater undead", rules::Side::opposition, {5, 3}, undead(12)}},
                                 seed, {}, 100, game, false, false,
                                 [deity](rules::Encounter &encounter)
                                 {
                                     encounter.turning_tries = 1;
                                     auto record = kobold_record();
                                     record.game = game;
                                     record.deity = static_cast<std::uint8_t>(deity);
                                     encounter.participants.front().character_record =
                                         original::encode_fight_record(record);
                                 });
            until_turn_of(*fight.session, "Cleric");
            fight.session->submit(order(*fight.session, "turn"));
            const bool turned = view_of(fight.session->snapshot(), "Greater undead").fled;
            check(deity == 2 || !turned,
                  "A native level-seven cleric cannot turn rank-twelve undead without the gift");
            turned_strongest = turned_strongest || turned;
            const auto saved = fight.session->save();
            check(fight.module->restore(saved)->save() == saved,
                  "Native turning attempts and deity survive an ordinary combat checkpoint");
        }
    }
    check(turned_strongest,
          "The native deity's two levels reach the higher turning band and strong undead");
}

} // namespace

void run_leadership_tests()
{
    dark_queen_stone_to_flesh_checks_the_targets_live_equipment();
    gateway_turning_uses_the_active_cleric_or_paladin();
    later_games_turn_undead_their_own_way(GoldBoxGame::unlimited_adventures);
    later_games_turn_undead_their_own_way(darkness_game);
    later_games_turn_undead_their_own_way(GoldBoxGame::dark_queen_of_krynn);
    dark_queen_turning_honors_the_native_deity();
    ega_krynn_undead_turning_follows_the_native_encounter_and_tables();
    native_knights_can_lead_allied_creatures();
    paladins_lead_npc_allies(GoldBoxGame::pools_of_darkness);
    paladins_lead_npc_allies(GoldBoxGame::treasures_of_the_savage_frontier);
    paladins_lead_npc_allies(GoldBoxGame::unlimited_adventures);
    treasures_leaves_a_frenzied_lover_alone();
    death_knights_knights_lead_npc_allies();
    the_computer_commands_npc_allies();
    a_member_marked_as_an_npc_fights_as_one();
    a_led_npc_checks_morale_only_under_the_computer();
    party_npcs_keep_their_own_morale();
    npcs_alone_cannot_save_the_party();
    timid_npcs_hold_back();
}

} // namespace combat_tests
