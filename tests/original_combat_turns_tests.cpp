// Original rules combat, turns and blows: encoding a combatant, moves, delays, backstabs, sweeps.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

void a_combatant_survives_its_encoding()
{
    const auto kobold = original::combatant_from_record(kobold_record());
    check(kobold.thac0 == 20 && kobold.armor_class == 7 && kobold.hit_points == 4 &&
              kobold.movement == 6 && kobold.attacks[0].rate_per_two_rounds == 2 &&
              kobold.attacks[0].sides == 4 && kobold.level == 0,
          "A monster fights with its record's numbers");
    check(original::Combatant::decode(kobold.encode()) == kobold,
          "A combatant's profile round-trips");
    check(!original::Combatant::decode("combatant1 1 2"), "A short profile is refused");
    auto native = kobold;
    native.native_progression = original::NativeProgression{};
    native.native_progression->race = static_cast<int>(original::Race::krynn_human);
    native.native_progression->wisdom = 12;
    native.native_progression->experience = 12345;
    native.native_progression->drains.push_back({2, 8, 6, 5000, false, 5, 12345, 40});
    check(native.encode().starts_with("combatant15 ") &&
              original::Combatant::decode(native.encode()) == native &&
              kobold.encode().starts_with("combatant14 ") &&
              !original::Combatant::decode(native.encode().substr(0, native.encode().size() - 3)),
          "Native receipts round-trip without changing legacy profile14 "
          "encoding");
    const auto module = original::rules_module();
    const auto strong =
        original::Combatant::decode(module->character_profile(fighter(18, 9), {}).data);
    check(strong && strong->thac0 == 20 - 1 && strong->attacks[0].dice == 1 &&
              strong->attacks[0].sides == 2 && strong->attacks[0].modifier == 2 &&
              strong->attacks[0].rate_per_two_rounds == 2,
          "An unarmed fighter of Strength 18: 1d2 + 2, +1 to hit, one attack a round");
}

void a_melee_fight_resolves()
{
    auto fight = start(42);
    const auto log = play(*fight.session);
    const auto end = fight.session->snapshot();
    check(end.outcome != rules::Outcome::ongoing, "The fight ends");
    // Each creature's Hit Points lost are the damage the log gives it.
    std::map<std::string, int> damage;
    for (const auto &entry : end.log_entries)
    {
        if (entry.message.source == "{attacker} hits {name} for {damage}.")
        {
            std::string name, amount;
            for (const auto &argument : entry.message.arguments)
            {
                if (argument.name == "name")
                {
                    name = argument.value;
                }
                else if (argument.name == "damage")
                {
                    amount = argument.value;
                }
            }
            damage[name] += std::stoi(amount);
        }
    }
    check(!damage.empty(), "Blows land");
    for (const auto &creature : end.combatants)
    {
        if (creature.dead || !creature.conscious)
        {
            continue;
        }
        check(creature.max_hit_points - creature.hit_points == damage[creature.name],
              creature.name + "'s Hit Points account for every hit");
    }
    check(play(*start(42).session) == log, "The same dice play the same fight");
    check(play(*start(43).session) != log, "Other dice play another");
}

void a_saved_fight_goes_on_unchanged()
{
    auto whole = start(7);
    const auto log = play(*whole.session);
    auto first = start(7);
    play(*first.session, 6);
    const auto checkpoint = first.session->save();
    auto restored = first.module->restore(checkpoint);
    check(restored->save() == checkpoint, "A restored fight saves as it was saved");
    check(play(*restored) == log, "A fight saved partway goes on as it would have");
}

// Each game's usability bits, as its own tables give them: a multi-class
// character holds every class's bit, and the Krynn games' robes and hoopak
// refuse as their ToggleReadyItem does.
void each_game_reads_its_own_usability()
{
    using G = GoldBoxGame;
    using Levels = std::array<int, 8>;
    constexpr Levels ranger{0, 0, 0, 0, 1, 0, 0, 0};
    for (const auto game : {G::curse_of_the_azure_bonds, G::secret_of_the_silver_blades,
                            G::gateway_to_the_savage_frontier, G::pools_of_darkness,
                            G::treasures_of_the_savage_frontier, G::unlimited_adventures})
    {
        check(original::usability_of(ranger, game) == 0x40,
              "A ranger holds the paladin's bit from Curse on");
    }
    for (const auto game : {G::pool_of_radiance, G::champions_of_krynn, G::death_knights_of_krynn,
                            G::dark_queen_of_krynn})
    {
        check(original::usability_of(ranger, game) == 0x80,
              "A ranger holds its own bit in Pool of Radiance and the Krynn games");
    }
    constexpr Levels knight{0, 0, 0, 0, 0, 0, 0, 1};
    check(original::usability_of(knight, G::champions_of_krynn) == 0x10 &&
              original::usability_of(knight, G::death_knights_of_krynn) == 0x10 &&
              original::usability_of(knight, G::dark_queen_of_krynn) == 0x10,
          "A Krynn knight holds bit 10h in every Krynn game, Dark Queen's too");
    constexpr Levels cleric_fighter_mage{1, 0, 1, 0, 0, 1, 0, 0};
    check(original::usability_of(cleric_fighter_mage, G::pool_of_radiance) == 0x0B,
          "A cleric/fighter/magic-user holds all three classes' bits");

    por::ItemTemplate anyone;
    anyone.class_restrictions = 0xFF;
    por::ItemRecord robe;
    robe.type = 39;
    robe.hidden_name_words = 0x20; // The first order's robe.
    const original::CarriedItem red_robe{robe, anyone};
    const auto refusal = [&](const original::ItemUser &user, GoldBoxGame game)
    {
        return original::class_refusal(red_robe, user, game);
    };
    using R = original::ReadyRefusal;
    const original::ItemUser own_order{0x01, 1, 1, 0}, other_order{0x01, 1, 2, 0};
    const original::ItemUser low_thief{0x05, 1, 2, 9}, high_thief{0x05, 1, 2, 10};
    check(!refusal(own_order, G::champions_of_krynn) &&
              refusal(other_order, G::champions_of_krynn) == R::wrong_magical_order &&
              refusal(high_thief, G::champions_of_krynn) == R::wrong_magical_order,
          "Champions gives a robe to its own order alone");
    for (const auto game : {G::death_knights_of_krynn, G::dark_queen_of_krynn})
    {
        check(refusal(other_order, game) == R::wrong_magical_order &&
                  refusal(low_thief, game) == R::thief_level_too_low && !refusal(high_thief, game),
              "From Death Knights a thief of level 10 wears any order's robe");
    }
    check(!refusal(other_order, G::pool_of_radiance), "Only the Krynn games have robe orders");

    por::ItemTemplate not_for_mages;
    not_for_mages.class_restrictions = 0xFE;
    por::ItemRecord hoopak;
    hoopak.type = 67;
    const original::CarriedItem kender_staff{hoopak, not_for_mages};
    constexpr unsigned kender = 5, human = 7;
    const original::ItemUser kender_mage{0x01, kender, 1, 0}, human_fighter{0x08, human, 0, 0};
    check(original::class_refusal(kender_staff, human_fighter, G::champions_of_krynn) ==
                  R::kender_only &&
              original::class_refusal(kender_staff, kender_mage, G::death_knights_of_krynn) ==
                  R::wrong_class &&
              !original::class_refusal(kender_staff, kender_mage, G::dark_queen_of_krynn),
          "Only a kender readies a hoopak, and in Dark Queen whatever its classes");
}

// A sword's damage, Strength and magic, and armor and a shield, as the
// original works them out for a creature (charhlp.pas, RecalcStats).
void readied_gear_counts()
{
    original::Content content;
    content.item_types.resize(1);
    content.item_types[0].worn_location = 0;
    const auto module = original::rules_module(std::move(content));
    const std::array weapon{por::original_item_key(por::ItemRecord{})};
    const auto preview = module->weapon_attack(fighter(10, 10), weapon, 13);
    check(preview && preview->attack_bonus == 0 && preview->target_armor_class == 7 &&
              preview->minimum_roll == 13,
          "THAC0 20 hits descending AC 7 on a 13");

    auto record = kobold_record();
    record.strength_bonus_flag_raw = 1;
    record.current_abilities.strength = 18;
    record.current_abilities.exceptional_strength = 50;
    por::ItemTemplate sword;
    sword.worn_location = 0;
    sword.small_medium_damage = {1, 8, 0};
    sword.properties = por::item_property::strength_bonus;
    por::ItemRecord magic_sword;
    magic_sword.type = 36;
    magic_sword.magic_bonus = 1;
    magic_sword.readied_raw = 1;
    por::ItemTemplate chain_mail;
    chain_mail.worn_location = 2;
    chain_mail.protection_raw = 0x80 | 55; // Armor Class 5.
    por::ItemRecord mail;
    mail.weight = 300;
    mail.readied_raw = 1;
    por::ItemRecord shield;
    shield.readied_raw = 1;
    por::ItemTemplate shield_type;
    shield_type.worn_location = 1;
    shield_type.protection_raw = 0x80 | 1;
    const std::vector<original::CarriedItem> gear{
        {magic_sword, sword}, {mail, chain_mail}, {shield, shield_type}};
    const auto armed = original::combatant_from_record(record, gear);
    check(armed.attacks[0].dice == 1 && armed.attacks[0].sides == 8 &&
              armed.attacks[0].modifier == 3 + 1,
          "A long sword +1 in the hands of Strength 18/50: 1d8 + 3 + 1");
    check(armed.thac0 == 20 - 1 - 1, "+1 to hit for Strength, +1 for the sword's magic");
    check(armed.armor_class == 4 && armed.rear_armor_class == 7,
          "Chain mail and a shield: Armor Class 4, and 7 from behind without the shield");
    // The original sets 9 in armor of 151 to 399 coins whatever the
    // creature's own movement (charhlp.pas, ArmorMoveAdjust), so its kobold
    // of 6 moves 9 in chain mail; here armor never speeds a creature up (the
    // owner, 2026-12-20).
    check(armed.movement == 6, "Chain mail of 300 coins leaves a kobold of 6 at 6");
    record.base_movement = 12;
    check(original::combatant_from_record(record, gear).movement == 9,
          "Chain mail slows a creature of 12 to 9");
    auto magic = gear;
    magic[1].item.magic_bonus = 1;
    check(original::combatant_from_record(record, magic).movement == 12,
          "Chain mail +1 adds 3: 12");
    magic[1].item.magic_bonus = -1;
    check(original::combatant_from_record(record, magic).movement == 12,
          "Any plus adds 3, a cursed armor's -1 too");
    auto plate = gear;
    plate[1].item.weight = 450;
    check(original::combatant_from_record(record, plate).movement == 6,
          "Plate mail of 450 coins sets 6");
    plate[1].item.magic_bonus = 2;
    check(original::combatant_from_record(record, plate).movement == 9, "Plate mail +2 moves 9");
    auto leather = gear;
    leather[1].item.weight = 150;
    check(original::combatant_from_record(record, leather).movement == 12,
          "Leather armor of 150 coins keeps the creature's own 12");
    record.wealth[3] = 1400;
    check(original::combatant_from_record(record, leather).movement == 9 &&
              original::combatant_from_record(record, gear).movement == 9,
          "1,400 gold more puts leather 550 coins over the allowance, mail 700: both move 9");
    record.wealth[3] = 1500;
    check(original::combatant_from_record(record, gear).movement == 6,
          "950 coins over the allowance slows the chain mail's 9 to 6");
    record.wealth[3] = 2000;
    check(original::combatant_from_record(record, gear).movement == 3,
          "2,000 gold more is 1,300 coins over the allowance: movement 3");
    auto unready = gear;
    unready[1].item.readied_raw = 0;
    record.wealth[3] = 0;
    check(original::combatant_from_record(record, unready).armor_class == 6 &&
              original::combatant_from_record(record, unready).movement == 12,
          "Mail carried but not worn protects nothing and does not set the movement");
    record.wealth[3] = 2000;
    check(original::combatant_from_record(record, unready).movement == 3,
          "It still weighs in the load");
    // The same rule in every AD&D game, the C games' armor_move included.
    for (const auto game :
         {GoldBoxGame::pool_of_radiance, GoldBoxGame::curse_of_the_azure_bonds,
          GoldBoxGame::secret_of_the_silver_blades, GoldBoxGame::pools_of_darkness,
          GoldBoxGame::champions_of_krynn, GoldBoxGame::death_knights_of_krynn,
          GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::gateway_to_the_savage_frontier,
          GoldBoxGame::treasures_of_the_savage_frontier, GoldBoxGame::unlimited_adventures})
    {
        auto own = record;
        own.game = game;
        own.wealth[3] = 0;
        own.base_movement = 6;
        check(original::combatant_from_record(own, gear).movement == 6 &&
                  original::combatant_from_record(own, plate).movement == 6 &&
                  original::combatant_from_record(own, leather).movement == 6,
              "Armor's movement in " + std::string(game_title(game)));
        own.base_movement = 12;
        check(original::combatant_from_record(own, gear).movement == 9 &&
                  original::combatant_from_record(own, plate).movement == 9,
              "Armor slows the same in " + std::string(game_title(game)));
    }
}

