// Original rules combat, Curse's spells, monsters, clouds, wards and items.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

// Curse's effects by the fight's numbers: those that work as Pool of
// Radiance's of the same number keep it, fumbling is helplessness, and the
// rest move 200 up, so a dracolich's paralyzing touch (122) is not Pool of
// Radiance's mummy fire.
void curse_effects_take_their_own_numbers()
{
    const auto curse = opengold::GoldBoxGame::curse_of_the_azure_bonds;
    const auto pool = opengold::GoldBoxGame::pool_of_radiance;
    check(original::canonical_effect(122, curse) == 322 &&
              original::canonical_effect(122, pool) == 122 &&
              original::canonical_effect(64, curse) == 64 &&
              original::canonical_effect(27, curse) == 31 &&
              original::canonical_effect(105, curse) == 305,
          "Curse's effects keep Pool of Radiance's numbers only where they work alike");
}

// Curse's defenses (ovr013): a creature that resists normal weapons takes
// nothing from a plain blow (260); protection from magic stops a spell's
// damage (329); a shambling mound grows on lightning instead (284).
void curse_defenses_hold()
{
    using original::ClassSlot;
    auto hard = victim(500);
    hard.effects.push_back({260, 0, 0, false});
    auto blows = attack_until(creature(20), hard,
                              [](const rules::CombatSession &session)
                              {
                                  return logged(session, "{attacker} hits {name} for {damage}.",
                                                "Monster") > 0 ||
                                         session.snapshot().round > 6;
                              });
    check(view_of(blows.session->snapshot(), "Victim").hit_points == 500,
          "A plain weapon does nothing to one that resists normal weapons");

    auto warded = victim(100);
    warded.effects.push_back({329, 0, 0, false});
    auto mound = victim(100);
    mound.effects.push_back({284, 0, 0, false});
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 5, {51})},
                 {"Warded", rules::Side::opposition, {2, 3}, warded},
                 {"Mound", rules::Side::opposition, {5, 3}, mound}},
                151);
    auto &session = *fight.session;
    cast_now(session, "Mage", 51,
             [&]
             {
                 return aim_at_cell(session, {2, 3});
             });
    const auto state = session.snapshot();
    check(view_of(state, "Warded").hit_points == 100,
          "Protection from magic stops the bolt's damage");
    check(view_of(state, "Mound").hit_points > 100,
          "The shambling mound grows on the bolt past its maximum");
}

// Curse's touches and holds (ovr013, ovr014): a dracolich's touch
// paralyzes; a shambling mound whose two blows both hit engulfs its victim,
// which suffocates within 2d4 of its turns.
void curse_touches_and_engulfs()
{
    auto dracolich = creature(50);
    dracolich.effects.push_back({322, 0, 0, false});
    auto held = attack_until(dracolich, victim(500),
                             [](const rules::CombatSession &session)
                             {
                                 return view_of(session.snapshot(), "Victim").status == "helpless";
                             });
    check(view_of(held.session->snapshot(), "Victim").status == "helpless",
          "A dracolich's touch paralyzes");

    auto mound = creature(50);
    mound.attacks[0] = {4, 1, 2, 0};
    mound.effects.push_back({257, 0, 0, false});
    auto engulfed = attack_until(mound, victim(500),
                                 [](const rules::CombatSession &session)
                                 {
                                     return logged(session, "{name} suffocates.") > 0;
                                 });
    check(logged(*engulfed.session, "{attacker} engulfs {name}.", "Monster") > 0 &&
              logged(*engulfed.session, "{name} suffocates.") > 0 &&
              view_of(engulfed.session->snapshot(), "Victim").dead,
          "Engulfed, the victim suffocates");
}

void native_death_and_animal_target_flags()
{
    using enum GoldBoxGame;
    using original::ClassSlot;
    const auto native_traits = [](GoldBoxGame game, unsigned type, unsigned immunity)
    {
        auto record = kobold_record();
        record.game = game;
        record.creature_type_flags = static_cast<std::uint8_t>(type);
        record.target_flags = static_cast<std::uint8_t>(immunity);
        return original::combatant_from_record(record).traits;
    };
    for (auto game : {pools_of_darkness, treasures_of_the_savage_frontier, death_knights_of_krynn,
                      dark_queen_of_krynn, unlimited_adventures})
    {
        const int slay = original::canonical_spell(76, game);
        for (bool immune : {false, true})
        {
            for (bool saves : {false, true})
            {
                auto subject = victim(100);
                subject.traits = native_traits(game, 0, immune ? 8 : 0);
                if (saves)
                {
                    subject.saving_throws.fill(-20);
                }
                auto fight = arrange(
                    {{"Priest", rules::Side::party, {1, 3}, caster(ClassSlot::cleric, 12, {slay})},
                     {"Target", rules::Side::opposition, {2, 3}, subject},
                     {"Witness", rules::Side::opposition, {7, 7}, victim(100)}},
                    143, {}, 100, game);
                cast_now(*fight.session, "Priest", slay,
                         [&]
                         {
                             return aim_at(*fight.session, "Target");
                         });
                const auto state = fight.session->snapshot();
                const auto &target = view_of(state, "Target");
                check((immune || saves)
                          ? !target.dead && target.hit_points >= 83 && target.hit_points <= 97
                          : target.dead,
                      "Slay Living uses the target's separate native immunity byte and save in " +
                          std::to_string(static_cast<int>(game)));
            }
        }
        auto immune = victim(100);
        immune.traits = native_traits(game, 0, 8);
        const int death =
            original::canonical_spell(game == death_knights_of_krynn ? 56 : 110, game);
        auto fight = arrange({{"Mage",
                               rules::Side::party,
                               {1, 3},
                               caster(ClassSlot::magic_user, 12, {death, death})},
                              {"Immune", rules::Side::opposition, {4, 3}, immune},
                              {"Living", rules::Side::opposition, {4, 4}, victim(100)}},
                             273, {}, 100, game);
        cast_now(*fight.session, "Mage", death,
                 [&]
                 {
                     return aim_at_cell(*fight.session, {4, 3});
                 });
        if (game == death_knights_of_krynn)
        {
            cast_now(*fight.session, "Mage", death,
                     [&]
                     {
                         return aim_at(*fight.session, "Living");
                     });
        }
        const auto state = fight.session->snapshot();
        check(!view_of(state, "Immune").dead && view_of(state, "Living").dead,
              "Death Spell passes over the immune creature in " +
                  std::to_string(static_cast<int>(game)));
        if (game == unlimited_adventures || game == dark_queen_of_krynn)
        {
            for (int number : {10, 296, 320})
            {
                for (const auto &[type, immunity, large, race] : {std::tuple{2, 0, false, 0},
                                                                  {0, 2, true, 0},
                                                                  {2, 2, true, 0},
                                                                  {0, 0, false, 0},
                                                                  {0, 2, false, 7}})
                {
                    auto subject = victim(100);
                    subject.race = race;
                    subject.large = large;
                    subject.creature_type = type == 2 ? 19 : 0;
                    subject.traits = native_traits(game, type, immunity);
                    const auto slot = number == 296 ? ClassSlot::ranger : ClassSlot::magic_user;
                    auto charm =
                        arrange({{"Caster", rules::Side::party, {1, 3}, caster(slot, 17, {number})},
                                 {"Target", rules::Side::opposition, {3, 3}, subject},
                                 {"Witness", rules::Side::opposition, {7, 7}, victim(100)}},
                                273, {}, 100, game);
                    cast_now(*charm.session, "Caster", number,
                             [&]
                             {
                                 return number == 320 ? aim_at_cell(*charm.session, {3, 3})
                                                      : aim_at(*charm.session, "Target");
                             });
                    if (const auto done = offered(*charm.session, "aim_done"))
                    {
                        charm.session->submit(*done);
                    }
                    const auto result = charm.session->snapshot();
                    const bool expected =
                        number == 320 ? immunity == 2
                                      : (race != 0 || type == 2) && (number != 10 || !large);
                    check((view_of(result, "Target").side == rules::Side::party) == expected,
                          "Charm number " + std::to_string(number) + " in game " +
                              std::to_string(static_cast<int>(game)) + " resolves type " +
                              std::to_string(type) + " immunity " + std::to_string(immunity) +
                              " large " + std::to_string(large) + " race " + std::to_string(race));
                }
            }
        }
        if (game == death_knights_of_krynn)
        {
            continue;
        }
        const int hold = original::canonical_spell(108, game);
        for (const auto &[type, immunity] :
             {std::pair{0, 2}, std::pair{0x40, 2}, std::pair{0x40, 0}})
        {
            auto subject = victim(100);
            subject.traits = native_traits(game, type, immunity);
            auto hold_fight = arrange(
                {{"Ranger", rules::Side::party, {1, 3}, caster(ClassSlot::ranger, 17, {hold})},
                 {"Target", rules::Side::opposition, {2, 3}, subject}},
                143, {}, 100, game);
            cast_now(*hold_fight.session, "Ranger", hold,
                     [&]
                     {
                         return aim_at(*hold_fight.session, "Target");
                     });
            if (const auto done = offered(*hold_fight.session, "aim_done"))
            {
                hold_fight.session->submit(*done);
            }
            const auto held = hold_fight.session->snapshot();
            const auto target =
                *original::Combatant::decode(view_of(held, "Target").persistent.resources);
            const bool expected =
                type == 0x40 && (game != treasures_of_the_savage_frontier || immunity == 2);
            const auto effect = original::spell(hold, game)->effect;
            check((std::ranges::find(target.effects, effect, &original::Effect::code) !=
                   target.effects.end()) == expected,
                  "Hold Animal tests type bit 40h and the native secondary mask in " +
                      std::to_string(static_cast<int>(game)));
        }
    }
}

