// The original rules' character sheet (character_sheet_model.h, issue 862):
// the numbers Pool of Radiance's rules give the issue's illustrated
// character, each section's agreement with what a fight and a hall use, and
// that reading a sheet changes nothing.
#include "character_sheet_model.h"
#include "game_rules.h"
#include "installed_games.h"
#include "opengold/campaign_save.h"
#include "opengold/original_rules.h"
#include "opengold/sheet_display.h"
#include "sheet_fixture.h"
#include "test_support.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>

using namespace opengold;
using namespace presentation::character_sheet;
using opengold::rules::english;
using opengold::test::check;
using opengold::test::SheetCharacter;
using presentation::creation_sheet::Effect;

namespace
{
RulesFiles files_of(GoldBoxGame game)
{
    return {std::filesystem::path(OPENGOLD_SOURCE_DIR) / "data/rules/srd-5.2.1/combat.rules",
            test::installed_game_folder(game),
            game,
            {}};
}

const RulesFiles pool_files = files_of(GoldBoxGame::pool_of_radiance);
const GameRules original_rules{GameRules::Set::original, original::default_aging};

std::vector<por::ItemTemplate> pool_items()
{
    std::ifstream file(pool_files.original_game / "ITEMS", std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(file), {}};
    return *por::decode_item_templates(bytes);
}

std::shared_ptr<CampaignParty> pool_party()
{
    return new_campaign_party(original_rules, pool_files);
}

std::string value_of(const std::vector<Fact> &facts, std::string_view label)
{
    for (const auto &fact : facts)
    {
        if (english(fact.label) == label)
        {
            return english(fact.value);
        }
    }
    return {};
}

const AbilityRow &ability(const CharacterSheet &sheet, std::string_view name)
{
    for (const auto &row : sheet.abilities)
    {
        if (english(row.name) == name)
        {
            return row;
        }
    }
    throw std::runtime_error("The sheet has no such ability");
}

int roll_against(const CharacterSheet &sheet, int armor_class)
{
    for (const auto &entry : sheet.attack.chart)
    {
        if (entry.armor_class == armor_class)
        {
            return entry.roll;
        }
    }
    throw std::runtime_error("The chart has no such Armor Class");
}

std::string joined(const std::vector<Message> &messages)
{
    std::string text;
    for (const auto &message : messages)
    {
        text += (text.empty() ? "" : " ") + english(message);
    }
    return text;
}

std::string weapon_text(const WeaponLine &line)
{
    return joined({line.name, line.status, line.attacks, line.to_hit, line.damage_bonus, line.thac0,
                   line.small_medium, line.large});
}

const rules::SheetDisplayRules &display(const CampaignParty &party)
{
    return *party.rule_module().sheet_display();
}

// A fighter of a race, level and scores, with this much experience.
SheetCharacter fighter(original::Race race, int level, unsigned experience)
{
    SheetCharacter wanted;
    wanted.race = race;
    wanted.levels[static_cast<std::size_t>(original::ClassSlot::fighter)] = level;
    wanted.scores = {16, 12, 12, 10, 10, 10};
    wanted.experience = experience;
    return wanted;
}

// The issue's acceptance numbers for Mira, each against the rules' data.
void the_illustrated_character()
{
    auto party = pool_party();
    const auto types = pool_items();
    const auto id = test::add_mira(*party, types);
    const auto &member = party->member(id);
    const auto sheet = member_sheet(*party, member);

    check(sheet.name == "Mira Nightfall" &&
              joined(sheet.identity) == "Elf Female Age 180 Chaotic Good",
          "The identity is the name, race, sex, age and alignment: " + joined(sheet.identity));

    // Leather armor is Armor Class 8, Dexterity 18 takes 4 off, and the sum
    // is the Armor Class the fight uses.
    const auto parts =
        display(*party).armor_class_parts(member.character.sheet(), party->readied_gear(id));
    check(parts.armor == 8 && parts.dexterity == -4 && parts.shield == 0 && parts.ring == 0 &&
              parts.other_items == 0 && !parts.shield_item && parts.armor_item &&
              parts.armor_class == 4,
          "Leather armor's 8 with Dexterity's -4 is Armor Class 4");
    check(parts.armor_class == party->profile(id).armor_class,
          "The parts sum to the combat profile's Armor Class");
    check(sheet.defense.parts.size() == 2 && english(sheet.defense.parts[0].value) == "8" &&
              english(sheet.defense.parts[1].label) == "Dexterity" &&
              english(sheet.defense.parts[1].value) == "-4" &&
              sheet.defense.parts[1].effect == Effect::helps &&
              english(sheet.defense.armor_class) == "4" &&
              english(sheet.defense.shield_state) == "No shield" &&
              value_of(sheet.glance, "Armor Class") == "4",
          "The sheet explains Armor Class 4 and says no shield is readied");

    // Base THAC0 17 with the elf's +1 and the sword's +1 is 15, each once.
    const auto attack =
        display(*party).attack_display(member.character.sheet(), party->readied_gear(id));
    check(attack.base_thac0 == 17 && attack.thac0 == 15 && attack.hit_bonuses.size() == 2 &&
              attack.hit_bonuses[0].source == rules::AttackBonusSource::race_weapon_skill &&
              attack.hit_bonuses[0].amount == 1 &&
              attack.hit_bonuses[1].source == rules::AttackBonusSource::enchantment &&
              attack.hit_bonuses[1].amount == 1,
          "Base THAC0 17 with two +1 bonuses is 15");
    check(original::Combatant::decode(party->profile(id).data)->thac0 == attack.thac0,
          "The readied THAC0 is the combat profile's");
    check(joined(sheet.attack.thac0_terms) ==
                  "Base 17 - 1 for elven sword skill - 1 for enchantment = 15" &&
              value_of(sheet.glance, "THAC0") == "15",
          "The sheet explains the THAC0: " + joined(sheet.attack.thac0_terms));
    check(sheet.attack.chart.size() == 21 && sheet.attack.chart.front().armor_class == 10 &&
              sheet.attack.chart.back().armor_class == -10 && roll_against(sheet, 10) == 5 &&
              roll_against(sheet, 0) == 15 && roll_against(sheet, -5) == 20 &&
              roll_against(sheet, -10) == 20,
          "The chart needs 5 against AC 10, 15 against AC 0 and 20 against AC -10");
    for (const auto &entry : sheet.attack.chart)
    {
        check(original::attack_hits(entry.roll, attack.thac0, entry.armor_class, 0) &&
                  (entry.roll == 2 ||
                   !original::attack_hits(entry.roll - 1, attack.thac0, entry.armor_class, 0)),
              "Each roll of the chart is the lowest that hits under the game's rule");
    }

    check(english(sheet.advancement.experience) == "11,250 XP per class" &&
              sheet.advancement.lines.size() == 3,
          "The shared experience shows once: " + english(sheet.advancement.experience));
    const std::array<std::array<std::string_view, 4>, 3> expected{
        {{"Fighter", "4", "18,001", "6,751"},
         {"Magic-User", "4", "22,501", "11,251"},
         {"Thief", "5", "20,001", "8,751"}}};
    for (std::size_t at = 0; at < expected.size(); ++at)
    {
        const auto &line = sheet.advancement.lines[at];
        check(english(line.class_name) == expected[at][0] &&
                  english(line.level) == expected[at][1] &&
                  english(line.next_level_experience) == expected[at][2] &&
                  english(line.experience_needed) == expected[at][3] && !line.ready,
              "Fighter 4, magic-user 4 and thief 5 need 6,751, 11,251 and 8,751 more");
    }

    check(value_of(ability(sheet, "Strength").columns, "Melee hit") == "0" &&
              ability(sheet, "Strength").columns[0].effect == Effect::plain &&
              value_of(ability(sheet, "Strength").columns, "Damage") == "+1" &&
              value_of(ability(sheet, "Strength").columns, "Load allowance") == "+35 lb" &&
              value_of(ability(sheet, "Dexterity").columns, "Missile hit") == "+3" &&
              value_of(ability(sheet, "Dexterity").columns, "Initiative") == "+3" &&
              value_of(ability(sheet, "Dexterity").columns, "Armor Class") == "-4" &&
              ability(sheet, "Dexterity").columns[2].effect == Effect::helps &&
              value_of(ability(sheet, "Constitution").columns, "Hit point bonus") == "0" &&
              ability(sheet, "Intelligence").columns.empty() &&
              ability(sheet, "Wisdom").columns.empty() &&
              value_of(ability(sheet, "Charisma").columns, "Parley (leader)") == "+25",
          "Each score carries the effects the game applies, a real zero as 0");

    const std::array<std::array<std::string_view, 4>, 5> saves{
        {{"Paralysis, poison or death", "12", "0", "12"},
         {"Rod, staff or wand", "11", "0", "11"},
         {"Petrification or polymorph", "11", "0", "11"},
         {"Breath weapon", "15", "0", "15"},
         {"Spells", "12", "0", "12"}}};
    for (std::size_t at = 0; at < saves.size(); ++at)
    {
        const auto &line = sheet.saving_throws[at];
        check(english(line.name) == saves[at][0] && english(line.base) == saves[at][1] &&
                  english(line.modifier) == saves[at][2] && english(line.target) == saves[at][3],
              "The saving throws read in the sheet's order");
    }

    check(sheet.weapons.lines.size() == 3 &&
              weapon_text(sheet.weapons.lines[0]) ==
                  "Short sword Readied 1 +2 +2 15 1d6 + 2 1d8 + 2" &&
              weapon_text(sheet.weapons.lines[1]) ==
                  "Long sword Carried 1 +1 +1 16 1d8 + 1 1d12 + 1" &&
              weapon_text(sheet.weapons.lines[2]) == "Dagger Carried 1 0 +1 17 1d4 + 1 1d3 + 1" &&
              sheet.weapons.lines[0].readied && !sheet.weapons.lines[1].readied,
          "The readied sword and the two carried weapons: " + weapon_text(sheet.weapons.lines[0]) +
              "; " + weapon_text(sheet.weapons.lines[1]) + "; " +
              weapon_text(sheet.weapons.lines[2]));
    check(english(sheet.weapons.title) == "Melee weapons" && !sheet.weapons.shows_range &&
              english(sheet.weapons.note) ==
                  "Damage rolls include the weapon bonus and +1 from Strength",
          "The weapons are melee weapons and the note names Strength's damage");

    const std::array<std::string_view, 8> chances{"65%", "52%", "45%", "55%",
                                                  "51%", "25%", "90%", "25%"};
    check(sheet.thief_skills.size() == 8, "A thief shows its eight skills");
    for (std::size_t at = 0; at < chances.size(); ++at)
    {
        check(english(sheet.thief_skills[at].value) == chances[at], "Each thief skill's chance");
    }

    check(sheet.spells.size() == 1 && english(sheet.spells[0].title) == "Magic-user spells" &&
              sheet.spells[0].levels.size() == 2,
          "A magic-user of level 4 casts two spell levels and no others are listed");
    const auto &first = sheet.spells[0].levels[0], &second = sheet.spells[0].levels[1];
    check(english(first.level) == "1st" && english(first.slots) == "3 / 3" &&
              first.spells.size() == 2 && english(first.spells[0].name) == "Magic Missile" &&
              english(first.spells[0].copies) == "2" && english(first.spells[1].name) == "Sleep" &&
              english(first.spells[1].copies) == "1",
          "Two Magic Missiles and a Sleep fill the three first-level slots");
    check(english(second.level) == "2nd" && english(second.slots) == "2 / 2" &&
              second.spells.size() == 2 && english(second.spells[0].name) == "Mirror Image" &&
              english(second.spells[1].name) == "Stinking Cloud",
          "Mirror Image and Stinking Cloud fill the two second-level slots");
    check(sheet.hit_points.current == 24 && sheet.hit_points.maximum == 24 &&
              value_of(sheet.glance, "Movement") == "12" &&
              value_of(sheet.glance, "Party funds") == "0 gp" && sheet.conditions.empty() &&
              sheet.campaign.empty(),
          "Hit Points, movement and the party's funds; no campaign details in Pool of Radiance");
}

// Reading the sheet, with its comparison of the carried weapons, leaves the
// character, its equipment, the party's order and the save as they were.
void reading_a_sheet_changes_nothing()
{
    auto party = pool_party();
    const auto types = pool_items();
    party->add_pc(test::sheet_character(*party, fighter(original::Race::human, 1, 0)));
    const auto id = test::add_mira(*party, types);
    const auto save = [&]
    {
        return encode_campaign(*party, nullptr, {});
    };
    const auto before = save();
    const auto equipped = party->member(id).equipped;
    const auto items =
        std::vector<InventoryItem>(party->member(id).character.inventory().items().begin(),
                                   party->member(id).character.inventory().items().end());
    const auto slots = party->state().slots;
    const auto leader = party->leader();
    for (int reading = 0; reading < 3; ++reading)
    {
        const auto sheet = member_sheet(*party, party->member(id));
        check(sheet.weapons.lines.size() == 3, "Each reading compares the carried weapons");
    }
    const auto &after_items = party->member(id).character.inventory().items();
    check(party->member(id).equipped == equipped && std::ranges::equal(after_items, items) &&
              party->state().slots == slots && party->leader() == leader,
          "The equipment, the inventory and the party's order are unchanged");
    check(save() == before, "The save is byte for byte what it was");
}

// The five saving throws of a single-class fighter, whose wand and
// petrification numbers differ, each by its meaning and not its stored
// place; Wisdom alone changes none.
void saving_throws_by_meaning()
{
    auto party = pool_party();
    const auto id =
        party->add_pc(test::sheet_character(*party, fighter(original::Race::human, 1, 0)));
    const auto &sheet = party->member(id).character.sheet();
    const auto &stored = sheet.original->saving_throws;
    using original::Save;
    const auto at = [&](Save save)
    {
        return stored[static_cast<std::size_t>(save)];
    };
    check(at(Save::rod_staff_wand) != at(Save::petrification_polymorph),
          "A fighter's wand and petrification saves differ");
    const auto rows = display(*party).saving_throws(sheet, {}, party->member(id).vitals);
    const std::array expected{at(Save::paralysis_poison_death), at(Save::rod_staff_wand),
                              at(Save::petrification_polymorph), at(Save::breath_weapon),
                              at(Save::spell)};
    for (std::size_t row = 0; row < rows.size(); ++row)
    {
        check(static_cast<std::size_t>(rows[row].kind) == row && rows[row].base == expected[row] &&
                  rows[row].roll_bonus == 0 && rows[row].target == expected[row],
              "Each save is its own number: " + std::to_string(row));
    }
    const auto shown = member_sheet(*party, party->member(id));
    check(english(shown.saving_throws[1].name) == "Rod, staff or wand" &&
              english(shown.saving_throws[1].target) == std::to_string(at(Save::rod_staff_wand)) &&
              english(shown.saving_throws[2].name) == "Petrification or polymorph" &&
              english(shown.saving_throws[2].target) ==
                  std::to_string(at(Save::petrification_polymorph)),
          "The sheet's wand and petrification rows are not transposed");

    auto wise = fighter(original::Race::human, 1, 0);
    wise.scores[4] = 18;
    auto dull = wise;
    dull.scores[4] = 6;
    const auto wise_rows =
        display(*party).saving_throws(test::sheet_character(*party, wise).sheet(), {}, {});
    const auto dull_rows =
        display(*party).saving_throws(test::sheet_character(*party, dull).sheet(), {}, {});
    for (std::size_t row = 0; row < wise_rows.size(); ++row)
    {
        check(wise_rows[row].base == dull_rows[row].base &&
                  wise_rows[row].roll_bonus == dull_rows[row].roll_bonus &&
                  wise_rows[row].target == dull_rows[row].target,
              "Wisdom alone changes no saving throw");
    }
    const auto wise_sheet =
        character_sheet(party->rule_module(), test::sheet_character(*party, wise));
    check(ability(wise_sheet, "Wisdom").columns.empty(),
          "A fighter's Wisdom shows no adjustment at all");
}

// A dwarf's Constitution helps against poison, wands and spells as the
// fight counts it, and against nothing else.
void a_real_saving_throw_modifier()
{
    auto party = pool_party();
    auto wanted = fighter(original::Race::dwarf, 1, 0);
    wanted.scores[2] = 16; // Constitution 14 to 17 adds 4 to the die.
    const auto id = party->add_pc(test::sheet_character(*party, wanted));
    const auto sheet = member_sheet(*party, party->member(id));
    const std::array<bool, 5> helped{true, true, false, false, true};
    for (std::size_t row = 0; row < helped.size(); ++row)
    {
        const auto &line = sheet.saving_throws[row];
        const int base = std::stoi(english(line.base)), target = std::stoi(english(line.target));
        check(helped[row] ? english(line.modifier) == "-4" && target == base - 4 &&
                                line.modifier_effect == Effect::helps
                          : english(line.modifier) == "0" && target == base &&
                                line.modifier_effect == Effect::plain,
              "A dwarf of Constitution 16 saves 4 better against poison, wands and spells: " +
                  english(line.name) + " " + english(line.modifier));
    }
}

// A class at its race's limit, a class with the next level's experience,
// and their agreement with what a hall would train.
void advancement_states()
{
    auto party = pool_party();
    // An elf fighter of Strength 16 stops at level 5 in Pool of Radiance.
    const auto capped =
        party->add_pc(test::sheet_character(*party, fighter(original::Race::elf, 5, 100'000)));
    const auto capped_sheet = member_sheet(*party, party->member(capped));
    check(capped_sheet.advancement.lines.size() == 1 &&
              english(capped_sheet.advancement.lines[0].experience_needed) ==
                  "Race limit reached" &&
              english(capped_sheet.advancement.lines[0].next_level_experience) == "—" &&
              !capped_sheet.advancement.lines[0].ready &&
              english(capped_sheet.advancement.experience) == "100,000 XP",
          "A class at its race's limit says so and names no threshold");
    check(party->rule_module()
              .classes_to_train(party->member(capped).character.sheet(), 100'000)
              .empty(),
          "A hall does not train the capped class either");

    const auto ready =
        party->add_pc(test::sheet_character(*party, fighter(original::Race::human, 1, 2'001)));
    const auto ready_sheet = member_sheet(*party, party->member(ready));
    check(english(ready_sheet.advancement.lines[0].experience_needed) == "Ready to advance" &&
              english(ready_sheet.advancement.lines[0].next_level_experience) == "2,001" &&
              ready_sheet.advancement.lines[0].ready,
          "A class with its next level's experience is ready to advance");
    check(party->rule_module().classes_to_train(party->member(ready).character.sheet(), 2'001) ==
              std::vector<std::string>{"fighter"},
          "A hall trains the ready class");

    const auto short_of =
        party->add_pc(test::sheet_character(*party, fighter(original::Race::human, 1, 2'000)));
    const auto rows = display(*party).advancement(party->member(short_of).character.sheet(), 2'000);
    check(rows.size() == 1 && rows[0].state == rules::AdvancementState::needs_experience &&
              rows[0].experience_needed == 1U,
          "One short of the threshold needs 1 more");
}

// Gateway stops every class at its own level, whatever the race.
void a_game_cap()
{
    const auto files = files_of(GoldBoxGame::gateway_to_the_savage_frontier);
    if (files.original_game.empty())
    {
        std::cout << "Gateway's files are not here; its level cap is not checked.\n";
        return;
    }
    auto party = new_campaign_party(original_rules, files);
    const auto id =
        party->add_pc(test::sheet_character(*party, fighter(original::Race::human, 8, 1'000'000)));
    const auto sheet = member_sheet(*party, party->member(id));
    check(english(sheet.advancement.lines.at(0).experience_needed) == "Level cap reached",
          "Gateway's fighter of level 8 is at the game's cap: " +
              english(sheet.advancement.lines.at(0).experience_needed));
}

// A member with a shield and no weapon, hurt and then dead; exceptional
// Strength; and a character in no party, from its own data only.
void other_states()
{
    auto party = pool_party();
    const auto types = pool_items();
    auto wanted = fighter(original::Race::human, 3, 5'000);
    wanted.scores[0] = 18;
    wanted.hit_points = 30;
    const auto character = test::sheet_character(*party, wanted);
    const auto alone = character_sheet(party->rule_module(), character);
    const auto &own = character.sheet();
    check(alone.hit_points.current == own.hit_points &&
              alone.hit_points.maximum == own.hit_points &&
              value_of(alone.glance, "Money") == std::to_string(own.original->gold) + " gp" &&
              value_of(alone.glance, "Party funds").empty() && alone.conditions.empty(),
          "A character in no party shows its own Hit Points and money, and no party funds");
    check(value_of(alone.glance, "Armor Class") ==
                  std::to_string(party->rule_module().character_profile(own, {}).armor_class) &&
              english(alone.defense.parts[0].label) == "No armor" &&
              english(alone.attack.attack_name) == "Unarmed" && alone.weapons.lines.size() == 1 &&
              english(alone.weapons.lines[0].small_medium).starts_with("1d2"),
          "With nothing readied it has the rules' unarmored Armor Class and bare-handed attack");
    check(english(ability(alone, "Strength").score) ==
              (own.original->exceptional_strength ? "18/" : "18") +
                  (own.original->exceptional_strength
                       ? std::string(own.original->exceptional_strength % 100 < 10 ? "0" : "") +
                             std::to_string(own.original->exceptional_strength % 100)
                       : std::string()),
          "Strength 18 shows its percentile when it has one");
    check(value_of(ability(alone, "Strength").columns, "Experience bonus") == "+10%",
          "A fighter's Strength above 15 earns a tenth more experience");

    const auto id = party->add_pc(character);
    const auto shield = test::give(*party, id, test::sheet_item(types, test::pool_shield));
    party->equip(id, shield, rules::EquipmentOperation::equip);
    party->add_coins(Coin::gold, 42);
    const auto armed = member_sheet(*party, party->member(id));
    const auto parts = display(*party).armor_class_parts(own, party->readied_gear(id));
    check(parts.shield == -1 && parts.shield_item &&
              parts.armor + parts.shield + parts.dexterity + parts.ring + parts.other_items ==
                  parts.armor_class &&
              parts.armor_class == party->profile(id).armor_class,
          "A shield takes 1 off and the parts still sum to the profile's Armor Class");
    check(english(armed.defense.shield_state) == "Shield readied" &&
              english(armed.attack.attack_name) == "Unarmed" &&
              value_of(armed.glance, "Party funds") == "42 gp" &&
              value_of(armed.glance, "Money").empty(),
          "The sheet says the shield is readied, no weapon is, and names the party's funds");

    rules::HazardAttack blow;
    blow.automatic = true;
    blow.damage_bonus = 4;
    (void)party->hazard_attack(id, blow);
    const auto hurt = member_sheet(*party, party->member(id));
    check(hurt.hit_points.current == hurt.hit_points.maximum - 4 && !hurt.hit_points.dead,
          "A hurt member shows its current Hit Points: " + std::to_string(hurt.hit_points.current));
    blow.damage_bonus = 200;
    (void)party->hazard_attack(id, blow);
    const auto dead = member_sheet(*party, party->member(id));
    check(dead.hit_points.dead && !dead.conditions.empty() &&
              english(dead.conditions.front()) == "Dead",
          "A dead member's sheet says so");
}

// For many characters the Armor Class parts sum to the profile's, the
// THAC0's parts to its difference from the base, and a hall trains only
// classes the sheet calls ready.
void the_display_agrees_with_the_engine()
{
    auto party = pool_party();
    using original::Profession;
    using original::Race;
    const std::array professions{Profession::fighter, Profession::thief, Profession::magic_user,
                                 Profession::cleric, Profession::fighter_thief};
    const std::array slots{std::array{2, -1}, std::array{6, -1}, std::array{5, -1},
                           std::array{0, -1}, std::array{2, 6}};
    for (std::size_t at = 0; at < professions.size(); ++at)
    {
        for (const unsigned experience : {0U, 3'000U, 40'000U, 900'000U})
        {
            SheetCharacter wanted;
            wanted.race = Race::dwarf;
            wanted.profession = professions[at];
            wanted.scores = {17, 15, 15, 12, 12, 12};
            wanted.experience = experience;
            for (const int slot : slots[at])
            {
                if (slot >= 0)
                {
                    wanted.levels[static_cast<std::size_t>(slot)] = 2;
                }
            }
            const auto character = test::sheet_character(*party, wanted);
            const auto &sheet = character.sheet();
            const auto &shown = display(*party);
            const auto parts = shown.armor_class_parts(sheet, {});
            check(parts.armor + parts.shield + parts.dexterity + parts.ring + parts.other_items ==
                          parts.armor_class &&
                      parts.armor_class ==
                          party->rule_module().character_profile(sheet, {}).armor_class,
                  "The Armor Class parts sum to the profile's");
            const auto attack = shown.attack_display(sheet, {});
            int bonuses = 0;
            for (const auto &bonus : attack.hit_bonuses)
            {
                bonuses += bonus.amount;
            }
            check(attack.base_thac0 - bonuses == attack.thac0 &&
                      attack.base_thac0 == sheet.original->thac0,
                  "The THAC0's parts sum to its difference from the class's base");
            const auto training = party->rule_module().classes_to_train(sheet, experience);
            const auto rows = shown.advancement(sheet, experience);
            std::vector<std::string> ready;
            for (const auto &row : rows)
            {
                if (row.state == rules::AdvancementState::ready)
                {
                    ready.push_back(row.class_id);
                }
            }
            check(ready == training, "The classes the sheet calls ready are those a hall trains");
        }
    }
}

// A save for the view checks and captures (OPENGOLD_SHEET_FIXTURES names
// the folder): Mira, hurt for 4, leading a human fighter with a shield and a
// long name, with 42 gold in the party's purse.
void write_view_fixture(const std::filesystem::path &folder)
{
    auto party = pool_party();
    const auto types = pool_items();
    const auto mira = test::add_mira(*party, types);
    rules::HazardAttack blow;
    blow.automatic = true;
    blow.damage_bonus = 4;
    (void)party->hazard_attack(mira, blow);
    auto wanted = fighter(original::Race::human, 3, 4'001);
    wanted.name = "Bartholomew Ironhand of Phlan";
    wanted.gender = "Male";
    wanted.scores = {18, 12, 15, 10, 9, 11};
    wanted.hit_points = 27;
    const auto second = party->add_pc(test::sheet_character(*party, wanted));
    const auto shield = test::give(*party, second, test::sheet_item(types, test::pool_shield));
    const auto sword = test::give(*party, second, test::sheet_item(types, test::pool_long_sword));
    party->equip(second, shield, rules::EquipmentOperation::equip);
    party->equip(second, sword, rules::EquipmentOperation::equip);
    party->add_coins(Coin::gold, 42);
    std::filesystem::create_directories(folder);
    write_campaign_file(
        folder / "sheet.ogs",
        encode_campaign(*party, nullptr, campaign_asset_identity(pool_files.original_game)));
}
} // namespace

int main()
{
    if (pool_files.original_game.empty())
    {
        std::cout << "Skipped: Pool of Radiance's files are not here\n";
        return 0;
    }
    try
    {
        if (const char *fixtures = std::getenv("OPENGOLD_SHEET_FIXTURES"))
        {
            write_view_fixture(fixtures);
            std::cout << "Character sheet fixtures written\n";
            return 0;
        }
        the_illustrated_character();
        reading_a_sheet_changes_nothing();
        saving_throws_by_meaning();
        a_real_saving_throw_modifier();
        advancement_states();
        a_game_cap();
        other_states();
        the_display_agrees_with_the_engine();
    }
    catch (const std::exception &error)
    {
        std::cerr << "FAILED: " << error.what() << "\n";
        return 1;
    }
    std::cout << "Character sheet tests passed\n";
    return 0;
}
