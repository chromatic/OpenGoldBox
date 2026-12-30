// Original rules combat, touches: poison, paralysis, drains, and creatures' defenses.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

// A helpless creature (paralysed here, for 2 minutes) loses its turns until
// the paralysis wears off at the second round's end; an attack on it is one
// blow that leaves it dying at -5, and it makes no free attack
// (charhlp.pas, IsHelpless; cbtacts.pas, RollAttacks).
void the_helpless_are_slain()
{
    auto held = creature(20, 0);
    held.effects.push_back({52, 2, 12, false});
    auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, creature(50)},
                          {"Kobold", rules::Side::opposition, {4, 3}, held}},
                         43);
    auto &session = *fight.session;
    std::vector<unsigned> kobold_turns;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Kobold")
            {
                kobold_turns.push_back(session.snapshot().round);
            }
            return order(session, "end");
        },
        [&]
        {
            return session.snapshot().round > 3;
        });
    check(kobold_turns == std::vector<unsigned>{3}, "It acts first in round 3, once it can move");

    auto second = arrange({{"Fighter", rules::Side::party, {3, 3}, creature(50)},
                           {"Kobold", rules::Side::opposition, {4, 3}, held}},
                          43);
    auto &again = *second.session;
    until_turn_of(again, "Fighter");
    check(view_of(again.snapshot(), "Kobold").status == "helpless", "Paralysed, it is helpless");
    again.submit(order(again, "melee", "Kobold"));
    const auto &kobold = view_of(again.snapshot(), "Kobold");
    check(logged(again, "{attacker} slays the helpless {name}.", "Fighter") == 1 &&
              kobold.status == "dying" &&
              kobold.hit_points == (again.snapshot().outcome == rules::Outcome::ongoing ? -5 : -6),
          "One blow leaves it dying 5 below 0, a point less once the round ends");
    check(actor_name(again) != "Fighter", "The blow spends the fighter's attacks");

    auto third = arrange({{"Fighter", rules::Side::party, {3, 3}, creature(50)},
                          {"Kobold", rules::Side::opposition, {4, 3}, held}},
                         43);
    until_turn_of(*third.session, "Fighter");
    third.session->submit(order(*third.session, "move", {}, rules::Cell{0, 3}));
    check(logged(*third.session, "{attacker} strikes {name} leaving.") == 0,
          "A helpless kobold strikes no one leaving it");
}

void dark_queen_yell_leaves_quick_a_choice_of_two_targets()
{
    bool hit_yeller = false, hit_companion = false;
    for (unsigned seed = 1; seed <= 100 && !(hit_yeller && hit_companion); ++seed)
    {
        auto kender = victim(100);
        kender.race = 5;
        auto monster = victim(100);
        monster.intelligence = 12;
        monster.thac0 = 0;
        auto fight = arrange({{"Kender", rules::Side::party, {2, 3}, kender},
                              {"Companion", rules::Side::party, {4, 3}, victim(100)},
                              {"Monster", rules::Side::opposition, {3, 3}, monster}},
                             seed, {}, 100, GoldBoxGame::dark_queen_of_krynn);
        auto &session = *fight.session;
        until_turn_of(session, "Kender");
        check(session.submit(order(session, "yell")), "The Dark Queen kender can Yell in combat");
        const auto log = session.snapshot().log();
        if (std::ranges::find(log, "Monster wants to kill Kender.") == log.end())
        {
            continue;
        }
        until_turn_of(session, "Monster");
        check(session.submit(order(session, "quick")),
              "The taunted enemy can acquire a target on Quick");
        const auto state = session.snapshot();
        hit_yeller |= view_of(state, "Kender").hit_points < 100;
        hit_companion |= view_of(state, "Companion").hit_points < 100;
    }
    check(hit_yeller && hit_companion,
          "After it fails its save a Dark Queen monster can attack either adjacent opponent");
}

