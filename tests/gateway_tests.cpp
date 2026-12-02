// Gateway to the Savage Frontier's campaign (docs/games/gateway.md): its
// opening plays on the real files when Gateway's folder is found
// (installed_games.h).
#include "opengold/campaign_party.h"
#include "opengold/campaign_session.h"
#include "opengold/character_creator.h"
#include "opengold/coin_purse.h"
#include "opengold/ecl.h"
#include "opengold/ecl_machine.h"
#include "opengold/game_census.h"
#include "opengold/original.h"
#include "opengold/original_content.h"
#include "opengold/pool_radiance.h"
#include "opengold/overland.h"
#include "opengold/por_sound.h"
#include "installed_games.h"
#include "test_support.h"
#include "tour_access.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace
{
using opengold::GoldBoxGame;
using opengold::por::ExplorationCommand;
using opengold::por::TourPhase;
using opengold::test::check;

constexpr auto gateway_game = GoldBoxGame::gateway_to_the_savage_frontier;

std::filesystem::path gateway_folder()
{
    return opengold::test::installed_game_folder(gateway_game);
}

// A script of Gateway whose five entries run body, which is followed by EXIT.
std::shared_ptr<const opengold::por::EclProgram> script(std::vector<std::uint8_t> body)
{
    const auto start =
        static_cast<std::uint16_t>(opengold::por::ecl_memory(gateway_game).origin + 5 * 4);
    std::vector<std::uint8_t> record{0, 0};
    for (int entry = 0; entry < 5; ++entry)
    {
        record.insert(record.end(), {0x01, 0x01, static_cast<std::uint8_t>(start & 0xff),
                                     static_cast<std::uint8_t>(start >> 8)});
    }
    record.insert(record.end(), body.begin(), body.end());
    record.push_back(0x00);
    return std::make_shared<const opengold::por::EclProgram>(
        opengold::por::EclProgram::decode(record, "prompt", gateway_game));
}

// CALL 880Ah waits for Enter; CALL 880Dh asks Yes or No, stores the answer
// (Yes 0, No 1) in 7F79h and compares it with 1 (Gateway's EclCall).
void the_engine_prompts_are_menus()
{
    using opengold::por::EclAddress;
    using opengold::por::EclMachine;
    using opengold::por::EclState;
    const EclAddress answer{0x7F79}, said_no{0x7F7A};
    // CALL 880Dh; IF =; SAVE 7 to 7F7Ah.
    const std::vector<std::uint8_t> ask{0x2D, 0x02, 0x0C, 0x08, 0x16, 0x09,
                                        0x00, 0x07, 0x01, 0x7A, 0x7F};
    for (const std::size_t choice : {0U, 1U})
    {
        EclMachine machine(script(ask));
        machine.bind_variable(answer, 9);
        machine.bind_variable(said_no, 0);
        check(machine.start(4), "The script starts");
        const auto asked = machine.run();
        check(asked.state == EclState::waiting && asked.request &&
                  asked.request->choices == std::vector<std::string>{"YES", "NO"},
              "880Dh asks Yes or No");
        check(machine.resume(asked.request->id, choice), "The player answers");
        check(machine.run().state == EclState::completed, "The script goes on to its end");
        check(machine.variable(answer) == choice, "The answer is stored in 7F79h");
        check(machine.variable(said_no) == (choice == 1 ? 7 : 0),
              "No compares equal with 1, Yes does not");
    }
    EclMachine machine(script({0x2D, 0x02, 0x09, 0x08}));
    check(machine.start(4), "The script starts");
    const auto waiting = machine.run();
    check(waiting.state == EclState::waiting && waiting.request &&
              waiting.request->choices.size() == 1,
          "880Ah waits for Enter");
    check(machine.resume(waiting.request->id, 0) && machine.run().state == EclState::completed,
          "Enter goes on");
}

// CALL 8810h is one of Gateway's engine routines, run by the host: it changes
// the current character's coins up into larger ones, at the original's ten
// copper a silver, ten silver an electrum, two electrum a gold and five gold
// a platinum (Money.ConvertMoney(3)). The purse is worth what it was.
void coins_change_up_into_larger_ones()
{
    check(opengold::por::ecl_engine_routines(gateway_game).contains(0x080F),
          "CALL 8810h (address 080Fh) is an engine routine the host runs");
    const opengold::CoinRates original{{1, 10, 100, 200, 1000}};
    const opengold::Purse purse{25, 13, 3, 11, 0, 4, 2};
    const auto changed = opengold::change_coins_up(purse, original);
    check(changed == opengold::Purse{5, 5, 0, 3, 2, 4, 2},
          "Copper to silver, silver to electrum, electrum to gold, gold to platinum");
    check(opengold::gold_value(changed, original) == opengold::gold_value(purse, original),
          "The purse is worth what it was");
}

// The overland's pre-step script reads its barrier cache immediately after
// a map refresh. A stale town barrier must not block the boat's first step.
void map_refreshes_update_the_movement_barrier()
{
    using namespace opengold::por;
    for (const unsigned routine : {0x2E10U, 0xC01AU, 0xC01EU})
    {
        GeoMap map;
        map.cells[0].walls[0] = 1;
        map.cells[0].doors[0] = 1;
        map.cells[15 * 16].walls[0] = 1;
        map.cells[15 * 16].doors[0] = 3;
        const std::vector<std::uint8_t> body{9,
                                             0,
                                             0,
                                             1,
                                             0xE6,
                                             0x4B, // SAVE 0 to the in-dungeon cell.
                                             0x2D,
                                             2,
                                             static_cast<std::uint8_t>(routine & 255),
                                             static_cast<std::uint8_t>(routine >> 8)};
        RolfTourSession session(std::move(map), script(body), {}, 0x8014, {},
                                std::make_shared<PhlanResources>());
        for (unsigned n = 0; n < 50 && session.snapshot().phase == TourPhase::running; ++n)
        {
            session.advance(1.0);
        }
        check(session.snapshot().phase == TourPhase::completed,
              "The map refresh completes without a player turn");
        const auto barrier =
            opengold::test::TourAccess::machine(session).variable(EclAddress{0x4CF6});
        check(barrier == (routine == 0xC01E ? 3 : 1),
              "The refreshed map's actual barrier is available before the next step");
    }
}

// A party of six fighters made under Gateway's rules, for the events that
// need one.
std::shared_ptr<opengold::CampaignParty> gateway_party(const std::filesystem::path &folder)
{
    const auto content = opengold::load_original_content(folder, gateway_game);
    const std::shared_ptr<const opengold::rules::CharacterRules> creation =
        opengold::original::character_rules(opengold::original::default_aging, gateway_game);
    auto party = std::make_shared<opengold::CampaignParty>(
        opengold::original::rules_module(content), creation);
    for (unsigned n = 0; n < 6; ++n)
    {
        opengold::CharacterCreator creator(creation, 90 + n);
        creator.select(opengold::rules::CreationField::race, "human");
        creator.select(opengold::rules::CreationField::character_class, "fighter");
        creator.name("fighter " + std::to_string(n + 1));
        for (const bool roll : {false, false, false, true, false, false})
        {
            if (roll)
            {
                creator.roll();
            }
            creator.next();
        }
        (void)party->add_pc(creator.create_character());
    }
    return party;
}

// The party of gateway_party past the opening, in the inn's room at Yartar,
// with `gold`, `gems` and `jewelry` in its purse before the scripts read it.
// Set up where it stays: the session is not moved once it plays.
struct GatewayFixture
{
    std::shared_ptr<opengold::CampaignParty> party;
    opengold::por::RolfTourSession session;
};

std::unique_ptr<GatewayFixture> gateway_fixture(const std::filesystem::path &folder,
                                                std::uint32_t gold = 0, std::uint32_t gems = 0,
                                                std::uint32_t jewelry = 0)
{
    auto party = gateway_party(folder);
    auto wealth = party->state().wealth;
    opengold::coins(wealth, opengold::Coin::gold) += gold;
    opengold::coins(wealth, opengold::Coin::gems) += gems;
    opengold::coins(wealth, opengold::Coin::jewelry) += jewelry;
    party->set_wealth(wealth);
    auto fixture = std::make_unique<GatewayFixture>(
        GatewayFixture{party, opengold::load_campaign(folder, gateway_game)});
    auto &session = fixture->session;
    session.campaign_party(party);
    for (int step = 0; step < 50 && session.snapshot().phase != TourPhase::completed; ++step)
    {
        const auto &opening = session.snapshot();
        if (opening.phase == TourPhase::awaiting_continue)
        {
            (void)session.choose(opening.continue_ticket, 0);
            continue;
        }
        session.advance(1.0);
    }
    check(session.can_leave(), "The Gateway fixture's opening ends");
    return fixture;
}

// Runs the script on, past its words and piles, until it asks, fights, shops
// or ends; what it told on the way.
std::string run_script_on(opengold::por::RolfTourSession &session)
{
    std::string told;
    for (int step = 0; step < 200; ++step)
    {
        const auto &snapshot = session.snapshot();
        if (snapshot.phase == TourPhase::running)
        {
            session.advance(1.0);
        }
        else if (snapshot.phase == TourPhase::awaiting_continue && snapshot.choices.size() == 1)
        {
            told += snapshot.dialogue + "\n";
            check(session.choose(snapshot.continue_ticket, 0), "The words go on");
        }
        else if (snapshot.phase == TourPhase::treasure)
        {
            check(session.leave_treasure(snapshot.continue_ticket), "The party leaves the pile");
        }
        else
        {
            break;
        }
    }
    return told + session.snapshot().dialogue;
}

// An item of Gateway's type 70 (a jug, necklace, gem or ore) named by one word.
opengold::por::Equipment type_70_item(std::uint8_t word, std::string name)
{
    opengold::por::Equipment item;
    item.stored.type = 70;
    item.stored.name_components = {0, 0, word};
    item.stored.weight = 1;
    item.decoded_name = std::move(name);
    return item;
}

// Whether the member carries an item named `name`.
bool carries(const opengold::CampaignParty &party, opengold::MemberId id, std::string_view name)
{
    const auto items = party.member(id).character.inventory().items();
    return std::ranges::any_of(items,
                               [name](const auto &item)
                               {
                                   return item.name == name;
                               });
}

// Gateway's FIND ITEM and DESTROY ITEMS name an item by its type and its three
// name words (eclvm.pas EclFindMatchingItem, EclTakeItem). Lhyssich asks for
// meteorite ore, type 70 like a kept gem (ECL3:6 0x889F): a gem is not the
// ore, and when the ore is brought DESTROY ITEMS takes the ore alone.
void find_item_asks_for_the_name_words()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; FIND ITEM is not tried.\n";
        return;
    }
    for (const bool ore : {false, true})
    {
        auto fixture = gateway_fixture(folder);
        auto &party = *fixture->party;
        const auto first = party.state().slots[0], second = party.state().slots[1];
        party.take_item(first, type_70_item(101, "Gem"));
        if (ore)
        {
            party.take_item(second, type_70_item(251, "Meteorite Ore"));
        }
        opengold::test::TourAccess::run_from(fixture->session, 6, 0x889F);
        const auto told = run_script_on(fixture->session);
        if (!ore)
        {
            check(told.find("IF YOU BROUGHT ME THE ORE OF A METEORITE") != std::string::npos,
                  "A gem is not the meteorite ore: " + told.substr(0, 120));
            check(carries(party, first, "Gem"), "Asking takes nothing");
            continue;
        }
        check(told.find("YOU DID IT AFTER ALL") != std::string::npos,
              "The ore is found: " + told.substr(0, 120));
        check(!carries(party, second, "Meteorite Ore") && carries(party, first, "Gem"),
              "DESTROY ITEMS takes the ore and leaves the gem");
    }
}

