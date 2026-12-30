// Original rules combat, readied gear and later effects, and the fixtures the Godot checks read.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

// Gateway's changed rows (its spellTable): Prayer on up to four creatures the
// caster touches, Invisibility 10' Radius aimed beside the caster and
// reaching 6 squares around, Blink and Strength cast in and out of fights.
void gateway_rows_change()
{
    using original::ClassSlot;
    constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
    check(original::spell(45, gateway)->when == 2 && original::spell(35, gateway)->when == 2 &&
              original::spell(45)->when == 1 && original::spell(35)->when == 0,
          "Gateway casts Blink out of fights and Strength in them");
    auto fight =
        arrange({{"Priest", rules::Side::party, {1, 3}, caster(ClassSlot::cleric, 6, {42})},
                 {"Fighter", rules::Side::party, {2, 3}, creature(30)},
                 {"Archer", rules::Side::party, {1, 4}, creature(30)},
                 {"Far", rules::Side::party, {5, 5}, creature(30)},
                 {"Kobold", rules::Side::opposition, {7, 0}, creature(20, 0)}},
                311, {}, 100, gateway);
    auto &session = *fight.session;
    cast_now(session, "Priest", 42,
             [&]
             {
                 return aim_at(session, "Fighter");
             });
    check(!aim_at(session, "Far"), "Prayer touches: one far off cannot be picked");
    session.submit(*aim_at(session, "Archer"));
    session.submit(order(session, "aim_done"));
    check(logged(session, "{name} is affected by {spell}.") == 2, "Prayer goes on each it touches");

    auto hide =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 6, {50})},
                 {"Near", rules::Side::party, {1, 7}, creature(30)},
                 {"Far", rules::Side::party, {7, 3}, creature(30)},
                 {"Kobold", rules::Side::opposition, {7, 0}, creature(20, 0)}},
                313, {}, 100, gateway);
    cast_now(*hide.session, "Mage", 50,
             [&]
             {
                 check(!aim_at_cell(*hide.session, {3, 3}),
                       "Invisibility 10' Radius is aimed beside the caster");
                 return aim_at_cell(*hide.session, {1, 3});
             });
    check(logged(*hide.session, "{name} is affected by {spell}.") == 3,
          "Invisibility 10' Radius reaches 6 squares around its square");
}

// The Strength spells in a fight (magic.pas): Enlarge gives a level's
// Strength (18/76 at level 4), which moves the blows' to-hit and damage;
// Reduce takes it away on a failed save; Gateway's Strength, cast in a fight
// on its caster, adds a d4 for a magic-user.
void strength_spells_strengthen()
{
    using original::ClassSlot;
    auto fighter = creature(30, 4);
    fighter.class_levels[static_cast<std::size_t>(ClassSlot::fighter)] = 4;
    fighter.strength = fighter.natural_strength = 16;
    fighter.strength_counts = true;
    fighter.saving_throws = {21, 21, 21, 21, 21};
    auto fight = arrange(
        {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 4, {12})},
         {"Fighter", rules::Side::party, {1, 3}, fighter},
         {"Witch", rules::Side::opposition, {4, 3}, caster(ClassSlot::magic_user, 4, {13})}},
        331);
    auto &session = *fight.session;
    cast_now(session, "Mage", 12,
             [&]
             {
                 return aim_at(session, "Fighter");
             });
    const auto enlarged = left_by_fight(session, "Fighter");
    namespace o = original;
    check(enlarged.strength == 18 && enlarged.exceptional_strength == 76 &&
              enlarged.thac0 == fighter.thac0 - o::strength_to_hit_bonus(18, 76) +
                                    o::strength_to_hit_bonus(16, 0) &&
              enlarged.attacks[0].modifier == fighter.attacks[0].modifier +
                                                  o::strength_damage_bonus(18, 76) -
                                                  o::strength_damage_bonus(16, 0),
          "Enlarge gives 18/76 at level 4, and its to-hit and damage");
    cast_now(session, "Witch", 13,
             [&]
             {
                 return aim_at(session, "Fighter");
             });
    const auto reduced = left_by_fight(session, "Fighter");
    check(reduced.strength == 16 && reduced.thac0 == fighter.thac0 &&
              reduced.attacks[0].modifier == fighter.attacks[0].modifier,
          "Reduce takes the Enlarge away");

    // Gateway's Strength, cast in a fight on the caster: a magic-user's 1d4.
    auto strong =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 4, {35})},
                 {"Kobold", rules::Side::opposition, {7, 7}, creature(20, 0)}},
                337, {}, 100, GoldBoxGame::gateway_to_the_savage_frontier);
    until_turn_of(*strong.session, "Mage");
    check(strong.session->submit(*cast_command(*strong.session, 35)), "Strength is cast");
    play_until(
        *strong.session,
        [&](const std::string &)
        {
            return order(*strong.session, "end");
        },
        [&]
        {
            return logged(*strong.session, "{name} casts {spell}.") > 0;
        });
    const auto raised = left_by_fight(*strong.session, "Mage");
    check(raised.strength >= 11 && raised.strength <= 14,
          "Gateway's Strength adds a magic-user's 1d4");
}

// Out of doors (Curse's SpellFireball and SpellEntangle): a fireball catches
// only those within 2 squares of its aim, and Entangle's plants hold those
// that fail to save; in a dungeon Entangle does nothing.
void out_of_doors()
{
    using original::ClassSlot;
    const auto curse = GoldBoxGame::curse_of_the_azure_bonds;
    for (const bool outdoors : {false, true})
    {
        auto fight =
            arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 6, {47})},
                     {"Near", rules::Side::opposition, {5, 3}, victim(100)},
                     {"Third", rules::Side::opposition, {5, 6}, victim(100)}},
                    347, {}, 100, curse, outdoors);
        cast_now(*fight.session, "Mage", 47,
                 [&]
                 {
                     return aim_at_cell(*fight.session, {5, 3});
                 });
        const auto state = fight.session->snapshot();
        check(view_of(state, "Near").hit_points < 100 &&
                  (view_of(state, "Third").hit_points == 100) == outdoors,
              outdoors ? "Out of doors a fireball reaches 2 squares"
                       : "In a dungeon a fireball reaches 3 squares");

        auto grove =
            arrange({{"Druid", rules::Side::party, {0, 3}, caster(ClassSlot::ranger, 9, {178})},
                     {"Orc", rules::Side::opposition, {4, 3}, victim(100)}},
                    349, {}, 100, curse, outdoors);
        cast_now(*grove.session, "Druid", 178,
                 [&]
                 {
                     return aim_at_cell(*grove.session, {4, 3});
                 });
        check((logged(*grove.session, "{name} is affected by {spell}.") == 1) == outdoors &&
                  (logged(*grove.session, "Nothing happens.") == 1) == !outdoors,
              outdoors ? "Entangle holds out of doors" : "Entangle does nothing in a dungeon");
    }
}

void ua_entangle_uses_the_combat_field()
{
    for (const bool outdoors : {false, true})
    {
        auto resistant = victim(100);
        resistant.saving_throws.fill(1);
        auto grove = arrange(
            {{"Ranger", rules::Side::party, {0, 3}, caster(original::ClassSlot::ranger, 10, {178})},
             {"Companion", rules::Side::party, {4, 4}, victim(100)},
             {"Foe", rules::Side::opposition, {4, 3}, resistant}},
            349, {}, 100, GoldBoxGame::unlimited_adventures, outdoors);
        until_turn_of(*grove.session, "Ranger");
        auto replay = grove.module->restore(grove.session->save());
        for (auto *session : {grove.session.get(), replay.get()})
        {
            cast_now(*session, "Ranger", 178,
                     [&]
                     {
                         return aim_at_cell(*session, {4, 3});
                     });
            const auto companion = left_by_fight(*session, "Companion");
            const auto foe = left_by_fight(*session, "Foe");
            check(
                (std::ranges::find(companion.effects, 336, &original::Effect::code) !=
                 companion.effects.end()) == outdoors &&
                    std::ranges::find(foe.effects, 336, &original::Effect::code) ==
                        foe.effects.end(),
                "Outdoor Entangle holds the ally who fails a save and spares the enemy who saves");
        }
        check(grove.session->save() == replay->save(), "Entangle replays the saved field and dice");
    }
}

// Curse's rakshasa (its effect 130) is sent away for good by a quarrel of
// word 135 (effhndlr.pas, EffBanishByWeapon), and only by that.
void a_quarrel_banishes_the_rakshasa()
{
    const auto curse = GoldBoxGame::curse_of_the_azure_bonds;
    auto rakshasa = creature(200);
    rakshasa.effects = {{330, 0, 0, false}};
    auto archer = monster({2, 1, 4, 0}, {}, {});
    archer.striker = original::StrikingItem{0, false, 0, true};
    const auto banished = attack_until(
        archer, rakshasa,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is banished.") > 0;
        },
        353, curse);
    check(logged(*banished.session, "{name} is banished.") == 1,
          "A banishing quarrel sends the rakshasa away");
    archer.striker = original::StrikingItem{0, false, 0, false};
    const auto plain = attack_until(
        archer, rakshasa,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{attacker} hits {name} for {damage}.") > 2;
        },
        353, curse);
    check(logged(*plain.session, "{name} is banished.") == 0, "Another blow only wounds it");
}

// The kit's monster with its effect 82 dies of a blow of its quarrel of
// slaying (effects.c, fx_slain_by_type), as Pools of Darkness's rakshasa of
// a blessed bolt, and of no other blow outright.
void a_quarrel_of_slaying_slays_its_quarry()
{
    const auto kit = GoldBoxGame::unlimited_adventures;
    auto quarry = creature(200);
    quarry.effects = {{original::canonical_effect(82, kit), 0, 0xFF, true}};
    auto archer = monster({2, 1, 4, 0}, {}, {});
    archer.striker = original::StrikingItem{0, false, 0, false, true};
    const auto slain = attack_until(
        archer, quarry,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is slain.") > 0;
        },
        353, kit);
    check(logged(*slain.session, "{name} is slain.") == 1, "A quarrel of slaying slays its quarry");
    archer.striker = original::StrikingItem{0, false, 0, false, false};
    const auto plain = attack_until(
        archer, quarry,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{attacker} hits {name} for {damage}.") > 2;
        },
        353, kit);
    check(logged(*plain.session, "{name} is slain.") == 0, "Another blow only wounds it");
}

// Pools of Darkness's rakshasa (its effect 82) is slain by a blessed bolt
// (item type 74; effhndlr.pas, EffBlessedBoltKills), and a crossbow shoots
// blessed bolts as quarrels (charhlp.pas, RecalcStats).
void a_blessed_bolt_slays_the_rakshasa()
{
    const auto slain_by_blessed_bolt = original::canonical_effect(82, darkness_game);
    auto rakshasa = creature(200);
    rakshasa.effects = {{slain_by_blessed_bolt, 0, 0, false}};
    auto archer = monster({2, 1, 4, 0}, {}, {});
    archer.striker = original::StrikingItem{.blessed_bolt = true};
    const auto slain = attack_until(
        archer, rakshasa,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is slain.") > 0;
        },
        353, darkness_game);
    check(logged(*slain.session, "{name} is slain.") == 1 &&
              view_of(slain.session->snapshot(), "Victim").hit_points == 0,
          "A blessed bolt slays the rakshasa");
    archer.striker = original::StrikingItem{.plus = 4};
    const auto wounded = attack_until(
        archer, rakshasa,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{attacker} hits {name} for {damage}.") > 2;
        },
        353, darkness_game);
    check(logged(*wounded.session, "{name} is slain.") == 0, "Another bolt only wounds it");

    const auto ammunition = original::ammunition_types(darkness_game);
    check(ammunition.arrows == 30 && ammunition.shot_as_quarrel(12) &&
              ammunition.shot_as_quarrel(74) &&
              !original::ammunition_types(GoldBoxGame::secret_of_the_silver_blades)
                   .shot_as_quarrel(74),
          "Pools of Darkness's crossbow shoots quarrels and blessed bolts");
}

