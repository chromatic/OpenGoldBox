// Efficacy tests for SRD 5 cantrips and level-one spells whose mechanical
// outcome no other test asserts: each is cast through the combat session and
// its damage, condition, saving throw, duration or higher-slot growth checked.
#include "combat_fixture.h"
#include "opengold/character.h"
#include "opengold/dice.h"
#include "opengold/rules.h"
#include "opengold/srd5.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "test_support.h"

using namespace opengold;
using namespace opengold::rules;

namespace
{
using opengold::test::check;

const auto root = std::filesystem::path(OPENGOLD_SOURCE_DIR);

std::string rules_text()
{
    std::ifstream in(root / "data/rules/srd-5.2.1/combat.rules");
    check(bool(in), "Read the SRD combat rules");
    return {std::istreambuf_iterator<char>(in), {}};
}

// The game's creatures and these fixtures, all slow to act so the caster goes
// first: `dummy` (AC 1, 1000 Hit Points), `feeble` (fails every save),
// `stalwart` (makes every save), `wavering` (no bonus to any save), `armored`
// (AC 40) and `weakling` (1 Hit Point). `brute` and `acrobat` hit on anything
// but a natural 1, for 1d2; one fails every save and the other makes it.
std::unique_ptr<RulesModule> rules(const std::string &extra = {})
{
    return srd5::parse_content(rules_text() +
                               "\ncreature dummy 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "creature feeble 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "saves feeble -10 -10 -10 -10 -10 -10\n"
                               "creature stalwart 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "saves stalwart 30 30 30 30 30 30\n"
                               "creature armored 40 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "creature weakling 1 1 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "creature wavering 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "saves wavering 0 0 0 0 0 0\n"
                               "creature brute 1 1000 -10 30 30 1 2 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "saves brute -10 -10 -10 -10 -10 -10\n"
                               "creature acrobat 1 1000 -10 30 30 1 2 0 0 0 0 0 0 0 0 0 0 1 0\n"
                               "saves acrobat 30 30 30 30 30 30\n" +
                               extra);
}

std::unique_ptr<RulesModule> standard_rules()
{
    return srd5::load(root / "data/rules/srd-5.2.1/combat.rules");
}

// The index in CharacterDraft::rolls of the class's spellcasting ability.
std::size_t casting_roll(std::string_view klass)
{
    if (klass == "wizard")
    {
        return 3;
    }
    if (klass == "cleric" || klass == "druid" || klass == "ranger")
    {
        return 4;
    }
    return 5;
}

// A character of the class and level with the given cantrips and level-one
// spells, its spellcasting ability 18 (12 when not gifted) and every other
// choice the rules' first offer; later levels take the default advancement.
Character caster(const std::string &klass, unsigned level, std::vector<std::string> cantrips,
                 std::vector<std::string> spells, bool gifted = true)
{
    CharacterDraft d;
    d.race = "human";
    d.gender = "female";
    d.character_class = klass;
    d.background = "sage";
    d.alignment = "neutral_good";
    d.name = "Caster";
    d.rolled = true;
    for (auto &r : d.rolls)
    {
        r = {{6, 5, 4, 1}, 3};
    }
    if (gifted)
    {
        d.rolls[casting_roll(klass)] = {{6, 6, 6, 1}, 3};
    }
    else
    {
        d.rolls[casting_roll(klass)] = {{4, 4, 4, 1}, 3};
    }
    if (klass != "monk")
    {
        d.cantrips = std::move(cantrips);
    }
    if (klass == "wizard")
    {
        d.spells = SpellChoices{{{"spellbook:1", spells}}, spells, {}, {}};
    }
    else if (klass != "monk")
    {
        d.spells = SpellChoices{{}, std::move(spells), {}, {}};
    }
    const auto creation = srd5::character_rules();
    for (bool filled = true; filled;)
    {
        filled = false;
        for (const auto &group : creation->training_options(d))
        {
            if (!d.training.contains(group.id))
            {
                for (unsigned i = 0; i < group.count; ++i)
                {
                    d.training[group.id].push_back(group.options.at(i).id);
                }
                filled = true;
                break;
            }
        }
    }
    Character hero(*creation, d, {});
    VitalState life{hero.sheet().hit_points, false, {}};
    const auto advancement = standard_rules();
    while (hero.sheet().level < static_cast<int>(level))
    {
        check(hero.advance(*advancement, life, advancement->default_advancement(hero.sheet())),
              "An ordinary level-up");
    }
    return hero;
}

bool submit(CombatSession &c, std::string_view verb, EntityId target = 0);

struct Foe
{
    EntityId id{};
    std::string definition;
    Cell cell;
    Side side{Side::opposition};
};

// The caster (1) at (1,2) with the given gear, and the foes, on an open field.
// The fixtures act after the caster, so the fight opens on the caster's turn.
std::unique_ptr<CombatSession> fight(const RulesModule &module, const Character &hero,
                                     const std::vector<Foe> &foes, std::uint64_t seed = 1,
                                     const std::vector<std::string> &gear = {})
{
    std::vector<Participant> participants;
    Participant self;
    self.id = 1;
    self.definition = "campaign-character";
    self.name = "Caster";
    self.side = Side::party;
    self.cell = Cell{1, 2};
    self.character_profile = module.character_profile(hero.sheet(), gear).data;
    participants.push_back(std::move(self));
    for (const auto &foe : foes)
    {
        Participant other;
        other.id = foe.id;
        other.definition = foe.definition;
        other.name = "Foe" + std::to_string(foe.id);
        other.side = foe.side;
        other.cell = foe.cell;
        participants.push_back(std::move(other));
    }
    Battlefield field{16, 8, std::vector<Terrain>(128)};
    Encounter encounter;
    encounter.battlefield = std::move(field);
    encounter.participants = std::move(participants);
    auto c = module.create(encounter, seed);
    for (unsigned turns = 0; c->snapshot().actor != 1 && turns < 8; ++turns)
    {
        check(submit(*c, "end"), "Reach the caster's turn");
    }
    return c;
}

CombatantView unit(const CombatSession &c, EntityId id)
{
    for (const auto &a : c.snapshot().combatants)
    {
        if (a.id == id)
        {
            return a;
        }
    }
    throw std::runtime_error("Missing combatant");
}

bool offered(const CombatSession &c, std::string_view verb, EntityId target = 0)
{
    const auto commands = c.legal_commands();
    return std::any_of(commands.begin(), commands.end(),
                       [&](const auto &command)
                       {
                           return command.verb == verb && (!target || command.target == target);
                       });
}

bool submit(CombatSession &c, std::string_view verb, EntityId target)
{
    for (const auto &command : c.legal_commands())
    {
        if (command.verb == verb && (!target || command.target == target))
        {
            return c.submit(command);
        }
    }
    return false;
}

// The dice the rules roll while an action runs, in order. The session tallies
// its own dice for the log, so these are read through the shared observer.
std::vector<RolledDie> observed_dice;

void observe_die(int sides, int result)
{
    observed_dice.push_back({sides, result});
}

class DiceWatch
{
  public:
    DiceWatch()
    {
        observed_dice.clear();
        dice_observer.store(&observe_die);
    }

    ~DiceWatch()
    {
        dice_observer.store(nullptr);
    }

