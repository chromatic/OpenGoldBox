#ifndef OPENGOLD_COMBAT_LOG_H
#define OPENGOLD_COMBAT_LOG_H

#include "opengold/message.h"
#include <algorithm>
#include <compare>
#include <cstddef>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace opengold::rules
{
// One line of the combat log: the English text and the message the game
// translates, kept together so a module cannot let them drift apart
// (Effective C++ Item 18).
struct LogEntry
{
    std::string english;
    Message message;
    bool operator==(const LogEntry &) const = default;
};

// A fight's log, oldest line first. A line never changes once written, so
// copies share the lines: a snapshot of a long fight copies no text.
class CombatLog
{
    using Lines = std::vector<std::shared_ptr<const LogEntry>>;

  public:
    class const_iterator
    {
      public:
        using iterator_concept = std::random_access_iterator_tag;
        using iterator_category = std::random_access_iterator_tag;
        using value_type = LogEntry;
        using difference_type = std::ptrdiff_t;
        using pointer = const LogEntry *;
        using reference = const LogEntry &;

        const_iterator() = default;

        explicit const_iterator(Lines::const_iterator at) : at_(at)
        {
        }

        reference operator*() const
        {
            return **at_;
        }

        pointer operator->() const
        {
            return at_->get();
        }

        reference operator[](difference_type offset) const
        {
            return *at_[offset];
        }

        const_iterator &operator++()
        {
            ++at_;
            return *this;
        }

        const_iterator operator++(int)
        {
            auto before = *this;
            ++at_;
            return before;
        }

        const_iterator &operator--()
        {
            --at_;
            return *this;
        }

        const_iterator operator--(int)
        {
            auto before = *this;
            --at_;
            return before;
        }

        const_iterator &operator+=(difference_type offset)
        {
            at_ += offset;
            return *this;
        }

        const_iterator &operator-=(difference_type offset)
        {
            at_ -= offset;
            return *this;
        }

        friend const_iterator operator+(const_iterator at, difference_type offset)
        {
            return at += offset;
        }

        friend const_iterator operator+(difference_type offset, const_iterator at)
        {
            return at += offset;
        }

        friend const_iterator operator-(const_iterator at, difference_type offset)
        {
            return at -= offset;
        }

        friend difference_type operator-(const const_iterator &a, const const_iterator &b)
        {
            return a.at_ - b.at_;
        }

        friend bool operator==(const const_iterator &, const const_iterator &) = default;

        friend auto operator<=>(const const_iterator &a, const const_iterator &b)
        {
            return a.at_ - b.at_ <=> difference_type{0};
        }

      private:
        Lines::const_iterator at_{};
    };

    using value_type = LogEntry;
    using iterator = const_iterator;
    using const_reverse_iterator = std::reverse_iterator<const_iterator>;

    void push_back(LogEntry line)
    {
        lines_.push_back(std::make_shared<const LogEntry>(std::move(line)));
    }

    // For a module that keeps only the latest lines.
    void drop_oldest()
    {
        lines_.erase(lines_.begin());
    }

    void clear() noexcept
    {
        lines_.clear();
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return lines_.size();
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return lines_.empty();
    }

    [[nodiscard]] const LogEntry &operator[](std::size_t index) const
    {
        return *lines_[index];
    }

    [[nodiscard]] const LogEntry &front() const
    {
        return *lines_.front();
    }

    [[nodiscard]] const LogEntry &back() const
    {
        return *lines_.back();
    }

    [[nodiscard]] const_iterator begin() const noexcept
    {
        return const_iterator{lines_.begin()};
    }

    [[nodiscard]] const_iterator end() const noexcept
    {
        return const_iterator{lines_.end()};
    }

    [[nodiscard]] const_reverse_iterator rbegin() const noexcept
    {
        return const_reverse_iterator{end()};
    }

    [[nodiscard]] const_reverse_iterator rend() const noexcept
    {
        return const_reverse_iterator{begin()};
    }

    // Copies share their lines, so most lines are the same object.
    friend bool operator==(const CombatLog &a, const CombatLog &b)
    {
        return std::ranges::equal(a.lines_, b.lines_,
                                  [](const auto &x, const auto &y)
                                  {
                                      return x == y || *x == *y;
                                  });
    }

  private:
    Lines lines_;
};
} // namespace opengold::rules

#endif
