#include "LineBuffer.h"

#include <utility>

namespace EmbeddedCompiler
{
std::string LineBuffer::add(std::string_view chunk)
{
    const auto lastBreak = chunk.rfind('\n');

    if (lastBreak == std::string_view::npos)
    {
        unfinished += chunk;
        return {};
    }

    const auto completed = lastBreak + 1;
    auto lines = std::exchange(unfinished, std::string {chunk.substr(completed)});
    lines += chunk.substr(0, completed);

    return lines;
}

std::string LineBuffer::flush()
{
    return std::exchange(unfinished, {});
}
} // namespace EmbeddedCompiler
