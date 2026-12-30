// Original rules combat, spells and effects whose numbers differ by game.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

// Treasures' romance in a fight: a member and an NPC a script has paired
// (romance.pas, TagRelationshipPair, by name and whatever its case), with
// these loves for each other.
Fight romance_fight(const std::vector<Placed> &placed, int member_love, int npc_love,
                    std::uint64_t seed = 31)
{
    return arrange(
        placed, seed, {}, 100, GoldBoxGame::treasures_of_the_savage_frontier, false, false,
        [=](rules::Encounter &encounter)
        {
            encounter.romance = rules::Romance{"HERO", "SIULAJIA", member_love, npc_love};
        });
}

// A foe that falls to a lover moves the other's love (effhndlr.pas,
// EffInLove, condition 25): 2 up for an evil foe, 20 down for a good one, to 0
// at least.
void a_lovers_kills_move_the_others_love()
{
    const auto love_after = [](std::string_view killer, int alignment, int member_love)
    {
        auto striker = creature(30);
        striker.thac0 = -20;
        auto foe = creature(1);
        foe.alignment = alignment;
        auto fight = romance_fight(
            {{"Hero", rules::Side::party, {3, 2}, killer == "Hero" ? striker : creature(30)},
             {"Siulajia",
              rules::Side::party,
              {3, 4},
              killer == "Siulajia" ? striker : creature(30)},
             {"Foe", rules::Side::opposition, {4, 3}, foe}},
            member_love, 40);
        strike_until(*fight.session, killer, "Foe");
        const auto romance = fight.session->snapshot().romance;
        check(romance.has_value(), "The fight keeps the romance");
        return std::pair{romance->member_love, romance->npc_love};
    };
    check(love_after("Siulajia", 2, 10) == std::pair{12, 40},
          "The NPC fells an evil foe: the member loves it 2 more");
    check(love_after("Siulajia", 0, 30) == std::pair{10, 40},
          "The NPC fells a good foe: the member loves it 20 less");
    check(love_after("Siulajia", 6, 10) == std::pair{0, 40}, "A love falls to 0 at least");
    check(love_after("Siulajia", 4, 10) == std::pair{10, 40}, "A neutral foe moves no love");
    check(love_after("Hero", 8, 10) == std::pair{10, 42},
          "The member fells an evil foe: the NPC loves it 2 more");
}

// A lover falls (EffInLove at ZERO_HIT_POINTS): the other, loving it 100 or
// more, goes into a frenzy, the computer playing it to the fight's end.
void a_fallen_lover_frenzies_the_other()
{
    const auto fight_for = [](int member_love)
    {
        auto foe = creature(1000);
        foe.thac0 = -20;
        auto fight = romance_fight({{"Hero", rules::Side::party, {1, 1}, creature(50)},
                                    {"Siulajia", rules::Side::party, {3, 3}, creature(1)},
                                    {"Foe", rules::Side::opposition, {4, 3}, foe}},
                                   member_love, 0);
        auto &session = *fight.session;
        strike_until(session, "Foe", "Siulajia",
                     [&]
                     {
                         return !view_of(session.snapshot(), "Siulajia").conscious;
                     });
        return fight;
    };
    auto loving = fight_for(100);
    auto &session = *loving.session;
    check(logged(session, "{name} goes into a frenzy.") == 1 &&
              view_of(session.snapshot(), "Hero").computer_plays,
          "The member who loves the fallen NPC 100 goes into a frenzy");
    until_turn_of(session, "Hero");
    const auto commands = session.legal_commands();
    check(commands.size() == 1 && commands.front().verb == "quick",
          "A lover in a frenzy fights under the computer's control");
    auto cooler = fight_for(99);
    check(logged(*cooler.session, "{name} goes into a frenzy.") == 0 &&
              !view_of(cooler.session->snapshot(), "Hero").computer_plays,
          "One who loves it 99 goes into no frenzy");
}