    DiceWatch(const DiceWatch &) = delete;
    DiceWatch &operator=(const DiceWatch &) = delete;
};

template <class Action> std::vector<RolledDie> dice_of(Action &&act)
{
    const DiceWatch watch;
    act();
    return observed_dice;
}

int count_of(const std::vector<RolledDie> &rolled, int sides)
{
    return static_cast<int>(std::count_if(rolled.begin(), rolled.end(),
                                          [&](const RolledDie &die)
                                          {
                                              return die.sides == sides;
                                          }));
}

int sum_of(const std::vector<RolledDie> &rolled, int sides)
{
    int total = 0;
    for (const auto &die : rolled)
    {
        if (die.sides == sides)
        {
            total += die.result;
        }
    }
    return total;
}

int lost(const CombatSession &c, EntityId id)
{
    const auto who = unit(c, id);
    return who.max_hit_points - who.hit_points;
}

// The verb at the creature, or the verb alone for one that needs no target.
void cast(CombatSession &c, std::string_view verb, EntityId target = 0)
{
    check(submit(c, verb, target), "Cast " + std::string(verb));
}

bool aim(CombatSession &c, Cell cell)
{
    for (const auto &command : c.legal_commands())
    {
        if (command.verb == "area_move" && command.destination == cell)
        {
            return c.submit(command);
        }
    }
    return false;
}

// Casts an area spell with its point of origin on the cell.
void cast_at(CombatSession &c, std::string_view verb, Cell cell)
{
    check(submit(c, verb) && aim(c, cell) && submit(c, "area_cast"),
          "Cast " + std::string(verb) + " at a square");
}

bool has_condition(const CombatSession &c, EntityId id, std::string_view label)
{
    const auto conditions = unit(c, id).conditions;
    return std::any_of(conditions.begin(), conditions.end(),
                       [&](const auto &condition)
                       {
                           return condition.source == label;
                       });
}

// Ends turns until the creature's next turn begins.
void reach(CombatSession &c, EntityId id)
{
    do
    {
        check(submit(c, "end"), "End a turn");
    } while (c.snapshot().actor != id);
}

// Ends turns until the creature has begun that many more of its own.
void pass_rounds(CombatSession &c, EntityId id, unsigned rounds)
{
    for (unsigned n = 0; n < rounds; ++n)
    {
        reach(c, id);
    }
}

// A creature that fails every save and takes no damage of the type.
std::string immune_to(std::string_view type)
{
    return "creature immune 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
           "saves immune -10 -10 -10 -10 -10 -10\n"
           "affinity immune ward immunity " +
           std::string(type) + "\n";
}

// An Undead that fails every save.
constexpr const char *undead_bones = "creature bones 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                                     "saves bones -10 -10 -10 -10 -10 -10\n"
                                     "type bones undead\n";

// The cantrip tiers the game reaches: it stops at level 15, before the fourth.
struct Tier
{
    unsigned level{};
    int dice{};
};

const std::vector<Tier> &tiers()
{
    static const std::vector<Tier> reached{{1, 1}, {4, 1}, {5, 2}, {10, 2}, {11, 3}};
    return reached;
}

struct Cantrip
{
    std::string klass, verb;
    std::vector<std::string> known;
    int sides{};
    bool touch{};
    bool evocation{};
};

// Empowered Evocation (SRD 5.2.1 p. 82): from level 10 the Wizard here, an
// Evoker, adds its Intelligence modifier (5) to an Evocation's damage.
int evokers_bonus(const Cantrip &cantrip, unsigned level)
{
    return cantrip.klass == "wizard" && cantrip.evocation && level >= 10 ? 5 : 0;
}

// A cantrip cast at one creature rolls one damage die at level 1, two from
// level 5 and three from level 11, and deals their total, with an Evoker's
// bonus on an Evocation. (Seed 1 rolls no 8
// for Sorcerous Burst, which would add a die.)
void cantrips_roll_a_die_for_each_tier()
{
    const auto module = rules();
    const std::vector<std::string> wizard_bolts{"fire_bolt", "ray_of_frost", "chill_touch"};
    const std::vector<std::string> wizard_touches{"shocking_grasp", "poison_spray", "acid_splash"};
    const std::vector<std::string> bard_songs{"vicious_mockery", "starry_wisp"};
    const std::vector<std::string> sorcerer_spells{"sorcerous_burst", "fire_bolt", "ray_of_frost",
                                                   "shocking_grasp"};
    const std::vector<std::string> cleric_prayers{"sacred_flame", "guidance", "resistance"};
    const std::vector<Cantrip> cantrips{
        {"wizard", "fire_bolt", wizard_bolts, 10, false, true},
        {"wizard", "ray_of_frost", wizard_bolts, 8, false, true},
        {"wizard", "chill_touch", wizard_bolts, 10, true},
        {"wizard", "shocking_grasp", wizard_touches, 8, true, true},
        {"wizard", "poison_spray", wizard_touches, 12, false},
        {"cleric", "sacred_flame", cleric_prayers, 8, false},
        {"bard", "vicious_mockery", bard_songs, 6, false},
        {"bard", "starry_wisp", bard_songs, 8, false},
        {"sorcerer", "sorcerous_burst_fire", sorcerer_spells, 8, false},
    };
    for (const auto &cantrip : cantrips)
    {
        for (const auto &tier : tiers())
        {
            const auto hero = caster(cantrip.klass, tier.level, cantrip.known, {});
            Cell cell{4, 2};
            if (cantrip.touch)
            {
                cell.x = 2;
            }
            auto c = fight(*module, hero, {{98, "feeble", cell}});
            const auto rolled = dice_of(
                [&]
                {
                    cast(*c, cantrip.verb, 98);
                });
            const auto what = cantrip.verb + " at level " + std::to_string(tier.level);
            check(count_of(rolled, cantrip.sides) == tier.dice, what + " rolls its tier's dice");
            check(lost(*c, 98) ==
                          sum_of(rolled, cantrip.sides) + evokers_bonus(cantrip, tier.level) &&
                      lost(*c, 98) >= tier.dice,
                  what + " deals the dice's total");
        }
    }
}

// Acid Splash, the area cantrip, grows on the same steps.
void acid_splash_rolls_a_die_for_each_tier()
{
    const auto module = rules();
    for (const auto &tier : tiers())
    {
        const auto hero =
            caster("wizard", tier.level, {"acid_splash", "fire_bolt", "ray_of_frost"}, {});
        auto c = fight(*module, hero, {{98, "feeble", {4, 2}}});
        const auto rolled = dice_of(
            [&]
            {
                cast_at(*c, "acid_splash", Cell{4, 2});
            });
        const auto what = "Acid Splash at level " + std::to_string(tier.level);
        check(count_of(rolled, 6) == tier.dice, what + " rolls its tier's dice once for the area");
        const Cantrip splash{"wizard", "acid_splash", {}, 6, false, true};
        check(lost(*c, 98) == sum_of(rolled, 6) + evokers_bonus(splash, tier.level) &&
                  lost(*c, 98) >= tier.dice,
              what + " deals the dice's total on a failed save");
    }
}

// Aims every beam, dart or ray of a spell that is aimed one at a time at the
// same creature.
void cast_all_at(CombatSession &c, std::string_view verb, EntityId target)
{
    cast(c, verb, target);
    while (c.snapshot().spell_targeting)
    {
        cast(c, verb, target);
    }
}

struct BlastTier
{
    unsigned level{};
    int beams{}, bonus{};
};

// Eldritch Blast grows by beams, not dice: each beam is its own attack roll
// for 1d10. The default level-ups take Agonizing Blast, which adds the
// Charisma modifier (+5 from the level-4 improvement) to each beam.
void eldritch_blast_fires_a_beam_for_each_tier()
{
    const auto module = rules();
    const std::vector<BlastTier> blasts{{1, 1, 0}, {5, 2, 5}, {11, 3, 5}};
    for (const auto &blast : blasts)
    {
        const auto hero = caster("warlock", blast.level, {"eldritch_blast", "chill_touch"},
                                 {"hex", "hellish_rebuke"});
        auto c = fight(*module, hero, {{98, "dummy", {4, 2}}});
        const auto rolled = dice_of(
            [&]
            {
                cast_all_at(*c, "eldritch_blast", 98);
            });
        const auto what = "Eldritch Blast at level " + std::to_string(blast.level);
        check(count_of(rolled, 20) == blast.beams, what + " makes an attack roll for each beam");
        check(count_of(rolled, 10) == blast.beams, what + " rolls 1d10 for each beam");
        check(lost(*c, 98) == sum_of(rolled, 10) + blast.beams * blast.bonus,
              what + " deals every beam's damage");
    }
}

// A beam aimed at a creature that an earlier beam dropped turns to the
// nearest foe instead of being wasted.
void eldritch_blast_beam_turns_from_a_fallen_foe()
{
    const auto module = rules();
    const auto hero =
        caster("warlock", 5, {"eldritch_blast", "chill_touch"}, {"hex", "hellish_rebuke"});
    auto c = fight(*module, hero, {{98, "weakling", {4, 2}}, {99, "dummy", {5, 2}}});
    const auto rolled = dice_of(
        [&]
        {
            cast_all_at(*c, "eldritch_blast", 98);
        });
    check(unit(*c, 98).dead, "The first beam drops the weakling");
    check(count_of(rolled, 10) == 2, "Both beams are rolled");
    check(lost(*c, 99) == rolled.back().result + 5,
          "The second beam's 1d10 and Agonizing Blast land on the other foe");
}

struct ClubTier
{
    unsigned level{};
    int sides{}, modifier{};
};

// Shillelagh's die is a d8, a d10 from level 5 and a d12 from level 11, with
// the Wisdom modifier (+4, then +5 from the level-4 improvement).
void shillelagh_die_grows_with_each_tier()
{
    const auto module = rules();
    const std::vector<ClubTier> clubs{{1, 8, 4}, {4, 8, 5}, {5, 10, 5}, {10, 10, 5}, {11, 12, 5}};
    for (const auto &club : clubs)
    {
        const auto hero =
            caster("druid", club.level, {"shillelagh", "produce_flame"}, {"cure_wounds"});
        auto c = fight(*module, hero, {{98, "dummy", {2, 2}}}, 1, {"quarterstaff"});
        cast(*c, "shillelagh");
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "melee", 98);
            });
        const auto what = "Shillelagh at level " + std::to_string(club.level);
        check(rolled.size() == 2 && count_of(rolled, club.sides) == 1,
              what + " rolls one die of its tier's size");
        check(lost(*c, 98) == sum_of(rolled, club.sides) + club.modifier,
              what + " deals the die and the Wisdom modifier");
    }
}

// True Strike adds 1d6 Radiant from level 5 and 2d6 from level 11: a creature
// immune to Radiant damage takes exactly that much less than another.
void true_strike_adds_radiant_dice_by_tier()
{
    const auto module = rules(immune_to("radiant"));
    for (const auto &tier : tiers())
    {
        const auto hero =
            caster("wizard", tier.level, {"true_strike", "fire_bolt", "ray_of_frost"}, {});
        auto open = fight(*module, hero, {{98, "feeble", {2, 2}}}, 1, {"dagger"});
        auto warded = fight(*module, hero, {{98, "immune", {2, 2}}}, 1, {"dagger"});
        const auto rolled = dice_of(
            [&]
            {
                cast(*open, "true_strike", 98);
            });
        cast(*warded, "true_strike", 98);
        const auto what = "True Strike at level " + std::to_string(tier.level);
        check(count_of(rolled, 6) == tier.dice - 1, what + " rolls a d6 for each tier above one");
        check(lost(*warded, 98) > 0 && lost(*open, 98) == lost(*warded, 98) + sum_of(rolled, 6),
              what + " adds the d6s as Radiant damage");
    }
}

Character flame_druid()
{
    return caster("druid", 1, {"shillelagh", "produce_flame"}, {"cure_wounds"});
}

