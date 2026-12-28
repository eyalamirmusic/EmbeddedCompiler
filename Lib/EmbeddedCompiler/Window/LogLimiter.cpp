#include "LogLimiter.h"

namespace EmbeddedCompiler
{
namespace
{
std::string_view getWholeLines(std::string_view text)
{
    const auto lastBreak = text.rfind('\n');

    if (lastBreak == std::string_view::npos)
        return {};

    return text.substr(0, lastBreak + 1);
}
} // namespace

LogLimiter::LogLimiter(std::size_t limitInBytes)
    : limit(limitInBytes)
{
}

std::string LogLimiter::add(std::string_view text)
{
    if (full)
        return {};

    const auto room = limit - shown;

    if (text.size() <= room)
    {
        shown += text.size();
        return std::string {text};
    }

    full = true;
    return std::string {getWholeLines(text.substr(0, room))} + std::string {notice};
}

void LogLimiter::reset()
{
    shown = 0;
    full = false;
}
} // namespace EmbeddedCompiler