// Gateway's plain items are named by its own words, as its charhlp.pas
// PrintItemString names every item: Yartar's weapon shop list (ITEM2 5) has
// the staff sling, Gateway's type 101, which Pool of Radiance never named.
// TREASURE puts each item at the head of the list (eclvm.pas EclTreasure), so
// a shop shows its list last item first: Tuern's weapon shop (ECL4:10 0x8820,
// ITEM4 5) shows the battle axe first and the staff sling last. Lars Noneck
// asks twice the value (price level 32, cell 7F6Dh), and an item worth
// nothing, the sling, is worth 1 gp first (shop.pas).
void shops_name_order_and_price_their_items()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; its shops are not visited.\n";
        return;
    }
    auto fixture = gateway_fixture(folder, 10000);
    auto &session = fixture->session;
    std::string shown;
    bool staff_sling = false;
    for (const auto &item : opengold::test::TourAccess::item_list(session, 1, 5))
    {
        shown += item.label() + "; ";
        check(!item.label().starts_with("Item type"),
              "A plain item is named by Gateway's words: " + shown);
        staff_sling = staff_sling || item.label() == "Staff Sling";
    }
    check(staff_sling, "Yartar's weapon list sells the staff sling: " + shown);
    opengold::test::TourAccess::run_from(session, 10, 0x8820);
    (void)run_script_on(session);
    check(session.snapshot().phase == TourPhase::shopping && !session.shop_stock().empty(),
          "Lars Noneck's shop opens: " + session.snapshot().diagnostic);
    const auto &stock = session.shop_stock();
    check(stock.front().label() == "Battle Axe" && stock.back().label() == "Staff Sling",
          "The shop shows its list last item first: " + stock.front().label() + " ... " +
              stock.back().label());
    check(session.script_variable(opengold::por::EclAddress{0x7F6D}) == 32,
          "Lars Noneck's price level is 32");
    bool sling = false;
    for (std::size_t at = 0; at < stock.size(); ++at)
    {
        const std::uint32_t value = std::max<std::uint32_t>(stock[at].stored.value, 1);
        check(session.shop_price(at) == value * 2,
              "Level 32 asks twice the value: " + stock[at].label() + " " +
                  std::to_string(session.shop_price(at)));
        if (stock[at].label() == "Sling")
        {
            sling = true;
            check(session.shop_price(at) == 2, "A sling worth nothing asks 2 gp");
        }
    }
    check(sling, "The shop sells a sling");
}

