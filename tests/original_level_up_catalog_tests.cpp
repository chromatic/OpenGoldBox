// Every class of every original game, at every level it reaches.
//
// The characters come from the engine: each race, class, god, robe and knight's
// order its character creation allows in each GoldBoxGame. Each is trained one
// level at a time at a hall, as in play, and checked after every level against
// the tables of original_level_tables.h, which are copied from the games'
// sources, and against the rules below, each written from the routine it
// names. A game, class or career without a table here fails the test, and so
// does a table no character reaches.
//
// Covered elsewhere, and not repeated: the numbers of a new character
// (original_creation_tests.cpp), what a level does in a fight
// (original_combat_tests.cpp) and the pages a player trains through
// (training_hall_tests.cpp, ua_session_tests.cpp,
// godot/tests/training_spell_check.gd).

#include "original_creation_support.h"
#include "original_level_tables.h"
#include "test_support.h"

#include "opengold/buck_rogers_characters.h"
#include "opengold/buck_rogers_combat.h"
#include "opengold/buck_rogers_records.h"
#include "opengold/buck_rogers_rules.h"
#include "opengold/campaign_party.h"
#include "opengold/campaign_save.h"
#include "opengold/character_creator.h"
#include "opengold/gold_box_game.h"
#include "opengold/original.h"
#include "opengold/original_class_facts.h"
#include "opengold/original_combat.h"
#include "opengold/original_rules.h"
#include "opengold/original_spells.h"
#include "opengold/random_state.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using namespace opengold;
namespace tables = opengold::test::original_tables;

using original::ClassLevels;
using original::ClassSlot;
using original::KrynnOrders;
using original::Profession;
using original::Race;
using original::SpellSlots;
using rules::Ability;
using tables::ClassRow;
using test::check;

using Scores = rules::AbilityArray<int>;

constexpr std::array all_slots{ClassSlot::cleric,  ClassSlot::druid,  ClassSlot::fighter,
                               ClassSlot::paladin, ClassSlot::ranger, ClassSlot::magic_user,
                               ClassSlot::thief,   ClassSlot::monk};
// The Krynn games keep their knight in the monk's place.
constexpr ClassSlot knight_slot = ClassSlot::monk;
// The classes a hall trains, as the scripts' bits: all of them.
constexpr unsigned every_class = 0xFF;
constexpr int unlimited = 1000;

// ---------------------------------------------------------------------------
// The tables, read.

// The word at `at` (0 the first) of a list, or none past its end.
std::string_view word(std::string_view list, std::size_t at)
{
    for (std::size_t n = 0;; ++n)
    {
        const auto end = list.find(' ');
        if (n == at)
        {
            return list.substr(0, end);
        }
        if (end == std::string_view::npos)
        {
            return {};
        }
        list.remove_prefix(end + 1);
    }
}

std::size_t word_count(std::string_view list)
{
    return list.empty() ? 0 : static_cast<std::size_t>(std::ranges::count(list, ' ')) + 1;
}

int number(std::string_view text)
{
    int value = 0;
    const auto *const end = text.data() + text.size();
    const auto parsed = std::from_chars(text.data(), end, value);
    check(parsed.ec == std::errc{} && parsed.ptr == end,
          "A number of the table: '" + std::string(text) + "'");
    return value;
}

// The word for a level, the last one holding for the levels past it.
std::string_view held_word(std::string_view list, int level)
{
    return word(list, std::min(static_cast<std::size_t>(level), word_count(list)) - 1);
}

// A digit, or a letter from A for ten on.
int digit(char text)
{
    return text >= 'A' ? text - 'A' + 10 : text - '0';
}

int digit_at(std::string_view digits, std::size_t at)
{
    return at < digits.size() ? digit(digits[at]) : 0;
}

struct GameTables
{
    GoldBoxGame game{};
    std::span<const tables::ClassTable> classes;
    tables::Thac0Rows thac0;
    tables::SpellCounts spells;
    // What a hall asks for a level, in gold (chargen.pas, TrainingMenu).
    // Treasures asks it for each class; the kit's halls name their own price
    // (ua_session_tests.cpp).
    std::optional<std::uint32_t> fee;
    const tables::RobeLists *robes{};
};

const std::array games = std::to_array<GameTables>({
    {GoldBoxGame::pool_of_radiance, tables::pool_classes, tables::pool_thac0, tables::pool_spells,
     1000},
    {GoldBoxGame::curse_of_the_azure_bonds, tables::curse_classes, tables::curse_thac0,
     tables::curse_spells, 1000},
    {GoldBoxGame::secret_of_the_silver_blades, tables::secret_classes, tables::curse_thac0,
     tables::secret_spells, 0},
    {GoldBoxGame::gateway_to_the_savage_frontier, tables::curse_classes, tables::curse_thac0,
     tables::curse_spells, 1000},
    {GoldBoxGame::pools_of_darkness, tables::pools_of_darkness_classes,
     tables::pools_of_darkness_thac0, tables::pools_of_darkness_spells, 0},
    {GoldBoxGame::treasures_of_the_savage_frontier, tables::pools_of_darkness_classes,
     tables::pools_of_darkness_thac0, tables::pools_of_darkness_spells, 1000},
    {GoldBoxGame::unlimited_adventures, tables::pools_of_darkness_classes,
     tables::pools_of_darkness_thac0, tables::pools_of_darkness_spells, std::nullopt},
    {GoldBoxGame::champions_of_krynn, tables::champions_classes, tables::curse_thac0,
     tables::champions_spells, 0, &tables::champions_robes},
    {GoldBoxGame::death_knights_of_krynn, tables::death_knights_classes,
     tables::death_knights_thac0, tables::death_knights_spells, 0, &tables::death_knights_robes},
    {GoldBoxGame::dark_queen_of_krynn, tables::dark_queen_classes, tables::pools_of_darkness_thac0,
     tables::dark_queen_spells, 0, &tables::dark_queen_robes},
});

const GameTables &tables_of(GoldBoxGame game)
{
    const auto found = std::ranges::find(games, game, &GameTables::game);
    check(found != games.end(), std::string(game_title(game)) + " has no tables in this test");
    return *found;
}

// The later engines' cap on Pools of Darkness's design: Treasures and the kit
// share it, and Dark Queen most of it.
bool late_engine(GoldBoxGame game)
{
    return vga_engine(game) || game == GoldBoxGame::unlimited_adventures;
}

// Gateway trains one class a visit as Curse does, having its TrainingMenu.
bool one_class_a_visit(GoldBoxGame game)
{
    return game == GoldBoxGame::curse_of_the_azure_bonds ||
           game == GoldBoxGame::gateway_to_the_savage_frontier;
}

// ---------------------------------------------------------------------------
// What a character should be, tracked beside the engine's.

struct Expected
{
    const GameTables *rules{};
    Race race{};
    std::vector<ClassSlot> classes;
    KrynnOrders orders;
    Scores scores{};
    ClassLevels levels{};
    // A changed human's levels before, and its level then.
    ClassLevels earlier{};
    int level_at_change{};
    int experience{};

    [[nodiscard]] GoldBoxGame game() const
    {
        return rules->game;
    }

    [[nodiscard]] int level(ClassSlot slot) const
    {
        return original::level_in(levels, slot);
    }

    [[nodiscard]] int highest_level() const
    {
        return *std::ranges::max_element(levels);
    }

    // The levels its numbers count: an earlier class's too, once the new
    // class has passed them (classcal.pas, EarlierClassActive).
    [[nodiscard]] int active(ClassSlot slot) const
    {
        const bool earlier_counts = highest_level() > level_at_change;
        return level(slot) + (earlier_counts ? original::level_in(earlier, slot) : 0);
    }
};

std::string describe(const Expected &hero)
{
    std::string text(game_title(hero.game()));
    text += ", race " + std::to_string(static_cast<unsigned>(hero.race)) + ",";
    for (const auto slot : hero.classes)
    {
        text += " " + std::string(original::class_slot_id(slot, hero.game())) + " " +
                std::to_string(hero.level(slot));
    }
    for (const auto slot : all_slots)
    {
        if (const int before = original::level_in(hero.earlier, slot); before > 0)
        {
            text += ", once " + std::string(original::class_slot_id(slot, hero.game())) + " " +
                    std::to_string(before);
        }
    }
    text += ", god " + std::to_string(hero.orders.deity) + ", robe " +
            std::to_string(hero.orders.robe) + ", order " + std::to_string(hero.orders.knight);
    return text;
}

template <class Range> std::string listed(const Range &values)
{
    std::string text;
    for (const auto value : values)
    {
        text += (text.empty() ? "" : "/") + std::to_string(value);
    }
    return text;
}

void check_equal(const Expected &hero, std::string_view what, int found, int wanted)
{
    if (found != wanted)
    {
        check(false, describe(hero) + ": " + std::string(what) + " " + std::to_string(found) +
                         ", the original's " + std::to_string(wanted));
    }
}

template <class Range>
void check_equal(const Expected &hero, std::string_view what, const Range &found,
                 const Range &wanted)
{
    if (found != wanted)
    {
        check(false, describe(hero) + ": " + std::string(what) + " " + listed(found) +
                         ", the original's " + listed(wanted));
    }
}

ClassRow row_of(ClassSlot slot, const KrynnOrders &orders, GoldBoxGame game)
{
    const bool krynn = krynn_game(game);
    switch (slot)
    {
    case ClassSlot::cleric:
        return krynn && orders.deity > 4 ? ClassRow::neutral_cleric : ClassRow::cleric;
    case ClassSlot::fighter:
        return ClassRow::fighter;
    case ClassSlot::paladin:
        return ClassRow::paladin;
    case ClassSlot::ranger:
        return ClassRow::ranger;
    case ClassSlot::magic_user:
        return !krynn             ? ClassRow::magic_user
               : orders.robe == 1 ? ClassRow::white_robe
                                  : ClassRow::red_robe;
    case ClassSlot::thief:
        return ClassRow::thief;
    case knight_slot:
        return orders.knight == 1   ? ClassRow::crown_knight
               : orders.knight == 2 ? ClassRow::sword_knight
                                    : ClassRow::rose_knight;
    default:
        break;
    }
    check(false, std::string(game_title(game)) + ": class slot " +
                     std::to_string(static_cast<unsigned>(slot)) + " has no row in this test");
    return {};
}

// The rows some character reached, for the check that no table stands unused.
std::set<std::pair<GoldBoxGame, ClassRow>> &reached_rows()
{
    static std::set<std::pair<GoldBoxGame, ClassRow>> rows;
    return rows;
}