// Hurling Produce Flame is a ranged spell attack for 1d8 Fire damage.
void produce_flame_hurl_is_a_fire_attack()
{
    const auto module = rules(immune_to("fire"));
    const auto hero = flame_druid();
    const auto hurl_at = [&](const std::string &foe)
    {
        auto c = fight(*module, hero, {{98, foe, {6, 2}}});
        cast(*c, "produce_flame");
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "hurl_flame", 98);
            });
        check(count_of(rolled, 20) == 1, "The hurl makes one attack roll");
        return std::pair{rolled, lost(*c, 98)};
    };
    const auto [hit, burned] = hurl_at("dummy");
    check(hit.size() == 2 && count_of(hit, 8) == 1 && burned == sum_of(hit, 8),
          "A hit deals 1d8 damage");
    const auto [warded, unburned] = hurl_at("immune");
    check(count_of(warded, 8) == 1 && unburned == 0, "The damage is Fire");
    const auto [missed, unhurt] = hurl_at("armored");
    check(missed.size() == 1 && unhurt == 0, "A miss deals nothing");
}

// The hurl grows as every cantrip does, 2d8 at level 5 and 3d8 at 11, and takes
// Potent Spellcasting's Wisdom modifier from level 7.
void produce_flame_hurl_grows_with_each_tier()
{
    const auto module = rules();
    for (const auto &tier : tiers())
    {
        const auto hero =
            caster("druid", tier.level, {"shillelagh", "produce_flame"}, {"cure_wounds"});
        const auto &grants = hero.sheet().grants;
        const bool potent = std::any_of(grants.begin(), grants.end(),
                                        [](const auto &grant)
                                        {
                                            return grant.id == "fury:potent_spellcasting";
                                        });
        check(potent == (tier.level >= 7), "The Druid chose Potent Spellcasting at level 7");
        auto c = fight(*module, hero, {{98, "dummy", {6, 2}}});
        cast(*c, "produce_flame");
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "hurl_flame", 98);
            });
        const int wisdom = (hero.sheet().scores[Ability::wisdom] - 10) / 2;
        check(count_of(rolled, 8) == tier.dice, "The hurl rolls its tier's dice");
        check(lost(*c, 98) == sum_of(rolled, 8) + (potent ? wisdom : 0),
              "Potent Spellcasting adds the Wisdom modifier");
    }
}

// The flame burns for 10 minutes: 100 rounds after the cast it is gone, and
// with it the hurl.
void produce_flame_burns_for_ten_minutes()
{
    const auto module = rules();
    auto c = fight(*module, flame_druid(), {{98, "dummy", {6, 2}}});
    cast(*c, "produce_flame");
    pass_rounds(*c, 1, 99);
    check(has_condition(*c, 1, "Produce Flame") && offered(*c, "hurl_flame", 98),
          "The flame still burns 99 rounds later");
    pass_rounds(*c, 1, 1);
    check(!has_condition(*c, 1, "Produce Flame") && !offered(*c, "hurl_flame", 98),
          "The flame is out after 10 minutes");
}

// Casting Produce Flame again replaces the flame: its 10 minutes start anew.
void produce_flame_cast_again_starts_anew()
{
    const auto module = rules();
    auto c = fight(*module, flame_druid(), {{98, "dummy", {6, 2}}});
    cast(*c, "produce_flame");
    pass_rounds(*c, 1, 60);
    cast(*c, "produce_flame");
    const auto conditions = unit(*c, 1).conditions;
    check(std::count_if(conditions.begin(), conditions.end(),
                        [](const auto &condition)
                        {
                            return condition.source == "Produce Flame";
                        }) == 1,
          "The second flame replaces the first");
    pass_rounds(*c, 1, 99);
    check(has_condition(*c, 1, "Produce Flame"), "The new flame outlasts the old one's time");
    pass_rounds(*c, 1, 1);
    check(!has_condition(*c, 1, "Produce Flame"), "The new flame burns for its own 10 minutes");
}

Character burst_sorcerer(bool gifted = true)
{
    return caster("sorcerer", 1, {"sorcerous_burst", "fire_bolt", "ray_of_frost", "shocking_grasp"},
                  {"magic_missile", "burning_hands"}, gifted);
}

// Sorcerous Burst deals its 1d8 as the type chosen with the cast.
void sorcerous_burst_deals_the_chosen_type()
{
    const auto module = rules(immune_to("cold"));
    const auto hero = burst_sorcerer();
    const auto burst = [&](std::string_view verb)
    {
        auto c = fight(*module, hero, {{98, "immune", {4, 2}}});
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, verb, 98);
            });
        check(count_of(rolled, 8) == 1, "Seed 1 rolls a single d8, below 8");
        return std::pair{sum_of(rolled, 8), lost(*c, 98)};
    };
    const auto [fire_die, fire_damage] = burst("sorcerous_burst_fire");
    check(fire_damage == fire_die && fire_damage > 0, "The Fire burst deals its d8");
    const auto [cold_die, cold_damage] = burst("sorcerous_burst_cold");
    check(cold_die == fire_die && cold_damage == 0, "The Cold burst is stopped by Cold immunity");
}

// The d8s of a Sorcerous Burst cast on an open field with the seed.
std::vector<int> burst_dice(const RulesModule &module, const Character &hero, std::uint64_t seed)
{
    auto c = fight(module, hero, {{98, "dummy", {4, 2}}}, seed);
    const auto rolled = dice_of(
        [&]
        {
            cast(*c, "sorcerous_burst_fire", 98);
        });
    std::vector<int> eights;
    for (const auto &die : rolled)
    {
        if (die.sides == 8)
        {
            eights.push_back(die.result);
        }
    }
    check(lost(*c, 98) == sum_of(rolled, 8), "The burst deals every d8 it rolls");
    return eights;
}

// Each 8 rolled adds another d8, up to the spellcasting modifier (+4 here).
void sorcerous_burst_rolls_again_on_an_eight()
{
    const auto module = rules();
    const auto hero = burst_sorcerer();
    check(burst_dice(*module, hero, 1) == std::vector<int>{4}, "No 8, no more dice");
    check(burst_dice(*module, hero, 3) == std::vector<int>{8, 7}, "An 8 adds one d8");
    check(burst_dice(*module, hero, 32) == std::vector<int>{8, 8, 2},
          "An 8 on the added die adds another");
}

// With a +1 modifier only one d8 is added, even when it too shows an 8.
void sorcerous_burst_stops_at_the_casting_modifier()
{
    const auto module = rules();
    const auto hero = burst_sorcerer(false);
    for (std::uint64_t seed = 1; seed < 2000; ++seed)
    {
        const auto dice = burst_dice(*module, hero, seed);
        check(dice.size() <= 2, "A +1 modifier adds one die at most");
        if (dice == std::vector<int>{8, 8})
        {
            return;
        }
    }
    throw std::runtime_error("No seed rolls two 8s for Sorcerous Burst");
}

Character bard()
{
    return caster("bard", 1, {"vicious_mockery", "starry_wisp"},
                  {"bane", "sleep", "hideous_laughter", "heroism"});
}

// Vicious Mockery deals 1d6 Psychic damage on a failed Wisdom save and nothing
// on a success.
void vicious_mockery_hurts_only_on_a_failed_save()
{
    const auto module = rules(immune_to("psychic"));
    const auto hero = bard();
    const auto mock = [&](const std::string &foe)
    {
        auto c = fight(*module, hero, {{98, foe, {4, 2}}});
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "vicious_mockery", 98);
            });
        check(count_of(rolled, 20) == 1, "The target makes one save");
        return std::pair{rolled, lost(*c, 98)};
    };
    const auto [failed, hurt] = mock("feeble");
    check(count_of(failed, 6) == 1 && hurt == sum_of(failed, 6), "A failed save takes the 1d6");
    const auto [saved, unhurt] = mock("stalwart");
    check(unhurt == 0, "A made save takes nothing");
    const auto [warded, immune] = mock("immune");
    check(count_of(warded, 6) == 1 && immune == 0, "The damage is Psychic");
}

// The d20s the acting creature rolls for a melee attack on the caster.
int attack_d20s(CombatSession &c)
{
    return count_of(dice_of(
                        [&]
                        {
                            cast(c, "melee", 1);
                        }),
                    20);
}

// A mocked creature rolls its next attack with Disadvantage (two d20s), and
// only that one.
void vicious_mockery_gives_the_next_attack_disadvantage()
{
    const auto module = rules();
    auto c = fight(*module, bard(), {{98, "feeble", {2, 2}}});
    cast(*c, "vicious_mockery", 98);
    reach(*c, 98);
    check(attack_d20s(*c) == 2, "The mocked creature's attack rolls two d20s");
    reach(*c, 98);
    check(attack_d20s(*c) == 1, "Its following attack is an ordinary one");
}

// A creature that saves, or that lets its next turn pass without attacking,
// attacks normally afterwards.
void vicious_mockery_disadvantage_ends_with_the_next_turn()
{
    const auto module = rules();
    auto saved = fight(*module, bard(), {{98, "stalwart", {2, 2}}});
    cast(*saved, "vicious_mockery", 98);
    reach(*saved, 98);
    check(attack_d20s(*saved) == 1, "A creature that saved attacks normally");
    auto waited = fight(*module, bard(), {{98, "feeble", {2, 2}}});
    cast(*waited, "vicious_mockery", 98);
    reach(*waited, 98);
    reach(*waited, 98);
    check(attack_d20s(*waited) == 1, "The Disadvantage ends with the creature's next turn");
}

// The save DC of every caster here through level 4: 8, the Proficiency Bonus
// of 2 and the modifier of +4.
constexpr int save_dc = 14;

// Starry Wisp is a ranged spell attack for 1d8 Radiant damage.
void starry_wisp_deals_radiant_damage_on_a_hit()
{
    const auto module = rules(immune_to("radiant"));
    const auto wisp_at = [&](const std::string &foe)
    {
        auto c = fight(*module, bard(), {{98, foe, {4, 2}}});
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "starry_wisp", 98);
            });
        return std::pair{rolled, lost(*c, 98)};
    };
    const auto [hit, burned] = wisp_at("dummy");
    check(count_of(hit, 8) == 1 && burned == sum_of(hit, 8), "A hit deals 1d8 damage");
    const auto [warded, unburned] = wisp_at("immune");
    check(count_of(warded, 8) == 1 && unburned == 0, "The damage is Radiant");
    const auto [missed, unhurt] = wisp_at("armored");
    check(count_of(missed, 8) == 0 && unhurt == 0, "A miss deals nothing");
}