// Gateway's monsters never leave their boulders or the manticore's tail
// spines after a fight (postcbt.pas DetermineLootExp skips types 87 to 89 and
// 98).
void boulders_are_not_loot()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; its loot is not checked.\n";
        return;
    }
    const auto session = opengold::load_campaign(folder, gateway_game);
    const std::vector<std::uint8_t> thrown{87, 88, 89, 98};
    const auto loot = opengold::test::TourAccess::loot_of_creatures_carrying(session, thrown);
    check(!loot.empty(), "Some of Gateway's monsters carry boulders or spines");
    for (const auto &left : loot)
    {
        for (const auto &item : left.items)
        {
            check(std::ranges::find(thrown, item.stored.type) == thrown.end(),
                  "A fight leaves no boulder or spines: " + item.label());
        }
    }
}

// Gateway's shops and temples appraise the party's gems and jewelry
// (money.pas AppraiseMenu): each is valued when it is appraised, then sold
// for a fifth of its value in platinum or kept by the buyer as an item named
// by the word "Gem" or "Jewelry", worth its value.
void shops_appraise_gems_and_jewelry()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; appraisal is not tried.\n";
        return;
    }
    auto fixture = gateway_fixture(folder, 10000, 2, 1);
    auto &session = fixture->session;
    auto &party = *fixture->party;
    opengold::test::TourAccess::run_from(session, 10, 0x8820);
    (void)run_script_on(session);
    check(session.snapshot().phase == TourPhase::shopping, "Lars Noneck's shop opens");
    check(session.appraises() && session.appraise_at_shop(session.snapshot().continue_ticket),
          "The shop appraises");
    const auto choose = [&session](const std::string &label)
    {
        const auto &snapshot = session.snapshot();
        const auto at = std::ranges::find(snapshot.choices, label);
        check(at != snapshot.choices.end(), "The menu offers " + label + ": " + snapshot.dialogue);
        check(session.choose(snapshot.continue_ticket,
                             static_cast<std::size_t>(at - snapshot.choices.begin())),
              "The party chooses " + label);
    };
    check(session.snapshot().dialogue.find("2 gems") != std::string::npos &&
              session.snapshot().dialogue.find("1 piece of jewelry") != std::string::npos,
          "The menu counts the gems and jewelry: " + session.snapshot().dialogue);
    choose("Appraise a gem");
    const std::string valued = session.snapshot().dialogue;
    const std::string_view lead = "The gem is valued at ";
    const auto at = valued.find(lead);
    check(at != std::string::npos, "The gem is valued: " + valued);
    const auto value = static_cast<unsigned>(std::stoul(valued.substr(at + lead.size())));
    check(value == 10 || value == 50 || value == 100 || value == 500 || value == 1000 ||
              value == 5000,
          "A gem is worth one of the table's values: " + std::to_string(value));
    const auto platinum = opengold::coins(party.state().wealth, opengold::Coin::platinum);
    choose("Sell for " + std::to_string(value / 5) + " pp");
    check(opengold::coins(party.state().wealth, opengold::Coin::platinum) == platinum + value / 5 &&
              opengold::coins(party.state().wealth, opengold::Coin::gems) == 1,
          "The sale pays a fifth of the value in platinum");
    choose("Appraise a piece of jewelry");
    check(session.snapshot().dialogue.find("The jewelry is valued at ") != std::string::npos,
          "The jewelry is valued: " + session.snapshot().dialogue);
    choose("Keep");
    check(carries(party, party.selected(), "Jewelry") &&
              opengold::coins(party.state().wealth, opengold::Coin::jewelry) == 0,
          "The buyer keeps the jewelry as an item");
    choose("Back");
    check(session.snapshot().phase == TourPhase::shopping && !session.shop_stock().empty(),
          "Back returns to the shop");
}