const tables::ClassTable &class_table(const Expected &hero, ClassSlot slot)
{
    const auto row = row_of(slot, hero.orders, hero.game());
    const auto found = std::ranges::find(hero.rules->classes, row, &tables::ClassTable::row);
    check(found != hero.rules->classes.end(), describe(hero) + ": no class table in this test");
    reached_rows().emplace(hero.game(), row);
    return *found;
}

// The experience of a class's level; none past the end of the table, or past
// level 40 in the games that go on by steps (XpForLevel, level_xp_threshold).
std::optional<int> experience_needed(const Expected &hero, ClassSlot slot, int level)
{
    if (level <= 1)
    {
        return 0;
    }
    const auto &table = class_table(hero, slot);
    const auto listed_levels = static_cast<int>(word_count(table.experience)) + 1;
    if (level <= listed_levels)
    {
        return number(word(table.experience, static_cast<std::size_t>(level) - 2));
    }
    constexpr int highest_level = 40;
    if (table.more_a_level == 0 || level > highest_level)
    {
        return std::nullopt;
    }
    return number(word(table.experience, word_count(table.experience) - 1)) +
           (level - listed_levels) * table.more_a_level;
}

// ---------------------------------------------------------------------------
// The levels a race, its scores and the game allow.

int by_score(int score, int below_17, int at_17, int above)
{
    return score < 17 ? below_17 : score == 17 ? at_17 : above;
}

// chargen.pas, TrainingMenu's switch on the race (train.c in the kit); Pool of
// Radiance's has only the fighters and the half-elf's cleric.
int realms_race_limit(Race race, ClassSlot slot, const Scores &scores, GoldBoxGame game)
{
    const bool pool = game == GoldBoxGame::pool_of_radiance;
    const int strength = scores[Ability::strength];
    const int intelligence = scores[Ability::intelligence];
    if (slot == ClassSlot::cleric && race == Race::half_elf)
    {
        return 5;
    }
    if (slot == ClassSlot::magic_user && !pool)
    {
        return race == Race::elf        ? by_score(intelligence, 9, 10, 11)
               : race == Race::half_elf ? by_score(intelligence, 6, 7, 8)
                                        : unlimited;
    }
    if (slot == ClassSlot::ranger && race == Race::half_elf)
    {
        return by_score(strength, 6, 7, 8);
    }
    if (slot != ClassSlot::fighter)
    {
        return unlimited;
    }
    switch (race)
    {
    case Race::dwarf:
        return by_score(strength, 7, 8, pool ? unlimited : 9);
    case Race::elf:
        return by_score(strength, 5, 6, 7);
    case Race::gnome:
        return by_score(strength, 5, 5, 6);
    case Race::half_elf:
        return by_score(strength, 6, 7, 8);
    case Race::halfling:
        return by_score(strength, 4, 5, 6);
    default:
        return unlimited;
    }
}

// death-knights-of-krynn/src/gdconsts.pas, racialLevelCaps, by the class
// slots, and dark-queen-of-krynn/src/c/chartab.c, max_level, by its classes:
// cleric, knight, fighter, paladin, ranger, magic-user, thief.
constexpr std::array krynn_races{Race::silvanesti_elf, Race::qualinesti_elf, Race::krynn_half_elf,
                                 Race::mountain_dwarf, Race::hill_dwarf,     Race::kender,
                                 Race::krynn_human};
constexpr std::array<std::array<int, 8>, 7> death_knights_limits{{
    {14, 0, 10, 12, 14, 14, 0, 0},
    {14, 0, 14, 0, 14, 14, 18, 0},
    {14, 0, 9, 0, 11, 10, 18, 10},
    {10, 0, 14, 8, 0, 0, 8, 0},
    {10, 0, 14, 0, 8, 0, 10, 0},
    {12, 0, 5, 0, 5, 0, 18, 0},
    {14, 0, 14, 14, 14, 14, 18, 14},
}};
constexpr std::array dark_queen_classes{
    ClassSlot::cleric, knight_slot,           ClassSlot::fighter, ClassSlot::paladin,
    ClassSlot::ranger, ClassSlot::magic_user, ClassSlot::thief};
constexpr std::array<std::array<int, 7>, 7> dark_queen_limits{{
    {40, 0, 10, 12, 40, 40, 0},
    {40, 0, 14, 0, 40, 40, 40},
    {40, 10, 9, 0, 11, 10, 40},
    {10, 0, 40, 8, 0, 0, 8},
    {10, 0, 40, 0, 8, 0, 10},
    {12, 0, 5, 0, 5, 0, 40},
    {40, 18, 40, 40, 40, 40, 40},
}};

int krynn_race_limit(Race race, ClassSlot slot, const Scores &scores, const KrynnOrders &orders,
                     GoldBoxGame game)
{
    if (game == GoldBoxGame::champions_of_krynn)
    {
        const bool limited = slot == ClassSlot::fighter || slot == ClassSlot::ranger;
        return race == Race::kender && limited ? by_score(scores[Ability::strength], 5, 6, 7)
                                               : unlimited;
    }
    const auto row = static_cast<std::size_t>(
        std::ranges::distance(krynn_races.begin(), std::ranges::find(krynn_races, race)));
    if (game == GoldBoxGame::death_knights_of_krynn)
    {
        return death_knights_limits.at(row).at(static_cast<std::size_t>(slot));
    }
    // The Sword and the Rose rise to their own limits, whatever the race
    // (train.c, train_hero).
    if (slot == knight_slot && orders.knight > 1)
    {
        return orders.knight == 3 ? 40 : 18;
    }
    const auto column = static_cast<std::size_t>(std::ranges::distance(
        dark_queen_classes.begin(), std::ranges::find(dark_queen_classes, slot)));
    return dark_queen_limits.at(row).at(column);
}

// gateway-to-the-savage-frontier/src/gdconsts.pas, levelCaps, and
// treasures-of-the-savage-frontier/src/gdconsts.pas, trainingLimits.
constexpr std::array gateway_limits{6, 6, 8, 8, 7, 6, 8, 8};
constexpr std::array treasures_limits{10, 12, 11, 11, 11, 11, 11, 0};

int level_limit(const Expected &hero, ClassSlot slot)
{
    const auto game = hero.game();
    const int of_race = krynn_game(game)
                            ? krynn_race_limit(hero.race, slot, hero.scores, hero.orders, game)
                            : realms_race_limit(hero.race, slot, hero.scores, game);
    const auto at = static_cast<std::size_t>(slot);
    const int of_game = game == GoldBoxGame::gateway_to_the_savage_frontier ? gateway_limits.at(at)
                        : game == GoldBoxGame::treasures_of_the_savage_frontier
                            ? treasures_limits.at(at)
                            : unlimited;
    return std::min(of_race, of_game);
}

// The classes with a level left to train, by its limits and the table's end.
bool can_rise(const Expected &hero, ClassSlot slot)
{
    const int level = hero.level(slot);
    return level > 0 && level < level_limit(hero, slot) &&
           experience_needed(hero, slot, level + 1).has_value();
}

std::vector<ClassSlot> ready_classes(const Expected &hero)
{
    std::vector<ClassSlot> ready;
    for (const auto slot : hero.classes)
    {
        if (can_rise(hero, slot) &&
            *experience_needed(hero, slot, hero.level(slot) + 1) <= hero.experience)
        {
            ready.push_back(slot);
        }
    }
    return ready;
}

ClassSlot needs_the_most(const Expected &hero, std::span<const ClassSlot> ready)
{
    return *std::ranges::max_element(ready, {},
                                     [&](ClassSlot slot)
                                     {
                                         return *experience_needed(hero, slot,
                                                                   hero.level(slot) + 1);
                                     });
}

// The classes one visit trains: all that are ready, but in Curse and Gateway
// only the one whose next level needs the most (TrainingMenu).
std::vector<ClassSlot> trained_in_a_visit(const Expected &hero)
{
    auto ready = ready_classes(hero);
    if (one_class_a_visit(hero.game()) && ready.size() > 1)
    {
        ready = {needs_the_most(hero, ready)};
    }
    return ready;
}

// The experience left after training (TrainingMenu; train.c, train_hero): one
// point short of the level after next, for the ready class that allows the
// most. Pools of Darkness and Treasures never cut below what the next level of
// any class held needs, and the kit never below one short of the level after
// next of the class whose next level needs the most.
int experience_kept(const Expected &hero)
{
    const auto game = hero.game();
    constexpr long long never = 0x7FFFFFFF;
    const auto needed = [&](ClassSlot slot, int more) -> long long
    {
        const auto value = experience_needed(hero, slot, hero.level(slot) + more);
        return value ? *value : never;
    };
    const bool counts_every_class = game == GoldBoxGame::pools_of_darkness ||
                                    game == GoldBoxGame::treasures_of_the_savage_frontier;
    const auto ready = ready_classes(hero);
    long long cap = 0;
    for (const auto slot : ready)
    {
        long long enough = needed(slot, 2);
        for (const auto held : hero.classes)
        {
            enough = counts_every_class ? std::max(enough, needed(held, 1)) : enough;
        }
        if (enough != never && hero.experience >= enough)
        {
            cap = std::max(cap, enough - 1);
        }
    }
    if (game == GoldBoxGame::unlimited_adventures)
    {
        cap = std::max(cap, needed(needs_the_most(hero, ready), 2) - 1);
    }
    return cap > 0 ? static_cast<int>(std::min<long long>(cap, hero.experience)) : hero.experience;
}

// ---------------------------------------------------------------------------
// What the levels give.

bool fighter_type(ClassSlot slot)
{
    return slot == ClassSlot::fighter || slot == ClassSlot::paladin || slot == ClassSlot::ranger ||
           slot == knight_slot;
}

int expected_thac0(const Expected &hero)
{
    const auto &rows = hero.rules->thac0;
    int best = 20;
    for (const auto slot : all_slots)
    {
        if (const int level = hero.active(slot); level > 0)
        {
            const auto row = fighter_type(slot)              ? rows.fighter
                             : slot == ClassSlot::cleric     ? rows.cleric
                             : slot == ClassSlot::magic_user ? rows.magic_user
                                                             : rows.thief;
            best = std::min(best, number(held_word(row, level)));
        }
    }
    // A follower of the third god, and a dwarf of the sixth, hits one better
    // (classcal.pas, RecalcClassStats).
    const bool dwarf = hero.race == Race::mountain_dwarf || hero.race == Race::hill_dwarf;
    return best - (hero.orders.deity == 3 || (dwarf && hero.orders.deity == 6) ? 1 : 0);
}

