// Original rules combat, the computer: how it picks spells, targets and squares.
#include "original_combat_test_support.h"

namespace combat_tests
{
namespace
{

// A fight played wholly by the AI ends, and the same dice play it the same
// (combatai.pas, CombatAiControl).
void the_ai_fights_to_the_end()
{
    const auto play = [](std::uint64_t seed)
    {
        auto kobold = creature(8, 0);
        kobold.morale = 0x80 + 50;
        auto fight = arrange({{"Fighter", rules::Side::party, {0, 2}, creature(20)},
                              {"Ranger", rules::Side::party, {0, 5}, creature(20)},
                              {"Kobold 1", rules::Side::opposition, {7, 1}, kobold},
                              {"Kobold 2", rules::Side::opposition, {7, 4}, kobold},
                              {"Kobold 3", rules::Side::opposition, {7, 6}, kobold}},
                             seed);
        auto &session = *fight.session;
        all_quick(
            session,
            [&]
            {
                return session.snapshot().outcome != rules::Outcome::ongoing;
            },
            60);
        check(session.snapshot().outcome != rules::Outcome::ongoing, "The AI's fight ends");
        check(logged(session, "{attacker} hits {name} for {damage}.") > 0, "Blows land");
        return session.snapshot().log();
    };
    check(play(173) == play(173), "The same dice play the same fight");
}

// A lone magic-user with nothing in reach guards rather than walk (combatai.pas, AiMoveStep).
void a_lone_mage_stays()
{
    using original::ClassSlot;
    auto mage = caster(ClassSlot::magic_user, 1, {});
    mage.morale = 0x80 + 50;
    auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, creature(20)},
                          {"Mage", rules::Side::opposition, {7, 3}, mage}},
                         179);
    auto &session = *fight.session;
    until_turn_of(session, "Mage");
    session.submit(order(session, "quick"));
    check(view_of(session.snapshot(), "Mage").cell == rules::Cell{7, 3} &&
              logged(session, "{name} takes a defensive stance.") == 1,
          "The mage guards where it stands");
}

// A monster caster casts at the party (combatai.pas, SelectSpellToCast).
void a_monster_casts()
{
    using original::ClassSlot;
    auto shaman = caster(ClassSlot::magic_user, 3, {15, 15, 15});
    shaman.morale = 0x80 + 50;
    auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, creature(50)},
                          {"Shaman", rules::Side::opposition, {6, 3}, shaman}},
                         181);
    auto &session = *fight.session;
    all_quick(
        session,
        [&]
        {
            return logged(session, "{name} casts {spell}.") > 0;
        },
        10);
    check(logged(session, "{name} casts {spell}.") > 0 &&
              view_of(session.snapshot(), "Fighter").hit_points < 50,
          "The shaman's missiles strike the fighter");
}

// The original early-game AI samples a prepared spell three times at each decreasing
// minimum. Exercise the comparison at the first enemy turn, then replay from that exact turn.
bool first_enemy_spell(GoldBoxGame game, std::uint64_t seed, std::vector<int> spells,
                       const std::function<void(original::Combatant &)> &adjust = {},
                       const std::function<void(original::Combatant &)> &adjust_target = {},
                       std::string_view expected = {}, unsigned encounter_morale = 100)
{
    auto shaman = caster(original::ClassSlot::magic_user, 5, spells);
    shaman.morale = 0x80 + 50;
    shaman.hit_points = 2; // Cure Light Wounds has a qualifying wounded patient.
    if (adjust)
    {
        adjust(shaman);
    }
    auto target = creature(60);
    if (adjust_target)
    {
        adjust_target(target);
    }
    auto battle = arrange({{"Fighter", rules::Side::party, {0, 3}, target},
                           {"Shaman", rules::Side::opposition, {5, 3}, shaman}},
                          seed, {}, encounter_morale, game);
    auto &session = *battle.session;
    until_turn_of(session, "Shaman");
    const auto replay = battle.module->restore(session.save());
    const auto quick = order(session, "quick");
    check(session.submit(quick) && replay->submit(quick) && session.save() == replay->save(),
          "A reloaded enemy turn makes the same spell decision and consumes the same dice");
    for (const auto &entry : session.snapshot().log_entries)
    {
        if ((entry.english.starts_with("Shaman casts ") ||
             entry.english.starts_with("Shaman begins casting ")) &&
            entry.english.find(expected) != std::string::npos)
        {
            return true;
        }
    }
    return false;
}

void early_spell_priorities()
{
    using G = GoldBoxGame;
    // FNV-1a of the priority column in the native tables, in ID order.
    for (const auto &[game, count, expected] :
         {std::tuple{G::curse_of_the_azure_bonds, 100, 0x3eac3e0eU},
          {G::gateway_to_the_savage_frontier, 100, 0x3eac3e0eU},
          {G::secret_of_the_silver_blades, 117, 0xb44302f8U},
          {G::champions_of_krynn, 107, 0xb0362559U}})
    {
        std::uint32_t digest = 2166136261U;
        for (int native = 1; native <= count; ++native)
        {
            const auto *row = original::spell(original::canonical_spell(native, game), game);
            check(row != nullptr, "Every native spell ID in its priority table resolves");
            digest = (digest ^ static_cast<unsigned>(row->ai_priority)) * 16777619U;
        }
        check(digest == expected,
              "Every original spell priority including zeroes and deity gifts matches DOS");
    }
    for (const auto game : {G::curse_of_the_azure_bonds, G::gateway_to_the_savage_frontier})
    {
        check(!first_enemy_spell(game, 1, {21}) && first_enemy_spell(game, 2, {21}),
              "Sleep reaches the early chooser's minimum on the second seed only");
    }
    check(first_enemy_spell(G::pool_of_radiance, 1, {21}),
          "Pool still considers Sleep at the first seed's higher minimum");
    for (const auto &[game, seed] :
         {std::pair{G::secret_of_the_silver_blades, 4}, {G::champions_of_krynn, 6}})
    {
        check(!first_enemy_spell(game, seed, {3}) && first_enemy_spell(game, seed, {25}) &&
                  first_enemy_spell(game, seed, {3, 25}),
              "A zero-weight cure cannot be selected; the legal Silence can follow it");
    }
}

void ua_spell_choice()
{
    constexpr auto kit = GoldBoxGame::unlimited_adventures;
    // Versioned saves carry the old shared spell numbers, including 263 for
    // slot 63. Scrolls follow the spell table, while charged equipment uses
    // charview's remapping of that same raw byte.
    original::Combatant previous;
    previous.spells = {57, 59, 60, 61, 62, 263, 64, 327};
    original::UsableItem scroll;
    scroll.scroll = true;
    scroll.spells = {57, 263, 64};
    previous.items.push_back(scroll);
    auto charged = scroll;
    charged.scroll = false;
    charged.spells = {263, 0, 0};
    previous.items.push_back(charged);
    const auto old_encoding = previous.encode();
    const auto migrated = original::Combatant::decode(old_encoding, kit);
    check(
        migrated && migrated->spells == std::vector<int>({501, 502, 503, 504, 505, 506, 507, 57}) &&
            migrated->items[0].spells == std::array<int, 3>{501, 506, 507} &&
            migrated->items[1].spells[0] == original::native_elixir_youth &&
            migrated->encode() == old_encoding,
        "The kit reads and writes historical spells, scrolls and charged equipment without losing their distinct meanings");
    for (const auto &[raw, gift, item] : {std::tuple{57, 501, 57},
                                          {59, 502, 59},
                                          {60, 503, 60},
                                          {61, 504, 61},
                                          {62, 505, 62},
                                          {63, 506, original::native_elixir_youth},
                                          {64, 507, 64}})
    {
        check(original::canonical_spell(raw, kit) == gift &&
                  original::native_spell(gift, kit) == raw &&
                  original::canonical_item_power(raw, kit) == item &&
                  original::canonical_spell(original::native_spell(item, kit), kit) == item,
              "All seven native gift rows remain distinct from their equipment powers");
    }
    check(first_enemy_spell(kit, 1, {263}, {}, {}, "Charm Person"),
          "A legacy UA monster profile casts its native Charm Person gift");
    const auto four_levels = [](int levels)
    {
        return [levels](original::Combatant &c)
        {
            c.class_levels[static_cast<unsigned>(original::ClassSlot::monk)] = 1;
            c.class_levels[static_cast<unsigned>(original::ClassSlot::ranger)] = 1;
            c.class_levels[static_cast<unsigned>(original::ClassSlot::paladin)] = 1;
            c.class_levels[static_cast<unsigned>(original::ClassSlot::fighter)] = levels - 3;
        };
    };
    bool rolled_four = false;
    bool rolled_five = false;
    for (unsigned seed = 1; seed <= 12 && (!rolled_four || !rolled_five); ++seed)
    {
        const bool mirror = first_enemy_spell(kit, seed, {32});
        const bool sleep = first_enemy_spell(kit, seed, {21});
        const bool missile = first_enemy_spell(kit, seed, {15});
        check(missile && (!mirror || sleep), "The d5 gate preserves native priority order");
        rolled_four |= !mirror && sleep;
        rolled_five |= !sleep && missile;
    }
    check(rolled_four && rolled_five,
          "Sleep passes exactly at d5=4 and fails at 5, between Mirror Image and Magic Missile");
    check(first_enemy_spell(kit, 1, {21}) && !first_enemy_spell(kit, 2, {21}),
          "At zero martial levels Sleep still requires a successful d5");
    check(first_enemy_spell(kit, 9, {21}, four_levels(9)) &&
              !first_enemy_spell(kit, 9, {21}, four_levels(14)) &&
              !first_enemy_spell(kit, 1, {21}, four_levels(25)) &&
              first_enemy_spell(kit, 1, {21}, four_levels(64)),
          "The kit counts all four native classes and wraps their fourfold sum as a byte");
    check(
        first_enemy_spell(kit, 1, {21, 15}, {}, {}, "Magic Missile") &&
            first_enemy_spell(
                kit, 1, {15, 21}, {},
                [](original::Combatant &c)
                {
                    c.effects.push_back(
                        {original::canonical_effect(17, GoldBoxGame::unlimited_adventures), 0, 255,
                         false});
                },
                "Sleep"),
        "The highest eligible spell wins; shielding its sole target exposes the lower-priority Sleep");
    check(first_enemy_spell(kit, 1, {15, 42}, {}, {}, "Prayer") &&
              first_enemy_spell(kit, 1, {42, 15}, {}, {}, "Magic Missile"),
          "A tie favors the later prepared spell in native slot order");
    check(!first_enemy_spell(kit, 1, {}), "An empty native spell list has no cast");
    check(!first_enemy_spell(
              kit, 1, {15},
              [](original::Combatant &c)
              {
                  c.morale = 0x80;
                  c.movement = 24;
              },
              {}, {}, 0),
          "The kit's fleeing enemy skips its cast");
}