// Gateway's temples appraise too (temple.pas, TempleMainMenu): the Temple of
// Tymora in Yartar (ECL2:1 0x8D21) offers Appraise beside its spells, and
// Back returns to the temple's menu.
void temples_appraise_gems()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; a temple's appraisal is not tried.\n";
        return;
    }
    auto fixture = gateway_fixture(folder, 0, 1);
    auto &session = fixture->session;
    auto &party = *fixture->party;
    opengold::test::TourAccess::run_from(session, 1, 0x8D21);
    (void)run_script_on(session);
    const auto choose = [&session](const std::string &label)
    {
        const auto &snapshot = session.snapshot();
        const auto at = std::ranges::find(snapshot.choices, label);
        check(at != snapshot.choices.end(), "The menu offers " + label + ": " + snapshot.dialogue);
        check(session.choose(snapshot.continue_ticket,
                             static_cast<std::size_t>(at - snapshot.choices.begin())),
              "The party chooses " + label);
    };
    choose("Appraise gems and jewelry");
    choose("Appraise a gem");
    const auto platinum = opengold::coins(party.state().wealth, opengold::Coin::platinum);
    const auto choices = session.snapshot().choices;
    check(!choices.empty() && choices.front().starts_with("Sell for "),
          "The gem may be sold: " + session.snapshot().dialogue);
    choose(choices.front());
    check(opengold::coins(party.state().wealth, opengold::Coin::gems) == 0 &&
              opengold::coins(party.state().wealth, opengold::Coin::platinum) > platinum,
          "The temple buys the gem");
    check(session.snapshot().dialogue.find("no gems or jewelry") != std::string::npos,
          "None are left: " + session.snapshot().dialogue);
    choose("Back");
    choose("Leave");
}