const std::array<int, 5> &save_row(std::span<const tables::SaveRow> rows, int level)
{
    return std::ranges::find_if(rows,
                                [&](const tables::SaveRow &row)
                                {
                                    return level <= row.through;
                                })
        ->throws;
}

// The best of its classes' rows. A Realms paladin's are 2 better than a
// fighter's, in every game (docs/CAMPAIGN-GUIDE.md, Bugs, for the two entries
// that stray); Dark Queen's and Death Knights' paladins have the fighter's.
std::array<int, 5> expected_saves(const Expected &hero)
{
    std::array<int, 5> best{20, 20, 20, 20, 20};
    for (const auto slot : all_slots)
    {
        const int level = hero.active(slot);
        if (level == 0)
        {
            continue;
        }
        const auto &row = fighter_type(slot)          ? save_row(tables::fighter_saves, level)
                          : slot == ClassSlot::cleric ? save_row(tables::cleric_saves, level)
                          : slot == ClassSlot::magic_user
                              ? save_row(tables::magic_user_saves, level)
                              : save_row(tables::thief_saves, level);
        // Dark Queen's table has only zeros from level 19 on, for every class:
        // its characters then need no number at all (chartab.c, saving_throws).
        if (hero.game() == GoldBoxGame::dark_queen_of_krynn && level >= 19)
        {
            return {};
        }
        const int better = slot == ClassSlot::paladin && !krynn_game(hero.game()) ? 2 : 0;
        for (std::size_t at = 0; at < best.size(); ++at)
        {
            best[at] = std::min(best[at], row[at] - better);
        }
    }
    return best;
}

// Attacks in two rounds (RecalcClassStats; recalc_from_levels). Pool of
// Radiance's only from a fighter of level 7.
int expected_attack_rate(const Expected &hero)
{
    const auto game = hero.game();
    const bool two_a_round = game == GoldBoxGame::secret_of_the_silver_blades ||
                             game == GoldBoxGame::death_knights_of_krynn || late_engine(game);
    int rate = 2;
    for (const auto slot : {ClassSlot::fighter, ClassSlot::paladin, knight_slot, ClassSlot::ranger})
    {
        const int level = hero.active(slot);
        const bool ranger = slot == ClassSlot::ranger;
        if (level >= (ranger ? 8 : 7))
        {
            rate = std::max(rate, 3);
        }
        // Death Knights gives its ranger no fourth.
        const bool fourth = two_a_round && !(ranger && game == GoldBoxGame::death_knights_of_krynn);
        if (fourth && level >= (ranger ? 15 : 13))
        {
            rate = 4;
        }
    }
    return rate;
}

struct Slots
{
    SpellSlots cleric{}, druid{}, magic_user{};
};

void add_slots(SpellSlots &slots, std::string_view digits)
{
    for (std::size_t at = 0; at < digits.size(); ++at)
    {
        slots.at(at) += digit(digits[at]);
    }
}

// classcal.pas, RecalcSpellSlots, RecalcClericSlots and TrimHighSpellSlots.
Slots expected_slots(const Expected &hero)
{
    const auto game = hero.game();
    const auto digits_of = [&](ClassSlot slot)
    {
        const auto &list = class_table(hero, slot).slots;
        return list.empty() ? std::string_view{} : held_word(list, hero.active(slot));
    };
    // The games with sixth-level spells ask high scores for them; the first
    // two Krynn games do not.
    const bool asks_scores = game == GoldBoxGame::secret_of_the_silver_blades || late_engine(game);
    const int wisdom = hero.scores[Ability::wisdom];
    const int intelligence = hero.scores[Ability::intelligence];
    Slots slots;
    if (hero.active(ClassSlot::cleric) > 0)
    {
        add_slots(slots.cleric, digits_of(ClassSlot::cleric));
        // Wisdom 13 and 14 each add a first-level spell, 15 and 16 a second,
        // 17 a third and 18 a fourth, where the level has any.
        constexpr std::array<std::size_t, 6> added_level{0, 0, 1, 1, 2, 3};
        for (std::size_t bonus = 0; bonus < added_level.size(); ++bonus)
        {
            auto &level = slots.cleric.at(added_level.at(bonus));
            level += wisdom >= 13 + static_cast<int>(bonus) && level > 0 ? 1 : 0;
        }
        if (asks_scores && wisdom < 17)
        {
            slots.cleric[5] = 0;
        }
        if (asks_scores && wisdom < 18)
        {
            slots.cleric[6] = 0;
        }
    }
    for (const auto slot : {ClassSlot::paladin, knight_slot})
    {
        if (hero.active(slot) > 0)
        {
            add_slots(slots.cleric, digits_of(slot));
        }
    }
    if (hero.active(ClassSlot::ranger) > 0)
    {
        const auto digits = digits_of(ClassSlot::ranger);
        if (const auto slash = digits.find('/'); slash != std::string_view::npos)
        {
            add_slots(slots.druid, digits.substr(0, slash));
            add_slots(slots.magic_user, digits.substr(slash + 1));
        }
    }
    if (hero.active(ClassSlot::magic_user) > 0)
    {
        add_slots(slots.magic_user, digits_of(ClassSlot::magic_user));
        // Dark Queen adds a first-level spell to its table's (herostat.c,
        // recalc_spells, case 5).
        slots.magic_user[0] += game == GoldBoxGame::dark_queen_of_krynn ? 1 : 0;
        constexpr std::array least_intelligence{12, 14, 16, 18};
        for (std::size_t at = 0; at < least_intelligence.size(); ++at)
        {
            if (asks_scores && intelligence < least_intelligence.at(at))
            {
                slots.magic_user.at(at + 5) = 0;
            }
        }
    }
    return slots;
}

const std::array<int, 8> &race_skills(Race race)
{
    switch (race)
    {
    case Race::dwarf:
    case Race::silvanesti_elf:
        return tables::dwarf_skills;
    case Race::elf:
    case Race::qualinesti_elf:
        return tables::elf_skills;
    case Race::gnome:
    case Race::krynn_half_elf:
        return tables::gnome_skills;
    case Race::half_elf:
    case Race::mountain_dwarf:
        return tables::half_elf_skills;
    case Race::halfling:
    case Race::hill_dwarf:
        return tables::halfling_skills;
    case Race::half_orc:
    case Race::kender:
        return tables::half_orc_skills;
    default:
        return tables::human_skills;
    }
}

// classcal.pas, RecalcThiefSkills: a race's loss above the chance leaves
// none, and neither does a Dexterity's (the original's byte wrapped).
std::array<int, 8> expected_thief_skills(const Expected &hero)
{
    const int thief = hero.active(ClassSlot::thief);
    if (thief == 0)
    {
        return {};
    }
    const auto game = hero.game();
    constexpr std::size_t climb_walls = 6, read_languages = 7;
    const auto row = static_cast<std::size_t>(std::min(thief, 18)) - 1;
    auto skills = tables::thief_skills.at(row);
    constexpr std::size_t eleventh = 10;
    if (game == GoldBoxGame::death_knights_of_krynn && row >= eleventh)
    {
        skills[read_languages] = tables::death_knights_read_languages.at(row - eleventh);
        skills[climb_walls] = tables::death_knights_climb_walls;
        skills[0] = std::min(skills[0], tables::death_knights_last_pick_pockets);
    }
    else if (tables_of(game).classes.data() != tables::secret_classes.data() &&
             !late_engine(game) && row >= eleventh)
    {
        skills[read_languages] = tables::curse_read_languages.at(row - eleventh);
    }
    const auto &of_race = race_skills(hero.race);
    const int dexterity = std::clamp(hero.scores[Ability::dexterity], 9, 19);
    const auto &nimble = tables::thief_dexterity.at(static_cast<std::size_t>(dexterity) - 9);
    for (std::size_t at = 0; at < skills.size(); ++at)
    {
        const bool lost = of_race[at] < 0 && -of_race[at] > skills[at];
        const int change = of_race[at] + (at < nimble.size() ? nimble[at] : 0);
        skills[at] = lost ? 0 : std::max(0, skills[at] + change);
    }
    return skills;
}

// ---------------------------------------------------------------------------
// The spells a character knows.

// How many spells of a class it knows of each spell level, the gods' gifts
// (level 0) left out.
SpellSlots known_of(std::span<const int> known, original::SpellClass spell_class, GoldBoxGame game)
{
    SpellSlots counts{};
    for (const int spell_number : known)
    {
        const auto *known_spell = original::spell(spell_number, game);
        if (known_spell && known_spell->caster_class == spell_class && known_spell->level > 0)
        {
            ++counts.at(static_cast<std::size_t>(known_spell->level) - 1);
        }
    }
    return counts;
}

// Every spell of the levels it casts.
SpellSlots every_spell(std::string_view counts, const SpellSlots &slots)
{
    SpellSlots known{};
    for (std::size_t at = 0; at < known.size(); ++at)
    {
        known[at] = slots[at] > 0 ? digit_at(counts, at) : 0;
    }
    return known;
}

// How many spells of the levels in `slots` a robe may learn yet. A ranger,
// having no robe, learns the Red Robes' (GenerateSpellList).
int robe_spells_to_choose(const Expected &hero, const SpellSlots &slots, std::span<const int> known)
{
    const auto &robes = *hero.rules->robes;
    const auto &lists = hero.orders.robe == 1 ? robes.white : robes.red;
    int offered = 0;
    for (std::size_t at = 0; at < slots.size(); ++at)
    {
        for (std::size_t n = 0; slots[at] > 0 && n < word_count(lists[at]); ++n)
        {
            const int wanted = number(word(lists[at], n));
            offered +=
                std::ranges::none_of(known,
                                     [&](int own)
                                     {
                                         return original::native_spell(own, hero.game()) == wanted;
                                     })
                    ? 1
                    : 0;
        }
    }
    return offered;
}

// The games whose rangers know every magic-user spell of the levels they
// cast (RecalcSpellSlots; herostat.c in Dark Queen).
bool ranger_knows_every_spell(GoldBoxGame game)
{
    return game == GoldBoxGame::secret_of_the_silver_blades || vga_engine(game);
}