// Curse's spells: Cone of Cold takes those on its path to half the caster's
// level, two wide (ovr023, SpellConeOfCold); Cause Critical Wounds is 3d8+3;
// Slay Living kills on a failed save and wounds on a saved one.
void curse_spells_strike()
{
    using original::ClassSlot;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {192})},
                 {"First", rules::Side::opposition, {2, 3}, victim(100)},
                 {"Second", rules::Side::opposition, {4, 3}, victim(100)},
                 {"Beyond", rules::Side::opposition, {7, 3}, victim(100)},
                 {"Aside", rules::Side::opposition, {3, 6}, victim(100)}},
                141);
    auto &session = *fight.session;
    cast_now(session, "Mage", 192,
             [&]
             {
                 return aim_at_cell(session, {2, 3});
             });
    const auto state = session.snapshot();
    const int first = 100 - view_of(state, "First").hit_points;
    const int second = 100 - view_of(state, "Second").hit_points;
    check(first >= 9 && first <= 45 && second >= 9 && second <= 45,
          "Cone of Cold: 9 and 9d4 to each on its path, or half on a save");
    check(view_of(state, "Beyond").hit_points == 100 && view_of(state, "Aside").hit_points == 100,
          "Those past its reach or off its path are spared");

    auto touch =
        arrange({{"Priest", rules::Side::party, {0, 3}, caster(ClassSlot::cleric, 9, {172, 176})},
                 {"Orc", rules::Side::opposition, {1, 3}, victim(100)}},
                143);
    cast_now(*touch.session, "Priest", 172,
             [&]
             {
                 return aim_at(*touch.session, "Orc");
             });
    const int wound = 100 - view_of(touch.session->snapshot(), "Orc").hit_points;
    check(wound == 0 || (wound >= 6 && wound <= 27),
          "Cause Critical Wounds touches for 3d8+3, or misses");
}

// Stinking Cloud: one in it fails its save and is helpless with nausea; the
// cloud clears after the caster's level in rounds (magic.pas, effhndlr.pas 40).
void a_cloud_sickens()
{
    using original::ClassSlot;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 2, {34})},
                 {"Kobold", rules::Side::opposition, {3, 3}, victim(20)}},
                131);
    auto &session = *fight.session;
    cast_now(session, "Mage", 34,
             [&]
             {
                 return aim_at_cell(session, {3, 3});
             });
    check(view_of(session.snapshot(), "Kobold").status == "helpless", "The kobold gags, helpless");
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return logged(session, "The air clears a little.") > 0 || session.snapshot().round > 6;
        });
    check(logged(session, "The air clears a little.") == 1 && session.snapshot().round <= 4,
          "The cloud clears after 2 rounds");
}

// Curse's Cloudkill (SpellCloudkill, ConsiderTerrainEffects): a cloud on the
// aim and the squares around it whose poison kills any of level 4 or less
// at once, one of level 5 or 6 that fails to save, never one above; it
// clears after the caster's level in rounds, and a checkpoint keeps it.
void cloudkill_poisons()
{
    using original::ClassSlot;
    auto strong = victim(50);
    strong.level = 7;
    auto fight =
        arrange({{"Mage", rules::Side::party, {1, 3}, caster(ClassSlot::magic_user, 9, {191})},
                 {"Kobold", rules::Side::opposition, {2, 3}, victim(20)},
                 {"Orc", rules::Side::opposition, {3, 4}, victim(20)},
                 {"Ogre", rules::Side::opposition, {3, 3}, strong},
                 {"Outside", rules::Side::opposition, {5, 3}, victim(20)}},
                317, {}, 100, GoldBoxGame::curse_of_the_azure_bonds);
    auto &session = *fight.session;
    cast_now(session, "Mage", 191,
             [&]
             {
                 return aim_at_cell(session, {3, 3});
             });
    const auto state = session.snapshot();
    check(view_of(state, "Kobold").dead && view_of(state, "Orc").dead &&
              !view_of(state, "Ogre").dead && !view_of(state, "Outside").dead,
          "Cloudkill kills the weak within it, not the strong nor those outside");
    const auto saved = session.save();
    check(fight.module->restore(saved)->save() == saved, "A checkpoint keeps the cloud");
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return logged(session, "The air clears a little.") > 0 || session.snapshot().round > 12;
        });
    check(logged(session, "The air clears a little.") == 1, "The cloud clears");
}

