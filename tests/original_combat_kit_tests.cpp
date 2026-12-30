// Original rules combat, Unlimited Adventures, Krynn and the Dark Queen.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

// Exercise the kit's range coefficients through legal commands and validation.
// The published kit tables differ from spelltab.c for several of these spells.
void kit_spell_ranges()
{
    using original::ClassSlot;

    struct Boundary
    {
        int native_spell, squares;
        bool ground;
    };

    constexpr auto kit = GoldBoxGame::unlimited_adventures;
    for (const auto [native, squares, ground] : {Boundary{36, 1, false},
                                                 {47, 30, true},
                                                 {55, 29, true},
                                                 {83, 60, true},
                                                 {86, 20, false},
                                                 {87, 20, true},
                                                 {94, 10, false},
                                                 {100, 3, false}})
    {
        const int number = original::canonical_spell(native, kit);
        const auto slot = native == 36 ? ClassSlot::cleric : ClassSlot::magic_user;
        auto target = victim(120);
        target.saving_throws.fill(100);
        auto fight = arrange({{"Caster", rules::Side::party, {0, 2}, caster(slot, 5, {number})},
                              {"Within", rules::Side::opposition, {squares, 2}, target},
                              {"Beyond", rules::Side::opposition, {squares + 1, 2}, target}},
                             77, {}, 100, kit, false, false,
                             [](rules::Encounter &encounter)
                             {
                                 encounter.battlefield = {
                                     64, 5, std::vector<rules::Terrain>(320, rules::Terrain::open)};
                             });
        auto &session = *fight.session;
        until_turn_of(session, "Caster");
        const auto cast = cast_command(session, number);
        check(cast && session.submit(*cast), "Cast kit spell " + std::to_string(native));
        until_turn_of(session, "Caster");
        auto limit = ground ? aim_at_cell(session, {squares, 2}) : aim_at(session, "Within");
        auto beyond = ground ? aim_at_cell(session, {squares + 1, 2}) : aim_at(session, "Beyond");
        check(limit && !beyond, "Native kit aim boundary for " + std::to_string(native));
        auto forged = *limit;
        forged.destination = {squares + 1, 2};
        if (!ground)
        {
            forged.target = 3;
        }
        const auto before = session.save();
        check(!session.submit(forged) && before == session.save(),
              "Reject aim beyond the kit range");
        check(session.submit(*limit), "Accept the last square in range");
        if (native == 100)
        {
            const auto restored = fight.module->restore(session.save());
            const auto state = restored->snapshot();
            const auto numbers =
                original::Combatant::decode(view_of(state, "Within").persistent.resources);
            check(numbers && std::ranges::any_of(numbers->effects,
                                                 [](const auto &effect)
                                                 {
                                                     return effect.code == 36 &&
                                                            effect.minutes == 15;
                                                 }),
                  "Mage Bestow Curse lasts three rounds per level through save and reload");
        }
    }
    const auto *cleric = original::spell(original::canonical_spell(44, kit), kit);
    const auto *other_mage = original::spell(200, GoldBoxGame::curse_of_the_azure_bonds);
    check(cleric && cleric->range_fixed == 255 && cleric->minutes_per_level == 10 && other_mage &&
              other_mage->range_fixed == 0 && other_mage->minutes_per_level == 10,
          "The kit cleric and the earlier mage retain their own Bestow Curse");
    const auto *earlier_fireball = original::spell(47, GoldBoxGame::pool_of_radiance);
    check(earlier_fireball && earlier_fireball->range_per_level == 1,
          "Pool keeps its Fireball range");
}

void kit_charm_person_expires()
{
    using original::ClassSlot;
    for (const int level : {1, 3})
    {
        auto bandit = victim(50);
        bandit.traits = original::trait::person | original::trait::mammal;
        bandit.saving_throws.fill(100);
        auto fight = arrange(
            {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, level, {10})},
             {"Bandit", rules::Side::opposition, {3, 3}, bandit},
             {"Guard", rules::Side::opposition, {7, 7}, victim(1000)},
             {"Fighter", rules::Side::party, {6, 7}, victim(1000)}},
            83, {}, 100, GoldBoxGame::unlimited_adventures);
        auto &session = *fight.session;
        until_turn_of(session, "Mage");
        check(session.submit(*cast_command(session, 10)), "The kit mage casts Charm Person");
        until_turn_of(session, "Mage");
        const auto round = session.snapshot().round;
        check(session.submit(*aim_at(session, "Bandit")), "Charm is aimed at the bandit");
        const auto expires = round + 60 * (level + 1);
        for (;;)
        {
            const auto state = session.snapshot();
            const auto &target = view_of(state, "Bandit");
            if (state.round == expires)
            {
                check(target.side == rules::Side::opposition,
                      "The bandit returns to its own side at expiry");
                break;
            }
            check(state.round < expires && target.side == rules::Side::party,
                  "The bandit remains charmed until the native timer expires");
            const auto numbers = original::Combatant::decode(target.persistent.resources);
            check(numbers && std::ranges::any_of(numbers->effects,
                                                 [&](const auto &e)
                                                 {
                                                     return e.code == 11 &&
                                                            e.minutes == static_cast<int>(
                                                                             expires - state.round);
                                                 }),
                  "The charm timer counts each combat round");
            // A hit or miss restarts the kit's fifteen-round inactivity timer.
            const auto strike = actor_name(session) == "Fighter" && state.round % 10 == 0
                                    ? offered(session, "melee", "Guard")
                                    : std::nullopt;
            check(session.submit(strike ? *strike : order(session, "end")),
                  "Advance the fight to the next turn");
        }
    }
}

void late_power_words_and_harm()
{
    using original::ClassSlot;
    for (const auto game :
         {GoldBoxGame::pools_of_darkness, GoldBoxGame::treasures_of_the_savage_frontier,
          GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::unlimited_adventures})
    {
        for (const int hp : {10, 11, 60, 61})
        {
            auto foe = victim(hp);
            const int strength = game == GoldBoxGame::dark_queen_of_krynn ? 4 * 32 + 8 : 4;
            foe.effects = {{28, 20, strength, false}};
            auto fight = arrange(
                {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 20, {325})},
                 {"Images", rules::Side::opposition, {3, 3}, foe},
                 {"Guard", rules::Side::opposition, {7, 7}, victim(100)}},
                83, {}, 100, game);
            auto &session = *fight.session;
            // The forecast estimates a foe's HP from its Hit Dice. A one-HD
            // foe qualifies for the group regardless of its images.
            const auto outlook = session.area_outlook(1, 325, {3, 3});
            check(outlook && outlook_for(*outlook, 2).loss.front() == 0.0,
                  "Images do not protect the estimated eligible target in the forecast");
            cast_now(session, "Mage", 325,
                     [&]
                     {
                         return aim_at_cell(session, {3, 3});
                     });
            const auto state = session.snapshot();
            check(view_of(state, "Images").dead == (hp <= 60),
                  "Power Word Kill bypasses images in both HP bands");
            const auto numbers =
                original::Combatant::decode(view_of(state, "Images").persistent.resources);
            check(numbers && std::ranges::any_of(numbers->effects,
                                                 [&](const auto &effect)
                                                 {
                                                     return effect.code == 28 &&
                                                            effect.strength == strength;
                                                 }),
                  "The bypass leaves all images in place");
        }
        for (const int hp : {50, 51, 100, 101})
        {
            auto fight = arrange(
                {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 14, {323})},
                 {"Foe", rules::Side::opposition, {3, 3}, victim(hp)},
                 {"Guard", rules::Side::opposition, {7, 7}, victim(100)}},
                83, {}, 100, game);
            auto &session = *fight.session;
            cast_now(session, "Mage", 323,
                     [&]
                     {
                         return aim_at_cell(session, {3, 3});
                     });
            auto restored = fight.module->restore(session.save());
            const auto state = restored->snapshot();
            const auto numbers =
                original::Combatant::decode(view_of(state, "Foe").persistent.resources);
            check(numbers.has_value(), "Read the victim after restoring the spell");
            const auto node = std::ranges::find(numbers->effects, 33, &original::Effect::code);
            check((node != numbers->effects.end()) == (hp <= 100),
                  "Power Word Blind honors its HP limit");
            if (hp <= 100)
            {
                check(node->minutes == 0, "Both HP bands store lasting blindness");
            }
        }
        int minimum_at_four = 4;
        for (const int hp : {1, 2, 3, 4, 5})
        {
            for (const int seed : {11, 23, 35, 47})
            {
                auto fight = arrange(
                    {{"Priest", rules::Side::party, {2, 3}, caster(ClassSlot::cleric, 12, {256})},
                     {"Foe", rules::Side::opposition, {3, 3}, victim(hp)}},
                    seed, {}, 100, game);
                auto &session = *fight.session;
                cast_now(session, "Priest", 256,
                         [&]
                         {
                             return aim_at(session, "Foe");
                         });
                const auto state = session.snapshot();
                const auto &foe = view_of(state, "Foe");
                const auto numbers = original::Combatant::decode(foe.persistent.resources);
                check(numbers && std::ranges::find(numbers->effects, 34, &original::Effect::code) !=
                                     numbers->effects.end(),
                      "Harm applies disease even to a low-HP target");
                if (game == GoldBoxGame::dark_queen_of_krynn ||
                    game == GoldBoxGame::unlimited_adventures)
                {
                    check(hp > 4 || foe.hit_points == hp,
                          "The C engines skip Harm's damage below five HP");
                }
                check(foe.hit_points >= 1 && foe.hit_points <= std::min(hp, 4),
                      "Harm leaves the target alive");
                if (hp == 4)
                {
                    minimum_at_four = std::min(minimum_at_four, foe.hit_points);
                }
            }
        }
        if (game == GoldBoxGame::pools_of_darkness ||
            game == GoldBoxGame::treasures_of_the_savage_frontier)
        {
            check(minimum_at_four < 4, "VGA Harm still rolls damage at four HP");
        }
    }
}