// A creature the wisp has lit gains nothing from turning Invisible until the
// end of the bard's next turn: it can be seen, so Hideous Laughter can be cast
// at it.
void starry_wisp_lights_an_invisible_creature()
{
    const auto module = rules("creature sneak 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 0 1 0\n"
                              "innate sneak Invisibility 2 action invisibility\n");
    const auto hidden_from_bard = [&](bool lit)
    {
        auto c = fight(*module, bard(), {{98, "sneak", {4, 2}}});
        if (lit)
        {
            cast(*c, "starry_wisp", 98);
        }
        reach(*c, 98);
        cast(*c, "invisibility_innate", 98);
        return c;
    };
    auto unlit = hidden_from_bard(false);
    reach(*unlit, 1);
    check(has_condition(*unlit, 98, "Invisible") && !offered(*unlit, "hideous_laughter", 98),
          "An unlit Invisible creature cannot be seen");
    auto lit = hidden_from_bard(true);
    reach(*lit, 1);
    check(has_condition(*lit, 98, "Invisible") && offered(*lit, "hideous_laughter", 98),
          "A lit creature is seen though Invisible");
    reach(*lit, 1);
    check(has_condition(*lit, 98, "Invisible") && !offered(*lit, "hideous_laughter", 98),
          "The light goes out at the end of the bard's next turn");
}

Character cleric(unsigned level = 1)
{
    return caster("cleric", level, {"sacred_flame", "guidance", "resistance"},
                  {"bless", "bane", "sanctuary", "guiding_bolt"});
}

// Bless adds 1d4 to a saving throw and Bane subtracts it: a creature with no
// bonus to its save resists Sacred Flame on d20 + d4, or d20 - d4, against 14.
void bless_and_bane_change_saving_throws()
{
    const auto module = rules();
    const auto hero = cleric();
    for (const auto &[verb, sign] : {std::pair{"bless", 1}, std::pair{"bane", -1}})
    {
        bool die_decided = false;
        for (std::uint64_t seed = 1; seed <= 60; ++seed)
        {
            auto c = fight(*module, hero, {{98, "wavering", {4, 2}}}, seed);
            cast(*c, verb, 98);
            cast(*c, "spell_cast");
            reach(*c, 1);
            const auto rolled = dice_of(
                [&]
                {
                    cast(*c, "sacred_flame", 98);
                });
            if (count_of(rolled, 4) == 0)
            {
                check(sign < 0, "Bless needs no save");
                continue; // It made its Charisma save against Bane.
            }
            const int natural = sum_of(rolled, 20);
            const bool saved = natural + sign * sum_of(rolled, 4) >= save_dc;
            check((lost(*c, 98) == 0) == saved,
                  std::string(verb) + " applies its d4 to the saving throw");
            die_decided = die_decided || saved != (natural >= save_dc);
        }
        check(die_decided, std::string(verb) + "'s d4 turns some seed's save");
    }
}

// A creature that makes its Charisma save is not baned: its next save rolls no
// d4.
void bane_spares_a_creature_that_saves()
{
    const auto module = rules();
    auto c = fight(*module, cleric(), {{98, "stalwart", {4, 2}}, {97, "feeble", {4, 4}}});
    cast(*c, "bane", 98);
    cast(*c, "bane", 97);
    cast(*c, "spell_cast");
    reach(*c, 1);
    const auto after = c->save();
    const auto d4s_against_flame = [&](EntityId foe)
    {
        auto again = module->restore(after);
        return count_of(dice_of(
                            [&]
                            {
                                cast(*again, "sacred_flame", foe);
                            }),
                        4);
    };
    check(d4s_against_flame(98) == 0, "A made save leaves the creature free of Bane");
    check(d4s_against_flame(97) == 1, "A failed one does not");
}

// Bless helps its own caster keep Concentration: DC 10, on d20 + 1d4 and the
// Constitution modifier.
void bless_helps_concentration_saves()
{
    const auto module = rules();
    const auto hero = cleric();
    const int constitution = hero.sheet().saving_throws[Ability::constitution];
    bool die_decided = false;
    for (std::uint64_t seed = 1; seed <= 60; ++seed)
    {
        auto c = fight(*module, hero, {{98, "brute", {2, 2}}}, seed);
        cast(*c, "bless", 1);
        cast(*c, "spell_cast");
        reach(*c, 98);
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "melee", 1);
            });
        if (lost(*c, 1) == 0)
        {
            continue; // A natural 1 misses.
        }
        const int unblessed = rolled.back().result + constitution;
        check(rolled.back().sides == 20 && count_of(rolled, 4) == 1, "The save rolls Bless's d4");
        const bool kept = unblessed + sum_of(rolled, 4) >= 10;
        check(has_condition(*c, 1, "Concentrating") == kept, "The d4 counts toward the save");
        die_decided = die_decided || kept != (unblessed >= 10);
    }
    check(die_decided, "Bless saves the Concentration on some seed");
}

bool shows_effect(const CombatSession &c, EntityId id, std::string_view name)
{
    const auto effects = unit(c, id).status_effects;
    return std::any_of(effects.begin(), effects.end(),
                       [&](const auto &effect)
                       {
                           return effect.name.source == name;
                       });
}

struct GroupSpell
{
    std::string klass, verb, effect;
    int creatures{};
    Side side{};
};

// A spell on several creatures takes one more from a level-2 slot.
void a_higher_slot_adds_a_creature()
{
    const auto module = rules();
    const std::vector<GroupSpell> spells{
        {"cleric", "bless", "Bless", 3, Side::party},
        {"cleric", "bane", "Bane", 3, Side::opposition},
        {"bard", "heroism", "Heroism", 1, Side::party},
        {"bard", "longstrider", "Longstrider", 1, Side::party},
        {"bard", "hideous_laughter", "Prone and Incapacitated (laughing)", 1, Side::opposition},
    };
    const auto priest = cleric(3);
    const auto singer = caster("bard", 3, {"vicious_mockery", "starry_wisp"},
                               {"longstrider", "sleep", "hideous_laughter", "heroism"});
    for (const auto &spell : spells)
    {
        const std::vector<Foe> targets{
            {95, "feeble", {0, 1}, spell.side}, {96, "feeble", {1, 1}, spell.side},
            {97, "feeble", {2, 1}, spell.side}, {98, "feeble", {2, 2}, spell.side},
            {99, "feeble", {2, 3}, spell.side}, {90, "dummy", {15, 7}}};
        const auto affected = [&](const std::string &verb)
        {
            auto c = fight(*module, spell.klass == "cleric" ? priest : singer, targets);
            cast(*c, verb, targets.front().id);
            for (std::size_t n = 1; c->snapshot().spell_targeting; ++n)
            {
                cast(*c, verb, targets.at(n).id);
            }
            return std::count_if(targets.begin(), targets.end(),
                                 [&](const Foe &target)
                                 {
                                     return shows_effect(*c, target.id, spell.effect);
                                 });
        };
        check(affected(spell.verb) == spell.creatures, spell.verb + " from its own slot");
        check(affected(spell.verb + "_2") == spell.creatures + 1,
              spell.verb + " from a level-2 slot takes one creature more");
    }
}

struct DiceSpell
{
    std::string klass, verb;
    int sides{}, dice{};
    bool area{};
};

// A damaging spell rolls its dice, one more from a level-2 slot, and deals
// their total to a creature it hits or that fails its save.
void a_higher_slot_adds_a_damage_die()
{
    const auto module = rules();
    const std::vector<DiceSpell> spells{
        {"wizard", "burning_hands", 6, 3, true},       {"wizard", "thunderwave", 8, 2, true},
        {"wizard", "chromatic_orb_fire", 8, 3, false}, {"wizard", "ray_of_sickness", 8, 2, false},
        {"cleric", "guiding_bolt", 6, 4, false},
    };
    const auto priest = cleric(3);
    const auto mage = caster("wizard", 3, {"fire_bolt", "ray_of_frost", "chill_touch"},
                             {"burning_hands", "thunderwave", "chromatic_orb", "ray_of_sickness"});
    for (const auto &spell : spells)
    {
        for (const int extra : {0, 1})
        {
            const auto verb = spell.verb + (extra ? "_2" : "");
            auto c =
                fight(*module, spell.klass == "cleric" ? priest : mage, {{98, "feeble", {2, 2}}});
            const auto rolled = dice_of(
                [&]
                {
                    if (spell.area)
                    {
                        cast_at(*c, verb, Cell{2, 2});
                    }
                    else
                    {
                        cast(*c, verb, 98);
                    }
                });
            check(count_of(rolled, spell.sides) == spell.dice + extra, verb + " rolls its dice");
            check(lost(*c, 98) == sum_of(rolled, spell.sides), verb + " deals their total");
        }
    }
}

Character level_three_wizard()
{
    return caster("wizard", 3, {"fire_bolt", "ray_of_frost", "chill_touch"},
                  {"magic_missile", "false_life", "fog_cloud", "ice_knife"});
}

