#ifndef OPENGOLD_TEST_SUPPORT_H
#define OPENGOLD_TEST_SUPPORT_H
#include <algorithm>
#include <cstddef>
#include <exception>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace opengold::test
{
// A failed check. rejects() and throws() let it through, so a broken
// expectation inside an operation is never mistaken for that operation being
// rejected.
struct CheckFailure : std::runtime_error
{
    using std::runtime_error::runtime_error;
};

inline void check(bool ok, const std::string &message)
{
    if (!ok)
    {
        throw CheckFailure(message);
    }
}

// Whether `operation` throws `Expected` (any standard exception by default).
template <class Expected = std::exception, class Operation>
[[nodiscard]] bool throws(Operation &&operation)
{
    try
    {
        std::forward<Operation>(operation)();
    }
    catch (const CheckFailure &)
    {
        throw;
    }
    catch (const Expected &)
    {
        return true;
    }
    return false;
}

// Checks that `operation` throws `Expected` (any standard exception by default).
template <class Expected = std::exception, class Operation>
void rejects(Operation &&operation, const std::string &message = "The operation must be rejected")
{
    check(throws<Expected>(std::forward<Operation>(operation)), message);
}

// Checks that `operation` throws `Expected` and that its message contains
// `diagnostic`, so a rejection for some other reason does not pass.
template <class Expected = std::exception, class Operation>
void rejects_mentioning(Operation &&operation, std::string_view diagnostic)
{
    try
    {
        std::forward<Operation>(operation)();
    }
    catch (const CheckFailure &)
    {
        throw;
    }
    catch (const Expected &error)
    {
        check(std::string_view(error.what()).find(diagnostic) != std::string_view::npos,
              "Unexpected rejection diagnostic: " + std::string(error.what()));
        return;
    }
    check(false, "The operation must be rejected");
}

// A stable sort by rank(value) that asks for each rank once. A sort that ranks
// as it compares asks again every time, which costs when a rank reads names.
template <class Value, class Rank> void stable_sort_by_rank(std::vector<Value> &values, Rank rank)
{
    using Key = std::remove_cvref_t<std::invoke_result_t<Rank &, const Value &>>;
    std::vector<Key> keys;
    keys.reserve(values.size());

    // Compute each key while every source value is intact.
    for (const auto &value : values)
    {
        keys.push_back(rank(value));
    }

    std::vector<std::pair<Key, Value>> ranked;
    ranked.reserve(values.size());

    for (std::size_t index = 0; index < values.size(); ++index)
    {
        ranked.emplace_back(std::move(keys[index]), std::move(values[index]));
    }

    std::ranges::stable_sort(ranked, {}, &std::pair<Key, Value>::first);

    std::ranges::transform(ranked, values.begin(),
                           [](std::pair<Key, Value> &entry)
                           {
                               return std::move(entry.second);
                           });
}
} // namespace opengold::test
#endif