// The later DOS engines divide the range of spell 125 by four, before
// raising a zero range to one for aimed spells. The area of the burst is separate.
void power_word_kill_range()
{
    using original::ClassSlot;
    for (const auto game :
         {GoldBoxGame::pools_of_darkness, GoldBoxGame::treasures_of_the_savage_frontier,
          GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::unlimited_adventures})
    {
        for (const int level : {3, 19, 20, 21})
        {
            const int range = std::max(1, level / 4);
            auto fight = arrange(
                {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, level, {325})},
                 {"Guard", rules::Side::opposition, {7, 7}, victim(100)}},
                301, {}, 100, game);
            auto &session = *fight.session;
            cast_now(session, "Mage", 325,
                     [&]
                     {
                         const auto limit = aim_at_cell(session, {range, 3});
                         check(limit.has_value(), "Power Word Kill reaches the native range limit");
                         const rules::Cell beyond{range + 1, 3};
                         check(session.area_outlook(1, 325, {range, 3}).has_value() &&
                                   !session.area_outlook(1, 325, beyond),
                               "Power Word Kill forecasts stop at the legal aim limit");
                         check(!aim_at_cell(session, beyond),
                               "The first square beyond the limit is absent");
                         auto invalid = *limit;
                         invalid.destination = beyond;
                         const auto before = session.save();
                         check(!session.submit(invalid) && session.save() == before,
                               "An out-of-range Power Word Kill leaves the pending cast intact");
                         return limit;
                     });
        }
    }
}

void late_globe_protects_its_caster()
{
    using original::ClassSlot;
    for (const auto game :
         {GoldBoxGame::pools_of_darkness, GoldBoxGame::treasures_of_the_savage_frontier,
          GoldBoxGame::unlimited_adventures})
    {
        const auto *globe = original::spell(original::canonical_spell(112, game), game);
        check(globe && globe->area == 0 && globe->camp_target == 1,
              "The full Globe targets its caster in battle and camp");
        auto fight =
            arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 12, {312})},
                     {"Ally", rules::Side::party, {1, 3}, victim(50)},
                     {"Guard", rules::Side::opposition, {7, 7}, victim(100)}},
                    301, {}, 100, game);
        auto &session = *fight.session;
        until_turn_of(session, "Mage");
        const auto cmd = cast_command(session, 312);
        check(cmd && session.submit(*cmd), "The mage casts the full Globe");
        const auto state = session.snapshot();
        for (const auto &actor : state.combatants)
        {
            const auto numbers = original::Combatant::decode(actor.persistent.resources);
            check(numbers.has_value(), "Read the actor after casting Globe");
            const auto effect = std::ranges::find(numbers->effects, 457, &original::Effect::code);
            check((effect != numbers->effects.end()) == (actor.name == "Mage"),
                  "Only the mage gains the Globe, without an aiming prompt");
        }
    }
}

// One of the kit's own effects (docs/PROJECT-REFERENCE.md, Monsters' effects), at its
// code past the kit's (kit_effect_offset).
original::Effect kit_effect(int code, int strength = 0)
{
    return {code + original::kit_effect_offset, 0, strength, false};
}

constexpr auto kit_game = GoldBoxGame::unlimited_adventures;

// The kit's defenses against blows (effects.c): half from a weapon below +3
// or +4 (80, 81); nothing from one below +2, nor from bare blows but a
// monster's of 7 Hit Dice (125); nothing from any blow (193).
void the_kits_defenses_weigh_the_blow()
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
        c.effects.push_back(kit_effect(code));
        return c;
    };
    const auto plus = [](int magic)
    {
        return original::StrikingItem{magic, false, 0};
    };
    check(first_hit(hitter(plus(2), 7, 1), defended(80), kit_game) == 5 &&
              first_hit(hitter(plus(3), 7, 1), defended(80), kit_game) == 10 &&
              first_hit(hitter(std::nullopt, 0, 1), defended(80), kit_game) == 10,
          "A rakshasa takes half from a weapon below +3, and claws whole");
    check(first_hit(hitter(plus(3), 7, 1), defended(81), kit_game) == 5 &&
              first_hit(hitter(plus(4), 7, 1), defended(81), kit_game) == 10,
          "A rakshasa rukh takes half from one below +4");
    check(first_hit(hitter(plus(1), 7, 1), defended(125), kit_game) == 0 &&
              first_hit(hitter(plus(2), 7, 1), defended(125), kit_game) == 10,
          "An elemental takes nothing from a weapon below +2");
    check(first_hit(hitter(std::nullopt, 0, 6), defended(125), kit_game) == 0 &&
              first_hit(hitter(std::nullopt, 0, 7), defended(125), kit_game) == 10 &&
              first_hit(hitter(std::nullopt, 7, 9), defended(125), kit_game) == 0,
          "Nor from bare blows but a monster's of 7 Hit Dice or more");
    check(first_hit(hitter(plus(5), 7, 1), defended(193), kit_game) == 0 &&
              first_hit(hitter(std::nullopt, 0, 20), defended(193), kit_game) == 0,
          "A black pudding takes nothing from any blow");
}

// The kit's defenses against spells (effects.c): a rakshasa shrugs off every
// spell below the eighth level (40); a mummy takes 1 more a die of magical
// fire (168), an efreeti 1 less, never under 1 a die (219); an otyugh takes
// no disease (76).
void the_kits_defenses_weigh_the_spell()
{
    using original::ClassSlot;
    auto mummy = victim(100), efreeti = victim(100), rakshasa = victim(100);
    mummy.effects.push_back(kit_effect(168));
    efreeti.effects.push_back(kit_effect(219));
    rakshasa.effects.push_back(kit_effect(40));
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {47})},
                 {"Plain", rules::Side::opposition, {6, 5}, victim(100)},
                 {"Mummy", rules::Side::opposition, {5, 5}, mummy},
                 {"Efreeti", rules::Side::opposition, {6, 4}, efreeti},
                 {"Rakshasa", rules::Side::opposition, {5, 4}, rakshasa}},
                105, {}, 100, kit_game);
    auto &session = *fight.session;
    cast_now(session, "Mage", 47,
             [&]
             {
                 return aim_at_cell(session, {6, 5});
             });
    const auto state = session.snapshot();
    const auto lost = [&](std::string_view name)
    {
        return 100 - view_of(state, name).hit_points;
    };
    check(lost("Plain") >= 5 && lost("Mummy") == lost("Plain") + 5,
          "The fireball's 5 dice burn a mummy 5 more");
    check(lost("Efreeti") == std::max(lost("Plain") - 5, 5),
          "And an efreeti 5 less, never under 1 a die");
    check(lost("Rakshasa") == 0, "A rakshasa takes no harm from a spell below the eighth level");

    auto held = arrange({{"Cleric", rules::Side::party, {0, 3}, caster(ClassSlot::cleric, 3, {23})},
                         {"Rakshasa", rules::Side::opposition, {4, 3}, rakshasa}},
                        101, {}, 100, kit_game);
    cast_now(*held.session, "Cleric", 23,
             [&]
             {
                 return aim_at(*held.session, "Rakshasa");
             });
    held.session->submit(order(*held.session, "aim_done"));
    check(view_of(held.session->snapshot(), "Rakshasa").status.empty(),
          "Nor is it held by Hold Person");

    auto otyugh = victim(100);
    otyugh.effects.push_back(kit_effect(76));
    auto healer = caster(ClassSlot::cleric, 5, {40, 40});
    healer.thac0 = -20;
    auto sick = arrange({{"Cleric", rules::Side::party, {3, 3}, healer},
                         {"Otyugh", rules::Side::opposition, {4, 3}, otyugh},
                         {"Plain", rules::Side::opposition, {3, 4}, victim(100)}},
                        107, {}, 100, kit_game);
    const auto diseased = [&](std::string_view name)
    {
        cast_now(*sick.session, "Cleric", 40,
                 [&]
                 {
                     return aim_at(*sick.session, name);
                 });
        const auto left = left_by_fight(*sick.session, name);
        return std::ranges::find(left.effects, 34, &original::Effect::code) != left.effects.end();
    };
    check(diseased("Plain") && !diseased("Otyugh"),
          "Cause Disease takes hold, but not on an otyugh");
}