// Magic Missile throws three darts of 1d4 + 1, and a fourth from a level-2 slot.
void magic_missile_adds_a_dart_from_a_higher_slot()
{
    const auto module = rules();
    const auto mage = level_three_wizard();
    for (const auto &[verb, darts] :
         {std::pair{"magic_missile", 3}, std::pair{"magic_missile_2", 4}})
    {
        auto c = fight(*module, mage, {{98, "dummy", {4, 2}}});
        const auto rolled = dice_of(
            [&]
            {
                cast_all_at(*c, verb, 98);
            });
        check(count_of(rolled, 4) == darts, std::string(verb) + " rolls a d4 for each dart");
        check(lost(*c, 98) == sum_of(rolled, 4) + darts, std::string(verb) + " deals every dart");
    }
}

// False Life gives 2d4 + 4 Temporary Hit Points, 5 more from a level-2 slot.
void false_life_gives_five_more_from_a_higher_slot()
{
    const auto module = rules();
    const auto mage = level_three_wizard();
    for (const auto &[verb, bonus] : {std::pair{"false_life", 4}, std::pair{"false_life_2", 9}})
    {
        auto c = fight(*module, mage, {{98, "dummy", {4, 2}}});
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, verb);
            });
        check(count_of(rolled, 4) == 2 &&
                  unit(*c, 1).temporary_hp.amount == sum_of(rolled, 4) + bonus,
              std::string(verb) + " gives its Temporary Hit Points");
    }
}

// Fog Cloud's sphere has a 20-foot radius, 40 feet from a level-2 slot.
void fog_cloud_grows_from_a_higher_slot()
{
    const auto module = rules();
    const auto mage = level_three_wizard();
    for (const auto &[verb, squares] : {std::pair{"fog_cloud", 4}, std::pair{"fog_cloud_2", 8}})
    {
        auto c = fight(*module, mage, {{98, "dummy", {4, 2}}});
        const Cell center{6, 2};
        cast_at(*c, verb, center);
        const auto fog = c->snapshot().obscured;
        const auto foggy = [&](int east)
        {
            return std::find(fog.begin(), fog.end(), Cell{center.x + east, center.y}) != fog.end();
        };
        check(foggy(squares) && !foggy(squares + 1), std::string(verb) + " fills its radius");
    }
}

// Divine Smite adds 2d8 Radiant to a hit, 1d8 more from a level-2 slot and 1d8
// more against an Undead.
void divine_smite_adds_radiant_dice()
{
    const auto module = rules(undead_bones + immune_to("radiant"));
    const auto paladin = caster("paladin", 5, {}, {"divine_smite", "bless"});
    const auto smite = [&](std::string_view verb, const std::string &foe)
    {
        auto c = fight(*module, paladin, {{98, foe, {2, 2}}}, 1, {"longsword"});
        cast(*c, "melee", 98);
        const int struck = lost(*c, 98);
        check(struck > 0, "The longsword hits");
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, verb, 98);
            });
        const int radiant = lost(*c, 98) - struck;
        check(radiant == (foe == "immune" ? 0 : sum_of(rolled, 8)), "The smite deals its d8s");
        return count_of(rolled, 8);
    };
    check(smite("divine_smite", "dummy") == 2, "2d8 from a level-1 slot");
    check(smite("divine_smite_2", "dummy") == 3, "3d8 from a level-2 slot");
    check(smite("divine_smite", "bones") == 3, "1d8 more against an Undead");
    check(smite("divine_smite", "immune") == 2, "The damage is Radiant");
}

// Chromatic Orb deals the type chosen with the cast, and nothing on a miss.
void chromatic_orb_deals_the_chosen_type()
{
    const auto module = rules(immune_to("cold"));
    const auto mage = caster("wizard", 1, {"fire_bolt", "ray_of_frost", "chill_touch"},
                             {"chromatic_orb", "magic_missile"});
    const auto orb_at = [&](std::string_view verb, const std::string &foe)
    {
        auto c = fight(*module, mage, {{98, foe, {4, 2}}});
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, verb, 98);
            });
        return std::pair{rolled, lost(*c, 98)};
    };
    const auto [fire, burned] = orb_at("chromatic_orb_fire", "immune");
    check(count_of(fire, 8) == 3 && burned == sum_of(fire, 8), "The Fire orb deals 3d8");
    const auto [cold, unhurt] = orb_at("chromatic_orb_cold", "immune");
    check(count_of(cold, 8) == 3 && unhurt == 0, "Cold immunity stops the Cold orb");
    const auto [missed, untouched] = orb_at("chromatic_orb_fire", "armored");
    check(count_of(missed, 8) == 0 && untouched == 0, "A miss deals nothing");
}

// Ice Knife deals 1d10 Piercing on a hit, then its burst 2d6 Cold (3d6 from a
// level-2 slot) to each creature within 5 feet of the target that fails its
// save, friends too.
void ice_knife_bursts_around_its_target()
{
    const auto module = rules();
    const auto mage = level_three_wizard();
    for (const auto &[verb, cold_dice] : {std::pair{"ice_knife", 2}, std::pair{"ice_knife_2", 3}})
    {
        auto c = fight(*module, mage,
                       {{98, "feeble", {6, 3}},
                        {97, "feeble", {7, 3}},
                        {96, "stalwart", {6, 4}},
                        {95, "feeble", {8, 3}},
                        {2, "feeble", {5, 3}, Side::party}});
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, verb, 98);
            });
        const int cold = sum_of(rolled, 6);
        check(count_of(rolled, 10) == 1 && count_of(rolled, 6) == cold_dice,
              std::string(verb) + " rolls 1d10 and its Cold dice");
        check(lost(*c, 98) == sum_of(rolled, 10) + cold,
              "The target takes the knife and the burst");
        check(lost(*c, 97) == cold && lost(*c, 2) == cold, "Creatures beside it take the burst");
        check(lost(*c, 96) == 0, "A made save takes nothing");
        check(lost(*c, 95) == 0, "10 feet away is outside the burst");
    }
}

// The burst has the Cold type, the knife the Piercing one, and a knife that
// misses still bursts.
void ice_knife_types_and_a_miss()
{
    const auto module = rules(immune_to("cold") + "saves armored -10 -10 -10 -10 -10 -10\n");
    const auto mage = caster("wizard", 1, {"fire_bolt", "ray_of_frost", "chill_touch"},
                             {"ice_knife", "magic_missile"});
    auto hit = fight(*module, mage, {{98, "immune", {4, 2}}});
    const auto pierced = dice_of(
        [&]
        {
            cast(*hit, "ice_knife", 98);
        });
    check(count_of(pierced, 10) == 1 && lost(*hit, 98) == sum_of(pierced, 10),
          "Cold immunity stops the burst, not the knife");
    auto missed = fight(*module, mage, {{98, "armored", {4, 2}}});
    const auto burst = dice_of(
        [&]
        {
            cast(*missed, "ice_knife", 98);
        });
    check(count_of(burst, 10) == 0 && lost(*missed, 98) == sum_of(burst, 6) &&
              lost(*missed, 98) > 0,
          "A miss deals the burst alone");
}

// The wizard's sheet with `spells` prepared, each one its book lacks written over
// the latest it holds, whose level allows any of them.
CharacterSheet with_spells(const Character &wizard, const std::vector<std::string> &spells)
{
    auto sheet = wizard.sheet();
    auto &prepared = sheet.prepared_spells;
    const auto wanted = [&](const std::string &spell)
    {
        return std::find(spells.begin(), spells.end(), spell) != spells.end();
    };
    for (const auto &spell : spells)
    {
        const bool held = std::any_of(sheet.grants.begin(), sheet.grants.end(),
                                      [&](const auto &grant)
                                      {
                                          return grant.id == "spell:" + spell;
                                      });
        if (!held)
        {
            const auto entry =
                std::find_if(sheet.grants.rbegin(), sheet.grants.rend(),
                             [&](const auto &grant)
                             {
                                 return grant.id.starts_with("spell:") &&
                                        !wanted(grant.id.substr(6)) &&
                                        grant.source_id == "class:wizard:spellcasting" &&
                                        grant.choices.contains("access") &&
                                        grant.choices.at("access") == "spellbook";
                             });
            check(entry != sheet.grants.rend(), "A book entry to replace");
            std::replace(prepared.begin(), prepared.end(), entry->id.substr(6), spell);
            entry->id = "spell:" + spell;
        }
        if (std::find(prepared.begin(), prepared.end(), spell) == prepared.end())
        {
            const auto unwanted = std::find_if_not(prepared.begin(), prepared.end(), wanted);
            check(unwanted != prepared.end(), "A prepared spell to replace");
            *unwanted = spell;
        }
    }
    return sheet;
}

struct Hero
{
    EntityId id{};
    CharacterSheet sheet;
    Cell cell;
    Side side{Side::party};
};

// A fight with several characters, stopped at the first turn.
std::unique_ptr<CombatSession> meet(const RulesModule &module, const std::vector<Hero> &heroes,
                                    const std::vector<Foe> &foes, std::uint64_t seed = 1)
{
    Encounter encounter;
    encounter.battlefield = Battlefield{16, 8, std::vector<Terrain>(128)};
    const std::vector<std::string> no_gear;
    for (const auto &hero : heroes)
    {
        Participant member;
        member.id = hero.id;
        member.definition = "campaign-character";
        member.name = "Hero" + std::to_string(hero.id);
        member.side = hero.side;
        member.cell = hero.cell;
        member.character_profile = module.character_profile(hero.sheet, no_gear).data;
        encounter.participants.push_back(std::move(member));
    }
    for (const auto &foe : foes)
    {
        Participant other;
        other.id = foe.id;
        other.definition = foe.definition;
        other.name = "Foe" + std::to_string(foe.id);
        other.side = foe.side;
        other.cell = foe.cell;
        encounter.participants.push_back(std::move(other));
    }
    return module.create(encounter, seed);
}

void to_turn(CombatSession &c, EntityId id)
{
    while (c.snapshot().actor != id)
    {
        cast(c, "end");
    }
}

