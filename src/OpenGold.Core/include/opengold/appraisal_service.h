#ifndef OPENGOLD_APPRAISAL_SERVICE_H
#define OPENGOLD_APPRAISAL_SERVICE_H

#include "opengold/coin_purse.h"
#include "opengold/message.h"

#include <cstddef>
#include <optional>
#include <vector>

namespace opengold::por
{
class TownServiceHost;

// Gateway's Appraise at a shop or a temple (host_appraisal.cpp; money.pas,
// AppraiseMenu): the party's gems and pieces of jewelry, one at a time, each
// valued in gold when it is appraised, then sold for a fifth of its value in
// platinum or kept by the selected member as an item worth that value.
class AppraisalService
{
  public:
    // Shows the appraisal menu: the gems and jewelry the purse holds.
    void open(TownServiceHost &host);
    // The party chose the menu's `choice`. Returns false when the party is
    // done appraising, for the shop or temple to show its own menu again.
    bool choose(TownServiceHost &host, std::size_t choice);

    [[nodiscard]] bool appraising() const noexcept
    {
        return open_;
    }

    // Forgets the menu, as a new run of the tour or a loaded save does.
    void close() noexcept
    {
        open_ = false;
        appraised_.reset();
        choices_.clear();
    }

  private:
    enum class Choice
    {
        gem,
        jewelry,
        sell,
        keep,
        back
    };

    // The gem or piece of jewelry just valued, which leaves the purse when
    // it is valued and awaits the party's Sell or Keep.
    struct Appraised
    {
        Coin kind{};
        unsigned value_gp{};
    };

    bool open_{};
    std::optional<Appraised> appraised_;
    std::vector<Choice> choices_;
    void show(TownServiceHost &host, std::vector<rules::Message> notice);
};
} // namespace opengold::por
#endif