// Sight weighs the original's heights (pathing.pas, WalkLine): a square
// blocks it when its blocking is above the clearance of the square looked
// from, so ground that stops a step may not stop an arrow, and one on high
// ground shoots over what stops the others.
void heights_decide_sight()
{
    const auto can_shoot = [](int blocking, int archer_clearance)
    {
        auto fight = arrange({{"Archer", rules::Side::party, {0, 3}, archer(10)},
                              {"Ogre", rules::Side::opposition, {7, 3}, creature(1000, 0)}},
                             21, {{3, 3}}, 100, GoldBoxGame::pool_of_radiance, false, false,
                             [&](rules::Encounter &encounter)
                             {
                                 auto &board = encounter.battlefield;
                                 board.clearance.assign(board.terrain.size(), 1);
                                 board.blocking.assign(board.terrain.size(), 0);
                                 board.blocking[3 * 8 + 3] = static_cast<std::uint8_t>(blocking);
                                 board.clearance[3 * 8 + 0] =
                                     static_cast<std::uint8_t>(archer_clearance);
                             });
        until_turn_of(*fight.session, "Archer");
        return offered(*fight.session, "ranged", "Ogre").has_value();
    };
    check(can_shoot(0, 1), "Impassable ground of no height lets the arrow by");
    check(!can_shoot(2, 1), "A tree stops it");
    check(can_shoot(2, 2), "From a hill the archer shoots over the tree");
}

// The party's facing (combatst.pas and combatai.pas): its enemies flee along
// it, east when it faced east and west when it faced west; and the script's
// change to the party's movement moves only the party (cbtacts.pas,
// CalcCreatureMovement), a byte that wraps.
void the_party_facing_and_movement()
{
    const auto flees_to = [](int facing)
    {
        auto coward = creature(20, 0);
        coward.hit_points = 2;
        coward.morale = 0x80 + 10;
        coward.movement = 12;
        auto slow = creature(50);
        slow.movement = 1;
        auto fight = arrange({{"Fighter", rules::Side::party, {3, 7}, slow},
                              {"Coward", rules::Side::opposition, {4, 3}, coward}},
                             191, {}, 50, GoldBoxGame::pool_of_radiance, false, false,
                             [facing](rules::Encounter &encounter)
                             {
                                 encounter.party_facing = facing;
                             });
        auto &session = *fight.session;
        all_quick(
            session,
            [&]
            {
                return view_of(session.snapshot(), "Coward").fled;
            },
            10);
        const auto &view = view_of(session.snapshot(), "Coward");
        return view.fled ? view.cell.x : -1;
    };
    check(flees_to(2) == 7 && flees_to(6) == 0,
          "The party's enemies flee along its facing, off the side it faced");

    const auto movement_feet = [](int modifier)
    {
        auto walker = creature(50);
        walker.movement = 6;
        auto fight = arrange({{"Walker", rules::Side::party, {0, 3}, walker},
                              {"Kobold", rules::Side::opposition, {7, 3}, walker}},
                             21, {}, 100, GoldBoxGame::pool_of_radiance, false, false,
                             [modifier](rules::Encounter &encounter)
                             {
                                 encounter.party_move_modifier = modifier;
                             });
        const auto state = fight.session->snapshot();
        return std::pair{view_of(state, "Walker").movement_feet,
                         view_of(state, "Kobold").movement_feet};
    };
    check(movement_feet(3) == std::pair{45, 30}, "3 more squares for the party alone");
    check(movement_feet(253) == std::pair{15, 30}, "253 takes 3 away");
    check(movement_feet(250) == std::pair{5, 30}, "Below 1 is 1");

    // Pools of Darkness adds the modifier after Haste (charhlp.pas,
    // RecalcMovement): a hasted 12 less 6 is 18, where Pool of Radiance
    // doubles 12 less 6, 12.
    const auto hasted_feet = [](GoldBoxGame game, int modifier)
    {
        auto walker = creature(50);
        walker.movement = 12;
        walker.effects = {{39, 5, 0, false}};
        auto fight = arrange({{"Walker", rules::Side::party, {0, 3}, walker},
                              {"Kobold", rules::Side::opposition, {7, 3}, creature(50)}},
                             21, {}, 100, game, false, false,
                             [modifier](rules::Encounter &encounter)
                             {
                                 encounter.party_move_modifier = modifier;
                             });
        return view_of(fight.session->snapshot(), "Walker").movement_feet;
    };
    check(hasted_feet(GoldBoxGame::pools_of_darkness, 250) == 90 &&
              hasted_feet(GoldBoxGame::pool_of_radiance, 250) == 60,
          "Pools of Darkness takes the 6 from the hasted movement");
    check(hasted_feet(GoldBoxGame::pools_of_darkness, 230) == 5, "Below 1 is 1 there too");
}

// Spiritual Hammer (magic.pas, SpellSpiritualHammer; effhndlr.pas,
// EffSpiritualHammer): its caster gains a hammer +1 while the spell lasts, a
// minute (a round) a level. Pool of Radiance leaves it to be readied and ends
// the spell when it is put away; Curse readies it at once and keeps it put
// away; Secret readies it when no weapon is.
void spiritual_hammer_gives_its_hammer()
{
    using original::ClassSlot;

    struct Cast
    {
        Fight fight;
        bool gained{};
    };

    const auto cast_hammer = [](GoldBoxGame game, std::uint8_t hammer_type)
    {
        std::vector<por::ItemTemplate> types(256);
        auto &hammer = types[hammer_type];
        hammer.hands = 1;
        hammer.small_medium_damage = {1, 4, 1};
        hammer.large_damage = {1, 4, 0};
        hammer.class_restrictions = 0xFF;
        por::CharacterRecord record;
        record.game = game;
        record.base_thac0 = 20;
        record.base_armor_class = 10;
        record.max_hit_points = 30;
        record.base_movement = 12;
        record.base_attacks[0] = {2, {1, 2, 0}};
        record.current_abilities = {10, 10, 10, 10, 10, 10, 0};
        record.levels.cleric = 3;
        record.item_limit = 0xFF;
        Cast cast{arrange(
            {{"Cleric", rules::Side::party, {1, 3}, caster(ClassSlot::cleric, 3, {28})},
             {"Kobold", rules::Side::opposition, {6, 3}, creature(200, 0)}},
            71, {}, 100, game, false, false,
            [&record](rules::Encounter &encounter)
            {
                encounter.participants.front().character_record =
                    original::encode_fight_record(record);
            },
            types)};
        auto &session = *cast.fight.session;
        until_turn_of(session, "Cleric");
        check(session.submit(*cast_command(session, 28)), "The cleric casts Spiritual Hammer");
        for (int step = 0; step < 40 && logged(session, "{name} casts {spell}.") == 0; ++step)
        {
            if (actor_name(session) == "Cleric")
            {
                if (const auto aim = aim_at_cell(session, {1, 3}))
                {
                    session.submit(*aim);
                    continue;
                }
            }
            session.submit(order(session, "end"));
        }
        cast.gained = logged(session, "{name} gains an item.") == 1;
        return cast;
    };
    const auto hammer_command = [](const rules::CombatSession &session,
                                   std::string_view verb) -> std::optional<rules::Command>
    {
        for (const auto &c : session.legal_commands())
        {
            if (c.verb == verb && c.label == "Spiritual Hammer")
            {
                return c;
            }
        }
        return std::nullopt;
    };
    const auto offered_hammer = [&](const rules::CombatSession &session, std::string_view verb)
    {
        return hammer_command(session, verb).has_value();
    };
    const auto hammer_blow = [](const rules::CombatSession &session)
    {
        const auto blow = left_by_fight(session, "Cleric").attacks[0];
        return blow.dice == 1 && blow.sides == 4 && blow.modifier == 2;
    };

    auto pool = cast_hammer(GoldBoxGame::pool_of_radiance, 20);
    auto &pool_fight = *pool.fight.session;
    until_turn_of(pool_fight, "Cleric");
    check(pool.gained && offered_hammer(pool_fight, "ready") && !hammer_blow(pool_fight),
          "Pool of Radiance's hammer comes to be readied");
    pool_fight.submit(*hammer_command(pool_fight, "ready"));
    check(hammer_blow(pool_fight), "Readied, it strikes for 1d4+1 and its +1");
    pool_fight.submit(*hammer_command(pool_fight, "unready"));
    check(!offered_hammer(pool_fight, "ready") && !offered_hammer(pool_fight, "unready"),
          "Put away, it ends its spell and is gone");

    auto curse = cast_hammer(GoldBoxGame::curse_of_the_azure_bonds, 20);
    auto &curse_fight = *curse.fight.session;
    check(curse.gained && hammer_blow(curse_fight), "Curse's hammer comes readied");
    until_turn_of(curse_fight, "Cleric");
    curse_fight.submit(*hammer_command(curse_fight, "unready"));
    check(offered_hammer(curse_fight, "ready"), "Put away, Curse's hammer stays");

    auto secret = cast_hammer(secret_game, 6);
    auto &secret_fight = *secret.fight.session;
    check(secret.gained && hammer_blow(secret_fight),
          "Secret's hammer comes readied to an empty hand");
    for (int step = 0; step < 200 && secret_fight.snapshot().round < 6; ++step)
    {
        secret_fight.submit(order(secret_fight, "end"));
    }
    until_turn_of(secret_fight, "Cleric");
    check(!offered_hammer(secret_fight, "unready") && !hammer_blow(secret_fight),
          "Its 3 rounds over, the hammer is gone");
    check(view_of(secret_fight.snapshot(), "Cleric").items_gained.empty(),
          "A hammer gone with its spell does not outlast the fight");
    const auto kept = view_of(curse_fight.snapshot(), "Cleric").items_gained;
    const auto record =
        kept.empty() ? std::nullopt : por::item_of_original_key(kept.front().definition);
    check(kept.size() == 1 && kept.front().name == "Spiritual Hammer" && record &&
              original::is_spiritual_hammer(*record, GoldBoxGame::curse_of_the_azure_bonds),
          "While its spell lasts, the hammer outlasts the fight as an item its caster carries");
}

// A readied item lays its own effect on its bearer (viewchar.pas,
// ToggleReadyItem and ToggleItemEffect): in Pool of Radiance by its special
// byte's handler, from Curse on by the byte's 0x80 alone, read by the fight's
// numbers; a record holding the effect already keeps one.
void readied_items_give_their_effects()
{
    const auto effects_with = [](GoldBoxGame game, std::array<std::uint8_t, 3> bytes, bool readied,
                                 std::vector<por::EffectRecord> own = {})
    {
        auto record = kobold_record();
        record.game = game;
        por::ItemRecord item;
        item.readied_raw = readied ? 1 : 0;
        item.effect_codes = bytes;
        por::ItemTemplate ring;
        ring.worn_location = 9;
        const std::vector<original::CarriedItem> gear{{item, ring}};
        std::vector<int> codes;
        for (const auto &e : original::combatant_from_record(record, gear, own).effects)
        {
            codes.push_back(e.code);
        }
        return codes;
    };
    constexpr auto pool = GoldBoxGame::pool_of_radiance;
    check(effects_with(pool, {0, 61, 0x81}, true) == std::vector<int>{661} &&
              effects_with(pool, {0, 61, 0x81}, false).empty(),
          "A Ring of Fire Resistance gives its effect while readied");
    check(effects_with(pool, {0, 38, 0x83}, true).empty(),
          "Gauntlets of Ogre Power's handler grants no effect");
    check(effects_with(secret_game, {0, 75, 0x80}, true) == std::vector<int>{475} &&
              effects_with(secret_game, {0, 5, 0x85}, true).empty(),
          "Secret's giant-bane sword gives its effect by Secret's numbers");
    check(effects_with(GoldBoxGame::curse_of_the_azure_bonds, {0, 89, 0x80}, true) ==
              std::vector<int>{89},
          "Curse's Cloak of Displacement displaces its wearer");
    por::EffectRecord displaced;
    displaced.code = 89;
    check(effects_with(secret_game, {0, 89, 0x80}, true, {displaced}) == std::vector<int>{89},
          "A record holding the item's effect keeps one");
    constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
    check(effects_with(GoldBoxGame::pools_of_darkness, {0, 89, 0x80}, true) ==
                  std::vector<int>{89} &&
              effects_with(GoldBoxGame::pools_of_darkness, {0, 89, 0x8F}, true).empty(),
          "Pools of Darkness grants by the special byte's 0x80 alone, by its numbers");
    check(effects_with(treasures, {0, 89, 0x8F}, true) == std::vector<int>{89} &&
              effects_with(treasures, {0, 89, 0x0F}, true) == std::vector<int>{89} &&
              effects_with(treasures, {0, 23, 0x80}, true).empty(),
          "Treasures grants by 0x0F and 0x8F too, but never Spiritual Hammer's effect");
    check(effects_with(GoldBoxGame::gateway_to_the_savage_frontier, {0, 89, 0x80}, true) ==
                  std::vector<int>{89} &&
              effects_with(GoldBoxGame::unlimited_adventures, {0, 89, 0x80}, true) ==
                  std::vector<int>{89},
          "Gateway's and Unlimited Adventures' cloaks of displacement displace their wearers");
}