// The 256-color engine's computer (Treasures' and Pools of Darkness's) casts
// its spell of highest AI weight that has a target: Lightning Bolt (7) before
// Charm Person and Magic Missile (5), which it memorized first (their
// combatai.pas, PickCastableSpell).
void treasures_ai_casts_its_weightiest_spell(GoldBoxGame game)
{
    using original::ClassSlot;
    auto sorceress = caster(ClassSlot::magic_user, 5, {10, 15, 51});
    sorceress.morale = 0x80 + 50;
    auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, creature(50)},
                          {"Sorceress", rules::Side::opposition, {6, 3}, sorceress}},
                         181, {}, 100, game);
    auto &session = *fight.session;
    const auto first_spell = [&]
    {
        for (const auto &entry : session.snapshot().log_entries)
        {
            if (entry.english.starts_with("Sorceress begins casting ") ||
                entry.english.starts_with("Sorceress casts "))
            {
                return entry.english;
            }
        }
        return std::string();
    };
    all_quick(
        session,
        [&]
        {
            return !first_spell().empty();
        },
        10);
    check(first_spell().find("Lightning Bolt") != std::string::npos,
          "The sorceress casts Lightning Bolt first: " + first_spell());
}

void treasures_monster_aims_away_from_its_ally()
{
    auto mage = caster(original::ClassSlot::magic_user, 5, {47});
    mage.morale = 0x80 + 50;
    mage.movement = 0;
    auto stationary = victim(100);
    stationary.movement = 0;
    auto fight = arrange({{"First target", rules::Side::party, {5, 4}, stationary},
                          {"Second target", rules::Side::party, {6, 5}, stationary},
                          {"Mage", rules::Side::opposition, {1, 1}, mage},
                          {"Guard", rules::Side::opposition, {1, 2}, stationary}},
                         181, {}, 100, GoldBoxGame::treasures_of_the_savage_frontier);
    auto &session = *fight.session;
    all_quick(
        session,
        [&]
        {
            return view_of(session.snapshot(), "First target").hit_points < 100;
        },
        5);
    const auto result = session.snapshot();
    check(view_of(result, "Second target").hit_points < 100 &&
              view_of(result, "Guard").hit_points == 100,
          "The monster aims its fireball to hit both opponents and spare its ally");
}

// How many spells a Dark Queen sorceress (magic-user 5, Magic Missile only,
// 5 squares from a lone hero) casts or uses in 10 rounds, the hero and her
// own record adjusted first.
int native_sorceress_casts(std::uint64_t seed,
                           const std::function<void(original::Combatant &)> &adjust_hero,
                           const std::function<void(original::Combatant &)> &adjust_sorceress)
{
    using original::ClassSlot;
    auto hero = victim(500);
    hero.attacks = {};
    hero.movement = 0;
    adjust_hero(hero);
    auto sorceress = caster(ClassSlot::magic_user, 5, {15});
    sorceress.morale = 0x80 + 50;
    sorceress.movement = 0;
    adjust_sorceress(sorceress);
    auto fight = arrange({{"Hero", rules::Side::party, {0, 3}, hero},
                          {"Sorceress", rules::Side::opposition, {5, 3}, sorceress}},
                         seed, {}, 100, GoldBoxGame::dark_queen_of_krynn);
    auto &session = *fight.session;
    all_quick(
        session,
        []
        {
            return false;
        },
        10);
    return logged(session, "{name} casts {spell}.") + logged(session, "{name} uses an item.");
}

// How many times a Dark Queen sorceress casts her one area spell in 5 rounds
// down a corridor at a hero with her own friends 3 squares either side of
// him, out of doors or under water.
int native_corridor_casts(std::uint64_t seed, int spell, bool outdoors, bool underwater)
{
    using original::ClassSlot;
    const auto still = [](original::Combatant c)
    {
        c.attacks = {};
        c.movement = 0;
        return c;
    };
    auto sorceress = caster(ClassSlot::magic_user, 9, {spell});
    sorceress.morale = 0x80 + 50;
    auto fight =
        arrange({{"Sorceress", rules::Side::opposition, {0, 1}, still(sorceress)},
                 {"Left", rules::Side::opposition, {3, 1}, still(victim(500))},
                 {"Hero", rules::Side::party, {6, 1}, still(victim(500))},
                 {"Right", rules::Side::opposition, {9, 1}, still(victim(500))}},
                seed, {}, 100, GoldBoxGame::dark_queen_of_krynn, outdoors, false,
                [underwater](rules::Encounter &encounter)
                {
                    encounter.underwater = underwater;
                    std::vector<rules::Terrain> ground(12 * 3, rules::Terrain::obstacle);
                    std::fill(ground.begin() + 12, ground.begin() + 24, rules::Terrain::open);
                    encounter.battlefield = {12, 3, ground};
                });
    auto &session = *fight.session;
    all_quick(
        session,
        []
        {
            return false;
        },
        5);
    return logged(session, "{name} casts {spell}.");
}

// Dark Queen's area aim takes each burst as the spell then goes off
// (cbaction.c, area_aim, 2075-2082): a Fireball's 1 square less out of doors,
// an Ice Storm's 3 squares under water. Indoors every square a Fireball's
// burst of 3 takes the hero from reaches one of her friends, out of doors
// one does not; an Ice Storm's burst of 2 finds such a square, under water
// it does not.
void native_area_aim_takes_bursts_as_they_go_off()
{
    constexpr int fireball = 47, ice_storm = 187;
    int indoors = 0, outside = 0, dry = 0, underwater = 0;
    for (std::uint64_t seed = 1; seed <= 4; ++seed)
    {
        indoors += native_corridor_casts(seed, fireball, false, false);
        outside += native_corridor_casts(seed, fireball, true, false);
        dry += native_corridor_casts(seed, ice_storm, false, false);
        underwater += native_corridor_casts(seed, ice_storm, false, true);
    }
    check(indoors == 0, "Indoors she keeps her Fireball off her friends");
    check(outside > 0, "Out of doors she finds the square that takes the hero alone");
    check(dry > 0, "Her Ice Storm finds the square that takes the hero alone");
    check(underwater == 0, "Under water its wider burst would take her friends");
}