// Poison on a secondary attack's hit kills unless saved against; immunity to
// poison saves but on a natural 1 (effhndlr.pas, 64 to 70, 111).
void poison_kills()
{
    const auto spider = monster({0, 0, 0, 0}, {2, 1, 1, 0}, {{64, 0, 0, false}});
    const auto poisoned = [](const rules::CombatSession &session)
    {
        return logged(session, "{name} is poisoned.") > 0;
    };
    auto fight = attack_until(spider, victim(), poisoned);
    check(poisoned(*fight.session) && view_of(fight.session->snapshot(), "Victim").dead,
          "A failed save against the spider's bite kills");
    // A failed poison save in the kit leaves the effect its temple needs.
    const auto kit = GoldBoxGame::unlimited_adventures;
    auto kit_fight = attack_until(spider, victim(), poisoned, 47, kit);
    auto dead = view_of(kit_fight.session->snapshot(), "Victim").persistent;
    auto patient = fighter(14, 30);
    patient.identity = original::identity(kit);
    check(dead.dead && kit_fight.module->temple_service_helps(
                           patient, dead, rules::TempleService::neutralize_poison),
          "The kit temple recognizes a character killed by a missed poison save");
    RandomState random{7};
    kit_fight.module->temple_service(dead, patient, rules::TempleService::neutralize_poison,
                                     random);
    check(!dead.dead && dead.hit_points == 1,
          "The kit revives the victim of the actual poison attack");
    int immune_deaths = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        auto immune = victim();
        immune.effects.push_back({111, 0, 0, false});
        auto first_bite = attack_until(
            spider, immune,
            [](const rules::CombatSession &session)
            {
                return logged(session, "{attacker} hits {name} for {damage}.", "Monster") > 0;
            },
            seed);
        immune_deaths += poisoned(*first_bite.session) ? 1 : 0;
    }
    check(immune_deaths < 5, "Immune to poison, it dies of a bite only on a natural 1");
    const auto primary_only = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{64, 0, 0, false}});
    auto fangless = attack_until(primary_only, victim(),
                                 [](const rules::CombatSession &session)
                                 {
                                     return session.snapshot().round > 5;
                                 });
    check(!poisoned(*fangless.session), "Poison rides only on a secondary attack");
}

// A ghoul's touch paralyses for 63 minutes, but not an elf (effhndlr.pas, 68).
void a_ghoul_paralyses()
{
    const auto ghoul = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{68, 0, 0, false}});
    const auto paralysed = [](const rules::CombatSession &session)
    {
        return logged(session, "{name} is paralyzed.") > 0;
    };
    auto fight = attack_until(ghoul, victim(), paralysed);
    check(paralysed(*fight.session), "A ghoul's touch paralyses");
    auto elf = victim();
    elf.race = 2;
    auto spared = attack_until(ghoul, elf,
                               [](const rules::CombatSession &session)
                               {
                                   return session.snapshot().round > 5;
                               });
    check(!paralysed(*spared.session), "An elf is not paralysed");
}

// A stirge's hit fastens it to its victim, which cannot move; at each of its
// turns it drinks 1d4 until it has had 12 to 15, then lets go and flies off
// (effhndlr.pas, 75 and 76).
void a_stirge_drinks_its_fill()
{
    const auto stirge = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{76, 0, 0, false}});
    auto fight = attack_until(stirge, victim(),
                              [](const rules::CombatSession &session)
                              {
                                  return logged(session, "{name} is forced to flee.") > 0;
                              });
    auto &session = *fight.session;
    int drunk = 0;
    for (const auto &entry : session.snapshot().log_entries)
    {
        if (entry.message.source == "{attacker} drinks {name}'s blood for {damage}.")
        {
            drunk += std::stoi(entry.message.arguments[2].value);
        }
    }
    check(logged(session, "{name} is forced to flee.") == 1 && drunk >= 12 && drunk <= 15,
          "Full after 12 to 15, the stirge flees");
    until_turn_of(session, "Victim");
    check(offered(session, "move").has_value(), "Let go, its victim can move again");
}

