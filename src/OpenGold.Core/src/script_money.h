#ifndef OPENGOLD_SCRIPT_MONEY_H
#define OPENGOLD_SCRIPT_MONEY_H

#include "opengold/coin_purse.h"
#include "opengold/gold_box_game.h"
#include <cstdint>
#include <string>

namespace opengold::por
{
[[nodiscard]] std::string gold_script_text(GoldBoxGame game, unsigned script,
                                           std::uint32_t instruction, std::string text,
                                           const CoinRates &rates);
[[nodiscard]] bool takes_platinum_input(GoldBoxGame game, unsigned script,
                                        std::uint32_t instruction);
[[nodiscard]] std::uint64_t platinum_in_purse_units(GoldBoxGame game, const CoinRates &rates);
} // namespace opengold::por
#endif