// Gateway's ending: script 28 of disk 6, which Ascore's last fight leads to,
// tells of the statuettes set in the altar and Vaalgamon's fall, then
// PROGRAM 8 (its WinGame) shows the closing words from the player's GAME.OVR,
// six screens ending "You have won.", as a win until the player goes on.
void the_ending_wins_the_game()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; its ending is not played.\n";
        return;
    }
    auto session = opengold::load_campaign(folder, gateway_game);
    const auto &story = opengold::test::TourAccess::closing_story(session);
    check(story.size() == 6 && story.front().starts_with("The Ring of Reversal is placed atop") &&
              story[2].find("The massed forces that surround you") != std::string::npos &&
              story.back().ends_with("when the party marches by!"),
          "GAME.OVR holds the six screens of the closing words, their (More) left out");
    session.campaign_party(gateway_party(folder));
    // The opening plays to the inn's room first.
    for (int step = 0; step < 50 && session.snapshot().phase != TourPhase::completed; ++step)
    {
        const auto &opening = session.snapshot();
        if (opening.phase == TourPhase::awaiting_continue)
        {
            (void)session.choose(opening.continue_ticket, 0);
            continue;
        }
        session.advance(1.0);
    }
    opengold::test::TourAccess::enter_script(session, 28, 28,
                                             {8, 8, opengold::por::MapDirection::north});
    bool won = false;
    for (int step = 0; step < 400 && !won; ++step)
    {
        const auto &snapshot = session.snapshot();
        if (snapshot.phase == TourPhase::running)
        {
            session.advance(1.0);
            continue;
        }
        if (snapshot.phase != TourPhase::awaiting_continue)
        {
            break;
        }
        won = snapshot.game_won;
        if (!won)
        {
            check(session.choose(snapshot.continue_ticket, 0), "The ending's words go on");
        }
    }
    const auto &snapshot = session.snapshot();
    check(won && snapshot.dialogue.starts_with(story.front()) &&
              snapshot.dialogue.ends_with("You have won."),
          "The ending shows the closing words and the win: " + snapshot.dialogue.substr(0, 80) +
              snapshot.diagnostic);
    check(session.choose(snapshot.continue_ticket, 0) && !session.snapshot().game_won,
          "The win is shown until the player goes on");
}