// Ice Knife's burst does not reach into a Resilient Sphere or a Forcecage's
// box, nor roll a save for a banished creature.
void ice_knife_burst_spares_the_walled_off()
{
    const auto module = rules();
    const Character apprentice = caster("wizard", 13, {"fire_bolt", "ray_of_frost", "chill_touch"},
                                        {"magic_missile", "ice_knife"});
    for (const std::string wall : {"resilient_sphere", "banishment", "forcecage_box"})
    {
        const bool box = wall == "forcecage_box";
        const auto mage = with_spells(apprentice, {"ice_knife", box ? "forcecage" : wall});
        // The 10-foot box spans columns 5 and 6: the target stands outside it.
        auto c =
            meet(*module, {{1, mage, {1, 2}}}, {{98, "feeble", {4, 2}}, {97, "feeble", {5, 2}}});
        to_turn(*c, 1);
        if (box)
        {
            cast_at(*c, wall, {5, 2});
        }
        else
        {
            cast(*c, wall, 97);
            if (c->snapshot().spell_targeting)
            {
                cast(*c, "spell_cast");
            }
        }
        reach(*c, 1);
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "ice_knife", 98);
            });
        check(lost(*c, 97) == 0, "The burst does no harm behind " + wall);
        check(count_of(rolled, 20) == 2,
              "Only the attack and the target's save are rolled, not one behind " + wall);
        check(lost(*c, 98) > 0, "The target takes the burst");
    }
}

Character warlock(unsigned level = 1)
{
    return caster("warlock", level, {"eldritch_blast", "chill_touch"}, {"hex", "hellish_rebuke"});
}

// Has the foe hit the warlock, and answers with the verb. Returns the dice
// rolled from the answer on.
std::vector<RolledDie> answer_a_hit(CombatSession &c, std::string_view answer)
{
    reach(c, 98);
    cast(c, "melee", 1);
    check(c.snapshot().reaction_pending && offered(c, "rebuke"),
          "The hurt warlock is asked about Hellish Rebuke");
    return dice_of(
        [&]
        {
            cast(c, answer);
        });
}

// Hellish Rebuke deals 2d10 Fire damage, 3d10 from a level-3 warlock's level-2
// slot, and half on a made Dexterity save.
void hellish_rebuke_burns_the_attacker()
{
    const auto module = rules();
    const auto fireproof = rules("affinity brute ward resistance fire\n");
    for (const auto &[level, dice] : {std::pair{1U, 2}, std::pair{3U, 3}})
    {
        const auto hero = warlock(level);
        const auto what = " from a level-" + std::to_string(level) + " warlock";
        auto failed = fight(*module, hero, {{98, "brute", {2, 2}}});
        const auto burned = answer_a_hit(*failed, "rebuke");
        check(count_of(burned, 10) == dice && lost(*failed, 98) == sum_of(burned, 10),
              "A failed save takes every d10" + what);
        auto saved = fight(*module, hero, {{98, "acrobat", {2, 2}}});
        const auto singed = answer_a_hit(*saved, "rebuke");
        check(count_of(singed, 10) == dice && lost(*saved, 98) == sum_of(singed, 10) / 2,
              "A made save takes half" + what);
        auto resisted = fight(*fireproof, hero, {{98, "brute", {2, 2}}});
        const auto fire = answer_a_hit(*resisted, "rebuke");
        check(lost(*resisted, 98) == sum_of(fire, 10) / 2, "Fire Resistance halves it" + what);
    }
}

// The rebuke spends the Reaction and a level-1 warlock's only slot; declining
// spends neither.
void declining_hellish_rebuke_costs_nothing()
{
    const auto module = rules();
    for (const bool rebukes : {true, false})
    {
        auto c = fight(*module, warlock(), {{98, "brute", {2, 2}}});
        answer_a_hit(*c, rebukes ? "rebuke" : "decline");
        check((lost(*c, 98) > 0) == rebukes, "Only the rebuke burns the attacker");
        check(unit(*c, 1).reaction == !rebukes, "Only the rebuke spends the Reaction");
        reach(*c, 1);
        check(offered(*c, "hex", 98) == !rebukes, "Only the rebuke spends the slot");
    }
}

// Evasion: a made Dexterity save against Hellish Rebuke takes nothing, a failed
// one half.
void evasion_answers_hellish_rebuke()
{
    const auto module = rules();
    const auto evader = caster("monk", 7, {}, {}).sheet();
    unsigned made = 0, failed = 0;
    for (std::uint64_t seed = 1; seed <= 60; ++seed)
    {
        auto c =
            meet(*module, {{1, warlock().sheet(), {1, 2}}, {98, evader, {2, 2}, Side::opposition}},
                 {}, seed);
        to_turn(*c, 98);
        cast(*c, "melee", 1);
        if (!offered(*c, "rebuke"))
        {
            continue; // The monk missed, or felled the warlock.
        }
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "rebuke");
            });
        const auto log = c->snapshot().log();
        const bool saved =
            std::any_of(log.begin(), log.end(),
                        [](const auto &line)
                        {
                            return line.find("Dexterity save") != std::string::npos &&
                                   line.find("(success)") != std::string::npos;
                        });
        ++(saved ? made : failed);
        check(lost(*c, 98) == (saved ? 0 : sum_of(rolled, 10) / 2),
              "Evasion halves the rebuke once more");
    }
    check(made && failed, "The monk makes some saves and fails others");
}

// Counterspell answers Hellish Rebuke as it does the warlock's other spells:
// the countered rebuke burns nobody and costs the Reaction but not the slot.
void hellish_rebuke_can_be_countered()
{
    const auto module = rules();
    const auto mage = with_spells(
        caster("wizard", 5, {"fire_bolt", "ray_of_frost", "chill_touch"}, {"magic_missile"}),
        {"counterspell"});
    unsigned stopped = 0, cast_through = 0;
    for (std::uint64_t seed = 1; seed <= 60; ++seed)
    {
        auto c =
            meet(*module, {{1, warlock().sheet(), {1, 2}}, {98, mage, {2, 2}, Side::opposition}},
                 {}, seed);
        to_turn(*c, 98);
        cast(*c, "melee", 1);
        if (!offered(*c, "rebuke"))
        {
            continue; // The mage missed.
        }
        cast(*c, "rebuke");
        check(c->snapshot().actor == 98 && offered(*c, "counterspell"),
              "The mage is asked about Counterspell");
        cast(*c, "counterspell");
        const bool countered = opengold::test::logged(*c, "spell dissipates");
        ++(countered ? stopped : cast_through);
        check((lost(*c, 98) == 0) == countered, "Only a rebuke that stands burns the mage");
        check(!unit(*c, 1).reaction && !unit(*c, 98).reaction, "Both Reactions are spent");
        to_turn(*c, 1);
        check(offered(*c, "hex", 98) == countered, "A countered rebuke keeps its slot");
    }
    check(stopped && cast_through, "The warlock fails some saves and makes others");
}

// The dice of the warlock's single-beam Eldritch Blast at the foe.
std::vector<RolledDie> blast(CombatSession &c, EntityId foe)
{
    return dice_of(
        [&]
        {
            cast(c, "eldritch_blast", foe);
        });
}

// Hex adds 1d6 Necrotic damage to the warlock's hits on the hexed creature,
// and to no other's.
void hex_adds_necrotic_damage_to_a_hit()
{
    const auto module = rules(immune_to("necrotic"));
    const auto hero = warlock();
    const auto hexed_blast = [&](const std::string &foe, EntityId target)
    {
        auto c = fight(*module, hero, {{98, foe, {4, 2}}, {97, "dummy", {4, 4}}});
        cast(*c, "hex", 98);
        const auto rolled = blast(*c, target);
        return std::pair{rolled, lost(*c, target)};
    };
    const auto [hit, hurt] = hexed_blast("dummy", 98);
    check(count_of(hit, 6) == 1 && hurt == sum_of(hit, 10) + sum_of(hit, 6), "A hit adds the 1d6");
    const auto [warded, spared] = hexed_blast("immune", 98);
    check(count_of(warded, 6) == 1 && spared == sum_of(warded, 10), "The 1d6 is Necrotic");
    const auto [other, plain] = hexed_blast("dummy", 97);
    check(count_of(other, 6) == 0 && plain == sum_of(other, 10), "Another creature is not hexed");
    const auto [missed, unhurt] = hexed_blast("armored", 98);
    check(count_of(missed, 6) == 0 && unhurt == 0, "A miss adds nothing");
}

// Once the hexed creature drops, a Bonus Action on a later turn moves the
// curse to another.
void hex_moves_when_its_creature_drops()
{
    const auto module = rules();
    auto c = fight(*module, warlock(), {{98, "weakling", {4, 2}}, {97, "dummy", {4, 4}}});
    cast(*c, "hex", 98);
    reach(*c, 1);
    check(!offered(*c, "hex_move"), "The curse stays while its creature stands");
    blast(*c, 98);
    check(unit(*c, 98).dead, "The blast drops the hexed creature");
    reach(*c, 1);
    cast(*c, "hex_move", 97);
    check(has_condition(*c, 97, "Hexed") && !unit(*c, 1).bonus_action,
          "Moving the curse takes the Bonus Action");
    const auto rolled = blast(*c, 97);
    check(count_of(rolled, 6) == 1 && lost(*c, 97) == sum_of(rolled, 10) + sum_of(rolled, 6),
          "The new creature takes the 1d6");
}