// The spells a training offers to learn: of the levels the next level casts,
// those of the list it does not know (GenerateSpellList, `to Choose').
int spells_to_choose(const Expected &hero, std::span<const int> known)
{
    const bool magic_user = hero.level(ClassSlot::magic_user) > 0;
    const bool ranger = hero.level(ClassSlot::ranger) >= 8;
    auto next = hero;
    ++original::level_in(next.levels, magic_user ? ClassSlot::magic_user : ClassSlot::ranger);
    if (!(magic_user || ranger) || (ranger && ranger_knows_every_spell(hero.game())))
    {
        return 0;
    }
    // Its earlier class's spells are not counted among the new level's.
    next.earlier = {};
    const auto slots = expected_slots(next).magic_user;
    if (hero.rules->robes)
    {
        return robe_spells_to_choose(hero, slots, known);
    }
    const auto of_list = every_spell(hero.rules->spells.magic_user, slots);
    const auto already = known_of(known, original::SpellClass::magic_user, hero.game());
    int offered = 0;
    for (std::size_t at = 0; at < of_list.size(); ++at)
    {
        offered += of_list[at] > 0 ? of_list[at] - already[at] : 0;
    }
    return offered;
}

// ---------------------------------------------------------------------------
// The character in the campaign.

struct Campaign
{
    explicit Campaign(GoldBoxGame chosen_game) : game(chosen_game)
    {
        // The kit's designs set the experience a hero starts with; none makes
        // it start at level 1, so that every level is trained.
        creation = game == GoldBoxGame::unlimited_adventures
                       ? original::design_character_rules(original::Aging::off, {0, 0})
                       : original::character_rules(original::Aging::off, game);
    }

    [[nodiscard]] CampaignParty new_party() const
    {
        original::Content content;
        content.game = game;
        return {original::rules_module(std::move(content)), creation};
    }

    GoldBoxGame game;
    std::shared_ptr<const rules::CharacterRules> creation;
};

const rules::CharacterSheet &sheet_of(const CampaignParty &party, MemberId id)
{
    return party.member(id).character.sheet();
}

// Every number of the sheet that its levels decide.
void check_numbers(const Expected &hero, const rules::CharacterSheet &sheet)
{
    const auto &numbers = *sheet.original;
    const auto game = hero.game();
    check_equal(hero, "class levels", numbers.class_levels, hero.levels);
    check_equal(hero, "earlier class levels", numbers.earlier_class_levels, hero.earlier);
    check_equal(hero, "THAC0", numbers.thac0, expected_thac0(hero));
    check_equal(hero, "saving throws", numbers.saving_throws, expected_saves(hero));
    check_equal(hero, "thief skills", numbers.thief_skills, expected_thief_skills(hero));
    const auto slots = expected_slots(hero);
    check_equal(hero, "cleric spells a day", numbers.cleric_slots, slots.cleric);
    check_equal(hero, "druid spells a day", numbers.druid_slots, slots.druid);
    check_equal(hero, "magic-user spells a day", numbers.magic_user_slots, slots.magic_user);

    const auto &counts = hero.rules->spells;
    auto cleric_spells = every_spell(counts.cleric, slots.cleric);
    // OPEN FAULT, asserted as the engine has it today: a Curse or Gateway
    // cleric knows Pool of Radiance's Animate Dead (36). Their own tables have
    // it as no cleric's spell, and RecalcSpellSlots (classcal.pas) leaves it
    // out by number. A save whose cleric once memorized it would be refused if
    // it went, so mending it needs those saves carried over. Then this goes.
    cleric_spells[2] += one_class_a_visit(game) && cleric_spells[2] > 0 ? 1 : 0;
    check_equal(hero, "cleric spells known",
                known_of(numbers.known_spells, original::SpellClass::cleric, game), cleric_spells);
    check_equal(hero, "druid spells known",
                known_of(numbers.known_spells, original::SpellClass::druid, game),
                every_spell(counts.druid, slots.druid));
    // One that is or was a magic-user knows what it learned too.
    const bool magic_user = hero.level(ClassSlot::magic_user) > 0 ||
                            original::level_in(hero.earlier, ClassSlot::magic_user) > 0;
    if (hero.active(ClassSlot::ranger) > 0 && !magic_user && ranger_knows_every_spell(game))
    {
        check_equal(hero, "a ranger's magic-user spells known",
                    known_of(numbers.known_spells, original::SpellClass::magic_user, game),
                    every_spell(counts.magic_user, slots.magic_user));
    }

    ClassLevels active{};
    for (const auto slot : all_slots)
    {
        original::level_in(active, slot) = hero.active(slot);
    }
    check_equal(hero, "levels its fights count", original::active_class_levels(numbers), active);
    check_equal(hero, "attacks in two rounds", original::melee_attack_rate(active, game),
                expected_attack_rate(hero));
    check(original::protected_from_evil(active) == (hero.active(ClassSlot::paladin) > 0),
          describe(hero) + ": Protection from Evil is a paladin's");
}

// Brings a member's experience to a total, by awards as fights give them, and
// checks each share: divided among several classes, and a tenth more for a
// single class of high prime scores (postcbt.pas, AwardExperience).
void earn(CampaignParty &party, MemberId id, Expected &hero, int total)
{
    const auto classes = static_cast<int>(hero.classes.size());
    while (hero.experience < total)
    {
        const int missing = total - hero.experience;
        const bool bonus = party.character_rules() &&
                           party.rule_module().experience_share(sheet_of(party, id), 10) == 11;
        const int award = classes > 1 ? missing * classes
                          : bonus     ? std::max(1, missing - (missing + 10) / 11)
                                      : missing;
        const int share = classes > 1 ? award / classes : bonus ? award + award / 10 : award;
        party.award_experience(static_cast<unsigned>(award),
                               "catalog " + std::to_string(party.state().claimed_rewards.size()),
                               id);
        hero.experience += share;
        check_equal(hero, "experience", static_cast<int>(party.member(id).experience),
                    hero.experience);
    }
}

struct Range
{
    int least{}, most{};
};

int hit_die(ClassSlot slot)
{
    // gdconsts.pas, hitDieSides: a cleric's and a ranger's d8, a magic-user's
    // d4, a thief's d6 and every fighter's d10.
    return slot == ClassSlot::cleric || slot == ClassSlot::ranger ? 8
           : slot == ClassSlot::magic_user                        ? 4
           : slot == ClassSlot::thief                             ? 6
                                                                  : 10;
}

// The level from which a class rolls no die (gdconsts.pas, firstFixedHpLevel);
// Pool of Radiance's levels end before it.
int first_fixed_level(ClassSlot slot)
{
    return slot == ClassSlot::ranger || slot == ClassSlot::thief ? 11
           : slot == ClassSlot::magic_user                       ? 12
                                                                 : 10;
}

int fixed_hit_points(ClassSlot slot, GoldBoxGame game)
{
    if (game == GoldBoxGame::dark_queen_of_krynn)
    {
        // charview.c, hp_adjust, by the class's row.
        return slot == ClassSlot::fighter || slot == ClassSlot::paladin     ? 3
               : slot == ClassSlot::cleric || slot == ClassSlot::magic_user ? 1
                                                                            : 2;
    }
    return slot == ClassSlot::magic_user                                                     ? 1
           : slot == ClassSlot::fighter || slot == ClassSlot::paladin || slot == knight_slot ? 3
                                                                                             : 2;
}

// What Constitution adds to a level (gdconsts.pas, conBonusTbl; ConHpBonus).
int constitution_bonus(ClassSlot slot, int constitution)
{
    const int bonus = constitution <= 3    ? -2
                      : constitution <= 6  ? -1
                      : constitution < 15  ? 0
                      : constitution == 15 ? 1
                                           : 2;
    const int more = constitution == 17 ? 1 : constitution == 18 ? 2 : constitution >= 19 ? 3 : 0;
    return bonus + (fighter_type(slot) ? more : 0);
}

// OPEN FAULTS, asserted as the engine has them today. Mending either changes
// the Hit Points a saved training replays, which needs a new save version.
//
// In Curse and Gateway a class past its Hit Dice goes on adding its
// Constitution bonus. The original's ConHpBonus (chargen.pas) counts only the
// classes below constitutionBonusLevelCaps (Gateway: maxClassLevels), so a
// level 10 fighter of Constitution 18 gains 3 there and 7 here.
constexpr bool constitution_past_the_dice = true;

// And the kit counts Constitution as Curse does (every class held, divided
// with the dice) while all the classes it trains roll dice. The original's
// hp_adjust (charview.c) always counts the trained classes alone and divides
// their bonus apart, as the later games do.
bool kit_counts_constitution_as_curse(const Expected &hero, std::span<const ClassSlot> trained)
{
    return hero.game() == GoldBoxGame::unlimited_adventures &&
           std::ranges::all_of(trained,
                               [&](ClassSlot slot)
                               {
                                   return hero.level(slot) < first_fixed_level(slot);
                               });
}

struct HitPointGain
{
    // All it gains, and the part its dice and fixed amounts make.
    Range whole, rolled;
};

// The Hit Points training these classes adds, `hero` being at its new levels
// (chargen.pas, RollFirstLevelHp and TrainingMenu; AdjustLevelHitPoints in the
// later games; hp_adjust in the last two).
HitPointGain expected_gain(const Expected &hero, std::span<const ClassSlot> trained)
{
    const auto game = hero.game();
    if (hero.highest_level() <= hero.level_at_change)
    {
        return {};
    }
    const auto dies = [&](ClassSlot slot)
    {
        return game == GoldBoxGame::pool_of_radiance || hero.level(slot) < first_fixed_level(slot);
    };
    Range sum;
    for (const auto slot : trained)
    {
        if (dies(slot))
        {
            sum = {sum.least + 1, sum.most + hit_die(slot)};
            continue;
        }
        // The kit's fixed amount replaces the classes' before it, as its code
        // does; in the other games it adds to them (docs/CAMPAIGN-GUIDE.md,
        // Bugs).
        const int fixed = fixed_hit_points(slot, game);
        sum = game == GoldBoxGame::unlimited_adventures
                  ? Range{fixed, fixed}
                  : Range{sum.least + fixed, sum.most + fixed};
    }
    const auto count = static_cast<int>(hero.classes.size());
    // Pool of Radiance, Curse and Gateway count the bonus of every class held
    // and divide it with the dice; the later games only the classes trained,
    // apart from them.
    const bool early = game == GoldBoxGame::pool_of_radiance || one_class_a_visit(game) ||
                       kit_counts_constitution_as_curse(hero, trained);
    int bonus = 0;
    for (const auto slot : early ? std::span<const ClassSlot>(hero.classes) : trained)
    {
        // Only a single class of fighters has the higher bonus there.
        const auto counted = early && count > 1 ? ClassSlot::cleric : slot;
        const bool counts = dies(slot) || (early && constitution_past_the_dice);
        bonus += counts ? constitution_bonus(counted, hero.scores[Ability::constitution]) : 0;
    }
    const auto whole = [&](int rolled)
    {
        return early ? std::max(1, (rolled + bonus) / count)
                     : std::max(1, rolled / count) + bonus / count;
    };
    return {{whole(sum.least), whole(sum.most)},
            {std::max(1, sum.least / count), std::max(1, sum.most / count)}};
}