// Secret's AI balks at a step into a cloudkill when its movement is below 7
// (combatai.pas, AiCanStep, in its reconstruction): the slow monster goes
// round the cloud or waits, never into it, while it lasts.
void secret_ai_shuns_clouds()
{
    using original::ClassSlot;
    auto slow = victim(500);
    slow.level = 7;
    slow.movement = 6;
    auto fight =
        arrange({{"Mage", rules::Side::party, {1, 3}, caster(ClassSlot::magic_user, 9, {191})},
                 {"Slow", rules::Side::opposition, {5, 3}, slow}},
                331, {}, 100, GoldBoxGame::secret_of_the_silver_blades);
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
            return order(session, actor == "Slow" ? "quick" : "guard");
        },
        [&]
        {
            const auto cell = view_of(session.snapshot(), "Slow").cell;
            entered = entered || (cell.x >= 2 && cell.x <= 4 && cell.y >= 2 && cell.y <= 4);
            return logged(session, "The air clears a little.") > 0 || session.snapshot().round > 8;
        });
    check(!entered, "A monster slower than 7 never steps into the cloudkill");
}

// Darkness's Fire Shield returns twice an adjacent weapon's damage as
// magic (effhndlr.pas, EffZapAttacker), including the minions' innate shield.
void darkness_fire_shield_retaliates()
{
    constexpr auto game = GoldBoxGame::pools_of_darkness;
    constexpr int shield = 343;
    auto blade = creature(200);
    blade.thac0 = -100;
    blade.attacks[0] = {2, 1, 1, 4};
    auto guarded = victim(200);
    guarded.effects = {{shield, 0, 0, false}};
    const auto hit = [](const rules::CombatSession &session)
    {
        return logged(session, "{attacker} hits {name} for {damage}.", "Monster") > 0;
    };
    auto melee = attack_until(blade, guarded, hit, 47, game);
    const auto struck = view_of(melee.session->snapshot(), "Victim");
    const auto striker = view_of(melee.session->snapshot(), "Monster");
    check(struck.hit_points < 200 && 200 - striker.hit_points == 2 * (200 - struck.hit_points),
          "A shield returns twice the adjacent weapon damage");

    auto fragile = blade;
    fragile.hit_points = fragile.max_hit_points = 10;
    auto lethal = attack_until(fragile, guarded, hit, 47, game);
    check(view_of(lethal.session->snapshot(), "Monster").hit_points == 0 &&
              view_of(lethal.session->snapshot(), "Victim").hit_points < 200,
          "A lethal retaliation still lets the triggering blow land");

    // Native MakeAttack clears an attacker's remaining blows when its own
    // Fire Shield retaliation kills it, including the later attack form.
    auto native_fragile = fragile;
    native_fragile.attacks[0] = {8, 1, 1, 4};
    native_fragile.attacks[1] = {4, 1, 1, 10};
    auto native_lethal =
        attack_until(native_fragile, guarded, hit, 47, GoldBoxGame::dark_queen_of_krynn);
    check(view_of(native_lethal.session->snapshot(), "Monster").hit_points == 0 &&
              logged(*native_lethal.session, "{attacker} hits {name} for {damage}.", "Monster") ==
                  1,
          "Native lethal retaliation ends the attacker's remaining blows after its triggering hit");

    guarded.effects.push_back({460, 0, 0, false});
    auto turned = attack_until(blade, guarded, hit, 47, game);
    check(view_of(turned.session->snapshot(), "Victim").hit_points == 200 &&
              view_of(turned.session->snapshot(), "Monster").hit_points == 200,
          "A weapon turned aside causes no retaliation");

    guarded.effects = {{shield, 0, 0, false}};
    auto bow = archer(20);
    bow.thac0 = -100;
    auto afar = arrange({{"Archer", rules::Side::party, {1, 3}, bow},
                         {"Shield", rules::Side::opposition, {4, 3}, guarded}},
                        47, {}, 100, game);
    play_until(
        *afar.session,
        [&](const std::string &actor)
        {
            return actor == "Archer" ? order(*afar.session, "ranged", "Shield")
                                     : order(*afar.session, "end");
        },
        [&]
        {
            return view_of(afar.session->snapshot(), "Shield").hit_points < 200;
        });
    check(view_of(afar.session->snapshot(), "Archer").hit_points == 50,
          "The shield does not return a distant arrow's damage");

    auto cast = arrange(
        {{"Mage", rules::Side::party, {0, 3}, caster(original::ClassSlot::magic_user, 9, {185})},
         {"Kobold", rules::Side::opposition, {7, 7}, victim(20)}},
        319, {}, 100, game);
    cast_now(*cast.session, "Mage", 185,
             [&]
             {
                 return offered(*cast.session, "flames");
             });
    const auto protected_mage = left_by_fight(*cast.session, "Mage");
    const auto has = [&](int code)
    {
        return std::ranges::any_of(protected_mage.effects,
                                   [code](const original::Effect &effect)
                                   {
                                       return effect.code == code;
                                   });
    };
    check(has(shield) && !has(335),
          "The cast shield grants retaliation rather than electricity immunity");
}

// Fire Shield's caster chooses its flames as it goes off: hot doubles fire,
// cold doubles cold (Curse's SpellFireShield).
void fire_shield_flames_are_chosen()
{
    using original::ClassSlot;
    // The choices' items, as the session offers them.
    enum class Flames : unsigned
    {
        hot = 1,
        cold = 2
    };
    const auto shield_of = [](Flames flames)
    {
        auto fight =
            arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {185})},
                     {"Kobold", rules::Side::opposition, {7, 7}, victim(20)}},
                    319, {}, 100, GoldBoxGame::curse_of_the_azure_bonds);
        auto &session = *fight.session;
        cast_now(session, "Mage", 185,
                 [&]
                 {
                     const auto legal = session.legal_commands();
                     const auto chosen = std::find_if(
                         legal.begin(), legal.end(),
                         [flames](const rules::Command &c)
                         {
                             return c.verb == "flames" && c.item == static_cast<unsigned>(flames);
                         });
                     return chosen == legal.end() ? std::nullopt
                                                  : std::optional<rules::Command>{*chosen};
                 });
        const auto mage = left_by_fight(session, "Mage");
        return std::ranges::any_of(mage.effects,
                                   [](const original::Effect &e)
                                   {
                                       return e.code == 250;
                                   })
                   ? Flames::hot
                   : Flames::cold;
    };
    check(shield_of(Flames::hot) == Flames::hot && shield_of(Flames::cold) == Flames::cold,
          "The caster's choice of flames is the shield it gets");

    auto cursed = creature(30);
    cursed.effects = {{36, 0, 1, false}};
    auto lift =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {189})},
                 {"Cursed", rules::Side::party, {1, 3}, cursed},
                 {"Kobold", rules::Side::opposition, {7, 7}, victim(20)}},
                321, {}, 100, GoldBoxGame::curse_of_the_azure_bonds);
    cast_now(*lift.session, "Mage", 189,
             [&]
             {
                 return aim_at(*lift.session, "Cursed");
             });
    check(logged(*lift.session, "{name} is un-cursed.") == 1,
          "A magic-user's Remove Curse lifts a curse in a fight");
}

