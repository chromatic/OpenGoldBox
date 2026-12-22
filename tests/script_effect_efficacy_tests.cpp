// What an event does to the party under the original rules: a script's DAMAGE
// in each of its forms, its level drain, heal and repair (PROGRAM 3, 12h and
// 5), Unlimited Adventures' damage and NPC events, and the to-hit a difficulty
// gives the party's foes. Each script is a few bytes made here, so no game's
// files are needed; only the kit's events, which a session reads from the kit's
// own area template, wait for an installed kit.
// The numbers are those of each game's EclDamage and EclProgram (eclvm.pas;
// Dark Queen's eclcmds.c and eclrun.c).
#include "opengold/campaign_encounter.h"
#include "opengold/campaign_party.h"
#include "opengold/character_creator.h"
#include "opengold/dice.h"
#include "opengold/original.h"
#include "opengold/original_combat.h"
#include "opengold/ua_design.h"
#include "opengold/ua_session.h"
#include "dark_queen_rules.h"
#include "installed_games.h"
#include "original_creation_support.h"
#include "test_support.h"
#include "tour_access.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
using namespace opengold;
using por::TourPhase;
using test::check;
using test::TourAccess;
using Bytes = std::vector<std::uint8_t>;
using HitPoints = std::array<int, 3>;

constexpr auto pool = GoldBoxGame::pool_of_radiance;
constexpr auto curse = GoldBoxGame::curse_of_the_azure_bonds;
constexpr auto secret = GoldBoxGame::secret_of_the_silver_blades;
constexpr auto champions = GoldBoxGame::champions_of_krynn;
constexpr auto death_knights = GoldBoxGame::death_knights_of_krynn;
constexpr auto dark_queen = GoldBoxGame::dark_queen_of_krynn;
constexpr auto gateway = GoldBoxGame::gateway_to_the_savage_frontier;
constexpr auto treasures = GoldBoxGame::treasures_of_the_savage_frontier;
constexpr auto darkness = GoldBoxGame::pools_of_darkness;
constexpr auto kit_game = GoldBoxGame::unlimited_adventures;

// The games whose scripts have DAMAGE.
constexpr std::array damage_games{pool,    curse,     secret,   champions, death_knights,
                                  gateway, treasures, darkness, dark_queen};

constexpr auto fighter_slot = static_cast<std::size_t>(original::ClassSlot::fighter);

// DAMAGE's first operand: the form and its flags, the save's modifier in the
// low bits. Without `special` it is a number of attacks.
constexpr unsigned special = 0x80, whole_party = 0x40, no_save = 0x20, hurts_on_save = 0x10;
// Its last: the save's category, or with this bit the chosen member's, one
// more than the category (0 for no save).
constexpr unsigned chosen = 0x80;

using Party = std::shared_ptr<CampaignParty>;

// Three fighters of `races` made under the game's own rules.
Party new_party(GoldBoxGame game, const std::array<std::string, 3> &races)
{
    auto party =
        std::make_shared<CampaignParty>(original::rules_module({{}, {}, game}),
                                        original::character_rules(original::default_aging, game));
    std::uint64_t seed = 30;
    for (const auto &race : races)
    {
        CharacterCreator creator(party->character_rules(), seed++);
        creator.select(rules::CreationField::race, race);
        creator.select(rules::CreationField::character_class, "fighter");
        creator.name("Fighter " + std::to_string(seed));
        test::walk_original_creation(creator);
        (void)party->add_pc(creator.create_character());
    }
    return party;
}

Party new_party(GoldBoxGame game)
{
    const std::string human = krynn_game(game) ? "krynn_human" : "human";
    return new_party(game, {human, human, human});
}

MemberId id_at(const CampaignParty &party, unsigned slot)
{
    return party.state().slots.at(slot);
}

HitPoints hit_points(const CampaignParty &party)
{
    HitPoints points{};
    for (unsigned slot = 0; slot < points.size(); ++slot)
    {
        points[slot] = party.member(id_at(party, slot)).vitals.hit_points;
    }
    return points;
}

HitPoints lost_since(const HitPoints &before, const CampaignParty &party)
{
    auto lost = before;
    const auto now = hit_points(party);
    for (std::size_t slot = 0; slot < lost.size(); ++slot)
    {
        lost[slot] -= now[slot];
    }
    return lost;
}

void set_vitals(CampaignParty &party, unsigned slot, const rules::VitalState &vitals)
{
    auto state = party.state();
    std::ranges::find(state.roster, id_at(party, slot), &PartyMember::id)->vitals = vitals;
    party.restore(std::move(state));
}

struct Roll
{
    int sides{}, face{};
};