// A holding bite fastens on a victim of Strength below 19 and bites it from
// behind with 3d4 at each of its turns (effhndlr.pas, 74 and 77).
void a_bite_holds()
{
    const auto spider = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{77, 0, 0, false}});
    const auto held = [](const rules::CombatSession &session)
    {
        return logged(session, "{name} is held fast.") > 0;
    };
    auto fight = attack_until(spider, victim(), held);
    auto &session = *fight.session;
    check(held(session), "Strength 10 is held fast");
    const int bites = logged(session, "{attacker} hits {name} for {damage}.", "Monster") +
                      logged(session, "{attacker} misses {name}.", "Monster");
    until_turn_of(session, "Victim");
    check(!offered(session, "move"), "Held, it cannot move");
    const auto swings = [&]
    {
        return logged(session, "{attacker} hits {name} for {damage}.", "Monster") +
               logged(session, "{attacker} misses {name}.", "Monster");
    };
    const auto round = session.snapshot().round;
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return swings() > bites || session.snapshot().round > round + 2;
        });
    check(swings() > bites && actor_name(session) != "Monster",
          "The spider bites again at its turn, unbidden");
    auto strong = victim();
    strong.strength = 19;
    auto free = attack_until(spider, strong,
                             [](const rules::CombatSession &s)
                             {
                                 return s.snapshot().round > 5;
                             });
    check(!held(*free.session), "Strength 19 is not held");
}

// Two claws that both hit bring two rakes of 2d4 (cbtacts.pas, RearClawRake).
void both_claws_rake()
{
    const auto cat = monster({4, 1, 2, 0}, {2, 1, 6, 0}, {{73, 0, 0, false}});
    auto fight = attack_until(cat, victim(),
                              [](const rules::CombatSession &session)
                              {
                                  return logged(session, "{attacker} rakes {name}.") > 0;
                              });
    check(logged(*fight.session, "{attacker} rakes {name}.") > 0, "Both claws hit: it rakes");
}

// A mummy's touch rots: the victim can no longer be healed (effhndlr.pas, 87).
void a_mummy_rots()
{
    const auto mummy = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{87, 0, 0, false}});
    auto fight = attack_until(mummy, victim(),
                              [](const rules::CombatSession &session)
                              {
                                  return logged(session, "{name} is diseased.") > 0;
                              });
    check(logged(*fight.session, "{name} is diseased.") == 1, "Mummy rot, once");

    auto paladin = fighter(16, 50);
    auto &levels = paladin.original->class_levels;
    levels = {};
    levels[static_cast<std::size_t>(original::ClassSlot::paladin)] = 1;
    const auto profile = fight.module->character_profile(paladin, {});
    const auto defender = original::Combatant::decode(profile.data);
    check(defender.has_value(), "A Paladin enters the fight with a valid combat profile");
    auto immune = attack_until(mummy, *defender,
                               [](const rules::CombatSession &session)
                               {
                                   return logged(session, "{attacker} hits {name} for {damage}.",
                                                 "Monster") > 0;
                               });
    check(logged(*immune.session, "{attacker} hits {name} for {damage}.", "Monster") > 0 &&
              logged(*immune.session, "{name} is diseased.") == 0,
          "The same mummy touch deals damage to a Pool Paladin without transmitting rot");
}

void native_drains_keep_ordered_exact_receipts()
{
    using original::ClassSlot;
    constexpr auto native = GoldBoxGame::dark_queen_of_krynn;
    auto person = victim(50);
    person.class_levels = {0, 0, 8, 0, 0, 8, 8, 0};
    person.level = 8;
    person.constitution = 16;
    person.intelligence = 18;
    person.native_progression = original::NativeProgression{};
    auto &progression = *person.native_progression;
    progression.profession = static_cast<int>(original::Profession::fighter_magic_user_thief);
    progression.race = static_cast<int>(original::Race::silvanesti_elf);
    progression.robe_order = 1;
    progression.wisdom = 12;
    progression.rolled_hit_points = 40;
    progression.experience = 300000;
    const auto drain = [&](bool two)
    {
        return attack_until(
            monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{two ? 86 : 85, 0, 0, false}}), person,
            [two](const rules::CombatSession &fight)
            {
                return logged(fight, two ? "{name} is drained 2 levels."
                                         : "{name} is drained a level.") > 0;
            },
            47, native);
    };
    auto one = drain(false);
    const auto after = left_by_fight(*one.session, "Victim");
    check(after.native_progression && after.native_progression->drains.size() == 1,
          "A real native drain retains one exact receipt");
    const auto &receipt = after.native_progression->drains.front();
    const unsigned lower =
        static_cast<unsigned>(original::experience_for_level(ClassSlot::thief, 7, native).value());
    const unsigned upper =
        static_cast<unsigned>(original::experience_for_level(ClassSlot::thief, 8, native).value());
    check(receipt.slot == static_cast<unsigned>(ClassSlot::thief) && receipt.before_level == 8 &&
              after.class_levels[6] == 7 && after.class_levels[2] == 8 &&
              after.class_levels[5] == 8 && receipt.experience == lower + (upper - lower) / 2 &&
              receipt.previous_experience == 300000 &&
              after.native_progression->rolled_hit_points == 40 - receipt.rolled_hit_points &&
              after.max_hit_points == 50 - receipt.hit_points &&
              view_of(one.session->snapshot(), "Victim").hit_points == after.max_hit_points - 1,
          "Native equal-level drain chooses the smaller threshold, preserves "
          "damage and exact raw HP");
    const auto saved = one.session->save();
    check(one.module->restore(saved)->save() == saved,
          "A native combat checkpoint retains its exact drain receipt byte for "
          "byte");
    auto two = drain(true);
    const auto twice = left_by_fight(*two.session, "Victim");
    check(twice.native_progression && twice.native_progression->drains.size() == 2 &&
              twice.native_progression->drains[0].slot == static_cast<unsigned>(ClassSlot::thief) &&
              twice.native_progression->drains[1].slot ==
                  static_cast<unsigned>(ClassSlot::fighter) &&
              twice.native_progression->previous_experience == 300000,
          "A two-level native drain rolls and retains each class loss in its "
          "actual order");
}