// Curse's Fire Shield strikes back at an adjacent attacker with twice its
// blow's damage, as magic (its effect 143, effhndlr.pas, EffZapAttacker),
// and does not make its caster proof against lightning (magic.pas,
// SpellFireShield). An attacker it kills strikes no more.
void curse_fire_shield_strikes_back()
{
    constexpr auto game = GoldBoxGame::curse_of_the_azure_bonds;
    constexpr int shield = 343, lightning_proof = 335;
    auto blade = creature(200);
    blade.thac0 = -100;
    blade.attacks[0] = {2, 1, 1, 4};
    auto guarded = victim(200);
    guarded.effects = {{shield, 0, 0, false}};
    const auto hit = [](const rules::CombatSession &session)
    {
        return logged(session, "{attacker} hits {name} for {damage}.", "Monster") > 0;
    };
    auto melee = attack_until(blade, guarded, hit, 47, game);
    const auto struck = view_of(melee.session->snapshot(), "Victim");
    const auto striker = view_of(melee.session->snapshot(), "Monster");
    check(struck.hit_points == 195 && striker.hit_points == 190 &&
              logged(*melee.session, "{name}'s Fire Shield strikes {attacker}.") == 1,
          "Curse's Fire Shield returns twice the adjacent blow's damage");

    auto fragile = blade;
    fragile.hit_points = fragile.max_hit_points = 10;
    fragile.attacks[0] = {8, 1, 1, 4};
    fragile.attacks[1] = {4, 1, 1, 10};
    auto lethal = attack_until(fragile, guarded, hit, 47, game);
    check(view_of(lethal.session->snapshot(), "Monster").hit_points == 0 &&
              logged(*lethal.session, "{attacker} hits {name} for {damage}.", "Monster") == 1,
          "An attacker the shield kills strikes no more, with neither attack form");

    auto cast = arrange(
        {{"Mage", rules::Side::party, {0, 3}, caster(original::ClassSlot::magic_user, 9, {185})},
         {"Kobold", rules::Side::opposition, {7, 7}, victim(20)}},
        319, {}, 100, game);
    cast_now(*cast.session, "Mage", 185,
             [&]
             {
                 return offered(*cast.session, "flames");
             });
    const auto mage = left_by_fight(*cast.session, "Mage");
    const auto has = [&mage](int code)
    {
        return std::ranges::any_of(mage.effects,
                                   [code](const original::Effect &effect)
                                   {
                                       return effect.code == code;
                                   });
    };
    check(has(shield) && !has(lightning_proof),
          "Curse's cast shield strikes back and leaves its caster open to lightning");
}

// Curse's weapons by the defender's creature type (effhndlr.pas): a flame
// tongue 1 to 3 better at hitting and harming a regenerating (10), cold or
// avian (9, 12) or undead (4) creature, its blow fire, so a troll it fells
// stays down (EffFlameTongue, EffTrollBurn); a dragon slayer's blow at a
// dragon (3) three times a d12 and 4, and 2 better at hitting
// (EffDragonSlayer); a bane weapon 3 better against type 8 (EffBaneWeapon).
void curse_weapons_know_their_foes()
{
    constexpr auto game = GoldBoxGame::curse_of_the_azure_bonds;
    constexpr int flame_tongue = 6, dragon_slayer = 275, bane = 276, troll_burn = 100,
                  troll_return = 102;
    const auto first_swing = [](const rules::CombatSession &session)
    {
        return logged(session, "{attacker} hits {name} for {damage}.", "Monster") +
                   logged(session, "{attacker} misses {name}.", "Monster") >
               0;
    };
    // One blow of 1d1+4 from a wielder that never misses, or that hits on
    // the dice alone with a THAC0 of 20, and the victim it leaves.
    const auto blow = [&](int power, int type, int thac0 = -100, std::uint64_t seed = 47,
                          int hit_points = 2000, std::vector<original::Effect> effects = {})
    {
        auto wielder = creature(200);
        wielder.thac0 = thac0;
        wielder.strength = wielder.natural_strength = 10;
        wielder.attacks[0] = {2, 1, 1, 4};
        if (power != 0)
        {
            wielder.effects = {{power, 0, 255, true}};
        }
        auto target = victim(hit_points);
        target.creature_type = type;
        target.armor_class = 10;
        target.effects = std::move(effects);
        auto fight = attack_until(wielder, target, first_swing, seed, game);
        return std::pair{2000 - view_of(fight.session->snapshot(), "Victim").hit_points,
                         left_by_fight(*fight.session, "Victim")};
    };
    check(blow(flame_tongue, 4).first == 8 && blow(flame_tongue, 9).first == 7 &&
              blow(flame_tongue, 10).first == 6 && blow(flame_tongue, 0).first == 5,
          "A flame tongue harms the undead, the cold and the regenerating more");
    check(blow(bane, 8).first == 8 && blow(bane, 4).first == 5,
          "A bane weapon harms creature type 8 by 3 more");
    const int slain = blow(dragon_slayer, 3).first;
    check(slain >= 7 && slain <= 40 && (slain - 4) % 3 == 0 && blow(dragon_slayer, 4).first == 5,
          "A dragon slayer's blow at a dragon is three times a d12 and 4");
    bool better_aim = false;
    for (std::uint64_t seed = 1; seed <= 64 && !better_aim; ++seed)
    {
        better_aim = blow(0, 4, 20, seed).first == 0 && blow(flame_tongue, 4, 20, seed).first > 0;
    }
    check(better_aim, "A flame tongue also hits the undead more often");

    const auto troll = std::vector<original::Effect>{{troll_burn, 0, 255, false}};
    const auto returns = [&](int power)
    {
        const auto felled = blow(power, 0, -100, 47, 3, troll).second;
        return std::ranges::any_of(felled.effects,
                                   [](const original::Effect &effect)
                                   {
                                       return effect.code == troll_return;
                                   });
    };
    check(returns(0) && !returns(flame_tongue),
          "A troll felled by a flame tongue's fire does not come back");
}

// Curse's Sword of Berserking (its effect 77): at each of its turns its
// bearer turns on the creature nearest it, of either side, joining the side
// against it, and the computer plays it (effhndlr.pas, EffBerserk).
void a_berserker_turns_on_the_nearest()
{
    constexpr auto game = GoldBoxGame::curse_of_the_azure_bonds;
    constexpr int berserk = 277;
    auto bearer = creature(50);
    bearer.effects = {{berserk, 0, 255, true}};
    auto near_friend = arrange({{"Bearer", rules::Side::party, {1, 3}, bearer},
                                {"Friend", rules::Side::party, {2, 3}, creature(50)},
                                {"Kobold", rules::Side::opposition, {7, 7}, creature(20, 0)}},
                               71, {}, 100, game);
    until_turn_of(*near_friend.session, "Bearer");
    check(logged(*near_friend.session, "{name} goes berserk.") == 1 &&
              view_of(near_friend.session->snapshot(), "Bearer").side == rules::Side::opposition,
          "A berserker turns on the friend beside it");

    auto near_foe = arrange({{"Bearer", rules::Side::party, {1, 3}, bearer},
                             {"Friend", rules::Side::party, {7, 7}, creature(50)},
                             {"Kobold", rules::Side::opposition, {2, 3}, creature(20, 0)}},
                            71, {}, 100, game);
    until_turn_of(*near_foe.session, "Bearer");
    const auto commands = near_foe.session->legal_commands();
    check(view_of(near_foe.session->snapshot(), "Bearer").side == rules::Side::party &&
              view_of(near_foe.session->snapshot(), "Bearer").computer_plays &&
              commands.size() == 1 && commands.front().verb == "quick",
          "A berserker beside a foe fights it under the computer's control");
}

