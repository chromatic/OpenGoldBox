#include "campaign_save_worker.h"
#include "opengold/campaign_save.h"
#include "opengold/save_file.h"
#include "temporary_directory.h"
#include "test_support.h"

#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace
{
using opengold::test::check;
using opengold::test::TemporaryDirectory;
using presentation::CampaignSaveJob;
using presentation::CampaignSaveKind;
using presentation::CampaignSaveResult;
using presentation::CampaignSaveWorker;

constexpr std::uint64_t saving_view = 7;

[[nodiscard]] CampaignSaveJob save_of(std::filesystem::path path, CampaignSaveKind kind,
                                      std::string state)
{
    return {{std::move(path), kind, saving_view}, std::move(state), {}};
}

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

// The game quits, and the Godot checks go on after a save, once busy() is
// false. It must stay true from the moment a save is queued until the game has
// collected the save's result: the file is in place before that, and a wait
// that ended there left the game still reporting "Saving campaign..." (pull
// request 1406).
void a_save_keeps_the_worker_busy_until_its_result_is_collected()
{
    const TemporaryDirectory folder("opengold-save-worker");
    const auto slot = folder.path() / "slot.ogs";
    CampaignSaveWorker saves;
    check(!saves.busy() && !saves.pending(slot), "A worker with no save is idle");

    saves.hold_for_check(true);
    saves.enqueue(save_of(slot, CampaignSaveKind::quick, "campaign state"));
    check(saves.busy() && saves.pending(slot), "A queued save is pending, and the worker is busy");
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
              results.front().target.path == slot && results.front().target.owner == saving_view,
          "The result names the save and its owner, with no error");
    check(!saves.busy() && saves.completed().empty(),
          "Collecting the result leaves the worker idle");
}

// A save rewrites its file's previous version as well as the file. A load of
// either is refused while the save is pending, so neither is read half-written.
void a_save_holds_its_previous_version_too()
{
    const TemporaryDirectory folder("opengold-save-worker");
    const auto slot = folder.path() / "slot.ogs";
    const auto previous = opengold::save_backup_path(slot);
    check(previous == folder.path() / "slot.ogs.bak",
          "A save's previous version is its file's name with .bak added");
    CampaignSaveWorker saves;
    saves.hold_for_check(true);
    saves.enqueue(save_of(slot, CampaignSaveKind::manual, "first"));
    check(saves.pending(previous), "A queued save's previous version is pending too");
    check(!saves.pending(folder.path() / "other.ogs.bak"),
          "Another save's previous version is not pending");

    saves.hold_for_check(false);
    check(reached(
              [&]
              {
                  return !saves.pending(slot);
              }),
          "The worker writes the save");
    check(!saves.pending(previous), "A written save's previous version is no longer pending");

    saves.enqueue(save_of(slot, CampaignSaveKind::manual, "second"));
    check(reached(
              [&]
              {
                  return !saves.pending(slot);
              }),
          "The worker writes the save again");
    check(opengold::read_campaign_file(previous) == "first",
          "The file a save replaces is kept as its previous version");
    check(saves.completed().size() == 2, "Each save reports its result");
}

// The game shows each finished save's result. One that it fails to show must
// not lose the others: a failed exit save among them is what stops the game
// from quitting without a save.
void a_failed_delivery_does_not_lose_the_saves_after_it()
{
    const TemporaryDirectory folder("opengold-save-worker");
    const auto first = folder.path() / "first.ogs";
    const auto second = folder.path() / "second.ogs";
    CampaignSaveWorker saves;
    saves.enqueue(save_of(first, CampaignSaveKind::quick, "first"));
    saves.enqueue(save_of(second, CampaignSaveKind::exit, "second"));
    check(reached(
              [&]
              {
                  return !saves.pending(first) && !saves.pending(second);
              }),
          "The worker writes both saves");

    std::vector<std::filesystem::path> delivered;
    const bool failed = opengold::test::throws<std::runtime_error>(
        [&]
        {
            saves.deliver_completed(
                [&](const CampaignSaveResult &result)
                {
                    delivered.push_back(result.target.path);
                    if (delivered.size() == 1)
                    {
                        throw std::runtime_error("The first delivery fails");
                    }
                });
        });
    const std::vector<std::filesystem::path> both{first, second};
    check(delivered == both, "A delivery that fails does not lose the save after it");
    check(failed, "The failure reaches the caller once every save is delivered");
    check(!saves.busy(), "Delivering the results leaves the worker idle");
}

// Autosaves are taken as the party plays, however long the last one takes to
// write. One still waiting is out of date once a newer one arrives for its
// file, so only the newest is written and a slow disk cannot pile them up.
void a_newer_autosave_replaces_one_still_waiting()
{
    const TemporaryDirectory folder("opengold-save-worker");
    const auto autosave = folder.path() / "autosave.ogs";
    CampaignSaveWorker saves;
    saves.hold_for_check(true);
    saves.enqueue(save_of(autosave, CampaignSaveKind::automatic, "older"));
    saves.enqueue(save_of(autosave, CampaignSaveKind::automatic, "newer"));
    saves.hold_for_check(false);
    check(reached(
              [&]
              {
                  return !saves.pending(autosave);
              }),
          "The worker writes the autosave");
    check(opengold::read_campaign_file(autosave) == "newer", "The newest autosave is written");
    check(saves.completed().size() == 1 &&
              !std::filesystem::exists(opengold::save_backup_path(autosave)),
          "The autosave it replaced is never written");

    // A save the player asked for is always written, and so is an autosave
    // of another file.
    const auto other = folder.path() / "other.ogs";
    saves.hold_for_check(true);
    saves.enqueue(save_of(autosave, CampaignSaveKind::manual, "asked for"));
    saves.enqueue(save_of(other, CampaignSaveKind::automatic, "another file"));
    saves.enqueue(save_of(autosave, CampaignSaveKind::automatic, "after it"));
    saves.hold_for_check(false);
    check(reached(
              [&]
              {
                  return !saves.pending(autosave) && !saves.pending(other);
              }),
          "The worker writes the three saves");
    check(saves.completed().size() == 3 && opengold::read_campaign_file(autosave) == "after it" &&
              opengold::read_campaign_file(opengold::save_backup_path(autosave)) == "asked for" &&
              opengold::read_campaign_file(other) == "another file",
          "An autosave replaces neither a save the player asked for nor another file's");
}
} // namespace

int main()
{
    try
    {
        a_save_keeps_the_worker_busy_until_its_result_is_collected();
        a_save_holds_its_previous_version_too();
        a_failed_delivery_does_not_lose_the_saves_after_it();
        a_newer_autosave_replaces_one_still_waiting();
        std::cout << "Campaign save worker tests passed\n";
        return 0;
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
