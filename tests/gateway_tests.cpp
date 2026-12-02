// Gateway to the Savage Frontier's campaign (docs/games/gateway.md): its
// opening plays on the real files when Gateway's folder is found
// (installed_games.h).
#include "opengold/campaign_party.h"
#include "opengold/campaign_session.h"
#include "opengold/character_creator.h"
#include "opengold/coin_purse.h"
#include "opengold/combat_demo.h"
#include "opengold/ecl.h"
#include "opengold/ecl_machine.h"
#include "opengold/game_census.h"
#include "opengold/original.h"
#include "opengold/original_content.h"
#include "opengold/pool_radiance.h"
#include "opengold/overland.h"
#include "opengold/por_sound.h"
#include "installed_games.h"
#include "original_creation_support.h"
#include "test_support.h"
#include "tour_access.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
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

// A new game of Gateway with the party, its opening played to the inn's room.
opengold::por::RolfTourSession opened(const std::filesystem::path &folder,
                                      std::shared_ptr<opengold::CampaignParty> party)
{
    auto session = opengold::load_campaign(folder, gateway_game);
    session.campaign_party(std::move(party));
    for (int step = 0; step < 200 && !session.can_leave(); ++step)
    {
        const auto &snapshot = session.snapshot();
        if (snapshot.phase == TourPhase::running)
        {
            session.advance(1.0);
        }
        else if (snapshot.phase == TourPhase::awaiting_continue)
        {
            check(session.choose(snapshot.continue_ticket, 0), "The opening goes on");
        }
    }
    check(session.can_leave(), "The opening ends: " + session.snapshot().diagnostic);
    return session;
}

// The party walks into `map` on a square with no event, its entry played.
void enter_quietly(opengold::por::RolfTourSession &session, unsigned map)
{
    using opengold::test::TourAccess;
    const auto &geo = TourAccess::district_map(session, map);
    for (unsigned y = 0; y < geo.height; ++y)
    {
        for (unsigned x = 0; x < geo.width; ++x)
        {
            if (geo.at(x, y).event_number() != 0)
            {
                continue;
            }
            TourAccess::enter(session, map, {x, y, opengold::por::MapDirection::north});
            for (int step = 0; step < 100 && !session.can_leave(); ++step)
            {
                if (session.snapshot().phase == TourPhase::running)
                {
                    session.advance(1.0);
                }
                else
                {
                    check(session.choose(session.snapshot().continue_ticket, 0),
                          "The map's entry goes on");
                }
            }
            check(session.can_leave() && session.snapshot().area_id == map,
                  "The party stands on map " + std::to_string(map));
            return;
        }
    }
    throw std::runtime_error("No quiet square on map " + std::to_string(map));
}

// Plays the script on, Enter on every screen and every pile left, until it
// waits for something else (a fight, the end of the game) or ends. Returns
// all it told.
std::string play_on(opengold::por::RolfTourSession &session)
{
    std::string told;
    for (int step = 0; step < 400 && !session.can_leave(); ++step)
    {
        const auto &snapshot = session.snapshot();
        if (snapshot.phase == TourPhase::running)
        {
            session.advance(1.0);
        }
        else if (snapshot.phase == TourPhase::awaiting_continue)
        {
            told += snapshot.dialogue + "\n";
            check(session.choose(snapshot.continue_ticket, 0), "The script goes on");
        }
        else if (snapshot.phase == TourPhase::treasure)
        {
            check(session.leave_treasure(snapshot.continue_ticket), "The pile is left");
        }
        else
        {
            break;
        }
    }
    return told + session.snapshot().dialogue;
}

// A step takes a minute, ten in search mode (explore.pas, MovePartyForward3D),
// and ECL CLOCK passes its amount of its unit (GameTime.AdvanceTime): the
// small boat to the Kraken island 12 hours (ECL4:12 0x896C), the drift from
// the Kraken headquarters to Neverwinter two days (ECL4:13 0x8766).
void steps_and_clocks_take_the_original_time()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; its clock is not run.\n";
        return;
    }
    const auto party = gateway_party(folder);
    auto session = opened(folder, party);
    const auto minutes = [&party]
    {
        return party->state().time_minutes;
    };
    // Out of the inn's room in Yartar, the way it is open, and back.
    for (const bool searching : {false, true})
    {
        session.set_searching(searching);
        bool stepped = false;
        for (int turn = 0; turn < 4 && !stepped; ++turn)
        {
            const auto before = minutes();
            const auto from = session.snapshot().pose;
            stepped = session.explore(ExplorationCommand::forward) &&
                      (session.snapshot().pose.x != from.x || session.snapshot().pose.y != from.y);
            if (stepped)
            {
                check(minutes() - before == (searching ? 10U : 1U),
                      searching
                          ? "A step searching takes ten minutes"
                          : "A step takes a minute, not " + std::to_string(minutes() - before));
            }
            else
            {
                (void)play_on(session);
                check(session.explore(ExplorationCommand::turn_right), "The party turns");
            }
        }
        check(stepped, "The party steps on");
        (void)play_on(session);
        check(session.explore(ExplorationCommand::turn_around), "The party turns about");
    }
    session.set_searching(false);
    const std::vector<std::tuple<unsigned, std::uint32_t, std::uint64_t>> clocks{
        {12, 0x896C, 12 * 60}, {13, 0x8766, 2 * 24 * 60}};
    for (const auto &[script, address, passed] : clocks)
    {
        const auto boat_party = gateway_party(folder);
        auto boat = opened(folder, boat_party);
        const auto before = boat_party->state().time_minutes;
        opengold::test::TourAccess::run_from(boat, script, address);
        const auto elapsed = boat_party->state().time_minutes - before;
        check(boat.snapshot().phase == TourPhase::awaiting_continue && elapsed == passed,
              "ECL CLOCK passes " + std::to_string(passed) + " minutes, not " +
                  std::to_string(elapsed));
    }
}

