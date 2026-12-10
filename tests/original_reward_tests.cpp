#include "../src/OpenGold.Core/src/dark_queen_campaign.h"
#include "installed_games.h"
#include "opengold/campaign_save.h"
#include "opengold/campaign_session.h"
#include "opengold/creature_art.h"
#include "opengold/character_creator.h"
#include "opengold/original.h"
#include "opengold/original_combat.h"
#include "opengold/original_content.h"
#include "original_creation_support.h"
#include "repository_data.h"
#include "test_support.h"
#include "tour_access.h"

#include <array>
#include <iostream>

namespace
{
using namespace opengold;
using test::check;

// Five native entry jumps to the same event. The isolated opening starts at
// the END immediately before the event, just as in the Pool reward fixtures.
std::shared_ptr<const por::EclProgram>
reward_script(GoldBoxGame game, std::optional<unsigned> monster, unsigned icon, bool jewelry)
{
    const auto memory = por::ecl_memory(game);
    const auto target = memory.origin + 21;
    std::vector<std::uint8_t> bytes(memory.record_header_size, 0);
    for (int n = 0; n < 5; ++n)
    {
        bytes.insert(bytes.end(), {1, 1, static_cast<std::uint8_t>(target),
                                   static_cast<std::uint8_t>(target >> 8)});
    }
    bytes.push_back(0);
    if (monster)
    {
        bytes.insert(bytes.end(), {11, 0, static_cast<std::uint8_t>(*monster), 0, 1, 0,
                                   static_cast<std::uint8_t>(icon)});
    }
    if (jewelry)
    {
        bytes.push_back(39);
        if (later_ecl_commands(game))
        {
            bytes.insert(bytes.end(), {0, 0, 0, 0, 0, 1, 0, 0});
        }
        else
        {
            bytes.insert(bytes.end(), {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 255});
        }
    }
    bytes.insert(bytes.end(), {36, 0});
    return std::make_shared<por::EclProgram>(
        por::EclProgram::decode(bytes, "postcombat fixture", game));
}

enum class Status
{
    standing,
    dead,
    down,
    stoned,
    animated,
    fled
};

void recipients_and_coins(GoldBoxGame game, const std::shared_ptr<CampaignParty> &party,
                          const PartyState &initial, const por::RolfTourSession &world)
{
    auto site = world.detached_copy();
    site.campaign_party(party);
    for (auto condition : {Status::standing, Status::dead, Status::down, Status::stoned,
                           Status::animated, Status::fled})
    {
        auto next = initial;
        auto &last = next.roster.back();
        rules::Snapshot victory;
        victory.outcome = rules::Outcome::victory;
        victory.combatants.push_back({.id = last.id, .fled = condition == Status::fled});
        switch (condition)
        {
        case Status::dead:
            last.vitals.dead = true;
            last.vitals.hit_points = 0;
            break;
        case Status::down:
            last.vitals.hit_points = 0;
            break;
        case Status::stoned:
            last.vitals.description = original::stoned_description;
            break;
        case Status::animated:
        {
            auto profile =
                original::Combatant::decode(
                    party->rule_module().character_profile(last.character.sheet(), {}).data)
                    .value();
            profile.effects.push_back({32, 0, 3, true});
            last.vitals.resources = profile.encode();
            break;
        }
        default:
            break;
        }
        party->restore(std::move(next));
        const auto reward = std::string("test:victory");
        test::TourAccess::battle_award(site, 301, reward, victory);
        test::TourAccess::battle_award(site, 301, reward, victory);
        for (std::size_t n = 0; n < initial.roster.size(); ++n)
        {
            const unsigned share = condition == Status::standing ? 100 : n == 2 ? 0 : 150;
            const auto &before = initial.roster[n];
            check(party->member(before.id).experience == before.experience + share,
                  std::string(game_title(game)) + " divides and pays once to the enabled members");
        }
        const auto bytes = encode_campaign(*party, nullptr, "reward", game);
        auto loaded = decode_campaign(bytes, *party->character_rules(), party->rule_module(),
                                      "reward", nullptr);
        party->restore(std::move(loaded.party));
        test::TourAccess::battle_award(site, 301, reward, victory);
        check(party->member(initial.roster[0].id).experience ==
                  initial.roster[0].experience + (condition == Status::standing ? 100 : 150),
              "A reloaded paid battle cannot pay twice");
    }
    party->restore(initial);
    auto all_down = initial;
    for (auto &member : all_down.roster)
        member.vitals.hit_points = 0;
    party->restore(std::move(all_down));
    rules::Snapshot victory;
    victory.outcome = rules::Outcome::victory;
    test::TourAccess::battle_award(site, 301, "test:no-survivors", victory);
    for (const auto &member : initial.roster)
        check(party->member(member.id).experience == member.experience,
              "With no eligible survivors the award has no divisor or recipient");
    party->restore(initial);
    por::PendingLoot wealth;
    const bool early = game == GoldBoxGame::pool_of_radiance ||
                       game == GoldBoxGame::curse_of_the_azure_bonds ||
                       game == GoldBoxGame::secret_of_the_silver_blades ||
                       game == GoldBoxGame::gateway_to_the_savage_frontier;
    const bool champions = game == GoldBoxGame::champions_of_krynn;
    for (std::size_t coin = 0; coin < 7; ++coin)
    {
        wealth.wealth = {};
        const std::array<unsigned, 7> counts{
            champions ? 100U : 200U, 20, champions ? 10U : 2U, 1, 10, 1, 1};
        wealth.wealth[coin] = counts[coin];
        const unsigned expected = coin < 4    ? (early || champions ? 1 : 0)
                                  : coin == 4 ? (early ? 50 : 20)
                                  : coin == 5 ? 250
                                              : 2200;
        check(test::TourAccess::loot_experience(site, wealth) == expected,
              std::string(game_title(game)) + " values denomination " + std::to_string(coin));
    }
    por::Equipment enchanted;
    enchanted.stored.magic_bonus = 1;
    wealth.items = {enchanted};
    wealth.wealth = {};
    check(test::TourAccess::loot_experience(site, wealth) == 400, "A +1 item is worth 400 XP");
    if (early || champions)
    {
        por::PendingLoot half;
        half.wealth[0] = champions ? 50 : 100;
        check(test::TourAccess::loot_experience(site, half, &half) == 1,
              "Monster and scripted coins reach a whole XP together");
    }
}

void play_rewards(GoldBoxGame game)
{
    const auto folder = test::installed_game_folder(game);
    if (folder.empty())
    {
        std::cout << game_title(game) << " is not installed.\n";
        return;
    }
    const auto world = load_campaign(folder, game, {&repository_encounters()});
    std::shared_ptr<const rules::CharacterRules> creation =
        original::character_rules(original::default_aging, game);
    const auto content = load_original_content(folder, game);
    auto party = std::make_shared<CampaignParty>(original::rules_module(content), creation);
    for (unsigned n = 0; n < 3; ++n)
    {
        CharacterCreator creator(creation, 25 + n);
        creator.select(rules::CreationField::race, krynn_game(game) ? "krynn_human" : "human");
        creator.select(rules::CreationField::character_class, "fighter");
        creator.name("Soldier " + std::to_string(n + 1));
        test::walk_original_creation(creator);
        const auto id = party->add_pc(creator.create_character());
        auto draft = party->member(id).character.creation_data();
        while (creation->ability_score(draft, rules::Ability::strength).value() > 15)
            draft = creation->modified(draft, rules::ModifyRow::strength, rules::ModifyStep::lower);
        party->modify(id, std::move(draft));
    }
    const auto initial = party->checkpoint();
    recipients_and_coins(game, party, initial, world);
    auto resources = world.resources();
    if (resources->encounter_creatures.empty())
    {
        const auto area =
            std::ranges::find_if(resources->districts,
                                 [](const auto &entry)
                                 {
                                     return !entry.second->encounter_creatures.empty();
                                 });
        check(area != resources->districts.end(),
              "An installed area contains native monster records");
        resources = area->second;
    }
    auto enemies = std::make_shared<por::PhlanResources>(*resources);
    enemies->opening_script.reset();
    enemies->monsters.reset();
    const auto found = std::ranges::find_if(enemies->encounter_creatures,
                                            [](const auto &entry)
                                            {
                                                return entry.first > 0 && entry.first < 255 &&
                                                       entry.second.stored.rolled_hit_points > 0;
                                            });
    check(found != enemies->encounter_creatures.end(),
          "The area has a monster for the postcombat test");
    unsigned icon = 0;
    while (
        icon < 255 &&
        !(enemies->dark_queen
              ? enemies->dark_queen->icons.icon(icon, {}).has_value()
              : por::creature_art(enemies->combat_archive, icon, nullptr, false, game).has_value()))
        ++icon;
    check(icon < 255, "The area has a native combat icon");
    auto &monster = found->second;
    monster.stored.base_xp_award = 31;
    monster.stored.xp_per_hit_point = 0;
    monster.stored.wealth = {};
    monster.equipment.clear();
    for (const auto &[with_monster, with_jewel, flight] :
         {std::tuple{true, true, false}, std::tuple{true, false, false},
          std::tuple{false, true, false}, std::tuple{true, true, true}})
    {
        auto start = initial;
        start.slots[2] = {};
        party->restore(std::move(start));
        const auto script =
            reward_script(game, with_monster ? std::optional<unsigned>(found->first) : std::nullopt,
                          icon, with_jewel);
        por::RolfTourSession site({}, script, {}, por::ecl_memory(game).origin + 20, {}, enemies);
        site.campaign_party(party);
        if (game == GoldBoxGame::dark_queen_of_krynn)
            test::TourAccess::dark_queen_combat_set(site, 1);
        const auto advance = [&]
        {
            for (int n = 0; n < 100 && site.snapshot().phase == por::TourPhase::running; ++n)
                site.advance(.5);
        };
        advance();
        check(site.explore(por::ExplorationCommand::look),
              std::string(game_title(game)) + " runs TREASURE and COMBAT");
        advance();
        if (with_monster)
        {
            if (site.monster_picture())
                check(site.start_encounter(), "Dismiss the monster close-up");
            check(site.pending_encounter().has_value(),
                  std::string(game_title(game)) + " starts the fight, phase " +
                      std::to_string(static_cast<int>(site.snapshot().phase)) + " " +
                      site.snapshot().dialogue + " " + site.snapshot().diagnostic);
            rules::Snapshot result;
            result.identity = party->identity();
            result.outcome = flight ? rules::Outcome::fled : rules::Outcome::victory;
            for (const auto id : party->state().slots)
            {
                if (!id)
                    continue;
                const auto &member = party->member(id);
                result.combatants.push_back({.id = id,
                                             .side = rules::Side::party,
                                             .hit_points = member.vitals.hit_points,
                                             .max_hit_points = member.character.sheet().hit_points,
                                             .persistent = member.vitals,
                                             .fled = flight});
            }
            result.combatants.push_back(
                {.id = 1000, .side = rules::Side::opposition, .hit_points = 0, .dead = true});
            check(site.resolve_combat(result),
                  std::string(game_title(game)) +
                      " accepts the encounter result: " + site.snapshot().diagnostic);
        }
        const unsigned share = flight ? 0 : ((with_monster ? 31 : 0) + (with_jewel ? 2200 : 0)) / 2;
        for (std::size_t n = 0; n < 2; ++n)
        {
            const auto &m = initial.roster[n];
            check(party->member(m.id).experience == m.experience + share,
                  std::string(game_title(game)) + " gives the native combined XP " +
                      std::to_string(share) + " for monster=" + std::to_string(with_monster) +
                      " jewelry=" + std::to_string(with_jewel) +
                      " flight=" + std::to_string(flight));
        }
        check(party->state().wealth[6] == initial.wealth[6] + (with_jewel && !flight ? 1 : 0),
              "Picking up the jewel and paying its experience are independent");
    }
    std::cout << game_title(game) << " battle settlement passed.\n";
}
} // namespace

int main()
{
    try
    {
        for (const auto game : gold_box_games)
            if (realms_game(game) || krynn_game(game))
                play_rewards(game);
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