// Love on attack rolls (EffInLove at ATTACKER_ATTACK_ROLL and the
// defender's): a lover in a frenzy strikes 2 better, a refused one 2 worse,
// and either is struck 2 better; one loving and loved 100 strikes 1 better,
// one whose beloved is not in the fight 1 worse. Counted over many blows.
void love_moves_attack_rolls()
{
    using Love = std::optional<int>;
    const auto hits =
        [](Love attacker_love, Love defender_love, std::optional<rules::Romance> romance)
    {
        auto attacker = creature(1000);
        attacker.attacks[0] = {40, 1, 1, 0};
        attacker.thac0 = 11;
        if (attacker_love)
        {
            attacker.effects.push_back({1331, 0, *attacker_love, false});
        }
        auto target = creature(1000000);
        target.armor_class = 0;
        if (defender_love)
        {
            target.effects.push_back({1331, 0, *defender_love, false});
        }
        std::vector<Placed> placed{{"Hero", rules::Side::party, {3, 3}, attacker},
                                   {"Foe", rules::Side::opposition, {4, 3}, target}};
        if (romance && romance->npc == "SIULAJIA")
        {
            placed.push_back({"Siulajia", rules::Side::party, {1, 1}, creature(30)});
        }
        auto fight = arrange(placed, 57, {}, 100, GoldBoxGame::treasures_of_the_savage_frontier,
                             false, false,
                             [&](rules::Encounter &encounter)
                             {
                                 encounter.romance = romance;
                             });
        auto &session = *fight.session;
        strike_until(session, "Hero", "Foe",
                     [&]
                     {
                         return session.snapshot().round > 60;
                     });
        return logged(session, "{attacker} hits {name} for {damage}.", "Hero");
    };
    const int plain = hits({}, {}, {});
    check(hits(2, {}, {}) > plain && hits(1, {}, {}) < plain && hits({}, 1, {}) > plain &&
              hits({}, 2, {}) > plain,
          "A frenzied lover strikes better and a refused one worse; either is struck better");
    const rules::Romance requited{"HERO", "SIULAJIA", 100, 100}, alone{"HERO", "NOBODY", 0, 0};
    check(hits({}, {}, requited) > plain, "One loving and loved 100 strikes better");
    check(hits({}, {}, alone) < plain, "One whose beloved is not fighting strikes worse");
}

// Every game after Pool of Radiance ends a fight in which no one has
// attacked for 15 rounds (combatst.pas, CombatStart, fightEndRound 15;
// cbtacts.pas, MakeAttack, which sets it 15 rounds on; combat.pas,
// EndOfRound), and counts it won (postcbt.pas, DetermineCombatResults), the
// monsters still standing; Pool of Radiance's fight goes on. A checkpoint
// keeps the count.
void a_fight_without_attacks_ends_after_15_rounds()
{
    const auto play_quietly =
        [](rules::CombatSession &session, unsigned attack_round, unsigned until_round)
    {
        bool attacked = false;
        play_until(
            session,
            [&](const std::string &actor)
            {
                if (actor == "Fighter" && session.snapshot().round == attack_round && !attacked)
                {
                    attacked = true;
                    return order(session, "melee", "Kobold");
                }
                return order(session, "end");
            },
            [&]
            {
                return session.snapshot().round > until_round;
            },
            400);
    };
    const auto quiet_fight = [](GoldBoxGame game)
    {
        return arrange({{"Fighter", rules::Side::party, {3, 3}, creature(500)},
                        {"Kobold", rules::Side::opposition, {4, 3}, creature(500, 0)}},
                       5, {}, 100, game);
    };
    auto pool = quiet_fight(GoldBoxGame::pool_of_radiance);
    play_quietly(*pool.session, 0, 40);
    check(pool.session->snapshot().outcome == rules::Outcome::ongoing,
          "Pool of Radiance's fight goes on however long no one attacks");
    for (const auto game :
         {GoldBoxGame::curse_of_the_azure_bonds, GoldBoxGame::secret_of_the_silver_blades,
          GoldBoxGame::gateway_to_the_savage_frontier, GoldBoxGame::pools_of_darkness,
          GoldBoxGame::treasures_of_the_savage_frontier, GoldBoxGame::unlimited_adventures})
    {
        auto fight = quiet_fight(game);
        play_quietly(*fight.session, 0, 40);
        const auto ended = fight.session->snapshot();
        check(ended.outcome == rules::Outcome::victory && ended.round_limit_reached &&
                  ended.round == 15 && view_of(ended, "Kobold").conscious &&
                  !ended.battle_may_continue,
              "A fight with no attack ends won after its 15th round, the monster standing");
    }
    // An attack in round 5 puts the end off to 14 rounds after it, through
    // a checkpoint.
    auto fight = quiet_fight(GoldBoxGame::secret_of_the_silver_blades);
    play_quietly(*fight.session, 5, 8);
    auto restored = fight.module->restore(fight.session->save());
    check(restored->snapshot().outcome == rules::Outcome::ongoing, "Round 9 begins the same");
    play_quietly(*restored, 0, 40);
    const auto later = restored->snapshot();
    check(later.outcome == rules::Outcome::victory && later.round_limit_reached &&
              later.round == 19,
          "An attack puts the end off to 14 rounds after the round it is made in");
}