// A Curse magic-user's readied Ring of Wizardry doubles its first- to
// third-level slots, which its rest offers it and its fights cast; put away,
// its fights cast only its own slots' worth (classcal.pas, RecalcSpellSlots;
// viewchar.pas, ToggleItemEffect). Its sheet and its fights take the
// Strength its girdle gives (fxengine.pas, RecalcAbility).
void curse_rings_and_girdles_change_the_sheet()
{
    constexpr auto game = GoldBoxGame::curse_of_the_azure_bonds;
    const std::shared_ptr<const rules::CharacterRules> creation =
        original::character_rules(original::default_aging, game);
    CharacterCreator creator(creation, 92);
    creator.select(rules::CreationField::race, "human");
    creator.select(rules::CreationField::character_class, "magic_user");
    creator.name("Ringed mage");
    test::walk_original_creation(creator);
    const auto character = creator.create_character();
    original::Content content;
    content.game = game;
    content.item_types.resize(1);
    content.item_types[0].worn_location = 9;
    const auto module = original::rules_module(content);
    // The item keys hold the records' bytes: the effect byte at 61, the
    // special byte at 62.
    por::ItemRecord ring, girdle;
    ring.raw[62] = 0x81;
    girdle.raw[61] = 6;
    girdle.raw[62] = 0x85;
    const std::vector<std::string> ringed{por::original_item_key(ring)},
        girdled{por::original_item_key(girdle)};
    const auto &sheet = character.sheet();
    const int own = sheet.original->magic_user_slots[0];
    const auto worn = module->sheet_as_worn(sheet, ringed);
    check(own > 0 && worn.original->magic_user_slots[0] == 2 * own &&
              worn.original->magic_user_slots[3] == sheet.original->magic_user_slots[3],
          "The ring doubles the first-level slots on the sheet");
    const auto girded = module->sheet_as_worn(sheet, girdled);
    check(girded.scores[rules::Ability::strength] == 24 &&
              module->sheet_as_worn(sheet, {}).scores == sheet.scores,
          "The girdle's Strength 24 shows on the sheet, and nothing readied changes nothing");

    // Every copy of the first spell the rest offers, as it offers them.
    const auto copies = [&](const rules::CharacterSheet &offering)
    {
        const auto offered =
            module->spell_choice_options(offering, rules::SpellChoiceContext::long_rest);
        std::vector<std::string> ids;
        for (const auto &option : offered.preparation)
        {
            if (option.id.substr(0, option.id.find('#')) == offered.preparation.front().id)
            {
                ids.push_back(option.id);
            }
        }
        return ids;
    };
    const auto chosen = copies(worn);
    const auto bare = copies(sheet).size();
    auto memorizing = sheet;
    module->apply_spell_choices(memorizing, {{}, chosen}, rules::SpellChoiceContext::long_rest,
                                rules::ChoiceCompleteness::complete);
    check(bare > 0 && chosen.size() == 2 * bare && memorizing.prepared_spells == chosen,
          "With the ring the rest memorizes twice the spells");
    const auto cast_in_a_fight = [&](const std::vector<std::string> &gear)
    {
        const auto numbers =
            original::Combatant::decode(module->character_profile(memorizing, gear).data);
        check(numbers.has_value(), "The fight fields the mage");
        return numbers->spells.size();
    };
    check(cast_in_a_fight(ringed) == chosen.size() && cast_in_a_fight({}) == bare,
          "A fight casts the ring's spells only while it is readied");

    // Taken off, the ring forgets the spells past the slots it leaves, as the
    // original does (viewchar.pas, ToggleItemEffect: the game's option, on by
    // default); readied again, it gives them back no more. Off, they stay.
    for (const bool forgets : {true, false})
    {
        auto keeper = original::rules_module(content);
        keeper->forget_spells_past_worn_slots(forgets);
        rules::VitalState state;
        keeper->forget_spells_lost_with_gear(state, memorizing, ringed, {});
        const auto left = keeper->memorized_spells(memorizing, state).size();
        keeper->forget_spells_lost_with_gear(state, memorizing, {}, ringed);
        check(left == (forgets ? bare : chosen.size()) &&
                  keeper->memorized_spells(memorizing, state).size() == left,
              forgets ? "Taking the ring off forgets its spells, and readying it gives none back"
                      : "With the option off the ring's spells stay memorized");
        rules::VitalState untouched;
        keeper->forget_spells_lost_with_gear(untouched, memorizing, girdled, {});
        check(keeper->memorized_spells(memorizing, untouched).size() == chosen.size(),
              "Gear that gives no slots forgets nothing");
    }
    const auto strong = original::Combatant::decode(module->character_profile(sheet, girdled).data);
    check(strong && strong->strength == 24, "A fight takes the girdle's Strength");
}

// Curse's Wand of Defoliation (its Blast): 6d6 rolled for each creature on
// its path; a plant takes it whole, any other always counts as saved, and a
// save takes none of it (magic.pas, SpellConeBlast; the spell's saveResult 1).
void defoliation_harms_only_plants()
{
    constexpr auto game = GoldBoxGame::curse_of_the_azure_bonds;
    constexpr int blast = 198, plant = 18;
    const auto lost_to_blast = [](int type, std::uint64_t seed)
    {
        auto target = victim(100);
        target.creature_type = type;
        auto fight = arrange({{"Mage",
                               rules::Side::party,
                               {1, 3},
                               caster(original::ClassSlot::magic_user, 9, {blast})},
                              {"Target", rules::Side::opposition, {3, 3}, target}},
                             seed, {}, 100, game);
        cast_now(*fight.session, "Mage", blast,
                 [&]
                 {
                     return aim_at_cell(*fight.session, {3, 3});
                 });
        return 100 - view_of(fight.session->snapshot(), "Target").hit_points;
    };
    bool spared = true, plant_whole = false;
    for (std::uint64_t seed = 1; seed <= 12; ++seed)
    {
        const int whole = lost_to_blast(plant, seed);
        spared = spared && lost_to_blast(0, seed) == 0 && whole >= 6 && whole <= 36;
        plant_whole = plant_whole || whole > 18;
    }
    check(spared && plant_whole, "The blast harms only plants, which take it whole");
}

// Dispel Magic: an effect of level 0 goes for a level-10 caster; one of
// strength 255 (a race's own) never does (magic.pas, the dispel).
void dispel_magic_strips()
{
    using original::ClassSlot;
    auto hasted = creature(30, 0);
    hasted.effects = {{39, 5, 0, false}, {90, 0, 255, false}};
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 10, {46})},
                 {"Foe", rules::Side::opposition, {5, 3}, hasted}},
                137);
    auto &session = *fight.session;
    cast_now(session, "Mage", 46,
             [&]
             {
                 return aim_at_cell(session, {5, 3});
             });
    const auto left = left_by_fight(session, "Foe").effects;
    check(left == std::vector<original::Effect>{{90, 0, 255, false}},
          "Haste is dispelled, the race's own save bonus is not");
    bool native_effect_survived = false;
    for (std::uint64_t seed = 137; seed < 145; ++seed)
    {
        auto protected_foe = creature(30, 0);
        protected_foe.effects = {{39, 100, 31, false}};
        auto native =
            arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 31, {46})},
                     {"Foe", rules::Side::opposition, {5, 3}, protected_foe}},
                    seed, {}, 100, GoldBoxGame::dark_queen_of_krynn);
        cast_now(*native.session, "Mage", 46,
                 [&]
                 {
                     return aim_at_cell(*native.session, {5, 3});
                 });
        const auto effects = left_by_fight(*native.session, "Foe").effects;
        native_effect_survived =
            native_effect_survived ||
            std::ranges::find(effects, 39, &original::Effect::code) != effects.end();
    }
    check(
        native_effect_survived,
        "Native Dispel Magic contests a level-31 effect at equal caster level; bit four is not lost");
}