// Readied gauntlets of ogre power (special 83h) make Strength 18/00 and a
// girdle of giant strength (85h, its second byte 5: Secret's) 23 in Secret,
// Pools of Darkness and Treasures, as in the kit (fxengine.pas,
// RecalcAbility); not when put away, never lower than the wearer's own, and
// gauntlets after the girdle leave its 23 (Bugs). Curse and Gateway read 83h
// not at all.
void strength_items_give_their_strength()
{
    const auto strength_with =
        [](GoldBoxGame game, int own, std::vector<std::array<std::uint8_t, 3>> worn, bool readied)
    {
        auto record = kobold_record();
        record.game = game;
        // Its own Strength and its current one, as a record's stand with no
        // effect on it: Curse and Gateway work items out from the own scores.
        record.abilities.strength = static_cast<std::uint8_t>(own);
        record.current_abilities.strength = static_cast<std::uint8_t>(own);
        std::vector<original::CarriedItem> gear;
        for (const auto &bytes : worn)
        {
            por::ItemRecord item;
            item.readied_raw = readied ? 1 : 0;
            item.effect_codes = bytes;
            por::ItemTemplate place;
            place.worn_location = 9;
            gear.push_back({item, place});
        }
        const auto c = original::combatant_from_record(record, gear);
        return std::pair{c.strength, c.exceptional_strength};
    };
    static constexpr std::array<std::uint8_t, 3> gauntlets{0, 0, 0x83}, girdle{0, 5, 0x85};
    for (const auto game : {secret_game, GoldBoxGame::pools_of_darkness,
                            GoldBoxGame::treasures_of_the_savage_frontier})
    {
        const auto name = std::string(opengold::game_title(game));
        check(strength_with(game, 12, {gauntlets}, true) == std::pair{18, 100} &&
                  strength_with(game, 12, {girdle}, true) == std::pair{23, 0},
              name + ": gauntlets give Strength 18/00 and the girdle 23, while readied");
        check(strength_with(game, 12, {gauntlets, girdle}, false) == std::pair{12, 0},
              name + ": put away, they give nothing");
        check(strength_with(game, 12, {girdle, gauntlets}, true) == std::pair{23, 0},
              name + ": gauntlets after the girdle leave its 23");
    }
    check(strength_with(GoldBoxGame::curse_of_the_azure_bonds, 12, {gauntlets}, true) ==
                  std::pair{12, 0} &&
              strength_with(GoldBoxGame::gateway_to_the_savage_frontier, 12, {gauntlets}, true) ==
                  std::pair{12, 0},
          "Curse's and Gateway's 83h gives no Strength");
}

// Pool of Radiance's Gauntlets of Ogre Power (handler 131, effhndlr.pas
// EffGauntlets) make Strength 18/00 while readied where that beats the
// current Strength, and give it back when put away; another handler, the
// Cloak of Displacement's 133, changes no score.
void pool_gauntlets_give_strength_18_00()
{
    const auto strength_with =
        [](int strength, int exceptional, std::array<std::uint8_t, 3> bytes, bool readied)
    {
        auto record = kobold_record();
        record.game = GoldBoxGame::pool_of_radiance;
        record.abilities.strength = static_cast<std::uint8_t>(strength);
        record.abilities.exceptional_strength = static_cast<std::uint8_t>(exceptional);
        record.current_abilities.strength = static_cast<std::uint8_t>(strength);
        record.current_abilities.exceptional_strength = static_cast<std::uint8_t>(exceptional);
        por::ItemRecord item;
        item.readied_raw = readied ? 1 : 0;
        item.effect_codes = bytes;
        por::ItemTemplate place;
        place.worn_location = 9;
        const std::vector<original::CarriedItem> gear{{item, place}};
        const auto c = original::combatant_from_record(record, gear);
        return std::pair{c.strength, c.exceptional_strength};
    };
    static constexpr std::array<std::uint8_t, 3> gauntlets{0, 38, 0x83}, cloak{0, 89, 0x85};
    check(strength_with(12, 0, gauntlets, true) == std::pair{18, 100},
          "Pool's readied gauntlets give Strength 18/00");
    check(strength_with(12, 0, gauntlets, false) == std::pair{12, 0},
          "Pool's gauntlets put away give nothing");
    check(strength_with(18, 50, gauntlets, true) == std::pair{18, 100},
          "Pool's gauntlets raise 18/50 to 18/00");
    check(strength_with(19, 0, gauntlets, true) == std::pair{19, 0},
          "Pool's gauntlets leave a Strength above 18/00");
    check(strength_with(12, 0, cloak, true) == std::pair{12, 0},
          "Pool's Cloak of Displacement changes no score");
}

// The original rules' difficulty changes the monsters only (Difficulty,
// 2026-11-15): their to-hit, Hit Points and Armor Class, Normal nothing; a game
// that scales Hit Points by its own levels keeps that scaling.
void difficulty_changes_the_monsters()
{
    using original::DifficultyLevel;
    check(original::game_hit_points_percent(DifficultyLevel::easy) == 75 &&
              original::game_hit_points_percent(DifficultyLevel::normal) == 100 &&
              original::game_hit_points_percent(DifficultyLevel::nightmare) == 150 &&
              original::game_hit_points_percent(DifficultyLevel::infernal) == 200,
          "LOAD MONSTER's quarters: Squire to Champion, and Infernal twice");
    check(original::scales_monster_hit_points(secret_game) &&
              original::scales_monster_hit_points(GoldBoxGame::treasures_of_the_savage_frontier) &&
              !original::scales_monster_hit_points(GoldBoxGame::pool_of_radiance) &&
              !original::scales_monster_hit_points(GoldBoxGame::curse_of_the_azure_bonds),
          "Secret and the later games scale Hit Points themselves");
    for (const rules::OriginalStrength strength :
         {rules::OriginalStrength{75, -2, -2}, rules::OriginalStrength{},
          rules::OriginalStrength{200, 3, 3}})
    {
        auto monster = creature(41);
        monster.thac0 = 15;
        monster.armor_class = monster.rear_armor_class = 4;
        auto fight = arrange({{"Fighter", rules::Side::party, {1, 3}, creature(30)},
                              {"Kobold", rules::Side::opposition, {6, 3}, monster}},
                             5, {}, 100, GoldBoxGame::pool_of_radiance, false, false,
                             [&strength](rules::Encounter &encounter)
                             {
                                 encounter.participants.back().original_strength = strength;
                             });
        const auto &kobold = view_of(fight.session->snapshot(), "Kobold");
        const auto &fighter = view_of(fight.session->snapshot(), "Fighter");
        check(kobold.max_hit_points == 41 * static_cast<int>(strength.hit_points_percent) / 100 &&
                  kobold.armor_class == 4 - strength.armor_class_bonus &&
                  fighter.max_hit_points == 30,
              "The monster's Hit Points and Armor Class follow the level, the party's not");
    }
}

// Gateway's effects by the fight's numbers are Curse's, but for its own; Pools
// of Darkness' and Treasures' are Secret's, but for those their engine moved
// and its own (canonical_effect, docs/CAMPAIGN-GUIDE.md).
void later_games_effects_take_their_own_numbers()
{
    constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
    constexpr auto darkness = GoldBoxGame::pools_of_darkness;
    constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
    for (const int code : {3, 7, 13, 27, 35, 57, 87, 122, 139, 144, 147})
    {
        check(original::canonical_effect(code, gateway) ==
                  original::canonical_effect(code, GoldBoxGame::curse_of_the_azure_bonds),
              "Gateway's effect " + std::to_string(code) + " is Curse's");
    }
    check(original::canonical_effect(160, gateway) == 137 &&
              original::canonical_effect(126, gateway) == 126 + original::gateway_effect_offset &&
              original::canonical_effect(158, gateway) == 158 + original::gateway_effect_offset,
          "Gateway's own effects take numbers of their own");
    for (int code = 1; code <= 127; ++code)
    {
        check(original::canonical_effect(code, treasures) ==
                  original::canonical_effect(code, darkness),
              "Treasures' effect " + std::to_string(code) + " is Pools of Darkness's");
    }
    check(original::canonical_effect(156, treasures) == 336 &&
              original::canonical_effect(140, treasures) == 140 + original::vga_effect_offset,
          "Treasures' later effects: holding still as Curse's 136, the rest its own");
    original::Combatant vorpal;
    vorpal.effects.push_back({original::canonical_effect(160, treasures), 0, 255, true});
    check(original::Combatant::decode(vorpal.encode()) == vorpal,
          "A creature keeps the engine's own effects through its profile");
}

// Gateway's effects that share Curse's numbers but not its rules (its
// effhndlr.pas): a shambling mound engulfs on 1 to 4 of a d10 at any hit, not
// on two hits; poison rides the first attack. And its own: a stirge's and a
// squid's holds, a harpy's charming touch, a mummy's disease, Vaalgamon's
// regeneration and a black dragon's surrender when last.
void gateway_effects_play_their_own()
{
    constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
    constexpr auto curse = GoldBoxGame::curse_of_the_azure_bonds;
    const auto with = [](int code, int rate = 2)
    {
        auto c = creature(500);
        c.attacks[0] = {rate, 1, 2, 0};
        c.effects.push_back({code, 0, 0, false});
        return c;
    };
    const auto logs = [&](const original::Combatant &attacker, std::string_view line,
                          GoldBoxGame game, std::string_view who = {})
    {
        auto fight = attack_until(
            attacker, victim(500),
            [line, who](const rules::CombatSession &session)
            {
                return logged(session, line, who) > 0;
            },
            47, game);
        return logged(*fight.session, line, who) > 0;
    };
    check(logs(with(257), "{attacker} engulfs {name}.", gateway, "Monster") &&
              !logs(with(257), "{attacker} engulfs {name}.", curse, "Monster"),
          "Gateway's shambling mound engulfs at a single blow; Curse's needs two");
    check(logs(with(64), "{name} is poisoned.", gateway) &&
              !logs(with(64), "{name} is poisoned.", curse),
          "Gateway's poison rides the first attack, Curse's the second");
    check(logs(with(original::canonical_effect(149, gateway)), "{attacker} attaches to {name}.",
               gateway, "Monster"),
          "A Gateway stirge takes hold");
    check(logs(with(original::canonical_effect(155, gateway)), "{attacker} constricts {name}.",
               gateway, "Monster"),
          "A Gateway squid constricts");
    check(logs(with(original::canonical_effect(154, gateway)), "{name} is charmed.", gateway),
          "A Gateway harpy's touch charms");
    check(logs(with(original::canonical_effect(159, gateway)), "{name} is diseased.", gateway),
          "A Gateway mummy's touch diseases");

    auto dragon = with(original::canonical_effect(158, gateway));
    dragon.hit_points = 15;
    check(logs(dragon, "{name} surrenders.", gateway),
          "Gateway's black dragon, last of its side, surrenders below 20 Hit Points");

    auto vaalgamon = with(original::canonical_effect(161, gateway));
    vaalgamon.hit_points = 400;
    auto fight = attack_until(
        vaalgamon, victim(500),
        [](const rules::CombatSession &session)
        {
            return session.snapshot().round > 3;
        },
        47, gateway);
    check(view_of(fight.session->snapshot(), "Monster").hit_points > 400, "Vaalgamon regenerates");
}