// The kit's monsters at their turns (effects.c and fxcombat.c): a vampire
// meets a gaze unharmed (126); a ghast's stench leaves an enemy beside it
// that fails its save 2 worse at its attacks for the round (137, the kit's
// 148); a bulette strikes 4 times with its second attack, or 8 (99).
void the_kits_monsters_act_as_the_kit_has_them()
{
    const auto gaze_at = [](const original::Combatant &numbers)
    {
        auto fight =
            arrange({{"Fighter", rules::Side::party, {0, 3}, numbers},
                     {"Basilisk", rules::Side::opposition, {6, 3}, special({{458, 0, 0, false}})}},
                    249, {}, 100, kit_game);
        until_turn_of(*fight.session, "Basilisk");
        fight.session->submit(order(*fight.session, "quick"));
        return fight;
    };
    auto vampire = victim();
    vampire.effects.push_back(kit_effect(126));
    auto stoned = gaze_at(victim());
    auto spared = gaze_at(vampire);
    check(view_of(stoned.session->snapshot(), "Fighter").status == "stoned" &&
              logged(*spared.session, "{name} gazes.") == 1 &&
              view_of(spared.session->snapshot(), "Fighter").status.empty(),
          "A gaze that stones another leaves a vampire as it was");

    const int sick = kit_effect(148).code;
    auto stench = arrange({{"Fighter", rules::Side::party, {3, 3}, victim()},
                           {"Ghast", rules::Side::opposition, {4, 3}, special({kit_effect(137)})}},
                          251, {}, 100, kit_game);
    until_turn_of(*stench.session, "Ghast");
    const auto fighter = left_by_fight(*stench.session, "Fighter");
    const auto ghast = left_by_fight(*stench.session, "Ghast");
    check(logged(*stench.session, "{name} emits an evil stench.") == 1 &&
              logged(*stench.session, "{name} is sickened.") == 1 &&
              std::ranges::find(fighter.effects, sick, &original::Effect::code) !=
                  fighter.effects.end(),
          "The ghast's stench sickens the fighter beside it");
    check(std::ranges::find(ghast.effects, sick, &original::Effect::code) == ghast.effects.end(),
          "The ghast itself strikes as well as ever");

    auto flurry = arrange({{"Fighter", rules::Side::party, {3, 3}, victim()},
                           {"Bulette",
                            rules::Side::opposition,
                            {4, 3},
                            monster({0, 0, 0, 0}, {2, 1, 1, 0}, {kit_effect(99)})}},
                          253, {}, 100, kit_game);
    until_turn_of(*flurry.session, "Bulette");
    flurry.session->submit(order(*flurry.session, "melee", "Fighter"));
    const int attacks = logged(*flurry.session, "{attacker} hits {name} for {damage}.", "Bulette") +
                        logged(*flurry.session, "{attacker} misses {name}.", "Bulette");
    check(attacks == 4 || attacks == 8, "A bulette strikes 4 or 8 times with its second attack");
}

// The kit's breath (fxcombat.c and effects.c): a green dragon breathes poison
// three times a fight, its maximum Hit Points or half saved (90); a gorgon
// four times, turning to stone what fails its save (195).
void the_kits_monsters_breathe()
{
    const auto never = []
    {
        return false;
    };
    auto poison =
        arrange({{"Fighter", rules::Side::party, {3, 3}, victim(500)},
                 {"Dragon", rules::Side::opposition, {5, 3}, special({kit_effect(90, 255)}, 40)}},
                257, {}, 100, kit_game);
    ai_plays(*poison.session, "Dragon", never, 8);
    const int lost = 500 - view_of(poison.session->snapshot(), "Fighter").hit_points;
    check(logged(*poison.session, "{name} breathes poison.") == 3 && lost >= 60,
          "A green dragon breathes poison three times, 40 or 20 each, and no more");

    const auto gorgon = special({kit_effect(195, 255)}, 36);
    auto stone = arrange({{"Fighter", rules::Side::party, {1, 3}, victim(500)},
                          {"Gorgon", rules::Side::opposition, {5, 3}, gorgon}},
                         259, {}, 100, kit_game);
    until_turn_of(*stone.session, "Gorgon");
    stone.session->submit(order(*stone.session, "quick"));
    check(logged(*stone.session, "{name} breathes.") == 1 &&
              view_of(stone.session->snapshot(), "Fighter").status == "stoned",
          "A gorgon's breath turns the fighter to stone");
    auto sure = victim(500);
    sure.saving_throws = {2, 2, 2, 2, 2};
    auto breaths = arrange({{"Fighter", rules::Side::party, {1, 3}, sure},
                            {"Gorgon", rules::Side::opposition, {5, 3}, gorgon}},
                           259, {}, 100, kit_game);
    ai_plays(*breaths.session, "Gorgon", never, 10);
    check(logged(*breaths.session, "{name} breathes.") == 4, "Four breaths a fight, and no more");
}

// The kit's blue dragon breathes as Pools of Darkness's does (its 91, the
// fight's 561; fxcombat.c, fx_lightning_breath): three a fight, at an enemy
// its Lightning Bolt would be aimed at, its maximum Hit Points to the aim and
// along a bolt of 9 squares past it, never at one immune to electricity.
void the_kits_blue_dragon_breathes_lightning()
{
    const auto blue = original::canonical_effect(91, kit_game);
    check(blue == 561, "The kit's 91 is Pools of Darkness's blue dragon's breath");
    const auto dragon = special({{blue, 0, 255, false}}, 40);
    const auto wide = [](rules::Encounter &encounter)
    {
        encounter.battlefield = {16, 8, std::vector<rules::Terrain>(128, rules::Terrain::open)};
    };
    auto bolt = arrange({{"Fighter", rules::Side::party, {2, 3}, victim(500)},
                         {"Dragon", rules::Side::opposition, {0, 3}, dragon},
                         {"Ninth", rules::Side::opposition, {11, 3}, victim(500)},
                         {"Tenth", rules::Side::opposition, {12, 3}, victim(500)}},
                        263, {}, 100, kit_game, false, false, wide);
    until_turn_of(*bolt.session, "Dragon");
    bolt.session->submit(order(*bolt.session, "quick"));
    const auto hit_points = [&](std::string_view name)
    {
        return view_of(bolt.session->snapshot(), name).hit_points;
    };
    check(logged(*bolt.session, "{name} breathes.") == 1 && hit_points("Fighter") == 460 &&
              hit_points("Ninth") == 460 && hit_points("Tenth") == 500,
          "The blue dragon's bolt runs 9 squares past its aim, its own side's in it too");

    const auto never = []
    {
        return false;
    };
    auto breaths = arrange({{"Fighter", rules::Side::party, {2, 3}, victim(5000)},
                            {"Dragon", rules::Side::opposition, {5, 3}, dragon}},
                           265, {}, 100, kit_game);
    ai_plays(*breaths.session, "Dragon", never, 8);
    check(logged(*breaths.session, "{name} breathes.") == 3,
          "The kit's blue dragon breathes three times a fight, and no more");

    auto grounded = victim(5000);
    grounded.effects.push_back({335, 0, 0, false});
    auto spared = arrange({{"Fighter", rules::Side::party, {2, 3}, grounded},
                           {"Dragon", rules::Side::opposition, {5, 3}, dragon}},
                          265, {}, 100, kit_game);
    ai_plays(*spared.session, "Dragon", never, 3);
    check(logged(*spared.session, "{name} breathes.") == 0,
          "It never breathes at one immune to electricity");
}

// The kit's beholder's eyes (its 117; cbaction.c, eye_rays): up to four a
// turn at the enemy it locks onto, each once a turn, a ray within its
// distance: disintegration within 2 squares, stone within 3, death within 4,
// a wound within 5, then its spells.
void the_kits_beholder_fires_its_rays()
{
    const auto eyes = original::canonical_effect(117, kit_game);
    check(eyes == 717, "The kit's 117 is its own");
    const auto beholder = special({{eyes, 0, 255, false}}, 60);
    auto near = arrange({{"Fighter", rules::Side::party, {2, 3}, victim(500)},
                         {"Beholder", rules::Side::opposition, {0, 3}, beholder}},
                        265, {}, 100, kit_game);
    until_turn_of(*near.session, "Beholder");
    near.session->submit(order(*near.session, "quick"));
    check(logged(*near.session, "{name} fires a disintegrating ray.") == 1 &&
              view_of(near.session->snapshot(), "Fighter").status == "gone",
          "Within 2 squares its first ray disintegrates one that fails its save");

    auto sure = victim(500);
    sure.saving_throws = {2, 2, 2, 2, 2};
    auto far = arrange({{"Fighter", rules::Side::party, {3, 3}, sure},
                        {"Beholder", rules::Side::opposition, {0, 3}, beholder}},
                       269, {}, 100, kit_game);
    until_turn_of(*far.session, "Beholder");
    far.session->submit(order(*far.session, "quick"));
    const auto fired = [&](std::string_view ray)
    {
        return logged(*far.session, std::string("{name} fires a ") + std::string(ray) + " ray.");
    };
    check(fired("disintegrating") == 0 && fired("petrifying") == 1 && fired("death") == 1 &&
              fired("wounding") == 1 &&
              view_of(far.session->snapshot(), "Fighter").hit_points < 500,
          "At 3 squares it fires the stone, death and wounding rays, each once");
    until_turn_of(*far.session, "Beholder");
    far.session->submit(order(*far.session, "quick"));
    check(fired("petrifying") == 2 && fired("death") == 2, "Its rays fire again at its next turn");
}

