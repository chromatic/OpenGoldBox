#ifndef OPENGOLD_TOOLS_FIGHT_CONTEXT_H
#define OPENGOLD_TOOLS_FIGHT_CONTEXT_H

// What the tools that play whole fights share (campaign_sim.cpp and
// encounter_balance.cpp): what a fight reads, a creature as the game stages it
// and the automated play of both sides.

#include "../tests/png_size_only.h"
#include "opengold/combat_demo.h"
#include "opengold/creature_art.h"
#include "opengold/creature_catalog.h"
#include "opengold/ecl_party_host.h"
#include "opengold/monster_bundle.h"
#include "opengold/srd5.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace opengold::tools
{
// Built once in main: the content pack's text, and the game's creature records
// and export, so the fights stage what the game's do.
struct ToolContext
{
    std::string rules_content;
    por::CreatureCatalog creatures;
    por::MonsterBundle monsters;

    // Each fight's demo owns a module parsed from the text.
    [[nodiscard]] std::unique_ptr<rules::RulesModule> module() const
    {
        return srd5::parse_content(rules_content);
    }
};

[[nodiscard]] inline std::filesystem::path srd_content_pack()
{
    return std::filesystem::path(OPENGOLD_SOURCE_DIR) / "data/rules/srd-5.2.1/combat.rules";
}

[[nodiscard]] inline ToolContext tool_context(const std::filesystem::path &game_directory,
                                              const std::filesystem::path &content_pack)
{
    std::ifstream in(content_pack, std::ios::binary);
    return {std::string{std::istreambuf_iterator<char>(in), {}},
            por::CreatureCatalog::load(game_directory),
            por::load_monster_bundle(std::filesystem::path(OPENGOLD_SOURCE_DIR) / "data/monsters",
                                     {}, test::png_size_only)};
}

// A Pool of Radiance creature, by its MON file's number and its record there.
[[nodiscard]] inline rules::Participant game_fighter(const ToolContext &context, rules::EntityId id,
                                                     std::string definition, unsigned bank,
                                                     unsigned record)
{
    const auto original = context.creatures.find(
        {static_cast<std::uint8_t>(bank), static_cast<std::uint8_t>(record)});
    if (!original)
    {
        throw std::runtime_error("Missing original creature " + std::to_string(record));
    }
    auto name = definition + " " + std::to_string(id);
    return por::staged_fighter(id, std::move(definition), std::move(name), rules::Side::opposition,
                               original->get(), context.monsters.creature(bank, record),
                               default_difficulty, GoldBoxGame::pool_of_radiance);
}

// Plays the fight with the demo policy on both sides until it is decided;
// `chosen` sees each command before it is submitted.
template <typename Chosen> void play_fight(CombatDemo &combat, const Chosen &chosen)
{
    // One snapshot a command: the outcome and the AI's choice both read it.
    for (unsigned commands = 0; commands < 20000; ++commands)
    {
        const auto state = combat.combat().snapshot();
        if (state.outcome != rules::Outcome::ongoing)
        {
            return;
        }
        const auto command =
            choose_demo_command(state, combat.combat().legal_commands(), Searching::party);
        chosen(command);
        if (!combat.submit(command))
        {
            throw std::runtime_error("Combat refused the demo command");
        }
    }
}

inline void play_fight(CombatDemo &combat)
{
    play_fight(combat,
               [](const rules::Command &)
               {
               });
}
} // namespace opengold::tools
#endif