// The party's next dice come up as `rolls`.
void load_dice(CampaignParty &party, const std::vector<Roll> &rolls)
{
    auto state = party.state();
    for (std::uint64_t seed = 1;; ++seed)
    {
        RandomState dice{seed};
        if (std::ranges::all_of(rolls,
                                [&dice](const Roll &roll)
                                {
                                    return roll_die(dice, roll.sides) == roll.face;
                                }))
        {
            state.random_state = RandomState{seed};
            party.restore(std::move(state));
            return;
        }
    }
}

// Runs `body` as an event of `game`'s script on `party`, the member at
// `selected` current, until it waits or ends.
por::RolfTourSession run_script(const Party &party, GoldBoxGame game, const Bytes &body,
                                unsigned selected = 0)
{
    constexpr unsigned script = 4;
    const auto memory = por::ecl_memory(game);
    Bytes bytes(memory.record_header_size);
    // The five entries go to an EXIT just past them; the event follows it.
    constexpr unsigned entries = 5, entry_size = 4;
    const auto idle = memory.origin + entries * entry_size;
    for (unsigned entry = 0; entry < entries; ++entry)
    {
        bytes.insert(bytes.end(), {1, 1, static_cast<std::uint8_t>(idle & 0xFF),
                                   static_cast<std::uint8_t>(idle >> 8)});
    }
    bytes.push_back(0);
    bytes.insert(bytes.end(), body.begin(), body.end());
    const auto program = std::make_shared<const por::EclProgram>(
        por::EclProgram::decode(bytes, "script effect test", game));
    auto resources = std::make_shared<por::PhlanResources>();
    resources->programs[script] = program;

    por::RolfTourSession session({}, program, {}, idle, {}, resources);
    session.campaign_party(party);
    const auto settle = [&session]
    {
        for (int step = 0; step < 100 && session.snapshot().phase == TourPhase::running; ++step)
        {
            session.advance(0.5);
        }
    };
    settle();
    TourAccess::select_character(session, PartySlot{selected});
    TourAccess::reload_selected_record(session);
    TourAccess::run_from(session, script, idle + 1);
    settle();
    check(session.snapshot().phase != TourPhase::faulted,
          std::string(game_title(game)) + " plays the script: " + session.snapshot().diagnostic);
    return session;
}

struct Damage
{
    unsigned attack{}, dice{}, sides{}, bonus{}, value{};
};

por::RolfTourSession run_damage(const Party &party, GoldBoxGame game, const Damage &damage,
                                unsigned selected = 0)
{
    constexpr std::uint8_t damage_opcode = 46;
    Bytes body{damage_opcode};
    for (const auto operand :
         {damage.attack, damage.dice, damage.sides, damage.bonus, damage.value})
    {
        body.insert(body.end(), {0, static_cast<std::uint8_t>(operand)});
    }
    body.push_back(0);
    return run_script(party, game, body, selected);
}

constexpr Roll natural_1{20, 1}, natural_20{20, 20};

// The harm every table below deals, and its half, rounded down.
constexpr unsigned harm = 3;
constexpr int full = 3, half = 1, none = 0;

struct SaveCase
{
    GoldBoxGame game{};
    unsigned flags{};
    int when_saved{}, when_failed{};
};

std::string describe(const SaveCase &form, std::string_view target)
{
    return std::string(game_title(form.game)) + "'s DAMAGE to " + std::string(target) +
           ((form.flags & hurts_on_save) ? " that hurts on a save" : " that a save avoids");
}

// The whole party's DAMAGE: each member saves alone. A save avoids it; with
// 10h it hurts all the same in Curse, Secret and Champions and halves from
// Death Knights on. Dark Queen halves a failed save instead ("halved on 0, as
// shipped", eclcmds.c).
void harm_to_the_whole_party_weighs_each_save()
{
    for (const auto &form : {
             SaveCase{pool, 0, none, full},
             SaveCase{curse, 0, none, full},
             SaveCase{curse, hurts_on_save, full, full},
             SaveCase{secret, 0, none, full},
             SaveCase{secret, hurts_on_save, full, full},
             SaveCase{champions, 0, none, full},
             SaveCase{champions, hurts_on_save, full, full},
             SaveCase{death_knights, 0, none, full},
             SaveCase{death_knights, hurts_on_save, half, full},
             SaveCase{gateway, 0, none, full},
             SaveCase{treasures, 0, none, full},
             SaveCase{treasures, hurts_on_save, half, full},
             SaveCase{darkness, 0, none, full},
             SaveCase{darkness, hurts_on_save, half, full},
             SaveCase{dark_queen, 0, none, half},
             SaveCase{dark_queen, hurts_on_save, full, half},
         })
    {
        const auto party = new_party(form.game);
        const auto before = hit_points(*party);
        load_dice(*party, {natural_20, natural_1, natural_20});
        (void)run_damage(party, form.game, {special | whole_party | form.flags, 0, 0, harm, 0});
        check(lost_since(before, *party) ==
                  HitPoints{form.when_saved, form.when_failed, form.when_saved},
              describe(form, "the party"));
    }
}

