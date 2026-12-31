#include "campaign_save_worker.h"
#include "opengold/campaign_save.h"
#include "temporary_directory.h"
#include "test_support.h"

#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <thread>

namespace
{
using opengold::test::check;
using presentation::CampaignSaveKind;
using presentation::CampaignSaveWorker;

// Waits on the worker's wall clock, as the game does from frame to frame.
template <class Condition> [[nodiscard]] bool reached(Condition condition)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (!condition())
    {
        if (std::chrono::steady_clock::now() >= deadline)
        {
            return false;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    return true;
}
} // namespace

// The game quits, and the Godot checks go on after a save, once busy() is
// false. It must stay true from the moment a save is queued until the game has
// collected the save's result: the file is in place before that, and a wait
// that ended there left the game still reporting "Saving campaign..." (pull
// request 1406).
int main()
{
    try
    {
        const opengold::test::TemporaryDirectory folder("opengold-save-worker");
        const auto slot = folder.path() / "slot.ogs";
        constexpr std::uint64_t owner = 7;
        CampaignSaveWorker saves;
        check(!saves.busy() && !saves.pending(slot), "A worker with no save is idle");

        saves.hold_for_check(true);
        saves.enqueue({{slot, CampaignSaveKind::quick, owner}, "campaign state", {}});
        check(saves.busy() && saves.pending(slot),
              "A queued save is pending, and the worker is busy");
        check(!std::filesystem::exists(slot) && saves.completed().empty(),
              "A held worker writes nothing and reports nothing");

        saves.hold_for_check(false);
        check(reached(
                  [&]
                  {
                      return !saves.pending(slot);
                  }),
              "A released worker writes the save");
        check(opengold::read_campaign_file(slot) == "campaign state",
              "The save is in its file once it is no longer pending");
        check(saves.busy(), "A written save keeps the worker busy until its result is collected");

        const auto results = saves.completed();
        check(results.size() == 1 && results.front().error.empty() &&
                  results.front().target.path == slot && results.front().target.owner == owner,
              "The result names the save and its owner, with no error");
        check(!saves.busy() && saves.completed().empty(),
              "Collecting the result leaves the worker idle");

        std::cout << "Campaign save worker tests passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
