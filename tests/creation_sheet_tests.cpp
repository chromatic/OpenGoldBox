// The Character sheet step's classic sheet (creation_sheet_model.h): it carries
// every fact sheet_text gives a created character, and each ability's classic
// columns from the rules' own tables.
#include "creation_sheet_model.h"
#include "game_rules.h"
#include "installed_games.h"
#include "opengold/ability_tables.h"
#include "opengold/ecl_party_host.h"
#include "opengold/original.h"
#include "test_support.h"
#include <iostream>

using opengold::test::check;
using namespace presentation::creation_sheet;
using opengold::rules::Ability;
using opengold::rules::english;

namespace
{
RulesFiles rules_files()
{
    const auto game =
        opengold::test::installed_game_folder(opengold::GoldBoxGame::pool_of_radiance);
    return {std::filesystem::path(OPENGOLD_SOURCE_DIR) / "data/rules/srd-5.2.1/combat.rules", game};
}

const RulesFiles files = rules_files();
const GameRules original_rules{GameRules::Set::original, opengold::original::default_aging};

std::string signed_text(int value)
{
    return value > 0 ? "+" + std::to_string(value) : std::to_string(value);
}

// The value of the fact labelled `label`, in English; empty when none is.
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

const AbilityRow &row_of(const CreationSheet &sheet, std::string_view ability)
{
    for (const auto &row : sheet.abilities)
    {
        if (english(row.name) == ability)
        {
            return row;
        }
    }
    throw std::runtime_error("The sheet has no row for " + std::string(ability));
}

const Group *group_titled(const std::vector<Group> &groups, std::string_view title)
{
    for (const auto &group : groups)
    {
        if (english(group.title) == title)
        {
            return &group;
        }
    }
    return nullptr;
}

struct Made
{
    std::shared_ptr<opengold::CampaignParty> party;
    opengold::Character character;
};

Made srd_character(std::string race, std::string klass, std::string background)
{
    auto party = new_campaign_party(GameRules{}, files);
    opengold::rules::CharacterDraft draft;
    draft.name = "Brenna";
    draft.gender = "female";
    draft.race = std::move(race);
    draft.character_class = std::move(klass);
    draft.alignment = "neutral_good";
    draft.background = std::move(background);
    draft.rolled = true;
    for (auto &roll : draft.rolls)
    {
        roll = {{6, 5, 4, 1}, 3};
    }
    opengold::Character character(*party->character_rules(), draft, {});
    return {std::move(party), std::move(character)};
}

// An original character of this race, class and alignment, rolled from
// `seed` until `wanted` accepts its sheet.
template <typename Wanted>
Made original_character(std::string race, std::string profession, std::string alignment,
                        Wanted wanted)
{
    auto party = new_campaign_party(original_rules, files);
    for (std::uint32_t seed = 1; seed < 5000; ++seed)
    {
        opengold::rules::CharacterDraft draft;
        draft.name = "Rowan";
        draft.gender = "male";
        draft.race = race;
        draft.character_class = profession;
        draft.alignment = alignment;
        opengold::RandomState random{seed};
        party->character_rules()->roll_in_place(draft, random);
        opengold::Character character(*party->character_rules(), draft, {});
        if (wanted(character.sheet()))
        {
            return {std::move(party), std::move(character)};
        }
    }
    throw std::runtime_error("No roll makes the character wanted");
}

// The header, boxes and saving throws hold what sheet_text shows: the name,
// the levels, race, gender, class, alignment and age, Hit Points and THAC0,
// the scores, the five saving throws, Armor Class and speed, and the items.
void original_sheet_carries_the_text_sheets_facts()
{
    const auto made = original_character("human", "fighter", "lawful_good",
                                         [](const auto &)
                                         {
                                             return true;
                                         });
    const auto &s = made.character.sheet();
    const auto &o = *s.original;
    const auto sheet = creation_sheet(made.party->rule_module(), made.character);
    check(sheet.name == "Rowan", "The sheet names the character");
    check(value_of(sheet.identity, "Race") == s.race &&
              value_of(sheet.identity, "Class") == s.character_class &&
              value_of(sheet.identity, "Level") == "1" &&
              value_of(sheet.identity, "Alignment") == s.alignment &&
              value_of(sheet.identity, "Age") == std::to_string(o.age) &&
              value_of(sheet.identity, "Gender") == s.gender,
          "The header holds the race, class, level, alignment, age and gender");
    check(value_of(sheet.standing, "Experience") == "0" &&
              value_of(sheet.standing, "Gold") == std::to_string(o.gold),
          "The header's right holds the experience and starting gold");
    const auto profile = made.party->rule_module().character_profile(s, {});
    check(value_of(sheet.combat, "Armor Class") == std::to_string(profile.armor_class) &&
              value_of(sheet.combat, "Hit points") ==
                  std::to_string(s.hit_points) + " / " + std::to_string(s.hit_points) &&
              value_of(sheet.combat, "THAC0") == std::to_string(o.thac0) &&
              value_of(sheet.combat, "Speed") == std::to_string(profile.movement_feet) + " ft",
          "The boxes hold Armor Class, Hit Points, THAC0 and speed");
    check(english(sheet.combat[1].label) == "Hit points", "Hit Points come second, by Armor Class");
    const auto *saves = group_titled(sheet.centre, "Saving throws");
    check(saves && saves->rows.size() == 5, "The sheet lists the five saving throws");
    for (std::size_t at = 0; at < 5; ++at)
    {
        check(english(saves->rows[at].value) == std::to_string(o.saving_throws[at]),
              "Each saving throw is the rules' own");
    }
    check(english(saves->rows[3].label) == "Breath weapon", "The saves keep the original's order");
    check(sheet.abilities.size() == 6, "One row for each ability");
    for (std::size_t at = 0; at < 6; ++at)
    {
        const auto ability = opengold::rules::all_abilities[at];
        const int score = s.scores[ability];
        const auto shown = english(sheet.abilities[at].score);
        check(ability == Ability::strength && score == 18 && o.exceptional_strength > 0
                  ? shown.starts_with("18/")
                  : shown == std::to_string(score),
              "Each ability shows its score");
    }
    check(sheet.side.empty(), "A fighter has no thief skills or spells");
    check(sheet.inventory.size() == made.character.inventory().items().size(),
          "The sheet lists the character's items");
}

// Every classic column, for every ability, with the rules' numbers.
void original_columns_come_from_the_rules()
{
    using namespace opengold::original;
    const auto made = original_character("human", "fighter", "lawful_good",
                                         [](const auto &sheet)
                                         {
                                             return sheet.scores[Ability::strength] == 18 &&
                                                    sheet.original->exceptional_strength > 0;
                                         });
    const auto &s = made.character.sheet();
    const int percentile = s.original->exceptional_strength;
    const auto sheet = creation_sheet(made.party->rule_module(), made.character);

    const auto &strength = row_of(sheet, "Strength");
    check(english(strength.score) == "18/" + std::string(percentile % 100 < 10 ? "0" : "") +
                                         std::to_string(percentile % 100),
          "Exceptional Strength shows as 18/xx");
    const auto feats = strength_feats(18, percentile);
    check(strength.columns.size() == 6 &&
              value_of(strength.columns, "Hit probability") ==
                  signed_text(strength_to_hit_bonus(18, percentile)) &&
              value_of(strength.columns, "Damage adjustment") ==
                  signed_text(strength_damage_bonus(18, percentile)) &&
              value_of(strength.columns, "Weight allowance (lb)") ==
                  signed_text(weight_allowance(18, percentile) / 10) &&
              value_of(strength.columns, "Open doors") ==
                  std::to_string(feats->open_doors) + " in 6" &&
              value_of(strength.columns, "Bend bars/lift gates") ==
                  std::to_string(feats->bend_bars_percent) + "%" &&
              value_of(strength.columns, "Experience bonus") == "+10%",
          "Strength's five columns, then a fighter's experience bonus");
    check(strength.columns[5].effect == presentation::creation_sheet::Effect::helps,
          "Strength 18 earns a fighter a tenth more experience");
    check(strength.columns[0].effect == presentation::creation_sheet::Effect::helps, "Exceptional Strength's to-hit helps");

    const int dexterity = s.scores[Ability::dexterity];
    const auto &dex = row_of(sheet, "Dexterity");
    check(dex.columns.size() == 2 &&
              value_of(dex.columns, "Reaction/attacking adjustment") ==
                  signed_text(dexterity_missile_bonus(dexterity)) &&
              value_of(dex.columns, "Defensive adjustment") ==
                  signed_text(-dexterity_armor_class_bonus(dexterity)),
          "Dexterity's two columns");

    const int constitution = s.scores[Ability::constitution];
    const auto &con = row_of(sheet, "Constitution");
    const auto survival = constitution_survival(constitution);
    check(con.columns.size() == 3 &&
              value_of(con.columns, "Hit point adjustment") ==
                  signed_text(constitution_hit_point_bonus(Profession::fighter, constitution)) &&
              value_of(con.columns, "System shock survival") ==
                  std::to_string(survival->system_shock_percent) + "%" &&
              value_of(con.columns, "Resurrection survival") ==
                  std::to_string(survival->resurrection_percent) + "%",
          "Constitution's three columns");

    const int intelligence = s.scores[Ability::intelligence];
    const auto &intel = row_of(sheet, "Intelligence");
    const auto learning = spell_learning(intelligence);
    check(intel.columns.size() == 4 &&
              value_of(intel.columns, "Additional languages") ==
                  std::to_string(*additional_languages(intelligence)) &&
              value_of(intel.columns, "Chance to know a spell") ==
                  (learning ? std::to_string(learning->know_percent) + "%" : "—") &&
              value_of(intel.columns, "Maximum spells per level") ==
                  (learning ? std::to_string(learning->maximum) : "—"),
          "Intelligence's four columns");

    const int wisdom = s.scores[Ability::wisdom];
    const auto &wis = row_of(sheet, "Wisdom");
    check(wis.columns.size() == 3 &&
              value_of(wis.columns, "Magic defense adjustment") ==
                  signed_text(*magic_defense_adjustment(wisdom)),
          "Wisdom's three columns");

    const int charisma = s.scores[Ability::charisma];
    const auto &cha = row_of(sheet, "Charisma");
    const auto following = charisma_following(charisma);
    check(cha.columns.size() == 3 &&
              value_of(cha.columns, "Maximum henchmen") == std::to_string(following->henchmen) &&
              value_of(cha.columns, "Loyalty base") ==
                  signed_text(following->loyalty_percent) + "%" &&
              value_of(cha.columns, "Reaction adjustment") ==
                  signed_text(static_cast<int>(opengold::por::reaction_score(charisma)) - 25) +
                      "%",
          "Charisma's three columns, its reaction the game's parley reaction");
}

// A thief's skills and a cleric's spells a day go to the right column, as
// the rules give them; a fighter/thief lists its Constitution by class.
void original_side_column()
{
    const auto thief = original_character("human", "thief", "neutral",
                                          [](const auto &)
                                          {
                                              return true;
                                          });
    const auto thief_sheet = creation_sheet(thief.party->rule_module(), thief.character);
    const auto *skills = group_titled(thief_sheet.side, "Thief skills");
    check(skills && skills->rows.size() == 8, "A thief lists its eight skills");
    for (std::size_t at = 0; at < 8; ++at)
    {
        check(english(skills->rows[at].value) ==
                  std::to_string(thief.character.sheet().original->thief_skills[at]) + "%",
              "Each thief skill is the rules' chance");
    }

    const auto cleric = original_character("human", "cleric", "lawful_good",
                                           [](const auto &sheet)
                                           {
                                               return sheet.scores[Ability::wisdom] >= 15;
                                           });
    const auto cleric_sheet = creation_sheet(cleric.party->rule_module(), cleric.character);
    const auto *spells = group_titled(cleric_sheet.side, "Cleric spells a day");
    const auto &slots = cleric.character.sheet().original->cleric_slots;
    check(spells && spells->rows.size() == 3 && english(spells->rows[0].value) ==
                                                    std::to_string(slots[0]),
          "A cleric lists its spells a day by level");
    const auto bonus = opengold::original::wisdom_bonus_spells(
        cleric.character.sheet().scores[Ability::wisdom]);
    check(value_of(row_of(cleric_sheet, "Wisdom").columns, "Cleric bonus spells (by level)") ==
              std::to_string(bonus[0]) + "/" + std::to_string(bonus[1]) +
                  (bonus[2] ? "/" + std::to_string(bonus[2]) : "") +
                  (bonus[3] ? "/" + std::to_string(bonus[3]) : ""),
          "Wisdom 15 and more lists its bonus spells by level");

    const auto dual = original_character("dwarf", "fighter_thief", "neutral",
                                         [](const auto &sheet)
                                         {
                                             return sheet.scores[Ability::constitution] >= 17;
                                         });
    const auto dual_sheet = creation_sheet(dual.party->rule_module(), dual.character);
    const int constitution = dual.character.sheet().scores[Ability::constitution];
    const auto shares = opengold::original::constitution_hit_point_adjustments(
        opengold::original::Profession::fighter_thief, constitution);
    check(value_of(row_of(dual_sheet, "Constitution").columns, "Hit point adjustment") ==
              signed_text(shares[0]) + "/" + signed_text(shares[1]),
          "A fighter/thief lists each class's Hit Point adjustment");
    check(value_of(dual_sheet.identity, "Level") == "1/1", "Its levels read 1/1");
    for (const auto &row : dual_sheet.abilities)
    {
        check(value_of(row.columns, "Experience bonus").empty(),
              "A multi-class character earns no experience bonus");
    }

    const auto weak = original_character("human", "fighter", "lawful_good",
                                         [](const auto &sheet)
                                         {
                                             return sheet.scores[Ability::strength] <= 15;
                                         });
    const auto weak_sheet = creation_sheet(weak.party->rule_module(), weak.character);
    check(value_of(row_of(weak_sheet, "Strength").columns, "Experience bonus") == "0%" &&
              value_of(row_of(weak_sheet, "Wisdom").columns, "Experience bonus").empty(),
          "A fighter's Strength of 15 or less shows no bonus, and only Strength is prime");
}

// The SRD sheet holds what sheet_text shows a created character, and the
// classic SRD fields: modifiers, saving throws, skills, Initiative and the rest.
void srd_sheet()
{
    const auto made = srd_character("dwarf", "fighter", "soldier");
    const auto &s = made.character.sheet();
    const auto sheet = creation_sheet(made.party->rule_module(), made.character);
    check(sheet.name == "Brenna" && value_of(sheet.identity, "Race") == s.race &&
              value_of(sheet.identity, "Class") == s.character_class &&
              value_of(sheet.identity, "Level") == "1" &&
              value_of(sheet.identity, "Alignment") == s.alignment &&
              value_of(sheet.identity, "Background") == s.background &&
              value_of(sheet.identity, "Gender") == s.gender && sheet.standing.empty(),
          "The SRD header holds race, class, level, alignment, background and gender");
    for (std::size_t at = 0; at < 6; ++at)
    {
        const auto ability = opengold::rules::all_abilities[at];
        const auto &row = sheet.abilities[at];
        check(english(row.score) == std::to_string(s.scores[ability]) &&
                  value_of(row.columns, "Modifier") == signed_text(s.modifiers[ability]) &&
                  value_of(row.columns, "Saving throw") ==
                      signed_text(s.saving_throws[ability]) +
                          (s.save_proficiencies[ability] ? " *" : ""),
              "Each ability shows its score, modifier and saving throw, marked when proficient");
    }
    const auto profile = made.party->rule_module().character_profile(s, {});
    check(value_of(sheet.combat, "Armor Class") == std::to_string(profile.armor_class) &&
              value_of(sheet.combat, "Hit points") ==
                  std::to_string(s.hit_points) + " / " + std::to_string(s.hit_points) &&
              value_of(sheet.combat, "Initiative") == signed_text(s.modifiers[Ability::dexterity]) &&
              value_of(sheet.combat, "Speed") == "30 ft" &&
              value_of(sheet.combat, "Proficiency bonus") == "+2",
          "The SRD boxes: AC, Hit Points, Initiative (a fighter's Dexterity), speed and +2");
    int perception = 0;
    check(sheet.skills.size() == s.training.skills.size() && sheet.skills.size() == 18,
          "Every SRD skill is listed");
    for (std::size_t at = 0; at < sheet.skills.size(); ++at)
    {
        const auto &skill = s.training.skills[at];
        check(english(sheet.skills[at].fact.label) == skill.label &&
                  english(sheet.skills[at].fact.value) == signed_text(skill.bonus) &&
                  sheet.skills[at].proficient == skill.proficient,
              "Each skill has the training rules' modifier and proficiency");
        if (skill.id == "perception")
        {
            perception = skill.bonus;
        }
    }
    check(value_of(sheet.centre.front().rows, "Hit Dice") == "1d10" &&
              value_of(sheet.centre.front().rows, "Passive Perception") ==
                  std::to_string(10 + perception),
          "Hit Dice and Passive Perception (10 + Perception)");
    const auto *features = group_titled(sheet.details, "Features and choices");
    const auto details = opengold::srd5::sheet_details(s, made.character.creation_data());
    check(features && features->rows.size() == details.size() &&
              english(features->rows.front().label) == details.front().heading,
          "The features and choices are the rules' own");
    check(sheet.training_complete == s.training.complete &&
              sheet.masteries.size() == s.training.masteries.size() &&
              sheet.hit_point_notes.size() == s.hp_messages.size(),
          "The training and the Hit Point explanation come along");
    check(english(sheet.ability_notes.front()) == "* Proficient saving throw",
          "The mark is explained");
}
} // namespace

int main()
{
    if (files.original_game.empty())
    {
        std::cout << "Skipped: Pool of Radiance's files are not here\n";
        return 0;
    }
    try
    {
        original_sheet_carries_the_text_sheets_facts();
        original_columns_come_from_the_rules();
        original_side_column();
        srd_sheet();
        std::cout << "Creation sheet tests passed\n";
        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