// The current member's DAMAGE hurts no one else. Dark Queen's is not reversed.
void harm_to_the_chosen_member_weighs_its_save()
{
    constexpr unsigned chosen_slot = 1, first_save = chosen | 1;
    for (const auto &form : {
             SaveCase{curse, 0, none, full},
             SaveCase{curse, hurts_on_save, full, full},
             SaveCase{champions, 0, none, full},
             SaveCase{champions, hurts_on_save, full, full},
             SaveCase{death_knights, 0, none, full},
             SaveCase{death_knights, hurts_on_save, half, full},
             SaveCase{treasures, 0, none, full},
             SaveCase{treasures, hurts_on_save, half, full},
             SaveCase{darkness, 0, none, full},
             SaveCase{darkness, hurts_on_save, half, full},
             SaveCase{dark_queen, 0, none, full},
             SaveCase{dark_queen, hurts_on_save, half, full},
         })
    {
        for (const auto &[roll, expected] :
             {std::pair{natural_20, form.when_saved}, std::pair{natural_1, form.when_failed}})
        {
            const auto party = new_party(form.game);
            const auto before = hit_points(*party);
            load_dice(*party, {roll});
            (void)run_damage(party, form.game, {special | form.flags, 0, 0, harm, first_save},
                             chosen_slot);
            check(lost_since(before, *party) == HitPoints{0, expected, 0},
                  describe(form, "the chosen member"));
        }
    }
}

// A random member's DAMAGE: the die picks who is hurt, and it alone saves.
void harm_to_a_random_member_weighs_its_save()
{
    for (const auto &form : {
             SaveCase{pool, 0, none, full},
             SaveCase{curse, 0, none, full},
             SaveCase{secret, 0, none, full},
             SaveCase{champions, 0, none, full},
             SaveCase{death_knights, 0, none, full},
             SaveCase{death_knights, hurts_on_save, half, full},
             SaveCase{gateway, 0, none, full},
             SaveCase{treasures, 0, none, full},
             SaveCase{treasures, hurts_on_save, half, full},
             SaveCase{darkness, 0, none, full},
             SaveCase{darkness, hurts_on_save, half, full},
             SaveCase{dark_queen, 0, none, half},
             SaveCase{dark_queen, hurts_on_save, full, half},
         })
    {
        for (const auto &[roll, expected] :
             {std::pair{natural_20, form.when_saved}, std::pair{natural_1, form.when_failed}})
        {
            const auto party = new_party(form.game);
            const auto before = hit_points(*party);
            load_dice(*party, {{3, 3}, roll});
            (void)run_damage(party, form.game, {special | form.flags, 0, 0, harm, 0});
            check(lost_since(before, *party) == HitPoints{0, 0, expected},
                  describe(form, "a random member"));
        }
    }
}

// With no save asked, whole party or chosen member, no die is rolled.
void harm_without_a_save_always_lands()
{
    for (const auto game : damage_games)
    {
        const auto party = new_party(game);
        const auto before = hit_points(*party);
        load_dice(*party, {natural_20, natural_20, natural_20});
        (void)run_damage(party, game, {special | whole_party | no_save, 0, 0, harm, 0});
        check(lost_since(before, *party) == HitPoints{full, full, full},
              std::string(game_title(game)) + "'s saveless DAMAGE hurts the whole party");

        const auto one = new_party(game);
        load_dice(*one, {natural_20});
        (void)run_damage(one, game, {special, 0, 0, harm, chosen}, 2);
        check(lost_since(before, *one) == HitPoints{0, 0, full},
              std::string(game_title(game)) + "'s saveless DAMAGE hurts the chosen member");
    }
}

// The call names the save's category and a modifier for the roll: a member
// needing N saves on N, and on N less the modifier.
void a_save_uses_its_category_and_modifier()
{
    constexpr unsigned modifier = 2;
    for (const auto game : damage_games)
    {
        // Pool, Secret and Gateway name a category only for the party; the others are
        // asked for the chosen member, whose save Dark Queen does not reverse.
        const bool whole = game == pool || game == secret || game == gateway;
        for (unsigned category = 0; category < 5; ++category)
        {
            for (const unsigned bonus : {0U, modifier})
            {
                for (const bool saves : {true, false})
                {
                    const auto party = new_party(game);
                    const auto before = hit_points(*party);
                    const auto &sheet = party->member(id_at(*party, 0)).character.sheet();
                    const int needed = sheet.original->saving_throws.at(category);
                    const int roll = needed - static_cast<int>(bonus) - (saves ? 0 : 1);
                    check(roll > 1 && roll < 20, "The save turns on its number, not a natural 1");
                    load_dice(*party, {{20, roll}});
                    (void)run_damage(party, game,
                                     {special | (whole ? whole_party : 0U) | bonus, 0, 0, harm,
                                      whole ? category : chosen | (category + 1)});
                    check(lost_since(before, *party)[0] == (saves ? none : full),
                          std::string(game_title(game)) + "'s save " + std::to_string(category) +
                              " with modifier " + std::to_string(bonus) + " on a roll of " +
                              std::to_string(roll));
                }
            }
        }
    }
}