// A wight's touch drains a level, no save: the Hit Points of a level, and the
// class whose level took the most experience, its THAC0 and saves following;
// below level 2 the victim is dead forever (effhndlr.pas, EffDrainOne).
void a_wight_drains_levels()
{
    const auto wight = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{85, 0, 0, false}});
    const auto drained = [](const rules::CombatSession &session)
    {
        return logged(session, "{name} is drained a level.") > 0;
    };
    const auto character = [](std::array<int, 8> levels, int hit_points)
    {
        auto c = victim(hit_points);
        c.class_levels = levels;
        c.level = *std::max_element(levels.begin(), levels.end());
        c.thac0 = original::thac0(levels, opengold::GoldBoxGame::pool_of_radiance);
        c.saving_throws = original::saving_throws(levels, opengold::GoldBoxGame::pool_of_radiance);
        return c;
    };
    using original::ClassSlot;
    std::array<int, 8> fighter_3{};
    fighter_3[static_cast<std::size_t>(ClassSlot::fighter)] = 3;
    auto fight = attack_until(wight, character(fighter_3, 30), drained);
    auto fighter_2 = fighter_3;
    fighter_2[static_cast<std::size_t>(ClassSlot::fighter)] = 2;
    const auto after = left_by_fight(*fight.session, "Victim");
    check(after.class_levels == fighter_2 && after.level == 2 && after.max_hit_points == 20 &&
              after.thac0 == original::thac0(fighter_2, opengold::GoldBoxGame::pool_of_radiance) &&
              after.saving_throws ==
                  original::saving_throws(fighter_2, opengold::GoldBoxGame::pool_of_radiance),
          "A level-3 fighter of 30 Hit Points is left a level-2 fighter of 20");
    check(view_of(fight.session->snapshot(), "Victim").hit_points == 30 - 1 - 10,
          "Its own Hit Points lose the level's 10 after the touch's 1");

    std::array<int, 8> fighter_1{};
    fighter_1[static_cast<std::size_t>(ClassSlot::fighter)] = 1;
    auto last = attack_until(wight, character(fighter_1, 10), drained);
    const auto &gone = view_of(last.session->snapshot(), "Victim");
    check(gone.dead && gone.status == "gone", "Drained below level 2, it is dead forever");

    std::array<int, 8> multi{};
    multi[static_cast<std::size_t>(ClassSlot::fighter)] = 2;
    multi[static_cast<std::size_t>(ClassSlot::thief)] = 3;
    const bool thief_cost_more =
        original::experience_for_level(ClassSlot::thief, 3, opengold::GoldBoxGame::pool_of_radiance)
            .value_or(0) >= original::experience_for_level(ClassSlot::fighter, 2,
                                                           opengold::GoldBoxGame::pool_of_radiance)
                                .value_or(0);
    auto expected = multi;
    --expected[static_cast<std::size_t>(thief_cost_more ? ClassSlot::thief : ClassSlot::fighter)];
    auto split = attack_until(wight, character(multi, 30), drained);
    check(left_by_fight(*split.session, "Victim").class_levels == expected,
          "A fighter/thief loses the level that took the most experience");
}

