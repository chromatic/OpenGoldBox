#include "godot_text.h"
#include "class_text.h"
#include "game_lifecycle.h"
#include "character_creation_view.h"
#include "localization.h"
#include "guarded_handlers.h"
#include "godot_nodes.h"
#include "town_sheet_dialog.h"
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/option_button.hpp>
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
    fill_portrait_filters(PortraitCatalog::load(application_settings(*this)));
    for (const char *name : {"PortraitGender", "PortraitClass", "PortraitRace"})
    {
        required_node<OptionButton>(*this, name)
            .connect("item_selected",
                     presentation::guarded(this, &CharacterCreationView::portrait_filter_selected));
    }
}

void CharacterCreationView::reload_portraits()
{
    fill_portrait_filters(PortraitCatalog::load(application_settings(*this)));
    required_node<Control>(*this, "PortraitScroll/PortraitSheet").call("clear_thumbnails");
    refresh();
}

// The new art's portraits, read again in place (the pool keeps a pointer to
// them), with filters for the genders, classes and races they show.
void CharacterCreationView::fill_portrait_filters(PortraitCatalog catalog)
{
    portraits_ = std::move(catalog);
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
    const auto &draft = portrait_draft();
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
    const bool on_page = record_portrait_ || creator_->step() == opengold::CreationStep::portrait;
    if (on_page && !on_portrait_page_)
    {
        match_portrait_filters();
    }
    on_portrait_page_ = on_page;
    if (on_page)
    {
        for (const char *name : {"PortraitGender", "PortraitClass", "PortraitRace"})
        {
            auto &filter = required_node<OptionButton>(*this, name);
            filter.set_meta("form_widest_text",
                            filter.get_item_text(filter.get_selected()) + "   ");
        }
    }
    filtered_portraits_.clear();
    const auto &appearance = portrait_appearance();
    const auto &draft = portrait_draft();
    if (!portrait_uses_pack())
    {
        required_node<Control>(*this, "PortraitPreview")
            .call("show_texture", record_portrait_ ? portraits_->texture(appearance, draft)
                                                   : portraits_->original(appearance));
        presentation::show_original_parts(required_node<Node>(*this, "OriginalParts"),
                                          portraits_->original_art(), draft, appearance);
        return;
    }
    const auto matches = [&](const char *node, const std::string &value)
    {
        auto *c = &required_node<OptionButton>(*this, node);
        return c->get_selected() <= 0 ||
               String(c->get_item_metadata(c->get_selected())) == gs(value);
    };
    const auto caption = [](const PortraitCatalog::Portrait &p)
    {
        return i18n::format("Race: {race}\nClass: {class}\nGender: {gender}",
                            {{"race", i18n::text(p.race)},
                             {"class", i18n::text(p.klass)},
                             {"gender", i18n::text(p.gender)}});
    };
    const auto &current = appearance.portrait;
    if (record_portrait_)
    {
        required_node<Control>(*this, "PortraitPreview")
            .call("show_texture", portraits_->texture(appearance, draft));
    }
    int selected = -1;
    PackedStringArray files, captions;
    for (std::size_t i = 0; i < portraits_->entries().size(); ++i)
    {
        const auto &p = portraits_->entries()[i];
        if (p.filename == current)
        {
            const auto texture = portraits_->texture(
                appearance, draft,
                record_portrait_ ? PortraitCatalog::View::record : PortraitCatalog::View::creation);
            required_node<Control>(*this, "PortraitPreview")
                .call("show_portrait", portraits_->file_path(p.filename), caption(p), texture);
        }
        if (!matches("PortraitGender", p.gender) || !matches("PortraitClass", p.klass) ||
            !matches("PortraitRace", p.race))
        {
            continue;
        }
        if (p.filename == current)
        {
            selected = static_cast<int>(filtered_portraits_.size());
        }
        filtered_portraits_.push_back(i);
        files.push_back(portraits_->file_path(p.filename));
        captions.push_back(caption(p));
    }
    required_node<Control>(*this, "PortraitScroll/PortraitSheet")
        .call("show_portraits", files, captions, selected, record_portrait_ || !added_to_party_,
              portraits_->fallback_paths());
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
    if (refreshing_ || (added_to_party_ && !record_portrait_))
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
            auto a = portrait_appearance();
            a.portrait = portraits_->entries().at(filtered_portraits_[index]).filename;
            apply_portrait(std::move(a), false);
        });
}