// Dark Queen's computer weighs its spells as the 256-color engine's does
// (aiturn.c, try_spell and spell_pick; cbaction.c, rank_target): the
// weightiest with a target first; never above four times its knight,
// fighter, paladin and ranger levels on 1d100; no spell at a target a globe
// keeps it off or of magic resistance above 130, and never an item.
void native_ai_weighs_its_spells()
{
    const auto none = [](original::Combatant &)
    {
    };
    int plain = 0, knight = 0, globed = 0, resisting = 0, resisting_less = 0, wand = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed)
    {
        plain += native_sorceress_casts(seed, none, none);
        knight += native_sorceress_casts(
            seed, none,
            [](original::Combatant &c)
            {
                c.class_levels[static_cast<std::size_t>(original::ClassSlot::monk)] = 25;
            });
        globed += native_sorceress_casts(
            seed,
            [](original::Combatant &c)
            {
                c.effects.push_back(
                    {original::canonical_effect(63, GoldBoxGame::dark_queen_of_krynn), 0, 255,
                     false});
            },
            none);
        resisting += native_sorceress_casts(
            seed,
            [](original::Combatant &c)
            {
                c.magic_resistance = 131;
            },
            none);
        resisting_less += native_sorceress_casts(
            seed,
            [](original::Combatant &c)
            {
                c.magic_resistance = 60;
            },
            none);
        wand +=
            native_sorceress_casts(seed, none,
                                   [](original::Combatant &c)
                                   {
                                       c.spells.clear();
                                       c.items = {{0, true, false, 14, true, {47, 0, 0}, 30, 0}};
                                   });
    }
    check(plain > 0, "A native sorceress casts Magic Missile at the hero");
    check(knight == 0, "One with 25 knight levels never passes her 1d100 above 100");
    check(globed == 0, "She casts no first-level spell at a hero under a Minor Globe");
    check(resisting == 0, "Nor at one whose magic resistance is above 130");
    check(resisting_less > 0, "Magic resistance of 60 only lowers her rating of him");
    check(wand == 0, "She never uses an item");
    const auto fireball = [](original::Combatant &c)
    {
        c.spells = {47};
    };
    int burst = 0, burst_globed = 0;
    for (std::uint64_t seed = 1; seed <= 6; ++seed)
    {
        burst += native_sorceress_casts(seed, none, fireball);
        burst_globed += native_sorceress_casts(
            seed,
            [](original::Combatant &c)
            {
                c.effects.push_back(
                    {original::canonical_effect(57, GoldBoxGame::dark_queen_of_krynn), 0, 255,
                     false});
            },
            fireball);
    }
    check(burst > 0, "She aims a Fireball at the hero");
    check(burst_globed == 0, "But no Fireball where a Globe of Invulnerability is all it takes");
}

// A pre-trait Native checkpoint still carries its hero identity or monster
// immunity record. Derive the AI's Charm/Hold eligibility without rewriting
// it. Formats 29 and 30 retain their existing canonical upgrade to 31.
void native_legacy_mind_targets_preserve_checkpoint_bytes()
{
    constexpr auto game = GoldBoxGame::dark_queen_of_krynn;
    constexpr int mind = 0x2000;
    const std::shared_ptr<const rules::CharacterRules> creation =
        original::character_rules(original::default_aging, game);
    CharacterCreator creator(creation, 45);
    creator.select(rules::CreationField::race, "krynn_human");
    creator.select(rules::CreationField::character_class, "fighter");
    creator.name("Legacy hero");
    test::walk_original_creation(creator);
    const auto character = creator.create_character();
    original::Content profile_content;
    profile_content.game = game;
    const auto profile_module = original::rules_module(profile_content);
    const auto profile = profile_module->character_profile(character.sheet(), {});
    const auto current = original::Combatant::decode(profile.data);
    check(current && current->native_progression && (current->traits & mind),
          "The fixture starts with an actual current Native hero profile");

    // Both hero profile versions, then susceptible and immune humanoid
    // monsters. Their nonzero race must not override a monster's immunity.
    for (int kind = 0; kind < 4; ++kind)
    {
        for (const int spell : {181, 194}) // Charm Monsters, Hold Monster
        {
            original::Content content;
            content.game = game;
            auto old = *current;
            old.traits &= ~mind;
            if (kind == 1)
            {
                old.native_progression.reset(); // Released combatant14 hero.
            }
            if (kind >= 2)
            {
                auto record = kobold_record();
                record.game = game;
                record.race = 6; // Native human, including the immune control.
                record.target_flags = kind == 2 ? 0x02 : 0;
                old = original::combatant_from_record(record);
                old.traits &= ~mind;
                check(old.race != 0, "The monster control is a humanoid");
                content.bestiary["Legacy target"] = old;
                content.gear["Legacy target"] = {record, {}};
            }
            Fight fight{original::rules_module(std::move(content)), nullptr};
            rules::Encounter encounter;
            encounter.battlefield = {8, 8, std::vector<rules::Terrain>(64, rules::Terrain::open)};
            rules::Participant target;
            target.id = 1;
            target.name = target.definition = "Legacy target";
            target.side = rules::Side::party;
            target.cell = {0, 3};
            if (kind < 2)
            {
                target.character_profile = old.encode();
                target.character_record = profile.record;
            }
            encounter.participants.push_back(std::move(target));
            rules::Participant sorceress;
            sorceress.id = 2;
            sorceress.name = "Sorceress";
            sorceress.side = rules::Side::opposition;
            sorceress.cell = {5, 3};
            auto spells_only = caster(original::ClassSlot::magic_user, 9, {spell});
            // Quick permits NPC magic through its morale byte. A player-style
            // morale of zero would reject casting before rating any target.
            spells_only.morale = 0x80 + 50;
            spells_only.movement = 0;
            spells_only.attacks = {};
            sorceress.character_profile = spells_only.encode();
            encounter.participants.push_back(std::move(sorceress));
            fight.session = fight.module->create(std::move(encounter), 103);
            const auto canonical = fight.session->save();
            check((left_by_fight(*fight.session, "Legacy target").traits & mind) == 0,
                  "The synthetic legacy payload genuinely lacks the new trait");

            for (const int format : {29, 30, 31})
            {
                auto legacy = without_ally_ending(canonical);
                constexpr std::string_view header = "OGORIGINALCOMBAT 33";
                const auto header_at = legacy.find(header);
                check(header_at != std::string::npos, "The fixture uses Native checkpoint 33");
                if (format == 29)
                {
                    // The existing 8x8 Native layout: no plants or heights,
                    // and the empty cost count follows 72 spaced values.
                    std::size_t at = 0;
                    for (int value = 0; value < 72; ++value)
                    {
                        at = legacy.find(' ', at) + 1;
                    }
                    check(legacy.compare(at, 2, "0 ") == 0, "The legacy fixture has no costs");
                    legacy.erase(at, 2);
                }
                else if (format == 30)
                {
                    auto context = header_at + header.size() + 1;
                    for (int dimension = 0; dimension < 2; ++dimension)
                    {
                        context = legacy.find(' ', context) + 1;
                    }
                    check(legacy.compare(context, 4, "0 0 ") == 0,
                          "The old generic layout has neither Native context field");
                    legacy.erase(context, 4);
                }
                legacy.replace(header_at, header.size(),
                               "OGORIGINALCOMBAT " + std::to_string(format));
                auto restored = fight.module->restore(legacy);
                check(
                    restored->save() == canonical,
                    "Legacy Native mind eligibility leaves the established resave bytes unchanged: " +
                        std::to_string(format));
                std::string decisions;
                play_until(
                    *restored,
                    [&](const std::string &actor)
                    {
                        auto command = order(*restored, actor == "Sorceress" ? "quick" : "end");
                        decisions += "\nround " + std::to_string(restored->snapshot().round) + " " +
                                     actor + ": " + command.verb;
                        return command;
                    },
                    [&]
                    {
                        return logged(*restored, "{name} casts {spell}.") > 0 ||
                               restored->snapshot().round > 5;
                    });
                const auto state = restored->snapshot();
                std::string context = "\nround " + std::to_string(state.round) + " outcome " +
                                      std::to_string(static_cast<int>(state.outcome)) + decisions;
                for (const auto &entry : state.log_entries)
                {
                    context += "\n" + entry.english;
                }
                check(
                    (logged(*restored, "{name} casts {spell}.") > 0) == (kind != 3),
                    "Restored Charm/Hold targets eligible minds and preserves monster immunity: " +
                        std::to_string(format) + "/" + std::to_string(kind) + "/" +
                        std::to_string(spell) + context);
            }
        }
    }
}

bool reaches(const rules::AreaOutlook &outlook, rules::EntityId id)
{
    return std::ranges::find(outlook.creatures, id, &rules::CreatureOutlook::id) !=
           outlook.creatures.end();
}

// Fireball against a white or red robe, from the battle's actual clock.
double native_robed_foe_loss(GoldBoxGame game, int robe_order, int phase, bool cast = false,
                             unsigned seed = 103)
{
    using original::ClassSlot;
    constexpr int casting_moon = 1700 + 250;
    auto robe = victim(100);
    robe.level = 10;
    robe.class_levels[static_cast<std::size_t>(ClassSlot::magic_user)] = 10;
    robe.saving_throws.fill(10);
    robe.effects.push_back({casting_moon, 0, 4 * robe_order + phase, false});
    const auto days = (phase + 2) % 4 * (robe_order == 1 ? 9 : 2);
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {47})},
                 {"Robe", rules::Side::opposition, {6, 5}, robe}},
                seed, {}, 100, game, false, false,
                [days](rules::Encounter &battle)
                {
                    battle.time_minutes = days * 1440;
                });
    fight.session = fight.module->restore(fight.session->save());
    auto &session = *fight.session;
    if (cast)
    {
        cast_now(session, "Mage", 47,
                 [&]
                 {
                     return aim_at_cell(session, {6, 5});
                 });
        return 100 - view_of(session.snapshot(), "Robe").hit_points;
    }
    const auto outlook = session.area_outlook(id_of(session, "Mage"), 47, {6, 5});
    check(outlook.has_value(), "The Fireball's outlook reaches the robe");
    return expected_loss(outlook_for(*outlook, id_of(session, "Robe")));
}