// The item a creature's blows land with (charhlp.pas, FindDamagingRangedWeapon):
// a bow's silver arrows, a thrown dagger itself, none bare-handed; and a
// readied mirror wards off a gaze.
void strikers_come_from_the_gear()
{
    namespace bit = por::item_property;
    const auto record = kobold_record();
    por::ItemTemplate bow_type;
    bow_type.range = 8;
    bow_type.properties = bit::fires_arrows | bit::dexterity_missile | bit::fires_ammunition;
    por::ItemRecord bow;
    bow.type = 42;
    bow.readied_raw = 1;
    por::ItemTemplate arrow_type;
    arrow_type.worn_location = 10;
    arrow_type.damage_type = 0x01;
    por::ItemRecord arrows;
    arrows.type = 73;
    arrows.readied_raw = 1;
    arrows.magic_bonus = 1;
    arrows.name_components = {0, 0, 177};
    por::ItemTemplate mirror_type;
    mirror_type.worn_location = 13;
    por::ItemRecord mirror;
    mirror.readied_raw = 1;
    mirror.name_components = {118, 0, 0};
    const std::vector<original::CarriedItem> archer{
        {bow, bow_type}, {arrows, arrow_type}, {mirror, mirror_type}};
    const auto shooting = original::combatant_from_record(record, archer);
    check(shooting.striker == original::StrikingItem{1, true, 0x01} && shooting.weapon_type == 42,
          "A bow strikes with its silver arrows +1, which pierce");
    check(shooting.wards_gaze, "A readied mirror wards off a gaze");
    check(original::Combatant::decode(shooting.encode()) == shooting,
          "And it all survives encoding");
    const auto bare = original::combatant_from_record(record);
    check(!bare.striker && bare.weapon_type == -1 && !bare.wards_gaze,
          "Bare-handed, nothing strikes");
}

// What a target's defenses make of 10 damage (effhndlr.pas, WEAPON_DAMAGE_DEFENDER).
void defenses_weigh_the_weapon()
{
    const auto hitter = [](std::optional<original::StrikingItem> striker, int race, int level)
    {
        auto c = monster({2, 1, 1, 9}, {0, 0, 0, 0}, {});
        c.striker = striker;
        c.race = race;
        c.level = level;
        return c;
    };
    const auto defended = [](int code)
    {
        auto c = creature(1000, 0);
        c.effects.push_back({code, 0, 0, false});
        return c;
    };
    const original::StrikingItem mundane{0, false, 0}, magic{1, false, 0}, silver{0, true, 0},
        mace{0, false, 0x80};
    check(first_hit(hitter(mundane, 7, 5), defended(119)) == 0,
          "A character's mundane sword cannot harm what needs magic");
    check(first_hit(hitter(magic, 7, 5), defended(119)) == 10, "A magic one can");
    check(first_hit(hitter(std::nullopt, 0, 4), defended(119)) == 10,
          "Nor can a monster below level 4; one of level 4 can, bare-clawed");
    check(first_hit(hitter(silver, 7, 1), defended(123)) == 5 &&
              first_hit(hitter(mundane, 7, 1), defended(123)) == 0,
          "A wraith takes half from silver, nothing from iron");
    check(first_hit(hitter(silver, 7, 1), defended(96)) == 10 &&
              first_hit(hitter(std::nullopt, 0, 9), defended(96)) == 0,
          "A werecreature takes silver whole, claws not at all");
    check(first_hit(hitter(mace, 7, 1), defended(94)) == 5 &&
              first_hit(hitter(mundane, 7, 1), defended(94)) == 10,
          "Half from a mace, all from a sword (94)");
    check(first_hit(hitter(mundane, 7, 1), defended(115)) == 5 &&
              first_hit(hitter(mace, 7, 1), defended(115)) == 10,
          "Half from a sword, all from a mace (115)");
    check(first_hit(hitter(magic, 7, 1), defended(116)) == 5, "Half from magic (116)");
    auto vial = hitter(mundane, 7, 1);
    vial.weapon_type = 85;
    const int holy = first_hit(vial, defended(117));
    check(holy >= 2 && holy <= 7, "Holy water burns the undead for 1d6+1");
}