void check_within(const Expected &hero, std::string_view what, int found, Range range)
{
    check(found >= range.least && found <= range.most,
          describe(hero) + ": " + std::string(what) + " " + std::to_string(found) +
              ", the original's " + std::to_string(range.least) + " to " +
              std::to_string(range.most));
}

// Save, load and save again: the same bytes, and the same character.
void check_saved(const Campaign &campaign, const CampaignParty &party, MemberId id,
                 const Expected &hero)
{
    const DesignSave design{"CATALOG.DSN", {}};
    const auto *kept_design =
        campaign.game == GoldBoxGame::unlimited_adventures ? &design : nullptr;
    const auto saved = encode_campaign(party, nullptr, "level catalog", campaign.game, kept_design);
    const auto loaded =
        decode_campaign(saved, *campaign.creation, party.rule_module(), "level catalog", nullptr);
    auto restored = campaign.new_party();
    restored.restore(loaded.party);
    check(encode_campaign(restored, nullptr, "level catalog", campaign.game, kept_design) == saved,
          describe(hero) + ": saves as it was loaded");
    check_numbers(hero, sheet_of(restored, id));
    check(restored.member(id).experience == party.member(id).experience &&
              restored.member(id).vitals.hit_points == party.member(id).vitals.hit_points &&
              sheet_of(restored, id).hit_points == sheet_of(party, id).hit_points &&
              sheet_of(restored, id).original->known_spells ==
                  sheet_of(party, id).original->known_spells,
          describe(hero) + ": keeps its experience, Hit Points and spells in a save");
}

struct Tally
{
    int characters{}, trainings{}, changes{}, careers{};
};

// One visit to a hall, the member having the experience for it.
void train_once(CampaignParty &party, MemberId id, Expected &hero)
{
    const auto trained = trained_in_a_visit(hero);
    std::vector<std::string> names;
    for (const auto slot : trained)
    {
        names.emplace_back(original::class_slot_id(slot, hero.game()));
    }
    const auto offer = party.hall_training(id, every_class);
    check(offer.denial == TrainingDenial::none && offer.classes == names,
          describe(hero) + " with " + std::to_string(hero.experience) +
              " experience: the hall trains the classes that are ready");

    const auto before = sheet_of(party, id);
    const auto options = party.advancement_options(id, party.default_advancement(id)).spells;
    check_equal(hero, "spells to choose", static_cast<int>(options.size()),
                spells_to_choose(hero, before.original->known_spells));
    const bool learns = std::ranges::find(trained, ClassSlot::magic_user) != trained.end() ||
                        std::ranges::find(trained, ClassSlot::ranger) != trained.end();
    std::vector<std::string> spells;
    if (learns && !options.empty())
    {
        spells.push_back(options.back().id);
    }
    const auto purse = party.purse_gold();
    party.train_at_hall_level(id, every_class, spells);

    if (hero.rules->fee)
    {
        const bool each_class = hero.game() == GoldBoxGame::treasures_of_the_savage_frontier;
        const auto fee =
            *hero.rules->fee * (each_class ? static_cast<std::uint32_t>(trained.size()) : 1U);
        check(purse - party.purse_gold() == fee, describe(hero) + ": the hall takes " +
                                                     std::to_string(fee) + " gold, not " +
                                                     std::to_string(purse - party.purse_gold()));
    }
    hero.experience = experience_kept(hero);
    check_equal(hero, "experience kept", static_cast<int>(party.member(id).experience),
                hero.experience);
    for (const auto slot : trained)
    {
        ++original::level_in(hero.levels, slot);
    }
    const auto &after = sheet_of(party, id);
    const auto gain = expected_gain(hero, trained);
    check_within(hero, "Hit Points gained", after.hit_points - before.hit_points, gain.whole);
    check_within(hero, "Hit Points rolled",
                 after.original->rolled_hit_points - before.original->rolled_hit_points,
                 gain.rolled);
    if (!spells.empty())
    {
        const auto learned = original::spell_number(spells.front(), hero.game());
        check(learned && std::ranges::find(after.original->known_spells, *learned) !=
                             after.original->known_spells.end(),
              describe(hero) + ": learns the spell it chose");
    }
    check_numbers(hero, after);
}

// The least experience that lets a class rise; none when none can.
std::optional<int> next_training(const Expected &hero)
{
    std::optional<int> least;
    for (const auto slot : hero.classes)
    {
        if (can_rise(hero, slot))
        {
            const int needed = *experience_needed(hero, slot, hero.level(slot) + 1);
            least = std::min(least.value_or(needed), needed);
        }
    }
    return least;
}

void check_refused(const CampaignParty &party, MemberId id, const Expected &hero)
{
    check(party.hall_training(id, every_class).denial == TrainingDenial::experience,
          describe(hero) + " with " + std::to_string(hero.experience) +
              " experience: the hall trains no class");
}

// Trains a member to the end of its classes, or until `done` says so. Every
// second visit waits for experience enough for two levels more, which is cut.
template <class Done, class AfterEach>
int train_to_the_end(CampaignParty &party, MemberId id, Expected &hero, Done done,
                     AfterEach after_each)
{
    constexpr int far_past_the_need = 3'000'000;
    int trainings = 0;
    while (!done(hero))
    {
        const auto needed = next_training(hero);
        if (!needed)
        {
            earn(party, id, hero, hero.experience + far_past_the_need);
            check_refused(party, id, hero);
            break;
        }
        if (hero.experience < *needed)
        {
            earn(party, id, hero, *needed - 1);
            check_refused(party, id, hero);
            earn(party, id, hero, *needed);
        }
        if (trainings % 2 == 1)
        {
            earn(party, id, hero, hero.experience + far_past_the_need);
        }
        train_once(party, id, hero);
        ++trainings;
        after_each(hero);
    }
    return trainings;
}

// ---------------------------------------------------------------------------
// Every character the engine makes.

struct Making
{
    rules::CharacterDraft draft;
    Race race{};
    Profession profession{};
    // The order a knight rises to, and 0 for the others.
    int knight_order{};
};

// The distinct characters of a race and class: one for each god, each robe
// and each order of knights.
std::vector<Making> makings(const rules::CharacterRules &creation, GoldBoxGame game)
{
    std::vector<Making> made;
    for (const auto &race : creation.choices(rules::CreationField::race))
    {
        for (const auto &profession : creation.choices(rules::CreationField::character_class))
        {
            rules::CharacterDraft draft;
            draft.race = race.id;
            draft.gender = "male";
            draft.name = "Catalog";
            draft.character_class = profession.id;
            if (!creation.allows(draft, rules::CreationField::character_class, profession.id))
            {
                continue;
            }
            const auto of_race = original::creation_race(race.id);
            const auto of_class = original::creation_profession(profession.id);
            check(of_race && of_class, "Creation knows " + race.id + " and " + profession.id);
            const bool robed =
                krynn_game(game) && original::has_class(*of_class, ClassSlot::magic_user);
            std::set<std::pair<std::string, bool>> seen;
            for (const auto &alignment : creation.choices(rules::CreationField::alignment))
            {
                auto gods = creation.choices(rules::CreationField::background);
                std::erase_if(gods,
                              [&](const rules::CreationChoice &god)
                              {
                                  draft.alignment = alignment.id;
                                  draft.background = god.id;
                                  return !creation.allows(draft, rules::CreationField::background,
                                                          god.id);
                              });
                if (gods.empty())
                {
                    gods.emplace_back();
                }
                for (const auto &god : gods)
                {
                    draft.alignment = alignment.id;
                    draft.background = god.id;
                    const bool white = alignment.id.find("good") != std::string::npos;
                    if (!creation.allows(draft, rules::CreationField::alignment, alignment.id) ||
                        !seen.emplace(god.id, robed && white).second)
                    {
                        continue;
                    }
                    const int orders = *of_class == Profession::knight ? 3 : 1;
                    for (int order = 1; order <= orders; ++order)
                    {
                        made.push_back({draft, *of_race, *of_class, orders == 3 ? order : 0});
                    }
                }
            }
            check(!seen.empty(), std::string(game_title(game)) + ": " + race.id + " " +
                                     profession.id + " has an alignment");
        }
    }
    return made;
}

Character make_character(const Campaign &campaign, const Making &making, int score,
                         std::uint64_t seed)
{
    auto draft = making.draft;
    RandomState random{seed};
    campaign.creation->roll_in_place(draft, random);
    Scores rolls{};
    for (const auto ability : rules::all_abilities)
    {
        rolls[ability] = score;
    }
    campaign.creation->set_rolled_scores(draft, rolls);
    // Treasures' magic-user picks its first spells on a page of its own.
    for (const auto &group : campaign.creation->training_options(draft))
    {
        auto &chosen = draft.training[group.id];
        for (const auto &option : group.options)
        {
            if (chosen.size() < group.count)
            {
                chosen.push_back(option.id);
            }
        }
    }
    return {*campaign.creation, draft, {}};
}

Expected expect_new(const Campaign &campaign, const Making &making,
                    const rules::CharacterSheet &sheet)
{
    const auto &numbers = *sheet.original;
    Expected hero;
    hero.rules = &tables_of(campaign.game);
    hero.race = making.race;
    const auto classes = original::classes_of(making.profession);
    hero.classes.assign(classes.begin(), classes.end());
    std::ranges::sort(hero.classes);
    hero.orders = {numbers.deity, numbers.robe_order, numbers.knight_order};
    hero.scores = sheet.scores;
    hero.experience = numbers.experience;
    // What the starting experience reaches, within its limits.
    for (const auto slot : hero.classes)
    {
        auto &level = original::level_in(hero.levels, slot);
        for (level = 1;
             can_rise(hero, slot) && *experience_needed(hero, slot, level + 1) <= hero.experience;)
        {
            ++level;
        }
    }
    const bool white = making.draft.alignment.find("good") != std::string::npos;
    const bool robed = krynn_game(campaign.game) && hero.level(ClassSlot::magic_user) > 0;
    check_equal(hero, "robe", hero.orders.robe, !robed ? 0 : white ? 1 : 2);
    return hero;
}

