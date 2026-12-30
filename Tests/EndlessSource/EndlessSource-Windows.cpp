#include "EndlessSource.h"

#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/UniqueHandle-Windows.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <array>

using namespace eacp;

// Windows has pipes only in a folder of their own, where clang finds no headers. An
// overlay gives it one under the name of a header.
struct EndlessSource::Pipe
{
    explicit Pipe(const FilePath& folder)
        : header(folder / "pipe.h")
        , overlay(folder / "overlay.yaml")
    {
        const auto name = "//./pipe/" + folder.fileName();

        for (auto& end: ends)
        {
            end.reset(CreateNamedPipeW(FilePath {name}.wide().c_str(),
                                       PIPE_ACCESS_DUPLEX,
                                       PIPE_TYPE_BYTE | PIPE_REJECT_REMOTE_CLIENTS,
                                       (DWORD) ends.size(),
                                       0,
                                       0,
                                       0,
                                       nullptr));
            nano::check(end.isValid());
        }

        Files::createDirectories(folder);
        Files::writeFile(overlay,
                         R"({"version": 0, "roots": [{"type": "file", "name": ")"
                             + header.str() + R"(", "external-contents": ")" + name
                             + "\"}]}\n");
    }

    FilePath header;
    FilePath overlay;

    // Each one serves a single opening of the pipe.
    std::array<Windows::UniqueHandle, 8> ends;
};

EndlessSource::EndlessSource(const FilePath& folder)
    : pipe(folder)
{
}

std::string EndlessSource::text() const
{
    return "#warning started\n#include \"" + pipe->header.str() + "\"\n";
}

Vector<std::string> EndlessSource::arguments() const
{
    return {"-ivfsoverlay", pipe->overlay.str()};
}

bool EndlessSource::isBeingCompiled() const
{
    // Fails when nobody has opened this end, or when whoever did is gone.
    return std::ranges::any_of(
        pipe->ends,
        [](const auto& end)
        {
            return PeekNamedPipe(end.get(), nullptr, 0, nullptr, nullptr, nullptr)
                   != FALSE;
        });
}