// A troll starts regenerating 3 rounds after its first wound, 3 a round, and
// downed by a weapon rises again with all its Hit Points 3d6 rounds later
// (effhndlr.pas, 98 to 102).
void a_troll_rises_again()
{
    auto troll = creature(30, 6);
    troll.effects = {{100, 0, 0, false}, {101, 0, 0, false}};
    auto hitter = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {});
    auto fight = strike_until(hitter, troll,
                              [](const rules::CombatSession &session)
                              {
                                  return session.snapshot().round > 6;
                              });
    // One point a hit, regenerating 3 a round from the 3rd round after the first.
    const auto &healing = view_of(fight.session->snapshot(), "Target");
    check(healing.hit_points == 30, "Its wounds close as fast as one sword opens them");
    auto killer = monster({2, 1, 1, 40}, {0, 0, 0, 0}, {});
    auto again = strike_until(killer, troll,
                              [](const rules::CombatSession &session)
                              {
                                  return logged(session, "{name} rises again.") > 0;
                              });
    check(logged(*again.session, "{name} rises again.") > 0 &&
              view_of(again.session->snapshot(), "Target").hit_points == 30,
          "Downed by a sword, it rises again whole");
}

void downed_monster_movement_option(GoldBoxGame game)
{
    auto attacker = monster({2, 1, 1, 34}, {}, {});
    attacker.movement = 12;
    const auto fight = strike_until(
        attacker, creature(30),
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is dying.") != 0;
        },
        53, game);
    auto &session = *fight.session;
    if (const auto after_hit = session.snapshot();
        view_of(after_hit, "Attacker").id == after_hit.actor &&
        view_of(after_hit, "Attacker").movement_feet == 0)
    {
        check(session.submit(order(session, "end")), "End the attacker's spent turn");
    }
    until_turn_of(session, "Attacker");
    const auto state = session.snapshot();
    const auto &target = view_of(state, "Target");
    const auto &hero = view_of(state, "Attacker");
    check(target.status == "dying" && !target.dead, "The monster is down and alive");
    const auto can_reach_target = [&]
    {
        const auto reach = session.movement_reach(hero.id);
        return std::ranges::find(reach, target.cell) != reach.end();
    };
    check(can_reach_target(), "A downed monster can be crossed with blocking bodies off");
    session.block_downed_monsters(true);
    check(!can_reach_target(), "A downed monster blocks the square when the option is on");
}

// One that fights while down stands again with 6 less its wounds, and falls
// dead 1d4+1 rounds later (effhndlr.pas, 95 and 99).
void fighting_on_while_down()
{
    auto berserker = creature(5, 1);
    berserker.effects = {{99, 0, 0, false}};
    auto hitter = monster({2, 1, 1, 6}, {0, 0, 0, 0}, {});
    auto fight = strike_until(hitter, berserker,
                              [](const rules::CombatSession &session)
                              {
                                  return logged(session, "{name} falls dead.") > 0 ||
                                         logged(session, "{name} is killed.") > 0;
                              });
    auto &session = *fight.session;
    check(logged(session, "{name} gets back up.") == 1, "Downed, it gets back up");
    check(view_of(session.snapshot(), "Target").dead, "And soon after it is dead");
}

// Displacement turns aside the first attack each round (effhndlr.pas, EffDisplaced).
void displacement_turns_the_first_attack()
{
    auto displacer = creature(1000, 0);
    displacer.effects = {{89, 0, 0, false}};
    auto hitter = monster({4, 1, 1, 0}, {0, 0, 0, 0}, {});
    auto fight = strike_until(hitter, displacer,
                              [](const rules::CombatSession &session)
                              {
                                  return session.snapshot().round > 8;
                              });
    auto &session = *fight.session;
    std::vector<std::string> swings;
    for (const auto &entry : session.snapshot().log_entries)
    {
        if (entry.message.source == "{attacker} misses {name}." ||
            entry.message.source == "{attacker} hits {name} for {damage}.")
        {
            swings.push_back(entry.message.source);
        }
    }
    bool first_missed = true;
    for (std::size_t n = 0; n + 1 < swings.size(); n += 2)
    {
        first_missed = first_missed && swings[n] == "{attacker} misses {name}.";
    }
    check(swings.size() >= 8 && first_missed, "Each round's first swing misses");
}

