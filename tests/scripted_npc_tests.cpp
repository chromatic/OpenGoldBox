// Scripted NPC recruitment as the DOS games have it (#909, #910): each game's
// AddCreatureToParty adds a script's NPC while the party has fewer than eight
// members, whatever they are, and otherwise adds no one, and the script goes
// on. Each game's own ADD NPC runs from its scripts on three parties: one with
// a free NPC position, one with both NPC positions taken and a free PC
// position, and one of eight. The party is each game's default party
// (data/default_parties) under the original rules; a game whose files are not
// here is skipped (installed_games.h).
#include "opengold/campaign_party.h"
#include "opengold/campaign_save.h"
#include "opengold/campaign_session.h"
#include "opengold/character_creator.h"
#include "opengold/original.h"
#include "opengold/original_content.h"
#include "installed_games.h"
#include "original_creation_support.h"
#include "repository_data.h"
#include "test_support.h"
#include "tour_access.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
using opengold::GoldBoxGame;
using opengold::MemberId;
using opengold::PartySlot;
using opengold::por::TourPhase;
using opengold::test::check;
using opengold::test::TourAccess;

// A game's ADD NPC: the script and the instruction's address, and the map
// the party walks into first, whose creature file it reads: the map that
// loads the script, the one named, or none (Pool of Radiance's town).
struct ShippedAddNpc
{
    GoldBoxGame game;
    unsigned script{};
    std::uint32_t address{};
    std::optional<unsigned> map{};
    bool on_a_map{true};
};

struct Campaign
{
    std::filesystem::path folder;
    std::shared_ptr<opengold::CampaignParty> party;
    opengold::por::RolfTourSession session;
};

// Plays on while the session runs, pressing Enter on each screen, taking a
// menu's first choice, leaving treasure and winning each fight, until it
// waits for the party to move.
void play_on(Campaign &campaign, const std::string &what)
{
    auto &session = campaign.session;
    for (int step = 0; step < 400; ++step)
    {
        const auto &snapshot = session.snapshot();
        check(snapshot.phase != TourPhase::faulted, what + " runs: " + snapshot.diagnostic);
        if (snapshot.phase == TourPhase::running)
        {
            session.advance(1.0);
        }
        else if (snapshot.phase == TourPhase::awaiting_continue)
        {
            check(session.choose(snapshot.continue_ticket, 0), what + " goes on");
        }
        else if (snapshot.phase == TourPhase::treasure)
        {
            check(session.leave_treasure(snapshot.continue_ticket), what + " leaves treasure");
        }
        else if (snapshot.phase == TourPhase::combat && session.monster_picture())
        {
            (void)session.start_encounter();
        }
        else if (snapshot.phase == TourPhase::combat && session.pending_encounter())
        {
            opengold::rules::Snapshot won;
            won.identity = campaign.party->identity();
            won.outcome = opengold::rules::Outcome::victory;
            for (const auto id : campaign.party->state().slots)
            {
                if (id)
                {
                    opengold::rules::CombatantView member;
                    member.id = id;
                    member.side = opengold::rules::Side::party;
                    member.hit_points = campaign.party->member(id).vitals.hit_points;
                    member.persistent = campaign.party->member(id).vitals;
                    won.combatants.push_back(member);
                }
            }
            for (const auto &enemy : session.pending_encounter()->enemies)
            {
                opengold::rules::CombatantView beaten;
                beaten.id = enemy.id;
                beaten.side = opengold::rules::Side::opposition;
                beaten.dead = true;
                won.combatants.push_back(beaten);
            }
            check(session.resolve_combat(won), what + " wins its fight");
        }
        else
        {
            return;
        }
    }
    throw std::runtime_error(what + " does not end: " + session.snapshot().dialogue);
}

// Six human fighters made by the game's creation, through its opening.
std::optional<Campaign> start(GoldBoxGame game)
{
    const auto folder = opengold::test::installed_game_folder(game);
    if (folder.empty())
    {
        return std::nullopt;
    }
    const std::shared_ptr<const opengold::rules::CharacterRules> creation =
        opengold::original::character_rules(opengold::original::default_aging, game);
    auto party = std::make_shared<opengold::CampaignParty>(
        opengold::original::rules_module(opengold::load_original_content(folder, game)), creation);
    const bool krynn = game == GoldBoxGame::champions_of_krynn ||
                       game == GoldBoxGame::death_knights_of_krynn ||
                       game == GoldBoxGame::dark_queen_of_krynn;
    for (unsigned n = 0; n < 6; ++n)
    {
        opengold::CharacterCreator creator(creation, 910 + n);
        creator.select(opengold::rules::CreationField::race, krynn ? "krynn_human" : "human");
        creator.select(opengold::rules::CreationField::character_class, "fighter");
        creator.name("Fighter " + std::to_string(n + 1));
        opengold::test::walk_original_creation(creator);
        (void)party->add_pc(creator.create_character());
    }
    opengold::CampaignData data;
    data.encounters = &repository_encounters();
    Campaign campaign{folder, party, opengold::load_campaign(folder, game, data)};
    campaign.session.campaign_party(party);
    play_on(campaign, std::string(opengold::game_title(game)) + "'s opening");
    check(campaign.session.can_leave(), "The opening ends");
    return campaign;
}