// Without 80h the call is so many attacks on random members, each to hit with
// its figure: the d20 and the figure must top the target's stored Armor Class
// (60 less the Armor Class); a 1 misses and a 20 hits whatever they are.
void attacks_need_to_hit()
{
    for (const auto game : damage_games)
    {
        const std::string title(game_title(game));
        const auto party = new_party(game);
        const auto before = hit_points(*party);
        const auto armor_class =
            original::Combatant::decode(party->profile(id_at(*party, 1)).data)->armor_class;
        const auto hits_on_11 = static_cast<unsigned>(60 - armor_class - 10);
        load_dice(*party, {{3, 2}, {20, 10}, {3, 2}, {20, 11}});
        (void)run_damage(party, game, {2, 0, 0, harm, hits_on_11});
        check(lost_since(before, *party) == HitPoints{0, full, 0},
              title + ": of two attacks that need 11, a 10 misses and an 11 hits");

        const auto lucky = new_party(game);
        constexpr unsigned always = 100, never = 0;
        load_dice(*lucky, {{3, 1}, natural_1});
        (void)run_damage(lucky, game, {1, 0, 0, harm, always});
        check(lost_since(before, *lucky) == HitPoints{0, 0, 0}, title + ": a natural 1 misses");
        load_dice(*lucky, {{3, 1}, natural_20});
        (void)run_damage(lucky, game, {1, 0, 0, harm, never});
        check(lost_since(before, *lucky) == HitPoints{full, 0, 0}, title + ": a natural 20 hits");
    }
}

// The damage is the dice and the bonus.
void harm_adds_its_dice_and_bonus()
{
    for (const auto game : damage_games)
    {
        const auto party = new_party(game);
        const auto before = hit_points(*party);
        load_dice(*party, {{6, 1}, {6, 2}});
        (void)run_damage(party, game, {special | no_save, 2, 6, 1, chosen});
        check(lost_since(before, *party) == HitPoints{4, 0, 0},
              std::string(game_title(game)) + "'s 2d6+1 of 1 and 2 takes 4");
    }
}

// One roll serves the whole party where EclDamage rolls before its loop.
// (Treasures and Pools of Darkness do too, and Secret rolls for each member;
// those three wait on the engine.)
void the_party_shares_one_roll()
{
    for (const auto game : {pool, curse, champions, death_knights, gateway, dark_queen})
    {
        const auto party = new_party(game);
        const auto before = hit_points(*party);
        load_dice(*party, {{6, 4}, {6, 2}, {6, 1}});
        (void)run_damage(party, game, {special | whole_party | no_save, 1, 6, 0, 0});
        check(lost_since(before, *party) == HitPoints{4, 4, 4},
              std::string(game_title(game)) + "'s party takes the one roll");
    }
}

// A member falls at 0 Hit Points and dies 10 below (CharHlp.InflictDamage);
// one already dead takes no more.
void harm_fells_at_0_and_kills_at_10_below()
{
    for (const auto game : damage_games)
    {
        for (const unsigned below : {9U, 10U})
        {
            const auto party = new_party(game);
            const auto points = static_cast<unsigned>(hit_points(*party)[0]);
            (void)run_damage(party, game, {special | no_save, 0, 0, points + below, chosen});
            const auto &vitals = party->member(id_at(*party, 0)).vitals;
            check(vitals.hit_points == 0 && vitals.dead == (below == 10),
                  std::string(game_title(game)) + ": " + std::to_string(below) +
                      " below 0 leaves the member " + (below == 10 ? "dead" : "down"));
            const auto others = hit_points(*party);
            (void)run_damage(party, game, {special | whole_party | no_save, 0, 0, harm, 0});
            check(lost_since(others, *party) == HitPoints{0, full, full},
                  std::string(game_title(game)) + "'s fallen member loses nothing more");
        }
    }
}

