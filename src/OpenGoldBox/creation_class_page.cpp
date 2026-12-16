#include "character_creation_view.h"
#include "character_text.h"
#include "godot_nodes.h"
#include "godot_text.h"
#include "opengold/original.h"
#include "opengold/original_class_facts.h"
#include "opengold/srd5.h"
#include "opengold/training_hall.h"
#include <godot_cpp/classes/rich_text_label.hpp>
#include <algorithm>
#include <vector>

// The Class step of character creation: a list no larger than the race with
// the most classes needs, and below it everything the rules do with the
// chosen class. The numbers come from the rules' own tables and functions
// (opengold/original_class_facts.h, srd5::class_example), so the page says
// what the game being played does.

using namespace godot;
using namespace opengold;
using namespace opengold::rules;
using presentation::required_node;

namespace
{
using Row = std::vector<String>;

String number(int value)
{
    return String::num_int64(value);
}

// A number with its thousands grouped: 25,000.
String grouped(int value)
{
    auto digits = std::to_string(value);
    for (auto at = static_cast<std::ptrdiff_t>(digits.size()) - 3; at > 0; at -= 3)
    {
        digits.insert(static_cast<std::size_t>(at), ",");
    }
    return presentation::gs(digits);
}

String title(const String &words)
{
    return String("\n[theme_title]") + words + "[/theme_title]\n";
}

String line(const String &words)
{
    return words + String("\n");
}

// A table with a row of headers, or with none when `headers` is only its
// number of columns.
String table(const Row &headers, const std::vector<Row> &rows)
{
    String result = String("[table=") + number(static_cast<int>(headers.size())) + "]";
    const bool headed = std::ranges::any_of(headers,
                                            [](const String &header)
                                            {
                                                return !header.is_empty();
                                            });
    for (std::size_t at = 0; headed && at < headers.size(); ++at)
    {
        const bool last = at + 1 == headers.size();
        result += String(last ? "[theme_header_last]" : "[theme_header]") + headers[at] +
                  (last ? "[/theme_header_last]" : "[/theme_header]");
    }
    for (const auto &row : rows)
    {
        for (const auto &cell : row)
        {
            result += String("[cell]") + cell + "[/cell]";
        }
    }
    return result + "[/table]\n";
}

String joined(const Row &words)
{
    String result;
    for (const auto &word : words)
    {
        result += (result.is_empty() ? String() : String(", ")) + word;
    }
    return result;
}

String ability_name(Ability ability)
{
    return i18n::text(i18n::ability_names[ability_index(ability)]);
}

String label_of(const std::vector<CreationChoice> &choices, std::string_view id)
{
    const auto found = std::ranges::find(choices, id, &CreationChoice::id);
    return found == choices.end() ? String() : i18n::text(found->label);
}

// The mark of an empty cell.
String none()
{
    return String::utf8("—");
}

namespace original_page
{
using namespace opengold::original;

String dice(DiceRoll roll)
{
    return number(roll.count) + "d" + number(roll.sides);
}

String range(Range values)
{
    return values.least == values.most
               ? grouped(values.least)
               : i18n::format("{least} to {most}", {{"least", grouped(values.least)},
                                                     {"most", grouped(values.most)}});
}

ClassLevels levels_of(ClassSlot slot, int level)
{
    ClassLevels levels{};
    level_in(levels, slot) = level;
    return levels;
}

AbilityArray<int> every_score(int score)
{
    AbilityArray<int> scores{};
    for (const auto ability : all_abilities)
    {
        scores[ability] = score;
    }
    return scores;
}

// What a page needs to know of the character being made.
struct Subject
{
    const CharacterRules &rules;
    GoldBoxGame game;
    Race race;
    Profession profession;
    std::span<const ClassSlot> classes;
    std::vector<CreationChoice> class_choices;
    AbilityArray<int> lowest_scores, highest_scores;
    // The race's lowest Constitution and its highest exceptional Strength.
    int lowest_constitution{}, exceptional_strength_maximum{};
};

String class_name(const Subject &subject, ClassSlot slot)
{
    return label_of(subject.class_choices,
                    slot == ClassSlot::monk ? "knight" : class_slot_id(slot));
}

String attacks(int rate)
{
    return rate == 3   ? i18n::text("3 in 2 rounds")
           : rate == 4 ? i18n::text("2 a round")
                       : i18n::text("1 a round");
}

// The class's highest level for the race, and the ability it rises with.
String highest_level_text(const Subject &subject, ClassSlot slot)
{
    const int low = highest_level(subject.race, slot, subject.lowest_scores, subject.game);
    const int high = highest_level(subject.race, slot, subject.highest_scores, subject.game);
    if (low == high)
    {
        return number(high);
    }

    Row abilities;
    for (const auto ability : all_abilities)
    {
        auto scores = subject.lowest_scores;
        scores[ability] = subject.highest_scores[ability];
        if (highest_level(subject.race, slot, scores, subject.game) != low)
        {
            abilities.push_back(ability_name(ability));
        }
    }
    return i18n::format("{least} to {most}, rising with {abilities}",
                        {{"least", low}, {"most", high}, {"abilities", joined(abilities)}});
}

// The class's melee attacks by its level: the rate, and each level it rises.
String attacks_text(const Subject &subject, ClassSlot slot)
{
    const int top = highest_level(subject.race, slot, subject.highest_scores, subject.game);
    int rate = melee_attack_rate(levels_of(slot, 1), subject.game);
    String result = attacks(rate);
    for (int level = 2; level <= top; ++level)
    {
        const int next = melee_attack_rate(levels_of(slot, level), subject.game);
        if (next != rate)
        {
            result += String("; ") + i18n::format("{attacks} from level {level}",
                                                  {{"attacks", attacks(next)}, {"level", level}});
            rate = next;
        }
    }
    return result;
}

// The lowest score in each prime ability that earns a single class its tenth
// more experience, or nothing when the class earns none.
String experience_bonus_text(const Subject &subject)
{
    Row abilities;
    for (const auto ability : all_abilities)
    {
        if (experience_bonus_ability(subject.profession, ability, subject.game))
        {
            abilities.push_back(ability_name(ability));
        }
    }
    if (abilities.empty())
    {
        return String();
    }

    constexpr int award = 100;
    for (int score = 3; score <= 18; ++score)
    {
        auto scores = every_score(18);
        for (const auto ability : all_abilities)
        {
            if (experience_bonus_ability(subject.profession, ability, subject.game))
            {
                scores[ability] = score;
            }
        }
        if (experience_share(subject.profession, scores, award, subject.game) > award)
        {
            return i18n::format("{abilities} of {score} or more",
                                {{"abilities", joined(abilities)}, {"score", score}});
        }
    }
    return String();
}

String first_dice_text(FirstLevelHitDice first)
{
    return first.better_of_two
               ? i18n::format("{dice}, the better of two rolls", {{"dice", dice(first.dice)}})
               : i18n::format("{dice}, and at least {least}",
                              {{"dice", dice(first.dice)}, {"least", first.least}});
}

String later_dice_text(TrainingHitDice later)
{
    return later.better_of_two
               ? i18n::format("{dice}, the better of two rolls", {{"dice", dice(later.dice)}})
               : dice(later.dice);
}

// The facts that differ by class, one column for each class of the choice.
String class_table(const Subject &subject, const NewCharacterFacts &start)
{
    Row headers{String()};
    Row first{i18n::text("Hit Dice at level 1")}, later{i18n::text("Hit Die at each later level")},
        fixed{i18n::text("Hit Points without a die")}, begins{i18n::text("Starting level")},
        highest{i18n::text("Highest level")}, strikes{i18n::text("Melee attacks")};
    bool any_fixed = false;
    for (const auto slot : subject.classes)
    {
        headers.push_back(class_name(subject, slot));
        // A Krynn cleric's first dice follow its deity: both are named.
        const auto good = first_level_hit_dice(slot, subject.game, {1, 0, 0});
        const auto neutral = first_level_hit_dice(slot, subject.game, {5, 0, 0});
        first.push_back(good.dice == neutral.dice
                            ? first_dice_text(good)
                            : i18n::format("{good} with a good deity, {neutral} with a neutral one",
                                           {{"good", first_dice_text(good)},
                                            {"neutral", dice(neutral.dice)}}));
        const auto training = training_hit_dice(slot, subject.game);
        later.push_back(later_dice_text(training));
        any_fixed = any_fixed || training.fixed_from_level > 0;
        fixed.push_back(training.fixed_from_level > 0
                            ? i18n::format("{amount} a level from level {level}",
                                           {{"amount", training.fixed_amount},
                                            {"level", training.fixed_from_level}})
                            : none());
        begins.push_back(range(start.levels[static_cast<std::size_t>(slot)]));
        highest.push_back(highest_level_text(subject, slot));
        strikes.push_back(attacks_text(subject, slot));
    }
    std::vector<Row> rows{first, later};
    if (any_fixed)
    {
        rows.push_back(fixed);
    }
    rows.insert(rows.end(), {begins, highest, strikes});
    return table(headers, rows);
}

String money_text(const Subject &subject, const NewCharacterFacts &start)
{
    const auto money = starting_money(subject.profession, subject.game);
    Row parts;
    if (!money.dice.empty())
    {
        Row rolls;
        for (const auto roll : money.dice)
        {
            rolls.push_back(dice(roll));
        }
        String rolled = joined(rolls);
        if (money.multiplier != 1)
        {
            rolled = i18n::format("({dice}) x {multiplier}",
                                  {{"dice", rolled}, {"multiplier", money.multiplier}});
        }
        if (money.averaged && subject.classes.size() > 1)
        {
            rolled = i18n::format("{dice}, divided by {classes}",
                                  {{"dice", rolled},
                                   {"classes", static_cast<int>(subject.classes.size())}});
        }
        if (money.bonus_percent)
        {
            rolled = i18n::format("{dice}, and {percent}% more",
                                  {{"dice", rolled}, {"percent", money.bonus_percent}});
        }
        parts.push_back(money.dice_are_platinum
                            ? i18n::format("{dice} platinum", {{"dice", rolled}})
                            : i18n::format("{dice} gold", {{"dice", rolled}}));
    }
    if (money.dice.empty() || !money.dice_are_platinum)
    {
        if (start.platinum.most > 0)
        {
            parts.push_back(i18n::format("{amount} platinum", {{"amount", range(start.platinum)}}));
        }
    }
    return parts.empty() ? i18n::text("None") : joined(parts);
}

// What creation gives a new character of the race and class.
String start_text(const Subject &subject, const NewCharacterFacts &start)
{
    Row scores;
    for (const auto ability : all_abilities)
    {
        scores.push_back(ability_name(ability) + " " + number(start.lowest_scores[ability]));
    }
    Row alignments;
    const auto alignment_choices = subject.rules.choices(CreationField::alignment);
    for (const auto &id : start.alignments)
    {
        alignments.push_back(label_of(alignment_choices, id));
    }
    std::vector<Row> rows{
        {i18n::text("Lowest scores"),
         i18n::format("{scores}. A lower roll is raised to them; no roll refuses a class.",
                      {{"scores", joined(scores)}})},
        {i18n::text("Alignments"), joined(alignments)},
        {i18n::text("Starting experience"), range(start.experience)},
        {i18n::text("Starting money"), money_text(subject, start)}};
    const auto bonus = experience_bonus_text(subject);
    rows.push_back({i18n::text("10% more experience"),
                    subject.classes.size() > 1
                        ? i18n::text("Never for a multi-class character.")
                    : bonus.is_empty() ? i18n::text("Never for this class.")
                                       : i18n::format("With {requirement}.", {{"requirement", bonus}})});
    return title(i18n::text("A new character")) + table({String(), String()}, rows);
}

// What each Constitution the race may have adds to a level's Hit Points for
// this class, scores that add the same together; nothing where none adds any.
String constitution_text(const Subject &subject)
{
    const auto bonus_at = [&](int score)
    {
        return constitution_hit_point_bonus(subject.profession, score, subject.game);
    };
    const int highest = subject.highest_scores[Ability::constitution];
    Row steps;
    for (int from = subject.lowest_constitution; from <= highest;)
    {
        int to = from;
        while (to < highest && bonus_at(to + 1) == bonus_at(from))
        {
            ++to;
        }
        if (const int bonus = bonus_at(from); bonus != 0)
        {
            const auto scores =
                from == to ? number(from)
                           : i18n::format("{least} to {most}", {{"least", from}, {"most", to}});
            steps.push_back(i18n::format(
                "{bonus} at {scores}",
                {{"bonus", String("[theme_color=") +
                               (bonus > 0 ? "score_positive" : "score_negative") + "]" +
                               (bonus > 0 ? "+" : "") + number(bonus) + "[/theme_color]"},
                 {"scores", scores}}));
        }
        from = to + 1;
    }
    if (steps.empty())
    {
        return String();
    }
    return line(subject.classes.size() > 1
                    ? i18n::format(
                          "For this race and these classes, Constitution adds to each level's Hit Points, before the division: {steps}.",
                          {{"steps", joined(steps)}})
                    : i18n::format(
                          "For this race and class, Constitution adds to each level's Hit Points: {steps}.",
                          {{"steps", joined(steps)}}));
}

String hit_points_text(const Subject &subject)
{
    const int count = static_cast<int>(subject.classes.size());
    String result;
    if (count > 1)
    {
        result += line(i18n::format(
            "The Hit Dice of the {count} classes are added and the sum is divided by {count}, at level 1 and whenever a class gains a level; the Constitution adjustment is divided the same way.",
            {{"count", count}}));
    }
    result += line(i18n::text(
        "Hit Points rise only when a class gains a level. Constitution adjusts each Hit Die; the Attributes step shows by how much."));
    result += constitution_text(subject);
    return result;
}

String experience_text(const Subject &subject)
{
    const int count = static_cast<int>(subject.classes.size());
    String result;
    if (count > 1)
    {
        result += line(i18n::format(
            "Each award of experience is divided by {count}. The character keeps one experience total, and each class gains a level when that total reaches its own table, so the classes rise at different speeds.",
            {{"count", count}}));
    }
    const auto fee = static_cast<int>(original_training_fee(subject.game));
    result += line(
        fee > 0 ? i18n::format(
                      "A level is gained only by training at a hall that trains the class, for {fee} gold.",
                      {{"fee", grouped(fee)}})
                : i18n::text(
                      "A level is gained only by training at a hall that trains the class. Training is free."));
    if (count > 1)
    {
        result += line(trains_one_class_a_visit(subject.game)
                           ? i18n::text("One class trains at each visit.")
                           : i18n::text("Every class that is ready trains at the same visit."));
    }
    result += line(i18n::text(
        "Training gives one level at a time: experience beyond one point short of the level after next is lost when the character trains."));
    return result;
}

String turning_text(const Subject &subject, ClassSlot slot)
{
    const auto turning = turning_undead(subject.game);
    if (slot == ClassSlot::cleric)
    {
        return turning.clerics ? i18n::text("Turns undead in a fight, by its cleric level.")
                               : i18n::text("Does not turn undead: this game has no turning.");
    }
    return turning.paladins_from_level > 0
               ? i18n::format(
                     "Turns undead in a fight from level {level}, as a cleric two levels lower.",
                     {{"level", turning.paladins_from_level}})
               : i18n::text("Does not turn undead in this game.");
}

String backstab_text(const Subject &subject)
{
    const int top =
        highest_level(subject.race, ClassSlot::thief, subject.highest_scores, subject.game);
    int multiple = backstab_multiple(1, subject.game);
    String steps = String("x") + number(multiple);
    for (int level = 2; level <= top; ++level)
    {
        const int next = backstab_multiple(level, subject.game);
        if (next != multiple)
        {
            steps += String(", ") + i18n::format("x{multiple} from level {level}",
                                                 {{"multiple", next}, {"level", level}});
            multiple = next;
        }
    }
    const auto conditions =
        subject.game == GoldBoxGame::pool_of_radiance
            ? i18n::text(
                  "Backstab: a thief in leather armor or none, with no weapon, a club, a dagger or a broad, long or short sword, multiplies the damage of a blow from behind on a foe already attacked more than once.")
            : i18n::text(
                  "Backstab: a thief with a weapon the game allows for it, in any armor, multiplies the damage of a blow from behind on a foe already attacked more than once.");
    const auto rules = backstab_rules(subject.game);
    String result = conditions + String(" ") + i18n::format("Damage: {steps}.", {{"steps", steps}});
    result += String(" ") +
              i18n::format(
                  "The blow is rolled against the foe's Armor Class from behind made {penalty} worse.",
                  {{"penalty", rules.armor_class_penalty}});
    if (rules.one_square_foe)
    {
        result += String(" ") +
                  (rules.adjacent_foe
                       ? i18n::text("Only a foe that fills one square and stands next to the thief can be backstabbed.")
                       : i18n::text("Only a foe that fills one square can be backstabbed."));
    }
    return result;
}

// The paladin's cures of disease in a week, and each level they rise at.
String cures_text(const Subject &subject)
{
    const int top =
        highest_level(subject.race, ClassSlot::paladin, subject.highest_scores, subject.game);
    int cures = paladin_cures_a_week(1, subject.game);
    String steps = i18n::plural("{count} time a week", "{count} times a week", cures);
    for (int level = 2; level <= top; ++level)
    {
        const int next = paladin_cures_a_week(level, subject.game);
        if (next != cures)
        {
            steps += String("; ") + i18n::format("{cures} from level {level}",
                                                 {{"cures", next}, {"level", level}});
            cures = next;
        }
    }
    return i18n::format("In camp, cures disease: {steps}.", {{"steps", steps}});
}

// Exceptional Strength as the race's limits leave it to the class.
String exceptional_strength_text(const Subject &subject)
{
    const int strongest = subject.highest_scores[Ability::strength];
    if (strongest < 18 || subject.exceptional_strength_maximum == 0)
    {
        return i18n::format(
            "This race's Strength stops at {score}, so it never has exceptional Strength.",
            {{"score", strongest}});
    }
    return i18n::text("Rolls exceptional Strength (18/01 to 18/00) when its Strength is 18.");
}

String sweep_text(const Subject &subject, ClassSlot slot)
{
    return i18n::format(
        "Sweep: when it attacks a level-0 foe next to it, and more level-0 foes stand next to it than it has attacks left, it strikes each of them once instead, as many as its {class} level.",
        {{"class", class_name(subject, slot)}});
}

// What each class of the choice does in play, as the game's rules have it.
String abilities_text(const Subject &subject)
{
    const bool human = subject.race == Race::human || subject.race == Race::krynn_human;
    String result;
    for (const auto slot : subject.classes)
    {
        Row facts;
        switch (slot)
        {
        case ClassSlot::cleric:
            facts.push_back(turning_text(subject, slot));
            facts.push_back(i18n::text(
                "Casts cleric spells from level 1; Wisdom above 12 adds spells a day."));
            if (krynn_game(subject.game))
            {
                facts.push_back(i18n::text(
                    "Chooses a deity with its alignment; a good and a neutral deity have their own experience and spell tables, below."));
            }
            break;
        case ClassSlot::fighter:
        case ClassSlot::paladin:
        case ClassSlot::ranger:
        case ClassSlot::monk:
            facts.push_back(exceptional_strength_text(subject));
            if (sweeps(slot, subject.game))
            {
                facts.push_back(sweep_text(subject, slot));
            }
            break;
        case ClassSlot::magic_user:
            facts.push_back(i18n::text(
                "Casts magic-user spells from level 1, learns one new spell at each training and may copy spells from scrolls."));
            facts.push_back(
                !armor_bars_human_magic(subject.game)
                    ? i18n::text("Armor does not stop its spells in this game.")
                : human ? i18n::text(
                              "A human in body armor cannot cast magic-user spells in a fight; in camp armor does not matter.")
                        : i18n::text(
                              "Armor stops only a human's magic-user spells: this race casts in any armor it can ready."));
            if (krynn_game(subject.game))
            {
                facts.push_back(i18n::text(
                    "Its robe follows its alignment: White Robes for a good alignment, Red Robes for a neutral one. Each has its own experience and spell tables, below."));
                facts.push_back(i18n::text(
                    "The phases of its robe's moon make its magic stronger or weaker."));
            }
            break;
        case ClassSlot::thief:
            facts.push_back(backstab_text(subject));
            facts.push_back(i18n::text(
                "The rules roll Open locks and Climb walls themselves; the other thief skills count only where an adventure asks for them."));
            break;
        default:
            break;
        }
        if (slot == ClassSlot::paladin)
        {
            facts.push_back(turning_text(subject, slot));
            facts.push_back(i18n::text(
                "In camp, lays on hands once a day, healing 2 Hit Points for each paladin level."));
            facts.push_back(cures_text(subject));
            facts.push_back(i18n::text("Evil attackers have 2 less to hit it."));
        }
        if (slot == ClassSlot::ranger)
        {
            facts.push_back(i18n::text(
                "Adds its ranger level to the damage of each blow against the giant-class foes the game names."));
            facts.push_back(i18n::text("A party holds 3 rangers at most."));
        }
        if (slot == ClassSlot::monk)
        {
            facts.push_back(i18n::text(
                "Starts in the Order of the Crown and may later petition the Sword and the Rose at a training hall; each order has its own experience table, below."));
        }
        result += String("[theme_emphasis]") + class_name(subject, slot) + "[/theme_emphasis]\n";
        for (const auto &fact : facts)
        {
            result += line(String::utf8("• ") + fact);
        }
    }
    result += line(i18n::text(
        "Items: each item names the classes that may ready it. A multi-class character readies whatever any one of its classes may. Shops sell an item even to a character that cannot ready it."));
    return result;
}

String slots_text(const SpellSlots &slots)
{
    auto last = slots.size();
    while (last > 0 && slots[last - 1] == 0)
    {
        --last;
    }
    Row counts;
    for (std::size_t at = 0; at < last; ++at)
    {
        counts.push_back(number(slots[at]));
    }
    return counts.empty() ? none() : joined(counts);
}

struct Order
{
    String name;
    KrynnOrders orders;
};

// The orders whose tables differ for the class: a Krynn cleric's deities, a
// magic-user's robes and a knight's orders; one unnamed order elsewhere.
std::vector<Order> orders_of(ClassSlot slot, GoldBoxGame game)
{
    if (krynn_game(game) && slot == ClassSlot::cleric)
    {
        return {{i18n::text("good deity"), {1, 0, 0}}, {i18n::text("neutral deity"), {5, 0, 0}}};
    }
    if (krynn_game(game) && slot == ClassSlot::magic_user)
    {
        return {{i18n::text("White Robes"), {0, 1, 0}}, {i18n::text("Red Robes"), {0, 2, 0}}};
    }
    if (krynn_game(game) && slot == ClassSlot::monk)
    {
        return {{i18n::text("Order of the Crown"), {0, 0, 1}},
                {i18n::text("Order of the Sword"), {0, 0, 2}},
                {i18n::text("Order of the Rose"), {0, 0, 3}}};
    }
    return {{String(), {}}};
}

// One class level by level: the experience it needs, its THAC0, attacks and
// saving throws alone, and the spells a day of each list it casts from.
String level_table(const Subject &subject, ClassSlot slot, const Order &order)
{
    constexpr int shown_wisdom = 18, shown_intelligence = 18;
    const int top = highest_level(subject.race, slot, subject.highest_scores, subject.game);
    const auto slots_at = [&](int level)
    {
        return caster_slots(levels_of(slot, level), shown_wisdom, shown_intelligence,
                            subject.game, order.orders);
    };
    const auto casts = [&](SpellSlots CasterSlots::*list)
    {
        for (int level = 1; level <= top; ++level)
        {
            if (std::ranges::any_of(slots_at(level).*list,
                                    [](int count)
                                    {
                                        return count > 0;
                                    }))
            {
                return true;
            }
        }
        return false;
    };
    const std::array lists{std::pair{&CasterSlots::cleric, "Cleric spells a day"},
                           std::pair{&CasterSlots::druid, "Druid spells a day"},
                           std::pair{&CasterSlots::magic_user, "Magic-user spells a day"}};
    Row headers{i18n::text("Level"), i18n::text("Experience"), i18n::text("THAC0"),
                i18n::text("Melee attacks")};
    static constexpr std::array saves{
        N_("Paralysis, poison or death magic"), N_("Petrification or polymorph"),
        N_("Rod, staff or wand"), N_("Breath weapon"), N_("Spell")};
    for (const auto *save : saves)
    {
        headers.push_back(i18n::text(save));
    }
    std::vector<SpellSlots CasterSlots::*> cast_lists;
    for (const auto &[list, name] : lists)
    {
        if (casts(list))
        {
            cast_lists.push_back(list);
            headers.push_back(i18n::text(name));
        }
    }
    std::vector<Row> rows;
    for (int level = 1; level <= top; ++level)
    {
        const auto levels = levels_of(slot, level);
        const auto needed = level == 1
                                ? std::optional<int>{0}
                                : experience_for_level(slot, level, subject.game, order.orders);
        if (!needed)
        {
            break;
        }

        Row row{number(level), grouped(*needed), number(thac0(levels, subject.game)),
                attacks(melee_attack_rate(levels, subject.game))};
        for (const int save : saving_throws(levels, subject.game))
        {
            row.push_back(number(save));
        }
        const auto slots = slots_at(level);
        for (const auto list : cast_lists)
        {
            row.push_back(slots_text(slots.*list));
        }
        rows.push_back(std::move(row));
    }
    const auto name = class_name(subject, slot);
    String result = title(order.name.is_empty() ? name : name + String::utf8(" · ") + order.name);
    result += table(headers, rows);
    if (!cast_lists.empty())
    {
        result += line(i18n::format(
            "Spells a day are listed from the first spell level up, for a Wisdom of {wisdom} and an Intelligence of {intelligence}; lower scores give fewer.",
            {{"wisdom", shown_wisdom}, {"intelligence", shown_intelligence}}));
    }
    return result;
}

String thief_table(const Subject &subject)
{
    constexpr int shown_dexterity = 12;
    static constexpr std::array skills{
        N_("Pick pockets"),  N_("Open locks"),      N_("Find and remove traps"),
        N_("Move silently"), N_("Hide in shadows"), N_("Hear noise"),
        N_("Climb walls"),   N_("Read languages")};
    Row headers{i18n::text("Level")};
    for (const auto *skill : skills)
    {
        headers.push_back(i18n::text(skill));
    }
    std::vector<Row> rows;
    const int top =
        highest_level(subject.race, ClassSlot::thief, subject.highest_scores, subject.game);
    for (int level = 1; level <= top; ++level)
    {
        Row row{number(level)};
        for (const int chance : thief_skills(subject.race, level, shown_dexterity, subject.game))
        {
            row.push_back(number(chance) + "%");
        }
        rows.push_back(std::move(row));
    }
    return title(i18n::text("Thief skills")) + table(headers, rows) +
           line(i18n::format(
               "The chances are this race's, for a Dexterity of {dexterity}; Dexterity changes them.",
               {{"dexterity", shown_dexterity}}));
}

String levels_text(const Subject &subject)
{
    String result;
    if (subject.classes.size() > 1)
    {
        result += line(i18n::text(
            "Each table is one class alone. A multi-class character uses the best THAC0 and the best of each saving throw among its classes, and the most melee attacks any of its classes has at its level."));
    }
    for (const auto slot : subject.classes)
    {
        for (const auto &order : orders_of(slot, subject.game))
        {
            result += level_table(subject, slot, order);
        }
        if (slot == ClassSlot::thief)
        {
            result += thief_table(subject);
        }
    }
    return result;
}

// Every race's classes in the game, and the change of class.
String general_text(const CharacterRules &rules, const CharacterDraft &draft, GoldBoxGame game)
{
    const auto class_choices = rules.choices(CreationField::character_class);
    std::vector<Row> rows;
    for (const auto &race : rules.choices(CreationField::race))
    {
        auto of_race = draft;
        of_race.race = race.id;
        Row classes;
        for (const auto &choice : class_choices)
        {
            if (rules.allows(of_race, CreationField::character_class, choice.id))
            {
                classes.push_back(i18n::text(choice.label));
            }
        }
        rows.push_back({i18n::text(race.label), number(static_cast<int>(classes.size())),
                        joined(classes)});
    }
    String result = title(i18n::text("Classes and multi-classing"));
    result += line(i18n::text(
        "A multi-class character is two or three classes at once from its creation, written with a slash. It has the powers of every one of them, and its race decides which combinations it may take. The choice is made here and never changes."));
    result += table({i18n::text("Race"), i18n::text("Choices"), i18n::text("Classes")}, rows);
    result += line(
        humans_change_class(game)
            ? i18n::text(
                  "Change of class: a human of one class may change to another once, at a training hall, with 15 or more in each prime ability of its class, 17 or more in each prime ability of the new class and an alignment the new class allows. Its experience returns to 0 and it starts the new class at level 1; the old class's levels count again once the new class's level has passed them. No other race may change class.")
            : i18n::text("No character changes class in this game."));
    return result;
}

String page(const CharacterRules &rules, const CharacterDraft &draft)
{
    const auto game = game_of(rules.identity());
    const auto race = creation_race(draft.race);
    const auto profession = creation_profession(draft.character_class);
    String result;
    if (race && profession && rules.allows(draft, CreationField::character_class,
                                           draft.character_class))
    {
        const auto limits = ability_limits(*race, gender_from_id(draft.gender), game);
        const auto start = new_character_facts(rules, draft);
        const Subject subject{rules,
                              game,
                              *race,
                              *profession,
                              classes_of(*profession),
                              rules.choices(CreationField::character_class),
                              start.lowest_scores,
                              limits.maximum,
                              limits.minimum[Ability::constitution],
                              limits.exceptional_strength_maximum};
        result += String("[theme_title]") +
                  label_of(subject.class_choices, draft.character_class) + "[/theme_title]\n";
        result += class_table(subject, start);
        result += start_text(subject, start);
        result += title(i18n::text("Hit Points"));
        result += hit_points_text(subject);
        result += title(i18n::text("Experience and training"));
        result += experience_text(subject);
        result += title(i18n::text("What the class does"));
        result += abilities_text(subject);
        result += title(i18n::text("Level by level"));
        result += levels_text(subject);
    }
    return result + general_text(rules, draft, game);
}
} // namespace original_page

namespace srd_page
{
String armor_text(const srd5::ClassExample &example)
{
    Row armor;
    if (example.light_armor)
    {
        armor.push_back(i18n::text("Light armor"));
    }
    if (example.medium_armor)
    {
        armor.push_back(i18n::text("Medium armor"));
    }
    if (example.heavy_armor)
    {
        armor.push_back(i18n::text("Heavy armor"));
    }
    if (example.shields)
    {
        armor.push_back(i18n::text("Shields"));
    }
    return armor.empty() ? i18n::text("None") : joined(armor);
}

String weapons_text(const srd5::ClassExample &example)
{
    if (example.martial_weapons)
    {
        return i18n::text("Simple and Martial weapons");
    }
    if (example.light_martial_weapons && example.finesse_martial_weapons)
    {
        return i18n::text("Simple weapons, and Martial weapons that are Light or Finesse");
    }
    if (example.light_martial_weapons)
    {
        return i18n::text("Simple weapons, and Martial weapons that are Light");
    }
    return i18n::text("Simple weapons");
}

String choice_row(const TrainingChoiceGroup &group)
{
    Row options;
    for (const auto &option : group.options)
    {
        options.push_back(i18n::text(option.label));
    }
    return i18n::format("Choose {count}: {options}",
                        {{"count", static_cast<int>(group.count)}, {"options", joined(options)}});
}

String page(const CharacterRules &rules, const RulesModule &module, const CharacterDraft &draft)
{
    String result;
    const auto classes = rules.choices(CreationField::character_class);
    const auto chosen = std::ranges::find(classes, draft.character_class, &CreationChoice::id);
    if (chosen != classes.end())
    {
        const auto example = srd5::class_example(module, draft);
        const auto &sheet = example.first_level;
        const int die = sheet.hit_die;
        Row saves;
        for (const auto ability : all_abilities)
        {
            if (sheet.save_proficiencies[ability])
            {
                saves.push_back(ability_name(ability));
            }
        }
        std::vector<Row> rows{
            {i18n::text("To start in it"),
             i18n::format("Requires {requirements}",
                          {{"requirements",
                            i18n::requirements(rules.class_requirements(chosen->id))}})},
            {i18n::text("Hit Die"), String("d") + number(die)},
            {i18n::text("Hit Points at level 1"),
             i18n::format("{die} and the Constitution modifier", {{"die", die}})},
            {i18n::text("Hit Points at each later level"),
             i18n::format("{average} and the Constitution modifier, 1 at least",
                          {{"average", die / 2 + 1}})},
            {i18n::text("Saving throw proficiencies"), joined(saves)},
            {i18n::text("Armor training"), armor_text(example)},
            {i18n::text("Weapon training"), weapons_text(example)}};
        for (const auto &detail : srd5::sheet_details(sheet, example.creation))
        {
            if (detail.heading == "Features")
            {
                Row features;
                for (const auto &name : detail.names)
                {
                    features.push_back(i18n::text(name));
                }
                rows.push_back({i18n::text("Features at level 1"), joined(features)});
            }
        }
        for (const auto &group : rules.training_options(draft))
        {
            // The class's own choices; the species' and background's have
            // their steps.
            if (group.id.starts_with("class:"))
            {
                rows.push_back({i18n::text(group.label), choice_row(group)});
            }
        }
        if (const auto cantrips = rules.cantrip_options(draft); cantrips.count > 0)
        {
            rows.push_back({i18n::text("Cantrips"), choice_row(cantrips)});
        }
        result += String("[theme_title]") + i18n::text(chosen->label) + "[/theme_title]\n";
        result += line(i18n::text(chosen->description));
        result += title(i18n::text("At level 1")) + table({String(), String()}, rows);

        std::vector<Row> levels;
        for (std::size_t at = 0; at < example.later_levels.size(); ++at)
        {
            const auto &note = example.later_levels[at];
            auto brings = i18n::text(note.description);
            const auto feat = i18n::text("A feat or ability points.");
            if (note.feat && !brings.contains(feat))
            {
                brings += String("\n") + feat;
            }
            levels.push_back({number(static_cast<int>(at) + 2), brings});
        }
        result += title(i18n::text("Later levels"));
        result += table({i18n::text("Level"), i18n::text("What it brings")}, levels);
    }
    result += title(i18n::text("Starting and multiclassing"));
    result += line(i18n::text(
        "To start in a class, your scores must reach its minimums. Classes in gray do not qualify; go Back to change your scores or bonuses."));
    result += line(i18n::text(
        "Multiclassing: you start in one class. Each time you gain a level, you may take it in a new class instead, if you have 13 or more in that class's primary ability and in those of every class you already have. Your total level sets your experience needs and Proficiency Bonus. A new class brings its level-1 features and some of its training, but not its saving throws."));
    return result;
}
} // namespace srd_page
} // namespace