// The item words are in GAME.EXE: 255 slots of 21 bytes, as in the earlier
// games' START.EXE.
void the_item_words_are_in_the_game_program()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; its item words are not read.\n";
        return;
    }
    std::ifstream program(folder / "GAME.EXE", std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(program), {}};
    const auto words = opengold::por::decode_item_words(
        opengold::por::unpack_sound_executable(bytes), gateway_game);
    check(words && words->size() == 256 && (*words)[1] == "Battle Axe" && (*words)[2] == "Hand Axe",
          "GAME.EXE names the item words");
}

// Gateway's fights on the overland are on grass from its GAME.EXE's terrains
// (its BuildWildernessArena): on rough ground (class 10h) a river, here with
// a ford, then trees and scattered features, every die rolling its least.
void overland_fights_are_on_grass()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; its battlefield is not grown.\n";
        return;
    }
    std::ifstream program(folder / "GAME.EXE", std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(program), {}};
    const auto wilderness =
        opengold::por::gateway_wilderness(opengold::por::unpack_sound_executable(bytes));
    check(wilderness && wilderness->combat_tiles.size() == 66 &&
              wilderness->terrain_classes.size() == 32,
          "GAME.EXE holds 65 terrains and 32 grounds");
    const auto least = [](int count, int)
    {
        return count;
    };
    const auto field =
        opengold::por::gateway_wilderness_battlefield(wilderness->combat_tiles, 0x10, least);
    const auto &board = field.geometry;
    check(board.width == 50 && board.height == 25, "The field is 50 squares by 25");
    const auto tile = [&](int row, int column)
    {
        return field.tiles.at(static_cast<std::size_t>(row * board.width + column));
    };
    const auto terrain = [&](int row, int column)
    {
        return board.terrain.at(static_cast<std::size_t>(row * board.width + column));
    };
    using opengold::rules::Terrain;
    // The river starts at column 26 (34 less 5, back to a column 2 short of
    // a multiple of 7) and drifts a column a row.
    check(tile(0, 26) == 28 && terrain(0, 26) == Terrain::open, "The river can be waded");
    check(tile(0, 27) == 32 && tile(1, 27) == 28, "A ford crosses it, and it drifts east");
    // Its cbtacts.pas CombatMoveCreature charges each terrain's movement cost.
    const auto cost = [&](int row, int column)
    {
        return board.move_cost.at(static_cast<std::size_t>(row * board.width + column));
    };
    check(cost(0, 26) == 4 && cost(0, 27) == 1,
          "Wading the river costs 4 steps a square, the ford 1");
    check(tile(1, 0) == 10 && terrain(1, 0) == Terrain::obstacle, "A small tree stands in the way");
    check(tile(0, 0) == 16 && terrain(0, 0) == Terrain::open, "Features lie on the grass");
}