// The kit's mummy rots its victim (its 170; effects.c, fx_disease_touch): no
// healing for 10 days (the fight's 50) and 1d6 months of rot, its strength
// the months by 32s, once; the months pass outside the fight.
void the_kits_mummy_rots()
{
    const auto touch = original::canonical_effect(170, kit_game);
    check(touch == 770, "The kit's 170 is its own");
    const auto mummy = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {{touch, 0, 255, false}});
    const auto rotted = [](const rules::CombatSession &session)
    {
        return logged(session, "{name} is diseased.") > 0;
    };
    auto fight = attack_until(mummy, victim(), rotted, 47, kit_game);
    const auto left = left_by_fight(*fight.session, "Victim");
    const auto lasting = [&](int code)
    {
        return std::ranges::find(left.effects, code, &original::Effect::code);
    };
    const auto rot = lasting(original::kit_rotting);
    check(rotted(*fight.session) && lasting(50) != left.effects.end() &&
              lasting(50)->minutes == 14400 && rot != left.effects.end() && rot->minutes == 43200 &&
              rot->strength % 32 == 31 && rot->strength / 32 >= 1 && rot->strength / 32 <= 6,
          "The kit's mummy's touch rots for 1d6 months, without healing for 10 days");
    auto again = attack_until(
        mummy, victim(),
        [](const rules::CombatSession &session)
        {
            return session.snapshot().round > 8;
        },
        47, kit_game);
    check(logged(*again.session, "{name} is diseased.") == 1, "It rots its victim once");
}

// The kit's items' effects while readied (docs/PROJECT-REFERENCE.md, Items' special
// effects): a vorpal blade beheads with a blow of a natural 17 or more but a
// creature proof against it (115); a giant-slaying sword strikes its quarry
// 1 better for 6d6 (75); a ring of fire resistance takes 2 a die off magical
// fire, never under 1 a die (61); boots of speed double movement (74).
void the_kits_items_strike_as_the_kit_has_them()
{
    const auto wielder = [](int code)
    {
        return monster({2, 1, 1, 0}, {0, 0, 0, 0}, {kit_effect(code)});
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
            53, kit_game);
    };
    const auto blade = beheading(0);
    check(logged(*blade.session, "{name} is beheaded.") == 1 &&
              logged(*blade.session, "{attacker} hits {name} for {damage}.", "Attacker") > 1,
          "A vorpal blade beheads with the kit's critical hit, not with every blow");
    const auto proof = beheading(original::trait::beheading_proof);
    check(logged(*proof.session, "{name} is beheaded.") == 0 &&
              logged(*proof.session, "{attacker} hits {name} for {damage}.", "Attacker") > 20,
          "Never one proof against it");
    const int bane = first_hit(wielder(75), target_of(original::trait::giant_bane), kit_game);
    check(bane >= 6 && bane <= 36 && first_hit(wielder(75), target_of(0), kit_game) == 1,
          "A giant-slaying sword strikes its quarry for 6d6, others as it would");

    using original::ClassSlot;
    auto ringed = victim(100);
    ringed.effects.push_back(kit_effect(61));
    auto burning =
        arrange({{"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {47})},
                 {"Plain", rules::Side::opposition, {6, 5}, victim(100)},
                 {"Ringed", rules::Side::opposition, {5, 5}, ringed}},
                105, {}, 100, kit_game);
    cast_now(*burning.session, "Mage", 47,
             [&]
             {
                 return aim_at_cell(*burning.session, {6, 5});
             });
    const auto state = burning.session->snapshot();
    const int plain = 100 - view_of(state, "Plain").hit_points;
    check(plain >= 5 && 100 - view_of(state, "Ringed").hit_points == std::max(plain - 10, 5),
          "A ring of fire resistance takes 2 a die off the fireball's 5");

    auto booted = creature(30, 0);
    booted.movement = 6;
    booted.effects.push_back(kit_effect(74));
    auto walker = creature(30, 0);
    walker.movement = 6;
    auto walking = arrange({{"Booted", rules::Side::party, {0, 0}, booted},
                            {"Walker", rules::Side::party, {0, 2}, walker},
                            {"Foe", rules::Side::opposition, {7, 7}, creature(30, 0)}},
                           61, {}, 100, kit_game);
    const auto feet = [&](std::string_view name)
    {
        until_turn_of(*walking.session, name);
        return view_of(walking.session->snapshot(), name).movement_feet;
    };
    const int booted_feet = feet("Booted");
    check(booted_feet == 2 * feet("Walker"), "Boots of speed double their wearer's movement");
}

// Secret's ring of fire resistance (its 61, EffRingFireRes) as the kit's:
// 2 a die off magical fire, never under 1 a die; no harm at all from a hell
// hound's ordinary fire. Treasures' lets small fire reach 0 on the way: a
// 1d6 fireball's 1 or 2 burns its wearer for nothing, where Secret's leaves 1.
// Pools of Darkness's and Gateway's ring is the same effect.
void the_ring_of_fire_resistance_guards_its_wearer()
{
    using original::ClassSlot;
    const auto ring = [](GoldBoxGame game)
    {
        return original::Effect{original::canonical_effect(61, game), 0, 255, true};
    };
    for (const auto game :
         {GoldBoxGame::pools_of_darkness, GoldBoxGame::gateway_to_the_savage_frontier,
          GoldBoxGame::treasures_of_the_savage_frontier})
    {
        check(ring(game).code == ring(secret_game).code,
              std::string(opengold::game_title(game)) + "'s ring is Secret's");
    }
    // Plain and ringed burn in one fireball of `level` dice; neither saves
    // but on a natural 20, the ring's 4 better too.
    const auto burned = [&](GoldBoxGame game, int level, std::uint64_t seed)
    {
        auto plain = victim(100);
        plain.saving_throws = {25, 25, 25, 25, 25};
        auto ringed = plain;
        ringed.effects.push_back(ring(game));
        auto burning = arrange(
            {{"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, level, {47})},
             {"Plain", rules::Side::opposition, {6, 5}, plain},
             {"Ringed", rules::Side::opposition, {5, 5}, ringed}},
            seed, {}, 100, game);
        cast_now(*burning.session, "Mage", 47,
                 [&]
                 {
                     return aim_at_cell(*burning.session, {6, 5});
                 });
        const auto state = burning.session->snapshot();
        return std::pair{100 - view_of(state, "Plain").hit_points,
                         100 - view_of(state, "Ringed").hit_points};
    };
    const auto [plain, ringed] = burned(secret_game, 5, 105);
    check(plain >= 5 && ringed == std::max(plain - 10, 5),
          "Secret's ring takes 2 a die off the fireball's 5");
    // The first seed whose 1d6 fireball burns for 1 or 2, and the burns.
    const auto small_burns = [&](GoldBoxGame game)
    {
        for (std::uint64_t seed = 1; seed < 60; ++seed)
        {
            if (const auto burns = burned(game, 1, seed); burns.first <= 2)
            {
                return std::optional{burns};
            }
        }
        return std::optional<std::pair<int, int>>{};
    };
    const auto secret_small = small_burns(secret_game);
    check(secret_small && secret_small->second == 1, "Secret's ring leaves 1 of a die's 1 or 2");
    const auto treasures_small = small_burns(GoldBoxGame::treasures_of_the_savage_frontier);
    check(treasures_small && treasures_small->second == 0,
          "Treasures' ring leaves nothing of a die's 1 or 2");

    auto hound = creature(1000, 4);
    hound.effects.push_back({original::canonical_effect(80, secret_game), 0, 0, false});
    auto wearer = victim(100);
    wearer.effects.push_back(ring(secret_game));
    auto breathing = arrange_secret({{"Hound", rules::Side::opposition, {3, 3}, hound},
                                     {"Wearer", rules::Side::party, {4, 3}, wearer}},
                                    47);
    ai_plays(
        *breathing.session, "Hound",
        [&]
        {
            return logged(*breathing.session, "{name} breathes fire.") > 0;
        },
        4);
    check(logged(*breathing.session, "{name} breathes fire.") > 0 &&
              view_of(breathing.session->snapshot(), "Wearer").hit_points == 100,
          "A hell hound's ordinary fire does nothing to the ring's wearer");
}

// Secret's boots of speed leave both Armor Classes 2 better
// (EffBootsOfSpeed): with the same dice, a blow that needs an 11 against the
// bare hits more often than one that needs a 13 against the booted.
void secret_boots_of_speed_guard_their_wearer()
{
    const auto hits_on = [](bool booted)
    {
        auto attacker = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {});
        attacker.thac0 = 11;
        auto target = creature(1000, 0);
        target.armor_class = target.rear_armor_class = 0;
        if (booted)
        {
            target.effects.push_back({original::canonical_effect(74, secret_game), 0, 255, true});
        }
        const auto fight = strike_until(
            attacker, target,
            [](const rules::CombatSession &)
            {
                return false;
            },
            53, secret_game);
        return std::pair{logged(*fight.session, "{attacker} hits {name} for {damage}.", "Attacker"),
                         logged(*fight.session, "{attacker} misses {name}.", "Attacker")};
    };
    const auto [bare_hits, bare_misses] = hits_on(false);
    const auto [booted_hits, booted_misses] = hits_on(true);
    check(bare_hits + bare_misses == booted_hits + booted_misses && booted_hits < bare_hits &&
              booted_hits > 0,
          "Boots of speed turn the blows that needed an 11 or a 12");
}