void native_robed_mages_save_by_their_moon()
{
    for (const auto title : {GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::death_knights_of_krynn})
    {
        for (const int robe : {1, 2})
        {
            const double neutral = native_robed_foe_loss(title, robe, 1);
            check(near(neutral, native_robed_foe_loss(title, robe, 3)) &&
                      native_robed_foe_loss(title, robe, 0) > neutral &&
                      native_robed_foe_loss(title, robe, 2) < neutral,
                  "The battle forecast applies the white or red robe's native save adjustment");
        }
    }
    bool saved_at_full_moon = false;
    for (unsigned seed = 1; seed <= 64 && !saved_at_full_moon; ++seed)
    {
        constexpr auto title = GoldBoxGame::death_knights_of_krynn;
        const auto low = native_robed_foe_loss(title, 2, 0, true, seed);
        const auto full = native_robed_foe_loss(title, 2, 2, true, seed);
        saved_at_full_moon = full < low;
    }
    check(saved_at_full_moon, "A red robe saves against the real Fireball on the marginal roll");
}

// A computer-run mage judges each aim of its Fireball to the last bit as that
// square's whole outlook does, though a damage spell's aims are judged from
// each creature's own terms, and it takes the best of them.
void native_party_fireball_takes_the_best_outlook(const std::vector<Placed> &placed,
                                                  const std::string &what)
{
    auto fight =
        arrange(placed, 103, {}, 100, GoldBoxGame::pool_of_radiance, false, false,
                [](rules::Encounter &battle)
                {
                    const std::vector<rules::Terrain> open_ground(400, rules::Terrain::open);
                    battle.battlefield = {20, 20, open_ground};
                });

    auto &session = *fight.session;
    const auto mage = id_of(session, "Mage");
    const auto lost = [&]
    {
        std::vector<rules::EntityId> ids;

        for (const auto &view : session.snapshot().combatants)
        {
            if (view.hit_points < view.max_hit_points && view.hit_points != 0)
            {
                ids.push_back(view.id);
            }
        }

        std::ranges::sort(ids);
        return ids;
    };
    const auto before = lost();

    std::vector<std::pair<std::vector<rules::EntityId>, rules::AreaSpellJudgement>> outlooks;
    std::optional<rules::AreaSpellJudgement> best;

    for (int y = 0; y < 20; ++y)
    {
        for (int x = 0; x < 20; ++x)
        {
            const auto outlook = session.area_outlook(mage, 47, {x, y});

            if (!outlook || outlook->creatures.empty())
            {
                continue;
            }

            std::vector<rules::EntityId> ids;

            for (const auto &creature : outlook->creatures)
            {
                ids.push_back(creature.id);
            }

            std::ranges::sort(ids);
            const auto judgement = rules::judge_area_spell(*outlook, {});

            if (judgement.cast && (!best || rules::better_area_aim(judgement, *best)))
            {
                best = judgement;
            }

            outlooks.emplace_back(std::move(ids), judgement);
        }
    }

    check(best.has_value() && before.empty(), "Some square is worth a Fireball");

    // The fight sets no limits of its own, so the session judges by the defaults.
    const rules::AreaSpellLimits default_limits;
    const auto judged_as_its_outlook = [&](const rules::JudgedAim &judged)
    {
        const auto aim_outlook = session.area_outlook(mage, 47, judged.aim);

        if (!aim_outlook)
        {
            return false;
        }

        const auto whole = rules::judge_area_spell(*aim_outlook, default_limits);
        return judged.judgement.cast == whole.cast &&
               judged.judgement.hurts_party_badly == whole.hurts_party_badly &&
               judged.judgement.gain == whole.gain && judged.judgement.cost == whole.cost &&
               judged.judgement.score == whole.score;
    };
    const auto judged_aims = session.area_judgements(mage, 47);

    check(!judged_aims.empty() && std::ranges::all_of(judged_aims, judged_as_its_outlook),
          what + ": every aim is judged as its outlook is");

    play_until(
        session,
        [&](const std::string &actor)
        {
            const bool aiming = !offered(session, "quick_magic");
            return order(session, actor != "Mage" ? "end" : aiming ? "quick" : "quick_magic");
        },
        [&]
        {
            return !lost().empty();
        });

    const auto reached = lost();
    check(std::ranges::any_of(outlooks,
                              [&](const auto &entry)
                              {
                                  return entry.first == reached && entry.second.cast &&
                                         !rules::better_area_aim(*best, entry.second);
                              }),
          what);
}

void native_party_fireball_aims_as_its_outlooks_judge()
{
    using original::ClassSlot;
    const auto mage = caster(ClassSlot::magic_user, 5, {47});
    const auto foe = victim(100);
    auto downed = victim(32);
    downed.hit_points = 0;

    const std::vector<Placed> several{{"Mage", rules::Side::party, {0, 0}, mage},
                                      {"Friend", rules::Side::party, {9, 5}, victim(200)},
                                      {"One", rules::Side::opposition, {8, 5}, foe},
                                      {"Two", rules::Side::opposition, {10, 6}, foe},
                                      {"Three", rules::Side::opposition, {15, 14}, foe}};
    native_party_fireball_takes_the_best_outlook(
        several, "The Fireball takes the best of several creatures caught");

    const std::vector<Placed> hurt{{"Mage", rules::Side::party, {0, 0}, mage},
                                   {"Friend", rules::Side::party, {9, 5}, victim(32)},
                                   {"One", rules::Side::opposition, {8, 5}, foe},
                                   {"Two", rules::Side::opposition, {10, 5}, foe},
                                   {"Three", rules::Side::opposition, {9, 4}, foe},
                                   {"Four", rules::Side::opposition, {9, 6}, foe},
                                   {"Far", rules::Side::opposition, {15, 14}, foe}};
    native_party_fireball_takes_the_best_outlook(
        hurt, "The Fireball spares a member it would badly hurt");

    const std::vector<Placed> lying{{"Mage", rules::Side::party, {0, 0}, mage},
                                    {"Friend", rules::Side::party, {9, 5}, downed},
                                    {"One", rules::Side::opposition, {8, 5}, foe},
                                    {"Two", rules::Side::opposition, {10, 5}, foe},
                                    {"Far", rules::Side::opposition, {15, 14}, foe}};
    native_party_fireball_takes_the_best_outlook(lying,
                                                 "The Fireball leaves a downed member alone");
}

// The chance a party mage's Stinking Cloud sickens a Dark Queen foe (save
// 10 against poison) that bears the given native effect, or none.
double native_foe_sickened(int native_effect)
{
    using original::ClassSlot;
    auto foe = victim(100);
    foe.level = 10;
    foe.saving_throws = {10, 10, 10, 10, 10};
    if (native_effect != 0)
    {
        foe.effects.push_back(
            {original::canonical_effect(native_effect, GoldBoxGame::dark_queen_of_krynn), 0, 255,
             false});
    }
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {34})},
                 {"Foe", rules::Side::opposition, {3, 3}, foe}},
                103, {}, 100, GoldBoxGame::dark_queen_of_krynn);
    const auto &session = *fight.session;
    const auto outlook = session.area_outlook(id_of(session, "Mage"), 34, {3, 3});
    check(outlook.has_value(), "The cloud's outlook reaches the foe");
    return outlook_for(*outlook, id_of(session, "Foe")).disabled;
}

