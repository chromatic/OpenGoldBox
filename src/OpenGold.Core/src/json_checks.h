#ifndef OPENGOLD_JSON_CHECKS_H
#define OPENGOLD_JSON_CHECKS_H

#include "json_document.h"

#include <cmath>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace opengold::detail
{
// Reads the members of one data file, naming the file, the entry and the
// problem in each error.
class JsonChecks
{
  public:
    explicit JsonChecks(std::string file) : file_(std::move(file))
    {
    }

    [[noreturn]] void reject(std::string_view where, std::string_view problem) const
    {
        throw std::runtime_error(file_ + ": " + std::string(where) + ": " + std::string(problem));
    }

    // A whole number in [low, high].
    [[nodiscard]] int whole(const Json &value, std::string_view where, std::string_view key,
                            int low, int high) const
    {
        const auto *number = std::get_if<double>(&value.value);
        if (!number || *number != std::floor(*number) || *number < low || *number > high)
        {
            reject(where, std::string(key) + " must be a whole number from " + std::to_string(low) +
                              " to " + std::to_string(high));
        }
        return static_cast<int>(*number);
    }

    [[nodiscard]] int whole_member(const Json &object, std::string_view key, std::string_view where,
                                   int low, int high) const
    {
        const auto *found = object.find(key);
        if (!found)
        {
            reject(where, "missing " + std::string(key));
        }
        return whole(*found, where, key, low, high);
    }

    // The same for a number that is never negative.
    [[nodiscard]] unsigned count_member(const Json &object, std::string_view key,
                                        std::string_view where, unsigned low, unsigned high) const
    {
        return static_cast<unsigned>(
            whole_member(object, key, where, static_cast<int>(low), static_cast<int>(high)));
    }

    // A count that may be left out.
    [[nodiscard]] std::optional<unsigned> optional_count(const Json &object, std::string_view key,
                                                         std::string_view where, unsigned low,
                                                         unsigned high) const
    {
        return object.find(key) ? std::optional(count_member(object, key, where, low, high))
                                : std::nullopt;
    }

    template <typename T>
    [[nodiscard]] const T &member(const Json &object, std::string_view key,
                                  std::string_view where) const
    {
        const auto *found = object.find(key);
        const auto *value = found ? std::get_if<T>(&found->value) : nullptr;
        if (!value)
        {
            reject(where, "missing or invalid " + std::string(key));
        }
        return *value;
    }

    [[nodiscard]] const std::string &text(const Json &object, std::string_view key,
                                          std::string_view where) const
    {
        const auto &value = member<std::string>(object, key, where);
        if (value.empty())
        {
            reject(where, "empty " + std::string(key));
        }
        return value;
    }

    // An object member, kept as the Json that holds it.
    [[nodiscard]] const Json &object(const Json &parent, std::string_view key,
                                     std::string_view where) const
    {
        (void)member<Json::Object>(parent, key, where);
        return *parent.find(key);
    }

    void expect_format(const Json &document, std::string_view format) const
    {
        const auto *found = document.find("format");
        const auto *named = found ? std::get_if<std::string>(&found->value) : nullptr;
        if (!named || *named != format)
        {
            reject("format", "must be " + std::string(format));
        }
    }

  private:
    std::string file_;
};
} // namespace opengold::detail
#endif