// Pool of Radiance's own records, when its files are here (installed_games.h):
// every creature fights with sensible numbers, and kobolds of the Slums fight
// a party to the end.
void real_records_fight()
{
    const auto game =
        opengold::test::installed_game_folder(opengold::GoldBoxGame::pool_of_radiance);
    if (game.empty())
    {
        std::cout << "Pool of Radiance's files are not here; its records are not checked.\n";
        return;
    }
    const auto catalog = por::CreatureCatalog::load(game);
    auto content = load_original_content(game, GoldBoxGame::pool_of_radiance);
    for (const auto &[id, creature] : catalog.all())
    {
        const auto &numbers = content.bestiary.at(id.key());
        check(original::Combatant::decode(numbers.encode()) == numbers,
              id.key() + " survives its profile's encoding");
        check(numbers.thac0 >= -20 && numbers.thac0 <= 25 && numbers.armor_class >= -20 &&
                  numbers.armor_class <= 20 && numbers.hit_points > 0 && numbers.movement >= 0,
              id.key() + " " + creature.stored.name + " fights with sensible numbers");
    }
    check(content.bestiary.size() == catalog.all().size(), "Every record is in the bestiary");
    const auto module = original::rules_module(std::move(content));
    rules::Encounter encounter;
    encounter.battlefield = {10, 8, std::vector<rules::Terrain>(80, rules::Terrain::open)};
    rules::Participant member;
    member.id = 1;
    member.name = "Fighter";
    member.definition = "member";
    member.cell = {1, 3};
    member.character_profile = module->character_profile(fighter(17, 10), {}).data;
    encounter.participants.push_back(member);
    for (rules::EntityId n = 0; n < 2; ++n)
    {
        rules::Participant kobold;
        kobold.id = 2 + n;
        kobold.name = "Kobold";
        kobold.definition = "MON2CHA.DAX:0";
        kobold.side = rules::Side::opposition;
        kobold.cell = {8, 2 + static_cast<int>(n) * 2};
        encounter.participants.push_back(kobold);
    }
    auto ai_encounter = encounter;
    auto session = module->create(std::move(encounter), 11);
    play(*session);
    check(session->snapshot().outcome != rules::Outcome::ongoing,
          "A fight with the Slums' kobolds ends");
    // The same fight played wholly by the original's AI.
    auto quick = module->create(std::move(ai_encounter), 11);
    all_quick(
        *quick,
        [&]
        {
            return quick->snapshot().outcome != rules::Outcome::ongoing;
        },
        100);
    check(quick->snapshot().outcome != rules::Outcome::ongoing,
          "Played by the AI, the fight with the Slums' kobolds ends");
}

void enemy_attack_log_reports_the_roll_and_adjusted_damage()
{
    for (const bool should_hit : {true, false})
    {
        auto enemy = creature(40);
        enemy.initiative_bonus = 15;
        enemy.thac0 = should_hit ? 0 : 40;
        enemy.attacks[0] = {2, 1, 1, 7};
        // Bless, Bestow Curse and Ray of Enfeeblement. The last changes the
        // 1d1 + 7 attack from 8 damage to 6.
        enemy.effects = {{1, 60, 0, false}, {36, 60, 0, false}, {29, 60, 0, false}};
        auto fight = arrange({{"Gimli", rules::Side::party, {2, 2}, creature(40)},
                              {"Goblin Guard", rules::Side::opposition, {3, 2}, enemy}},
                             4);
        auto &session = *fight.session;
        check(actor_name(session) == "Goblin Guard", "The tested turn belongs to the enemy");
        std::vector<RolledDie> dice;
        {
            const DiceTally tally(dice);
            check(session.submit(order(session, "melee", "Gimli")), "The enemy makes an attack");
        }
        const auto state = session.snapshot();
        const auto roll = std::ranges::find_if(
            state.log_entries,
            [](const rules::LogEntry &entry)
            {
                return entry.english.starts_with("Goblin Guard rolls ") &&
                       entry.english.find("on d20 against Gimli") != std::string::npos;
            });
        check(roll != state.log_entries.end(), "The log includes the enemy's actual attack roll");
        const auto argument = [&](std::string_view name)
        {
            const auto match =
                std::ranges::find(roll->message.arguments, name, &rules::MessageArgument::name);
            check(match != roll->message.arguments.end(), "The attack log argument is present");
            return match->value;
        };
        const int natural = std::stoi(argument("roll"));
        const int needed = std::stoi(argument("needed"));
        check(!dice.empty() && dice.front().sides == 20 && dice.front().result == natural &&
                  argument("modifier") == "-3" && std::stoi(argument("total")) == natural - 3 &&
                  needed == (should_hit ? 2 : 20) && (natural >= needed) == should_hit,
              "The displayed natural roll, combined modifier and threshold agree with the result");
        const auto logged = [&](std::string_view text)
        {
            return std::ranges::find(state.log_entries, text, &rules::LogEntry::english);
        };
        check(logged("Bless modifies the attack roll by +1.") != state.log_entries.end() &&
                  logged("Bestow Curse modifies the attack roll by -4.") != state.log_entries.end(),
              "Both signs of modifier have their actual sources");
        if (should_hit)
        {
            const auto hit = logged("Goblin Guard hits Gimli for 6.");
            check(
                hit != state.log_entries.end() && hit->message.detail == " (1d1: 1, + 7 = 8)" &&
                    dice.size() >= 2 && dice[1].sides == 1 && dice[1].result == 1 &&
                    view_of(state, "Gimli").hit_points == 34 &&
                    logged(
                        "Goblin Guard's weapon effects and Gimli's defenses adjust damage from 8 to 6.") !=
                        state.log_entries.end(),
                "The recorded die, damage bonus, adjustment and HP loss agree");
            const auto folder =
                std::filesystem::path(OPENGOLD_BINARY_DIR) / "original-combat-fixtures";
            std::filesystem::create_directories(folder);
            std::ofstream fixture(folder / "enemy_hit.save", std::ios::binary);
            fixture << session.save();
            check(bool(fixture), "Write the enemy attack log for the combat view test");
        }
        else
        {
            check(logged("Goblin Guard misses Gimli.") != state.log_entries.end() &&
                      view_of(state, "Gimli").hit_points == 40,
                  "A miss reports the outcome without dealing damage");
        }
    }
}

void opening_opposition_counts_types_before_guard_actions()
{
    original::Content content;
    content.bestiary.emplace(std::string(kobold_key),
                             original::combatant_from_record(kobold_record()));
    auto module = original::rules_module(std::move(content));
    rules::Encounter encounter;
    encounter.battlefield = {8, 6, std::vector<rules::Terrain>(48, rules::Terrain::open)};
    encounter.participants = {
        {.id = 1,
         .name = "Edra",
         .cell = {0, 0},
         .character_profile = module->character_profile(fighter(17, 10), {}).data},
        {.id = 12,
         .definition = std::string(kobold_key),
         .name = "Goblin Guard 12",
         .side = rules::Side::opposition,
         .cell = {7, 0},
         .opposition_type = "Goblin Guard"},
        {.id = 14,
         .definition = std::string(kobold_key),
         .name = "Goblin Guard 14",
         .side = rules::Side::opposition,
         .cell = {7, 2},
         .opposition_type = "Goblin Guard"},
        {.id = 15,
         .definition = std::string(kobold_key),
         .name = "Goblin Guard 15",
         .side = rules::Side::opposition,
         .cell = {7, 3},
         .arrival_round = 2,
         .opposition_type = "Goblin Guard"},
        {.id = 16,
         .definition = std::string(kobold_key),
         .name = "Sentry 9",
         .side = rules::Side::opposition,
         .cell = {7, 5}},
    };
    auto session = module->create(std::move(encounter), 1);
    const auto initial = session->snapshot().log_entries;
    check(initial.size() >= 3 && initial[0].english == "Combat begins." &&
              initial[1].english == "Opposition: 2 × Goblin Guard" &&
              initial[2].english == "Opposition: 1 × Sentry 9",
          "Only fielded enemies contribute, grouped by their displayed types without "
          "guessing whether an authored name ends in a number");

    for (int turn = 0; turn < 4; ++turn)
    {
        check(session->submit(order(*session, "guard")), "A fielded combatant can Guard");
    }
    const auto contains = [](const rules::CombatSession &fight, std::string_view line)
    {
        return std::ranges::count(fight.snapshot().log_entries, line, &rules::LogEntry::english) ==
               1;
    };
    check(contains(*session, "Goblin Guard 12 takes a defensive stance.") &&
              contains(*session, "Edra takes a defensive stance."),
          "Guard messages identify individual characters on both sides");
    check(contains(*session, "Opposition: 2 × Goblin Guard"),
          "The opening count is recorded once even as the turns progress");
    auto restored = module->restore(session->save());
    check(contains(*restored, "Opposition: 2 × Goblin Guard"),
          "Reload preserves the original enemy count without logging it again");
}

