#include "EndlessSource.h"

#include <eacp/Core/Utils/Files.h>

#include <NanoTest/NanoTest.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

using namespace eacp;

struct EndlessSource::Pipe
{
    explicit Pipe(const FilePath& folder)
        : path(folder / "pipe.h")
    {
        Files::createDirectories(folder);
        nano::check(::mkfifo(path.c_str(), S_IRUSR | S_IWUSR) == 0);
    }

    FilePath path;
};

EndlessSource::EndlessSource(const FilePath& folder)
    : pipe(folder)
{
}

std::string EndlessSource::text() const
{
    return "#warning started\n#include \"" + pipe->path.str() + "\"\n";
}

Vector<std::string> EndlessSource::arguments() const
{
    return {};
}

bool EndlessSource::isBeingCompiled() const
{
    const auto writer = ::open(pipe->path.c_str(), O_WRONLY | O_NONBLOCK);

    if (writer < 0)
        return false;

    ::close(writer);
    return true;
}