// Losing Concentration ends the curse.
void hex_ends_with_concentration()
{
    const auto module = rules();
    const auto hero = warlock();
    for (std::uint64_t seed = 1; seed <= 60; ++seed)
    {
        auto c = fight(*module, hero, {{98, "brute", {2, 2}}}, seed);
        cast(*c, "hex", 98);
        reach(*c, 98);
        cast(*c, "melee", 1);
        if (has_condition(*c, 1, "Concentrating"))
        {
            check(has_condition(*c, 98, "Hexed"), "Hex lasts while the warlock concentrates");
            continue;
        }
        check(!has_condition(*c, 98, "Hexed"), "The curse ends with Concentration");
        reach(*c, 1);
        check(count_of(blast(*c, 98), 6) == 0, "The blast adds no 1d6 any more");
        return;
    }
    throw std::runtime_error("No seed breaks the warlock's Concentration on Hex");
}

// Hideous Laughter: a Wisdom save at the end of each of the creature's turns
// ends it.
void hideous_laughter_ends_on_a_save_at_the_end_of_a_turn()
{
    const auto module = rules();
    const auto hero = bard();
    bool stopped = false, kept_on = false;
    for (std::uint64_t seed = 1; seed <= 60; ++seed)
    {
        auto c = fight(*module, hero, {{98, "wavering", {4, 2}}}, seed);
        cast(*c, "hideous_laughter", 98);
        if (!has_condition(*c, 98, "Prone and Incapacitated (laughing)"))
        {
            continue;
        }
        reach(*c, 98);
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "end");
            });
        check(count_of(rolled, 20) == 1, "The end of the turn calls for one save");
        const bool saved = sum_of(rolled, 20) >= save_dc;
        check(has_condition(*c, 98, "Prone and Incapacitated (laughing)") == !saved,
              "The save decides whether the laughter goes on");
        (saved ? stopped : kept_on) = true;
    }
    check(stopped && kept_on, "The seeds cover a made and a failed save");
}

// Damage gives the laughing creature another save, with Advantage.
void hideous_laughter_calls_for_a_save_on_damage()
{
    const auto module = rules();
    const auto hero = bard();
    bool stopped = false, kept_on = false;
    for (std::uint64_t seed = 1; seed <= 60; ++seed)
    {
        auto c = fight(*module, hero, {{98, "wavering", {4, 2}}}, seed);
        cast(*c, "hideous_laughter", 98);
        reach(*c, 1);
        if (!has_condition(*c, 98, "Prone and Incapacitated (laughing)"))
        {
            continue;
        }
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "starry_wisp", 98);
            });
        if (lost(*c, 98) == 0)
        {
            continue; // A natural 1 misses.
        }
        const auto damage_die = std::find_if(rolled.rbegin(), rolled.rend(),
                                             [](const RolledDie &die)
                                             {
                                                 return die.sides == 8;
                                             });
        const std::vector<RolledDie> save(damage_die.base(), rolled.end());
        check(save.size() == 2 && count_of(save, 20) == 2, "The save after damage has Advantage");
        const bool saved = std::max(save[0].result, save[1].result) >= save_dc;
        check(has_condition(*c, 98, "Prone and Incapacitated (laughing)") == !saved,
              "The better d20 decides whether the laughter goes on");
        (saved ? stopped : kept_on) = true;
    }
    check(stopped && kept_on, "The seeds cover a made and a failed save");
}

// Sleep: a drowsy creature can do nothing on its turn, and at its end saves
// again: a success frees it, a failure drops it Unconscious and Prone.
void sleep_second_save_wakes_or_drops_the_creature()
{
    const auto module = rules();
    const auto hero = bard();
    bool woke = false, slept = false;
    for (std::uint64_t seed = 1; seed <= 60; ++seed)
    {
        auto c = fight(*module, hero, {{98, "wavering", {4, 2}}}, seed);
        cast_at(*c, "sleep", Cell{4, 2});
        if (!has_condition(*c, 98, "Incapacitated (Sleep)"))
        {
            continue;
        }
        reach(*c, 98);
        const auto commands = c->legal_commands();
        check(std::all_of(commands.begin(), commands.end(),
                          [](const Command &command)
                          {
                              return command.verb == "end";
                          }),
              "A drowsy creature can only end its turn");
        const auto rolled = dice_of(
            [&]
            {
                cast(*c, "end");
            });
        const bool saved = sum_of(rolled, 20) >= save_dc;
        check(count_of(rolled, 20) == 1 && !has_condition(*c, 98, "Incapacitated (Sleep)"),
              "The second save ends the drowsiness either way");
        check(has_condition(*c, 98, "Unconscious (Sleep)") == !saved &&
                  unit(*c, 98).prone == !saved,
              "A failure leaves it Unconscious and Prone, a success awake");
        (saved ? woke : slept) = true;
    }
    check(woke && slept, "The seeds cover a made and a failed second save");
}

// Attacks on a sleeper have Advantage, and damage wakes it.
void damage_wakes_a_sleeper()
{
    const auto module = rules();
    auto c = fight(*module, bard(), {{98, "feeble", {2, 2}}}, 1, {"dagger"});
    cast_at(*c, "sleep", Cell{2, 2});
    reach(*c, 1);
    check(has_condition(*c, 98, "Unconscious (Sleep)"), "The creature sleeps");
    const auto rolled = dice_of(
        [&]
        {
            cast(*c, "melee", 98);
        });
    check(count_of(rolled, 20) == 2, "The attack on a sleeper has Advantage");
    check(lost(*c, 98) > 0 && !has_condition(*c, 98, "Unconscious (Sleep)"), "The wound wakes it");
    reach(*c, 98);
    check(offered(*c, "melee", 1), "Awake, it can attack again");
}

// An Undead does not sleep, though it would fail every save.
void sleep_leaves_the_undead_awake()
{
    const auto module = rules(undead_bones);
    auto c = fight(*module, bard(), {{98, "bones", {4, 2}}, {97, "feeble", {5, 2}}});
    cast_at(*c, "sleep", Cell{4, 2});
    check(has_condition(*c, 97, "Incapacitated (Sleep)"), "The living creature grows drowsy");
    check(!has_condition(*c, 98, "Incapacitated (Sleep)"), "The Undead does not");
}

// Whether the brute's attack on the creature, on its next turn, is lost to
// Sanctuary: it hits on anything but a natural 1 and fails every save.
bool ward_holds(CombatSession &c, EntityId target)
{
    const int before = lost(c, target);
    reach(c, 98);
    cast(c, "melee", target);
    return lost(c, target) == before;
}

// Sanctuary ends when the warded creature attacks or casts a spell.
void sanctuary_ends_when_the_warded_creature_acts()
{
    const auto module = rules();
    for (const bool attacks : {false, true})
    {
        auto c =
            fight(*module, cleric(), {{98, "brute", {4, 2}}, {2, "dummy", {3, 2}, Side::party}});
        cast(*c, "sanctuary", 2);
        reach(*c, 2);
        if (attacks)
        {
            cast(*c, "melee", 98);
        }
        check(ward_holds(*c, 2) == !attacks, "The ally's own attack ends its ward");
    }
    for (const bool casts : {false, true})
    {
        auto c = fight(*module, cleric(), {{98, "brute", {2, 2}}});
        cast(*c, "sanctuary", 1);
        if (casts)
        {
            cast(*c, "sacred_flame", 98);
        }
        check(ward_holds(*c, 1) == !casts, "The cleric's next spell ends its ward");
    }
}

// Hellish Rebuke is a spell the warded warlock casts, so it ends the ward too.
void hellish_rebuke_ends_its_casters_sanctuary()
{
    const auto module = rules();
    for (const bool rebukes : {false, true})
    {
        auto c = meet(*module, {{1, cleric().sheet(), {1, 2}}, {2, warlock().sheet(), {2, 2}}},
                      {{97, "acrobat", {3, 1}}, {98, "brute", {3, 2}}});
        to_turn(*c, 1);
        cast(*c, "sanctuary", 2);
        to_turn(*c, 97);
        cast(*c, "melee", 2); // The acrobat makes its save against the ward.
        cast(*c, rebukes ? "rebuke" : "decline");
        check(ward_holds(*c, 2) == !rebukes, "Only the rebuke ends the ward");
    }
}

// Shield, Hellish Rebuke and Counterspell are spells the creature casts, so each
// ends its Sanctuary and its Invisibility; declining to cast ends neither.
void reaction_spells_end_sanctuary_and_invisibility()
{
    const auto module = rules("creature warden 1 1000 20 30 1 1 4 0 0 0 0 0 0 0 0 0 5 1 0\n"
                              "innate warden A 15 action sanctuary invisibility\n"
                              "creature conjurer 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 5 1 0\n"
                              "innate conjurer A 15 action false_life\n");
    const auto mage = with_spells(
        caster("wizard", 5, {"fire_bolt", "ray_of_frost", "chill_touch"}, {"magic_missile"}),
        {"counterspell", "shield"});

    struct Case
    {
        std::string reaction;
        CharacterSheet sheet;
    };

    for (const auto &[reaction, sheet] :
         {Case{"shield", mage}, Case{"rebuke", warlock().sheet()}, Case{"counterspell", mage}})
    {
        for (const auto &[ward, shown] :
             {std::pair{"sanctuary_innate", "Sanctuary"}, {"invisibility_innate", "Invisible"}})
        {
            for (const bool casts : {false, true})
            {
                auto c = meet(*module, {{1, sheet, {3, 2}}},
                              {{2, "warden", {3, 3}, Side::party},
                               {97, "conjurer", {8, 2}},
                               {98, "acrobat", {4, 2}}});
                to_turn(*c, 2);
                cast(*c, ward, 1);
                if (c->snapshot().spell_targeting)
                {
                    cast(*c, "spell_cast");
                }
                check(shows_effect(*c, 1, shown), "The warden wards its ally");
                if (reaction == "counterspell")
                {
                    to_turn(*c, 97);
                    cast(*c, "false_life_innate");
                }
                else
                {
                    to_turn(*c, 98);
                    cast(*c, "melee", 1);
                }
                check(offered(*c, reaction), "The creature is asked about its " + reaction);
                cast(*c, casts ? reaction : "decline");
                check(shows_effect(*c, 1, shown) == !casts,
                      "Only casting it ends " + std::string(shown) + ": " + reaction);
            }
        }
    }
}