// The checkpoint keeps each square's cost (format 30); one written before
// the costs (27) still reads, with none.
void a_checkpoint_keeps_the_costs()
{
    auto costly = arrange({{"Walker", rules::Side::party, {1, 3}, creature(50)},
                           {"Kobold", rules::Side::opposition, {7, 7}, creature(50)}},
                          9, {}, 100, GoldBoxGame::curse_of_the_azure_bonds, false, false,
                          [](rules::Encounter &encounter)
                          {
                              encounter.battlefield.move_cost.assign(64, 2);
                          });
    const auto save = costly.session->save();
    check(save.find("OGORIGINALCOMBAT 32") != std::string::npos, "Checkpoints are format 32");
    const auto restored = costly.module->restore(save);
    check(restored->snapshot().battlefield.move_cost == std::vector<std::uint8_t>(64, 2) &&
              restored->save() == save,
          "A restored fight keeps each square's cost");
    auto plain = arrange({{"Walker", rules::Side::party, {1, 3}, creature(50)},
                          {"Kobold", rules::Side::opposition, {7, 7}, creature(50)}},
                         9);
    const auto now = plain.session->save();
    // Width, height, 64 squares, no plants and no heights: the cost count
    // is the 71st value.
    std::size_t at = 0;
    for (int value = 0; value < 70; ++value)
    {
        at = now.find(' ', at) + 1;
    }
    check(now.compare(at, 2, "0 ") == 0, "A fight without costs records none");
    auto older = without_ally_ending(now);
    older.erase(at, 2);
    older.replace(older.find("OGORIGINALCOMBAT 32"), 19, "OGORIGINALCOMBAT 27");
    const auto read = plain.module->restore(older);
    check(read->snapshot().battlefield.move_cost.empty() && read->save() == now,
          "A format 27 checkpoint reads with no costs");
    checkpoint_square_cost_values(costly, at);
}

// The same fight, restored to move as the original or not (the game's
// Original movement option).
void move_as(Fight &fight, bool original)
{
    fight.module->move_as_the_original(original);
    fight.session = fight.module->restore(fight.session->save());
}

// The Original movement option, on by default (docs/CAMPAIGN-GUIDE.md). On, a
// fight moves as the original (Curse's cbtacts.pas CombatMoveCreature,
// cbtmap.pas ProbeDirection, combatai.pas AiCanStep, combat.pas's move menu):
// a square costs its terrain table's cost, a diagonal step may pass a wall's
// corner, the computer steps only while it keeps some movement (Pool of
// Radiance's spends its last half-moves) and a last half-move is lost as a
// move ends. Off, it moves as OpenGoldBox did before.
void the_original_movement_option()
{
    for (const bool original : {true, false})
    {
        const std::string setting = original ? "On: " : "Off: ";
        auto costly = arrange({{"Walker", rules::Side::party, {1, 3}, creature(50)},
                               {"Kobold", rules::Side::opposition, {7, 7}, creature(50)}},
                              9, {}, 100, GoldBoxGame::curse_of_the_azure_bonds, false, false,
                              [](rules::Encounter &encounter)
                              {
                                  encounter.battlefield.move_cost.assign(64, 1);
                                  encounter.battlefield.move_cost[3 * 8 + 2] = 4;
                              });
        move_as(costly, original);
        until_turn_of(*costly.session, "Walker");
        const int before = view_of(costly.session->snapshot(), "Walker").movement_feet;
        check(costly.session->submit(order(*costly.session, "move", {}, rules::Cell{2, 3})),
              setting + "the walker steps onto ground costing 4");
        check(before - view_of(costly.session->snapshot(), "Walker").movement_feet ==
                  (original ? 20 : 5),
              setting + "it pays 4 straight steps, or 1 off");
        auto walled = arrange({{"Walker", rules::Side::party, {0, 0}, creature(50)},
                               {"Kobold", rules::Side::opposition, {7, 7}, creature(50)}},
                              9, {{1, 0}, {0, 1}}, 100, GoldBoxGame::curse_of_the_azure_bonds);
        move_as(walled, original);
        until_turn_of(*walled.session, "Walker");
        check(offered(*walled.session, "move", {}, rules::Cell{1, 1}).has_value() == original,
              setting + "walled in on two sides, it steps out between the walls' corners only on");
        for (const auto game :
             {GoldBoxGame::pool_of_radiance, GoldBoxGame::curse_of_the_azure_bonds})
        {
            auto walker = creature(50);
            walker.movement = 3;
            auto chase = arrange({{"Target", rules::Side::party, {7, 3}, creature(500)},
                                  {"Walker", rules::Side::opposition, {0, 3}, walker}},
                                 5, {}, 100, game);
            move_as(chase, original);
            auto &session = *chase.session;
            const auto first_round = session.snapshot().round;
            play_until(
                session,
                [&](const std::string &actor)
                {
                    return order(session, actor == "Walker" ? "quick" : "end");
                },
                [&]
                {
                    return session.snapshot().round > first_round;
                });
            const bool keeps_some = original && game != GoldBoxGame::pool_of_radiance;
            check(view_of(session.snapshot(), "Walker").cell == rules::Cell{keeps_some ? 2 : 3, 3},
                  setting + "movement 3 walks two squares where the computer keeps its last "
                            "half-moves, three where it spends them");
        }
        auto walker = creature(50);
        walker.movement = 6;
        auto mover = arrange({{"Walker", rules::Side::party, {0, 0}, walker},
                              {"Kobold", rules::Side::opposition, {7, 7}, creature(50)}},
                             9, {}, 100, GoldBoxGame::curse_of_the_azure_bonds);
        move_as(mover, original);
        until_turn_of(*mover.session, "Walker");
        check(mover.session->submit(order(*mover.session, "move", {}, rules::Cell{4, 3})),
              setting + "three diagonal steps and a straight one: 11 of its 12 half-moves");
        check(view_of(mover.session->snapshot(), "Walker").movement_feet == (original ? 0 : 2),
              setting + "the half-move left is lost, or kept off");
    }
}

void a_native_move_can_be_undone()
{
    for (const auto game : gold_box_games)
    {
        if (is_buck_rogers(game))
        {
            continue;
        }
        auto walker = creature(50);
        walker.movement = 4;
        auto fight = arrange({{"Walker", rules::Side::party, {4, 2}, walker},
                              {"Foe", rules::Side::opposition, {7, 7}, creature(100)}},
                             7, {}, 100, game);
        auto &session = *fight.session;
        until_turn_of(session, "Walker");
        const auto initial = view_of(session.snapshot(), "Walker");
        check(!offered(session, "undo_move"), "Before a move there is nothing to undo");
        session.submit(order(session, "move", {}, rules::Cell{3, 2}));
        session.submit(order(session, "move", {}, rules::Cell{2, 2}));
        const auto mid_move = session.save();
        auto replay = fight.module->restore(mid_move);
        check(replay->save() == mid_move && view_of(session.snapshot(), "Walker").facing_left,
              "The second step and the original move start survive a checkpoint");
        const auto undo = order(session, "undo_move");
        check(session.submit(undo) && replay->submit(undo) && session.save() == replay->save(),
              "The restored move and the live move undo identically");
        const auto back = view_of(session.snapshot(), "Walker");
        check(back.cell == initial.cell && back.facing_left == initial.facing_left &&
                  back.movement_feet == initial.movement_feet && !offered(session, "undo_move"),
              "Escape restores the entire manual move's position, facing and allowance once");

        // A restored board whose old square is occupied must keep both icons in place.
        // The last five text fields of a moving checkpoint are the saved Move origin.
        auto blocked = mid_move;
        auto pos = blocked.size() - 1;
        for (int n = 0; n < 5; ++n)
        {
            pos = blocked.rfind(' ', pos - 1);
        }
        auto historical = mid_move.substr(0, pos + 1);
        const auto tag = historical.find("OGORIGINALCOMBAT ");
        historical.replace(tag + std::string_view("OGORIGINALCOMBAT ").size(), 2,
                           game == GoldBoxGame::dark_queen_of_krynn ? "33" : "32");
        auto migrated = fight.module->restore(historical);
        check(view_of(migrated->snapshot(), "Walker").cell == rules::Cell{2, 2} &&
                  !offered(*migrated, "undo_move"),
              "An old checkpoint starts at its committed square");
        migrated->submit(order(*migrated, "move", {}, rules::Cell{1, 2}));
        migrated->submit(order(*migrated, "undo_move"));
        check(view_of(migrated->snapshot(), "Walker").cell == rules::Cell{2, 2},
              "A new reversible move starts at the migrated position");
        blocked.replace(pos + 1, 3, "7 7");
        auto obstructed = fight.module->restore(blocked);
        obstructed->submit(order(*obstructed, "undo_move"));
        check(view_of(obstructed->snapshot(), "Walker").cell == rules::Cell{2, 2} &&
                  actor_name(*obstructed) != "Walker" && !offered(*obstructed, "undo_move"),
              "An occupied old square consumes the turn without overwriting either creature");

        session.submit(order(session, "move", {}, rules::Cell{0, 2}));
        const bool closes = game == GoldBoxGame::pool_of_radiance ||
                            game == GoldBoxGame::curse_of_the_azure_bonds ||
                            game == GoldBoxGame::gateway_to_the_savage_frontier;
        check(offered(session, "undo_move").has_value() != closes,
              "Only the three early movement menus close as the last movement is spent");
        session.submit(order(session, "end"));
        check(!offered(session, "undo_move"), "A finished turn cannot undo an old move");
    }
    auto aurak = creature(100);
    aurak.effects.push_back(
        {original::canonical_effect(213, GoldBoxGame::dark_queen_of_krynn), 0, 255, false});
    auto shape = arrange({{"Aurak", rules::Side::party, {4, 2}, aurak},
                          {"Foe", rules::Side::opposition, {7, 7}, creature(100)}},
                         7, {}, 100, GoldBoxGame::dark_queen_of_krynn);
    until_turn_of(*shape.session, "Aurak");
    shape.session->submit(order(*shape.session, "move", {}, rules::Cell{3, 2}));
    shape.session->submit(order(*shape.session, "undo_move"));
    check(!view_of(shape.session->snapshot(), "Aurak").facing_left,
          "A Dark Queen combatant with the original blazing shape marker faces east after undo");
    for (int hp : {1, 100})
    {
        auto guard = creature(100);
        guard.thac0 = -20;
        guard.attacks[0] = {2, 1, 1, 25};
        guard.initiative_bonus = 12;
        auto walker = creature(hp);
        walker.initiative_bonus = -6;
        auto fight = arrange({{"Guard", rules::Side::opposition, {3, 2}, guard},
                              {"Walker", rules::Side::party, {4, 4}, walker}},
                             61);
        auto &session = *fight.session;
        session.submit(order(session, "guard"));
        const auto destination = hp == 1 ? rules::Cell{4, 1} : rules::Cell{3, 3};
        session.submit(order(session, "move", {}, destination));
        const auto after = view_of(session.snapshot(), "Walker");
        check(after.hit_points < hp &&
                  logged(session, "{attacker} strikes from guard.", "Guard") == 1,
              "The guard really deals damage during movement");
        if (hp == 1)
        {
            const auto route = session.movement_cues();
            check(route.size() == 1 && route.front().from == rules::Cell{4, 4} &&
                      route.front().to == after.cell && after.cell != destination,
                  "The interrupted route stops on the square the walker actually reached");
            check(!offered(session, "undo_move"), "An incapacitated mover cannot undo the hit");
            continue;
        }
        session.submit(order(session, "undo_move"));
        check(view_of(session.snapshot(), "Walker").hit_points == after.hit_points,
              "The original square returns with the damage still incurred");
        session.submit(order(session, "move", {}, rules::Cell{3, 3}));
        check(logged(session, "{attacker} strikes from guard.", "Guard") == 1,
              "Re-entering does not restore the guard's spent reaction");
    }
}

