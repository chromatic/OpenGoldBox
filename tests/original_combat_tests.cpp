#include "original_combat_test_support.h"

// Fights under the original rules (docs/CAMPAIGN-GUIDE.md, plan step 4).
// The tests are split by topic into original_combat_<topic>_tests.cpp, each
// with a run function called below; a test's name says the rule it checks.
// Helpers used by more than one topic are in original_combat_test_support.
// What each single effect does to the numbers is in the *_efficacy_tests.cpp
// files, and every spell and item in the *_catalog_tests.cpp files.

int main()
{
    try
    {
        combat_tests::run_touches_tests();
        combat_tests::run_leadership_tests();
        combat_tests::run_turns_tests();
        combat_tests::run_missiles_tests();
        combat_tests::run_spells_tests();
        combat_tests::run_curse_tests();
        combat_tests::run_gear_tests();
        combat_tests::run_later_spells_tests();
        combat_tests::run_computer_tests();
        combat_tests::run_secret_tests();
        combat_tests::run_kit_tests();
        combat_tests::run_darkness_tests();
        std::cout << "Original-rules combat passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
