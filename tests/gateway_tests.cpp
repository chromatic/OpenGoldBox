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
#include <optional>
#include <set>
#include <stdexcept>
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

// What a played event showed: its words, and the fight it set up, if any.
struct PlayedEvent
{
    std::string words;
    std::optional<opengold::CampaignEncounter> fight;
};

// Plays the event on until the party is idle again, a fight waits for its
// battle or a pile is shown (when `stop_at_pile`): the words go on, each menu
// takes `answer` (or its last choice) and a fight's opening picture gives way.
PlayedEvent play_event(opengold::por::RolfTourSession &session, std::size_t answer = 0,
                       bool stop_at_pile = false)
{
    PlayedEvent played;
    for (int step = 0; step < 600 && !session.can_leave(); ++step)
    {
        const auto &snapshot = session.snapshot();
        if (snapshot.phase == TourPhase::running)
        {
            session.advance(1.0);
            continue;
        }
        if (snapshot.phase == TourPhase::awaiting_continue)
        {
            played.words += snapshot.dialogue + "\n";
            const auto choice = snapshot.choices.empty()
                                    ? std::size_t{0}
                                    : std::min(answer, snapshot.choices.size() - 1);
            check(session.choose(snapshot.continue_ticket, choice), "The event goes on");
            continue;
        }
        if (snapshot.phase == TourPhase::treasure && !stop_at_pile)
        {
            check(session.leave_treasure(snapshot.continue_ticket), "The party leaves the pile");
            continue;
        }
        if (snapshot.phase == TourPhase::combat && session.monster_picture())
        {
            (void)session.start_encounter();
            continue;
        }
        if (snapshot.phase == TourPhase::combat && session.pending_encounter())
        {
            played.fight = session.pending_encounter();
        }
        break;
    }
    return played;
}

// The six fighters past the opening, standing on a square of `script`'s
// first map that has no event, the script's entry played.
std::optional<opengold::por::RolfTourSession> gateway_party_in(unsigned script)
{
    const auto folder = gateway_folder();
    if (folder.empty())
    {
        return std::nullopt;
    }
    auto session = opengold::load_campaign(folder, gateway_game);
    session.campaign_party(gateway_party(folder));
    (void)play_event(session);
    for (const auto &[map, loads] : opengold::test::TourAccess::area_scripts(session))
    {
        if (loads != script)
        {
            continue;
        }
        const auto &geo = opengold::test::TourAccess::district_map(session, map);
        for (unsigned y = 0; y < geo.height; ++y)
        {
            for (unsigned x = 0; x < geo.width; ++x)
            {
                if (geo.at(x, y).event_number() != 0)
                {
                    continue;
                }
                opengold::test::TourAccess::enter_script(
                    session, script, map, {x, y, opengold::por::MapDirection::north});
                (void)play_event(session);
                check(session.can_leave(), "The party stands quietly in script " +
                                               std::to_string(script) +
                                               "'s map: " + session.snapshot().dialogue);
                return session;
            }
        }
    }
    throw std::runtime_error("No quiet square in script " + std::to_string(script) + "'s map");
}

// The map script `script` loads first.
unsigned map_of_script(const opengold::por::RolfTourSession &session, unsigned script)
{
    for (const auto &[map, loads] : opengold::test::TourAccess::area_scripts(session))
    {
        if (loads == script)
        {
            return map;
        }
    }
    throw std::runtime_error("No map of script " + std::to_string(script));
}