// Ice Storm's element (magic.pas, SpellIceStorm; the kit's spellfx.c,
// spell_ice_storm), and Cone of Cold's (SpellConeOfCold): magic resistance
// turns them in every game.
void each_game_storms_by_its_own_element()
{
    using original::ClassSlot;
    const auto resisted = [](GoldBoxGame game, int spell)
    {
        auto warded = victim(100);
        // Magic resistance that turns every spell of a caster below level 8.
        warded.effects.push_back({106, 0, 0, false});
        auto fight = arrange(
            {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 7, {spell})},
             {"Warded", rules::Side::opposition, {2, 3}, warded}},
            31, {}, 100, game);
        auto &session = *fight.session;
        cast_now(session, "Mage", spell,
                 [&]
                 {
                     return aim_at_cell(session, {2, 3});
                 });
        return view_of(session.snapshot(), "Warded").hit_points == 100;
    };
    for (const int spell : {187, 192})
    {
        for (const auto game :
             {GoldBoxGame::curse_of_the_azure_bonds, GoldBoxGame::secret_of_the_silver_blades,
              GoldBoxGame::gateway_to_the_savage_frontier, GoldBoxGame::pools_of_darkness,
              GoldBoxGame::treasures_of_the_savage_frontier, GoldBoxGame::unlimited_adventures})
        {
            check(resisted(game, spell), "Magic resistance turns each game's Ice Storm and Cone "
                                         "of Cold");
        }
    }
}

void native_stinking_cloud_uses_its_actual_dispatch_context()
{
    bool affected = false, coughed = false;
    for (unsigned seed = 31; seed < 39; ++seed)
    {
        auto target = victim(500);
        target.magic_resistance = 60;
        target.saving_throws.fill(-20);
        auto mage = caster(original::ClassSlot::magic_user, 20, {34});
        // Observe initial placement before the next round decrements the
        // cloud's new effects; their subsequent clock is tested separately.
        mage.initiative_bonus = 30;
        auto fight = arrange({{"Mage", rules::Side::party, {2, 3}, mage},
                              {"Target", rules::Side::opposition, {5, 3}, target}},
                             seed, {}, 100, GoldBoxGame::dark_queen_of_krynn);
        cast_now(*fight.session, "Mage", 34,
                 [&]
                 {
                     return aim_at_cell(*fight.session, {5, 3});
                 });
        const auto left = left_by_fight(*fight.session, "Target");
        for (const auto &effect : left.effects)
        {
            if (effect.code == 30 || effect.code == 31)
            {
                affected = true;
                check(effect.minutes >= 2 && effect.minutes <= 5,
                      "Native cloud coughing and nausea both last one d4 plus one rounds");
                coughed = coughed || effect.code == 30;
            }
        }
    }
    check(
        affected && coughed,
        "An actual level-twenty native cloud can overcome resistance and makes saved targets cough");
}

