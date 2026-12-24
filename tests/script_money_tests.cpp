#include "script_money.h"
#include "test_support.h"
#include <iostream>

using namespace opengold;
using namespace opengold::por;

int main()
{
    using enum GoldBoxGame;
    using opengold::test::check;
    try
    {
        constexpr CoinRates original{{1, 10, 100, 200, 1000}};
        check(gold_script_text(pool_of_radiance, 0, 0x9C67, "PASSAGE COSTS 1 PLATINUM PIECE.",
                               original) == "PASSAGE COSTS 5 GP." &&
                  gold_script_text(pool_of_radiance, 0, 0x9C67, "PASSAGE COSTS 1 PLATINUM PIECE.",
                                   srd_coin_rates) == "PASSAGE COSTS 10 GP.",
              "A fare uses the campaign's exchange rate");
        check(gold_script_text(treasures_of_the_savage_frontier, 23, 0x8FA5,
                               "1 PLATINUM PIECE PLUS A 4 PLATINUM PIECE DEPOSIT",
                               original) == "5 GP PLUS A 20 GP DEPOSIT",
              "A single quote can show both the fee and the deposit in gold");
        check(gold_script_text(pools_of_darkness, 23, 0x9C9F, "FIVE PLATINUM AND I'LL GUIDE YOU.",
                               original) == "25 GP AND I'LL GUIDE YOU.",
              "A fee written in words also uses gold");
        check(gold_script_text(curse_of_the_azure_bonds, 35, 0x8975, "12", original) == "60" &&
                  gold_script_text(curse_of_the_azure_bonds, 35, 0x8979, " PLATINUM.", original) ==
                      " GP.",
              "A script that prints its reward and unit separately displays their gold value");
        check(gold_script_text(pool_of_radiance, 0, 0xA532, "", srd_coin_rates)
                          .find("THE HOUSE LIMIT IS 10000 GP") != std::string::npos &&
                  takes_platinum_input(pool_of_radiance, 0, 0xA564) &&
                  takes_platinum_input(secret_of_the_silver_blades, 16, 0x8E88) &&
                  takes_platinum_input(treasures_of_the_savage_frontier, 21, 0x9CBB) &&
                  !takes_platinum_input(pool_of_radiance, 20, 0xA564),
              "Only identified wager, trade and offering prompts translate numeric input");
        check(gold_script_text(pool_of_radiance, 0, 0xA967, "THE SHOP SELLS SILVER ITEMS.",
                               original) == "THE SHOP SELLS SILVER ITEMS.",
              "Silver equipment keeps its descriptive name");
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