// Death Knights' DAMAGE ends the game when it leaves no one standing
// (partyDefeated). The other games' does too, which waits on the engine.
void death_knights_harm_defeats_a_fallen_party()
{
    constexpr unsigned lethal = 200;
    const auto party = new_party(death_knights);
    const auto lost =
        run_damage(party, death_knights, {special | whole_party | no_save, 0, 0, lethal, 0});
    check(hit_points(*party) == HitPoints{0, 0, 0} && lost.snapshot().phase == TourPhase::defeated,
          "With no one left standing the party is defeated");

    const auto survivors = new_party(death_knights);
    load_dice(*survivors, {natural_1, natural_20, natural_1});
    const auto goes_on =
        run_damage(survivors, death_knights, {special | whole_party, 0, 0, lethal, 0});
    check(survivors->member(id_at(*survivors, 0)).vitals.dead && hit_points(*survivors)[1] > 0 &&
              goes_on.snapshot().phase == TourPhase::awaiting_continue,
          "One member who saved keeps the party going");
}

// PROGRAM 12h, the wish Krevish saved: every living member is brought to full
// Hit Points, and the script's next test is equal when it healed anyone.
void gateways_wish_heals_and_says_so()
{
    constexpr std::uint16_t answer = 0x4C08;
    constexpr std::uint8_t healed = 1, nothing_to_heal = 2;
    // PROGRAM 12h; IF = SAVE 1; IF <> SAVE 2; EXIT.
    const Bytes wish{56,
                     0,
                     0x12,
                     22,
                     9,
                     0,
                     healed,
                     1,
                     answer & 0xFF,
                     answer >> 8,
                     23,
                     9,
                     0,
                     nothing_to_heal,
                     1,
                     answer & 0xFF,
                     answer >> 8,
                     0};
    const auto party = new_party(gateway);
    const auto whole = hit_points(*party);
    set_vitals(*party, 0, {1, false, {}, {}});
    set_vitals(*party, 1, {0, false, {}, {}});
    const auto granted = run_script(party, gateway, wish);
    check(hit_points(*party) == whole, "The wounded and the fallen are at full Hit Points");
    check(granted.script_variable(por::EclAddress{answer}) == healed,
          "The script hears that someone was healed");
    const auto idle = run_script(party, gateway, wish);
    check(hit_points(*party) == whole &&
              idle.script_variable(por::EclAddress{answer}) == nothing_to_heal,
          "A whole party changes nothing, and the script hears so");
}

// PROGRAM 3 (fx_drain): the current member loses a level and the Hit Points of
// it, a fixed 3 for a fighter past level 9 (hp_adjust), and its experience
// falls midway between the thresholds of the level below and the level lost;
// Restoration gives all of it back.
void dark_queens_script_drains_a_level()
{
    const Bytes drain{56, 0, 3, 0};
    const auto party = new_party(dark_queen);
    constexpr unsigned victim_slot = 1;
    constexpr int wounds = 7;
    const auto id = id_at(*party, victim_slot);
    const auto before = party->member(id).character.sheet();
    const auto experience = party->member(id).experience;
    set_vitals(*party, victim_slot, {before.hit_points - wounds, false, {}, {}});
    const auto others = hit_points(*party);
    (void)run_script(party, dark_queen, drain, victim_slot);

    const auto &after = party->member(id);
    const auto &sheet = after.character.sheet();
    const int level = before.original->class_levels[fighter_slot];
    const auto threshold = [](int at_level)
    {
        return original::dark_queen_experience_for_level(original::ClassSlot::fighter, at_level)
            .value();
    };
    check(level > 10 && sheet.original->class_levels[fighter_slot] == level - 1,
          "The member is a level lower");
    check(after.experience == static_cast<unsigned>((threshold(level - 1) + threshold(level)) / 2),
          "Its experience is midway to the level it lost");
    check(sheet.hit_points == before.hit_points - 3 &&
              after.vitals.hit_points == sheet.hit_points - wounds,
          "It loses the level's Hit Points, and keeps its wounds");
    const auto left = hit_points(*party);
    check(left[0] == others[0] && left[2] == others[2] &&
              party->member(id_at(*party, 0)).character.sheet().original->class_levels ==
                  before.original->class_levels,
          "No one else is drained");

    party->temple_service(id, rules::TempleService::restoration, 0);
    const auto &restored = party->member(id);
    check(restored.character.sheet().original->class_levels[fighter_slot] == level &&
              restored.character.sheet().hit_points == before.hit_points &&
              restored.experience == experience,
          "Restoration gives the level, its Hit Points and the experience back");
}

