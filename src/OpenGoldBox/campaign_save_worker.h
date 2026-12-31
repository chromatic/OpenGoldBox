#ifndef OPENGOLDBOX_CAMPAIGN_SAVE_WORKER_H
#define OPENGOLDBOX_CAMPAIGN_SAVE_WORKER_H

#include "opengold/campaign_save.h"
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace presentation
{
enum class CampaignSaveKind
{
    manual,
    quick,
    automatic,
    exit
};

struct CampaignSaveTarget
{
    std::filesystem::path path;
    CampaignSaveKind kind;
    std::uint64_t owner{};
};

struct CampaignSaveJob
{
    CampaignSaveTarget target;
    std::string state;
    opengold::CampaignDialogue dialogue;
};

struct CampaignSaveResult
{
    CampaignSaveTarget target;
    std::string error;
};

// The worker owns bytes and paths only. Its consumer delivers completed jobs
// on the main thread, after the atomic file replacement succeeds or fails.
class CampaignSaveWorker
{
  public:
    ~CampaignSaveWorker();
    // Queues a save. An autosave replaces an autosave of the same file that
    // still waits, which then reports no result; every other save is written.
    void enqueue(CampaignSaveJob job);
    [[nodiscard]] std::deque<CampaignSaveResult> completed();
    // Hands each finished save to `deliver`, on the caller's thread. A delivery
    // that throws does not lose the saves after it: every one is delivered,
    // then the first failure is thrown again.
    void deliver_completed(const std::function<void(const CampaignSaveResult &)> &deliver);
    // Whether a save that waits or is being written rewrites `path`: its own
    // file or that file's previous version.
    [[nodiscard]] bool pending(const std::filesystem::path &path) const;
    [[nodiscard]] bool busy() const;
    // The UI regression holds jobs before compression without relying on CPU speed.
    void hold_for_check(bool hold);

  private:
    void run();
    mutable std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<CampaignSaveJob> queue_;
    std::deque<CampaignSaveResult> results_;
    std::optional<std::filesystem::path> writing_;
    std::thread worker_;
    bool stopping_{};
    bool held_{};
};
} // namespace presentation
#endif