// Gateway's effects that keep Pool of Radiance's numbers, their handlers
// being Pool of Radiance's (its effhndlr.pas): the wild boar fights on while
// down (99), the Ascorian mummy is proof against paralysis and poison (111)
// and holy water burns its undead (117); its efreeti takes 1 less fire a die
// (113, the kit's 219). Its hell hound breathes fire alone, which proof
// against breath does not turn aside (its magic.pas, EffBreatheFireAdjacent),
// and its ranger strikes harder the creatures its record flags as foes, near
// or far (EffRangerDamageBonus), not giants by name.
void gateway_effects_keep_pool_numbers()
{
    constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
    for (const int code : {99, 111, 117})
    {
        check(original::canonical_effect(code, gateway) == code,
              "Gateway's effect " + std::to_string(code) + " is Pool of Radiance's");
    }
    check(original::canonical_effect(113, gateway) ==
              original::canonical_effect(219, GoldBoxGame::unlimited_adventures),
          "Gateway's efreeti takes 1 less fire a die, as the kit's");

    const auto breath_on_the_proof = [](GoldBoxGame game)
    {
        auto hound = special({{331, 0, 0, false}}, 30);
        hound.attacks[0] = {0, 0, 0, 0};
        auto proof = victim(500);
        proof.effects.push_back({273, 0, 0, false});
        auto burn = arrange({{"Fighter", rules::Side::party, {3, 3}, proof},
                             {"Hound", rules::Side::opposition, {4, 3}, hound}},
                            223, {}, 100, game);
        play_until(
            *burn.session,
            [&](const std::string &actor)
            {
                return order(*burn.session, actor == "Hound" ? "quick" : "end");
            },
            [&]
            {
                return logged(*burn.session, "{name} breathes fire.") > 0 ||
                       burn.session->snapshot().round > 10;
            },
            400);
        check(logged(*burn.session, "{name} breathes fire.") > 0, "The hell hound breathes");
        return 500 - view_of(burn.session->snapshot(), "Fighter").hit_points;
    };
    const int burned = breath_on_the_proof(gateway);
    check(burned == 7 || burned == 3,
          "Gateway's hell hound burns one proof against breath: fire alone");
    check(breath_on_the_proof(GoldBoxGame::curse_of_the_azure_bonds) == 0,
          "Curse's breathes fire and breath, which the proof turns aside");

    auto ranger = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{334, 0, 0, false}});
    ranger.class_levels[static_cast<std::size_t>(original::ClassSlot::ranger)] = 10;
    auto flagged = creature(1000, 0);
    flagged.traits = original::trait::ranger_foe;
    auto named_giant = creature(1000, 0);
    named_giant.kin = original::kin::giant;
    check(first_hit(ranger, flagged, gateway) == 11,
          "Gateway's ranger adds its level against a creature flagged as its foe");
    check(first_hit(ranger, named_giant, gateway) == 1,
          "Not against one only the giants' names call a giant");
}

// A Gateway fight on an open field: the Attacker strikes the Target at each
// of its turns, the module's options chosen by `choose`.
Fight gateway_fight(const original::Combatant &attacker, const original::Combatant &target,
                    const std::function<void(rules::RulesModule &)> &choose,
                    const std::function<bool(const rules::CombatSession &)> &done)
{
    original::Content content;
    content.game = GoldBoxGame::gateway_to_the_savage_frontier;
    Fight fight{original::rules_module(std::move(content)), nullptr};
    choose(*fight.module);
    rules::Encounter encounter;
    encounter.battlefield = {8, 8, std::vector<rules::Terrain>(64, rules::Terrain::open)};
    const auto add = [&encounter](rules::EntityId id, std::string name, rules::Side side,
                                  rules::Cell cell, const original::Combatant &numbers)
    {
        rules::Participant participant;
        participant.id = id;
        participant.name = std::move(name);
        participant.definition = side == rules::Side::party ? "member" : "monster";
        participant.side = side;
        participant.cell = cell;
        participant.character_profile = numbers.encode();
        encounter.participants.push_back(participant);
    };
    add(1, "Attacker", rules::Side::party, {3, 3}, attacker);
    add(2, "Target", rules::Side::opposition, {4, 3}, target);
    auto bystander = creature(1000, 0);
    bystander.movement = 0;
    add(3, "Ogre", rules::Side::opposition, {7, 7}, bystander);
    fight.session = fight.module->create(std::move(encounter), 53);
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
            return done(session) || session.snapshot().round > 20;
        },
        600);
    return fight;
}

// Gateway's two options (docs/CAMPAIGN-GUIDE.md), both off by default as its
// original plays: a ghoul's touch paralyzes an elf, and its stone golem
// takes harm from any magic weapon. On, an elf is spared the ghoul, as the
// AD&D 2nd edition rule has it, and only a weapon of +2 or better harms the
// golem; the giant snake's paralyzing bite and the margoyle stay as they were.
void gateway_options_for_ghouls_and_the_stone_golem()
{
    const auto paralyzes_the_elf = [](int biter, bool spare_elves)
    {
        auto elf = victim(500);
        elf.race = 2;
        auto bites = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{67, 0, 0, false}});
        bites.traits = biter;
        const auto paralyzed = [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is paralyzed.") > 0;
        };
        auto fight = gateway_fight(
            bites, elf,
            [spare_elves](rules::RulesModule &module)
            {
                module.spare_elves_from_ghouls(spare_elves);
            },
            paralyzed);
        return paralyzed(*fight.session);
    };
    constexpr int ghoul = original::trait::gateway_ghoul, snake = 0;
    check(paralyzes_the_elf(ghoul, false), "Gateway's ghoul paralyzes an elf, as the original");
    check(!paralyzes_the_elf(ghoul, true), "With the option on it spares the elf");
    check(paralyzes_the_elf(snake, true), "The giant snake's bite still paralyzes an elf");

    const auto first_blow = [](int struck, bool plus_two_needed)
    {
        auto sword = monster({2, 1, 1, 9}, {0, 0, 0, 0}, {});
        sword.striker = original::StrikingItem{1, false, 0};
        sword.race = 7;
        auto golem = creature(1000, 0);
        golem.effects.push_back({119, 0, 0, false});
        golem.traits = struck;
        const auto hit = [](const rules::CombatSession &session)
        {
            return logged(session, "{attacker} hits {name} for {damage}.") > 0;
        };
        auto fight = gateway_fight(
            sword, golem,
            [plus_two_needed](rules::RulesModule &module)
            {
                module.harm_stone_golem_only_by_plus_two(plus_two_needed);
            },
            hit);
        return 1000 - view_of(fight.session->snapshot(), "Target").hit_points;
    };
    constexpr int stone_golem = original::trait::gateway_stone_golem, margoyle = 0;
    check(first_blow(stone_golem, false) == 10,
          "A sword +1 harms Gateway's stone golem, as the original");
    check(first_blow(stone_golem, true) == 0, "With the option on it does not");
    check(first_blow(margoyle, true) == 10, "It still harms the margoyle");
}

// Gateway's Elven Long Sword +2 vs Undead (name word 253) is a +1 sword in
// the original's record; the user made it +2 against the undead (creature
// type 4, 2026-12-02): its blow at one does 1 more, and at anyone else, or
// another sword's, no more.
void gateway_elven_sword_bites_the_undead()
{
    constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
    constexpr std::uint8_t vs_undead_word = 253, long_sword = 36;
    const auto first_blow = [&](bool elven, int creature_type)
    {
        auto wielder = kobold_record();
        wielder.game = gateway;
        wielder.race = 7;
        wielder.base_thac0 = 0;
        wielder.max_hit_points = wielder.current.hit_points_raw = 100;
        wielder.item_limit = 255;
        wielder.base_attacks[0] = {2, {1, 1, 0}};
        wielder.current_abilities = wielder.abilities = {10, 10, 10, 3, 10, 10, 0};
        std::vector<std::uint8_t> raw_sword(63);
        raw_sword[46] = long_sword;
        raw_sword[47] = elven ? vs_undead_word : 0;
        raw_sword[50] = 1;
        raw_sword[52] = raw_sword[57] = 1;
        const auto sword = opengold::por::decode_items(raw_sword)->front();
        por::ItemTemplate sword_type;
        sword_type.worn_location = 0;
        sword_type.hands = 1;
        sword_type.class_restrictions = 255;
        sword_type.small_medium_damage = sword_type.large_damage = {1, 1, 2};
        const std::array<original::CarriedItem, 1> gear{{{sword, sword_type}}};
        std::vector<por::ItemTemplate> item_types(long_sword + 1);
        item_types[long_sword] = sword_type;
        auto target = victim(500);
        target.creature_type = creature_type;
        target.armor_class = 10;
        auto fight = arrange(
            {{"Attacker",
              rules::Side::party,
              {3, 3},
              original::combatant_from_record(wielder, gear)},
             {"Target", rules::Side::opposition, {4, 3}, target}},
            53, {}, 100, gateway, false, false,
            [&](rules::Encounter &encounter)
            {
                auto &hero = encounter.participants.front();
                hero.character_record = original::encode_fight_record(wielder);
                hero.inventory.push_back(
                    {7, opengold::por::original_item_key(sword), 1, 0, "Sword"});
            },
            item_types);
        play_until(
            *fight.session,
            [&](const std::string &actor)
            {
                return actor == "Attacker" ? order(*fight.session, "melee", "Target")
                                           : order(*fight.session, "end");
            },
            [&]
            {
                return logged(*fight.session, "{attacker} hits {name} for {damage}.") > 0;
            });
        return 500 - view_of(fight.session->snapshot(), "Target").hit_points;
    };
    constexpr int undead = 4, other = 0;
    const int plain = first_blow(false, undead);
    check(plain > 0 && first_blow(true, other) == plain,
          "The Elven Long Sword strikes the living as its +1");
    check(first_blow(true, undead) == plain + 1, "The Elven Long Sword strikes the undead as a +2");
}