const opengold::rules::CharacterDraft &CharacterCreationView::portrait_draft() const
{
    return record_portrait_ ? campaign_->member(record_portrait_->member).character.creation_data()
                            : creator_->draft();
}

const opengold::por::CharacterAppearance &CharacterCreationView::portrait_appearance() const
{
    return record_portrait_ ? campaign_->member(record_portrait_->member).character.appearance()
                            : creator_->appearance();
}

bool CharacterCreationView::portrait_uses_pack()
{
    return record_portrait_ ? portraits_->has_pack_portraits()
                            : portraits_->shows_new(portrait_appearance(), portrait_draft());
}

void CharacterCreationView::apply_portrait(opengold::por::CharacterAppearance appearance,
                                           bool original)
{
    if (record_portrait_)
    {
        campaign_->set_appearance(record_portrait_->member, std::move(appearance));
        return;
    }
    creator_->appearance(appearance);
    if (completed_)
    {
        completed_->appearance(appearance);
    }
    (original ? original_chosen_ : portrait_chosen_) = true;
}

void CharacterCreationView::edit_record_portrait(opengold::MemberId member, TownSheetDialog &record)
{
    if (record_portrait_)
    {
        return;
    }
    auto &edit = record_portrait_.emplace();
    edit.member = member;
    edit.record = &record;
    for (int i = 0; i < get_child_count(); ++i)
    {
        if (auto *control = Object::cast_to<Control>(get_child(i)))
        {
            edit.controls.emplace_back(control->get_name(), control->is_visible());
            control->hide();
        }
    }
    record.hide();
    for (const auto *name : {"CreationCanvas", "PortraitPreview", "PortraitIdentity", "PageTitle",
                             "Instructions", "Status", "Back", "LargeTextForm"})
    {
        required_node<Control>(*this, name).show();
    }
    auto &back = required_node<Button>(*this, "Back");
    back.set_text(i18n::text(N_("Back")));
    back.set_disabled(false);
    required_node<Label>(*this, "Status").set_text("");
    on_portrait_page_ = false;
    required_node<Node>(*this, "LargeTextForm").call("show_top");
    refresh();
    draw_view();
    back.grab_focus();
}

void CharacterCreationView::refresh_record_portrait()
{
    const bool pack = portrait_uses_pack();
    for (const auto *name :
         {"PortraitFilters", "PortraitGender", "PortraitClass", "PortraitRace", "PortraitScroll"})
    {
        required_node<Control>(*this, name).set_visible(pack);
    }
    required_node<Control>(*this, "OriginalParts").set_visible(!pack);
    for (const auto *name :
         {"PortraitGender", "PortraitClass", "PortraitRace", "OriginalParts/HeadPrevious",
          "OriginalParts/HeadNext", "OriginalParts/BodyPrevious", "OriginalParts/BodyNext"})
    {
        required_node<Button>(*this, name).set_disabled(false);
    }
    required_node<Label>(*this, "PageTitle")
        .set_text(i18n::text(N_("Select new character portrait")));
    const auto &sheet = campaign_->member(record_portrait_->member).character.sheet();
    required_node<Label>(*this, "PortraitIdentity")
        .set_text(gs(sheet.name) + " - " + i18n::text(sheet.race) + " - " +
                  i18n::class_summary(sheet, true));
    required_node<Label>(*this, "Instructions")
        .set_text(i18n::text(pack ? N_("Choose a portrait. Change a filter to see others.")
                                  : N_("Choose a head and a body for your portrait.")));
    refresh_portraits();
    layout();
}

void CharacterCreationView::return_to_character_record()
{
    auto edit = std::move(*record_portrait_);
    record_portrait_.reset();
    for (const auto &[name, visible] : edit.controls)
    {
        required_node<Control>(*this, NodePath(String(name))).set_visible(visible);
    }
    on_portrait_page_ = false;
    draw_view();
    edit.record->return_from_portrait();
}
