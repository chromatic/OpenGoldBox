// What an event does to the party under the original rules: a script's DAMAGE
// in each of its forms, its level drain, heal and repair (PROGRAM 3, 12h and
// 5), the effects an NPC it adds brings, Unlimited Adventures' damage and NPC
// events, and the to-hit a difficulty gives the party's foes; and what DAMAGE
// does under the SRD rules. Each script is a few bytes made here, so no game's
// files are needed; only the NPCs, read from their games' records, the kit's
// events, which a session reads from the kit's own area template, and the list
// of the games' own DAMAGE calls wait for installed games.
// The numbers are those of each game's EclDamage and EclProgram (eclvm.pas;
// Dark Queen's eclcmds.c and eclrun.c).
#include "opengold/campaign_encounter.h"
#include "opengold/campaign_party.h"
#include "opengold/campaign_save.h"
#include "opengold/character_creator.h"
#include "opengold/creature_catalog.h"
#include "opengold/dice.h"
#include "opengold/ecl_machine.h"
#include "opengold/original.h"
#include "opengold/original_combat.h"
#include "opengold/original_content.h"
#include "opengold/srd5.h"
#include "opengold/ua_design.h"
#include "opengold/ua_session.h"
#include "dark_queen_rules.h"
#include "installed_games.h"
#include "original_creation_support.h"
#include "script_damage.h"
#include "test_support.h"
#include "tour_access.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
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
Party new_party(original::Content content, const std::array<std::string, 3> &races)
{
    const auto game = content.game;
    auto party =
        std::make_shared<CampaignParty>(original::rules_module(std::move(content)),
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

Party new_party(original::Content content)
{
    const std::string human = krynn_game(content.game) ? "krynn_human" : "human";
    return new_party(std::move(content), {human, human, human});
}

Party new_party(GoldBoxGame game)
{
    return new_party(original::Content{{}, {}, game});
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

// Where an event stands: in this script, at this address or, at 0, the first
// one free.
struct Place
{
    unsigned script = 4;
    std::uint16_t address{};
};

// Runs `body` as an event of `game`'s script on `party`, the member at
// `selected` current, until it waits or ends. ADD NPC reads `creatures`.
por::RolfTourSession run_script(const Party &party, GoldBoxGame game, const Bytes &body,
                                unsigned selected = 0,
                                std::shared_ptr<const por::CreatureCatalog> creatures = {},
                                Place place = {})
{
    const auto script = place.script;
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
    const std::uint32_t event = place.address ? place.address : idle + 1;
    bytes.resize(memory.record_header_size + (event - memory.origin));
    bytes.insert(bytes.end(), body.begin(), body.end());
    const auto program = std::make_shared<const por::EclProgram>(
        por::EclProgram::decode(bytes, "script effect test", game));
    auto resources = std::make_shared<por::PhlanResources>();
    resources->programs[script] = program;
    resources->creatures = std::move(creatures);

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
    TourAccess::run_from(session, script, event);
    settle();
    check(session.snapshot().phase != TourPhase::faulted,
          std::string(game_title(game)) + " plays the script: " + session.snapshot().diagnostic);
    return session;
}

struct Damage
{
    unsigned attack{}, dice{}, sides{}, bonus{}, value{};
};

constexpr std::uint8_t damage_opcode = 46;

por::RolfTourSession run_damage(const Party &party, GoldBoxGame game, const Damage &damage,
                                unsigned selected = 0, Place place = {})
{
    Bytes body{damage_opcode};
    for (const auto operand :
         {damage.attack, damage.dice, damage.sides, damage.bonus, damage.value})
    {
        body.insert(body.end(), {0, static_cast<std::uint8_t>(operand)});
    }
    body.push_back(0);
    return run_script(party, game, body, selected, {}, place);
}

// The games a new campaign can play under the SRD rules.
constexpr std::array srd_games{pool,      curse,         secret,    gateway,
                               champions, death_knights, treasures, darkness};

// A lone fighter of `race` made under the SRD rules.
Party new_srd_party(const std::string &race)
{
    auto party =
        std::make_shared<CampaignParty>(srd5::load(std::filesystem::path(OPENGOLD_SOURCE_DIR) /
                                                   "data/rules/srd-5.2.1/combat.rules"),
                                        srd5::character_rules());
    CharacterCreator creator(party->character_rules(), 42);
    creator.select(rules::CreationField::race, race);
    creator.select(rules::CreationField::character_class, "fighter");
    creator.roll();
    creator.name("Fighter");
    for (unsigned score = 0; score < 6; ++score)
    {
        creator.assign_roll(score, static_cast<rules::Ability>(score));
    }
    (void)party->add_pc(Character(creator.rules(), creator.draft(), creator.appearance()));
    return party;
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
        const auto event =
            run_damage(party, form.game, {special | whole_party | form.flags, 0, 0, harm, 0});
        check(lost_since(before, *party) ==
                  HitPoints{form.when_saved, form.when_failed, form.when_saved},
              describe(form, "the party"));
        const auto &rolls = event.snapshot().exploration_rolls;
        if (form.flags == 0)
        {
            check(rolls.size() == 3,
                  describe(form, "the party") + " names each member's rolled save");
        }
        if (rolls.size() == 3)
        {
            const auto failed = rules::english(rolls[1]);
            check(failed.find("Paralysis, Poison or Death saving throw: d20 1, modifier ") !=
                          std::string::npos &&
                      failed.ends_with("failure.") &&
                      rules::english(rolls[0]).ends_with("success."),
                  "An original hazard reports exact dice and outcomes, including a failed save");
        }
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

// Under the SRD rules each of the original's saves is rolled with an ability
// (MENDOR-1), against 13.
void an_srd_member_saves_with_the_categorys_ability()
{
    using rules::Ability;
    static constexpr std::array abilities{Ability::constitution, Ability::constitution,
                                          Ability::dexterity, Ability::dexterity, Ability::wisdom};
    constexpr int difficulty = 13;
    // The games whose scripts ask the chosen member for a save.
    for (const auto game : {curse, champions, death_knights, treasures, darkness})
    {
        const auto party = new_srd_party("human");
        const auto healthy = party->member(id_at(*party, 0)).vitals;
        const auto bonus = [&](Ability ability)
        {
            return party->saving_throw_bonus(id_at(*party, 0), ability).value();
        };
        check(bonus(Ability::constitution) != bonus(Ability::dexterity) &&
                  bonus(Ability::wisdom) != bonus(Ability::dexterity),
              "The fighter's saves tell the abilities apart");
        for (unsigned category = 0; category < abilities.size(); ++category)
        {
            for (int face = 1; face <= 20; ++face)
            {
                set_vitals(*party, 0, healthy);
                load_dice(*party, {{20, face}});
                const auto event =
                    run_damage(party, game, {special, 0, 0, harm, chosen | (category + 1)});
                const int lost =
                    healthy.hit_points - party->member(id_at(*party, 0)).vitals.hit_points;
                const bool saves = face + bonus(abilities.at(category)) >= difficulty;
                const auto &rolls = event.snapshot().exploration_rolls;
                check(rolls.size() == 1 &&
                          rules::english(rolls.front())
                                  .find("d20 " + std::to_string(face) + ", modifier " +
                                        std::to_string(bonus(abilities.at(category))) + ", total " +
                                        std::to_string(face + bonus(abilities.at(category))) +
                                        " vs 13") != std::string::npos &&
                          rules::english(rolls.front()).ends_with(saves ? "success." : "failure."),
                      "The SRD hazard reports the actual die, ability modifier, total and outcome");
                check(lost == (saves ? none : full),
                      std::string(game_title(game)) + "'s save " + std::to_string(category) +
                          " on a " + std::to_string(face) + " costs " + std::to_string(lost));
            }
        }
    }
}

// A script's harm has the damage type of its story: a dwarf resists each
// game's poison gas, drink or food, and no call stops the story.
void an_srd_dwarf_resists_a_scripts_poison()
{
    struct Poison
    {
        GoldBoxGame game;
        Place place;
    };

    for (const auto &[game, place] :
         {Poison{pool, {14, 0x9ADD}}, Poison{curse, {33, 0x8E1B}}, Poison{secret, {51, 0x9752}},
          Poison{champions, {81, 0x8979}}, Poison{death_knights, {66, 0x87CE}},
          Poison{darkness, {82, 0x8F9D}}})
    {
        const auto lost = [&](const std::string &race, Place where)
        {
            const auto party = new_srd_party(race);
            const int before = party->member(id_at(*party, 0)).vitals.hit_points;
            (void)run_damage(party, game, {special | whole_party | no_save, 0, 0, harm, 0}, 0,
                             where);
            return before - party->member(id_at(*party, 0)).vitals.hit_points;
        };
        const std::string title{game_title(game)};
        check(lost("human", place) == full, title + "'s poison harms a human in full");
        check(lost("dwarf", place) == half, title + "'s poison harms a dwarf by half");
        check(lost("dwarf", {}) == full, title + "'s plain blow harms a dwarf in full");
    }
}

// Every blow the games' own scripts deal a member is on the list that gives
// it a damage type.
void the_games_scripts_harm_is_listed()
{
    for (const auto game : srd_games)
    {
        const auto folder = test::installed_game_folder(game);
        if (folder.empty())
        {
            std::cout << "Left out: the DAMAGE calls of " << game_title(game)
                      << ", whose files are not here.\n";
            continue;
        }
        const auto catalog = por::EclCatalog::load(folder, game);
        for (const auto &[id, program] : catalog.all())
        {
            for (const auto &instruction : por::walk_reachable(*program).instructions)
            {
                if (instruction.opcode != damage_opcode)
                {
                    continue;
                }
                const auto &attack = instruction.operands.at(0);
                const bool volley = attack.tag == 0 && !(attack.value & special);
                check(volley || por::listed_damage(game, id.record, instruction.address),
                      std::string(game_title(game)) + "'s DAMAGE at " +
                          std::to_string(instruction.address) + " of script " +
                          std::to_string(id.record) + " has a damage type");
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

// One roll serves the whole party, made before EclDamage's loop; Secret's
// loop rolls for each member (eclvm.pas).
void only_secret_rolls_for_each_member()
{
    for (const auto game : damage_games)
    {
        const auto party = new_party(game);
        const auto before = hit_points(*party);
        load_dice(*party, {{6, 4}, {6, 2}, {6, 1}});
        (void)run_damage(party, game, {special | whole_party | no_save, 1, 6, 0, 0});
        HitPoints expected{4, 4, 4};
        if (game == secret)
        {
            expected = {4, 2, 1};
        }
        check(lost_since(before, *party) == expected,
              std::string(game_title(game)) + "'s party takes its rolls");
    }
}

// The shared roll comes before the saves, and each member who saves takes half
// of it.
void a_save_halves_the_shared_roll()
{
    for (const auto game : {death_knights, treasures, darkness})
    {
        const auto party = new_party(game);
        const auto before = hit_points(*party);
        load_dice(*party, {{6, 5}, natural_20, natural_1, natural_20});
        (void)run_damage(party, game, {special | whole_party | hurts_on_save, 1, 6, 0, 0});
        check(lost_since(before, *party) == HitPoints{2, 5, 2},
              std::string(game_title(game)) + "'s members who save take half of the one roll");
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

// The games up to Gateway harm a member who is down, and 10 more kill
// (EclInflictDamage passes over only the dead, and in Secret statues); the
// 256-color games pass over anyone out of play.
void further_harm_kills_the_fallen_in_the_early_games()
{
    constexpr unsigned lethal = 10;
    for (const auto game : damage_games)
    {
        const std::string title(game_title(game));
        const bool passed_over = vga_engine(game);
        const auto party = new_party(game);
        rules::VitalState statue{0, false, {}, {}};
        statue.description = original::stoned_description;
        set_vitals(*party, 0, {0, false, {}, {}});
        set_vitals(*party, 1, statue);
        (void)run_damage(party, game, {special | whole_party | no_save, 0, 0, lethal, 0});
        check(party->member(id_at(*party, 0)).vitals.dead == !passed_over,
              title + (passed_over ? "'s fallen member is passed over" : "'s fallen member dies"));
        const bool spares_statues = passed_over || game == secret;
        const auto &struck = party->member(id_at(*party, 1)).vitals;
        check(struck.dead == !spares_statues &&
                  (struck.description == original::stoned_description) == spares_statues,
              title + (spares_statues ? "'s statue is spared" : "'s statue is destroyed"));
    }
}

// A random member is any of the party, so harm that finds a dead one is spent.
void random_harm_may_find_the_dead()
{
    for (const auto game : damage_games)
    {
        const std::string title(game_title(game));
        const auto party = new_party(game);
        set_vitals(*party, 0, {0, true, {}, {}});
        const auto before = hit_points(*party);
        load_dice(*party, {{3, 1}, natural_1});
        (void)run_damage(party, game, {special, 0, 0, harm, 0});
        check(lost_since(before, *party) == HitPoints{0, 0, 0},
              title + "'s harm to a random member is spent on the dead one");

        constexpr unsigned always = 100;
        load_dice(*party, {{3, 1}, {3, 2}, natural_20});
        (void)run_damage(party, game, {2, 0, 0, harm, always});
        check(lost_since(before, *party) == HitPoints{0, full, 0},
              title + "'s second attack follows one on the dead");
    }
}

// Every game's DAMAGE ends the game when it leaves no one standing
// (partyDefeated).
void harm_defeats_a_fallen_party()
{
    constexpr unsigned lethal = 250;
    for (const auto game : damage_games)
    {
        const std::string title(game_title(game));
        const auto party = new_party(game);
        const auto lost =
            run_damage(party, game, {special | whole_party | no_save, 0, 0, lethal, 0});
        check(hit_points(*party) == HitPoints{0, 0, 0} &&
                  lost.snapshot().phase == TourPhase::defeated,
              title + "'s party with no one left standing is defeated");

        const auto survivors = new_party(game);
        const auto goes_on = run_damage(survivors, game, {special, 0, 0, lethal, chosen});
        check(survivors->member(id_at(*survivors, 0)).vitals.dead &&
                  goes_on.snapshot().phase == TourPhase::awaiting_continue,
              title + "'s party goes on while a member stands");
    }
}

// PROGRAM 3 is the party's defeat in Curse and Gateway, whoever stands
// (EclProgram, partyDefeated). It is another service in Treasures and Dark
// Queen, and none in the other games, whose scripts go on.
void program_3_defeats_the_party_in_curse_and_gateway()
{
    const Bytes defeat{56, 0, 3, 0};
    for (const auto game : {curse, gateway, pool, secret, champions, death_knights, darkness})
    {
        const auto party = new_party(game);
        const auto before = hit_points(*party);
        const auto session = run_script(party, game, defeat);
        const bool ends = game == curse || game == gateway;
        check(session.snapshot().phase == (ends ? TourPhase::defeated : TourPhase::completed) &&
                  hit_points(*party) == before,
              std::string(game_title(game)) + "'s PROGRAM 3 " +
                  (ends ? "defeats the party" : "does nothing"));
    }
}

// Gateway's dice operand with 80h names the current member in place of a random
// one (EclDamage's fromCur): its fall (ECL2:2 0x88B4) is one attack of 1d1+1
// on the climber, which only a natural 1 misses.
void gateways_fall_hurts_the_climber()
{
    constexpr unsigned climber = 1, from_current = 0x80;
    const Damage fall{1, from_current | 1, 1, 1, 100};
    const auto party = new_party(gateway);
    const auto before = hit_points(*party);
    load_dice(*party, {natural_20});
    (void)run_damage(party, gateway, fall, climber);
    check(lost_since(before, *party) == HitPoints{0, 2, 0}, "The climber alone takes 2");

    const auto lucky = new_party(gateway);
    load_dice(*lucky, {natural_1});
    (void)run_damage(lucky, gateway, fall, climber);
    check(lost_since(before, *lucky) == HitPoints{0, 0, 0}, "A natural 1 breaks the fall");
}

// PROGRAM 12h, the wish Krevish saved: every member is up and at full Hit
// Points, the dead too (HealPartyForProgram), and the script's next test is
// equal when it helped anyone.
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

    set_vitals(*party, 2, {0, true, {}, {}});
    const auto raised = run_script(party, gateway, wish);
    check(!party->member(id_at(*party, 2)).vitals.dead && hit_points(*party) == whole &&
              raised.script_variable(por::EclAddress{answer}) == healed,
          "The dead member is up at full Hit Points, and the script hears so");
}

// How often a member carries an effect: those its race, classes and gear give
// it and those kept from its record.
std::ptrdiff_t times_carried(const CampaignParty &party, MemberId id, int code, GoldBoxGame game)
{
    auto effects = original::Combatant::decode(party.profile(id).data, game)->effects;
    std::ranges::copy(original::carried_state(party.member(id).vitals.resources, game).conditions,
                      std::back_inserter(effects));
    return std::ranges::count(effects, original::canonical_effect(code, game),
                              &original::Effect::code);
}

// An NPC a script adds keeps the effects its record holds (LoadCreatureData),
// each once: Silk's cloak gives her one that her record holds too.
void npcs_join_with_their_records_effects()
{
    struct Newcomer
    {
        GoldBoxGame game{};
        std::uint8_t bank{}, record{};
        std::string_view name;
    };

    for (const auto &[game, bank, record, name] :
         {Newcomer{curse, 3, 22, "ALIAS"}, Newcomer{curse, 3, 23, "DRAGONBAIT"},
          Newcomer{secret, 1, 78, "SIR DERIC"}, Newcomer{dark_queen, 1, 118, "ELGYNORA"},
          Newcomer{treasures, 1, 109, "GAUHOK"}, Newcomer{darkness, 1, 115, "SILK"}})
    {
        const auto folder = test::installed_game_folder(game);
        if (folder.empty())
        {
            std::cout << "Left out: " << name << ", whose game's files are not here.\n";
            continue;
        }
        const auto creatures =
            std::make_shared<const por::CreatureCatalog>(por::CreatureCatalog::load(folder, game));
        const auto &creature = creatures->find({bank, record})->get();
        check(creature.stored.name == name && !creature.effects.empty(),
              std::string(name) + "'s record holds effects");

        const auto party = new_party(load_original_content(folder, game));
        (void)run_script(party, game, {54, 0, record, 0, 100, 0}, 0, creatures);
        const auto joined = party->state().slots.at(party->state().selected_slot.index);
        check(!party->member(joined).npc_source.empty(), std::string(name) + " joins");
        const auto assets = campaign_asset_identity(folder);
        const auto loaded =
            decode_campaign(encode_campaign(*party, nullptr, assets, game),
                            *party->character_rules(), party->rule_module(), assets, nullptr);
        const auto after_loading = new_party(load_original_content(folder, game));
        after_loading->restore(loaded.party);
        for (const auto &effect : creature.effects)
        {
            const auto carried =
                std::string(name) + " carries effect " + std::to_string(effect.stored.code);
            check(times_carried(*party, joined, effect.stored.code, game) == 1, carried + " once");
            check(times_carried(*after_loading, joined, effect.stored.code, game) == 1,
                  carried + " from a save");
        }
    }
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
rules::VitalState carrying(int code, int points)
{
    const std::array effects{
        original::Effect{original::canonical_effect(code, treasures), 0, 255, false}};
    return {points, false, original::rested_state(effects), {}};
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

    const auto party = new_party(original::Content{{}, {}, treasures}, {"human", "elf", "human"});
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

    // Byte 12 is what the attack adds to its d20, as the kit's editor stores a
    // THAC0: 60 less it (evedit.c, field_load). The sum must top the target's
    // stored Armor Class, 60 less the Armor Class.
    const auto party = new_party(kit_game);
    const auto armor_class =
        original::Combatant::decode(party->profile(id_at(*party, 0)).data)->armor_class;
    auto attack = kit_damage(current, 3);
    attack[12] = static_cast<std::uint8_t>(60 - armor_class - 5);
    for (const auto &[face, expected] : {std::pair{5, none}, std::pair{6, full}})
    {
        const auto one = new_party(kit_game);
        const auto before = hit_points(*one);
        load_dice(*one, {{20, face}});
        play_kit_event(kit, one, attack);
        check(lost_since(before, *one) == HitPoints{expected, 0, 0},
              "The kit's attack that needs a 6 on a roll of " + std::to_string(face));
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

// The NPC keeps the ten effects at the tail of its record (mon_load).
void the_kits_npc_keeps_its_records_effects(const std::filesystem::path &kit)
{
    constexpr std::size_t tail_effects = 0x1AE;
    constexpr std::uint8_t resists_fire = 20, resists_cold = 10;
    KitEvent event{13};
    event[8] = 0x70;
    event[9] = 100;
    const auto files = design_with(kit, event);
    auto record = ua::decode_monster(*files.data("MONST", event[8]))->raw;
    record.at(tail_effects) = resists_fire;
    record.at(tail_effects + 1) = resists_cold;
    const auto altered = files.design() / "MONST112.DAT";
    write_file(altered, Bytes(record.begin(), record.end()));

    const auto party = new_party(kit_game);
    play_kit_event(kit, party, event);
    std::filesystem::remove(altered);
    const auto newcomer = id_at(*party, 6);
    check(static_cast<bool>(newcomer), "The NPC joins");
    for (const auto code : {resists_fire, resists_cold})
    {
        check(times_carried(*party, newcomer, code, kit_game) == 1,
              "The kit's NPC carries effect " + std::to_string(code));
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
        an_srd_member_saves_with_the_categorys_ability();
        an_srd_dwarf_resists_a_scripts_poison();
        the_games_scripts_harm_is_listed();
        attacks_need_to_hit();
        harm_adds_its_dice_and_bonus();
        only_secret_rolls_for_each_member();
        a_save_halves_the_shared_roll();
        harm_fells_at_0_and_kills_at_10_below();
        further_harm_kills_the_fallen_in_the_early_games();
        random_harm_may_find_the_dead();
        harm_defeats_a_fallen_party();
        program_3_defeats_the_party_in_curse_and_gateway();
        gateways_fall_hurts_the_climber();
        gateways_wish_heals_and_says_so();
        npcs_join_with_their_records_effects();
        dark_queens_script_drains_a_level();
        dark_queens_drain_kills_at_the_last_level();
        treasures_script_repairs_the_party();
        a_difficulty_changes_the_foes_to_hit();
        if (const auto kit = test::installed_game_folder(kit_game); ua::is_kit_folder(kit))
        {
            the_kits_damage_event_weighs_its_defence(kit);
            the_kits_npc_joins_wounded(kit);
            the_kits_npc_keeps_its_records_effects(kit);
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
