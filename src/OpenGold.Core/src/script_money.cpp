#include "script_money.h"
#include <charconv>
#include <regex>
#include <string_view>

namespace opengold::por
{
namespace
{
std::string_view unit_label(const CoinRates &rates)
{
    return rates.price_coin == static_cast<std::size_t>(Coin::platinum) ? " STEEL" : " GP";
}

bool prints_platinum_number(GoldBoxGame game, unsigned script, std::uint32_t address)
{
    using enum GoldBoxGame;
    return (game == pool_of_radiance && script == 0 && address == 0xA524) ||
           (game == curse_of_the_azure_bonds && script == 35 && address == 0x8975) ||
           (game == secret_of_the_silver_blades && script == 16 && address == 0x8E61) ||
           (game == treasures_of_the_savage_frontier &&
            ((script == 21 && address == 0x8E93) || (script == 31 && address == 0x8D62)));
}

std::uint64_t count_from(std::string_view token)
{
    if (token == "ONE")
    {
        return 1;
    }
    if (token == "FIVE")
    {
        return 5;
    }
    std::uint64_t count{};
    (void)std::from_chars(token.data(), token.data() + token.size(), count);
    return count;
}
} // namespace

std::uint64_t platinum_in_purse_units(GoldBoxGame game, const CoinRates &rates)
{
    // Krynn's records keep platinum in the fourth cell and steel in the fifth.
    const auto platinum = static_cast<std::size_t>(krynn_game(game) ? Coin::gold : Coin::platinum);
    return rates.worth[platinum] / rates.worth[rates.price_coin];
}

bool takes_platinum_input(GoldBoxGame game, unsigned script, std::uint32_t instruction)
{
    using enum GoldBoxGame;
    return (game == pool_of_radiance && script == 0 && instruction == 0xA564) ||
           (game == secret_of_the_silver_blades && script == 16 && instruction == 0x8E88) ||
           (game == treasures_of_the_savage_frontier && script == 21 && instruction == 0x9CBB);
}

std::string gold_script_text(GoldBoxGame game, unsigned script, std::uint32_t instruction,
                             std::string text, const CoinRates &rates)
{
    const auto unit = unit_label(rates);
    const auto exchange = platinum_in_purse_units(game, rates);
    using enum GoldBoxGame;
    if (prints_platinum_number(game, script, instruction))
    {
        return std::to_string(count_from(text) * exchange);
    }
    if (game == pool_of_radiance && script == 0)
    {
        if (instruction == 0xA528)
        {
            return std::string(unit) + ".";
        }
        if (instruction == 0xA532)
        {
            return "HOW MUCH GOLD WILL YOU WAGER? ENTER A MULTIPLE OF " + std::to_string(exchange) +
                   " GP. THE HOUSE LIMIT IS " + std::to_string(exchange * 1000) + " GP.";
        }
    }
    if (game == secret_of_the_silver_blades && script == 16)
    {
        if (instruction == 0x8CFE)
        {
            return "WE CAN STORE YOUR ITEMS OR TRADE GOLD FOR GEMS.";
        }
        if (instruction == 0x8E65)
        {
            return " GP. HOW MUCH WILL YOU TRADE? ENTER A MULTIPLE OF " + std::to_string(exchange) +
                   " GP.";
        }
    }
    if (game == treasures_of_the_savage_frontier && script == 21 && instruction == 0x9CA7)
    {
        return "%DHOW MUCH GOLD? ENTER A MULTIPLE OF " + std::to_string(exchange) + " GP.%A";
    }
    if (text.find("PLATINUM") != std::string::npos)
    {
        // These scripted fees are written in words or digits, while the VM
        // still checks and takes the same native denomination.
        static const std::regex fee(
            R"(\b([0-9]+|ONE|FIVE) (?:LITTLE )?(?:PIECES? OF )?PLATINUM(?: (?:PIECES?|COINS?))?\b)");
        std::string converted;
        std::size_t copied{};
        for (auto it = std::sregex_iterator(text.begin(), text.end(), fee);
             it != std::sregex_iterator{}; ++it)
        {
            const auto pos = static_cast<std::size_t>(it->position());
            converted.append(text, copied, pos - copied);
            converted += std::to_string(count_from((*it)[1].str()) * exchange);
            converted += unit;
            copied = pos + static_cast<std::size_t>(it->length());
        }
        converted.append(text, copied, text.size() - copied);
        static const std::regex suffix(R"(\b(?:PIECES? OF )?PLATINUM(?: (?:PIECES?|COINS?))?\b)");
        if (converted.starts_with(" ") || converted.find("ENOUGH PLATINUM") != std::string::npos)
        {
            return std::regex_replace(converted, suffix, std::string(unit.substr(1)));
        }
        return converted;
    }
    if (text.find("COPPER PIECE") != std::string::npos ||
        text.find("SILVER PIECE") != std::string::npos ||
        text.find("ELECTRUM PIECE") != std::string::npos)
    {
        static const std::regex money(R"(\b(?:COPPER|SILVER|ELECTRUM) PIECES\b)");
        return std::regex_replace(text, money, "COINS");
    }
    return text;
}
} // namespace opengold::por