std::size_t colours(const opengold::Image &image)
{
    std::set<std::uint32_t> seen;
    for (std::size_t p = 0; p + 3 < image.rgba.size(); p += 4)
    {
        seen.insert(image.rgba[p] << 16 | image.rgba[p + 1] << 8 | image.rgba[p + 2]);
    }
    return seen.size();
}

// A new game runs script 1 of disk 2: over picture 5 the party's night of
// celebration in Yartar's tavern, each screen waiting for Enter (CALL 880Ah),
// then the morning's loss, in the inn's room at (1,10) facing north with the
// walls of Yartar's three large sets (LOAD PIECES 36, 31, 15).
void the_opening_reaches_yartar()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; its opening is not played.\n";
        return;
    }
    auto session = opengold::load_campaign(folder, gateway_game);
    const auto settle = [&session]
    {
        for (int step = 0; step < 50 && session.snapshot().phase == TourPhase::running; ++step)
        {
            session.advance(1.0);
        }
    };
    const auto diagnostics = [&session]
    {
        return session.snapshot().diagnostic +
               (session.script_diagnostics().empty() ? "" : session.script_diagnostics().front());
    };
    const auto press_enter = [&session, &settle]
    {
        const auto &snapshot = session.snapshot();
        check(snapshot.phase == TourPhase::awaiting_continue && snapshot.choices.size() == 1,
              "The screen waits for Enter");
        check(session.choose(snapshot.continue_ticket, 0), "Enter goes on");
        settle();
    };
    settle();
    check(session.snapshot().area_id == 1, "Yartar's first map is loaded: " + diagnostics());
    check(session.snapshot().dialogue.find("IT IS A NIGHT OF CELEBRATION!") != std::string::npos,
          "The celebration begins: " + diagnostics());
    check(session.picture().has_value() && session.picture()->width == 88 &&
              colours(*session.picture()) > 16,
          "Picture 5 shows the tavern in the VGA mode's colors");
    press_enter();
    check(session.snapshot().dialogue.find("TELLS EVERYONE IN THE TAVERN") != std::string::npos &&
              session.snapshot().dialogue.find("CELEBRATION") == std::string::npos,
          "Enter clears the text before the next: " + diagnostics());
    press_enter();
    check(session.snapshot().dialogue.find("YOU AWAKEN TO DESPAIR") != std::string::npos &&
              !session.picture().has_value(),
          "The morning shows the inn's room: " + diagnostics());
    press_enter();
    const auto &snapshot = session.snapshot();
    check(snapshot.phase == TourPhase::completed &&
              snapshot.dialogue.find("JOURNAL ENTRY #5") != std::string::npos,
          "The opening ends: " + diagnostics());
    check(snapshot.pose.x == 1 && snapshot.pose.y == 10 &&
              snapshot.pose.facing == opengold::por::MapDirection::north,
          "The party stands at (1,10) facing north");
    check(session.script_diagnostics().empty(), "The opening needs nothing unsupported");
    const auto view = session.observe_view();
    check(colours(view) > 8, "The 3D view shows the room's walls");
    check(session.explore(ExplorationCommand::turn_left), "The party turns");
    check(session.observe_view().rgba != view.rgba, "Turning shows another view");
}