bool CharacterCreationView::explains_classes() const
{
    return creator_ && creator_->step() == CreationStep::character_class && !buck_rogers();
}

std::vector<CreationChoice> CharacterCreationView::listed_choices(CreationField field) const
{
    auto choices = creator_->rules().choices(field);
    if (field == CreationField::character_class && original_dnd())
    {
        // Only the classes open to the race: the list is as small as the race
        // with the most classes needs, so it has no room for the others.
        std::erase_if(choices,
                      [this](const CreationChoice &choice)
                      {
                          return !creator_->rules().allows(creator_->draft(),
                                                           CreationField::character_class,
                                                           choice.id);
                      });
    }
    return choices;
}

void CharacterCreationView::show_class_step()
{
    const auto &rules = creator_->rules();
    const auto &draft = creator_->draft();
    const auto classes = rules.choices(CreationField::character_class);
    // The most classes any race is offered, and every class name the list may
    // show: they size the list the same for every race.
    std::size_t most_choices = original_dnd() ? 0 : classes.size();
    PackedStringArray labels;
    for (const auto &choice : classes)
    {
        labels.push_back(i18n::text(choice.label));
    }
    if (original_dnd())
    {
        for (const auto &race : rules.choices(CreationField::race))
        {
            auto of_race = draft;
            of_race.race = race.id;
            const auto open = std::ranges::count_if(
                classes,
                [&](const CreationChoice &choice)
                {
                    return rules.allows(of_race, CreationField::character_class, choice.id);
                });
            most_choices = std::max(most_choices, static_cast<std::size_t>(open));
        }
    }
    required_node<Node>(*this, "ClassLayout")
        .call("show_classes", static_cast<std::int64_t>(most_choices), labels);
    required_node<RichTextLabel>(*this, "Description")
        .call("render", original_dnd() ? original_page::page(rules, draft)
                                       : srd_page::page(rules, campaign_->rule_module(), draft));
}