// A knight's rise to the Sword and the Rose (docs: hall petitions; the orders'
// levels are champions_tests.cpp's), when it asks for one and may.
void petition(CampaignParty &party, MemberId id, Expected &hero, int wanted_order)
{
    if (hero.orders.knight >= wanted_order)
    {
        return;
    }
    const auto options = party.hall_lessons(id, every_class).options;
    if (options.empty())
    {
        return;
    }
    party.train_hall_lesson(id, every_class, options.front().id);
    const auto &numbers = *sheet_of(party, id).original;
    ++hero.orders.knight;
    check_equal(hero, "order", numbers.knight_order, hero.orders.knight);
    // The petition can take a level; what it takes is its own rule's.
    original::level_in(hero.levels, knight_slot) =
        original::level_in(numbers.class_levels, knight_slot);
    hero.experience = static_cast<int>(party.member(id).experience);
    check_numbers(hero, sheet_of(party, id));
}

void walk(const Campaign &campaign, const Making &making, int score, bool saves, Tally &tally)
{
    auto party = campaign.new_party();
    const auto seed = 100 + static_cast<std::uint64_t>(tally.characters);
    const auto id = party.add_pc(make_character(campaign, making, score, seed));
    constexpr int purse = 100'000;
    party.add_coins(Coin::platinum, purse);
    auto hero = expect_new(campaign, making, sheet_of(party, id));
    check_equal(hero, "starting experience", static_cast<int>(party.member(id).experience),
                hero.experience);
    check_numbers(hero, sheet_of(party, id));
    for (const auto slot : hero.classes)
    {
        class_table(hero, slot);
    }

    petition(party, id, hero, making.knight_order);
    tally.trainings += train_to_the_end(
        party, id, hero,
        [](const Expected &)
        {
            return false;
        },
        [&](Expected &trained)
        {
            if (saves)
            {
                check_saved(campaign, party, id, trained);
            }
            petition(party, id, trained, making.knight_order);
        });
    if (making.knight_order > 0)
    {
        check_equal(hero, "last order", hero.orders.knight, making.knight_order);
    }
    // The facts the Class page shows say the same highest levels.
    for (const auto slot : hero.classes)
    {
        if (!krynn_game(campaign.game))
        {
            check_equal(hero, "highest level",
                        original::highest_level(hero.race, slot, hero.scores, campaign.game),
                        hero.level(slot));
        }
    }
    ++tally.characters;
}