// Counterspell can stop Shield, against an attack and against Magic Missile: the
// Reaction is spent, the slot is not, and nothing protects the wizard. A
// checkpoint taken while the counter is asked about resumes the same.
void shield_can_be_countered()
{
    const auto module = rules("creature darter 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 5 1 0\n"
                              "innate darter A 15 action magic_missile\n");
    const Character apprentice =
        caster("wizard", 5, {"fire_bolt", "ray_of_frost", "chill_touch"}, {"magic_missile"});
    const auto shielded = with_spells(apprentice, {"shield"});
    const auto mage = with_spells(apprentice, {"counterspell"});
    for (const bool missiles : {false, true})
    {
        unsigned stopped = 0, stood = 0;
        for (std::uint64_t seed = 1; seed <= 40; ++seed)
        {
            auto c = meet(*module, {{1, shielded, {3, 2}}, {98, mage, {9, 2}, Side::opposition}},
                          {{97, missiles ? "darter" : "brute", {4, 2}}}, seed);
            to_turn(*c, 97);
            if (missiles)
            {
                cast_all_at(*c, "magic_missile_innate", 1);
            }
            else
            {
                cast(*c, "melee", 1);
            }
            if (!offered(*c, "shield"))
            {
                continue; // The brute missed, or dealt a Critical Hit.
            }
            const int unhurt = lost(*c, 1);
            cast(*c, "shield");
            check(c->snapshot().actor == 98 && offered(*c, "counterspell"),
                  "The mage is asked about Counterspell");
            c = module->restore(c->save());
            cast(*c, "counterspell");
            const bool countered = opengold::test::logged(*c, "Hero1's spell dissipates.");
            ++(countered ? stopped : stood);
            check(shows_effect(*c, 1, "Shield") == !countered, "Only a Shield that stands lasts");
            check(!missiles || (lost(*c, 1) > unhurt) == countered,
                  "Only a Shield that stands blocks the missiles");
            check(!unit(*c, 1).reaction && !unit(*c, 98).reaction, "Both Reactions are spent");
            check(unit(*c, 1).status.find(countered ? "| slots 4" : "| slots 3") !=
                      std::string::npos,
                  "A countered Shield keeps its slot: " + unit(*c, 1).status);
        }
        check(stopped && stood, "The wizard fails some saves and makes others");
    }
}

// Counterspell has a Somatic component, so another Counterspell can stop it: the
// first spell then goes ahead, and the stopped counter keeps its slot.
void counterspell_can_be_countered()
{
    const auto module = rules();
    const auto mage = with_spells(
        caster("wizard", 5, {"fire_bolt", "ray_of_frost", "chill_touch"}, {"magic_missile"}),
        {"counterspell"});
    unsigned stopped = 0, stood = 0;
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        auto c = meet(*module,
                      {{1, mage, {3, 2}},
                       {97, mage, {8, 2}, Side::opposition},
                       {98, mage, {9, 3}, Side::opposition}},
                      {{2, "dummy", {4, 4}, Side::party}}, seed);
        to_turn(*c, 97);
        cast(*c, "fire_bolt", 2);
        cast(*c, "counterspell");
        // The caster itself may be asked too, before its friend or after.
        bool answered = false;
        while (c->snapshot().reaction_pending)
        {
            const bool friend_asked = c->snapshot().actor == 98;
            answered = answered || friend_asked;
            cast(*c, friend_asked ? "counterspell" : "decline");
        }
        check(answered, "The caster's friend may counter the counter");
        const bool countered = opengold::test::logged(*c, "Hero1's spell dissipates.");
        ++(countered ? stopped : stood);
        check(!countered || opengold::test::logged(*c, "Hero97 -> Foe2"),
              "The Fire Bolt goes ahead once its counter is stopped");
        to_turn(*c, 1);
        check(unit(*c, 1).status.find(countered ? "L3 slots 2" : "L3 slots 1") != std::string::npos,
              "A countered Counterspell keeps its slot: " + unit(*c, 1).status);
    }
    check(stopped && stood, "The first mage fails some saves and makes others");
}

// A checkpoint taken while a second mage decides on Counterspell, the first
// one's having failed, loads again.
void two_counters_survive_a_checkpoint()
{
    const auto module = rules("creature conjurer 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 0 5 1 0\n"
                              "innate conjurer A 15 action false_life\n");
    const auto mage = with_spells(
        caster("wizard", 5, {"fire_bolt", "ray_of_frost", "chill_touch"}, {"magic_missile"}),
        {"counterspell"});
    for (std::uint64_t seed = 1; seed <= 40; ++seed)
    {
        auto c =
            meet(*module, {{1, mage, {3, 2}}, {2, mage, {3, 4}}}, {{98, "conjurer", {8, 2}}}, seed);
        to_turn(*c, 98);
        cast(*c, "false_life_innate");
        cast(*c, "counterspell");
        if (!c->snapshot().reaction_pending)
        {
            continue; // The first counter stopped the spell.
        }
        const auto saved = c->save();
        check(module->restore(saved)->save() == saved, "The second mage's question is kept");
        return;
    }
    throw std::runtime_error("No seed lets the caster past the first Counterspell");
}

// A damaging spell aimed at the warded creature is lost when its caster fails
// a Wisdom save.
void sanctuary_stops_spells()
{
    // Two spell slots, +5 to hit and the mask of Magic Missile and Fire Bolt.
    const std::string casting = " 1 1000 -10 30 1 1 4 0 0 0 0 0 0 0 0 2 5 1 5\n";
    const auto module = rules("creature rash" + casting + "saves rash -10 -10 -10 -10 -10 -10\n" +
                              "creature calm" + casting + "saves calm 30 30 30 30 30 30\n");
    for (const std::string verb : {"magic_missile", "fire_bolt"})
    {
        for (const std::string foe : {"rash", "calm"})
        {
            auto c =
                fight(*module, cleric(), {{98, foe, {5, 2}}, {2, "dummy", {3, 2}, Side::party}});
            cast(*c, "sanctuary", 2);
            reach(*c, 98);
            cast_all_at(*c, verb, 2);
            check((lost(*c, 2) > 0) == (foe == "calm"),
                  verb + " reaches the warded creature only on a made save");
        }
    }
}

// Sanctuary lasts a minute: it stops the brute in the tenth round and no
// longer in the eleventh.
void sanctuary_lasts_a_minute()
{
    const auto module = rules();
    auto c = fight(*module, cleric(), {{98, "brute", {2, 2}}});
    cast(*c, "sanctuary", 1);
    pass_rounds(*c, 1, 9);
    check(ward_holds(*c, 1), "The ward still holds nine rounds later");
    check(!ward_holds(*c, 1), "The ward is gone after a minute");
}
} // namespace

int main()
{
    try
    {
        cantrips_roll_a_die_for_each_tier();
        acid_splash_rolls_a_die_for_each_tier();
        eldritch_blast_fires_a_beam_for_each_tier();
        eldritch_blast_beam_turns_from_a_fallen_foe();
        shillelagh_die_grows_with_each_tier();
        true_strike_adds_radiant_dice_by_tier();
        produce_flame_hurl_is_a_fire_attack();
        produce_flame_hurl_grows_with_each_tier();
        produce_flame_burns_for_ten_minutes();
        produce_flame_cast_again_starts_anew();
        sorcerous_burst_deals_the_chosen_type();
        sorcerous_burst_rolls_again_on_an_eight();
        sorcerous_burst_stops_at_the_casting_modifier();
        vicious_mockery_hurts_only_on_a_failed_save();
        vicious_mockery_gives_the_next_attack_disadvantage();
        vicious_mockery_disadvantage_ends_with_the_next_turn();
        starry_wisp_deals_radiant_damage_on_a_hit();
        starry_wisp_lights_an_invisible_creature();
        bless_and_bane_change_saving_throws();
        bane_spares_a_creature_that_saves();
        bless_helps_concentration_saves();
        a_higher_slot_adds_a_creature();
        a_higher_slot_adds_a_damage_die();
        magic_missile_adds_a_dart_from_a_higher_slot();
        false_life_gives_five_more_from_a_higher_slot();
        fog_cloud_grows_from_a_higher_slot();
        divine_smite_adds_radiant_dice();
        chromatic_orb_deals_the_chosen_type();
        ice_knife_bursts_around_its_target();
        ice_knife_types_and_a_miss();
        ice_knife_burst_spares_the_walled_off();
        hellish_rebuke_burns_the_attacker();
        declining_hellish_rebuke_costs_nothing();
        evasion_answers_hellish_rebuke();
        hellish_rebuke_can_be_countered();
        hex_adds_necrotic_damage_to_a_hit();
        hex_moves_when_its_creature_drops();
        hex_ends_with_concentration();
        hideous_laughter_ends_on_a_save_at_the_end_of_a_turn();
        hideous_laughter_calls_for_a_save_on_damage();
        sleep_second_save_wakes_or_drops_the_creature();
        damage_wakes_a_sleeper();
        sleep_leaves_the_undead_awake();
        sanctuary_ends_when_the_warded_creature_acts();
        hellish_rebuke_ends_its_casters_sanctuary();
        reaction_spells_end_sanctuary_and_invisibility();
        shield_can_be_countered();
        counterspell_can_be_countered();
        two_counters_survive_a_checkpoint();
        sanctuary_stops_spells();
        sanctuary_lasts_a_minute();
        std::cout << "SRD cantrip and level-one spell efficacy checks passed\n";
        return EXIT_SUCCESS;
    }
    catch (const std::exception &error)
    {
        std::cerr << "FAILED: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