void native_free_action_counters_its_shipped_spells()
{
    constexpr auto game = GoldBoxGame::dark_queen_of_krynn;
    for (const int number : {23, 49, 194, 55, 186})
    {
        for (const bool ring : {false, true})
        {
            auto target = victim(500);
            target.saving_throws.fill(100);
            if (ring)
            {
                target.effects.push_back({2150, 0, 255, false});
            }
            const auto slot =
                number == 23 ? original::ClassSlot::cleric : original::ClassSlot::magic_user;
            auto fight =
                arrange({{"Caster", rules::Side::party, {3, 3}, caster(slot, 20, {number})},
                         {"Target", rules::Side::opposition, {4, 3}, target}},
                        53, {}, 100, game);
            try
            {
                cast_now(*fight.session, "Caster", number,
                         [&]
                         {
                             return number == 55 ? aim_at_cell(*fight.session, {4, 3})
                                                 : aim_at(*fight.session, "Target");
                         });
            }
            catch (const std::exception &error)
            {
                throw std::runtime_error("Native spell " + std::to_string(number) +
                                         (ring ? " with ring: " : " without ring: ") +
                                         error.what());
            }
            if (const auto done = offered(*fight.session, "aim_done"))
            {
                check(fight.session->submit(*done), "Confirm the native spell's selected targets");
            }
            const auto left = left_by_fight(*fight.session, "Target");
            const int effect = number == 55 ? 42 : number == 186 ? 506 : 52;
            check(std::ranges::any_of(left.effects,
                                      [effect](const auto &entry)
                                      {
                                          return entry.code == effect;
                                      }) != ring,
                  "Native Free Action counters Hold, Slow and Fumble: " + std::to_string(number) +
                      (ring ? " with ring" : " without ring"));
        }
    }
    auto slowed = victim(500);
    slowed.effects.push_back({42, 100, 12, false});
    auto freed = slowed;
    freed.effects.push_back({2150, 0, 255, false});
    auto fight = arrange({{"Slowed", rules::Side::party, {1, 3}, slowed},
                          {"Freed", rules::Side::opposition, {6, 3}, freed}},
                         53, {}, 100, game);
    const auto state = fight.session->snapshot();
    check(view_of(state, "Freed").movement_feet == view_of(state, "Slowed").movement_feet,
          "Slow halves even the movement of the native ring's wearer");

    // The ring spares its wearer's attacks from Slow (effects.c, fx_slowed).
    const auto blows = [](bool ring)
    {
        auto striker = victim(500);
        striker.attacks[0] = {4, 1, 2, 0};
        striker.thac0 = -20;
        striker.effects.push_back({42, 100, 12, false});
        if (ring)
        {
            striker.effects.push_back({2150, 0, 255, false});
        }
        auto duel = arrange({{"Striker", rules::Side::party, {3, 3}, striker},
                             {"Target", rules::Side::opposition, {4, 3}, victim(500)}},
                            53, {}, 100, game);
        auto &session = *duel.session;
        play_until(
            session,
            [&](const std::string &actor)
            {
                return order(session, actor == "Striker" ? "quick" : "end");
            },
            [&]
            {
                return session.snapshot().round > 4;
            });
        return 500 - view_of(session.snapshot(), "Target").hit_points;
    };
    check(blows(true) > blows(false), "The ring's wearer strikes as often as unslowed");
}

// Treasures' weather (charhlp.pas, RecalcMovement; combatst.pas): snow leaves
// three fifths of every creature's half-moves and rain two fifths, but for one
// its effect 158 spares, and the fight opens by telling it. A saved fight
// keeps it.
void treasures_weather_slows_a_fight()
{
    constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
    const auto fight_in = [&](rules::Weather weather)
    {
        auto walker = creature(50);
        walker.movement = 10;
        auto immune = walker;
        immune.effects.push_back({original::canonical_effect(158, treasures), 0, 255, false});
        return arrange({{"Walker", rules::Side::party, {0, 3}, walker},
                        {"Kobold", rules::Side::opposition, {7, 3}, walker},
                        {"Yeti", rules::Side::opposition, {7, 5}, immune}},
                       21, {}, 100, treasures, false, false,
                       [weather](rules::Encounter &encounter)
                       {
                           encounter.weather = weather;
                       });
    };
    const auto feet = [](const rules::CombatSession &session)
    {
        const auto state = session.snapshot();
        return std::array{view_of(state, "Walker").movement_feet,
                          view_of(state, "Kobold").movement_feet,
                          view_of(state, "Yeti").movement_feet};
    };
    constexpr std::string_view snow = "Battle in snow! Movement restricted.",
                               rain = "Battle in rain! Movement restricted.";
    const auto clear = fight_in(rules::Weather::clear);
    check(feet(*clear.session) == std::array{50, 50, 50} && logged(*clear.session, snow) == 0 &&
              logged(*clear.session, rain) == 0,
          "Clear weather slows no one");
    const auto snowy = fight_in(rules::Weather::snow);
    check(feet(*snowy.session) == std::array{30, 30, 50} && logged(*snowy.session, snow) == 1,
          "Snow leaves three fifths of the movement, but for one immune to the weather");
    const auto rainy = fight_in(rules::Weather::rain);
    check(feet(*rainy.session) == std::array{20, 20, 50} && logged(*rainy.session, rain) == 1,
          "Rain leaves two fifths");
    const auto restored = snowy.module->restore(snowy.session->save());
    check(feet(*restored) == std::array{30, 30, 50}, "A saved fight keeps its snow");
}