void later_stinking_cloud_exposure(GoldBoxGame game)
{
    const bool c_engine =
        game == GoldBoxGame::dark_queen_of_krynn || game == GoldBoxGame::unlimited_adventures;
    const auto cloud = [&](original::Combatant target, unsigned seed)
    {
        auto mage = caster(original::ClassSlot::magic_user, 12, {34});
        mage.initiative_bonus = 25;
        return arrange({{"Mage", rules::Side::party, {1, 3}, mage},
                        {"Target", rules::Side::opposition, {4, 3}, target},
                        {"Witness", rules::Side::opposition, {7, 6}, victim(100)}},
                       seed, {}, 100, game);
    };
    const auto expose = [](rules::CombatSession &session)
    {
        cast_now(session, "Mage", 34,
                 [&]
                 {
                     return aim_at_cell(session, {4, 3});
                 });
    };
    for (int kind : {0, 1, 2, 3, 4})
    {
        auto record = kobold_record();
        record.game = game;
        record.max_hit_points = 100;
        record.target_flags = kind == 1 ? 8 : kind == 2 ? 16 : 0;
        record.undead_level = kind == 3 ? 1 : 0;
        auto target = original::combatant_from_record(record, {});
        target.saving_throws.fill(19);
        if (kind == 4)
        {
            target.effects.push_back({original::canonical_effect(0x8F, game), 0, 255, false});
        }
        const bool eligible = kind == 0 || (kind == 4 && !c_engine);
        auto fight = cloud(target, 137);
        auto &session = *fight.session;
        auto preview = session.area_outlook(id_of(session, "Mage"), 34, {4, 3});
        check(preview && (outlook_for(*preview, id_of(session, "Target")).disabled > 0) == eligible,
              "The terrain forecast reads the native undead, immunity and effect gates");
        std::vector<RolledDie> rolls;
        {
            DiceTally tally(rolls);
            expose(session);
        }
        check(std::ranges::count(rolls, 4, &RolledDie::sides) == (eligible ? 1 : 0) &&
                  std::ranges::count(rolls, 20, &RolledDie::sides) == (eligible ? 1 : 0),
              "An ineligible creature spends neither a saving throw nor a duration roll");
    }
    for (const bool save : {false, true})
    {
        std::set<int> durations;
        for (unsigned seed = 1; seed <= 100 && durations.size() < 4; ++seed)
        {
            auto target = victim(100);
            target.saving_throws.fill(save ? -30 : 50);
            auto fight = cloud(target, seed);
            expose(*fight.session);
            const auto left = left_by_fight(*fight.session, "Target");
            const auto hit =
                std::ranges::find(left.effects, save ? 30 : 31, &original::Effect::code);
            if (hit != left.effects.end())
            {
                durations.insert(hit->minutes);
            }
        }
        check(durations == std::set<int>{2, 3, 4, 5},
              "Native 1d4+1 duration for game " + std::to_string(static_cast<int>(game)) +
                  (save ? " on a save" : " on a failed save") + " produced " +
                  std::to_string(durations.size()) + " distinct durations");
    }
    // A resistant creature that stays on the tile would expose an erroneous
    // round-end application even though no earlier cough or nausea blocks it.
    auto target = victim(100);
    target.magic_resistance = 255;
    target.movement = 10;
    auto fight = cloud(target, 23);
    auto &session = *fight.session;
    expose(session);
    check(logged(session, "{name} is unaffected.") == 1, "Initial terrain resistance runs once");
    const auto round = session.snapshot().round;
    std::vector<RolledDie> idle;
    {
        DiceTally tally(idle);
        play_until(
            session,
            [&](const auto &)
            {
                return order(session, "end");
            },
            [&]
            {
                return session.snapshot().round > round;
            });
    }
    check(std::ranges::count(idle, 4, &RolledDie::sides) == 0 &&
              logged(session, "{name} is unaffected.") == 1,
          "A stationary round end spends no stench roll");
    until_turn_of(session, "Target");
    std::vector<RolledDie> step;
    {
        DiceTally tally(step);
        check(session.submit(order(session, "move", {}, rules::Cell{4, 4})),
              "Enter the neighboring cloud square");
    }
    check(std::ranges::count(step, 4, &RolledDie::sides) == 1,
          "Taking a step into the cloud checks exposure again");
}

void coughing_interrupts_only_a_susceptible_caster(GoldBoxGame game)
{
    for (const bool resist : {false, true})
    {
        bool verified = false;
        for (unsigned seed = 1; seed <= 128 && !verified; ++seed)
        {
            auto priest = caster(original::ClassSlot::cleric, 12, {1});
            priest.saving_throws.fill(-30);
            priest.magic_resistance = resist ? 255 : 0;
            auto mage = caster(original::ClassSlot::magic_user, 8, {34});
            auto fight = arrange({{"Priest", rules::Side::opposition, {4, 3}, priest},
                                  {"Mage", rules::Side::party, {1, 3}, mage}},
                                 seed, {}, 100, game);
            auto &session = *fight.session;
            if (actor_name(session) != "Priest")
            {
                continue;
            }
            check(session.submit(*cast_command(session, 1)), "The priest begins casting Bless");
            if (actor_name(session) != "Mage")
            {
                continue;
            }
            check(session.submit(*cast_command(session, 34)),
                  "The intervening mage starts the cloud");
            const auto aim = aim_at_cell(session, {4, 3});
            if (!aim || actor_name(session) != "Mage")
            {
                continue;
            }
            check(session.submit(*aim), "Place the cloud before the priest finishes");
            const auto left = left_by_fight(session, "Priest");
            if (!resist &&
                std::ranges::find(left.effects, 30, &original::Effect::code) == left.effects.end())
            {
                continue;
            }
            check((logged(session, "{name} loses a spell.") == 1) == !resist &&
                      (std::ranges::find(left.spells, 1) != left.spells.end()) == resist,
                  "Only an applied cough consumes the pending memorized copy");
            if (!resist)
            {
                check(view_of(session.snapshot(), "Priest").initiative == 0 ||
                          session.snapshot().round > 1,
                      "Applied coughing ends the disrupted caster's actions");
            }
            verified = true;
        }
        check(verified, "Exercise a cloud during a pending native spell");
    }
}

// Dark Queen's saving throw takes its effects' bonuses from trigger group
// 0Ch (fxcore.c, fx_trigger_group): Barkskin (13) saves 1 better against
// what is not magic (effects.c, fx_barkskin). A magic stone (78) is not in
// the group, so it does not help as Secret's luckstone does.
void native_save_bonuses_follow_their_trigger_group()
{
    constexpr int barkskin = 13, magic_stone = 78;
    const double plain = native_foe_sickened(0);
    check(plain > 0, "The cloud may sicken the foe");
    check(native_foe_sickened(barkskin) < plain, "Barkskin saves 1 better against the cloud");
    check(near(native_foe_sickened(magic_stone), plain), "A magic stone does not help the save");
}

// A party member's outlook for its Fireball (docs/CAMPAIGN-GUIDE.md, Party
// area spells): each creature's 5d6, rolled once for all, weighed with its
// save, the whole on a failed one and half on a made one; a friend's Hit
// Points as they are, a foe's estimated from its Hit Dice (4.5 a die).
void a_fireball_outlook_weighs_each_save()
{
    using original::ClassSlot;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 0}, caster(ClassSlot::magic_user, 5, {47})},
                 {"Friend", rules::Side::party, {5, 4}, victim(100)},
                 {"Foe", rules::Side::opposition, {6, 5}, victim(100)}},
                103);
    const auto &session = *fight.session;
    const auto outlook = session.area_outlook(id_of(session, "Mage"), 47, {6, 5});
    check(outlook.has_value() && outlook->creatures.size() == 2,
          "Fireball's outlook reaches the friend and the foe");
    // Each way 5d6 falls; a victim saves only on a natural 20.
    double whole = 0, half = 0;
    std::vector<double> totals(31, 0.0);
    for (int way = 0; way < 7776; ++way)
    {
        int total = 0;
        for (int die = 0, rest = way; die < 5; ++die, rest /= 6)
        {
            total += rest % 6 + 1;
        }
        whole += total / 7776.0;
        half += (total / 2) / 7776.0;
        totals[static_cast<std::size_t>(total)] += 1 / 7776.0;
    }
    const auto &ally = outlook_for(*outlook, id_of(session, "Friend"));
    check(ally.ally && ally.hit_points == 100 && ally.max_hit_points == 100 &&
              near(expected_loss(ally), 0.95 * whole + 0.05 * half) &&
              near(ally.loss[30], 0.95 * totals[30]),
          "The friend loses the whole 5d6 unless it saves, half if it does");
    const auto &foe = outlook_for(*outlook, id_of(session, "Foe"));
    check(!foe.ally && foe.hit_points == 5 && foe.max_hit_points == 5,
          "A foe of one Hit Die is taken for 5 Hit Points, not its own 100");
    double felled_saving = 0;
    for (int total = 10; total <= 30; ++total)
    {
        felled_saving += totals[static_cast<std::size_t>(total)];
    }
    check(near(outlook->every_enemy_down, 0.95 + 0.05 * felled_saving),
          "The foe goes down unless it saves and the dice fall under 10");
    const auto judgement = rules::judge_area_spell(*outlook, {});
    check(judgement.cast && !judgement.hurts_party_badly,
          "A friend's light burn is worth the foe's likely fall");
}

