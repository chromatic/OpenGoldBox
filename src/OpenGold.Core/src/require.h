#ifndef OPENGOLD_REQUIRE_H
#define OPENGOLD_REQUIRE_H

#include <stdexcept>

namespace opengold::detail
{
// Refuses a file or record that breaks a rule, saying which.
inline void require(bool ok, const char *message)
{
    if (!ok)
    {
        throw std::runtime_error(message);
    }
}
} // namespace opengold::detail
#endif