// The squares a fighter reaches are kept while its grid and budget stay as they
// were. At every turn and step, a session restored from the save has kept
// nothing, so what it finds is what the kept answer must equal.
void the_kept_reach_is_the_one_a_fresh_search_finds()
{
    auto walker = creature(50);
    walker.movement = 6;
    auto fight = arrange({{"Walker", rules::Side::party, {0, 0}, walker},
                          {"Kobold", rules::Side::opposition, {7, 7}, creature(50)}},
                         9, {{1, 1}}, 100, GoldBoxGame::curse_of_the_azure_bonds);
    auto &session = *fight.session;
    until_turn_of(session, "Walker");
    const auto matches_a_fresh_search = [&](const std::string &when)
    {
        const auto actor = session.snapshot().actor;
        const auto kept = session.movement_reach(actor);
        check(!kept.empty(), when + ": the walker can reach squares");
        check(kept == fight.module->restore(session.save())->movement_reach(actor),
              when + ": the kept reach is a fresh search's");
    };
    matches_a_fresh_search("On its first turn");
    matches_a_fresh_search("Asked again");
    check(session.submit(order(session, "move", {}, rules::Cell{2, 0})), "The walker steps");
    matches_a_fresh_search("After a step");
    check(session.submit(order(session, "move", {}, rules::Cell{2, 2})), "The walker steps again");
    matches_a_fresh_search("After a second step");
    check(offered(session, "undo_move").has_value(), "The walker may take back its move");
    check(session.submit(order(session, "undo_move")), "The walker takes back its move");
    matches_a_fresh_search("After undoing the move");
    check(session.submit(order(session, "move", {}, rules::Cell{2, 2})),
          "The walker steps again after undoing");
    check(session.submit(order(session, "end")), "The walker ends its turn");
    until_turn_of(session, "Kobold");
    check(session.submit(order(session, "move", {}, rules::Cell{4, 4})),
          "The kobold comes within the walker's reach");
    until_turn_of(session, "Walker");
    matches_a_fresh_search("On its next turn");
}

// A guard strikes an enemy that comes next to it; one that only ended its
// actions does not (cbtacts.pas, GuardersAttack).
void a_guard_strikes_who_comes_near()
{
    for (const bool guards : {true, false})
    {
        auto kobold = creature(50, 0);
        kobold.movement = 6;
        auto fight = arrange({{"Guard", rules::Side::party, {1, 3}, creature(50)},
                              {"Kobold", rules::Side::opposition, {5, 3}, kobold}},
                             3);
        auto &session = *fight.session;
        bool came = false;
        play_until(
            session,
            [&](const std::string &actor)
            {
                if (actor == "Guard")
                {
                    return order(session, guards ? "guard" : "end");
                }
                const bool ready =
                    logged(session, "{name} takes a defensive stance.") > 0 || !guards;
                if (ready && !came && session.snapshot().round > 1)
                {
                    came = true;
                    return order(session, "move", {}, rules::Cell{2, 3});
                }
                return order(session, "end");
            },
            [&]
            {
                return came;
            });
        check(came, "The kobold comes next to the guard");
        check(logged(session, "{attacker} strikes from guard.", "Guard") == (guards ? 1 : 0),
              guards ? "The guard strikes it" : "One not guarding does not");
    }
}

// Stepping away from an enemy draws its free attack, as from behind
// (cbtacts.pas, AttacksOfOpportunity).
void leaving_an_enemy_draws_a_free_attack()
{
    auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, creature(50)},
                          {"Kobold", rules::Side::opposition, {4, 3}, creature(50, 0)}},
                         5);
    auto &session = *fight.session;
    bool left = false;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Kobold")
            {
                left = true;
                return order(session, "move", {}, rules::Cell{7, 3});
            }
            return order(session, "end");
        },
        [&]
        {
            return left;
        });
    check(logged(session, "{attacker} strikes {name} leaving.", "Fighter") == 1,
          "The fighter strikes the kobold as it leaves");
    check(logged(session, "{attacker} hits {name} for {damage}.", "Fighter") +
                  logged(session, "{attacker} misses {name}.", "Fighter") ==
              1,
          "Once");
}

// Delay: the creature acts again later in the round, at initiative 1 (combat.pas, DoneMenu).
void delay_acts_later_in_the_round()
{
    auto fight = arrange({{"A", rules::Side::party, {0, 1}, creature(20)},
                          {"B", rules::Side::party, {0, 3}, creature(20)},
                          {"C", rules::Side::party, {0, 5}, creature(20)},
                          {"Kobold", rules::Side::opposition, {7, 3}, creature(20, 0)}},
                         9);
    auto &session = *fight.session;
    const auto first = actor_name(session);
    session.submit(order(session, "delay"));
    check(view_of(session.snapshot(), first).initiative == 1, "Delaying leaves initiative 1");
    check(actor_name(session) != first || session.snapshot().combatants.front().initiative == 1,
          "Another acts first unless all are at 1");
    bool again = false;
    play_until(
        session,
        [&](const std::string &actor)
        {
            again = actor == first && session.snapshot().round == 1;
            return order(session, "end");
        },
        [&]
        {
            return again || session.snapshot().round > 1;
        });
    check(again, first + " acts again in the same round");
}

// Treasures and Dark Queen move each delayer behind the entire existing
// queue, including untouched combatants already at initiative one.
void delayed_turns_keep_their_order()
{
    for (const auto game :
         {GoldBoxGame::treasures_of_the_savage_frontier, GoldBoxGame::dark_queen_of_krynn})
    {
        for (unsigned seed = 1; seed <= 12; ++seed)
        {
            auto last = creature(50);
            last.initiative_bonus = -10;
            auto first = last;
            first.initiative_bonus = 10;
            auto fight = arrange({{"First", rules::Side::party, {0, 1}, first},
                                  {"Second", rules::Side::party, {0, 3}, last},
                                  {"Third", rules::Side::opposition, {6, 5}, last}},
                                 seed, {}, 100, game);
            auto &session = *fight.session;
            check(actor_name(session) == "First", "Highest initiative starts the round");
            // Formats 32 and 33 used to write an empty queue for these games.
            // Replace the two queued IDs immediately before the three fighter records.
            auto legacy = session.save();
            const auto roster = legacy.find("3 1 5:First ");
            check(roster != std::string::npos && roster >= 6,
                  "The fixture contains three fighters");
            const auto old_queue = legacy.substr(roster - 6, 6);
            check(old_queue == "2 2 3 " || old_queue == "2 3 2 ", "Two unacted IDs were queued");
            legacy.replace(roster - 6, 6, "0 ");
            auto migrated = fight.module->restore(legacy);
            migrated->submit(order(*migrated, "delay"));
            check(actor_name(*migrated) == "Second",
                  "An older checkpoint retains its unacted fighters");
            migrated->submit(order(*migrated, "end"));
            check(actor_name(*migrated) == "Third",
                  "Tied legacy turns resume in stable roster order");

            session.submit(order(session, "delay"));
            const auto second = actor_name(session);
            check(second != "First", "An untouched initiative-one fighter acts before the delayer");
            session.submit(order(session, "delay"));
            const auto third = actor_name(session);
            check(third != "First" && third != second, "The second delay also joins the tail");
            auto restored = fight.module->restore(session.save());
            for (auto *play : {&session, restored.get()})
            {
                play->submit(order(*play, "end"));
                check(actor_name(*play) == "First", "The earliest delayer goes first");
                play->submit(order(*play, "delay"));
                check(actor_name(*play) == second, "Delaying again yields to the other delayer");
                play->submit(order(*play, "end"));
                check(actor_name(*play) == "First", "The remaining delayer is last");
                play->submit(order(*play, "end"));
                check(play->snapshot().round == 2, "The exhausted queue ends the round");
            }
            check(session.save() == restored->save(), "The turn order and dice survive reloading");
        }
    }
}

// Use DOS character and equipment records, then resolve the whole attack.
// Test the damage itself even when the log puts roll details between events.
void a_thief_backstabs_from_behind()
{
    struct Case
    {
        std::uint8_t thief_level;
        bool multiclass;
        int weapon, armor;
        bool rear, engaged;
        int damage;
    };

    const std::array cases{
        Case{1, false, -1, -1, true, true, 2}, Case{3, false, 8, 50, true, true, 2},
        Case{4, false, 7, -1, true, true, 3},  Case{5, true, 35, 50, true, true, 3},
        Case{7, true, 36, 50, true, true, 3},  Case{8, true, 37, 50, true, true, 4},
        Case{9, false, 8, 50, true, true, 4},  Case{0, false, 8, 50, true, true, 1},
        Case{8, true, 33, 50, true, true, 1},  Case{8, true, 8, 51, true, true, 1},
        Case{8, true, 8, 50, false, true, 1},  Case{8, true, 8, 50, true, false, 1},
    };
    for (const auto &test : cases)
    {
        auto record = kobold_record();
        record.race = test.multiclass ? 1 : 7;
        record.levels.thief = test.thief_level;
        record.levels.fighter = test.multiclass ? 4 : 0;
        std::vector<original::CarriedItem> carried;
        const auto equip = [&](int type, std::uint8_t slot)
        {
            if (type < 0)
            {
                return;
            }
            original::CarriedItem item;
            item.item.type = static_cast<std::uint8_t>(type);
            item.item.readied_raw = 1;
            item.type.worn_location = slot;
            item.type.small_medium_damage = {1, 1, 0};
            carried.push_back(item);
        };
        equip(test.weapon, 0);
        equip(test.armor, 2);
        auto striker = original::combatant_from_record(record, carried);
        check(striker.thief_level == test.thief_level &&
                  striker.class_levels[static_cast<std::size_t>(original::ClassSlot::fighter)] ==
                      (test.multiclass ? 4 : 0),
              "The fight uses the thief's actual class level");
        striker.attacks[0] = {2, 1, 1, 0};
        striker.thac0 = 0;
        striker.initiative_bonus = 10;
        auto fighter = creature(50);
        fighter.initiative_bonus = 30;
        auto bowman = creature(50);
        bowman.initiative_bonus = 20;
        bowman.missile = original::Missile{.range = 7, .loaded = true, .quantity = 6};
        const rules::Cell position = test.rear ? rules::Cell{3, 4} : rules::Cell{3, 2};
        bool hit = false;
        for (std::uint64_t seed = 1; seed <= 20 && !hit; ++seed)
        {
            auto fight = arrange({{"Fighter", rules::Side::party, {2, 3}, fighter},
                                  {"Bowman", rules::Side::party, {3, 1}, bowman},
                                  {"Thief", rules::Side::party, position, striker},
                                  {"Ogre", rules::Side::opposition, {3, 3}, creature(1000, 1)}},
                                 seed);
            auto &session = *fight.session;
            check(actor_name(session) == "Fighter", "The frontal engagement begins");
            check(session.submit(test.engaged ? order(session, "melee", "Ogre")
                                              : order(session, "end")),
                  "The first fighter attacks or yields");
            check(actor_name(session) == "Bowman", "The bowman next sets the defender's facing");
            check(session.submit(test.engaged ? order(session, "ranged", "Ogre")
                                              : order(session, "end")),
                  "The bowman attacks from the north or yields");
            check(actor_name(session) == "Thief", "Now check the thief's strike");
            const int before = view_of(session.snapshot(), "Ogre").hit_points;
            check(session.submit(order(session, "melee", "Ogre")), "The thief attacks");
            const int damage = before - view_of(session.snapshot(), "Ogre").hit_points;
            check((logged(session, "{attacker} backstabs {name}.", "Thief") > 0) ==
                      (test.damage > 1),
                  "The equipment, facing and earlier attacks decide whether the thief backstabs");
            if (damage)
            {
                check(damage == test.damage, "A level-" + std::to_string(test.thief_level) +
                                                 " thief's one-point blow deals " +
                                                 std::to_string(test.damage));
                hit = true;
            }
        }
        check(hit, "Each backstab test case includes a successful attack");
    }
}