// Treasures' crystal battles (its effhndlr.pas, EffRedCrystal and
// ShowCrystalSmash): the first creature carrying a crystal to fall gives it
// up, and the others smash theirs; outside such a battle no crystal is won.
void treasures_crystal_battle_yields_one_crystal()
{
    constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
    auto fighter = creature(50);
    fighter.thac0 = -20;
    fighter.attacks[0] = {2, 1, 2, 40};
    const auto bearer = [&](int code)
    {
        auto c = creature(5);
        c.effects.push_back({original::canonical_effect(code, treasures), 0, 0, false});
        return c;
    };
    const auto battle = [&](bool crystals)
    {
        return arrange({{"Fighter", rules::Side::party, {3, 3}, fighter},
                        {"Red", rules::Side::opposition, {2, 2}, bearer(128)},
                        {"Green", rules::Side::opposition, {4, 3}, bearer(129)},
                        {"Blue", rules::Side::opposition, {2, 4}, bearer(130)}},
                       47, {}, 100, treasures, false, false,
                       [crystals](rules::Encounter &encounter)
                       {
                           encounter.crystals = crystals;
                       });
    };
    auto fight = battle(true);
    auto &session = *fight.session;
    until_turn_of(session, "Fighter");
    session.submit(order(session, "melee", "Green"));
    check(view_of(session.snapshot(), "Green").hit_points <= 0 && session.snapshot().crystal == 1U,
          "The green crystal's bearer falls first: the party has its crystal");
    const auto smashes = [&](std::string_view name)
    {
        const auto line = std::string(name) + " smashes a crystal.";
        return std::ranges::count(session.snapshot().log_entries, line, &rules::LogEntry::english);
    };
    check(smashes("Red") == 1 && smashes("Blue") == 1 && smashes("Green") == 0,
          "The other bearers smash theirs");
    until_turn_of(session, "Fighter");
    session.submit(order(session, "melee", "Red"));
    check(view_of(session.snapshot(), "Red").hit_points <= 0 && session.snapshot().crystal == 1U,
          "A second bearer's fall gives no other crystal");
    const auto restored = fight.module->restore(session.save());
    check(restored && restored->snapshot().crystal == 1U, "A saved fight keeps the crystal won");

    auto ordinary = battle(false);
    until_turn_of(*ordinary.session, "Fighter");
    ordinary.session->submit(order(*ordinary.session, "melee", "Green"));
    check(!ordinary.session->snapshot().crystal &&
              logged(*ordinary.session, "{name} smashes a crystal.") == 0,
          "Outside a crystal battle no crystal is won");
}

// Treasures' own effects (its effhndlr.pas): a kampfult crushes what it
// hits, a yeti grabs and a remorhaz swallows whole at an attack roll of 20.
void treasures_effects_play_their_own()
{
    constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
    const auto with = [](int code)
    {
        auto c = creature(500);
        c.attacks[0] = {20, 1, 2, 0};
        c.effects.push_back({code, 0, 0, false});
        return c;
    };
    const auto logs = [&](const original::Combatant &attacker, std::string_view line)
    {
        auto fight = attack_until(
            attacker, victim(500),
            [line](const rules::CombatSession &session)
            {
                return logged(session, line) > 0;
            },
            47, treasures);
        return logged(*fight.session, line) > 0;
    };
    check(logs(with(original::canonical_effect(144, treasures)), "{name} is being crushed.") &&
              logs(with(original::canonical_effect(144, treasures)),
                   "{attacker} squeezes {name} for {damage}."),
          "A kampfult crushes what it holds");
    check(logs(with(original::canonical_effect(149, treasures)), "{attacker} grabs {name}."),
          "A yeti grabs at an attack roll of 20");
    check(logs(with(original::canonical_effect(155, treasures)), "{name} is swallowed whole."),
          "A remorhaz swallows whole");
    check(original::canonical_effect(132, treasures) ==
                  original::canonical_effect(154, GoldBoxGame::gateway_to_the_savage_frontier) &&
              original::canonical_effect(136, treasures) ==
                  original::canonical_effect(151, GoldBoxGame::gateway_to_the_savage_frontier),
          "Treasures' harpy and Icewind Dale effects are Gateway's");
}

// A Treasures stone guardian (its effect 141, EffResistItemTypes) takes a
// quarter from an edge or a point, and nothing from a weapon whose type may
// be thrown (property 10h), even one swung in melee.
void a_stone_guardian_turns_thrown_weapons()
{
    constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
    const auto first_blow = [&](const original::StrikingItem &weapon)
    {
        auto striker = monster({2, 1, 1, 7}, {0, 0, 0, 0}, {});
        striker.striker = weapon;
        auto guardian = victim(500);
        guardian.effects.push_back({original::canonical_effect(141, treasures), 0, 0, false});
        auto fight = attack_until(
            striker, guardian,
            [](const rules::CombatSession &session)
            {
                return logged(session, "{attacker} hits {name} for {damage}.", "Monster") > 0;
            },
            47, treasures);
        return 500 - view_of(fight.session->snapshot(), "Victim").hit_points;
    };
    constexpr int slashing = 0, bludgeoning = 0x80;
    check(first_blow({0, false, bludgeoning}) == 8, "A mace does its 8");
    check(first_blow({0, false, slashing}) == 2, "A sword does a quarter of its 8");
    original::StrikingItem hammer{0, false, bludgeoning};
    hammer.thrown = true;
    check(first_blow(hammer) == 0, "A hammer of a type that may be thrown does nothing");
    original::Combatant thrown;
    thrown.striker = hammer;
    check(original::Combatant::decode(thrown.encode())->striker == hammer,
          "A profile keeps that the weapon may be thrown");
}

// A Treasures yeti's fear when it surprises (its effect 152,
// EffFrightenAura): with the script's cell 54h set as the fight begins,
// each enemy that fails a save is frightened; without it, none is.
void yetis_frighten_when_they_surprise()
{
    constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
    auto yeti = creature(50);
    yeti.effects.push_back({original::canonical_effect(152, treasures), 0, 0, false});
    const auto frightened = [&](bool surprise)
    {
        const auto fight = arrange({{"Victim", rules::Side::party, {3, 3}, victim(50)},
                                    {"Yeti", rules::Side::opposition, {6, 3}, yeti}},
                                   47, {}, 100, treasures, false, false,
                                   [surprise](rules::Encounter &encounter)
                                   {
                                       encounter.frightening_surprise = surprise;
                                   });
        return logged(*fight.session, "{name} is frightened.") > 0;
    };
    check(frightened(true), "Surprised by the yeti, the victim is frightened");
    check(!frightened(false), "Met otherwise, it is not");

    // The fright lasts 2 rounds, and its flight with it (effhndlr.pas,
    // EffFear, as the effect is removed): the victim is forced to flee no
    // more after that. Until then the computer plays it (EffFrightenAura sets
    // its quickfight and npc); it stands still so that it cannot run away.
    auto rooted = victim(50);
    rooted.movement = 0;
    auto fight = arrange({{"Victim", rules::Side::party, {3, 3}, rooted},
                          {"Yeti", rules::Side::opposition, {6, 3}, yeti}},
                         47, {}, 100, treasures, false, false,
                         [](rules::Encounter &encounter)
                         {
                             encounter.frightening_surprise = true;
                         });
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &)
        {
            return offered(session, "end") ? order(session, "end") : order(session, "quick");
        },
        [&]
        {
            return session.snapshot().round > 6;
        });
    const int flights = logged(session, "{name} is forced to flee.");
    check(flights > 0 && flights <= 3, "The flight ends with the fright: forced to flee " +
                                           std::to_string(flights) + " times in 6 rounds");
}

// A Treasures stone golem (its effect 147, EffSlowAura): stone, it slows an
// enemy at its turn and takes nothing from a weapon below +2 nor from a
// spell; flesh (after Stone to Flesh), it takes any weapon's blow and counts
// its turns down to stone again.
void a_stone_golem_slows_and_turns_weapons_aside()
{
    constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
    const auto golem_effect = [](int strength)
    {
        return original::Effect{original::canonical_effect(147, treasures), 0, strength, false};
    };
    const auto golem = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {golem_effect(255)});
    // The golem plays by the computer, as its specials come at its turn.
    const auto logs = [&](const original::Combatant &attacker, std::string_view line)
    {
        auto fight = arrange({{"Victim", rules::Side::party, {3, 3}, victim(500)},
                              {"Monster", rules::Side::opposition, {4, 3}, attacker}},
                             47, {}, 100, treasures);
        auto &session = *fight.session;
        play_until(
            session,
            [&](const std::string &actor)
            {
                return order(session, actor == "Monster" ? "quick" : "end");
            },
            [&]
            {
                return logged(session, line) > 0 || session.snapshot().round > 10;
            },
            400);
        return logged(session, line) > 0;
    };
    check(logs(golem, "{name} slows {target}."), "The stone golem slows its enemy");
    check(logs(monster({2, 1, 1, 0}, {0, 0, 0, 0}, {golem_effect(1)}), "{name} returns to stone."),
          "Flesh, it returns to stone");
    const auto first_blow = [&](int plus, int strength)
    {
        auto striker = monster({2, 1, 1, 7}, {0, 0, 0, 0}, {});
        striker.striker = original::StrikingItem{plus, false, 0x80};
        auto target = victim(500);
        target.effects.push_back(golem_effect(strength));
        auto fight = attack_until(
            striker, target,
            [](const rules::CombatSession &session)
            {
                return logged(session, "{attacker} hits {name} for {damage}.", "Monster") > 0;
            },
            47, treasures);
        return 500 - view_of(fight.session->snapshot(), "Victim").hit_points;
    };
    check(first_blow(1, 255) == 0 && first_blow(2, 255) > 0,
          "Stone, it takes nothing from a +1 weapon and a +2's blow");
    check(first_blow(0, 1) > 0, "Flesh, a plain weapon harms it");
}

// Secret's giant-bane weapon (its effect 75, EffHolyWater): against one its
// record flags for it, 1 better to hit and 6d6 with the Strength bonus in
// place of the weapon's own damage; against others the weapon's.
void a_giant_bane_weapon_bites_giants()
{
    auto slayer = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{475, 0, 255, true}});
    slayer.strength = slayer.natural_strength = 18;
    slayer.exceptional_strength = slayer.natural_exceptional_strength = 100;
    const auto first_blow = [&](const original::Combatant &target)
    {
        auto fight = attack_until(
            slayer, target,
            [](const rules::CombatSession &session)
            {
                return logged(session, "{attacker} hits {name} for {damage}.", "Monster") > 0;
            },
            47, secret_game);
        return 500 - view_of(fight.session->snapshot(), "Victim").hit_points;
    };
    auto giant = victim(500);
    giant.traits = original::trait::giant_bane;
    const int bitten = first_blow(giant);
    check(bitten >= 6 + 6 && bitten <= 36 + 6,
          "A giant takes 6d6 and 18/00's 6 from the giant-bane weapon");
    check(first_blow(victim(500)) == 1, "Another takes the weapon's own 1");
}

// Secret's Delayed Blast Fireball waits the rounds its caster chooses on its
// square, then catches all within 3 (SpellDelayedBlastFireball, effect 100);
// a checkpoint keeps it waiting.
void a_blast_waits()
{
    using original::ClassSlot;
    auto fight = arrange_secret(
        {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 14, {315})},
         {"Near", rules::Side::opposition, {5, 3}, victim(200)}},
        359);
    auto &session = *fight.session;
    cast_now(session, "Mage", 315,
             [&]
             {
                 const auto legal = session.legal_commands();
                 const auto two =
                     std::ranges::find_if(legal,
                                          [](const rules::Command &c)
                                          {
                                              return c.verb == "blast_delay" && c.item == 2;
                                          });
                 check(two != legal.end(), "The caster chooses the delay");
                 session.submit(*two);
                 return aim_at_cell(session, {5, 3});
             });
    check(logged(session, "{name} sets a delayed blast fireball.") == 1 &&
              view_of(session.snapshot(), "Near").hit_points == 200,
          "The blast waits");
    const auto saved = session.save();
    check(fight.module->restore(saved)->save() == saved, "A checkpoint keeps the blast");
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return logged(session, "Delayed Blast Fireball goes off.") > 0 ||
                   session.snapshot().round > 6;
        });
    check(logged(session, "Delayed Blast Fireball goes off.") == 1 &&
              view_of(session.snapshot(), "Near").hit_points < 200,
          "It goes off on its square when its rounds are up");
}