// An invisible creature cannot be singled out but by one that sees the
// invisible, nor one warded by a mirror by a gazing monster (cbtacts.pas, CanTarget).
void some_cannot_be_targeted()
{
    const auto can_strike =
        [](const original::Combatant &attacker, const original::Combatant &target)
    {
        auto fight = arrange({{"Attacker", rules::Side::party, {3, 3}, attacker},
                              {"Target", rules::Side::opposition, {4, 3}, target}},
                             59);
        until_turn_of(*fight.session, "Attacker");
        return offered(*fight.session, "melee", "Target").has_value();
    };
    auto hidden = creature(50, 0);
    hidden.effects = {{25, 0, 12, false}};
    auto seer = creature(50);
    seer.effects = {{24, 0, 0, false}};
    check(!can_strike(creature(50), hidden) && can_strike(seer, hidden),
          "Only one that sees the invisible can strike an invisible creature");
    auto basilisk = creature(50);
    basilisk.effects = {{126, 0, 0, false}};
    auto warded = creature(50, 0);
    warded.wards_gaze = true;
    check(!can_strike(basilisk, warded) && can_strike(basilisk, creature(50, 0)),
          "A gazing monster cannot single out one holding up a mirror");
}

// A mummy's fear paralyses its enemies for 1d4 rounds as the fight starts,
// unless saved against or immune to paralysis (effhndlr.pas, EffMummyFear).
void a_mummy_frightens()
{
    auto mummy = creature(50, 0);
    mummy.effects = {{82, 0, 0, false}};
    auto brave = victim();
    brave.effects = {{109, 0, 0, false}};
    auto fight = arrange({{"Coward", rules::Side::party, {0, 1}, victim()},
                          {"Brave", rules::Side::party, {0, 3}, brave},
                          {"Mummy", rules::Side::opposition, {7, 3}, mummy}},
                         61);
    auto &session = *fight.session;
    check(view_of(session.snapshot(), "Coward").status == "helpless" &&
              view_of(session.snapshot(), "Brave").status.empty(),
          "The coward is paralysed with fear, the immune one is not");
}

// Turning undead, once a fight (cbtacts.pas, CombatTurnUndead): a level-8
// cleric destroys every skeleton it sees, a level-1 one cannot turn a vampire,
// and a turned skeleton is forced to flee.
void clerics_turn_undead()
{
    auto fight = arrange({{"Cleric", rules::Side::party, {1, 3}, cleric(8)},
                          {"Skeleton 1", rules::Side::opposition, {5, 2}, undead(1)},
                          {"Skeleton 2", rules::Side::opposition, {5, 4}, undead(1)},
                          {"Skeleton 3", rules::Side::opposition, {6, 3}, undead(1)},
                          {"Hidden", rules::Side::opposition, {7, 7}, undead(1)}},
                         67, {{6, 6}, {6, 7}, {7, 6}});
    auto &session = *fight.session;
    until_turn_of(session, "Cleric");
    session.submit(order(session, "turn"));
    const auto state = session.snapshot();
    check(view_of(state, "Skeleton 1").status == "gone" &&
              view_of(state, "Skeleton 2").status == "gone" &&
              view_of(state, "Skeleton 3").status == "gone",
          "A level-8 cleric destroys every skeleton in sight");
    check(view_of(state, "Hidden").status.empty(), "Not one behind a wall");
    until_turn_of(session, "Cleric");
    check(!offered(session, "turn"), "Turning is once a fight");

    auto vampire = arrange({{"Cleric", rules::Side::party, {1, 3}, cleric(1)},
                            {"Vampire", rules::Side::opposition, {5, 3}, undead(10)}},
                           67);
    until_turn_of(*vampire.session, "Cleric");
    vampire.session->submit(order(*vampire.session, "turn"));
    check(logged(*vampire.session, "Nothing happens.") == 1,
          "A level-1 cleric cannot turn a vampire");

    auto skeleton = undead(1);
    skeleton.intelligence = 1;
    auto turned = arrange({{"Cleric", rules::Side::party, {1, 3}, cleric(4)},
                           {"Skeleton", rules::Side::opposition, {5, 3}, skeleton}},
                          67, {}, 100, GoldBoxGame::gateway_to_the_savage_frontier);
    auto &rout = *turned.session;
    until_turn_of(rout, "Cleric");
    rout.submit(order(rout, "turn"));
    check(logged(rout, "{name} is turned.") == 1 && view_of(rout.snapshot(), "Skeleton").fled &&
              logged(rout, "{name} is forced to flee.") == 0,
          "Gateway removes a successfully turned skeleton immediately");
}

