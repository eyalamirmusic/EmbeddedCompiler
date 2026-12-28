#include <EmbeddedCompiler/Build/LineBuffer.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using EmbeddedCompiler::LineBuffer;

auto tWholeLines = test("LineBuffer/keepsBackTheUnfinishedLine") = []
{
    auto buffer = LineBuffer {};

    check(buffer.add("one\ntwo\nthr") == "one\ntwo\n");
    check(buffer.add("e").empty());
    check(buffer.add("e\n") == "three\n");
    check(buffer.flush().empty());
};

auto tFlush = test("LineBuffer/flushGivesTheLastLineOnce") = []
{
    auto buffer = LineBuffer {};

    check(buffer.add("one\ntwo") == "one\n");
    check(buffer.flush() == "two");
    check(buffer.flush().empty());
};

auto tEmptyLines = test("LineBuffer/keepsEmptyLines") = []
{
    auto buffer = LineBuffer {};

    check(buffer.add("\n\none") == "\n\n");
    check(buffer.add("\n") == "one\n");
};

auto tSplitUtf8 = test("LineBuffer/neverSplitsAUtf8Sequence") = []
{
    const auto twoThreeAndFourBytes =
        std::string {"\xc3\xa9 \xe6\x97\xa5 \xf0\x9f\x98\x80"};
    const auto text = twoThreeAndFourBytes + "\n" + twoThreeAndFourBytes;

    for (auto cut = std::size_t {0}; cut <= text.size(); ++cut)
    {
        auto buffer = LineBuffer {};
        auto lines = buffer.add(std::string_view {text}.substr(0, cut));
        lines += buffer.add(std::string_view {text}.substr(cut));

        check(lines == twoThreeAndFourBytes + "\n");
        check(buffer.flush() == twoThreeAndFourBytes);
    }
};