void dark_queen_elemental_and_weapon_defenses()
{
    constexpr auto game = GoldBoxGame::dark_queen_of_krynn;
    const auto native = [](int code)
    {
        return original::Effect{original::canonical_effect(code, game), 0, 255, false};
    };
    auto plain_blow = monster({2, 1, 1, 9}, {0, 0, 0, 0}, {});
    plain_blow.race = 7;
    plain_blow.striker = original::StrikingItem{0, false, 0};
    auto shadow = victim(1000);
    shadow.effects.push_back(native(197));
    auto magic_blow = plain_blow;
    magic_blow.striker->plus = 1;
    check(first_hit(plain_blow, shadow, game) == 0 && first_hit(magic_blow, shadow, game) == 10,
          "A native fireshadow rejects an adjacent ordinary weapon and takes a magical blow");

    auto native_dragon = kobold_record();
    native_dragon.game = game;
    native_dragon.race = 7;
    native_dragon.target_flags = 0x80;
    native_dragon.creature_type_flags = 0x08;
    const auto dragon_numbers = original::combatant_from_record(native_dragon);
    auto dragon_target = victim(1000);
    dragon_target.traits = dragon_numbers.traits;
    auto lance = plain_blow;
    lance.effects.push_back(native(200));
    check(first_hit(lance, dragon_target, game) == 1000 &&
              first_hit(lance, victim(1000), game) == 10,
          "The native dragonlance uses current wielder HP only against immunity-bit-80 dragons");
    auto wrong_dragon_bit = native_dragon;
    wrong_dragon_bit.target_flags = 1;
    auto giant_target = victim(1000);
    giant_target.traits = original::combatant_from_record(wrong_dragon_bit).traits;
    check(first_hit(lance, giant_target, game) == 10 &&
              (dragon_numbers.traits & original::trait::ranger_foe) != 0,
          "A native giant-quarry bit is not an earlier Krynn dragon bit");
    auto mace = plain_blow;
    mace.effects.push_back(native(147));
    auto corporeal = native_dragon;
    corporeal.creature_type_flags = 0x20;
    auto disruption_target = victim(1000);
    disruption_target.traits = original::combatant_from_record(corporeal).traits;
    check(first_hit(mace, disruption_target, game) == 20,
          "Native disruption doubles its authored type-20 quarry's weapon damage");
    const auto blast = [&](int spell, int code, std::uint64_t seed)
    {
        auto defended = victim(1000);
        defended.saving_throws.fill(100);
        defended.effects.push_back(native(code));
        auto plain = victim(1000);
        plain.saving_throws.fill(100);
        auto fight = arrange({{"Mage",
                               rules::Side::party,
                               {0, 3},
                               caster(original::ClassSlot::magic_user, 12, {spell})},
                              {"Plain", rules::Side::opposition, {4, 3}, plain},
                              {"Defended", rules::Side::opposition, {3, 3}, defended}},
                             seed, {}, 100, game);
        cast_now(*fight.session, "Mage", spell,
                 [&]
                 {
                     return aim_at_cell(*fight.session, {3, 3});
                 });
        const auto state = fight.session->snapshot();
        return std::pair{1000 - view_of(state, "Plain").hit_points,
                         1000 - view_of(state, "Defended").hit_points};
    };
    const auto [cold, hurt_more] = blast(192, 192, 105);
    check(cold > 0 && hurt_more == cold + cold / 5,
          "A native bakali takes one fifth more cold damage: " + std::to_string(cold) + ", " +
              std::to_string(hurt_more));
    const auto [fire, resisted] = blast(47, 205, 105);
    check(fire > 0 && resisted == fire / 5 * 4,
          "A native disir applies its shipped fire-damage rounding: " + std::to_string(fire) +
              ", " + std::to_string(resisted));
    const auto [lightning, growth] = blast(51, 173, 105);
    check(lightning > 0 && growth == -8,
          "Native shambling-mound lightning growth is exactly eight HP: " +
              std::to_string(lightning) + ", " + std::to_string(growth));
}