// Cone of Cold reaches a friend between the caster and its aim, and a
// Lightning Bolt runs on past its aim into a friend there, each as the
// rules' own shapes draw them (path_area, bolt_walk).
void cone_and_bolt_outlooks_reach_friends()
{
    using original::ClassSlot;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 10, {192, 51})},
                 {"Friend", rules::Side::party, {2, 3}, victim(30)},
                 {"Foe", rules::Side::opposition, {4, 3}, victim(200)},
                 {"Beyond", rules::Side::party, {6, 3}, victim(30)}},
                211, {}, 100, GoldBoxGame::curse_of_the_azure_bonds);
    const auto &session = *fight.session;
    const auto mage = id_of(session, "Mage"), ally = id_of(session, "Friend"),
               foe = id_of(session, "Foe"), beyond = id_of(session, "Beyond");
    const auto cone = session.area_outlook(mage, 192, {4, 3});
    check(cone && reaches(*cone, foe) && reaches(*cone, ally) && !reaches(*cone, beyond) &&
              expected_loss(outlook_for(*cone, ally)) > 15,
          "Cone of Cold aimed at the foe reaches the friend before it");
    const auto bolt = session.area_outlook(mage, 51, {4, 3});
    check(bolt && reaches(*bolt, foe) && reaches(*bolt, beyond) && !reaches(*bolt, ally) &&
              expected_loss(outlook_for(*bolt, beyond)) > 15,
          "Lightning Bolt aimed at the foe runs on into the friend beyond it");
    check(!rules::judge_area_spell(*cone, {}).cast && !rules::judge_area_spell(*bolt, {}).cast,
          "Neither is cast so: the friends would likely go down");
}

// A party mage on Quick, with Quick magic, plays its turns while the others
// end theirs, until it casts or six rounds pass, under these limits when
// given (the Options reach the fight through the rules module): how many
// spells it cast, and its friend's Hit Points left.
std::pair<int, int> quick_mage_plays(Fight fight, std::optional<rules::AreaSpellLimits> limits)
{
    if (limits)
    {
        fight.module->limit_party_area_spells(*limits);
        fight.session = fight.module->restore(fight.session->save());
    }
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            // A spell coming due is aimed by Quick.
            const bool aiming = !offered(session, "quick_magic");
            return order(session, actor != "Mage" ? "end" : aiming ? "quick" : "quick_magic");
        },
        [&]
        {
            return logged(session, "{name} casts {spell}.") > 0 || session.snapshot().round > 6;
        });
    return {logged(session, "{name} casts {spell}."),
            view_of(session.snapshot(), "Friend").hit_points};
}

// Limits that let a party member risk anything.
constexpr rules::AreaSpellLimits reckless{1.0, 0.0, 0.0, 0.0, 1.0};

// A party mage on Quick with only Cone of Cold, its friend between it and
// the foe in a corridor, finds no aim its player's limits allow and casts
// none; the original's AI cones through a friend (Cone of Cold keeps none
// clear). With limits that risk anything the same mage cones them both.
void a_quick_mage_keeps_its_cone_off_a_friend()
{
    using original::ClassSlot;
    std::vector<rules::Cell> walls;
    for (int x = 0; x < 8; ++x)
    {
        walls.push_back({x, 2});
        walls.push_back({x, 4});
    }
    const auto fight = [&]
    {
        return arrange({{"Mage",
                         rules::Side::party,
                         {0, 3},
                         caster(ClassSlot::magic_user, 10, {192, 192, 192})},
                        {"Friend", rules::Side::party, {1, 3}, victim(30)},
                        {"Foe", rules::Side::opposition, {3, 3}, victim(200)}},
                       223, walls, 100, GoldBoxGame::curse_of_the_azure_bonds);
    };
    const auto [cast, friend_left] = quick_mage_plays(fight(), std::nullopt);
    check(cast == 0 && friend_left == 30, "A Quick mage casts no Cone of Cold through its friend");
    const auto [reckless_cast, reckless_friend_left] = quick_mage_plays(fight(), reckless);
    check(reckless_cast > 0 && reckless_friend_left < 30,
          "With limits that risk anything it cones its friend too");
}

// Treasures' computer (the 256-color engine's) aims a Lightning Bolt at the
// enemy it singles out, and the bolt runs on beyond; a party mage on Quick
// weighs the friend beyond it and casts none, or with limits that risk
// anything, bolts them both.
void a_treasures_party_mage_keeps_its_bolt_off_a_friend()
{
    using original::ClassSlot;
    const auto fight = [&]
    {
        return arrange(
            {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 5, {51, 51})},
             {"Foe", rules::Side::opposition, {4, 3}, victim(200)},
             {"Friend", rules::Side::party, {5, 3}, victim(12)}},
            239, {}, 100, GoldBoxGame::treasures_of_the_savage_frontier);
    };
    const auto [cast, friend_left] = quick_mage_plays(fight(), std::nullopt);
    check(cast == 0 && friend_left == 12,
          "A Quick mage casts no bolt that runs on into its friend");
    const auto [reckless_cast, reckless_friend_left] = quick_mage_plays(fight(), reckless);
    check(reckless_cast > 0 && reckless_friend_left < 12,
          "With limits that risk anything it bolts its friend too");
}

// A party mage on Quick weighs its Wand of Fireballs as the wand casts it,
// at level 6 (range 16), not at its own level 10 (range 20): with the only
// foe beyond the wand's reach it leaves the wand alone, where it once took
// the wand up on its own range and gave the aim up on the wand's; with the
// foe within reach it fires.
void a_quick_mage_weighs_a_wand_at_the_wands_level()
{
    using original::ClassSlot;
    const auto plays = [](rules::Cell foe, std::uint64_t seed)
    {
        auto mage = caster(ClassSlot::magic_user, 10, {});
        mage.items = {{0, true, false, 14, true, {47, 0, 0}, 30, 0}};
        auto fight =
            arrange({{"Mage", rules::Side::party, {0, 3}, mage},
                     {"Foe", rules::Side::opposition, foe, victim(200)}},
                    seed, {}, 100, GoldBoxGame::curse_of_the_azure_bonds, false, false,
                    [](rules::Encounter &encounter)
                    {
                        encounter.battlefield = {
                            24, 8, std::vector<rules::Terrain>(24 * 8, rules::Terrain::open)};
                    });
        auto &session = *fight.session;
        until_turn_of(session, "Mage");
        session.submit(order(session, "quick_magic"));
        return std::pair{logged(session, "{name} uses an item."),
                         logged(session, "{name} aborts the spell.")};
    };
    int far_uses = 0, far_aborts = 0, near_uses = 0, near_aborts = 0;
    for (std::uint64_t seed = 1; seed <= 20; ++seed)
    {
        const auto [uses, aborts] = plays({21, 3}, seed);
        far_uses += uses;
        far_aborts += aborts;
        const auto [near_use, near_abort] = plays({14, 3}, seed);
        near_uses += near_use;
        near_aborts += near_abort;
    }
    check(far_uses == 0 && far_aborts == 0,
          "A Quick mage takes up no Wand of Fireballs whose own reach falls short of the foe");
    check(near_uses > 0 && near_aborts == 0, "With the foe within the wand's reach it fires");
}

// Secret's Dispel Magic tries each creature in its area once, as the rules
// play it (the original tried its first target again and again:
// docs/CAMPAIGN-GUIDE.md, Bugs), and the outlook weighs each so: a friend's
// Haste lost is a cost, a held friend freed and a foe's Haste lost gains.
void secret_dispel_outlook_weighs_each_creature()
{
    using original::ClassSlot;
    const auto with = [](int code)
    {
        auto c = creature(30, 1);
        c.effects = {{code, 5, 7, false}};
        return c;
    };
    const auto start = [&](int cleric_level)
    {
        return arrange(
            {{"Cleric", rules::Side::party, {0, 3}, caster(ClassSlot::cleric, cleric_level, {41})},
             {"Hasted", rules::Side::party, {4, 3}, with(39)},
             {"Held", rules::Side::party, {4, 4}, with(52)},
             {"Foe", rules::Side::opposition, {5, 3}, with(39)}},
            229, {}, 100, GoldBoxGame::secret_of_the_silver_blades);
    };
    auto even = start(7);
    const auto &session = *even.session;
    const auto outlook = session.area_outlook(id_of(session, "Cleric"), 41, {4, 3});
    check(outlook.has_value(), "Dispel Magic has an outlook");
    const auto &hasted = outlook_for(*outlook, id_of(session, "Hasted"));
    const auto &held = outlook_for(*outlook, id_of(session, "Held"));
    const auto &foe = outlook_for(*outlook, id_of(session, "Foe"));
    check(near(hasted.helps_lost, 0.5) && near(held.freed, 0.5) && near(foe.helps_lost, 0.5),
          "At the effects' own level each creature keeps each of them half the time");
    check(rules::judge_area_spell(*outlook, {}).cast,
          "Freeing a held friend is worth a friend's Haste");
    auto sure = start(20);
    auto &dispelling = *sure.session;
    const auto certain = dispelling.area_outlook(id_of(dispelling, "Cleric"), 41, {4, 3});
    check(certain && near(outlook_for(*certain, id_of(dispelling, "Foe")).helps_lost, 1.0) &&
              near(outlook_for(*certain, id_of(dispelling, "Held")).freed, 1.0),
          "Far above the effects' level, every one goes");
    cast_now(dispelling, "Cleric", 41,
             [&]
             {
                 return aim_at_cell(dispelling, {4, 3});
             });
    for (const auto *name : {"Hasted", "Held", "Foe"})
    {
        check(left_by_fight(dispelling, name).effects.empty(),
              std::string(name) + " is dispelled too, as the outlook said");
    }
}

