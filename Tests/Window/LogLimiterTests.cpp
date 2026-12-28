#include <EmbeddedCompiler/Window/LogLimiter.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace EmbeddedCompiler;

namespace
{
const auto notice = std::string {LogLimiter::notice};
} // namespace

auto tWithin = test("LogLimiter/textUpToTheLimitIsUnchanged") = []
{
    auto limiter = LogLimiter {8};

    check(limiter.add("one\n") == "one\n");
    check(limiter.add("two\n") == "two\n");
};

auto tBeyond = test("LogLimiter/wholeLinesThenOneNotice") = []
{
    auto limiter = LogLimiter {10};

    check(limiter.add("one\ntwo\nthree\n") == "one\ntwo\n" + notice);
    check(limiter.add("x\n").empty());
};

auto tLongLine = test("LogLimiter/aLineBeyondTheLimitIsLeftOut") = []
{
    auto limiter = LogLimiter {4};

    check(limiter.add("a long line\n") == notice);
};

auto tReset = test("LogLimiter/resetStartsOver") = []
{
    auto limiter = LogLimiter {4};
    limiter.add("a long line\n");
    limiter.reset();

    check(limiter.add("one\n") == "one\n");
};