// Drained of its last level the member dies ("dies from draining"). Each
// level's better d10 of two comes up 1, so its Hit Points do not run out first.
void dark_queens_drain_kills_at_the_last_level()
{
    const Bytes drain{56, 0, 3, 0};
    const auto party = new_party(dark_queen);
    const auto id = id_at(*party, 0);
    for (int level = party->member(id).character.sheet().original->class_levels[fighter_slot];
         level > 0; --level)
    {
        check(!party->member(id).vitals.dead, "The member lives while it has a level");
        load_dice(*party, {{10, 1}, {10, 1}});
        (void)run_script(party, dark_queen, drain);
    }
    check(party->member(id).vitals.dead && party->member(id).vitals.hit_points == 0 &&
              party->member(id).character.sheet().original->class_levels[fighter_slot] == 0,
          "The last level's loss kills");
}

// A member as a fight that drained one level left it.
void drain_a_level(CampaignParty &party, unsigned slot)
{
    const auto &module = party.rule_module();
    auto state = party.state();
    auto &member = *std::ranges::find(state.roster, id_at(party, slot), &PartyMember::id);
    const auto sheet = member.character.sheet();
    auto numbers = *original::Combatant::decode(module.character_profile(sheet, {}).data);
    numbers.max_hit_points -= sheet.hit_points / numbers.class_levels[fighter_slot];
    --numbers.class_levels[fighter_slot];
    member.vitals = {1, false, numbers.encode(), {}};
    for (const auto &change : module.lasting_changes(sheet, member.vitals))
    {
        check(member.character.advance(module, member.vitals, change),
              "The member keeps the fight's drain");
    }
    party.restore(std::move(state));
}

// The vitals of a member carrying the game's own effect `code`.
rules::VitalState carrying(int code, int hit_points)
{
    const std::array effects{
        original::Effect{original::canonical_effect(code, treasures), 0, 255, false}};
    return {hit_points, false, original::rested_state(effects), {}};
}

bool carries(const CampaignParty &party, unsigned slot, int code)
{
    const auto &vitals = party.member(id_at(party, slot)).vitals;
    const auto carried = original::carried_state(vitals.resources, treasures);
    const auto has = [&](const std::vector<original::Effect> &effects)
    {
        return std::ranges::find(effects, original::canonical_effect(code, treasures),
                                 &original::Effect::code) != effects.end();
    };
    return has(carried.conditions) || (carried.last_fight && has(carried.last_fight->effects));
}

// PROGRAM 5 (temple.pas, RepairParty): feeblemindedness, blindness, disease
// and poison go, the dead but elves rise, statues are flesh again, drained
// levels return, and the living are at full Hit Points.
void treasures_script_repairs_the_party()
{
    const Bytes repair{56, 0, 5, 0};
    // Blindness, poison, feeblemindedness and the four of diseaseEffects.
    static constexpr std::array cured{33, 55, 68, 31, 34, 43, 44};
    for (const int code : cured)
    {
        const auto party = new_party(treasures);
        const auto whole = hit_points(*party);
        set_vitals(*party, 0, carrying(code, 1));
        check(carries(*party, 0, code), "The member has effect " + std::to_string(code));
        (void)run_script(party, treasures, repair);
        check(!carries(*party, 0, code) && hit_points(*party) == whole,
              "Repair takes effect " + std::to_string(code) + " and the wounds away");
    }

    const auto party = new_party(treasures, {"human", "elf", "human"});
    const auto whole = hit_points(*party);
    rules::VitalState statue{0, false, {}, {}};
    statue.description = original::stoned_description;
    set_vitals(*party, 0, {0, true, {}, {}});
    set_vitals(*party, 1, {0, true, {}, {}});
    set_vitals(*party, 2, statue);
    (void)run_script(party, treasures, repair);
    const auto vitals = [&party](unsigned slot) -> const rules::VitalState &
    {
        return party->member(id_at(*party, slot)).vitals;
    };
    check(!vitals(0).dead && vitals(0).hit_points == party->hit_point_maximum(id_at(*party, 0)),
          "A dead human rises at full Hit Points");
    check(vitals(1).dead && vitals(1).hit_points == 0, "A dead elf stays dead");
    check(vitals(2).description.empty() && vitals(2).hit_points == whole[2],
          "A statue is flesh again, at full Hit Points");

    const auto drained = new_party(treasures);
    const auto before = drained->member(id_at(*drained, 0)).character.sheet();
    drain_a_level(*drained, 0);
    const auto levels = [&drained]
    {
        return drained->member(id_at(*drained, 0))
            .character.sheet()
            .original->class_levels[fighter_slot];
    };
    const int level = before.original->class_levels[fighter_slot];
    check(levels() == level - 1, "The fight's drain cost a level");
    (void)run_script(drained, treasures, repair);
    check(levels() == level && drained->member(id_at(*drained, 0)).vitals.hit_points ==
                                   drained->hit_point_maximum(id_at(*drained, 0)),
          "Repair gives the drained level back, at full Hit Points");
}

