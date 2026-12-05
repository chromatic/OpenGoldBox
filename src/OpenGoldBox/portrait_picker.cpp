#include "godot_text.h"
#include "game_lifecycle.h"
#include "character_creation_view.h"
#include "localization.h"
#include "guarded_handlers.h"
#include "godot_nodes.h"
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/translation_server.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>
#include <algorithm>
#include <array>
#include <set>
#include <utility>
#include <stdexcept>
using namespace godot;
using presentation::required_node;

namespace
{
using presentation::gs;
} // namespace

void CharacterCreationView::load_portraits()
{
    fill_portrait_filters();
    for (const char *name : {"PortraitGender", "PortraitClass", "PortraitRace"})
    {
        required_node<OptionButton>(*this, name)
            .connect("item_selected",
                     presentation::guarded(this, &CharacterCreationView::portrait_filter_selected));
    }
}

void CharacterCreationView::reload_portraits()
{
    fill_portrait_filters();
    refresh();
}

// The new art's portraits, read again in place (the pool keeps a pointer to
// them), with filters for the genders, classes and races they show.
void CharacterCreationView::fill_portrait_filters()
{
    portraits_ = PortraitCatalog::load(application_settings(*this));
    listed_portraits_ = String();
    for (int field = 0; field < 3; ++field)
    {
        static constexpr std::array names{"PortraitGender", "PortraitClass", "PortraitRace"};
        static constexpr std::array labels{N_("All genders"), N_("All classes"), N_("All races")};
        auto *control = &required_node<OptionButton>(*this, names[field]);
        control->clear();
        control->add_item(i18n::text(labels[field]));
        std::set<std::string> values;
        for (const auto &p : portraits_->entries())
        {
            values.insert(field == 0 ? p.gender : field == 1 ? p.klass : p.race);
        }
        for (const auto &value : values)
        {
            control->add_item(i18n::text(value));
            control->set_item_metadata(control->get_item_count() - 1, gs(value));
        }
    }
}

// On arriving at the portrait page, the filters show portraits of the
// character's gender and race, of every class.
void CharacterCreationView::match_portrait_filters()
{
    const auto &draft = creator_->draft();
    const std::array<std::pair<const char *, const std::string *>, 3> filters{
        {{"PortraitGender", &draft.gender},
         {"PortraitClass", nullptr},
         {"PortraitRace", &draft.race}}};
    for (const auto &[name, value] : filters)
    {
        auto *filter = &required_node<OptionButton>(*this, name);
        filter->select(0);
        for (int item = 1; value && item < filter->get_item_count(); ++item)
        {
            if (PortraitCatalog::same(String(filter->get_item_metadata(item)).utf8().get_data(),
                                      *value))
            {
                filter->select(item);
            }
        }
    }
}

void CharacterCreationView::refresh_portraits()
{
    const bool on_page = creator_->step() == opengold::CreationStep::portrait;
    if (on_page && !on_portrait_page_)
    {
        match_portrait_filters();
    }
    on_portrait_page_ = on_page;
    const auto &appearance = creator_->appearance();
    if (!portraits_->shows_new(appearance, creator_->draft()))
    {
        filtered_portraits_.clear();
        listed_portraits_ = String();
        required_node<Control>(*this, "PortraitPreview")
            .call("show_texture", portraits_->original(appearance));
        presentation::show_original_parts(required_node<Node>(*this, "OriginalParts"),
                                          portraits_->original_art(), creator_->draft(),
                                          appearance);
        return;
    }
    const auto filter = [&](const char *node)
    {
        auto *c = &required_node<OptionButton>(*this, node);
        return c->get_selected() <= 0 ? String() : String(c->get_item_metadata(c->get_selected()));
    };
    const std::array filters{filter("PortraitGender"), filter("PortraitClass"),
                             filter("PortraitRace")};
    const auto matches = [](const String &wanted, const std::string &value)
    {
        return wanted.is_empty() || wanted == gs(value);
    };
    const auto caption = [](const PortraitCatalog::Portrait &p)
    {
        return i18n::format("Race: {race}\nClass: {class}\nGender: {gender}",
                            {{"race", i18n::text(p.race)},
                             {"class", i18n::text(p.klass)},
                             {"gender", i18n::text(p.gender)}});
    };
    const auto &entries = portraits_->entries();
    const auto &current = appearance.portrait;
    const auto shown = std::find_if(entries.begin(), entries.end(),
                                    [&](const PortraitCatalog::Portrait &p)
                                    {
                                        return p.filename == current;
                                    });
    if (shown != entries.end())
    {
        required_node<Control>(*this, "PortraitPreview")
            .call("show_portrait", portraits_->file_path(shown->filename), caption(*shown),
                  portraits_->texture(creator_->appearance(), creator_->draft()));
    }
    const auto selected = [&]
    {
        const auto at = std::find_if(filtered_portraits_.begin(), filtered_portraits_.end(),
                                     [&](std::size_t index)
                                     {
                                         return entries[index].filename == current;
                                     });
        return at == filtered_portraits_.end() ? -1
                                               : static_cast<int>(at - filtered_portraits_.begin());
    };
    auto &sheet = required_node<Control>(*this, "PortraitScroll/PortraitSheet");
    // The list and its captions take longer to build than a choice does, and
    // change only with the filters and the language.
    const auto listed = TranslationServer::get_singleton()->get_locale() + String("/") +
                        filters[0] + String("/") + filters[1] + String("/") + filters[2];
    if (listed == listed_portraits_)
    {
        sheet.call("choose_portrait", selected(), !added_to_party_);
        return;
    }
    filtered_portraits_.clear();
    PackedStringArray files, captions;
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        const auto &p = entries[i];
        if (!matches(filters[0], p.gender) || !matches(filters[1], p.klass) ||
            !matches(filters[2], p.race))
        {
            continue;
        }
        filtered_portraits_.push_back(i);
        files.push_back(portraits_->file_path(p.filename));
        captions.push_back(caption(p));
    }
    sheet.call("show_portraits", files, captions, selected(), !added_to_party_);
    listed_portraits_ = listed;
}

void CharacterCreationView::portrait_filter_selected(std::int64_t)
{
    if (!refreshing_)
    {
        refresh();
    }
}

// The next or previous matching portrait, wrapping around.
void CharacterCreationView::portrait_part(int direction)
{
    if (added_to_party_ || filtered_portraits_.empty())
    {
        return;
    }
    const auto &current = creator_->appearance().portrait;
    const auto found = std::find_if(filtered_portraits_.begin(), filtered_portraits_.end(),
                                    [&](std::size_t index)
                                    {
                                        return portraits_->entries()[index].filename == current;
                                    });
    const int count = static_cast<int>(filtered_portraits_.size());
    const int at = found == filtered_portraits_.end()
                       ? -1
                       : static_cast<int>(found - filtered_portraits_.begin());
    portrait_selected(at < 0 ? (direction > 0 ? 0 : count - 1) : (at + direction + count) % count);
}

void CharacterCreationView::portrait_selected(std::int64_t index)
{
    if (refreshing_ || added_to_party_)
    {
        return;
    }
    perform(
        [&]
        {
            if (index < 0 || static_cast<std::size_t>(index) >= filtered_portraits_.size())
            {
                throw std::runtime_error("Invalid portrait selection");
            }
            auto a = creator_->appearance();
            a.portrait = portraits_->entries().at(filtered_portraits_[index]).filename;
            creator_->appearance(a);
            if (completed_)
            {
                completed_->appearance(a);
            }
            portrait_chosen_ = true;
        });
}
