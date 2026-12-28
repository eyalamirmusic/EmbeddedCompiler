#pragma once

#include <string>
#include <string_view>

namespace EmbeddedCompiler
{
// Turns chunks cut at any byte into whole lines, so that no UTF-8 sequence is split.
class LineBuffer
{
public:
    // The lines that chunk completes, with their line breaks. Empty when none.
    std::string add(std::string_view chunk);

    // The unfinished last line.
    std::string flush();

private:
    std::string unfinished;
};
} // namespace EmbeddedCompiler