// Purple Rocks' rest (ECL4:12 84FBh) shows "SCRAG ATTACK!" and loads two or
// three scrags; the original never fought them. The user had the scrags
// fight (2026-12-02): the rest's attack is a fight with them.
void purple_rocks_rest_fights_the_scrags()
{
    auto session = gateway_party_in(12);
    if (!session)
    {
        std::cout << "Gateway's files are not here; Purple Rocks' rest is not played.\n";
        return;
    }
    opengold::test::TourAccess::run_from(*session, 12, 0x84FB);
    const auto played = play_event(*session);
    const auto &fight = played.fight;
    check(played.words.find("SCRAG ATTACK!") != std::string::npos && fight &&
              fight->enemies.size() >= 2 && fight->enemies.size() <= 3 &&
              std::ranges::all_of(fight->enemies,
                                  [](const opengold::rules::Participant &enemy)
                                  {
                                      return enemy.name.find("SCRAG") != std::string::npos;
                                  }),
          "The rest's scrag attack is a fight with two or three scrags: " + played.words +
              session->snapshot().diagnostic);
}

// Loudwater (ECL3:15) counts Vaalgamon's main force as 27 less the guards
// (4C3Eh) and patrols (4C3Fh) beaten, and his manticores as 5 less the
// patrols. With all six patrols beaten, 25 guards, both went below 0 and
// wrapped round, and his fight held some 55 manticores. The user had each
// count stop at 0 (2026-12-02); while the counts are above 0 they stay.
void loudwater_counts_stop_at_zero()
{
    using opengold::por::EclAddress;
    auto session = gateway_party_in(15);
    if (!session)
    {
        std::cout << "Gateway's files are not here; Loudwater's roadblock is not played.\n";
        return;
    }
    constexpr EclAddress guards_beaten{0x4C3E}, patrols_beaten{0x4C3F}, roadblock_seen{0x4C27},
        roadblock_fought{0x4C37};
    constexpr std::uint32_t roadblock = 0x96A3, vaalgamons_fight = 0x97A0;
    const auto beaten = [&](std::uint16_t guards, std::uint16_t patrols)
    {
        opengold::test::TourAccess::set_variable(*session, guards_beaten, guards);
        opengold::test::TourAccess::set_variable(*session, patrols_beaten, patrols);
    };

    // All six patrols beaten: the main force is gone, Vaalgamon rides away
    // and no one is left to fight; Rishpal surrenders (and is turned away).
    beaten(25, 6);
    opengold::test::TourAccess::set_variable(*session, roadblock_seen, 1);
    opengold::test::TourAccess::set_variable(*session, roadblock_fought, 0);
    opengold::test::TourAccess::run_from(*session, 15, roadblock);
    const auto fled = play_event(*session, 1);
    check(!fled.fight && fled.words.find("VAALGAMON EYES THE PARTY") != std::string::npos &&
              fled.words.find("RISHPAL") != std::string::npos,
          "With every patrol beaten Vaalgamon rides off and no one is left to fight: " +
              fled.words + session->snapshot().diagnostic);

    // His own fight, so counted, holds no one.
    opengold::test::TourAccess::run_from(*session, 15, vaalgamons_fight);
    const auto empty = play_event(*session, 1);
    check(!empty.fight && empty.words.find("NOWHERE TO BE SEEN") != std::string::npos,
          "Vaalgamon's fight with every patrol beaten holds no manticores: " + empty.words +
              session->snapshot().diagnostic);

    // Two patrols of 4 beaten: 14 guards and 3 manticores are left.
    beaten(8, 2);
    opengold::test::TourAccess::run_from(*session, 15, vaalgamons_fight);
    const auto fought = play_event(*session, 1);
    check(fought.fight && fought.fight->enemies.size() == 17,
          "Vaalgamon's fight holds the 14 guards and 3 manticores left: " +
              std::to_string(fought.fight ? fought.fight->enemies.size() : 0));
}

