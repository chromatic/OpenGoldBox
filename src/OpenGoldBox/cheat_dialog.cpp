#include "cheat_dialog.h"
#include "guarded_handlers.h"
#include "opengold/campaign_party.h"
#include <godot_cpp/classes/button.hpp>
#include <godot_cpp/classes/grid_container.hpp>
#include <godot_cpp/classes/margin_container.hpp>
#include <godot_cpp/classes/v_box_container.hpp>
#include <godot_cpp/variant/callable_method_pointer.hpp>
#include <algorithm>
#include <stdexcept>
#include <utility>
using namespace godot;
using namespace opengold;

namespace
{
constexpr std::array<const char *, 6> ability_names{"Strength",     "Dexterity", "Constitution",
                                                    "Intelligence", "Wisdom",    "Charisma"};

constexpr std::int64_t largest_count = 4294967295;

LineEdit *make_number_field()
{
    auto *field = memnew(LineEdit);
    field->set_custom_minimum_size(Vector2(160, 0));
    return field;
}

// The whole number typed in `field`, which must be from `least` to `most`.
std::int64_t typed_number(const LineEdit &field, const char *what, std::int64_t least,
                          std::int64_t most)
{
    const auto text = field.get_text().strip_edges();
    if (!text.is_valid_int() || text.to_int() < least || text.to_int() > most)
    {
        throw std::runtime_error(std::string(what) + " must be a whole number from " +
                                 std::to_string(least) + " to " + std::to_string(most));
    }
    return text.to_int();
}

void show_number(LineEdit &field, std::int64_t value)
{
    field.set_text(String::num_int64(value));
}

Label *make_label(const char *text)
{
    auto *label = memnew(Label);
    label->set_text(text);
    return label;
}
} // namespace

void CheatDialog::_ready()
{
    presentation::run_guarded(*this,
                              [&]
                              {
                                  build_controls();
                              });
}

void CheatDialog::build_controls()
{
    set_title("Cheats");
    set_exclusive(true);
    set_wrap_controls(true);
    hide();
    connect("close_requested", presentation::guarded(this, &CheatDialog::close));

    auto *margin = memnew(MarginContainer);
    for (const char *side : {"margin_left", "margin_top", "margin_right", "margin_bottom"})
    {
        margin->add_theme_constant_override(side, 12);
    }
    add_child(margin);
    auto *column = memnew(VBoxContainer);
    margin->add_child(column);

    auto *grid = memnew(GridContainer);
    grid->set_columns(2);
    column->add_child(grid);
    const auto add_row = [&](const char *text, Control *control)
    {
        grid->add_child(make_label(text));
        grid->add_child(control);
    };

    member_ = memnew(OptionButton);
    member_->set_name("Member");
    member_->connect("item_selected", presentation::guarded(this, &CheatDialog::show_member));
    add_row("Member", member_);
    name_ = memnew(LineEdit);
    name_->set_name("Name");
    add_row("Name", name_);
    experience_ = make_number_field();
    experience_->set_name("Experience");
    add_row("Experience", experience_);
    for (std::size_t i = 0; i < scores_.size(); ++i)
    {
        scores_[i] = make_number_field();
        scores_[i]->set_name(ability_names[i]);
        add_row(ability_names[i], scores_[i]);
    }
    gold_ = make_number_field();
    gold_->set_name("Gold");
    add_row("Party gold", gold_);

    message_ = make_label("");
    message_->set_name("Message");
    column->add_child(message_);
    auto *apply_button = memnew(Button);
    apply_button->set_name("Apply");
    apply_button->set_text("Apply");
    apply_button->connect("pressed", presentation::guarded(this, &CheatDialog::apply));
    column->add_child(apply_button);
    auto *close_button = memnew(Button);
    close_button->set_name("Close");
    close_button->set_text("Close");
    close_button->connect("pressed", presentation::guarded(this, &CheatDialog::close));
    column->add_child(close_button);
}

void CheatDialog::connect_host(CampaignAccess campaign, std::function<void()> changed,
                               FailureReport report)
{
    if (!campaign || !changed || !report)
    {
        throw std::logic_error("The cheat dialog needs its campaign, a follow-up and a report");
    }
    campaign_ = std::move(campaign);
    changed_ = std::move(changed);
    report_ = std::move(report);
}

void CheatDialog::report_failure(const std::exception &failure)
{
    message_->set_text(String::utf8(failure.what()));
}

void CheatDialog::open(bool scores_editable)
{
    scores_editable_ = scores_editable;
    const auto &campaign = campaign_();
    // The member shown stays, once changes have been applied.
    const auto previous = member_->get_item_count() ? member_->get_selected_id() : 0;
    member_->clear();
    for (const auto id : campaign.state().slots)
    {
        if (id)
        {
            member_->add_item(String::utf8(campaign.member(id).character.sheet().name.c_str()),
                              static_cast<int>(id));
        }
    }
    if (member_->get_item_count() == 0)
    {
        return;
    }
    const auto kept = member_->get_item_index(previous);
    member_->select(kept < 0 ? 0 : kept);
    show_member(member_->get_selected());
    popup_centered();
}

MemberId CheatDialog::chosen_member() const
{
    return static_cast<MemberId>(member_->get_selected_id());
}

void CheatDialog::show_member(std::int64_t index)
{
    (void)index;
    const auto &campaign = campaign_();
    const auto &member = campaign.member(chosen_member());
    name_->set_text(String::utf8(member.character.sheet().name.c_str()));
    show_number(*experience_, member.experience);
    for (const auto ability : rules::all_abilities)
    {
        auto &box = *scores_[rules::ability_index(ability)];
        show_number(box, member.character.sheet().base[ability]);
        box.set_editable(scores_editable_);
    }
    show_number(*gold_, coins(campaign.state().wealth, Coin::gold));
    message_->set_text("");
}

void CheatDialog::apply()
{
    auto &campaign = campaign_();
    const auto id = chosen_member();
    const auto &member = campaign.member(id);
    const auto name = std::string(name_->get_text().strip_edges().utf8().get_data());
    if (name.empty())
    {
        throw std::runtime_error("A character needs a name");
    }

    const auto experience = typed_number(*experience_, "Experience", 0, largest_count);
    const auto gold = typed_number(*gold_, "Party gold", 0, largest_count);
    // The scores first: they are the one change the rules may refuse, and
    // nothing has changed by then.
    if (scores_editable_)
    {
        rules::AbilityArray<int> base = member.character.sheet().base;
        for (const auto ability : rules::all_abilities)
        {
            const auto index = rules::ability_index(ability);
            base[ability] =
                static_cast<int>(typed_number(*scores_[index], ability_names[index], 3, 18));
        }
        if (!std::ranges::equal(base, member.character.sheet().base))
        {
            campaign.set_base_scores(id, base);
        }
    }
    campaign.rename(id, name);
    campaign.set_experience(id, static_cast<unsigned>(experience));
    auto wealth = campaign.state().wealth;
    coins(wealth, Coin::gold) = static_cast<std::uint32_t>(gold);
    campaign.set_wealth(wealth);

    changed_();
    open(scores_editable_);
    message_->set_text("Applied");
}

void CheatDialog::close()
{
    hide();
}