// SPELL only finds who has a spell memorized (eclvm.pas, EclSpell): at
// Ascore's locked door the Knock a magic-user holds opens it and stays
// memorized (ECL6:20 0x8549); with nobody holding it the script says so.
void spell_finds_knock_without_casting_it()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; Ascore's door is not tried.\n";
        return;
    }
    const auto content = opengold::load_original_content(folder, gateway_game);
    const std::shared_ptr<const opengold::rules::CharacterRules> creation =
        opengold::original::character_rules(opengold::original::default_aging, gateway_game);
    auto party = std::make_shared<opengold::CampaignParty>(
        opengold::original::rules_module(content), creation);
    opengold::CharacterCreator creator(creation, 77);
    creator.select(opengold::rules::CreationField::race, "human");
    creator.select(opengold::rules::CreationField::character_class, "magic_user");
    creator.name("Opener");
    opengold::test::walk_original_creation(creator);
    const auto mage = party->add_pc(creator.create_character());
    opengold::test::modify_to_the_highest(*party, mage);
    // Trained to the third level, it learns Knock.
    party->award_experience(5'000, "test:knock", mage);
    party->set_wealth({0, 0, 0, 0, 10'000, 0, 0});
    party->train_at_hall_level(mage, 0xFFU, {"magic_user:knock"});
    check(party->member(mage).character.sheet().original->class_levels[5] == 3,
          "The mage reaches the third level");
    check(party->rest(opengold::RestKind::long_rest).has_value(), "The mage rests");
    party->choose_spells(mage, {{}, std::vector<std::string>{"magic_user:knock"}});
    const auto knocks = [&party, mage]
    {
        return std::ranges::count(party->memorized_spells(mage), "magic_user:knock");
    };
    check(knocks() == 1, "Knock is memorized");
    // The party faces south at the door (event 8), picks KNOCK, and the
    // script asks who holds the spell.
    const auto try_knock = [&folder](std::shared_ptr<opengold::CampaignParty> knockers)
    {
        using opengold::test::TourAccess;
        auto session = opened(folder, std::move(knockers));
        constexpr unsigned ascore_tower = 20;
        constexpr unsigned locked_door_event = 8;
        const auto &tower = TourAccess::district_map(session, ascore_tower);
        std::optional<opengold::por::PartyPose> door;
        for (unsigned y = 0; y < tower.height && !door; ++y)
        {
            for (unsigned x = 0; x < tower.width && !door; ++x)
            {
                if ((tower.at(x, y).event_raw & 0x7F) == locked_door_event)
                {
                    door = opengold::por::PartyPose{x, y, opengold::por::MapDirection::south};
                }
            }
        }
        check(door.has_value(), "Ascore's tower has its locked door");
        TourAccess::enter(session, ascore_tower, *door);
        (void)play_on(session);
        constexpr std::uint32_t door_event = 0x8161;
        TourAccess::run_from(session, ascore_tower, door_event);
        for (int step = 0; step < 50 && session.snapshot().phase == TourPhase::running; ++step)
        {
            session.advance(1.0);
        }
        const auto &menu = session.snapshot();
        const auto knock = std::ranges::find(menu.choices, "KNOCK");
        check(menu.phase == TourPhase::awaiting_continue && knock != menu.choices.end(),
              "The door offers BASH, PICK and KNOCK: " + menu.dialogue + menu.diagnostic);
        check(session.choose(menu.continue_ticket,
                             static_cast<std::size_t>(knock - menu.choices.begin())),
              "The party tries Knock");
        return play_on(session);
    };
    const auto told = try_knock(party);
    check(told.find("NO ONE IN YOUR PARTY") == std::string::npos,
          "The mage could cast Knock: " + told);
    check(knocks() == 1, "Asking does not spend the spell");
    check(
        try_knock(gateway_party(folder)).find("NO ONE IN YOUR PARTY IS PREPARED TO CAST KNOCK.") !=
            std::string::npos,
        "With no one holding Knock the script says so");
}

// Dropping the statuettes into Sundabar's fountain (ECL5:19 0x8EF3) is the
// game's end, PROGRAM 3, as a party's defeat is (its partyDefeated): the
// script does not go on to the fountain's attack.
void giving_the_statuettes_ends_the_game()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; the fountain is not visited.\n";
        return;
    }
    auto session = opened(folder, gateway_party(folder));
    opengold::test::TourAccess::run_from(session, 19, 0x8EF3);
    const auto told = play_on(session);
    check(session.snapshot().phase == TourPhase::defeated &&
              told.find("JOURNAL ENTRY #60") != std::string::npos &&
              told.find("TERRIBLE MISTAKE") == std::string::npos,
          "The game ends after the journal's entry: " + told + session.snapshot().diagnostic);
}