void quick_ranks_original_weapons_by_accuracy()
{
    namespace bit = por::item_property;
    constexpr int sword_slot = 18, bow_slot = 44;
    auto record = kobold_record();
    record.race = 6;
    record.item_limit = 255;
    record.base_thac0 = 19;
    record.current.hit_points_raw = record.max_hit_points = 100;
    std::vector<por::ItemTemplate> types(45);
    auto &sword_type = types[sword_slot];
    sword_type.hands = 1;
    sword_type.class_restrictions = 255;
    sword_type.properties = bit::strength_bonus;
    sword_type.small_medium_damage = sword_type.large_damage = {2, 12, 0};
    auto &bow_type = types[bow_slot];
    bow_type.hands = 2;
    bow_type.class_restrictions = 255;
    bow_type.range = 8;
    bow_type.rate_of_fire = 2;
    bow_type.properties = bit::fires_arrows | bit::fires_ammunition | bit::dexterity_missile;
    bow_type.small_medium_damage = bow_type.large_damage = {1, 4, 0};
    for (const auto &[more_accurate, adjacent, cursed, throwable] :
         {std::array{true, false, false, false}, std::array{false, false, false, false},
          std::array{true, true, false, false}, std::array{true, false, true, false},
          std::array{true, true, false, true}, std::array{false, true, false, true}})
    {
        bow_type.properties =
            throwable ? bit::thrown | bit::strength_bonus
                      : bit::fires_arrows | bit::fires_ammunition | bit::dexterity_missile;
        por::ItemRecord sword;
        sword.type = sword_slot;
        sword.readied_raw = 1;
        sword.cursed_raw = cursed ? 1 : 0;
        sword.magic_bonus = more_accurate ? 0 : 3;
        por::ItemRecord bow;
        bow.type = bow_slot;
        bow.magic_bonus = more_accurate ? 3 : 0;
        sword.stack_size = bow.stack_size = 1;
        sword.write_item_fields();
        bow.write_item_fields();
        const std::array<original::CarriedItem, 2> gear{{{sword, sword_type}, {bow, bow_type}}};
        auto archer = original::combatant_from_record(record, gear);
        archer.initiative_bonus = 20;
        const auto enemy = adjacent ? rules::Cell{3, 2} : rules::Cell{5, 2};
        auto armored = creature(100);
        armored.armor_class = armored.rear_armor_class = -5;
        auto exposed = creature(100);
        exposed.armor_class = exposed.rear_armor_class = 10;
        auto encounter = arrange(
            {{"Fighter", rules::Side::party, {2, 2}, archer},
             {"Armored", rules::Side::opposition, enemy, armored},
             {"Exposed", rules::Side::opposition, {6, 3}, exposed}},
            4, {}, 100, GoldBoxGame::pool_of_radiance, false, false,
            [&](rules::Encounter &battle)
            {
                auto &member = battle.participants.front();
                member.character_record = original::encode_fight_record(record);
                member.inventory = {{7, por::original_item_key(sword), 1, 0, "Sword"},
                                    {8, por::original_item_key(bow), 1, -1, "Bow"}};
            },
            types);
        until_turn_of(*encounter.session, "Fighter");
        const auto exposed_id = view_of(encounter.session->snapshot(), "Exposed").id;
        check(encounter.session->submit(choose_quick_command(*encounter.session, false)),
              "The Original Quick turn is legal");
        const bool shot = !encounter.session->projectile_cues().empty();
        check(shot == (more_accurate && (!adjacent || throwable) && !cursed),
              "Original Quick compares legal attacks by hit chance and respects cursed gear "
              "(more accurate bow " +
                  std::to_string(more_accurate) + ", adjacent hostile " + std::to_string(adjacent) +
                  ", cursed sword " + std::to_string(cursed) + ", fired " + std::to_string(shot) +
                  ")");
        if (shot)
        {
            check(encounter.session->projectile_cues().front().target == exposed_id,
                  "Original Quick shoots at the target it has the best chance of hitting");
        }
        else
        {
            check(logged(*encounter.session, "{attacker} hits {name} for {damage}.", "Fighter") ||
                      logged(*encounter.session, "{attacker} misses {name}.", "Fighter"),
                  "Quick makes a melee attack when that is its best legal option");
        }
    }
}

void quick_magic_user_readies_darts_when_melee_is_unreachable()
{
    namespace bit = por::item_property;
    constexpr std::uint8_t dart_type = 9;
    auto record = kobold_record();
    record.race = 6;
    record.character_class = static_cast<std::uint8_t>(original::Profession::magic_user);
    record.levels = {};
    record.levels.mage = 1;
    record.item_limit = 0x01;
    record.base_attacks[0].damage = {3, 8, 0};
    record.base_thac0 = 10;
    record.current.hit_points_raw = record.max_hit_points = 30;
    std::vector<por::ItemTemplate> types(dart_type + 1);
    auto &dart = types[dart_type];
    dart.hands = 1;
    dart.class_restrictions = 255;
    dart.range = 6;
    dart.rate_of_fire = 6;
    dart.properties = bit::thrown | bit::dexterity_missile;
    dart.small_medium_damage = dart.large_damage = {1, 3, 0};
    por::ItemRecord bundle;
    bundle.type = dart_type;
    bundle.stack_size = 4;
    bundle.write_item_fields();

    auto mage = original::combatant_from_record(record);
    mage.initiative_bonus = 20;
    for (const bool walled : {false, true})
    {
        auto fight = arrange(
            {{"Magic-User", rules::Side::party, {2, 2}, mage},
             {"Orc", rules::Side::opposition, {5, 2}, creature(100)}},
            4, walled ? std::vector<rules::Cell>{{3, 2}} : std::vector<rules::Cell>{}, 100,
            GoldBoxGame::pool_of_radiance, false, false,
            [&](rules::Encounter &battle)
            {
                auto &member = battle.participants.front();
                member.character_record = original::encode_fight_record(record);
                member.inventory = {{7, por::original_item_key(bundle), 4, -1, "Dart"}};
            },
            types);
        until_turn_of(*fight.session, "Magic-User");
        if (!walled)
        {
            const auto folder =
                std::filesystem::path(OPENGOLD_BINARY_DIR) / "original-combat-fixtures";
            std::filesystem::create_directories(folder);
            std::ofstream fixture(folder / "quick_dart.save", std::ios::binary);
            fixture << fight.session->save();
            check(bool(fixture), "Write the Quick magic-user combat fixture");
        }
        const auto orc = view_of(fight.session->snapshot(), "Orc").id;
        check(fight.session->submit(choose_quick_command(*fight.session, false)),
              "Quick directs the magic-user's turn");
        const auto launches = fight.session->projectile_cues();
        const auto &user = view_of(fight.session->snapshot(), "Magic-User");
        check(user.cell == rules::Cell{2, 2},
              "The magic-user takes the turn from the original square");
        if (walled)
        {
            check(launches.empty() && user.remaining_item_uses(7).value_or(4) == 4,
                  "Quick cannot throw through the intervening wall");
        }
        else
        {
            check(launches.size() == 3 &&
                      std::ranges::all_of(launches,
                                          [orc](const auto &launch)
                                          {
                                              return launch.target == orc &&
                                                     launch.missile == rules::Missile::dart;
                                          }) &&
                      user.remaining_item_uses(7) == 1U,
                  "Quick readies the magic-user's only weapon and throws three darts at the orc");
        }
    }
}

void quick_dwarf_reaches_the_kobold_after_switching_weapons()
{
    using rules::Side;
    namespace bit = por::item_property;
    constexpr int sword_type = 36, bow_type = 43;
    constexpr rules::Cell start{2, 2}, target{7, 2};
    auto record = kobold_record();
    record.name = "Dwarf";
    record.race = 1; // Dwarf in the Pool record.
    record.character_class = static_cast<std::uint8_t>(original::Profession::fighter_thief);
    record.levels.fighter = record.levels.thief = 1;
    record.item_limit = 255;
    record.base_movement = 6;
    record.base_thac0 = 19;
    record.current.hit_points_raw = record.max_hit_points = 100;

    std::vector<por::ItemTemplate> types(bow_type + 1);
    auto &blade = types[sword_type];
    blade.hands = 1;
    blade.class_restrictions = 255;
    blade.small_medium_damage = blade.large_damage = {1, 8, 0};
    auto &launcher = types[bow_type];
    launcher.hands = 2;
    launcher.class_restrictions = 255;
    launcher.range = 8;
    launcher.rate_of_fire = 2;
    launcher.properties = bit::fires_arrows | bit::fires_ammunition | bit::dexterity_missile;
    launcher.small_medium_damage = launcher.large_damage = {1, 6, 0};

    for (const bool bow_better : {false, true})
    {
        por::ItemRecord sword;
        sword.type = sword_type;
        sword.magic_bonus = bow_better ? 0 : 3;
        por::ItemRecord bow;
        bow.type = bow_type;
        bow.magic_bonus = bow_better ? 3 : 0;
        bow.readied_raw = 1;
        sword.stack_size = bow.stack_size = 1;
        sword.write_item_fields();
        bow.write_item_fields();
        const std::array<original::CarriedItem, 2> gear{{{sword, blade}, {bow, launcher}}};
        auto dwarf = original::combatant_from_record(record, gear);
        dwarf.initiative_bonus = 20;
        for (std::uint64_t seed = 1; seed <= 32; ++seed)
        {
            auto fight = arrange(
                {{"Dwarf", Side::party, start, dwarf},
                 {"Kobold", Side::opposition, target, creature(100)}},
                seed, {}, 100, GoldBoxGame::pool_of_radiance, false, false,
                [&](rules::Encounter &encounter)
                {
                    auto &member = encounter.participants.front();
                    member.character_record = original::encode_fight_record(record);
                    member.inventory = {{7, por::original_item_key(sword), 1, -1, "Long sword"},
                                        {8, por::original_item_key(bow), 1, 0, "Long bow"}};
                },
                types);
            auto &session = *fight.session;
            until_turn_of(session, "Dwarf");
            check(session.submit(choose_quick_command(session, false)), "Take a Quick turn");
            const auto state = session.snapshot();
            const auto &after = view_of(state, "Dwarf");
            const auto diagnostic =
                " at seed " + std::to_string(seed) + " with " + after.weapon_in_hand + " at (" +
                std::to_string(after.cell.x) + ", " + std::to_string(after.cell.y) + ") and " +
                std::to_string(session.projectile_cues().size()) + " projectile cues";
            if (bow_better)
            {
                check(after.cell == start && !session.projectile_cues().empty(),
                      "Quick keeps and shoots the more accurate bow" + diagnostic);
            }
            else
            {
                check(after.weapon_in_hand == por::original_item_key(sword) &&
                          std::max(std::abs(after.cell.x - target.x),
                                   std::abs(after.cell.y - target.y)) == 1 &&
                          session.projectile_cues().empty() &&
                          (logged(session, "{attacker} hits {name} for {damage}.", "Dwarf") ||
                           logged(session, "{attacker} misses {name}.", "Dwarf")),
                      "Quick readies the more accurate sword, closes the open distance and swings" +
                          diagnostic);
            }
        }
    }
}

// The fight the original rules' combat view check plays (tests/
// original_combat_view_tests.gd): a magic-user's Fire Shield coming due,
// its flames to choose, and a Delayed Blast Fireball to cast.
// The turns the view's checks cast delayed spells on: a Fireball that goes
// off, one lost to a blow, and a cleric's cure of a wounded ally.
void write_composite_bow_fixture(const std::filesystem::path &folder)
{
    auto archer = creature(30);
    archer.thac0 = 0;
    archer.initiative_bonus = 20;
    archer.weapon_type = 45; // Pool of Radiance's Composite Long Bow.
    archer.missile = original::Missile{
        .range = 10, .rate_per_two_rounds = 2, .loaded = true, .needs_no_ammunition = true};
    std::vector<por::ItemTemplate> types(46);
    types[45].properties = por::item_property::fires_arrows | por::item_property::fires_ammunition;
    auto orc = creature(40);
    orc.movement = 3;
    auto fight =
        arrange({{"Front-rank fighter", rules::Side::party, {1, 2}, archer},
                 {"Second fighter", rules::Side::party, {1, 5}, archer},
                 {"Orc", rules::Side::opposition, {5, 1}, orc},
                 {"Far Orc", rules::Side::opposition, {7, 3}, orc},
                 {"Orc beyond the wall", rules::Side::opposition, {6, 0}, orc}},
                4, {{3, 1}}, 100, GoldBoxGame::pool_of_radiance, false, false, nullptr, types);
    until_turn_of(*fight.session, "Orc");
    check(fight.session->submit(order(*fight.session, "move", {}, rules::Cell{5, 2})),
          "The nearer orc moves before the party aims");
    until_turn_of(*fight.session, "Front-rank fighter");
    check(std::ranges::any_of(fight.session->legal_commands(),
                              [](const auto &c)
                              {
                                  return c.verb == "ranged" && c.target == 3;
                              }),
          "The front-rank fighter has a legal shot at the nearer orc");
    std::ofstream file(folder / "composite_bow_targets.save", std::ios::binary);
    file << fight.session->save();
    check(bool(file), "Write the composite bow targeting fixture");
    until_turn_of(*fight.session, "Second fighter");
    std::ofstream second(folder / "composite_bow_second.save", std::ios::binary);
    second << fight.session->save();
    check(bool(second), "Write the second fighter's view of the same orc");
}