void the_native_elf_weapon_bonus_changes_accuracy_only()
{
    for (auto game : gold_box_games)
    {
        if (is_buck_rogers(game))
        {
            continue;
        }
        const bool early = game == GoldBoxGame::pool_of_radiance ||
                           game == GoldBoxGame::curse_of_the_azure_bonds ||
                           game == GoldBoxGame::gateway_to_the_savage_frontier;
        const bool broad =
            game == GoldBoxGame::unlimited_adventures || game == GoldBoxGame::dark_queen_of_krynn;
        auto record = kobold_record();
        record.game = game;
        record.max_hit_points = 60;
        auto profile = [&](original::Race race, unsigned type)
        {
            record.race = static_cast<std::uint8_t>(original::record_race(race, game));
            original::CarriedItem weapon{};
            weapon.item.type = static_cast<std::uint8_t>(type);
            weapon.item.readied_raw = 1;
            weapon.item.magic_bonus = 2;
            weapon.type.worn_location = 0;
            weapon.type.range = type >= 21 && type <= 27 ? 6 : 1;
            weapon.type.small_medium_damage = {1, 4, 1};
            return original::combatant_from_record(record, {&weapon, 1});
        };
        const auto human = krynn_game(game) ? original::Race::krynn_human : original::Race::human;
        const auto half =
            krynn_game(game) ? original::Race::krynn_half_elf : original::Race::half_elf;
        for (unsigned type = 0; type <= 100; ++type)
        {
            const bool eligible =
                early ? (type == 36 || type == 37 || (type >= 41 && type <= 44))
                      : (type == 18 || type == 19 ||
                         (type >= (broad ? 21U : 22U) && type <= (broad ? 27U : 26U)));
            const auto ordinary = profile(human, type);
            const auto mixed = profile(half, type);
            check(ordinary.thac0 == mixed.thac0, "A half-elf receives no elf weapon adjustment");
            for (auto elf :
                 {krynn_game(game) ? original::Race::silvanesti_elf : original::Race::elf,
                  krynn_game(game) ? original::Race::qualinesti_elf : original::Race::elf})
            {
                const auto equipped = profile(elf, type);
                check(
                    equipped.thac0 == ordinary.thac0 - static_cast<int>(eligible) &&
                        equipped.attacks == ordinary.attacks &&
                        equipped.large_attack == ordinary.large_attack &&
                        original::Combatant::decode(equipped.encode(), game) == equipped,
                    "The campaign profile's native elf weapon changes only accuracy and survives a reload");
            }
        }
        // The same d20 at the accuracy boundary connects only for the elf.
        // A hit by either wielder rolls the ordinary weapon damage.
        const auto sword = early ? 36U : 18U;
        const auto elf = krynn_game(game) ? original::Race::silvanesti_elf : original::Race::elf;
        auto strike = [&](original::Race race, unsigned seed)
        {
            auto fighter = profile(race, sword);
            fighter.initiative_bonus = 12;
            auto battle = arrange({{"Fighter", rules::Side::party, {2, 2}, fighter},
                                   {"Guard", rules::Side::opposition, {3, 2}, creature(60)}},
                                  seed, {}, 100, game);
            until_turn_of(*battle.session, "Fighter");
            const auto command = order(*battle.session, "melee", "Guard");
            auto reloaded = battle.module->restore(battle.session->save());
            battle.session->submit(command);
            reloaded->submit(command);
            check(reloaded->save() == battle.session->save(),
                  "A saved weapon attack replays exactly");
            return 60 - view_of(battle.session->snapshot(), "Guard").hit_points;
        };
        bool hits_at_boundary = false, shared_hit = false;
        for (unsigned seed = 1; seed < 180 && !(hits_at_boundary && shared_hit); ++seed)
        {
            const int elven = strike(elf, seed), ordinary = strike(human, seed);
            hits_at_boundary |= elven > 0 && ordinary == 0;
            if (ordinary > 0)
            {
                check(ordinary == elven, "A hit for both races rolls identical sword damage");
                shared_hit = true;
            }
        }
        check(hits_at_boundary && shared_hit, "A native elf's +1 makes the same d20 hit");
    }
}

void later_thieves_backstab_with_native_weapons()
{
    for (auto game :
         {GoldBoxGame::treasures_of_the_savage_frontier, GoldBoxGame::unlimited_adventures,
          GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::champions_of_krynn,
          GoldBoxGame::death_knights_of_krynn, GoldBoxGame::pool_of_radiance})
    {
        for (int type : {-1, 3, 4, 7, 8, 13, 17, 18, 19, 20, 63, 66, 67, 68})
        {
            auto thief = kobold_record();
            thief.game = game;
            thief.levels.thief = 17;
            original::CarriedItem mail{};
            mail.item.type = 54;
            mail.item.readied_raw = 1;
            mail.type.worn_location = 2;
            std::vector<original::CarriedItem> items{mail};
            if (type >= 0)
            {
                original::CarriedItem blade{};
                blade.item.type = static_cast<std::uint8_t>(type);
                blade.item.readied_raw = 1;
                blade.type.worn_location = 0;
                blade.type.small_medium_damage = {1, 1, 0};
                items.push_back(blade);
            }
            const bool allowed =
                game != GoldBoxGame::pool_of_radiance &&
                (type < 0 || type == 3 || type == 4 || (type >= 17 && type <= 19) || type == 67 ||
                 (type == 13 && game == GoldBoxGame::unlimited_adventures) ||
                 (type == 63 && (game == GoldBoxGame::unlimited_adventures || vga_engine(game))));
            auto profile = original::combatant_from_record(thief, items);
            check(profile.backstabs == allowed &&
                      original::Combatant::decode(profile.encode())->backstabs == allowed,
                  "A thief in mail retains the DOS empty-hand and weapon eligibility on a reload");
            if (!allowed || (type != 4 && type != 63) ||
                (!vga_engine(game) && game != GoldBoxGame::unlimited_adventures))
            {
                continue;
            }
            profile.thac0 = -20;
            profile.initiative_bonus = -4;
            auto ally = creature(100);
            ally.initiative_bonus = 12;
            auto target = creature(400);
            target.initiative_bonus = -8;
            auto fight = arrange({{"Ally", rules::Side::party, {4, 3}, ally},
                                  {"Thief", rules::Side::party, {2, 3}, profile},
                                  {"Target", rules::Side::opposition, {3, 3}, target}},
                                 13, {}, 100, game);
            auto &session = *fight.session;
            session.submit(order(session, "melee", "Target"));
            until_turn_of(session, "Thief");
            const int before = view_of(session.snapshot(), "Target").hit_points;
            session.submit(order(session, "melee", "Target"));
            check(logged(session, "{attacker} backstabs {name}.", "Thief") == 1 &&
                      before - view_of(session.snapshot(), "Target").hit_points == 5,
                  "The level-17 thief's one-point blow backstabs behind an engaged enemy for five");
            auto front = arrange({{"Thief", rules::Side::party, {2, 3}, profile},
                                  {"Target", rules::Side::opposition, {3, 3}, target}},
                                 13, {}, 100, game);
            until_turn_of(*front.session, "Thief");
            front.session->submit(order(*front.session, "melee", "Target"));
            check(logged(*front.session, "{attacker} backstabs {name}.", "Thief") == 0,
                  "The same eligible weapon does not backstab a target facing its attacker");
        }
    }
}

// Curse's thief backstabs in any armor with a weapon of type 97 too, as a
// dual-class human with thief levels does once its new class passes the
// level it had at the change, those levels then counting (cbtacts.pas,
// IsBackstab, CalcWeaponDamage; classcal.pas, EarlierClassActive). Pool's
// thief in mail does not.
void curse_backstabs_in_armor_and_from_an_earlier_class()
{
    por::ItemTemplate mail_type;
    mail_type.worn_location = 2;
    por::ItemRecord mail;
    mail.type = 54;
    mail.readied_raw = 1;
    por::ItemTemplate weapon_type;
    weapon_type.worn_location = 0;
    por::ItemRecord weapon;
    weapon.type = 97;
    weapon.readied_raw = 1;
    const std::array carried{original::CarriedItem{mail, mail_type},
                             original::CarriedItem{weapon, weapon_type}};
    por::CharacterRecord thief;
    thief.race = 7;
    thief.levels.thief = 1;
    for (const auto game : {GoldBoxGame::pool_of_radiance, GoldBoxGame::curse_of_the_azure_bonds})
    {
        thief.game = game;
        const bool curse = game == GoldBoxGame::curse_of_the_azure_bonds;
        check(original::combatant_from_record(thief, carried).backstabs == curse,
              curse ? "Curse's thief backstabs in mail with a weapon of type 97"
                    : "Pool's thief in mail does not");
    }
    por::CharacterRecord changed;
    changed.game = GoldBoxGame::curse_of_the_azure_bonds;
    changed.race = 7;
    changed.levels.fighter = 5;
    changed.levels_before_class_change.thief = 4;
    changed.level_at_class_change = 4;
    const auto active = original::combatant_from_record(changed, {});
    check(active.backstabs && active.thief_level == 4,
          "A fighter of level 5, a thief of 4 before, backstabs as a level-4 thief");
    changed.level_at_class_change = 5;
    check(!original::combatant_from_record(changed, {}).backstabs,
          "Before passing its level at the change, it does not");
}

// Curse's defender turns to face only its first attacker, so a thief
// opposite that one after a second attacker backstabs, for (level - 1) div 4
// + 2 times the damage; Pool's turns for the second too, and the thief is
// then at its side (cbtacts.pas, MakeAttack, IsBackstab, CalcWeaponDamage).
void curse_defender_turns_only_for_its_first_attacker()
{
    for (const auto game : {GoldBoxGame::curse_of_the_azure_bonds, GoldBoxGame::pool_of_radiance})
    {
        const bool curse = game == GoldBoxGame::curse_of_the_azure_bonds;
        auto fourth = creature(50);
        fourth.thief_level = 4;
        fourth.backstabs = true;
        auto fight = arrange({{"A", rules::Side::party, {2, 3}, creature(50)},
                              {"B", rules::Side::party, {3, 2}, creature(50)},
                              {"Thief", rules::Side::party, {4, 3}, fourth},
                              {"Ogre", rules::Side::opposition, {3, 3}, creature(1000, 0)}},
                             13, {}, 100, game);
        auto &session = *fight.session;
        const std::vector<std::string> order_of_attacks{"A", "B", "Thief"};
        std::size_t attacked = 0;
        play_until(
            session,
            [&](const std::string &actor)
            {
                if (actor == "Ogre")
                {
                    return order(session, "end");
                }
                if (attacked >= order_of_attacks.size() || actor != order_of_attacks[attacked])
                {
                    return order(session, "delay");
                }
                ++attacked;
                return order(session, "melee", "Ogre");
            },
            [&]
            {
                return attacked == order_of_attacks.size() || session.snapshot().round > 1;
            });
        check(attacked == order_of_attacks.size(), "All three attack in the first round");
        check((logged(session, "{attacker} backstabs {name}.", "Thief") > 0) == curse,
              curse ? "Curse's ogre still faces A, and the thief behind it backstabs"
                    : "Pool's ogre turned to B, and the thief does not backstab");
        const auto &entries = session.snapshot().log_entries;
        for (std::size_t n = 0; n + 1 < entries.size(); ++n)
        {
            if (entries[n].message.source == "{attacker} backstabs {name}." &&
                entries[n + 1].message.source == "{attacker} hits {name} for {damage}.")
            {
                const int damage = std::stoi(entries[n + 1].message.arguments[2].value);
                check(damage == 2 || damage == 4,
                      "A level-4 thief backstabs for twice a 1d2 blow in Curse");
            }
        }
    }
}