// Enlarge and Strength join what a creature has already (fxengine.pas,
// AddEffect), so a later, weaker casting leaves a stronger one counting.
void a_weaker_casting_leaves_the_stronger()
{
    using original::ClassSlot;
    constexpr auto curse = GoldBoxGame::curse_of_the_azure_bonds;
    auto fighter = creature(30, 4);
    fighter.class_levels[static_cast<std::size_t>(ClassSlot::fighter)] = 4;
    fighter.strength = fighter.natural_strength = 12;
    fighter.effects.push_back({12, 5, original::strength_code(20, 0), false});
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 4, {12})},
                 {"Fighter", rules::Side::party, {1, 3}, fighter},
                 {"Kobold", rules::Side::opposition, {7, 7}, creature(20, 0)}},
                331, {}, 100, curse);
    auto &session = *fight.session;
    cast_now(session, "Mage", 12,
             [&]
             {
                 return aim_at(session, "Fighter");
             });
    const auto left = left_by_fight(session, "Fighter");
    check(std::ranges::count(left.effects, 12, &original::Effect::code) == 2 && left.strength == 20,
          "A longer but weaker Enlarge joins the stronger, which still counts");
}

void native_untriggered_aurak_generator_stays_passive()
{
    // Installed native raw151 is permanent255 with no removal callback.
    // Its handler is registered but absent from all resident trigger groups.
    for (const auto game : {GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::death_knights_of_krynn})
    {
        auto aurak = victim(500);
        aurak.movement = 0;
        aurak.effects.push_back({1404, 0, 255, false});
        auto fight = arrange({{"Hero", rules::Side::party, {1, 3}, victim(500)},
                              {"Aurak", rules::Side::opposition, {5, 3}, aurak}},
                             37, {}, 100, game);
        const auto initial = original::Combatant::decode(
            view_of(fight.session->snapshot(), "Aurak").persistent.resources);
        const auto generator = std::ranges::find(initial->effects, 1404, &original::Effect::code);
        check(
            generator != initial->effects.end() &&
                generator->strength == (game == GoldBoxGame::dark_queen_of_krynn ? 255 : 3),
            "Native keeps the inherent generator metadata while the earlier Krynn game initializes its active counter");
        play_until(
            *fight.session,
            [&](const std::string &)
            {
                return order(*fight.session, "end");
            },
            [&]
            {
                return fight.session->snapshot().round >= 4;
            });
        const bool active = logged(*fight.session, "{name} fires an energy bolt.") > 0 ||
                            logged(*fight.session, "{name} breathes a blinding cloud.") > 0;
        check(
            active == (game == GoldBoxGame::death_knights_of_krynn),
            "Native's untriggered handler stays passive without disabling earlier Krynn energy powers");
    }
}

// The computer passes over an enemy nothing can hurt, such as Dark Queen's
// five-headed dragon's body once its heads are dead. The originals' AI kept
// striking it, and each blow put off the quiet rounds that end the fight, so
// it never ended (cbaction.c, combat_attack; the owner, 2026-12-20).
void the_computer_passes_over_an_enemy_nothing_hurts()
{
    for (const bool invulnerable : {true, false})
    {
        auto body = victim(500);
        if (invulnerable)
        {
            body.effects.push_back({1459, 0, 255, false});
        }
        auto fight = arrange({{"Hero", rules::Side::party, {3, 3}, creature(500)},
                              {"Body", rules::Side::opposition, {4, 3}, body}},
                             37, {}, 100, GoldBoxGame::dark_queen_of_krynn);
        auto &session = *fight.session;
        play_until(
            session,
            [&](const std::string &actor)
            {
                return order(session, actor == "Hero" ? "quick" : "end");
            },
            [&]
            {
                return session.snapshot().round >= 4;
            });
        const int blows = logged(session, "{attacker} hits {name} for {damage}.", "Hero") +
                          logged(session, "{attacker} misses {name}.", "Hero");
        check(invulnerable ? blows == 0 : blows > 0,
              invulnerable ? "The computer never strikes an enemy nothing can hurt"
                           : "It strikes the same enemy when it can be hurt");
    }
}