// Treasures' Dispel Magic leaves the romance's love, a kampfult's crushing, a
// stone golem's stone and a yeti's grab (its magic.pas, SpellDispelMagic).
void treasures_dispel_keeps_its_own()
{
    using original::ClassSlot;
    auto foe = creature(30, 0);
    foe.effects = {{39, 5, 0, false},
                   {1331, 0, 0, false},
                   {1344, 0, 0, false},
                   {1347, 0, 0, false},
                   {1349, 0, 0, false}};
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 10, {46})},
                 {"Foe", rules::Side::opposition, {5, 3}, foe}},
                137, {}, 100, GoldBoxGame::treasures_of_the_savage_frontier);
    auto &session = *fight.session;
    cast_now(session, "Mage", 46,
             [&]
             {
                 return aim_at_cell(session, {5, 3});
             });
    const auto left = left_by_fight(session, "Foe").effects;
    check(left == std::vector<original::Effect>{{1331, 0, 0, false},
                                                {1344, 0, 0, false},
                                                {1347, 0, 0, false},
                                                {1349, 0, 0, false}},
          "Haste is dispelled; Treasures' love, crushing, stone golem and grab are not");
}

// Animate Dead raises a slain human for the cleric, whole (magic.pas).
void the_dead_rise()
{
    using original::ClassSlot;
    auto killer = monster({2, 1, 1, 50}, {0, 0, 0, 0}, {});
    auto bandit = creature(10, 0);
    bandit.creature_type = 0;
    auto fight =
        arrange({{"Killer", rules::Side::party, {2, 3}, killer},
                 {"Cleric", rules::Side::party, {0, 3}, caster(ClassSlot::cleric, 5, {36})},
                 {"Bandit", rules::Side::opposition, {3, 3}, bandit},
                 {"Ogre", rules::Side::opposition, {7, 7}, creature(1000, 0)}},
                139);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Killer")
            {
                if (const auto melee = offered(session, "melee", "Bandit"))
                {
                    return *melee;
                }
            }
            return order(session, "end");
        },
        [&]
        {
            return view_of(session.snapshot(), "Bandit").dead;
        });
    until_turn_of(session, "Cleric");
    session.submit(*cast_command(session, 36));
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return logged(session, "{name} is animated.") > 0 || session.snapshot().round > 4;
        });
    const auto snapshot = session.snapshot();
    const auto &risen = view_of(snapshot, "Bandit");
    check(risen.side == rules::Side::party && !risen.dead && risen.hit_points == 10 &&
              risen.computer_plays && risen.status == "animated",
          "The slain bandit rises whole for the cleric");
}

// Slow Poison stands one killed by poison back up with 1 Hit Point
// (magic.pas, the slow poison; effhndlr.pas, EffDelayedRevival).
void slow_poison_raises()
{
    using original::ClassSlot;
    auto spider = monster({0, 0, 0, 0}, {2, 1, 1, 0}, {{64, 0, 0, false}});
    auto fight =
        arrange({{"Victim", rules::Side::party, {3, 3}, victim()},
                 {"Cleric", rules::Side::party, {2, 3}, caster(ClassSlot::cleric, 3, {26})},
                 {"Spider", rules::Side::opposition, {4, 3}, spider}},
                149);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            if (actor == "Spider")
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
            return view_of(session.snapshot(), "Victim").dead;
        });
    cast_now(session, "Cleric", 26,
             [&]
             {
                 return aim_at(session, "Victim");
             });
    const auto &raised = view_of(session.snapshot(), "Victim");
    check(!raised.dead && raised.conscious && raised.hit_points == 1,
          "The poisoned dead stand again with 1 Hit Point");
}

// Snake Charm takes the snakes the caster's Hit Points can pay for
// (magic.pas, the snake charm).
void snakes_are_charmed()
{
    using original::ClassSlot;
    auto snake = creature(10, 0);
    snake.creature_type = 14;
    auto fight =
        arrange({{"Cleric", rules::Side::party, {0, 3}, caster(ClassSlot::cleric, 3, {27})},
                 {"Snake", rules::Side::opposition, {5, 3}, snake}},
                151);
    auto &session = *fight.session;
    until_turn_of(session, "Cleric");
    session.submit(*cast_command(session, 27));
    play_until(
        session,
        [&](const std::string &)
        {
            return order(session, "end");
        },
        [&]
        {
            return view_of(session.snapshot(), "Snake").status == "helpless" ||
                   session.snapshot().round > 3;
        });
    check(view_of(session.snapshot(), "Snake").status == "helpless", "The snake is charmed");
}

// The items a creature can use, from its record's items (viewchar.pas, UseItem):
// a wand's power (item power 88 is 65, the Wand of Magic Missiles) with its
// charges, and a scroll's spells; an item without either is not one.
void usable_items_come_from_the_gear()
{
    por::ItemTemplate potion_type;
    potion_type.worn_location = 0;
    for (const auto &[stored, canonical] : {std::pair{57, 57},
                                            {59, 59},
                                            {60, 60},
                                            {61, 61},
                                            {62, 62},
                                            {63, original::native_elixir_youth},
                                            {64, 64},
                                            {65, 65},
                                            {95, 195},
                                            {97, 197},
                                            {99, 199}})
    {
        por::ItemRecord potion;
        potion.type = 47;
        potion.effect_codes = {1, static_cast<std::uint8_t>(stored), 0};
        const std::array carried{original::CarriedItem{potion, potion_type}};
        const auto native = original::usable_items(carried, GoldBoxGame::dark_queen_of_krynn);
        check(native.size() == 1 && native.front().spells[0] == canonical,
              "Native item use remaps the item's power before looking up a spell: " +
                  std::to_string(stored));
    }
    por::ItemTemplate wand_type;
    wand_type.worn_location = 14;
    por::ItemRecord wand;
    wand.readied_raw = 1;
    wand.effect_codes = {30, 88, 0};
    por::ItemTemplate scroll_type;
    scroll_type.worn_location = 11;
    por::ItemRecord scroll;
    scroll.effect_codes = {15, 21, 0};
    por::ItemRecord plain;
    const std::vector<original::CarriedItem> carried{
        {wand, wand_type}, {plain, wand_type}, {scroll, scroll_type}};
    const auto mage = original::combatant_from_record(kobold_record(), carried);
    check(mage.items.size() == 2 && mage.items[0].spells[0] == 65 && mage.items[0].charges == 30 &&
              mage.items[0].readied && mage.items[1].scroll && mage.items[1].ordinal == 2 &&
              mage.items[1].spells == std::array<int, 3>{15, 21, 0},
          "A wand of 30 charges and a scroll of Magic Missile and Sleep");
    check(original::Combatant::decode(mage.encode()) == mage, "Usable items survive the encoding");
}