// Whether the creature is offered a spell from its Cast menu.
bool offered_to_cast(const rules::CombatSession &session, int spell)
{
    return std::ranges::any_of(session.legal_commands(),
                               [spell](const rules::Command &c)
                               {
                                   return c.verb == "cast" &&
                                          c.item == static_cast<unsigned>(spell);
                               });
}

// Curse's human with armor readied is not offered a magic-user's spell in a
// fight; a ranger above level 8 is (magic.pas, ClassCanCastSpell). Pool of
// Radiance offers it.
void curse_armor_keeps_magic_user_spells_back()
{
    constexpr int magic_missile = 15;
    std::vector<std::uint8_t> raw_mail(63);
    raw_mail[46] = 1;
    raw_mail[52] = raw_mail[57] = 1;
    const auto mail = opengold::por::decode_items(raw_mail)->front();
    opengold::por::ItemTemplate mail_type;
    mail_type.worn_location = 2;
    mail_type.class_restrictions = 255;
    mail_type.protection_raw = 0x80 | 55;
    const std::array<original::CarriedItem, 1> gear{{{mail, mail_type}}};
    std::vector<opengold::por::ItemTemplate> item_types(2);
    item_types[1] = mail_type;
    for (const auto game : {GoldBoxGame::curse_of_the_azure_bonds, GoldBoxGame::pool_of_radiance})
    {
        for (const bool ranger : {false, true})
        {
            auto caster = kobold_record();
            caster.game = game;
            caster.race = 7;
            caster.item_limit = 255;
            caster.max_hit_points = caster.current.hit_points_raw = 50;
            caster.current_abilities.intelligence = 17;
            caster.levels.mage = ranger ? 0 : 1;
            caster.levels.ranger = ranger ? 9 : 0;
            caster.memorized_spells = {magic_missile};
            auto fight = arrange(
                {{"Caster",
                  rules::Side::party,
                  {3, 3},
                  original::combatant_from_record(caster, gear)},
                 {"Kobold", rules::Side::opposition, {6, 3}, creature(50, 0)}},
                61, {}, 100, game, false, false,
                [&](rules::Encounter &encounter)
                {
                    auto &hero = encounter.participants.front();
                    hero.character_record = original::encode_fight_record(caster);
                    hero.inventory.push_back(
                        {7, opengold::por::original_item_key(mail), 1, 0, "Mail"});
                },
                item_types);
            until_turn_of(*fight.session, "Caster");
            const bool curse = game == GoldBoxGame::curse_of_the_azure_bonds;
            const bool offered = !curse || ranger;
            check(offered_to_cast(*fight.session, magic_missile) == offered,
                  !curse   ? "Pool's magic-user in mail may cast Magic Missile"
                  : ranger ? "Curse's ranger of level 9 in mail may cast it"
                           : "Curse's human magic-user in mail may not");
        }
    }
}

// Curse's scroll is read by a magic-user or cleric; anyone else (a thief at
// most level 9) says "oops!", and its spell is spent with the turn
// (viewchar.pas, UseItem). Pool of Radiance lets anyone read it.
void curse_scrolls_need_a_caster()
{
    constexpr int magic_missile = 15;
    for (const auto game : {GoldBoxGame::curse_of_the_azure_bonds, GoldBoxGame::pool_of_radiance})
    {
        for (const auto slot : {original::ClassSlot::fighter, original::ClassSlot::magic_user})
        {
            auto reader = creature(50);
            reader.class_levels[static_cast<std::size_t>(slot)] = 1;
            reader.items = {{0, true, true, 11, true, {magic_missile, 0, 0}, 0, 1}};
            auto fight = arrange({{"Reader", rules::Side::party, {3, 3}, reader},
                                  {"Kobold", rules::Side::opposition, {6, 3}, creature(50, 0)}},
                                 67, {}, 100, game);
            auto &session = *fight.session;
            until_turn_of(session, "Reader");
            const auto use = use_command(session, 0, magic_missile);
            check(use && session.submit(*use), "The reader uses the scroll");
            const bool misreads = game == GoldBoxGame::curse_of_the_azure_bonds &&
                                  slot == original::ClassSlot::fighter;
            check((logged(session, "{name} oops!") == 1) == misreads,
                  misreads ? "Curse's fighter misreads the scroll" : "The scroll is read");
            if (misreads)
            {
                check(left_by_fight(session, "Reader").items.empty() &&
                          logged(session, "{name} casts {spell}.") == 0,
                      "Its spell is spent, and nothing is cast");
            }
        }
    }
}

// An old fight checkpoint can retain the starting ranger class on the native
// equipment record while its live combat profile has lost the ninth level.
void a_drained_ranger_loses_the_arcane_scroll_menu()
{
    for (const auto game : {GoldBoxGame::secret_of_the_silver_blades,
                            GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::unlimited_adventures})
    {
        for (const int live : {8, 9})
        {
            por::CharacterRecord record;
            record.game = game;
            record.race = static_cast<std::uint8_t>(krynn_game(game) ? 6 : 7);
            record.levels.ranger = 9;
            record.current_abilities.intelligence = record.abilities.intelligence = 16;
            auto ranger = creature(50);
            ranger.class_levels[static_cast<std::size_t>(original::ClassSlot::ranger)] = live;
            ranger.items = {{0, true, true, 11, true, {15, 0, 0}, 0, 1}};
            auto fight = arrange({{"Ranger", rules::Side::party, {2, 3}, ranger},
                                  {"Target", rules::Side::opposition, {5, 3}, creature(50)}},
                                 67, {}, 100, game, false, false,
                                 [&](rules::Encounter &encounter)
                                 {
                                     encounter.participants.front().character_record =
                                         original::encode_fight_record(record);
                                 });
            until_turn_of(*fight.session, "Ranger");
            auto restored = fight.module->restore(fight.session->save());
            check(
                use_command(*fight.session, 0, 15).has_value() == (live == 9) &&
                    use_command(*restored, 0, 15).has_value() == (live == 9),
                "The live ranger level determines combat scroll admission before and after reload");
        }
    }
}

void native_scrolls_after_class_changes()
{
    for (const auto game :
         {GoldBoxGame::curse_of_the_azure_bonds, GoldBoxGame::secret_of_the_silver_blades,
          GoldBoxGame::gateway_to_the_savage_frontier, GoldBoxGame::champions_of_krynn,
          GoldBoxGame::pools_of_darkness, GoldBoxGame::treasures_of_the_savage_frontier,
          GoldBoxGame::unlimited_adventures, GoldBoxGame::death_knights_of_krynn,
          GoldBoxGame::dark_queen_of_krynn})
    {
        for (const int live_level : {8, 9})
        {
            por::CharacterRecord native;
            native.game = game;
            native.race = static_cast<std::uint8_t>(krynn_game(game) ? 6 : 7);
            native.level_at_class_change = 8;
            native.levels.fighter = 9; // Record retained when this fight began.
            native.levels_before_class_change.mage = 8;
            // Ranger 9 admits the arcane spell to filtered menus. The class's
            // separate UseItem roll still depends on the former mage.
            native.levels.ranger = 9;
            native.current_abilities.intelligence = 12;
            auto reader = creature(50);
            reader.class_levels[static_cast<std::size_t>(original::ClassSlot::ranger)] = 9;
            reader.class_levels[static_cast<std::size_t>(original::ClassSlot::fighter)] =
                live_level;
            reader.items = {{0, true, true, 11, true, {15, 0, 0}, 0, 1}};
            auto fight = arrange({{"Reader", rules::Side::party, {3, 3}, reader},
                                  {"Kobold", rules::Side::opposition, {6, 3}, creature(50)}},
                                 67, {}, 100, game, false, false,
                                 [&](rules::Encounter &encounter)
                                 {
                                     encounter.participants.front().character_record =
                                         original::encode_fight_record(native);
                                 });
            until_turn_of(*fight.session, "Reader");
            auto replay = fight.module->restore(fight.session->save());
            const auto use = use_command(*fight.session, 0, 15);
            check(
                use && fight.session->submit(*use) && replay->submit(*use) &&
                    fight.session->save() == replay->save(),
                "A real original combat scroll reads the same class history before and after reloading");
            const bool krynn_current = game == GoldBoxGame::dark_queen_of_krynn ||
                                       game == GoldBoxGame::death_knights_of_krynn;
            const bool effective = game == GoldBoxGame::pools_of_darkness ||
                                   game == GoldBoxGame::unlimited_adventures ||
                                   game == GoldBoxGame::treasures_of_the_savage_frontier;
            const bool expected =
                !krynn_current && (!effective || live_level > native.level_at_class_change);
            check(
                (logged(*fight.session, "{name} oops!") == 0) == expected,
                "The native combat class-change rule accepts exactly the eligible former casters");
        }
    }
}

// Pool of Radiance's STING victory (cbtacts.pas, VictoryCheat), Alt+X on a
// member's turn: every enemy drops dead and the fight is won. Not on an
// enemy's turn, not twice, and not in another game.
void sting_wins_the_fight()
{
    const std::vector<Placed> placed{{"Fighter", rules::Side::party, {3, 3}, creature(50)},
                                     {"Kobold", rules::Side::opposition, {6, 3}, creature(50, 0)},
                                     {"Orc", rules::Side::opposition, {7, 4}, creature(50, 0)}};
    auto fight = arrange(placed, 3);
    auto &session = *fight.session;
    until_turn_of(session, "Kobold");
    check(!session.sting_victory() && session.snapshot().outcome == rules::Outcome::ongoing,
          "An enemy's turn has no STING victory");
    until_turn_of(session, "Fighter");
    check(session.sting_victory(), "A member's turn has the STING victory");
    const auto won = session.snapshot();
    check(won.outcome == rules::Outcome::victory && view_of(won, "Kobold").dead &&
              view_of(won, "Orc").dead && !view_of(won, "Fighter").dead &&
              logged(session, "The Gods intervene!") == 1,
          "The Gods intervene: every enemy is dead and the party wins");
    check(!session.sting_victory(), "A won fight has no second STING victory");

    auto secret = arrange(placed, 3, {}, 100, GoldBoxGame::secret_of_the_silver_blades);
    until_turn_of(*secret.session, "Fighter");
    check(!secret.session->sting_victory() &&
              secret.session->snapshot().outcome == rules::Outcome::ongoing,
          "Only Pool of Radiance's fights have the STING victory");
}