// Native abilities use their own effect IDs, saving throws and durations.
void dark_queen_rays_and_touches()
{
    constexpr auto game = GoldBoxGame::dark_queen_of_krynn;
    const auto native = [](int code, int strength = 255)
    {
        return original::Effect{original::canonical_effect(code, game), 0, strength, false};
    };
    auto never_saves = victim(1000);
    never_saves.saving_throws.fill(100);
    check(native(159).code == 109 &&
              original::canonical_effect(159, GoldBoxGame::unlimited_adventures) == 117,
          "Native paralysis immunity does not borrow the kit's holy-water effect");
    for (const int code : {155, 199, 211})
    {
        auto touch = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {native(code)});
        touch.initiative_bonus = 12; // Read the duration before this round expires.
        auto fight = strike_until(
            touch, never_saves,
            [](const rules::CombatSession &session)
            {
                return view_of(session.snapshot(), "Target").status == "helpless";
            },
            53, game);
        const auto target = left_by_fight(*fight.session, "Target");
        const auto held = std::ranges::find(target.effects, 52, &original::Effect::code);
        check(held != target.effects.end(),
              "The native touch paralyzes its target: " + std::to_string(code));
        check(code == 211 ? held->minutes >= 3 && held->minutes <= 18 : held->minutes == 10,
              "The native paralysis duration is retained: " + std::to_string(code));
        auto protected_target = never_saves;
        protected_target.effects.push_back(native(159));
        auto protected_fight = strike_until(
            touch, protected_target,
            [](const rules::CombatSession &session)
            {
                return logged(session, "{attacker} hits {name} for {damage}.", "Attacker") >= 2;
            },
            53, game);
        const auto protected_left = left_by_fight(*protected_fight.session, "Target");
        check(logged(*protected_fight.session, "{attacker} hits {name} for {damage}.",
                     "Attacker") >= 2 &&
                  std::ranges::none_of(protected_left.effects,
                                       [](const auto &effect)
                                       {
                                           return effect.code == 52;
                                       }),
              "Native paralysis immunity protects even after failed saves against touch " +
                  std::to_string(code));
        auto ring_wearer = never_saves;
        ring_wearer.effects.push_back(native(150));
        auto natural_touch = strike_until(
            touch, ring_wearer,
            [](const rules::CombatSession &session)
            {
                return view_of(session.snapshot(), "Target").status == "helpless";
            },
            53, game);
        const auto ring_left = left_by_fight(*natural_touch.session, "Target");
        check(std::ranges::any_of(ring_left.effects,
                                  [](const auto &effect)
                                  {
                                      return effect.code == 52;
                                  }),
              "The native Free Action ring retains its shipped limit against natural touch " +
                  std::to_string(code));
    }
    auto venom = strike_until(
        monster({2, 1, 1, 0}, {0, 0, 0, 0}, {native(206)}), never_saves,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is crippled by venom.") > 0;
        },
        53, game);
    const auto envenomed = left_by_fight(*venom.session, "Target");
    const auto venom_left =
        std::ranges::find(envenomed.effects, native(207).code, &original::Effect::code);
    check(venom_left != envenomed.effects.end() && venom_left->minutes >= 1 &&
              venom_left->minutes <= 4,
          "Native venom lasts 1d4 minutes and survives combat handoff");
    auto squid = strike_until(
        monster({4, 1, 1, 0}, {0, 0, 0, 0}, {native(208)}), never_saves,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{attacker} constricts {name}.") > 0;
        },
        53, game);
    const auto squeezed = left_by_fight(*squid.session, "Target");
    check(logged(*squid.session, "{attacker} constricts {name}.") == 1 &&
              view_of(squid.session->snapshot(), "Target").movement_feet == 0 &&
              std::ranges::find(squeezed.effects, 213, &original::Effect::code) !=
                  squeezed.effects.end(),
          "A native squid constricts and immobilizes after two hits");
    auto fighter_record = kobold_record();
    fighter_record.game = game;
    fighter_record.race = 6;
    fighter_record.base_thac0 = 0;
    fighter_record.base_armor_class = 10;
    fighter_record.max_hit_points = fighter_record.current.hit_points_raw = 100;
    fighter_record.item_limit = 255;
    fighter_record.base_attacks[0] = {2, {1, 1, 0}};
    fighter_record.current_abilities = fighter_record.abilities = {10, 10, 10, 3, 10, 10, 0};
    std::vector<std::uint8_t> raw_weapon(63);
    raw_weapon[46] = 18;
    raw_weapon[52] = raw_weapon[57] = 1;
    const auto weapon = opengold::por::decode_items(raw_weapon)->front();
    auto raw_shield = raw_weapon;
    raw_shield[46] = 19;
    const auto shield = opengold::por::decode_items(raw_shield)->front();
    opengold::por::ItemTemplate weapon_type;
    weapon_type.worn_location = 0;
    weapon_type.hands = 1;
    weapon_type.class_restrictions = 255;
    weapon_type.small_medium_damage = weapon_type.large_damage = {1, 1, 2};
    opengold::por::ItemTemplate shield_type;
    shield_type.worn_location = 1;
    shield_type.hands = 1;
    shield_type.class_restrictions = 255;
    const std::array<original::CarriedItem, 2> gear{{{weapon, weapon_type}, {shield, shield_type}}};
    auto baaz = never_saves;
    baaz.effects.push_back(native(187));
    std::vector<opengold::por::ItemTemplate> weapon_types(20);
    weapon_types[18] = weapon_type;
    weapon_types[19] = shield_type;
    auto disarm = arrange(
        {{"Attacker",
          rules::Side::party,
          {3, 3},
          original::combatant_from_record(fighter_record, gear)},
         {"Target", rules::Side::opposition, {4, 3}, baaz}},
        53, {}, 100, game, false, false,
        [&](rules::Encounter &encounter)
        {
            auto &hero = encounter.participants.front();
            hero.character_record = original::encode_fight_record(fighter_record);
            hero.inventory.push_back({7, opengold::por::original_item_key(weapon), 1, 0, "Weapon"});
            hero.inventory.push_back({8, opengold::por::original_item_key(shield), 1, 1, "Shield"});
        },
        weapon_types);
    const auto equipped = view_of(disarm.session->snapshot(), "Attacker");
    check(equipped.weapon_in_hand == opengold::por::original_item_key(weapon) &&
              !equipped.shield_off,
          "The battlefield appearance has both the readied weapon and shield");
    play_until(
        *disarm.session,
        [&](const std::string &actor)
        {
            return actor == "Attacker" ? order(*disarm.session, "melee", "Target")
                                       : order(*disarm.session, "end");
        },
        [&]
        {
            return logged(*disarm.session, "{name} loses a weapon.") > 0;
        });
    check(logged(*disarm.session, "{name} loses a weapon.") == 1 &&
              view_of(disarm.session->snapshot(), "Target").hit_points > 0,
          "A living enchanted Baaz disarms an actual equipped weapon on a divisible-by-three blow");
    check(std::ranges::any_of(disarm.session->snapshot().log_entries,
                              [](const rules::LogEntry &entry)
                              {
                                  const auto &args = entry.message.arguments;
                                  const auto weapon = std::ranges::find(
                                      args, "weapon_used", &rules::MessageArgument::name);
                                  return entry.message.source ==
                                             "{attacker} hits {name} for {damage}." &&
                                         weapon != args.end() && weapon->value == "Weapon";
                              }),
          "The hit carries the weapon that landed it, even when that blow disarms the attacker");
    const auto disarmed = view_of(disarm.session->snapshot(), "Attacker");
    check(disarmed.weapon_in_hand.empty() && !disarmed.shield_off,
          "The battlefield appearance is empty-handed with its shield after disarming");
    until_turn_of(*disarm.session, "Attacker");
    check(std::ranges::none_of(disarm.session->legal_commands(),
                               [](const rules::Command &command)
                               {
                                   return command.verb == "ready";
                               }),
          "The dropped weapon cannot be readied again during the fight");
    check(
        first_hit(monster({2, 1, 1, 9}, {0, 0, 0, 0}, {native(211)}), never_saves, game) == 10,
        "The anemone's shipped post-hit poison roll does not retroactively add another damage die");
    auto burning = strike_until(
        monster({2, 1, 1, 0}, {0, 0, 0, 0}, {native(201)}), never_saves,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is turning to green fire!") > 0;
        },
        53, game);
    const int burning_round = static_cast<int>(burning.session->snapshot().round);
    const int before_burning = view_of(burning.session->snapshot(), "Target").hit_points;
    play_until(
        *burning.session,
        [&](const std::string &)
        {
            return order(*burning.session, "end");
        },
        [&]
        {
            return static_cast<int>(burning.session->snapshot().round) > burning_round;
        });
    const int burned = before_burning - view_of(burning.session->snapshot(), "Target").hit_points;
    const auto lingering_fire = left_by_fight(*burning.session, "Target");
    check(burned >= 1 && burned <= 8 &&
              std::ranges::find(lingering_fire.effects, native(196).code,
                                &original::Effect::code) != lingering_fire.effects.end(),
          "A fireshadow touch burns for 1d8 at the next round and keeps burning");
    for (const int code : {182, 188, 189})
    {
        auto explosive = victim(1);
        explosive.effects.push_back(native(code));
        auto burst = strike_until(
            monster({2, 1, 1, 19}, {0, 0, 0, 0}, {}), explosive,
            [](const rules::CombatSession &session)
            {
                return logged(session, "{name} explodes.") > 0;
            },
            53, game);
        check(logged(*burst.session, "{name} explodes.") >= 1 &&
                  view_of(burst.session->snapshot(), "Attacker").hit_points < 1000,
              "The native death burst damages its nearby attacker: " + std::to_string(code));
    }
    auto spores = strike_until(
        monster({2, 1, 1, 0}, {0, 0, 0, 0}, {native(182), native(184)}), never_saves,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is diseased.") > 0;
        },
        53, game);
    const auto infected = left_by_fight(*spores.session, "Target");
    check(view_of(spores.session->snapshot(), "Attacker").dead &&
              logged(*spores.session, "{name} explodes.") == 0 &&
              std::ranges::find(infected.effects, native(185).code, &original::Effect::code) !=
                  infected.effects.end(),
          "A gas spore's touch infects, dies, and suppresses its ordinary burst");
    auto mummy = strike_until(
        monster({2, 1, 1, 0}, {0, 0, 0, 0}, {native(170)}), never_saves,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is diseased.") > 0;
        },
        53, game);
    const auto rotting = left_by_fight(*mummy.session, "Target");
    check(std::ranges::find(rotting.effects, native(215).code, &original::Effect::code) !=
                  rotting.effects.end() &&
              std::ranges::find(rotting.effects, original::kit_rotting, &original::Effect::code) !=
                  rotting.effects.end(),
          "A native mummy's touch carries its recovery timer and monthly rot");
    auto acid_target = never_saves;
    acid_target.effects.push_back(native(212));
    auto acid = strike_until(
        monster({2, 1, 1, 0}, {0, 0, 0, 0}, {}), acid_target,
        [](const rules::CombatSession &session)
        {
            return logged(session, "{name} is squirted by anemone's acid!") > 0;
        },
        53, game);
    check(logged(*acid.session, "{name} is squirted by anemone's acid!") == 1 &&
              view_of(acid.session->snapshot(), "Attacker").hit_points >= 988 &&
              view_of(acid.session->snapshot(), "Attacker").hit_points <= 997,
          "A struck anemone splashes acid on the adjacent attacker");

    auto steam = arrange({{"Fighter", rules::Side::party, {3, 3}, victim(1000)},
                          {"Dragon", rules::Side::opposition, {5, 3}, special({native(204)}, 40)}},
                         257, {}, 100, game);
    ai_plays(
        *steam.session, "Dragon",
        []
        {
            return false;
        },
        8);
    check(logged(*steam.session, "{name} breathes steam.") == 3,
          "A native sea dragon uses exactly three steam breaths");

    for (const int code : {198, 209, 202})
    {
        auto ray = arrange({{"Fighter", rules::Side::party, {1, 3}, never_saves},
                            {"Eye", rules::Side::opposition, {4, 3}, special({native(code)}, 100)}},
                           259, {}, 100, game);
        until_turn_of(*ray.session, "Eye");
        const auto before_ray_round = ray.session->snapshot().round;
        ray.session->submit(order(*ray.session, "quick"));
        const auto state = ray.session->snapshot();
        if (code == 198)
        {
            const int lost = 1000 - view_of(state, "Fighter").hit_points;
            check(logged(*ray.session, "{name} flashes a ray.") == 1 && lost >= 4 && lost <= 16,
                  "A native fireshadow ray inflicts 4d4 damage");
        }
        else
        {
            const auto target = left_by_fight(*ray.session, "Fighter");
            const auto held = std::ranges::find(target.effects, 52, &original::Effect::code);
            check(held != target.effects.end() &&
                      (code == 202
                           ? held->minutes == 10 - static_cast<int>(state.round - before_ray_round)
                           : held->minutes >= 2 && held->minutes <= 8),
                  "Native breath/ray paralysis retains its exact duration: " +
                      std::to_string(code));
        }
    }

    int protected_statues = 0, plain_statues = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        for (const bool protected_target : {false, true})
        {
            auto target = victim(100);
            target.saving_throws.fill(20);
            if (protected_target)
            {
                target.effects.push_back(native(126));
            }
            auto gaze =
                arrange({{"Fighter", rules::Side::party, {0, 3}, target},
                         {"Basilisk", rules::Side::opposition, {6, 3}, special({native(58)})}},
                        seed, {}, 100, game);
            until_turn_of(*gaze.session, "Basilisk");
            gaze.session->submit(order(*gaze.session, "quick"));
            const bool statue = view_of(gaze.session->snapshot(), "Fighter").status == "stoned";
            (protected_target ? protected_statues : plain_statues) += statue;
        }
    }
    check(protected_statues > 0 && protected_statues < 10 && plain_statues > 25,
          "The native gaze defense grants a save bonus while natural ones still fail: " +
              std::to_string(protected_statues) + ", " + std::to_string(plain_statues));
}