// A wand's power goes off at once, at level 12, and spends a charge; Shield
// does not stop a wand's missiles; giving up the aim keeps the charge.
void wands_and_potions()
{
    // Native items dispatch their use-time power, rather than the ordinary
    // spell that happens to share its stored byte. Exercise actual commands
    // and consumed charges, including Youth's byte-sized command identity.
    for (const int stored : {57, 59, 62, 63, 97, 99})
    {
        por::ItemTemplate type;
        type.worn_location = 14;
        por::ItemRecord potion;
        potion.type = 47;
        potion.readied_raw = 1;
        potion.effect_codes = {1, static_cast<std::uint8_t>(stored), 0};
        const std::array carried{original::CarriedItem{potion, type}};
        auto drinker = creature(80);
        // Observe the freshly applied duration before the round-end clock ticks.
        drinker.initiative_bonus = 10;
        drinker.hit_points = 10;
        drinker.strength = drinker.natural_strength = 18;
        drinker.effects.push_back({original::age_in_years, 0, 50, false});
        drinker.items = original::usable_items(carried, GoldBoxGame::dark_queen_of_krynn);
        auto native = arrange({{"Drinker", rules::Side::party, {0, 0}, drinker},
                               {"Distant foe", rules::Side::opposition, {7, 7}, creature(500)}},
                              159, {}, 100, GoldBoxGame::dark_queen_of_krynn);
        auto &combat = *native.session;
        until_turn_of(combat, "Drinker");
        const auto power = original::canonical_item_power(stored, GoldBoxGame::dark_queen_of_krynn);
        const auto use = use_command(combat, 0, power);
        check(use && combat.submit(*use), "Use the native consumable: " + std::to_string(stored));
        const auto after = left_by_fight(combat, "Drinker");
        check(after.items.empty(), "The actual native use spends its only charge");
        const auto effect = [&](int code)
        {
            return std::ranges::find(after.effects, code, &original::Effect::code);
        };
        if (stored == 57 || stored == 97)
        {
            check(effect(stored == 57 ? 39 : 25) != after.effects.end(),
                  "The native potion grants Haste or Invisibility");
        }
        else if (stored == 59)
        {
            const auto frost = effect(113);
            check(after.strength == 21 && frost != after.effects.end() && frost->minutes >= 50 &&
                      frost->minutes <= 80 &&
                      original::lasting_condition(*frost, GoldBoxGame::dark_queen_of_krynn),
                  "Frost strength lasts its native 1d4 times ten plus forty minutes");
        }
        else if (stored == 63)
        {
            const auto age = effect(original::age_in_years);
            check(age != after.effects.end() && age->strength >= 45 && age->strength <= 48,
                  "The native elixir makes its actual user younger");
        }
        else
        {
            const int healed = view_of(combat.snapshot(), "Drinker").hit_points;
            check(healed >= 14 && healed <= 20,
                  "Both native healing potions heal their actual user for 2d4 plus two: " +
                      std::to_string(stored) + " HP " + std::to_string(healed));
        }
    }
    auto mage = creature(30);
    mage.items = {{0, true, false, 14, true, {65, 0, 0}, 30, 0},
                  {1, true, false, 14, true, {62, 0, 0}, 1, 0}};
    mage.hit_points = 10;
    auto shielded = creature(100, 0);
    shielded.effects = {{17, 10, 1, false}};
    auto fight = arrange({{"Mage", rules::Side::party, {0, 3}, mage},
                          {"Target", rules::Side::opposition, {5, 3}, shielded}},
                         157);
    auto &session = *fight.session;
    until_turn_of(session, "Mage");
    session.submit(*use_command(session, 0, 65));
    session.submit(*aim_at(session, "Target"));
    const int lost = 100 - view_of(session.snapshot(), "Target").hit_points;
    check(lost >= 4 && lost <= 10, "The wand's missiles strike for 2d4+2 through Shield");
    check(left_by_fight(session, "Mage").items[0].charges == 29, "A charge is spent");

    until_turn_of(session, "Mage");
    session.submit(*use_command(session, 0, 65));
    session.submit(order(session, "abort"));
    check(left_by_fight(session, "Mage").items[0].charges == 29, "An aim given up spends nothing");

    until_turn_of(session, "Mage");
    const auto drinker = session.snapshot().actor;
    session.submit(*use_command(session, 1, 62));
    const auto after = left_by_fight(session, "Mage");
    check(view_of(session.snapshot(), "Mage").hit_points > 10 && after.items.size() == 1,
          "The potion heals and is gone");
    check(session.snapshot().actor != drinker, "Drinking the healing potion ends the actor's turn");
}

// Pools of Darkness's antiMagic (its scripts' cell 2, which the finale sets
// for Gothmenes' last stand) bars the Use menu as well as Cast (viewchar.pas,
// UseItemMenu; combat.pas, the Cast menu).
void darkness_no_magic_bars_use()
{
    using original::ClassSlot;
    auto wielder = caster(ClassSlot::cleric, 3, {1});
    wielder.items = {{0, true, false, 14, true, {65, 0, 0}, 30, 0}};
    const std::vector<Placed> armed{{"Cleric", rules::Side::party, {1, 3}, wielder},
                                    {"Kobold", rules::Side::opposition, {3, 1}, creature(20, 0)}};
    auto barred = arrange(armed, 71, {}, 100, GoldBoxGame::pools_of_darkness, false, true);
    until_turn_of(*barred.session, "Cleric");
    check(!cast_command(*barred.session, 1) && !use_command(*barred.session, 0, 65),
          "Pools of Darkness's no-magic fight bars Cast and Use");
    auto open = arrange(armed, 71, {}, 100, GoldBoxGame::pools_of_darkness);
    until_turn_of(*open.session, "Cleric");
    check(use_command(*open.session, 0, 65).has_value(), "Another fight lets the wand be used");
}

// A scroll is read once its spells are known, each spell once (magic.pas).
void scrolls_are_read()
{
    auto reader = creature(30);
    reader.items = {{0, true, true, 11, false, {15, 0, 0}, 0, 0},
                    {1, true, true, 11, true, {15, 15, 0}, 0, 0}};
    auto fight = arrange({{"Reader", rules::Side::party, {0, 3}, reader},
                          {"Target", rules::Side::opposition, {5, 3}, creature(100, 0)}},
                         163);
    auto &session = *fight.session;
    until_turn_of(session, "Reader");
    check(!use_command(session, 0, 15) && use_command(session, 1, 15).has_value(),
          "Only the known scroll is offered");
    session.submit(*use_command(session, 1, 15));
    session.submit(*aim_at(session, "Target"));
    check(left_by_fight(session, "Reader").items[1].spells == std::array<int, 3>{15, 0, 0},
          "Reading Magic Missile consumes the last matching native scroll entry");
}