// What `level` does to a foe.
rules::OriginalStrength foe_strength(Difficulty level)
{
    CampaignEncounter foes;
    foes.enemies.emplace_back();
    apply_original_difficulty(foes, level, pool);
    return foes.enemies.front().original_strength;
}

// Whether a monster of `thac0` and `strength` hits with its first attack of
// the fight that `seed` rolls.
bool first_attack_hits(int thac0, const rules::OriginalStrength &strength, std::uint64_t seed)
{
    const auto module = original::rules_module({{}, {}, pool});
    const auto placed = [](rules::EntityId id, std::string name, rules::Side side, int x,
                           const original::Combatant &numbers)
    {
        rules::Participant participant;
        participant.id = id;
        participant.name = std::move(name);
        participant.definition = "test";
        participant.side = side;
        participant.cell = {x, 1};
        participant.character_profile = numbers.encode();
        return participant;
    };
    original::Combatant monster;
    monster.thac0 = thac0;
    monster.hit_points = monster.max_hit_points = 1000;
    monster.attacks = {{{2, 1, 4, 0}, {}}};
    auto member = monster;
    member.armor_class = member.rear_armor_class = 5;

    auto foe = placed(2, "Foe", rules::Side::opposition, 2, monster);
    foe.original_strength = strength;
    rules::Encounter encounter;
    encounter.battlefield = {4, 3, std::vector<rules::Terrain>(12, rules::Terrain::open)};
    encounter.participants = {placed(1, "Member", rules::Side::party, 1, member), foe};
    const auto session = module->create(std::move(encounter), seed);
    const auto foes_attack = [&session]() -> std::optional<bool>
    {
        for (const auto &entry : session->snapshot().log_entries)
        {
            const bool hit = entry.message.source == "{attacker} hits {name} for {damage}.";
            const bool by_foe = std::ranges::any_of(entry.message.arguments,
                                                    [](const rules::MessageArgument &argument)
                                                    {
                                                        return argument.name == "attacker" &&
                                                               argument.value == "Foe";
                                                    });
            if (by_foe && (hit || entry.message.source == "{attacker} misses {name}."))
            {
                return hit;
            }
        }
        return std::nullopt;
    };
    for (int command = 0; command < 100; ++command)
    {
        if (const auto hit = foes_attack())
        {
            return *hit;
        }
        // The foe strikes and the member only waits, so no other choice of
        // the computer's spends a die.
        const auto actor = session->snapshot().actor;
        const auto legal = session->legal_commands();
        const auto next =
            std::ranges::find(legal, actor == 2 ? "melee" : "end", &rules::Command::verb);
        check(next != legal.end() && session->submit(*next), "The fight goes on");
    }
    throw test::CheckFailure("The monster never attacks");
}

// A difficulty gives no condition under the original rules; it makes the
// foes hit as if their THAC0 were better by the level's figure
// (docs/CAMPAIGN-GUIDE.md, Difficulty).
void a_difficulty_changes_the_foes_to_hit()
{
    constexpr int thac0 = 15;
    for (const auto &[level, better] :
         {std::pair{Difficulty::easy, -2}, std::pair{Difficulty::normal, 0},
          std::pair{Difficulty::hard, 1}, std::pair{Difficulty::nightmare, 2},
          std::pair{Difficulty::infernal, 3}})
    {
        // The same foe but for its to-hit, so both fights roll the same dice.
        const auto strength = foe_strength(level);
        auto without_to_hit = strength;
        without_to_hit.to_hit = 0;
        bool changed = false;
        for (std::uint64_t seed = 1; seed <= 60; ++seed)
        {
            const bool hit = first_attack_hits(thac0, strength, seed);
            check(hit == first_attack_hits(thac0 - better, without_to_hit, seed),
                  "The level's foe hits as one of THAC0 " + std::to_string(thac0 - better));
            changed = changed || hit != first_attack_hits(thac0, without_to_hit, seed);
        }
        check(changed == (better != 0), "Only Normal leaves the foe's attacks as they were");
    }
}

// An event of the kit, its 20 bytes (evcmds.c).
using KitEvent = std::array<std::uint8_t, 20>;

void write_file(const std::filesystem::path &path, const Bytes &bytes)
{
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    check(file.good(), "The test design's file is written");
}

// A design of one area, made from the kit's dungeon template, whose square
// (8, 8) holds `event`.
constexpr unsigned kit_area = 5, event_x = 8, event_y = 8;