// A fight builds its snapshot once for each state and shares its log's lines
// with the snapshots it hands out (rules::CombatSession::shared_snapshot,
// rules::SharedLog): a snapshot taken earlier must stay as it was while the
// fight goes on, its log too.
void a_snapshot_stays_as_it_was_while_the_fight_goes_on()
{
    auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, creature(50)},
                          {"Kobold", rules::Side::opposition, {6, 3}, creature(50, 0)}},
                         3);
    auto &session = *fight.session;
    until_turn_of(session, "Fighter");
    const auto before = session.shared_snapshot();
    const auto copied = session.snapshot();
    const auto lines = before->log();
    check(session.shared_snapshot() == before,
          "A fight that has not changed hands out the snapshot it has");
    check(session.submit(order(session, "guard")), "The fighter guards");
    const auto after = session.shared_snapshot();
    constexpr std::string_view stance = "Fighter takes a defensive stance.";
    check(after != before && after->revision != before->revision &&
              std::ranges::count(after->log(), stance) == 1,
          "A command makes a new snapshot, with the command's line");
    check(before->log() == lines && copied.log() == lines && std::ranges::count(lines, stance) == 0,
          "A snapshot taken before a command keeps the log it had");
}

// A member of the party's side may strike its own side, which the original
// asks first ("Attack Ally", cbtacts.pas CheckAttackAlly). Yes tells the
// scripts the party attacked its own (Snapshot::allies_attacked, the cell
// 6E33h the nomads read) and turns each NPC still standing against it. The
// monsters are never offered one another.
void a_member_may_attack_an_ally()
{
    auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, creature(50)},
                          {"Companion", rules::Side::party, {4, 3}, creature(50)},
                          {"Kobold", rules::Side::opposition, {3, 4}, creature(50, 0)},
                          {"Orc", rules::Side::opposition, {4, 4}, creature(50, 0)}},
                         3);
    auto &session = *fight.session;
    until_turn_of(session, "Fighter");
    check(offered(session, "melee", "Companion").has_value() && !session.snapshot().allies_attacked,
          "A member may strike an ally beside it");
    const auto companion = view_of(session.snapshot(), "Companion").id;
    session.turn_against_party({companion});
    const auto turned = session.snapshot();
    check(turned.allies_attacked && view_of(turned, "Companion").side == rules::Side::opposition,
          "Attacking an ally turns the NPC against the party, and the scripts hear of it");
    check(fight.module->restore(session.save())->snapshot().allies_attacked,
          "A restored fight still knows a member attacked an ally");
    check(session.submit(order(session, "melee", "Companion")), "The attack goes ahead");
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Kobold" || actor == "Orc")
            {
                const auto other = actor == "Kobold" ? "Orc" : "Kobold";
                check(!offered(session, "melee", other), "A monster is not offered another");
            }
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round > 2;
        });
}

void quick_victory_asks_before_another_turn()
{
    auto striker = creature(30);
    striker.thac0 = 0;
    striker.initiative_bonus = 20;
    striker.attacks[0] = {2, 1, 1, 18};
    auto follower = creature(30);
    follower.initiative_bonus = 10;
    const auto setup = [&]
    {
        return arrange({{"Striker", rules::Side::party, {2, 2}, striker},
                        {"Follower", rules::Side::party, {3, 3}, follower},
                        {"Orc", rules::Side::opposition, {3, 2}, creature(10)}},
                       4);
    };
    auto quiet = setup();
    check(quiet.session->submit(choose_quick_command(*quiet.session, false)) &&
              quiet.session->snapshot().outcome == rules::Outcome::ongoing &&
              actor_name(*quiet.session) == "Follower",
          "Combat without a prompt keeps the normal end-of-round resolution");

    auto fight = setup();
    auto &session = *fight.session;
    session.offer_continue_immediately(true);
    check(actor_name(session) == "Striker", "The striker acts before the other party member");
    const auto round = session.snapshot().round;
    check(session.submit(choose_quick_command(session, false)), "Quick attacks the last orc");
    const auto won = session.snapshot();
    check(won.outcome == rules::Outcome::victory && won.battle_may_continue && won.actor == 0 &&
              won.round == round && view_of(won, "Orc").status == "dying",
          "The final downing prompts immediately before another party turn or bleed-out");
    check(session.submit(order(session, "continue_battle")) &&
              session.snapshot().round == round + 1,
          "The player can still choose the next round");
    check(session.submit(order(session, "end")) &&
              session.snapshot().outcome == rules::Outcome::ongoing,
          "Continuing does not immediately reopen the victory choice on the first party turn");
}

// A round that ends with the party standing and no enemy able to fight asks
// "Continue Battle" (combat.pas, EndOfRound): the win stands unless the party
// fights on, when another round begins and a member the win woke is dying
// again; the question comes back as that round ends.
void the_party_may_continue_the_battle()
{
    auto weak = creature(2);
    auto kobold = creature(1, 0);
    kobold.attacks[0] = {2, 1, 1, 2};
    bool won_with_one_dying = false;
    for (std::uint64_t seed = 1; seed <= 40 && !won_with_one_dying; ++seed)
    {
        auto fight = arrange({{"Fighter", rules::Side::party, {2, 3}, creature(500)},
                              {"Weak", rules::Side::party, {4, 3}, weak},
                              {"Kobold", rules::Side::opposition, {3, 3}, kobold}},
                             seed);
        auto &session = *fight.session;
        const auto weak_status = [&]
        {
            return view_of(session.snapshot(), "Weak").status;
        };
        play_until(
            session,
            [&](const std::string &actor)
            {
                if (actor == "Kobold" && offered(session, "melee", "Weak"))
                {
                    return order(session, "melee", "Weak");
                }
                if (actor == "Fighter" && weak_status() == "dying")
                {
                    return order(session, "melee", "Kobold");
                }
                return order(session, "end");
            },
            []
            {
                return false;
            });
        const auto won = session.snapshot();
        if (won.outcome != rules::Outcome::victory || weak_status() != "unconscious")
        {
            continue;
        }
        won_with_one_dying = true;
        check(won.battle_may_continue && session.legal_commands().size() == 1,
              "With the field cleared the party is asked to continue the battle");
        auto restored = fight.module->restore(session.save());
        check(restored->submit(order(*restored, "continue_battle")) &&
                  view_of(restored->snapshot(), "Weak").status == "dying",
              "A restored fight remembers whom the win woke");
        check(session.submit(order(session, "continue_battle")), "The party fights on");
        const auto going_on = session.snapshot();
        check(going_on.outcome == rules::Outcome::ongoing && !going_on.battle_may_continue &&
                  going_on.round == won.round + 1 && weak_status() == "dying" &&
                  logged(session, "The party fights on.") == 1,
              "Fighting on starts a new round, the wounded member dying again");
        play_until(
            session,
            [&](const std::string &)
            {
                return order(session, "end");
            },
            []
            {
                return false;
            });
        const auto asked_again = session.snapshot();
        check(asked_again.outcome == rules::Outcome::victory && asked_again.battle_may_continue &&
                  asked_again.round == going_on.round,
              "The question comes back as that round ends");
    }
    check(won_with_one_dying, "Some fight is won with a member dying");
}

// A fighter among more level-0 enemies than its attacks sweeps through as
// many as its level (cbtacts.pas, SweepAttack); a level-1 fighter does not.
void a_fighter_sweeps_level_0_enemies()
{
    for (const int level : {3, 1})
    {
        auto fighter_numbers = creature(50, level);
        fighter_numbers.attack_level = level;
        auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, fighter_numbers},
                              {"K1", rules::Side::opposition, {2, 3}, creature(50, 0)},
                              {"K2", rules::Side::opposition, {4, 3}, creature(50, 0)},
                              {"K3", rules::Side::opposition, {3, 2}, creature(50, 0)},
                              {"K4", rules::Side::opposition, {3, 4}, creature(50, 0)}},
                             17);
        auto &session = *fight.session;
        bool struck = false;
        play_until(
            session,
            [&](const std::string &actor)
            {
                if (actor == "Fighter")
                {
                    struck = true;
                    return order(session, "melee", "K1");
                }
                return order(session, "end");
            },
            [&]
            {
                return struck;
            });
        const int swings = logged(session, "{attacker} hits {name} for {damage}.", "Fighter") +
                           logged(session, "{attacker} misses {name}.", "Fighter");
        check(logged(session, "{attacker} sweeps.", "Fighter") == (level == 3 ? 1 : 0) &&
                  swings == (level == 3 ? 3 : 1),
              level == 3 ? "A level-3 fighter sweeps through three kobolds"
                         : "A level-1 fighter strikes once");
    }
}

// The two 256-color Pascal games attack one defender even when several
// level-zero creatures surround a warrior (combat.pas, MeleeAttack).
void pools_and_treasures_keep_ordinary_melee_targets()
{
    for (const auto game :
         {GoldBoxGame::pools_of_darkness, GoldBoxGame::treasures_of_the_savage_frontier,
          GoldBoxGame::pool_of_radiance})
    {
        for (const bool quick : {false, true})
        {
            for (const int swings : {1, 2})
            {
                auto hero = creature(100, 5);
                hero.attack_level = 5;
                hero.attacks[0].rate_per_two_rounds = 2 * swings;
                auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, hero},
                                      {"First", rules::Side::opposition, {2, 3}, creature(100, 0)},
                                      {"Second", rules::Side::opposition, {4, 3}, creature(100, 0)},
                                      {"Third", rules::Side::opposition, {3, 2}, creature(100, 0)}},
                                     17, {}, 100, game);
                auto &session = *fight.session;
                until_turn_of(session, "Fighter");
                check(session.submit(quick ? order(session, "quick")
                                           : order(session, "melee", "First")),
                      "The fighter attacks through the selected control");
                const bool swept = game == GoldBoxGame::pool_of_radiance;
                check(logged(session, "{attacker} sweeps.", "Fighter") == (swept ? 1 : 0),
                      "Only Pool of the three combat engines dispatches SweepAttack");
                std::vector<std::string> targets;
                for (const auto &entry : session.snapshot().log_entries)
                {
                    if (entry.message.source != "{attacker} hits {name} for {damage}." &&
                        entry.message.source != "{attacker} misses {name}.")
                    {
                        continue;
                    }
                    const auto &args = entry.message.arguments;
                    const auto by =
                        std::ranges::find(args, "attacker", &rules::MessageArgument::name);
                    const auto target =
                        std::ranges::find(args, "name", &rules::MessageArgument::name);
                    if (by != args.end() && by->value == "Fighter" && target != args.end())
                    {
                        targets.push_back(target->value);
                    }
                }
                check(targets.size() == static_cast<std::size_t>(swept ? 3 : swings),
                      "The fighter keeps the native sweep or ordinary multiattack count");
                if (!swept)
                {
                    check(std::ranges::all_of(targets,
                                              [&](const auto &name)
                                              {
                                                  return name ==
                                                         (quick ? targets.front() : "First");
                                              }),
                          "Ordinary melee keeps its defender for every attack");
                }
            }
        }
    }
}