void native_enchanted_auraks_keep_their_native_damage()
{
    const auto damage = [](bool enchanted, bool bolt)
    {
        auto aurak = victim(500);
        aurak.effects.push_back({1459, 0, 255, false});
        aurak.effects.push_back({bolt ? 1466 : 1460, bolt ? 0 : 1, 255, !bolt});
        if (enchanted)
        {
            aurak.effects.push_back({2191, 0, 255, false});
        }
        auto fight = arrange({{"Hero", rules::Side::party, {3, 3}, victim(500)},
                              {"Aurak", rules::Side::opposition, {4, 3}, aurak}},
                             37, {}, 100, GoldBoxGame::dark_queen_of_krynn);
        play_until(
            *fight.session,
            [&](const std::string &)
            {
                return order(*fight.session, "end");
            },
            [&]
            {
                return view_of(fight.session->snapshot(), "Hero").hit_points < 500;
            });
        for (const auto &entry : fight.session->snapshot().log_entries)
        {
            if (entry.message.source == "{name} takes {damage}." &&
                entry.message.arguments.front().value == "Hero")
            {
                return std::stoi(entry.message.arguments[1].value);
            }
        }
        return 0;
    };
    const int ordinary_bolt = damage(false, true), enchanted_bolt = damage(true, true);
    check(ordinary_bolt >= 2 && ordinary_bolt <= 12 && enchanted_bolt > 12 && enchanted_bolt <= 64,
          "Native ordinary and enchanted Aurak bolt damage: " + std::to_string(ordinary_bolt) +
              ", " + std::to_string(enchanted_bolt));
    const int ordinary_blast = damage(false, false), enchanted_blast = damage(true, false);
    check(ordinary_blast >= 3 && ordinary_blast <= 18 && enchanted_blast > 18 &&
              enchanted_blast <= 128,
          "Native ordinary and enchanted Aurak explosion damage: " +
              std::to_string(ordinary_blast) + ", " + std::to_string(enchanted_blast));

    auto aurak = victim(500);
    aurak.effects.push_back({1458, 1, 255, true});
    aurak.effects.push_back({1404, 0, 0, false});
    auto fight = arrange({{"Hero", rules::Side::party, {3, 3}, victim(500)},
                          {"Aurak", rules::Side::opposition, {4, 3}, aurak}},
                         37, {}, 100, GoldBoxGame::dark_queen_of_krynn);
    play_until(
        *fight.session,
        [&](const std::string &)
        {
            return order(*fight.session, "end");
        },
        [&]
        {
            const auto numbers = original::Combatant::decode(
                view_of(fight.session->snapshot(), "Aurak").persistent.resources);
            return numbers && std::ranges::any_of(numbers->effects,
                                                  [](const auto &effect)
                                                  {
                                                      return effect.code == 1459;
                                                  });
        });
    const auto numbers = original::Combatant::decode(
        view_of(fight.session->snapshot(), "Aurak").persistent.resources);
    check(
        numbers &&
            std::ranges::any_of(numbers->effects,
                                [](const auto &effect)
                                {
                                    return effect.code == 1459;
                                }) &&
            std::ranges::none_of(numbers->effects,
                                 [](const auto &effect)
                                 {
                                     return effect.code == 1466;
                                 }),
        "A native Aurak whose frenzy expires reaches its final form without the slain form's zap");
    check(numbers && std::ranges::none_of(numbers->effects,
                                          [](const auto &effect)
                                          {
                                              return effect.code == 1404;
                                          }),
          "A native Aurak's final form loses its earlier energy-bolt power");

    // Native effects.c excludes all three later Aurak forms from the
    // explosion's stun, independently of whether its damage gets through.
    // Native raw 152, 160 and 166 map to the shared madness, frenzy and
    // explosion markers 1413, 1432 and 1460 (raw 167, the zap 1466, is not
    // among them). An ordinary neighbour on a failed save is stunned.
    for (const int phase : {1413, 1432, 1460, 0})
    {
        auto other = victim(500);
        other.saving_throws.fill(30);
        if (phase != 0)
        {
            other.effects.push_back({phase, 999, 255, false});
        }
        auto exploding = victim(500);
        exploding.effects.push_back({1459, 0, 255, false});
        exploding.effects.push_back({1460, 1, 255, true});
        auto blast = arrange({{"Other Aurak", rules::Side::party, {3, 3}, other},
                              {"Exploding Aurak", rules::Side::opposition, {4, 3}, exploding}},
                             37, {}, 100, GoldBoxGame::dark_queen_of_krynn);
        play_until(
            *blast.session,
            [&](const std::string &)
            {
                return order(*blast.session, "end");
            },
            [&]
            {
                return logged(*blast.session, "{name} explodes.") > 0;
            });
        const auto survivor = original::Combatant::decode(
            view_of(blast.session->snapshot(), "Other Aurak").persistent.resources);
        const bool stunned = survivor && std::ranges::any_of(survivor->effects,
                                                             [](const auto &effect)
                                                             {
                                                                 return effect.code == 506;
                                                             });
        check(survivor && view_of(blast.session->snapshot(), "Other Aurak").hit_points < 500 &&
                  stunned == (phase == 0),
              "Only an ordinary neighbour is stunned by a native Aurak's explosion: " +
                  std::to_string(phase));
    }
}

