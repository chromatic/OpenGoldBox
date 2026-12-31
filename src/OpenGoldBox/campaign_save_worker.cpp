#include "campaign_save_worker.h"
#include "opengold/save_file.h"
#include <algorithm>
#include <exception>
#include <utility>

namespace presentation
{
CampaignSaveWorker::~CampaignSaveWorker()
{
    if (worker_.joinable())
    {
        {
            const std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        wake_.notify_one();
        worker_.join();
    }
}

void CampaignSaveWorker::enqueue(CampaignSaveJob job)
{
    {
        const std::lock_guard lock(mutex_);
        if (!worker_.joinable())
        {
            worker_ = std::thread(&CampaignSaveWorker::run, this);
        }

        // An autosave that still waits is out of date once a newer one arrives
        // for its file. Only the newest is written, so a disk slower than the
        // autosaves cannot pile them up.
        const auto waiting =
            std::ranges::find_if(queue_,
                                 [&](const CampaignSaveJob &queued)
                                 {
                                     return job.target.kind == CampaignSaveKind::automatic &&
                                            queued.target.kind == CampaignSaveKind::automatic &&
                                            queued.target.path == job.target.path;
                                 });

        if (waiting != queue_.end())
        {
            *waiting = std::move(job);
        }
        else
        {
            queue_.push_back(std::move(job));
        }
    }
    wake_.notify_one();
}

std::deque<CampaignSaveResult> CampaignSaveWorker::completed()
{
    const std::lock_guard lock(mutex_);
    return std::exchange(results_, {});
}

void CampaignSaveWorker::deliver_completed(
    const std::function<void(const CampaignSaveResult &)> &deliver)
{
    std::exception_ptr first_failure;

    for (const auto &result : completed())
    {
        try
        {
            deliver(result);
        }
        catch (...)
        {
            if (!first_failure)
            {
                first_failure = std::current_exception();
            }
        }
    }

    if (first_failure)
    {
        std::rethrow_exception(first_failure);
    }
}

bool CampaignSaveWorker::pending(const std::filesystem::path &path) const
{
    // A save rewrites the previous version of its file as well as the file.
    const auto writes = [&](const std::filesystem::path &saved)
    {
        return saved == path || opengold::save_backup_path(saved) == path;
    };
    const std::lock_guard lock(mutex_);
    return (writing_ && writes(*writing_)) ||
           std::ranges::any_of(queue_,
                               [&](const CampaignSaveJob &job)
                               {
                                   return writes(job.target.path);
                               });
}

bool CampaignSaveWorker::busy() const
{
    const std::lock_guard lock(mutex_);
    return writing_.has_value() || !queue_.empty() || !results_.empty();
}

void CampaignSaveWorker::hold_for_check(bool hold)
{
    {
        const std::lock_guard lock(mutex_);
        held_ = hold;
    }
    wake_.notify_one();
}

void CampaignSaveWorker::run()
{
    for (;;)
    {
        CampaignSaveJob job;
        {
            std::unique_lock lock(mutex_);
            wake_.wait(lock,
                       [this]
                       {
                           return stopping_ || (!held_ && !queue_.empty());
                       });
            if (queue_.empty())
            {
                return;
            }
            job = std::move(queue_.front());
            queue_.pop_front();
            writing_ = job.target.path;
        }
        CampaignSaveResult result{std::move(job.target), {}};
        try
        {
            auto bytes = opengold::append_campaign_dialogue(std::move(job.state), job.dialogue);
            opengold::write_campaign_file(result.target.path, bytes);
        }
        catch (const std::exception &failure)
        {
            result.error = failure.what();
        }
        {
            const std::lock_guard lock(mutex_);
            results_.push_back(std::move(result));
            writing_.reset();
        }
    }
}
} // namespace presentation
