#include "installed_games.h"
#include "opengold/campaign_save.h"
#include "opengold/campaign_session.h"
#include "opengold/character_creator.h"
#include "opengold/dice.h"
#include "opengold/ecl_address.h"
#include "opengold/original.h"
#include "opengold/original_content.h"
#include "original_creation_support.h"
#include "repository_data.h"
#include "test_support.h"

#include <iostream>

namespace
{
using namespace opengold;
using test::check;

std::shared_ptr<const por::EclProgram> service_script(GoldBoxGame game, bool temple)
{
    const auto memory = por::ecl_memory(game);
    const auto target = memory.origin + 21;
    const auto flag =
        por::game_address(temple ? por::ecl_temple_service : por::ecl_shop_service, game).location;
    std::vector<std::uint8_t> bytes(memory.record_header_size, 0);
    for (int n = 0; n < 5; ++n)
        bytes.insert(bytes.end(), {1, 1, static_cast<std::uint8_t>(target),
                                   static_cast<std::uint8_t>(target >> 8)});
    // SAVE 1 into the native service flag, COMBAT without monsters, END.
    bytes.insert(bytes.end(), {0, 9, 0, 1, 1, static_cast<std::uint8_t>(flag),
                               static_cast<std::uint8_t>(flag >> 8), 36, 0});
    return std::make_shared<por::EclProgram>(
        por::EclProgram::decode(bytes, "shop or temple", game));
}

void settle(por::RolfTourSession &site)
{
    for (unsigned n = 0; n < 100 && site.snapshot().phase == por::TourPhase::running; ++n)
        site.advance(.5);
}

void choose(por::RolfTourSession &site, std::string label)
{
    const auto &choices = site.snapshot().choices;
    const auto item = std::ranges::find(choices, label);
    check(item != choices.end(), "The menu offers " + label + ": " + site.snapshot().dialogue);
    check(site.choose(site.snapshot().continue_ticket,
                      static_cast<std::size_t>(item - choices.begin())),
          "The party chooses " + label);
}

void appraisal(GoldBoxGame game)
{
    const auto folder = test::installed_game_folder(game);
    if (folder.empty())
        return;
    auto world = load_campaign(folder, game, {&repository_encounters()});
    const std::shared_ptr<const rules::CharacterRules> creation =
        original::character_rules(original::default_aging, game);
    auto party = std::make_shared<CampaignParty>(
        original::rules_module(load_original_content(folder, game)), creation);
    CharacterCreator creator(creation, 25);
    creator.select(rules::CreationField::race, krynn_game(game) ? "krynn_human" : "human");
    creator.select(rules::CreationField::character_class, "fighter");
    creator.name("Appraiser");
    test::walk_original_creation(creator);
    const auto buyer = party->add_pc(creator.create_character());
    const auto original = party->checkpoint();
    const bool early = game == GoldBoxGame::pool_of_radiance ||
                       game == GoldBoxGame::curse_of_the_azure_bonds ||
                       game == GoldBoxGame::gateway_to_the_savage_frontier;
    const auto resources = std::make_shared<por::PhlanResources>(*world.resources());
    resources->opening_script.reset();
    for (const bool temple : {false, true})
    {
        party->restore(original);
        party->set_wealth({0, 0, 0, 0, 0, 1, 1});
        por::RolfTourSession site({}, service_script(game, temple), {},
                                  por::ecl_memory(game).origin + 20, {}, resources);
        site.campaign_party(party);
        settle(site);
        check(site.explore(por::ExplorationCommand::look), "The native service event starts");
        settle(site);
        if (temple)
        {
            const auto &choices = site.snapshot().choices;
            const bool offers =
                std::ranges::find(choices, "Appraise gems and jewelry") != choices.end();
            check(offers == !vga_engine(game),
                  std::string(game_title(game)) +
                      " temple availability: " + site.snapshot().dialogue);
            if (!offers)
                continue;
            choose(site, "Appraise gems and jewelry");
        }
        else
        {
            check(site.snapshot().phase == por::TourPhase::shopping && site.appraises() &&
                      site.appraise_at_shop(site.snapshot().continue_ticket),
                  std::string(game_title(game)) +
                      " opens the appraisal counter: " + site.snapshot().dialogue);
            choose(site, "Back");
            check(party->state().wealth[5] == 1 && party->state().wealth[6] == 1 &&
                      site.appraise_at_shop(site.snapshot().continue_ticket),
                  "Backing out leaves the purse intact");
        }
        auto random = party->state().random_state;
        const int roll = roll_die(random, 100);
        const unsigned value = (roll <= 25   ? 10
                                : roll <= 50 ? 50
                                : roll <= 70 ? 100
                                : roll <= 90 ? 500
                                : roll <= 99 ? 1000
                                             : 5000) /
                               (early ? 1 : 2);
        const unsigned payout =
            early || game == GoldBoxGame::secret_of_the_silver_blades ? value / 5 : value;
        choose(site, "Appraise a gem");
        choose(site, "Sell for " + std::to_string(payout) + (krynn_game(game) ? " steel" : " pp"));
        check(party->state().wealth[4] == payout && party->state().wealth[5] == 0,
              "The native sale amount is paid");
        choose(site, "Appraise a piece of jewelry");
        const auto statement = site.snapshot().dialogue;
        const auto at = statement.find("valued at ");
        check(at != std::string::npos, "The appraiser quotes a value");
        const auto jewel = std::stoul(statement.substr(at + 10));
        const unsigned tier = roll_die(random, 100);
        const std::array<std::array<unsigned, 3>, 7> jewelry{{{10, 100, 900},
                                                              {20, 200, 1000},
                                                              {40, 300, 1500},
                                                              {50, 500, 2500},
                                                              {70, 1000, 5000},
                                                              {90, 2000, 6000},
                                                              {100, 2000, 10000}}};
        const auto &band = *std::ranges::find_if(jewelry,
                                                 [&](const auto &row)
                                                 {
                                                     return tier <= row[0];
                                                 });
        const unsigned scale = early ? 1 : 2;
        check(jewel == band[1] / scale + roll_die(random, band[2] / scale) - 1,
              "The native jewelry table and random range determine the quote");

        choose(site, "Keep");
        const auto &member = party->member(buyer);
        const auto kept = member.character.inventory().items().back();
        const auto &record = member.item_sources.at(kept.id).stored;
        check(kept.name.find("Jewelry") != std::string::npos && record.type == (early ? 70 : 47) &&
                  record.name_components[2] == (early ? 214 : 123) && record.weight == 1 &&
                  record.value == jewel * (game == GoldBoxGame::dark_queen_of_krynn ? 2 : 1),
              std::string(game_title(game)) + " keeps the appraised native jewelry: " + kept.name);
        check(party->state().wealth[6] == 0 &&
                  site.snapshot().choices == std::vector<std::string>{"Back"},
              "After the last item only Back remains");
        const auto data = encode_campaign(*party, nullptr, "appraisal", game);
        party->restore(
            decode_campaign(data, *creation, party->rule_module(), "appraisal", nullptr).party);
        check(party->member(buyer).character.inventory().items().back() == kept &&
                  party->member(buyer).item_sources.at(kept.id).stored.value ==
                      jewel * (game == GoldBoxGame::dark_queen_of_krynn ? 2 : 1),
              "The appraised item's identity and value survive reloading");
        if (!temple)
        {
            choose(site, "Back");
            const auto gemstone = party->member(buyer).item_sources.at(kept.id);
            const auto after_jewel = party->checkpoint();
            auto ballast = gemstone;
            const auto capacity = party->carrying_capacity(buyer) * 100;
            ballast.stored.weight =
                static_cast<std::uint16_t>((capacity - party->carried_weight(buyer)) / 10);
            ballast.stored.write_item_fields();
            party->take_item(buyer, ballast);
            check(capacity - party->carried_weight(buyer) < 10,
                  "No capacity remains for another coin of weight: capacity=" +
                      std::to_string(capacity) +
                      " weight=" + std::to_string(party->carried_weight(buyer)) +
                      " ballast=" + std::to_string(ballast.stored.weight));
            party->add_coins(Coin::gems, 1);
            check(site.appraise_at_shop(site.snapshot().continue_ticket),
                  "The laden party asks for an appraisal");
            choose(site, "Appraise a gem");
            check(site.snapshot().choices.size() == 1 &&
                      site.snapshot().choices.front().starts_with("Sell for "),
                  "A laden member can only sell");
            choose(site, site.snapshot().choices.front());
            choose(site, "Back");
            party->restore(after_jewel);
            while (party->member(buyer).character.inventory().items().size() < 16)
                party->take_item(buyer, gemstone);
            party->add_coins(Coin::gems, 1);
            check(site.appraise_at_shop(site.snapshot().continue_ticket),
                  "Reopen the shop's appraisal");
            choose(site, "Appraise a gem");
            check(site.snapshot().choices.size() == 1 &&
                      site.snapshot().choices.front().starts_with("Sell for "),
                  "A full pack can only sell");
            choose(site, site.snapshot().choices.front());
            choose(site, "Back");
        }
    }
    std::cout << game_title(game) << " appraisal passed.\n";
}
} // namespace

int main()
{
    try
    {
        for (const auto game : gold_box_games)
            if (!is_buck_rogers(game) && game != GoldBoxGame::unlimited_adventures)
                appraisal(game);
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