// Sleep that would take a friend standing beside an able foe counts as
// felling it, and is not cast so; aimed at the foe alone, it is.
void sleep_outlook_counts_a_friend_beside_a_foe()
{
    using original::ClassSlot;
    auto fight =
        arrange({{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 1, {21})},
                 {"Friend", rules::Side::party, {4, 3}, creature(8, 1)},
                 {"Foe", rules::Side::opposition, {5, 3}, creature(8, 1)}},
                227);
    const auto &session = *fight.session;
    const auto mage = id_of(session, "Mage"), ally = id_of(session, "Friend"),
               foe = id_of(session, "Foe");
    const auto both = session.area_outlook(mage, 21, {4, 3});
    check(both && near(outlook_for(*both, ally).disabled, 1.0) &&
              outlook_for(*both, ally).enemy_beside && near(outlook_for(*both, foe).disabled, 1.0),
          "Sleep there takes the friend beside the foe, and the foe");
    check(!rules::judge_area_spell(*both, {}).cast,
          "A friend asleep beside a foe is as good as down");
    const auto foe_alone = session.area_outlook(mage, 21, {6, 3});
    check(foe_alone && !reaches(*foe_alone, ally) && rules::judge_area_spell(*foe_alone, {}).cast,
          "Sleep beyond the foe takes the foe alone, and is cast");
}

// A monster's caster keeps the original's AI (combatai.pas, DecideCastSpell):
// Lightning Bolt keeps no friend clear, so it bolts the fighter though its
// own orc stands beyond, where the bolt runs on.
void a_monster_bolts_through_its_own()
{
    using original::ClassSlot;
    auto shaman = caster(ClassSlot::magic_user, 5, {51, 51, 51});
    shaman.morale = 0x80 + 50;
    auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, creature(50)},
                          {"Orc", rules::Side::opposition, {1, 3}, victim(60)},
                          {"Shaman", rules::Side::opposition, {6, 3}, shaman}},
                         233);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            return order(session, actor == "Shaman" ? "quick" : "end");
        },
        [&]
        {
            return logged(session, "{name} casts {spell}.") > 0 || session.snapshot().round > 10;
        });
    check(logged(session, "{name} casts {spell}.") > 0 &&
              view_of(session.snapshot(), "Orc").hit_points < 60,
          "The shaman's bolt runs on into its own orc");
}

// The AI steps only onto an empty square, so a monster behind another in a
// corridor waits rather than share its square (combatai.pas, AiMoveStep).
void the_ai_never_shares_a_square()
{
    auto kobold = creature(30, 0);
    kobold.morale = 0x80 + 50;
    std::vector<rules::Cell> walls;
    for (int x = 0; x < 8; ++x)
    {
        walls.push_back({x, 2});
        walls.push_back({x, 4});
    }
    auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, creature(200)},
                          {"Kobold 1", rules::Side::opposition, {5, 3}, kobold},
                          {"Kobold 2", rules::Side::opposition, {6, 3}, kobold}},
                         197, walls);
    auto &session = *fight.session;
    bool shared = false;
    all_quick(
        session,
        [&]
        {
            const auto state = session.snapshot();
            std::set<std::pair<int, int>> taken;
            for (const auto &unit : state.combatants)
            {
                shared =
                    shared || (unit.conscious && !taken.insert({unit.cell.x, unit.cell.y}).second);
            }
            return shared;
        },
        6);
    check(!shared, "No two creatures stand on one square");
    check(logged(session, "{name} takes a defensive stance.") > 0,
          "The kobold behind waits its turn");
}

// Playback must use the route actually taken, including its detours.
bool check_walk_cues(const rules::CombatSession &session, const std::string &name)
{
    const auto state = session.snapshot();
    const auto &mover = view_of(state, name);
    const auto steps = session.movement_cues();
    if (steps.empty())
    {
        return false;
    }
    auto at = steps.front().from;
    for (const auto &step : steps)
    {
        check(step.actor == mover.id && step.from == at, "The walking cues join in order");
        const auto dx = std::abs(step.to.x - at.x), dy = std::abs(step.to.y - at.y);
        check(std::max(dx, dy) == 1 && !blocks_movement(state.battlefield.at(step.to)),
              "A walking cue advances a square without crossing a wall");
        at = step.to;
    }
    check(at == mover.cell && steps.back().facing_left == mover.facing_left,
          "The last walking cue agrees with the resolved square and facing");
    return steps.size() > 1;
}

// A monster whose turn leaves it stuck with no way to fight takes the
// shortest way round walls (a departure from the original,
// docs/PROJECT-REFERENCE.md): a kobold in a cup that opens away from the fighter
// walks out of it and reaches him.
void the_ai_walks_around_walls()
{
    auto kobold = creature(30, 0);
    kobold.morale = 0x80 + 50;
    const std::vector<rules::Cell> cup{{3, 2}, {4, 2}, {5, 2}, {6, 2},
                                       {3, 3}, {3, 4}, {6, 3}, {6, 4}};
    auto fight = arrange({{"Fighter", rules::Side::party, {4, 0}, creature(200)},
                          {"Kobold", rules::Side::opposition, {4, 3}, kobold}},
                         197, cup);
    auto &session = *fight.session;
    const auto beside = [&]
    {
        const auto state = session.snapshot();
        const auto fighter = view_of(state, "Fighter").cell;
        const auto cell = view_of(state, "Kobold").cell;
        return std::max(std::abs(cell.x - fighter.x), std::abs(cell.y - fighter.y)) <= 1;
    };
    bool showed_route = false;
    play_until(
        session,
        [&](const std::string &)
        {
            const auto state = session.snapshot();
            return order(session, state.actor == view_of(state, "Fighter").id ? "guard" : "quick");
        },
        [&]
        {
            showed_route |= check_walk_cues(session, "Kobold");
            return beside() || session.snapshot().round > 8;
        },
        2000);
    check(showed_route, "The enemy reports its intermediate squares");
    check(beside(), "The kobold walks out of the cup to the fighter");
}

void a_quick_fighter_hunts_kobolds_around_a_wall()
{
    for (const bool magic : {false, true})
    {
        for (const bool enclosed : {false, true})
        {
            auto fighter = creature(200);
            fighter.thac0 = 0;
            fighter.movement = 4;
            auto kobold = creature(40, 1);
            kobold.morale = 0x80 + 50;
            auto fight =
                arrange({{"Fighter", rules::Side::party, {4, 4}, fighter},
                         {"Kobold", rules::Side::opposition, {18, 4}, kobold}},
                        197, {}, 100, GoldBoxGame::pool_of_radiance, false, false,
                        [enclosed](rules::Encounter &encounter)
                        {
                            encounter.battlefield = {
                                22, 8, std::vector<rules::Terrain>(22 * 8, rules::Terrain::open)};
                            auto &board = encounter.battlefield;
                            for (int y = 0; y < (enclosed ? board.height : 7); ++y)
                            {
                                board.terrain[static_cast<std::size_t>(y * board.width + 8)] =
                                    rules::Terrain::obstacle;
                            }
                        });
            auto &session = *fight.session;
            auto attacks = [&]
            {
                return logged(session, "{attacker} hits {name} for {damage}.", "Fighter") ||
                       logged(session, "{attacker} misses {name}.", "Fighter");
            };
            bool rounded_wall = false, showed_route = false;
            play_until(
                session,
                [&](const std::string &actor)
                {
                    rounded_wall |= view_of(session.snapshot(), "Fighter").cell.x > 8;
                    return actor == "Fighter" ? choose_quick_command(session, magic)
                                              : order(session, "end");
                },
                [&]
                {
                    showed_route |= check_walk_cues(session, "Fighter");
                    return attacks() || session.snapshot().round > 12;
                },
                250);
            check(enclosed || showed_route, "Quick reports the intermediate squares");
            check(enclosed ? !attacks() && !rounded_wall : rounded_wall && attacks(),
                  "Quick reaches and attacks the kobold only if there is a route around the wall");
        }
    }
}

// A party member on Quick casts only with Quick magic on (Curse's reference
// card: ALT M toggles magic for characters set to Quick).
void quick_magic_lets_the_party_cast()
{
    using original::ClassSlot;
    const auto casts = [](const std::string &verb)
    {
        auto fight = arrange(
            {{"Mage", rules::Side::party, {0, 3}, caster(ClassSlot::magic_user, 3, {15, 15, 15})},
             {"Kobold", rules::Side::opposition, {6, 3}, creature(50, 0)}},
            181);
        auto &session = *fight.session;
        play_until(
            session,
            [&](const std::string &)
            {
                return order(session,
                             session.snapshot().actor == view_of(session.snapshot(), "Mage").id
                                 ? verb
                                 : "quick");
            },
            [&]
            {
                return session.snapshot().round > 3;
            },
            2000);
        return logged(session, "{name} casts {spell}.") > 0;
    };
    check(!casts("quick"), "With Quick magic off the mage casts nothing");
    check(casts("quick_magic"), "With Quick magic on the mage casts");
}