// The index of the first log entry of this template naming this creature.
std::size_t first_logged(const rules::CombatSession &session, std::string_view source,
                         std::string_view name)
{
    const auto entries = session.snapshot().log_entries;
    for (std::size_t at = 0; at < entries.size(); ++at)
    {
        if (entries[at].message.source == source &&
            std::ranges::any_of(entries[at].message.arguments,
                                [name](const rules::MessageArgument &a)
                                {
                                    return a.value == name;
                                }))
        {
            return at;
        }
    }
    return entries.size();
}

void native_final_aurak_forms_follow_their_shapes()
{
    // cbaction.c: neither final shape (raw 210 or 213, both carrying 165)
    // strikes a creature leaving it; an ordinary Aurak does.
    for (const bool final_form : {true, false})
    {
        auto aurak = victim(500);
        aurak.thac0 = -20;
        aurak.movement = 0;
        if (final_form)
        {
            aurak.effects.push_back({1459, 0, 255, false});
            aurak.effects.push_back({1460, 3, 255, true});
        }
        aurak.effects.push_back({1466, 0, 255, false});
        auto fight = arrange({{"Hero", rules::Side::party, {3, 3}, victim(500)},
                              {"Aurak", rules::Side::opposition, {4, 3}, aurak}},
                             37, {}, 100, GoldBoxGame::dark_queen_of_krynn);
        auto &session = *fight.session;
        // The revived shape keeps its turn: its zap strikes the hero next to it.
        play_until(
            session,
            [&](const std::string &actor)
            {
                return order(session, actor == "Aurak" ? "quick" : "end");
            },
            [&]
            {
                return logged(session, "{name} is struck by an energy bolt.") > 0;
            });
        check(logged(session, "{name} is struck by an energy bolt.") > 0,
              "A native Aurak with the zap strikes the hero next to it");
        until_turn_of(session, "Hero");
        session.submit(order(session, "move", {}, rules::Cell{0, 3}));
        check(logged(session, "{attacker} strikes {name} leaving.") == (final_form ? 0 : 1),
              final_form ? "A native final Aurak strikes no one leaving it"
                         : "An ordinary native Aurak strikes the hero leaving it");
    }

    // aiturn.c: the shape the frenzy's timer makes (213, without the zap)
    // ends its turn at once, yet still explodes after 3 rounds.
    auto aurak = victim(500);
    aurak.thac0 = -20;
    aurak.effects.push_back({1458, 1, 255, true});
    auto fight = arrange({{"Hero", rules::Side::party, {3, 3}, victim(500)},
                          {"Aurak", rules::Side::opposition, {4, 3}, aurak}},
                         37, {}, 100, GoldBoxGame::dark_queen_of_krynn);
    auto &session = *fight.session;
    const auto quick_aurak = [&](const std::string &actor)
    {
        return order(session, actor == "Aurak" ? "quick" : "end");
    };
    play_until(session, quick_aurak,
               [&]
               {
                   return logged(session, "{name} becomes a blazing shape.") > 0;
               });
    const auto shaped_round = session.snapshot().round;
    const auto shaped_at = first_logged(session, "{name} becomes a blazing shape.", "Aurak");
    play_until(session, quick_aurak,
               [&]
               {
                   return logged(session, "{name} explodes.") > 0;
               });
    const auto exploded_at = first_logged(session, "{name} explodes.", "Aurak");
    const auto entries = session.snapshot().log_entries;
    // Shaped as round 1 ends, it lives through rounds 2 to 4 and explodes as
    // the last of them ends, which ends the fight.
    check(exploded_at < entries.size() && shaped_round == 2 && session.snapshot().round == 4,
          "The timer's final Aurak still explodes after 3 rounds");
    const bool attacked_before = std::any_of(
        entries.begin() + static_cast<std::ptrdiff_t>(shaped_at),
        entries.begin() + static_cast<std::ptrdiff_t>(std::min(exploded_at, entries.size())),
        [](const rules::LogEntry &entry)
        {
            return std::ranges::any_of(entry.message.arguments,
                                       [](const rules::MessageArgument &a)
                                       {
                                           return a.name == "attacker" && a.value == "Aurak";
                                       });
        });
    check(
        logged(session, "{attacker} hits {name} for {damage}.", "Aurak") > 0 && !attacked_before,
        "The timer's final Aurak, which struck in its frenzy, makes no attack before it explodes");
}

