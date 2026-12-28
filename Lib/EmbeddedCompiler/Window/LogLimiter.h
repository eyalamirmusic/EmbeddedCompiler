#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace EmbeddedCompiler
{
// Bounds how much of one build's output is shown.
class LogLimiter
{
public:
    static constexpr auto defaultLimit = std::size_t {1'000'000};
    static constexpr auto notice =
        std::string_view {"[The rest of the output is not shown]\n"};

    explicit LogLimiter(std::size_t limitInBytes = defaultLimit);

    // The part of the text to show: whole lines up to the limit, then the notice
    // once, then nothing.
    std::string add(std::string_view text);

    void reset();

private:
    std::size_t limit;
    std::size_t shown = 0;
    bool full = false;
};
} // namespace EmbeddedCompiler