void a_quick_mage_uses_sleep_on_vulnerable_goblins()
{
    for (const auto &[magic, goblin_level] : {std::pair{false, 1}, {true, 1}, {true, 6}})
    {
        auto mage = caster(original::ClassSlot::magic_user, 1, {21});
        mage.initiative_bonus = 15;
        const auto goblin = creature(10, goblin_level);
        auto fight = arrange({{"Mage", rules::Side::party, {1, 3}, mage},
                              {"Gimli", rules::Side::party, {0, 0}, creature(30)},
                              {"Goblin Guard 1", rules::Side::opposition, {4, 2}, goblin},
                              {"Goblin Guard 2", rules::Side::opposition, {4, 3}, goblin},
                              {"Goblin Guard 3", rules::Side::opposition, {4, 4}, goblin}},
                             181);
        auto &session = *fight.session;
        check(actor_name(session) == "Mage" && cast_command(session, 21).has_value(),
              "The acting mage can cast their memorized Sleep");
        const auto finish_mage = [&](const std::string &actor)
        {
            return actor == "Mage" ? choose_quick_command(session, magic, Searching::party)
                                   : order(session, "end");
        };
        play_until(
            session, finish_mage,
            [&]
            {
                return logged(session, "{name} casts {spell}.") > 0 ||
                       session.snapshot().round > 1 ||
                       session.snapshot().outcome != rules::Outcome::ongoing;
            },
            40);
        const bool should_cast = magic && goblin_level == 1;
        const auto state = session.snapshot();
        const auto cast =
            std::ranges::count(state.log_entries, "Mage casts Sleep.", &rules::LogEntry::english);
        check(cast == (should_cast ? 1 : 0),
              "Quick magic casts Sleep exactly once on a safe, vulnerable enemy group");
        for (const auto *name : {"Goblin Guard 1", "Goblin Guard 2", "Goblin Guard 3"})
        {
            check((view_of(state, name).status == "helpless") == should_cast,
                  "Sleep takes the vulnerable goblins only when Quick magic is on");
        }
        check(view_of(state, "Mage").status.empty() && view_of(state, "Gimli").status.empty(),
              "The goblin cluster can be put to sleep without disabling allies");
        const auto mage_after_turn = left_by_fight(session, "Mage");
        check(std::ranges::count(mage_after_turn.spells, 21) == (should_cast ? 0 : 1),
              "Sleep is spent only when the mage casts it");
    }
}

// A fleeing monster runs for the edge and gets away (combatai.pas, AiMoveStep).
void a_routed_monster_runs()
{
    auto coward = creature(20, 0);
    coward.hit_points = 2;
    coward.morale = 0x80 + 10;
    coward.movement = 12;
    auto slow = creature(50);
    slow.movement = 3;
    auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, slow},
                          {"Coward", rules::Side::opposition, {5, 3}, coward}},
                         191, {}, 50);
    auto &session = *fight.session;
    all_quick(
        session,
        [&]
        {
            return view_of(session.snapshot(), "Coward").fled;
        },
        10);
    check(view_of(session.snapshot(), "Coward").fled, "The coward runs off the field");
}

// A cleric on Quick turns undead in sight (combatai.pas, TurnUndeadAi).
void the_ai_turns_undead()
{
    auto fight = arrange({{"Cleric", rules::Side::party, {1, 3}, cleric(8)},
                          {"Skeleton", rules::Side::opposition, {5, 3}, undead(1)}},
                         193);
    auto &session = *fight.session;
    until_turn_of(session, "Cleric");
    session.submit(order(session, "quick"));
    check(view_of(session.snapshot(), "Skeleton").status == "gone",
          "The cleric destroys the skeleton");
}

// The petrifying gaze stones whom it looks at, unless a mirror turns a
// reflectable gaze back (effhndlr.pas, EffPetrifyingGaze).
void a_gaze_stones()
{
    const auto gaze_at = [](original::Combatant fighter)
    {
        auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, fighter},
                              {"Basilisk",
                               rules::Side::opposition,
                               {6, 3},
                               special({{83, 0, 0, false}, {127, 0, 0, false}})}},
                             197);
        auto &session = *fight.session;
        until_turn_of(session, "Basilisk");
        session.submit(order(session, "quick"));
        return session.snapshot();
    };
    check(view_of(gaze_at(victim()), "Fighter").status == "stoned", "The fighter is stoned");
    auto mirrored = victim();
    mirrored.mirror = true;
    auto basilisk = special({{83, 0, 0, false}, {127, 0, 0, false}});
    basilisk.saving_throws = {21, 21, 21, 21, 21};
    auto fight = arrange({{"Fighter", rules::Side::party, {0, 3}, mirrored},
                          {"Basilisk", rules::Side::opposition, {6, 3}, basilisk}},
                         197);
    auto &session = *fight.session;
    until_turn_of(session, "Basilisk");
    session.submit(order(session, "quick"));
    check(view_of(session.snapshot(), "Basilisk").status == "stoned" &&
              view_of(session.snapshot(), "Fighter").status.empty(),
          "A mirror turns the gaze back on the basilisk");
}

// A dragon breathes lightning in the first round for its maximum Hit Points,
// saved against for half (effhndlr.pas, EffBreatheLightning).
void a_dragon_breathes()
{
    auto dragon = special({{88, 0, 255, false}}, 40);
    dragon.hit_points = 25;
    auto fight = arrange({{"Fighter", rules::Side::party, {2, 3}, victim(100)},
                          {"Dragon", rules::Side::opposition, {5, 3}, dragon}},
                         199);
    auto &session = *fight.session;
    until_turn_of(session, "Dragon");
    session.submit(order(session, "quick"));
    const int lost = 100 - view_of(session.snapshot(), "Fighter").hit_points;
    check(logged(session, "{name} breathes.") == 1 && (lost == 40 || lost == 20),
          "The breath strikes for the dragon's 40, or 20 saved");
}

// The ankheg spits acid once a fight (effhndlr.pas, EffSpitAcid).
void an_ankheg_spits_once()
{
    auto fight = arrange({{"Fighter", rules::Side::party, {3, 3}, victim(500)},
                          {"Ankheg",
                           rules::Side::opposition,
                           {5, 3},
                           special({{121, 0, 0, false}, {80, 0, 0, false}}, 500)}},
                         211);
    auto &session = *fight.session;
    play_until(
        session,
        [&](const std::string &actor)
        {
            return order(session, actor == "Ankheg" ? "quick" : "end");
        },
        [&]
        {
            return session.snapshot().round > 25;
        },
        400);
    check(logged(session, "{name} spits acid.") == 1, "Once, and no more");
}

} // namespace

void run_computer_tests()
{
    for (auto game : {GoldBoxGame::treasures_of_the_savage_frontier,
                      GoldBoxGame::dark_queen_of_krynn, GoldBoxGame::unlimited_adventures})
    {
        later_stinking_cloud_exposure(game);
        coughing_interrupts_only_a_susceptible_caster(game);
    }
    the_ai_fights_to_the_end();
    a_lone_mage_stays();
    ua_spell_choice();
    early_spell_priorities();
    a_monster_casts();
    treasures_monster_aims_away_from_its_ally();
    a_fireball_outlook_weighs_each_save();
    cone_and_bolt_outlooks_reach_friends();
    a_quick_mage_keeps_its_cone_off_a_friend();
    a_quick_mage_weighs_a_wand_at_the_wands_level();
    a_treasures_party_mage_keeps_its_bolt_off_a_friend();
    secret_dispel_outlook_weighs_each_creature();
    sleep_outlook_counts_a_friend_beside_a_foe();
    a_monster_bolts_through_its_own();
    treasures_ai_casts_its_weightiest_spell(GoldBoxGame::treasures_of_the_savage_frontier);
    treasures_ai_casts_its_weightiest_spell(GoldBoxGame::pools_of_darkness);
    treasures_ai_casts_its_weightiest_spell(GoldBoxGame::dark_queen_of_krynn);
    treasures_ai_casts_its_weightiest_spell(GoldBoxGame::unlimited_adventures);
    native_ai_weighs_its_spells();
    native_area_aim_takes_bursts_as_they_go_off();
    native_party_fireball_aims_as_its_outlooks_judge();
    native_legacy_mind_targets_preserve_checkpoint_bytes();
    native_robed_mages_save_by_their_moon();
    native_save_bonuses_follow_their_trigger_group();
    quick_magic_lets_the_party_cast();
    a_quick_mage_uses_sleep_on_vulnerable_goblins();
    the_ai_never_shares_a_square();
    the_ai_walks_around_walls();
    a_quick_fighter_hunts_kobolds_around_a_wall();
    a_routed_monster_runs();
    the_ai_turns_undead();
    a_gaze_stones();
    a_dragon_breathes();
    an_ankheg_spits_once();
}

} // namespace combat_tests