void native_frenzy_burns_only_the_other_side_with_fire()
{
    // effects.c fx_immolate: only the enemy team, as fire. The earlier Krynn
    // games keep their own untyped burn of every neighbour.
    for (const auto game : {GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::champions_of_krynn})
    {
        auto aurak = victim(500);
        aurak.attacks = {};
        aurak.movement = 0;
        aurak.effects.push_back({1448, 0, 255, false});
        auto fire_proof = victim(500);
        fire_proof.effects.push_back({1776, 0, 255, false});
        auto fight = arrange({{"Hero", rules::Side::party, {3, 3}, victim(500)},
                              {"Fireproof", rules::Side::party, {4, 4}, fire_proof},
                              {"Friend", rules::Side::opposition, {5, 3}, victim(500)},
                              {"Aurak", rules::Side::opposition, {4, 3}, aurak}},
                             37, {}, 100, game);
        auto &session = *fight.session;
        play_until(
            session,
            [&](const std::string &)
            {
                return order(session, "end");
            },
            [&]
            {
                return view_of(session.snapshot(), "Hero").hit_points < 500;
            });
        const auto state = session.snapshot();
        const bool native = game == GoldBoxGame::dark_queen_of_krynn;
        check(view_of(state, "Hero").hit_points < 500,
              "A frenzied Aurak burns the enemy next to it");
        check((view_of(state, "Friend").hit_points == 500) == native,
              native ? "A native frenzied Aurak spares its own side"
                     : "An earlier Krynn frenzied Aurak still burns its own side");
        check((view_of(state, "Fireproof").hit_points == 500) == native,
              native ? "A native frenzied Aurak's burn is fire"
                     : "An earlier Krynn frenzied Aurak's burn stays untyped");
    }
}

void native_blasts_respect_defenses()
{
    const auto damage = [](int number, int resistance, bool ring, int shield = 0)
    {
        auto target = victim(500);
        target.magic_resistance = resistance;
        target.saving_throws.fill(-20);
        if (shield)
        {
            target.effects.push_back({shield, 100, 15, false});
        }
        if (ring)
        {
            target.effects.push_back({661, 0, 255, false});
        }
        auto fight = arrange({{"Mage",
                               rules::Side::party,
                               {0, 3},
                               caster(original::ClassSlot::magic_user, 11, {number})},
                              {"Warded", rules::Side::opposition, {5, 3}, target}},
                             287, {}, 100, GoldBoxGame::dark_queen_of_krynn);
        cast_now(*fight.session, "Mage", number,
                 [&]
                 {
                     if (number == 315)
                     {
                         check(fight.session->submit(order(*fight.session, "blast_delay")),
                               "Cast the native delayed blast without a delay");
                     }
                     return aim_at_cell(*fight.session, {5, 3});
                 });
        return 500 - view_of(fight.session->snapshot(), "Warded").hit_points;
    };
    for (const int number : {47, 315, 324})
    {
        check(damage(number, 100, false) == 0,
              "Native magic resistance also turns magical damage without an added effect");
    }
    for (const int number : {315, 324})
    {
        check(damage(number, 0, true) < damage(number, 0, false),
              "Native fire resistance counts each delayed-blast and meteor damage die");
        check(damage(number, 0, false, 254) == 0 && damage(number, 0, false, 250) > 0,
              "A successful native save under cold Fire Shield negates the fire blast");
    }
}

} // namespace

void run_later_spells_tests()
{
    a_fight_without_attacks_ends_after_15_rounds();
    each_game_storms_by_its_own_element();
    native_blasts_respect_defenses();
    native_untriggered_aurak_generator_stays_passive();
    native_enchanted_auraks_keep_their_native_damage();
    the_computer_passes_over_an_enemy_nothing_hurts();
    native_final_aurak_forms_follow_their_shapes();
    native_frenzy_burns_only_the_other_side_with_fire();
    native_free_action_counters_its_shipped_spells();
    treasures_weather_slows_a_fight();
    a_weaker_casting_leaves_the_stronger();
    native_stinking_cloud_uses_its_actual_dispatch_context();
    a_lovers_kills_move_the_others_love();
    a_fallen_lover_frenzies_the_other();
    love_moves_attack_rolls();
}

} // namespace combat_tests