void write_wall_aim_fixtures(const std::filesystem::path &folder)
{
    constexpr rules::Cell wall{3, 2}, far_wall{7, 7};
    for (const auto &[number, name, cls, front_clear] :
         {std::tuple{1, "wall_bless.save", original::ClassSlot::cleric, false},
          std::tuple{1, "wall_bless_clear.save", original::ClassSlot::cleric, true},
          std::tuple{2, "wall_curse.save", original::ClassSlot::cleric, false},
          std::tuple{34, "wall_cloud.save", original::ClassSlot::magic_user, false}})
    {
        auto spellcaster = caster(cls, 5, {number});
        spellcaster.initiative_bonus = 14;
        auto orc = creature(30);
        orc.movement = 0;
        auto fight = arrange({{"Caster", rules::Side::party, {1, 2}, spellcaster},
                              {"Rear Guard", rules::Side::party, {2, 2}, creature(40)},
                              {"Vanguard", rules::Side::party, {3, 3}, creature(40)},
                              {"Orc", rules::Side::opposition,
                               front_clear ? rules::Cell{6, 6} : rules::Cell{4, 3}, orc}},
                             4, {wall, far_wall});
        until_turn_of(*fight.session, "Caster");
        std::ofstream out(folder / name, std::ios::binary);
        out << fight.session->save();
        check(bool(out), "Write the area spell's wall-aim fixture");
        const auto cast = cast_command(*fight.session, number);
        check(cast && fight.session->submit(*cast), "Begin the area spell");
        play_until(
            *fight.session,
            [&](const std::string &)
            {
                return order(*fight.session, "end");
            },
            [&]
            {
                return aim_at_cell(*fight.session, wall).has_value();
            });
        check(!aim_at_cell(*fight.session, far_wall), "An out-of-range wall is not offered");
        const auto aim = aim_at_cell(*fight.session, wall);
        const auto footprint = fight.session->preview_area(*aim, wall);
        check(footprint && !footprint->empty() &&
                  std::ranges::find(*footprint, wall) == footprint->end(),
              "The selected wall is a legal center and is excluded from its footprint");
        check(fight.session->submit(*aim), "The caster can confirm a wall aim");
        const auto &state = fight.session->snapshot();
        const auto has_effect = [&](std::string_view actor, std::string_view effect)
        {
            return std::ranges::any_of(view_of(state, actor).status_effects,
                                       [&](const auto &view)
                                       {
                                           return view.name.source == effect;
                                       });
        };
        if (number == 1)
        {
            check(has_effect("Rear Guard", "Bless") &&
                      has_effect("Vanguard", "Bless") == front_clear && !has_effect("Orc", "Bless"),
                  "Bless on either rank depends on enemy adjacency at resolution");
            const auto &cue = fight.session->spell_cues().back();
            check(cue.area.empty() && cue.targets.size() == (front_clear ? 3u : 2u) &&
                      std::ranges::all_of(cue.targets,
                                          [&](const auto &target)
                                          {
                                              return target.cell == rules::Cell{1, 2} ||
                                                     target.cell == rules::Cell{2, 2} ||
                                                     (front_clear &&
                                                      target.cell == rules::Cell{3, 3});
                                          }),
                  "Bless animates exactly the allies who actually received it");
        }
        else if (number == 2)
        {
            check(has_effect("Orc", "Curse") && !has_effect("Rear Guard", "Curse"),
                  "Curse reaches the enemy and skips allies");
            const auto &cue = fight.session->spell_cues().back();
            check(cue.area.empty() && cue.targets.size() == 1 &&
                      cue.targets.front().cell == rules::Cell{4, 3},
                  "Curse animates the actual recipient and no other square");
        }
        else
        {
            check(state.obscured == *footprint && state.obscured.size() == 3,
                  "The active cloud covers exactly the open squares in its preview");
        }
    }
}

void write_sleep_recipient_fixtures(const std::filesystem::path &folder)
{
    constexpr rules::Cell aim{4, 3};
    for (const bool susceptible : {true, false})
    {
        auto mage = caster(original::ClassSlot::magic_user, 3, {21});
        mage.initiative_bonus = 15;
        auto strong = creature(60, 8);
        strong.movement = 0;
        auto weak = susceptible ? creature(20, 1) : strong;
        weak.movement = 0;
        auto fight = arrange({{"Mage", rules::Side::party, {1, 3}, mage},
                              {"Goblin", rules::Side::opposition, aim, weak},
                              {"Ogre", rules::Side::opposition, {4, 4}, strong}},
                             181);
        until_turn_of(*fight.session, "Mage");
        std::ofstream out(folder / (susceptible ? "sleep_recipient.save" : "sleep_resisted.save"),
                          std::ios::binary);
        out << fight.session->save();
        check(bool(out), "Write the Sleep animation fixture");
        const auto cast = cast_command(*fight.session, 21);
        check(cast && fight.session->submit(*cast), "Begin Sleep");
        play_until(
            *fight.session,
            [&](const std::string &)
            {
                return order(*fight.session, "end");
            },
            [&]
            {
                return aim_at_cell(*fight.session, aim).has_value();
            });
        check(fight.session->submit(*aim_at_cell(*fight.session, aim)), "Confirm Sleep's area");
        const auto &state = fight.session->snapshot();
        const auto asleep = [&](std::string_view actor)
        {
            return std::ranges::any_of(view_of(state, actor).status_effects,
                                       [](const auto &effect)
                                       {
                                           return effect.name.source == "Asleep";
                                       });
        };
        const auto &cue = fight.session->spell_cues().back();
        check(!asleep("Ogre") && asleep("Goblin") == susceptible && cue.area.empty() &&
                  cue.targets.size() == (susceptible ? 1u : 0u) &&
                  (!susceptible || cue.targets.front().cell == aim),
              "Sleep's effect animation matches its actual recipients: " +
                  std::to_string(cue.targets.size()) + " targets, " +
                  std::to_string(cue.area.size()) + " area squares");
    }
}

void write_planned_cast_fixtures(const std::filesystem::path &folder)
{
    const auto write = [&](std::string_view name, const Fight &fight)
    {
        std::ofstream out(folder / name, std::ios::binary);
        out << fight.session->save();
        check(bool(out), "A planned cast's fixture is written");
    };
    write(
        "planned_fireball.save",
        fight_before_a_fireball(distant_orc, fireball_seed(distant_orc, "{name} casts {spell}.")));
    write("fireball_wall.save",
          fight_before_a_fireball(distant_orc, fireball_seed(distant_orc, "{name} casts {spell}."),
                                  true));
    write("lost_fireball.save",
          fight_before_a_fireball(orc_beside_the_mage,
                                  fireball_seed(orc_beside_the_mage, "{name} loses a spell.")));
    write("planned_cure.save", fight_before_a_cure(cure_seed()));

    auto mage = caster(original::ClassSlot::magic_user, 1, {21});
    mage.initiative_bonus = 15;
    auto goblin = creature(20, 1);
    goblin.movement = 0;
    const auto sleep = arrange({{"Mage", rules::Side::party, {1, 3}, mage},
                                {"Rear Guard", rules::Side::party, {0, 0}, creature(50)},
                                {"Goblin", rules::Side::opposition, {4, 3}, goblin},
                                {"Lookout", rules::Side::opposition, {7, 7}, goblin}},
                               181);
    check(actor_name(*sleep.session) == "Mage", "The mage can cast Sleep from the fixture");
    write("enemy_sleep.save", sleep);
}

// The enemy archer's four outcomes against a member of 10 Hit Points, each
// fight waiting for the archer's turn: every arrow is told of, hit or miss,
// with what the member had left at its contact (#1254).
void write_enemy_bow_fixtures(const std::filesystem::path &folder, original::Combatant archer,
                              const std::vector<por::ItemTemplate> &bow_types)
{
    struct Outcome
    {
        std::string file;
        int thac0, damage, arrows_per_two_rounds;
        std::vector<int> hit_points_left;
        std::string status;
    };

    const std::vector<Outcome> outcomes{{"enemy_bow_miss.save", 40, 4, 4, {10, 10}, "ready"},
                                        {"enemy_bow_stands.save", 0, 4, 4, {6, 2}, "ready"},
                                        {"enemy_bow_downs.save", 0, 15, 2, {-5}, "dying"},
                                        {"enemy_bow_kills.save", 0, 31, 2, {}, "dead"}};
    for (const auto &outcome : outcomes)
    {
        archer.thac0 = outcome.thac0;
        archer.attacks[0] = {2, 1, 1, outcome.damage - 1};
        archer.missile->rate_per_two_rounds = outcome.arrows_per_two_rounds;
        const auto fight =
            arrange({{"Goblin", rules::Side::opposition, {6, 2}, archer},
                     {"Hero", rules::Side::party, {2, 2}, creature(10)},
                     {"Friend", rules::Side::party, {0, 7}, creature(30)}},
                    4, {}, 100, GoldBoxGame::pool_of_radiance, false, false, nullptr, bow_types);
        check(actor_name(*fight.session) == "Goblin", "The enemy archer acts first");
        const auto probe = fight.module->restore(fight.session->save());
        std::vector<rules::ProjectileCue> shots;
        for (int step = 0; step < 10 && shots.empty(); ++step)
        {
            check(probe->submit(order(*probe, "quick")), "The enemy archer acts");
            shots.assign(probe->projectile_cues().begin(), probe->projectile_cues().end());
        }
        const auto hero = view_of(probe->snapshot(), "Hero");
        const auto goblin = view_of(probe->snapshot(), "Goblin");
        check(std::cmp_equal(shots.size(), outcome.arrows_per_two_rounds / 2),
              outcome.file + ": one event for each arrow of the enemy's volley");
        for (std::size_t n = 0; n < shots.size(); ++n)
        {
            const auto &shot = shots[n];
            check(shot.shooter == goblin.id && shot.target == hero.id &&
                      shot.missile == rules::Missile::arrow && shot.from == goblin.cell &&
                      shot.aim == hero.cell && shot.hit == (outcome.thac0 == 0),
                  outcome.file + ": the arrow flies from its archer to the member shot at");
            check(outcome.hit_points_left.empty() ||
                      shot.target_hit_points == outcome.hit_points_left[n],
                  outcome.file + ": the member's Hit Points at each contact");
        }
        check(hero.status == outcome.status || (outcome.status == "ready" && hero.conscious),
              outcome.file + ": the member ends " + outcome.status + ", not " + hero.status);
        std::ofstream fixture(folder / outcome.file, std::ios::binary);
        fixture << fight.session->save();
        check(bool(fixture), "Write the enemy archer's fixture " + outcome.file);
    }
}

