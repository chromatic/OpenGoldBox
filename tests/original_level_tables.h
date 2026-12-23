#pragma once

// The class tables of the original AD&D games, copied from their sources and
// kept apart from the engine's own tables: what original_level_up_catalog_tests
// checks the engine against. Each group names the source file it comes from,
// under the reconstructed sources of its game.

#include "opengold/gold_box_game.h"

#include <array>
#include <string_view>

namespace opengold::test::original_tables
{

// A class's row in the games' experience and spell tables. The Krynn games
// split the cleric by its god, the knight by its order and the magic-user by
// its robe.
enum class ClassRow
{
    cleric,
    neutral_cleric,
    fighter,
    crown_knight,
    sword_knight,
    rose_knight,
    paladin,
    ranger,
    magic_user,
    white_robe,
    red_robe,
    thief
};

struct ClassTable
{
    ClassRow row{};
    // The experience of level 2, 3 and so on, and what each level past the
    // list adds (0: the list's end is the class's).
    std::string_view experience;
    int more_a_level{};
    // The spells a day at level 1, 2 and so on: a digit for each spell level.
    // The last entry holds for the levels past it. A ranger's druid spells
    // stand before the slash and its magic-user spells after it.
    std::string_view slots;
};

// pool-of-radiance/src/gdconsts.pas, classXpTable.
inline constexpr std::array pool_classes = std::to_array<ClassTable>({
    {ClassRow::cleric, "1501 3001 6001 13001 27501", 0, "1 2 21 32 331 332"},
    {ClassRow::fighter, "2001 4001 8001 18001 35001 70001 125001", 0, ""},
    {ClassRow::magic_user, "2501 5001 10001 22501 40001", 0, "1 2 21 32 421 422"},
    {ClassRow::thief, "1251 2501 5001 10001 20001 42501 70001 110001", 0, ""},
});

// curse-of-the-azure-bonds/src/gdconsts.pas, classExperience
// gateway-to-the-savage-frontier/src/gdconsts.pas, experienceSpellsClass.
inline constexpr std::array curse_classes = std::to_array<ClassTable>({
    {ClassRow::cleric, "1501 3001 6001 13001 27501 55001 110001 225001 450001", 0,
     "1 2 21 32 331 332 3321 3332 44321 44332"},
    {ClassRow::fighter, "2001 4001 8001 18001 35001 70001 125001 250001 500001 750001 1000001", 0,
     ""},
    {ClassRow::paladin, "2751 5501 12001 24001 45001 95001 175001 350001 700001 1050001", 0,
     "0 0 0 0 0 0 0 0 1 2 21"},
    {ClassRow::ranger, "2251 4501 10001 20001 40001 90001 150001 225001 325001 650001", 0,
     "0/0 0/0 0/0 0/0 0/0 0/0 0/0 1/0 1/1 2/1 2/2"},
    {ClassRow::magic_user, "2501 5001 10001 22501 40001 60001 90001 135001 250001 375001", 0,
     "1 2 21 32 421 422 4321 4332 43321 44322 44433"},
    {ClassRow::thief, "1251 2501 5001 10001 20001 42501 70001 110001 160001 220001 440001", 0, ""},
});

// secret-of-the-silver-blades/src/gdconsts.pas, classProgression.
inline constexpr std::array secret_classes = std::to_array<ClassTable>({
    {ClassRow::cleric,
     "1501 3001 6001 13001 27501 55001 110001 225001 450001 675001 900001 1125001 "
     "1350001 1575001",
     0, "1 2 21 32 331 332 3321 3332 44321 44332 544321 655322 666422 666532 777542"},
    {ClassRow::fighter,
     "2001 4001 8001 18001 35001 70001 125001 250001 500001 750001 1000001 1250001 "
     "1500001 1750001",
     0, ""},
    {ClassRow::paladin,
     "2751 5501 12001 24001 45001 95001 175001 350001 700001 1050001 1400001 1750001 "
     "2100001 2460001",
     0, "0 0 0 0 0 0 0 0 1 2 21 22 221 321 3211"},
    {ClassRow::ranger,
     "2251 4501 10001 20001 40001 90001 150001 225001 325001 650001 975001 1300001 "
     "1625001 1950001",
     0, "0/0 0/0 0/0 0/0 0/0 0/0 0/0 1/0 1/1 2/1 2/2 21/2 21/21 22/21 22/22"},
    {ClassRow::magic_user,
     "2501 5001 10001 22501 40001 60001 90001 135001 250001 375001 750001 1125001 "
     "1500001 1875001",
     0, "1 2 21 32 421 422 4321 4332 43321 44322 44433 444441 555442 5554421 5555521"},
    {ClassRow::thief,
     "1251 2501 5001 10001 20001 42501 70001 110001 160001 220001 440001 660001 880001 "
     "1100001 1320001 1540001 1760001",
     0, ""},
});

// pools-of-darkness/src/gdconsts.pas, classLevelTable
// treasures-of-the-savage-frontier/src/gdconsts.pas, classLevelTable
// forgotten-realms-unlimited-adventures/src/c/chartab.c, level_xp_table.
inline constexpr std::array pools_of_darkness_classes = std::to_array<ClassTable>({
    {ClassRow::cleric, "1501 3001 6001 13001 27501 55001 110001 225001 450001 675001", 225000,
     "1 2 21 32 331 332 3321 3332 44321 44332 544321 655322 666422 666532 777542 7776531 "
     "8886531 8887641 9997642 9998752 9999862 9999963 9999973 9999983 9999984 9999994 "
     "9999995 9999996 9999997"},
    {ClassRow::fighter, "2001 4001 8001 18001 35001 70001 125001 250001 500001 750001", 250000, ""},
    {ClassRow::paladin, "2751 5501 12001 24001 45001 95001 175001 350001 700001 1050000", 350000,
     "0 0 0 0 0 0 0 0 1 2 21 22 221 321 3211 3311 3321 3331 3332 3333"},
    {ClassRow::ranger, "2251 4501 10001 20001 40001 90001 150001 225001 325001 650000", 325000,
     "0/0 0/0 0/0 0/0 0/0 0/0 0/0 1/0 1/1 2/1 2/2 21/2 21/21 22/21 22/22 221/22 222/22"},
    {ClassRow::magic_user, "2501 5001 10001 22501 40001 60001 90001 135001 250001 375001", 375000,
     "1 2 21 32 421 422 4321 4332 43321 44322 44433 444441 555442 5554421 5555521 "
     "55555321 55555332 555553321 555553331 555554332 555554442 555555443 555555553 "
     "555555554 555555555 666655555 666666655 666666666 777766666"},
    {ClassRow::thief, "1251 2501 5001 10001 20001 42501 70001 110001 160001 220001", 220000, ""},
});

// champions-of-krynn/src/gdconsts.pas, classProgression.
inline constexpr std::array champions_classes = std::to_array<ClassTable>({
    {ClassRow::cleric, "4000 7500 15250 25000 40000 90000 160000", 0,
     "1 2 21 22 331 332 3321 3332"},
    {ClassRow::neutral_cleric, "3000 6000 13000 27500 55000 110000 225000", 0,
     "2 21 321 422 432 4321 4431 4432"},
    {ClassRow::fighter, "2001 4001 8001 18001 35001 70001 125001", 0, ""},
    {ClassRow::crown_knight, "5000 10000 18500 37000 85000 140000 220000", 0, ""},
    {ClassRow::sword_knight, "5000 12000 24000 45000 95000 175000 350000", 0, "0 0 0 0 0 1 2 21"},
    {ClassRow::rose_knight, "5000 12000 27000 60000 125000 200000 425000", 0, "0 0 0 0 0 1 2 21"},
    {ClassRow::ranger, "2251 4501 10001 20001 40001 90001", 0, ""},
    {ClassRow::white_robe, "5000 10000 20000 38000 55000 100000 200000", 0,
     "1 2 21 32 421 422 4321 4332"},
    {ClassRow::red_robe, "5000 10000 18000 36000 50000 90000 180000", 0,
     "1 2 21 321 431 432 4321 4332"},
    {ClassRow::thief, "1251 2501 5001 10001 20001 42501 70001 110001", 0, ""},
});

// death-knights-of-krynn/src/gdconsts.pas, classProgression.
inline constexpr std::array death_knights_classes = std::to_array<ClassTable>({
    {ClassRow::cleric,
     "4000 7500 15250 25000 40000 90000 160000 250000 500000 750000 1000000 1250000 "
     "1500000",
     0, "1 2 21 22 331 332 3321 3332 44321 44332 544321 655322 666422 666532"},
    {ClassRow::neutral_cleric,
     "3000 6000 13000 27500 55000 110000 225000 450000 675000 900000 1125000 1350000 "
     "1575000",
     0, "2 21 321 422 432 4321 4431 4432 54321 54332 553321 5544321 6554321 6665421"},
    {ClassRow::fighter,
     "2001 4001 8001 18001 35001 70001 125001 250001 500001 750001 1000001 1250001 "
     "1500001",
     0, ""},
    {ClassRow::crown_knight,
     "5000 10000 18500 37000 85000 140000 220000 300000 600000 900000 1200000 1500000 "
     "1800000",
     0, ""},
    {ClassRow::sword_knight,
     "5000 12000 24000 45000 95000 175000 350000 700000 1050000 1400000 1750000 2100000 "
     "2450000",
     0, "0 0 0 0 0 1 2 21 32 42 421 5311 54111 652111"},
    {ClassRow::rose_knight,
     "5000 12000 27000 60000 125000 200000 425000 800000 1500000 2000000 2500000 3000000 "
     "3500000",
     0, "0 0 0 0 0 1 2 21 32 42 421 5311 54111 652111"},
    {ClassRow::ranger,
     "2251 4501 10001 20001 40001 90001 150001 225001 325001 650001 975001 1300001 "
     "1625001",
     0, "0/0 0/0 0/0 0/0 0/0 0/0 0/0 1/0 1/1 2/1 2/2 21/2 21/21 22/21"},
    {ClassRow::white_robe,
     "5000 10000 20000 38000 55000 100000 200000 400000 600000 800000 1000000 1250000 "
     "1500000",
     0, "1 2 21 32 421 422 4321 4332 43321 443221 4443321 44444321 55544321"},
    {ClassRow::red_robe,
     "5000 10000 18000 36000 50000 90000 180000 350000 500000 700000 900000 1100000 "
     "1300000",
     0, "1 2 21 32 421 422 4321 4332 43321 443221 4443321 44444321 55544321"},
    {ClassRow::thief,
     "1251 2501 5001 10001 20001 42501 70001 110001 160001 220001 440001 660001 880001 "
     "1100001 1320001 1540001 1760001",
     0, ""},
    {ClassRow::paladin,
     "2751 5501 12001 24001 45001 95001 175001 350001 700001 1050001 1400001 1750001 "
     "2100001",
     0, "0 0 0 0 0 0 0 0 1 2 21 22 221 321"},
});

// dark-queen-of-krynn/src/c/chartab.c, xp_by_level.
inline constexpr std::array dark_queen_classes = std::to_array<ClassTable>({
    {ClassRow::cleric,
     "4000 7500 15250 25000 40000 90000 160000 250000 500000 750000 1000000 1250000 "
     "1500000 1750000 2000000 2250000",
     250000,
     "1 2 21 22 331 332 3321 3332 44321 44332 544321 655322 666422 666532 777542 7776531 "
     "8886531 8887642 9997642 9998752 9999862 9999963 9999973 9999983 9999984 9999994 "
     "9999995 9999996 9999997"},
    {ClassRow::neutral_cleric,
     "3000 6000 13000 27500 55000 110000 225000 450000 675000 900000 1125000 1350000 "
     "1575000 1800000 2025000 2250000",
     225000,
     "2 21 321 422 432 4321 4431 4432 54321 54332 553321 5544321 6554321 6666421 6666431 "
     "6666541 7666542 7666543 7766553 7777653 8777654 8877754 8877764 8877774 8888775 "
     "8888885 8888886 8888887 8888888"},
    {ClassRow::fighter,
     "2001 4001 8001 18001 35001 70001 125001 250001 500001 750001 1000001 1250001 "
     "1500001 1750001 2000001 2250001",
     250000, ""},
    {ClassRow::crown_knight,
     "5000 10000 18500 37000 85000 140000 220000 300000 600000 900000 1200000 1500000 "
     "1800000 2100000 2400000 2700000",
     500000, ""},
    {ClassRow::sword_knight,
     "5000 12000 24000 45000 95000 175000 350000 700000 1050000 1400000 1750000 2100000 "
     "2450000 2800000 3150000 3500000",
     500000, "0 0 0 0 0 1 2 21 32 42 421 5311 64111 752111 8632111 9732211 9843321 9954321"},
    {ClassRow::rose_knight,
     "5000 12000 27000 60000 125000 200000 425000 800000 1500000 2000000 2500000 3000000 "
     "3500000 4000000 4500000 5000000",
     500000, "0 0 0 0 0 1 2 21 32 42 421 5311 64111 752111 8632111 9732211 9843321 9954321"},
    {ClassRow::ranger,
     "2251 4501 10001 20001 40001 90001 150001 225001 325001 650001 975001 1300001 "
     "1625001 1950001 2275001 2600001",
     325000, "0/0 0/0 0/0 0/0 0/0 0/0 0/0 1/0 1/1 2/1 2/2 21/2 21/21 22/21 22/22 221/22 222/22"},
    {ClassRow::white_robe,
     "5000 10000 20000 38000 55000 100000 200000 400000 600000 800000 1000000 1250000 "
     "1500000 1750000 2000000 2250000",
     250000,
     "1 2 21 32 421 422 4321 4332 43321 443221 4443321 44444321 55544321 55544321 "
     "555553221 555554221 555554332 555554333 555555333 555555433 555555443 555555543 "
     "555555553 555555554 555555555 666655555 666666655 666666666 777766666"},
    {ClassRow::red_robe,
     "5000 10000 18000 36000 50000 90000 180000 350000 500000 700000 900000 1100000 "
     "1300000 1500000 1700000 1900000",
     200000,
     "1 2 21 321 431 432 4321 4332 43321 543221 544332 5444421 55544211 55544221 "
     "555552211 655553211 655553321 665553322 665553332 665554332 665554432 665554442 "
     "666555442 766655542 776665542 776666543 776666554 877666655 888766665"},
    {ClassRow::thief,
     "1251 2501 5001 10001 20001 42501 70001 110001 160001 220001 440001 660001 880001 "
     "1100001 1320001 1540001",
     220000, ""},
    {ClassRow::paladin,
     "2751 5501 12001 24001 45001 95001 175001 350001 700001 1050001 1400001 1750001 "
     "2100001 2450001 2800001 3150001",
     350000, "0 0 0 0 0 0 0 0 1 2 21 22 221 321 3211 3311 3321 3331"},
});

// A group of levels, up to `through`, that share a row.
struct SaveRow
{
    int through{};
    // Paralysis, poison and death; petrification; rods; breath; spells.
    std::array<int, 5> throws{};
};

inline constexpr int every_later_level = 1000;

// The saving throws, one table for all the games as far as each goes:
// pools-of-darkness/src/gdconsts.pas, savingThrowTable. Its cleric's and
// thief's level 19 repeat the row before it; the engine gives them level 20's
// (docs/CAMPAIGN-GUIDE.md, Bugs).
inline constexpr std::array cleric_saves = std::to_array<SaveRow>({
    {3, {10, 13, 14, 16, 15}},
    {6, {9, 12, 13, 15, 14}},
    {9, {7, 10, 11, 13, 12}},
    {12, {6, 9, 10, 12, 11}},
    {15, {5, 8, 9, 11, 10}},
    {18, {4, 7, 8, 10, 9}},
    {every_later_level, {2, 5, 6, 8, 7}},
});
inline constexpr std::array fighter_saves = std::to_array<SaveRow>({
    {2, {14, 15, 16, 17, 17}},
    {4, {13, 14, 15, 16, 16}},
    {6, {11, 12, 13, 13, 14}},
    {8, {10, 11, 12, 12, 13}},
    {10, {8, 9, 10, 9, 11}},
    {12, {7, 8, 9, 8, 10}},
    {14, {5, 6, 7, 5, 8}},
    {16, {4, 5, 6, 4, 7}},
    {every_later_level, {3, 4, 5, 4, 6}},
});
inline constexpr std::array magic_user_saves = std::to_array<SaveRow>({
    {5, {14, 13, 11, 15, 12}},
    {10, {13, 11, 9, 13, 10}},
    {15, {11, 9, 7, 11, 8}},
    {20, {10, 7, 5, 9, 6}},
    {every_later_level, {8, 5, 3, 7, 4}},
});
inline constexpr std::array thief_saves = std::to_array<SaveRow>({
    {4, {13, 12, 14, 16, 15}},
    {8, {12, 11, 12, 15, 13}},
    {12, {11, 10, 10, 14, 11}},
    {16, {10, 9, 8, 13, 9}},
    {20, {9, 8, 6, 12, 7}},
    {every_later_level, {8, 7, 4, 11, 5}},
});

// Each class's THAC0 at level 1, 2 and so on; the last holds past the row. No
// character's is worse than 20 (classcal.pas, RecalcClassStats, which counts
// a class without a level at its level 0).
struct Thac0Rows
{
    std::string_view cleric, fighter, magic_user, thief;
};

// pool-of-radiance/src/gamedat5.pas, thac0Tbl.
inline constexpr Thac0Rows pool_thac0{
    "20 20 20 18 18 18 16 16 16 14",
    "20 19 18 17 16 15 14 13 12 11",
    "20 20 20 20 20 19",
    "20 20 20 20 19 19 19 19 16 16",
};
// curse-of-the-azure-bonds/src/gdconsts.pas, classThac0; the same rows in
// Secret (baseToHitTbl), Gateway (thac0Tbl) and Champions (thac0Table).
inline constexpr Thac0Rows curse_thac0{
    "20 20 20 18 18 18 16 16 16 14 14 14 12 12 12 10",
    "20 20 18 17 16 15 14 13 12 11 10 9 8 7 6 5 4 3",
    "20 20 20 20 20 19 19 19 19 19 17 17 17 17 17 14",
    "20 20 20 20 19 19 19 19 16 16 16 16 14 14 14 14 12",
};
// death-knights-of-krynn/src/gdconsts.pas, thac0Table.
inline constexpr Thac0Rows death_knights_thac0{
    "20 20 20 18 18 18 16 16 16 14 14 14 12 12 12 10",
    "20 20 18 17 16 15 14 13 12 11 10 9 8 7 6 5 4 4",
    "20 20 20 20 20 19 19 19 19 19 17 17 17 17 17 16",
    "20 20 20 20 19 19 19 19 16 16 16 16 15 15 15 15 14",
};
// pools-of-darkness/src/gdconsts.pas, thac0ByLevel; the same rows in Treasures
// (thac0Tbl), Unlimited Adventures and Dark Queen (combtab.c,
// attack_scores_by_level).
inline constexpr Thac0Rows pools_of_darkness_thac0{
    "20 20 20 18 18 18 16 16 16 14 14 14 12 12 12 10 10 10 9",
    "20 20 18 18 16 16 14 14 12 12 10 10 8 8 6 6 4",
    "20 20 20 20 20 19 19 19 19 19 16 16 16 16 16 13 13 13 13 13 11",
    "20 20 20 20 19 19 19 19 16 16 16 16 14 14 14 14 12 12 12 12 10",
};

// A thief's chances at levels 1 to 18: pick pockets, open locks, find and
// remove traps, move silently, hide in shadows, hear noise, climb walls, read
// languages (pools-of-darkness/src/gdconsts.pas, thiefSkillsByLevel).
inline constexpr std::array<std::array<int, 8>, 18> thief_skills{{
    {30, 25, 20, 15, 10, 10, 85, 0},
    {35, 29, 25, 21, 15, 10, 86, 0},
    {40, 33, 30, 27, 20, 15, 87, 0},
    {45, 37, 35, 33, 25, 15, 88, 20},
    {50, 42, 40, 40, 31, 20, 90, 25},
    {55, 47, 45, 47, 37, 20, 92, 30},
    {60, 52, 50, 55, 43, 25, 94, 35},
    {65, 57, 55, 62, 49, 25, 96, 40},
    {70, 62, 60, 70, 56, 30, 98, 45},
    {80, 67, 65, 78, 63, 30, 99, 50},
    {90, 72, 70, 86, 70, 35, 99, 55},
    {100, 77, 75, 94, 77, 35, 99, 60},
    {105, 82, 80, 99, 85, 40, 99, 65},
    {110, 87, 85, 99, 93, 40, 99, 70},
    {115, 92, 90, 99, 99, 50, 100, 75},
    {125, 97, 95, 99, 99, 50, 100, 80},
    {125, 99, 99, 99, 99, 55, 100, 80},
    {130, 99, 99, 99, 99, 55, 100, 85},
}};
// Curse's, Gateway's and Champions' (curse-of-the-azure-bonds/src/gdconsts.pas,
// thiefSkillBase) read languages at levels 11 and 12.
inline constexpr std::array curse_read_languages{60, 65};
// Death Knights' rows 11 to 18 that differ (thiefSkillBase): read languages,
// climb walls at 99 throughout, and pick pockets at 125 at level 18.
inline constexpr std::array death_knights_read_languages{60, 65, 70, 75, 80, 80, 80, 80};
inline constexpr int death_knights_climb_walls = 99;
inline constexpr int death_knights_last_pick_pockets = 125;

// What a Dexterity of 9 to 19 adds to the first five skills (dexAdj). Pick
// pockets at 10 and open locks at 16 are corrected from -19 and -5
// (docs/CAMPAIGN-GUIDE.md, Bugs).
inline constexpr std::array<std::array<int, 5>, 11> thief_dexterity{{
    {-15, -10, -10, -20, -10},
    {-10, -5, -10, -15, -5},
    {-5, 0, -5, -10, 0},
    {0, 0, 0, -5, 0},
    {0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0},
    {0, 5, 0, 0, 0},
    {5, 10, 0, 5, 5},
    {10, 15, 5, 10, 10},
    {15, 20, 10, 12, 12},
}};

// What a race adds to the eight skills (curse-of-the-azure-bonds/src/
// gdconsts.pas, thiefRaceAdjustments). The Krynn games keep the rows and give
// them their own races' numbers: Silvanesti, Qualinesti, half-elf, mountain
// dwarf, hill dwarf, kender, human.
inline constexpr std::array<int, 8> dwarf_skills{0, 10, 15, 0, 0, 0, -10, -5};
inline constexpr std::array<int, 8> elf_skills{5, -5, 0, 5, 10, 5, 0, 0};
inline constexpr std::array<int, 8> gnome_skills{0, 5, 10, 5, 5, 10, -15, 0};
inline constexpr std::array<int, 8> half_elf_skills{10, 0, 0, 0, 5, 0, 0, 0};
inline constexpr std::array<int, 8> halfling_skills{5, 5, 5, 10, 15, 5, -15, -5};
inline constexpr std::array<int, 8> half_orc_skills{-5, 5, 5, 0, 0, 5, 5, -10};
inline constexpr std::array<int, 8> human_skills{};

// How many spells of each spell level the games' own tables hold, a digit
// or, past nine, a letter from A (10) on. The Krynn games' magic-users have
// their robe's lists instead, below.
struct SpellCounts
{
    std::string_view cleric, druid, magic_user;
};

// pool-of-radiance/src/gdconsts.pas, spellTable.
inline constexpr SpellCounts pool_spells{"879", "", "D7B"};
// curse-of-the-azure-bonds/src/gdconsts.pas, spellProperties; Gateway's
// spellTable is the same.
inline constexpr SpellCounts curse_spells{"87866", "4", "D7BA4"};
// secret-of-the-silver-blades/src/gdconsts.pas, spellDefs.
inline constexpr SpellCounts secret_spells{"878662", "43", "D7BA453"};
// pools-of-darkness/src/gdconsts.pas, spellTable; unlimited adventures'
// spelltab.c, spell_info_table.
inline constexpr SpellCounts pools_of_darkness_spells{"8786634", "434", "D7BA65343"};
// champions-of-krynn/src/gdconsts.pas, knownSpellTable.
inline constexpr SpellCounts champions_spells{"5754", "4", ""};
// death-knights-of-krynn/src/gdconsts.pas, spellsByLevel and spellTable.
inline constexpr SpellCounts death_knights_spells{"5754412", "42", ""};
// dark-queen-of-krynn/src/c/chartab.c, spells_by_level, and spelltab.c,
// spell_info.
inline constexpr SpellCounts dark_queen_spells{"5754422", "434", "D7BA65343"};

// The magic-user spells each robe learns, by the game's own numbers, a list
// for each spell level.
struct RobeLists
{
    std::array<std::string_view, 9> white, red;
};

// champions-of-krynn/src/gdconsts.pas, knownSpellTable.
inline constexpr RobeLists champions_robes{
    {{"10 11 14 15 16 18 19 21", "29 34 33", "46 47 49 51 52 54", "85 87 81 82 86 88 89"}},
    {{"9 11 12 15 18 19 20", "29 30 31 32 34 35", "45 47 48 50 51 55", "85 87 83 84"}},
};
// death-knights-of-krynn/src/gdconsts.pas, spellsByLevel.
inline constexpr RobeLists death_knights_robes{
    {{"10 11 14 15 16 18 19 21", "29 34 33", "46 47 49 51 52 54", "85 87 81 82 86 88 89 100",
      "91 92 93 94", "56 63", "108 110", "111 112 113 114"}},
    {{"9 11 12 15 18 19 20", "29 30 31 32 34 35", "45 47 48 50 51 55", "85 87 83 84", "90 98",
      "56 60 66 72", "108 109 110", "114"}},
};
// dark-queen-of-krynn/src/c/chartab.c, spells_by_level.
inline constexpr RobeLists dark_queen_robes{
    {{"10 11 14 15 16 18 19 21", "29 34 33", "46 47 49 51 52 54", "100 81 82 85 86 87 88 89",
      "91 92 93 94", "110 112", "115 117", "120 122 121 123", "124 126 125"}},
    {{"9 11 12 15 18 19 20", "29 30 31 32 34 35", "45 47 48 50 51 55", "85 87 83 84", "118 119 92",
      "110 111 113 114", "115 116 117", "123", "124 126"}},
};

// ---------------------------------------------------------------------------
// The two Buck Rogers games. Matrix Cubed's tables hold Countdown's and run on
// (buck-rogers-matrix-cubed/src/gdconsts.pas; Countdown's own go to level 9).

struct CareerTable
{
    // experienceNeeded, for level 2, 3 and so on.
    std::string_view experience;
    // careerBaseCombat, for level 1, 2 and so on.
    std::string_view combat;
    // careerSkills, by the skills' numbers.
    std::array<int, 8> skills{};
    // The sides of a level's Hit Dice, and what each level past them adds
    // (chargen.pas, AddLevelHitPoints).
    int hit_die{}, fixed_hit_points{};
};

// In the careers' order in a record: Rocketjock, Medic, Warrior, Engineer,
// Rogue and Scout.
inline constexpr std::array careers = std::to_array<CareerTable>({
    {"1250 2500 5000 10000 20000 40000 70000 110000 160000 220000 440000 880000 1760000 3520000 "
     "7040000 14080000 28160000 56320000 112640000",
     "40 40 41 41 42 42 43 43 44 44 45 45 46 46 47 47 48 48 49 49",
     {83, 67, 56, 51, 52, 53, 54, 59},
     6,
     2},
    {"1500 3000 6000 12000 24000 48000 96000 192000 384000 768000 1536000 3072000 6144000 "
     "12288000 24576000 49152000 98304000 196608000 393216000",
     "40 40 40 42 42 42 44 44 44 46 46 46 48 48 48 50 50 50 52 52",
     {17, 18, 19, 23, 20, 21, 22, 16},
     6,
     2},
    {"2000 4000 8000 16000 32000 64000 125000 250000 500000 750000 1000000 2000000 4000000 "
     "8000000 16000000 32000000 64000000 128000000 256000000",
     "40 41 42 43 44 45 46 47 48 49 50 51 52 53 54 55 56 57 58 59",
     {83, 73, 31, 67, 56, 62, 11, 14},
     10,
     3},
    {"1250 2500 5000 10000 20000 40000 70000 110000 160000 220000 440000 880000 1760000 3520000 "
     "7040000 14080000 28160000 56320000 112640000",
     "40 40 40 42 42 42 44 44 44 46 46 46 48 48 48 50 50 50 52 52",
     {83, 1, 2, 3, 4, 5, 6, 67},
     8,
     2},
    {"1250 2500 5000 10000 20000 40000 70000 110000 160000 220000 440000 880000 1760000 3520000 "
     "7040000 14080000 28160000 56320000 112640000",
     "40 40 41 41 42 42 43 43 44 44 45 45 46 46 47 47 48 48 49 49",
     {83, 7, 8, 61, 62, 63, 65, 76},
     6,
     2},
    {"2250 4500 9000 18000 36000 75000 150000 300000 600000 900000 1500000 3000000 6000000 "
     "12000000 24000000 48000000 96000000 192000000 384000000",
     "40 41 42 43 44 45 46 47 48 49 50 51 52 53 54 55 56 57 58 59",
     {83, 60, 74, 62, 65, 80, 84, 30},
     6,
     2},
});

// The skills only a Medic has (skills.pas, BuildSkillLists).
inline constexpr int first_medical_skill = 16;
inline constexpr int last_medical_skill = 23;

// constitutionLevelBonus, for a Constitution of 1 to 22; careers other than
// the Warrior's stop at 2.
inline constexpr std::array buck_rogers_constitution{-3, -2, -2, -1, -1, -1, 0, 0, 0, 0, 0,
                                                     0,  0,  0,  1,  2,  3,  4, 5, 5, 6, 6};

// baseSavingThrows, and raceSaveAdjust for the six races creation offers, by
// their numbers in a record: Terran, Martian, Venusian, Mercurian, Tinker and
// Desert Runner.
inline constexpr std::array buck_rogers_saves{15, 14, 14, 13, 13, 16, 13, 13};
inline constexpr std::array<std::array<int, 8>, 6> buck_rogers_race_saves{{
    {1, 0, 0, 0, 0, 0, 0, 0},
    {-1, 0, 0, 0, 1, 1, -1, 1},
    {1, 3, 0, 1, 1, -2, 3, -2},
    {1, 0, 0, 0, 3, 1, 4, -3},
    {0, -1, -3, -2, 0, 0, 0, 0},
    {2, 0, 1, 1, 2, 2, -3, 4},
}};

// raceCareers, as careers' numbers from 1; the human races' menus stop before
// the Scout, which no new character can be.
inline constexpr std::array<std::string_view, 6> buck_rogers_race_careers{
    "1 2 3 4 5", "1 2 3 4 5", "1 2 3 4 5", "1 2 3 4 5", "2 4", "1 3 4"};

} // namespace opengold::test::original_tables