// Ascore's trapped chest (ECL6:20 86AEh) compares a roll of 0 to 100 with
// the disarming member's Open Locks (7CA6h). The original sprang the trap
// when the roll was at or under the skill; the user had it turned round
// (2026-12-02): it springs when the roll is at or above the skill, so a
// member without the skill always springs it and one of 100 almost never.
void ascore_chest_trap_spares_the_better_thief()
{
    if (gateway_folder().empty())
    {
        std::cout << "Gateway's files are not here; Ascore's chest is not opened.\n";
        return;
    }
    // Whether the chest is disarmed: it then gives its pile (TREASURE ITEM6
    // list 31, then COMBAT), where the trap's blow leads to none.
    const auto disarmed = [](std::uint16_t skill, std::uint32_t seed)
    {
        auto session = gateway_party_in(20);
        opengold::test::TourAccess::set_variable(*session, opengold::por::EclAddress{0x7CA6},
                                                 skill);
        opengold::test::TourAccess::seed_dice(*session, seed);
        opengold::test::TourAccess::run_from(*session, 20, 0x86AE);
        (void)play_event(*session, 0, true);
        return session->snapshot().phase == TourPhase::treasure;
    };
    int springs_unskilled = 0, opens_skilled = 0;
    constexpr int tries = 6;
    for (std::uint32_t seed = 1; seed <= tries; ++seed)
    {
        springs_unskilled += disarmed(0, seed) ? 0 : 1;
        opens_skilled += disarmed(100, seed) ? 1 : 0;
    }
    check(springs_unskilled == tries, "A member without Open Locks always springs the trap: " +
                                          std::to_string(springs_unskilled));
    check(opens_skilled >= tries - 1,
          "A member of Open Locks 100 almost always disarms it: " + std::to_string(opens_skilled));
}

// The items the user changed (2026-12-02): the Garden Society man's gift in
// Neverwinter (ECL3:6 92E7h) and the tribute in Luskan's fortress (ECL4:8
// 9669h), 20 arrows +1 each that no-ammunition took away, are a Long Bow +1
// and a Light Crossbow +1; Ascore's Zhentarim magic-user's AC 4 Bracers
// (ITEM6 list 33), a bonus of 4 (AC 6) in the original, give AC 4.
void the_changed_items_are_given()
{
    const auto gift = [](unsigned script, std::uint32_t treasure)
    {
        auto session = gateway_party_in(script);
        if (!session)
        {
            return std::vector<opengold::por::Equipment>{};
        }
        opengold::test::TourAccess::run_from(*session, script, treasure);
        (void)play_event(*session, 0, true);
        check(session->snapshot().phase == TourPhase::treasure,
              "The gift is shown in a pile: " + session->snapshot().diagnostic);
        return session->treasure_pile();
    };
    const auto garden = gift(6, 0x92E6);
    if (garden.empty() && gateway_folder().empty())
    {
        std::cout << "Gateway's files are not here; its changed items are not given.\n";
        return;
    }
    check(garden.size() == 1 && garden.front().stored.type == 43 &&
              garden.front().stored.magic_bonus == 1 && garden.front().stored.stack_size == 0 &&
              garden.front().decoded_name == "+1 Long Bow",
          "The Garden Society man gives a Long Bow +1: " +
              (garden.empty() ? std::string{} : garden.front().decoded_name));
    const auto tribute = gift(8, 0x9668);
    check(tribute.size() == 1 && tribute.front().stored.type == 46 &&
              tribute.front().stored.magic_bonus == 1 &&
              tribute.front().decoded_name == "+1 Light Crossbow",
          "Luskan's fortress gives a Light Crossbow +1: " +
              (tribute.empty() ? std::string{} : tribute.front().decoded_name));

    auto ascore = gateway_party_in(20);
    const auto &list =
        opengold::test::TourAccess::item_list(*ascore, map_of_script(*ascore, 20), 33);
    check(list.size() == 2 && list[1].stored.type == 77 && list[1].stored.magic_bonus == 6 &&
              list[1].decoded_name == "AC 4 Bracers",
          "Ascore's magic-user's AC 4 Bracers have a bonus of 6, AC 4");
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
        purple_rocks_rest_fights_the_scrags();
        loudwater_counts_stop_at_zero();
        ascore_chest_trap_spares_the_better_thief();
        the_changed_items_are_given();
        std::cout << "Gateway passed.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