// The map that loads `script`.
unsigned map_loading(const Campaign &campaign, unsigned script)
{
    for (const auto &[map, loads] : TourAccess::area_scripts(campaign.session))
    {
        if (loads == script)
        {
            return map;
        }
    }
    std::string maps;
    for (const auto &[map, loads] : TourAccess::area_scripts(campaign.session))
    {
        maps += " " + std::to_string(map) + ":" + std::to_string(loads);
    }
    throw std::runtime_error("No map loads script " + std::to_string(script) + maps);
}

// The party walks into `map` under `script` on a square with no event.
void enter_quietly(Campaign &campaign, unsigned script, unsigned map)
{
    const auto &geo = TourAccess::district_map(campaign.session, map);
    for (unsigned y = 0; y < geo.height; ++y)
    {
        for (unsigned x = 0; x < geo.width; ++x)
        {
            if (geo.at(x, y).event_number() == 0)
            {
                TourAccess::enter_script(campaign.session, script, map,
                                         {x, y, opengold::por::MapDirection::north});
                play_on(campaign, "The walk into map " + std::to_string(map));
                check(campaign.session.can_leave() && campaign.session.snapshot().area_id == map,
                      "The party stands on map " + std::to_string(map));
                return;
            }
        }
    }
    throw std::runtime_error("Map " + std::to_string(map) + " has no square without an event");
}

// A double of `model` joins as an NPC, as a script adds one.
void add_npc_double(opengold::CampaignParty &party, MemberId model, std::string source)
{
    (void)party.recruit(std::move(source), party.member(model).character, 50);
}

enum class Team
{
    free_npc_position,
    free_pc_position,
    eight
};

// The NPC the script added: in the roster, not one of the test's doubles.
MemberId scripted_npc(const opengold::CampaignParty &party)
{
    for (const auto &member : party.state().roster)
    {
        if (!member.npc_source.empty() && !member.npc_source.starts_with("check:"))
        {
            return member.id;
        }
    }
    return {};
}

void shipped_add_npc_on(const ShippedAddNpc &shipped, Team team)
{
    auto campaign = start(shipped.game);
    if (!campaign)
    {
        std::cout << opengold::game_title(shipped.game) << "'s files are not here.\n";
        return;
    }
    const auto what = std::string(opengold::game_title(shipped.game)) + "'s ADD NPC (script " +
                      std::to_string(shipped.script) + ", team " +
                      std::to_string(static_cast<int>(team)) + ")";
    if (shipped.on_a_map)
    {
        enter_quietly(*campaign, shipped.script,
                      shipped.map ? *shipped.map : map_loading(*campaign, shipped.script));
    }
    auto &party = *campaign->party;
    const auto model = party.state().slots[0];
    add_npc_double(party, model, "check:first-npc");
    if (team != Team::free_npc_position)
    {
        add_npc_double(party, model, "check:second-npc");
    }
    if (team == Team::free_pc_position)
    {
        party.remove(party.state().slots[2]);
    }
    const auto selected = TourAccess::selected_character(campaign->session);
    const auto before = party.state().slots;
    const auto roster = party.state().roster.size();
    TourAccess::run_from(campaign->session, shipped.script, shipped.address);
    play_on(*campaign, what);
    const auto &slots = party.state().slots;
    const auto joined = scripted_npc(party);
    if (team == Team::eight)
    {
        check(slots == before && party.state().roster.size() == roster && !joined,
              what + " adds no one to a party of eight");
        check(TourAccess::selected_character(campaign->session) == selected,
              what + " keeps the selected member");
        return;
    }
    const auto at = team == Team::free_npc_position ? 7U : 2U;
    check(joined && slots[at] == joined,
          what + " adds its NPC in the free position " + std::to_string(at));
    const auto assets = opengold::campaign_asset_identity(campaign->folder);
    const auto saved = opengold::encode_campaign(party, nullptr, assets, shipped.game);
    const auto restored = opengold::decode_campaign(saved, *party.character_rules(),
                                                    party.rule_module(), assets, nullptr);
    check(restored.party.slots == slots, what + ": the save keeps each member in its position");
}
} // namespace

int main()
{
    try
    {
        for (const auto &shipped : {
                 ShippedAddNpc{GoldBoxGame::pool_of_radiance, 0, 0xA046, {}, false},
                 ShippedAddNpc{GoldBoxGame::curse_of_the_azure_bonds, 49, 0x8BCE},
                 ShippedAddNpc{GoldBoxGame::secret_of_the_silver_blades, 50, 0x886C, 48},
                 ShippedAddNpc{GoldBoxGame::pools_of_darkness, 17, 0x86A0, 17},
                 ShippedAddNpc{GoldBoxGame::champions_of_krynn, 50, 0x8A06},
                 ShippedAddNpc{GoldBoxGame::death_knights_of_krynn, 48, 0x8454},
                 ShippedAddNpc{GoldBoxGame::gateway_to_the_savage_frontier, 1, 0x9A23},
                 ShippedAddNpc{GoldBoxGame::treasures_of_the_savage_frontier, 26, 0x9C96},
             })
        {
            for (const auto team : {Team::free_npc_position, Team::free_pc_position, Team::eight})
            {
                shipped_add_npc_on(shipped, team);
            }
        }
        std::cout << "Scripted NPCs join as the original games add them.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