// Treasures' turning (its cbtacts.pas, CombatTurnUndead; combat.pas,
// CombatMenu): a paladin past level 2 turns too, at its level less 2; a
// turner may try as many times a fight as the undead it began with; and the
// strongest undead in sight is tried first, a failed roll going on to the
// weaker.
void treasures_turns_its_own_way()
{
    constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
    auto paladin = creature(30, 5);
    paladin.class_levels[static_cast<std::size_t>(original::ClassSlot::paladin)] = 5;
    auto low_paladin = creature(30, 2);
    low_paladin.class_levels[static_cast<std::size_t>(original::ClassSlot::paladin)] = 2;
    auto offers = arrange({{"Paladin", rules::Side::party, {1, 3}, paladin},
                           {"Squire", rules::Side::party, {1, 5}, low_paladin},
                           {"Zombie", rules::Side::opposition, {5, 3}, undead(2)},
                           {"Ghoul", rules::Side::opposition, {5, 5}, undead(3)}},
                          67, {}, 100, treasures);
    auto &session = *offers.session;
    until_turn_of(session, "Squire");
    check(!offered(session, "turn"), "A paladin of level 2 cannot turn");
    until_turn_of(session, "Paladin");
    check(offered(session, "turn").has_value(), "A paladin of level 5 turns, at level 3");
    session.submit(order(session, "turn"));
    until_turn_of(session, "Paladin");
    check(offered(session, "turn").has_value(), "Two undead began the fight: it may turn again");
    session.submit(order(session, "turn"));
    until_turn_of(session, "Paladin");
    check(!offered(session, "turn"), "Twice is all");

    // A level-1 cleric cannot turn the vampire, tried first, so its roll goes
    // on to the skeleton behind it.
    const auto skeleton_turned = [](GoldBoxGame game)
    {
        auto fight = arrange({{"Cleric", rules::Side::party, {1, 3}, cleric(1)},
                              {"Vampire", rules::Side::opposition, {3, 3}, undead(10)},
                              {"Skeleton", rules::Side::opposition, {6, 3}, undead(1)}},
                             67, {}, 100, game);
        auto &turning = *fight.session;
        for (int attempt = 0; attempt < 6; ++attempt)
        {
            until_turn_of(turning, "Cleric");
            if (!offered(turning, "turn"))
            {
                break;
            }
            turning.submit(order(turning, "turn"));
            if (logged(turning, "{name} is turned.") > 0)
            {
                return true;
            }
        }
        return false;
    };
    check(skeleton_turned(treasures),
          "Treasures' cleric fails at the vampire and turns the skeleton");
}

} // namespace

void run_touches_tests()
{
    dark_queen_yell_leaves_quick_a_choice_of_two_targets();
    the_helpless_are_slain();
    poison_kills();
    a_ghoul_paralyses();
    a_stirge_drinks_its_fill();
    a_bite_holds();
    both_claws_rake();
    a_mummy_rots();
    a_wight_drains_levels();
    native_drains_keep_ordered_exact_receipts();
    strikers_come_from_the_gear();
    defenses_weigh_the_weapon();
    a_troll_rises_again();
    downed_monster_movement_option(GoldBoxGame::pool_of_radiance);
    downed_monster_movement_option(GoldBoxGame::curse_of_the_azure_bonds);
    fighting_on_while_down();
    displacement_turns_the_first_attack();
    some_cannot_be_targeted();
    a_mummy_frightens();
    clerics_turn_undead();
    treasures_turns_its_own_way();
}

} // namespace combat_tests