ua::DesignFiles design_with(const std::filesystem::path &kit, const KitEvent &event)
{
    constexpr std::size_t columns_at = 27, squares_at = 322, square_size = 6, square_event = 4,
                          events_at = 3786;
    const ua::DesignFiles templates(kit, {});
    auto area = *templates.data("GEO", kit_area);
    std::ranges::copy(event, area.begin() + events_at);
    area.at(squares_at + (event_y * area.at(columns_at) + event_x) * square_size + square_event) =
        1;
    // The game record's start: this area, its first entry.
    constexpr std::size_t start_area_at = 0x30, start_entry_at = 0x31;
    auto record = *templates.data("GAME", 1);
    record.at(start_area_at) = kit_area;
    record.at(start_entry_at) = 1;

    const auto folder =
        std::filesystem::path(OPENGOLD_BINARY_DIR) / "opengold_script_effect_efficacy.dsn";
    std::filesystem::create_directories(folder);
    write_file(folder / "GEO005.DAT", area);
    write_file(folder / "GAME001.DAT", record);
    return {kit, folder};
}

void play_kit_event(const std::filesystem::path &kit, const Party &party, const KitEvent &event)
{
    auto session = ua::UaSession::start(design_with(kit, event));
    session.campaign_party(party);
    session.place(kit_area, event_x, event_y, por::MapDirection::north);
    session.look();
}

// Kind 4: byte 7 holds the target (bits 2 and 3: all, the current member) and
// the defence (bits 4 and 5: none, a save for half, a save for none, an
// attack roll); byte 8 how often, 9 to 11 the dice, sides and bonus.
KitEvent kit_damage(unsigned target, unsigned defence)
{
    KitEvent event{4};
    event[7] = static_cast<std::uint8_t>(target << 2 | defence << 4);
    event[8] = 1;
    event[11] = harm;
    return event;
}

void the_kits_damage_event_weighs_its_defence(const std::filesystem::path &kit)
{
    constexpr unsigned all = 0, current = 1;

    struct Defence
    {
        unsigned number{};
        int on_20{}, on_1{};
        std::string_view what;
    };

    // An attack's 20 hits and its 1 misses whatever its THAC0.
    for (const auto &defence :
         {Defence{0, full, full, "no defence"}, Defence{1, half, full, "a save for half"},
          Defence{2, none, full, "a save for none"}, Defence{3, full, none, "an attack roll"}})
    {
        const std::string what(defence.what);
        const auto party = new_party(kit_game);
        const auto before = hit_points(*party);
        load_dice(*party, {natural_20, natural_1, natural_20});
        play_kit_event(kit, party, kit_damage(all, defence.number));
        check(lost_since(before, *party) == HitPoints{defence.on_20, defence.on_1, defence.on_20},
              "The kit's damage to all with " + what);

        const auto one = new_party(kit_game);
        one->select(PartySlot{2});
        load_dice(*one, {natural_1});
        play_kit_event(kit, one, kit_damage(current, defence.number));
        check(lost_since(before, *one) == HitPoints{0, 0, defence.on_1},
              "The kit's damage to the current member with " + what);
    }
}

// Kind 13: monster byte 8 joins with byte 9's percent of its Hit Points, at
// least 1.
void the_kits_npc_joins_wounded(const std::filesystem::path &kit)
{
    for (const int percent : {100, 50, 1, 0})
    {
        KitEvent event{13};
        event[8] = 0x70;
        event[9] = static_cast<std::uint8_t>(percent);
        const auto party = new_party(kit_game);
        play_kit_event(kit, party, event);
        const auto newcomer = id_at(*party, 6);
        check(static_cast<bool>(newcomer), "The NPC joins");
        const int most = party->hit_point_maximum(newcomer);
        check(most > 2 &&
                  party->member(newcomer).vitals.hit_points == std::max(most * percent / 100, 1),
              "The NPC joins with " + std::to_string(percent) + "% of its Hit Points");
    }
}
} // namespace

int main()
{
    try
    {
        harm_to_the_whole_party_weighs_each_save();
        harm_to_the_chosen_member_weighs_its_save();
        harm_to_a_random_member_weighs_its_save();
        harm_without_a_save_always_lands();
        a_save_uses_its_category_and_modifier();
        attacks_need_to_hit();
        harm_adds_its_dice_and_bonus();
        the_party_shares_one_roll();
        harm_fells_at_0_and_kills_at_10_below();
        death_knights_harm_defeats_a_fallen_party();
        gateways_wish_heals_and_says_so();
        dark_queens_script_drains_a_level();
        dark_queens_drain_kills_at_the_last_level();
        treasures_script_repairs_the_party();
        a_difficulty_changes_the_foes_to_hit();
        if (const auto kit = test::installed_game_folder(kit_game); ua::is_kit_folder(kit))
        {
            the_kits_damage_event_weighs_its_defence(kit);
            the_kits_npc_joins_wounded(kit);
        }
        else
        {
            std::cout << "Left out: the construction kit's events, whose files are not here.\n";
        }
        std::cout << "Script effects do what the original games' do.\n";
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