// The overland: script 21 of disk 6 loads the map its cell 4C24h names
// (Yartar's is 22) and, with its in-dungeon cell clear, the symbol sets 18, 52
// and 53 alone, which draw the map from above with the party's arrow; a new
// script starts in a dungeon again, with its walls.
void the_overland_is_drawn_from_above()
{
    using opengold::por::EclAddress;
    using opengold::por::MapDirection;
    using opengold::test::TourAccess;
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; its overland is not drawn.\n";
        return;
    }
    auto session = opengold::load_campaign(folder, gateway_game);
    const auto play = [&session]
    {
        for (int step = 0; step < 200; ++step)
        {
            const auto &snapshot = session.snapshot();
            if (snapshot.phase == TourPhase::running)
            {
                session.advance(1.0);
            }
            else if (snapshot.phase == TourPhase::awaiting_continue)
            {
                check(session.choose(snapshot.continue_ticket, 0), "The screen goes on");
            }
            else
            {
                return;
            }
        }
    };
    const auto cell = [&session](std::uint16_t address)
    {
        return TourAccess::machine(session).variable(EclAddress{address});
    };
    constexpr std::uint16_t in_dungeon = 0x4BE6, overland_map = 0x4C24;
    play();
    TourAccess::set_variable(session, EclAddress{overland_map}, 22);
    TourAccess::enter(session, 22, {8, 8, MapDirection::north});
    play();
    check(session.snapshot().area_id == 22 && session.script_diagnostics().empty(),
          "The overland's script loads Yartar's overland map");
    check(cell(in_dungeon) == 0, "On the overland the party is out of a dungeon");
    const auto view = session.observe_view();
    check(view.width == 88 && view.height == 88 && colours(view) > 4,
          "The overland is drawn from above in the view's 88 pixels");
    check(session.explore(ExplorationCommand::turn_left) &&
              session.observe_view().rgba != view.rgba,
          "The party's arrow turns with it");
    TourAccess::enter(session, 1, {1, 10, MapDirection::north});
    play();
    check(session.snapshot().area_id == 1 && cell(in_dungeon) == 1,
          "Back in Yartar the party is in a dungeon again");
    check(colours(session.observe_view()) > 8, "Yartar's walls show again");
}

} // namespace

int main()
{
    try
    {
        the_engine_prompts_are_menus();
        coins_change_up_into_larger_ones();
        map_refreshes_update_the_movement_barrier();
        the_item_words_are_in_the_game_program();
        find_item_asks_for_the_name_words();
        shops_name_order_and_price_their_items();
        boulders_are_not_loot();
        shops_appraise_gems_and_jewelry();
        temples_appraise_gems();
        the_opening_reaches_yartar();
        overland_fights_are_on_grass();
        the_overland_is_drawn_from_above();
        the_ending_wins_the_game();
        std::cout << "Gateway passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
