#ifndef OPENGOLDBOX_CHEAT_DIALOG_H
#define OPENGOLDBOX_CHEAT_DIALOG_H
#include "dialog_host.h"
#include "opengold/campaign_party.h"
#include "opengold/rules.h"
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/line_edit.hpp>
#include <godot_cpp/classes/option_button.hpp>
#include <godot_cpp/classes/window.hpp>
#include <array>
#include <cstdint>
#include <exception>
#include <functional>

// The cheat dialog, which the game opens with F12 only when OPENGOLD_CHEATS=1:
// a party member's name, experience and rolled ability scores, and the
// party's gold. Every change goes through the party's own methods, so the
// rules keep what the scores and experience decide; the host loads the party
// again afterward. The English labels are not translated: it is not a player's
// screen.
class CheatDialog : public godot::Window
{
    GDCLASS(CheatDialog, godot::Window)
  public:
    void _ready() override;
    // The host's campaign, read at each use; what follows a change; and where
    // a failed handler is shown.
    void connect_host(CampaignAccess campaign, std::function<void()> changed,
                      FailureReport report);
    // `scores_editable`: whether the rules assign ability totals (the SRD's),
    // the only rules whose scores the dialog can set.
    void open(bool scores_editable);
    // Shows a failed handler's error; called by presentation::run_guarded.
    void report_failure(const std::exception &failure);

  protected:
    static void _bind_methods()
    {
    }

  private:
    void build_controls();
    void show_member(std::int64_t index);
    [[nodiscard]] opengold::MemberId chosen_member() const;
    void apply();
    void close();

    CampaignAccess campaign_;
    std::function<void()> changed_;
    FailureReport report_;
    bool scores_editable_{};
    // Children of this window, which owns them.
    godot::OptionButton *member_{};
    godot::LineEdit *name_{};
    // Numbers are typed text, checked when applied.
    godot::LineEdit *experience_{};
    godot::LineEdit *gold_{};
    std::array<godot::LineEdit *, 6> scores_{};
    godot::Label *message_{};
};
#endif