// The fight the script staged, played to a victory by the test: every enemy
// dead, but those `escaping` got away and `giving_up` surrendered.
opengold::rules::Snapshot staged_result(const std::filesystem::path &folder,
                                        const opengold::por::RolfTourSession &session,
                                        std::shared_ptr<opengold::CampaignParty> party,
                                        std::size_t escaping, std::size_t giving_up)
{
    opengold::CombatDemo combat(
        opengold::original::rules_module(opengold::load_original_content(folder, gateway_game)));
    combat.campaign_party(std::move(party));
    combat.encounter(*session.pending_encounter(), 7);
    auto result = combat.combat().snapshot();
    result.outcome = opengold::rules::Outcome::victory;
    for (auto &unit : result.combatants)
    {
        if (unit.side != opengold::rules::Side::opposition)
        {
            continue;
        }
        unit.conscious = false;
        if (escaping > 0)
        {
            --escaping;
            unit.fled = true;
            unit.status = "fled";
            continue;
        }
        unit.hit_points = 0;
        if (giving_up > 0)
        {
            --giving_up;
            unit.surrendered = true;
            unit.status = "surrendered";
            continue;
        }
        unit.dead = true;
        unit.status = "dead";
    }
    return result;
}

// Cell 4D03h counts the monsters that got away or surrendered in the fight
// (cbtacts.pas AttemptFlee, combatai.pas CheckMorale, effhndlr.pas
// EffSurrender): one of the Star Mounts' two dragons that fled or gave up is
// found on the cliff and falls to the rocks (ECL5:18 0x9304); two slain
// leave no such tale.
void the_star_mounts_dragon_that_got_away_falls()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; the dragons are not fought.\n";
        return;
    }
    constexpr std::uint32_t dragons = 0x92F4;
    for (const auto [escaping, giving_up] :
         {std::pair<std::size_t, std::size_t>{0, 0}, {1, 0}, {0, 1}})
    {
        const auto party = gateway_party(folder);
        auto session = opened(folder, party);
        enter_quietly(session, 18);
        opengold::test::TourAccess::run_from(session, 18, dragons);
        (void)play_on(session);
        check(session.snapshot().phase == TourPhase::combat && session.pending_encounter(),
              "The dragons attack: " + session.snapshot().diagnostic);
        check(session.resolve_combat(staged_result(folder, session, party, escaping, giving_up)),
              "The fight's end is taken");
        check(opengold::test::TourAccess::machine(session).variable(
                  opengold::por::EclAddress{0x4D03}) == escaping + giving_up,
              "4D03h counts the dragon that got away or gave up");
        const bool fell = play_on(session).find("THE WOUNDED DRAGON") != std::string::npos;
        check(fell == (escaping + giving_up > 0),
              fell ? "The dragon that got away falls" : "Two slain dragons leave no tale");
    }
}

// The squid tank's fight (ECL2:2 0x914F) is under water, its cell 4CF7h set:
// no missiles and no Fireballs in it (original_combat_tests). The fight's end
// leaves the water (combat.pas).
void the_squid_tank_fight_is_under_water()
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        std::cout << "Gateway's files are not here; the squid tank is not fought.\n";
        return;
    }
    const auto party = gateway_party(folder);
    auto session = opened(folder, party);
    enter_quietly(session, 2);
    opengold::test::TourAccess::run_from(session, 2, 0x914F);
    (void)play_on(session);
    check(session.snapshot().phase == TourPhase::combat && session.pending_encounter() &&
              session.pending_encounter()->underwater,
          "The squid tank's fight is under water: " + session.snapshot().diagnostic);
    check(session.resolve_combat(staged_result(folder, session, party, 0, 0)),
          "The fight's end is taken");
    check(opengold::test::TourAccess::machine(session).variable(
              opengold::por::EclAddress{0x4CF7}) == 0,
          "The fight's end leaves the water");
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
        the_opening_reaches_yartar();
        overland_fights_are_on_grass();
        the_overland_is_drawn_from_above();
        the_ending_wins_the_game();
        steps_and_clocks_take_the_original_time();
        spell_finds_knock_without_casting_it();
        giving_the_statuettes_ends_the_game();
        the_star_mounts_dragon_that_got_away_falls();
        the_squid_tank_fight_is_under_water();
        std::cout << "Gateway passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