void every_character_trains_to_its_last_level(const Campaign &campaign, Tally &tally)
{
    std::set<std::pair<std::string, std::string>> varied;
    for (const auto &making : makings(*campaign.creation, campaign.game))
    {
        constexpr int best = 18;
        walk(campaign, making, best, true, tally);
        // Once for each race and class, the scores that change its limits, its
        // spells, its skills and its Hit Points.
        if (varied.emplace(making.draft.race, making.draft.character_class).second)
        {
            for (const int score : {17, 16, 15, 13, 11, 3})
            {
                walk(campaign, making, score, false, tally);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// A human's change of class.

// classcal.pas, ChangeClass, and gdconsts.pas, classAlignments (train.c and
// chartab.c in the kit): a human that never changed
// becomes any other single class of its race, when the prime scores of its
// present class are over 14 and of the new one over 16 and its alignment is
// one of the new class's.
constexpr std::array<std::pair<ClassSlot, std::string_view>, 6> changed_alignments{{
    {ClassSlot::cleric, ""},
    {ClassSlot::fighter, ""},
    {ClassSlot::paladin, "lawful_good"},
    {ClassSlot::ranger, "lawful_good neutral_good chaotic_good"},
    {ClassSlot::magic_user, ""},
    {ClassSlot::thief, "lawful_neutral lawful_evil neutral_good neutral neutral_evil "
                       "chaotic_neutral chaotic_evil"},
}};

std::vector<ClassSlot> expected_changes(ClassSlot from, std::string_view alignment)
{
    std::vector<ClassSlot> changes;
    for (const auto &[slot, alignments] : changed_alignments)
    {
        bool allowed = alignments.empty();
        for (std::size_t at = 0; at < word_count(alignments); ++at)
        {
            allowed = allowed || word(alignments, at) == alignment;
        }
        if (slot != from && allowed)
        {
            changes.push_back(slot);
        }
    }
    return changes;
}

void change_and_train(const Campaign &campaign, const Making &making, ClassSlot to, Tally &tally)
{
    auto party = campaign.new_party();
    const auto id = party.add_pc(make_character(campaign, making, 18, 7));
    constexpr int purse = 100'000;
    party.add_coins(Coin::platinum, purse);
    auto hero = expect_new(campaign, making, sheet_of(party, id));
    const auto from = hero.classes.front();
    // Far enough for the first class's spells, attacks and skills to show once
    // it counts again, and short of where the new class ends.
    constexpr int changed_at = 5;
    train_to_the_end(
        party, id, hero,
        [&](const Expected &trained)
        {
            return trained.level(from) >= changed_at;
        },
        [](const Expected &)
        {
        });

    const auto before = sheet_of(party, id);
    party.keep_class_change(id, original::class_change(to));
    hero.level_at_change = hero.level(from);
    hero.earlier = hero.levels;
    hero.levels = {};
    original::level_in(hero.levels, to) = 1;
    hero.classes = {to};
    hero.experience = 0;
    check_equal(hero, "experience after the change", static_cast<int>(party.member(id).experience),
                0);
    check_equal(hero, "Hit Points after the change", sheet_of(party, id).hit_points,
                before.hit_points);
    check_numbers(hero, sheet_of(party, id));
    check(original::class_change_options(sheet_of(party, id)).empty(),
          describe(hero) + ": changes class once");
    if (to == ClassSlot::magic_user)
    {
        // Detect Magic, Enlarge, Read Magic and Sleep (ChangeClass).
        const auto &known = sheet_of(party, id).original->known_spells;
        check(std::ranges::all_of(std::array{11, 12, 18, 21},
                                  [&](int spell_number)
                                  {
                                      return std::ranges::find(known, spell_number) != known.end();
                                  }),
              describe(hero) + ": a new magic-user knows its four first spells");
    }

    // Two levels past the change, or the class's last where a game ends it
    // before: its first class then never counts again.
    tally.trainings += train_to_the_end(
        party, id, hero,
        [&](const Expected &trained)
        {
            return trained.level(to) >= trained.level_at_change + 2;
        },
        [&](const Expected &trained)
        {
            check_saved(campaign, party, id, trained);
        });
    ++tally.changes;
}

void humans_change_class(const Campaign &campaign, Tally &tally)
{
    // Pool of Radiance has no ChangeClass, and Krynn's humans no use of it.
    const bool changes =
        !krynn_game(campaign.game) && campaign.game != GoldBoxGame::pool_of_radiance;
    check(original::humans_change_class(campaign.game) == changes,
          std::string(game_title(campaign.game)) + ": whether humans change class");
    std::set<std::pair<ClassSlot, ClassSlot>> done;
    for (const auto &alignment : campaign.creation->choices(rules::CreationField::alignment))
    {
        for (auto making : makings(*campaign.creation, campaign.game))
        {
            making.draft.alignment = alignment.id;
            const auto classes = original::classes_of(making.profession);
            const bool human = making.race == Race::human || making.race == Race::krynn_human;
            const bool god_allows =
                making.draft.background.empty() ||
                campaign.creation->allows(making.draft, rules::CreationField::background,
                                          making.draft.background);
            if (!god_allows || !campaign.creation->allows(
                                   making.draft, rules::CreationField::alignment, alignment.id))
            {
                continue;
            }
            const auto sheet = make_character(campaign, making, 18, 5).sheet();
            auto options = original::class_change_options(sheet);
            std::ranges::sort(options);
            if (!changes || !human || classes.size() != 1)
            {
                check(options.empty(), std::string(game_title(campaign.game)) + ": " +
                                           making.draft.race + " " + making.draft.character_class +
                                           " changes no class");
                continue;
            }
            const auto from = classes.front();
            check(options == expected_changes(from, alignment.id),
                  std::string(game_title(campaign.game)) + ": what a " + alignment.id + " " +
                      making.draft.character_class + " may become");
            const auto mediocre = make_character(campaign, making, 16, 5).sheet();
            check(original::class_change_options(mediocre).empty(),
                  "Scores of 16 are short of the 17 a new class asks");
            for (const auto to : options)
            {
                if (done.emplace(from, to).second)
                {
                    change_and_train(campaign, making, to, tally);
                }
            }
        }
    }
    check(!changes || done.size() >= 28, std::string(game_title(campaign.game)) +
                                             ": every pair of classes was changed, not " +
                                             std::to_string(done.size()));
}

// ---------------------------------------------------------------------------
// The powers of a level that a fight or a camp reads by class alone.

void class_powers(GoldBoxGame game)
{
    const std::string title(game_title(game));
    // cbtacts.pas: Secret's fights turn no undead, and only from Gateway on
    // does a paladin, from level 3, as a cleric two levels lower.
    const auto turning = original::turning_undead(game);
    const bool secret = game == GoldBoxGame::secret_of_the_silver_blades;
    const bool clerics_only = game == GoldBoxGame::pool_of_radiance ||
                              game == GoldBoxGame::curse_of_the_azure_bonds ||
                              game == GoldBoxGame::champions_of_krynn;
    check(turning.clerics == !secret &&
              turning.paladins_from_level == (secret || clerics_only ? 0 : 3),
          title + ": who turns undead");
    for (int level = 1; level <= 40; ++level)
    {
        // The multiple is a level more each four, and 5 at most in the later
        // engines. Pool of Radiance's own (level div 4 + 2) reads a level
        // early (docs/CAMPAIGN-GUIDE.md, Bugs).
        const int multiple = 2 + (level - 1) / 4;
        check(original::backstab_multiple(level, game) ==
                  (late_engine(game) ? std::min(multiple, 5) : multiple),
              title + ": a level " + std::to_string(level) + " thief's backstab");
        // One cure of disease a week, and one more each five levels: at 6, 11
        // and so on, but in the kit at 5, 10 and so on.
        const int cures =
            game == GoldBoxGame::unlimited_adventures ? level / 5 + 1 : (level - 1) / 5 + 1;
        check(original::paladin_cures_a_week(level, game) == cures,
              title + ": a level " + std::to_string(level) + " paladin's cures of disease");
    }
}

// Each class alone at every level, from 1: those below a game's starting
// level, which few characters train through, too.
void every_level_from_the_first(GoldBoxGame game, std::span<const ClassSlot> held)
{
    // A god, robe and order of each row of the Krynn games' tables.
    constexpr std::array orders{KrynnOrders{1, 1, 1}, KrynnOrders{5, 2, 2}, KrynnOrders{5, 2, 3}};
    const std::size_t kinds = krynn_game(game) ? orders.size() : 1;
    for (const auto slot : held)
    {
        for (std::size_t kind = 0; kind < kinds; ++kind)
        {
            Expected hero;
            hero.rules = &tables_of(game);
            hero.race = krynn_game(game) ? Race::krynn_human : Race::human;
            hero.classes = {slot};
            hero.orders = krynn_game(game) ? orders.at(kind) : KrynnOrders{};
            for (const auto ability : rules::all_abilities)
            {
                hero.scores[ability] = 18;
            }
            int &level = original::level_in(hero.levels, slot);
            for (level = 1; experience_needed(hero, slot, level); ++level)
            {
                const auto needed =
                    krynn_game(game)
                        ? original::experience_for_level(slot, level, game, hero.orders)
                        : original::experience_for_level(slot, level, game);
                check_equal(hero, "experience", needed.value_or(-1),
                            *experience_needed(hero, slot, level));
                check_equal(hero, "THAC0", original::thac0(hero.levels, game),
                            expected_thac0(hero));
                check_equal(hero, "saving throws", original::saving_throws(hero.levels, game),
                            expected_saves(hero));
                const auto found =
                    krynn_game(game)
                        ? original::caster_slots(hero.levels, 18, 18, game, hero.orders)
                        : original::caster_slots(hero.levels, 18, 18, game);
                const auto wanted = expected_slots(hero);
                check_equal(hero, "cleric spells a day", found.cleric, wanted.cleric);
                check_equal(hero, "druid spells a day", found.druid, wanted.druid);
                check_equal(hero, "magic-user spells a day", found.magic_user, wanted.magic_user);
            }
        }
    }
}

// Whether a game's tables go up to a class's level.
bool reaches(ClassSlot slot, int level, GoldBoxGame game)
{
    Expected hero;
    hero.rules = &tables_of(game);
    hero.orders = {1, 1, 1};
    return experience_needed(hero, slot, level).has_value();
}

// The classes a game's characters have.
std::vector<ClassSlot> classes_held(GoldBoxGame game)
{
    std::set<ClassSlot> held;
    for (std::size_t race = 0; race <= static_cast<std::size_t>(Race::krynn_human); ++race)
    {
        for (const auto profession : original::professions_for(static_cast<Race>(race), game))
        {
            const auto classes = original::classes_of(profession);
            held.insert(classes.begin(), classes.end());
        }
    }
    check(!held.empty(), std::string(game_title(game)) + " has classes");
    return {held.begin(), held.end()};
}

// Each class's Hit Die at every level: the better of two dice from Curse on,
// one die in Pool of Radiance, and from its level on the fixed amount.
void hit_dice(GoldBoxGame game, std::span<const ClassSlot> held)
{
    const bool pool = game == GoldBoxGame::pool_of_radiance;
    RandomState random{2026};
    for (const auto slot : held)
    {
        const std::string what =
            std::string(game_title(game)) + " " + std::string(original::class_slot_id(slot, game));
        const int sides = hit_die(slot);
        const std::array trained{slot};
        constexpr int rolls = 4000;
        for (int level = 2; level <= 14 && reaches(slot, level, game); ++level)
        {
            ClassLevels levels{};
            original::level_in(levels, slot) = level;
            if (!pool && level >= first_fixed_level(slot))
            {
                check(original::roll_training_hit_dice(levels, trained, game, random) ==
                          fixed_hit_points(slot, game),
                      what + " " + std::to_string(level) + ": a fixed gain");
                continue;
            }
            if (level > 2)
            {
                continue; // One level's dice stand for all below the fixed ones.
            }
            int top = 0;
            int least = sides, most = 0;
            for (int roll = 0; roll < rolls; ++roll)
            {
                const int rolled = original::roll_training_hit_dice(levels, trained, game, random);
                least = std::min(least, rolled);
                most = std::max(most, rolled);
                top += rolled == sides ? 1 : 0;
            }
            // The highest face comes up (2s - 1) times in s x s on the better
            // of two dice, once in s on one.
            const double chance = pool ? 1.0 / sides : (2.0 * sides - 1.0) / (sides * sides);
            const double share = static_cast<double>(top) / rolls;
            constexpr double tolerance = 0.035;
            check(least == 1 && most == sides && share > chance - tolerance &&
                      share < chance + tolerance,
                  what + ": the Hit Die of a level, its highest face in " + std::to_string(share) +
                      " of the rolls");
        }
    }
}

void adnd_game(GoldBoxGame game, Tally &tally)
{
    const Campaign campaign(game);
    every_character_trains_to_its_last_level(campaign, tally);
    humans_change_class(campaign, tally);
    class_powers(game);
    const auto held = classes_held(game);
    every_level_from_the_first(game, held);
    hit_dice(game, held);
}

// ---------------------------------------------------------------------------
// The Buck Rogers games.

struct BuckRogersGame
{
    GoldBoxGame game{};
    int starting_level{}, level_limit{};
    // The level from which a level adds fixed Hit Points, and the last one
    // the experience table has.
    int first_fixed_level{}, last_table_level{};
    // What creation lets a player spend, and a Warrior's specializations.
    int career_points{}, general_points{}, specializations{};
};

// chargen.pas, CreateCharacterMenu, TrainingMenu and AddLevelHitPoints.
constexpr std::array buck_rogers_games = std::to_array<BuckRogersGame>({
    {GoldBoxGame::countdown_to_doomsday, 2, 8, 9, 9, 80, 40, 1},
    {GoldBoxGame::matrix_cubed, 7, 20, 10, 20, 0, 0, 3},
});

constexpr std::array all_careers{Profession::rocket_jock, Profession::medic, Profession::warrior,
                                 Profession::engineer,    Profession::rogue, Profession::scout};

const tables::CareerTable &career_table(Profession career)
{
    return tables::careers.at(original::record_career(career) - std::size_t{1});
}

int career_experience(Profession career, int level)
{
    return number(word(career_table(career).experience, static_cast<std::size_t>(level) - 2));
}

Range career_hit_points(Profession career, int level, int constitution, const BuckRogersGame &rules)
{
    const auto &table = career_table(career);
    if (level >= rules.first_fixed_level)
    {
        return {table.fixed_hit_points, table.fixed_hit_points};
    }
    const int bonus =
        tables::buck_rogers_constitution.at(static_cast<std::size_t>(constitution) - 1);
    const int counted = career == Profession::warrior ? bonus : std::min(bonus, 2);
    return {std::max(1, 1 + counted), std::max(1, table.hit_die + counted)};
}

// The rules of every career at every level, the Scout's too, whose tables no
// new character reaches.
void career_tables(const BuckRogersGame &rules)
{
    const std::string title(game_title(rules.game));
    check(original::buck_rogers_starting_level(rules.game) == rules.starting_level &&
              original::buck_rogers_level_limit(rules.game) == rules.level_limit,
          title + ": its first and last levels");
    RandomState random{99};
    for (const auto career : all_careers)
    {
        const std::string what =
            title + " " + std::string(original::buck_rogers_career_name(career)) + " ";
        for (int level = 1; level <= rules.last_table_level; ++level)
        {
            const auto needed = original::career_experience_for_level(career, level, rules.game);
            check(needed && *needed == static_cast<std::uint32_t>(
                                           level == 1 ? 0 : career_experience(career, level)),
                  what + std::to_string(level) + ": its experience");
            check(
                original::career_base_combat(career, level, rules.game) ==
                    number(word(career_table(career).combat, static_cast<std::size_t>(level) - 1)),
                what + std::to_string(level) + ": its combat value");
            check(original::specializes_at(career, level) ==
                      (career == Profession::warrior && level % 2 == 0),
                  what + std::to_string(level) + ": whether it specializes");
            for (int constitution = 1; constitution <= 22; ++constitution)
            {
                const auto range = career_hit_points(career, level, constitution, rules);
                int least = range.most, most = range.least;
                constexpr int rolls = 400;
                for (int roll = 0; roll < rolls; ++roll)
                {
                    const int gained = original::roll_level_hit_points(career, level, constitution,
                                                                       rules.game, random);
                    least = std::min(least, gained);
                    most = std::max(most, gained);
                }
                // The least of two dice is rare, and a level's least is only
                // held not to be passed.
                check(least >= range.least && most == range.most,
                      what + std::to_string(level) + ", Constitution " +
                          std::to_string(constitution) + ": gains " + std::to_string(least) +
                          " to " + std::to_string(most) + " Hit Points");
            }
        }
        check(
            !original::career_experience_for_level(career, rules.last_table_level + 1, rules.game),
            what + ": its table ends");
        std::vector<int> skills;
        for (const auto skill : original::career_skills(career))
        {
            skills.push_back(static_cast<int>(skill));
        }
        check(std::ranges::equal(skills, career_table(career).skills),
              what + ": its career skills are " + listed(skills));
    }
}

int trained_skill(const original::SkillSpending &spending, original::Skill skill)
{
    return original::level_of(spending.levels(), skill);
}

// Every one of the 84 skills is a career skill, one of the general list, or
// refused; the medical ones are a Medic's alone.
void skill_lists(const buck_rogers::Creature &character, const BuckRogersGame &rules,
                 const std::string &who)
{
    const auto career = *original::career_from_record(character.career);
    const auto general = original::general_skills(career);
    for (unsigned at = 1; at <= original::skill_count; ++at)
    {
        const auto skill = original::skill_numbered(at);
        const auto skill_id = static_cast<int>(at);
        const bool medical =
            skill_id >= tables::first_medical_skill && skill_id <= tables::last_medical_skill;
        const bool of_career = std::ranges::find(career_table(career).skills, skill_id) !=
                               career_table(career).skills.end();
        const bool in_general = std::ranges::find(general, skill) != general.end();
        check(original::is_medical_skill(skill) == medical && !(of_career && in_general) &&
                  !(medical && in_general),
              who + ": skill " + std::to_string(at) + " is on one list at most");
        auto spending = original::SkillSpending::at_training(character, rules.game);
        check((spending.add(skill) == original::SkillRefusal::not_listed) ==
                  (!of_career && !in_general),
              who + ": skill " + std::to_string(at) + " is offered when it is listed");
    }
}

// Spends a training's points as far as the screen lets a player: 40 on the
// career's skills and 20 on others, at most 15 a skill, a general skill at
// most to 80 (skills.pas, EditSkills(40, 20, 15)).
void spend_training_points(original::BuckRogersTrainingChoices &choices, const std::string &who)
{
    constexpr int career_points = 40, general_points = 20, most_a_skill = 15;
    constexpr int general_maximum = 80;
    const auto before = choices.character().skills;
    const auto career = *original::career_from_record(choices.character().career);
    check(choices.spending().career_points() == career_points &&
              choices.spending().general_points() == general_points &&
              choices.spending().max_per_skill() == most_a_skill,
          who + ": the points a training gives");
    const auto general = original::general_skills(career);
    const auto of_career = original::career_skills(career);
    std::vector<original::Skill> order(of_career.begin(), of_career.end());
    order.insert(order.end(), general.begin(), general.end());
    int career_spent = 0, general_spent = 0;
    for (const auto skill : order)
    {
        const bool career_skill = original::is_career_skill(career, skill);
        auto &spent = career_skill ? career_spent : general_spent;
        const int had = original::level_of(before, skill);
        int points = 0;
        auto refusal = original::SkillRefusal::none;
        while ((refusal = choices.add_skill(skill)) == original::SkillRefusal::none)
        {
            ++points;
            check(trained_skill(choices.spending(), skill) >= had + points,
                  who + ": a point raises its skill");
        }
        check(points <= most_a_skill &&
                  (career_skill || had >= general_maximum ||
                   trained_skill(choices.spending(), skill) <= general_maximum),
              who + ": a skill's points stop at its maximum");
        spent += points;
        // One point too many is taken back and spent again.
        if (points > 0)
        {
            check(choices.subtract_skill(skill) &&
                      choices.add_skill(skill) == original::SkillRefusal::none,
                  who + ": a point is taken back");
        }
    }
    check(career_spent == career_points && choices.spending().career_points() == 0,
          who + ": spends its 40 career points, not " + std::to_string(career_spent));
    check(general_spent + choices.spending().general_points() == general_points &&
              general_spent > 0,
          who + ": spends its general points");
}

original::GroundRecord record_of(const CampaignParty &party, MemberId id)
{
    const auto record = original::buck_rogers_record_of(party.game_record(id));
    check(record.has_value(), "A Buck Rogers member has its record");
    return *record;
}

void check_buck_rogers_numbers(const CampaignParty &party, MemberId id, Race race,
                               const std::string &who)
{
    const auto character = record_of(party, id).creature;
    const auto career = *original::career_from_record(character.career);
    check(character.base_combat == number(word(career_table(career).combat,
                                               static_cast<std::size_t>(character.level) - 1)),
          who + ": its combat value");
    // One better on each at every third level (TrainingMenu).
    const auto &of_race = tables::buck_rogers_race_saves.at(character.race - std::size_t{1});
    std::array<int, 8> wanted{}, found{};
    for (std::size_t at = 0; at < wanted.size(); ++at)
    {
        wanted[at] = tables::buck_rogers_saves[at] - of_race[at] - character.level / 3;
        found[at] = character.saves[at];
    }
    check(found == wanted && original::buck_rogers_saving_throws(race, character.level) == wanted,
          who + ": its saving throws are " + listed(found));
}

void check_buck_rogers_saved(const Campaign &campaign, const CampaignParty &party, MemberId id,
                             const std::string &who)
{
    const auto saved = encode_campaign(party, nullptr, "level catalog", campaign.game);
    const auto loaded =
        decode_campaign(saved, *campaign.creation, party.rule_module(), "level catalog", nullptr);
    auto restored = campaign.new_party();
    restored.restore(loaded.party);
    check(restored.game_record(id) == party.game_record(id),
          who + ": its record comes back from a save byte for byte");
}

void keep(CampaignParty &party, MemberId id, const original::GroundRecord &record)
{
    party.keep_game_record(id, original::encode_ground_record(record));
}

// One career's walk from its game's first level to the last, as the Training
// menu's session takes it (buck_rogers_host.cpp): the record out of the party,
// trained, its choices made, and back.
void train_career(const Campaign &campaign, const BuckRogersGame &rules, Race race,
                  Profession career, Tally &tally)
{
    RandomState random{1000 + static_cast<std::uint64_t>(tally.careers)};
    original::GroundRecord record;
    record.creature = original::new_buck_rogers_character(race, original::Gender::female, career,
                                                          campaign.game, random);
    record.creature.name = "Catalog";
    auto party = campaign.new_party();
    const auto id =
        party.add_pc(Character(*campaign.creation, original::buck_rogers_draft(record), {}));
    keep(party, id, record);
    const auto name = [&]
    {
        return std::string(game_title(campaign.game)) + ", " +
               std::string(original::buck_rogers_race_name(race)) + " " +
               std::string(original::buck_rogers_career_name(career)) + " " +
               std::to_string(record.creature.level);
    };
    check(record.creature.level == rules.starting_level &&
              record.creature.experience ==
                  static_cast<std::uint32_t>(career_experience(career, rules.starting_level)),
          name() + ": starts with its level's experience");
    check(original::creation_specializations(career, campaign.game) ==
              (career == Profession::warrior ? rules.specializations : 0),
          name() + ": its first specializations");
    const auto creation_points =
        original::SkillSpending::at_creation(record.creature, campaign.game);
    check(creation_points.career_points() == rules.career_points &&
              creation_points.general_points() == rules.general_points,
          name() + ": the skill points of creation");
    check_buck_rogers_numbers(party, id, race, name());
    skill_lists(record.creature, rules, name());

    const auto credits = record.creature.credits;
    int specialized = 0;
    while (record.creature.level < rules.level_limit)
    {
        const int next = record.creature.level + 1;
        const auto needed = static_cast<std::uint32_t>(career_experience(career, next));
        record.creature.experience = needed - 1;
        check(original::training_refusal(record.creature, campaign.game) ==
                  original::TrainingRefusal::not_enough_experience,
              name() + ": a point of experience short of the next level");
        // Every second time far more than it needs, which is cut.
        constexpr std::uint32_t too_much = 500'000'000;
        record.creature.experience = next % 2 == 0 ? too_much : needed;
        check(original::training_refusal(record.creature, campaign.game) ==
                  original::TrainingRefusal::none,
              name() + ": has the experience of the next level");
        const auto before = record.creature;
        original::train_buck_rogers_character(record.creature, campaign.game, random);
        check(record.creature.level == next, name() + ": rises one level");
        // Matrix Cubed's last level keeps its experience: the original read
        // past its table (docs/PROJECT-REFERENCE.md, Bugs).
        const auto kept =
            next < rules.last_table_level
                ? std::min(before.experience,
                           static_cast<std::uint32_t>(career_experience(career, next + 1)) - 1)
                : before.experience;
        check(record.creature.experience == kept, name() + ": keeps " + std::to_string(kept) +
                                                      " experience, not " +
                                                      std::to_string(record.creature.experience));
        const auto gain = career_hit_points(career, next, before.abilities[2], rules);
        const int gained = record.creature.hit_point_maximum - before.hit_point_maximum;
        check(gained >= gain.least && gained <= gain.most &&
                  record.creature.hit_points - before.hit_points == gained,
              name() + ": gains " + std::to_string(gained) + " Hit Points");

        original::BuckRogersTrainingChoices choices(record.creature, campaign.game);
        const bool specializes = career == Profession::warrior && next % 2 == 0;
        check(choices.specializations_owed() == (specializes ? 1 : 0) &&
                  choices.complete() == !specializes,
              name() + ": a Warrior specializes at every second level");
        if (specializes)
        {
            const auto weapon = static_cast<std::uint8_t>(1 + specialized / 3);
            check(choices.specialize(weapon) && choices.complete() && !choices.specialize(weapon),
                  name() + ": chooses one specialization");
            ++specialized;
        }
        spend_training_points(choices, name());
        record.creature = choices.character();
        keep(party, id, record);
        check_buck_rogers_numbers(party, id, race, name());
        check(record.creature.credits == credits, name() + ": trains for nothing");
        check_buck_rogers_saved(campaign, party, id, name());
        ++tally.trainings;
    }
    record.creature.experience = 2'000'000'000;
    check(original::training_refusal(record.creature, campaign.game) ==
              original::TrainingRefusal::at_level_limit,
          name() + ": rises no further");
    ++tally.careers;
}

void buck_rogers_game(GoldBoxGame game, Tally &tally)
{
    const auto rules = std::ranges::find(buck_rogers_games, game, &BuckRogersGame::game);
    check(rules != buck_rogers_games.end(),
          std::string(game_title(game)) + " has no careers in this test");
    career_tables(*rules);
    const Campaign campaign(game);
    const auto races = original::buck_rogers_creation_races();
    check(races.size() == tables::buck_rogers_race_careers.size(),
          "Creation offers " + std::to_string(races.size()) + " races");
    for (const auto race : races)
    {
        std::string offered;
        for (const auto career : original::buck_rogers_careers(race))
        {
            offered += (offered.empty() ? "" : " ") +
                       std::to_string(unsigned{original::record_career(career)});
            train_career(campaign, *rules, race, career, tally);
        }
        const auto row = static_cast<std::size_t>(race) - static_cast<std::size_t>(Race::terran);
        check(offered == tables::buck_rogers_race_careers.at(row),
              std::string(original::buck_rogers_race_name(race)) + ": its careers are " + offered);
    }
}

void no_table_is_unused()
{
    for (const auto &game : games)
    {
        for (const auto &table : game.classes)
        {
            check(reached_rows().contains({game.game, table.row}),
                  std::string(game_title(game.game)) + ": a character reaches class row " +
                      std::to_string(static_cast<unsigned>(table.row)));
        }
    }
}
} // namespace

int main()
{
    try
    {
        Tally tally;
        for (const auto game : gold_box_games)
        {
            if (is_buck_rogers(game))
            {
                buck_rogers_game(game, tally);
            }
            else
            {
                adnd_game(game, tally);
            }
        }
        no_table_is_unused();
        std::cout << "Original level-up catalog passed: " << tally.characters << " characters, "
                  << tally.trainings << " trainings, " << tally.changes << " changes of class, "
                  << tally.careers << " careers.\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