void guards_and_sweeps_use_the_native_target_order()
{
    for (const auto game :
         {GoldBoxGame::pool_of_radiance, GoldBoxGame::treasures_of_the_savage_frontier})
    {
        for (const bool reverse : {false, true})
        {
            auto guard = creature(100);
            guard.thac0 = -20;
            guard.attacks[0] = {2, 1, 1, 25};
            guard.initiative_bonus = 12;
            auto mover = creature(1);
            mover.initiative_bonus = -6;
            mover.movement = 9;
            std::vector<Placed> actors{{"South", rules::Side::party, {3, 4}, guard},
                                       {"North", rules::Side::party, {3, 2}, guard},
                                       {"East", rules::Side::opposition, {4, 3}, mover},
                                       {"West", rules::Side::opposition, {2, 3}, mover}};
            if (reverse)
            {
                std::swap(actors[0], actors[1]);
            }
            auto fight = arrange(actors, 61, {}, 100, game);
            auto &session = *fight.session;
            for (int n = 0; n != 2; ++n)
            {
                session.submit(order(session, "guard"));
            }
            session.submit(order(session, "move", {}, rules::Cell{3, 3}));
            check(logged(session, "{attacker} strikes from guard.", "North") == 1 &&
                      logged(session, "{attacker} strikes from guard.", "South") == 0,
                  "The northern guard fells the mover and the southern guard keeps its reaction");
            session.submit(order(session, "move", {}, rules::Cell{3, 3}));
            check(logged(session, "{attacker} strikes from guard.", "South") == 1,
                  "The southern guard strikes the second mover");
        }
    }
    for (const auto game :
         {GoldBoxGame::pool_of_radiance, GoldBoxGame::gateway_to_the_savage_frontier,
          GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::unlimited_adventures})
    {
        auto hero = creature(50, 2);
        hero.attack_level = 2;
        hero.thac0 = -20;
        hero.initiative_bonus = 12;
        auto foes = creature(100, 0);
        auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, hero},
                              {"North", rules::Side::opposition, {3, 2}, foes},
                              {"South", rules::Side::opposition, {3, 4}, foes},
                              {"East", rules::Side::opposition, {4, 3}, foes},
                              {"Friend", rules::Side::party, {2, 3}, foes}},
                             17, {}, 100, game);
        auto &session = *fight.session;
        session.submit(order(session, "melee", "South"));
        const auto after = session.snapshot();
        check(
            logged(session, "{attacker} sweeps.", "Fighter") == 1 &&
                view_of(after, "South").hit_points < 100 &&
                view_of(after, "East").hit_points < 100 &&
                view_of(after, "North").hit_points == 100 &&
                view_of(after, "Friend").hit_points == 100,
            "Swapping the selected south target with north leaves east as the second sweep target");
    }
}

void champions_sweeps_use_native_warrior_levels()
{
    constexpr auto title = GoldBoxGame::champions_of_krynn;
    const auto combatant = [](int fighter, int ranger, int knight, int mage, int race = 6)
    {
        por::CharacterRecord record;
        record.game = title;
        record.race = static_cast<std::uint8_t>(race);
        record.levels.fighter = static_cast<std::uint8_t>(fighter);
        record.levels.ranger = static_cast<std::uint8_t>(ranger);
        record.levels.monk = static_cast<std::uint8_t>(knight);
        record.levels.mage = static_cast<std::uint8_t>(mage);
        record.max_hit_points = 50;
        record.base_attacks[0] = {2, {1, 2, 0}};
        return original::combatant_from_record(record, {});
    };
    auto weak = creature(100, 0);
    weak.movement = 0;
    auto veteran = creature(100, 1);
    veteran.movement = 0;
    const auto swings = [&](const original::Combatant &hero, bool surrounded)
    {
        std::vector<Placed> placed{{"Hero", rules::Side::party, {3, 3}, hero},
                                   {"First", rules::Side::opposition, {2, 3}, weak},
                                   {"Veteran", rules::Side::opposition, {3, 4}, veteran},
                                   {"Far", rules::Side::opposition, {7, 7}, weak}};
        if (surrounded)
        {
            placed.push_back({"Second", rules::Side::opposition, {4, 3}, weak});
            placed.push_back({"Third", rules::Side::opposition, {3, 2}, weak});
            placed.push_back({"Fourth", rules::Side::opposition, {2, 2}, weak});
        }
        auto fight = arrange(placed, 17, {}, 100, title);
        auto &session = *fight.session;
        bool acted = false;
        play_until(
            session,
            [&](const std::string &actor)
            {
                if (actor == "Hero")
                {
                    acted = true;
                    return order(session, "melee", "First");
                }
                return order(session, "end");
            },
            [&]
            {
                return acted;
            });
        return logged(session, "{attacker} hits {name} for {damage}.", "Hero") +
               logged(session, "{attacker} misses {name}.", "Hero");
    };
    for (const auto &hero : {combatant(5, 0, 0, 0), combatant(0, 5, 0, 0), combatant(0, 0, 5, 0),
                             combatant(2, 5, 0, 0)})
    {
        check(
            hero.attack_level == 5 && swings(hero, true) == 4 && swings(hero, false) == 1,
            "Champions warriors sweep only the adjacent level-zero foes, up to the highest warrior level");
    }
    const auto mage = combatant(0, 0, 0, 5);
    check(mage.attack_level == 1 && swings(mage, true) == 1 &&
              combatant(5, 5, 5, 0, 7).attack_level == 1,
          "A nonwarrior or monster does not gain class sweeps in Champions");
}

// Only a party member next to a dying one can bandage it (the user, 2026-11-12).
void bandage_needs_a_neighbor()
{
    auto ogre = creature(1000, 0);
    ogre.thac0 = 0;
    ogre.movement = 0;
    ogre.attacks[0] = {2, 1, 1, 5};
    auto fight = arrange({{"Victim", rules::Side::party, {4, 3}, creature(1)},
                          {"Helper", rules::Side::party, {3, 3}, creature(50)},
                          {"Far", rules::Side::party, {0, 0}, creature(50)},
                          {"Ogre", rules::Side::opposition, {5, 3}, ogre}},
                         19);
    auto &session = *fight.session;
    bool far_offered = false;
    play_until(
        session,
        [&](const std::string &actor)
        {
            const bool dying = view_of(session.snapshot(), "Victim").status == "dying";
            if (actor == "Ogre" && !dying && view_of(session.snapshot(), "Victim").conscious)
            {
                return order(session, "melee", "Victim");
            }
            if (actor == "Far")
            {
                far_offered = far_offered || offered(session, "bandage", "Victim").has_value();
            }
            if (actor == "Helper" && dying)
            {
                return order(session, "bandage", "Victim");
            }
            return order(session, "end");
        },
        [&]
        {
            return logged(session, "{name} is bandaged.") > 0;
        });
    check(logged(session, "{name} is bandaged.") == 1 &&
              view_of(session.snapshot(), "Victim").status == "unconscious",
          "The member next to the dying one bandages it");
    check(!far_offered, "One across the field cannot");
}

// A bow, a sling and a thrown dagger as the original reads them from a
// creature's readied items (cbtacts.pas, RecalcAttacksLeft and CombatAimMenu).
void readied_missiles_count()
{
    namespace bit = por::item_property;
    auto record = kobold_record();
    record.game = GoldBoxGame::gateway_to_the_savage_frontier;
    por::ItemTemplate bow_type;
    bow_type.worn_location = 0;
    bow_type.range = 8;
    bow_type.rate_of_fire = 4;
    bow_type.small_medium_damage = {1, 6, 0};
    bow_type.properties = bit::fires_arrows | bit::dexterity_missile | bit::fires_ammunition;
    por::ItemRecord bow;
    bow.type = 42;
    bow.readied_raw = 1;
    por::ItemTemplate arrow_type;
    // Arrows' type sits in place 10 with quarrels; arrows are item type 73.
    arrow_type.worn_location = 10;
    por::ItemRecord arrows;
    arrows.type = 73;
    arrows.readied_raw = 1;
    arrows.stack_size = 10;
    const std::vector<original::CarriedItem> archer{{bow, bow_type}, {arrows, arrow_type}};
    const auto shooting = original::combatant_from_record(record, archer);
    check(shooting.missile && shooting.missile->range == 7 &&
              shooting.missile->rate_per_two_rounds == 4 && shooting.missile->loaded &&
              shooting.missile->needs_no_ammunition && !shooting.missile->thrown,
          "A bow reaches its range less 1 and fires twice a round without using the old stack");
    check(original::Combatant::decode(shooting.encode()) == shooting,
          "A missile weapon survives the profile's encoding");
    const std::vector<original::CarriedItem> bow_alone{{bow, bow_type}};
    check(original::combatant_from_record(record, bow_alone).missile->loaded,
          "A bow without arrows readied can shoot");
    auto sling_type = bow_type;
    sling_type.properties = bit::dexterity_missile | bit::fires_ammunition;
    sling_type.rate_of_fire = 0;
    const std::vector<original::CarriedItem> slinger{{bow, sling_type}};
    const auto sling = original::combatant_from_record(record, slinger).missile;
    check(sling && sling->loaded && sling->needs_no_ammunition && sling->rate_per_two_rounds == 2,
          "A sling shoots with nothing readied, at least once a round");
    por::ItemTemplate dagger_type;
    dagger_type.worn_location = 0;
    dagger_type.range = 4;
    dagger_type.small_medium_damage = {1, 4, 0};
    dagger_type.properties = bit::thrown | bit::strength_bonus;
    por::ItemRecord dagger;
    dagger.type = 8;
    dagger.readied_raw = 1;
    dagger.magic_bonus = 1;
    const std::vector<original::CarriedItem> thrower{{dagger, dagger_type}};
    const auto throwing = original::combatant_from_record(record, thrower);
    const auto empty_handed = original::combatant_from_record(record);
    check(throwing.missile && throwing.missile->thrown && throwing.missile->throwable &&
              throwing.missile->loaded && throwing.missile->quantity == 0 &&
              throwing.missile->empty_handed_thac0 == empty_handed.thac0 &&
              throwing.missile->empty_handed_attack == empty_handed.attacks[0] &&
              throwing.thac0 == empty_handed.thac0 - 1,
          "A dagger +1 is its own single shot, and its thrower then fights empty-handed");
}

} // namespace

void run_turns_tests()
{
    a_combatant_survives_its_encoding();
    a_melee_fight_resolves();
    a_saved_fight_goes_on_unchanged();
    each_game_reads_its_own_usability();
    readied_gear_counts();
    a_checkpoint_keeps_the_costs();
    the_original_movement_option();
    a_native_move_can_be_undone();
    opening_opposition_counts_types_before_guard_actions();
    enemy_attack_log_reports_the_roll_and_adjusted_damage();
    the_kept_reach_is_the_one_a_fresh_search_finds();
    a_guard_strikes_who_comes_near();
    leaving_an_enemy_draws_a_free_attack();
    delay_acts_later_in_the_round();
    delayed_turns_keep_their_order();
    a_thief_backstabs_from_behind();
    the_native_elf_weapon_bonus_changes_accuracy_only();
    later_thieves_backstab_with_native_weapons();
    curse_backstabs_in_armor_and_from_an_earlier_class();
    curse_defender_turns_only_for_its_first_attacker();
    curse_armor_keeps_magic_user_spells_back();
    curse_scrolls_need_a_caster();
    native_scrolls_after_class_changes();
    a_drained_ranger_loses_the_arcane_scroll_menu();
    the_party_may_continue_the_battle();
    quick_victory_asks_before_another_turn();
    a_member_may_attack_an_ally();
    sting_wins_the_fight();
    a_snapshot_stays_as_it_was_while_the_fight_goes_on();
    a_fighter_sweeps_level_0_enemies();
    pools_and_treasures_keep_ordinary_melee_targets();
    champions_sweeps_use_native_warrior_levels();
    guards_and_sweeps_use_the_native_target_order();
    bandage_needs_a_neighbor();
    readied_missiles_count();
    real_records_fight();
}

} // namespace combat_tests
