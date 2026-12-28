#include "effect_views.h"

#include <algorithm>
#include <array>

namespace opengold::original
{
namespace
{
using namespace std::chrono_literals;

struct EffectName
{
    int code; // The number a fight knows it by (canonical_effect).
    std::string_view name;
};

// tools/localization.py reads the names here.
constexpr std::array effect_names{
    EffectName{1, "Bless"},
    EffectName{2, "Curse"},
    EffectName{5, "Detect Magic"},
    EffectName{8, "Protection from Evil"},
    EffectName{9, "Protection from Good"},
    EffectName{10, "Resist Cold"},
    EffectName{11, "Charmed"},
    EffectName{12, "Enlarge"},
    EffectName{13, "Reduce"},
    EffectName{14, "Friends"},
    EffectName{15, "Slow Poison"},
    EffectName{16, "Read Magic"},
    EffectName{17, "Shield"},
    EffectName{19, "Find Traps"},
    EffectName{20, "Resist Fire"},
    EffectName{21, "Silenced"},
    EffectName{22, "Slow Poison"},
    EffectName{23, "Spiritual Hammer"},
    EffectName{24, "Detect Invisibility"},
    EffectName{25, "Invisible"},
    EffectName{28, "Mirror Image"},
    EffectName{29, "Enfeebled"},
    EffectName{30, "Nauseated"},
    EffectName{31, "Helpless"},
    EffectName{33, "Blinded"},
    EffectName{34, "Diseased"},
    EffectName{36, "Cursed"},
    EffectName{37, "Blink"},
    EffectName{38, "Strength"},
    EffectName{39, "Haste"},
    EffectName{41, "Protection from Normal Missiles"},
    EffectName{42, "Slow"},
    EffectName{43, "Diseased"},
    EffectName{44, "Diseased"},
    EffectName{45, "Protection from Evil"},
    EffectName{46, "Protection from Good"},
    EffectName{49, "Prayer"},
    EffectName{50, "Diseased"},
    EffectName{51, "Charmed"},
    EffectName{52, "Paralyzed"},
    EffectName{53, "Asleep"},
    EffectName{55, "Poisoned"},
    EffectName{56, "Invisible"},
    EffectName{57, "Diseased"},
    EffectName{58, "Paralyzed"},
    EffectName{61, "Resist Fire"},
    EffectName{62, "Regeneration"},
    EffectName{71, "Invisible"},
    EffectName{89, "Displacement"},
    EffectName{109, "Resist Paralysis"},
    EffectName{204, "Dispel Evil"},
    EffectName{207, "Faerie Fire"},
    EffectName{235, "Confused"},
    EffectName{250, "Fire Shield"},
    EffectName{254, "Fire Shield"},
    EffectName{263, "Minor Globe of Invulnerability"},
    EffectName{268, "Feebleminded"},
    EffectName{336, "Held"},
    EffectName{342, "Frightened"},
    EffectName{343, "Fire Shield"},
    EffectName{345, "Dispel Evil"},
    EffectName{413, "Barkskin"},
    EffectName{457, "Globe of Invulnerability"},
    EffectName{474, "Haste"}, // Boots of speed.
    EffectName{506, "Stunned"},
    EffectName{518, "Dancing"},
    EffectName{519, "Protection from Fire"},
    EffectName{520, "Frightened"},
    EffectName{521, "Fire Touch"},
    EffectName{522, "Iron Skin"},
    EffectName{523, "Mind Blank"},
    EffectName{604, "Blade Barrier"},
    EffectName{661, "Resist Fire"}, // The kit's ring.
    EffectName{674, "Haste"},       // The kit's boots of speed.
};
} // namespace

std::vector<rules::StatusEffectView> effect_views(std::span<const Effect> effects)
{
    std::vector<rules::StatusEffectView> views;
    for (const auto &effect : effects)
    {
        const auto named = std::ranges::find(effect_names, effect.code, &EffectName::code);
        if (named == effect_names.end())
        {
            continue;
        }
        const auto remaining = std::chrono::milliseconds{effect.minutes * 1min};
        const auto end = effect.minutes > 0 ? rules::EffectEnd::timed : rules::EffectEnd::untimed;
        const auto shown = std::ranges::find_if(views,
                                                [&](const auto &view)
                                                {
                                                    return view.name.source == named->name;
                                                });
        if (shown == views.end())
        {
            // A combat round is a minute.
            views.push_back({.name = {.source = std::string(named->name)},
                             .end = end,
                             .remaining = remaining,
                             .round = 1min});
        }
        else if (shown->end == rules::EffectEnd::timed &&
                 (end == rules::EffectEnd::untimed || remaining > shown->remaining))
        {
            shown->end = end;
            shown->remaining = remaining;
        }
    }
    return views;
}

std::vector<rules::StatusEffectView> item_effect_views(std::span<const CarriedItem> carried,
                                                       GoldBoxGame game)
{
    std::vector<Effect> granted;
    for (const auto &item : carried)
    {
        if (const auto effect = granted_effect(item, game))
        {
            granted.push_back(*effect);
        }
    }
    return effect_views(granted);
}
} // namespace opengold::original