void barkskin_resolves_in_combat_and_survives_reloading()
{
    using enum GoldBoxGame;
    for (const auto game : {pools_of_darkness, treasures_of_the_savage_frontier,
                            death_knights_of_krynn, dark_queen_of_krynn, unlimited_adventures})
    {
        auto ranger = caster(original::ClassSlot::ranger, 12, {290});
        ranger.hit_points = 5;
        ranger.max_hit_points = 60;
        auto battle = arrange({{"Ranger", rules::Side::party, {1, 3}, ranger},
                               {"Ally", rules::Side::party, {2, 3}, victim(50)},
                               {"Enemy", rules::Side::opposition, {7, 7}, victim(50)}},
                              179, {}, 100, game);
        auto &session = *battle.session;
        until_turn_of(session, "Ranger");
        const auto cast = cast_command(session, 290);
        check(cast && session.submit(*cast), "The ranger begins its memorized Barkskin");
        play_until(
            session,
            [&](const auto &actor)
            {
                if (actor == "Ranger")
                {
                    if (const auto target = aim_at(session, "Ranger"))
                    {
                        return *target;
                    }
                }
                return order(session, "end");
            },
            [&]
            {
                return logged(session, "{name} casts {spell}.") > 0;
            });
        const auto restored = battle.module->restore(session.save());
        const auto snapshot = restored->snapshot();
        const auto protected_ranger = view_of(snapshot, "Ranger");
        const auto numbers = original::Combatant::decode(protected_ranger.persistent.resources);
        const int code = original::canonical_effect(game == death_knights_of_krynn ? 48 : 13, game);
        check(protected_ranger.hit_points == 5 && numbers &&
                  std::ranges::find(numbers->effects, code, &original::Effect::code) !=
                      numbers->effects.end(),
              "A combat cast and reload keep the ward and the caster's original wounds");
    }
}

void dark_queen_underwater_context_changes_combat()
{
    constexpr auto game = GoldBoxGame::dark_queen_of_krynn;
    auto native = [](int code)
    {
        return original::Effect{original::canonical_effect(code, game), 0, 255, false};
    };
    for (const bool hot : {false, true})
    {
        auto fight = arrange({{"Mage",
                               rules::Side::party,
                               {0, 3},
                               caster(original::ClassSlot::magic_user, 12, {185})},
                              {"Target", rules::Side::opposition, {7, 7}, victim(150)}},
                             319, {}, 100, game, false, false,
                             [](rules::Encounter &encounter)
                             {
                                 encounter.underwater = true;
                             });
        auto &session = *fight.session;
        cast_now(session, "Mage", 185,
                 [&]() -> std::optional<rules::Command>
                 {
                     for (const auto &choice : session.legal_commands())
                     {
                         if (choice.verb == "flames" &&
                             choice.label == (hot ? "Hot flames" : "Cold flames"))
                         {
                             return choice;
                         }
                     }
                     return std::nullopt;
                 });
        const auto mage =
            original::Combatant::decode(view_of(session.snapshot(), "Mage").persistent.resources);
        check(mage && mage->spells.empty() &&
                  logged(session, "That has no effect underwater!") == (hot ? 1 : 0) &&
                  std::ranges::any_of(mage->effects,
                                      [](const auto &effect)
                                      {
                                          return effect.code == 343;
                                      }) == !hot,
              "The underwater flame choice spends the spell; only cold flames take effect");
    }
    auto swimmer = victim(1000);
    swimmer.movement = 12;
    const auto movement = [&](bool wet, bool unrestricted)
    {
        auto numbers = swimmer;
        if (unrestricted)
        {
            numbers.effects.push_back(native(150));
        }
        auto fight = arrange({{"Swimmer", rules::Side::party, {0, 3}, numbers},
                              {"Guard", rules::Side::opposition, {7, 3}, victim(1000)}},
                             263, {}, 100, game, false, false,
                             [wet](rules::Encounter &encounter)
                             {
                                 encounter.underwater = wet;
                             });
        return view_of(fight.session->snapshot(), "Swimmer").movement_feet;
    };
    check(movement(false, false) == 60 && movement(true, false) == 20 && movement(true, true) == 60,
          "Native underwater movement is a third, with its authored unrestricted marker exempt");

    // These 8x8 fixtures have no plants or heights. Native adds its starting
    // time and underwater flag before the squares, so the costs follow the
    // first 72 space-separated values (the format name contains one space).
    const auto cost_offset = [](const std::string &checkpoint)
    {
        std::size_t at = 0;
        for (int value = 0; value < 72; ++value)
        {
            const auto next = checkpoint.find(' ', at);
            check(next != std::string::npos, "The Native fixture has its full board prefix");
            at = next + 1;
        }
        return at;
    };
    auto costly = arrange({{"Swimmer", rules::Side::party, {0, 3}, swimmer},
                           {"Guard", rules::Side::opposition, {7, 3}, victim(1000)}},
                          263, {}, 100, game, false, false,
                          [](rules::Encounter &encounter)
                          {
                              encounter.underwater = true;
                              encounter.time_minutes = 34567;
                              encounter.battlefield.move_cost.assign(64, 2);
                              encounter.battlefield.move_cost[3] = 4;
                          });
    const auto costly_checkpoint = costly.session->save();
    auto costly_restored = costly.module->restore(costly_checkpoint);
    check(costly_checkpoint.find("OGORIGINALCOMBAT 33") != std::string::npos &&
              costly_restored->snapshot().battlefield.move_cost ==
                  costly.session->snapshot().battlefield.move_cost &&
              costly_restored->save() == costly_checkpoint,
          "Native format 31 preserves its nonuniform movement costs and underwater context");
    const auto costs_at = cost_offset(costly_checkpoint);
    check(costly_checkpoint.compare(costs_at, 3, "64 ") == 0,
          "The Native fixture records all 64 square costs");
    checkpoint_square_cost_values(costly, costs_at);
    for (const auto count : {"63", "65"})
    {
        auto malformed = costly_checkpoint;
        malformed.replace(costs_at, 2, count);
        test::rejects(
            [&]
            {
                (void)costly.module->restore(malformed);
            },
            "A Native checkpoint refuses a cost count different from its board size");
    }
    auto zero_cost = costly_checkpoint;
    zero_cost.replace(costs_at + 3, 1, "0");
    test::rejects(
        [&]
        {
            (void)costly.module->restore(zero_cost);
        },
        "A Native checkpoint refuses an invalid zero square cost");

    auto fireproof = victim(1000);
    fireproof.effects.push_back(native(93));
    auto fight = arrange({{"Mage",
                           rules::Side::party,
                           {0, 3},
                           caster(original::ClassSlot::magic_user, 12, {47, 51, 187})},
                          {"Plain", rules::Side::opposition, {4, 3}, victim(1000)},
                          {"Fireproof", rules::Side::opposition, {5, 3}, fireproof},
                          {"Aside", rules::Side::opposition, {4, 6}, victim(1000)},
                          {"Far", rules::Side::opposition, {7, 7}, victim(1000)}},
                         263, {}, 100, game, false, false,
                         [](rules::Encounter &encounter)
                         {
                             encounter.underwater = true;
                             encounter.time_minutes = 34567;
                         });
    auto &session = *fight.session;
    until_turn_of(session, "Mage");
    check(
        !cast_command(session, 47) && cast_command(session, 51) && cast_command(session, 187),
        "Native underwater casting keeps Lightning Bolt and Ice Storm while suppressing Fireball");
    const auto checkpoint = session.save();
    auto restored = fight.module->restore(checkpoint);
    check(checkpoint.find("OGORIGINALCOMBAT 33") != std::string::npos &&
              restored->save() == checkpoint && !cast_command(*restored, 47),
          "Native format 33 roundtrips underwater combat and its starting calendar");
    // Released Native format 29 has both context fields, but no cost count.
    // It upgrades to 31 with an empty cost vector without losing the active turn.
    const auto costs_at_empty = cost_offset(checkpoint);
    check(checkpoint.compare(costs_at_empty, 2, "0 ") == 0,
          "The legacy Native fixture has no square costs");
    auto legacy = without_ally_ending(checkpoint);
    legacy.erase(costs_at_empty, 2);
    legacy.replace(legacy.find("OGORIGINALCOMBAT 33"), 19, "OGORIGINALCOMBAT 29");
    auto legacy_restored = fight.module->restore(legacy);
    check(
        legacy_restored->snapshot().battlefield.move_cost.empty() &&
            legacy_restored->save() == checkpoint && !cast_command(*legacy_restored, 47) &&
            cast_command(*legacy_restored, 51),
        "A released Native 29 checkpoint upgrades with its calendar, underwater rules and turn intact");
    auto unsupported = checkpoint;
    unsupported.replace(unsupported.find("OGORIGINALCOMBAT 33"), 19, "OGORIGINALCOMBAT 34");
    test::rejects(
        [&]
        {
            (void)fight.module->restore(unsupported);
        },
        "An unsupported Native combat format remains rejected");
    cast_now(*legacy_restored, "Mage", 51,
             [&]
             {
                 return aim_at_cell(*legacy_restored, {4, 3});
             });
    cast_now(session, "Mage", 51,
             [&]
             {
                 return aim_at_cell(session, {4, 3});
             });
    check(legacy_restored->save() == session.save(),
          "A released Native 29 fight continues the real spell with identical dice and effects");
    const auto lightning = session.snapshot();
    check(view_of(lightning, "Plain").hit_points < 1000 &&
              view_of(lightning, "Fireproof").hit_points == 1000 &&
              view_of(lightning, "Aside").hit_points == 1000 &&
              view_of(lightning, "Far").hit_points == 1000,
          "The shipped underwater bolt becomes a two-radius blast with the native fire element");
    const int plain_before = view_of(lightning, "Plain").hit_points;
    cast_now(session, "Mage", 187,
             [&]
             {
                 return aim_at_cell(session, {4, 3});
             });
    const auto ice = session.snapshot();
    const int ice_damage = 1000 - view_of(ice, "Fireproof").hit_points;
    check(ice_damage >= 1 && ice_damage <= 10 &&
              plain_before - view_of(ice, "Plain").hit_points == ice_damage &&
              1000 - view_of(ice, "Aside").hit_points == ice_damage &&
              view_of(ice, "Far").hit_points == 1000,
          "Native underwater Ice Storm inflicts one shared d10 across its three-square radius");
}