// Curse's breaths and powers (its reconstruction's ovr023): a black dragon
// breathes acid down a line for its Hit Points, three times a fight; a hell
// hound breathes 7 of fire at one beside it; a beholder at 4 squares fires
// its death ray.
void curse_monsters_breathe()
{
    auto dragon = special({{290, 0, 0, false}}, 40);
    auto fight = arrange({{"Fighter", rules::Side::party, {2, 3}, victim(500)},
                          {"Dragon", rules::Side::opposition, {5, 3}, dragon}},
                         221);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            return order(session, actor == "Dragon" ? "quick" : "end");
        },
        [&]
        {
            return session.snapshot().round > 8;
        },
        400);
    const int lost = 500 - view_of(session.snapshot(), "Fighter").hit_points;
    check(logged(session, "{name} breathes.") == 3 && lost >= 60,
          "A black dragon breathes acid three times, 40 or 20 each, and no more");

    auto hound = special({{331, 0, 0, false}}, 30);
    auto burn = arrange({{"Fighter", rules::Side::party, {3, 3}, victim(500)},
                         {"Hound", rules::Side::opposition, {4, 3}, hound}},
                        223);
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
    check(logged(*burn.session, "{name} breathes fire.") > 0, "A hell hound breathes fire");

    auto beholder = special({{287, 0, 0, false}}, 60);
    auto stare = arrange({{"Fighter", rules::Side::party, {1, 3}, victim(500)},
                          {"Beholder", rules::Side::opposition, {5, 3}, beholder}},
                         227);
    until_turn_of(*stare.session, "Beholder");
    stare.session->submit(order(*stare.session, "quick"));
    check(logged(*stare.session, "{name} fires a death ray.") == 1,
          "At 4 squares a beholder fires its death ray");
}

// Curse's conditions (ovr023, ovr013): Fear sends those on its path running;
// Fumble leaves one that fails its save helpless; Dimension Door moves the
// caster to the square aimed at; an animal cannot single out one invisible to
// animals.
void curse_conditions_take_hold()
{
    using original::ClassSlot;
    auto fight = arrange(
        {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {184, 186, 183})},
         {"First", rules::Side::opposition, {2, 3}, victim(100)},
         {"Second", rules::Side::opposition, {3, 3}, victim(100)}},
        231);
    auto &session = *fight.session;
    cast_now(session, "Mage", 184,
             [&]
             {
                 return aim_at_cell(session, {2, 3});
             });
    check(logged(session, "{name} is affected by {spell}.") >= 2, "Fear takes both on its path");

    auto fumble =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {186})},
                 {"Orc", rules::Side::opposition, {2, 3}, victim(100)}},
                233);
    cast_now(*fumble.session, "Mage", 186,
             [&]
             {
                 return aim_at(*fumble.session, "Orc");
             });
    check(view_of(fumble.session->snapshot(), "Orc").status == "helpless",
          "Fumble leaves one that fails its save helpless");

    auto door =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 9, {183})},
                 {"Orc", rules::Side::opposition, {7, 7}, victim(100)}},
                235);
    cast_now(*door.session, "Mage", 183,
             [&]
             {
                 return aim_at_cell(*door.session, {3, 5});
             });
    check(view_of(door.session->snapshot(), "Mage").cell == rules::Cell{3, 5},
          "Dimension Door moves the caster to the square aimed at");

    auto wolf = creature(20);
    wolf.creature_type = 19;
    auto hidden = victim(100);
    hidden.effects.push_back({269, 0, 0, false});
    auto animals = arrange({{"Wolf", rules::Side::party, {2, 3}, wolf},
                            {"Ranger", rules::Side::opposition, {3, 3}, hidden}},
                           237, {}, 100, GoldBoxGame::curse_of_the_azure_bonds);
    until_turn_of(*animals.session, "Wolf");
    check(!offered(*animals.session, "melee", "Ranger"),
          "An animal cannot single out one invisible to animals");
}

// Each DOS handler independently chooses whose creature flags and sight to check.
void animal_invisibility_observes_native_targeting()
{
    using enum GoldBoxGame;
    const auto strike = [](GoldBoxGame game, int attacker_type, unsigned subject_flags,
                           bool attacker_sees, bool subject_sees, bool ward, unsigned seed)
    {
        auto attacker = creature(100);
        attacker.creature_type = attacker_type;
        attacker.thac0 = 14;
        if (attacker_sees)
        {
            attacker.effects.push_back({24, 20, 1, false});
        }
        auto record = kobold_record();
        record.game = game;
        record.creature_type_flags = static_cast<std::uint8_t>(subject_flags);
        auto defender = original::combatant_from_record(record);
        if (ward)
        {
            defender.effects.push_back({269, 20, 1, false});
        }
        if (subject_sees)
        {
            defender.effects.push_back({24, 20, 1, false});
        }
        auto fight = arrange({{"Attacker", rules::Side::party, {2, 3}, attacker},
                              {"Target", rules::Side::opposition, {3, 3}, defender}},
                             seed, {}, 100, game);
        until_turn_of(*fight.session, "Attacker");
        const auto swing = offered(*fight.session, "melee", "Target");
        if (!swing)
        {
            return -1;
        }
        fight.session->submit(*swing);
        return logged(*fight.session, "{attacker} hits {name} for {damage}.", "Attacker") ? 1 : 0;
    };
    for (const auto game : {curse_of_the_azure_bonds, gateway_to_the_savage_frontier})
    {
        check(strike(game, 19, 0, false, false, true, 237) == -1 &&
                  strike(game, 19, 0, true, false, true, 237) >= 0 &&
                  strike(game, 2, 1, false, false, true, 237) >= 0,
              "The early animal test uses the attacker's type and sight");
    }
    check(strike(secret_of_the_silver_blades, 2, 4, true, false, true, 237) == -1 &&
              strike(secret_of_the_silver_blades, 19, 0, false, false, true, 237) >= 0 &&
              strike(secret_of_the_silver_blades, 2, 4, false, true, true, 237) >= 0,
          "Secret checks the protected subject's flags and sight when choosing a target");
    for (const auto game : {pools_of_darkness, treasures_of_the_savage_frontier,
                            dark_queen_of_krynn, unlimited_adventures})
    {
        bool a_blow_missed = false;
        for (unsigned seed = 1; seed <= 32; ++seed)
        {
            const int plain = strike(game, 2, 0x40, false, false, false, seed);
            const int warded = strike(game, 2, 0x40, false, false, true, seed);
            check(warded >= 0 && warded <= plain &&
                      strike(game, 2, 0x40, false, true, true, seed) == plain,
                  "The ward changes the attack roll only, unless its subject sees invisible");
            a_blow_missed |= plain > warded;
        }
        check(a_blow_missed, "The native roll penalty turns hits into misses");
    }
}

} // namespace

void run_curse_tests()
{
    darkness_no_magic_bars_use();
    treasures_dispel_keeps_its_own();
    curse_spells_strike();
    native_death_and_animal_target_flags();
    curse_effects_take_their_own_numbers();
    curse_defenses_hold();
    curse_touches_and_engulfs();
    curse_monsters_breathe();
    curse_conditions_take_hold();
    animal_invisibility_observes_native_targeting();
    a_cloud_sickens();
    cloudkill_poisons();
    secret_ai_shuns_clouds();
    fire_shield_flames_are_chosen();
    curse_fire_shield_strikes_back();
    curse_weapons_know_their_foes();
    a_berserker_turns_on_the_nearest();
    defoliation_harms_only_plants();
    curse_rings_and_girdles_change_the_sheet();
    darkness_fire_shield_retaliates();
    dispel_magic_strips();
    the_dead_rise();
    slow_poison_raises();
    snakes_are_charmed();
    usable_items_come_from_the_gear();
    wands_and_potions();
    scrolls_are_read();
}

} // namespace combat_tests