void write_view_fixture()
{
    using original::ClassSlot;
    auto fight = arrange(
        {{"Mage", rules::Side::party, {1, 3}, caster(ClassSlot::magic_user, 14, {185, 315})},
         {"Kobold", rules::Side::opposition, {7, 6}, victim(200)}},
        361);
    auto &session = *fight.session;
    until_turn_of(session, "Mage");
    check(session.submit(*cast_command(session, 185)), "Fire Shield is begun");
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return offered(session, "flames").has_value();
        });
    check(offered(session, "flames").has_value(), "Its flames are asked for");
    const auto folder = std::filesystem::path(OPENGOLD_BINARY_DIR) / "original-combat-fixtures";
    std::filesystem::create_directories(folder);
    std::ofstream out(folder / "fire_shield.save", std::ios::binary);
    out << session.save();
    check(bool(out), "The view fixture is written");

    auto fireball =
        arrange({{"Mage", rules::Side::party, {1, 2}, caster(ClassSlot::magic_user, 5, {47})},
                 {"Vanguard", rules::Side::party, {1, 5}, creature(100)},
                 {"Orc", rules::Side::opposition, {6, 2}, creature(100)}},
                16);
    until_turn_of(*fireball.session, "Mage");
    const auto round = fireball.session->snapshot().round;
    check(fireball.session->submit(*cast_command(*fireball.session, 47)), "Fireball is begun");
    play_until(
        *fireball.session,
        [&](const std::string &)
        {
            return order(*fireball.session, "end");
        },
        [&]
        {
            return aim_at_cell(*fireball.session, {6, 2}).has_value();
        });
    check(fireball.session->snapshot().round == round,
          "The fixture resumes Fireball the same round");
    std::ofstream fireball_fixture(folder / "finish_fireball.save", std::ios::binary);
    fireball_fixture << fireball.session->save();
    check(bool(fireball_fixture), "Write the view's pending Fireball fixture");
    write_planned_cast_fixtures(folder);
    write_composite_bow_fixture(folder);
    write_wall_aim_fixtures(folder);
    write_sleep_recipient_fixtures(folder);

    auto moving = arrange({{"Walker", rules::Side::party, {4, 2}, creature(50)},
                           {"Kobold", rules::Side::opposition, {7, 7}, creature(50)}},
                          7);
    until_turn_of(*moving.session, "Walker");
    moving.session->submit(order(*moving.session, "move", {}, rules::Cell{3, 2}));
    std::ofstream move_fixture(folder / "move.save", std::ios::binary);
    move_fixture << moving.session->save();
    check(bool(move_fixture), "The view's mid-move fixture is written");

    for (const bool walker_first : {true, false})
    {
        auto wounded = creature(30);
        wounded.hit_points = 0;
        std::vector<Placed> formation{{"Walker", rules::Side::party, {2, 2}, creature(30)},
                                      {"Downed ally", rules::Side::party, {3, 2}, wounded}};
        if (!walker_first)
        {
            std::reverse(formation.begin(), formation.end());
        }
        formation.push_back({"Sentry", rules::Side::opposition, {7, 7}, creature(30)});
        auto overlap = arrange(formation, 7);
        until_turn_of(*overlap.session, "Walker");
        check(!view_of(overlap.session->snapshot(), "Downed ally").conscious &&
                  offered(*overlap.session, "move", {}, rules::Cell{3, 2}).has_value(),
              "The conscious ally can move onto the downed ally's square");
        std::ofstream fixture(folder / (walker_first ? "downed_high.save" : "downed_low.save"),
                              std::ios::binary);
        fixture << overlap.session->save();
        check(bool(fixture), "Write the shared-square fixture");
    }

    for (const bool lethal : {false, true})
    {
        auto striker = creature(30);
        striker.thac0 = 0;
        striker.initiative_bonus = 20;
        // The dying orc falls to -9 and bleeds out at the end of this round.
        striker.attacks[0] = {2, 1, 1, lethal ? 19 : 18};
        auto follower = creature(30);
        follower.initiative_bonus = 10;
        follower.movement = 12;
        std::vector<Placed> formation{{"Striker", rules::Side::party, {2, 2}, striker},
                                      {"Follower", rules::Side::party, {3, 3}, follower},
                                      {"Orc", rules::Side::opposition, {3, 2}, creature(10)}};
        const auto name = lethal ? "orc_lethal" : "orc_dying";
        for (const bool final_enemy : {true, false})
        {
            if (!final_enemy)
            {
                formation.push_back({"Sentry", rules::Side::opposition, {7, 7}, creature(30)});
            }
            auto fallen = arrange(formation, 4);
            check(actor_name(*fallen.session) == "Striker",
                  "The skull fixture starts before the attack");
            auto restored = fallen.module->restore(fallen.session->save());
            check(restored->submit(order(*restored, "melee", "Orc")), "The fixture's strike lands");
            check(view_of(restored->snapshot(), "Orc").status == (lethal ? "dead" : "dying"),
                  "The fixtures distinguish dying and immediately lethal blows");
            const auto suffix = final_enemy ? "_final.save" : ".save";
            std::ofstream skull(folder / (std::string(name) + suffix), std::ios::binary);
            skull << fallen.session->save();
            check(bool(skull), "Write the original skull effect fixture");
        }
    }

    auto striker = creature(30);
    striker.thac0 = 30;
    striker.initiative_bonus = 20;
    auto misses = arrange({{"Striker", rules::Side::party, {2, 2}, striker},
                           {"Orc", rules::Side::opposition, {3, 2}, creature(30)}},
                          4);
    for (const bool quick : {false, true})
    {
        auto probe = misses.module->restore(misses.session->save());
        check(probe->submit(quick ? order(*probe, "quick_magic") : order(*probe, "melee", "Orc")) &&
                  logged(*probe, "{attacker} misses {name}.", "Striker") &&
                  !logged(*probe, "{attacker} hits {name} for {damage}.", "Striker"),
              "Manual and native Quick resolve a miss for the fixture");
    }
    std::ofstream miss_fixture(folder / "melee_miss.save", std::ios::binary);
    miss_fixture << misses.session->save();
    check(bool(miss_fixture), "Write the melee miss cue fixture");

    auto archer = creature(30);
    archer.thac0 = 0;
    archer.initiative_bonus = 20;
    archer.weapon_type = 44; // Pool of Radiance's short bow.
    archer.missile = original::Missile{
        .range = 7, .rate_per_two_rounds = 4, .loaded = true, .needs_no_ammunition = true};
    std::vector<por::ItemTemplate> bow_types(45);
    bow_types[44].properties =
        por::item_property::fires_arrows | por::item_property::fires_ammunition;
    auto shooting =
        arrange({{"Archer", rules::Side::party, {2, 2}, archer},
                 {"Orc", rules::Side::opposition, {6, 2}, creature(30)}},
                4, {}, 100, GoldBoxGame::pool_of_radiance, false, false, nullptr, bow_types);
    for (const bool expect_hit : {true, false})
    {
        archer.thac0 = expect_hit ? 0 : 40;
        auto battle =
            arrange({{"Archer", rules::Side::party, {2, 2}, archer},
                     {"Orc", rules::Side::opposition, {6, 2}, creature(30)}},
                    4, {}, 100, GoldBoxGame::pool_of_radiance, false, false, nullptr, bow_types);
        for (const std::string_view verb : {"quick", "quick_magic"})
        {
            auto probe = battle.module->restore(battle.session->save());
            check(probe->submit(order(*probe, verb)), "A Quick archer acts");
            const auto shots = probe->projectile_cues();
            check(!shots.empty() && shots.front().hit == expect_hit &&
                      shots.front().missile == rules::Missile::arrow &&
                      shots.front().from == rules::Cell{2, 2} &&
                      shots.front().aim == rules::Cell{6, 2},
                  "Quick reports each real launch, including arrows that miss");
            auto checkpoint = probe->save();
            check(battle.module->restore(checkpoint)->projectile_cues().empty(),
                  "Projectile events are transient and only play once");
        }
    }
    for (const bool lethal : {false, true})
    {
        auto test_archer = archer;
        test_archer.thac0 = lethal ? 0 : 40;
        test_archer.attacks[0] = {2, 1, 1, 30};
        test_archer.missile->rate_per_two_rounds = 2;
        auto impact =
            arrange({{"Archer", rules::Side::party, {2, 2}, test_archer},
                     {"Orc", rules::Side::opposition, {6, 2}, creature(10)}},
                    4, {}, 100, GoldBoxGame::pool_of_radiance, false, false, nullptr, bow_types);
        auto probe = impact.module->restore(impact.session->save());
        check(probe->submit(order(*probe, "ranged", "Orc")) &&
                  view_of(probe->snapshot(), "Orc").dead == lethal &&
                  !probe->projectile_cues().empty() &&
                  probe->projectile_cues().front().hit == lethal,
              "The impact fixture gives a predictable lethal bow shot or miss");
        std::ofstream fixture(folder / (lethal ? "bow_lethal.save" : "bow_miss.save"),
                              std::ios::binary);
        fixture << impact.session->save();
        check(bool(fixture), "Write the bow impact fixture");
    }
    std::ofstream shot(folder / "bow_shot.save", std::ios::binary);
    shot << shooting.session->save();
    check(bool(shot), "Write the original bow shot fixture");
    for (const auto &[name, item_type, lethal, miss] :
         {std::tuple{"dart_hit", 9, true, false}, std::tuple{"dart_miss", 9, false, true},
          std::tuple{"axe_hit", 2, false, false}})
    {
        auto thrower = creature(30);
        thrower.initiative_bonus = 20;
        thrower.thac0 = miss ? 40 : 0;
        thrower.weapon_type = item_type;
        thrower.attacks[0] = {2, 1, 1, lethal ? 30 : 0};
        thrower.missile = original::Missile{
            .range = 6, .thrown = true, .throwable = true, .loaded = true, .quantity = 1};
        const std::vector<rules::Cell> back_wall =
            miss ? std::vector<rules::Cell>{{7, 2}} : std::vector<rules::Cell>{};
        auto battle = arrange({{"Thrower", rules::Side::party, {2, 2}, thrower},
                               {"Orc", rules::Side::opposition, {5, 2}, creature(10)}},
                              4, back_wall);
        auto replay = battle.module->restore(battle.session->save());
        check(replay->submit(order(*replay, "throw", "Orc")), "The throw fixture accepts a throw");
        const auto flights = replay->projectile_cues();
        check(flights.size() == 1 && flights.front().hit == !miss &&
                  flights.front().target_dead == lethal &&
                  flights.front().missile ==
                      (item_type == 9 ? rules::Missile::dart : rules::Missile::axe),
              "A throw reports its own projectile and resolved contact");
        std::ofstream thrown(folder / (std::string(name) + ".save"), std::ios::binary);
        thrown << battle.session->save();
        check(bool(thrown), "Write the throw fixture");
    }
    write_enemy_bow_fixtures(folder, archer, bow_types);
}

} // namespace

void run_gear_tests()
{
    gateway_rows_change();
    strength_spells_strengthen();
    out_of_doors();
    ua_entangle_uses_the_combat_field();
    a_quarrel_banishes_the_rakshasa();
    a_quarrel_of_slaying_slays_its_quarry();
    a_blessed_bolt_slays_the_rakshasa();
    readied_items_give_their_effects();
    strength_items_give_their_strength();
    pool_gauntlets_give_strength_18_00();
    later_games_effects_take_their_own_numbers();
    gateway_effects_play_their_own();
    gateway_effects_keep_pool_numbers();
    gateway_options_for_ghouls_and_the_stone_golem();
    gateway_elven_sword_bites_the_undead();
    treasures_effects_play_their_own();
    treasures_crystal_battle_yields_one_crystal();
    a_stone_guardian_turns_thrown_weapons();
    yetis_frighten_when_they_surprise();
    a_stone_golem_slows_and_turns_weapons_aside();
    difficulty_changes_the_monsters();
    heights_decide_sight();
    the_party_facing_and_movement();
    spiritual_hammer_gives_its_hammer();
    a_giant_bane_weapon_bites_giants();
    a_blast_waits();
    write_view_fixture();
    quick_magic_user_readies_darts_when_melee_is_unreachable();
    quick_ranks_original_weapons_by_accuracy();
    quick_dwarf_reaches_the_kobold_after_switching_weapons();
}

} // namespace combat_tests