// The kit's monsters where its effects differ from every game's
// (docs/PROJECT-REFERENCE.md, Monsters' effects): the need of a +1 or +3 weapon, as
// its +2 (103, 60); a ghoul's paralysing blow, never on an elf (224), and a
// second blow's beside it (88); 2d6 of fire with a second blow (108); and
// its terror, for those below 6 Hit Dice that fail a
// save against spells (100).
void the_kits_monsters_differ_as_the_kit_has_them()
{
    const auto hitter = [](std::optional<original::StrikingItem> striker, int level)
    {
        auto c = monster({2, 1, 1, 9}, {0, 0, 0, 0}, {});
        c.striker = striker;
        c.race = striker ? 7 : 0;
        c.level = level;
        return c;
    };
    const auto defended = [](int code)
    {
        auto c = creature(1000, 0);
        c.effects.push_back(kit_effect(code));
        return c;
    };
    const auto plus = [](int magic)
    {
        return original::StrikingItem{magic, false, 0};
    };
    check(first_hit(hitter(plus(0), 1), defended(103), kit_game) == 0 &&
              first_hit(hitter(plus(1), 1), defended(103), kit_game) == 10 &&
              first_hit(hitter(std::nullopt, 4), defended(103), kit_game) == 0 &&
              first_hit(hitter(std::nullopt, 5), defended(103), kit_game) == 10,
          "A +1 weapon or a monster of 5 Hit Dice harms what needs +1");
    check(first_hit(hitter(plus(2), 1), defended(60), kit_game) == 0 &&
              first_hit(hitter(plus(3), 1), defended(60), kit_game) == 10 &&
              first_hit(hitter(std::nullopt, 8), defended(60), kit_game) == 0 &&
              first_hit(hitter(std::nullopt, 9), defended(60), kit_game) == 10,
          "A +3 weapon or a monster of 9 Hit Dice harms what needs +3");

    const auto paralyzes = [](const original::Combatant &attacker, int race)
    {
        auto target = victim(500);
        target.race = race;
        auto fight = strike_until(
            attacker, target,
            [](const rules::CombatSession &session)
            {
                return logged(session, "{name} is paralyzed.") > 0;
            },
            53, kit_game);
        return logged(*fight.session, "{name} is paralyzed.") > 0;
    };
    const auto ghoul = monster({2, 1, 1, 0}, {0, 0, 0, 0}, {kit_effect(224)});
    check(paralyzes(ghoul, 7) && !paralyzes(ghoul, 2),
          "A ghoul's blow paralyzes, but never an elf");
    const auto holder = monster({0, 0, 0, 0}, {2, 1, 1, 0}, {kit_effect(88)});
    check(paralyzes(holder, 7), "A paralysing second blow holds one beside it");

    const auto burner = monster({0, 0, 0, 0}, {2, 1, 1, 0}, {kit_effect(108)});
    auto burnt = strike_until(
        burner, victim(500),
        [](const rules::CombatSession &session)
        {
            return logged(session, "{attacker} hits {name} for {damage}.", "Attacker") >= 4;
        },
        53, kit_game);
    const int blows = logged(*burnt.session, "{attacker} hits {name} for {damage}.", "Attacker");
    const int lost = 500 - view_of(burnt.session->snapshot(), "Target").hit_points;
    check(blows >= 4 && lost >= blows * 3, "A burning second blow burns for 2d6 more");

    auto squire = victim(50), knight = victim(50), lord = victim(50), brave = creature(50, 1);
    knight.level = 5;
    lord.level = 6;
    auto dragon = creature(60, 9);
    dragon.effects = {{482, 0, 0, false}};
    auto feared = arrange({{"Squire", rules::Side::party, {1, 3}, squire},
                           {"Knight", rules::Side::party, {1, 5}, knight},
                           {"Lord", rules::Side::party, {1, 1}, lord},
                           {"Brave", rules::Side::party, {1, 7}, brave},
                           {"Dragon", rules::Side::opposition, {6, 3}, dragon}},
                          263, {}, 100, kit_game);
    check(logged(*feared.session, "{name} is affected by {spell}.") == 2,
          "The kit's terror grips those below 6 Hit Dice that fail their save");

    // Its stoning gaze (58, the fight's 458) spares an iron golem (79, 479).
    const auto gazed_at = [](original::Combatant target)
    {
        auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, target},
                              {"Gorgon",
                               rules::Side::opposition,
                               {5, 3},
                               special({{original::canonical_effect(58, kit_game), 0, 0, false}})}},
                             197, {}, 100, kit_game);
        until_turn_of(*fight.session, "Gorgon");
        fight.session->submit(order(*fight.session, "quick"));
        return view_of(fight.session->snapshot(), "Fighter").status;
    };
    auto golem = victim();
    golem.effects.push_back({original::canonical_effect(79, kit_game), 0, 0, false});
    check(gazed_at(victim()) == "stoned" && gazed_at(golem).empty(),
          "The kit's stoning gaze spares an iron golem");
    // Its holy water is its item type 36h (159, the fight's 117).
    auto vial = hitter(std::nullopt, 1);
    vial.weapon_type = 0x36;
    auto undead = creature(1000, 0);
    undead.effects.push_back({original::canonical_effect(159, kit_game), 0, 0, false});
    const int holy = first_hit(vial, undead, kit_game);
    check(holy >= 2 && holy <= 7, "The kit's holy water burns the undead for 1d6+1");
}

void ega_krynn_rangers_use_the_native_foe_flag()
{
    using original::ClassSlot;
    for (const auto title : {GoldBoxGame::champions_of_krynn, GoldBoxGame::death_knights_of_krynn,
                             GoldBoxGame::dark_queen_of_krynn})
    {
        for (const int flags : {0, 4, 8, 12})
        {
            auto foe = creature(1000, 0);
            foe.traits = flags & 8 ? original::trait::ranger_foe : 0;
            foe.kin = flags & 4 ? original::kin::giant : 0;
            auto striker = archer(30);
            striker.thac0 = -20;
            striker.missile->rate_per_two_rounds = 2;
            striker.attacks[0] = {2, 1, 1, 0};
            for (const int ranger : {0, 5})
            {
                striker.class_levels[static_cast<std::size_t>(ClassSlot::ranger)] = ranger;
                striker.effects = ranger ? std::vector<original::Effect>{{334, 0, 0, false}}
                                         : std::vector<original::Effect>{};
                auto melee = striker;
                melee.missile.reset();
                check(first_hit(melee, foe, title) == 1 + (flags & 8 ? ranger : 0),
                      "Only a flag-08h foe takes the ranger's extra melee damage");
                auto fight = arrange({{"Archer", rules::Side::party, {0, 3}, striker},
                                      {"Target", rules::Side::opposition, {5, 3}, foe}},
                                     21, {}, 100, title);
                auto &battle = *fight.session;
                until_turn_of(battle, "Archer");
                battle.submit(order(battle, "ranged", "Target"));
                check(
                    1000 - view_of(battle.snapshot(), "Target").hit_points ==
                        1 + (title != GoldBoxGame::dark_queen_of_krynn && (flags & 8) ? ranger : 0),
                    "EGA rangers use the same flag when shooting, Dark Queen requires adjacency");
            }
        }
    }
}

// The kit's monster types (+BFh): a ranger beside a ranger's foe adds its
// level to the blow (105); a giant the kit does not call one takes it as it is.
void the_kits_rangers_know_their_foes()
{
    auto ranger = monster({2, 1, 1, 9}, {0, 0, 0, 0}, {{334, 0, 0, false}});
    ranger.race = 7;
    ranger.class_levels[static_cast<std::size_t>(original::ClassSlot::ranger)] = 5;
    auto kobold = creature(1000, 0);
    kobold.traits = original::trait::ranger_foe;
    check(first_hit(ranger, kobold, kit_game) == 15, "A ranger strikes a kobold 5 harder");
    auto giant = creature(1000, 0);
    giant.kin = original::kin::giant;
    check(first_hit(ranger, giant, kit_game) == 10,
          "A giant the kit does not call a ranger's foe takes the blow as it is");
}

} // namespace

void run_kit_tests()
{
    the_kits_defenses_weigh_the_blow();
    the_kits_defenses_weigh_the_spell();
    the_kits_monsters_act_as_the_kit_has_them();
    the_kits_monsters_breathe();
    the_kits_blue_dragon_breathes_lightning();
    the_kits_beholder_fires_its_rays();
    the_kits_mummy_rots();
    ega_krynn_rangers_use_the_native_foe_flag();
    the_kits_rangers_know_their_foes();
    the_kits_items_strike_as_the_kit_has_them();
    the_ring_of_fire_resistance_guards_its_wearer();
    secret_boots_of_speed_guard_their_wearer();
    the_kits_monsters_differ_as_the_kit_has_them();
    dark_queen_elemental_and_weapon_defenses();
    dark_queen_rays_and_touches();
    barkskin_resolves_in_combat_and_survives_reloading();
    dark_queen_underwater_context_changes_combat();
    kit_charm_person_expires();
    kit_spell_ranges();
    late_power_words_and_harm();
    power_word_kill_range();
    late_globe_protects_its_caster();
}

} // namespace combat_tests
