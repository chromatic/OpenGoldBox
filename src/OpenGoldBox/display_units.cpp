#include "display_units.h"
#include "localization.h"
#include <godot_cpp/classes/os.hpp>
#include <cmath>
#include <cstdint>

using namespace godot;

namespace display_units
{
namespace
{
// Like the active translation, this is set at startup and when Options
// changes. Rendering a table or combat log must not read settings per cell.
bool regional_metric{};
bool use_metric{};

String rounded(double value)
{
    const double tenths = std::round(value * 10.0);
    // A light item (a hundredth of a pound, for example) still weighs something.
    const auto result = tenths == 0.0 && value > 0.0
                            ? String("<0.1")
                            : String::num(tenths / 10.0, 1).trim_suffix(".0");
    return i18n::language() == "en" ? result : result.replace(".", ",");
}

// Descriptions in the rules and the scenes include fixed distances ("5 feet",
// "15-foot cone"). Match the translated unit in the template, before inserting
// any player data. The catalogs use the same word for both forms in fr and es.
String lengths(const String &message, const String &suffix, const String &replacement)
{
    String result;
    int64_t start = 0;
    for (auto at = message.find(suffix); at >= 0; at = message.find(suffix, start))
    {
        auto number = at;
        while (number > start && message[number - 1] >= '0' && message[number - 1] <= '9')
        {
            --number;
        }
        result += message.substr(start, number - start);
        if (number != at)
        {
            result += distance(static_cast<int>(message.substr(number, at - number).to_int()));
        }
        // A named quantity is converted when its value is supplied.
        const bool quantity = number != at || (at > 0 && message[at - 1] == '}');
        result += quantity ? replacement : suffix;
        start = at + suffix.length();
    }
    return result + message.substr(start);
}

bool prefers_metric(const String &locale, const String &language)
{
    const auto parts = locale.get_slice("@", 0).get_slice(".", 0).replace("-", "_").split("_");
    for (int64_t i = 1; i < parts.size(); ++i)
    {
        const String region = parts[i].to_upper();
        if (region.length() == 2)
        {
            return region != "US" && region != "LR" && region != "MM";
        }
    }
    return language != "en";
}
} // namespace

void initialize(Choice choice, const String &language)
{
    regional_metric = prefers_metric(OS::get_singleton()->get_locale(), language);
    use_metric = choice == Choice::automatic ? regional_metric : choice == Choice::metric;
}

bool automatic_metric()
{
    return regional_metric;
}

bool metric()
{
    return use_metric;
}

String weight(double pounds, bool show_plus)
{
    const String sign = show_plus && pounds > 0 ? "+" : "";
    return sign +
           (metric() ? rounded(pounds * 0.45359237) : String::num(pounds, 2).trim_suffix(".0"));
}

String distance(int feet)
{
    return metric() ? rounded(feet * 0.3048) : String::num_int64(feet);
}

String weight_unit()
{
    return i18n::text(metric() ? N_("kg") : N_("lb"));
}

String template_text(std::string_view source, const String &translated)
{
    if (!metric())
    {
        return translated;
    }
    if (source.find(" feet") != source.npos || source.find("-foot") != source.npos)
    {
        const auto prose =
            lengths(translated, " " + i18n::text(N_("feet")), " " + i18n::text(N_("metres")));
        return lengths(prose, "-foot", "-" + i18n::text(N_("metre")));
    }
    if (source.find("} ft") != source.npos)
    {
        return translated.replace("} " + i18n::text(N_("ft")), "} " + i18n::text(N_("m")));
    }
    if (source.find("} lb") != source.npos)
    {
        return translated.replace("} " + i18n::text(N_("lb")), "} " + weight_unit());
    }
    return translated;
}
} // namespace display_units
